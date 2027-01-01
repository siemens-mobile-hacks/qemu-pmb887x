/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "cpu.h"
#include "accel/tcg/cpu-ldst.h"
#include "exec/helper-gen.h"
#include "exec/helper-proto.h"
#include "exec/target_page.h"
#include "exec/translation-block.h"
#include "exec/translator.h"
#include "tcg/tcg-op.h"

#define HELPER_H "helper.h"
#include "exec/helper-info.c.inc"
#undef HELPER_H

#define SHORT_GPR_BASE 0xF0
#define PSW_ADDR (C166_ESFR_BASE + C166_PSW)
#define SP_ADDR (C166_ESFR_BASE + C166_SP)

/* env->pc is stale: look up the next block through env. */
#define DISAS_UPDATE DISAS_TARGET_0
/* The same, but return to the main loop first. */
#define DISAS_EXIT DISAS_TARGET_1

enum C166AluOp {
    ALU_ADD,
    ALU_ADDC,
    ALU_SUB,
    ALU_SUBC,
    ALU_CMP,
    ALU_XOR,
    ALU_AND,
    ALU_OR,
};

enum C166Condition {
    CC_UC,
    CC_NET,
    CC_Z,
    CC_NZ,
    CC_V,
    CC_NV,
    CC_N,
    CC_NN,
    CC_C,
    CC_NC,
    CC_SGT,
    CC_SLE,
    CC_SLT,
    CC_SGE,
    CC_UGT,
    CC_ULE,
};

/* The conditions that only JMPA and CALLA encode. */
enum C166ExtendedCondition {
    XCC_NUSR0,
    XCC_NUSR1,
    XCC_USR0,
    XCC_USR1,
};

/* What a CoXXX function takes besides the accumulator. */
enum MacOperands {
    MAC_OPERANDS_INVALID,
    MAC_OPERANDS_NONE,
    MAC_OPERANDS_PAIR,
    MAC_OPERANDS_PAIR_MOVE,
    MAC_OPERANDS_COUNT_I,
    MAC_OPERANDS_COUNT_R,
    MAC_OPERANDS_IGNORED,
};

/* The change of a CoXXX pointer. An odd mode undoes the even mode before it. */
enum MacPointerMode {
    MAC_POINTER_INVALID,
    MAC_POINTER_KEEP,
    MAC_POINTER_ADD_2,
    MAC_POINTER_SUB_2,
    MAC_POINTER_ADD_OFFSET0,
    MAC_POINTER_SUB_OFFSET0,
    MAC_POINTER_ADD_OFFSET1,
    MAC_POINTER_SUB_OFFSET1,
};

/* The registers read by CoSTORE. */
enum MacRegister {
    MAC_REGISTER_MSW,
    MAC_REGISTER_MAH,
    MAC_REGISTER_MAS,
    MAC_REGISTER_RESERVED,
    MAC_REGISTER_MAL,
    MAC_REGISTER_MCW,
    MAC_REGISTER_MRW,
};

enum MacRepeat {
    MAC_REPEAT_NONE,
    MAC_REPEAT_USR0 = 2,
    MAC_REPEAT_USR1,
};

#define MAC_MAX_SHIFT 16

typedef struct AluFlags {
    TCGv_i32 n;
    TCGv_i32 z;
    TCGv_i32 v;
    TCGv_i32 c;
    TCGv_i32 e;
} AluFlags;

typedef struct DisasContext {
    DisasContextBase base;
    CPUC166State *env;

    uint32_t pc;
    uint32_t next_pc;

    uint32_t ext_state;
    uint32_t next_ext_state;
    uint32_t stored_ext_state;

    /* CSP can differ from the segment of pc. */
    bool is_crossed;

    /* The destination is PSW, so the result replaces the flags. */
    bool is_psw_written;
    /* The instruction does not trap at an odd address. */
    bool is_odd_word_allowed;
    bool is_signed_division;
    bool is_after_signed_division;

    /* C166_TB_OLD_BANK, C166_TB_OLD_BANK_READS or 0 for the next instruction. */
    uint32_t bank_window;
    TCGv_ptr read_bank;
    TCGv_ptr write_bank;

    /* The instruction after a write of DPPn uses the old page. */
    bool is_dpp_written;
    uint32_t written_dpp;
    bool is_dpp_old;
    uint32_t old_dpp;

    /* set_flags() only keeps the values until the instruction has written its result. */
    bool are_flags_held;
    AluFlags held_flags;
} DisasContext;

/* An operand of the 8-bit "reg" and "bitoff" address spaces. */
typedef struct ShortOperand {
    bool is_gpr;
    uint32_t index;
    uint32_t addr;
} ShortOperand;

/* The operands of an instruction with two bit addresses. */
typedef struct BitPair {
    ShortOperand target;
    uint32_t target_bit;
    TCGv_i32 target_word;
    TCGv_i32 target_value;
    TCGv_i32 source_value;
} BitPair;

typedef struct DisasCondition {
    TCGCond cond;
    TCGv_i32 value;
} DisasCondition;

static TCGv_i32 cpu_pc;
static TCGv_i32 cpu_sp;
static TCGv_i32 cc_n;
static TCGv_i32 cc_c;
static TCGv_i32 cc_v;
static TCGv_i32 cc_z;
static TCGv_i32 cc_e;
static TCGv_ptr cpu_gpr;

void c166_cpu_tcg_init(void) {
    cpu_pc = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, pc), "pc");
    cpu_sp = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, sp), "sp");
    cc_n = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, cc_n), "cc_n");
    cc_c = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, cc_c), "cc_c");
    cc_v = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, cc_v), "cc_v");
    cc_z = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, cc_z), "cc_z");
    cc_e = tcg_global_mem_new_i32(tcg_env, offsetof(CPUC166State, cc_e), "cc_e");
    cpu_gpr = tcg_global_mem_new_ptr(tcg_env, offsetof(CPUC166State, gpr), "gpr");
}

static void set_block_flag(uint32_t flag, bool is_set) {
    TCGv_i32 flags = tcg_temp_new_i32();

    tcg_gen_ld_i32(flags, tcg_env, offsetof(CPUC166State, block_flags));
    if (is_set) {
        tcg_gen_ori_i32(flags, flags, flag);
    } else {
        tcg_gen_andi_i32(flags, flags, ~flag);
    }
    tcg_gen_st_i32(flags, tcg_env, offsetof(CPUC166State, block_flags));
}

static uint32_t next_word(DisasContext *ctx) {
    uint32_t pc = ctx->next_pc;

    ctx->base.pc_next += 2;
    ctx->next_pc = c166_advance_pc(ctx->env->model, pc, 2);
    if ((ctx->next_pc ^ pc) >> 16) {
        ctx->is_crossed = true;
        set_block_flag(C166_TB_CROSSED, true);
    }
    if (pc < ctx->base.pc_first)
        return cpu_ldw_code_mmu(ctx->env, pc, make_memop_idx(MO_LEUW, MMU_CODE_IDX), 0);
    return translator_lduw_end(ctx->env, &ctx->base, pc, MO_LE);
}

#include "decode-insn.c.inc"

static uint32_t operand_size(bool is_byte) {
    return is_byte ? 1 : 2;
}

static MemOp operand_memop(bool is_byte) {
    return is_byte ? MO_UB : MO_LEUW | MO_ALIGN;
}

static void raise_class_b(DisasContext *ctx, uint32_t flag) {
    gen_helper_raise_class_b(tcg_env, tcg_constant_i32(flag));
    ctx->base.is_jmp = DISAS_NORETURN;
}

/* General purpose registers */

/* After a write of CP one instruction uses the old bank, and the next one still reads its sources there. */
static void select_banks(DisasContext *ctx) {
    ctx->read_bank = cpu_gpr;
    ctx->write_bank = cpu_gpr;
    if (!ctx->bank_window)
        return;

    ctx->read_bank = tcg_temp_new_ptr();
    tcg_gen_ld_ptr(ctx->read_bank, tcg_env, offsetof(CPUC166State, old_gpr));
    set_block_flag(ctx->bank_window, false);
    if (ctx->bank_window == C166_TB_OLD_BANK) {
        ctx->write_bank = ctx->read_bank;
        ctx->bank_window = C166_TB_OLD_BANK_READS;
        set_block_flag(ctx->bank_window, true);
    } else {
        ctx->bank_window = 0;
    }
}

static TCGv_i32 load_bank(TCGv_ptr bank, uint32_t n, bool is_byte) {
    TCGv_i32 value = tcg_temp_new_i32();

    if (is_byte) {
        tcg_gen_ld8u_i32(value, bank, n);
        return value;
    }
    tcg_gen_ld16u_i32(value, bank, n * 2);
    if (HOST_BIG_ENDIAN)
        tcg_gen_bswap16_i32(value, value, TCG_BSWAP_IZ | TCG_BSWAP_OZ);
    return value;
}

static TCGv_i32 load_gpr(DisasContext *ctx, uint32_t n) {
    return load_bank(ctx->read_bank, n, false);
}

static TCGv_i32 load_gpr_sized(DisasContext *ctx, uint32_t n, bool is_byte) {
    return load_bank(ctx->read_bank, n, is_byte);
}

/* The core reads an operand that the instruction changes, or a register to store, later than the other sources. */
static TCGv_i32 load_changed_gpr(DisasContext *ctx, uint32_t n, bool is_byte) {
    return load_bank(ctx->write_bank, n, is_byte);
}

static void store_gpr(DisasContext *ctx, uint32_t n, TCGv_i32 value) {
    if (HOST_BIG_ENDIAN) {
        TCGv_i32 swapped = tcg_temp_new_i32();
        tcg_gen_bswap16_i32(swapped, value, 0);
        value = swapped;
    }
    tcg_gen_st16_i32(value, ctx->write_bank, n * 2);
}

static void store_gpr_sized(DisasContext *ctx, uint32_t n, TCGv_i32 value, bool is_byte) {
    if (is_byte) {
        tcg_gen_st8_i32(value, ctx->write_bank, n);
    } else {
        store_gpr(ctx, n, value);
    }
}

static void advance_pointer(DisasContext *ctx, uint32_t n, TCGv_i32 pointer, int step) {
    TCGv_i32 advanced = tcg_temp_new_i32();

    tcg_gen_addi_i32(advanced, pointer, step);
    store_gpr(ctx, n, advanced);
}

/* A taken jump refills the pipeline. */
static void end_bank_window(DisasContext *ctx) {
    if (ctx->bank_window)
        set_block_flag(ctx->bank_window, false);
}

/* The new bank is ready before the last cycle of a long instruction. */
static void finish_long_instruction(DisasContext *ctx) {
    ctx->write_bank = cpu_gpr;
    end_bank_window(ctx);
    ctx->bank_window = 0;
}

/* Data memory */

static TCGv_i32 load_env(uint32_t offset) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld_i32(value, tcg_env, offset);
    return value;
}

static uint32_t ext_mode(const DisasContext *ctx) {
    return (ctx->ext_state & C166_EXT_MODE) >> C166_EXT_MODE_SHIFT;
}

static TCGv_i32 load_dpp_base(DisasContext *ctx, uint32_t index) {
    if (ctx->is_dpp_old && index == ctx->old_dpp)
        return load_env(offsetof(CPUC166State, old_dpp_base));
    return load_env(offsetof(CPUC166State, dpp_base[index]));
}

/* Extends a 16-bit data pointer with DPPn or the EXT page or segment. */
static TCGv_i32 extend_pointer(DisasContext *ctx, TCGv_i32 pointer) {
    TCGv_i32 addr = tcg_temp_new_i32();

    switch (ext_mode(ctx)) {
        case C166_EXT_SEGMENT:
            tcg_gen_or_i32(addr, pointer, load_env(offsetof(CPUC166State, ext_base)));
            break;
        case C166_EXT_PAGE:
            tcg_gen_andi_i32(addr, pointer, 0x3FFF);
            tcg_gen_or_i32(addr, addr, load_env(offsetof(CPUC166State, ext_base)));
            break;
        default: {
            TCGv_ptr dpp = tcg_temp_new_ptr();
            TCGv_i32 base = tcg_temp_new_i32();
            TCGv_i32 index = tcg_temp_new_i32();

            tcg_gen_extract_i32(index, pointer, 14, 2);
            tcg_gen_shli_i32(base, index, 2);
            tcg_gen_ext_i32_ptr(dpp, base);
            tcg_gen_add_ptr(dpp, dpp, tcg_env);
            tcg_gen_ld_i32(base, dpp, offsetof(CPUC166State, dpp_base));
            if (ctx->is_dpp_old) {
                TCGv_i32 old = load_env(offsetof(CPUC166State, old_dpp_base));
                tcg_gen_movcond_i32(TCG_COND_EQ, base, index, tcg_constant_i32(ctx->old_dpp), old, base);
            }
            tcg_gen_andi_i32(addr, pointer, 0x3FFF);
            tcg_gen_or_i32(addr, addr, base);
            break;
        }
    }
    return addr;
}

