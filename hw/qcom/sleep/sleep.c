/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/gsm-core.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "system/runstate.h"

#include "regs.h"

#define TYPE_QCOM_SLEEP "qcom-sleep"
OBJECT_DECLARE_SIMPLE_TYPE(QcomSleep, QCOM_SLEEP)

/* 80-V5842-1, 4.6.5: the watchdog is a 14-bit counter. */
#define SLEEP_WDOG_CYCLES (1 << 14)
#define SLEEP_TIMER_WRAP_CYCLES (1 << 16)
/* The firmware always takes this time off the length of the sleep. */
#define SLEEP_WAKEUP_DELAY_FAST_CYCLES 0x80

enum SleepIrq {
    SLEEP_IRQ_TICK,
    SLEEP_IRQ_TIMER,
    SLEEP_IRQ_CLK_MEASURE,
    SLEEP_IRQ_SLEEP,
    SLEEP_IRQ_COUNT,
};

enum SleepState {
    SLEEP_STATE_AWAKE,
    SLEEP_STATE_FALLING_ASLEEP,
    SLEEP_STATE_ASLEEP,
    SLEEP_STATE_WARMUP,
    SLEEP_STATE_WAKING_UP,
};

typedef struct SleepTimer SleepTimer;

struct SleepTimer {
    QcomSleep *sleep;
    QEMUTimer *timer;
    qemu_irq irq;
    uint32_t period;
    uint64_t start_cycle;
    uint64_t match_cycle;
};

typedef struct SleepSequence SleepSequence;

/* One sleep. Its count starts from 0 at the first edge of the sleep clock after the stop of the GSM time. */
struct SleepSequence {
    QEMUTimer *timer;
    enum SleepState state;
    int64_t start_ns;
    uint64_t first_cycle;
    uint64_t next_state_cycle;
    uint32_t sleep_time;
    uint32_t warmup_time;
    uint32_t fast_cycles;
    int64_t end_ns;
};

typedef struct SleepClkMeasure SleepClkMeasure;

struct SleepClkMeasure {
    QEMUTimer *timer;
    uint32_t period;
    uint64_t start_cycle;
    uint32_t result;
};

struct QcomSleep {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    Clock *sleep_xtal;
    Clock *gsm_clk;
    DeviceState *gsm_core;
    bool stop_on_watchdog;

    SleepTimer tick;
    SleepTimer timer;
    qemu_irq clk_measure_irq;
    qemu_irq sleep_irq;
    SleepSequence sequence;
    SleepClkMeasure clk_measure;
    uint32_t int_status;
    uint32_t int_en;

    QEMUTimer *wdog_timer;
    uint64_t wdog_expiry_cycle;
    bool is_wdog_expired;
    uint32_t sleep_ctl;
    uint32_t reset_status;
};

