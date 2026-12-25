/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/helper-proto.h"

#include "hifi.h"

/* The semantics follow measurements on a T1050 media core; the names follow what an instruction does. */

#define TREE_BRANCH_LIMIT 0x100
#define TREE_LINK_MASK 0x3FFF
#define BIT_ADDRESS_MASK 0x7FF
#define CODE_BIT_ADDRESS_MASK 0xFFFF
#define BIT_WORD_BYTES 4
#define BITS_LEFT_MASK 0x3F
#define DIVISOR_BITS 24
#define ACC_LOW_BITS 24
#define GUARD_BITS 8
#define SHIFT_LEFT_MAX 31
#define SHIFT_RIGHT_MAX 32
#define NARROW_ACC_BITS 34

/* Bits 4:3 of the immediate of a multiplication; the other codes add. */
enum MacMode {
    MAC_REPLACE = 0,
    MAC_SUBTRACT = 2,
};

typedef struct MacOperands {
    uint8_t x;
    uint8_t y;
} MacOperands;

typedef struct AddOperands {
    uint8_t a;
    uint8_t b;
    uint8_t target;
    bool is_pair;
} AddOperands;

static const MacOperands mac_operands[HIFI_LSCI_MAC_LAST + 1] = {
    { HIFI_D0_H, HIFI_C0_H }, { HIFI_D0_L, HIFI_C0_L }, { HIFI_D1_H, HIFI_C1_H }, { HIFI_D1_L, HIFI_C1_L },
    { HIFI_D0_H, HIFI_C0_L }, { HIFI_D0_L, HIFI_C0_H }, { HIFI_D1_H, HIFI_C1_L }, { HIFI_D1_L, HIFI_C1_H },
    { HIFI_D0_H, HIFI_C1_L }, { HIFI_D0_L, HIFI_C1_H }, { HIFI_D1_H, HIFI_C0_L }, { HIFI_D1_L, HIFI_C0_H },
};

static const AddOperands add_operands[] = {
    { HIFI_D0_L, HIFI_C0_L, HIFI_C1_L, false },
    { HIFI_D0_H, HIFI_C0_H, HIFI_C1_H, false },
    { HIFI_D1_L, HIFI_C1_L, HIFI_C0_L, false },
    { HIFI_D1_H, HIFI_C1_H, HIFI_C0_H, false },
    { HIFI_D0_L, HIFI_C0_L, HIFI_C1_L, true },
    { HIFI_D1_L, HIFI_C1_L, HIFI_C0_L, true },
};

static bool fits_signed(int64_t value, uint32_t bits) {
    return sextract64(value, 0, bits) == value;
}

static int64_t get_limit(bool is_negative, uint32_t bits) {
    int64_t limit = 1LL << (bits - 1);

    return is_negative ? -limit : limit - 1;
}

static bool has_state(const CPUXtensaState *env, uint32_t flag) {
    return env->uregs[HIFI_STATE] & flag;
}

static uint32_t get_operand_bits(const CPUXtensaState *env) {
    return has_state(env, HIFI_STATE_24_BIT) ? 24 : 16;
}

static uint64_t get_acc(const CPUXtensaState *env) {
    return ((uint64_t) env->uregs[HIFI_ACC_H] << ACC_LOW_BITS) | env->uregs[HIFI_ACC_L];
}

static void set_acc(CPUXtensaState *env, int64_t value) {
    env->uregs[HIFI_ACC_L] = extract64(value, 0, ACC_LOW_BITS);
    env->uregs[HIFI_ACC_H] = value >> ACC_LOW_BITS;
}

static uint64_t get_pair(const CPUXtensaState *env, uint32_t low) {
    uint32_t bits = get_operand_bits(env);

    return ((uint64_t) env->uregs[low + 1] << bits) | extract32(env->uregs[low], 0, bits);
}

static void set_pair(CPUXtensaState *env, uint32_t low, int64_t value) {
    uint32_t bits = get_operand_bits(env);

    env->uregs[low] = extract64(value, 0, bits);
    env->uregs[low + 1] = value >> bits;
}

static void refill_bits(CPUXtensaState *env, uint32_t next_address) {
    env->uregs[HIFI_BITS_LEFT] = 32;
    env->uregs[HIFI_BIT_ADDRESS] = next_address;
    env->uregs[HIFI_WORD_NEEDED] = 1;
}