static TCGv_i32 extend_address(DisasContext *ctx, uint32_t mem) {
    TCGv_i32 addr = tcg_temp_new_i32();

    switch (ext_mode(ctx)) {
        case C166_EXT_SEGMENT:
            tcg_gen_ori_i32(addr, load_env(offsetof(CPUC166State, ext_base)), mem);
            break;
        case C166_EXT_PAGE:
            tcg_gen_ori_i32(addr, load_env(offsetof(CPUC166State, ext_base)), mem & 0x3FFF);
            break;
        default:
            tcg_gen_ori_i32(addr, load_dpp_base(ctx, mem >> 14), mem & 0x3FFF);
            break;
    }
    return addr;
}

static TCGv_i32 load_data(TCGv_i32 addr, bool is_byte) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_qemu_ld_i32(value, addr, MMU_DATA_IDX, operand_memop(is_byte));
    return value;
}

static void store_data(TCGv_i32 addr, TCGv_i32 value, bool is_byte) {
    tcg_gen_qemu_st_i32(value, addr, MMU_DATA_IDX, operand_memop(is_byte));
}

/* An operand of an instruction, its address can be odd. */
static TCGv_i32 load_operand(DisasContext *ctx, TCGv_i32 addr, bool is_byte) {
    if (is_byte || !(ctx->base.tb->flags & C166_TB_ODD_WORD))
        return load_data(addr, is_byte);

    TCGv_i32 value = tcg_temp_new_i32();
    gen_helper_load_word(value, tcg_env, addr);
    return value;
}

static TCGv_i32 load_direct_operand(DisasContext *ctx, TCGv_i32 addr, bool is_byte) {
    if (is_byte || !(ctx->base.tb->flags & C166_TB_ODD_WORD))
        return load_data(addr, is_byte);

    TCGv_i32 value = tcg_temp_new_i32();
    gen_helper_load_direct_word(value, tcg_env, addr, tcg_constant_i32(ctx->next_pc));
    return value;
}

static void store_operand(DisasContext *ctx, TCGv_i32 addr, TCGv_i32 value, bool is_byte) {
    if (is_byte || !(ctx->base.tb->flags & C166_TB_ODD_WORD)) {
        store_data(addr, value, is_byte);
    } else {
        gen_helper_store_word(tcg_env, addr, value);
    }
}

/* Short addressing */

static ShortOperand make_short(uint32_t reg, uint32_t addr) {
    return (ShortOperand) { .is_gpr = reg >= SHORT_GPR_BASE, .index = reg - SHORT_GPR_BASE, .addr = addr };
}

static ShortOperand decode_reg(DisasContext *ctx, uint32_t reg) {
    uint32_t base = ctx->ext_state & C166_EXT_ESFR ? C166_ESFR_BASE : C166_SFR_BASE;

    return make_short(reg, base + reg * 2);
}

static ShortOperand decode_bitoff(DisasContext *ctx, uint32_t bitoff) {
    bool is_extended = ctx->ext_state & C166_EXT_ESFR;

    if (bitoff < 0x80 && !(is_extended && ctx->env->model->extends_bit_ram))
        return make_short(bitoff, C166_BIT_RAM_BASE + bitoff * 2);
    return decode_reg(ctx, bitoff);
}

static void set_mdriu(void) {
    TCGv_i32 mdc = load_env(offsetof(CPUC166State, mdc));

    tcg_gen_ori_i32(mdc, mdc, C166_MDC_MDRIU);
    tcg_gen_st_i32(mdc, tcg_env, offsetof(CPUC166State, mdc));
}

static TCGv_i32 load_mdl(DisasContext *ctx) {
    TCGv_i32 mdc = load_env(offsetof(CPUC166State, mdc));

    tcg_gen_andi_i32(mdc, mdc, ~C166_MDC_MDRIU);
    tcg_gen_st_i32(mdc, tcg_env, offsetof(CPUC166State, mdc));

    TCGv_i32 mdl = load_env(offsetof(CPUC166State, mdl));
    if (ctx->is_after_signed_division && ctx->env->model->corrupts_division_overflow)
        tcg_gen_or_i32(cc_v, cc_v, mdl);
    return mdl;
}

static TCGv_i32 load_sfr(DisasContext *ctx, uint32_t addr) {
    uint32_t reg = addr - C166_ESFR_BASE;
    TCGv_i32 value;

    if (!c166_has_csfr(ctx->env->model, reg))
        return load_data(tcg_constant_i32(addr), false);

    switch (reg) {
        case C166_ZEROS:
            return tcg_constant_i32(0);
        case C166_ONES:
            return tcg_constant_i32(0xFFFF);
        case C166_MDL:
            return load_mdl(ctx);
        case C166_MDH:
            return load_env(offsetof(CPUC166State, mdh));
        default:
            value = tcg_temp_new_i32();
            gen_helper_read_csfr(value, tcg_env, tcg_constant_i32(reg));
            return value;
    }
}

/* A write that can enable an interrupt or a trap, or that moves the internal ROM, ends the block. */
static void store_sfr(DisasContext *ctx, uint32_t addr, TCGv_i32 value) {
    uint32_t reg = addr - C166_ESFR_BASE;
    TCGv_i32 field = tcg_temp_new_i32();

    if (!c166_has_csfr(ctx->env->model, reg)) {
        store_data(tcg_constant_i32(addr), value, false);
        if (addr < C166_IRAM_BASE || addr >= C166_IRAM_END)
            ctx->base.is_jmp = DISAS_UPDATE;
        return;
    }

    switch (reg) {
        case C166_DPP0:
        case C166_DPP1:
        case C166_DPP2:
        case C166_DPP3:
            if (ctx->env->model->delays_pointers) {
                ctx->is_dpp_written = true;
                ctx->written_dpp = (reg - C166_DPP0) / 2;
                TCGv_i32 old = load_env(offsetof(CPUC166State, dpp_base[ctx->written_dpp]));
                tcg_gen_st_i32(old, tcg_env, offsetof(CPUC166State, old_dpp_base));
            }
            tcg_gen_andi_i32(field, value, C166_DPP_PN);
            tcg_gen_shli_i32(field, field, 14);
            tcg_gen_st_i32(field, tcg_env, offsetof(CPUC166State, dpp_base[(reg - C166_DPP0) / 2]));
            break;
        case C166_MDL:
            tcg_gen_st_i32(value, tcg_env, offsetof(CPUC166State, mdl));
            set_mdriu();
            break;
        case C166_MDH:
            tcg_gen_st_i32(value, tcg_env, offsetof(CPUC166State, mdh));
            set_mdriu();
            break;
        case C166_CP:
        case C166_PSW:
        case C166_SYSCON:
        case C166_CPUCON1:
        case C166_TFR:
            ctx->base.is_jmp = DISAS_UPDATE;
            /* fall through */
        default:
            gen_helper_write_csfr(tcg_env, tcg_constant_i32(reg), value);
            break;
    }
}

static TCGv_i32 load_short(DisasContext *ctx, ShortOperand operand) {
    return operand.is_gpr ? load_gpr(ctx, operand.index) : load_sfr(ctx, operand.addr);
}

static void store_short(DisasContext *ctx, ShortOperand operand, TCGv_i32 value) {
    if (operand.is_gpr) {
        store_gpr(ctx, operand.index, value);
    } else {
        store_sfr(ctx, operand.addr, value);
    }
}

static TCGv_i32 load_short_sized(DisasContext *ctx, ShortOperand operand, bool is_byte) {
    if (!is_byte)
        return load_short(ctx, operand);
    if (operand.is_gpr)
        return load_gpr_sized(ctx, operand.index, true);

    TCGv_i32 value = tcg_temp_new_i32();
    tcg_gen_ext8u_i32(value, load_sfr(ctx, operand.addr));
    return value;
}

static void store_sfr_byte(DisasContext *ctx, uint32_t addr, TCGv_i32 value) {
    const C166Model *model = ctx->env->model;

    if (model->clears_sfr_byte || addr == PSW_ADDR) {
        store_sfr(ctx, addr, value);
    } else if (c166_has_csfr(model, addr - C166_ESFR_BASE)) {
        TCGv_i32 merged = tcg_temp_new_i32();
        tcg_gen_deposit_i32(merged, load_sfr(ctx, addr), value, 0, 8);
        store_sfr(ctx, addr, merged);
    } else {
        store_data(tcg_constant_i32(addr), value, true);
        ctx->base.is_jmp = DISAS_UPDATE;
    }
}

static void store_short_sized(DisasContext *ctx, ShortOperand operand, TCGv_i32 value, bool is_byte) {
    if (operand.is_gpr) {
        store_gpr_sized(ctx, operand.index, value, is_byte);
    } else if (is_byte) {
        store_sfr_byte(ctx, operand.addr, value);
    } else {
        store_sfr(ctx, operand.addr, value);
    }
}

static void select_destination(DisasContext *ctx, ShortOperand operand) {
    ctx->is_psw_written = !operand.is_gpr && operand.addr == PSW_ADDR;
}

/* Flags */

static void set_flags(DisasContext *ctx, TCGv_i32 n, TCGv_i32 z, TCGv_i32 v, TCGv_i32 c, TCGv_i32 e) {
    if (ctx->is_psw_written)
        return;
    if (ctx->are_flags_held) {
        ctx->held_flags = (AluFlags) { n, z, v, c, e };
        return;
    }
    tcg_gen_mov_i32(cc_n, n);
    tcg_gen_mov_i32(cc_z, z);
    tcg_gen_mov_i32(cc_v, v);
    tcg_gen_mov_i32(cc_c, c);
    tcg_gen_mov_i32(cc_e, e);
}

/* Moves the sign bit of the operand to bit 15. */
static TCGv_i32 align_sign(TCGv_i32 value, bool is_byte) {
    if (!is_byte)
        return value;

    TCGv_i32 aligned = tcg_temp_new_i32();
    tcg_gen_shli_i32(aligned, value, 8);
    return aligned;
}

/* Returns zero when the value is the lowest negative number. */
static TCGv_i32 test_end_of_table(TCGv_i32 value, bool is_byte) {
    TCGv_i32 difference = tcg_temp_new_i32();

    tcg_gen_xori_i32(difference, value, is_byte ? 0x80 : 0x8000);
    return difference;
}

static void set_move_flags(DisasContext *ctx, TCGv_i32 value, bool is_byte) {
    if (ctx->is_psw_written)
        return;
    tcg_gen_mov_i32(cc_n, align_sign(value, is_byte));
    tcg_gen_mov_i32(cc_z, value);
    tcg_gen_mov_i32(cc_e, test_end_of_table(value, is_byte));
}

static void set_result_flags(DisasContext *ctx, TCGv_i32 value) {
    TCGv_i32 zero = tcg_constant_i32(0);

    set_flags(ctx, value, value, zero, zero, tcg_constant_i32(1));
}

static void set_bit_flags(DisasContext *ctx, TCGv_i32 bit) {
    TCGv_i32 zero = tcg_constant_i32(0);
    TCGv_i32 n = tcg_temp_new_i32();

    tcg_gen_shli_i32(n, bit, 15);
    set_flags(ctx, n, bit, zero, zero, tcg_constant_i32(1));
}

static DisasCondition invert_flag_condition(DisasCondition condition) {
    condition.cond = tcg_invert_cond(condition.cond);
    return condition;
}

static DisasCondition test_flag(TCGCond cond, TCGv_i32 flag) {
    return (DisasCondition) { .cond = cond, .value = flag };
}

static DisasCondition test_sign(TCGCond cond, TCGv_i32 value) {
    TCGv_i32 sign = tcg_temp_new_i32();

    tcg_gen_andi_i32(sign, value, 0x8000);
    return test_flag(cond, sign);
}

/* Z | (N ^ V) */
static DisasCondition test_signed_less_or_equal(void) {
    TCGv_i32 less = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_xor_i32(less, cc_n, cc_v);
    tcg_gen_extract_i32(less, less, 15, 1);
    tcg_gen_setcondi_i32(TCG_COND_EQ, result, cc_z, 0);
    tcg_gen_or_i32(result, result, less);
    return test_flag(TCG_COND_NE, result);
}

/* C | Z */
static DisasCondition test_unsigned_less_or_equal(void) {
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_setcondi_i32(TCG_COND_EQ, result, cc_z, 0);
    tcg_gen_or_i32(result, result, cc_c);
    return test_flag(TCG_COND_NE, result);
}

/* Z | E */
static DisasCondition test_equal_or_end_of_table(void) {
    TCGv_i32 end = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_setcondi_i32(TCG_COND_EQ, end, cc_e, 0);
    tcg_gen_setcondi_i32(TCG_COND_EQ, result, cc_z, 0);
    tcg_gen_or_i32(result, result, end);
    return test_flag(TCG_COND_NE, result);
}

static DisasCondition test_signed_less(TCGCond cond) {
    TCGv_i32 less = tcg_temp_new_i32();

    tcg_gen_xor_i32(less, cc_n, cc_v);
    return test_sign(cond, less);
}

