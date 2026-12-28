#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField sbi_ctrl_fields[] = {
    {"DIVIDER", SBI_CTRL_DIVIDER,   SBI_CTRL_DIVIDER_SHIFT, NULL,   0},
    {"UNK6",    SBI_CTRL_UNK6,      SBI_CTRL_UNK6_SHIFT,    NULL,   0},
};

static const DebugRegValue sbi_sbi_cfg_mode_values[] = {
    {"IMMEDIATE",   SBI_CFG_MODE_IMMEDIATE},
    {"FAST",        SBI_CFG_MODE_FAST},
    {"BLOCK",       SBI_CFG_MODE_BLOCK},
};

static const DebugRegField sbi_cfg_fields[] = {
    {"SLAVE_ID",    SBI_CFG_SLAVE_ID,   SBI_CFG_SLAVE_ID_SHIFT,     NULL,                       0},
    {"MODE",        SBI_CFG_MODE,       SBI_CFG_MODE_SHIFT,         sbi_sbi_cfg_mode_values,    ARRAY_SIZE(sbi_sbi_cfg_mode_values)},
    {"UNK11",       SBI_CFG_UNK11,      SBI_CFG_UNK11_SHIFT,        NULL,                       0},
    {"HW_REQ0_EN",  SBI_CFG_HW_REQ0_EN, SBI_CFG_HW_REQ0_EN_SHIFT,   NULL,                       0},
    {"HW_REQ1_EN",  SBI_CFG_HW_REQ1_EN, SBI_CFG_HW_REQ1_EN_SHIFT,   NULL,                       0},
    {"HW_REQ2_EN",  SBI_CFG_HW_REQ2_EN, SBI_CFG_HW_REQ2_EN_SHIFT,   NULL,                       0},
    {"HW_REQ3_EN",  SBI_CFG_HW_REQ3_EN, SBI_CFG_HW_REQ3_EN_SHIFT,   NULL,                       0},
};

static const DebugRegField sbi_cmd_fields[] = {
    {"DATA",    SBI_CMD_DATA,   SBI_CMD_DATA_SHIFT, NULL,   0},
    {"REG",     SBI_CMD_REG,    SBI_CMD_REG_SHIFT,  NULL,   0},
    {"READ",    SBI_CMD_READ,   SBI_CMD_READ_SHIFT, NULL,   0},
};

static const DebugRegField sbi_rdata_fields[] = {
    {"DATA",    SBI_RDATA_DATA, SBI_RDATA_DATA_SHIFT,   NULL,   0},
};

static const DebugRegField sbi_start_fields[] = {
    {"START",   SBI_START_START,    SBI_START_START_SHIFT,  NULL,   0},
};

static const DebugRegValue sbi_sbi_slave_id_mode_values[] = {
    {"IMMEDIATE",   SBI_SLAVE_ID_MODE_IMMEDIATE},
    {"FAST",        SBI_SLAVE_ID_MODE_FAST},
    {"BLOCK",       SBI_SLAVE_ID_MODE_BLOCK},
};

static const DebugRegField sbi_slave_id_fields[] = {
    {"SLAVE_ID",    SBI_SLAVE_ID_SLAVE_ID,  SBI_SLAVE_ID_SLAVE_ID_SHIFT,    NULL,                           0},
    {"MODE",        SBI_SLAVE_ID_MODE,      SBI_SLAVE_ID_MODE_SHIFT,        sbi_sbi_slave_id_mode_values,   ARRAY_SIZE(sbi_sbi_slave_id_mode_values)},
};

static const DebugRegField sbi_status_fields[] = {
    {"BUSY",    SBI_STATUS_BUSY,    SBI_STATUS_BUSY_SHIFT,  NULL,   0},
};

static const DebugRegField sbi_done_fields[] = {
    {"DONE",    SBI_DONE_DONE,  SBI_DONE_DONE_SHIFT,    NULL,   0},
};

static const DebugRegField sbi_clk_en_fields[] = {
    {"EN",      SBI_CLK_EN_EN,      SBI_CLK_EN_EN_SHIFT,    NULL,   0},
    {"UNK1",    SBI_CLK_EN_UNK1,    SBI_CLK_EN_UNK1_SHIFT,  NULL,   0},
};

static const DebugReg sbi_regs[] = {
    {"CTRL",        SBI_CTRL,       sbi_ctrl_fields,        ARRAY_SIZE(sbi_ctrl_fields)},
    {"CFG",         SBI_CFG,        sbi_cfg_fields,         ARRAY_SIZE(sbi_cfg_fields)},
    {"CMD",         SBI_CMD,        sbi_cmd_fields,         ARRAY_SIZE(sbi_cmd_fields)},
    {"RDATA0",      SBI_RDATA0,     sbi_rdata_fields,       ARRAY_SIZE(sbi_rdata_fields)},
    {"RDATA1",      SBI_RDATA1,     sbi_rdata_fields,       ARRAY_SIZE(sbi_rdata_fields)},
    {"RDATA2",      SBI_RDATA2,     sbi_rdata_fields,       ARRAY_SIZE(sbi_rdata_fields)},
    {"START",       SBI_START,      sbi_start_fields,       ARRAY_SIZE(sbi_start_fields)},
    {"SLAVE_ID",    SBI_SLAVE_ID,   sbi_slave_id_fields,    ARRAY_SIZE(sbi_slave_id_fields)},
    {"STATUS",      SBI_STATUS,     sbi_status_fields,      ARRAY_SIZE(sbi_status_fields)},
    {"DONE",        SBI_DONE,       sbi_done_fields,        ARRAY_SIZE(sbi_done_fields)},
    {"CLK_EN",      SBI_CLK_EN,     sbi_clk_en_fields,      ARRAY_SIZE(sbi_clk_en_fields)},
};

const DebugRegs qcom_sbi_debug_regs = {
    .regs = sbi_regs,
    .count = ARRAY_SIZE(sbi_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
