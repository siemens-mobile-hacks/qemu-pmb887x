/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "exec/translation-block.h"
#include "exec/translator.h"
#include "tcg/tcg-op-common.h"
#include "tcg/tcg.h"

#include "target/teak/cpu.h"
#include "target/teak/internal.h"

#define HELPER_H "target/teak/helper.h"
#include "exec/helper-proto.h.inc"
#include "exec/helper-gen.h.inc"
#include "exec/helper-info.c.inc"
#undef HELPER_H

#define TEAK_TCG_MAX_BLOCK_INSTRUCTIONS 64
#define TEAK_BANK_CFGI  BIT(0)
#define TEAK_BANK_R4    BIT(1)
#define TEAK_BANK_R1    BIT(2)
#define TEAK_BANK_R0    BIT(3)
#define TEAK_TCG_CALL_NO_FLAG_READS BIT(0)
#define TEAK_TCG_CALL_NO_MODE_WRITES    BIT(1)
#define TEAK_TCG_CALL_NO_REGISTER_ACCESS    BIT(2)
#define TEAK_TCG_MAX_KNOWN_FIELDS   32
#define TEAK_TCG_REGISTER_BYTES 128

/* tb_gen_code() retries a translation that ends with this code with half of the instructions. */
#define TEAK_TRANSLATE_TOO_LARGE    -2

typedef struct DisasContext DisasContext;
typedef struct TeakTcgKnownField TeakTcgKnownField;
typedef struct TeakTcgKnownFields TeakTcgKnownFields;
typedef struct TeakTcgMode TeakTcgMode;
typedef struct TeakTcgRegisterRange TeakTcgRegisterRange;
typedef struct TeakTcgSwapMapping TeakTcgSwapMapping;

typedef enum TeakTcgAccumulatorSlot TeakTcgAccumulatorSlot;

enum TeakTcgAccumulatorSlot {
    TEAK_TCG_ACCUMULATOR_A0,
    TEAK_TCG_ACCUMULATOR_A1,
    TEAK_TCG_ACCUMULATOR_B0,
    TEAK_TCG_ACCUMULATOR_B1,
    TEAK_TCG_ACCUMULATOR_COUNT,
};

struct TeakTcgSwapMapping {
    TeakTcgAccumulatorSlot destination_sources[TEAK_TCG_ACCUMULATOR_COUNT];
    TeakTcgAccumulatorSlot flags_source;
};

struct TeakTcgMode {
    bool specialized;
    uint8_t product_shift;
    uint8_t modulo_enable;
    uint8_t sat;
    uint8_t sata;
};

struct TeakTcgKnownField {
    size_t offset;
    size_t size;
    TCGTemp *value;
    TCGType type;
};

struct TeakTcgKnownFields {
    bool is_set;
    size_t count;
    TeakTcgKnownField fields[TEAK_TCG_MAX_KNOWN_FIELDS];
};

struct TeakTcgRegisterRange {
    size_t first;
    size_t end;
};

struct DisasContext {
    DisasContextBase base;
    CPUTeakState *env;
    uint32_t program_bank;
    vaddr fetch_end;

    bool lp;
    uint8_t bcn;
    uint16_t block_repeat_start;
    uint16_t block_repeat_end;
    bool repeat_resume;
    bool fetch_split;
    uint16_t split_target;
    uint16_t split_word;

    TeakTranslationError error;
    uint16_t error_address;
    bool ends_block_repeat;
    bool splits_block_repeat_end;
    bool splits_delayed_return_slot;

    TCGLabel *repeat;
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): whole block-repeat back-edge. */
    TCGLabel *repeat_block;
#endif
    TCGLabel *main_loop_exit;
    TCGLabel *early_exits[TEAK_TCG_MAX_BLOCK_INSTRUCTIONS];
    TCGv_i32 delayed_target;
    TCGOp *last_checked_op;
    uint8_t goto_tb_count;
    bool state_key_unknown;
    bool may_unmask_interrupts;

    uint16_t instruction_count;
    TeakInsn instructions[TEAK_TCG_MAX_BLOCK_INSTRUCTIONS];
};

static TCGv_i32 teak_memory_pc;
static TCGv_i32 teak_memory_cycles_left;
static GHashTable *teak_call_effects;
static TeakTcgMode teak_block_mode;

static const size_t teak_flag_offsets[] = {
    offsetof(TeakState, fz),
    offsetof(TeakState, fm),
    offsetof(TeakState, fn),
    offsetof(TeakState, fv),
    offsetof(TeakState, fe),
    offsetof(TeakState, fc0),
    offsetof(TeakState, fc1),
    offsetof(TeakState, flm),
    offsetof(TeakState, fvl),
    offsetof(TeakState, fr),
};

static const size_t teak_mode_offsets[] = {
    offsetof(TeakState, product_shift),
    offsetof(TeakState, modulo_enable),
    offsetof(TeakState, sat),
    offsetof(TeakState, sata),
};

static const TeakTcgRegisterRange teak_register_ranges[] = {
    { offsetof(TeakState, a), offsetof(TeakState, trace_pc) },
    { offsetof(TeakState, r), offsetof(TeakState, repc) },
    { offsetof(TeakState, shift_value), offsetof(TeakState, mixp) },
    { offsetof(TeakState, fz), offsetof(TeakState, ie) },
    { offsetof(TeakState, product_extension), offsetof(TeakState, interrupt_mask) },
};

#define TEAK_TCG_ALL_FLAGS  ((uint16_t) (BIT(ARRAY_SIZE(teak_flag_offsets)) - 1))

static void teak_mark_call(uint32_t effects) {
    g_hash_table_insert(teak_call_effects, tcg_last_op(), GUINT_TO_POINTER(effects));
}

static uint32_t teak_call_get_effects(const TCGOp *op) {
    return GPOINTER_TO_UINT(g_hash_table_lookup(teak_call_effects, op));
}

static bool teak_is_status_register(uint8_t register_code) {
    return register_code >= 8 && register_code <= 10;
}

static uint32_t teak_register_write_effects(uint8_t register_code) {
    return teak_is_status_register(register_code) ? 0 : TEAK_TCG_CALL_NO_MODE_WRITES;
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): keep mapped accesses in the same
 * TCG basic block, so live values need not spill at each RAM access. */
static void teak_emit_data_read(TCGv_i32 result, TCGv_i32 address, TeakDataSpace space) {
    switch (space) {
    case TEAK_DATA_SPACE_ALL:
        gen_helper_w64_teak_read_all(result, tcg_env, address, teak_memory_pc, teak_memory_cycles_left);
        break;
    case TEAK_DATA_SPACE_XZ:
        gen_helper_w64_teak_read_xz(result, tcg_env, address, teak_memory_pc, teak_memory_cycles_left);
        break;
    case TEAK_DATA_SPACE_Y:
        gen_helper_w64_teak_read_y(result, tcg_env, address, teak_memory_pc, teak_memory_cycles_left);
        break;
    default:
        g_assert_not_reached();
    }
    teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES | TEAK_TCG_CALL_NO_REGISTER_ACCESS);
}

static void teak_emit_data_write(TCGv_i32 address, TCGv_i32 value) {
    gen_helper_w64_teak_write(tcg_env, address, value, teak_memory_pc, teak_memory_cycles_left);
    teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES | TEAK_TCG_CALL_NO_REGISTER_ACCESS);
}
#else
static TCGv_ptr teak_emit_data_page(TCGv_i32 address, size_t table_offset) {
    TCGv_i32 entry_offset = tcg_temp_new_i32();
    TCGv_ptr entry = tcg_temp_new_ptr();
    TCGv_ptr page = tcg_temp_new_ptr();

    tcg_gen_shri_i32(entry_offset, address, TEAK_DATA_PAGE_SHIFT);
    tcg_gen_muli_i32(entry_offset, entry_offset, sizeof(const uint16_t *));
    tcg_gen_ext_i32_ptr(entry, entry_offset);
    tcg_gen_add_ptr(entry, entry, tcg_env);
    tcg_gen_ld_ptr(page, entry, table_offset);
    return page;
}

static TCGv_ptr teak_emit_data_word_pointer(TCGv_ptr page, TCGv_i32 address) {
    TCGv_i32 word_offset = tcg_temp_new_i32();
    TCGv_ptr pointer = tcg_temp_new_ptr();

    tcg_gen_andi_i32(word_offset, address, TEAK_DATA_PAGE_WORDS - 1);
    tcg_gen_muli_i32(word_offset, word_offset, sizeof(uint16_t));
    tcg_gen_ext_i32_ptr(pointer, word_offset);
    tcg_gen_add_ptr(pointer, pointer, page);
    return pointer;
}

static void teak_emit_data_read(TCGv_i32 result, TCGv_i32 address, TeakDataSpace space) {
    TCGLabel *slow = gen_new_label();
    TCGLabel *done = gen_new_label();
    TCGv_ptr page = teak_emit_data_page(address, offsetof(CPUTeakState, data_map.read_pages[space]));

    tcg_gen_brcondi_ptr(TCG_COND_EQ, page, 0, slow);
    tcg_gen_ld16u_i32(result, teak_emit_data_word_pointer(page, address), 0);
    tcg_gen_br(done);

    gen_set_label(slow);
    gen_helper_teak_tcg_data_read_at(result, tcg_env, address, teak_memory_pc, teak_memory_cycles_left);
    teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES | TEAK_TCG_CALL_NO_REGISTER_ACCESS);
    gen_set_label(done);
}

static void teak_emit_data_write(TCGv_i32 address, TCGv_i32 value) {
    TCGLabel *slow = gen_new_label();
    TCGLabel *done = gen_new_label();
    TCGv_ptr page = teak_emit_data_page(address, offsetof(CPUTeakState, data_map.write_pages));

    tcg_gen_brcondi_ptr(TCG_COND_EQ, page, 0, slow);
    tcg_gen_st16_i32(value, teak_emit_data_word_pointer(page, address), 0);
    tcg_gen_br(done);

    gen_set_label(slow);
    gen_helper_teak_tcg_data_write_at(tcg_env, address, value, teak_memory_pc, teak_memory_cycles_left);
    teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES | TEAK_TCG_CALL_NO_REGISTER_ACCESS);
    gen_set_label(done);
}
#endif

static uint16_t teak_env_field_mask(const TCGOp *op, size_t size, const size_t *field_offsets, size_t field_count) {
    if (arg_temp(op->args[1]) != tcgv_ptr_temp(tcg_env))
        return 0;

    size_t offset = op->args[2];
    uint16_t mask = 0;
    for (size_t i = 0; i < field_count; i++) {
        if (field_offsets[i] >= offset && field_offsets[i] < offset + size)
            mask |= BIT(i);
    }
    return mask;
}

static uint16_t teak_env_flag_mask(const TCGOp *op, size_t size) {
    return teak_env_field_mask(op, size, teak_flag_offsets, ARRAY_SIZE(teak_flag_offsets));
}

static size_t teak_store_size(const TCGOp *op) {
    switch (op->opc) {
        case INDEX_op_st8:
            return 1;
        case INDEX_op_st16:
            return 2;
        case INDEX_op_st32:
            return 4;
        case INDEX_op_st:
            return tcg_type_size(TCGOP_TYPE(op));
        default:
            return 0;
    }
}

static bool teak_is_register_field(size_t offset, size_t size) {
    for (size_t i = 0; i < ARRAY_SIZE(teak_register_ranges); i++) {
        const TeakTcgRegisterRange *range = &teak_register_ranges[i];

        if (offset - range->first <= range->end - range->first && size <= range->end - offset)
            return true;
    }
    return false;
}

static size_t teak_env_load_size(const TCGOp *op) {
    switch (op->opc) {
        case INDEX_op_ld8u:
        case INDEX_op_ld8s:
            return 1;
        case INDEX_op_ld16u:
        case INDEX_op_ld16s:
            return 2;
        case INDEX_op_ld32u:
        case INDEX_op_ld32s:
            return 4;
        case INDEX_op_ld:
            return tcg_type_size(TCGOP_TYPE(op));
        default:
            return 0;
    }
}

static bool teak_is_env_access(const TCGOp *op) {
    return arg_temp(op->args[1]) == tcgv_ptr_temp(tcg_env);
}

static void teak_known_fields_forget_range(TeakTcgKnownFields *known, size_t offset, size_t size) {
    size_t kept = 0;

    for (size_t i = 0; i < known->count; i++) {
        TeakTcgKnownField *field = &known->fields[i];
        bool overlaps = field->offset < offset + size && offset < field->offset + field->size;

        if (!overlaps)
            known->fields[kept++] = *field;
    }
    known->count = kept;
}

static void teak_known_fields_forget_value(TeakTcgKnownFields *known, TCGTemp *value) {
    size_t kept = 0;

    for (size_t i = 0; i < known->count; i++) {
        if (known->fields[i].value != value)
            known->fields[kept++] = known->fields[i];
    }
    known->count = kept;
}

static void teak_known_fields_forget_block_values(TeakTcgKnownFields *known) {
    size_t kept = 0;

    for (size_t i = 0; i < known->count; i++) {
        TCGTempKind kind = known->fields[i].value->kind;

        if (kind == TEMP_TB || kind == TEMP_CONST)
            known->fields[kept++] = known->fields[i];
    }
    known->count = kept;
}

static void teak_known_fields_add(
    TeakTcgKnownFields *known,
    size_t offset,
    size_t size,
    TCGTemp *value,
    TCGType type
) {
    teak_known_fields_forget_range(known, offset, size);
    if (known->count == TEAK_TCG_MAX_KNOWN_FIELDS)
        return;
    known->fields[known->count++] = (TeakTcgKnownField) {
        .offset = offset,
        .size = size,
        .value = value,
        .type = type,
    };
}

static const TeakTcgKnownField *teak_known_fields_find(
    const TeakTcgKnownFields *known,
    size_t offset,
    size_t size
) {
    for (size_t i = 0; i < known->count; i++) {
        const TeakTcgKnownField *field = &known->fields[i];

        if (field->offset == offset && field->size == size)
            return field;
    }
    return NULL;
}

static void teak_known_fields_merge(TeakTcgKnownFields *destination, const TeakTcgKnownFields *source) {
    if (!destination->is_set) {
        *destination = *source;
        return;
    }

    size_t kept = 0;
    for (size_t i = 0; i < destination->count; i++) {
        const TeakTcgKnownField *field = &destination->fields[i];
        const TeakTcgKnownField *other = teak_known_fields_find(source, field->offset, field->size);

        if (other != NULL && other->value == field->value && other->type == field->type)
            destination->fields[kept++] = *field;
    }
    destination->count = kept;
}

static void teak_replace_forwarded_load(TCGOp *load, const TeakTcgKnownField *field) {
    TCGTemp *output = arg_temp(load->args[0]);
    unsigned bits = field->size * 8;
    bool is_signed = load->opc == INDEX_op_ld8s || load->opc == INDEX_op_ld16s || load->opc == INDEX_op_ld32s;

    tcg_ctx->emit_before_op = load;
    if (field->type == TCG_TYPE_I64) {
        if (bits == 64) {
            tcg_gen_mov_i64(temp_tcgv_i64(output), temp_tcgv_i64(field->value));
        } else if (is_signed) {
            tcg_gen_sextract_i64(temp_tcgv_i64(output), temp_tcgv_i64(field->value), 0, bits);
        } else {
            tcg_gen_extract_i64(temp_tcgv_i64(output), temp_tcgv_i64(field->value), 0, bits);
        }
    } else {
        if (bits == 32) {
            tcg_gen_mov_i32(temp_tcgv_i32(output), temp_tcgv_i32(field->value));
        } else if (is_signed) {
            tcg_gen_sextract_i32(temp_tcgv_i32(output), temp_tcgv_i32(field->value), 0, bits);
        } else {
            tcg_gen_extract_i32(temp_tcgv_i32(output), temp_tcgv_i32(field->value), 0, bits);
        }
    }
    tcg_ctx->emit_before_op = NULL;
    tcg_op_remove(tcg_ctx, load);
}

static bool *teak_find_backward_branch_labels(void) {
    g_autofree bool *label_seen = g_new0(bool, tcg_ctx->nb_labels);
    bool *backward = g_new0(bool, tcg_ctx->nb_labels);
    TCGOp *op;

    QTAILQ_FOREACH(op, &tcg_ctx->ops, link) {
        const TCGOpDef *def = &tcg_op_defs[op->opc];

        if (op->opc == INDEX_op_set_label) {
            label_seen[arg_label(op->args[0])->id] = true;
        } else if (op->opc == INDEX_op_br || (def->flags & TCG_OPF_COND_BRANCH) != 0) {
            TCGLabel *label = arg_label(op->args[def->nb_args - 1]);

            if (label_seen[label->id])
                backward[label->id] = true;
        }
    }
    return backward;
}

static void teak_forward_register_loads(void) {
    g_autofree TeakTcgKnownFields *label_known = g_new0(TeakTcgKnownFields, tcg_ctx->nb_labels);
    g_autofree bool *backward = teak_find_backward_branch_labels();
    TeakTcgKnownFields known = { .is_set = true };
    bool reachable = true;
    TCGOp *op;
    TCGOp *next;

    QTAILQ_FOREACH_SAFE(op, &tcg_ctx->ops, link, next) {
        const TCGOpDef *def = &tcg_op_defs[op->opc];

        if (op->opc == INDEX_op_set_label) {
            TCGLabel *label = arg_label(op->args[0]);
            TeakTcgKnownFields *incoming = &label_known[label->id];

            if (reachable)
                teak_known_fields_merge(incoming, &known);
            known = incoming->is_set ? *incoming : (TeakTcgKnownFields) { .is_set = true };
            if (backward[label->id])
                known.count = 0;
            teak_known_fields_forget_block_values(&known);
            reachable = true;
            continue;
        }

        if (op->opc == INDEX_op_br || (def->flags & TCG_OPF_COND_BRANCH) != 0) {
            TCGLabel *label = arg_label(op->args[def->nb_args - 1]);

            if (reachable)
                teak_known_fields_merge(&label_known[label->id], &known);
            if (op->opc == INDEX_op_br)
                reachable = false;
            continue;
        }

        if ((def->flags & TCG_OPF_BB_EXIT) != 0) {
            reachable = false;
            continue;
        }

        if (op->opc == INDEX_op_call) {
            if ((teak_call_get_effects(op) & TEAK_TCG_CALL_NO_REGISTER_ACCESS) == 0)
                known.count = 0;
            for (int i = 0; i < TCGOP_CALLO(op); i++)
                teak_known_fields_forget_value(&known, arg_temp(op->args[i]));
            continue;
        }

        size_t load_size = teak_env_load_size(op);
        if (load_size != 0 && teak_is_env_access(op)) {
            size_t offset = op->args[2];
            const TeakTcgKnownField *field = teak_known_fields_find(&known, offset, load_size);

            if (field != NULL && field->type == TCGOP_TYPE(op)) {
                teak_replace_forwarded_load(op, field);
                continue;
            }
            teak_known_fields_forget_value(&known, arg_temp(op->args[0]));
            if (teak_is_register_field(offset, load_size))
                teak_known_fields_add(&known, offset, load_size, arg_temp(op->args[0]), TCGOP_TYPE(op));
            continue;
        }

        size_t store_size = teak_store_size(op);
        if (store_size != 0 && teak_is_env_access(op)) {
            size_t offset = op->args[2];

            if (teak_is_register_field(offset, store_size)) {
                teak_known_fields_add(&known, offset, store_size, arg_temp(op->args[0]), TCGOP_TYPE(op));
            } else {
                teak_known_fields_forget_range(&known, offset, store_size);
            }
            continue;
        }

        for (int i = 0; i < def->nb_oargs; i++)
            teak_known_fields_forget_value(&known, arg_temp(op->args[i]));
    }
}

static int teak_register_byte_index(size_t offset) {
    int index = 0;

    for (size_t i = 0; i < ARRAY_SIZE(teak_register_ranges); i++) {
        const TeakTcgRegisterRange *range = &teak_register_ranges[i];

        if (offset - range->first < range->end - range->first) {
            index += offset - range->first;
            g_assert(index < TEAK_TCG_REGISTER_BYTES);
            return index;
        }
        index += range->end - range->first;
    }
    return -1;
}

static void teak_mark_register_bytes(unsigned long *live, size_t offset, size_t size, bool is_live) {
    for (size_t i = 0; i < size; i++) {
        int index = teak_register_byte_index(offset + i);

        if (index < 0)
            continue;
        if (is_live) {
            set_bit(index, live);
        } else {
            clear_bit(index, live);
        }
    }
}

static bool teak_register_bytes_are_dead(const unsigned long *live, size_t offset, size_t size) {
    for (size_t i = 0; i < size; i++) {
        int index = teak_register_byte_index(offset + i);

        if (index < 0 || test_bit(index, live))
            return false;
    }
    return true;
}

static void teak_remove_dead_register_stores(void) {
    g_autofree unsigned long *label_live = bitmap_new(TEAK_TCG_REGISTER_BYTES * tcg_ctx->nb_labels);
    DECLARE_BITMAP(live, TEAK_TCG_REGISTER_BYTES);
    TCGOp *op;
    TCGOp *previous;

    bitmap_fill(label_live, TEAK_TCG_REGISTER_BYTES * tcg_ctx->nb_labels);
    bitmap_fill(live, TEAK_TCG_REGISTER_BYTES);

    QTAILQ_FOREACH_REVERSE_SAFE(op, &tcg_ctx->ops, link, previous) {
        const TCGOpDef *def = &tcg_op_defs[op->opc];

        if (op->opc == INDEX_op_set_label) {
            unsigned long *at_label = label_live + BITS_TO_LONGS(TEAK_TCG_REGISTER_BYTES) * arg_label(op->args[0])->id;

            bitmap_copy(at_label, live, TEAK_TCG_REGISTER_BYTES);
            continue;
        }
        if (op->opc == INDEX_op_br || (def->flags & TCG_OPF_COND_BRANCH) != 0) {
            TCGLabel *label = arg_label(op->args[def->nb_args - 1]);
            const unsigned long *at_label = label_live + BITS_TO_LONGS(TEAK_TCG_REGISTER_BYTES) * label->id;

            if (op->opc == INDEX_op_br) {
                bitmap_copy(live, at_label, TEAK_TCG_REGISTER_BYTES);
            } else {
                bitmap_or(live, live, at_label, TEAK_TCG_REGISTER_BYTES);
            }
            continue;
        }
        if ((def->flags & TCG_OPF_BB_EXIT) != 0) {
            bitmap_fill(live, TEAK_TCG_REGISTER_BYTES);
            continue;
        }
        if (op->opc == INDEX_op_call) {
            if ((teak_call_get_effects(op) & TEAK_TCG_CALL_NO_REGISTER_ACCESS) == 0)
                bitmap_fill(live, TEAK_TCG_REGISTER_BYTES);
            continue;
        }

        size_t load_size = teak_env_load_size(op);
        if (load_size != 0 && teak_is_env_access(op)) {
            teak_mark_register_bytes(live, op->args[2], load_size, true);
            continue;
        }

        size_t store_size = teak_store_size(op);
        if (store_size == 0 || !teak_is_env_access(op) || !teak_is_register_field(op->args[2], store_size))
            continue;
        if (teak_register_bytes_are_dead(live, op->args[2], store_size)) {
            tcg_op_remove(tcg_ctx, op);
            continue;
        }
        teak_mark_register_bytes(live, op->args[2], store_size, false);
    }
}

