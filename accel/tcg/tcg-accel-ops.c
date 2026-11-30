/*
 * QEMU TCG vCPU common functionality
 *
 * Functionality common to all TCG vCPU variants: mttcg, rr and icount.
 *
 * Copyright (c) 2003-2008 Fabrice Bellard
 * Copyright (c) 2014 Red Hat Inc.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "qemu/osdep.h"
#include "accel/accel-ops.h"
#include "accel/accel-cpu-ops.h"
#include "accel/tcg/cpu-loop.h"
#include "system/tcg.h"
#include "system/replay.h"
#include "system/cpu-timers.h"
#include "exec/icount.h"
#include "qemu/main-loop.h"
#include "qemu/guest-random.h"
#include "qemu/timer.h"
#include "exec/cputlb.h"
#include "exec/hwaddr.h"
#include "exec/tb-flush.h"
#include "exec/translation-block.h"
#include "exec/watchpoint.h"
#include "accel/tcg/memory-timing.h"
#include "gdbstub/enums.h"

#include "hw/core/cpu.h"

#include "tcg-accel-ops.h"
#include "tcg-accel-ops-mttcg.h"
#include "tcg-accel-ops-rr.h"
#include "tcg-accel-ops-icount.h"

/* common functionality among all TCG variants */

void tcg_cpu_init_cflags(CPUState *cpu, bool parallel)
{
    uint32_t cflags;

    /*
     * Include the cluster number in the hash we use to look up TBs.
     * This is important because a TB that is valid for one cluster at
     * a given physical address and set of CPU flags is not necessarily
     * valid for another:
     * the two clusters may have different views of physical memory, or
     * may have different CPU features (eg FPU present or absent).
     */
    cflags = cpu->cluster_index << CF_CLUSTER_SHIFT;

    cflags |= parallel ? CF_PARALLEL : 0;
    cflags |= icount_enabled() ? CF_USE_ICOUNT : 0;
    tcg_cflags_set(cpu, cflags);
    /* wasm64: the next-TB caches start empty (gen 0), so leave 0 */
    cpu_tb_key_gen_bump(cpu);
}

void tcg_cpu_destroy(CPUState *cpu)
{
    cpu_thread_signal_destroyed(cpu);
}

int tcg_cpu_exec(CPUState *cpu)
{
    int ret;
    assert(tcg_enabled());
    cpu_exec_start(cpu);
    ret = cpu_exec(cpu);
    cpu_exec_end(cpu);

    return ret;
}

void tcg_vcpu_timers_start(CPUState *cpu)
{
    tcg_cflags_set(cpu, CF_COUNT_CYCLES | tcg_memory_timing_cflags());
    cpu_clock_set_owner(&cpu->neg.cycle_count, &cpu->neg.cycle_limit);
}

static int64_t tcg_vcpu_timers_run_idle(CPUState *cpu)
{
    /*
     * PMB887X-WEB: stopped (vm_stop, a reset), not waiting for an
     * interrupt: the clock stays where the vCPU stopped until it runs
     * again.  Released as for a guest in WFI, it would read the frozen host
     * clock (up to the next timer), which is ahead of a guest behind real
     * time: the vCPU would go on from there, and the DSP and the TPU would
     * see time the ARM never ran.
     */
    if (cpu_is_stopped(cpu)) {
        return -1;
    }
    cpu_clock_owner_progress(false);
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    if (!cpu_thread_is_idle(cpu)) {
        return 0;
    }
    /* Interrupts are raised under the BQL, held until the thread sleeps. */
    return cpu_clock_owner_idle(qemu_clock_expire_time_ns(QEMU_CLOCK_VIRTUAL));
}

void tcg_vcpu_timers_wait_io_event(CPUState *cpu)
{
    qemu_process_cpu_events_timed(cpu, tcg_vcpu_timers_run_idle);
}

static bool tcg_vcpu_timers_wait_for_clock(CPUState *cpu, int64_t *realp)
{
    int64_t position, real, until;

    cpu_clock_owner_progress(false);
    real = *realp = cpu_clock_owner_limit_lag();
    position = cpu_clock_owner_position();
    if (position - real < CPU_CLOCK_OWNER_LEAD_NS) {
        return false;
    }
    until = position - CPU_CLOCK_OWNER_LEAD_NS / 2;
    if (cpu_get_real_clock() < until) {
        qemu_cpu_sleep_ns(cpu, MAX(until - real, CPU_CLOCK_OWNER_LEAD_NS / 2));
    }
    return true;
}

bool tcg_vcpu_timers_prepare_exec(CPUState *cpu)
{
    int64_t real;

    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    if (tcg_vcpu_timers_wait_for_clock(cpu, &real)) {
        return false;
    }
    cpu_clock_owner_start_budget(real);
    return true;
}

/*
 * cpu_exec() found the vcpu-timers cycle budget spent and nothing else to
 * do: run the virtual timers that are due and start the next budget
 * without leaving it, as the vCPU thread loop would.  A display refill
 * spends a budget on every DMA burst, and leaving cpu_exec() for each
 * costs more than the burst.  False when the loop has to act first: queued
 * work, a stop request, or a clock that must wait for real time.
 */
bool tcg_vcpu_timers_next_budget(CPUState *cpu)
{
    int64_t real;
    bool next = false;

    bql_lock();
    qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL);
    if (!qatomic_read(&cpu->exit_request) && cpu_can_run(cpu)) {
        cpu_clock_owner_progress(false);
        real = cpu_clock_owner_limit_lag();
        if (cpu_clock_owner_position() - real < CPU_CLOCK_OWNER_LEAD_NS) {
            cpu_clock_owner_start_budget(real);
            next = true;
        }
    }
    bql_unlock();
    return next;
}

