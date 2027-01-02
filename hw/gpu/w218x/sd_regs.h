#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// W218X_SD
// ATI Imageon W218x SD core, a memory window at MC_ENHIO_MEM_START + 0x2000 (0x202000 after reset)
/* A write sends the command */
#define W218X_SD_CMD                                0x000
#define W218X_SD_CMD_INDEX                          MAKE_64BIT_MASK(0, 6)    // Command index
#define W218X_SD_CMD_INDEX_SHIFT                    0
#define W218X_SD_CMD_TYPE                           MAKE_64BIT_MASK(6, 2)    // 1: application command
#define W218X_SD_CMD_TYPE_SHIFT                     6
#define W218X_SD_CMD_MODE                           MAKE_64BIT_MASK(8, 8)    // Response and data mode (ati-sd)
#define W218X_SD_CMD_MODE_SHIFT                     8
#define W218X_SD_CMD_MODE_BY_INDEX                  0x0
#define W218X_SD_CMD_MODE_SHORT_1                   0x100
#define W218X_SD_CMD_MODE_SHORT_2                   0x200
#define W218X_SD_CMD_MODE_NONE                      0x300
#define W218X_SD_CMD_MODE_SHORT                     0x400
#define W218X_SD_CMD_MODE_SHORT_BUSY                0x500
#define W218X_SD_CMD_MODE_LONG                      0x600
#define W218X_SD_CMD_MODE_SHORT_UNCHECKED           0x700

/* Card port, reset 0x100 */
#define W218X_SD_PORTSEL                            0x004

/* Argument bits 15:0 */
#define W218X_SD_ARG0                               0x008

/* Argument bits 31:16 */
#define W218X_SD_ARG1                               0x00C

/* Stop control */
#define W218X_SD_STOP                               0x010
#define W218X_SD_STOP_STP                           BIT(0)                   // Stop the transfer
#define W218X_SD_STOP_STP_SHIFT                     0
#define W218X_SD_STOP_SEC                           BIT(8)                   // Count sectors with SECCNT
#define W218X_SD_STOP_SEC_SHIFT                     8

/* Sector count */
#define W218X_SD_SECCNT                             0x014

/* Response bits 23:8 */
#define W218X_SD_RSP0                               0x018

/* Response bits 39:24 */
#define W218X_SD_RSP1                               0x01C

/* Response bits 55:40 */
#define W218X_SD_RSP2                               0x020

/* Response bits 71:56 */
#define W218X_SD_RSP3                               0x024

/* Response bits 87:72 */
#define W218X_SD_RSP4                               0x028

/* Response bits 103:88 */
#define W218X_SD_RSP5                               0x02C

/* Response bits 119:104 */
#define W218X_SD_RSP6                               0x030

/* Response bits 127:120 */
#define W218X_SD_RSP7                               0x034

/* Card and transfer status; writing 0 clears an event */
#define W218X_SD_INFO1                              0x038
#define W218X_SD_INFO1_RESPONSE_END                 BIT(0)                   // The command ended, with or without an error (ati-sd)
#define W218X_SD_INFO1_RESPONSE_END_SHIFT           0
#define W218X_SD_INFO1_ACCESS_END                   BIT(2)                   // The data command ended, also when its response failed (ati-sd)
#define W218X_SD_INFO1_ACCESS_END_SHIFT             2
#define W218X_SD_INFO1_CD_REMOVED                   BIT(3)                   // The CD pin went high (ati-sd)
#define W218X_SD_INFO1_CD_REMOVED_SHIFT             3
#define W218X_SD_INFO1_CD_INSERTED                  BIT(4)                   // The CD pin went low (ati-sd)
#define W218X_SD_INFO1_CD_INSERTED_SHIFT            4
#define W218X_SD_INFO1_CD                           BIT(5)                   // 1 while the CD pin is low (ati-sd)
#define W218X_SD_INFO1_CD_SHIFT                     5
#define W218X_SD_INFO1_WP                           BIT(7)                   // 1 while the WP pin is low (ati-sd)
#define W218X_SD_INFO1_WP_SHIFT                     7
#define W218X_SD_INFO1_DAT3_REMOVED                 BIT(8)                   // DAT3 went low (ati-sd)
#define W218X_SD_INFO1_DAT3_REMOVED_SHIFT           8
#define W218X_SD_INFO1_DAT3_INSERTED                BIT(9)                   // DAT3 went high (ati-sd)
#define W218X_SD_INFO1_DAT3_INSERTED_SHIFT          9
#define W218X_SD_INFO1_DAT3                         BIT(10)                  // DAT3 level (ati-sd)
#define W218X_SD_INFO1_DAT3_SHIFT                   10

