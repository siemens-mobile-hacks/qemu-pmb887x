#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField afc_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField afc_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField afc_afcval_fields[] = {
    {"AFC",     AFC_AFCVAL_AFC,     AFC_AFCVAL_AFC_SHIFT,   NULL,   0},
    {"ENAFC",   AFC_AFCVAL_ENAFC,   AFC_AFCVAL_ENAFC_SHIFT, NULL,   0},
};

static const DebugReg afc_regs[] = {
    {"CLC",     AFC_CLC,    afc_clc_fields,     ARRAY_SIZE(afc_clc_fields)},
    {"ID",      AFC_ID,     afc_id_fields,      ARRAY_SIZE(afc_id_fields)},
    {"AFCVAL",  AFC_AFCVAL, afc_afcval_fields,  ARRAY_SIZE(afc_afcval_fields)},
};

const DebugRegs ifx_afc_debug_regs = {
    .regs = afc_regs,
    .count = ARRAY_SIZE(afc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
