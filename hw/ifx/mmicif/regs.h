#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// MMICIF [MOD_NUM=F053, MOD_REV=12, MOD_32BIT=C0]
// Multi Media Controller Interface
#define MMICIF_IO_SIZE                      0x00100000
#define MMICIF_MMAP_BASE                    0x2000000
#define MMICIF_MMAP_SIZE                    0x1000000

/* Clock Control Register */
#define MMICIF_CLC                          0x00

/* Identification Register */
#define MMICIF_ID                           0x04

/* Interface Configuration Register */
#define MMICIF_CONFIG                       0x08
#define MMICIF_CONFIG_BURST_CLK             (1 << 0)         // Period of the burst clock (CIF_PD pad, output ALT2) in module clocks
#define MMICIF_CONFIG_BURST_CLK_SHIFT       0
#define MMICIF_CONFIG_BURST_CLK_2           0x0
#define MMICIF_CONFIG_BURST_CLK_4           0x1
#define MMICIF_CONFIG_RX_EN                 (1 << 1)         // Enable reception through the FIFO
#define MMICIF_CONFIG_RX_EN_SHIFT           1
#define MMICIF_CONFIG_PADS                  (0x3 << 2)       // A non-zero value takes the pads away from the parallel bus
#define MMICIF_CONFIG_PADS_SHIFT            2
#define MMICIF_CONFIG_BURST_ADDR            (1 << 4)         // Drive the address phase of TIMB on the data lines for burst accesses too
#define MMICIF_CONFIG_BURST_ADDR_SHIFT      4

/* DMA Request Pacing Register */
#define MMICIF_DMAPACE                      0x10
#define MMICIF_DMAPACE_INTERVAL             (0xF << 0)       // Spacing of the DMA requests in units of 32 module clocks; 0 does not delay them, 9 to 15 raise none
#define MMICIF_DMAPACE_INTERVAL_SHIFT       0

/* Access Timeout Register; a longer window access or FIFO transfer is cut off and raises RIS.TIMEOUT, the window access also aborts */
#define MMICIF_TIMEOUT                      0x14
#define MMICIF_TIMEOUT_CYCLES               (0x3FF << 0)     // Longest access in module clocks, 0 disables the timeout
#define MMICIF_TIMEOUT_CYCLES_SHIFT         0

/* FIFO Configuration Register */
#define MMICIF_FIFOCFG                      0x18
#define MMICIF_FIFOCFG_RXBS                 (0x3 << 0)       // RX burst size
#define MMICIF_FIFOCFG_RXBS_SHIFT           0
#define MMICIF_FIFOCFG_RXBS_1_WORD          0x0
#define MMICIF_FIFOCFG_RXBS_2_WORD          0x1
#define MMICIF_FIFOCFG_RXBS_4_WORD          0x2
#define MMICIF_FIFOCFG_TXBS                 (0x3 << 4)       // TX burst size
#define MMICIF_FIFOCFG_TXBS_SHIFT           4
#define MMICIF_FIFOCFG_TXBS_1_WORD          0x0
#define MMICIF_FIFOCFG_TXBS_2_WORD          0x10
#define MMICIF_FIFOCFG_TXBS_4_WORD          0x20
#define MMICIF_FIFOCFG_RXFA                 (0x3 << 8)       // RX FIFO alignment: bytes per character
#define MMICIF_FIFOCFG_RXFA_SHIFT           8
#define MMICIF_FIFOCFG_RXFA_1               0x0
#define MMICIF_FIFOCFG_RXFA_2               0x100
#define MMICIF_FIFOCFG_RXFA_4               0x200
#define MMICIF_FIFOCFG_TXFA                 (0x3 << 12)      // TX FIFO alignment: bytes per character
#define MMICIF_FIFOCFG_TXFA_SHIFT           12
#define MMICIF_FIFOCFG_TXFA_1               0x0
#define MMICIF_FIFOCFG_TXFA_2               0x1000
#define MMICIF_FIFOCFG_TXFA_4               0x2000
#define MMICIF_FIFOCFG_RXFC                 (1 << 16)        // MRPSCTRL controls the reception
#define MMICIF_FIFOCFG_RXFC_SHIFT           16
#define MMICIF_FIFOCFG_TXFC                 (1 << 17)        // TPSCTRL controls the requests; when clear, BREQ is raised while the FIFO has room
#define MMICIF_FIFOCFG_TXFC_SHIFT           17