static void teak_remove_dead_flag_stores(void) {
    g_autofree uint16_t *label_live_flags = g_new(uint16_t, tcg_ctx->nb_labels);
    uint16_t live_flags = TEAK_TCG_ALL_FLAGS;
    TCGOp *op;
    TCGOp *previous;

    for (int i = 0; i < tcg_ctx->nb_labels; i++)
        label_live_flags[i] = TEAK_TCG_ALL_FLAGS;

    QTAILQ_FOREACH_REVERSE_SAFE(op, &tcg_ctx->ops, link, previous) {
        switch (op->opc) {
            case INDEX_op_set_label:
                label_live_flags[arg_label(op->args[0])->id] = live_flags;
                break;
            case INDEX_op_br:
                live_flags = label_live_flags[arg_label(op->args[0])->id];
                break;
            case INDEX_op_call:
                if ((teak_call_get_effects(op) & TEAK_TCG_CALL_NO_FLAG_READS) == 0)
                    live_flags = TEAK_TCG_ALL_FLAGS;
                break;
            case INDEX_op_ld8u:
            case INDEX_op_ld8s:
                live_flags |= teak_env_flag_mask(op, 1);
                break;
            case INDEX_op_ld16u:
            case INDEX_op_ld16s:
                live_flags |= teak_env_flag_mask(op, 2);
                break;
            case INDEX_op_ld32u:
            case INDEX_op_ld32s:
                live_flags |= teak_env_flag_mask(op, 4);
                break;
            case INDEX_op_ld:
                live_flags |= teak_env_flag_mask(op, tcg_type_size(TCGOP_TYPE(op)));
                break;
            case INDEX_op_st8: {
                uint16_t stored_flags = teak_env_flag_mask(op, 1);

                if (stored_flags != 0 && (live_flags & stored_flags) == 0) {
                    tcg_op_remove(tcg_ctx, op);
                    break;
                }
                live_flags &= ~stored_flags;
                break;
            }
            default: {
                const TCGOpDef *def = &tcg_op_defs[op->opc];

                if ((def->flags & TCG_OPF_BB_EXIT) != 0)
                    live_flags = TEAK_TCG_ALL_FLAGS;
                if ((def->flags & TCG_OPF_COND_BRANCH) != 0)
                    live_flags |= label_live_flags[arg_label(op->args[def->nb_args - 1])->id];
                break;
            }
        }
    }
}

static bool teak_alu_uses_multiply(TeakAluOperation operation) {
    return operation == TEAK_ALU_MSU || operation == TEAK_ALU_SQR ||
        operation == TEAK_ALU_SQRA;
}

static bool teak_is_repeat(const TeakInsn *instruction) {
    return instruction->opcode == TEAK_OP_REPEAT_IMMEDIATE ||
        instruction->opcode == TEAK_OP_REPEAT_REGISTER;
}

static bool teak_is_block_repeat(const TeakInsn *instruction) {
    return instruction->opcode == TEAK_OP_BLOCK_REPEAT_IMMEDIATE ||
        instruction->opcode == TEAK_OP_BLOCK_REPEAT_REGISTER;
}

static bool teak_is_delayed_return(const TeakInsn *instruction) {
    return instruction->opcode == TEAK_OP_DELAYED_RETURN ||
        instruction->opcode == TEAK_OP_DELAYED_RETURN_INTERRUPT;
}

static uint8_t teak_delayed_transfer_cycles(const TeakInsn *instruction) {
    if (instruction->opcode == TEAK_OP_DELAYED_RETURN)
        return 2;
    if (instruction->opcode == TEAK_OP_DELAYED_RETURN_INTERRUPT)
        return 2;

    switch (instruction->opcode) {
        case TEAK_OP_MOV_IMM_REGISTER:
            return instruction->register_code == 12 ? 1 : 0;
        case TEAK_OP_MOV_REGISTER_REGISTER:
            return instruction->destination_register_code == 12 ? 2 : 0;
        case TEAK_OP_MOV_MIXP_REGISTER:
            return instruction->destination_register_code == 12 ? 2 : 0;
        case TEAK_OP_MOV_DATA_RN_STEP_REGISTER:
            return instruction->register_code == 12 ? 2 : 0;
        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
            return instruction->destination_register_code == 12 ? 2 : 0;
        case TEAK_OP_POP_REGISTER:
        case TEAK_OP_MOV_STACK_REGISTER:
            return instruction->register_code == 12 ? 2 : 0;
        default:
            return 0;
    }
}

/*
 * The cycles of an instruction without PSYNC_FAST (TeakLite 4.41, 4.4). A conditional transfer is counted as taken.
 */
static uint32_t teak_get_cycles(const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_BRANCH_ABSOLUTE:
        case TEAK_OP_CALL_ABSOLUTE:
        case TEAK_OP_CALL_ACCUMULATOR:
        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
        case TEAK_OP_MOVP_RN_RN:
        case TEAK_OP_RETURN:
        case TEAK_OP_RETURN_INTERRUPT:
        case TEAK_OP_RETURN_STACK:
            return 3;
        case TEAK_OP_BRANCH_RELATIVE:
        case TEAK_OP_CALL_RELATIVE:
        case TEAK_OP_NORMALIZE:
        case TEAK_OP_TRAP:
            return 2;
        case TEAK_OP_MOVD_RN_RN:
            return 4;
        default:
            return instruction->words;
    }
}

/* A relative transfer takes the same time when its condition is not met. */
static uint32_t teak_get_not_taken_cycles(const TeakInsn *instruction) {
    return MIN(teak_get_cycles(instruction), 2);
}

static uint32_t teak_get_block_cycles(const DisasContext *ctx, size_t first) {
    uint32_t cycles = 0;

    for (size_t i = first; i < ctx->instruction_count; i++)
        cycles += teak_get_cycles(&ctx->instructions[i]);
    return cycles;
}

static bool teak_is_loop_control(const TeakInsn *instruction) {
    if (teak_delayed_transfer_cycles(instruction) != 0)
        return true;

    switch (instruction->opcode) {
        case TEAK_OP_BRANCH_ABSOLUTE:
        case TEAK_OP_BRANCH_RELATIVE:
        case TEAK_OP_CALL_ABSOLUTE:
        case TEAK_OP_CALL_ACCUMULATOR:
        case TEAK_OP_CALL_RELATIVE:
        case TEAK_OP_BLOCK_REPEAT_IMMEDIATE:
        case TEAK_OP_BLOCK_REPEAT_REGISTER:
        case TEAK_OP_BREAK:
        case TEAK_OP_REPEAT_IMMEDIATE:
        case TEAK_OP_REPEAT_REGISTER:
        case TEAK_OP_RETURN:
        case TEAK_OP_RETURN_INTERRUPT:
        case TEAK_OP_RETURN_STACK:
        case TEAK_OP_DELAYED_RETURN:
        case TEAK_OP_DELAYED_RETURN_INTERRUPT:
        case TEAK_OP_TRAP:
        case TEAK_OP_UNDEFINED:
            return true;
        case TEAK_OP_ALB_REGISTER:
            return instruction->register_code == 12 && teak_alb_modifies_operand(instruction->alb_operation);

        default:
            return false;
    }
}

static bool teak_can_repeat(const TeakInsn *instruction) {
    if (instruction->words != 1)
        return false;
    return instruction->opcode == TEAK_OP_BREAK || !teak_is_loop_control(instruction);
}

static uint8_t teak_delay_slot_cycles(const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_NOP:
        case TEAK_OP_MODA4_ACCUMULATOR:
        case TEAK_OP_MODB3_ACCUMULATOR:
        case TEAK_OP_LIMIT_ACCUMULATOR:
        case TEAK_OP_EXPONENT:
        case TEAK_OP_DIVISION_STEP:
        case TEAK_OP_MINIMUM_MAXIMUM:
        case TEAK_OP_SWAP_ACCUMULATORS:
        case TEAK_OP_BANK_EXCHANGE:
        case TEAK_OP_CONTEXT_STORE:
        case TEAK_OP_CONTEXT_RESTORE:
        case TEAK_OP_LOAD_PRODUCT_SHIFT:
        case TEAK_OP_SHIFT_CONDITIONAL:
        case TEAK_OP_SHIFT_IMMEDIATE:
        case TEAK_OP_MULTIPLY_IMMEDIATE:
        case TEAK_OP_MULTIPLY_DATA_IMM8:
        case TEAK_OP_MULTIPLY_DUAL_RN:
        case TEAK_OP_MULTIPLY_REGISTER:
        case TEAK_OP_MULTIPLY_RN_STEP:
        case TEAK_OP_MOVS_REGISTER:
        case TEAK_OP_MOVS_RN_STEP:
        case TEAK_OP_MOVS_DATA_IMM8:
        case TEAK_OP_MOVSI_REGISTER:
        case TEAK_OP_MOVR_REGISTER:
        case TEAK_OP_MOVR_RN_STEP:
        case TEAK_OP_MOVR_RN_HIGH:
        case TEAK_OP_MOVR_B_ACCUMULATOR:
        case TEAK_OP_MOV_SHORT_REGISTER:
        case TEAK_OP_MOV_ACCUMULATOR_ACCUMULATOR:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_SPECIAL:
        case TEAK_OP_MOV_SPECIAL_ACCUMULATOR:
        case TEAK_OP_MOV_MIXP_REGISTER:
        case TEAK_OP_MOV_REGISTER_MIXP:
        case TEAK_OP_MOV_REGISTER_ICR:
        case TEAK_OP_MOV_REGISTER_B_ACCUMULATOR:
        case TEAK_OP_PUSH_REGISTER:
        case TEAK_OP_POP_REGISTER:
        case TEAK_OP_MOV_IMM8_ACCUMULATOR_LOW:
        case TEAK_OP_MOV_DATA_IMM8_REGISTER:
        case TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR:
        case TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR_HIGH_EU:
        case TEAK_OP_MOV_REGISTER_DATA_IMM8:
        case TEAK_OP_MOV_DATA_RN_STEP_REGISTER:
        case TEAK_OP_MOV_REGISTER_DATA_RN_STEP:
        case TEAK_OP_MOV_DATA_RN_STEP_B_ACCUMULATOR:
        case TEAK_OP_MOV_REGISTER_REGISTER:
        case TEAK_OP_MOV_STACK_REGISTER:
        case TEAK_OP_MOV_DATA_R7_OFFSET7_ACCUMULATOR:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET7:
        case TEAK_OP_ALU_REGISTER_ACCUMULATOR:
        case TEAK_OP_ALU_RN_STEP_ACCUMULATOR:
        case TEAK_OP_ALU_R7_OFFSET7_ACCUMULATOR:
        case TEAK_OP_ALU_DATA_IMM8_ACCUMULATOR:
        case TEAK_OP_TEST_ACCUMULATOR_DATA_IMM8:
        case TEAK_OP_TSTB_IMM8:
        case TEAK_OP_TSTB_REGISTER:
        case TEAK_OP_TSTB_RN_STEP:
        case TEAK_OP_MODIFY_RN:
        case TEAK_OP_LOAD_MODI:
        case TEAK_OP_LOAD_MODJ:
        case TEAK_OP_LOAD_STEPI:
        case TEAK_OP_LOAD_STEPJ:
        case TEAK_OP_BREAK:
            return 1;

        case TEAK_OP_NORMALIZE:
            return 2;

        case TEAK_OP_ALU_IMMEDIATE_ACCUMULATOR:
            return instruction->words;

        case TEAK_OP_ALU_DATA_IMM16_ACCUMULATOR:
        case TEAK_OP_ALU_R7_OFFSET16_ACCUMULATOR:
        case TEAK_OP_MOV_DATA_IMM16_ACCUMULATOR:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_IMM16:
        case TEAK_OP_MOV_DATA_R7_OFFSET16_ACCUMULATOR:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET16:
        case TEAK_OP_ALB_DATA_IMM8:
        case TEAK_OP_ALB_RN_STEP:
        case TEAK_OP_ALB_REGISTER:
        case TEAK_OP_MULTIPLY_RN_IMMEDIATE:
        case TEAK_OP_MOV_IMM_REGISTER:
        case TEAK_OP_MOV_IMM_B_ACCUMULATOR:
        case TEAK_OP_PUSH_IMMEDIATE:
            return 2;

        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
        case TEAK_OP_MOVP_RN_RN:
            return 3;

        case TEAK_OP_MOVD_RN_RN:
            return 4;

        default:
            return 0;
    }
}

static TCGLabel *teak_emit_condition_skip(TeakCondition condition) {
    TCGv_i32 predicate = tcg_temp_new_i32();
    TCGv_i32 temporary = tcg_temp_new_i32();
    TCGLabel *skip = gen_new_label();

    switch (condition) {
        case TEAK_COND_EQ:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fz));
            break;
        case TEAK_COND_NEQ:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fz));
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_GT:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fz));
            tcg_gen_ld8u_i32(temporary, tcg_env, offsetof(TeakState, fm));
            tcg_gen_or_i32(predicate, predicate, temporary);
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_GE:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fm));
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_LT:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fm));
            break;
        case TEAK_COND_LE:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fm));
            tcg_gen_ld8u_i32(temporary, tcg_env, offsetof(TeakState, fz));
            tcg_gen_or_i32(predicate, predicate, temporary);
            break;
        case TEAK_COND_NN:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fn));
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_C:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fc0));
            break;
        case TEAK_COND_V:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fv));
            break;
        case TEAK_COND_E:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fe));
            break;
        case TEAK_COND_L:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, flm));
            tcg_gen_ld8u_i32(temporary, tcg_env, offsetof(TeakState, fvl));
            tcg_gen_or_i32(predicate, predicate, temporary);
            break;
        case TEAK_COND_NR:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, fr));
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_NIU0:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, iu[0]));
            tcg_gen_xori_i32(predicate, predicate, 1);
            break;
        case TEAK_COND_IU0:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, iu[0]));
            break;
        case TEAK_COND_IU1:
            tcg_gen_ld8u_i32(predicate, tcg_env, offsetof(TeakState, iu[1]));
            break;
        default:
            g_assert_not_reached();
    }
    tcg_gen_brcondi_i32(TCG_COND_EQ, predicate, 0, skip);
    return skip;
}

static size_t teak_rn_old_offset(uint8_t register_code) {
    g_assert(register_code < 8);

    if (register_code < 6)
        return offsetof(TeakState, r) + register_code * sizeof(uint16_t);
    if (register_code == 6)
        return offsetof(TeakState, r) + 7 * sizeof(uint16_t);
    return offsetof(TeakState, y);
}

static void teak_emit_push_pc(uint32_t return_address) {
    TCGv_i32 sp = tcg_temp_new_i32();
    TCGv_i32 cpc = tcg_temp_new_i32();
    TCGv_i32 low = tcg_constant_i32(return_address & 0xFFFFU);
    TCGv_i32 high = tcg_constant_i32(return_address >> 16);
    TCGLabel *done = gen_new_label();

    tcg_gen_ld16u_i32(sp, tcg_env, offsetof(TeakState, sp));
    tcg_gen_ld8u_i32(cpc, tcg_env, offsetof(TeakState, cpc));
    tcg_gen_subi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    teak_emit_data_write(sp, low);
    tcg_gen_brcondi_i32(TCG_COND_NE, cpc, 0, done);
    tcg_gen_subi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    teak_emit_data_write(sp, high);
    gen_set_label(done);
    tcg_gen_st16_i32(sp, tcg_env, offsetof(TeakState, sp));
}

static TCGv_i32 teak_emit_pop_pc(uint16_t stack_adjust, bool update_stack) {
    TCGv_i32 sp = tcg_temp_new_i32();
    TCGv_i32 cpc = tcg_temp_new_i32();
    TCGv_i32 first = tcg_temp_new_i32();
    TCGv_i32 second = tcg_temp_new_i32();
    TCGv_i32 target = tcg_temp_new_i32();
    TCGLabel *two_words = gen_new_label();
    TCGLabel *done = gen_new_label();

    tcg_gen_ld16u_i32(sp, tcg_env, offsetof(TeakState, sp));
    tcg_gen_ld8u_i32(cpc, tcg_env, offsetof(TeakState, cpc));
    teak_emit_data_read(first, sp, TEAK_DATA_SPACE_ALL);
    tcg_gen_addi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    tcg_gen_brcondi_i32(TCG_COND_EQ, cpc, 0, two_words);
    tcg_gen_mov_i32(target, first);
    tcg_gen_br(done);
    gen_set_label(two_words);
    teak_emit_data_read(second, sp, TEAK_DATA_SPACE_ALL);
    tcg_gen_addi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    tcg_gen_mov_i32(target, second);
    gen_set_label(done);
    if (stack_adjust != 0) {
        tcg_gen_addi_i32(sp, sp, stack_adjust);
        tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    }
    if (update_stack)
        tcg_gen_st16_i32(sp, tcg_env, offsetof(TeakState, sp));
    return target;
}

static void teak_emit_push_value(TCGv_i32 value) {
    TCGv_i32 sp = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(sp, tcg_env, offsetof(TeakState, sp));
    tcg_gen_subi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    teak_emit_data_write(sp, value);
    tcg_gen_st16_i32(sp, tcg_env, offsetof(TeakState, sp));
}

static uint16_t teak_instruction_end(const TeakInsn *instruction) {
    return (uint16_t) (instruction->address + instruction->words);
}

static int teak_plain_register_offset(uint8_t register_code) {
    if (register_code < 8)
        return teak_rn_old_offset(register_code);
    if (register_code == 13)
        return offsetof(TeakState, sp);
    if (register_code == 31)
        return offsetof(TeakState, shift_value);
    return -1;
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): inline Teak bus register transfers. */
static bool teak_is_accumulator_register(uint8_t register_code);
static void w64_teak_read_accumulator(TCGv_i32 value, uint8_t code, bool mov);
static void w64_teak_mov_write(TCGv_i32 value, uint8_t code);
#endif

static TCGv_i32 teak_emit_register_read(const TeakInsn *instruction, uint8_t register_code) {
    TCGv_i32 value = tcg_temp_new_i32();
    int offset = teak_plain_register_offset(register_code);

    if (register_code == 12) {
        tcg_gen_movi_i32(value, teak_instruction_end(instruction));
    } else if (offset >= 0) {
        tcg_gen_ld16u_i32(value, tcg_env, offset);
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): REG reads never saturate. */
    } else if (teak_is_accumulator_register(register_code) || register_code == 11) {
        w64_teak_read_accumulator(value, register_code, false);
#endif
    } else {
        gen_helper_teak_tcg_register_read(value, tcg_env, tcg_constant_i32(register_code));
        teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    }
    return value;
}

static TCGv_i32 teak_emit_mov_register_read(const TeakInsn *instruction, uint8_t register_code) {
    TCGv_i32 value = tcg_temp_new_i32();
    int offset = teak_plain_register_offset(register_code);

    if (register_code == 12) {
        tcg_gen_movi_i32(value, teak_instruction_end(instruction));
    } else if (offset >= 0) {
        tcg_gen_ld16u_i32(value, tcg_env, offset);
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): MOV from an accumulator. */
    } else if (teak_is_accumulator_register(register_code)) {
        w64_teak_read_accumulator(value, register_code, true);
#endif
    } else {
        gen_helper_teak_tcg_mov_register_read(value, tcg_env, tcg_constant_i32(register_code));
        teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    }
    return value;
}

static void teak_emit_register_write(uint8_t register_code, TCGv_i32 value, bool is_mov) {
    int offset = teak_plain_register_offset(register_code);

    if (offset >= 0) {
        tcg_gen_st16_i32(value, tcg_env, offset);
        return;
    }
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): MOV writes replace the accumulator. */
    if (is_mov && teak_is_accumulator_register(register_code)) {
        w64_teak_mov_write(value, register_code);
        return;
    }
#endif
    if (is_mov) {
        gen_helper_teak_tcg_mov_register_write(tcg_env, tcg_constant_i32(register_code), value);
    } else {
        gen_helper_teak_tcg_register_write(tcg_env, tcg_constant_i32(register_code), value);
    }
    teak_mark_call(teak_register_write_effects(register_code));
}

static void teak_emit_trap(const TeakInsn *instruction) {
    uint16_t return_address = teak_instruction_end(instruction);
    teak_emit_push_value(tcg_constant_i32(return_address));
    tcg_gen_st16_i32(tcg_constant_i32(return_address), tcg_env, offsetof(TeakState, dvm));
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, trap_active));
    tcg_gen_st_i32(tcg_constant_i32(2), tcg_env, offsetof(TeakState, pc));
}

static void teak_emit_push_register(const TeakInsn *instruction) {
    teak_emit_push_value(teak_emit_mov_register_read(instruction, instruction->register_code));
}

static TCGv_i32 teak_emit_pop_value(void) {
    TCGv_i32 sp = tcg_temp_new_i32();
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(sp, tcg_env, offsetof(TeakState, sp));
    teak_emit_data_read(value, sp, TEAK_DATA_SPACE_ALL);
    tcg_gen_addi_i32(sp, sp, 1);
    tcg_gen_andi_i32(sp, sp, 0xFFFFU);
    tcg_gen_st16_i32(sp, tcg_env, offsetof(TeakState, sp));
    return value;
}

static void teak_emit_pop_register(uint8_t register_code) {
    TCGv_i32 value = teak_emit_pop_value();

    /* pop sp is not allowed (TeakLite 4.41, pop <2>); hardware only post-increments sp. */
    if (register_code == 13)
        return;
    bool accumulator = (register_code >= 16 && register_code <= 19) || (register_code >= 24 && register_code <= 29);
    teak_emit_register_write(register_code, value, accumulator);
}

static TCGv_i32 teak_emit_stack_top_read(void) {
    TCGv_i32 sp = tcg_temp_new_i32();
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(sp, tcg_env, offsetof(TeakState, sp));
    teak_emit_data_read(value, sp, TEAK_DATA_SPACE_ALL);
    return value;
}

static void teak_emit_mov_stack_register(uint8_t register_code) {
    teak_emit_register_write(register_code, teak_emit_stack_top_read(), true);
}

static void teak_emit_accumulator_value_flags(TCGv_i64 value);
static size_t teak_accumulator_register_offset(uint8_t register_code);
static TCGv_i64 teak_emit_shifted_product(void);
static void teak_emit_accumulator_test(uint8_t accumulator_index, bool ones, TCGv_i32 operand);
static size_t teak_ab_offset(uint8_t accumulator);

