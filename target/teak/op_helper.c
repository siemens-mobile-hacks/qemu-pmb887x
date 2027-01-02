/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/cpu-common.h"

#ifdef CONFIG_TCG_WASM64
#include "exec/translation-block.h"
#endif
#include "target/teak/cpu.h"
#include "target/teak/internal.h"

#define HELPER_H "target/teak/helper.h"
#include "exec/helper-proto.h.inc"
#undef HELPER_H

#define TEAK_ST1_RESERVED_READ_BITS 0x0300U
#define TEAK_ST2_RESERVED_READ_BITS 0x1000U

static const uint16_t teak_interrupt_vectors[] = { 0x0006, 0x000E, 0x0016, 0x0004 };

static uint32_t teak_pending_interrupts(const TeakState *state) {
    return state->pending_interrupts | state->interrupt_lines;
}

static uint16_t teak_pack_shadow_st0(const TeakState *state) {
    uint16_t limit = state->flm | state->fvl;
    uint16_t shadow = state->sat | (state->interrupt_mask & 3U) << 2 | state->fr << 4 | limit << 5;
    shadow |= state->fe << 6 | state->fc0 << 7 | state->fv << 8;
    shadow |= state->fn << 9 | state->fm << 10 | state->fz << 11;
    return shadow;
}

static uint16_t teak_pack_shadow_st1(const TeakState *state) {
    return state->product_shift << 10;
}

static uint16_t teak_pack_shadow_st2(const TeakState *state) {
    return state->modulo_enable | (state->interrupt_mask & 4U) << 4 | state->s << 7;
}

static void teak_restore_shadow_registers(TeakState *state) {
    uint8_t limit = state->shadow_st0 >> 5 & 1U;
    state->sat = state->shadow_st0 & 1U;
    state->interrupt_mask = state->shadow_st0 >> 2 & 3U;
    state->interrupt_mask |= state->shadow_st2 >> 4 & 4U;
    state->fr = state->shadow_st0 >> 4 & 1U;
    state->flm = limit;
    state->fvl = limit;
    state->fe = state->shadow_st0 >> 6 & 1U;
    state->fc0 = state->shadow_st0 >> 7 & 1U;
    state->fv = state->shadow_st0 >> 8 & 1U;
    state->fn = state->shadow_st0 >> 9 & 1U;
    state->fm = state->shadow_st0 >> 10 & 1U;
    state->fz = state->shadow_st0 >> 11 & 1U;
    state->product_shift = state->shadow_st1 >> 10 & 3U;
    state->modulo_enable = state->shadow_st2 & 0x3FU;
    state->s = state->shadow_st2 >> 7 & 1U;
    teak_update_modulo_steps(state);
}

static void teak_swap_context_registers(TeakState *state) {
    uint64_t accumulator = state->a[1];
    uint8_t page = state->page;
    state->a[1] = state->b[1];
    state->b[1] = accumulator;
    state->page = state->alternate_page;
    state->alternate_page = page;
}

static void teak_set_accumulator_value_flags(TeakState *state, uint64_t value) {
    uint64_t canonical = value & TEAK_ACCUMULATOR_MASK;
    uint64_t signed32 = (uint64_t) (int64_t) (int32_t) canonical & TEAK_ACCUMULATOR_MASK;
    uint8_t bit31 = canonical >> 31 & 1U;
    uint8_t bit30 = canonical >> 30 & 1U;

    state->fz = canonical == 0;
    state->fm = canonical >> TEAK_ACCUMULATOR_SIGN_BIT & 1U;
    state->fe = canonical != signed32;
    state->fn = state->fz || (!state->fe && bit31 != bit30);
}

static uint64_t *teak_accumulator(TeakState *state, uint8_t accumulator) {
    uint64_t *bank = accumulator < 2 ? state->b : state->a;
    return &bank[accumulator & 1U];
}

static int64_t teak_sign_extend_accumulator(uint64_t value) {
    return (int64_t) (value << TEAK_ACCUMULATOR_HOST_SHIFT) >> TEAK_ACCUMULATOR_HOST_SHIFT;
}

static int64_t teak_data_bus_saturate(TeakState *state, uint64_t value) {
    int64_t signed_value = teak_sign_extend_accumulator(value);
    bool representable = signed_value >= INT32_MIN && signed_value <= INT32_MAX;
    if (state->sat || representable)
        return signed_value;
    state->flm = 1;
    return signed_value < 0 ? INT32_MIN : INT32_MAX;
}

