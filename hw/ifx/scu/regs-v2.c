#include "qemu/osdep.h"
#include "regs-v2.h"

static const DebugRegField scuv2_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField scuv2_rst_sr_fields[] = {
    {"RSSTM",   SCUv2_RST_SR_RSSTM,     SCUv2_RST_SR_RSSTM_SHIFT,   NULL,   0},
    {"RSEXT",   SCUv2_RST_SR_RSEXT,     SCUv2_RST_SR_RSEXT_SHIFT,   NULL,   0},
    {"HWCFG",   SCUv2_RST_SR_HWCFG,     SCUv2_RST_SR_HWCFG_SHIFT,   NULL,   0},
    {"HWBRKIN", SCUv2_RST_SR_HWBRKIN,   SCUv2_RST_SR_HWBRKIN_SHIFT, NULL,   0},
    {"TMPLS",   SCUv2_RST_SR_TMPLS,     SCUv2_RST_SR_TMPLS_SHIFT,   NULL,   0},
    {"PWORST",  SCUv2_RST_SR_PWORST,    SCUv2_RST_SR_PWORST_SHIFT,  NULL,   0},
    {"HDRST",   SCUv2_RST_SR_HDRST,     SCUv2_RST_SR_HDRST_SHIFT,   NULL,   0},
    {"SFTRST",  SCUv2_RST_SR_SFTRST,    SCUv2_RST_SR_SFTRST_SHIFT,  NULL,   0},
    {"WDTRST",  SCUv2_RST_SR_WDTRST,    SCUv2_RST_SR_WDTRST_SHIFT,  NULL,   0},
    {"PWDRST",  SCUv2_RST_SR_PWDRST,    SCUv2_RST_SR_PWDRST_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_rst_con_fields[] = {
    {"SWCFG",   SCUv2_RST_CON_SWCFG,    SCUv2_RST_CON_SWCFG_SHIFT,      NULL,   0},
    {"SWBRKIN", SCUv2_RST_CON_SWBRKIN,  SCUv2_RST_CON_SWBRKIN_SHIFT,    NULL,   0},
    {"SWBOOT",  SCUv2_RST_CON_SWBOOT,   SCUv2_RST_CON_SWBOOT_SHIFT,     NULL,   0},
};

static const DebugRegField scuv2_rst_req_fields[] = {
    {"DSP",     SCUv2_RST_REQ_DSP,      SCUv2_RST_REQ_DSP_SHIFT,    NULL,   0},
    {"RTC",     SCUv2_RST_REQ_RTC,      SCUv2_RST_REQ_RTC_SHIFT,    NULL,   0},
    {"USART0",  SCUv2_RST_REQ_USART0,   SCUv2_RST_REQ_USART0_SHIFT, NULL,   0},
    {"SSC0",    SCUv2_RST_REQ_SSC0,     SCUv2_RST_REQ_SSC0_SHIFT,   NULL,   0},
    {"SIM",     SCUv2_RST_REQ_SIM,      SCUv2_RST_REQ_SIM_SHIFT,    NULL,   0},
    {"USART1",  SCUv2_RST_REQ_USART1,   SCUv2_RST_REQ_USART1_SHIFT, NULL,   0},
    {"SSC1",    SCUv2_RST_REQ_SSC1,     SCUv2_RST_REQ_SSC1_SHIFT,   NULL,   0},
    {"MMCI",    SCUv2_RST_REQ_MMCI,     SCUv2_RST_REQ_MMCI_SHIFT,   NULL,   0},
    {"DISP",    SCUv2_RST_REQ_DISP,     SCUv2_RST_REQ_DISP_SHIFT,   NULL,   0},
    {"USB",     SCUv2_RST_REQ_USB,      SCUv2_RST_REQ_USB_SHIFT,    NULL,   0},
    {"DMA1",    SCUv2_RST_REQ_DMA1,     SCUv2_RST_REQ_DMA1_SHIFT,   NULL,   0},
    {"DMA2",    SCUv2_RST_REQ_DMA2,     SCUv2_RST_REQ_DMA2_SHIFT,   NULL,   0},
    {"DMA3",    SCUv2_RST_REQ_DMA3,     SCUv2_RST_REQ_DMA3_SHIFT,   NULL,   0},
    {"FIRDA",   SCUv2_RST_REQ_FIRDA,    SCUv2_RST_REQ_FIRDA_SHIFT,  NULL,   0},
    {"I2C",     SCUv2_RST_REQ_I2C,      SCUv2_RST_REQ_I2C_SHIFT,    NULL,   0},
};

static const DebugRegField scuv2_sleep_req_fields[] = {
    {"REQ", SCUv2_SLEEP_REQ_REQ,    SCUv2_SLEEP_REQ_REQ_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_wdtcon0_fields[] = {
    {"ENDINIT", SCUv2_WDTCON0_ENDINIT,  SCUv2_WDTCON0_ENDINIT_SHIFT,    NULL,   0},
    {"WDTLCK",  SCUv2_WDTCON0_WDTLCK,   SCUv2_WDTCON0_WDTLCK_SHIFT,     NULL,   0},
    {"WDTHPW0", SCUv2_WDTCON0_WDTHPW0,  SCUv2_WDTCON0_WDTHPW0_SHIFT,    NULL,   0},
    {"WDTHPW1", SCUv2_WDTCON0_WDTHPW1,  SCUv2_WDTCON0_WDTHPW1_SHIFT,    NULL,   0},
    {"WDTPW",   SCUv2_WDTCON0_WDTPW,    SCUv2_WDTCON0_WDTPW_SHIFT,      NULL,   0},
    {"WDTREL",  SCUv2_WDTCON0_WDTREL,   SCUv2_WDTCON0_WDTREL_SHIFT,     NULL,   0},
};

static const DebugRegField scuv2_wdtcon1_fields[] = {
    {"WDTIR",   SCUv2_WDTCON1_WDTIR,    SCUv2_WDTCON1_WDTIR_SHIFT,  NULL,   0},
    {"WDTDR",   SCUv2_WDTCON1_WDTDR,    SCUv2_WDTCON1_WDTDR_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_wdt_sr_fields[] = {
    {"WDTAE",   SCUv2_WDT_SR_WDTAE,     SCUv2_WDT_SR_WDTAE_SHIFT,   NULL,   0},
    {"WDTOE",   SCUv2_WDT_SR_WDTOE,     SCUv2_WDT_SR_WDTOE_SHIFT,   NULL,   0},
    {"WDTIS",   SCUv2_WDT_SR_WDTIS,     SCUv2_WDT_SR_WDTIS_SHIFT,   NULL,   0},
    {"WDTDS",   SCUv2_WDT_SR_WDTDS,     SCUv2_WDT_SR_WDTDS_SHIFT,   NULL,   0},
    {"WDTTO",   SCUv2_WDT_SR_WDTTO,     SCUv2_WDT_SR_WDTTO_SHIFT,   NULL,   0},
    {"WDTPR",   SCUv2_WDT_SR_WDTPR,     SCUv2_WDT_SR_WDTPR_SHIFT,   NULL,   0},
    {"WDTTIM",  SCUv2_WDT_SR_WDTTIM,    SCUv2_WDT_SR_WDTTIM_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_dsp_int_fields[] = {
    {"REQ", SCUv2_DSP_INT_REQ,  SCUv2_DSP_INT_REQ_SHIFT,    NULL,   0},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext0_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT0_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT0_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT0_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT0_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext1_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT1_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT1_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT1_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT1_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext2_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT2_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT2_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT2_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT2_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext3_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT3_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT3_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT3_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT3_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext4_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT4_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT4_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT4_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT4_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext5_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT5_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT5_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT5_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT5_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext6_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT6_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT6_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT6_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT6_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_ext7_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_EXT7_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_EXT7_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_EXT7_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_EXT7_CLOCK_3},
};

static const DebugRegValue scuv2_scuv2_exti_filter_pm_int_values[] = {
    {"OFF",     SCUv2_EXTI_FILTER_PM_INT_OFF},
    {"CLOCK_1", SCUv2_EXTI_FILTER_PM_INT_CLOCK_1},
    {"CLOCK_2", SCUv2_EXTI_FILTER_PM_INT_CLOCK_2},
    {"CLOCK_3", SCUv2_EXTI_FILTER_PM_INT_CLOCK_3},
};

static const DebugRegField scuv2_exti_filter_fields[] = {
    {"EXT0",    SCUv2_EXTI_FILTER_EXT0,     SCUv2_EXTI_FILTER_EXT0_SHIFT,   scuv2_scuv2_exti_filter_ext0_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext0_values)},
    {"EXT1",    SCUv2_EXTI_FILTER_EXT1,     SCUv2_EXTI_FILTER_EXT1_SHIFT,   scuv2_scuv2_exti_filter_ext1_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext1_values)},
    {"EXT2",    SCUv2_EXTI_FILTER_EXT2,     SCUv2_EXTI_FILTER_EXT2_SHIFT,   scuv2_scuv2_exti_filter_ext2_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext2_values)},
    {"EXT3",    SCUv2_EXTI_FILTER_EXT3,     SCUv2_EXTI_FILTER_EXT3_SHIFT,   scuv2_scuv2_exti_filter_ext3_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext3_values)},
    {"EXT4",    SCUv2_EXTI_FILTER_EXT4,     SCUv2_EXTI_FILTER_EXT4_SHIFT,   scuv2_scuv2_exti_filter_ext4_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext4_values)},
    {"EXT5",    SCUv2_EXTI_FILTER_EXT5,     SCUv2_EXTI_FILTER_EXT5_SHIFT,   scuv2_scuv2_exti_filter_ext5_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext5_values)},
    {"EXT6",    SCUv2_EXTI_FILTER_EXT6,     SCUv2_EXTI_FILTER_EXT6_SHIFT,   scuv2_scuv2_exti_filter_ext6_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext6_values)},
    {"EXT7",    SCUv2_EXTI_FILTER_EXT7,     SCUv2_EXTI_FILTER_EXT7_SHIFT,   scuv2_scuv2_exti_filter_ext7_values,    ARRAY_SIZE(scuv2_scuv2_exti_filter_ext7_values)},
    {"PM_INT",  SCUv2_EXTI_FILTER_PM_INT,   SCUv2_EXTI_FILTER_PM_INT_SHIFT, scuv2_scuv2_exti_filter_pm_int_values,  ARRAY_SIZE(scuv2_scuv2_exti_filter_pm_int_values)},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext0_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT0_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT0_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT0_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT0_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext1_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT1_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT1_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT1_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT1_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext2_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT2_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT2_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT2_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT2_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext3_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT3_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT3_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT3_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT3_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext4_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT4_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT4_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT4_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT4_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext5_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT5_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT5_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT5_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT5_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext6_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT6_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT6_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT6_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT6_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_ext7_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_EXT7_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_EXT7_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_EXT7_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_EXT7_ANY},
};

