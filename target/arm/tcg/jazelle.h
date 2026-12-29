/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_ARM_JAZELLE_H
#define TARGET_ARM_JAZELLE_H

#include "cpu.h"
#include "hw/core/registerfields.h"

/* Main configuration and array parameters, see JMCR and JPR in ARM DDI 0433C */
FIELD(JAZELLE_MAIN, ENABLE, 0, 1)
FIELD(JAZELLE_MAIN, STATIC_POINTERS, 26, 1)
FIELD(JAZELLE_MAIN, FIELD_INDEX_16BIT, 27, 1)
FIELD(JAZELLE_MAIN, OBJECT_POINTERS, 28, 1)
FIELD(JAZELLE_MAIN, ARRAY_POINTERS, 29, 1)
FIELD(JAZELLE_MAIN, NO_ARRAYS, 31, 1)

FIELD(JAZELLE_ARRAY, OBJECT_OFFSET, 0, 4)
FIELD(JAZELLE_ARRAY, STATIC_OFFSET, 4, 4)
FIELD(JAZELLE_ARRAY, DATA_OFFSET, 8, 4)
FIELD(JAZELLE_ARRAY, LENGTH_OFFSET, 12, 4)
FIELD(JAZELLE_ARRAY, LENGTH_OFFSET_NEGATIVE, 16, 1)
FIELD(JAZELLE_ARRAY, LENGTH_SHIFT, 17, 5)

FIELD(JAZELLE_OPCODE, OPERATION, 0, 4)
FIELD(JAZELLE_OPCODE, OPCODE, 10, 6)

/* R5: the handler table address and the state of the stack cache in R0-R3 */
FIELD(JAZELLE_R5, STACK, 0, 5)
FIELD(JAZELLE_R5, HANDLERS, 10, 22)
FIELD(JAZELLE_STACK, TOP, 0, 2)
FIELD(JAZELLE_STACK, COUNT, 2, 3)

typedef enum JazelleOperation {
    JAZELLE_GETFIELD,
    JAZELLE_PUTFIELD,
    JAZELLE_GETFIELD2,
    JAZELLE_PUTFIELD2,
    JAZELLE_LDC,
    JAZELLE_LDC_W,
    JAZELLE_LDC2_W,
    JAZELLE_GETSTATIC,
    JAZELLE_PUTSTATIC,
    JAZELLE_OPERATIONS_COUNT,
} JazelleOperation;

/* Handler table offsets; those of the opcodes are opcode * 4 */
typedef enum JazelleHandler {
    JAZELLE_HANDLER_NULL_POINTER = 0x400,
    JAZELLE_HANDLER_ARRAY_BOUNDS = 0x404,
    JAZELLE_HANDLER_DISABLED = 0x40C,
    JAZELLE_HANDLER_INVALID_CONFIGURATION = 0x410,
    JAZELLE_HANDLER_OPERAND_ABORT = 0x414,
} JazelleHandler;

void arm_translate_jazelle(CPUState *cs, TranslationBlock *tb, int *max_insns,
                           vaddr pc, void *host_pc);

/* Continues at the bytecode at the PC after an exception return with CPSR.J */
void arm_jazelle_return(CPUARMState *env);

/* Reports that an operand of the bytecode at the PC cannot be fetched */
G_NORETURN void arm_jazelle_operand_abort(CPUARMState *env);

#endif
