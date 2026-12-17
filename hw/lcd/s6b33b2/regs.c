#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField s6b33b2_oscillation_mode_fields[] = {
    { "OSC",    S6B33B2_OSCILLATION_MODE_OSC,   S6B33B2_OSCILLATION_MODE_OSC_SHIFT, NULL,   0 },
    { "EXT",    S6B33B2_OSCILLATION_MODE_EXT,   S6B33B2_OSCILLATION_MODE_EXT_SHIFT, NULL,   0 },
};

static const DebugRegValue s6b33b2_driver_output_mode_fields_dln_values[] = {
    { "DUTY_132",   S6B33B2_DRIVER_OUTPUT_MODE_DLN_DUTY_132 },
    { "DUTY_144",   S6B33B2_DRIVER_OUTPUT_MODE_DLN_DUTY_144 },
    { "DUTY_162",   S6B33B2_DRIVER_OUTPUT_MODE_DLN_DUTY_162 },
    { "DUTY_96",    S6B33B2_DRIVER_OUTPUT_MODE_DLN_DUTY_96 },
};

static const DebugRegField s6b33b2_driver_output_mode_fields[] = {
    { "SWP",    S6B33B2_DRIVER_OUTPUT_MODE_SWP,     S6B33B2_DRIVER_OUTPUT_MODE_SWP_SHIFT,   NULL,                                           0 },
    { "SDIR",   S6B33B2_DRIVER_OUTPUT_MODE_SDIR,    S6B33B2_DRIVER_OUTPUT_MODE_SDIR_SHIFT,  NULL,                                           0 },
    { "DLN",    S6B33B2_DRIVER_OUTPUT_MODE_DLN,     S6B33B2_DRIVER_OUTPUT_MODE_DLN_SHIFT,   s6b33b2_driver_output_mode_fields_dln_values,   ARRAY_SIZE(s6b33b2_driver_output_mode_fields_dln_values) },
};

static const DebugRegField s6b33b2_dcdc_select_fields[] = {
    { "DC1",    S6B33B2_DCDC_SELECT_DC1,    S6B33B2_DCDC_SELECT_DC1_SHIFT,  NULL,   0 },
    { "DC2",    S6B33B2_DCDC_SELECT_DC2,    S6B33B2_DCDC_SELECT_DC2_SHIFT,  NULL,   0 },
};

static const DebugRegField s6b33b2_bias_fields[] = {
    { "BIAS1",  S6B33B2_BIAS_BIAS1, S6B33B2_BIAS_BIAS1_SHIFT,   NULL,   0 },
    { "BIAS2",  S6B33B2_BIAS_BIAS2, S6B33B2_BIAS_BIAS2_SHIFT,   NULL,   0 },
};

static const DebugRegField s6b33b2_dcdc_clock_division_fields[] = {
    { "DIV1",   S6B33B2_DCDC_CLOCK_DIVISION_DIV1,   S6B33B2_DCDC_CLOCK_DIVISION_DIV1_SHIFT, NULL,   0 },
    { "DIV2",   S6B33B2_DCDC_CLOCK_DIVISION_DIV2,   S6B33B2_DCDC_CLOCK_DIVISION_DIV2_SHIFT, NULL,   0 },
};

static const DebugRegField s6b33b2_dcdc_amp_onoff_fields[] = {
    { "DCDC1",  S6B33B2_DCDC_AMP_ONOFF_DCDC1,   S6B33B2_DCDC_AMP_ONOFF_DCDC1_SHIFT, NULL,   0 },
    { "DCDC2",  S6B33B2_DCDC_AMP_ONOFF_DCDC2,   S6B33B2_DCDC_AMP_ONOFF_DCDC2_SHIFT, NULL,   0 },
    { "DCDC3",  S6B33B2_DCDC_AMP_ONOFF_DCDC3,   S6B33B2_DCDC_AMP_ONOFF_DCDC3_SHIFT, NULL,   0 },
    { "AMP",    S6B33B2_DCDC_AMP_ONOFF_AMP,     S6B33B2_DCDC_AMP_ONOFF_AMP_SHIFT,   NULL,   0 },
};

static const DebugRegField s6b33b2_temperature_compensation_fields[] = {
    { "TCS",    S6B33B2_TEMPERATURE_COMPENSATION_TCS,   S6B33B2_TEMPERATURE_COMPENSATION_TCS_SHIFT, NULL,   0 },
};

static const DebugRegValue s6b33b2_addressing_mode_fields_sgp_values[] = {
    { "SAME",       S6B33B2_ADDRESSING_MODE_SGP_SAME },
    { "PIXEL_1",    S6B33B2_ADDRESSING_MODE_SGP_PIXEL_1 },
    { "PIXEL_2",    S6B33B2_ADDRESSING_MODE_SGP_PIXEL_2 },
    { "PIXEL_4",    S6B33B2_ADDRESSING_MODE_SGP_PIXEL_4 },
};

