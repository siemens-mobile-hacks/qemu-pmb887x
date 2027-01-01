#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField clk_pll0_mode_fields[] = {
    {"PLL_OUTCTRL",     CLK_PLL0_MODE_PLL_OUTCTRL,  CLK_PLL0_MODE_PLL_OUTCTRL_SHIFT,    NULL,   0},
    {"PLL_BYPASSNL",    CLK_PLL0_MODE_PLL_BYPASSNL, CLK_PLL0_MODE_PLL_BYPASSNL_SHIFT,   NULL,   0},
    {"PLL_RESET_N",     CLK_PLL0_MODE_PLL_RESET_N,  CLK_PLL0_MODE_PLL_RESET_N_SHIFT,    NULL,   0},
    {"PLL_PLLTEST",     CLK_PLL0_MODE_PLL_PLLTEST,  CLK_PLL0_MODE_PLL_PLLTEST_SHIFT,    NULL,   0},
    {"PLL_PRE_DIV",     CLK_PLL0_MODE_PLL_PRE_DIV,  CLK_PLL0_MODE_PLL_PRE_DIV_SHIFT,    NULL,   0},
};

static const DebugRegField clk_pll0_lmn_fields[] = {
    {"L",   CLK_PLL0_LMN_L, CLK_PLL0_LMN_L_SHIFT,   NULL,   0},
    {"N",   CLK_PLL0_LMN_N, CLK_PLL0_LMN_N_SHIFT,   NULL,   0},
    {"M",   CLK_PLL0_LMN_M, CLK_PLL0_LMN_M_SHIFT,   NULL,   0},
};

static const DebugRegField clk_pll1_mode_fields[] = {
    {"PLL_OUTCTRL",     CLK_PLL1_MODE_PLL_OUTCTRL,  CLK_PLL1_MODE_PLL_OUTCTRL_SHIFT,    NULL,   0},
    {"PLL_BYPASSNL",    CLK_PLL1_MODE_PLL_BYPASSNL, CLK_PLL1_MODE_PLL_BYPASSNL_SHIFT,   NULL,   0},
    {"PLL_RESET_N",     CLK_PLL1_MODE_PLL_RESET_N,  CLK_PLL1_MODE_PLL_RESET_N_SHIFT,    NULL,   0},
    {"PLL_PLLTEST",     CLK_PLL1_MODE_PLL_PLLTEST,  CLK_PLL1_MODE_PLL_PLLTEST_SHIFT,    NULL,   0},
    {"PLL_PRE_DIV",     CLK_PLL1_MODE_PLL_PRE_DIV,  CLK_PLL1_MODE_PLL_PRE_DIV_SHIFT,    NULL,   0},
};

static const DebugRegField clk_pll1_lmn_fields[] = {
    {"L",   CLK_PLL1_LMN_L, CLK_PLL1_LMN_L_SHIFT,   NULL,   0},
    {"N",   CLK_PLL1_LMN_N, CLK_PLL1_LMN_N_SHIFT,   NULL,   0},
    {"M",   CLK_PLL1_LMN_M, CLK_PLL1_LMN_M_SHIFT,   NULL,   0},
};

static const DebugRegField clk_analog_clk_0_fields[] = {
    {"UNK4",    CLK_ANALOG_CLK_0_UNK4,  CLK_ANALOG_CLK_0_UNK4_SHIFT,    NULL,   0},
};

static const DebugRegField clk_arm_clk_mn_fields[] = {
    {"NOT_2D",  CLK_ARM_CLK_MN_NOT_2D,  CLK_ARM_CLK_MN_NOT_2D_SHIFT,    NULL,   0},
    {"M",       CLK_ARM_CLK_MN_M,       CLK_ARM_CLK_MN_M_SHIFT,         NULL,   0},
};

static const DebugRegValue clk_clk_arm_clk_div_source_a_values[] = {
    {"TCXO",    CLK_ARM_CLK_DIV_SOURCE_A_TCXO},
    {"PLL0",    CLK_ARM_CLK_DIV_SOURCE_A_PLL0},
    {"PLL1",    CLK_ARM_CLK_DIV_SOURCE_A_PLL1},
};