static DisasCondition test_condition(enum C166Condition code) {
    switch (code) {
        case CC_UC:
            break;
        case CC_NET:
            return invert_flag_condition(test_equal_or_end_of_table());
        case CC_Z:
            return test_flag(TCG_COND_EQ, cc_z);
        case CC_NZ:
            return test_flag(TCG_COND_NE, cc_z);
        case CC_V:
            return test_sign(TCG_COND_NE, cc_v);
        case CC_NV:
            return test_sign(TCG_COND_EQ, cc_v);
        case CC_N:
            return test_sign(TCG_COND_NE, cc_n);
        case CC_NN:
            return test_sign(TCG_COND_EQ, cc_n);
        case CC_C:
            return test_flag(TCG_COND_NE, cc_c);
        case CC_NC:
            return test_flag(TCG_COND_EQ, cc_c);
        case CC_SGT:
            return invert_flag_condition(test_signed_less_or_equal());
        case CC_SLE:
            return test_signed_less_or_equal();
        case CC_SLT:
            return test_signed_less(TCG_COND_NE);
        case CC_SGE:
            return test_signed_less(TCG_COND_EQ);
        case CC_UGT:
            return invert_flag_condition(test_unsigned_less_or_equal());
        case CC_ULE:
            return test_unsigned_less_or_equal();
    }
    return test_flag(TCG_COND_ALWAYS, tcg_constant_i32(0));
}

/* Control transfer */

static uint32_t advance_ext_state(uint32_t state) {
    uint32_t count = state & C166_EXT_COUNT;

    return count > 1 ? state - 1 : 0;
}

/* The cycles beyond those of a simple instruction, for code in the internal program memory. */
#define JUMP_CYCLES 2
#define LOAD_DISPLACED_CYCLES 2
#define MULTIPLY_CYCLES 8
#define DIVIDE_CYCLES 18

static void count_cycles(DisasContext *ctx, uint32_t cycles, bool is_dynamic) {
    if (ctx->env->model->has_state_times && (tb_cflags(ctx->base.tb) & CF_COUNT_CYCLES))
        translator_count_cycles(&ctx->base, cycles, is_dynamic);
}

static void store_ext_state(DisasContext *ctx) {
    if (ctx->next_ext_state != ctx->stored_ext_state) {
        tcg_gen_st_i32(tcg_constant_i32(ctx->next_ext_state), tcg_env, offsetof(CPUC166State, ext_state));
    }
}

/* The delays can end in this block, so the next one can have other flags. */
static bool is_counted(const DisasContext *ctx) {
    return ctx->base.tb->flags & C166_TB_COUNTED;
}

static void goto_tb(DisasContext *ctx, unsigned slot, uint32_t target) {
    store_ext_state(ctx);
    if (!is_counted(ctx) && translator_use_goto_tb(&ctx->base, target)) {
        tcg_gen_goto_tb(slot);
        tcg_gen_movi_i32(cpu_pc, target);
        tcg_gen_exit_tb(ctx->base.tb, slot);
    } else {
        tcg_gen_movi_i32(cpu_pc, target);
        tcg_gen_lookup_and_goto_ptr();
    }
}

static TCGv_i32 add_odd_word_flag(TCGv_i32 flags) {
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_ld8u_i32(result, tcg_env, offsetof(CPUC166State, is_operand_illegal));
    tcg_gen_muli_i32(result, result, C166_TFR_ILLOPA);
    tcg_gen_or_i32(result, result, flags);
    return result;
}

/* Traps when an implicit push or pop has moved SP past a limit. */
static void check_stack_limit(DisasContext *ctx, uint32_t flag, TCGv_i32 target) {
    bool is_overflow = flag == C166_TFR_STKOF;
    TCGv_i32 limit = load_env(is_overflow ? offsetof(CPUC166State, stkov) : offsetof(CPUC166State, stkun));
    TCGLabel *valid = gen_new_label();

    tcg_gen_brcond_i32(is_overflow ? TCG_COND_GEU : TCG_COND_LEU, cpu_sp, limit, valid);
    TCGv_i32 flags = tcg_constant_i32(flag);
    if (ctx->base.tb->flags & C166_TB_ODD_WORD)
        flags = add_odd_word_flag(flags);
    store_ext_state(ctx);
    tcg_gen_mov_i32(cpu_pc, target);
    gen_helper_raise_stack_trap(tcg_env, flags);
    gen_set_label(valid);
}

static void jump(DisasContext *ctx, unsigned slot, uint32_t target) {
    end_bank_window(ctx);
    if (target & 1) {
        gen_helper_illegal_jump(tcg_env, tcg_constant_i32(target));
    } else {
        goto_tb(ctx, slot, target);
    }
    ctx->base.is_jmp = DISAS_NORETURN;
}

static void jump_indirect(DisasContext *ctx, TCGv_i32 target) {
    TCGLabel *valid = gen_new_label();

    end_bank_window(ctx);
    tcg_gen_brcondi_i32(TCG_COND_TSTEQ, target, 1, valid);
    gen_helper_illegal_jump(tcg_env, target);
    gen_set_label(valid);
    store_ext_state(ctx);
    tcg_gen_mov_i32(cpu_pc, target);
    tcg_gen_lookup_and_goto_ptr();
    ctx->base.is_jmp = DISAS_NORETURN;
}

static uint32_t near_target(DisasContext *ctx, uint32_t ip) {
    return c166_make_pc(ctx->pc >> 16, ip);
}

static uint32_t relative_target(DisasContext *ctx, int rel) {
    return near_target(ctx, ctx->next_pc + rel * 2);
}

static TCGv_i32 indirect_target(DisasContext *ctx, TCGv_i32 ip) {
    TCGv_i32 target = tcg_temp_new_i32();

    if (ctx->is_crossed) {
        tcg_gen_deposit_i32(target, ip, load_env(offsetof(CPUC166State, csp)), 16, 8);
        set_block_flag(C166_TB_CROSSED, false);
    } else {
        tcg_gen_ori_i32(target, ip, ctx->pc & 0xFF0000);
    }
    return target;
}

/* Starts the code for a false condition, ends with skip_end(). */
static TCGLabel *skip_unless(DisasContext *ctx, DisasCondition condition, uint32_t cycles) {
    TCGLabel *skipped = gen_new_label();

    if (condition.cond != TCG_COND_ALWAYS)
        tcg_gen_brcondi_i32(tcg_invert_cond(condition.cond), condition.value, 0, skipped);
    count_cycles(ctx, cycles, condition.cond != TCG_COND_ALWAYS);
    return skipped;
}

static void skip_end(DisasContext *ctx, DisasCondition condition, TCGLabel *skipped) {
    if (condition.cond != TCG_COND_ALWAYS) {
        ctx->next_ext_state = advance_ext_state(ctx->ext_state);
        gen_set_label(skipped);
        goto_tb(ctx, 1, ctx->next_pc);
    }
}

static void jump_if(DisasContext *ctx, DisasCondition condition, uint32_t target) {
    TCGLabel *skipped = skip_unless(ctx, condition, JUMP_CYCLES);

    jump(ctx, 0, target);
    skip_end(ctx, condition, skipped);
}

/* Starts the taken path of a jump that some cores do not count in an ATOMIC or EXT sequence. */
static void begin_uncounted_jump(DisasContext *ctx) {
    if (!ctx->env->model->skips_taken_jumps || !ctx->ext_state)
        return;

    ctx->next_ext_state = ctx->ext_state;
}

/* After a bit jump at the end of a sequence only the page or segment stays active. */
static void begin_uncounted_bit_jump(DisasContext *ctx) {
    begin_uncounted_jump(ctx);
    if (ctx->env->model->skips_taken_jumps && (ctx->ext_state & C166_EXT_COUNT) == 1) {
        ctx->next_ext_state &= ~C166_EXT_ESFR;
        set_block_flag(C166_TB_UNLOCKED, true);
    }
}

static void jump_if_bit(DisasContext *ctx, DisasCondition condition, uint32_t target) {
    TCGLabel *skipped = skip_unless(ctx, condition, ctx->env->model->bit_jump_cycles);

    begin_uncounted_bit_jump(ctx);
    jump(ctx, 0, target);
    skip_end(ctx, condition, skipped);
}

/* System stack */

static TCGv_i32 stack_address(TCGv_i32 sp) {
    TCGv_i32 addr = tcg_temp_new_i32();

    tcg_gen_and_i32(addr, sp, load_env(offsetof(CPUC166State, stack_mask)));
    tcg_gen_or_i32(addr, addr, load_env(offsetof(CPUC166State, stack_base)));
    return addr;
}

static TCGv_i32 offset_sp(int offset) {
    TCGv_i32 sp = tcg_temp_new_i32();

    tcg_gen_addi_i32(sp, cpu_sp, offset);
    tcg_gen_andi_i32(sp, sp, 0x0FFE);
    tcg_gen_ori_i32(sp, sp, 0xF000);
    return sp;
}

static void push(TCGv_i32 value) {
    TCGv_i32 sp = offset_sp(-2);

    store_data(stack_address(sp), value, false);
    tcg_gen_mov_i32(cpu_sp, sp);
}

static TCGv_i32 pop(void) {
    TCGv_i32 value = load_data(stack_address(cpu_sp), false);

    tcg_gen_mov_i32(cpu_sp, offset_sp(2));
    return value;
}

static TCGv_i32 next_ip(DisasContext *ctx) {
    return tcg_constant_i32(ctx->next_pc & 0xFFFF);
}

static void push_return_ip(DisasContext *ctx, TCGv_i32 ip, TCGv_i32 target) {
    bool is_jump_first = ctx->env->model->jumps_before_overflow_trap;

    push(ip);
    check_stack_limit(ctx, C166_TFR_STKOF, is_jump_first ? target : tcg_constant_i32(ctx->next_pc));
}

static void call(DisasContext *ctx, uint32_t target) {
    push_return_ip(ctx, next_ip(ctx), tcg_constant_i32(target));
    jump(ctx, 0, target);
}

static void call_indirect(DisasContext *ctx, TCGv_i32 ip) {
    TCGv_i32 target = indirect_target(ctx, ip);

    push_return_ip(ctx, next_ip(ctx), target);
    jump_indirect(ctx, target);
}

static void call_near(DisasContext *ctx, uint32_t ip) {
    if (ctx->is_crossed) {
        call_indirect(ctx, tcg_constant_i32(ip));
    } else {
        call(ctx, near_target(ctx, ip));
    }
}

/* ALU */

static TCGv_i32 add(DisasContext *ctx, TCGv_i32 a, TCGv_i32 b, bool with_carry, bool is_byte) {
    TCGv_i32 sum = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();
    TCGv_i32 zero = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();
    TCGv_i32 operands = tcg_temp_new_i32();
    uint32_t width = is_byte ? 8 : 16;

    tcg_gen_add_i32(sum, a, b);
    if (with_carry)
        tcg_gen_add_i32(sum, sum, cc_c);
    tcg_gen_extract_i32(result, sum, 0, width);
    tcg_gen_extract_i32(carry, sum, width, 1);
    tcg_gen_xor_i32(overflow, sum, a);
    tcg_gen_xor_i32(operands, a, b);
    tcg_gen_andc_i32(overflow, overflow, operands);
    tcg_gen_mov_i32(zero, result);
    if (with_carry)
        tcg_gen_or_i32(zero, zero, cc_z);
    overflow = align_sign(overflow, is_byte);
    set_flags(ctx, align_sign(sum, is_byte), zero, overflow, carry, test_end_of_table(b, is_byte));
    return result;
}

static TCGv_i32 subtract(DisasContext *ctx, TCGv_i32 a, TCGv_i32 b, bool with_carry, bool is_byte) {
    TCGv_i32 difference = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();
    TCGv_i32 zero = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();
    TCGv_i32 operands = tcg_temp_new_i32();
    uint32_t width = is_byte ? 8 : 16;

    tcg_gen_sub_i32(difference, a, b);
    if (with_carry)
        tcg_gen_sub_i32(difference, difference, cc_c);
    tcg_gen_extract_i32(result, difference, 0, width);
    tcg_gen_extract_i32(carry, difference, width, 1);
    tcg_gen_xor_i32(overflow, difference, a);
    tcg_gen_xor_i32(operands, a, b);
    tcg_gen_and_i32(overflow, overflow, operands);
    tcg_gen_mov_i32(zero, result);
    if (with_carry)
        tcg_gen_or_i32(zero, zero, cc_z);
    overflow = align_sign(overflow, is_byte);
    set_flags(ctx, align_sign(difference, is_byte), zero, overflow, carry, test_end_of_table(b, is_byte));
    return result;
}

static void set_logic_flags(DisasContext *ctx, TCGv_i32 result, TCGv_i32 source, bool is_byte) {
    TCGv_i32 zero = tcg_constant_i32(0);

    set_flags(ctx, align_sign(result, is_byte), result, zero, zero, test_end_of_table(source, is_byte));
}

static TCGv_i32 execute_alu(DisasContext *ctx, enum C166AluOp op, TCGv_i32 a, TCGv_i32 b, bool is_byte) {
    TCGv_i32 result = tcg_temp_new_i32();

    switch (op) {
        case ALU_ADD:
        case ALU_ADDC:
            return add(ctx, a, b, op == ALU_ADDC, is_byte);
        case ALU_SUB:
        case ALU_SUBC:
        case ALU_CMP:
            return subtract(ctx, a, b, op == ALU_SUBC, is_byte);
        case ALU_XOR:
            tcg_gen_xor_i32(result, a, b);
            break;
        case ALU_AND:
            tcg_gen_and_i32(result, a, b);
            break;
        case ALU_OR:
            tcg_gen_or_i32(result, a, b);
            break;
    }
    set_logic_flags(ctx, result, b, is_byte);
    return result;
}

