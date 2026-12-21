#include "qemu/osdep.h"
#include "regs-v1.h"

static const DebugRegField scuv1_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField scuv1_rst_sr_fields[] = {
    {"RSSTM",   SCUv1_RST_SR_RSSTM,     SCUv1_RST_SR_RSSTM_SHIFT,   NULL,   0},
    {"RSEXT",   SCUv1_RST_SR_RSEXT,     SCUv1_RST_SR_RSEXT_SHIFT,   NULL,   0},
    {"HWCFG",   SCUv1_RST_SR_HWCFG,     SCUv1_RST_SR_HWCFG_SHIFT,   NULL,   0},
    {"HWBRKIN", SCUv1_RST_SR_HWBRKIN,   SCUv1_RST_SR_HWBRKIN_SHIFT, NULL,   0},
    {"TMPLS",   SCUv1_RST_SR_TMPLS,     SCUv1_RST_SR_TMPLS_SHIFT,   NULL,   0},
    {"PWORST",  SCUv1_RST_SR_PWORST,    SCUv1_RST_SR_PWORST_SHIFT,  NULL,   0},
    {"HDRST",   SCUv1_RST_SR_HDRST,     SCUv1_RST_SR_HDRST_SHIFT,   NULL,   0},
    {"SFTRST",  SCUv1_RST_SR_SFTRST,    SCUv1_RST_SR_SFTRST_SHIFT,  NULL,   0},
    {"WDTRST",  SCUv1_RST_SR_WDTRST,    SCUv1_RST_SR_WDTRST_SHIFT,  NULL,   0},
    {"PWDRST",  SCUv1_RST_SR_PWDRST,    SCUv1_RST_SR_PWDRST_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_rst_con_fields[] = {
    {"SWCFG",   SCUv1_RST_CON_SWCFG,    SCUv1_RST_CON_SWCFG_SHIFT,      NULL,   0},
    {"SWBRKIN", SCUv1_RST_CON_SWBRKIN,  SCUv1_RST_CON_SWBRKIN_SHIFT,    NULL,   0},
    {"SWBOOT",  SCUv1_RST_CON_SWBOOT,   SCUv1_RST_CON_SWBOOT_SHIFT,     NULL,   0},
};

static const DebugRegField scuv1_rst_req_fields[] = {
    {"DSP",     SCUv1_RST_REQ_DSP,      SCUv1_RST_REQ_DSP_SHIFT,    NULL,   0},
    {"RTC",     SCUv1_RST_REQ_RTC,      SCUv1_RST_REQ_RTC_SHIFT,    NULL,   0},
    {"USART0",  SCUv1_RST_REQ_USART0,   SCUv1_RST_REQ_USART0_SHIFT, NULL,   0},
    {"SSC0",    SCUv1_RST_REQ_SSC0,     SCUv1_RST_REQ_SSC0_SHIFT,   NULL,   0},
    {"SIM",     SCUv1_RST_REQ_SIM,      SCUv1_RST_REQ_SIM_SHIFT,    NULL,   0},
    {"USART1",  SCUv1_RST_REQ_USART1,   SCUv1_RST_REQ_USART1_SHIFT, NULL,   0},
    {"SSC1",    SCUv1_RST_REQ_SSC1,     SCUv1_RST_REQ_SSC1_SHIFT,   NULL,   0},
    {"MMCI",    SCUv1_RST_REQ_MMCI,     SCUv1_RST_REQ_MMCI_SHIFT,   NULL,   0},
    {"DISP",    SCUv1_RST_REQ_DISP,     SCUv1_RST_REQ_DISP_SHIFT,   NULL,   0},
    {"USB",     SCUv1_RST_REQ_USB,      SCUv1_RST_REQ_USB_SHIFT,    NULL,   0},
    {"DMA1",    SCUv1_RST_REQ_DMA1,     SCUv1_RST_REQ_DMA1_SHIFT,   NULL,   0},
    {"DMA2",    SCUv1_RST_REQ_DMA2,     SCUv1_RST_REQ_DMA2_SHIFT,   NULL,   0},
    {"DMA3",    SCUv1_RST_REQ_DMA3,     SCUv1_RST_REQ_DMA3_SHIFT,   NULL,   0},
    {"FIRDA",   SCUv1_RST_REQ_FIRDA,    SCUv1_RST_REQ_FIRDA_SHIFT,  NULL,   0},
    {"I2C",     SCUv1_RST_REQ_I2C,      SCUv1_RST_REQ_I2C_SHIFT,    NULL,   0},
};

static const DebugRegField scuv1_sleep_req_fields[] = {
    {"REQ", SCUv1_SLEEP_REQ_REQ,    SCUv1_SLEEP_REQ_REQ_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_wdtcon0_fields[] = {
    {"ENDINIT", SCUv1_WDTCON0_ENDINIT,  SCUv1_WDTCON0_ENDINIT_SHIFT,    NULL,   0},
    {"WDTLCK",  SCUv1_WDTCON0_WDTLCK,   SCUv1_WDTCON0_WDTLCK_SHIFT,     NULL,   0},
    {"WDTHPW0", SCUv1_WDTCON0_WDTHPW0,  SCUv1_WDTCON0_WDTHPW0_SHIFT,    NULL,   0},
    {"WDTHPW1", SCUv1_WDTCON0_WDTHPW1,  SCUv1_WDTCON0_WDTHPW1_SHIFT,    NULL,   0},
    {"WDTPW",   SCUv1_WDTCON0_WDTPW,    SCUv1_WDTCON0_WDTPW_SHIFT,      NULL,   0},
    {"WDTREL",  SCUv1_WDTCON0_WDTREL,   SCUv1_WDTCON0_WDTREL_SHIFT,     NULL,   0},
};

static const DebugRegField scuv1_wdtcon1_fields[] = {
    {"WDTIR",   SCUv1_WDTCON1_WDTIR,    SCUv1_WDTCON1_WDTIR_SHIFT,  NULL,   0},
    {"WDTDR",   SCUv1_WDTCON1_WDTDR,    SCUv1_WDTCON1_WDTDR_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_wdt_sr_fields[] = {
    {"WDTAE",   SCUv1_WDT_SR_WDTAE,     SCUv1_WDT_SR_WDTAE_SHIFT,   NULL,   0},
    {"WDTOE",   SCUv1_WDT_SR_WDTOE,     SCUv1_WDT_SR_WDTOE_SHIFT,   NULL,   0},
    {"WDTIS",   SCUv1_WDT_SR_WDTIS,     SCUv1_WDT_SR_WDTIS_SHIFT,   NULL,   0},
    {"WDTDS",   SCUv1_WDT_SR_WDTDS,     SCUv1_WDT_SR_WDTDS_SHIFT,   NULL,   0},
    {"WDTTO",   SCUv1_WDT_SR_WDTTO,     SCUv1_WDT_SR_WDTTO_SHIFT,   NULL,   0},
    {"WDTPR",   SCUv1_WDT_SR_WDTPR,     SCUv1_WDT_SR_WDTPR_SHIFT,   NULL,   0},
    {"WDTTIM",  SCUv1_WDT_SR_WDTTIM,    SCUv1_WDT_SR_WDTTIM_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_dsp_int_fields[] = {
    {"REQ", SCUv1_DSP_INT_REQ,  SCUv1_DSP_INT_REQ_SHIFT,    NULL,   0},
};

static const DebugRegValue scuv1_scuv1_exti_filter_ext0_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_EXT0_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_EXT0_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_EXT0_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_EXT0_CLOCK_3},
};

static const DebugRegValue scuv1_scuv1_exti_filter_ext1_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_EXT1_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_EXT1_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_EXT1_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_EXT1_CLOCK_3},
};

static const DebugRegValue scuv1_scuv1_exti_filter_ext2_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_EXT2_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_EXT2_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_EXT2_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_EXT2_CLOCK_3},
};

static const DebugRegValue scuv1_scuv1_exti_filter_ext3_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_EXT3_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_EXT3_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_EXT3_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_EXT3_CLOCK_3},
};

