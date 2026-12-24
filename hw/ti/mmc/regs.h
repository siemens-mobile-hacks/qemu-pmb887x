#pragma once

#include "qemu/debug-regs.h"

// MMC
// MMC/SD host controller (SPRU680 section 1.7)
#define MMC_IO_SIZE                         0x00000060
/* MMC command */
#define MMC_CMD                             0x00
#define MMC_CMD_Cmd_Index                   (0x3F << 0)      // Command index CMD0-CMD63
#define MMC_CMD_Cmd_Index_SHIFT             0
#define MMC_CMD_OD                          (1 << 6)         // Card bus is in open-drain mode during the response
#define MMC_CMD_OD_SHIFT                    6
#define MMC_CMD_OD_PUSH_PULL                0x0
#define MMC_CMD_OD_OPEN_DRAIN               0x40
#define MMC_CMD_Init                        (1 << 7)         // Send the initialization stream (80 clocks) before the command
#define MMC_CMD_Init_SHIFT                  7
#define MMC_CMD_Response                    (0x7 << 8)       // Command response
#define MMC_CMD_Response_SHIFT              8
#define MMC_CMD_Response_NONE               0x0
#define MMC_CMD_Response_R1                 0x100
#define MMC_CMD_Response_R2                 0x200
#define MMC_CMD_Response_R3                 0x300
#define MMC_CMD_Response_R4                 0x400
#define MMC_CMD_Response_R5                 0x500
#define MMC_CMD_Response_R6                 0x600
#define MMC_CMD_Busy                        (1 << 11)        // Command with busy response (R1b)
#define MMC_CMD_Busy_SHIFT                  11
#define MMC_CMD_Type                        (0x3 << 12)      // Command type; adtc also resets the FIFO
#define MMC_CMD_Type_SHIFT                  12
#define MMC_CMD_Type_BC                     0x0
#define MMC_CMD_Type_BCR                    0x1000
#define MMC_CMD_Type_AC                     0x2000
#define MMC_CMD_Type_ADTC                   0x3000
#define MMC_CMD_SHR                         (1 << 14)        // Stream command (adtc) or broadcast host response (bc)
#define MMC_CMD_SHR_SHIFT                   14
#define MMC_CMD_SHR_NORMAL                  0x0
#define MMC_CMD_SHR_STREAM_OR_HOST_RESPONSE 0x4000
#define MMC_CMD_DDir                        (1 << 15)        // Data direction, valid for type adtc
#define MMC_CMD_DDir_SHIFT                  15
#define MMC_CMD_DDir_WRITE                  0x0
#define MMC_CMD_DDir_READ                   0x8000

/* MMC argument low: command argument bits 15-0 */
#define MMC_ARGL                            0x04

/* MMC argument high: command argument bits 31-16 */
#define MMC_ARGH                            0x08

/* MMC system configuration */
#define MMC_CON                             0x0C
#define MMC_CON_Clk_div                     (0xFF << 0)      // Clock divider: 48-MHz reference clock / Clk_div
#define MMC_CON_Clk_div_SHIFT               0
#define MMC_CON_Clk_div_DISABLED            0x0
#define MMC_CON_Power_up                    (1 << 11)        // Power-up control: card powered up and controller core enabled
#define MMC_CON_Power_up_SHIFT              11
#define MMC_CON_Mode                        (0x3 << 12)      // Operating mode select
#define MMC_CON_Mode_SHIFT                  12
#define MMC_CON_Mode_MMC_SD                 0x0
#define MMC_CON_Mode_SPI_MODE1              0x1000
#define MMC_CON_Mode_SYSTEST                0x2000
#define MMC_CON_Mode_SPI_MODE2              0x3000
#define MMC_CON_DW                          (1 << 15)        // Data bus width, SD card only
#define MMC_CON_DW_SHIFT                    15
#define MMC_CON_DW_BITS_1                   0x0
#define MMC_CON_DW_BITS_4                   0x8000

