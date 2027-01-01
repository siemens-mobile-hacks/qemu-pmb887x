/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/gsm/iq-bus.h"

#define MODULATOR_REGISTER_COUNT    (TEAK_MOD_UNKA + 1)
#define MODULATOR_RESERVED  0x02
#define MODULATOR_RAM_WORDS (TEAK_MOD_INT_ADDR_MINT_ADDR + 1U)
/* One RAM word per 384 MS clock cycles, measured on hardware. */
#define MODULATOR_MS_CYCLES_PER_WORD    384U
#define MODULATOR_SYMBOL_BIT    BIT(0)
/* RAM word read to antenna: six GSM symbols of 48/13 us. */
#define MODULATOR_OUTPUT_DELAY_NS   22154

typedef struct IfxDspModulator IfxDspModulator;
typedef struct IfxDspModulatorClass IfxDspModulatorClass;
typedef struct ModulatorLayout ModulatorLayout;

struct ModulatorLayout {
    bool has_reserved_register;
    uint16_t amplitude_reset;
};

struct IfxDspModulator {
    DspPeripheral peripheral;
    const ModulatorLayout *layout;
    uint16_t ctrl_reset;
    uint16_t ctrl_mask;
    bool mswact_starts_reads;
    uint16_t registers[MODULATOR_REGISTER_COUNT];
    IQBus *iq_bus;
    qemu_irq irq;
    Notifier commit_notifier;
    uint64_t word_phase;
    int64_t start_ns;
    uint64_t words_sent;
    uint16_t position;
    bool codon_input;
    /* Both follow their inputs only with the MS clock. */
    bool codon;
    bool reading;
};

struct IfxDspModulatorClass {
    DspPeripheralClass parent_class;
    const ModulatorLayout *layout;
};

#define TYPE_IFX_DSP_MODULATOR      "ifx-dsp-modulator"
#define TYPE_IFX_DSP_MODULATOR_V2   "ifx-dsp-modulator-v2"
OBJECT_DECLARE_TYPE(IfxDspModulator, IfxDspModulatorClass, IFX_DSP_MODULATOR)

static const ModulatorLayout MODULATOR_V1_LAYOUT = {
    .has_reserved_register = true,
    .amplitude_reset = TEAK_MOD_ACI_VALUE,
};
static const ModulatorLayout MODULATOR_V2_LAYOUT = {
    .has_reserved_register = false,
    .amplitude_reset = TEAK_MODULATORv2_ACI_VALUE,
};

/* Without the reserved register the registers after it lie one word lower. */
static uint16_t modulator_get_register(const IfxDspModulator *p, hwaddr address) {
    uint16_t offset = address / sizeof(uint16_t);

    return !p->layout->has_reserved_register && offset >= MODULATOR_RESERVED ? offset + 1 : offset;
}

static bool modulator_is_mswact_set(const IfxDspModulator *p) {
    return (p->registers[TEAK_MOD_CTRL] & TEAK_MOD_CTRL_MSWACT) != 0;
}

static int64_t modulator_next_word_ns(const IfxDspModulator *p) {
    uint64_t sent_cycles = p->words_sent * MODULATOR_MS_CYCLES_PER_WORD;
    uint64_t sent_ns = muldiv64(sent_cycles, NANOSECONDS_PER_SECOND, p->peripheral.ms_clock_hz);

    return p->start_ns + MODULATOR_OUTPUT_DELAY_NS + sent_ns;
}

static void modulator_read_word(IfxDspModulator *p) {
    uint16_t address = p->position;
    uint16_t word = p->peripheral.ram[address];

    iq_bus_transmit(p->iq_bus, modulator_next_word_ns(p), (word & MODULATOR_SYMBOL_BIT) != 0);
    p->words_sent++;
    p->position = (p->position + 1U) % MODULATOR_RAM_WORDS;
    if (address == p->registers[TEAK_MOD_INT_ADDR])
        qemu_irq_pulse(p->irq);
}

static void modulator_start(IfxDspModulator *p) {
    p->position = 0;
    p->word_phase = 0;
    p->start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->words_sent = 0;
    modulator_read_word(p);
}

