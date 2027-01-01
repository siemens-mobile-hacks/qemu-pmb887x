#pragma once

#include "qemu/debug-regs.h"

// CONFIG
// OMAP5910 configuration registers (SPRU671 section 15)
#define CONFIG_IO_SIZE                                                      0x00000800
/* Functional multiplexing control 0 */
#define CONFIG_FUNC_MUX_CTRL_0                                              0x00
#define CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_OUT                                (1 << 10)        // Allow AND gating of outputs with the BFAIL/EXT_FIQ pin
#define CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_OUT_SHIFT                          10
#define CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_IN                                 (1 << 11)        // Allow AND gating of inputs with the BFAIL/EXT_FIQ pin
#define CONFIG_FUNC_MUX_CTRL_0_BVLZ_MASK_IN_SHIFT                           11
#define CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_OUT                                 (1 << 12)        // Allow AND gating of outputs with COM_PWR_REQ (GPIO9) and COM_STS (MPUIO3)
#define CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_OUT_SHIFT                           12
#define CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_IN                                  (1 << 13)        // Allow AND gating of inputs with COM_PWR_REQ (GPIO9) and COM_STS (MPUIO3)
#define CONFIG_FUNC_MUX_CTRL_0_PWR_MASK_IN_SHIFT                            13
#define CONFIG_FUNC_MUX_CTRL_0_NRESET_ENABLE                                (1 << 14)        // Allow AND gating of outputs with CHIP_NRESET_OUT
#define CONFIG_FUNC_MUX_CTRL_0_NRESET_ENABLE_SHIFT                          14
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE                                    (1 << 18)        // USB vbus_ctrl input source
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_SHIFT                              18
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_HARDWARE                           0x0
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_MODE_VBUS_CTRL                          0x40000
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL                                    (1 << 19)        // USB insertion/disconnection indication
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_SHIFT                              19
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_DISCONNECTED                       0x0
#define CONFIG_FUNC_MUX_CTRL_0_VBUS_CTRL_INSERTED                           0x80000
#define CONFIG_FUNC_MUX_CTRL_0_LRU_SEL                                      (1 << 20)        // Traffic controller arbitration algorithm; change only while the DSP is in reset
#define CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_SHIFT                                20
#define CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_LRU                                  0x0
#define CONFIG_FUNC_MUX_CTRL_0_LRU_SEL_DYNAMIC                              0x100000
#define CONFIG_FUNC_MUX_CTRL_0_LB_RESET_DISABLE                             (1 << 22)        // Local bus reset from USB_HHC; set when using USB_HHC
#define CONFIG_FUNC_MUX_CTRL_0_LB_RESET_DISABLE_SHIFT                       22
#define CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1                                   (1U << 31)       // chip_nwakeup control
#define CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_SHIFT                             31
#define CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_ULPD                              0x0
#define CONFIG_FUNC_MUX_CTRL_0_CTRL_288_1_STATIC_VALID                      0x80000000

/* Functional multiplexing control 1 */
#define CONFIG_FUNC_MUX_CTRL_1                                              0x04

/* Functional multiplexing control 2 */
#define CONFIG_FUNC_MUX_CTRL_2                                              0x08
#define CONFIG_FUNC_MUX_CTRL_2_IT_OBS                                       (0x7F << 6)      // Interrupt observed on UART3.TX: 0 functional, 1..101 observability
#define CONFIG_FUNC_MUX_CTRL_2_IT_OBS_SHIFT                                 6
#define CONFIG_FUNC_MUX_CTRL_2_DMAREQ_OBS                                   (0x3F << 13)     // DMA request observed on UART3.RX: 0 functional, 1..50 observability
#define CONFIG_FUNC_MUX_CTRL_2_DMAREQ_OBS_SHIFT                             13

/* Compatibility mode control 0 */
#define CONFIG_COMP_MODE_CTRL_0                                             0x0C
#define CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R                        (0xFFFF << 0)    // Write 0xEAEF to enable the configuration bits at offset 0x10 and above
#define CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R_SHIFT                  0
#define CONFIG_COMP_MODE_CTRL_0_CONF_COMPATIBILITY_R_NATIVE_MODE            0xEAEF

/* Functional multiplexing control 3 */
#define CONFIG_FUNC_MUX_CTRL_3                                              0x10