static void teak_set_accumulator_extension(uint64_t *accumulator, uint16_t extension) {
    uint64_t value = *accumulator & UINT32_MAX;
    value |= (uint64_t) (extension & 0xFU) << 32;
    *accumulator = (uint64_t) teak_sign_extend_accumulator(value);
}

static uint16_t teak_pack_st0(const TeakState *state) {
    uint16_t limit = state->flm | state->fvl;
    uint16_t value = state->sat | state->ie << 1 | (state->interrupt_mask & 3U) << 2 | state->fr << 4;
    value |= limit << 5 | state->fe << 6 | state->fc0 << 7 | state->fv << 8;
    value |= state->fn << 9 | state->fm << 10 | state->fz << 11;
    value |= (state->a[0] >> 32 & 0xFU) << 12;
    return value;
}

static uint16_t teak_pack_st1(const TeakState *state) {
    return TEAK_ST1_RESERVED_READ_BITS | state->page | state->product_shift << 10 |
        (state->a[1] >> 32 & 0xFU) << 12;
}

static uint16_t teak_pack_st2(const TeakState *state) {
    uint16_t value = TEAK_ST2_RESERVED_READ_BITS | state->modulo_enable |
        (state->interrupt_mask & 4U) << 4 | state->s << 7;
    uint32_t pending = teak_pending_interrupts(state);
    value |= state->ou[0] << 8 | state->ou[1] << 9 | state->iu[0] << 10 | state->iu[1] << 11;
    value |= (pending >> 2 & 1U) << 13;
    value |= (pending & 1U) << 14;
    value |= (pending >> 1 & 1U) << 15;
    return value;
}

static uint16_t teak_pack_icr(const TeakState *state) {
    return 0xFF00U | state->nonmaskable_context | state->interrupt_context << 1 | state->lp << 4 | state->bcn << 5;
}

static void teak_unpack_st0(TeakState *state, uint16_t value) {
    uint8_t limit = value >> 5 & 1U;
    uint8_t interrupt_mask = state->interrupt_mask & 4U;
    state->sat = value & 1U;
    state->ie = value >> 1 & 1U;
    interrupt_mask |= value >> 2 & 3U;
    state->interrupt_mask = interrupt_mask;
    state->fr = value >> 4 & 1U;
    state->flm = limit;
    state->fvl = limit;
    state->fe = value >> 6 & 1U;
    state->fc0 = value >> 7 & 1U;
    state->fv = value >> 8 & 1U;
    state->fn = value >> 9 & 1U;
    state->fm = value >> 10 & 1U;
    state->fz = value >> 11 & 1U;
    teak_set_accumulator_extension(&state->a[0], value >> 12);
}

static void teak_unpack_st1(TeakState *state, uint16_t value) {
    state->page = value;
    state->product_shift = value >> 10 & 3U;
    teak_set_accumulator_extension(&state->a[1], value >> 12);
}

static void teak_unpack_st2(TeakState *state, uint16_t value) {
    uint8_t interrupt_mask = state->interrupt_mask & 3U;
    state->modulo_enable = value & 0x3FU;
    interrupt_mask |= value >> 4 & 4U;
    state->interrupt_mask = interrupt_mask;
    state->s = value >> 7 & 1U;
    state->ou[0] = value >> 8 & 1U;
    state->ou[1] = value >> 9 & 1U;
    teak_update_modulo_steps(state);
}

static void teak_unpack_icr(TeakState *state, uint16_t value) {
    state->nonmaskable_context = value & 1U;
    state->interrupt_context = value >> 1 & 7U;
    if ((value & 0x10U) != 0) {
        state->lp = 0;
        state->bcn = 0;
    }
}

static uint16_t teak_read_special_register(const TeakState *state, TeakSpecialRegister special_register) {
    switch (special_register) {
        case TEAK_SPECIAL_REPC:
            return state->repc;
        case TEAK_SPECIAL_DVM:
            return state->dvm;
        case TEAK_SPECIAL_ICR:
            return teak_pack_icr(state);
        case TEAK_SPECIAL_X0:
            return state->x[0];
        case TEAK_SPECIAL_MIXP:
            return state->mixp;
    }
    g_assert_not_reached();
}

