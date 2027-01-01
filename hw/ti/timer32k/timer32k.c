/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/ptimer.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_TIMER32K "ti-timer32k"
OBJECT_DECLARE_SIMPLE_TYPE(TiTimer32k, TI_TIMER32K)

/* SPRU682A section 3.1.3: the interrupt period is (TVR + 1) 32-kHz periods. */
#define TIMER32K_PTIMER_POLICY (PTIMER_POLICY_WRAP_AFTER_ONE_PERIOD | PTIMER_POLICY_CONTINUOUS_TRIGGER | \
    PTIMER_POLICY_NO_IMMEDIATE_TRIGGER | PTIMER_POLICY_NO_COUNTER_ROUND_DOWN)

/* SPRS197D Table 3-35 */
#define TIMER32K_TVR_RESET 0x00FFFFFF
#define TIMER32K_CR_RESET TIMER32K_CR_ARL_AUTORELOAD

struct TiTimer32k {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    Clock *mpuxor_ck;
    qemu_irq irq;
    ptimer_state *ptimer;

    uint32_t tvr;
    uint32_t cr;
    /* SPRU682A Table 18: TCR reads follow the counter from one 32-kHz period after MPUXOR_CK starts. */
    bool is_tcr_frozen;
    int64_t tcr_sync_ns;
    uint32_t tcr_synced;
};

/* The timer stops before its period follows a stopped clock: ptimer_stop() counts with the current period. */
static void timer32k_update_run_state(TiTimer32k *p) {
    if (!(p->cr & TIMER32K_CR_TSS) || !clock_get_hz(p->clk)) {
        ptimer_stop(p->ptimer);
        ptimer_set_period_from_clock(p->ptimer, p->clk, 1);
        return;
    }
    ptimer_set_period_from_clock(p->ptimer, p->clk, 1);
    ptimer_run(p->ptimer, !(p->cr & TIMER32K_CR_ARL));
}

/* SPRU682A Table 19: in one-shot mode the timer stops and clears TSS at 0. */
static void timer32k_expire(void *opaque) {
    TiTimer32k *p = opaque;

    if (!(p->cr & TIMER32K_CR_ARL))
        p->cr &= ~TIMER32K_CR_TSS;
    if (p->cr & TIMER32K_CR_IT_ENA)
        qemu_irq_pulse(p->irq);
}

/*
 * SPRU682A sections 3.1.1 and 3.1.2: the counter loads TVR when the timer starts and on TRB, which reads 0 after
 * the reload; TSS = 0 freezes the counter.
 */
static void timer32k_write_cr(TiTimer32k *p, uint32_t value) {
    bool is_starting = !(p->cr & TIMER32K_CR_TSS) && (value & TIMER32K_CR_TSS);

    ptimer_transaction_begin(p->ptimer);
    p->cr = value & ~TIMER32K_CR_TRB;
    if (is_starting || (value & TIMER32K_CR_TRB))
        ptimer_set_limit(p->ptimer, p->tvr, 1);
    timer32k_update_run_state(p);
    ptimer_transaction_commit(p->ptimer);
}

static void timer32k_write_tvr(TiTimer32k *p, uint32_t value) {
    p->tvr = value & TIMER32K_TVR_TICK_VALUE_REG;
    ptimer_transaction_begin(p->ptimer);
    ptimer_set_limit(p->ptimer, p->tvr, 0);
    ptimer_transaction_commit(p->ptimer);
}

static void timer32k_clock_update(void *opaque, ClockEvent _event) {
    TiTimer32k *p = opaque;

    ptimer_transaction_begin(p->ptimer);
    timer32k_update_run_state(p);
    ptimer_transaction_commit(p->ptimer);
}

/* A TCR read without a running MPUXOR_CK is not guaranteed; the model returns the last synchronized value. */
static uint32_t timer32k_read_tcr(TiTimer32k *p) {
    if (!p->is_tcr_frozen && qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= p->tcr_sync_ns)
        p->tcr_synced = ptimer_get_count(p->ptimer);
    return p->tcr_synced;
}

static void timer32k_mpuxor_update(void *opaque, ClockEvent _event) {
    TiTimer32k *p = opaque;

    if (!clock_get_hz(p->mpuxor_ck)) {
        timer32k_read_tcr(p);
        p->is_tcr_frozen = true;
    } else if (p->is_tcr_frozen) {
        p->is_tcr_frozen = false;
        p->tcr_sync_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + clock_ticks_to_ns(p->clk, 1);
    }
}

static uint64_t timer32k_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiTimer32k *p = opaque;

    switch (addr) {
        case TIMER32K_TVR:
            return p->tvr;
        case TIMER32K_TCR:
            return timer32k_read_tcr(p);
        case TIMER32K_CR:
            return p->cr;
        default:
            return 0;
    }
}

static void timer32k_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiTimer32k *p = opaque;

    switch (addr) {
        case TIMER32K_TVR:
            timer32k_write_tvr(p, value);
            break;
        case TIMER32K_CR:
            timer32k_write_cr(p, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps timer32k_io_ops = {
    .read = timer32k_io_read,
    .write = timer32k_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void timer32k_init(Object *obj) {
    TiTimer32k *p = TI_TIMER32K(obj);

    memory_region_init_io(&p->mmio, obj, &timer32k_io_ops, p, TYPE_TI_TIMER32K, TIMER32K_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(DEVICE(obj), "clk", timer32k_clock_update, p, ClockUpdate);
    p->mpuxor_ck = qdev_init_clock_in(DEVICE(obj), "MPUXOR_CK", timer32k_mpuxor_update, p, ClockUpdate);
    p->is_tcr_frozen = true;
    p->ptimer = ptimer_init(timer32k_expire, p, TIMER32K_PTIMER_POLICY);
}

static void timer32k_realize(DeviceState *dev, Error **_errp) {
    TiTimer32k *p = TI_TIMER32K(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_timer32k_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static void timer32k_reset_hold(Object *obj, ResetType _type) {
    TiTimer32k *p = TI_TIMER32K(obj);

    p->tvr = TIMER32K_TVR_RESET;
    p->cr = TIMER32K_CR_RESET;
    p->tcr_synced = TIMER32K_TVR_RESET;
    ptimer_transaction_begin(p->ptimer);
    ptimer_stop(p->ptimer);
    ptimer_set_limit(p->ptimer, p->tvr, 1);
    ptimer_transaction_commit(p->ptimer);
}

static void timer32k_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = timer32k_realize;
    RESETTABLE_CLASS(klass)->phases.hold = timer32k_reset_hold;
}

static const TypeInfo timer32k_types[] = {
    {
        .name = TYPE_TI_TIMER32K,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiTimer32k),
        .instance_init = timer32k_init,
        .class_init = timer32k_class_init,
    },
};

DEFINE_TYPES(timer32k_types)