/* MMC status; write 1 to clear */
#define MMC_STAT                            0x10
#define MMC_STAT_End_of_Cmd                 (1 << 0)         // End-of-command phase
#define MMC_STAT_End_of_Cmd_SHIFT           0
#define MMC_STAT_Card_Busy                  (1 << 2)         // Card enter busy state
#define MMC_STAT_Card_Busy_SHIFT            2
#define MMC_STAT_Block_RS                   (1 << 3)         // Block received/sent
#define MMC_STAT_Block_RS_SHIFT             3
#define MMC_STAT_EOF_Busy                   (1 << 4)         // Card exit busy state
#define MMC_STAT_EOF_Busy_SHIFT             4
#define MMC_STAT_Data_timeout               (1 << 5)         // Data-response time-out (no response)
#define MMC_STAT_Data_timeout_SHIFT         5
#define MMC_STAT_Data_CRC                   (1 << 6)         // Data-CRC error
#define MMC_STAT_Data_CRC_SHIFT             6
#define MMC_STAT_Cmd_timeout                (1 << 7)         // Command-response time-out (no response)
#define MMC_STAT_Cmd_timeout_SHIFT          7
#define MMC_STAT_Cmd_CRC                    (1 << 8)         // Command-CRC error
#define MMC_STAT_Cmd_CRC_SHIFT              8
#define MMC_STAT_A_Full                     (1 << 10)        // Buffer almost-full
#define MMC_STAT_A_Full_SHIFT               10
#define MMC_STAT_A_Empty                    (1 << 11)        // Buffer almost-empty
#define MMC_STAT_A_Empty_SHIFT              11
#define MMC_STAT_OCR_busy                   (1 << 12)        // OCR is busy (following CMD1 or ACMD41)
#define MMC_STAT_OCR_busy_SHIFT             12
#define MMC_STAT_Card_IRQ                   (1 << 13)        // Card IRQ was received (following CMD40)
#define MMC_STAT_Card_IRQ_SHIFT             13
#define MMC_STAT_Card_Err                   (1 << 14)        // Card-status error exists in response
#define MMC_STAT_Card_Err_SHIFT             14

/* MMC system interrupt enable */
#define MMC_IE                              0x14
#define MMC_IE_End_of_Cmd_IE                (1 << 0)         // End-of-command interrupt enable
#define MMC_IE_End_of_Cmd_IE_SHIFT          0
#define MMC_IE_Card_Busy_IE                 (1 << 2)         // Card enter busy state interrupt enable
#define MMC_IE_Card_Busy_IE_SHIFT           2
#define MMC_IE_Block_RS_IE                  (1 << 3)         // Block received/sent interrupt enable
#define MMC_IE_Block_RS_IE_SHIFT            3
#define MMC_IE_EOF_Busy_IE                  (1 << 4)         // Card exit busy state interrupt enable
#define MMC_IE_EOF_Busy_IE_SHIFT            4
#define MMC_IE_Data_timeout_IE              (1 << 5)         // Data response time-out interrupt enable
#define MMC_IE_Data_timeout_IE_SHIFT        5
#define MMC_IE_Data_CRC_IE                  (1 << 6)         // Data CRC-error interrupt enable
#define MMC_IE_Data_CRC_IE_SHIFT            6
#define MMC_IE_Cmd_timeout_IE               (1 << 7)         // Command response time-out interrupt enable
#define MMC_IE_Cmd_timeout_IE_SHIFT         7
#define MMC_IE_Cmd_CRC_IE                   (1 << 8)         // Command CRC-error interrupt enable
#define MMC_IE_Cmd_CRC_IE_SHIFT             8
#define MMC_IE_A_Full_IE                    (1 << 10)        // Buffer almost-full interrupt enable
#define MMC_IE_A_Full_IE_SHIFT              10
#define MMC_IE_A_Empty_IE                   (1 << 11)        // Buffer almost-empty interrupt enable
#define MMC_IE_A_Empty_IE_SHIFT             11
#define MMC_IE_OCR_busy_IE                  (1 << 12)        // OCR busy interrupt enable
#define MMC_IE_OCR_busy_IE_SHIFT            12
#define MMC_IE_Card_IRQ_IE                  (1 << 13)        // Card IRQ interrupt enable
#define MMC_IE_Card_IRQ_IE_SHIFT            13
#define MMC_IE_Card_Err_IE                  (1 << 14)        // Card status error interrupt enable
#define MMC_IE_Card_Err_IE_SHIFT            14

