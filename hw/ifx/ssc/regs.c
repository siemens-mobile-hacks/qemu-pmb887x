#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ssc_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_pisel_fields[] = {
    {"MRIS",    SSC_PISEL_MRIS,     SSC_PISEL_MRIS_SHIFT,   NULL,   0},
    {"SRIS",    SSC_PISEL_SRIS,     SSC_PISEL_SRIS_SHIFT,   NULL,   0},
    {"SCIS",    SSC_PISEL_SCIS,     SSC_PISEL_SCIS_SHIFT,   NULL,   0},
    {"SLSIS",   SSC_PISEL_SLSIS,    SSC_PISEL_SLSIS_SHIFT,  NULL,   0},
    {"STIP",    SSC_PISEL_STIP,     SSC_PISEL_STIP_SHIFT,   NULL,   0},
};

static const DebugRegField ssc_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue ssc_ssc_con_bm_values[] = {
    {"1",   SSC_CON_BM_1},
    {"2",   SSC_CON_BM_2},
    {"3",   SSC_CON_BM_3},
    {"4",   SSC_CON_BM_4},
    {"5",   SSC_CON_BM_5},
    {"6",   SSC_CON_BM_6},
    {"7",   SSC_CON_BM_7},
    {"8",   SSC_CON_BM_8},
    {"9",   SSC_CON_BM_9},
    {"10",  SSC_CON_BM_10},
    {"11",  SSC_CON_BM_11},
    {"12",  SSC_CON_BM_12},
    {"13",  SSC_CON_BM_13},
    {"14",  SSC_CON_BM_14},
    {"15",  SSC_CON_BM_15},
    {"16",  SSC_CON_BM_16},
};

static const DebugRegValue ssc_ssc_con_hb_values[] = {
    {"LSB", SSC_CON_HB_LSB},
    {"MSB", SSC_CON_HB_MSB},
};

static const DebugRegValue ssc_ssc_con_ph_values[] = {
    {"0",   SSC_CON_PH_0},
    {"1",   SSC_CON_PH_1},
};

static const DebugRegValue ssc_ssc_con_po_values[] = {
    {"0",   SSC_CON_PO_0},
    {"1",   SSC_CON_PO_1},
};

static const DebugRegValue ssc_ssc_con_ms_values[] = {
    {"SLAVE",   SSC_CON_MS_SLAVE},
    {"MASTER",  SSC_CON_MS_MASTER},
};

static const DebugRegField ssc_con_fields[] = {
    {"BC",      SSC_CON_BC,     SSC_CON_BC_SHIFT,   NULL,                   0},
    {"BM",      SSC_CON_BM,     SSC_CON_BM_SHIFT,   ssc_ssc_con_bm_values,  ARRAY_SIZE(ssc_ssc_con_bm_values)},
    {"HB",      SSC_CON_HB,     SSC_CON_HB_SHIFT,   ssc_ssc_con_hb_values,  ARRAY_SIZE(ssc_ssc_con_hb_values)},
    {"PH",      SSC_CON_PH,     SSC_CON_PH_SHIFT,   ssc_ssc_con_ph_values,  ARRAY_SIZE(ssc_ssc_con_ph_values)},
    {"PO",      SSC_CON_PO,     SSC_CON_PO_SHIFT,   ssc_ssc_con_po_values,  ARRAY_SIZE(ssc_ssc_con_po_values)},
    {"LB",      SSC_CON_LB,     SSC_CON_LB_SHIFT,   NULL,                   0},
    {"TE",      SSC_CON_TE,     SSC_CON_TE_SHIFT,   NULL,                   0},
    {"TEN",     SSC_CON_TEN,    SSC_CON_TEN_SHIFT,  NULL,                   0},
    {"RE",      SSC_CON_RE,     SSC_CON_RE_SHIFT,   NULL,                   0},
    {"REN",     SSC_CON_REN,    SSC_CON_REN_SHIFT,  NULL,                   0},
    {"PE",      SSC_CON_PE,     SSC_CON_PE_SHIFT,   NULL,                   0},
    {"PEN",     SSC_CON_PEN,    SSC_CON_PEN_SHIFT,  NULL,                   0},
    {"BE",      SSC_CON_BE,     SSC_CON_BE_SHIFT,   NULL,                   0},
    {"BEN",     SSC_CON_BEN,    SSC_CON_BEN_SHIFT,  NULL,                   0},
    {"AREN",    SSC_CON_AREN,   SSC_CON_AREN_SHIFT, NULL,                   0},
    {"BSY",     SSC_CON_BSY,    SSC_CON_BSY_SHIFT,  NULL,                   0},
    {"LOCK",    SSC_CON_LOCK,   SSC_CON_LOCK_SHIFT, NULL,                   0},
    {"MS",      SSC_CON_MS,     SSC_CON_MS_SHIFT,   ssc_ssc_con_ms_values,  ARRAY_SIZE(ssc_ssc_con_ms_values)},
    {"EN",      SSC_CON_EN,     SSC_CON_EN_SHIFT,   NULL,                   0},
};