static void check_sp_change(DisasContext *ctx, enum C166AluOp op) {
    if (op > ALU_SUBC)
        return;

    gen_helper_check_sp_change(tcg_env);
    ctx->base.is_jmp = DISAS_UPDATE;
}

static bool execute_alu_gpr(DisasContext *ctx, enum C166AluOp op, uint32_t n, TCGv_i32 a, TCGv_i32 b, bool is_byte) {
    TCGv_i32 result = execute_alu(ctx, op, a, b, is_byte);

    if (op != ALU_CMP)
        store_gpr_sized(ctx, n, result, is_byte);
    return true;
}

static bool execute_alu_reg(DisasContext *ctx, enum C166AluOp op, uint32_t reg, TCGv_i32 b, bool is_byte) {
    ShortOperand operand = decode_reg(ctx, reg);
    TCGv_i32 a = load_short_sized(ctx, operand, is_byte);

    if (op == ALU_CMP) {
        execute_alu(ctx, op, a, b, is_byte);
        return true;
    }

    select_destination(ctx, operand);
    store_short_sized(ctx, operand, execute_alu(ctx, op, a, b, is_byte), is_byte);
    if (!operand.is_gpr && operand.addr == SP_ADDR)
        check_sp_change(ctx, op);
    return true;
}

static TCGv_i32 immediate(uint32_t value, bool is_byte) {
    return tcg_constant_i32(is_byte ? value & 0xFF : value);
}

static bool trans_ALU_rr(DisasContext *ctx, arg_ALU_rr *a) {
    TCGv_i32 value = load_changed_gpr(ctx, a->n, a->byte);

    return execute_alu_gpr(ctx, a->op, a->n, value, load_gpr_sized(ctx, a->m, a->byte), a->byte);
}

static bool trans_ALU_rd(DisasContext *ctx, arg_ALU_rd *a) {
    return execute_alu_gpr(ctx, a->op, a->n, load_changed_gpr(ctx, a->n, a->byte), tcg_constant_i32(a->imm), a->byte);
}

static bool trans_ALU_rind(DisasContext *ctx, arg_ALU_rind *a) {
    TCGv_i32 value = load_changed_gpr(ctx, a->n, a->byte);
    TCGv_i32 b = load_operand(ctx, extend_pointer(ctx, load_gpr(ctx, a->m)), a->byte);

    return execute_alu_gpr(ctx, a->op, a->n, value, b, a->byte);
}

/* The pointer can be the destination too: the result of its old value replaces the advanced one. */
static bool trans_ALU_rpost(DisasContext *ctx, arg_ALU_rpost *a) {
    TCGv_i32 value = load_changed_gpr(ctx, a->n, a->byte);
    TCGv_i32 pointer = load_gpr(ctx, a->m);
    TCGv_i32 b = load_operand(ctx, extend_pointer(ctx, pointer), a->byte);

    advance_pointer(ctx, a->m, pointer, operand_size(a->byte));
    return execute_alu_gpr(ctx, a->op, a->n, value, b, a->byte);
}

static bool trans_ALU_rm(DisasContext *ctx, arg_ALU_rm *a) {
    TCGv_i32 b = load_direct_operand(ctx, extend_address(ctx, a->mem), a->byte);

    return execute_alu_reg(ctx, a->op, a->r, b, a->byte);
}

static bool trans_ALU_ri(DisasContext *ctx, arg_ALU_ri *a) {
    return execute_alu_reg(ctx, a->op, a->r, immediate(a->imm, a->byte), a->byte);
}

static bool trans_ALU_mr(DisasContext *ctx, arg_ALU_mr *a) {
    if (a->op == ALU_CMP)
        return false;

    TCGv_i32 b = load_short_sized(ctx, decode_reg(ctx, a->r), a->byte);
    TCGv_i32 addr = extend_address(ctx, a->mem);
    TCGv_i32 value = load_direct_operand(ctx, addr, a->byte);

    /* The write can start the instruction again, which then needs the old carry. */
    ctx->are_flags_held = true;
    TCGv_i32 result = execute_alu(ctx, a->op, value, b, a->byte);
    ctx->are_flags_held = false;
    store_operand(ctx, addr, result, a->byte);
    set_flags(ctx, ctx->held_flags.n, ctx->held_flags.z, ctx->held_flags.v, ctx->held_flags.c, ctx->held_flags.e);
    if ((a->mem & 0x3FFF) == (SP_ADDR & 0x3FFF)) {
        TCGLabel *is_other_address = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_NE, addr, SP_ADDR, is_other_address);
        check_sp_change(ctx, a->op);
        gen_set_label(is_other_address);
    }
    return true;
}

static bool compare_and_step(DisasContext *ctx, uint32_t n, TCGv_i32 b, bool is_decrement, uint32_t step) {
    TCGv_i32 value = load_gpr(ctx, n);

    subtract(ctx, value, b, false, false);
    advance_pointer(ctx, n, value, is_decrement ? -(int) step : (int) step);
    return true;
}

static bool trans_CMPX_i(DisasContext *ctx, arg_CMPX_i *a) {
    return compare_and_step(ctx, a->n, tcg_constant_i32(a->imm), a->sub, a->step + 1);
}

static bool trans_CMPX_w(DisasContext *ctx, arg_CMPX_w *a) {
    return compare_and_step(ctx, a->n, tcg_constant_i32(a->imm), a->sub, a->step + 1);
}

static bool trans_CMPX_m(DisasContext *ctx, arg_CMPX_m *a) {
    TCGv_i32 value = load_direct_operand(ctx, extend_address(ctx, a->imm), false);

    return compare_and_step(ctx, a->n, value, a->sub, a->step + 1);
}

static bool negate(DisasContext *ctx, uint32_t n, bool is_byte) {
    TCGv_i32 value = load_changed_gpr(ctx, n, is_byte);

    store_gpr_sized(ctx, n, subtract(ctx, tcg_constant_i32(0), value, false, is_byte), is_byte);
    return true;
}

static bool trans_NEG(DisasContext *ctx, arg_NEG *a) {
    return negate(ctx, a->n, false);
}

static bool trans_NEGB(DisasContext *ctx, arg_NEGB *a) {
    return negate(ctx, a->n, true);
}

static bool complement(DisasContext *ctx, uint32_t n, bool is_byte) {
    TCGv_i32 value = load_changed_gpr(ctx, n, is_byte);
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_xori_i32(result, value, is_byte ? 0xFF : 0xFFFF);
    store_gpr_sized(ctx, n, result, is_byte);
    set_logic_flags(ctx, result, value, is_byte);
    return true;
}

static bool trans_CPL(DisasContext *ctx, arg_CPL *a) {
    return complement(ctx, a->n, false);
}

static bool trans_CPLB(DisasContext *ctx, arg_CPLB *a) {
    return complement(ctx, a->n, true);
}

/* Multiply and divide */

/* Under icount an interrupt can stop the operation between two steps. */
static bool execute_muldiv(DisasContext *ctx, enum C166MuldivOp op, TCGv_i32 a, TCGv_i32 b) {
    count_cycles(ctx, op == C166_MUL || op == C166_MULU ? MULTIPLY_CYCLES : DIVIDE_CYCLES, false);
    if (!(tb_cflags(ctx->base.tb) & CF_USE_ICOUNT) || (ctx->ext_state & C166_EXT_COUNT)) {
        gen_helper_muldiv(tcg_env, tcg_constant_i32(op), a, b);
        return true;
    }

    TCGv_i32 is_done = tcg_temp_new_i32();
    TCGLabel *done = gen_new_label();

    gen_helper_muldiv_step(is_done, tcg_env, tcg_constant_i32(op), a, b);
    tcg_gen_brcondi_i32(TCG_COND_NE, is_done, 0, done);
    store_ext_state(ctx);
    tcg_gen_movi_i32(cpu_pc, ctx->pc);
    tcg_gen_lookup_and_goto_ptr();
    gen_set_label(done);
    ctx->base.is_jmp = DISAS_UPDATE;
    return true;
}

static bool multiply(DisasContext *ctx, enum C166MuldivOp op, uint32_t n, uint32_t m) {
    TCGv_i32 a = load_gpr(ctx, n);
    TCGv_i32 b = load_gpr(ctx, m);

    if (ctx->read_bank == cpu_gpr)
        return execute_muldiv(ctx, op, a, b);

    uint32_t old_bits = ctx->write_bank == cpu_gpr ? 4 : 8;
    TCGv_i32 old = tcg_temp_new_i32();
    TCGv_i32 new = tcg_temp_new_i32();

    finish_long_instruction(ctx);
    tcg_gen_deposit_i32(old, a, b, 16, 16);
    tcg_gen_deposit_i32(new, load_changed_gpr(ctx, n, false), load_changed_gpr(ctx, m, false), 16, 16);
    count_cycles(ctx, MULTIPLY_CYCLES, false);
    gen_helper_multiply_two_banks(
        tcg_env, tcg_constant_i32(op == C166_MUL), tcg_constant_i32(old_bits), old, new
    );
    return true;
}

static bool trans_MUL(DisasContext *ctx, arg_MUL *a) {
    return multiply(ctx, C166_MUL, a->n, a->m);
}

static bool trans_MULU(DisasContext *ctx, arg_MULU *a) {
    return multiply(ctx, C166_MULU, a->n, a->m);
}

static bool divide(DisasContext *ctx, enum C166MuldivOp op, uint32_t n) {
    finish_long_instruction(ctx);
    return execute_muldiv(ctx, op, load_changed_gpr(ctx, n, false), tcg_constant_i32(0));
}

static bool trans_DIV(DisasContext *ctx, arg_DIV *a) {
    ctx->is_signed_division = true;
    return divide(ctx, C166_DIV, a->n);
}

static bool trans_DIVU(DisasContext *ctx, arg_DIVU *a) {
    return divide(ctx, C166_DIVU, a->n);
}

static bool trans_DIVL(DisasContext *ctx, arg_DIVL *a) {
    ctx->is_signed_division = true;
    return divide(ctx, C166_DIVL, a->n);
}

static bool trans_DIVLU(DisasContext *ctx, arg_DIVLU *a) {
    return divide(ctx, C166_DIVLU, a->n);
}

static bool trans_PRIOR(DisasContext *ctx, arg_PRIOR *a) {
    TCGv_i32 value = load_gpr(ctx, a->m);
    TCGv_i32 zero = tcg_constant_i32(0);
    TCGv_i32 count = tcg_temp_new_i32();

    tcg_gen_clzi_i32(count, value, 16);
    tcg_gen_andi_i32(count, count, 15);
    store_gpr(ctx, a->n, count);
    set_flags(ctx, zero, value, zero, zero, tcg_constant_i32(1));
    return true;
}

/* Shifts and rotates */

static TCGv_i32 load_shift_count(DisasContext *ctx, uint32_t n) {
    TCGv_i32 count = load_gpr(ctx, n);

    tcg_gen_andi_i32(count, count, 15);
    return count;
}

static void finish_shift(DisasContext *ctx, uint32_t n, TCGv_i32 result, TCGv_i32 carry, TCGv_i32 overflow) {
    store_gpr(ctx, n, result);
    set_flags(ctx, result, result, overflow, carry, tcg_constant_i32(1));
}

/* The carry is the last bit moved out. */
static bool shift_left(DisasContext *ctx, uint32_t n, TCGv_i32 count, bool is_rotate) {
    TCGv_i32 shifted = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();

    tcg_gen_shl_i32(shifted, load_changed_gpr(ctx, n, false), count);
    tcg_gen_extract_i32(carry, shifted, 16, 1);
    tcg_gen_ext16u_i32(result, shifted);
    if (is_rotate) {
        tcg_gen_shri_i32(shifted, shifted, 16);
        tcg_gen_or_i32(result, result, shifted);
    }
    finish_shift(ctx, n, result, carry, tcg_constant_i32(0));
    return true;
}

/* V collects the bits moved out before the last one. */
static bool shift_right(DisasContext *ctx, uint32_t n, TCGv_i32 count, TCGv_i32 extended) {
    TCGv_i32 result = tcg_temp_new_i32();
    TCGv_i32 lost = tcg_temp_new_i32();
    TCGv_i32 mask = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();

    tcg_gen_shr_i32(result, extended, count);
    tcg_gen_ext16u_i32(result, result);

    tcg_gen_shli_i32(lost, load_changed_gpr(ctx, n, false), 1);
    tcg_gen_shr_i32(carry, lost, count);
    tcg_gen_andi_i32(carry, carry, 1);
    tcg_gen_shl_i32(mask, tcg_constant_i32(1), count);
    tcg_gen_subi_i32(mask, mask, 1);
    tcg_gen_and_i32(overflow, lost, mask);
    tcg_gen_setcondi_i32(TCG_COND_NE, overflow, overflow, 0);
    tcg_gen_shli_i32(overflow, overflow, 15);

    finish_shift(ctx, n, result, carry, overflow);
    return true;
}