static void tcg_cpu_reset_hold(CPUState *cpu)
{
    tcg_flush_jmp_cache(cpu);

    tlb_flush(cpu);
}

/* mask must never be zero, except for A20 change call */
void tcg_handle_interrupt(CPUState *cpu, int mask)
{
    cpu_set_interrupt(cpu, mask);

    /*
     * If called from iothread context, wake the target cpu in
     * case its halted.
     */
    if (!qemu_cpu_is_self(cpu)) {
        qemu_cpu_kick(cpu);
    } else {
        qatomic_set(&cpu->neg.icount_decr.u16.high, -1);
    }
}

/* Translate GDB watchpoint type to a flags value for cpu_watchpoint_* */
static inline int xlat_gdb_type(CPUState *cpu, GdbBreakpointType gdbtype)
{
    static const int xlat[] = {
        [GDB_WATCHPOINT_WRITE]  = BP_GDB | BP_MEM_WRITE,
        [GDB_WATCHPOINT_READ]   = BP_GDB | BP_MEM_READ,
        [GDB_WATCHPOINT_ACCESS] = BP_GDB | BP_MEM_ACCESS,
    };

    int cputype = xlat[gdbtype];

    if (cpu->cc->gdb_stop_before_watchpoint) {
        cputype |= BP_STOP_BEFORE_ACCESS;
    }
    return cputype;
}

static int tcg_insert_gdbstub_breakpoint(CPUState *cs, GdbBreakpointType type,
                                         vaddr addr, vaddr len)
{
    CPUState *cpu;
    int err = 0;

    switch (type) {
    case GDB_BREAKPOINT_SW:
    case GDB_BREAKPOINT_HW:
        CPU_FOREACH(cpu) {
            err = cpu_breakpoint_insert(cpu, addr, BP_GDB, NULL);
            if (err) {
                break;
            }
        }
        return err;
    case GDB_WATCHPOINT_WRITE:
    case GDB_WATCHPOINT_READ:
    case GDB_WATCHPOINT_ACCESS:
        CPU_FOREACH(cpu) {
            err = cpu_watchpoint_insert(cpu, addr, len,
                                        xlat_gdb_type(cpu, type), NULL);
            if (err) {
                break;
            }
        }
        return err;
    default:
        return -ENOSYS;
    }
}

static int tcg_remove_gdbstub_breakpoint(CPUState *cs, GdbBreakpointType type,
                                         vaddr addr, vaddr len)
{
    CPUState *cpu;
    int err = 0;

    switch (type) {
    case GDB_BREAKPOINT_SW:
    case GDB_BREAKPOINT_HW:
        CPU_FOREACH(cpu) {
            err = cpu_breakpoint_remove(cpu, addr, BP_GDB);
            if (err) {
                break;
            }
        }
        return err;
    case GDB_WATCHPOINT_WRITE:
    case GDB_WATCHPOINT_READ:
    case GDB_WATCHPOINT_ACCESS:
        CPU_FOREACH(cpu) {
            err = cpu_watchpoint_remove(cpu, addr, len,
                                        xlat_gdb_type(cpu, type));
            if (err) {
                break;
            }
        }
        return err;
    default:
        return -ENOSYS;
    }
}

static void tcg_remove_all_gdbstub_breakpoints(CPUState *cpu)
{
    cpu_breakpoint_remove_all(cpu, BP_GDB);
    cpu_watchpoint_remove_all(cpu, BP_GDB);
}

static void tcg_accel_ops_init(AccelClass *ac)
{
    AccelOpsClass *ops = ac->ops;

    if (qemu_tcg_mttcg_enabled()) {
        ops->create_vcpu_thread = mttcg_start_vcpu_thread;
        ops->kick_vcpu_thread = tcg_kick_vcpu_thread;
        ops->handle_interrupt = tcg_handle_interrupt;
    } else {
        ops->create_vcpu_thread = rr_start_vcpu_thread;
        ops->kick_vcpu_thread = rr_kick_vcpu_thread;

        if (icount_enabled()) {
            ops->handle_interrupt = icount_handle_interrupt;
            ops->get_virtual_clock = icount_get;
            ops->get_elapsed_ticks = icount_get;
        } else {
            ops->handle_interrupt = tcg_handle_interrupt;
        }
    }

    ops->cpu_reset_hold = tcg_cpu_reset_hold;
    ops->insert_gdbstub_breakpoint = tcg_insert_gdbstub_breakpoint;
    ops->remove_gdbstub_breakpoint = tcg_remove_gdbstub_breakpoint;
    ops->remove_all_gdbstub_breakpoints = tcg_remove_all_gdbstub_breakpoints;
}

static void tcg_accel_ops_class_init(ObjectClass *oc, const void *data)
{
    AccelOpsClass *ops = ACCEL_OPS_CLASS(oc);

    ops->ops_init = tcg_accel_ops_init;
}

static const TypeInfo tcg_accel_ops_type = {
    .name = ACCEL_OPS_NAME("tcg"),

    .parent = TYPE_ACCEL_OPS,
    .class_init = tcg_accel_ops_class_init,
    .abstract = true,
};
module_obj(ACCEL_OPS_NAME("tcg"));

static void tcg_accel_ops_register_types(void)
{
    type_register_static(&tcg_accel_ops_type);
}
type_init(tcg_accel_ops_register_types);
