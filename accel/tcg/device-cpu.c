/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/host-utils.h"
#include "qemu/lockable.h"
#include "qemu/main-loop.h"
#include "qemu/notify.h"
#include "qemu/rcu.h"
#include "qemu/timer.h"
#include "accel/tcg/cpu-loop.h"
#include "accel/tcg/cpu-ops.h"
#include "accel/tcg/device-cpu.h"
#include "exec/cpu-common.h"
#include "exec/translation-block.h"
#include "system/cpus.h"
#include "tcg/insn-start-words.h"
#include "tcg/startup.h"
#include "tcg/tcg.h"
#include "internal-common.h"
#include "tcg-accel-ops.h"

/* The CPU sleeps until the virtual time is this far ahead of it. */
#define DEVICE_CPU_SLICE_NS (20 * SCALE_US)

/* The longest sleep without a look at the clock, which may have got faster. */
#define DEVICE_CPU_SLEEP_MAX_NS SCALE_MS

/* A block may run past the cycle limit by its own length. */
#define DEVICE_CPU_INSN_CYCLES_MAX 32
#define DEVICE_CPU_TB_CYCLES_MAX (TCG_MAX_INSNS * DEVICE_CPU_INSN_CYCLES_MAX)
#define DEVICE_CPU_BUDGET_MAX INT32_MAX

typedef struct TCGDeviceCPU {
    CPUState *cpu;
    const TCGDeviceCPUOps *ops;
    Notifier force_rcu;

    /* Written by the CPU thread; cycle_count holds the low half. */
    uint64_t cycles;
    bool executing;
    /* The thread is created, or it has left its generated code. */
    QemuCond ready_cond;

    /* Under the BQL */
    bool started;

    /* At anchor_ns the clock stands at anchor_cycles. */
    QemuMutex clock_lock;
    int64_t anchor_ns;
    uint64_t anchor_cycles;
    uint64_t period;
} TCGDeviceCPU;

static uint64_t device_cpu_ns_to_cycles(uint64_t ns, uint64_t period) {
    uint64_t low = ns << 32;
    uint64_t high = ns >> 32;

    if (!period)
        return 0;
    divu128(&low, &high, period);
    return low;
}

static int64_t device_cpu_cycles_to_ns(uint64_t cycles, uint64_t period) {
    uint64_t low, high;

    mulu64(&low, &high, cycles, period);
    return high >> 31 ? INT64_MAX : (high << 32) | (low >> 32);
}

static uint64_t device_cpu_clock_cycles_locked(TCGDeviceCPU *d, int64_t now) {
    int64_t elapsed = MAX(now - d->anchor_ns, 0);

    return d->anchor_cycles + device_cpu_ns_to_cycles(elapsed, d->period);
}

static uint64_t device_cpu_clock_cycles(TCGDeviceCPU *d) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    QEMU_LOCK_GUARD(&d->clock_lock);
    return device_cpu_clock_cycles_locked(d, now);
}

/* Virtual time until the clock is @cycles ahead of the CPU, -1 for never */
static int64_t device_cpu_ns_until(TCGDeviceCPU *d, uint64_t cycles) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t left;

    QEMU_LOCK_GUARD(&d->clock_lock);
    if (!d->period)
        return -1;
    left = d->cycles + cycles - device_cpu_clock_cycles_locked(d, now);
    return left > 0 ? device_cpu_cycles_to_ns(left, d->period) + 1 : 0;
}

static void device_cpu_update_cycles(TCGDeviceCPU *d) {
    d->cycles += (uint32_t) (d->cpu->neg.cycle_count - (uint32_t) d->cycles);
}

/* A halted CPU has nothing to execute, but its cycles go on. */
static void device_cpu_pass_halted_cycles(TCGDeviceCPU *d) {
    CPUState *cpu = d->cpu;

    while (cpu->halted && !cpu_has_work(cpu)) {
        int64_t ahead = device_cpu_clock_cycles(d) - d->cycles;
        uint32_t to_event = d->ops->get_cycles_to_event(cpu);

        if (ahead <= 0)
            return;
        d->cycles += MIN(ahead, to_event);
        cpu->neg.cycle_count = d->cycles;
        if (ahead < to_event)
            return;
        d->ops->run_events(cpu);
    }
}

static bool device_cpu_is_idle(TCGDeviceCPU *d) {
    CPUState *cpu = d->cpu;

    if (cpu->stop || !cpu_work_list_empty(cpu))
        return false;
    return !d->started || !d->period || cpu_thread_is_idle(cpu);
}

