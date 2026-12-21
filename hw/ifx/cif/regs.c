#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField cif_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField cif_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField cif_unk10_fields[] = {
    {"INPUT_OFF",   CIF_UNK10_INPUT_OFF,    CIF_UNK10_INPUT_OFF_SHIFT,  NULL,   0},
};

static const DebugRegField cif_input_pins_fields[] = {
    {"D",       CIF_INPUT_PINS_D,       CIF_INPUT_PINS_D_SHIFT,     NULL,   0},
    {"PCLK",    CIF_INPUT_PINS_PCLK,    CIF_INPUT_PINS_PCLK_SHIFT,  NULL,   0},
};

static const DebugRegValue cif_cif_ctrl_mode_values[] = {
    {"STOP",        CIF_CTRL_MODE_STOP},
    {"SINGLE",      CIF_CTRL_MODE_SINGLE},
    {"PREPARE",     CIF_CTRL_MODE_PREPARE},
    {"CONTINUOUS",  CIF_CTRL_MODE_CONTINUOUS},
};

static const DebugRegValue cif_cif_ctrl_format_values[] = {
    {"YCBYCR422",   CIF_CTRL_FORMAT_YCBYCR422},
    {"YCBYCR420",   CIF_CTRL_FORMAT_YCBYCR420},
    {"MBL420",      CIF_CTRL_FORMAT_MBL420},
    {"UNK3",        CIF_CTRL_FORMAT_UNK3},
    {"PLANAR420",   CIF_CTRL_FORMAT_PLANAR420},
    {"UNK5",        CIF_CTRL_FORMAT_UNK5},
    {"YCBCR444",    CIF_CTRL_FORMAT_YCBCR444},
    {"NONE",        CIF_CTRL_FORMAT_NONE},
};

static const DebugRegValue cif_cif_ctrl_planes_values[] = {
    {"ONE",     CIF_CTRL_PLANES_ONE},
    {"THREE",   CIF_CTRL_PLANES_THREE},
};

static const DebugRegField cif_ctrl_fields[] = {
    {"MODE",        CIF_CTRL_MODE,      CIF_CTRL_MODE_SHIFT,        cif_cif_ctrl_mode_values,   ARRAY_SIZE(cif_cif_ctrl_mode_values)},
    {"Y_ONLY",      CIF_CTRL_Y_ONLY,    CIF_CTRL_Y_ONLY_SHIFT,      NULL,                       0},
    {"SCALE_EN",    CIF_CTRL_SCALE_EN,  CIF_CTRL_SCALE_EN_SHIFT,    NULL,                       0},
    {"FORMAT",      CIF_CTRL_FORMAT,    CIF_CTRL_FORMAT_SHIFT,      cif_cif_ctrl_format_values, ARRAY_SIZE(cif_cif_ctrl_format_values)},
    {"WIN_EN",      CIF_CTRL_WIN_EN,    CIF_CTRL_WIN_EN_SHIFT,      NULL,                       0},
    {"UNK9",        CIF_CTRL_UNK9,      CIF_CTRL_UNK9_SHIFT,        NULL,                       0},
    {"PLANES",      CIF_CTRL_PLANES,    CIF_CTRL_PLANES_SHIFT,      cif_cif_ctrl_planes_values, ARRAY_SIZE(cif_cif_ctrl_planes_values)},
};

static const DebugRegValue cif_cif_input_config_href_pol_values[] = {
    {"HIGH",    CIF_INPUT_CONFIG_HREF_POL_HIGH},
    {"LOW",     CIF_INPUT_CONFIG_HREF_POL_LOW},
};

static const DebugRegValue cif_cif_input_config_vsync_pol_values[] = {
    {"LOW",     CIF_INPUT_CONFIG_VSYNC_POL_LOW},
    {"HIGH",    CIF_INPUT_CONFIG_VSYNC_POL_HIGH},
};

static const DebugRegValue cif_cif_input_config_order_values[] = {
    {"YCBYCR",  CIF_INPUT_CONFIG_ORDER_YCBYCR},
    {"YCRYCB",  CIF_INPUT_CONFIG_ORDER_YCRYCB},
    {"CBYCRY",  CIF_INPUT_CONFIG_ORDER_CBYCRY},
};

static const DebugRegValue cif_cif_input_config_mode_values[] = {
    {"YUV", CIF_INPUT_CONFIG_MODE_YUV},
};

