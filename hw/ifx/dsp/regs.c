#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField dsp_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField dsp_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField dsp_sem_set_fields[] = {
    {"FLAGS",   DSP_SEM_SET_FLAGS,  DSP_SEM_SET_FLAGS_SHIFT,    NULL,   0},
};

static const DebugRegField dsp_sem_clear_fields[] = {
    {"FLAGS",   DSP_SEM_CLEAR_FLAGS,    DSP_SEM_CLEAR_FLAGS_SHIFT,  NULL,   0},
};

static const DebugRegField dsp_sem_status_fields[] = {
    {"FLAGS",   DSP_SEM_STATUS_FLAGS,   DSP_SEM_STATUS_FLAGS_SHIFT, NULL,   0},
};

static const DebugRegField dsp_com_set_fields[] = {
    {"FLAGS",   DSP_COM_SET_FLAGS,  DSP_COM_SET_FLAGS_SHIFT,    NULL,   0},
};

static const DebugRegField dsp_com_clear_fields[] = {
    {"FLAGS",   DSP_COM_CLEAR_FLAGS,    DSP_COM_CLEAR_FLAGS_SHIFT,  NULL,   0},
};

static const DebugRegField dsp_com_status_fields[] = {
    {"FLAGS",   DSP_COM_STATUS_FLAGS,   DSP_COM_STATUS_FLAGS_SHIFT, NULL,   0},
};

static const DebugReg dsp_regs[] = {
    {"CLC",         DSP_CLC,        dsp_clc_fields,         ARRAY_SIZE(dsp_clc_fields)},
    {"ID",          DSP_ID,         dsp_id_fields,          ARRAY_SIZE(dsp_id_fields)},
    {"SEM_SET",     DSP_SEM_SET,    dsp_sem_set_fields,     ARRAY_SIZE(dsp_sem_set_fields)},
    {"SEM_CLEAR",   DSP_SEM_CLEAR,  dsp_sem_clear_fields,   ARRAY_SIZE(dsp_sem_clear_fields)},
    {"SEM_STATUS",  DSP_SEM_STATUS, dsp_sem_status_fields,  ARRAY_SIZE(dsp_sem_status_fields)},
    {"COM_SET",     DSP_COM_SET,    dsp_com_set_fields,     ARRAY_SIZE(dsp_com_set_fields)},
    {"COM_CLEAR",   DSP_COM_CLEAR,  dsp_com_clear_fields,   ARRAY_SIZE(dsp_com_clear_fields)},
    {"COM_STATUS",  DSP_COM_STATUS, dsp_com_status_fields,  ARRAY_SIZE(dsp_com_status_fields)},
};

static const DebugRegion dsp_regions[] = {
    {"RAM", DSP_RAM_BASE,   0x1800},
};

const DebugRegs ifx_dsp_debug_regs = {
    .regs = dsp_regs,
    .count = ARRAY_SIZE(dsp_regs),
    .regions = dsp_regions,
    .regions_count = ARRAY_SIZE(dsp_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
