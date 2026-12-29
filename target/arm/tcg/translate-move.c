/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "translate.h"
#include "translate-a32.h"
#include "exec/translator.h"
#include "move.h"

static void gen_transfer(DisasContext *s, uint32_t insn)
{
    bool is_buffer = extract32(insn, 5, 1);
    bool is_read = extract32(insn, 20, 1);
    int crn = extract32(insn, 16, 4);
    int rd = extract32(insn, 12, 4);
    int buffer_offset = offsetof(CPUARMState, move.buffer[crn]);
    TCGv_i32 reg = tcg_constant_i32(crn & 7);
    TCGv_i32 value;

    if (!is_read) {
        value = load_reg(s, rd);
        if (is_buffer) {
            tcg_gen_st_i32(value, tcg_env, buffer_offset);
        } else {
            gen_helper_move_register_write(tcg_env, reg, value);
        }
        return;
    }

    value = tcg_temp_new_i32();
    if (is_buffer) {
        tcg_gen_ld_i32(value, tcg_env, buffer_offset);
    } else {
        gen_helper_move_register_read(value, tcg_env, reg);
    }
    if (rd == 15) {
        gen_set_nzcv(value);
    } else {
        store_reg(s, rd, value);
    }
}

static TCGv_i32 gen_load_word(DisasContext *s, TCGv_i32 base, int offset)
{
    TCGv_i32 address = tcg_temp_new_i32();
    TCGv_i32 word = tcg_temp_new_i32();

    tcg_gen_addi_i32(address, base, offset);
    gen_aa32_ld_i32(s, word, address, get_mem_index(s), MO_UL);
    return word;
}

static void gen_line_load(DisasContext *s, TCGv_i32 address)
{
    gen_helper_move_line_load_first(tcg_env, gen_load_word(s, address, 0));
    gen_helper_move_line_load_second(tcg_env, gen_load_word(s, address, 4));
}

/* A block that is not aligned to a word takes a third word and a cycle. */
static void gen_accumulate(DisasContext *s, TCGv_i32 address)
{
    TCGv_i32 low = gen_load_word(s, address, 0);
    TCGv_i32 high = gen_load_word(s, address, 4);
    TCGv_i32 next = tcg_temp_new_i32();
    TCGv_i64 reference = tcg_temp_new_i64();
    TCGLabel *is_aligned = gen_new_label();

    tcg_gen_movi_i32(next, 0);
    tcg_gen_brcondi_i32(TCG_COND_EQ, load_cpu_field(move.byte_offset), 0,
                        is_aligned);
    tcg_gen_mov_i32(next, gen_load_word(s, address, 8));
    if (s->arm9e_cycles) {
        translator_count_cycles(&s->base, 1, true);
    }
    gen_set_label(is_aligned);

    tcg_gen_concat_i32_i64(reference, low, high);
    gen_helper_move_accumulate(tcg_env, reference, next);
}

static void gen_load(DisasContext *s, uint32_t insn)
{
    bool is_pre_indexed = extract32(insn, 24, 1);
    bool is_up = extract32(insn, 23, 1);
    bool has_writeback = extract32(insn, 21, 1);
    bool is_accumulate = extract32(insn, 12, 1);
    int rn = extract32(insn, 16, 4);
    int offset = extract32(insn, 0, 8) * 4;
    TCGv_i32 base = load_reg(s, rn);
    TCGv_i32 indexed = tcg_temp_new_i32();

    tcg_gen_addi_i32(indexed, base, is_up ? offset : -offset);
    TCGv_i32 address = is_pre_indexed ? indexed : base;

    if (is_accumulate) {
        gen_accumulate(s, address);
    } else {
        gen_line_load(s, address);
    }
    if (has_writeback) {
        store_reg(s, rn, indexed);
    }
}

bool arm_translate_move(DisasContext *s, uint32_t insn)
{
    if (arm_is_move_transfer(insn)) {
        gen_transfer(s, insn);
        return true;
    }
    if (arm_is_move_load(insn)) {
        gen_load(s, insn);
        return true;
    }
    return false;
}