static void teak_emit_mov_register_register(const TeakInsn *instruction) {
    uint8_t source = instruction->register_code;
    uint8_t destination = instruction->destination_register_code;
    bool a_destination = destination >= 24 && destination <= 29;
    bool b_destination = destination >= 16 && destination <= 19;

    if (destination == 12)
        return;
    if ((source == 24 || source == 25) && (a_destination || b_destination)) {
        TCGv_i64 accumulator = tcg_temp_new_i64();

        tcg_gen_ld_i64(accumulator, tcg_env, teak_accumulator_register_offset(source));
        teak_emit_accumulator_value_flags(accumulator);
        tcg_gen_st_i64(accumulator, tcg_env, teak_accumulator_register_offset(destination));
        return;
    }
    if (source == 11 && a_destination) {
        TCGv_i64 product = teak_emit_shifted_product();

        teak_emit_accumulator_value_flags(product);
        tcg_gen_st_i64(product, tcg_env, teak_accumulator_register_offset(destination));
        return;
    }
    teak_emit_register_write(destination, teak_emit_mov_register_read(instruction, source), true);
    /* mov p,bX: REG p reads a1[15:0] (see teak_read_register); hardware sets the flags from the shifted p. */
    if (source == 11 && b_destination)
        teak_emit_accumulator_value_flags(teak_emit_shifted_product());
}

static void teak_emit_mov_b_accumulator(uint8_t accumulator_index, TCGv_i32 value) {
    TCGv_i64 accumulator = tcg_temp_new_i64();

    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env,
        offsetof(TeakState, b) + accumulator_index * sizeof(uint64_t));
}

static void teak_emit_mov_imm_b_accumulator(const TeakInsn *instruction) {
    teak_emit_mov_b_accumulator(instruction->accumulator_index, tcg_constant_i32(instruction->expansion));
}

static void teak_emit_mov_register_b_accumulator(const TeakInsn *instruction) {
    if (instruction->register_code == 24 || instruction->register_code == 25) {
        TCGv_i64 accumulator = tcg_temp_new_i64();
        size_t source_offset = offsetof(TeakState, a) + (instruction->register_code - 24) * sizeof(uint64_t);
        size_t destination_offset = offsetof(TeakState, b) + instruction->accumulator_index * sizeof(uint64_t);

        tcg_gen_ld_i64(accumulator, tcg_env, source_offset);
        teak_emit_accumulator_value_flags(accumulator);
        tcg_gen_st_i64(accumulator, tcg_env, destination_offset);
        return;
    }
    teak_emit_mov_b_accumulator(instruction->accumulator_index,
        teak_emit_mov_register_read(instruction, instruction->register_code));
}

static void teak_emit_multiply(TCGv_i32 x, bool unsigned_x, bool unsigned_y) {
    TCGv_i32 x_factor = tcg_temp_new_i32();
    TCGv_i32 y_factor = tcg_temp_new_i32();
    TCGv_i32 y = tcg_temp_new_i32();
    TCGv_i32 product = tcg_temp_new_i32();
    TCGv_i32 extension = tcg_temp_new_i32();

    if (unsigned_x) {
        tcg_gen_ext16u_i32(x_factor, x);
    } else {
        tcg_gen_ext16s_i32(x_factor, x);
    }
    tcg_gen_ld16u_i32(y, tcg_env, offsetof(TeakState, y[0]));
    if (unsigned_y) {
        tcg_gen_ext16u_i32(y_factor, y);
    } else {
        tcg_gen_ext16s_i32(y_factor, y);
    }
    tcg_gen_mul_i32(product, x_factor, y_factor);
    if (unsigned_x && unsigned_y) {
        tcg_gen_movi_i32(extension, 0);
    } else {
        tcg_gen_shri_i32(extension, product, 31);
    }
    tcg_gen_st16_i32(x, tcg_env, offsetof(TeakState, x[0]));
    tcg_gen_st_i32(product, tcg_env, offsetof(TeakState, p[0]));
    tcg_gen_st8_i32(extension, tcg_env, offsetof(TeakState, product_extension[0]));
}

static void teak_emit_multiply_operation(const TeakInsn *instruction, TCGv_i32 x);

static void teak_emit_multiply_immediate(const TeakInsn *instruction) {
    int16_t immediate = (int8_t) instruction->immediate;
    teak_emit_multiply_operation(instruction, tcg_constant_i32(immediate));
}

static void teak_emit_multiply_register(const TeakInsn *instruction) {
    teak_emit_multiply_operation(instruction, teak_emit_mov_register_read(instruction, instruction->register_code));
}

static void teak_emit_repeat(TCGv_i32 count) {
    tcg_gen_st16_i32(count, tcg_env, offsetof(TeakState, repc));
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, repeat_active));
}

static void teak_emit_repeat_register(const TeakInsn *instruction) {
    teak_emit_repeat(teak_emit_register_read(instruction, instruction->register_code));
}

static void teak_emit_block_repeat(const TeakInsn *instruction, TCGv_i32 count, uint8_t level) {
    uint8_t bcn = (level + 1) & TEAK_BLOCK_REPEAT_COUNTER_MASK;
    uint8_t slot = teak_block_repeat_slot(bcn);

    bool stores_addresses = bcn != 0 && bcn <= TEAK_BLOCK_REPEAT_LEVELS;
    if (stores_addresses) {
        tcg_gen_st_i32(tcg_constant_i32(teak_instruction_end(instruction)), tcg_env,
            offsetof(TeakState, block_repeat_start) + slot * sizeof(uint32_t));
        tcg_gen_st_i32(tcg_constant_i32(instruction->branch_target), tcg_env,
            offsetof(TeakState, block_repeat_end) + slot * sizeof(uint32_t));
    }
    tcg_gen_st16_i32(count, tcg_env,
        offsetof(TeakState, block_repeat_lc) + slot * sizeof(uint16_t));
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, lp));
    tcg_gen_st8_i32(tcg_constant_i32(bcn), tcg_env, offsetof(TeakState, bcn));
}

static void teak_emit_block_repeat_register(const TeakInsn *instruction, uint8_t level) {
    teak_emit_block_repeat(instruction, teak_emit_register_read(instruction, instruction->register_code), level);
}

static void teak_emit_break(void) {
    TCGv_i32 bcn = tcg_temp_new_i32();
    TCGv_i32 lp = tcg_temp_new_i32();
    TCGLabel *inactive = gen_new_label();

    tcg_gen_ld8u_i32(lp, tcg_env, offsetof(TeakState, lp));
    tcg_gen_brcondi_i32(TCG_COND_EQ, lp, 0, inactive);
    tcg_gen_ld8u_i32(bcn, tcg_env, offsetof(TeakState, bcn));
    tcg_gen_subi_i32(bcn, bcn, 1);
    tcg_gen_andi_i32(bcn, bcn, TEAK_BLOCK_REPEAT_COUNTER_MASK);
    tcg_gen_st8_i32(bcn, tcg_env, offsetof(TeakState, bcn));
    tcg_gen_setcondi_i32(TCG_COND_NE, lp, bcn, 0);
    tcg_gen_st8_i32(lp, tcg_env, offsetof(TeakState, lp));
    gen_set_label(inactive);
}

static void teak_emit_repeat_resume(TCGv_i32 return_pc) {
    TCGv_i32 repeat_suspended = tcg_temp_new_i32();
    TCGv_i32 suspended_repeat_pc = tcg_temp_new_i32();
    TCGv_i32 repc = tcg_temp_new_i32();
    TCGLabel *done = gen_new_label();

    tcg_gen_ld8u_i32(repeat_suspended, tcg_env, offsetof(TeakState, repeat_suspended));
    tcg_gen_brcondi_i32(TCG_COND_EQ, repeat_suspended, 0, done);
    tcg_gen_ld_i32(suspended_repeat_pc, tcg_env, offsetof(TeakState, suspended_repeat_pc));
    tcg_gen_brcond_i32(TCG_COND_NE, return_pc, suspended_repeat_pc, done);

    tcg_gen_ld16u_i32(repc, tcg_env, offsetof(TeakState, suspended_repc));
    tcg_gen_st16_i32(repc, tcg_env, offsetof(TeakState, repc));
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, repeat_active));
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, repeat_suspended));
    gen_set_label(done);
}

static void teak_emit_interrupt_return_state(TCGv_i32 return_pc) {
    TCGv_i32 trap_active = tcg_temp_new_i32();
    TCGv_i32 nmi_active = tcg_temp_new_i32();
    TCGLabel *done = gen_new_label();

    teak_emit_repeat_resume(return_pc);

    tcg_gen_ld8u_i32(trap_active, tcg_env, offsetof(TeakState, trap_active));
    tcg_gen_ld8u_i32(nmi_active, tcg_env, offsetof(TeakState, nmi_active));
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, trap_active));
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, nmi_active));
    tcg_gen_brcondi_i32(TCG_COND_NE, trap_active, 0, done);
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, ie));
    tcg_gen_brcondi_i32(TCG_COND_NE, nmi_active, 0, done);
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, maskable_interrupt_active));
    gen_set_label(done);
}

static void teak_emit_arithmetic_flags(
    TCGv_i64 value,
    TCGCond carry_condition,
    uint64_t carry_value,
    uint64_t overflow_value
) {
    TCGv_i64 flag64 = tcg_temp_new_i64();
    TCGv_i32 flag = tcg_temp_new_i32();
    TCGv_i32 temporary = tcg_temp_new_i32();

    tcg_gen_setcondi_i64(carry_condition, flag64, value, carry_value);
    tcg_gen_extrl_i64_i32(flag, flag64);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fc0));

    tcg_gen_setcondi_i64(TCG_COND_EQ, flag64, value, overflow_value);
    tcg_gen_extrl_i64_i32(flag, flag64);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fv));
    tcg_gen_ld8u_i32(temporary, tcg_env, offsetof(TeakState, fvl));
    tcg_gen_or_i32(temporary, temporary, flag);
    tcg_gen_st8_i32(temporary, tcg_env, offsetof(TeakState, fvl));
}

static void teak_emit_rotate(TeakModaOperation operation, TCGv_i64 value, TCGv_i64 result) {
    TCGv_i64 old_carry64 = tcg_temp_new_i64();
    TCGv_i64 new_carry64 = tcg_temp_new_i64();
    TCGv_i32 old_carry = tcg_temp_new_i32();
    TCGv_i32 new_carry = tcg_temp_new_i32();

    tcg_gen_ld8u_i32(old_carry, tcg_env, offsetof(TeakState, fc0));
    tcg_gen_extu_i32_i64(old_carry64, old_carry);
    if (operation == TEAK_MODA_ROR) {
        tcg_gen_andi_i64(new_carry64, value, 1);
        tcg_gen_shri_i64(result, value, 1);
        tcg_gen_shli_i64(old_carry64, old_carry64, TEAK_ACCUMULATOR_SIGN_BIT);
    } else {
        g_assert(operation == TEAK_MODA_ROL);
        tcg_gen_shri_i64(new_carry64, value, TEAK_ACCUMULATOR_SIGN_BIT);
        tcg_gen_shli_i64(result, value, 1);
    }
    tcg_gen_or_i64(result, result, old_carry64);
    tcg_gen_extrl_i64_i32(new_carry, new_carry64);
    tcg_gen_andi_i32(new_carry, new_carry, 1);
    tcg_gen_st8_i32(new_carry, tcg_env, offsetof(TeakState, fc0));
}

