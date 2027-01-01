#pragma once

#include "qemu/debug-regs.h"

// DMA
// System DMA controller: 9 generic channels and the LCD channel (SPRU674 section 6)
#define DMA_IO_SIZE                             0x00000404
/* Channel source destination parameters */
#define DMA_CSDP0                               0x00
#define DMA_CSDP1                               0x40
#define DMA_CSDP2                               0x80
#define DMA_CSDP3                               0xC0
#define DMA_CSDP4                               0x100
#define DMA_CSDP5                               0x140
#define DMA_CSDP6                               0x180
#define DMA_CSDP7                               0x1C0
#define DMA_CSDP8                               0x200
#define DMA_CSDP_DATA_TYPE                      (0x3 << 0)   // Type of the data moved in the channel
#define DMA_CSDP_DATA_TYPE_SHIFT                0
#define DMA_CSDP_DATA_TYPE_S8                   0x0
#define DMA_CSDP_DATA_TYPE_S16                  0x1
#define DMA_CSDP_DATA_TYPE_S32                  0x2
#define DMA_CSDP_SRC                            (0xF << 2)   // Transfer source port
#define DMA_CSDP_SRC_SHIFT                      2
#define DMA_CSDP_SRC_EMIFF                      0x0
#define DMA_CSDP_SRC_EMIFS                      0x4
#define DMA_CSDP_SRC_IMIF                       0x8
#define DMA_CSDP_SRC_TIPB                       0xC
#define DMA_CSDP_SRC_LOCAL                      0x10
#define DMA_CSDP_SRC_TIPB_MPUI                  0x14
#define DMA_CSDP_SRC_PACK                       (1 << 6)     // Source packing
#define DMA_CSDP_SRC_PACK_SHIFT                 6
#define DMA_CSDP_SRC_BURST_EN                   (0x3 << 7)   // Source burst enable
#define DMA_CSDP_SRC_BURST_EN_SHIFT             7
#define DMA_CSDP_SRC_BURST_EN_SINGLE            0x0
#define DMA_CSDP_SRC_BURST_EN_BURST_4           0x100
#define DMA_CSDP_DST                            (0xF << 9)   // Transfer destination port
#define DMA_CSDP_DST_SHIFT                      9
#define DMA_CSDP_DST_EMIFF                      0x0
#define DMA_CSDP_DST_EMIFS                      0x200
#define DMA_CSDP_DST_IMIF                       0x400
#define DMA_CSDP_DST_TIPB                       0x600
#define DMA_CSDP_DST_LOCAL                      0x800
#define DMA_CSDP_DST_TIPB_MPUI                  0xA00
#define DMA_CSDP_DST_PACK                       (1 << 13)    // Destination packing
#define DMA_CSDP_DST_PACK_SHIFT                 13
#define DMA_CSDP_DST_BURST_EN                   (0x3 << 14)  // Destination burst enable
#define DMA_CSDP_DST_BURST_EN_SHIFT             14
#define DMA_CSDP_DST_BURST_EN_SINGLE            0x0
#define DMA_CSDP_DST_BURST_EN_BURST_4           0x8000

