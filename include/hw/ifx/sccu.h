/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"
#include "hw/ifx/mod.h"

struct IfxSccu;

enum IfxSccuWakeup {
    IFX_SCCU_WAKEUP_RTC,
    IFX_SCCU_WAKEUP_KPD,
    IFX_SCCU_WAKEUP_EXT,
    IFX_SCCU_WAKEUP_ICU,
    IFX_SCCU_WAKEUP_COUNT,
};

uint32_t ifx_sccu_clc_get(struct IfxSccu *p);
void ifx_sccu_clc_set(struct IfxSccu *p, uint32_t value);
void ifx_sccu_clc_guard_scu(
    struct IfxSccu *p,
    DebugChannel *dbg,
    MemoryRegion *scu_mmio,
    uint64_t clc_offset
);
