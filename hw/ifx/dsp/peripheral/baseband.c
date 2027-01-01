/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/gsm/iq-bus.h"

#define BASEBAND_CTRL_UNDOCUMENTED  0x0100U
#define BASEBAND_CTRL_MASK      (TEAK_BB_CTRL_BB_STOP | TEAK_BB_CTRL_CORDICON | TEAK_BB_CTRL_BB_ON | \
    TEAK_BB_CTRL_BB_ADCMODE | TEAK_BB_CTRL_BBADAP_EN | BASEBAND_CTRL_UNDOCUMENTED)
#define BASEBAND_CTRL_RESET     0x0110U
#define BASEBAND_FILTER_CTRL_MASK   (TEAK_BB_BRFILTER_CTRL_LENGTH | TEAK_BB_BRFILTER_CTRL_SCALING | \
    TEAK_BB_BRFILTER_CTRL_DECIMATION)
#define BASEBAND_WINDOW_STATUS  (TEAK_BB_STATUS_EQON | TEAK_BB_STATUS_FCON | TEAK_BB_STATUS_MONON | \
    TEAK_BB_STATUS_SCON)
#define BASEBAND_RING_WORDS     0x03C0U
#define BASEBAND_WORDS_PER_PAIR 2U
#define BASEBAND_FILTER_MAX_HALF_LENGTH 32U
#define BASEBAND_FILTER_MAX_TAPS        (BASEBAND_FILTER_MAX_HALF_LENGTH * 2U + 1U)
#define BASEBAND_FILTER_HISTORY_SIZE    (BASEBAND_FILTER_MAX_TAPS * 2U)
#define BASEBAND_FILTER_SCALING_BIAS    13U
/* MS clock cycles, measured on hardware. The filter stores I and then Q, two cycles per half-length step each. */
#define BASEBAND_SAMPLE_CYCLES  192U
#define BASEBAND_FILTER_STEP_CYCLES 2U
#define BASEBAND_I_DELAY_CYCLES 6U
#define BASEBAND_Q_DELAY_CYCLES 17U

typedef struct IfxDspBaseband IfxDspBaseband;
typedef enum BasebandIrq BasebandIrq;

/* In the order of the interrupt sources. */
enum BasebandIrq {
    BASEBAND_IRQ_HIGH,
    BASEBAND_IRQ_LOW,
    BASEBAND_IRQ_FULL,
    BASEBAND_IRQ_COUNT,
};

struct IfxDspBaseband {
    DspPeripheral peripheral;
    IQBus *iq_bus;
    qemu_irq irqs[BASEBAND_IRQ_COUNT];
    uint16_t control;
    uint16_t interrupt_pointer;
    uint16_t write_pointer;
    uint16_t status;
    uint16_t dc_offset_i;
    uint16_t dc_offset_q;
    uint16_t frequency_shift;
    uint16_t filter_control;
    uint32_t base_power;
    uint32_t adjacent_power;
    uint16_t iq_imbalance;
    /* The clock cycle since RXON at a known time; the next samples and words are counted from it. */
    int64_t grid_ns;
    uint64_t grid_cycle;
    uint32_t sample_clock_hz;
    bool receiving;
    bool capturing;
    uint64_t next_word;
    IQSample filter_sample;
    int16_t filter_history_i[BASEBAND_FILTER_HISTORY_SIZE];
    int16_t filter_history_q[BASEBAND_FILTER_HISTORY_SIZE];
    uint64_t filter_next_input_sample;
    uint8_t filter_position;
};

OBJECT_DECLARE_SIMPLE_TYPE(IfxDspBaseband, IFX_DSP_BASEBAND)

/* The signal edges lie on clock cycles, but their times are rounded to nanoseconds. */
static uint64_t baseband_ns_to_cycle(const IfxDspBaseband *p, int64_t time_ns) {
    uint64_t elapsed_ns = MAX(time_ns - p->grid_ns, 0);
    uint64_t half_cycles = muldiv64(elapsed_ns, p->sample_clock_hz * 2ULL, NANOSECONDS_PER_SECOND);

    return p->grid_cycle + (half_cycles + 1U) / 2U;
}

