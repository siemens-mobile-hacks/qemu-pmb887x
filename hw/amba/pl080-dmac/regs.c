#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField dmac_int_status_fields[] = {
    {"CH0", DMAC_INT_STATUS_CH0,    DMAC_INT_STATUS_CH0_SHIFT,  NULL,   0},
    {"CH1", DMAC_INT_STATUS_CH1,    DMAC_INT_STATUS_CH1_SHIFT,  NULL,   0},
    {"CH2", DMAC_INT_STATUS_CH2,    DMAC_INT_STATUS_CH2_SHIFT,  NULL,   0},
    {"CH3", DMAC_INT_STATUS_CH3,    DMAC_INT_STATUS_CH3_SHIFT,  NULL,   0},
    {"CH4", DMAC_INT_STATUS_CH4,    DMAC_INT_STATUS_CH4_SHIFT,  NULL,   0},
    {"CH5", DMAC_INT_STATUS_CH5,    DMAC_INT_STATUS_CH5_SHIFT,  NULL,   0},
    {"CH6", DMAC_INT_STATUS_CH6,    DMAC_INT_STATUS_CH6_SHIFT,  NULL,   0},
    {"CH7", DMAC_INT_STATUS_CH7,    DMAC_INT_STATUS_CH7_SHIFT,  NULL,   0},
};

static const DebugRegField dmac_tc_status_fields[] = {
    {"CH0", DMAC_TC_STATUS_CH0, DMAC_TC_STATUS_CH0_SHIFT,   NULL,   0},
    {"CH1", DMAC_TC_STATUS_CH1, DMAC_TC_STATUS_CH1_SHIFT,   NULL,   0},
    {"CH2", DMAC_TC_STATUS_CH2, DMAC_TC_STATUS_CH2_SHIFT,   NULL,   0},
    {"CH3", DMAC_TC_STATUS_CH3, DMAC_TC_STATUS_CH3_SHIFT,   NULL,   0},
    {"CH4", DMAC_TC_STATUS_CH4, DMAC_TC_STATUS_CH4_SHIFT,   NULL,   0},
    {"CH5", DMAC_TC_STATUS_CH5, DMAC_TC_STATUS_CH5_SHIFT,   NULL,   0},
    {"CH6", DMAC_TC_STATUS_CH6, DMAC_TC_STATUS_CH6_SHIFT,   NULL,   0},
    {"CH7", DMAC_TC_STATUS_CH7, DMAC_TC_STATUS_CH7_SHIFT,   NULL,   0},
};

static const DebugRegField dmac_tc_clear_fields[] = {
    {"CH0", DMAC_TC_CLEAR_CH0,  DMAC_TC_CLEAR_CH0_SHIFT,    NULL,   0},
    {"CH1", DMAC_TC_CLEAR_CH1,  DMAC_TC_CLEAR_CH1_SHIFT,    NULL,   0},
    {"CH2", DMAC_TC_CLEAR_CH2,  DMAC_TC_CLEAR_CH2_SHIFT,    NULL,   0},
    {"CH3", DMAC_TC_CLEAR_CH3,  DMAC_TC_CLEAR_CH3_SHIFT,    NULL,   0},
    {"CH4", DMAC_TC_CLEAR_CH4,  DMAC_TC_CLEAR_CH4_SHIFT,    NULL,   0},
    {"CH5", DMAC_TC_CLEAR_CH5,  DMAC_TC_CLEAR_CH5_SHIFT,    NULL,   0},
    {"CH6", DMAC_TC_CLEAR_CH6,  DMAC_TC_CLEAR_CH6_SHIFT,    NULL,   0},
    {"CH7", DMAC_TC_CLEAR_CH7,  DMAC_TC_CLEAR_CH7_SHIFT,    NULL,   0},
};

static const DebugRegField dmac_err_status_fields[] = {
    {"CH0", DMAC_ERR_STATUS_CH0,    DMAC_ERR_STATUS_CH0_SHIFT,  NULL,   0},
    {"CH1", DMAC_ERR_STATUS_CH1,    DMAC_ERR_STATUS_CH1_SHIFT,  NULL,   0},
    {"CH2", DMAC_ERR_STATUS_CH2,    DMAC_ERR_STATUS_CH2_SHIFT,  NULL,   0},
    {"CH3", DMAC_ERR_STATUS_CH3,    DMAC_ERR_STATUS_CH3_SHIFT,  NULL,   0},
    {"CH4", DMAC_ERR_STATUS_CH4,    DMAC_ERR_STATUS_CH4_SHIFT,  NULL,   0},
    {"CH5", DMAC_ERR_STATUS_CH5,    DMAC_ERR_STATUS_CH5_SHIFT,  NULL,   0},
    {"CH6", DMAC_ERR_STATUS_CH6,    DMAC_ERR_STATUS_CH6_SHIFT,  NULL,   0},
    {"CH7", DMAC_ERR_STATUS_CH7,    DMAC_ERR_STATUS_CH7_SHIFT,  NULL,   0},
};