static void teak_emit_shift_left(TCGv_i64 value, TCGv_i64 result, uint32_t amount) {
    TCGv_i64 canonical = tcg_temp_new_i64();
    TCGv_i64 temporary64 = tcg_temp_new_i64();
    TCGv_i64 carry64 = tcg_temp_new_i64();
    TCGv_i64 overflow64 = tcg_temp_new_i64();
    TCGv_i32 shift_mode = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();
    TCGv_i32 actual_overflow = tcg_temp_new_i32();
    TCGv_i32 arithmetic = tcg_temp_new_i32();
    TCGv_i32 latched_overflow = tcg_temp_new_i32();
    TCGv_i32 zero = tcg_constant_i32(0);

    tcg_gen_ld8u_i32(shift_mode, tcg_env, offsetof(TeakState, s));
    tcg_gen_shli_i64(canonical, value, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(canonical, canonical, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_shli_i64(result, value, amount);
    tcg_gen_shri_i64(carry64, result, TEAK_ACCUMULATOR_BITS);
    tcg_gen_shli_i64(temporary64, value, TEAK_ACCUMULATOR_HOST_SHIFT + amount);
    tcg_gen_sari_i64(temporary64, temporary64, TEAK_ACCUMULATOR_HOST_SHIFT + amount);
    tcg_gen_setcond_i64(TCG_COND_NE, overflow64, canonical, temporary64);
    tcg_gen_extrl_i64_i32(overflow, overflow64);

    tcg_gen_ld8u_i32(actual_overflow, tcg_env, offsetof(TeakState, fv));
    tcg_gen_movcond_i32(TCG_COND_EQ, actual_overflow, shift_mode, zero, overflow, actual_overflow);
    tcg_gen_st8_i32(actual_overflow, tcg_env, offsetof(TeakState, fv));

    tcg_gen_setcondi_i32(TCG_COND_EQ, arithmetic, shift_mode, 0);
    tcg_gen_and_i32(overflow, overflow, arithmetic);
    tcg_gen_ld8u_i32(latched_overflow, tcg_env, offsetof(TeakState, fvl));
    tcg_gen_or_i32(latched_overflow, latched_overflow, overflow);
    tcg_gen_st8_i32(latched_overflow, tcg_env, offsetof(TeakState, fvl));

    tcg_gen_extrl_i64_i32(carry, carry64);
    tcg_gen_andi_i32(carry, carry, 1);
    tcg_gen_st8_i32(carry, tcg_env, offsetof(TeakState, fc0));
}

static void teak_emit_shift_right(TCGv_i64 value, TCGv_i64 result, uint32_t amount) {
    TCGv_i64 canonical = tcg_temp_new_i64();
    TCGv_i64 arithmetic_result = tcg_temp_new_i64();
    TCGv_i64 logical_result = tcg_temp_new_i64();
    TCGv_i64 carry64 = tcg_temp_new_i64();
    TCGv_i64 shift_mode64 = tcg_temp_new_i64();
    TCGv_i64 zero64 = tcg_constant_i64(0);
    TCGv_i32 shift_mode = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();
    TCGv_i32 actual_overflow = tcg_temp_new_i32();
    TCGv_i32 zero = tcg_constant_i32(0);

    tcg_gen_ld8u_i32(shift_mode, tcg_env, offsetof(TeakState, s));
    tcg_gen_extu_i32_i64(shift_mode64, shift_mode);
    tcg_gen_shli_i64(canonical, value, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(canonical, canonical, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_shri_i64(carry64, value, amount - 1);
    tcg_gen_sari_i64(arithmetic_result, canonical, amount);
    tcg_gen_shri_i64(logical_result, value, amount);
    tcg_gen_movcond_i64(TCG_COND_EQ, result, shift_mode64, zero64, arithmetic_result, logical_result);

    tcg_gen_ld8u_i32(overflow, tcg_env, offsetof(TeakState, fv));
    tcg_gen_movcond_i32(TCG_COND_EQ, actual_overflow, shift_mode, zero, zero, overflow);
    tcg_gen_st8_i32(actual_overflow, tcg_env, offsetof(TeakState, fv));

    tcg_gen_extrl_i64_i32(carry, carry64);
    tcg_gen_andi_i32(carry, carry, 1);
    tcg_gen_st8_i32(carry, tcg_env, offsetof(TeakState, fc0));
}

static void teak_emit_shift(TeakModaOperation operation, TCGv_i64 value, TCGv_i64 result) {
    bool left = operation == TEAK_MODA_SHL || operation == TEAK_MODA_SHL4;
    bool four_bits = operation == TEAK_MODA_SHR4 || operation == TEAK_MODA_SHL4;
    uint32_t amount = four_bits ? 4 : 1;

    if (left) {
        teak_emit_shift_left(value, result, amount);
    } else {
        teak_emit_shift_right(value, result, amount);
    }
}

static size_t teak_ab_offset(uint8_t accumulator) {
    size_t bank_offset = accumulator < 2 ? offsetof(TeakState, b) : offsetof(TeakState, a);
    return bank_offset + (accumulator & 1U) * sizeof(uint64_t);
}

static TCGv_i32 teak_emit_imm8_data_address(uint8_t memory_address);
static TCGv_i32 teak_emit_rn_address(uint8_t address_register, TeakStep step_mode, bool disable_modulo);
static void teak_emit_modify_rn(const TeakInsn *instruction);

static void teak_emit_shift_zero(TCGv_i64 value, TCGv_i64 result) {
    TCGv_i32 shift_mode = tcg_temp_new_i32();
    TCGv_i32 overflow = tcg_temp_new_i32();
    TCGv_i32 zero = tcg_constant_i32(0);

    tcg_gen_mov_i64(result, value);
    tcg_gen_st8_i32(zero, tcg_env, offsetof(TeakState, fc0));
    tcg_gen_ld8u_i32(shift_mode, tcg_env, offsetof(TeakState, s));
    tcg_gen_ld8u_i32(overflow, tcg_env, offsetof(TeakState, fv));
    tcg_gen_movcond_i32(TCG_COND_EQ, overflow, shift_mode, zero, zero, overflow);
    tcg_gen_st8_i32(overflow, tcg_env, offsetof(TeakState, fv));
}

static void teak_emit_shift_immediate(const TeakInsn *instruction) {
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    size_t source_offset = teak_ab_offset(instruction->source_accumulator);
    size_t destination_offset = teak_ab_offset(instruction->destination_accumulator);

    tcg_gen_ld_i64(value, tcg_env, source_offset);
    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    if (instruction->shift > 0) {
        teak_emit_shift_left(value, result, instruction->shift);
    } else if (instruction->shift < 0) {
        teak_emit_shift_right(value, result, -instruction->shift);
    } else {
        teak_emit_shift_zero(value, result);
    }
    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    tcg_gen_st_i64(result, tcg_env, destination_offset);
}

static void teak_emit_shift_conditional(const TeakInsn *instruction) {
    TCGv_i32 source = tcg_constant_i32(instruction->source_accumulator);
    TCGv_i32 destination = tcg_constant_i32(instruction->destination_accumulator);
    TCGLabel *skip = NULL;

    if (instruction->condition != TEAK_COND_TRUE)
        skip = teak_emit_condition_skip(instruction->condition);
    gen_helper_teak_tcg_shift_accumulator(tcg_env, source, destination);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    if (skip != NULL)
        gen_set_label(skip);
}

static void teak_emit_accumulator_value_flags(TCGv_i64 value) {
    TCGv_i64 flag64 = tcg_temp_new_i64();
    TCGv_i64 signed32 = tcg_temp_new_i64();
    TCGv_i32 zero = tcg_temp_new_i32();
    TCGv_i32 extension = tcg_temp_new_i32();
    TCGv_i32 bits = tcg_temp_new_i32();
    TCGv_i32 normalized = tcg_temp_new_i32();

    tcg_gen_setcondi_i64(TCG_COND_EQ, flag64, value, 0);
    tcg_gen_extrl_i64_i32(zero, flag64);
    tcg_gen_st8_i32(zero, tcg_env, offsetof(TeakState, fz));

    tcg_gen_shri_i64(flag64, value, TEAK_ACCUMULATOR_SIGN_BIT);
    tcg_gen_extrl_i64_i32(bits, flag64);
    tcg_gen_andi_i32(bits, bits, 1);
    tcg_gen_st8_i32(bits, tcg_env, offsetof(TeakState, fm));

    tcg_gen_ext32s_i64(signed32, value);
    tcg_gen_setcond_i64(TCG_COND_NE, flag64, value, signed32);
    tcg_gen_extrl_i64_i32(extension, flag64);
    tcg_gen_st8_i32(extension, tcg_env, offsetof(TeakState, fe));

    tcg_gen_shri_i64(flag64, value, 30);
    tcg_gen_extrl_i64_i32(bits, flag64);
    tcg_gen_andi_i32(bits, bits, 3);
    tcg_gen_shri_i32(normalized, bits, 1);
    tcg_gen_xor_i32(normalized, normalized, bits);
    tcg_gen_andi_i32(normalized, normalized, 1);
    tcg_gen_andc_i32(normalized, normalized, extension);
    tcg_gen_or_i32(normalized, normalized, zero);
    tcg_gen_st8_i32(normalized, tcg_env, offsetof(TeakState, fn));
}

static void teak_emit_saturation(TCGv_i64 value, size_t disable_offset, bool block_disable) {
    if (teak_block_mode.specialized && block_disable)
        return;

    TCGv_i64 signed32 = tcg_temp_new_i64();
    TCGv_i64 saturated = tcg_temp_new_i64();
    TCGv_i64 condition64 = tcg_temp_new_i64();
    TCGv_i64 zero = tcg_constant_i64(0);
    TCGv_i64 minimum = tcg_constant_i64(INT32_MIN);
    TCGv_i64 maximum = tcg_constant_i64(INT32_MAX);
    TCGv_i32 condition = tcg_temp_new_i32();
    TCGv_i32 flm = tcg_temp_new_i32();

    tcg_gen_ext32s_i64(signed32, value);
    tcg_gen_setcond_i64(TCG_COND_NE, condition64, value, signed32);
    tcg_gen_extrl_i64_i32(condition, condition64);
    if (!teak_block_mode.specialized) {
        TCGv_i32 enabled = tcg_temp_new_i32();

        tcg_gen_ld8u_i32(enabled, tcg_env, disable_offset);
        tcg_gen_xori_i32(enabled, enabled, 1);
        tcg_gen_and_i32(condition, condition, enabled);
    }

    tcg_gen_movcond_i64(TCG_COND_LT, saturated, value, zero, minimum, maximum);
    tcg_gen_extu_i32_i64(condition64, condition);
    tcg_gen_movcond_i64(TCG_COND_NE, value, condition64, zero, saturated, value);

    tcg_gen_ld8u_i32(flm, tcg_env, offsetof(TeakState, flm));
    tcg_gen_or_i32(flm, flm, condition);
    tcg_gen_st8_i32(flm, tcg_env, offsetof(TeakState, flm));
}

static void teak_emit_data_bus_saturation(TCGv_i64 value) {
    teak_emit_saturation(value, offsetof(TeakState, sat), teak_block_mode.sat);
}

static void teak_emit_add_sub_flags(TCGv_i64 left, TCGv_i64 right, TCGv_i64 result, bool subtract) {
    TCGv_i64 adjusted_right = tcg_temp_new_i64();
    TCGv_i64 temporary = tcg_temp_new_i64();
    TCGv_i64 flag64 = tcg_temp_new_i64();
    TCGv_i32 flag = tcg_temp_new_i32();
    TCGv_i32 latched = tcg_temp_new_i32();

    tcg_gen_shri_i64(flag64, result, TEAK_ACCUMULATOR_BITS);
    tcg_gen_extrl_i64_i32(flag, flag64);
    tcg_gen_andi_i32(flag, flag, 1);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fc0));

    if (subtract) {
        tcg_gen_not_i64(adjusted_right, right);
    } else {
        tcg_gen_mov_i64(adjusted_right, right);
    }
    tcg_gen_xor_i64(temporary, left, adjusted_right);
    tcg_gen_not_i64(temporary, temporary);
    tcg_gen_xor_i64(flag64, left, result);
    tcg_gen_and_i64(flag64, flag64, temporary);
    tcg_gen_shri_i64(flag64, flag64, TEAK_ACCUMULATOR_SIGN_BIT);
    tcg_gen_extrl_i64_i32(flag, flag64);
    tcg_gen_andi_i32(flag, flag, 1);
    tcg_gen_st8_i32(flag, tcg_env, offsetof(TeakState, fv));
    tcg_gen_ld8u_i32(latched, tcg_env, offsetof(TeakState, fvl));
    tcg_gen_or_i32(latched, latched, flag);
    tcg_gen_st8_i32(latched, tcg_env, offsetof(TeakState, fvl));
}

static void teak_emit_accumulator_saturation(TCGv_i64 value) {
    teak_emit_saturation(value, offsetof(TeakState, sata), teak_block_mode.sata);
}

static void teak_emit_alu_accumulator(const TeakInsn *instruction, TCGv_i64 operand) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 normalized_operand = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    bool addition = instruction->alu_operation == TEAK_ALU_ADD ||
        instruction->alu_operation == TEAK_ALU_ADDH || instruction->alu_operation == TEAK_ALU_ADDL;
    bool comparison = instruction->alu_operation == TEAK_ALU_CMP ||
        instruction->alu_operation == TEAK_ALU_CMPU;
    bool subtraction = instruction->alu_operation == TEAK_ALU_SUB ||
        instruction->alu_operation == TEAK_ALU_SUBH || instruction->alu_operation == TEAK_ALU_SUBL;
    bool saturating = addition || subtraction;

    tcg_gen_ld_i64(value, tcg_env, accumulator_offset);
    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    tcg_gen_andi_i64(normalized_operand, operand, TEAK_ACCUMULATOR_MASK);
    switch (instruction->alu_operation) {
        case TEAK_ALU_OR:
            tcg_gen_or_i64(result, value, normalized_operand);
            break;
        case TEAK_ALU_AND:
            tcg_gen_and_i64(result, value, normalized_operand);
            break;
        case TEAK_ALU_XOR:
            tcg_gen_xor_i64(result, value, normalized_operand);
            break;
        case TEAK_ALU_ADD:
        case TEAK_ALU_ADDH:
        case TEAK_ALU_ADDL:
            tcg_gen_add_i64(result, value, normalized_operand);
            teak_emit_add_sub_flags(value, normalized_operand, result, false);
            break;
        case TEAK_ALU_CMP:
        case TEAK_ALU_CMPU:
        case TEAK_ALU_SUB:
        case TEAK_ALU_SUBH:
        case TEAK_ALU_SUBL:
            tcg_gen_sub_i64(result, value, normalized_operand);
            teak_emit_add_sub_flags(value, normalized_operand, result, true);
            break;
        case TEAK_ALU_MSU:
        case TEAK_ALU_SQR:
        case TEAK_ALU_SQRA:
        case TEAK_ALU_TST0:
        case TEAK_ALU_TST1:
            g_assert_not_reached();
    }
    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    if (comparison)
        return;
    if (saturating)
        teak_emit_accumulator_saturation(result);
    tcg_gen_st_i64(result, tcg_env, accumulator_offset);
}

static void teak_emit_alu_immediate_accumulator(const TeakInsn *instruction) {
    bool test_zero = instruction->alu_operation == TEAK_ALU_TST0;
    bool test_one = instruction->alu_operation == TEAK_ALU_TST1;
    if (test_zero || test_one) {
        teak_emit_accumulator_test(instruction->accumulator_index, test_one, tcg_constant_i32(instruction->immediate));
        return;
    }

    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    bool preserve_middle_byte = instruction->alu_operation == TEAK_ALU_AND && instruction->words == 1;
    if (!preserve_middle_byte) {
        teak_emit_alu_accumulator(instruction, tcg_constant_i64(instruction->alu_operand));
        return;
    }

    TCGv_i64 preserved = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    tcg_gen_ld_i64(preserved, tcg_env, accumulator_offset);
    tcg_gen_andi_i64(preserved, preserved, 0xFF00U);
    teak_emit_alu_accumulator(instruction, tcg_constant_i64(instruction->alu_operand));
    tcg_gen_ld_i64(result, tcg_env, accumulator_offset);
    tcg_gen_andi_i64(result, result, 0xFFFFFFFFFFFF00FFULL);
    tcg_gen_or_i64(result, result, preserved);
    tcg_gen_st_i64(result, tcg_env, accumulator_offset);
}

static void teak_emit_modify_accumulator(const TeakInsn *instruction) {
    /* moda 0111 and modb 111 are reserved (TeakLite 4.41, moda, modb); hardware writes an ALU latch left unmodeled. */
    if (instruction->moda_operation == TEAK_MODA_RESERVED)
        return;

    bool b_accumulator = instruction->opcode == TEAK_OP_MODB3_ACCUMULATOR;
    size_t accumulator_offset = b_accumulator ? offsetof(TeakState, b) :
        offsetof(TeakState, a);
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    accumulator_offset += instruction->accumulator_index * sizeof(uint64_t);

    tcg_gen_ld_i64(value, tcg_env, accumulator_offset);
    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    switch (instruction->moda_operation) {
        case TEAK_MODA_SHR:
        case TEAK_MODA_SHR4:
        case TEAK_MODA_SHL:
        case TEAK_MODA_SHL4:
            teak_emit_shift(instruction->moda_operation, value, result);
            break;
        case TEAK_MODA_ROR:
        case TEAK_MODA_ROL:
            teak_emit_rotate(instruction->moda_operation, value, result);
            break;
        case TEAK_MODA_CLR:
            tcg_gen_movi_i64(result, 0);
            break;
        case TEAK_MODA_NOT:
            tcg_gen_not_i64(result, value);
            break;
        case TEAK_MODA_NEG:
            tcg_gen_neg_i64(result, value);
            teak_emit_arithmetic_flags(value, TCG_COND_NE, 0, TEAK_ACCUMULATOR_SIGN);
            break;
        case TEAK_MODA_RND:
            tcg_gen_addi_i64(result, value, 0x8000);
            teak_emit_add_sub_flags(value, tcg_constant_i64(0x8000), result, false);
            break;
        case TEAK_MODA_PACR:
            value = teak_emit_shifted_product();
            tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
            tcg_gen_addi_i64(result, value, 0x8000);
            teak_emit_add_sub_flags(value, tcg_constant_i64(0x8000), result, false);
            break;
        case TEAK_MODA_CLRR:
            tcg_gen_movi_i64(result, 0x8000);
            break;
        case TEAK_MODA_INC:
            tcg_gen_addi_i64(result, value, 1);
            teak_emit_arithmetic_flags(value, TCG_COND_EQ, TEAK_ACCUMULATOR_MASK, TEAK_ACCUMULATOR_MAX);
            break;
        case TEAK_MODA_DEC:
            tcg_gen_subi_i64(result, value, 1);
            teak_emit_arithmetic_flags(value, TCG_COND_EQ, 0, TEAK_ACCUMULATOR_SIGN);
            break;
        case TEAK_MODA_COPY:
            tcg_gen_ld_i64(result, tcg_env,
                offsetof(TeakState, a) + (instruction->accumulator_index ^ 1U) * sizeof(uint64_t));
            break;
        default:
            g_assert_not_reached();
    }

    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    tcg_gen_st_i64(result, tcg_env, accumulator_offset);
}

static void teak_emit_limit_accumulator(const TeakInsn *instruction) {
    size_t source_offset = offsetof(TeakState, a) + instruction->source_accumulator * sizeof(uint64_t);
    size_t destination_offset = offsetof(TeakState, a) +
        instruction->destination_accumulator * sizeof(uint64_t);
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    TCGv_i64 limited64 = tcg_temp_new_i64();
    TCGv_i32 limited = tcg_temp_new_i32();
    TCGv_i32 flm = tcg_temp_new_i32();

    tcg_gen_ld_i64(value, tcg_env, source_offset);
    tcg_gen_mov_i64(result, value);
    tcg_gen_movcond_i64(TCG_COND_GT, result, value, tcg_constant_i64(INT32_MAX),
        tcg_constant_i64(INT32_MAX), result);
    tcg_gen_movcond_i64(TCG_COND_LT, result, value, tcg_constant_i64((int64_t) INT32_MIN),
        tcg_constant_i64((int64_t) INT32_MIN), result);
    tcg_gen_setcond_i64(TCG_COND_NE, limited64, result, value);
    tcg_gen_extrl_i64_i32(limited, limited64);
    tcg_gen_ld8u_i32(flm, tcg_env, offsetof(TeakState, flm));
    tcg_gen_or_i32(flm, flm, limited);
    tcg_gen_st8_i32(flm, tcg_env, offsetof(TeakState, flm));
    teak_emit_accumulator_value_flags(result);
    tcg_gen_st_i64(result, tcg_env, destination_offset);
}

static TCGv_i64 teak_emit_exponent_16(TCGv_i32 value) {
    TCGv_i64 result = tcg_temp_new_i64();

    tcg_gen_ext16s_i32(value, value);
    tcg_gen_extu_i32_i64(result, value);
    tcg_gen_shli_i64(result, result, 16);
    return result;
}

static TCGv_i64 teak_emit_exponent_source(const TeakInsn *instruction) {
    TCGv_i32 value16;
    TCGv_i64 value;

    switch (instruction->exponent_source) {
        case TEAK_EXPONENT_REGISTER:
            if (instruction->register_code == 24 || instruction->register_code == 25) {
                value = tcg_temp_new_i64();
                tcg_gen_ld_i64(value, tcg_env,
                    offsetof(TeakState, a) + (instruction->register_code & 1U) * sizeof(uint64_t));
                return value;
            }
            return teak_emit_exponent_16(teak_emit_register_read(instruction, instruction->register_code));

        case TEAK_EXPONENT_B_ACCUMULATOR:
            value = tcg_temp_new_i64();
            tcg_gen_ld_i64(value, tcg_env,
                offsetof(TeakState, b) + instruction->accumulator_index * sizeof(uint64_t));
            return value;

        case TEAK_EXPONENT_RN_STEP:
            value16 = tcg_temp_new_i32();
            teak_emit_data_read(value16,
                teak_emit_rn_address(instruction->address_register, instruction->step, false), TEAK_DATA_SPACE_ALL);
            return teak_emit_exponent_16(value16);
    }
    g_assert_not_reached();
}

static void teak_emit_exponent(const TeakInsn *instruction) {
    TCGv_i64 value = teak_emit_exponent_source(instruction);
    TCGv_i64 inverted = tcg_temp_new_i64();
    TCGv_i64 sign = tcg_temp_new_i64();
    TCGv_i64 normalized = tcg_temp_new_i64();
    TCGv_i64 exponent = tcg_temp_new_i64();

    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    tcg_gen_xori_i64(inverted, value, TEAK_ACCUMULATOR_MASK);
    tcg_gen_andi_i64(sign, value, TEAK_ACCUMULATOR_SIGN);
    tcg_gen_movcond_i64(TCG_COND_NE, normalized, sign, tcg_constant_i64(0), inverted, value);
    tcg_gen_clzi_i64(exponent, normalized, 64);
    tcg_gen_subi_i64(exponent, exponent, 33);
    tcg_gen_st16_i64(exponent, tcg_env, offsetof(TeakState, shift_value));
    if (instruction->write_accumulator)
        tcg_gen_st_i64(exponent, tcg_env,
            offsetof(TeakState, a) + instruction->destination_accumulator * sizeof(uint64_t));
}

static void teak_emit_division_step(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 divisor32 = tcg_temp_new_i32();
    TCGv_i64 divisor = tcg_temp_new_i64();
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 difference = tcg_temp_new_i64();
    TCGv_i64 negative_result = tcg_temp_new_i64();
    TCGv_i64 positive_result = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();

    teak_emit_data_read(divisor32, teak_emit_imm8_data_address(instruction->memory_address),
        TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(divisor, divisor32);
    tcg_gen_shli_i64(divisor, divisor, 15);
    tcg_gen_ld_i64(value, tcg_env, accumulator_offset);
    tcg_gen_sub_i64(difference, value, divisor);
    tcg_gen_shli_i64(negative_result, value, 1);
    tcg_gen_shli_i64(positive_result, difference, 1);
    tcg_gen_addi_i64(positive_result, positive_result, 1);
    tcg_gen_movcond_i64(TCG_COND_LT, result, difference, tcg_constant_i64(0), negative_result, positive_result);
    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    tcg_gen_st_i64(result, tcg_env, accumulator_offset);
}

static void teak_emit_normalize(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 normalized = tcg_temp_new_i32();
    TCGv_i64 value = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
    TCGLabel *skip = gen_new_label();

    tcg_gen_ld8u_i32(normalized, tcg_env, offsetof(TeakState, fn));
    tcg_gen_brcondi_i32(TCG_COND_NE, normalized, 0, skip);
    tcg_gen_ld_i64(value, tcg_env, accumulator_offset);
    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    teak_emit_shift_left(value, result, 1);
    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    tcg_gen_st_i64(result, tcg_env, accumulator_offset);
    teak_emit_modify_rn(instruction);
    gen_set_label(skip);
}

static void teak_emit_swap_accumulators(const TeakInsn *instruction) {
    static const TeakTcgSwapMapping mappings[TEAK_SWAP_OPERATION_COUNT] = {
        [TEAK_SWAP_A0_B0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_A0_B1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B1, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A0 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_A1_B0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B0,
                TEAK_TCG_ACCUMULATOR_A1, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_A1_B1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_A0_B0_A1_B1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_B1,
                TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_A1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_A0_B1_A1_B0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B1, TEAK_TCG_ACCUMULATOR_B0,
                TEAK_TCG_ACCUMULATOR_A1, TEAK_TCG_ACCUMULATOR_A0 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_A0_TO_B0_TO_A1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B0,
                TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_A0_TO_B1_TO_A1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A0 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_A1_TO_B0_TO_A0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_A1, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_A1_TO_B1_TO_A0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B1, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_B0_TO_A0_TO_B1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A0 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_B0_TO_A1_TO_B1] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B0,
                TEAK_TCG_ACCUMULATOR_B0, TEAK_TCG_ACCUMULATOR_A1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B0,
        },
        [TEAK_SWAP_B1_TO_A0_TO_B0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_B1, TEAK_TCG_ACCUMULATOR_A1,
                TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
        [TEAK_SWAP_B1_TO_A1_TO_B0] = {
            .destination_sources = { TEAK_TCG_ACCUMULATOR_A0, TEAK_TCG_ACCUMULATOR_B1,
                TEAK_TCG_ACCUMULATOR_A1, TEAK_TCG_ACCUMULATOR_B1 },
            .flags_source = TEAK_TCG_ACCUMULATOR_B1,
        },
    };
    static const size_t offsets[TEAK_TCG_ACCUMULATOR_COUNT] = {
        offsetof(TeakState, a),
        offsetof(TeakState, a) + sizeof(uint64_t),
        offsetof(TeakState, b),
        offsetof(TeakState, b) + sizeof(uint64_t),
    };
    const TeakTcgSwapMapping *mapping = &mappings[instruction->swap_operation];
    TCGv_i64 values[TEAK_TCG_ACCUMULATOR_COUNT];

    for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
        values[i] = tcg_temp_new_i64();
        tcg_gen_ld_i64(values[i], tcg_env, offsets[i]);
    }
    for (size_t i = 0; i < ARRAY_SIZE(values); i++)
        tcg_gen_st_i64(values[mapping->destination_sources[i]], tcg_env, offsets[i]);
    teak_emit_accumulator_value_flags(values[mapping->flags_source]);
}

static void teak_emit_swap16(size_t left_offset, size_t right_offset) {
    TCGv_i32 left = tcg_temp_new_i32();
    TCGv_i32 right = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(left, tcg_env, left_offset);
    tcg_gen_ld16u_i32(right, tcg_env, right_offset);
    tcg_gen_st16_i32(right, tcg_env, left_offset);
    tcg_gen_st16_i32(left, tcg_env, right_offset);
}

static void teak_emit_swap8(size_t left_offset, size_t right_offset) {
    TCGv_i32 left = tcg_temp_new_i32();
    TCGv_i32 right = tcg_temp_new_i32();

    tcg_gen_ld8u_i32(left, tcg_env, left_offset);
    tcg_gen_ld8u_i32(right, tcg_env, right_offset);
    tcg_gen_st8_i32(right, tcg_env, left_offset);
    tcg_gen_st8_i32(left, tcg_env, right_offset);
}

static void teak_emit_bank_exchange(const TeakInsn *instruction) {
    if ((instruction->immediate & TEAK_BANK_CFGI) != 0) {
        teak_emit_swap8(offsetof(TeakState, stepi), offsetof(TeakState, stepib));
        teak_emit_swap16(offsetof(TeakState, modi), offsetof(TeakState, modib));
        gen_helper_teak_tcg_update_modulo_steps(tcg_env);
        teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    }
    if ((instruction->immediate & TEAK_BANK_R4) != 0)
        teak_emit_swap16(offsetof(TeakState, r) + 4 * sizeof(uint16_t),
            offsetof(TeakState, r4b));
    if ((instruction->immediate & TEAK_BANK_R1) != 0)
        teak_emit_swap16(offsetof(TeakState, r) + sizeof(uint16_t),
            offsetof(TeakState, r1b));
    if ((instruction->immediate & TEAK_BANK_R0) != 0)
        teak_emit_swap16(offsetof(TeakState, r), offsetof(TeakState, r0b));
}

static void teak_emit_minimum_maximum(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    size_t candidate_offset = offsetof(TeakState, a) + (instruction->accumulator_index ^ 1U) * sizeof(uint64_t);
    TCGv_i32 candidate32 = tcg_temp_new_i32();
    TCGv_i32 predicate = tcg_temp_new_i32();
    TCGv_i32 mixp = tcg_temp_new_i32();
    TCGv_i64 candidate = tcg_temp_new_i64();
    TCGv_i64 current = tcg_temp_new_i64();
    TCGv_i64 predicate64 = tcg_temp_new_i64();
    TCGCond condition;

    TCGv_i32 r0 = tcg_temp_new_i32();
    tcg_gen_ld16u_i32(r0, tcg_env, offsetof(TeakState, r[0]));
    TCGv_i32 pointer = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    if (instruction->memory_source) {
        teak_emit_data_read(candidate32, pointer, TEAK_DATA_SPACE_ALL);
        tcg_gen_extu_i32_i64(candidate, candidate32);
        tcg_gen_ext16s_i64(candidate, candidate);
    } else {
        tcg_gen_ld_i64(candidate, tcg_env, candidate_offset);
    }
    tcg_gen_ld_i64(current, tcg_env, accumulator_offset);
    switch (instruction->minmax_operation) {
        case TEAK_MINMAX_MAX_GE:
            condition = TCG_COND_GE;
            break;
        case TEAK_MINMAX_MAX_GT:
            condition = TCG_COND_GT;
            break;
        case TEAK_MINMAX_MIN_LE:
            condition = TCG_COND_LE;
            break;
        case TEAK_MINMAX_MIN_LT:
            condition = TCG_COND_LT;
            break;
        default:
            g_assert_not_reached();
    }
    tcg_gen_setcond_i64(condition, predicate64, candidate, current);
    tcg_gen_extrl_i64_i32(predicate, predicate64);
    tcg_gen_movcond_i64(TCG_COND_NE, current, predicate64, tcg_constant_i64(0), candidate, current);
    tcg_gen_st_i64(current, tcg_env, accumulator_offset);
    tcg_gen_st8_i32(predicate, tcg_env, offsetof(TeakState, fm));
    tcg_gen_ld16u_i32(mixp, tcg_env, offsetof(TeakState, mixp));
    tcg_gen_movcond_i32(TCG_COND_NE, mixp, predicate, tcg_constant_i32(0), r0, mixp);
    tcg_gen_st16_i32(mixp, tcg_env, offsetof(TeakState, mixp));
}

static bool teak_is_accumulator_register(uint8_t register_code) {
    bool b_register = register_code >= 16 && register_code <= 19;
    bool a_register = register_code >= 24 && register_code <= 29;
    return b_register || a_register;
}

static size_t teak_accumulator_register_offset(uint8_t register_code) {
    if (register_code >= 16 && register_code <= 19)
        return offsetof(TeakState, b) + (register_code & 1U) * sizeof(uint64_t);

    g_assert(register_code >= 24 && register_code <= 29);
    return offsetof(TeakState, a) + (register_code & 1U) * sizeof(uint64_t);
}

static bool teak_alu_sign_extends_16(TeakAluOperation operation) {
    switch (operation) {
        case TEAK_ALU_OR:
        case TEAK_ALU_AND:
        case TEAK_ALU_XOR:
        case TEAK_ALU_TST0:
        case TEAK_ALU_TST1:
        case TEAK_ALU_ADDL:
        case TEAK_ALU_SUBL:
        case TEAK_ALU_CMPU:
            return false;

        case TEAK_ALU_ADD:
        case TEAK_ALU_CMP:
        case TEAK_ALU_SUB:
        case TEAK_ALU_MSU:
        case TEAK_ALU_ADDH:
        case TEAK_ALU_SUBH:
        case TEAK_ALU_SQR:
        case TEAK_ALU_SQRA:
            return true;
    }
    g_assert_not_reached();
}

static bool teak_alu_shifts_operand(TeakAluOperation operation) {
    return operation == TEAK_ALU_ADDH || operation == TEAK_ALU_SUBH;
}

static void teak_emit_product_shift(TCGv_i64 result, TCGv_i64 product, uint8_t shift) {
    switch (shift) {
        case 0:
            tcg_gen_mov_i64(result, product);
            break;
        case 1:
            tcg_gen_sari_i64(result, product, 1);
            break;
        case 2:
            tcg_gen_shli_i64(result, product, 1);
            break;
        case 3:
            tcg_gen_shli_i64(result, product, 2);
            break;
        default:
            g_assert_not_reached();
    }
}

static TCGv_i64 teak_emit_shifted_product(void) {
    TCGv_i32 extension = tcg_temp_new_i32();
    TCGv_i64 product = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): use the producer's i32 type so
     * the forwarder can reuse the last multiply. The extension bit
     * fills every bit above the low word, including the sign. */
    TCGv_i32 low = tcg_temp_new_i32();

    tcg_gen_ld_i32(low, tcg_env, offsetof(TeakState, p[0]));
    tcg_gen_ld8u_i32(extension, tcg_env, offsetof(TeakState, product_extension[0]));
    tcg_gen_neg_i32(extension, extension);
    tcg_gen_concat_i32_i64(product, low, extension);
#else
    TCGv_i64 extension64 = tcg_temp_new_i64();

    tcg_gen_ld32u_i64(product, tcg_env, offsetof(TeakState, p[0]));
    tcg_gen_ld8u_i32(extension, tcg_env, offsetof(TeakState, product_extension[0]));
    tcg_gen_extu_i32_i64(extension64, extension);
    tcg_gen_muli_i64(extension64, extension64, 0xF00000000ULL);
    tcg_gen_or_i64(product, product, extension64);
    tcg_gen_shli_i64(product, product, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(product, product, TEAK_ACCUMULATOR_HOST_SHIFT);
#endif
    if (teak_block_mode.specialized) {
        teak_emit_product_shift(result, product, teak_block_mode.product_shift);
        return result;
    }

    TCGv_i32 shift = tcg_temp_new_i32();
    TCGLabel *shift_right = gen_new_label();
    TCGLabel *shift_left = gen_new_label();
    TCGLabel *shift_left_twice = gen_new_label();
    TCGLabel *done = gen_new_label();

    tcg_gen_ld8u_i32(shift, tcg_env, offsetof(TeakState, product_shift));
    tcg_gen_brcondi_i32(TCG_COND_EQ, shift, 1, shift_right);
    tcg_gen_brcondi_i32(TCG_COND_EQ, shift, 2, shift_left);
    tcg_gen_brcondi_i32(TCG_COND_EQ, shift, 3, shift_left_twice);
    teak_emit_product_shift(result, product, 0);
    tcg_gen_br(done);

    gen_set_label(shift_right);
    teak_emit_product_shift(result, product, 1);
    tcg_gen_br(done);

    gen_set_label(shift_left);
    teak_emit_product_shift(result, product, 2);
    tcg_gen_br(done);

    gen_set_label(shift_left_twice);
    teak_emit_product_shift(result, product, 3);
    gen_set_label(done);
    return result;
}

static TCGv_i64 teak_emit_aligned_product(void) {
    TCGv_i64 product = teak_emit_shifted_product();
    tcg_gen_shri_i64(product, product, 16);
    tcg_gen_shli_i64(product, product, 40);
    tcg_gen_sari_i64(product, product, 40);
    return product;
}

/*
 * REG cannot be aX in mac, msu or sqra (TeakLite 4.41, mac <3>, msu <3>, sqra <2>); hardware then adds or subtracts
 * the whole aX instead of the product.
 */
static TCGv_i64 teak_emit_multiply_addend(const TeakInsn *instruction, bool aligned) {
    bool register_operand = instruction->opcode == TEAK_OP_MULTIPLY_REGISTER ||
        instruction->opcode == TEAK_OP_ALU_REGISTER_ACCUMULATOR;
    bool accumulator_register = instruction->register_code == 24 || instruction->register_code == 25;
    bool accumulator_operand = register_operand && accumulator_register;

    if (accumulator_operand) {
        TCGv_i64 accumulator = tcg_temp_new_i64();

        tcg_gen_ld_i64(accumulator, tcg_env,
            offsetof(TeakState, a) + (instruction->register_code & 1U) * sizeof(uint64_t));
        return accumulator;
    }
    return aligned ? teak_emit_aligned_product() : teak_emit_shifted_product();
}

static void teak_emit_multiply_operation(const TeakInsn *instruction, TCGv_i32 x) {
    TeakInsn accumulator = *instruction;
    bool unsigned_x;
    bool unsigned_y;

    switch (instruction->multiply_operation) {
        case TEAK_MULTIPLY_MPY:
            unsigned_x = false;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MPYSU:
            unsigned_x = true;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MAC:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, false));
            unsigned_x = false;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MACUS:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, false));
            unsigned_x = false;
            unsigned_y = true;
            break;

        case TEAK_MULTIPLY_MACSU:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, false));
            unsigned_x = true;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MAA:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, true));
            unsigned_x = false;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MACUU:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, false));
            unsigned_x = true;
            unsigned_y = true;
            break;

        case TEAK_MULTIPLY_MAASU:
            accumulator.alu_operation = TEAK_ALU_ADD;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, true));
            unsigned_x = true;
            unsigned_y = false;
            break;

        case TEAK_MULTIPLY_MSU:
            accumulator.alu_operation = TEAK_ALU_SUB;
            teak_emit_alu_accumulator(&accumulator, teak_emit_multiply_addend(instruction, false));
            unsigned_x = false;
            unsigned_y = false;
            break;

        default:
            g_assert_not_reached();
    }
    teak_emit_multiply(x, unsigned_x, unsigned_y);
}