static int64_t baseband_cycle_to_ns(const IfxDspBaseband *p, uint64_t cycle) {
    if (cycle <= p->grid_cycle)
        return p->grid_ns;
    return p->grid_ns + (int64_t) muldiv64_round_up(cycle - p->grid_cycle, NANOSECONDS_PER_SECOND, p->sample_clock_hz);
}

static bool baseband_is_decimating(const IfxDspBaseband *p) {
    return (p->filter_control & TEAK_BB_BRFILTER_CTRL_DECIMATION) != 0;
}

static size_t baseband_filter_get_half_length(const IfxDspBaseband *p) {
    size_t half_length = (p->filter_control & TEAK_BB_BRFILTER_CTRL_LENGTH) >> TEAK_BB_BRFILTER_CTRL_LENGTH_SHIFT;

    return MIN(half_length, BASEBAND_FILTER_MAX_HALF_LENGTH);
}

/* The decimating filter gives one word per sample: I at an even sample and Q at the next one. */
static uint64_t baseband_word_to_cycle(const IfxDspBaseband *p, uint64_t word) {
    uint64_t filter_cycles = baseband_filter_get_half_length(p) * BASEBAND_FILTER_STEP_CYCLES;

    if (baseband_is_decimating(p))
        return word * BASEBAND_SAMPLE_CYCLES + filter_cycles + BASEBAND_I_DELAY_CYCLES;

    uint64_t sample_cycle = word / BASEBAND_WORDS_PER_PAIR * BASEBAND_SAMPLE_CYCLES;

    if (word % BASEBAND_WORDS_PER_PAIR == 0)
        return sample_cycle + filter_cycles + BASEBAND_I_DELAY_CYCLES;
    return sample_cycle + filter_cycles * 2U + BASEBAND_Q_DELAY_CYCLES;
}

/* A window starts with an I word. */
static uint64_t baseband_first_word_after(const IfxDspBaseband *p, uint64_t cycle) {
    uint64_t sample = cycle / BASEBAND_SAMPLE_CYCLES;
    uint64_t word = baseband_is_decimating(p) ?
        ROUND_DOWN(sample, BASEBAND_WORDS_PER_PAIR) : sample * BASEBAND_WORDS_PER_PAIR;

    while (baseband_word_to_cycle(p, word) <= cycle)
        word += BASEBAND_WORDS_PER_PAIR;
    return word;
}

static void baseband_filter_push(IfxDspBaseband *p, IQSample sample) {
    size_t mirror_position = p->filter_position + BASEBAND_FILTER_MAX_TAPS;

    p->filter_history_i[p->filter_position] = sample.i;
    p->filter_history_q[p->filter_position] = sample.q;
    p->filter_history_i[mirror_position] = sample.i;
    p->filter_history_q[mirror_position] = sample.q;
    p->filter_position = (p->filter_position + 1U) % BASEBAND_FILTER_MAX_TAPS;
}

static IQSample baseband_filter_output(IfxDspBaseband *p, size_t half_length) {
    size_t taps = half_length * 2U + 1U;
    size_t window_start = p->filter_position + BASEBAND_FILTER_MAX_TAPS - taps;
    const int16_t *window_i = &p->filter_history_i[window_start];
    const int16_t *window_q = &p->filter_history_q[window_start];
    uint16_t coefficient_base = p->peripheral.config->ram_base + BASEBAND_RING_WORDS;
    int64_t accumulator_i = 0;
    int64_t accumulator_q = 0;

    for (size_t tap = 0; tap <= half_length; tap++) {
        size_t mirror_tap = taps - tap - 1U;
        int16_t coefficient = dsp_runtime_ram_read(p->peripheral.runtime, coefficient_base + tap);
        int pair_i = window_i[tap];
        int pair_q = window_q[tap];

        if (mirror_tap != tap) {
            pair_i += window_i[mirror_tap];
            pair_q += window_q[mirror_tap];
        }
        accumulator_i += (int64_t) pair_i * coefficient;
        accumulator_q += (int64_t) pair_q * coefficient;
    }

    uint16_t filter_control = p->filter_control;
    uint32_t scaling = ((filter_control & TEAK_BB_BRFILTER_CTRL_SCALING) >>
        TEAK_BB_BRFILTER_CTRL_SCALING_SHIFT);
    uint32_t shift = BASEBAND_FILTER_SCALING_BIAS + scaling;
    int64_t output_i = (accumulator_i >> shift);
    int64_t output_q = (accumulator_q >> shift);
    IQSample sample = {
        .i = output_i < INT16_MIN ? INT16_MIN : MIN(output_i, INT16_MAX),
        .q = output_q < INT16_MIN ? INT16_MIN : MIN(output_q, INT16_MAX),
    };
    return sample;
}

