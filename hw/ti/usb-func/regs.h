#pragma once

#include "qemu/debug-regs.h"

// USB_FUNC
// USB function controller (W2FC) (SPRU677 section 12)
#define USB_FUNC_IO_SIZE                            0x00000100
/* Revision */
#define USB_FUNC_REV                                0x00
#define USB_FUNC_REV_Rev_nb                         (0xFF << 0)      // Revision number
#define USB_FUNC_REV_Rev_nb_SHIFT                   0

/* Endpoint selection */
#define USB_FUNC_EP_NUM                             0x04
#define USB_FUNC_EP_NUM_EP_Num                      (0xF << 0)       // Endpoint number
#define USB_FUNC_EP_NUM_EP_Num_SHIFT                0
#define USB_FUNC_EP_NUM_EP_Dir                      (1 << 4)         // Endpoint direction
#define USB_FUNC_EP_NUM_EP_Dir_SHIFT                4
#define USB_FUNC_EP_NUM_EP_Dir_OUT                  0x0
#define USB_FUNC_EP_NUM_EP_Dir_IN                   0x10
#define USB_FUNC_EP_NUM_EP_Sel                      (1 << 5)         // TX/RX FIFO select: access STAT_FLG, RXFSTAT and DATA of the selected endpoint
#define USB_FUNC_EP_NUM_EP_Sel_SHIFT                5
#define USB_FUNC_EP_NUM_Setup_Sel                   (1 << 6)         // Setup FIFO select: read the EP0 setup FIFO through DATA
#define USB_FUNC_EP_NUM_Setup_Sel_SHIFT             6

/* Transmit/receive FIFO data of the selected endpoint */
#define USB_FUNC_DATA                               0x08

/* Control of the selected endpoint; set only, reads 0 */
#define USB_FUNC_CTRL                               0x0C
#define USB_FUNC_CTRL_Reset_EP                      (1 << 0)         // Endpoint reset (non-control)
#define USB_FUNC_CTRL_Reset_EP_SHIFT                0
#define USB_FUNC_CTRL_Clr_EP                        (1 << 1)         // Clear endpoint
#define USB_FUNC_CTRL_Clr_EP_SHIFT                  1
#define USB_FUNC_CTRL_Set_FIFO_En                   (1 << 2)         // Set FIFO enable (non-isochronous)
#define USB_FUNC_CTRL_Set_FIFO_En_SHIFT             2
#define USB_FUNC_CTRL_Set_Halt                      (1 << 6)         // Set halt endpoint (non-isochronous)
#define USB_FUNC_CTRL_Set_Halt_SHIFT                6
#define USB_FUNC_CTRL_Clr_Halt                      (1 << 7)         // Clear halt endpoint (non-isochronous)
#define USB_FUNC_CTRL_Clr_Halt_SHIFT                7

