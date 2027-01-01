/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "translate.h"
#include "translate-a32.h"
#define TCG_ADDRESS_BITS 32
#include "tcg/tcg-op-mem.h"
#include "exec/target_page.h"
#include "exec/translator.h"
#include "jazelle.h"

#define STACK_REGISTERS     4
#define CODE_LINE_SIZE      32

/* Cycles that do not depend on a single bytecode */
#define SPILL_CYCLES            1
#define REFILL_CYCLES           2
#define TAKEN_BRANCH_CYCLES     3
#define HANDLER_CYCLES          6
#define OBJECT_HANDLE_CYCLES    2

typedef enum JazelleOpcode {
    OP_NOP = 0x00,
    OP_ACONST_NULL = 0x01,
    OP_ICONST_M1 = 0x02,
    OP_ICONST_5 = 0x08,
    OP_LCONST_0 = 0x09,
    OP_LCONST_1 = 0x0A,
    OP_FCONST_0 = 0x0B,
    OP_FCONST_1 = 0x0C,
    OP_FCONST_2 = 0x0D,
    OP_DCONST_0 = 0x0E,
    OP_BIPUSH = 0x10,
    OP_SIPUSH = 0x11,
    OP_ILOAD = 0x15,
    OP_ALOAD = 0x19,
    OP_ILOAD_0 = 0x1A,
    OP_ALOAD_3 = 0x2D,
    OP_IALOAD = 0x2E,
    OP_LALOAD = 0x2F,
    OP_FALOAD = 0x30,
    OP_DALOAD = 0x31,
    OP_AALOAD = 0x32,
    OP_BALOAD = 0x33,
    OP_CALOAD = 0x34,
    OP_SALOAD = 0x35,
    OP_ISTORE = 0x36,
    OP_ASTORE = 0x3A,
    OP_ISTORE_0 = 0x3B,
    OP_ASTORE_3 = 0x4E,
    OP_IASTORE = 0x4F,
    OP_LASTORE = 0x50,
    OP_FASTORE = 0x51,
    OP_DASTORE = 0x52,
    OP_BASTORE = 0x54,
    OP_CASTORE = 0x55,
    OP_SASTORE = 0x56,
    OP_POP = 0x57,
    OP_POP2 = 0x58,
    OP_DUP = 0x59,
    OP_DUP_X1 = 0x5A,
    OP_DUP_X2 = 0x5B,
    OP_DUP2 = 0x5C,
    OP_DUP2_X1 = 0x5D,
    OP_DUP2_X2 = 0x5E,
    OP_SWAP = 0x5F,
    OP_IADD = 0x60,
    OP_LADD = 0x61,
    OP_ISUB = 0x64,
    OP_LSUB = 0x65,
    OP_IMUL = 0x68,
    OP_LMUL = 0x69,
    OP_INEG = 0x74,
    OP_LNEG = 0x75,
    OP_FNEG = 0x76,
    OP_ISHL = 0x78,
    OP_ISHR = 0x7A,
    OP_IUSHR = 0x7C,
    OP_IAND = 0x7E,
    OP_LAND = 0x7F,
    OP_IOR = 0x80,
    OP_LOR = 0x81,
    OP_IXOR = 0x82,
    OP_LXOR = 0x83,
    OP_IINC = 0x84,
    OP_I2L = 0x85,
    OP_L2I = 0x88,
    OP_I2B = 0x91,
    OP_I2C = 0x92,
    OP_I2S = 0x93,
    OP_LCMP = 0x94,
    OP_IFEQ = 0x99,
    OP_IFNE = 0x9A,
    OP_IFLT = 0x9B,
    OP_IFGE = 0x9C,
    OP_IFGT = 0x9D,
    OP_IFLE = 0x9E,
    OP_IF_ICMPEQ = 0x9F,
    OP_IF_ICMPNE = 0xA0,
    OP_IF_ICMPLT = 0xA1,
    OP_IF_ICMPGE = 0xA2,
    OP_IF_ICMPGT = 0xA3,
    OP_IF_ICMPLE = 0xA4,
    OP_IF_ACMPEQ = 0xA5,
    OP_IF_ACMPNE = 0xA6,
    OP_GOTO = 0xA7,
    OP_JSR = 0xA8,
    OP_RET = 0xA9,
    OP_ARRAYLENGTH = 0xBE,
    OP_IFNULL = 0xC6,
    OP_IFNONNULL = 0xC7,
    OP_CONFIGURABLE_FIRST = 0xCB,
    OP_CONFIGURABLE_LAST = 0xFD,
    OP_BREAKPOINT = 0xFF,
} JazelleOpcode;

/*
 * The opcodes that execute in hardware: their length and cycles with all
 * operands cached.  A conditional branch has the cycles of a branch not taken.
 */
static const struct {
    uint8_t length;
    uint8_t cycles;
} opcode_info[256] = {
    [OP_NOP ... OP_ICONST_5] = { 1, 1 },
    [OP_LCONST_0 ... OP_LCONST_1] = { 1, 2 },
    [OP_FCONST_0 ... OP_FCONST_2] = { 1, 1 },
    [OP_DCONST_0] = { 1, 2 },
    [OP_BIPUSH] = { 2, 1 },
    [OP_SIPUSH] = { 3, 1 },
    [OP_ILOAD ... OP_ALOAD] = { 2, 1 },
    [OP_ILOAD_0 ... OP_ALOAD_3] = { 1, 1 },
    [OP_IALOAD] = { 1, 4 },
    [OP_LALOAD] = { 1, 6 },
    [OP_FALOAD] = { 1, 4 },
    [OP_DALOAD] = { 1, 6 },
    [OP_AALOAD ... OP_SALOAD] = { 1, 4 },
    [OP_ISTORE ... OP_ASTORE] = { 2, 1 },
    [OP_ISTORE_0 ... OP_ASTORE_3] = { 1, 1 },
    [OP_IASTORE] = { 1, 4 },
    [OP_LASTORE] = { 1, 5 },
    [OP_FASTORE] = { 1, 4 },
    [OP_DASTORE] = { 1, 5 },
    [OP_BASTORE ... OP_SASTORE] = { 1, 4 },
    [OP_POP ... OP_POP2] = { 1, 1 },
    [OP_DUP] = { 1, 1 },
    [OP_DUP_X1 ... OP_DUP_X2] = { 1, 1 },
    [OP_DUP2] = { 1, 2 },
    [OP_DUP2_X1 ... OP_DUP2_X2] = { 1, 3 },
    [OP_SWAP] = { 1, 2 },
    [OP_IADD] = { 1, 1 },
    [OP_LADD] = { 1, 8 },
    [OP_ISUB] = { 1, 1 },
    [OP_LSUB] = { 1, 8 },
    [OP_IMUL] = { 1, 2 },
    [OP_LMUL] = { 1, 13 },
    [OP_INEG] = { 1, 1 },
    [OP_LNEG] = { 1, 2 },
    [OP_FNEG] = { 1, 1 },
    [OP_ISHL] = { 1, 3 },
    [OP_ISHR] = { 1, 3 },
    [OP_IUSHR] = { 1, 3 },
    [OP_IAND] = { 1, 1 },
    [OP_LAND] = { 1, 2 },
    [OP_IOR] = { 1, 1 },
    [OP_LOR] = { 1, 2 },
    [OP_IXOR] = { 1, 1 },
    [OP_LXOR] = { 1, 8 },
    [OP_IINC] = { 3, 4 },
    [OP_I2L] = { 1, 1 },
    [OP_L2I] = { 1, 1 },
    [OP_I2B ... OP_I2S] = { 1, 2 },
    [OP_LCMP] = { 1, 6 },
    [OP_IFEQ ... OP_IF_ACMPNE] = { 3, 2 },
    [OP_GOTO] = { 3, 4 },
    [OP_JSR] = { 3, 5 },
    [OP_RET] = { 2, 6 },
    [OP_ARRAYLENGTH] = { 1, 3 },
    [OP_IFNULL ... OP_IFNONNULL] = { 3, 2 },
};

