#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ebi_pause_timer_fields[] = {
    {"PERIODS", EBI_PAUSE_TIMER_PERIODS,    EBI_PAUSE_TIMER_PERIODS_SHIFT,  NULL,   0},
};

static const DebugRegField ebi_ebi1_cfg_fields[] = {
    {"EBI1_CLK_POL",    EBI_EBI1_CFG_EBI1_CLK_POL,  EBI_EBI1_CFG_EBI1_CLK_POL_SHIFT,    NULL,   0},
};

static const DebugRegField ebi_ebi1_mpmc_stdy_sel_fields[] = {
    {"CS2", EBI_EBI1_MPMC_STDY_SEL_CS2, EBI_EBI1_MPMC_STDY_SEL_CS2_SHIFT,   NULL,   0},
    {"CS3", EBI_EBI1_MPMC_STDY_SEL_CS3, EBI_EBI1_MPMC_STDY_SEL_CS3_SHIFT,   NULL,   0},
};

static const DebugRegField ebi_ebi1_psram_cre_fields[] = {
    {"CRE", EBI_EBI1_PSRAM_CRE_CRE, EBI_EBI1_PSRAM_CRE_CRE_SHIFT,   NULL,   0},
};

static const DebugRegField ebi_ebi1_cs_cfg0_fields[] = {
    {"WAIT_RD",         EBI_EBI1_CS_CFG0_WAIT_RD,       EBI_EBI1_CS_CFG0_WAIT_RD_SHIFT,         NULL,   0},
    {"WAIT_WR",         EBI_EBI1_CS_CFG0_WAIT_WR,       EBI_EBI1_CS_CFG0_WAIT_WR_SHIFT,         NULL,   0},
    {"DELTA_RD",        EBI_EBI1_CS_CFG0_DELTA_RD,      EBI_EBI1_CS_CFG0_DELTA_RD_SHIFT,        NULL,   0},
    {"DELTA_WR",        EBI_EBI1_CS_CFG0_DELTA_WR,      EBI_EBI1_CS_CFG0_DELTA_WR_SHIFT,        NULL,   0},
    {"HOLD_WAIT",       EBI_EBI1_CS_CFG0_HOLD_WAIT,     EBI_EBI1_CS_CFG0_HOLD_WAIT_SHIFT,       NULL,   0},
    {"RECOVERY",        EBI_EBI1_CS_CFG0_RECOVERY,      EBI_EBI1_CS_CFG0_RECOVERY_SHIFT,        NULL,   0},
    {"PRECHARGE",       EBI_EBI1_CS_CFG0_PRECHARGE,     EBI_EBI1_CS_CFG0_PRECHARGE_SHIFT,       NULL,   0},
    {"AVD_RECOVERY",    EBI_EBI1_CS_CFG0_AVD_RECOVERY,  EBI_EBI1_CS_CFG0_AVD_RECOVERY_SHIFT,    NULL,   0},
};

static const DebugRegField ebi_ebi1_cs_cfg1_fields[] = {
    {"PAGE_RD_ENA",     EBI_EBI1_CS_CFG1_PAGE_RD_ENA,   EBI_EBI1_CS_CFG1_PAGE_RD_ENA_SHIFT,     NULL,   0},
    {"BURST_RD_ENA",    EBI_EBI1_CS_CFG1_BURST_RD_ENA,  EBI_EBI1_CS_CFG1_BURST_RD_ENA_SHIFT,    NULL,   0},
    {"BURST_WR_ENA",    EBI_EBI1_CS_CFG1_BURST_WR_ENA,  EBI_EBI1_CS_CFG1_BURST_WR_ENA_SHIFT,    NULL,   0},
};

static const DebugRegField ebi_ebi1_mem_ctlr_sel_cmd_fields[] = {
    {"MPMC",    EBI_EBI1_MEM_CTLR_SEL_CMD_MPMC, EBI_EBI1_MEM_CTLR_SEL_CMD_MPMC_SHIFT,   NULL,   0},
};