static void teak_emit_alu_multiply_operation(const TeakInsn *instruction, TCGv_i32 operand) {
    TeakInsn multiply = *instruction;

    switch (instruction->alu_operation) {
        case TEAK_ALU_MSU:
            multiply.multiply_operation = TEAK_MULTIPLY_MSU;
            break;

        case TEAK_ALU_SQR:
            multiply.multiply_operation = TEAK_MULTIPLY_MPY;
            break;

        case TEAK_ALU_SQRA:
            multiply.multiply_operation = TEAK_MULTIPLY_MAC;
            break;

        default:
            g_assert_not_reached();
    }

    if (instruction->alu_operation != TEAK_ALU_MSU)
        tcg_gen_st16_i32(operand, tcg_env, offsetof(TeakState, y[0]));
    teak_emit_multiply_operation(&multiply, operand);
}

static void teak_emit_accumulator_test(uint8_t accumulator_index, bool ones, TCGv_i32 operand) {
    size_t offset = offsetof(TeakState, a) + accumulator_index * sizeof(uint64_t);
    TCGv_i64 mask64 = tcg_temp_new_i64();
    TCGv_i32 mask = tcg_temp_new_i32();
    TCGv_i32 masked = tcg_temp_new_i32();
    TCGv_i32 predicate = tcg_temp_new_i32();

    tcg_gen_ld_i64(mask64, tcg_env, offset);
    tcg_gen_extrl_i64_i32(mask, mask64);
    tcg_gen_andi_i32(mask, mask, 0xFFFFU);
    tcg_gen_and_i32(masked, operand, mask);
    if (ones) {
        tcg_gen_setcond_i32(TCG_COND_EQ, predicate, masked, mask);
    } else {
        tcg_gen_setcondi_i32(TCG_COND_EQ, predicate, masked, 0);
    }
    tcg_gen_st8_i32(predicate, tcg_env, offsetof(TeakState, fz));
}

/*
 * tst0/tst1 forbid p (TeakLite 4.41, tst0, tst1). Hardware applies 4.2.2 e and f: p is the shifted p
 * sign-extended to 36 bits, and the 16-bit aXl mask is sign-extended to 36 bits.
 */
static void teak_emit_accumulator_product_test(uint8_t accumulator_index, bool ones) {
    size_t offset = offsetof(TeakState, a) + accumulator_index * sizeof(uint64_t);
    TCGv_i64 product = teak_emit_shifted_product();
    TCGv_i64 mask = tcg_temp_new_i64();
    TCGv_i64 predicate = tcg_temp_new_i64();

    tcg_gen_ld_i64(mask, tcg_env, offset);
    tcg_gen_ext16s_i64(mask, mask);
    tcg_gen_andi_i64(mask, mask, TEAK_ACCUMULATOR_MASK);
    tcg_gen_and_i64(product, product, mask);
    if (ones) {
        tcg_gen_setcond_i64(TCG_COND_EQ, predicate, product, mask);
    } else {
        tcg_gen_setcondi_i64(TCG_COND_EQ, predicate, product, 0);
    }
    tcg_gen_st8_i64(predicate, tcg_env, offsetof(TeakState, fz));
}

static void teak_emit_alu_register_accumulator(const TeakInsn *instruction) {
    TCGv_i32 operand32;
    TCGv_i64 operand;
    bool sign_extend = teak_alu_sign_extends_16(instruction->alu_operation);
    bool shift_operand = teak_alu_shifts_operand(instruction->alu_operation);
    bool multiply = teak_alu_uses_multiply(instruction->alu_operation);
    bool test_zero = instruction->alu_operation == TEAK_ALU_TST0;
    bool test_one = instruction->alu_operation == TEAK_ALU_TST1;
    if (test_zero || test_one) {
        if (instruction->register_code == 11) {
            teak_emit_accumulator_product_test(instruction->accumulator_index, test_one);
            return;
        }
        operand32 = teak_emit_mov_register_read(instruction, instruction->register_code);
        teak_emit_accumulator_test(instruction->accumulator_index, test_one, operand32);
        return;
    }

    if (multiply) {
        operand32 = teak_emit_mov_register_read(instruction, instruction->register_code);
        teak_emit_alu_multiply_operation(instruction, operand32);
        return;
    }

    if (instruction->register_code == 11) {
        operand = teak_emit_shifted_product();
        teak_emit_alu_accumulator(instruction, operand);
        return;
    }
    operand = tcg_temp_new_i64();
    if (instruction->register_code >= 24 && instruction->register_code <= 25) {
        uint8_t accumulator_index = instruction->register_code - 24;
        size_t accumulator_offset = offsetof(TeakState, a) + accumulator_index * sizeof(uint64_t);

        tcg_gen_ld_i64(operand, tcg_env, accumulator_offset);
        tcg_gen_andi_i64(operand, operand, TEAK_ACCUMULATOR_MASK);
        teak_emit_alu_accumulator(instruction, operand);
        return;
    }
    operand32 = teak_emit_mov_register_read(instruction, instruction->register_code);
    tcg_gen_andi_i32(operand32, operand32, 0xFFFFU);
    tcg_gen_extu_i32_i64(operand, operand32);
    if (sign_extend)
        tcg_gen_ext16s_i64(operand, operand);
    if (shift_operand)
        tcg_gen_shli_i64(operand, operand, 16);
    teak_emit_alu_accumulator(instruction, operand);
}

static TCGv_i32 teak_emit_imm8_data_address(uint8_t memory_address) {
    TCGv_i32 address = tcg_temp_new_i32();

    tcg_gen_ld8u_i32(address, tcg_env, offsetof(TeakState, page));
    tcg_gen_shli_i32(address, address, 8);
    tcg_gen_ori_i32(address, address, memory_address);
    return address;
}

static TCGv_i32 teak_emit_r7_address(int16_t offset) {
    TCGv_i32 address = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(address, tcg_env, offsetof(TeakState, r[7]));
    tcg_gen_addi_i32(address, address, offset);
    tcg_gen_andi_i32(address, address, 0xFFFFU);
    return address;
}

static void teak_emit_alu_data_accumulator(const TeakInsn *instruction, TCGv_i32 address) {
    TCGv_i32 operand32 = tcg_temp_new_i32();
    TCGv_i64 operand = tcg_temp_new_i64();
    bool sign_extend = teak_alu_sign_extends_16(instruction->alu_operation);
    bool shift_operand = teak_alu_shifts_operand(instruction->alu_operation);
    bool multiply = teak_alu_uses_multiply(instruction->alu_operation);
    bool test_zero = instruction->alu_operation == TEAK_ALU_TST0;
    bool test_one = instruction->alu_operation == TEAK_ALU_TST1;

    teak_emit_data_read(operand32, address, TEAK_DATA_SPACE_ALL);
    if (test_zero || test_one) {
        teak_emit_accumulator_test(instruction->accumulator_index, test_one, operand32);
        return;
    }
    if (multiply) {
        teak_emit_alu_multiply_operation(instruction, operand32);
        return;
    }
    tcg_gen_extu_i32_i64(operand, operand32);
    if (sign_extend)
        tcg_gen_ext16s_i64(operand, operand);
    if (shift_operand)
        tcg_gen_shli_i64(operand, operand, 16);
    teak_emit_alu_accumulator(instruction, operand);
}

static void teak_emit_alu_data_imm8_accumulator(const TeakInsn *instruction) {
    teak_emit_alu_data_accumulator(instruction, teak_emit_imm8_data_address(instruction->memory_address));
}

static void teak_emit_alu_data_imm16_accumulator(const TeakInsn *instruction) {
    teak_emit_alu_data_accumulator(instruction, tcg_constant_i32(instruction->expansion));
}

static void teak_emit_alu_r7_offset7_accumulator(const TeakInsn *instruction) {
    teak_emit_alu_data_accumulator(instruction, teak_emit_r7_address(instruction->memory_offset));
}

static void teak_emit_alu_r7_offset16_accumulator(const TeakInsn *instruction) {
    teak_emit_alu_data_accumulator(instruction, teak_emit_r7_address(instruction->memory_offset));
}

static void teak_emit_modulo_address(
    TCGv_i32 updated,
    TCGv_i32 address,
    TCGv_i32 step,
    uint8_t address_register,
    TeakStep step_mode
) {
    size_t entry_offset = offsetof(TeakState, modulo_steps) +
        (address_register * TEAK_MODULO_STEP_MODES + step_mode - TEAK_STEP_INCREASE) * sizeof(TeakModuloStep);
    TCGv_i32 mask = tcg_temp_new_i32();
    TCGv_i32 boundary = tcg_temp_new_i32();
    TCGv_i32 wrap_target = tcg_temp_new_i32();
    TCGv_i32 low = tcg_temp_new_i32();

    tcg_gen_ld_i32(mask, tcg_env, entry_offset + offsetof(TeakModuloStep, mask));
    tcg_gen_ld_i32(boundary, tcg_env, entry_offset + offsetof(TeakModuloStep, boundary));
    tcg_gen_ld_i32(wrap_target, tcg_env, entry_offset + offsetof(TeakModuloStep, wrap_target));

    tcg_gen_and_i32(low, address, mask);
    tcg_gen_add_i32(updated, low, step);
    tcg_gen_and_i32(updated, updated, mask);
    tcg_gen_movcond_i32(TCG_COND_EQ, updated, low, boundary, wrap_target, updated);
    tcg_gen_andc_i32(low, address, mask);
    tcg_gen_or_i32(updated, updated, low);
}

static bool teak_may_use_modulo(uint8_t address_register) {
    if (address_register >= TEAK_MODULO_REGISTERS)
        return false;
    return !teak_block_mode.specialized || (teak_block_mode.modulo_enable & BIT(address_register)) != 0;
}

static TCGv_i32 teak_emit_rn_address(uint8_t address_register, TeakStep step_mode, bool disable_modulo) {
    size_t register_offset = offsetof(TeakState, r) + address_register * sizeof(uint16_t);
    TCGv_i32 address = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(address, tcg_env, register_offset);
    if (step_mode == TEAK_STEP_ZERO)
        return address;

    TCGv_i32 updated = tcg_temp_new_i32();
    TCGv_i32 step = tcg_temp_new_i32();
    switch (step_mode) {
        case TEAK_STEP_INCREASE:
            tcg_gen_movi_i32(step, 1);
            break;

        case TEAK_STEP_DECREASE:
            tcg_gen_movi_i32(step, -1);
            break;

        case TEAK_STEP_PLUS_STEP: {
            size_t step_offset;

            if (address_register < 4) {
                step_offset = offsetof(TeakState, stepi);
            } else {
                step_offset = offsetof(TeakState, stepj);
            }
            tcg_gen_ld8u_i32(step, tcg_env, step_offset);
            tcg_gen_shli_i32(step, step, 25);
            tcg_gen_sari_i32(step, step, 25);
            break;
        }

        case TEAK_STEP_ZERO:
            g_assert_not_reached();
    }

    if (!disable_modulo && teak_may_use_modulo(address_register)) {
        teak_emit_modulo_address(updated, address, step, address_register, step_mode);
    } else {
        tcg_gen_add_i32(updated, address, step);
    }
    tcg_gen_andi_i32(updated, updated, 0xFFFFU);
    tcg_gen_st16_i32(updated, tcg_env, register_offset);
    return address;
}

static void teak_emit_modify_rn(const TeakInsn *instruction) {
    size_t register_offset = offsetof(TeakState, r) + instruction->address_register * sizeof(uint16_t);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_rn_address(instruction->address_register, instruction->step, instruction->disable_modulo);
    tcg_gen_ld16u_i32(value, tcg_env, register_offset);
    tcg_gen_setcondi_i32(TCG_COND_EQ, value, value, 0);
    tcg_gen_st8_i32(value, tcg_env, offsetof(TeakState, fr));
}

static void teak_emit_multiply_rn_step(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    TCGv_i32 x = tcg_temp_new_i32();

    teak_emit_data_read(x, address, TEAK_DATA_SPACE_ALL);
    teak_emit_multiply_operation(instruction, x);
}

static void teak_emit_multiply_data_imm8(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 x = tcg_temp_new_i32();

    teak_emit_data_read(x, address, TEAK_DATA_SPACE_ALL);
    teak_emit_multiply_operation(instruction, x);
}

static void teak_emit_multiply_rn_immediate(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    TCGv_i32 y = tcg_temp_new_i32();

    teak_emit_data_read(y, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_st16_i32(y, tcg_env, offsetof(TeakState, y[0]));
    teak_emit_multiply_operation(instruction, tcg_constant_i32(instruction->expansion));
}

static void teak_emit_multiply_dual_rn(const TeakInsn *instruction) {
    TCGv_i32 y_address = teak_emit_rn_address(instruction->y_address_register, instruction->y_step, false);
    TCGv_i32 x_address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 y = tcg_temp_new_i32();
    TCGv_i32 x = tcg_temp_new_i32();

    teak_emit_data_read(y, y_address, TEAK_DATA_SPACE_Y);
    teak_emit_data_read(x, x_address, TEAK_DATA_SPACE_XZ);
    tcg_gen_st16_i32(y, tcg_env, offsetof(TeakState, y[0]));
    teak_emit_multiply_operation(instruction, x);
}

static void teak_emit_alu_rn_step_accumulator(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);

    teak_emit_alu_data_accumulator(instruction, address);
}

static void teak_emit_test_accumulator_data_imm8(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i64 accumulator64 = tcg_temp_new_i64();
    TCGv_i32 accumulator = tcg_temp_new_i32();
    TCGv_i32 operand = tcg_temp_new_i32();
    TCGv_i32 result = tcg_temp_new_i32();

    tcg_gen_ld_i64(accumulator64, tcg_env, accumulator_offset);
    tcg_gen_extrl_i64_i32(accumulator, accumulator64);
    tcg_gen_andi_i32(accumulator, accumulator, 0xFFFFU);
    teak_emit_data_read(operand, address, TEAK_DATA_SPACE_ALL);
    if (instruction->accumulator_test == TEAK_ACCUMULATOR_TST1)
        tcg_gen_not_i32(operand, operand);
    tcg_gen_and_i32(result, accumulator, operand);
    tcg_gen_setcondi_i32(TCG_COND_EQ, result, result, 0);
    tcg_gen_st8_i32(result, tcg_env, offsetof(TeakState, fz));
}

static void teak_emit_tstb_imm8(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_shri_i32(value, value, instruction->bit_index);
    tcg_gen_andi_i32(value, value, 1);
    tcg_gen_st8_i32(value, tcg_env, offsetof(TeakState, fz));
}

static void teak_emit_tstb_rn_step(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_shri_i32(value, value, instruction->bit_index);
    tcg_gen_andi_i32(value, value, 1);
    tcg_gen_st8_i32(value, tcg_env, offsetof(TeakState, fz));
}

static void teak_emit_tstb_register(const TeakInsn *instruction) {
    TCGv_i32 value;

    /* tstb p: hardware tests the shifted p (TeakLite 4.41, 4.2.2 e), like the other p source operands. */
    if (instruction->register_code == 11) {
        value = tcg_temp_new_i32();
        tcg_gen_extrl_i64_i32(value, teak_emit_shifted_product());
    } else if (instruction->register_code == 24) {
        value = tcg_temp_new_i32();
        tcg_gen_ld16u_i32(value, tcg_env, offsetof(TeakState, r) + 6 * sizeof(uint16_t));
    } else {
        value = teak_emit_register_read(instruction, instruction->register_code);
    }
    tcg_gen_shri_i32(value, value, instruction->bit_index);
    tcg_gen_andi_i32(value, value, 1);
    tcg_gen_st8_i32(value, tcg_env, offsetof(TeakState, fz));
}

static void teak_emit_mov_data_imm8_register(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    teak_emit_register_write(instruction->register_code, value, true);
}

static void teak_emit_mov_data_imm8_accumulator(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, teak_ab_offset(instruction->destination_accumulator));
}

static void teak_emit_mov_data_imm8_accumulator_high_eu(const TeakInsn *instruction) {
    size_t offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();
    TCGv_i64 preserved = tcg_temp_new_i64();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_ld_i64(preserved, tcg_env, offset);
    tcg_gen_andi_i64(preserved, preserved, 0xF00000000ULL);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_shli_i64(accumulator, accumulator, 16);
    tcg_gen_or_i64(accumulator, accumulator, preserved);
    tcg_gen_shli_i64(accumulator, accumulator, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(accumulator, accumulator, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, offset);
}

static void teak_emit_mov_register_data_imm8(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_imm8_data_address(instruction->memory_address);
    TCGv_i32 value = teak_emit_mov_register_read(instruction, instruction->register_code);

    teak_emit_data_write(address, value);
}

static void teak_emit_mov_data_r7_accumulator(const TeakInsn *instruction) {
    size_t offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 address = teak_emit_r7_address(instruction->memory_offset);
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, offset);
}

static void teak_emit_mov_accumulator_low_data_r7(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_r7_address(instruction->memory_offset);
    TCGv_i32 value = tcg_temp_new_i32();

#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): MOV of A0L/A1L via R7. */
    w64_teak_read_accumulator(value, 26 + instruction->accumulator_index, true);
#else
    gen_helper_teak_tcg_mov_register_read(value, tcg_env, tcg_constant_i32(26 + instruction->accumulator_index));
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
#endif
    teak_emit_data_write(address, value);
}

static void teak_emit_mov_data_rn_step_register(const TeakInsn *instruction) {
    if (instruction->register_code == 12)
        return;

    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    TCGv_i32 value = tcg_temp_new_i32();
    size_t accumulator_offset;
    TCGv_i64 accumulator;
    bool full;
    bool high;

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    if (!teak_is_accumulator_register(instruction->register_code)) {
        teak_emit_register_write(instruction->register_code, value, true);
        return;
    }

    accumulator_offset = teak_accumulator_register_offset(instruction->register_code);
    accumulator = tcg_temp_new_i64();
    full = instruction->register_code >= 24 && instruction->register_code <= 25;
    high = instruction->register_code <= 17 || instruction->register_code >= 28;

    tcg_gen_extu_i32_i64(accumulator, value);
    if (full) {
        tcg_gen_ext16s_i64(accumulator, accumulator);
    } else if (high) {
        tcg_gen_shli_i64(accumulator, accumulator, 16);
        tcg_gen_ext32s_i64(accumulator, accumulator);
    }
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, accumulator_offset);
}

static void teak_emit_mov_register_data_rn_step(const TeakInsn *instruction) {
    bool full_accumulator = instruction->register_code == 24 || instruction->register_code == 25;
    bool accumulator_half = teak_is_accumulator_register(instruction->register_code) && !full_accumulator;
    TCGv_i32 value;

    if (!accumulator_half) {
        value = teak_emit_mov_register_read(instruction, instruction->register_code);
    } else {
        size_t accumulator_offset = teak_accumulator_register_offset(instruction->register_code);
        TCGv_i64 accumulator = tcg_temp_new_i64();
        bool high = instruction->register_code <= 17 || instruction->register_code >= 28;

        tcg_gen_ld_i64(accumulator, tcg_env, accumulator_offset);
        teak_emit_data_bus_saturation(accumulator);
        if (high)
            tcg_gen_shri_i64(accumulator, accumulator, 16);
        value = tcg_temp_new_i32();
        tcg_gen_extrl_i64_i32(value, accumulator);
        tcg_gen_andi_i32(value, value, 0xFFFFU);
    }
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    teak_emit_data_write(address, value);
}