/* Functional multiplexing control 4 */
#define CONFIG_FUNC_MUX_CTRL_4                                              0x14
#define CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_SYNC_R                           (0x7 << 12)      // Multiplexing of the I/O that defaults to MCBSP1.FSX
#define CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_SYNC_R_SHIFT                     12
#define CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_DOUT_R                           (0x7 << 15)      // Multiplexing of the I/O that defaults to MCBSP1.DX
#define CONFIG_FUNC_MUX_CTRL_4_CONF_MCBSP1_DOUT_R_SHIFT                     15
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_EXCLK_R                             (0x7 << 21)      // Multiplexing of the I/O that defaults to CAM.EXCLK
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_EXCLK_R_SHIFT                       21
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_LCLK_R                              (0x7 << 24)      // Multiplexing of the I/O that defaults to CAM.LCLK
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_LCLK_R_SHIFT                        24
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_D_7_R                               (0x7 << 27)      // Multiplexing of the I/O that defaults to CAM.D[7]
#define CONFIG_FUNC_MUX_CTRL_4_CONF_CAM_D_7_R_SHIFT                         27

/* Functional multiplexing control 5 */
#define CONFIG_FUNC_MUX_CTRL_5                                              0x18
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_6_R                               (0x7 << 0)       // Multiplexing of the I/O that defaults to CAM.D[6]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_6_R_SHIFT                         0
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_5_R                               (0x7 << 3)       // Multiplexing of the I/O that defaults to CAM.D[5]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_5_R_SHIFT                         3
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_4_R                               (0x7 << 6)       // Multiplexing of the I/O that defaults to CAM.D[4]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_4_R_SHIFT                         6
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_3_R                               (0x7 << 9)       // Multiplexing of the I/O that defaults to CAM.D[3]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_3_R_SHIFT                         9
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_2_R                               (0x7 << 12)      // Multiplexing of the I/O that defaults to CAM.D[2]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_2_R_SHIFT                         12
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_1_R                               (0x7 << 15)      // Multiplexing of the I/O that defaults to CAM.D[1]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_1_R_SHIFT                         15
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_0_R                               (0x7 << 18)      // Multiplexing of the I/O that defaults to CAM.D[0]
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_D_0_R_SHIFT                         18
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_VS_R                                (0x7 << 21)      // Multiplexing of the I/O that defaults to CAM.VS
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_VS_R_SHIFT                          21
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_HS_R                                (0x7 << 24)      // Multiplexing of the I/O that defaults to CAM.HS
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_HS_R_SHIFT                          24
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_RSTZ_R                              (0x7 << 27)      // Multiplexing of the I/O that defaults to CAM.RSTZ
#define CONFIG_FUNC_MUX_CTRL_5_CONF_CAM_RSTZ_R_SHIFT                        27

/* Functional multiplexing control 6 */
#define CONFIG_FUNC_MUX_CTRL_6                                              0x1C
#define CONFIG_FUNC_MUX_CTRL_6_CONF_TX3_R                                   (0x7 << 0)       // Multiplexing of the I/O that defaults to UART3.TX
#define CONFIG_FUNC_MUX_CTRL_6_CONF_TX3_R_SHIFT                             0
#define CONFIG_FUNC_MUX_CTRL_6_CONF_RX3_R                                   (0x7 << 3)       // Multiplexing of the I/O that defaults to UART3.RX
#define CONFIG_FUNC_MUX_CTRL_6_CONF_RX3_R_SHIFT                             3
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_15_R                               (0x7 << 6)       // Multiplexing of the I/O that defaults to GPIO15
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_15_R_SHIFT                         6
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_14_R                               (0x7 << 9)       // Multiplexing of the I/O that defaults to GPIO14
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_14_R_SHIFT                         9
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_13_R                               (0x7 << 12)      // Multiplexing of the I/O that defaults to GPIO13
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_13_R_SHIFT                         12
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_12_R                               (0x7 << 15)      // Multiplexing of the I/O that defaults to GPIO12
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_12_R_SHIFT                         15
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_11_R                               (0x7 << 18)      // Multiplexing of the I/O that defaults to GPIO11
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_11_R_SHIFT                         18
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_7_R                                (0x7 << 21)      // Multiplexing of the I/O that defaults to GPIO7
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_7_R_SHIFT                          21
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_6_R                                (0x7 << 24)      // Multiplexing of the I/O that defaults to GPIO6
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_6_R_SHIFT                          24
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_4_R                                (0x7 << 27)      // Multiplexing of the I/O that defaults to GPIO4
#define CONFIG_FUNC_MUX_CTRL_6_CONF_GPIO_4_R_SHIFT                          27