static bool shift_right_logical(DisasContext *ctx, uint32_t n, TCGv_i32 count) {
    return shift_right(ctx, n, count, load_changed_gpr(ctx, n, false));
}

static bool shift_right_arithmetic(DisasContext *ctx, uint32_t n, TCGv_i32 count) {
    TCGv_i32 extended = tcg_temp_new_i32();

    tcg_gen_ext16s_i32(extended, load_changed_gpr(ctx, n, false));
    return shift_right(ctx, n, count, extended);
}

static bool rotate_right(DisasContext *ctx, uint32_t n, TCGv_i32 count) {
    TCGv_i32 value = load_changed_gpr(ctx, n, false);
    TCGv_i32 doubled = tcg_temp_new_i32();

    tcg_gen_deposit_i32(doubled, value, value, 16, 16);
    return shift_right(ctx, n, count, doubled);
}

static bool trans_ROL_r(DisasContext *ctx, arg_ROL_r *a) {
    return shift_left(ctx, a->n, load_shift_count(ctx, a->m), true);
}

static bool trans_ROL_i(DisasContext *ctx, arg_ROL_i *a) {
    return shift_left(ctx, a->n, tcg_constant_i32(a->count), true);
}

static bool trans_ROR_r(DisasContext *ctx, arg_ROR_r *a) {
    return rotate_right(ctx, a->n, load_shift_count(ctx, a->m));
}

static bool trans_ROR_i(DisasContext *ctx, arg_ROR_i *a) {
    return rotate_right(ctx, a->n, tcg_constant_i32(a->count));
}

static bool trans_SHL_r(DisasContext *ctx, arg_SHL_r *a) {
    return shift_left(ctx, a->n, load_shift_count(ctx, a->m), false);
}

static bool trans_SHL_i(DisasContext *ctx, arg_SHL_i *a) {
    return shift_left(ctx, a->n, tcg_constant_i32(a->count), false);
}

static bool trans_SHR_r(DisasContext *ctx, arg_SHR_r *a) {
    return shift_right_logical(ctx, a->n, load_shift_count(ctx, a->m));
}

static bool trans_SHR_i(DisasContext *ctx, arg_SHR_i *a) {
    return shift_right_logical(ctx, a->n, tcg_constant_i32(a->count));
}

static bool trans_ASHR_r(DisasContext *ctx, arg_ASHR_r *a) {
    return shift_right_arithmetic(ctx, a->n, load_shift_count(ctx, a->m));
}

static bool trans_ASHR_i(DisasContext *ctx, arg_ASHR_i *a) {
    return shift_right_arithmetic(ctx, a->n, tcg_constant_i32(a->count));
}

/* Bit operations */

static TCGv_i32 extract_bit(TCGv_i32 word, uint32_t bit) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_extract_i32(value, word, bit, 1);
    return value;
}

static TCGv_i32 deposit_bit(TCGv_i32 word, uint32_t bit, TCGv_i32 value) {
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_deposit_i32(result, word, value, bit, 1);
    return result;
}

/* Sets or clears a bit and returns its old value. */
static TCGv_i32 replace_bit(DisasContext *ctx, uint32_t bitoff, uint32_t bit, bool value) {
    ShortOperand operand = decode_bitoff(ctx, bitoff);
    TCGv_i32 word = load_short(ctx, operand);
    TCGv_i32 old = extract_bit(word, bit);

    select_destination(ctx, operand);
    set_bit_flags(ctx, old);
    store_short(ctx, operand, deposit_bit(word, bit, tcg_constant_i32(value)));
    return old;
}

static bool trans_BSET(DisasContext *ctx, arg_BSET *a) {
    replace_bit(ctx, a->r, a->q, true);
    return true;
}

static bool trans_BCLR(DisasContext *ctx, arg_BCLR *a) {
    replace_bit(ctx, a->r, a->q, false);
    return true;
}

static bool replace_field(DisasContext *ctx, uint32_t bitoff, uint32_t mask, uint32_t data) {
    ShortOperand operand = decode_bitoff(ctx, bitoff);
    TCGv_i32 result = tcg_temp_new_i32();

    if (ctx->env->model->masks_field_data)
        data &= mask;
    tcg_gen_andi_i32(result, load_short(ctx, operand), ~mask);
    tcg_gen_ori_i32(result, result, data);
    select_destination(ctx, operand);
    set_result_flags(ctx, result);
    store_short(ctx, operand, result);
    return true;
}

static bool trans_BFLDL(DisasContext *ctx, arg_BFLDL *a) {
    return replace_field(ctx, a->q, a->word & 0xFF, a->word >> 8);
}

static bool trans_BFLDH(DisasContext *ctx, arg_BFLDH *a) {
    return replace_field(ctx, a->q, a->word & 0xFF00, (a->word & 0xFF) << 8);
}

static BitPair load_bit_pair(DisasContext *ctx, arg_bit2 *a) {
    BitPair pair = { .target = decode_bitoff(ctx, a->word & 0xFF), .target_bit = extract32(a->word, 8, 4) };

    pair.source_value = extract_bit(load_short(ctx, decode_bitoff(ctx, a->q)), extract32(a->word, 12, 4));
    pair.target_word = pair.target.is_gpr
        ? load_changed_gpr(ctx, pair.target.index, false)
        : load_sfr(ctx, pair.target.addr);
    pair.target_value = extract_bit(pair.target_word, pair.target_bit);
    return pair;
}

/* Z = NOR, V = OR, C = AND, N = XOR of both bits. */
static void set_bit_pair_flags(DisasContext *ctx, const BitPair *pair) {
    TCGv_i32 any = tcg_temp_new_i32();
    TCGv_i32 both = tcg_temp_new_i32();
    TCGv_i32 n = tcg_temp_new_i32();
    TCGv_i32 v = tcg_temp_new_i32();

    tcg_gen_or_i32(any, pair->target_value, pair->source_value);
    tcg_gen_and_i32(both, pair->target_value, pair->source_value);
    tcg_gen_xor_i32(n, pair->target_value, pair->source_value);
    tcg_gen_shli_i32(n, n, 15);
    tcg_gen_shli_i32(v, any, 15);
    set_flags(ctx, n, any, v, both, tcg_constant_i32(1));
}

static void store_bit(DisasContext *ctx, const BitPair *pair, TCGv_i32 value) {
    store_short(ctx, pair->target, deposit_bit(pair->target_word, pair->target_bit, value));
}

static bool trans_BCMP(DisasContext *ctx, arg_BCMP *a) {
    BitPair pair = load_bit_pair(ctx, a);

    set_bit_pair_flags(ctx, &pair);
    return true;
}

static bool move_bit(DisasContext *ctx, arg_bit2 *a, bool is_inverted) {
    BitPair pair = load_bit_pair(ctx, a);
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_xori_i32(value, pair.source_value, is_inverted);
    select_destination(ctx, pair.target);
    set_bit_flags(ctx, pair.source_value);
    store_bit(ctx, &pair, value);
    return true;
}

static bool trans_BMOV(DisasContext *ctx, arg_BMOV *a) {
    return move_bit(ctx, a, false);
}

static bool trans_BMOVN(DisasContext *ctx, arg_BMOVN *a) {
    return move_bit(ctx, a, true);
}

static bool combine_bits(DisasContext *ctx, arg_bit2 *a, void (*combine)(TCGv_i32, TCGv_i32, TCGv_i32)) {
    BitPair pair = load_bit_pair(ctx, a);
    TCGv_i32 value = tcg_temp_new_i32();

    combine(value, pair.target_value, pair.source_value);
    select_destination(ctx, pair.target);
    set_bit_pair_flags(ctx, &pair);
    store_bit(ctx, &pair, value);
    return true;
}

static bool trans_BOR(DisasContext *ctx, arg_BOR *a) {
    return combine_bits(ctx, a, tcg_gen_or_i32);
}

static bool trans_BAND(DisasContext *ctx, arg_BAND *a) {
    return combine_bits(ctx, a, tcg_gen_and_i32);
}

static bool trans_BXOR(DisasContext *ctx, arg_BXOR *a) {
    return combine_bits(ctx, a, tcg_gen_xor_i32);
}

/* Moves */

static bool move_to_gpr(DisasContext *ctx, uint32_t n, TCGv_i32 value, bool is_byte) {
    store_gpr_sized(ctx, n, value, is_byte);
    set_move_flags(ctx, value, is_byte);
    return true;
}

/* The flags change after the store, because an odd word address must not affect them. */
static bool move_to_memory(DisasContext *ctx, TCGv_i32 addr, TCGv_i32 value, bool is_byte) {
    store_operand(ctx, addr, value, is_byte);
    set_move_flags(ctx, value, is_byte);
    return true;
}

/* A byte moved to a special function register clears its high byte. */
static bool move_to_reg(DisasContext *ctx, uint32_t reg, TCGv_i32 value, bool is_byte) {
    ShortOperand operand = decode_reg(ctx, reg);

    select_destination(ctx, operand);
    set_move_flags(ctx, value, is_byte);
    if (operand.is_gpr) {
        store_gpr_sized(ctx, operand.index, value, is_byte);
    } else {
        store_sfr(ctx, operand.addr, value);
    }
    return true;
}

static TCGv_i32 displaced_address(DisasContext *ctx, uint32_t m, uint32_t displacement) {
    TCGv_i32 pointer = load_gpr(ctx, m);

    tcg_gen_addi_i32(pointer, pointer, displacement);
    tcg_gen_ext16u_i32(pointer, pointer);
    return extend_pointer(ctx, pointer);
}

static bool trans_MOV_rr(DisasContext *ctx, arg_MOV_rr *a) {
    return move_to_gpr(ctx, a->n, load_gpr_sized(ctx, a->m, a->byte), a->byte);
}

static bool trans_MOV_rd(DisasContext *ctx, arg_MOV_rd *a) {
    return move_to_gpr(ctx, a->n, tcg_constant_i32(a->imm), a->byte);
}

static bool trans_MOV_ri(DisasContext *ctx, arg_MOV_ri *a) {
    return move_to_reg(ctx, a->r, immediate(a->imm, a->byte), a->byte);
}

static bool trans_MOV_rm(DisasContext *ctx, arg_MOV_rm *a) {
    return move_to_reg(ctx, a->r, load_direct_operand(ctx, extend_address(ctx, a->mem), a->byte), a->byte);
}

static bool trans_MOV_mr(DisasContext *ctx, arg_MOV_mr *a) {
    TCGv_i32 value = load_short_sized(ctx, decode_reg(ctx, a->r), a->byte);

    return move_to_memory(ctx, extend_address(ctx, a->mem), value, a->byte);
}

static bool trans_MOV_rind(DisasContext *ctx, arg_MOV_rind *a) {
    return move_to_gpr(ctx, a->n, load_operand(ctx, extend_pointer(ctx, load_gpr(ctx, a->m)), a->byte), a->byte);
}

static bool trans_MOV_rpost(DisasContext *ctx, arg_MOV_rpost *a) {
    TCGv_i32 pointer = load_gpr(ctx, a->m);
    TCGv_i32 value = load_operand(ctx, extend_pointer(ctx, pointer), a->byte);

    advance_pointer(ctx, a->m, pointer, operand_size(a->byte));
    return move_to_gpr(ctx, a->n, value, a->byte);
}

static bool trans_MOV_indr(DisasContext *ctx, arg_MOV_indr *a) {
    return move_to_memory(ctx, extend_pointer(ctx, load_gpr(ctx, a->m)), load_changed_gpr(ctx, a->n, a->byte), a->byte);
}

/* Unlike the other moves, a pre-decrement is not undone by an odd address. */
static void check_predecremented(DisasContext *ctx, uint32_t m, TCGv_i32 pointer) {
    TCGLabel *valid = gen_new_label();

    tcg_gen_brcondi_i32(TCG_COND_TSTEQ, pointer, 1, valid);
    store_gpr(ctx, m, pointer);
    gen_helper_raise_class_b(tcg_env, tcg_constant_i32(C166_TFR_ILLOPA));
    gen_set_label(valid);
}

static bool trans_MOV_predec(DisasContext *ctx, arg_MOV_predec *a) {
    TCGv_i32 value = load_changed_gpr(ctx, a->n, a->byte);
    TCGv_i32 pointer = load_gpr(ctx, a->m);

    tcg_gen_subi_i32(pointer, pointer, operand_size(a->byte));
    tcg_gen_ext16u_i32(pointer, pointer);
    if (!a->byte && !ctx->env->model->completes_odd_words)
        check_predecremented(ctx, a->m, pointer);
    move_to_memory(ctx, extend_pointer(ctx, pointer), value, a->byte);
    store_gpr(ctx, a->m, pointer);
    return true;
}

static bool trans_MOV_ii(DisasContext *ctx, arg_MOV_ii *a) {
    TCGv_i32 value = load_operand(ctx, extend_pointer(ctx, load_gpr(ctx, a->m)), a->byte);

    return move_to_memory(ctx, extend_pointer(ctx, load_changed_gpr(ctx, a->n, false)), value, a->byte);
}

