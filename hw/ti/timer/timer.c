/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/ptimer.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_TIMER "ti-timer"
OBJECT_DECLARE_SIMPLE_TYPE(TiTimer, TI_TIMER)

/*
 * SPRU682A section 1: the counter loads LOAD_TIM when it starts and when it passes through 0,
 * one tick per 2 << PTV clocks, so the interrupt period is (LOAD_TIM + 1) ticks.
 */
#define TIMER_PTIMER_POLICY (PTIMER_POLICY_WRAP_AFTER_ONE_PERIOD | PTIMER_POLICY_CONTINUOUS_TRIGGER | \
    PTIMER_POLICY_NO_IMMEDIATE_TRIGGER | PTIMER_POLICY_NO_COUNTER_ROUND_DOWN)

struct TiTimer {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq irq;
    ptimer_state *ptimer;

    uint32_t cntl;
    uint32_t load;
};

/* SPRU682A section 1.1: the timer counts only with CLOCK_ENABLE and ST set. */
static bool mpu_timer_is_running(TiTimer *p) {
    uint32_t enable = TIMER_CNTL_TIMER_CLOCK_ENABLE | TIMER_CNTL_TIMER_ST;
    return (p->cntl & enable) == enable && clock_get_hz(p->clk);
}

static void mpu_timer_update_period(TiTimer *p) {
    uint32_t ptv = (p->cntl & TIMER_CNTL_TIMER_PTV) >> TIMER_CNTL_TIMER_PTV_SHIFT;
    ptimer_set_period_from_clock(p->ptimer, p->clk, 2 << ptv);
}

/* The timer stops before its period follows a stopped clock: ptimer_stop() counts with the current period. */
static void mpu_timer_update_run_state(TiTimer *p) {
    if (!mpu_timer_is_running(p)) {
        ptimer_stop(p->ptimer);
        mpu_timer_update_period(p);
        return;
    }
    mpu_timer_update_period(p);
    ptimer_run(p->ptimer, !(p->cntl & TIMER_CNTL_TIMER_AR));
}

static void mpu_timer_write_cntl(TiTimer *p, uint32_t value) {
    bool is_starting = !(p->cntl & TIMER_CNTL_TIMER_ST) && (value & TIMER_CNTL_TIMER_ST);

    ptimer_transaction_begin(p->ptimer);
    p->cntl = value;
    if (is_starting)
        ptimer_set_limit(p->ptimer, p->load, 1);
    mpu_timer_update_run_state(p);
    ptimer_transaction_commit(p->ptimer);
}

static void mpu_timer_write_load(TiTimer *p, uint32_t value) {
    p->load = value;
    ptimer_transaction_begin(p->ptimer);
    ptimer_set_limit(p->ptimer, value, 0);
    ptimer_transaction_commit(p->ptimer);
}

static void mpu_timer_expire(void *opaque) {
    TiTimer *p = opaque;
    qemu_irq_pulse(p->irq);
}

static void mpu_timer_clock_update(void *opaque, ClockEvent _event) {
    TiTimer *p = opaque;

    ptimer_transaction_begin(p->ptimer);
    mpu_timer_update_run_state(p);
    ptimer_transaction_commit(p->ptimer);
}

static uint64_t mpu_timer_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiTimer *p = opaque;

    switch (addr) {
        case TIMER_CNTL_TIMER:
            return p->cntl;
        case TIMER_READ_TIM:
            return ptimer_get_count(p->ptimer);
        default:
            return 0;
    }
}

static void mpu_timer_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiTimer *p = opaque;

    switch (addr) {
        case TIMER_CNTL_TIMER:
            mpu_timer_write_cntl(p, value);
            break;
        case TIMER_LOAD_TIM:
            mpu_timer_write_load(p, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps mpu_timer_io_ops = {
    .read = mpu_timer_io_read,
    .write = mpu_timer_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void mpu_timer_init(Object *obj) {
    TiTimer *p = TI_TIMER(obj);

    memory_region_init_io(&p->mmio, obj, &mpu_timer_io_ops, p, TYPE_TI_TIMER, TIMER_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(DEVICE(obj), "clk", mpu_timer_clock_update, p, ClockUpdate);
    p->ptimer = ptimer_init(mpu_timer_expire, p, TIMER_PTIMER_POLICY);
}

static void mpu_timer_realize(DeviceState *dev, Error **_errp) {
    TiTimer *p = TI_TIMER(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_timer_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRU682A Table 4: CNTL_TIMER resets to 0; LOAD_TIM and READ_TIM are undefined. */
static void mpu_timer_reset_hold(Object *obj, ResetType _type) {
    TiTimer *p = TI_TIMER(obj);

    p->cntl = 0;
    p->load = 0;
    ptimer_transaction_begin(p->ptimer);
    ptimer_stop(p->ptimer);
    ptimer_set_limit(p->ptimer, 0, 1);
    ptimer_transaction_commit(p->ptimer);
}

static void mpu_timer_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = mpu_timer_realize;
    RESETTABLE_CLASS(klass)->phases.hold = mpu_timer_reset_hold;
}

static const TypeInfo mpu_timer_types[] = {
    {
        .name = TYPE_TI_TIMER,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiTimer),
        .instance_init = mpu_timer_init,
        .class_init = mpu_timer_class_init,
    },
};

DEFINE_TYPES(mpu_timer_types)
