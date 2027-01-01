#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue tc_tc_emifs_config_reg_bm_values[] = {
    {"CS0_AT_0",    TC_EMIFS_CONFIG_REG_BM_CS0_AT_0},
    {"CS3_AT_0",    TC_EMIFS_CONFIG_REG_BM_CS3_AT_0},
};

static const DebugRegField tc_emifs_config_reg_fields[] = {
    {"WP",      TC_EMIFS_CONFIG_REG_WP,     TC_EMIFS_CONFIG_REG_WP_SHIFT,       NULL,                               0},
    {"BM",      TC_EMIFS_CONFIG_REG_BM,     TC_EMIFS_CONFIG_REG_BM_SHIFT,       tc_tc_emifs_config_reg_bm_values,   ARRAY_SIZE(tc_tc_emifs_config_reg_bm_values)},
    {"PWD_EN",  TC_EMIFS_CONFIG_REG_PWD_EN, TC_EMIFS_CONFIG_REG_PWD_EN_SHIFT,   NULL,                               0},
    {"PDE",     TC_EMIFS_CONFIG_REG_PDE,    TC_EMIFS_CONFIG_REG_PDE_SHIFT,      NULL,                               0},
    {"FR",      TC_EMIFS_CONFIG_REG_FR,     TC_EMIFS_CONFIG_REG_FR_SHIFT,       NULL,                               0},
};

static const DebugRegValue tc_tc_emifs_cs_config_fclkdiv_values[] = {
    {"DIV1",    TC_EMIFS_CS_CONFIG_FCLKDIV_DIV1},
    {"DIV2",    TC_EMIFS_CS_CONFIG_FCLKDIV_DIV2},
    {"DIV4",    TC_EMIFS_CS_CONFIG_FCLKDIV_DIV4},
    {"DIV6",    TC_EMIFS_CS_CONFIG_FCLKDIV_DIV6},
};

static const DebugRegValue tc_tc_emifs_cs_config_rdmode_values[] = {
    {"ASYNC",       TC_EMIFS_CS_CONFIG_RDMODE_ASYNC},
    {"PAGE_ROM_4",  TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_4},
    {"PAGE_ROM_8",  TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_8},
    {"PAGE_ROM_16", TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_16},
    {"SYNC_BURST",  TC_EMIFS_CS_CONFIG_RDMODE_SYNC_BURST},
};

static const DebugRegValue tc_tc_emifs_cs_config_fl_values[] = {
    {"INCREMENT",       TC_EMIFS_CS_CONFIG_FL_INCREMENT},
    {"NO_INCREMENT",    TC_EMIFS_CS_CONFIG_FL_NO_INCREMENT},
};

static const DebugRegField tc_emifs_cs_config_fields[] = {
    {"FCLKDIV",     TC_EMIFS_CS_CONFIG_FCLKDIV,     TC_EMIFS_CS_CONFIG_FCLKDIV_SHIFT,       tc_tc_emifs_cs_config_fclkdiv_values,   ARRAY_SIZE(tc_tc_emifs_cs_config_fclkdiv_values)},
    {"RT",          TC_EMIFS_CS_CONFIG_RT,          TC_EMIFS_CS_CONFIG_RT_SHIFT,            NULL,                                   0},
    {"RDWST",       TC_EMIFS_CS_CONFIG_RDWST,       TC_EMIFS_CS_CONFIG_RDWST_SHIFT,         NULL,                                   0},
    {"WRWST",       TC_EMIFS_CS_CONFIG_WRWST,       TC_EMIFS_CS_CONFIG_WRWST_SHIFT,         NULL,                                   0},
    {"PGWST_WELEN", TC_EMIFS_CS_CONFIG_PGWST_WELEN, TC_EMIFS_CS_CONFIG_PGWST_WELEN_SHIFT,   NULL,                                   0},
    {"RDMODE",      TC_EMIFS_CS_CONFIG_RDMODE,      TC_EMIFS_CS_CONFIG_RDMODE_SHIFT,        tc_tc_emifs_cs_config_rdmode_values,    ARRAY_SIZE(tc_tc_emifs_cs_config_rdmode_values)},
    {"BW",          TC_EMIFS_CS_CONFIG_BW,          TC_EMIFS_CS_CONFIG_BW_SHIFT,            NULL,                                   0},
    {"FL",          TC_EMIFS_CS_CONFIG_FL,          TC_EMIFS_CS_CONFIG_FL_SHIFT,            tc_tc_emifs_cs_config_fl_values,        ARRAY_SIZE(tc_tc_emifs_cs_config_fl_values)},
};