/* Maximum Received Packet Size Control Register; with CONFIG.RX_EN a written size starts reading the bus at FIFOADDR into the FIFO, the next one waits until the current reception ends */
#define MMICIF_MRPSCTRL                     0x1C
#define MMICIF_MRPSCTRL_MRPS                (0x3FFF << 0)    // Characters to receive
#define MMICIF_MRPSCTRL_MRPS_SHIFT          0

/* Received Packet Size Status Register */
#define MMICIF_RPSSTAT                      0x20
#define MMICIF_RPSSTAT_RPS                  (0x3FFF << 0)    // Characters received
#define MMICIF_RPSSTAT_RPS_SHIFT            0

/* Transmit Packet Size Control Register; a written size becomes the length of the next transmission (at once when idle) and then reads as zero */
#define MMICIF_TPSCTRL                      0x24
#define MMICIF_TPSCTRL_TPS                  (0x3FFF << 0)    // Characters to transmit
#define MMICIF_TPSCTRL_TPS_SHIFT            0

/* Filled FIFO Stages Status Register */
#define MMICIF_FFSSTAT                      0x28
#define MMICIF_FFSSTAT_FFS                  (0x3F << 0)      // Filled FIFO stages, for transmission and reception
#define MMICIF_FFSSTAT_FFS_SHIFT            0

/* FIFO Address Register; bus address of FIFO transmissions and receptions in the MMICIF address space (MMAP window at 0x02000000) */
#define MMICIF_FIFOADDR                     0x2C
#define MMICIF_FIFOADDR_ADDR                (0xFFFFFF << 2)
#define MMICIF_FIFOADDR_ADDR_SHIFT          2

/* Bus Configuration Register; set 0, 1 and 2 serve the 16 MiB windows at 0x01000000 (DIF_CS1 pad), 0x02000000 (DIF_CS2 pad) and 0x03000000 */
#define MMICIF_BUSCON0                      0x30
#define MMICIF_BUSCON1                      0x44
#define MMICIF_BUSCON2                      0x58
#define MMICIF_BUSCON_PORTW                 (1 << 0)         // Port width
#define MMICIF_BUSCON_PORTW_SHIFT           0
#define MMICIF_BUSCON_PORTW_16BIT           0x0
#define MMICIF_BUSCON_PORTW_8BIT            0x1
#define MMICIF_BUSCON_BURST_EN              (1 << 2)         // Enable burst accesses
#define MMICIF_BUSCON_BURST_EN_SHIFT        2
#define MMICIF_BUSCON_WAIT_EN               (1 << 3)         // Let the WAIT input (CIF_PCLK pad) hold the access
#define MMICIF_BUSCON_WAIT_EN_SHIFT         3
#define MMICIF_BUSCON_WAIT_SINGLE           (1 << 4)         // With WAIT_EN, let WAIT hold single accesses too: chip select stays active until WAIT is released
#define MMICIF_BUSCON_WAIT_SINGLE_SHIFT     4
#define MMICIF_BUSCON_BURST_SLOW            (1 << 5)         // Longer interval between the beats of a read burst
#define MMICIF_BUSCON_BURST_SLOW_SHIFT      5
#define MMICIF_BUSCON_BURST_SHORT           (0x3 << 6)       // Bus access for AHB transfers that are no fixed-length burst
#define MMICIF_BUSCON_BURST_SHORT_SHIFT     6
#define MMICIF_BUSCON_BURST_SHORT_BEATS2    0x0
#define MMICIF_BUSCON_BURST_SHORT_SINGLE    0x40
#define MMICIF_BUSCON_BURST_SHORT_BEATS4    0x80
#define MMICIF_BUSCON_BURST_LEN             (0x3 << 8)       // Longest read burst
#define MMICIF_BUSCON_BURST_LEN_SHIFT       8
#define MMICIF_BUSCON_BURST_LEN_BEATS2      0x0
#define MMICIF_BUSCON_BURST_LEN_BEATS4      0x100
#define MMICIF_BUSCON_BURST_LEN_BEATS8      0x200
#define MMICIF_BUSCON_AUX_OUT               (0x3 << 10)      // Signal of the auxiliary output (CIF_HSYNC ALT1, CLKOUT2 ALT2 or CIF_PD ALT1 pad); DATA is active from RDACT to RDDEACT on reads and writes
#define MMICIF_BUSCON_AUX_OUT_SHIFT         10
#define MMICIF_BUSCON_AUX_OUT_OFF           0x0
#define MMICIF_BUSCON_AUX_OUT_CS            0x400
#define MMICIF_BUSCON_AUX_OUT_WR            0x800
#define MMICIF_BUSCON_AUX_OUT_DATA          0xC00
#define MMICIF_BUSCON_WAITINV               (1 << 12)        // WAIT input is active high
#define MMICIF_BUSCON_WAITINV_SHIFT         12

