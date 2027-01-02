#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// CIF [MOD_NUM=F052, MOD_REV=12, MOD_32BIT=C0]
// Camera Interface
#define CIF_IO_SIZE                         0x00100000
/* Clock Control Register */
#define CIF_CLC                             0x00

/* Module Identifier Register */
#define CIF_ID                              0x08

#define CIF_UNK10                           0x10
#define CIF_UNK10_INPUT_OFF                 (1 << 19)        // Stop the camera input; INPUT_PINS reads 0
#define CIF_UNK10_INPUT_OFF_SHIFT           19

/* Camera Input Pin Snapshot Register */
#define CIF_INPUT_PINS                      0x1C
#define CIF_INPUT_PINS_D                    (0xFF << 0)      // Data pins D7:D0
#define CIF_INPUT_PINS_D_SHIFT              0
#define CIF_INPUT_PINS_PCLK                 (1 << 16)        // Pixel clock pin level
#define CIF_INPUT_PINS_PCLK_SHIFT           16

/* Control Register */
#define CIF_CTRL                            0x20
#define CIF_CTRL_MODE                       (0x3 << 1)       // Capture mode
#define CIF_CTRL_MODE_SHIFT                 1
#define CIF_CTRL_MODE_STOP                  0x0
#define CIF_CTRL_MODE_SINGLE                0x2
#define CIF_CTRL_MODE_PREPARE               0x4
#define CIF_CTRL_MODE_CONTINUOUS            0x6
#define CIF_CTRL_Y_ONLY                     (1 << 3)         // Write luma only
#define CIF_CTRL_Y_ONLY_SHIFT               3
#define CIF_CTRL_SCALE_EN                   (1 << 4)         // Enable the scaler
#define CIF_CTRL_SCALE_EN_SHIFT             4
#define CIF_CTRL_FORMAT                     (0x7 << 5)       // Output format
#define CIF_CTRL_FORMAT_SHIFT               5
#define CIF_CTRL_FORMAT_YCBYCR422           0x0
#define CIF_CTRL_FORMAT_YCBYCR420           0x20
#define CIF_CTRL_FORMAT_MBL420              0x40
#define CIF_CTRL_FORMAT_UNK3                0x60
#define CIF_CTRL_FORMAT_PLANAR420           0x80
#define CIF_CTRL_FORMAT_UNK5                0xA0
#define CIF_CTRL_FORMAT_YCBCR444            0xC0
#define CIF_CTRL_FORMAT_NONE                0xE0
#define CIF_CTRL_WIN_EN                     (1 << 8)         // Crop the input to WIN_X/Y/W/H
#define CIF_CTRL_WIN_EN_SHIFT               8
#define CIF_CTRL_UNK9                       (1 << 9)
#define CIF_CTRL_UNK9_SHIFT                 9
#define CIF_CTRL_PLANES                     (0x3 << 10)      // Output planes
#define CIF_CTRL_PLANES_SHIFT               10
#define CIF_CTRL_PLANES_ONE                 0x400
#define CIF_CTRL_PLANES_THREE               0x800

