#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// LM15SGFNZ07
// Sharp LM15SGFNZ07 101x80 color STN LCD module, controller unidentified, with the commands of the Hynix HM17CM4096
/* X address (lower) */
#define LM15SGFNZ07_X_ADDRESS_LOWER                             0x00
#define LM15SGFNZ07_X_ADDRESS_LOWER_AX                          MAKE_64BIT_MASK(0, 4)    // X address, bits 3-0
#define LM15SGFNZ07_X_ADDRESS_LOWER_AX_SHIFT                    0

/* X address (upper) */
#define LM15SGFNZ07_X_ADDRESS_UPPER                             0x01
#define LM15SGFNZ07_X_ADDRESS_UPPER_AX                          MAKE_64BIT_MASK(0, 4)    // X address, bits 7-4
#define LM15SGFNZ07_X_ADDRESS_UPPER_AX_SHIFT                    0

/* Y address (lower) */
#define LM15SGFNZ07_Y_ADDRESS_LOWER                             0x02
#define LM15SGFNZ07_Y_ADDRESS_LOWER_AY                          MAKE_64BIT_MASK(0, 4)    // RAM Y address, bits 3-0
#define LM15SGFNZ07_Y_ADDRESS_LOWER_AY_SHIFT                    0

/* Y address (upper) */
#define LM15SGFNZ07_Y_ADDRESS_UPPER                             0x03
#define LM15SGFNZ07_Y_ADDRESS_UPPER_AY                          MAKE_64BIT_MASK(0, 4)    // RAM Y address, bits 7-4
#define LM15SGFNZ07_Y_ADDRESS_UPPER_AY_SHIFT                    0

/* Display start line set (lower) */
#define LM15SGFNZ07_DISPLAY_START_LINE_LOWER                    0x04
#define LM15SGFNZ07_DISPLAY_START_LINE_LOWER_LA                 MAKE_64BIT_MASK(0, 4)    // RAM Y address corresponding to scan start line of common driver, bits 3-0
#define LM15SGFNZ07_DISPLAY_START_LINE_LOWER_LA_SHIFT           0

/* Display start line set (upper) */
#define LM15SGFNZ07_DISPLAY_START_LINE_UPPER                    0x05
#define LM15SGFNZ07_DISPLAY_START_LINE_UPPER_LA                 MAKE_64BIT_MASK(0, 4)    // RAM Y address corresponding to scan start line of common driver, bits 7-4
#define LM15SGFNZ07_DISPLAY_START_LINE_UPPER_LA_SHIFT           0

/* N line inversion set (lower) */
#define LM15SGFNZ07_N_LINE_INVERSION_LOWER                      0x06
#define LM15SGFNZ07_N_LINE_INVERSION_LOWER_N                    MAKE_64BIT_MASK(0, 4)    // Quantity setting of line inversion, bits 3-0
#define LM15SGFNZ07_N_LINE_INVERSION_LOWER_N_SHIFT              0

/* N line inversion set (upper) */
#define LM15SGFNZ07_N_LINE_INVERSION_UPPER                      0x07
#define LM15SGFNZ07_N_LINE_INVERSION_UPPER_N                    MAKE_64BIT_MASK(0, 4)    // Quantity setting of line inversion, bits 7-4
#define LM15SGFNZ07_N_LINE_INVERSION_UPPER_N_SHIFT              0

/* Display control (1) */
#define LM15SGFNZ07_DISPLAY_CONTROL_1                           0x08
#define LM15SGFNZ07_DISPLAY_CONTROL_1_ON_OFF                    BIT(0)                   // Display ON/OFF control
#define LM15SGFNZ07_DISPLAY_CONTROL_1_ON_OFF_SHIFT              0
#define LM15SGFNZ07_DISPLAY_CONTROL_1_ALLON                     BIT(1)                   // All on
#define LM15SGFNZ07_DISPLAY_CONTROL_1_ALLON_SHIFT               1
#define LM15SGFNZ07_DISPLAY_CONTROL_1_MON                       BIT(2)                   // BW/gradation display
#define LM15SGFNZ07_DISPLAY_CONTROL_1_MON_SHIFT                 2
#define LM15SGFNZ07_DISPLAY_CONTROL_1_SHIFT                     BIT(3)                   // Common shift direction set
#define LM15SGFNZ07_DISPLAY_CONTROL_1_SHIFT_SHIFT               3