static const DebugRegValue tc_tc_emiff_sdram_config_are_values[] = {
    {"DISABLE", TC_EMIFF_SDRAM_CONFIG_ARE_DISABLE},
    {"ENABLE",  TC_EMIFF_SDRAM_CONFIG_ARE_ENABLE},
    {"BURST4",  TC_EMIFF_SDRAM_CONFIG_ARE_BURST4},
    {"BURST8",  TC_EMIFF_SDRAM_CONFIG_ARE_BURST8},
};

static const DebugRegValue tc_tc_emiff_sdram_config_sdram_type_values[] = {
    {"16M_X8_2BANK",    TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_16M_X8_2BANK},
    {"16M_X16_2BANK",   TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_16M_X16_2BANK},
    {"64M_X8_2BANK",    TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X8_2BANK},
    {"64M_X8_4BANK",    TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X8_4BANK},
    {"64M_X16_2BANK",   TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X16_2BANK},
    {"64M_X16_4BANK",   TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X16_4BANK},
    {"128M_X8_4BANK",   TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_128M_X8_4BANK},
    {"128M_X16_4BANK",  TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_128M_X16_4BANK},
    {"256M_X8_4BANK",   TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_256M_X8_4BANK},
    {"256M_X16_4BANK",  TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_256M_X16_4BANK},
};

static const DebugRegValue tc_tc_emiff_sdram_config_sdram_frequency_values[] = {
    {"SDF0",    TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF0},
    {"SDF1",    TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF1},
    {"SDF2",    TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF2},
    {"SDF3",    TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF3},
};

static const DebugRegField tc_emiff_sdram_config_fields[] = {
    {"SLRF",            TC_EMIFF_SDRAM_CONFIG_SLRF,             TC_EMIFF_SDRAM_CONFIG_SLRF_SHIFT,               NULL,                                               0},
    {"SD_RET",          TC_EMIFF_SDRAM_CONFIG_SD_RET,           TC_EMIFF_SDRAM_CONFIG_SD_RET_SHIFT,             NULL,                                               0},
    {"ARE",             TC_EMIFF_SDRAM_CONFIG_ARE,              TC_EMIFF_SDRAM_CONFIG_ARE_SHIFT,                tc_tc_emiff_sdram_config_are_values,                ARRAY_SIZE(tc_tc_emiff_sdram_config_are_values)},
    {"SDRAM_TYPE",      TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE,       TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_SHIFT,         tc_tc_emiff_sdram_config_sdram_type_values,         ARRAY_SIZE(tc_tc_emiff_sdram_config_sdram_type_values)},
    {"ARCV",            TC_EMIFF_SDRAM_CONFIG_ARCV,             TC_EMIFF_SDRAM_CONFIG_ARCV_SHIFT,               NULL,                                               0},
    {"SDRAM_FREQUENCY", TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY,  TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SHIFT,    tc_tc_emiff_sdram_config_sdram_frequency_values,    ARRAY_SIZE(tc_tc_emiff_sdram_config_sdram_frequency_values)},
    {"PWD",             TC_EMIFF_SDRAM_CONFIG_PWD,              TC_EMIFF_SDRAM_CONFIG_PWD_SHIFT,                NULL,                                               0},
    {"CLK",             TC_EMIFF_SDRAM_CONFIG_CLK,              TC_EMIFF_SDRAM_CONFIG_CLK_SHIFT,                NULL,                                               0},
};

