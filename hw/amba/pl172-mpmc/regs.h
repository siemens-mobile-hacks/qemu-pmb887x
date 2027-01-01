#pragma once

#include "qemu/debug-regs.h"
#include "hw/amba/primecell-regs.h"

// MPMC [AMBA PL172]
// ARM PrimeCell MultiPort Memory Controller (PL172)
#define MPMC_IO_SIZE                                    0x00001000
/* Control */
#define MPMC_CONTROL                                    0x00
#define MPMC_CONTROL_ENABLE                             (1 << 0)         // MPMC enable
#define MPMC_CONTROL_ENABLE_SHIFT                       0
#define MPMC_CONTROL_ADDRESS_MIRROR                     (1 << 1)         // Reset memory map: static chip select 1 is mirrored onto chip selects 0 and 4
#define MPMC_CONTROL_ADDRESS_MIRROR_SHIFT               1
#define MPMC_CONTROL_LOW_POWER                          (1 << 2)         // Low-power mode
#define MPMC_CONTROL_LOW_POWER_SHIFT                    2

/* Status */
#define MPMC_STATUS                                     0x04
#define MPMC_STATUS_BUSY                                (1 << 0)         // The controller is busy
#define MPMC_STATUS_BUSY_SHIFT                          0
#define MPMC_STATUS_WRITE_BUFFER                        (1 << 1)         // The write buffers contain data
#define MPMC_STATUS_WRITE_BUFFER_SHIFT                  1
#define MPMC_STATUS_SREFACK                             (1 << 2)         // Self-refresh mode
#define MPMC_STATUS_SREFACK_SHIFT                       2

/* Configuration */
#define MPMC_CONFIG                                     0x08
#define MPMC_CONFIG_BIG_ENDIAN                          (1 << 0)         // Big-endian mode
#define MPMC_CONFIG_BIG_ENDIAN_SHIFT                    0
#define MPMC_CONFIG_CLOCK_RATIO                         (1 << 8)         // HCLK to MPMCCLKOUT ratio
#define MPMC_CONFIG_CLOCK_RATIO_SHIFT                   8
#define MPMC_CONFIG_CLOCK_RATIO_RATIO_1_1               0x0
#define MPMC_CONFIG_CLOCK_RATIO_RATIO_1_2               0x100

/* Dynamic memory control */
#define MPMC_DYNAMIC_CONTROL                            0x20
#define MPMC_DYNAMIC_CONTROL_CE                         (1 << 0)         // Drives all clock enables high all the time
#define MPMC_DYNAMIC_CONTROL_CE_SHIFT                   0
#define MPMC_DYNAMIC_CONTROL_CS                         (1 << 1)         // MPMCCLKOUT runs all the time
#define MPMC_DYNAMIC_CONTROL_CS_SHIFT                   1
#define MPMC_DYNAMIC_CONTROL_SR                         (1 << 2)         // Self-refresh request
#define MPMC_DYNAMIC_CONTROL_SR_SHIFT                   2
#define MPMC_DYNAMIC_CONTROL_MMC                        (1 << 5)         // Disables MPMCCLKOUT
#define MPMC_DYNAMIC_CONTROL_MMC_SHIFT                  5
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION             (0x3 << 7)       // SDRAM command
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION_SHIFT       7
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION_NORMAL      0x0
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION_MODE        0x80
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION_PALL        0x100
#define MPMC_DYNAMIC_CONTROL_INITIALIZATION_NOP         0x180
#define MPMC_DYNAMIC_CONTROL_DP                         (1 << 13)        // Low-power SDRAM deep-sleep mode
#define MPMC_DYNAMIC_CONTROL_DP_SHIFT                   13
#define MPMC_DYNAMIC_CONTROL_RPOUT                      (1 << 14)        // Level of nMPMCRPOUT
#define MPMC_DYNAMIC_CONTROL_RPOUT_SHIFT                14
#define MPMC_DYNAMIC_CONTROL_RPVHHOUT                   (1 << 15)        // Level of MPMCRPVHHOUT
#define MPMC_DYNAMIC_CONTROL_RPVHHOUT_SHIFT             15

