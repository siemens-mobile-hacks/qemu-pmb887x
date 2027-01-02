#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue mt9m111_chip_version_fields_version_values[] = {
    { "MT9M111",    MT9M111_CHIP_VERSION_VERSION_MT9M111 },
};

static const DebugRegField mt9m111_chip_version_fields[] = {
    { "VERSION",    MT9M111_CHIP_VERSION_VERSION,   MT9M111_CHIP_VERSION_VERSION_SHIFT, mt9m111_chip_version_fields_version_values, ARRAY_SIZE(mt9m111_chip_version_fields_version_values) },
};

static const DebugRegField mt9m111_row_speed_fields[] = {
    { "PIXEL_CLK_PERIOD",   MT9M111_ROW_SPEED_PIXEL_CLK_PERIOD, MT9M111_ROW_SPEED_PIXEL_CLK_PERIOD_SHIFT,   NULL,   0 },
    { "PIXEL_CLK_DELAY",    MT9M111_ROW_SPEED_PIXEL_CLK_DELAY,  MT9M111_ROW_SPEED_PIXEL_CLK_DELAY_SHIFT,    NULL,   0 },
    { "PIXEL_CLK_INVERT",   MT9M111_ROW_SPEED_PIXEL_CLK_INVERT, MT9M111_ROW_SPEED_PIXEL_CLK_INVERT_SHIFT,   NULL,   0 },
};

static const DebugRegField mt9m111_reset_fields[] = {
    { "RESET_MODE",         MT9M111_RESET_RESET_MODE,           MT9M111_RESET_RESET_MODE_SHIFT,         NULL,   0 },
    { "RESTART_FRAME",      MT9M111_RESET_RESTART_FRAME,        MT9M111_RESET_RESTART_FRAME_SHIFT,      NULL,   0 },
    { "ANALOG_STANDBY",     MT9M111_RESET_ANALOG_STANDBY,       MT9M111_RESET_ANALOG_STANDBY_SHIFT,     NULL,   0 },
    { "CHIP_ENABLE",        MT9M111_RESET_CHIP_ENABLE,          MT9M111_RESET_CHIP_ENABLE_SHIFT,        NULL,   0 },
    { "OUTPUT_DISABLE",     MT9M111_RESET_OUTPUT_DISABLE,       MT9M111_RESET_OUTPUT_DISABLE_SHIFT,     NULL,   0 },
    { "RESET_SOC",          MT9M111_RESET_RESET_SOC,            MT9M111_RESET_RESET_SOC_SHIFT,          NULL,   0 },
    { "SHOW_BAD_FRAMES",    MT9M111_RESET_SHOW_BAD_FRAMES,      MT9M111_RESET_SHOW_BAD_FRAMES_SHIFT,    NULL,   0 },
    { "RESTART_BAD_FRAME",  MT9M111_RESET_RESTART_BAD_FRAME,    MT9M111_RESET_RESTART_BAD_FRAME_SHIFT,  NULL,   0 },
    { "SYNC_CHANGES",       MT9M111_RESET_SYNC_CHANGES,         MT9M111_RESET_SYNC_CHANGES_SHIFT,       NULL,   0 },
};

static const DebugRegField mt9m111_read_mode_b_fields[] = {
    { "MIRROR_ROWS",            MT9M111_READ_MODE_B_MIRROR_ROWS,            MT9M111_READ_MODE_B_MIRROR_ROWS_SHIFT,              NULL,   0 },
    { "MIRROR_COLS",            MT9M111_READ_MODE_B_MIRROR_COLS,            MT9M111_READ_MODE_B_MIRROR_COLS_SHIFT,              NULL,   0 },
    { "ROW_SKIP_2X",            MT9M111_READ_MODE_B_ROW_SKIP_2X,            MT9M111_READ_MODE_B_ROW_SKIP_2X_SHIFT,              NULL,   0 },
    { "COL_SKIP_2X",            MT9M111_READ_MODE_B_COL_SKIP_2X,            MT9M111_READ_MODE_B_COL_SKIP_2X_SHIFT,              NULL,   0 },
    { "ROW_SKIP_4X",            MT9M111_READ_MODE_B_ROW_SKIP_4X,            MT9M111_READ_MODE_B_ROW_SKIP_4X_SHIFT,              NULL,   0 },
    { "COL_SKIP_4X",            MT9M111_READ_MODE_B_COL_SKIP_4X,            MT9M111_READ_MODE_B_COL_SKIP_4X_SHIFT,              NULL,   0 },
    { "OVER_SIZED",             MT9M111_READ_MODE_B_OVER_SIZED,             MT9M111_READ_MODE_B_OVER_SIZED_SHIFT,               NULL,   0 },
    { "SHOW_BORDER",            MT9M111_READ_MODE_B_SHOW_BORDER,            MT9M111_READ_MODE_B_SHOW_BORDER_SHIFT,              NULL,   0 },
    { "LOW_POWER_RD",           MT9M111_READ_MODE_B_LOW_POWER_RD,           MT9M111_READ_MODE_B_LOW_POWER_RD_SHIFT,             NULL,   0 },
    { "CONTINUOUS_LINE_VALID",  MT9M111_READ_MODE_B_CONTINUOUS_LINE_VALID,  MT9M111_READ_MODE_B_CONTINUOUS_LINE_VALID_SHIFT,    NULL,   0 },
    { "XOR_LINE_VALID",         MT9M111_READ_MODE_B_XOR_LINE_VALID,         MT9M111_READ_MODE_B_XOR_LINE_VALID_SHIFT,           NULL,   0 },
};

