/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"
#include "hw/ssi/three-wire-serial.h"

#include "hw/ifx/adc.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp-signals.h"
#include "regs.h"
#include "hw/ifx/mod.h"
#include "hw/ifx/tpu.h"

#define TYPE_IFX_TPU    "ifx-tpu"
OBJECT_DECLARE_SIMPLE_TYPE(IfxTpu, IFX_TPU)
#define TPU_RAM_WORDS 1024
#define TPU_RF_RAM_WORDS 512
#define TPU_RF_CONTROL_RAM_BASE 64U /* X-Bus offset 0x080 */
#define TPU_TIMER_RAM_WORDS (TPU_RAM_WORDS - TPU_RF_RAM_WORDS)
#define TPU_TIMER_RAM_BASE TPU_RF_RAM_WORDS
#define TPU_RAM_WORD_STRIDE 4
#define TPU_RAM_SIZE (TPU_RAM_WORDS * TPU_RAM_WORD_STRIDE)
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
#define TPU_RFSSC_STROBE_COUNT 4U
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
#define TPU_EVENT_TRIGGER_ADCTRIG BIT(11)
#define TPU_EVENT_DECODER_SHIFT 6
#define TPU_EVENT_DECODER_MASK 0x1F
#define TPU_EVENT_DECODER_EQON_SET 1
#define TPU_EVENT_DECODER_MONON_SET 2
#define TPU_EVENT_DECODER_SCON_SET 3
#define TPU_EVENT_DECODER_FCON_SET 4
#define TPU_EVENT_DECODER_RECEIVE_CLEAR 5
#define TPU_EVENT_DECODER_RXON_SET 6
#define TPU_EVENT_DECODER_RXON_CLEAR 7
#define TPU_EVENT_DECODER_TXON_SET 8
#define TPU_EVENT_DECODER_TXON_CLEAR 9
#define TPU_EVENT_DECODER_FRAME 15
#define TPU_EVENT_DECODER_SYSMCU 16
#define TPU_EVENT_DECODER_CODON_SET 17
#define TPU_EVENT_DECODER_CODON_CLEAR 18
#define TPU_EVENT_GP_FIRST 10
#define TPU_EVENT_GP_LAST 14
#define TPU_GP_COUNT (TPU_EVENT_GP_LAST - TPU_EVENT_GP_FIRST + 1)
#define TPU_OVERFLOW_RESET 0x270F
#define TPU_FADE_RESET 0x0700
#define TPU_GSMCLK1_RESET (1U << TPU_GSMCLK1_K_SHIFT)
#define TPU_GSMCLK2_RESET (2U << TPU_GSMCLK2_L_SHIFT)
#define TPU_COUNTER_INPUT_DIVIDER 6U

struct IfxTpu {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    // regs
    IfxClc clc;
    uint8_t ram[TPU_RAM_SIZE];
    uint32_t correction;
    uint32_t overflow;
    uint32_t offset;
    uint32_t param;
    uint32_t skip;
    uint32_t intr[2];

    IfxSrc src[2];
    IfxSrc gp_src[TPU_GP_COUNT];
    IfxSrc rfssc_src;

    qemu_irq irq[2];
    qemu_irq gp_irq[TPU_GP_COUNT];
    qemu_irq rfssc_irq;
    qemu_irq rfclk;
    qemu_irq rfdata;
    qemu_irq rfstr[TPU_RFSSC_STROBE_COUNT];
    qemu_irq gsm_outputs[IFX_DSP_GSM_SIGNAL_COUNT];
    DeviceState *dsp;
    DeviceState *adc;
    ThreeWireSerialBus *rfssc_bus[TPU_RFSSC_STROBE_COUNT];
    Clock *gsm_clock;
    qemu_irq slpstart;
    uint16_t gsm_signals;

    uint32_t gsmclk1;
    uint32_t gsmclk2;
    uint32_t gsmclk3;

    uint32_t ceap;
    uint32_t eapt;
    uint32_t eapb;
    uint32_t next_eapt;
    uint32_t next_eapb;
    uint32_t tger;
    uint32_t next_tger;
    uint32_t rfcon1;
    uint32_t rfcon2;
    uint16_t rfssc_tb;
    bool rfssc_buffer_full;
    bool rfssc_shifting;
    bool rfssc_start_pending;
    bool rfssc_series;
    bool rfssc_series_burst;
    bool rfssc_strobe_asserted;
    uint8_t rfssc_strobe;
    uint32_t rfssc_series_index;
    uint32_t rfssc_series_limit;
    int64_t rfssc_deadline;
    QEMUTimer *rfssc_timer;
    uint32_t fade;

    uint32_t irq_fired;
    QEMUTimer *timer;