static const DebugRegField dmac_err_clear_fields[] = {
    {"CH0", DMAC_ERR_CLEAR_CH0, DMAC_ERR_CLEAR_CH0_SHIFT,   NULL,   0},
    {"CH1", DMAC_ERR_CLEAR_CH1, DMAC_ERR_CLEAR_CH1_SHIFT,   NULL,   0},
    {"CH2", DMAC_ERR_CLEAR_CH2, DMAC_ERR_CLEAR_CH2_SHIFT,   NULL,   0},
    {"CH3", DMAC_ERR_CLEAR_CH3, DMAC_ERR_CLEAR_CH3_SHIFT,   NULL,   0},
    {"CH4", DMAC_ERR_CLEAR_CH4, DMAC_ERR_CLEAR_CH4_SHIFT,   NULL,   0},
    {"CH5", DMAC_ERR_CLEAR_CH5, DMAC_ERR_CLEAR_CH5_SHIFT,   NULL,   0},
    {"CH6", DMAC_ERR_CLEAR_CH6, DMAC_ERR_CLEAR_CH6_SHIFT,   NULL,   0},
    {"CH7", DMAC_ERR_CLEAR_CH7, DMAC_ERR_CLEAR_CH7_SHIFT,   NULL,   0},
};

static const DebugRegField dmac_raw_tc_status_fields[] = {
    {"CH0", DMAC_RAW_TC_STATUS_CH0, DMAC_RAW_TC_STATUS_CH0_SHIFT,   NULL,   0},
    {"CH1", DMAC_RAW_TC_STATUS_CH1, DMAC_RAW_TC_STATUS_CH1_SHIFT,   NULL,   0},
    {"CH2", DMAC_RAW_TC_STATUS_CH2, DMAC_RAW_TC_STATUS_CH2_SHIFT,   NULL,   0},
    {"CH3", DMAC_RAW_TC_STATUS_CH3, DMAC_RAW_TC_STATUS_CH3_SHIFT,   NULL,   0},
    {"CH4", DMAC_RAW_TC_STATUS_CH4, DMAC_RAW_TC_STATUS_CH4_SHIFT,   NULL,   0},
    {"CH5", DMAC_RAW_TC_STATUS_CH5, DMAC_RAW_TC_STATUS_CH5_SHIFT,   NULL,   0},
    {"CH6", DMAC_RAW_TC_STATUS_CH6, DMAC_RAW_TC_STATUS_CH6_SHIFT,   NULL,   0},
    {"CH7", DMAC_RAW_TC_STATUS_CH7, DMAC_RAW_TC_STATUS_CH7_SHIFT,   NULL,   0},
};

static const DebugRegField dmac_raw_err_status_fields[] = {
    {"CH0", DMAC_RAW_ERR_STATUS_CH0,    DMAC_RAW_ERR_STATUS_CH0_SHIFT,  NULL,   0},
    {"CH1", DMAC_RAW_ERR_STATUS_CH1,    DMAC_RAW_ERR_STATUS_CH1_SHIFT,  NULL,   0},
    {"CH2", DMAC_RAW_ERR_STATUS_CH2,    DMAC_RAW_ERR_STATUS_CH2_SHIFT,  NULL,   0},
    {"CH3", DMAC_RAW_ERR_STATUS_CH3,    DMAC_RAW_ERR_STATUS_CH3_SHIFT,  NULL,   0},
    {"CH4", DMAC_RAW_ERR_STATUS_CH4,    DMAC_RAW_ERR_STATUS_CH4_SHIFT,  NULL,   0},
    {"CH5", DMAC_RAW_ERR_STATUS_CH5,    DMAC_RAW_ERR_STATUS_CH5_SHIFT,  NULL,   0},
    {"CH6", DMAC_RAW_ERR_STATUS_CH6,    DMAC_RAW_ERR_STATUS_CH6_SHIFT,  NULL,   0},
    {"CH7", DMAC_RAW_ERR_STATUS_CH7,    DMAC_RAW_ERR_STATUS_CH7_SHIFT,  NULL,   0},
};

static const DebugRegField dmac_en_chan_fields[] = {
    {"CH0", DMAC_EN_CHAN_CH0,   DMAC_EN_CHAN_CH0_SHIFT, NULL,   0},
    {"CH1", DMAC_EN_CHAN_CH1,   DMAC_EN_CHAN_CH1_SHIFT, NULL,   0},
    {"CH2", DMAC_EN_CHAN_CH2,   DMAC_EN_CHAN_CH2_SHIFT, NULL,   0},
    {"CH3", DMAC_EN_CHAN_CH3,   DMAC_EN_CHAN_CH3_SHIFT, NULL,   0},
    {"CH4", DMAC_EN_CHAN_CH4,   DMAC_EN_CHAN_CH4_SHIFT, NULL,   0},
    {"CH5", DMAC_EN_CHAN_CH5,   DMAC_EN_CHAN_CH5_SHIFT, NULL,   0},
    {"CH6", DMAC_EN_CHAN_CH6,   DMAC_EN_CHAN_CH6_SHIFT, NULL,   0},
    {"CH7", DMAC_EN_CHAN_CH7,   DMAC_EN_CHAN_CH7_SHIFT, NULL,   0},
};