static const DebugRegValue scuv1_scuv1_exti_filter_ext4_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_EXT4_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_EXT4_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_EXT4_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_EXT4_CLOCK_3},
};

static const DebugRegValue scuv1_scuv1_exti_filter_pm_int_values[] = {
    {"OFF",     SCUv1_EXTI_FILTER_PM_INT_OFF},
    {"CLOCK_1", SCUv1_EXTI_FILTER_PM_INT_CLOCK_1},
    {"CLOCK_2", SCUv1_EXTI_FILTER_PM_INT_CLOCK_2},
    {"CLOCK_3", SCUv1_EXTI_FILTER_PM_INT_CLOCK_3},
};

static const DebugRegField scuv1_exti_filter_fields[] = {
    {"EXT0",    SCUv1_EXTI_FILTER_EXT0,     SCUv1_EXTI_FILTER_EXT0_SHIFT,   scuv1_scuv1_exti_filter_ext0_values,    ARRAY_SIZE(scuv1_scuv1_exti_filter_ext0_values)},
    {"EXT1",    SCUv1_EXTI_FILTER_EXT1,     SCUv1_EXTI_FILTER_EXT1_SHIFT,   scuv1_scuv1_exti_filter_ext1_values,    ARRAY_SIZE(scuv1_scuv1_exti_filter_ext1_values)},
    {"EXT2",    SCUv1_EXTI_FILTER_EXT2,     SCUv1_EXTI_FILTER_EXT2_SHIFT,   scuv1_scuv1_exti_filter_ext2_values,    ARRAY_SIZE(scuv1_scuv1_exti_filter_ext2_values)},
    {"EXT3",    SCUv1_EXTI_FILTER_EXT3,     SCUv1_EXTI_FILTER_EXT3_SHIFT,   scuv1_scuv1_exti_filter_ext3_values,    ARRAY_SIZE(scuv1_scuv1_exti_filter_ext3_values)},
    {"EXT4",    SCUv1_EXTI_FILTER_EXT4,     SCUv1_EXTI_FILTER_EXT4_SHIFT,   scuv1_scuv1_exti_filter_ext4_values,    ARRAY_SIZE(scuv1_scuv1_exti_filter_ext4_values)},
    {"PM_INT",  SCUv1_EXTI_FILTER_PM_INT,   SCUv1_EXTI_FILTER_PM_INT_SHIFT, scuv1_scuv1_exti_filter_pm_int_values,  ARRAY_SIZE(scuv1_scuv1_exti_filter_pm_int_values)},
};