/* Status flag of the selected endpoint */
#define USB_FUNC_STAT_FLG                           0x10
#define USB_FUNC_STAT_FLG_Non_ISO_FIFO_Full         (1 << 0)         // Non-isochronous FIFO full
#define USB_FUNC_STAT_FLG_Non_ISO_FIFO_Full_SHIFT   0
#define USB_FUNC_STAT_FLG_Non_ISO_FIFO_Empty        (1 << 1)         // Non-isochronous FIFO empty
#define USB_FUNC_STAT_FLG_Non_ISO_FIFO_Empty_SHIFT  1
#define USB_FUNC_STAT_FLG_FIFO_En                   (1 << 2)         // FIFO enable status (non-isochronous)
#define USB_FUNC_STAT_FLG_FIFO_En_SHIFT             2
#define USB_FUNC_STAT_FLG_ACK                       (1 << 3)         // Transaction acknowledge (non-isochronous)
#define USB_FUNC_STAT_FLG_ACK_SHIFT                 3
#define USB_FUNC_STAT_FLG_NAK                       (1 << 4)         // Transaction non-acknowledge (non-isochronous)
#define USB_FUNC_STAT_FLG_NAK_SHIFT                 4
#define USB_FUNC_STAT_FLG_STALL                     (1 << 5)         // Transaction stall (non-isochronous)
#define USB_FUNC_STAT_FLG_STALL_SHIFT               5
#define USB_FUNC_STAT_FLG_EP_Halted                 (1 << 6)         // Endpoint halted flag (non-isochronous)
#define USB_FUNC_STAT_FLG_EP_Halted_SHIFT           6
#define USB_FUNC_STAT_FLG_ISO_FIFO_Full             (1 << 8)         // Isochronous FIFO full
#define USB_FUNC_STAT_FLG_ISO_FIFO_Full_SHIFT       8
#define USB_FUNC_STAT_FLG_ISO_FIFO_Empty            (1 << 9)         // Isochronous FIFO empty
#define USB_FUNC_STAT_FLG_ISO_FIFO_Empty_SHIFT      9
#define USB_FUNC_STAT_FLG_ISO_Err                   (1 << 12)        // Isochronous receive data error (isochronous OUT)
#define USB_FUNC_STAT_FLG_ISO_Err_SHIFT             12
#define USB_FUNC_STAT_FLG_Data_Flush                (1 << 13)        // Isochronous receive data flush (isochronous OUT)
#define USB_FUNC_STAT_FLG_Data_Flush_SHIFT          13
#define USB_FUNC_STAT_FLG_Miss_In                   (1 << 14)        // Isochronous missed IN token for the previous frame (isochronous IN)
#define USB_FUNC_STAT_FLG_Miss_In_SHIFT             14

/* Receive FIFO status of the selected endpoint */
#define USB_FUNC_RXFSTAT                            0x14
#define USB_FUNC_RXFSTAT_RXF_Count                  (0x3FF << 0)     // Receive FIFO byte count
#define USB_FUNC_RXFSTAT_RXF_Count_SHIFT            0

/* System configuration 1 */
#define USB_FUNC_SYSCON1                            0x18
#define USB_FUNC_SYSCON1_Pullup_En                  (1 << 0)         // External pullup enable; 0 also forces the 48-MHz USB clock off
#define USB_FUNC_SYSCON1_Pullup_En_SHIFT            0
#define USB_FUNC_SYSCON1_SOFF_Dis                   (1 << 1)         // Shutoff disable
#define USB_FUNC_SYSCON1_SOFF_Dis_SHIFT             1
#define USB_FUNC_SYSCON1_Self_Pwr                   (1 << 2)         // Self-powered
#define USB_FUNC_SYSCON1_Self_Pwr_SHIFT             2
#define USB_FUNC_SYSCON1_Self_Pwr_BUS_POWERED       0x0
#define USB_FUNC_SYSCON1_Self_Pwr_SELF_POWERED      0x4
#define USB_FUNC_SYSCON1_Nak_En                     (1 << 4)         // NAK enable
#define USB_FUNC_SYSCON1_Nak_En_SHIFT               4
#define USB_FUNC_SYSCON1_Cfg_Lock                   (1 << 8)         // Device configuration locked
#define USB_FUNC_SYSCON1_Cfg_Lock_SHIFT             8

/* System configuration 2; set only, reads 0 */
#define USB_FUNC_SYSCON2                            0x1C
#define USB_FUNC_SYSCON2_Clr_Cfg                    (1 << 2)         // Clear configured
#define USB_FUNC_SYSCON2_Clr_Cfg_SHIFT              2
#define USB_FUNC_SYSCON2_Dev_Cfg                    (1 << 3)         // Device configured
#define USB_FUNC_SYSCON2_Dev_Cfg_SHIFT              3
#define USB_FUNC_SYSCON2_Stall_Cmd                  (1 << 5)         // Stall command
#define USB_FUNC_SYSCON2_Stall_Cmd_SHIFT            5
#define USB_FUNC_SYSCON2_Rmt_Wkp                    (1 << 6)         // Remote wakeup
#define USB_FUNC_SYSCON2_Rmt_Wkp_SHIFT              6