static const DebugRegValue s6b33b2_addressing_mode_fields_gsm_values[] = {
    { "COLOR_65536",    S6B33B2_ADDRESSING_MODE_GSM_COLOR_65536 },
    { "COLOR_4096",     S6B33B2_ADDRESSING_MODE_GSM_COLOR_4096 },
    { "COLOR_256",      S6B33B2_ADDRESSING_MODE_GSM_COLOR_256 },
    { "COLOR_256_ALT",  S6B33B2_ADDRESSING_MODE_GSM_COLOR_256_ALT },
};

static const DebugRegField s6b33b2_addressing_mode_fields[] = {
    { "SGM",    S6B33B2_ADDRESSING_MODE_SGM,    S6B33B2_ADDRESSING_MODE_SGM_SHIFT,  NULL,                                       0 },
    { "SGP",    S6B33B2_ADDRESSING_MODE_SGP,    S6B33B2_ADDRESSING_MODE_SGP_SHIFT,  s6b33b2_addressing_mode_fields_sgp_values,  ARRAY_SIZE(s6b33b2_addressing_mode_fields_sgp_values) },
    { "SGF",    S6B33B2_ADDRESSING_MODE_SGF,    S6B33B2_ADDRESSING_MODE_SGF_SHIFT,  NULL,                                       0 },
    { "DSG",    S6B33B2_ADDRESSING_MODE_DSG,    S6B33B2_ADDRESSING_MODE_DSG_SHIFT,  NULL,                                       0 },
    { "GSM",    S6B33B2_ADDRESSING_MODE_GSM,    S6B33B2_ADDRESSING_MODE_GSM_SHIFT,  s6b33b2_addressing_mode_fields_gsm_values,  ARRAY_SIZE(s6b33b2_addressing_mode_fields_gsm_values) },
};

static const DebugRegField s6b33b2_row_vector_mode_fields[] = {
    { "VEC",    S6B33B2_ROW_VECTOR_MODE_VEC,    S6B33B2_ROW_VECTOR_MODE_VEC_SHIFT,  NULL,   0 },
    { "INC",    S6B33B2_ROW_VECTOR_MODE_INC,    S6B33B2_ROW_VECTOR_MODE_INC_SHIFT,  NULL,   0 },
};

static const DebugRegField s6b33b2_n_block_inversion_fields[] = {
    { "N_BLOCK",    S6B33B2_N_BLOCK_INVERSION_N_BLOCK,  S6B33B2_N_BLOCK_INVERSION_N_BLOCK_SHIFT,    NULL,   0 },
    { "FIP",        S6B33B2_N_BLOCK_INVERSION_FIP,      S6B33B2_N_BLOCK_INVERSION_FIP_SHIFT,        NULL,   0 },
    { "FIM",        S6B33B2_N_BLOCK_INVERSION_FIM,      S6B33B2_N_BLOCK_INVERSION_FIM_SHIFT,        NULL,   0 },
};

static const DebugRegField s6b33b2_frame_frequency_fields[] = {
    { "LFS",    S6B33B2_FRAME_FREQUENCY_LFS,    S6B33B2_FRAME_FREQUENCY_LFS_SHIFT,  NULL,   0 },
};

static const DebugRegField s6b33b2_entry_mode_fields[] = {
    { "RMW",    S6B33B2_ENTRY_MODE_RMW, S6B33B2_ENTRY_MODE_RMW_SHIFT,   NULL,   0 },
    { "X_Y",    S6B33B2_ENTRY_MODE_X_Y, S6B33B2_ENTRY_MODE_X_Y_SHIFT,   NULL,   0 },
    { "MDI",    S6B33B2_ENTRY_MODE_MDI, S6B33B2_ENTRY_MODE_MDI_SHIFT,   NULL,   0 },
    { "HL",     S6B33B2_ENTRY_MODE_HL,  S6B33B2_ENTRY_MODE_HL_SHIFT,    NULL,   0 },
};

static const DebugRegValue s6b33b2_ram_skip_area_fields_rsk_values[] = {
    { "NONE",       S6B33B2_RAM_SKIP_AREA_RSK_NONE },
    { "Y_40_43",    S6B33B2_RAM_SKIP_AREA_RSK_Y_40_43 },
    { "Y_3C_47",    S6B33B2_RAM_SKIP_AREA_RSK_Y_3C_47 },
};