/* The words of the internal RAM from 0xFA00 also appear at 0xF200. */
#define IRAM_MIRROR_BASE 0xF200
#define IRAM_MIRROR_MASK 0x7FE

/*
 * Rn changes before the write, so a write to Rn itself wins. The write comes first here,
 * because it can start the instruction again, and is repeated when it has hit Rn.
 */
static void repeat_pointer_write(DisasContext *ctx, uint32_t n, TCGv_i32 addr, TCGv_i32 value, bool is_byte) {
    TCGLabel *other_word = gen_new_label();
    TCGv_i32 distance = tcg_temp_new_i32();
    uint32_t cp_offset = ctx->write_bank == cpu_gpr ? offsetof(CPUC166State, cp) : offsetof(CPUC166State, old_cp);

    tcg_gen_addi_i32(distance, load_env(cp_offset), n * 2);
    tcg_gen_xor_i32(distance, distance, addr);
    tcg_gen_brcondi_i32(TCG_COND_TSTNE, distance, IRAM_MIRROR_MASK, other_word);
    tcg_gen_brcondi_i32(TCG_COND_LTU, addr, IRAM_MIRROR_BASE, other_word);
    tcg_gen_brcondi_i32(TCG_COND_GEU, addr, C166_IRAM_END, other_word);
    store_operand(ctx, addr, value, is_byte);
    gen_set_label(other_word);
}

static bool trans_MOV_posti(DisasContext *ctx, arg_MOV_posti *a) {
    TCGv_i32 value = load_operand(ctx, extend_pointer(ctx, load_gpr(ctx, a->m)), a->byte);
    TCGv_i32 pointer = load_changed_gpr(ctx, a->n, false);
    TCGv_i32 addr = extend_pointer(ctx, pointer);

    move_to_memory(ctx, addr, value, a->byte);
    advance_pointer(ctx, a->n, pointer, operand_size(a->byte));
    if (ctx->env->model->advances_pointer_first)
        repeat_pointer_write(ctx, a->n, addr, value, a->byte);
    return true;
}

static bool trans_MOV_ipost(DisasContext *ctx, arg_MOV_ipost *a) {
    TCGv_i32 pointer = load_gpr(ctx, a->m);

    trans_MOV_ii(ctx, a);
    advance_pointer(ctx, a->m, pointer, operand_size(a->byte));
    return true;
}

static bool trans_MOV_imem(DisasContext *ctx, arg_MOV_imem *a) {
    TCGv_i32 value = load_direct_operand(ctx, extend_address(ctx, a->mem), a->byte);

    return move_to_memory(ctx, extend_pointer(ctx, load_gpr(ctx, a->n)), value, a->byte);
}

static bool trans_MOV_memi(DisasContext *ctx, arg_MOV_memi *a) {
    TCGv_i32 value = load_operand(ctx, extend_pointer(ctx, load_gpr(ctx, a->n)), a->byte);

    return move_to_memory(ctx, extend_address(ctx, a->mem), value, a->byte);
}

static bool trans_MOV_dispr(DisasContext *ctx, arg_MOV_dispr *a) {
    return move_to_memory(ctx, displaced_address(ctx, a->m, a->imm), load_changed_gpr(ctx, a->n, a->byte), a->byte);
}

static bool trans_MOV_rdisp(DisasContext *ctx, arg_MOV_rdisp *a) {
    count_cycles(ctx, LOAD_DISPLACED_CYCLES, false);
    TCGv_i32 value = load_operand(ctx, displaced_address(ctx, a->m, a->imm), a->byte);

    finish_long_instruction(ctx);
    return move_to_gpr(ctx, a->n, value, a->byte);
}

static TCGv_i32 extend_byte(TCGv_i32 value, bool is_signed) {
    TCGv_i32 result = tcg_temp_new_i32();

    if (is_signed) {
        tcg_gen_ext8s_i32(result, value);
        tcg_gen_ext16u_i32(result, result);
    } else {
        tcg_gen_ext8u_i32(result, value);
    }
    return result;
}

static void set_extend_flags(DisasContext *ctx, TCGv_i32 value) {
    if (ctx->is_psw_written)
        return;
    tcg_gen_mov_i32(cc_n, value);
    tcg_gen_mov_i32(cc_z, value);
    tcg_gen_movi_i32(cc_e, 1);
}

static bool trans_MOVBX_rr(DisasContext *ctx, arg_MOVBX_rr *a) {
    TCGv_i32 value = extend_byte(load_gpr_sized(ctx, a->m, true), a->sign);

    store_gpr(ctx, a->n, value);
    set_extend_flags(ctx, value);
    return true;
}

static bool trans_MOVBX_rm(DisasContext *ctx, arg_MOVBX_rm *a) {
    ShortOperand operand = decode_reg(ctx, a->r);
    TCGv_i32 value = extend_byte(load_direct_operand(ctx, extend_address(ctx, a->mem), true), a->sign);

    select_destination(ctx, operand);
    set_extend_flags(ctx, value);
    store_short(ctx, operand, value);
    return true;
}

static bool trans_MOVBX_mr(DisasContext *ctx, arg_MOVBX_mr *a) {
    TCGv_i32 value = extend_byte(load_short_sized(ctx, decode_reg(ctx, a->r), true), a->sign);

    ctx->is_odd_word_allowed = true;
    store_operand(ctx, extend_address(ctx, a->mem), value, false);
    set_extend_flags(ctx, value);
    return true;
}

static bool switch_context(DisasContext *ctx, uint32_t reg, TCGv_i32 value) {
    ShortOperand operand = decode_reg(ctx, reg);

    push(load_short(ctx, operand));
    store_short(ctx, operand, value);
    check_stack_limit(ctx, C166_TFR_STKOF, tcg_constant_i32(ctx->next_pc));
    return true;
}

static bool trans_SCXT_ri(DisasContext *ctx, arg_SCXT_ri *a) {
    return switch_context(ctx, a->r, tcg_constant_i32(a->imm));
}

static bool trans_SCXT_rm(DisasContext *ctx, arg_SCXT_rm *a) {
    TCGv_i32 addr = extend_address(ctx, a->mem);
    TCGv_i32 value = load_direct_operand(ctx, addr, false);

    /* Measured: SP is read after the push, contrary to the manual and unlike any other word. */
    if ((a->mem & 0x3FFF) == (SP_ADDR & 0x3FFF))
        tcg_gen_movcond_i32(TCG_COND_EQ, value, addr, tcg_constant_i32(SP_ADDR), offset_sp(-2), value);
    return switch_context(ctx, a->r, value);
}

static bool trans_PUSH(DisasContext *ctx, arg_PUSH *a) {
    TCGv_i32 value = load_short(ctx, decode_reg(ctx, a->r));

    set_move_flags(ctx, value, false);
    push(value);
    check_stack_limit(ctx, C166_TFR_STKOF, tcg_constant_i32(ctx->next_pc));
    return true;
}

static bool trans_POP(DisasContext *ctx, arg_POP *a) {
    TCGv_i32 value = pop();

    move_to_reg(ctx, a->r, value, false);
    check_stack_limit(ctx, C166_TFR_STKUF, tcg_constant_i32(ctx->next_pc));
    return true;
}

/* Jumps and calls */

static DisasCondition test_bit_operand(DisasContext *ctx, uint32_t bitoff, uint32_t bit, TCGCond cond) {
    return test_flag(cond, extract_bit(load_short(ctx, decode_bitoff(ctx, bitoff)), bit));
}

/* The second word of a bit jump holds the distance and the bit number. */
static uint32_t bit_jump_target(DisasContext *ctx, uint32_t word) {
    return relative_target(ctx, sextract32(word, 0, 8));
}

static bool trans_JB(DisasContext *ctx, arg_JB *a) {
    jump_if_bit(ctx, test_bit_operand(ctx, a->r, a->word >> 12, TCG_COND_NE), bit_jump_target(ctx, a->word));
    return true;
}

static bool trans_JNB(DisasContext *ctx, arg_JNB *a) {
    jump_if_bit(ctx, test_bit_operand(ctx, a->r, a->word >> 12, TCG_COND_EQ), bit_jump_target(ctx, a->word));
    return true;
}

static bool trans_JBC(DisasContext *ctx, arg_JBC *a) {
    TCGv_i32 old = replace_bit(ctx, a->r, a->word >> 12, false);

    jump_if_bit(ctx, test_flag(TCG_COND_NE, old), bit_jump_target(ctx, a->word));
    return true;
}

static bool trans_JNBS(DisasContext *ctx, arg_JNBS *a) {
    TCGv_i32 old = replace_bit(ctx, a->r, a->word >> 12, true);

    jump_if_bit(ctx, test_flag(TCG_COND_EQ, old), bit_jump_target(ctx, a->word));
    return true;
}

static bool trans_JMPR(DisasContext *ctx, arg_JMPR *a) {
    jump_if(ctx, test_condition(a->cond), relative_target(ctx, a->rel));
    return true;
}

static DisasCondition test_user_flag(TCGCond cond, uint32_t flag) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld_i32(value, tcg_env, offsetof(CPUC166State, psw_control));
    tcg_gen_andi_i32(value, value, flag);
    return test_flag(cond, value);
}

static bool test_absolute_condition(DisasContext *ctx, uint32_t code, bool is_extended, DisasCondition *condition) {
    if (!is_extended || !ctx->env->model->has_mac) {
        *condition = test_condition(code);
        return true;
    }

    switch (code) {
        case XCC_NUSR0:
            *condition = test_user_flag(TCG_COND_EQ, C166_PSW_USR0);
            return true;
        case XCC_NUSR1:
            *condition = test_user_flag(TCG_COND_EQ, C166_PSW_USR1);
            return true;
        case XCC_USR0:
            *condition = test_user_flag(TCG_COND_NE, C166_PSW_USR0);
            return true;
        case XCC_USR1:
            *condition = test_user_flag(TCG_COND_NE, C166_PSW_USR1);
            return true;
    }
    return false;
}

static bool trans_JMPA(DisasContext *ctx, arg_JMPA *a) {
    DisasCondition condition;

    if (!test_absolute_condition(ctx, a->cond, a->extended, &condition))
        return false;
    if (!ctx->is_crossed) {
        jump_if(ctx, condition, near_target(ctx, a->target));
        return true;
    }

    TCGLabel *skipped = skip_unless(ctx, condition, JUMP_CYCLES);
    jump_indirect(ctx, indirect_target(ctx, tcg_constant_i32(a->target)));
    skip_end(ctx, condition, skipped);
    return true;
}

static bool is_segmented(const DisasContext *ctx) {
    return !(ctx->base.tb->flags & C166_TB_UNSEGMENTED);
}

static void set_segment(DisasContext *ctx, TCGv_i32 segment) {
    tcg_gen_st_i32(segment, tcg_env, offsetof(CPUC166State, csp));
    if (ctx->is_crossed)
        set_block_flag(C166_TB_CROSSED, false);
}

static bool trans_JMPS(DisasContext *ctx, arg_JMPS *a) {
    count_cycles(ctx, JUMP_CYCLES, false);
    if (is_segmented(ctx)) {
        set_segment(ctx, tcg_constant_i32(a->seg));
        jump(ctx, 0, c166_make_pc(a->seg, a->target));
    } else {
        jump_indirect(ctx, indirect_target(ctx, tcg_constant_i32(a->target)));
    }
    return true;
}

static bool trans_JMPI(DisasContext *ctx, arg_JMPI *a) {
    DisasCondition condition = test_condition(a->cond);
    TCGLabel *skipped = skip_unless(ctx, condition, JUMP_CYCLES);

    jump_indirect(ctx, indirect_target(ctx, load_gpr(ctx, a->n)));
    skip_end(ctx, condition, skipped);
    return true;
}

static bool trans_CALLA(DisasContext *ctx, arg_CALLA *a) {
    DisasCondition condition;

    if (!test_absolute_condition(ctx, a->cond, a->extended, &condition))
        return false;

    TCGLabel *skipped = skip_unless(ctx, condition, JUMP_CYCLES);
    begin_uncounted_jump(ctx);
    call_near(ctx, a->target);
    skip_end(ctx, condition, skipped);
    return true;
}

static bool trans_CALLR(DisasContext *ctx, arg_CALLR *a) {
    count_cycles(ctx, JUMP_CYCLES, false);
    call(ctx, relative_target(ctx, a->rel));
    return true;
}

static bool trans_CALLS(DisasContext *ctx, arg_CALLS *a) {
    count_cycles(ctx, JUMP_CYCLES, false);
    TCGv_i32 segment = tcg_constant_i32(ctx->pc >> 16);
    TCGv_i32 ip = next_ip(ctx);

    /* After the end of a segment the core pushes CSP twice instead of CSP and IP. */
    if (ctx->is_crossed) {
        TCGv_i32 csp = load_env(offsetof(CPUC166State, csp));
        TCGv_i32 pushed_ip = tcg_temp_new_i32();

        tcg_gen_movcond_i32(TCG_COND_NE, pushed_ip, csp, segment, csp, ip);
        segment = csp;
        ip = pushed_ip;
    }

    push(segment);
    if (is_segmented(ctx)) {
        uint32_t target = c166_make_pc(a->seg, a->target);

        set_segment(ctx, tcg_constant_i32(a->seg));
        push_return_ip(ctx, ip, tcg_constant_i32(target));
        jump(ctx, 0, target);
    } else {
        TCGv_i32 target = indirect_target(ctx, tcg_constant_i32(a->target));

        push_return_ip(ctx, ip, target);
        jump_indirect(ctx, target);
    }
    return true;
}

