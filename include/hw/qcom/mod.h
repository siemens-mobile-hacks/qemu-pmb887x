/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/clock.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "system/memory.h"

typedef struct QcomClockGate QcomClockGate;
typedef struct QcomCycleTimer QcomCycleTimer;

/*
 * The registers of a module without a clock: every access aborts. While the module clock runs and only the clock
 * enable of the module is off, the clock enable stays accessible.
 */
struct QcomClockGate {
    DebugChannel *dbg;
    MemoryRegion *mmio;
    Clock *clock;
    hwaddr clk_en_offset;
    const MemoryRegionOps *full_ops;
    void *full_opaque;
    MemoryRegionOps gated_ops;
};

/* Counts cycles of a clock and stops together with it. */
struct QcomCycleTimer {
    QEMUTimer *timer;
    bool is_running;
    uint64_t cycles;
    uint32_t hz;
    int64_t end_ns;
};

/* Call it after the debug channel is attached to @mmio. */
void qcom_clock_gate_init(
    QcomClockGate *gate,
    DebugChannel *dbg,
    MemoryRegion *mmio,
    Clock *clock,
    hwaddr clk_en_offset
);
void qcom_clock_gate_set_open(QcomClockGate *gate, bool is_open);

void qcom_cycle_timer_init(QcomCycleTimer *timer, QEMUTimerCB *callback, void *opaque);
void qcom_cycle_timer_destroy(QcomCycleTimer *timer);
void qcom_cycle_timer_start(QcomCycleTimer *timer, int64_t start_ns, uint64_t cycles, uint32_t hz);
void qcom_cycle_timer_stop(QcomCycleTimer *timer);
void qcom_cycle_timer_set_hz(QcomCycleTimer *timer, int64_t now_ns, uint32_t hz);