static void teak_emit_mov_data_rn_step_b_accumulator(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, b) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step,
        instruction->disable_modulo);
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, accumulator_offset);
}

static void teak_emit_accumulator_extension(size_t offset, uint16_t extension) {
    TCGv_i64 accumulator = tcg_temp_new_i64();

    tcg_gen_ld_i64(accumulator, tcg_env, offset);
    tcg_gen_andi_i64(accumulator, accumulator, UINT32_MAX);
    tcg_gen_ori_i64(accumulator, accumulator, (uint64_t) extension << 32);
    tcg_gen_shli_i64(accumulator, accumulator, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(accumulator, accumulator, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_st_i64(accumulator, tcg_env, offset);
}

static void teak_emit_mov_imm_st0(uint16_t value) {
    TCGv_i32 interrupt_mask = tcg_temp_new_i32();
    uint8_t limit = value >> 5 & 1U;

    tcg_gen_st8_i32(tcg_constant_i32(value & 1U), tcg_env, offsetof(TeakState, sat));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 1 & 1U), tcg_env, offsetof(TeakState, ie));
    tcg_gen_ld8u_i32(interrupt_mask, tcg_env, offsetof(TeakState, interrupt_mask));
    tcg_gen_andi_i32(interrupt_mask, interrupt_mask, 4);
    tcg_gen_ori_i32(interrupt_mask, interrupt_mask, value >> 2 & 3U);
    tcg_gen_st8_i32(interrupt_mask, tcg_env, offsetof(TeakState, interrupt_mask));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 4 & 1U), tcg_env, offsetof(TeakState, fr));
    tcg_gen_st8_i32(tcg_constant_i32(limit), tcg_env, offsetof(TeakState, flm));
    tcg_gen_st8_i32(tcg_constant_i32(limit), tcg_env, offsetof(TeakState, fvl));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 6 & 1U), tcg_env, offsetof(TeakState, fe));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 7 & 1U), tcg_env, offsetof(TeakState, fc0));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 8 & 1U), tcg_env, offsetof(TeakState, fv));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 9 & 1U), tcg_env, offsetof(TeakState, fn));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 10 & 1U), tcg_env, offsetof(TeakState, fm));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 11 & 1U), tcg_env, offsetof(TeakState, fz));
    teak_emit_accumulator_extension(offsetof(TeakState, a[0]), value >> 12);
}

static void teak_emit_mov_imm_st1(uint16_t value) {
    tcg_gen_st8_i32(tcg_constant_i32(value & 0xFFU), tcg_env, offsetof(TeakState, page));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 10 & 3U), tcg_env,
        offsetof(TeakState, product_shift));
    teak_emit_accumulator_extension(offsetof(TeakState, a[1]), value >> 12);
}

static void teak_emit_mov_imm_st2(uint16_t value) {
    TCGv_i32 interrupt_mask = tcg_temp_new_i32();

    tcg_gen_st8_i32(tcg_constant_i32(value & 0x3FU), tcg_env,
        offsetof(TeakState, modulo_enable));
    gen_helper_teak_tcg_update_modulo_steps(tcg_env);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    tcg_gen_ld8u_i32(interrupt_mask, tcg_env, offsetof(TeakState, interrupt_mask));
    tcg_gen_andi_i32(interrupt_mask, interrupt_mask, 3);
    tcg_gen_ori_i32(interrupt_mask, interrupt_mask, value >> 4 & 4U);
    tcg_gen_st8_i32(interrupt_mask, tcg_env, offsetof(TeakState, interrupt_mask));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 7 & 1U), tcg_env, offsetof(TeakState, s));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 8 & 1U), tcg_env, offsetof(TeakState, ou[0]));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 9 & 1U), tcg_env, offsetof(TeakState, ou[1]));
}

static void teak_emit_mov_imm_accumulator(uint8_t register_code, uint16_t value) {
    uint8_t accumulator_index = register_code & 1U;
    TCGv_i64 accumulator;

    if (register_code <= 25) {
        accumulator = tcg_constant_i64((int16_t) value);
    } else if (register_code <= 27) {
        accumulator = tcg_constant_i64(value);
    } else {
        accumulator = tcg_constant_i64((int64_t) (int16_t) value * 0x10000);
    }
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env,
        offsetof(TeakState, a) + accumulator_index * sizeof(uint64_t));
}

static void teak_emit_mov_imm_icr(uint16_t value) {
    tcg_gen_st8_i32(tcg_constant_i32(value & 1U), tcg_env,
        offsetof(TeakState, nonmaskable_context));
    tcg_gen_st8_i32(tcg_constant_i32(value >> 1 & 7U), tcg_env,
        offsetof(TeakState, interrupt_context));
    if ((value & 0x10U) != 0) {
        tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, lp));
        tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, bcn));
    }
}

static void teak_emit_mov_data_imm16_accumulator(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();
    size_t offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);

    teak_emit_data_read(value, tcg_constant_i32(instruction->expansion), TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, offset);
}

static void teak_emit_mov_accumulator_low_data_imm16(const TeakInsn *instruction) {
    TCGv_i64 accumulator = tcg_temp_new_i64();
    TCGv_i32 value = tcg_temp_new_i32();
    size_t offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);

    tcg_gen_ld_i64(accumulator, tcg_env, offset);
    teak_emit_data_bus_saturation(accumulator);
    tcg_gen_extrl_i64_i32(value, accumulator);
    tcg_gen_andi_i32(value, value, 0xFFFFU);
    teak_emit_data_write(tcg_constant_i32(instruction->expansion), value);
}

static TCGv_i32 teak_emit_movp_accumulator_low_read(const TeakInsn *instruction) {
    size_t accumulator_offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);
    TCGv_i64 accumulator = tcg_temp_new_i64();
    TCGv_i32 address = tcg_temp_new_i32();
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld_i64(accumulator, tcg_env, accumulator_offset);
    tcg_gen_extrl_i64_i32(address, accumulator);
    tcg_gen_andi_i32(address, address, 0xFFFFU);
    gen_helper_teak_tcg_program_read(value, tcg_env, address);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    return value;
}

static void teak_emit_movp_accumulator_low_register(const TeakInsn *instruction) {
    TCGv_i32 value;

    if (instruction->destination_register_code == 12)
        return;
    value = teak_emit_movp_accumulator_low_read(instruction);
    teak_emit_register_write(instruction->destination_register_code, value, true);
}

static void teak_emit_movp_rn_rn(const TeakInsn *instruction) {
    TCGv_i32 source_address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 destination_address = teak_emit_rn_address(instruction->destination_register_code,
        instruction->y_step, false);
    TCGv_i32 value = tcg_temp_new_i32();

    gen_helper_teak_tcg_program_read(value, tcg_env, source_address);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    teak_emit_data_write(destination_address, value);
}

static void teak_emit_movd_rn_rn(const TeakInsn *instruction) {
    TCGv_i32 source_address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 destination_address = teak_emit_rn_address(instruction->destination_register_code,
        instruction->y_step, false);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_data_read(value, source_address, TEAK_DATA_SPACE_ALL);
    gen_helper_teak_tcg_program_write(tcg_env, destination_address, value);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
}

static void teak_emit_movs_result(const TeakInsn *instruction, TCGv_i32 value, TCGv_i32 shift) {
    gen_helper_teak_tcg_shift_value(tcg_env, value,
        tcg_constant_i32(instruction->destination_accumulator), shift);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
}

static void teak_emit_movs_register(const TeakInsn *instruction) {
    TCGv_i32 value = teak_emit_register_read(instruction, instruction->register_code);
    TCGv_i32 shift = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(shift, tcg_env, offsetof(TeakState, shift_value));
    teak_emit_movs_result(instruction, value, shift);
}

static void teak_emit_movs_rn_step(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i32 shift = tcg_temp_new_i32();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_ld16u_i32(shift, tcg_env, offsetof(TeakState, shift_value));
    teak_emit_movs_result(instruction, value, shift);
}

static void teak_emit_movs_data_imm8(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i32 shift = tcg_temp_new_i32();

    teak_emit_data_read(value, teak_emit_imm8_data_address(instruction->memory_address), TEAK_DATA_SPACE_ALL);
    tcg_gen_ld16u_i32(shift, tcg_env, offsetof(TeakState, shift_value));
    teak_emit_movs_result(instruction, value, shift);
}

static void teak_emit_movsi_register(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_temp_new_i32();

    tcg_gen_ld16u_i32(value, tcg_env, teak_rn_old_offset(instruction->register_code));
    teak_emit_movs_result(instruction, value, tcg_constant_i32(instruction->shift));
}

static void teak_emit_movr_full(const TeakInsn *instruction, TCGv_i64 value) {
    TCGv_i64 result = tcg_temp_new_i64();
    bool high_memory_operand = instruction->opcode == TEAK_OP_MOVR_RN_HIGH;
    bool b_destination = high_memory_operand && instruction->destination_accumulator < 2;

    tcg_gen_andi_i64(value, value, TEAK_ACCUMULATOR_MASK);
    tcg_gen_addi_i64(result, value, 0x8000);
    teak_emit_add_sub_flags(value, tcg_constant_i64(0x8000), result, false);
    tcg_gen_andi_i64(result, result, TEAK_ACCUMULATOR_MASK);
    tcg_gen_shli_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    tcg_gen_sari_i64(result, result, TEAK_ACCUMULATOR_HOST_SHIFT);
    teak_emit_accumulator_value_flags(result);
    if (b_destination) {
        TCGv_i64 b1 = tcg_temp_new_i64();

        /* TeakLite I routes both B destinations from B1 while flags use the rounded operand. */
        tcg_gen_ld_i64(b1, tcg_env, offsetof(TeakState, b[1]));
        tcg_gen_st_i64(b1, tcg_env, teak_ab_offset(instruction->destination_accumulator));
        return;
    }
    tcg_gen_st_i64(result, tcg_env, teak_ab_offset(instruction->destination_accumulator));
}

static void teak_emit_movr_16(const TeakInsn *instruction, TCGv_i32 value) {
    TCGv_i32 result = tcg_temp_new_i32();
    TCGv_i32 carry = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();

    tcg_gen_addi_i32(result, value, 0x8000);
    tcg_gen_shri_i32(carry, result, 16);
    tcg_gen_andi_i32(carry, carry, 1);
    tcg_gen_st8_i32(carry, tcg_env, offsetof(TeakState, fc0));
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, fv));
    tcg_gen_andi_i32(result, result, 0xFFFFU);
    tcg_gen_extu_i32_i64(accumulator, result);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, teak_ab_offset(instruction->destination_accumulator));
}

static void teak_emit_movr_register(const TeakInsn *instruction) {
    if (instruction->register_code == 11) {
        teak_emit_movr_full(instruction, teak_emit_shifted_product());
        return;
    }
    if (instruction->register_code == 24 || instruction->register_code == 25) {
        TCGv_i64 value = tcg_temp_new_i64();

        tcg_gen_ld_i64(value, tcg_env,
            offsetof(TeakState, a) + (instruction->register_code & 1U) * sizeof(uint64_t));
        teak_emit_movr_full(instruction, value);
        return;
    }

    teak_emit_movr_16(instruction, teak_emit_register_read(instruction, instruction->register_code));
}

static void teak_emit_movr_rn_step(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 value = tcg_temp_new_i32();

    teak_emit_data_read(value, address, TEAK_DATA_SPACE_ALL);
    teak_emit_movr_16(instruction, value);
}

static void teak_emit_movr_rn_high(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step, false);
    TCGv_i32 value32 = tcg_temp_new_i32();
    TCGv_i64 value = tcg_temp_new_i64();

    teak_emit_data_read(value32, address, TEAK_DATA_SPACE_ALL);
    tcg_gen_extu_i32_i64(value, value32);
    tcg_gen_ext16s_i64(value, value);
    tcg_gen_shli_i64(value, value, 16);
    teak_emit_movr_full(instruction, value);
}

static void teak_emit_movr_b_accumulator(const TeakInsn *instruction) {
    TCGv_i64 value = tcg_temp_new_i64();

    tcg_gen_ld_i64(value, tcg_env,
        offsetof(TeakState, b) + instruction->source_accumulator * sizeof(uint64_t));
    teak_emit_movr_full(instruction, value);
}

static void teak_emit_alb_memory(const TeakInsn *instruction, TCGv_i32 address) {
    TCGv_i32 mask = tcg_constant_i32(instruction->expansion);
    TCGv_i32 operation = tcg_constant_i32(instruction->alb_operation);

    gen_helper_teak_tcg_alb_memory(tcg_env, address, mask, operation, teak_memory_pc, teak_memory_cycles_left);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
}

static void teak_emit_alb_data_imm8(const TeakInsn *instruction) {
    teak_emit_alb_memory(instruction, teak_emit_imm8_data_address(instruction->memory_address));
}

static void teak_emit_alb_rn_step(const TeakInsn *instruction) {
    TCGv_i32 address = teak_emit_rn_address(instruction->address_register, instruction->step, false);

    teak_emit_alb_memory(instruction, address);
}

/* set, rst, chng, addv and subv cannot use pc (TeakLite 4.41, set <1>); hardware continues at the result. */
static void teak_emit_alb_pc(const TeakInsn *instruction) {
    uint16_t next_pc = teak_instruction_end(instruction);
    TCGv_i32 result = tcg_temp_new_i32();

    gen_helper_teak_tcg_alb_value(result, tcg_env, tcg_constant_i32(next_pc),
        tcg_constant_i32(instruction->expansion), tcg_constant_i32(instruction->alb_operation));
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    if (!teak_alb_modifies_operand(instruction->alb_operation))
        return;
    tcg_gen_st_i32(result, tcg_env, offsetof(TeakState, pc));
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): ordinary words and accumulator
 * halves have no register side effects. Keep full accumulators, PC,
 * the shifted product and control words on the original path. */
static bool w64_teak_alb(const TeakInsn *insn);
#endif

static void teak_emit_alb_register(const TeakInsn *instruction) {
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): inline plain ALB operands. */
    if (w64_teak_alb(instruction)) {
        return;
    }
#endif
    TCGv_i32 register_code = tcg_constant_i32(instruction->register_code);
    TCGv_i32 mask = tcg_constant_i32(instruction->expansion);
    TCGv_i32 operation = tcg_constant_i32(instruction->alb_operation);

    gen_helper_teak_tcg_alb_register(tcg_env, register_code, mask, operation);
    teak_mark_call(teak_register_write_effects(instruction->register_code));
}

static void teak_emit_mov_imm_register(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_constant_i32(instruction->expansion);

    switch (instruction->register_code) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 11:
        case 13:
        case 16:
        case 17:
        case 18:
        case 19:
        case 30:
        case 31:
            teak_emit_register_write(instruction->register_code, value, true);
            break;

        case 8:
            teak_emit_mov_imm_st0(instruction->expansion);
            break;

        case 9:
            teak_emit_mov_imm_st1(instruction->expansion);
            break;

        case 10:
            teak_emit_mov_imm_st2(instruction->expansion);
            break;

        case 12:
            break;

        case 14:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->expansion & 0x7FU), tcg_env,
                offsetof(TeakState, stepi));
            tcg_gen_st16_i32(tcg_constant_i32(instruction->expansion >> 7), tcg_env,
                offsetof(TeakState, modi));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;

        case 15:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->expansion & 0x7FU), tcg_env,
                offsetof(TeakState, stepj));
            tcg_gen_st16_i32(tcg_constant_i32(instruction->expansion >> 7), tcg_env,
                offsetof(TeakState, modj));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;

        case 20:
        case 21:
        case 22:
        case 23:
            tcg_gen_st16_i32(value, tcg_env,
                offsetof(TeakState, extension) + (instruction->register_code - 20) * sizeof(uint16_t));
            break;

        case 24:
        case 25:
        case 26:
        case 27:
        case 28:
        case 29:
            teak_emit_mov_imm_accumulator(instruction->register_code, instruction->expansion);
            break;

        default:
            g_assert_not_reached();
    }
}

static void teak_emit_mov_short_register(const TeakInsn *instruction) {
    teak_emit_register_write(instruction->register_code, tcg_constant_i32(instruction->immediate), true);
}

static void teak_emit_mov_accumulator_accumulator(const TeakInsn *instruction) {
    TCGv_i64 value = tcg_temp_new_i64();

    tcg_gen_ld_i64(value, tcg_env, teak_ab_offset(instruction->source_accumulator));
    teak_emit_accumulator_value_flags(value);
    tcg_gen_st_i64(value, tcg_env, teak_ab_offset(instruction->destination_accumulator));
}

static void teak_emit_mov_accumulator_low_special(const TeakInsn *instruction) {
    static const uint8_t accumulator_low_registers[] = { 18, 19, 26, 27 };
    TCGv_i32 value = tcg_temp_new_i32();

    gen_helper_teak_tcg_mov_register_read(value, tcg_env,
        tcg_constant_i32(accumulator_low_registers[instruction->source_accumulator]));
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    gen_helper_teak_tcg_special_register_write(tcg_env,
        tcg_constant_i32(instruction->special_register), value);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
}

static void teak_emit_mov_special_accumulator(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_temp_new_i32();
    TCGv_i64 accumulator = tcg_temp_new_i64();

    gen_helper_teak_tcg_special_register_read(value, tcg_env, tcg_constant_i32(instruction->special_register));
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    tcg_gen_extu_i32_i64(accumulator, value);
    tcg_gen_ext16s_i64(accumulator, accumulator);
    teak_emit_accumulator_value_flags(accumulator);
    tcg_gen_st_i64(accumulator, tcg_env, teak_ab_offset(instruction->destination_accumulator));
}

static void teak_emit_mov_mixp_register(const TeakInsn *instruction) {
    TCGv_i32 value = tcg_temp_new_i32();

    if (instruction->destination_register_code == 12)
        return;
    gen_helper_teak_tcg_special_register_read(value, tcg_env, tcg_constant_i32(TEAK_SPECIAL_MIXP));
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
    teak_emit_register_write(instruction->destination_register_code, value, true);
}

static void teak_emit_mov_register_special(const TeakInsn *instruction) {
    TCGv_i32 value = teak_emit_mov_register_read(instruction, instruction->register_code);

    gen_helper_teak_tcg_special_register_write(tcg_env,
        tcg_constant_i32(instruction->special_register), value);
    teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
}