/* Display control (2) */
#define LM15SGFNZ07_DISPLAY_CONTROL_2                           0x09
#define LM15SGFNZ07_DISPLAY_CONTROL_2_REF                       BIT(0)                   // Segment positive / negative
#define LM15SGFNZ07_DISPLAY_CONTROL_2_REF_SHIFT                 0
#define LM15SGFNZ07_DISPLAY_CONTROL_2_SWAP                      BIT(1)                   // Display data swap
#define LM15SGFNZ07_DISPLAY_CONTROL_2_SWAP_SHIFT                1
#define LM15SGFNZ07_DISPLAY_CONTROL_2_NLIN                      BIT(2)                   // N line inversion ON/OFF
#define LM15SGFNZ07_DISPLAY_CONTROL_2_NLIN_SHIFT                2
#define LM15SGFNZ07_DISPLAY_CONTROL_2_REV                       BIT(3)                   // Display positive / negative
#define LM15SGFNZ07_DISPLAY_CONTROL_2_REV_SHIFT                 3

/* Increment control */
#define LM15SGFNZ07_INCREMENT_CONTROL                           0x0A
#define LM15SGFNZ07_INCREMENT_CONTROL_AXI                       BIT(0)                   // X increment
#define LM15SGFNZ07_INCREMENT_CONTROL_AXI_SHIFT                 0
#define LM15SGFNZ07_INCREMENT_CONTROL_AYI                       BIT(1)                   // Y increment
#define LM15SGFNZ07_INCREMENT_CONTROL_AYI_SHIFT                 1
#define LM15SGFNZ07_INCREMENT_CONTROL_AIM                       BIT(2)                   // Increment timing selection
#define LM15SGFNZ07_INCREMENT_CONTROL_AIM_SHIFT                 2
#define LM15SGFNZ07_INCREMENT_CONTROL_WIN                       BIT(3)                   // Window selection
#define LM15SGFNZ07_INCREMENT_CONTROL_WIN_SHIFT                 3

/* Power control */
#define LM15SGFNZ07_POWER_CONTROL                               0x0B
#define LM15SGFNZ07_POWER_CONTROL_ACL                           BIT(0)                   // Reset
#define LM15SGFNZ07_POWER_CONTROL_ACL_SHIFT                     0
#define LM15SGFNZ07_POWER_CONTROL_DCON                          BIT(1)                   // Boosting circuit ON
#define LM15SGFNZ07_POWER_CONTROL_DCON_SHIFT                    1
#define LM15SGFNZ07_POWER_CONTROL_HALT                          BIT(2)                   // Power save
#define LM15SGFNZ07_POWER_CONTROL_HALT_SHIFT                    2
#define LM15SGFNZ07_POWER_CONTROL_AMPON                         BIT(3)                   // Internal OP Amp. ON
#define LM15SGFNZ07_POWER_CONTROL_AMPON_SHIFT                   3

/* LCD duty set */
#define LM15SGFNZ07_LCD_DUTY                                    0x0C
#define LM15SGFNZ07_LCD_DUTY_DS                                 MAKE_64BIT_MASK(0, 4)    // LCD driver duty ratio set
#define LM15SGFNZ07_LCD_DUTY_DS_SHIFT                           0

/* Boosting coefficient set */
#define LM15SGFNZ07_BOOSTING_COEFFICIENT                        0x0D
#define LM15SGFNZ07_BOOSTING_COEFFICIENT_VU                     MAKE_64BIT_MASK(0, 3)    // Boosting times set
#define LM15SGFNZ07_BOOSTING_COEFFICIENT_VU_SHIFT               0