static void modulator_sample_inputs(IfxDspModulator *p) {
    if (p->peripheral.ms_clock_hz == 0)
        return;

    bool was_reading = p->reading;

    p->codon = p->codon_input;
    p->reading = p->codon || (p->mswact_starts_reads && modulator_is_mswact_set(p));
    if (p->reading && !was_reading)
        modulator_start(p);
}

static uint64_t modulator_word_phase_period(const IfxDspModulator *p) {
    return (uint64_t) p->peripheral.clock_hz * MODULATOR_MS_CYCLES_PER_WORD;
}

static void modulator_advance(IfxDspModulator *p, size_t cycles) {
    uint64_t period = modulator_word_phase_period(p);

    if (period == 0)
        return;

    p->word_phase += (uint64_t) cycles * p->peripheral.ms_clock_hz;
    while (p->word_phase >= period) {
        p->word_phase -= period;
        modulator_read_word(p);
    }
}

static size_t modulator_get_cycles_until_word(const IfxDspModulator *p, size_t words_before) {
    uint64_t period = modulator_word_phase_period(p);

    if (!p->reading || period == 0 || p->peripheral.ms_clock_hz == 0)
        return SIZE_MAX;
    return DIV_ROUND_UP((words_before + 1U) * period - p->word_phase, p->peripheral.ms_clock_hz);
}

static void modulator_arm(IfxDspModulator *p) {
    uint16_t interrupt_distance = (uint16_t) (p->registers[TEAK_MOD_INT_ADDR] - p->position) % MODULATOR_RAM_WORDS;

    dsp_peripheral_arm_background(&p->peripheral, modulator_get_cycles_until_word(p, 0));
    dsp_peripheral_arm_event(&p->peripheral, modulator_get_cycles_until_word(p, interrupt_distance));
}

static void modulator_update(DspPeripheral *peripheral) {
    IfxDspModulator *p = container_of(peripheral, IfxDspModulator, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!p->reading)
        return;
    modulator_advance(p, cycles);
    modulator_arm(p);
}

static void modulator_clock_changed(DspPeripheral *peripheral) {
    IfxDspModulator *p = container_of(peripheral, IfxDspModulator, peripheral);

    p->word_phase = 0;
    p->start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->words_sent = 1;
    modulator_sample_inputs(p);
}

static uint64_t modulator_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspModulator *p = opaque;
    uint16_t offset = modulator_get_register(p, address);
    uint16_t value = 0;

    modulator_update(&p->peripheral);
    switch (offset) {
        case TEAK_MOD_STAT:
            value = (p->codon || modulator_is_mswact_set(p)) * TEAK_MOD_STAT_MSTAT;
            break;

        case MODULATOR_RESERVED:
            value = 0;
            break;

        default:
            value = offset < ARRAY_SIZE(p->registers) ? p->registers[offset] : 0;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, address / sizeof(uint16_t), value, false);
    return value;
}

static void modulator_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspModulator *p = opaque;
    uint16_t offset = modulator_get_register(p, address);

    modulator_update(&p->peripheral);
    switch (offset) {
        case TEAK_MOD_STAT:
        case MODULATOR_RESERVED:
            break;

        case TEAK_MOD_CTRL:
            p->registers[offset] = value & p->ctrl_mask;
            modulator_sample_inputs(p);
            break;

        case TEAK_MOD_INT_ADDR:
            p->registers[offset] = value & TEAK_MOD_INT_ADDR_MINT_ADDR;
            break;

        case TEAK_MOD_OCI:
        case TEAK_MOD_OCQ:
        case TEAK_MOD_FC:
            p->registers[offset] = value & TEAK_MOD_OCI_VALUE;
            break;

        case TEAK_MOD_ACI:
        case TEAK_MOD_ACQ:
            p->registers[offset] = value & TEAK_MOD_ACI_VALUE;
            break;

        default:
            if (offset < ARRAY_SIZE(p->registers))
                p->registers[offset] = value;
            break;
    }

    modulator_arm(p);
    dsp_peripheral_debug_io(&p->peripheral, address / sizeof(uint16_t), value, true);
}