static const DebugRegField ebi_ebi1_mem_ctlr_sel_status_fields[] = {
    {"MPMC",    EBI_EBI1_MEM_CTLR_SEL_STATUS_MPMC,  EBI_EBI1_MEM_CTLR_SEL_STATUS_MPMC_SHIFT,    NULL,   0},
};

static const DebugRegValue ebi_ebi_ebi2_cfg_priority_values[] = {
    {"ARM_FIRST",   EBI_EBI2_CFG_PRIORITY_ARM_FIRST},
    {"DSP_FIRST",   EBI_EBI2_CFG_PRIORITY_DSP_FIRST},
};

static const DebugRegField ebi_ebi2_cfg_fields[] = {
    {"PRIORITY",    EBI_EBI2_CFG_PRIORITY,      EBI_EBI2_CFG_PRIORITY_SHIFT,    ebi_ebi_ebi2_cfg_priority_values,   ARRAY_SIZE(ebi_ebi_ebi2_cfg_priority_values)},
    {"NAND_BUS_EN", EBI_EBI2_CFG_NAND_BUS_EN,   EBI_EBI2_CFG_NAND_BUS_EN_SHIFT, NULL,                               0},
};

static const DebugRegField ebi_ebi2_mem_cfg0_fields[] = {
    {"WAIT_RD",     EBI_EBI2_MEM_CFG0_WAIT_RD,  EBI_EBI2_MEM_CFG0_WAIT_RD_SHIFT,    NULL,   0},
    {"WAIT_WR",     EBI_EBI2_MEM_CFG0_WAIT_WR,  EBI_EBI2_MEM_CFG0_WAIT_WR_SHIFT,    NULL,   0},
    {"DELTA_RD",    EBI_EBI2_MEM_CFG0_DELTA_RD, EBI_EBI2_MEM_CFG0_DELTA_RD_SHIFT,   NULL,   0},
    {"DELTA_WR",    EBI_EBI2_MEM_CFG0_DELTA_WR, EBI_EBI2_MEM_CFG0_DELTA_WR_SHIFT,   NULL,   0},
    {"HOLD_RD",     EBI_EBI2_MEM_CFG0_HOLD_RD,  EBI_EBI2_MEM_CFG0_HOLD_RD_SHIFT,    NULL,   0},
    {"HOLD_WR",     EBI_EBI2_MEM_CFG0_HOLD_WR,  EBI_EBI2_MEM_CFG0_HOLD_WR_SHIFT,    NULL,   0},
    {"RECOVERY",    EBI_EBI2_MEM_CFG0_RECOVERY, EBI_EBI2_MEM_CFG0_RECOVERY_SHIFT,   NULL,   0},
    {"CS_SETUP",    EBI_EBI2_MEM_CFG0_CS_SETUP, EBI_EBI2_MEM_CFG0_CS_SETUP_SHIFT,   NULL,   0},
};

static const DebugRegField ebi_lcd_cfg0_fields[] = {
    {"WAIT_RD",     EBI_LCD_CFG0_WAIT_RD,   EBI_LCD_CFG0_WAIT_RD_SHIFT,     NULL,   0},
    {"WAIT_WR",     EBI_LCD_CFG0_WAIT_WR,   EBI_LCD_CFG0_WAIT_WR_SHIFT,     NULL,   0},
    {"HOLD_RD",     EBI_LCD_CFG0_HOLD_RD,   EBI_LCD_CFG0_HOLD_RD_SHIFT,     NULL,   0},
    {"HOLD_WR",     EBI_LCD_CFG0_HOLD_WR,   EBI_LCD_CFG0_HOLD_WR_SHIFT,     NULL,   0},
    {"RECOVERY",    EBI_LCD_CFG0_RECOVERY,  EBI_LCD_CFG0_RECOVERY_SHIFT,    NULL,   0},
    {"CS_SETUP",    EBI_LCD_CFG0_CS_SETUP,  EBI_LCD_CFG0_CS_SETUP_SHIFT,    NULL,   0},
};

