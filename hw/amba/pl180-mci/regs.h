#pragma once

#include "qemu/debug-regs.h"
#include "hw/amba/primecell-regs.h"

// MCI [AMBA PL180]
// ARM PrimeCell Multimedia Card Interface (PL180)
#define MCI_IO_SIZE                         0x00001000
/* Power control register */
#define MCI_POWER                           0x00
#define MCI_POWER_CTRL                      (0x3 << 0)           // Power supply control
#define MCI_POWER_CTRL_SHIFT                0
#define MCI_POWER_CTRL_POWER_OFF            0x0
#define MCI_POWER_CTRL_RESERVED             0x1
#define MCI_POWER_CTRL_POWER_UP             0x2
#define MCI_POWER_CTRL_POWER_ON             0x3
#define MCI_POWER_VOLTAGE                   (0xF << 2)           // Application-specific output voltage
#define MCI_POWER_VOLTAGE_SHIFT             2
#define MCI_POWER_OPENDRAIN                 (1 << 6)             // MCICMD output control
#define MCI_POWER_OPENDRAIN_SHIFT           6
#define MCI_POWER_ROD                       (1 << 7)             // Rod control
#define MCI_POWER_ROD_SHIFT                 7

/* Clock control register */
#define MCI_CLOCK                           0x04
#define MCI_CLOCK_CLKDIV                    (0xFF << 0)          // Card bus clock divisor: MCICLK frequency = MCLK / [2 * (CLKDIV + 1)]
#define MCI_CLOCK_CLKDIV_SHIFT              0
#define MCI_CLOCK_ENABLE                    (1 << 8)             // Card bus clock enable
#define MCI_CLOCK_ENABLE_SHIFT              8
#define MCI_CLOCK_PWRSAVE                   (1 << 9)             // Disable the card bus clock while the bus is idle
#define MCI_CLOCK_PWRSAVE_SHIFT             9
#define MCI_CLOCK_BYPASS                    (1 << 10)            // Bypass the clock divider and drive MCICLK from MCLK
#define MCI_CLOCK_BYPASS_SHIFT              10
#define MCI_CLOCK_WIDEBUS                   (1 << 11)            // Use MCIDAT[3:0] instead of MCIDAT0 only
#define MCI_CLOCK_WIDEBUS_SHIFT             11

/* Command argument register */
#define MCI_ARGUMENT                        0x08
#define MCI_ARGUMENT_CMDARG                 (0xFFFFFFFFU << 0)   // Command argument sent to the card
#define MCI_ARGUMENT_CMDARG_SHIFT           0

/* Command control register */
#define MCI_COMMAND                         0x0C
#define MCI_COMMAND_CMDINDEX                (0x3F << 0)          // Command index sent to the card
#define MCI_COMMAND_CMDINDEX_SHIFT          0
#define MCI_COMMAND_RESPONSE                (1 << 6)             // Wait for a response
#define MCI_COMMAND_RESPONSE_SHIFT          6
#define MCI_COMMAND_LONGRSP                 (1 << 7)             // Receive a 136-bit response
#define MCI_COMMAND_LONGRSP_SHIFT           7
#define MCI_COMMAND_INTERRUPT               (1 << 8)             // Disable the command timer and wait for an interrupt request
#define MCI_COMMAND_INTERRUPT_SHIFT         8
#define MCI_COMMAND_PENDING                 (1 << 9)             // Wait for CmdPend before sending the command
#define MCI_COMMAND_PENDING_SHIFT           9
#define MCI_COMMAND_ENABLE                  (1 << 10)            // Command path state machine enable
#define MCI_COMMAND_ENABLE_SHIFT            10

/* Response command register */
#define MCI_RESPCMD                         0x10
#define MCI_RESPCMD_RESPCMD                 (0x3F << 0)          // Command index from the last received response
#define MCI_RESPCMD_RESPCMD_SHIFT           0

/* Card status bits [31:0] for a short response or [127:96] for a long response */
#define MCI_RESPONSE0                       0x14
#define MCI_RESPONSE0_STATUS                (0xFFFFFFFFU << 0)   // Card status
#define MCI_RESPONSE0_STATUS_SHIFT          0

/* Card status bits [95:64] for a long response */
#define MCI_RESPONSE1                       0x18
#define MCI_RESPONSE1_STATUS                (0xFFFFFFFFU << 0)   // Card status
#define MCI_RESPONSE1_STATUS_SHIFT          0