static void teak_write_special_register(TeakState *state, TeakSpecialRegister special_register, uint16_t value) {
    switch (special_register) {
        case TEAK_SPECIAL_REPC:
            state->repc = value;
            return;
        case TEAK_SPECIAL_DVM:
            state->dvm = value;
            return;
        case TEAK_SPECIAL_ICR:
            teak_unpack_icr(state, value);
            return;
        case TEAK_SPECIAL_X0:
            state->x[0] = value;
            return;
        case TEAK_SPECIAL_MIXP:
            state->mixp = value;
            return;
    }
    g_assert_not_reached();
}

static void teak_context_store(TeakState *state) {
    state->shadow_st0 = teak_pack_shadow_st0(state);
    state->shadow_st1 = teak_pack_shadow_st1(state);
    state->shadow_st2 = teak_pack_shadow_st2(state);
    teak_swap_context_registers(state);
    teak_set_accumulator_value_flags(state, state->a[1]);
}

static void teak_context_restore(TeakState *state) {
    teak_restore_shadow_registers(state);
    teak_swap_context_registers(state);
}

static uint16_t teak_read_register(TeakState *state, uint8_t register_code) {
    CPUTeakState *core = container_of(state, CPUTeakState, state);
    uint64_t accumulator;

    if (register_code < 6)
        return state->r[register_code];
    if (register_code == 6)
        return state->r[7];
    if (register_code == 7)
        return state->y[0];

    switch (register_code) {
        case 8:
            return teak_pack_st0(state);
        case 9:
            return teak_pack_st1(state);
        case 10:
            return teak_pack_st2(state);
        case 11:
            /* ph is write-only (TeakLite 4.41, 4.2.2 d); reading REG p yields a1[15:0]. */
            return state->a[1];
        case 12:
            return state->pc;
        case 13:
            return state->sp;
        case 14:
            return state->stepi | state->modi << 7;
        case 15:
            return state->stepj | state->modj << 7;
        case 20:
        case 21:
        case 22:
        case 23:
            if (core->memory.external.read == NULL)
                return 0;
            return core->memory.external.read(core->memory.external.opaque, register_code - 20);
        case 24:
        case 25:
            return state->a[register_code & 1U];
        case 30:
            if (state->lp)
                return state->block_repeat_lc[teak_block_repeat_slot(state->bcn)];
            return state->block_repeat_lc[0];
        case 31:
            return state->shift_value;
    }

    if (register_code >= 16 && register_code <= 19) {
        accumulator = state->b[register_code & 1U];
        return register_code < 18 ? accumulator >> 16 : accumulator;
    }

    g_assert(register_code >= 26 && register_code <= 29);
    accumulator = state->a[register_code & 1U];
    return register_code < 28 ? accumulator : accumulator >> 16;
}

static void teak_write_accumulator_half(uint64_t *accumulator, uint16_t value, bool high) {
    uint64_t canonical = *accumulator & TEAK_ACCUMULATOR_MASK;
    if (high) {
        canonical &= ~0xFFFF0000ULL;
        canonical |= (uint64_t) value << 16;
    } else {
        canonical &= ~0xFFFFULL;
        canonical |= value;
    }
    *accumulator = (uint64_t) teak_sign_extend_accumulator(canonical);
}

static void teak_write_register(TeakState *state, uint8_t register_code, uint16_t value) {
    CPUTeakState *core = container_of(state, CPUTeakState, state);

    if (register_code < 6) {
        state->r[register_code] = value;
        return;
    }
    if (register_code == 6) {
        state->r[7] = value;
        return;
    }
    if (register_code == 7) {
        state->y[0] = value;
        return;
    }

    switch (register_code) {
        case 8:
            teak_unpack_st0(state, value);
            return;
        case 9:
            teak_unpack_st1(state, value);
            return;
        case 10:
            teak_unpack_st2(state, value);
            return;
        case 11:
            state->product_extension[0] = value >> 15;
            state->p[0] = (state->p[0] & 0xFFFFU) | (uint32_t) value << 16;
            return;
        case 12:
            g_assert_not_reached();
        case 13:
            state->sp = value;
            return;
        case 14:
            state->stepi = value & 0x7FU;
            state->modi = value >> 7;
            teak_update_modulo_steps(state);
            return;
        case 15:
            state->stepj = value & 0x7FU;
            state->modj = value >> 7;
            teak_update_modulo_steps(state);
            return;
        case 20:
        case 21:
        case 22:
        case 23:
            if (core->memory.external.write != NULL)
                core->memory.external.write(core->memory.external.opaque, register_code - 20, value);
            return;
        case 30:
            if (state->lp) {
                state->block_repeat_lc[teak_block_repeat_slot(state->bcn)] = value;
            } else {
                state->block_repeat_lc[0] = value;
            }
            return;
        case 31:
            state->shift_value = value;
            return;
    }
    if (register_code == 24 || register_code == 25) {
        state->a[register_code & 1U] = (int16_t) value;
        teak_set_accumulator_value_flags(state, state->a[register_code & 1U]);
        return;
    }

    if (register_code >= 16 && register_code <= 19) {
        teak_write_accumulator_half(&state->b[register_code & 1U], value, register_code < 18);
        return;
    }

    g_assert(register_code >= 26 && register_code <= 29);
    teak_write_accumulator_half(&state->a[register_code & 1U], value, register_code >= 28);
}