/* Device status */
#define USB_FUNC_DEVSTAT                            0x20
#define USB_FUNC_DEVSTAT_ATT                        (1 << 0)         // Attached state
#define USB_FUNC_DEVSTAT_ATT_SHIFT                  0
#define USB_FUNC_DEVSTAT_DEF                        (1 << 1)         // Default state
#define USB_FUNC_DEVSTAT_DEF_SHIFT                  1
#define USB_FUNC_DEVSTAT_ADD                        (1 << 2)         // Addressed state
#define USB_FUNC_DEVSTAT_ADD_SHIFT                  2
#define USB_FUNC_DEVSTAT_CFG                        (1 << 3)         // Configured state
#define USB_FUNC_DEVSTAT_CFG_SHIFT                  3
#define USB_FUNC_DEVSTAT_SUS                        (1 << 4)         // Suspended state
#define USB_FUNC_DEVSTAT_SUS_SHIFT                  4
#define USB_FUNC_DEVSTAT_USB_Reset                  (1 << 5)         // USB reset signaling is active
#define USB_FUNC_DEVSTAT_USB_Reset_SHIFT            5
#define USB_FUNC_DEVSTAT_R_WK_OK                    (1 << 6)         // Remote wakeup granted
#define USB_FUNC_DEVSTAT_R_WK_OK_SHIFT              6

/* Start of frame */
#define USB_FUNC_SOF                                0x24
#define USB_FUNC_SOF_TS                             (0x7FF << 0)     // Time stamp number
#define USB_FUNC_SOF_TS_SHIFT                       0
#define USB_FUNC_SOF_TS_OK                          (1 << 11)        // Time stamp OK
#define USB_FUNC_SOF_TS_OK_SHIFT                    11
#define USB_FUNC_SOF_FT_Lock                        (1 << 12)        // Frame timer locked
#define USB_FUNC_SOF_FT_Lock_SHIFT                  12

/* Interrupt enable */
#define USB_FUNC_IRQ_EN                             0x28
#define USB_FUNC_IRQ_EN_EP0_IE                      (1 << 0)         // EP0 transactions interrupt enable
#define USB_FUNC_IRQ_EN_EP0_IE_SHIFT                0
#define USB_FUNC_IRQ_EN_DS_Chg_IE                   (1 << 3)         // Device state changed interrupt enable
#define USB_FUNC_IRQ_EN_DS_Chg_IE_SHIFT             3
#define USB_FUNC_IRQ_EN_EPn_TX_IE                   (1 << 4)         // Transmit endpoint n interrupt enable (non-isochronous)
#define USB_FUNC_IRQ_EN_EPn_TX_IE_SHIFT             4
#define USB_FUNC_IRQ_EN_EPn_RX_IE                   (1 << 5)         // Receive endpoint n interrupt enable (non-isochronous)
#define USB_FUNC_IRQ_EN_EPn_RX_IE_SHIFT             5
#define USB_FUNC_IRQ_EN_SOF_IE                      (1 << 7)         // Start-of-frame interrupt enable
#define USB_FUNC_IRQ_EN_SOF_IE_SHIFT                7