/* Card status bits [63:32] for a long response */
#define MCI_RESPONSE2                       0x1C
#define MCI_RESPONSE2_STATUS                (0xFFFFFFFFU << 0)   // Card status
#define MCI_RESPONSE2_STATUS_SHIFT          0

/* Card status bits [31:1] for a long response; bit 0 is always zero */
#define MCI_RESPONSE3                       0x20
#define MCI_RESPONSE3_STATUS                (0xFFFFFFFFU << 0)   // Card status
#define MCI_RESPONSE3_STATUS_SHIFT          0

/* Data timeout register */
#define MCI_DATATIMER                       0x24
#define MCI_DATATIMER_DATATIME              (0xFFFFFFFFU << 0)   // Data timeout in card bus clock periods
#define MCI_DATATIMER_DATATIME_SHIFT        0

/* Data length register */
#define MCI_DATALENGTH                      0x28
#define MCI_DATALENGTH_DATALENGTH           (0xFFFF << 0)        // Number of data bytes to transfer
#define MCI_DATALENGTH_DATALENGTH_SHIFT     0

/* Data path state machine control register */
#define MCI_DATACTRL                        0x2C
#define MCI_DATACTRL_ENABLE                 (1 << 0)             // Data transfer enable
#define MCI_DATACTRL_ENABLE_SHIFT           0
#define MCI_DATACTRL_DIRECTION              (1 << 1)             // Data transfer direction
#define MCI_DATACTRL_DIRECTION_SHIFT        1
#define MCI_DATACTRL_DIRECTION_WRITE        0x0
#define MCI_DATACTRL_DIRECTION_READ         0x2
#define MCI_DATACTRL_MODE                   (1 << 2)             // Data transfer mode
#define MCI_DATACTRL_MODE_SHIFT             2
#define MCI_DATACTRL_MODE_BLOCK             0x0
#define MCI_DATACTRL_MODE_STREAM            0x4
#define MCI_DATACTRL_DMAENABLE              (1 << 3)             // DMA enable
#define MCI_DATACTRL_DMAENABLE_SHIFT        3
#define MCI_DATACTRL_BLOCKSIZE              (0xF << 4)           // Block length as a power of two in bytes; values 12-15 are reserved
#define MCI_DATACTRL_BLOCKSIZE_SHIFT        4

/* Remaining data counter register */
#define MCI_DATACNT                         0x30
#define MCI_DATACNT_DATACOUNT               (0xFFFF << 0)        // Number of data bytes remaining
#define MCI_DATACNT_DATACOUNT_SHIFT         0