/* Functional multiplexing control 7 */
#define CONFIG_FUNC_MUX_CTRL_7                                              0x20
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_3_R                                (0x7 << 0)       // Multiplexing of the I/O that defaults to GPIO3
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_3_R_SHIFT                          0
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_2_R                                (0x7 << 3)       // Multiplexing of the I/O that defaults to GPIO2
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_2_R_SHIFT                          3
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_1_R                                (0x7 << 6)       // Multiplexing of the I/O that defaults to GPIO1
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_1_R_SHIFT                          6
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_0_R                                (0x7 << 9)       // Multiplexing of the I/O that defaults to GPIO0
#define CONFIG_FUNC_MUX_CTRL_7_CONF_GPIO_0_R_SHIFT                          9
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_5_R                               (0x7 << 12)      // Multiplexing of the I/O that defaults to MPUIO5
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_5_R_SHIFT                         12
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_4_R                               (0x7 << 15)      // Multiplexing of the I/O that defaults to MPUIO4
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_4_R_SHIFT                         15
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_2_R                               (0x7 << 18)      // Multiplexing of the I/O that defaults to MPUIO2
#define CONFIG_FUNC_MUX_CTRL_7_CONF_ARMIO_2_R_SHIFT                         18

/* Functional multiplexing control 8 */
#define CONFIG_FUNC_MUX_CTRL_8                                              0x24
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDI_R                              (0x7 << 0)       // Multiplexing of the I/O that defaults to UWIRE.SDI
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDI_R_SHIFT                        0
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDO_R                              (0x7 << 3)       // Multiplexing of the I/O that defaults to UWIRE.SDO
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SDO_R_SHIFT                        3
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SCLK_R                             (0x7 << 6)       // Multiplexing of the I/O that defaults to UWIRE.SCLK
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_SCLK_R_SHIFT                       6
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS0_R                            (0x7 << 9)       // Multiplexing of the I/O that defaults to UWIRE.CS0
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS0_R_SHIFT                      9
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS3_R                            (0x7 << 12)      // Multiplexing of the I/O that defaults to UWIRE.CS3
#define CONFIG_FUNC_MUX_CTRL_8_CONF_WIRE_NSCS3_R_SHIFT                      12
#define CONFIG_FUNC_MUX_CTRL_8_CONF_ARM_BOOT_R                              (0x7 << 27)      // Multiplexing of the I/O that defaults to MPU_BOOT
#define CONFIG_FUNC_MUX_CTRL_8_CONF_ARM_BOOT_R_SHIFT                        27

/* Functional multiplexing control 9 */
#define CONFIG_FUNC_MUX_CTRL_9                                              0x28
#define CONFIG_FUNC_MUX_CTRL_9_CONF_COM_SHUTDOWN_R                          (0x7 << 0)       // Multiplexing of the I/O that defaults to RST_HOST_OUT
#define CONFIG_FUNC_MUX_CTRL_9_CONF_COM_SHUTDOWN_R_SHIFT                    0
#define CONFIG_FUNC_MUX_CTRL_9_CONF_MCBSP3_CLK_R                            (0x7 << 3)       // Multiplexing of the I/O that defaults to MCBSP3.CLKX
#define CONFIG_FUNC_MUX_CTRL_9_CONF_MCBSP3_CLK_R_SHIFT                      3
#define CONFIG_FUNC_MUX_CTRL_9_CONF_RTS1_R                                  (0x7 << 12)      // Multiplexing of the I/O that defaults to UART1.RTS
#define CONFIG_FUNC_MUX_CTRL_9_CONF_RTS1_R_SHIFT                            12
#define CONFIG_FUNC_MUX_CTRL_9_CONF_TX1_R                                   (0x7 << 21)      // Multiplexing of the I/O that defaults to UART1.TX
#define CONFIG_FUNC_MUX_CTRL_9_CONF_TX1_R_SHIFT                             21
#define CONFIG_FUNC_MUX_CTRL_9_CONF_MCSI1_DOUT_R                            (0x7 << 24)      // Multiplexing of the I/O that defaults to MCSI1.DOUT
#define CONFIG_FUNC_MUX_CTRL_9_CONF_MCSI1_DOUT_R_SHIFT                      24
#define CONFIG_FUNC_MUX_CTRL_9_CONF_UARTS_CLKREQ_R                          (0x7 << 27)      // Multiplexing of the I/O that defaults to UART3.CLKREQ
#define CONFIG_FUNC_MUX_CTRL_9_CONF_UARTS_CLKREQ_R_SHIFT                    27