static const DebugRegField dmac_soft_breq_fields[] = {
    {"CH0_0",   DMAC_SOFT_BREQ_CH0_0,   DMAC_SOFT_BREQ_CH0_0_SHIFT, NULL,   0},
    {"CH0_1",   DMAC_SOFT_BREQ_CH0_1,   DMAC_SOFT_BREQ_CH0_1_SHIFT, NULL,   0},
    {"CH1_0",   DMAC_SOFT_BREQ_CH1_0,   DMAC_SOFT_BREQ_CH1_0_SHIFT, NULL,   0},
    {"CH1_1",   DMAC_SOFT_BREQ_CH1_1,   DMAC_SOFT_BREQ_CH1_1_SHIFT, NULL,   0},
    {"CH2_0",   DMAC_SOFT_BREQ_CH2_0,   DMAC_SOFT_BREQ_CH2_0_SHIFT, NULL,   0},
    {"CH2_1",   DMAC_SOFT_BREQ_CH2_1,   DMAC_SOFT_BREQ_CH2_1_SHIFT, NULL,   0},
    {"CH3_0",   DMAC_SOFT_BREQ_CH3_0,   DMAC_SOFT_BREQ_CH3_0_SHIFT, NULL,   0},
    {"CH3_1",   DMAC_SOFT_BREQ_CH3_1,   DMAC_SOFT_BREQ_CH3_1_SHIFT, NULL,   0},
    {"CH4_0",   DMAC_SOFT_BREQ_CH4_0,   DMAC_SOFT_BREQ_CH4_0_SHIFT, NULL,   0},
    {"CH4_1",   DMAC_SOFT_BREQ_CH4_1,   DMAC_SOFT_BREQ_CH4_1_SHIFT, NULL,   0},
    {"CH5_0",   DMAC_SOFT_BREQ_CH5_0,   DMAC_SOFT_BREQ_CH5_0_SHIFT, NULL,   0},
    {"CH5_1",   DMAC_SOFT_BREQ_CH5_1,   DMAC_SOFT_BREQ_CH5_1_SHIFT, NULL,   0},
    {"CH6_0",   DMAC_SOFT_BREQ_CH6_0,   DMAC_SOFT_BREQ_CH6_0_SHIFT, NULL,   0},
    {"CH6_1",   DMAC_SOFT_BREQ_CH6_1,   DMAC_SOFT_BREQ_CH6_1_SHIFT, NULL,   0},
    {"CH7_0",   DMAC_SOFT_BREQ_CH7_0,   DMAC_SOFT_BREQ_CH7_0_SHIFT, NULL,   0},
    {"CH7_1",   DMAC_SOFT_BREQ_CH7_1,   DMAC_SOFT_BREQ_CH7_1_SHIFT, NULL,   0},
};

static const DebugRegField dmac_soft_sreq_fields[] = {
    {"CH0_0",   DMAC_SOFT_SREQ_CH0_0,   DMAC_SOFT_SREQ_CH0_0_SHIFT, NULL,   0},
    {"CH0_1",   DMAC_SOFT_SREQ_CH0_1,   DMAC_SOFT_SREQ_CH0_1_SHIFT, NULL,   0},
    {"CH1_0",   DMAC_SOFT_SREQ_CH1_0,   DMAC_SOFT_SREQ_CH1_0_SHIFT, NULL,   0},
    {"CH1_1",   DMAC_SOFT_SREQ_CH1_1,   DMAC_SOFT_SREQ_CH1_1_SHIFT, NULL,   0},
    {"CH2_0",   DMAC_SOFT_SREQ_CH2_0,   DMAC_SOFT_SREQ_CH2_0_SHIFT, NULL,   0},
    {"CH2_1",   DMAC_SOFT_SREQ_CH2_1,   DMAC_SOFT_SREQ_CH2_1_SHIFT, NULL,   0},
    {"CH3_0",   DMAC_SOFT_SREQ_CH3_0,   DMAC_SOFT_SREQ_CH3_0_SHIFT, NULL,   0},
    {"CH3_1",   DMAC_SOFT_SREQ_CH3_1,   DMAC_SOFT_SREQ_CH3_1_SHIFT, NULL,   0},
    {"CH4_0",   DMAC_SOFT_SREQ_CH4_0,   DMAC_SOFT_SREQ_CH4_0_SHIFT, NULL,   0},
    {"CH4_1",   DMAC_SOFT_SREQ_CH4_1,   DMAC_SOFT_SREQ_CH4_1_SHIFT, NULL,   0},
    {"CH5_0",   DMAC_SOFT_SREQ_CH5_0,   DMAC_SOFT_SREQ_CH5_0_SHIFT, NULL,   0},
    {"CH5_1",   DMAC_SOFT_SREQ_CH5_1,   DMAC_SOFT_SREQ_CH5_1_SHIFT, NULL,   0},
    {"CH6_0",   DMAC_SOFT_SREQ_CH6_0,   DMAC_SOFT_SREQ_CH6_0_SHIFT, NULL,   0},
    {"CH6_1",   DMAC_SOFT_SREQ_CH6_1,   DMAC_SOFT_SREQ_CH6_1_SHIFT, NULL,   0},
    {"CH7_0",   DMAC_SOFT_SREQ_CH7_0,   DMAC_SOFT_SREQ_CH7_0_SHIFT, NULL,   0},
    {"CH7_1",   DMAC_SOFT_SREQ_CH7_1,   DMAC_SOFT_SREQ_CH7_1_SHIFT, NULL,   0},
};