static const DebugRegValue scuv2_scuv2_exti_edge_pm_int_values[] = {
    {"OFF",     SCUv2_EXTI_EDGE_PM_INT_OFF},
    {"RISING",  SCUv2_EXTI_EDGE_PM_INT_RISING},
    {"FALLING", SCUv2_EXTI_EDGE_PM_INT_FALLING},
    {"ANY",     SCUv2_EXTI_EDGE_PM_INT_ANY},
};

static const DebugRegField scuv2_exti_edge_fields[] = {
    {"EXT0",    SCUv2_EXTI_EDGE_EXT0,   SCUv2_EXTI_EDGE_EXT0_SHIFT,     scuv2_scuv2_exti_edge_ext0_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext0_values)},
    {"EXT1",    SCUv2_EXTI_EDGE_EXT1,   SCUv2_EXTI_EDGE_EXT1_SHIFT,     scuv2_scuv2_exti_edge_ext1_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext1_values)},
    {"EXT2",    SCUv2_EXTI_EDGE_EXT2,   SCUv2_EXTI_EDGE_EXT2_SHIFT,     scuv2_scuv2_exti_edge_ext2_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext2_values)},
    {"EXT3",    SCUv2_EXTI_EDGE_EXT3,   SCUv2_EXTI_EDGE_EXT3_SHIFT,     scuv2_scuv2_exti_edge_ext3_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext3_values)},
    {"EXT4",    SCUv2_EXTI_EDGE_EXT4,   SCUv2_EXTI_EDGE_EXT4_SHIFT,     scuv2_scuv2_exti_edge_ext4_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext4_values)},
    {"EXT5",    SCUv2_EXTI_EDGE_EXT5,   SCUv2_EXTI_EDGE_EXT5_SHIFT,     scuv2_scuv2_exti_edge_ext5_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext5_values)},
    {"EXT6",    SCUv2_EXTI_EDGE_EXT6,   SCUv2_EXTI_EDGE_EXT6_SHIFT,     scuv2_scuv2_exti_edge_ext6_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext6_values)},
    {"EXT7",    SCUv2_EXTI_EDGE_EXT7,   SCUv2_EXTI_EDGE_EXT7_SHIFT,     scuv2_scuv2_exti_edge_ext7_values,      ARRAY_SIZE(scuv2_scuv2_exti_edge_ext7_values)},
    {"PM_INT",  SCUv2_EXTI_EDGE_PM_INT, SCUv2_EXTI_EDGE_PM_INT_SHIFT,   scuv2_scuv2_exti_edge_pm_int_values,    ARRAY_SIZE(scuv2_scuv2_exti_edge_pm_int_values)},
};

