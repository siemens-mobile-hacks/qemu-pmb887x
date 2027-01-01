/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "hw/core/qdev-properties.h"
#include "hw/gsm/iq-bus.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define BASEBAND_SAMPLE_CYCLES  384
#define BASEBAND_WORDS_PER_SAMPLE   2
#define BASEBAND_ADDRESS_MASK   TEAK_BASEBANDv2_WR_POINTER_VALUE
#define BASEBAND_REGISTER_COUNT (TEAK_BASEBANDv2_SC_END + 1)
#define BASEBAND_WINDOW_COUNT   5

typedef enum BasebandIrq BasebandIrq;
typedef struct BasebandInput BasebandInput;
typedef struct BasebandWindow BasebandWindow;
typedef struct IfxDspBasebandV2 IfxDspBasebandV2;

enum BasebandIrq {
    BASEBAND_IRQ_EQPOS,
    BASEBAND_IRQ_FCPOS,
    BASEBAND_IRQ_SCFULL,
    BASEBAND_IRQ_EQDONE,
    BASEBAND_IRQ_FCDONE,
    BASEBAND_IRQ_MONDONE,
    BASEBAND_IRQ_MON2DONE,
    BASEBAND_IRQ_COUNT,
};

/* The registers with the addresses of the buffer; the position register is 0 without a position interrupt. */
struct BasebandWindow {
    const char *signal;
    uint16_t status;
    uint8_t start_register;
    uint8_t position_register;
    uint8_t end_register;
    BasebandIrq position_irq;
    BasebandIrq end_irq;
    /* The end address stops the receiver, the other buffers wrap there. */
    bool stops_at_end;
};

struct BasebandInput {
    IfxDspBasebandV2 *receiver;
    const BasebandWindow *window;
};

struct IfxDspBasebandV2 {
    DspPeripheral peripheral;
    IQBus *iq_bus;
    MemoryRegion *x_ram;
    uint16_t *x_words;
    size_t x_word_count;
    BasebandInput inputs[BASEBAND_WINDOW_COUNT];
    qemu_irq irqs[BASEBAND_IRQ_COUNT];
    uint16_t registers[BASEBAND_REGISTER_COUNT];
    uint16_t pointer;
    /* A write to the control register allows the receiver to run in the next windows. */
    bool is_enabled;
    bool is_receiver_on;
    bool is_running;
    const BasebandWindow *window;
    int64_t start_ns;
    /* Since the start of the window, negative while the DSP is behind it. */
    int64_t cycles;
    uint64_t samples;
};

#define TYPE_IFX_DSP_BASEBAND_V2    "ifx-dsp-baseband-v2"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspBasebandV2, IFX_DSP_BASEBAND_V2)

static const BasebandWindow BASEBAND_WINDOWS[BASEBAND_WINDOW_COUNT] = {
    {
        .signal = "EQON",
        .status = TEAK_BASEBANDv2_CTRL_EQON,
        .start_register = TEAK_BASEBANDv2_EQ_START,
        .position_register = TEAK_BASEBANDv2_EQ_INT,
        .end_register = TEAK_BASEBANDv2_EQ_END,
        .position_irq = BASEBAND_IRQ_EQPOS,
        .end_irq = BASEBAND_IRQ_EQDONE,
    },
    {
        .signal = "FCON",
        .status = TEAK_BASEBANDv2_CTRL_FCON,
        .start_register = TEAK_BASEBANDv2_FC_START,
        .position_register = TEAK_BASEBANDv2_FC_INT,
        .end_register = TEAK_BASEBANDv2_FC_END,
        .position_irq = BASEBAND_IRQ_FCPOS,
        .end_irq = BASEBAND_IRQ_FCDONE,
    },
    {
        .signal = "MONON",
        .status = TEAK_BASEBANDv2_CTRL_MONON,
        .start_register = TEAK_BASEBANDv2_MON_START,
        .end_register = TEAK_BASEBANDv2_MON_END,
        .end_irq = BASEBAND_IRQ_MONDONE,
    },
    {
        .signal = "MONON2",
        .status = TEAK_BASEBANDv2_CTRL_MONON,
        .start_register = TEAK_BASEBANDv2_MON_START,
        .end_register = TEAK_BASEBANDv2_MON_END,
        .end_irq = BASEBAND_IRQ_MON2DONE,
    },
    {
        .signal = "SCON",
        .status = TEAK_BASEBANDv2_CTRL_SCON,
        .start_register = TEAK_BASEBANDv2_SC_START,
        .end_register = TEAK_BASEBANDv2_SC_END,
        .end_irq = BASEBAND_IRQ_SCFULL,
        .stops_at_end = true,
    },
};