static const uint8_t operation_cycles[JAZELLE_OPERATIONS_COUNT] = {
    [JAZELLE_GETFIELD] = 1,
    [JAZELLE_PUTFIELD] = 1,
    [JAZELLE_GETFIELD2] = 2,
    [JAZELLE_PUTFIELD2] = 2,
    [JAZELLE_LDC] = 1,
    [JAZELLE_LDC_W] = 1,
    [JAZELLE_LDC2_W] = 1,
    [JAZELLE_GETSTATIC] = 3,
    [JAZELLE_PUTSTATIC] = 3,
};

#define MAX_LENGTH 3

/* The path from the middle of a bytecode to its handler, emitted out of line */
typedef struct JazelleExit {
    struct JazelleExit *next;
    DisasLabel label;
    vaddr pc;
    JazelleHandler handler;
    uint32_t cycles;
} JazelleExit;

typedef struct JazelleContext {
    DisasContext arm;
    const ARMJazelleConfig *config;
    uint8_t operands[2];
    /* The words cached in R0-R3 and the register of the last one */
    int stack_count;
    int stack_top;
    /* The state in R5 */
    uint32_t saved_stack_state;
    JazelleExit *exits;
    /* The stack top was loaded: its use by the next bytecode takes longer */
    bool is_top_late;
    /* The bytecode waited for a word of the stack */
    bool has_waited;
    /* The next bytecode takes longer when it crosses a word boundary */
    bool is_fetch_late;
} JazelleContext;

static void count_cycles(JazelleContext *s, uint32_t cycles)
{
    if (s->arm.arm9e_cycles) {
        translator_count_cycles(&s->arm.base, cycles, false);
    }
}

static void end_tb(JazelleContext *s)
{
    s->arm.base.is_jmp = DISAS_NORETURN;
}

/* The stack cache */

static uint32_t stack_state(JazelleContext *s)
{
    return (s->stack_count << R_JAZELLE_STACK_COUNT_SHIFT) | s->stack_top;
}

/* R5 must describe the registers whenever the bytecode can abort. */
static void gen_save_stack_state(JazelleContext *s)
{
    uint32_t state = stack_state(s);

    if (s->saved_stack_state != state) {
        tcg_gen_deposit_i32(cpu_R[5], cpu_R[5], tcg_constant_i32(state),
                            R_JAZELLE_R5_STACK_SHIFT,
                            R_JAZELLE_R5_STACK_LENGTH);
        s->saved_stack_state = state;
    }
}

/* The register of the cached word @depth words below the top */
static TCGv_i32 stack_word(JazelleContext *s, int depth)
{
    assert(depth < s->stack_count);
    return cpu_R[(s->stack_top - depth) & (STACK_REGISTERS - 1)];
}

static void stack_drop(JazelleContext *s, int count)
{
    assert(count <= s->stack_count);
    s->stack_count -= count;
    s->stack_top = s->stack_count ?
                   (s->stack_top - count) & (STACK_REGISTERS - 1) : 0;
}

static TCGv_i32 stack_push(JazelleContext *s)
{
    assert(s->stack_count < STACK_REGISTERS);
    s->stack_top = s->stack_count ?
                   (s->stack_top + 1) & (STACK_REGISTERS - 1) : 0;
    s->stack_count++;
    return stack_word(s, 0);
}

static TCGv_i32 gen_load(JazelleContext *s, TCGv_i32 address, MemOp memop)
{
    DisasContext *dc = &s->arm;
    TCGv_i32 value = tcg_temp_new_i32();

    gen_save_stack_state(s);
    gen_aa32_ld_i32(dc, value, address, get_mem_index(dc),
                    memop | (dc->align_down ? MO_ALIGN_DOWN_ROR : 0));
    return value;
}

static void gen_store(JazelleContext *s, TCGv_i32 value, TCGv_i32 address,
                      MemOp memop)
{
    gen_save_stack_state(s);
    gen_aa32_st_i32(&s->arm, value, address, get_mem_index(&s->arm), memop);
}

static TCGv_i32 gen_add_offset(TCGv_i32 base, int offset)
{
    TCGv_i32 address = tcg_temp_new_i32();

    tcg_gen_addi_i32(address, base, offset);
    return address;
}

/* Loads words from memory until @count words are cached. */
static void gen_stack_fill(JazelleContext *s, int count)
{
    while (s->stack_count < count) {
        TCGv_i32 address = gen_add_offset(cpu_R[6], -4);
        TCGv_i32 value = gen_load(s, address, MO_UL);

        s->stack_count++;
        tcg_gen_mov_i32(stack_word(s, s->stack_count - 1), value);
        tcg_gen_mov_i32(cpu_R[6], address);
        count_cycles(s, REFILL_CYCLES);
        s->has_waited = true;
    }
}