/* Status register */
#define MCI_STATUS                          0x34
#define MCI_STATUS_CMDCRCFAIL               (1 << 0)             // Command response received with a CRC failure
#define MCI_STATUS_CMDCRCFAIL_SHIFT         0
#define MCI_STATUS_DATACRCFAIL              (1 << 1)             // Data block sent or received with a CRC failure
#define MCI_STATUS_DATACRCFAIL_SHIFT        1
#define MCI_STATUS_CMDTIMEOUT               (1 << 2)             // Command response timeout
#define MCI_STATUS_CMDTIMEOUT_SHIFT         2
#define MCI_STATUS_DATATIMEOUT              (1 << 3)             // Data timeout
#define MCI_STATUS_DATATIMEOUT_SHIFT        3
#define MCI_STATUS_TXUNDERRUN               (1 << 4)             // Transmit FIFO underrun error
#define MCI_STATUS_TXUNDERRUN_SHIFT         4
#define MCI_STATUS_RXOVERRUN                (1 << 5)             // Receive FIFO overrun error
#define MCI_STATUS_RXOVERRUN_SHIFT          5
#define MCI_STATUS_CMDRESPEND               (1 << 6)             // Command response received with a valid CRC
#define MCI_STATUS_CMDRESPEND_SHIFT         6
#define MCI_STATUS_CMDSENT                  (1 << 7)             // Command sent when no response was required
#define MCI_STATUS_CMDSENT_SHIFT            7
#define MCI_STATUS_DATAEND                  (1 << 8)             // Data counter reached zero
#define MCI_STATUS_DATAEND_SHIFT            8
#define MCI_STATUS_STARTBITERR              (1 << 9)             // Start bit was not detected on all data signals in wide bus mode
#define MCI_STATUS_STARTBITERR_SHIFT        9
#define MCI_STATUS_DATABLOCKEND             (1 << 10)            // Data block sent or received with a valid CRC
#define MCI_STATUS_DATABLOCKEND_SHIFT       10
#define MCI_STATUS_CMDACTIVE                (1 << 11)            // Command transfer is in progress
#define MCI_STATUS_CMDACTIVE_SHIFT          11
#define MCI_STATUS_TXACTIVE                 (1 << 12)            // Data transmission is in progress
#define MCI_STATUS_TXACTIVE_SHIFT           12
#define MCI_STATUS_RXACTIVE                 (1 << 13)            // Data reception is in progress
#define MCI_STATUS_RXACTIVE_SHIFT           13
#define MCI_STATUS_TXFIFOHALFEMPTY          (1 << 14)            // Transmit FIFO is half empty
#define MCI_STATUS_TXFIFOHALFEMPTY_SHIFT    14
#define MCI_STATUS_RXFIFOHALFFULL           (1 << 15)            // Receive FIFO is half full
#define MCI_STATUS_RXFIFOHALFFULL_SHIFT     15
#define MCI_STATUS_TXFIFOFULL               (1 << 16)            // Transmit FIFO is full
#define MCI_STATUS_TXFIFOFULL_SHIFT         16
#define MCI_STATUS_RXFIFOFULL               (1 << 17)            // Receive FIFO is full
#define MCI_STATUS_RXFIFOFULL_SHIFT         17
#define MCI_STATUS_TXFIFOEMPTY              (1 << 18)            // Transmit FIFO is empty
#define MCI_STATUS_TXFIFOEMPTY_SHIFT        18
#define MCI_STATUS_RXFIFOEMPTY              (1 << 19)            // Receive FIFO is empty
#define MCI_STATUS_RXFIFOEMPTY_SHIFT        19
#define MCI_STATUS_TXDATAAVLBL              (1 << 20)            // Data is available in the transmit FIFO
#define MCI_STATUS_TXDATAAVLBL_SHIFT        20
#define MCI_STATUS_RXDATAAVLBL              (1 << 21)            // Data is available in the receive FIFO
#define MCI_STATUS_RXDATAAVLBL_SHIFT        21

/* Static status flag clear register */
#define MCI_CLEAR                           0x38
#define MCI_CLEAR_CMDCRCFAILCLR             (1 << 0)             // Clear CMDCRCFAIL
#define MCI_CLEAR_CMDCRCFAILCLR_SHIFT       0
#define MCI_CLEAR_DATACRCFAILCLR            (1 << 1)             // Clear DATACRCFAIL
#define MCI_CLEAR_DATACRCFAILCLR_SHIFT      1
#define MCI_CLEAR_CMDTIMEOUTCLR             (1 << 2)             // Clear CMDTIMEOUT
#define MCI_CLEAR_CMDTIMEOUTCLR_SHIFT       2
#define MCI_CLEAR_DATATIMEOUTCLR            (1 << 3)             // Clear DATATIMEOUT
#define MCI_CLEAR_DATATIMEOUTCLR_SHIFT      3
#define MCI_CLEAR_TXUNDERRUNCLR             (1 << 4)             // Clear TXUNDERRUN
#define MCI_CLEAR_TXUNDERRUNCLR_SHIFT       4
#define MCI_CLEAR_RXOVERRUNCLR              (1 << 5)             // Clear RXOVERRUN
#define MCI_CLEAR_RXOVERRUNCLR_SHIFT        5
#define MCI_CLEAR_CMDRESPENDCLR             (1 << 6)             // Clear CMDRESPEND
#define MCI_CLEAR_CMDRESPENDCLR_SHIFT       6
#define MCI_CLEAR_CMDSENTCLR                (1 << 7)             // Clear CMDSENT
#define MCI_CLEAR_CMDSENTCLR_SHIFT          7
#define MCI_CLEAR_DATAENDCLR                (1 << 8)             // Clear DATAEND
#define MCI_CLEAR_DATAENDCLR_SHIFT          8
#define MCI_CLEAR_STARTBITERRCLR            (1 << 9)             // Clear STARTBITERR
#define MCI_CLEAR_STARTBITERRCLR_SHIFT      9
#define MCI_CLEAR_DATABLOCKENDCLR           (1 << 10)            // Clear DATABLOCKEND
#define MCI_CLEAR_DATABLOCKENDCLR_SHIFT     10

