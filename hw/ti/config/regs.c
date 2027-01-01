#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue config_config_func_mux_ctrl_0_vbus_mode_values[] = {
    {"HARDWARE",    CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_HARDWARE},
    {"VBUS_CTRL",   CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_VBUS_CTRL},
};

static const DebugRegValue config_config_func_mux_ctrl_0_vbus_ctrl_values[] = {
    {"DISCONNECTED",    CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_DISCONNECTED},
    {"INSERTED",        CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_INSERTED},
};

static const DebugRegValue config_config_func_mux_ctrl_0_lru_sel_values[] = {
    {"LRU",     CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_LRU},
    {"DYNAMIC", CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_DYNAMIC},
};

static const DebugRegValue config_config_func_mux_ctrl_0_ctrl_288_1_values[] = {
    {"ULPD",            CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_ULPD},
    {"STATIC_VALID",    CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_STATIC_VALID},
};

static const DebugRegField config_func_mux_ctrl_0_fields[] = {
    {"BVLZ_MASK_OUT",       CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_OUT,       CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_OUT_SHIFT,     NULL,                                               0},
    {"BVLZ_MASK_IN",        CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_IN,        CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_IN_SHIFT,      NULL,                                               0},
    {"PWR_MASK_OUT",        CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_OUT,        CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_OUT_SHIFT,      NULL,                                               0},
    {"PWR_MASK_IN",         CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_IN,         CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_IN_SHIFT,       NULL,                                               0},
    {"NRESET_ENABLE",       CONFIG_FUNC_MUX_CTRL_0_NRESET_ENABLE,       CONFIG_FUNC_MUX_CTRL_0_NRESET_ENABLE_SHIFT,     NULL,                                               0},
    {"VBUS_MODE",           CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE,           CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_SHIFT,         config_config_func_mux_ctrl_0_vbus_mode_values,     ARRAY_SIZE(config_config_func_mux_ctrl_0_vbus_mode_values)},
    {"VBUS_CTRL",           CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL,           CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_SHIFT,         config_config_func_mux_ctrl_0_vbus_ctrl_values,     ARRAY_SIZE(config_config_func_mux_ctrl_0_vbus_ctrl_values)},
    {"LRU_SEL",             CONFIG_FUNC_MUX_CTRL_0_LRU_SEL,             CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_SHIFT,           config_config_func_mux_ctrl_0_lru_sel_values,       ARRAY_SIZE(config_config_func_mux_ctrl_0_lru_sel_values)},
    {"LB_RESET_DISABLE",    CONFIG_FUNC_MUX_CTRL_0_LB_RESET_DISABLE,    CONFIG_FUNC_MUX_CTRL_0_LB_RESET_DISABLE_SHIFT,  NULL,                                               0},
    {"CTRL_288_1",          CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1,          CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_SHIFT,        config_config_func_mux_ctrl_0_ctrl_288_1_values,    ARRAY_SIZE(config_config_func_mux_ctrl_0_ctrl_288_1_values)},
};

static const DebugRegField config_func_mux_ctrl_2_fields[] = {
    {"IT_OBS",      CONFIG_FUNC_MUX_CTRL_2_IT_OBS,      CONFIG_FUNC_MUX_CTRL_2_IT_OBS_SHIFT,        NULL,   0},
    {"DMAREQ_OBS",  CONFIG_FUNC_MUX_CTRL_2_DMAREQ_OBS,  CONFIG_FUNC_MUX_CTRL_2_DMAREQ_OBS_SHIFT,    NULL,   0},
};

static const DebugRegValue config_config_comp_mode_ctrl_0_conf_compatibility_r_values[] = {
    {"NATIVE_MODE", CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R_NATIVE_MODE},
};

static const DebugRegField config_comp_mode_ctrl_0_fields[] = {
    {"CONF_COMPATIBILITY_R",    CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R,   CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R_SHIFT, config_config_comp_mode_ctrl_0_conf_compatibility_r_values, ARRAY_SIZE(config_config_comp_mode_ctrl_0_conf_compatibility_r_values)},
};