static void baseband_v2_store_word(IfxDspBasebandV2 *p, uint16_t value) {
    const BasebandWindow *window = p->window;

    if (p->pointer < p->x_word_count)
        p->x_words[p->pointer] = value;
    p->pointer = (p->pointer + 1) & BASEBAND_ADDRESS_MASK;
    if (window->position_register && p->pointer == p->registers[window->position_register])
        qemu_irq_pulse(p->irqs[window->position_irq]);
    if (p->pointer != p->registers[window->end_register])
        return;
    if (window->stops_at_end) {
        p->is_running = false;
        qemu_irq_pulse(p->irqs[window->end_irq]);
    } else {
        p->pointer = p->registers[window->start_register];
    }
}

static void baseband_v2_store_sample(IfxDspBasebandV2 *p) {
    uint64_t offset_ns = muldiv64(p->samples * BASEBAND_SAMPLE_CYCLES, NANOSECONDS_PER_SECOND, p->peripheral.clock_hz);
    IQSample sample = { 0, 0 };

    if (iq_bus_has_source(p->iq_bus))
        sample = iq_bus_read(p->iq_bus, p->start_ns + offset_ns, p->samples);
    p->samples++;
    baseband_v2_store_word(p, sample.i);
    if (p->is_running)
        baseband_v2_store_word(p, sample.q);
}

static void baseband_v2_advance(IfxDspBasebandV2 *p, int64_t cycles) {
    p->cycles += cycles;
    while (p->is_running && p->cycles >= (int64_t) ((p->samples + 1) * BASEBAND_SAMPLE_CYCLES))
        baseband_v2_store_sample(p);
}

static uint16_t baseband_v2_get_distance(const IfxDspBasebandV2 *p, uint16_t address) {
    const BasebandWindow *window = p->window;
    uint16_t start = p->registers[window->start_register];
    uint16_t end = p->registers[window->end_register];

    if (address <= p->pointer && end > p->pointer)
        return (end - p->pointer) + (address - start);
    return (address - p->pointer) & BASEBAND_ADDRESS_MASK;
}

/* The words until the next interrupt that the receiver raises by itself, 0 without one. */
static uint16_t baseband_v2_get_words_until_interrupt(const IfxDspBasebandV2 *p) {
    const BasebandWindow *window = p->window;

    if (window->position_register)
        return baseband_v2_get_distance(p, p->registers[window->position_register]);
    if (window->stops_at_end)
        return baseband_v2_get_distance(p, p->registers[window->end_register]);
    return 0;
}

static size_t baseband_v2_get_cycles_until_sample(const IfxDspBasebandV2 *p, uint64_t count) {
    return (int64_t) ((p->samples + count) * BASEBAND_SAMPLE_CYCLES) - p->cycles;
}

static void baseband_v2_arm(IfxDspBasebandV2 *p) {
    size_t sample_cycles = SIZE_MAX;
    size_t interrupt_cycles = SIZE_MAX;

    if (p->is_running) {
        uint16_t words = baseband_v2_get_words_until_interrupt(p);

        sample_cycles = baseband_v2_get_cycles_until_sample(p, 1);
        if (words != 0)
            interrupt_cycles = baseband_v2_get_cycles_until_sample(p, DIV_ROUND_UP(words, BASEBAND_WORDS_PER_SAMPLE));
    }
    dsp_peripheral_arm_background(&p->peripheral, sample_cycles);
    dsp_peripheral_arm_event(&p->peripheral, interrupt_cycles);
}

static void baseband_v2_update(DspPeripheral *peripheral) {
    IfxDspBasebandV2 *p = container_of(peripheral, IfxDspBasebandV2, peripheral);

    baseband_v2_advance(p, dsp_peripheral_take_cycles(peripheral));
    baseband_v2_arm(p);
}

static bool baseband_v2_is_active(DspPeripheral *peripheral) {
    return container_of(peripheral, IfxDspBasebandV2, peripheral)->is_running;
}

/* The signals change in the virtual time of the machine, which the DSP reaches later. */
static int64_t baseband_v2_get_cycles_until(const IfxDspBasebandV2 *p, int64_t time_ns) {
    int64_t delay_ns = time_ns - dsp_time_get_ns(p->peripheral.time);

    return muldiv64(MAX(delay_ns, 0), p->peripheral.clock_hz, NANOSECONDS_PER_SECOND);
}

static void baseband_v2_stop(IfxDspBasebandV2 *p, int64_t now_ns) {
    if (!p->is_running)
        return;
    baseband_v2_advance(p, baseband_v2_get_cycles_until(p, now_ns));
    if (!p->is_running)
        return;
    p->is_running = false;
    if (!p->window->stops_at_end)
        qemu_irq_pulse(p->irqs[p->window->end_irq]);
}

static void baseband_v2_open_window(IfxDspBasebandV2 *p, const BasebandWindow *window, int64_t now_ns) {
    p->window = window;
    if (!p->is_enabled || !p->is_receiver_on || p->peripheral.clock_hz == 0)
        return;
    p->is_running = true;
    p->pointer = p->registers[window->start_register];
    p->start_ns = now_ns;
    p->cycles = -baseband_v2_get_cycles_until(p, now_ns);
    p->samples = 0;
}

