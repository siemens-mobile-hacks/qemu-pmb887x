#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue mmc_mmc_cmd_od_values[] = {
    {"PUSH_PULL",   MMC_CMD_OD_PUSH_PULL},
    {"OPEN_DRAIN",  MMC_CMD_OD_OPEN_DRAIN},
};

static const DebugRegValue mmc_mmc_cmd_response_values[] = {
    {"NONE",    MMC_CMD_Response_NONE},
    {"R1",      MMC_CMD_Response_R1},
    {"R2",      MMC_CMD_Response_R2},
    {"R3",      MMC_CMD_Response_R3},
    {"R4",      MMC_CMD_Response_R4},
    {"R5",      MMC_CMD_Response_R5},
    {"R6",      MMC_CMD_Response_R6},
};

static const DebugRegValue mmc_mmc_cmd_type_values[] = {
    {"BC",      MMC_CMD_Type_BC},
    {"BCR",     MMC_CMD_Type_BCR},
    {"AC",      MMC_CMD_Type_AC},
    {"ADTC",    MMC_CMD_Type_ADTC},
};

static const DebugRegValue mmc_mmc_cmd_shr_values[] = {
    {"NORMAL",                  MMC_CMD_SHR_NORMAL},
    {"STREAM_OR_HOST_RESPONSE", MMC_CMD_SHR_STREAM_OR_HOST_RESPONSE},
};

static const DebugRegValue mmc_mmc_cmd_ddir_values[] = {
    {"WRITE",   MMC_CMD_DDir_WRITE},
    {"READ",    MMC_CMD_DDir_READ},
};

static const DebugRegField mmc_cmd_fields[] = {
    {"Cmd_Index",   MMC_CMD_Cmd_Index,  MMC_CMD_Cmd_Index_SHIFT,    NULL,                           0},
    {"OD",          MMC_CMD_OD,         MMC_CMD_OD_SHIFT,           mmc_mmc_cmd_od_values,          ARRAY_SIZE(mmc_mmc_cmd_od_values)},
    {"Init",        MMC_CMD_Init,       MMC_CMD_Init_SHIFT,         NULL,                           0},
    {"Response",    MMC_CMD_Response,   MMC_CMD_Response_SHIFT,     mmc_mmc_cmd_response_values,    ARRAY_SIZE(mmc_mmc_cmd_response_values)},
    {"Busy",        MMC_CMD_Busy,       MMC_CMD_Busy_SHIFT,         NULL,                           0},
    {"Type",        MMC_CMD_Type,       MMC_CMD_Type_SHIFT,         mmc_mmc_cmd_type_values,        ARRAY_SIZE(mmc_mmc_cmd_type_values)},
    {"SHR",         MMC_CMD_SHR,        MMC_CMD_SHR_SHIFT,          mmc_mmc_cmd_shr_values,         ARRAY_SIZE(mmc_mmc_cmd_shr_values)},
    {"DDir",        MMC_CMD_DDir,       MMC_CMD_DDir_SHIFT,         mmc_mmc_cmd_ddir_values,        ARRAY_SIZE(mmc_mmc_cmd_ddir_values)},
};

static const DebugRegValue mmc_mmc_con_clk_div_values[] = {
    {"DISABLED",    MMC_CON_Clk_div_DISABLED},
};

static const DebugRegValue mmc_mmc_con_mode_values[] = {
    {"MMC_SD",      MMC_CON_Mode_MMC_SD},
    {"SPI_MODE1",   MMC_CON_Mode_SPI_MODE1},
    {"SYSTEST",     MMC_CON_Mode_SYSTEST},
    {"SPI_MODE2",   MMC_CON_Mode_SPI_MODE2},
};

static const DebugRegValue mmc_mmc_con_dw_values[] = {
    {"BITS_1",  MMC_CON_DW_BITS_1},
    {"BITS_4",  MMC_CON_DW_BITS_4},
};