static const DebugRegField config_func_mux_ctrl_4_fields[] = {
    {"CONF_MCBSP1_SYNC_R",  CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_SYNC_R,  CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_SYNC_R_SHIFT,    NULL,   0},
    {"CONF_MCBSP1_DOUT_R",  CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_DOUT_R,  CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_DOUT_R_SHIFT,    NULL,   0},
    {"CONF_CAM_EXCLK_R",    CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_EXCLK_R,    CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_EXCLK_R_SHIFT,      NULL,   0},
    {"CONF_CAM_LCLK_R",     CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_LCLK_R,     CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_LCLK_R_SHIFT,       NULL,   0},
    {"CONF_CAM_D_7_R",      CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_D_7_R,      CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_D_7_R_SHIFT,        NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_5_fields[] = {
    {"CONF_CAM_D_6_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_6_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_6_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_5_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_5_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_5_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_4_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_4_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_4_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_3_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_3_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_3_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_2_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_2_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_2_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_1_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_1_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_1_R_SHIFT,    NULL,   0},
    {"CONF_CAM_D_0_R",  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_0_R,  CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_0_R_SHIFT,    NULL,   0},
    {"CONF_CAM_VS_R",   CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_VS_R,   CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_VS_R_SHIFT,     NULL,   0},
    {"CONF_CAM_HS_R",   CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_HS_R,   CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_HS_R_SHIFT,     NULL,   0},
    {"CONF_CAM_RSTZ_R", CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_RSTZ_R, CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_RSTZ_R_SHIFT,   NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_6_fields[] = {
    {"CONF_TX3_R",      CONFIG_FUNC_MUX_CTRL_6_CONF_TX3_R,      CONFIG_FUNC_MUX_CTRL_6_CONF_TX3_R_SHIFT,        NULL,   0},
    {"CONF_RX3_R",      CONFIG_FUNC_MUX_CTRL_6_CONF_RX3_R,      CONFIG_FUNC_MUX_CTRL_6_CONF_RX3_R_SHIFT,        NULL,   0},
    {"CONF_GPIO_15_R",  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_15_R,  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_15_R_SHIFT,    NULL,   0},
    {"CONF_GPIO_14_R",  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_14_R,  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_14_R_SHIFT,    NULL,   0},
    {"CONF_GPIO_13_R",  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_13_R,  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_13_R_SHIFT,    NULL,   0},
    {"CONF_GPIO_12_R",  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_12_R,  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_12_R_SHIFT,    NULL,   0},
    {"CONF_GPIO_11_R",  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_11_R,  CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_11_R_SHIFT,    NULL,   0},
    {"CONF_GPIO_7_R",   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_7_R,   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_7_R_SHIFT,     NULL,   0},
    {"CONF_GPIO_6_R",   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_6_R,   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_6_R_SHIFT,     NULL,   0},
    {"CONF_GPIO_4_R",   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_4_R,   CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_4_R_SHIFT,     NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_7_fields[] = {
    {"CONF_GPIO_3_R",   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_3_R,   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_3_R_SHIFT,     NULL,   0},
    {"CONF_GPIO_2_R",   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_2_R,   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_2_R_SHIFT,     NULL,   0},
    {"CONF_GPIO_1_R",   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_1_R,   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_1_R_SHIFT,     NULL,   0},
    {"CONF_GPIO_0_R",   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_0_R,   CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_0_R_SHIFT,     NULL,   0},
    {"CONF_ARMIO_5_R",  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_5_R,  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_5_R_SHIFT,    NULL,   0},
    {"CONF_ARMIO_4_R",  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_4_R,  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_4_R_SHIFT,    NULL,   0},
    {"CONF_ARMIO_2_R",  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_2_R,  CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_2_R_SHIFT,    NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_8_fields[] = {
    {"CONF_WIRE_SDI_R",     CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDI_R,     CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDI_R_SHIFT,   NULL,   0},
    {"CONF_WIRE_SDO_R",     CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDO_R,     CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDO_R_SHIFT,   NULL,   0},
    {"CONF_WIRE_SCLK_R",    CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SCLK_R,    CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SCLK_R_SHIFT,  NULL,   0},
    {"CONF_WIRE_NSCS0_R",   CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS0_R,   CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS0_R_SHIFT, NULL,   0},
    {"CONF_WIRE_NSCS3_R",   CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS3_R,   CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS3_R_SHIFT, NULL,   0},
    {"CONF_ARM_BOOT_R",     CONFIG_FUNC_MUX_CTRL_8_CONF_ARM_BOOT_R,     CONFIG_FUNC_MUX_CTRL_8_CONF_ARM_BOOT_R_SHIFT,   NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_9_fields[] = {
    {"CONF_COM_SHUTDOWN_R", CONFIG_FUNC_MUX_CTRL_9_CONF_COM_SHUTDOWN_R, CONFIG_FUNC_MUX_CTRL_9_CONF_COM_SHUTDOWN_R_SHIFT,   NULL,   0},
    {"CONF_MCBSP3_CLK_R",   CONFIG_FUNC_MUX_CTRL_9_CONF_MCBSP3_CLK_R,   CONFIG_FUNC_MUX_CTRL_9_CONF_MCBSP3_CLK_R_SHIFT,     NULL,   0},
    {"CONF_RTS1_R",         CONFIG_FUNC_MUX_CTRL_9_CONF_RTS1_R,         CONFIG_FUNC_MUX_CTRL_9_CONF_RTS1_R_SHIFT,           NULL,   0},
    {"CONF_TX1_R",          CONFIG_FUNC_MUX_CTRL_9_CONF_TX1_R,          CONFIG_FUNC_MUX_CTRL_9_CONF_TX1_R_SHIFT,            NULL,   0},
    {"CONF_MCSI1_DOUT_R",   CONFIG_FUNC_MUX_CTRL_9_CONF_MCSI1_DOUT_R,   CONFIG_FUNC_MUX_CTRL_9_CONF_MCSI1_DOUT_R_SHIFT,     NULL,   0},
    {"CONF_UARTS_CLKREQ_R", CONFIG_FUNC_MUX_CTRL_9_CONF_UARTS_CLKREQ_R, CONFIG_FUNC_MUX_CTRL_9_CONF_UARTS_CLKREQ_R_SHIFT,   NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_a_fields[] = {
    {"CONF_UARTS_CLKIO_R",  CONFIG_FUNC_MUX_CTRL_A_CONF_UARTS_CLKIO_R,  CONFIG_FUNC_MUX_CTRL_A_CONF_UARTS_CLKIO_R_SHIFT,    NULL,   0},
    {"CONF_MCSI1_SYNC_R",   CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_SYNC_R,   CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_SYNC_R_SHIFT,     NULL,   0},
    {"CONF_MCSI1_BCLK_R",   CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_BCLK_R,   CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_BCLK_R_SHIFT,     NULL,   0},
    {"CONF_MCSI1_DIN_R",    CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_DIN_R,    CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_DIN_R_SHIFT,      NULL,   0},
    {"CONF_CLK32K_OUT_R",   CONFIG_FUNC_MUX_CTRL_A_CONF_CLK32K_OUT_R,   CONFIG_FUNC_MUX_CTRL_A_CONF_CLK32K_OUT_R_SHIFT,     NULL,   0},
    {"CONF_MMC_DAT2_R",     CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT2_R,     CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT2_R_SHIFT,       NULL,   0},
    {"CONF_MMC_DAT1_R",     CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT1_R,     CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT1_R_SHIFT,       NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_b_fields[] = {
    {"CONF_MCSI2_CLK_R",    CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_CLK_R,    CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_CLK_R_SHIFT,      NULL,   0},
    {"CONF_MCSI2_DIN_R",    CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DIN_R,    CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DIN_R_SHIFT,      NULL,   0},
    {"CONF_MCSI2_DOUT_R",   CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DOUT_R,   CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DOUT_R_SHIFT,     NULL,   0},
    {"CONF_MCSI2_SYNC_R",   CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_SYNC_R,   CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_SYNC_R_SHIFT,     NULL,   0},
    {"CONF_COM_MCLK_REQ_R", CONFIG_FUNC_MUX_CTRL_B_CONF_COM_MCLK_REQ_R, CONFIG_FUNC_MUX_CTRL_B_CONF_COM_MCLK_REQ_R_SHIFT,   NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_c_fields[] = {
    {"CONF_MCBSP2_DIN_R",   CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DIN_R,   CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DIN_R_SHIFT,     NULL,   0},
    {"CONF_MCBSP2_CLKR_R",  CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_CLKR_R,  CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_CLKR_R_SHIFT,    NULL,   0},
    {"CONF_MCBSP2_RSYNC_R", CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_RSYNC_R, CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_RSYNC_R_SHIFT,   NULL,   0},
    {"CONF_MCBSP2_DOUT_R",  CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DOUT_R,  CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DOUT_R_SHIFT,    NULL,   0},
    {"CONF_RX2_R",          CONFIG_FUNC_MUX_CTRL_C_CONF_RX2_R,          CONFIG_FUNC_MUX_CTRL_C_CONF_RX2_R_SHIFT,            NULL,   0},
    {"CONF_CTS2_R",         CONFIG_FUNC_MUX_CTRL_C_CONF_CTS2_R,         CONFIG_FUNC_MUX_CTRL_C_CONF_CTS2_R_SHIFT,           NULL,   0},
    {"CONF_RTS2_R",         CONFIG_FUNC_MUX_CTRL_C_CONF_RTS2_R,         CONFIG_FUNC_MUX_CTRL_C_CONF_RTS2_R_SHIFT,           NULL,   0},
    {"CONF_TX2_R",          CONFIG_FUNC_MUX_CTRL_C_CONF_TX2_R,          CONFIG_FUNC_MUX_CTRL_C_CONF_TX2_R_SHIFT,            NULL,   0},
};

static const DebugRegField config_func_mux_ctrl_d_fields[] = {
    {"CONF_NFCS2_R",    CONFIG_FUNC_MUX_CTRL_D_CONF_NFCS2_R,    CONFIG_FUNC_MUX_CTRL_D_CONF_NFCS2_R_SHIFT,      NULL,   0},
    {"CONF_MMC_DAT3_R", CONFIG_FUNC_MUX_CTRL_D_CONF_MMC_DAT3_R, CONFIG_FUNC_MUX_CTRL_D_CONF_MMC_DAT3_R_SHIFT,   NULL,   0},
};

static const DebugRegValue config_config_pull_dwn_ctrl_0_conf_pden_mcbsp1_din_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_0_conf_pden_cam_d_5_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_0_conf_pden_cam_d_3_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_0_conf_pden_cam_d_2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_0_conf_pden_cam_hs_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_DISABLED},
};

static const DebugRegField config_pull_dwn_ctrl_0_fields[] = {
    {"CONF_PDEN_MCBSP1_DIN_R",  CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R,  CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_SHIFT,    config_config_pull_dwn_ctrl_0_conf_pden_mcbsp1_din_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_0_conf_pden_mcbsp1_din_r_values)},
    {"CONF_PDEN_CAM_D_5_R",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R,     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_SHIFT,       config_config_pull_dwn_ctrl_0_conf_pden_cam_d_5_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_0_conf_pden_cam_d_5_r_values)},
    {"CONF_PDEN_CAM_D_3_R",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R,     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_SHIFT,       config_config_pull_dwn_ctrl_0_conf_pden_cam_d_3_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_0_conf_pden_cam_d_3_r_values)},
    {"CONF_PDEN_CAM_D_2_R",     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R,     CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_SHIFT,       config_config_pull_dwn_ctrl_0_conf_pden_cam_d_2_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_0_conf_pden_cam_d_2_r_values)},
    {"CONF_PDEN_CAM_HS_R",      CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R,      CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_SHIFT,        config_config_pull_dwn_ctrl_0_conf_pden_cam_hs_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_0_conf_pden_cam_hs_r_values)},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_15_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_14_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_13_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_12_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_11_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_7_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_6_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_4_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_3_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_1_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_gpio_0_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_armio_5_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_armio_4_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_armio_2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_wire_sdi_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_nemu0_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_nemu1_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_arm_boot_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_1_conf_pden_mcbsp3_clk_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_DISABLED},
};

static const DebugRegField config_pull_dwn_ctrl_1_fields[] = {
    {"CONF_PDEN_GPIO_15_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_gpio_15_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_15_r_values)},
    {"CONF_PDEN_GPIO_14_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_gpio_14_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_14_r_values)},
    {"CONF_PDEN_GPIO_13_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_gpio_13_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_13_r_values)},
    {"CONF_PDEN_GPIO_12_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_gpio_12_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_12_r_values)},
    {"CONF_PDEN_GPIO_11_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_gpio_11_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_11_r_values)},
    {"CONF_PDEN_GPIO_7_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_7_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_7_r_values)},
    {"CONF_PDEN_GPIO_6_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_6_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_6_r_values)},
    {"CONF_PDEN_GPIO_4_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_4_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_4_r_values)},
    {"CONF_PDEN_GPIO_3_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_3_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_3_r_values)},
    {"CONF_PDEN_GPIO_2_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_2_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_2_r_values)},
    {"CONF_PDEN_GPIO_1_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_1_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_1_r_values)},
    {"CONF_PDEN_GPIO_0_R",      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R,      CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_SHIFT,        config_config_pull_dwn_ctrl_1_conf_pden_gpio_0_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_gpio_0_r_values)},
    {"CONF_PDEN_ARMIO_5_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_armio_5_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_armio_5_r_values)},
    {"CONF_PDEN_ARMIO_4_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_armio_4_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_armio_4_r_values)},
    {"CONF_PDEN_ARMIO_2_R",     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R,     CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_SHIFT,       config_config_pull_dwn_ctrl_1_conf_pden_armio_2_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_armio_2_r_values)},
    {"CONF_PDEN_WIRE_SDI_R",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R,    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_SHIFT,      config_config_pull_dwn_ctrl_1_conf_pden_wire_sdi_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_wire_sdi_r_values)},
    {"CONF_PDEN_NEMU0_R",       CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R,       CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_SHIFT,         config_config_pull_dwn_ctrl_1_conf_pden_nemu0_r_values,         ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_nemu0_r_values)},
    {"CONF_PDEN_NEMU1_R",       CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R,       CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_SHIFT,         config_config_pull_dwn_ctrl_1_conf_pden_nemu1_r_values,         ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_nemu1_r_values)},
    {"CONF_PDEN_ARM_BOOT_R",    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R,    CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_SHIFT,      config_config_pull_dwn_ctrl_1_conf_pden_arm_boot_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_arm_boot_r_values)},
    {"CONF_PDEN_MCBSP3_CLK_R",  CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R,  CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_SHIFT,    config_config_pull_dwn_ctrl_1_conf_pden_mcbsp3_clk_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_1_conf_pden_mcbsp3_clk_r_values)},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_r_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_rx1_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_uarts_clkreq_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_sync_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_bclk_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_din_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat1_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mmc_cmd_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat0_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_clk_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_din_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_sync_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_com_mclk_req_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_gpio_9_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_gpio_8_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_armio_3_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_din_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_xsync_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkr_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkx_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_rsync_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_dout_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_DISABLED},
};

static const DebugRegField config_pull_dwn_ctrl_2_fields[] = {
    {"CONF_PDEN_R_R",               CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R,               CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_SHIFT,             config_config_pull_dwn_ctrl_2_conf_pden_r_r_values,             ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_r_r_values)},
    {"CONF_PDEN_RX1_R",             CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R,             CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_SHIFT,           config_config_pull_dwn_ctrl_2_conf_pden_rx1_r_values,           ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_rx1_r_values)},
    {"CONF_PDEN_UARTS_CLKREQ_R",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R,    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_SHIFT,  config_config_pull_dwn_ctrl_2_conf_pden_uarts_clkreq_r_values,  ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_uarts_clkreq_r_values)},
    {"CONF_PDEN_UARTS_CLKIO_R",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKIO_R,     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKIO_R_SHIFT,   NULL,                                                           0},
    {"CONF_PDEN_MCSI1_SYNC_R",      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R,      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_SHIFT,    config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_sync_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_sync_r_values)},
    {"CONF_PDEN_MCSI1_BCLK_R",      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R,      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_SHIFT,    config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_bclk_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_bclk_r_values)},
    {"CONF_PDEN_MCSI1_DIN_R",       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R,       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_SHIFT,     config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_din_r_values,     ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi1_din_r_values)},
    {"CONF_PDEN_MMC_DAT2_R",        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R,        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_SHIFT,      config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat2_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat2_r_values)},
    {"CONF_PDEN_MMC_DAT1_R",        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R,        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_SHIFT,      config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat1_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat1_r_values)},
    {"CONF_PDEN_MMC_CMD_R",         CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R,         CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_SHIFT,       config_config_pull_dwn_ctrl_2_conf_pden_mmc_cmd_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mmc_cmd_r_values)},
    {"CONF_PDEN_MMC_DAT0_R",        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R,        CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_SHIFT,      config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat0_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mmc_dat0_r_values)},
    {"CONF_PDEN_MCSI2_CLK_R",       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R,       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_SHIFT,     config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_clk_r_values,     ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_clk_r_values)},
    {"CONF_PDEN_MCSI2_DIN_R",       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R,       CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_SHIFT,     config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_din_r_values,     ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_din_r_values)},
    {"CONF_PDEN_MCSI2_SYNC_R",      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R,      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_SHIFT,    config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_sync_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcsi2_sync_r_values)},
    {"CONF_PDEN_COM_MCLK_REQ_R",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R,    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_SHIFT,  config_config_pull_dwn_ctrl_2_conf_pden_com_mclk_req_r_values,  ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_com_mclk_req_r_values)},
    {"CONF_PDEN_GPIO_9_R",          CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R,          CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_SHIFT,        config_config_pull_dwn_ctrl_2_conf_pden_gpio_9_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_gpio_9_r_values)},
    {"CONF_PDEN_GPIO_8_R",          CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R,          CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_SHIFT,        config_config_pull_dwn_ctrl_2_conf_pden_gpio_8_r_values,        ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_gpio_8_r_values)},
    {"CONF_PDEN_ARMIO_3_R",         CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R,         CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_SHIFT,       config_config_pull_dwn_ctrl_2_conf_pden_armio_3_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_armio_3_r_values)},
    {"CONF_PDEN_MCBSP2_DIN_R",      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R,      CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_SHIFT,    config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_din_r_values,    ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_din_r_values)},
    {"CONF_PDEN_MCBSP2_XSYNC_R",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R,    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_SHIFT,  config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_xsync_r_values,  ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_xsync_r_values)},
    {"CONF_PDEN_MCBSP2_CLKR_R",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R,     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_SHIFT,   config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkr_r_values,   ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkr_r_values)},
    {"CONF_PDEN_MCBSP2_CLKX_R",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R,     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_SHIFT,   config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkx_r_values,   ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_clkx_r_values)},
    {"CONF_PDEN_MCBSP2_RSYNC_R",    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R,    CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_SHIFT,  config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_rsync_r_values,  ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_rsync_r_values)},
    {"CONF_PDEN_MCBSP2_DOUT_R",     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R,     CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_SHIFT,   config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_dout_r_values,   ARRAY_SIZE(config_config_pull_dwn_ctrl_2_conf_pden_mcbsp2_dout_r_values)},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_rx2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_cts2_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_mmc_dat3_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_conf_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_tdi_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_tms_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_tck_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_DISABLED},
};