static void baseband_v2_handle_window(void *opaque, int _n, int level) {
    const BasebandInput *input = opaque;
    IfxDspBasebandV2 *p = input->receiver;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    baseband_v2_update(&p->peripheral);
    if (level) {
        baseband_v2_stop(p, now_ns);
        baseband_v2_open_window(p, input->window, now_ns);
    } else if (input->window == p->window) {
        baseband_v2_stop(p, now_ns);
        p->window = NULL;
    }
    baseband_v2_arm(p);
}

static void baseband_v2_handle_receiver(void *opaque, int _n, int level) {
    IfxDspBasebandV2 *p = opaque;

    baseband_v2_update(&p->peripheral);
    p->is_receiver_on = level;
    if (!level)
        baseband_v2_stop(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    baseband_v2_arm(p);
}

static uint64_t baseband_v2_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspBasebandV2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    baseband_v2_update(&p->peripheral);
    switch (offset) {
        case TEAK_BASEBANDv2_CTRL:
            value = p->is_running ? TEAK_BASEBANDv2_CTRL_RXON : 0;
            if (p->window)
                value |= p->window->status;
            break;

        case TEAK_BASEBANDv2_WR_POINTER:
            value = p->pointer;
            break;

        default:
            value = p->registers[offset];
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void baseband_v2_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspBasebandV2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    baseband_v2_update(&p->peripheral);
    switch (offset) {
        case TEAK_BASEBANDv2_CTRL:
            p->is_enabled = (value & TEAK_BASEBANDv2_CTRL_RXON) != 0;
            if (!p->is_enabled)
                p->is_running = false;
            break;

        case TEAK_BASEBANDv2_WR_POINTER:
            break;

        default:
            p->registers[offset] = value & BASEBAND_ADDRESS_MASK;
            break;
    }
    baseband_v2_arm(p);
}

static const MemoryRegionOps baseband_v2_mmio_ops = {
    .read = baseband_v2_read,
    .write = baseband_v2_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void baseband_v2_realize(DspPeripheral *peripheral) {
    IfxDspBasebandV2 *p = container_of(peripheral, IfxDspBasebandV2, peripheral);

    p->x_words = memory_region_get_ram_ptr(p->x_ram);
    p->x_word_count = memory_region_size(p->x_ram) / sizeof(uint16_t);
}

static void baseband_v2_reset(DeviceState *dev) {
    IfxDspBasebandV2 *p = IFX_DSP_BASEBAND_V2(dev);

    memset(p->registers, 0, sizeof(p->registers));
    p->pointer = 0;
    p->is_enabled = false;
    p->is_running = false;
    p->cycles = 0;
    p->samples = 0;
    baseband_v2_arm(p);
}

static void baseband_v2_init(Object *obj) {
    static const char *const IRQ_NAMES[BASEBAND_IRQ_COUNT] = {
        [BASEBAND_IRQ_EQPOS] = "EQPOS",
        [BASEBAND_IRQ_FCPOS] = "FCPOS",
        [BASEBAND_IRQ_SCFULL] = "SCFULL",
        [BASEBAND_IRQ_EQDONE] = "EQDONE",
        [BASEBAND_IRQ_FCDONE] = "FCDONE",
        [BASEBAND_IRQ_MONDONE] = "MONDONE",
        [BASEBAND_IRQ_MON2DONE] = "MON2DONE",
    };
    DeviceState *dev = DEVICE(obj);
    IfxDspBasebandV2 *p = IFX_DSP_BASEBAND_V2(obj);

    for (size_t i = 0; i < ARRAY_SIZE(BASEBAND_WINDOWS); i++) {
        const BasebandWindow *window = &BASEBAND_WINDOWS[i];

        p->inputs[i] = (BasebandInput) { p, window };
        qdev_init_gpio_in_named_with_opaque(dev, baseband_v2_handle_window, &p->inputs[i], window->signal, 1);
    }
    qdev_init_gpio_in_named(dev, baseband_v2_handle_receiver, "RXON", 1);
    for (size_t i = 0; i < ARRAY_SIZE(IRQ_NAMES); i++)
        qdev_init_gpio_out_named(dev, &p->irqs[i], IRQ_NAMES[i], 1);
}

static const Property baseband_v2_properties[] = {
    DEFINE_PROP_LINK("iq-bus", IfxDspBasebandV2, iq_bus, TYPE_IQ_BUS, IQBus *),
    DEFINE_PROP_LINK("x-ram", IfxDspBasebandV2, x_ram, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void baseband_v2_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &baseband_v2_mmio_ops;
    class->realize = baseband_v2_realize;
    class->update = baseband_v2_update;
    class->is_active = baseband_v2_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), baseband_v2_reset);
    device_class_set_props(DEVICE_CLASS(klass), baseband_v2_properties);
}

static const TypeInfo baseband_v2_info = {
    .name = TYPE_IFX_DSP_BASEBAND_V2,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspBasebandV2),
    .instance_init = baseband_v2_init,
    .class_init = baseband_v2_class_init,
};

static void baseband_v2_register_types(void) {
    type_register_static(&baseband_v2_info);
}
type_init(baseband_v2_register_types)
