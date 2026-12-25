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

#define TYPE_TI_MPUIO "ti-mpuio"
OBJECT_DECLARE_SIMPLE_TYPE(TiMpuio, TI_MPUIO)

#define MPUIO_LINES 16
#define MPUIO_KB_ROWS 8
#define MPUIO_KB_COLUMNS 8
#define MPUIO_KB_ROWS_IDLE 0xFF
/* SPRU679A Tables 14 and 16 */
#define MPUIO_IO_CNTL_RESET 0xFFFF

enum MpuioInterrupt {
    MPUIO_INTERRUPT_KBD,
    MPUIO_INTERRUPT_GPIO,
    MPUIO_INTERRUPTS,
};

typedef struct TiMpuioLine TiMpuioLine;

struct TiMpuioLine {
    TiMpuio *mpuio;
    int index;
};

struct TiMpuio {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq interrupts[MPUIO_INTERRUPTS];
    qemu_irq mpuio_lines[MPUIO_LINES];
    qemu_irq kb_columns[MPUIO_KB_COLUMNS];
    TiMpuioLine mpuio_inputs[MPUIO_LINES];
    TiMpuioLine kb_row_inputs[MPUIO_KB_ROWS];
    QEMUTimer *timer;
    bool is_held_in_reset;

    uint8_t kb_rows;
    bool is_kb_pressed;
    int64_t kb_rows_changed_ns;
    uint16_t pins;
    uint16_t debounced;
    int64_t pin_changed_ns[MPUIO_LINES];
    uint16_t gpio_events;

    uint16_t output_reg;
    uint16_t io_cntl;
    uint8_t kbc_reg;
    uint16_t gpio_event_mode;
    uint16_t gpio_int_edge;
    bool kbd_maskit;
    uint16_t gpio_maskit;
    uint16_t gpio_debouncing;
    uint16_t gpio_latch;
};

static int64_t mpuio_get_period_ns(TiMpuio *p) {
    return clock_ticks_to_ns(p->clk, 1);
}

/* SPRU679A section 2.3: a key press drives a row low; the interrupt follows the rows after one 32-kHz period. */
static bool mpuio_is_kbd_interrupt(TiMpuio *p) {
    return p->is_kb_pressed && !p->kbd_maskit;
}

static void mpuio_update_irqs(TiMpuio *p) {
    qemu_set_irq(p->interrupts[MPUIO_INTERRUPT_KBD], mpuio_is_kbd_interrupt(p));
    qemu_set_irq(p->interrupts[MPUIO_INTERRUPT_GPIO], p->gpio_events & ~p->gpio_maskit);
}

static void mpuio_update_lines(TiMpuio *p) {
    for (int i = 0; i < MPUIO_LINES; i++) {
        bool is_output = !(p->io_cntl & BIT(i));
        qemu_set_irq(p->mpuio_lines[i], is_output ? extract32(p->output_reg, i, 1) : PIN_NET_RELEASED);
    }
    /* SPRU679A section 2.3: the column outputs are open drain. */
    for (int i = 0; i < MPUIO_KB_COLUMNS; i++)
        qemu_set_irq(p->kb_columns[i], (p->kbc_reg & BIT(i)) ? PIN_NET_RELEASED : PIN_NET_LOW);
}

/* The first 32-kHz clock edge at or after @ns: edge detection runs on that clock (SPRU679A section 2.5). */
static int64_t mpuio_align_to_clock(TiMpuio *p, int64_t ns) {
    return QEMU_ALIGN_UP(ns, mpuio_get_period_ns(p));
}

/* SPRU679A Table 23: an input change counts once it has been stable for GPIO_DEBOUNCING_REG 31-us steps. */
static int64_t mpuio_get_pin_capture_ns(TiMpuio *p, int pin) {
    return mpuio_align_to_clock(p, p->pin_changed_ns[pin] + p->gpio_debouncing * mpuio_get_period_ns(p));
}

static int64_t mpuio_get_kb_filter_ns(TiMpuio *p) {
    return mpuio_align_to_clock(p, p->kb_rows_changed_ns + mpuio_get_period_ns(p));
}

/*
 * SPRU679A sections 2.4-2.7: a debounced edge of an input in the direction GPIO_INT_EDGE_REG selects is an event;
 * in event mode an edge of the selected pin latches the debounced inputs.
 */
static void mpuio_capture_pin(TiMpuio *p, int pin) {
    uint16_t bit = BIT(pin);
    bool level = p->pins & bit;
    bool is_selected_edge = level == !!(p->gpio_int_edge & bit);
    bool is_event_mode = p->gpio_event_mode & MPUIO_GPIO_EVENT_MODE_REG_SET_GPIO_EVENT_MODE;
    int event_pin = (p->gpio_event_mode & MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT) >>
        MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT_SHIFT;

    p->debounced = (p->debounced & ~bit) | (p->pins & bit);
    if (!(p->io_cntl & bit) || !is_selected_edge)
        return;
    p->gpio_events |= bit;
    if (is_event_mode && pin == event_pin)
        p->gpio_latch = p->debounced;
}