static const DebugRegField ssc_br_fields[] = {
    {"BR_VALUE",    SSC_BR_BR_VALUE,    SSC_BR_BR_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_tb_fields[] = {
    {"TB_VALUE",    SSC_TB_TB_VALUE,    SSC_TB_TB_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_rb_fields[] = {
    {"RB_VALUE",    SSC_RB_RB_VALUE,    SSC_RB_RB_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_rxfcon_fields[] = {
    {"RXFEN",   SSC_RXFCON_RXFEN,   SSC_RXFCON_RXFEN_SHIFT,     NULL,   0},
    {"RXFLU",   SSC_RXFCON_RXFLU,   SSC_RXFCON_RXFLU_SHIFT,     NULL,   0},
    {"RXTMEN",  SSC_RXFCON_RXTMEN,  SSC_RXFCON_RXTMEN_SHIFT,    NULL,   0},
    {"RXFITL",  SSC_RXFCON_RXFITL,  SSC_RXFCON_RXFITL_SHIFT,    NULL,   0},
};

static const DebugRegField ssc_txfcon_fields[] = {
    {"TXFEN",   SSC_TXFCON_TXFEN,   SSC_TXFCON_TXFEN_SHIFT,     NULL,   0},
    {"TXFLU",   SSC_TXFCON_TXFLU,   SSC_TXFCON_TXFLU_SHIFT,     NULL,   0},
    {"TXTMEN",  SSC_TXFCON_TXTMEN,  SSC_TXFCON_TXTMEN_SHIFT,    NULL,   0},
    {"TXFITL",  SSC_TXFCON_TXFITL,  SSC_TXFCON_TXFITL_SHIFT,    NULL,   0},
};

static const DebugRegField ssc_fstat_fields[] = {
    {"RXFFL",   SSC_FSTAT_RXFFL,    SSC_FSTAT_RXFFL_SHIFT,  NULL,   0},
    {"TXFFL",   SSC_FSTAT_TXFFL,    SSC_FSTAT_TXFFL_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_whbcon_fields[] = {
    {"CLRTE",   SSC_WHBCON_CLRTE,   SSC_WHBCON_CLRTE_SHIFT, NULL,   0},
    {"CLRRE",   SSC_WHBCON_CLRRE,   SSC_WHBCON_CLRRE_SHIFT, NULL,   0},
    {"CLRPE",   SSC_WHBCON_CLRPE,   SSC_WHBCON_CLRPE_SHIFT, NULL,   0},
    {"CLRBE",   SSC_WHBCON_CLRBE,   SSC_WHBCON_CLRBE_SHIFT, NULL,   0},
    {"SETTE",   SSC_WHBCON_SETTE,   SSC_WHBCON_SETTE_SHIFT, NULL,   0},
    {"SETRE",   SSC_WHBCON_SETRE,   SSC_WHBCON_SETRE_SHIFT, NULL,   0},
    {"SETPE",   SSC_WHBCON_SETPE,   SSC_WHBCON_SETPE_SHIFT, NULL,   0},
    {"SETBE",   SSC_WHBCON_SETBE,   SSC_WHBCON_SETBE_SHIFT, NULL,   0},
};

static const DebugRegField ssc_imsc_fields[] = {
    {"TX",  SSC_IMSC_TX,    SSC_IMSC_TX_SHIFT,  NULL,   0},
    {"RX",  SSC_IMSC_RX,    SSC_IMSC_RX_SHIFT,  NULL,   0},
    {"ERR", SSC_IMSC_ERR,   SSC_IMSC_ERR_SHIFT, NULL,   0},
};

static const DebugRegField ssc_ris_fields[] = {
    {"TX",  SSC_RIS_TX,     SSC_RIS_TX_SHIFT,   NULL,   0},
    {"RX",  SSC_RIS_RX,     SSC_RIS_RX_SHIFT,   NULL,   0},
    {"ERR", SSC_RIS_ERR,    SSC_RIS_ERR_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_mis_fields[] = {
    {"TX",  SSC_MIS_TX,     SSC_MIS_TX_SHIFT,   NULL,   0},
    {"RX",  SSC_MIS_RX,     SSC_MIS_RX_SHIFT,   NULL,   0},
    {"ERR", SSC_MIS_ERR,    SSC_MIS_ERR_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_icr_fields[] = {
    {"TX",  SSC_ICR_TX,     SSC_ICR_TX_SHIFT,   NULL,   0},
    {"RX",  SSC_ICR_RX,     SSC_ICR_RX_SHIFT,   NULL,   0},
    {"ERR", SSC_ICR_ERR,    SSC_ICR_ERR_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_isr_fields[] = {
    {"TX",  SSC_ISR_TX,     SSC_ISR_TX_SHIFT,   NULL,   0},
    {"RX",  SSC_ISR_RX,     SSC_ISR_RX_SHIFT,   NULL,   0},
    {"ERR", SSC_ISR_ERR,    SSC_ISR_ERR_SHIFT,  NULL,   0},
};

static const DebugRegField ssc_dmae_fields[] = {
    {"TX",  SSC_DMAE_TX,    SSC_DMAE_TX_SHIFT,  NULL,   0},
    {"RX",  SSC_DMAE_RX,    SSC_DMAE_RX_SHIFT,  NULL,   0},
};

static const DebugReg ssc_regs[] = {
    {"CLC",     SSC_CLC,    ssc_clc_fields,     ARRAY_SIZE(ssc_clc_fields)},
    {"PISEL",   SSC_PISEL,  ssc_pisel_fields,   ARRAY_SIZE(ssc_pisel_fields)},
    {"ID",      SSC_ID,     ssc_id_fields,      ARRAY_SIZE(ssc_id_fields)},
    {"CON",     SSC_CON,    ssc_con_fields,     ARRAY_SIZE(ssc_con_fields)},
    {"BR",      SSC_BR,     ssc_br_fields,      ARRAY_SIZE(ssc_br_fields)},
    {"TB",      SSC_TB,     ssc_tb_fields,      ARRAY_SIZE(ssc_tb_fields)},
    {"RB",      SSC_RB,     ssc_rb_fields,      ARRAY_SIZE(ssc_rb_fields)},
    {"RXFCON",  SSC_RXFCON, ssc_rxfcon_fields,  ARRAY_SIZE(ssc_rxfcon_fields)},
    {"TXFCON",  SSC_TXFCON, ssc_txfcon_fields,  ARRAY_SIZE(ssc_txfcon_fields)},
    {"FSTAT",   SSC_FSTAT,  ssc_fstat_fields,   ARRAY_SIZE(ssc_fstat_fields)},
    {"WHBCON",  SSC_WHBCON, ssc_whbcon_fields,  ARRAY_SIZE(ssc_whbcon_fields)},
    {"UNK1",    SSC_UNK1,   NULL,               0},
    {"IMSC",    SSC_IMSC,   ssc_imsc_fields,    ARRAY_SIZE(ssc_imsc_fields)},
    {"RIS",     SSC_RIS,    ssc_ris_fields,     ARRAY_SIZE(ssc_ris_fields)},
    {"MIS",     SSC_MIS,    ssc_mis_fields,     ARRAY_SIZE(ssc_mis_fields)},
    {"ICR",     SSC_ICR,    ssc_icr_fields,     ARRAY_SIZE(ssc_icr_fields)},
    {"ISR",     SSC_ISR,    ssc_isr_fields,     ARRAY_SIZE(ssc_isr_fields)},
    {"DMAE",    SSC_DMAE,   ssc_dmae_fields,    ARRAY_SIZE(ssc_dmae_fields)},
    {"UNK2",    SSC_UNK2,   NULL,               0},
};

const DebugRegs ifx_ssc_debug_regs = {
    .regs = ssc_regs,
    .count = ARRAY_SIZE(ssc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