static const DebugRegField dmac_soft_lbreq_fields[] = {
    {"CH0_0",   DMAC_SOFT_LBREQ_CH0_0,  DMAC_SOFT_LBREQ_CH0_0_SHIFT,    NULL,   0},
    {"CH0_1",   DMAC_SOFT_LBREQ_CH0_1,  DMAC_SOFT_LBREQ_CH0_1_SHIFT,    NULL,   0},
    {"CH1_0",   DMAC_SOFT_LBREQ_CH1_0,  DMAC_SOFT_LBREQ_CH1_0_SHIFT,    NULL,   0},
    {"CH1_1",   DMAC_SOFT_LBREQ_CH1_1,  DMAC_SOFT_LBREQ_CH1_1_SHIFT,    NULL,   0},
    {"CH2_0",   DMAC_SOFT_LBREQ_CH2_0,  DMAC_SOFT_LBREQ_CH2_0_SHIFT,    NULL,   0},
    {"CH2_1",   DMAC_SOFT_LBREQ_CH2_1,  DMAC_SOFT_LBREQ_CH2_1_SHIFT,    NULL,   0},
    {"CH3_0",   DMAC_SOFT_LBREQ_CH3_0,  DMAC_SOFT_LBREQ_CH3_0_SHIFT,    NULL,   0},
    {"CH3_1",   DMAC_SOFT_LBREQ_CH3_1,  DMAC_SOFT_LBREQ_CH3_1_SHIFT,    NULL,   0},
    {"CH4_0",   DMAC_SOFT_LBREQ_CH4_0,  DMAC_SOFT_LBREQ_CH4_0_SHIFT,    NULL,   0},
    {"CH4_1",   DMAC_SOFT_LBREQ_CH4_1,  DMAC_SOFT_LBREQ_CH4_1_SHIFT,    NULL,   0},
    {"CH5_0",   DMAC_SOFT_LBREQ_CH5_0,  DMAC_SOFT_LBREQ_CH5_0_SHIFT,    NULL,   0},
    {"CH5_1",   DMAC_SOFT_LBREQ_CH5_1,  DMAC_SOFT_LBREQ_CH5_1_SHIFT,    NULL,   0},
    {"CH6_0",   DMAC_SOFT_LBREQ_CH6_0,  DMAC_SOFT_LBREQ_CH6_0_SHIFT,    NULL,   0},
    {"CH6_1",   DMAC_SOFT_LBREQ_CH6_1,  DMAC_SOFT_LBREQ_CH6_1_SHIFT,    NULL,   0},
    {"CH7_0",   DMAC_SOFT_LBREQ_CH7_0,  DMAC_SOFT_LBREQ_CH7_0_SHIFT,    NULL,   0},
    {"CH7_1",   DMAC_SOFT_LBREQ_CH7_1,  DMAC_SOFT_LBREQ_CH7_1_SHIFT,    NULL,   0},
};

static const DebugRegField dmac_soft_lsreq_fields[] = {
    {"CH0_0",   DMAC_SOFT_LSREQ_CH0_0,  DMAC_SOFT_LSREQ_CH0_0_SHIFT,    NULL,   0},
    {"CH0_1",   DMAC_SOFT_LSREQ_CH0_1,  DMAC_SOFT_LSREQ_CH0_1_SHIFT,    NULL,   0},
    {"CH1_0",   DMAC_SOFT_LSREQ_CH1_0,  DMAC_SOFT_LSREQ_CH1_0_SHIFT,    NULL,   0},
    {"CH1_1",   DMAC_SOFT_LSREQ_CH1_1,  DMAC_SOFT_LSREQ_CH1_1_SHIFT,    NULL,   0},
    {"CH2_0",   DMAC_SOFT_LSREQ_CH2_0,  DMAC_SOFT_LSREQ_CH2_0_SHIFT,    NULL,   0},
    {"CH2_1",   DMAC_SOFT_LSREQ_CH2_1,  DMAC_SOFT_LSREQ_CH2_1_SHIFT,    NULL,   0},
    {"CH3_0",   DMAC_SOFT_LSREQ_CH3_0,  DMAC_SOFT_LSREQ_CH3_0_SHIFT,    NULL,   0},
    {"CH3_1",   DMAC_SOFT_LSREQ_CH3_1,  DMAC_SOFT_LSREQ_CH3_1_SHIFT,    NULL,   0},
    {"CH4_0",   DMAC_SOFT_LSREQ_CH4_0,  DMAC_SOFT_LSREQ_CH4_0_SHIFT,    NULL,   0},
    {"CH4_1",   DMAC_SOFT_LSREQ_CH4_1,  DMAC_SOFT_LSREQ_CH4_1_SHIFT,    NULL,   0},
    {"CH5_0",   DMAC_SOFT_LSREQ_CH5_0,  DMAC_SOFT_LSREQ_CH5_0_SHIFT,    NULL,   0},
    {"CH5_1",   DMAC_SOFT_LSREQ_CH5_1,  DMAC_SOFT_LSREQ_CH5_1_SHIFT,    NULL,   0},
    {"CH6_0",   DMAC_SOFT_LSREQ_CH6_0,  DMAC_SOFT_LSREQ_CH6_0_SHIFT,    NULL,   0},
    {"CH6_1",   DMAC_SOFT_LSREQ_CH6_1,  DMAC_SOFT_LSREQ_CH6_1_SHIFT,    NULL,   0},
    {"CH7_0",   DMAC_SOFT_LSREQ_CH7_0,  DMAC_SOFT_LSREQ_CH7_0_SHIFT,    NULL,   0},
    {"CH7_1",   DMAC_SOFT_LSREQ_CH7_1,  DMAC_SOFT_LSREQ_CH7_1_SHIFT,    NULL,   0},
};

