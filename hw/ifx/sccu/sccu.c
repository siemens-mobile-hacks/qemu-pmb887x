/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "hw/ifx/sccu.h"
#include "hw/ifx/tpu.h"
#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_SCCU   "ifx-sccu"
OBJECT_DECLARE_SIMPLE_TYPE(IfxSccu, IFX_SCCU)

enum {
    SCCU_IRQ_WAKE = 0,
    SCCU_IRQ_HWWUP
};

#define PS_PER_NS 1000ULL
#define PS_PER_SECOND (PS_PER_NS * NANOSECONDS_PER_SECOND)
#define SCCU_REF_RESET 0x5E0
#define SCCU_NQTZ_RESET 0x97
#define SCCU_WAIT_RESET ((3 << SCCU_WAIT_PREWUP_SHIFT) | (0x3F << SCCU_WAIT_WAIT_SHIFT))
#define SCCU_REFERENCE_HZ 13000000
#define SCCU_CALIBRATION_FRAMES 16
#define SCCU_CALIBRATION_INTERVALS (SCCU_CALIBRATION_FRAMES * 8)
#define SCCU_CALIBRATION_INTERVAL_CLOCKS 7500
#define SCCU_CALIBRATION_REFOUT_MIN 16
#define SCCU_SYNC_CLOCKS 3
#define SCCU_WAIT_CLOCKS 4

enum SleepTimerState {
    SLEEP_TIMER_IDLE,
    SLEEP_TIMER_WAIT_FRAME,
    SLEEP_TIMER_STARTING,
    SLEEP_TIMER_RUNNING,
};

struct IfxSccu {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;

    qemu_irq irq[2];
    qemu_irq clk_cpu_en;
    qemu_irq vcxo_en;

    IfxClc clc;
    IfxSrc src[2];

    enum SleepTimerState sleep_state;
    int64_t sleep_start_ns;
    uint64_t frame_ps;
    uint32_t sleep_frames;
    uint32_t end_frame;
    uint32_t tdmout;
    bool prewakeup;
    bool refin_written;
    uint32_t wakeup_levels;

    uint32_t spcr;
    uint32_t slpctrl;
    uint32_t refin;
    uint32_t ref;
    uint32_t nqtz;
    uint32_t scctrl;
    uint32_t wait;
    uint32_t hwwakeup;
    uint32_t sccumsta;
    uint32_t tdmini;

    QEMUTimer *sleep_timer;
    QEMUTimer *cal_timer;
    QEMUTimer *command_timer;
    QEMUTimer *state_timer;
    Clock *clock32;
    DeviceState *tpu;
};

static uint32_t sccu_get_calibration_hz(IfxSccu *p) {
    /* Calibration currently ignores DISR and treats RMC=0 as /1. */
    uint32_t rmc = ifx_clc_get_rmc(&p->clc);
    return clock_get_hz(p->clc.clock) / (rmc ? rmc : 1);
}

static int64_t sccu_get_standby_edge_ns(IfxSccu *p, uint32_t clocks) {
    uint32_t hz = clock_get_hz(p->clock32);
    uint64_t now = muldiv64(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), hz, NANOSECONDS_PER_SECOND);
    return muldiv64_round_up(now + clocks, NANOSECONDS_PER_SECOND, hz);
}

static uint64_t sccu_get_frame_ps(IfxSccu *p) {
    uint32_t refout = (p->ref & SCCU_REF_REFOUT) >> SCCU_REF_REFOUT_SHIFT;
    return MAX(p->nqtz, 1) * PS_PER_SECOND / clock_get_hz(p->clock32) +
        refout * PS_PER_SECOND / (SCCU_CALIBRATION_FRAMES * SCCU_REFERENCE_HZ);
}

static int64_t sccu_get_frame_end_ns(IfxSccu *p, uint32_t frames) {
    return p->sleep_start_ns + DIV_ROUND_UP(frames * p->frame_ps, PS_PER_NS);
}

