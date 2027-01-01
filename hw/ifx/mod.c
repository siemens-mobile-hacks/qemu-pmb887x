/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "hw/ifx/mod.h"
#include "hw/ifx/mod-regs.h"
#include "hw/core/hw-error.h"
#include "hw/core/qdev.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

static bool ifx_clc_guard_is_clc(IfxClcGuard *guard, hwaddr haddr) {
    return guard == &guard->clc->guard && haddr == guard->clc->offset;
}

static MemTxResult ifx_clc_guard_read(
    void *opaque,
    hwaddr haddr,
    uint64_t *value,
    unsigned size,
    MemTxAttrs attrs
) {
    IfxClcGuard *guard = opaque;
    if (!ifx_clc_guard_is_clc(guard, haddr)) {
        if (guard->flags & IFX_CLC_ABORT_READ_WHEN_OFF) {
            DEBUG_GUEST_ERROR(guard->dbg, "read of %03"PRIX64" without the module clock\n", haddr);
            *value = 0;
            return MEMTX_DECODE_ERROR;
        }
        if (guard->flags & IFX_CLC_ZERO_READ_WHEN_OFF) {
            *value = 0;
            return MEMTX_OK;
        }
    }
    if (!guard->full_ops->read)
        return guard->full_ops->read_with_attrs(guard->full_opaque, haddr, value, size, attrs);
    *value = guard->full_ops->read(guard->full_opaque, haddr, size);
    return MEMTX_OK;
}

static MemTxResult ifx_clc_guard_write(
    void *opaque,
    hwaddr haddr,
    uint64_t value,
    unsigned size,
    MemTxAttrs attrs
) {
    IfxClcGuard *guard = opaque;
    if (!ifx_clc_guard_is_clc(guard, haddr)) {
        DEBUG_GUEST_ERROR(guard->dbg, "write of %03"PRIX64" = %08"PRIX64" without the module clock\n", haddr, value);
        return MEMTX_DECODE_ERROR;
    }
    if (!guard->full_ops->write)
        return guard->full_ops->write_with_attrs(guard->full_opaque, haddr, value, size, attrs);
    guard->full_ops->write(guard->full_opaque, haddr, value, size);
    return MEMTX_OK;
}

static void ifx_clc_guard_init(
    IfxClcGuard *guard,
    IfxClc *reg,
    DebugChannel *dbg,
    MemoryRegion *mmio,
    uint32_t flags
) {
    g_assert(!mmio->ops->valid.accepts);
    guard->clc = reg;
    guard->flags = flags;
    guard->dbg = dbg;
    guard->mmio = mmio;
    guard->full_ops = mmio->ops;
    guard->full_opaque = mmio->opaque;
    guard->guarded_ops = *mmio->ops;
    guard->guarded_ops.read = NULL;
    guard->guarded_ops.write = NULL;
    guard->guarded_ops.read_with_attrs = ifx_clc_guard_read;
    guard->guarded_ops.write_with_attrs = ifx_clc_guard_write;
}

static void ifx_clc_guard_update(IfxClcGuard *guard, bool disabled) {
    if (!guard->mmio || (guard->mmio->ops == &guard->guarded_ops) == disabled)
        return;

    if (disabled) {
        memory_region_set_ops(guard->mmio, &guard->guarded_ops, guard);
    } else {
        memory_region_set_ops(guard->mmio, guard->full_ops, guard->full_opaque);
    }
}

static void ifx_clc_update_guards(IfxClc *reg) {
    bool is_gated_on_rmc = (reg->flags & IFX_CLC_GATE_ON_RMC) != 0;
    bool disabled = is_gated_on_rmc ? (reg->value & MOD_CLC_RMC) == 0 : (reg->value & MOD_CLC_DISS) != 0;
    ifx_clc_guard_update(&reg->guard, disabled);
    ifx_clc_guard_update(&reg->extra_guard, disabled);
    if (reg->gated_mmio)
        memory_region_set_enabled(reg->gated_mmio, !disabled);
}

static uint32_t ifx_clc_calculate_hz(IfxClc *reg) {
    if (!reg->clock || !clock_has_source(reg->clock))
        hw_error("[%s] clk input is not connected\n", object_get_typename(OBJECT(reg->device)));

    if (reg->sleeping && !(reg->value & MOD_CLC_EDIS))
        return 0;

    uint32_t rmc = ifx_clc_get_rmc(reg);
    if (!ifx_clc_is_enabled(reg) || rmc == 0)
        return 0;
    return clock_get_hz(reg->clock) / rmc;
}

