#include "qemu/osdep.h"
#include "gpio1-regs.h"

static const DebugRegField gpio1_gp_mn_clk_mdiv_fields[] = {
    {"MDIV",    GPIO1_GP_MN_CLK_MDIV_MDIV,  GPIO1_GP_MN_CLK_MDIV_MDIV_SHIFT,    NULL,   0},
};

static const DebugRegField gpio1_gp_mn_clk_ndiv_fields[] = {
    {"NDIV",    GPIO1_GP_MN_CLK_NDIV_NDIV,  GPIO1_GP_MN_CLK_NDIV_NDIV_SHIFT,    NULL,   0},
};

static const DebugRegField gpio1_gp_mn_clk_duty_fields[] = {
    {"DUTY",    GPIO1_GP_MN_CLK_DUTY_DUTY,  GPIO1_GP_MN_CLK_DUTY_DUTY_SHIFT,    NULL,   0},
};

static const DebugReg gpio1_regs[] = {
    {"INT_EN_0",            GPIO1_INT_EN_0,         NULL,                           0},
    {"INT_EN_1",            GPIO1_INT_EN_1,         NULL,                           0},
    {"INT_EN_4",            GPIO1_INT_EN_4,         NULL,                           0},
    {"INT_POLARITY_0",      GPIO1_INT_POLARITY_0,   NULL,                           0},
    {"INT_POLARITY_1",      GPIO1_INT_POLARITY_1,   NULL,                           0},
    {"INT_POLARITY_4",      GPIO1_INT_POLARITY_4,   NULL,                           0},
    {"INT_CLEAR_0",         GPIO1_INT_CLEAR_0,      NULL,                           0},
    {"INT_CLEAR_1",         GPIO1_INT_CLEAR_1,      NULL,                           0},
    {"INT_CLEAR_4",         GPIO1_INT_CLEAR_4,      NULL,                           0},
    {"INT_STATUS_0",        GPIO1_INT_STATUS_0,     NULL,                           0},
    {"INT_STATUS_1",        GPIO1_INT_STATUS_1,     NULL,                           0},
    {"INT_STATUS_4",        GPIO1_INT_STATUS_4,     NULL,                           0},
    {"OE_0",                GPIO1_OE_0,             NULL,                           0},
    {"OE_1",                GPIO1_OE_1,             NULL,                           0},
    {"OE_4",                GPIO1_OE_4,             NULL,                           0},
    {"OUT_0",               GPIO1_OUT_0,            NULL,                           0},
    {"OUT_1",               GPIO1_OUT_1,            NULL,                           0},
    {"OUT_4",               GPIO1_OUT_4,            NULL,                           0},
    {"IN_0",                GPIO1_IN_0,             NULL,                           0},
    {"IN_1",                GPIO1_IN_1,             NULL,                           0},
    {"IN_4",                GPIO1_IN_4,             NULL,                           0},
    {"FUNC_SEL_0",          GPIO1_FUNC_SEL_0,       NULL,                           0},
    {"FUNC_SEL_1",          GPIO1_FUNC_SEL_1,       NULL,                           0},
    {"FUNC_SEL_4",          GPIO1_FUNC_SEL_4,       NULL,                           0},
    {"UNK60",               GPIO1_UNK60,            NULL,                           0},
    {"INT_DETECT_CTL_0",    GPIO1_INT_DETECT_CTL_0, NULL,                           0},
    {"INT_DETECT_CTL_1",    GPIO1_INT_DETECT_CTL_1, NULL,                           0},
    {"INT_DETECT_CTL_4",    GPIO1_INT_DETECT_CTL_4, NULL,                           0},
    {"GP_MN_CLK_MDIV",      GPIO1_GP_MN_CLK_MDIV,   gpio1_gp_mn_clk_mdiv_fields,    ARRAY_SIZE(gpio1_gp_mn_clk_mdiv_fields)},
    {"GP_MN_CLK_NDIV",      GPIO1_GP_MN_CLK_NDIV,   gpio1_gp_mn_clk_ndiv_fields,    ARRAY_SIZE(gpio1_gp_mn_clk_ndiv_fields)},
    {"GP_MN_CLK_DUTY",      GPIO1_GP_MN_CLK_DUTY,   gpio1_gp_mn_clk_duty_fields,    ARRAY_SIZE(gpio1_gp_mn_clk_duty_fields)},
    {"PAD_CTL_0",           GPIO1_PAD_CTL_0,        NULL,                           0},
    {"PAD_CTL_1",           GPIO1_PAD_CTL_1,        NULL,                           0},
    {"PAD_CTL_2",           GPIO1_PAD_CTL_2,        NULL,                           0},
    {"PAD_CTL_3",           GPIO1_PAD_CTL_3,        NULL,                           0},
    {"PAD_CTL_4",           GPIO1_PAD_CTL_4,        NULL,                           0},
    {"PULL_EN_0",           GPIO1_PULL_EN_0,        NULL,                           0},
    {"PULL_EN_1",           GPIO1_PULL_EN_1,        NULL,                           0},
    {"PULL_EN_4",           GPIO1_PULL_EN_4,        NULL,                           0},
    {"PULL_SEL_0",          GPIO1_PULL_SEL_0,       NULL,                           0},
    {"PULL_SEL_1",          GPIO1_PULL_SEL_1,       NULL,                           0},
    {"PULL_SEL_4",          GPIO1_PULL_SEL_4,       NULL,                           0},
};

const DebugRegs qcom_gpio1_debug_regs = {
    .regs = gpio1_regs,
    .count = ARRAY_SIZE(gpio1_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