/* Interrupt 0 mask register */
#define MCI_MASK0                           0x3C
#define MCI_MASK0_CMDCRCFAIL                (1 << 0)             // Enable CMDCRCFAIL interrupt
#define MCI_MASK0_CMDCRCFAIL_SHIFT          0
#define MCI_MASK0_DATACRCFAIL               (1 << 1)             // Enable DATACRCFAIL interrupt
#define MCI_MASK0_DATACRCFAIL_SHIFT         1
#define MCI_MASK0_CMDTIMEOUT                (1 << 2)             // Enable CMDTIMEOUT interrupt
#define MCI_MASK0_CMDTIMEOUT_SHIFT          2
#define MCI_MASK0_DATATIMEOUT               (1 << 3)             // Enable DATATIMEOUT interrupt
#define MCI_MASK0_DATATIMEOUT_SHIFT         3
#define MCI_MASK0_TXUNDERRUN                (1 << 4)             // Enable TXUNDERRUN interrupt
#define MCI_MASK0_TXUNDERRUN_SHIFT          4
#define MCI_MASK0_RXOVERRUN                 (1 << 5)             // Enable RXOVERRUN interrupt
#define MCI_MASK0_RXOVERRUN_SHIFT           5
#define MCI_MASK0_CMDRESPEND                (1 << 6)             // Enable CMDRESPEND interrupt
#define MCI_MASK0_CMDRESPEND_SHIFT          6
#define MCI_MASK0_CMDSENT                   (1 << 7)             // Enable CMDSENT interrupt
#define MCI_MASK0_CMDSENT_SHIFT             7
#define MCI_MASK0_DATAEND                   (1 << 8)             // Enable DATAEND interrupt
#define MCI_MASK0_DATAEND_SHIFT             8
#define MCI_MASK0_STARTBITERR               (1 << 9)             // Enable STARTBITERR interrupt
#define MCI_MASK0_STARTBITERR_SHIFT         9
#define MCI_MASK0_DATABLOCKEND              (1 << 10)            // Enable DATABLOCKEND interrupt
#define MCI_MASK0_DATABLOCKEND_SHIFT        10
#define MCI_MASK0_CMDACTIVE                 (1 << 11)            // Enable CMDACTIVE interrupt
#define MCI_MASK0_CMDACTIVE_SHIFT           11
#define MCI_MASK0_TXACTIVE                  (1 << 12)            // Enable TXACTIVE interrupt
#define MCI_MASK0_TXACTIVE_SHIFT            12
#define MCI_MASK0_RXACTIVE                  (1 << 13)            // Enable RXACTIVE interrupt
#define MCI_MASK0_RXACTIVE_SHIFT            13
#define MCI_MASK0_TXFIFOHALFEMPTY           (1 << 14)            // Enable TXFIFOHALFEMPTY interrupt
#define MCI_MASK0_TXFIFOHALFEMPTY_SHIFT     14
#define MCI_MASK0_RXFIFOHALFFULL            (1 << 15)            // Enable RXFIFOHALFFULL interrupt
#define MCI_MASK0_RXFIFOHALFFULL_SHIFT      15
#define MCI_MASK0_TXFIFOFULL                (1 << 16)            // Enable TXFIFOFULL interrupt
#define MCI_MASK0_TXFIFOFULL_SHIFT          16
#define MCI_MASK0_RXFIFOFULL                (1 << 17)            // Enable RXFIFOFULL interrupt
#define MCI_MASK0_RXFIFOFULL_SHIFT          17
#define MCI_MASK0_TXFIFOEMPTY               (1 << 18)            // Enable TXFIFOEMPTY interrupt
#define MCI_MASK0_TXFIFOEMPTY_SHIFT         18
#define MCI_MASK0_RXFIFOEMPTY               (1 << 19)            // Enable RXFIFOEMPTY interrupt
#define MCI_MASK0_RXFIFOEMPTY_SHIFT         19
#define MCI_MASK0_TXDATAAVLBL               (1 << 20)            // Enable TXDATAAVLBL interrupt
#define MCI_MASK0_TXDATAAVLBL_SHIFT         20
#define MCI_MASK0_RXDATAAVLBL               (1 << 21)            // Enable RXDATAAVLBL interrupt
#define MCI_MASK0_RXDATAAVLBL_SHIFT         21

