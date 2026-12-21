#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField stm_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
    {"RMC2",    STM_CLC_RMC2,   STM_CLC_RMC2_SHIFT, NULL,   0},
};

static const DebugRegField stm_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugReg stm_regs[] = {
    {"CLC",     STM_CLC,    stm_clc_fields, ARRAY_SIZE(stm_clc_fields)},
    {"ID",      STM_ID,     stm_id_fields,  ARRAY_SIZE(stm_id_fields)},
    {"TIM0",    STM_TIM0,   NULL,           0},
    {"TIM1",    STM_TIM1,   NULL,           0},
    {"TIM2",    STM_TIM2,   NULL,           0},
    {"TIM3",    STM_TIM3,   NULL,           0},
    {"TIM4",    STM_TIM4,   NULL,           0},
    {"TIM5",    STM_TIM5,   NULL,           0},
    {"TIM6",    STM_TIM6,   NULL,           0},
    {"CAP",     STM_CAP,    NULL,           0},
};

const DebugRegs ifx_stm_debug_regs = {
    .regs = stm_regs,
    .count = ARRAY_SIZE(stm_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
