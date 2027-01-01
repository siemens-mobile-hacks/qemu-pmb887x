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

/*
 * The core divides in 16 steps and keeps only the low half of the remainder,
 * so a quotient that is too long leaves the result of diverged steps.
 */
static void overflow_unsigned_division(CPUC166State *env, uint32_t dividend, uint32_t divisor) {
    uint32_t quotient = 0;
    uint32_t remainder = (dividend >> 16) - divisor;

    for (int bit = 15; bit >= 0; bit--) {
        uint32_t partial = ((remainder & 0xFFFF) << 1) | extract32(dividend, bit, 1);
        bool is_subtracted = partial >= divisor;
        quotient = (quotient << 1) | is_subtracted;
        remainder = is_subtracted ? partial - divisor : partial;
    }

    if (quotient == 0) {
        quotient = 0xFFFF;
        remainder += divisor;
    } else if ((remainder & 0xFFFF) == 0) {
        quotient = 0xFFFF;
        remainder = divisor;
    }
    set_quotient(env, quotient, remainder, true);
    env->cc_n = 0x8000;
}

/* The steps add or subtract the divisor by the signs, and the last correction expects a remainder below the divisor. */
static void overflow_signed_division(CPUC166State *env, uint32_t dividend, int16_t divisor) {
    bool is_negative = dividend >> 31;
    int step = divisor < 0 ? -1 : 1;
    uint32_t low = dividend & 0xFFFF;
    uint32_t quotient = 0;
    int remainder = (int32_t) dividend >> 16;

    for (int bit = 15; bit >= 0; bit--) {
        bool is_subtracted = (remainder < 0) == (divisor < 0);
        int partial = remainder * 2 + extract32(dividend, bit, 1) + (is_subtracted ? -divisor : divisor);
        quotient = (quotient << 1) | is_subtracted;
        remainder = (partial & 0xFFFF) - (partial < 0 ? 0x10000 : 0);
    }
    quotient = (2 * quotient - 0xFFFF) & 0xFFFF;

    bool is_divisor = (remainder & 0xFFFF) == (divisor & 0xFFFF);
    bool is_opposite = (remainder & 0xFFFF) == (-divisor & 0xFFFF);

    if (divisor == 0) {
        if (low == (is_negative ? 0 : 0xFFFF))
            quotient = 0;
    } else if (is_negative ? remainder > 0 : remainder < 0) {
        quotient += is_negative ? step : -step;
        remainder += is_negative ? -abs(divisor) : abs(divisor);
    } else if (divisor < 0) {
        if (is_divisor) {
            quotient += is_negative ? 1 : -1;
            remainder = 0;
        } else if (is_negative && is_opposite) {
            quotient++;
        }
    } else if (!is_negative) {
        if (quotient == 0xFFFF && low != 0xFFFF)
            quotient = 0;
    } else if (remainder != 0 && (is_divisor || is_opposite)) {
        quotient--;
        remainder = 0;
    } else if (remainder != 0 && quotient == 1) {
        quotient = 0;
    }

    bool is_lost_overflow = dividend == 0xFFFF0000 && abs(divisor) == 1;
    set_quotient(env, quotient & 0xFFFF, remainder, !is_lost_overflow);
}

static void divide_signed(CPUC166State *env, int32_t dividend, int16_t divisor) {
    int64_t quotient = divisor != 0 ? (int64_t) dividend / divisor : 0;

    if (divisor != 0 && quotient == (int16_t) quotient) {
        set_quotient(env, quotient, (int64_t) dividend % divisor, false);
    } else if (env->model->stores_invalid_quotient) {
        overflow_signed_division(env, dividend, divisor);
    } else {
        set_division_error(env);
    }
}

static void divide_unsigned(CPUC166State *env, uint32_t dividend, uint32_t divisor) {
    if (divisor != 0 && dividend / divisor <= 0xFFFF) {
        set_quotient(env, dividend / divisor, dividend % divisor, false);
    } else if (env->model->stores_invalid_quotient) {
        overflow_unsigned_division(env, dividend, divisor);
    } else {
        set_division_error(env);
    }
}

