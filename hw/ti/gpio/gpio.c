/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_GPIO "ti-gpio"
OBJECT_DECLARE_SIMPLE_TYPE(TiGpio, TI_GPIO)

#define GPIO_LINES 16
/* SPRU679A section 1.2: an input reaches DATA_INPUT_REG four clock cycles after the pin changes. */
#define GPIO_INPUT_SYNC_CYCLES 4

/* SPRU679A Tables 2-8 */
#define GPIO_DATA_OUTPUT_RESET          0xFFFF
#define GPIO_DIRECTION_CONTROL_RESET    0xFFFF
#define GPIO_INTERRUPT_CONTROL_RESET    0xFFFF
#define GPIO_INTERRUPT_MASK_RESET       0xFFFF
#define GPIO_PIN_CONTROL_RESET          0xFFFF

typedef struct TiGpioLine TiGpioLine;

struct TiGpioLine {
    TiGpio *gpio;
    int index;
};

/*
 * The MPU GPIO and the pin control register. A pin that PIN_CONTROL_REG gives to the DSP follows the DSP GPIO, which
 * has no model: with its reset values the pin stays an input.
 */
struct TiGpio {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq irq;
    qemu_irq lines[GPIO_LINES];
    TiGpioLine inputs[GPIO_LINES];
    QEMUTimer *input_sync_timer;

    uint16_t pin_levels;
    int64_t pin_levels_stable_ns;
    uint16_t data_input;
    uint16_t data_output;
    uint16_t direction_control;
    uint16_t interrupt_control;
    uint16_t interrupt_mask;
    uint16_t interrupt_status;
    uint16_t pin_control;
};

static void gpio_update_irq(TiGpio *p) {
    qemu_set_irq(p->irq, p->interrupt_status & ~p->interrupt_mask & p->pin_control);
}

static void gpio_update_lines(TiGpio *p) {
    uint16_t outputs = p->pin_control & ~p->direction_control;

    for (int i = 0; i < GPIO_LINES; i++)
        qemu_set_irq(p->lines[i], (outputs & BIT(i)) ? extract32(p->data_output, i, 1) : PIN_NET_RELEASED);
}

/* SPRU679A Table 5: an MPU input requests an interrupt on the transition INTERRUPT_CONTROL_REG selects. */
static void gpio_capture_inputs(TiGpio *p) {
    uint16_t changed = p->data_input ^ p->pin_levels;
    uint16_t rising = changed & p->pin_levels;
    uint16_t falling = changed & ~p->pin_levels;
    uint16_t edges = (rising & p->interrupt_control) | (falling & ~p->interrupt_control);

    p->data_input = p->pin_levels;
    p->interrupt_status |= edges & p->direction_control & p->pin_control;
    gpio_update_irq(p);
}

static int64_t gpio_get_capture_ns(TiGpio *p) {
    return p->pin_levels_stable_ns + clock_ticks_to_ns(p->clk, GPIO_INPUT_SYNC_CYCLES);
}

/*
 * The synchronizer captures the pins once they have been stable for its delay and ignores shorter glitches. Every
 * pin change and register access first applies the capture that is due, so the order of guest events decides.
 */
static void gpio_sync_inputs(TiGpio *p) {
    bool is_due = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= gpio_get_capture_ns(p);

    if (clock_get_hz(p->clk) && p->data_input != p->pin_levels && is_due)
        gpio_capture_inputs(p);
}

static void gpio_schedule_capture(TiGpio *p) {
    if (!clock_get_hz(p->clk) || p->data_input == p->pin_levels) {
        timer_del(p->input_sync_timer);
        return;
    }
    timer_mod_ns(p->input_sync_timer, gpio_get_capture_ns(p));
}

static void gpio_handle_capture_timer(void *opaque) {
    gpio_sync_inputs(opaque);
}

static void gpio_restart_input_sync(TiGpio *p) {
    p->pin_levels_stable_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    gpio_schedule_capture(p);
}

static void gpio_handle_line(void *opaque, int _n, int level) {
    TiGpioLine *line = opaque;
    TiGpio *p = line->gpio;

    gpio_sync_inputs(p);
    if (extract32(p->pin_levels, line->index, 1) == level)
        return;
    p->pin_levels = deposit32(p->pin_levels, line->index, 1, level);
    gpio_restart_input_sync(p);
}

