#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField gprscu_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField gprscu_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue gprscu_gprscu_con_direction_values[] = {
    {"UPLINK",      GPRSCU_CON_DIRECTION_UPLINK},
    {"DOWNLINK",    GPRSCU_CON_DIRECTION_DOWNLINK},
};

static const DebugRegValue gprscu_gprscu_con_crc_ctrl_values[] = {
    {"OFF", GPRSCU_CON_CRC_CTRL_OFF},
    {"ON",  GPRSCU_CON_CRC_CTRL_ON},
};

static const DebugRegValue gprscu_gprscu_con_ciph_ctrl_values[] = {
    {"OFF", GPRSCU_CON_CIPH_CTRL_OFF},
    {"ON",  GPRSCU_CON_CIPH_CTRL_ON},
};

static const DebugRegField gprscu_con_fields[] = {
    {"INIT",            GPRSCU_CON_INIT,            GPRSCU_CON_INIT_SHIFT,          NULL,                               0},
    {"DIRECTION",       GPRSCU_CON_DIRECTION,       GPRSCU_CON_DIRECTION_SHIFT,     gprscu_gprscu_con_direction_values, ARRAY_SIZE(gprscu_gprscu_con_direction_values)},
    {"CRC_CTRL",        GPRSCU_CON_CRC_CTRL,        GPRSCU_CON_CRC_CTRL_SHIFT,      gprscu_gprscu_con_crc_ctrl_values,  ARRAY_SIZE(gprscu_gprscu_con_crc_ctrl_values)},
    {"CIPH_CTRL",       GPRSCU_CON_CIPH_CTRL,       GPRSCU_CON_CIPH_CTRL_SHIFT,     gprscu_gprscu_con_ciph_ctrl_values, ARRAY_SIZE(gprscu_gprscu_con_ciph_ctrl_values)},
    {"GEA2",            GPRSCU_CON_GEA2,            GPRSCU_CON_GEA2_SHIFT,          NULL,                               0},
    {"SEGMENT_MODE",    GPRSCU_CON_SEGMENT_MODE,    GPRSCU_CON_SEGMENT_MODE_SHIFT,  NULL,                               0},
    {"SEGMENT_START",   GPRSCU_CON_SEGMENT_START,   GPRSCU_CON_SEGMENT_START_SHIFT, NULL,                               0},
    {"SEGMENT_RESET",   GPRSCU_CON_SEGMENT_RESET,   GPRSCU_CON_SEGMENT_RESET_SHIFT, NULL,                               0},
    {"BUSY",            GPRSCU_CON_BUSY,            GPRSCU_CON_BUSY_SHIFT,          NULL,                               0},
    {"GEA3",            GPRSCU_CON_GEA3,            GPRSCU_CON_GEA3_SHIFT,          NULL,                               0},
};

static const DebugRegField gprscu_data_fields[] = {
    {"VALUE",   GPRSCU_DATA_VALUE,  GPRSCU_DATA_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField gprscu_stat_fields[] = {
    {"OUTPUT_COUNT",    GPRSCU_STAT_OUTPUT_COUNT,       GPRSCU_STAT_OUTPUT_COUNT_SHIFT,     NULL,   0},
    {"INPUT_FREE",      GPRSCU_STAT_INPUT_FREE,         GPRSCU_STAT_INPUT_FREE_SHIFT,       NULL,   0},
    {"OUTPUT_UNDERRUN", GPRSCU_STAT_OUTPUT_UNDERRUN,    GPRSCU_STAT_OUTPUT_UNDERRUN_SHIFT,  NULL,   0},
};

static const DebugRegField gprscu_segment_fields[] = {
    {"LENGTH",      GPRSCU_SEGMENT_LENGTH,      GPRSCU_SEGMENT_LENGTH_SHIFT,    NULL,   0},
    {"CRC_CTRL",    GPRSCU_SEGMENT_CRC_CTRL,    GPRSCU_SEGMENT_CRC_CTRL_SHIFT,  NULL,   0},
    {"CIPH_CTRL",   GPRSCU_SEGMENT_CIPH_CTRL,   GPRSCU_SEGMENT_CIPH_CTRL_SHIFT, NULL,   0},
};

static const DebugRegField gprscu_input_fields[] = {
    {"VALUE",   GPRSCU_INPUT_VALUE, GPRSCU_INPUT_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField gprscu_key_fields[] = {
    {"VALUE",   GPRSCU_KEY_VALUE,   GPRSCU_KEY_VALUE_SHIFT, NULL,   0},
};

static const DebugRegField gprscu_fcs_fields[] = {
    {"VALUE",   GPRSCU_FCS_VALUE,   GPRSCU_FCS_VALUE_SHIFT, NULL,   0},
};

static const DebugRegField gprscu_polynom_fields[] = {
    {"VALUE",   GPRSCU_POLYNOM_VALUE,   GPRSCU_POLYNOM_VALUE_SHIFT, NULL,   0},
};

static const DebugRegField gprscu_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg gprscu_regs[] = {
    {"CLC",     GPRSCU_CLC,     gprscu_clc_fields,      ARRAY_SIZE(gprscu_clc_fields)},
    {"ID",      GPRSCU_ID,      gprscu_id_fields,       ARRAY_SIZE(gprscu_id_fields)},
    {"CON",     GPRSCU_CON,     gprscu_con_fields,      ARRAY_SIZE(gprscu_con_fields)},
    {"DATA",    GPRSCU_DATA,    gprscu_data_fields,     ARRAY_SIZE(gprscu_data_fields)},
    {"STAT",    GPRSCU_STAT,    gprscu_stat_fields,     ARRAY_SIZE(gprscu_stat_fields)},
    {"SEGMENT", GPRSCU_SEGMENT, gprscu_segment_fields,  ARRAY_SIZE(gprscu_segment_fields)},
    {"INPUT0",  GPRSCU_INPUT0,  gprscu_input_fields,    ARRAY_SIZE(gprscu_input_fields)},
    {"INPUT1",  GPRSCU_INPUT1,  gprscu_input_fields,    ARRAY_SIZE(gprscu_input_fields)},
    {"KEY0",    GPRSCU_KEY0,    gprscu_key_fields,      ARRAY_SIZE(gprscu_key_fields)},
    {"KEY1",    GPRSCU_KEY1,    gprscu_key_fields,      ARRAY_SIZE(gprscu_key_fields)},
    {"KEY2",    GPRSCU_KEY2,    gprscu_key_fields,      ARRAY_SIZE(gprscu_key_fields)},
    {"KEY3",    GPRSCU_KEY3,    gprscu_key_fields,      ARRAY_SIZE(gprscu_key_fields)},
    {"FCS",     GPRSCU_FCS,     gprscu_fcs_fields,      ARRAY_SIZE(gprscu_fcs_fields)},
    {"POLYNOM", GPRSCU_POLYNOM, gprscu_polynom_fields,  ARRAY_SIZE(gprscu_polynom_fields)},
    {"SRC0",    GPRSCU_SRC0,    gprscu_src_fields,      ARRAY_SIZE(gprscu_src_fields)},
    {"SRC1",    GPRSCU_SRC1,    gprscu_src_fields,      ARRAY_SIZE(gprscu_src_fields)},
};

const DebugRegs ifx_gprscu_debug_regs = {
    .regs = gprscu_regs,
    .count = ARRAY_SIZE(gprscu_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
