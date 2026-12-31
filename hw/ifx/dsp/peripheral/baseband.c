/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/gsm/iq-bus.h"

#define BASEBAND_CTRL_UNDOCUMENTED  0x0100U
#define BASEBAND_CTRL_MASK      (TEAK_BB_CTRL_BB_STOP | TEAK_BB_CTRL_CORDICON | TEAK_BB_CTRL_BB_ON | \
    TEAK_BB_CTRL_BB_ADCMODE | TEAK_BB_CTRL_BBADAP_EN | BASEBAND_CTRL_UNDOCUMENTED)
#define BASEBAND_FILTER_CTRL_BRCFG  TEAK_BB_BRFILTER_CTRL_DECIMATION
#define BASEBAND_FILTER_CTRL_MASK   (TEAK_BB_BRFILTER_CTRL_LENGTH | TEAK_BB_BRFILTER_CTRL_SCALING | \
    BASEBAND_FILTER_CTRL_BRCFG)
#define BASEBAND_RING_WORDS     0x03C0U
#define BASEBAND_WORDS_PER_SAMPLE   2U
#define BASEBAND_SAMPLE_CLOCK_HZ        13000000U
#define BASEBAND_NARROW_SAMPLE_CLOCK_DIVISOR    24U
#define BASEBAND_STANDARD_SAMPLE_CLOCK_DIVISOR  96U
#define BASEBAND_SAMPLE_PHASE_PARTS 8U
#define BASEBAND_JOB_PHASE_PARTS        3U
#define BASEBAND_DECIMATION_DIVISOR 2U
#define BASEBAND_FILTER_NORMAL_HALF_LENGTH  16U
#define BASEBAND_FILTER_MAX_HALF_LENGTH 32U
#define BASEBAND_FILTER_MAX_TAPS        (BASEBAND_FILTER_MAX_HALF_LENGTH * 2U + 1U)
#define BASEBAND_FILTER_HISTORY_SIZE    (BASEBAND_FILTER_MAX_TAPS * 2U)
#define BASEBAND_FILTER_SCALING_BIAS    13U
#define BASEBAND_INTERRUPT_GROUP    0U
#define BASEBAND_CTRL_RESET     0x0110U
#define BASEBAND_NO_DEADLINE        0
#define BASEBAND_NORMAL_BURST_SYMBOLS   148U
#define BASEBAND_TRAINING_START     61U
#define BASEBAND_SIGNAL_AMPLITUDE   16000

/* GSM normal-burst training sequence code 0. Payload, stealing, and tail bits are zero. */
static const char BASEBAND_TRAINING_SEQUENCE[] = "00100101110000100010010111";
static const int16_t BASEBAND_PHASE_I[] = {
    BASEBAND_SIGNAL_AMPLITUDE, 11314, 0, -11314,
    -BASEBAND_SIGNAL_AMPLITUDE, -11314, 0, 11314,
};
static const int16_t BASEBAND_PHASE_Q[] = {
    0, -11314, -BASEBAND_SIGNAL_AMPLITUDE, -11314,
    0, 11314, BASEBAND_SIGNAL_AMPLITUDE, 11314,
};

typedef struct IfxDspBaseband IfxDspBaseband;
typedef struct BasebandEvent BasebandEvent;
typedef enum BasebandIrq BasebandIrq;
typedef QTAILQ_HEAD(BasebandEventQueue, BasebandEvent) BasebandEventQueue;

/* In the order of the interrupt sources. */
enum BasebandIrq {
    BASEBAND_IRQ_HIGH,
    BASEBAND_IRQ_LOW,
    BASEBAND_IRQ_FULL,
    BASEBAND_IRQ_COUNT,
};

struct BasebandEvent {
    IfxDspGsmSignal signal;
    bool level;
    int64_t timestamp_ns;
    QTAILQ_ENTRY(BasebandEvent) entry;
};