/* MMC command time-out */
#define MMC_CTO                             0x18
#define MMC_CTO_CTO                         (0xFF << 0)      // Command time-out in clock cycles; 0xFE and 0xFF cannot be used
#define MMC_CTO_CTO_SHIFT                   0
#define MMC_CTO_CTO_DISABLED                0x0

/* MMC data time-out: clock cycles, x1024 with SDIO.DTO_PS_En; 0 disables */
#define MMC_DTO                             0x1C

/* MMC TX/RX FIFO data (32 x 16 bits) */
#define MMC_DATA                            0x20

/* MMC block length */
#define MMC_BLEN                            0x24
#define MMC_BLEN_BLEN                       (0x7FF << 0)     // Block length in bytes minus 1; reads the remaining count
#define MMC_BLEN_BLEN_SHIFT                 0

/* MMC number of blocks */
#define MMC_NBLK                            0x28
#define MMC_NBLK_NBLK                       (0x7FF << 0)     // Number of blocks minus 1; reads the remaining count
#define MMC_NBLK_NBLK_SHIFT                 0

/* MMC buffer configuration */
#define MMC_BUF                             0x2C
#define MMC_BUF_AE_Level                    (0x1F << 0)      // Buffer almost-empty level in words
#define MMC_BUF_AE_Level_SHIFT              0
#define MMC_BUF_TX_DMA_En                   (1 << 7)         // Transmit DMA-channel enable
#define MMC_BUF_TX_DMA_En_SHIFT             7
#define MMC_BUF_AF_Level                    (0x1F << 8)      // Buffer almost-full level: words in the buffer minus 1
#define MMC_BUF_AF_Level_SHIFT              8
#define MMC_BUF_RX_DMA_En                   (1 << 15)        // Receive DMA-channel enable
#define MMC_BUF_RX_DMA_En_SHIFT             15

/* MMC serial port interface */
#define MMC_SPI                             0x30
#define MMC_SPI_POL                         (1 << 0)         // Clock polarity
#define MMC_SPI_POL_SHIFT                   0
#define MMC_SPI_POL_RISING                  0x0
#define MMC_SPI_POL_FALLING                 0x1
#define MMC_SPI_PHA                         (1 << 1)         // Clock phase
#define MMC_SPI_PHA_SHIFT                   1
#define MMC_SPI_CSD                         (1 << 2)         // Chip-select disable: forces the selected CS inactive (high)
#define MMC_SPI_CSD_SHIFT                   2
#define MMC_SPI_CSM                         (1 << 3)         // Chip-select mode
#define MMC_SPI_CSM_SHIFT                   3
#define MMC_SPI_CSM_AUTO                    0x0
#define MMC_SPI_CSM_MANUAL                  0x8
#define MMC_SPI_CS                          (0x3 << 4)       // Chip-select control
#define MMC_SPI_CS_SHIFT                    4
#define MMC_SPI_CS_NONE                     0x0
#define MMC_SPI_CS_CS1                      0x10
#define MMC_SPI_CS_CS2                      0x20
#define MMC_SPI_CS_CS3                      0x30
#define MMC_SPI_TCSS                        (0x3 << 8)       // Chip-select setup time
#define MMC_SPI_TCSS_SHIFT                  8
#define MMC_SPI_TCSS_CYCLES_1               0x0
#define MMC_SPI_TCSS_CYCLES_2               0x100
#define MMC_SPI_TCSS_CYCLES_3               0x200
#define MMC_SPI_TCSS_CYCLES_4               0x300
#define MMC_SPI_TCSH                        (0x3 << 10)      // Chip-select hold time
#define MMC_SPI_TCSH_SHIFT                  10
#define MMC_SPI_TCSH_CYCLES_0_5             0x0
#define MMC_SPI_TCSH_CYCLES_1_5             0x400
#define MMC_SPI_TCSH_CYCLES_2_5             0x800
#define MMC_SPI_TCSH_CYCLES_3_5             0xC00
#define MMC_SPI_WnR                         (1 << 14)        // Write/not read: BLEN decrements on a byte sent (1) or received (0)
#define MMC_SPI_WnR_SHIFT                   14
#define MMC_SPI_Start                       (1 << 15)        // Start SPI transfer; reads as 0
#define MMC_SPI_Start_SHIFT                 15

