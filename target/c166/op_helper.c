/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "accel/tcg/cpu-ldst.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/helper-proto.h"
#include "qemu/main-loop.h"

#define MUL_STEPS 5
#define DIV_STEPS 10

/* The order of the result flags in MDC. */
#define MDC_FLAG_N (1 << C166_MDC_FLAGS_SHIFT)
#define MDC_FLAG_Z (2 << C166_MDC_FLAGS_SHIFT)
#define MDC_FLAG_V (4 << C166_MDC_FLAGS_SHIFT)

uint32_t HELPER(read_csfr)(CPUC166State *env, uint32_t reg) {
    return c166_read_csfr(env, reg);
}

void HELPER(write_csfr)(CPUC166State *env, uint32_t reg, uint32_t value) {
    BQL_LOCK_GUARD();
    c166_write_csfr(env, reg, value);
}

static void set_muldiv_flags(CPUC166State *env, uint32_t negative, uint32_t zero, bool is_overflow) {
    env->mdc |= C166_MDC_MDRIU;
    env->cc_n = negative;
    env->cc_z = zero;
    env->cc_v = is_overflow << 15;
    env->cc_c = 0;
    env->cc_e = 1;
}

static void set_product(CPUC166State *env, uint32_t product, bool is_overflow) {
    env->mdl = product & 0xFFFF;
    env->mdh = product >> 16;
    set_muldiv_flags(env, env->mdh, product, is_overflow);
}

static void multiply_signed(CPUC166State *env, int16_t a, int16_t b) {
    int32_t product = a * b;

    set_product(env, product, product != (int16_t) product);
}

static void multiply_unsigned(CPUC166State *env, uint32_t a, uint32_t b) {
    uint32_t product = a * b;

    set_product(env, product, product > 0xFFFF);
}

static void set_quotient(CPUC166State *env, uint32_t quotient, uint32_t remainder, bool is_overflow) {
    env->mdl = quotient & 0xFFFF;
    env->mdh = remainder & 0xFFFF;
    set_muldiv_flags(env, env->mdl, env->mdl, is_overflow);
}

/* A division that fails leaves MD unchanged and sets only V. */
static void set_division_error(CPUC166State *env) {
    set_muldiv_flags(env, 0, 1, true);
}

static void divide_signed(CPUC166State *env, int64_t dividend, int16_t divisor) {
    if (divisor == 0 || dividend / divisor != (int16_t) (dividend / divisor)) {
        set_division_error(env);
    } else {
        set_quotient(env, dividend / divisor, dividend % divisor, false);
    }
}

static void divide_unsigned(CPUC166State *env, uint32_t dividend, uint32_t divisor) {
    if (divisor == 0 || dividend / divisor > 0xFFFF) {
        set_division_error(env);
    } else {
        set_quotient(env, dividend / divisor, dividend % divisor, false);
    }
}

/* The quotient of 0x8000 / -1 wraps to 0x8000. */
static void divide_signed_word(CPUC166State *env, int16_t dividend, int16_t divisor) {
    bool stores_invalid = env->model->stores_invalid_quotient;

    if (divisor != 0) {
        int quotient = dividend / divisor;
        set_quotient(env, quotient, dividend % divisor, stores_invalid && quotient > INT16_MAX);
    } else if (stores_invalid) {
        set_quotient(env, dividend < 0 ? 1 : -1, dividend, true);
    } else {
        set_division_error(env);
    }
}

static void divide_unsigned_word(CPUC166State *env, uint32_t dividend, uint32_t divisor) {
    if (divisor == 0 && env->model->stores_invalid_quotient) {
        set_quotient(env, 0xFFFF, dividend, true);
    } else {
        divide_unsigned(env, dividend, divisor);
    }
}

static void execute_muldiv(CPUC166State *env, enum C166MuldivOp op, uint32_t a, uint32_t b) {
    uint32_t md = deposit32(env->mdl, 16, 16, env->mdh);

    switch (op) {
        case C166_MUL:
            multiply_signed(env, a, b);
            break;
        case C166_MULU:
            multiply_unsigned(env, a, b);
            break;
        case C166_DIV:
            divide_signed_word(env, env->mdl, a);
            break;
        case C166_DIVU:
            divide_unsigned_word(env, env->mdl, a);
            break;
        case C166_DIVL:
            divide_signed(env, (int32_t) md, a);
            break;
        case C166_DIVLU:
            divide_unsigned(env, md, a);
            break;
    }
}

void HELPER(muldiv)(CPUC166State *env, uint32_t op, uint32_t a, uint32_t b) {
    execute_muldiv(env, op, a, b);
}

/* MD receives the result at once, MDC keeps the flags until the last step. */
static void start_muldiv(CPUC166State *env, enum C166MuldivOp op, uint32_t a, uint32_t b) {
    uint32_t old_flags = c166_get_psw(env);

    execute_muldiv(env, op, a, b);
    uint32_t flags = c166_get_psw(env);
    c166_set_psw_flags(env, old_flags);

    env->mdc = C166_MDC_MDRIU | (op == C166_MUL || op == C166_MULU ? MUL_STEPS : DIV_STEPS);
    env->mdc |= flags & C166_PSW_N ? MDC_FLAG_N : 0;
    env->mdc |= flags & C166_PSW_Z ? MDC_FLAG_Z : 0;
    env->mdc |= flags & C166_PSW_V ? MDC_FLAG_V : 0;
}

