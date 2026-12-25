/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/helper-proto.h"

#define POINTER_MASK 0xFFFE
#define MCW_MASK (C166_MCW_MS | C166_MCW_MP)
#define MSW_MASK 0x7FFF
#define MSW_STICKY_FLAGS (C166_MSW_MSV | C166_MSW_MSL)

#define ACCUMULATOR_BITS 40
#define ACCUMULATOR_MASK MAKE_64BIT_MASK(0, ACCUMULATOR_BITS)
#define ROUNDING_BIT 0x8000

/* The value has more than 40 bits after an overflow. */
typedef struct MacResult {
    int64_t value;
    bool is_carry;
    bool is_overflow;
    bool is_rounded;
    bool is_saturated;
} MacResult;

uint32_t c166_mac_read(CPUC166State *env, uint32_t addr) {
    C166Mac *mac = &env->mac;

    switch (addr) {
        case C166_QX0:
        case C166_QX1:
            return mac->qx[(addr - C166_QX0) / 2];
        case C166_QR0:
        case C166_QR1:
            return mac->qr[(addr - C166_QR0) / 2];
        case C166_IDX0:
        case C166_IDX1:
            return mac->idx[(addr - C166_IDX0) / 2];
        case C166_MAL:
            return mac->mal;
        case C166_MAH:
            return mac->mah;
        case C166_MRW:
            return mac->mrw;
        case C166_MCW:
            return mac->mcw;
        case C166_MSW:
            return mac->msw;
    }
    return 0;
}

void c166_mac_write(CPUC166State *env, uint32_t addr, uint32_t value) {
    C166Mac *mac = &env->mac;

    switch (addr) {
        case C166_QX0:
        case C166_QX1:
            mac->qx[(addr - C166_QX0) / 2] = value & POINTER_MASK;
            break;
        case C166_QR0:
        case C166_QR1:
            mac->qr[(addr - C166_QR0) / 2] = value & POINTER_MASK;
            break;
        case C166_IDX0:
        case C166_IDX1:
            mac->idx[(addr - C166_IDX0) / 2] = value & POINTER_MASK;
            break;
        case C166_MAL:
            mac->mal = value;
            break;
        case C166_MAH:
            mac->mah = value;
            mac->mal = 0;
            mac->msw = (mac->msw & ~C166_MSW_MAE) | (value & 0x8000 ? C166_MSW_MAE : 0);
            break;
        case C166_MRW:
            mac->mrw = value;
            break;
        case C166_MCW:
            mac->mcw = value & MCW_MASK;
            break;
        case C166_MSW:
            mac->msw = value & MSW_MASK;
            break;
    }
}

static int64_t get_accumulator(const C166Mac *mac) {
    uint64_t value = ((uint64_t) (mac->msw & C166_MSW_MAE) << 32) | ((uint32_t) mac->mah << 16) | mac->mal;

    return sextract64(value, 0, ACCUMULATOR_BITS);
}

static uint32_t make_result_flags(int64_t value, bool is_carry, bool is_overflow) {
    uint32_t flags = 0;

    if (value < 0)
        flags |= C166_MSW_MN;
    if (value == 0)
        flags |= C166_MSW_MZ;
    if (is_carry)
        flags |= C166_MSW_MC;
    if (is_overflow)
        flags |= C166_MSW_MV;
    return flags;
}

static void store_result(C166Mac *mac, MacResult result) {
    uint32_t sticky = mac->msw & MSW_STICKY_FLAGS;
    int64_t value = result.value;

    if (result.is_rounded) {
        result.is_carry |= ((value & ACCUMULATOR_MASK) + ROUNDING_BIT) >> ACCUMULATOR_BITS;
        value += ROUNDING_BIT;
    }

    int64_t wrapped = sextract64(value, 0, ACCUMULATOR_BITS);
    if (wrapped != value)
        result.is_overflow = true;
    if (result.is_overflow)
        sticky |= C166_MSW_MSV;

    if (result.is_saturated && (mac->mcw & C166_MCW_MS) && value != (int32_t) value) {
        wrapped = value < 0 ? INT32_MIN : INT32_MAX;
        sticky |= C166_MSW_MSL;
    }
    if (result.is_rounded)
        wrapped &= ~0xFFFF;

    mac->mal = wrapped;
    mac->mah = wrapped >> 16;
    mac->msw = sticky | make_result_flags(wrapped, result.is_carry, result.is_overflow) | extract64(wrapped, 32, 8);
    if (wrapped != (int32_t) wrapped)
        mac->msw |= C166_MSW_ME;
}

static MacResult make_result(int64_t value) {
    return (MacResult) { .value = value, .is_saturated = true };
}

static MacResult add(int64_t a, int64_t b) {
    MacResult result = make_result(a + b);

    result.is_carry = ((a & ACCUMULATOR_MASK) + (b & ACCUMULATOR_MASK)) >> ACCUMULATOR_BITS;
    return result;
}

static MacResult subtract(int64_t a, int64_t b) {
    MacResult result = make_result(a - b);

    result.is_carry = (a & ACCUMULATOR_MASK) < (b & ACCUMULATOR_MASK);
    return result;
}