static void teak_mov_write_register(TeakState *state, uint8_t register_code, uint16_t value) {
    uint64_t *accumulator;
    bool high;

    if (register_code >= 16 && register_code <= 19) {
        accumulator = &state->b[register_code & 1U];
        high = register_code < 18;
    } else if (register_code >= 26 && register_code <= 29) {
        accumulator = &state->a[register_code & 1U];
        high = register_code >= 28;
    } else {
        teak_write_register(state, register_code, value);
        return;
    }

    if (high) {
        *accumulator = (int32_t) ((uint32_t) value << 16);
    } else {
        *accumulator = value;
    }
    teak_set_accumulator_value_flags(state, *accumulator);
}

static uint16_t teak_mov_read_register(TeakState *state, uint8_t register_code) {
    uint64_t accumulator;
    bool high;

    if (register_code >= 16 && register_code <= 19) {
        accumulator = state->b[register_code & 1U];
        high = register_code < 18;
    } else if (register_code >= 26 && register_code <= 29) {
        accumulator = state->a[register_code & 1U];
        high = register_code >= 28;
    } else {
        return teak_read_register(state, register_code);
    }

    accumulator = teak_data_bus_saturate(state, accumulator);
    return high ? accumulator >> 16 : accumulator;
}

static uint16_t teak_alb_result(TeakState *state, TeakAlbOperation operation, uint16_t value, uint16_t mask) {
    uint32_t wide_result;
    uint16_t result;

    switch (operation) {
        case TEAK_ALB_SET:
            result = value | mask;
            break;
        case TEAK_ALB_RST:
            result = value & ~mask;
            break;
        case TEAK_ALB_CHNG:
            result = value ^ mask;
            break;
        case TEAK_ALB_ADDV:
            wide_result = (uint32_t) value + mask;
            result = wide_result;
            state->fc0 = wide_result >> 16;
            break;
        case TEAK_ALB_TST0:
            state->fz = (value & mask) == 0;
            return value;
        case TEAK_ALB_TST1:
            state->fz = (value & mask) == mask;
            return value;
        case TEAK_ALB_CMPV:
        case TEAK_ALB_SUBV:
            wide_result = (uint32_t) value - mask;
            result = wide_result;
            state->fc0 = wide_result >> 16 != 0;
            break;
        default:
            g_assert_not_reached();
    }
    state->fz = result == 0;
    state->fm = result >> 15;
    return result;
}

static bool teak_mapped_data_read(CPUTeakState *core, uint32_t address, uint16_t *value) {
    const uint16_t *page = core->data_map.read_pages[TEAK_DATA_SPACE_ALL][address / TEAK_DATA_PAGE_WORDS];

    if (page == NULL)
        return false;
    *value = qatomic_read(&page[address % TEAK_DATA_PAGE_WORDS]);
    return true;
}

static bool teak_mapped_data_write(CPUTeakState *core, uint32_t address, uint16_t value) {
    uint16_t *page = core->data_map.write_pages[address / TEAK_DATA_PAGE_WORDS];

    if (page == NULL)
        return false;
    qatomic_set(&page[address % TEAK_DATA_PAGE_WORDS], value);
    return true;
}

uint32_t HELPER(teak_tcg_register_read)(void *opaque, uint32_t register_code) {
    TeakState *state = opaque;
    return teak_read_register(state, (uint8_t) register_code);
}

void HELPER(teak_tcg_register_write)(void *opaque, uint32_t register_code, uint32_t value) {
    TeakState *state = opaque;
    teak_write_register(state, (uint8_t) register_code, (uint16_t) value);
}

uint32_t HELPER(teak_tcg_mov_register_read)(void *opaque, uint32_t register_code) {
    TeakState *state = opaque;
    return teak_mov_read_register(state, (uint8_t) register_code);
}

