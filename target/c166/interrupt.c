/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "accel/tcg/cpu-ldst.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/helper-proto.h"
#include "exec/log.h"
#include "exec/translation-block.h"
#include "qemu/main-loop.h"

#define TFR_CLASS_A (C166_TFR_NMI | C166_TFR_STKOF | C166_TFR_STKUF)
#define TFR_CLASS_B (C166_TFR_UNDOPC | C166_TFR_PRTFLT | C166_TFR_ILLOPA | C166_TFR_ILLINA | C166_TFR_ILLBUS)

/*
 * The instructions that run before an interrupt, measured with simple instructions in the local memory of a C166S.
 * After a lower ILVL the arbitration phase adds up to two of them, or takes one away after RETI.
 */
#define IRQ_ENABLE_DELAY 4
#define IRQ_LEVEL_DELAY 2
#define RETI_ENABLE_DELAY 3
#define RETI_LEVEL_DELAY 2
#define IRQ_ACCEPTED_DELAY 1

/* The core injects a TRAP for a service and a MOV for a PEC transfer. */
#define SERVICE_ENTRY_CYCLES 4
#define PEC_TRANSFER_CYCLES 2

static enum C166TrapClass active_trap_class(const CPUC166State *env) {
    for (enum C166TrapClass class = C166_TRAP_CLASS_DEBUG; class > C166_TRAP_CLASS_NONE; class--) {
        if (env->class_nesting[class])
            return class;
    }
    return C166_TRAP_CLASS_NONE;
}

/* Only a class B trap ends an ATOMIC or EXT sequence. */
static bool is_class_b_trap_waiting(const CPUC166State *env) {
    return (env->tfr & TFR_CLASS_B) && active_trap_class(env) < C166_TRAP_CLASS_B;
}

/* Returns the class of the trap to enter now. */
static enum C166TrapClass deliverable_trap_class(const CPUC166State *env) {
    enum C166TrapClass class = C166_TRAP_CLASS_NONE;

    if (env->tfr & C166_TFR_DEBTRAP) {
        class = C166_TRAP_CLASS_DEBUG;
    } else if (env->tfr & TFR_CLASS_A) {
        class = C166_TRAP_CLASS_A;
    } else if (env->tfr & TFR_CLASS_B) {
        class = C166_TRAP_CLASS_B;
    }
    return class > active_trap_class(env) ? class : C166_TRAP_CLASS_NONE;
}

static enum C166Vector trap_vector(const CPUC166State *env, enum C166TrapClass class) {
    if (class == C166_TRAP_CLASS_DEBUG)
        return C166_VECTOR_DEBUG;
    if (class == C166_TRAP_CLASS_B)
        return C166_VECTOR_CLASS_B;
    if (env->tfr & C166_TFR_NMI)
        return C166_VECTOR_NMI;
    return env->tfr & C166_TFR_STKOF ? C166_VECTOR_STACK_OVERFLOW : C166_VECTOR_STACK_UNDERFLOW;
}

static bool is_irq_allowed(const CPUC166State *env) {
    uint32_t core_level = (env->psw_control & C166_PSW_ILVL) >> C166_PSW_ILVL_SHIFT;

    return env->irq.is_pending && (env->psw_control & C166_PSW_IEN) && env->irq.level > core_level;
}

static bool is_irq_deliverable(const CPUC166State *env) {
    return !env->irq_delay && (env->accepted_irq.is_pending || is_irq_allowed(env));
}

/* Signals the execution loop when the core has to leave the instruction stream. */
void c166_update_interrupt(CPUC166State *env) {
    CPUState *cs = env_cpu(env);
    bool is_trap_waiting = env->delayed_tfr || deliverable_trap_class(env) != C166_TRAP_CLASS_NONE;
    bool has_request = env->is_psw_pending || is_trap_waiting || is_irq_deliverable(env);

    if (has_request && env->power_state != C166_POWER_OFF) {
        cpu_interrupt(cs, CPU_INTERRUPT_HARD);
    } else {
        cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD);
        if (env->power_state == C166_POWER_IDLE && env->irq.is_pending)
            qemu_cpu_kick(cs);
    }
}

static void delay_traps(CPUC166State *env, uint32_t insns) {
    env->trap_delay = insns;
    env->block_flags |= C166_TB_COUNTED;
}

static void delay_allowed_irq(CPUC166State *env, uint32_t insns) {
    if (!env->model->delays_allowed_irq || env->accepted_irq.is_pending || !is_irq_allowed(env))
        return;
    env->irq_delay = insns;
    env->block_flags |= C166_TB_COUNTED;
}