/* DMA interrupt enable */
#define USB_FUNC_DMA_IRQ_EN                         0x2C
#define USB_FUNC_DMA_IRQ_EN_RX0_EOT_IE              (1 << 0)         // Receive DMA channel 0 end of transfer interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX0_EOT_IE_SHIFT        0
#define USB_FUNC_DMA_IRQ_EN_RX0_Cnt_IE              (1 << 1)         // Receive DMA channel 0 transactions count interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX0_Cnt_IE_SHIFT        1
#define USB_FUNC_DMA_IRQ_EN_TX0_Done_IE             (1 << 2)         // Transmit DMA channel 0 done interrupt enable
#define USB_FUNC_DMA_IRQ_EN_TX0_Done_IE_SHIFT       2
#define USB_FUNC_DMA_IRQ_EN_RX1_EOT_IE              (1 << 4)         // Receive DMA channel 1 end of transfer interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX1_EOT_IE_SHIFT        4
#define USB_FUNC_DMA_IRQ_EN_RX1_Cnt_IE              (1 << 5)         // Receive DMA channel 1 transactions count interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX1_Cnt_IE_SHIFT        5
#define USB_FUNC_DMA_IRQ_EN_TX1_Done_IE             (1 << 6)         // Transmit DMA channel 1 done interrupt enable
#define USB_FUNC_DMA_IRQ_EN_TX1_Done_IE_SHIFT       6
#define USB_FUNC_DMA_IRQ_EN_RX2_EOT_IE              (1 << 8)         // Receive DMA channel 2 end of transfer interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX2_EOT_IE_SHIFT        8
#define USB_FUNC_DMA_IRQ_EN_RX2_Cnt_IE              (1 << 9)         // Receive DMA channel 2 transactions count interrupt enable
#define USB_FUNC_DMA_IRQ_EN_RX2_Cnt_IE_SHIFT        9
#define USB_FUNC_DMA_IRQ_EN_TX2_Done_IE             (1 << 10)        // Transmit DMA channel 2 done interrupt enable
#define USB_FUNC_DMA_IRQ_EN_TX2_Done_IE_SHIFT       10

/* Interrupt source; write 1 to clear */
#define USB_FUNC_IRQ_SRC                            0x30
#define USB_FUNC_IRQ_SRC_EP0_TX                     (1 << 0)         // EP0 IN transactions interrupt flag
#define USB_FUNC_IRQ_SRC_EP0_TX_SHIFT               0
#define USB_FUNC_IRQ_SRC_EP0_RX                     (1 << 1)         // EP0 OUT transactions interrupt flag
#define USB_FUNC_IRQ_SRC_EP0_RX_SHIFT               1
#define USB_FUNC_IRQ_SRC_Setup                      (1 << 2)         // Setup transaction interrupt flag; cleared by Setup_Sel
#define USB_FUNC_IRQ_SRC_Setup_SHIFT                2
#define USB_FUNC_IRQ_SRC_DS_Chg                     (1 << 3)         // Device state changed interrupt flag
#define USB_FUNC_IRQ_SRC_DS_Chg_SHIFT               3
#define USB_FUNC_IRQ_SRC_EPn_TX                     (1 << 4)         // EPn IN transactions interrupt flag
#define USB_FUNC_IRQ_SRC_EPn_TX_SHIFT               4
#define USB_FUNC_IRQ_SRC_EPn_RX                     (1 << 5)         // EPn OUT transactions interrupt flag
#define USB_FUNC_IRQ_SRC_EPn_RX_SHIFT               5
#define USB_FUNC_IRQ_SRC_SOF                        (1 << 7)         // Start-of-frame interrupt flag
#define USB_FUNC_IRQ_SRC_SOF_SHIFT                  7
#define USB_FUNC_IRQ_SRC_RXn_EOT                    (1 << 8)         // Receive DMA channel n end of transfer interrupt flag (non-isochronous)
#define USB_FUNC_IRQ_SRC_RXn_EOT_SHIFT              8
#define USB_FUNC_IRQ_SRC_RXn_Cnt                    (1 << 9)         // Receive DMA channel n transactions count interrupt flag (non-isochronous)
#define USB_FUNC_IRQ_SRC_RXn_Cnt_SHIFT              9
#define USB_FUNC_IRQ_SRC_TXn_Done                   (1 << 10)        // Transmit DMA channel n done interrupt flag (non-isochronous)
#define USB_FUNC_IRQ_SRC_TXn_Done_SHIFT             10