/* Timing Set Register A; every position counts module clocks from the start of the bus cycle */
#define MMICIF_TIMA0                        0x34
#define MMICIF_TIMA1                        0x48
#define MMICIF_TIMA2                        0x5C
#define MMICIF_TIMA_CYCLE                   (0x1F << 0)      // Bus cycle length in module clocks
#define MMICIF_TIMA_CYCLE_SHIFT             0
#define MMICIF_TIMA_RD_SAMPLE               (0x1F << 8)      // Read data sampled, at most CYCLE
#define MMICIF_TIMA_RD_SAMPLE_SHIFT         8
#define MMICIF_TIMA_WR_DATA_START           (0x1F << 16)     // Write data driven
#define MMICIF_TIMA_WR_DATA_START_SHIFT     16
#define MMICIF_TIMA_WR_DATA_END             (0x1F << 24)     // Write data released
#define MMICIF_TIMA_WR_DATA_END_SHIFT       24

/* Timing Set Register B */
#define MMICIF_TIMB0                        0x38
#define MMICIF_TIMB1                        0x4C
#define MMICIF_TIMB2                        0x60
#define MMICIF_TIMB_AD_ADDR_START           (0x1F << 0)      // Address bits 16:1 driven on the data lines (multiplexed address phase)
#define MMICIF_TIMB_AD_ADDR_START_SHIFT     0
#define MMICIF_TIMB_AD_ADDR_END             (0x1F << 8)      // Address released from the data lines; no address phase when not above AD_ADDR_START
#define MMICIF_TIMB_AD_ADDR_END_SHIFT       8
#define MMICIF_TIMB_ADDR_START              (0x1F << 16)     // Address bit 17 driven on the DIF_CD pad (output ALT2)
#define MMICIF_TIMB_ADDR_START_SHIFT        16

/* Timing Set Register C */
#define MMICIF_TIMC0                        0x3C
#define MMICIF_TIMC1                        0x50
#define MMICIF_TIMC2                        0x64
#define MMICIF_TIMC_CSACT                   (0x1F << 0)      // Chip select asserted
#define MMICIF_TIMC_CSACT_SHIFT             0
#define MMICIF_TIMC_CSDEACT                 (0x1F << 8)      // Chip select released; WAIT is sampled up to this position
#define MMICIF_TIMC_CSDEACT_SHIFT           8
#define MMICIF_TIMC_CSINV                   (1 << 15)        // Chip select active high
#define MMICIF_TIMC_CSINV_SHIFT             15
#define MMICIF_TIMC_ADVACT                  (0x1F << 16)     // Address strobe asserted (DIF_CD pad, output ALT1), once per access or burst; 31 in ADVACT and ADVDEACT keeps it idle
#define MMICIF_TIMC_ADVACT_SHIFT            16
#define MMICIF_TIMC_ADVDEACT                (0x1F << 24)     // Address strobe released
#define MMICIF_TIMC_ADVDEACT_SHIFT          24
#define MMICIF_TIMC_ADVINV                  (1U << 31)       // Address strobe active high
#define MMICIF_TIMC_ADVINV_SHIFT            31

