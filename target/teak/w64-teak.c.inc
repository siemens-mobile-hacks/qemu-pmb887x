/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * WASM PORT FAST PATH (removable): Teak on the wasm64 TCG backend.
 * Remove this include and its CONFIG_TCG_WASM64 hooks in translate.c.
 */
/*
 * REG reads take the selected word directly. MOV reads of a half-register
 * first apply 32-bit saturation and the sticky limit flag. Full A0/A1
 * sources always put their low word on the bus unchanged.
 */
static void w64_teak_read_accumulator(TCGv_i32 value, uint8_t code, bool mov)
{
    TCGv_i64 accumulator = tcg_temp_new_i64();

    if (code == 11) {
        code = 25;  /* REG p reads A1[15:0]. */
    }
    tcg_gen_ld_i64(accumulator, tcg_env, teak_accumulator_register_offset(code));
    if (code != 24 && code != 25) {
        if (mov && (!teak_block_mode.specialized || !teak_block_mode.sat)) {
            tcg_gen_sextract_i64(accumulator, accumulator, 0,
                                 TEAK_ACCUMULATOR_BITS);
            teak_emit_data_bus_saturation(accumulator);
        }
        if (code <= 17 || code >= 28) {
            tcg_gen_shri_i64(accumulator, accumulator, 16);
        }
    }
    tcg_gen_extrl_i64_i32(value, accumulator);
    tcg_gen_andi_i32(value, value, 0xffff);
}

/* Match teak_mov_write_register. High and full writes sign-extend, low
 * writes clear the rest of the accumulator. All three update the flags. */
static void w64_teak_mov_write(TCGv_i32 value, uint8_t code)
{
    TCGv_i64 a = tcg_temp_new_i64();

    tcg_gen_extu_i32_i64(a, value);
    if (code == 24 || code == 25) {
        tcg_gen_ext16s_i64(a, a);
    } else if (code <= 17 || code >= 28) {
        tcg_gen_shli_i64(a, a, 16);
        tcg_gen_ext32s_i64(a, a);
    } else {
        tcg_gen_ext16u_i64(a, a);
    }
    teak_emit_accumulator_value_flags(a);
    tcg_gen_st_i64(a, tcg_env, teak_accumulator_register_offset(code));
}

/*
 * An entire block-repeat body in one TB can branch to its own prologue.
 * Place the label before gen_tb_start so every iteration still checks
 * pending exits, tests the cycle budget and charges the block's cycles.
 * A partial translation, resumed repeat or split fetch needs a new key.
 */
static void w64_teak_repeat_begin(DisasContext *ctx)
{
    DisasContextBase *base = &ctx->base;

    if (ctx->ends_block_repeat && !ctx->fetch_split && !ctx->repeat_resume &&
        !ctx->splits_block_repeat_end && !ctx->splits_delayed_return_slot &&
        base->pc_first == teak_code_address(ctx->program_bank,
                                            ctx->block_repeat_start) &&
        !(tb_cflags(base->tb) & (CF_COUNT_MASK | CF_NOIRQ | CF_USE_ICOUNT)) &&
        translator_use_goto_tb(base, base->pc_first)) {
        ctx->repeat_block = gen_new_label();
        gen_set_label(ctx->repeat_block);
    }
}

/* ALB reads each selected half without saturation and preserves the
 * other half and the four extension bits. See teak_alb_result(). */
static bool w64_teak_alb(const TeakInsn *insn)
{
    uint8_t code = insn->register_code;
    int reg = teak_plain_register_offset(code);
    uint16_t mask = insn->expansion;
    TCGv_i32 word, flag;
    bool add = insn->alb_operation == TEAK_ALB_ADDV;

    if (reg < 0 && !(code >= 16 && code <= 19) &&
        !(code >= 26 && code <= 29)) {
        return false;
    }

    word = teak_emit_register_read(insn, code);
    flag = tcg_temp_new_i32();
    switch (insn->alb_operation) {
    case TEAK_ALB_TST0:
    case TEAK_ALB_TST1:
        tcg_gen_andi_i32(word, word, mask);
        tcg_gen_setcondi_i32(TCG_COND_EQ, flag, word,
                             insn->alb_operation == TEAK_ALB_TST0 ? 0 : mask);
        tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fz));
        return true;
    case TEAK_ALB_SET:
        tcg_gen_ori_i32(word, word, mask);
        break;
    case TEAK_ALB_RST:
        tcg_gen_andi_i32(word, word, ~mask);
        break;
    case TEAK_ALB_CHNG:
        tcg_gen_xori_i32(word, word, mask);
        break;
    case TEAK_ALB_ADDV:
    case TEAK_ALB_CMPV:
    case TEAK_ALB_SUBV:
        tcg_gen_addi_i32(word, word, add ? mask : -mask);
        /* A carry or a borrow puts the unsigned result above 0xffff. */
        tcg_gen_setcondi_i32(TCG_COND_GTU, flag, word, UINT16_MAX);
        tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fc0));
        tcg_gen_ext16u_i32(word, word);
        break;
    default:
        g_assert_not_reached();
    }
    tcg_gen_setcondi_i32(TCG_COND_EQ, flag, word, 0);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fz));
    tcg_gen_shri_i32(flag, word, 15);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fm));
    if (insn->alb_operation == TEAK_ALB_CMPV) {
        return true;
    }
    if (reg >= 0) {
        tcg_gen_st16_i32(word, tcg_env, reg);
    } else {
        size_t offset = teak_accumulator_register_offset(code);
        int shift = code <= 17 || code >= 28 ? 16 : 0;
        TCGv_i64 accum = tcg_temp_new_i64();
        TCGv_i64 operand = tcg_temp_new_i64();

        tcg_gen_ld_i64(accum, tcg_env, offset);
        tcg_gen_extu_i32_i64(operand, word);
        tcg_gen_deposit_i64(accum, accum, operand, shift, 16);
        tcg_gen_sextract_i64(accum, accum, 0, TEAK_ACCUMULATOR_BITS);
        tcg_gen_st_i64(accum, tcg_env, offset);
    }
    return true;
}
