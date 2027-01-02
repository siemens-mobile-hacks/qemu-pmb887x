/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "tpu-kernel.h"
#include "qemu/bitops.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "regs.h"

#define TPU_ID_BASE 0xF021C000
#define TPU_RAM_WORD_STRIDE 4
#define TPU_RAM_SIZE (TPU_RAM_WORDS * TPU_RAM_WORD_STRIDE)
#define TPU_RF_CONTROL_RAM_BASE 64U /* X-Bus offset 0x080 */
#define TPU_TIMER_RAM_WORDS (TPU_RAM_WORDS - TPU_RF_RAM_WORDS)
#define TPU_RF_RAM_WORD_MASK 0x07FF

#define TPU_RF_TRIGGER_MASK MAKE_64BIT_MASK(0, 6)
#define TPU_RF_TELEGRAM_WORDS 4U
#define TPU_RF_TELEGRAM_DATA_MASK MAKE_64BIT_MASK(0, 8)
#define TPU_RF_TELEGRAM_BURST BIT(0)
#define TPU_RF_TELEGRAM_STROBE_MASK MAKE_64BIT_MASK(1, 3)
#define TPU_RF_TELEGRAM_STROBE_SHIFT 1U
#define TPU_RF_TELEGRAM_LENGTH_MASK MAKE_64BIT_MASK(4, 2)
#define TPU_RF_TELEGRAM_LENGTH_SHIFT 4U
#define TPU_RF_TELEGRAM_CLOCK BIT(7)
#define TPU_RF_TELEGRAM_PHASE BIT(8)
#define TPU_RF_TELEGRAM_HEADING BIT(9)
#define TPU_RF_TYPE1_TRIGGER_FIRST 8U
#define TPU_RF_TYPE1_TRIGGER_LIMIT 48U
#define TPU_RF_TYPE1_TELEGRAMS 40U
#define TPU_RF_TYPE2_TRIGGER_SPLIT 50U
#define TPU_RF_TYPE2_TELEGRAMS 112U
#define TPU_RF_TELEGRAM_LENGTH_STOP 3U
#define TPU_RFSSC_BIT_CYCLES_6_5MHZ 2U
#define TPU_RFSSC_BIT_CYCLES_3_25MHZ 4U
#define TPU_RF_TELEGRAM_START_CYCLES 11U
#define TPU_RF_TELEGRAM_GAP_CYCLES 5U

#define TPU_EVENT_WORDS 3
#define TPU_EVENT_TIMER_BITS_HIGH_MASK 0x00FF
#define TPU_EVENT_GROUP_MASK 0x3E00
#define TPU_EVENT_GROUP_SHIFT 9
#define TPU_EVENT_TYPE_MASK 0xC000
#define TPU_EVENT_TYPE_SHIFT 14
#define TPU_EVENT_TYPE_REPLACE 0x0000
#define TPU_EVENT_TYPE_SET 0x4000
#define TPU_EVENT_TYPE_CLEAR 0x8000
#define TPU_EVENT_TYPE_ADVANCE 0xC000
#define TPU_EVENT_TRIGGER_MASK 0x00FFFFFF
#define TPU_EVENT_TRIGGER_LOW_MASK 0x00000FFF
#define TPU_EVENT_TRIGGER_HIGH_MASK 0x00FFF000
#define TPU_EVENT_DECODER_SHIFT 6
#define TPU_EVENT_DECODER_MASK 0x1F
#define TPU_OVERFLOW_RESET 0x270F
#define TPU_FADE_RESET 0x0700
#define TPU_COUNTER_INPUT_DIVIDER 6U

typedef struct TpuEventCode TpuEventCode;

struct TpuEventCode {
    uint16_t set;
    uint16_t clear;
    uint8_t gp_requests;
};

struct IfxTpuConfig {
    uint32_t module_id;
    uint32_t gsmclk1;
    uint32_t gsmclk2;
    uint32_t adc_trigger;
    uint32_t rxon_trigger;
    const TpuEventCode *event_codes;
    size_t event_code_count;
};

static const char *const SIGNAL_NAMES[] = {
    [TPU_SIGNAL_EQON] = "EQON",
    [TPU_SIGNAL_MONON] = "MONON",
    [TPU_SIGNAL_SCON] = "SCON",
    [TPU_SIGNAL_FCON] = "FCON",
    [TPU_SIGNAL_RXON] = "RXON",
    [TPU_SIGNAL_TXON] = "TXON",
    [TPU_SIGNAL_CODON] = "CODON",
    [TPU_SIGNAL_FRAME] = "FRAME",
    [TPU_SIGNAL_SYSMCU] = "SYSMCU",
    [TPU_SIGNAL_MONON2] = "MONON2",
    [TPU_SIGNAL_TPU14] = "TPU14",
    [TPU_SIGNAL_TPU15] = "TPU15",
};

static const TpuEventCode tpu_21_event_codes[] = {
    [1] = { .set = BIT(TPU_SIGNAL_EQON) },
    [2] = { .set = BIT(TPU_SIGNAL_MONON) },
    [3] = { .set = BIT(TPU_SIGNAL_SCON) },
    [4] = { .set = BIT(TPU_SIGNAL_FCON) },
    [5] = {
        .clear = BIT(TPU_SIGNAL_EQON) | BIT(TPU_SIGNAL_MONON) | BIT(TPU_SIGNAL_SCON) | BIT(TPU_SIGNAL_FCON),
    },
    [6] = { .set = BIT(TPU_SIGNAL_RXON) },
    [7] = { .clear = BIT(TPU_SIGNAL_RXON) },
    [8] = { .set = BIT(TPU_SIGNAL_TXON) },
    [9] = { .clear = BIT(TPU_SIGNAL_TXON) },
    [10] = { .gp_requests = BIT(0) },
    [11] = { .gp_requests = BIT(1) },
    [12] = { .gp_requests = BIT(2) },
    [13] = { .gp_requests = BIT(3) },
    [14] = { .gp_requests = BIT(4) },
    [15] = { .set = BIT(TPU_SIGNAL_FRAME), .clear = BIT(TPU_SIGNAL_FRAME) },
    [16] = { .set = BIT(TPU_SIGNAL_SYSMCU), .clear = BIT(TPU_SIGNAL_SYSMCU) },
    [17] = { .set = BIT(TPU_SIGNAL_CODON) },
    [18] = { .clear = BIT(TPU_SIGNAL_CODON) },
};