static uint32_t sccu_get_finished_frames(IfxSccu *p) {
    uint64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->sleep_start_ns;
    return MIN(elapsed_ns * PS_PER_NS / p->frame_ps, p->sleep_frames - 1);
}

static void sccu_update_sleep_end(IfxSccu *p) {
    if (p->sleep_state != SLEEP_TIMER_RUNNING)
        return;

    bool is_stopping = (p->slpctrl & SCCU_SLPCTRL_SLPSTP) && p->sccumsta == SCCU_SCCUMSTA_UC_ON;
    p->end_frame = is_stopping ? sccu_get_finished_frames(p) + 1 : p->sleep_frames;
    timer_mod(p->sleep_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static uint32_t sccu_get_tdmout(IfxSccu *p) {
    return p->sleep_state == SLEEP_TIMER_RUNNING ? sccu_get_finished_frames(p) : p->tdmout;
}

static uint32_t sccu_get_prewakeup_frame(IfxSccu *p) {
    uint32_t prewakeup_frames = ((p->wait & SCCU_WAIT_PREWUP) >> SCCU_WAIT_PREWUP_SHIFT) + 1;
    uint32_t sleep_frames = p->tdmini + 1;
    return sleep_frames - MIN(sleep_frames, prewakeup_frames);
}

static uint32_t sccu_get_clock_status(IfxSccu *p) {
    uint32_t status = 0;
    if ((p->sccumsta & (SCCU_SCCUMSTA_UC_ON | SCCU_SCCUMSTA_UC_OFF)))
        status |= SCCU_SCCUCLKSTA_CPUCLK;
    if (p->sleep_state != SLEEP_TIMER_RUNNING)
        status |= SCCU_SCCUCLKSTA_GSMCLK;
    return status;
}

static void sccu_cal_timer_reset(void *opaque) {
    IfxSccu *p = opaque;
    uint64_t reference_clocks = muldiv64((uint64_t) p->nqtz * SCCU_CALIBRATION_FRAMES,
        sccu_get_calibration_hz(p), clock_get_hz(p->clock32));
    uint64_t refpos = DIV_ROUND_UP(reference_clocks, SCCU_CALIBRATION_INTERVAL_CLOCKS);
    uint64_t refout = refpos * SCCU_CALIBRATION_INTERVAL_CLOCKS - reference_clocks;

    p->ref = ((refout << SCCU_REF_REFOUT_SHIFT) & SCCU_REF_REFOUT) |
        ((refpos << SCCU_REF_REFPOS_SHIFT) & SCCU_REF_REFPOS);
    p->refin_written = false;
    p->slpctrl &= ~(SCCU_SLPCTRL_REFEN | SCCU_SLPCTRL_REFERR);
    if (refpos != SCCU_CALIBRATION_INTERVALS || refout <= SCCU_CALIBRATION_REFOUT_MIN)
        p->slpctrl |= SCCU_SLPCTRL_REFERR;
}

static void sccu_set_state(IfxSccu *p, uint32_t state) {
    bool cpu_clock_enabled = state == SCCU_SCCUMSTA_UC_ON || state == SCCU_SCCUMSTA_UC_OFF;

    timer_del(p->state_timer);
    p->sccumsta = state;
    sccu_update_sleep_end(p);
    qemu_set_irq(p->clk_cpu_en, cpu_clock_enabled);
    qemu_set_irq(p->vcxo_en, state != SCCU_SCCUMSTA_TCXO_OFF);
}

static void sccu_enter_standby_later(IfxSccu *p) {
    if (p->sccumsta == SCCU_SCCUMSTA_UC_OFF && p->sleep_state == SLEEP_TIMER_RUNNING)
        timer_mod(p->state_timer, sccu_get_standby_edge_ns(p, SCCU_SYNC_CLOCKS));
}

static void sccu_wakeup(IfxSccu *p) {
    if (p->sccumsta == SCCU_SCCUMSTA_UC_OFF) {
        sccu_set_state(p, SCCU_SCCUMSTA_UC_ON);
    } else if (p->sccumsta == SCCU_SCCUMSTA_TCXO_OFF) {
        uint32_t wait = (p->wait & SCCU_WAIT_WAIT) >> SCCU_WAIT_WAIT_SHIFT;

        p->sccumsta = SCCU_SCCUMSTA_TCXO_ON;
        qemu_irq_raise(p->vcxo_en);
        timer_mod(p->state_timer, sccu_get_standby_edge_ns(p, wait * SCCU_WAIT_CLOCKS + 1));
    }
}

static void sccu_command_timer_expired(void *opaque) {
    IfxSccu *p = opaque;
    uint32_t command = p->scctrl;

    p->scctrl = 0;
    if ((command & SCCU_SCCTRL_SSCRST)) {
        sccu_set_state(p, SCCU_SCCUMSTA_UC_ON);
    } else if ((command & SCCU_SCCTRL_UCWUP)) {
        sccu_wakeup(p);
    } else if (p->sccumsta == SCCU_SCCUMSTA_UC_ON && !p->prewakeup) {
        sccu_set_state(p, SCCU_SCCUMSTA_UC_OFF);
        sccu_enter_standby_later(p);
    }
}

static void sccu_finish_sleep(IfxSccu *p, uint32_t tdmout, int64_t resume_ns) {
    timer_del(p->sleep_timer);
    p->sleep_state = SLEEP_TIMER_IDLE;
    p->tdmout = tdmout;
    p->prewakeup = false;
    p->slpctrl &= ~(SCCU_SLPCTRL_SLPEN | SCCU_SLPCTRL_SLPSTP);
    ifx_tpu_resume_clock(p->tpu, resume_ns);
}

static void sccu_state_timer_expired(void *opaque) {
    IfxSccu *p = opaque;

    if (p->sccumsta == SCCU_SCCUMSTA_UC_OFF) {
        sccu_set_state(p, SCCU_SCCUMSTA_TCXO_OFF);
        return;
    }
    sccu_set_state(p, SCCU_SCCUMSTA_UC_ON);

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (p->sleep_state == SLEEP_TIMER_RUNNING && now >= sccu_get_frame_end_ns(p, p->end_frame))
        sccu_finish_sleep(p, p->end_frame - 1, now);
}

static void sccu_begin_sleep(IfxSccu *p) {
    if (p->refin_written)
        p->ref = (p->ref & ~SCCU_REF_REFOUT) | (p->refin << SCCU_REF_REFOUT_SHIFT);
    p->sleep_state = SLEEP_TIMER_RUNNING;
    p->sleep_start_ns = ifx_tpu_stop_clock(p->tpu);
    p->frame_ps = sccu_get_frame_ps(p);
    p->sleep_frames = p->tdmini + 1;
    sccu_update_sleep_end(p);
    sccu_enter_standby_later(p);
    DEBUG_LOG(&p->dbg, "sleep timer start, %u frames\n", p->sleep_frames);
}

static void sccu_sleep_timer_expired(void *opaque) {
    IfxSccu *p = opaque;

    if (p->sleep_state == SLEEP_TIMER_STARTING)
        sccu_begin_sleep(p);

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t prewakeup_ns = sccu_get_frame_end_ns(p, sccu_get_prewakeup_frame(p));
    if (now >= prewakeup_ns && !p->prewakeup) {
        p->prewakeup = true;
        ifx_src_update(&p->src[SCCU_IRQ_WAKE], 0, MOD_SRC_SETR);
        sccu_wakeup(p);
    }

    int64_t end_ns = sccu_get_frame_end_ns(p, p->end_frame);
    bool oscillator_is_stable = (sccu_get_clock_status(p) & SCCU_SCCUCLKSTA_CPUCLK) != 0;
    if (now < end_ns) {
        timer_mod(p->sleep_timer, p->prewakeup ? end_ns : MIN(prewakeup_ns, end_ns));
    } else if (oscillator_is_stable) {
        sccu_finish_sleep(p, p->end_frame - 1, end_ns);
    }
}

static void sccu_start_sleep(IfxSccu *p) {
    p->sleep_state = SLEEP_TIMER_STARTING;
    timer_mod(p->sleep_timer, sccu_get_standby_edge_ns(p, SCCU_SYNC_CLOCKS));
}

static void sccu_handle_slpstart(void *opaque, int _line, int level) {
    IfxSccu *p = opaque;

    if (level && p->sleep_state == SLEEP_TIMER_WAIT_FRAME)
        sccu_start_sleep(p);
}

static void sccu_handle_wakeup(IfxSccu *p, uint32_t source, int level) {
    bool is_rising = level && !(p->wakeup_levels & source);

    p->wakeup_levels = level ? (p->wakeup_levels | source) : (p->wakeup_levels & ~source);
    if (!is_rising || !(p->hwwakeup & source) || p->sccumsta == SCCU_SCCUMSTA_UC_ON)
        return;

    ifx_src_update(&p->src[SCCU_IRQ_HWWUP], 0, MOD_SRC_SETR);
    sccu_wakeup(p);
}

static void sccu_handle_rtc_wakeup(void *opaque, int _n, int level) {
    sccu_handle_wakeup(opaque, SCCU_HWWAKEUP_RTC_EN, level);
}

static void sccu_handle_kpd_wakeup(void *opaque, int _n, int level) {
    sccu_handle_wakeup(opaque, SCCU_HWWAKEUP_KPD_EN, level);
}

static void sccu_handle_ext_wakeup(void *opaque, int _n, int level) {
    sccu_handle_wakeup(opaque, SCCU_HWWAKEUP_EXT_EN, level);
}

static void sccu_handle_icu_wakeup(void *opaque, int _n, int level) {
    sccu_handle_wakeup(opaque, SCCU_HWWAKEUP_ICU_EN, level);
}

uint32_t ifx_sccu_clc_get(IfxSccu *p) {
    return ifx_clc_get(&p->clc);
}

void ifx_sccu_clc_guard_scu(IfxSccu *p, DebugChannel *dbg, MemoryRegion *scu_mmio, uint64_t clc_offset) {
    ifx_clc_guard_mmio(&p->clc, dbg, scu_mmio, clc_offset);
}

void ifx_sccu_clc_set(IfxSccu *p, uint32_t value) {
    ifx_clc_set(&p->clc, value);
}

static void sccu_sync_timer(QEMUTimer *timer, QEMUTimerCB *callback, IfxSccu *p) {
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): inline the pending and expiry
     * checks for these three nanosecond timers on every SCCU poll. */
    if (timer->expire_time < 0 ||
        timer->expire_time > qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL))
#else
    if (!timer_pending(timer) || !timer_expired(timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL)))
