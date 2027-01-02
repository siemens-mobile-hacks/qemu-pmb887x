#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField lm15sgfnz07_x_address_lower_fields[] = {
    { "AX", LM15SGFNZ07_X_ADDRESS_LOWER_AX, LM15SGFNZ07_X_ADDRESS_LOWER_AX_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_x_address_upper_fields[] = {
    { "AX", LM15SGFNZ07_X_ADDRESS_UPPER_AX, LM15SGFNZ07_X_ADDRESS_UPPER_AX_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_y_address_lower_fields[] = {
    { "AY", LM15SGFNZ07_Y_ADDRESS_LOWER_AY, LM15SGFNZ07_Y_ADDRESS_LOWER_AY_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_y_address_upper_fields[] = {
    { "AY", LM15SGFNZ07_Y_ADDRESS_UPPER_AY, LM15SGFNZ07_Y_ADDRESS_UPPER_AY_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_display_start_line_lower_fields[] = {
    { "LA", LM15SGFNZ07_DISPLAY_START_LINE_LOWER_LA,    LM15SGFNZ07_DISPLAY_START_LINE_LOWER_LA_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_display_start_line_upper_fields[] = {
    { "LA", LM15SGFNZ07_DISPLAY_START_LINE_UPPER_LA,    LM15SGFNZ07_DISPLAY_START_LINE_UPPER_LA_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_n_line_inversion_lower_fields[] = {
    { "N",  LM15SGFNZ07_N_LINE_INVERSION_LOWER_N,   LM15SGFNZ07_N_LINE_INVERSION_LOWER_N_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_n_line_inversion_upper_fields[] = {
    { "N",  LM15SGFNZ07_N_LINE_INVERSION_UPPER_N,   LM15SGFNZ07_N_LINE_INVERSION_UPPER_N_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_display_control_1_fields[] = {
    { "ON_OFF", LM15SGFNZ07_DISPLAY_CONTROL_1_ON_OFF,   LM15SGFNZ07_DISPLAY_CONTROL_1_ON_OFF_SHIFT, NULL,   0 },
    { "ALLON",  LM15SGFNZ07_DISPLAY_CONTROL_1_ALLON,    LM15SGFNZ07_DISPLAY_CONTROL_1_ALLON_SHIFT,  NULL,   0 },
    { "MON",    LM15SGFNZ07_DISPLAY_CONTROL_1_MON,      LM15SGFNZ07_DISPLAY_CONTROL_1_MON_SHIFT,    NULL,   0 },
    { "SHIFT",  LM15SGFNZ07_DISPLAY_CONTROL_1_SHIFT,    LM15SGFNZ07_DISPLAY_CONTROL_1_SHIFT_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_display_control_2_fields[] = {
    { "REF",    LM15SGFNZ07_DISPLAY_CONTROL_2_REF,  LM15SGFNZ07_DISPLAY_CONTROL_2_REF_SHIFT,    NULL,   0 },
    { "SWAP",   LM15SGFNZ07_DISPLAY_CONTROL_2_SWAP, LM15SGFNZ07_DISPLAY_CONTROL_2_SWAP_SHIFT,   NULL,   0 },
    { "NLIN",   LM15SGFNZ07_DISPLAY_CONTROL_2_NLIN, LM15SGFNZ07_DISPLAY_CONTROL_2_NLIN_SHIFT,   NULL,   0 },
    { "REV",    LM15SGFNZ07_DISPLAY_CONTROL_2_REV,  LM15SGFNZ07_DISPLAY_CONTROL_2_REV_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_increment_control_fields[] = {
    { "AXI",    LM15SGFNZ07_INCREMENT_CONTROL_AXI,  LM15SGFNZ07_INCREMENT_CONTROL_AXI_SHIFT,    NULL,   0 },
    { "AYI",    LM15SGFNZ07_INCREMENT_CONTROL_AYI,  LM15SGFNZ07_INCREMENT_CONTROL_AYI_SHIFT,    NULL,   0 },
    { "AIM",    LM15SGFNZ07_INCREMENT_CONTROL_AIM,  LM15SGFNZ07_INCREMENT_CONTROL_AIM_SHIFT,    NULL,   0 },
    { "WIN",    LM15SGFNZ07_INCREMENT_CONTROL_WIN,  LM15SGFNZ07_INCREMENT_CONTROL_WIN_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_power_control_fields[] = {
    { "ACL",    LM15SGFNZ07_POWER_CONTROL_ACL,      LM15SGFNZ07_POWER_CONTROL_ACL_SHIFT,    NULL,   0 },
    { "DCON",   LM15SGFNZ07_POWER_CONTROL_DCON,     LM15SGFNZ07_POWER_CONTROL_DCON_SHIFT,   NULL,   0 },
    { "HALT",   LM15SGFNZ07_POWER_CONTROL_HALT,     LM15SGFNZ07_POWER_CONTROL_HALT_SHIFT,   NULL,   0 },
    { "AMPON",  LM15SGFNZ07_POWER_CONTROL_AMPON,    LM15SGFNZ07_POWER_CONTROL_AMPON_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_lcd_duty_fields[] = {
    { "DS", LM15SGFNZ07_LCD_DUTY_DS,    LM15SGFNZ07_LCD_DUTY_DS_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_boosting_coefficient_fields[] = {
    { "VU", LM15SGFNZ07_BOOSTING_COEFFICIENT_VU,    LM15SGFNZ07_BOOSTING_COEFFICIENT_VU_SHIFT,  NULL,   0 },
};

static const DebugRegValue lm15sgfnz07_bias_ratio_fields_b_values[] = {
    { "BIAS_1_9",   LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_9 },
    { "BIAS_1_8",   LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_8 },
    { "BIAS_1_7",   LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_7 },
    { "BIAS_1_6",   LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_6 },
    { "BIAS_1_5",   LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_5 },
    { "BIAS_1_10",  LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_10 },
    { "BIAS_1_11",  LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_11 },
    { "BIAS_1_12",  LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_12 },
};

static const DebugRegField lm15sgfnz07_bias_ratio_fields[] = {
    { "B",  LM15SGFNZ07_BIAS_RATIO_B,   LM15SGFNZ07_BIAS_RATIO_B_SHIFT, lm15sgfnz07_bias_ratio_fields_b_values, ARRAY_SIZE(lm15sgfnz07_bias_ratio_fields_b_values) },
};

static const DebugRegField lm15sgfnz07_re_register_fields[] = {
    { "RE",     LM15SGFNZ07_RE_REGISTER_RE,     LM15SGFNZ07_RE_REGISTER_RE_SHIFT,   NULL,   0 },
    { "TST",    LM15SGFNZ07_RE_REGISTER_TST,    LM15SGFNZ07_RE_REGISTER_TST_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r0_r8_lower_fields[] = {
    { "PR0",    LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER_PR0,  LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER_PR0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r0_r8_upper_fields[] = {
    { "PR0",    LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER_PR0,  LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER_PR0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r1_r9_lower_fields[] = {
    { "PR1",    LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER_PR1,  LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER_PR1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r1_r9_upper_fields[] = {
    { "PR1",    LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER_PR1,  LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER_PR1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r2_r10_lower_fields[] = {
    { "PR2",    LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER_PR2, LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER_PR2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r2_r10_upper_fields[] = {
    { "PR2",    LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER_PR2, LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER_PR2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r3_r11_lower_fields[] = {
    { "PR3",    LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER_PR3, LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER_PR3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r3_r11_upper_fields[] = {
    { "PR3",    LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER_PR3, LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER_PR3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r4_r12_lower_fields[] = {
    { "PR4",    LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER_PR4, LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER_PR4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r4_r12_upper_fields[] = {
    { "PR4",    LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER_PR4, LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER_PR4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r5_r13_lower_fields[] = {
    { "PR5",    LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER_PR5, LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER_PR5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r5_r13_upper_fields[] = {
    { "PR5",    LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER_PR5, LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER_PR5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r6_r14_lower_fields[] = {
    { "PR6",    LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER_PR6, LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER_PR6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r6_r14_upper_fields[] = {
    { "PR6",    LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER_PR6, LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER_PR6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r7_r15_lower_fields[] = {
    { "PR7",    LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER_PR7, LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER_PR7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_r7_r15_upper_fields[] = {
    { "PR7",    LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER_PR7, LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER_PR7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g0_g8_lower_fields[] = {
    { "PG0",    LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER_PG0,  LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER_PG0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g0_g8_upper_fields[] = {
    { "PG0",    LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER_PG0,  LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER_PG0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g1_g9_lower_fields[] = {
    { "PG1",    LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER_PG1,  LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER_PG1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g1_g9_upper_fields[] = {
    { "PG1",    LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER_PG1,  LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER_PG1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g2_g10_lower_fields[] = {
    { "PG2",    LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER_PG2, LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER_PG2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g2_g10_upper_fields[] = {
    { "PG2",    LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER_PG2, LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER_PG2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g3_g11_lower_fields[] = {
    { "PG3",    LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER_PG3, LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER_PG3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g3_g11_upper_fields[] = {
    { "PG3",    LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER_PG3, LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER_PG3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g4_g12_lower_fields[] = {
    { "PG4",    LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER_PG4, LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER_PG4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g4_g12_upper_fields[] = {
    { "PG4",    LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER_PG4, LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER_PG4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g5_g13_lower_fields[] = {
    { "PG5",    LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER_PG5, LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER_PG5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g5_g13_upper_fields[] = {
    { "PG5",    LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER_PG5, LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER_PG5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g6_g14_lower_fields[] = {
    { "PG6",    LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER_PG6, LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER_PG6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g6_g14_upper_fields[] = {
    { "PG6",    LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER_PG6, LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER_PG6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g7_g15_lower_fields[] = {
    { "PG7",    LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER_PG7, LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER_PG7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_g7_g15_upper_fields[] = {
    { "PG7",    LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER_PG7, LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER_PG7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b0_b8_lower_fields[] = {
    { "PB0",    LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER_PB0,  LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER_PB0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b0_b8_upper_fields[] = {
    { "PB0",    LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER_PB0,  LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER_PB0_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b1_b9_lower_fields[] = {
    { "PB1",    LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER_PB1,  LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER_PB1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b1_b9_upper_fields[] = {
    { "PB1",    LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER_PB1,  LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER_PB1_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b2_b10_lower_fields[] = {
    { "PB2",    LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER_PB2, LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER_PB2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b2_b10_upper_fields[] = {
    { "PB2",    LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER_PB2, LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER_PB2_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b3_b11_lower_fields[] = {
    { "PB3",    LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER_PB3, LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER_PB3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b3_b11_upper_fields[] = {
    { "PB3",    LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER_PB3, LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER_PB3_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b4_b12_lower_fields[] = {
    { "PB4",    LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER_PB4, LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER_PB4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b4_b12_upper_fields[] = {
    { "PB4",    LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER_PB4, LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER_PB4_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b5_b13_lower_fields[] = {
    { "PB5",    LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER_PB5, LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER_PB5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b5_b13_upper_fields[] = {
    { "PB5",    LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER_PB5, LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER_PB5_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b6_b14_lower_fields[] = {
    { "PB6",    LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER_PB6, LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER_PB6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b6_b14_upper_fields[] = {
    { "PB6",    LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER_PB6, LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER_PB6_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b7_b15_lower_fields[] = {
    { "PB7",    LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER_PB7, LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER_PB7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_b7_b15_upper_fields[] = {
    { "PB7",    LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER_PB7, LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER_PB7_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_display_start_command_fields[] = {
    { "SC", LM15SGFNZ07_DISPLAY_START_COMMAND_SC,   LM15SGFNZ07_DISPLAY_START_COMMAND_SC_SHIFT, NULL,   0 },
};

static const DebugRegValue lm15sgfnz07_display_signal_output_fields_son_values[] = {
    { "LOW",    LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_LOW },
    { "HIGH",   LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_HIGH },
};

static const DebugRegField lm15sgfnz07_display_signal_output_fields[] = {
    { "SON",    LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON,  LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_SHIFT,    lm15sgfnz07_display_signal_output_fields_son_values,    ARRAY_SIZE(lm15sgfnz07_display_signal_output_fields_son_values) },
};

static const DebugRegValue lm15sgfnz07_display_selection_control_fields_pwm_values[] = {
    { "VARIABLE",   LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_VARIABLE },
    { "FIXED",      LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_FIXED },
};

static const DebugRegField lm15sgfnz07_display_selection_control_fields[] = {
    { "FDC2",   LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC2, LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC2_SHIFT,   NULL,                                                       0 },
    { "FDC1",   LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC1, LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC1_SHIFT,   NULL,                                                       0 },
    { "C256",   LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_C256, LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_C256_SHIFT,   NULL,                                                       0 },
    { "PWM",    LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM,  LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_SHIFT,    lm15sgfnz07_display_selection_control_fields_pwm_values,    ARRAY_SIZE(lm15sgfnz07_display_selection_control_fields_pwm_values) },
};

static const DebugRegValue lm15sgfnz07_ram_data_length_fields_wls_values[] = {
    { "8BIT",   LM15SGFNZ07_RAM_DATA_LENGTH_WLS_8BIT },
    { "16BIT",  LM15SGFNZ07_RAM_DATA_LENGTH_WLS_16BIT },
};

static const DebugRegField lm15sgfnz07_ram_data_length_fields[] = {
    { "WLS",    LM15SGFNZ07_RAM_DATA_LENGTH_WLS,    LM15SGFNZ07_RAM_DATA_LENGTH_WLS_SHIFT,  lm15sgfnz07_ram_data_length_fields_wls_values,  ARRAY_SIZE(lm15sgfnz07_ram_data_length_fields_wls_values) },
    { "CKS",    LM15SGFNZ07_RAM_DATA_LENGTH_CKS,    LM15SGFNZ07_RAM_DATA_LENGTH_CKS_SHIFT,  NULL,                                           0 },
    { "ABS",    LM15SGFNZ07_RAM_DATA_LENGTH_ABS,    LM15SGFNZ07_RAM_DATA_LENGTH_ABS_SHIFT,  NULL,                                           0 },
    { "HSW",    LM15SGFNZ07_RAM_DATA_LENGTH_HSW,    LM15SGFNZ07_RAM_DATA_LENGTH_HSW_SHIFT,  NULL,                                           0 },
};

static const DebugRegField lm15sgfnz07_electric_volume_lower_fields[] = {
    { "DV", LM15SGFNZ07_ELECTRIC_VOLUME_LOWER_DV,   LM15SGFNZ07_ELECTRIC_VOLUME_LOWER_DV_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_electric_volume_upper_fields[] = {
    { "DV", LM15SGFNZ07_ELECTRIC_VOLUME_UPPER_DV,   LM15SGFNZ07_ELECTRIC_VOLUME_UPPER_DV_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_internal_address_fields[] = {
    { "ADDRESS",    LM15SGFNZ07_INTERNAL_ADDRESS_ADDRESS,   LM15SGFNZ07_INTERNAL_ADDRESS_ADDRESS_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_oscillator_rf_control_fields[] = {
    { "RF", LM15SGFNZ07_OSCILLATOR_RF_CONTROL_RF,   LM15SGFNZ07_OSCILLATOR_RF_CONTROL_RF_SHIFT, NULL,   0 },
};

static const DebugRegField lm15sgfnz07_discharge_fields[] = {
    { "DIS",    LM15SGFNZ07_DISCHARGE_DIS,  LM15SGFNZ07_DISCHARGE_DIS_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_window_end_x_lower_fields[] = {
    { "EX", LM15SGFNZ07_WINDOW_END_X_LOWER_EX,  LM15SGFNZ07_WINDOW_END_X_LOWER_EX_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_window_end_x_upper_fields[] = {
    { "EX", LM15SGFNZ07_WINDOW_END_X_UPPER_EX,  LM15SGFNZ07_WINDOW_END_X_UPPER_EX_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_window_end_y_lower_fields[] = {
    { "EY", LM15SGFNZ07_WINDOW_END_Y_LOWER_EY,  LM15SGFNZ07_WINDOW_END_Y_LOWER_EY_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_window_end_y_upper_fields[] = {
    { "EY", LM15SGFNZ07_WINDOW_END_Y_UPPER_EY,  LM15SGFNZ07_WINDOW_END_Y_UPPER_EY_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_line_inversion_start_lower_fields[] = {
    { "LS", LM15SGFNZ07_LINE_INVERSION_START_LOWER_LS,  LM15SGFNZ07_LINE_INVERSION_START_LOWER_LS_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_line_inversion_start_upper_fields[] = {
    { "LS", LM15SGFNZ07_LINE_INVERSION_START_UPPER_LS,  LM15SGFNZ07_LINE_INVERSION_START_UPPER_LS_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_line_inversion_end_lower_fields[] = {
    { "LE", LM15SGFNZ07_LINE_INVERSION_END_LOWER_LE,    LM15SGFNZ07_LINE_INVERSION_END_LOWER_LE_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_line_inversion_end_upper_fields[] = {
    { "LE", LM15SGFNZ07_LINE_INVERSION_END_UPPER_LE,    LM15SGFNZ07_LINE_INVERSION_END_UPPER_LE_SHIFT,  NULL,   0 },
};

static const DebugRegField lm15sgfnz07_line_inversion_control_fields[] = {
    { "LREV",   LM15SGFNZ07_LINE_INVERSION_CONTROL_LREV,    LM15SGFNZ07_LINE_INVERSION_CONTROL_LREV_SHIFT,  NULL,   0 },
    { "BT",     LM15SGFNZ07_LINE_INVERSION_CONTROL_BT,      LM15SGFNZ07_LINE_INVERSION_CONTROL_BT_SHIFT,    NULL,   0 },
};

static const DebugRegField lm15sgfnz07_gradation_palette_selection_fields[] = {
    { "PS", LM15SGFNZ07_GRADATION_PALETTE_SELECTION_PS, LM15SGFNZ07_GRADATION_PALETTE_SELECTION_PS_SHIFT,   NULL,   0 },
};

static const DebugRegField lm15sgfnz07_pwm_mode_control_fields[] = {
    { "PWMC",   LM15SGFNZ07_PWM_MODE_CONTROL_PWMC,  LM15SGFNZ07_PWM_MODE_CONTROL_PWMC_SHIFT,    NULL,   0 },
    { "PWMB",   LM15SGFNZ07_PWM_MODE_CONTROL_PWMB,  LM15SGFNZ07_PWM_MODE_CONTROL_PWMB_SHIFT,    NULL,   0 },
    { "PWMA",   LM15SGFNZ07_PWM_MODE_CONTROL_PWMA,  LM15SGFNZ07_PWM_MODE_CONTROL_PWMA_SHIFT,    NULL,   0 },
    { "PWMS",   LM15SGFNZ07_PWM_MODE_CONTROL_PWMS,  LM15SGFNZ07_PWM_MODE_CONTROL_PWMS_SHIFT,    NULL,   0 },
};

static const DebugReg lm15sgfnz07_regs[] = {
    { "X_ADDRESS_LOWER",                LM15SGFNZ07_X_ADDRESS_LOWER,                lm15sgfnz07_x_address_lower_fields,                 ARRAY_SIZE(lm15sgfnz07_x_address_lower_fields) },
    { "X_ADDRESS_UPPER",                LM15SGFNZ07_X_ADDRESS_UPPER,                lm15sgfnz07_x_address_upper_fields,                 ARRAY_SIZE(lm15sgfnz07_x_address_upper_fields) },
    { "Y_ADDRESS_LOWER",                LM15SGFNZ07_Y_ADDRESS_LOWER,                lm15sgfnz07_y_address_lower_fields,                 ARRAY_SIZE(lm15sgfnz07_y_address_lower_fields) },
    { "Y_ADDRESS_UPPER",                LM15SGFNZ07_Y_ADDRESS_UPPER,                lm15sgfnz07_y_address_upper_fields,                 ARRAY_SIZE(lm15sgfnz07_y_address_upper_fields) },
    { "DISPLAY_START_LINE_LOWER",       LM15SGFNZ07_DISPLAY_START_LINE_LOWER,       lm15sgfnz07_display_start_line_lower_fields,        ARRAY_SIZE(lm15sgfnz07_display_start_line_lower_fields) },
    { "DISPLAY_START_LINE_UPPER",       LM15SGFNZ07_DISPLAY_START_LINE_UPPER,       lm15sgfnz07_display_start_line_upper_fields,        ARRAY_SIZE(lm15sgfnz07_display_start_line_upper_fields) },
    { "N_LINE_INVERSION_LOWER",         LM15SGFNZ07_N_LINE_INVERSION_LOWER,         lm15sgfnz07_n_line_inversion_lower_fields,          ARRAY_SIZE(lm15sgfnz07_n_line_inversion_lower_fields) },
    { "N_LINE_INVERSION_UPPER",         LM15SGFNZ07_N_LINE_INVERSION_UPPER,         lm15sgfnz07_n_line_inversion_upper_fields,          ARRAY_SIZE(lm15sgfnz07_n_line_inversion_upper_fields) },
    { "DISPLAY_CONTROL_1",              LM15SGFNZ07_DISPLAY_CONTROL_1,              lm15sgfnz07_display_control_1_fields,               ARRAY_SIZE(lm15sgfnz07_display_control_1_fields) },
    { "DISPLAY_CONTROL_2",              LM15SGFNZ07_DISPLAY_CONTROL_2,              lm15sgfnz07_display_control_2_fields,               ARRAY_SIZE(lm15sgfnz07_display_control_2_fields) },
    { "INCREMENT_CONTROL",              LM15SGFNZ07_INCREMENT_CONTROL,              lm15sgfnz07_increment_control_fields,               ARRAY_SIZE(lm15sgfnz07_increment_control_fields) },
    { "POWER_CONTROL",                  LM15SGFNZ07_POWER_CONTROL,                  lm15sgfnz07_power_control_fields,                   ARRAY_SIZE(lm15sgfnz07_power_control_fields) },
    { "LCD_DUTY",                       LM15SGFNZ07_LCD_DUTY,                       lm15sgfnz07_lcd_duty_fields,                        ARRAY_SIZE(lm15sgfnz07_lcd_duty_fields) },
    { "BOOSTING_COEFFICIENT",           LM15SGFNZ07_BOOSTING_COEFFICIENT,           lm15sgfnz07_boosting_coefficient_fields,            ARRAY_SIZE(lm15sgfnz07_boosting_coefficient_fields) },
    { "BIAS_RATIO",                     LM15SGFNZ07_BIAS_RATIO,                     lm15sgfnz07_bias_ratio_fields,                      ARRAY_SIZE(lm15sgfnz07_bias_ratio_fields) },
    { "RE_REGISTER",                    LM15SGFNZ07_RE_REGISTER,                    lm15sgfnz07_re_register_fields,                     ARRAY_SIZE(lm15sgfnz07_re_register_fields) },
    { "GRADATION_PALETTE_R0_R8_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER,  lm15sgfnz07_gradation_palette_r0_r8_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_r0_r8_lower_fields) },
    { "GRADATION_PALETTE_R0_R8_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER,  lm15sgfnz07_gradation_palette_r0_r8_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_r0_r8_upper_fields) },
    { "GRADATION_PALETTE_R1_R9_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER,  lm15sgfnz07_gradation_palette_r1_r9_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_r1_r9_lower_fields) },
    { "GRADATION_PALETTE_R1_R9_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER,  lm15sgfnz07_gradation_palette_r1_r9_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_r1_r9_upper_fields) },
    { "GRADATION_PALETTE_R2_R10_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER, lm15sgfnz07_gradation_palette_r2_r10_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r2_r10_lower_fields) },
    { "GRADATION_PALETTE_R2_R10_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER, lm15sgfnz07_gradation_palette_r2_r10_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r2_r10_upper_fields) },
    { "GRADATION_PALETTE_R3_R11_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER, lm15sgfnz07_gradation_palette_r3_r11_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r3_r11_lower_fields) },
    { "GRADATION_PALETTE_R3_R11_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER, lm15sgfnz07_gradation_palette_r3_r11_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r3_r11_upper_fields) },
    { "GRADATION_PALETTE_R4_R12_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER, lm15sgfnz07_gradation_palette_r4_r12_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r4_r12_lower_fields) },
    { "GRADATION_PALETTE_R4_R12_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER, lm15sgfnz07_gradation_palette_r4_r12_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r4_r12_upper_fields) },
    { "GRADATION_PALETTE_R5_R13_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER, lm15sgfnz07_gradation_palette_r5_r13_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r5_r13_lower_fields) },
    { "GRADATION_PALETTE_R5_R13_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER, lm15sgfnz07_gradation_palette_r5_r13_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r5_r13_upper_fields) },
    { "GRADATION_PALETTE_R6_R14_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER, lm15sgfnz07_gradation_palette_r6_r14_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r6_r14_lower_fields) },
    { "GRADATION_PALETTE_R6_R14_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER, lm15sgfnz07_gradation_palette_r6_r14_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r6_r14_upper_fields) },
    { "GRADATION_PALETTE_R7_R15_LOWER", LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER, lm15sgfnz07_gradation_palette_r7_r15_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r7_r15_lower_fields) },
    { "GRADATION_PALETTE_R7_R15_UPPER", LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER, lm15sgfnz07_gradation_palette_r7_r15_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_r7_r15_upper_fields) },
    { "GRADATION_PALETTE_G0_G8_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER,  lm15sgfnz07_gradation_palette_g0_g8_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_g0_g8_lower_fields) },
    { "GRADATION_PALETTE_G0_G8_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER,  lm15sgfnz07_gradation_palette_g0_g8_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_g0_g8_upper_fields) },
    { "GRADATION_PALETTE_G1_G9_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER,  lm15sgfnz07_gradation_palette_g1_g9_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_g1_g9_lower_fields) },
    { "GRADATION_PALETTE_G1_G9_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER,  lm15sgfnz07_gradation_palette_g1_g9_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_g1_g9_upper_fields) },
    { "GRADATION_PALETTE_G2_G10_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER, lm15sgfnz07_gradation_palette_g2_g10_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g2_g10_lower_fields) },
    { "GRADATION_PALETTE_G2_G10_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER, lm15sgfnz07_gradation_palette_g2_g10_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g2_g10_upper_fields) },
    { "GRADATION_PALETTE_G3_G11_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER, lm15sgfnz07_gradation_palette_g3_g11_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g3_g11_lower_fields) },
    { "GRADATION_PALETTE_G3_G11_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER, lm15sgfnz07_gradation_palette_g3_g11_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g3_g11_upper_fields) },
    { "GRADATION_PALETTE_G4_G12_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER, lm15sgfnz07_gradation_palette_g4_g12_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g4_g12_lower_fields) },
    { "GRADATION_PALETTE_G4_G12_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER, lm15sgfnz07_gradation_palette_g4_g12_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g4_g12_upper_fields) },
    { "GRADATION_PALETTE_G5_G13_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER, lm15sgfnz07_gradation_palette_g5_g13_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g5_g13_lower_fields) },
    { "GRADATION_PALETTE_G5_G13_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER, lm15sgfnz07_gradation_palette_g5_g13_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g5_g13_upper_fields) },
    { "GRADATION_PALETTE_G6_G14_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER, lm15sgfnz07_gradation_palette_g6_g14_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g6_g14_lower_fields) },
    { "GRADATION_PALETTE_G6_G14_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER, lm15sgfnz07_gradation_palette_g6_g14_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g6_g14_upper_fields) },
    { "GRADATION_PALETTE_G7_G15_LOWER", LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER, lm15sgfnz07_gradation_palette_g7_g15_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g7_g15_lower_fields) },
    { "GRADATION_PALETTE_G7_G15_UPPER", LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER, lm15sgfnz07_gradation_palette_g7_g15_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_g7_g15_upper_fields) },
    { "GRADATION_PALETTE_B0_B8_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER,  lm15sgfnz07_gradation_palette_b0_b8_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_b0_b8_lower_fields) },
    { "GRADATION_PALETTE_B0_B8_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER,  lm15sgfnz07_gradation_palette_b0_b8_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_b0_b8_upper_fields) },
    { "GRADATION_PALETTE_B1_B9_LOWER",  LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER,  lm15sgfnz07_gradation_palette_b1_b9_lower_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_b1_b9_lower_fields) },
    { "GRADATION_PALETTE_B1_B9_UPPER",  LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER,  lm15sgfnz07_gradation_palette_b1_b9_upper_fields,   ARRAY_SIZE(lm15sgfnz07_gradation_palette_b1_b9_upper_fields) },
    { "GRADATION_PALETTE_B2_B10_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER, lm15sgfnz07_gradation_palette_b2_b10_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b2_b10_lower_fields) },
    { "GRADATION_PALETTE_B2_B10_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER, lm15sgfnz07_gradation_palette_b2_b10_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b2_b10_upper_fields) },
    { "GRADATION_PALETTE_B3_B11_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER, lm15sgfnz07_gradation_palette_b3_b11_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b3_b11_lower_fields) },
    { "GRADATION_PALETTE_B3_B11_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER, lm15sgfnz07_gradation_palette_b3_b11_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b3_b11_upper_fields) },
    { "GRADATION_PALETTE_B4_B12_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER, lm15sgfnz07_gradation_palette_b4_b12_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b4_b12_lower_fields) },
    { "GRADATION_PALETTE_B4_B12_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER, lm15sgfnz07_gradation_palette_b4_b12_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b4_b12_upper_fields) },
    { "GRADATION_PALETTE_B5_B13_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER, lm15sgfnz07_gradation_palette_b5_b13_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b5_b13_lower_fields) },
    { "GRADATION_PALETTE_B5_B13_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER, lm15sgfnz07_gradation_palette_b5_b13_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b5_b13_upper_fields) },
    { "GRADATION_PALETTE_B6_B14_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER, lm15sgfnz07_gradation_palette_b6_b14_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b6_b14_lower_fields) },
    { "GRADATION_PALETTE_B6_B14_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER, lm15sgfnz07_gradation_palette_b6_b14_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b6_b14_upper_fields) },
    { "GRADATION_PALETTE_B7_B15_LOWER", LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER, lm15sgfnz07_gradation_palette_b7_b15_lower_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b7_b15_lower_fields) },
    { "GRADATION_PALETTE_B7_B15_UPPER", LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER, lm15sgfnz07_gradation_palette_b7_b15_upper_fields,  ARRAY_SIZE(lm15sgfnz07_gradation_palette_b7_b15_upper_fields) },
    { "DISPLAY_START_COMMAND",          LM15SGFNZ07_DISPLAY_START_COMMAND,          lm15sgfnz07_display_start_command_fields,           ARRAY_SIZE(lm15sgfnz07_display_start_command_fields) },
    { "DISPLAY_SIGNAL_OUTPUT",          LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT,          lm15sgfnz07_display_signal_output_fields,           ARRAY_SIZE(lm15sgfnz07_display_signal_output_fields) },
    { "DISPLAY_SELECTION_CONTROL",      LM15SGFNZ07_DISPLAY_SELECTION_CONTROL,      lm15sgfnz07_display_selection_control_fields,       ARRAY_SIZE(lm15sgfnz07_display_selection_control_fields) },
    { "RAM_DATA_LENGTH",                LM15SGFNZ07_RAM_DATA_LENGTH,                lm15sgfnz07_ram_data_length_fields,                 ARRAY_SIZE(lm15sgfnz07_ram_data_length_fields) },
    { "ELECTRIC_VOLUME_LOWER",          LM15SGFNZ07_ELECTRIC_VOLUME_LOWER,          lm15sgfnz07_electric_volume_lower_fields,           ARRAY_SIZE(lm15sgfnz07_electric_volume_lower_fields) },
    { "ELECTRIC_VOLUME_UPPER",          LM15SGFNZ07_ELECTRIC_VOLUME_UPPER,          lm15sgfnz07_electric_volume_upper_fields,           ARRAY_SIZE(lm15sgfnz07_electric_volume_upper_fields) },
    { "INTERNAL_ADDRESS",               LM15SGFNZ07_INTERNAL_ADDRESS,               lm15sgfnz07_internal_address_fields,                ARRAY_SIZE(lm15sgfnz07_internal_address_fields) },
    { "OSCILLATOR_RF_CONTROL",          LM15SGFNZ07_OSCILLATOR_RF_CONTROL,          lm15sgfnz07_oscillator_rf_control_fields,           ARRAY_SIZE(lm15sgfnz07_oscillator_rf_control_fields) },
    { "DISCHARGE",                      LM15SGFNZ07_DISCHARGE,                      lm15sgfnz07_discharge_fields,                       ARRAY_SIZE(lm15sgfnz07_discharge_fields) },
    { "WINDOW_END_X_LOWER",             LM15SGFNZ07_WINDOW_END_X_LOWER,             lm15sgfnz07_window_end_x_lower_fields,              ARRAY_SIZE(lm15sgfnz07_window_end_x_lower_fields) },
    { "WINDOW_END_X_UPPER",             LM15SGFNZ07_WINDOW_END_X_UPPER,             lm15sgfnz07_window_end_x_upper_fields,              ARRAY_SIZE(lm15sgfnz07_window_end_x_upper_fields) },
    { "WINDOW_END_Y_LOWER",             LM15SGFNZ07_WINDOW_END_Y_LOWER,             lm15sgfnz07_window_end_y_lower_fields,              ARRAY_SIZE(lm15sgfnz07_window_end_y_lower_fields) },
    { "WINDOW_END_Y_UPPER",             LM15SGFNZ07_WINDOW_END_Y_UPPER,             lm15sgfnz07_window_end_y_upper_fields,              ARRAY_SIZE(lm15sgfnz07_window_end_y_upper_fields) },
    { "LINE_INVERSION_START_LOWER",     LM15SGFNZ07_LINE_INVERSION_START_LOWER,     lm15sgfnz07_line_inversion_start_lower_fields,      ARRAY_SIZE(lm15sgfnz07_line_inversion_start_lower_fields) },
    { "LINE_INVERSION_START_UPPER",     LM15SGFNZ07_LINE_INVERSION_START_UPPER,     lm15sgfnz07_line_inversion_start_upper_fields,      ARRAY_SIZE(lm15sgfnz07_line_inversion_start_upper_fields) },
    { "LINE_INVERSION_END_LOWER",       LM15SGFNZ07_LINE_INVERSION_END_LOWER,       lm15sgfnz07_line_inversion_end_lower_fields,        ARRAY_SIZE(lm15sgfnz07_line_inversion_end_lower_fields) },
    { "LINE_INVERSION_END_UPPER",       LM15SGFNZ07_LINE_INVERSION_END_UPPER,       lm15sgfnz07_line_inversion_end_upper_fields,        ARRAY_SIZE(lm15sgfnz07_line_inversion_end_upper_fields) },
    { "LINE_INVERSION_CONTROL",         LM15SGFNZ07_LINE_INVERSION_CONTROL,         lm15sgfnz07_line_inversion_control_fields,          ARRAY_SIZE(lm15sgfnz07_line_inversion_control_fields) },
    { "GRADATION_PALETTE_SELECTION",    LM15SGFNZ07_GRADATION_PALETTE_SELECTION,    lm15sgfnz07_gradation_palette_selection_fields,     ARRAY_SIZE(lm15sgfnz07_gradation_palette_selection_fields) },
    { "PWM_MODE_CONTROL",               LM15SGFNZ07_PWM_MODE_CONTROL,               lm15sgfnz07_pwm_mode_control_fields,                ARRAY_SIZE(lm15sgfnz07_pwm_mode_control_fields) },
};

const DebugRegs lm15sgfnz07_debug_regs = {
    .regs = lm15sgfnz07_regs,
    .count = ARRAY_SIZE(lm15sgfnz07_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
