#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField tcm8210md_version_fields[] = {
    { "VNUM",   TCM8210MD_VERSION_VNUM, TCM8210MD_VERSION_VNUM_SHIFT,   NULL,   0 },
};

static const DebugRegValue tcm8210md_frame_clock_fields_acfdet_values[] = {
    { "AUTO",   TCM8210MD_FRAME_CLOCK_ACFDET_AUTO },
    { "MANUAL", TCM8210MD_FRAME_CLOCK_ACFDET_MANUAL },
};

static const DebugRegValue tcm8210md_frame_clock_fields_dclkp_values[] = {
    { "NORMAL",     TCM8210MD_FRAME_CLOCK_DCLKP_NORMAL },
    { "REVERSE",    TCM8210MD_FRAME_CLOCK_DCLKP_REVERSE },
};

static const DebugRegValue tcm8210md_frame_clock_fields_eck_values[] = {
    { "PLL_OFF",    TCM8210MD_FRAME_CLOCK_ECK_PLL_OFF },
    { "MHZ_13",     TCM8210MD_FRAME_CLOCK_ECK_MHZ_13 },
    { "MHZ_6_5",    TCM8210MD_FRAME_CLOCK_ECK_MHZ_6_5 },
    { "MHZ_19_2",   TCM8210MD_FRAME_CLOCK_ECK_MHZ_19_2 },
    { "MHZ_9_6",    TCM8210MD_FRAME_CLOCK_ECK_MHZ_9_6 },
    { "MHZ_16_8",   TCM8210MD_FRAME_CLOCK_ECK_MHZ_16_8 },
    { "MHZ_8_4",    TCM8210MD_FRAME_CLOCK_ECK_MHZ_8_4 },
    { "MHZ_19_44",  TCM8210MD_FRAME_CLOCK_ECK_MHZ_19_44 },
    { "MHZ_9_72",   TCM8210MD_FRAME_CLOCK_ECK_MHZ_9_72 },
};

static const DebugRegValue tcm8210md_frame_clock_fields_acf_values[] = {
    { "HZ_50",  TCM8210MD_FRAME_CLOCK_ACF_HZ_50 },
    { "HZ_60",  TCM8210MD_FRAME_CLOCK_ACF_HZ_60 },
};

static const DebugRegValue tcm8210md_frame_clock_fields_fps_values[] = {
    { "FPS_30", TCM8210MD_FRAME_CLOCK_FPS_FPS_30 },
    { "FPS_15", TCM8210MD_FRAME_CLOCK_FPS_FPS_15 },
};

static const DebugRegField tcm8210md_frame_clock_fields[] = {
    { "ACFDET", TCM8210MD_FRAME_CLOCK_ACFDET,   TCM8210MD_FRAME_CLOCK_ACFDET_SHIFT, tcm8210md_frame_clock_fields_acfdet_values, ARRAY_SIZE(tcm8210md_frame_clock_fields_acfdet_values) },
    { "DCLKP",  TCM8210MD_FRAME_CLOCK_DCLKP,    TCM8210MD_FRAME_CLOCK_DCLKP_SHIFT,  tcm8210md_frame_clock_fields_dclkp_values,  ARRAY_SIZE(tcm8210md_frame_clock_fields_dclkp_values) },
    { "ECK",    TCM8210MD_FRAME_CLOCK_ECK,      TCM8210MD_FRAME_CLOCK_ECK_SHIFT,    tcm8210md_frame_clock_fields_eck_values,    ARRAY_SIZE(tcm8210md_frame_clock_fields_eck_values) },
    { "ACF",    TCM8210MD_FRAME_CLOCK_ACF,      TCM8210MD_FRAME_CLOCK_ACF_SHIFT,    tcm8210md_frame_clock_fields_acf_values,    ARRAY_SIZE(tcm8210md_frame_clock_fields_acf_values) },
    { "FPS",    TCM8210MD_FRAME_CLOCK_FPS,      TCM8210MD_FRAME_CLOCK_FPS_SHIFT,    tcm8210md_frame_clock_fields_fps_values,    ARRAY_SIZE(tcm8210md_frame_clock_fields_fps_values) },
};

static const DebugRegValue tcm8210md_output_format_fields_cm_values[] = {
    { "COLOR",  TCM8210MD_OUTPUT_FORMAT_CM_COLOR },
    { "BW",     TCM8210MD_OUTPUT_FORMAT_CM_BW },
};

static const DebugRegValue tcm8210md_output_format_fields_picfmt_values[] = {
    { "YUV422", TCM8210MD_OUTPUT_FORMAT_PICFMT_YUV422 },
    { "RGB565", TCM8210MD_OUTPUT_FORMAT_PICFMT_RGB565 },
};

static const DebugRegValue tcm8210md_output_format_fields_picsiz_values[] = {
    { "VGA",            TCM8210MD_OUTPUT_FORMAT_PICSIZ_VGA },
    { "QVGA_FULL",      TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_FULL },
    { "QVGA_ZOOM",      TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_ZOOM },
    { "QQVGA_FULL",     TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_FULL },
    { "QQVGA_ZOOM",     TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_ZOOM },
    { "CIF_FULL",       TCM8210MD_OUTPUT_FORMAT_PICSIZ_CIF_FULL },
    { "QCIF_FULL",      TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_FULL },
    { "QCIF_ZOOM",      TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_ZOOM },
    { "SUBQCIF_FULL",   TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_FULL },
    { "SUBQCIF_ZOOM",   TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_ZOOM },
};

static const DebugRegValue tcm8210md_output_format_fields_datahz_values[] = {
    { "OUT",    TCM8210MD_OUTPUT_FORMAT_DATAHZ_OUT },
    { "HI_Z",   TCM8210MD_OUTPUT_FORMAT_DATAHZ_HI_Z },
};

static const DebugRegValue tcm8210md_output_format_fields_doutsw_values[] = {
    { "ON",     TCM8210MD_OUTPUT_FORMAT_DOUTSW_ON },
    { "OFF",    TCM8210MD_OUTPUT_FORMAT_DOUTSW_OFF },
};

static const DebugRegField tcm8210md_output_format_fields[] = {
    { "CM",     TCM8210MD_OUTPUT_FORMAT_CM,     TCM8210MD_OUTPUT_FORMAT_CM_SHIFT,       tcm8210md_output_format_fields_cm_values,       ARRAY_SIZE(tcm8210md_output_format_fields_cm_values) },
    { "PICFMT", TCM8210MD_OUTPUT_FORMAT_PICFMT, TCM8210MD_OUTPUT_FORMAT_PICFMT_SHIFT,   tcm8210md_output_format_fields_picfmt_values,   ARRAY_SIZE(tcm8210md_output_format_fields_picfmt_values) },
    { "PICSIZ", TCM8210MD_OUTPUT_FORMAT_PICSIZ, TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT,   tcm8210md_output_format_fields_picsiz_values,   ARRAY_SIZE(tcm8210md_output_format_fields_picsiz_values) },
    { "DATAHZ", TCM8210MD_OUTPUT_FORMAT_DATAHZ, TCM8210MD_OUTPUT_FORMAT_DATAHZ_SHIFT,   tcm8210md_output_format_fields_datahz_values,   ARRAY_SIZE(tcm8210md_output_format_fields_datahz_values) },
    { "DOUTSW", TCM8210MD_OUTPUT_FORMAT_DOUTSW, TCM8210MD_OUTPUT_FORMAT_DOUTSW_SHIFT,   tcm8210md_output_format_fields_doutsw_values,   ARRAY_SIZE(tcm8210md_output_format_fields_doutsw_values) },
};

static const DebugRegValue tcm8210md_readout_fields_esrlsw_values[] = {
    { "SHORT",      TCM8210MD_READOUT_ESRLSW_SHORT },
    { "LONG",       TCM8210MD_READOUT_ESRLSW_LONG },
    { "EXTRA_LONG", TCM8210MD_READOUT_ESRLSW_EXTRA_LONG },
};