void HELPER(teak_tcg_mov_register_write)(void *opaque, uint32_t register_code, uint32_t value) {
    TeakState *state = opaque;
    teak_mov_write_register(state, (uint8_t) register_code, (uint16_t) value);
}

uint32_t HELPER(teak_tcg_special_register_read)(void *opaque, uint32_t special_register) {
    TeakState *state = opaque;
    return teak_read_special_register(state, (TeakSpecialRegister) special_register);
}

void HELPER(teak_tcg_special_register_write)(void *opaque, uint32_t special_register, uint32_t value) {
    TeakState *state = opaque;
    teak_write_special_register(state, (TeakSpecialRegister) special_register, (uint16_t) value);
}

void HELPER(teak_tcg_update_modulo_steps)(void *opaque) {
    teak_update_modulo_steps(opaque);
}

void HELPER(teak_tcg_context_switch)(void *opaque, uint32_t restore) {
    TeakState *state = opaque;
    if (restore) {
        teak_context_restore(state);
    } else {
        teak_context_store(state);
    }
}

static void teak_shift_bus(TeakState *state, uint64_t canonical, int16_t shift, uint8_t destination) {
    int64_t signed_value = teak_sign_extend_accumulator(canonical);
    uint64_t result;
    uint8_t carry = 0;
    uint8_t overflow = 0;

    if (shift > 0) {
        uint16_t amount = shift;
        if (amount < TEAK_ACCUMULATOR_BITS) {
            result = canonical << amount & TEAK_ACCUMULATOR_MASK;
            carry = canonical >> (TEAK_ACCUMULATOR_BITS - amount) & 1U;
            overflow = teak_sign_extend_accumulator(result) >> amount != signed_value;
        } else {
            result = 0;
            if (amount == TEAK_ACCUMULATOR_BITS)
                carry = canonical & 1U;
            overflow = canonical != 0;
        }
    } else if (shift < 0) {
        uint16_t amount = -(int32_t) shift;
        bool negative = canonical & TEAK_ACCUMULATOR_SIGN;

        if (amount < TEAK_ACCUMULATOR_BITS) {
            carry = canonical >> (amount - 1) & 1U;
            result = state->s ? canonical >> amount : (uint64_t) (signed_value >> amount) & TEAK_ACCUMULATOR_MASK;
        } else {
            if (amount == TEAK_ACCUMULATOR_BITS)
                carry = negative;
            result = !state->s && negative ? TEAK_ACCUMULATOR_MASK : 0;
        }
    } else {
        result = canonical;
    }

    state->fc0 = carry;
    if (!state->s) {
        state->fv = overflow;
        state->fvl |= overflow;
    }
    teak_set_accumulator_value_flags(state, result);
    *teak_accumulator(state, destination) = (uint64_t) teak_sign_extend_accumulator(result);
}

void HELPER(teak_tcg_shift_accumulator)(void *opaque, uint32_t source, uint32_t destination) {
    TeakState *state = opaque;
    uint64_t canonical = *teak_accumulator(state, source) & TEAK_ACCUMULATOR_MASK;
    teak_shift_bus(state, canonical, (int16_t) state->shift_value, (uint8_t) destination);
}

void HELPER(teak_tcg_shift_value)(void *opaque, uint32_t source, uint32_t destination, uint32_t shift) {
    TeakState *state = opaque;
    uint64_t canonical = (uint64_t) (int64_t) (int16_t) source & TEAK_ACCUMULATOR_MASK;
    teak_shift_bus(state, canonical, (int16_t) shift, (uint8_t) destination);
}

static uint16_t teak_shifted_product_low(const TeakState *state) {
    switch (state->product_shift) {
        case 1:
            return state->p[0] >> 1;
        case 2:
            return state->p[0] << 1;
        case 3:
            return state->p[0] << 2;
    }
    return state->p[0];
}

/*
 * The datasheet forbids aX as an ALB operand (TeakLite 4.41, set/rst/chng/addv/subv/cmpv). Hardware operates on the
 * whole 36-bit aX with the mask sign-extended, takes C from bit 36 and Z and M from the low 16 bits; tst0 and tst1
 * test the 16-bit mask.
 */