static const DebugRegField s6b33b2_ram_skip_area_fields[] = {
    { "RSK",    S6B33B2_RAM_SKIP_AREA_RSK,  S6B33B2_RAM_SKIP_AREA_RSK_SHIFT,    s6b33b2_ram_skip_area_fields_rsk_values,    ARRAY_SIZE(s6b33b2_ram_skip_area_fields_rsk_values) },
};

static const DebugRegValue s6b33b2_specified_display_pattern_fields_sdp_values[] = {
    { "NORMAL",     S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP_NORMAL },
    { "REVERSE",    S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP_REVERSE },
    { "ALL_OFF",    S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP_ALL_OFF },
    { "ALL_ON",     S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP_ALL_ON },
};

static const DebugRegField s6b33b2_specified_display_pattern_fields[] = {
    { "SDP",    S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP,  S6B33B2_SPECIFIED_DISPLAY_PATTERN_SDP_SHIFT,    s6b33b2_specified_display_pattern_fields_sdp_values,    ARRAY_SIZE(s6b33b2_specified_display_pattern_fields_sdp_values) },
};

static const DebugRegField s6b33b2_partial_display_mode_fields[] = {
    { "PT",     S6B33B2_PARTIAL_DISPLAY_MODE_PT,    S6B33B2_PARTIAL_DISPLAY_MODE_PT_SHIFT,  NULL,   0 },
    { "PDM",    S6B33B2_PARTIAL_DISPLAY_MODE_PDM,   S6B33B2_PARTIAL_DISPLAY_MODE_PDM_SHIFT, NULL,   0 },
};

static const DebugRegValue s6b33b2_area_scroll_mode_fields_scm_values[] = {
    { "ENTIRE", S6B33B2_AREA_SCROLL_MODE_SCM_ENTIRE },
    { "UPPER",  S6B33B2_AREA_SCROLL_MODE_SCM_UPPER },
    { "LOWER",  S6B33B2_AREA_SCROLL_MODE_SCM_LOWER },
    { "CENTER", S6B33B2_AREA_SCROLL_MODE_SCM_CENTER },
};

static const DebugRegField s6b33b2_area_scroll_mode_fields[] = {
    { "SCM",    S6B33B2_AREA_SCROLL_MODE_SCM,   S6B33B2_AREA_SCROLL_MODE_SCM_SHIFT, s6b33b2_area_scroll_mode_fields_scm_values, ARRAY_SIZE(s6b33b2_area_scroll_mode_fields_scm_values) },
};

