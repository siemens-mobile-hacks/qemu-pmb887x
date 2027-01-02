#include "qemu/osdep.h"
#include "sd_regs.h"

static const DebugRegValue w218x_sd_cmd_fields_mode_values[] = {
    { "BY_INDEX",           W218X_SD_CMD_MODE_BY_INDEX },
    { "SHORT_1",            W218X_SD_CMD_MODE_SHORT_1 },
    { "SHORT_2",            W218X_SD_CMD_MODE_SHORT_2 },
    { "NONE",               W218X_SD_CMD_MODE_NONE },
    { "SHORT",              W218X_SD_CMD_MODE_SHORT },
    { "SHORT_BUSY",         W218X_SD_CMD_MODE_SHORT_BUSY },
    { "LONG",               W218X_SD_CMD_MODE_LONG },
    { "SHORT_UNCHECKED",    W218X_SD_CMD_MODE_SHORT_UNCHECKED },
};

static const DebugRegField w218x_sd_cmd_fields[] = {
    { "INDEX",  W218X_SD_CMD_INDEX, W218X_SD_CMD_INDEX_SHIFT,   NULL,                               0 },
    { "TYPE",   W218X_SD_CMD_TYPE,  W218X_SD_CMD_TYPE_SHIFT,    NULL,                               0 },
    { "MODE",   W218X_SD_CMD_MODE,  W218X_SD_CMD_MODE_SHIFT,    w218x_sd_cmd_fields_mode_values,    ARRAY_SIZE(w218x_sd_cmd_fields_mode_values) },
};

