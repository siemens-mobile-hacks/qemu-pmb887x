#include "qemu/osdep.h"
#include "regs-v1.h"

static const DebugRegField difv1_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField difv1_pisel_fields[] = {
    {"MRIS",    DIFv1_PISEL_MRIS,   DIFv1_PISEL_MRIS_SHIFT,     NULL,   0},
    {"SRIS",    DIFv1_PISEL_SRIS,   DIFv1_PISEL_SRIS_SHIFT,     NULL,   0},
    {"SCIS",    DIFv1_PISEL_SCIS,   DIFv1_PISEL_SCIS_SHIFT,     NULL,   0},
    {"SLSIS",   DIFv1_PISEL_SLSIS,  DIFv1_PISEL_SLSIS_SHIFT,    NULL,   0},
    {"STIP",    DIFv1_PISEL_STIP,   DIFv1_PISEL_STIP_SHIFT,     NULL,   0},
};

static const DebugRegField difv1_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue difv1_difv1_con_hb_values[] = {
    {"LSB", DIFv1_CON_HB_LSB},
    {"MSB", DIFv1_CON_HB_MSB},
};

static const DebugRegValue difv1_difv1_con_ph_values[] = {
    {"0",   DIFv1_CON_PH_0},
    {"1",   DIFv1_CON_PH_1},
};

static const DebugRegValue difv1_difv1_con_po_values[] = {
    {"0",   DIFv1_CON_PO_0},
    {"1",   DIFv1_CON_PO_1},
};

static const DebugRegValue difv1_difv1_con_ms_values[] = {
    {"SLAVE",   DIFv1_CON_MS_SLAVE},
    {"MASTER",  DIFv1_CON_MS_MASTER},
};

static const DebugRegValue difv1_difv1_con_bm_values[] = {
    {"1",   DIFv1_CON_BM_1},
    {"2",   DIFv1_CON_BM_2},
    {"3",   DIFv1_CON_BM_3},
    {"4",   DIFv1_CON_BM_4},
    {"5",   DIFv1_CON_BM_5},
    {"6",   DIFv1_CON_BM_6},
    {"7",   DIFv1_CON_BM_7},
    {"8",   DIFv1_CON_BM_8},
    {"9",   DIFv1_CON_BM_9},
    {"10",  DIFv1_CON_BM_10},
    {"11",  DIFv1_CON_BM_11},
    {"12",  DIFv1_CON_BM_12},
    {"13",  DIFv1_CON_BM_13},
    {"14",  DIFv1_CON_BM_14},
    {"15",  DIFv1_CON_BM_15},
    {"16",  DIFv1_CON_BM_16},
};

static const DebugRegField difv1_con_fields[] = {
    {"HB",      DIFv1_CON_HB,   DIFv1_CON_HB_SHIFT,     difv1_difv1_con_hb_values,  ARRAY_SIZE(difv1_difv1_con_hb_values)},
    {"PH",      DIFv1_CON_PH,   DIFv1_CON_PH_SHIFT,     difv1_difv1_con_ph_values,  ARRAY_SIZE(difv1_difv1_con_ph_values)},
    {"PO",      DIFv1_CON_PO,   DIFv1_CON_PO_SHIFT,     difv1_difv1_con_po_values,  ARRAY_SIZE(difv1_difv1_con_po_values)},
    {"LB",      DIFv1_CON_LB,   DIFv1_CON_LB_SHIFT,     NULL,                       0},
    {"TE",      DIFv1_CON_TE,   DIFv1_CON_TE_SHIFT,     NULL,                       0},
    {"TEN",     DIFv1_CON_TEN,  DIFv1_CON_TEN_SHIFT,    NULL,                       0},
    {"RE",      DIFv1_CON_RE,   DIFv1_CON_RE_SHIFT,     NULL,                       0},
    {"REN",     DIFv1_CON_REN,  DIFv1_CON_REN_SHIFT,    NULL,                       0},
    {"PE",      DIFv1_CON_PE,   DIFv1_CON_PE_SHIFT,     NULL,                       0},
    {"PEN",     DIFv1_CON_PEN,  DIFv1_CON_PEN_SHIFT,    NULL,                       0},
    {"BE",      DIFv1_CON_BE,   DIFv1_CON_BE_SHIFT,     NULL,                       0},
    {"BEN",     DIFv1_CON_BEN,  DIFv1_CON_BEN_SHIFT,    NULL,                       0},
    {"AREN",    DIFv1_CON_AREN, DIFv1_CON_AREN_SHIFT,   NULL,                       0},
    {"BSY",     DIFv1_CON_BSY,  DIFv1_CON_BSY_SHIFT,    NULL,                       0},
    {"LOCK",    DIFv1_CON_LOCK, DIFv1_CON_LOCK_SHIFT,   NULL,                       0},
    {"MS",      DIFv1_CON_MS,   DIFv1_CON_MS_SHIFT,     difv1_difv1_con_ms_values,  ARRAY_SIZE(difv1_difv1_con_ms_values)},
    {"EN",      DIFv1_CON_EN,   DIFv1_CON_EN_SHIFT,     NULL,                       0},
    {"BC",      DIFv1_CON_BC,   DIFv1_CON_BC_SHIFT,     NULL,                       0},
    {"BM",      DIFv1_CON_BM,   DIFv1_CON_BM_SHIFT,     difv1_difv1_con_bm_values,  ARRAY_SIZE(difv1_difv1_con_bm_values)},
};

