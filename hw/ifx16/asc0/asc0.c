/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/char/uart-bus.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "regs.h"

#define TYPE_C166_ASC0 "c166-asc0"
OBJECT_DECLARE_SIMPLE_TYPE(C166Asc0, C166_ASC0)

#define ASC0_BIT_SAMPLES 16
#define ASC0_FDV_RANGE 512

enum Asc0Irq {
    ASC0_IRQ_TX,
    ASC0_IRQ_TBUF,
    ASC0_IRQ_RX,
    ASC0_IRQ_ERR,
    ASC0_IRQ_ABSTART,
    ASC0_IRQ_ABDET,
    ASC0_IRQ_CTS,
    ASC0_IRQ_TMO,
    ASC0_IRQ_AS,
    ASC0_IRQ_COUNT
};

/* A character on the line. */
typedef struct Asc0Frame {
    int64_t start_ns;
    int64_t duration_ns;
    /* Data and parity as the receive buffer shows them. */
    uint16_t value;
    /* The levels of all bits from the start bit on, the lowest bit first. */
    uint16_t levels;
    uint8_t bits;
} Asc0Frame;

struct C166Asc0 {
    Ifx16Module parent_obj;

    UARTBus uart;
    Clock *clock;
    qemu_irq txd;
    qemu_irq irqs[ASC0_IRQ_COUNT];

    /* The transmitter ends a frame a quarter of a bit early, so that the next one can follow without a gap. */
    QEMUTimer *tx_timer;
    Asc0Frame tx;
    bool is_tx_active;
    bool is_tbuf_full;
    bool is_tx_pin_connected;

    /* The line from the peer. It runs at line_baud, whatever the settings of the receiver are. */
    Asc0Frame rx;
    uint32_t line_baud;

    QEMUTimer *loopback_timer;
    uint16_t loopback_value;

    /* The receiver takes only the frames of the line that start after it was enabled. */
    int64_t receiver_start_ns;
    uint16_t rbuf;
    bool is_rbuf_full;

    uint16_t tbuf;
    uint16_t bg;
    uint16_t fdv;
    uint16_t pmw;
    uint16_t rxfcon;
    uint16_t txfcon;
    uint16_t tmo;
    uint16_t pisel;
    uint16_t con;
    uint16_t abcon;
    uint16_t fccon;
};

static uint32_t prescaler_clocks(const C166Asc0 *p) {
    if (p->con & USART_CON_FDE)
        return 1;
    return p->con & USART_CON_BRS_DIV3 ? 3 : 2;
}

static uint64_t bits_to_ns(const C166Asc0 *p, uint32_t bits) {
    uint32_t divider = p->fdv & USART_FDV_FD_VALUE;
    uint64_t clocks = (uint64_t) bits * ASC0_BIT_SAMPLES * ((p->bg & USART_BG_BR_VALUE) + 1) * prescaler_clocks(p);

    if ((p->con & USART_CON_FDE) && divider)
        clocks = clocks * ASC0_FDV_RANGE / divider;
    return MAX(clock_ticks_to_ns(p->clock, clocks), 1);
}

static uint16_t add_parity(const C166Asc0 *p, uint16_t value, int data_bits) {
    uint16_t data = extract32(value, 0, data_bits);
    uint16_t parity = (ctpop16(data) & 1) ^ !!(p->con & USART_CON_ODD);

    return data | (parity << data_bits);
}

static Asc0Frame make_frame(const C166Asc0 *p, uint16_t value, int64_t start_ns) {
    Asc0Frame frame = { .start_ns = start_ns };
    int data_bits = 8;

    switch (p->con & USART_CON_M) {
        case USART_CON_M_ASYNC_PARITY_7BIT:
            frame.value = add_parity(p, value, 7);
            break;
        case USART_CON_M_ASYNC_PARITY_8BIT:
            frame.value = add_parity(p, value, 8);
            data_bits = 9;
            break;
        case USART_CON_M_ASYNC_9BIT:
        case USART_CON_M_ASYNC_WAKE_UP_8BIT:
            frame.value = value & 0x1FF;
            data_bits = 9;
            break;
        default:
            frame.value = value & 0xFF;
            break;
    }

    int stop_bits = p->con & USART_CON_STP ? 2 : 1;
    frame.bits = 1 + data_bits + stop_bits;
    frame.levels = (frame.value << 1) | (((1 << stop_bits) - 1) << (1 + data_bits));
    return frame;
}

