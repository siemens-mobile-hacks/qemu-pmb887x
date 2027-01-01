#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField rtr6250_id_fields[] = {
    { "SLAVE_ID",   RTR6250_ID_SLAVE_ID,    RTR6250_ID_SLAVE_ID_SHIFT,  NULL,   0 },
};

static const DebugRegField rtr6250_pllcp_tx1_fields[] = {
    { "FAST_LOCK",  RTR6250_PLLCP_TX1_FAST_LOCK,    RTR6250_PLLCP_TX1_FAST_LOCK_SHIFT,  NULL,   0 },
    { "CURRENT",    RTR6250_PLLCP_TX1_CURRENT,      RTR6250_PLLCP_TX1_CURRENT_SHIFT,    NULL,   0 },
};

static const DebugRegValue rtr6250_mode_ctl_fields_band_path_values[] = {
    { "GSM900_TX",  RTR6250_MODE_CTL_BAND_PATH_GSM900_TX },
    { "DCS1800_TX", RTR6250_MODE_CTL_BAND_PATH_DCS1800_TX },
    { "GSM900_RX",  RTR6250_MODE_CTL_BAND_PATH_GSM900_RX },
    { "DCS1800_RX", RTR6250_MODE_CTL_BAND_PATH_DCS1800_RX },
    { "GSM850_TX",  RTR6250_MODE_CTL_BAND_PATH_GSM850_TX },
    { "PCS1900_TX", RTR6250_MODE_CTL_BAND_PATH_PCS1900_TX },
    { "GSM850_RX",  RTR6250_MODE_CTL_BAND_PATH_GSM850_RX },
    { "PCS1900_RX", RTR6250_MODE_CTL_BAND_PATH_PCS1900_RX },
};

static const DebugRegValue rtr6250_mode_ctl_fields_state_values[] = {
    { "GSM",    RTR6250_MODE_CTL_STATE_GSM },
};

static const DebugRegField rtr6250_mode_ctl_fields[] = {
    { "BAND_PATH",  RTR6250_MODE_CTL_BAND_PATH, RTR6250_MODE_CTL_BAND_PATH_SHIFT,   rtr6250_mode_ctl_fields_band_path_values,   ARRAY_SIZE(rtr6250_mode_ctl_fields_band_path_values) },
    { "STATE",      RTR6250_MODE_CTL_STATE,     RTR6250_MODE_CTL_STATE_SHIFT,       rtr6250_mode_ctl_fields_state_values,       ARRAY_SIZE(rtr6250_mode_ctl_fields_state_values) },
};

static const DebugRegField rtr6250_lo_gen_tank_ctl_fields[] = {
    { "DYN_RANGE_LO",   RTR6250_LO_GEN_TANK_CTL_DYN_RANGE_LO,   RTR6250_LO_GEN_TANK_CTL_DYN_RANGE_LO_SHIFT, NULL,   0 },
    { "TANK",           RTR6250_LO_GEN_TANK_CTL_TANK,           RTR6250_LO_GEN_TANK_CTL_TANK_SHIFT,         NULL,   0 },
};

static const DebugRegField rtr6250_lo_gen_i_ctl_fields[] = {
    { "DYN_RANGE_HI",   RTR6250_LO_GEN_I_CTL_DYN_RANGE_HI,  RTR6250_LO_GEN_I_CTL_DYN_RANGE_HI_SHIFT,    NULL,   0 },
    { "CURRENT",        RTR6250_LO_GEN_I_CTL_CURRENT,       RTR6250_LO_GEN_I_CTL_CURRENT_SHIFT,         NULL,   0 },
};

static const DebugRegField rtr6250_pllcp_rx1_fields[] = {
    { "FAST_LOCK",  RTR6250_PLLCP_RX1_FAST_LOCK,    RTR6250_PLLCP_RX1_FAST_LOCK_SHIFT,  NULL,   0 },
    { "CURRENT",    RTR6250_PLLCP_RX1_CURRENT,      RTR6250_PLLCP_RX1_CURRENT_SHIFT,    NULL,   0 },
};

static const DebugRegField rtr6250_int_vco_calibrate_1_fields[] = {
    { "VCO_CURRENT",    RTR6250_INT_VCO_CALIBRATE_1_VCO_CURRENT,    RTR6250_INT_VCO_CALIBRATE_1_VCO_CURRENT_SHIFT,  NULL,   0 },
    { "UNK7",           RTR6250_INT_VCO_CALIBRATE_1_UNK7,           RTR6250_INT_VCO_CALIBRATE_1_UNK7_SHIFT,         NULL,   0 },
};

