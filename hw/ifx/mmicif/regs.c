#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mmicif_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue mmicif_mmicif_transfer_config_mode_values[] = {
    {"WRITE",   MMICIF_TRANSFER_CONFIG_MODE_WRITE},
    {"READ",    MMICIF_TRANSFER_CONFIG_MODE_READ},
};

static const DebugRegField mmicif_transfer_config_fields[] = {
    {"MODE",    MMICIF_TRANSFER_CONFIG_MODE,    MMICIF_TRANSFER_CONFIG_MODE_SHIFT,  mmicif_mmicif_transfer_config_mode_values,  ARRAY_SIZE(mmicif_mmicif_transfer_config_mode_values)},
};

static const DebugRegField mmicif_irqsm_fields[] = {
    {"EVENT0",  MMICIF_IRQSM_EVENT0,    MMICIF_IRQSM_EVENT0_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_irqss_fields[] = {
    {"EVENT0",  MMICIF_IRQSS_EVENT0,    MMICIF_IRQSS_EVENT0_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_irqsc_fields[] = {
    {"EVENT0",  MMICIF_IRQSC_EVENT0,    MMICIF_IRQSC_EVENT0_SHIFT,  NULL,   0},
};

static const DebugReg mmicif_regs[] = {
    {"CLC",             MMICIF_CLC,             mmicif_clc_fields,              ARRAY_SIZE(mmicif_clc_fields)},
    {"ID",              MMICIF_ID,              mmicif_id_fields,               ARRAY_SIZE(mmicif_id_fields)},
    {"CONFIG",          MMICIF_CONFIG,          NULL,                           0},
    {"UNK2C",           MMICIF_UNK2C,           NULL,                           0},
    {"UNK44",           MMICIF_UNK44,           NULL,                           0},
    {"TRANSFER_CONFIG", MMICIF_TRANSFER_CONFIG, mmicif_transfer_config_fields,  ARRAY_SIZE(mmicif_transfer_config_fields)},
    {"UNK4C",           MMICIF_UNK4C,           NULL,                           0},
    {"UNK50",           MMICIF_UNK50,           NULL,                           0},
    {"UNK54",           MMICIF_UNK54,           NULL,                           0},
    {"IRQSM",           MMICIF_IRQSM,           mmicif_irqsm_fields,            ARRAY_SIZE(mmicif_irqsm_fields)},
    {"IRQSS",           MMICIF_IRQSS,           mmicif_irqss_fields,            ARRAY_SIZE(mmicif_irqss_fields)},
    {"IRQSC",           MMICIF_IRQSC,           mmicif_irqsc_fields,            ARRAY_SIZE(mmicif_irqsc_fields)},
    {"UNK80",           MMICIF_UNK80,           NULL,                           0},
};

static const DebugRegion mmicif_regions[] = {
    {"MMAP",    MMICIF_MMAP_BASE,   0x1000000},
};

const DebugRegs ifx_mmicif_debug_regs = {
    .regs = mmicif_regs,
    .count = ARRAY_SIZE(mmicif_regs),
    .regions = mmicif_regions,
    .regions_count = ARRAY_SIZE(mmicif_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
