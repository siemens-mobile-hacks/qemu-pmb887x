#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue lcdc_lcdc_lcdcontrol_lcdbw_values[] = {
    {"COLOR",       LCDC_LcdControl_LCDBW_COLOR},
    {"MONOCHROME",  LCDC_LcdControl_LCDBW_MONOCHROME},
};

static const DebugRegValue lcdc_lcdc_lcdcontrol_lcdtft_values[] = {
    {"PASSIVE", LCDC_LcdControl_LCDTFT_PASSIVE},
    {"ACTIVE",  LCDC_LcdControl_LCDTFT_ACTIVE},
};

static const DebugRegValue lcdc_lcdc_lcdcontrol_m8b_values[] = {
    {"PIXEL_4", LCDC_LcdControl_M8B_PIXEL_4},
    {"PIXEL_8", LCDC_LcdControl_M8B_PIXEL_8},
};

static const DebugRegValue lcdc_lcdc_lcdcontrol_plm_values[] = {
    {"PALETTE_AND_DATA",    LCDC_LcdControl_PLM_PALETTE_AND_DATA},
    {"PALETTE",             LCDC_LcdControl_PLM_PALETTE},
    {"DATA",                LCDC_LcdControl_PLM_DATA},
};

static const DebugRegValue lcdc_lcdc_lcdcontrol_tft_map_values[] = {
    {"RIGHT_ALIGNED",   LCDC_LcdControl_TFT_MAP_RIGHT_ALIGNED},
    {"RGB565",          LCDC_LcdControl_TFT_MAP_RGB565},
};

static const DebugRegField lcdc_lcdcontrol_fields[] = {
    {"LCDEN",       LCDC_LcdControl_LCDEN,      LCDC_LcdControl_LCDEN_SHIFT,    NULL,                                   0},
    {"LCDBW",       LCDC_LcdControl_LCDBW,      LCDC_LcdControl_LCDBW_SHIFT,    lcdc_lcdc_lcdcontrol_lcdbw_values,      ARRAY_SIZE(lcdc_lcdc_lcdcontrol_lcdbw_values)},
    {"DoneMask",    LCDC_LcdControl_DoneMask,   LCDC_LcdControl_DoneMask_SHIFT, NULL,                                   0},
    {"LoadMask",    LCDC_LcdControl_LoadMask,   LCDC_LcdControl_LoadMask_SHIFT, NULL,                                   0},
    {"LCDTFT",      LCDC_LcdControl_LCDTFT,     LCDC_LcdControl_LCDTFT_SHIFT,   lcdc_lcdc_lcdcontrol_lcdtft_values,     ARRAY_SIZE(lcdc_lcdc_lcdcontrol_lcdtft_values)},
    {"LCDCB0",      LCDC_LcdControl_LCDCB0,     LCDC_LcdControl_LCDCB0_SHIFT,   NULL,                                   0},
    {"M8B",         LCDC_LcdControl_M8B,        LCDC_LcdControl_M8B_SHIFT,      lcdc_lcdc_lcdcontrol_m8b_values,        ARRAY_SIZE(lcdc_lcdc_lcdcontrol_m8b_values)},
    {"FDD",         LCDC_LcdControl_FDD,        LCDC_LcdControl_FDD_SHIFT,      NULL,                                   0},
    {"PLM",         LCDC_LcdControl_PLM,        LCDC_LcdControl_PLM_SHIFT,      lcdc_lcdc_lcdcontrol_plm_values,        ARRAY_SIZE(lcdc_lcdc_lcdcontrol_plm_values)},
    {"LCDCB1",      LCDC_LcdControl_LCDCB1,     LCDC_LcdControl_LCDCB1_SHIFT,   NULL,                                   0},
    {"TFT_MAP",     LCDC_LcdControl_TFT_MAP,    LCDC_LcdControl_TFT_MAP_SHIFT,  lcdc_lcdc_lcdcontrol_tft_map_values,    ARRAY_SIZE(lcdc_lcdc_lcdcontrol_tft_map_values)},
    {"STN_565",     LCDC_LcdControl_STN_565,    LCDC_LcdControl_STN_565_SHIFT,  NULL,                                   0},
};

static const DebugRegField lcdc_lcdtiming0_fields[] = {
    {"PPL", LCDC_LcdTiming0_PPL,    LCDC_LcdTiming0_PPL_SHIFT,  NULL,   0},
    {"HSW", LCDC_LcdTiming0_HSW,    LCDC_LcdTiming0_HSW_SHIFT,  NULL,   0},
    {"HFP", LCDC_LcdTiming0_HFP,    LCDC_LcdTiming0_HFP_SHIFT,  NULL,   0},
    {"HBP", LCDC_LcdTiming0_HBP,    LCDC_LcdTiming0_HBP_SHIFT,  NULL,   0},
};

static const DebugRegField lcdc_lcdtiming1_fields[] = {
    {"LPP", LCDC_LcdTiming1_LPP,    LCDC_LcdTiming1_LPP_SHIFT,  NULL,   0},
    {"VSW", LCDC_LcdTiming1_VSW,    LCDC_LcdTiming1_VSW_SHIFT,  NULL,   0},
    {"VFP", LCDC_LcdTiming1_VFP,    LCDC_LcdTiming1_VFP_SHIFT,  NULL,   0},
    {"VBP", LCDC_LcdTiming1_VBP,    LCDC_LcdTiming1_VBP_SHIFT,  NULL,   0},
};