/* Channel control */
#define DMA_CCR0                                0x02
#define DMA_CCR1                                0x42
#define DMA_CCR2                                0x82
#define DMA_CCR3                                0xC2
#define DMA_CCR4                                0x102
#define DMA_CCR5                                0x142
#define DMA_CCR6                                0x182
#define DMA_CCR7                                0x1C2
#define DMA_CCR8                                0x202
#define DMA_CCR_SYNC                            (0x1F << 0)  // DMA request that triggers the transfer (SPRU674 Table 9)
#define DMA_CCR_SYNC_SHIFT                      0
#define DMA_CCR_SYNC_NONE                       0x0
#define DMA_CCR_SYNC_MCSI1_TX                   0x1
#define DMA_CCR_SYNC_MCSI1_RX                   0x2
#define DMA_CCR_SYNC_I2C_RX                     0x3
#define DMA_CCR_SYNC_I2C_TX                     0x4
#define DMA_CCR_SYNC_EXT_DMA_REQ0               0x5
#define DMA_CCR_SYNC_EXT_DMA_REQ1               0x6
#define DMA_CCR_SYNC_MICROWIRE_TX               0x7
#define DMA_CCR_SYNC_MCBSP1_TX                  0x8
#define DMA_CCR_SYNC_MCBSP1_RX                  0x9
#define DMA_CCR_SYNC_MCBSP3_TX                  0xA
#define DMA_CCR_SYNC_MCBSP3_RX                  0xB
#define DMA_CCR_SYNC_UART1_TX                   0xC
#define DMA_CCR_SYNC_UART1_RX                   0xD
#define DMA_CCR_SYNC_UART2_TX                   0xE
#define DMA_CCR_SYNC_UART2_RX                   0xF
#define DMA_CCR_SYNC_MCBSP2_TX                  0x10
#define DMA_CCR_SYNC_MCBSP2_RX                  0x11
#define DMA_CCR_SYNC_UART3_TX                   0x12
#define DMA_CCR_SYNC_UART3_RX                   0x13
#define DMA_CCR_SYNC_CAMERA_RX                  0x14
#define DMA_CCR_SYNC_MMC_TX                     0x15
#define DMA_CCR_SYNC_MMC_RX                     0x16
#define DMA_CCR_SYNC_USB_FUNC_RX0               0x1A
#define DMA_CCR_SYNC_USB_FUNC_RX1               0x1B
#define DMA_CCR_SYNC_USB_FUNC_RX2               0x1C
#define DMA_CCR_SYNC_USB_FUNC_TX0               0x1D
#define DMA_CCR_SYNC_USB_FUNC_TX1               0x1E
#define DMA_CCR_SYNC_USB_FUNC_TX2               0x1F
#define DMA_CCR_FS                              (1 << 5)     // Frame synchronization
#define DMA_CCR_FS_SHIFT                        5
#define DMA_CCR_FS_ELEMENT                      0x0
#define DMA_CCR_FS_FRAME                        0x20
#define DMA_CCR_PRIO                            (1 << 6)     // Channel priority
#define DMA_CCR_PRIO_SHIFT                      6
#define DMA_CCR_PRIO_LOW                        0x0
#define DMA_CCR_PRIO_HIGH                       0x40
#define DMA_CCR_EN                              (1 << 7)     // Enable; cleared by the DMA when the transfer is accomplished
#define DMA_CCR_EN_SHIFT                        7
#define DMA_CCR_AUTO_INIT                       (1 << 8)     // Autoinitialization at the end of the transfer
#define DMA_CCR_AUTO_INIT_SHIFT                 8
#define DMA_CCR_REPEAT                          (1 << 9)     // Repetitive operations: reinitialize disregarding END_PROG
#define DMA_CCR_REPEAT_SHIFT                    9
#define DMA_CCR_END_PROG                        (1 << 11)    // End of programming: allows autoinitialization when REPEAT = 0
#define DMA_CCR_END_PROG_SHIFT                  11
#define DMA_CCR_SRC_AMODE                       (0x3 << 12)  // Source addressing mode
#define DMA_CCR_SRC_AMODE_SHIFT                 12
#define DMA_CCR_SRC_AMODE_CONSTANT              0x0
#define DMA_CCR_SRC_AMODE_POST_INC              0x1000
#define DMA_CCR_SRC_AMODE_SINGLE_INDEX          0x2000
#define DMA_CCR_SRC_AMODE_DOUBLE_INDEX          0x3000
#define DMA_CCR_DST_AMODE                       (0x3 << 14)  // Destination addressing mode
#define DMA_CCR_DST_AMODE_SHIFT                 14
#define DMA_CCR_DST_AMODE_CONSTANT              0x0
#define DMA_CCR_DST_AMODE_POST_INC              0x4000
#define DMA_CCR_DST_AMODE_SINGLE_INDEX          0x8000
#define DMA_CCR_DST_AMODE_DOUBLE_INDEX          0xC000

/* Channel interrupt control */
#define DMA_CICR0                               0x04
#define DMA_CICR1                               0x44
#define DMA_CICR2                               0x84
#define DMA_CICR3                               0xC4
#define DMA_CICR4                               0x104
#define DMA_CICR5                               0x144
#define DMA_CICR6                               0x184
#define DMA_CICR7                               0x1C4
#define DMA_CICR8                               0x204
#define DMA_CICR_TOUT_IE                        (1 << 0)     // Time-out interrupt enable
#define DMA_CICR_TOUT_IE_SHIFT                  0
#define DMA_CICR_DROP_IE                        (1 << 1)     // Synchronization event drop interrupt enable
#define DMA_CICR_DROP_IE_SHIFT                  1
#define DMA_CICR_HALF_IE                        (1 << 2)     // Half frame interrupt enable
#define DMA_CICR_HALF_IE_SHIFT                  2
#define DMA_CICR_FRAME_IE                       (1 << 3)     // Frame interrupt enable
#define DMA_CICR_FRAME_IE_SHIFT                 3
#define DMA_CICR_LAST_IE                        (1 << 4)     // Last frame interrupt enable
#define DMA_CICR_LAST_IE_SHIFT                  4
#define DMA_CICR_BLOCK_IE                       (1 << 5)     // End block interrupt enable
#define DMA_CICR_BLOCK_IE_SHIFT                 5