static uint32_t take_bit(CPUXtensaState *env, uint32_t next_address) {
    uint32_t bit = env->uregs[HIFI_BIT_WORD] >> 31;

    env->uregs[HIFI_BIT_WORD] <<= 1;
    env->uregs[HIFI_BITS_LEFT] = (env->uregs[HIFI_BITS_LEFT] - 1) & BITS_LEFT_MASK;
    env->uregs[HIFI_WORD_NEEDED] = 0;
    if (env->uregs[HIFI_BITS_LEFT] == 0)
        refill_bits(env, next_address);
    return bit;
}

/* The code bits come from a ring that ends at HIFI_LAST_CODE_WORD. */
static uint32_t get_next_code_word(const CPUXtensaState *env) {
    uint32_t address = env->uregs[HIFI_BIT_ADDRESS];

    return address == env->uregs[HIFI_LAST_CODE_WORD] ? 0 : address + 1;
}

/* @half: the aligned halfword of the table that holds the end of the symbols of this code length */
void HELPER(hifi_get_code_bit)(CPUXtensaState *env, uint32_t table_address, uint32_t half, uint32_t last_code) {
    uint32_t bit = take_bit(env, get_next_code_word(env));
    uint32_t low = extract32(half, (table_address & 1) * 8, 8);
    uint32_t high = extract32(half, (~table_address & 1) * 8, 8);
    uint32_t symbol_end = env->uregs[HIFI_WIDE_TABLE] ? low | (high << 8) : low;

    env->uregs[HIFI_BIT_ADDRESS] &= CODE_BIT_ADDRESS_MASK;
    env->uregs[HIFI_CODE] = (env->uregs[HIFI_CODE] << 1) | bit;
    env->uregs[HIFI_CODE_FOUND] = env->uregs[HIFI_CODE] <= last_code;
    env->hifi_symbol_offset = symbol_end - 1 - last_code;
}

uint32_t HELPER(hifi_get_bit)(CPUXtensaState *env) {
    uint32_t bit = take_bit(env, env->uregs[HIFI_BIT_ADDRESS] + BIT_WORD_BYTES);

    env->uregs[HIFI_BIT_ADDRESS] &= BIT_ADDRESS_MASK;
    return bit;
}

void HELPER(hifi_walk_tree)(CPUXtensaState *env, uint32_t node) {
    bool is_right = env->uregs[HIFI_BIT_WORD] >> 31;

    env->hifi_tree_offset = is_right ? 2 : (node & TREE_LINK_MASK) * 4;
    env->uregs[HIFI_CODE] = node;
    if (node < TREE_BRANCH_LIMIT) {
        take_bit(env, env->uregs[HIFI_BIT_ADDRESS] + BIT_WORD_BYTES);
    } else if (env->uregs[HIFI_BITS_LEFT] == 0) {
        refill_bits(env, env->uregs[HIFI_BIT_ADDRESS] + BIT_WORD_BYTES);
    } else {
        env->uregs[HIFI_WORD_NEEDED] = 0;
    }
    env->uregs[HIFI_BIT_ADDRESS] &= BIT_ADDRESS_MASK;
}

static int64_t shift_value(CPUXtensaState *env, uint64_t source, uint32_t bits, uint32_t register_bits, int amount,
                           bool is_logical) {
    uint32_t guarded_bits = bits + GUARD_BITS;
    int64_t value = sextract64(source, 0, guarded_bits);

    if (is_logical)
        value = extract64(source, 0, has_state(env, HIFI_STATE_NARROW_LOGICAL_SHIFT) ? bits : guarded_bits);
    amount = MIN(MAX(amount, -SHIFT_RIGHT_MAX), SHIFT_LEFT_MAX);
    if (amount < 0) {
        int64_t result = value >> -amount;

        if (amount == -SHIFT_RIGHT_MAX && value < 0)
            result &= ~(1LL << (guarded_bits - 1));
        return sextract64(result, 0, guarded_bits);
    }

    /* A logical shift by 31 checks the value as a signed one, shorter shifts as an unsigned one. */
    int64_t checked = amount == SHIFT_LEFT_MAX ? sextract64(value, 0, guarded_bits) : value;
    bool overflow = amount < (int) bits ? !fits_signed(checked, bits - amount) : value != 0;

    if (overflow) {
        env->uregs[HIFI_STATE] |= HIFI_STATE_OVERFLOW;
        if (has_state(env, HIFI_STATE_SATURATE_SHIFT))
            return get_limit(sextract64(value, 0, register_bits) < 0, bits);
    }
    return sextract64((uint64_t) value << amount, 0, guarded_bits);
}