/* Dynamic memory refresh timer */
#define MPMC_DYNAMIC_REFRESH                            0x24
#define MPMC_DYNAMIC_REFRESH_REFRESH                    (0x7FF << 0)     // Refresh period in units of 16 HCLK cycles, 0 disables the refresh
#define MPMC_DYNAMIC_REFRESH_REFRESH_SHIFT              0

/* Dynamic memory read configuration */
#define MPMC_DYNAMIC_READ_CONFIG                        0x28
#define MPMC_DYNAMIC_READ_CONFIG_RD                     (0x3 << 0)       // Read data strategy
#define MPMC_DYNAMIC_READ_CONFIG_RD_SHIFT               0
#define MPMC_DYNAMIC_READ_CONFIG_RD_CLOCK_DELAYED       0x0
#define MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED     0x1
#define MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED_1   0x2
#define MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED_2   0x3

/* Precharge command period */
#define MPMC_DYNAMIC_RP                                 0x30
#define MPMC_DYNAMIC_RP_TRP                             (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_RP_TRP_SHIFT                       0

/* Active to precharge command period */
#define MPMC_DYNAMIC_RAS                                0x34
#define MPMC_DYNAMIC_RAS_TRAS                           (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_RAS_TRAS_SHIFT                     0

/* Self-refresh exit time */
#define MPMC_DYNAMIC_SREX                               0x38
#define MPMC_DYNAMIC_SREX_TSREX                         (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_SREX_TSREX_SHIFT                   0

/* Last data out to active command time */
#define MPMC_DYNAMIC_APR                                0x3C
#define MPMC_DYNAMIC_APR_TAPR                           (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_APR_TAPR_SHIFT                     0

/* Data in to active command time */
#define MPMC_DYNAMIC_DAL                                0x40
#define MPMC_DYNAMIC_DAL_TDAL                           (0xF << 0)       // Clock cycles
#define MPMC_DYNAMIC_DAL_TDAL_SHIFT                     0

/* Write recovery time */
#define MPMC_DYNAMIC_WR                                 0x44
#define MPMC_DYNAMIC_WR_TWR                             (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_WR_TWR_SHIFT                       0

/* Active to active command period */
#define MPMC_DYNAMIC_RC                                 0x48
#define MPMC_DYNAMIC_RC_TRC                             (0x1F << 0)      // Clock cycles minus 1
#define MPMC_DYNAMIC_RC_TRC_SHIFT                       0

/* Auto-refresh period */
#define MPMC_DYNAMIC_RFC                                0x4C
#define MPMC_DYNAMIC_RFC_TRFC                           (0x1F << 0)      // Clock cycles minus 1
#define MPMC_DYNAMIC_RFC_TRFC_SHIFT                     0

/* Exit self-refresh to active command time */
#define MPMC_DYNAMIC_XSR                                0x50
#define MPMC_DYNAMIC_XSR_TXSR                           (0x1F << 0)      // Clock cycles minus 1
#define MPMC_DYNAMIC_XSR_TXSR_SHIFT                     0

/* Active bank A to active bank B time */
#define MPMC_DYNAMIC_RRD                                0x54
#define MPMC_DYNAMIC_RRD_TRRD                           (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_RRD_TRRD_SHIFT                     0

/* Load mode register to active command time */
#define MPMC_DYNAMIC_MRD                                0x58
#define MPMC_DYNAMIC_MRD_TMRD                           (0xF << 0)       // Clock cycles minus 1
#define MPMC_DYNAMIC_MRD_TMRD_SHIFT                     0