/* Non-isochronous endpoint interrupt status */
#define USB_FUNC_EPN_STAT                           0x34
#define USB_FUNC_EPN_STAT_EPn_TX_IT_src             (0xF << 0)       // Transmit endpoint interrupt source: endpoint number
#define USB_FUNC_EPN_STAT_EPn_TX_IT_src_SHIFT       0
#define USB_FUNC_EPN_STAT_EPn_TX_IT_src_NONE        0x0
#define USB_FUNC_EPN_STAT_EPn_RX_IT_src             (0xF << 8)       // Receive endpoint interrupt source: endpoint number
#define USB_FUNC_EPN_STAT_EPn_RX_IT_src_SHIFT       8
#define USB_FUNC_EPN_STAT_EPn_RX_IT_src_NONE        0x0

/* Non-isochronous DMA endpoint interrupt status */
#define USB_FUNC_DMAN_STAT                          0x38
#define USB_FUNC_DMAN_STAT_DMAn_TX_IT_src           (0xF << 0)       // DMA transmit interrupt source: endpoint number
#define USB_FUNC_DMAN_STAT_DMAn_TX_IT_src_SHIFT     0
#define USB_FUNC_DMAN_STAT_DMAn_TX_IT_src_NONE      0x0
#define USB_FUNC_DMAN_STAT_DMAn_RX_IT_src           (0xF << 8)       // DMA receive interrupt source: endpoint number
#define USB_FUNC_DMAN_STAT_DMAn_RX_IT_src_SHIFT     8
#define USB_FUNC_DMAN_STAT_DMAn_RX_IT_src_NONE      0x0
#define USB_FUNC_DMAN_STAT_DMAn_RX_SB               (1 << 12)        // DMA receive single byte: an EOT DMA interrupt is pending and an odd number of bytes was received
#define USB_FUNC_DMAN_STAT_DMAn_RX_SB_SHIFT         12

/* Receive channels DMA configuration */
#define USB_FUNC_RXDMA_CFG                          0x40
#define USB_FUNC_RXDMA_CFG_RXDMA0_EP                (0xF << 0)       // Receive endpoint number for DMA channel 0
#define USB_FUNC_RXDMA_CFG_RXDMA0_EP_SHIFT          0
#define USB_FUNC_RXDMA_CFG_RXDMA0_EP_DISABLED       0x0
#define USB_FUNC_RXDMA_CFG_RXDMA1_EP                (0xF << 4)       // Receive endpoint number for DMA channel 1
#define USB_FUNC_RXDMA_CFG_RXDMA1_EP_SHIFT          4
#define USB_FUNC_RXDMA_CFG_RXDMA1_EP_DISABLED       0x0
#define USB_FUNC_RXDMA_CFG_RXDMA2_EP                (0xF << 8)       // Receive endpoint number for DMA channel 2
#define USB_FUNC_RXDMA_CFG_RXDMA2_EP_SHIFT          8
#define USB_FUNC_RXDMA_CFG_RXDMA2_EP_DISABLED       0x0

/* Transmit channels DMA configuration */
#define USB_FUNC_TXDMA_CFG                          0x44
#define USB_FUNC_TXDMA_CFG_TXDMA0_EP                (0xF << 0)       // Transmit endpoint number for DMA channel 0
#define USB_FUNC_TXDMA_CFG_TXDMA0_EP_SHIFT          0
#define USB_FUNC_TXDMA_CFG_TXDMA0_EP_DISABLED       0x0
#define USB_FUNC_TXDMA_CFG_TXDMA1_EP                (0xF << 4)       // Transmit endpoint number for DMA channel 1
#define USB_FUNC_TXDMA_CFG_TXDMA1_EP_SHIFT          4
#define USB_FUNC_TXDMA_CFG_TXDMA1_EP_DISABLED       0x0
#define USB_FUNC_TXDMA_CFG_TXDMA2_EP                (0xF << 8)       // Transmit endpoint number for DMA channel 2
#define USB_FUNC_TXDMA_CFG_TXDMA2_EP_SHIFT          8
#define USB_FUNC_TXDMA_CFG_TXDMA2_EP_DISABLED       0x0