static void baseband_filter_reset(IfxDspBaseband *p) {
    p->filter_sample = (IQSample) { 0, 0 };
    memset(p->filter_history_i, 0, sizeof(p->filter_history_i));
    memset(p->filter_history_q, 0, sizeof(p->filter_history_q));
    p->filter_next_input_sample = 0;
    p->filter_position = 0;
}

static void baseband_filter_advance(IfxDspBaseband *p, uint64_t target_input_sample) {
    uint64_t history_samples = BASEBAND_FILTER_MAX_TAPS - 1U;
    uint64_t first_needed = target_input_sample > history_samples ? target_input_sample - history_samples : 0;

    if (p->filter_next_input_sample < first_needed) {
        baseband_filter_reset(p);
        p->filter_next_input_sample = first_needed;
    }

    while (p->filter_next_input_sample <= target_input_sample) {
        uint64_t input_sample = p->filter_next_input_sample;
        int64_t timestamp = baseband_cycle_to_ns(p, input_sample * BASEBAND_SAMPLE_CYCLES);

        baseband_filter_push(p, iq_bus_read(p->iq_bus, timestamp, input_sample));
        p->filter_next_input_sample++;
    }
}

static IQSample baseband_filter_sample(IfxDspBaseband *p, uint64_t input_sample) {
    if (!iq_bus_has_source(p->iq_bus))
        return (IQSample) { 0, 0 };

    baseband_filter_advance(p, input_sample);
    return baseband_filter_output(p, baseband_filter_get_half_length(p));
}

static void baseband_store_word(IfxDspBaseband *p) {
    bool is_q = p->next_word % BASEBAND_WORDS_PER_PAIR != 0;

    if (!is_q) {
        uint64_t input_sample = baseband_is_decimating(p) ? p->next_word : p->next_word / BASEBAND_WORDS_PER_PAIR;
        p->filter_sample = baseband_filter_sample(p, input_sample);
    }

    uint16_t word = is_q ? p->filter_sample.q : p->filter_sample.i;

    dsp_runtime_ram_write(p->peripheral.runtime, p->peripheral.config->ram_base + p->write_pointer, word);
    p->next_word++;
    p->write_pointer = (p->write_pointer + 1U) % BASEBAND_RING_WORDS;
    if (p->write_pointer == p->interrupt_pointer)
        qemu_irq_pulse(p->irqs[BASEBAND_IRQ_FULL]);
}

static void baseband_advance(IfxDspBaseband *p, int64_t time_ns) {
    if (!p->capturing)
        return;

    uint64_t cycle = baseband_ns_to_cycle(p, time_ns);

    while (baseband_word_to_cycle(p, p->next_word) < cycle)
        baseband_store_word(p);
}

/* The DSP can be a few instructions ahead of the machine when the signal edge that ends a window comes. */
static void baseband_discard_words_from(IfxDspBaseband *p, uint64_t cycle) {
    while (p->next_word > 0 && baseband_word_to_cycle(p, p->next_word - 1U) >= cycle) {
        p->next_word--;
        p->write_pointer = (p->write_pointer + BASEBAND_RING_WORDS - 1U) % BASEBAND_RING_WORDS;
    }
}

static int64_t baseband_word_stored_ns(const IfxDspBaseband *p, uint64_t word) {
    return baseband_cycle_to_ns(p, baseband_word_to_cycle(p, word) + 1U);
}

static void baseband_arm(IfxDspBaseband *p) {
    if (!p->capturing || p->sample_clock_hz == 0) {
        timer_del(p->peripheral.background_timer);
        timer_del(p->peripheral.event_timer);
        return;
    }

    dsp_peripheral_set_timer(p->peripheral.background_timer, baseband_word_stored_ns(p, p->next_word));

    if (p->interrupt_pointer >= BASEBAND_RING_WORDS) {
        timer_del(p->peripheral.event_timer);
        return;
    }

    uint16_t last_position = (p->interrupt_pointer + BASEBAND_RING_WORDS - 1U) % BASEBAND_RING_WORDS;
    uint16_t words_before = (last_position + BASEBAND_RING_WORDS - p->write_pointer) % BASEBAND_RING_WORDS;

    dsp_peripheral_set_timer(p->peripheral.event_timer, baseband_word_stored_ns(p, p->next_word + words_before));
}