static void finish_muldiv(CPUC166State *env) {
    uint32_t flags = 0;

    flags |= env->mdc & MDC_FLAG_N ? C166_PSW_N : 0;
    flags |= env->mdc & MDC_FLAG_Z ? C166_PSW_Z : 0;
    flags |= env->mdc & MDC_FLAG_V ? C166_PSW_V : 0;
    c166_set_psw_flags(env, flags);
    env->mdc = C166_MDC_MDRIU;
}

/*
 * Executes one step of an interruptible multiply or divide. After RETI the
 * instruction runs again and continues with the steps left in MDC. Returns
 * true on the last step.
 */
uint32_t HELPER(muldiv_step)(CPUC166State *env, uint32_t op, uint32_t a, uint32_t b) {
    if (!env->is_muldiv_active || !(env->mdc & C166_MDC_STEPS))
        start_muldiv(env, op, a, b);

    env->mdc--;
    env->is_muldiv_active = env->mdc & C166_MDC_STEPS;
    if (!env->is_muldiv_active)
        finish_muldiv(env);
    return !env->is_muldiv_active;
}

static bool is_sfr(uint32_t addr) {
    return (addr >= C166_ESFR_BASE && addr < C166_ESFR_BASE + C166_SFR_AREA_SIZE) ||
        (addr >= C166_SFR_BASE && addr < C166_SFR_BASE + C166_SFR_AREA_SIZE);
}

/* The internal memory transfers the whole word of an odd address, the external bus only its high byte. */
static bool is_internal(uint32_t addr) {
    return is_sfr(addr) || (addr >= C166_IRAM_BASE && addr < C166_IRAM_END);
}

/* An odd address returns the high byte of the word in the low byte. An SFR does not report it. */
uint32_t HELPER(load_word)(CPUC166State *env, uint32_t addr) {
    if (!(addr & 1))
        return cpu_lduw_le_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());

    env->is_operand_illegal |= !is_sfr(addr);
    return cpu_ldub_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());
}

/* A direct odd address returns the bytes in their places, on the external bus the low byte is the next opcode. */
uint32_t HELPER(load_direct_word)(CPUC166State *env, uint32_t addr, uint32_t next_pc) {
    if (!(addr & 1))
        return cpu_lduw_le_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());

    env->is_operand_illegal |= !is_sfr(addr);
    if (is_internal(addr))
        return cpu_lduw_le_mmuidx_ra(env, addr & ~1, MMU_DATA_IDX, GETPC());

    uint32_t opcode = cpu_ldb_code_mmu(env, next_pc, make_memop_idx(MO_UB, MMU_CODE_IDX), GETPC());
    return (cpu_ldub_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC()) << 8) | opcode;
}

void HELPER(store_word)(CPUC166State *env, uint32_t addr, uint32_t value) {
    env->is_operand_illegal |= addr & 1;
    if ((addr & 1) && !is_internal(addr)) {
        cpu_stb_mmuidx_ra(env, addr, value >> 8, MMU_DATA_IDX, GETPC());
    } else {
        cpu_stw_le_mmuidx_ra(env, addr & ~1, value, MMU_DATA_IDX, GETPC());
    }
}

static G_NORETURN void halt(CPUState *cs) {
    cs->halted = 1;
    cs->exception_index = EXCP_HLT;
    cpu_loop_exit(cs);
}

void HELPER(idle)(CPUC166State *env, uint32_t next_pc) {
    env->pc = next_pc;
    env->power_state = C166_POWER_IDLE;
    halt(env_cpu(env));
}

/* A PEC transfer wakes the core only for its own duration. */
void HELPER(idle_wait)(CPUC166State *env) {
    CPUState *cs = env_cpu(env);

    if (!env->irq.is_pending)
        halt(cs);
    env->power_state = C166_POWER_RUN;
    cpu_loop_exit(cs);
}

void HELPER(pwrdn)(CPUC166State *env, uint32_t next_pc) {
    CPUState *cs = env_cpu(env);
    C166CPU *cpu = env_archcpu(env);

    if (!cpu->has_power_down || !cpu->is_nmi_active)
        return;

    env->pc = next_pc;
    env->ext_state = 0;
    env->power_state = C166_POWER_OFF;
    bql_lock();
    qemu_irq_raise(cpu->power_down);
    bql_unlock();
    halt(cs);
}

void HELPER(diswdt)(CPUC166State *env) {
    BQL_LOCK_GUARD();
    qemu_irq_pulse(env_archcpu(env)->watchdog_disable);
}

void HELPER(srvwdt)(CPUC166State *env) {
    BQL_LOCK_GUARD();
    qemu_irq_pulse(env_archcpu(env)->watchdog_service);
}

void HELPER(einit)(CPUC166State *env) {
    BQL_LOCK_GUARD();
    env->is_config_locked = true;
    qemu_irq_pulse(env_archcpu(env)->init_end);
}

void HELPER(srst)(CPUC166State *env) {
    BQL_LOCK_GUARD();
    qemu_irq_pulse(env_archcpu(env)->software_reset);
}
