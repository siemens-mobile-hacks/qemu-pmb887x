/*
 * CPU timers state API
 *
 * Copyright 2020 SUSE LLC
 *
 * This work is licensed under the terms of the GNU GPL, version 2 or later.
 * See the COPYING file in the top-level directory.
 *
 */
#ifndef SYSTEM_CPU_TIMERS_H
#define SYSTEM_CPU_TIMERS_H

#include "qemu/timer.h"

/* init the whole cpu timers API, including icount, ticks, and cpu_throttle */
void cpu_timers_init(void);

/*
 * CPU Ticks and Clock
 */

/* Caller must hold BQL */
void cpu_enable_ticks(void);
/* Caller must hold BQL */
void cpu_disable_ticks(void);

/*
 * return the time elapsed in VM between vm_start and vm_stop.
 * cpu_get_ticks() uses units of the host CPU cycle counter.
 */
int64_t cpu_get_ticks(void);

/*
 * Returns the monotonic time elapsed in VM, i.e.,
 * the time between vm_start and vm_stop
 */
int64_t cpu_get_clock(void);

/* cpu_get_clock() without moving qemu_virtual_clock_last forward */
int64_t cpu_peek_clock(void);

/*
 * With TCG "vcpu-timers" the vCPU thread that runs virtual timers owns the
 * virtual clock. While the guest runs, the clock advances by one CPU clock
 * period (cpu_clock_set_cpu_hz()) per CF_COUNT_CYCLES cycle; other threads
 * read real time bounded by the owner's position, so a slow host slows the
 * clock, which catches up while the guest waits. The owner waits while its
 * position leads real time by CPU_CLOCK_OWNER_LEAD_NS. Real time never leads
 * the position by more than CPU_CLOCK_OWNER_LAG_MAX_NS: a longer host stall
 * pauses the clock instead of making the guest catch it up at full speed -
 * except before the guest time given to cpu_clock_set_bank() (the boot):
 * there the guest catches up on all of it, which it does whenever it idles.
 * A waiting guest's clock follows real time, except that with
 * cpu_clock_set_idle_lead() its timers run in batches up to that far ahead.
 */
#define CPU_CLOCK_OWNER_LEAD_NS (200 * SCALE_US)
#define CPU_CLOCK_OWNER_LAG_MAX_NS (100 * SCALE_MS)
void cpu_clock_set_cpu_hz(uint64_t hz);
/*
 * cpu_clock_owner_stall: advance the clock of the calling vCPU by @ns of guest
 * time in which it executes nothing. Only the vCPU thread that owns the clock
 * is stalled, so it does nothing without "vcpu-timers".
 */
void cpu_clock_owner_stall(int64_t ns);
void cpu_clock_set_owner(uint32_t *cycles, uint32_t *cycle_limit);
int64_t cpu_clock_owner_position(void);
void cpu_clock_owner_progress(bool idle);
void cpu_clock_owner_wake(void);
int64_t cpu_clock_owner_sync(int64_t *real);
void cpu_clock_set_bank(int64_t ns);
bool cpu_clock_banked(void);
void cpu_clock_set_idle_lead(int64_t ns);
int64_t cpu_clock_owner_idle(int64_t deadline);
int64_t cpu_get_real_clock(void);
void cpu_clock_owner_start_budget(int64_t position, int64_t real);
void cpu_clock_owner_shorten_budget(void);

/*
 * PMB887X-WEB FEATURE (deterministic clock): real time leaves the clock.
 * The owner's position stands in for the host clock, a waiting guest's
 * clock jumps to its next timer and budgets end on the exact cycle a timer
 * is due, so a run depends only on its guest cycles - and on the I/O
 * threads' input.
 */
void cpu_clock_set_deterministic(void);

void qemu_timer_notify_cb(void *opaque, QEMUClockType type);

/* get/set VIRTUAL clock and VM elapsed ticks via the cpus accel interface */
int64_t cpus_get_virtual_clock(void);
int64_t cpus_peek_virtual_clock(void);
void cpus_set_virtual_clock(int64_t new_time);
int64_t cpus_get_elapsed_ticks(void);

#ifdef __EMSCRIPTEN__
/* guest instructions run, counted by wasm64's TB prologue (ui/page-wasm.c) */
#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): where every TB's prologue reaches it for nothing */
#include "qemu/w64-low.h"
#define wasm_guest_insns (*(uint64_t *)(uintptr_t)W64_LOW_INSNS)
#else
extern uint64_t wasm_guest_insns;
#endif
/* times the vCPU went to sleep idle (ui/page-wasm.c) */
extern uint64_t wasm_vcpu_idle_count;
#endif

#endif /* SYSTEM_CPU_TIMERS_H */
