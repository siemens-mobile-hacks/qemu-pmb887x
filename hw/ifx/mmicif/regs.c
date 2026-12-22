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

static const DebugRegField mmicif_config_fields[] = {
    {"MODE",    MMICIF_CONFIG_MODE, MMICIF_CONFIG_MODE_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_con2_fields[] = {
    {"MMAP_DIS",    MMICIF_CON2_MMAP_DIS,   MMICIF_CON2_MMAP_DIS_SHIFT, NULL,   0},
};

static const DebugRegField mmicif_txcnt_fields[] = {
    {"WORDS",   MMICIF_TXCNT_WORDS, MMICIF_TXCNT_WORDS_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_txstat_fields[] = {
    {"LEVEL",   MMICIF_TXSTAT_LEVEL,    MMICIF_TXSTAT_LEVEL_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_txaddr_fields[] = {
    {"ADDR",    MMICIF_TXADDR_ADDR, MMICIF_TXADDR_ADDR_SHIFT,   NULL,   0},
};

static const DebugRegField mmicif_tima_fields[] = {
    {"CYCLE",   MMICIF_TIMA_CYCLE,  MMICIF_TIMA_CYCLE_SHIFT,    NULL,   0},
    {"POS1",    MMICIF_TIMA_POS1,   MMICIF_TIMA_POS1_SHIFT,     NULL,   0},
    {"POS2",    MMICIF_TIMA_POS2,   MMICIF_TIMA_POS2_SHIFT,     NULL,   0},
    {"POS3",    MMICIF_TIMA_POS3,   MMICIF_TIMA_POS3_SHIFT,     NULL,   0},
};

static const DebugRegField mmicif_timb_fields[] = {
    {"POS0",    MMICIF_TIMB_POS0,   MMICIF_TIMB_POS0_SHIFT, NULL,   0},
    {"POS1",    MMICIF_TIMB_POS1,   MMICIF_TIMB_POS1_SHIFT, NULL,   0},
    {"POS2",    MMICIF_TIMB_POS2,   MMICIF_TIMB_POS2_SHIFT, NULL,   0},
};

static const DebugRegField mmicif_timc_fields[] = {
    {"POS0",    MMICIF_TIMC_POS0,   MMICIF_TIMC_POS0_SHIFT,     NULL,   0},
    {"POS1",    MMICIF_TIMC_POS1,   MMICIF_TIMC_POS1_SHIFT,     NULL,   0},
    {"UNK15",   MMICIF_TIMC_UNK15,  MMICIF_TIMC_UNK15_SHIFT,    NULL,   0},
    {"POS2",    MMICIF_TIMC_POS2,   MMICIF_TIMC_POS2_SHIFT,     NULL,   0},
    {"POS3",    MMICIF_TIMC_POS3,   MMICIF_TIMC_POS3_SHIFT,     NULL,   0},
    {"UNK31",   MMICIF_TIMC_UNK31,  MMICIF_TIMC_UNK31_SHIFT,    NULL,   0},
};

static const DebugRegField mmicif_timd_fields[] = {
    {"POS0",    MMICIF_TIMD_POS0,   MMICIF_TIMD_POS0_SHIFT,     NULL,   0},
    {"POS1",    MMICIF_TIMD_POS1,   MMICIF_TIMD_POS1_SHIFT,     NULL,   0},
    {"UNK15",   MMICIF_TIMD_UNK15,  MMICIF_TIMD_UNK15_SHIFT,    NULL,   0},
    {"POS2",    MMICIF_TIMD_POS2,   MMICIF_TIMD_POS2_SHIFT,     NULL,   0},
    {"POS3",    MMICIF_TIMD_POS3,   MMICIF_TIMD_POS3_SHIFT,     NULL,   0},
    {"UNK31",   MMICIF_TIMD_UNK31,  MMICIF_TIMD_UNK31_SHIFT,    NULL,   0},
};

static const DebugRegField mmicif_ris_fields[] = {
    {"LSREQ",   MMICIF_RIS_LSREQ,   MMICIF_RIS_LSREQ_SHIFT, NULL,   0},
    {"SREQ",    MMICIF_RIS_SREQ,    MMICIF_RIS_SREQ_SHIFT,  NULL,   0},
    {"LBREQ",   MMICIF_RIS_LBREQ,   MMICIF_RIS_LBREQ_SHIFT, NULL,   0},
    {"BREQ",    MMICIF_RIS_BREQ,    MMICIF_RIS_BREQ_SHIFT,  NULL,   0},
    {"UNK4",    MMICIF_RIS_UNK4,    MMICIF_RIS_UNK4_SHIFT,  NULL,   0},
    {"UNK5",    MMICIF_RIS_UNK5,    MMICIF_RIS_UNK5_SHIFT,  NULL,   0},
    {"UNK6",    MMICIF_RIS_UNK6,    MMICIF_RIS_UNK6_SHIFT,  NULL,   0},
    {"UNK7",    MMICIF_RIS_UNK7,    MMICIF_RIS_UNK7_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_imsc_fields[] = {
    {"LSREQ",   MMICIF_IMSC_LSREQ,  MMICIF_IMSC_LSREQ_SHIFT,    NULL,   0},
    {"SREQ",    MMICIF_IMSC_SREQ,   MMICIF_IMSC_SREQ_SHIFT,     NULL,   0},
    {"LBREQ",   MMICIF_IMSC_LBREQ,  MMICIF_IMSC_LBREQ_SHIFT,    NULL,   0},
    {"BREQ",    MMICIF_IMSC_BREQ,   MMICIF_IMSC_BREQ_SHIFT,     NULL,   0},
    {"UNK4",    MMICIF_IMSC_UNK4,   MMICIF_IMSC_UNK4_SHIFT,     NULL,   0},
    {"UNK5",    MMICIF_IMSC_UNK5,   MMICIF_IMSC_UNK5_SHIFT,     NULL,   0},
    {"UNK6",    MMICIF_IMSC_UNK6,   MMICIF_IMSC_UNK6_SHIFT,     NULL,   0},
    {"UNK7",    MMICIF_IMSC_UNK7,   MMICIF_IMSC_UNK7_SHIFT,     NULL,   0},
};

static const DebugRegField mmicif_mis_fields[] = {
    {"LSREQ",   MMICIF_MIS_LSREQ,   MMICIF_MIS_LSREQ_SHIFT, NULL,   0},
    {"SREQ",    MMICIF_MIS_SREQ,    MMICIF_MIS_SREQ_SHIFT,  NULL,   0},
    {"LBREQ",   MMICIF_MIS_LBREQ,   MMICIF_MIS_LBREQ_SHIFT, NULL,   0},
    {"BREQ",    MMICIF_MIS_BREQ,    MMICIF_MIS_BREQ_SHIFT,  NULL,   0},
    {"UNK4",    MMICIF_MIS_UNK4,    MMICIF_MIS_UNK4_SHIFT,  NULL,   0},
    {"UNK5",    MMICIF_MIS_UNK5,    MMICIF_MIS_UNK5_SHIFT,  NULL,   0},
    {"UNK6",    MMICIF_MIS_UNK6,    MMICIF_MIS_UNK6_SHIFT,  NULL,   0},
    {"UNK7",    MMICIF_MIS_UNK7,    MMICIF_MIS_UNK7_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_icr_fields[] = {
    {"LSREQ",   MMICIF_ICR_LSREQ,   MMICIF_ICR_LSREQ_SHIFT, NULL,   0},
    {"SREQ",    MMICIF_ICR_SREQ,    MMICIF_ICR_SREQ_SHIFT,  NULL,   0},
    {"LBREQ",   MMICIF_ICR_LBREQ,   MMICIF_ICR_LBREQ_SHIFT, NULL,   0},
    {"BREQ",    MMICIF_ICR_BREQ,    MMICIF_ICR_BREQ_SHIFT,  NULL,   0},
    {"UNK4",    MMICIF_ICR_UNK4,    MMICIF_ICR_UNK4_SHIFT,  NULL,   0},
    {"UNK5",    MMICIF_ICR_UNK5,    MMICIF_ICR_UNK5_SHIFT,  NULL,   0},
    {"UNK6",    MMICIF_ICR_UNK6,    MMICIF_ICR_UNK6_SHIFT,  NULL,   0},
    {"UNK7",    MMICIF_ICR_UNK7,    MMICIF_ICR_UNK7_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_isr_fields[] = {
    {"LSREQ",   MMICIF_ISR_LSREQ,   MMICIF_ISR_LSREQ_SHIFT, NULL,   0},
    {"SREQ",    MMICIF_ISR_SREQ,    MMICIF_ISR_SREQ_SHIFT,  NULL,   0},
    {"LBREQ",   MMICIF_ISR_LBREQ,   MMICIF_ISR_LBREQ_SHIFT, NULL,   0},
    {"BREQ",    MMICIF_ISR_BREQ,    MMICIF_ISR_BREQ_SHIFT,  NULL,   0},
    {"UNK4",    MMICIF_ISR_UNK4,    MMICIF_ISR_UNK4_SHIFT,  NULL,   0},
    {"UNK5",    MMICIF_ISR_UNK5,    MMICIF_ISR_UNK5_SHIFT,  NULL,   0},
    {"UNK6",    MMICIF_ISR_UNK6,    MMICIF_ISR_UNK6_SHIFT,  NULL,   0},
    {"UNK7",    MMICIF_ISR_UNK7,    MMICIF_ISR_UNK7_SHIFT,  NULL,   0},
};

static const DebugRegField mmicif_dmae_fields[] = {
    {"LSREQ",   MMICIF_DMAE_LSREQ,  MMICIF_DMAE_LSREQ_SHIFT,    NULL,   0},
    {"SREQ",    MMICIF_DMAE_SREQ,   MMICIF_DMAE_SREQ_SHIFT,     NULL,   0},
    {"LBREQ",   MMICIF_DMAE_LBREQ,  MMICIF_DMAE_LBREQ_SHIFT,    NULL,   0},
    {"BREQ",    MMICIF_DMAE_BREQ,   MMICIF_DMAE_BREQ_SHIFT,     NULL,   0},
};

static const DebugReg mmicif_regs[] = {
    {"CLC",     MMICIF_CLC,     mmicif_clc_fields,      ARRAY_SIZE(mmicif_clc_fields)},
    {"ID",      MMICIF_ID,      mmicif_id_fields,       ARRAY_SIZE(mmicif_id_fields)},
    {"CONFIG",  MMICIF_CONFIG,  mmicif_config_fields,   ARRAY_SIZE(mmicif_config_fields)},
    {"CON1",    MMICIF_CON1,    NULL,                   0},
    {"CON2",    MMICIF_CON2,    mmicif_con2_fields,     ARRAY_SIZE(mmicif_con2_fields)},
    {"CON3",    MMICIF_CON3,    NULL,                   0},
    {"STAT1",   MMICIF_STAT1,   NULL,                   0},
    {"STAT2",   MMICIF_STAT2,   NULL,                   0},
    {"TXCNT",   MMICIF_TXCNT,   mmicif_txcnt_fields,    ARRAY_SIZE(mmicif_txcnt_fields)},
    {"TXSTAT",  MMICIF_TXSTAT,  mmicif_txstat_fields,   ARRAY_SIZE(mmicif_txstat_fields)},
    {"TXADDR",  MMICIF_TXADDR,  mmicif_txaddr_fields,   ARRAY_SIZE(mmicif_txaddr_fields)},
    {"TCON0",   MMICIF_TCON0,   NULL,                   0},
    {"TCON1",   MMICIF_TCON1,   NULL,                   0},
    {"TCON2",   MMICIF_TCON2,   NULL,                   0},
    {"TIMA0",   MMICIF_TIMA0,   mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMA1",   MMICIF_TIMA1,   mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMA2",   MMICIF_TIMA2,   mmicif_tima_fields,     ARRAY_SIZE(mmicif_tima_fields)},
    {"TIMB0",   MMICIF_TIMB0,   mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMB1",   MMICIF_TIMB1,   mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMB2",   MMICIF_TIMB2,   mmicif_timb_fields,     ARRAY_SIZE(mmicif_timb_fields)},
    {"TIMC0",   MMICIF_TIMC0,   mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMC1",   MMICIF_TIMC1,   mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMC2",   MMICIF_TIMC2,   mmicif_timc_fields,     ARRAY_SIZE(mmicif_timc_fields)},
    {"TIMD0",   MMICIF_TIMD0,   mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"TIMD1",   MMICIF_TIMD1,   mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"TIMD2",   MMICIF_TIMD2,   mmicif_timd_fields,     ARRAY_SIZE(mmicif_timd_fields)},
    {"RIS",     MMICIF_RIS,     mmicif_ris_fields,      ARRAY_SIZE(mmicif_ris_fields)},
    {"IMSC",    MMICIF_IMSC,    mmicif_imsc_fields,     ARRAY_SIZE(mmicif_imsc_fields)},
    {"MIS",     MMICIF_MIS,     mmicif_mis_fields,      ARRAY_SIZE(mmicif_mis_fields)},
    {"ICR",     MMICIF_ICR,     mmicif_icr_fields,      ARRAY_SIZE(mmicif_icr_fields)},
    {"ISR",     MMICIF_ISR,     mmicif_isr_fields,      ARRAY_SIZE(mmicif_isr_fields)},
    {"DMAE",    MMICIF_DMAE,    mmicif_dmae_fields,     ARRAY_SIZE(mmicif_dmae_fields)},
    {"TXD0",    MMICIF_TXD0,    NULL,                   0},
    {"TXD1",    MMICIF_TXD1,    NULL,                   0},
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