/* Moves words to memory until at most @count words are cached. */
static void gen_stack_spill(JazelleContext *s, int count)
{
    while (s->stack_count > count) {
        gen_store(s, stack_word(s, s->stack_count - 1), cpu_R[6], MO_UL);
        tcg_gen_addi_i32(cpu_R[6], cpu_R[6], 4);
        s->stack_count--;
        if (!s->stack_count) {
            s->stack_top = 0;
        }
        count_cycles(s, SPILL_CYCLES);
    }
}

static void gen_stack_reserve(JazelleContext *s, int count)
{
    gen_stack_spill(s, STACK_REGISTERS - count);
}

static void gen_push_constant(JazelleContext *s, uint32_t value)
{
    gen_stack_reserve(s, 1);
    tcg_gen_movi_i32(stack_push(s), value);
}

/* Leaving the bytecode */

static void gen_handler(JazelleContext *s, uint32_t handler)
{
    gen_update_pc(&s->arm, 0);
    gen_helper_jazelle_call_handler(tcg_env, tcg_constant_i32(handler));
    tcg_gen_lookup_and_goto_ptr();
}

static TCGLabel *handler_label(JazelleContext *s, JazelleHandler handler)
{
    DisasContextBase *base = &s->arm.base;
    JazelleExit *e = tcg_malloc(sizeof(*e));

    e->label = gen_disas_label(&s->arm);
    e->pc = s->arm.pc_curr;
    e->handler = handler;
    e->cycles = base->num_insns + base->num_extra_cycles;
    e->next = s->exits;
    s->exits = e;
    return e->label.label;
}

static void gen_exits(JazelleContext *s)
{
    DisasContextBase *base = &s->arm.base;
    uint32_t cycles = base->num_insns + base->num_extra_cycles;

    for (JazelleExit *e = s->exits; e; e = e->next) {
        set_disas_label(&s->arm, e->label);
        s->arm.pc_curr = e->pc;
        if (s->arm.arm9e_cycles) {
            translator_refund_cycles(cycles - e->cycles);
        }
        gen_handler(s, e->handler);
    }
}

static void gen_opcode_handler(JazelleContext *s, uint8_t opcode)
{
    count_cycles(s, HANDLER_CYCLES - 1);
    gen_stack_spill(s, 0);
    gen_save_stack_state(s);
    gen_handler(s, opcode * 4);
    end_tb(s);
}

/* Locals */

static TCGv_i32 local_address(int index)
{
    return gen_add_offset(cpu_R[7], index * 4);
}

static void gen_load_local(JazelleContext *s, int index)
{
    gen_stack_reserve(s, 1);
    TCGv_i32 value = gen_load(s, local_address(index), MO_UL);

    tcg_gen_mov_i32(stack_push(s), value);
    s->is_top_late = true;
}

static void gen_push_local0(JazelleContext *s)
{
    gen_stack_reserve(s, 1);
    tcg_gen_mov_i32(stack_push(s), cpu_R[4]);
}

static void gen_push_long(JazelleContext *s, TCGv_i32 address)
{
    gen_stack_reserve(s, 2);
    TCGv_i32 low = gen_load(s, address, MO_UL);
    TCGv_i32 high = gen_load(s, gen_add_offset(address, 4), MO_UL);

    tcg_gen_mov_i32(stack_push(s), low);
    tcg_gen_mov_i32(stack_push(s), high);
    count_cycles(s, 1);
}

static void gen_store_local(JazelleContext *s, int index)
{
    gen_stack_fill(s, 1);
    TCGv_i32 value = stack_word(s, 0);

    gen_store(s, value, local_address(index), MO_UL);
    if (index == 0) {
        tcg_gen_mov_i32(cpu_R[4], value);
        count_cycles(s, 1);
    }
    stack_drop(s, 1);
}

/* The copy of local 0 in R4 is not updated. */
static void gen_store_long_local(JazelleContext *s, int index)
{
    gen_stack_fill(s, 2);
    gen_store(s, stack_word(s, 0), local_address(index + 1), MO_UL);
    gen_store(s, stack_word(s, 1), local_address(index), MO_UL);
    stack_drop(s, 2);
    count_cycles(s, 1);
}

static void gen_iinc(JazelleContext *s)
{
    int index = s->operands[0];
    TCGv_i32 address = local_address(index);
    TCGv_i32 value = index ? gen_load(s, address, MO_UL) : cpu_R[4];
    TCGv_i32 result = gen_add_offset(value, (int8_t) s->operands[1]);

    gen_store(s, result, address, MO_UL);
    if (index == 0) {
        tcg_gen_mov_i32(cpu_R[4], result);
    }
}

/* The types follow the order int, long, float, double, reference. */
static bool is_long_type(int type)
{
    return type == 1 || type == 3;
}

/* Arrays */

static bool arrays_in_hardware(JazelleContext *s)
{
    return !FIELD_EX32(s->config->main, JAZELLE_MAIN, NO_ARRAYS) &&
           FIELD_EX32(s->config->array, JAZELLE_ARRAY, LENGTH_SHIFT) < 8;
}

/* Returns the length of the array @array, which is on the stack. */
static TCGv_i32 gen_array_length(JazelleContext *s, TCGv_i32 array)
{
    uint32_t layout = s->config->array;
    int offset = FIELD_EX32(layout, JAZELLE_ARRAY, LENGTH_OFFSET) * 4;

    if (FIELD_EX32(layout, JAZELLE_ARRAY, LENGTH_OFFSET_NEGATIVE)) {
        offset = -offset;
    }
    gen_save_stack_state(s);
    tcg_gen_brcondi_i32(TCG_COND_EQ, array, 0,
                        handler_label(s, JAZELLE_HANDLER_NULL_POINTER));
    TCGv_i32 length = gen_load(s, gen_add_offset(array, offset), MO_UL);

    tcg_gen_shri_i32(length, length,
                     FIELD_EX32(layout, JAZELLE_ARRAY, LENGTH_SHIFT));
    return length;
}

/* The array is @depth words below the stack top, the index is above it. */
static TCGv_i32 gen_array_element(JazelleContext *s, int depth, int size_shift)
{
    TCGv_i32 array = stack_word(s, depth);
    TCGv_i32 index = stack_word(s, depth - 1);
    TCGv_i32 length = gen_array_length(s, array);

    tcg_gen_brcond_i32(TCG_COND_GEU, index, length,
                       handler_label(s, JAZELLE_HANDLER_ARRAY_BOUNDS));

    int offset = FIELD_EX32(s->config->array, JAZELLE_ARRAY, DATA_OFFSET) * 4;
    TCGv_i32 elements = gen_add_offset(array, offset);
    TCGv_i32 address = tcg_temp_new_i32();

    if (!FIELD_EX32(s->config->main, JAZELLE_MAIN, ARRAY_POINTERS)) {
        elements = gen_load(s, elements, MO_UL);
    }
    tcg_gen_shli_i32(address, index, size_shift);
    tcg_gen_add_i32(address, address, elements);
    return address;
}