/* Functional multiplexing control A */
#define CONFIG_FUNC_MUX_CTRL_A                                              0x2C
#define CONFIG_FUNC_MUX_CTRL_A_CONF_UARTS_CLKIO_R                           (0x7 << 0)       // Multiplexing of the I/O that defaults to BCLK
#define CONFIG_FUNC_MUX_CTRL_A_CONF_UARTS_CLKIO_R_SHIFT                     0
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_SYNC_R                            (0x7 << 3)       // Multiplexing of the I/O that defaults to MCSI1.SYNC
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_SYNC_R_SHIFT                      3
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_BCLK_R                            (0x7 << 6)       // Multiplexing of the I/O that defaults to MCSI1.CLK
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_BCLK_R_SHIFT                      6
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_DIN_R                             (0x7 << 9)       // Multiplexing of the I/O that defaults to MCSI1.DIN
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MCSI1_DIN_R_SHIFT                       9
#define CONFIG_FUNC_MUX_CTRL_A_CONF_CLK32K_OUT_R                            (0x7 << 12)      // Multiplexing of the I/O that defaults to CLK32K_OUT
#define CONFIG_FUNC_MUX_CTRL_A_CONF_CLK32K_OUT_R_SHIFT                      12
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT2_R                              (0x7 << 18)      // Multiplexing of the I/O that defaults to MMC.DAT2
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT2_R_SHIFT                        18
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT1_R                              (0x7 << 24)      // Multiplexing of the I/O that defaults to MMC.DAT1
#define CONFIG_FUNC_MUX_CTRL_A_CONF_MMC_DAT1_R_SHIFT                        24

/* Functional multiplexing control B */
#define CONFIG_FUNC_MUX_CTRL_B                                              0x30
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_CLK_R                             (0x7 << 3)       // Multiplexing of the I/O that defaults to MCSI2.CLK
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_CLK_R_SHIFT                       3
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DIN_R                             (0x7 << 6)       // Multiplexing of the I/O that defaults to MCSI2.DIN
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DIN_R_SHIFT                       6
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DOUT_R                            (0x7 << 9)       // Multiplexing of the I/O that defaults to MCSI2.DOUT
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_DOUT_R_SHIFT                      9
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_SYNC_R                            (0x7 << 12)      // Multiplexing of the I/O that defaults to MCSI2.SYNC
#define CONFIG_FUNC_MUX_CTRL_B_CONF_MCSI2_SYNC_R_SHIFT                      12
#define CONFIG_FUNC_MUX_CTRL_B_CONF_COM_MCLK_REQ_R                          (0x7 << 18)      // Multiplexing of the I/O that defaults to UART2.CLKREQ
#define CONFIG_FUNC_MUX_CTRL_B_CONF_COM_MCLK_REQ_R_SHIFT                    18

/* Functional multiplexing control C */
#define CONFIG_FUNC_MUX_CTRL_C                                              0x34
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DIN_R                            (0x7 << 0)       // Multiplexing of the I/O that defaults to MCBSP2.DR
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DIN_R_SHIFT                      0
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_CLKR_R                           (0x7 << 6)       // Multiplexing of the I/O that defaults to MCBSP2.CLKR
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_CLKR_R_SHIFT                     6
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_RSYNC_R                          (0x7 << 12)      // Multiplexing of the I/O that defaults to MCBSP2.FSR
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_RSYNC_R_SHIFT                    12
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DOUT_R                           (0x7 << 15)      // Multiplexing of the I/O that defaults to MCBSP2.DOUT
#define CONFIG_FUNC_MUX_CTRL_C_CONF_MCBSP2_DOUT_R_SHIFT                     15
#define CONFIG_FUNC_MUX_CTRL_C_CONF_RX2_R                                   (0x7 << 18)      // Multiplexing of the I/O that defaults to UART2.RX
#define CONFIG_FUNC_MUX_CTRL_C_CONF_RX2_R_SHIFT                             18
#define CONFIG_FUNC_MUX_CTRL_C_CONF_CTS2_R                                  (0x7 << 21)      // Multiplexing of the I/O that defaults to UART2.CTS
#define CONFIG_FUNC_MUX_CTRL_C_CONF_CTS2_R_SHIFT                            21
#define CONFIG_FUNC_MUX_CTRL_C_CONF_RTS2_R                                  (0x7 << 24)      // Multiplexing of the I/O that defaults to UART2.RTS
#define CONFIG_FUNC_MUX_CTRL_C_CONF_RTS2_R_SHIFT                            24
#define CONFIG_FUNC_MUX_CTRL_C_CONF_TX2_R                                   (0x7 << 27)      // Multiplexing of the I/O that defaults to UART2.TX
#define CONFIG_FUNC_MUX_CTRL_C_CONF_TX2_R_SHIFT                             27