/* Interrupt 1 mask register */
#define MCI_MASK1                           0x40
#define MCI_MASK1_CMDCRCFAIL                (1 << 0)             // Enable CMDCRCFAIL interrupt
#define MCI_MASK1_CMDCRCFAIL_SHIFT          0
#define MCI_MASK1_DATACRCFAIL               (1 << 1)             // Enable DATACRCFAIL interrupt
#define MCI_MASK1_DATACRCFAIL_SHIFT         1
#define MCI_MASK1_CMDTIMEOUT                (1 << 2)             // Enable CMDTIMEOUT interrupt
#define MCI_MASK1_CMDTIMEOUT_SHIFT          2
#define MCI_MASK1_DATATIMEOUT               (1 << 3)             // Enable DATATIMEOUT interrupt
#define MCI_MASK1_DATATIMEOUT_SHIFT         3
#define MCI_MASK1_TXUNDERRUN                (1 << 4)             // Enable TXUNDERRUN interrupt
#define MCI_MASK1_TXUNDERRUN_SHIFT          4
#define MCI_MASK1_RXOVERRUN                 (1 << 5)             // Enable RXOVERRUN interrupt
#define MCI_MASK1_RXOVERRUN_SHIFT           5
#define MCI_MASK1_CMDRESPEND                (1 << 6)             // Enable CMDRESPEND interrupt
#define MCI_MASK1_CMDRESPEND_SHIFT          6
#define MCI_MASK1_CMDSENT                   (1 << 7)             // Enable CMDSENT interrupt
#define MCI_MASK1_CMDSENT_SHIFT             7
#define MCI_MASK1_DATAEND                   (1 << 8)             // Enable DATAEND interrupt
#define MCI_MASK1_DATAEND_SHIFT             8
#define MCI_MASK1_STARTBITERR               (1 << 9)             // Enable STARTBITERR interrupt
#define MCI_MASK1_STARTBITERR_SHIFT         9
#define MCI_MASK1_DATABLOCKEND              (1 << 10)            // Enable DATABLOCKEND interrupt
#define MCI_MASK1_DATABLOCKEND_SHIFT        10
#define MCI_MASK1_CMDACTIVE                 (1 << 11)            // Enable CMDACTIVE interrupt
#define MCI_MASK1_CMDACTIVE_SHIFT           11
#define MCI_MASK1_TXACTIVE                  (1 << 12)            // Enable TXACTIVE interrupt
#define MCI_MASK1_TXACTIVE_SHIFT            12
#define MCI_MASK1_RXACTIVE                  (1 << 13)            // Enable RXACTIVE interrupt
#define MCI_MASK1_RXACTIVE_SHIFT            13
#define MCI_MASK1_TXFIFOHALFEMPTY           (1 << 14)            // Enable TXFIFOHALFEMPTY interrupt
#define MCI_MASK1_TXFIFOHALFEMPTY_SHIFT     14
#define MCI_MASK1_RXFIFOHALFFULL            (1 << 15)            // Enable RXFIFOHALFFULL interrupt
#define MCI_MASK1_RXFIFOHALFFULL_SHIFT      15
#define MCI_MASK1_TXFIFOFULL                (1 << 16)            // Enable TXFIFOFULL interrupt
#define MCI_MASK1_TXFIFOFULL_SHIFT          16
#define MCI_MASK1_RXFIFOFULL                (1 << 17)            // Enable RXFIFOFULL interrupt
#define MCI_MASK1_RXFIFOFULL_SHIFT          17
#define MCI_MASK1_TXFIFOEMPTY               (1 << 18)            // Enable TXFIFOEMPTY interrupt
#define MCI_MASK1_TXFIFOEMPTY_SHIFT         18
#define MCI_MASK1_RXFIFOEMPTY               (1 << 19)            // Enable RXFIFOEMPTY interrupt
#define MCI_MASK1_RXFIFOEMPTY_SHIFT         19
#define MCI_MASK1_TXDATAAVLBL               (1 << 20)            // Enable TXDATAAVLBL interrupt
#define MCI_MASK1_TXDATAAVLBL_SHIFT         20
#define MCI_MASK1_RXDATAAVLBL               (1 << 21)            // Enable RXDATAAVLBL interrupt
#define MCI_MASK1_RXDATAAVLBL_SHIFT         21

/* Secure Digital memory card select register */
#define MCI_SELECT                          0x44
#define MCI_SELECT_SDCARD                   (0xF << 0)           // Secure Digital memory card address
#define MCI_SELECT_SDCARD_SHIFT             0

/* FIFO counter register */
#define MCI_FIFOCNT                         0x48
#define MCI_FIFOCNT_DATACOUNT               (0x7FFF << 0)        // Number of FIFO words remaining
#define MCI_FIFOCNT_DATACOUNT_SHIFT         0