/* Bias ratio set */
#define LM15SGFNZ07_BIAS_RATIO                                  0x0E
#define LM15SGFNZ07_BIAS_RATIO_B                                MAKE_64BIT_MASK(0, 3)    // LCD drive bias set
#define LM15SGFNZ07_BIAS_RATIO_B_SHIFT                          0
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_9                       0x0
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_8                       0x1
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_7                       0x2
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_6                       0x3
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_5                       0x4
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_10                      0x5
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_11                      0x6
#define LM15SGFNZ07_BIAS_RATIO_B_BIAS_1_12                      0x7

/* RE register set */
#define LM15SGFNZ07_RE_REGISTER                                 0x0F
#define LM15SGFNZ07_RE_REGISTER_RE                              MAKE_64BIT_MASK(0, 3)    // RE flag set
#define LM15SGFNZ07_RE_REGISTER_RE_SHIFT                        0
#define LM15SGFNZ07_RE_REGISTER_TST                             BIT(3)                   // TST
#define LM15SGFNZ07_RE_REGISTER_TST_SHIFT                       3

/* Gradation palette R0/R8 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER               0x10
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER_PR0           MAKE_64BIT_MASK(0, 4)    // Gradation palette R0 or R8, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_LOWER_PR0_SHIFT     0

/* Gradation palette R0/R8 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER               0x11
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER_PR0           BIT(0)                   // Gradation palette R0 or R8, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R0_R8_UPPER_PR0_SHIFT     0

/* Gradation palette R1/R9 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER               0x12
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER_PR1           MAKE_64BIT_MASK(0, 4)    // Gradation palette R1 or R9, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_LOWER_PR1_SHIFT     0

/* Gradation palette R1/R9 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER               0x13
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER_PR1           BIT(0)                   // Gradation palette R1 or R9, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R1_R9_UPPER_PR1_SHIFT     0

/* Gradation palette R2/R10 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER              0x14
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER_PR2          MAKE_64BIT_MASK(0, 4)    // Gradation palette R2 or R10, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_LOWER_PR2_SHIFT    0

/* Gradation palette R2/R10 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER              0x15
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER_PR2          BIT(0)                   // Gradation palette R2 or R10, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R2_R10_UPPER_PR2_SHIFT    0

/* Gradation palette R3/R11 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER              0x16
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER_PR3          MAKE_64BIT_MASK(0, 4)    // Gradation palette R3 or R11, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_LOWER_PR3_SHIFT    0

/* Gradation palette R3/R11 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER              0x17
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER_PR3          BIT(0)                   // Gradation palette R3 or R11, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R3_R11_UPPER_PR3_SHIFT    0

/* Gradation palette R4/R12 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER              0x18
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER_PR4          MAKE_64BIT_MASK(0, 4)    // Gradation palette R4 or R12, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_LOWER_PR4_SHIFT    0

/* Gradation palette R4/R12 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER              0x19
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER_PR4          BIT(0)                   // Gradation palette R4 or R12, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R4_R12_UPPER_PR4_SHIFT    0

/* Gradation palette R5/R13 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER              0x1A
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER_PR5          MAKE_64BIT_MASK(0, 4)    // Gradation palette R5 or R13, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_LOWER_PR5_SHIFT    0

/* Gradation palette R5/R13 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER              0x1B
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER_PR5          BIT(0)                   // Gradation palette R5 or R13, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R5_R13_UPPER_PR5_SHIFT    0

/* Gradation palette R6/R14 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER              0x1C
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER_PR6          MAKE_64BIT_MASK(0, 4)    // Gradation palette R6 or R14, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_LOWER_PR6_SHIFT    0

/* Gradation palette R6/R14 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER              0x1D
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER_PR6          BIT(0)                   // Gradation palette R6 or R14, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R6_R14_UPPER_PR6_SHIFT    0

/* Gradation palette R7/R15 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER              0x20
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER_PR7          MAKE_64BIT_MASK(0, 4)    // Gradation palette R7 or R15, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_LOWER_PR7_SHIFT    0

/* Gradation palette R7/R15 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER              0x21
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER_PR7          BIT(0)                   // Gradation palette R7 or R15, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_R7_R15_UPPER_PR7_SHIFT    0

/* Gradation palette G0/G8 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER               0x22
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER_PG0           MAKE_64BIT_MASK(0, 4)    // Gradation palette G0 or G8, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_LOWER_PG0_SHIFT     0

/* Gradation palette G0/G8 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER               0x23
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER_PG0           BIT(0)                   // Gradation palette G0 or G8, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G0_G8_UPPER_PG0_SHIFT     0

/* Gradation palette G1/G9 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER               0x24
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER_PG1           MAKE_64BIT_MASK(0, 4)    // Gradation palette G1 or G9, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_LOWER_PG1_SHIFT     0

/* Gradation palette G1/G9 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER               0x25
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER_PG1           BIT(0)                   // Gradation palette G1 or G9, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G1_G9_UPPER_PG1_SHIFT     0

/* Gradation palette G2/G10 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER              0x26
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER_PG2          MAKE_64BIT_MASK(0, 4)    // Gradation palette G2 or G10, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_LOWER_PG2_SHIFT    0

/* Gradation palette G2/G10 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER              0x27
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER_PG2          BIT(0)                   // Gradation palette G2 or G10, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G2_G10_UPPER_PG2_SHIFT    0

/* Gradation palette G3/G11 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER              0x28
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER_PG3          MAKE_64BIT_MASK(0, 4)    // Gradation palette G3 or G11, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_LOWER_PG3_SHIFT    0

/* Gradation palette G3/G11 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER              0x29
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER_PG3          BIT(0)                   // Gradation palette G3 or G11, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G3_G11_UPPER_PG3_SHIFT    0

/* Gradation palette G4/G12 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER              0x2A
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER_PG4          MAKE_64BIT_MASK(0, 4)    // Gradation palette G4 or G12, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_LOWER_PG4_SHIFT    0

/* Gradation palette G4/G12 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER              0x2B
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER_PG4          BIT(0)                   // Gradation palette G4 or G12, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G4_G12_UPPER_PG4_SHIFT    0

/* Gradation palette G5/G13 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER              0x2C
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER_PG5          MAKE_64BIT_MASK(0, 4)    // Gradation palette G5 or G13, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_LOWER_PG5_SHIFT    0

/* Gradation palette G5/G13 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER              0x2D
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER_PG5          BIT(0)                   // Gradation palette G5 or G13, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G5_G13_UPPER_PG5_SHIFT    0

/* Gradation palette G6/G14 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER              0x30
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER_PG6          MAKE_64BIT_MASK(0, 4)    // Gradation palette G6 or G14, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_LOWER_PG6_SHIFT    0

/* Gradation palette G6/G14 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER              0x31
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER_PG6          BIT(0)                   // Gradation palette G6 or G14, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G6_G14_UPPER_PG6_SHIFT    0

/* Gradation palette G7/G15 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER              0x32
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER_PG7          MAKE_64BIT_MASK(0, 4)    // Gradation palette G7 or G15, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_LOWER_PG7_SHIFT    0

/* Gradation palette G7/G15 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER              0x33
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER_PG7          BIT(0)                   // Gradation palette G7 or G15, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_G7_G15_UPPER_PG7_SHIFT    0

/* Gradation palette B0/B8 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER               0x34
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER_PB0           MAKE_64BIT_MASK(0, 4)    // Gradation palette B0 or B8, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_LOWER_PB0_SHIFT     0

/* Gradation palette B0/B8 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER               0x35
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER_PB0           BIT(0)                   // Gradation palette B0 or B8, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B0_B8_UPPER_PB0_SHIFT     0

/* Gradation palette B1/B9 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER               0x36
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER_PB1           MAKE_64BIT_MASK(0, 4)    // Gradation palette B1 or B9, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_LOWER_PB1_SHIFT     0

/* Gradation palette B1/B9 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER               0x37
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER_PB1           BIT(0)                   // Gradation palette B1 or B9, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B1_B9_UPPER_PB1_SHIFT     0

/* Gradation palette B2/B10 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER              0x38
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER_PB2          MAKE_64BIT_MASK(0, 4)    // Gradation palette B2 or B10, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_LOWER_PB2_SHIFT    0

/* Gradation palette B2/B10 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER              0x39
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER_PB2          BIT(0)                   // Gradation palette B2 or B10, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B2_B10_UPPER_PB2_SHIFT    0

/* Gradation palette B3/B11 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER              0x3A
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER_PB3          MAKE_64BIT_MASK(0, 4)    // Gradation palette B3 or B11, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_LOWER_PB3_SHIFT    0

/* Gradation palette B3/B11 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER              0x3B
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER_PB3          BIT(0)                   // Gradation palette B3 or B11, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B3_B11_UPPER_PB3_SHIFT    0

/* Gradation palette B4/B12 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER              0x3C
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER_PB4          MAKE_64BIT_MASK(0, 4)    // Gradation palette B4 or B12, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_LOWER_PB4_SHIFT    0

/* Gradation palette B4/B12 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER              0x3D
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER_PB4          BIT(0)                   // Gradation palette B4 or B12, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B4_B12_UPPER_PB4_SHIFT    0

/* Gradation palette B5/B13 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER              0x40
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER_PB5          MAKE_64BIT_MASK(0, 4)    // Gradation palette B5 or B13, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_LOWER_PB5_SHIFT    0

/* Gradation palette B5/B13 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER              0x41
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER_PB5          BIT(0)                   // Gradation palette B5 or B13, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B5_B13_UPPER_PB5_SHIFT    0

/* Gradation palette B6/B14 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER              0x42
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER_PB6          MAKE_64BIT_MASK(0, 4)    // Gradation palette B6 or B14, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_LOWER_PB6_SHIFT    0

/* Gradation palette B6/B14 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER              0x43
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER_PB6          BIT(0)                   // Gradation palette B6 or B14, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B6_B14_UPPER_PB6_SHIFT    0

/* Gradation palette B7/B15 set (lower) */
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER              0x44
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER_PB7          MAKE_64BIT_MASK(0, 4)    // Gradation palette B7 or B15, bits 3-0
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_LOWER_PB7_SHIFT    0