static const DebugRegField scuv2_ebuclc1_fields[] = {
    {"FLAG1",   SCUv2_EBUCLC1_FLAG1,    SCUv2_EBUCLC1_FLAG1_SHIFT,  NULL,   0},
    {"READY",   SCUv2_EBUCLC1_READY,    SCUv2_EBUCLC1_READY_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_ebuclc2_fields[] = {
    {"FLAG1",   SCUv2_EBUCLC2_FLAG1,    SCUv2_EBUCLC2_FLAG1_SHIFT,  NULL,   0},
    {"READY",   SCUv2_EBUCLC2_READY,    SCUv2_EBUCLC2_READY_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_ebuclc_fields[] = {
    {"LOCK",    SCUv2_EBUCLC_LOCK,      SCUv2_EBUCLC_LOCK_SHIFT,    NULL,   0},
    {"VCOBYP",  SCUv2_EBUCLC_VCOBYP,    SCUv2_EBUCLC_VCOBYP_SHIFT,  NULL,   0},
};

static const DebugRegValue scuv2_scuv2_emu_id_value_values[] = {
    {"QEMU",    SCUv2_EMU_ID_VALUE_QEMU},
};

static const DebugRegField scuv2_emu_id_fields[] = {
    {"VALUE",   SCUv2_EMU_ID_VALUE, SCUv2_EMU_ID_VALUE_SHIFT,   scuv2_scuv2_emu_id_value_values,    ARRAY_SIZE(scuv2_scuv2_emu_id_value_values)},
};

static const DebugRegField scuv2_manid_fields[] = {
    {"DEPT",    SCUv2_MANID_DEPT,   SCUv2_MANID_DEPT_SHIFT,     NULL,   0},
    {"MANUF",   SCUv2_MANID_MANUF,  SCUv2_MANID_MANUF_SHIFT,    NULL,   0},
};

static const DebugRegValue scuv2_scuv2_chipid_chipd_values[] = {
    {"PMB8875", SCUv2_CHIPID_CHIPD_PMB8875},
    {"PMB8876", SCUv2_CHIPID_CHIPD_PMB8876},
    {"PMB8877", SCUv2_CHIPID_CHIPD_PMB8877},
};

static const DebugRegField scuv2_chipid_fields[] = {
    {"CHREV",   SCUv2_CHIPID_CHREV, SCUv2_CHIPID_CHREV_SHIFT,   NULL,                               0},
    {"CHIPD",   SCUv2_CHIPID_CHIPD, SCUv2_CHIPID_CHIPD_SHIFT,   scuv2_scuv2_chipid_chipd_values,    ARRAY_SIZE(scuv2_scuv2_chipid_chipd_values)},
};

static const DebugRegField scuv2_rtcif_fields[] = {
    {"RTCIFEN", SCUv2_RTCIF_RTCIFEN,    SCUv2_RTCIF_RTCIFEN_SHIFT,  NULL,   0},
};

static const DebugRegValue scuv2_scuv2_uid1_platform_values[] = {
    {"800", SCUv2_UID1_PLATFORM_800},
    {"801", SCUv2_UID1_PLATFORM_801},
    {"802", SCUv2_UID1_PLATFORM_802},
    {"803", SCUv2_UID1_PLATFORM_803},
};

static const DebugRegField scuv2_uid1_fields[] = {
    {"SECBOOT",     SCUv2_UID1_SECBOOT,     SCUv2_UID1_SECBOOT_SHIFT,   NULL,                               0},
    {"PLATFORM",    SCUv2_UID1_PLATFORM,    SCUv2_UID1_PLATFORM_SHIFT,  scuv2_scuv2_uid1_platform_values,   ARRAY_SIZE(scuv2_scuv2_uid1_platform_values)},
};

static const DebugRegField scuv2_uid2_fields[] = {
    {"BOOT_USART1", SCUv2_UID2_BOOT_USART1, SCUv2_UID2_BOOT_USART1_SHIFT,   NULL,   0},
    {"BOOT_BSL",    SCUv2_UID2_BOOT_BSL,    SCUv2_UID2_BOOT_BSL_SHIFT,      NULL,   0},
    {"BOOT_USB",    SCUv2_UID2_BOOT_USB,    SCUv2_UID2_BOOT_USB_SHIFT,      NULL,   0},
};

static const DebugRegField scuv2_boot_flag_fields[] = {
    {"BOOT_OK", SCUv2_BOOT_FLAG_BOOT_OK,    SCUv2_BOOT_FLAG_BOOT_OK_SHIFT,  NULL,   0},
};

static const DebugRegField scuv2_romamcr_fields[] = {
    {"MOUNT_BROM",  SCUv2_ROMAMCR_MOUNT_BROM,   SCUv2_ROMAMCR_MOUNT_BROM_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_rtid_fields[] = {
    {"RT",  SCUv2_RTID_RT,  SCUv2_RTID_RT_SHIFT,    NULL,   0},
};

static const DebugRegField scuv2_dmars_fields[] = {
    {"SEL0",    SCUv2_DMARS_SEL0,   SCUv2_DMARS_SEL0_SHIFT,     NULL,   0},
    {"SEL1",    SCUv2_DMARS_SEL1,   SCUv2_DMARS_SEL1_SHIFT,     NULL,   0},
    {"SEL2",    SCUv2_DMARS_SEL2,   SCUv2_DMARS_SEL2_SHIFT,     NULL,   0},
    {"SEL3",    SCUv2_DMARS_SEL3,   SCUv2_DMARS_SEL3_SHIFT,     NULL,   0},
    {"SEL4",    SCUv2_DMARS_SEL4,   SCUv2_DMARS_SEL4_SHIFT,     NULL,   0},
    {"SEL5",    SCUv2_DMARS_SEL5,   SCUv2_DMARS_SEL5_SHIFT,     NULL,   0},
    {"SEL6",    SCUv2_DMARS_SEL6,   SCUv2_DMARS_SEL6_SHIFT,     NULL,   0},
    {"SEL7",    SCUv2_DMARS_SEL7,   SCUv2_DMARS_SEL7_SHIFT,     NULL,   0},
    {"SEL8",    SCUv2_DMARS_SEL8,   SCUv2_DMARS_SEL8_SHIFT,     NULL,   0},
    {"SEL9",    SCUv2_DMARS_SEL9,   SCUv2_DMARS_SEL9_SHIFT,     NULL,   0},
    {"SEL10",   SCUv2_DMARS_SEL10,  SCUv2_DMARS_SEL10_SHIFT,    NULL,   0},
    {"SEL11",   SCUv2_DMARS_SEL11,  SCUv2_DMARS_SEL11_SHIFT,    NULL,   0},
    {"SEL12",   SCUv2_DMARS_SEL12,  SCUv2_DMARS_SEL12_SHIFT,    NULL,   0},
    {"SEL13",   SCUv2_DMARS_SEL13,  SCUv2_DMARS_SEL13_SHIFT,    NULL,   0},
    {"SEL14",   SCUv2_DMARS_SEL14,  SCUv2_DMARS_SEL14_SHIFT,    NULL,   0},
    {"SEL15",   SCUv2_DMARS_SEL15,  SCUv2_DMARS_SEL15_SHIFT,    NULL,   0},
};

static const DebugRegField scuv2_exti0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti4_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_pm_int_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_dsp_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_unk3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_unk4_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_unk0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_unk1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_unk2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti5_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti6_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv2_exti7_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg scuv2_regs[] = {
    {"CLC",         SCUv2_CLC,          scuv2_clc_fields,           ARRAY_SIZE(scuv2_clc_fields)},
    {"ID",          SCUv2_ID,           scuv2_id_fields,            ARRAY_SIZE(scuv2_id_fields)},
    {"RST_SR",      SCUv2_RST_SR,       scuv2_rst_sr_fields,        ARRAY_SIZE(scuv2_rst_sr_fields)},
    {"RST_CON",     SCUv2_RST_CON,      scuv2_rst_con_fields,       ARRAY_SIZE(scuv2_rst_con_fields)},
    {"RST_REQ",     SCUv2_RST_REQ,      scuv2_rst_req_fields,       ARRAY_SIZE(scuv2_rst_req_fields)},
    {"SLEEP_REQ",   SCUv2_SLEEP_REQ,    scuv2_sleep_req_fields,     ARRAY_SIZE(scuv2_sleep_req_fields)},
    {"WDTCON0",     SCUv2_WDTCON0,      scuv2_wdtcon0_fields,       ARRAY_SIZE(scuv2_wdtcon0_fields)},
    {"WDTCON1",     SCUv2_WDTCON1,      scuv2_wdtcon1_fields,       ARRAY_SIZE(scuv2_wdtcon1_fields)},
    {"WDT_SR",      SCUv2_WDT_SR,       scuv2_wdt_sr_fields,        ARRAY_SIZE(scuv2_wdt_sr_fields)},
    {"DSP_INT",     SCUv2_DSP_INT,      scuv2_dsp_int_fields,       ARRAY_SIZE(scuv2_dsp_int_fields)},
    {"EXTI_FILTER", SCUv2_EXTI_FILTER,  scuv2_exti_filter_fields,   ARRAY_SIZE(scuv2_exti_filter_fields)},
    {"EXTI_EDGE",   SCUv2_EXTI_EDGE,    scuv2_exti_edge_fields,     ARRAY_SIZE(scuv2_exti_edge_fields)},
    {"EBUCLC1",     SCUv2_EBUCLC1,      scuv2_ebuclc1_fields,       ARRAY_SIZE(scuv2_ebuclc1_fields)},
    {"EBUCLC2",     SCUv2_EBUCLC2,      scuv2_ebuclc2_fields,       ARRAY_SIZE(scuv2_ebuclc2_fields)},
    {"EBUCLC",      SCUv2_EBUCLC,       scuv2_ebuclc_fields,        ARRAY_SIZE(scuv2_ebuclc_fields)},
    {"EMU_ID",      SCUv2_EMU_ID,       scuv2_emu_id_fields,        ARRAY_SIZE(scuv2_emu_id_fields)},
    {"MANID",       SCUv2_MANID,        scuv2_manid_fields,         ARRAY_SIZE(scuv2_manid_fields)},
    {"CHIPID",      SCUv2_CHIPID,       scuv2_chipid_fields,        ARRAY_SIZE(scuv2_chipid_fields)},
    {"RTCIF",       SCUv2_RTCIF,        scuv2_rtcif_fields,         ARRAY_SIZE(scuv2_rtcif_fields)},
    {"UID0",        SCUv2_UID0,         NULL,                       0},
    {"UID1",        SCUv2_UID1,         scuv2_uid1_fields,          ARRAY_SIZE(scuv2_uid1_fields)},
    {"UID2",        SCUv2_UID2,         scuv2_uid2_fields,          ARRAY_SIZE(scuv2_uid2_fields)},
    {"BOOT_FLAG",   SCUv2_BOOT_FLAG,    scuv2_boot_flag_fields,     ARRAY_SIZE(scuv2_boot_flag_fields)},
    {"ROMAMCR",     SCUv2_ROMAMCR,      scuv2_romamcr_fields,       ARRAY_SIZE(scuv2_romamcr_fields)},
    {"RTID",        SCUv2_RTID,         scuv2_rtid_fields,          ARRAY_SIZE(scuv2_rtid_fields)},
    {"DMARS",       SCUv2_DMARS,        scuv2_dmars_fields,         ARRAY_SIZE(scuv2_dmars_fields)},
    {"EXTI0_SRC",   SCUv2_EXTI0_SRC,    scuv2_exti0_src_fields,     ARRAY_SIZE(scuv2_exti0_src_fields)},
    {"EXTI1_SRC",   SCUv2_EXTI1_SRC,    scuv2_exti1_src_fields,     ARRAY_SIZE(scuv2_exti1_src_fields)},
    {"EXTI2_SRC",   SCUv2_EXTI2_SRC,    scuv2_exti2_src_fields,     ARRAY_SIZE(scuv2_exti2_src_fields)},
    {"EXTI3_SRC",   SCUv2_EXTI3_SRC,    scuv2_exti3_src_fields,     ARRAY_SIZE(scuv2_exti3_src_fields)},
    {"EXTI4_SRC",   SCUv2_EXTI4_SRC,    scuv2_exti4_src_fields,     ARRAY_SIZE(scuv2_exti4_src_fields)},
    {"PM_INT_SRC",  SCUv2_PM_INT_SRC,   scuv2_pm_int_src_fields,    ARRAY_SIZE(scuv2_pm_int_src_fields)},
    {"DSP_SRC0",    SCUv2_DSP_SRC0,     scuv2_dsp_src_fields,       ARRAY_SIZE(scuv2_dsp_src_fields)},
    {"DSP_SRC1",    SCUv2_DSP_SRC1,     scuv2_dsp_src_fields,       ARRAY_SIZE(scuv2_dsp_src_fields)},
    {"DSP_SRC2",    SCUv2_DSP_SRC2,     scuv2_dsp_src_fields,       ARRAY_SIZE(scuv2_dsp_src_fields)},
    {"DSP_SRC3",    SCUv2_DSP_SRC3,     scuv2_dsp_src_fields,       ARRAY_SIZE(scuv2_dsp_src_fields)},
    {"UNK3_SRC",    SCUv2_UNK3_SRC,     scuv2_unk3_src_fields,      ARRAY_SIZE(scuv2_unk3_src_fields)},
    {"UNK4_SRC",    SCUv2_UNK4_SRC,     scuv2_unk4_src_fields,      ARRAY_SIZE(scuv2_unk4_src_fields)},
    {"UNK0_SRC",    SCUv2_UNK0_SRC,     scuv2_unk0_src_fields,      ARRAY_SIZE(scuv2_unk0_src_fields)},
    {"UNK1_SRC",    SCUv2_UNK1_SRC,     scuv2_unk1_src_fields,      ARRAY_SIZE(scuv2_unk1_src_fields)},
    {"UNK2_SRC",    SCUv2_UNK2_SRC,     scuv2_unk2_src_fields,      ARRAY_SIZE(scuv2_unk2_src_fields)},
    {"EXTI5_SRC",   SCUv2_EXTI5_SRC,    scuv2_exti5_src_fields,     ARRAY_SIZE(scuv2_exti5_src_fields)},
    {"EXTI6_SRC",   SCUv2_EXTI6_SRC,    scuv2_exti6_src_fields,     ARRAY_SIZE(scuv2_exti6_src_fields)},
    {"EXTI7_SRC",   SCUv2_EXTI7_SRC,    scuv2_exti7_src_fields,     ARRAY_SIZE(scuv2_exti7_src_fields)},
};

const DebugRegs ifx_scuv2_debug_regs = {
    .regs = scuv2_regs,
    .count = ARRAY_SIZE(scuv2_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