/* Static memory extended wait */
#define MPMC_STATIC_EXTENDED_WAIT                       0x80
#define MPMC_STATIC_EXTENDED_WAIT_EXTENDEDWAIT          (0x3FF << 0)     // External wait time-out: (n + 1) * 16 clock cycles
#define MPMC_STATIC_EXTENDED_WAIT_EXTENDEDWAIT_SHIFT    0

/* Dynamic memory configuration of chip select 4 + n */
#define MPMC_DYNAMIC_CONFIG0                            0x100
#define MPMC_DYNAMIC_CONFIG1                            0x120
#define MPMC_DYNAMIC_CONFIG2                            0x140
#define MPMC_DYNAMIC_CONFIG3                            0x160
#define MPMC_DYNAMIC_CONFIG_MD                          (0x3 << 3)       // Memory device
#define MPMC_DYNAMIC_CONFIG_MD_SHIFT                    3
#define MPMC_DYNAMIC_CONFIG_MD_SDRAM                    0x0
#define MPMC_DYNAMIC_CONFIG_MD_LOW_POWER_SDRAM          0x8
#define MPMC_DYNAMIC_CONFIG_MD_SYNCFLASH                0x10
#define MPMC_DYNAMIC_CONFIG_AM                          (0x3F << 7)      // Address mapping, bits 12:7: device width in 8:7, device size in 11:9, bank-row-column order in 12
#define MPMC_DYNAMIC_CONFIG_AM_SHIFT                    7
#define MPMC_DYNAMIC_CONFIG_AM14                        (1 << 14)        // Address mapping, bit 14: 32-bit data bus
#define MPMC_DYNAMIC_CONFIG_AM14_SHIFT                  14
#define MPMC_DYNAMIC_CONFIG_BUFFER                      (1 << 19)        // Buffer enable
#define MPMC_DYNAMIC_CONFIG_BUFFER_SHIFT                19
#define MPMC_DYNAMIC_CONFIG_PROTECT                     (1 << 20)        // Write protect
#define MPMC_DYNAMIC_CONFIG_PROTECT_SHIFT               20

/* Dynamic memory RAS and CAS delay of chip select 4 + n */
#define MPMC_DYNAMIC_RAS_CAS0                           0x104
#define MPMC_DYNAMIC_RAS_CAS1                           0x124
#define MPMC_DYNAMIC_RAS_CAS2                           0x144
#define MPMC_DYNAMIC_RAS_CAS3                           0x164
#define MPMC_DYNAMIC_RAS_CAS_RAS                        (0x3 << 0)       // RAS latency in clock cycles
#define MPMC_DYNAMIC_RAS_CAS_RAS_SHIFT                  0
#define MPMC_DYNAMIC_RAS_CAS_CAS                        (0x3 << 8)       // CAS latency in clock cycles
#define MPMC_DYNAMIC_RAS_CAS_CAS_SHIFT                  8

/* Static memory configuration of chip select n */
#define MPMC_STATIC_CONFIG0                             0x200
#define MPMC_STATIC_CONFIG1                             0x220
#define MPMC_STATIC_CONFIG2                             0x240
#define MPMC_STATIC_CONFIG3                             0x260
#define MPMC_STATIC_CONFIG_MW                           (0x3 << 0)       // Memory width
#define MPMC_STATIC_CONFIG_MW_SHIFT                     0
#define MPMC_STATIC_CONFIG_MW_WIDTH_8                   0x0
#define MPMC_STATIC_CONFIG_MW_WIDTH_16                  0x1
#define MPMC_STATIC_CONFIG_MW_WIDTH_32                  0x2
#define MPMC_STATIC_CONFIG_PM                           (1 << 3)         // Page mode
#define MPMC_STATIC_CONFIG_PM_SHIFT                     3
#define MPMC_STATIC_CONFIG_PC                           (1 << 6)         // Chip select is active high
#define MPMC_STATIC_CONFIG_PC_SHIFT                     6
#define MPMC_STATIC_CONFIG_PB                           (1 << 7)         // Byte lane signals are low in reads
#define MPMC_STATIC_CONFIG_PB_SHIFT                     7
#define MPMC_STATIC_CONFIG_EW                           (1 << 8)         // Extended wait
#define MPMC_STATIC_CONFIG_EW_SHIFT                     8
#define MPMC_STATIC_CONFIG_BUFFER                       (1 << 19)        // Write buffer enable
#define MPMC_STATIC_CONFIG_BUFFER_SHIFT                 19
#define MPMC_STATIC_CONFIG_PROTECT                      (1 << 20)        // Write protect
#define MPMC_STATIC_CONFIG_PROTECT_SHIFT                20