static const DebugReg s6b33b2_regs[] = {
    { "NOP",                        S6B33B2_NOP,                        NULL,                                       0 },
    { "OSCILLATION_MODE",           S6B33B2_OSCILLATION_MODE,           s6b33b2_oscillation_mode_fields,            ARRAY_SIZE(s6b33b2_oscillation_mode_fields) },
    { "DRIVER_OUTPUT_MODE",         S6B33B2_DRIVER_OUTPUT_MODE,         s6b33b2_driver_output_mode_fields,          ARRAY_SIZE(s6b33b2_driver_output_mode_fields) },
    { "DCDC_SELECT",                S6B33B2_DCDC_SELECT,                s6b33b2_dcdc_select_fields,                 ARRAY_SIZE(s6b33b2_dcdc_select_fields) },
    { "BIAS",                       S6B33B2_BIAS,                       s6b33b2_bias_fields,                        ARRAY_SIZE(s6b33b2_bias_fields) },
    { "DCDC_CLOCK_DIVISION",        S6B33B2_DCDC_CLOCK_DIVISION,        s6b33b2_dcdc_clock_division_fields,         ARRAY_SIZE(s6b33b2_dcdc_clock_division_fields) },
    { "DCDC_AMP_ONOFF",             S6B33B2_DCDC_AMP_ONOFF,             s6b33b2_dcdc_amp_onoff_fields,              ARRAY_SIZE(s6b33b2_dcdc_amp_onoff_fields) },
    { "TEMPERATURE_COMPENSATION",   S6B33B2_TEMPERATURE_COMPENSATION,   s6b33b2_temperature_compensation_fields,    ARRAY_SIZE(s6b33b2_temperature_compensation_fields) },
    { "CONTRAST_CONTROL_1",         S6B33B2_CONTRAST_CONTROL_1,         NULL,                                       0 },
    { "CONTRAST_CONTROL_2",         S6B33B2_CONTRAST_CONTROL_2,         NULL,                                       0 },
    { "STANDBY_MODE_OFF",           S6B33B2_STANDBY_MODE_OFF,           NULL,                                       0 },
    { "STANDBY_MODE_ON",            S6B33B2_STANDBY_MODE_ON,            NULL,                                       0 },
    { "DDRAM_BURST_MODE_OFF",       S6B33B2_DDRAM_BURST_MODE_OFF,       NULL,                                       0 },
    { "DDRAM_BURST_MODE_ON",        S6B33B2_DDRAM_BURST_MODE_ON,        NULL,                                       0 },
    { "ADDRESSING_MODE",            S6B33B2_ADDRESSING_MODE,            s6b33b2_addressing_mode_fields,             ARRAY_SIZE(s6b33b2_addressing_mode_fields) },
    { "ROW_VECTOR_MODE",            S6B33B2_ROW_VECTOR_MODE,            s6b33b2_row_vector_mode_fields,             ARRAY_SIZE(s6b33b2_row_vector_mode_fields) },
    { "N_BLOCK_INVERSION",          S6B33B2_N_BLOCK_INVERSION,          s6b33b2_n_block_inversion_fields,           ARRAY_SIZE(s6b33b2_n_block_inversion_fields) },
    { "FRAME_FREQUENCY",            S6B33B2_FRAME_FREQUENCY,            s6b33b2_frame_frequency_fields,             ARRAY_SIZE(s6b33b2_frame_frequency_fields) },
    { "ENTRY_MODE",                 S6B33B2_ENTRY_MODE,                 s6b33b2_entry_mode_fields,                  ARRAY_SIZE(s6b33b2_entry_mode_fields) },
    { "X_ADDRESS_AREA",             S6B33B2_X_ADDRESS_AREA,             NULL,                                       0 },
    { "Y_ADDRESS_AREA",             S6B33B2_Y_ADDRESS_AREA,             NULL,                                       0 },
    { "RAM_SKIP_AREA",              S6B33B2_RAM_SKIP_AREA,              s6b33b2_ram_skip_area_fields,               ARRAY_SIZE(s6b33b2_ram_skip_area_fields) },
    { "DISPLAY_OFF",                S6B33B2_DISPLAY_OFF,                NULL,                                       0 },
    { "DISPLAY_ON",                 S6B33B2_DISPLAY_ON,                 NULL,                                       0 },
    { "SPECIFIED_DISPLAY_PATTERN",  S6B33B2_SPECIFIED_DISPLAY_PATTERN,  s6b33b2_specified_display_pattern_fields,   ARRAY_SIZE(s6b33b2_specified_display_pattern_fields) },
    { "PARTIAL_DISPLAY_MODE",       S6B33B2_PARTIAL_DISPLAY_MODE,       s6b33b2_partial_display_mode_fields,        ARRAY_SIZE(s6b33b2_partial_display_mode_fields) },
    { "PARTIAL_DISPLAY_START_LINE", S6B33B2_PARTIAL_DISPLAY_START_LINE, NULL,                                       0 },
    { "PARTIAL_DISPLAY_END_LINE",   S6B33B2_PARTIAL_DISPLAY_END_LINE,   NULL,                                       0 },
    { "AREA_SCROLL_MODE",           S6B33B2_AREA_SCROLL_MODE,           s6b33b2_area_scroll_mode_fields,            ARRAY_SIZE(s6b33b2_area_scroll_mode_fields) },
    { "SCROLL_START_LINE",          S6B33B2_SCROLL_START_LINE,          NULL,                                       0 },
    { "DATA_FORMAT_A",              S6B33B2_DATA_FORMAT_A,              NULL,                                       0 },
    { "DATA_FORMAT_B",              S6B33B2_DATA_FORMAT_B,              NULL,                                       0 },
    { "OTP_MODE_OFF",               S6B33B2_OTP_MODE_OFF,               NULL,                                       0 },
    { "OTP_MODE_ON",                S6B33B2_OTP_MODE_ON,                NULL,                                       0 },
    { "OFFSET_VOLUME",              S6B33B2_OFFSET_VOLUME,              NULL,                                       0 },
    { "OTP_WRITE_ENABLE",           S6B33B2_OTP_WRITE_ENABLE,           NULL,                                       0 },
    { "TEST_MODE_6",                S6B33B2_TEST_MODE_6,                NULL,                                       0 },
    { "TEST_MODE_5",                S6B33B2_TEST_MODE_5,                NULL,                                       0 },
    { "TEST_MODE_4",                S6B33B2_TEST_MODE_4,                NULL,                                       0 },
    { "SET_DISPLAY_DATA_LENGTH",    S6B33B2_SET_DISPLAY_DATA_LENGTH,    NULL,                                       0 },
    { "TEST_MODE_3",                S6B33B2_TEST_MODE_3,                NULL,                                       0 },
    { "TEST_MODE_2",                S6B33B2_TEST_MODE_2,                NULL,                                       0 },
    { "TEST_MODE_1",                S6B33B2_TEST_MODE_1,                NULL,                                       0 },
};

const DebugRegs s6b33b2_debug_regs = {
    .regs = s6b33b2_regs,
    .count = ARRAY_SIZE(s6b33b2_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