static const TpuEventCode tpu_af_event_codes[] = {
    [1] = { .set = BIT(TPU_SIGNAL_EQON) },
    [2] = { .set = BIT(TPU_SIGNAL_MONON) },
    [3] = { .set = BIT(TPU_SIGNAL_SCON) },
    [4] = { .set = BIT(TPU_SIGNAL_FCON) },
    [5] = { .set = BIT(TPU_SIGNAL_MONON2) },
    [6] = {
        .clear = BIT(TPU_SIGNAL_EQON) | BIT(TPU_SIGNAL_MONON) | BIT(TPU_SIGNAL_SCON) |
            BIT(TPU_SIGNAL_FCON) | BIT(TPU_SIGNAL_MONON2),
    },
    [7] = { .set = BIT(TPU_SIGNAL_CODON) },
    [8] = { .clear = BIT(TPU_SIGNAL_CODON) },
    [9] = { .gp_requests = BIT(0) },
    [10] = { .gp_requests = BIT(1) },
    [11] = { .gp_requests = BIT(2) },
    [12] = { .gp_requests = BIT(3) },
    [14] = { .set = BIT(TPU_SIGNAL_TPU14), .clear = BIT(TPU_SIGNAL_TPU14) },
    [15] = { .set = BIT(TPU_SIGNAL_TPU15), .clear = BIT(TPU_SIGNAL_TPU15) },
};

static const IfxTpuConfig tpu_configs[] = {
    {
        .module_id = TPU_ID_BASE,
        .gsmclk1 = 1,
        .gsmclk2 = 2,
        .adc_trigger = BIT(11),
        .event_codes = tpu_21_event_codes,
        .event_code_count = ARRAY_SIZE(tpu_21_event_codes),
    },
    {
        .module_id = 0x2100,
        .gsmclk1 = 1,
        .gsmclk2 = 2,
        .adc_trigger = BIT(11),
        .event_codes = tpu_21_event_codes,
        .event_code_count = ARRAY_SIZE(tpu_21_event_codes),
    },
    {
        .module_id = 0xAF00,
        .gsmclk1 = 0,
        .gsmclk2 = 0,
        .rxon_trigger = BIT(11),
        .event_codes = tpu_af_event_codes,
        .event_code_count = ARRAY_SIZE(tpu_af_event_codes),
    },
};

static uint64_t tpu_get_elapsed_ticks(IfxTpuKernel *p) {
    int64_t now = p->clock_stopped ? p->stop_ns : qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t elapsed_ns = now - p->start;
    return muldiv64(elapsed_ns, p->counter_input_hz, NANOSECONDS_PER_SECOND) / TPU_COUNTER_INPUT_DIVIDER;
}

static int64_t tpu_ticks_to_time(IfxTpuKernel *p, int64_t ticks_ahead) {
    int64_t ticks = (int64_t) p->start_ticks + ticks_ahead;
    uint64_t input_clocks = (uint64_t) llabs(ticks) * TPU_COUNTER_INPUT_DIVIDER;

    if (ticks < 0)
        return p->start - (int64_t) muldiv64(input_clocks, NANOSECONDS_PER_SECOND, p->counter_input_hz);
    return p->start + (int64_t) muldiv64_round_up(input_clocks, NANOSECONDS_PER_SECOND, p->counter_input_hz);
}

static int64_t tpu_run_irq(IfxTpuKernel *p, int64_t next) {
    for (int i = 0; i < TPU_COMPARE_COUNT; i++) {
        if (!(p->irq_fired & (1 << i))) {
            if (p->reference_counter >= p->intr[i]) {
                p->klass->raise_request(p, TPU_REQUEST_INT0 + i);
                p->irq_fired |= (1 << i);
            } else {
                next = MIN(next, tpu_ticks_to_time(p, (int64_t) p->intr[i] - p->reference_counter));
            }
        }
    }
    return next;
}

static bool tpu_rf_telegram_index(IfxTpuKernel *p, uint32_t trigger, uint32_t *index, uint32_t *limit) {
    if (!(p->rfcon1 & TPU_RFCON1_RAMTYPE)) {
        if (trigger < TPU_RF_TYPE1_TRIGGER_FIRST || trigger >= TPU_RF_TYPE1_TRIGGER_LIMIT)
            return false;

        *index = trigger - TPU_RF_TYPE1_TRIGGER_FIRST;
        *limit = TPU_RF_TYPE1_TELEGRAMS;
        return true;
    }

    if (trigger == 0)
        return false;

    *index = trigger < TPU_RF_TYPE2_TRIGGER_SPLIT ? trigger * 2 - 2 : trigger + 48;
    *limit = TPU_RF_TYPE2_TELEGRAMS;
    return true;
}

static uint32_t tpu_rf_telegram_control(uint16_t control, uint8_t bits) {
    uint32_t strobe = ((control & TPU_RF_TELEGRAM_STROBE_MASK) >> TPU_RF_TELEGRAM_STROBE_SHIFT);
    uint32_t rfcon2 = bits - 1;

    rfcon2 |= (strobe << TPU_RFCON2_SSCSB_SHIFT);
    if (control & TPU_RF_TELEGRAM_CLOCK)
        rfcon2 |= TPU_RFCON2_SSCFB;
    if (control & TPU_RF_TELEGRAM_PHASE)
        rfcon2 |= TPU_RFCON2_SSCPB;
    if (control & TPU_RF_TELEGRAM_HEADING)
        rfcon2 |= TPU_RFCON2_SSCHB;

    return (rfcon2 | TPU_RFCON2_SSCEN);
}