/* Gradation palette B7/B15 set (upper) */
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER              0x45
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER_PB7          BIT(0)                   // Gradation palette B7 or B15, bit 4
#define LM15SGFNZ07_GRADATION_PALETTE_B7_B15_UPPER_PB7_SHIFT    0

/* Display start command set */
#define LM15SGFNZ07_DISPLAY_START_COMMAND                       0x46
#define LM15SGFNZ07_DISPLAY_START_COMMAND_SC                    MAKE_64BIT_MASK(0, 4)    // Common driver scan start set
#define LM15SGFNZ07_DISPLAY_START_COMMAND_SC_SHIFT              0

/* Display signal output set */
#define LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT                       0x47
#define LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON                   BIT(0)                   // Control of outputs status of CKL, CL, FLM, FR
#define LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_SHIFT             0
#define LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_LOW               0x0
#define LM15SGFNZ07_DISPLAY_SIGNAL_OUTPUT_SON_HIGH              0x1

/* Display selection control */
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL                   0x48
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC2              BIT(0)                   // Boost clock control
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC2_SHIFT        0
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC1              BIT(1)                   // Boost clock control
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_FDC1_SHIFT        1
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_C256              BIT(2)                   // 256 color Mode ON/OFF
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_C256_SHIFT        2
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM               BIT(3)                   // Variable 16 / fixed 8 gray mode selection
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_SHIFT         3
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_VARIABLE      0x0
#define LM15SGFNZ07_DISPLAY_SELECTION_CONTROL_PWM_FIXED         0x8