static const DebugRegValue scuv1_scuv1_exti_edge_ext0_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_EXT0_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_EXT0_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_EXT0_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_EXT0_ANY},
};

static const DebugRegValue scuv1_scuv1_exti_edge_ext1_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_EXT1_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_EXT1_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_EXT1_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_EXT1_ANY},
};

static const DebugRegValue scuv1_scuv1_exti_edge_ext2_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_EXT2_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_EXT2_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_EXT2_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_EXT2_ANY},
};

static const DebugRegValue scuv1_scuv1_exti_edge_ext3_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_EXT3_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_EXT3_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_EXT3_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_EXT3_ANY},
};

static const DebugRegValue scuv1_scuv1_exti_edge_ext4_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_EXT4_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_EXT4_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_EXT4_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_EXT4_ANY},
};

static const DebugRegValue scuv1_scuv1_exti_edge_pm_int_values[] = {
    {"OFF",     SCUv1_EXTI_EDGE_PM_INT_OFF},
    {"RISING",  SCUv1_EXTI_EDGE_PM_INT_RISING},
    {"FALLING", SCUv1_EXTI_EDGE_PM_INT_FALLING},
    {"ANY",     SCUv1_EXTI_EDGE_PM_INT_ANY},
};

static const DebugRegField scuv1_exti_edge_fields[] = {
    {"EXT0",    SCUv1_EXTI_EDGE_EXT0,   SCUv1_EXTI_EDGE_EXT0_SHIFT,     scuv1_scuv1_exti_edge_ext0_values,      ARRAY_SIZE(scuv1_scuv1_exti_edge_ext0_values)},
    {"EXT1",    SCUv1_EXTI_EDGE_EXT1,   SCUv1_EXTI_EDGE_EXT1_SHIFT,     scuv1_scuv1_exti_edge_ext1_values,      ARRAY_SIZE(scuv1_scuv1_exti_edge_ext1_values)},
    {"EXT2",    SCUv1_EXTI_EDGE_EXT2,   SCUv1_EXTI_EDGE_EXT2_SHIFT,     scuv1_scuv1_exti_edge_ext2_values,      ARRAY_SIZE(scuv1_scuv1_exti_edge_ext2_values)},
    {"EXT3",    SCUv1_EXTI_EDGE_EXT3,   SCUv1_EXTI_EDGE_EXT3_SHIFT,     scuv1_scuv1_exti_edge_ext3_values,      ARRAY_SIZE(scuv1_scuv1_exti_edge_ext3_values)},
    {"EXT4",    SCUv1_EXTI_EDGE_EXT4,   SCUv1_EXTI_EDGE_EXT4_SHIFT,     scuv1_scuv1_exti_edge_ext4_values,      ARRAY_SIZE(scuv1_scuv1_exti_edge_ext4_values)},
    {"PM_INT",  SCUv1_EXTI_EDGE_PM_INT, SCUv1_EXTI_EDGE_PM_INT_SHIFT,   scuv1_scuv1_exti_edge_pm_int_values,    ARRAY_SIZE(scuv1_scuv1_exti_edge_pm_int_values)},
};

