/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_CORE_H
#define HW_IFX_DSP_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TEAK_BLOCK_REPEAT_LEVELS    4
#define TEAK_BLOCK_REPEAT_COUNTER_MASK  7U
#define TEAK_PROGRAM_ADDRESS_MASK   UINT16_MAX
#define TEAK_MODULO_REGISTERS   6
#define TEAK_MODULO_STEP_MODES  3
#define TEAK_DATA_ADDRESS_SPACE_WORDS   0x10000U
#define TEAK_DATA_PAGE_SHIFT    8
#define TEAK_DATA_PAGE_WORDS    (1U << TEAK_DATA_PAGE_SHIFT)
#define TEAK_DATA_PAGE_COUNT    (TEAK_DATA_ADDRESS_SPACE_WORDS / TEAK_DATA_PAGE_WORDS)
#define TEAK_DATA_SPACES    3

typedef struct TeakTcgCore TeakTcgCore;
typedef struct TeakDataMap TeakDataMap;
typedef struct TeakInsn TeakInsn;
typedef struct TeakMemory TeakMemory;
typedef struct TeakMemorySpace TeakMemorySpace;
typedef struct TeakState TeakState;
typedef struct TeakModuloStep TeakModuloStep;

typedef enum TeakAccumulatorTest TeakAccumulatorTest;
typedef enum TeakAlbOperation TeakAlbOperation;
typedef enum TeakAluOperation TeakAluOperation;
typedef enum TeakCondition TeakCondition;
typedef enum TeakDataSpace TeakDataSpace;
typedef enum TeakExit TeakExit;
typedef enum TeakExponentSource TeakExponentSource;
typedef enum TeakMinmaxOperation TeakMinmaxOperation;
typedef enum TeakModaOperation TeakModaOperation;
typedef enum TeakMultiplyOperation TeakMultiplyOperation;
typedef enum TeakOpcode TeakOpcode;
typedef enum TeakSpecialRegister TeakSpecialRegister;
typedef enum TeakStep TeakStep;
typedef enum TeakSwapOperation TeakSwapOperation;
typedef enum TeakTranslationError TeakTranslationError;

typedef uint16_t teak_read_fn(void *opaque, uint32_t address);
typedef void teak_write_fn(void *opaque, uint32_t address, uint16_t value);
typedef bool teak_should_invalidate_fn(void *opaque, uint32_t address);
typedef void teak_advance_cycles_fn(void *opaque, size_t cycles);

enum TeakExit {
    TEAK_EXIT_NONE,
    TEAK_EXIT_BRANCH,
    TEAK_EXIT_INTERRUPT,
    TEAK_EXIT_HALT,
};

enum TeakDataSpace {
    TEAK_DATA_SPACE_ALL,
    TEAK_DATA_SPACE_XZ,
    TEAK_DATA_SPACE_Y,
};

enum TeakTranslationError {
    TEAK_TRANSLATION_ERROR_NONE,
    TEAK_TRANSLATION_ERROR_DECODE,
    TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_BODY,
    TEAK_TRANSLATION_ERROR_REPEAT,
    TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_SETUP,
    TEAK_TRANSLATION_ERROR_DELAY_SLOT,
    TEAK_TRANSLATION_ERROR_COMPILE,
    TEAK_TRANSLATION_ERROR_EXECUTION,
    TEAK_TRANSLATION_ERROR_RETRY,
};