static const DebugRegField mmc_con_fields[] = {
    {"Clk_div",     MMC_CON_Clk_div,    MMC_CON_Clk_div_SHIFT,  mmc_mmc_con_clk_div_values, ARRAY_SIZE(mmc_mmc_con_clk_div_values)},
    {"Power_up",    MMC_CON_Power_up,   MMC_CON_Power_up_SHIFT, NULL,                       0},
    {"Mode",        MMC_CON_Mode,       MMC_CON_Mode_SHIFT,     mmc_mmc_con_mode_values,    ARRAY_SIZE(mmc_mmc_con_mode_values)},
    {"DW",          MMC_CON_DW,         MMC_CON_DW_SHIFT,       mmc_mmc_con_dw_values,      ARRAY_SIZE(mmc_mmc_con_dw_values)},
};

static const DebugRegField mmc_stat_fields[] = {
    {"End_of_Cmd",      MMC_STAT_End_of_Cmd,    MMC_STAT_End_of_Cmd_SHIFT,      NULL,   0},
    {"Card_Busy",       MMC_STAT_Card_Busy,     MMC_STAT_Card_Busy_SHIFT,       NULL,   0},
    {"Block_RS",        MMC_STAT_Block_RS,      MMC_STAT_Block_RS_SHIFT,        NULL,   0},
    {"EOF_Busy",        MMC_STAT_EOF_Busy,      MMC_STAT_EOF_Busy_SHIFT,        NULL,   0},
    {"Data_timeout",    MMC_STAT_Data_timeout,  MMC_STAT_Data_timeout_SHIFT,    NULL,   0},
    {"Data_CRC",        MMC_STAT_Data_CRC,      MMC_STAT_Data_CRC_SHIFT,        NULL,   0},
    {"Cmd_timeout",     MMC_STAT_Cmd_timeout,   MMC_STAT_Cmd_timeout_SHIFT,     NULL,   0},
    {"Cmd_CRC",         MMC_STAT_Cmd_CRC,       MMC_STAT_Cmd_CRC_SHIFT,         NULL,   0},
    {"A_Full",          MMC_STAT_A_Full,        MMC_STAT_A_Full_SHIFT,          NULL,   0},
    {"A_Empty",         MMC_STAT_A_Empty,       MMC_STAT_A_Empty_SHIFT,         NULL,   0},
    {"OCR_busy",        MMC_STAT_OCR_busy,      MMC_STAT_OCR_busy_SHIFT,        NULL,   0},
    {"Card_IRQ",        MMC_STAT_Card_IRQ,      MMC_STAT_Card_IRQ_SHIFT,        NULL,   0},
    {"Card_Err",        MMC_STAT_Card_Err,      MMC_STAT_Card_Err_SHIFT,        NULL,   0},
};

static const DebugRegField mmc_ie_fields[] = {
    {"End_of_Cmd_IE",   MMC_IE_End_of_Cmd_IE,   MMC_IE_End_of_Cmd_IE_SHIFT,     NULL,   0},
    {"Card_Busy_IE",    MMC_IE_Card_Busy_IE,    MMC_IE_Card_Busy_IE_SHIFT,      NULL,   0},
    {"Block_RS_IE",     MMC_IE_Block_RS_IE,     MMC_IE_Block_RS_IE_SHIFT,       NULL,   0},
    {"EOF_Busy_IE",     MMC_IE_EOF_Busy_IE,     MMC_IE_EOF_Busy_IE_SHIFT,       NULL,   0},
    {"Data_timeout_IE", MMC_IE_Data_timeout_IE, MMC_IE_Data_timeout_IE_SHIFT,   NULL,   0},
    {"Data_CRC_IE",     MMC_IE_Data_CRC_IE,     MMC_IE_Data_CRC_IE_SHIFT,       NULL,   0},
    {"Cmd_timeout_IE",  MMC_IE_Cmd_timeout_IE,  MMC_IE_Cmd_timeout_IE_SHIFT,    NULL,   0},
    {"Cmd_CRC_IE",      MMC_IE_Cmd_CRC_IE,      MMC_IE_Cmd_CRC_IE_SHIFT,        NULL,   0},
    {"A_Full_IE",       MMC_IE_A_Full_IE,       MMC_IE_A_Full_IE_SHIFT,         NULL,   0},
    {"A_Empty_IE",      MMC_IE_A_Empty_IE,      MMC_IE_A_Empty_IE_SHIFT,        NULL,   0},
    {"OCR_busy_IE",     MMC_IE_OCR_busy_IE,     MMC_IE_OCR_busy_IE_SHIFT,       NULL,   0},
    {"Card_IRQ_IE",     MMC_IE_Card_IRQ_IE,     MMC_IE_Card_IRQ_IE_SHIFT,       NULL,   0},
    {"Card_Err_IE",     MMC_IE_Card_Err_IE,     MMC_IE_Card_Err_IE_SHIFT,       NULL,   0},
};