static const DebugRegField scuv1_ebuclc1_fields[] = {
    {"FLAG1",   SCUv1_EBUCLC1_FLAG1,    SCUv1_EBUCLC1_FLAG1_SHIFT,  NULL,   0},
    {"READY",   SCUv1_EBUCLC1_READY,    SCUv1_EBUCLC1_READY_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_ebuclc2_fields[] = {
    {"FLAG1",   SCUv1_EBUCLC2_FLAG1,    SCUv1_EBUCLC2_FLAG1_SHIFT,  NULL,   0},
    {"READY",   SCUv1_EBUCLC2_READY,    SCUv1_EBUCLC2_READY_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_ebuclc_fields[] = {
    {"LOCK",    SCUv1_EBUCLC_LOCK,      SCUv1_EBUCLC_LOCK_SHIFT,    NULL,   0},
    {"VCOBYP",  SCUv1_EBUCLC_VCOBYP,    SCUv1_EBUCLC_VCOBYP_SHIFT,  NULL,   0},
};

static const DebugRegValue scuv1_scuv1_emu_id_value_values[] = {
    {"QEMU",    SCUv1_EMU_ID_VALUE_QEMU},
};

static const DebugRegField scuv1_emu_id_fields[] = {
    {"VALUE",   SCUv1_EMU_ID_VALUE, SCUv1_EMU_ID_VALUE_SHIFT,   scuv1_scuv1_emu_id_value_values,    ARRAY_SIZE(scuv1_scuv1_emu_id_value_values)},
};

static const DebugRegField scuv1_manid_fields[] = {
    {"DEPT",    SCUv1_MANID_DEPT,   SCUv1_MANID_DEPT_SHIFT,     NULL,   0},
    {"MANUF",   SCUv1_MANID_MANUF,  SCUv1_MANID_MANUF_SHIFT,    NULL,   0},
};

static const DebugRegValue scuv1_scuv1_chipid_chipd_values[] = {
    {"PMB8875", SCUv1_CHIPID_CHIPD_PMB8875},
    {"PMB8876", SCUv1_CHIPID_CHIPD_PMB8876},
    {"PMB8877", SCUv1_CHIPID_CHIPD_PMB8877},
};

static const DebugRegField scuv1_chipid_fields[] = {
    {"CHREV",   SCUv1_CHIPID_CHREV, SCUv1_CHIPID_CHREV_SHIFT,   NULL,                               0},
    {"CHIPD",   SCUv1_CHIPID_CHIPD, SCUv1_CHIPID_CHIPD_SHIFT,   scuv1_scuv1_chipid_chipd_values,    ARRAY_SIZE(scuv1_scuv1_chipid_chipd_values)},
};

static const DebugRegField scuv1_rtcif_fields[] = {
    {"RTCIFEN", SCUv1_RTCIF_RTCIFEN,    SCUv1_RTCIF_RTCIFEN_SHIFT,  NULL,   0},
};

static const DebugRegValue scuv1_scuv1_uid1_platform_values[] = {
    {"800", SCUv1_UID1_PLATFORM_800},
    {"801", SCUv1_UID1_PLATFORM_801},
    {"802", SCUv1_UID1_PLATFORM_802},
    {"803", SCUv1_UID1_PLATFORM_803},
};

static const DebugRegField scuv1_uid1_fields[] = {
    {"SECBOOT",     SCUv1_UID1_SECBOOT,     SCUv1_UID1_SECBOOT_SHIFT,   NULL,                               0},
    {"PLATFORM",    SCUv1_UID1_PLATFORM,    SCUv1_UID1_PLATFORM_SHIFT,  scuv1_scuv1_uid1_platform_values,   ARRAY_SIZE(scuv1_scuv1_uid1_platform_values)},
};

static const DebugRegField scuv1_uid2_fields[] = {
    {"BOOT_USART1", SCUv1_UID2_BOOT_USART1, SCUv1_UID2_BOOT_USART1_SHIFT,   NULL,   0},
    {"BOOT_BSL",    SCUv1_UID2_BOOT_BSL,    SCUv1_UID2_BOOT_BSL_SHIFT,      NULL,   0},
    {"BOOT_USB",    SCUv1_UID2_BOOT_USB,    SCUv1_UID2_BOOT_USB_SHIFT,      NULL,   0},
};

static const DebugRegField scuv1_boot_flag_fields[] = {
    {"BOOT_OK", SCUv1_BOOT_FLAG_BOOT_OK,    SCUv1_BOOT_FLAG_BOOT_OK_SHIFT,  NULL,   0},
};

static const DebugRegField scuv1_romamcr_fields[] = {
    {"MOUNT_BROM",  SCUv1_ROMAMCR_MOUNT_BROM,   SCUv1_ROMAMCR_MOUNT_BROM_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_rtid_fields[] = {
    {"RT",  SCUv1_RTID_RT,  SCUv1_RTID_RT_SHIFT,    NULL,   0},
};

static const DebugRegField scuv1_dmars_fields[] = {
    {"SEL0",    SCUv1_DMARS_SEL0,   SCUv1_DMARS_SEL0_SHIFT,     NULL,   0},
    {"SEL1",    SCUv1_DMARS_SEL1,   SCUv1_DMARS_SEL1_SHIFT,     NULL,   0},
    {"SEL2",    SCUv1_DMARS_SEL2,   SCUv1_DMARS_SEL2_SHIFT,     NULL,   0},
    {"SEL3",    SCUv1_DMARS_SEL3,   SCUv1_DMARS_SEL3_SHIFT,     NULL,   0},
    {"SEL4",    SCUv1_DMARS_SEL4,   SCUv1_DMARS_SEL4_SHIFT,     NULL,   0},
    {"SEL5",    SCUv1_DMARS_SEL5,   SCUv1_DMARS_SEL5_SHIFT,     NULL,   0},
    {"SEL6",    SCUv1_DMARS_SEL6,   SCUv1_DMARS_SEL6_SHIFT,     NULL,   0},
    {"SEL7",    SCUv1_DMARS_SEL7,   SCUv1_DMARS_SEL7_SHIFT,     NULL,   0},
    {"SEL8",    SCUv1_DMARS_SEL8,   SCUv1_DMARS_SEL8_SHIFT,     NULL,   0},
    {"SEL9",    SCUv1_DMARS_SEL9,   SCUv1_DMARS_SEL9_SHIFT,     NULL,   0},
    {"SEL10",   SCUv1_DMARS_SEL10,  SCUv1_DMARS_SEL10_SHIFT,    NULL,   0},
    {"SEL11",   SCUv1_DMARS_SEL11,  SCUv1_DMARS_SEL11_SHIFT,    NULL,   0},
    {"SEL12",   SCUv1_DMARS_SEL12,  SCUv1_DMARS_SEL12_SHIFT,    NULL,   0},
    {"SEL13",   SCUv1_DMARS_SEL13,  SCUv1_DMARS_SEL13_SHIFT,    NULL,   0},
    {"SEL14",   SCUv1_DMARS_SEL14,  SCUv1_DMARS_SEL14_SHIFT,    NULL,   0},
    {"SEL15",   SCUv1_DMARS_SEL15,  SCUv1_DMARS_SEL15_SHIFT,    NULL,   0},
};

static const DebugRegField scuv1_exti0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_exti1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_exti2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_exti3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_exti4_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_pm_int_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_dsp_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_unk3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_unk4_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_unk0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_unk1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField scuv1_unk2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg scuv1_regs[] = {
    {"CLC",         SCUv1_CLC,          scuv1_clc_fields,           ARRAY_SIZE(scuv1_clc_fields)},
    {"ID",          SCUv1_ID,           scuv1_id_fields,            ARRAY_SIZE(scuv1_id_fields)},
    {"RST_SR",      SCUv1_RST_SR,       scuv1_rst_sr_fields,        ARRAY_SIZE(scuv1_rst_sr_fields)},
    {"RST_CON",     SCUv1_RST_CON,      scuv1_rst_con_fields,       ARRAY_SIZE(scuv1_rst_con_fields)},
    {"RST_REQ",     SCUv1_RST_REQ,      scuv1_rst_req_fields,       ARRAY_SIZE(scuv1_rst_req_fields)},
    {"SLEEP_REQ",   SCUv1_SLEEP_REQ,    scuv1_sleep_req_fields,     ARRAY_SIZE(scuv1_sleep_req_fields)},
    {"WDTCON0",     SCUv1_WDTCON0,      scuv1_wdtcon0_fields,       ARRAY_SIZE(scuv1_wdtcon0_fields)},
    {"WDTCON1",     SCUv1_WDTCON1,      scuv1_wdtcon1_fields,       ARRAY_SIZE(scuv1_wdtcon1_fields)},
    {"WDT_SR",      SCUv1_WDT_SR,       scuv1_wdt_sr_fields,        ARRAY_SIZE(scuv1_wdt_sr_fields)},
    {"DSP_INT",     SCUv1_DSP_INT,      scuv1_dsp_int_fields,       ARRAY_SIZE(scuv1_dsp_int_fields)},
    {"EXTI_FILTER", SCUv1_EXTI_FILTER,  scuv1_exti_filter_fields,   ARRAY_SIZE(scuv1_exti_filter_fields)},
    {"EXTI_EDGE",   SCUv1_EXTI_EDGE,    scuv1_exti_edge_fields,     ARRAY_SIZE(scuv1_exti_edge_fields)},
    {"EBUCLC1",     SCUv1_EBUCLC1,      scuv1_ebuclc1_fields,       ARRAY_SIZE(scuv1_ebuclc1_fields)},
    {"EBUCLC2",     SCUv1_EBUCLC2,      scuv1_ebuclc2_fields,       ARRAY_SIZE(scuv1_ebuclc2_fields)},
    {"EBUCLC",      SCUv1_EBUCLC,       scuv1_ebuclc_fields,        ARRAY_SIZE(scuv1_ebuclc_fields)},
    {"EMU_ID",      SCUv1_EMU_ID,       scuv1_emu_id_fields,        ARRAY_SIZE(scuv1_emu_id_fields)},
    {"MANID",       SCUv1_MANID,        scuv1_manid_fields,         ARRAY_SIZE(scuv1_manid_fields)},
    {"CHIPID",      SCUv1_CHIPID,       scuv1_chipid_fields,        ARRAY_SIZE(scuv1_chipid_fields)},
    {"RTCIF",       SCUv1_RTCIF,        scuv1_rtcif_fields,         ARRAY_SIZE(scuv1_rtcif_fields)},
    {"UID0",        SCUv1_UID0,         NULL,                       0},
    {"UID1",        SCUv1_UID1,         scuv1_uid1_fields,          ARRAY_SIZE(scuv1_uid1_fields)},
    {"UID2",        SCUv1_UID2,         scuv1_uid2_fields,          ARRAY_SIZE(scuv1_uid2_fields)},
    {"BOOT_FLAG",   SCUv1_BOOT_FLAG,    scuv1_boot_flag_fields,     ARRAY_SIZE(scuv1_boot_flag_fields)},
    {"ROMAMCR",     SCUv1_ROMAMCR,      scuv1_romamcr_fields,       ARRAY_SIZE(scuv1_romamcr_fields)},
    {"RTID",        SCUv1_RTID,         scuv1_rtid_fields,          ARRAY_SIZE(scuv1_rtid_fields)},
    {"DMARS",       SCUv1_DMARS,        scuv1_dmars_fields,         ARRAY_SIZE(scuv1_dmars_fields)},
    {"EXTI0_SRC",   SCUv1_EXTI0_SRC,    scuv1_exti0_src_fields,     ARRAY_SIZE(scuv1_exti0_src_fields)},
    {"EXTI1_SRC",   SCUv1_EXTI1_SRC,    scuv1_exti1_src_fields,     ARRAY_SIZE(scuv1_exti1_src_fields)},
    {"EXTI2_SRC",   SCUv1_EXTI2_SRC,    scuv1_exti2_src_fields,     ARRAY_SIZE(scuv1_exti2_src_fields)},
    {"EXTI3_SRC",   SCUv1_EXTI3_SRC,    scuv1_exti3_src_fields,     ARRAY_SIZE(scuv1_exti3_src_fields)},
    {"EXTI4_SRC",   SCUv1_EXTI4_SRC,    scuv1_exti4_src_fields,     ARRAY_SIZE(scuv1_exti4_src_fields)},
    {"PM_INT_SRC",  SCUv1_PM_INT_SRC,   scuv1_pm_int_src_fields,    ARRAY_SIZE(scuv1_pm_int_src_fields)},
    {"DSP_SRC0",    SCUv1_DSP_SRC0,     scuv1_dsp_src_fields,       ARRAY_SIZE(scuv1_dsp_src_fields)},
    {"DSP_SRC1",    SCUv1_DSP_SRC1,     scuv1_dsp_src_fields,       ARRAY_SIZE(scuv1_dsp_src_fields)},
    {"DSP_SRC2",    SCUv1_DSP_SRC2,     scuv1_dsp_src_fields,       ARRAY_SIZE(scuv1_dsp_src_fields)},
    {"DSP_SRC3",    SCUv1_DSP_SRC3,     scuv1_dsp_src_fields,       ARRAY_SIZE(scuv1_dsp_src_fields)},
    {"UNK3_SRC",    SCUv1_UNK3_SRC,     scuv1_unk3_src_fields,      ARRAY_SIZE(scuv1_unk3_src_fields)},
    {"UNK4_SRC",    SCUv1_UNK4_SRC,     scuv1_unk4_src_fields,      ARRAY_SIZE(scuv1_unk4_src_fields)},
    {"UNK0_SRC",    SCUv1_UNK0_SRC,     scuv1_unk0_src_fields,      ARRAY_SIZE(scuv1_unk0_src_fields)},
    {"UNK1_SRC",    SCUv1_UNK1_SRC,     scuv1_unk1_src_fields,      ARRAY_SIZE(scuv1_unk1_src_fields)},
    {"UNK2_SRC",    SCUv1_UNK2_SRC,     scuv1_unk2_src_fields,      ARRAY_SIZE(scuv1_unk2_src_fields)},
};

const DebugRegs ifx_scuv1_debug_regs = {
    .regs = scuv1_regs,
    .count = ARRAY_SIZE(scuv1_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