static const DebugRegValue dmac_dmac_config_m1_values[] = {
    {"LE",  DMAC_CONFIG_M1_LE},
    {"BE",  DMAC_CONFIG_M1_BE},
};

static const DebugRegValue dmac_dmac_config_m2_values[] = {
    {"LE",  DMAC_CONFIG_M2_LE},
    {"BE",  DMAC_CONFIG_M2_BE},
};

static const DebugRegField dmac_config_fields[] = {
    {"ENABLE",  DMAC_CONFIG_ENABLE, DMAC_CONFIG_ENABLE_SHIFT,   NULL,                       0},
    {"M1",      DMAC_CONFIG_M1,     DMAC_CONFIG_M1_SHIFT,       dmac_dmac_config_m1_values, ARRAY_SIZE(dmac_dmac_config_m1_values)},
    {"M2",      DMAC_CONFIG_M2,     DMAC_CONFIG_M2_SHIFT,       dmac_dmac_config_m2_values, ARRAY_SIZE(dmac_dmac_config_m2_values)},
};

static const DebugRegField dmac_sync_fields[] = {
    {"CH0_0",   DMAC_SYNC_CH0_0,    DMAC_SYNC_CH0_0_SHIFT,  NULL,   0},
    {"CH0_1",   DMAC_SYNC_CH0_1,    DMAC_SYNC_CH0_1_SHIFT,  NULL,   0},
    {"CH1_0",   DMAC_SYNC_CH1_0,    DMAC_SYNC_CH1_0_SHIFT,  NULL,   0},
    {"CH1_1",   DMAC_SYNC_CH1_1,    DMAC_SYNC_CH1_1_SHIFT,  NULL,   0},
    {"CH2_0",   DMAC_SYNC_CH2_0,    DMAC_SYNC_CH2_0_SHIFT,  NULL,   0},
    {"CH2_1",   DMAC_SYNC_CH2_1,    DMAC_SYNC_CH2_1_SHIFT,  NULL,   0},
    {"CH3_0",   DMAC_SYNC_CH3_0,    DMAC_SYNC_CH3_0_SHIFT,  NULL,   0},
    {"CH3_1",   DMAC_SYNC_CH3_1,    DMAC_SYNC_CH3_1_SHIFT,  NULL,   0},
    {"CH4_0",   DMAC_SYNC_CH4_0,    DMAC_SYNC_CH4_0_SHIFT,  NULL,   0},
    {"CH4_1",   DMAC_SYNC_CH4_1,    DMAC_SYNC_CH4_1_SHIFT,  NULL,   0},
    {"CH5_0",   DMAC_SYNC_CH5_0,    DMAC_SYNC_CH5_0_SHIFT,  NULL,   0},
    {"CH5_1",   DMAC_SYNC_CH5_1,    DMAC_SYNC_CH5_1_SHIFT,  NULL,   0},
    {"CH6_0",   DMAC_SYNC_CH6_0,    DMAC_SYNC_CH6_0_SHIFT,  NULL,   0},
    {"CH6_1",   DMAC_SYNC_CH6_1,    DMAC_SYNC_CH6_1_SHIFT,  NULL,   0},
    {"CH7_0",   DMAC_SYNC_CH7_0,    DMAC_SYNC_CH7_0_SHIFT,  NULL,   0},
    {"CH7_1",   DMAC_SYNC_CH7_1,    DMAC_SYNC_CH7_1_SHIFT,  NULL,   0},
};

static const DebugRegValue dmac_dmac_ch_lli_lm_values[] = {
    {"AHB1",    DMAC_CH_LLI_LM_AHB1},
    {"AHB2",    DMAC_CH_LLI_LM_AHB2},
};

static const DebugRegField dmac_ch_lli_fields[] = {
    {"LM",      DMAC_CH_LLI_LM,     DMAC_CH_LLI_LM_SHIFT,   dmac_dmac_ch_lli_lm_values, ARRAY_SIZE(dmac_dmac_ch_lli_lm_values)},
    {"ITEM",    DMAC_CH_LLI_ITEM,   DMAC_CH_LLI_ITEM_SHIFT, NULL,                       0},
};

static const DebugRegValue dmac_dmac_ch_control_sb_size_values[] = {
    {"SZ_1",    DMAC_CH_CONTROL_SB_SIZE_SZ_1},
    {"SZ_4",    DMAC_CH_CONTROL_SB_SIZE_SZ_4},
    {"SZ_8",    DMAC_CH_CONTROL_SB_SIZE_SZ_8},
    {"SZ_16",   DMAC_CH_CONTROL_SB_SIZE_SZ_16},
    {"SZ_32",   DMAC_CH_CONTROL_SB_SIZE_SZ_32},
    {"SZ_64",   DMAC_CH_CONTROL_SB_SIZE_SZ_64},
    {"SZ_128",  DMAC_CH_CONTROL_SB_SIZE_SZ_128},
    {"SZ_256",  DMAC_CH_CONTROL_SB_SIZE_SZ_256},
};