static MacResult multiply(const C166Mac *mac, uint32_t function, uint32_t op1, uint32_t op2) {
    bool is_signed = (function & C166_MAC_SIGNED_OP1) && (function & C166_MAC_SIGNED_OP2);
    int64_t a = function & C166_MAC_SIGNED_OP1 ? (int16_t) op1 : (uint16_t) op1;
    int64_t b = function & C166_MAC_SIGNED_OP2 ? (int16_t) op2 : (uint16_t) op2;
    int64_t product = a * b;
    MacResult result;

    if (is_signed && (mac->mcw & C166_MCW_MP))
        product *= 2;

    switch ((enum C166MacAccumulate) extract32(function, C166_MAC_ACCUMULATE_SHIFT, 2)) {
        case C166_MAC_PRODUCT:
            result = make_result(function & C166_MAC_ALTERNATE ? -product : product);
            break;
        case C166_MAC_ADD_PRODUCT:
            result = add(get_accumulator(mac), product);
            break;
        case C166_MAC_SUB_PRODUCT:
            result = subtract(get_accumulator(mac), product);
            break;
        case C166_MAC_SUB_FROM_PRODUCT:
            result = subtract(product, get_accumulator(mac));
            break;
    }
    result.is_rounded = function & C166_MAC_ROUND;
    return result;
}

/* The saturation looks only at the bits left in the accumulator. */
static MacResult shift_left(int64_t accumulator, uint32_t count) {
    int64_t shifted = accumulator * (1LL << count);
    MacResult result = make_result(sextract64(shifted, 0, ACCUMULATOR_BITS));

    result.is_carry = count > 0 && extract64(accumulator, ACCUMULATOR_BITS - count, 1);
    result.is_overflow = result.value != shifted;
    return result;
}

static MacResult shift_right(int64_t value, bool is_rounded) {
    return (MacResult) { .value = value, .is_rounded = is_rounded, .is_saturated = is_rounded };
}

static MacResult execute_function(const C166Mac *mac, enum C166MacFunction function, uint32_t op1, uint32_t op2) {
    int64_t accumulator = get_accumulator(mac);
    int64_t operand = (int32_t) ((op2 << 16) | op1);

    switch (function) {
        case C166_MAC_ADD:
            return add(accumulator, operand);
        case C166_MAC_ADD2:
            return add(accumulator, operand * 2);
        case C166_MAC_SUB:
            return subtract(accumulator, operand);
        case C166_MAC_SUB2:
            return subtract(accumulator, operand * 2);
        case C166_MAC_SUBR:
            return subtract(operand, accumulator);
        case C166_MAC_SUB2R:
            return subtract(operand * 2, accumulator);
        case C166_MAC_LOAD:
            return make_result(operand);
        case C166_MAC_LOAD_NEG:
            return make_result(-operand);
        case C166_MAC_LOAD2:
            return make_result(operand * 2);
        case C166_MAC_LOAD2_NEG:
            return make_result(-operand * 2);
        case C166_MAC_ABS:
            return make_result(llabs(operand));
        case C166_MAC_ABS_ACC:
            return make_result(llabs(accumulator));
        case C166_MAC_NEG:
            return make_result(-accumulator);
        case C166_MAC_NEG_ROUND:
            return (MacResult) { .value = -accumulator, .is_rounded = true, .is_saturated = true };
        case C166_MAC_MAX:
            return (MacResult) { .value = MAX(accumulator, operand) };
        case C166_MAC_MIN:
            return (MacResult) { .value = MIN(accumulator, operand) };
        case C166_MAC_SHL_I:
        case C166_MAC_SHL_R:
            return shift_left(accumulator, op1);
        case C166_MAC_SHR_I:
        case C166_MAC_SHR_R:
            return shift_right((accumulator & ACCUMULATOR_MASK) >> op1, false);
        case C166_MAC_ASHR_I:
        case C166_MAC_ASHR_R:
            return shift_right(accumulator >> op1, false);
        case C166_MAC_ASHR_ROUND_I:
        case C166_MAC_ASHR_ROUND_R:
            return shift_right(accumulator >> op1, true);
        case C166_MAC_CMP:
        case C166_MAC_NOP:
            break;
    }
    g_assert_not_reached();
}

/* MV is the result of the signed comparison. MAE, ME and the sticky flags stay. */
static void compare(C166Mac *mac, uint32_t op1, uint32_t op2) {
    int64_t accumulator = get_accumulator(mac);
    int64_t operand = (int32_t) ((op2 << 16) | op1);
    MacResult result = subtract(accumulator, operand);
    int64_t difference = sextract64(result.value, 0, ACCUMULATOR_BITS);

    mac->msw &= C166_MSW_MAE | C166_MSW_ME | MSW_STICKY_FLAGS;
    mac->msw |= make_result_flags(difference, result.is_carry, accumulator < operand);
}

void HELPER(mac)(CPUC166State *env, uint32_t function, uint32_t op1, uint32_t op2) {
    C166Mac *mac = &env->mac;

    if (function == C166_MAC_CMP) {
        compare(mac, op1, op2);
    } else if (c166_is_mac_multiply(function)) {
        store_result(mac, multiply(mac, function, op1, op2));
    } else {
        store_result(mac, execute_function(mac, function, op1, op2));
    }
}

/* The -USRn prefix. */
void HELPER(mac_repeat)(CPUC166State *env, uint32_t psw_flag) {
    if (env->mac.mrw == 0) {
        env->psw_control |= psw_flag;
    } else {
        env->mac.mrw--;
    }
}

/* Reads MAH as MAS, limited to 16 bits. */
uint32_t HELPER(mac_limit)(CPUC166State *env) {
    const C166Mac *mac = &env->mac;

    if (!(mac->msw & C166_MSW_ME))
        return mac->mah;
    return mac->msw & C166_MSW_MN ? 0x8000 : 0x7FFF;
}