/* Static memory write enable delay */
#define MPMC_STATIC_WAIT_WEN0                           0x204
#define MPMC_STATIC_WAIT_WEN1                           0x224
#define MPMC_STATIC_WAIT_WEN2                           0x244
#define MPMC_STATIC_WAIT_WEN3                           0x264
#define MPMC_STATIC_WAIT_WEN_WAITWEN                    (0xF << 0)       // Cycles from chip select to write enable minus 1
#define MPMC_STATIC_WAIT_WEN_WAITWEN_SHIFT              0

/* Static memory output enable delay */
#define MPMC_STATIC_WAIT_OEN0                           0x208
#define MPMC_STATIC_WAIT_OEN1                           0x228
#define MPMC_STATIC_WAIT_OEN2                           0x248
#define MPMC_STATIC_WAIT_OEN3                           0x268
#define MPMC_STATIC_WAIT_OEN_WAITOEN                    (0xF << 0)       // Cycles from chip select to output enable
#define MPMC_STATIC_WAIT_OEN_WAITOEN_SHIFT              0

/* Static memory read delay */
#define MPMC_STATIC_WAIT_RD0                            0x20C
#define MPMC_STATIC_WAIT_RD1                            0x22C
#define MPMC_STATIC_WAIT_RD2                            0x24C
#define MPMC_STATIC_WAIT_RD3                            0x26C
#define MPMC_STATIC_WAIT_RD_WAITRD                      (0x1F << 0)      // Read cycles minus 1
#define MPMC_STATIC_WAIT_RD_WAITRD_SHIFT                0

/* Static memory page mode read delay */
#define MPMC_STATIC_WAIT_PAGE0                          0x210
#define MPMC_STATIC_WAIT_PAGE1                          0x230
#define MPMC_STATIC_WAIT_PAGE2                          0x250
#define MPMC_STATIC_WAIT_PAGE3                          0x270
#define MPMC_STATIC_WAIT_PAGE_WAITPAGE                  (0x1F << 0)      // Cycles of the next page reads minus 1
#define MPMC_STATIC_WAIT_PAGE_WAITPAGE_SHIFT            0

/* Static memory write delay */
#define MPMC_STATIC_WAIT_WR0                            0x214
#define MPMC_STATIC_WAIT_WR1                            0x234
#define MPMC_STATIC_WAIT_WR2                            0x254
#define MPMC_STATIC_WAIT_WR3                            0x274
#define MPMC_STATIC_WAIT_WR_WAITWR                      (0x1F << 0)      // Write cycles minus 2
#define MPMC_STATIC_WAIT_WR_WAITWR_SHIFT                0

/* Static memory turn round delay */
#define MPMC_STATIC_WAIT_TURN0                          0x218
#define MPMC_STATIC_WAIT_TURN1                          0x238
#define MPMC_STATIC_WAIT_TURN2                          0x258
#define MPMC_STATIC_WAIT_TURN3                          0x278
#define MPMC_STATIC_WAIT_TURN_WAITTURN                  (0xF << 0)       // Bus turnaround cycles minus 1
#define MPMC_STATIC_WAIT_TURN_WAITTURN_SHIFT            0

/* Test control */
#define MPMC_ITCR                                       0xF00
#define MPMC_ITCR_T                                     (1 << 0)         // Test mode
#define MPMC_ITCR_T_SHIFT                               0