/* Input Configuration Register */
#define CIF_INPUT_CONFIG                    0x24
#define CIF_INPUT_CONFIG_EN                 (1 << 0)         // Enable the camera input
#define CIF_INPUT_CONFIG_EN_SHIFT           0
#define CIF_INPUT_CONFIG_HREF_POL           (1 << 1)         // HREF polarity
#define CIF_INPUT_CONFIG_HREF_POL_SHIFT     1
#define CIF_INPUT_CONFIG_HREF_POL_HIGH      0x0
#define CIF_INPUT_CONFIG_HREF_POL_LOW       0x2
#define CIF_INPUT_CONFIG_VSYNC_POL          (1 << 2)         // VSYNC polarity
#define CIF_INPUT_CONFIG_VSYNC_POL_SHIFT    2
#define CIF_INPUT_CONFIG_VSYNC_POL_LOW      0x0
#define CIF_INPUT_CONFIG_VSYNC_POL_HIGH     0x4
#define CIF_INPUT_CONFIG_CHROMA_FLT         (1 << 3)         // Filter chroma horizontally
#define CIF_INPUT_CONFIG_CHROMA_FLT_SHIFT   3
#define CIF_INPUT_CONFIG_UNK4               (1 << 4)
#define CIF_INPUT_CONFIG_UNK4_SHIFT         4
#define CIF_INPUT_CONFIG_ORDER              (0x3 << 5)       // YCbCr byte order
#define CIF_INPUT_CONFIG_ORDER_SHIFT        5
#define CIF_INPUT_CONFIG_ORDER_CBYCRY       0x0
#define CIF_INPUT_CONFIG_ORDER_CRYCBY       0x20
#define CIF_INPUT_CONFIG_ORDER_YCBYCR       0x40
#define CIF_INPUT_CONFIG_MODE               (0x3 << 7)       // Input mode
#define CIF_INPUT_CONFIG_MODE_SHIFT         7
#define CIF_INPUT_CONFIG_MODE_YUV           0x100
#define CIF_INPUT_CONFIG_SWAP_C_Y           (1 << 9)         // Swap the luma and the chroma bytes of ORDER
#define CIF_INPUT_CONFIG_SWAP_C_Y_SHIFT     9
#define CIF_INPUT_CONFIG_SYNC_PCLK          (1 << 10)        // Sample HREF/VSYNC with PCLK (0: with the module clock)
#define CIF_INPUT_CONFIG_SYNC_PCLK_SHIFT    10

/* Status Register */
#define CIF_STAT                            0x28
#define CIF_STAT_LINE                       (0xFFFF << 0)    // Input lines since VSYNC
#define CIF_STAT_LINE_SHIFT                 0
#define CIF_STAT_BUSY                       (1 << 16)        // Capture in progress
#define CIF_STAT_BUSY_SHIFT                 16

/* Luma Buffer Address Register */
#define CIF_BUF_Y                           0x2C

/* Cb Buffer Address Register */
#define CIF_BUF_CB                          0x30

/* Cr Buffer Address Register */
#define CIF_BUF_CR                          0x34

/* Buffer Size Register */
#define CIF_BUF_SIZE                        0x38

/* Output Width Register 0 */
#define CIF_OUT_WIDTH0                      0x48

/* Frame End Address Register */
#define CIF_END_ADDR                        0x60

/* Horizontal Scale Register */
#define CIF_HSCALE                          0x70

/* Vertical Scale Register */
#define CIF_VSCALE                          0x74

/* Pad Byte Register */
#define CIF_PAD                             0x78
#define CIF_PAD_VALUE                       (0xFFU << 24)    // Fourth byte of a YCBCR444 pixel
#define CIF_PAD_VALUE_SHIFT                 24

/* Output Width Register 1 */
#define CIF_OUT_WIDTH1                      0x7C

/* Window X Offset Register */
#define CIF_WIN_X                           0x80

/* Window Y Offset Register */
#define CIF_WIN_Y                           0x84

/* Window Width Register */
#define CIF_WIN_W                           0x88

/* Window Height Register */
#define CIF_WIN_H                           0x8C

/* Error Interrupt Request Source Mask Register */
#define CIF_ERRIRQSM                        0x90
#define CIF_ERRIRQSM_INPUT_END              (1 << 0)         // Last input line of a captured frame
#define CIF_ERRIRQSM_INPUT_END_SHIFT        0
#define CIF_ERRIRQSM_OVERRUN                (1 << 1)         // Output data rate too high
#define CIF_ERRIRQSM_OVERRUN_SHIFT          1
#define CIF_ERRIRQSM_UNK2                   (1 << 2)
#define CIF_ERRIRQSM_UNK2_SHIFT             2