static const DebugRegValue tc_tc_emiff_mrs_pasr_values[] = {
    {"ALL_BANKS",       TC_EMIFF_MRS_PASR_ALL_BANKS},
    {"HALF_ARRAY",      TC_EMIFF_MRS_PASR_HALF_ARRAY},
    {"QUARTER_ARRAY",   TC_EMIFF_MRS_PASR_QUARTER_ARRAY},
};

static const DebugRegValue tc_tc_emiff_mrs_tcsr_values[] = {
    {"70C", TC_EMIFF_MRS_TCSR_70C},
    {"45C", TC_EMIFF_MRS_TCSR_45C},
    {"15C", TC_EMIFF_MRS_TCSR_15C},
    {"85C", TC_EMIFF_MRS_TCSR_85C},
};

static const DebugRegValue tc_tc_emiff_mrs_casl_values[] = {
    {"CL1", TC_EMIFF_MRS_CASL_CL1},
    {"CL2", TC_EMIFF_MRS_CASL_CL2},
    {"CL3", TC_EMIFF_MRS_CASL_CL3},
};

static const DebugRegField tc_emiff_mrs_fields[] = {
    {"PASR",    TC_EMIFF_MRS_PASR,  TC_EMIFF_MRS_PASR_SHIFT,    tc_tc_emiff_mrs_pasr_values,    ARRAY_SIZE(tc_tc_emiff_mrs_pasr_values)},
    {"PGBL",    TC_EMIFF_MRS_PGBL,  TC_EMIFF_MRS_PGBL_SHIFT,    NULL,                           0},
    {"S_I",     TC_EMIFF_MRS_S_I,   TC_EMIFF_MRS_S_I_SHIFT,     NULL,                           0},
    {"TCSR",    TC_EMIFF_MRS_TCSR,  TC_EMIFF_MRS_TCSR_SHIFT,    tc_tc_emiff_mrs_tcsr_values,    ARRAY_SIZE(tc_tc_emiff_mrs_tcsr_values)},
    {"CASL",    TC_EMIFF_MRS_CASL,  TC_EMIFF_MRS_CASL_SHIFT,    tc_tc_emiff_mrs_casl_values,    ARRAY_SIZE(tc_tc_emiff_mrs_casl_values)},
    {"WBST",    TC_EMIFF_MRS_WBST,  TC_EMIFF_MRS_WBST_SHIFT,    NULL,                           0},
};

static const DebugRegField tc_timeout1_fields[] = {
    {"DMA",         TC_TIMEOUT1_DMA,        TC_TIMEOUT1_DMA_SHIFT,          NULL,   0},
    {"Local_bus",   TC_TIMEOUT1_Local_bus,  TC_TIMEOUT1_Local_bus_SHIFT,    NULL,   0},
};

static const DebugRegField tc_timeout2_fields[] = {
    {"LCD", TC_TIMEOUT2_LCD,    TC_TIMEOUT2_LCD_SHIFT,  NULL,   0},
    {"DSP", TC_TIMEOUT2_DSP,    TC_TIMEOUT2_DSP_SHIFT,  NULL,   0},
};

static const DebugRegValue tc_tc_endianism_swap_values[] = {
    {"BYTE",    TC_ENDIANISM_SWAP_BYTE},
    {"WORD",    TC_ENDIANISM_SWAP_WORD},
};

static const DebugRegField tc_endianism_fields[] = {
    {"EN",      TC_ENDIANISM_EN,    TC_ENDIANISM_EN_SHIFT,      NULL,                           0},
    {"SWAP",    TC_ENDIANISM_SWAP,  TC_ENDIANISM_SWAP_SHIFT,    tc_tc_endianism_swap_values,    ARRAY_SIZE(tc_tc_endianism_swap_values)},
};

static const DebugRegField tc_emiff_sdram_config_2_fields[] = {
    {"RFRSH_STBY",  TC_EMIFF_SDRAM_CONFIG_2_RFRSH_STBY, TC_EMIFF_SDRAM_CONFIG_2_RFRSH_STBY_SHIFT,   NULL,   0},
    {"RFRSH_RST",   TC_EMIFF_SDRAM_CONFIG_2_RFRSH_RST,  TC_EMIFF_SDRAM_CONFIG_2_RFRSH_RST_SHIFT,    NULL,   0},
};