/* Timing Set Register D */
#define MMICIF_TIMD0                        0x40
#define MMICIF_TIMD1                        0x54
#define MMICIF_TIMD2                        0x68
#define MMICIF_TIMD_WRACT                   (0x1F << 0)      // Write strobe asserted
#define MMICIF_TIMD_WRACT_SHIFT             0
#define MMICIF_TIMD_WRDEACT                 (0x1F << 8)      // Write strobe released
#define MMICIF_TIMD_WRDEACT_SHIFT           8
#define MMICIF_TIMD_WRINV                   (1 << 15)        // Write strobe active high
#define MMICIF_TIMD_WRINV_SHIFT             15
#define MMICIF_TIMD_RDACT                   (0x1F << 16)     // Read strobe asserted
#define MMICIF_TIMD_RDACT_SHIFT             16
#define MMICIF_TIMD_RDDEACT                 (0x1F << 24)     // Read strobe released
#define MMICIF_TIMD_RDDEACT_SHIFT           24
#define MMICIF_TIMD_RDINV                   (1U << 31)       // Read strobe active high
#define MMICIF_TIMD_RDINV_SHIFT             31

/* Raw Interrupt Status Register */
#define MMICIF_RIS                          0x6C
#define MMICIF_RIS_LSREQ                    (1 << 0)         // Last single request
#define MMICIF_RIS_LSREQ_SHIFT              0
#define MMICIF_RIS_SREQ                     (1 << 1)         // Single request
#define MMICIF_RIS_SREQ_SHIFT               1
#define MMICIF_RIS_LBREQ                    (1 << 2)         // Last burst request
#define MMICIF_RIS_LBREQ_SHIFT              2
#define MMICIF_RIS_BREQ                     (1 << 3)         // Burst request
#define MMICIF_RIS_BREQ_SHIFT               3
#define MMICIF_RIS_TIMEOUT                  (1 << 4)         // Window access or FIFO transfer longer than TIMEOUT.CYCLES
#define MMICIF_RIS_TIMEOUT_SHIFT            4
#define MMICIF_RIS_TXF_OFL                  (1 << 5)         // Write to a full transmit FIFO
#define MMICIF_RIS_TXF_OFL_SHIFT            5
#define MMICIF_RIS_RXF_UFL                  (1 << 6)         // Read of an empty receive FIFO
#define MMICIF_RIS_RXF_UFL_SHIFT            6
#define MMICIF_RIS_UNK7                     (1 << 7)
#define MMICIF_RIS_UNK7_SHIFT               7

/* Interrupt Mask Control Register */
#define MMICIF_IMSC                         0x70
#define MMICIF_IMSC_LSREQ                   (1 << 0)         // Last single request
#define MMICIF_IMSC_LSREQ_SHIFT             0
#define MMICIF_IMSC_SREQ                    (1 << 1)         // Single request
#define MMICIF_IMSC_SREQ_SHIFT              1
#define MMICIF_IMSC_LBREQ                   (1 << 2)         // Last burst request
#define MMICIF_IMSC_LBREQ_SHIFT             2
#define MMICIF_IMSC_BREQ                    (1 << 3)         // Burst request
#define MMICIF_IMSC_BREQ_SHIFT              3
#define MMICIF_IMSC_TIMEOUT                 (1 << 4)         // Window access or FIFO transfer longer than TIMEOUT.CYCLES
#define MMICIF_IMSC_TIMEOUT_SHIFT           4
#define MMICIF_IMSC_TXF_OFL                 (1 << 5)         // Write to a full transmit FIFO
#define MMICIF_IMSC_TXF_OFL_SHIFT           5
#define MMICIF_IMSC_RXF_UFL                 (1 << 6)         // Read of an empty receive FIFO
#define MMICIF_IMSC_RXF_UFL_SHIFT           6
#define MMICIF_IMSC_UNK7                    (1 << 7)
#define MMICIF_IMSC_UNK7_SHIFT              7

/* Masked Interrupt Status Register */
#define MMICIF_MIS                          0x74
#define MMICIF_MIS_LSREQ                    (1 << 0)         // Last single request
#define MMICIF_MIS_LSREQ_SHIFT              0
#define MMICIF_MIS_SREQ                     (1 << 1)         // Single request
#define MMICIF_MIS_SREQ_SHIFT               1
#define MMICIF_MIS_LBREQ                    (1 << 2)         // Last burst request
#define MMICIF_MIS_LBREQ_SHIFT              2
#define MMICIF_MIS_BREQ                     (1 << 3)         // Burst request
#define MMICIF_MIS_BREQ_SHIFT               3
#define MMICIF_MIS_TIMEOUT                  (1 << 4)         // Window access or FIFO transfer longer than TIMEOUT.CYCLES
#define MMICIF_MIS_TIMEOUT_SHIFT            4
#define MMICIF_MIS_TXF_OFL                  (1 << 5)         // Write to a full transmit FIFO
#define MMICIF_MIS_TXF_OFL_SHIFT            5
#define MMICIF_MIS_RXF_UFL                  (1 << 6)         // Read of an empty receive FIFO
#define MMICIF_MIS_RXF_UFL_SHIFT            6
#define MMICIF_MIS_UNK7                     (1 << 7)
#define MMICIF_MIS_UNK7_SHIFT               7

