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
