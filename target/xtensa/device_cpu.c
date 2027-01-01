/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/main-loop.h"
#include "accel/tcg/cpu-loop.h"
#include "accel/tcg/device-cpu.h"
#include "cpu.h"
#include "device_cpu.h"

/* Elapsed cycles of a timer are 32 bits wide, so all timers restart at least this often. */
#define TIMER_RESTART_CYCLES (1U << 30)

/* CCOMPARE equal to CCOUNT is a match after a full turn of the counter. */
static uint64_t get_timer_cycles(const CPUXtensaState *env, unsigned timer) {
    uint32_t start_ccount = env->ccompare[timer].start_cycle + env->ccount_base;

    return (uint64_t) (env->sregs[CCOMPARE + timer] - start_ccount - 1) + 1;
}

static uint64_t get_timer_cycles_left(CPUXtensaState *env, unsigned timer) {
    uint32_t elapsed = env_cpu(env)->neg.cycle_count - env->ccompare[timer].start_cycle;
    uint64_t cycles = get_timer_cycles(env, timer);

    return cycles > elapsed ? cycles - elapsed : 0;
}

static void restart_timers(CPUXtensaState *env) {
    for (unsigned i = 0; i < env->config->nccompare; i++)
        env->ccompare[i].start_cycle = env_cpu(env)->neg.cycle_count;
}

/* The events of the running budget were computed for the old timer values. */
static void end_budget(CPUState *cs) {
    cs->neg.cycle_limit = cs->neg.cycle_count;
}

void xtensa_device_cpu_update_ccount(CPUXtensaState *env) {
    env->sregs[CCOUNT] = env_cpu(env)->neg.cycle_count + env->ccount_base;
}

void xtensa_device_cpu_write_ccount(CPUXtensaState *env, uint32_t value) {
    CPUState *cs = env_cpu(env);

    env->ccount_base = value - cs->neg.cycle_count;
    env->sregs[CCOUNT] = value;
    restart_timers(env);
    end_budget(cs);
}

void xtensa_device_cpu_update_ccompare(CPUXtensaState *env, unsigned timer) {
    CPUState *cs = env_cpu(env);

    env->ccompare[timer].start_cycle = cs->neg.cycle_count;
    end_budget(cs);

    BQL_LOCK_GUARD();
    qatomic_and(&env->sregs[INTSET], ~(1u << env->config->timerint[timer]));
    check_interrupts(env);
}

static uint32_t get_cycles_to_event(CPUState *cs) {
    CPUXtensaState *env = cpu_env(cs);
    uint32_t cycles = TIMER_RESTART_CYCLES;

    for (unsigned i = 0; i < env->config->nccompare; i++) {
        uint32_t elapsed = cs->neg.cycle_count - env->ccompare[i].start_cycle;
        uint32_t restart_cycles = elapsed < TIMER_RESTART_CYCLES ? TIMER_RESTART_CYCLES - elapsed : 0;

        cycles = MIN(cycles, MIN(restart_cycles, get_timer_cycles_left(env, i)));
    }
    return cycles;
}

static void run_events(CPUState *cs) {
    CPUXtensaState *env = cpu_env(cs);
    uint32_t raised = 0;

    for (unsigned i = 0; i < env->config->nccompare; i++) {
        if (!get_timer_cycles_left(env, i))
            raised |= 1u << env->config->timerint[i];
    }
    restart_timers(env);

    if (raised) {
        BQL_LOCK_GUARD();
        qatomic_or(&env->sregs[INTSET], raised);
        check_interrupts(env);
    }
}

void xtensa_device_cpu_setup(CPUState *cs, const XtensaDeviceCPUOps *ops,
                             void *opaque) {
    XtensaCPU *cpu = XTENSA_CPU(cs);

    cpu->device_ops = ops;
    cpu->device_opaque = opaque;
}

void xtensa_device_cpu_set_access_cycles(CPUState *cs, uint32_t cycles) {
    const uint64_t *insn_data = qemu_cpu_is_self(cs) ? cpu_get_io_insn_data(cs) : NULL;

    if (insn_data)
        cs->neg.cycle_count += cycles - (uint32_t) insn_data[XTENSA_INSN_START_ACCESS_CYCLES];
}

const TCGDeviceCPUOps xtensa_device_cpu_ops = {
    .get_cycles_to_event = get_cycles_to_event,
    .run_events = run_events,
};