/* Applies the captures that are due at the current guest time in their order, then arms the timer for the next. */
static void mpuio_sync(TiMpuio *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool has_next = false;
    int64_t next = 0;

    if (!clock_get_hz(p->clk)) {
        timer_del(p->timer);
        return;
    }

    bool is_kb_pressed = p->kb_rows != MPUIO_KB_ROWS_IDLE;
    if (is_kb_pressed != p->is_kb_pressed) {
        int64_t due = mpuio_get_kb_filter_ns(p);
        if (now >= due) {
            p->is_kb_pressed = is_kb_pressed;
        } else {
            has_next = true;
            next = due;
        }
    }
    while (true) {
        int earliest = -1;
        int64_t earliest_due = 0;

        for (int i = 0; i < MPUIO_LINES; i++) {
            if (!((p->pins ^ p->debounced) & BIT(i)))
                continue;
            int64_t due = mpuio_get_pin_capture_ns(p, i);
            if (earliest < 0 || due < earliest_due) {
                earliest = i;
                earliest_due = due;
            }
        }
        if (earliest < 0)
            break;
        if (now < earliest_due) {
            next = has_next ? MIN(next, earliest_due) : earliest_due;
            has_next = true;
            break;
        }
        mpuio_capture_pin(p, earliest);
    }
    mpuio_update_irqs(p);
    if (has_next) {
        timer_mod_ns(p->timer, next);
    } else {
        timer_del(p->timer);
    }
}

static void mpuio_handle_timer(void *opaque) {
    mpuio_sync(opaque);
}

static void mpuio_handle_pin(void *opaque, int _n, int level) {
    TiMpuioLine *line = opaque;
    TiMpuio *p = line->mpuio;

    mpuio_sync(p);
    if (extract32(p->pins, line->index, 1) == level)
        return;
    p->pins = deposit32(p->pins, line->index, 1, level);
    p->pin_changed_ns[line->index] = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    mpuio_sync(p);
}

static void mpuio_handle_kb_row(void *opaque, int _n, int level) {
    TiMpuioLine *line = opaque;
    TiMpuio *p = line->mpuio;

    mpuio_sync(p);
    if (extract32(p->kb_rows, line->index, 1) == level)
        return;
    p->kb_rows = deposit32(p->kb_rows, line->index, 1, level);
    p->kb_rows_changed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    mpuio_sync(p);
}

/* The captures that are due happen before the 32-kHz clock changes. */
static void mpuio_clock_update(void *opaque, ClockEvent _event) {
    mpuio_sync(opaque);
}

/* SPRU679A section 2.6: masking a pin restarts its debouncing. */
static void mpuio_write_gpio_maskit(TiMpuio *p, uint16_t value) {
    uint16_t masked = value & ~p->gpio_maskit;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    for (int i = 0; i < MPUIO_LINES; i++) {
        if (masked & BIT(i))
            p->pin_changed_ns[i] = now;
    }
    p->gpio_maskit = value;
}

/* SPRU679A Table 20: the read returns the events after the mask and clears them; masked events stay. */
static uint16_t mpuio_read_gpio_int(TiMpuio *p) {
    uint16_t events = p->gpio_events & ~p->gpio_maskit;

    p->gpio_events &= ~events;
    return events;
}

static uint64_t mpuio_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiMpuio *p = opaque;
    uint64_t value = 0;

    mpuio_sync(p);
    switch (addr) {
        case MPUIO_INPUT_LATCH:
            value = p->pins;
            break;
        case MPUIO_OUTPUT_REG:
            value = p->output_reg;
            break;
        case MPUIO_IO_CNTL:
            value = p->io_cntl;
            break;
        case MPUIO_KBR_LATCH:
            value = p->kb_rows & MPUIO_KBR_LATCH_KBR_LATCH;
            break;
        case MPUIO_KBC_REG:
            value = p->kbc_reg;
            break;
        case MPUIO_GPIO_EVENT_MODE_REG:
            value = p->gpio_event_mode;
            break;
        case MPUIO_GPIO_INT_EDGE_REG:
            value = p->gpio_int_edge;
            break;
        case MPUIO_KBD_INT:
            value = mpuio_is_kbd_interrupt(p) ? MPUIO_KBD_INT_KBD_INT : 0;
            break;
        case MPUIO_GPIO_INT:
            value = mpuio_read_gpio_int(p);
            break;
        case MPUIO_KBD_MASKIT:
            value = p->kbd_maskit;
            break;
        case MPUIO_GPIO_MASKIT:
            value = p->gpio_maskit;
            break;
        case MPUIO_GPIO_DEBOUNCING_REG:
            value = p->gpio_debouncing;
            break;
        case MPUIO_GPIO_LATCH_REG:
            value = p->gpio_latch;
            break;
        default:
            break;
    }
    mpuio_update_irqs(p);
    return value;
}