/* DMA FIFO data */
#define USB_FUNC_DATA_DMA                           0x48

/* Transmit DMA control (TXDMA0..TXDMA2) */
#define USB_FUNC_TXDMA0                             0x50
#define USB_FUNC_TXDMA1                             0x54
#define USB_FUNC_TXDMA2                             0x58
#define USB_FUNC_TXDMA_TXn_TSC                      (0x3FF << 0)     // Transmit DMA channel n transfer size counter
#define USB_FUNC_TXDMA_TXn_TSC_SHIFT                0
#define USB_FUNC_TXDMA_TXn_Start                    (1 << 14)        // Transmit DMA channel n start
#define USB_FUNC_TXDMA_TXn_Start_SHIFT              14
#define USB_FUNC_TXDMA_TXn_EOT                      (1 << 15)        // Transmit DMA channel n end of transfer: unit of TXn_TSC
#define USB_FUNC_TXDMA_TXn_EOT_SHIFT                15
#define USB_FUNC_TXDMA_TXn_EOT_BUFFERS              0x0
#define USB_FUNC_TXDMA_TXn_EOT_BYTES                0x8000

/* Receive DMA control (RXDMA0..RXDMA2) */
#define USB_FUNC_RXDMA0                             0x60
#define USB_FUNC_RXDMA1                             0x64
#define USB_FUNC_RXDMA2                             0x68
#define USB_FUNC_RXDMA_RXn_TC                       (0xFF << 0)      // Receive DMA channel n transactions count, minus 1
#define USB_FUNC_RXDMA_RXn_TC_SHIFT                 0
#define USB_FUNC_RXDMA_RXn_Stop                     (1 << 15)        // Receive DMA channel n transfer stop after RXn_TC + 1 transactions
#define USB_FUNC_RXDMA_RXn_Stop_SHIFT               15

/* Endpoint 0 configuration */
#define USB_FUNC_EP0                                0x80
#define USB_FUNC_EP0_EP0_ptr                        (0x7FF << 0)     // Endpoint 0 pointer, in 8-byte units
#define USB_FUNC_EP0_EP0_ptr_SHIFT                  0
#define USB_FUNC_EP0_EP0_Size                       (0x3 << 12)      // Endpoint 0 FIFO size
#define USB_FUNC_EP0_EP0_Size_SHIFT                 12
#define USB_FUNC_EP0_EP0_Size_BYTES_8               0x0
#define USB_FUNC_EP0_EP0_Size_BYTES_16              0x1000
#define USB_FUNC_EP0_EP0_Size_BYTES_32              0x2000
#define USB_FUNC_EP0_EP0_Size_BYTES_64              0x3000