static const DebugRegValue dmac_dmac_ch_control_db_size_values[] = {
    {"SZ_1",    DMAC_CH_CONTROL_DB_SIZE_SZ_1},
    {"SZ_4",    DMAC_CH_CONTROL_DB_SIZE_SZ_4},
    {"SZ_8",    DMAC_CH_CONTROL_DB_SIZE_SZ_8},
    {"SZ_16",   DMAC_CH_CONTROL_DB_SIZE_SZ_16},
    {"SZ_32",   DMAC_CH_CONTROL_DB_SIZE_SZ_32},
    {"SZ_64",   DMAC_CH_CONTROL_DB_SIZE_SZ_64},
    {"SZ_128",  DMAC_CH_CONTROL_DB_SIZE_SZ_128},
    {"SZ_256",  DMAC_CH_CONTROL_DB_SIZE_SZ_256},
};

static const DebugRegValue dmac_dmac_ch_control_s_width_values[] = {
    {"BYTE",    DMAC_CH_CONTROL_S_WIDTH_BYTE},
    {"WORD",    DMAC_CH_CONTROL_S_WIDTH_WORD},
    {"DWORD",   DMAC_CH_CONTROL_S_WIDTH_DWORD},
};

static const DebugRegValue dmac_dmac_ch_control_d_width_values[] = {
    {"BYTE",    DMAC_CH_CONTROL_D_WIDTH_BYTE},
    {"WORD",    DMAC_CH_CONTROL_D_WIDTH_WORD},
    {"DWORD",   DMAC_CH_CONTROL_D_WIDTH_DWORD},
};

static const DebugRegValue dmac_dmac_ch_control_s_values[] = {
    {"AHB1",    DMAC_CH_CONTROL_S_AHB1},
    {"AHB2",    DMAC_CH_CONTROL_S_AHB2},
};

static const DebugRegValue dmac_dmac_ch_control_d_values[] = {
    {"AHB1",    DMAC_CH_CONTROL_D_AHB1},
    {"AHB2",    DMAC_CH_CONTROL_D_AHB2},
};

static const DebugRegField dmac_ch_control_fields[] = {
    {"TRANSFER_SIZE",   DMAC_CH_CONTROL_TRANSFER_SIZE,  DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT,    NULL,                                   0},
    {"SB_SIZE",         DMAC_CH_CONTROL_SB_SIZE,        DMAC_CH_CONTROL_SB_SIZE_SHIFT,          dmac_dmac_ch_control_sb_size_values,    ARRAY_SIZE(dmac_dmac_ch_control_sb_size_values)},
    {"DB_SIZE",         DMAC_CH_CONTROL_DB_SIZE,        DMAC_CH_CONTROL_DB_SIZE_SHIFT,          dmac_dmac_ch_control_db_size_values,    ARRAY_SIZE(dmac_dmac_ch_control_db_size_values)},
    {"S_WIDTH",         DMAC_CH_CONTROL_S_WIDTH,        DMAC_CH_CONTROL_S_WIDTH_SHIFT,          dmac_dmac_ch_control_s_width_values,    ARRAY_SIZE(dmac_dmac_ch_control_s_width_values)},
    {"D_WIDTH",         DMAC_CH_CONTROL_D_WIDTH,        DMAC_CH_CONTROL_D_WIDTH_SHIFT,          dmac_dmac_ch_control_d_width_values,    ARRAY_SIZE(dmac_dmac_ch_control_d_width_values)},
    {"S",               DMAC_CH_CONTROL_S,              DMAC_CH_CONTROL_S_SHIFT,                dmac_dmac_ch_control_s_values,          ARRAY_SIZE(dmac_dmac_ch_control_s_values)},
    {"D",               DMAC_CH_CONTROL_D,              DMAC_CH_CONTROL_D_SHIFT,                dmac_dmac_ch_control_d_values,          ARRAY_SIZE(dmac_dmac_ch_control_d_values)},
    {"SI",              DMAC_CH_CONTROL_SI,             DMAC_CH_CONTROL_SI_SHIFT,               NULL,                                   0},
    {"DI",              DMAC_CH_CONTROL_DI,             DMAC_CH_CONTROL_DI_SHIFT,               NULL,                                   0},
    {"PROTECTION",      DMAC_CH_CONTROL_PROTECTION,     DMAC_CH_CONTROL_PROTECTION_SHIFT,       NULL,                                   0},
    {"I",               DMAC_CH_CONTROL_I,              DMAC_CH_CONTROL_I_SHIFT,                NULL,                                   0},
};

static const DebugRegValue dmac_dmac_ch_config_flow_ctrl_values[] = {
    {"MEM2MEM",     DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM},
    {"MEM2PER",     DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER},
    {"PER2MEM",     DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM},
    {"PER2PER",     DMAC_CH_CONFIG_FLOW_CTRL_PER2PER},
    {"PER2PER_DST", DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_DST},
    {"MEM2PER_PER", DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER},
    {"PER2MEM_PER", DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM_PER},
    {"PER2PER_SRC", DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_SRC},
};

