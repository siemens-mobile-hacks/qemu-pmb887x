/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/ptimer.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_WDT "ti-wdt"
OBJECT_DECLARE_SIMPLE_TYPE(TiWdt, TI_WDT)

/* SPRS197D Table 3-17 */
#define WDT_CNTL_TIMER_RESET    0x0002
#define WDT_LOAD_TIM_RESET      0xFFFF

/* SPRU682A section 2.2 */
#define WDT_WATCHDOG_PTV        7
#define WDT_DISABLE_FIRST       0xF5
#define WDT_DISABLE_SECOND      0xA0

#define WDT_PTIMER_POLICY (PTIMER_POLICY_WRAP_AFTER_ONE_PERIOD | PTIMER_POLICY_CONTINUOUS_TRIGGER | \
    PTIMER_POLICY_NO_IMMEDIATE_TRIGGER | PTIMER_POLICY_NO_COUNTER_ROUND_DOWN)

struct TiWdt {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq irq;
    qemu_irq reset;
    qemu_irq watchdog_line;
    ptimer_state *ptimer;

    uint16_t cntl;
    uint16_t load;
    bool is_watchdog;
    bool is_disable_armed;
};

static void wdt_update_timer(TiWdt *p) {
    uint32_t ptv = p->is_watchdog ? WDT_WATCHDOG_PTV : (p->cntl & WDT_CNTL_TIMER_PTV) >> WDT_CNTL_TIMER_PTV_SHIFT;
    bool is_running = (p->is_watchdog || (p->cntl & WDT_CNTL_TIMER_ST)) && clock_get_hz(p->clk);

    /* The timer stops before its period follows a stopped clock: ptimer_stop() counts with the current period. */
    if (!is_running) {
        ptimer_stop(p->ptimer);
        ptimer_set_period_from_clock(p->ptimer, p->clk, 2 << ptv);
        return;
    }
    ptimer_set_period_from_clock(p->ptimer, p->clk, 2 << ptv);
    ptimer_run(p->ptimer, !p->is_watchdog && !(p->cntl & WDT_CNTL_TIMER_AR));
}

static void wdt_enter_watchdog(TiWdt *p) {
    p->is_watchdog = true;
    p->is_disable_armed = false;
    p->load = WDT_LOAD_TIM_RESET;
    ptimer_set_limit(p->ptimer, p->load, 1);
    wdt_update_timer(p);
}

static void wdt_request_reset(TiWdt *p) {
    DEBUG_LOG(&p->dbg, "watchdog reset\n");
    qemu_irq_pulse(p->reset);
}

static void wdt_write_cntl(TiWdt *p, uint16_t value) {
    bool is_starting = !(p->cntl & WDT_CNTL_TIMER_ST) && (value & WDT_CNTL_TIMER_ST);

    p->cntl = value;
    if (p->is_watchdog)
        return;
    if (is_starting)
        ptimer_set_limit(p->ptimer, p->load, 1);
    wdt_update_timer(p);
}

/* SPRU682A section 2.2: in watchdog mode only a value different from the previous one reloads the counter. */
static void wdt_write_load(TiWdt *p, uint16_t value) {
    bool is_kick = p->is_watchdog && value != p->load;

    p->load = value;
    ptimer_set_limit(p->ptimer, value, is_kick);
}

static void wdt_write_mode(TiWdt *p, uint16_t value) {
    uint8_t sequence = value & WDT_TIMER_MODE_WATCHDOG_DIS;

    if (value & WDT_TIMER_MODE_WATCHDOG) {
        wdt_enter_watchdog(p);
        return;
    }
    if (!p->is_watchdog)
        return;
    if (!p->is_disable_armed) {
        p->is_disable_armed = sequence == WDT_DISABLE_FIRST;
        return;
    }
    if (sequence != WDT_DISABLE_SECOND) {
        wdt_request_reset(p);
        return;
    }
    DEBUG_LOG(&p->dbg, "watchdog disabled\n");
    p->is_watchdog = false;
    p->is_disable_armed = false;
    wdt_update_timer(p);
}

static void wdt_expire(void *opaque) {
    TiWdt *p = opaque;

    if (p->is_watchdog) {
        wdt_request_reset(p);
    } else {
        qemu_irq_pulse(p->irq);
    }
}

static void wdt_clock_update(void *opaque, ClockEvent _event) {
    TiWdt *p = opaque;

    ptimer_transaction_begin(p->ptimer);
    wdt_update_timer(p);
    ptimer_transaction_commit(p->ptimer);
}

static uint64_t wdt_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiWdt *p = opaque;

    switch (addr) {
        case WDT_CNTL_TIMER:
            return p->cntl;
        case WDT_READ_TIM:
            return ptimer_get_count(p->ptimer);
        case WDT_TIMER_MODE:
            return p->is_watchdog ? WDT_TIMER_MODE_WATCHDOG : 0;
        default:
            return 0;
    }
}

static void wdt_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiWdt *p = opaque;

    ptimer_transaction_begin(p->ptimer);
    switch (addr) {
        case WDT_CNTL_TIMER:
            wdt_write_cntl(p, value);
            break;
        case WDT_LOAD_TIM:
            wdt_write_load(p, value);
            break;
        case WDT_TIMER_MODE:
            wdt_write_mode(p, value);
            break;
        default:
            break;
    }
    ptimer_transaction_commit(p->ptimer);
    /* After the commit: the watchdog mode changes MPUWD_CK, which calls back wdt_clock_update. */
    qemu_set_irq(p->watchdog_line, p->is_watchdog);
}

static const MemoryRegionOps wdt_io_ops = {
    .read = wdt_io_read,
    .write = wdt_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void wdt_init(Object *obj) {
    TiWdt *p = TI_WDT(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &wdt_io_ops, p, TYPE_TI_WDT, WDT_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    qdev_init_gpio_out_named(dev, &p->reset, "RESET", 1);
    qdev_init_gpio_out_named(dev, &p->watchdog_line, "WATCHDOG", 1);
    p->clk = qdev_init_clock_in(dev, "clk", wdt_clock_update, p, ClockUpdate);
    p->ptimer = ptimer_init(wdt_expire, p, WDT_PTIMER_POLICY);
}

static void wdt_realize(DeviceState *dev, Error **_errp) {
    TiWdt *p = TI_WDT(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_wdt_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

static void wdt_reset_hold(Object *obj, ResetType _type) {
    TiWdt *p = TI_WDT(obj);

    p->cntl = WDT_CNTL_TIMER_RESET;
    ptimer_transaction_begin(p->ptimer);
    wdt_enter_watchdog(p);
    ptimer_transaction_commit(p->ptimer);
    qemu_irq_raise(p->watchdog_line);
}

static void wdt_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = wdt_realize;
    RESETTABLE_CLASS(klass)->phases.hold = wdt_reset_hold;
}

static const TypeInfo wdt_types[] = {
    {
        .name = TYPE_TI_WDT,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiWdt),
        .instance_init = wdt_init,
        .class_init = wdt_class_init,
    },
};

DEFINE_TYPES(wdt_types)
