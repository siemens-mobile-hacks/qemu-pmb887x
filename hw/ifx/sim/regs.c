#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField sim_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField sim_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField sim_con_fields[] = {
    {"INCON",       SIM_CON_INCON,      SIM_CON_INCON_SHIFT,    NULL,   0},
    {"SIMT0",       SIM_CON_SIMT0,      SIM_CON_SIMT0_SHIFT,    NULL,   0},
    {"SIMIOL",      SIM_CON_SIMIOL,     SIM_CON_SIMIOL_SHIFT,   NULL,   0},
    {"SIMEN",       SIM_CON_SIMEN,      SIM_CON_SIMEN_SHIFT,    NULL,   0},
    {"SIMVCC",      SIM_CON_SIMVCC,     SIM_CON_SIMVCC_SHIFT,   NULL,   0},
    {"SIMRST",      SIM_CON_SIMRST,     SIM_CON_SIMRST_SHIFT,   NULL,   0},
    {"ERROFF",      SIM_CON_ERROFF,     SIM_CON_ERROFF_SHIFT,   NULL,   0},
    {"RPTOFF",      SIM_CON_RPTOFF,     SIM_CON_RPTOFF_SHIFT,   NULL,   0},
    {"APDWN",       SIM_CON_APDWN,      SIM_CON_APDWN_SHIFT,    NULL,   0},
    {"SIMPDWN",     SIM_CON_SIMPDWN,    SIM_CON_SIMPDWN_SHIFT,  NULL,   0},
    {"SIMON",       SIM_CON_SIMON,      SIM_CON_SIMON_SHIFT,    NULL,   0},
    {"CLKSEL",      SIM_CON_CLKSEL,     SIM_CON_CLKSEL_SHIFT,   NULL,   0},
    {"CLKHIGH",     SIM_CON_CLKHIGH,    SIM_CON_CLKHIGH_SHIFT,  NULL,   0},
    {"UARTON",      SIM_CON_UARTON,     SIM_CON_UARTON_SHIFT,   NULL,   0},
    {"SMCSWACT",    SIM_CON_SMCSWACT,   SIM_CON_SMCSWACT_SHIFT, NULL,   0},
    {"SIMT1",       SIM_CON_SIMT1,      SIM_CON_SIMT1_SHIFT,    NULL,   0},
};

static const DebugRegField sim_brf_fields[] = {
    {"BRF", SIM_BRF_BRF,    SIM_BRF_BRF_SHIFT,  NULL,   0},
};

static const DebugRegField sim_stat_fields[] = {
    {"UARTOK",      SIM_STAT_UARTOK,    SIM_STAT_UARTOK_SHIFT,      NULL,   0},
    {"PARINT",      SIM_STAT_PARINT,    SIM_STAT_PARINT_SHIFT,      NULL,   0},
    {"OVRRUN",      SIM_STAT_OVRRUN,    SIM_STAT_OVRRUN_SHIFT,      NULL,   0},
    {"T0END",       SIM_STAT_T0END,     SIM_STAT_T0END_SHIFT,       NULL,   0},
    {"SIMDET",      SIM_STAT_SIMDET,    SIM_STAT_SIMDET_SHIFT,      NULL,   0},
    {"CHTIMEOUT",   SIM_STAT_CHTIMEOUT, SIM_STAT_CHTIMEOUT_SHIFT,   NULL,   0},
    {"UNK6",        SIM_STAT_UNK6,      SIM_STAT_UNK6_SHIFT,        NULL,   0},
    {"UNK7",        SIM_STAT_UNK7,      SIM_STAT_UNK7_SHIFT,        NULL,   0},
    {"UNK8",        SIM_STAT_UNK8,      SIM_STAT_UNK8_SHIFT,        NULL,   0},
};