/* MMC SDIO mode configuration */
#define MMC_SDIO                            0x34
#define MMC_SDIO_DTO_PS_En                  (1 << 5)         // Data-time-out prescaler enable
#define MMC_SDIO_DTO_PS_En_SHIFT            5
#define MMC_SDIO_DTO_PS_En_X1               0x0
#define MMC_SDIO_DTO_PS_En_X1024            0x20
#define MMC_SDIO_CER1_3_En                  (1 << 13)        // Card-status error on bit 3 of response R1 enable
#define MMC_SDIO_CER1_3_En_SHIFT            13

/* MMC system test */
#define MMC_SYST                            0x38
#define MMC_SYST_CS1_dat                    (1 << 1)         // C/S1 output signal data value
#define MMC_SYST_CS1_dat_SHIFT              1
#define MMC_SYST_CS2_dat                    (1 << 2)         // C/S2 output signal data value
#define MMC_SYST_CS2_dat_SHIFT              2
#define MMC_SYST_CS3_dat                    (1 << 3)         // C/S3 output signal data value
#define MMC_SYST_CS3_dat_SHIFT              3
#define MMC_SYST_SPI_CK_dat                 (1 << 4)         // SPI clock output signal data value
#define MMC_SYST_SPI_CK_dat_SHIFT           4
#define MMC_SYST_MMC_CK_dat                 (1 << 5)         // MMC clock output signal data value
#define MMC_SYST_MMC_CK_dat_SHIFT           5
#define MMC_SYST_CMD_dat                    (1 << 6)         // CMD/SO input/output signal data value
#define MMC_SYST_CMD_dat_SHIFT              6
#define MMC_SYST_CMD_dir                    (1 << 7)         // CMD/SO signal direction
#define MMC_SYST_CMD_dir_SHIFT              7
#define MMC_SYST_CMD_dir_INPUT              0x0
#define MMC_SYST_CMD_dir_OUTPUT             0x80
#define MMC_SYST_DAT0_dat                   (1 << 8)         // DAT0/SI input/output signal data value
#define MMC_SYST_DAT0_dat_SHIFT             8
#define MMC_SYST_DAT1_dat                   (1 << 9)         // DAT1 input/output signal data value
#define MMC_SYST_DAT1_dat_SHIFT             9
#define MMC_SYST_DAT2_dat                   (1 << 10)        // DAT2 input/output signal data value
#define MMC_SYST_DAT2_dat_SHIFT             10
#define MMC_SYST_DAT3_dat                   (1 << 11)        // DAT3 input/output signal data value
#define MMC_SYST_DAT3_dat_SHIFT             11
#define MMC_SYST_DAT_dir                    (1 << 12)        // DAT3-DAT0 signals direction
#define MMC_SYST_DAT_dir_SHIFT              12
#define MMC_SYST_DAT_dir_INPUT              0x0
#define MMC_SYST_DAT_dir_OUTPUT             0x1000
#define MMC_SYST_RDY_dat                    (1 << 13)        // Ready/busy input signal data value
#define MMC_SYST_RDY_dat_SHIFT              13

/* MMC module version */
#define MMC_REV                             0x3C
#define MMC_REV_REV                         (0xFF << 0)      // Module-version number: major in bits 7-4, minor in bits 3-0
#define MMC_REV_REV_SHIFT                   0

/* MMC command response (MMC_RSP0..MMC_RSP7) */
#define MMC_RSP0                            0x40
#define MMC_RSP1                            0x44
#define MMC_RSP2                            0x48
#define MMC_RSP3                            0x4C
#define MMC_RSP4                            0x50
#define MMC_RSP5                            0x54
#define MMC_RSP6                            0x58
#define MMC_RSP7                            0x5C

extern const DebugRegs ti_mmc_debug_regs;