/* Error Interrupt Request Source Status Register */
#define CIF_ERRIRQSS                        0x94
#define CIF_ERRIRQSS_INPUT_END              (1 << 0)         // Last input line of a captured frame
#define CIF_ERRIRQSS_INPUT_END_SHIFT        0
#define CIF_ERRIRQSS_OVERRUN                (1 << 1)         // Output data rate too high
#define CIF_ERRIRQSS_OVERRUN_SHIFT          1
#define CIF_ERRIRQSS_UNK2                   (1 << 2)
#define CIF_ERRIRQSS_UNK2_SHIFT             2

/* Error Interrupt Request Source Clear Register */
#define CIF_ERRIRQSC                        0x98
#define CIF_ERRIRQSC_INPUT_END              (1 << 0)         // Last input line of a captured frame
#define CIF_ERRIRQSC_INPUT_END_SHIFT        0
#define CIF_ERRIRQSC_OVERRUN                (1 << 1)         // Output data rate too high
#define CIF_ERRIRQSC_OVERRUN_SHIFT          1
#define CIF_ERRIRQSC_UNK2                   (1 << 2)
#define CIF_ERRIRQSC_UNK2_SHIFT             2

/* Raw Interrupt Status Register */
#define CIF_RIS                             0xA0
#define CIF_RIS_MBL                         (1 << 0)         // Macroblock line (16 output lines) written
#define CIF_RIS_MBL_SHIFT                   0
#define CIF_RIS_FRAME                       (1 << 1)         // Frame complete
#define CIF_RIS_FRAME_SHIFT                 1
#define CIF_RIS_ERR                         (1 << 2)         // Unmasked error source in ERRIRQSS
#define CIF_RIS_ERR_SHIFT                   2

/* Interrupt Mask Register */
#define CIF_IMSC                            0xA4
#define CIF_IMSC_MBL                        (1 << 0)         // Macroblock line (16 output lines) written
#define CIF_IMSC_MBL_SHIFT                  0
#define CIF_IMSC_FRAME                      (1 << 1)         // Frame complete
#define CIF_IMSC_FRAME_SHIFT                1
#define CIF_IMSC_ERR                        (1 << 2)         // Unmasked error source in ERRIRQSS
#define CIF_IMSC_ERR_SHIFT                  2

/* Masked Interrupt Status Register */
#define CIF_MIS                             0xA8
#define CIF_MIS_MBL                         (1 << 0)         // Macroblock line (16 output lines) written
#define CIF_MIS_MBL_SHIFT                   0
#define CIF_MIS_FRAME                       (1 << 1)         // Frame complete
#define CIF_MIS_FRAME_SHIFT                 1
#define CIF_MIS_ERR                         (1 << 2)         // Unmasked error source in ERRIRQSS
#define CIF_MIS_ERR_SHIFT                   2

/* Interrupt Clear Register */
#define CIF_ICR                             0xAC
#define CIF_ICR_MBL                         (1 << 0)         // Macroblock line (16 output lines) written
#define CIF_ICR_MBL_SHIFT                   0
#define CIF_ICR_FRAME                       (1 << 1)         // Frame complete
#define CIF_ICR_FRAME_SHIFT                 1
#define CIF_ICR_ERR                         (1 << 2)         // Unmasked error source in ERRIRQSS
#define CIF_ICR_ERR_SHIFT                   2

/* Interrupt Set Register */
#define CIF_ISR                             0xB0
#define CIF_ISR_MBL                         (1 << 0)         // Macroblock line (16 output lines) written
#define CIF_ISR_MBL_SHIFT                   0
#define CIF_ISR_FRAME                       (1 << 1)         // Frame complete
#define CIF_ISR_FRAME_SHIFT                 1
#define CIF_ISR_ERR                         (1 << 2)         // Unmasked error source in ERRIRQSS
#define CIF_ISR_ERR_SHIFT                   2

extern const DebugRegs ifx_cif_debug_regs;