static int64_t tpu_gsm_if_cycles_ns(IfxTpuKernel *p, uint32_t cycles) {
    return muldiv64(cycles, NANOSECONDS_PER_SECOND, p->counter_input_hz);
}

static uint32_t tpu_rfssc_bit_cycles(IfxTpuKernel *p) {
    return (p->rfcon2 & TPU_RFCON2_SSCFB) ? TPU_RFSSC_BIT_CYCLES_3_25MHZ : TPU_RFSSC_BIT_CYCLES_6_5MHZ;
}

static void tpu_rfssc_drive_strobe(IfxTpuKernel *p, uint8_t strobe, bool asserted) {
    bool active_high = (p->rfcon1 & (1U << strobe)) != 0;
    qemu_set_irq(p->rfstr[strobe], asserted == active_high);
}

static void tpu_rfssc_drive_idle_strobes(IfxTpuKernel *p) {
    for (uint8_t strobe = 0; strobe < TPU_RFSSC_STROBE_COUNT; strobe++) {
        bool asserted = p->rfssc_strobe_asserted && p->rfssc_strobe == strobe;
        tpu_rfssc_drive_strobe(p, strobe, asserted);
    }
}

static void tpu_rfssc_release_strobe(IfxTpuKernel *p, int64_t timestamp) {
    if (!p->rfssc_strobe_asserted)
        return;

    p->rfssc_strobe_asserted = false;
    tpu_rfssc_drive_strobe(p, p->rfssc_strobe, false);
    three_wire_serial_set_strobe(p->rfssc_bus[p->rfssc_strobe], false, timestamp);
}

static uint32_t tpu_rfssc_wire_value(IfxTpuKernel *p, uint32_t value, uint8_t bits) {
    uint32_t mask = MAKE_64BIT_MASK(0, bits);
    value &= mask;
    if (!(p->rfcon2 & TPU_RFCON2_SSCHB))
        value = revbit32(value) >> (32 - bits);
    return value;
}

static void tpu_rfssc_schedule(IfxTpuKernel *p) {
    if (!p->clock_stopped && (p->rfssc_shifting || p->rfssc_start_pending)) {
        timer_mod(p->rfssc_timer, p->rfssc_deadline);
    } else {
        timer_del(p->rfssc_timer);
    }
}

static void tpu_rfssc_load_word(IfxTpuKernel *p, uint32_t value, uint8_t bits, int64_t timestamp) {
    uint8_t strobe = (p->rfcon2 & TPU_RFCON2_SSCSB) >> TPU_RFCON2_SSCSB_SHIFT;

    if (p->rfssc_strobe_asserted && p->rfssc_strobe != strobe)
        tpu_rfssc_release_strobe(p, timestamp);
    if (strobe < TPU_RFSSC_STROBE_COUNT) {
        if (!p->rfssc_strobe_asserted) {
            p->rfssc_strobe = strobe;
            p->rfssc_strobe_asserted = true;
            tpu_rfssc_drive_strobe(p, strobe, true);
            three_wire_serial_set_strobe(p->rfssc_bus[strobe], true, timestamp);
        }
        three_wire_serial_write(p->rfssc_bus[strobe], tpu_rfssc_wire_value(p, value, bits), bits);
    }

    p->rfssc_shifting = true;
    p->rfssc_deadline = timestamp + tpu_gsm_if_cycles_ns(p, bits * tpu_rfssc_bit_cycles(p));
    p->klass->raise_request(p, TPU_REQUEST_RFSSC);
}

static bool tpu_rfssc_can_load_buffer(IfxTpuKernel *p) {
    return p->rfssc_buffer_full && !p->rfssc_series && (p->rfcon2 & TPU_RFCON2_SSCEN) && p->counter_input_hz > 0;
}

static void tpu_rfssc_load_buffer(IfxTpuKernel *p, int64_t timestamp) {
    uint8_t bits = (p->rfcon2 & TPU_RFCON2_SSCBM) + 1;

    p->rfssc_buffer_full = false;
    tpu_rfssc_load_word(p, p->rfssc_tb, bits, timestamp);
}

static void tpu_rfssc_start_telegram(IfxTpuKernel *p, int64_t timestamp) {
    uint32_t word = TPU_RF_CONTROL_RAM_BASE + p->rfssc_series_index * TPU_RF_TELEGRAM_WORDS;
    uint16_t control = p->ram[word];
    uint32_t length = (control & TPU_RF_TELEGRAM_LENGTH_MASK) >> TPU_RF_TELEGRAM_LENGTH_SHIFT;

    if (length == TPU_RF_TELEGRAM_LENGTH_STOP) {
        p->rfssc_series = false;
        p->rfcon2 &= ~TPU_RFCON2_SSCEN;
        return;
    }

    uint8_t bytes = length + 1;
    uint8_t bits = bytes * 8;
    uint32_t value = 0;
    for (uint32_t i = 0; i < bytes; i++)
        value = (value << 8) | (p->ram[word + i + 1] & TPU_RF_TELEGRAM_DATA_MASK);

    DEBUG_LOG(&p->dbg, "RF telegram: slot=%u control=%04X bits=%u value=%08X\n",
        p->rfssc_series_index, control, bits, value);

    p->rfssc_series_burst = (control & TPU_RF_TELEGRAM_BURST) != 0;
    p->rfssc_series_index++;
    p->rfcon2 = tpu_rf_telegram_control(control, bits);
    tpu_rfssc_load_word(p, value, bits, timestamp);
}

