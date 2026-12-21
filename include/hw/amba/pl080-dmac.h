/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"

#define TYPE_PL080_DMAC   "pl080-dmac"
OBJECT_DECLARE_SIMPLE_TYPE(Pl080Dmac, PL080_DMAC)

void pl080_dmac_set_sel(Pl080Dmac *p, uint32_t value);
uint32_t pl080_dmac_get_sel(Pl080Dmac *p);