/* Test input */
#define MPMC_ITIP                                       0xF20
#define MPMC_ITIP_SREFREQ                               (1 << 0)         // Self-refresh request
#define MPMC_ITIP_SREFREQ_SHIFT                         0
#define MPMC_ITIP_BIGENDIAN                             (1 << 1)         // Big-endian mode after reset
#define MPMC_ITIP_BIGENDIAN_SHIFT                       1
#define MPMC_ITIP_STCS1MW                               (0x3 << 2)       // Memory width of static chip select 1 after reset
#define MPMC_ITIP_STCS1MW_SHIFT                         2
#define MPMC_ITIP_STCS0POL                              (1 << 4)         // Polarity of static chip select 0 after reset
#define MPMC_ITIP_STCS0POL_SHIFT                        4
#define MPMC_ITIP_STCS1POL                              (1 << 5)         // Polarity of static chip select 1 after reset
#define MPMC_ITIP_STCS1POL_SHIFT                        5
#define MPMC_ITIP_STCS2POL                              (1 << 6)         // Polarity of static chip select 2 after reset
#define MPMC_ITIP_STCS2POL_SHIFT                        6
#define MPMC_ITIP_STCS3POL                              (1 << 7)         // Polarity of static chip select 3 after reset
#define MPMC_ITIP_STCS3POL_SHIFT                        7
#define MPMC_ITIP_STCS1PB                               (1 << 8)         // Byte lane state of static chip select 1 after reset
#define MPMC_ITIP_STCS1PB_SHIFT                         8
#define MPMC_ITIP_REL1CONFIG                            (1 << 9)         // Revision 1 configuration
#define MPMC_ITIP_REL1CONFIG_SHIFT                      9

/* Test output */
#define MPMC_ITOP                                       0xF40
#define MPMC_ITOP_SREFACK                               (1 << 0)         // Self-refresh acknowledge
#define MPMC_ITOP_SREFACK_SHIFT                         0
#define MPMC_ITOP_RPVHHOUT                              (1 << 1)         // Level of MPMCRPVHHOUT
#define MPMC_ITOP_RPVHHOUT_SHIFT                        1

/* Additional peripheral identification register 4 */
#define MPMC_PERIPH_ID4                                 0xFD0
#define MPMC_PERIPH_ID4_PORTS                           (0xF << 0)       // Number of AHB memory ports minus 1
#define MPMC_PERIPH_ID4_PORTS_SHIFT                     0
#define MPMC_PERIPH_ID4_BUFFERS                         (0xF << 4)       // Number of buffers minus 1
#define MPMC_PERIPH_ID4_BUFFERS_SHIFT                   4

/* Additional peripheral identification register 5, reserved */
#define MPMC_PERIPH_ID5                                 0xFD4

/* Additional peripheral identification register 6, reserved */
#define MPMC_PERIPH_ID6                                 0xFD8

/* Additional peripheral identification register 7, reserved */
#define MPMC_PERIPH_ID7                                 0xFDC

/* Peripheral identification register 0 */
#define MPMC_PERIPH_ID0                                 0xFE0

/* Peripheral identification register 1 */
#define MPMC_PERIPH_ID1                                 0xFE4

/* Peripheral identification register 2 */
#define MPMC_PERIPH_ID2                                 0xFE8

/* Peripheral identification register 3 */
#define MPMC_PERIPH_ID3                                 0xFEC

/* PrimeCell identification register 0 */
#define MPMC_PCELL_ID0                                  0xFF0

/* PrimeCell identification register 1 */
#define MPMC_PCELL_ID1                                  0xFF4

/* PrimeCell identification register 2 */
#define MPMC_PCELL_ID2                                  0xFF8

/* PrimeCell identification register 3 */
#define MPMC_PCELL_ID3                                  0xFFC

extern const DebugRegs pl172_mpmc_debug_regs;