enum TeakOpcode {
    TEAK_OP_UNDEFINED,
    TEAK_OP_NOP,
    TEAK_OP_EINT,
    TEAK_OP_DINT,
    TEAK_OP_TRAP,
    TEAK_OP_LOAD_PAGE,
    TEAK_OP_LOAD_STEPI,
    TEAK_OP_LOAD_STEPJ,
    TEAK_OP_LOAD_MODI,
    TEAK_OP_LOAD_MODJ,
    TEAK_OP_LOAD_PRODUCT_SHIFT,
    TEAK_OP_SHIFT_CONDITIONAL,
    TEAK_OP_SHIFT_IMMEDIATE,
    TEAK_OP_MULTIPLY_IMMEDIATE,
    TEAK_OP_MULTIPLY_DATA_IMM8,
    TEAK_OP_MULTIPLY_DUAL_RN,
    TEAK_OP_MULTIPLY_RN_IMMEDIATE,
    TEAK_OP_MULTIPLY_REGISTER,
    TEAK_OP_MULTIPLY_RN_STEP,
    TEAK_OP_MODIFY_RN,
    TEAK_OP_MOV_IMM_REGISTER,
    TEAK_OP_MOV_IMM_B_ACCUMULATOR,
    TEAK_OP_MOV_SHORT_REGISTER,
    TEAK_OP_MOV_REGISTER_REGISTER,
    TEAK_OP_MOV_REGISTER_B_ACCUMULATOR,
    TEAK_OP_MOV_ACCUMULATOR_ACCUMULATOR,
    TEAK_OP_MOV_ACCUMULATOR_LOW_SPECIAL,
    TEAK_OP_MOV_SPECIAL_ACCUMULATOR,
    TEAK_OP_MOV_MIXP_REGISTER,
    TEAK_OP_MOV_REGISTER_MIXP,
    TEAK_OP_MOV_REGISTER_ICR,
    TEAK_OP_MOV_DATA_IMM8_REGISTER,
    TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR,
    TEAK_OP_MOV_DATA_IMM8_ACCUMULATOR_HIGH_EU,
    TEAK_OP_MOV_REGISTER_DATA_IMM8,
    TEAK_OP_MOV_DATA_R7_OFFSET7_ACCUMULATOR,
    TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET7,
    TEAK_OP_MOV_DATA_R7_OFFSET16_ACCUMULATOR,
    TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_R7_OFFSET16,
    TEAK_OP_MOV_DATA_RN_STEP_REGISTER,
    TEAK_OP_MOV_REGISTER_DATA_RN_STEP,
    TEAK_OP_MOV_DATA_RN_STEP_B_ACCUMULATOR,
    TEAK_OP_MOV_STACK_REGISTER,
    TEAK_OP_MOV_IMM_ICR,
    TEAK_OP_MOV_IMM8_ACCUMULATOR_LOW,
    TEAK_OP_MOV_DATA_IMM16_ACCUMULATOR,
    TEAK_OP_MOV_ACCUMULATOR_LOW_DATA_IMM16,
    TEAK_OP_MOVP_ACCUMULATOR_LOW_REGISTER,
    TEAK_OP_MOVP_RN_RN,
    TEAK_OP_MOVD_RN_RN,
    TEAK_OP_MOVS_REGISTER,
    TEAK_OP_MOVS_RN_STEP,
    TEAK_OP_MOVS_DATA_IMM8,
    TEAK_OP_MOVSI_REGISTER,
    TEAK_OP_MOVR_REGISTER,
    TEAK_OP_MOVR_RN_STEP,
    TEAK_OP_MOVR_RN_HIGH,
    TEAK_OP_MOVR_B_ACCUMULATOR,
    TEAK_OP_ALB_DATA_IMM8,
    TEAK_OP_ALB_RN_STEP,
    TEAK_OP_ALB_REGISTER,
    TEAK_OP_ALU_IMMEDIATE_ACCUMULATOR,
    TEAK_OP_ALU_DATA_IMM8_ACCUMULATOR,
    TEAK_OP_ALU_DATA_IMM16_ACCUMULATOR,
    TEAK_OP_ALU_R7_OFFSET7_ACCUMULATOR,
    TEAK_OP_ALU_R7_OFFSET16_ACCUMULATOR,
    TEAK_OP_ALU_RN_STEP_ACCUMULATOR,
    TEAK_OP_ALU_REGISTER_ACCUMULATOR,
    TEAK_OP_TEST_ACCUMULATOR_DATA_IMM8,
    TEAK_OP_MODA4_ACCUMULATOR,
    TEAK_OP_MODB3_ACCUMULATOR,
    TEAK_OP_LIMIT_ACCUMULATOR,
    TEAK_OP_EXPONENT,
    TEAK_OP_NORMALIZE,
    TEAK_OP_SWAP_ACCUMULATORS,
    TEAK_OP_BANK_EXCHANGE,
    TEAK_OP_DIVISION_STEP,
    TEAK_OP_MINIMUM_MAXIMUM,
    TEAK_OP_BLOCK_REPEAT_IMMEDIATE,
    TEAK_OP_BLOCK_REPEAT_REGISTER,
    TEAK_OP_BREAK,
    TEAK_OP_BRANCH_ABSOLUTE,
    TEAK_OP_BRANCH_RELATIVE,
    TEAK_OP_CALL_ABSOLUTE,
    TEAK_OP_CALL_ACCUMULATOR,
    TEAK_OP_CALL_RELATIVE,
    TEAK_OP_PUSH_IMMEDIATE,
    TEAK_OP_PUSH_REGISTER,
    TEAK_OP_POP_REGISTER,
    TEAK_OP_REPEAT_IMMEDIATE,
    TEAK_OP_REPEAT_REGISTER,
    TEAK_OP_RETURN,
    TEAK_OP_RETURN_INTERRUPT,
    TEAK_OP_RETURN_STACK,
    TEAK_OP_DELAYED_RETURN,
    TEAK_OP_DELAYED_RETURN_INTERRUPT,
    TEAK_OP_CONTEXT_STORE,
    TEAK_OP_CONTEXT_RESTORE,
    TEAK_OP_TSTB_IMM8,
    TEAK_OP_TSTB_RN_STEP,
    TEAK_OP_TSTB_REGISTER,
};

