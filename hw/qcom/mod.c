/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/qcom/mod.h"
#include "qemu/host-utils.h"

static bool clock_gate_is_accessible(QcomClockGate *gate, hwaddr addr) {
    return addr == gate->clk_en_offset && clock_get_hz(gate->clock);
}

static MemTxResult clock_gate_read(void *opaque, hwaddr addr, uint64_t *value, unsigned size, MemTxAttrs attrs) {
    QcomClockGate *gate = opaque;

    if (!clock_gate_is_accessible(gate, addr)) {
        DEBUG_GUEST_ERROR(gate->dbg, "read of %02"HWADDR_PRIX" without the module clock\n", addr);
        *value = 0;
        return MEMTX_ERROR;
    }
    if (!gate->full_ops->read)
        return gate->full_ops->read_with_attrs(gate->full_opaque, addr, value, size, attrs);
    *value = gate->full_ops->read(gate->full_opaque, addr, size);
    return MEMTX_OK;
}

static MemTxResult clock_gate_write(void *opaque, hwaddr addr, uint64_t value, unsigned size, MemTxAttrs attrs) {
    QcomClockGate *gate = opaque;

    if (!clock_gate_is_accessible(gate, addr)) {
        DEBUG_GUEST_ERROR(gate->dbg, "write of %02"HWADDR_PRIX" = %08"PRIX64" without the module clock\n", addr, value);
        return MEMTX_ERROR;
    }
    if (!gate->full_ops->write)
        return gate->full_ops->write_with_attrs(gate->full_opaque, addr, value, size, attrs);
    gate->full_ops->write(gate->full_opaque, addr, value, size);
    return MEMTX_OK;
}

void qcom_clock_gate_init(
    QcomClockGate *gate,
    DebugChannel *dbg,
    MemoryRegion *mmio,
    Clock *clock,
    hwaddr clk_en_offset
) {
    gate->dbg = dbg;
    gate->mmio = mmio;
    gate->clock = clock;
    gate->clk_en_offset = clk_en_offset;
    gate->full_ops = mmio->ops;
    gate->full_opaque = mmio->opaque;
    gate->gated_ops = *mmio->ops;
    gate->gated_ops.read = NULL;
    gate->gated_ops.write = NULL;
    gate->gated_ops.read_with_attrs = clock_gate_read;
    gate->gated_ops.write_with_attrs = clock_gate_write;
}

void qcom_clock_gate_set_open(QcomClockGate *gate, bool is_open) {
    if (is_open) {
        memory_region_set_ops(gate->mmio, gate->full_ops, gate->full_opaque);
    } else {
        memory_region_set_ops(gate->mmio, &gate->gated_ops, gate);
    }
}

void qcom_cycle_timer_init(QcomCycleTimer *timer, QEMUTimerCB *callback, void *opaque) {
    timer->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, callback, opaque);
}

void qcom_cycle_timer_destroy(QcomCycleTimer *timer) {
    timer_free(timer->timer);
}

void qcom_cycle_timer_start(QcomCycleTimer *timer, int64_t start_ns, uint64_t cycles, uint32_t hz) {
    timer->is_running = true;
    timer->cycles = cycles;
    timer->hz = hz;
    if (!hz) {
        timer->end_ns = INT64_MAX;
        timer_del(timer->timer);
        return;
    }
    timer->end_ns = start_ns + muldiv64(cycles, NANOSECONDS_PER_SECOND, hz);
    timer_mod_ns(timer->timer, timer->end_ns);
}

void qcom_cycle_timer_stop(QcomCycleTimer *timer) {
    timer->is_running = false;
    timer_del(timer->timer);
}

void qcom_cycle_timer_set_hz(QcomCycleTimer *timer, int64_t now_ns, uint32_t hz) {
    if (!timer->is_running || timer->hz == hz)
        return;

    uint64_t cycles = timer->cycles;
    if (timer->hz)
        cycles = muldiv64(MAX(timer->end_ns - now_ns, 0), timer->hz, NANOSECONDS_PER_SECOND);
    qcom_cycle_timer_start(timer, now_ns, cycles, hz);
}
