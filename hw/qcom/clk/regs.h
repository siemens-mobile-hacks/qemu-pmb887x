#pragma once

#include "qemu/debug-regs.h"

// CLK
// Clock and reset control: PLLs, ARM and bus clock, module clocks
#define CLK_IO_SIZE                                     0x00000198
/* The boot firmware writes 0x0E */
#define CLK_UNK4                                        0x04

/* Writing 1 resets the USB core; the firmware stops the USB clocks around it */
#define CLK_USB_RESET                                   0x08

/* PLL0 mode */
#define CLK_PLL0_MODE                                   0x0C
#define CLK_PLL0_MODE_PLL_OUTCTRL                       (1 << 0)         // Enables the output
#define CLK_PLL0_MODE_PLL_OUTCTRL_SHIFT                 0
#define CLK_PLL0_MODE_PLL_BYPASSNL                      (1 << 1)         // 0 bypasses the PLL
#define CLK_PLL0_MODE_PLL_BYPASSNL_SHIFT                1
#define CLK_PLL0_MODE_PLL_RESET_N                       (1 << 2)         // 0 resets the digital part
#define CLK_PLL0_MODE_PLL_RESET_N_SHIFT                 2
#define CLK_PLL0_MODE_PLL_PLLTEST                       (1 << 3)         // Test mode
#define CLK_PLL0_MODE_PLL_PLLTEST_SHIFT                 3
#define CLK_PLL0_MODE_PLL_PRE_DIV                       (0xF << 4)       // Input divider minus 1
#define CLK_PLL0_MODE_PLL_PRE_DIV_SHIFT                 4

/* PLL0 ratio */
#define CLK_PLL0_LMN                                    0x10
#define CLK_PLL0_LMN_L                                  (0xF << 0)
#define CLK_PLL0_LMN_L_SHIFT                            0
#define CLK_PLL0_LMN_N                                  (0xFFF << 4)
#define CLK_PLL0_LMN_N_SHIFT                            4
#define CLK_PLL0_LMN_M                                  (0xFFF << 16)
#define CLK_PLL0_LMN_M_SHIFT                            16

/* Set up together with PLL0 */
#define CLK_UNK14                                       0x14

/* Set up together with PLL0 */
#define CLK_UNK18                                       0x18

#define CLK_UNK1C                                       0x1C

/* PLL1 mode */
#define CLK_PLL1_MODE                                   0x30
#define CLK_PLL1_MODE_PLL_OUTCTRL                       (1 << 0)         // Enables the output
#define CLK_PLL1_MODE_PLL_OUTCTRL_SHIFT                 0
#define CLK_PLL1_MODE_PLL_BYPASSNL                      (1 << 1)         // 0 bypasses the PLL
#define CLK_PLL1_MODE_PLL_BYPASSNL_SHIFT                1
#define CLK_PLL1_MODE_PLL_RESET_N                       (1 << 2)         // 0 resets the digital part
#define CLK_PLL1_MODE_PLL_RESET_N_SHIFT                 2
#define CLK_PLL1_MODE_PLL_PLLTEST                       (1 << 3)         // Test mode
#define CLK_PLL1_MODE_PLL_PLLTEST_SHIFT                 3
#define CLK_PLL1_MODE_PLL_PRE_DIV                       (0xF << 4)       // Input divider minus 1
#define CLK_PLL1_MODE_PLL_PRE_DIV_SHIFT                 4

/* PLL1 ratio */
#define CLK_PLL1_LMN                                    0x34
#define CLK_PLL1_LMN_L                                  (0xF << 0)
#define CLK_PLL1_LMN_L_SHIFT                            0
#define CLK_PLL1_LMN_N                                  (0xFFF << 4)
#define CLK_PLL1_LMN_N_SHIFT                            4
#define CLK_PLL1_LMN_M                                  (0xFFF << 16)
#define CLK_PLL1_LMN_M_SHIFT                            16

/* Set up together with PLL1 */
#define CLK_UNK38                                       0x38

/* Set up together with PLL1 */
#define CLK_UNK3C                                       0x3C

#define CLK_UNK40                                       0x40