static const DebugRegValue mmc_mmc_cto_cto_values[] = {
    {"DISABLED",    MMC_CTO_CTO_DISABLED},
};

static const DebugRegField mmc_cto_fields[] = {
    {"CTO", MMC_CTO_CTO,    MMC_CTO_CTO_SHIFT,  mmc_mmc_cto_cto_values, ARRAY_SIZE(mmc_mmc_cto_cto_values)},
};

static const DebugRegField mmc_blen_fields[] = {
    {"BLEN",    MMC_BLEN_BLEN,  MMC_BLEN_BLEN_SHIFT,    NULL,   0},
};

static const DebugRegField mmc_nblk_fields[] = {
    {"NBLK",    MMC_NBLK_NBLK,  MMC_NBLK_NBLK_SHIFT,    NULL,   0},
};

static const DebugRegField mmc_buf_fields[] = {
    {"AE_Level",    MMC_BUF_AE_Level,   MMC_BUF_AE_Level_SHIFT,     NULL,   0},
    {"TX_DMA_En",   MMC_BUF_TX_DMA_En,  MMC_BUF_TX_DMA_En_SHIFT,    NULL,   0},
    {"AF_Level",    MMC_BUF_AF_Level,   MMC_BUF_AF_Level_SHIFT,     NULL,   0},
    {"RX_DMA_En",   MMC_BUF_RX_DMA_En,  MMC_BUF_RX_DMA_En_SHIFT,    NULL,   0},
};

static const DebugRegValue mmc_mmc_spi_pol_values[] = {
    {"RISING",  MMC_SPI_POL_RISING},
    {"FALLING", MMC_SPI_POL_FALLING},
};

static const DebugRegValue mmc_mmc_spi_csm_values[] = {
    {"AUTO",    MMC_SPI_CSM_AUTO},
    {"MANUAL",  MMC_SPI_CSM_MANUAL},
};

static const DebugRegValue mmc_mmc_spi_cs_values[] = {
    {"NONE",    MMC_SPI_CS_NONE},
    {"CS1",     MMC_SPI_CS_CS1},
    {"CS2",     MMC_SPI_CS_CS2},
    {"CS3",     MMC_SPI_CS_CS3},
};

static const DebugRegValue mmc_mmc_spi_tcss_values[] = {
    {"CYCLES_1",    MMC_SPI_TCSS_CYCLES_1},
    {"CYCLES_2",    MMC_SPI_TCSS_CYCLES_2},
    {"CYCLES_3",    MMC_SPI_TCSS_CYCLES_3},
    {"CYCLES_4",    MMC_SPI_TCSS_CYCLES_4},
};

static const DebugRegValue mmc_mmc_spi_tcsh_values[] = {
    {"CYCLES_0_5",  MMC_SPI_TCSH_CYCLES_0_5},
    {"CYCLES_1_5",  MMC_SPI_TCSH_CYCLES_1_5},
    {"CYCLES_2_5",  MMC_SPI_TCSH_CYCLES_2_5},
    {"CYCLES_3_5",  MMC_SPI_TCSH_CYCLES_3_5},
};