static const DebugRegField w218x_sd_stop_fields[] = {
    { "STP",    W218X_SD_STOP_STP,  W218X_SD_STOP_STP_SHIFT,    NULL,   0 },
    { "SEC",    W218X_SD_STOP_SEC,  W218X_SD_STOP_SEC_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_sd_info1_fields[] = {
    { "RESPONSE_END",   W218X_SD_INFO1_RESPONSE_END,    W218X_SD_INFO1_RESPONSE_END_SHIFT,  NULL,   0 },
    { "ACCESS_END",     W218X_SD_INFO1_ACCESS_END,      W218X_SD_INFO1_ACCESS_END_SHIFT,    NULL,   0 },
    { "CD_REMOVED",     W218X_SD_INFO1_CD_REMOVED,      W218X_SD_INFO1_CD_REMOVED_SHIFT,    NULL,   0 },
    { "CD_INSERTED",    W218X_SD_INFO1_CD_INSERTED,     W218X_SD_INFO1_CD_INSERTED_SHIFT,   NULL,   0 },
    { "CD",             W218X_SD_INFO1_CD,              W218X_SD_INFO1_CD_SHIFT,            NULL,   0 },
    { "WP",             W218X_SD_INFO1_WP,              W218X_SD_INFO1_WP_SHIFT,            NULL,   0 },
    { "DAT3_REMOVED",   W218X_SD_INFO1_DAT3_REMOVED,    W218X_SD_INFO1_DAT3_REMOVED_SHIFT,  NULL,   0 },
    { "DAT3_INSERTED",  W218X_SD_INFO1_DAT3_INSERTED,   W218X_SD_INFO1_DAT3_INSERTED_SHIFT, NULL,   0 },
    { "DAT3",           W218X_SD_INFO1_DAT3,            W218X_SD_INFO1_DAT3_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_sd_info2_fields[] = {
    { "ERR_INDEX",              W218X_SD_INFO2_ERR_INDEX,               W218X_SD_INFO2_ERR_INDEX_SHIFT,             NULL,   0 },
    { "ERR_CRC",                W218X_SD_INFO2_ERR_CRC,                 W218X_SD_INFO2_ERR_CRC_SHIFT,               NULL,   0 },
    { "ERR_END",                W218X_SD_INFO2_ERR_END,                 W218X_SD_INFO2_ERR_END_SHIFT,               NULL,   0 },
    { "ERR_DATA_TIMEOUT",       W218X_SD_INFO2_ERR_DATA_TIMEOUT,        W218X_SD_INFO2_ERR_DATA_TIMEOUT_SHIFT,      NULL,   0 },
    { "ERR_OVERFLOW",           W218X_SD_INFO2_ERR_OVERFLOW,            W218X_SD_INFO2_ERR_OVERFLOW_SHIFT,          NULL,   0 },
    { "ERR_UNDERFLOW",          W218X_SD_INFO2_ERR_UNDERFLOW,           W218X_SD_INFO2_ERR_UNDERFLOW_SHIFT,         NULL,   0 },
    { "ERR_RESPONSE_TIMEOUT",   W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT,    W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT_SHIFT,  NULL,   0 },
    { "DAT0",                   W218X_SD_INFO2_DAT0,                    W218X_SD_INFO2_DAT0_SHIFT,                  NULL,   0 },
    { "READ_READY",             W218X_SD_INFO2_READ_READY,              W218X_SD_INFO2_READ_READY_SHIFT,            NULL,   0 },
    { "WRITE_READY",            W218X_SD_INFO2_WRITE_READY,             W218X_SD_INFO2_WRITE_READY_SHIFT,           NULL,   0 },
    { "BUSY",                   W218X_SD_INFO2_BUSY,                    W218X_SD_INFO2_BUSY_SHIFT,                  NULL,   0 },
    { "ILLEGAL",                W218X_SD_INFO2_ILLEGAL,                 W218X_SD_INFO2_ILLEGAL_SHIFT,               NULL,   0 },
};

static const DebugRegField w218x_sd_clk_ctrl_fields[] = {
    { "DIV",    W218X_SD_CLK_CTRL_DIV,      W218X_SD_CLK_CTRL_DIV_SHIFT,    NULL,   0 },
    { "SCLKEN", W218X_SD_CLK_CTRL_SCLKEN,   W218X_SD_CLK_CTRL_SCLKEN_SHIFT, NULL,   0 },
};

static const DebugRegField w218x_sd_option_fields[] = {
    { "DETECT_TIME",    W218X_SD_OPTION_DETECT_TIME,    W218X_SD_OPTION_DETECT_TIME_SHIFT,  NULL,   0 },
    { "DATA_TIMEOUT",   W218X_SD_OPTION_DATA_TIMEOUT,   W218X_SD_OPTION_DATA_TIMEOUT_SHIFT, NULL,   0 },
    { "UNK14",          W218X_SD_OPTION_UNK14,          W218X_SD_OPTION_UNK14_SHIFT,        NULL,   0 },
    { "WIDTH",          W218X_SD_OPTION_WIDTH,          W218X_SD_OPTION_WIDTH_SHIFT,        NULL,   0 },
};

static const DebugRegField w218x_sd_err_sts2_fields[] = {
    { "RESPONSE",   W218X_SD_ERR_STS2_RESPONSE, W218X_SD_ERR_STS2_RESPONSE_SHIFT,   NULL,   0 },
};

static const DebugRegField w218x_sd_soft_rst_fields[] = {
    { "SDRST",  W218X_SD_SOFT_RST_SDRST,    W218X_SD_SOFT_RST_SDRST_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_sd_pwr_fields[] = {
    { "PWR",    W218X_SD_PWR_PWR,   W218X_SD_PWR_PWR_SHIFT, NULL,   0 },
};

static const DebugReg w218x_sd_regs[] = {
    { "CMD",                W218X_SD_CMD,               w218x_sd_cmd_fields,        ARRAY_SIZE(w218x_sd_cmd_fields) },
    { "PORTSEL",            W218X_SD_PORTSEL,           NULL,                       0 },
    { "ARG0",               W218X_SD_ARG0,              NULL,                       0 },
    { "ARG1",               W218X_SD_ARG1,              NULL,                       0 },
    { "STOP",               W218X_SD_STOP,              w218x_sd_stop_fields,       ARRAY_SIZE(w218x_sd_stop_fields) },
    { "SECCNT",             W218X_SD_SECCNT,            NULL,                       0 },
    { "RSP0",               W218X_SD_RSP0,              NULL,                       0 },
    { "RSP1",               W218X_SD_RSP1,              NULL,                       0 },
    { "RSP2",               W218X_SD_RSP2,              NULL,                       0 },
    { "RSP3",               W218X_SD_RSP3,              NULL,                       0 },
    { "RSP4",               W218X_SD_RSP4,              NULL,                       0 },
    { "RSP5",               W218X_SD_RSP5,              NULL,                       0 },
    { "RSP6",               W218X_SD_RSP6,              NULL,                       0 },
    { "RSP7",               W218X_SD_RSP7,              NULL,                       0 },
    { "INFO1",              W218X_SD_INFO1,             w218x_sd_info1_fields,      ARRAY_SIZE(w218x_sd_info1_fields) },
    { "INFO2",              W218X_SD_INFO2,             w218x_sd_info2_fields,      ARRAY_SIZE(w218x_sd_info2_fields) },
    { "INFO1_MASK",         W218X_SD_INFO1_MASK,        NULL,                       0 },
    { "INFO2_MASK",         W218X_SD_INFO2_MASK,        NULL,                       0 },
    { "CLK_CTRL",           W218X_SD_CLK_CTRL,          w218x_sd_clk_ctrl_fields,   ARRAY_SIZE(w218x_sd_clk_ctrl_fields) },
    { "SIZE",               W218X_SD_SIZE,              NULL,                       0 },
    { "OPTION",             W218X_SD_OPTION,            w218x_sd_option_fields,     ARRAY_SIZE(w218x_sd_option_fields) },
    { "ERR_STS1",           W218X_SD_ERR_STS1,          NULL,                       0 },
    { "ERR_STS2",           W218X_SD_ERR_STS2,          w218x_sd_err_sts2_fields,   ARRAY_SIZE(w218x_sd_err_sts2_fields) },
    { "BUF0",               W218X_SD_BUF0,              NULL,                       0 },
    { "SDIO_MODE",          W218X_SD_SDIO_MODE,         NULL,                       0 },
    { "SDIO_INFO1",         W218X_SD_SDIO_INFO1,        NULL,                       0 },
    { "SDIO_INFO1_MASK",    W218X_SD_SDIO_INFO1_MASK,   NULL,                       0 },
    { "CC_EXT_MODE",        W218X_SD_CC_EXT_MODE,       NULL,                       0 },
    { "SOFT_RST",           W218X_SD_SOFT_RST,          w218x_sd_soft_rst_fields,   ARRAY_SIZE(w218x_sd_soft_rst_fields) },
    { "VERSION",            W218X_SD_VERSION,           NULL,                       0 },
    { "PWR",                W218X_SD_PWR,               w218x_sd_pwr_fields,        ARRAY_SIZE(w218x_sd_pwr_fields) },
};

const DebugRegs w218x_sd_debug_regs = {
    .regs = w218x_sd_regs,
    .count = ARRAY_SIZE(w218x_sd_regs),
    .reg_size = 1,
    .addr_digits = 4,
};