static int64_t get_input_duration(const C166Asc0 *p, uint8_t bits) {
    return bits * NANOSECONDS_PER_SECOND / p->line_baud;
}

static bool get_line_level(const Asc0Frame *frame, int64_t now_ns) {
    int64_t elapsed = now_ns - frame->start_ns;

    if (elapsed < 0 || elapsed >= frame->duration_ns)
        return true;
    return extract32(frame->levels, elapsed * frame->bits / frame->duration_ns, 1);
}

static int asc0_get_output_level(PinLevelSource *source, const char *_line, int _n, int64_t now_ns) {
    return get_line_level(&C166_ASC0(source)->tx, now_ns);
}

static int asc0_get_input_level(PinLevelSource *source, const char *_line, int _n, int64_t now_ns) {
    return get_line_level(&C166_ASC0(source)->rx, now_ns);
}

/* Receiver */

static bool is_receiver_enabled(uint16_t con) {
    return (con & USART_CON_REN) && (con & USART_CON_CON_R);
}

static void asc0_receive(C166Asc0 *p, uint16_t value) {
    if (!is_receiver_enabled(p->con))
        return;

    if (p->is_rbuf_full && (p->con & USART_CON_OEN)) {
        p->con |= USART_CON_OE;
        qemu_irq_pulse(p->irqs[ASC0_IRQ_ERR]);
    }
    p->rbuf = value;
    p->is_rbuf_full = true;
    qemu_irq_pulse(p->irqs[ASC0_IRQ_RX]);
}

static int64_t asc0_get_input_frame_ns(DeviceState *dev) {
    C166Asc0 *p = C166_ASC0(dev);

    return get_input_duration(p, make_frame(p, 0, 0).bits);
}

static void asc0_start_input(DeviceState *dev, uint8_t byte, int64_t frame_end_ns) {
    C166Asc0 *p = C166_ASC0(dev);

    p->rx = make_frame(p, byte, 0);
    p->rx.duration_ns = get_input_duration(p, p->rx.bits);
    p->rx.start_ns = frame_end_ns - p->rx.duration_ns;
}

static void asc0_end_input(DeviceState *dev, uint8_t _byte, uint32_t _baud, int64_t _frame_end_ns) {
    C166Asc0 *p = C166_ASC0(dev);

    if (!(p->con & USART_CON_LB) && p->rx.start_ns >= p->receiver_start_ns)
        asc0_receive(p, p->rx.value);
}

/* The pad reads the level of the line from the frame on it. */
static void asc0_handle_rxd(void *_opaque, int _n, int _level) {
}

static void asc0_end_loopback(void *opaque) {
    C166Asc0 *p = opaque;

    asc0_receive(p, p->loopback_value);
}

/* Transmitter */

static void asc0_start_transmit(C166Asc0 *p) {
    if (p->is_tx_active || !p->is_tbuf_full || !(p->con & USART_CON_CON_R))
        return;

    int64_t line_free_ns = p->tx.start_ns + p->tx.duration_ns;
    int64_t bit_ns = bits_to_ns(p, 1);

    p->tx = make_frame(p, p->tbuf, MAX(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), line_free_ns));
    p->tx.duration_ns = bits_to_ns(p, p->tx.bits);
    p->is_tx_active = true;
    p->is_tbuf_full = false;
    timer_mod(p->tx_timer, p->tx.start_ns + p->tx.duration_ns - bit_ns / 4);
    qemu_irq_pulse(p->irqs[ASC0_IRQ_TBUF]);
}