static const DebugRegField difv1_br_fields[] = {
    {"BR_VALUE",    DIFv1_BR_BR_VALUE,  DIFv1_BR_BR_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_tb_fields[] = {
    {"TB_VALUE",    DIFv1_TB_TB_VALUE,  DIFv1_TB_TB_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_rb_fields[] = {
    {"RB_VALUE",    DIFv1_RB_RB_VALUE,  DIFv1_RB_RB_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_rxfcon_fields[] = {
    {"RXFEN",   DIFv1_RXFCON_RXFEN,     DIFv1_RXFCON_RXFEN_SHIFT,   NULL,   0},
    {"RXFLU",   DIFv1_RXFCON_RXFLU,     DIFv1_RXFCON_RXFLU_SHIFT,   NULL,   0},
    {"RXTMEN",  DIFv1_RXFCON_RXTMEN,    DIFv1_RXFCON_RXTMEN_SHIFT,  NULL,   0},
    {"RXFITL",  DIFv1_RXFCON_RXFITL,    DIFv1_RXFCON_RXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField difv1_txfcon_fields[] = {
    {"TXFEN",   DIFv1_TXFCON_TXFEN,     DIFv1_TXFCON_TXFEN_SHIFT,   NULL,   0},
    {"TXFLU",   DIFv1_TXFCON_TXFLU,     DIFv1_TXFCON_TXFLU_SHIFT,   NULL,   0},
    {"TXTMEN",  DIFv1_TXFCON_TXTMEN,    DIFv1_TXFCON_TXTMEN_SHIFT,  NULL,   0},
    {"TXFITL",  DIFv1_TXFCON_TXFITL,    DIFv1_TXFCON_TXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField difv1_fstat_fields[] = {
    {"RXFFL",   DIFv1_FSTAT_RXFFL,  DIFv1_FSTAT_RXFFL_SHIFT,    NULL,   0},
    {"TXFFL",   DIFv1_FSTAT_TXFFL,  DIFv1_FSTAT_TXFFL_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_whbcon_fields[] = {
    {"CLRTE",   DIFv1_WHBCON_CLRTE, DIFv1_WHBCON_CLRTE_SHIFT,   NULL,   0},
    {"CLRRE",   DIFv1_WHBCON_CLRRE, DIFv1_WHBCON_CLRRE_SHIFT,   NULL,   0},
    {"CLRPE",   DIFv1_WHBCON_CLRPE, DIFv1_WHBCON_CLRPE_SHIFT,   NULL,   0},
    {"CLRBE",   DIFv1_WHBCON_CLRBE, DIFv1_WHBCON_CLRBE_SHIFT,   NULL,   0},
    {"SETTE",   DIFv1_WHBCON_SETTE, DIFv1_WHBCON_SETTE_SHIFT,   NULL,   0},
    {"SETRE",   DIFv1_WHBCON_SETRE, DIFv1_WHBCON_SETRE_SHIFT,   NULL,   0},
    {"SETPE",   DIFv1_WHBCON_SETPE, DIFv1_WHBCON_SETPE_SHIFT,   NULL,   0},
    {"SETBE",   DIFv1_WHBCON_SETBE, DIFv1_WHBCON_SETBE_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_imsc_fields[] = {
    {"TX",  DIFv1_IMSC_TX,  DIFv1_IMSC_TX_SHIFT,    NULL,   0},
    {"RX",  DIFv1_IMSC_RX,  DIFv1_IMSC_RX_SHIFT,    NULL,   0},
    {"ERR", DIFv1_IMSC_ERR, DIFv1_IMSC_ERR_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_ris_fields[] = {
    {"TX",  DIFv1_RIS_TX,   DIFv1_RIS_TX_SHIFT,     NULL,   0},
    {"RX",  DIFv1_RIS_RX,   DIFv1_RIS_RX_SHIFT,     NULL,   0},
    {"ERR", DIFv1_RIS_ERR,  DIFv1_RIS_ERR_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_mis_fields[] = {
    {"TX",  DIFv1_MIS_TX,   DIFv1_MIS_TX_SHIFT,     NULL,   0},
    {"RX",  DIFv1_MIS_RX,   DIFv1_MIS_RX_SHIFT,     NULL,   0},
    {"ERR", DIFv1_MIS_ERR,  DIFv1_MIS_ERR_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_icr_fields[] = {
    {"TX",  DIFv1_ICR_TX,   DIFv1_ICR_TX_SHIFT,     NULL,   0},
    {"RX",  DIFv1_ICR_RX,   DIFv1_ICR_RX_SHIFT,     NULL,   0},
    {"ERR", DIFv1_ICR_ERR,  DIFv1_ICR_ERR_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_isr_fields[] = {
    {"TX",  DIFv1_ISR_TX,   DIFv1_ISR_TX_SHIFT,     NULL,   0},
    {"RX",  DIFv1_ISR_RX,   DIFv1_ISR_RX_SHIFT,     NULL,   0},
    {"ERR", DIFv1_ISR_ERR,  DIFv1_ISR_ERR_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_dmae_fields[] = {
    {"TX",  DIFv1_DMAE_TX,  DIFv1_DMAE_TX_SHIFT,    NULL,   0},
    {"RX",  DIFv1_DMAE_RX,  DIFv1_DMAE_RX_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_lcd_unk64_fields[] = {
    {"VALUE0",  DIFv1_LCD_UNK64_VALUE0, DIFv1_LCD_UNK64_VALUE0_SHIFT,   NULL,   0},
    {"VALUE1",  DIFv1_LCD_UNK64_VALUE1, DIFv1_LCD_UNK64_VALUE1_SHIFT,   NULL,   0},
    {"VALUE2",  DIFv1_LCD_UNK64_VALUE2, DIFv1_LCD_UNK64_VALUE2_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_lcd_unk68_fields[] = {
    {"VALUE0",  DIFv1_LCD_UNK68_VALUE0, DIFv1_LCD_UNK68_VALUE0_SHIFT,   NULL,   0},
    {"VALUE1",  DIFv1_LCD_UNK68_VALUE1, DIFv1_LCD_UNK68_VALUE1_SHIFT,   NULL,   0},
    {"VALUE2",  DIFv1_LCD_UNK68_VALUE2, DIFv1_LCD_UNK68_VALUE2_SHIFT,   NULL,   0},
    {"VALUE3",  DIFv1_LCD_UNK68_VALUE3, DIFv1_LCD_UNK68_VALUE3_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_pbccon_fields[] = {
    {"PBBCONV_MODE",    DIFv1_PBCCON_PBBCONV_MODE,  DIFv1_PBCCON_PBBCONV_MODE_SHIFT,    NULL,   0},
    {"UNK8",            DIFv1_PBCCON_UNK8,          DIFv1_PBCCON_UNK8_SHIFT,            NULL,   0},
    {"UNK9",            DIFv1_PBCCON_UNK9,          DIFv1_PBCCON_UNK9_SHIFT,            NULL,   0},
};

static const DebugRegField difv1_bmreg0_fields[] = {
    {"MUX0",    DIFv1_BMREG0_MUX0,  DIFv1_BMREG0_MUX0_SHIFT,    NULL,   0},
    {"MUX1",    DIFv1_BMREG0_MUX1,  DIFv1_BMREG0_MUX1_SHIFT,    NULL,   0},
    {"MUX2",    DIFv1_BMREG0_MUX2,  DIFv1_BMREG0_MUX2_SHIFT,    NULL,   0},
    {"MUX3",    DIFv1_BMREG0_MUX3,  DIFv1_BMREG0_MUX3_SHIFT,    NULL,   0},
    {"MUX4",    DIFv1_BMREG0_MUX4,  DIFv1_BMREG0_MUX4_SHIFT,    NULL,   0},
    {"MUX5",    DIFv1_BMREG0_MUX5,  DIFv1_BMREG0_MUX5_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_bmreg1_fields[] = {
    {"MUX6",    DIFv1_BMREG1_MUX6,  DIFv1_BMREG1_MUX6_SHIFT,    NULL,   0},
    {"MUX7",    DIFv1_BMREG1_MUX7,  DIFv1_BMREG1_MUX7_SHIFT,    NULL,   0},
    {"MUX8",    DIFv1_BMREG1_MUX8,  DIFv1_BMREG1_MUX8_SHIFT,    NULL,   0},
    {"MUX9",    DIFv1_BMREG1_MUX9,  DIFv1_BMREG1_MUX9_SHIFT,    NULL,   0},
    {"MUX10",   DIFv1_BMREG1_MUX10, DIFv1_BMREG1_MUX10_SHIFT,   NULL,   0},
    {"MUX11",   DIFv1_BMREG1_MUX11, DIFv1_BMREG1_MUX11_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_bmreg2_fields[] = {
    {"MUX12",   DIFv1_BMREG2_MUX12, DIFv1_BMREG2_MUX12_SHIFT,   NULL,   0},
    {"MUX13",   DIFv1_BMREG2_MUX13, DIFv1_BMREG2_MUX13_SHIFT,   NULL,   0},
    {"MUX14",   DIFv1_BMREG2_MUX14, DIFv1_BMREG2_MUX14_SHIFT,   NULL,   0},
    {"MUX15",   DIFv1_BMREG2_MUX15, DIFv1_BMREG2_MUX15_SHIFT,   NULL,   0},
    {"MUX16",   DIFv1_BMREG2_MUX16, DIFv1_BMREG2_MUX16_SHIFT,   NULL,   0},
    {"MUX17",   DIFv1_BMREG2_MUX17, DIFv1_BMREG2_MUX17_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_bmreg3_fields[] = {
    {"MUX18",   DIFv1_BMREG3_MUX18, DIFv1_BMREG3_MUX18_SHIFT,   NULL,   0},
    {"MUX19",   DIFv1_BMREG3_MUX19, DIFv1_BMREG3_MUX19_SHIFT,   NULL,   0},
    {"MUX20",   DIFv1_BMREG3_MUX20, DIFv1_BMREG3_MUX20_SHIFT,   NULL,   0},
    {"MUX21",   DIFv1_BMREG3_MUX21, DIFv1_BMREG3_MUX21_SHIFT,   NULL,   0},
    {"MUX22",   DIFv1_BMREG3_MUX22, DIFv1_BMREG3_MUX22_SHIFT,   NULL,   0},
    {"MUX23",   DIFv1_BMREG3_MUX23, DIFv1_BMREG3_MUX23_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_bmreg4_fields[] = {
    {"MUX24",   DIFv1_BMREG4_MUX24, DIFv1_BMREG4_MUX24_SHIFT,   NULL,   0},
    {"MUX25",   DIFv1_BMREG4_MUX25, DIFv1_BMREG4_MUX25_SHIFT,   NULL,   0},
    {"MUX26",   DIFv1_BMREG4_MUX26, DIFv1_BMREG4_MUX26_SHIFT,   NULL,   0},
    {"MUX27",   DIFv1_BMREG4_MUX27, DIFv1_BMREG4_MUX27_SHIFT,   NULL,   0},
    {"MUX28",   DIFv1_BMREG4_MUX28, DIFv1_BMREG4_MUX28_SHIFT,   NULL,   0},
    {"MUX29",   DIFv1_BMREG4_MUX29, DIFv1_BMREG4_MUX29_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_bmreg5_fields[] = {
    {"MUX30",   DIFv1_BMREG5_MUX30, DIFv1_BMREG5_MUX30_SHIFT,   NULL,   0},
    {"MUX31",   DIFv1_BMREG5_MUX31, DIFv1_BMREG5_MUX31_SHIFT,   NULL,   0},
};

static const DebugRegField difv1_bcreg_fields[] = {
    {"B0",  DIFv1_BCREG_B0,     DIFv1_BCREG_B0_SHIFT,   NULL,   0},
    {"B1",  DIFv1_BCREG_B1,     DIFv1_BCREG_B1_SHIFT,   NULL,   0},
    {"B2",  DIFv1_BCREG_B2,     DIFv1_BCREG_B2_SHIFT,   NULL,   0},
    {"B3",  DIFv1_BCREG_B3,     DIFv1_BCREG_B3_SHIFT,   NULL,   0},
    {"B4",  DIFv1_BCREG_B4,     DIFv1_BCREG_B4_SHIFT,   NULL,   0},
    {"B5",  DIFv1_BCREG_B5,     DIFv1_BCREG_B5_SHIFT,   NULL,   0},
    {"B6",  DIFv1_BCREG_B6,     DIFv1_BCREG_B6_SHIFT,   NULL,   0},
    {"B7",  DIFv1_BCREG_B7,     DIFv1_BCREG_B7_SHIFT,   NULL,   0},
    {"B8",  DIFv1_BCREG_B8,     DIFv1_BCREG_B8_SHIFT,   NULL,   0},
    {"B9",  DIFv1_BCREG_B9,     DIFv1_BCREG_B9_SHIFT,   NULL,   0},
    {"B10", DIFv1_BCREG_B10,    DIFv1_BCREG_B10_SHIFT,  NULL,   0},
    {"B11", DIFv1_BCREG_B11,    DIFv1_BCREG_B11_SHIFT,  NULL,   0},
    {"B12", DIFv1_BCREG_B12,    DIFv1_BCREG_B12_SHIFT,  NULL,   0},
    {"B13", DIFv1_BCREG_B13,    DIFv1_BCREG_B13_SHIFT,  NULL,   0},
    {"B14", DIFv1_BCREG_B14,    DIFv1_BCREG_B14_SHIFT,  NULL,   0},
    {"B15", DIFv1_BCREG_B15,    DIFv1_BCREG_B15_SHIFT,  NULL,   0},
    {"B16", DIFv1_BCREG_B16,    DIFv1_BCREG_B16_SHIFT,  NULL,   0},
    {"B17", DIFv1_BCREG_B17,    DIFv1_BCREG_B17_SHIFT,  NULL,   0},
    {"B18", DIFv1_BCREG_B18,    DIFv1_BCREG_B18_SHIFT,  NULL,   0},
    {"B19", DIFv1_BCREG_B19,    DIFv1_BCREG_B19_SHIFT,  NULL,   0},
    {"B20", DIFv1_BCREG_B20,    DIFv1_BCREG_B20_SHIFT,  NULL,   0},
    {"B21", DIFv1_BCREG_B21,    DIFv1_BCREG_B21_SHIFT,  NULL,   0},
    {"B22", DIFv1_BCREG_B22,    DIFv1_BCREG_B22_SHIFT,  NULL,   0},
    {"B23", DIFv1_BCREG_B23,    DIFv1_BCREG_B23_SHIFT,  NULL,   0},
    {"B24", DIFv1_BCREG_B24,    DIFv1_BCREG_B24_SHIFT,  NULL,   0},
    {"B25", DIFv1_BCREG_B25,    DIFv1_BCREG_B25_SHIFT,  NULL,   0},
    {"B26", DIFv1_BCREG_B26,    DIFv1_BCREG_B26_SHIFT,  NULL,   0},
    {"B27", DIFv1_BCREG_B27,    DIFv1_BCREG_B27_SHIFT,  NULL,   0},
    {"B28", DIFv1_BCREG_B28,    DIFv1_BCREG_B28_SHIFT,  NULL,   0},
    {"B29", DIFv1_BCREG_B29,    DIFv1_BCREG_B29_SHIFT,  NULL,   0},
    {"B30", DIFv1_BCREG_B30,    DIFv1_BCREG_B30_SHIFT,  NULL,   0},
    {"B31", DIFv1_BCREG_B31,    DIFv1_BCREG_B31_SHIFT,  NULL,   0},
};

static const DebugRegField difv1_bcsel0_fields[] = {
    {"B0",  DIFv1_BCSEL0_B0,    DIFv1_BCSEL0_B0_SHIFT,  NULL,   0},
    {"B1",  DIFv1_BCSEL0_B1,    DIFv1_BCSEL0_B1_SHIFT,  NULL,   0},
    {"B2",  DIFv1_BCSEL0_B2,    DIFv1_BCSEL0_B2_SHIFT,  NULL,   0},
    {"B3",  DIFv1_BCSEL0_B3,    DIFv1_BCSEL0_B3_SHIFT,  NULL,   0},
    {"B4",  DIFv1_BCSEL0_B4,    DIFv1_BCSEL0_B4_SHIFT,  NULL,   0},
    {"B5",  DIFv1_BCSEL0_B5,    DIFv1_BCSEL0_B5_SHIFT,  NULL,   0},
    {"B6",  DIFv1_BCSEL0_B6,    DIFv1_BCSEL0_B6_SHIFT,  NULL,   0},
    {"B7",  DIFv1_BCSEL0_B7,    DIFv1_BCSEL0_B7_SHIFT,  NULL,   0},
    {"B8",  DIFv1_BCSEL0_B8,    DIFv1_BCSEL0_B8_SHIFT,  NULL,   0},
    {"B9",  DIFv1_BCSEL0_B9,    DIFv1_BCSEL0_B9_SHIFT,  NULL,   0},
    {"B10", DIFv1_BCSEL0_B10,   DIFv1_BCSEL0_B10_SHIFT, NULL,   0},
    {"B11", DIFv1_BCSEL0_B11,   DIFv1_BCSEL0_B11_SHIFT, NULL,   0},
    {"B12", DIFv1_BCSEL0_B12,   DIFv1_BCSEL0_B12_SHIFT, NULL,   0},
    {"B13", DIFv1_BCSEL0_B13,   DIFv1_BCSEL0_B13_SHIFT, NULL,   0},
    {"B14", DIFv1_BCSEL0_B14,   DIFv1_BCSEL0_B14_SHIFT, NULL,   0},
    {"B15", DIFv1_BCSEL0_B15,   DIFv1_BCSEL0_B15_SHIFT, NULL,   0},
};

static const DebugRegField difv1_bcsel1_fields[] = {
    {"B16", DIFv1_BCSEL1_B16,   DIFv1_BCSEL1_B16_SHIFT, NULL,   0},
    {"B17", DIFv1_BCSEL1_B17,   DIFv1_BCSEL1_B17_SHIFT, NULL,   0},
    {"B18", DIFv1_BCSEL1_B18,   DIFv1_BCSEL1_B18_SHIFT, NULL,   0},
    {"B19", DIFv1_BCSEL1_B19,   DIFv1_BCSEL1_B19_SHIFT, NULL,   0},
    {"B20", DIFv1_BCSEL1_B20,   DIFv1_BCSEL1_B20_SHIFT, NULL,   0},
    {"B21", DIFv1_BCSEL1_B21,   DIFv1_BCSEL1_B21_SHIFT, NULL,   0},
    {"B22", DIFv1_BCSEL1_B22,   DIFv1_BCSEL1_B22_SHIFT, NULL,   0},
    {"B23", DIFv1_BCSEL1_B23,   DIFv1_BCSEL1_B23_SHIFT, NULL,   0},
    {"B24", DIFv1_BCSEL1_B24,   DIFv1_BCSEL1_B24_SHIFT, NULL,   0},
    {"B25", DIFv1_BCSEL1_B25,   DIFv1_BCSEL1_B25_SHIFT, NULL,   0},
    {"B26", DIFv1_BCSEL1_B26,   DIFv1_BCSEL1_B26_SHIFT, NULL,   0},
    {"B27", DIFv1_BCSEL1_B27,   DIFv1_BCSEL1_B27_SHIFT, NULL,   0},
    {"B28", DIFv1_BCSEL1_B28,   DIFv1_BCSEL1_B28_SHIFT, NULL,   0},
    {"B29", DIFv1_BCSEL1_B29,   DIFv1_BCSEL1_B29_SHIFT, NULL,   0},
    {"B30", DIFv1_BCSEL1_B30,   DIFv1_BCSEL1_B30_SHIFT, NULL,   0},
    {"B31", DIFv1_BCSEL1_B31,   DIFv1_BCSEL1_B31_SHIFT, NULL,   0},
};

static const DebugRegField difv1_sync_config_fields[] = {
    {"SYNCEN",  DIFv1_SYNC_CONFIG_SYNCEN,   DIFv1_SYNC_CONFIG_SYNCEN_SHIFT,     NULL,   0},
    {"HDPOL",   DIFv1_SYNC_CONFIG_HDPOL,    DIFv1_SYNC_CONFIG_HDPOL_SHIFT,      NULL,   0},
    {"VDPOL",   DIFv1_SYNC_CONFIG_VDPOL,    DIFv1_SYNC_CONFIG_VDPOL_SHIFT,      NULL,   0},
    {"SYNCCD",  DIFv1_SYNC_CONFIG_SYNCCD,   DIFv1_SYNC_CONFIG_SYNCCD_SHIFT,     NULL,   0},
    {"SYNCCS1", DIFv1_SYNC_CONFIG_SYNCCS1,  DIFv1_SYNC_CONFIG_SYNCCS1_SHIFT,    NULL,   0},
    {"SYNCCS2", DIFv1_SYNC_CONFIG_SYNCCS2,  DIFv1_SYNC_CONFIG_SYNCCS2_SHIFT,    NULL,   0},
    {"SYNCCS3", DIFv1_SYNC_CONFIG_SYNCCS3,  DIFv1_SYNC_CONFIG_SYNCCS3_SHIFT,    NULL,   0},
};

static const DebugRegField difv1_lcd_unk9c_fields[] = {
    {"BIT0",    DIFv1_LCD_UNK9C_BIT0,   DIFv1_LCD_UNK9C_BIT0_SHIFT, NULL,   0},
    {"BIT1",    DIFv1_LCD_UNK9C_BIT1,   DIFv1_LCD_UNK9C_BIT1_SHIFT, NULL,   0},
    {"BIT2",    DIFv1_LCD_UNK9C_BIT2,   DIFv1_LCD_UNK9C_BIT2_SHIFT, NULL,   0},
};

static const DebugRegField difv1_sync_count_fields[] = {
    {"HDSTART",     DIFv1_SYNC_COUNT_HDSTART,   DIFv1_SYNC_COUNT_HDSTART_SHIFT,     NULL,   0},
    {"NUMBYTES",    DIFv1_SYNC_COUNT_NUMBYTES,  DIFv1_SYNC_COUNT_NUMBYTES_SHIFT,    NULL,   0},
    {"NUMROWS",     DIFv1_SYNC_COUNT_NUMROWS,   DIFv1_SYNC_COUNT_NUMROWS_SHIFT,     NULL,   0},
};

static const DebugReg difv1_regs[] = {
    {"CLC",         DIFv1_CLC,          difv1_clc_fields,           ARRAY_SIZE(difv1_clc_fields)},
    {"PISEL",       DIFv1_PISEL,        difv1_pisel_fields,         ARRAY_SIZE(difv1_pisel_fields)},
    {"ID",          DIFv1_ID,           difv1_id_fields,            ARRAY_SIZE(difv1_id_fields)},
    {"CON",         DIFv1_CON,          difv1_con_fields,           ARRAY_SIZE(difv1_con_fields)},
    {"BR",          DIFv1_BR,           difv1_br_fields,            ARRAY_SIZE(difv1_br_fields)},
    {"TB",          DIFv1_TB,           difv1_tb_fields,            ARRAY_SIZE(difv1_tb_fields)},
    {"RB",          DIFv1_RB,           difv1_rb_fields,            ARRAY_SIZE(difv1_rb_fields)},
    {"RXFCON",      DIFv1_RXFCON,       difv1_rxfcon_fields,        ARRAY_SIZE(difv1_rxfcon_fields)},
    {"TXFCON",      DIFv1_TXFCON,       difv1_txfcon_fields,        ARRAY_SIZE(difv1_txfcon_fields)},
    {"FSTAT",       DIFv1_FSTAT,        difv1_fstat_fields,         ARRAY_SIZE(difv1_fstat_fields)},
    {"WHBCON",      DIFv1_WHBCON,       difv1_whbcon_fields,        ARRAY_SIZE(difv1_whbcon_fields)},
    {"UNK1",        DIFv1_UNK1,         NULL,                       0},
    {"IMSC",        DIFv1_IMSC,         difv1_imsc_fields,          ARRAY_SIZE(difv1_imsc_fields)},
    {"RIS",         DIFv1_RIS,          difv1_ris_fields,           ARRAY_SIZE(difv1_ris_fields)},
    {"MIS",         DIFv1_MIS,          difv1_mis_fields,           ARRAY_SIZE(difv1_mis_fields)},
    {"ICR",         DIFv1_ICR,          difv1_icr_fields,           ARRAY_SIZE(difv1_icr_fields)},
    {"ISR",         DIFv1_ISR,          difv1_isr_fields,           ARRAY_SIZE(difv1_isr_fields)},
    {"DMAE",        DIFv1_DMAE,         difv1_dmae_fields,          ARRAY_SIZE(difv1_dmae_fields)},
    {"UNK2",        DIFv1_UNK2,         NULL,                       0},
    {"LCD_UNK64",   DIFv1_LCD_UNK64,    difv1_lcd_unk64_fields,     ARRAY_SIZE(difv1_lcd_unk64_fields)},
    {"LCD_UNK68",   DIFv1_LCD_UNK68,    difv1_lcd_unk68_fields,     ARRAY_SIZE(difv1_lcd_unk68_fields)},
    {"PBCCON",      DIFv1_PBCCON,       difv1_pbccon_fields,        ARRAY_SIZE(difv1_pbccon_fields)},
    {"BMREG0",      DIFv1_BMREG0,       difv1_bmreg0_fields,        ARRAY_SIZE(difv1_bmreg0_fields)},
    {"BMREG1",      DIFv1_BMREG1,       difv1_bmreg1_fields,        ARRAY_SIZE(difv1_bmreg1_fields)},
    {"BMREG2",      DIFv1_BMREG2,       difv1_bmreg2_fields,        ARRAY_SIZE(difv1_bmreg2_fields)},
    {"BMREG3",      DIFv1_BMREG3,       difv1_bmreg3_fields,        ARRAY_SIZE(difv1_bmreg3_fields)},
    {"BMREG4",      DIFv1_BMREG4,       difv1_bmreg4_fields,        ARRAY_SIZE(difv1_bmreg4_fields)},
    {"BMREG5",      DIFv1_BMREG5,       difv1_bmreg5_fields,        ARRAY_SIZE(difv1_bmreg5_fields)},
    {"BCREG",       DIFv1_BCREG,        difv1_bcreg_fields,         ARRAY_SIZE(difv1_bcreg_fields)},
    {"BCSEL0",      DIFv1_BCSEL0,       difv1_bcsel0_fields,        ARRAY_SIZE(difv1_bcsel0_fields)},
    {"BCSEL1",      DIFv1_BCSEL1,       difv1_bcsel1_fields,        ARRAY_SIZE(difv1_bcsel1_fields)},
    {"SYNC_CONFIG", DIFv1_SYNC_CONFIG,  difv1_sync_config_fields,   ARRAY_SIZE(difv1_sync_config_fields)},
    {"LCD_UNK9C",   DIFv1_LCD_UNK9C,    difv1_lcd_unk9c_fields,     ARRAY_SIZE(difv1_lcd_unk9c_fields)},
    {"SYNC_COUNT",  DIFv1_SYNC_COUNT,   difv1_sync_count_fields,    ARRAY_SIZE(difv1_sync_count_fields)},
};

const DebugRegs ifx_difv1_debug_regs = {
    .regs = difv1_regs,
    .count = ARRAY_SIZE(difv1_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