/* Channel status; cleared by an MPU read */
#define DMA_CSR0                                0x06
#define DMA_CSR1                                0x46
#define DMA_CSR2                                0x86
#define DMA_CSR3                                0xC6
#define DMA_CSR4                                0x106
#define DMA_CSR5                                0x146
#define DMA_CSR6                                0x186
#define DMA_CSR7                                0x1C6
#define DMA_CSR8                                0x206
#define DMA_CSR_TOUT                            (1 << 0)     // Time-out in the channel
#define DMA_CSR_TOUT_SHIFT                      0
#define DMA_CSR_DROP                            (1 << 1)     // Event drop
#define DMA_CSR_DROP_SHIFT                      1
#define DMA_CSR_HALF                            (1 << 2)     // Half frame transferred
#define DMA_CSR_HALF_SHIFT                      2
#define DMA_CSR_FRAME                           (1 << 3)     // Complete frame transferred
#define DMA_CSR_FRAME_SHIFT                     3
#define DMA_CSR_LAST                            (1 << 4)     // Transfer of the last frame started
#define DMA_CSR_LAST_SHIFT                      4
#define DMA_CSR_BLOCK                           (1 << 5)     // End block
#define DMA_CSR_BLOCK_SHIFT                     5
#define DMA_CSR_SYNC                            (1 << 6)     // DMA request made while the channel was in service
#define DMA_CSR_SYNC_SHIFT                      6
#define DMA_CSR_ALT_STATUS                      (0x7F << 7)  // Status bits 6-0 of the channel that shares the interrupt (CH0 mirrors CH6)
#define DMA_CSR_ALT_STATUS_SHIFT                7

/* Channel source starting address, lower bits */
#define DMA_CSSA_L0                             0x08
#define DMA_CSSA_L1                             0x48
#define DMA_CSSA_L2                             0x88
#define DMA_CSSA_L3                             0xC8
#define DMA_CSSA_L4                             0x108
#define DMA_CSSA_L5                             0x148
#define DMA_CSSA_L6                             0x188
#define DMA_CSSA_L7                             0x1C8
#define DMA_CSSA_L8                             0x208

/* Channel source starting address, upper bits */
#define DMA_CSSA_U0                             0x0A
#define DMA_CSSA_U1                             0x4A
#define DMA_CSSA_U2                             0x8A
#define DMA_CSSA_U3                             0xCA
#define DMA_CSSA_U4                             0x10A
#define DMA_CSSA_U5                             0x14A
#define DMA_CSSA_U6                             0x18A
#define DMA_CSSA_U7                             0x1CA
#define DMA_CSSA_U8                             0x20A

/* Channel destination starting address, lower bits */
#define DMA_CDSA_L0                             0x0C
#define DMA_CDSA_L1                             0x4C
#define DMA_CDSA_L2                             0x8C
#define DMA_CDSA_L3                             0xCC
#define DMA_CDSA_L4                             0x10C
#define DMA_CDSA_L5                             0x14C
#define DMA_CDSA_L6                             0x18C
#define DMA_CDSA_L7                             0x1CC
#define DMA_CDSA_L8                             0x20C

/* Channel destination starting address, upper bits */
#define DMA_CDSA_U0                             0x0E
#define DMA_CDSA_U1                             0x4E
#define DMA_CDSA_U2                             0x8E
#define DMA_CDSA_U3                             0xCE
#define DMA_CDSA_U4                             0x10E
#define DMA_CDSA_U5                             0x14E
#define DMA_CDSA_U6                             0x18E
#define DMA_CDSA_U7                             0x1CE
#define DMA_CDSA_U8                             0x20E

/* Channel element number */
#define DMA_CEN0                                0x10
#define DMA_CEN1                                0x50
#define DMA_CEN2                                0x90
#define DMA_CEN3                                0xD0
#define DMA_CEN4                                0x110
#define DMA_CEN5                                0x150
#define DMA_CEN6                                0x190
#define DMA_CEN7                                0x1D0
#define DMA_CEN8                                0x210

/* Channel frame number */
#define DMA_CFN0                                0x12
#define DMA_CFN1                                0x52
#define DMA_CFN2                                0x92
#define DMA_CFN3                                0xD2
#define DMA_CFN4                                0x112
#define DMA_CFN5                                0x152
#define DMA_CFN6                                0x192
#define DMA_CFN7                                0x1D2
#define DMA_CFN8                                0x212