static void asc0_end_transmit(void *opaque) {
    C166Asc0 *p = opaque;

    if (p->is_tx_pin_connected) {
        uint32_t baud = p->tx.bits * NANOSECONDS_PER_SECOND / p->tx.duration_ns;
        uart_bus_send(&p->uart, p->tx.value, baud, p->tx.start_ns + p->tx.duration_ns);
    }
    if (p->con & USART_CON_LB) {
        p->loopback_value = p->tx.value;
        timer_mod(p->loopback_timer, p->tx.start_ns + p->tx.duration_ns + bits_to_ns(p, 1) / 4);
    }
    p->is_tx_active = false;
    qemu_irq_pulse(p->irqs[ASC0_IRQ_TX]);
    asc0_start_transmit(p);
}

static void asc0_connect_tx_pin(void *opaque, int _n, int level) {
    C166Asc0 *p = opaque;

    p->is_tx_pin_connected = level;
}

/* Registers */

static uint16_t *asc0_get_storage(C166Asc0 *p, uint32_t offset) {
    switch (offset) {
        case USART_BG:
            return &p->bg;
        case USART_FDV:
            return &p->fdv;
        case USART_PMW:
            return &p->pmw;
        case USART_RXFCON:
            return &p->rxfcon;
        case USART_TXFCON:
            return &p->txfcon;
        case USART_TMO:
            return &p->tmo;
        case USART_PISEL:
            return &p->pisel;
        case USART_ABCON:
            return &p->abcon;
        case USART_FCCON:
            return &p->fccon;
    }
    return NULL;
}

/* The register shows the running baud rate timer, not the reload value. */
static uint32_t asc0_read_baud_timer(const C166Asc0 *p) {
    uint64_t clocks = clock_ns_to_ticks(p->clock, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    uint32_t reload = p->bg & USART_BG_BR_VALUE;

    return reload - (clocks / prescaler_clocks(p)) % (reload + 1);
}

static uint32_t asc0_read(Ifx16Module *module, uint32_t offset) {
    C166Asc0 *p = C166_ASC0(module);

    switch (offset) {
        case USART_TXB:
            return p->tbuf;
        case USART_RXB:
            p->is_rbuf_full = false;
            return p->rbuf;
        case USART_CON:
            return p->con;
        case USART_BG:
            return p->con & USART_CON_CON_R ? asc0_read_baud_timer(p) : p->bg;
    }

    const uint16_t *storage = asc0_get_storage(p, offset);
    return storage ? *storage : 0;
}

static void asc0_write_control(C166Asc0 *p, uint16_t value) {
    if (is_receiver_enabled(value) && !is_receiver_enabled(p->con))
        p->receiver_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->con = value;
    asc0_start_transmit(p);
}

static void asc0_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Asc0 *p = C166_ASC0(module);

    switch (offset) {
        case USART_TXB:
            p->tbuf = value & USART_TXB_TD_VALUE;
            p->is_tbuf_full = true;
            asc0_start_transmit(p);
            return;
        case USART_CON:
            asc0_write_control(p, value);
            return;
    }

    uint16_t *storage = asc0_get_storage(p, offset);
    if (storage)
        *storage = value;
}

static void asc0_reset_hold(Object *obj, ResetType _type) {
    C166Asc0 *p = C166_ASC0(obj);

    timer_del(p->tx_timer);
    timer_del(p->loopback_timer);
    p->tx = (Asc0Frame) { };
    p->is_tx_active = false;
    p->is_tbuf_full = false;
    p->receiver_start_ns = 0;
    p->rbuf = 0;
    p->is_rbuf_full = false;
    p->tbuf = 0;
    p->bg = 0;
    p->fdv = 0;
    p->pmw = 0;
    p->rxfcon = 0;
    p->txfcon = 0;
    p->tmo = 0;
    p->pisel = 0;
    p->con = 0;
    p->abcon = 0;
    p->fccon = 0;
    qemu_irq_raise(p->txd);
}

static void asc0_realize(DeviceState *dev, Error **errp) {
    C166Asc0 *p = C166_ASC0(dev);

    if (!p->line_baud)
        error_setg(errp, "property 'line-baud' must not be zero");
}