static const DebugRegValue lcdc_lcdc_lcdtiming2_phsvs_rise_fall_values[] = {
    {"FALLING", LCDC_LcdTiming2_PHSVS_RISE_FALL_FALLING},
    {"RISING",  LCDC_LcdTiming2_PHSVS_RISE_FALL_RISING},
};

static const DebugRegValue lcdc_lcdc_lcdtiming2_phsvs_on_off_values[] = {
    {"OPPOSITE",    LCDC_LcdTiming2_PHSVS_ON_OFF_OPPOSITE},
    {"SELECTED",    LCDC_LcdTiming2_PHSVS_ON_OFF_SELECTED},
};

static const DebugRegField lcdc_lcdtiming2_fields[] = {
    {"PCD",             LCDC_LcdTiming2_PCD,                LCDC_LcdTiming2_PCD_SHIFT,              NULL,                                           0},
    {"ACB",             LCDC_LcdTiming2_ACB,                LCDC_LcdTiming2_ACB_SHIFT,              NULL,                                           0},
    {"ACBI",            LCDC_LcdTiming2_ACBI,               LCDC_LcdTiming2_ACBI_SHIFT,             NULL,                                           0},
    {"IVS",             LCDC_LcdTiming2_IVS,                LCDC_LcdTiming2_IVS_SHIFT,              NULL,                                           0},
    {"IHS",             LCDC_LcdTiming2_IHS,                LCDC_LcdTiming2_IHS_SHIFT,              NULL,                                           0},
    {"IPC",             LCDC_LcdTiming2_IPC,                LCDC_LcdTiming2_IPC_SHIFT,              NULL,                                           0},
    {"IEO",             LCDC_LcdTiming2_IEO,                LCDC_LcdTiming2_IEO_SHIFT,              NULL,                                           0},
    {"PHSVS_RISE_FALL", LCDC_LcdTiming2_PHSVS_RISE_FALL,    LCDC_LcdTiming2_PHSVS_RISE_FALL_SHIFT,  lcdc_lcdc_lcdtiming2_phsvs_rise_fall_values,    ARRAY_SIZE(lcdc_lcdc_lcdtiming2_phsvs_rise_fall_values)},
    {"PHSVS_ON_OFF",    LCDC_LcdTiming2_PHSVS_ON_OFF,       LCDC_LcdTiming2_PHSVS_ON_OFF_SHIFT,     lcdc_lcdc_lcdtiming2_phsvs_on_off_values,       ARRAY_SIZE(lcdc_lcdc_lcdtiming2_phsvs_on_off_values)},
};

static const DebugRegField lcdc_lcdstatus_fields[] = {
    {"Done",    LCDC_LcdStatus_Done,    LCDC_LcdStatus_Done_SHIFT,  NULL,   0},
    {"Sync",    LCDC_LcdStatus_Sync,    LCDC_LcdStatus_Sync_SHIFT,  NULL,   0},
    {"ABC",     LCDC_LcdStatus_ABC,     LCDC_LcdStatus_ABC_SHIFT,   NULL,   0},
    {"FUF",     LCDC_LcdStatus_FUF,     LCDC_LcdStatus_FUF_SHIFT,   NULL,   0},
    {"PL",      LCDC_LcdStatus_PL,      LCDC_LcdStatus_PL_SHIFT,    NULL,   0},
};

static const DebugRegField lcdc_lcdsubpanel_fields[] = {
    {"DPD",     LCDC_LcdSubpanel_DPD,   LCDC_LcdSubpanel_DPD_SHIFT,     NULL,   0},
    {"LPPT",    LCDC_LcdSubpanel_LPPT,  LCDC_LcdSubpanel_LPPT_SHIFT,    NULL,   0},
    {"HOLS",    LCDC_LcdSubpanel_HOLS,  LCDC_LcdSubpanel_HOLS_SHIFT,    NULL,   0},
    {"SPEN",    LCDC_LcdSubpanel_SPEN,  LCDC_LcdSubpanel_SPEN_SHIFT,    NULL,   0},
};

static const DebugReg lcdc_regs[] = {
    {"LcdControl",  LCDC_LcdControl,    lcdc_lcdcontrol_fields,     ARRAY_SIZE(lcdc_lcdcontrol_fields)},
    {"LcdTiming0",  LCDC_LcdTiming0,    lcdc_lcdtiming0_fields,     ARRAY_SIZE(lcdc_lcdtiming0_fields)},
    {"LcdTiming1",  LCDC_LcdTiming1,    lcdc_lcdtiming1_fields,     ARRAY_SIZE(lcdc_lcdtiming1_fields)},
    {"LcdTiming2",  LCDC_LcdTiming2,    lcdc_lcdtiming2_fields,     ARRAY_SIZE(lcdc_lcdtiming2_fields)},
    {"LcdStatus",   LCDC_LcdStatus,     lcdc_lcdstatus_fields,      ARRAY_SIZE(lcdc_lcdstatus_fields)},
    {"LcdSubpanel", LCDC_LcdSubpanel,   lcdc_lcdsubpanel_fields,    ARRAY_SIZE(lcdc_lcdsubpanel_fields)},
};

const DebugRegs ti_lcdc_debug_regs = {
    .regs = lcdc_regs,
    .count = ARRAY_SIZE(lcdc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