#endif
        return;

    timer_del(timer);
    callback(p);
}

static void sccu_sync(IfxSccu *p) {
    sccu_sync_timer(p->command_timer, sccu_command_timer_expired, p);
    sccu_sync_timer(p->sleep_timer, sccu_sleep_timer_expired, p);
    sccu_sync_timer(p->state_timer, sccu_state_timer_expired, p);
}

static int sccu_get_reg_index(hwaddr haddr) {
    switch (haddr) {
        case SCCU_WAKE_SRC:     return SCCU_IRQ_WAKE;
        case SCCU_HWWUP_SRC:    return SCCU_IRQ_HWWUP;
        default:            abort();
    }
}

static uint64_t sccu_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxSccu *p = opaque;
    sccu_sync(p);

    uint64_t value = 0;

    switch (haddr) {
        case SCCU_SPCR:
            value = p->spcr;
            break;

        case SCCU_TDMINI:
            value = p->tdmini;
            break;

        case SCCU_TDMOUT:
            value = sccu_get_tdmout(p);
            break;

        case SCCU_SLPCTRL:
            value = p->slpctrl;
            break;

        case SCCU_REFIN:
            value = p->refin;
            break;

        case SCCU_REF:
            value = p->ref;
            break;

        case SCCU_NQTZ:
            value = p->nqtz;
            break;

        case SCCU_SCCTRL:
            value = p->scctrl;
            break;

        case SCCU_WAIT:
            value = p->wait;
            break;

        case SCCU_HWWAKEUP:
            value = p->hwwakeup;
            break;

        case SCCU_SCCUCLKSTA:
            value = sccu_get_clock_status(p);
            break;

        case SCCU_SCCUMSTA:
            value = p->sccumsta;
            break;

        case SCCU_WAKE_SRC:
        case SCCU_HWWUP_SRC:
            value = ifx_src_get(&p->src[sccu_get_reg_index(haddr)]);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void sccu_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxSccu *p = opaque;
    sccu_sync(p);

    switch (haddr) {
        case SCCU_SPCR:
            p->spcr = value & (SCCU_SPCR_DPDN | SCCU_SPCR_APDN | SCCU_SPCR_DROFF | SCCU_SPCR_DREN);
            break;

        case SCCU_TDMINI:
            p->tdmini = value & SCCU_TDMINI_TDMAIN;
            break;

        case SCCU_SLPCTRL: {
            uint32_t status = p->slpctrl & (
                SCCU_SLPCTRL_REFEN | SCCU_SLPCTRL_SLPEN | SCCU_SLPCTRL_SLPSTP | SCCU_SLPCTRL_REFERR
            );
            p->slpctrl = status | (value & (SCCU_SLPCTRL_SLPRST | SCCU_SLPCTRL_HWACTDI));

            if ((value & SCCU_SLPCTRL_SLPRST)) {
                sccu_finish_sleep(p, 0, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
                p->ref = SCCU_REF_RESET;
                p->refin_written = false;
            }

            if ((value & SCCU_SLPCTRL_REFEN) && !(status & SCCU_SLPCTRL_REFEN)) {
                uint32_t window_clocks = p->nqtz * SCCU_CALIBRATION_FRAMES + SCCU_SYNC_CLOCKS;
                p->slpctrl = (p->slpctrl | SCCU_SLPCTRL_REFEN) & ~SCCU_SLPCTRL_REFERR;
                timer_mod(p->cal_timer, sccu_get_standby_edge_ns(p, window_clocks));
            }

            if ((value & SCCU_SLPCTRL_SLPSTP)) {
                p->slpctrl |= SCCU_SLPCTRL_SLPSTP;
                sccu_update_sleep_end(p);
            }

            if ((value & SCCU_SLPCTRL_SLPEN) && p->sleep_state == SLEEP_TIMER_IDLE) {
                p->slpctrl |= SCCU_SLPCTRL_SLPEN;
                if ((value & SCCU_SLPCTRL_HWACTDI)) {
                    sccu_start_sleep(p);
                } else {
                    p->sleep_state = SLEEP_TIMER_WAIT_FRAME;
                }
            }
            break;
        }

        case SCCU_REFIN:
            p->refin = value & SCCU_REFIN_REFIN;
            p->refin_written = true;
            break;

        case SCCU_NQTZ:
            p->nqtz = value & SCCU_NQTZ_NQTZ;
            break;

        case SCCU_SCCTRL:
            p->scctrl = value & (SCCU_SCCTRL_UCSLP | SCCU_SCCTRL_UCWUP | SCCU_SCCTRL_SSCRST);
            if (p->scctrl)
                timer_mod(p->command_timer, sccu_get_standby_edge_ns(p, SCCU_SYNC_CLOCKS));
            break;

        case SCCU_WAIT:
            p->wait = value & (SCCU_WAIT_PREWUP | SCCU_WAIT_WAIT);
            break;

        case SCCU_HWWAKEUP:
            p->hwwakeup = value & (SCCU_HWWAKEUP_RTC_EN | SCCU_HWWAKEUP_KPD_EN |
                SCCU_HWWAKEUP_SIM_EN | SCCU_HWWAKEUP_EXT_EN | SCCU_HWWAKEUP_ICU_EN);
            break;

        case SCCU_WAKE_SRC:
        case SCCU_HWWUP_SRC:
            ifx_src_set(&p->src[sccu_get_reg_index(haddr)], value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = sccu_io_read,
    .write          = sccu_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void sccu_init(Object *obj) {
    IfxSccu *p = IFX_SCCU(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_flags(&p->clc, IFX_CLC_IGNORE_DISR);
    p->clock32 = qdev_init_clock_in(DEVICE(obj), "clk32", NULL, NULL, 0);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-sccu", SCCU_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (int i = 0; i < ARRAY_SIZE(p->src); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    qdev_init_gpio_out_named(DEVICE(obj), &p->clk_cpu_en, "CLK_CPU_EN", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->vcxo_en, "VCXO_EN", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sccu_handle_slpstart, "SLPSTART", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sccu_handle_rtc_wakeup, "RTC_WAKEUP", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sccu_handle_kpd_wakeup, "KPD_WAKEUP", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sccu_handle_ext_wakeup, "EXT_WAKEUP", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sccu_handle_icu_wakeup, "ICU_WAKEUP", 1);
}

static void sccu_realize(DeviceState *dev, Error **errp) {
    IfxSccu *p = IFX_SCCU(dev);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_sccu_debug_regs);

    if (!clock_has_source(p->clock32)) {
        error_setg(errp, "ifx-sccu: clk32 input is not connected");
        return;
    }

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    if (!p->tpu) {
        error_setg(errp, "%s: tpu is not connected", object_get_typename(OBJECT(dev)));
        return;
    }
    if (!p->irq[SCCU_IRQ_WAKE]) {
        error_setg(errp, "%s: wakeup IRQ is not connected", object_get_typename(OBJECT(dev)));
        return;
    }
    ifx_src_init(&p->src[SCCU_IRQ_WAKE], p->irq[SCCU_IRQ_WAKE]);
    if (p->irq[SCCU_IRQ_HWWUP])
        ifx_src_init(&p->src[SCCU_IRQ_HWWUP], p->irq[SCCU_IRQ_HWWUP]);

    p->sleep_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sccu_sleep_timer_expired, p);
    p->cal_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sccu_cal_timer_reset, p);
    p->command_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sccu_command_timer_expired, p);
    p->state_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sccu_state_timer_expired, p);
}