void HELPER(hifi_shift)(CPUXtensaState *env, uint32_t insn, uint32_t ar) {
    uint32_t t = extract32(insn, 4, 4);
    uint32_t immediate = (extract32(insn, 12, 4) << 2) | (t >> 2);
    int amount = immediate ? sextract32(immediate, 0, 6) : sextract32(ar, 0, 9);
    bool is_logical = t & 2;
    bool is_second = t & 1;
    uint32_t bits = get_operand_bits(env);
    uint32_t source, target;

    switch (extract32(insn, 20, 4)) {
    case HIFI_CUST0_SHIFT_ACC:
        set_acc(env, shift_value(env, get_acc(env), bits * 2, 56, amount, is_logical));
        return;
    case HIFI_CUST0_SHIFT_PAIR:
        source = is_second ? HIFI_C1_L : HIFI_D0_L;
        target = is_second ? HIFI_D1_L : HIFI_C0_L;
        set_pair(env, target, shift_value(env, get_pair(env, source), bits * 2, 56, amount, is_logical));
        return;
    case HIFI_CUST0_SHIFT_D0_TO_C0:
        source = HIFI_D0_L + is_second;
        target = HIFI_C0_L + is_second;
        break;
    default:
        source = HIFI_C1_L + is_second;
        target = HIFI_D1_L + is_second;
        break;
    }
    env->uregs[target] = shift_value(env, env->uregs[source], bits, 32, amount, is_logical);
}

static int64_t limit_acc(CPUXtensaState *env, int64_t value, bool saturate) {
    uint32_t bits = get_operand_bits(env) * 2;

    if (fits_signed(value, bits))
        return value;
    env->uregs[HIFI_STATE] |= HIFI_STATE_OVERFLOW;
    return saturate ? get_limit(value < 0, bits) : value;
}

static void set_divide_add(CPUXtensaState *env, bool is_add) {
    env->uregs[HIFI_STATE] &= ~HIFI_STATE_DIVIDE_ADD;
    if (is_add)
        env->uregs[HIFI_STATE] |= HIFI_STATE_DIVIDE_ADD;
}

static void divide_step(CPUXtensaState *env) {
    uint32_t *ur = env->uregs;
    int64_t divisor = sextract32(ur[HIFI_C0_L], 0, DIVISOR_BITS);
    int64_t remainder = sextract64(((uint64_t) ur[HIFI_D0_H] << 8) | (ur[HIFI_D0_L] >> 24), 0, DIVISOR_BITS);

    remainder += has_state(env, HIFI_STATE_DIVIDE_ADD) ? divisor : -divisor;

    bool signs_differ = ((remainder ^ divisor) >> (DIVISOR_BITS - 1)) & 1;
    uint64_t result = ((uint64_t) remainder << 25) | (extract32(ur[HIFI_D0_L], 0, 24) << 1) | !signs_differ;

    ur[HIFI_D0_L] = result;
    ur[HIFI_D0_H] = sextract64(result, 32, 17);
    set_divide_add(env, signs_differ);
}

static void divide_start(CPUXtensaState *env) {
    uint32_t *ur = env->uregs;
    uint32_t bits = get_operand_bits(env);
    uint64_t pair = ((uint64_t) extract32(ur[HIFI_D0_H], 0, bits) << bits) | extract32(ur[HIFI_D0_L], 0, bits);
    uint64_t dividend = pair << (48 - bits * 2);
    int32_t divisor = sextract32(ur[HIFI_C0_L] << (DIVISOR_BITS - bits), 0, DIVISOR_BITS);
    bool signs_differ = extract64(dividend, 47, 1) != (divisor < 0);
    uint64_t result = (dividend << 1) | signs_differ;

    ur[HIFI_D0_L] = result;
    ur[HIFI_D0_H] = sextract64(result, 32, 16);
    ur[HIFI_C0_L] = divisor;
    set_divide_add(env, signs_differ);
}

static void execute_butterfly(CPUXtensaState *env) {
    for (int half = 0; half < 2; half++) {
        uint32_t *d = &env->uregs[HIFI_D0_L + half];
        uint32_t *c = &env->uregs[HIFI_C0_L + half];
        uint32_t sum = *d + *c;
        uint32_t difference = *d - *c;

        if (!fits_signed((int32_t) sum, 24) || !fits_signed((int32_t) difference, 24))
            env->uregs[HIFI_STATE] |= HIFI_STATE_OVERFLOW;
        *d = sum;
        *c = difference;
    }
}

