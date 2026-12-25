/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_PEC_TRANSFER_H
#define HW_IFX16_PEC_TRANSFER_H

/* One data move of a PEC channel. The pointer pair lies in the internal RAM. */
typedef struct PecMove {
    uint32_t pointers;
    uint32_t source_segment;
    uint32_t target_segment;
    bool is_byte;
    bool increments_source;
    bool increments_target;
} PecMove;

/* Returns false without any effect when a word pointer is odd. */
bool pec_execute_move(const PecMove *move);

#endif