enum TeakAccumulatorTest {
    TEAK_ACCUMULATOR_TST0,
    TEAK_ACCUMULATOR_TST1,
};

enum TeakAluOperation {
    TEAK_ALU_OR = 0x0,
    TEAK_ALU_AND = 0x1,
    TEAK_ALU_XOR = 0x2,
    TEAK_ALU_ADD = 0x3,
    TEAK_ALU_TST0 = 0x4,
    TEAK_ALU_TST1 = 0x5,
    TEAK_ALU_CMP = 0x6,
    TEAK_ALU_SUB = 0x7,
    TEAK_ALU_MSU = 0x8,
    TEAK_ALU_ADDH = 0x9,
    TEAK_ALU_ADDL = 0xA,
    TEAK_ALU_SUBH = 0xB,
    TEAK_ALU_SUBL = 0xC,
    TEAK_ALU_SQR = 0xD,
    TEAK_ALU_SQRA = 0xE,
    TEAK_ALU_CMPU = 0xF,
};

enum TeakCondition {
    TEAK_COND_TRUE = 0x0,
    TEAK_COND_EQ = 0x1,
    TEAK_COND_NEQ = 0x2,
    TEAK_COND_GT = 0x3,
    TEAK_COND_GE = 0x4,
    TEAK_COND_LT = 0x5,
    TEAK_COND_LE = 0x6,
    TEAK_COND_NN = 0x7,
    TEAK_COND_C = 0x8,
    TEAK_COND_V = 0x9,
    TEAK_COND_E = 0xA,
    TEAK_COND_L = 0xB,
    TEAK_COND_NR = 0xC,
    TEAK_COND_NIU0 = 0xD,
    TEAK_COND_IU0 = 0xE,
    TEAK_COND_IU1 = 0xF,
    TEAK_COND_COUNT = 0x10,
};

enum TeakModaOperation {
    TEAK_MODA_SHR = 0x0,
    TEAK_MODA_SHR4 = 0x1,
    TEAK_MODA_SHL = 0x2,
    TEAK_MODA_SHL4 = 0x3,
    TEAK_MODA_ROR = 0x4,
    TEAK_MODA_ROL = 0x5,
    TEAK_MODA_CLR = 0x6,
    TEAK_MODA_RESERVED = 0x7,
    TEAK_MODA_NOT = 0x8,
    TEAK_MODA_NEG = 0x9,
    TEAK_MODA_RND = 0xA,
    TEAK_MODA_PACR = 0xB,
    TEAK_MODA_CLRR = 0xC,
    TEAK_MODA_INC = 0xD,
    TEAK_MODA_DEC = 0xE,
    TEAK_MODA_COPY = 0xF,
};

enum TeakAlbOperation {
    TEAK_ALB_SET,
    TEAK_ALB_RST,
    TEAK_ALB_CHNG,
    TEAK_ALB_ADDV,
    TEAK_ALB_TST0,
    TEAK_ALB_TST1,
    TEAK_ALB_CMPV,
    TEAK_ALB_SUBV,
};

enum TeakExponentSource {
    TEAK_EXPONENT_REGISTER,
    TEAK_EXPONENT_B_ACCUMULATOR,
    TEAK_EXPONENT_RN_STEP,
};

enum TeakMinmaxOperation {
    TEAK_MINMAX_MAX_GE,
    TEAK_MINMAX_MAX_GT,
    TEAK_MINMAX_MIN_LE,
    TEAK_MINMAX_MIN_LT,
};

enum TeakMultiplyOperation {
    TEAK_MULTIPLY_MPY,
    TEAK_MULTIPLY_MPYSU,
    TEAK_MULTIPLY_MAC,
    TEAK_MULTIPLY_MACUS,
    TEAK_MULTIPLY_MAA,
    TEAK_MULTIPLY_MACUU,
    TEAK_MULTIPLY_MACSU,
    TEAK_MULTIPLY_MAASU,
    TEAK_MULTIPLY_MSU,
};

enum TeakStep {
    TEAK_STEP_ZERO,
    TEAK_STEP_INCREASE,
    TEAK_STEP_DECREASE,
    TEAK_STEP_PLUS_STEP,
};