/* Set up together with ANALOG_CLK_0 and ANALOG_CLK_1; the firmware writes 0 and then 0x91 */
#define CLK_UNK74                                       0x74

/* Clock of the analog part (inferred): 0x190 after the start; low bits 0x10 for WCDMA, 0x12 for GSM */
#define CLK_ANALOG_CLK_0                                0x78
#define CLK_ANALOG_CLK_0_UNK4                           (1 << 4)         // Cleared before a change
#define CLK_ANALOG_CLK_0_UNK4_SHIFT                     4

/* Clock of the analog part (inferred): 0x190 for WCDMA, 0x192 for GSM, 0x1B3 for GPS, 0 = off */
#define CLK_ANALOG_CLK_1                                0x7C

/* M/N counter of the ARM clock; the firmware always writes 0 */
#define CLK_ARM_CLK_MN                                  0x80
#define CLK_ARM_CLK_MN_NOT_2D                           (0xFFFF << 0)    // One's complement of 2 * D
#define CLK_ARM_CLK_MN_NOT_2D_SHIFT                     0
#define CLK_ARM_CLK_MN_M                                (0xFFFFU << 16)  // M
#define CLK_ARM_CLK_MN_M_SHIFT                          16

/* Source and divider of the ARM clock */
#define CLK_ARM_CLK_DIV                                 0x84
#define CLK_ARM_CLK_DIV_SOURCE_A                        (0x3 << 2)       // Clock source
#define CLK_ARM_CLK_DIV_SOURCE_A_SHIFT                  2
#define CLK_ARM_CLK_DIV_SOURCE_A_TCXO                   0x0
#define CLK_ARM_CLK_DIV_SOURCE_A_PLL0                   0x4
#define CLK_ARM_CLK_DIV_SOURCE_A_PLL1                   0x8
#define CLK_ARM_CLK_DIV_DIVIDER_A                       (0x3 << 4)       // Clock divider minus 1; the firmware uses 0, 1 and 3
#define CLK_ARM_CLK_DIV_DIVIDER_A_SHIFT                 4
#define CLK_ARM_CLK_DIV_MN_EN                           (0x3 << 6)       // M/N counter: 3 = on, 0 = off
#define CLK_ARM_CLK_DIV_MN_EN_SHIFT                     6
#define CLK_ARM_CLK_DIV_SOURCE_B                        (0x3 << 10)      // Second copy of SOURCE_A
#define CLK_ARM_CLK_DIV_SOURCE_B_SHIFT                  10
#define CLK_ARM_CLK_DIV_DIVIDER_B                       (0x3 << 12)      // Second copy of DIVIDER_A
#define CLK_ARM_CLK_DIV_DIVIDER_B_SHIFT                 12
#define CLK_ARM_CLK_DIV_N_M_INV                         (0xFFFFU << 16)  // One's complement of N - M
#define CLK_ARM_CLK_DIV_N_M_INV_SHIFT                   16

/* Writing 1 and then 0 stops the ARM clock until the next interrupt */
#define CLK_ARM_CLK_OFF                                 0x90
#define CLK_ARM_CLK_OFF_ARM                             (1 << 0)
#define CLK_ARM_CLK_OFF_ARM_SHIFT                       0

/* Writing 1 and then 0 applies the clock settings */
#define CLK_ARM_CLK_APPLY                               0x94
#define CLK_ARM_CLK_APPLY_APPLY                         (1 << 0)
#define CLK_ARM_CLK_APPLY_APPLY_SHIFT                   0

/* Divider of the bus clock from the ARM clock */
#define CLK_HCLK_DIV                                    0x98
#define CLK_HCLK_DIV_DIVIDER                            (1 << 0)         // Divider minus 1
#define CLK_HCLK_DIV_DIVIDER_SHIFT                      0

/* M/N counter of the modem DSP clock */
#define CLK_MDSP_CLK_MN                                 0x9C
#define CLK_MDSP_CLK_MN_NOT_2D                          (0xFFFF << 0)    // One's complement of 2 * D
#define CLK_MDSP_CLK_MN_NOT_2D_SHIFT                    0
#define CLK_MDSP_CLK_MN_M                               (0xFFFFU << 16)  // M
#define CLK_MDSP_CLK_MN_M_SHIFT                         16