static const DebugRegValue ebi_ebi_lcd_cfg1_interface_type_values[] = {
    {"INTEL",       EBI_LCD_CFG1_INTERFACE_TYPE_INTEL},
    {"MOTOROLA",    EBI_LCD_CFG1_INTERFACE_TYPE_MOTOROLA},
};

static const DebugRegField ebi_lcd_cfg1_fields[] = {
    {"LCD_E_HIGH_RD",   EBI_LCD_CFG1_LCD_E_HIGH_RD,     EBI_LCD_CFG1_LCD_E_HIGH_RD_SHIFT,   NULL,                                   0},
    {"LCD_E_HIGH_WR",   EBI_LCD_CFG1_LCD_E_HIGH_WR,     EBI_LCD_CFG1_LCD_E_HIGH_WR_SHIFT,   NULL,                                   0},
    {"LCD_E_SETUP_RD",  EBI_LCD_CFG1_LCD_E_SETUP_RD,    EBI_LCD_CFG1_LCD_E_SETUP_RD_SHIFT,  NULL,                                   0},
    {"LCD_E_SETUP_WR",  EBI_LCD_CFG1_LCD_E_SETUP_WR,    EBI_LCD_CFG1_LCD_E_SETUP_WR_SHIFT,  NULL,                                   0},
    {"INTERFACE_TYPE",  EBI_LCD_CFG1_INTERFACE_TYPE,    EBI_LCD_CFG1_INTERFACE_TYPE_SHIFT,  ebi_ebi_lcd_cfg1_interface_type_values, ARRAY_SIZE(ebi_ebi_lcd_cfg1_interface_type_values)},
};

static const DebugRegField ebi_mdsp_ext_mem_fields[] = {
    {"VALUE",   EBI_MDSP_EXT_MEM_VALUE, EBI_MDSP_EXT_MEM_VALUE_SHIFT,   NULL,   0},
};