/* Functional multiplexing control D */
#define CONFIG_FUNC_MUX_CTRL_D                                              0x38
#define CONFIG_FUNC_MUX_CTRL_D_CONF_NFCS2_R                                 (0x7 << 6)       // Multiplexing of the I/O that defaults to FLASH.CS2
#define CONFIG_FUNC_MUX_CTRL_D_CONF_NFCS2_R_SHIFT                           6
#define CONFIG_FUNC_MUX_CTRL_D_CONF_MMC_DAT3_R                              (0x7 << 12)      // Multiplexing of the I/O that defaults to MMC.DAT3
#define CONFIG_FUNC_MUX_CTRL_D_CONF_MMC_DAT3_R_SHIFT                        12

/* Pulldown control 0 */
#define CONFIG_PULL_DWN_CTRL_0                                              0x40
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R                       (1 << 16)        // Pulldown enable of the I/O that defaults to MCBSP1.DR
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_SHIFT                 16
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_MCBSP1_DIN_R_DISABLED              0x10000
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R                          (1 << 21)        // Pulldown enable of the I/O that defaults to CAM.D[5]
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_SHIFT                    21
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_5_R_DISABLED                 0x200000
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R                          (1 << 23)        // Pulldown enable of the I/O that defaults to CAM.D[3]
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_SHIFT                    23
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_3_R_DISABLED                 0x800000
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R                          (1 << 24)        // Pulldown enable of the I/O that defaults to CAM.D[2]
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_SHIFT                    24
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_D_2_R_DISABLED                 0x1000000
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R                           (1 << 28)        // Pulldown enable of the I/O that defaults to CAM.HS
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_SHIFT                     28
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_0_CONF_PDEN_CAM_HS_R_DISABLED                  0x10000000

/* Pulldown control 1 */
#define CONFIG_PULL_DWN_CTRL_1                                              0x44
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R                          (1 << 0)         // Pulldown enable of the I/O that defaults to GPIO15
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_SHIFT                    0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_15_R_DISABLED                 0x1
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R                          (1 << 1)         // Pulldown enable of the I/O that defaults to GPIO14
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_SHIFT                    1
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_14_R_DISABLED                 0x2
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R                          (1 << 2)         // Pulldown enable of the I/O that defaults to GPIO13
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_SHIFT                    2
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_13_R_DISABLED                 0x4
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R                          (1 << 3)         // Pulldown enable of the I/O that defaults to GPIO12
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_SHIFT                    3
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_12_R_DISABLED                 0x8
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R                          (1 << 4)         // Pulldown enable of the I/O that defaults to GPIO11
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_SHIFT                    4
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_11_R_DISABLED                 0x10
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R                           (1 << 5)         // Pulldown enable of the I/O that defaults to GPIO7
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_SHIFT                     5
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_7_R_DISABLED                  0x20
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R                           (1 << 6)         // Pulldown enable of the I/O that defaults to GPIO6
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_SHIFT                     6
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_6_R_DISABLED                  0x40
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R                           (1 << 7)         // Pulldown enable of the I/O that defaults to GPIO4
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_SHIFT                     7
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_4_R_DISABLED                  0x80
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R                           (1 << 8)         // Pulldown enable of the I/O that defaults to GPIO3
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_SHIFT                     8
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_3_R_DISABLED                  0x100
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R                           (1 << 9)         // Pulldown enable of the I/O that defaults to GPIO2
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_SHIFT                     9
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_2_R_DISABLED                  0x200
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R                           (1 << 10)        // Pulldown enable of the I/O that defaults to GPIO1
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_SHIFT                     10
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_1_R_DISABLED                  0x400
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R                           (1 << 11)        // Pulldown enable of the I/O that defaults to GPIO0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_SHIFT                     11
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_GPIO_0_R_DISABLED                  0x800
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R                          (1 << 12)        // Pulldown enable of the I/O that defaults to MPUIO5
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_SHIFT                    12
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_5_R_DISABLED                 0x1000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R                          (1 << 13)        // Pulldown enable of the I/O that defaults to MPUIO4
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_SHIFT                    13
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_4_R_DISABLED                 0x2000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R                          (1 << 14)        // Pulldown enable of the I/O that defaults to MPUIO2
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_SHIFT                    14
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARMIO_2_R_DISABLED                 0x4000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R                         (1 << 18)        // Pulldown enable of the I/O that defaults to UWIRE.SDI
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_SHIFT                   18
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_WIRE_SDI_R_DISABLED                0x40000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R                            (1 << 25)        // Pullup enable of the I/O that defaults to EMU0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_SHIFT                      25
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_ENABLED                    0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU0_R_DISABLED                   0x2000000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R                            (1 << 26)        // Pullup enable of the I/O that defaults to EMU1
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_SHIFT                      26
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_ENABLED                    0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_NEMU1_R_DISABLED                   0x4000000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R                         (1 << 27)        // Pulldown enable of the I/O that defaults to MPU_BOOT
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_SHIFT                   27
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_ARM_BOOT_R_DISABLED                0x8000000
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R                       (1 << 29)        // Pulldown enable of the I/O that defaults to MCBSP3.CLKX
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_SHIFT                 29
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_1_CONF_PDEN_MCBSP3_CLK_R_DISABLED              0x20000000

