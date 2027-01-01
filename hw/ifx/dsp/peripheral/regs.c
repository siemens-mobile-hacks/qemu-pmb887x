#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField dsp_acs_ctrl_fields[] = {
    { "ENABLE",     0x00000001, 0,  NULL,   0 },
    { "DECISIONS",  0x00000002, 1,  NULL,   0 },
};

static const DebugReg dsp_acs_regs[] = {
    { "CTRL",       0x0,    dsp_acs_ctrl_fields,    ARRAY_SIZE(dsp_acs_ctrl_fields) },
    { "IN0",        0x1,    NULL,                   0 },
    { "IN1",        0x2,    NULL,                   0 },
    { "IN2",        0x3,    NULL,                   0 },
    { "IN3",        0x4,    NULL,                   0 },
    { "OUT2_INIT",  0x8,    NULL,                   0 },
    { "OUT3_INIT",  0x9,    NULL,                   0 },
    { "METRIC_B",   0xA,    NULL,                   0 },
    { "PATH_A",     0xB,    NULL,                   0 },
    { "PATH_B",     0xC,    NULL,                   0 },
};

const DebugRegs ifx_dsp_acs_debug_regs = {
    .regs = dsp_acs_regs,
    .count = ARRAY_SIZE(dsp_acs_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_afev1_intptr_fields[] = {
    { "RXINTPTR",   0x0000003F, 0,  NULL,   0 },
    { "TXINTPTR",   0x00003F00, 8,  NULL,   0 },
};

static const DebugRegField dsp_afev1_rwaddr_fields[] = {
    { "RDADDR", 0x0000003F, 0,  NULL,   0 },
    { "WRADDR", 0x00003F00, 8,  NULL,   0 },
};

static const DebugRegValue dsp_afev1_bcon_fields_rxrate_values[] = {
    { "KHZ_8",      0x00000000 },
    { "KHZ_16",     0x00000004 },
    { "KHZ_31_746", 0x00000008 },
    { "KHZ_44_444", 0x0000000C },
    { "KHZ_47_619", 0x00000010 },
};

static const DebugRegValue dsp_afev1_bcon_fields_txrate_values[] = {
    { "KHZ_8",  0x00000000 },
    { "KHZ_16", 0x00000040 },
};

static const DebugRegField dsp_afev1_bcon_fields[] = {
    { "MODE",       0x00000001, 0,  NULL,                                   0 },
    { "RXSTART",    0x00000002, 1,  NULL,                                   0 },
    { "RXRATE",     0x0000001C, 2,  dsp_afev1_bcon_fields_rxrate_values,    ARRAY_SIZE(dsp_afev1_bcon_fields_rxrate_values) },
    { "TXSTART",    0x00000020, 5,  NULL,                                   0 },
    { "TXRATE",     0x00000040, 6,  dsp_afev1_bcon_fields_txrate_values,    ARRAY_SIZE(dsp_afev1_bcon_fields_txrate_values) },
};

static const DebugRegField dsp_afev1_vrxctrl1_fields[] = {
    { "EPSAV",      0x00000004, 2,  NULL,   0 },
    { "VCMEPB",     0x00000070, 4,  NULL,   0 },
    { "RXGAINSP",   0x00000180, 7,  NULL,   0 },
    { "RXGAINPA",   0x00000600, 9,  NULL,   0 },
    { "RXDITH",     0x0000C000, 14, NULL,   0 },
};

static const DebugRegField dsp_afev1_vrxctrl2_fields[] = {
    { "RXDAC",      0x00000001, 0,  NULL,   0 },
    { "RXDAC2",     0x00000002, 1,  NULL,   0 },
    { "RINGSELSP",  0x00000004, 2,  NULL,   0 },
    { "RINGSELPA",  0x00000008, 3,  NULL,   0 },
    { "VEPPA",      0x00000030, 4,  NULL,   0 },
    { "VEPSP",      0x00000040, 6,  NULL,   0 },
    { "ZERODETECT", 0x00000080, 7,  NULL,   0 },
    { "MODE",       0x00004000, 14, NULL,   0 },
};

static const DebugRegValue dsp_afev1_vtxctrl_fields_txmode_values[] = {
    { "POWER_DOWN", 0x00000000 },
    { "TALK",       0x00000010 },
};

static const DebugRegValue dsp_afev1_vtxctrl_fields_txinsel_values[] = {
    { "MIC2",   0x00000200 },
    { "MIC1",   0x00000400 },
};

static const DebugRegField dsp_afev1_vtxctrl_fields[] = {
    { "TXGAIN",     0x0000000E, 1,  NULL,                                       0 },
    { "TXMODE",     0x00000030, 4,  dsp_afev1_vtxctrl_fields_txmode_values,     ARRAY_SIZE(dsp_afev1_vtxctrl_fields_txmode_values) },
    { "TXINEN",     0x00000040, 6,  NULL,                                       0 },
    { "TXINSEL",    0x00000700, 8,  dsp_afev1_vtxctrl_fields_txinsel_values,    ARRAY_SIZE(dsp_afev1_vtxctrl_fields_txinsel_values) },
};

static const DebugRegValue dsp_afev1_ringctrl_fields_rins_values[] = {
    { "CAPCOM0",        0x00000000 },
    { "CAPCOM1",        0x00000002 },
    { "ALTERNATIVE",    0x00000004 },
};

static const DebugRegField dsp_afev1_ringctrl_fields[] = {
    { "ALTRIN", 0x00000001, 0,  NULL,                                   0 },
    { "RINS",   0x00000006, 1,  dsp_afev1_ringctrl_fields_rins_values,  ARRAY_SIZE(dsp_afev1_ringctrl_fields_rins_values) },
};

static const DebugReg dsp_afev1_regs[] = {
    { "INTPTR",     0x0,    dsp_afev1_intptr_fields,    ARRAY_SIZE(dsp_afev1_intptr_fields) },
    { "RWADDR",     0x1,    dsp_afev1_rwaddr_fields,    ARRAY_SIZE(dsp_afev1_rwaddr_fields) },
    { "BCON",       0x2,    dsp_afev1_bcon_fields,      ARRAY_SIZE(dsp_afev1_bcon_fields) },
    { "VRXCTRL1",   0x3,    dsp_afev1_vrxctrl1_fields,  ARRAY_SIZE(dsp_afev1_vrxctrl1_fields) },
    { "VRXCTRL2",   0x4,    dsp_afev1_vrxctrl2_fields,  ARRAY_SIZE(dsp_afev1_vrxctrl2_fields) },
    { "VTXCTRL",    0x5,    dsp_afev1_vtxctrl_fields,   ARRAY_SIZE(dsp_afev1_vtxctrl_fields) },
    { "RINGCTRL",   0x6,    dsp_afev1_ringctrl_fields,  ARRAY_SIZE(dsp_afev1_ringctrl_fields) },
};

const DebugRegs ifx_dsp_afev1_debug_regs = {
    .regs = dsp_afev1_regs,
    .count = ARRAY_SIZE(dsp_afev1_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_afev2_intptr_fields[] = {
    { "RXINTPTR",   0x0000003F, 0,  NULL,   0 },
    { "TXINTPTR",   0x00003F00, 8,  NULL,   0 },
};

static const DebugRegField dsp_afev2_rwaddr_fields[] = {
    { "RDADDR", 0x0000003F, 0,  NULL,   0 },
    { "WRADDR", 0x00003F00, 8,  NULL,   0 },
};

static const DebugRegValue dsp_afev2_bcon_fields_rxrate_values[] = {
    { "KHZ_8",      0x00000000 },
    { "KHZ_16",     0x00000004 },
    { "KHZ_31_746", 0x00000008 },
    { "KHZ_44_444", 0x0000000C },
    { "KHZ_47_619", 0x00000010 },
};

static const DebugRegValue dsp_afev2_bcon_fields_txrate_values[] = {
    { "KHZ_8",  0x00000000 },
    { "KHZ_16", 0x00000040 },
};

static const DebugRegField dsp_afev2_bcon_fields[] = {
    { "MODE",       0x00000001, 0,  NULL,                                   0 },
    { "RXSTART",    0x00000002, 1,  NULL,                                   0 },
    { "RXRATE",     0x0000001C, 2,  dsp_afev2_bcon_fields_rxrate_values,    ARRAY_SIZE(dsp_afev2_bcon_fields_rxrate_values) },
    { "TXSTART",    0x00000020, 5,  NULL,                                   0 },
    { "TXRATE",     0x00000040, 6,  dsp_afev2_bcon_fields_txrate_values,    ARRAY_SIZE(dsp_afev2_bcon_fields_txrate_values) },
};

static const DebugRegField dsp_afev2_vrxctrl1_fields[] = {
    { "EPSAV",      0x00000004, 2,  NULL,   0 },
    { "VCMEPB",     0x00000070, 4,  NULL,   0 },
    { "RXGAINSP",   0x00000180, 7,  NULL,   0 },
    { "RXGAINPA",   0x00000600, 9,  NULL,   0 },
    { "RXDITH",     0x0000C000, 14, NULL,   0 },
};

static const DebugRegField dsp_afev2_vrxctrl2_fields[] = {
    { "RXDAC",      0x00000001, 0,  NULL,   0 },
    { "RXDAC2",     0x00000002, 1,  NULL,   0 },
    { "RINGSELSP",  0x00000004, 2,  NULL,   0 },
    { "RINGSELPA",  0x00000008, 3,  NULL,   0 },
    { "VEPPA",      0x00000030, 4,  NULL,   0 },
    { "VEPSP",      0x00000040, 6,  NULL,   0 },
    { "ZERODETECT", 0x00000080, 7,  NULL,   0 },
    { "MODE",       0x00004000, 14, NULL,   0 },
};

static const DebugRegValue dsp_afev2_vtxctrl_fields_txmode_values[] = {
    { "POWER_DOWN", 0x00000000 },
    { "TALK",       0x00000020 },
};

static const DebugRegValue dsp_afev2_vtxctrl_fields_txinsel_values[] = {
    { "MIC2",   0x00000200 },
    { "MIC1",   0x00000400 },
};

static const DebugRegValue dsp_afev2_vtxctrl_fields_vmic_values[] = {
    { "POWER_DOWN", 0x00000000 },
    { "VOLT_1_8",   0x00000800 },
    { "VOLT_2_0",   0x00001000 },
    { "VOLT_2_2",   0x00001800 },
};

static const DebugRegField dsp_afev2_vtxctrl_fields[] = {
    { "TXDITH",     0x00000001, 0,  NULL,                                       0 },
    { "TXGAIN0",    0x00000002, 1,  NULL,                                       0 },
    { "TXGAIN1",    0x00000004, 2,  NULL,                                       0 },
    { "TXGAIN2",    0x00000008, 3,  NULL,                                       0 },
    { "TXGAIN3",    0x00000010, 4,  NULL,                                       0 },
    { "TXMODE",     0x00000060, 5,  dsp_afev2_vtxctrl_fields_txmode_values,     ARRAY_SIZE(dsp_afev2_vtxctrl_fields_txmode_values) },
    { "TXINSEL",    0x00000700, 8,  dsp_afev2_vtxctrl_fields_txinsel_values,    ARRAY_SIZE(dsp_afev2_vtxctrl_fields_txinsel_values) },
    { "VMIC",       0x00001800, 11, dsp_afev2_vtxctrl_fields_vmic_values,       ARRAY_SIZE(dsp_afev2_vtxctrl_fields_vmic_values) },
};

static const DebugRegValue dsp_afev2_ringctrl_fields_rins_values[] = {
    { "CAPCOM0",        0x00000000 },
    { "CAPCOM1",        0x00000002 },
    { "ALTERNATIVE",    0x00000004 },
};

static const DebugRegField dsp_afev2_ringctrl_fields[] = {
    { "ALTRIN", 0x00000001, 0,  NULL,                                   0 },
    { "RINS",   0x00000006, 1,  dsp_afev2_ringctrl_fields_rins_values,  ARRAY_SIZE(dsp_afev2_ringctrl_fields_rins_values) },
};

static const DebugReg dsp_afev2_regs[] = {
    { "INTPTR",     0x0,    dsp_afev2_intptr_fields,    ARRAY_SIZE(dsp_afev2_intptr_fields) },
    { "RWADDR",     0x1,    dsp_afev2_rwaddr_fields,    ARRAY_SIZE(dsp_afev2_rwaddr_fields) },
    { "BCON",       0x2,    dsp_afev2_bcon_fields,      ARRAY_SIZE(dsp_afev2_bcon_fields) },
    { "VRXCTRL1",   0x3,    dsp_afev2_vrxctrl1_fields,  ARRAY_SIZE(dsp_afev2_vrxctrl1_fields) },
    { "VRXCTRL2",   0x4,    dsp_afev2_vrxctrl2_fields,  ARRAY_SIZE(dsp_afev2_vrxctrl2_fields) },
    { "VTXCTRL",    0x5,    dsp_afev2_vtxctrl_fields,   ARRAY_SIZE(dsp_afev2_vtxctrl_fields) },
    { "RINGCTRL",   0x6,    dsp_afev2_ringctrl_fields,  ARRAY_SIZE(dsp_afev2_ringctrl_fields) },
};

const DebugRegs ifx_dsp_afev2_debug_regs = {
    .regs = dsp_afev2_regs,
    .count = ARRAY_SIZE(dsp_afev2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_afev3_out_data_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_afev3_in_data_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_afev3_ctrl_fields[] = {
    { "STOP",   0x00000001, 0,  NULL,   0 },
    { "UNK1",   0x00000002, 1,  NULL,   0 },
    { "UNK2",   0x00000004, 2,  NULL,   0 },
    { "UNK3",   0x00000008, 3,  NULL,   0 },
};

static const DebugReg dsp_afev3_regs[] = {
    { "OUT_DATA",   0x0,    dsp_afev3_out_data_fields,  ARRAY_SIZE(dsp_afev3_out_data_fields) },
    { "IN_DATA",    0x1,    dsp_afev3_in_data_fields,   ARRAY_SIZE(dsp_afev3_in_data_fields) },
    { "CTRL",       0x2,    dsp_afev3_ctrl_fields,      ARRAY_SIZE(dsp_afev3_ctrl_fields) },
};

const DebugRegs ifx_dsp_afev3_debug_regs = {
    .regs = dsp_afev3_regs,
    .count = ARRAY_SIZE(dsp_afev3_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_baseband_ctrl_fields[] = {
    { "BB_STOP",    0x00000001, 0,  NULL,   0 },
    { "CORDICON",   0x00000002, 1,  NULL,   0 },
    { "BB_ON",      0x00000004, 2,  NULL,   0 },
    { "BB_ADCMODE", 0x00000008, 3,  NULL,   0 },
    { "BBADAP_EN",  0x00000010, 4,  NULL,   0 },
};

static const DebugRegField dsp_baseband_int_pointer_fields[] = {
    { "VALUE",  0x000003FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_wr_pointer_fields[] = {
    { "VALUE",  0x000003FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_status_fields[] = {
    { "EQON",   0x00000001, 0,  NULL,   0 },
    { "FCON",   0x00000002, 1,  NULL,   0 },
    { "MONON",  0x00000004, 2,  NULL,   0 },
    { "SCON",   0x00000008, 3,  NULL,   0 },
    { "RXON",   0x00000010, 4,  NULL,   0 },
};

static const DebugRegField dsp_baseband_dcoffset_i_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_dcoffset_q_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_fshift_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_brfilter_ctrl_fields[] = {
    { "LENGTH",     0x000000FF, 0,  NULL,   0 },
    { "SCALING",    0x00000F00, 8,  NULL,   0 },
    { "DECIMATION", 0x00001000, 12, NULL,   0 },
};

static const DebugRegField dsp_baseband_pbase_msb_fields[] = {
    { "VALUE",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_pbase_lsb_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_padj_msb_fields[] = {
    { "VALUE",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_baseband_padj_lsb_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugReg dsp_baseband_regs[] = {
    { "CTRL",           0x0,    dsp_baseband_ctrl_fields,           ARRAY_SIZE(dsp_baseband_ctrl_fields) },
    { "INT_POINTER",    0x1,    dsp_baseband_int_pointer_fields,    ARRAY_SIZE(dsp_baseband_int_pointer_fields) },
    { "WR_POINTER",     0x2,    dsp_baseband_wr_pointer_fields,     ARRAY_SIZE(dsp_baseband_wr_pointer_fields) },
    { "STATUS",         0x3,    dsp_baseband_status_fields,         ARRAY_SIZE(dsp_baseband_status_fields) },
    { "DCOFFSET_I",     0x4,    dsp_baseband_dcoffset_i_fields,     ARRAY_SIZE(dsp_baseband_dcoffset_i_fields) },
    { "DCOFFSET_Q",     0x5,    dsp_baseband_dcoffset_q_fields,     ARRAY_SIZE(dsp_baseband_dcoffset_q_fields) },
    { "FSHIFT",         0x6,    dsp_baseband_fshift_fields,         ARRAY_SIZE(dsp_baseband_fshift_fields) },
    { "BRFILTER_CTRL",  0x7,    dsp_baseband_brfilter_ctrl_fields,  ARRAY_SIZE(dsp_baseband_brfilter_ctrl_fields) },
    { "PBASE_MSB",      0x8,    dsp_baseband_pbase_msb_fields,      ARRAY_SIZE(dsp_baseband_pbase_msb_fields) },
    { "PBASE_LSB",      0x9,    dsp_baseband_pbase_lsb_fields,      ARRAY_SIZE(dsp_baseband_pbase_lsb_fields) },
    { "PADJ_MSB",       0xA,    dsp_baseband_padj_msb_fields,       ARRAY_SIZE(dsp_baseband_padj_msb_fields) },
    { "PADJ_LSB",       0xB,    dsp_baseband_padj_lsb_fields,       ARRAY_SIZE(dsp_baseband_padj_lsb_fields) },
    { "IQ_IMBALANCE",   0xC,    NULL,                               0 },
};

const DebugRegs ifx_dsp_baseband_debug_regs = {
    .regs = dsp_baseband_regs,
    .count = ARRAY_SIZE(dsp_baseband_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_basebandv2_ctrl_fields[] = {
    { "RXON",   0x00000001, 0,  NULL,   0 },
    { "EQON",   0x00000002, 1,  NULL,   0 },
    { "FCON",   0x00000004, 2,  NULL,   0 },
    { "MONON",  0x00000008, 3,  NULL,   0 },
    { "SCON",   0x00000010, 4,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_wr_pointer_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_eq_start_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_eq_int_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_eq_end_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_fc_start_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_fc_int_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_fc_end_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_mon_start_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_mon_end_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_sc_start_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_basebandv2_sc_end_fields[] = {
    { "VALUE",  0x00003FFF, 0,  NULL,   0 },
};

static const DebugReg dsp_basebandv2_regs[] = {
    { "CTRL",       0x0,    dsp_basebandv2_ctrl_fields,         ARRAY_SIZE(dsp_basebandv2_ctrl_fields) },
    { "WR_POINTER", 0x1,    dsp_basebandv2_wr_pointer_fields,   ARRAY_SIZE(dsp_basebandv2_wr_pointer_fields) },
    { "EQ_START",   0x2,    dsp_basebandv2_eq_start_fields,     ARRAY_SIZE(dsp_basebandv2_eq_start_fields) },
    { "EQ_INT",     0x3,    dsp_basebandv2_eq_int_fields,       ARRAY_SIZE(dsp_basebandv2_eq_int_fields) },
    { "EQ_END",     0x4,    dsp_basebandv2_eq_end_fields,       ARRAY_SIZE(dsp_basebandv2_eq_end_fields) },
    { "FC_START",   0x5,    dsp_basebandv2_fc_start_fields,     ARRAY_SIZE(dsp_basebandv2_fc_start_fields) },
    { "FC_INT",     0x6,    dsp_basebandv2_fc_int_fields,       ARRAY_SIZE(dsp_basebandv2_fc_int_fields) },
    { "FC_END",     0x7,    dsp_basebandv2_fc_end_fields,       ARRAY_SIZE(dsp_basebandv2_fc_end_fields) },
    { "MON_START",  0x8,    dsp_basebandv2_mon_start_fields,    ARRAY_SIZE(dsp_basebandv2_mon_start_fields) },
    { "MON_END",    0x9,    dsp_basebandv2_mon_end_fields,      ARRAY_SIZE(dsp_basebandv2_mon_end_fields) },
    { "SC_START",   0xA,    dsp_basebandv2_sc_start_fields,     ARRAY_SIZE(dsp_basebandv2_sc_start_fields) },
    { "SC_END",     0xB,    dsp_basebandv2_sc_end_fields,       ARRAY_SIZE(dsp_basebandv2_sc_end_fields) },
};

const DebugRegs ifx_dsp_basebandv2_debug_regs = {
    .regs = dsp_basebandv2_regs,
    .count = ARRAY_SIZE(dsp_basebandv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_channel_decoder_conf1_fields[] = {
    { "RES_RW1_RW2",    0x00000001, 0,  NULL,   0 },
    { "RES_SIN01_BASE", 0x00000002, 1,  NULL,   0 },
    { "RES_SIN2_BASE",  0x00000004, 2,  NULL,   0 },
    { "RES_TR_BASE",    0x00000008, 3,  NULL,   0 },
    { "RES_DM_BASE",    0x00000080, 7,  NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_conf2_fields[] = {
    { "HW_ENA_DEC",     0x00000001, 0,  NULL,   0 },
    { "RES_DEC",        0x00000002, 1,  NULL,   0 },
    { "DEC_ON",         0x00000004, 2,  NULL,   0 },
    { "RES_ALL",        0x00000100, 8,  NULL,   0 },
    { "DEC_FLAG_RD",    0x00000800, 11, NULL,   0 },
    { "PC_DEC_0",       0x00001000, 12, NULL,   0 },
    { "PC_DEC_1",       0x00002000, 13, NULL,   0 },
    { "OFLOW_PROT",     0x00004000, 14, NULL,   0 },
    { "DEC_64",         0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_status_fields[] = {
    { "DEC_BUSY",   0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_conf_cnt_fields[] = {
    { "C_DEC",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_stat_cnt_fields[] = {
    { "S_DEC",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly0_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly1_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly2_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly3_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly4_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly5_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly6_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugRegField dsp_channel_decoder_ref_br_bfly7_fields[] = {
    { "REF1",   0x0000000F, 0,  NULL,   0 },
    { "REF2",   0x000000F0, 4,  NULL,   0 },
    { "REF3",   0x00000F00, 8,  NULL,   0 },
    { "REF4",   0x0000F000, 12, NULL,   0 },
};

static const DebugReg dsp_channel_decoder_regs[] = {
    { "CONF1",          0x0,    dsp_channel_decoder_conf1_fields,           ARRAY_SIZE(dsp_channel_decoder_conf1_fields) },
    { "CONF2",          0x1,    dsp_channel_decoder_conf2_fields,           ARRAY_SIZE(dsp_channel_decoder_conf2_fields) },
    { "STATUS",         0x2,    dsp_channel_decoder_status_fields,          ARRAY_SIZE(dsp_channel_decoder_status_fields) },
    { "CONF_CNT",       0x3,    dsp_channel_decoder_conf_cnt_fields,        ARRAY_SIZE(dsp_channel_decoder_conf_cnt_fields) },
    { "STAT_CNT",       0x4,    dsp_channel_decoder_stat_cnt_fields,        ARRAY_SIZE(dsp_channel_decoder_stat_cnt_fields) },
    { "REF_BR_BFLY0",   0x5,    dsp_channel_decoder_ref_br_bfly0_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly0_fields) },
    { "REF_BR_BFLY1",   0x6,    dsp_channel_decoder_ref_br_bfly1_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly1_fields) },
    { "REF_BR_BFLY2",   0x7,    dsp_channel_decoder_ref_br_bfly2_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly2_fields) },
    { "REF_BR_BFLY3",   0x8,    dsp_channel_decoder_ref_br_bfly3_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly3_fields) },
    { "REF_BR_BFLY4",   0x9,    dsp_channel_decoder_ref_br_bfly4_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly4_fields) },
    { "REF_BR_BFLY5",   0xA,    dsp_channel_decoder_ref_br_bfly5_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly5_fields) },
    { "REF_BR_BFLY6",   0xB,    dsp_channel_decoder_ref_br_bfly6_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly6_fields) },
    { "REF_BR_BFLY7",   0xC,    dsp_channel_decoder_ref_br_bfly7_fields,    ARRAY_SIZE(dsp_channel_decoder_ref_br_bfly7_fields) },
};

const DebugRegs ifx_dsp_channel_decoder_debug_regs = {
    .regs = dsp_channel_decoder_regs,
    .count = ARRAY_SIZE(dsp_channel_decoder_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_cipher_cstat_fields[] = {
    { "CACT",   0x00000001, 0,  NULL,   0 },
    { "A52",    0x00000002, 1,  NULL,   0 },
    { "EDGE",   0x00000004, 2,  NULL,   0 },
    { "INIT",   0x00000008, 3,  NULL,   0 },
    { "A53",    0x00000010, 4,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key0_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key1_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key2_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key3_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_tmod26_fields[] = {
    { "T26N",   0x0000001F, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_tmod51_fields[] = {
    { "T51N",   0x0000003F, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_sfnum_fields[] = {
    { "SFN",    0x000007FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key4_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key5_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key6_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_key7_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_kdata1_fields[] = {
    { "CE", 0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipher_kdata2_fields[] = {
    { "CA", 0x000000FF, 0,  NULL,   0 },
    { "CD", 0x00000400, 10, NULL,   0 },
    { "CB", 0x0000F800, 11, NULL,   0 },
};

static const DebugRegField dsp_cipher_kdata3_fields[] = {
    { "T26N",   0x0000001F, 0,  NULL,   0 },
    { "T51N",   0x000007E0, 5,  NULL,   0 },
    { "SFN",    0x0000F800, 11, NULL,   0 },
};

static const DebugRegField dsp_cipher_kdata4_fields[] = {
    { "SFN",    0x0000003F, 0,  NULL,   0 },
};

static const DebugReg dsp_cipher_regs[] = {
    { "CSTAT",  0x0,    dsp_cipher_cstat_fields,    ARRAY_SIZE(dsp_cipher_cstat_fields) },
    { "KEY0",   0x1,    dsp_cipher_key0_fields,     ARRAY_SIZE(dsp_cipher_key0_fields) },
    { "KEY1",   0x2,    dsp_cipher_key1_fields,     ARRAY_SIZE(dsp_cipher_key1_fields) },
    { "KEY2",   0x3,    dsp_cipher_key2_fields,     ARRAY_SIZE(dsp_cipher_key2_fields) },
    { "KEY3",   0x4,    dsp_cipher_key3_fields,     ARRAY_SIZE(dsp_cipher_key3_fields) },
    { "TMOD26", 0x5,    dsp_cipher_tmod26_fields,   ARRAY_SIZE(dsp_cipher_tmod26_fields) },
    { "TMOD51", 0x6,    dsp_cipher_tmod51_fields,   ARRAY_SIZE(dsp_cipher_tmod51_fields) },
    { "SFNUM",  0x7,    dsp_cipher_sfnum_fields,    ARRAY_SIZE(dsp_cipher_sfnum_fields) },
    { "KEY4",   0x8,    dsp_cipher_key4_fields,     ARRAY_SIZE(dsp_cipher_key4_fields) },
    { "KEY5",   0x9,    dsp_cipher_key5_fields,     ARRAY_SIZE(dsp_cipher_key5_fields) },
    { "KEY6",   0xA,    dsp_cipher_key6_fields,     ARRAY_SIZE(dsp_cipher_key6_fields) },
    { "KEY7",   0xB,    dsp_cipher_key7_fields,     ARRAY_SIZE(dsp_cipher_key7_fields) },
    { "KDATA1", 0xC,    dsp_cipher_kdata1_fields,   ARRAY_SIZE(dsp_cipher_kdata1_fields) },
    { "KDATA2", 0xD,    dsp_cipher_kdata2_fields,   ARRAY_SIZE(dsp_cipher_kdata2_fields) },
    { "KDATA3", 0xE,    dsp_cipher_kdata3_fields,   ARRAY_SIZE(dsp_cipher_kdata3_fields) },
    { "KDATA4", 0xF,    dsp_cipher_kdata4_fields,   ARRAY_SIZE(dsp_cipher_kdata4_fields) },
};

const DebugRegs ifx_dsp_cipher_debug_regs = {
    .regs = dsp_cipher_regs,
    .count = ARRAY_SIZE(dsp_cipher_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_cipherv2_cstat_fields[] = {
    { "CACT",   0x00000001, 0,  NULL,   0 },
    { "A52",    0x00000002, 1,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_key0_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_key1_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_key2_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_key3_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_tmod26_fields[] = {
    { "T26N",   0x0000001F, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_tmod51_fields[] = {
    { "T51N",   0x0000003F, 0,  NULL,   0 },
};

static const DebugRegField dsp_cipherv2_sfnum_fields[] = {
    { "SFN",    0x000007FF, 0,  NULL,   0 },
};

static const DebugReg dsp_cipherv2_regs[] = {
    { "CSTAT",  0x0,    dsp_cipherv2_cstat_fields,  ARRAY_SIZE(dsp_cipherv2_cstat_fields) },
    { "KEY0",   0x1,    dsp_cipherv2_key0_fields,   ARRAY_SIZE(dsp_cipherv2_key0_fields) },
    { "KEY1",   0x2,    dsp_cipherv2_key1_fields,   ARRAY_SIZE(dsp_cipherv2_key1_fields) },
    { "KEY2",   0x3,    dsp_cipherv2_key2_fields,   ARRAY_SIZE(dsp_cipherv2_key2_fields) },
    { "KEY3",   0x4,    dsp_cipherv2_key3_fields,   ARRAY_SIZE(dsp_cipherv2_key3_fields) },
    { "TMOD26", 0x5,    dsp_cipherv2_tmod26_fields, ARRAY_SIZE(dsp_cipherv2_tmod26_fields) },
    { "TMOD51", 0x6,    dsp_cipherv2_tmod51_fields, ARRAY_SIZE(dsp_cipherv2_tmod51_fields) },
    { "SFNUM",  0x7,    dsp_cipherv2_sfnum_fields,  ARRAY_SIZE(dsp_cipherv2_sfnum_fields) },
};

const DebugRegs ifx_dsp_cipherv2_debug_regs = {
    .regs = dsp_cipherv2_regs,
    .count = ARRAY_SIZE(dsp_cipherv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_dspv1_id_fields[] = {
    { "DSPID",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_dspv1_ctrl_fields[] = {
    { "DSPDIS", 0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_dspv1_debug_fields[] = {
    { "OCEM",   0x00000002, 1,  NULL,   0 },
};

static const DebugRegField dsp_dspv1_page_fields[] = {
    { "DATA_PAGE",  0x00000001, 0,  NULL,   0 },
    { "PROG_PAGE",  0x00000002, 1,  NULL,   0 },
};

static const DebugRegField dsp_dspv1_dspout_fields[] = {
    { "DSPOUT0",    0x00000001, 0,  NULL,   0 },
    { "DSPOUT1",    0x00000002, 1,  NULL,   0 },
    { "DSPOUT2",    0x00000004, 2,  NULL,   0 },
    { "DSPIN0",     0x00000008, 3,  NULL,   0 },
    { "DSPIN1",     0x00000010, 4,  NULL,   0 },
    { "MONIN1",     0x00000020, 5,  NULL,   0 },
    { "MONIN2",     0x00000040, 6,  NULL,   0 },
    { "MONIN3",     0x00000080, 7,  NULL,   0 },
    { "MONIN4",     0x00000100, 8,  NULL,   0 },
};

static const DebugReg dsp_dspv1_regs[] = {
    { "ID",     0x0,    dsp_dspv1_id_fields,        ARRAY_SIZE(dsp_dspv1_id_fields) },
    { "CTRL",   0x1,    dsp_dspv1_ctrl_fields,      ARRAY_SIZE(dsp_dspv1_ctrl_fields) },
    { "DEBUG",  0x2,    dsp_dspv1_debug_fields,     ARRAY_SIZE(dsp_dspv1_debug_fields) },
    { "PAGE",   0x3,    dsp_dspv1_page_fields,      ARRAY_SIZE(dsp_dspv1_page_fields) },
    { "UNK6",   0x6,    NULL,                       0 },
    { "DSPOUT", 0x8,    dsp_dspv1_dspout_fields,    ARRAY_SIZE(dsp_dspv1_dspout_fields) },
};

const DebugRegs ifx_dsp_dspv1_debug_regs = {
    .regs = dsp_dspv1_regs,
    .count = ARRAY_SIZE(dsp_dspv1_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_dspv2_id_fields[] = {
    { "DSPID",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_dspv2_ctrl_fields[] = {
    { "DSPDIS", 0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_dspv2_debug_fields[] = {
    { "OCEM",   0x00000002, 1,  NULL,   0 },
};

static const DebugRegField dsp_dspv2_page_fields[] = {
    { "DATA_PAGE",  0x00000003, 0,  NULL,   0 },
    { "PROG_PAGE",  0x0000000C, 2,  NULL,   0 },
};

static const DebugRegField dsp_dspv2_dspout_fields[] = {
    { "DSPOUT0",    0x00000001, 0,  NULL,   0 },
    { "DSPOUT1",    0x00000002, 1,  NULL,   0 },
    { "DSPOUT2",    0x00000004, 2,  NULL,   0 },
    { "DSPIN0",     0x00000008, 3,  NULL,   0 },
    { "DSPIN1",     0x00000010, 4,  NULL,   0 },
    { "MONIN1",     0x00000020, 5,  NULL,   0 },
    { "MONIN2",     0x00000040, 6,  NULL,   0 },
    { "MONIN3",     0x00000080, 7,  NULL,   0 },
    { "MONIN4",     0x00000100, 8,  NULL,   0 },
};

static const DebugReg dsp_dspv2_regs[] = {
    { "ID",     0x0,    dsp_dspv2_id_fields,        ARRAY_SIZE(dsp_dspv2_id_fields) },
    { "CTRL",   0x1,    dsp_dspv2_ctrl_fields,      ARRAY_SIZE(dsp_dspv2_ctrl_fields) },
    { "DEBUG",  0x2,    dsp_dspv2_debug_fields,     ARRAY_SIZE(dsp_dspv2_debug_fields) },
    { "PAGE",   0x3,    dsp_dspv2_page_fields,      ARRAY_SIZE(dsp_dspv2_page_fields) },
    { "UNK6",   0x6,    NULL,                       0 },
    { "DSPOUT", 0x8,    dsp_dspv2_dspout_fields,    ARRAY_SIZE(dsp_dspv2_dspout_fields) },
};

const DebugRegs ifx_dsp_dspv2_debug_regs = {
    .regs = dsp_dspv2_regs,
    .count = ARRAY_SIZE(dsp_dspv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_dspv3_ctrl_fields[] = {
    { "DSPDIS", 0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_dspv3_id_fields[] = {
    { "DSPID",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugReg dsp_dspv3_regs[] = {
    { "DEBUG",  0x0,    NULL,                   0 },
    { "CTRL",   0x1,    dsp_dspv3_ctrl_fields,  ARRAY_SIZE(dsp_dspv3_ctrl_fields) },
    { "ID",     0x2,    dsp_dspv3_id_fields,    ARRAY_SIZE(dsp_dspv3_id_fields) },
};

const DebugRegs ifx_dsp_dspv3_debug_regs = {
    .regs = dsp_dspv3_regs,
    .count = ARRAY_SIZE(dsp_dspv3_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_equalizer_conf1_fields[] = {
    { "RES_RW1_RW2",    0x00000001, 0,  NULL,   0 },
    { "RES_RX_BASE",    0x00000004, 2,  NULL,   0 },
    { "RES_BPAR_BASE",  0x00000008, 3,  NULL,   0 },
    { "RES_SOUT_BASE",  0x00000010, 4,  NULL,   0 },
    { "RES_HOUT_BASE",  0x00000020, 5,  NULL,   0 },
    { "RES_ELAT_BASE",  0x00000080, 7,  NULL,   0 },
    { "RES_EMR_BASE",   0x00000800, 11, NULL,   0 },
    { "RES_EML_BASE",   0x00001000, 12, NULL,   0 },
    { "RES_EPR_BASE",   0x00002000, 13, NULL,   0 },
    { "RES_EPL_BASE",   0x00004000, 14, NULL,   0 },
    { "RES_EB_BASE",    0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_equalizer_conf2_fields[] = {
    { "HW_ENA_EQ",  0x00000001, 0,  NULL,   0 },
    { "RES_EQ",     0x00000002, 1,  NULL,   0 },
    { "EQ_ON",      0x00000004, 2,  NULL,   0 },
    { "RES_ALL",    0x00000100, 8,  NULL,   0 },
    { "S_SEG",      0x00000200, 9,  NULL,   0 },
    { "S_COMB",     0x00000400, 10, NULL,   0 },
    { "EQ_FLAG_RD", 0x00000800, 11, NULL,   0 },
    { "PC_EQ_0",    0x00001000, 12, NULL,   0 },
    { "PC_EQ_1",    0x00002000, 13, NULL,   0 },
    { "EQ_RIGHT",   0x00004000, 14, NULL,   0 },
    { "EQ_EDGE",    0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_equalizer_status_fields[] = {
    { "EQ_BUSY",    0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_equalizer_conf_cnt_fields[] = {
    { "C_EQ",   0x0000003F, 0,  NULL,   0 },
};

static const DebugRegField dsp_equalizer_stat_cnt_fields[] = {
    { "S_EQ",   0x0000003F, 0,  NULL,   0 },
};

static const DebugRegField dsp_equalizer_sc_sout_fields[] = {
    { "SC7_0",  0x000000FF, 0,  NULL,   0 },
    { "SC8",    0x00000100, 8,  NULL,   0 },
    { "SC12_9", 0x00001E00, 9,  NULL,   0 },
    { "SC13",   0x00002000, 13, NULL,   0 },
    { "SC14",   0x00004000, 14, NULL,   0 },
    { "SC15",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_equalizer_squal_fields[] = {
    { "SQ", 0x0000FFFF, 0,  NULL,   0 },
};

static const DebugReg dsp_equalizer_regs[] = {
    { "CONF1",      0x0,    dsp_equalizer_conf1_fields,     ARRAY_SIZE(dsp_equalizer_conf1_fields) },
    { "CONF2",      0x1,    dsp_equalizer_conf2_fields,     ARRAY_SIZE(dsp_equalizer_conf2_fields) },
    { "STATUS",     0x2,    dsp_equalizer_status_fields,    ARRAY_SIZE(dsp_equalizer_status_fields) },
    { "CONF_CNT",   0x3,    dsp_equalizer_conf_cnt_fields,  ARRAY_SIZE(dsp_equalizer_conf_cnt_fields) },
    { "STAT_CNT",   0x4,    dsp_equalizer_stat_cnt_fields,  ARRAY_SIZE(dsp_equalizer_stat_cnt_fields) },
    { "SC_SOUT",    0x5,    dsp_equalizer_sc_sout_fields,   ARRAY_SIZE(dsp_equalizer_sc_sout_fields) },
    { "SQUAL",      0x6,    dsp_equalizer_squal_fields,     ARRAY_SIZE(dsp_equalizer_squal_fields) },
};

const DebugRegs ifx_dsp_equalizer_debug_regs = {
    .regs = dsp_equalizer_regs,
    .count = ARRAY_SIZE(dsp_equalizer_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_i2s_ctrl_fields[] = {
    { "I2SON",      0x00000001, 0,  NULL,   0 },
    { "I2STXSTART", 0x00000002, 1,  NULL,   0 },
    { "I2SRXSTART", 0x00000004, 2,  NULL,   0 },
    { "TXPCM",      0x00000020, 5,  NULL,   0 },
    { "RXPCM",      0x00000040, 6,  NULL,   0 },
    { "DAI_EN",     0x00000080, 7,  NULL,   0 },
};

static const DebugRegField dsp_i2s_csel_fields[] = {
    { "TXCLKSEL",   0x00000003, 0,  NULL,   0 },
    { "CLK0SEL",    0x0000000C, 2,  NULL,   0 },
    { "RXCLKSEL",   0x00000030, 4,  NULL,   0 },
    { "CLK1SEL",    0x000000C0, 6,  NULL,   0 },
};

static const DebugRegField dsp_i2s_rwaddr_fields[] = {
    { "RDADDR", 0x0000003F, 0,  NULL,   0 },
    { "WRADDR", 0x00003F00, 8,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_num0_fields_fref_values[] = {
    { "MODULE_CLOCK",   0x00000000 },
    { "CLOCK_104MHZ",   0x00001000 },
};

static const DebugRegField dsp_i2s_num0_fields[] = {
    { "NUMERATOR",  0x000007FF, 0,  NULL,                               0 },
    { "FREF",       0x00003000, 12, dsp_i2s_num0_fields_fref_values,    ARRAY_SIZE(dsp_i2s_num0_fields_fref_values) },
};

static const DebugRegField dsp_i2s_den0_fields[] = {
    { "DENOMINATOR",    0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_num1_fields_fref_values[] = {
    { "MODULE_CLOCK",   0x00000000 },
    { "CLOCK_104MHZ",   0x00001000 },
};

static const DebugRegField dsp_i2s_num1_fields[] = {
    { "NUMERATOR",  0x000007FF, 0,  NULL,                               0 },
    { "FREF",       0x00003000, 12, dsp_i2s_num1_fields_fref_values,    ARRAY_SIZE(dsp_i2s_num1_fields_fref_values) },
};

static const DebugRegField dsp_i2s_den1_fields[] = {
    { "DENOMINATOR",    0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_rxconf_fields_period_values[] = {
    { "CLOCKS_64",  0x00000000 },
    { "CLOCKS_48",  0x00000008 },
    { "CLOCKS_32",  0x00000010 },
};

static const DebugRegValue dsp_i2s_rxconf_fields_width_values[] = {
    { "BITS_16",    0x00000000 },
    { "BITS_18",    0x00000080 },
    { "BITS_20",    0x000000A0 },
    { "BITS_24",    0x000000C0 },
    { "BITS_32",    0x000000E0 },
};

static const DebugRegField dsp_i2s_rxconf_fields[] = {
    { "EDGE",       0x00000001, 0,  NULL,                                   0 },
    { "DEL",        0x00000002, 1,  NULL,                                   0 },
    { "POL",        0x00000004, 2,  NULL,                                   0 },
    { "PERIOD",     0x00000018, 3,  dsp_i2s_rxconf_fields_period_values,    ARRAY_SIZE(dsp_i2s_rxconf_fields_period_values) },
    { "WIDTH",      0x000000E0, 5,  dsp_i2s_rxconf_fields_width_values,     ARRAY_SIZE(dsp_i2s_rxconf_fields_width_values) },
    { "ALIGN",      0x00000100, 8,  NULL,                                   0 },
    { "CLK1_OUT",   0x00002000, 13, NULL,                                   0 },
    { "CLK1_CONT",  0x00004000, 14, NULL,                                   0 },
    { "WA1_LEN",    0x00008000, 15, NULL,                                   0 },
};

static const DebugRegField dsp_i2s_rxintaddr_fields[] = {
    { "RXINTPTR",   0x0000003F, 0,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_txconf_fields_period_values[] = {
    { "CLOCKS_64",  0x00000000 },
    { "CLOCKS_48",  0x00000008 },
    { "CLOCKS_32",  0x00000010 },
};

static const DebugRegValue dsp_i2s_txconf_fields_width_values[] = {
    { "BITS_16",    0x00000000 },
    { "BITS_18",    0x00000080 },
    { "BITS_20",    0x000000A0 },
    { "BITS_24",    0x000000C0 },
    { "BITS_32",    0x000000E0 },
};

static const DebugRegValue dsp_i2s_txconf_fields_mono_values[] = {
    { "STEREO", 0x00000000 },
    { "RIGHT",  0x00000400 },
    { "LEFT",   0x00000600 },
};

static const DebugRegField dsp_i2s_txconf_fields[] = {
    { "EDGE",       0x00000001, 0,  NULL,                                   0 },
    { "DEL",        0x00000002, 1,  NULL,                                   0 },
    { "POL",        0x00000004, 2,  NULL,                                   0 },
    { "PERIOD",     0x00000018, 3,  dsp_i2s_txconf_fields_period_values,    ARRAY_SIZE(dsp_i2s_txconf_fields_period_values) },
    { "WIDTH",      0x000000E0, 5,  dsp_i2s_txconf_fields_width_values,     ARRAY_SIZE(dsp_i2s_txconf_fields_width_values) },
    { "ALIGN",      0x00000100, 8,  NULL,                                   0 },
    { "MONO",       0x00000600, 9,  dsp_i2s_txconf_fields_mono_values,      ARRAY_SIZE(dsp_i2s_txconf_fields_mono_values) },
    { "MUTE_L",     0x00000800, 11, NULL,                                   0 },
    { "MUTE_R",     0x00001000, 12, NULL,                                   0 },
    { "CLK0_OUT",   0x00002000, 13, NULL,                                   0 },
    { "CLK0_CONT",  0x00004000, 14, NULL,                                   0 },
    { "WA0_LEN",    0x00008000, 15, NULL,                                   0 },
};

static const DebugRegField dsp_i2s_txintaddr_fields[] = {
    { "TXINTPTR",   0x0000003F, 0,  NULL,   0 },
};

static const DebugReg dsp_i2s_regs[] = {
    { "CTRL",       0x0,    dsp_i2s_ctrl_fields,        ARRAY_SIZE(dsp_i2s_ctrl_fields) },
    { "CSEL",       0x1,    dsp_i2s_csel_fields,        ARRAY_SIZE(dsp_i2s_csel_fields) },
    { "RWADDR",     0x2,    dsp_i2s_rwaddr_fields,      ARRAY_SIZE(dsp_i2s_rwaddr_fields) },
    { "NUM0",       0x3,    dsp_i2s_num0_fields,        ARRAY_SIZE(dsp_i2s_num0_fields) },
    { "DEN0",       0x4,    dsp_i2s_den0_fields,        ARRAY_SIZE(dsp_i2s_den0_fields) },
    { "NUM1",       0x5,    dsp_i2s_num1_fields,        ARRAY_SIZE(dsp_i2s_num1_fields) },
    { "DEN1",       0x6,    dsp_i2s_den1_fields,        ARRAY_SIZE(dsp_i2s_den1_fields) },
    { "RXCONF",     0x7,    dsp_i2s_rxconf_fields,      ARRAY_SIZE(dsp_i2s_rxconf_fields) },
    { "RXINTADDR",  0x8,    dsp_i2s_rxintaddr_fields,   ARRAY_SIZE(dsp_i2s_rxintaddr_fields) },
    { "TXCONF",     0x9,    dsp_i2s_txconf_fields,      ARRAY_SIZE(dsp_i2s_txconf_fields) },
    { "TXINTADDR",  0xA,    dsp_i2s_txintaddr_fields,   ARRAY_SIZE(dsp_i2s_txintaddr_fields) },
};

const DebugRegs ifx_dsp_i2s_debug_regs = {
    .regs = dsp_i2s_regs,
    .count = ARRAY_SIZE(dsp_i2s_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_i2s_tx_ctrl_fields[] = {
    { "I2SON",      0x00000001, 0,  NULL,   0 },
    { "I2STXSTART", 0x00000002, 1,  NULL,   0 },
    { "TXPCM",      0x00000020, 5,  NULL,   0 },
};

static const DebugRegField dsp_i2s_tx_csel_fields[] = {
    { "TXCLKSEL",   0x00000002, 1,  NULL,   0 },
    { "CLKSEL",     0x00000008, 3,  NULL,   0 },
};

static const DebugRegField dsp_i2s_tx_raddr_fields[] = {
    { "RDADDR", 0x0000003F, 0,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_tx_num_fields_fref_values[] = {
    { "MODULE_CLOCK",   0x00000000 },
    { "CLOCK_104MHZ",   0x00001000 },
};

static const DebugRegField dsp_i2s_tx_num_fields[] = {
    { "NUMERATOR",  0x000007FF, 0,  NULL,                               0 },
    { "FREF",       0x00003000, 12, dsp_i2s_tx_num_fields_fref_values,  ARRAY_SIZE(dsp_i2s_tx_num_fields_fref_values) },
};

static const DebugRegField dsp_i2s_tx_den_fields[] = {
    { "DENOMINATOR",    0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_tx_txconf_fields_period_values[] = {
    { "CLOCKS_64",  0x00000000 },
    { "CLOCKS_48",  0x00000008 },
    { "CLOCKS_32",  0x00000010 },
};

static const DebugRegValue dsp_i2s_tx_txconf_fields_width_values[] = {
    { "BITS_16",    0x00000000 },
    { "BITS_18",    0x00000080 },
    { "BITS_20",    0x000000A0 },
    { "BITS_24",    0x000000C0 },
    { "BITS_32",    0x000000E0 },
};

static const DebugRegValue dsp_i2s_tx_txconf_fields_mono_values[] = {
    { "STEREO", 0x00000000 },
    { "RIGHT",  0x00000400 },
    { "LEFT",   0x00000600 },
};

static const DebugRegField dsp_i2s_tx_txconf_fields[] = {
    { "EDGE",       0x00000001, 0,  NULL,                                   0 },
    { "DEL",        0x00000002, 1,  NULL,                                   0 },
    { "POL",        0x00000004, 2,  NULL,                                   0 },
    { "PERIOD",     0x00000018, 3,  dsp_i2s_tx_txconf_fields_period_values, ARRAY_SIZE(dsp_i2s_tx_txconf_fields_period_values) },
    { "WIDTH",      0x000000E0, 5,  dsp_i2s_tx_txconf_fields_width_values,  ARRAY_SIZE(dsp_i2s_tx_txconf_fields_width_values) },
    { "ALIGN",      0x00000100, 8,  NULL,                                   0 },
    { "MONO",       0x00000600, 9,  dsp_i2s_tx_txconf_fields_mono_values,   ARRAY_SIZE(dsp_i2s_tx_txconf_fields_mono_values) },
    { "MUTE_L",     0x00000800, 11, NULL,                                   0 },
    { "MUTE_R",     0x00001000, 12, NULL,                                   0 },
    { "CLK_OUT",    0x00002000, 13, NULL,                                   0 },
    { "CLK_CONT",   0x00004000, 14, NULL,                                   0 },
    { "WA_LEN",     0x00008000, 15, NULL,                                   0 },
};

static const DebugRegField dsp_i2s_tx_txintaddr_fields[] = {
    { "TXINTPTR",   0x0000003F, 0,  NULL,   0 },
};

static const DebugReg dsp_i2s_tx_regs[] = {
    { "CTRL",       0x0,    dsp_i2s_tx_ctrl_fields,         ARRAY_SIZE(dsp_i2s_tx_ctrl_fields) },
    { "CSEL",       0x1,    dsp_i2s_tx_csel_fields,         ARRAY_SIZE(dsp_i2s_tx_csel_fields) },
    { "RADDR",      0x2,    dsp_i2s_tx_raddr_fields,        ARRAY_SIZE(dsp_i2s_tx_raddr_fields) },
    { "NUM",        0x3,    dsp_i2s_tx_num_fields,          ARRAY_SIZE(dsp_i2s_tx_num_fields) },
    { "DEN",        0x4,    dsp_i2s_tx_den_fields,          ARRAY_SIZE(dsp_i2s_tx_den_fields) },
    { "TXCONF",     0x9,    dsp_i2s_tx_txconf_fields,       ARRAY_SIZE(dsp_i2s_tx_txconf_fields) },
    { "TXINTADDR",  0xA,    dsp_i2s_tx_txintaddr_fields,    ARRAY_SIZE(dsp_i2s_tx_txintaddr_fields) },
};

const DebugRegs ifx_dsp_i2s_tx_debug_regs = {
    .regs = dsp_i2s_tx_regs,
    .count = ARRAY_SIZE(dsp_i2s_tx_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_i2s_txv2_data0_fields[] = {
    { "WRADDR", 0x0000001F, 0,  NULL,   0 },
    { "RDADDR", 0x000003E0, 5,  NULL,   0 },
};

static const DebugRegField dsp_i2s_txv2_data1_fields[] = {
    { "WRADDR", 0x0000001F, 0,  NULL,   0 },
    { "RDADDR", 0x000003E0, 5,  NULL,   0 },
};

static const DebugRegValue dsp_i2s_txv2_ctrl_fields_period_values[] = {
    { "CLOCKS_2368",    0x00000000 },
    { "CLOCKS_2176",    0x00000004 },
    { "CLOCKS_3264",    0x00000008 },
};

static const DebugRegValue dsp_i2s_txv2_ctrl_fields_div_values[] = {
    { "DIV1",   0x00000000 },
    { "DIV2",   0x00000010 },
    { "DIV4",   0x00000020 },
};

static const DebugRegField dsp_i2s_txv2_ctrl_fields[] = {
    { "I2SON",          0x00000001, 0,  NULL,                                   0 },
    { "I2STXSTART",     0x00000002, 1,  NULL,                                   0 },
    { "PERIOD",         0x0000000C, 2,  dsp_i2s_txv2_ctrl_fields_period_values, ARRAY_SIZE(dsp_i2s_txv2_ctrl_fields_period_values) },
    { "DIV",            0x00000030, 4,  dsp_i2s_txv2_ctrl_fields_div_values,    ARRAY_SIZE(dsp_i2s_txv2_ctrl_fields_div_values) },
    { "LEFT_ALIGNED",   0x00000040, 6,  NULL,                                   0 },
    { "UNK7",           0x00000080, 7,  NULL,                                   0 },
    { "INTLEVEL",       0x00000F00, 8,  NULL,                                   0 },
};

static const DebugReg dsp_i2s_txv2_regs[] = {
    { "DATA0",  0x0,    dsp_i2s_txv2_data0_fields,  ARRAY_SIZE(dsp_i2s_txv2_data0_fields) },
    { "DATA1",  0x1,    dsp_i2s_txv2_data1_fields,  ARRAY_SIZE(dsp_i2s_txv2_data1_fields) },
    { "CTRL",   0x2,    dsp_i2s_txv2_ctrl_fields,   ARRAY_SIZE(dsp_i2s_txv2_ctrl_fields) },
};

const DebugRegs ifx_dsp_i2s_txv2_debug_regs = {
    .regs = dsp_i2s_txv2_regs,
    .count = ARRAY_SIZE(dsp_i2s_txv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_interrupt_finta0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "MCU3",       0x00000008, 3,  NULL,   0 },
    { "FRAME",      0x00000010, 4,  NULL,   0 },
    { "CODONHI",    0x00000020, 5,  NULL,   0 },
    { "CODONLO",    0x00000040, 6,  NULL,   0 },
    { "MODU",       0x00000080, 7,  NULL,   0 },
    { "CHADEC",     0x00000100, 8,  NULL,   0 },
    { "EQ",         0x00000200, 9,  NULL,   0 },
    { "BBHI",       0x00000400, 10, NULL,   0 },
    { "BBLO",       0x00000800, 11, NULL,   0 },
    { "BB_FULL",    0x00001000, 12, NULL,   0 },
};

static const DebugRegField dsp_interrupt_einta0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "MCU3",       0x00000008, 3,  NULL,   0 },
    { "FRAME",      0x00000010, 4,  NULL,   0 },
    { "CODONHI",    0x00000020, 5,  NULL,   0 },
    { "CODONLO",    0x00000040, 6,  NULL,   0 },
    { "MODU",       0x00000080, 7,  NULL,   0 },
    { "CHADEC",     0x00000100, 8,  NULL,   0 },
    { "EQ",         0x00000200, 9,  NULL,   0 },
    { "BBHI",       0x00000400, 10, NULL,   0 },
    { "BBLO",       0x00000800, 11, NULL,   0 },
    { "BB_FULL",    0x00001000, 12, NULL,   0 },
};

static const DebugRegField dsp_interrupt_rinta0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "MCU3",       0x00000008, 3,  NULL,   0 },
    { "FRAME",      0x00000010, 4,  NULL,   0 },
    { "CODONHI",    0x00000020, 5,  NULL,   0 },
    { "CODONLO",    0x00000040, 6,  NULL,   0 },
    { "MODU",       0x00000080, 7,  NULL,   0 },
    { "CHADEC",     0x00000100, 8,  NULL,   0 },
    { "EQ",         0x00000200, 9,  NULL,   0 },
    { "BBHI",       0x00000400, 10, NULL,   0 },
    { "BBLO",       0x00000800, 11, NULL,   0 },
    { "BB_FULL",    0x00001000, 12, NULL,   0 },
};

static const DebugRegField dsp_interrupt_sinta0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "MCU3",       0x00000008, 3,  NULL,   0 },
    { "FRAME",      0x00000010, 4,  NULL,   0 },
    { "CODONHI",    0x00000020, 5,  NULL,   0 },
    { "CODONLO",    0x00000040, 6,  NULL,   0 },
    { "MODU",       0x00000080, 7,  NULL,   0 },
    { "CHADEC",     0x00000100, 8,  NULL,   0 },
    { "EQ",         0x00000200, 9,  NULL,   0 },
    { "BBHI",       0x00000400, 10, NULL,   0 },
    { "BBLO",       0x00000800, 11, NULL,   0 },
    { "BB_FULL",    0x00001000, 12, NULL,   0 },
};

static const DebugRegField dsp_interrupt_fintb0_fields[] = {
    { "I2S1TX",     0x00000001, 0,  NULL,   0 },
    { "I2S1RX",     0x00000002, 1,  NULL,   0 },
    { "I2S2TX",     0x00000004, 2,  NULL,   0 },
    { "I2S2RX",     0x00000008, 3,  NULL,   0 },
    { "VBRX",       0x00000020, 5,  NULL,   0 },
    { "VBTX",       0x00000040, 6,  NULL,   0 },
    { "SSC1RX",     0x00000080, 7,  NULL,   0 },
    { "SSC1TX",     0x00000100, 8,  NULL,   0 },
    { "SSC1ERR",    0x00000200, 9,  NULL,   0 },
    { "SYSMCU",     0x00000400, 10, NULL,   0 },
    { "I2S3TX",     0x00000800, 11, NULL,   0 },
};

static const DebugRegField dsp_interrupt_eintb0_fields[] = {
    { "I2S1TX",     0x00000001, 0,  NULL,   0 },
    { "I2S1RX",     0x00000002, 1,  NULL,   0 },
    { "I2S2TX",     0x00000004, 2,  NULL,   0 },
    { "I2S2RX",     0x00000008, 3,  NULL,   0 },
    { "VBRX",       0x00000020, 5,  NULL,   0 },
    { "VBTX",       0x00000040, 6,  NULL,   0 },
    { "SSC1RX",     0x00000080, 7,  NULL,   0 },
    { "SSC1TX",     0x00000100, 8,  NULL,   0 },
    { "SSC1ERR",    0x00000200, 9,  NULL,   0 },
    { "SYSMCU",     0x00000400, 10, NULL,   0 },
    { "I2S3TX",     0x00000800, 11, NULL,   0 },
};

static const DebugRegField dsp_interrupt_rintb0_fields[] = {
    { "I2S1TX",     0x00000001, 0,  NULL,   0 },
    { "I2S1RX",     0x00000002, 1,  NULL,   0 },
    { "I2S2TX",     0x00000004, 2,  NULL,   0 },
    { "I2S2RX",     0x00000008, 3,  NULL,   0 },
    { "VBRX",       0x00000020, 5,  NULL,   0 },
    { "VBTX",       0x00000040, 6,  NULL,   0 },
    { "SSC1RX",     0x00000080, 7,  NULL,   0 },
    { "SSC1TX",     0x00000100, 8,  NULL,   0 },
    { "SSC1ERR",    0x00000200, 9,  NULL,   0 },
    { "SYSMCU",     0x00000400, 10, NULL,   0 },
    { "I2S3TX",     0x00000800, 11, NULL,   0 },
};

static const DebugRegField dsp_interrupt_sintb0_fields[] = {
    { "I2S1TX",     0x00000001, 0,  NULL,   0 },
    { "I2S1RX",     0x00000002, 1,  NULL,   0 },
    { "I2S2TX",     0x00000004, 2,  NULL,   0 },
    { "I2S2RX",     0x00000008, 3,  NULL,   0 },
    { "VBRX",       0x00000020, 5,  NULL,   0 },
    { "VBTX",       0x00000040, 6,  NULL,   0 },
    { "SSC1RX",     0x00000080, 7,  NULL,   0 },
    { "SSC1TX",     0x00000100, 8,  NULL,   0 },
    { "SSC1ERR",    0x00000200, 9,  NULL,   0 },
    { "SYSMCU",     0x00000400, 10, NULL,   0 },
    { "I2S3TX",     0x00000800, 11, NULL,   0 },
};

static const DebugRegField dsp_interrupt_fint1_fields[] = {
    { "CIPH",       0x00000001, 0,  NULL,   0 },
    { "TMR10",      0x00000002, 1,  NULL,   0 },
    { "TMR11",      0x00000004, 2,  NULL,   0 },
    { "TMR2",       0x00000008, 3,  NULL,   0 },
    { "DSPIN0HI",   0x00000010, 4,  NULL,   0 },
    { "DSPIN0LO",   0x00000020, 5,  NULL,   0 },
    { "DSPIN1HI",   0x00000040, 6,  NULL,   0 },
    { "DSPIN1LO",   0x00000080, 7,  NULL,   0 },
    { "MONIN1HI",   0x00000100, 8,  NULL,   0 },
    { "MONIN1LO",   0x00000200, 9,  NULL,   0 },
    { "MONIN2HI",   0x00000400, 10, NULL,   0 },
    { "MONIN2LO",   0x00000800, 11, NULL,   0 },
    { "MONIN3HI",   0x00001000, 12, NULL,   0 },
    { "MONIN3LO",   0x00002000, 13, NULL,   0 },
    { "MONIN4HI",   0x00004000, 14, NULL,   0 },
    { "MONIN4LO",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_eint1_fields[] = {
    { "CIPH",       0x00000001, 0,  NULL,   0 },
    { "TMR10",      0x00000002, 1,  NULL,   0 },
    { "TMR11",      0x00000004, 2,  NULL,   0 },
    { "TMR2",       0x00000008, 3,  NULL,   0 },
    { "DSPIN0HI",   0x00000010, 4,  NULL,   0 },
    { "DSPIN0LO",   0x00000020, 5,  NULL,   0 },
    { "DSPIN1HI",   0x00000040, 6,  NULL,   0 },
    { "DSPIN1LO",   0x00000080, 7,  NULL,   0 },
    { "MONIN1HI",   0x00000100, 8,  NULL,   0 },
    { "MONIN1LO",   0x00000200, 9,  NULL,   0 },
    { "MONIN2HI",   0x00000400, 10, NULL,   0 },
    { "MONIN2LO",   0x00000800, 11, NULL,   0 },
    { "MONIN3HI",   0x00001000, 12, NULL,   0 },
    { "MONIN3LO",   0x00002000, 13, NULL,   0 },
    { "MONIN4HI",   0x00004000, 14, NULL,   0 },
    { "MONIN4LO",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_rint1_fields[] = {
    { "CIPH",       0x00000001, 0,  NULL,   0 },
    { "TMR10",      0x00000002, 1,  NULL,   0 },
    { "TMR11",      0x00000004, 2,  NULL,   0 },
    { "TMR2",       0x00000008, 3,  NULL,   0 },
    { "DSPIN0HI",   0x00000010, 4,  NULL,   0 },
    { "DSPIN0LO",   0x00000020, 5,  NULL,   0 },
    { "DSPIN1HI",   0x00000040, 6,  NULL,   0 },
    { "DSPIN1LO",   0x00000080, 7,  NULL,   0 },
    { "MONIN1HI",   0x00000100, 8,  NULL,   0 },
    { "MONIN1LO",   0x00000200, 9,  NULL,   0 },
    { "MONIN2HI",   0x00000400, 10, NULL,   0 },
    { "MONIN2LO",   0x00000800, 11, NULL,   0 },
    { "MONIN3HI",   0x00001000, 12, NULL,   0 },
    { "MONIN3LO",   0x00002000, 13, NULL,   0 },
    { "MONIN4HI",   0x00004000, 14, NULL,   0 },
    { "MONIN4LO",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_sint1_fields[] = {
    { "CIPH",       0x00000001, 0,  NULL,   0 },
    { "TMR10",      0x00000002, 1,  NULL,   0 },
    { "TMR11",      0x00000004, 2,  NULL,   0 },
    { "TMR2",       0x00000008, 3,  NULL,   0 },
    { "DSPIN0HI",   0x00000010, 4,  NULL,   0 },
    { "DSPIN0LO",   0x00000020, 5,  NULL,   0 },
    { "DSPIN1HI",   0x00000040, 6,  NULL,   0 },
    { "DSPIN1LO",   0x00000080, 7,  NULL,   0 },
    { "MONIN1HI",   0x00000100, 8,  NULL,   0 },
    { "MONIN1LO",   0x00000200, 9,  NULL,   0 },
    { "MONIN2HI",   0x00000400, 10, NULL,   0 },
    { "MONIN2LO",   0x00000800, 11, NULL,   0 },
    { "MONIN3HI",   0x00001000, 12, NULL,   0 },
    { "MONIN3LO",   0x00002000, 13, NULL,   0 },
    { "MONIN4HI",   0x00004000, 14, NULL,   0 },
    { "MONIN4LO",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_fint2_fields[] = {
    { "FW0",    0x00000001, 0,  NULL,   0 },
    { "FW1",    0x00000002, 1,  NULL,   0 },
    { "FW2",    0x00000004, 2,  NULL,   0 },
    { "FW3",    0x00000008, 3,  NULL,   0 },
    { "FW4",    0x00000010, 4,  NULL,   0 },
    { "FW5",    0x00000020, 5,  NULL,   0 },
    { "FW6",    0x00000040, 6,  NULL,   0 },
    { "FW7",    0x00000080, 7,  NULL,   0 },
    { "FW8",    0x00000100, 8,  NULL,   0 },
    { "FW9",    0x00000200, 9,  NULL,   0 },
    { "FW10",   0x00000400, 10, NULL,   0 },
    { "FW11",   0x00000800, 11, NULL,   0 },
    { "FW12",   0x00001000, 12, NULL,   0 },
    { "FW13",   0x00002000, 13, NULL,   0 },
    { "FW14",   0x00004000, 14, NULL,   0 },
    { "FW15",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_eint2_fields[] = {
    { "EFW0",   0x00000001, 0,  NULL,   0 },
    { "EFW1",   0x00000002, 1,  NULL,   0 },
    { "EFW2",   0x00000004, 2,  NULL,   0 },
    { "EFW3",   0x00000008, 3,  NULL,   0 },
    { "EFW4",   0x00000010, 4,  NULL,   0 },
    { "EFW5",   0x00000020, 5,  NULL,   0 },
    { "EFW6",   0x00000040, 6,  NULL,   0 },
    { "EFW7",   0x00000080, 7,  NULL,   0 },
    { "EFW8",   0x00000100, 8,  NULL,   0 },
    { "EFW9",   0x00000200, 9,  NULL,   0 },
    { "EFW10",  0x00000400, 10, NULL,   0 },
    { "EFW11",  0x00000800, 11, NULL,   0 },
    { "EFW12",  0x00001000, 12, NULL,   0 },
    { "EFW13",  0x00002000, 13, NULL,   0 },
    { "EFW14",  0x00004000, 14, NULL,   0 },
    { "EFW15",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_rint2_fields[] = {
    { "RFW0",   0x00000001, 0,  NULL,   0 },
    { "RFW1",   0x00000002, 1,  NULL,   0 },
    { "RFW2",   0x00000004, 2,  NULL,   0 },
    { "RFW3",   0x00000008, 3,  NULL,   0 },
    { "RFW4",   0x00000010, 4,  NULL,   0 },
    { "RFW5",   0x00000020, 5,  NULL,   0 },
    { "RFW6",   0x00000040, 6,  NULL,   0 },
    { "RFW7",   0x00000080, 7,  NULL,   0 },
    { "RFW8",   0x00000100, 8,  NULL,   0 },
    { "RFW9",   0x00000200, 9,  NULL,   0 },
    { "RFW10",  0x00000400, 10, NULL,   0 },
    { "RFW11",  0x00000800, 11, NULL,   0 },
    { "RFW12",  0x00001000, 12, NULL,   0 },
    { "RFW13",  0x00002000, 13, NULL,   0 },
    { "RFW14",  0x00004000, 14, NULL,   0 },
    { "RFW15",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_sint2_fields[] = {
    { "SFW0",   0x00000001, 0,  NULL,   0 },
    { "SFW1",   0x00000002, 1,  NULL,   0 },
    { "SFW2",   0x00000004, 2,  NULL,   0 },
    { "SFW3",   0x00000008, 3,  NULL,   0 },
    { "SFW4",   0x00000010, 4,  NULL,   0 },
    { "SFW5",   0x00000020, 5,  NULL,   0 },
    { "SFW6",   0x00000040, 6,  NULL,   0 },
    { "SFW7",   0x00000080, 7,  NULL,   0 },
    { "SFW8",   0x00000100, 8,  NULL,   0 },
    { "SFW9",   0x00000200, 9,  NULL,   0 },
    { "SFW10",  0x00000400, 10, NULL,   0 },
    { "SFW11",  0x00000800, 11, NULL,   0 },
    { "SFW12",  0x00001000, 12, NULL,   0 },
    { "SFW13",  0x00002000, 13, NULL,   0 },
    { "SFW14",  0x00004000, 14, NULL,   0 },
    { "SFW15",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_interrupt_tomcu_fields[] = {
    { "TOMCU0", 0x00000001, 0,  NULL,   0 },
    { "TOMCU1", 0x00000002, 1,  NULL,   0 },
    { "TOMCU2", 0x00000004, 2,  NULL,   0 },
    { "TOMCU3", 0x00000008, 3,  NULL,   0 },
};

static const DebugReg dsp_interrupt_regs[] = {
    { "FINTA0", 0x0,    dsp_interrupt_finta0_fields,    ARRAY_SIZE(dsp_interrupt_finta0_fields) },
    { "EINTA0", 0x1,    dsp_interrupt_einta0_fields,    ARRAY_SIZE(dsp_interrupt_einta0_fields) },
    { "RINTA0", 0x2,    dsp_interrupt_rinta0_fields,    ARRAY_SIZE(dsp_interrupt_rinta0_fields) },
    { "SINTA0", 0x3,    dsp_interrupt_sinta0_fields,    ARRAY_SIZE(dsp_interrupt_sinta0_fields) },
    { "FINTB0", 0x4,    dsp_interrupt_fintb0_fields,    ARRAY_SIZE(dsp_interrupt_fintb0_fields) },
    { "EINTB0", 0x5,    dsp_interrupt_eintb0_fields,    ARRAY_SIZE(dsp_interrupt_eintb0_fields) },
    { "RINTB0", 0x6,    dsp_interrupt_rintb0_fields,    ARRAY_SIZE(dsp_interrupt_rintb0_fields) },
    { "SINTB0", 0x7,    dsp_interrupt_sintb0_fields,    ARRAY_SIZE(dsp_interrupt_sintb0_fields) },
    { "FINT1",  0x8,    dsp_interrupt_fint1_fields,     ARRAY_SIZE(dsp_interrupt_fint1_fields) },
    { "EINT1",  0x9,    dsp_interrupt_eint1_fields,     ARRAY_SIZE(dsp_interrupt_eint1_fields) },
    { "RINT1",  0xA,    dsp_interrupt_rint1_fields,     ARRAY_SIZE(dsp_interrupt_rint1_fields) },
    { "SINT1",  0xB,    dsp_interrupt_sint1_fields,     ARRAY_SIZE(dsp_interrupt_sint1_fields) },
    { "FINT2",  0xC,    dsp_interrupt_fint2_fields,     ARRAY_SIZE(dsp_interrupt_fint2_fields) },
    { "EINT2",  0xD,    dsp_interrupt_eint2_fields,     ARRAY_SIZE(dsp_interrupt_eint2_fields) },
    { "RINT2",  0xE,    dsp_interrupt_rint2_fields,     ARRAY_SIZE(dsp_interrupt_rint2_fields) },
    { "SINT2",  0xF,    dsp_interrupt_sint2_fields,     ARRAY_SIZE(dsp_interrupt_sint2_fields) },
    { "TOMCU",  0x10,   dsp_interrupt_tomcu_fields,     ARRAY_SIZE(dsp_interrupt_tomcu_fields) },
    { "UNK11",  0x11,   NULL,                           0 },
    { "UNK12",  0x12,   NULL,                           0 },
    { "UNK13",  0x13,   NULL,                           0 },
    { "UNK14",  0x14,   NULL,                           0 },
    { "UNK15",  0x15,   NULL,                           0 },
};

const DebugRegs ifx_dsp_interrupt_debug_regs = {
    .regs = dsp_interrupt_regs,
    .count = ARRAY_SIZE(dsp_interrupt_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_interruptv2_fint0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "TXSTART",    0x00000020, 5,  NULL,   0 },
    { "EQSTART",    0x00000040, 6,  NULL,   0 },
    { "FCSTART",    0x00000080, 7,  NULL,   0 },
    { "MONSTART",   0x00000100, 8,  NULL,   0 },
    { "SCSTART",    0x00000200, 9,  NULL,   0 },
    { "TXSTOP",     0x00000400, 10, NULL,   0 },
    { "EQSTOP",     0x00000800, 11, NULL,   0 },
    { "FCSTOP",     0x00001000, 12, NULL,   0 },
    { "I2STX",      0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_eint0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "TXSTART",    0x00000020, 5,  NULL,   0 },
    { "EQSTART",    0x00000040, 6,  NULL,   0 },
    { "FCSTART",    0x00000080, 7,  NULL,   0 },
    { "MONSTART",   0x00000100, 8,  NULL,   0 },
    { "SCSTART",    0x00000200, 9,  NULL,   0 },
    { "TXSTOP",     0x00000400, 10, NULL,   0 },
    { "EQSTOP",     0x00000800, 11, NULL,   0 },
    { "FCSTOP",     0x00001000, 12, NULL,   0 },
    { "I2STX",      0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_rint0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "TXSTART",    0x00000020, 5,  NULL,   0 },
    { "EQSTART",    0x00000040, 6,  NULL,   0 },
    { "FCSTART",    0x00000080, 7,  NULL,   0 },
    { "MONSTART",   0x00000100, 8,  NULL,   0 },
    { "SCSTART",    0x00000200, 9,  NULL,   0 },
    { "TXSTOP",     0x00000400, 10, NULL,   0 },
    { "EQSTOP",     0x00000800, 11, NULL,   0 },
    { "FCSTOP",     0x00001000, 12, NULL,   0 },
    { "I2STX",      0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_sint0_fields[] = {
    { "MCU0",       0x00000001, 0,  NULL,   0 },
    { "MCU1",       0x00000002, 1,  NULL,   0 },
    { "MCU2",       0x00000004, 2,  NULL,   0 },
    { "TXSTART",    0x00000020, 5,  NULL,   0 },
    { "EQSTART",    0x00000040, 6,  NULL,   0 },
    { "FCSTART",    0x00000080, 7,  NULL,   0 },
    { "MONSTART",   0x00000100, 8,  NULL,   0 },
    { "SCSTART",    0x00000200, 9,  NULL,   0 },
    { "TXSTOP",     0x00000400, 10, NULL,   0 },
    { "EQSTOP",     0x00000800, 11, NULL,   0 },
    { "FCSTOP",     0x00001000, 12, NULL,   0 },
    { "I2STX",      0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_fint1_fields[] = {
    { "MCU3",   0x00000001, 0,  NULL,   0 },
    { "AFE",    0x00000002, 1,  NULL,   0 },
    { "CIPH",   0x00000004, 2,  NULL,   0 },
    { "MODU",   0x00000008, 3,  NULL,   0 },
    { "TPU14",  0x00000010, 4,  NULL,   0 },
    { "TMR10",  0x00000020, 5,  NULL,   0 },
    { "TMR11",  0x00000040, 6,  NULL,   0 },
    { "TMR2",   0x00000080, 7,  NULL,   0 },
    { "TPU15",  0x00000200, 9,  NULL,   0 },
};

static const DebugRegField dsp_interruptv2_eint1_fields[] = {
    { "MCU3",   0x00000001, 0,  NULL,   0 },
    { "AFE",    0x00000002, 1,  NULL,   0 },
    { "CIPH",   0x00000004, 2,  NULL,   0 },
    { "MODU",   0x00000008, 3,  NULL,   0 },
    { "TPU14",  0x00000010, 4,  NULL,   0 },
    { "TMR10",  0x00000020, 5,  NULL,   0 },
    { "TMR11",  0x00000040, 6,  NULL,   0 },
    { "TMR2",   0x00000080, 7,  NULL,   0 },
    { "TPU15",  0x00000200, 9,  NULL,   0 },
};

static const DebugRegField dsp_interruptv2_rint1_fields[] = {
    { "MCU3",   0x00000001, 0,  NULL,   0 },
    { "AFE",    0x00000002, 1,  NULL,   0 },
    { "CIPH",   0x00000004, 2,  NULL,   0 },
    { "MODU",   0x00000008, 3,  NULL,   0 },
    { "TPU14",  0x00000010, 4,  NULL,   0 },
    { "TMR10",  0x00000020, 5,  NULL,   0 },
    { "TMR11",  0x00000040, 6,  NULL,   0 },
    { "TMR2",   0x00000080, 7,  NULL,   0 },
    { "TPU15",  0x00000200, 9,  NULL,   0 },
};

static const DebugRegField dsp_interruptv2_sint1_fields[] = {
    { "MCU3",   0x00000001, 0,  NULL,   0 },
    { "AFE",    0x00000002, 1,  NULL,   0 },
    { "CIPH",   0x00000004, 2,  NULL,   0 },
    { "MODU",   0x00000008, 3,  NULL,   0 },
    { "TPU14",  0x00000010, 4,  NULL,   0 },
    { "TMR10",  0x00000020, 5,  NULL,   0 },
    { "TMR11",  0x00000040, 6,  NULL,   0 },
    { "TMR2",   0x00000080, 7,  NULL,   0 },
    { "TPU15",  0x00000200, 9,  NULL,   0 },
};

static const DebugRegField dsp_interruptv2_fint2_fields[] = {
    { "EQPOS",      0x00000001, 0,  NULL,   0 },
    { "FCPOS",      0x00000002, 1,  NULL,   0 },
    { "SCFULL",     0x00000008, 3,  NULL,   0 },
    { "EQDONE",     0x00000010, 4,  NULL,   0 },
    { "FCDONE",     0x00000020, 5,  NULL,   0 },
    { "ASC0A",      0x00000040, 6,  NULL,   0 },
    { "ASC0B",      0x00000200, 9,  NULL,   0 },
    { "MONDONE",    0x00002000, 13, NULL,   0 },
    { "MON2DONE",   0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_eint2_fields[] = {
    { "EQPOS",      0x00000001, 0,  NULL,   0 },
    { "FCPOS",      0x00000002, 1,  NULL,   0 },
    { "SCFULL",     0x00000008, 3,  NULL,   0 },
    { "EQDONE",     0x00000010, 4,  NULL,   0 },
    { "FCDONE",     0x00000020, 5,  NULL,   0 },
    { "ASC0A",      0x00000040, 6,  NULL,   0 },
    { "ASC0B",      0x00000200, 9,  NULL,   0 },
    { "MONDONE",    0x00002000, 13, NULL,   0 },
    { "MON2DONE",   0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_rint2_fields[] = {
    { "EQPOS",      0x00000001, 0,  NULL,   0 },
    { "FCPOS",      0x00000002, 1,  NULL,   0 },
    { "SCFULL",     0x00000008, 3,  NULL,   0 },
    { "EQDONE",     0x00000010, 4,  NULL,   0 },
    { "FCDONE",     0x00000020, 5,  NULL,   0 },
    { "ASC0A",      0x00000040, 6,  NULL,   0 },
    { "ASC0B",      0x00000200, 9,  NULL,   0 },
    { "MONDONE",    0x00002000, 13, NULL,   0 },
    { "MON2DONE",   0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_sint2_fields[] = {
    { "EQPOS",      0x00000001, 0,  NULL,   0 },
    { "FCPOS",      0x00000002, 1,  NULL,   0 },
    { "SCFULL",     0x00000008, 3,  NULL,   0 },
    { "EQDONE",     0x00000010, 4,  NULL,   0 },
    { "FCDONE",     0x00000020, 5,  NULL,   0 },
    { "ASC0A",      0x00000040, 6,  NULL,   0 },
    { "ASC0B",      0x00000200, 9,  NULL,   0 },
    { "MONDONE",    0x00002000, 13, NULL,   0 },
    { "MON2DONE",   0x00004000, 14, NULL,   0 },
};

static const DebugRegField dsp_interruptv2_tomcu_fields[] = {
    { "TOMCU0", 0x00000001, 0,  NULL,   0 },
    { "TOMCU1", 0x00000002, 1,  NULL,   0 },
    { "TOMCU2", 0x00000004, 2,  NULL,   0 },
};

static const DebugReg dsp_interruptv2_regs[] = {
    { "FINT0",  0x0,    dsp_interruptv2_fint0_fields,   ARRAY_SIZE(dsp_interruptv2_fint0_fields) },
    { "EINT0",  0x1,    dsp_interruptv2_eint0_fields,   ARRAY_SIZE(dsp_interruptv2_eint0_fields) },
    { "RINT0",  0x2,    dsp_interruptv2_rint0_fields,   ARRAY_SIZE(dsp_interruptv2_rint0_fields) },
    { "SINT0",  0x3,    dsp_interruptv2_sint0_fields,   ARRAY_SIZE(dsp_interruptv2_sint0_fields) },
    { "FINT1",  0x4,    dsp_interruptv2_fint1_fields,   ARRAY_SIZE(dsp_interruptv2_fint1_fields) },
    { "EINT1",  0x5,    dsp_interruptv2_eint1_fields,   ARRAY_SIZE(dsp_interruptv2_eint1_fields) },
    { "RINT1",  0x6,    dsp_interruptv2_rint1_fields,   ARRAY_SIZE(dsp_interruptv2_rint1_fields) },
    { "SINT1",  0x7,    dsp_interruptv2_sint1_fields,   ARRAY_SIZE(dsp_interruptv2_sint1_fields) },
    { "FINT2",  0x8,    dsp_interruptv2_fint2_fields,   ARRAY_SIZE(dsp_interruptv2_fint2_fields) },
    { "EINT2",  0x9,    dsp_interruptv2_eint2_fields,   ARRAY_SIZE(dsp_interruptv2_eint2_fields) },
    { "RINT2",  0xA,    dsp_interruptv2_rint2_fields,   ARRAY_SIZE(dsp_interruptv2_rint2_fields) },
    { "SINT2",  0xB,    dsp_interruptv2_sint2_fields,   ARRAY_SIZE(dsp_interruptv2_sint2_fields) },
    { "TOMCU",  0xC,    dsp_interruptv2_tomcu_fields,   ARRAY_SIZE(dsp_interruptv2_tomcu_fields) },
};

const DebugRegs ifx_dsp_interruptv2_debug_regs = {
    .regs = dsp_interruptv2_regs,
    .count = ARRAY_SIZE(dsp_interruptv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_mcs_cfsta_fields[] = {
    { "CF0",    0x00000001, 0,  NULL,   0 },
    { "CF1",    0x00000002, 1,  NULL,   0 },
    { "CF2",    0x00000004, 2,  NULL,   0 },
    { "CF3",    0x00000008, 3,  NULL,   0 },
    { "CF4",    0x00000010, 4,  NULL,   0 },
    { "CF5",    0x00000020, 5,  NULL,   0 },
    { "CF6",    0x00000040, 6,  NULL,   0 },
    { "CF7",    0x00000080, 7,  NULL,   0 },
    { "CF8",    0x00000100, 8,  NULL,   0 },
    { "CF9",    0x00000200, 9,  NULL,   0 },
    { "CF10",   0x00000400, 10, NULL,   0 },
    { "CF11",   0x00000800, 11, NULL,   0 },
    { "CF12",   0x00001000, 12, NULL,   0 },
    { "CF13",   0x00002000, 13, NULL,   0 },
    { "CF14",   0x00004000, 14, NULL,   0 },
    { "CF15",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_mcs_cfset_fields[] = {
    { "CF0",    0x00000001, 0,  NULL,   0 },
    { "CF1",    0x00000002, 1,  NULL,   0 },
    { "CF2",    0x00000004, 2,  NULL,   0 },
    { "CF3",    0x00000008, 3,  NULL,   0 },
    { "CF4",    0x00000010, 4,  NULL,   0 },
    { "CF5",    0x00000020, 5,  NULL,   0 },
    { "CF6",    0x00000040, 6,  NULL,   0 },
    { "CF7",    0x00000080, 7,  NULL,   0 },
    { "CF8",    0x00000100, 8,  NULL,   0 },
    { "CF9",    0x00000200, 9,  NULL,   0 },
    { "CF10",   0x00000400, 10, NULL,   0 },
    { "CF11",   0x00000800, 11, NULL,   0 },
    { "CF12",   0x00001000, 12, NULL,   0 },
    { "CF13",   0x00002000, 13, NULL,   0 },
    { "CF14",   0x00004000, 14, NULL,   0 },
    { "CF15",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_mcs_cfr_fields[] = {
    { "CF0",    0x00000001, 0,  NULL,   0 },
    { "CF1",    0x00000002, 1,  NULL,   0 },
    { "CF2",    0x00000004, 2,  NULL,   0 },
    { "CF3",    0x00000008, 3,  NULL,   0 },
    { "CF4",    0x00000010, 4,  NULL,   0 },
    { "CF5",    0x00000020, 5,  NULL,   0 },
    { "CF6",    0x00000040, 6,  NULL,   0 },
    { "CF7",    0x00000080, 7,  NULL,   0 },
    { "CF8",    0x00000100, 8,  NULL,   0 },
    { "CF9",    0x00000200, 9,  NULL,   0 },
    { "CF10",   0x00000400, 10, NULL,   0 },
    { "CF11",   0x00000800, 11, NULL,   0 },
    { "CF12",   0x00001000, 12, NULL,   0 },
    { "CF13",   0x00002000, 13, NULL,   0 },
    { "CF14",   0x00004000, 14, NULL,   0 },
    { "CF15",   0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_mcs_mcu_sem_fields[] = {
    { "SEM0",   0x00000001, 0,  NULL,   0 },
    { "SEM1",   0x00000002, 1,  NULL,   0 },
    { "SEM2",   0x00000004, 2,  NULL,   0 },
    { "SEM3",   0x00000008, 3,  NULL,   0 },
    { "SEM4",   0x00000010, 4,  NULL,   0 },
    { "SEM5",   0x00000020, 5,  NULL,   0 },
    { "SEM6",   0x00000040, 6,  NULL,   0 },
    { "SEM7",   0x00000080, 7,  NULL,   0 },
    { "SEM8",   0x00000100, 8,  NULL,   0 },
    { "SEM9",   0x00000200, 9,  NULL,   0 },
    { "SEM10",  0x00000400, 10, NULL,   0 },
    { "SEM11",  0x00000800, 11, NULL,   0 },
    { "SEM12",  0x00001000, 12, NULL,   0 },
    { "SEM13",  0x00002000, 13, NULL,   0 },
    { "SEM14",  0x00004000, 14, NULL,   0 },
    { "SEM15",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_mcs_mcu_sems_fields[] = {
    { "SEM0",   0x00000001, 0,  NULL,   0 },
    { "SEM1",   0x00000002, 1,  NULL,   0 },
    { "SEM2",   0x00000004, 2,  NULL,   0 },
    { "SEM3",   0x00000008, 3,  NULL,   0 },
    { "SEM4",   0x00000010, 4,  NULL,   0 },
    { "SEM5",   0x00000020, 5,  NULL,   0 },
    { "SEM6",   0x00000040, 6,  NULL,   0 },
    { "SEM7",   0x00000080, 7,  NULL,   0 },
    { "SEM8",   0x00000100, 8,  NULL,   0 },
    { "SEM9",   0x00000200, 9,  NULL,   0 },
    { "SEM10",  0x00000400, 10, NULL,   0 },
    { "SEM11",  0x00000800, 11, NULL,   0 },
    { "SEM12",  0x00001000, 12, NULL,   0 },
    { "SEM13",  0x00002000, 13, NULL,   0 },
    { "SEM14",  0x00004000, 14, NULL,   0 },
    { "SEM15",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_mcs_mcu_semr_fields[] = {
    { "SEM0",   0x00000001, 0,  NULL,   0 },
    { "SEM1",   0x00000002, 1,  NULL,   0 },
    { "SEM2",   0x00000004, 2,  NULL,   0 },
    { "SEM3",   0x00000008, 3,  NULL,   0 },
    { "SEM4",   0x00000010, 4,  NULL,   0 },
    { "SEM5",   0x00000020, 5,  NULL,   0 },
    { "SEM6",   0x00000040, 6,  NULL,   0 },
    { "SEM7",   0x00000080, 7,  NULL,   0 },
    { "SEM8",   0x00000100, 8,  NULL,   0 },
    { "SEM9",   0x00000200, 9,  NULL,   0 },
    { "SEM10",  0x00000400, 10, NULL,   0 },
    { "SEM11",  0x00000800, 11, NULL,   0 },
    { "SEM12",  0x00001000, 12, NULL,   0 },
    { "SEM13",  0x00002000, 13, NULL,   0 },
    { "SEM14",  0x00004000, 14, NULL,   0 },
    { "SEM15",  0x00008000, 15, NULL,   0 },
};

static const DebugReg dsp_mcs_regs[] = {
    { "CFSTA",      0x0,    dsp_mcs_cfsta_fields,       ARRAY_SIZE(dsp_mcs_cfsta_fields) },
    { "CFSET",      0x1,    dsp_mcs_cfset_fields,       ARRAY_SIZE(dsp_mcs_cfset_fields) },
    { "CFR",        0x2,    dsp_mcs_cfr_fields,         ARRAY_SIZE(dsp_mcs_cfr_fields) },
    { "MCU_SEM",    0x3,    dsp_mcs_mcu_sem_fields,     ARRAY_SIZE(dsp_mcs_mcu_sem_fields) },
    { "MCU_SEMS",   0x4,    dsp_mcs_mcu_sems_fields,    ARRAY_SIZE(dsp_mcs_mcu_sems_fields) },
    { "MCU_SEMR",   0x5,    dsp_mcs_mcu_semr_fields,    ARRAY_SIZE(dsp_mcs_mcu_semr_fields) },
};

const DebugRegs ifx_dsp_mcs_debug_regs = {
    .regs = dsp_mcs_regs,
    .count = ARRAY_SIZE(dsp_mcs_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_modulator_ctrl_fields[] = {
    { "IQSWAP", 0x00000001, 0,  NULL,   0 },
    { "MSWACT", 0x00000100, 8,  NULL,   0 },
};

static const DebugRegField dsp_modulator_stat_fields[] = {
    { "MSTAT",  0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_int_addr_fields[] = {
    { "MINT_ADDR",  0x000001FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_oci_fields[] = {
    { "VALUE",  0x00000FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_ocq_fields[] = {
    { "VALUE",  0x00000FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_aci_fields[] = {
    { "VALUE",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_acq_fields[] = {
    { "VALUE",  0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulator_fc_fields[] = {
    { "VALUE",  0x00000FFF, 0,  NULL,   0 },
};

static const DebugReg dsp_modulator_regs[] = {
    { "CTRL",       0x0,    dsp_modulator_ctrl_fields,      ARRAY_SIZE(dsp_modulator_ctrl_fields) },
    { "STAT",       0x1,    dsp_modulator_stat_fields,      ARRAY_SIZE(dsp_modulator_stat_fields) },
    { "INT_ADDR",   0x3,    dsp_modulator_int_addr_fields,  ARRAY_SIZE(dsp_modulator_int_addr_fields) },
    { "OCI",        0x4,    dsp_modulator_oci_fields,       ARRAY_SIZE(dsp_modulator_oci_fields) },
    { "OCQ",        0x5,    dsp_modulator_ocq_fields,       ARRAY_SIZE(dsp_modulator_ocq_fields) },
    { "ACI",        0x6,    dsp_modulator_aci_fields,       ARRAY_SIZE(dsp_modulator_aci_fields) },
    { "ACQ",        0x7,    dsp_modulator_acq_fields,       ARRAY_SIZE(dsp_modulator_acq_fields) },
    { "FC",         0x8,    dsp_modulator_fc_fields,        ARRAY_SIZE(dsp_modulator_fc_fields) },
    { "UNK9",       0x9,    NULL,                           0 },
    { "UNKA",       0xA,    NULL,                           0 },
};

const DebugRegs ifx_dsp_modulator_debug_regs = {
    .regs = dsp_modulator_regs,
    .count = ARRAY_SIZE(dsp_modulator_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_modulatorv2_ctrl_fields[] = {
    { "IQSWAP", 0x00000001, 0,  NULL,   0 },
    { "MSWACT", 0x00000100, 8,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_stat_fields[] = {
    { "MSTAT",  0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_int_addr_fields[] = {
    { "MINT_ADDR",  0x000001FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_oci_fields[] = {
    { "VALUE",  0x000007FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_ocq_fields[] = {
    { "VALUE",  0x000007FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_aci_fields[] = {
    { "VALUE",  0x0000007F, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_acq_fields[] = {
    { "VALUE",  0x0000007F, 0,  NULL,   0 },
};

static const DebugRegField dsp_modulatorv2_fc_fields[] = {
    { "VALUE",  0x00000FFF, 0,  NULL,   0 },
};

static const DebugReg dsp_modulatorv2_regs[] = {
    { "CTRL",       0x0,    dsp_modulatorv2_ctrl_fields,        ARRAY_SIZE(dsp_modulatorv2_ctrl_fields) },
    { "STAT",       0x1,    dsp_modulatorv2_stat_fields,        ARRAY_SIZE(dsp_modulatorv2_stat_fields) },
    { "INT_ADDR",   0x2,    dsp_modulatorv2_int_addr_fields,    ARRAY_SIZE(dsp_modulatorv2_int_addr_fields) },
    { "OCI",        0x3,    dsp_modulatorv2_oci_fields,         ARRAY_SIZE(dsp_modulatorv2_oci_fields) },
    { "OCQ",        0x4,    dsp_modulatorv2_ocq_fields,         ARRAY_SIZE(dsp_modulatorv2_ocq_fields) },
    { "ACI",        0x5,    dsp_modulatorv2_aci_fields,         ARRAY_SIZE(dsp_modulatorv2_aci_fields) },
    { "ACQ",        0x6,    dsp_modulatorv2_acq_fields,         ARRAY_SIZE(dsp_modulatorv2_acq_fields) },
    { "FC",         0x7,    dsp_modulatorv2_fc_fields,          ARRAY_SIZE(dsp_modulatorv2_fc_fields) },
};

const DebugRegs ifx_dsp_modulatorv2_debug_regs = {
    .regs = dsp_modulatorv2_regs,
    .count = ARRAY_SIZE(dsp_modulatorv2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_ssc_con_fields[] = {
    { "BC",     0x0000000F, 0,  NULL,   0 },
    { "BM",     0x0000000F, 0,  NULL,   0 },
    { "HB",     0x00000010, 4,  NULL,   0 },
    { "PH",     0x00000020, 5,  NULL,   0 },
    { "PO",     0x00000040, 6,  NULL,   0 },
    { "LB",     0x00000080, 7,  NULL,   0 },
    { "TE",     0x00000100, 8,  NULL,   0 },
    { "TEN",    0x00000100, 8,  NULL,   0 },
    { "RE",     0x00000200, 9,  NULL,   0 },
    { "REN",    0x00000200, 9,  NULL,   0 },
    { "PE",     0x00000400, 10, NULL,   0 },
    { "PEN",    0x00000400, 10, NULL,   0 },
    { "BE",     0x00000800, 11, NULL,   0 },
    { "BEN",    0x00000800, 11, NULL,   0 },
    { "AREN",   0x00001000, 12, NULL,   0 },
    { "BSY",    0x00001000, 12, NULL,   0 },
    { "CLKON",  0x00002000, 13, NULL,   0 },
    { "MS",     0x00004000, 14, NULL,   0 },
    { "EN",     0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_ssc_whbcon_fields[] = {
    { "CLRTE",  0x00000100, 8,  NULL,   0 },
    { "CLRRE",  0x00000200, 9,  NULL,   0 },
    { "CLRPE",  0x00000400, 10, NULL,   0 },
    { "CLRBE",  0x00000800, 11, NULL,   0 },
    { "SETTE",  0x00001000, 12, NULL,   0 },
    { "SETRE",  0x00002000, 13, NULL,   0 },
    { "SETPE",  0x00004000, 14, NULL,   0 },
    { "SETBE",  0x00008000, 15, NULL,   0 },
};

static const DebugRegField dsp_ssc_txb_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_ssc_rxb_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_ssc_rxfcon_fields[] = {
    { "EN",     0x00000001, 0,  NULL,   0 },
    { "FLU",    0x00000002, 1,  NULL,   0 },
    { "TMEN",   0x00000004, 2,  NULL,   0 },
    { "ITL",    0x00003F00, 8,  NULL,   0 },
};

static const DebugRegField dsp_ssc_txfcon_fields[] = {
    { "EN",     0x00000001, 0,  NULL,   0 },
    { "FLU",    0x00000002, 1,  NULL,   0 },
    { "TMEN",   0x00000004, 2,  NULL,   0 },
    { "ITL",    0x00003F00, 8,  NULL,   0 },
};

static const DebugRegField dsp_ssc_fstat_fields[] = {
    { "RXFFL",  0x0000003F, 0,  NULL,   0 },
    { "TXFFL",  0x00003F00, 8,  NULL,   0 },
};

static const DebugRegField dsp_ssc_br_fields[] = {
    { "VALUE",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_ssc_fdv_fields[] = {
    { "VALUE",  0x000001FF, 0,  NULL,   0 },
};

static const DebugReg dsp_ssc_regs[] = {
    { "CON",    0x0,    dsp_ssc_con_fields,     ARRAY_SIZE(dsp_ssc_con_fields) },
    { "WHBCON", 0x1,    dsp_ssc_whbcon_fields,  ARRAY_SIZE(dsp_ssc_whbcon_fields) },
    { "TXB",    0x2,    dsp_ssc_txb_fields,     ARRAY_SIZE(dsp_ssc_txb_fields) },
    { "RXB",    0x3,    dsp_ssc_rxb_fields,     ARRAY_SIZE(dsp_ssc_rxb_fields) },
    { "RXFCON", 0x4,    dsp_ssc_rxfcon_fields,  ARRAY_SIZE(dsp_ssc_rxfcon_fields) },
    { "TXFCON", 0x5,    dsp_ssc_txfcon_fields,  ARRAY_SIZE(dsp_ssc_txfcon_fields) },
    { "FSTAT",  0x6,    dsp_ssc_fstat_fields,   ARRAY_SIZE(dsp_ssc_fstat_fields) },
    { "BR",     0x7,    dsp_ssc_br_fields,      ARRAY_SIZE(dsp_ssc_br_fields) },
    { "FDV",    0x8,    dsp_ssc_fdv_fields,     ARRAY_SIZE(dsp_ssc_fdv_fields) },
};

const DebugRegs ifx_dsp_ssc_debug_regs = {
    .regs = dsp_ssc_regs,
    .count = ARRAY_SIZE(dsp_ssc_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_timer1_ctrl_fields[] = {
    { "DT1ENA",     0x00000001, 0,  NULL,   0 },
    { "RESTART",    0x00000002, 1,  NULL,   0 },
    { "DT1ACT",     0x00000004, 2,  NULL,   0 },
};

static const DebugRegField dsp_timer1_cnt_fields[] = {
    { "T1CNT",  0x00000FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_timer1_int0_fields[] = {
    { "T1INT0", 0x00000FFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_timer1_int1_fields[] = {
    { "T1INT1", 0x00000FFF, 0,  NULL,   0 },
};

static const DebugReg dsp_timer1_regs[] = {
    { "CTRL",   0x0,    dsp_timer1_ctrl_fields, ARRAY_SIZE(dsp_timer1_ctrl_fields) },
    { "CNT",    0x1,    dsp_timer1_cnt_fields,  ARRAY_SIZE(dsp_timer1_cnt_fields) },
    { "INT0",   0x2,    dsp_timer1_int0_fields, ARRAY_SIZE(dsp_timer1_int0_fields) },
    { "INT1",   0x3,    dsp_timer1_int1_fields, ARRAY_SIZE(dsp_timer1_int1_fields) },
};

const DebugRegs ifx_dsp_timer1_debug_regs = {
    .regs = dsp_timer1_regs,
    .count = ARRAY_SIZE(dsp_timer1_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegField dsp_timer2_ctrl_fields[] = {
    { "DT2ACT", 0x00000001, 0,  NULL,   0 },
};

static const DebugRegField dsp_timer2_cnt_fields[] = {
    { "T2CNT",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_timer2_max_fields[] = {
    { "T2MAX",  0x0000FFFF, 0,  NULL,   0 },
};

static const DebugReg dsp_timer2_regs[] = {
    { "CTRL",   0x0,    dsp_timer2_ctrl_fields, ARRAY_SIZE(dsp_timer2_ctrl_fields) },
    { "CNT",    0x1,    dsp_timer2_cnt_fields,  ARRAY_SIZE(dsp_timer2_cnt_fields) },
    { "MAX",    0x2,    dsp_timer2_max_fields,  ARRAY_SIZE(dsp_timer2_max_fields) },
};

const DebugRegs ifx_dsp_timer2_debug_regs = {
    .regs = dsp_timer2_regs,
    .count = ARRAY_SIZE(dsp_timer2_regs),
    .reg_size = 1,
    .addr_digits = 4,
};

static const DebugRegValue dsp_xbiu_ctrl_fields_instr_values[] = {
    { "BYTE_WRITE", 0x00000002 },
    { "WORD_WRITE", 0x00000004 },
    { "WORD_READ",  0x00000006 },
};

static const DebugRegField dsp_xbiu_ctrl_fields[] = {
    { "RQACK",  0x00000001, 0,  NULL,                               0 },
    { "INSTR",  0x00000006, 1,  dsp_xbiu_ctrl_fields_instr_values,  ARRAY_SIZE(dsp_xbiu_ctrl_fields_instr_values) },
};

static const DebugRegField dsp_xbiu_sd_addrl_fields[] = {
    { "ADDR",   0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_xbiu_sd_addrh_fields[] = {
    { "ADDR",   0x000000FF, 0,  NULL,   0 },
};

static const DebugRegField dsp_xbiu_data_r_fields[] = {
    { "DATA",   0x0000FFFF, 0,  NULL,   0 },
};

static const DebugRegField dsp_xbiu_data_w_fields[] = {
    { "DATA",   0x0000FFFF, 0,  NULL,   0 },
};

static const DebugReg dsp_xbiu_regs[] = {
    { "CTRL",       0x0,    dsp_xbiu_ctrl_fields,       ARRAY_SIZE(dsp_xbiu_ctrl_fields) },
    { "SD_ADDRL",   0x1,    dsp_xbiu_sd_addrl_fields,   ARRAY_SIZE(dsp_xbiu_sd_addrl_fields) },
    { "SD_ADDRH",   0x2,    dsp_xbiu_sd_addrh_fields,   ARRAY_SIZE(dsp_xbiu_sd_addrh_fields) },
    { "DATA_R",     0x3,    dsp_xbiu_data_r_fields,     ARRAY_SIZE(dsp_xbiu_data_r_fields) },
    { "DATA_W",     0x3,    dsp_xbiu_data_w_fields,     ARRAY_SIZE(dsp_xbiu_data_w_fields) },
};

const DebugRegs ifx_dsp_xbiu_debug_regs = {
    .regs = dsp_xbiu_regs,
    .count = ARRAY_SIZE(dsp_xbiu_regs),
    .reg_size = 1,
    .addr_digits = 4,
};