void HELPER(hifi_arithmetic)(CPUXtensaState *env, uint32_t operation) {
    uint32_t bits = get_operand_bits(env);
    uint32_t acc_bits = bits * 2 + GUARD_BITS;
    int64_t acc = sextract64(get_acc(env), 0, acc_bits);

    switch (operation) {
    case HIFI_ARITHMETIC_CLEAR_ACC:
        set_acc(env, 0);
        break;
    case HIFI_ARITHMETIC_ABS_ACC: {
        uint32_t value = get_acc(env);

        set_acc(env, (int32_t) value < 0 ? -value : value);
        break;
    }
    case HIFI_ARITHMETIC_ROUND_ACC:
        acc = limit_acc(env, acc + (1 << (bits - 1)), has_state(env, HIFI_STATE_SATURATE_MAC));
        set_acc(env, sextract64(acc, 0, acc_bits));
        break;
    case HIFI_ARITHMETIC_CLEAR_OVERFLOW:
        env->uregs[HIFI_STATE] &= ~HIFI_STATE_OVERFLOW;
        break;
    case HIFI_ARITHMETIC_DIVIDE_STEP:
        divide_step(env);
        break;
    case HIFI_ARITHMETIC_DIVIDE_START:
        divide_start(env);
        break;
    case HIFI_ARITHMETIC_BUTTERFLY:
        execute_butterfly(env);
        break;
    case HIFI_ARITHMETIC_SATURATE_ACC:
        if (!fits_signed(acc, bits * 2))
            set_acc(env, extract64(limit_acc(env, acc, true), 0, acc_bits));
        break;
    }
}

uint32_t HELPER(hifi_get_acc)(CPUXtensaState *env) {
    return get_acc(env);
}

void HELPER(hifi_set_acc)(CPUXtensaState *env, uint32_t value) {
    set_acc(env, (int32_t) value);
}

uint32_t HELPER(hifi_max)(CPUXtensaState *env, uint32_t value, uint32_t is_signed) {
    static const uint8_t sources[] = { HIFI_D0_L, HIFI_D0_H, HIFI_C0_L, HIFI_C0_H };

    for (int i = 0; i < ARRAY_SIZE(sources); i++) {
        uint32_t source = env->uregs[sources[i]];

        if (is_signed ? (int32_t) source > (int32_t) value : source > value)
            value = source;
    }
    return value;
}

void HELPER(hifi_add)(CPUXtensaState *env, uint32_t operation, uint32_t is_subtract) {
    const AddOperands *operands = &add_operands[operation];
    uint32_t *ur = env->uregs;
    uint32_t bits = get_operand_bits(env) * (operands->is_pair ? 2 : 1);
    uint32_t guarded_bits = bits + GUARD_BITS;
    int64_t a = sextract64(operands->is_pair ? get_pair(env, operands->a) : ur[operands->a], 0, guarded_bits);
    int64_t b = sextract64(operands->is_pair ? get_pair(env, operands->b) : ur[operands->b], 0, guarded_bits);
    int64_t wrapped = sextract64(is_subtract ? a - b : a + b, 0, guarded_bits);
    int64_t result = operands->is_pair ? (int64_t) extract64(wrapped, 0, guarded_bits) : wrapped;
    bool is_addend_negative = is_subtract ? b >= 0 : b < 0;

    if ((a < 0) == is_addend_negative && (a >> (bits - 1)) != (wrapped >> (bits - 1))) {
        ur[HIFI_STATE] |= HIFI_STATE_OVERFLOW;
        if (has_state(env, HIFI_STATE_SATURATE_ADD))
            result = get_limit(wrapped < 0, bits);
    }
    if (operands->is_pair) {
        set_pair(env, operands->target, result);
    } else {
        ur[operands->target] = result;
    }
}

static void unpack_items(CPUXtensaState *env, uint64_t pair, uint32_t *first, uint32_t *second) {
    if (has_state(env, HIFI_STATE_24_BIT) && !has_state(env, HIFI_STATE_LOAD_16_BIT)) {
        *first = pair;
        *second = pair >> 32;
    } else {
        *first = sextract64(pair, 0, 16);
        *second = sextract64(pair, 16, 16);
    }
}

/* @select: 0 loads the low register of a pair, 1 the high one, else both */
void HELPER(hifi_load)(CPUXtensaState *env, uint32_t low, uint32_t select, uint64_t pair) {
    uint32_t *target = &env->uregs[low];
    uint32_t first, second;

    unpack_items(env, pair, &first, &second);
    if (select == 0) {
        target[0] = first;
    } else if (select == 1) {
        bool is_truncated = !has_state(env, HIFI_STATE_24_BIT | HIFI_STATE_LOAD_16_BIT);

        target[1] = is_truncated ? extract32(first, 0, 24) : first;
    } else {
        target[0] = first;
        target[1] = second;
    }
}