static const DebugRegValue config_config_pull_dwn_ctrl_3_conf_pden_ntrst_r_values[] = {
    {"ENABLED",     CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_ENABLED},
    {"DISABLED",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_DISABLED},
};

static const DebugRegField config_pull_dwn_ctrl_3_fields[] = {
    {"CONF_PDEN_RX2_R",         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R,         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_SHIFT,       config_config_pull_dwn_ctrl_3_conf_pden_rx2_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_rx2_r_values)},
    {"CONF_PDEN_CTS2_R",        CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R,        CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_SHIFT,      config_config_pull_dwn_ctrl_3_conf_pden_cts2_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_cts2_r_values)},
    {"CONF_PDEN_MMC_DAT3_R",    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R,    CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_SHIFT,  config_config_pull_dwn_ctrl_3_conf_pden_mmc_dat3_r_values,  ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_mmc_dat3_r_values)},
    {"CONF_PDEN_CONF_R",        CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R,        CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_SHIFT,      config_config_pull_dwn_ctrl_3_conf_pden_conf_r_values,      ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_conf_r_values)},
    {"CONF_PDEN_TDI_R",         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R,         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_SHIFT,       config_config_pull_dwn_ctrl_3_conf_pden_tdi_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_tdi_r_values)},
    {"CONF_PDEN_TMS_R",         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R,         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_SHIFT,       config_config_pull_dwn_ctrl_3_conf_pden_tms_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_tms_r_values)},
    {"CONF_PDEN_TCK_R",         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R,         CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_SHIFT,       config_config_pull_dwn_ctrl_3_conf_pden_tck_r_values,       ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_tck_r_values)},
    {"CONF_PDEN_NTRST_R",       CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R,       CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_SHIFT,     config_config_pull_dwn_ctrl_3_conf_pden_ntrst_r_values,     ARRAY_SIZE(config_config_pull_dwn_ctrl_3_conf_pden_ntrst_r_values)},
};