static void teak_alb_accumulator(TeakState *state, TeakAlbOperation operation, uint8_t index, uint16_t mask) {
    uint64_t value = state->a[index] & TEAK_ACCUMULATOR_MASK;
    uint64_t operand = (uint64_t) (int64_t) (int16_t) mask & TEAK_ACCUMULATOR_MASK;
    uint64_t result;

    switch (operation) {
        case TEAK_ALB_SET:
            result = value | operand;
            break;
        case TEAK_ALB_RST:
            result = value & ~operand;
            break;
        case TEAK_ALB_CHNG:
            result = value ^ operand;
            break;
        case TEAK_ALB_ADDV:
            result = value + operand;
            state->fc0 = (result >> TEAK_ACCUMULATOR_BITS) & 1U;
            break;
        case TEAK_ALB_CMPV:
        case TEAK_ALB_SUBV:
            result = value - operand;
            state->fc0 = (result >> TEAK_ACCUMULATOR_BITS) & 1U;
            break;
        case TEAK_ALB_TST0:
            state->fz = (value & mask) == 0;
            return;
        case TEAK_ALB_TST1:
            state->fz = (value & mask) == mask;
            return;
        default:
            g_assert_not_reached();
    }
    state->fz = (result & 0xFFFFU) == 0;
    state->fm = (result >> 15) & 1U;
    if (operation != TEAK_ALB_CMPV)
        state->a[index] = (uint64_t) teak_sign_extend_accumulator(result);
}

uint32_t HELPER(teak_tcg_alb_value)(void *opaque, uint32_t value, uint32_t mask, uint32_t operation) {
    return teak_alb_result(opaque, (TeakAlbOperation) operation, value, mask);
}

void HELPER(teak_tcg_alb_register)(void *opaque, uint32_t register_code, uint32_t mask, uint32_t operation) {
    TeakState *state = opaque;
    TeakAlbOperation alb_operation = (TeakAlbOperation) operation;

    if (register_code == 24 || register_code == 25) {
        teak_alb_accumulator(state, alb_operation, register_code & 1U, mask);
        return;
    }

    uint16_t value = register_code == 11 ? teak_shifted_product_low(state) : teak_read_register(state, register_code);
    uint16_t result = teak_alb_result(state, alb_operation, value, mask);

    if (teak_alb_modifies_operand(alb_operation))
        teak_write_register(state, register_code, result);
}

static void teak_pop_block_repeat(TeakState *state) {
    if (!state->lp)
        return;
    state->bcn = (state->bcn - 1) & TEAK_BLOCK_REPEAT_COUNTER_MASK;
    state->lp = state->bcn != 0;
}

static void teak_complete_block_repeat(TeakState *state) {
    if (!state->lp)
        return;

    uint8_t slot = teak_block_repeat_slot(state->bcn);
    uint16_t next = (uint16_t) (state->block_repeat_end[slot] + 1);
    if (state->pc != next)
        return;

    uint16_t *lc = &state->block_repeat_lc[slot];
    /* The minimum block length is 2 words (TeakLite 4.41, bkrep <6>); hardware runs a one-word block lc times. */
    bool one_word_body = state->block_repeat_start[slot] == state->block_repeat_end[slot];
    if (*lc != 0) {
        (*lc)--;
        if (!one_word_body || *lc != 0) {
            state->pc = state->block_repeat_start[slot];
            return;
        }
    }
    teak_pop_block_repeat(state);
}

bool teak_service_interrupt(CPUTeakState *env) {
    TeakState *state = &env->state;
    uint32_t pending = teak_pending_interrupts(state);
    uint8_t interrupt;
    bool context_switch;

    if (state->trap_active || state->nmi_active)
        return false;
    if (state->fetch_split_pending)
        return false;
    if ((pending & BIT(TEAK_INTERRUPT_NMI)) != 0) {
        interrupt = TEAK_INTERRUPT_NMI;
        context_switch = state->nonmaskable_context;
        state->nmi_active = 1;
    } else {
        pending &= state->interrupt_mask & 7U;
        if (!state->ie || pending == 0)
            return false;
        interrupt = ctz32(pending);
        context_switch = (state->interrupt_context & BIT(interrupt)) != 0;
        state->maskable_interrupt_active = 1;
        state->ie = 0;
    }

    if (state->repeat_active) {
        state->suspended_repeat_pc = state->pc;
        state->suspended_repc = state->repc;
        state->repeat_suspended = 1;
        state->repeat_active = 0;
    }

    state->pending_interrupts &= ~BIT(interrupt);
    state->sp--;
    teak_data_write(env, state->sp, state->pc);
    if (context_switch)
        teak_context_store(state);
    state->pc = teak_interrupt_vectors[interrupt];
    return true;
}