static void gen_array_load(JazelleContext *s, MemOp memop)
{
    gen_stack_fill(s, 2);
    TCGv_i32 value = gen_load(s, gen_array_element(s, 1, memop & MO_SIZE),
                              memop);

    stack_drop(s, 1);
    tcg_gen_mov_i32(stack_word(s, 0), value);
    s->is_top_late = true;
}

static void gen_array_load_long(JazelleContext *s)
{
    gen_stack_fill(s, 2);
    gen_stack_reserve(s, 2);
    TCGv_i32 address = gen_array_element(s, 1, MO_64);
    TCGv_i32 low = gen_load(s, address, MO_UL);
    TCGv_i32 high = gen_load(s, gen_add_offset(address, 4), MO_UL);

    tcg_gen_mov_i32(stack_word(s, 1), low);
    tcg_gen_mov_i32(stack_word(s, 0), high);
}

static void gen_array_store(JazelleContext *s, MemOp memop)
{
    gen_stack_fill(s, 3);
    TCGv_i32 address = gen_array_element(s, 2, memop & MO_SIZE);

    gen_store(s, stack_word(s, 0), address, memop);
    stack_drop(s, 3);
}

static void gen_array_store_long(JazelleContext *s)
{
    gen_stack_fill(s, 4);
    TCGv_i32 address = gen_array_element(s, 3, MO_64);

    gen_store(s, stack_word(s, 1), address, MO_UL);
    gen_store(s, stack_word(s, 0), gen_add_offset(address, 4), MO_UL);
    stack_drop(s, 4);
}

static void gen_arraylength(JazelleContext *s)
{
    gen_stack_fill(s, 1);
    TCGv_i32 length = gen_array_length(s, stack_word(s, 0));

    tcg_gen_mov_i32(stack_word(s, 0), length);
}

/* Fields and constants */

/* The object is @depth words below the stack top. */
static TCGv_i32 gen_field_address(JazelleContext *s, int depth)
{
    bool is_index_16bit = FIELD_EX32(s->config->main, JAZELLE_MAIN,
                                     FIELD_INDEX_16BIT);
    int index = is_index_16bit ? lduw_be_p(s->operands) : s->operands[0];
    TCGv_i32 object = stack_word(s, depth);

    gen_save_stack_state(s);
    tcg_gen_brcondi_i32(TCG_COND_EQ, object, 0,
                        handler_label(s, JAZELLE_HANDLER_NULL_POINTER));
    if (!FIELD_EX32(s->config->main, JAZELLE_MAIN, OBJECT_POINTERS)) {
        object = gen_load(s, object, MO_UL);
        count_cycles(s, OBJECT_HANDLE_CYCLES);
    }
    index += FIELD_EX32(s->config->array, JAZELLE_ARRAY, OBJECT_OFFSET);
    return gen_add_offset(object, index * 4);
}

static void gen_getfield(JazelleContext *s)
{
    gen_stack_fill(s, 1);
    TCGv_i32 value = gen_load(s, gen_field_address(s, 0), MO_UL);

    tcg_gen_mov_i32(stack_word(s, 0), value);
    s->is_top_late = true;
}

static void gen_getfield2(JazelleContext *s)
{
    gen_stack_fill(s, 1);
    gen_stack_reserve(s, 1);
    TCGv_i32 address = gen_field_address(s, 0);
    TCGv_i32 low = gen_load(s, address, MO_UL);
    TCGv_i32 high = gen_load(s, gen_add_offset(address, 4), MO_UL);

    tcg_gen_mov_i32(stack_word(s, 0), low);
    tcg_gen_mov_i32(stack_push(s), high);
}

static void gen_putfield(JazelleContext *s)
{
    gen_stack_fill(s, 2);
    TCGv_i32 address = gen_field_address(s, 1);

    gen_store(s, stack_word(s, 0), address, MO_UL);
    stack_drop(s, 2);
}

static void gen_putfield2(JazelleContext *s)
{
    gen_stack_fill(s, 3);
    TCGv_i32 address = gen_field_address(s, 2);

    gen_store(s, stack_word(s, 1), address, MO_UL);
    gen_store(s, stack_word(s, 0), gen_add_offset(address, 4), MO_UL);
    stack_drop(s, 3);
}

static TCGv_i32 constant_address(int index)
{
    return gen_add_offset(cpu_R[8], index * 4);
}

static void gen_load_constant(JazelleContext *s, int index)
{
    gen_stack_reserve(s, 1);
    TCGv_i32 value = gen_load(s, constant_address(index), MO_UL);

    tcg_gen_mov_i32(stack_push(s), value);
    s->is_top_late = true;
}

static TCGv_i32 gen_static_address(JazelleContext *s)
{
    int offset = FIELD_EX32(s->config->array, JAZELLE_ARRAY, STATIC_OFFSET) * 4;
    int index = lduw_be_p(s->operands);
    TCGv_i32 entry = gen_load(s, constant_address(index), MO_UL);
    TCGv_i32 address = gen_add_offset(entry, offset);

    if (!FIELD_EX32(s->config->main, JAZELLE_MAIN, STATIC_POINTERS)) {
        address = gen_load(s, address, MO_UL);
        count_cycles(s, OBJECT_HANDLE_CYCLES);
    }
    return address;
}

static void gen_getstatic(JazelleContext *s)
{
    gen_stack_reserve(s, 1);
    TCGv_i32 value = gen_load(s, gen_static_address(s), MO_UL);

    tcg_gen_mov_i32(stack_push(s), value);
    s->is_top_late = true;
}

static void gen_putstatic(JazelleContext *s)
{
    gen_stack_fill(s, 1);
    TCGv_i32 address = gen_static_address(s);

    gen_store(s, stack_word(s, 0), address, MO_UL);
    stack_drop(s, 1);
}