/* Source and divider of the modem DSP clock */
#define CLK_MDSP_CLK_DIV                                0xA0
#define CLK_MDSP_CLK_DIV_SOURCE_A                       (0x3 << 2)       // Clock source
#define CLK_MDSP_CLK_DIV_SOURCE_A_SHIFT                 2
#define CLK_MDSP_CLK_DIV_SOURCE_A_TCXO                  0x0
#define CLK_MDSP_CLK_DIV_SOURCE_A_PLL0                  0x4
#define CLK_MDSP_CLK_DIV_SOURCE_A_PLL1                  0x8
#define CLK_MDSP_CLK_DIV_DIVIDER_A                      (0x3 << 4)       // Clock divider minus 1
#define CLK_MDSP_CLK_DIV_DIVIDER_A_SHIFT                4
#define CLK_MDSP_CLK_DIV_MN_EN                          (0x3 << 6)       // M/N counter: 3 = on, 0 = off
#define CLK_MDSP_CLK_DIV_MN_EN_SHIFT                    6
#define CLK_MDSP_CLK_DIV_SOURCE_B                       (0x3 << 10)      // Second copy of SOURCE_A
#define CLK_MDSP_CLK_DIV_SOURCE_B_SHIFT                 10
#define CLK_MDSP_CLK_DIV_DIVIDER_B                      (0x3 << 12)      // Second copy of DIVIDER_A
#define CLK_MDSP_CLK_DIV_DIVIDER_B_SHIFT                12
#define CLK_MDSP_CLK_DIV_N_M_INV                        (0xFFFFU << 16)  // One's complement of N - M
#define CLK_MDSP_CLK_DIV_N_M_INV_SHIFT                  16

/* Writing 1 and then 0 applies the clock settings */
#define CLK_MDSP_CLK_APPLY                              0xAC
#define CLK_MDSP_CLK_APPLY_APPLY                        (1 << 0)
#define CLK_MDSP_CLK_APPLY_APPLY_SHIFT                  0

/* M/N counter of the application DSP clock */
#define CLK_ADSP_CLK_MN                                 0xB0

/* Source and divider of the application DSP clock, and the rest of its M/N counter */
#define CLK_ADSP_CLK_DIV                                0xB4
#define CLK_ADSP_CLK_DIV_SOURCE_A                       (0x3 << 2)       // Clock source
#define CLK_ADSP_CLK_DIV_SOURCE_A_SHIFT                 2
#define CLK_ADSP_CLK_DIV_SOURCE_A_TCXO                  0x0
#define CLK_ADSP_CLK_DIV_SOURCE_A_PLL0                  0x4
#define CLK_ADSP_CLK_DIV_SOURCE_A_PLL1                  0x8
#define CLK_ADSP_CLK_DIV_DIVIDER_A                      (0x3 << 4)       // Clock divider: the codes 0, 1 and 2 divide by 1, 2 and 4
#define CLK_ADSP_CLK_DIV_DIVIDER_A_SHIFT                4
#define CLK_ADSP_CLK_DIV_MN_EN                          (0x3 << 6)       // M/N counter: 3 = on, 0 = off
#define CLK_ADSP_CLK_DIV_MN_EN_SHIFT                    6
#define CLK_ADSP_CLK_DIV_SOURCE_B                       (0x3 << 10)      // Second copy of SOURCE_A
#define CLK_ADSP_CLK_DIV_SOURCE_B_SHIFT                 10
#define CLK_ADSP_CLK_DIV_DIVIDER_B                      (0x3 << 12)      // Second copy of DIVIDER_A
#define CLK_ADSP_CLK_DIV_DIVIDER_B_SHIFT                12
#define CLK_ADSP_CLK_DIV_UNK16                          (0xFFFFU << 16)  // Belongs to the M/N counter
#define CLK_ADSP_CLK_DIV_UNK16_SHIFT                    16

/* Writing 1 and then 0 applies the clock settings */
#define CLK_ADSP_CLK_APPLY                              0xC0
#define CLK_ADSP_CLK_APPLY_APPLY                        (1 << 0)
#define CLK_ADSP_CLK_APPLY_APPLY_SHIFT                  0