/* The quotient of 0x8000 / -1 wraps to 0x8000. */
static void divide_signed_word(CPUC166State *env, int16_t dividend, int16_t divisor) {
    if (dividend == INT16_MIN && divisor == -1) {
        set_quotient(env, 0x8000, 0, env->model->stores_invalid_quotient);
    } else {
        divide_signed(env, dividend, divisor);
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
            divide_unsigned(env, env->mdl, a);
            break;
        case C166_DIVL:
            divide_signed(env, md, a);
            break;
        case C166_DIVLU:
            divide_unsigned(env, md, a);
            break;
    }
}

void HELPER(muldiv)(CPUC166State *env, uint32_t op, uint32_t a, uint32_t b) {
    execute_muldiv(env, op, a, b);
}

/*
 * The multiplier is recoded into signed digits from its lowest bit up. After a
 * write of CP the lowest old_bits bits still come from the old bank. With 8 old
 * bits the first digit of 2 bits also multiplies the old multiplicand. Z tells only
 * whether an operand of the new bank is zero.
 * The operands hold the multiplicand in the low half and the multiplier in the high half.
 */
void HELPER(multiply_two_banks)(
    CPUC166State *env,
    uint32_t is_signed,
    uint32_t old_bits,
    uint32_t old,
    uint32_t new
) {
    int64_t old_multiplicand = is_signed ? sextract32(old, 0, 16) : (int64_t) extract32(old, 0, 16);
    int64_t multiplicand = is_signed ? sextract32(new, 0, 16) : (int64_t) extract32(new, 0, 16);
    int64_t multiplier = is_signed ? sextract32(new, 16, 16) : (int64_t) extract32(new, 16, 16);
    int64_t first_digit = old_bits == 8 ? sextract32(old, 16, 2) : 0;
    bool is_zero = !multiplicand || !multiplier;

    multiplier += sextract32(old, 16, old_bits) - sextract32(new, 16, old_bits);

    int64_t product = multiplicand * (multiplier - first_digit) + old_multiplicand * first_digit;
    set_product(env, product, is_signed ? product != (int16_t) product : (uint32_t) product > 0xFFFF);
    env->cc_z = !is_zero;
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

/* An odd address returns the high byte of the word in the low byte. An SFR does not report it. */
uint32_t HELPER(load_word)(CPUC166State *env, uint32_t addr) {
    if (!(addr & 1))
        return cpu_lduw_le_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());

    env->is_operand_illegal |= !c166_is_sfr(addr);
    return cpu_ldub_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());
}

/*
 * A direct odd address returns the bytes in their places. On the external bus the low byte is the next opcode, in the
 * RAM on the X-Bus it is zero.
 */
uint32_t HELPER(load_direct_word)(CPUC166State *env, uint32_t addr, uint32_t next_pc) {
    const C166CPU *cpu = env_archcpu(env);

    if (!(addr & 1))
        return cpu_lduw_le_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC());

    env->is_operand_illegal |= !c166_is_sfr(addr);
    if (c166_cpu_is_internal(cpu, addr))
        return cpu_lduw_le_mmuidx_ra(env, addr & ~1, MMU_DATA_IDX, GETPC());

    uint32_t high_byte = cpu_ldub_mmuidx_ra(env, addr, MMU_DATA_IDX, GETPC()) << 8;
    if (c166_cpu_is_xbus_ram(cpu, addr))
        return high_byte;
    return high_byte | cpu_ldb_code_mmu(env, next_pc, make_memop_idx(MO_UB, MMU_CODE_IDX), GETPC());
}

void HELPER(store_word)(CPUC166State *env, uint32_t addr, uint32_t value) {
    const C166CPU *cpu = env_archcpu(env);

    env->is_operand_illegal |= addr & 1;
    if ((addr & 1) && !c166_cpu_is_internal(cpu, addr) && !c166_cpu_is_xbus_ram(cpu, addr)) {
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
