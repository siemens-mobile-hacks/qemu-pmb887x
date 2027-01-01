/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "chardev/char-fe.h"
#include "hw/char/uart-bus.h"
#include "hw/core/qdev-properties-system.h"
#include "qapi/error.h"
#include "qemu/error-report.h"
#include "qemu/fifo8.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"

#define TYPE_UART_CHARDEV "uart-chardev"
OBJECT_DECLARE_SIMPLE_TYPE(UARTChardev, UART_CHARDEV)

#define UART_CHARDEV_OUTPUT_SIZE (64 * 1024)
#define UART_CHARDEV_BUFFER_SIZE 4096
#define UART_CHARDEV_REFILL_SIZE (UART_CHARDEV_BUFFER_SIZE / 2)

struct UARTChardev {
    UARTDevice parent_obj;
    CharFrontend chr;
    Fifo8 input;
    Fifo8 output;
    QEMUTimer timer;
    int64_t frame_end_ns;
    int64_t frame_ns;
    int64_t remaining_ns;
    bool sending;
    guint watch;
    PinBusWatch *pins;
    unsigned flow;
};

static gboolean uart_chardev_writable(void *_channel, GIOCondition condition, void *opaque) {
    UARTChardev *s = opaque;
    if (condition & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) {
        fifo8_reset(&s->output);
    } else {
        while (!fifo8_is_empty(&s->output)) {
            uint32_t size;
            const uint8_t *buf = fifo8_peek_bufptr(&s->output, fifo8_num_used(&s->output), &size);
            int written = qemu_chr_fe_write(&s->chr, buf, size);
            if (!s->watch)
                return G_SOURCE_REMOVE;
            if (written == 0 || (written < 0 && errno == EAGAIN))
                return G_SOURCE_CONTINUE;
            if (written < 0) {
                fifo8_reset(&s->output);
                break;
            }
            fifo8_drop(&s->output, written);
        }
    }
    s->watch = 0;
    return G_SOURCE_REMOVE;
}

static void uart_chardev_handle_flow(void *opaque, unsigned flow) {
    UARTChardev *s = opaque;
    s->flow = flow;
}

static void uart_chardev_receive(UARTDevice *dev, uint8_t byte, uint32_t _baud, int64_t _frame_end_ns) {
    UARTChardev *s = UART_CHARDEV(dev);
    if (!(s->flow & QDEV_BUS_PORT_FLOW_TO_PORT))
        return;
    if (!s->watch) {
        int written = qemu_chr_fe_write(&s->chr, &byte, 1);
        if (written > 0 || (written < 0 && errno != EAGAIN))
            return;

        s->watch = qemu_chr_fe_add_watch(&s->chr, G_IO_OUT | G_IO_HUP | G_IO_ERR, uart_chardev_writable, s);
        if (!s->watch) {
            Chardev *chr = qemu_chr_fe_get_driver(&s->chr);
            warn_report_once("uart-chardev: cannot wait for writable backend '%s', dropping bytes", chr->label);
            return;
        }
    }
    if (fifo8_is_full(&s->output)) {
        warn_report_once("uart-chardev output buffer full, dropping bytes");
        return;
    }
    fifo8_push(&s->output, byte);
}

static int uart_chardev_can_read(void *opaque) {
    UARTChardev *s = opaque;
    uint32_t available = fifo8_num_free(&s->input);
    return available >= UART_CHARDEV_REFILL_SIZE ? available : 0;
}

static void uart_chardev_start_frame(UARTChardev *s) {
    if (s->flow & QDEV_BUS_PORT_FLOW_TO_BUS)
        uart_start_frame(&s->parent_obj, fifo8_peek(&s->input), s->frame_end_ns);
}

static void uart_chardev_accept_input(UARTDevice *dev) {
    UARTChardev *s = UART_CHARDEV(dev);
    if (s->sending || fifo8_is_empty(&s->input))
        return;

    UARTBus *bus = UART_BUS(qdev_get_parent_bus(DEVICE(dev)));
    int64_t frame_ns = bus->rx_frame_ns(bus->parent_obj.parent);
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (timer_pending(&s->timer)) {
        if (frame_ns == s->frame_ns || s->frame_end_ns <= now)
            return;
        s->remaining_ns = s->frame_end_ns - now;
        if (!frame_ns)
            timer_del(&s->timer);
    }
    if (!frame_ns)
        return;

    bool resume = s->remaining_ns != 0;
    int64_t delay_ns = frame_ns;
    if (resume) {
        uint64_t low, high;
        mulu64(&low, &high, s->remaining_ns, frame_ns);
        divu128(&low, &high, s->frame_ns);
        delay_ns = MAX(low, 1);
        s->remaining_ns = 0;
    }
    s->frame_end_ns = now + delay_ns;
    s->frame_ns = frame_ns;
    timer_mod_ns(&s->timer, s->frame_end_ns);
    if (!resume)
        uart_chardev_start_frame(s);
}

