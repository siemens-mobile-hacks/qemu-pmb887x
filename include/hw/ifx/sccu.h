/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"
#include "hw/ifx/mod.h"

struct IfxSccu;

uint32_t ifx_sccu_clc_get(struct IfxSccu *p);
void ifx_sccu_clc_set(struct IfxSccu *p, uint32_t value);
void ifx_sccu_clc_guard_scu(
    struct IfxSccu *p,
    DebugChannel *dbg,
    MemoryRegion *scu_mmio,
    uint64_t clc_offset
);
