#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mmicif_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue mmicif_mmicif_config_burst_clk_values[] = {
    {"2",   MMICIF_CONFIG_BURST_CLK_2},
    {"4",   MMICIF_CONFIG_BURST_CLK_4},
};

static const DebugRegField mmicif_config_fields[] = {
    {"BURST_CLK",   MMICIF_CONFIG_BURST_CLK,    MMICIF_CONFIG_BURST_CLK_SHIFT,  mmicif_mmicif_config_burst_clk_values,  ARRAY_SIZE(mmicif_mmicif_config_burst_clk_values)},
    {"RX_EN",       MMICIF_CONFIG_RX_EN,        MMICIF_CONFIG_RX_EN_SHIFT,      NULL,                                   0},
    {"PADS",        MMICIF_CONFIG_PADS,         MMICIF_CONFIG_PADS_SHIFT,       NULL,                                   0},
    {"BURST_ADDR",  MMICIF_CONFIG_BURST_ADDR,   MMICIF_CONFIG_BURST_ADDR_SHIFT, NULL,                                   0},
};

static const DebugRegField mmicif_dmapace_fields[] = {
    {"INTERVAL",    MMICIF_DMAPACE_INTERVAL,    MMICIF_DMAPACE_INTERVAL_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_timeout_fields[] = {
    {"CYCLES",  MMICIF_TIMEOUT_CYCLES,  MMICIF_TIMEOUT_CYCLES_SHIFT,    NULL,   0},
};

static const DebugRegValue mmicif_mmicif_fifocfg_rxbs_values[] = {
    {"1_WORD",  MMICIF_FIFOCFG_RXBS_1_WORD},
    {"2_WORD",  MMICIF_FIFOCFG_RXBS_2_WORD},
    {"4_WORD",  MMICIF_FIFOCFG_RXBS_4_WORD},
};

static const DebugRegValue mmicif_mmicif_fifocfg_txbs_values[] = {
    {"1_WORD",  MMICIF_FIFOCFG_TXBS_1_WORD},
    {"2_WORD",  MMICIF_FIFOCFG_TXBS_2_WORD},
    {"4_WORD",  MMICIF_FIFOCFG_TXBS_4_WORD},
};

static const DebugRegValue mmicif_mmicif_fifocfg_rxfa_values[] = {
    {"1",   MMICIF_FIFOCFG_RXFA_1},
    {"2",   MMICIF_FIFOCFG_RXFA_2},
    {"4",   MMICIF_FIFOCFG_RXFA_4},
};

static const DebugRegValue mmicif_mmicif_fifocfg_txfa_values[] = {
    {"1",   MMICIF_FIFOCFG_TXFA_1},
    {"2",   MMICIF_FIFOCFG_TXFA_2},
    {"4",   MMICIF_FIFOCFG_TXFA_4},
};

static const DebugRegField mmicif_fifocfg_fields[] = {
    {"RXBS",    MMICIF_FIFOCFG_RXBS,    MMICIF_FIFOCFG_RXBS_SHIFT,  mmicif_mmicif_fifocfg_rxbs_values,  ARRAY_SIZE(mmicif_mmicif_fifocfg_rxbs_values)},
    {"TXBS",    MMICIF_FIFOCFG_TXBS,    MMICIF_FIFOCFG_TXBS_SHIFT,  mmicif_mmicif_fifocfg_txbs_values,  ARRAY_SIZE(mmicif_mmicif_fifocfg_txbs_values)},
    {"RXFA",    MMICIF_FIFOCFG_RXFA,    MMICIF_FIFOCFG_RXFA_SHIFT,  mmicif_mmicif_fifocfg_rxfa_values,  ARRAY_SIZE(mmicif_mmicif_fifocfg_rxfa_values)},
    {"TXFA",    MMICIF_FIFOCFG_TXFA,    MMICIF_FIFOCFG_TXFA_SHIFT,  mmicif_mmicif_fifocfg_txfa_values,  ARRAY_SIZE(mmicif_mmicif_fifocfg_txfa_values)},
    {"RXFC",    MMICIF_FIFOCFG_RXFC,    MMICIF_FIFOCFG_RXFC_SHIFT,  NULL,                               0},
    {"TXFC",    MMICIF_FIFOCFG_TXFC,    MMICIF_FIFOCFG_TXFC_SHIFT,  NULL,                               0},
};

static const DebugRegField mmicif_mrpsctrl_fields[] = {
    {"MRPS",    MMICIF_MRPSCTRL_MRPS,   MMICIF_MRPSCTRL_MRPS_SHIFT, NULL,   0},
};

static const DebugRegField mmicif_rpsstat_fields[] = {
    {"RPS", MMICIF_RPSSTAT_RPS, MMICIF_RPSSTAT_RPS_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_tpsctrl_fields[] = {
    {"TPS", MMICIF_TPSCTRL_TPS, MMICIF_TPSCTRL_TPS_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_ffsstat_fields[] = {
    {"FFS", MMICIF_FFSSTAT_FFS, MMICIF_FFSSTAT_FFS_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_fifoaddr_fields[] = {
    {"ADDR",    MMICIF_FIFOADDR_ADDR,   MMICIF_FIFOADDR_ADDR_SHIFT, NULL,   0},
};

static const DebugRegValue mmicif_mmicif_buscon_portw_values[] = {
    {"16BIT",   MMICIF_BUSCON_PORTW_16BIT},
    {"8BIT",    MMICIF_BUSCON_PORTW_8BIT},
};

static const DebugRegValue mmicif_mmicif_buscon_burst_short_values[] = {
    {"BEATS2",  MMICIF_BUSCON_BURST_SHORT_BEATS2},
    {"SINGLE",  MMICIF_BUSCON_BURST_SHORT_SINGLE},
    {"BEATS4",  MMICIF_BUSCON_BURST_SHORT_BEATS4},
};

static const DebugRegValue mmicif_mmicif_buscon_burst_len_values[] = {
    {"BEATS2",  MMICIF_BUSCON_BURST_LEN_BEATS2},
    {"BEATS4",  MMICIF_BUSCON_BURST_LEN_BEATS4},
    {"BEATS8",  MMICIF_BUSCON_BURST_LEN_BEATS8},
};

static const DebugRegValue mmicif_mmicif_buscon_aux_out_values[] = {
    {"OFF",     MMICIF_BUSCON_AUX_OUT_OFF},
    {"CS",      MMICIF_BUSCON_AUX_OUT_CS},
    {"WR",      MMICIF_BUSCON_AUX_OUT_WR},
    {"DATA",    MMICIF_BUSCON_AUX_OUT_DATA},
};

static const DebugRegField mmicif_buscon_fields[] = {
    {"PORTW",       MMICIF_BUSCON_PORTW,        MMICIF_BUSCON_PORTW_SHIFT,          mmicif_mmicif_buscon_portw_values,          ARRAY_SIZE(mmicif_mmicif_buscon_portw_values)},
    {"BURST_EN",    MMICIF_BUSCON_BURST_EN,     MMICIF_BUSCON_BURST_EN_SHIFT,       NULL,                                       0},
    {"WAIT_EN",     MMICIF_BUSCON_WAIT_EN,      MMICIF_BUSCON_WAIT_EN_SHIFT,        NULL,                                       0},
    {"WAIT_SINGLE", MMICIF_BUSCON_WAIT_SINGLE,  MMICIF_BUSCON_WAIT_SINGLE_SHIFT,    NULL,                                       0},
    {"BURST_SLOW",  MMICIF_BUSCON_BURST_SLOW,   MMICIF_BUSCON_BURST_SLOW_SHIFT,     NULL,                                       0},
    {"BURST_SHORT", MMICIF_BUSCON_BURST_SHORT,  MMICIF_BUSCON_BURST_SHORT_SHIFT,    mmicif_mmicif_buscon_burst_short_values,    ARRAY_SIZE(mmicif_mmicif_buscon_burst_short_values)},
    {"BURST_LEN",   MMICIF_BUSCON_BURST_LEN,    MMICIF_BUSCON_BURST_LEN_SHIFT,      mmicif_mmicif_buscon_burst_len_values,      ARRAY_SIZE(mmicif_mmicif_buscon_burst_len_values)},
    {"AUX_OUT",     MMICIF_BUSCON_AUX_OUT,      MMICIF_BUSCON_AUX_OUT_SHIFT,        mmicif_mmicif_buscon_aux_out_values,        ARRAY_SIZE(mmicif_mmicif_buscon_aux_out_values)},
    {"WAITINV",     MMICIF_BUSCON_WAITINV,      MMICIF_BUSCON_WAITINV_SHIFT,        NULL,                                       0},
};

static const DebugRegField mmicif_tima_fields[] = {
    {"CYCLE",           MMICIF_TIMA_CYCLE,          MMICIF_TIMA_CYCLE_SHIFT,            NULL,   0},
    {"RD_SAMPLE",       MMICIF_TIMA_RD_SAMPLE,      MMICIF_TIMA_RD_SAMPLE_SHIFT,        NULL,   0},
    {"WR_DATA_START",   MMICIF_TIMA_WR_DATA_START,  MMICIF_TIMA_WR_DATA_START_SHIFT,    NULL,   0},
    {"WR_DATA_END",     MMICIF_TIMA_WR_DATA_END,    MMICIF_TIMA_WR_DATA_END_SHIFT,      NULL,   0},
};

static const DebugRegField mmicif_timb_fields[] = {
    {"AD_ADDR_START",   MMICIF_TIMB_AD_ADDR_START,  MMICIF_TIMB_AD_ADDR_START_SHIFT,    NULL,   0},
    {"AD_ADDR_END",     MMICIF_TIMB_AD_ADDR_END,    MMICIF_TIMB_AD_ADDR_END_SHIFT,      NULL,   0},
    {"ADDR_START",      MMICIF_TIMB_ADDR_START,     MMICIF_TIMB_ADDR_START_SHIFT,       NULL,   0},
};

static const DebugRegField mmicif_timc_fields[] = {
    {"CSACT",       MMICIF_TIMC_CSACT,      MMICIF_TIMC_CSACT_SHIFT,    NULL,   0},
    {"CSDEACT",     MMICIF_TIMC_CSDEACT,    MMICIF_TIMC_CSDEACT_SHIFT,  NULL,   0},
    {"CSINV",       MMICIF_TIMC_CSINV,      MMICIF_TIMC_CSINV_SHIFT,    NULL,   0},
    {"ADVACT",      MMICIF_TIMC_ADVACT,     MMICIF_TIMC_ADVACT_SHIFT,   NULL,   0},
    {"ADVDEACT",    MMICIF_TIMC_ADVDEACT,   MMICIF_TIMC_ADVDEACT_SHIFT, NULL,   0},
    {"ADVINV",      MMICIF_TIMC_ADVINV,     MMICIF_TIMC_ADVINV_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_timd_fields[] = {
    {"WRACT",   MMICIF_TIMD_WRACT,      MMICIF_TIMD_WRACT_SHIFT,    NULL,   0},
    {"WRDEACT", MMICIF_TIMD_WRDEACT,    MMICIF_TIMD_WRDEACT_SHIFT,  NULL,   0},
    {"WRINV",   MMICIF_TIMD_WRINV,      MMICIF_TIMD_WRINV_SHIFT,    NULL,   0},
    {"RDACT",   MMICIF_TIMD_RDACT,      MMICIF_TIMD_RDACT_SHIFT,    NULL,   0},
    {"RDDEACT", MMICIF_TIMD_RDDEACT,    MMICIF_TIMD_RDDEACT_SHIFT,  NULL,   0},
    {"RDINV",   MMICIF_TIMD_RDINV,      MMICIF_TIMD_RDINV_SHIFT,    NULL,   0},
};

static const DebugRegField mmicif_ris_fields[] = {
    {"LSREQ",   MMICIF_RIS_LSREQ,   MMICIF_RIS_LSREQ_SHIFT,     NULL,   0},
    {"SREQ",    MMICIF_RIS_SREQ,    MMICIF_RIS_SREQ_SHIFT,      NULL,   0},
    {"LBREQ",   MMICIF_RIS_LBREQ,   MMICIF_RIS_LBREQ_SHIFT,     NULL,   0},
    {"BREQ",    MMICIF_RIS_BREQ,    MMICIF_RIS_BREQ_SHIFT,      NULL,   0},
    {"TIMEOUT", MMICIF_RIS_TIMEOUT, MMICIF_RIS_TIMEOUT_SHIFT,   NULL,   0},
    {"TXF_OFL", MMICIF_RIS_TXF_OFL, MMICIF_RIS_TXF_OFL_SHIFT,   NULL,   0},
    {"RXF_UFL", MMICIF_RIS_RXF_UFL, MMICIF_RIS_RXF_UFL_SHIFT,   NULL,   0},
    {"UNK7",    MMICIF_RIS_UNK7,    MMICIF_RIS_UNK7_SHIFT,      NULL,   0},
};

static const DebugRegField mmicif_imsc_fields[] = {
    {"LSREQ",   MMICIF_IMSC_LSREQ,      MMICIF_IMSC_LSREQ_SHIFT,    NULL,   0},
    {"SREQ",    MMICIF_IMSC_SREQ,       MMICIF_IMSC_SREQ_SHIFT,     NULL,   0},
    {"LBREQ",   MMICIF_IMSC_LBREQ,      MMICIF_IMSC_LBREQ_SHIFT,    NULL,   0},
    {"BREQ",    MMICIF_IMSC_BREQ,       MMICIF_IMSC_BREQ_SHIFT,     NULL,   0},
    {"TIMEOUT", MMICIF_IMSC_TIMEOUT,    MMICIF_IMSC_TIMEOUT_SHIFT,  NULL,   0},
    {"TXF_OFL", MMICIF_IMSC_TXF_OFL,    MMICIF_IMSC_TXF_OFL_SHIFT,  NULL,   0},
    {"RXF_UFL", MMICIF_IMSC_RXF_UFL,    MMICIF_IMSC_RXF_UFL_SHIFT,  NULL,   0},
    {"UNK7",    MMICIF_IMSC_UNK7,       MMICIF_IMSC_UNK7_SHIFT,     NULL,   0},
};

static const DebugRegField mmicif_mis_fields[] = {
    {"LSREQ",   MMICIF_MIS_LSREQ,   MMICIF_MIS_LSREQ_SHIFT,     NULL,   0},
    {"SREQ",    MMICIF_MIS_SREQ,    MMICIF_MIS_SREQ_SHIFT,      NULL,   0},
    {"LBREQ",   MMICIF_MIS_LBREQ,   MMICIF_MIS_LBREQ_SHIFT,     NULL,   0},
    {"BREQ",    MMICIF_MIS_BREQ,    MMICIF_MIS_BREQ_SHIFT,      NULL,   0},
    {"TIMEOUT", MMICIF_MIS_TIMEOUT, MMICIF_MIS_TIMEOUT_SHIFT,   NULL,   0},
    {"TXF_OFL", MMICIF_MIS_TXF_OFL, MMICIF_MIS_TXF_OFL_SHIFT,   NULL,   0},
    {"RXF_UFL", MMICIF_MIS_RXF_UFL, MMICIF_MIS_RXF_UFL_SHIFT,   NULL,   0},
    {"UNK7",    MMICIF_MIS_UNK7,    MMICIF_MIS_UNK7_SHIFT,      NULL,   0},
};

static const DebugRegField mmicif_icr_fields[] = {
    {"LSREQ",   MMICIF_ICR_LSREQ,   MMICIF_ICR_LSREQ_SHIFT,     NULL,   0},
    {"SREQ",    MMICIF_ICR_SREQ,    MMICIF_ICR_SREQ_SHIFT,      NULL,   0},
    {"LBREQ",   MMICIF_ICR_LBREQ,   MMICIF_ICR_LBREQ_SHIFT,     NULL,   0},
    {"BREQ",    MMICIF_ICR_BREQ,    MMICIF_ICR_BREQ_SHIFT,      NULL,   0},
    {"TIMEOUT", MMICIF_ICR_TIMEOUT, MMICIF_ICR_TIMEOUT_SHIFT,   NULL,   0},
    {"TXF_OFL", MMICIF_ICR_TXF_OFL, MMICIF_ICR_TXF_OFL_SHIFT,   NULL,   0},
    {"RXF_UFL", MMICIF_ICR_RXF_UFL, MMICIF_ICR_RXF_UFL_SHIFT,   NULL,   0},
    {"UNK7",    MMICIF_ICR_UNK7,    MMICIF_ICR_UNK7_SHIFT,      NULL,   0},
};

static const DebugRegField mmicif_isr_fields[] = {
    {"LSREQ",   MMICIF_ISR_LSREQ,   MMICIF_ISR_LSREQ_SHIFT,     NULL,   0},
    {"SREQ",    MMICIF_ISR_SREQ,    MMICIF_ISR_SREQ_SHIFT,      NULL,   0},
    {"LBREQ",   MMICIF_ISR_LBREQ,   MMICIF_ISR_LBREQ_SHIFT,     NULL,   0},
    {"BREQ",    MMICIF_ISR_BREQ,    MMICIF_ISR_BREQ_SHIFT,      NULL,   0},
    {"TIMEOUT", MMICIF_ISR_TIMEOUT, MMICIF_ISR_TIMEOUT_SHIFT,   NULL,   0},
    {"TXF_OFL", MMICIF_ISR_TXF_OFL, MMICIF_ISR_TXF_OFL_SHIFT,   NULL,   0},
    {"RXF_UFL", MMICIF_ISR_RXF_UFL, MMICIF_ISR_RXF_UFL_SHIFT,   NULL,   0},
    {"UNK7",    MMICIF_ISR_UNK7,    MMICIF_ISR_UNK7_SHIFT,      NULL,   0},
};

static const DebugRegField mmicif_dmae_fields[] = {
    {"LSREQ",   MMICIF_DMAE_LSREQ,  MMICIF_DMAE_LSREQ_SHIFT,    NULL,   0},
    {"SREQ",    MMICIF_DMAE_SREQ,   MMICIF_DMAE_SREQ_SHIFT,     NULL,   0},
    {"LBREQ",   MMICIF_DMAE_LBREQ,  MMICIF_DMAE_LBREQ_SHIFT,    NULL,   0},
    {"BREQ",    MMICIF_DMAE_BREQ,   MMICIF_DMAE_BREQ_SHIFT,     NULL,   0},
};

static const DebugReg mmicif_regs[] = {
    {"CLC",         MMICIF_CLC,         mmicif_clc_fields,      ARRAY_SIZE(mmicif_clc_fields)},
    {"ID",          MMICIF_ID,          mmicif_id_fields,       ARRAY_SIZE(mmicif_id_fields)},
    {"CONFIG",      MMICIF_CONFIG,      mmicif_config_fields,   ARRAY_SIZE(mmicif_config_fields)},
    {"DMAPACE",     MMICIF_DMAPACE,     mmicif_dmapace_fields,  ARRAY_SIZE(mmicif_dmapace_fields)},
    {"TIMEOUT",     MMICIF_TIMEOUT,     mmicif_timeout_fields,  ARRAY_SIZE(mmicif_timeout_fields)},
    {"FIFOCFG",     MMICIF_FIFOCFG,     mmicif_fifocfg_fields,  ARRAY_SIZE(mmicif_fifocfg_fields)},
    {"MRPSCTRL",    MMICIF_MRPSCTRL,    mmicif_mrpsctrl_fields, ARRAY_SIZE(mmicif_mrpsctrl_fields)},
    {"RPSSTAT",     MMICIF_RPSSTAT,     mmicif_rpsstat_fields,  ARRAY_SIZE(mmicif_rpsstat_fields)},
    {"TPSCTRL",     MMICIF_TPSCTRL,     mmicif_tpsctrl_fields,  ARRAY_SIZE(mmicif_tpsctrl_fields)},
    {"FFSSTAT",     MMICIF_FFSSTAT,     mmicif_ffsstat_fields,  ARRAY_SIZE(mmicif_ffsstat_fields)},
    {"FIFOADDR",    MMICIF_FIFOADDR,    mmicif_fifoaddr_fields, ARRAY_SIZE(mmicif_fifoaddr_fields)},
    {"BUSCON0",     MMICIF_BUSCON0,     mmicif_buscon_fields,   ARRAY_SIZE(mmicif_buscon_fields)},
    {"BUSCON1",     MMICIF_BUSCON1,     mmicif_buscon_fields,   ARRAY_SIZE(mmicif_buscon_fields)},
    {"BUSCON2",     MMICIF_BUSCON2,     mmicif_buscon_fields,   ARRAY_SIZE(mmicif_buscon_fields)},
    {"TIMA0",       MMICIF_TIMA0,       mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMA1",       MMICIF_TIMA1,       mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMA2",       MMICIF_TIMA2,       mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMB0",       MMICIF_TIMB0,       mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMB1",       MMICIF_TIMB1,       mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMB2",       MMICIF_TIMB2,       mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMC0",       MMICIF_TIMC0,       mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMC1",       MMICIF_TIMC1,       mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMC2",       MMICIF_TIMC2,       mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMD0",       MMICIF_TIMD0,       mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"TIMD1",       MMICIF_TIMD1,       mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"TIMD2",       MMICIF_TIMD2,       mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"RIS",         MMICIF_RIS,         mmicif_ris_fields,      ARRAY_SIZE(mmicif_ris_fields)},
    {"IMSC",        MMICIF_IMSC,        mmicif_imsc_fields,     ARRAY_SIZE(mmicif_imsc_fields)},
    {"MIS",         MMICIF_MIS,         mmicif_mis_fields,      ARRAY_SIZE(mmicif_mis_fields)},
    {"ICR",         MMICIF_ICR,         mmicif_icr_fields,      ARRAY_SIZE(mmicif_icr_fields)},
    {"ISR",         MMICIF_ISR,         mmicif_isr_fields,      ARRAY_SIZE(mmicif_isr_fields)},
    {"DMAE",        MMICIF_DMAE,        mmicif_dmae_fields,     ARRAY_SIZE(mmicif_dmae_fields)},
    {"TXD0",        MMICIF_TXD0,        NULL,                   0},
    {"TXD1",        MMICIF_TXD1,        NULL,                   0},
    {"RXD",         MMICIF_RXD,         NULL,                   0},
};

static const DebugRegion mmicif_regions[] = {
    {"MMAP",    MMICIF_MMAP_BASE,   0x1000000},
};

const DebugRegs ifx_mmicif_debug_regs = {
    .regs = mmicif_regs,
    .count = ARRAY_SIZE(mmicif_regs),
    .regions = mmicif_regions,
    .regions_count = ARRAY_SIZE(mmicif_regions),
    .reg_size = 4,
    .addr_digits = 8,
};