static void ifx_clc_clock_update(void *opaque, ClockEvent event) {
    IfxClc *reg = opaque;
    (void) event;

    uint32_t frequency_hz = ifx_clc_calculate_hz(reg);
    if (frequency_hz == reg->frequency_hz)
        return;

    reg->frequency_hz = frequency_hz;
    if (reg->callback && reg->device->realized && !device_is_in_reset(reg->device))
        reg->callback(reg->callback_opaque);
}

static void ifx_clc_handle_sleep(void *opaque, int _line, int level) {
    IfxClc *reg = opaque;

    reg->sleeping = level != 0;
    ifx_clc_clock_update(reg, ClockUpdate);
}

void ifx_clc_init(IfxClc *reg, DeviceState *dev) {
    reg->value = 1U << MOD_CLC_RMC_SHIFT;
    reg->device = dev;
    reg->clock = qdev_init_clock_in(dev, "clk", ifx_clc_clock_update, reg, ClockUpdate);
    qdev_init_gpio_in_named_with_opaque(dev, ifx_clc_handle_sleep, reg, "SLEEP", 1);
}

void ifx_clc_set_flags(IfxClc *reg, uint32_t flags) {
    reg->flags = flags;
}

void ifx_clc_guard_mmio(IfxClc *reg, DebugChannel *dbg, MemoryRegion *mmio, uint64_t clc_offset) {
    ifx_clc_guard_init(&reg->guard, reg, dbg, mmio, reg->flags);
    reg->offset = clc_offset;
    ifx_clc_update_guards(reg);
}

void ifx_clc_guard_extra_mmio(IfxClc *reg, DebugChannel *dbg, MemoryRegion *mmio, uint32_t flags) {
    ifx_clc_guard_init(&reg->extra_guard, reg, dbg, mmio, flags);
    ifx_clc_update_guards(reg);
}

void ifx_clc_gate_mmio(IfxClc *reg, MemoryRegion *mmio) {
    reg->gated_mmio = mmio;
    ifx_clc_update_guards(reg);
}