/* A capture that is due happens at the old rate; the synchronizer then counts again at the new one. */
static void gpio_clock_update(void *opaque, ClockEvent event) {
    TiGpio *p = opaque;

    if (event == ClockPreUpdate) {
        gpio_sync_inputs(p);
    } else {
        gpio_restart_input_sync(p);
    }
}

/* SPRU679A section 1.2: the MPU reads and writes only the bits of the pins it controls. */
static void gpio_write_owned(TiGpio *p, uint16_t *reg, uint16_t value) {
    *reg = (*reg & ~p->pin_control) | (value & p->pin_control);
}

static uint64_t gpio_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiGpio *p = opaque;

    gpio_sync_inputs(p);
    switch (addr) {
        case GPIO_DATA_INPUT_REG:
            return p->data_input & p->pin_control;
        case GPIO_DATA_OUTPUT_REG:
            return p->data_output;
        case GPIO_DIRECTION_CONTROL_REG:
            return p->direction_control;
        case GPIO_INTERRUPT_CONTROL_REG:
            return p->interrupt_control;
        case GPIO_INTERRUPT_MASK_REG:
            return p->interrupt_mask;
        case GPIO_INTERRUPT_STATUS_REG:
            return p->interrupt_status;
        case GPIO_PIN_CONTROL_REG:
            return p->pin_control;
        default:
            return 0;
    }
}

static void gpio_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiGpio *p = opaque;

    gpio_sync_inputs(p);
    switch (addr) {
        case GPIO_DATA_OUTPUT_REG:
            gpio_write_owned(p, &p->data_output, value);
            gpio_update_lines(p);
            break;
        case GPIO_DIRECTION_CONTROL_REG:
            gpio_write_owned(p, &p->direction_control, value);
            gpio_update_lines(p);
            break;
        case GPIO_INTERRUPT_CONTROL_REG:
            gpio_write_owned(p, &p->interrupt_control, value);
            break;
        case GPIO_INTERRUPT_MASK_REG:
            gpio_write_owned(p, &p->interrupt_mask, value);
            gpio_update_irq(p);
            break;
        /* SPRU679A Table 7: writing 1 clears a request, writing 0 leaves it. */
        case GPIO_INTERRUPT_STATUS_REG:
            p->interrupt_status &= ~(value & p->pin_control);
            gpio_update_irq(p);
            break;
        case GPIO_PIN_CONTROL_REG:
            p->pin_control = value;
            gpio_update_lines(p);
            gpio_update_irq(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps gpio_io_ops = {
    .read = gpio_io_read,
    .write = gpio_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void gpio_init(Object *obj) {
    TiGpio *p = TI_GPIO(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &gpio_io_ops, p, TYPE_TI_GPIO, GPIO_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(dev, "clk", gpio_clock_update, p, ClockPreUpdate | ClockUpdate);
    for (int i = 0; i < GPIO_LINES; i++) {
        g_autofree char *name = g_strdup_printf("GPIO%d", i);

        p->inputs[i] = (TiGpioLine) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, gpio_handle_line, &p->inputs[i], name, 1);
        qdev_init_gpio_out_named(dev, &p->lines[i], name, 1);
    }
    p->input_sync_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gpio_handle_capture_timer, p);
}

static void gpio_realize(DeviceState *dev, Error **_errp) {
    TiGpio *p = TI_GPIO(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_gpio_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* The pin levels are inputs driven by the pads; reset keeps them. */
static void gpio_reset_hold(Object *obj, ResetType _type) {
    TiGpio *p = TI_GPIO(obj);

    p->data_input = 0;
    p->data_output = GPIO_DATA_OUTPUT_RESET;
    p->direction_control = GPIO_DIRECTION_CONTROL_RESET;
    p->interrupt_control = GPIO_INTERRUPT_CONTROL_RESET;
    p->interrupt_mask = GPIO_INTERRUPT_MASK_RESET;
    p->interrupt_status = 0;
    p->pin_control = GPIO_PIN_CONTROL_RESET;
    gpio_update_lines(p);
    gpio_update_irq(p);
    gpio_restart_input_sync(p);
}

static void gpio_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = gpio_realize;
    RESETTABLE_CLASS(klass)->phases.hold = gpio_reset_hold;
}

static const TypeInfo gpio_types[] = {
    {
        .name = TYPE_TI_GPIO,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiGpio),
        .instance_init = gpio_init,
        .class_init = gpio_class_init,
    },
};

DEFINE_TYPES(gpio_types)
