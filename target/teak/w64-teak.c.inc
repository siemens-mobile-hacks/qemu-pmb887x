/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * WASM PORT FAST PATH (removable): Teak on the wasm64 TCG backend.
 * Remove this include and its CONFIG_TCG_WASM64 hooks in translate.c.
 */
/*
 * Match teak_mov_read_register(). Full A0/A1 sources put their low word
 * on the bus unchanged. For a half-register the 32-bit saturation and
 * sticky limit flag apply before selecting the high or low word.
 */
static void w64_teak_mov_accumulator(TCGv_i32 value, uint8_t code)
{
    TCGv_i64 accumulator = tcg_temp_new_i64();

    tcg_gen_ld_i64(accumulator, tcg_env, teak_accumulator_register_offset(code));
    if (code != 24 && code != 25) {
        if (!teak_block_mode.specialized || !teak_block_mode.sat) {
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