void ifx_clc_pause_timer(QEMUTimer *timer, int64_t *remaining_ns) {
    if (!timer_pending(timer))
        return;

    *remaining_ns = MAX(1, (int64_t) timer_expire_time_ns(timer) - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    timer_del(timer);
}

bool ifx_clc_resume_timer(QEMUTimer *timer, int64_t *remaining_ns) {
    if (*remaining_ns == 0)
        return false;

    timer_mod(timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + *remaining_ns);
    *remaining_ns = 0;
    return true;
}

void ifx_clc_set_callback(IfxClc *reg, void (*callback)(void *), void *opaque) {
    reg->callback = callback;
    reg->callback_opaque = opaque;
}

uint8_t ifx_clc_get_rmc(IfxClc *reg) {
    return (reg->value & MOD_CLC_RMC) >> MOD_CLC_RMC_SHIFT;
}

uint8_t ifx_clc_is_enabled(IfxClc *reg) {
    return (reg->value & MOD_CLC_DISR) == 0;
}

uint32_t ifx_clc_get_input_hz(IfxClc *reg) {
    return clock_get_hz(reg->clock);
}

uint32_t ifx_clc_get_hz(IfxClc *reg) {
    return reg->frequency_hz;
}

uint32_t ifx_clc_get(IfxClc *reg) {
    return reg->value;
}

void ifx_clc_set(IfxClc *reg, uint32_t value) {
    uint32_t old_value = reg->value;
    uint32_t old_hz = reg->frequency_hz;
    bool disr = (value & MOD_CLC_DISR) != 0 && (reg->flags & IFX_CLC_IGNORE_DISR) == 0;
    bool is_stopped = (value & MOD_CLC_RMC) == 0;
    bool is_gated_on_rmc = (reg->flags & IFX_CLC_GATE_ON_RMC) != 0;
    bool reports_diss = is_gated_on_rmc ? disr && !is_stopped : disr || is_stopped;
    reg->value = reports_diss ? (value | MOD_CLC_DISS) : (value & ~MOD_CLC_DISS);
    ifx_clc_update_guards(reg);
    reg->frequency_hz = ifx_clc_calculate_hz(reg);
    bool changed = old_value != reg->value || old_hz != reg->frequency_hz;
    if (reg->callback && reg->device->realized && !device_is_in_reset(reg->device) && changed)
        reg->callback(reg->callback_opaque);
}

void ifx_src_init(IfxSrc *reg, qemu_irq irq) {
    reg->irq = irq;
    if (!reg->irq)
        hw_error("[ifx-mod] irq is not set\n");
    ifx_src_reset(reg);
}

void ifx_src_reset(IfxSrc *reg) {
    if (reg->last_irq_state)
        qemu_set_irq(reg->irq, 0);
    reg->value = 0;
    reg->last_irq_state = false;
}

uint32_t ifx_src_get(IfxSrc *reg) {
    return reg->value;
}

void ifx_src_update(IfxSrc *reg, uint32_t clear, uint32_t set) {
    ifx_src_set(reg, (reg->value & ~clear) | set);
}

void ifx_src_set(IfxSrc *reg, uint32_t value) {
    bool has_irq = (reg->value & MOD_SRC_SRR) != 0;

    if ((value & MOD_SRC_SETR)) {
        has_irq = true;
        value &= ~MOD_SRC_SETR; // write only
    }

    if ((value & MOD_SRC_CLRR)) {
        has_irq = false;
        value &= ~MOD_SRC_CLRR; // write only
    }

    if (has_irq) {
        value |= MOD_SRC_SRR;
    } else {
        value &= ~MOD_SRC_SRR;
    }

    reg->value = value;

    if (has_irq != reg->last_irq_state) {
        if (has_irq) {
            if ((reg->value & MOD_SRC_SRE)) {
                uint32_t priority = (reg->value & MOD_SRC_SRPN) >> MOD_SRC_SRPN_SHIFT;
                qemu_set_irq(reg->irq, 1 + (int) priority);
                reg->last_irq_state = true;
            }
        } else {
            qemu_set_irq(reg->irq, 0);
            reg->last_irq_state = false;
        }
    }
}

static int ifx_srb_irq_router(void *opaque, int event_id) {
    return event_id;
}

void ifx_srb_init(IfxSrb *reg, qemu_irq *irq, int irq_n) {
    reg->irq = irq;
    reg->irq_n = irq_n;
    reg->last_irq_state = g_new0(bool, reg->irq_n);
    reg->irq_events = g_new0(uint32_t, reg->irq_n);
    reg->irq_router = ifx_srb_irq_router;
    reg->irq_router_opaque = reg;
    ifx_srb_reset(reg);
}

void ifx_srb_destroy(IfxSrb *reg) {
    g_free(reg->irq_events);
    g_free(reg->last_irq_state);
}

void ifx_srb_reset(IfxSrb *reg) {
    for (int i = 0; i < reg->irq_n; i++) {
        if (reg->last_irq_state[i])
            qemu_set_irq(reg->irq[i], 0);
        reg->last_irq_state[i] = false;
        reg->irq_events[i] = 0;
    }
    reg->last_state = 0;
    reg->imsc = 0;
    reg->ris = 0;
    reg->dmae = 0;
}

void ifx_srb_set_irq_router(IfxSrb *reg, void *opaque, int (*callback)(void *, int)) {
    reg->irq_router = callback;
    reg->irq_router_opaque = opaque;
}

void ifx_srb_set_event_handler(IfxSrb *reg, void *opaque, void (*callback)(void *, uint32_t, int)) {
    reg->event_handler = callback;
    reg->event_handler_opaque = opaque;
}

uint32_t ifx_srb_get_imsc(IfxSrb *reg) {
    return reg->imsc;
}

uint32_t ifx_srb_get_mis(IfxSrb *reg) {
    return (reg->ris & reg->imsc);
}

uint32_t ifx_srb_get_ris(IfxSrb *reg) {
    return reg->ris;
}

uint32_t ifx_srb_get_dmae(IfxSrb *reg) {
    return reg->dmae;
}

uint32_t ifx_srb_get_ris_dma(IfxSrb *reg) {
    return (reg->ris & reg->dmae);
}

static void ifx_srb_set_irq(IfxSrb *reg, int n, int level) {
    if (reg->irq_n == 0)
        return;

    int irq_n = reg->irq_router(reg->irq_router_opaque, n);
    uint32_t mask = 1U << n;

    if (irq_n < 0 || irq_n >= reg->irq_n)
        hw_error("[ifx-mod] invalid irq index: %d\n", irq_n);

    if (level != 0) {
        reg->irq_events[irq_n] |= mask;
    } else {
        reg->irq_events[irq_n] &= ~mask;
    }

    int state = reg->irq_events[irq_n] ? 1 : 0;
    if (reg->last_irq_state[irq_n] != state) {
        qemu_set_irq(reg->irq[irq_n], state);
        reg->last_irq_state[irq_n] = state;
    }
}

static void ifx_srb_set_events(IfxSrb *reg, uint32_t events, int level) {
    if (!events)
        return;

    uint32_t changed_irqs;
    if (level) {
        reg->ris |= events;
        changed_irqs = events & reg->imsc & ~reg->last_state;
        reg->last_state |= changed_irqs;
    } else {
        reg->ris &= ~events;
        changed_irqs = events & reg->last_state;
        reg->last_state &= ~changed_irqs;
    }

    for (uint32_t pending = changed_irqs; pending != 0; pending &= pending - 1)
        ifx_srb_set_irq(reg, ctz32(pending), level);

    if (reg->event_handler)
        reg->event_handler(reg->event_handler_opaque, events, level);
}

void ifx_srb_set_imsc(IfxSrb *reg, uint32_t value) {
    uint32_t disabled = reg->imsc & ~value;
    uint32_t new_enabled = value & ~reg->imsc;
    reg->imsc = value;

    uint32_t changed = (disabled & reg->last_state) | (new_enabled & reg->ris);
    for (uint32_t pending = changed; pending != 0; pending &= pending - 1) {
        int i = ctz32(pending);
        uint32_t mask = 1U << i;

        if ((disabled & mask) && (reg->last_state & mask)) {
            ifx_srb_set_irq(reg, i, 0);
            reg->last_state &= ~mask;
        }

        if ((new_enabled & mask) && (reg->ris & mask)) {
            ifx_srb_set_irq(reg, i, 1);
            reg->last_state |= mask;
        }
    }
}

void ifx_srb_set_icr(IfxSrb *reg, uint32_t value) {
    ifx_srb_set_events(reg, value, 0);
}

void ifx_srb_set_isr(IfxSrb *reg, uint32_t value) {
    ifx_srb_set_events(reg, value, 1);
}

void ifx_srb_set_dmae(IfxSrb *reg, uint32_t value) {
    reg->dmae = value;
}

void ifx_srb_ext_init(IfxSrbExt *reg, IfxSrb *parent, uint32_t events) {
    reg->parent = parent;
    reg->events = events;
    ifx_srb_ext_reset(reg);
}

void ifx_srb_ext_reset(IfxSrbExt *reg) {
    reg->ris = 0;
    reg->imsc = 0xFFFFFFFF;
}

uint32_t ifx_srb_ext_get_imsc(IfxSrbExt *reg) {
    return reg->imsc;
}

uint32_t ifx_srb_ext_get_mis(IfxSrbExt *reg) {
    return reg->ris & reg->imsc;
}

uint32_t ifx_srb_ext_get_ris(IfxSrbExt *reg) {
    return reg->ris;
}

void ifx_srb_ext_set_imsc(IfxSrbExt *reg, uint32_t value) {
    uint32_t new_enabled = value & ~reg->imsc;
    reg->imsc = value;

    if (!new_enabled)
        return;

    ifx_srb_ext_set_isr(reg, reg->ris & new_enabled);
}

void ifx_srb_ext_set_icr(IfxSrbExt *reg, uint32_t value) {
    reg->ris &= ~value;

    if (!(reg->ris & reg->imsc))
        ifx_srb_set_icr(reg->parent, reg->events);
}

void ifx_srb_ext_set_isr(IfxSrbExt *reg, uint32_t value) {
    reg->ris |= value;

    if ((reg->ris & reg->imsc))
        ifx_srb_set_isr(reg->parent, reg->events);
}

void ifx_mod_debug_init(
    DebugChannel *ch,
    DeviceState *dev,
    MemoryRegion *mmio,
    const DebugRegs *regs
) {
    debug_channel_init_device_regs(ch, dev, regs);
    debug_channel_attach_mr(ch, mmio, 0);
}