/* Data FIFO register */
#define MCI_FIFO0                           0x80
#define MCI_FIFO1                           0x84
#define MCI_FIFO2                           0x88
#define MCI_FIFO3                           0x8C
#define MCI_FIFO4                           0x90
#define MCI_FIFO5                           0x94
#define MCI_FIFO6                           0x98
#define MCI_FIFO7                           0x9C
#define MCI_FIFO8                           0xA0
#define MCI_FIFO9                           0xA4
#define MCI_FIFO10                          0xA8
#define MCI_FIFO11                          0xAC
#define MCI_FIFO12                          0xB0
#define MCI_FIFO13                          0xB4
#define MCI_FIFO14                          0xB8
#define MCI_FIFO15                          0xBC
#define MCI_FIFO_DATA                       (0xFFFFFFFFU << 0)   // FIFO data
#define MCI_FIFO_DATA_SHIFT                 0

/* Test control register */
#define MCI_TCR                             0x100
#define MCI_TCR_ITEN                        (1 << 0)             // Integration test enable
#define MCI_TCR_ITEN_SHIFT                  0
#define MCI_TCR_FIFOTEST                    (0x3 << 1)           // FIFO test mode
#define MCI_TCR_FIFOTEST_SHIFT              1
#define MCI_TCR_FIFOTEST_NORMAL             0x0
#define MCI_TCR_FIFOTEST_DIRECT             0x2
#define MCI_TCR_FIFOTEST_RESERVED           0x4
#define MCI_TCR_FIFOTEST_LOOPBACK           0x6
#define MCI_TCR_REGTEST                     (1 << 3)             // Bypass register hardware protection
#define MCI_TCR_REGTEST_SHIFT               3

/* Integration test input register */
#define MCI_ITIP                            0x104
#define MCI_ITIP_DMACLR                     (1 << 0)             // DMA clear input test value
#define MCI_ITIP_DMACLR_SHIFT               0
#define MCI_ITIP_DATIN                      (0xF << 1)           // Card data input values
#define MCI_ITIP_DATIN_SHIFT                1
#define MCI_ITIP_CMDIN                      (1 << 5)             // Card command input value
#define MCI_ITIP_CMDIN_SHIFT                5

/* Integration test output register */
#define MCI_ITOP                            0x108
#define MCI_ITOP_INTR0                      (1 << 0)             // Interrupt 0 output test value
#define MCI_ITOP_INTR0_SHIFT                0
#define MCI_ITOP_INTR1                      (1 << 1)             // Interrupt 1 output test value
#define MCI_ITOP_INTR1_SHIFT                1
#define MCI_ITOP_DMASREQ                    (1 << 2)             // DMA single request output test value
#define MCI_ITOP_DMASREQ_SHIFT              2
#define MCI_ITOP_DMABREQ                    (1 << 3)             // DMA burst request output test value
#define MCI_ITOP_DMABREQ_SHIFT              3
#define MCI_ITOP_DMALSREQ                   (1 << 4)             // DMA last single request output test value
#define MCI_ITOP_DMALSREQ_SHIFT             4
#define MCI_ITOP_DMALBREQ                   (1 << 5)             // DMA last burst request output test value
#define MCI_ITOP_DMALBREQ_SHIFT             5
#define MCI_ITOP_DATOUT                     (0xF << 6)           // Card data output test values
#define MCI_ITOP_DATOUT_SHIFT               6
#define MCI_ITOP_CMDOUT                     (1 << 10)            // Card command output test value
#define MCI_ITOP_CMDOUT_SHIFT               10
#define MCI_ITOP_POWER                      (1 << 11)            // Card power output test value
#define MCI_ITOP_POWER_SHIFT                11

/* Peripheral identification register 0 */
#define MCI_PERIPH_ID0                      0xFE0

/* Peripheral identification register 1 */
#define MCI_PERIPH_ID1                      0xFE4

/* Peripheral identification register 2 */
#define MCI_PERIPH_ID2                      0xFE8

/* Peripheral identification register 3 */
#define MCI_PERIPH_ID3                      0xFEC

/* PrimeCell identification register 0 */
#define MCI_PCELL_ID0                       0xFF0

/* PrimeCell identification register 1 */
#define MCI_PCELL_ID1                       0xFF4

/* PrimeCell identification register 2 */
#define MCI_PCELL_ID2                       0xFF8

/* PrimeCell identification register 3 */
#define MCI_PCELL_ID3                       0xFFC

extern const DebugRegs pl180_mci_debug_regs;
