#pragma once
#include "qemu/osdep.h"
#include "hw/ifx/mod.h"

struct pmb887x_sccu_t;

enum pmb887x_sccu_wakeup {
    PMB887X_SCCU_WAKEUP_RTC,
    PMB887X_SCCU_WAKEUP_KPD,
    PMB887X_SCCU_WAKEUP_EXT,
    PMB887X_SCCU_WAKEUP_ICU,
    PMB887X_SCCU_WAKEUP_COUNT,
};

uint32_t pmb887x_sccu_clc_get(struct pmb887x_sccu_t *p);
void pmb887x_sccu_clc_set(struct pmb887x_sccu_t *p, uint32_t value);
void pmb887x_sccu_clc_guard_scu(
    struct pmb887x_sccu_t *p,
    DebugChannel *dbg,
    MemoryRegion *scu_mmio,
    uint64_t clc_offset
);