static uint64_t sleep_get_cycle(QcomSleep *p) {
    return clock_ns_to_ticks(p->sleep_xtal, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void sleep_schedule(QcomSleep *p, QEMUTimer *timer, uint64_t cycle) {
    /* clock_ticks_to_ns() rounds down, to a moment before the edge. */
    timer_mod(timer, clock_ticks_to_ns(p->sleep_xtal, cycle) + 1);
}

static void sleep_timer_update(SleepTimer *t, uint64_t now) {
    if (!t->period || now < t->match_cycle)
        return;
    t->start_cycle = now - (now - t->match_cycle) % t->period;
    t->match_cycle = t->start_cycle + t->period;
    qemu_irq_pulse(t->irq);
}

static uint32_t sleep_timer_get_count(SleepTimer *t) {
    uint64_t now = sleep_get_cycle(t->sleep);

    sleep_timer_update(t, now);
    if (!t->period)
        return 0;
    return (now - t->start_cycle) % SLEEP_TIMER_WRAP_CYCLES;
}

static void sleep_timer_stop(SleepTimer *t) {
    t->period = 0;
    timer_del(t->timer);
}

static void sleep_timer_set_period(SleepTimer *t, uint32_t period) {
    uint64_t now = sleep_get_cycle(t->sleep);

    sleep_timer_update(t, now);
    if (!period) {
        sleep_timer_stop(t);
        return;
    }
    if (!t->period)
        t->start_cycle = now;

    uint32_t count = (now - t->start_cycle) % SLEEP_TIMER_WRAP_CYCLES;
    t->period = period;
    t->match_cycle = now - count + period;
    if (count >= period)
        t->match_cycle += SLEEP_TIMER_WRAP_CYCLES;
    sleep_schedule(t->sleep, t->timer, t->match_cycle);
}

static void sleep_timer_handle_match(void *opaque) {
    SleepTimer *t = opaque;

    sleep_timer_update(t, sleep_get_cycle(t->sleep));
    sleep_schedule(t->sleep, t->timer, t->match_cycle);
}

static void sleep_update_irq(QcomSleep *p) {
    qemu_set_irq(p->sleep_irq, (p->int_status & p->int_en) != 0);
}

static void sleep_raise_interrupt(QcomSleep *p, uint32_t mask) {
    p->int_status |= mask;
    sleep_update_irq(p);
}

static uint32_t sleep_sequence_get_count(QcomSleep *p) {
    uint64_t now = sleep_get_cycle(p);

    if (p->sequence.state == SLEEP_STATE_AWAKE || now < p->sequence.first_cycle)
        return 0;
    return (now - p->sequence.first_cycle) & SLEEP_SLEEP_TIME_CYCLES;
}

/*
 * The time from the stop of the GSM time to the last edge of the sleep clock. The clock in which the time stops counts
 * too: the firmware takes a remainder of 0 for a whole turn of the counter.
 */
static uint32_t sleep_sequence_get_fast_cycles(QcomSleep *p) {
    if (p->sequence.state == SLEEP_STATE_AWAKE)
        return 0;

    int64_t edge_ns = clock_ticks_to_ns(p->sleep_xtal, p->sequence.first_cycle + sleep_sequence_get_count(p));
    return (clock_ns_to_ticks(p->gsm_clk, edge_ns - p->sequence.start_ns) + 1) & SLEEP_FAST_CYCLES_CYCLES;
}

/* The warm-up starts with edge SLEEP_TIME, where the edge that starts the count is number 1. */
static void sleep_sequence_schedule_warmup(QcomSleep *p) {
    uint32_t count = sleep_sequence_get_count(p);
    uint32_t remaining = (p->sequence.sleep_time - 1 - count) & SLEEP_SLEEP_TIME_CYCLES;

    p->sequence.next_state_cycle = p->sequence.first_cycle + count + remaining;
    sleep_schedule(p, p->sequence.timer, p->sequence.next_state_cycle);
}

static void sleep_set_sleep_time(QcomSleep *p, uint32_t value) {
    p->sequence.sleep_time = value & SLEEP_SLEEP_TIME_CYCLES;
    if (p->sequence.state == SLEEP_STATE_ASLEEP)
        sleep_sequence_schedule_warmup(p);
}

static void sleep_sequence_start(void *opaque, int _n, int level) {
    QcomSleep *p = opaque;
    SleepSequence *sequence = &p->sequence;

    if (!level)
        return;
    sequence->start_ns = qcom_gsm_core_get_sleep_start_ns(p->gsm_core);
    sequence->first_cycle = clock_ns_to_ticks(p->sleep_xtal, sequence->start_ns) + 1;
    sequence->state = SLEEP_STATE_FALLING_ASLEEP;
    sleep_schedule(p, sequence->timer, sequence->first_cycle);
}

static void sleep_sequence_handle_timer(void *opaque) {
    QcomSleep *p = opaque;
    SleepSequence *sequence = &p->sequence;

    switch (sequence->state) {
        case SLEEP_STATE_AWAKE:
            break;
        case SLEEP_STATE_FALLING_ASLEEP:
            sequence->state = SLEEP_STATE_ASLEEP;
            sleep_sequence_schedule_warmup(p);
            sleep_raise_interrupt(p, SLEEP_INT_STATUS_ASLEEP);
            break;
        case SLEEP_STATE_ASLEEP:
            sequence->state = SLEEP_STATE_WARMUP;
            sequence->next_state_cycle += sequence->warmup_time;
            sleep_schedule(p, sequence->timer, sequence->next_state_cycle);
            sleep_raise_interrupt(p, SLEEP_INT_STATUS_WARMUP);
            break;
        case SLEEP_STATE_WARMUP:
            sequence->state = SLEEP_STATE_WAKING_UP;
            sequence->end_ns = clock_ticks_to_ns(p->sleep_xtal, sequence->next_state_cycle) +
                clock_ticks_to_ns(p->gsm_clk, sequence->fast_cycles + SLEEP_WAKEUP_DELAY_FAST_CYCLES);
            timer_mod_ns(sequence->timer, sequence->end_ns);
            sleep_raise_interrupt(p, SLEEP_INT_STATUS_WAKEUP);
            break;
        case SLEEP_STATE_WAKING_UP:
            sequence->state = SLEEP_STATE_AWAKE;
            qcom_gsm_core_wake_up(p->gsm_core, sequence->end_ns);
            break;
    }
}

static void sleep_clk_measure_start(QcomSleep *p, uint32_t period) {
    SleepClkMeasure *measure = &p->clk_measure;

    measure->period = period;
    if (!period) {
        timer_del(measure->timer);
        return;
    }
    measure->start_cycle = sleep_get_cycle(p) + 1;
    sleep_schedule(p, measure->timer, measure->start_cycle + period);
}

static void sleep_clk_measure_handle_timer(void *opaque) {
    QcomSleep *p = opaque;
    SleepClkMeasure *measure = &p->clk_measure;
    uint64_t end_cycle = measure->start_cycle + measure->period;
    uint64_t start = clock_ns_to_ticks(p->gsm_clk, clock_ticks_to_ns(p->sleep_xtal, measure->start_cycle));
    uint64_t end = clock_ns_to_ticks(p->gsm_clk, clock_ticks_to_ns(p->sleep_xtal, end_cycle));

    measure->result = (end - start) & SLEEP_CLK_MEASURE_RESULT_CYCLES;
    measure->start_cycle = end_cycle;
    sleep_schedule(p, measure->timer, end_cycle + measure->period);
    qemu_irq_pulse(p->clk_measure_irq);
}

static void sleep_restart_wdog(QcomSleep *p) {
    uint64_t now = sleep_get_cycle(p);

    if (now < p->wdog_expiry_cycle)
        p->wdog_expiry_cycle = now + SLEEP_WDOG_CYCLES;
}

static void sleep_handle_wdog_timer(void *opaque) {
    QcomSleep *p = opaque;

    if (sleep_get_cycle(p) < p->wdog_expiry_cycle) {
        sleep_schedule(p, p->wdog_timer, p->wdog_expiry_cycle);
        return;
    }

    DEBUG_LOG(&p->dbg, "watchdog reset\n");
    if (p->stop_on_watchdog) {
        qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
        return;
    }
    p->is_wdog_expired = true;
    qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
}

static void sleep_set_cpu_run(void *opaque, int _n, int level) {
    QcomSleep *p = opaque;

    if (!level) {
        timer_del(p->wdog_timer);
        return;
    }
    p->wdog_expiry_cycle = sleep_get_cycle(p) + SLEEP_WDOG_CYCLES;
    sleep_schedule(p, p->wdog_timer, p->wdog_expiry_cycle);
}

static uint64_t sleep_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomSleep *p = opaque;

    switch (addr) {
        case SLEEP_SYS_RESET_STATUS:
            return p->reset_status;
        case SLEEP_SLEEP_CTL:
            return p->sleep_ctl;
        case SLEEP_INT_STATUS:
            return p->int_status;
        case SLEEP_INT_EN:
            return p->int_en;
        case SLEEP_FAST_CYCLES:
            return sleep_sequence_get_fast_cycles(p);
        case SLEEP_SLEEP_TIME:
            return sleep_sequence_get_count(p);
        case SLEEP_WARMUP_TIME:
            return p->sequence.warmup_time;
        case SLEEP_CLK_MEASURE:
            return p->clk_measure.period;
        case SLEEP_CLK_MEASURE_RESULT:
            return p->clk_measure.result;
        case SLEEP_TICK:
            return sleep_timer_get_count(&p->tick);
        case SLEEP_TIMER:
            return sleep_timer_get_count(&p->timer);
        default:
            return 0;
    }
}

static void sleep_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomSleep *p = opaque;

    switch (addr) {
        case SLEEP_SLEEP_CTL:
            if ((value & ~p->sleep_ctl) & SLEEP_SLEEP_CTL_WDOG_RESET)
                sleep_restart_wdog(p);
            p->sleep_ctl = value;
            break;
        case SLEEP_INT_CLEAR:
            p->int_status &= ~value;
            sleep_update_irq(p);
            break;
        case SLEEP_INT_EN:
            p->int_en = value;
            sleep_update_irq(p);
            break;
        case SLEEP_FAST_CYCLES:
            p->sequence.fast_cycles = value & SLEEP_FAST_CYCLES_CYCLES;
            break;
        case SLEEP_SLEEP_TIME:
            sleep_set_sleep_time(p, value);
            break;
        case SLEEP_WARMUP_TIME:
            p->sequence.warmup_time = value;
            break;
        case SLEEP_CLK_MEASURE:
            sleep_clk_measure_start(p, value & SLEEP_CLK_MEASURE_CYCLES);
            break;
        case SLEEP_TICK:
            sleep_timer_set_period(&p->tick, value & SLEEP_TICK_CYCLES);
            break;
        case SLEEP_TIMER:
            sleep_timer_set_period(&p->timer, value & SLEEP_TIMER_CYCLES);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps sleep_io_ops = {
    .read = sleep_io_read,
    .write = sleep_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void sleep_init(Object *obj) {
    QcomSleep *p = QCOM_SLEEP(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);
    qemu_irq *irqs[SLEEP_IRQ_COUNT] = {
        [SLEEP_IRQ_TICK] = &p->tick.irq,
        [SLEEP_IRQ_TIMER] = &p->timer.irq,
        [SLEEP_IRQ_CLK_MEASURE] = &p->clk_measure_irq,
        [SLEEP_IRQ_SLEEP] = &p->sleep_irq,
    };

    memory_region_init_io(&p->mmio, obj, &sleep_io_ops, p, TYPE_QCOM_SLEEP, SLEEP_IO_SIZE);
    sysbus_init_mmio(sbd, &p->mmio);
    for (size_t i = 0; i < ARRAY_SIZE(irqs); i++)
        sysbus_init_irq(sbd, irqs[i]);
    p->sleep_xtal = qdev_init_clock_in(DEVICE(obj), "SLEEP_XTAL", NULL, NULL, 0);
    p->gsm_clk = qdev_init_clock_in(DEVICE(obj), "GSM_CLK", NULL, NULL, 0);
    qdev_init_gpio_in_named(DEVICE(obj), sleep_sequence_start, "GSM_ASLEEP", 1);
    qdev_init_gpio_in_named(DEVICE(obj), sleep_set_cpu_run, "CPU_RUN", 1);

    p->tick.sleep = p;
    p->tick.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_timer_handle_match, &p->tick);
    p->timer.sleep = p;
    p->timer.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_timer_handle_match, &p->timer);
    p->sequence.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_sequence_handle_timer, p);
    p->clk_measure.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_clk_measure_handle_timer, p);
    p->wdog_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_handle_wdog_timer, p);
}