static const DebugRegField clk_arm_clk_div_fields[] = {
    {"SOURCE_A",    CLK_ARM_CLK_DIV_SOURCE_A,   CLK_ARM_CLK_DIV_SOURCE_A_SHIFT,     clk_clk_arm_clk_div_source_a_values,    ARRAY_SIZE(clk_clk_arm_clk_div_source_a_values)},
    {"DIVIDER_A",   CLK_ARM_CLK_DIV_DIVIDER_A,  CLK_ARM_CLK_DIV_DIVIDER_A_SHIFT,    NULL,                                   0},
    {"MN_EN",       CLK_ARM_CLK_DIV_MN_EN,      CLK_ARM_CLK_DIV_MN_EN_SHIFT,        NULL,                                   0},
    {"SOURCE_B",    CLK_ARM_CLK_DIV_SOURCE_B,   CLK_ARM_CLK_DIV_SOURCE_B_SHIFT,     NULL,                                   0},
    {"DIVIDER_B",   CLK_ARM_CLK_DIV_DIVIDER_B,  CLK_ARM_CLK_DIV_DIVIDER_B_SHIFT,    NULL,                                   0},
    {"N_M_INV",     CLK_ARM_CLK_DIV_N_M_INV,    CLK_ARM_CLK_DIV_N_M_INV_SHIFT,      NULL,                                   0},
};

static const DebugRegField clk_arm_clk_off_fields[] = {
    {"ARM", CLK_ARM_CLK_OFF_ARM,    CLK_ARM_CLK_OFF_ARM_SHIFT,  NULL,   0},
};

static const DebugRegField clk_arm_clk_apply_fields[] = {
    {"APPLY",   CLK_ARM_CLK_APPLY_APPLY,    CLK_ARM_CLK_APPLY_APPLY_SHIFT,  NULL,   0},
};

static const DebugRegField clk_hclk_div_fields[] = {
    {"DIVIDER", CLK_HCLK_DIV_DIVIDER,   CLK_HCLK_DIV_DIVIDER_SHIFT, NULL,   0},
};

static const DebugRegField clk_mdsp_clk_mn_fields[] = {
    {"NOT_2D",  CLK_MDSP_CLK_MN_NOT_2D, CLK_MDSP_CLK_MN_NOT_2D_SHIFT,   NULL,   0},
    {"M",       CLK_MDSP_CLK_MN_M,      CLK_MDSP_CLK_MN_M_SHIFT,        NULL,   0},
};

static const DebugRegValue clk_clk_mdsp_clk_div_source_a_values[] = {
    {"TCXO",    CLK_MDSP_CLK_DIV_SOURCE_A_TCXO},
    {"PLL0",    CLK_MDSP_CLK_DIV_SOURCE_A_PLL0},
    {"PLL1",    CLK_MDSP_CLK_DIV_SOURCE_A_PLL1},
};

static const DebugRegField clk_mdsp_clk_div_fields[] = {
    {"SOURCE_A",    CLK_MDSP_CLK_DIV_SOURCE_A,  CLK_MDSP_CLK_DIV_SOURCE_A_SHIFT,    clk_clk_mdsp_clk_div_source_a_values,   ARRAY_SIZE(clk_clk_mdsp_clk_div_source_a_values)},
    {"DIVIDER_A",   CLK_MDSP_CLK_DIV_DIVIDER_A, CLK_MDSP_CLK_DIV_DIVIDER_A_SHIFT,   NULL,                                   0},
    {"MN_EN",       CLK_MDSP_CLK_DIV_MN_EN,     CLK_MDSP_CLK_DIV_MN_EN_SHIFT,       NULL,                                   0},
    {"SOURCE_B",    CLK_MDSP_CLK_DIV_SOURCE_B,  CLK_MDSP_CLK_DIV_SOURCE_B_SHIFT,    NULL,                                   0},
    {"DIVIDER_B",   CLK_MDSP_CLK_DIV_DIVIDER_B, CLK_MDSP_CLK_DIV_DIVIDER_B_SHIFT,   NULL,                                   0},
    {"N_M_INV",     CLK_MDSP_CLK_DIV_N_M_INV,   CLK_MDSP_CLK_DIV_N_M_INV_SHIFT,     NULL,                                   0},
};