static void gen_operation(JazelleContext *s, JazelleOperation operation)
{
    switch (operation) {
    case JAZELLE_GETFIELD:
        gen_getfield(s);
        break;
    case JAZELLE_PUTFIELD:
        gen_putfield(s);
        break;
    case JAZELLE_GETFIELD2:
        gen_getfield2(s);
        break;
    case JAZELLE_PUTFIELD2:
        gen_putfield2(s);
        break;
    case JAZELLE_LDC:
        gen_load_constant(s, s->operands[0]);
        break;
    case JAZELLE_LDC_W:
        gen_load_constant(s, lduw_be_p(s->operands));
        break;
    case JAZELLE_LDC2_W:
        gen_push_long(s, constant_address(lduw_be_p(s->operands)));
        break;
    case JAZELLE_GETSTATIC:
        gen_getstatic(s);
        break;
    case JAZELLE_PUTSTATIC:
        gen_putstatic(s);
        break;
    default:
        g_assert_not_reached();
    }
}

/*
 * The table entries of one opcode are combined with OR.  Returns
 * JAZELLE_OPERATIONS_COUNT when the opcode has no operation.
 */
static JazelleOperation configured_operation(JazelleContext *s, uint8_t opcode)
{
    const ARMJazelleConfig *config = s->config;
    uint32_t operation = 0;
    bool is_configured = false;

    if (opcode < OP_CONFIGURABLE_FIRST || opcode > OP_CONFIGURABLE_LAST) {
        return JAZELLE_OPERATIONS_COUNT;
    }
    for (int i = 0; i < config->opcodes_count; i++) {
        uint32_t entry = config->opcodes[i];

        if (FIELD_EX32(entry, JAZELLE_OPCODE, OPCODE) == (opcode & 0x3F)) {
            operation |= FIELD_EX32(entry, JAZELLE_OPCODE, OPERATION);
            is_configured = true;
        }
    }
    return is_configured ? MIN(operation, JAZELLE_OPERATIONS_COUNT) :
                           JAZELLE_OPERATIONS_COUNT;
}

/* Stack operations */

/* Removed words that are cached are written to their place in memory. */
static void gen_pop(JazelleContext *s, int count)
{
    int cached = MIN(count, s->stack_count);

    for (int depth = 0; depth < cached; depth++) {
        int position = s->stack_count - 1 - depth;

        gen_store(s, stack_word(s, depth),
                  gen_add_offset(cpu_R[6], position * 4), MO_UL);
        count_cycles(s, 1);
    }
    stack_drop(s, cached);
    tcg_gen_subi_i32(cpu_R[6], cpu_R[6], (count - cached) * 4);
}

static void gen_dup(JazelleContext *s, int count)
{
    gen_stack_fill(s, count);
    gen_stack_reserve(s, count);
    for (int i = 0; i < count; i++) {
        TCGv_i32 word = stack_word(s, count - 1);

        tcg_gen_mov_i32(stack_push(s), word);
    }
}

/*
 * Copies the upper @count words below the next @below words: the copy goes to
 * memory, where the words under the cached ones are.
 */
static void gen_dup_below(JazelleContext *s, int count, int below)
{
    gen_stack_fill(s, count + below);
    gen_stack_spill(s, count + below);
    for (int i = 0; i < count; i++) {
        gen_store(s, stack_word(s, count - 1 - i),
                  gen_add_offset(cpu_R[6], i * 4), MO_UL);
    }
    tcg_gen_addi_i32(cpu_R[6], cpu_R[6], count * 4);
}

static void gen_swap(JazelleContext *s)
{
    TCGv_i32 top = tcg_temp_new_i32();

    gen_stack_fill(s, 2);
    tcg_gen_mov_i32(top, stack_word(s, 0));
    tcg_gen_mov_i32(stack_word(s, 0), stack_word(s, 1));
    tcg_gen_mov_i32(stack_word(s, 1), top);
}

/* Arithmetic */

typedef void GenBinary(TCGv_i32 result, TCGv_i32 left, TCGv_i32 right);

static void gen_binary(JazelleContext *s, GenBinary *gen)
{
    gen_stack_fill(s, 2);
    gen(stack_word(s, 1), stack_word(s, 1), stack_word(s, 0));
    stack_drop(s, 1);
}

static void gen_shift(JazelleContext *s, GenBinary *gen)
{
    TCGv_i32 distance = tcg_temp_new_i32();

    gen_stack_fill(s, 2);
    tcg_gen_andi_i32(distance, stack_word(s, 0), 31);
    gen(stack_word(s, 1), stack_word(s, 1), distance);
    stack_drop(s, 1);
}

static void gen_long_logic(JazelleContext *s, GenBinary *gen)
{
    gen_stack_fill(s, 4);
    gen(stack_word(s, 3), stack_word(s, 3), stack_word(s, 1));
    gen(stack_word(s, 2), stack_word(s, 2), stack_word(s, 0));
    stack_drop(s, 2);
}

/* @result = @left - @right - borrow; CF is the inverted borrow. */
static void gen_subtract_with_borrow(TCGv_i32 result, TCGv_i32 left,
                                     TCGv_i32 right)
{
    tcg_gen_sub_i32(result, left, right);
    tcg_gen_add_i32(result, result, cpu_CF);
    tcg_gen_subi_i32(result, result, 1);
}

/* The flags of long additions and subtractions are those of the low words. */
static void gen_ladd(JazelleContext *s)
{
    gen_stack_fill(s, 4);
    gen_add_CC(stack_word(s, 3), stack_word(s, 3), stack_word(s, 1));
    tcg_gen_add_i32(stack_word(s, 2), stack_word(s, 2), stack_word(s, 0));
    tcg_gen_add_i32(stack_word(s, 2), stack_word(s, 2), cpu_CF);
    stack_drop(s, 2);
}

static void gen_lsub(JazelleContext *s)
{
    gen_stack_fill(s, 4);
    gen_sub_CC(stack_word(s, 3), stack_word(s, 3), stack_word(s, 1));
    gen_subtract_with_borrow(stack_word(s, 2), stack_word(s, 2),
                             stack_word(s, 0));
    stack_drop(s, 2);
}

static void gen_lneg(JazelleContext *s)
{
    TCGv_i32 zero = tcg_constant_i32(0);

    gen_stack_fill(s, 2);
    gen_sub_CC(stack_word(s, 1), zero, stack_word(s, 1));
    gen_subtract_with_borrow(stack_word(s, 0), zero, stack_word(s, 0));
}

static TCGv_i64 gen_long_value(JazelleContext *s, int depth)
{
    TCGv_i64 value = tcg_temp_new_i64();

    tcg_gen_concat_i32_i64(value, stack_word(s, depth),
                           stack_word(s, depth - 1));
    return value;
}