/* Pulldown control 2 */
#define CONFIG_PULL_DWN_CTRL_2                                              0x48
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R                                (1 << 1)         // Pulldown enable of the I/O that defaults to UART1.CTS
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_SHIFT                          1
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_ENABLED                        0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_R_R_DISABLED                       0x2
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R                              (1 << 2)         // Pulldown enable of the I/O that defaults to UART1.RX
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_SHIFT                        2
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_ENABLED                      0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_RX1_R_DISABLED                     0x4
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R                     (1 << 5)         // Pulldown enable of the I/O that defaults to UART3.CLKREQ
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_SHIFT               5
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_ENABLED             0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKREQ_R_DISABLED            0x20
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKIO_R                      (1 << 6)         // Reserved; must be written as 0 (SPRU671 Table 97)
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_UARTS_CLKIO_R_SHIFT                6
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R                       (1 << 7)         // Pulldown enable of the I/O that defaults to MCSI1.SYNC
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_SHIFT                 7
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_SYNC_R_DISABLED              0x80
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R                       (1 << 8)         // Pulldown enable of the I/O that defaults to MCSI1.CLK
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_SHIFT                 8
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_BCLK_R_DISABLED              0x100
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R                        (1 << 9)         // Pulldown enable of the I/O that defaults to MCSI1.DIN
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_SHIFT                  9
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_ENABLED                0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI1_DIN_R_DISABLED               0x200
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R                         (1 << 12)        // Pulldown enable of the I/O that defaults to MMC.DAT2
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_SHIFT                   12
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT2_R_DISABLED                0x1000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R                         (1 << 14)        // Pullup enable of the I/O that defaults to MMC.DAT1
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_SHIFT                   14
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT1_R_DISABLED                0x4000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R                          (1 << 15)        // Pullup enable of the I/O that defaults to MMC.CMD_SPI.DO
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_SHIFT                    15
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_CMD_R_DISABLED                 0x8000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R                         (1 << 16)        // Pullup enable of the I/O that defaults to MMC.DAT0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_SHIFT                   16
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MMC_DAT0_R_DISABLED                0x10000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R                        (1 << 17)        // Pulldown enable of the I/O that defaults to MCSI2.CLK
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_SHIFT                  17
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_ENABLED                0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_CLK_R_DISABLED               0x20000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R                        (1 << 18)        // Pulldown enable of the I/O that defaults to MCSI2.DIN
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_SHIFT                  18
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_ENABLED                0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_DIN_R_DISABLED               0x40000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R                       (1 << 20)        // Pulldown enable of the I/O that defaults to MCSI2.SYNC
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_SHIFT                 20
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCSI2_SYNC_R_DISABLED              0x100000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R                     (1 << 22)        // Pulldown enable of the I/O that defaults to UART2.CLKREQ
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_SHIFT               22
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_ENABLED             0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_COM_MCLK_REQ_R_DISABLED            0x400000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R                           (1 << 23)        // Pulldown enable of the I/O that defaults to GPIO.9
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_SHIFT                     23
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_9_R_DISABLED                  0x800000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R                           (1 << 24)        // Pulldown enable of the I/O that defaults to GPIO.8
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_SHIFT                     24
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_ENABLED                   0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_GPIO_8_R_DISABLED                  0x1000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R                          (1 << 25)        // Pulldown enable of the I/O that defaults to MPUIO3
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_SHIFT                    25
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_ENABLED                  0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_ARMIO_3_R_DISABLED                 0x2000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R                       (1 << 26)        // Pulldown enable of the I/O that defaults to MCBSP2.DR
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_SHIFT                 26
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_ENABLED               0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DIN_R_DISABLED              0x4000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R                     (1 << 27)        // Pulldown enable of the I/O that defaults to MCBSP2.FSX
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_SHIFT               27
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_ENABLED             0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_XSYNC_R_DISABLED            0x8000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R                      (1 << 28)        // Pulldown enable of the I/O that defaults to MCBSP2.CLKR
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_SHIFT                28
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_ENABLED              0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKR_R_DISABLED             0x10000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R                      (1 << 29)        // Pulldown enable of the I/O that defaults to MCBSP2.CLKX
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_SHIFT                29
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_ENABLED              0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_CLKX_R_DISABLED             0x20000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R                     (1 << 30)        // Pulldown enable of the I/O that defaults to MCBSP2.FSR
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_SHIFT               30
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_ENABLED             0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_RSYNC_R_DISABLED            0x40000000
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R                      (1U << 31)       // Pulldown enable of the I/O that defaults to MCBSP2.DX
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_SHIFT                31
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_ENABLED              0x0
#define CONFIG_PULL_DWN_CTRL_2_CONF_PDEN_MCBSP2_DOUT_R_DISABLED             0x80000000