static const DebugRegField clk_mdsp_clk_apply_fields[] = {
    {"APPLY",   CLK_MDSP_CLK_APPLY_APPLY,   CLK_MDSP_CLK_APPLY_APPLY_SHIFT, NULL,   0},
};

static const DebugRegValue clk_clk_adsp_clk_div_source_a_values[] = {
    {"TCXO",    CLK_ADSP_CLK_DIV_SOURCE_A_TCXO},
    {"PLL0",    CLK_ADSP_CLK_DIV_SOURCE_A_PLL0},
    {"PLL1",    CLK_ADSP_CLK_DIV_SOURCE_A_PLL1},
};

static const DebugRegField clk_adsp_clk_div_fields[] = {
    {"SOURCE_A",    CLK_ADSP_CLK_DIV_SOURCE_A,  CLK_ADSP_CLK_DIV_SOURCE_A_SHIFT,    clk_clk_adsp_clk_div_source_a_values,   ARRAY_SIZE(clk_clk_adsp_clk_div_source_a_values)},
    {"DIVIDER_A",   CLK_ADSP_CLK_DIV_DIVIDER_A, CLK_ADSP_CLK_DIV_DIVIDER_A_SHIFT,   NULL,                                   0},
    {"MN_EN",       CLK_ADSP_CLK_DIV_MN_EN,     CLK_ADSP_CLK_DIV_MN_EN_SHIFT,       NULL,                                   0},
    {"SOURCE_B",    CLK_ADSP_CLK_DIV_SOURCE_B,  CLK_ADSP_CLK_DIV_SOURCE_B_SHIFT,    NULL,                                   0},
    {"DIVIDER_B",   CLK_ADSP_CLK_DIV_DIVIDER_B, CLK_ADSP_CLK_DIV_DIVIDER_B_SHIFT,   NULL,                                   0},
    {"UNK16",       CLK_ADSP_CLK_DIV_UNK16,     CLK_ADSP_CLK_DIV_UNK16_SHIFT,       NULL,                                   0},
};

static const DebugRegField clk_adsp_clk_apply_fields[] = {
    {"APPLY",   CLK_ADSP_CLK_APPLY_APPLY,   CLK_ADSP_CLK_APPLY_APPLY_SHIFT, NULL,   0},
};

static const DebugRegField clk_msm_clk_ena0_fields[] = {
    {"GRP",         CLK_MSM_CLK_ENA0_GRP,       CLK_MSM_CLK_ENA0_GRP_SHIFT,         NULL,   0},
    {"MMC",         CLK_MSM_CLK_ENA0_MMC,       CLK_MSM_CLK_ENA0_MMC_SHIFT,         NULL,   0},
    {"VIDEO",       CLK_MSM_CLK_ENA0_VIDEO,     CLK_MSM_CLK_ENA0_VIDEO_SHIFT,       NULL,   0},
    {"CAMERA",      CLK_MSM_CLK_ENA0_CAMERA,    CLK_MSM_CLK_ENA0_CAMERA_SHIFT,      NULL,   0},
    {"GPS_0",       CLK_MSM_CLK_ENA0_GPS_0,     CLK_MSM_CLK_ENA0_GPS_0_SHIFT,       NULL,   0},
    {"GPS_1",       CLK_MSM_CLK_ENA0_GPS_1,     CLK_MSM_CLK_ENA0_GPS_1_SHIFT,       NULL,   0},
    {"MODEM",       CLK_MSM_CLK_ENA0_MODEM,     CLK_MSM_CLK_ENA0_MODEM_SHIFT,       NULL,   0},
    {"WCDMA",       CLK_MSM_CLK_ENA0_WCDMA,     CLK_MSM_CLK_ENA0_WCDMA_SHIFT,       NULL,   0},
    {"GSM_MN",      CLK_MSM_CLK_ENA0_GSM_MN,    CLK_MSM_CLK_ENA0_GSM_MN_SHIFT,      NULL,   0},
    {"GSM",         CLK_MSM_CLK_ENA0_GSM,       CLK_MSM_CLK_ENA0_GSM_SHIFT,         NULL,   0},
    {"MDSP",        CLK_MSM_CLK_ENA0_MDSP,      CLK_MSM_CLK_ENA0_MDSP_SHIFT,        NULL,   0},
    {"ADSP",        CLK_MSM_CLK_ENA0_ADSP,      CLK_MSM_CLK_ENA0_ADSP_SHIFT,        NULL,   0},
    {"CODEC_0",     CLK_MSM_CLK_ENA0_CODEC_0,   CLK_MSM_CLK_ENA0_CODEC_0_SHIFT,     NULL,   0},
    {"CODEC_1",     CLK_MSM_CLK_ENA0_CODEC_1,   CLK_MSM_CLK_ENA0_CODEC_1_SHIFT,     NULL,   0},
    {"USB_SCLK",    CLK_MSM_CLK_ENA0_USB_SCLK,  CLK_MSM_CLK_ENA0_USB_SCLK_SHIFT,    NULL,   0},
    {"USB_MCLK",    CLK_MSM_CLK_ENA0_USB_MCLK,  CLK_MSM_CLK_ENA0_USB_MCLK_SHIFT,    NULL,   0},
    {"UART_SBI",    CLK_MSM_CLK_ENA0_UART_SBI,  CLK_MSM_CLK_ENA0_UART_SBI_SHIFT,    NULL,   0},
};

