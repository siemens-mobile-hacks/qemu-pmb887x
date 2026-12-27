/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "system/runstate.h"

#include "regs.h"

#define TYPE_QCOM_SLEEP "qcom-sleep"
OBJECT_DECLARE_SIMPLE_TYPE(QcomSleep, QCOM_SLEEP)

/* 80-V5842-1, 4.6.5: the watchdog is a 14-bit counter. */
#define SLEEP_WDOG_CYCLES (1 << 14)
#define SLEEP_TIMER_WRAP_CYCLES (1 << 16)

enum SleepIrq {
    SLEEP_IRQ_TICK,
    SLEEP_IRQ_TIMER,
    SLEEP_IRQ_CLK_MEASURE,
    SLEEP_IRQ_SLEEP,
    SLEEP_IRQ_COUNT,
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

struct QcomSleep {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    Clock *sleep_xtal;
    bool stop_on_watchdog;

    SleepTimer tick;
    SleepTimer timer;
    qemu_irq clk_measure_irq;
    qemu_irq sleep_irq;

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
    qdev_init_gpio_in_named(DEVICE(obj), sleep_set_cpu_run, "CPU_RUN", 1);

    p->tick.sleep = p;
    p->tick.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_timer_handle_match, &p->tick);
    p->timer.sleep = p;
    p->timer.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_timer_handle_match, &p->timer);
    p->wdog_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sleep_handle_wdog_timer, p);
}

static void sleep_realize(DeviceState *dev, Error **_errp) {
    QcomSleep *p = QCOM_SLEEP(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_sleep_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

static void sleep_reset(DeviceState *dev) {
    QcomSleep *p = QCOM_SLEEP(dev);

    sleep_timer_stop(&p->tick);
    sleep_timer_stop(&p->timer);
    p->sleep_ctl = 0;
    p->reset_status = p->is_wdog_expired ? SLEEP_SYS_RESET_STATUS_WATCHDOG : 0;
    p->is_wdog_expired = false;
}

static const Property sleep_properties[] = {
    DEFINE_PROP_BOOL("stop-on-watchdog", QcomSleep, stop_on_watchdog, false),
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
        .class_init = sleep_class_init,
    },
};

DEFINE_TYPES(sleep_types)