static const DebugRegField tc_emifs_cfg_dyn_wait_fields[] = {
    {"DYNW_CS0",    TC_EMIFS_CFG_DYN_WAIT_DYNW_CS0, TC_EMIFS_CFG_DYN_WAIT_DYNW_CS0_SHIFT,   NULL,   0},
    {"DYNW_CS1",    TC_EMIFS_CFG_DYN_WAIT_DYNW_CS1, TC_EMIFS_CFG_DYN_WAIT_DYNW_CS1_SHIFT,   NULL,   0},
    {"DYNW_CS2",    TC_EMIFS_CFG_DYN_WAIT_DYNW_CS2, TC_EMIFS_CFG_DYN_WAIT_DYNW_CS2_SHIFT,   NULL,   0},
    {"DYNW_CS3",    TC_EMIFS_CFG_DYN_WAIT_DYNW_CS3, TC_EMIFS_CFG_DYN_WAIT_DYNW_CS3_SHIFT,   NULL,   0},
};

static const DebugReg tc_regs[] = {
    {"IMIF_PRIO",               TC_IMIF_PRIO,               NULL,                           0},
    {"EMIFS_PRIO",              TC_EMIFS_PRIO,              NULL,                           0},
    {"EMIFF_PRIO",              TC_EMIFF_PRIO,              NULL,                           0},
    {"EMIFS_CONFIG_REG",        TC_EMIFS_CONFIG_REG,        tc_emifs_config_reg_fields,     ARRAY_SIZE(tc_emifs_config_reg_fields)},
    {"EMIFS_CS_CONFIG0",        TC_EMIFS_CS_CONFIG0,        tc_emifs_cs_config_fields,      ARRAY_SIZE(tc_emifs_cs_config_fields)},
    {"EMIFS_CS_CONFIG1",        TC_EMIFS_CS_CONFIG1,        tc_emifs_cs_config_fields,      ARRAY_SIZE(tc_emifs_cs_config_fields)},
    {"EMIFS_CS_CONFIG2",        TC_EMIFS_CS_CONFIG2,        tc_emifs_cs_config_fields,      ARRAY_SIZE(tc_emifs_cs_config_fields)},
    {"EMIFS_CS_CONFIG3",        TC_EMIFS_CS_CONFIG3,        tc_emifs_cs_config_fields,      ARRAY_SIZE(tc_emifs_cs_config_fields)},
    {"EMIFF_SDRAM_CONFIG",      TC_EMIFF_SDRAM_CONFIG,      tc_emiff_sdram_config_fields,   ARRAY_SIZE(tc_emiff_sdram_config_fields)},
    {"EMIFF_MRS",               TC_EMIFF_MRS,               tc_emiff_mrs_fields,            ARRAY_SIZE(tc_emiff_mrs_fields)},
    {"TIMEOUT1",                TC_TIMEOUT1,                tc_timeout1_fields,             ARRAY_SIZE(tc_timeout1_fields)},
    {"TIMEOUT2",                TC_TIMEOUT2,                tc_timeout2_fields,             ARRAY_SIZE(tc_timeout2_fields)},
    {"TIMEOUT3",                TC_TIMEOUT3,                NULL,                           0},
    {"ENDIANISM",               TC_ENDIANISM,               tc_endianism_fields,            ARRAY_SIZE(tc_endianism_fields)},
    {"EMIFF_SDRAM_CONFIG_2",    TC_EMIFF_SDRAM_CONFIG_2,    tc_emiff_sdram_config_2_fields, ARRAY_SIZE(tc_emiff_sdram_config_2_fields)},
    {"EMIFS_CFG_DYN_WAIT",      TC_EMIFS_CFG_DYN_WAIT,      tc_emifs_cfg_dyn_wait_fields,   ARRAY_SIZE(tc_emifs_cfg_dyn_wait_fields)},
};

const DebugRegs ti_tc_debug_regs = {
    .regs = tc_regs,
    .count = ARRAY_SIZE(tc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