static const DebugRegField cif_input_config_fields[] = {
    {"EN",          CIF_INPUT_CONFIG_EN,            CIF_INPUT_CONFIG_EN_SHIFT,          NULL,                                   0},
    {"HREF_POL",    CIF_INPUT_CONFIG_HREF_POL,      CIF_INPUT_CONFIG_HREF_POL_SHIFT,    cif_cif_input_config_href_pol_values,   ARRAY_SIZE(cif_cif_input_config_href_pol_values)},
    {"VSYNC_POL",   CIF_INPUT_CONFIG_VSYNC_POL,     CIF_INPUT_CONFIG_VSYNC_POL_SHIFT,   cif_cif_input_config_vsync_pol_values,  ARRAY_SIZE(cif_cif_input_config_vsync_pol_values)},
    {"CHROMA_FLT",  CIF_INPUT_CONFIG_CHROMA_FLT,    CIF_INPUT_CONFIG_CHROMA_FLT_SHIFT,  NULL,                                   0},
    {"UNK4",        CIF_INPUT_CONFIG_UNK4,          CIF_INPUT_CONFIG_UNK4_SHIFT,        NULL,                                   0},
    {"ORDER",       CIF_INPUT_CONFIG_ORDER,         CIF_INPUT_CONFIG_ORDER_SHIFT,       cif_cif_input_config_order_values,      ARRAY_SIZE(cif_cif_input_config_order_values)},
    {"MODE",        CIF_INPUT_CONFIG_MODE,          CIF_INPUT_CONFIG_MODE_SHIFT,        cif_cif_input_config_mode_values,       ARRAY_SIZE(cif_cif_input_config_mode_values)},
    {"CBCR_FIRST",  CIF_INPUT_CONFIG_CBCR_FIRST,    CIF_INPUT_CONFIG_CBCR_FIRST_SHIFT,  NULL,                                   0},
    {"SYNC_PCLK",   CIF_INPUT_CONFIG_SYNC_PCLK,     CIF_INPUT_CONFIG_SYNC_PCLK_SHIFT,   NULL,                                   0},
};

static const DebugRegField cif_stat_fields[] = {
    {"LINE",    CIF_STAT_LINE,  CIF_STAT_LINE_SHIFT,    NULL,   0},
    {"BUSY",    CIF_STAT_BUSY,  CIF_STAT_BUSY_SHIFT,    NULL,   0},
};

static const DebugRegField cif_pad_fields[] = {
    {"VALUE",   CIF_PAD_VALUE,  CIF_PAD_VALUE_SHIFT,    NULL,   0},
};

static const DebugRegField cif_errirqsm_fields[] = {
    {"INPUT_END",   CIF_ERRIRQSM_INPUT_END, CIF_ERRIRQSM_INPUT_END_SHIFT,   NULL,   0},
    {"OVERRUN",     CIF_ERRIRQSM_OVERRUN,   CIF_ERRIRQSM_OVERRUN_SHIFT,     NULL,   0},
    {"UNK2",        CIF_ERRIRQSM_UNK2,      CIF_ERRIRQSM_UNK2_SHIFT,        NULL,   0},
};

static const DebugRegField cif_errirqss_fields[] = {
    {"INPUT_END",   CIF_ERRIRQSS_INPUT_END, CIF_ERRIRQSS_INPUT_END_SHIFT,   NULL,   0},
    {"OVERRUN",     CIF_ERRIRQSS_OVERRUN,   CIF_ERRIRQSS_OVERRUN_SHIFT,     NULL,   0},
    {"UNK2",        CIF_ERRIRQSS_UNK2,      CIF_ERRIRQSS_UNK2_SHIFT,        NULL,   0},
};

static const DebugRegField cif_errirqsc_fields[] = {
    {"INPUT_END",   CIF_ERRIRQSC_INPUT_END, CIF_ERRIRQSC_INPUT_END_SHIFT,   NULL,   0},
    {"OVERRUN",     CIF_ERRIRQSC_OVERRUN,   CIF_ERRIRQSC_OVERRUN_SHIFT,     NULL,   0},
    {"UNK2",        CIF_ERRIRQSC_UNK2,      CIF_ERRIRQSC_UNK2_SHIFT,        NULL,   0},
};

static const DebugRegField cif_ris_fields[] = {
    {"MBL",     CIF_RIS_MBL,    CIF_RIS_MBL_SHIFT,      NULL,   0},
    {"FRAME",   CIF_RIS_FRAME,  CIF_RIS_FRAME_SHIFT,    NULL,   0},
    {"ERR",     CIF_RIS_ERR,    CIF_RIS_ERR_SHIFT,      NULL,   0},
};

static const DebugRegField cif_imsc_fields[] = {
    {"MBL",     CIF_IMSC_MBL,   CIF_IMSC_MBL_SHIFT,     NULL,   0},
    {"FRAME",   CIF_IMSC_FRAME, CIF_IMSC_FRAME_SHIFT,   NULL,   0},
    {"ERR",     CIF_IMSC_ERR,   CIF_IMSC_ERR_SHIFT,     NULL,   0},
};