/* Errors and buffer status; writing 0 clears an event */
#define W218X_SD_INFO2                              0x03C
#define W218X_SD_INFO2_ERR_INDEX                    BIT(0)                   // The response has another index; not checked for CMD2, CMD9 and ACMD41 (ati-sd)
#define W218X_SD_INFO2_ERR_INDEX_SHIFT              0
#define W218X_SD_INFO2_ERR_CRC                      BIT(1)                   // CRC error
#define W218X_SD_INFO2_ERR_CRC_SHIFT                1
#define W218X_SD_INFO2_ERR_END                      BIT(2)                   // End bit error (ati-sd)
#define W218X_SD_INFO2_ERR_END_SHIFT                2
#define W218X_SD_INFO2_ERR_DATA_TIMEOUT             BIT(3)                   // Data timeout
#define W218X_SD_INFO2_ERR_DATA_TIMEOUT_SHIFT       3
#define W218X_SD_INFO2_ERR_OVERFLOW                 BIT(4)                   // Buffer read beyond its data
#define W218X_SD_INFO2_ERR_OVERFLOW_SHIFT           4
#define W218X_SD_INFO2_ERR_UNDERFLOW                BIT(5)                   // Buffer written beyond its space
#define W218X_SD_INFO2_ERR_UNDERFLOW_SHIFT          5
#define W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT         BIT(6)                   // No response, 704 SD clocks after the command write (ati-sd)
#define W218X_SD_INFO2_ERR_RESPONSE_TIMEOUT_SHIFT   6
#define W218X_SD_INFO2_DAT0                         BIT(7)                   // DAT0 level (ati-sd)
#define W218X_SD_INFO2_DAT0_SHIFT                   7
#define W218X_SD_INFO2_READ_READY                   BIT(8)                   // The buffer has a sector to read
#define W218X_SD_INFO2_READ_READY_SHIFT             8
#define W218X_SD_INFO2_WRITE_READY                  BIT(9)                   // The buffer takes a sector
#define W218X_SD_INFO2_WRITE_READY_SHIFT            9
#define W218X_SD_INFO2_BUSY                         BIT(14)                  // A command runs (ati-sd)
#define W218X_SD_INFO2_BUSY_SHIFT                   14
#define W218X_SD_INFO2_ILLEGAL                      BIT(15)                  // A command was written while another one runs (ati-sd)
#define W218X_SD_INFO2_ILLEGAL_SHIFT                15

/* A set bit keeps its INFO1 event from raising the interrupt, reset 0x31D */
#define W218X_SD_INFO1_MASK                         0x040

/* A set bit keeps its INFO2 event from raising the interrupt, reset 0x837F */
#define W218X_SD_INFO2_MASK                         0x044

/* SD clock */
#define W218X_SD_CLK_CTRL                           0x048
#define W218X_SD_CLK_CTRL_DIV                       MAKE_64BIT_MASK(0, 8)    // 0 is SCLK / 2, bit n is SCLK / 2^(n+2); other values stop the core (ati-sd)
#define W218X_SD_CLK_CTRL_DIV_SHIFT                 0
#define W218X_SD_CLK_CTRL_SCLKEN                    BIT(8)                   // Drive the clock pin, which samples CMD and DAT; commands run without it but see the last levels (ati-sd)
#define W218X_SD_CLK_CTRL_SCLKEN_SHIFT              8

/* Sector size in bytes, reset 0x200 */
#define W218X_SD_SIZE                               0x04C

/* Card options */
#define W218X_SD_OPTION                             0x050
#define W218X_SD_OPTION_DETECT_TIME                 MAKE_64BIT_MASK(0, 4)    // A CD change counts after 2^(10+n) SCLK clocks, 0xF at once (ati-sd)
#define W218X_SD_OPTION_DETECT_TIME_SHIFT           0
#define W218X_SD_OPTION_DATA_TIMEOUT                MAKE_64BIT_MASK(4, 4)    // Data timeout, 2^(13+n) SD clocks
#define W218X_SD_OPTION_DATA_TIMEOUT_SHIFT          4
#define W218X_SD_OPTION_UNK14                       BIT(14)                  // Always 1
#define W218X_SD_OPTION_UNK14_SHIFT                 14
#define W218X_SD_OPTION_WIDTH                       BIT(15)                  // 1 for one data line, 0 for four
#define W218X_SD_OPTION_WIDTH_SHIFT                 15

/* Error details, reset 0x2000 */
#define W218X_SD_ERR_STS1                           0x058

/* Timeout details */
#define W218X_SD_ERR_STS2                           0x05C
#define W218X_SD_ERR_STS2_RESPONSE                  BIT(0)                   // Response timeout (ati-sd)
#define W218X_SD_ERR_STS2_RESPONSE_SHIFT            0

/* Data buffer */
#define W218X_SD_BUF0                               0x060

/* SDIO control */
#define W218X_SD_SDIO_MODE                          0x068

/* SDIO status */
#define W218X_SD_SDIO_INFO1                         0x06C

/* SDIO interrupt mask, reset 0xC007 */
#define W218X_SD_SDIO_INFO1_MASK                    0x070

/* DMA enable */
#define W218X_SD_CC_EXT_MODE                        0x0D8

/* Core reset */
#define W218X_SD_SOFT_RST                           0x1C0
#define W218X_SD_SOFT_RST_SDRST                     BIT(0)                   // 0 stops the core; the registers keep their values, RBBM_SOFT_RESET.SOFT_RESET_SD resets them (ati-sd)
#define W218X_SD_SOFT_RST_SDRST_SHIFT               0

/* Core version, reads 4 */
#define W218X_SD_VERSION                            0x1C4

/* Card power */
#define W218X_SD_PWR                                0x1E4
#define W218X_SD_PWR_PWR                            MAKE_64BIT_MASK(0, 2)    // Writable, reset 0
#define W218X_SD_PWR_PWR_SHIFT                      0

extern const DebugRegs w218x_sd_debug_regs;