static void uart_chardev_read(void *opaque, const uint8_t *buf, int size) {
    UARTChardev *s = opaque;
    uint32_t available = fifo8_num_free(&s->input);
    if (size <= 0)
        return;
    if ((uint32_t) size > available) {
        warn_report_once("uart-chardev input buffer full, dropping bytes");
        size = available;
    }
    fifo8_push_all(&s->input, buf, size);
    uart_chardev_accept_input(&s->parent_obj);
}

static void uart_chardev_send(void *opaque) {
    UARTChardev *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    UARTBus *bus = UART_BUS(qdev_get_parent_bus(DEVICE(s)));
    bool blocked = !uart_chardev_can_read(s);
    s->sending = true;
    do {
        uint8_t byte = fifo8_pop(&s->input);
        if (s->flow & QDEV_BUS_PORT_FLOW_TO_BUS)
            uart_send(&s->parent_obj, byte, UART_BAUD_AUTO, s->frame_end_ns);
        if (fifo8_is_empty(&s->input))
            break;
        s->frame_ns = bus->rx_frame_ns(bus->parent_obj.parent);
        if (!s->frame_ns)
            break;
        s->frame_end_ns += s->frame_ns;
        uart_chardev_start_frame(s);
    } while (s->frame_end_ns <= now);
    s->sending = false;
    if (s->frame_end_ns > now)
        timer_mod_ns(&s->timer, s->frame_end_ns);
    if (blocked && uart_chardev_can_read(s))
        qemu_chr_fe_accept_input(&s->chr);
}

static void uart_chardev_discard_output(UARTChardev *s) {
    g_clear_handle_id(&s->watch, g_source_remove);
    fifo8_reset(&s->output);
}

static void uart_chardev_event(void *opaque, QEMUChrEvent event) {
    UARTChardev *s = opaque;
    if (event != CHR_EVENT_CLOSED)
        return;
    Chardev *chr = qemu_chr_fe_get_driver(&s->chr);
    if (qemu_chr_has_feature(chr, QEMU_CHAR_FEATURE_RECONNECTABLE))
        uart_chardev_discard_output(s);
}

static void uart_chardev_reset(DeviceState *dev) {
    UARTChardev *s = UART_CHARDEV(dev);
    timer_del(&s->timer);
    s->remaining_ns = 0;
    fifo8_reset(&s->input);
    uart_chardev_discard_output(s);
}

static void uart_chardev_realize(DeviceState *dev, Error **errp) {
    UARTChardev *s = UART_CHARDEV(dev);
    if (!qemu_chr_fe_backend_connected(&s->chr)) {
        error_setg(errp, "uart-chardev requires a chardev");
        return;
    }
    UARTBus *bus = UART_BUS(qdev_get_parent_bus(dev));
    if (!bus->rx_frame_ns || !bus->receive) {
        error_setg(errp, "uart-chardev requires a UART controller with timed input");
        return;
    }
    fifo8_create(&s->input, UART_CHARDEV_BUFFER_SIZE);
    fifo8_create(&s->output, UART_CHARDEV_OUTPUT_SIZE);
    timer_init_ns(&s->timer, QEMU_CLOCK_VIRTUAL, uart_chardev_send, s);
    s->pins = pin_bus_watch_new(BUS(bus), uart_chardev_handle_flow, s);
    qemu_chr_fe_set_handlers(&s->chr, uart_chardev_can_read, uart_chardev_read,
        uart_chardev_event, NULL, s, NULL, true);
}

static void uart_chardev_unrealize(DeviceState *dev) {
    UARTChardev *s = UART_CHARDEV(dev);
    qemu_chr_fe_set_handlers(&s->chr, NULL, NULL, NULL, NULL, NULL, NULL, true);
    uart_chardev_reset(dev);
    g_clear_pointer(&s->pins, object_unref);
    timer_deinit(&s->timer);
    fifo8_destroy(&s->input);
    fifo8_destroy(&s->output);
}

static const Property uart_chardev_properties[] = {
    DEFINE_PROP_CHR("chardev", UARTChardev, chr),
};

static void uart_chardev_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = uart_chardev_realize;
    dc->unrealize = uart_chardev_unrealize;
    device_class_set_props(dc, uart_chardev_properties);
    device_class_set_legacy_reset(dc, uart_chardev_reset);
    UARTDeviceClass *uc = UART_DEVICE_CLASS(klass);
    uc->receive = uart_chardev_receive;
    uc->accept_input = uart_chardev_accept_input;
}

static const TypeInfo uart_chardev_types[] = {
    {
        .name = TYPE_UART_CHARDEV,
        .parent = TYPE_UART_DEVICE,
        .instance_size = sizeof(UARTChardev),
        .class_init = uart_chardev_class_init,
    },
};

DEFINE_TYPES(uart_chardev_types)