static void tpu_rfssc_finish_word(IfxTpuKernel *p) {
    int64_t end = p->rfssc_deadline;

    p->rfssc_shifting = false;
    if (tpu_rfssc_can_load_buffer(p)) {
        tpu_rfssc_load_buffer(p, end);
        return;
    }

    tpu_rfssc_release_strobe(p, end);
    if (p->rfssc_series && p->rfssc_series_burst && p->rfssc_series_index < p->rfssc_series_limit) {
        p->rfssc_start_pending = true;
        p->rfssc_deadline = end + tpu_gsm_if_cycles_ns(p, TPU_RF_TELEGRAM_GAP_CYCLES);
        return;
    }

    p->rfssc_series = false;
    p->rfcon2 &= ~TPU_RFCON2_SSCEN;
}

void ifx_tpu_kernel_advance_rfssc(IfxTpuKernel *p, int64_t now) {
    if (p->clock_stopped)
        return;

    while ((p->rfssc_shifting || p->rfssc_start_pending) && p->rfssc_deadline <= now) {
        if (p->rfssc_start_pending) {
            p->rfssc_start_pending = false;
            tpu_rfssc_start_telegram(p, p->rfssc_deadline);
        } else {
            tpu_rfssc_finish_word(p);
        }
    }
    tpu_rfssc_schedule(p);
}