static const MemoryRegionOps modulator_mmio_ops = {
    .read = modulator_read,
    .write = modulator_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void modulator_handle_codon(void *opaque, int _n, int level) {
    IfxDspModulator *p = opaque;

    modulator_update(&p->peripheral);
    p->codon_input = level != 0;
    modulator_sample_inputs(p);
    modulator_arm(p);
}

static void modulator_commit_transmit(Notifier *notifier, void *data) {
    IfxDspModulator *p = container_of(notifier, IfxDspModulator, commit_notifier);
    const int64_t *idle_until_ns = data;
    bool has_next_word = p->reading && p->peripheral.ms_clock_hz != 0;
    int64_t until_ns = has_next_word ? modulator_next_word_ns(p) : *idle_until_ns;

    iq_bus_transmit_until(p->iq_bus, until_ns);
}

static void modulator_realize(DspPeripheral *peripheral) {
    IfxDspModulator *p = container_of(peripheral, IfxDspModulator, peripheral);

    p->commit_notifier.notify = modulator_commit_transmit;
    notifier_list_add(&peripheral->time->commit_notifiers, &p->commit_notifier);
}

static void modulator_unrealize(DspPeripheral *peripheral) {
    notifier_remove(&container_of(peripheral, IfxDspModulator, peripheral)->commit_notifier);
}

static const Property modulator_properties[] = {
    DEFINE_PROP_LINK("iq-bus", IfxDspModulator, iq_bus, TYPE_IQ_BUS, IQBus *),
    DEFINE_PROP_UINT16("ctrl-reset", IfxDspModulator, ctrl_reset, 0),
    DEFINE_PROP_UINT16("ctrl-mask", IfxDspModulator, ctrl_mask, TEAK_MOD_CTRL_IQSWAP | TEAK_MOD_CTRL_MSWACT),
    /* Without it MSWACT only sets MSTAT, and the RAM is read only while CODON is high. */
    DEFINE_PROP_BOOL("mswact-starts-reads", IfxDspModulator, mswact_starts_reads, true),
};

static void modulator_reset(DeviceState *dev) {
    IfxDspModulator *p = IFX_DSP_MODULATOR(dev);

    memset(p->registers, 0, sizeof(p->registers));
    p->registers[TEAK_MOD_CTRL] = p->ctrl_reset;
    p->registers[TEAK_MOD_ACI] = p->layout->amplitude_reset;
    p->registers[TEAK_MOD_ACQ] = p->layout->amplitude_reset;
    p->word_phase = 0;
    p->start_ns = 0;
    p->words_sent = 0;
    p->position = 0;
    p->codon = false;
    p->reading = false;
    /* The TPU keeps the level of CODON, so a transmission starts again. */
    modulator_sample_inputs(p);
}

static void modulator_init(Object *obj) {
    IfxDspModulator *p = IFX_DSP_MODULATOR(obj);

    p->layout = IFX_DSP_MODULATOR_GET_CLASS(obj)->layout;
    qdev_init_gpio_in_named(DEVICE(obj), modulator_handle_codon, "CODON", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irq, "IRQ", 1);
}

static void modulator_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &modulator_mmio_ops;
    class->realize = modulator_realize;
    class->unrealize = modulator_unrealize;
    class->update = modulator_update;
    class->clock_changed = modulator_clock_changed;
    IFX_DSP_MODULATOR_CLASS(klass)->layout = &MODULATOR_V1_LAYOUT;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), modulator_reset);
    device_class_set_props(DEVICE_CLASS(klass), modulator_properties);
}

static void modulator_v2_class_init(ObjectClass *klass, const void *_data) {
    IFX_DSP_MODULATOR_CLASS(klass)->layout = &MODULATOR_V2_LAYOUT;
}

static const TypeInfo modulator_info = {
    .name = TYPE_IFX_DSP_MODULATOR,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspModulator),
    .instance_init = modulator_init,
    .class_size = sizeof(IfxDspModulatorClass),
    .class_init = modulator_class_init,
};

static const TypeInfo modulator_v2_info = {
    .name = TYPE_IFX_DSP_MODULATOR_V2,
    .parent = TYPE_IFX_DSP_MODULATOR,
    .class_init = modulator_v2_class_init,
};

static void modulator_register_types(void) {
    type_register_static(&modulator_info);
    type_register_static(&modulator_v2_info);
}
type_init(modulator_register_types)