    bool enabled;
    uint32_t freq;
    uint32_t counter_input_hz;
    uint32_t counter;
    int64_t start;
    uint64_t start_ticks;
    int64_t next;
    int64_t armed;
    uint32_t frame_ticks;
    uint32_t next_frame_ticks;
    bool frame_corrected;
    bool skip_extended;
    bool offset_pending;
    bool events_finished;
    bool clock_stopped;
    bool access_blocked;
    int64_t stop_ns;
    int32_t timing_advance;
    uint32_t triggers;

    uint32_t L;
    uint32_t K;

    uint32_t unk;
};

static uint64_t tpu_get_elapsed_ticks(IfxTpu *p) {
    int64_t now = p->clock_stopped ? p->stop_ns : qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t elapsed_ns = now - p->start;
    return muldiv64(elapsed_ns, p->counter_input_hz, NANOSECONDS_PER_SECOND) / TPU_COUNTER_INPUT_DIVIDER;
}

static uint64_t tpu_get_counter(IfxTpu *p) {
    uint64_t counter = p->counter;

    if (p->enabled)
        counter += tpu_get_elapsed_ticks(p) - p->start_ticks;

    return counter;
}

static int64_t tpu_counter_time(IfxTpu *p, uint32_t counter) {
    int64_t ticks = (int64_t) p->start_ticks + counter - p->counter;
    uint64_t input_clocks = (uint64_t) llabs(ticks) * TPU_COUNTER_INPUT_DIVIDER;

    if (ticks < 0)
        return p->start - (int64_t) muldiv64(input_clocks, NANOSECONDS_PER_SECOND, p->counter_input_hz);
    return p->start + (int64_t) muldiv64_round_up(input_clocks, NANOSECONDS_PER_SECOND, p->counter_input_hz);
}

static int64_t tpu_run_irq(IfxTpu *p, int64_t counter, int64_t next) {
    for (int i = 0; i < 2; i++) {
        if (!(p->irq_fired & (1 << i))) {
            if (counter >= p->intr[i]) {
                ifx_src_update(&p->src[i], 0, MOD_SRC_SETR);
                p->irq_fired |= (1 << i);
            } else {
                next = MIN(next, tpu_counter_time(p, p->intr[i]));
            }
        }
    }
    return next;
}

static uint16_t tpu_ram_word_read(IfxTpu *p, uint32_t index) {
    uint32_t offset = index * TPU_RAM_WORD_STRIDE;

    return p->ram[offset] | p->ram[offset + 1] << 8;
}