/* Starts a block of one instruction. */
void HELPER(count_delays)(CPUC166State *env) {
    BQL_LOCK_GUARD();
    if (env->trap_delay)
        env->trap_delay--;
    if (env->irq_delay) {
        env->irq_delay--;
        if (env->irq_delay == IRQ_ACCEPTED_DELAY && is_irq_allowed(env))
            env->accepted_irq = env->irq;
    }
    if (!env->trap_delay && !env->irq_delay)
        env->block_flags &= ~C166_TB_COUNTED;
    c166_update_interrupt(env);
}

/* Software replaces the flags in TFR. */
void c166_request_traps(CPUC166State *env, uint32_t tfr) {
    env->tfr = tfr;
    if (env->model->delays_requested_trap && deliverable_trap_class(env) != C166_TRAP_CLASS_NONE) {
        delay_traps(env, 2);
    } else if (!env->delayed_tfr) {
        env->trap_delay = 0;
    }
    c166_update_interrupt(env);
}

void c166_write_psw(CPUC166State *env, uint32_t value) {
    bool was_allowed = is_irq_allowed(env);
    bool was_enabled = env->psw_control & C166_PSW_IEN;

    c166_set_psw(env, value);
    if (!was_allowed)
        delay_allowed_irq(env, was_enabled ? IRQ_LEVEL_DELAY : IRQ_ENABLE_DELAY);
    c166_update_interrupt(env);
}

void c166_cpu_set_irq_request(C166CPU *cpu, const C166IrqRequest *request) {
    cpu->env.irq = *request;
    c166_update_interrupt(&cpu->env);
}

void c166_cpu_write_irq_request(C166CPU *cpu, const C166IrqRequest *request) {
    CPUC166State *env = &cpu->env;
    bool was_allowed = is_irq_allowed(env);

    env->irq = *request;
    if (!was_allowed)
        delay_allowed_irq(env, IRQ_ENABLE_DELAY);
    c166_update_interrupt(env);
}

static void push_word(CPUC166State *env, uint32_t value, uintptr_t ra) {
    uint32_t sp = c166_make_stack_pointer(env->sp - 2);

    cpu_stw_le_mmuidx_ra(env, env->stack_base | (sp & env->stack_mask), value, MMU_DATA_IDX, ra);
    env->sp = sp;
}

static uint32_t pop_word(CPUC166State *env, uintptr_t ra) {
    uint32_t value = cpu_lduw_le_mmuidx_ra(env, env->stack_base | (env->sp & env->stack_mask), MMU_DATA_IDX, ra);

    env->sp = c166_make_stack_pointer(env->sp + 2);
    return value;
}

static uint32_t vector_address(const CPUC166State *env, uint32_t vector) {
    uint32_t scale = (env->cpucon1 & C166_CPUCON1_VECSC) >> C166_CPUCON1_VECSC_SHIFT;

    return (vector * 4) << scale;
}

static void enter_service(CPUC166State *env, uint32_t vector, uint32_t return_pc, uintptr_t ra) {
    push_word(env, c166_get_psw(env), ra);
    if (!(env->block_flags & C166_TB_UNSEGMENTED))
        push_word(env, (env->block_flags & C166_TB_CROSSED) ? env->csp : return_pc >> 16, ra);
    push_word(env, return_pc & 0xFFFF, ra);

    env->nesting++;
    env->pc = vector_address(env, vector);
    env->csp = 0;
    env->block_flags &= ~(C166_TB_CROSSED | C166_TB_PIPELINE);
    env->power_state = C166_POWER_RUN;
    if (env->sp < env->stkov)
        env->tfr |= C166_TFR_STKOF;
}

static void set_service_psw(CPUC166State *env, uint32_t level, uint32_t bank) {
    uint32_t control = env->psw_control & ~(C166_PSW_ILVL | C166_PSW_BANK | C166_PSW_MULIP);

    control |= level << C166_PSW_ILVL_SHIFT;
    control |= bank << C166_PSW_BANK_SHIFT;
    if (env->is_muldiv_active)
        control |= C166_PSW_MULIP;
    env->is_muldiv_active = false;
    c166_set_psw(env, control | (c166_get_psw(env) & C166_PSW_FLAGS));
}

static void count_cycles(CPUC166State *env, uint32_t cycles) {
    CPUState *cs = env_cpu(env);

    if (env->model->has_state_times && tcg_cflags_has(cs, CF_COUNT_CYCLES))
        cs->neg.cycle_count += cycles;
}

