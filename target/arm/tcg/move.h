/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_ARM_MOVE_H
#define TARGET_ARM_MOVE_H

/* ARM MOVE Coprocessor, ARM DDI 0235C; it is CP8 */
#define MOVE_COPROCESSOR            0x00000800
#define MOVE_COPROCESSOR_MASK       0x00000F00

typedef struct DisasContext DisasContext;

/* MCR and MRC, also with the condition field 1111 */
static inline bool arm_is_move_transfer(uint32_t insn)
{
    return (insn & (0x0F000010 | MOVE_COPROCESSOR_MASK)) ==
           (0x0E000010 | MOVE_COPROCESSOR);
}

/* LDC, also with the condition field 1111; MRRC has the bits P, U and W 0 */
static inline bool arm_is_move_load(uint32_t insn)
{
    return (insn & (0x0E100000 | MOVE_COPROCESSOR_MASK)) ==
           (0x0C100000 | MOVE_COPROCESSOR) && (insn & 0x01A00000);
}

/* Translates an instruction of the MOVE; returns false for any other one */
bool arm_translate_move(DisasContext *s, uint32_t insn);

#endif