static const DebugRegField clk_clk_en2_fields[] = {
    {"UNK0",            CLK_CLK_EN2_UNK0,           CLK_CLK_EN2_UNK0_SHIFT,         NULL,   0},
    {"WCDMA_CIPHER",    CLK_CLK_EN2_WCDMA_CIPHER,   CLK_CLK_EN2_WCDMA_CIPHER_SHIFT, NULL,   0},
    {"UNK2",            CLK_CLK_EN2_UNK2,           CLK_CLK_EN2_UNK2_SHIFT,         NULL,   0},
};

static const DebugRegField clk_unk108_fields[] = {
    {"VIDEO_RESET", CLK_UNK108_VIDEO_RESET, CLK_UNK108_VIDEO_RESET_SHIFT,   NULL,   0},
};

static const DebugRegField clk_gps_clk_status_fields[] = {
    {"STOPPED", CLK_GPS_CLK_STATUS_STOPPED, CLK_GPS_CLK_STATUS_STOPPED_SHIFT,   NULL,   0},
};

static const DebugRegField clk_gsm_clk_0_fields[] = {
    {"RESET",   CLK_GSM_CLK_0_RESET,    CLK_GSM_CLK_0_RESET_SHIFT,  NULL,   0},
    {"N_INV",   CLK_GSM_CLK_0_N_INV,    CLK_GSM_CLK_0_N_INV_SHIFT,  NULL,   0},
};

static const DebugRegField clk_gsm_clk_1_fields[] = {
    {"N_M_INV", CLK_GSM_CLK_1_N_M_INV,  CLK_GSM_CLK_1_N_M_INV_SHIFT,    NULL,   0},
    {"M",       CLK_GSM_CLK_1_M,        CLK_GSM_CLK_1_M_SHIFT,          NULL,   0},
};

static const DebugRegValue clk_clk_pcm_clk_ctl_pcm_mn_src_sel_values[] = {
    {"USB", CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL_USB},
};