/* Channel frame index */
#define DMA_CFI0                                0x14
#define DMA_CFI1                                0x54
#define DMA_CFI2                                0x94
#define DMA_CFI3                                0xD4
#define DMA_CFI4                                0x114
#define DMA_CFI5                                0x154
#define DMA_CFI6                                0x194
#define DMA_CFI7                                0x1D4
#define DMA_CFI8                                0x214

/* Channel element index */
#define DMA_CEI0                                0x16
#define DMA_CEI1                                0x56
#define DMA_CEI2                                0x96
#define DMA_CEI3                                0xD6
#define DMA_CEI4                                0x116
#define DMA_CEI5                                0x156
#define DMA_CEI6                                0x196
#define DMA_CEI7                                0x1D6
#define DMA_CEI8                                0x216

/* Channel progress counter: 16 LSB of the last element/frame address */
#define DMA_CPC0                                0x18
#define DMA_CPC1                                0x58
#define DMA_CPC2                                0x98
#define DMA_CPC3                                0xD8
#define DMA_CPC4                                0x118
#define DMA_CPC5                                0x158
#define DMA_CPC6                                0x198
#define DMA_CPC7                                0x1D8
#define DMA_CPC8                                0x218

/* LCD control */
#define DMA_LCD_CTRL                            0x300
#define DMA_LCD_CTRL_FRAME_MODE                 (1 << 0)     // Frame mode of the LCD transfer
#define DMA_LCD_CTRL_FRAME_MODE_SHIFT           0
#define DMA_LCD_CTRL_FRAME_MODE_ONE_BUFFER      0x0
#define DMA_LCD_CTRL_FRAME_MODE_TWO_BUFFERS     0x1
#define DMA_LCD_CTRL_FRAME_IT_IE                (1 << 1)     // End frame interrupt enable
#define DMA_LCD_CTRL_FRAME_IT_IE_SHIFT          1
#define DMA_LCD_CTRL_BUS_ERROR_IT_IE            (1 << 2)     // Bus error interrupt enable
#define DMA_LCD_CTRL_BUS_ERROR_IT_IE_SHIFT      2
#define DMA_LCD_CTRL_FRAME_1_IT_COND            (1 << 3)     // End of frame 1 interrupt detected
#define DMA_LCD_CTRL_FRAME_1_IT_COND_SHIFT      3
#define DMA_LCD_CTRL_FRAME_2_IT_COND            (1 << 4)     // End of frame 2 interrupt detected
#define DMA_LCD_CTRL_FRAME_2_IT_COND_SHIFT      4
#define DMA_LCD_CTRL_BUS_ERROR_IT_COND          (1 << 5)     // Bus error interrupt detected
#define DMA_LCD_CTRL_BUS_ERROR_IT_COND_SHIFT    5
#define DMA_LCD_CTRL_LCD_SOURCE                 (1 << 6)     // Memory source for the next LCD transfer
#define DMA_LCD_CTRL_LCD_SOURCE_SHIFT           6
#define DMA_LCD_CTRL_LCD_SOURCE_EMIFF           0x0
#define DMA_LCD_CTRL_LCD_SOURCE_IMIF            0x40

/* LCD top address for frame buffer 1, lower bits; bit 0 reads 0 */
#define DMA_LCD_TOP_F1_L                        0x302

/* LCD top address for frame buffer 1, upper bits */
#define DMA_LCD_TOP_F1_U                        0x304

/* LCD bottom address for frame buffer 1, lower bits; bit 0 reads 0 */
#define DMA_LCD_BOT_F1_L                        0x306

/* LCD bottom address for frame buffer 1, upper bits */
#define DMA_LCD_BOT_F1_U                        0x308

/* LCD top address for frame buffer 2, lower bits; bit 0 reads 0 */
#define DMA_LCD_TOP_F2_L                        0x30A

/* LCD top address for frame buffer 2, upper bits */
#define DMA_LCD_TOP_F2_U                        0x30C

/* LCD bottom address for frame buffer 2, lower bits; bit 0 reads 0 */
#define DMA_LCD_BOT_F2_L                        0x30E

/* LCD bottom address for frame buffer 2, upper bits */
#define DMA_LCD_BOT_F2_U                        0x310

/* Global control */
#define DMA_GCR                                 0x400
#define DMA_GCR_FREE                            (1 << 2)     // DMA reaction to the suspend signal
#define DMA_GCR_FREE_SHIFT                      2
#define DMA_GCR_FREE_SUSPEND                    0x0
#define DMA_GCR_FREE_RUN                        0x4
#define DMA_GCR_AUTOGATING_ON                   (1 << 3)     // DMA clock autogating; must always be 1
#define DMA_GCR_AUTOGATING_ON_SHIFT             3

extern const DebugRegs ti_dma_debug_regs;