static void device_cpu_wait_for_work(TCGDeviceCPU *d) {
    CPUState *cpu = d->cpu;

    qatomic_set(&cpu->exit_request, false);
    while (true) {
        int64_t timeout_ns = -1;

        if (d->started && !cpu_is_stopped(cpu)) {
            device_cpu_pass_halted_cycles(d);
            timeout_ns = device_cpu_ns_until(
                d, d->ops->get_cycles_to_event(cpu));
        }
        if (!device_cpu_is_idle(d))
            break;
        if (timeout_ns < 0) {
            qemu_cond_wait_bql(cpu->halt_cond);
        } else {
            qemu_cpu_sleep_ns(cpu, timeout_ns);
        }
    }
    qemu_process_cpu_events_common(cpu);
}

/*
 * An event is due at an exact cycle.  Blocks end the budget only at their
 * start, so close to the event they get shorter, down to one instruction.
 */
static void device_cpu_start_budget(TCGDeviceCPU *d, uint64_t budget) {
    CPUState *cpu = d->cpu;
    uint32_t to_event = d->ops->get_cycles_to_event(cpu);

    if (to_event > DEVICE_CPU_TB_CYCLES_MAX) {
        budget = MIN(budget, to_event - DEVICE_CPU_TB_CYCLES_MAX);
    } else {
        uint32_t insns = pow2floor(to_event / DEVICE_CPU_INSN_CYCLES_MAX);

        budget = 1;
        if (cpu->cflags_next_tb == -1) {
            cpu->cflags_next_tb = (curr_cflags(cpu) & ~CF_COUNT_MASK) |
                                  CLAMP(insns, 1, CF_COUNT_MASK);
        }
    }
    cpu->neg.cycle_limit = cpu->neg.cycle_count +
                           MIN(budget, DEVICE_CPU_BUDGET_MAX);
}

/* Pairs with tcg_device_cpu_stop(): either sees the write of the other. */
static bool device_cpu_enter(TCGDeviceCPU *d) {
    qatomic_set_mb(&d->executing, true);
    return qatomic_read(&d->started);
}

static void device_cpu_leave(TCGDeviceCPU *d) {
    qatomic_store_release(&d->executing, false);
    smp_mb();
    if (!qatomic_read(&d->started)) {
        BQL_LOCK_GUARD();
        qemu_cond_broadcast(&d->ready_cond);
    }
}

/*
 * cpu_exec_start() may wait for an exclusive section, and that one for a vCPU
 * inside tcg_device_cpu_stop(): do not count as executing there.
 */
static void device_cpu_run(TCGDeviceCPU *d, uint64_t budget) {
    CPUState *cpu = d->cpu;

    cpu_exec_start(cpu);
    if (device_cpu_enter(d)) {
        device_cpu_start_budget(d, budget);
        cpu_exec(cpu);
        device_cpu_update_cycles(d);
        if (!d->ops->get_cycles_to_event(cpu))
            d->ops->run_events(cpu);
    }
    cpu_exec_end(cpu);
    device_cpu_leave(d);
}

static void device_cpu_execute(TCGDeviceCPU *d) {
    CPUState *cpu = d->cpu;

    while (!qatomic_load_acquire(&cpu->exit_request) &&
           (!cpu->halted || cpu_has_work(cpu))) {
        int64_t behind = device_cpu_clock_cycles(d) - d->cycles;

        if (behind > 0) {
            device_cpu_run(d, behind);
        } else {
            int64_t sleep_ns = device_cpu_ns_until(d, 0);

            if (sleep_ns < 0)
                break;
            g_usleep(MIN(sleep_ns + DEVICE_CPU_SLICE_NS,
                         DEVICE_CPU_SLEEP_MAX_NS) / SCALE_US);
        }
    }
}

static void device_cpu_do_nothing(CPUState *cpu, run_on_cpu_data data) {
}

/* Called with rcu_registry_lock held: async_run_on_cpu() cannot deadlock. */
static void device_cpu_force_rcu(Notifier *notifier, void *data) {
    TCGDeviceCPU *d = container_of(notifier, TCGDeviceCPU, force_rcu);

    async_run_on_cpu(d->cpu, device_cpu_do_nothing, RUN_ON_CPU_NULL);
}