static void gen_lmul(JazelleContext *s)
{
    gen_stack_fill(s, 4);
    TCGv_i64 left = gen_long_value(s, 3);
    TCGv_i64 right = gen_long_value(s, 1);

    tcg_gen_mul_i64(left, left, right);
    tcg_gen_extr_i64_i32(stack_word(s, 3), stack_word(s, 2), left);
    stack_drop(s, 2);
}

static void gen_lcmp(JazelleContext *s)
{
    TCGv_i32 unused = tcg_temp_new_i32();
    TCGv_i64 is_less = tcg_temp_new_i64();
    TCGv_i64 result = tcg_temp_new_i64();

    gen_stack_fill(s, 4);
    TCGv_i64 left = gen_long_value(s, 3);
    TCGv_i64 right = gen_long_value(s, 1);

    gen_sub_CC(unused, stack_word(s, 3), stack_word(s, 1));
    gen_sbc_CC(unused, stack_word(s, 2), stack_word(s, 0));
    tcg_gen_setcond_i64(TCG_COND_LT, is_less, left, right);
    tcg_gen_setcond_i64(TCG_COND_GT, result, left, right);
    tcg_gen_sub_i64(result, result, is_less);
    tcg_gen_extrl_i64_i32(stack_word(s, 3), result);
    stack_drop(s, 3);
}

static void gen_unary(JazelleContext *s, void (*gen)(TCGv_i32, TCGv_i32))
{
    gen_stack_fill(s, 1);
    gen(stack_word(s, 0), stack_word(s, 0));
}

static void gen_i2l(JazelleContext *s)
{
    gen_stack_fill(s, 1);
    gen_stack_reserve(s, 1);
    TCGv_i32 value = stack_word(s, 0);

    tcg_gen_sari_i32(stack_push(s), value, 31);
}

/* Branches */

static int branch_offset(JazelleContext *s)
{
    return (int16_t) lduw_be_p(s->operands);
}

/* A taken branch loads local 0 again. */
static void gen_reload_local0(JazelleContext *s)
{
    tcg_gen_mov_i32(cpu_R[4], gen_load(s, cpu_R[7], MO_UL));
}

static void gen_conditional_branch(JazelleContext *s, TCGCond condition,
                                   int operands)
{
    DisasContext *dc = &s->arm;
    TCGv_i32 unused = tcg_temp_new_i32();

    gen_stack_fill(s, operands);
    TCGv_i32 left = stack_word(s, operands - 1);
    TCGv_i32 right = operands == 2 ? stack_word(s, 0) : tcg_constant_i32(0);

    gen_save_stack_state(s);
    uint32_t state_before = s->saved_stack_state;
    DisasLabel not_taken = gen_disas_label(dc);

    gen_sub_CC(unused, left, right);
    tcg_gen_brcond_i32(tcg_invert_cond(condition), left, right,
                       not_taken.label);
    gen_reload_local0(s);
    if (dc->arm9e_cycles) {
        translator_count_cycles(&dc->base, TAKEN_BRANCH_CYCLES, true);
    }
    stack_drop(s, operands);
    gen_save_stack_state(s);
    gen_goto_tb(dc, 0, branch_offset(s));

    set_disas_label(dc, not_taken);
    s->saved_stack_state = state_before;
    gen_save_stack_state(s);
    gen_goto_tb(dc, 1, curr_insn_len(dc));
}

static void gen_goto(JazelleContext *s)
{
    gen_reload_local0(s);
    gen_goto_tb(&s->arm, 0, branch_offset(s));
}

static void gen_jsr(JazelleContext *s)
{
    gen_stack_reserve(s, 1);
    gen_reload_local0(s);
    gen_pc_plus_diff(&s->arm, stack_push(s), curr_insn_len(&s->arm));
    gen_save_stack_state(s);
    gen_goto_tb(&s->arm, 0, branch_offset(s));
}

static void gen_ret(JazelleContext *s)
{
    TCGv_i32 target = gen_load(s, local_address(s->operands[0]), MO_UL);

    gen_reload_local0(s);
    tcg_gen_mov_i32(cpu_R[15], target);
    tcg_gen_lookup_and_goto_ptr();
    end_tb(s);
}

static void gen_breakpoint(JazelleContext *s)
{
    gen_save_stack_state(s);
    gen_update_pc(&s->arm, 0);
    gen_helper_jazelle_breakpoint(tcg_env);
    end_tb(s);
}

static void gen_fneg(TCGv_i32 result, TCGv_i32 value)
{
    tcg_gen_xori_i32(result, value, 1u << 31);
}