static bool trans_CALLI(DisasContext *ctx, arg_CALLI *a) {
    DisasCondition condition = test_condition(a->cond);
    TCGLabel *skipped = skip_unless(ctx, condition, JUMP_CYCLES);

    begin_uncounted_jump(ctx);
    call_indirect(ctx, load_gpr(ctx, a->n));
    skip_end(ctx, condition, skipped);
    return true;
}

static bool trans_PCALL(DisasContext *ctx, arg_PCALL *a) {
    count_cycles(ctx, JUMP_CYCLES, false);
    TCGv_i32 value = load_short(ctx, decode_reg(ctx, a->r));

    set_move_flags(ctx, value, false);
    push(value);
    call_near(ctx, a->target);
    return true;
}

static bool trans_TRAP(DisasContext *ctx, arg_TRAP *a) {
    end_bank_window(ctx);
    count_cycles(ctx, JUMP_CYCLES, false);
    store_ext_state(ctx);
    gen_helper_trap(tcg_env, tcg_constant_i32(a->trap), tcg_constant_i32(ctx->next_pc));
    tcg_gen_lookup_and_goto_ptr();
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static void return_to(DisasContext *ctx, TCGv_i32 target) {
    count_cycles(ctx, JUMP_CYCLES, false);
    check_stack_limit(ctx, C166_TFR_STKUF, target);
    jump_indirect(ctx, target);
}

static bool trans_RET(DisasContext *ctx, arg_RET *_a) {
    return_to(ctx, indirect_target(ctx, pop()));
    return true;
}

static bool trans_RETS(DisasContext *ctx, arg_RETS *_a) {
    TCGv_i32 ip = pop();
    TCGv_i32 segment = pop();

    if (is_segmented(ctx)) {
        tcg_gen_andi_i32(segment, segment, 0xFF);
        set_segment(ctx, segment);
        tcg_gen_deposit_i32(ip, ip, segment, 16, 8);
    } else {
        ip = indirect_target(ctx, ip);
    }
    return_to(ctx, ip);
    return true;
}

static bool trans_RETP(DisasContext *ctx, arg_RETP *a) {
    TCGv_i32 target = indirect_target(ctx, pop());

    move_to_reg(ctx, a->r, pop(), false);
    return_to(ctx, target);
    return true;
}

static bool trans_RETI(DisasContext *ctx, arg_RETI *_a) {
    end_bank_window(ctx);
    count_cycles(ctx, JUMP_CYCLES, false);
    store_ext_state(ctx);
    gen_helper_reti(tcg_env);
    tcg_gen_lookup_and_goto_ptr();
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

/* MAC unit */

static uint32_t mac_function(const arg_mac *a) {
    return a->word & 0xFF;
}

/* A pointer mode or a shift count. */
static uint32_t mac_control(const arg_mac *a) {
    return (a->word >> 8) & 0x1F;
}

static enum MacRepeat mac_repeat(const arg_mac *a) {
    return a->word >> 13;
}

static bool check_mac(DisasContext *ctx, const arg_mac *a) {
    enum MacRepeat repeat = mac_repeat(a);

    if (!ctx->env->model->has_mac)
        return false;
    return repeat == MAC_REPEAT_NONE || repeat == MAC_REPEAT_USR0 || repeat == MAC_REPEAT_USR1;
}

static bool check_mac_pointer(DisasContext *ctx, const arg_mac *a) {
    uint32_t mode = mac_control(a);

    return check_mac(ctx, a) && mode != MAC_POINTER_INVALID && mode <= MAC_POINTER_SUB_OFFSET1;
}

static void count_repeat(const arg_mac *a) {
    enum MacRepeat repeat = mac_repeat(a);

    if (repeat != MAC_REPEAT_NONE) {
        uint32_t flag = repeat == MAC_REPEAT_USR0 ? C166_PSW_USR0 : C166_PSW_USR1;
        gen_helper_mac_repeat(tcg_env, tcg_constant_i32(flag));
    }
}

static enum MacOperands multiply_operands(uint32_t function) {
    bool is_rounded = function & C166_MAC_ROUND;
    bool is_alternate = function & C166_MAC_ALTERNATE;
    enum C166MacAccumulate accumulate = extract32(function, C166_MAC_ACCUMULATE_SHIFT, 2);

    if (accumulate == C166_MAC_PRODUCT)
        return is_rounded && is_alternate ? MAC_OPERANDS_INVALID : MAC_OPERANDS_PAIR;
    if (accumulate == C166_MAC_SUB_PRODUCT && is_rounded)
        return MAC_OPERANDS_INVALID;
    return is_alternate ? MAC_OPERANDS_PAIR_MOVE : MAC_OPERANDS_PAIR;
}

static enum MacOperands mac_operands(uint32_t function) {
    if (c166_is_mac_multiply(function))
        return multiply_operands(function);

    switch (function) {
        case C166_MAC_ADD:
        case C166_MAC_ADD2:
        case C166_MAC_SUB:
        case C166_MAC_SUB2:
        case C166_MAC_SUBR:
        case C166_MAC_SUB2R:
        case C166_MAC_LOAD:
        case C166_MAC_LOAD_NEG:
        case C166_MAC_LOAD2:
        case C166_MAC_LOAD2_NEG:
        case C166_MAC_MAX:
        case C166_MAC_MIN:
        case C166_MAC_CMP:
        case C166_MAC_ABS:
            return MAC_OPERANDS_PAIR;
        case C166_MAC_ABS_ACC:
        case C166_MAC_NEG:
        case C166_MAC_NEG_ROUND:
            return MAC_OPERANDS_NONE;
        case C166_MAC_SHL_I:
        case C166_MAC_SHR_I:
        case C166_MAC_ASHR_I:
        case C166_MAC_ASHR_ROUND_I:
            return MAC_OPERANDS_COUNT_I;
        case C166_MAC_SHL_R:
        case C166_MAC_SHR_R:
        case C166_MAC_ASHR_R:
        case C166_MAC_ASHR_ROUND_R:
            return MAC_OPERANDS_COUNT_R;
        case C166_MAC_NOP:
            return MAC_OPERANDS_IGNORED;
        default:
            return MAC_OPERANDS_INVALID;
    }
}

static TCGv_i32 load_mac_register(uint32_t offset) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(value, tcg_env, offset);
    return value;
}

/* "offsets" is the place of QX0 and QX1 or of QR0 and QR1 in the CPU state. */
static TCGv_i32 step_mac_pointer(TCGv_i32 pointer, enum MacPointerMode mode, uint32_t offsets) {
    TCGv_i32 result = tcg_temp_new_i32();

    switch (mode) {
        case MAC_POINTER_INVALID:
            g_assert_not_reached();
        case MAC_POINTER_KEEP:
            return pointer;
        case MAC_POINTER_ADD_2:
            tcg_gen_addi_i32(result, pointer, 2);
            break;
        case MAC_POINTER_SUB_2:
            tcg_gen_subi_i32(result, pointer, 2);
            break;
        case MAC_POINTER_ADD_OFFSET0:
        case MAC_POINTER_ADD_OFFSET1:
            tcg_gen_add_i32(result, pointer, load_mac_register(offsets + (mode - MAC_POINTER_ADD_OFFSET0)));
            break;
        case MAC_POINTER_SUB_OFFSET0:
        case MAC_POINTER_SUB_OFFSET1:
            tcg_gen_sub_i32(result, pointer, load_mac_register(offsets + (mode - MAC_POINTER_SUB_OFFSET0)));
            break;
    }
    return result;
}

static void step_mac_gpr(DisasContext *ctx, uint32_t n, TCGv_i32 pointer, enum MacPointerMode mode) {
    if (mode != MAC_POINTER_KEEP)
        store_gpr(ctx, n, step_mac_pointer(pointer, mode, offsetof(CPUC166State, mac.qr)));
}

static void step_mac_idx(uint32_t offset, TCGv_i32 pointer, enum MacPointerMode mode) {
    TCGv_i32 stepped = step_mac_pointer(pointer, mode, offsetof(CPUC166State, mac.qx));

    tcg_gen_st16_i32(stepped, tcg_env, offset);
}

/* IDX addresses the last 4 KB of segment 0. */
static TCGv_i32 make_idx_address(TCGv_i32 pointer) {
    TCGv_i32 addr = tcg_temp_new_i32();

    tcg_gen_andi_i32(addr, pointer, 0x0FFF);
    tcg_gen_ori_i32(addr, addr, 0xF000);
    return addr;
}

static uint32_t idx_offset(const arg_mac *a) {
    return offsetof(CPUC166State, mac.idx) + (a->n >> 3) * 2;
}

static void execute_mac(const arg_mac *a, TCGv_i32 op1, TCGv_i32 op2) {
    gen_helper_mac(tcg_env, tcg_constant_i32(mac_function(a)), op1, op2);
    count_repeat(a);
}

static void shift_mac(const arg_mac *a, TCGv_i32 count) {
    TCGv_i32 masked = tcg_temp_new_i32();

    tcg_gen_andi_i32(masked, count, 0x1F);
    execute_mac(a, masked, tcg_constant_i32(0));
}

static bool trans_MAC_reg(DisasContext *ctx, arg_mac *a) {
    TCGv_i32 zero = tcg_constant_i32(0);
    uint32_t count = mac_control(a);
    bool has_operands = a->n || a->m;

    if (!check_mac(ctx, a))
        return false;

    switch (mac_operands(mac_function(a))) {
        case MAC_OPERANDS_PAIR:
            if (count)
                return false;
            execute_mac(a, load_gpr(ctx, a->n), load_gpr(ctx, a->m));
            return true;
        case MAC_OPERANDS_NONE:
            if (count || has_operands)
                return false;
            execute_mac(a, zero, zero);
            return true;
        case MAC_OPERANDS_COUNT_I:
            if (count > MAC_MAX_SHIFT || has_operands)
                return false;
            execute_mac(a, tcg_constant_i32(count), zero);
            return true;
        case MAC_OPERANDS_COUNT_R:
            if (count || a->n != a->m)
                return false;
            shift_mac(a, load_gpr(ctx, a->n));
            return true;
        default:
            return false;
    }
}

static bool trans_MAC_mem(DisasContext *ctx, arg_mac *a) {
    enum MacOperands operands = mac_operands(mac_function(a));
    bool is_shift = operands == MAC_OPERANDS_COUNT_R && a->n == a->m;

    if (!check_mac_pointer(ctx, a) || !(is_shift || operands == MAC_OPERANDS_PAIR))
        return false;

    TCGv_i32 pointer = load_gpr(ctx, a->m);
    TCGv_i32 operand = load_data(extend_pointer(ctx, pointer), false);
    if (is_shift) {
        shift_mac(a, operand);
    } else {
        execute_mac(a, load_gpr(ctx, a->n), operand);
    }
    step_mac_gpr(ctx, a->m, pointer, mac_control(a));
    return true;
}

/* The word at IDX moves against the direction of the pointer. */
static void move_mac_data(TCGv_i32 idx, enum MacPointerMode mode, TCGv_i32 value) {
    enum MacPointerMode opposite = mode == MAC_POINTER_KEEP ? mode : mode ^ 1;
    TCGv_i32 target = step_mac_pointer(idx, opposite, offsetof(CPUC166State, mac.qx));

    store_data(make_idx_address(target), value, false);
}

static bool trans_MAC_idx(DisasContext *ctx, arg_mac *a) {
    enum MacOperands operands = mac_operands(mac_function(a));
    enum MacPointerMode idx_mode = a->n & 7;
    bool has_pair = operands == MAC_OPERANDS_PAIR || operands == MAC_OPERANDS_PAIR_MOVE;

    if (!check_mac_pointer(ctx, a) || idx_mode == MAC_POINTER_INVALID)
        return false;
    if (!has_pair && operands != MAC_OPERANDS_IGNORED)
        return false;

    TCGv_i32 idx = load_mac_register(idx_offset(a));
    TCGv_i32 pointer = load_gpr(ctx, a->m);
    if (has_pair) {
        TCGv_i32 op1 = load_data(make_idx_address(idx), false);
        TCGv_i32 op2 = load_data(extend_pointer(ctx, pointer), false);
        if (operands == MAC_OPERANDS_PAIR_MOVE)
            move_mac_data(idx, idx_mode, op1);
        execute_mac(a, op1, op2);
    } else {
        count_repeat(a);
    }
    step_mac_idx(idx_offset(a), idx, idx_mode);
    step_mac_gpr(ctx, a->m, pointer, mac_control(a));
    return true;
}

static bool trans_COMOV(DisasContext *ctx, arg_mac *a) {
    enum MacPointerMode idx_mode = a->n & 7;

    if (!check_mac_pointer(ctx, a) || idx_mode == MAC_POINTER_INVALID || mac_function(a) != 0)
        return false;

    TCGv_i32 idx = load_mac_register(idx_offset(a));
    TCGv_i32 pointer = load_gpr(ctx, a->m);
    TCGv_i32 value = load_data(extend_pointer(ctx, pointer), false);
    store_data(make_idx_address(idx), value, false);
    set_move_flags(ctx, value, false);
    count_repeat(a);
    step_mac_idx(idx_offset(a), idx, idx_mode);
    step_mac_gpr(ctx, a->m, pointer, mac_control(a));
    return true;
}

static bool check_mac_store(const arg_mac *a) {
    uint32_t reg = mac_function(a) >> 3;

    if ((mac_function(a) & 7) || a->n != a->m)
        return false;
    return reg <= MAC_REGISTER_MRW && reg != MAC_REGISTER_RESERVED;
}

static TCGv_i32 load_mac_store_value(const arg_mac *a) {
    TCGv_i32 value;

    switch ((enum MacRegister) (mac_function(a) >> 3)) {
        case MAC_REGISTER_MSW:
            return load_mac_register(offsetof(CPUC166State, mac.msw));
        case MAC_REGISTER_MAH:
            return load_mac_register(offsetof(CPUC166State, mac.mah));
        case MAC_REGISTER_MAS:
            value = tcg_temp_new_i32();
            gen_helper_mac_limit(value, tcg_env);
            return value;
        case MAC_REGISTER_MAL:
            return load_mac_register(offsetof(CPUC166State, mac.mal));
        case MAC_REGISTER_MCW:
            return load_mac_register(offsetof(CPUC166State, mac.mcw));
        case MAC_REGISTER_MRW:
            return load_mac_register(offsetof(CPUC166State, mac.mrw));
        case MAC_REGISTER_RESERVED:
            break;
    }
    g_assert_not_reached();
}

static bool trans_COSTORE_reg(DisasContext *ctx, arg_mac *a) {
    if (!check_mac(ctx, a) || !check_mac_store(a) || mac_control(a))
        return false;

    store_gpr(ctx, a->n, load_mac_store_value(a));
    count_repeat(a);
    return true;
}

static bool trans_COSTORE_mem(DisasContext *ctx, arg_mac *a) {
    if (!check_mac_pointer(ctx, a) || !check_mac_store(a))
        return false;

    TCGv_i32 pointer = load_gpr(ctx, a->n);
    store_data(extend_pointer(ctx, pointer), load_mac_store_value(a), false);
    count_repeat(a);
    step_mac_gpr(ctx, a->n, pointer, mac_control(a));
    return true;
}

/* System control */

static bool trans_NOP(DisasContext *_ctx, arg_NOP *_a) {
    return true;
}

/* Only the ESFR mode outlives a nested instruction, unless that one is the last of the outer sequence. */
static void begin_ext(DisasContext *ctx, uint32_t count, uint32_t mode) {
    ctx->next_ext_state = (ctx->next_ext_state & C166_EXT_ESFR) | mode | (count + 1);
}

static bool trans_ATOMIC(DisasContext *ctx, arg_ATOMIC *a) {
    begin_ext(ctx, a->count, 0);
    return true;
}

static bool trans_EXTR(DisasContext *ctx, arg_EXTR *a) {
    begin_ext(ctx, a->count, C166_EXT_ESFR);
    return true;
}

static uint32_t ext_override(bool is_page, bool is_esfr) {
    uint32_t mode = is_page ? C166_EXT_PAGE : C166_EXT_SEGMENT;

    return (mode << C166_EXT_MODE_SHIFT) | (is_esfr ? C166_EXT_ESFR : 0);
}

static bool trans_EXT_i(DisasContext *ctx, arg_EXT_i *a) {
    uint32_t base = a->page ? (a->value & C166_DPP_PN) << 14 : (a->value & 0xFF) << 16;

    begin_ext(ctx, a->count, ext_override(a->page, a->esfr));
    tcg_gen_st_i32(tcg_constant_i32(base), tcg_env, offsetof(CPUC166State, ext_base));
    return true;
}

static bool trans_EXT_r(DisasContext *ctx, arg_EXT_r *a) {
    TCGv_i32 base = load_gpr(ctx, a->n);

    begin_ext(ctx, a->count, ext_override(a->page, a->esfr));
    tcg_gen_andi_i32(base, base, a->page ? C166_DPP_PN : 0xFF);
    tcg_gen_shli_i32(base, base, a->page ? 14 : 16);
    tcg_gen_st_i32(base, tcg_env, offsetof(CPUC166State, ext_base));
    return true;
}

/* A protected instruction holds the inverted opcode and two more copies of it. */
static bool check_protected(DisasContext *ctx, uint32_t opcode, const arg_ni *a) {
    if (a->n == (~opcode & 0xFF) && a->imm == opcode * 0x0101)
        return true;
    raise_class_b(ctx, C166_TFR_PRTFLT);
    return false;
}

static bool trans_IDLE(DisasContext *ctx, arg_IDLE *a) {
    if (!check_protected(ctx, 0x87, a))
        return true;
    store_ext_state(ctx);
    gen_helper_idle(tcg_env, tcg_constant_i32(ctx->next_pc));
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static bool trans_PWRDN(DisasContext *ctx, arg_PWRDN *a) {
    if (!check_protected(ctx, 0x97, a))
        return true;
    translator_io_start(&ctx->base);
    gen_helper_pwrdn(tcg_env, tcg_constant_i32(ctx->next_pc));
    ctx->base.is_jmp = DISAS_EXIT;
    return true;
}

/* The signal reaches a timer, so it is the last instruction of the block. */
static bool send_signal(DisasContext *ctx, uint32_t opcode, const arg_ni *a, void (*fn)(TCGv_ptr)) {
    if (!check_protected(ctx, opcode, a))
        return true;
    translator_io_start(&ctx->base);
    fn(tcg_env);
    ctx->base.is_jmp = DISAS_EXIT;
    return true;
}

static bool trans_DISWDT(DisasContext *ctx, arg_DISWDT *a) {
    return send_signal(ctx, 0xA5, a, gen_helper_diswdt);
}

static bool trans_SRVWDT(DisasContext *ctx, arg_SRVWDT *a) {
    return send_signal(ctx, 0xA7, a, gen_helper_srvwdt);
}

static bool trans_EINIT(DisasContext *ctx, arg_EINIT *a) {
    if (ctx->env->model->accepts_invalid_einit) {
        translator_io_start(&ctx->base);
        gen_helper_einit(tcg_env);
        if (check_protected(ctx, 0xB5, a))
            ctx->base.is_jmp = DISAS_EXIT;
        return true;
    }
    return send_signal(ctx, 0xB5, a, gen_helper_einit);
}

static bool trans_SRST(DisasContext *ctx, arg_SRST *a) {
    return send_signal(ctx, 0xB7, a, gen_helper_srst);
}

/* Translation loop */

static void c166_tr_init_disas_context(DisasContextBase *base, CPUState *cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);

    ctx->env = cpu_env(cs);
    ctx->ext_state = base->tb->flags & C166_EXT_STATE;
    ctx->stored_ext_state = ctx->ext_state;
    ctx->next_pc = base->pc_first;
    ctx->is_crossed = base->tb->flags & C166_TB_CROSSED;
    ctx->is_signed_division = base->tb->flags & C166_TB_AFTER_DIVISION;
    ctx->bank_window = base->tb->flags & (C166_TB_OLD_BANK | C166_TB_OLD_BANK_READS);
    ctx->is_dpp_written = base->tb->flags & C166_TB_OLD_DPP;
    ctx->written_dpp = (base->tb->flags & C166_TB_OLD_DPP_INDEX) >> C166_TB_OLD_DPP_INDEX_SHIFT;
}

static void c166_tr_tb_start(DisasContextBase *base, CPUState *_cs) {
    if (base->tb->flags & C166_TB_AFTER_DIVISION)
        set_block_flag(C166_TB_AFTER_DIVISION, false);
    if (base->tb->flags & C166_TB_UNLOCKED)
        set_block_flag(C166_TB_UNLOCKED, false);
    if (base->tb->flags & C166_TB_OLD_DPP)
        set_block_flag(C166_TB_OLD_DPP | C166_TB_OLD_DPP_INDEX, false);
}

/* The effects of the previous instructions on the next one. */
static uint32_t pipeline_flags(const DisasContext *ctx) {
    uint32_t flags = ctx->bank_window;

    if (ctx->is_signed_division && ctx->env->model->corrupts_division_overflow)
        flags |= C166_TB_AFTER_DIVISION;
    if (ctx->is_dpp_written)
        flags |= C166_TB_OLD_DPP | (ctx->written_dpp << C166_TB_OLD_DPP_INDEX_SHIFT);
    return flags;
}

static void c166_tr_insn_start(DisasContextBase *base, CPUState *_cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);

    tcg_gen_insn_start(base->pc_next, ctx->ext_state | pipeline_flags(ctx), 0);
}