static void baseband_update(DspPeripheral *peripheral) {
    IfxDspBaseband *p = container_of(peripheral, IfxDspBaseband, peripheral);

    baseband_advance(p, dsp_time_get_ns(peripheral->time));
    baseband_arm(p);
}

static void baseband_clock_changed(DspPeripheral *peripheral) {
    IfxDspBaseband *p = container_of(peripheral, IfxDspBaseband, peripheral);
    int64_t now_ns = dsp_time_get_ns(peripheral->time);

    if (p->sample_clock_hz == peripheral->ms_clock_hz)
        return;
    p->grid_cycle = baseband_ns_to_cycle(p, now_ns);
    p->grid_ns = now_ns;
    p->sample_clock_hz = peripheral->ms_clock_hz;
}

static bool baseband_is_active(DspPeripheral *peripheral) {
    return container_of(peripheral, IfxDspBaseband, peripheral)->capturing;
}

static void baseband_update_state(IfxDspBaseband *p) {
    p->receiving = (p->status & TEAK_BB_STATUS_RXON) != 0 && (p->control & TEAK_BB_CTRL_BB_STOP) == 0;
    p->capturing = p->receiving && (p->status & BASEBAND_WINDOW_STATUS) != 0;
}

static void baseband_start_grid(IfxDspBaseband *p, int64_t now_ns) {
    p->grid_ns = now_ns;
    p->grid_cycle = 0;
    baseband_filter_reset(p);
}

static void baseband_update_capture(IfxDspBaseband *p, int64_t now_ns) {
    bool was_receiving = p->receiving;
    bool was_capturing = p->capturing;

    baseband_update_state(p);
    if (p->receiving && !was_receiving)
        baseband_start_grid(p, now_ns);
    if (p->capturing && !was_capturing) {
        p->next_word = baseband_first_word_after(p, baseband_ns_to_cycle(p, now_ns));
        if (p->write_pointer == p->interrupt_pointer)
            qemu_irq_pulse(p->irqs[BASEBAND_IRQ_FULL]);
    }
    if (was_capturing && !p->capturing)
        baseband_discard_words_from(p, baseband_ns_to_cycle(p, now_ns));
}

static uint16_t baseband_signal_to_status(IfxDspGsmSignal signal) {
    switch (signal) {
        case IFX_DSP_GSM_SIGNAL_EQON:
            return TEAK_BB_STATUS_EQON;

        case IFX_DSP_GSM_SIGNAL_MONON:
            return TEAK_BB_STATUS_MONON;

        case IFX_DSP_GSM_SIGNAL_SCON:
            return TEAK_BB_STATUS_SCON;

        case IFX_DSP_GSM_SIGNAL_FCON:
            return TEAK_BB_STATUS_FCON;

        case IFX_DSP_GSM_SIGNAL_RXON:
            return TEAK_BB_STATUS_RXON;

        default:
            return 0;
    }
}

