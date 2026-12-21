#include "qemu/osdep.h"
#include "regs-v2.h"

static const DebugRegField difv2_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField difv2_runctrl_fields[] = {
    {"RUN", DIFv2_RUNCTRL_RUN,  DIFv2_RUNCTRL_RUN_SHIFT,    NULL,   0},
};

static const DebugRegValue difv2_difv2_con_hb_values[] = {
    {"LSB", DIFv2_CON_HB_LSB},
    {"MSB", DIFv2_CON_HB_MSB},
};

static const DebugRegValue difv2_difv2_con_ph_values[] = {
    {"0",   DIFv2_CON_PH_0},
    {"1",   DIFv2_CON_PH_1},
};

static const DebugRegValue difv2_difv2_con_po_values[] = {
    {"0",   DIFv2_CON_PO_0},
    {"1",   DIFv2_CON_PO_1},
};

static const DebugRegValue difv2_difv2_con_bm_values[] = {
    {"1",   DIFv2_CON_BM_1},
    {"2",   DIFv2_CON_BM_2},
    {"3",   DIFv2_CON_BM_3},
    {"4",   DIFv2_CON_BM_4},
    {"5",   DIFv2_CON_BM_5},
    {"6",   DIFv2_CON_BM_6},
    {"7",   DIFv2_CON_BM_7},
    {"8",   DIFv2_CON_BM_8},
    {"9",   DIFv2_CON_BM_9},
    {"10",  DIFv2_CON_BM_10},
    {"11",  DIFv2_CON_BM_11},
    {"12",  DIFv2_CON_BM_12},
    {"13",  DIFv2_CON_BM_13},
    {"14",  DIFv2_CON_BM_14},
    {"15",  DIFv2_CON_BM_15},
    {"16",  DIFv2_CON_BM_16},
};

static const DebugRegField difv2_con_fields[] = {
    {"TRI", DIFv2_CON_TRI,  DIFv2_CON_TRI_SHIFT,    NULL,                       0},
    {"HB",  DIFv2_CON_HB,   DIFv2_CON_HB_SHIFT,     difv2_difv2_con_hb_values,  ARRAY_SIZE(difv2_difv2_con_hb_values)},
    {"PH",  DIFv2_CON_PH,   DIFv2_CON_PH_SHIFT,     difv2_difv2_con_ph_values,  ARRAY_SIZE(difv2_difv2_con_ph_values)},
    {"PO",  DIFv2_CON_PO,   DIFv2_CON_PO_SHIFT,     difv2_difv2_con_po_values,  ARRAY_SIZE(difv2_difv2_con_po_values)},
    {"LB",  DIFv2_CON_LB,   DIFv2_CON_LB_SHIFT,     NULL,                       0},
    {"BM",  DIFv2_CON_BM,   DIFv2_CON_BM_SHIFT,     difv2_difv2_con_bm_values,  ARRAY_SIZE(difv2_difv2_con_bm_values)},
};

static const DebugRegValue difv2_difv2_perreg_difpermode_values[] = {
    {"SERIAL",      DIFv2_PERREG_DIFPERMODE_SERIAL},
    {"PARALLEL",    DIFv2_PERREG_DIFPERMODE_PARALLEL},
};

static const DebugRegField difv2_perreg_fields[] = {
    {"DIFPERMODE",  DIFv2_PERREG_DIFPERMODE,    DIFv2_PERREG_DIFPERMODE_SHIFT,  difv2_difv2_perreg_difpermode_values,   ARRAY_SIZE(difv2_difv2_perreg_difpermode_values)},
    {"INBAND",      DIFv2_PERREG_INBAND,        DIFv2_PERREG_INBAND_SHIFT,      NULL,                                   0},
    {"CS1POL",      DIFv2_PERREG_CS1POL,        DIFv2_PERREG_CS1POL_SHIFT,      NULL,                                   0},
    {"CS2POL",      DIFv2_PERREG_CS2POL,        DIFv2_PERREG_CS2POL_SHIFT,      NULL,                                   0},
    {"RDPOL",       DIFv2_PERREG_RDPOL,         DIFv2_PERREG_RDPOL_SHIFT,       NULL,                                   0},
    {"WRPOL",       DIFv2_PERREG_WRPOL,         DIFv2_PERREG_WRPOL_SHIFT,       NULL,                                   0},
    {"CDPOL",       DIFv2_PERREG_CDPOL,         DIFv2_PERREG_CDPOL_SHIFT,       NULL,                                   0},
    {"CS3POL",      DIFv2_PERREG_CS3POL,        DIFv2_PERREG_CS3POL_SHIFT,      NULL,                                   0},
};

static const DebugRegValue difv2_difv2_csreg_bsconf_values[] = {
    {"OFF",     DIFv2_CSREG_BSCONF_OFF},
    {"1x8BIT",  DIFv2_CSREG_BSCONF_1x8BIT},
    {"1x9BIT",  DIFv2_CSREG_BSCONF_1x9BIT},
    {"2x8BIT",  DIFv2_CSREG_BSCONF_2x8BIT},
    {"2x9BIT",  DIFv2_CSREG_BSCONF_2x9BIT},
    {"3x8BIT",  DIFv2_CSREG_BSCONF_3x8BIT},
    {"3x9BIT",  DIFv2_CSREG_BSCONF_3x9BIT},
    {"4x8BIT",  DIFv2_CSREG_BSCONF_4x8BIT},
};

static const DebugRegField difv2_csreg_fields[] = {
    {"CD",      DIFv2_CSREG_CD,     DIFv2_CSREG_CD_SHIFT,       NULL,                               0},
    {"CS1",     DIFv2_CSREG_CS1,    DIFv2_CSREG_CS1_SHIFT,      NULL,                               0},
    {"CS2",     DIFv2_CSREG_CS2,    DIFv2_CSREG_CS2_SHIFT,      NULL,                               0},
    {"CS3",     DIFv2_CSREG_CS3,    DIFv2_CSREG_CS3_SHIFT,      NULL,                               0},
    {"BSCONF",  DIFv2_CSREG_BSCONF, DIFv2_CSREG_BSCONF_SHIFT,   difv2_difv2_csreg_bsconf_values,    ARRAY_SIZE(difv2_difv2_csreg_bsconf_values)},
    {"GRACMD",  DIFv2_CSREG_GRACMD, DIFv2_CSREG_GRACMD_SHIFT,   NULL,                               0},
};

static const DebugRegField difv2_lcdtim1_fields[] = {
    {"ADDRDELAY",   DIFv2_LCDTIM1_ADDRDELAY,    DIFv2_LCDTIM1_ADDRDELAY_SHIFT,      NULL,   0},
    {"ACCESSCYCLE", DIFv2_LCDTIM1_ACCESSCYCLE,  DIFv2_LCDTIM1_ACCESSCYCLE_SHIFT,    NULL,   0},
    {"DATADELAY",   DIFv2_LCDTIM1_DATADELAY,    DIFv2_LCDTIM1_DATADELAY_SHIFT,      NULL,   0},
};

