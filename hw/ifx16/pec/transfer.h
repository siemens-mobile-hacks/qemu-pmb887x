/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_PEC_TRANSFER_H
#define HW_IFX16_PEC_TRANSFER_H

#include "cpu.h"

/* One data move of a PEC channel. The pointer pair lies in the internal RAM. */
typedef struct PecMove {
    uint32_t pointers;
    uint32_t source_segment;
    uint32_t target_segment;
    bool is_byte;
    bool increments_source;
    bool increments_target;
} PecMove;

/* Returns false without any effect when the core cancels a word transfer with an odd pointer. */
bool pec_execute_move(const C166CPU *cpu, const PecMove *move, bool *is_misaligned);

#endif
