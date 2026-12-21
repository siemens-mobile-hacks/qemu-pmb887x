#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mmci_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField mmci_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugReg mmci_regs[] = {
    {"CLC", MMCI_CLC,   mmci_clc_fields,    ARRAY_SIZE(mmci_clc_fields)},
    {"ID",  MMCI_ID,    mmci_id_fields,     ARRAY_SIZE(mmci_id_fields)},
};

static const DebugRegion mmci_regions[] = {
    {"KERNEL",  MMCI_KERNEL_BASE,   0x7000},
};

const DebugRegs ifx_mmci_debug_regs = {
    .regs = mmci_regs,
    .count = ARRAY_SIZE(mmci_regs),
    .regions = mmci_regions,
    .regions_count = ARRAY_SIZE(mmci_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