static void *device_cpu_thread_fn(void *opaque) {
    TCGDeviceCPU *d = opaque;
    CPUState *cpu = d->cpu;

    rcu_register_thread();
    d->force_rcu.notify = device_cpu_force_rcu;
    rcu_add_force_rcu_notifier(&d->force_rcu);

    bql_lock();
    tcg_ctx = cpu->own_tcg_ctx;
    qemu_thread_get_self(cpu->thread);
    cpu->thread_id = qemu_get_thread_id();
    cpu->neg.can_do_io = true;
    current_cpu = cpu;
    cpu_thread_signal_created(cpu);
    qemu_cond_broadcast(&d->ready_cond);

    while (!cpu->unplug) {
        device_cpu_wait_for_work(d);
        if (!cpu_can_run(cpu) || !d->started)
            continue;
        bql_unlock();
        device_cpu_execute(d);
        bql_lock();
    }

    cpu_thread_signal_destroyed(cpu);
    bql_unlock();
    rcu_remove_force_rcu_notifier(&d->force_rcu);
    rcu_unregister_thread();
    return NULL;
}

void tcg_device_cpu_new(CPUState *cpu, const TCGDeviceCPUOps *ops) {
    TCGDeviceCPU *d = g_new0(TCGDeviceCPU, 1);

    d->cpu = cpu;
    d->ops = ops;
    qemu_mutex_init(&d->clock_lock);
    qemu_cond_init(&d->ready_cond);
    cpu->device_cpu = d;
}

void tcg_device_cpu_init(CPUState *cpu) {
    TCGContext *thread_ctx = tcg_ctx;
    g_autofree char *name = g_strdup_printf("DEV %d/TCG", cpu->cpu_index);

    g_assert(cpu->cluster_index != UNASSIGNED_CLUSTER_INDEX);
    cpu->stopped = true;
    if (!cpu->as)
        cpu_address_space_init(cpu, 0, "cpu-memory", cpu->memory);
    tcg_cflags_set(cpu, ((uint32_t) cpu->cluster_index << CF_CLUSTER_SHIFT) |
                        CF_COUNT_CYCLES);

    cpu->own_tcg_ctx = tcg_context_new_empty();
    tcg_ctx = cpu->own_tcg_ctx;
    cpu->cc->tcg_ops->initialize();
    tcg_ctx = thread_ctx;

    qemu_thread_create(cpu->thread, name, device_cpu_thread_fn,
                       cpu->device_cpu, QEMU_THREAD_JOINABLE);
    while (!cpu->created)
        qemu_cond_wait_bql(&cpu->device_cpu->ready_cond);
}

void tcg_device_cpu_set_period(CPUState *cpu, uint64_t period) {
    TCGDeviceCPU *d = cpu->device_cpu;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    g_assert(bql_locked());
    WITH_QEMU_LOCK_GUARD(&d->clock_lock) {
        d->anchor_cycles = device_cpu_clock_cycles_locked(d, now);
        d->anchor_ns = now;
        d->period = period;
    }
    qemu_cpu_kick(cpu);
}

void tcg_device_cpu_start(CPUState *cpu) {
    TCGDeviceCPU *d = cpu->device_cpu;

    g_assert(bql_locked());
    if (d->started)
        return;
    /* A CPU that has not left its code since the stop just goes on. */
    if (!qatomic_read(&d->executing)) {
        QEMU_LOCK_GUARD(&d->clock_lock);
        d->anchor_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        d->anchor_cycles = d->cycles;
    }
    qatomic_set_mb(&d->started, true);
    qemu_cond_broadcast(&d->ready_cond);
    qemu_cpu_kick(cpu);
}

void tcg_device_cpu_stop(CPUState *cpu) {
    TCGDeviceCPU *d = cpu->device_cpu;

    g_assert(bql_locked());
    qatomic_set_mb(&d->started, false);
    cpu_exit(cpu);
    if (current_cpu && current_cpu->device_cpu)
        return;
    while (!d->started && qatomic_read(&d->executing))
        qemu_cond_wait_bql(&d->ready_cond);
}

int64_t tcg_device_cpu_get_access_ns(void) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    TCGDeviceCPU *d = current_cpu ? current_cpu->device_cpu : NULL;

    if (!d)
        return now;

    device_cpu_update_cycles(d);
    QEMU_LOCK_GUARD(&d->clock_lock);
    int64_t behind = device_cpu_clock_cycles_locked(d, now) - d->cycles;
    return behind > 0 ? now - device_cpu_cycles_to_ns(behind, d->period) : now;
}