static const DebugRegField difv2_lcdtim2_fields[] = {
    {"CSACT",       DIFv2_LCDTIM2_CSACT,        DIFv2_LCDTIM2_CSACT_SHIFT,      NULL,   0},
    {"CSDEACT",     DIFv2_LCDTIM2_CSDEACT,      DIFv2_LCDTIM2_CSDEACT_SHIFT,    NULL,   0},
    {"WRRDACT",     DIFv2_LCDTIM2_WRRDACT,      DIFv2_LCDTIM2_WRRDACT_SHIFT,    NULL,   0},
    {"WRRDDEACT",   DIFv2_LCDTIM2_WRRDDEACT,    DIFv2_LCDTIM2_WRRDDEACT_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_startlcdrd_fields[] = {
    {"STARTREAD",   DIFv2_STARTLCDRD_STARTREAD, DIFv2_STARTLCDRD_STARTREAD_SHIFT,   NULL,   0},
    {"READBYTES",   DIFv2_STARTLCDRD_READBYTES, DIFv2_STARTLCDRD_READBYTES_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_stat_fields[] = {
    {"BSY",     DIFv2_STAT_BSY,     DIFv2_STAT_BSY_SHIFT,       NULL,   0},
    {"GRABSY",  DIFv2_STAT_GRABSY,  DIFv2_STAT_GRABSY_SHIFT,    NULL,   0},
    {"DSIFULL", DIFv2_STAT_DSIFULL, DIFv2_STAT_DSIFULL_SHIFT,   NULL,   0},
    {"DSIDIR",  DIFv2_STAT_DSIDIR,  DIFv2_STAT_DSIDIR_SHIFT,    NULL,   0},
    {"DSILOCK", DIFv2_STAT_DSILOCK, DIFv2_STAT_DSILOCK_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_coeff_reg1_fields[] = {
    {"COEFF0",  DIFv2_COEFF_REG1_COEFF0,    DIFv2_COEFF_REG1_COEFF0_SHIFT,  NULL,   0},
    {"COEFF1",  DIFv2_COEFF_REG1_COEFF1,    DIFv2_COEFF_REG1_COEFF1_SHIFT,  NULL,   0},
    {"COEFF2",  DIFv2_COEFF_REG1_COEFF2,    DIFv2_COEFF_REG1_COEFF2_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_coeff_reg2_fields[] = {
    {"COEFF3",  DIFv2_COEFF_REG2_COEFF3,    DIFv2_COEFF_REG2_COEFF3_SHIFT,  NULL,   0},
    {"COEFF4",  DIFv2_COEFF_REG2_COEFF4,    DIFv2_COEFF_REG2_COEFF4_SHIFT,  NULL,   0},
    {"COEFF5",  DIFv2_COEFF_REG2_COEFF5,    DIFv2_COEFF_REG2_COEFF5_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_coeff_reg3_fields[] = {
    {"COEFF6",  DIFv2_COEFF_REG3_COEFF6,    DIFv2_COEFF_REG3_COEFF6_SHIFT,  NULL,   0},
    {"COEFF7",  DIFv2_COEFF_REG3_COEFF7,    DIFv2_COEFF_REG3_COEFF7_SHIFT,  NULL,   0},
    {"COEFF8",  DIFv2_COEFF_REG3_COEFF8,    DIFv2_COEFF_REG3_COEFF8_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_offset_fields[] = {
    {"OFF0",    DIFv2_OFFSET_OFF0,  DIFv2_OFFSET_OFF0_SHIFT,    NULL,   0},
    {"OFF1",    DIFv2_OFFSET_OFF1,  DIFv2_OFFSET_OFF1_SHIFT,    NULL,   0},
    {"OFF2",    DIFv2_OFFSET_OFF2,  DIFv2_OFFSET_OFF2_SHIFT,    NULL,   0},
};

static const DebugRegField difv2_pbccon_fields[] = {
    {"PBBCONV_MODE",    DIFv2_PBCCON_PBBCONV_MODE,  DIFv2_PBCCON_PBBCONV_MODE_SHIFT,    NULL,   0},
};

static const DebugRegField difv2_bmreg0_fields[] = {
    {"MUX0",    DIFv2_BMREG0_MUX0,  DIFv2_BMREG0_MUX0_SHIFT,    NULL,   0},
    {"MUX1",    DIFv2_BMREG0_MUX1,  DIFv2_BMREG0_MUX1_SHIFT,    NULL,   0},
    {"MUX2",    DIFv2_BMREG0_MUX2,  DIFv2_BMREG0_MUX2_SHIFT,    NULL,   0},
    {"MUX3",    DIFv2_BMREG0_MUX3,  DIFv2_BMREG0_MUX3_SHIFT,    NULL,   0},
    {"MUX4",    DIFv2_BMREG0_MUX4,  DIFv2_BMREG0_MUX4_SHIFT,    NULL,   0},
    {"MUX5",    DIFv2_BMREG0_MUX5,  DIFv2_BMREG0_MUX5_SHIFT,    NULL,   0},
};

static const DebugRegField difv2_bmreg1_fields[] = {
    {"MUX6",    DIFv2_BMREG1_MUX6,  DIFv2_BMREG1_MUX6_SHIFT,    NULL,   0},
    {"MUX7",    DIFv2_BMREG1_MUX7,  DIFv2_BMREG1_MUX7_SHIFT,    NULL,   0},
    {"MUX8",    DIFv2_BMREG1_MUX8,  DIFv2_BMREG1_MUX8_SHIFT,    NULL,   0},
    {"MUX9",    DIFv2_BMREG1_MUX9,  DIFv2_BMREG1_MUX9_SHIFT,    NULL,   0},
    {"MUX10",   DIFv2_BMREG1_MUX10, DIFv2_BMREG1_MUX10_SHIFT,   NULL,   0},
    {"MUX11",   DIFv2_BMREG1_MUX11, DIFv2_BMREG1_MUX11_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_bmreg2_fields[] = {
    {"MUX12",   DIFv2_BMREG2_MUX12, DIFv2_BMREG2_MUX12_SHIFT,   NULL,   0},
    {"MUX13",   DIFv2_BMREG2_MUX13, DIFv2_BMREG2_MUX13_SHIFT,   NULL,   0},
    {"MUX14",   DIFv2_BMREG2_MUX14, DIFv2_BMREG2_MUX14_SHIFT,   NULL,   0},
    {"MUX15",   DIFv2_BMREG2_MUX15, DIFv2_BMREG2_MUX15_SHIFT,   NULL,   0},
    {"MUX16",   DIFv2_BMREG2_MUX16, DIFv2_BMREG2_MUX16_SHIFT,   NULL,   0},
    {"MUX17",   DIFv2_BMREG2_MUX17, DIFv2_BMREG2_MUX17_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_bmreg3_fields[] = {
    {"MUX18",   DIFv2_BMREG3_MUX18, DIFv2_BMREG3_MUX18_SHIFT,   NULL,   0},
    {"MUX19",   DIFv2_BMREG3_MUX19, DIFv2_BMREG3_MUX19_SHIFT,   NULL,   0},
    {"MUX20",   DIFv2_BMREG3_MUX20, DIFv2_BMREG3_MUX20_SHIFT,   NULL,   0},
    {"MUX21",   DIFv2_BMREG3_MUX21, DIFv2_BMREG3_MUX21_SHIFT,   NULL,   0},
    {"MUX22",   DIFv2_BMREG3_MUX22, DIFv2_BMREG3_MUX22_SHIFT,   NULL,   0},
    {"MUX23",   DIFv2_BMREG3_MUX23, DIFv2_BMREG3_MUX23_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_bmreg4_fields[] = {
    {"MUX24",   DIFv2_BMREG4_MUX24, DIFv2_BMREG4_MUX24_SHIFT,   NULL,   0},
    {"MUX25",   DIFv2_BMREG4_MUX25, DIFv2_BMREG4_MUX25_SHIFT,   NULL,   0},
    {"MUX26",   DIFv2_BMREG4_MUX26, DIFv2_BMREG4_MUX26_SHIFT,   NULL,   0},
    {"MUX27",   DIFv2_BMREG4_MUX27, DIFv2_BMREG4_MUX27_SHIFT,   NULL,   0},
    {"MUX28",   DIFv2_BMREG4_MUX28, DIFv2_BMREG4_MUX28_SHIFT,   NULL,   0},
    {"MUX29",   DIFv2_BMREG4_MUX29, DIFv2_BMREG4_MUX29_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_bmreg5_fields[] = {
    {"MUX30",   DIFv2_BMREG5_MUX30, DIFv2_BMREG5_MUX30_SHIFT,   NULL,   0},
    {"MUX31",   DIFv2_BMREG5_MUX31, DIFv2_BMREG5_MUX31_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_bcsel0_fields[] = {
    {"B0",  DIFv2_BCSEL0_B0,    DIFv2_BCSEL0_B0_SHIFT,  NULL,   0},
    {"B1",  DIFv2_BCSEL0_B1,    DIFv2_BCSEL0_B1_SHIFT,  NULL,   0},
    {"B2",  DIFv2_BCSEL0_B2,    DIFv2_BCSEL0_B2_SHIFT,  NULL,   0},
    {"B3",  DIFv2_BCSEL0_B3,    DIFv2_BCSEL0_B3_SHIFT,  NULL,   0},
    {"B4",  DIFv2_BCSEL0_B4,    DIFv2_BCSEL0_B4_SHIFT,  NULL,   0},
    {"B5",  DIFv2_BCSEL0_B5,    DIFv2_BCSEL0_B5_SHIFT,  NULL,   0},
    {"B6",  DIFv2_BCSEL0_B6,    DIFv2_BCSEL0_B6_SHIFT,  NULL,   0},
    {"B7",  DIFv2_BCSEL0_B7,    DIFv2_BCSEL0_B7_SHIFT,  NULL,   0},
    {"B8",  DIFv2_BCSEL0_B8,    DIFv2_BCSEL0_B8_SHIFT,  NULL,   0},
    {"B9",  DIFv2_BCSEL0_B9,    DIFv2_BCSEL0_B9_SHIFT,  NULL,   0},
    {"B10", DIFv2_BCSEL0_B10,   DIFv2_BCSEL0_B10_SHIFT, NULL,   0},
    {"B11", DIFv2_BCSEL0_B11,   DIFv2_BCSEL0_B11_SHIFT, NULL,   0},
    {"B12", DIFv2_BCSEL0_B12,   DIFv2_BCSEL0_B12_SHIFT, NULL,   0},
    {"B13", DIFv2_BCSEL0_B13,   DIFv2_BCSEL0_B13_SHIFT, NULL,   0},
    {"B14", DIFv2_BCSEL0_B14,   DIFv2_BCSEL0_B14_SHIFT, NULL,   0},
    {"B15", DIFv2_BCSEL0_B15,   DIFv2_BCSEL0_B15_SHIFT, NULL,   0},
};

static const DebugRegField difv2_bcsel1_fields[] = {
    {"B16", DIFv2_BCSEL1_B16,   DIFv2_BCSEL1_B16_SHIFT, NULL,   0},
    {"B17", DIFv2_BCSEL1_B17,   DIFv2_BCSEL1_B17_SHIFT, NULL,   0},
    {"B18", DIFv2_BCSEL1_B18,   DIFv2_BCSEL1_B18_SHIFT, NULL,   0},
    {"B19", DIFv2_BCSEL1_B19,   DIFv2_BCSEL1_B19_SHIFT, NULL,   0},
    {"B20", DIFv2_BCSEL1_B20,   DIFv2_BCSEL1_B20_SHIFT, NULL,   0},
    {"B21", DIFv2_BCSEL1_B21,   DIFv2_BCSEL1_B21_SHIFT, NULL,   0},
    {"B22", DIFv2_BCSEL1_B22,   DIFv2_BCSEL1_B22_SHIFT, NULL,   0},
    {"B23", DIFv2_BCSEL1_B23,   DIFv2_BCSEL1_B23_SHIFT, NULL,   0},
    {"B24", DIFv2_BCSEL1_B24,   DIFv2_BCSEL1_B24_SHIFT, NULL,   0},
    {"B25", DIFv2_BCSEL1_B25,   DIFv2_BCSEL1_B25_SHIFT, NULL,   0},
    {"B26", DIFv2_BCSEL1_B26,   DIFv2_BCSEL1_B26_SHIFT, NULL,   0},
    {"B27", DIFv2_BCSEL1_B27,   DIFv2_BCSEL1_B27_SHIFT, NULL,   0},
    {"B28", DIFv2_BCSEL1_B28,   DIFv2_BCSEL1_B28_SHIFT, NULL,   0},
    {"B29", DIFv2_BCSEL1_B29,   DIFv2_BCSEL1_B29_SHIFT, NULL,   0},
    {"B30", DIFv2_BCSEL1_B30,   DIFv2_BCSEL1_B30_SHIFT, NULL,   0},
    {"B31", DIFv2_BCSEL1_B31,   DIFv2_BCSEL1_B31_SHIFT, NULL,   0},
};

static const DebugRegField difv2_bcreg_fields[] = {
    {"B0",  DIFv2_BCREG_B0,     DIFv2_BCREG_B0_SHIFT,   NULL,   0},
    {"B1",  DIFv2_BCREG_B1,     DIFv2_BCREG_B1_SHIFT,   NULL,   0},
    {"B2",  DIFv2_BCREG_B2,     DIFv2_BCREG_B2_SHIFT,   NULL,   0},
    {"B3",  DIFv2_BCREG_B3,     DIFv2_BCREG_B3_SHIFT,   NULL,   0},
    {"B4",  DIFv2_BCREG_B4,     DIFv2_BCREG_B4_SHIFT,   NULL,   0},
    {"B5",  DIFv2_BCREG_B5,     DIFv2_BCREG_B5_SHIFT,   NULL,   0},
    {"B6",  DIFv2_BCREG_B6,     DIFv2_BCREG_B6_SHIFT,   NULL,   0},
    {"B7",  DIFv2_BCREG_B7,     DIFv2_BCREG_B7_SHIFT,   NULL,   0},
    {"B8",  DIFv2_BCREG_B8,     DIFv2_BCREG_B8_SHIFT,   NULL,   0},
    {"B9",  DIFv2_BCREG_B9,     DIFv2_BCREG_B9_SHIFT,   NULL,   0},
    {"B10", DIFv2_BCREG_B10,    DIFv2_BCREG_B10_SHIFT,  NULL,   0},
    {"B11", DIFv2_BCREG_B11,    DIFv2_BCREG_B11_SHIFT,  NULL,   0},
    {"B12", DIFv2_BCREG_B12,    DIFv2_BCREG_B12_SHIFT,  NULL,   0},
    {"B13", DIFv2_BCREG_B13,    DIFv2_BCREG_B13_SHIFT,  NULL,   0},
    {"B14", DIFv2_BCREG_B14,    DIFv2_BCREG_B14_SHIFT,  NULL,   0},
    {"B15", DIFv2_BCREG_B15,    DIFv2_BCREG_B15_SHIFT,  NULL,   0},
    {"B16", DIFv2_BCREG_B16,    DIFv2_BCREG_B16_SHIFT,  NULL,   0},
    {"B17", DIFv2_BCREG_B17,    DIFv2_BCREG_B17_SHIFT,  NULL,   0},
    {"B18", DIFv2_BCREG_B18,    DIFv2_BCREG_B18_SHIFT,  NULL,   0},
    {"B19", DIFv2_BCREG_B19,    DIFv2_BCREG_B19_SHIFT,  NULL,   0},
    {"B20", DIFv2_BCREG_B20,    DIFv2_BCREG_B20_SHIFT,  NULL,   0},
    {"B21", DIFv2_BCREG_B21,    DIFv2_BCREG_B21_SHIFT,  NULL,   0},
    {"B22", DIFv2_BCREG_B22,    DIFv2_BCREG_B22_SHIFT,  NULL,   0},
    {"B23", DIFv2_BCREG_B23,    DIFv2_BCREG_B23_SHIFT,  NULL,   0},
    {"B24", DIFv2_BCREG_B24,    DIFv2_BCREG_B24_SHIFT,  NULL,   0},
    {"B25", DIFv2_BCREG_B25,    DIFv2_BCREG_B25_SHIFT,  NULL,   0},
    {"B26", DIFv2_BCREG_B26,    DIFv2_BCREG_B26_SHIFT,  NULL,   0},
    {"B27", DIFv2_BCREG_B27,    DIFv2_BCREG_B27_SHIFT,  NULL,   0},
    {"B28", DIFv2_BCREG_B28,    DIFv2_BCREG_B28_SHIFT,  NULL,   0},
    {"B29", DIFv2_BCREG_B29,    DIFv2_BCREG_B29_SHIFT,  NULL,   0},
    {"B30", DIFv2_BCREG_B30,    DIFv2_BCREG_B30_SHIFT,  NULL,   0},
    {"B31", DIFv2_BCREG_B31,    DIFv2_BCREG_B31_SHIFT,  NULL,   0},
};

static const DebugRegField difv2_invert_bit_fields[] = {
    {"B0",  DIFv2_INVERT_BIT_B0,    DIFv2_INVERT_BIT_B0_SHIFT,  NULL,   0},
    {"B1",  DIFv2_INVERT_BIT_B1,    DIFv2_INVERT_BIT_B1_SHIFT,  NULL,   0},
    {"B2",  DIFv2_INVERT_BIT_B2,    DIFv2_INVERT_BIT_B2_SHIFT,  NULL,   0},
    {"B3",  DIFv2_INVERT_BIT_B3,    DIFv2_INVERT_BIT_B3_SHIFT,  NULL,   0},
    {"B4",  DIFv2_INVERT_BIT_B4,    DIFv2_INVERT_BIT_B4_SHIFT,  NULL,   0},
    {"B5",  DIFv2_INVERT_BIT_B5,    DIFv2_INVERT_BIT_B5_SHIFT,  NULL,   0},
    {"B6",  DIFv2_INVERT_BIT_B6,    DIFv2_INVERT_BIT_B6_SHIFT,  NULL,   0},
    {"B7",  DIFv2_INVERT_BIT_B7,    DIFv2_INVERT_BIT_B7_SHIFT,  NULL,   0},
    {"B8",  DIFv2_INVERT_BIT_B8,    DIFv2_INVERT_BIT_B8_SHIFT,  NULL,   0},
    {"B9",  DIFv2_INVERT_BIT_B9,    DIFv2_INVERT_BIT_B9_SHIFT,  NULL,   0},
    {"B10", DIFv2_INVERT_BIT_B10,   DIFv2_INVERT_BIT_B10_SHIFT, NULL,   0},
    {"B11", DIFv2_INVERT_BIT_B11,   DIFv2_INVERT_BIT_B11_SHIFT, NULL,   0},
    {"B12", DIFv2_INVERT_BIT_B12,   DIFv2_INVERT_BIT_B12_SHIFT, NULL,   0},
    {"B13", DIFv2_INVERT_BIT_B13,   DIFv2_INVERT_BIT_B13_SHIFT, NULL,   0},
    {"B14", DIFv2_INVERT_BIT_B14,   DIFv2_INVERT_BIT_B14_SHIFT, NULL,   0},
    {"B15", DIFv2_INVERT_BIT_B15,   DIFv2_INVERT_BIT_B15_SHIFT, NULL,   0},
    {"B16", DIFv2_INVERT_BIT_B16,   DIFv2_INVERT_BIT_B16_SHIFT, NULL,   0},
    {"B17", DIFv2_INVERT_BIT_B17,   DIFv2_INVERT_BIT_B17_SHIFT, NULL,   0},
    {"B18", DIFv2_INVERT_BIT_B18,   DIFv2_INVERT_BIT_B18_SHIFT, NULL,   0},
    {"B19", DIFv2_INVERT_BIT_B19,   DIFv2_INVERT_BIT_B19_SHIFT, NULL,   0},
    {"B20", DIFv2_INVERT_BIT_B20,   DIFv2_INVERT_BIT_B20_SHIFT, NULL,   0},
    {"B21", DIFv2_INVERT_BIT_B21,   DIFv2_INVERT_BIT_B21_SHIFT, NULL,   0},
    {"B22", DIFv2_INVERT_BIT_B22,   DIFv2_INVERT_BIT_B22_SHIFT, NULL,   0},
    {"B23", DIFv2_INVERT_BIT_B23,   DIFv2_INVERT_BIT_B23_SHIFT, NULL,   0},
    {"B24", DIFv2_INVERT_BIT_B24,   DIFv2_INVERT_BIT_B24_SHIFT, NULL,   0},
    {"B25", DIFv2_INVERT_BIT_B25,   DIFv2_INVERT_BIT_B25_SHIFT, NULL,   0},
    {"B26", DIFv2_INVERT_BIT_B26,   DIFv2_INVERT_BIT_B26_SHIFT, NULL,   0},
    {"B27", DIFv2_INVERT_BIT_B27,   DIFv2_INVERT_BIT_B27_SHIFT, NULL,   0},
    {"B28", DIFv2_INVERT_BIT_B28,   DIFv2_INVERT_BIT_B28_SHIFT, NULL,   0},
    {"B29", DIFv2_INVERT_BIT_B29,   DIFv2_INVERT_BIT_B29_SHIFT, NULL,   0},
    {"B30", DIFv2_INVERT_BIT_B30,   DIFv2_INVERT_BIT_B30_SHIFT, NULL,   0},
    {"B31", DIFv2_INVERT_BIT_B31,   DIFv2_INVERT_BIT_B31_SHIFT, NULL,   0},
};

static const DebugRegField difv2_sync_config_fields[] = {
    {"SYNCEN",      DIFv2_SYNC_CONFIG_SYNCEN,   DIFv2_SYNC_CONFIG_SYNCEN_SHIFT,     NULL,   0},
    {"HDPOL",       DIFv2_SYNC_CONFIG_HDPOL,    DIFv2_SYNC_CONFIG_HDPOL_SHIFT,      NULL,   0},
    {"VDPOL",       DIFv2_SYNC_CONFIG_VDPOL,    DIFv2_SYNC_CONFIG_VDPOL_SHIFT,      NULL,   0},
    {"SYNCCD",      DIFv2_SYNC_CONFIG_SYNCCD,   DIFv2_SYNC_CONFIG_SYNCCD_SHIFT,     NULL,   0},
    {"SYNCCS1",     DIFv2_SYNC_CONFIG_SYNCCS1,  DIFv2_SYNC_CONFIG_SYNCCS1_SHIFT,    NULL,   0},
    {"SYNCCS2",     DIFv2_SYNC_CONFIG_SYNCCS2,  DIFv2_SYNC_CONFIG_SYNCCS2_SHIFT,    NULL,   0},
    {"SYNCCS3",     DIFv2_SYNC_CONFIG_SYNCCS3,  DIFv2_SYNC_CONFIG_SYNCCS3_SHIFT,    NULL,   0},
    {"EXTSTART",    DIFv2_SYNC_CONFIG_EXTSTART, DIFv2_SYNC_CONFIG_EXTSTART_SHIFT,   NULL,   0},
    {"EXTBYTES",    DIFv2_SYNC_CONFIG_EXTBYTES, DIFv2_SYNC_CONFIG_EXTBYTES_SHIFT,   NULL,   0},
    {"EXTROWS",     DIFv2_SYNC_CONFIG_EXTROWS,  DIFv2_SYNC_CONFIG_EXTROWS_SHIFT,    NULL,   0},
    {"COMP",        DIFv2_SYNC_CONFIG_COMP,     DIFv2_SYNC_CONFIG_COMP_SHIFT,       NULL,   0},
};

static const DebugRegField difv2_sync_count_fields[] = {
    {"HDSTART",     DIFv2_SYNC_COUNT_HDSTART,   DIFv2_SYNC_COUNT_HDSTART_SHIFT,     NULL,   0},
    {"NUMBYTES",    DIFv2_SYNC_COUNT_NUMBYTES,  DIFv2_SYNC_COUNT_NUMBYTES_SHIFT,    NULL,   0},
    {"NUMROWS",     DIFv2_SYNC_COUNT_NUMROWS,   DIFv2_SYNC_COUNT_NUMROWS_SHIFT,     NULL,   0},
};

static const DebugRegField difv2_br_fields[] = {
    {"VALUE",   DIFv2_BR_VALUE, DIFv2_BR_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_fdiv_fields[] = {
    {"VALUE",   DIFv2_FDIV_VALUE,   DIFv2_FDIV_VALUE_SHIFT, NULL,   0},
};

static const DebugRegValue difv2_difv2_rxfifo_cfg_rxbs_values[] = {
    {"1_WORD",      DIFv2_RXFIFO_CFG_RXBS_1_WORD},
    {"2_WORD",      DIFv2_RXFIFO_CFG_RXBS_2_WORD},
    {"4_WORD",      DIFv2_RXFIFO_CFG_RXBS_4_WORD},
    {"8_WORD",      DIFv2_RXFIFO_CFG_RXBS_8_WORD},
    {"16_WORD",     DIFv2_RXFIFO_CFG_RXBS_16_WORD},
    {"32_WORD",     DIFv2_RXFIFO_CFG_RXBS_32_WORD},
    {"64_WORD",     DIFv2_RXFIFO_CFG_RXBS_64_WORD},
    {"128_WORD",    DIFv2_RXFIFO_CFG_RXBS_128_WORD},
};

static const DebugRegValue difv2_difv2_rxfifo_cfg_rxfa_values[] = {
    {"1",   DIFv2_RXFIFO_CFG_RXFA_1},
    {"2",   DIFv2_RXFIFO_CFG_RXFA_2},
    {"4",   DIFv2_RXFIFO_CFG_RXFA_4},
};

static const DebugRegField difv2_rxfifo_cfg_fields[] = {
    {"RXBS",    DIFv2_RXFIFO_CFG_RXBS,  DIFv2_RXFIFO_CFG_RXBS_SHIFT,    difv2_difv2_rxfifo_cfg_rxbs_values, ARRAY_SIZE(difv2_difv2_rxfifo_cfg_rxbs_values)},
    {"RXFA",    DIFv2_RXFIFO_CFG_RXFA,  DIFv2_RXFIFO_CFG_RXFA_SHIFT,    difv2_difv2_rxfifo_cfg_rxfa_values, ARRAY_SIZE(difv2_difv2_rxfifo_cfg_rxfa_values)},
    {"RXFC",    DIFv2_RXFIFO_CFG_RXFC,  DIFv2_RXFIFO_CFG_RXFC_SHIFT,    NULL,                               0},
};

static const DebugRegField difv2_mrps_ctrl_fields[] = {
    {"MRPS",    DIFv2_MRPS_CTRL_MRPS,   DIFv2_MRPS_CTRL_MRPS_SHIFT, NULL,   0},
};

static const DebugRegField difv2_rps_stat_fields[] = {
    {"RPS", DIFv2_RPS_STAT_RPS, DIFv2_RPS_STAT_RPS_SHIFT,   NULL,   0},
};

static const DebugRegValue difv2_difv2_txfifo_cfg_txbs_values[] = {
    {"1_WORD",      DIFv2_TXFIFO_CFG_TXBS_1_WORD},
    {"2_WORD",      DIFv2_TXFIFO_CFG_TXBS_2_WORD},
    {"4_WORD",      DIFv2_TXFIFO_CFG_TXBS_4_WORD},
    {"8_WORD",      DIFv2_TXFIFO_CFG_TXBS_8_WORD},
    {"16_WORD",     DIFv2_TXFIFO_CFG_TXBS_16_WORD},
    {"32_WORD",     DIFv2_TXFIFO_CFG_TXBS_32_WORD},
    {"64_WORD",     DIFv2_TXFIFO_CFG_TXBS_64_WORD},
    {"128_WORD",    DIFv2_TXFIFO_CFG_TXBS_128_WORD},
};

static const DebugRegValue difv2_difv2_txfifo_cfg_txfa_values[] = {
    {"1",   DIFv2_TXFIFO_CFG_TXFA_1},
    {"2",   DIFv2_TXFIFO_CFG_TXFA_2},
    {"4",   DIFv2_TXFIFO_CFG_TXFA_4},
};

static const DebugRegField difv2_txfifo_cfg_fields[] = {
    {"TXBS",    DIFv2_TXFIFO_CFG_TXBS,  DIFv2_TXFIFO_CFG_TXBS_SHIFT,    difv2_difv2_txfifo_cfg_txbs_values, ARRAY_SIZE(difv2_difv2_txfifo_cfg_txbs_values)},
    {"TXFA",    DIFv2_TXFIFO_CFG_TXFA,  DIFv2_TXFIFO_CFG_TXFA_SHIFT,    difv2_difv2_txfifo_cfg_txfa_values, ARRAY_SIZE(difv2_difv2_txfifo_cfg_txfa_values)},
    {"TXFC",    DIFv2_TXFIFO_CFG_TXFC,  DIFv2_TXFIFO_CFG_TXFC_SHIFT,    NULL,                               0},
};

static const DebugRegField difv2_tps_ctrl_fields[] = {
    {"TPS", DIFv2_TPS_CTRL_TPS, DIFv2_TPS_CTRL_TPS_SHIFT,   NULL,   0},
};

static const DebugRegField difv2_errirqsm_fields[] = {
    {"RXFUFL",  DIFv2_ERRIRQSM_RXFUFL,  DIFv2_ERRIRQSM_RXFUFL_SHIFT,    NULL,   0},
    {"RXFOFL",  DIFv2_ERRIRQSM_RXFOFL,  DIFv2_ERRIRQSM_RXFOFL_SHIFT,    NULL,   0},
    {"TXFOFL",  DIFv2_ERRIRQSM_TXFOFL,  DIFv2_ERRIRQSM_TXFOFL_SHIFT,    NULL,   0},
    {"PHASE",   DIFv2_ERRIRQSM_PHASE,   DIFv2_ERRIRQSM_PHASE_SHIFT,     NULL,   0},
    {"CMD",     DIFv2_ERRIRQSM_CMD,     DIFv2_ERRIRQSM_CMD_SHIFT,       NULL,   0},
    {"MASTER",  DIFv2_ERRIRQSM_MASTER,  DIFv2_ERRIRQSM_MASTER_SHIFT,    NULL,   0},
    {"TXUFL",   DIFv2_ERRIRQSM_TXUFL,   DIFv2_ERRIRQSM_TXUFL_SHIFT,     NULL,   0},
    {"MASTER2", DIFv2_ERRIRQSM_MASTER2, DIFv2_ERRIRQSM_MASTER2_SHIFT,   NULL,   0},
    {"IDLE",    DIFv2_ERRIRQSM_IDLE,    DIFv2_ERRIRQSM_IDLE_SHIFT,      NULL,   0},
};

static const DebugRegField difv2_errirqss_fields[] = {
    {"RXFUFL",  DIFv2_ERRIRQSS_RXFUFL,  DIFv2_ERRIRQSS_RXFUFL_SHIFT,    NULL,   0},
    {"RXFOFL",  DIFv2_ERRIRQSS_RXFOFL,  DIFv2_ERRIRQSS_RXFOFL_SHIFT,    NULL,   0},
    {"TXFOFL",  DIFv2_ERRIRQSS_TXFOFL,  DIFv2_ERRIRQSS_TXFOFL_SHIFT,    NULL,   0},
    {"PHASE",   DIFv2_ERRIRQSS_PHASE,   DIFv2_ERRIRQSS_PHASE_SHIFT,     NULL,   0},
    {"CMD",     DIFv2_ERRIRQSS_CMD,     DIFv2_ERRIRQSS_CMD_SHIFT,       NULL,   0},
    {"MASTER",  DIFv2_ERRIRQSS_MASTER,  DIFv2_ERRIRQSS_MASTER_SHIFT,    NULL,   0},
    {"TXUFL",   DIFv2_ERRIRQSS_TXUFL,   DIFv2_ERRIRQSS_TXUFL_SHIFT,     NULL,   0},
    {"MASTER2", DIFv2_ERRIRQSS_MASTER2, DIFv2_ERRIRQSS_MASTER2_SHIFT,   NULL,   0},
    {"IDLE",    DIFv2_ERRIRQSS_IDLE,    DIFv2_ERRIRQSS_IDLE_SHIFT,      NULL,   0},
};

static const DebugRegField difv2_errirqsc_fields[] = {
    {"RXFUFL",  DIFv2_ERRIRQSC_RXFUFL,  DIFv2_ERRIRQSC_RXFUFL_SHIFT,    NULL,   0},
    {"RXFOFL",  DIFv2_ERRIRQSC_RXFOFL,  DIFv2_ERRIRQSC_RXFOFL_SHIFT,    NULL,   0},
    {"TXFOFL",  DIFv2_ERRIRQSC_TXFOFL,  DIFv2_ERRIRQSC_TXFOFL_SHIFT,    NULL,   0},
    {"PHASE",   DIFv2_ERRIRQSC_PHASE,   DIFv2_ERRIRQSC_PHASE_SHIFT,     NULL,   0},
    {"CMD",     DIFv2_ERRIRQSC_CMD,     DIFv2_ERRIRQSC_CMD_SHIFT,       NULL,   0},
    {"MASTER",  DIFv2_ERRIRQSC_MASTER,  DIFv2_ERRIRQSC_MASTER_SHIFT,    NULL,   0},
    {"TXUFL",   DIFv2_ERRIRQSC_TXUFL,   DIFv2_ERRIRQSC_TXUFL_SHIFT,     NULL,   0},
    {"MASTER2", DIFv2_ERRIRQSC_MASTER2, DIFv2_ERRIRQSC_MASTER2_SHIFT,   NULL,   0},
    {"IDLE",    DIFv2_ERRIRQSC_IDLE,    DIFv2_ERRIRQSC_IDLE_SHIFT,      NULL,   0},
};

static const DebugRegField difv2_ris_fields[] = {
    {"RXLSREQ", DIFv2_RIS_RXLSREQ,  DIFv2_RIS_RXLSREQ_SHIFT,    NULL,   0},
    {"RXSREQ",  DIFv2_RIS_RXSREQ,   DIFv2_RIS_RXSREQ_SHIFT,     NULL,   0},
    {"RXLBREQ", DIFv2_RIS_RXLBREQ,  DIFv2_RIS_RXLBREQ_SHIFT,    NULL,   0},
    {"RXBREQ",  DIFv2_RIS_RXBREQ,   DIFv2_RIS_RXBREQ_SHIFT,     NULL,   0},
    {"TXLSREQ", DIFv2_RIS_TXLSREQ,  DIFv2_RIS_TXLSREQ_SHIFT,    NULL,   0},
    {"TXSREQ",  DIFv2_RIS_TXSREQ,   DIFv2_RIS_TXSREQ_SHIFT,     NULL,   0},
    {"TXLBREQ", DIFv2_RIS_TXLBREQ,  DIFv2_RIS_TXLBREQ_SHIFT,    NULL,   0},
    {"TXBREQ",  DIFv2_RIS_TXBREQ,   DIFv2_RIS_TXBREQ_SHIFT,     NULL,   0},
    {"ERR",     DIFv2_RIS_ERR,      DIFv2_RIS_ERR_SHIFT,        NULL,   0},
    {"CMD",     DIFv2_RIS_CMD,      DIFv2_RIS_CMD_SHIFT,        NULL,   0},
    {"FRAME",   DIFv2_RIS_FRAME,    DIFv2_RIS_FRAME_SHIFT,      NULL,   0},
};

static const DebugRegField difv2_imsc_fields[] = {
    {"RXLSREQ", DIFv2_IMSC_RXLSREQ, DIFv2_IMSC_RXLSREQ_SHIFT,   NULL,   0},
    {"RXSREQ",  DIFv2_IMSC_RXSREQ,  DIFv2_IMSC_RXSREQ_SHIFT,    NULL,   0},
    {"RXLBREQ", DIFv2_IMSC_RXLBREQ, DIFv2_IMSC_RXLBREQ_SHIFT,   NULL,   0},
    {"RXBREQ",  DIFv2_IMSC_RXBREQ,  DIFv2_IMSC_RXBREQ_SHIFT,    NULL,   0},
    {"TXLSREQ", DIFv2_IMSC_TXLSREQ, DIFv2_IMSC_TXLSREQ_SHIFT,   NULL,   0},
    {"TXSREQ",  DIFv2_IMSC_TXSREQ,  DIFv2_IMSC_TXSREQ_SHIFT,    NULL,   0},
    {"TXLBREQ", DIFv2_IMSC_TXLBREQ, DIFv2_IMSC_TXLBREQ_SHIFT,   NULL,   0},
    {"TXBREQ",  DIFv2_IMSC_TXBREQ,  DIFv2_IMSC_TXBREQ_SHIFT,    NULL,   0},
    {"ERR",     DIFv2_IMSC_ERR,     DIFv2_IMSC_ERR_SHIFT,       NULL,   0},
    {"CMD",     DIFv2_IMSC_CMD,     DIFv2_IMSC_CMD_SHIFT,       NULL,   0},
    {"FRAME",   DIFv2_IMSC_FRAME,   DIFv2_IMSC_FRAME_SHIFT,     NULL,   0},
};

static const DebugRegField difv2_mis_fields[] = {
    {"RXLSREQ", DIFv2_MIS_RXLSREQ,  DIFv2_MIS_RXLSREQ_SHIFT,    NULL,   0},
    {"RXSREQ",  DIFv2_MIS_RXSREQ,   DIFv2_MIS_RXSREQ_SHIFT,     NULL,   0},
    {"RXLBREQ", DIFv2_MIS_RXLBREQ,  DIFv2_MIS_RXLBREQ_SHIFT,    NULL,   0},
    {"RXBREQ",  DIFv2_MIS_RXBREQ,   DIFv2_MIS_RXBREQ_SHIFT,     NULL,   0},
    {"TXLSREQ", DIFv2_MIS_TXLSREQ,  DIFv2_MIS_TXLSREQ_SHIFT,    NULL,   0},
    {"TXSREQ",  DIFv2_MIS_TXSREQ,   DIFv2_MIS_TXSREQ_SHIFT,     NULL,   0},
    {"TXLBREQ", DIFv2_MIS_TXLBREQ,  DIFv2_MIS_TXLBREQ_SHIFT,    NULL,   0},
    {"TXBREQ",  DIFv2_MIS_TXBREQ,   DIFv2_MIS_TXBREQ_SHIFT,     NULL,   0},
    {"ERR",     DIFv2_MIS_ERR,      DIFv2_MIS_ERR_SHIFT,        NULL,   0},
};

static const DebugRegField difv2_icr_fields[] = {
    {"RXLSREQ", DIFv2_ICR_RXLSREQ,  DIFv2_ICR_RXLSREQ_SHIFT,    NULL,   0},
    {"RXSREQ",  DIFv2_ICR_RXSREQ,   DIFv2_ICR_RXSREQ_SHIFT,     NULL,   0},
    {"RXLBREQ", DIFv2_ICR_RXLBREQ,  DIFv2_ICR_RXLBREQ_SHIFT,    NULL,   0},
    {"RXBREQ",  DIFv2_ICR_RXBREQ,   DIFv2_ICR_RXBREQ_SHIFT,     NULL,   0},
    {"TXLSREQ", DIFv2_ICR_TXLSREQ,  DIFv2_ICR_TXLSREQ_SHIFT,    NULL,   0},
    {"TXSREQ",  DIFv2_ICR_TXSREQ,   DIFv2_ICR_TXSREQ_SHIFT,     NULL,   0},
    {"TXLBREQ", DIFv2_ICR_TXLBREQ,  DIFv2_ICR_TXLBREQ_SHIFT,    NULL,   0},
    {"TXBREQ",  DIFv2_ICR_TXBREQ,   DIFv2_ICR_TXBREQ_SHIFT,     NULL,   0},
    {"ERR",     DIFv2_ICR_ERR,      DIFv2_ICR_ERR_SHIFT,        NULL,   0},
};

static const DebugRegField difv2_isr_fields[] = {
    {"RXLSREQ", DIFv2_ISR_RXLSREQ,  DIFv2_ISR_RXLSREQ_SHIFT,    NULL,   0},
    {"RXSREQ",  DIFv2_ISR_RXSREQ,   DIFv2_ISR_RXSREQ_SHIFT,     NULL,   0},
    {"RXLBREQ", DIFv2_ISR_RXLBREQ,  DIFv2_ISR_RXLBREQ_SHIFT,    NULL,   0},
    {"RXBREQ",  DIFv2_ISR_RXBREQ,   DIFv2_ISR_RXBREQ_SHIFT,     NULL,   0},
    {"TXLSREQ", DIFv2_ISR_TXLSREQ,  DIFv2_ISR_TXLSREQ_SHIFT,    NULL,   0},
    {"TXSREQ",  DIFv2_ISR_TXSREQ,   DIFv2_ISR_TXSREQ_SHIFT,     NULL,   0},
    {"TXLBREQ", DIFv2_ISR_TXLBREQ,  DIFv2_ISR_TXLBREQ_SHIFT,    NULL,   0},
    {"TXBREQ",  DIFv2_ISR_TXBREQ,   DIFv2_ISR_TXBREQ_SHIFT,     NULL,   0},
    {"ERR",     DIFv2_ISR_ERR,      DIFv2_ISR_ERR_SHIFT,        NULL,   0},
};

static const DebugRegField difv2_dmae_fields[] = {
    {"RXLSREQ", DIFv2_DMAE_RXLSREQ, DIFv2_DMAE_RXLSREQ_SHIFT,   NULL,   0},
    {"RXSREQ",  DIFv2_DMAE_RXSREQ,  DIFv2_DMAE_RXSREQ_SHIFT,    NULL,   0},
    {"RXLBREQ", DIFv2_DMAE_RXLBREQ, DIFv2_DMAE_RXLBREQ_SHIFT,   NULL,   0},
    {"RXBREQ",  DIFv2_DMAE_RXBREQ,  DIFv2_DMAE_RXBREQ_SHIFT,    NULL,   0},
    {"TXLSREQ", DIFv2_DMAE_TXLSREQ, DIFv2_DMAE_TXLSREQ_SHIFT,   NULL,   0},
    {"TXSREQ",  DIFv2_DMAE_TXSREQ,  DIFv2_DMAE_TXSREQ_SHIFT,    NULL,   0},
    {"TXLBREQ", DIFv2_DMAE_TXLBREQ, DIFv2_DMAE_TXLBREQ_SHIFT,   NULL,   0},
    {"TXBREQ",  DIFv2_DMAE_TXBREQ,  DIFv2_DMAE_TXBREQ_SHIFT,    NULL,   0},
};

static const DebugRegValue difv2_difv2_txd_inband_format_values[] = {
    {"OFF",     DIFv2_TXD_INBAND_FORMAT_OFF},
    {"1x9BIT",  DIFv2_TXD_INBAND_FORMAT_1x9BIT},
    {"2x9BIT",  DIFv2_TXD_INBAND_FORMAT_2x9BIT},
    {"3x9BIT",  DIFv2_TXD_INBAND_FORMAT_3x9BIT},
    {"1x8BIT",  DIFv2_TXD_INBAND_FORMAT_1x8BIT},
    {"2x8BIT",  DIFv2_TXD_INBAND_FORMAT_2x8BIT},
    {"3x8BIT",  DIFv2_TXD_INBAND_FORMAT_3x8BIT},
    {"4x8BIT",  DIFv2_TXD_INBAND_FORMAT_4x8BIT},
};

static const DebugRegField difv2_txd_fields[] = {
    {"BYTE0",           DIFv2_TXD_BYTE0,            DIFv2_TXD_BYTE0_SHIFT,          NULL,                                   0},
    {"BYTE1",           DIFv2_TXD_BYTE1,            DIFv2_TXD_BYTE1_SHIFT,          NULL,                                   0},
    {"BYTE2",           DIFv2_TXD_BYTE2,            DIFv2_TXD_BYTE2_SHIFT,          NULL,                                   0},
    {"BYTE3",           DIFv2_TXD_BYTE3,            DIFv2_TXD_BYTE3_SHIFT,          NULL,                                   0},
    {"INBAND_GRACMD",   DIFv2_TXD_INBAND_GRACMD,    DIFv2_TXD_INBAND_GRACMD_SHIFT,  NULL,                                   0},
    {"INBAND_FORMAT",   DIFv2_TXD_INBAND_FORMAT,    DIFv2_TXD_INBAND_FORMAT_SHIFT,  difv2_difv2_txd_inband_format_values,   ARRAY_SIZE(difv2_difv2_txd_inband_format_values)},
    {"INBAND_CS3",      DIFv2_TXD_INBAND_CS3,       DIFv2_TXD_INBAND_CS3_SHIFT,     NULL,                                   0},
    {"INBAND_CD",       DIFv2_TXD_INBAND_CD,        DIFv2_TXD_INBAND_CD_SHIFT,      NULL,                                   0},
    {"INBAND_CS2",      DIFv2_TXD_INBAND_CS2,       DIFv2_TXD_INBAND_CS2_SHIFT,     NULL,                                   0},
    {"INBAND_CS1",      DIFv2_TXD_INBAND_CS1,       DIFv2_TXD_INBAND_CS1_SHIFT,     NULL,                                   0},
};

static const DebugRegField difv2_rxd_fields[] = {
    {"BYTE0",   DIFv2_RXD_BYTE0,    DIFv2_RXD_BYTE0_SHIFT,  NULL,   0},
    {"BYTE1",   DIFv2_RXD_BYTE1,    DIFv2_RXD_BYTE1_SHIFT,  NULL,   0},
    {"BYTE2",   DIFv2_RXD_BYTE2,    DIFv2_RXD_BYTE2_SHIFT,  NULL,   0},
    {"BYTE3",   DIFv2_RXD_BYTE3,    DIFv2_RXD_BYTE3_SHIFT,  NULL,   0},
};

static const DebugReg difv2_regs[] = {
    {"CLC",         DIFv2_CLC,          difv2_clc_fields,           ARRAY_SIZE(difv2_clc_fields)},
    {"ID",          DIFv2_ID,           difv2_id_fields,            ARRAY_SIZE(difv2_id_fields)},
    {"RUNCTRL",     DIFv2_RUNCTRL,      difv2_runctrl_fields,       ARRAY_SIZE(difv2_runctrl_fields)},
    {"CON",         DIFv2_CON,          difv2_con_fields,           ARRAY_SIZE(difv2_con_fields)},
    {"PERREG",      DIFv2_PERREG,       difv2_perreg_fields,        ARRAY_SIZE(difv2_perreg_fields)},
    {"CSREG",       DIFv2_CSREG,        difv2_csreg_fields,         ARRAY_SIZE(difv2_csreg_fields)},
    {"LCDTIM1",     DIFv2_LCDTIM1,      difv2_lcdtim1_fields,       ARRAY_SIZE(difv2_lcdtim1_fields)},
    {"LCDTIM2",     DIFv2_LCDTIM2,      difv2_lcdtim2_fields,       ARRAY_SIZE(difv2_lcdtim2_fields)},
    {"STARTLCDRD",  DIFv2_STARTLCDRD,   difv2_startlcdrd_fields,    ARRAY_SIZE(difv2_startlcdrd_fields)},
    {"STAT",        DIFv2_STAT,         difv2_stat_fields,          ARRAY_SIZE(difv2_stat_fields)},
    {"COEFF_REG1",  DIFv2_COEFF_REG1,   difv2_coeff_reg1_fields,    ARRAY_SIZE(difv2_coeff_reg1_fields)},
    {"COEFF_REG2",  DIFv2_COEFF_REG2,   difv2_coeff_reg2_fields,    ARRAY_SIZE(difv2_coeff_reg2_fields)},
    {"COEFF_REG3",  DIFv2_COEFF_REG3,   difv2_coeff_reg3_fields,    ARRAY_SIZE(difv2_coeff_reg3_fields)},
    {"OFFSET",      DIFv2_OFFSET,       difv2_offset_fields,        ARRAY_SIZE(difv2_offset_fields)},
    {"PBCCON",      DIFv2_PBCCON,       difv2_pbccon_fields,        ARRAY_SIZE(difv2_pbccon_fields)},
    {"BMREG0",      DIFv2_BMREG0,       difv2_bmreg0_fields,        ARRAY_SIZE(difv2_bmreg0_fields)},
    {"BMREG1",      DIFv2_BMREG1,       difv2_bmreg1_fields,        ARRAY_SIZE(difv2_bmreg1_fields)},
    {"BMREG2",      DIFv2_BMREG2,       difv2_bmreg2_fields,        ARRAY_SIZE(difv2_bmreg2_fields)},
    {"BMREG3",      DIFv2_BMREG3,       difv2_bmreg3_fields,        ARRAY_SIZE(difv2_bmreg3_fields)},
    {"BMREG4",      DIFv2_BMREG4,       difv2_bmreg4_fields,        ARRAY_SIZE(difv2_bmreg4_fields)},
    {"BMREG5",      DIFv2_BMREG5,       difv2_bmreg5_fields,        ARRAY_SIZE(difv2_bmreg5_fields)},
    {"BCSEL0",      DIFv2_BCSEL0,       difv2_bcsel0_fields,        ARRAY_SIZE(difv2_bcsel0_fields)},
    {"BCSEL1",      DIFv2_BCSEL1,       difv2_bcsel1_fields,        ARRAY_SIZE(difv2_bcsel1_fields)},
    {"BCREG",       DIFv2_BCREG,        difv2_bcreg_fields,         ARRAY_SIZE(difv2_bcreg_fields)},
    {"INVERT_BIT",  DIFv2_INVERT_BIT,   difv2_invert_bit_fields,    ARRAY_SIZE(difv2_invert_bit_fields)},
    {"SYNC_CONFIG", DIFv2_SYNC_CONFIG,  difv2_sync_config_fields,   ARRAY_SIZE(difv2_sync_config_fields)},
    {"SYNC_COUNT",  DIFv2_SYNC_COUNT,   difv2_sync_count_fields,    ARRAY_SIZE(difv2_sync_count_fields)},
    {"BR",          DIFv2_BR,           difv2_br_fields,            ARRAY_SIZE(difv2_br_fields)},
    {"FDIV",        DIFv2_FDIV,         difv2_fdiv_fields,          ARRAY_SIZE(difv2_fdiv_fields)},
    {"DEBUG",       DIFv2_DEBUG,        NULL,                       0},
    {"RXFIFO_CFG",  DIFv2_RXFIFO_CFG,   difv2_rxfifo_cfg_fields,    ARRAY_SIZE(difv2_rxfifo_cfg_fields)},
    {"MRPS_CTRL",   DIFv2_MRPS_CTRL,    difv2_mrps_ctrl_fields,     ARRAY_SIZE(difv2_mrps_ctrl_fields)},
    {"RPS_STAT",    DIFv2_RPS_STAT,     difv2_rps_stat_fields,      ARRAY_SIZE(difv2_rps_stat_fields)},
    {"RXFFS_STAT",  DIFv2_RXFFS_STAT,   NULL,                       0},
    {"TXFIFO_CFG",  DIFv2_TXFIFO_CFG,   difv2_txfifo_cfg_fields,    ARRAY_SIZE(difv2_txfifo_cfg_fields)},
    {"TPS_CTRL",    DIFv2_TPS_CTRL,     difv2_tps_ctrl_fields,      ARRAY_SIZE(difv2_tps_ctrl_fields)},
    {"TXFFS_STAT",  DIFv2_TXFFS_STAT,   NULL,                       0},
    {"ERRIRQSM",    DIFv2_ERRIRQSM,     difv2_errirqsm_fields,      ARRAY_SIZE(difv2_errirqsm_fields)},
    {"ERRIRQSS",    DIFv2_ERRIRQSS,     difv2_errirqss_fields,      ARRAY_SIZE(difv2_errirqss_fields)},
    {"ERRIRQSC",    DIFv2_ERRIRQSC,     difv2_errirqsc_fields,      ARRAY_SIZE(difv2_errirqsc_fields)},
    {"RIS",         DIFv2_RIS,          difv2_ris_fields,           ARRAY_SIZE(difv2_ris_fields)},
    {"IMSC",        DIFv2_IMSC,         difv2_imsc_fields,          ARRAY_SIZE(difv2_imsc_fields)},
    {"MIS",         DIFv2_MIS,          difv2_mis_fields,           ARRAY_SIZE(difv2_mis_fields)},
    {"ICR",         DIFv2_ICR,          difv2_icr_fields,           ARRAY_SIZE(difv2_icr_fields)},
    {"ISR",         DIFv2_ISR,          difv2_isr_fields,           ARRAY_SIZE(difv2_isr_fields)},
    {"DMAE",        DIFv2_DMAE,         difv2_dmae_fields,          ARRAY_SIZE(difv2_dmae_fields)},
    {"TXD",         DIFv2_TXD,          difv2_txd_fields,           ARRAY_SIZE(difv2_txd_fields)},
    {"RXD",         DIFv2_RXD,          difv2_rxd_fields,           ARRAY_SIZE(difv2_rxd_fields)},
};

const DebugRegs ifx_difv2_debug_regs = {
    .regs = difv2_regs,
    .count = ARRAY_SIZE(difv2_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