enum TeakSpecialRegister {
    TEAK_SPECIAL_REPC,
    TEAK_SPECIAL_DVM,
    TEAK_SPECIAL_ICR,
    TEAK_SPECIAL_X0,
    TEAK_SPECIAL_MIXP,
};

enum TeakSwapOperation {
    TEAK_SWAP_A0_B0,
    TEAK_SWAP_A0_B1,
    TEAK_SWAP_A1_B0,
    TEAK_SWAP_A1_B1,
    TEAK_SWAP_A0_B0_A1_B1,
    TEAK_SWAP_A0_B1_A1_B0,
    TEAK_SWAP_A0_TO_B0_TO_A1,
    TEAK_SWAP_A0_TO_B1_TO_A1,
    TEAK_SWAP_A1_TO_B0_TO_A0,
    TEAK_SWAP_A1_TO_B1_TO_A0,
    TEAK_SWAP_B0_TO_A0_TO_B1,
    TEAK_SWAP_B0_TO_A1_TO_B1,
    TEAK_SWAP_B1_TO_A0_TO_B0,
    TEAK_SWAP_B1_TO_A1_TO_B0,
    TEAK_SWAP_OPERATION_COUNT,
};

struct TeakMemorySpace {
    void *opaque;
    teak_read_fn *read;
    teak_write_fn *write;
    teak_should_invalidate_fn *should_invalidate;
};

struct TeakMemory {
    TeakMemorySpace program;
    TeakMemorySpace data;
    TeakMemorySpace external;
    void *cycle_opaque;
    teak_advance_cycles_fn *advance_cycles;
    uint32_t cycle_sensitive_base;
    uint32_t cycle_sensitive_size;
    uint32_t wait_state_base;
    uint32_t wait_state_size;
    uint32_t wait_state_cycles;
    uint16_t y_space_base;
};

struct TeakInsn {
    TeakOpcode opcode;
    uint32_t address;
    uint16_t word;
    uint16_t expansion;
    uint16_t immediate;
    int16_t memory_offset;
    uint32_t branch_target;
    uint64_t alu_operand;
    uint8_t words;
    uint8_t register_code;
    uint8_t destination_register_code;
    uint8_t address_register;
    uint8_t y_address_register;
    uint8_t accumulator_index;
    uint8_t source_accumulator;
    uint8_t destination_accumulator;
    uint8_t memory_address;
    uint8_t bit_index;
    TeakAccumulatorTest accumulator_test;
    TeakAluOperation alu_operation;
    TeakModaOperation moda_operation;
    TeakExponentSource exponent_source;
    TeakMinmaxOperation minmax_operation;
    bool write_accumulator;
    bool memory_source;
    TeakAlbOperation alb_operation;
    TeakMultiplyOperation multiply_operation;
    TeakCondition condition;
    TeakStep step;
    TeakStep y_step;
    TeakSwapOperation swap_operation;
    TeakSpecialRegister special_register;
    int8_t shift;
    bool disable_modulo;
    bool context_switch;
};

struct TeakModuloStep {
    uint32_t mask;
    uint32_t boundary;
    uint32_t wrap_target;
};

struct TeakState {
    uint64_t a[2];
    uint64_t b[2];
    uint32_t p[2];
    uint32_t pc;
    uint32_t trace_pc;
    uint32_t pending_interrupts;
    uint32_t interrupt_lines;
    uint32_t interrupt_request;
    uint32_t exit_request;
    uint32_t block_repeat_start[TEAK_BLOCK_REPEAT_LEVELS];
    uint32_t block_repeat_end[TEAK_BLOCK_REPEAT_LEVELS];
    /* PMB887X-WEB FIX (dsp bank loops): the program bank each level was set up in */
    uint32_t block_repeat_bank[TEAK_BLOCK_REPEAT_LEVELS];
    uint32_t suspended_repeat_pc;
    TeakExit exit_reason;
    uint16_t r[8];
    uint16_t x[2];
    uint16_t y[2];
    uint16_t sp;
    uint16_t repc;
    uint16_t suspended_repc;
    uint16_t shift_value;
    uint16_t mixp;
    uint16_t dvm;
    uint16_t block_repeat_lc[TEAK_BLOCK_REPEAT_LEVELS];
    uint16_t modi;
    uint16_t modj;
    uint16_t r0b;
    uint16_t r1b;
    uint16_t r4b;
    uint16_t modib;
    TeakModuloStep modulo_steps[TEAK_MODULO_REGISTERS][TEAK_MODULO_STEP_MODES];
    uint16_t shadow_st0;
    uint16_t shadow_st1;
    uint16_t shadow_st2;
    uint16_t extension[4];
    uint8_t fz;
    uint8_t fm;
    uint8_t fn;
    uint8_t fv;
    uint8_t fe;
    uint8_t fc0;
    uint8_t fc1;
    uint8_t flm;
    uint8_t fvl;
    uint8_t fr;
    uint8_t ie;
    uint8_t sat;
    uint8_t sata;
    uint8_t s;
    uint8_t page;
    uint8_t alternate_page;
    uint8_t product_shift;
    uint8_t product_extension[2];
    uint8_t interrupt_mask;
    uint8_t interrupt_context;
    uint8_t maskable_interrupt_active;
    uint8_t nonmaskable_context;
    uint8_t stepi;
    uint8_t stepj;
    uint8_t stepib;
    uint8_t modulo_enable;
    uint8_t cpc;
    uint8_t repeat_active;
    uint8_t repeat_suspended;
    uint8_t lp;
    uint8_t bcn;
    uint8_t block_repeat_end_reached;
    uint8_t block_repeat_break_pending;
    uint8_t fetch_split_pending;
    uint32_t fetch_split_target;
    uint8_t iu[2];
    uint8_t ou[2];
    uint8_t idle;
    uint8_t halted;
    uint8_t trap_active;
    uint8_t nmi_active;
};