static void enter_trap(CPUC166State *env, enum C166TrapClass class) {
    uint32_t vector = trap_vector(env, class);

    qemu_log_mask(CPU_LOG_INT, "c166: trap %u at %06x, TFR=%04x\n", vector, env->pc, env->tfr);
    count_cycles(env, SERVICE_ENTRY_CYCLES);
    enter_service(env, vector, env->pc, 0);
    env->ext_state = 0;
    env->accepted_irq.is_pending = false;
    env->class_nesting[class] = env->nesting;
    set_service_psw(env, 15, 0);
}

static void enter_irq(CPUC166State *env, const C166IrqRequest *irq) {
    C166IrqController *controller = env_archcpu(env)->irq_controller;

    qemu_log_mask(CPU_LOG_INT, "c166: interrupt %u at %06x, level %u\n", irq->vector, env->pc, irq->level);
    count_cycles(env, SERVICE_ENTRY_CYCLES);
    enter_service(env, irq->vector, env->pc, 0);
    env->ext_state = 0;
    set_service_psw(env, irq->level, irq->bank);
    C166_IRQ_CONTROLLER_GET_CLASS(controller)->acknowledge(controller, irq);
}

static void execute_pec_transfer(CPUC166State *env, const C166IrqRequest *irq) {
    C166IrqController *controller = env_archcpu(env)->irq_controller;

    count_cycles(env, PEC_TRANSFER_CYCLES);
    if (!C166_IRQ_CONTROLLER_GET_CLASS(controller)->transfer(controller, irq))
        env->tfr |= C166_TFR_ILLOPA;
}

static void accept_requests(CPUC166State *env) {
    while (true) {
        enum C166TrapClass class = deliverable_trap_class(env);

        if (class != C166_TRAP_CLASS_NONE) {
            enter_trap(env, class);
            continue;
        }
        if (!is_irq_deliverable(env))
            break;

        C166IrqRequest irq = env->accepted_irq.is_pending ? env->accepted_irq : env->irq;
        env->accepted_irq.is_pending = false;
        if (irq.is_pec) {
            execute_pec_transfer(env, &irq);
        } else {
            enter_irq(env, &irq);
        }
    }
    c166_update_interrupt(env);
}

/* Runs the given number of instructions before the next look at the requests. */
static void postpone_requests(CPUState *cs, uint32_t insns) {
    if (!cpu_single_stepping(cs))
        cs->cflags_next_tb = cs->tcg_cflags | CF_NO_GOTO_TB | CF_NO_GOTO_PTR | insns;
}

bool c166_cpu_exec_interrupt(CPUState *cs, int interrupt_request) {
    CPUC166State *env = cpu_env(cs);
    uint32_t locked_insns = env->ext_state & C166_EXT_COUNT;

    if (!(interrupt_request & CPU_INTERRUPT_HARD))
        return false;
    c166_commit_pending_psw(env);

    if (env->trap_delay)
        return false;
    if (locked_insns && !(env->block_flags & C166_TB_UNLOCKED) && !is_class_b_trap_waiting(env)) {
        postpone_requests(cs, locked_insns);
        return false;
    }
    env->tfr |= env->delayed_tfr;
    env->delayed_tfr = 0;
    accept_requests(env);
    return true;
}

void c166_cpu_do_interrupt(CPUState *cs) {
    c166_commit_pending_psw(cpu_env(cs));
    accept_requests(cpu_env(cs));
    cs->exception_index = -1;
}

/*
 * The trap is entered with return_pc on the stack. When a trap of the same or a
 * higher class is in service, only the flag is set and execution goes on.
 */
static G_NORETURN void raise_class_b(CPUC166State *env, uint32_t flag, uint32_t return_pc, uint32_t next_pc) {
    CPUState *cs = env_cpu(env);

    env->tfr |= flag;
    env->ext_state = 0;
    env->pc = deliverable_trap_class(env) != C166_TRAP_CLASS_NONE ? return_pc : next_pc;
    cs->exception_index = C166_EXCP_TRAP;
    cpu_loop_exit(cs);
}

static uint32_t next_insn_pc(const CPUC166State *env) {
    return c166_advance_pc(env->model, env->pc, env->insn_length);
}

/* An odd word address is reported after the instruction, the other faults before it. */
void HELPER(raise_class_b)(CPUC166State *env, uint32_t flag) {
    cpu_restore_state(env_cpu(env), GETPC());
    raise_class_b(env, flag, flag == C166_TFR_ILLOPA ? next_insn_pc(env) : env->pc, next_insn_pc(env));
}