static void gen_opcode(JazelleContext *s, uint8_t opcode)
{
    static const TCGCond CONDITIONS[] = {
        TCG_COND_EQ, TCG_COND_NE, TCG_COND_LT,
        TCG_COND_GE, TCG_COND_GT, TCG_COND_LE,
    };
    int type;

    switch (opcode) {
    case OP_NOP:
        break;
    case OP_ACONST_NULL:
    case OP_FCONST_0:
        gen_push_constant(s, 0);
        break;
    case OP_ICONST_M1 ... OP_ICONST_5:
        gen_push_constant(s, opcode - OP_ICONST_M1 - 1);
        break;
    case OP_LCONST_0 ... OP_LCONST_1:
        gen_push_constant(s, opcode - OP_LCONST_0);
        gen_push_constant(s, 0);
        break;
    case OP_FCONST_1:
        gen_push_constant(s, 0x3F800000);
        break;
    case OP_FCONST_2:
        gen_push_constant(s, 0x40000000);
        break;
    case OP_DCONST_0:
        gen_push_constant(s, 0);
        gen_push_constant(s, 0);
        break;
    case OP_BIPUSH:
        gen_push_constant(s, (int8_t) s->operands[0]);
        break;
    case OP_SIPUSH:
        gen_push_constant(s, (int16_t) lduw_be_p(s->operands));
        break;
    case OP_ILOAD ... OP_ALOAD:
        if (is_long_type(opcode - OP_ILOAD)) {
            gen_push_long(s, local_address(s->operands[0]));
        } else {
            gen_load_local(s, s->operands[0]);
        }
        break;
    case OP_ILOAD_0 ... OP_ALOAD_3:
        type = (opcode - OP_ILOAD_0) / 4;
        if (is_long_type(type)) {
            gen_push_long(s, local_address((opcode - OP_ILOAD_0) % 4));
        } else if ((opcode - OP_ILOAD_0) % 4 == 0) {
            gen_push_local0(s);
        } else {
            gen_load_local(s, (opcode - OP_ILOAD_0) % 4);
        }
        break;
    case OP_ISTORE ... OP_ASTORE:
        if (is_long_type(opcode - OP_ISTORE)) {
            gen_store_long_local(s, s->operands[0]);
        } else {
            gen_store_local(s, s->operands[0]);
        }
        break;
    case OP_ISTORE_0 ... OP_ASTORE_3:
        type = (opcode - OP_ISTORE_0) / 4;
        if (is_long_type(type)) {
            gen_store_long_local(s, (opcode - OP_ISTORE_0) % 4);
        } else {
            gen_store_local(s, (opcode - OP_ISTORE_0) % 4);
        }
        break;
    case OP_IALOAD:
    case OP_FALOAD:
    case OP_AALOAD:
        gen_array_load(s, MO_UL);
        break;
    case OP_LALOAD:
    case OP_DALOAD:
        gen_array_load_long(s);
        break;
    case OP_BALOAD:
        gen_array_load(s, MO_SB);
        break;
    case OP_CALOAD:
        gen_array_load(s, MO_UW);
        break;
    case OP_SALOAD:
        gen_array_load(s, MO_SW);
        break;
    case OP_IASTORE:
    case OP_FASTORE:
        gen_array_store(s, MO_UL);
        break;
    case OP_LASTORE:
    case OP_DASTORE:
        gen_array_store_long(s);
        break;
    case OP_BASTORE:
        gen_array_store(s, MO_UB);
        break;
    case OP_CASTORE:
    case OP_SASTORE:
        gen_array_store(s, MO_UW);
        break;
    case OP_POP:
        gen_pop(s, 1);
        break;
    case OP_POP2:
        gen_pop(s, 2);
        break;
    case OP_DUP:
        gen_dup(s, 1);
        break;
    case OP_DUP_X1:
        gen_dup_below(s, 1, 1);
        break;
    case OP_DUP_X2:
        gen_dup_below(s, 1, 2);
        break;
    case OP_DUP2:
        gen_dup(s, 2);
        break;
    case OP_DUP2_X1:
        gen_dup_below(s, 2, 1);
        break;
    case OP_DUP2_X2:
        gen_dup_below(s, 2, 2);
        break;
    case OP_SWAP:
        gen_swap(s);
        break;
    case OP_IADD:
        gen_binary(s, tcg_gen_add_i32);
        break;
    case OP_LADD:
        gen_ladd(s);
        break;
    case OP_ISUB:
        gen_binary(s, tcg_gen_sub_i32);
        break;
    case OP_LSUB:
        gen_lsub(s);
        break;
    case OP_IMUL:
        gen_binary(s, tcg_gen_mul_i32);
        s->is_top_late = true;
        break;
    case OP_LMUL:
        gen_lmul(s);
        break;
    case OP_INEG:
        gen_unary(s, tcg_gen_neg_i32);
        break;
    case OP_LNEG:
        gen_lneg(s);
        break;
    case OP_FNEG:
        gen_unary(s, gen_fneg);
        break;
    case OP_ISHL:
        gen_shift(s, tcg_gen_shl_i32);
        break;
    case OP_ISHR:
        gen_shift(s, tcg_gen_sar_i32);
        break;
    case OP_IUSHR:
        gen_shift(s, tcg_gen_shr_i32);
        break;
    case OP_IAND:
        gen_binary(s, tcg_gen_and_i32);
        break;
    case OP_LAND:
        gen_long_logic(s, tcg_gen_and_i32);
        break;
    case OP_IOR:
        gen_binary(s, tcg_gen_or_i32);
        break;
    case OP_LOR:
        gen_long_logic(s, tcg_gen_or_i32);
        break;
    case OP_IXOR:
        gen_binary(s, tcg_gen_xor_i32);
        break;
    case OP_LXOR:
        gen_long_logic(s, tcg_gen_xor_i32);
        break;
    case OP_IINC:
        gen_iinc(s);
        break;
    case OP_I2L:
        gen_i2l(s);
        break;
    case OP_L2I:
        gen_stack_fill(s, 2);
        stack_drop(s, 1);
        break;
    case OP_I2B:
        gen_unary(s, tcg_gen_ext8s_i32);
        break;
    case OP_I2C:
        gen_unary(s, tcg_gen_ext16u_i32);
        break;
    case OP_I2S:
        gen_unary(s, tcg_gen_ext16s_i32);
        break;
    case OP_LCMP:
        gen_lcmp(s);
        break;
    case OP_IFEQ ... OP_IFLE:
        gen_conditional_branch(s, CONDITIONS[opcode - OP_IFEQ], 1);
        break;
    case OP_IF_ICMPEQ ... OP_IF_ICMPLE:
        gen_conditional_branch(s, CONDITIONS[opcode - OP_IF_ICMPEQ], 2);
        break;
    case OP_IF_ACMPEQ:
        gen_conditional_branch(s, TCG_COND_EQ, 2);
        break;
    case OP_IF_ACMPNE:
        gen_conditional_branch(s, TCG_COND_NE, 2);
        break;
    case OP_GOTO:
        gen_goto(s);
        break;
    case OP_JSR:
        gen_jsr(s);
        break;
    case OP_RET:
        gen_ret(s);
        break;
    case OP_ARRAYLENGTH:
        gen_arraylength(s);
        break;
    case OP_IFNULL:
        gen_conditional_branch(s, TCG_COND_EQ, 1);
        break;
    case OP_IFNONNULL:
        gen_conditional_branch(s, TCG_COND_NE, 1);
        break;
    default:
        g_assert_not_reached();
    }
}

static bool is_array_opcode(uint8_t opcode)
{
    return (opcode >= OP_IALOAD && opcode <= OP_SALOAD) ||
           (opcode >= OP_IASTORE && opcode <= OP_SASTORE) ||
           opcode == OP_ARRAYLENGTH;
}

/* Array accesses read their operands late; the others wait for a loaded top. */
static bool uses_stack_top_early(uint8_t opcode)
{
    switch (opcode) {
    case OP_NOP ... OP_ALOAD_3:
    case OP_IALOAD ... OP_SALOAD:
    case OP_IASTORE ... OP_SASTORE:
    case OP_IINC:
    case OP_GOTO ... OP_RET:
        return false;
    default:
        return true;
    }
}