/* Receive endpoint n configuration (EP1_RX..EP15_RX) */
#define USB_FUNC_EP_RX0                             0x84
#define USB_FUNC_EP_RX1                             0x88
#define USB_FUNC_EP_RX2                             0x8C
#define USB_FUNC_EP_RX3                             0x90
#define USB_FUNC_EP_RX4                             0x94
#define USB_FUNC_EP_RX5                             0x98
#define USB_FUNC_EP_RX6                             0x9C
#define USB_FUNC_EP_RX7                             0xA0
#define USB_FUNC_EP_RX8                             0xA4
#define USB_FUNC_EP_RX9                             0xA8
#define USB_FUNC_EP_RX10                            0xAC
#define USB_FUNC_EP_RX11                            0xB0
#define USB_FUNC_EP_RX12                            0xB4
#define USB_FUNC_EP_RX13                            0xB8
#define USB_FUNC_EP_RX14                            0xBC
#define USB_FUNC_EP_RX_EPn_RX_ptr                   (0x7FF << 0)     // Receive endpoint n pointer, in 8-byte units; 0 is the setup FIFO
#define USB_FUNC_EP_RX_EPn_RX_ptr_SHIFT             0
#define USB_FUNC_EP_RX_EPn_RX_Iso                   (1 << 11)        // Receive isochronous endpoint n
#define USB_FUNC_EP_RX_EPn_RX_Iso_SHIFT             11
#define USB_FUNC_EP_RX_EPn_RX_Size                  (0x3 << 12)      // Receive endpoint n size; isochronous sizes use bits 14-12 (128, 256, 512 bytes)
#define USB_FUNC_EP_RX_EPn_RX_Size_SHIFT            12
#define USB_FUNC_EP_RX_EPn_RX_Size_BYTES_8          0x0
#define USB_FUNC_EP_RX_EPn_RX_Size_BYTES_16         0x1000
#define USB_FUNC_EP_RX_EPn_RX_Size_BYTES_32         0x2000
#define USB_FUNC_EP_RX_EPn_RX_Size_BYTES_64         0x3000
#define USB_FUNC_EP_RX_EPn_RX_Db                    (1 << 14)        // Receive non-isochronous endpoint n double-buffer, or isochronous endpoint size bit 2
#define USB_FUNC_EP_RX_EPn_RX_Db_SHIFT              14
#define USB_FUNC_EP_RX_EPn_RX_Valid                 (1 << 15)        // Receive endpoint n valid
#define USB_FUNC_EP_RX_EPn_RX_Valid_SHIFT           15

/* Transmit endpoint n configuration (EP1_TX..EP15_TX) */
#define USB_FUNC_EP_TX0                             0xC4
#define USB_FUNC_EP_TX1                             0xC8
#define USB_FUNC_EP_TX2                             0xCC
#define USB_FUNC_EP_TX3                             0xD0
#define USB_FUNC_EP_TX4                             0xD4
#define USB_FUNC_EP_TX5                             0xD8
#define USB_FUNC_EP_TX6                             0xDC
#define USB_FUNC_EP_TX7                             0xE0
#define USB_FUNC_EP_TX8                             0xE4
#define USB_FUNC_EP_TX9                             0xE8
#define USB_FUNC_EP_TX10                            0xEC
#define USB_FUNC_EP_TX11                            0xF0
#define USB_FUNC_EP_TX12                            0xF4
#define USB_FUNC_EP_TX13                            0xF8
#define USB_FUNC_EP_TX14                            0xFC
#define USB_FUNC_EP_TX_EPn_TX_ptr                   (0x7FF << 0)     // Transmit endpoint n pointer, in 8-byte units
#define USB_FUNC_EP_TX_EPn_TX_ptr_SHIFT             0
#define USB_FUNC_EP_TX_EPn_TX_Iso                   (1 << 11)        // Transmit isochronous endpoint n
#define USB_FUNC_EP_TX_EPn_TX_Iso_SHIFT             11
#define USB_FUNC_EP_TX_EPn_TX_Size                  (0x3 << 12)      // Transmit endpoint n size; isochronous sizes use bits 14-12 (128, 256, 512 bytes)
#define USB_FUNC_EP_TX_EPn_TX_Size_SHIFT            12
#define USB_FUNC_EP_TX_EPn_TX_Size_BYTES_8          0x0
#define USB_FUNC_EP_TX_EPn_TX_Size_BYTES_16         0x1000
#define USB_FUNC_EP_TX_EPn_TX_Size_BYTES_32         0x2000
#define USB_FUNC_EP_TX_EPn_TX_Size_BYTES_64         0x3000
#define USB_FUNC_EP_TX_EPn_TX_Db                    (1 << 14)        // Transmit non-isochronous endpoint n double-buffer (DMA only), or isochronous endpoint size bit 2
#define USB_FUNC_EP_TX_EPn_TX_Db_SHIFT              14
#define USB_FUNC_EP_TX_EPn_TX_Valid                 (1 << 15)        // Transmit endpoint n valid
#define USB_FUNC_EP_TX_EPn_TX_Valid_SHIFT           15

extern const DebugRegs ti_usb_func_debug_regs;