static const DebugRegField tcm8210md_readout_fields[] = {
    { "V_LENGTH",   TCM8210MD_READOUT_V_LENGTH, TCM8210MD_READOUT_V_LENGTH_SHIFT,   NULL,                                   0 },
    { "ESRLSW",     TCM8210MD_READOUT_ESRLSW,   TCM8210MD_READOUT_ESRLSW_SHIFT,     tcm8210md_readout_fields_esrlsw_values, ARRAY_SIZE(tcm8210md_readout_fields_esrlsw_values) },
    { "H_INV",      TCM8210MD_READOUT_H_INV,    TCM8210MD_READOUT_H_INV_SHIFT,      NULL,                                   0 },
    { "V_INV",      TCM8210MD_READOUT_V_INV,    TCM8210MD_READOUT_V_INV_SHIFT,      NULL,                                   0 },
};

static const DebugRegValue tcm8210md_alc_shutter_fields_alcsw_values[] = {
    { "AUTO",   TCM8210MD_ALC_SHUTTER_ALCSW_AUTO },
    { "MANUAL", TCM8210MD_ALC_SHUTTER_ALCSW_MANUAL },
};

static const DebugRegField tcm8210md_alc_shutter_fields[] = {
    { "ESRSPD", TCM8210MD_ALC_SHUTTER_ESRSPD,   TCM8210MD_ALC_SHUTTER_ESRSPD_SHIFT, NULL,                                       0 },
    { "ESRLIM", TCM8210MD_ALC_SHUTTER_ESRLIM,   TCM8210MD_ALC_SHUTTER_ESRLIM_SHIFT, NULL,                                       0 },
    { "ALCSW",  TCM8210MD_ALC_SHUTTER_ALCSW,    TCM8210MD_ALC_SHUTTER_ALCSW_SHIFT,  tcm8210md_alc_shutter_fields_alcsw_values,  ARRAY_SIZE(tcm8210md_alc_shutter_fields_alcsw_values) },
};