/*
 * The cycle count already covers the whole block and all planned iterations of its repeat, cycles_left of them from
 * the accessing instruction on.
 */
static void teak_synchronize_data_access(CPUTeakState *env, uint32_t address, uint32_t cycles_left) {
    if (address - env->memory.cycle_sensitive_base >= env->memory.cycle_sensitive_size)
        return;

    uint32_t cycle = env_cpu(env)->neg.cycle_count - cycles_left;
    if (env->state.repeat_active)
        cycle -= (env->state.repc - env->repeat_stop_repc) * env->repeat_iteration_cycles;

    int32_t elapsed_cycles = cycle - env->advanced_cycles;
    if (elapsed_cycles <= 0)
        return;
    env->advanced_cycles = cycle;
    env->memory.advance_cycles(env->memory.cycle_opaque, elapsed_cycles);
}

static void teak_add_data_wait_cycles(CPUTeakState *env, uint32_t address) {
    env_cpu(env)->neg.cycle_count += env->memory.wait_cycles[(uint16_t) address / TEAK_WAIT_PAGE_WORDS];
}

uint32_t HELPER(teak_tcg_data_read_at)(void *opaque, uint32_t address, uint32_t pc, uint32_t cycles_left) {
    CPUTeakState *env = opaque;

    env->state.trace_pc = pc;
    teak_synchronize_data_access(env, address, cycles_left);
    teak_add_data_wait_cycles(env, address);
    return teak_data_read(env, address);
}

void HELPER(teak_tcg_data_write_at)(
    void *opaque,
    uint32_t address,
    uint32_t value,
    uint32_t pc,
    uint32_t cycles_left
) {
    CPUTeakState *env = opaque;

    env->state.trace_pc = pc;
    teak_synchronize_data_access(env, address, cycles_left);
    teak_add_data_wait_cycles(env, address);
    teak_data_write(env, address, value);
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): one call per Teak data access in
 * the interpreter. The JIT inlines the mapped arm of these helpers. */
QEMU_BUILD_BUG_ON(TEAK_DATA_PAGE_SHIFT != 8);
QEMU_BUILD_BUG_ON(sizeof(uint16_t *) != 8);

static inline uint32_t w64_teak_read(CPUTeakState *env, TeakDataSpace space,
                                     uint32_t address, uint32_t pc, uint32_t left)
{
    const uint16_t *page = env->data_map.read_pages[space][address >> TEAK_DATA_PAGE_SHIFT];

    return page ? page[address & (TEAK_DATA_PAGE_WORDS - 1)] :
           HELPER(teak_tcg_data_read_at)(env, address, pc, left);
}

uint32_t HELPER(w64_teak_read_all)(void *opaque, uint32_t address,
                                  uint32_t pc, uint32_t left)
{
    return w64_teak_read(opaque, TEAK_DATA_SPACE_ALL, address, pc, left);
}

uint32_t HELPER(w64_teak_read_xz)(void *opaque, uint32_t address,
                                 uint32_t pc, uint32_t left)
{
    return w64_teak_read(opaque, TEAK_DATA_SPACE_XZ, address, pc, left);
}

uint32_t HELPER(w64_teak_read_y)(void *opaque, uint32_t address,
                                uint32_t pc, uint32_t left)
{
    return w64_teak_read(opaque, TEAK_DATA_SPACE_Y, address, pc, left);
}

void HELPER(w64_teak_write)(void *opaque, uint32_t address, uint32_t value,
                            uint32_t pc, uint32_t left)
{
    CPUTeakState *env = opaque;
    uint16_t *page = env->data_map.write_pages[address >> TEAK_DATA_PAGE_SHIFT];

    if (page) {
        page[address & (TEAK_DATA_PAGE_WORDS - 1)] = value;
    } else {
        HELPER(teak_tcg_data_write_at)(env, address, value, pc, left);
    }
}

uint32_t w64_teak_data_offset(const void *target, bool *store)
{
    if (target == HELPER(w64_teak_write)) {
        *store = true;
        return offsetof(CPUTeakState, data_map.write_pages);
    }
    if (target == HELPER(w64_teak_read_all)) {
        return offsetof(CPUTeakState, data_map.read_pages[TEAK_DATA_SPACE_ALL]);
    }
    if (target == HELPER(w64_teak_read_xz)) {
        return offsetof(CPUTeakState, data_map.read_pages[TEAK_DATA_SPACE_XZ]);
    }
    if (target == HELPER(w64_teak_read_y)) {
        return offsetof(CPUTeakState, data_map.read_pages[TEAK_DATA_SPACE_Y]);
    }
    return 0;
}
#endif

