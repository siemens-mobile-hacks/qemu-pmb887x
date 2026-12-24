/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_TEAK_INTERNAL_H
#define TARGET_TEAK_INTERNAL_H

#include "target/teak/decode.h"

#define TEAK_ACCUMULATOR_BITS   36
#define TEAK_ACCUMULATOR_SIGN_BIT   (TEAK_ACCUMULATOR_BITS - 1)
#define TEAK_ACCUMULATOR_HOST_SHIFT (64 - TEAK_ACCUMULATOR_BITS)
#define TEAK_ACCUMULATOR_MASK   UINT64_C(0xFFFFFFFFF)
#define TEAK_ACCUMULATOR_MAX    0x7FFFFFFFFULL
#define TEAK_ACCUMULATOR_SIGN   0x800000000ULL

static inline bool teak_alb_modifies_operand(TeakAlbOperation operation) {
    return operation <= TEAK_ALB_ADDV || operation == TEAK_ALB_SUBV;
}

#endif