static bool tpu_rf_telegram_index(IfxTpu *p, uint32_t trigger, uint32_t *index, uint32_t *limit) {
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

static int64_t tpu_gsm_if_cycles_ns(IfxTpu *p, uint32_t cycles) {
    return muldiv64(cycles, NANOSECONDS_PER_SECOND, p->counter_input_hz);
}

static uint32_t tpu_rfssc_bit_cycles(IfxTpu *p) {
    return (p->rfcon2 & TPU_RFCON2_SSCFB) ? TPU_RFSSC_BIT_CYCLES_3_25MHZ : TPU_RFSSC_BIT_CYCLES_6_5MHZ;
}

static void tpu_rfssc_drive_strobe(IfxTpu *p, uint8_t strobe, bool asserted) {
    bool active_high = (p->rfcon1 & (1U << strobe)) != 0;
    qemu_set_irq(p->rfstr[strobe], asserted == active_high);
}

static void tpu_rfssc_drive_idle_strobes(IfxTpu *p) {
    for (uint8_t strobe = 0; strobe < TPU_RFSSC_STROBE_COUNT; strobe++) {
        bool asserted = p->rfssc_strobe_asserted && p->rfssc_strobe == strobe;
        tpu_rfssc_drive_strobe(p, strobe, asserted);
    }
}

static void tpu_rfssc_release_strobe(IfxTpu *p, int64_t timestamp) {
    if (!p->rfssc_strobe_asserted)
        return;

    p->rfssc_strobe_asserted = false;
    tpu_rfssc_drive_strobe(p, p->rfssc_strobe, false);
    three_wire_serial_set_strobe(p->rfssc_bus[p->rfssc_strobe], false, timestamp);
}

static uint32_t tpu_rfssc_wire_value(IfxTpu *p, uint32_t value, uint8_t bits) {
    uint32_t mask = MAKE_64BIT_MASK(0, bits);
    value &= mask;
    if (!(p->rfcon2 & TPU_RFCON2_SSCHB))
        value = revbit32(value) >> (32 - bits);
    return value;
}

static void tpu_rfssc_schedule(IfxTpu *p) {
    if (!p->clock_stopped && (p->rfssc_shifting || p->rfssc_start_pending)) {
        timer_mod(p->rfssc_timer, p->rfssc_deadline);
    } else {
        timer_del(p->rfssc_timer);
    }
}

static void tpu_rfssc_load_word(IfxTpu *p, uint32_t value, uint8_t bits, int64_t timestamp) {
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
    ifx_src_update(&p->rfssc_src, 0, MOD_SRC_SETR);
}

static bool tpu_rfssc_can_load_buffer(IfxTpu *p) {
    return p->rfssc_buffer_full && !p->rfssc_series && (p->rfcon2 & TPU_RFCON2_SSCEN) && p->counter_input_hz > 0;
}

static void tpu_rfssc_load_buffer(IfxTpu *p, int64_t timestamp) {
    uint8_t bits = (p->rfcon2 & TPU_RFCON2_SSCBM) + 1;

    p->rfssc_buffer_full = false;
    tpu_rfssc_load_word(p, p->rfssc_tb, bits, timestamp);
}

static void tpu_rfssc_start_telegram(IfxTpu *p, int64_t timestamp) {
    uint32_t word = TPU_RF_CONTROL_RAM_BASE + p->rfssc_series_index * TPU_RF_TELEGRAM_WORDS;
    uint16_t control = tpu_ram_word_read(p, word);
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
        value = (value << 8) | (tpu_ram_word_read(p, word + i + 1) & TPU_RF_TELEGRAM_DATA_MASK);

    DEBUG_LOG(&p->dbg, "RF telegram: slot=%u control=%04X bits=%u value=%08X\n",
        p->rfssc_series_index, control, bits, value);

    p->rfssc_series_burst = (control & TPU_RF_TELEGRAM_BURST) != 0;
    p->rfssc_series_index++;
    p->rfcon2 = tpu_rf_telegram_control(control, bits);
    tpu_rfssc_load_word(p, value, bits, timestamp);
}

static void tpu_rfssc_finish_word(IfxTpu *p) {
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

static void tpu_rfssc_advance(IfxTpu *p, int64_t now) {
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
    IfxTpu *p = opaque;
    tpu_rfssc_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void tpu_rfssc_abort(IfxTpu *p, int64_t timestamp) {
    p->rfssc_shifting = false;
    p->rfssc_start_pending = false;
    p->rfssc_series = false;
    tpu_rfssc_release_strobe(p, timestamp);
    tpu_rfssc_schedule(p);
}

static void tpu_rf_control_trigger(IfxTpu *p, int64_t event_time) {
    uint32_t trigger = (p->triggers & TPU_RF_TRIGGER_MASK);
    uint32_t index;
    uint32_t limit;

    if (!tpu_rf_telegram_index(p, trigger, &index, &limit))
        return;

    DEBUG_LOG(&p->dbg, "RF trigger: counter=%04X trigger=%u slot=%u\n", p->counter, trigger, index);
    tpu_rfssc_abort(p, event_time);
    p->rfssc_series = true;
    p->rfssc_series_index = index;
    p->rfssc_series_limit = limit;
    p->rfssc_start_pending = true;
    p->rfssc_deadline = event_time + tpu_gsm_if_cycles_ns(p, TPU_RF_TELEGRAM_START_CYCLES);
    tpu_rfssc_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void tpu_set_triggers(IfxTpu *p, uint32_t triggers, int64_t timestamp_ns) {
    p->triggers = triggers & TPU_EVENT_TRIGGER_MASK;
    if (p->adc != NULL)
        ifx_adc_set_trigger(p->adc, (p->triggers & TPU_EVENT_TRIGGER_ADCTRIG) != 0, timestamp_ns);
}

static void tpu_begin_event_frame(IfxTpu *p) {
    p->ceap = p->eapb;
    p->events_finished = false;
}

static void tpu_set_gsm_signal(
    IfxTpu *p,
    IfxDspGsmSignal signal,
    bool level,
    int64_t timestamp_ns
) {
    static const char *const SIGNAL_NAMES[] = {
        [IFX_DSP_GSM_SIGNAL_EQON] = "EQON",
        [IFX_DSP_GSM_SIGNAL_MONON] = "MONON",
        [IFX_DSP_GSM_SIGNAL_SCON] = "SCON",
        [IFX_DSP_GSM_SIGNAL_FCON] = "FCON",
        [IFX_DSP_GSM_SIGNAL_RXON] = "RXON",
        [IFX_DSP_GSM_SIGNAL_TXON] = "TXON",
        [IFX_DSP_GSM_SIGNAL_CODON] = "CODON",
        [IFX_DSP_GSM_SIGNAL_FRAME] = "FRAME",
        [IFX_DSP_GSM_SIGNAL_SYSMCU] = "SYSMCU",
    };
    uint16_t mask = (uint16_t) BIT(signal);

    if (((p->gsm_signals & mask) != 0) == level)
        return;
    if (level) {
        p->gsm_signals |= mask;
    } else {
        p->gsm_signals &= (uint16_t) ~mask;
    }
    DEBUG_LOG(&p->dbg, "GSM signal: counter=%04X time=%" PRId64 " ns signal=%s level=%u\n", p->counter,
        timestamp_ns, SIGNAL_NAMES[signal], level);
    if (p->dsp != NULL)
        ifx_dsp_set_gsm_signal(p->dsp, signal, level, timestamp_ns);
    qemu_set_irq(p->gsm_outputs[signal], level);
}

static void tpu_decode_gsm_signal(IfxTpu *p, uint32_t decoder, int64_t timestamp_ns) {
    switch (decoder) {
        case TPU_EVENT_DECODER_EQON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_EQON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_MONON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_MONON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_SCON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_SCON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_FCON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_FCON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_RECEIVE_CLEAR:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_EQON, false, timestamp_ns);
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_MONON, false, timestamp_ns);
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_SCON, false, timestamp_ns);
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_FCON, false, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_RXON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_RXON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_RXON_CLEAR:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_RXON, false, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_TXON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_TXON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_TXON_CLEAR:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_TXON, false, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_FRAME:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_FRAME, true, timestamp_ns);
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_FRAME, false, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_SYSMCU:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_SYSMCU, true, timestamp_ns);
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_SYSMCU, false, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_CODON_SET:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_CODON, true, timestamp_ns);
            break;

        case TPU_EVENT_DECODER_CODON_CLEAR:
            tpu_set_gsm_signal(p, IFX_DSP_GSM_SIGNAL_CODON, false, timestamp_ns);
            break;
    }
}