void HELPER(teak_tcg_alb_memory)(
    void *opaque,
    uint32_t address,
    uint32_t mask,
    uint32_t operation,
    uint32_t pc,
    uint32_t cycles_left
) {
    CPUTeakState *env = opaque;
    TeakAlbOperation alb_operation = operation;
    uint16_t value;

    if (!teak_mapped_data_read(env, address, &value)) {
        env->state.trace_pc = pc;
        teak_synchronize_data_access(env, address, cycles_left);
        teak_add_data_wait_cycles(env, address);
        value = teak_data_read(env, address);
    }

    uint16_t result = teak_alb_result(&env->state, alb_operation, value, mask);
    if (teak_alb_modifies_operand(alb_operation) && !teak_mapped_data_write(env, address, result)) {
        teak_add_data_wait_cycles(env, address);
        teak_data_write(env, address, result);
    }
}

uint32_t HELPER(teak_tcg_program_read)(void *opaque, uint32_t address) {
    return teak_program_read(opaque, address);
}

void HELPER(teak_tcg_program_write)(void *opaque, uint32_t address, uint32_t value) {
    teak_program_write(opaque, address, value);
}

void HELPER(teak_tcg_repeat_start)(void *opaque, uint32_t resumed, uint32_t iteration_cycles) {
    CPUTeakState *env = opaque;
    CPUState *cs = env_cpu(env);
    uint32_t setup_cycles = resumed ? 0 : 1;
    uint32_t iterations = env->state.repc + 1;
    uint32_t block_start = cs->neg.cycle_count - setup_cycles - iteration_cycles;
    uint32_t remaining_cycles = cs->neg.cycle_limit - block_start - setup_cycles;
    /* A new repeat accepts interrupts only after its second iteration (rep, remark <1>). */
    uint32_t stop_iterations = MAX(DIV_ROUND_UP(remaining_cycles, iteration_cycles), resumed ? 1 : 2);

    env->repeat_iteration_cycles = iteration_cycles;
    env->repeat_stop_repc = 0;
    if (!env->state.repeat_suspended && stop_iterations < iterations)
        env->repeat_stop_repc = iterations - stop_iterations;
    cs->neg.cycle_count += (env->state.repc - env->repeat_stop_repc) * iteration_cycles;
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): let Teak budget the repeat, then
 * perform only the prefix of linear stores to mapped RAM. Leave the
 * last iteration, all MMIO and repeat completion to the translator. */
void HELPER(w64_teak_repeat_store)(void *opaque, uint32_t resumed,
                                   uint32_t cycles, uint32_t source,
                                   uint32_t reg)
{
    CPUTeakState *env = opaque;
    TeakState *s = &env->state;
    uint16_t value = s->a[source];

    HELPER(teak_tcg_repeat_start)(env, resumed, cycles);
    while (s->repc > env->repeat_stop_repc) {
        uint16_t addr = s->r[reg];
        uint16_t *page = env->data_map.write_pages[addr >> TEAK_DATA_PAGE_SHIFT];
        unsigned offset = addr & (TEAK_DATA_PAGE_WORDS - 1);
        unsigned n = MIN(TEAK_DATA_PAGE_WORDS - offset,
                         s->repc - env->repeat_stop_repc);

        if (!page) {
            break;
        }
        if ((value >> 8) == (uint8_t)value) {
            memset(page + offset, (uint8_t)value, n * sizeof(*page));
        } else {
            for (unsigned i = 0; i < n; i++) {
                page[offset + i] = value;
            }
        }
        s->r[reg] += n;
        s->repc -= n;
    }
}
#endif

void HELPER(teak_tcg_block_repeat_complete)(void *opaque, uint32_t breaks) {
    TeakState *state = opaque;

    teak_complete_block_repeat(state);
    /*
     * break cannot be the last instruction (TeakLite 4.41, break <1>). Hardware first completes the loop iteration
     * (loop back, or pop when lc is 0) and then pops one more level for the break.
     */
    if (breaks)
        teak_pop_block_repeat(state);
}

void HELPER(teak_tcg_raise_invalid)(void *opaque, uint32_t error, uint32_t address) {
    CPUTeakState *env = opaque;
    CPUState *cs = env_cpu(env);

    env->translation_error = error;
    env->translation_error_address = address;
    cs->exception_index = EXCP_HLT;
    cpu_loop_exit(cs);
}