static const DebugRegField tcm8210md_shutter_fields[] = {
    { "ESRSPD", TCM8210MD_SHUTTER_ESRSPD,   TCM8210MD_SHUTTER_ESRSPD_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_gain_fields[] = {
    { "AG", TCM8210MD_GAIN_AG,  TCM8210MD_GAIN_AG_SHIFT,    NULL,   0 },
};

static const DebugRegValue tcm8210md_alc_mode_fields_alcmode_values[] = {
    { "CENTER_WEIGHT",  TCM8210MD_ALC_MODE_ALCMODE_CENTER_WEIGHT },
    { "AVERAGE",        TCM8210MD_ALC_MODE_ALCMODE_AVERAGE },
    { "CENTER_ONLY",    TCM8210MD_ALC_MODE_ALCMODE_CENTER_ONLY },
    { "BACKLIGHT",      TCM8210MD_ALC_MODE_ALCMODE_BACKLIGHT },
};

static const DebugRegField tcm8210md_alc_mode_fields[] = {
    { "ALCH",       TCM8210MD_ALC_MODE_ALCH,    TCM8210MD_ALC_MODE_ALCH_SHIFT,      NULL,                                       0 },
    { "ALCMODE",    TCM8210MD_ALC_MODE_ALCMODE, TCM8210MD_ALC_MODE_ALCMODE_SHIFT,   tcm8210md_alc_mode_fields_alcmode_values,   ARRAY_SIZE(tcm8210md_alc_mode_fields_alcmode_values) },
};

static const DebugRegField tcm8210md_alc_level_fields[] = {
    { "ALCL",   TCM8210MD_ALC_LEVEL_ALCL,   TCM8210MD_ALC_LEVEL_ALCL_SHIFT, NULL,   0 },
};

static const DebugRegValue tcm8210md_awb_control_fields_awbsw_values[] = {
    { "AUTO",   TCM8210MD_AWB_CONTROL_AWBSW_AUTO },
    { "MANUAL", TCM8210MD_AWB_CONTROL_AWBSW_MANUAL },
};

static const DebugRegField tcm8210md_awb_control_fields[] = {
    { "AWBSW",  TCM8210MD_AWB_CONTROL_AWBSW,    TCM8210MD_AWB_CONTROL_AWBSW_SHIFT,  tcm8210md_awb_control_fields_awbsw_values,  ARRAY_SIZE(tcm8210md_awb_control_fields_awbsw_values) },
};

static const DebugRegField tcm8210md_awb_red_gain_fields[] = {
    { "MRG",    TCM8210MD_AWB_RED_GAIN_MRG, TCM8210MD_AWB_RED_GAIN_MRG_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_awb_blue_gain_fields[] = {
    { "MBG",    TCM8210MD_AWB_BLUE_GAIN_MBG,    TCM8210MD_AWB_BLUE_GAIN_MBG_SHIFT,  NULL,   0 },
};

static const DebugRegValue tcm8210md_gamma_fields_gamsw_values[] = {
    { "ON",     TCM8210MD_GAMMA_GAMSW_ON },
    { "OFF",    TCM8210MD_GAMMA_GAMSW_OFF },
};

static const DebugRegField tcm8210md_gamma_fields[] = {
    { "GAMSW",  TCM8210MD_GAMMA_GAMSW,  TCM8210MD_GAMMA_GAMSW_SHIFT,    tcm8210md_gamma_fields_gamsw_values,    ARRAY_SIZE(tcm8210md_gamma_fields_gamsw_values) },
};

static const DebugRegField tcm8210md_h_detail_gain_fields[] = {
    { "HDTG",   TCM8210MD_H_DETAIL_GAIN_HDTG,   TCM8210MD_H_DETAIL_GAIN_HDTG_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_v_detail_gain_fields[] = {
    { "VDTG",   TCM8210MD_V_DETAIL_GAIN_VDTG,   TCM8210MD_V_DETAIL_GAIN_VDTG_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_detail_coring_fields[] = {
    { "VDTCORE",    TCM8210MD_DETAIL_CORING_VDTCORE,    TCM8210MD_DETAIL_CORING_VDTCORE_SHIFT,  NULL,   0 },
    { "HDTCORE",    TCM8210MD_DETAIL_CORING_HDTCORE,    TCM8210MD_DETAIL_CORING_HDTCORE_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_contrast_fields[] = {
    { "CONT",   TCM8210MD_CONTRAST_CONT,    TCM8210MD_CONTRAST_CONT_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_brightness_fields[] = {
    { "BRIGHT", TCM8210MD_BRIGHTNESS_BRIGHT,    TCM8210MD_BRIGHTNESS_BRIGHT_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_v_hue_fields[] = {
    { "VHUE",   TCM8210MD_V_HUE_VHUE,   TCM8210MD_V_HUE_VHUE_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_u_hue_fields[] = {
    { "UHUE",   TCM8210MD_U_HUE_UHUE,   TCM8210MD_U_HUE_UHUE_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_v_gain_fields[] = {
    { "VGAIN",  TCM8210MD_V_GAIN_VGAIN, TCM8210MD_V_GAIN_VGAIN_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_u_gain_fields[] = {
    { "UGAIN",  TCM8210MD_U_GAIN_UGAIN, TCM8210MD_U_GAIN_UGAIN_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_uv_coring_fields[] = {
    { "UVCORE", TCM8210MD_UV_CORING_UVCORE, TCM8210MD_UV_CORING_UVCORE_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_saturation_fields[] = {
    { "SATU",   TCM8210MD_SATURATION_SATU,  TCM8210MD_SATURATION_SATU_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_luma_mode_fields[] = {
    { "MIXHG",      TCM8210MD_LUMA_MODE_MIXHG,      TCM8210MD_LUMA_MODE_MIXHG_SHIFT,    NULL,   0 },
    { "YMODE",      TCM8210MD_LUMA_MODE_YMODE,      TCM8210MD_LUMA_MODE_YMODE_SHIFT,    NULL,   0 },
    { "MHLPFSEL",   TCM8210MD_LUMA_MODE_MHLPFSEL,   TCM8210MD_LUMA_MODE_MHLPFSEL_SHIFT, NULL,   0 },
    { "MHMODE",     TCM8210MD_LUMA_MODE_MHMODE,     TCM8210MD_LUMA_MODE_MHMODE_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_lens_shading_fields[] = {
    { "LENS",   TCM8210MD_LENS_SHADING_LENS,    TCM8210MD_LENS_SHADING_LENS_SHIFT,  NULL,   0 },
};

static const DebugRegValue tcm8210md_gain_limit_fields_lensrpol_values[] = {
    { "GAIN_UP",    TCM8210MD_GAIN_LIMIT_LENSRPOL_GAIN_UP },
    { "GAIN_DOWN",  TCM8210MD_GAIN_LIMIT_LENSRPOL_GAIN_DOWN },
};

static const DebugRegField tcm8210md_gain_limit_fields[] = {
    { "LENSRGAIN",  TCM8210MD_GAIN_LIMIT_LENSRGAIN, TCM8210MD_GAIN_LIMIT_LENSRGAIN_SHIFT,   NULL,                                           0 },
    { "LENSRPOL",   TCM8210MD_GAIN_LIMIT_LENSRPOL,  TCM8210MD_GAIN_LIMIT_LENSRPOL_SHIFT,    tcm8210md_gain_limit_fields_lensrpol_values,    ARRAY_SIZE(tcm8210md_gain_limit_fields_lensrpol_values) },
    { "AGLIM",      TCM8210MD_GAIN_LIMIT_AGLIM,     TCM8210MD_GAIN_LIMIT_AGLIM_SHIFT,       NULL,                                           0 },
};

static const DebugRegField tcm8210md_banding_50hz_fields[] = {
    { "ES100S", TCM8210MD_BANDING_50HZ_ES100S,  TCM8210MD_BANDING_50HZ_ES100S_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_banding_60hz_fields[] = {
    { "ES120S", TCM8210MD_BANDING_60HZ_ES120S,  TCM8210MD_BANDING_60HZ_ES120S_SHIFT,    NULL,   0 },
};

static const DebugRegValue tcm8210md_sync_code_fields_picsel_values[] = {
    { "COLORBAR",   TCM8210MD_SYNC_CODE_PICSEL_COLORBAR },
    { "RAMP1",      TCM8210MD_SYNC_CODE_PICSEL_RAMP1 },
    { "RAMP2",      TCM8210MD_SYNC_CODE_PICSEL_RAMP2 },
};

static const DebugRegValue tcm8210md_sync_code_fields_tespic_values[] = {
    { "NOT_OUT",    TCM8210MD_SYNC_CODE_TESPIC_NOT_OUT },
    { "OUT",        TCM8210MD_SYNC_CODE_TESPIC_OUT },
};

static const DebugRegValue tcm8210md_sync_code_fields_hsyncsel_values[] = {
    { "NORMAL",     TCM8210MD_SYNC_CODE_HSYNCSEL_NORMAL },
    { "H_BLANKING", TCM8210MD_SYNC_CODE_HSYNCSEL_H_BLANKING },
};

static const DebugRegValue tcm8210md_sync_code_fields_codesel_values[] = {
    { "ORIGINAL",   TCM8210MD_SYNC_CODE_CODESEL_ORIGINAL },
    { "ITU656",     TCM8210MD_SYNC_CODE_CODESEL_ITU656 },
};

static const DebugRegValue tcm8210md_sync_code_fields_codesw_values[] = {
    { "OFF",    TCM8210MD_SYNC_CODE_CODESW_OFF },
    { "OUT",    TCM8210MD_SYNC_CODE_CODESW_OUT },
};

static const DebugRegField tcm8210md_sync_code_fields[] = {
    { "PICSEL",     TCM8210MD_SYNC_CODE_PICSEL,     TCM8210MD_SYNC_CODE_PICSEL_SHIFT,   tcm8210md_sync_code_fields_picsel_values,   ARRAY_SIZE(tcm8210md_sync_code_fields_picsel_values) },
    { "TESPIC",     TCM8210MD_SYNC_CODE_TESPIC,     TCM8210MD_SYNC_CODE_TESPIC_SHIFT,   tcm8210md_sync_code_fields_tespic_values,   ARRAY_SIZE(tcm8210md_sync_code_fields_tespic_values) },
    { "HSYNCSEL",   TCM8210MD_SYNC_CODE_HSYNCSEL,   TCM8210MD_SYNC_CODE_HSYNCSEL_SHIFT, tcm8210md_sync_code_fields_hsyncsel_values, ARRAY_SIZE(tcm8210md_sync_code_fields_hsyncsel_values) },
    { "CODESEL",    TCM8210MD_SYNC_CODE_CODESEL,    TCM8210MD_SYNC_CODE_CODESEL_SHIFT,  tcm8210md_sync_code_fields_codesel_values,  ARRAY_SIZE(tcm8210md_sync_code_fields_codesel_values) },
    { "CODESW",     TCM8210MD_SYNC_CODE_CODESW,     TCM8210MD_SYNC_CODE_CODESW_SHIFT,   tcm8210md_sync_code_fields_codesw_values,   ARRAY_SIZE(tcm8210md_sync_code_fields_codesw_values) },
    { "D_MASK",     TCM8210MD_SYNC_CODE_D_MASK,     TCM8210MD_SYNC_CODE_D_MASK_SHIFT,   NULL,                                       0 },
};

static const DebugRegValue tcm8210md_power_fields_sleepsw_values[] = {
    { "ACTIVE", TCM8210MD_POWER_SLEEPSW_ACTIVE },
    { "SLEEP",  TCM8210MD_POWER_SLEEPSW_SLEEP },
};

static const DebugRegField tcm8210md_power_fields[] = {
    { "SRST",       TCM8210MD_POWER_SRST,       TCM8210MD_POWER_SRST_SHIFT,     NULL,                                   0 },
    { "SLEEPSW",    TCM8210MD_POWER_SLEEPSW,    TCM8210MD_POWER_SLEEPSW_SHIFT,  tcm8210md_power_fields_sleepsw_values,  ARRAY_SIZE(tcm8210md_power_fields_sleepsw_values) },
};

static const DebugRegField tcm8210md_h_num_fields[] = {
    { "HNUM",   TCM8210MD_H_NUM_HNUM,   TCM8210MD_H_NUM_HNUM_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_hpph_fields[] = {
    { "HPPH",   TCM8210MD_HPPH_HPPH,    TCM8210MD_HPPH_HPPH_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_hpph_vrrph_fields[] = {
    { "VRRPH",  TCM8210MD_HPPH_VRRPH_VRRPH, TCM8210MD_HPPH_VRRPH_VRRPH_SHIFT,   NULL,   0 },
    { "HPPH",   TCM8210MD_HPPH_VRRPH_HPPH,  TCM8210MD_HPPH_VRRPH_HPPH_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_hdspph_fields[] = {
    { "HDSPPH", TCM8210MD_HDSPPH_HDSPPH,    TCM8210MD_HDSPPH_HDSPPH_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_hdspph_vdspph_fields[] = {
    { "VDSPPH", TCM8210MD_HDSPPH_VDSPPH_VDSPPH, TCM8210MD_HDSPPH_VDSPPH_VDSPPH_SHIFT,   NULL,   0 },
    { "HDSPPH", TCM8210MD_HDSPPH_VDSPPH_HDSPPH, TCM8210MD_HDSPPH_VDSPPH_HDSPPH_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_haprph_fields[] = {
    { "HAPRPH", TCM8210MD_HAPRPH_HAPRPH,    TCM8210MD_HAPRPH_HAPRPH_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_haprph_high_fields[] = {
    { "HAPRPH", TCM8210MD_HAPRPH_HIGH_HAPRPH,   TCM8210MD_HAPRPH_HIGH_HAPRPH_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_houtph_fields[] = {
    { "HOUTPH", TCM8210MD_HOUTPH_HOUTPH,    TCM8210MD_HOUTPH_HOUTPH_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_houtph_voutph_fields[] = {
    { "VOUTPH", TCM8210MD_HOUTPH_VOUTPH_VOUTPH, TCM8210MD_HOUTPH_VOUTPH_VOUTPH_SHIFT,   NULL,   0 },
    { "HOUTPH", TCM8210MD_HOUTPH_VOUTPH_HOUTPH, TCM8210MD_HOUTPH_VOUTPH_HOUTPH_SHIFT,   NULL,   0 },
};

static const DebugRegValue tcm8210md_flash_strobe_fields_fsstbpol_values[] = {
    { "NORMAL", TCM8210MD_FLASH_STROBE_FSSTBPOL_NORMAL },
    { "INVERT", TCM8210MD_FLASH_STROBE_FSSTBPOL_INVERT },
};

static const DebugRegValue tcm8210md_flash_strobe_fields_fsstbsw_values[] = {
    { "NOT_OUT",    TCM8210MD_FLASH_STROBE_FSSTBSW_NOT_OUT },
    { "OUT",        TCM8210MD_FLASH_STROBE_FSSTBSW_OUT },
};

static const DebugRegField tcm8210md_flash_strobe_fields[] = {
    { "FSSTBPH",    TCM8210MD_FLASH_STROBE_FSSTBPH,     TCM8210MD_FLASH_STROBE_FSSTBPH_SHIFT,   NULL,                                           0 },
    { "FSSTBPOL",   TCM8210MD_FLASH_STROBE_FSSTBPOL,    TCM8210MD_FLASH_STROBE_FSSTBPOL_SHIFT,  tcm8210md_flash_strobe_fields_fsstbpol_values,  ARRAY_SIZE(tcm8210md_flash_strobe_fields_fsstbpol_values) },
    { "FSSTBSW",    TCM8210MD_FLASH_STROBE_FSSTBSW,     TCM8210MD_FLASH_STROBE_FSSTBSW_SHIFT,   tcm8210md_flash_strobe_fields_fsstbsw_values,   ARRAY_SIZE(tcm8210md_flash_strobe_fields_fsstbsw_values) },
};

static const DebugRegField tcm8210md_flash_strobe_width_fields[] = {
    { "FSSTBW", TCM8210MD_FLASH_STROBE_WIDTH_FSSTBW,    TCM8210MD_FLASH_STROBE_WIDTH_FSSTBW_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_scmd_high_fields[] = {
    { "SCMD",   TCM8210MD_SCMD_HIGH_SCMD,   TCM8210MD_SCMD_HIGH_SCMD_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_scmd_mid_fields[] = {
    { "SCMD",   TCM8210MD_SCMD_MID_SCMD,    TCM8210MD_SCMD_MID_SCMD_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_scmd_low_fields[] = {
    { "SCMD",   TCM8210MD_SCMD_LOW_SCMD,    TCM8210MD_SCMD_LOW_SCMD_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_test_2e_fields[] = {
    { "TROM",       TCM8210MD_TEST_2E_TROM,     TCM8210MD_TEST_2E_TROM_SHIFT,       NULL,   0 },
    { "TCRAM",      TCM8210MD_TEST_2E_TCRAM,    TCM8210MD_TEST_2E_TCRAM_SHIFT,      NULL,   0 },
    { "TCSBIN",     TCM8210MD_TEST_2E_TCSBIN,   TCM8210MD_TEST_2E_TCSBIN_SHIFT,     NULL,   0 },
    { "TCPEROSW",   TCM8210MD_TEST_2E_TCPEROSW, TCM8210MD_TEST_2E_TCPEROSW_SHIFT,   NULL,   0 },
    { "TCSB1L",     TCM8210MD_TEST_2E_TCSB1L,   TCM8210MD_TEST_2E_TCSB1L_SHIFT,     NULL,   0 },
};

static const DebugRegField tcm8210md_test_2f_fields[] = {
    { "TACDET",     TCM8210MD_TEST_2F_TACDET,   TCM8210MD_TEST_2F_TACDET_SHIFT,     NULL,   0 },
    { "TWBG",       TCM8210MD_TEST_2F_TWBG,     TCM8210MD_TEST_2F_TWBG_SHIFT,       NULL,   0 },
    { "TWBS",       TCM8210MD_TEST_2F_TWBS,     TCM8210MD_TEST_2F_TWBS_SHIFT,       NULL,   0 },
    { "TALCRST",    TCM8210MD_TEST_2F_TALCRST,  TCM8210MD_TEST_2F_TALCRST_SHIFT,    NULL,   0 },
    { "TCPERAGC",   TCM8210MD_TEST_2F_TCPERAGC, TCM8210MD_TEST_2F_TCPERAGC_SHIFT,   NULL,   0 },
    { "TSPCHK",     TCM8210MD_TEST_2F_TSPCHK,   TCM8210MD_TEST_2F_TSPCHK_SHIFT,     NULL,   0 },
    { "TCRAMS",     TCM8210MD_TEST_2F_TCRAMS,   TCM8210MD_TEST_2F_TCRAMS_SHIFT,     NULL,   0 },
};

static const DebugRegValue tcm8210md_test_30_fields_pcmode_values[] = {
    { "NORMAL", TCM8210MD_TEST_30_PCMODE_NORMAL },
    { "DAFC",   TCM8210MD_TEST_30_PCMODE_DAFC },
};

static const DebugRegField tcm8210md_test_30_fields[] = {
    { "TCSB",       TCM8210MD_TEST_30_TCSB,     TCM8210MD_TEST_30_TCSB_SHIFT,       NULL,                                   0 },
    { "TGAMROM",    TCM8210MD_TEST_30_TGAMROM,  TCM8210MD_TEST_30_TGAMROM_SHIFT,    NULL,                                   0 },
    { "PCMODE",     TCM8210MD_TEST_30_PCMODE,   TCM8210MD_TEST_30_PCMODE_SHIFT,     tcm8210md_test_30_fields_pcmode_values, ARRAY_SIZE(tcm8210md_test_30_fields_pcmode_values) },
};

static const DebugRegField tcm8210md_test_31_fields[] = {
    { "TDISP",      TCM8210MD_TEST_31_TDISP,    TCM8210MD_TEST_31_TDISP_SHIFT,      NULL,   0 },
    { "PBDISP",     TCM8210MD_TEST_31_PBDISP,   TCM8210MD_TEST_31_PBDISP_SHIFT,     NULL,   0 },
    { "TALCOSW",    TCM8210MD_TEST_31_TALCOSW,  TCM8210MD_TEST_31_TALCOSW_SHIFT,    NULL,   0 },
    { "TALCDISP",   TCM8210MD_TEST_31_TALCDISP, TCM8210MD_TEST_31_TALCDISP_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_shutter_out_high_fields[] = {
    { "ESROUT", TCM8210MD_SHUTTER_OUT_HIGH_ESROUT,  TCM8210MD_SHUTTER_OUT_HIGH_ESROUT_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_shutter_out_low_fields[] = {
    { "ESROUT", TCM8210MD_SHUTTER_OUT_LOW_ESROUT,   TCM8210MD_SHUTTER_OUT_LOW_ESROUT_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_gain_out_fields[] = {
    { "AGOUT",  TCM8210MD_GAIN_OUT_AGOUT,   TCM8210MD_GAIN_OUT_AGOUT_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_digital_gain_out_fields[] = {
    { "DGOUT",  TCM8210MD_DIGITAL_GAIN_OUT_DGOUT,   TCM8210MD_DIGITAL_GAIN_OUT_DGOUT_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_alc_data_fields[] = {
    { "ALCDATA",    TCM8210MD_ALC_DATA_ALCDATA, TCM8210MD_ALC_DATA_ALCDATA_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_awb_ry_data_fields[] = {
    { "AWBRYDA",    TCM8210MD_AWB_RY_DATA_AWBRYDA,  TCM8210MD_AWB_RY_DATA_AWBRYDA_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_awb_by_data_fields[] = {
    { "AWBBYDA",    TCM8210MD_AWB_BY_DATA_AWBBYDA,  TCM8210MD_AWB_BY_DATA_AWBBYDA_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_flickerless_fields[] = {
    { "FLLSLIM",    TCM8210MD_FLICKERLESS_FLLSLIM,  TCM8210MD_FLICKERLESS_FLLSLIM_SHIFT,    NULL,   0 },
    { "FLLSMODE",   TCM8210MD_FLICKERLESS_FLLSMODE, TCM8210MD_FLICKERLESS_FLLSMODE_SHIFT,   NULL,   0 },
    { "AGSLOW1",    TCM8210MD_FLICKERLESS_AGSLOW1,  TCM8210MD_FLICKERLESS_AGSLOW1_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_flicker_detect_fields[] = {
    { "ACDETNC",    TCM8210MD_FLICKER_DETECT_ACDETNC,   TCM8210MD_FLICKER_DETECT_ACDETNC_SHIFT, NULL,   0 },
    { "DETSEL",     TCM8210MD_FLICKER_DETECT_DETSEL,    TCM8210MD_FLICKER_DETECT_DETSEL_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_digital_gain_fields[] = {
    { "DG",         TCM8210MD_DIGITAL_GAIN_DG,      TCM8210MD_DIGITAL_GAIN_DG_SHIFT,        NULL,   0 },
    { "AGSLOW2",    TCM8210MD_DIGITAL_GAIN_AGSLOW2, TCM8210MD_DIGITAL_GAIN_AGSLOW2_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_alc_reject_level_fields[] = {
    { "REJHLEV",    TCM8210MD_ALC_REJECT_LEVEL_REJHLEV, TCM8210MD_ALC_REJECT_LEVEL_REJHLEV_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_alc_speed_fields[] = {
    { "REJH",       TCM8210MD_ALC_SPEED_REJH,       TCM8210MD_ALC_SPEED_REJH_SHIFT,     NULL,   0 },
    { "ALCSTEP",    TCM8210MD_ALC_SPEED_ALCSTEP,    TCM8210MD_ALC_SPEED_ALCSTEP_SHIFT,  NULL,   0 },
    { "ALCSPD",     TCM8210MD_ALC_SPEED_ALCSPD,     TCM8210MD_ALC_SPEED_ALCSPD_SHIFT,   NULL,   0 },
    { "FPSLNKSW",   TCM8210MD_ALC_SPEED_FPSLNKSW,   TCM8210MD_ALC_SPEED_FPSLNKSW_SHIFT, NULL,   0 },
    { "ALCLOCK",    TCM8210MD_ALC_SPEED_ALCLOCK,    TCM8210MD_ALC_SPEED_ALCLOCK_SHIFT,  NULL,   0 },
};

static const DebugRegValue tcm8210md_shutter_limit_fields_shesrsw_values[] = {
    { "DISABLE",    TCM8210MD_SHUTTER_LIMIT_SHESRSW_DISABLE },
    { "ENABLE",     TCM8210MD_SHUTTER_LIMIT_SHESRSW_ENABLE },
};

static const DebugRegField tcm8210md_shutter_limit_fields[] = {
    { "ELSTART",    TCM8210MD_SHUTTER_LIMIT_ELSTART,    TCM8210MD_SHUTTER_LIMIT_ELSTART_SHIFT,  NULL,                                           0 },
    { "ELSTEP",     TCM8210MD_SHUTTER_LIMIT_ELSTEP,     TCM8210MD_SHUTTER_LIMIT_ELSTEP_SHIFT,   NULL,                                           0 },
    { "SHESRSPD",   TCM8210MD_SHUTTER_LIMIT_SHESRSPD,   TCM8210MD_SHUTTER_LIMIT_SHESRSPD_SHIFT, NULL,                                           0 },
    { "ESLIMSEL",   TCM8210MD_SHUTTER_LIMIT_ESLIMSEL,   TCM8210MD_SHUTTER_LIMIT_ESLIMSEL_SHIFT, NULL,                                           0 },
    { "SHESRSW",    TCM8210MD_SHUTTER_LIMIT_SHESRSW,    TCM8210MD_SHUTTER_LIMIT_SHESRSW_SHIFT,  tcm8210md_shutter_limit_fields_shesrsw_values,  ARRAY_SIZE(tcm8210md_shutter_limit_fields_shesrsw_values) },
};

static const DebugRegField tcm8210md_gain_min_fields[] = {
    { "AGMIN",  TCM8210MD_GAIN_MIN_AGMIN,   TCM8210MD_GAIN_MIN_AGMIN_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_matrix_polarity_fields[] = {
    { "DINCKSW",    TCM8210MD_MATRIX_POLARITY_DINCKSW,  TCM8210MD_MATRIX_POLARITY_DINCKSW_SHIFT,    NULL,   0 },
    { "CS3POL",     TCM8210MD_MATRIX_POLARITY_CS3POL,   TCM8210MD_MATRIX_POLARITY_CS3POL_SHIFT,     NULL,   0 },
    { "LI3POL",     TCM8210MD_MATRIX_POLARITY_LI3POL,   TCM8210MD_MATRIX_POLARITY_LI3POL_SHIFT,     NULL,   0 },
    { "CS1POL",     TCM8210MD_MATRIX_POLARITY_CS1POL,   TCM8210MD_MATRIX_POLARITY_CS1POL_SHIFT,     NULL,   0 },
    { "LI1POL",     TCM8210MD_MATRIX_POLARITY_LI1POL,   TCM8210MD_MATRIX_POLARITY_LI1POL_SHIFT,     NULL,   0 },
};

static const DebugRegField tcm8210md_jam_fields[] = {
    { "JAMG",   TCM8210MD_JAM_JAMG, TCM8210MD_JAM_JAMG_SHIFT,   NULL,   0 },
    { "JAMP",   TCM8210MD_JAM_JAMP, TCM8210MD_JAM_JAMP_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_pre_gain_gr_fields[] = {
    { "PREGRG", TCM8210MD_PRE_GAIN_GR_PREGRG,   TCM8210MD_PRE_GAIN_GR_PREGRG_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_pre_gain_gb_fields[] = {
    { "PREGBG", TCM8210MD_PRE_GAIN_GB_PREGBG,   TCM8210MD_PRE_GAIN_GB_PREGBG_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_pre_gain_r_fields[] = {
    { "PRERG",  TCM8210MD_PRE_GAIN_R_PRERG, TCM8210MD_PRE_GAIN_R_PRERG_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_pre_gain_b_fields[] = {
    { "PREBG",  TCM8210MD_PRE_GAIN_B_PREBG, TCM8210MD_PRE_GAIN_B_PREBG_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_mask_br_fields[] = {
    { "MSKBR",  TCM8210MD_MASK_BR_MSKBR,    TCM8210MD_MASK_BR_MSKBR_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_mask_gr_fields[] = {
    { "MSKGR",  TCM8210MD_MASK_GR_MSKGR,    TCM8210MD_MASK_GR_MSKGR_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_mask_rb_fields[] = {
    { "MSKRB",  TCM8210MD_MASK_RB_MSKRB,    TCM8210MD_MASK_RB_MSKRB_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_mask_gb_fields[] = {
    { "MSKGB",  TCM8210MD_MASK_GB_MSKGB,    TCM8210MD_MASK_GB_MSKGB_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_mask_rg_fields[] = {
    { "MSKRG",  TCM8210MD_MASK_RG_MSKRG,    TCM8210MD_MASK_RG_MSKRG_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_mask_bg_fields[] = {
    { "MSKBG",  TCM8210MD_MASK_BG_MSKBG,    TCM8210MD_MASK_BG_MSKBG_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_detail_core_level_fields[] = {
    { "DTCYLV", TCM8210MD_DETAIL_CORE_LEVEL_DTCYLV, TCM8210MD_DETAIL_CORE_LEVEL_DTCYLV_SHIFT,   NULL,   0 },
    { "VDTCSW", TCM8210MD_DETAIL_CORE_LEVEL_VDTCSW, TCM8210MD_DETAIL_CORE_LEVEL_VDTCSW_SHIFT,   NULL,   0 },
    { "HDTCSW", TCM8210MD_DETAIL_CORE_LEVEL_HDTCSW, TCM8210MD_DETAIL_CORE_LEVEL_HDTCSW_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_detail_gain_fields[] = {
    { "DTCGAIN",    TCM8210MD_DETAIL_GAIN_DTCGAIN,  TCM8210MD_DETAIL_GAIN_DTCGAIN_SHIFT,    NULL,   0 },
    { "VDTPSW",     TCM8210MD_DETAIL_GAIN_VDTPSW,   TCM8210MD_DETAIL_GAIN_VDTPSW_SHIFT,     NULL,   0 },
    { "HDTPSW",     TCM8210MD_DETAIL_GAIN_HDTPSW,   TCM8210MD_DETAIL_GAIN_HDTPSW_SHIFT,     NULL,   0 },
};

static const DebugRegField tcm8210md_detail_limit_fields[] = {
    { "DTLYLIM",    TCM8210MD_DETAIL_LIMIT_DTLYLIM,     TCM8210MD_DETAIL_LIMIT_DTLYLIM_SHIFT,   NULL,   0 },
    { "DTLLIMSW",   TCM8210MD_DETAIL_LIMIT_DTLLIMSW,    TCM8210MD_DETAIL_LIMIT_DTLLIMSW_SHIFT,  NULL,   0 },
    { "CS12POL",    TCM8210MD_DETAIL_LIMIT_CS12POL,     TCM8210MD_DETAIL_LIMIT_CS12POL_SHIFT,   NULL,   0 },
    { "LI12POL",    TCM8210MD_DETAIL_LIMIT_LI12POL,     TCM8210MD_DETAIL_LIMIT_LI12POL_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_y_cut_low_fields[] = {
    { "YLCUTL",     TCM8210MD_Y_CUT_LOW_YLCUTL,     TCM8210MD_Y_CUT_LOW_YLCUTL_SHIFT,       NULL,   0 },
    { "YLCUTLMSK",  TCM8210MD_Y_CUT_LOW_YLCUTLMSK,  TCM8210MD_Y_CUT_LOW_YLCUTLMSK_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_y_cut_high_fields[] = {
    { "YLCUTH",     TCM8210MD_Y_CUT_HIGH_YLCUTH,    TCM8210MD_Y_CUT_HIGH_YLCUTH_SHIFT,      NULL,   0 },
    { "YLCUTHMSK",  TCM8210MD_Y_CUT_HIGH_YLCUTHMSK, TCM8210MD_Y_CUT_HIGH_YLCUTHMSK_SHIFT,   NULL,   0 },
};

static const DebugRegField tcm8210md_uv_sknc_fields[] = {
    { "UVSKNC", TCM8210MD_UV_SKNC_UVSKNC,   TCM8210MD_UV_SKNC_UVSKNC_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_uv_lj_fields[] = {
    { "UVLJ",   TCM8210MD_UV_LJ_UVLJ,   TCM8210MD_UV_LJ_UVLJ_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_awb_gain_min_fields[] = {
    { "WBGMIN", TCM8210MD_AWB_GAIN_MIN_WBGMIN,  TCM8210MD_AWB_GAIN_MIN_WBGMIN_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_awb_gain_max_fields[] = {
    { "WBGMAX", TCM8210MD_AWB_GAIN_MAX_WBGMAX,  TCM8210MD_AWB_GAIN_MAX_WBGMAX_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_awb_mode_fields[] = {
    { "WBSPDUP",    TCM8210MD_AWB_MODE_WBSPDUP,     TCM8210MD_AWB_MODE_WBSPDUP_SHIFT,   NULL,   0 },
    { "WB2IM",      TCM8210MD_AWB_MODE_WB2IM,       TCM8210MD_AWB_MODE_WB2IM_SHIFT,     NULL,   0 },
    { "WBNOLJSC",   TCM8210MD_AWB_MODE_WBNOLJSC,    TCM8210MD_AWB_MODE_WBNOLJSC_SHIFT,  NULL,   0 },
    { "WBNOLJ",     TCM8210MD_AWB_MODE_WBNOLJ,      TCM8210MD_AWB_MODE_WBNOLJ_SHIFT,    NULL,   0 },
    { "WBDIVCLP",   TCM8210MD_AWB_MODE_WBDIVCLP,    TCM8210MD_AWB_MODE_WBDIVCLP_SHIFT,  NULL,   0 },
    { "AWBCSPOLE",  TCM8210MD_AWB_MODE_AWBCSPOLE,   TCM8210MD_AWB_MODE_AWBCSPOLE_SHIFT, NULL,   0 },
};

static const DebugRegField tcm8210md_awb_div_fields[] = {
    { "WBDIVSC",    TCM8210MD_AWB_DIV_WBDIVSC,  TCM8210MD_AWB_DIV_WBDIVSC_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_awb_area_fields[] = {
    { "WB2SP",      TCM8210MD_AWB_AREA_WB2SP,   TCM8210MD_AWB_AREA_WB2SP_SHIFT,     NULL,   0 },
    { "WBLOCK",     TCM8210MD_AWB_AREA_WBLOCK,  TCM8210MD_AWB_AREA_WBLOCK_SHIFT,    NULL,   0 },
    { "ALLAREA",    TCM8210MD_AWB_AREA_ALLAREA, TCM8210MD_AWB_AREA_ALLAREA_SHIFT,   NULL,   0 },
};

static const DebugRegValue tcm8210md_blemish_fields_kizusw_values[] = {
    { "OFF",    TCM8210MD_BLEMISH_KIZUSW_OFF },
    { "ON",     TCM8210MD_BLEMISH_KIZUSW_ON },
};

static const DebugRegField tcm8210md_blemish_fields[] = {
    { "ABCSW",  TCM8210MD_BLEMISH_ABCSW,    TCM8210MD_BLEMISH_ABCSW_SHIFT,  NULL,                                   0 },
    { "PBRDSW", TCM8210MD_BLEMISH_PBRDSW,   TCM8210MD_BLEMISH_PBRDSW_SHIFT, NULL,                                   0 },
    { "KIZUSW", TCM8210MD_BLEMISH_KIZUSW,   TCM8210MD_BLEMISH_KIZUSW_SHIFT, tcm8210md_blemish_fields_kizusw_values, ARRAY_SIZE(tcm8210md_blemish_fields_kizusw_values) },
};

static const DebugRegField tcm8210md_blemish_dlv_fields[] = {
    { "PBDLV",  TCM8210MD_BLEMISH_DLV_PBDLV,    TCM8210MD_BLEMISH_DLV_PBDLV_SHIFT,  NULL,   0 },
};

static const DebugRegField tcm8210md_blemish_c1lv_fields[] = {
    { "PBC1LV", TCM8210MD_BLEMISH_C1LV_PBC1LV,  TCM8210MD_BLEMISH_C1LV_PBC1LV_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_blemish_c2lv_fields[] = {
    { "PBC2LV", TCM8210MD_BLEMISH_C2LV_PBC2LV,  TCM8210MD_BLEMISH_C2LV_PBC2LV_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_blemish_c3lv_fields[] = {
    { "PBC3LV", TCM8210MD_BLEMISH_C3LV_PBC3LV,  TCM8210MD_BLEMISH_C3LV_PBC3LV_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_blemish_c4lv_fields[] = {
    { "PBC4LV", TCM8210MD_BLEMISH_C4LV_PBC4LV,  TCM8210MD_BLEMISH_C4LV_PBC4LV_SHIFT,    NULL,   0 },
};

static const DebugRegField tcm8210md_blemish_c5lv_fields[] = {
    { "PBC5LV", TCM8210MD_BLEMISH_C5LV_PBC5LV,  TCM8210MD_BLEMISH_C5LV_PBC5LV_SHIFT,    NULL,   0 },
};

static const DebugReg tcm8210md_regs[] = {
    { "UNK00",              TCM8210MD_UNK00,                NULL,                                   0 },
    { "VERSION",            TCM8210MD_VERSION,              tcm8210md_version_fields,               ARRAY_SIZE(tcm8210md_version_fields) },
    { "FRAME_CLOCK",        TCM8210MD_FRAME_CLOCK,          tcm8210md_frame_clock_fields,           ARRAY_SIZE(tcm8210md_frame_clock_fields) },
    { "OUTPUT_FORMAT",      TCM8210MD_OUTPUT_FORMAT,        tcm8210md_output_format_fields,         ARRAY_SIZE(tcm8210md_output_format_fields) },
    { "READOUT",            TCM8210MD_READOUT,              tcm8210md_readout_fields,               ARRAY_SIZE(tcm8210md_readout_fields) },
    { "ALC_SHUTTER",        TCM8210MD_ALC_SHUTTER,          tcm8210md_alc_shutter_fields,           ARRAY_SIZE(tcm8210md_alc_shutter_fields) },
    { "SHUTTER",            TCM8210MD_SHUTTER,              tcm8210md_shutter_fields,               ARRAY_SIZE(tcm8210md_shutter_fields) },
    { "GAIN",               TCM8210MD_GAIN,                 tcm8210md_gain_fields,                  ARRAY_SIZE(tcm8210md_gain_fields) },
    { "ALC_MODE",           TCM8210MD_ALC_MODE,             tcm8210md_alc_mode_fields,              ARRAY_SIZE(tcm8210md_alc_mode_fields) },
    { "ALC_LEVEL",          TCM8210MD_ALC_LEVEL,            tcm8210md_alc_level_fields,             ARRAY_SIZE(tcm8210md_alc_level_fields) },
    { "AWB_CONTROL",        TCM8210MD_AWB_CONTROL,          tcm8210md_awb_control_fields,           ARRAY_SIZE(tcm8210md_awb_control_fields) },
    { "AWB_RED_GAIN",       TCM8210MD_AWB_RED_GAIN,         tcm8210md_awb_red_gain_fields,          ARRAY_SIZE(tcm8210md_awb_red_gain_fields) },
    { "AWB_BLUE_GAIN",      TCM8210MD_AWB_BLUE_GAIN,        tcm8210md_awb_blue_gain_fields,         ARRAY_SIZE(tcm8210md_awb_blue_gain_fields) },
    { "GAMMA",              TCM8210MD_GAMMA,                tcm8210md_gamma_fields,                 ARRAY_SIZE(tcm8210md_gamma_fields) },
    { "H_DETAIL_GAIN",      TCM8210MD_H_DETAIL_GAIN,        tcm8210md_h_detail_gain_fields,         ARRAY_SIZE(tcm8210md_h_detail_gain_fields) },
    { "V_DETAIL_GAIN",      TCM8210MD_V_DETAIL_GAIN,        tcm8210md_v_detail_gain_fields,         ARRAY_SIZE(tcm8210md_v_detail_gain_fields) },
    { "DETAIL_CORING",      TCM8210MD_DETAIL_CORING,        tcm8210md_detail_coring_fields,         ARRAY_SIZE(tcm8210md_detail_coring_fields) },
    { "CONTRAST",           TCM8210MD_CONTRAST,             tcm8210md_contrast_fields,              ARRAY_SIZE(tcm8210md_contrast_fields) },
    { "BRIGHTNESS",         TCM8210MD_BRIGHTNESS,           tcm8210md_brightness_fields,            ARRAY_SIZE(tcm8210md_brightness_fields) },
    { "V_HUE",              TCM8210MD_V_HUE,                tcm8210md_v_hue_fields,                 ARRAY_SIZE(tcm8210md_v_hue_fields) },
    { "U_HUE",              TCM8210MD_U_HUE,                tcm8210md_u_hue_fields,                 ARRAY_SIZE(tcm8210md_u_hue_fields) },
    { "V_GAIN",             TCM8210MD_V_GAIN,               tcm8210md_v_gain_fields,                ARRAY_SIZE(tcm8210md_v_gain_fields) },
    { "U_GAIN",             TCM8210MD_U_GAIN,               tcm8210md_u_gain_fields,                ARRAY_SIZE(tcm8210md_u_gain_fields) },
    { "UV_CORING",          TCM8210MD_UV_CORING,            tcm8210md_uv_coring_fields,             ARRAY_SIZE(tcm8210md_uv_coring_fields) },
    { "SATURATION",         TCM8210MD_SATURATION,           tcm8210md_saturation_fields,            ARRAY_SIZE(tcm8210md_saturation_fields) },
    { "LUMA_MODE",          TCM8210MD_LUMA_MODE,            tcm8210md_luma_mode_fields,             ARRAY_SIZE(tcm8210md_luma_mode_fields) },
    { "LENS_SHADING",       TCM8210MD_LENS_SHADING,         tcm8210md_lens_shading_fields,          ARRAY_SIZE(tcm8210md_lens_shading_fields) },
    { "GAIN_LIMIT",         TCM8210MD_GAIN_LIMIT,           tcm8210md_gain_limit_fields,            ARRAY_SIZE(tcm8210md_gain_limit_fields) },
    { "BANDING_50HZ",       TCM8210MD_BANDING_50HZ,         tcm8210md_banding_50hz_fields,          ARRAY_SIZE(tcm8210md_banding_50hz_fields) },
    { "BANDING_60HZ",       TCM8210MD_BANDING_60HZ,         tcm8210md_banding_60hz_fields,          ARRAY_SIZE(tcm8210md_banding_60hz_fields) },
    { "SYNC_CODE",          TCM8210MD_SYNC_CODE,            tcm8210md_sync_code_fields,             ARRAY_SIZE(tcm8210md_sync_code_fields) },
    { "POWER",              TCM8210MD_POWER,                tcm8210md_power_fields,                 ARRAY_SIZE(tcm8210md_power_fields) },
    { "H_NUM",              TCM8210MD_H_NUM,                tcm8210md_h_num_fields,                 ARRAY_SIZE(tcm8210md_h_num_fields) },
    { "HPPH",               TCM8210MD_HPPH,                 tcm8210md_hpph_fields,                  ARRAY_SIZE(tcm8210md_hpph_fields) },
    { "HPPH_VRRPH",         TCM8210MD_HPPH_VRRPH,           tcm8210md_hpph_vrrph_fields,            ARRAY_SIZE(tcm8210md_hpph_vrrph_fields) },
    { "HDSPPH",             TCM8210MD_HDSPPH,               tcm8210md_hdspph_fields,                ARRAY_SIZE(tcm8210md_hdspph_fields) },
    { "HDSPPH_VDSPPH",      TCM8210MD_HDSPPH_VDSPPH,        tcm8210md_hdspph_vdspph_fields,         ARRAY_SIZE(tcm8210md_hdspph_vdspph_fields) },
    { "HAPRPH",             TCM8210MD_HAPRPH,               tcm8210md_haprph_fields,                ARRAY_SIZE(tcm8210md_haprph_fields) },
    { "HAPRPH_HIGH",        TCM8210MD_HAPRPH_HIGH,          tcm8210md_haprph_high_fields,           ARRAY_SIZE(tcm8210md_haprph_high_fields) },
    { "HOUTPH",             TCM8210MD_HOUTPH,               tcm8210md_houtph_fields,                ARRAY_SIZE(tcm8210md_houtph_fields) },
    { "HOUTPH_VOUTPH",      TCM8210MD_HOUTPH_VOUTPH,        tcm8210md_houtph_voutph_fields,         ARRAY_SIZE(tcm8210md_houtph_voutph_fields) },
    { "FLASH_STROBE",       TCM8210MD_FLASH_STROBE,         tcm8210md_flash_strobe_fields,          ARRAY_SIZE(tcm8210md_flash_strobe_fields) },
    { "FLASH_STROBE_WIDTH", TCM8210MD_FLASH_STROBE_WIDTH,   tcm8210md_flash_strobe_width_fields,    ARRAY_SIZE(tcm8210md_flash_strobe_width_fields) },
    { "SCMD_HIGH",          TCM8210MD_SCMD_HIGH,            tcm8210md_scmd_high_fields,             ARRAY_SIZE(tcm8210md_scmd_high_fields) },
    { "SCMD_MID",           TCM8210MD_SCMD_MID,             tcm8210md_scmd_mid_fields,              ARRAY_SIZE(tcm8210md_scmd_mid_fields) },
    { "SCMD_LOW",           TCM8210MD_SCMD_LOW,             tcm8210md_scmd_low_fields,              ARRAY_SIZE(tcm8210md_scmd_low_fields) },
    { "TEST_2E",            TCM8210MD_TEST_2E,              tcm8210md_test_2e_fields,               ARRAY_SIZE(tcm8210md_test_2e_fields) },
    { "TEST_2F",            TCM8210MD_TEST_2F,              tcm8210md_test_2f_fields,               ARRAY_SIZE(tcm8210md_test_2f_fields) },
    { "TEST_30",            TCM8210MD_TEST_30,              tcm8210md_test_30_fields,               ARRAY_SIZE(tcm8210md_test_30_fields) },
    { "TEST_31",            TCM8210MD_TEST_31,              tcm8210md_test_31_fields,               ARRAY_SIZE(tcm8210md_test_31_fields) },
    { "SHUTTER_OUT_HIGH",   TCM8210MD_SHUTTER_OUT_HIGH,     tcm8210md_shutter_out_high_fields,      ARRAY_SIZE(tcm8210md_shutter_out_high_fields) },
    { "SHUTTER_OUT_LOW",    TCM8210MD_SHUTTER_OUT_LOW,      tcm8210md_shutter_out_low_fields,       ARRAY_SIZE(tcm8210md_shutter_out_low_fields) },
    { "GAIN_OUT",           TCM8210MD_GAIN_OUT,             tcm8210md_gain_out_fields,              ARRAY_SIZE(tcm8210md_gain_out_fields) },
    { "DIGITAL_GAIN_OUT",   TCM8210MD_DIGITAL_GAIN_OUT,     tcm8210md_digital_gain_out_fields,      ARRAY_SIZE(tcm8210md_digital_gain_out_fields) },
    { "ALC_DATA",           TCM8210MD_ALC_DATA,             tcm8210md_alc_data_fields,              ARRAY_SIZE(tcm8210md_alc_data_fields) },
    { "AWB_RY_DATA",        TCM8210MD_AWB_RY_DATA,          tcm8210md_awb_ry_data_fields,           ARRAY_SIZE(tcm8210md_awb_ry_data_fields) },
    { "AWB_BY_DATA",        TCM8210MD_AWB_BY_DATA,          tcm8210md_awb_by_data_fields,           ARRAY_SIZE(tcm8210md_awb_by_data_fields) },
    { "FLICKERLESS",        TCM8210MD_FLICKERLESS,          tcm8210md_flickerless_fields,           ARRAY_SIZE(tcm8210md_flickerless_fields) },
    { "FLICKER_DETECT",     TCM8210MD_FLICKER_DETECT,       tcm8210md_flicker_detect_fields,        ARRAY_SIZE(tcm8210md_flicker_detect_fields) },
    { "DIGITAL_GAIN",       TCM8210MD_DIGITAL_GAIN,         tcm8210md_digital_gain_fields,          ARRAY_SIZE(tcm8210md_digital_gain_fields) },
    { "ALC_REJECT_LEVEL",   TCM8210MD_ALC_REJECT_LEVEL,     tcm8210md_alc_reject_level_fields,      ARRAY_SIZE(tcm8210md_alc_reject_level_fields) },
    { "ALC_SPEED",          TCM8210MD_ALC_SPEED,            tcm8210md_alc_speed_fields,             ARRAY_SIZE(tcm8210md_alc_speed_fields) },
    { "SHUTTER_LIMIT",      TCM8210MD_SHUTTER_LIMIT,        tcm8210md_shutter_limit_fields,         ARRAY_SIZE(tcm8210md_shutter_limit_fields) },
    { "GAIN_MIN",           TCM8210MD_GAIN_MIN,             tcm8210md_gain_min_fields,              ARRAY_SIZE(tcm8210md_gain_min_fields) },
    { "MATRIX_POLARITY",    TCM8210MD_MATRIX_POLARITY,      tcm8210md_matrix_polarity_fields,       ARRAY_SIZE(tcm8210md_matrix_polarity_fields) },
    { "JAM",                TCM8210MD_JAM,                  tcm8210md_jam_fields,                   ARRAY_SIZE(tcm8210md_jam_fields) },
    { "PRE_GAIN_GR",        TCM8210MD_PRE_GAIN_GR,          tcm8210md_pre_gain_gr_fields,           ARRAY_SIZE(tcm8210md_pre_gain_gr_fields) },
    { "PRE_GAIN_GB",        TCM8210MD_PRE_GAIN_GB,          tcm8210md_pre_gain_gb_fields,           ARRAY_SIZE(tcm8210md_pre_gain_gb_fields) },
    { "PRE_GAIN_R",         TCM8210MD_PRE_GAIN_R,           tcm8210md_pre_gain_r_fields,            ARRAY_SIZE(tcm8210md_pre_gain_r_fields) },
    { "PRE_GAIN_B",         TCM8210MD_PRE_GAIN_B,           tcm8210md_pre_gain_b_fields,            ARRAY_SIZE(tcm8210md_pre_gain_b_fields) },
    { "UNK46",              TCM8210MD_UNK46,                NULL,                                   0 },
    { "MASK_BR",            TCM8210MD_MASK_BR,              tcm8210md_mask_br_fields,               ARRAY_SIZE(tcm8210md_mask_br_fields) },
    { "MASK_GR",            TCM8210MD_MASK_GR,              tcm8210md_mask_gr_fields,               ARRAY_SIZE(tcm8210md_mask_gr_fields) },
    { "MASK_RB",            TCM8210MD_MASK_RB,              tcm8210md_mask_rb_fields,               ARRAY_SIZE(tcm8210md_mask_rb_fields) },
    { "MASK_GB",            TCM8210MD_MASK_GB,              tcm8210md_mask_gb_fields,               ARRAY_SIZE(tcm8210md_mask_gb_fields) },
    { "MASK_RG",            TCM8210MD_MASK_RG,              tcm8210md_mask_rg_fields,               ARRAY_SIZE(tcm8210md_mask_rg_fields) },
    { "MASK_BG",            TCM8210MD_MASK_BG,              tcm8210md_mask_bg_fields,               ARRAY_SIZE(tcm8210md_mask_bg_fields) },
    { "DETAIL_CORE_LEVEL",  TCM8210MD_DETAIL_CORE_LEVEL,    tcm8210md_detail_core_level_fields,     ARRAY_SIZE(tcm8210md_detail_core_level_fields) },
    { "DETAIL_GAIN",        TCM8210MD_DETAIL_GAIN,          tcm8210md_detail_gain_fields,           ARRAY_SIZE(tcm8210md_detail_gain_fields) },
    { "DETAIL_LIMIT",       TCM8210MD_DETAIL_LIMIT,         tcm8210md_detail_limit_fields,          ARRAY_SIZE(tcm8210md_detail_limit_fields) },
    { "Y_CUT_LOW",          TCM8210MD_Y_CUT_LOW,            tcm8210md_y_cut_low_fields,             ARRAY_SIZE(tcm8210md_y_cut_low_fields) },
    { "Y_CUT_HIGH",         TCM8210MD_Y_CUT_HIGH,           tcm8210md_y_cut_high_fields,            ARRAY_SIZE(tcm8210md_y_cut_high_fields) },
    { "UV_SKNC",            TCM8210MD_UV_SKNC,              tcm8210md_uv_sknc_fields,               ARRAY_SIZE(tcm8210md_uv_sknc_fields) },
    { "UV_LJ",              TCM8210MD_UV_LJ,                tcm8210md_uv_lj_fields,                 ARRAY_SIZE(tcm8210md_uv_lj_fields) },
    { "AWB_GAIN_MIN",       TCM8210MD_AWB_GAIN_MIN,         tcm8210md_awb_gain_min_fields,          ARRAY_SIZE(tcm8210md_awb_gain_min_fields) },
    { "AWB_GAIN_MAX",       TCM8210MD_AWB_GAIN_MAX,         tcm8210md_awb_gain_max_fields,          ARRAY_SIZE(tcm8210md_awb_gain_max_fields) },
    { "AWB_MODE",           TCM8210MD_AWB_MODE,             tcm8210md_awb_mode_fields,              ARRAY_SIZE(tcm8210md_awb_mode_fields) },
    { "AWB_DIV",            TCM8210MD_AWB_DIV,              tcm8210md_awb_div_fields,               ARRAY_SIZE(tcm8210md_awb_div_fields) },
    { "AWB_AREA",           TCM8210MD_AWB_AREA,             tcm8210md_awb_area_fields,              ARRAY_SIZE(tcm8210md_awb_area_fields) },
    { "BLEMISH",            TCM8210MD_BLEMISH,              tcm8210md_blemish_fields,               ARRAY_SIZE(tcm8210md_blemish_fields) },
    { "BLEMISH_DLV",        TCM8210MD_BLEMISH_DLV,          tcm8210md_blemish_dlv_fields,           ARRAY_SIZE(tcm8210md_blemish_dlv_fields) },
    { "BLEMISH_C1LV",       TCM8210MD_BLEMISH_C1LV,         tcm8210md_blemish_c1lv_fields,          ARRAY_SIZE(tcm8210md_blemish_c1lv_fields) },
    { "BLEMISH_C2LV",       TCM8210MD_BLEMISH_C2LV,         tcm8210md_blemish_c2lv_fields,          ARRAY_SIZE(tcm8210md_blemish_c2lv_fields) },
    { "BLEMISH_C3LV",       TCM8210MD_BLEMISH_C3LV,         tcm8210md_blemish_c3lv_fields,          ARRAY_SIZE(tcm8210md_blemish_c3lv_fields) },
    { "BLEMISH_C4LV",       TCM8210MD_BLEMISH_C4LV,         tcm8210md_blemish_c4lv_fields,          ARRAY_SIZE(tcm8210md_blemish_c4lv_fields) },
    { "BLEMISH_C5LV",       TCM8210MD_BLEMISH_C5LV,         tcm8210md_blemish_c5lv_fields,          ARRAY_SIZE(tcm8210md_blemish_c5lv_fields) },
};

const DebugRegs tcm8210md_debug_regs = {
    .regs = tcm8210md_regs,
    .count = ARRAY_SIZE(tcm8210md_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
