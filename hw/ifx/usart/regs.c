#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField usart_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField usart_pisel_fields[] = {
    {"RIS", USART_PISEL_RIS,    USART_PISEL_RIS_SHIFT,  NULL,   0},
};

static const DebugRegField usart_id_fields[] = {
    {"REV",     USART_ID_REV,       USART_ID_REV_SHIFT,     NULL,   0},
    {"CFG",     USART_ID_CFG,       USART_ID_CFG_SHIFT,     NULL,   0},
    {"NUMBER",  USART_ID_NUMBER,    USART_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue usart_usart_con_m_values[] = {
    {"SYNC_8BIT",           USART_CON_M_SYNC_8BIT},
    {"ASYNC_8BIT",          USART_CON_M_ASYNC_8BIT},
    {"ASYNC_IRDA_8BIT",     USART_CON_M_ASYNC_IRDA_8BIT},
    {"ASYNC_PARITY_7BIT",   USART_CON_M_ASYNC_PARITY_7BIT},
    {"ASYNC_9BIT",          USART_CON_M_ASYNC_9BIT},
    {"ASYNC_WAKE_UP_8BIT",  USART_CON_M_ASYNC_WAKE_UP_8BIT},
    {"ASYNC_PARITY_8BIT",   USART_CON_M_ASYNC_PARITY_8BIT},
};

static const DebugRegValue usart_usart_con_stp_values[] = {
    {"ONE", USART_CON_STP_ONE},
    {"TWO", USART_CON_STP_TWO},
};

static const DebugRegValue usart_usart_con_brs_values[] = {
    {"DIV2",    USART_CON_BRS_DIV2},
    {"DIV3",    USART_CON_BRS_DIV3},
};

static const DebugRegField usart_con_fields[] = {
    {"M",       USART_CON_M,        USART_CON_M_SHIFT,      usart_usart_con_m_values,   ARRAY_SIZE(usart_usart_con_m_values)},
    {"STP",     USART_CON_STP,      USART_CON_STP_SHIFT,    usart_usart_con_stp_values, ARRAY_SIZE(usart_usart_con_stp_values)},
    {"REN",     USART_CON_REN,      USART_CON_REN_SHIFT,    NULL,                       0},
    {"PEN",     USART_CON_PEN,      USART_CON_PEN_SHIFT,    NULL,                       0},
    {"FEN",     USART_CON_FEN,      USART_CON_FEN_SHIFT,    NULL,                       0},
    {"OEN",     USART_CON_OEN,      USART_CON_OEN_SHIFT,    NULL,                       0},
    {"PE",      USART_CON_PE,       USART_CON_PE_SHIFT,     NULL,                       0},
    {"FE",      USART_CON_FE,       USART_CON_FE_SHIFT,     NULL,                       0},
    {"OE",      USART_CON_OE,       USART_CON_OE_SHIFT,     NULL,                       0},
    {"FDE",     USART_CON_FDE,      USART_CON_FDE_SHIFT,    NULL,                       0},
    {"ODD",     USART_CON_ODD,      USART_CON_ODD_SHIFT,    NULL,                       0},
    {"BRS",     USART_CON_BRS,      USART_CON_BRS_SHIFT,    usart_usart_con_brs_values, ARRAY_SIZE(usart_usart_con_brs_values)},
    {"LB",      USART_CON_LB,       USART_CON_LB_SHIFT,     NULL,                       0},
    {"CON_R",   USART_CON_CON_R,    USART_CON_CON_R_SHIFT,  NULL,                       0},
};

static const DebugRegField usart_bg_fields[] = {
    {"BR_VALUE",    USART_BG_BR_VALUE,  USART_BG_BR_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField usart_fdv_fields[] = {
    {"FD_VALUE",    USART_FDV_FD_VALUE, USART_FDV_FD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegValue usart_usart_pmw_irpw_values[] = {
    {"BIT_TIME_3_16",   USART_PMW_IRPW_BIT_TIME_3_16},
    {"PW_VALUE",        USART_PMW_IRPW_PW_VALUE},
};

static const DebugRegField usart_pmw_fields[] = {
    {"PW_VALUE",    USART_PMW_PW_VALUE, USART_PMW_PW_VALUE_SHIFT,   NULL,                           0},
    {"IRPW",        USART_PMW_IRPW,     USART_PMW_IRPW_SHIFT,       usart_usart_pmw_irpw_values,    ARRAY_SIZE(usart_usart_pmw_irpw_values)},
};

static const DebugRegField usart_txb_fields[] = {
    {"TD_VALUE",    USART_TXB_TD_VALUE, USART_TXB_TD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usart_rxb_fields[] = {
    {"RD_VALUE",    USART_RXB_RD_VALUE, USART_RXB_RD_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usart_abcon_fields[] = {
    {"ABEN",                USART_ABCON_ABEN,               USART_ABCON_ABEN_SHIFT,             NULL,   0},
    {"AUREN",               USART_ABCON_AUREN,              USART_ABCON_AUREN_SHIFT,            NULL,   0},
    {"ABSTEN",              USART_ABCON_ABSTEN,             USART_ABCON_ABSTEN_SHIFT,           NULL,   0},
    {"ABDETEN",             USART_ABCON_ABDETEN,            USART_ABCON_ABDETEN_SHIFT,          NULL,   0},
    {"FCDETEN",             USART_ABCON_FCDETEN,            USART_ABCON_FCDETEN_SHIFT,          NULL,   0},
    {"ABEM_ECHO_DET",       USART_ABCON_ABEM_ECHO_DET,      USART_ABCON_ABEM_ECHO_DET_SHIFT,    NULL,   0},
    {"ABEM_ECHO_ALWAYS",    USART_ABCON_ABEM_ECHO_ALWAYS,   USART_ABCON_ABEM_ECHO_ALWAYS_SHIFT, NULL,   0},
    {"TXINV",               USART_ABCON_TXINV,              USART_ABCON_TXINV_SHIFT,            NULL,   0},
    {"RXINV",               USART_ABCON_RXINV,              USART_ABCON_RXINV_SHIFT,            NULL,   0},
};

static const DebugRegField usart_abstat_fields[] = {
    {"FCSDET",  USART_ABSTAT_FCSDET,    USART_ABSTAT_FCSDET_SHIFT,  NULL,   0},
    {"FCCDET",  USART_ABSTAT_FCCDET,    USART_ABSTAT_FCCDET_SHIFT,  NULL,   0},
    {"SCSDET",  USART_ABSTAT_SCSDET,    USART_ABSTAT_SCSDET_SHIFT,  NULL,   0},
    {"SCCDET",  USART_ABSTAT_SCCDET,    USART_ABSTAT_SCCDET_SHIFT,  NULL,   0},
    {"DETWAIT", USART_ABSTAT_DETWAIT,   USART_ABSTAT_DETWAIT_SHIFT, NULL,   0},
};

static const DebugRegField usart_rxfcon_fields[] = {
    {"RXFEN",   USART_RXFCON_RXFEN,     USART_RXFCON_RXFEN_SHIFT,   NULL,   0},
    {"RXFFLU",  USART_RXFCON_RXFFLU,    USART_RXFCON_RXFFLU_SHIFT,  NULL,   0},
    {"RXTMEN",  USART_RXFCON_RXTMEN,    USART_RXFCON_RXTMEN_SHIFT,  NULL,   0},
    {"RXFITL",  USART_RXFCON_RXFITL,    USART_RXFCON_RXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField usart_txfcon_fields[] = {
    {"TXFEN",   USART_TXFCON_TXFEN,     USART_TXFCON_TXFEN_SHIFT,   NULL,   0},
    {"TXFFLU",  USART_TXFCON_TXFFLU,    USART_TXFCON_TXFFLU_SHIFT,  NULL,   0},
    {"TXTMEN",  USART_TXFCON_TXTMEN,    USART_TXFCON_TXTMEN_SHIFT,  NULL,   0},
    {"TXFITL",  USART_TXFCON_TXFITL,    USART_TXFCON_TXFITL_SHIFT,  NULL,   0},
};

static const DebugRegField usart_fstat_fields[] = {
    {"RXFFL",   USART_FSTAT_RXFFL,  USART_FSTAT_RXFFL_SHIFT,    NULL,   0},
    {"TXFFL",   USART_FSTAT_TXFFL,  USART_FSTAT_TXFFL_SHIFT,    NULL,   0},
};

static const DebugRegField usart_whbcon_fields[] = {
    {"CLRREN",  USART_WHBCON_CLRREN,    USART_WHBCON_CLRREN_SHIFT,  NULL,   0},
    {"SETREN",  USART_WHBCON_SETREN,    USART_WHBCON_SETREN_SHIFT,  NULL,   0},
    {"CLRPE",   USART_WHBCON_CLRPE,     USART_WHBCON_CLRPE_SHIFT,   NULL,   0},
    {"CLRFE",   USART_WHBCON_CLRFE,     USART_WHBCON_CLRFE_SHIFT,   NULL,   0},
    {"CLROE",   USART_WHBCON_CLROE,     USART_WHBCON_CLROE_SHIFT,   NULL,   0},
    {"SETPE",   USART_WHBCON_SETPE,     USART_WHBCON_SETPE_SHIFT,   NULL,   0},
    {"SETFE",   USART_WHBCON_SETFE,     USART_WHBCON_SETFE_SHIFT,   NULL,   0},
    {"SETOE",   USART_WHBCON_SETOE,     USART_WHBCON_SETOE_SHIFT,   NULL,   0},
};

static const DebugRegField usart_whbabcon_fields[] = {
    {"CLRABEN", USART_WHBABCON_CLRABEN, USART_WHBABCON_CLRABEN_SHIFT,   NULL,   0},
    {"SETABEN", USART_WHBABCON_SETABEN, USART_WHBABCON_SETABEN_SHIFT,   NULL,   0},
};

static const DebugRegField usart_whbabstat_fields[] = {
    {"CLRFCSDET",   USART_WHBABSTAT_CLRFCSDET,  USART_WHBABSTAT_CLRFCSDET_SHIFT,    NULL,   0},
    {"CLRFCCDET",   USART_WHBABSTAT_CLRFCCDET,  USART_WHBABSTAT_CLRFCCDET_SHIFT,    NULL,   0},
    {"CLRSCSDET",   USART_WHBABSTAT_CLRSCSDET,  USART_WHBABSTAT_CLRSCSDET_SHIFT,    NULL,   0},
    {"CLRSCCDET",   USART_WHBABSTAT_CLRSCCDET,  USART_WHBABSTAT_CLRSCCDET_SHIFT,    NULL,   0},
    {"CLRDETWAIT",  USART_WHBABSTAT_CLRDETWAIT, USART_WHBABSTAT_CLRDETWAIT_SHIFT,   NULL,   0},
    {"SETFCSDET",   USART_WHBABSTAT_SETFCSDET,  USART_WHBABSTAT_SETFCSDET_SHIFT,    NULL,   0},
    {"SETFCCDET",   USART_WHBABSTAT_SETFCCDET,  USART_WHBABSTAT_SETFCCDET_SHIFT,    NULL,   0},
    {"SETSCSDET",   USART_WHBABSTAT_SETSCSDET,  USART_WHBABSTAT_SETSCSDET_SHIFT,    NULL,   0},
    {"SETSCCDET",   USART_WHBABSTAT_SETSCCDET,  USART_WHBABSTAT_SETSCCDET_SHIFT,    NULL,   0},
    {"SETDETWAIT",  USART_WHBABSTAT_SETDETWAIT, USART_WHBABSTAT_SETDETWAIT_SHIFT,   NULL,   0},
};

static const DebugRegField usart_fccon_fields[] = {
    {"RTSEN",       USART_FCCON_RTSEN,          USART_FCCON_RTSEN_SHIFT,        NULL,   0},
    {"CTSEN",       USART_FCCON_CTSEN,          USART_FCCON_CTSEN_SHIFT,        NULL,   0},
    {"RTS",         USART_FCCON_RTS,            USART_FCCON_RTS_SHIFT,          NULL,   0},
    {"RTS_TRIGGER", USART_FCCON_RTS_TRIGGER,    USART_FCCON_RTS_TRIGGER_SHIFT,  NULL,   0},
};

static const DebugRegField usart_fcstat_fields[] = {
    {"CTS", USART_FCSTAT_CTS,   USART_FCSTAT_CTS_SHIFT, NULL,   0},
};

static const DebugRegField usart_imsc_fields[] = {
    {"TX",      USART_IMSC_TX,      USART_IMSC_TX_SHIFT,        NULL,   0},
    {"TB",      USART_IMSC_TB,      USART_IMSC_TB_SHIFT,        NULL,   0},
    {"RX",      USART_IMSC_RX,      USART_IMSC_RX_SHIFT,        NULL,   0},
    {"ERR",     USART_IMSC_ERR,     USART_IMSC_ERR_SHIFT,       NULL,   0},
    {"ABSTART", USART_IMSC_ABSTART, USART_IMSC_ABSTART_SHIFT,   NULL,   0},
    {"ABDET",   USART_IMSC_ABDET,   USART_IMSC_ABDET_SHIFT,     NULL,   0},
    {"CTS",     USART_IMSC_CTS,     USART_IMSC_CTS_SHIFT,       NULL,   0},
    {"TMO",     USART_IMSC_TMO,     USART_IMSC_TMO_SHIFT,       NULL,   0},
};

static const DebugRegField usart_ris_fields[] = {
    {"TX",      USART_RIS_TX,       USART_RIS_TX_SHIFT,         NULL,   0},
    {"TB",      USART_RIS_TB,       USART_RIS_TB_SHIFT,         NULL,   0},
    {"RX",      USART_RIS_RX,       USART_RIS_RX_SHIFT,         NULL,   0},
    {"ERR",     USART_RIS_ERR,      USART_RIS_ERR_SHIFT,        NULL,   0},
    {"ABSTART", USART_RIS_ABSTART,  USART_RIS_ABSTART_SHIFT,    NULL,   0},
    {"ABDET",   USART_RIS_ABDET,    USART_RIS_ABDET_SHIFT,      NULL,   0},
    {"CTS",     USART_RIS_CTS,      USART_RIS_CTS_SHIFT,        NULL,   0},
    {"TMO",     USART_RIS_TMO,      USART_RIS_TMO_SHIFT,        NULL,   0},
};

static const DebugRegField usart_mis_fields[] = {
    {"TX",      USART_MIS_TX,       USART_MIS_TX_SHIFT,         NULL,   0},
    {"TB",      USART_MIS_TB,       USART_MIS_TB_SHIFT,         NULL,   0},
    {"RX",      USART_MIS_RX,       USART_MIS_RX_SHIFT,         NULL,   0},
    {"ERR",     USART_MIS_ERR,      USART_MIS_ERR_SHIFT,        NULL,   0},
    {"ABSTART", USART_MIS_ABSTART,  USART_MIS_ABSTART_SHIFT,    NULL,   0},
    {"ABDET",   USART_MIS_ABDET,    USART_MIS_ABDET_SHIFT,      NULL,   0},
    {"CTS",     USART_MIS_CTS,      USART_MIS_CTS_SHIFT,        NULL,   0},
    {"TMO",     USART_MIS_TMO,      USART_MIS_TMO_SHIFT,        NULL,   0},
};

static const DebugRegField usart_icr_fields[] = {
    {"TX",      USART_ICR_TX,       USART_ICR_TX_SHIFT,         NULL,   0},
    {"TB",      USART_ICR_TB,       USART_ICR_TB_SHIFT,         NULL,   0},
    {"RX",      USART_ICR_RX,       USART_ICR_RX_SHIFT,         NULL,   0},
    {"ERR",     USART_ICR_ERR,      USART_ICR_ERR_SHIFT,        NULL,   0},
    {"ABSTART", USART_ICR_ABSTART,  USART_ICR_ABSTART_SHIFT,    NULL,   0},
    {"ABDET",   USART_ICR_ABDET,    USART_ICR_ABDET_SHIFT,      NULL,   0},
    {"CTS",     USART_ICR_CTS,      USART_ICR_CTS_SHIFT,        NULL,   0},
    {"TMO",     USART_ICR_TMO,      USART_ICR_TMO_SHIFT,        NULL,   0},
};

static const DebugRegField usart_isr_fields[] = {
    {"TX",      USART_ISR_TX,       USART_ISR_TX_SHIFT,         NULL,   0},
    {"TB",      USART_ISR_TB,       USART_ISR_TB_SHIFT,         NULL,   0},
    {"RX",      USART_ISR_RX,       USART_ISR_RX_SHIFT,         NULL,   0},
    {"ERR",     USART_ISR_ERR,      USART_ISR_ERR_SHIFT,        NULL,   0},
    {"ABSTART", USART_ISR_ABSTART,  USART_ISR_ABSTART_SHIFT,    NULL,   0},
    {"ABDET",   USART_ISR_ABDET,    USART_ISR_ABDET_SHIFT,      NULL,   0},
    {"CTS",     USART_ISR_CTS,      USART_ISR_CTS_SHIFT,        NULL,   0},
    {"TMO",     USART_ISR_TMO,      USART_ISR_TMO_SHIFT,        NULL,   0},
};

static const DebugRegField usart_dmae_fields[] = {
    {"TX",  USART_DMAE_TX,  USART_DMAE_TX_SHIFT,    NULL,   0},
    {"RX",  USART_DMAE_RX,  USART_DMAE_RX_SHIFT,    NULL,   0},
};

static const DebugRegField usart_tmo_fields[] = {
    {"TMO", USART_TMO_TMO,  USART_TMO_TMO_SHIFT,    NULL,   0},
};

static const DebugReg usart_regs[] = {
    {"CLC",         USART_CLC,          usart_clc_fields,       ARRAY_SIZE(usart_clc_fields)},
    {"PISEL",       USART_PISEL,        usart_pisel_fields,     ARRAY_SIZE(usart_pisel_fields)},
    {"ID",          USART_ID,           usart_id_fields,        ARRAY_SIZE(usart_id_fields)},
    {"CON",         USART_CON,          usart_con_fields,       ARRAY_SIZE(usart_con_fields)},
    {"BG",          USART_BG,           usart_bg_fields,        ARRAY_SIZE(usart_bg_fields)},
    {"FDV",         USART_FDV,          usart_fdv_fields,       ARRAY_SIZE(usart_fdv_fields)},
    {"PMW",         USART_PMW,          usart_pmw_fields,       ARRAY_SIZE(usart_pmw_fields)},
    {"TXB",         USART_TXB,          usart_txb_fields,       ARRAY_SIZE(usart_txb_fields)},
    {"RXB",         USART_RXB,          usart_rxb_fields,       ARRAY_SIZE(usart_rxb_fields)},
    {"ABCON",       USART_ABCON,        usart_abcon_fields,     ARRAY_SIZE(usart_abcon_fields)},
    {"ABSTAT",      USART_ABSTAT,       usart_abstat_fields,    ARRAY_SIZE(usart_abstat_fields)},
    {"RXFCON",      USART_RXFCON,       usart_rxfcon_fields,    ARRAY_SIZE(usart_rxfcon_fields)},
    {"TXFCON",      USART_TXFCON,       usart_txfcon_fields,    ARRAY_SIZE(usart_txfcon_fields)},
    {"FSTAT",       USART_FSTAT,        usart_fstat_fields,     ARRAY_SIZE(usart_fstat_fields)},
    {"WHBCON",      USART_WHBCON,       usart_whbcon_fields,    ARRAY_SIZE(usart_whbcon_fields)},
    {"WHBABCON",    USART_WHBABCON,     usart_whbabcon_fields,  ARRAY_SIZE(usart_whbabcon_fields)},
    {"WHBABSTAT",   USART_WHBABSTAT,    usart_whbabstat_fields, ARRAY_SIZE(usart_whbabstat_fields)},
    {"FCCON",       USART_FCCON,        usart_fccon_fields,     ARRAY_SIZE(usart_fccon_fields)},
    {"FCSTAT",      USART_FCSTAT,       usart_fcstat_fields,    ARRAY_SIZE(usart_fcstat_fields)},
    {"IMSC",        USART_IMSC,         usart_imsc_fields,      ARRAY_SIZE(usart_imsc_fields)},
    {"RIS",         USART_RIS,          usart_ris_fields,       ARRAY_SIZE(usart_ris_fields)},
    {"MIS",         USART_MIS,          usart_mis_fields,       ARRAY_SIZE(usart_mis_fields)},
    {"ICR",         USART_ICR,          usart_icr_fields,       ARRAY_SIZE(usart_icr_fields)},
    {"ISR",         USART_ISR,          usart_isr_fields,       ARRAY_SIZE(usart_isr_fields)},
    {"DMAE",        USART_DMAE,         usart_dmae_fields,      ARRAY_SIZE(usart_dmae_fields)},
    {"TMO",         USART_TMO,          usart_tmo_fields,       ARRAY_SIZE(usart_tmo_fields)},
};

const DebugRegs ifx_usart_debug_regs = {
    .regs = usart_regs,
    .count = ARRAY_SIZE(usart_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