struct IfxDspBaseband {
    DspPeripheral peripheral;
    DeviceState *interrupt;
    uint8_t normal_burst_phases[BASEBAND_NORMAL_BURST_SYMBOLS];
    uint8_t fcch_phases[BASEBAND_NORMAL_BURST_SYMBOLS];
    IQBus *iq_bus;
    qemu_irq irqs[BASEBAND_IRQ_COUNT];
    QEMUTimer *full_timer;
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
    int64_t job_start_time;
    int64_t rx_start_time;
    int64_t full_time;
    uint64_t produced_words;
    uint64_t job_first_input_sample;
    uint16_t rate_divisor;
    uint16_t job_signal;
    bool job_active;
    bool rx_active;
    uint8_t startup_pointer_reads;
    IQSample filter_sample;
    int16_t filter_history_i[BASEBAND_FILTER_HISTORY_SIZE];
    int16_t filter_history_q[BASEBAND_FILTER_HISTORY_SIZE];
    uint64_t filter_next_input_sample;
    uint8_t filter_position;
    BasebandEventQueue events;
};

OBJECT_DECLARE_SIMPLE_TYPE(IfxDspBaseband, IFX_DSP_BASEBAND)

static void baseband_clear_events(IfxDspBaseband *p) {
    BasebandEvent *event;

    while ((event = QTAILQ_FIRST(&p->events)) != NULL) {
        QTAILQ_REMOVE(&p->events, event, entry);
        g_free(event);
    }
}

static uint16_t baseband_get_output_clock_divisor(const IfxDspBaseband *p) {
    uint16_t control = qatomic_read(&p->filter_control);
    IfxDspGsmSignal signal = qatomic_read(&p->job_signal);

    if (signal == IFX_DSP_GSM_SIGNAL_MONON)
        return BASEBAND_STANDARD_SAMPLE_CLOCK_DIVISOR;

    return (control & TEAK_BB_BRFILTER_CTRL_LENGTH) != 0 ?
        BASEBAND_NARROW_SAMPLE_CLOCK_DIVISOR : BASEBAND_STANDARD_SAMPLE_CLOCK_DIVISOR;
}

static uint16_t baseband_get_input_stride(const IfxDspBaseband *p) {
    return baseband_get_output_clock_divisor(p) / BASEBAND_NARROW_SAMPLE_CLOCK_DIVISOR * qatomic_read(&p->rate_divisor);
}

static uint64_t baseband_input_samples_before(const IfxDspBaseband *p, int64_t now) {
    int64_t elapsed = MAX(now - p->rx_start_time, 0);

    if (elapsed == 0)
        return 0;

    elapsed--;
    uint64_t sample_clocks = muldiv64_round_up((uint64_t) elapsed, BASEBAND_SAMPLE_CLOCK_HZ, NANOSECONDS_PER_SECOND);
    return DIV_ROUND_UP(sample_clocks, BASEBAND_NARROW_SAMPLE_CLOCK_DIVISOR);
}

static uint64_t baseband_words_at(const IfxDspBaseband *p, int64_t now) {
    int64_t elapsed = MAX(now - qatomic_read(&p->job_start_time), 0);
    uint16_t rate_divisor = qatomic_read(&p->rate_divisor);
    uint16_t sample_clock_divisor = baseband_get_output_clock_divisor(p);
    uint64_t phase_clocks = muldiv64((uint64_t) elapsed, BASEBAND_SAMPLE_CLOCK_HZ * BASEBAND_SAMPLE_PHASE_PARTS,
        NANOSECONDS_PER_SECOND);
    /* Hardware clock probes constrain the job phase between the quarter- and half-sample boundaries. */
    uint64_t samples = (phase_clocks + sample_clock_divisor * BASEBAND_JOB_PHASE_PARTS) /
        (sample_clock_divisor * BASEBAND_SAMPLE_PHASE_PARTS);

    return samples / rate_divisor * BASEBAND_WORDS_PER_SAMPLE;
}

static bool baseband_is_normal_burst_bit(size_t symbol) {
    if (symbol < BASEBAND_TRAINING_START)
        return false;

    size_t training_symbol = symbol - BASEBAND_TRAINING_START;
    if (training_symbol >= ARRAY_SIZE(BASEBAND_TRAINING_SEQUENCE) - 1)
        return false;

    return BASEBAND_TRAINING_SEQUENCE[training_symbol] == '1';
}