/* Module clock enable */
#define CLK_MSM_CLK_ENA0                                0x100
#define CLK_MSM_CLK_ENA0_GRP                            (1 << 2)         // Graphics
#define CLK_MSM_CLK_ENA0_GRP_SHIFT                      2
#define CLK_MSM_CLK_ENA0_MMC                            (1 << 4)         // Memory card controller
#define CLK_MSM_CLK_ENA0_MMC_SHIFT                      4
#define CLK_MSM_CLK_ENA0_VIDEO                          (1 << 7)         // Video encoder and decoder
#define CLK_MSM_CLK_ENA0_VIDEO_SHIFT                    7
#define CLK_MSM_CLK_ENA0_CAMERA                         (1 << 8)         // Camera
#define CLK_MSM_CLK_ENA0_CAMERA_SHIFT                   8
#define CLK_MSM_CLK_ENA0_GPS_0                          (1 << 9)         // GPS receiver, together with GPS_1
#define CLK_MSM_CLK_ENA0_GPS_0_SHIFT                    9
#define CLK_MSM_CLK_ENA0_GPS_1                          (1 << 11)        // GPS receiver, together with GPS_0
#define CLK_MSM_CLK_ENA0_GPS_1_SHIFT                    11
#define CLK_MSM_CLK_ENA0_MODEM                          (1 << 12)        // Layer 1 of WCDMA and of GSM, with the system timer of WCDMA
#define CLK_MSM_CLK_ENA0_MODEM_SHIFT                    12
#define CLK_MSM_CLK_ENA0_WCDMA                          (0x3 << 14)      // Layer 1 of WCDMA
#define CLK_MSM_CLK_ENA0_WCDMA_SHIFT                    14
#define CLK_MSM_CLK_ENA0_GSM_MN                         (1 << 16)        // M/N counter of the GSM clock; off while the firmware changes the counter
#define CLK_MSM_CLK_ENA0_GSM_MN_SHIFT                   16
#define CLK_MSM_CLK_ENA0_GSM                            (1 << 17)        // GSM core, together with GSM_MN
#define CLK_MSM_CLK_ENA0_GSM_SHIFT                      17
#define CLK_MSM_CLK_ENA0_MDSP                           (1 << 18)        // Modem DSP
#define CLK_MSM_CLK_ENA0_MDSP_SHIFT                     18
#define CLK_MSM_CLK_ENA0_ADSP                           (1 << 20)        // Application DSP
#define CLK_MSM_CLK_ENA0_ADSP_SHIFT                     20
#define CLK_MSM_CLK_ENA0_CODEC_0                        (0x3 << 22)      // Codec and audio, together with CODEC_1
#define CLK_MSM_CLK_ENA0_CODEC_0_SHIFT                  22
#define CLK_MSM_CLK_ENA0_CODEC_1                        (1 << 25)        // Codec and audio, together with CODEC_0
#define CLK_MSM_CLK_ENA0_CODEC_1_SHIFT                  25
#define CLK_MSM_CLK_ENA0_USB_SCLK                       (1 << 27)        // USB clock
#define CLK_MSM_CLK_ENA0_USB_SCLK_SHIFT                 27
#define CLK_MSM_CLK_ENA0_USB_MCLK                       (1 << 28)        // USB clock
#define CLK_MSM_CLK_ENA0_USB_MCLK_SHIFT                 28
#define CLK_MSM_CLK_ENA0_UART_SBI                       (1 << 29)        // Clock of the UARTs and the SBI
#define CLK_MSM_CLK_ENA0_UART_SBI_SHIFT                 29

/* Module clock enable */
#define CLK_CLK_EN2                                     0x104
#define CLK_CLK_EN2_UNK0                                (1 << 0)
#define CLK_CLK_EN2_UNK0_SHIFT                          0
#define CLK_CLK_EN2_WCDMA_CIPHER                        (1 << 1)         // Ciphering and integrity protection of WCDMA
#define CLK_CLK_EN2_WCDMA_CIPHER_SHIFT                  1
#define CLK_CLK_EN2_UNK2                                (1 << 2)
#define CLK_CLK_EN2_UNK2_SHIFT                          2