void HELPER(check_odd_word)(CPUC166State *env) {
    if (!env->is_operand_illegal)
        return;
    cpu_restore_state(env_cpu(env), GETPC());
    raise_class_b(env, C166_TFR_ILLOPA, next_insn_pc(env), next_insn_pc(env));
}

void HELPER(illegal_jump)(CPUC166State *env, uint32_t target) {
    cpu_restore_state(env_cpu(env), GETPC());
    raise_class_b(env, C166_TFR_ILLINA, target, target & ~1);
}

void c166_cpu_do_unaligned_access(
    CPUState *cs,
    vaddr _addr,
    MMUAccessType _access_type,
    int _mmu_idx,
    uintptr_t retaddr
) {
    CPUC166State *env = cpu_env(cs);

    cpu_restore_state(cs, retaddr);
    if (env->model->completes_odd_words) {
        env->block_flags |= C166_TB_ODD_WORD;
        cs->cflags_next_tb = cs->tcg_cflags | CF_NOIRQ | 1;
        cpu_loop_exit_noexc(cs);
    }
    raise_class_b(env, C166_TFR_ILLOPA, next_insn_pc(env), next_insn_pc(env));
}

/* Generated code has stored the state after the instruction. */
void HELPER(raise_stack_trap)(CPUC166State *env, uint32_t flags) {
    CPUState *cs = env_cpu(env);
    uint32_t pc = env->pc;
    uint32_t ext_state = env->ext_state;
    uint32_t block_flags = env->block_flags;

    cpu_restore_state(cs, GETPC());
    env->block_flags = block_flags;
    env->pc = pc;
    if (!(env->block_flags & C166_TB_CROSSED))
        env->csp = pc >> 16;
    env->ext_state = ext_state;
    env->tfr |= flags;
    if (pc & 1)
        raise_class_b(env, C166_TFR_ILLINA, pc, pc & ~1);
    bql_lock();
    c166_update_interrupt(env);
    bql_unlock();
    cpu_loop_exit(cs);
}

/* An explicit SP change does not trap at once. */
void HELPER(check_sp_change)(CPUC166State *env) {
    uint32_t flags = 0;

    if (env->sp < env->stkov)
        flags |= C166_TFR_STKOF;
    if (env->sp > env->stkun)
        flags |= C166_TFR_STKUF;
    if (!flags)
        return;

    BQL_LOCK_GUARD();
    env->delayed_tfr |= flags;
    delay_traps(env, env->model->delays_sp_trap ? 2 : 1);
    c166_update_interrupt(env);
}

void HELPER(trap)(CPUC166State *env, uint32_t vector, uint32_t return_pc) {
    enter_service(env, vector, return_pc, GETPC());

    BQL_LOCK_GUARD();
    c166_update_interrupt(env);
}

void HELPER(reti)(CPUC166State *env) {
    uintptr_t ra = GETPC();
    uint32_t ip = pop_word(env, ra);
    uint32_t segment = (env->block_flags & C166_TB_UNSEGMENTED) ? 0 : pop_word(env, ra);
    uint32_t psw = pop_word(env, ra);
    bool was_enabled = env->psw_control & C166_PSW_IEN;
    /* The service of a stack trap leaves SP beyond the limit. */
    bool is_stack_checked = env->class_nesting[C166_TRAP_CLASS_A] != env->nesting || !env->nesting;

    for (int i = 0; i < ARRAY_SIZE(env->class_nesting); i++) {
        if (env->class_nesting[i] == env->nesting)
            env->class_nesting[i] = 0;
    }
    if (env->nesting)
        env->nesting--;

    env->pc = c166_make_pc(segment, ip);
    env->csp = segment & 0xFF;
    env->block_flags &= ~C166_TB_CROSSED;
    env->is_muldiv_active = (env->psw_control & C166_PSW_MULIP) && (env->mdc & C166_MDC_STEPS);
    c166_set_psw(env, psw);
    delay_allowed_irq(env, was_enabled ? RETI_LEVEL_DELAY : RETI_ENABLE_DELAY);
    if (ip & 1)
        raise_class_b(env, C166_TFR_ILLINA, env->pc, env->pc & ~1);
    if (is_stack_checked && env->sp > env->stkun)
        env->tfr |= C166_TFR_STKUF;

    BQL_LOCK_GUARD();
    c166_update_interrupt(env);
}