static const DebugRegField dmac_ch_config_fields[] = {
    {"ENABLE",          DMAC_CH_CONFIG_ENABLE,          DMAC_CH_CONFIG_ENABLE_SHIFT,        NULL,                                   0},
    {"SRC_PERIPH",      DMAC_CH_CONFIG_SRC_PERIPH,      DMAC_CH_CONFIG_SRC_PERIPH_SHIFT,    NULL,                                   0},
    {"DST_PERIPH",      DMAC_CH_CONFIG_DST_PERIPH,      DMAC_CH_CONFIG_DST_PERIPH_SHIFT,    NULL,                                   0},
    {"FLOW_CTRL",       DMAC_CH_CONFIG_FLOW_CTRL,       DMAC_CH_CONFIG_FLOW_CTRL_SHIFT,     dmac_dmac_ch_config_flow_ctrl_values,   ARRAY_SIZE(dmac_dmac_ch_config_flow_ctrl_values)},
    {"INT_MASK_ERR",    DMAC_CH_CONFIG_INT_MASK_ERR,    DMAC_CH_CONFIG_INT_MASK_ERR_SHIFT,  NULL,                                   0},
    {"INT_MASK_TC",     DMAC_CH_CONFIG_INT_MASK_TC,     DMAC_CH_CONFIG_INT_MASK_TC_SHIFT,   NULL,                                   0},
    {"LOCK",            DMAC_CH_CONFIG_LOCK,            DMAC_CH_CONFIG_LOCK_SHIFT,          NULL,                                   0},
    {"ACTIVE",          DMAC_CH_CONFIG_ACTIVE,          DMAC_CH_CONFIG_ACTIVE_SHIFT,        NULL,                                   0},
    {"HALT",            DMAC_CH_CONFIG_HALT,            DMAC_CH_CONFIG_HALT_SHIFT,          NULL,                                   0},
};

static const DebugRegField dmac_periph_id0_fields[] = {
    {"PARTNUMBER0", AMBA_PERIPH_ID0_PARTNUMBER0,    AMBA_PERIPH_ID0_PARTNUMBER0_SHIFT,  NULL,   0},
};

static const DebugRegField dmac_periph_id1_fields[] = {
    {"PARTNUMBER1", AMBA_PERIPH_ID1_PARTNUMBER1,    AMBA_PERIPH_ID1_PARTNUMBER1_SHIFT,  NULL,   0},
    {"DESIGNER0",   AMBA_PERIPH_ID1_DESIGNER0,      AMBA_PERIPH_ID1_DESIGNER0_SHIFT,    NULL,   0},
};

static const DebugRegField dmac_periph_id2_fields[] = {
    {"DESIGNER1",   AMBA_PERIPH_ID2_DESIGNER1,  AMBA_PERIPH_ID2_DESIGNER1_SHIFT,    NULL,   0},
    {"REVISION",    AMBA_PERIPH_ID2_REVISION,   AMBA_PERIPH_ID2_REVISION_SHIFT,     NULL,   0},
};

static const DebugRegField dmac_periph_id3_fields[] = {
    {"CONFIGURATION",   AMBA_PERIPH_ID3_CONFIGURATION,  AMBA_PERIPH_ID3_CONFIGURATION_SHIFT,    NULL,   0},
};