static void tpu_rfssc_timer_callback(void *opaque) {
    IfxTpuKernel *p = opaque;
    ifx_tpu_kernel_advance_rfssc(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void tpu_rfssc_abort(IfxTpuKernel *p, int64_t timestamp) {
    p->rfssc_shifting = false;
    p->rfssc_start_pending = false;
    p->rfssc_series = false;
    tpu_rfssc_release_strobe(p, timestamp);
    tpu_rfssc_schedule(p);
}

static void tpu_rf_control_trigger(IfxTpuKernel *p, int64_t event_time) {
    uint32_t trigger = (p->triggers & TPU_RF_TRIGGER_MASK);
    uint32_t index;
    uint32_t limit;

    if (!tpu_rf_telegram_index(p, trigger, &index, &limit))
        return;

    DEBUG_LOG(&p->dbg, "RF trigger: counter=%04X trigger=%u slot=%u\n", p->current_counter, trigger, index);
    tpu_rfssc_abort(p, event_time);
    p->rfssc_series = true;
    p->rfssc_series_index = index;
    p->rfssc_series_limit = limit;
    p->rfssc_start_pending = true;
    p->rfssc_deadline = event_time + tpu_gsm_if_cycles_ns(p, TPU_RF_TELEGRAM_START_CYCLES);
    ifx_tpu_kernel_advance_rfssc(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void tpu_fetch_event(IfxTpuKernel *p) {
    p->event_pending = false;

    for (uint32_t offset = p->eapb; offset < p->eapt; offset += TPU_EVENT_WORDS) {
        if (p->ceap > TPU_TIMER_RAM_WORDS - TPU_EVENT_WORDS)
            return;

        uint32_t address = p->ceap;
        uint32_t word = TPU_TIMER_RAM_BASE + address;
        uint16_t control = p->ram[word];
        uint16_t value = p->ram[word + 1];
        uint32_t group = (control & TPU_EVENT_GROUP_MASK) >> TPU_EVENT_GROUP_SHIFT;

        p->ceap += TPU_EVENT_WORDS;
        if (p->ceap >= p->eapt)
            p->ceap = p->eapb;

        if (!(p->tger & (1U << group)))
            continue;

        if ((control & TPU_EVENT_TYPE_MASK) == TPU_EVENT_TYPE_ADVANCE) {
            p->timing_advance = sextract32(value, 0, 15);
            continue;
        }

        p->event.address = address;
        p->event.control = control;
        p->event.compare = MAX((value + p->timing_advance) & TPU_COUNTER_VALUE, 1);
        p->event.timer_bits_low = p->ram[word + 2];
        p->event_pending = true;
        return;
    }
}

static void tpu_begin_event_frame(IfxTpuKernel *p) {
    p->ceap = p->eapb;
    tpu_fetch_event(p);
}

static void tpu_set_signal(IfxTpuKernel *p, enum TpuSignal signal, bool level) {
    uint16_t mask = (uint16_t) BIT(signal);

    if (((p->signals & mask) != 0) == level)
        return;
    if (level) {
        p->signals |= mask;
    } else {
        p->signals &= (uint16_t) ~mask;
    }
    DEBUG_LOG(&p->dbg, "GSM signal: counter=%04X signal=%s level=%u\n", p->current_counter, SIGNAL_NAMES[signal], level);
    qemu_set_irq(p->signal_outputs[signal], level);
}

static void tpu_set_triggers(IfxTpuKernel *p, uint32_t triggers) {
    p->triggers = triggers & TPU_EVENT_TRIGGER_MASK;
    if (p->config->rxon_trigger != 0) {
        bool level = (p->triggers & p->config->rxon_trigger) != 0;

        tpu_set_signal(p, TPU_SIGNAL_RXON, level);
    }
    qemu_set_irq(p->adctrig, (p->triggers & p->config->adc_trigger) != 0);
}

static void tpu_execute_event_code(IfxTpuKernel *p, uint32_t code) {
    if (code >= p->config->event_code_count)
        return;

    const TpuEventCode *event_code = &p->config->event_codes[code];
    for (int i = 0; i < TPU_SIGNAL_COUNT; i++) {
        if (event_code->set & BIT(i))
            tpu_set_signal(p, i, true);
        if (event_code->clear & BIT(i))
            tpu_set_signal(p, i, false);
    }
    for (int i = 0; i < TPU_GP_COUNT; i++) {
        if (event_code->gp_requests & BIT(i))
            p->klass->raise_request(p, TPU_REQUEST_GP0 + i);
    }
}

static void tpu_execute_event(IfxTpuKernel *p, const TpuEvent *event, int64_t timestamp_ns) {
    uint32_t timer_bits = ((event->control & TPU_EVENT_TIMER_BITS_HIGH_MASK) << 16) | event->timer_bits_low;
    uint32_t old_triggers = p->triggers;
    uint32_t new_triggers;
    uint32_t high_triggers;
    uint32_t decoder;

    switch (event->control & TPU_EVENT_TYPE_MASK) {
        case TPU_EVENT_TYPE_REPLACE:
            new_triggers = timer_bits;
            break;

        case TPU_EVENT_TYPE_SET:
            high_triggers = (p->triggers | timer_bits) & TPU_EVENT_TRIGGER_HIGH_MASK;
            new_triggers = (timer_bits & TPU_EVENT_TRIGGER_LOW_MASK) | high_triggers;
            break;

        case TPU_EVENT_TYPE_CLEAR:
            high_triggers = p->triggers & ~timer_bits & TPU_EVENT_TRIGGER_HIGH_MASK;
            new_triggers = (timer_bits & TPU_EVENT_TRIGGER_LOW_MASK) | high_triggers;
            break;

        default:
            abort();
    }

    tpu_set_triggers(p, new_triggers);
    decoder = (p->triggers >> TPU_EVENT_DECODER_SHIFT) & TPU_EVENT_DECODER_MASK;
    uint32_t rf_trigger = (p->triggers & TPU_RF_TRIGGER_MASK);
    DEBUG_LOG(&p->dbg, "event execute: event=%03X counter=%04X control=%04X action=%04X triggers=%06X->%06X decoder=%u rf=%u\n",
        event->address, p->current_counter, event->control, event->timer_bits_low,
        old_triggers, p->triggers, decoder, rf_trigger);
    tpu_rf_control_trigger(p, timestamp_ns);
    tpu_execute_event_code(p, decoder);
}

static int64_t tpu_run_events(IfxTpuKernel *p, int64_t next) {
    while (p->event_pending) {
        TpuEvent event = p->event;
        int64_t event_ns = tpu_ticks_to_time(p, (int64_t) event.compare - p->current_counter);

        if (p->current_counter < event.compare)
            return MIN(next, event_ns);

        tpu_execute_event(p, &event, event_ns);
        tpu_fetch_event(p);

        bool is_table_restarted = p->event.address <= event.address;
        uint32_t first_reachable_tick = is_table_restarted ? event.compare + 1 : event.compare;
        if (p->event.compare < first_reachable_tick)
            p->event_pending = false;
    }

    return next;
}

static uint32_t tpu_regular_frame_ticks(IfxTpuKernel *p) {
    return p->overflow + 1;
}

static void tpu_begin_frame(IfxTpuKernel *p) {
    p->reference_counter = 0;
    p->irq_fired = 0;
    p->frame_corrected = p->next_frame_ticks != 0;
    p->frame_ticks = p->next_frame_ticks ? p->next_frame_ticks : tpu_regular_frame_ticks(p);
    p->next_frame_ticks = 0;
    p->active_offset = p->offset;
}

static void tpu_load_events(IfxTpuKernel *p) {
    p->eapt = p->next_eapt;
    p->eapb = p->next_eapb;
    p->tger = p->next_tger;
    tpu_begin_event_frame(p);
}

static void tpu_begin_current_frame(IfxTpuKernel *p) {
    bool is_skipped = (p->skip & TPU_SKIP_SKIPC) != 0;

    p->skip = (p->skip & TPU_SKIP_SKIPN) ? TPU_SKIP_SKIPC : 0;
    if (is_skipped)
        return;

    p->current_counter = 0;
    tpu_load_events(p);
    qemu_irq_pulse(p->slpstart);
}

static uint32_t tpu_get_ticks_to_next_frame(IfxTpuKernel *p) {
    uint32_t offset = p->active_offset & TPU_OFFSET_VALUE;
    uint32_t end = offset > p->reference_counter ? MIN(p->frame_ticks, offset) : p->frame_ticks;

    return end > p->reference_counter ? end - p->reference_counter : 1;
}

static void tpu_advance_counters(IfxTpuKernel *p, uint32_t ticks) {
    p->start_ticks += ticks;
    p->reference_counter += ticks;
    p->current_counter += ticks;
}

static uint64_t tpu_get_pending_ticks(IfxTpuKernel *p) {
    return tpu_get_elapsed_ticks(p) - p->start_ticks;
}

static void tpu_finish_frames(IfxTpuKernel *p) {
    uint32_t ticks_to_frame = tpu_get_ticks_to_next_frame(p);

    while (tpu_get_pending_ticks(p) >= ticks_to_frame) {
        tpu_advance_counters(p, ticks_to_frame - 1);
        tpu_run_irq(p, 0);
        tpu_run_events(p, 0);

        tpu_advance_counters(p, 1);
        if (p->reference_counter >= p->frame_ticks)
            tpu_begin_frame(p);
        if (p->reference_counter == (p->active_offset & TPU_OFFSET_VALUE))
            tpu_begin_current_frame(p);
        ticks_to_frame = tpu_get_ticks_to_next_frame(p);
    }
}

static void tpu_update_timer(IfxTpuKernel *p) {
    if (!p->enabled || p->freq == 0 || p->clock_stopped) {
        timer_del(p->timer);
        return;
    }

    tpu_finish_frames(p);
    tpu_advance_counters(p, MIN(tpu_get_pending_ticks(p), tpu_get_ticks_to_next_frame(p) - 1));
    p->next = tpu_ticks_to_time(p, tpu_get_ticks_to_next_frame(p));
    p->next = tpu_run_irq(p, p->next);
    p->next = tpu_run_events(p, p->next);
    timer_mod(p->timer, p->next);
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): between deadlines no frame, IRQ or
 * latched event can fire. Advance to the same tick without rescanning
 * them. Rearm as usual to retain the order of simultaneous timers. */
static void w64_tpu_sync_access(IfxTpuKernel *p)
{
    if (p->enabled && p->freq && !p->clock_stopped &&
        p->next >= 0 && p->timer->expire_time == p->next) {
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

        if (now >= p->start && now < p->next) {
            uint64_t ticks = muldiv64(now - p->start, p->counter_input_hz,
                                      NANOSECONDS_PER_SECOND) /
                             TPU_COUNTER_INPUT_DIVIDER;
            if (ticks - p->start_ticks < tpu_get_ticks_to_next_frame(p)) {
                tpu_advance_counters(p, ticks - p->start_ticks);
                timer_mod(p->timer, p->next);
                return;
            }
        }
    }
    tpu_update_timer(p);
}
#endif

static void tpu_timer_callback(void *opaque) {
    tpu_update_timer(opaque);
}

static void tpu_restart_counters(IfxTpuKernel *p) {
    p->reference_counter = 0;
    p->current_counter = 0;
    p->irq_fired = 0;
    p->next = 0;
    p->frame_ticks = tpu_regular_frame_ticks(p);
    p->next_frame_ticks = 0;
    p->frame_corrected = false;
    p->active_offset = p->offset;
}

void ifx_tpu_kernel_update(IfxTpuKernel *p) {
    if (p->clock_stopped)
        return;

    bool was_enabled = p->enabled;
    if (was_enabled)
        tpu_update_timer(p);

    // Input freq for module
    uint32_t ftpu = p->klass->get_clock_hz(p);

    // Update clock
    if ((p->gsmclk3 & TPU_GSMCLK3_INIT) || (p->gsmclk3 & TPU_GSMCLK3_LOAD)) {
        p->K = (p->gsmclk1 & TPU_GSMCLK1_K) >> TPU_GSMCLK1_K_SHIFT;
        p->L = (p->gsmclk2 & TPU_GSMCLK2_L) >> TPU_GSMCLK2_L_SHIFT;

        p->gsmclk3 &= ~(TPU_GSMCLK3_INIT | TPU_GSMCLK3_LOAD);
    }

    // Input freq for TPU counter
    uint32_t new_input_hz;
    if (p->L == 0 && p->K == 0) {
        new_input_hz = ftpu;
    } else {
        new_input_hz = ftpu > 0 ? ftpu / p->L * p->K : 0;
    }
    uint32_t new_freq = new_input_hz / TPU_COUNTER_INPUT_DIVIDER;

    // Reset counter when TPU_PARAM_TINI=0
    if (!(p->param & TPU_PARAM_TINI)) {
        tpu_restart_counters(p);
        p->ceap = p->eapb;
        p->event_pending = false;
        tpu_set_triggers(p, 0);
    }

    bool enabled = p->klass->is_enabled(p) && (p->param & TPU_PARAM_TINI) != 0 && p->overflow >= 2;
    if (p->counter_input_hz != new_input_hz) {
        p->counter_input_hz = new_input_hz;
        p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        p->start_ticks = 0;
        if (new_input_hz == 0)
            tpu_rfssc_abort(p, p->start);
    }
    if (p->freq != new_freq || p->enabled != enabled) {
        p->freq = new_freq;
        p->enabled = enabled;
        clock_update_hz(p->gsm_clock, p->freq);
        DEBUG_LOG(&p->dbg, "ftpu=%d, fcounter=%d [%s]\n", ftpu, p->freq, p->enabled ? "ON" : "OFF");
    }

    if (p->enabled && !was_enabled) {
        tpu_restart_counters(p);
        if ((p->active_offset & TPU_OFFSET_VALUE) == 0) {
            tpu_load_events(p);
        } else {
            tpu_begin_event_frame(p);
        }
        tpu_set_triggers(p, 0);
        p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        p->start_ticks = 0;
    }

    tpu_update_timer(p);
}

static uint32_t tpu_ram_read(IfxTpuKernel *p, uint32_t offset, unsigned size) {
    uint32_t word = p->ram[offset / TPU_RAM_WORD_STRIDE];

    return extract32(word, (offset % TPU_RAM_WORD_STRIDE) * 8, size * 8);
}

void ifx_tpu_kernel_write_ram(IfxTpuKernel *p, uint32_t index, uint16_t value) {
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): no clock or event changes. */
    w64_tpu_sync_access(p);
#else
    tpu_update_timer(p);
#endif
    p->ram[index] = index < TPU_RF_RAM_WORDS ? value & TPU_RF_RAM_WORD_MASK : value;
}

static void tpu_ram_write(IfxTpuKernel *p, uint32_t offset, uint32_t value, unsigned size) {
    uint32_t index = offset / TPU_RAM_WORD_STRIDE;

    ifx_tpu_kernel_write_ram(p, index, deposit32(p->ram[index], (offset % TPU_RAM_WORD_STRIDE) * 8, size * 8, value));
}

uint32_t ifx_tpu_kernel_read(IfxTpuKernel *p, uint32_t offset, unsigned size) {
    uint32_t value = 0;

    switch (offset) {
        case TPU_ID:
            value = p->module_id;
            break;

        case TPU_RFCON1:
            value = p->rfcon1;
            break;

        case TPU_RFCON2:
            ifx_tpu_kernel_advance_rfssc(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            value = p->rfcon2;
            break;

        case TPU_RFSSCTB:
            value = 0;
            break;

        case TPU_CORRECTION:
            value = p->correction;
            break;

        case TPU_OVERFLOW:
            value = p->overflow;
            break;

        case TPU_INT0:
            value = p->intr[0];
            break;

        case TPU_INT1:
            value = p->intr[1];
            break;

        case TPU_OFFSET:
            value = p->active_offset;
            break;

        case TPU_SKIP:
            value = p->skip;
            break;

        case TPU_PARAM:
            value = p->param;
            break;

        case TPU_FADE:
            value = p->fade;
            break;

        case TPU_GSMCLK1:
            value = p->gsmclk1;
            break;

        case TPU_GSMCLK2:
            value = p->gsmclk2;
            break;

        case TPU_GSMCLK3:
            value = p->gsmclk3;
            break;

        case TPU_COUNTER:
#ifdef CONFIG_TCG_WASM64
            /* WASM PORT FAST PATH (removable): no clock or event changes. */
            w64_tpu_sync_access(p);
#else
            tpu_update_timer(p);
#endif
            value = p->current_counter & TPU_COUNTER_VALUE;
            break;

        case TPU_CEAP:
            value = p->ceap;
            break;

        case TPU_EAPT:
            value = p->eapt;
            break;

        case TPU_EAPB:
            value = p->eapb;
            break;

        case TPU_TGER:
            value = p->tger;
            break;

        case TPU_UNK:
            value = p->unk;
            break;

        case TPU_RAM0 ... (TPU_RAM0 + TPU_RAM_SIZE - 1):
            value = tpu_ram_read(p, offset - TPU_RAM0, size);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02X\n", offset);
            break;
    }

    return value;
}

void ifx_tpu_kernel_write(IfxTpuKernel *p, uint32_t offset, uint32_t value, unsigned size) {
    switch (offset) {
        case TPU_RFCON1:
            p->rfcon1 = value;
            tpu_rfssc_drive_idle_strobes(p);
            break;

        case TPU_RFCON2: {
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

            ifx_tpu_kernel_advance_rfssc(p, now);
            p->rfcon2 = value;
            if (!(value & TPU_RFCON2_SSCEN)) {
                tpu_rfssc_abort(p, now);
            } else if (!p->rfssc_shifting && tpu_rfssc_can_load_buffer(p)) {
                tpu_rfssc_load_buffer(p, now);
                tpu_rfssc_schedule(p);
            }
            break;
        }

        case TPU_RFSSCTB: {
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

            DEBUG_LOG(&p->dbg, "RF control: %04X\n", (uint16_t) value);
            ifx_tpu_kernel_advance_rfssc(p, now);
            p->rfssc_tb = (uint16_t) value;
            p->rfssc_buffer_full = true;
            if (!p->rfssc_shifting && tpu_rfssc_can_load_buffer(p)) {
                tpu_rfssc_load_buffer(p, now);
                tpu_rfssc_schedule(p);
            }
            break;
        }

        case TPU_CORRECTION:
            tpu_update_timer(p);
            if (p->frame_corrected || p->next_frame_ticks != 0)
                break;

            p->correction = value;
            if (p->enabled) {
                uint32_t correction_ticks = (p->correction & TPU_CORRECTION_VALUE) + 1;
                bool next_frame = (p->correction & TPU_CORRECTION_CTRL) != 0 || correction_ticks <= p->reference_counter;

                if (next_frame) {
                    p->next_frame_ticks = correction_ticks;
                } else {
                    p->frame_ticks = correction_ticks;
                    p->frame_corrected = true;
                }
            }
            break;

        case TPU_OVERFLOW:
            tpu_update_timer(p);
            p->overflow = value & TPU_OVERFLOW_VALUE;
            p->frame_ticks = tpu_regular_frame_ticks(p);
            p->next_frame_ticks = 0;
            p->frame_corrected = false;
            break;

        case TPU_INT0:
            p->intr[0] = value;
            break;

        case TPU_INT1:
            p->intr[1] = value;
            break;

        case TPU_OFFSET:
            tpu_update_timer(p);
            p->offset = value;
            if (!(value & TPU_OFFSET_CTRL))
                p->active_offset = value;
            break;

        case TPU_SKIP:
            tpu_update_timer(p);
            p->skip = value & (TPU_SKIP_SKIPN | TPU_SKIP_SKIPC);
            break;

        case TPU_PARAM:
            p->param = value;
            break;

        case TPU_FADE:
            p->fade = value;
            break;

        case TPU_GSMCLK1:
            p->gsmclk1 = value;
            break;

        case TPU_GSMCLK2:
            p->gsmclk2 = value;
            break;

        case TPU_GSMCLK3:
            p->gsmclk3 = value;
            break;

        case TPU_CEAP:
            p->ceap = value & TPU_CEAP_VALUE;
            break;

        case TPU_EAPT:
            p->next_eapt = (value & TPU_EAPT_VALUE);
            break;

        case TPU_EAPB:
            p->next_eapb = (value & TPU_EAPB_VALUE);
            break;

        case TPU_TGER:
            p->next_tger = value;
            break;

        case TPU_UNK:
            p->unk = value;
            break;

        case TPU_RAM0 ... (TPU_RAM0 + TPU_RAM_SIZE - 1):
            tpu_ram_write(p, offset - TPU_RAM0, value, size);
#ifdef CONFIG_TCG_WASM64
            /* WASM PORT FAST PATH (removable): the RAM accessor has just
             * synchronized and rearmed the active timer. The next event
             * is latched. Clock and enable changes trigger their own
             * updates, and a RAM store changes neither. Leave inactive
             * reset, clock loads and due timers to the normal path. */
            if (p->enabled && p->freq && !p->clock_stopped &&
                (p->param & TPU_PARAM_TINI) &&
                !(p->gsmclk3 & (TPU_GSMCLK3_INIT | TPU_GSMCLK3_LOAD)) &&
                p->timer->expire_time == p->next &&
                p->next > qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)) {
                return;
            }
#endif
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02X = %08X\n", offset, value);
            break;
    }

    ifx_tpu_kernel_update(p);
}

const TpuRegisterMap ifx_tpu_register_map_32 = {
    .size = TPU_IO_SIZE,
    .debug_regs = &ifx_tpu_debug_regs,
    .read = ifx_tpu_kernel_read,
    .write = ifx_tpu_kernel_write,
};

int64_t ifx_tpu_kernel_stop_clock(IfxTpuKernel *p) {
    tpu_update_timer(p);
    p->stop_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    ifx_tpu_kernel_advance_rfssc(p, p->stop_ns);
    p->clock_stopped = true;
    timer_del(p->timer);
    timer_del(p->rfssc_timer);
    clock_update_hz(p->gsm_clock, 0);
    return p->stop_ns;
}

void ifx_tpu_kernel_resume_clock(IfxTpuKernel *p, int64_t resume_ns) {
    int64_t stopped_ns = resume_ns - p->stop_ns;
    p->clock_stopped = false;
    p->start += stopped_ns;
    p->rfssc_deadline += stopped_ns;
    clock_update_hz(p->gsm_clock, p->freq);
    tpu_rfssc_schedule(p);
    ifx_tpu_kernel_update(p);
}

static void tpu_init(Object *obj) {
    IfxTpuKernel *p = IFX_TPU_KERNEL(obj);

    p->klass = IFX_TPU_KERNEL_GET_CLASS(obj);
    qdev_init_gpio_out_named(DEVICE(obj), &p->rfclk, "RFCLK", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->rfdata, "RFDATA", 1);
    for (size_t i = 0; i < TPU_RFSSC_STROBE_COUNT; i++) {
        g_autofree char *bus_name = g_strdup_printf("RFSSC%zu", i);
        g_autofree char *strobe = g_strdup_printf("RFSTR%zu", i);
        const char *lines[THREE_WIRE_SERIAL_PINS] = {
            [THREE_WIRE_SERIAL_PIN_CLK] = "RFCLK",
            [THREE_WIRE_SERIAL_PIN_DATA] = "RFDATA",
            [THREE_WIRE_SERIAL_PIN_STROBE] = strobe,
        };
        qdev_init_gpio_out_named(DEVICE(obj), &p->rfstr[i], strobe, 1);
        p->rfssc_bus[i] = three_wire_serial_bus_init(DEVICE(obj), bus_name);
        pin_group_add_bus(DEVICE(obj), bus_name, &three_wire_serial_pin_protocol, lines, BUS(p->rfssc_bus[i]));
    }
    for (size_t i = 0; i < TPU_SIGNAL_COUNT; i++)
        qdev_init_gpio_out_named(DEVICE(obj), &p->signal_outputs[i], SIGNAL_NAMES[i], 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->adctrig, "ADCTRIG", 1);
    p->gsm_clock = qdev_init_clock_out(DEVICE(obj), "GSM_CLOCK");
    qdev_init_gpio_out_named(DEVICE(obj), &p->slpstart, "SLPSTART", 1);
    p->timer = timer_new_full(NULL, QEMU_CLOCK_VIRTUAL, SCALE_NS, QEMU_TIMER_ATTR_EXACT, tpu_timer_callback, p);
    p->rfssc_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, tpu_rfssc_timer_callback, p);
}

static void tpu_finalize(Object *obj) {
    IfxTpuKernel *p = IFX_TPU_KERNEL(obj);

    timer_free(p->rfssc_timer);
    timer_free(p->timer);
}

void ifx_tpu_kernel_realize(IfxTpuKernel *p) {
    for (size_t i = 0; i < ARRAY_SIZE(tpu_configs); i++) {
        if ((p->module_id & ~MOD_ID_REV) == tpu_configs[i].module_id)
            p->config = &tpu_configs[i];
    }
    g_assert(p->config != NULL);
}

void ifx_tpu_kernel_reset(IfxTpuKernel *p) {
    timer_del(p->timer);
    p->clock_stopped = false;
    tpu_rfssc_abort(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    memset(p->ram, 0, sizeof(p->ram));
    p->correction = 0;
    p->overflow = TPU_OVERFLOW_RESET;
    p->offset = 0;
    p->param = 0;
    p->skip = 0;
    for (size_t i = 0; i < ARRAY_SIZE(p->intr); i++)
        p->intr[i] = TPU_INT_VALUE;

    p->gsmclk1 = p->config->gsmclk1;
    p->gsmclk2 = p->config->gsmclk2;
    p->gsmclk3 = 0;
    p->ceap = 0;
    p->eapt = 0;
    p->eapb = 0;
    p->next_eapt = 0;
    p->next_eapb = 0;
    p->tger = 0;
    p->next_tger = 0;
    p->rfcon1 = 0;
    p->rfcon2 = 0;
    p->rfssc_tb = 0;
    p->rfssc_buffer_full = false;
    p->rfssc_series_burst = false;
    p->rfssc_strobe = 0;
    p->rfssc_series_index = 0;
    p->rfssc_series_limit = 0;
    p->rfssc_deadline = 0;
    tpu_rfssc_drive_idle_strobes(p);
    p->fade = TPU_FADE_RESET;
    for (size_t i = 0; i < TPU_SIGNAL_COUNT; i++)
        tpu_set_signal(p, i, false);

    p->enabled = false;
    p->freq = 0;
    clock_update_hz(p->gsm_clock, 0);
    p->counter_input_hz = 0;
    p->start = 0;
    p->start_ticks = 0;
    tpu_restart_counters(p);
    p->event_pending = false;
    p->timing_advance = 0;
    tpu_set_triggers(p, 0);
    p->L = p->config->gsmclk2;
    p->K = p->config->gsmclk1;
    p->unk = 0;

    ifx_tpu_kernel_update(p);
}

static const Property tpu_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxTpuKernel, module_id, TPU_ID_BASE),
};

static void tpu_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), tpu_properties);
}

static const TypeInfo tpu_info = {
    .name           = TYPE_IFX_TPU_KERNEL,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxTpuKernel),
    .instance_init  = tpu_init,
    .instance_finalize = tpu_finalize,
    .class_size     = sizeof(IfxTpuKernelClass),
    .abstract       = true,
    .class_init     = tpu_class_init,
};

static void tpu_register_types(void) {
    type_register_static(&tpu_info);
}
type_init(tpu_register_types)