static const DebugReg ebi_regs[] = {
    {"PAUSE_PRESCALER",             EBI_PAUSE_PRESCALER,            NULL,                                   0},
    {"PAUSE_TIMER",                 EBI_PAUSE_TIMER,                ebi_pause_timer_fields,                 ARRAY_SIZE(ebi_pause_timer_fields)},
    {"UNK80",                       EBI_UNK80,                      NULL,                                   0},
    {"UNK88",                       EBI_UNK88,                      NULL,                                   0},
    {"UNK8C",                       EBI_UNK8C,                      NULL,                                   0},
    {"UNK90",                       EBI_UNK90,                      NULL,                                   0},
    {"EBI1_CFG",                    EBI_EBI1_CFG,                   ebi_ebi1_cfg_fields,                    ARRAY_SIZE(ebi_ebi1_cfg_fields)},
    {"EBI1_MPMC_STDY_SEL",          EBI_EBI1_MPMC_STDY_SEL,         ebi_ebi1_mpmc_stdy_sel_fields,          ARRAY_SIZE(ebi_ebi1_mpmc_stdy_sel_fields)},
    {"EBI1_PSRAM_CRE",              EBI_EBI1_PSRAM_CRE,             ebi_ebi1_psram_cre_fields,              ARRAY_SIZE(ebi_ebi1_psram_cre_fields)},
    {"EBI1_CS_CFG00",               EBI_EBI1_CS_CFG00,              ebi_ebi1_cs_cfg0_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg0_fields)},
    {"EBI1_CS_CFG01",               EBI_EBI1_CS_CFG01,              ebi_ebi1_cs_cfg0_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg0_fields)},
    {"EBI1_CS_CFG02",               EBI_EBI1_CS_CFG02,              ebi_ebi1_cs_cfg0_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg0_fields)},
    {"EBI1_CS_CFG03",               EBI_EBI1_CS_CFG03,              ebi_ebi1_cs_cfg0_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg0_fields)},
    {"EBI1_CS_CFG10",               EBI_EBI1_CS_CFG10,              ebi_ebi1_cs_cfg1_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg1_fields)},
    {"EBI1_CS_CFG11",               EBI_EBI1_CS_CFG11,              ebi_ebi1_cs_cfg1_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg1_fields)},
    {"EBI1_CS_CFG12",               EBI_EBI1_CS_CFG12,              ebi_ebi1_cs_cfg1_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg1_fields)},
    {"EBI1_CS_CFG13",               EBI_EBI1_CS_CFG13,              ebi_ebi1_cs_cfg1_fields,                ARRAY_SIZE(ebi_ebi1_cs_cfg1_fields)},
    {"EBI1_MEM_CTLR_SEL_CMD",       EBI_EBI1_MEM_CTLR_SEL_CMD,      ebi_ebi1_mem_ctlr_sel_cmd_fields,       ARRAY_SIZE(ebi_ebi1_mem_ctlr_sel_cmd_fields)},
    {"EBI1_MEM_CTLR_SEL_STATUS",    EBI_EBI1_MEM_CTLR_SEL_STATUS,   ebi_ebi1_mem_ctlr_sel_status_fields,    ARRAY_SIZE(ebi_ebi1_mem_ctlr_sel_status_fields)},
    {"EBI2_CFG",                    EBI_EBI2_CFG,                   ebi_ebi2_cfg_fields,                    ARRAY_SIZE(ebi_ebi2_cfg_fields)},
    {"EBI2_MEM_CFG00",              EBI_EBI2_MEM_CFG00,             ebi_ebi2_mem_cfg0_fields,               ARRAY_SIZE(ebi_ebi2_mem_cfg0_fields)},
    {"EBI2_MEM_CFG01",              EBI_EBI2_MEM_CFG01,             ebi_ebi2_mem_cfg0_fields,               ARRAY_SIZE(ebi_ebi2_mem_cfg0_fields)},
    {"EBI2_MEM_CFG02",              EBI_EBI2_MEM_CFG02,             ebi_ebi2_mem_cfg0_fields,               ARRAY_SIZE(ebi_ebi2_mem_cfg0_fields)},
    {"EBI2_MEM_CFG03",              EBI_EBI2_MEM_CFG03,             ebi_ebi2_mem_cfg0_fields,               ARRAY_SIZE(ebi_ebi2_mem_cfg0_fields)},
    {"EBI2_MEM_CFG10",              EBI_EBI2_MEM_CFG10,             NULL,                                   0},
    {"EBI2_MEM_CFG11",              EBI_EBI2_MEM_CFG11,             NULL,                                   0},
    {"EBI2_MEM_CFG12",              EBI_EBI2_MEM_CFG12,             NULL,                                   0},
    {"EBI2_MEM_CFG13",              EBI_EBI2_MEM_CFG13,             NULL,                                   0},
    {"LCD_CFG0",                    EBI_LCD_CFG0,                   ebi_lcd_cfg0_fields,                    ARRAY_SIZE(ebi_lcd_cfg0_fields)},
    {"LCD_CFG1",                    EBI_LCD_CFG1,                   ebi_lcd_cfg1_fields,                    ARRAY_SIZE(ebi_lcd_cfg1_fields)},
    {"MDSP_EXT_MEM",                EBI_MDSP_EXT_MEM,               ebi_mdsp_ext_mem_fields,                ARRAY_SIZE(ebi_mdsp_ext_mem_fields)},
    {"UNK1B4",                      EBI_UNK1B4,                     NULL,                                   0},
};

const DebugRegs qcom_ebi_debug_regs = {
    .regs = ebi_regs,
    .count = ARRAY_SIZE(ebi_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