static bool uses_operand_early(uint8_t opcode, JazelleOperation operation)
{
    switch (operation) {
    case JAZELLE_LDC:
    case JAZELLE_LDC_W:
    case JAZELLE_LDC2_W:
    case JAZELLE_GETSTATIC:
        return false;
    default:
        return uses_stack_top_early(opcode);
    }
}

/* The next code line takes longer to come after a bytecode that waited. */
static void count_line_cycles(JazelleContext *s, uint32_t length)
{
    if ((s->arm.pc_curr & (CODE_LINE_SIZE - 1)) + length >= CODE_LINE_SIZE) {
        count_cycles(s, s->has_waited ? 2 : 1);
    }
}

static void count_fetch_cycles(JazelleContext *s, uint32_t length)
{
    uint32_t pc = s->arm.pc_curr;
    bool crosses_word = (pc & 3) + length > 4;

    if (crosses_word && s->is_fetch_late) {
        count_cycles(s, 1);
    }
    s->is_fetch_late = crosses_word;
}

static void jazelle_tr_init_disas_context(DisasContextBase *dcbase,
                                          CPUState *cs)
{
    JazelleContext *s = container_of(dcbase, JazelleContext, arm.base);
    int max_insns = dcbase->max_insns;

    arm_tr_init_disas_context(dcbase, cs);
    dcbase->max_insns = max_insns;

    CPUARMTBFlags tb_flags = arm_tbflags_from_tb(dcbase->tb);
    uint32_t state = EX_TBFLAG_A32(tb_flags, JAZELLE_STACK);

    s->config = &s->arm.env->jazelle_tb_config;
    s->saved_stack_state = state;
    s->stack_count = MIN(FIELD_EX32(state, JAZELLE_STACK, COUNT),
                         STACK_REGISTERS);
    s->stack_top = FIELD_EX32(state, JAZELLE_STACK, TOP);
    s->is_fetch_late = true;
}

static void jazelle_tr_tb_start(DisasContextBase *_dcbase, CPUState *_cs)
{
}

static void jazelle_tr_insn_start(DisasContextBase *dcbase, CPUState *_cs)
{
    uint32_t pc = dcbase->pc_next;

    if (tb_cflags(dcbase->tb) & CF_PCREL) {
        pc &= ~TARGET_PAGE_MASK;
    }
    tcg_gen_insn_start(pc, 0, 0);
}

static uint32_t opcode_length(JazelleContext *s, uint8_t opcode)
{
    switch (configured_operation(s, opcode)) {
    case JAZELLE_OPERATIONS_COUNT:
        return MAX(opcode_info[opcode].length, 1);
    case JAZELLE_LDC:
        return 2;
    default:
        return MAX_LENGTH;
    }
}

static bool is_same_page(DisasContextBase *dcbase, uint32_t address)
{
    return ((dcbase->pc_first ^ address) & TARGET_PAGE_MASK) == 0;
}

/*
 * A bytecode that continues on the next page needs a TB of its own: an abort
 * of the fetch must find it at the PC.
 */
static bool next_opcode_fits_in_page(JazelleContext *s)
{
    DisasContextBase *dcbase = &s->arm.base;
    uint32_t pc = dcbase->pc_next;

    if (!is_same_page(dcbase, pc)) {
        return false;
    }
    if (is_same_page(dcbase, pc + MAX_LENGTH - 1)) {
        return true;
    }
    uint8_t opcode = translator_ldub(s->arm.env, dcbase, pc);

    return is_same_page(dcbase, pc + opcode_length(s, opcode) - 1);
}

static void jazelle_tr_translate_insn(DisasContextBase *dcbase, CPUState *_cs)
{
    JazelleContext *s = container_of(dcbase, JazelleContext, arm.base);
    CPUARMState *env = s->arm.env;
    uint32_t pc = dcbase->pc_next;

    s->arm.pc_curr = pc;
    if (s->arm.thumb) {
        /* CPSR.J and CPSR.T are both set. */
        dcbase->pc_next = pc + 1;
        gen_exception_insn(&s->arm, 0, EXCP_UDEF, syn_uncategorized());
        return;
    }

    uint8_t opcode = translator_ldub(env, dcbase, pc);
    JazelleOperation operation = configured_operation(s, opcode);
    uint32_t length = opcode_length(s, opcode);

    assert(length <= 1 + ARRAY_SIZE(s->operands));
    for (uint32_t i = 1; i < length; i++) {
        s->operands[i - 1] = translator_ldub(env, dcbase, pc + i);
    }
    dcbase->pc_next = pc + length;

    count_fetch_cycles(s, length);
    s->has_waited = s->is_top_late && uses_operand_early(opcode, operation);
    if (s->has_waited) {
        count_cycles(s, 1);
    }
    s->is_top_late = false;

    if (opcode == OP_BREAKPOINT) {
        gen_breakpoint(s);
    } else if (operation != JAZELLE_OPERATIONS_COUNT) {
        count_cycles(s, operation_cycles[operation] - 1);
        gen_operation(s, operation);
    } else if (!opcode_info[opcode].length ||
               (is_array_opcode(opcode) && !arrays_in_hardware(s))) {
        gen_opcode_handler(s, opcode);
    } else {
        count_cycles(s, opcode_info[opcode].cycles - 1);
        gen_opcode(s, opcode);
    }
    count_line_cycles(s, length);

    if (dcbase->is_jmp == DISAS_NEXT && !next_opcode_fits_in_page(s)) {
        dcbase->is_jmp = DISAS_TOO_MANY;
    }
}

static void jazelle_tr_tb_stop(DisasContextBase *dcbase, CPUState *_cs)
{
    JazelleContext *s = container_of(dcbase, JazelleContext, arm.base);

    if (dcbase->is_jmp == DISAS_TOO_MANY) {
        gen_save_stack_state(s);
        gen_goto_tb(&s->arm, 0, curr_insn_len(&s->arm));
    }
    gen_exits(s);
}

static const TranslatorOps jazelle_translator_ops = {
    .init_disas_context = jazelle_tr_init_disas_context,
    .tb_start = jazelle_tr_tb_start,
    .insn_start = jazelle_tr_insn_start,
    .translate_insn = jazelle_tr_translate_insn,
    .tb_stop = jazelle_tr_tb_stop,
};

void arm_translate_jazelle(CPUState *cs, TranslationBlock *tb, int *max_insns,
                           vaddr pc, void *host_pc)
{
    JazelleContext s = { };

    translator_loop(cs, tb, max_insns, pc, host_pc, &jazelle_translator_ops,
                    &s.arm.base, TCG_TYPE_VA);
}