static void sccu_reset(DeviceState *dev) {
    IfxSccu *p = IFX_SCCU(dev);

    timer_del(p->cal_timer);
    timer_del(p->command_timer);

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    for (size_t i = 0; i < ARRAY_SIZE(p->src); i++)
        ifx_src_reset(&p->src[i]);

    p->spcr = 0;
    p->slpctrl = 0;
    p->refin = 0;
    p->refin_written = false;
    p->ref = SCCU_REF_RESET;
    p->nqtz = SCCU_NQTZ_RESET;
    p->scctrl = 0;
    p->wait = SCCU_WAIT_RESET;
    p->hwwakeup = 0;
    p->tdmini = 0;

    sccu_finish_sleep(p, 0, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    sccu_set_state(p, SCCU_SCCUMSTA_UC_ON);
}

static const Property sccu_properties[] = {
    DEFINE_PROP_LINK("tpu", IfxSccu, tpu, TYPE_DEVICE, DeviceState *),
};

static void sccu_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, sccu_properties);
    device_class_set_legacy_reset(dc, sccu_reset);
    dc->realize = sccu_realize;
}

static const TypeInfo sccu_info = {
    .name           = TYPE_IFX_SCCU,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxSccu),
    .instance_init  = sccu_init,
    .class_init     = sccu_class_init,
};

static void sccu_register_types(void) {
    type_register_static(&sccu_info);
}
type_init(sccu_register_types)