static const DebugRegField rtr6250_lock_status_fields[] = {
    { "PLL2",   RTR6250_LOCK_STATUS_PLL2,   RTR6250_LOCK_STATUS_PLL2_SHIFT, NULL,   0 },
    { "PLL1",   RTR6250_LOCK_STATUS_PLL1,   RTR6250_LOCK_STATUS_PLL1_SHIFT, NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_egsm_ctl_fields[] = {
    { "LNA_MIX",        RTR6250_RXFE_EGSM_CTL_LNA_MIX,      RTR6250_RXFE_EGSM_CTL_LNA_MIX_SHIFT,        NULL,   0 },
    { "LNA_BIAS",       RTR6250_RXFE_EGSM_CTL_LNA_BIAS,     RTR6250_RXFE_EGSM_CTL_LNA_BIAS_SHIFT,       NULL,   0 },
    { "LO_COM_MODE",    RTR6250_RXFE_EGSM_CTL_LO_COM_MODE,  RTR6250_RXFE_EGSM_CTL_LO_COM_MODE_SHIFT,    NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_gcell_ctl_fields[] = {
    { "LNA_MIX",        RTR6250_RXFE_GCELL_CTL_LNA_MIX,     RTR6250_RXFE_GCELL_CTL_LNA_MIX_SHIFT,       NULL,   0 },
    { "LNA_BIAS",       RTR6250_RXFE_GCELL_CTL_LNA_BIAS,    RTR6250_RXFE_GCELL_CTL_LNA_BIAS_SHIFT,      NULL,   0 },
    { "LO_COM_MODE",    RTR6250_RXFE_GCELL_CTL_LO_COM_MODE, RTR6250_RXFE_GCELL_CTL_LO_COM_MODE_SHIFT,   NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_all_lna_com_mode_fields[] = {
    { "PCS1900",    RTR6250_RXFE_ALL_LNA_COM_MODE_PCS1900,  RTR6250_RXFE_ALL_LNA_COM_MODE_PCS1900_SHIFT,    NULL,   0 },
    { "GSM850",     RTR6250_RXFE_ALL_LNA_COM_MODE_GSM850,   RTR6250_RXFE_ALL_LNA_COM_MODE_GSM850_SHIFT,     NULL,   0 },
    { "DCS1800",    RTR6250_RXFE_ALL_LNA_COM_MODE_DCS1800,  RTR6250_RXFE_ALL_LNA_COM_MODE_DCS1800_SHIFT,    NULL,   0 },
    { "GSM900",     RTR6250_RXFE_ALL_LNA_COM_MODE_GSM900,   RTR6250_RXFE_ALL_LNA_COM_MODE_GSM900_SHIFT,     NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_dcs_ctl_fields[] = {
    { "LNA_MIX",        RTR6250_RXFE_DCS_CTL_LNA_MIX,       RTR6250_RXFE_DCS_CTL_LNA_MIX_SHIFT,     NULL,   0 },
    { "LNA_BIAS",       RTR6250_RXFE_DCS_CTL_LNA_BIAS,      RTR6250_RXFE_DCS_CTL_LNA_BIAS_SHIFT,    NULL,   0 },
    { "LO_COM_MODE",    RTR6250_RXFE_DCS_CTL_LO_COM_MODE,   RTR6250_RXFE_DCS_CTL_LO_COM_MODE_SHIFT, NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_gpcs_ctl_fields[] = {
    { "LNA_MIX",        RTR6250_RXFE_GPCS_CTL_LNA_MIX,      RTR6250_RXFE_GPCS_CTL_LNA_MIX_SHIFT,        NULL,   0 },
    { "LNA_BIAS",       RTR6250_RXFE_GPCS_CTL_LNA_BIAS,     RTR6250_RXFE_GPCS_CTL_LNA_BIAS_SHIFT,       NULL,   0 },
    { "LO_COM_MODE",    RTR6250_RXFE_GPCS_CTL_LO_COM_MODE,  RTR6250_RXFE_GPCS_CTL_LO_COM_MODE_SHIFT,    NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_gpcs_ctl2_fields[] = {
    { "DE_Q",   RTR6250_RXFE_GPCS_CTL2_DE_Q,    RTR6250_RXFE_GPCS_CTL2_DE_Q_SHIFT,  NULL,   0 },
};

static const DebugRegField rtr6250_lo_repeater_ctl_fields[] = {
    { "I_BOOST",    RTR6250_LO_REPEATER_CTL_I_BOOST,    RTR6250_LO_REPEATER_CTL_I_BOOST_SHIFT,  NULL,   0 },
    { "LO_SWING",   RTR6250_LO_REPEATER_CTL_LO_SWING,   RTR6250_LO_REPEATER_CTL_LO_SWING_SHIFT, NULL,   0 },
};

static const DebugRegField rtr6250_tx_opll_acq_fields[] = {
    { "UNK5",   RTR6250_TX_OPLL_ACQ_UNK5,   RTR6250_TX_OPLL_ACQ_UNK5_SHIFT, NULL,   0 },
};

static const DebugRegField rtr6250_tx_opll_cp_fields[] = {
    { "CP_CTL",         RTR6250_TX_OPLL_CP_CP_CTL,      RTR6250_TX_OPLL_CP_CP_CTL_SHIFT,        NULL,   0 },
    { "CP_PD_I_ADJ",    RTR6250_TX_OPLL_CP_CP_PD_I_ADJ, RTR6250_TX_OPLL_CP_CP_PD_I_ADJ_SHIFT,   NULL,   0 },
    { "POLARITY",       RTR6250_TX_OPLL_CP_POLARITY,    RTR6250_TX_OPLL_CP_POLARITY_SHIFT,      NULL,   0 },
};

static const DebugRegField rtr6250_tx_opll_tank_fields[] = {
    { "TANK_CTL",   RTR6250_TX_OPLL_TANK_TANK_CTL,  RTR6250_TX_OPLL_TANK_TANK_CTL_SHIFT,    NULL,   0 },
};

static const DebugRegField rtr6250_rxfe_dcs_ctl2_fields[] = {
    { "DE_Q",   RTR6250_RXFE_DCS_CTL2_DE_Q, RTR6250_RXFE_DCS_CTL2_DE_Q_SHIFT,   NULL,   0 },
};

static const DebugReg rtr6250_regs[] = {
    { "RESET",                  RTR6250_RESET,                  NULL,                                   0 },
    { "ID",                     RTR6250_ID,                     rtr6250_id_fields,                      ARRAY_SIZE(rtr6250_id_fields) },
    { "PLL_CP_POWER_SAVE",      RTR6250_PLL_CP_POWER_SAVE,      NULL,                                   0 },
    { "PLLN1_TX1",              RTR6250_PLLN1_TX1,              NULL,                                   0 },
    { "PLLN2_TX1",              RTR6250_PLLN2_TX1,              NULL,                                   0 },
    { "PLLR1_TX1",              RTR6250_PLLR1_TX1,              NULL,                                   0 },
    { "PLLCP_TX1",              RTR6250_PLLCP_TX1,              rtr6250_pllcp_tx1_fields,               ARRAY_SIZE(rtr6250_pllcp_tx1_fields) },
    { "MODE_CTL",               RTR6250_MODE_CTL,               rtr6250_mode_ctl_fields,                ARRAY_SIZE(rtr6250_mode_ctl_fields) },
    { "LO_GEN",                 RTR6250_LO_GEN,                 NULL,                                   0 },
    { "LO_GEN_TANK_CTL",        RTR6250_LO_GEN_TANK_CTL,        rtr6250_lo_gen_tank_ctl_fields,         ARRAY_SIZE(rtr6250_lo_gen_tank_ctl_fields) },
    { "LO_GEN_I_CTL",           RTR6250_LO_GEN_I_CTL,           rtr6250_lo_gen_i_ctl_fields,            ARRAY_SIZE(rtr6250_lo_gen_i_ctl_fields) },
    { "REVISION",               RTR6250_REVISION,               NULL,                                   0 },
    { "PLLN0_RX1",              RTR6250_PLLN0_RX1,              NULL,                                   0 },
    { "PLLN1_RX1",              RTR6250_PLLN1_RX1,              NULL,                                   0 },
    { "PLLN2_RX1",              RTR6250_PLLN2_RX1,              NULL,                                   0 },
    { "PLLR1_RX1",              RTR6250_PLLR1_RX1,              NULL,                                   0 },
    { "PLLCP_RX1",              RTR6250_PLLCP_RX1,              rtr6250_pllcp_rx1_fields,               ARRAY_SIZE(rtr6250_pllcp_rx1_fields) },
    { "INT_VCO_CALIBRATE_1",    RTR6250_INT_VCO_CALIBRATE_1,    rtr6250_int_vco_calibrate_1_fields,     ARRAY_SIZE(rtr6250_int_vco_calibrate_1_fields) },
    { "LOCK_STATUS",            RTR6250_LOCK_STATUS,            rtr6250_lock_status_fields,             ARRAY_SIZE(rtr6250_lock_status_fields) },
    { "PLLLD_RX1",              RTR6250_PLLLD_RX1,              NULL,                                   0 },
    { "EXT_VCO_CTL",            RTR6250_EXT_VCO_CTL,            NULL,                                   0 },
    { "LO_GEN_BIAS_CTL",        RTR6250_LO_GEN_BIAS_CTL,        NULL,                                   0 },
    { "UPC_TANK_ADJ",           RTR6250_UPC_TANK_ADJ,           NULL,                                   0 },
    { "RXFE_EGSM_CTL",          RTR6250_RXFE_EGSM_CTL,          rtr6250_rxfe_egsm_ctl_fields,           ARRAY_SIZE(rtr6250_rxfe_egsm_ctl_fields) },
    { "RXFE_GCELL_CTL",         RTR6250_RXFE_GCELL_CTL,         rtr6250_rxfe_gcell_ctl_fields,          ARRAY_SIZE(rtr6250_rxfe_gcell_ctl_fields) },
    { "RXFE_ALL_LNA_COM_MODE",  RTR6250_RXFE_ALL_LNA_COM_MODE,  rtr6250_rxfe_all_lna_com_mode_fields,   ARRAY_SIZE(rtr6250_rxfe_all_lna_com_mode_fields) },
    { "RXFE_DCS_CTL",           RTR6250_RXFE_DCS_CTL,           rtr6250_rxfe_dcs_ctl_fields,            ARRAY_SIZE(rtr6250_rxfe_dcs_ctl_fields) },
    { "RXFE_GPCS_CTL",          RTR6250_RXFE_GPCS_CTL,          rtr6250_rxfe_gpcs_ctl_fields,           ARRAY_SIZE(rtr6250_rxfe_gpcs_ctl_fields) },
    { "RXFE_GPCS_CTL2",         RTR6250_RXFE_GPCS_CTL2,         rtr6250_rxfe_gpcs_ctl2_fields,          ARRAY_SIZE(rtr6250_rxfe_gpcs_ctl2_fields) },
    { "RX_GAIN",                RTR6250_RX_GAIN,                NULL,                                   0 },
    { "DCSEGSM_MIX_LO_BUF",     RTR6250_DCSEGSM_MIX_LO_BUF,     NULL,                                   0 },
    { "GPCSGCELL_MIX_LO_BUF",   RTR6250_GPCSGCELL_MIX_LO_BUF,   NULL,                                   0 },
    { "LO_REPEATER_CTL",        RTR6250_LO_REPEATER_CTL,        rtr6250_lo_repeater_ctl_fields,         ARRAY_SIZE(rtr6250_lo_repeater_ctl_fields) },
    { "TX_OPLL_ACQ",            RTR6250_TX_OPLL_ACQ,            rtr6250_tx_opll_acq_fields,             ARRAY_SIZE(rtr6250_tx_opll_acq_fields) },
    { "TX_MOD_CTL2",            RTR6250_TX_MOD_CTL2,            NULL,                                   0 },
    { "TX_OPLL_CP",             RTR6250_TX_OPLL_CP,             rtr6250_tx_opll_cp_fields,              ARRAY_SIZE(rtr6250_tx_opll_cp_fields) },
    { "TX_OPLL_TANK",           RTR6250_TX_OPLL_TANK,           rtr6250_tx_opll_tank_fields,            ARRAY_SIZE(rtr6250_tx_opll_tank_fields) },
    { "RXFE_DCS_CTL2",          RTR6250_RXFE_DCS_CTL2,          rtr6250_rxfe_dcs_ctl2_fields,           ARRAY_SIZE(rtr6250_rxfe_dcs_ctl2_fields) },
};

const DebugRegs rtr6250_debug_regs = {
    .regs = rtr6250_regs,
    .count = ARRAY_SIZE(rtr6250_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