static const DebugRegField clk_pcm_clk_ctl_fields[] = {
    {"UNK0",                CLK_PCM_CLK_CTL_UNK0,               CLK_PCM_CLK_CTL_UNK0_SHIFT,             NULL,                                       0},
    {"UNK2",                CLK_PCM_CLK_CTL_UNK2,               CLK_PCM_CLK_CTL_UNK2_SHIFT,             NULL,                                       0},
    {"PCM_MN_EN",           CLK_PCM_CLK_CTL_PCM_MN_EN,          CLK_PCM_CLK_CTL_PCM_MN_EN_SHIFT,        NULL,                                       0},
    {"PCM_MN_DUAL_MODE",    CLK_PCM_CLK_CTL_PCM_MN_DUAL_MODE,   CLK_PCM_CLK_CTL_PCM_MN_DUAL_MODE_SHIFT, NULL,                                       0},
    {"PCM_MN_RES",          CLK_PCM_CLK_CTL_PCM_MN_RES,         CLK_PCM_CLK_CTL_PCM_MN_RES_SHIFT,       NULL,                                       0},
    {"UNK8",                CLK_PCM_CLK_CTL_UNK8,               CLK_PCM_CLK_CTL_UNK8_SHIFT,             NULL,                                       0},
    {"UNK12",               CLK_PCM_CLK_CTL_UNK12,              CLK_PCM_CLK_CTL_UNK12_SHIFT,            NULL,                                       0},
    {"UNK21",               CLK_PCM_CLK_CTL_UNK21,              CLK_PCM_CLK_CTL_UNK21_SHIFT,            NULL,                                       0},
    {"PCM_MN_SRC_SEL",      CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL,     CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL_SHIFT,   clk_clk_pcm_clk_ctl_pcm_mn_src_sel_values,  ARRAY_SIZE(clk_clk_pcm_clk_ctl_pcm_mn_src_sel_values)},
};

static const DebugRegField clk_pcm_mn_ctl0_fields[] = {
    {"PCM_MN_NOT_2D",   CLK_PCM_MN_CTL0_PCM_MN_NOT_2D,  CLK_PCM_MN_CTL0_PCM_MN_NOT_2D_SHIFT,    NULL,   0},
    {"PCM_MN_M",        CLK_PCM_MN_CTL0_PCM_MN_M,       CLK_PCM_MN_CTL0_PCM_MN_M_SHIFT,         NULL,   0},
};

static const DebugRegField clk_pcm_mn_ctl1_fields[] = {
    {"PCM_MN_NOT_N_MINUS_M",    CLK_PCM_MN_CTL1_PCM_MN_NOT_N_MINUS_M,   CLK_PCM_MN_CTL1_PCM_MN_NOT_N_MINUS_M_SHIFT, NULL,   0},
};

static const DebugRegField clk_gps_clk_sel_fields[] = {
    {"UNK1",    CLK_GPS_CLK_SEL_UNK1,   CLK_GPS_CLK_SEL_UNK1_SHIFT,     NULL,   0},
    {"UNK10",   CLK_GPS_CLK_SEL_UNK10,  CLK_GPS_CLK_SEL_UNK10_SHIFT,    NULL,   0},
};

static const DebugRegValue clk_clk_uart_clk_sel_source_values[] = {
    {"TCXO",    CLK_UART_CLK_SEL_SOURCE_TCXO},
};

static const DebugRegField clk_uart_clk_sel_fields[] = {
    {"SOURCE",  CLK_UART_CLK_SEL_SOURCE,    CLK_UART_CLK_SEL_SOURCE_SHIFT,  clk_clk_uart_clk_sel_source_values, ARRAY_SIZE(clk_clk_uart_clk_sel_source_values)},
    {"DIVIDER", CLK_UART_CLK_SEL_DIVIDER,   CLK_UART_CLK_SEL_DIVIDER_SHIFT, NULL,                               0},
};

static const DebugRegValue clk_clk_hkadc_clk_ctl_hkadc_clk_src_sel_values[] = {
    {"TCXO",        CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_TCXO},
    {"USB_XTAL",    CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_USB_XTAL},
};

static const DebugRegField clk_hkadc_clk_ctl_fields[] = {
    {"HKADC_CLK_SRC_SEL",   CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL,    CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_SHIFT,  clk_clk_hkadc_clk_ctl_hkadc_clk_src_sel_values, ARRAY_SIZE(clk_clk_hkadc_clk_ctl_hkadc_clk_src_sel_values)},
    {"UNK2",                CLK_HKADC_CLK_CTL_UNK2,                 CLK_HKADC_CLK_CTL_UNK2_SHIFT,               NULL,                                           0},
    {"EN",                  CLK_HKADC_CLK_CTL_EN,                   CLK_HKADC_CLK_CTL_EN_SHIFT,                 NULL,                                           0},
};