#define CLK_UNK108                                      0x108
#define CLK_UNK108_VIDEO_RESET                          (1 << 2)         // Resets the video encoder and decoder
#define CLK_UNK108_VIDEO_RESET_SHIFT                    2

/* The firmware writes 0x3E before it stops the ARM clock for good */
#define CLK_UNK10C                                      0x10C

/* State of the GPS clock */
#define CLK_GPS_CLK_STATUS                              0x110
#define CLK_GPS_CLK_STATUS_STOPPED                      (0x3 << 9)       // 3 = stopped, 0 = running
#define CLK_GPS_CLK_STATUS_STOPPED_SHIFT                9

/* The firmware writes 0xFF0000 before it stops the ARM clock for good */
#define CLK_UNK118                                      0x118

#define CLK_UNK11C                                      0x11C

#define CLK_UNK120                                      0x120

/* M/N counter of the GSM clock */
#define CLK_GSM_CLK_0                                   0x124
#define CLK_GSM_CLK_0_RESET                             (1 << 1)         // Holds the counter in reset
#define CLK_GSM_CLK_0_RESET_SHIFT                       1
#define CLK_GSM_CLK_0_N_INV                             (0xFFFFU << 16)  // One's complement of N, or of 2 * D as in the other counters
#define CLK_GSM_CLK_0_N_INV_SHIFT                       16

/* M/N counter of the GSM clock */
#define CLK_GSM_CLK_1                                   0x128
#define CLK_GSM_CLK_1_N_M_INV                           (0xFFFF << 0)    // One's complement of N - M
#define CLK_GSM_CLK_1_N_M_INV_SHIFT                     0
#define CLK_GSM_CLK_1_M                                 (0xFFFFU << 16)  // M
#define CLK_GSM_CLK_1_M_SHIFT                           16

/* The firmware writes 0 */
#define CLK_UNK12C                                      0x12C

/* The firmware writes 0x1C001 */
#define CLK_UNK130                                      0x130

/* The firmware writes 1 */
#define CLK_UNK134                                      0x134

/* The firmware writes 1 */
#define CLK_UNK138                                      0x138

/* Clocks of the codec and of the PCM interface */
#define CLK_PCM_CLK_CTL                                 0x140
#define CLK_PCM_CLK_CTL_UNK0                            (0x3 << 0)       // 2 for the internal clock; 0 for the external PCM clock of Bluetooth
#define CLK_PCM_CLK_CTL_UNK0_SHIFT                      0
#define CLK_PCM_CLK_CTL_UNK2                            (0x7 << 2)       // Frequency of the codec clock
#define CLK_PCM_CLK_CTL_UNK2_SHIFT                      2
#define CLK_PCM_CLK_CTL_PCM_MN_EN                       (1 << 5)         // Enables the M/N counter
#define CLK_PCM_CLK_CTL_PCM_MN_EN_SHIFT                 5
#define CLK_PCM_CLK_CTL_PCM_MN_DUAL_MODE                (1 << 6)
#define CLK_PCM_CLK_CTL_PCM_MN_DUAL_MODE_SHIFT          6
#define CLK_PCM_CLK_CTL_PCM_MN_RES                      (1 << 7)         // Holds the M/N counter in reset
#define CLK_PCM_CLK_CTL_PCM_MN_RES_SHIFT                7
#define CLK_PCM_CLK_CTL_UNK8                            (0x3 << 8)       // Frequency of the codec clock
#define CLK_PCM_CLK_CTL_UNK8_SHIFT                      8
#define CLK_PCM_CLK_CTL_UNK12                           (0x3F << 12)     // Frequency of the codec clock
#define CLK_PCM_CLK_CTL_UNK12_SHIFT                     12
#define CLK_PCM_CLK_CTL_UNK21                           (0x3 << 21)      // 3 for the external PCM clock of Bluetooth, else 0
#define CLK_PCM_CLK_CTL_UNK21_SHIFT                     21
#define CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL                  (0x7 << 24)      // Clock source of the M/N counter; the camera driver uses 2
#define CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL_SHIFT            24
#define CLK_PCM_CLK_CTL_PCM_MN_SRC_SEL_USB              0x1000000