static uint64_t baseband_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspBaseband *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_BB_CTRL:
            value = p->control;
            break;

        case TEAK_BB_INT_POINTER:
            value = p->interrupt_pointer;
            break;

        case TEAK_BB_WR_POINTER:
            baseband_update(&p->peripheral);
            value = p->write_pointer;
            break;

        case TEAK_BB_STATUS:
            value = p->status;
            break;

        case TEAK_BB_DCOFFSET_I:
            value = p->dc_offset_i;
            break;

        case TEAK_BB_DCOFFSET_Q:
            value = p->dc_offset_q;
            break;

        case TEAK_BB_FSHIFT:
            value = p->frequency_shift;
            break;

        case TEAK_BB_BRFILTER_CTRL:
            value = p->filter_control;
            break;

        case TEAK_BB_PBASE_MSB:
            value = (p->base_power >> 16) & TEAK_BB_PBASE_MSB_VALUE;
            break;

        case TEAK_BB_PBASE_LSB:
            value = p->base_power;
            break;

        case TEAK_BB_PADJ_MSB:
            value = (p->adjacent_power >> 16) & TEAK_BB_PADJ_MSB_VALUE;
            break;

        case TEAK_BB_PADJ_LSB:
            value = p->adjacent_power;
            break;

        case TEAK_BB_IQ_IMBALANCE:
            value = p->iq_imbalance;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void baseband_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspBaseband *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    baseband_advance(p, dsp_time_get_ns(p->peripheral.time));
    switch (offset) {
        case TEAK_BB_CTRL:
            p->control = value & BASEBAND_CTRL_MASK;
            baseband_update_capture(p, dsp_time_get_ns(p->peripheral.time));
            break;

        case TEAK_BB_INT_POINTER:
            p->interrupt_pointer = value & TEAK_BB_INT_POINTER_VALUE;
            break;

        case TEAK_BB_DCOFFSET_I:
            p->dc_offset_i = value;
            break;

        case TEAK_BB_DCOFFSET_Q:
            p->dc_offset_q = value;
            break;

        case TEAK_BB_FSHIFT:
            p->frequency_shift = value;
            break;

        case TEAK_BB_BRFILTER_CTRL:
            p->filter_control = value & BASEBAND_FILTER_CTRL_MASK;
            break;

        case TEAK_BB_IQ_IMBALANCE:
            p->iq_imbalance = value;
            break;
    }

    baseband_arm(p);
    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps baseband_mmio_ops = {
    .read = baseband_read,
    .write = baseband_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

void baseband_set_iq_bus(DeviceState *dev, IQBus *iq_bus) {
    IFX_DSP_BASEBAND(dev)->iq_bus = iq_bus;
}

void baseband_set_signal(DeviceState *dev, IfxDspGsmSignal signal, bool level) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(dev);
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint16_t mask = baseband_signal_to_status(signal);
    bool was_window = (p->status & BASEBAND_WINDOW_STATUS) != 0;

    baseband_advance(p, now_ns);
    if (level) {
        p->status |= mask;
    } else {
        p->status &= (uint16_t) ~mask;
    }

    if ((p->status & BASEBAND_WINDOW_STATUS) != 0 && !was_window)
        p->write_pointer = 0;
    if (signal == IFX_DSP_GSM_SIGNAL_RXON && !level) {
        uint16_t preserved_control = TEAK_BB_CTRL_BBADAP_EN;

        if (p->peripheral.hardware_version == IFX_DSP_HW_VERSION_E101)
            preserved_control |= BASEBAND_CTRL_UNDOCUMENTED;
        p->control &= preserved_control;
    }
    baseband_update_capture(p, now_ns);
    baseband_arm(p);

    if ((mask & BASEBAND_WINDOW_STATUS) != 0)
        qemu_irq_pulse(p->irqs[level ? BASEBAND_IRQ_HIGH : BASEBAND_IRQ_LOW]);
}

static void baseband_reset(DeviceState *dev) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(dev);
    const IfxDspPeripheralConfig *config = p->peripheral.config;

    p->control = BASEBAND_CTRL_RESET;
    p->interrupt_pointer = 0;
    p->write_pointer = 0;
    p->dc_offset_i = 0;
    p->dc_offset_q = 0;
    p->frequency_shift = 0;
    p->filter_control = 0;
    p->base_power = 0;
    p->adjacent_power = 0;
    p->iq_imbalance = 0;
    for (size_t i = 0; i < MIN(config->ram_size, BASEBAND_RING_WORDS); i++)
        dsp_runtime_ram_write(p->peripheral.runtime, config->ram_base + i, 0);

    /* The signals keep their levels, so an open window goes on with a new sample grid. */
    baseband_update_state(p);
    baseband_start_grid(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    p->next_word = baseband_first_word_after(p, 0);
    baseband_arm(p);
}

static void baseband_init(Object *obj) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(obj);

    for (size_t i = 0; i < ARRAY_SIZE(p->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
}

static void baseband_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &baseband_mmio_ops;
    class->update = baseband_update;
    class->clock_changed = baseband_clock_changed;
    class->is_active = baseband_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), baseband_reset);
}

static const TypeInfo baseband_info = {
    .name = TYPE_IFX_DSP_BASEBAND,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspBaseband),
    .instance_init = baseband_init,
    .class_init = baseband_class_init,
};

static void baseband_register_types(void) {
    type_register_static(&baseband_info);
}
type_init(baseband_register_types)