/* RAM data length */
#define LM15SGFNZ07_RAM_DATA_LENGTH                             0x49
#define LM15SGFNZ07_RAM_DATA_LENGTH_WLS                         BIT(0)                   // RAM access length 8/16 bit
#define LM15SGFNZ07_RAM_DATA_LENGTH_WLS_SHIFT                   0
#define LM15SGFNZ07_RAM_DATA_LENGTH_WLS_8BIT                    0x0
#define LM15SGFNZ07_RAM_DATA_LENGTH_WLS_16BIT                   0x1
#define LM15SGFNZ07_RAM_DATA_LENGTH_CKS                         BIT(1)                   // Oscillator selection
#define LM15SGFNZ07_RAM_DATA_LENGTH_CKS_SHIFT                   1
#define LM15SGFNZ07_RAM_DATA_LENGTH_ABS                         BIT(2)                   // Effective 12 bit RAM selection
#define LM15SGFNZ07_RAM_DATA_LENGTH_ABS_SHIFT                   2
#define LM15SGFNZ07_RAM_DATA_LENGTH_HSW                         BIT(3)                   // High speed write in at 8 bit access mode
#define LM15SGFNZ07_RAM_DATA_LENGTH_HSW_SHIFT                   3

/* Electric volume control (lower) */
#define LM15SGFNZ07_ELECTRIC_VOLUME_LOWER                       0x4A
#define LM15SGFNZ07_ELECTRIC_VOLUME_LOWER_DV                    MAKE_64BIT_MASK(0, 4)    // Electric volume, bits 3-0
#define LM15SGFNZ07_ELECTRIC_VOLUME_LOWER_DV_SHIFT              0