static const DebugRegField sim_irqen_fields[] = {
    {"ENOKINT",     SIM_IRQEN_ENOKINT,      SIM_IRQEN_ENOKINT_SHIFT,    NULL,   0},
    {"ENPAR",       SIM_IRQEN_ENPAR,        SIM_IRQEN_ENPAR_SHIFT,      NULL,   0},
    {"ENOVR",       SIM_IRQEN_ENOVR,        SIM_IRQEN_ENOVR_SHIFT,      NULL,   0},
    {"ENT0END",     SIM_IRQEN_ENT0END,      SIM_IRQEN_ENT0END_SHIFT,    NULL,   0},
    {"ENCHTIMER",   SIM_IRQEN_ENCHTIMER,    SIM_IRQEN_ENCHTIMER_SHIFT,  NULL,   0},
    {"ENBWTTIMER",  SIM_IRQEN_ENBWTTIMER,   SIM_IRQEN_ENBWTTIMER_SHIFT, NULL,   0},
    {"UNK6",        SIM_IRQEN_UNK6,         SIM_IRQEN_UNK6_SHIFT,       NULL,   0},
};

static const DebugRegField sim_rxspc_fields[] = {
    {"RXSPC",   SIM_RXSPC_RXSPC,    SIM_RXSPC_RXSPC_SHIFT,  NULL,   0},
};

static const DebugRegField sim_txspc_fields[] = {
    {"TXSPC",   SIM_TXSPC_TXSPC,    SIM_TXSPC_TXSPC_SHIFT,  NULL,   0},
};

static const DebugRegField sim_chtimer_fields[] = {
    {"CHTIMER", SIM_CHTIMER_CHTIMER,    SIM_CHTIMER_CHTIMER_SHIFT,  NULL,   0},
};