static void sleep_realize(DeviceState *dev, Error **errp) {
    QcomSleep *p = QCOM_SLEEP(dev);

    if (!p->gsm_core) {
        error_setg(errp, "link property 'gsm-core' is not set");
        return;
    }

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_sleep_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void sleep_finalize(Object *obj) {
    QcomSleep *p = QCOM_SLEEP(obj);

    timer_free(p->tick.timer);
    timer_free(p->timer.timer);
    timer_free(p->sequence.timer);
    timer_free(p->clk_measure.timer);
    timer_free(p->wdog_timer);
}

static void sleep_reset(DeviceState *dev) {
    QcomSleep *p = QCOM_SLEEP(dev);

    sleep_timer_stop(&p->tick);
    sleep_timer_stop(&p->timer);
    sleep_clk_measure_start(p, 0);
    p->clk_measure.result = 0;
    timer_del(p->sequence.timer);
    p->sequence.state = SLEEP_STATE_AWAKE;
    p->sequence.sleep_time = 0;
    p->sequence.warmup_time = 0;
    p->sequence.fast_cycles = 0;
    p->int_status = 0;
    p->int_en = 0;
    sleep_update_irq(p);
    p->sleep_ctl = 0;
    p->reset_status = p->is_wdog_expired ? SLEEP_SYS_RESET_STATUS_WATCHDOG : 0;
    p->is_wdog_expired = false;
}

static const Property sleep_properties[] = {
    DEFINE_PROP_BOOL("stop-on-watchdog", QcomSleep, stop_on_watchdog, false),
    DEFINE_PROP_LINK("gsm-core", QcomSleep, gsm_core, TYPE_QCOM_GSM_CORE, DeviceState *),
};

static void sleep_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, sleep_properties);
    dc->realize = sleep_realize;
    device_class_set_legacy_reset(dc, sleep_reset);
}

static const TypeInfo sleep_types[] = {
    {
        .name = TYPE_QCOM_SLEEP,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomSleep),
        .instance_init = sleep_init,
        .instance_finalize = sleep_finalize,
        .class_init = sleep_class_init,
    },
};

DEFINE_TYPES(sleep_types)