/* Pulldown control 3 */
#define CONFIG_PULL_DWN_CTRL_3                                              0x4C
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R                              (1 << 0)         // Pulldown enable of the I/O that defaults to UART2.RX
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_SHIFT                        0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_ENABLED                      0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_RX2_R_DISABLED                     0x1
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R                             (1 << 1)         // Pulldown enable of the I/O that defaults to UART2.CTS
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_SHIFT                       1
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_ENABLED                     0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CTS2_R_DISABLED                    0x2
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R                         (1 << 8)         // Pullup enable of the I/O that defaults to MMC.DAT3
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_SHIFT                   8
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_ENABLED                 0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_MMC_DAT3_R_DISABLED                0x100
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R                             (1 << 9)         // Pulldown enable of the I/O that defaults to CONF
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_SHIFT                       9
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_ENABLED                     0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_CONF_R_DISABLED                    0x200
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R                              (1 << 10)        // Pulldown enable of the I/O that defaults to TDI
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_SHIFT                        10
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_ENABLED                      0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TDI_R_DISABLED                     0x400
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R                              (1 << 11)        // Pulldown enable of the I/O that defaults to TMS
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_SHIFT                        11
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_ENABLED                      0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TMS_R_DISABLED                     0x800
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R                              (1 << 12)        // Pulldown enable of the I/O that defaults to TCK
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_SHIFT                        12
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_ENABLED                      0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_TCK_R_DISABLED                     0x1000
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R                            (1 << 13)        // Pulldown enable of the I/O that defaults to TRST
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_SHIFT                      13
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_ENABLED                    0x0
#define CONFIG_PULL_DWN_CTRL_3_CONF_PDEN_NTRST_R_DISABLED                   0x2000

/* Gate and inhibit control 0 */
#define CONFIG_GATE_INH_CTRL_0                                              0x50
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_GATE_ENA_R                     (1 << 0)         // Software controls the gating and inhibiting instead of the device pins
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_GATE_ENA_R_SHIFT               0
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_BVLZ_R                         (1 << 1)         // Software BFAIL/EXT_FIQ gating and inhibiting
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_BVLZ_R_SHIFT                   1
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_PWR_R                          (1 << 2)         // Software COM_PWR gating and inhibiting
#define CONFIG_GATE_INH_CTRL_0_CONF_SOFTWARE_PWR_R_SHIFT                    2
#define CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3                               (1 << 3)         // High impedance on MCSI1.DOUT
#define CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_SHIFT                         3
#define CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_NORMAL                        0x0
#define CONFIG_GATE_INH_CTRL_0_CONF_HIGH_IMP3_HI_Z                          0x8

/* Voltage control 0 */
#define CONFIG_VOLTAGE_CTRL_0                                               0x60
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R                          (1 << 0)         // Flash interface drive strength
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_SHIFT                    0
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_V1_80                    0x0
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_FLASH_R_V2_75                    0x1
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R                          (1 << 1)         // SDRAM interface drive strength
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_SHIFT                    1
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_V1_80                    0x0
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_SDRAM_R_V2_75                    0x2
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R                          (1 << 2)         // Communication processor interface drive strength
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_SHIFT                    2
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_V1_80                    0x0
#define CONFIG_VOLTAGE_CTRL_0_CONF_VOLTAGE_COMIF_R_V2_75                    0x4

