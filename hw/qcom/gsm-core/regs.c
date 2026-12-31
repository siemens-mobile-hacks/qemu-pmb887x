#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField gsm_core_micro_gsm_time_rd_fields[] = {
    {"PRESCALE_TIME",   GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME,   GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME_SHIFT, NULL,   0},
    {"QSYMBOL",         GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL,         GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL_SHIFT,       NULL,   0},
    {"ODD_FRAME",       GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME,       GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME_SHIFT,     NULL,   0},
};

static const DebugRegField gsm_core_micro_irq_config_rw_fields[] = {
    {"TIME",        GSM_CORE_MICRO_IRQ_CONFIG_RW_TIME,          GSM_CORE_MICRO_IRQ_CONFIG_RW_TIME_SHIFT,        NULL,   0},
    {"EN",          GSM_CORE_MICRO_IRQ_CONFIG_RW_EN,            GSM_CORE_MICRO_IRQ_CONFIG_RW_EN_SHIFT,          NULL,   0},
    {"IGNORE_MSB",  GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB,    GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB_SHIFT,  NULL,   0},
};

static const DebugRegField gsm_core_gsm_time_tc_adj_cmd_fields[] = {
    {"TC",  GSM_CORE_GSM_TIME_TC_ADJ_CMD_TC,    GSM_CORE_GSM_TIME_TC_ADJ_CMD_TC_SHIFT,  NULL,   0},
    {"EN",  GSM_CORE_GSM_TIME_TC_ADJ_CMD_EN,    GSM_CORE_GSM_TIME_TC_ADJ_CMD_EN_SHIFT,  NULL,   0},
};

static const DebugRegField gsm_core_vfr_irq_align_cmd_fields[] = {
    {"VFR_IRQ_FRAME_ALIGN", GSM_CORE_VFR_IRQ_ALIGN_CMD_VFR_IRQ_FRAME_ALIGN, GSM_CORE_VFR_IRQ_ALIGN_CMD_VFR_IRQ_FRAME_ALIGN_SHIFT,   NULL,   0},
};

static const DebugRegField gsm_core_go_to_sleep_cmd_fields[] = {
    {"GEN_GO_TO_SLEEP", GSM_CORE_GO_TO_SLEEP_CMD_GEN_GO_TO_SLEEP,   GSM_CORE_GO_TO_SLEEP_CMD_GEN_GO_TO_SLEEP_SHIFT, NULL,   0},
};

static const DebugRegField gsm_core_micro_reset_fields[] = {
    {"GSMCLK",      GSM_CORE_MICRO_RESET_GSMCLK,        GSM_CORE_MICRO_RESET_GSMCLK_SHIFT,      NULL,   0},
    {"MDSPCLK",     GSM_CORE_MICRO_RESET_MDSPCLK,       GSM_CORE_MICRO_RESET_MDSPCLK_SHIFT,     NULL,   0},
    {"ENCRYPTCLK",  GSM_CORE_MICRO_RESET_ENCRYPTCLK,    GSM_CORE_MICRO_RESET_ENCRYPTCLK_SHIFT,  NULL,   0},
};

static const DebugRegValue gsm_core_gsm_core_a5_ctl_algorithm_values[] = {
    {"A5_2",    GSM_CORE_A5_CTL_ALGORITHM_A5_2},
    {"A5_1",    GSM_CORE_A5_CTL_ALGORITHM_A5_1},
};

static const DebugRegField gsm_core_a5_ctl_fields[] = {
    {"UNK1",        GSM_CORE_A5_CTL_UNK1,       GSM_CORE_A5_CTL_UNK1_SHIFT,         NULL,                                       0},
    {"ALGORITHM",   GSM_CORE_A5_CTL_ALGORITHM,  GSM_CORE_A5_CTL_ALGORITHM_SHIFT,    gsm_core_gsm_core_a5_ctl_algorithm_values,  ARRAY_SIZE(gsm_core_gsm_core_a5_ctl_algorithm_values)},
};

static const DebugRegField gsm_core_a5_count_fields[] = {
    {"T2",  GSM_CORE_A5_COUNT_T2,   GSM_CORE_A5_COUNT_T2_SHIFT, NULL,   0},
    {"T3",  GSM_CORE_A5_COUNT_T3,   GSM_CORE_A5_COUNT_T3_SHIFT, NULL,   0},
    {"T1",  GSM_CORE_A5_COUNT_T1,   GSM_CORE_A5_COUNT_T1_SHIFT, NULL,   0},
};

static const DebugRegValue gsm_core_gsm_core_gea_config_algorithm_values[] = {
    {"GEA2",    GSM_CORE_GEA_CONFIG_ALGORITHM_GEA2},
    {"GEA1",    GSM_CORE_GEA_CONFIG_ALGORITHM_GEA1},
};

static const DebugRegField gsm_core_gea_config_fields[] = {
    {"START",           GSM_CORE_GEA_CONFIG_START,          GSM_CORE_GEA_CONFIG_START_SHIFT,            NULL,                                           0},
    {"ALGORITHM",       GSM_CORE_GEA_CONFIG_ALGORITHM,      GSM_CORE_GEA_CONFIG_ALGORITHM_SHIFT,        gsm_core_gsm_core_gea_config_algorithm_values,  ARRAY_SIZE(gsm_core_gsm_core_gea_config_algorithm_values)},
    {"AUTO_CONTINUE",   GSM_CORE_GEA_CONFIG_AUTO_CONTINUE,  GSM_CORE_GEA_CONFIG_AUTO_CONTINUE_SHIFT,    NULL,                                           0},
    {"BIT_ORDER",       GSM_CORE_GEA_CONFIG_BIT_ORDER,      GSM_CORE_GEA_CONFIG_BIT_ORDER_SHIFT,        NULL,                                           0},
    {"KC_LSB",          GSM_CORE_GEA_CONFIG_KC_LSB,         GSM_CORE_GEA_CONFIG_KC_LSB_SHIFT,           NULL,                                           0},
};