static const DebugReg dmac_regs[] = {
    {"INT_STATUS",      DMAC_INT_STATUS,        dmac_int_status_fields,     ARRAY_SIZE(dmac_int_status_fields)},
    {"TC_STATUS",       DMAC_TC_STATUS,         dmac_tc_status_fields,      ARRAY_SIZE(dmac_tc_status_fields)},
    {"TC_CLEAR",        DMAC_TC_CLEAR,          dmac_tc_clear_fields,       ARRAY_SIZE(dmac_tc_clear_fields)},
    {"ERR_STATUS",      DMAC_ERR_STATUS,        dmac_err_status_fields,     ARRAY_SIZE(dmac_err_status_fields)},
    {"ERR_CLEAR",       DMAC_ERR_CLEAR,         dmac_err_clear_fields,      ARRAY_SIZE(dmac_err_clear_fields)},
    {"RAW_TC_STATUS",   DMAC_RAW_TC_STATUS,     dmac_raw_tc_status_fields,  ARRAY_SIZE(dmac_raw_tc_status_fields)},
    {"RAW_ERR_STATUS",  DMAC_RAW_ERR_STATUS,    dmac_raw_err_status_fields, ARRAY_SIZE(dmac_raw_err_status_fields)},
    {"EN_CHAN",         DMAC_EN_CHAN,           dmac_en_chan_fields,        ARRAY_SIZE(dmac_en_chan_fields)},
    {"SOFT_BREQ",       DMAC_SOFT_BREQ,         dmac_soft_breq_fields,      ARRAY_SIZE(dmac_soft_breq_fields)},
    {"SOFT_SREQ",       DMAC_SOFT_SREQ,         dmac_soft_sreq_fields,      ARRAY_SIZE(dmac_soft_sreq_fields)},
    {"SOFT_LBREQ",      DMAC_SOFT_LBREQ,        dmac_soft_lbreq_fields,     ARRAY_SIZE(dmac_soft_lbreq_fields)},
    {"SOFT_LSREQ",      DMAC_SOFT_LSREQ,        dmac_soft_lsreq_fields,     ARRAY_SIZE(dmac_soft_lsreq_fields)},
    {"CONFIG",          DMAC_CONFIG,            dmac_config_fields,         ARRAY_SIZE(dmac_config_fields)},
    {"SYNC",            DMAC_SYNC,              dmac_sync_fields,           ARRAY_SIZE(dmac_sync_fields)},
    {"CH_SRC_ADDR0",    DMAC_CH_SRC_ADDR0,      NULL,                       0},
    {"CH_SRC_ADDR1",    DMAC_CH_SRC_ADDR1,      NULL,                       0},
    {"CH_SRC_ADDR2",    DMAC_CH_SRC_ADDR2,      NULL,                       0},
    {"CH_SRC_ADDR3",    DMAC_CH_SRC_ADDR3,      NULL,                       0},
    {"CH_SRC_ADDR4",    DMAC_CH_SRC_ADDR4,      NULL,                       0},
    {"CH_SRC_ADDR5",    DMAC_CH_SRC_ADDR5,      NULL,                       0},
    {"CH_SRC_ADDR6",    DMAC_CH_SRC_ADDR6,      NULL,                       0},
    {"CH_SRC_ADDR7",    DMAC_CH_SRC_ADDR7,      NULL,                       0},
    {"CH_DST_ADDR0",    DMAC_CH_DST_ADDR0,      NULL,                       0},
    {"CH_DST_ADDR1",    DMAC_CH_DST_ADDR1,      NULL,                       0},
    {"CH_DST_ADDR2",    DMAC_CH_DST_ADDR2,      NULL,                       0},
    {"CH_DST_ADDR3",    DMAC_CH_DST_ADDR3,      NULL,                       0},
    {"CH_DST_ADDR4",    DMAC_CH_DST_ADDR4,      NULL,                       0},
    {"CH_DST_ADDR5",    DMAC_CH_DST_ADDR5,      NULL,                       0},
    {"CH_DST_ADDR6",    DMAC_CH_DST_ADDR6,      NULL,                       0},
    {"CH_DST_ADDR7",    DMAC_CH_DST_ADDR7,      NULL,                       0},
    {"CH_LLI0",         DMAC_CH_LLI0,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI1",         DMAC_CH_LLI1,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI2",         DMAC_CH_LLI2,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI3",         DMAC_CH_LLI3,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI4",         DMAC_CH_LLI4,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI5",         DMAC_CH_LLI5,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI6",         DMAC_CH_LLI6,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_LLI7",         DMAC_CH_LLI7,           dmac_ch_lli_fields,         ARRAY_SIZE(dmac_ch_lli_fields)},
    {"CH_CONTROL0",     DMAC_CH_CONTROL0,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL1",     DMAC_CH_CONTROL1,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL2",     DMAC_CH_CONTROL2,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL3",     DMAC_CH_CONTROL3,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL4",     DMAC_CH_CONTROL4,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL5",     DMAC_CH_CONTROL5,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL6",     DMAC_CH_CONTROL6,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONTROL7",     DMAC_CH_CONTROL7,       dmac_ch_control_fields,     ARRAY_SIZE(dmac_ch_control_fields)},
    {"CH_CONFIG0",      DMAC_CH_CONFIG0,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG1",      DMAC_CH_CONFIG1,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG2",      DMAC_CH_CONFIG2,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG3",      DMAC_CH_CONFIG3,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG4",      DMAC_CH_CONFIG4,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG5",      DMAC_CH_CONFIG5,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG6",      DMAC_CH_CONFIG6,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"CH_CONFIG7",      DMAC_CH_CONFIG7,        dmac_ch_config_fields,      ARRAY_SIZE(dmac_ch_config_fields)},
    {"PERIPH_ID0",      DMAC_PERIPH_ID0,        dmac_periph_id0_fields,     ARRAY_SIZE(dmac_periph_id0_fields)},
    {"PERIPH_ID1",      DMAC_PERIPH_ID1,        dmac_periph_id1_fields,     ARRAY_SIZE(dmac_periph_id1_fields)},
    {"PERIPH_ID2",      DMAC_PERIPH_ID2,        dmac_periph_id2_fields,     ARRAY_SIZE(dmac_periph_id2_fields)},
    {"PERIPH_ID3",      DMAC_PERIPH_ID3,        dmac_periph_id3_fields,     ARRAY_SIZE(dmac_periph_id3_fields)},
    {"PCELL_ID0",       DMAC_PCELL_ID0,         NULL,                       0},
    {"PCELL_ID1",       DMAC_PCELL_ID1,         NULL,                       0},
    {"PCELL_ID2",       DMAC_PCELL_ID2,         NULL,                       0},
    {"PCELL_ID3",       DMAC_PCELL_ID3,         NULL,                       0},
};

const DebugRegs pl080_dmac_debug_regs = {
    .regs = dmac_regs,
    .count = ARRAY_SIZE(dmac_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