/* Test debug control 0 */
#define CONFIG_TEST_DBG_CTRL_0                                              0x70

/* Module configuration control 0 */
#define CONFIG_MOD_CONF_CTRL_0                                              0x80
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_MODE_R                 (0x3F << 1)      // USB_HHC port multiplexing control (SPRU677)
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_MODE_R_SHIFT           1
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R           (1 << 7)         // TLL USB attach control
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_SHIFT     7
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_DETACHED  0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_ATTACH_R_ATTACHED  0x80
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R            (1 << 8)         // TLL USB speed control
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_SHIFT      8
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_LOW_SPEED  0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HMC_TLL_SPEED_R_FULL_SPEED 0x100
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HHC_UHOST_EN_R             (1 << 9)         // Enable the USB_HHC functional 48-MHz and 12-MHz clocks
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_HHC_UHOST_EN_R_SHIFT       9
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R              (1 << 11)        // UART1.TX, UART1.RX and UART1.CTS source
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_SHIFT        11
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_STANDARD     0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_HOST_UART_SELECT_R_USB_HMC      0x800
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R                (1 << 12)        // MCLK frequency when UART2.CLKREQ is low
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_SHIFT          12
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_CLK_12MHZ      0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_COM_MCLK_12_48_SEL_R_CLK_48MHZ      0x1000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_SDRAM_EMRS_BA1_CTRL                 (1 << 13)        // Force SDRAM.BA[1] high
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_SDRAM_EMRS_BA1_CTRL_SHIFT           13
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R                        (1 << 16)        // I2C module mode
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_SHIFT                  16
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_STANDARD               0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_I2C_SELECT_R_COMPATIBILITY          0x10000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R                (1 << 17)        // USB.VBUS detection method
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_SHIFT          17
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_GPIO0          0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_USB_W2FC_VBUS_MODE_R_VBUS_CELL      0x20000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON                        (1 << 18)        // Gate the McBSP1 functional clock
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_SHIFT                  18
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_ACTIVE                 0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP1_AUXON_GATED                  0x40000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON                        (1 << 19)        // Gate the McBSP2 functional clock
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_SHIFT                  19
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_ACTIVE                 0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP2_AUXON_GATED                  0x80000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON                        (1 << 20)        // Gate the McBSP3 functional clock
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_SHIFT                  20
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_ACTIVE                 0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MCBSP3_AUXON_GATED                  0x100000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MSMMC_VSS_HIZ_OVERRIDE              (1 << 21)        // Disable the forced Hi-Z on MMC.DAT2; required to use the pin
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MSMMC_VSS_HIZ_OVERRIDE_SHIFT        21
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R                      (1 << 22)        // DPRAM interface on the flash interface
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_SHIFT                22
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_NORMAL               0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_DPRAM_ENABLE_R_CS2_DELAYED          0x400000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MMC_SD_CLK_REQ_R                    (1 << 23)        // Request the MMC/SD functional 48-MHz clock
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_MMC_SD_CLK_REQ_R_SHIFT              23
#define CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R                              (0xF << 24)      // 32-kHz oscillator configuration
#define CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_SHIFT                        24
#define CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_LOWEST_POWER                 0x8000000
#define CONFIG_MOD_CONF_CTRL_0_MOD_32KOSC_SW_R_FAST_STARTUP                 0xB000000
#define CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R                            (1 << 28)        // McBSP3 frame synchronization wrap-around
#define CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_SHIFT                      28
#define CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_EXTERNAL                   0x0
#define CONFIG_MOD_CONF_CTRL_0_MOD_MCBSP3_MODE_R_DISABLED                   0x10000000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R                    (1 << 29)        // UART1 clock source
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_SHIFT              29
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_CLK_12MHZ          0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART1_CLK_MODE_R_CLK_48MHZ          0x20000000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R                    (1 << 30)        // UART2 clock source
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_SHIFT              30
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_CLK_32KHZ_12MHZ    0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART2_CLK_MODE_R_CLK_48MHZ          0x40000000
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R                    (1U << 31)       // UART3 clock source
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_SHIFT              31
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_CLK_12MHZ          0x0
#define CONFIG_MOD_CONF_CTRL_0_CONF_MOD_UART3_CLK_MODE_R_CLK_48MHZ          0x80000000

extern const DebugRegs ti_config_debug_regs;