/* Electric volume control (upper) */
#define LM15SGFNZ07_ELECTRIC_VOLUME_UPPER                       0x4B
#define LM15SGFNZ07_ELECTRIC_VOLUME_UPPER_DV                    MAKE_64BIT_MASK(0, 3)    // Electric volume, bits 6-4
#define LM15SGFNZ07_ELECTRIC_VOLUME_UPPER_DV_SHIFT              0

/* Address set for internal address reading */
#define LM15SGFNZ07_INTERNAL_ADDRESS                            0x4C
#define LM15SGFNZ07_INTERNAL_ADDRESS_ADDRESS                    MAKE_64BIT_MASK(0, 4)    // Address for register read
#define LM15SGFNZ07_INTERNAL_ADDRESS_ADDRESS_SHIFT              0

/* Oscillator Rf control */
#define LM15SGFNZ07_OSCILLATOR_RF_CONTROL                       0x4D
#define LM15SGFNZ07_OSCILLATOR_RF_CONTROL_RF                    MAKE_64BIT_MASK(0, 3)    // RF oscillator Rf selection
#define LM15SGFNZ07_OSCILLATOR_RF_CONTROL_RF_SHIFT              0

/* Discharge */
#define LM15SGFNZ07_DISCHARGE                                   0x4E
#define LM15SGFNZ07_DISCHARGE_DIS                               BIT(0)                   // Cap. of VLCD, V1-V4 discharge
#define LM15SGFNZ07_DISCHARGE_DIS_SHIFT                         0

/* Window end X address set (lower) */
#define LM15SGFNZ07_WINDOW_END_X_LOWER                          0x50
#define LM15SGFNZ07_WINDOW_END_X_LOWER_EX                       MAKE_64BIT_MASK(0, 4)    // X end address under window mode, bits 3-0
#define LM15SGFNZ07_WINDOW_END_X_LOWER_EX_SHIFT                 0

/* Window end X address set (upper) */
#define LM15SGFNZ07_WINDOW_END_X_UPPER                          0x51
#define LM15SGFNZ07_WINDOW_END_X_UPPER_EX                       MAKE_64BIT_MASK(0, 4)    // X end address under window mode, bits 7-4
#define LM15SGFNZ07_WINDOW_END_X_UPPER_EX_SHIFT                 0