/* A block stays in its first page. An instruction at the end of a segment has its own block. */
static bool is_block_complete(const DisasContext *ctx) {
    if ((ctx->base.pc_next ^ ctx->base.pc_first) & TARGET_PAGE_MASK)
        return true;
    return (ctx->next_pc & 0xFFFF) == 0xFFFE;
}

static void finish_odd_word(DisasContext *ctx) {
    if (!ctx->is_odd_word_allowed)
        gen_helper_check_odd_word(tcg_env);
    if (ctx->base.is_jmp == DISAS_NEXT)
        ctx->base.is_jmp = DISAS_TOO_MANY;
}

static void c166_tr_translate_insn(DisasContextBase *base, CPUState *_cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);
    TCGOp *insn_start = base->insn_start;

    if (base->tb->flags & C166_TB_IDLE) {
        gen_helper_idle_wait(tcg_env);
        base->pc_next += 2;
        base->is_jmp = DISAS_NORETURN;
        return;
    }

    ctx->pc = ctx->next_pc;
    ctx->next_ext_state = advance_ext_state(ctx->ext_state);
    ctx->is_psw_written = false;
    ctx->is_odd_word_allowed = false;
    ctx->is_after_signed_division = ctx->is_signed_division;
    ctx->is_signed_division = false;
    ctx->is_dpp_old = ctx->is_dpp_written;
    ctx->old_dpp = ctx->written_dpp;
    ctx->is_dpp_written = false;
    if (base->tb->flags & C166_TB_ODD_WORD) {
        uint32_t flags = base->tb->flags & (C166_TB_UNSEGMENTED | C166_TB_CROSSED | C166_TB_COUNTED);
        tcg_gen_st_i32(tcg_constant_i32(flags), tcg_env, offsetof(CPUC166State, block_flags));
        tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(CPUC166State, is_operand_illegal));
    } else if (is_counted(ctx)) {
        gen_helper_count_delays(tcg_env);
    }

    select_banks(ctx);

    /* A simple instruction takes two cycles, the translator loop counts one of them. */
    count_cycles(ctx, 1, false);
    if (!decode_insn(ctx, next_word(ctx)))
        raise_class_b(ctx, C166_TFR_UNDOPC);

    tcg_set_insn_start_param(insn_start, 2, base->pc_next - ctx->pc);
    ctx->ext_state = ctx->next_ext_state;
    if (base->tb->flags & C166_TB_ODD_WORD)
        finish_odd_word(ctx);
    if (base->is_jmp == DISAS_NEXT && is_block_complete(ctx))
        base->is_jmp = DISAS_TOO_MANY;
}

static void c166_tr_tb_stop(DisasContextBase *base, CPUState *_cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);

    if (ctx->is_signed_division && ctx->env->model->corrupts_division_overflow)
        set_block_flag(C166_TB_AFTER_DIVISION, true);
    if (ctx->is_dpp_written)
        set_block_flag(C166_TB_OLD_DPP | (ctx->written_dpp << C166_TB_OLD_DPP_INDEX_SHIFT), true);

    switch (base->is_jmp) {
        case DISAS_NEXT:
        case DISAS_TOO_MANY:
            goto_tb(ctx, 0, ctx->next_pc);
            break;
        case DISAS_UPDATE:
            store_ext_state(ctx);
            tcg_gen_movi_i32(cpu_pc, ctx->next_pc);
            tcg_gen_lookup_and_goto_ptr();
            break;
        case DISAS_EXIT:
            store_ext_state(ctx);
            tcg_gen_movi_i32(cpu_pc, ctx->next_pc);
            tcg_gen_exit_tb(NULL, 0);
            break;
        case DISAS_NORETURN:
            break;
        default:
            g_assert_not_reached();
    }
}

static const TranslatorOps c166_tr_ops = {
    .init_disas_context = c166_tr_init_disas_context,
    .tb_start = c166_tr_tb_start,
    .insn_start = c166_tr_insn_start,
    .translate_insn = c166_tr_translate_insn,
    .tb_stop = c166_tr_tb_stop,
};

void c166_cpu_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc) {
    DisasContext ctx = { };

    if (tb->flags & C166_TB_COUNTED)
        *max_insns = 1;
    translator_loop(cs, tb, max_insns, pc, host_pc, &c166_tr_ops, &ctx.base, TCG_TYPE_I32);
}