static const DebugRegValue gsm_core_gsm_core_gea_kc_0_direction_values[] = {
    {"ENCRYPT", GSM_CORE_GEA_KC_0_DIRECTION_ENCRYPT},
    {"DECRYPT", GSM_CORE_GEA_KC_0_DIRECTION_DECRYPT},
};

static const DebugRegField gsm_core_gea_kc_0_fields[] = {
    {"DIRECTION",   GSM_CORE_GEA_KC_0_DIRECTION,    GSM_CORE_GEA_KC_0_DIRECTION_SHIFT,  gsm_core_gsm_core_gea_kc_0_direction_values,    ARRAY_SIZE(gsm_core_gsm_core_gea_kc_0_direction_values)},
    {"KC",          GSM_CORE_GEA_KC_0_KC,           GSM_CORE_GEA_KC_0_KC_SHIFT,         NULL,                                           0},
};

static const DebugRegField gsm_core_gea_status_fields[] = {
    {"PENDING", GSM_CORE_GEA_STATUS_PENDING,    GSM_CORE_GEA_STATUS_PENDING_SHIFT,  NULL,   0},
    {"BUSY",    GSM_CORE_GEA_STATUS_BUSY,       GSM_CORE_GEA_STATUS_BUSY_SHIFT,     NULL,   0},
};

static const DebugReg gsm_core_regs[] = {
    {"MICRO_GSM_TIME_RD",   GSM_CORE_MICRO_GSM_TIME_RD,     gsm_core_micro_gsm_time_rd_fields,      ARRAY_SIZE(gsm_core_micro_gsm_time_rd_fields)},
    {"MICRO_IRQ_CONFIG_RW", GSM_CORE_MICRO_IRQ_CONFIG_RW,   gsm_core_micro_irq_config_rw_fields,    ARRAY_SIZE(gsm_core_micro_irq_config_rw_fields)},
    {"GSM_TIME_TC_ADJ_CMD", GSM_CORE_GSM_TIME_TC_ADJ_CMD,   gsm_core_gsm_time_tc_adj_cmd_fields,    ARRAY_SIZE(gsm_core_gsm_time_tc_adj_cmd_fields)},
    {"VFR_IRQ_ALIGN_CMD",   GSM_CORE_VFR_IRQ_ALIGN_CMD,     gsm_core_vfr_irq_align_cmd_fields,      ARRAY_SIZE(gsm_core_vfr_irq_align_cmd_fields)},
    {"GO_TO_SLEEP_CMD",     GSM_CORE_GO_TO_SLEEP_CMD,       gsm_core_go_to_sleep_cmd_fields,        ARRAY_SIZE(gsm_core_go_to_sleep_cmd_fields)},
    {"MICRO_RESET",         GSM_CORE_MICRO_RESET,           gsm_core_micro_reset_fields,            ARRAY_SIZE(gsm_core_micro_reset_fields)},
    {"A5_CTL",              GSM_CORE_A5_CTL,                gsm_core_a5_ctl_fields,                 ARRAY_SIZE(gsm_core_a5_ctl_fields)},
    {"A5_COUNT",            GSM_CORE_A5_COUNT,              gsm_core_a5_count_fields,               ARRAY_SIZE(gsm_core_a5_count_fields)},
    {"A5_KC_HI",            GSM_CORE_A5_KC_HI,              NULL,                                   0},
    {"A5_KC_LO",            GSM_CORE_A5_KC_LO,              NULL,                                   0},
    {"GEA_CONFIG",          GSM_CORE_GEA_CONFIG,            gsm_core_gea_config_fields,             ARRAY_SIZE(gsm_core_gea_config_fields)},
    {"GEA_INPUT",           GSM_CORE_GEA_INPUT,             NULL,                                   0},
    {"GEA_KC_1",            GSM_CORE_GEA_KC_1,              NULL,                                   0},
    {"GEA_KC_0",            GSM_CORE_GEA_KC_0,              gsm_core_gea_kc_0_fields,               ARRAY_SIZE(gsm_core_gea_kc_0_fields)},
    {"GEA_KEY_STREAM0",     GSM_CORE_GEA_KEY_STREAM0,       NULL,                                   0},
    {"GEA_KEY_STREAM1",     GSM_CORE_GEA_KEY_STREAM1,       NULL,                                   0},
    {"GEA_KEY_STREAM2",     GSM_CORE_GEA_KEY_STREAM2,       NULL,                                   0},
    {"GEA_KEY_STREAM3",     GSM_CORE_GEA_KEY_STREAM3,       NULL,                                   0},
    {"GEA_KEY_STREAM4",     GSM_CORE_GEA_KEY_STREAM4,       NULL,                                   0},
    {"GEA_KEY_STREAM5",     GSM_CORE_GEA_KEY_STREAM5,       NULL,                                   0},
    {"GEA_KEY_STREAM6",     GSM_CORE_GEA_KEY_STREAM6,       NULL,                                   0},
    {"GEA_STATUS",          GSM_CORE_GEA_STATUS,            gsm_core_gea_status_fields,             ARRAY_SIZE(gsm_core_gea_status_fields)},
};

const DebugRegs qcom_gsm_core_debug_regs = {
    .regs = gsm_core_regs,
    .count = ARRAY_SIZE(gsm_core_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