/* Interrupt Clear Register */
#define MMICIF_ICR                          0x78
#define MMICIF_ICR_LSREQ                    (1 << 0)         // Last single request
#define MMICIF_ICR_LSREQ_SHIFT              0
#define MMICIF_ICR_SREQ                     (1 << 1)         // Single request
#define MMICIF_ICR_SREQ_SHIFT               1
#define MMICIF_ICR_LBREQ                    (1 << 2)         // Last burst request
#define MMICIF_ICR_LBREQ_SHIFT              2
#define MMICIF_ICR_BREQ                     (1 << 3)         // Burst request
#define MMICIF_ICR_BREQ_SHIFT               3
#define MMICIF_ICR_TIMEOUT                  (1 << 4)         // Window access or FIFO transfer longer than TIMEOUT.CYCLES
#define MMICIF_ICR_TIMEOUT_SHIFT            4
#define MMICIF_ICR_TXF_OFL                  (1 << 5)         // Write to a full transmit FIFO
#define MMICIF_ICR_TXF_OFL_SHIFT            5
#define MMICIF_ICR_RXF_UFL                  (1 << 6)         // Read of an empty receive FIFO
#define MMICIF_ICR_RXF_UFL_SHIFT            6
#define MMICIF_ICR_UNK7                     (1 << 7)
#define MMICIF_ICR_UNK7_SHIFT               7

/* Interrupt Set Register */
#define MMICIF_ISR                          0x7C
#define MMICIF_ISR_LSREQ                    (1 << 0)         // Last single request
#define MMICIF_ISR_LSREQ_SHIFT              0
#define MMICIF_ISR_SREQ                     (1 << 1)         // Single request
#define MMICIF_ISR_SREQ_SHIFT               1
#define MMICIF_ISR_LBREQ                    (1 << 2)         // Last burst request
#define MMICIF_ISR_LBREQ_SHIFT              2
#define MMICIF_ISR_BREQ                     (1 << 3)         // Burst request
#define MMICIF_ISR_BREQ_SHIFT               3
#define MMICIF_ISR_TIMEOUT                  (1 << 4)         // Window access or FIFO transfer longer than TIMEOUT.CYCLES
#define MMICIF_ISR_TIMEOUT_SHIFT            4
#define MMICIF_ISR_TXF_OFL                  (1 << 5)         // Write to a full transmit FIFO
#define MMICIF_ISR_TXF_OFL_SHIFT            5
#define MMICIF_ISR_RXF_UFL                  (1 << 6)         // Read of an empty receive FIFO
#define MMICIF_ISR_RXF_UFL_SHIFT            6
#define MMICIF_ISR_UNK7                     (1 << 7)
#define MMICIF_ISR_UNK7_SHIFT               7

/* DMA Request Enable Register */
#define MMICIF_DMAE                         0x80
#define MMICIF_DMAE_LSREQ                   (1 << 0)         // Last single request
#define MMICIF_DMAE_LSREQ_SHIFT             0
#define MMICIF_DMAE_SREQ                    (1 << 1)         // Single request
#define MMICIF_DMAE_SREQ_SHIFT              1
#define MMICIF_DMAE_LBREQ                   (1 << 2)         // Last burst request
#define MMICIF_DMAE_LBREQ_SHIFT             2
#define MMICIF_DMAE_BREQ                    (1 << 3)         // Burst request
#define MMICIF_DMAE_BREQ_SHIFT              3

/* Transmit FIFO Data Register */
#define MMICIF_TXD0                         0x4000
#define MMICIF_TXD1                         0x4004

/* Receive FIFO Data Register */
#define MMICIF_RXD                          0x8000

extern const DebugRegs ifx_mmicif_debug_regs;