void HELPER(hifi_load_acc)(CPUXtensaState *env, uint64_t pair) {
    env->uregs[HIFI_ACC_L] = extract64(pair, 0, ACC_LOW_BITS);
    if (has_state(env, HIFI_STATE_24_BIT)) {
        env->uregs[HIFI_ACC_H] = sextract64(pair, 32, 24);
    } else {
        env->uregs[HIFI_ACC_H] = sextract64(pair, 24, 8);
    }
}

uint32_t HELPER(hifi_get_store_word)(CPUXtensaState *env, uint32_t t) {
    const uint32_t *pair = &env->uregs[t & 4 ? HIFI_D0_L : (t & 3) * 2];

    if (has_state(env, HIFI_STATE_24_BIT))
        return env->uregs[t & 7];
    return deposit32(pair[0], 16, 16, pair[1]);
}

uint32_t HELPER(hifi_get_store_acc_word)(CPUXtensaState *env) {
    return has_state(env, HIFI_STATE_24_BIT) ? env->uregs[HIFI_ACC_H] : get_acc(env);
}

/* A sample of 1 sign, 8 exponent and 7 mantissa bits; the mantissa has a hidden leading one. */
uint32_t HELPER(hifi_unpack)(CPUXtensaState *env, uint32_t number, uint32_t sample) {
    int32_t mantissa = (extract32(sample, 0, 7) | BIT(7)) << 15;

    env->uregs[number] = sextract32(extract32(sample, 15, 1) ? -mantissa : mantissa, 0, 24);
    return sextract32(sample, 7, 8);
}

uint32_t HELPER(hifi_pack)(CPUXtensaState *env, uint32_t number, uint32_t exponent) {
    uint32_t mantissa = env->uregs[number];

    return (extract32(mantissa, 23, 1) << 15) | (extract32(exponent, 0, 8) << 7) | extract32(mantissa, 15, 7);
}

static int64_t extend_operand(uint32_t value, uint32_t bits, bool is_signed) {
    return is_signed ? sextract32(value, 0, bits) : (int64_t) extract32(value, 0, bits);
}

static void execute_mac(CPUXtensaState *env, uint32_t insn, bool has_load) {
    MacOperands operands = mac_operands[extract32(insn, 12, 4)];
    bool is_square = has_load && (has_state(env, HIFI_STATE_SQUARE) || extract32(insn, 4, 1));
    bool is_y_signed = extract32(insn, 17, 1);
    bool is_x_signed = is_square ? is_y_signed : extract32(insn, 18, 1);
    uint32_t bits = get_operand_bits(env);
    uint32_t acc_bits = bits * 2 + GUARD_BITS;
    int64_t x = extend_operand(env->uregs[is_square ? operands.y : operands.x], bits, is_x_signed);
    int64_t y = extend_operand(env->uregs[operands.y], bits, is_y_signed);
    int64_t product = x * y * (has_state(env, HIFI_STATE_FRACTIONAL) ? 2 : 1);
    int64_t acc = sextract64(get_acc(env), 0, acc_bits);
    int64_t result;

    switch (extract32(insn, 19, 2)) {
    case MAC_REPLACE:
        result = product + (extract32(insn, 16, 1) ? 1 << (bits - 1) : 0);
        break;
    case MAC_SUBTRACT:
        result = acc - product;
        break;
    default:
        result = acc + product;
        break;
    }
    result = limit_acc(env, sextract64(result, 0, acc_bits), has_state(env, HIFI_STATE_SATURATE_MAC));

    if (!has_state(env, HIFI_STATE_24_BIT)) {
        /* The 40-bit accumulator keeps bits 33:0 and the sign. */
        int64_t sign = result < 0 ? -(1LL << NARROW_ACC_BITS) : 0;

        result = extract64(result, 0, NARROW_ACC_BITS) + sign;
    }
    set_acc(env, result);
}

void HELPER(hifi_mac)(CPUXtensaState *env, uint32_t insn) {
    execute_mac(env, insn, false);
}

/* The parallel load does not reach the registers that the multiplication reads. */
void HELPER(hifi_mac_load)(CPUXtensaState *env, uint32_t insn, uint64_t pair) {
    MacOperands operands = mac_operands[extract32(insn, 12, 4)];
    uint32_t target = extract32(insn, 21, 2) * 2;
    uint32_t first, second;

    execute_mac(env, insn, true);
    if (target == operands.x || target == operands.y)
        return;
    unpack_items(env, pair, &first, &second);
    env->uregs[target] = first;
    if (extract32(insn, 23, 1) && target + 1 != operands.x && target + 1 != operands.y)
        env->uregs[target + 1] = second;
}
