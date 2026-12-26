/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"

typedef struct Msm6250Chip Msm6250Chip;
typedef struct Msm6250ChipSram Msm6250ChipSram;

struct Msm6250ChipSram {
    uint32_t base;
    uint32_t size;
};

struct Msm6250Chip {
    const Msm6250ChipSram *sram;
    size_t sram_count;
};

extern const Msm6250Chip msm6250_chip;