static const DebugRegField cif_mis_fields[] = {
    {"MBL",     CIF_MIS_MBL,    CIF_MIS_MBL_SHIFT,      NULL,   0},
    {"FRAME",   CIF_MIS_FRAME,  CIF_MIS_FRAME_SHIFT,    NULL,   0},
    {"ERR",     CIF_MIS_ERR,    CIF_MIS_ERR_SHIFT,      NULL,   0},
};

static const DebugRegField cif_icr_fields[] = {
    {"MBL",     CIF_ICR_MBL,    CIF_ICR_MBL_SHIFT,      NULL,   0},
    {"FRAME",   CIF_ICR_FRAME,  CIF_ICR_FRAME_SHIFT,    NULL,   0},
    {"ERR",     CIF_ICR_ERR,    CIF_ICR_ERR_SHIFT,      NULL,   0},
};

static const DebugRegField cif_isr_fields[] = {
    {"MBL",     CIF_ISR_MBL,    CIF_ISR_MBL_SHIFT,      NULL,   0},
    {"FRAME",   CIF_ISR_FRAME,  CIF_ISR_FRAME_SHIFT,    NULL,   0},
    {"ERR",     CIF_ISR_ERR,    CIF_ISR_ERR_SHIFT,      NULL,   0},
};

static const DebugReg cif_regs[] = {
    {"CLC",             CIF_CLC,            cif_clc_fields,             ARRAY_SIZE(cif_clc_fields)},
    {"ID",              CIF_ID,             cif_id_fields,              ARRAY_SIZE(cif_id_fields)},
    {"UNK10",           CIF_UNK10,          cif_unk10_fields,           ARRAY_SIZE(cif_unk10_fields)},
    {"INPUT_PINS",      CIF_INPUT_PINS,     cif_input_pins_fields,      ARRAY_SIZE(cif_input_pins_fields)},
    {"CTRL",            CIF_CTRL,           cif_ctrl_fields,            ARRAY_SIZE(cif_ctrl_fields)},
    {"INPUT_CONFIG",    CIF_INPUT_CONFIG,   cif_input_config_fields,    ARRAY_SIZE(cif_input_config_fields)},
    {"STAT",            CIF_STAT,           cif_stat_fields,            ARRAY_SIZE(cif_stat_fields)},
    {"BUF_Y",           CIF_BUF_Y,          NULL,                       0},
    {"BUF_CB",          CIF_BUF_CB,         NULL,                       0},
    {"BUF_CR",          CIF_BUF_CR,         NULL,                       0},
    {"BUF_SIZE",        CIF_BUF_SIZE,       NULL,                       0},
    {"OUT_WIDTH0",      CIF_OUT_WIDTH0,     NULL,                       0},
    {"END_ADDR",        CIF_END_ADDR,       NULL,                       0},
    {"HSCALE",          CIF_HSCALE,         NULL,                       0},
    {"VSCALE",          CIF_VSCALE,         NULL,                       0},
    {"PAD",             CIF_PAD,            cif_pad_fields,             ARRAY_SIZE(cif_pad_fields)},
    {"OUT_WIDTH1",      CIF_OUT_WIDTH1,     NULL,                       0},
    {"WIN_X",           CIF_WIN_X,          NULL,                       0},
    {"WIN_Y",           CIF_WIN_Y,          NULL,                       0},
    {"WIN_W",           CIF_WIN_W,          NULL,                       0},
    {"WIN_H",           CIF_WIN_H,          NULL,                       0},
    {"ERRIRQSM",        CIF_ERRIRQSM,       cif_errirqsm_fields,        ARRAY_SIZE(cif_errirqsm_fields)},
    {"ERRIRQSS",        CIF_ERRIRQSS,       cif_errirqss_fields,        ARRAY_SIZE(cif_errirqss_fields)},
    {"ERRIRQSC",        CIF_ERRIRQSC,       cif_errirqsc_fields,        ARRAY_SIZE(cif_errirqsc_fields)},
    {"RIS",             CIF_RIS,            cif_ris_fields,             ARRAY_SIZE(cif_ris_fields)},
    {"IMSC",            CIF_IMSC,           cif_imsc_fields,            ARRAY_SIZE(cif_imsc_fields)},
    {"MIS",             CIF_MIS,            cif_mis_fields,             ARRAY_SIZE(cif_mis_fields)},
    {"ICR",             CIF_ICR,            cif_icr_fields,             ARRAY_SIZE(cif_icr_fields)},
    {"ISR",             CIF_ISR,            cif_isr_fields,             ARRAY_SIZE(cif_isr_fields)},
};

const DebugRegs ifx_cif_debug_regs = {
    .regs = cif_regs,
    .count = ARRAY_SIZE(cif_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
