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