static const DebugRegValue clk_clk_gp_clk_ctl_gp_clk_src_sel_values[] = {
    {"MFI",     CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_MFI},
    {"PCM_MN",  CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_PCM_MN},
};

static const DebugRegField clk_gp_clk_ctl_fields[] = {
    {"GP_CLK_SRC_SEL",  CLK_GP_CLK_CTL_GP_CLK_SRC_SEL,  CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_SHIFT,    clk_clk_gp_clk_ctl_gp_clk_src_sel_values,   ARRAY_SIZE(clk_clk_gp_clk_ctl_gp_clk_src_sel_values)},
    {"GP_CLK_SRC_EN",   CLK_GP_CLK_CTL_GP_CLK_SRC_EN,   CLK_GP_CLK_CTL_GP_CLK_SRC_EN_SHIFT,     NULL,                                       0},
};

static const DebugReg clk_regs[] = {
    {"UNK4",            CLK_UNK4,           NULL,                       0},
    {"USB_RESET",       CLK_USB_RESET,      NULL,                       0},
    {"PLL0_MODE",       CLK_PLL0_MODE,      clk_pll0_mode_fields,       ARRAY_SIZE(clk_pll0_mode_fields)},
    {"PLL0_LMN",        CLK_PLL0_LMN,       clk_pll0_lmn_fields,        ARRAY_SIZE(clk_pll0_lmn_fields)},
    {"UNK14",           CLK_UNK14,          NULL,                       0},
    {"UNK18",           CLK_UNK18,          NULL,                       0},
    {"UNK1C",           CLK_UNK1C,          NULL,                       0},
    {"PLL1_MODE",       CLK_PLL1_MODE,      clk_pll1_mode_fields,       ARRAY_SIZE(clk_pll1_mode_fields)},
    {"PLL1_LMN",        CLK_PLL1_LMN,       clk_pll1_lmn_fields,        ARRAY_SIZE(clk_pll1_lmn_fields)},
    {"UNK38",           CLK_UNK38,          NULL,                       0},
    {"UNK3C",           CLK_UNK3C,          NULL,                       0},
    {"UNK40",           CLK_UNK40,          NULL,                       0},
    {"UNK74",           CLK_UNK74,          NULL,                       0},
    {"ANALOG_CLK_0",    CLK_ANALOG_CLK_0,   clk_analog_clk_0_fields,    ARRAY_SIZE(clk_analog_clk_0_fields)},
    {"ANALOG_CLK_1",    CLK_ANALOG_CLK_1,   NULL,                       0},
    {"ARM_CLK_MN",      CLK_ARM_CLK_MN,     clk_arm_clk_mn_fields,      ARRAY_SIZE(clk_arm_clk_mn_fields)},
    {"ARM_CLK_DIV",     CLK_ARM_CLK_DIV,    clk_arm_clk_div_fields,     ARRAY_SIZE(clk_arm_clk_div_fields)},
    {"ARM_CLK_OFF",     CLK_ARM_CLK_OFF,    clk_arm_clk_off_fields,     ARRAY_SIZE(clk_arm_clk_off_fields)},
    {"ARM_CLK_APPLY",   CLK_ARM_CLK_APPLY,  clk_arm_clk_apply_fields,   ARRAY_SIZE(clk_arm_clk_apply_fields)},
    {"HCLK_DIV",        CLK_HCLK_DIV,       clk_hclk_div_fields,        ARRAY_SIZE(clk_hclk_div_fields)},
    {"MDSP_CLK_MN",     CLK_MDSP_CLK_MN,    clk_mdsp_clk_mn_fields,     ARRAY_SIZE(clk_mdsp_clk_mn_fields)},
    {"MDSP_CLK_DIV",    CLK_MDSP_CLK_DIV,   clk_mdsp_clk_div_fields,    ARRAY_SIZE(clk_mdsp_clk_div_fields)},
    {"MDSP_CLK_APPLY",  CLK_MDSP_CLK_APPLY, clk_mdsp_clk_apply_fields,  ARRAY_SIZE(clk_mdsp_clk_apply_fields)},
    {"ADSP_CLK_MN",     CLK_ADSP_CLK_MN,    NULL,                       0},
    {"ADSP_CLK_DIV",    CLK_ADSP_CLK_DIV,   clk_adsp_clk_div_fields,    ARRAY_SIZE(clk_adsp_clk_div_fields)},
    {"ADSP_CLK_APPLY",  CLK_ADSP_CLK_APPLY, clk_adsp_clk_apply_fields,  ARRAY_SIZE(clk_adsp_clk_apply_fields)},
    {"MSM_CLK_ENA0",    CLK_MSM_CLK_ENA0,   clk_msm_clk_ena0_fields,    ARRAY_SIZE(clk_msm_clk_ena0_fields)},
    {"CLK_EN2",         CLK_CLK_EN2,        clk_clk_en2_fields,         ARRAY_SIZE(clk_clk_en2_fields)},
    {"UNK108",          CLK_UNK108,         clk_unk108_fields,          ARRAY_SIZE(clk_unk108_fields)},
    {"UNK10C",          CLK_UNK10C,         NULL,                       0},
    {"GPS_CLK_STATUS",  CLK_GPS_CLK_STATUS, clk_gps_clk_status_fields,  ARRAY_SIZE(clk_gps_clk_status_fields)},
    {"UNK118",          CLK_UNK118,         NULL,                       0},
    {"UNK11C",          CLK_UNK11C,         NULL,                       0},
    {"UNK120",          CLK_UNK120,         NULL,                       0},
    {"GSM_CLK_0",       CLK_GSM_CLK_0,      clk_gsm_clk_0_fields,       ARRAY_SIZE(clk_gsm_clk_0_fields)},
    {"GSM_CLK_1",       CLK_GSM_CLK_1,      clk_gsm_clk_1_fields,       ARRAY_SIZE(clk_gsm_clk_1_fields)},
    {"UNK12C",          CLK_UNK12C,         NULL,                       0},
    {"UNK130",          CLK_UNK130,         NULL,                       0},
    {"UNK134",          CLK_UNK134,         NULL,                       0},
    {"UNK138",          CLK_UNK138,         NULL,                       0},
    {"PCM_CLK_CTL",     CLK_PCM_CLK_CTL,    clk_pcm_clk_ctl_fields,     ARRAY_SIZE(clk_pcm_clk_ctl_fields)},
    {"PCM_MN_CTL0",     CLK_PCM_MN_CTL0,    clk_pcm_mn_ctl0_fields,     ARRAY_SIZE(clk_pcm_mn_ctl0_fields)},
    {"PCM_MN_CTL1",     CLK_PCM_MN_CTL1,    clk_pcm_mn_ctl1_fields,     ARRAY_SIZE(clk_pcm_mn_ctl1_fields)},
    {"UNK14C",          CLK_UNK14C,         NULL,                       0},
    {"GPS_CLK_SEL",     CLK_GPS_CLK_SEL,    clk_gps_clk_sel_fields,     ARRAY_SIZE(clk_gps_clk_sel_fields)},
    {"UART_CLK_SEL",    CLK_UART_CLK_SEL,   clk_uart_clk_sel_fields,    ARRAY_SIZE(clk_uart_clk_sel_fields)},
    {"HKADC_CLK_CTL",   CLK_HKADC_CLK_CTL,  clk_hkadc_clk_ctl_fields,   ARRAY_SIZE(clk_hkadc_clk_ctl_fields)},
    {"UNK178",          CLK_UNK178,         NULL,                       0},
    {"UNK17C",          CLK_UNK17C,         NULL,                       0},
    {"UNK180",          CLK_UNK180,         NULL,                       0},
    {"UNK184",          CLK_UNK184,         NULL,                       0},
    {"GP_CLK_CTL",      CLK_GP_CLK_CTL,     clk_gp_clk_ctl_fields,      ARRAY_SIZE(clk_gp_clk_ctl_fields)},
    {"UNK18C",          CLK_UNK18C,         NULL,                       0},
    {"UNK190",          CLK_UNK190,         NULL,                       0},
    {"UNK194",          CLK_UNK194,         NULL,                       0},
};

const DebugRegs qcom_clk_debug_regs = {
    .regs = clk_regs,
    .count = ARRAY_SIZE(clk_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
