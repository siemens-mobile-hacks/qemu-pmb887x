/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"

#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/gsm/iq-bus.h"

#define MODULATOR_REGISTER_COUNT    (TEAK_MOD_UNKA + 1)
#define MODULATOR_RESERVED  0x02
#define MODULATOR_RAM_WORDS (TEAK_MOD_INT_ADDR_MINT_ADDR + 1U)
/* A030, E001 and E101 read one RAM word per 384 MS clock cycles, measured on hardware. */
#define MODULATOR_MS_CYCLES_PER_WORD    384U
#define MODULATOR_SYMBOL_BIT    BIT(0)
/* RAM word read to antenna: six GSM symbols of 48/13 us. */
#define MODULATOR_OUTPUT_DELAY_NS   22154
#define E001_MOD_CTRL_RESET 0x0000
#define E001_MOD_CTRL_MASK  (TEAK_MOD_CTRL_IQSWAP | TEAK_MOD_CTRL_MSWACT)
#define E101_MOD_CTRL_RESET 0x0600
#define E101_MOD_CTRL_MASK  0x071F

typedef struct IfxDspModulator IfxDspModulator;

struct IfxDspModulator {
    DspPeripheral peripheral;
    uint16_t registers[MODULATOR_REGISTER_COUNT];
    IQBus *iq_bus;
    qemu_irq irq;
    Notifier commit_notifier;
    uint64_t word_phase;
    int64_t start_ns;
    uint64_t words_sent;
    uint16_t position;
    bool codon;
};

#define TYPE_IFX_DSP_MODULATOR "ifx-dsp-modulator"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspModulator, IFX_DSP_MODULATOR)

/* The second version has no reserved register, so the registers after it lie one word lower. */
static uint16_t modulator_get_register(const IfxDspModulator *p, hwaddr address) {
    uint16_t offset = address / sizeof(uint16_t);

    return p->peripheral.config->version == 2 && offset >= MODULATOR_RESERVED ? offset + 1 : offset;
}

static bool modulator_is_mswact_set(const IfxDspModulator *p) {
    return qatomic_read(&p->registers[TEAK_MOD_CTRL]) & TEAK_MOD_CTRL_MSWACT;
}

/* E001 sets MSTAT for MSWACT but reads RAM only while CODON is high, measured on hardware. */
static bool modulator_active(const IfxDspModulator *p) {
    bool mswact_starts_reads = p->peripheral.hardware_version != IFX_DSP_HW_VERSION_E001;

    return qatomic_read(&p->codon) || (mswact_starts_reads && modulator_is_mswact_set(p));
}

static int64_t modulator_next_word_ns(const IfxDspModulator *p) {
    uint64_t sent_cycles = p->words_sent * MODULATOR_MS_CYCLES_PER_WORD;
    uint64_t sent_ns = muldiv64(sent_cycles, NANOSECONDS_PER_SECOND, p->peripheral.ms_clock_hz);

    return p->start_ns + MODULATOR_OUTPUT_DELAY_NS + sent_ns;
}

static void modulator_read_word(IfxDspModulator *p) {
    uint16_t address = p->position;
    uint16_t word = dsp_runtime_ram_read(p->peripheral.runtime, p->peripheral.config->ram_base + address);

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

    if (!modulator_active(p) || period == 0 || p->peripheral.ms_clock_hz == 0)
        return SIZE_MAX;
    return DIV_ROUND_UP((words_before + 1U) * period - p->word_phase, p->peripheral.ms_clock_hz);
}

static void modulator_arm(IfxDspModulator *p) {
    uint16_t interrupt_distance = (uint16_t) (p->registers[TEAK_MOD_INT_ADDR] - p->position) % MODULATOR_RAM_WORDS;

    dsp_peripheral_arm_background(&p->peripheral, modulator_get_cycles_until_word(p, 0));
    dsp_peripheral_arm_event(&p->peripheral, modulator_get_cycles_until_word(p, interrupt_distance));
}

static bool modulator_is_active(DspPeripheral *peripheral) {
    return modulator_active(container_of(peripheral, IfxDspModulator, peripheral));
}

static void modulator_update(DspPeripheral *peripheral) {
    IfxDspModulator *p = container_of(peripheral, IfxDspModulator, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!modulator_active(p))
        return;
    modulator_advance(p, cycles);
    modulator_arm(p);
}

static void modulator_clock_changed(DspPeripheral *peripheral) {
    container_of(peripheral, IfxDspModulator, peripheral)->word_phase = 0;
}

static uint64_t modulator_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspModulator *p = opaque;
    uint16_t offset = modulator_get_register(p, address);
    uint16_t value = 0;

    modulator_update(&p->peripheral);
    switch (offset) {
        case TEAK_MOD_STAT:
            value = (qatomic_read(&p->codon) || modulator_is_mswact_set(p)) * TEAK_MOD_STAT_MSTAT;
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

        case TEAK_MOD_CTRL: {
            bool was_active = modulator_active(p);
            uint16_t mask = p->peripheral.hardware_version == IFX_DSP_HW_VERSION_E101 ?
                E101_MOD_CTRL_MASK : E001_MOD_CTRL_MASK;

            qatomic_set(&p->registers[offset], value & mask);
            if (!was_active && modulator_active(p))
                modulator_start(p);
            break;
        }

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
    bool was_active = modulator_active(p);

    modulator_update(&p->peripheral);
    qatomic_set(&p->codon, level != 0);
    if (!was_active && modulator_active(p))
        modulator_start(p);
    modulator_arm(p);
}

static void modulator_commit_transmit(Notifier *notifier, void *data) {
    IfxDspModulator *p = container_of(notifier, IfxDspModulator, commit_notifier);
    const int64_t *idle_until_ns = data;
    int64_t until_ns = modulator_active(p) ? modulator_next_word_ns(p) : *idle_until_ns;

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
};

static void modulator_reset(DeviceState *dev) {
    IfxDspModulator *p = IFX_DSP_MODULATOR(dev);
    uint16_t amplitude = p->peripheral.config->version == 2 ? TEAK_MODULATORv2_ACI_VALUE : TEAK_MOD_ACI_VALUE;

    memset(p->registers, 0, sizeof(p->registers));
    p->registers[TEAK_MOD_CTRL] = p->peripheral.hardware_version == IFX_DSP_HW_VERSION_E101 ?
        E101_MOD_CTRL_RESET : E001_MOD_CTRL_RESET;
    p->registers[TEAK_MOD_ACI] = amplitude;
    p->registers[TEAK_MOD_ACQ] = amplitude;
    p->word_phase = 0;
    p->start_ns = 0;
    p->words_sent = 0;
    p->position = 0;
    qatomic_set(&p->codon, false);
}

static void modulator_init(Object *obj) {
    IfxDspModulator *p = IFX_DSP_MODULATOR(obj);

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
    class->is_active = modulator_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), modulator_reset);
    device_class_set_props(DEVICE_CLASS(klass), modulator_properties);
}

static const TypeInfo modulator_info = {
    .name = TYPE_IFX_DSP_MODULATOR,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspModulator),
    .instance_init = modulator_init,
    .class_init = modulator_class_init,
};

static void modulator_register_types(void) {
    type_register_static(&modulator_info);
}
type_init(modulator_register_types)