static const DebugRegField mmc_spi_fields[] = {
    {"POL",     MMC_SPI_POL,    MMC_SPI_POL_SHIFT,      mmc_mmc_spi_pol_values,     ARRAY_SIZE(mmc_mmc_spi_pol_values)},
    {"PHA",     MMC_SPI_PHA,    MMC_SPI_PHA_SHIFT,      NULL,                       0},
    {"CSD",     MMC_SPI_CSD,    MMC_SPI_CSD_SHIFT,      NULL,                       0},
    {"CSM",     MMC_SPI_CSM,    MMC_SPI_CSM_SHIFT,      mmc_mmc_spi_csm_values,     ARRAY_SIZE(mmc_mmc_spi_csm_values)},
    {"CS",      MMC_SPI_CS,     MMC_SPI_CS_SHIFT,       mmc_mmc_spi_cs_values,      ARRAY_SIZE(mmc_mmc_spi_cs_values)},
    {"TCSS",    MMC_SPI_TCSS,   MMC_SPI_TCSS_SHIFT,     mmc_mmc_spi_tcss_values,    ARRAY_SIZE(mmc_mmc_spi_tcss_values)},
    {"TCSH",    MMC_SPI_TCSH,   MMC_SPI_TCSH_SHIFT,     mmc_mmc_spi_tcsh_values,    ARRAY_SIZE(mmc_mmc_spi_tcsh_values)},
    {"WnR",     MMC_SPI_WnR,    MMC_SPI_WnR_SHIFT,      NULL,                       0},
    {"Start",   MMC_SPI_Start,  MMC_SPI_Start_SHIFT,    NULL,                       0},
};

static const DebugRegValue mmc_mmc_sdio_dto_ps_en_values[] = {
    {"X1",      MMC_SDIO_DTO_PS_En_X1},
    {"X1024",   MMC_SDIO_DTO_PS_En_X1024},
};

static const DebugRegField mmc_sdio_fields[] = {
    {"DTO_PS_En",   MMC_SDIO_DTO_PS_En, MMC_SDIO_DTO_PS_En_SHIFT,   mmc_mmc_sdio_dto_ps_en_values,  ARRAY_SIZE(mmc_mmc_sdio_dto_ps_en_values)},
    {"CER1_3_En",   MMC_SDIO_CER1_3_En, MMC_SDIO_CER1_3_En_SHIFT,   NULL,                           0},
};

static const DebugRegValue mmc_mmc_syst_cmd_dir_values[] = {
    {"INPUT",   MMC_SYST_CMD_dir_INPUT},
    {"OUTPUT",  MMC_SYST_CMD_dir_OUTPUT},
};

static const DebugRegValue mmc_mmc_syst_dat_dir_values[] = {
    {"INPUT",   MMC_SYST_DAT_dir_INPUT},
    {"OUTPUT",  MMC_SYST_DAT_dir_OUTPUT},
};