/* M/N counter */
#define CLK_PCM_MN_CTL0                                 0x144
#define CLK_PCM_MN_CTL0_PCM_MN_NOT_2D                   (0xFFFF << 0)    // One's complement of 2 * D
#define CLK_PCM_MN_CTL0_PCM_MN_NOT_2D_SHIFT             0
#define CLK_PCM_MN_CTL0_PCM_MN_M                        (0x7FFF << 16)   // M
#define CLK_PCM_MN_CTL0_PCM_MN_M_SHIFT                  16

/* M/N counter */
#define CLK_PCM_MN_CTL1                                 0x148
#define CLK_PCM_MN_CTL1_PCM_MN_NOT_N_MINUS_M            (0xFFFFU << 16)  // One's complement of N - M
#define CLK_PCM_MN_CTL1_PCM_MN_NOT_N_MINUS_M_SHIFT      16

/* The firmware writes 0xEFFF0870 for the external PCM clock of Bluetooth */
#define CLK_UNK14C                                      0x14C

/* Source of the GPS clock: 0x400 or 0x402 */
#define CLK_GPS_CLK_SEL                                 0x150
#define CLK_GPS_CLK_SEL_UNK1                            (1 << 1)         // Source
#define CLK_GPS_CLK_SEL_UNK1_SHIFT                      1
#define CLK_GPS_CLK_SEL_UNK10                           (1 << 10)        // Always 1
#define CLK_GPS_CLK_SEL_UNK10_SHIFT                     10

/* Clock source of the UARTs */
#define CLK_UART_CLK_SEL                                0x170
#define CLK_UART_CLK_SEL_SOURCE                         (1 << 0)         // Clock source; the firmware only uses 0
#define CLK_UART_CLK_SEL_SOURCE_SHIFT                   0
#define CLK_UART_CLK_SEL_SOURCE_TCXO                    0x0
#define CLK_UART_CLK_SEL_DIVIDER                        (0x3 << 4)       // Divides the source by 2 ^ DIVIDER (inferred: the firmware uses 2 for TCXO / 4)
#define CLK_UART_CLK_SEL_DIVIDER_SHIFT                  4

/* Clock of the housekeeping ADC (address inferred) */
#define CLK_HKADC_CLK_CTL                               0x174
#define CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL             (1 << 0)         // Clock source
#define CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_SHIFT       0
#define CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_TCXO        0x0
#define CLK_HKADC_CLK_CTL_HKADC_CLK_SRC_SEL_USB_XTAL    0x1
#define CLK_HKADC_CLK_CTL_UNK2                          (1 << 2)         // Set by the boot firmware, 0 in AMSS; probably a bit of the divider
#define CLK_HKADC_CLK_CTL_UNK2_SHIFT                    2
#define CLK_HKADC_CLK_CTL_EN                            (1 << 4)         // Clock enable
#define CLK_HKADC_CLK_CTL_EN_SHIFT                      4

/* The firmware writes 6 */
#define CLK_UNK178                                      0x178

/* The firmware writes 0 */
#define CLK_UNK17C                                      0x17C

/* The firmware writes 2 */
#define CLK_UNK180                                      0x180

/* The firmware writes 2 */
#define CLK_UNK184                                      0x184

/* Clock output on GPIO19 (address inferred from the camera driver) */
#define CLK_GP_CLK_CTL                                  0x188
#define CLK_GP_CLK_CTL_GP_CLK_SRC_SEL                   (1 << 0)         // Clock source
#define CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_SHIFT             0
#define CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_MFI               0x0
#define CLK_GP_CLK_CTL_GP_CLK_SRC_SEL_PCM_MN            0x1
#define CLK_GP_CLK_CTL_GP_CLK_SRC_EN                    (1 << 4)         // Enables the output
#define CLK_GP_CLK_CTL_GP_CLK_SRC_EN_SHIFT              4

/* The firmware writes 0 */
#define CLK_UNK18C                                      0x18C

#define CLK_UNK190                                      0x190

/* The firmware writes 1 */
#define CLK_UNK194                                      0x194

extern const DebugRegs qcom_clk_debug_regs;
