/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_TEAK_DECODE_H
#define TARGET_TEAK_DECODE_H

typedef struct TeakInsn TeakInsn;

typedef enum TeakAccumulatorTest TeakAccumulatorTest;
typedef enum TeakAlbOperation TeakAlbOperation;
typedef enum TeakAluOperation TeakAluOperation;
typedef enum TeakCondition TeakCondition;
typedef enum TeakExponentSource TeakExponentSource;
typedef enum TeakMinmaxOperation TeakMinmaxOperation;
typedef enum TeakModaOperation TeakModaOperation;
typedef enum TeakMultiplyOperation TeakMultiplyOperation;
typedef enum TeakOpcode TeakOpcode;
typedef enum TeakSpecialRegister TeakSpecialRegister;
typedef enum TeakStep TeakStep;
typedef enum TeakSwapOperation TeakSwapOperation;

typedef uint16_t teak_read_fn(void *opaque, uint32_t address);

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

bool teak_decode(
    teak_read_fn *read,
    void *opaque,
    uint16_t address,
    uint16_t expansion_address,
    TeakInsn *instruction
);

#endif