static void asc0_init(Object *obj) {
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
    };
    C166Asc0 *p = C166_ASC0(obj);
    DeviceState *dev = DEVICE(obj);

    p->clock = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    p->tx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, asc0_end_transmit, p);
    p->loopback_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, asc0_end_loopback, p);
    p->is_tx_pin_connected = true;
    qdev_init_gpio_in_named(dev, asc0_connect_tx_pin, "TXD_EN", 1);
    qdev_init_gpio_out_named(dev, p->irqs, "irq", ASC0_IRQ_COUNT);
    qdev_init_gpio_out_named(dev, &p->txd, "TXD", 1);
    qdev_init_gpio_in_named(dev, asc0_handle_rxd, "RXD", 1);

    qbus_init(&p->uart, sizeof(p->uart), TYPE_UART_BUS, dev, "UART");
    p->uart.rx_frame_ns = asc0_get_input_frame_ns;
    p->uart.rx_start = asc0_start_input;
    p->uart.receive = asc0_end_input;
    pin_group_add_bus(dev, "UART", &uart_pin_protocol, uart_lines, BUS(&p->uart));
}

static const VMStateDescription vmstate_asc0_frame = {
    .name = "c166-asc0/frame",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_INT64(start_ns, Asc0Frame),
        VMSTATE_INT64(duration_ns, Asc0Frame),
        VMSTATE_UINT16(value, Asc0Frame),
        VMSTATE_UINT16(levels, Asc0Frame),
        VMSTATE_UINT8(bits, Asc0Frame),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_asc0 = {
    .name = TYPE_C166_ASC0,
    .version_id = 3,
    .minimum_version_id = 3,
    .fields = (const VMStateField[]) {
        VMSTATE_TIMER_PTR(tx_timer, C166Asc0),
        VMSTATE_STRUCT(tx, C166Asc0, 1, vmstate_asc0_frame, Asc0Frame),
        VMSTATE_BOOL(is_tx_active, C166Asc0),
        VMSTATE_BOOL(is_tbuf_full, C166Asc0),
        VMSTATE_BOOL(is_tx_pin_connected, C166Asc0),
        VMSTATE_STRUCT(rx, C166Asc0, 1, vmstate_asc0_frame, Asc0Frame),
        VMSTATE_TIMER_PTR(loopback_timer, C166Asc0),
        VMSTATE_UINT16(loopback_value, C166Asc0),
        VMSTATE_INT64(receiver_start_ns, C166Asc0),
        VMSTATE_UINT16(rbuf, C166Asc0),
        VMSTATE_BOOL(is_rbuf_full, C166Asc0),
        VMSTATE_UINT16(tbuf, C166Asc0),
        VMSTATE_UINT16(bg, C166Asc0),
        VMSTATE_UINT16(fdv, C166Asc0),
        VMSTATE_UINT16(pmw, C166Asc0),
        VMSTATE_UINT16(rxfcon, C166Asc0),
        VMSTATE_UINT16(txfcon, C166Asc0),
        VMSTATE_UINT16(tmo, C166Asc0),
        VMSTATE_UINT16(pisel, C166Asc0),
        VMSTATE_UINT16(con, C166Asc0),
        VMSTATE_UINT16(abcon, C166Asc0),
        VMSTATE_UINT16(fccon, C166Asc0),
        VMSTATE_END_OF_LIST()
    }
};

static const Property asc0_properties[] = {
    DEFINE_PROP_UINT32("line-baud", C166Asc0, line_baud, 115200),
};

static void asc0_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);
    DeviceClass *dc = DEVICE_CLASS(oc);

    mc->regs = &c166_usart_debug_regs;
    mc->read = asc0_read;
    mc->write = asc0_write;
    PIN_LEVEL_SOURCE_CLASS(oc)->get_level = asc0_get_output_level;
    PIN_LEVEL_SOURCE_CLASS(oc)->get_input_level = asc0_get_input_level;
    RESETTABLE_CLASS(oc)->phases.hold = asc0_reset_hold;
    dc->realize = asc0_realize;
    dc->vmsd = &vmstate_asc0;
    device_class_set_props(dc, asc0_properties);
}

static const TypeInfo asc0_type = {
    .name = TYPE_C166_ASC0,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Asc0),
    .instance_init = asc0_init,
    .class_init = asc0_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_PIN_LEVEL_SOURCE },
        { }
    },
};

static void asc0_register_types(void) {
    type_register_static(&asc0_type);
}

type_init(asc0_register_types)