static const DebugRegValue config_config_gate_inh_ctrl_0_conf_high_imp3_values[] = {
    {"NORMAL",  CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_NORMAL},
    {"HI_Z",    CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_HI_Z},
};

static const DebugRegField config_gate_inh_ctrl_0_fields[] = {
    {"CONF_SOFTWARE_GATE_ENA_R",    CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_GATE_ENA_R,    CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_GATE_ENA_R_SHIFT,  NULL,                                                   0},
    {"CONF_SOFTWARE_BVLZ_R",        CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_BVLZ_R,        CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_BVLZ_R_SHIFT,      NULL,                                                   0},
    {"CONF_SOFTWARE_PWR_R",         CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_PWR_R,         CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_PWR_R_SHIFT,       NULL,                                                   0},
    {"CONF_HIGH_IMP3",              CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3,              CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_SHIFT,            config_config_gate_inh_ctrl_0_conf_high_imp3_values,    ARRAY_SIZE(config_config_gate_inh_ctrl_0_conf_high_imp3_values)},
};

static const DebugRegValue config_config_voltage_ctrl_0_conf_voltage_flash_r_values[] = {
    {"V1_80",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_V1_80},
    {"V2_75",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_V2_75},
};

static const DebugRegValue config_config_voltage_ctrl_0_conf_voltage_sdram_r_values[] = {
    {"V1_80",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_V1_80},
    {"V2_75",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_V2_75},
};