struct TeakDataMap {
    const uint16_t *read_pages[TEAK_DATA_SPACES][TEAK_DATA_PAGE_COUNT];
    uint16_t *write_pages[TEAK_DATA_PAGE_COUNT];
};

struct TeakTcgCore {
    TeakState state;
    TeakMemory memory;
    uint64_t cache_id;
    uint32_t program_context;
    /* PMB887X-WEB FIX (dsp bank loops): the mapped program bank, and where the banked window starts */
    uint32_t program_bank;
    uint32_t program_bank_base;
    uint32_t last_block_cycles;
    uint32_t translation_error_address;
    TeakTranslationError translation_error;
    uint32_t advanced_cycles;
    uint32_t synchronization_cycle;
    uint32_t synchronization_block_start;
    uint32_t synchronization_access;
    uint32_t wait_cycles;
    uint32_t batch_iterations;
    uint32_t batch_block_cycles;
    uint32_t batch_cycles_remaining;
    uint32_t chain_cycle_limit;
    /* Where tcg_execute_cached_slice() stops starting blocks; 0 outside it. */
    uint32_t chain_slice_limit;
    uint32_t repeat_stop_repc;
    uint32_t chain_exit_pc;
    uint64_t cache_fast_hits;
    uint64_t cache_decoded_hits;
    uint64_t cache_compiles;
    uint64_t jit_entries;
    uint64_t chain_links;
    /* the block cache entry the last chain link went to, valid while the
     * cache epoch is still chain_prev_epoch */
    void *chain_prev;
    uint32_t chain_prev_epoch;
    uint64_t chain_interrupts;
    uint64_t chain_exit_stops;
    uint64_t chain_budget_stops;
    uint64_t chain_cache_stops;
    uint64_t fast_runs;
    bool synchronization_valid;
    TeakDataMap data_map;
};

void teak_tcg_init(TeakTcgCore *core, const TeakMemory *memory);
void teak_tcg_reset(TeakTcgCore *core, uint32_t pc);
void teak_update_modulo_steps(TeakState *state);
uint16_t teak_program_read(TeakTcgCore *core, uint32_t address);
void teak_program_write(TeakTcgCore *core, uint32_t address, uint16_t value);
uint16_t teak_data_read(TeakTcgCore *core, uint32_t address);
void teak_data_write(TeakTcgCore *core, uint32_t address, uint16_t value);
void teak_data_map_read(TeakTcgCore *core, uint32_t address, uint32_t words, const uint16_t *host);
void teak_data_map_write(TeakTcgCore *core, uint32_t address, uint32_t words, uint16_t *host);

bool teak_decode(TeakTcgCore *core, uint32_t address, TeakInsn *instruction);
bool teak_decode_with_expansion_address(
    TeakTcgCore *core,
    uint32_t address,
    uint16_t expansion_address,
    TeakInsn *instruction
);

/*
 * BC0-BC2 count bkrep levels modulo 8, but only four levels are stored (TeakLite 4.41, 3.5.1, bkrep <1>). Hardware
 * keeps the level 4 addresses for BC values 5-7 and the level 1 addresses for a wrapped BC value 0, and replaces
 * only the lc of that slot.
 */
static inline uint8_t teak_block_repeat_slot(uint8_t bcn) {
    return bcn == 0 ? 0 : MIN(bcn, TEAK_BLOCK_REPEAT_LEVELS) - 1;
}

#endif