/* Window end Y address set (lower) */
#define LM15SGFNZ07_WINDOW_END_Y_LOWER                          0x52
#define LM15SGFNZ07_WINDOW_END_Y_LOWER_EY                       MAKE_64BIT_MASK(0, 4)    // Y end address under window mode, bits 3-0
#define LM15SGFNZ07_WINDOW_END_Y_LOWER_EY_SHIFT                 0

/* Window end Y address set (upper) */
#define LM15SGFNZ07_WINDOW_END_Y_UPPER                          0x53
#define LM15SGFNZ07_WINDOW_END_Y_UPPER_EY                       MAKE_64BIT_MASK(0, 4)    // Y end address under window mode, bits 7-4
#define LM15SGFNZ07_WINDOW_END_Y_UPPER_EY_SHIFT                 0

/* Line inversion start address (lower) */
#define LM15SGFNZ07_LINE_INVERSION_START_LOWER                  0x54
#define LM15SGFNZ07_LINE_INVERSION_START_LOWER_LS               MAKE_64BIT_MASK(0, 4)    // Start line address set under line inversion mode, bits 3-0
#define LM15SGFNZ07_LINE_INVERSION_START_LOWER_LS_SHIFT         0

/* Line inversion start address (upper) */
#define LM15SGFNZ07_LINE_INVERSION_START_UPPER                  0x55
#define LM15SGFNZ07_LINE_INVERSION_START_UPPER_LS               MAKE_64BIT_MASK(0, 4)    // Start line address set under line inversion mode, bits 7-4
#define LM15SGFNZ07_LINE_INVERSION_START_UPPER_LS_SHIFT         0

/* Line inversion end address (lower) */
#define LM15SGFNZ07_LINE_INVERSION_END_LOWER                    0x56
#define LM15SGFNZ07_LINE_INVERSION_END_LOWER_LE                 MAKE_64BIT_MASK(0, 4)    // End line address set under line inversion mode, bits 3-0
#define LM15SGFNZ07_LINE_INVERSION_END_LOWER_LE_SHIFT           0

/* Line inversion end address (upper) */
#define LM15SGFNZ07_LINE_INVERSION_END_UPPER                    0x57
#define LM15SGFNZ07_LINE_INVERSION_END_UPPER_LE                 MAKE_64BIT_MASK(0, 4)    // End line address set under line inversion mode, bits 7-4
#define LM15SGFNZ07_LINE_INVERSION_END_UPPER_LE_SHIFT           0

/* Line inversion control */
#define LM15SGFNZ07_LINE_INVERSION_CONTROL                      0x58
#define LM15SGFNZ07_LINE_INVERSION_CONTROL_LREV                 BIT(0)                   // Line inversion ON/OFF
#define LM15SGFNZ07_LINE_INVERSION_CONTROL_LREV_SHIFT           0
#define LM15SGFNZ07_LINE_INVERSION_CONTROL_BT                   BIT(1)                   // Blink type set
#define LM15SGFNZ07_LINE_INVERSION_CONTROL_BT_SHIFT             1

/* Gradation palette setting selection */
#define LM15SGFNZ07_GRADATION_PALETTE_SELECTION                 0x59
#define LM15SGFNZ07_GRADATION_PALETTE_SELECTION_PS              BIT(0)                   // Upper/lower 8 gradation palette
#define LM15SGFNZ07_GRADATION_PALETTE_SELECTION_PS_SHIFT        0

/* PWM mode control */
#define LM15SGFNZ07_PWM_MODE_CONTROL                            0x5A
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMC                       BIT(0)                   // PWM mode selection
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMC_SHIFT                 0
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMB                       BIT(1)                   // PWM mode selection
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMB_SHIFT                 1
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMA                       BIT(2)                   // PWM mode selection
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMA_SHIFT                 2
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMS                       BIT(3)                   // PWM mode selection
#define LM15SGFNZ07_PWM_MODE_CONTROL_PWMS_SHIFT                 3

extern const DebugRegs lm15sgfnz07_debug_regs;