static const DebugRegField mmc_syst_fields[] = {
    {"CS1_dat",     MMC_SYST_CS1_dat,       MMC_SYST_CS1_dat_SHIFT,     NULL,                           0},
    {"CS2_dat",     MMC_SYST_CS2_dat,       MMC_SYST_CS2_dat_SHIFT,     NULL,                           0},
    {"CS3_dat",     MMC_SYST_CS3_dat,       MMC_SYST_CS3_dat_SHIFT,     NULL,                           0},
    {"SPI_CK_dat",  MMC_SYST_SPI_CK_dat,    MMC_SYST_SPI_CK_dat_SHIFT,  NULL,                           0},
    {"MMC_CK_dat",  MMC_SYST_MMC_CK_dat,    MMC_SYST_MMC_CK_dat_SHIFT,  NULL,                           0},
    {"CMD_dat",     MMC_SYST_CMD_dat,       MMC_SYST_CMD_dat_SHIFT,     NULL,                           0},
    {"CMD_dir",     MMC_SYST_CMD_dir,       MMC_SYST_CMD_dir_SHIFT,     mmc_mmc_syst_cmd_dir_values,    ARRAY_SIZE(mmc_mmc_syst_cmd_dir_values)},
    {"DAT0_dat",    MMC_SYST_DAT0_dat,      MMC_SYST_DAT0_dat_SHIFT,    NULL,                           0},
    {"DAT1_dat",    MMC_SYST_DAT1_dat,      MMC_SYST_DAT1_dat_SHIFT,    NULL,                           0},
    {"DAT2_dat",    MMC_SYST_DAT2_dat,      MMC_SYST_DAT2_dat_SHIFT,    NULL,                           0},
    {"DAT3_dat",    MMC_SYST_DAT3_dat,      MMC_SYST_DAT3_dat_SHIFT,    NULL,                           0},
    {"DAT_dir",     MMC_SYST_DAT_dir,       MMC_SYST_DAT_dir_SHIFT,     mmc_mmc_syst_dat_dir_values,    ARRAY_SIZE(mmc_mmc_syst_dat_dir_values)},
    {"RDY_dat",     MMC_SYST_RDY_dat,       MMC_SYST_RDY_dat_SHIFT,     NULL,                           0},
};

static const DebugRegField mmc_rev_fields[] = {
    {"REV", MMC_REV_REV,    MMC_REV_REV_SHIFT,  NULL,   0},
};

static const DebugReg mmc_regs[] = {
    {"CMD",     MMC_CMD,    mmc_cmd_fields,     ARRAY_SIZE(mmc_cmd_fields)},
    {"ARGL",    MMC_ARGL,   NULL,               0},
    {"ARGH",    MMC_ARGH,   NULL,               0},
    {"CON",     MMC_CON,    mmc_con_fields,     ARRAY_SIZE(mmc_con_fields)},
    {"STAT",    MMC_STAT,   mmc_stat_fields,    ARRAY_SIZE(mmc_stat_fields)},
    {"IE",      MMC_IE,     mmc_ie_fields,      ARRAY_SIZE(mmc_ie_fields)},
    {"CTO",     MMC_CTO,    mmc_cto_fields,     ARRAY_SIZE(mmc_cto_fields)},
    {"DTO",     MMC_DTO,    NULL,               0},
    {"DATA",    MMC_DATA,   NULL,               0},
    {"BLEN",    MMC_BLEN,   mmc_blen_fields,    ARRAY_SIZE(mmc_blen_fields)},
    {"NBLK",    MMC_NBLK,   mmc_nblk_fields,    ARRAY_SIZE(mmc_nblk_fields)},
    {"BUF",     MMC_BUF,    mmc_buf_fields,     ARRAY_SIZE(mmc_buf_fields)},
    {"SPI",     MMC_SPI,    mmc_spi_fields,     ARRAY_SIZE(mmc_spi_fields)},
    {"SDIO",    MMC_SDIO,   mmc_sdio_fields,    ARRAY_SIZE(mmc_sdio_fields)},
    {"SYST",    MMC_SYST,   mmc_syst_fields,    ARRAY_SIZE(mmc_syst_fields)},
    {"REV",     MMC_REV,    mmc_rev_fields,     ARRAY_SIZE(mmc_rev_fields)},
    {"RSP0",    MMC_RSP0,   NULL,               0},
    {"RSP1",    MMC_RSP1,   NULL,               0},
    {"RSP2",    MMC_RSP2,   NULL,               0},
    {"RSP3",    MMC_RSP3,   NULL,               0},
    {"RSP4",    MMC_RSP4,   NULL,               0},
    {"RSP5",    MMC_RSP5,   NULL,               0},
    {"RSP6",    MMC_RSP6,   NULL,               0},
    {"RSP7",    MMC_RSP7,   NULL,               0},
};

const DebugRegs ti_mmc_debug_regs = {
    .regs = mmc_regs,
    .count = ARRAY_SIZE(mmc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