static const DebugRegField sim_unk3c_fields[] = {
    {"VALUE",   SIM_UNK3C_VALUE,    SIM_UNK3C_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField sim_unk40_fields[] = {
    {"VALUE",   SIM_UNK40_VALUE,    SIM_UNK40_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField sim_bwt_fields[] = {
    {"BWT", SIM_BWT_BWT,    SIM_BWT_BWT_SHIFT,  NULL,   0},
};

static const DebugRegField sim_txb_fields[] = {
    {"VALUE",   SIM_TXB_VALUE,  SIM_TXB_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField sim_rxb_fields[] = {
    {"VALUE",   SIM_RXB_VALUE,  SIM_RXB_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField sim_ins_fields[] = {
    {"INS",     SIM_INS_INS,    SIM_INS_INS_SHIFT,      NULL,   0},
    {"INSDIR",  SIM_INS_INSDIR, SIM_INS_INSDIR_SHIFT,   NULL,   0},
};

static const DebugRegField sim_p3_fields[] = {
    {"P3",  SIM_P3_P3,  SIM_P3_P3_SHIFT,    NULL,   0},
};

static const DebugRegField sim_sw1_fields[] = {
    {"SW1", SIM_SW1_SW1,    SIM_SW1_SW1_SHIFT,  NULL,   0},
};

static const DebugRegField sim_sw2_fields[] = {
    {"SW2", SIM_SW2_SW2,    SIM_SW2_SW2_SHIFT,  NULL,   0},
};

static const DebugRegField sim_imsc_fields[] = {
    {"ERR", SIM_IMSC_ERR,   SIM_IMSC_ERR_SHIFT, NULL,   0},
    {"IN",  SIM_IMSC_IN,    SIM_IMSC_IN_SHIFT,  NULL,   0},
    {"OK",  SIM_IMSC_OK,    SIM_IMSC_OK_SHIFT,  NULL,   0},
};

static const DebugRegField sim_ris_fields[] = {
    {"ERR", SIM_RIS_ERR,    SIM_RIS_ERR_SHIFT,  NULL,   0},
    {"IN",  SIM_RIS_IN,     SIM_RIS_IN_SHIFT,   NULL,   0},
    {"OK",  SIM_RIS_OK,     SIM_RIS_OK_SHIFT,   NULL,   0},
};

static const DebugRegField sim_mis_fields[] = {
    {"ERR", SIM_MIS_ERR,    SIM_MIS_ERR_SHIFT,  NULL,   0},
    {"IN",  SIM_MIS_IN,     SIM_MIS_IN_SHIFT,   NULL,   0},
    {"OK",  SIM_MIS_OK,     SIM_MIS_OK_SHIFT,   NULL,   0},
};

static const DebugRegField sim_icr_fields[] = {
    {"ERR", SIM_ICR_ERR,    SIM_ICR_ERR_SHIFT,  NULL,   0},
    {"IN",  SIM_ICR_IN,     SIM_ICR_IN_SHIFT,   NULL,   0},
    {"OK",  SIM_ICR_OK,     SIM_ICR_OK_SHIFT,   NULL,   0},
};

static const DebugRegField sim_isr_fields[] = {
    {"ERR", SIM_ISR_ERR,    SIM_ISR_ERR_SHIFT,  NULL,   0},
    {"IN",  SIM_ISR_IN,     SIM_ISR_IN_SHIFT,   NULL,   0},
    {"OK",  SIM_ISR_OK,     SIM_ISR_OK_SHIFT,   NULL,   0},
};

static const DebugRegField sim_dmae_fields[] = {
    {"OK",  SIM_DMAE_OK,    SIM_DMAE_OK_SHIFT,  NULL,   0},
};

static const DebugReg sim_regs[] = {
    {"CLC",     SIM_CLC,        sim_clc_fields,     ARRAY_SIZE(sim_clc_fields)},
    {"ID",      SIM_ID,         sim_id_fields,      ARRAY_SIZE(sim_id_fields)},
    {"CON",     SIM_CON,        sim_con_fields,     ARRAY_SIZE(sim_con_fields)},
    {"BRF",     SIM_BRF,        sim_brf_fields,     ARRAY_SIZE(sim_brf_fields)},
    {"STAT",    SIM_STAT,       sim_stat_fields,    ARRAY_SIZE(sim_stat_fields)},
    {"IRQEN",   SIM_IRQEN,      sim_irqen_fields,   ARRAY_SIZE(sim_irqen_fields)},
    {"RXSPC",   SIM_RXSPC,      sim_rxspc_fields,   ARRAY_SIZE(sim_rxspc_fields)},
    {"TXSPC",   SIM_TXSPC,      sim_txspc_fields,   ARRAY_SIZE(sim_txspc_fields)},
    {"CHTIMER", SIM_CHTIMER,    sim_chtimer_fields, ARRAY_SIZE(sim_chtimer_fields)},
    {"UNK3C",   SIM_UNK3C,      sim_unk3c_fields,   ARRAY_SIZE(sim_unk3c_fields)},
    {"UNK40",   SIM_UNK40,      sim_unk40_fields,   ARRAY_SIZE(sim_unk40_fields)},
    {"BWT",     SIM_BWT,        sim_bwt_fields,     ARRAY_SIZE(sim_bwt_fields)},
    {"TXB",     SIM_TXB,        sim_txb_fields,     ARRAY_SIZE(sim_txb_fields)},
    {"RXB",     SIM_RXB,        sim_rxb_fields,     ARRAY_SIZE(sim_rxb_fields)},
    {"INS",     SIM_INS,        sim_ins_fields,     ARRAY_SIZE(sim_ins_fields)},
    {"P3",      SIM_P3,         sim_p3_fields,      ARRAY_SIZE(sim_p3_fields)},
    {"SW1",     SIM_SW1,        sim_sw1_fields,     ARRAY_SIZE(sim_sw1_fields)},
    {"SW2",     SIM_SW2,        sim_sw2_fields,     ARRAY_SIZE(sim_sw2_fields)},
    {"IMSC",    SIM_IMSC,       sim_imsc_fields,    ARRAY_SIZE(sim_imsc_fields)},
    {"RIS",     SIM_RIS,        sim_ris_fields,     ARRAY_SIZE(sim_ris_fields)},
    {"MIS",     SIM_MIS,        sim_mis_fields,     ARRAY_SIZE(sim_mis_fields)},
    {"ICR",     SIM_ICR,        sim_icr_fields,     ARRAY_SIZE(sim_icr_fields)},
    {"ISR",     SIM_ISR,        sim_isr_fields,     ARRAY_SIZE(sim_isr_fields)},
    {"DMAE",    SIM_DMAE,       sim_dmae_fields,    ARRAY_SIZE(sim_dmae_fields)},
};

const DebugRegs ifx_sim_debug_regs = {
    .regs = sim_regs,
    .count = ARRAY_SIZE(sim_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