static const DebugRegField mt9m111_read_mode_a_fields[] = {
    { "ROW_SKIP_2X",    MT9M111_READ_MODE_A_ROW_SKIP_2X,    MT9M111_READ_MODE_A_ROW_SKIP_2X_SHIFT,  NULL,   0 },
    { "COL_SKIP_2X",    MT9M111_READ_MODE_A_COL_SKIP_2X,    MT9M111_READ_MODE_A_COL_SKIP_2X_SHIFT,  NULL,   0 },
    { "LOW_POWER_RD",   MT9M111_READ_MODE_A_LOW_POWER_RD,   MT9M111_READ_MODE_A_LOW_POWER_RD_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_flash_control_fields[] = {
    { "XENON_COUNT",    MT9M111_FLASH_CONTROL_XENON_COUNT,  MT9M111_FLASH_CONTROL_XENON_COUNT_SHIFT,    NULL,   0 },
    { "LED_FLASH",      MT9M111_FLASH_CONTROL_LED_FLASH,    MT9M111_FLASH_CONTROL_LED_FLASH_SHIFT,      NULL,   0 },
    { "EVERY_FRAME",    MT9M111_FLASH_CONTROL_EVERY_FRAME,  MT9M111_FLASH_CONTROL_EVERY_FRAME_SHIFT,    NULL,   0 },
    { "END_OF_RESET",   MT9M111_FLASH_CONTROL_END_OF_RESET, MT9M111_FLASH_CONTROL_END_OF_RESET_SHIFT,   NULL,   0 },
    { "FRAME_DELAY",    MT9M111_FLASH_CONTROL_FRAME_DELAY,  MT9M111_FLASH_CONTROL_FRAME_DELAY_SHIFT,    NULL,   0 },
    { "XENON_FLASH",    MT9M111_FLASH_CONTROL_XENON_FLASH,  MT9M111_FLASH_CONTROL_XENON_FLASH_SHIFT,    NULL,   0 },
    { "STROBE",         MT9M111_FLASH_CONTROL_STROBE,       MT9M111_FLASH_CONTROL_STROBE_SHIFT,         NULL,   0 },
};

static const DebugRegField mt9m111_green1_gain_fields[] = {
    { "INITIAL",    MT9M111_GREEN1_GAIN_INITIAL,    MT9M111_GREEN1_GAIN_INITIAL_SHIFT,  NULL,   0 },
    { "ANALOG",     MT9M111_GREEN1_GAIN_ANALOG,     MT9M111_GREEN1_GAIN_ANALOG_SHIFT,   NULL,   0 },
    { "DIGITAL",    MT9M111_GREEN1_GAIN_DIGITAL,    MT9M111_GREEN1_GAIN_DIGITAL_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_blue_gain_fields[] = {
    { "INITIAL",    MT9M111_BLUE_GAIN_INITIAL,  MT9M111_BLUE_GAIN_INITIAL_SHIFT,    NULL,   0 },
    { "ANALOG",     MT9M111_BLUE_GAIN_ANALOG,   MT9M111_BLUE_GAIN_ANALOG_SHIFT,     NULL,   0 },
    { "DIGITAL",    MT9M111_BLUE_GAIN_DIGITAL,  MT9M111_BLUE_GAIN_DIGITAL_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_red_gain_fields[] = {
    { "INITIAL",    MT9M111_RED_GAIN_INITIAL,   MT9M111_RED_GAIN_INITIAL_SHIFT, NULL,   0 },
    { "ANALOG",     MT9M111_RED_GAIN_ANALOG,    MT9M111_RED_GAIN_ANALOG_SHIFT,  NULL,   0 },
    { "DIGITAL",    MT9M111_RED_GAIN_DIGITAL,   MT9M111_RED_GAIN_DIGITAL_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_green2_gain_fields[] = {
    { "INITIAL",    MT9M111_GREEN2_GAIN_INITIAL,    MT9M111_GREEN2_GAIN_INITIAL_SHIFT,  NULL,   0 },
    { "ANALOG",     MT9M111_GREEN2_GAIN_ANALOG,     MT9M111_GREEN2_GAIN_ANALOG_SHIFT,   NULL,   0 },
    { "DIGITAL",    MT9M111_GREEN2_GAIN_DIGITAL,    MT9M111_GREEN2_GAIN_DIGITAL_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_context_control_fields[] = {
    { "HBLANK_SEL_B",   MT9M111_CONTEXT_CONTROL_HBLANK_SEL_B,   MT9M111_CONTEXT_CONTROL_HBLANK_SEL_B_SHIFT, NULL,   0 },
    { "VBLANK_SEL_B",   MT9M111_CONTEXT_CONTROL_VBLANK_SEL_B,   MT9M111_CONTEXT_CONTROL_VBLANK_SEL_B_SHIFT, NULL,   0 },
    { "LED_FLASH_EN",   MT9M111_CONTEXT_CONTROL_LED_FLASH_EN,   MT9M111_CONTEXT_CONTROL_LED_FLASH_EN_SHIFT, NULL,   0 },
    { "READ_MODE_B",    MT9M111_CONTEXT_CONTROL_READ_MODE_B,    MT9M111_CONTEXT_CONTROL_READ_MODE_B_SHIFT,  NULL,   0 },
    { "XENON_EN",       MT9M111_CONTEXT_CONTROL_XENON_EN,       MT9M111_CONTEXT_CONTROL_XENON_EN_SHIFT,     NULL,   0 },
    { "RESTART",        MT9M111_CONTEXT_CONTROL_RESTART,        MT9M111_CONTEXT_CONTROL_RESTART_SHIFT,      NULL,   0 },
};

static const DebugRegValue mt9m111_page_map_fields_page_values[] = {
    { "SENSOR",         MT9M111_PAGE_MAP_PAGE_SENSOR },
    { "COLORPIPE",      MT9M111_PAGE_MAP_PAGE_COLORPIPE },
    { "CAMERA_CONTROL", MT9M111_PAGE_MAP_PAGE_CAMERA_CONTROL },
};

static const DebugRegField mt9m111_page_map_fields[] = {
    { "PAGE",   MT9M111_PAGE_MAP_PAGE,  MT9M111_PAGE_MAP_PAGE_SHIFT,    mt9m111_page_map_fields_page_values,    ARRAY_SIZE(mt9m111_page_map_fields_page_values) },
};

static const DebugRegField mt9m111_aperture_corr_fields[] = {
    { "SHARPENING",     MT9M111_APERTURE_CORR_SHARPENING,       MT9M111_APERTURE_CORR_SHARPENING_SHIFT,     NULL,   0 },
    { "AUTO_REDUCTION", MT9M111_APERTURE_CORR_AUTO_REDUCTION,   MT9M111_APERTURE_CORR_AUTO_REDUCTION_SHIFT, NULL,   0 },
};

static const DebugRegValue mt9m111_oper_mode_ctrl_fields_backlight_values[] = {
    { "LARGE",      MT9M111_OPER_MODE_CTRL_BACKLIGHT_LARGE },
    { "SMALL",      MT9M111_OPER_MODE_CTRL_BACKLIGHT_SMALL },
    { "WEIGHTED",   MT9M111_OPER_MODE_CTRL_BACKLIGHT_WEIGHTED },
};

static const DebugRegField mt9m111_oper_mode_ctrl_fields[] = {
    { "AUTOWHITEBAL_EN",    MT9M111_OPER_MODE_CTRL_AUTOWHITEBAL_EN,     MT9M111_OPER_MODE_CTRL_AUTOWHITEBAL_EN_SHIFT,       NULL,                                           0 },
    { "BACKLIGHT",          MT9M111_OPER_MODE_CTRL_BACKLIGHT,           MT9M111_OPER_MODE_CTRL_BACKLIGHT_SHIFT,             mt9m111_oper_mode_ctrl_fields_backlight_values, ARRAY_SIZE(mt9m111_oper_mode_ctrl_fields_backlight_values) },
    { "COLOR_CORR_BYPASS",  MT9M111_OPER_MODE_CTRL_COLOR_CORR_BYPASS,   MT9M111_OPER_MODE_CTRL_COLOR_CORR_BYPASS_SHIFT,     NULL,                                           0 },
    { "FLICKER_DETECT_EN",  MT9M111_OPER_MODE_CTRL_FLICKER_DETECT_EN,   MT9M111_OPER_MODE_CTRL_FLICKER_DETECT_EN_SHIFT,     NULL,                                           0 },
    { "LENS_CORR_EN",       MT9M111_OPER_MODE_CTRL_LENS_CORR_EN,        MT9M111_OPER_MODE_CTRL_LENS_CORR_EN_SHIFT,          NULL,                                           0 },
    { "COLOR_MATRIX_LOAD",  MT9M111_OPER_MODE_CTRL_COLOR_MATRIX_LOAD,   MT9M111_OPER_MODE_CTRL_COLOR_MATRIX_LOAD_SHIFT,     NULL,                                           0 },
    { "APERTURE_CLIP",      MT9M111_OPER_MODE_CTRL_APERTURE_CLIP,       MT9M111_OPER_MODE_CTRL_APERTURE_CLIP_SHIFT,         NULL,                                           0 },
    { "DEFECT_CORR_EN",     MT9M111_OPER_MODE_CTRL_DEFECT_CORR_EN,      MT9M111_OPER_MODE_CTRL_DEFECT_CORR_EN_SHIFT,        NULL,                                           0 },
    { "AUTOEXPO_EN",        MT9M111_OPER_MODE_CTRL_AUTOEXPO_EN,         MT9M111_OPER_MODE_CTRL_AUTOEXPO_EN_SHIFT,           NULL,                                           0 },
    { "MANUAL_WHITEBAL_EN", MT9M111_OPER_MODE_CTRL_MANUAL_WHITEBAL_EN,  MT9M111_OPER_MODE_CTRL_MANUAL_WHITEBAL_EN_SHIFT,    NULL,                                           0 },
};

static const DebugRegField mt9m111_output_format_ctrl_fields[] = {
    { "BAYER_COL_SHIFT",    MT9M111_OUTPUT_FORMAT_CTRL_BAYER_COL_SHIFT,     MT9M111_OUTPUT_FORMAT_CTRL_BAYER_COL_SHIFT_SHIFT,   NULL,   0 },
    { "BAYER_ROW_SHIFT",    MT9M111_OUTPUT_FORMAT_CTRL_BAYER_ROW_SHIFT,     MT9M111_OUTPUT_FORMAT_CTRL_BAYER_ROW_SHIFT_SHIFT,   NULL,   0 },
    { "CR_DISABLE",         MT9M111_OUTPUT_FORMAT_CTRL_CR_DISABLE,          MT9M111_OUTPUT_FORMAT_CTRL_CR_DISABLE_SHIFT,        NULL,   0 },
    { "Y_DISABLE",          MT9M111_OUTPUT_FORMAT_CTRL_Y_DISABLE,           MT9M111_OUTPUT_FORMAT_CTRL_Y_DISABLE_SHIFT,         NULL,   0 },
    { "CB_DISABLE",         MT9M111_OUTPUT_FORMAT_CTRL_CB_DISABLE,          MT9M111_OUTPUT_FORMAT_CTRL_CB_DISABLE_SHIFT,        NULL,   0 },
    { "MONOCHROME",         MT9M111_OUTPUT_FORMAT_CTRL_MONOCHROME,          MT9M111_OUTPUT_FORMAT_CTRL_MONOCHROME_SHIFT,        NULL,   0 },
    { "BT656_PROTECTION",   MT9M111_OUTPUT_FORMAT_CTRL_BT656_PROTECTION,    MT9M111_OUTPUT_FORMAT_CTRL_BT656_PROTECTION_SHIFT,  NULL,   0 },
    { "FLIP_BAYER_ROW",     MT9M111_OUTPUT_FORMAT_CTRL_FLIP_BAYER_ROW,      MT9M111_OUTPUT_FORMAT_CTRL_FLIP_BAYER_ROW_SHIFT,    NULL,   0 },
    { "FLIP_BAYER_COL",     MT9M111_OUTPUT_FORMAT_CTRL_FLIP_BAYER_COL,      MT9M111_OUTPUT_FORMAT_CTRL_FLIP_BAYER_COL_SHIFT,    NULL,   0 },
};

static const DebugRegValue mt9m111_color_saturation_fields_attenuation_values[] = {
    { "SAT_100",    MT9M111_COLOR_SATURATION_ATTENUATION_SAT_100 },
    { "SAT_75",     MT9M111_COLOR_SATURATION_ATTENUATION_SAT_75 },
    { "SAT_50",     MT9M111_COLOR_SATURATION_ATTENUATION_SAT_50 },
    { "SAT_37",     MT9M111_COLOR_SATURATION_ATTENUATION_SAT_37 },
    { "SAT_25",     MT9M111_COLOR_SATURATION_ATTENUATION_SAT_25 },
    { "SAT_150",    MT9M111_COLOR_SATURATION_ATTENUATION_SAT_150 },
    { "MONOCHROME", MT9M111_COLOR_SATURATION_ATTENUATION_MONOCHROME },
};

static const DebugRegField mt9m111_color_saturation_fields[] = {
    { "HIGH_LUMA",      MT9M111_COLOR_SATURATION_HIGH_LUMA,     MT9M111_COLOR_SATURATION_HIGH_LUMA_SHIFT,   NULL,                                               0 },
    { "ATTENUATION",    MT9M111_COLOR_SATURATION_ATTENUATION,   MT9M111_COLOR_SATURATION_ATTENUATION_SHIFT, mt9m111_color_saturation_fields_attenuation_values, ARRAY_SIZE(mt9m111_color_saturation_fields_attenuation_values) },
};

static const DebugRegField mt9m111_luma_offset_fields[] = {
    { "RGB",    MT9M111_LUMA_OFFSET_RGB,    MT9M111_LUMA_OFFSET_RGB_SHIFT,  NULL,   0 },
    { "Y",      MT9M111_LUMA_OFFSET_Y,      MT9M111_LUMA_OFFSET_Y_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_luma_clip_fields[] = {
    { "MIN",    MT9M111_LUMA_CLIP_MIN,  MT9M111_LUMA_CLIP_MIN_SHIFT,    NULL,   0 },
    { "MAX",    MT9M111_LUMA_CLIP_MAX,  MT9M111_LUMA_CLIP_MAX_SHIFT,    NULL,   0 },
};

static const DebugRegValue mt9m111_output_format_ctrl2_a_fields_tst_ramp_values[] = {
    { "OFF",    MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_OFF },
    { "COL",    MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_COL },
    { "ROW",    MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_ROW },
    { "FRAME",  MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_FRAME },
};

static const DebugRegValue mt9m111_output_format_ctrl2_a_fields_rgb_format_values[] = {
    { "RGB565",     MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB565 },
    { "RGB555",     MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB555 },
    { "RGB444X",    MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_RGB444X },
    { "XRGB444",    MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_XRGB444 },
};

static const DebugRegField mt9m111_output_format_ctrl2_a_fields[] = {
    { "SWAP_CB_CR",         MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_CB_CR,       MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_CB_CR_SHIFT,         NULL,                                                   0 },
    { "SWAP_C_Y",           MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_C_Y,         MT9M111_OUTPUT_FORMAT_CTRL2_A_SWAP_C_Y_SHIFT,           NULL,                                                   0 },
    { "AVG_CHROMA",         MT9M111_OUTPUT_FORMAT_CTRL2_A_AVG_CHROMA,       MT9M111_OUTPUT_FORMAT_CTRL2_A_AVG_CHROMA_SHIFT,         NULL,                                                   0 },
    { "SHIFT_3_UP",         MT9M111_OUTPUT_FORMAT_CTRL2_A_SHIFT_3_UP,       MT9M111_OUTPUT_FORMAT_CTRL2_A_SHIFT_3_UP_SHIFT,         NULL,                                                   0 },
    { "TST_RAMP",           MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP,         MT9M111_OUTPUT_FORMAT_CTRL2_A_TST_RAMP_SHIFT,           mt9m111_output_format_ctrl2_a_fields_tst_ramp_values,   ARRAY_SIZE(mt9m111_output_format_ctrl2_a_fields_tst_ramp_values) },
    { "RGB_FORMAT",         MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT,       MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_FORMAT_SHIFT,         mt9m111_output_format_ctrl2_a_fields_rgb_format_values, ARRAY_SIZE(mt9m111_output_format_ctrl2_a_fields_rgb_format_values) },
    { "RGB",                MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB,              MT9M111_OUTPUT_FORMAT_CTRL2_A_RGB_SHIFT,                NULL,                                                   0 },
    { "INV_PIX_CLOCK",      MT9M111_OUTPUT_FORMAT_CTRL2_A_INV_PIX_CLOCK,    MT9M111_OUTPUT_FORMAT_CTRL2_A_INV_PIX_CLOCK_SHIFT,      NULL,                                                   0 },
    { "BYPASS_IFP",         MT9M111_OUTPUT_FORMAT_CTRL2_A_BYPASS_IFP,       MT9M111_OUTPUT_FORMAT_CTRL2_A_BYPASS_IFP_SHIFT,         NULL,                                                   0 },
    { "BT656_CODES",        MT9M111_OUTPUT_FORMAT_CTRL2_A_BT656_CODES,      MT9M111_OUTPUT_FORMAT_CTRL2_A_BT656_CODES_SHIFT,        NULL,                                                   0 },
    { "PROCESSED_BAYER",    MT9M111_OUTPUT_FORMAT_CTRL2_A_PROCESSED_BAYER,  MT9M111_OUTPUT_FORMAT_CTRL2_A_PROCESSED_BAYER_SHIFT,    NULL,                                                   0 },
};

static const DebugRegValue mt9m111_tpg_ctrl_fields_tpg_sel_values[] = {
    { "OFF",        MT9M111_TPG_CTRL_TPG_SEL_OFF },
    { "COLOR_BARS", MT9M111_TPG_CTRL_TPG_SEL_COLOR_BARS },
};

static const DebugRegField mt9m111_tpg_ctrl_fields[] = {
    { "TPG_SEL",        MT9M111_TPG_CTRL_TPG_SEL,       MT9M111_TPG_CTRL_TPG_SEL_SHIFT,         mt9m111_tpg_ctrl_fields_tpg_sel_values, ARRAY_SIZE(mt9m111_tpg_ctrl_fields_tpg_sel_values) },
    { "UNITY_WB_GAIN",  MT9M111_TPG_CTRL_UNITY_WB_GAIN, MT9M111_TPG_CTRL_UNITY_WB_GAIN_SHIFT,   NULL,                                   0 },
};

static const DebugRegField mt9m111_defect_corr_a_fields[] = {
    { "CORR_2D_EN", MT9M111_DEFECT_CORR_A_CORR_2D_EN,   MT9M111_DEFECT_CORR_A_CORR_2D_EN_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_defect_corr_b_fields[] = {
    { "CORR_2D_EN", MT9M111_DEFECT_CORR_B_CORR_2D_EN,   MT9M111_DEFECT_CORR_B_CORR_2D_EN_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_line_counter_fields[] = {
    { "COUNT",  MT9M111_LINE_COUNTER_COUNT, MT9M111_LINE_COUNTER_COUNT_SHIFT,   NULL,   0 },
};

static const DebugRegValue mt9m111_output_format_ctrl2_b_fields_tst_ramp_values[] = {
    { "OFF",    MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP_OFF },
    { "COL",    MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP_COL },
    { "ROW",    MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP_ROW },
    { "FRAME",  MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP_FRAME },
};

static const DebugRegValue mt9m111_output_format_ctrl2_b_fields_rgb_format_values[] = {
    { "RGB565",     MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT_RGB565 },
    { "RGB555",     MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT_RGB555 },
    { "RGB444X",    MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT_RGB444X },
    { "XRGB444",    MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT_XRGB444 },
};

static const DebugRegField mt9m111_output_format_ctrl2_b_fields[] = {
    { "SWAP_CB_CR",         MT9M111_OUTPUT_FORMAT_CTRL2_B_SWAP_CB_CR,       MT9M111_OUTPUT_FORMAT_CTRL2_B_SWAP_CB_CR_SHIFT,         NULL,                                                   0 },
    { "SWAP_C_Y",           MT9M111_OUTPUT_FORMAT_CTRL2_B_SWAP_C_Y,         MT9M111_OUTPUT_FORMAT_CTRL2_B_SWAP_C_Y_SHIFT,           NULL,                                                   0 },
    { "AVG_CHROMA",         MT9M111_OUTPUT_FORMAT_CTRL2_B_AVG_CHROMA,       MT9M111_OUTPUT_FORMAT_CTRL2_B_AVG_CHROMA_SHIFT,         NULL,                                                   0 },
    { "SHIFT_3_UP",         MT9M111_OUTPUT_FORMAT_CTRL2_B_SHIFT_3_UP,       MT9M111_OUTPUT_FORMAT_CTRL2_B_SHIFT_3_UP_SHIFT,         NULL,                                                   0 },
    { "TST_RAMP",           MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP,         MT9M111_OUTPUT_FORMAT_CTRL2_B_TST_RAMP_SHIFT,           mt9m111_output_format_ctrl2_b_fields_tst_ramp_values,   ARRAY_SIZE(mt9m111_output_format_ctrl2_b_fields_tst_ramp_values) },
    { "RGB_FORMAT",         MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT,       MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_FORMAT_SHIFT,         mt9m111_output_format_ctrl2_b_fields_rgb_format_values, ARRAY_SIZE(mt9m111_output_format_ctrl2_b_fields_rgb_format_values) },
    { "RGB",                MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB,              MT9M111_OUTPUT_FORMAT_CTRL2_B_RGB_SHIFT,                NULL,                                                   0 },
    { "INV_PIX_CLOCK",      MT9M111_OUTPUT_FORMAT_CTRL2_B_INV_PIX_CLOCK,    MT9M111_OUTPUT_FORMAT_CTRL2_B_INV_PIX_CLOCK_SHIFT,      NULL,                                                   0 },
    { "BYPASS_IFP",         MT9M111_OUTPUT_FORMAT_CTRL2_B_BYPASS_IFP,       MT9M111_OUTPUT_FORMAT_CTRL2_B_BYPASS_IFP_SHIFT,         NULL,                                                   0 },
    { "BT656_CODES",        MT9M111_OUTPUT_FORMAT_CTRL2_B_BT656_CODES,      MT9M111_OUTPUT_FORMAT_CTRL2_B_BT656_CODES_SHIFT,        NULL,                                                   0 },
    { "PROCESSED_BAYER",    MT9M111_OUTPUT_FORMAT_CTRL2_B_PROCESSED_BAYER,  MT9M111_OUTPUT_FORMAT_CTRL2_B_PROCESSED_BAYER_SHIFT,    NULL,                                                   0 },
};

static const DebugRegField mt9m111_reducer_xpan_b_fields[] = {
    { "OFFSET",     MT9M111_REDUCER_XPAN_B_OFFSET,      MT9M111_REDUCER_XPAN_B_OFFSET_SHIFT,    NULL,   0 },
    { "CENTERED",   MT9M111_REDUCER_XPAN_B_CENTERED,    MT9M111_REDUCER_XPAN_B_CENTERED_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_ypan_b_fields[] = {
    { "OFFSET",     MT9M111_REDUCER_YPAN_B_OFFSET,      MT9M111_REDUCER_YPAN_B_OFFSET_SHIFT,    NULL,   0 },
    { "CENTERED",   MT9M111_REDUCER_YPAN_B_CENTERED,    MT9M111_REDUCER_YPAN_B_CENTERED_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_xpan_a_fields[] = {
    { "OFFSET",     MT9M111_REDUCER_XPAN_A_OFFSET,      MT9M111_REDUCER_XPAN_A_OFFSET_SHIFT,    NULL,   0 },
    { "CENTERED",   MT9M111_REDUCER_XPAN_A_CENTERED,    MT9M111_REDUCER_XPAN_A_CENTERED_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_ypan_a_fields[] = {
    { "OFFSET",     MT9M111_REDUCER_YPAN_A_OFFSET,      MT9M111_REDUCER_YPAN_A_OFFSET_SHIFT,    NULL,   0 },
    { "CENTERED",   MT9M111_REDUCER_YPAN_A_CENTERED,    MT9M111_REDUCER_YPAN_A_CENTERED_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_xzoom_current_fields[] = {
    { "VALUE",  MT9M111_REDUCER_XZOOM_CURRENT_VALUE,    MT9M111_REDUCER_XZOOM_CURRENT_VALUE_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_yzoom_current_fields[] = {
    { "VALUE",  MT9M111_REDUCER_YZOOM_CURRENT_VALUE,    MT9M111_REDUCER_YZOOM_CURRENT_VALUE_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_zoom_step_fields[] = {
    { "Y",  MT9M111_REDUCER_ZOOM_STEP_Y,    MT9M111_REDUCER_ZOOM_STEP_Y_SHIFT,  NULL,   0 },
    { "X",  MT9M111_REDUCER_ZOOM_STEP_X,    MT9M111_REDUCER_ZOOM_STEP_X_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_reducer_zoom_ctrl_fields[] = {
    { "AUTO_CLASSIC",   MT9M111_REDUCER_ZOOM_CTRL_AUTO_CLASSIC, MT9M111_REDUCER_ZOOM_CTRL_AUTO_CLASSIC_SHIFT,   NULL,   0 },
    { "ZOOM_IN",        MT9M111_REDUCER_ZOOM_CTRL_ZOOM_IN,      MT9M111_REDUCER_ZOOM_CTRL_ZOOM_IN_SHIFT,        NULL,   0 },
    { "ZOOM_OUT",       MT9M111_REDUCER_ZOOM_CTRL_ZOOM_OUT,     MT9M111_REDUCER_ZOOM_CTRL_ZOOM_OUT_SHIFT,       NULL,   0 },
};

static const DebugRegField mt9m111_clock_ctrl_fields[] = {
    { "SOC_STANDBY",        MT9M111_CLOCK_CTRL_SOC_STANDBY,         MT9M111_CLOCK_CTRL_SOC_STANDBY_SHIFT,       NULL,   0 },
    { "STANDBY_TRISTATE",   MT9M111_CLOCK_CTRL_STANDBY_TRISTATE,    MT9M111_CLOCK_CTRL_STANDBY_TRISTATE_SHIFT,  NULL,   0 },
};

static const DebugRegValue mt9m111_effects_mode_fields_effect_values[] = {
    { "NONE",       MT9M111_EFFECTS_MODE_EFFECT_NONE },
    { "MONOCHROME", MT9M111_EFFECTS_MODE_EFFECT_MONOCHROME },
    { "SEPIA",      MT9M111_EFFECTS_MODE_EFFECT_SEPIA },
    { "NEGATIVE",   MT9M111_EFFECTS_MODE_EFFECT_NEGATIVE },
    { "SOLARIZE",   MT9M111_EFFECTS_MODE_EFFECT_SOLARIZE },
    { "SOLARIZE2",  MT9M111_EFFECTS_MODE_EFFECT_SOLARIZE2 },
};

static const DebugRegField mt9m111_effects_mode_fields[] = {
    { "EFFECT",         MT9M111_EFFECTS_MODE_EFFECT,        MT9M111_EFFECTS_MODE_EFFECT_SHIFT,          mt9m111_effects_mode_fields_effect_values,  ARRAY_SIZE(mt9m111_effects_mode_fields_effect_values) },
    { "SOLARIZE_THR",   MT9M111_EFFECTS_MODE_SOLARIZE_THR,  MT9M111_EFFECTS_MODE_SOLARIZE_THR_SHIFT,    NULL,                                       0 },
};

static const DebugRegField mt9m111_effects_sepia_fields[] = {
    { "CR", MT9M111_EFFECTS_SEPIA_CR,   MT9M111_EFFECTS_SEPIA_CR_SHIFT, NULL,   0 },
    { "CB", MT9M111_EFFECTS_SEPIA_CB,   MT9M111_EFFECTS_SEPIA_CB_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_ae_window_h_fields[] = {
    { "LEFT",   MT9M111_AE_WINDOW_H_LEFT,   MT9M111_AE_WINDOW_H_LEFT_SHIFT,     NULL,   0 },
    { "RIGHT",  MT9M111_AE_WINDOW_H_RIGHT,  MT9M111_AE_WINDOW_H_RIGHT_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_ae_window_v_fields[] = {
    { "TOP",    MT9M111_AE_WINDOW_V_TOP,    MT9M111_AE_WINDOW_V_TOP_SHIFT,      NULL,   0 },
    { "BOTTOM", MT9M111_AE_WINDOW_V_BOTTOM, MT9M111_AE_WINDOW_V_BOTTOM_SHIFT,   NULL,   0 },
};

static const DebugRegField mt9m111_ae_center_window_h_fields[] = {
    { "LEFT",   MT9M111_AE_CENTER_WINDOW_H_LEFT,    MT9M111_AE_CENTER_WINDOW_H_LEFT_SHIFT,  NULL,   0 },
    { "RIGHT",  MT9M111_AE_CENTER_WINDOW_H_RIGHT,   MT9M111_AE_CENTER_WINDOW_H_RIGHT_SHIFT, NULL,   0 },
};

static const DebugRegField mt9m111_ae_center_window_v_fields[] = {
    { "TOP",    MT9M111_AE_CENTER_WINDOW_V_TOP,     MT9M111_AE_CENTER_WINDOW_V_TOP_SHIFT,       NULL,   0 },
    { "BOTTOM", MT9M111_AE_CENTER_WINDOW_V_BOTTOM,  MT9M111_AE_CENTER_WINDOW_V_BOTTOM_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_awb_window_fields[] = {
    { "LEFT",   MT9M111_AWB_WINDOW_LEFT,    MT9M111_AWB_WINDOW_LEFT_SHIFT,      NULL,   0 },
    { "RIGHT",  MT9M111_AWB_WINDOW_RIGHT,   MT9M111_AWB_WINDOW_RIGHT_SHIFT,     NULL,   0 },
    { "TOP",    MT9M111_AWB_WINDOW_TOP,     MT9M111_AWB_WINDOW_TOP_SHIFT,       NULL,   0 },
    { "BOTTOM", MT9M111_AWB_WINDOW_BOTTOM,  MT9M111_AWB_WINDOW_BOTTOM_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_ae_target_fields[] = {
    { "LUMA",   MT9M111_AE_TARGET_LUMA,     MT9M111_AE_TARGET_LUMA_SHIFT,   NULL,   0 },
    { "RANGE",  MT9M111_AE_TARGET_RANGE,    MT9M111_AE_TARGET_RANGE_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_ae_speed_a_fields[] = {
    { "SMOOTHING",      MT9M111_AE_SPEED_A_SMOOTHING,       MT9M111_AE_SPEED_A_SMOOTHING_SHIFT,     NULL,   0 },
    { "UPDATE_PERIOD",  MT9M111_AE_SPEED_A_UPDATE_PERIOD,   MT9M111_AE_SPEED_A_UPDATE_PERIOD_SHIFT, NULL,   0 },
    { "SPEED",          MT9M111_AE_SPEED_A_SPEED,           MT9M111_AE_SPEED_A_SPEED_SHIFT,         NULL,   0 },
};

static const DebugRegField mt9m111_auto_exposure_3_fields[] = {
    { "MAX_ZONES",  MT9M111_AUTO_EXPOSURE_3_MAX_ZONES,  MT9M111_AUTO_EXPOSURE_3_MAX_ZONES_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_flicker_ctrl_fields[] = {
    { "MANUAL",         MT9M111_FLICKER_CTRL_MANUAL,        MT9M111_FLICKER_CTRL_MANUAL_SHIFT,          NULL,   0 },
    { "MANUAL_60HZ",    MT9M111_FLICKER_CTRL_MANUAL_60HZ,   MT9M111_FLICKER_CTRL_MANUAL_60HZ_SHIFT,     NULL,   0 },
    { "DETECTED_60HZ",  MT9M111_FLICKER_CTRL_DETECTED_60HZ, MT9M111_FLICKER_CTRL_DETECTED_60HZ_SHIFT,   NULL,   0 },
};

static const DebugRegField mt9m111_ae_digital_gain_fields[] = {
    { "PRE_LENS",   MT9M111_AE_DIGITAL_GAIN_PRE_LENS,   MT9M111_AE_DIGITAL_GAIN_PRE_LENS_SHIFT,     NULL,   0 },
    { "POST_LENS",  MT9M111_AE_DIGITAL_GAIN_POST_LENS,  MT9M111_AE_DIGITAL_GAIN_POST_LENS_SHIFT,    NULL,   0 },
};

static const DebugRegField mt9m111_ae_digital_gain_limit_fields[] = {
    { "PRE_LENS",   MT9M111_AE_DIGITAL_GAIN_LIMIT_PRE_LENS,     MT9M111_AE_DIGITAL_GAIN_LIMIT_PRE_LENS_SHIFT,   NULL,   0 },
    { "POST_LENS",  MT9M111_AE_DIGITAL_GAIN_LIMIT_POST_LENS,    MT9M111_AE_DIGITAL_GAIN_LIMIT_POST_LENS_SHIFT,  NULL,   0 },
};

static const DebugRegField mt9m111_ae_speed_b_fields[] = {
    { "SMOOTHING",      MT9M111_AE_SPEED_B_SMOOTHING,       MT9M111_AE_SPEED_B_SMOOTHING_SHIFT,     NULL,   0 },
    { "UPDATE_PERIOD",  MT9M111_AE_SPEED_B_UPDATE_PERIOD,   MT9M111_AE_SPEED_B_UPDATE_PERIOD_SHIFT, NULL,   0 },
    { "SPEED",          MT9M111_AE_SPEED_B_SPEED,           MT9M111_AE_SPEED_B_SPEED_SHIFT,         NULL,   0 },
};

static const DebugRegField mt9m111_global_context_control_fields[] = {
    { "HBLANK_SEL_B",   MT9M111_GLOBAL_CONTEXT_CONTROL_HBLANK_SEL_B,    MT9M111_GLOBAL_CONTEXT_CONTROL_HBLANK_SEL_B_SHIFT,  NULL,   0 },
    { "VBLANK_SEL_B",   MT9M111_GLOBAL_CONTEXT_CONTROL_VBLANK_SEL_B,    MT9M111_GLOBAL_CONTEXT_CONTROL_VBLANK_SEL_B_SHIFT,  NULL,   0 },
    { "LED_FLASH_EN",   MT9M111_GLOBAL_CONTEXT_CONTROL_LED_FLASH_EN,    MT9M111_GLOBAL_CONTEXT_CONTROL_LED_FLASH_EN_SHIFT,  NULL,   0 },
    { "READ_MODE_B",    MT9M111_GLOBAL_CONTEXT_CONTROL_READ_MODE_B,     MT9M111_GLOBAL_CONTEXT_CONTROL_READ_MODE_B_SHIFT,   NULL,   0 },
    { "BLANK_FRAMES",   MT9M111_GLOBAL_CONTEXT_CONTROL_BLANK_FRAMES,    MT9M111_GLOBAL_CONTEXT_CONTROL_BLANK_FRAMES_SHIFT,  NULL,   0 },
    { "XENON_EN",       MT9M111_GLOBAL_CONTEXT_CONTROL_XENON_EN,        MT9M111_GLOBAL_CONTEXT_CONTROL_XENON_EN_SHIFT,      NULL,   0 },
    { "GAMMA_B",        MT9M111_GLOBAL_CONTEXT_CONTROL_GAMMA_B,         MT9M111_GLOBAL_CONTEXT_CONTROL_GAMMA_B_SHIFT,       NULL,   0 },
    { "CTRL2_B",        MT9M111_GLOBAL_CONTEXT_CONTROL_CTRL2_B,         MT9M111_GLOBAL_CONTEXT_CONTROL_CTRL2_B_SHIFT,       NULL,   0 },
    { "RESIZE_B",       MT9M111_GLOBAL_CONTEXT_CONTROL_RESIZE_B,        MT9M111_GLOBAL_CONTEXT_CONTROL_RESIZE_B_SHIFT,      NULL,   0 },
    { "UNK11",          MT9M111_GLOBAL_CONTEXT_CONTROL_UNK11,           MT9M111_GLOBAL_CONTEXT_CONTROL_UNK11_SHIFT,         NULL,   0 },
    { "DEFECTCOR_B",    MT9M111_GLOBAL_CONTEXT_CONTROL_DEFECTCOR_B,     MT9M111_GLOBAL_CONTEXT_CONTROL_DEFECTCOR_B_SHIFT,   NULL,   0 },
    { "UNK13",          MT9M111_GLOBAL_CONTEXT_CONTROL_UNK13,           MT9M111_GLOBAL_CONTEXT_CONTROL_UNK13_SHIFT,         NULL,   0 },
    { "RESTART",        MT9M111_GLOBAL_CONTEXT_CONTROL_RESTART,         MT9M111_GLOBAL_CONTEXT_CONTROL_RESTART_SHIFT,       NULL,   0 },
};

static const DebugRegField mt9m111_sequencer_3_fields[] = {
    { "START",  MT9M111_SEQUENCER_3_START,  MT9M111_SEQUENCER_3_START_SHIFT,    NULL,   0 },
};

static const DebugRegValue mt9m111_sequencer_4_fields_program_values[] = {
    { "FULL_FRAME", MT9M111_SEQUENCER_4_PROGRAM_FULL_FRAME },
};

static const DebugRegField mt9m111_sequencer_4_fields[] = {
    { "PROGRAM",    MT9M111_SEQUENCER_4_PROGRAM,    MT9M111_SEQUENCER_4_PROGRAM_SHIFT,  mt9m111_sequencer_4_fields_program_values,  ARRAY_SIZE(mt9m111_sequencer_4_fields_program_values) },
};

static const DebugRegField mt9m111_sequencer_10_fields[] = {
    { "SWITCH_SENSOR",      MT9M111_SEQUENCER_10_SWITCH_SENSOR,     MT9M111_SEQUENCER_10_SWITCH_SENSOR_SHIFT,       NULL,   0 },
    { "SWITCH_GAMMA",       MT9M111_SEQUENCER_10_SWITCH_GAMMA,      MT9M111_SEQUENCER_10_SWITCH_GAMMA_SHIFT,        NULL,   0 },
    { "SWITCH_CTRL2",       MT9M111_SEQUENCER_10_SWITCH_CTRL2,      MT9M111_SEQUENCER_10_SWITCH_CTRL2_SHIFT,        NULL,   0 },
    { "SWITCH_RESIZE",      MT9M111_SEQUENCER_10_SWITCH_RESIZE,     MT9M111_SEQUENCER_10_SWITCH_RESIZE_SHIFT,       NULL,   0 },
    { "SWITCH_UNK11",       MT9M111_SEQUENCER_10_SWITCH_UNK11,      MT9M111_SEQUENCER_10_SWITCH_UNK11_SHIFT,        NULL,   0 },
    { "SWITCH_DEFECTCOR",   MT9M111_SEQUENCER_10_SWITCH_DEFECTCOR,  MT9M111_SEQUENCER_10_SWITCH_DEFECTCOR_SHIFT,    NULL,   0 },
    { "UNK6",               MT9M111_SEQUENCER_10_UNK6,              MT9M111_SEQUENCER_10_UNK6_SHIFT,                NULL,   0 },
    { "SWITCH_UNK13",       MT9M111_SEQUENCER_10_SWITCH_UNK13,      MT9M111_SEQUENCER_10_SWITCH_UNK13_SHIFT,        NULL,   0 },
};

static const DebugReg mt9m111_regs[] = {
    { "CHIP_VERSION",               MT9M111_CHIP_VERSION,               mt9m111_chip_version_fields,            ARRAY_SIZE(mt9m111_chip_version_fields) },
    { "ROW_START",                  MT9M111_ROW_START,                  NULL,                                   0 },
    { "COLUMN_START",               MT9M111_COLUMN_START,               NULL,                                   0 },
    { "WINDOW_HEIGHT",              MT9M111_WINDOW_HEIGHT,              NULL,                                   0 },
    { "WINDOW_WIDTH",               MT9M111_WINDOW_WIDTH,               NULL,                                   0 },
    { "HORIZONTAL_BLANKING_B",      MT9M111_HORIZONTAL_BLANKING_B,      NULL,                                   0 },
    { "VERTICAL_BLANKING_B",        MT9M111_VERTICAL_BLANKING_B,        NULL,                                   0 },
    { "HORIZONTAL_BLANKING_A",      MT9M111_HORIZONTAL_BLANKING_A,      NULL,                                   0 },
    { "VERTICAL_BLANKING_A",        MT9M111_VERTICAL_BLANKING_A,        NULL,                                   0 },
    { "SHUTTER_WIDTH",              MT9M111_SHUTTER_WIDTH,              NULL,                                   0 },
    { "ROW_SPEED",                  MT9M111_ROW_SPEED,                  mt9m111_row_speed_fields,               ARRAY_SIZE(mt9m111_row_speed_fields) },
    { "EXTRA_DELAY",                MT9M111_EXTRA_DELAY,                NULL,                                   0 },
    { "SHUTTER_DELAY",              MT9M111_SHUTTER_DELAY,              NULL,                                   0 },
    { "RESET",                      MT9M111_RESET,                      mt9m111_reset_fields,                   ARRAY_SIZE(mt9m111_reset_fields) },
    { "READ_MODE_B",                MT9M111_READ_MODE_B,                mt9m111_read_mode_b_fields,             ARRAY_SIZE(mt9m111_read_mode_b_fields) },
    { "READ_MODE_A",                MT9M111_READ_MODE_A,                mt9m111_read_mode_a_fields,             ARRAY_SIZE(mt9m111_read_mode_a_fields) },
    { "FLASH_CONTROL",              MT9M111_FLASH_CONTROL,              mt9m111_flash_control_fields,           ARRAY_SIZE(mt9m111_flash_control_fields) },
    { "GREEN1_GAIN",                MT9M111_GREEN1_GAIN,                mt9m111_green1_gain_fields,             ARRAY_SIZE(mt9m111_green1_gain_fields) },
    { "BLUE_GAIN",                  MT9M111_BLUE_GAIN,                  mt9m111_blue_gain_fields,               ARRAY_SIZE(mt9m111_blue_gain_fields) },
    { "RED_GAIN",                   MT9M111_RED_GAIN,                   mt9m111_red_gain_fields,                ARRAY_SIZE(mt9m111_red_gain_fields) },
    { "GREEN2_GAIN",                MT9M111_GREEN2_GAIN,                mt9m111_green2_gain_fields,             ARRAY_SIZE(mt9m111_green2_gain_fields) },
    { "GLOBAL_GAIN",                MT9M111_GLOBAL_GAIN,                NULL,                                   0 },
    { "UNK_034",                    MT9M111_UNK_034,                    NULL,                                   0 },
    { "UNK_041",                    MT9M111_UNK_041,                    NULL,                                   0 },
    { "UNK_05F",                    MT9M111_UNK_05F,                    NULL,                                   0 },
    { "UNK_060",                    MT9M111_UNK_060,                    NULL,                                   0 },
    { "CONTEXT_CONTROL",            MT9M111_CONTEXT_CONTROL,            mt9m111_context_control_fields,         ARRAY_SIZE(mt9m111_context_control_fields) },
    { "PAGE_MAP",                   MT9M111_PAGE_MAP,                   mt9m111_page_map_fields,                ARRAY_SIZE(mt9m111_page_map_fields) },
    { "BYTE_WISE_ADDR",             MT9M111_BYTE_WISE_ADDR,             NULL,                                   0 },
    { "CHIP_VERSION_COPY",          MT9M111_CHIP_VERSION_COPY,          NULL,                                   0 },
    { "APERTURE_CORR",              MT9M111_APERTURE_CORR,              mt9m111_aperture_corr_fields,           ARRAY_SIZE(mt9m111_aperture_corr_fields) },
    { "OPER_MODE_CTRL",             MT9M111_OPER_MODE_CTRL,             mt9m111_oper_mode_ctrl_fields,          ARRAY_SIZE(mt9m111_oper_mode_ctrl_fields) },
    { "OUTPUT_FORMAT_CTRL",         MT9M111_OUTPUT_FORMAT_CTRL,         mt9m111_output_format_ctrl_fields,      ARRAY_SIZE(mt9m111_output_format_ctrl_fields) },
    { "COLOR_SATURATION",           MT9M111_COLOR_SATURATION,           mt9m111_color_saturation_fields,        ARRAY_SIZE(mt9m111_color_saturation_fields) },
    { "LUMA_OFFSET",                MT9M111_LUMA_OFFSET,                mt9m111_luma_offset_fields,             ARRAY_SIZE(mt9m111_luma_offset_fields) },
    { "LUMA_CLIP",                  MT9M111_LUMA_CLIP,                  mt9m111_luma_clip_fields,               ARRAY_SIZE(mt9m111_luma_clip_fields) },
    { "OUTPUT_FORMAT_CTRL2_A",      MT9M111_OUTPUT_FORMAT_CTRL2_A,      mt9m111_output_format_ctrl2_a_fields,   ARRAY_SIZE(mt9m111_output_format_ctrl2_a_fields) },
    { "LENS_CORR_1",                MT9M111_LENS_CORR_1,                NULL,                                   0 },
    { "LENS_CORR_2",                MT9M111_LENS_CORR_2,                NULL,                                   0 },
    { "TPG_CTRL",                   MT9M111_TPG_CTRL,                   mt9m111_tpg_ctrl_fields,                ARRAY_SIZE(mt9m111_tpg_ctrl_fields) },
    { "DEFECT_CORR_A",              MT9M111_DEFECT_CORR_A,              mt9m111_defect_corr_a_fields,           ARRAY_SIZE(mt9m111_defect_corr_a_fields) },
    { "DEFECT_CORR_B",              MT9M111_DEFECT_CORR_B,              mt9m111_defect_corr_b_fields,           ARRAY_SIZE(mt9m111_defect_corr_b_fields) },
    { "GAMMA_CORR_1",               MT9M111_GAMMA_CORR_1,               NULL,                                   0 },
    { "GAMMA_CORR_2",               MT9M111_GAMMA_CORR_2,               NULL,                                   0 },
    { "GAMMA_CORR_3",               MT9M111_GAMMA_CORR_3,               NULL,                                   0 },
    { "GAMMA_CORR_4",               MT9M111_GAMMA_CORR_4,               NULL,                                   0 },
    { "GAMMA_CORR_5",               MT9M111_GAMMA_CORR_5,               NULL,                                   0 },
    { "GAMMA_CORR_6",               MT9M111_GAMMA_CORR_6,               NULL,                                   0 },
    { "LENS_CORR_3",                MT9M111_LENS_CORR_3,                NULL,                                   0 },
    { "LENS_CORR_4",                MT9M111_LENS_CORR_4,                NULL,                                   0 },
    { "LENS_CORR_5",                MT9M111_LENS_CORR_5,                NULL,                                   0 },
    { "LENS_CORR_6",                MT9M111_LENS_CORR_6,                NULL,                                   0 },
    { "LENS_CORR_7",                MT9M111_LENS_CORR_7,                NULL,                                   0 },
    { "LENS_CORR_8",                MT9M111_LENS_CORR_8,                NULL,                                   0 },
    { "LENS_CORR_9",                MT9M111_LENS_CORR_9,                NULL,                                   0 },
    { "LENS_CORR_10",               MT9M111_LENS_CORR_10,               NULL,                                   0 },
    { "LENS_CORR_11",               MT9M111_LENS_CORR_11,               NULL,                                   0 },
    { "LENS_CORR_12",               MT9M111_LENS_CORR_12,               NULL,                                   0 },
    { "LENS_CORR_13",               MT9M111_LENS_CORR_13,               NULL,                                   0 },
    { "LENS_CORR_14",               MT9M111_LENS_CORR_14,               NULL,                                   0 },
    { "LENS_CORR_15",               MT9M111_LENS_CORR_15,               NULL,                                   0 },
    { "LENS_CORR_16",               MT9M111_LENS_CORR_16,               NULL,                                   0 },
    { "LENS_CORR_17",               MT9M111_LENS_CORR_17,               NULL,                                   0 },
    { "LENS_CORR_18",               MT9M111_LENS_CORR_18,               NULL,                                   0 },
    { "LENS_CORR_19",               MT9M111_LENS_CORR_19,               NULL,                                   0 },
    { "LENS_CORR_20",               MT9M111_LENS_CORR_20,               NULL,                                   0 },
    { "LENS_CORR_21",               MT9M111_LENS_CORR_21,               NULL,                                   0 },
    { "LENS_CORR_22",               MT9M111_LENS_CORR_22,               NULL,                                   0 },
    { "LENS_CORR_23",               MT9M111_LENS_CORR_23,               NULL,                                   0 },
    { "LENS_CORR_24",               MT9M111_LENS_CORR_24,               NULL,                                   0 },
    { "LINE_COUNTER",               MT9M111_LINE_COUNTER,               mt9m111_line_counter_fields,            ARRAY_SIZE(mt9m111_line_counter_fields) },
    { "FRAME_COUNTER",              MT9M111_FRAME_COUNTER,              NULL,                                   0 },
    { "OUTPUT_FORMAT_CTRL2_B",      MT9M111_OUTPUT_FORMAT_CTRL2_B,      mt9m111_output_format_ctrl2_b_fields,   ARRAY_SIZE(mt9m111_output_format_ctrl2_b_fields) },
    { "REDUCER_XPAN_B",             MT9M111_REDUCER_XPAN_B,             mt9m111_reducer_xpan_b_fields,          ARRAY_SIZE(mt9m111_reducer_xpan_b_fields) },
    { "REDUCER_XZOOM_B",            MT9M111_REDUCER_XZOOM_B,            NULL,                                   0 },
    { "REDUCER_XSIZE_B",            MT9M111_REDUCER_XSIZE_B,            NULL,                                   0 },
    { "REDUCER_YPAN_B",             MT9M111_REDUCER_YPAN_B,             mt9m111_reducer_ypan_b_fields,          ARRAY_SIZE(mt9m111_reducer_ypan_b_fields) },
    { "REDUCER_YZOOM_B",            MT9M111_REDUCER_YZOOM_B,            NULL,                                   0 },
    { "REDUCER_YSIZE_B",            MT9M111_REDUCER_YSIZE_B,            NULL,                                   0 },
    { "REDUCER_XPAN_A",             MT9M111_REDUCER_XPAN_A,             mt9m111_reducer_xpan_a_fields,          ARRAY_SIZE(mt9m111_reducer_xpan_a_fields) },
    { "REDUCER_XZOOM_A",            MT9M111_REDUCER_XZOOM_A,            NULL,                                   0 },
    { "REDUCER_XSIZE_A",            MT9M111_REDUCER_XSIZE_A,            NULL,                                   0 },
    { "REDUCER_YPAN_A",             MT9M111_REDUCER_YPAN_A,             mt9m111_reducer_ypan_a_fields,          ARRAY_SIZE(mt9m111_reducer_ypan_a_fields) },
    { "REDUCER_YZOOM_A",            MT9M111_REDUCER_YZOOM_A,            NULL,                                   0 },
    { "REDUCER_YSIZE_A",            MT9M111_REDUCER_YSIZE_A,            NULL,                                   0 },
    { "REDUCER_XZOOM_CURRENT",      MT9M111_REDUCER_XZOOM_CURRENT,      mt9m111_reducer_xzoom_current_fields,   ARRAY_SIZE(mt9m111_reducer_xzoom_current_fields) },
    { "REDUCER_YZOOM_CURRENT",      MT9M111_REDUCER_YZOOM_CURRENT,      mt9m111_reducer_yzoom_current_fields,   ARRAY_SIZE(mt9m111_reducer_yzoom_current_fields) },
    { "REDUCER_ZOOM_STEP",          MT9M111_REDUCER_ZOOM_STEP,          mt9m111_reducer_zoom_step_fields,       ARRAY_SIZE(mt9m111_reducer_zoom_step_fields) },
    { "REDUCER_ZOOM_CTRL",          MT9M111_REDUCER_ZOOM_CTRL,          mt9m111_reducer_zoom_ctrl_fields,       ARRAY_SIZE(mt9m111_reducer_zoom_ctrl_fields) },
    { "CLOCK_CTRL",                 MT9M111_CLOCK_CTRL,                 mt9m111_clock_ctrl_fields,              ARRAY_SIZE(mt9m111_clock_ctrl_fields) },
    { "UNIFORM_CLOCKING",           MT9M111_UNIFORM_CLOCKING,           NULL,                                   0 },
    { "LENS_CORR_25",               MT9M111_LENS_CORR_25,               NULL,                                   0 },
    { "LENS_CORR_26",               MT9M111_LENS_CORR_26,               NULL,                                   0 },
    { "LENS_CORR_27",               MT9M111_LENS_CORR_27,               NULL,                                   0 },
    { "LENS_CORR_28",               MT9M111_LENS_CORR_28,               NULL,                                   0 },
    { "LENS_CORR_29",               MT9M111_LENS_CORR_29,               NULL,                                   0 },
    { "LENS_CORR_30",               MT9M111_LENS_CORR_30,               NULL,                                   0 },
    { "LENS_CORR_31",               MT9M111_LENS_CORR_31,               NULL,                                   0 },
    { "LENS_CORR_32",               MT9M111_LENS_CORR_32,               NULL,                                   0 },
    { "LENS_CORR_33",               MT9M111_LENS_CORR_33,               NULL,                                   0 },
    { "LENS_CORR_34",               MT9M111_LENS_CORR_34,               NULL,                                   0 },
    { "LENS_CORR_35",               MT9M111_LENS_CORR_35,               NULL,                                   0 },
    { "LENS_CORR_36",               MT9M111_LENS_CORR_36,               NULL,                                   0 },
    { "LENS_CORR_37",               MT9M111_LENS_CORR_37,               NULL,                                   0 },
    { "LENS_CORR_38",               MT9M111_LENS_CORR_38,               NULL,                                   0 },
    { "LENS_CORR_39",               MT9M111_LENS_CORR_39,               NULL,                                   0 },
    { "GAMMA_CORR_7",               MT9M111_GAMMA_CORR_7,               NULL,                                   0 },
    { "GAMMA_CORR_8",               MT9M111_GAMMA_CORR_8,               NULL,                                   0 },
    { "GAMMA_CORR_9",               MT9M111_GAMMA_CORR_9,               NULL,                                   0 },
    { "GAMMA_CORR_10",              MT9M111_GAMMA_CORR_10,              NULL,                                   0 },
    { "GAMMA_CORR_11",              MT9M111_GAMMA_CORR_11,              NULL,                                   0 },
    { "GAMMA_CORR_12",              MT9M111_GAMMA_CORR_12,              NULL,                                   0 },
    { "EFFECTS_MODE",               MT9M111_EFFECTS_MODE,               mt9m111_effects_mode_fields,            ARRAY_SIZE(mt9m111_effects_mode_fields) },
    { "EFFECTS_SEPIA",              MT9M111_EFFECTS_SEPIA,              mt9m111_effects_sepia_fields,           ARRAY_SIZE(mt9m111_effects_sepia_fields) },
    { "COLOR_CORR_1",               MT9M111_COLOR_CORR_1,               NULL,                                   0 },
    { "COLOR_CORR_2",               MT9M111_COLOR_CORR_2,               NULL,                                   0 },
    { "COLOR_CORR_3",               MT9M111_COLOR_CORR_3,               NULL,                                   0 },
    { "COLOR_CORR_4",               MT9M111_COLOR_CORR_4,               NULL,                                   0 },
    { "COLOR_CORR_5",               MT9M111_COLOR_CORR_5,               NULL,                                   0 },
    { "COLOR_CORR_6",               MT9M111_COLOR_CORR_6,               NULL,                                   0 },
    { "COLOR_CORR_7",               MT9M111_COLOR_CORR_7,               NULL,                                   0 },
    { "COLOR_CORR_8",               MT9M111_COLOR_CORR_8,               NULL,                                   0 },
    { "COLOR_CORR_9",               MT9M111_COLOR_CORR_9,               NULL,                                   0 },
    { "COLOR_CORR_10",              MT9M111_COLOR_CORR_10,              NULL,                                   0 },
    { "COLOR_CORR_11",              MT9M111_COLOR_CORR_11,              NULL,                                   0 },
    { "COLOR_CORR_12",              MT9M111_COLOR_CORR_12,              NULL,                                   0 },
    { "COLOR_CORR_13",              MT9M111_COLOR_CORR_13,              NULL,                                   0 },
    { "COLOR_CORR_14",              MT9M111_COLOR_CORR_14,              NULL,                                   0 },
    { "COLOR_CORR_15",              MT9M111_COLOR_CORR_15,              NULL,                                   0 },
    { "COLOR_CORR_16",              MT9M111_COLOR_CORR_16,              NULL,                                   0 },
    { "COLOR_CORR_17",              MT9M111_COLOR_CORR_17,              NULL,                                   0 },
    { "COLOR_CORR_18",              MT9M111_COLOR_CORR_18,              NULL,                                   0 },
    { "COLOR_CORR_19",              MT9M111_COLOR_CORR_19,              NULL,                                   0 },
    { "COLOR_CORR_20",              MT9M111_COLOR_CORR_20,              NULL,                                   0 },
    { "COLOR_CORR_21",              MT9M111_COLOR_CORR_21,              NULL,                                   0 },
    { "COLOR_CORR_22",              MT9M111_COLOR_CORR_22,              NULL,                                   0 },
    { "COLOR_CORR_23",              MT9M111_COLOR_CORR_23,              NULL,                                   0 },
    { "COLOR_CORR_24",              MT9M111_COLOR_CORR_24,              NULL,                                   0 },
    { "COLOR_CORR_25",              MT9M111_COLOR_CORR_25,              NULL,                                   0 },
    { "AWB_1",                      MT9M111_AWB_1,                      NULL,                                   0 },
    { "AWB_2",                      MT9M111_AWB_2,                      NULL,                                   0 },
    { "AWB_3",                      MT9M111_AWB_3,                      NULL,                                   0 },
    { "AWB_4",                      MT9M111_AWB_4,                      NULL,                                   0 },
    { "AWB_5",                      MT9M111_AWB_5,                      NULL,                                   0 },
    { "AWB_6",                      MT9M111_AWB_6,                      NULL,                                   0 },
    { "AE_WINDOW_H",                MT9M111_AE_WINDOW_H,                mt9m111_ae_window_h_fields,             ARRAY_SIZE(mt9m111_ae_window_h_fields) },
    { "AE_WINDOW_V",                MT9M111_AE_WINDOW_V,                mt9m111_ae_window_v_fields,             ARRAY_SIZE(mt9m111_ae_window_v_fields) },
    { "AWB_7",                      MT9M111_AWB_7,                      NULL,                                   0 },
    { "AWB_8",                      MT9M111_AWB_8,                      NULL,                                   0 },
    { "AWB_9",                      MT9M111_AWB_9,                      NULL,                                   0 },
    { "AE_CENTER_WINDOW_H",         MT9M111_AE_CENTER_WINDOW_H,         mt9m111_ae_center_window_h_fields,      ARRAY_SIZE(mt9m111_ae_center_window_h_fields) },
    { "AE_CENTER_WINDOW_V",         MT9M111_AE_CENTER_WINDOW_V,         mt9m111_ae_center_window_v_fields,      ARRAY_SIZE(mt9m111_ae_center_window_v_fields) },
    { "AWB_WINDOW",                 MT9M111_AWB_WINDOW,                 mt9m111_awb_window_fields,              ARRAY_SIZE(mt9m111_awb_window_fields) },
    { "AE_TARGET",                  MT9M111_AE_TARGET,                  mt9m111_ae_target_fields,               ARRAY_SIZE(mt9m111_ae_target_fields) },
    { "AE_SPEED_A",                 MT9M111_AE_SPEED_A,                 mt9m111_ae_speed_a_fields,              ARRAY_SIZE(mt9m111_ae_speed_a_fields) },
    { "AWB_10",                     MT9M111_AWB_10,                     NULL,                                   0 },
    { "AWB_11",                     MT9M111_AWB_11,                     NULL,                                   0 },
    { "AWB_12",                     MT9M111_AWB_12,                     NULL,                                   0 },
    { "AUTO_EXPOSURE_1",            MT9M111_AUTO_EXPOSURE_1,            NULL,                                   0 },
    { "AUTO_EXPOSURE_2",            MT9M111_AUTO_EXPOSURE_2,            NULL,                                   0 },
    { "AUTO_EXPOSURE_3",            MT9M111_AUTO_EXPOSURE_3,            mt9m111_auto_exposure_3_fields,         ARRAY_SIZE(mt9m111_auto_exposure_3_fields) },
    { "AUTO_EXPOSURE_4",            MT9M111_AUTO_EXPOSURE_4,            NULL,                                   0 },
    { "AUTO_EXPOSURE_5",            MT9M111_AUTO_EXPOSURE_5,            NULL,                                   0 },
    { "AUTO_EXPOSURE_6",            MT9M111_AUTO_EXPOSURE_6,            NULL,                                   0 },
    { "AUTO_EXPOSURE_7",            MT9M111_AUTO_EXPOSURE_7,            NULL,                                   0 },
    { "AUTO_EXPOSURE_8",            MT9M111_AUTO_EXPOSURE_8,            NULL,                                   0 },
    { "AUTO_EXPOSURE_9",            MT9M111_AUTO_EXPOSURE_9,            NULL,                                   0 },
    { "AWB_13",                     MT9M111_AWB_13,                     NULL,                                   0 },
    { "AUTO_EXPOSURE_10",           MT9M111_AUTO_EXPOSURE_10,           NULL,                                   0 },
    { "AUTO_EXPOSURE_11",           MT9M111_AUTO_EXPOSURE_11,           NULL,                                   0 },
    { "AUTO_EXPOSURE_12",           MT9M111_AUTO_EXPOSURE_12,           NULL,                                   0 },
    { "AUTO_EXPOSURE_13",           MT9M111_AUTO_EXPOSURE_13,           NULL,                                   0 },
    { "AUTO_EXPOSURE_14",           MT9M111_AUTO_EXPOSURE_14,           NULL,                                   0 },
    { "AUTO_EXPOSURE_15",           MT9M111_AUTO_EXPOSURE_15,           NULL,                                   0 },
    { "AUTO_EXPOSURE_16",           MT9M111_AUTO_EXPOSURE_16,           NULL,                                   0 },
    { "AUTO_EXPOSURE_17",           MT9M111_AUTO_EXPOSURE_17,           NULL,                                   0 },
    { "FLICKER_CTRL",               MT9M111_FLICKER_CTRL,               mt9m111_flicker_ctrl_fields,            ARRAY_SIZE(mt9m111_flicker_ctrl_fields) },
    { "UNK_25C",                    MT9M111_UNK_25C,                    NULL,                                   0 },
    { "UNK_25D",                    MT9M111_UNK_25D,                    NULL,                                   0 },
    { "COLOR_CORR_26",              MT9M111_COLOR_CORR_26,              NULL,                                   0 },
    { "COLOR_CORR_27",              MT9M111_COLOR_CORR_27,              NULL,                                   0 },
    { "COLOR_CORR_28",              MT9M111_COLOR_CORR_28,              NULL,                                   0 },
    { "AE_DIGITAL_GAIN",            MT9M111_AE_DIGITAL_GAIN,            mt9m111_ae_digital_gain_fields,         ARRAY_SIZE(mt9m111_ae_digital_gain_fields) },
    { "UNK_264",                    MT9M111_UNK_264,                    NULL,                                   0 },
    { "AUTO_EXPOSURE_18",           MT9M111_AUTO_EXPOSURE_18,           NULL,                                   0 },
    { "AE_DIGITAL_GAIN_LIMIT",      MT9M111_AE_DIGITAL_GAIN_LIMIT,      mt9m111_ae_digital_gain_limit_fields,   ARRAY_SIZE(mt9m111_ae_digital_gain_limit_fields) },
    { "AUTO_EXPOSURE_19",           MT9M111_AUTO_EXPOSURE_19,           NULL,                                   0 },
    { "AUTO_EXPOSURE_20",           MT9M111_AUTO_EXPOSURE_20,           NULL,                                   0 },
    { "AUTO_EXPOSURE_21",           MT9M111_AUTO_EXPOSURE_21,           NULL,                                   0 },
    { "AUTO_EXPOSURE_22",           MT9M111_AUTO_EXPOSURE_22,           NULL,                                   0 },
    { "AUTO_EXPOSURE_23",           MT9M111_AUTO_EXPOSURE_23,           NULL,                                   0 },
    { "AUTO_EXPOSURE_24",           MT9M111_AUTO_EXPOSURE_24,           NULL,                                   0 },
    { "AUTO_EXPOSURE_25",           MT9M111_AUTO_EXPOSURE_25,           NULL,                                   0 },
    { "AUTO_EXPOSURE_26",           MT9M111_AUTO_EXPOSURE_26,           NULL,                                   0 },
    { "AUTO_EXPOSURE_27",           MT9M111_AUTO_EXPOSURE_27,           NULL,                                   0 },
    { "AUTO_EXPOSURE_28",           MT9M111_AUTO_EXPOSURE_28,           NULL,                                   0 },
    { "AUTO_EXPOSURE_29",           MT9M111_AUTO_EXPOSURE_29,           NULL,                                   0 },
    { "AUTO_EXPOSURE_30",           MT9M111_AUTO_EXPOSURE_30,           NULL,                                   0 },
    { "AUTO_EXPOSURE_31",           MT9M111_AUTO_EXPOSURE_31,           NULL,                                   0 },
    { "AUTO_EXPOSURE_32",           MT9M111_AUTO_EXPOSURE_32,           NULL,                                   0 },
    { "AUTO_EXPOSURE_33",           MT9M111_AUTO_EXPOSURE_33,           NULL,                                   0 },
    { "AUTO_EXPOSURE_34",           MT9M111_AUTO_EXPOSURE_34,           NULL,                                   0 },
    { "AUTO_EXPOSURE_35",           MT9M111_AUTO_EXPOSURE_35,           NULL,                                   0 },
    { "AUTO_EXPOSURE_36",           MT9M111_AUTO_EXPOSURE_36,           NULL,                                   0 },
    { "AUTO_EXPOSURE_37",           MT9M111_AUTO_EXPOSURE_37,           NULL,                                   0 },
    { "AUTO_EXPOSURE_38",           MT9M111_AUTO_EXPOSURE_38,           NULL,                                   0 },
    { "UNK_296",                    MT9M111_UNK_296,                    NULL,                                   0 },
    { "UNK_298",                    MT9M111_UNK_298,                    NULL,                                   0 },
    { "AE_SPEED_B",                 MT9M111_AE_SPEED_B,                 mt9m111_ae_speed_b_fields,              ARRAY_SIZE(mt9m111_ae_speed_b_fields) },
    { "GLOBAL_CONTEXT_CONTROL",     MT9M111_GLOBAL_CONTEXT_CONTROL,     mt9m111_global_context_control_fields,  ARRAY_SIZE(mt9m111_global_context_control_fields) },
    { "SEQUENCER_1",                MT9M111_SEQUENCER_1,                NULL,                                   0 },
    { "SEQUENCER_2",                MT9M111_SEQUENCER_2,                NULL,                                   0 },
    { "SEQUENCER_3",                MT9M111_SEQUENCER_3,                mt9m111_sequencer_3_fields,             ARRAY_SIZE(mt9m111_sequencer_3_fields) },
    { "SEQUENCER_4",                MT9M111_SEQUENCER_4,                mt9m111_sequencer_4_fields,             ARRAY_SIZE(mt9m111_sequencer_4_fields) },
    { "SEQUENCER_5",                MT9M111_SEQUENCER_5,                NULL,                                   0 },
    { "SEQUENCER_6",                MT9M111_SEQUENCER_6,                NULL,                                   0 },
    { "SEQUENCER_7",                MT9M111_SEQUENCER_7,                NULL,                                   0 },
    { "SEQUENCER_8",                MT9M111_SEQUENCER_8,                NULL,                                   0 },
    { "SEQUENCER_9",                MT9M111_SEQUENCER_9,                NULL,                                   0 },
    { "SEQUENCER_10",               MT9M111_SEQUENCER_10,               mt9m111_sequencer_10_fields,            ARRAY_SIZE(mt9m111_sequencer_10_fields) },
    { "CONTEXT_CONTROL_PARAM_1",    MT9M111_CONTEXT_CONTROL_PARAM_1,    NULL,                                   0 },
    { "SEQUENCER_11",               MT9M111_SEQUENCER_11,               NULL,                                   0 },
    { "SEQUENCER_12",               MT9M111_SEQUENCER_12,               NULL,                                   0 },
    { "AWB_14",                     MT9M111_AWB_14,                     NULL,                                   0 },
    { "AWB_15",                     MT9M111_AWB_15,                     NULL,                                   0 },
    { "COLOR_CORR_29",              MT9M111_COLOR_CORR_29,              NULL,                                   0 },
    { "COLOR_CORR_30",              MT9M111_COLOR_CORR_30,              NULL,                                   0 },
    { "COLOR_CORR_31",              MT9M111_COLOR_CORR_31,              NULL,                                   0 },
    { "COLOR_CORR_32",              MT9M111_COLOR_CORR_32,              NULL,                                   0 },
    { "COLOR_CORR_33",              MT9M111_COLOR_CORR_33,              NULL,                                   0 },
    { "COLOR_CORR_34",              MT9M111_COLOR_CORR_34,              NULL,                                   0 },
    { "COLOR_CORR_35",              MT9M111_COLOR_CORR_35,              NULL,                                   0 },
    { "COLOR_CORR_36",              MT9M111_COLOR_CORR_36,              NULL,                                   0 },
    { "COLOR_CORR_37",              MT9M111_COLOR_CORR_37,              NULL,                                   0 },
    { "COLOR_CORR_38",              MT9M111_COLOR_CORR_38,              NULL,                                   0 },
    { "COLOR_CORR_39",              MT9M111_COLOR_CORR_39,              NULL,                                   0 },
    { "COLOR_CORR_40",              MT9M111_COLOR_CORR_40,              NULL,                                   0 },
};

const DebugRegs mt9m111_debug_regs = {
    .regs = mt9m111_regs,
    .count = ARRAY_SIZE(mt9m111_regs),
    .reg_size = 1,
    .addr_digits = 4,
};
