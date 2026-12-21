/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "chip.h"

const uint8_t *pmb887x_brom_find(const Pmb887xChip *chip, uint32_t revision, size_t *size);