static size_t baseband_filter_get_half_length(const IfxDspBaseband *p) {
    uint16_t control = qatomic_read(&p->filter_control);
    size_t half_length = ((control & TEAK_BB_BRFILTER_CTRL_LENGTH) >> TEAK_BB_BRFILTER_CTRL_LENGTH_SHIFT);
    size_t maximum = (control & BASEBAND_FILTER_CTRL_BRCFG) ?
        BASEBAND_FILTER_MAX_HALF_LENGTH : BASEBAND_FILTER_NORMAL_HALF_LENGTH;

    return MIN(half_length, maximum);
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

    uint16_t filter_control = qatomic_read(&p->filter_control);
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

static void baseband_filter_start(IfxDspBaseband *p, int64_t now) {
    p->rx_start_time = now;
    p->job_first_input_sample = 0;
    p->filter_sample = (IQSample) { 0, 0 };
    memset(p->filter_history_i, 0, sizeof(p->filter_history_i));
    memset(p->filter_history_q, 0, sizeof(p->filter_history_q));
    p->filter_next_input_sample = 0;
    p->filter_position = 0;
    p->rx_active = true;
}

static void baseband_filter_stop(IfxDspBaseband *p) {
    p->rx_active = false;
}

static void baseband_filter_advance(IfxDspBaseband *p, uint64_t target_input_sample) {
    IQBus *iq_bus = qatomic_read(&p->iq_bus);
    uint64_t history_samples = BASEBAND_FILTER_MAX_TAPS - 1U;
    uint64_t first_needed = target_input_sample > history_samples ? target_input_sample - history_samples : 0;

    if (p->filter_next_input_sample < first_needed) {
        memset(p->filter_history_i, 0, sizeof(p->filter_history_i));
        memset(p->filter_history_q, 0, sizeof(p->filter_history_q));
        p->filter_next_input_sample = first_needed;
        p->filter_position = 0;
    }

    while (p->filter_next_input_sample <= target_input_sample) {
        uint64_t input_sample = p->filter_next_input_sample;
        int64_t timestamp = p->rx_start_time + (int64_t) muldiv64_round_up(
            input_sample * BASEBAND_NARROW_SAMPLE_CLOCK_DIVISOR, NANOSECONDS_PER_SECOND,
            BASEBAND_SAMPLE_CLOCK_HZ);

        baseband_filter_push(p, iq_bus_read(iq_bus, timestamp, input_sample));
        p->filter_next_input_sample++;
    }
}

static IQSample baseband_filter_sample(IfxDspBaseband *p, uint64_t output_sample) {
    IQBus *iq_bus = qatomic_read(&p->iq_bus);

    if (!p->rx_active || !iq_bus_has_source(iq_bus))
        return (IQSample) { 0, 0 };

    size_t half_length = baseband_filter_get_half_length(p);
    uint16_t input_stride = baseband_get_input_stride(p);
    uint64_t target_input_sample = p->job_first_input_sample + output_sample * input_stride;

    baseband_filter_advance(p, target_input_sample);

    return baseband_filter_output(p, half_length);
}

/* Symbol-rate MSK approximation of GMSK: differential encoding followed by +/-pi/2 phase steps. */
static void baseband_init_symbol_phases(uint8_t phases[BASEBAND_NORMAL_BURST_SYMBOLS], bool fcch) {
    uint8_t phase = 0;
    bool previous_bit = false;

    for (size_t symbol = 0; symbol < BASEBAND_NORMAL_BURST_SYMBOLS; symbol++) {
        bool bit = !fcch && baseband_is_normal_burst_bit(symbol);
        uint8_t phase_delta = bit != previous_bit ? 3U : 1U;
        phase = (phase + phase_delta) % ARRAY_SIZE(BASEBAND_PHASE_I);
        previous_bit = bit;
        phases[symbol] = phase;
    }
}

static uint16_t baseband_signal_word(IfxDspBaseband *p, uint64_t word) {
    IQBus *iq_bus = qatomic_read(&p->iq_bus);
    bool fcch = qatomic_read(&p->job_signal) == IFX_DSP_GSM_SIGNAL_FCON;

    if (iq_bus_has_source(iq_bus)) {
        uint64_t sample_index = word / BASEBAND_WORDS_PER_SAMPLE;

        if ((word % BASEBAND_WORDS_PER_SAMPLE) == 0)
            p->filter_sample = baseband_filter_sample(p, sample_index);

        return word % BASEBAND_WORDS_PER_SAMPLE ?
            (uint16_t) p->filter_sample.q : (uint16_t) p->filter_sample.i;
    }

    size_t symbol = word / BASEBAND_WORDS_PER_SAMPLE % BASEBAND_NORMAL_BURST_SYMBOLS;
    uint8_t phase = fcch ? p->fcch_phases[symbol] : p->normal_burst_phases[symbol];

    int16_t sample = word % BASEBAND_WORDS_PER_SAMPLE ? BASEBAND_PHASE_Q[phase] : BASEBAND_PHASE_I[phase];
    return (uint16_t) sample;
}

static uint16_t baseband_publish_words(IfxDspBaseband *p, uint64_t words) {
    uint64_t produced = qatomic_read(&p->produced_words);
    if (!qatomic_read(&p->job_active))
        return produced % BASEBAND_RING_WORDS;

    for (uint64_t i = produced; i < words; i++) {
        uint16_t sample = baseband_signal_word(p, i);
        dsp_runtime_ram_write(p->peripheral.runtime, p->peripheral.config->ram_base + i % BASEBAND_RING_WORDS, sample);
    }
    if (words > produced) {
        smp_wmb();
        qatomic_set(&p->produced_words, words);
        produced = words;
    }

    uint16_t pointer = produced % BASEBAND_RING_WORDS;
    qatomic_set(&p->write_pointer, pointer);
    return pointer;
}

static uint16_t baseband_update_pointer(IfxDspBaseband *p, int64_t now) {
    return baseband_publish_words(p, baseband_words_at(p, now));
}

static void baseband_schedule_interrupt(IfxDspBaseband *p, int64_t now) {
    int64_t deadline = BASEBAND_NO_DEADLINE;

    bool can_schedule = qatomic_read(&p->job_active) &&
        qatomic_read(&p->interrupt_pointer) < BASEBAND_RING_WORDS;
    if (can_schedule) {
        uint64_t words = baseband_words_at(p, now);
        uint16_t pointer = words % BASEBAND_RING_WORDS;
        uint16_t target = qatomic_read(&p->interrupt_pointer);
        uint16_t distance = target > pointer ? target - pointer : BASEBAND_RING_WORDS - pointer + target;
        uint16_t batch_words = BASEBAND_WORDS_PER_SAMPLE / qatomic_read(&p->rate_divisor);

        distance = ROUND_UP(distance, batch_words);
        uint64_t target_words = words + distance;
        uint64_t target_samples = target_words / batch_words;
        deadline = qatomic_read(&p->job_start_time) + muldiv64_round_up(
            target_samples * baseband_get_output_clock_divisor(p), NANOSECONDS_PER_SECOND,
            BASEBAND_SAMPLE_CLOCK_HZ);
    }
    qatomic_set(&p->full_time, deadline);

    if (deadline == BASEBAND_NO_DEADLINE) {
        timer_del(p->full_timer);
    } else {
        timer_mod(p->full_timer, deadline);
    }
}

static uint16_t baseband_get_pending_flags(const IfxDspBaseband *p) {
    return dsp_int_get_pending_flags(p->interrupt, BASEBAND_INTERRUPT_GROUP) &
        (TEAK_INT_FINTA0_BBHI | TEAK_INT_FINTA0_BBLO | TEAK_INT_FINTA0_BB_FULL);
}

static void baseband_deliver_full(IfxDspBaseband *p, int64_t deadline) {
    qatomic_set(&p->full_time, BASEBAND_NO_DEADLINE);
    qatomic_set(&p->startup_pointer_reads, 2);
    uint16_t pointer = baseband_update_pointer(p, deadline);
    DEBUG_LOG(&p->peripheral.dbg, "BB_FULL: time=%" PRId64 " ns signal=%u elapsed=%" PRId64 " ns words=%" PRIu64
        " pointer=%u interrupt_pointer=%u\n",
        deadline, qatomic_read(&p->job_signal),
        deadline - qatomic_read(&p->job_start_time), qatomic_read(&p->produced_words), pointer,
        qatomic_read(&p->interrupt_pointer));
    qemu_irq_pulse(p->irqs[BASEBAND_IRQ_FULL]);
    baseband_schedule_interrupt(p, deadline);
}

static uint16_t baseband_status_mask(IfxDspGsmSignal signal) {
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

static void baseband_apply_signal(IfxDspBaseband *p, IfxDspGsmSignal signal, bool level, int64_t now) {
    uint16_t mask = baseband_status_mask(signal);
    if (mask == 0)
        return;

    uint16_t old_status = qatomic_read(&p->status);
    bool old_level = (old_status & mask) != 0;
    bool interrupt_signal = signal != IFX_DSP_GSM_SIGNAL_RXON;

    if (signal == IFX_DSP_GSM_SIGNAL_RXON && level != old_level) {
        if (level && (qatomic_read(&p->control) & TEAK_BB_CTRL_BB_STOP) == 0) {
            baseband_filter_start(p, now);
        } else if (!level) {
            baseband_filter_stop(p);
        }
    }

    if (level) {
        if (interrupt_signal) {
            timer_del(p->full_timer);
            qatomic_set(&p->write_pointer, 0);
            qatomic_set(&p->full_time, BASEBAND_NO_DEADLINE);
            qatomic_set(&p->produced_words, 0);
            qatomic_set(&p->job_signal, signal);
            qatomic_set(&p->job_active, false);

            if ((qatomic_read(&p->control) & TEAK_BB_CTRL_BB_STOP) == 0 && p->rx_active) {
                bool decimation = (qatomic_read(&p->filter_control) & BASEBAND_FILTER_CTRL_BRCFG) != 0;
                uint16_t rate_divisor = decimation ? BASEBAND_DECIMATION_DIVISOR : 1;
                uint64_t first_input_sample = baseband_input_samples_before(p, now);

                qatomic_set(&p->rate_divisor, rate_divisor);
                qatomic_set(&p->job_start_time, now);
                uint16_t input_stride = baseband_get_input_stride(p);

                p->job_first_input_sample = ROUND_UP(first_input_sample, input_stride);
                qatomic_set(&p->job_active, true);
                qatomic_set(&p->startup_pointer_reads, 0);
            }

            baseband_schedule_interrupt(p, now);
        }

        qatomic_or(&p->status, mask);

        if (interrupt_signal)
            qemu_irq_pulse(p->irqs[BASEBAND_IRQ_HIGH]);
    } else {
        if (interrupt_signal) {
            bool job_active;

            job_active = qatomic_read(&p->job_active);
            if (job_active) {
                qatomic_set(&p->startup_pointer_reads, 2);
                baseband_update_pointer(p, now);
                qatomic_set(&p->job_active, false);
                qatomic_set(&p->full_time, BASEBAND_NO_DEADLINE);
            }
            if (job_active)
                timer_del(p->full_timer);
        }

        qatomic_and(&p->status, (uint16_t) ~mask);

        if (signal == IFX_DSP_GSM_SIGNAL_RXON) {
            uint16_t preserved_control = TEAK_BB_CTRL_BBADAP_EN;

            if (p->peripheral.hardware_version == IFX_DSP_HW_VERSION_E101)
                preserved_control |= BASEBAND_CTRL_UNDOCUMENTED;
            qatomic_and(&p->control, preserved_control);
        }

        if (interrupt_signal)
            qemu_irq_pulse(p->irqs[BASEBAND_IRQ_LOW]);
    }
}

static void baseband_advance(IfxDspBaseband *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (baseband_get_pending_flags(p) == 0) {
        BasebandEvent *event = QTAILQ_FIRST(&p->events);
        int64_t deadline = qatomic_read(&p->full_time);
        bool full_due = deadline != BASEBAND_NO_DEADLINE && deadline <= now &&
            (event == NULL || deadline <= event->timestamp_ns);

        if (full_due) {
            baseband_deliver_full(p, deadline);
            continue;
        }
        if (event == NULL || event->timestamp_ns > now)
            break;

        QTAILQ_REMOVE(&p->events, event, entry);
        baseband_apply_signal(p, event->signal, event->level, event->timestamp_ns);
        g_free(event);
    }
}

/*
 * The events carry the virtual time of the machine, and wait while an earlier interrupt is pending.  The program can
 * acknowledge that interrupt at any moment, so waiting events are looked at whenever the DSP has advanced.
 */
static void baseband_arm(IfxDspBaseband *p) {
    QEMUTimer *timer = p->peripheral.background_timer;
    int64_t next_ns = dsp_time_get_ns(p->peripheral.time) + 1;
    int64_t full_ns = qatomic_read(&p->full_time);

    if (!QTAILQ_EMPTY(&p->events)) {
        timer_mod_ns(timer, next_ns);
    } else if (full_ns != BASEBAND_NO_DEADLINE) {
        timer_mod_ns(timer, MAX(full_ns, next_ns));
    } else {
        timer_del(timer);
    }
}

static void baseband_update(DspPeripheral *peripheral) {
    IfxDspBaseband *p = container_of(peripheral, IfxDspBaseband, peripheral);

    baseband_advance(p);
    baseband_arm(p);
}

static bool baseband_is_active(DspPeripheral *peripheral) {
    IfxDspBaseband *p = container_of(peripheral, IfxDspBaseband, peripheral);
    int64_t deadline = qatomic_read(&p->full_time);

    if (!QTAILQ_EMPTY(&p->events))
        return true;
    return deadline != BASEBAND_NO_DEADLINE && deadline <= qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static void baseband_full_timer(void *opaque) {
    IfxDspBaseband *p = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t deadline = qatomic_read(&p->full_time);

    if (deadline == BASEBAND_NO_DEADLINE)
        return;

    if (deadline > now) {
        timer_mod(p->full_timer, deadline);
        return;
    }

    if (!qatomic_read(&p->job_active))
        return;
    if (qatomic_read(&p->full_time) != deadline)
        return;
    if (baseband_get_pending_flags(p) == 0)
        baseband_deliver_full(p, deadline);
    baseband_arm(p);
}

static uint64_t baseband_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspBaseband *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    switch (offset) {
        case TEAK_BB_CTRL:
            value = qatomic_read(&p->control);
            break;

        case TEAK_BB_INT_POINTER:
            value = qatomic_read(&p->interrupt_pointer);
            break;

        case TEAK_BB_WR_POINTER: {
            uint16_t flags = dsp_int_get_flags(p->interrupt, BASEBAND_INTERRUPT_GROUP);
            bool full_pending = (flags & TEAK_INT_FINTA0_BB_FULL) != 0;
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

            if (qatomic_read(&p->job_active) && qatomic_read(&p->startup_pointer_reads) < 2) {
                uint8_t reads = qatomic_read(&p->startup_pointer_reads) + 1;
                uint16_t batch_words = BASEBAND_WORDS_PER_SAMPLE / qatomic_read(&p->rate_divisor);

                qatomic_set(&p->startup_pointer_reads, reads);
                value = baseband_publish_words(p, reads * batch_words);
            } else if (qatomic_read(&p->job_active) && !full_pending) {
                value = baseband_update_pointer(p, now);
            } else {
                value = qatomic_read(&p->write_pointer);
            }
            break;
        }

        case TEAK_BB_STATUS:
            value = qatomic_read(&p->status);
            break;

        case TEAK_BB_DCOFFSET_I:
            value = qatomic_read(&p->dc_offset_i);
            break;

        case TEAK_BB_DCOFFSET_Q:
            value = qatomic_read(&p->dc_offset_q);
            break;

        case TEAK_BB_FSHIFT:
            value = qatomic_read(&p->frequency_shift);
            break;

        case TEAK_BB_BRFILTER_CTRL:
            value = qatomic_read(&p->filter_control);
            break;

        case TEAK_BB_PBASE_MSB:
            value = ((qatomic_read(&p->base_power) >> 16) & TEAK_BB_PBASE_MSB_VALUE);
            break;

        case TEAK_BB_PBASE_LSB:
            value = qatomic_read(&p->base_power);
            break;

        case TEAK_BB_PADJ_MSB:
            value = ((qatomic_read(&p->adjacent_power) >> 16) & TEAK_BB_PADJ_MSB_VALUE);
            break;

        case TEAK_BB_PADJ_LSB:
            value = qatomic_read(&p->adjacent_power);
            break;

        case TEAK_BB_IQ_IMBALANCE:
            value = qatomic_read(&p->iq_imbalance);
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void baseband_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspBaseband *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    switch (offset) {
        case TEAK_BB_CTRL:
            qatomic_set(&p->control, (value & BASEBAND_CTRL_MASK));
            break;

        case TEAK_BB_INT_POINTER: {
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

            qatomic_set(&p->interrupt_pointer, (value & TEAK_BB_INT_POINTER_VALUE));

            baseband_schedule_interrupt(p, now);
            baseband_arm(p);
            break;
        }

        case TEAK_BB_DCOFFSET_I:
            qatomic_set(&p->dc_offset_i, value);
            break;

        case TEAK_BB_DCOFFSET_Q:
            qatomic_set(&p->dc_offset_q, value);
            break;

        case TEAK_BB_FSHIFT:
            qatomic_set(&p->frequency_shift, value);
            break;

        case TEAK_BB_BRFILTER_CTRL:
            qatomic_set(&p->filter_control, (value & BASEBAND_FILTER_CTRL_MASK));
            break;

        case TEAK_BB_IQ_IMBALANCE:
            qatomic_set(&p->iq_imbalance, value);
            break;
    }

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

void baseband_connect(DeviceState *dev, DeviceState *interrupt, IQBus *iq_bus) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(dev);

    p->interrupt = interrupt;
    p->iq_bus = iq_bus;
}

void baseband_set_signal(DeviceState *dev, IfxDspGsmSignal signal, bool level) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(dev);
    BasebandEvent *event = g_new(BasebandEvent, 1);

    event->signal = signal;
    event->level = level;
    event->timestamp_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    QTAILQ_INSERT_TAIL(&p->events, event, entry);
    baseband_arm(p);
}

static void baseband_reset(DeviceState *dev) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(dev);
    const IfxDspPeripheralConfig *config = p->peripheral.config;

    timer_del(p->full_timer);
    baseband_clear_events(p);
    p->control = BASEBAND_CTRL_RESET;
    p->interrupt_pointer = 0;
    p->write_pointer = 0;
    p->status = 0;
    p->dc_offset_i = 0;
    p->dc_offset_q = 0;
    p->frequency_shift = 0;
    p->filter_control = 0;
    p->base_power = 0;
    p->adjacent_power = 0;
    p->iq_imbalance = 0;
    p->job_start_time = 0;
    p->rx_start_time = 0;
    p->full_time = BASEBAND_NO_DEADLINE;
    p->produced_words = 0;
    p->job_first_input_sample = 0;
    p->rate_divisor = 0;
    p->job_signal = 0;
    p->job_active = false;
    p->rx_active = false;
    p->startup_pointer_reads = 0;
    p->filter_sample = (IQSample) { 0, 0 };
    memset(p->filter_history_i, 0, sizeof(p->filter_history_i));
    memset(p->filter_history_q, 0, sizeof(p->filter_history_q));
    p->filter_next_input_sample = 0;
    p->filter_position = 0;

    for (size_t i = 0; i < MIN(config->ram_size, BASEBAND_RING_WORDS); i++)
        dsp_runtime_ram_write(p->peripheral.runtime, config->ram_base + i, 0);
}

static void baseband_finalize(Object *obj) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(obj);

    timer_free(p->full_timer);
    baseband_clear_events(p);
}

static void baseband_init(Object *obj) {
    IfxDspBaseband *p = IFX_DSP_BASEBAND(obj);

    baseband_init_symbol_phases(p->normal_burst_phases, false);
    baseband_init_symbol_phases(p->fcch_phases, true);
    QTAILQ_INIT(&p->events);
    p->full_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, baseband_full_timer, p);
    for (size_t i = 0; i < ARRAY_SIZE(p->irqs); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
}

static void baseband_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &baseband_mmio_ops;
    class->update = baseband_update;
    class->is_active = baseband_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), baseband_reset);
}

static const TypeInfo baseband_info = {
    .name = TYPE_IFX_DSP_BASEBAND,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspBaseband),
    .instance_init = baseband_init,
    .instance_finalize = baseband_finalize,
    .class_init = baseband_class_init,
};

static void baseband_register_types(void) {
    type_register_static(&baseband_info);
}
type_init(baseband_register_types)