static const DebugRegValue config_config_voltage_ctrl_0_conf_voltage_comif_r_values[] = {
    {"V1_80",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_V1_80},
    {"V2_75",   CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_V2_75},
};

static const DebugRegField config_voltage_ctrl_0_fields[] = {
    {"CONF_VOLTAGE_FLASH_R",    CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R, CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_SHIFT,   config_config_voltage_ctrl_0_conf_voltage_flash_r_values,   ARRAY_SIZE(config_config_voltage_ctrl_0_conf_voltage_flash_r_values)},
    {"CONF_VOLTAGE_SDRAM_R",    CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R, CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_SHIFT,   config_config_voltage_ctrl_0_conf_voltage_sdram_r_values,   ARRAY_SIZE(config_config_voltage_ctrl_0_conf_voltage_sdram_r_values)},
    {"CONF_VOLTAGE_COMIF_R",    CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R, CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_SHIFT,   config_config_voltage_ctrl_0_conf_voltage_comif_r_values,   ARRAY_SIZE(config_config_voltage_ctrl_0_conf_voltage_comif_r_values)},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_attach_r_values[] = {
    {"DETACHED",    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_DETACHED},
    {"ATTACHED",    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_ATTACHED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_speed_r_values[] = {
    {"LOW_SPEED",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_LOW_SPEED},
    {"FULL_SPEED",  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_FULL_SPEED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_usb_host_uart_select_r_values[] = {
    {"STANDARD",    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_STANDARD},
    {"USB_HMC",     CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_USB_HMC},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_com_mclk_12_48_sel_r_values[] = {
    {"CLK_12MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_CLK_12MHZ},
    {"CLK_48MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_CLK_48MHZ},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_i2c_select_r_values[] = {
    {"STANDARD",        CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_STANDARD},
    {"COMPATIBILITY",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_COMPATIBILITY},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_usb_w2fc_vbus_mode_r_values[] = {
    {"GPIO0",       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_GPIO0},
    {"VBUS_CELL",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_VBUS_CELL},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_mcbsp1_auxon_values[] = {
    {"ACTIVE",  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_ACTIVE},
    {"GATED",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_GATED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_mcbsp2_auxon_values[] = {
    {"ACTIVE",  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_ACTIVE},
    {"GATED",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_GATED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_mcbsp3_auxon_values[] = {
    {"ACTIVE",  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_ACTIVE},
    {"GATED",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_GATED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_dpram_enable_r_values[] = {
    {"NORMAL",      CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_NORMAL},
    {"CS2_DELAYED", CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_CS2_DELAYED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_mod_32kosc_sw_r_values[] = {
    {"LOWEST_POWER",    CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_LOWEST_POWER},
    {"FAST_STARTUP",    CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_FAST_STARTUP},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_mod_mcbsp3_mode_r_values[] = {
    {"EXTERNAL",    CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_EXTERNAL},
    {"DISABLED",    CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_DISABLED},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_uart1_clk_mode_r_values[] = {
    {"CLK_12MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_CLK_12MHZ},
    {"CLK_48MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_CLK_48MHZ},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_uart2_clk_mode_r_values[] = {
    {"CLK_32KHZ_12MHZ", CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_CLK_32KHZ_12MHZ},
    {"CLK_48MHZ",       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_CLK_48MHZ},
};

static const DebugRegValue config_config_mod_conf_ctrl_0_conf_mod_uart3_clk_mode_r_values[] = {
    {"CLK_12MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_CLK_12MHZ},
    {"CLK_48MHZ",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_CLK_48MHZ},
};

static const DebugRegField config_mod_conf_ctrl_0_fields[] = {
    {"CONF_MOD_USB_HOST_HMC_MODE_R",        CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_MODE_R,        CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_MODE_R_SHIFT,          NULL,                                                                       0},
    {"CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R",  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R,  CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_SHIFT,    config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_attach_r_values,    ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_attach_r_values)},
    {"CONF_MOD_USB_HOST_HMC_TLL_SPEED_R",   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R,   CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_SHIFT,     config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_speed_r_values,     ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_usb_host_hmc_tll_speed_r_values)},
    {"CONF_MOD_USB_HOST_HHC_UHOST_EN_R",    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HHC_UHOST_EN_R,    CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HHC_UHOST_EN_R_SHIFT,      NULL,                                                                       0},
    {"CONF_MOD_USB_HOST_UART_SELECT_R",     CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R,     CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_SHIFT,       config_config_mod_conf_ctrl_0_conf_mod_usb_host_uart_select_r_values,       ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_usb_host_uart_select_r_values)},
    {"CONF_MOD_COM_MCLK_12_48_SEL_R",       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R,       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_SHIFT,         config_config_mod_conf_ctrl_0_conf_mod_com_mclk_12_48_sel_r_values,         ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_com_mclk_12_48_sel_r_values)},
    {"CONF_MOD_SDRAM_EMRS_BA1_CTRL",        CONFIG_MOD_CONF_CTRL_0_CONF_MOD_SDRAM_EMRS_BA1_CTRL,        CONFIG_MOD_CONF_CTRL_0_CONF_MOD_SDRAM_EMRS_BA1_CTRL_SHIFT,          NULL,                                                                       0},
    {"CONF_MOD_I2C_SELECT_R",               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R,               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_SHIFT,                 config_config_mod_conf_ctrl_0_conf_mod_i2c_select_r_values,                 ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_i2c_select_r_values)},
    {"CONF_MOD_USB_W2FC_VBUS_MODE_R",       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R,       CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_SHIFT,         config_config_mod_conf_ctrl_0_conf_mod_usb_w2fc_vbus_mode_r_values,         ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_usb_w2fc_vbus_mode_r_values)},
    {"CONF_MOD_MCBSP1_AUXON",               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON,               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_SHIFT,                 config_config_mod_conf_ctrl_0_conf_mod_mcbsp1_auxon_values,                 ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_mcbsp1_auxon_values)},
    {"CONF_MOD_MCBSP2_AUXON",               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON,               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_SHIFT,                 config_config_mod_conf_ctrl_0_conf_mod_mcbsp2_auxon_values,                 ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_mcbsp2_auxon_values)},
    {"CONF_MOD_MCBSP3_AUXON",               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON,               CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_SHIFT,                 config_config_mod_conf_ctrl_0_conf_mod_mcbsp3_auxon_values,                 ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_mcbsp3_auxon_values)},
    {"CONF_MOD_MSMMC_VSS_HIZ_OVERRIDE",     CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MSMMC_VSS_HIZ_OVERRIDE,     CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MSMMC_VSS_HIZ_OVERRIDE_SHIFT,       NULL,                                                                       0},
    {"CONF_MOD_DPRAM_ENABLE_R",             CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R,             CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_SHIFT,               config_config_mod_conf_ctrl_0_conf_mod_dpram_enable_r_values,               ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_dpram_enable_r_values)},
    {"CONF_MOD_MMC_SD_CLK_REQ_R",           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MMC_SD_CLK_REQ_R,           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MMC_SD_CLK_REQ_R_SHIFT,             NULL,                                                                       0},
    {"MOD_32KOSC_SW_R",                     CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R,                     CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_SHIFT,                       config_config_mod_conf_ctrl_0_mod_32kosc_sw_r_values,                       ARRAY_SIZE(config_config_mod_conf_ctrl_0_mod_32kosc_sw_r_values)},
    {"MOD_MCBSP3_MODE_R",                   CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R,                   CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_SHIFT,                     config_config_mod_conf_ctrl_0_mod_mcbsp3_mode_r_values,                     ARRAY_SIZE(config_config_mod_conf_ctrl_0_mod_mcbsp3_mode_r_values)},
    {"CONF_MOD_UART1_CLK_MODE_R",           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R,           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_SHIFT,             config_config_mod_conf_ctrl_0_conf_mod_uart1_clk_mode_r_values,             ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_uart1_clk_mode_r_values)},
    {"CONF_MOD_UART2_CLK_MODE_R",           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R,           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_SHIFT,             config_config_mod_conf_ctrl_0_conf_mod_uart2_clk_mode_r_values,             ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_uart2_clk_mode_r_values)},
    {"CONF_MOD_UART3_CLK_MODE_R",           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R,           CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_SHIFT,             config_config_mod_conf_ctrl_0_conf_mod_uart3_clk_mode_r_values,             ARRAY_SIZE(config_config_mod_conf_ctrl_0_conf_mod_uart3_clk_mode_r_values)},
};

static const DebugReg config_regs[] = {
    {"FUNC_MUX_CTRL_0",     CONFIG_FUNC_MUX_CTRL_0,     config_func_mux_ctrl_0_fields,  ARRAY_SIZE(config_func_mux_ctrl_0_fields)},
    {"FUNC_MUX_CTRL_1",     CONFIG_FUNC_MUX_CTRL_1,     NULL,                           0},
    {"FUNC_MUX_CTRL_2",     CONFIG_FUNC_MUX_CTRL_2,     config_func_mux_ctrl_2_fields,  ARRAY_SIZE(config_func_mux_ctrl_2_fields)},
    {"COMP_MODE_CTRL_0",    CONFIG_COMP_MODE_CTRL_0,    config_comp_mode_ctrl_0_fields, ARRAY_SIZE(config_comp_mode_ctrl_0_fields)},
    {"FUNC_MUX_CTRL_3",     CONFIG_FUNC_MUX_CTRL_3,     NULL,                           0},
    {"FUNC_MUX_CTRL_4",     CONFIG_FUNC_MUX_CTRL_4,     config_func_mux_ctrl_4_fields,  ARRAY_SIZE(config_func_mux_ctrl_4_fields)},
    {"FUNC_MUX_CTRL_5",     CONFIG_FUNC_MUX_CTRL_5,     config_func_mux_ctrl_5_fields,  ARRAY_SIZE(config_func_mux_ctrl_5_fields)},
    {"FUNC_MUX_CTRL_6",     CONFIG_FUNC_MUX_CTRL_6,     config_func_mux_ctrl_6_fields,  ARRAY_SIZE(config_func_mux_ctrl_6_fields)},
    {"FUNC_MUX_CTRL_7",     CONFIG_FUNC_MUX_CTRL_7,     config_func_mux_ctrl_7_fields,  ARRAY_SIZE(config_func_mux_ctrl_7_fields)},
    {"FUNC_MUX_CTRL_8",     CONFIG_FUNC_MUX_CTRL_8,     config_func_mux_ctrl_8_fields,  ARRAY_SIZE(config_func_mux_ctrl_8_fields)},
    {"FUNC_MUX_CTRL_9",     CONFIG_FUNC_MUX_CTRL_9,     config_func_mux_ctrl_9_fields,  ARRAY_SIZE(config_func_mux_ctrl_9_fields)},
    {"FUNC_MUX_CTRL_A",     CONFIG_FUNC_MUX_CTRL_A,     config_func_mux_ctrl_a_fields,  ARRAY_SIZE(config_func_mux_ctrl_a_fields)},
    {"FUNC_MUX_CTRL_B",     CONFIG_FUNC_MUX_CTRL_B,     config_func_mux_ctrl_b_fields,  ARRAY_SIZE(config_func_mux_ctrl_b_fields)},
    {"FUNC_MUX_CTRL_C",     CONFIG_FUNC_MUX_CTRL_C,     config_func_mux_ctrl_c_fields,  ARRAY_SIZE(config_func_mux_ctrl_c_fields)},
    {"FUNC_MUX_CTRL_D",     CONFIG_FUNC_MUX_CTRL_D,     config_func_mux_ctrl_d_fields,  ARRAY_SIZE(config_func_mux_ctrl_d_fields)},
    {"PULL_DWN_CTRL_0",     CONFIG_PULL_DWN_CTRL_0,     config_pull_dwn_ctrl_0_fields,  ARRAY_SIZE(config_pull_dwn_ctrl_0_fields)},
    {"PULL_DWN_CTRL_1",     CONFIG_PULL_DWN_CTRL_1,     config_pull_dwn_ctrl_1_fields,  ARRAY_SIZE(config_pull_dwn_ctrl_1_fields)},
    {"PULL_DWN_CTRL_2",     CONFIG_PULL_DWN_CTRL_2,     config_pull_dwn_ctrl_2_fields,  ARRAY_SIZE(config_pull_dwn_ctrl_2_fields)},
    {"PULL_DWN_CTRL_3",     CONFIG_PULL_DWN_CTRL_3,     config_pull_dwn_ctrl_3_fields,  ARRAY_SIZE(config_pull_dwn_ctrl_3_fields)},
    {"GATE_INH_CTRL_0",     CONFIG_GATE_INH_CTRL_0,     config_gate_inh_ctrl_0_fields,  ARRAY_SIZE(config_gate_inh_ctrl_0_fields)},
    {"VOLTAGE_CTRL_0",      CONFIG_VOLTAGE_CTRL_0,      config_voltage_ctrl_0_fields,   ARRAY_SIZE(config_voltage_ctrl_0_fields)},
    {"TEST_DBG_CTRL_0",     CONFIG_TEST_DBG_CTRL_0,     NULL,                           0},
    {"MOD_CONF_CTRL_0",     CONFIG_MOD_CONF_CTRL_0,     config_mod_conf_ctrl_0_fields,  ARRAY_SIZE(config_mod_conf_ctrl_0_fields)},
};

const DebugRegs ti_config_debug_regs = {
    .regs = config_regs,
    .count = ARRAY_SIZE(config_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