static void teak_emit_instruction(const TeakInsn *instruction, uint8_t block_repeat_level) {
    switch (instruction->opcode) {
        case TEAK_OP_NOP:
            break;
        case TEAK_OP_EINT:
            tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, ie));
            break;
        case TEAK_OP_DINT:
            tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, ie));
            break;
        case TEAK_OP_CONTEXT_STORE:
            gen_helper_teak_tcg_context_switch(tcg_env, tcg_constant_i32(0));
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;
        case TEAK_OP_CONTEXT_RESTORE:
            gen_helper_teak_tcg_context_switch(tcg_env, tcg_constant_i32(1));
            break;
        case TEAK_OP_LOAD_PAGE:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, page));
            break;
        case TEAK_OP_LOAD_STEPI:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, stepi));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;
        case TEAK_OP_LOAD_STEPJ:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, stepj));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;
        case TEAK_OP_LOAD_MODI:
            tcg_gen_st16_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, modi));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;
        case TEAK_OP_LOAD_MODJ:
            tcg_gen_st16_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, modj));
            gen_helper_teak_tcg_update_modulo_steps(tcg_env);
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            break;
        case TEAK_OP_LOAD_PRODUCT_SHIFT:
            tcg_gen_st8_i32(tcg_constant_i32(instruction->immediate), tcg_env, offsetof(TeakState, product_shift));
            break;
        case TEAK_OP_SHIFT_IMMEDIATE:
            teak_emit_shift_immediate(instruction);
            break;
        case TEAK_OP_SHIFT_CONDITIONAL:
            teak_emit_shift_conditional(instruction);
            break;
        case TEAK_OP_MULTIPLY_IMMEDIATE:
            teak_emit_multiply_immediate(instruction);
            break;
        case TEAK_OP_MULTIPLY_DATA_IMM8:
            teak_emit_multiply_data_imm8(instruction);
            break;
        case TEAK_OP_MULTIPLY_DUAL_RN:
            teak_emit_multiply_dual_rn(instruction);
            break;
        case TEAK_OP_MULTIPLY_RN_IMMEDIATE:
            teak_emit_multiply_rn_immediate(instruction);
            break;
        case TEAK_OP_MULTIPLY_REGISTER:
            teak_emit_multiply_register(instruction);
            break;
        case TEAK_OP_MULTIPLY_RN_STEP:
            teak_emit_multiply_rn_step(instruction);
            break;
        case TEAK_OP_MODIFY_RN:
            teak_emit_modify_rn(instruction);
            break;
        case TEAK_OP_TSTB_IMM8:
            teak_emit_tstb_imm8(instruction);
            break;
        case TEAK_OP_TSTB_RN_STEP:
            teak_emit_tstb_rn_step(instruction);
            break;
        case TEAK_OP_TSTB_REGISTER:
            teak_emit_tstb_register(instruction);
            break;
        case TEAK_OP_MOV_DATA_IMM8_REGISTER:
            teak_emit_mov_data_imm8_register(instruction);
            break;
        case TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR:
            teak_emit_mov_data_imm8_accumulator(instruction);
            break;
        case TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR_HIGH_EU:
            teak_emit_mov_data_imm8_accumulator_high_eu(instruction);
            break;
        case TEAK_OP_MOV_REGISTER_DATA_IMM8:
            teak_emit_mov_register_data_imm8(instruction);
            break;
        case TEAK_OP_MOV_DATA_R7_OFFSET7_ACCUMULATOR:
        case TEAK_OP_MOV_DATA_R7_OFFSET16_ACCUMULATOR:
            teak_emit_mov_data_r7_accumulator(instruction);
            break;
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET7:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET16:
            teak_emit_mov_accumulator_low_data_r7(instruction);
            break;
        case TEAK_OP_MOV_DATA_RN_STEP_REGISTER:
            teak_emit_mov_data_rn_step_register(instruction);
            break;
        case TEAK_OP_MOV_REGISTER_DATA_RN_STEP:
            teak_emit_mov_register_data_rn_step(instruction);
            break;
        case TEAK_OP_MOV_DATA_RN_STEP_B_ACCUMULATOR:
            teak_emit_mov_data_rn_step_b_accumulator(instruction);
            break;
        case TEAK_OP_MOV_IMM_ICR:
            teak_emit_mov_imm_icr(instruction->immediate);
            break;
        case TEAK_OP_MOV_IMM8_ACCUMULATOR_LOW:
            teak_emit_mov_imm_accumulator(26 + instruction->accumulator_index, instruction->immediate);
            break;
        case TEAK_OP_MOV_DATA_IMM16_ACCUMULATOR:
            teak_emit_mov_data_imm16_accumulator(instruction);
            break;
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_IMM16:
            teak_emit_mov_accumulator_low_data_imm16(instruction);
            break;
        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
            teak_emit_movp_accumulator_low_register(instruction);
            break;
        case TEAK_OP_MOVP_RN_RN:
            teak_emit_movp_rn_rn(instruction);
            break;
        case TEAK_OP_MOVD_RN_RN:
            teak_emit_movd_rn_rn(instruction);
            break;
        case TEAK_OP_MOVS_REGISTER:
            teak_emit_movs_register(instruction);
            break;
        case TEAK_OP_MOVS_RN_STEP:
            teak_emit_movs_rn_step(instruction);
            break;
        case TEAK_OP_MOVS_DATA_IMM8:
            teak_emit_movs_data_imm8(instruction);
            break;
        case TEAK_OP_MOVSI_REGISTER:
            teak_emit_movsi_register(instruction);
            break;
        case TEAK_OP_MOVR_REGISTER:
            teak_emit_movr_register(instruction);
            break;
        case TEAK_OP_MOVR_RN_STEP:
            teak_emit_movr_rn_step(instruction);
            break;
        case TEAK_OP_MOVR_RN_HIGH:
            teak_emit_movr_rn_high(instruction);
            break;
        case TEAK_OP_MOVR_B_ACCUMULATOR:
            teak_emit_movr_b_accumulator(instruction);
            break;
        case TEAK_OP_ALB_DATA_IMM8:
            teak_emit_alb_data_imm8(instruction);
            break;
        case TEAK_OP_ALB_RN_STEP:
            teak_emit_alb_rn_step(instruction);
            break;
        case TEAK_OP_ALB_REGISTER:
            if (instruction->register_code != 12) {
                teak_emit_alb_register(instruction);
                break;
            }
            teak_emit_alb_pc(instruction);
            if (teak_alb_modifies_operand(instruction->alb_operation))
                return;
            break;
        case TEAK_OP_ALU_IMMEDIATE_ACCUMULATOR:
            teak_emit_alu_immediate_accumulator(instruction);
            break;
        case TEAK_OP_ALU_DATA_IMM8_ACCUMULATOR:
            teak_emit_alu_data_imm8_accumulator(instruction);
            break;
        case TEAK_OP_ALU_DATA_IMM16_ACCUMULATOR:
            teak_emit_alu_data_imm16_accumulator(instruction);
            break;
        case TEAK_OP_ALU_R7_OFFSET7_ACCUMULATOR:
            teak_emit_alu_r7_offset7_accumulator(instruction);
            break;
        case TEAK_OP_ALU_R7_OFFSET16_ACCUMULATOR:
            teak_emit_alu_r7_offset16_accumulator(instruction);
            break;
        case TEAK_OP_ALU_RN_STEP_ACCUMULATOR:
            teak_emit_alu_rn_step_accumulator(instruction);
            break;
        case TEAK_OP_ALU_REGISTER_ACCUMULATOR:
            teak_emit_alu_register_accumulator(instruction);
            break;
        case TEAK_OP_TEST_ACCUMULATOR_DATA_IMM8:
            teak_emit_test_accumulator_data_imm8(instruction);
            break;
        case TEAK_OP_MOV_IMM_REGISTER:
            teak_emit_mov_imm_register(instruction);
            break;
        case TEAK_OP_MOV_IMM_B_ACCUMULATOR:
            teak_emit_mov_imm_b_accumulator(instruction);
            break;
        case TEAK_OP_MOV_SHORT_REGISTER:
            teak_emit_mov_short_register(instruction);
            break;
        case TEAK_OP_MOV_ACCUMULATOR_ACCUMULATOR:
            teak_emit_mov_accumulator_accumulator(instruction);
            break;
        case TEAK_OP_MOV_ACCUMULATOR_LOW_SPECIAL:
            teak_emit_mov_accumulator_low_special(instruction);
            break;
        case TEAK_OP_MOV_SPECIAL_ACCUMULATOR:
            teak_emit_mov_special_accumulator(instruction);
            break;
        case TEAK_OP_MOV_MIXP_REGISTER:
            teak_emit_mov_mixp_register(instruction);
            break;
        case TEAK_OP_MOV_REGISTER_MIXP:
        case TEAK_OP_MOV_REGISTER_ICR:
            teak_emit_mov_register_special(instruction);
            break;
        case TEAK_OP_MODA4_ACCUMULATOR:
        case TEAK_OP_MODB3_ACCUMULATOR: {
            TCGLabel *skip = NULL;
            if (instruction->condition != TEAK_COND_TRUE)
                skip = teak_emit_condition_skip(instruction->condition);
            teak_emit_modify_accumulator(instruction);
            if (skip != NULL)
                gen_set_label(skip);
            break;
        }
        case TEAK_OP_LIMIT_ACCUMULATOR:
            teak_emit_limit_accumulator(instruction);
            break;
        case TEAK_OP_EXPONENT:
            teak_emit_exponent(instruction);
            break;
        case TEAK_OP_DIVISION_STEP:
            teak_emit_division_step(instruction);
            break;
        case TEAK_OP_NORMALIZE:
            teak_emit_normalize(instruction);
            break;
        case TEAK_OP_SWAP_ACCUMULATORS:
            teak_emit_swap_accumulators(instruction);
            break;
        case TEAK_OP_BANK_EXCHANGE:
            teak_emit_bank_exchange(instruction);
            break;
        case TEAK_OP_TRAP:
            teak_emit_trap(instruction);
            break;
        case TEAK_OP_MINIMUM_MAXIMUM:
            teak_emit_minimum_maximum(instruction);
            break;
        case TEAK_OP_PUSH_IMMEDIATE:
            teak_emit_push_value(tcg_constant_i32(instruction->expansion));
            break;
        case TEAK_OP_PUSH_REGISTER:
            teak_emit_push_register(instruction);
            break;
        case TEAK_OP_POP_REGISTER:
            if (instruction->register_code != 12)
                teak_emit_pop_register(instruction->register_code);
            break;
        case TEAK_OP_REPEAT_IMMEDIATE:
            teak_emit_repeat(tcg_constant_i32(instruction->immediate));
            break;
        case TEAK_OP_REPEAT_REGISTER:
            teak_emit_repeat_register(instruction);
            break;
        case TEAK_OP_BLOCK_REPEAT_IMMEDIATE:
            teak_emit_block_repeat(instruction, tcg_constant_i32(instruction->immediate), block_repeat_level);
            break;
        case TEAK_OP_BLOCK_REPEAT_REGISTER:
            teak_emit_block_repeat_register(instruction, block_repeat_level);
            break;
        case TEAK_OP_BREAK:
            teak_emit_break();
            break;
        case TEAK_OP_MOV_STACK_REGISTER:
            if (instruction->register_code != 12)
                teak_emit_mov_stack_register(instruction->register_code);
            break;
        case TEAK_OP_MOV_REGISTER_REGISTER:
            teak_emit_mov_register_register(instruction);
            break;
        case TEAK_OP_MOV_REGISTER_B_ACCUMULATOR:
            teak_emit_mov_register_b_accumulator(instruction);
            break;
        case TEAK_OP_DELAYED_RETURN:
        case TEAK_OP_DELAYED_RETURN_INTERRUPT:
            break;
        default:
            g_assert_not_reached();
    }
}

static bool teak_is_interrupt_status_write(const TeakInsn *instruction) {
    uint8_t register_code;

    switch (instruction->opcode) {
        case TEAK_OP_EINT:
            return true;
        case TEAK_OP_MOV_REGISTER_REGISTER:
        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
        case TEAK_OP_MOV_MIXP_REGISTER:
            register_code = instruction->destination_register_code;
            break;
        case TEAK_OP_MOV_IMM_REGISTER:
        case TEAK_OP_MOV_DATA_IMM8_REGISTER:
        case TEAK_OP_MOV_DATA_RN_STEP_REGISTER:
        case TEAK_OP_MOV_STACK_REGISTER:
        case TEAK_OP_POP_REGISTER:
            register_code = instruction->register_code;
            break;
        case TEAK_OP_ALB_REGISTER:
            if (!teak_alb_modifies_operand(instruction->alb_operation))
                return false;
            register_code = instruction->register_code;
            break;
        default:
            return false;
    }
    return register_code == 8 || register_code == 10;
}

/* Interrupts are sampled this many instructions after eint or an st0/st2 write (TeakLite 4.41, Table 5B). */
static uint8_t teak_interrupt_status_delay(const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_EINT:
            return 0;
        case TEAK_OP_MOV_IMM_REGISTER:
            return 1;
        default:
            return 2;
    }
}

static bool teak_may_write_data(const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_ALB_DATA_IMM8:
        case TEAK_OP_ALB_RN_STEP:
        case TEAK_OP_MOV_REGISTER_DATA_IMM8:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET7:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET16:
        case TEAK_OP_MOV_REGISTER_DATA_RN_STEP:
        case TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_IMM16:
        case TEAK_OP_MOVP_RN_RN:
        case TEAK_OP_PUSH_IMMEDIATE:
        case TEAK_OP_PUSH_REGISTER:
            return true;

        default:
            return false;
    }
}

static TCGv_i32 teak_emit_delayed_transfer_target(const TeakInsn *instruction) {
    TCGv_i32 target;

    if (teak_is_delayed_return(instruction))
        return teak_emit_pop_pc(0, true);

    switch (instruction->opcode) {
        case TEAK_OP_MOV_IMM_REGISTER:
            return tcg_constant_i32(instruction->expansion);
        case TEAK_OP_MOV_REGISTER_REGISTER:
            return teak_emit_mov_register_read(instruction, instruction->register_code);
        case TEAK_OP_MOV_MIXP_REGISTER:
            target = tcg_temp_new_i32();
            gen_helper_teak_tcg_special_register_read(target, tcg_env, tcg_constant_i32(TEAK_SPECIAL_MIXP));
            teak_mark_call(TEAK_TCG_CALL_NO_MODE_WRITES);
            return target;
        case TEAK_OP_MOV_DATA_RN_STEP_REGISTER:
            target = tcg_temp_new_i32();
            teak_emit_data_read(target,
                teak_emit_rn_address(instruction->address_register, instruction->step, false), TEAK_DATA_SPACE_ALL);
            return target;
        case TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER:
            return teak_emit_movp_accumulator_low_read(instruction);
        case TEAK_OP_POP_REGISTER:
            return teak_emit_pop_value();
        case TEAK_OP_MOV_STACK_REGISTER:
            return teak_emit_stack_top_read();
        default:
            g_assert_not_reached();
    }
}

static void teak_emit_branch_if_interrupt_deliverable(TCGLabel *label) {
    TCGv_i32 pending = tcg_temp_new_i32();
    TCGv_i32 interrupt_lines = tcg_temp_new_i32();
    TCGv_i32 ie = tcg_temp_new_i32();
    TCGv_i32 interrupt_mask = tcg_temp_new_i32();
    TCGLabel *undeliverable = gen_new_label();

    tcg_gen_ld_i32(pending, tcg_env, offsetof(TeakState, pending_interrupts));
    tcg_gen_ld_i32(interrupt_lines, tcg_env, offsetof(TeakState, interrupt_lines));
    tcg_gen_or_i32(pending, pending, interrupt_lines);
    tcg_gen_brcondi_i32(TCG_COND_EQ, pending, 0, undeliverable);
    tcg_gen_brcondi_i32(TCG_COND_TSTNE, pending, BIT(TEAK_INTERRUPT_NMI), label);
    tcg_gen_ld8u_i32(ie, tcg_env, offsetof(TeakState, ie));
    tcg_gen_brcondi_i32(TCG_COND_EQ, ie, 0, undeliverable);
    tcg_gen_ld8u_i32(interrupt_mask, tcg_env, offsetof(TeakState, interrupt_mask));
    tcg_gen_and_i32(pending, pending, interrupt_mask);
    tcg_gen_brcondi_i32(TCG_COND_TSTNE, pending, BIT(TEAK_INTERRUPT_NMI) - 1, label);
    gen_set_label(undeliverable);
}

static bool teak_is_block_repeat_state_write(const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_MOV_IMM_ICR:
        case TEAK_OP_MOV_REGISTER_ICR:
            return true;
        case TEAK_OP_MOV_ACCUMULATOR_LOW_SPECIAL:
            return instruction->special_register == TEAK_SPECIAL_ICR;
        default:
            return false;
    }
}

static uint16_t teak_fetch(void *opaque, uint32_t address) {
    DisasContext *ctx = opaque;
    vaddr pc = teak_code_address(ctx->program_bank, address);

    if (pc < ctx->base.pc_first)
        pc += TEAK_PROGRAM_SPACE_BYTES;
    ctx->fetch_end = MAX(ctx->fetch_end, pc + sizeof(uint16_t));
    return translator_lduw_end(ctx->env, &ctx->base, pc, MO_LE);
}

static uint16_t teak_fetch_split(void *opaque, uint32_t address) {
    DisasContext *ctx = opaque;

    if (address == ctx->split_target)
        return ctx->split_word;
    return teak_fetch(ctx, address);
}

static bool teak_block_repeat_setup_is_valid(const DisasContext *ctx, const TeakInsn *instruction) {
    if (instruction->opcode != TEAK_OP_BLOCK_REPEAT_REGISTER)
        return true;

    bool nested_lc = ctx->lp && instruction->register_code == 30;
    return !nested_lc;
}

static bool teak_block_repeat_body_is_valid(const DisasContext *ctx, const TeakInsn *instruction) {
    if (!ctx->lp || instruction->address < ctx->block_repeat_start || instruction->address > ctx->block_repeat_end)
        return true;
    if (!teak_is_repeat(instruction) && !teak_is_block_repeat(instruction))
        return true;
    return instruction->address + 1 < ctx->block_repeat_end;
}

static bool teak_block_fail(DisasContext *ctx, TeakTranslationError error, uint16_t address) {
    ctx->error = error;
    ctx->error_address = address;
    return false;
}

static bool teak_decode_split_instruction(DisasContext *ctx, uint16_t pc) {
    if (!teak_decode(teak_fetch_split, ctx, pc, ctx->split_target, &ctx->instructions[0]))
        return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_DECODE, pc);
    ctx->instruction_count = 1;
    return true;
}

static bool teak_decode_block(DisasContext *ctx, uint16_t pc, size_t max_instructions) {
    uint16_t address = pc;
    uint8_t delayed_transfer_cycles = 0;
    uint8_t interrupt_sample_delay = 0;
    bool repeat_pending = ctx->repeat_resume;
    bool movd_next_fetched = false;

    if (ctx->fetch_split)
        return teak_decode_split_instruction(ctx, pc);

    while (ctx->instruction_count < ARRAY_SIZE(ctx->instructions)) {
        bool first = ctx->instruction_count == 0;
        TeakInsn *instruction = &ctx->instructions[ctx->instruction_count];
        bool limit_reached = ctx->instruction_count >= max_instructions && !repeat_pending &&
            delayed_transfer_cycles == 0 && interrupt_sample_delay == 0 && !movd_next_fetched;
        if (limit_reached)
            break;

        if (!teak_decode(teak_fetch, ctx, address, address + 1, instruction)) {
            teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_DECODE, address);
            break;
        }
        if (movd_next_fetched && teak_is_loop_control(instruction))
            break;
        if (!teak_block_repeat_body_is_valid(ctx, instruction))
            return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_BODY, address);
        if (!first && (teak_is_repeat(instruction) || teak_is_block_repeat(instruction)))
            break;
        if (repeat_pending && !teak_can_repeat(instruction))
            return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_REPEAT, address);
        if (!teak_block_repeat_setup_is_valid(ctx, instruction))
            return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_SETUP, address);

        uint8_t transfer_cycles = teak_delayed_transfer_cycles(instruction);
        if (transfer_cycles != 0 && !first)
            break;

        uint8_t delay_slot_cycles = teak_delay_slot_cycles(instruction);
        bool delayed_return = delayed_transfer_cycles != 0 && teak_is_delayed_return(&ctx->instructions[0]);
        bool slot_overrun = delayed_transfer_cycles != 0 && delay_slot_cycles > delayed_transfer_cycles &&
            ctx->instruction_count > 1;
        if (slot_overrun && !delayed_return)
            return true;
        /*
         * The slots after retd and retid are two cycles (TeakLite 4.41, retd, retid). Hardware runs every instruction
         * that starts in them; a two-word one starting in the last cycle takes its second word from the return
         * address and continues one word later.
         */
        if (slot_overrun && instruction->words == 2) {
            ctx->splits_delayed_return_slot = true;
            return true;
        }
        if (delayed_transfer_cycles != 0 && delay_slot_cycles == 0)
            return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_DELAY_SLOT, address);
        if (delayed_transfer_cycles != 0 && delay_slot_cycles > delayed_transfer_cycles && !delayed_return)
            return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_DELAY_SLOT, address);

        ctx->instruction_count++;
        address += instruction->words;

        if (delayed_transfer_cycles != 0) {
            delayed_transfer_cycles -= MIN(delay_slot_cycles, delayed_transfer_cycles);
            if (delayed_transfer_cycles == 0)
                return true;
            continue;
        }
        if (repeat_pending)
            return true;
        if (teak_is_repeat(instruction)) {
            repeat_pending = true;
            continue;
        }
        if (transfer_cycles != 0) {
            delayed_transfer_cycles = transfer_cycles;
            continue;
        }
        /*
         * The last block repeat address must be the second word of a two-word instruction (TeakLite 4.41, bkrep <3>).
         * When it is the first word, hardware still loops and fetches the second word from the loop start.
         */
        if (ctx->lp && instruction->words == 2 && instruction->address == ctx->block_repeat_end) {
            ctx->splits_block_repeat_end = true;
            return true;
        }

        bool interrupt_sample_reached = false;
        if (interrupt_sample_delay != 0) {
            interrupt_sample_delay--;
            interrupt_sample_reached = interrupt_sample_delay == 0;
        }
        if (teak_is_interrupt_status_write(instruction)) {
            interrupt_sample_delay = teak_interrupt_status_delay(instruction);
            interrupt_sample_reached = interrupt_sample_delay == 0;
        }
        if (interrupt_sample_reached)
            return true;
        if (teak_is_block_repeat(instruction) || instruction->opcode == TEAK_OP_BREAK)
            return true;
        if (ctx->lp && address == (uint16_t) (ctx->block_repeat_end + 1))
            return true;
        if (movd_next_fetched)
            return true;
        /*
         * rJ must not point at movd + 1 (TeakLite 4.41, movd <1>); hardware has already fetched that word. A following
         * control transfer starts a new block so that a loop through the rewritten word is retranslated.
         */
        if (instruction->opcode == TEAK_OP_MOVD_RN_RN) {
            movd_next_fetched = true;
            continue;
        }
        if (teak_is_loop_control(instruction))
            return true;
    }

    if (repeat_pending)
        return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_REPEAT, address);
    if (delayed_transfer_cycles != 0)
        return teak_block_fail(ctx, TEAK_TRANSLATION_ERROR_DELAY_SLOT, address);
    return ctx->instruction_count != 0;
}

static bool teak_block_reaches_repeat_end(const DisasContext *ctx) {
    const TeakInsn *last = &ctx->instructions[ctx->instruction_count - 1];

    return ctx->lp && last->address + last->words - 1 == ctx->block_repeat_end;
}

static void teak_check_mode_writes(DisasContext *ctx) {
    TCGOp *op = ctx->last_checked_op == NULL ? QTAILQ_FIRST(&tcg_ctx->ops) : QTAILQ_NEXT(ctx->last_checked_op, link);

    for (; op != NULL; op = QTAILQ_NEXT(op, link)) {
        bool writes_mode;

        if (op->opc == INDEX_op_call) {
            writes_mode = (teak_call_get_effects(op) & TEAK_TCG_CALL_NO_MODE_WRITES) == 0;
        } else {
            size_t size = teak_store_size(op);
            writes_mode = size != 0 &&
                teak_env_field_mask(op, size, teak_mode_offsets, ARRAY_SIZE(teak_mode_offsets)) != 0;
        }
        if (writes_mode) {
            teak_block_mode.specialized = false;
            ctx->state_key_unknown = true;
            ctx->may_unmask_interrupts = true;
        }
    }
    ctx->last_checked_op = tcg_last_op();
}

static void teak_gen_store_pc(uint16_t pc) {
    tcg_gen_st_i32(tcg_constant_i32(pc), tcg_env, offsetof(TeakState, pc));
}

static TCGLabel *teak_main_loop_exit(DisasContext *ctx) {
    if (ctx->main_loop_exit == NULL)
        ctx->main_loop_exit = gen_new_label();
    return ctx->main_loop_exit;
}

static uint32_t teak_block_flags(const DisasContext *ctx, bool lp, uint8_t bcn) {
    uint32_t flags = ctx->base.tb->flags;

    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, LP, lp);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, BCN, bcn);
    flags = FIELD_DP32(flags, TEAK_TB_FLAGS, REPEAT_ACTIVE, 0);
    return FIELD_DP32(flags, TEAK_TB_FLAGS, FETCH_SPLIT, 0);
}

/* The successor state, except pc, must follow from this block alone, see teak_cpu_get_tb_cpu_state(). */
static void teak_gen_goto_pc(DisasContext *ctx, uint16_t pc) {
    vaddr target = teak_code_address(ctx->program_bank, pc);

    if (ctx->may_unmask_interrupts) {
        teak_gen_store_pc(pc);
        teak_emit_branch_if_interrupt_deliverable(teak_main_loop_exit(ctx));
    }
    if (ctx->state_key_unknown || ctx->goto_tb_count == 2 || !translator_use_goto_tb(&ctx->base, target)) {
        teak_gen_store_pc(pc);
        tcg_gen_lookup_and_goto_ptr();
        return;
    }

    uint8_t slot = ctx->goto_tb_count++;
    tcg_gen_goto_tb(slot);
    teak_gen_store_pc(pc);
    tcg_gen_exit_tb(ctx->base.tb, slot);
}

static void teak_gen_lookup(DisasContext *ctx, TCGv_i32 pc, TCGv_i64 cs_base, uint32_t flags, bool is_return) {
    TBLookupLink *link = is_return ? NULL : translator_lookup_link_new(&ctx->base);

    if (link == NULL && !(is_return && translator_use_lookup_links(&ctx->base))) {
        tcg_gen_lookup_and_goto_ptr();
        return;
    }

    TCGv_i64 address = tcg_temp_new_i64();

    tcg_gen_extu_i32_i64(address, pc);
    tcg_gen_shli_i64(address, address, 1);
    tcg_gen_ori_i64(address, address, teak_code_address(ctx->program_bank, 0));
    if (is_return) {
        tcg_gen_return_lookup_and_goto_ptr(address, cs_base, tcg_constant_i32(flags));
    } else {
        tcg_gen_linked_lookup_and_goto_ptr(link, address, cs_base, tcg_constant_i32(flags));
    }
}