static void mpuio_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiMpuio *p = opaque;

    if (p->is_held_in_reset)
        return;
    mpuio_sync(p);
    switch (addr) {
        case MPUIO_OUTPUT_REG:
            p->output_reg = value;
            break;
        case MPUIO_IO_CNTL:
            p->io_cntl = value;
            break;
        case MPUIO_KBC_REG:
            p->kbc_reg = value & MPUIO_KBC_REG_KBC_REG;
            break;
        case MPUIO_GPIO_EVENT_MODE_REG:
            p->gpio_event_mode = value;
            break;
        case MPUIO_GPIO_INT_EDGE_REG:
            p->gpio_int_edge = value;
            break;
        case MPUIO_KBD_MASKIT:
            p->kbd_maskit = value & MPUIO_KBD_MASKIT_KBD_MASKIT;
            break;
        case MPUIO_GPIO_MASKIT:
            mpuio_write_gpio_maskit(p, value);
            break;
        case MPUIO_GPIO_DEBOUNCING_REG:
            p->gpio_debouncing = value & MPUIO_GPIO_DEBOUNCING_REG_GPIO_DEBOUNCING_REG;
            break;
        default:
            break;
    }
    mpuio_update_lines(p);
    mpuio_sync(p);
}

static const MemoryRegionOps mpuio_io_ops = {
    .read = mpuio_io_read,
    .write = mpuio_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* The input levels and the captures already made are pin state; reset restores the registers. */
static void mpuio_reset(TiMpuio *p) {
    p->output_reg = 0;
    p->io_cntl = MPUIO_IO_CNTL_RESET;
    p->kbc_reg = 0;
    p->gpio_event_mode = 0;
    p->gpio_int_edge = 0;
    p->kbd_maskit = false;
    p->gpio_maskit = 0;
    p->gpio_debouncing = 0;
    p->gpio_latch = 0;
    p->gpio_events = 0;
    mpuio_update_lines(p);
    mpuio_update_irqs(p);
}

/* SPRU679A section 2.2: MPU_PER_RESET resets the module. */
static void mpuio_handle_nreset(void *opaque, int _n, int level) {
    TiMpuio *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        mpuio_reset(p);
}

static void mpuio_init_inputs(
    DeviceState *dev,
    TiMpuioLine *lines,
    int count,
    const char *prefix,
    qemu_irq_handler handler
) {
    TiMpuio *p = TI_MPUIO(dev);

    for (int i = 0; i < count; i++) {
        g_autofree char *name = g_strdup_printf("%s%d", prefix, i);

        lines[i] = (TiMpuioLine) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, handler, &lines[i], name, 1);
    }
}

static void mpuio_init(Object *obj) {
    TiMpuio *p = TI_MPUIO(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &mpuio_io_ops, p, TYPE_TI_MPUIO, MPUIO_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < MPUIO_INTERRUPTS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->interrupts[i]);
    p->clk = qdev_init_clock_in(dev, "clk", mpuio_clock_update, p, ClockPreUpdate);

    mpuio_init_inputs(dev, p->mpuio_inputs, MPUIO_LINES, "MPUIO", mpuio_handle_pin);
    mpuio_init_inputs(dev, p->kb_row_inputs, MPUIO_KB_ROWS, "KB_R", mpuio_handle_kb_row);
    for (int i = 0; i < MPUIO_LINES; i++) {
        g_autofree char *name = g_strdup_printf("MPUIO%d", i);
        qdev_init_gpio_out_named(dev, &p->mpuio_lines[i], name, 1);
    }
    for (int i = 0; i < MPUIO_KB_COLUMNS; i++) {
        g_autofree char *name = g_strdup_printf("KB_C%d", i);
        qdev_init_gpio_out_named(dev, &p->kb_columns[i], name, 1);
    }
    qdev_init_gpio_in_named(dev, mpuio_handle_nreset, "NRESET", 1);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, mpuio_handle_timer, p);
    p->kb_rows = MPUIO_KB_ROWS_IDLE;
}

static void mpuio_realize(DeviceState *dev, Error **_errp) {
    TiMpuio *p = TI_MPUIO(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_mpuio_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void mpuio_reset_hold(Object *obj, ResetType _type) {
    mpuio_reset(TI_MPUIO(obj));
}

static void mpuio_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mpuio_realize;
    RESETTABLE_CLASS(klass)->phases.hold = mpuio_reset_hold;
}

static const TypeInfo mpuio_types[] = {
    {
        .name = TYPE_TI_MPUIO,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiMpuio),
        .instance_init = mpuio_init,
        .class_init = mpuio_class_init,
    },
};

DEFINE_TYPES(mpuio_types)