static void tpu_execute_event(
    IfxTpu *p,
    uint32_t event,
    uint16_t control,
    uint16_t timer_bits_low,
    int64_t timestamp_ns
) {
    uint32_t timer_bits = ((control & TPU_EVENT_TIMER_BITS_HIGH_MASK) << 16) | timer_bits_low;
    uint32_t old_triggers = p->triggers;
    uint32_t new_triggers;
    uint32_t high_triggers;
    uint32_t decoder;

    switch (control & TPU_EVENT_TYPE_MASK) {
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

    tpu_set_triggers(p, new_triggers, timestamp_ns);
    decoder = (p->triggers >> TPU_EVENT_DECODER_SHIFT) & TPU_EVENT_DECODER_MASK;
    uint32_t rf_trigger = (p->triggers & TPU_RF_TRIGGER_MASK);
    DEBUG_LOG(&p->dbg, "event execute: event=%03X counter=%04X control=%04X action=%04X triggers=%06X->%06X decoder=%u rf=%u\n",
        event, p->counter, control, timer_bits_low, old_triggers, p->triggers, decoder, rf_trigger);
    tpu_rf_control_trigger(p, timestamp_ns);
    tpu_decode_gsm_signal(p, decoder, timestamp_ns);
    if (decoder >= TPU_EVENT_GP_FIRST && decoder <= TPU_EVENT_GP_LAST)
        ifx_src_update(&p->gp_src[decoder - TPU_EVENT_GP_FIRST], 0, MOD_SRC_SETR);
}

static int64_t tpu_run_events(IfxTpu *p, uint32_t counter, int64_t next) {
    while (!p->events_finished && p->ceap < p->eapt) {
        if (p->ceap > TPU_TIMER_RAM_WORDS - TPU_EVENT_WORDS) {
            p->events_finished = true;
            break;
        }

        uint32_t word = TPU_TIMER_RAM_BASE + p->ceap;
        uint16_t control = tpu_ram_word_read(p, word);
        uint16_t value = tpu_ram_word_read(p, word + 1);
        uint16_t timer_bits_low = tpu_ram_word_read(p, word + 2);
        uint32_t group = (control & TPU_EVENT_GROUP_MASK) >> TPU_EVENT_GROUP_SHIFT;

        if (!(p->tger & (1U << group))) {
            p->ceap += TPU_EVENT_WORDS;
            continue;
        }

        if ((control & TPU_EVENT_TYPE_MASK) == TPU_EVENT_TYPE_ADVANCE) {
            p->timing_advance = sextract32(value, 0, 15);
            p->ceap += TPU_EVENT_WORDS;
            continue;
        }

        uint32_t compare = (value + p->timing_advance) & TPU_COUNTER_VALUE;
        if (compare == 0)
            compare = 1;
        if (counter < compare) {
            next = MIN(next, tpu_counter_time(p, compare));
            break;
        }

        int64_t event_time_ns = tpu_counter_time(p, compare);

        tpu_execute_event(p, p->ceap, control, timer_bits_low, event_time_ns);
        p->ceap += TPU_EVENT_WORDS;
    }

    if (!p->events_finished && p->ceap >= p->eapt) {
        p->ceap = p->eapb;
        p->events_finished = true;

        if (p->ceap + TPU_EVENT_WORDS < p->eapt) {
            uint32_t word = TPU_TIMER_RAM_BASE + p->ceap;
            uint16_t compare = tpu_ram_word_read(p, word + 1);
            if (((compare + p->timing_advance) & TPU_COUNTER_VALUE) < counter)
                p->ceap += TPU_EVENT_WORDS;
        }
    }

    return next;
}

static uint32_t tpu_regular_frame_ticks(IfxTpu *p) {
    return p->overflow + 1;
}

static void tpu_finish_frame(IfxTpu *p) {
    uint32_t regular_frame_ticks = tpu_regular_frame_ticks(p);
    uint32_t final_counter = p->frame_ticks - 1;
    int64_t final_time_ns = tpu_counter_time(p, final_counter);

    tpu_run_irq(p, final_counter, final_time_ns);
    tpu_run_events(p, final_counter, final_time_ns);

    if ((p->skip & TPU_SKIP_SKIPC) && !p->skip_extended) {
        p->frame_ticks += regular_frame_ticks;
        p->skip_extended = true;
        return;
    }

    p->counter -= p->frame_ticks;
    p->irq_fired = 0;
    p->frame_corrected = p->next_frame_ticks != 0;
    p->frame_ticks = p->next_frame_ticks ? p->next_frame_ticks : regular_frame_ticks;
    p->next_frame_ticks = 0;
    p->eapt = p->next_eapt;
    p->eapb = p->next_eapb;
    p->tger = p->next_tger;
    tpu_begin_event_frame(p);

    if (p->skip_extended) {
        p->skip &= ~TPU_SKIP_SKIPC;
        p->skip_extended = false;
    }
    if (p->skip & TPU_SKIP_SKIPN) {
        p->skip &= ~TPU_SKIP_SKIPN;
        p->skip |= TPU_SKIP_SKIPC;
    }
    qemu_irq_pulse(p->slpstart);
}

/*
 * Bring the counter, the frame, the interrupts and the event list up to
 * the current virtual time and recompute p->next.  Everything
 * tpu_update_timer() does except arming the QEMU timer.
 */
static void tpu_advance(IfxTpu *p) {
    uint64_t elapsed_ticks = tpu_get_elapsed_ticks(p);
    p->counter += elapsed_ticks - p->start_ticks;
    p->start_ticks = elapsed_ticks;

    while (p->counter >= p->frame_ticks)
        tpu_finish_frame(p);

    p->next = tpu_counter_time(p, p->frame_ticks);
    p->next = tpu_run_irq(p, p->counter, p->next);
    p->next = tpu_run_events(p, p->counter, p->next);
}

static void tpu_update_timer(IfxTpu *p) {
    if (!p->enabled || p->freq == 0 || p->clock_stopped) {
        timer_del(p->timer);
        return;
    }

    tpu_advance(p);

    /*
     * WASM PORT FAST PATH (removable): D7, re-arm only when the deadline
     * moved or the timer is not pending; every TPU register write ends
     * here, and timer_mod() takes and walks the timer list.
     */
    if (p->armed != p->next || !timer_pending(p->timer)) {
        p->armed = p->next;
        timer_mod(p->timer, p->next);
    }
}

static void tpu_timer_callback(void *opaque) {
    tpu_update_timer(opaque);
}

static void tpu_apply_offset(IfxTpu *p) {
    uint32_t offset = p->offset & TPU_OFFSET_VALUE;

    if (offset == 0)
        return;
    if (p->offset & TPU_OFFSET_CTRL) {
        p->frame_ticks += offset + 1;
    } else {
        p->frame_ticks = offset + 1;
    }
}

static void tpu_update_state(IfxTpu *p) {
    if (p->clock_stopped)
        return;

    bool was_enabled = p->enabled;

    // Input freq for module
    uint32_t ftpu = ifx_clc_get_hz(&p->clc);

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

    bool new_enabled = ifx_clc_is_enabled(&p->clc) && new_freq > 0 &&
        (p->param & TPU_PARAM_TINI) != 0 && p->overflow >= 2;

    /*
     * WASM PORT FAST PATH (removable): D7, advance at the old rate only
     * when a rate, enable or TINI change consumes it; otherwise
     * tpu_update_timer() below advances once, at the same instant and
     * rate, and nothing in between reads the counter.
     */
    if (was_enabled && (p->counter_input_hz != new_input_hz || p->freq != new_freq ||
                p->enabled != new_enabled || !(p->param & TPU_PARAM_TINI))) {
        tpu_advance(p);
    }

    // Reset counter when TPU_PARAM_TINI=0
    if (!(p->param & TPU_PARAM_TINI)) {
        p->counter = 0;
        p->irq_fired = 0;
        p->next = 0;
        p->frame_ticks = tpu_regular_frame_ticks(p);
        p->next_frame_ticks = 0;
        p->frame_corrected = false;
        p->skip_extended = false;
        tpu_begin_event_frame(p);
        p->timing_advance = 0;
        tpu_set_triggers(p, 0, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }

    bool enabled = ifx_clc_is_enabled(&p->clc) && (p->param & TPU_PARAM_TINI) != 0 && p->overflow >= 2;
    if (p->counter_input_hz != new_input_hz) {
        p->counter_input_hz = new_input_hz;
        p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        p->start_ticks = 0;
        if (new_input_hz == 0)
            tpu_rfssc_abort(p, p->start);
    }
    if (p->freq != new_freq || p->enabled != new_enabled) {
        p->freq = new_freq;
        p->enabled = new_enabled;
        clock_update_hz(p->gsm_clock, p->freq);
        DEBUG_LOG(&p->dbg, "input=%d, ftpu=%d, fcounter=%d [%s]\n", ifx_clc_get_input_hz(&p->clc), ftpu,
            p->freq, p->enabled ? "ON" : "OFF");
    }

    if (p->enabled && !was_enabled) {
        p->counter = 0;
        p->irq_fired = 0;
        p->frame_ticks = tpu_regular_frame_ticks(p);
        p->next_frame_ticks = 0;
        p->frame_corrected = false;
        p->skip_extended = false;
        p->eapt = p->next_eapt;
        p->eapb = p->next_eapb;
        p->tger = p->next_tger;
        tpu_begin_event_frame(p);
        p->timing_advance = 0;
        tpu_set_triggers(p, 0, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        p->start_ticks = 0;
        if (p->offset_pending)
            tpu_apply_offset(p);
        p->offset_pending = false;
    }

    tpu_update_timer(p);
}

static void tpu_clock_update(void *opaque) {
    tpu_update_state(opaque);
}

static uint32_t tpu_ram_read(IfxTpu *p, uint32_t offset, size_t size) {
    uint8_t *data = p->ram;
    offset -= TPU_RAM0;
    switch (size) {
        case 1:     return data[offset];
        case 2:     return data[offset] | (data[offset + 1] << 8);
        case 4:     return data[offset] | (data[offset + 1] << 8) | (data[offset + 2] << 16) | (data[offset + 3] << 24);
        default:    abort();
    }
}

static void tpu_ram_write(IfxTpu *p, uint32_t offset, uint32_t value, size_t size) {
    uint8_t *data = p->ram;
    offset -= TPU_RAM0;
    switch (size) {
        case 1:
            data[offset] = value & 0xFF;
            break;

        case 2:
            data[offset] = value & 0xFF;
            data[offset + 1] = (value >> 8) & 0xFF;
            break;

        case 4:
            data[offset] = value & 0xFF;
            data[offset + 1] = (value >> 8) & 0xFF;
            data[offset + 2] = (value >> 16) & 0xFF;
            data[offset + 3] = (value >> 24) & 0xFF;
            break;

        default:
            abort();
    }

    uint32_t word_offset = offset / TPU_RAM_WORD_STRIDE * TPU_RAM_WORD_STRIDE;
    uint16_t word_mask = word_offset / TPU_RAM_WORD_STRIDE < TPU_RF_RAM_WORDS ? TPU_RF_RAM_WORD_MASK : UINT16_MAX;
    uint16_t word = (data[word_offset] | data[word_offset + 1] << 8) & word_mask;
    data[word_offset] = word;
    data[word_offset + 1] = word >> 8;
    data[word_offset + 2] = 0;
    data[word_offset + 3] = 0;
}

static uint64_t tpu_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxTpu *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case TPU_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case TPU_ID:
            value = 0xF021C000 | p->revision;
            break;

        case TPU_RFCON1:
            value = p->rfcon1;
            break;

        case TPU_RFCON2:
            tpu_rfssc_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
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

        case TPU_SRC0:
            value = ifx_src_get(&p->src[0]);
            break;

        case TPU_SRC1:
            value = ifx_src_get(&p->src[1]);
            break;

        case TPU_OFFSET:
            value = p->offset;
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
            value = tpu_get_counter(p);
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
            value = tpu_ram_read(p, haddr, size);
            break;

        case TPU_RFSSC_SRC:
            tpu_rfssc_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            value = ifx_src_get(&p->rfssc_src);
            break;

        case TPU_GP_SRC0:
        case TPU_GP_SRC1:
        case TPU_GP_SRC2:
        case TPU_GP_SRC3:
        case TPU_GP_SRC4:
            value = ifx_src_get(&p->gp_src[(haddr - TPU_GP_SRC0) / 4]);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

/*
 * WASM PORT FAST PATH (removable): D7, a RAM word moves p->next only if it
 * is in the event tpu_run_events() stopped on (ceap..ceap+2).  The scan
 * re-reads RAM and caches nothing, and any other word is read no earlier
 * than p->next or the next frame, when the armed timer rescans the list.
 */
static bool tpu_ram_write_moves_deadline(IfxTpu *p, uint32_t offset) {
    uint32_t word = (offset - TPU_RAM0) / TPU_RAM_WORD_STRIDE;

    if (word < TPU_TIMER_RAM_BASE || p->events_finished)
        return false;

    word -= TPU_TIMER_RAM_BASE;
    return word >= p->ceap && word < p->ceap + TPU_EVENT_WORDS;
}

static void tpu_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxTpu *p = (struct IfxTpu *) opaque;

    switch (haddr) {
        case TPU_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case TPU_RFCON1:
            p->rfcon1 = value;
            tpu_rfssc_drive_idle_strobes(p);
            break;

        case TPU_RFCON2: {
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

            tpu_rfssc_advance(p, now);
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
            tpu_rfssc_advance(p, now);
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
                bool next_frame = (p->correction & TPU_CORRECTION_CTRL) != 0 || correction_ticks <= p->counter;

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

        case TPU_SRC0:
            ifx_src_set(&p->src[0], value);
            break;

        case TPU_SRC1:
            ifx_src_set(&p->src[1], value);
            break;

        case TPU_OFFSET:
            tpu_update_timer(p);
            p->offset = value;
            if (p->enabled) {
                tpu_apply_offset(p);
            } else {
                p->offset_pending = true;
            }
            break;

        case TPU_SKIP:
            tpu_update_timer(p);
            p->skip = value & (TPU_SKIP_SKIPN | TPU_SKIP_SKIPC);
            p->skip_extended = false;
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
            tpu_ram_write(p, haddr, value, size);
            if (!tpu_ram_write_moves_deadline(p, haddr))
                return;
            break;

        case TPU_RFSSC_SRC:
            ifx_src_set(&p->rfssc_src, value);
            break;

        case TPU_GP_SRC0:
        case TPU_GP_SRC1:
        case TPU_GP_SRC2:
        case TPU_GP_SRC3:
        case TPU_GP_SRC4:
            ifx_src_set(&p->gp_src[(haddr - TPU_GP_SRC0) / 4], value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    tpu_update_state(p);
}

static const MemoryRegionOps io_ops = {
    .read           = tpu_io_read,
    .write          = tpu_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static MemTxResult tpu_stopped_read(void *opaque, hwaddr haddr, uint64_t *value, unsigned size, MemTxAttrs _attrs) {
    IfxTpu *p = opaque;

    if (p->access_blocked || haddr >= TPU_RAM0) {
        DEBUG_GUEST_ERROR(&p->dbg, "read of %03"PRIX64" without the GSM clock\n", haddr);
        *value = 0;
        return MEMTX_DECODE_ERROR;
    }
    *value = tpu_io_read(p, haddr, size);
    return MEMTX_OK;
}

static MemTxResult tpu_stopped_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size, MemTxAttrs _attrs) {
    IfxTpu *p = opaque;

    if (p->access_blocked) {
        DEBUG_GUEST_ERROR(&p->dbg, "write of %03"PRIX64" without the GSM clock\n", haddr);
        return MEMTX_DECODE_ERROR;
    }
    p->access_blocked = haddr != TPU_CLC;
    tpu_io_write(p, haddr, value, size);
    return MEMTX_OK;
}

static const MemoryRegionOps stopped_io_ops = {
    .read_with_attrs    = tpu_stopped_read,
    .write_with_attrs   = tpu_stopped_write,
    .endianness         = DEVICE_NATIVE_ENDIAN,
    .valid              = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

int64_t ifx_tpu_stop_clock(DeviceState *dev) {
    IfxTpu *p = IFX_TPU(dev);

    tpu_update_timer(p);
    p->stop_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    tpu_rfssc_advance(p, p->stop_ns);
    p->clock_stopped = true;
    timer_del(p->timer);
    timer_del(p->rfssc_timer);
    clock_update_hz(p->gsm_clock, 0);
    if (p->mmio.ops == &io_ops)
        memory_region_set_ops(&p->mmio, &stopped_io_ops, p);
    return p->stop_ns;
}

void ifx_tpu_resume_clock(DeviceState *dev, int64_t resume_ns) {
    IfxTpu *p = IFX_TPU(dev);
    if (!p->clock_stopped)
        return;

    int64_t stopped_ns = resume_ns - p->stop_ns;
    p->clock_stopped = false;
    p->access_blocked = false;
    p->start += stopped_ns;
    p->rfssc_deadline += stopped_ns;
    if (p->mmio.ops == &stopped_io_ops)
        memory_region_set_ops(&p->mmio, &io_ops, p);
    clock_update_hz(p->gsm_clock, p->freq);
    tpu_rfssc_schedule(p);
    tpu_update_state(p);
}

static void tpu_init(Object *obj) {
    IfxTpu *p = IFX_TPU(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, tpu_clock_update, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-tpu", TPU_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->rfssc_irq);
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
    for (size_t i = 0; i < ARRAY_SIZE(p->gp_irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->gp_irq[i]);
    for (size_t i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);
    qdev_init_gpio_out_named(DEVICE(obj), p->gsm_outputs, "GSM", IFX_DSP_GSM_SIGNAL_COUNT);
    p->gsm_clock = qdev_init_clock_out(DEVICE(obj), "GSM_CLOCK");
    qdev_init_gpio_out_named(DEVICE(obj), &p->slpstart, "SLPSTART", 1);
}

static void tpu_realize(DeviceState *dev, Error **errp) {
    IfxTpu *p = IFX_TPU(dev);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_tpu_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_src_init(&p->rfssc_src, p->rfssc_irq);

    for (int i = 0; i < ARRAY_SIZE(p->src); i++) {
        if (!p->irq[i]) {
            error_setg(errp, "%s: INT%d IRQ is not connected", object_get_typename(OBJECT(dev)), i);
            return;
        }
        ifx_src_init(&p->src[i], p->irq[i]);
    }

    for (int i = 0; i < ARRAY_SIZE(p->gp_src); i++) {
        if (!p->gp_irq[i]) {
            error_setg(errp, "%s: INT_GP%d IRQ is not connected", object_get_typename(OBJECT(dev)), i);
            return;
        }
        ifx_src_init(&p->gp_src[i], p->gp_irq[i]);
    }

    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, tpu_timer_callback, p);
    p->rfssc_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, tpu_rfssc_timer_callback, p);
    p->enabled = false;

    tpu_update_state(p);
}

static void tpu_unrealize(DeviceState *dev) {
    IfxTpu *p = IFX_TPU(dev);

    timer_free(p->rfssc_timer);
    timer_free(p->timer);
}

static void tpu_reset(DeviceState *dev) {
    IfxTpu *p = IFX_TPU(dev);

    timer_del(p->timer);
    p->clock_stopped = false;
    p->access_blocked = false;
    if (p->mmio.ops == &stopped_io_ops)
        memory_region_set_ops(&p->mmio, &io_ops, p);
    tpu_rfssc_abort(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    ifx_clc_set(&p->clc, MOD_CLC_DISR);

    ifx_src_reset(&p->rfssc_src);
    for (size_t i = 0; i < ARRAY_SIZE(p->src); i++)
        ifx_src_reset(&p->src[i]);
    for (size_t i = 0; i < ARRAY_SIZE(p->gp_src); i++)
        ifx_src_reset(&p->gp_src[i]);

    memset(p->ram, 0, sizeof(p->ram));
    p->correction = 0;
    p->overflow = TPU_OVERFLOW_RESET;
    p->offset = 0;
    p->param = 0;
    p->skip = 0;
    for (size_t i = 0; i < ARRAY_SIZE(p->intr); i++)
        p->intr[i] = TPU_INT_VALUE;

    p->gsmclk1 = TPU_GSMCLK1_RESET;
    p->gsmclk2 = TPU_GSMCLK2_RESET;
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
    p->irq_fired = 0;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    for (size_t i = 0; i < IFX_DSP_GSM_SIGNAL_COUNT; i++)
        tpu_set_gsm_signal(p, i, false, now_ns);

    p->enabled = false;
    p->freq = 0;
    clock_update_hz(p->gsm_clock, 0);
    p->counter_input_hz = 0;
    p->counter = 0;
    p->start = 0;
    p->start_ticks = 0;
    p->next = 0;
    p->frame_ticks = tpu_regular_frame_ticks(p);
    p->next_frame_ticks = 0;
    p->frame_corrected = false;
    p->skip_extended = false;
    p->offset_pending = false;
    p->events_finished = false;
    p->timing_advance = 0;
    tpu_set_triggers(p, 0, now_ns);
    p->L = 2;
    p->K = 1;
    p->unk = 0;

    tpu_update_state(p);
}

static const Property tpu_properties[] = {
    DEFINE_PROP_UINT32("revision", IfxTpu, revision, 0),
    DEFINE_PROP_LINK("dsp", IfxTpu, dsp, TYPE_IFX_DSP, DeviceState *),
    DEFINE_PROP_LINK("adc", IfxTpu, adc, TYPE_IFX_ADC, DeviceState *),
};

static void tpu_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, tpu_properties);
    device_class_set_legacy_reset(dc, tpu_reset);
    dc->realize = tpu_realize;
    dc->unrealize = tpu_unrealize;
}

static const TypeInfo tpu_info = {
    .name           = TYPE_IFX_TPU,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxTpu),
    .instance_init  = tpu_init,
    .class_init     = tpu_class_init,
};

static void tpu_register_types(void) {
    type_register_static(&tpu_info);
}
type_init(tpu_register_types)