/* The next pc is in the CPU state. */
static void teak_gen_goto_current(DisasContext *ctx) {
    if (ctx->ends_block_repeat)
        gen_helper_teak_tcg_block_repeat_complete(tcg_env, tcg_constant_i32(0));
    if (ctx->may_unmask_interrupts)
        teak_emit_branch_if_interrupt_deliverable(teak_main_loop_exit(ctx));
    tcg_gen_lookup_and_goto_ptr();
}

static void teak_gen_goto_register(DisasContext *ctx, TCGv_i32 pc, bool is_return) {
    tcg_gen_st_i32(pc, tcg_env, offsetof(TeakState, pc));
    if (ctx->ends_block_repeat || ctx->may_unmask_interrupts || ctx->state_key_unknown) {
        teak_gen_goto_current(ctx);
        return;
    }
    teak_gen_lookup(ctx, pc, tcg_constant_i64(ctx->base.tb->cs_base & UINT32_MAX),
        teak_block_flags(ctx, ctx->lp, ctx->bcn), is_return);
}

static void teak_gen_block_repeat_pop(DisasContext *ctx, uint16_t pc) {
    uint8_t bcn = (ctx->bcn - 1) & TEAK_BLOCK_REPEAT_COUNTER_MASK;

    tcg_gen_st8_i32(tcg_constant_i32(bcn), tcg_env, offsetof(TeakState, bcn));
    tcg_gen_st8_i32(tcg_constant_i32(bcn != 0), tcg_env, offsetof(TeakState, lp));
    if (bcn == 0) {
        teak_gen_goto_pc(ctx, pc);
        return;
    }

    teak_gen_store_pc(pc);
    if (ctx->may_unmask_interrupts || ctx->state_key_unknown) {
        teak_gen_goto_current(ctx);
        return;
    }

    size_t address_offset = teak_block_repeat_slot(bcn) * sizeof(uint32_t);
    TCGv_i32 start = tcg_temp_new_i32();
    TCGv_i32 end = tcg_temp_new_i32();
    TCGv_i64 cs_base = tcg_temp_new_i64();

    tcg_gen_ld_i32(start, tcg_env, offsetof(TeakState, block_repeat_start) + address_offset);
    tcg_gen_ld_i32(end, tcg_env, offsetof(TeakState, block_repeat_end) + address_offset);
    tcg_gen_deposit_i32(end, end, start, 16, 16);
    tcg_gen_extu_i32_i64(cs_base, end);
    teak_gen_lookup(ctx, tcg_constant_i32(pc), cs_base, teak_block_flags(ctx, true, bcn), false);
}

static void teak_gen_block_repeat_end(DisasContext *ctx) {
    size_t lc_offset = offsetof(TeakState, block_repeat_lc) + teak_block_repeat_slot(ctx->bcn) * sizeof(uint16_t);
    TCGv_i32 lc = tcg_temp_new_i32();
    TCGLabel *pop = gen_new_label();

    tcg_gen_ld16u_i32(lc, tcg_env, lc_offset);
    tcg_gen_brcondi_i32(TCG_COND_EQ, lc, 0, pop);
    tcg_gen_subi_i32(lc, lc, 1);
    tcg_gen_st16_i32(lc, tcg_env, lc_offset);
    /* The minimum block length is 2 words (TeakLite 4.41, bkrep <6>); hardware runs a one-word block lc times. */
    if (ctx->block_repeat_start == ctx->block_repeat_end)
        tcg_gen_brcondi_i32(TCG_COND_EQ, lc, 0, pop);
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): the caller has already excluded
     * state_key_unknown. Keep interrupt-unmask checks on the stock path. */
    if (ctx->repeat_block && !ctx->may_unmask_interrupts && !ctx->repeat) {
        tcg_gen_br(ctx->repeat_block);
    } else {
        teak_gen_goto_pc(ctx, ctx->block_repeat_start);
    }
#else
    teak_gen_goto_pc(ctx, ctx->block_repeat_start);
#endif

    gen_set_label(pop);
    teak_gen_block_repeat_pop(ctx, ctx->block_repeat_end + 1);
}

static void teak_gen_goto_next(DisasContext *ctx, uint16_t pc) {
    if (!ctx->ends_block_repeat || pc != (uint16_t) (ctx->block_repeat_end + 1)) {
        teak_gen_goto_pc(ctx, pc);
    } else if (ctx->state_key_unknown) {
        teak_gen_store_pc(pc);
        teak_gen_goto_current(ctx);
    } else {
        teak_gen_block_repeat_end(ctx);
    }
}

static uint16_t teak_fallthrough_pc(const DisasContext *ctx, const TeakInsn *instruction) {
    return ctx->fetch_split ? ctx->split_target + 1 : teak_instruction_end(instruction);
}

static void teak_gen_direct_transfer(DisasContext *ctx, const TeakInsn *instruction, bool call) {
    TCGLabel *not_taken = NULL;

    if (instruction->condition != TEAK_COND_TRUE)
        not_taken = teak_emit_condition_skip(instruction->condition);
    if (call) {
        teak_emit_push_pc(teak_instruction_end(instruction));
        translator_return_link_push(&ctx->base);
    }
    teak_gen_goto_next(ctx, instruction->branch_target);

    if (not_taken != NULL) {
        gen_set_label(not_taken);
        translator_refund_cycles(teak_get_cycles(instruction) - teak_get_not_taken_cycles(instruction));
        teak_gen_goto_next(ctx, teak_fallthrough_pc(ctx, instruction));
    }
}

static void teak_gen_call_accumulator(DisasContext *ctx, const TeakInsn *instruction) {
    TCGv_i64 accumulator = tcg_temp_new_i64();
    TCGv_i32 target = tcg_temp_new_i32();
    size_t offset = offsetof(TeakState, a) + instruction->accumulator_index * sizeof(uint64_t);

    teak_emit_push_pc(teak_instruction_end(instruction));
    translator_return_link_push(&ctx->base);
    tcg_gen_ld_i64(accumulator, tcg_env, offset);
    tcg_gen_extrl_i64_i32(target, accumulator);
    tcg_gen_andi_i32(target, target, 0xFFFFU);
    teak_gen_goto_register(ctx, target, false);
}

static void teak_gen_return(DisasContext *ctx, const TeakInsn *instruction) {
    bool interrupt_return = instruction->opcode == TEAK_OP_RETURN_INTERRUPT;
    uint16_t stack_adjust = instruction->opcode == TEAK_OP_RETURN_STACK ? instruction->immediate : 0;
    TCGLabel *not_taken = NULL;

    if (instruction->condition != TEAK_COND_TRUE)
        not_taken = teak_emit_condition_skip(instruction->condition);

    TCGv_i32 target = teak_emit_pop_pc(stack_adjust, true);
    bool may_unmask_interrupts = ctx->may_unmask_interrupts;
    if (interrupt_return) {
        teak_emit_interrupt_return_state(target);
        if (instruction->context_switch)
            gen_helper_teak_tcg_context_switch(tcg_env, tcg_constant_i32(1));
        ctx->may_unmask_interrupts = true;
    }
    teak_gen_goto_register(ctx, target, true);
    ctx->may_unmask_interrupts = may_unmask_interrupts;

    if (not_taken != NULL) {
        gen_set_label(not_taken);
        translator_refund_cycles(teak_get_cycles(instruction) - teak_get_not_taken_cycles(instruction));
        teak_gen_goto_next(ctx, teak_fallthrough_pc(ctx, instruction));
    }
}

static bool teak_gen_control_transfer(DisasContext *ctx, const TeakInsn *instruction) {
    switch (instruction->opcode) {
        case TEAK_OP_BRANCH_ABSOLUTE:
        case TEAK_OP_BRANCH_RELATIVE:
            teak_gen_direct_transfer(ctx, instruction, false);
            return true;
        case TEAK_OP_CALL_ABSOLUTE:
        case TEAK_OP_CALL_RELATIVE:
            teak_gen_direct_transfer(ctx, instruction, true);
            return true;
        case TEAK_OP_CALL_ACCUMULATOR:
            teak_gen_call_accumulator(ctx, instruction);
            return true;
        case TEAK_OP_RETURN:
        case TEAK_OP_RETURN_INTERRUPT:
        case TEAK_OP_RETURN_STACK:
            teak_gen_return(ctx, instruction);
            return true;
        default:
            return false;
    }
}

static void teak_gen_delayed_transfer_end(DisasContext *ctx, const TeakInsn *last) {
    bool interrupt_return = ctx->instructions[0].opcode == TEAK_OP_DELAYED_RETURN_INTERRUPT;
    TCGv_i32 target = ctx->delayed_target;

    if (interrupt_return) {
        teak_emit_interrupt_return_state(target);
        ctx->may_unmask_interrupts = true;
    }
    if (ctx->splits_delayed_return_slot) {
        teak_gen_store_pc(teak_instruction_end(last));
        tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, fetch_split_pending));
        tcg_gen_st_i32(target, tcg_env, offsetof(TeakState, fetch_split_target));
        teak_gen_goto_current(ctx);
        return;
    }
    if (ctx->instructions[0].opcode == TEAK_OP_MOV_IMM_REGISTER) {
        teak_gen_goto_next(ctx, ctx->instructions[0].expansion);
        return;
    }
    teak_gen_goto_register(ctx, target, teak_is_delayed_return(&ctx->instructions[0]));
}

/*
 * A loop pass hands the last instruction over to a block of its own, which takes the second word from the loop start.
 * The last pass runs it as it stands and leaves the loop.
 */
static void teak_gen_split_block_repeat_end(DisasContext *ctx, const TeakInsn *instruction) {
    size_t lc_offset = offsetof(TeakState, block_repeat_lc) + teak_block_repeat_slot(ctx->bcn) * sizeof(uint16_t);
    TCGv_i32 lc = tcg_temp_new_i32();
    TCGLabel *last_pass = gen_new_label();

    tcg_gen_ld16u_i32(lc, tcg_env, lc_offset);
    tcg_gen_brcondi_i32(TCG_COND_EQ, lc, 0, last_pass);
    tcg_gen_subi_i32(lc, lc, 1);
    tcg_gen_st16_i32(lc, tcg_env, lc_offset);
    teak_gen_store_pc(instruction->address);
    tcg_gen_st8_i32(tcg_constant_i32(1), tcg_env, offsetof(TeakState, fetch_split_pending));
    tcg_gen_st_i32(tcg_constant_i32(ctx->block_repeat_start), tcg_env, offsetof(TeakState, fetch_split_target));
    translator_refund_cycles(teak_get_cycles(instruction));
    tcg_gen_lookup_and_goto_ptr();

    gen_set_label(last_pass);
    ctx->state_key_unknown = true;
    if (instruction->opcode == TEAK_OP_BRANCH_ABSOLUTE || instruction->opcode == TEAK_OP_CALL_ABSOLUTE) {
        teak_emit_break();
        teak_gen_control_transfer(ctx, instruction);
        return;
    }
    teak_emit_instruction(instruction, ctx->bcn);
    teak_check_mode_writes(ctx);
    teak_emit_break();
    if (teak_is_loop_control(instruction)) {
        teak_gen_goto_current(ctx);
    } else {
        teak_gen_goto_pc(ctx, teak_instruction_end(instruction));
    }
}

static void teak_gen_repeat_start(DisasContext *ctx) {
    const TeakInsn *body = &ctx->instructions[ctx->instruction_count - 1];

#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): a full accumulator always
     * supplies its low word. A low-half MOV does so without touching
     * FLM only when the translation key disables bus saturation. */
    if (body->opcode == TEAK_OP_MOV_REGISTER_DATA_RN_STEP &&
        (body->register_code == 24 || body->register_code == 25 ||
         ((body->register_code == 26 || body->register_code == 27) &&
          teak_block_mode.specialized && teak_block_mode.sat)) &&
        body->step == TEAK_STEP_INCREASE &&
        (body->disable_modulo || !teak_may_use_modulo(body->address_register))) {
        gen_helper_w64_teak_repeat_store(
            tcg_env, tcg_constant_i32(ctx->repeat_resume),
            tcg_constant_i32(teak_get_cycles(body)),
            tcg_constant_i32(body->register_code & 1),
            tcg_constant_i32(body->address_register));
        teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES);
        ctx->repeat = gen_new_label();
        return;
    }
#endif
    gen_helper_teak_tcg_repeat_start(tcg_env, tcg_constant_i32(ctx->repeat_resume),
        tcg_constant_i32(teak_get_cycles(body)));
    teak_mark_call(TEAK_TCG_CALL_NO_FLAG_READS | TEAK_TCG_CALL_NO_MODE_WRITES | TEAK_TCG_CALL_NO_REGISTER_ACCESS);
    ctx->repeat = gen_new_label();
}

static void teak_gen_repeat_end(DisasContext *ctx, const TeakInsn *instruction) {
    TCGv_i32 repc = tcg_temp_new_i32();
    TCGv_i32 stop_repc = tcg_temp_new_i32();
    TCGLabel *done = gen_new_label();

    tcg_gen_ld16u_i32(repc, tcg_env, offsetof(TeakState, repc));
    tcg_gen_brcondi_i32(TCG_COND_EQ, repc, 0, done);
    tcg_gen_subi_i32(repc, repc, 1);
    tcg_gen_st16_i32(repc, tcg_env, offsetof(TeakState, repc));
    tcg_gen_ld_i32(stop_repc, tcg_env, offsetof(CPUTeakState, repeat_stop_repc));
    tcg_gen_brcond_i32(TCG_COND_GEU, repc, stop_repc, ctx->repeat);
    teak_gen_store_pc(instruction->address);
    tcg_gen_br(teak_main_loop_exit(ctx));
    gen_set_label(done);
    tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, repeat_active));
}

static void teak_gen_early_exit_check(DisasContext *ctx, size_t index) {
    TCGv_i32 exit_request = tcg_temp_new_i32();

    ctx->early_exits[index] = gen_new_label();
    tcg_gen_ld_i32(exit_request, tcg_env, offsetof(CPUState, neg.icount_decr.u32) - sizeof(CPUState));
    tcg_gen_brcondi_i32(TCG_COND_LT, exit_request, 0, ctx->early_exits[index]);
}

static void teak_gen_block_end(DisasContext *ctx, const TeakInsn *last) {
    uint8_t next_bcn = (ctx->bcn + 1) & TEAK_BLOCK_REPEAT_COUNTER_MASK;
    uint16_t next_pc = teak_fallthrough_pc(ctx, last);

    if (ctx->delayed_target != NULL) {
        teak_gen_delayed_transfer_end(ctx, last);
        return;
    }

    switch (last->opcode) {
        case TEAK_OP_TRAP:
            teak_gen_goto_current(ctx);
            break;
        case TEAK_OP_ALB_REGISTER:
            if (teak_is_loop_control(last)) {
                teak_gen_goto_current(ctx);
            } else {
                teak_gen_goto_next(ctx, next_pc);
            }
            break;
        case TEAK_OP_BLOCK_REPEAT_IMMEDIATE:
        case TEAK_OP_BLOCK_REPEAT_REGISTER:
            /* Only the first levels store their addresses, the others keep those of an earlier level. */
            if (next_bcn == 0 || next_bcn > TEAK_BLOCK_REPEAT_LEVELS)
                ctx->state_key_unknown = true;
            teak_gen_goto_pc(ctx, next_pc);
            break;
        case TEAK_OP_BREAK:
            teak_gen_store_pc(next_pc);
            if (ctx->ends_block_repeat) {
                gen_helper_teak_tcg_block_repeat_complete(tcg_env, tcg_constant_i32(1));
                ctx->ends_block_repeat = false;
            }
            teak_gen_goto_current(ctx);
            break;
        default:
            teak_gen_goto_next(ctx, next_pc);
            break;
    }
}

#ifdef CONFIG_TCG_WASM64
/* WASM PORT FAST PATH (removable): Teak register reads and repeats. */
#include "w64-teak.c.inc"
#endif

static void teak_tr_init_disas_context(DisasContextBase *base, CPUState *cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);
    uint32_t flags = base->tb->flags;
    uint64_t cs_base = base->tb->cs_base;

    ctx->env = cpu_env(cs);
    ctx->program_bank = base->pc_first >> TEAK_CODE_BANK_SHIFT;
    ctx->lp = FIELD_EX32(flags, TEAK_TB_FLAGS, LP);
    ctx->bcn = FIELD_EX32(flags, TEAK_TB_FLAGS, BCN);
    ctx->block_repeat_start = FIELD_EX64(cs_base, TEAK_TB_CS_BASE, BLOCK_REPEAT_START);
    ctx->block_repeat_end = FIELD_EX64(cs_base, TEAK_TB_CS_BASE, BLOCK_REPEAT_END);
    ctx->repeat_resume = FIELD_EX32(flags, TEAK_TB_FLAGS, REPEAT_ACTIVE);
    ctx->fetch_split = FIELD_EX32(flags, TEAK_TB_FLAGS, FETCH_SPLIT);
    ctx->split_target = FIELD_EX64(cs_base, TEAK_TB_CS_BASE, SPLIT_TARGET);
    ctx->split_word = FIELD_EX64(cs_base, TEAK_TB_CS_BASE, SPLIT_WORD);
    teak_block_mode = (TeakTcgMode) {
        .specialized = true,
        .product_shift = FIELD_EX32(flags, TEAK_TB_FLAGS, PRODUCT_SHIFT),
        .modulo_enable = FIELD_EX32(flags, TEAK_TB_FLAGS, MODULO_ENABLE),
        .sat = FIELD_EX32(flags, TEAK_TB_FLAGS, SAT),
        .sata = FIELD_EX32(flags, TEAK_TB_FLAGS, SATA),
    };
    g_hash_table_remove_all(teak_call_effects);

    if (teak_decode_block(ctx, base->pc_first >> 1, base->max_insns)) {
        ctx->error = TEAK_TRANSLATION_ERROR_NONE;
        ctx->ends_block_repeat = teak_block_reaches_repeat_end(ctx);
    } else {
        ctx->instruction_count = 1;
    }
    base->max_insns = ctx->instruction_count;
    base->fit_cycle_limit = true;
#ifdef CONFIG_TCG_WASM64
    /* WASM PORT FAST PATH (removable): before the TB prologue. */
    w64_teak_repeat_begin(ctx);
#endif
}

static void teak_tr_tb_start(DisasContextBase *_base, CPUState *_cs) {
}

static void teak_tr_insn_start(DisasContextBase *base, CPUState *_cs) {
    tcg_gen_insn_start((uint16_t) (base->pc_next >> 1), 0, 0);
}

static void teak_tr_translate_insn(DisasContextBase *base, CPUState *_cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);
    size_t index = base->num_insns - 1;
    const TeakInsn *instruction = &ctx->instructions[index];
    bool last = index + 1 == ctx->instruction_count;

    if (ctx->error != TEAK_TRANSLATION_ERROR_NONE) {
        gen_helper_teak_tcg_raise_invalid(tcg_env, tcg_constant_i32(ctx->error), tcg_constant_i32(ctx->error_address));
        base->pc_next += sizeof(uint16_t);
        base->is_jmp = DISAS_NORETURN;
        return;
    }

    base->pc_next += instruction->words * sizeof(uint16_t);
    teak_memory_pc = tcg_constant_i32(instruction->address);
    teak_memory_cycles_left = tcg_constant_i32(teak_get_block_cycles(ctx, index));
    translator_count_cycles(base, teak_get_cycles(instruction) - 1, false);

    if (index == 0 && ctx->repeat_resume)
        teak_gen_repeat_start(ctx);
    if (ctx->repeat != NULL)
        gen_set_label(ctx->repeat);
    if (ctx->fetch_split) {
        tcg_gen_st8_i32(tcg_constant_i32(0), tcg_env, offsetof(TeakState, fetch_split_pending));
        ctx->may_unmask_interrupts = true;
    }
    if (index == 0 && teak_delayed_transfer_cycles(instruction) != 0) {
        /* The delay slots may change the source of the target, and a constant target needs no copy. */
        ctx->delayed_target = teak_emit_delayed_transfer_target(instruction);
    }

    if (last && ctx->splits_block_repeat_end) {
        teak_gen_split_block_repeat_end(ctx, instruction);
        base->is_jmp = DISAS_NORETURN;
        return;
    }
    if (last && ctx->delayed_target == NULL && teak_gen_control_transfer(ctx, instruction)) {
        base->is_jmp = DISAS_NORETURN;
        return;
    }

    bool completes_break = instruction->opcode == TEAK_OP_BREAK && ctx->ends_block_repeat;
    if (!completes_break)
        teak_emit_instruction(instruction, ctx->bcn);
    teak_check_mode_writes(ctx);
    if (teak_is_block_repeat_state_write(instruction))
        ctx->state_key_unknown = true;
    if (instruction->opcode == TEAK_OP_EINT)
        ctx->may_unmask_interrupts = true;

    if (teak_is_repeat(instruction)) {
        teak_gen_repeat_start(ctx);
        return;
    }
    if (ctx->repeat != NULL)
        teak_gen_repeat_end(ctx, instruction);
    if (teak_may_write_data(instruction) && !last && ctx->delayed_target == NULL)
        teak_gen_early_exit_check(ctx, index);
}

static void teak_gen_early_exits(DisasContext *ctx) {
    for (size_t i = 0; i < ctx->instruction_count; i++) {
        if (ctx->early_exits[i] == NULL)
            continue;
        gen_set_label(ctx->early_exits[i]);
        teak_gen_store_pc(teak_instruction_end(&ctx->instructions[i]));
        translator_refund_cycles(teak_get_block_cycles(ctx, i + 1));
        tcg_gen_exit_tb(NULL, 0);
    }
}

static void teak_tr_tb_stop(DisasContextBase *base, CPUState *_cs) {
    DisasContext *ctx = container_of(base, DisasContext, base);

    /* The access cycles rely on the decoded block length. */
    if (base->num_insns != ctx->instruction_count)
        siglongjmp(tcg_ctx->jmp_trans, TEAK_TRANSLATE_TOO_LARGE);

    /* The words after the last instruction decide where the block ends, so writes to them invalidate it too. */
    base->pc_next = ctx->fetch_end;

    if (base->is_jmp != DISAS_NORETURN)
        teak_gen_block_end(ctx, &ctx->instructions[ctx->instruction_count - 1]);
    teak_gen_early_exits(ctx);
    if (ctx->main_loop_exit != NULL) {
        gen_set_label(ctx->main_loop_exit);
        tcg_gen_exit_tb(NULL, 0);
    }

    teak_forward_register_loads();
    teak_remove_dead_register_stores();
    teak_remove_dead_flag_stores();
}

static const TranslatorOps teak_tr_ops = {
    .init_disas_context = teak_tr_init_disas_context,
    .tb_start = teak_tr_tb_start,
    .insn_start = teak_tr_insn_start,
    .translate_insn = teak_tr_translate_insn,
    .tb_stop = teak_tr_tb_stop,
};

void teak_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc) {
    DisasContext ctx = {};

    translator_loop(cs, tb, max_insns, pc, host_pc, &teak_tr_ops, &ctx.base, TCG_TYPE_I64);
}

void teak_translate_init(void) {
    teak_call_effects = g_hash_table_new(NULL, NULL);
}
