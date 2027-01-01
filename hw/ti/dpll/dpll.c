/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "qemu/timer.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_DPLL "ti-dpll"
OBJECT_DECLARE_SIMPLE_TYPE(TiDpll, TI_DPLL)

/* SPRS197D Table 3-48 */
#define DPLL_CTL_REG_RESET 0x2002
/* SPRU678A section 4.1 gives no lock time; the value is an assumption. */
#define DPLL_LOCK_CLKREF_CYCLES 1000

struct TiDpll {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clkref;
    Clock *clkout;
    QEMUTimer *lock_timer;
    bool is_idle;
    uint16_t ctl;
};

/* SPRU678A Figure 5, Table 24: lock mode gives CLKREF * PLL_MULT / (PLL_DIV + 1), bypass CLKREF / BYPASS_DIV. */
static uint64_t dpll_get_output_hz(TiDpll *p) {
    uint64_t clkref_hz = clock_get_hz(p->clkref);

    if (p->is_idle)
        return 0;
    if (p->ctl & DPLL_CTL_REG_LOCK) {
        uint32_t mult = (p->ctl & DPLL_CTL_REG_PLL_MULT) >> DPLL_CTL_REG_PLL_MULT_SHIFT;
        uint32_t div = ((p->ctl & DPLL_CTL_REG_PLL_DIV) >> DPLL_CTL_REG_PLL_DIV_SHIFT) + 1;
        return clkref_hz * MAX(mult, 1) / div;
    }
    return clkref_hz >> ((p->ctl & DPLL_CTL_REG_BYPASS_DIV) >> DPLL_CTL_REG_BYPASS_DIV_SHIFT);
}

static void dpll_update(TiDpll *p) {
    uint64_t hz = dpll_get_output_hz(p);

    if (clock_get_hz(p->clkout) == hz)
        return;
    DEBUG_LOG(&p->dbg, "CLKOUT %"PRIu64" Hz [%s]\n", hz, (p->ctl & DPLL_CTL_REG_LOCK) ? "lock" : "bypass");
    clock_update_hz(p->clkout, hz);
}

/* SPRU678A section 4.1.1: the DPLL leaves lock mode and, with PLL_ENABLE, starts a new lock sequence. */
static void dpll_start_lock(TiDpll *p) {
    uint64_t clkref_hz = clock_get_hz(p->clkref);

    p->ctl &= ~DPLL_CTL_REG_LOCK;
    timer_del(p->lock_timer);
    if (!p->is_idle && clkref_hz && (p->ctl & DPLL_CTL_REG_PLL_ENABLE)) {
        int64_t lock_ns = muldiv64(DPLL_LOCK_CLKREF_CYCLES, NANOSECONDS_PER_SECOND, clkref_hz);
        timer_mod_ns(p->lock_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + lock_ns);
    }
    dpll_update(p);
}

static void dpll_handle_lock(void *opaque) {
    TiDpll *p = opaque;

    p->ctl |= DPLL_CTL_REG_LOCK;
    dpll_update(p);
}

static void dpll_write_ctl(TiDpll *p, uint16_t value) {
    uint16_t status = DPLL_CTL_REG_BREAKLN | DPLL_CTL_REG_LOCK;

    p->ctl = (value & ~status) | DPLL_CTL_REG_BREAKLN;
    dpll_start_lock(p);
}

static uint64_t dpll_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiDpll *p = opaque;

    switch (addr) {
        case DPLL_CTL_REG:
            return p->ctl;
        default:
            return 0;
    }
}

static void dpll_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiDpll *p = opaque;

    switch (addr) {
        case DPLL_CTL_REG:
            dpll_write_ctl(p, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps dpll_io_ops = {
    .read = dpll_io_read,
    .write = dpll_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* A reference clock that stops or changes breaks the lock. */
static void dpll_clkref_update(void *opaque, ClockEvent _event) {
    dpll_start_lock(opaque);
}

/* SPRU678A section 3.2.2: the idle DPLL stops its output and locks again when it leaves the idle mode. */
static void dpll_handle_idle(void *opaque, int _n, int level) {
    TiDpll *p = opaque;

    if (p->is_idle == level)
        return;
    p->is_idle = level;
    DEBUG_LOG(&p->dbg, "%s idle mode\n", level ? "enter" : "leave");
    dpll_start_lock(p);
}

static void dpll_init(Object *obj) {
    TiDpll *p = TI_DPLL(obj);

    memory_region_init_io(&p->mmio, obj, &dpll_io_ops, p, TYPE_TI_DPLL, DPLL_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->clkref = qdev_init_clock_in(DEVICE(obj), "CLKREF", dpll_clkref_update, p, ClockUpdate);
    p->clkout = qdev_init_clock_out(DEVICE(obj), "CLKOUT");
    qdev_init_gpio_in_named(DEVICE(obj), dpll_handle_idle, "IDLE", 1);
    p->lock_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dpll_handle_lock, p);
}

static void dpll_realize(DeviceState *dev, Error **_errp) {
    TiDpll *p = TI_DPLL(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_dpll_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static void dpll_reset_hold(Object *obj, ResetType _type) {
    TiDpll *p = TI_DPLL(obj);

    timer_del(p->lock_timer);
    p->is_idle = false;
    p->ctl = DPLL_CTL_REG_RESET;
    dpll_update(p);
}

static void dpll_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dpll_realize;
    RESETTABLE_CLASS(klass)->phases.hold = dpll_reset_hold;
}

static const TypeInfo dpll_types[] = {
    {
        .name = TYPE_TI_DPLL,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiDpll),
        .instance_init = dpll_init,
        .class_init = dpll_class_init,
    },
};

DEFINE_TYPES(dpll_types)
