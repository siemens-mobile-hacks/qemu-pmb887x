#pragma once

#include "qemu/debug-regs.h"

// TC
// Traffic controller: IMIF, EMIFS, EMIFF (SPRU673 section 4)
#define TC_IO_SIZE                                      0x00000100
/* IMIF priority */
#define TC_IMIF_PRIO                                    0x00

/* EMIF slow priority */
#define TC_EMIFS_PRIO                                   0x04

/* EMIF fast priority */
#define TC_EMIFF_PRIO                                   0x08

/* EMIF slow interface configuration */
#define TC_EMIFS_CONFIG_REG                             0x0C
#define TC_EMIFS_CONFIG_REG_WP                          (1 << 0)         // Write protect: level of the FLASH.WP pin
#define TC_EMIFS_CONFIG_REG_WP_SHIFT                    0
#define TC_EMIFS_CONFIG_REG_BM                          (1 << 1)         // MPU boot mode, sampled from the MPU_BOOT pin at reset; swaps CS0 and CS3 decode
#define TC_EMIFS_CONFIG_REG_BM_SHIFT                    1
#define TC_EMIFS_CONFIG_REG_BM_CS0_AT_0                 0x0
#define TC_EMIFS_CONFIG_REG_BM_CS3_AT_0                 0x2
#define TC_EMIFS_CONFIG_REG_PWD_EN                      (1 << 2)         // IMIF power-down enable
#define TC_EMIFS_CONFIG_REG_PWD_EN_SHIFT                2
#define TC_EMIFS_CONFIG_REG_PDE                         (1 << 3)         // Global power-down enable for EMIFS, EMIFF and IMIF
#define TC_EMIFS_CONFIG_REG_PDE_SHIFT                   3
#define TC_EMIFS_CONFIG_REG_FR                          (1 << 4)         // Copy of the FLASH.RDY pin
#define TC_EMIFS_CONFIG_REG_FR_SHIFT                    4

/* EMIF slow chip-select configuration (EMIFS_CS0_CONFIG..EMIFS_CS3_CONFIG) */
#define TC_EMIFS_CS_CONFIG0                             0x10
#define TC_EMIFS_CS_CONFIG1                             0x14
#define TC_EMIFS_CS_CONFIG2                             0x18
#define TC_EMIFS_CS_CONFIG3                             0x1C
#define TC_EMIFS_CS_CONFIG_FCLKDIV                      (0x3 << 0)       // EMIFS internal reference clock divider
#define TC_EMIFS_CS_CONFIG_FCLKDIV_SHIFT                0
#define TC_EMIFS_CS_CONFIG_FCLKDIV_DIV1                 0x0
#define TC_EMIFS_CS_CONFIG_FCLKDIV_DIV2                 0x1
#define TC_EMIFS_CS_CONFIG_FCLKDIV_DIV4                 0x2
#define TC_EMIFS_CS_CONFIG_FCLKDIV_DIV6                 0x3
#define TC_EMIFS_CS_CONFIG_RT                           (1 << 2)         // Retime data from the external bus with the clock
#define TC_EMIFS_CS_CONFIG_RT_SHIFT                     2
#define TC_EMIFS_CS_CONFIG_RDWST                        (0xF << 4)       // Wait states for asynchronous read: RDWST + 2 cycles inserted
#define TC_EMIFS_CS_CONFIG_RDWST_SHIFT                  4
#define TC_EMIFS_CS_CONFIG_WRWST                        (0xF << 8)       // Wait states for write
#define TC_EMIFS_CS_CONFIG_WRWST_SHIFT                  8
#define TC_EMIFS_CS_CONFIG_PGWST_WELEN                  (0xF << 12)      // Reads: wait states for page mode ROM reads within a page; writes: WE pulse length
#define TC_EMIFS_CS_CONFIG_PGWST_WELEN_SHIFT            12
#define TC_EMIFS_CS_CONFIG_RDMODE                       (0x7 << 16)      // Read mode
#define TC_EMIFS_CS_CONFIG_RDMODE_SHIFT                 16
#define TC_EMIFS_CS_CONFIG_RDMODE_ASYNC                 0x0
#define TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_4            0x10000
#define TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_8            0x20000
#define TC_EMIFS_CS_CONFIG_RDMODE_PAGE_ROM_16           0x30000
#define TC_EMIFS_CS_CONFIG_RDMODE_SYNC_BURST            0x40000
#define TC_EMIFS_CS_CONFIG_BW                           (1 << 20)        // Data bus width: 0 = 16-bit, the only setting for OMAP5910
#define TC_EMIFS_CS_CONFIG_BW_SHIFT                     20
#define TC_EMIFS_CS_CONFIG_FL                           (1 << 21)        // Address handling of 32-bit writes on the 16-bit bus
#define TC_EMIFS_CS_CONFIG_FL_SHIFT                     21
#define TC_EMIFS_CS_CONFIG_FL_INCREMENT                 0x0
#define TC_EMIFS_CS_CONFIG_FL_NO_INCREMENT              0x200000

/* EMIF fast interface SDRAM configuration 1 */
#define TC_EMIFF_SDRAM_CONFIG                           0x20
#define TC_EMIFF_SDRAM_CONFIG_SLRF                      (1 << 0)         // Place the SDRAM in self-refresh mode; exited on any SDRAM access
#define TC_EMIFF_SDRAM_CONFIG_SLRF_SHIFT                0
#define TC_EMIFF_SDRAM_CONFIG_SD_RET                    (1 << 1)         // SDRAM retiming: double-buffer data from the SDRAM
#define TC_EMIFF_SDRAM_CONFIG_SD_RET_SHIFT              1
#define TC_EMIFF_SDRAM_CONFIG_ARE                       (0x3 << 2)       // Autorefresh enable
#define TC_EMIFF_SDRAM_CONFIG_ARE_SHIFT                 2
#define TC_EMIFF_SDRAM_CONFIG_ARE_DISABLE               0x0
#define TC_EMIFF_SDRAM_CONFIG_ARE_ENABLE                0x4
#define TC_EMIFF_SDRAM_CONFIG_ARE_BURST4                0x8
#define TC_EMIFF_SDRAM_CONFIG_ARE_BURST8                0xC
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE                (0xF << 4)       // SDRAM internal organization: size, data bus width, banks
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_SHIFT          4
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_16M_X8_2BANK   0x0
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_16M_X16_2BANK  0x20
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X8_2BANK   0x40
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X8_4BANK   0x50
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X16_2BANK  0x60
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_64M_X16_4BANK  0x70
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_128M_X8_4BANK  0x90
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_128M_X16_4BANK 0xB0
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_256M_X8_4BANK  0xD0
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_TYPE_256M_X16_4BANK 0xF0
#define TC_EMIFF_SDRAM_CONFIG_ARCV                      (0xFFFF << 8)    // Autorefresh counter value: interval between refresh requests
#define TC_EMIFF_SDRAM_CONFIG_ARCV_SHIFT                8
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY           (0x3 << 24)      // SDRAM frequency range: timing configuration
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SHIFT     24
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF0      0x0
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF1      0x1000000
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF2      0x2000000
#define TC_EMIFF_SDRAM_CONFIG_SDRAM_FREQUENCY_SDF3      0x3000000
#define TC_EMIFF_SDRAM_CONFIG_PWD                       (1 << 26)        // SDRAM interface power-down
#define TC_EMIFF_SDRAM_CONFIG_PWD_SHIFT                 26
#define TC_EMIFF_SDRAM_CONFIG_CLK                       (1 << 27)        // SDRAM clock disable
#define TC_EMIFF_SDRAM_CONFIG_CLK_SHIFT                 27

/* EMIF fast interface SDRAM MRS */
#define TC_EMIFF_MRS                                    0x24
#define TC_EMIFF_MRS_PASR                               (0x7 << 0)       // EMRS partial array self-refresh coverage
#define TC_EMIFF_MRS_PASR_SHIFT                         0
#define TC_EMIFF_MRS_PASR_ALL_BANKS                     0x0
#define TC_EMIFF_MRS_PASR_HALF_ARRAY                    0x1
#define TC_EMIFF_MRS_PASR_QUARTER_ARRAY                 0x2
#define TC_EMIFF_MRS_PGBL                               (0x7 << 0)       // Burst length: must be 7, full page
#define TC_EMIFF_MRS_PGBL_SHIFT                         0
#define TC_EMIFF_MRS_S_I                                (1 << 3)         // Burst type: must be 0, interleave not supported
#define TC_EMIFF_MRS_S_I_SHIFT                          3
#define TC_EMIFF_MRS_TCSR                               (0x3 << 3)       // EMRS temperature compensated self-refresh: maximum case temperature
#define TC_EMIFF_MRS_TCSR_SHIFT                         3
#define TC_EMIFF_MRS_TCSR_70C                           0x0
#define TC_EMIFF_MRS_TCSR_45C                           0x8
#define TC_EMIFF_MRS_TCSR_15C                           0x10
#define TC_EMIFF_MRS_TCSR_85C                           0x18
#define TC_EMIFF_MRS_CASL                               (0x7 << 4)       // CAS latency
#define TC_EMIFF_MRS_CASL_SHIFT                         4
#define TC_EMIFF_MRS_CASL_CL1                           0x10
#define TC_EMIFF_MRS_CASL_CL2                           0x20
#define TC_EMIFF_MRS_CASL_CL3                           0x30
#define TC_EMIFF_MRS_WBST                               (1 << 9)         // Must be 0, single location access not supported
#define TC_EMIFF_MRS_WBST_SHIFT                         9

/* Time-out 1: cycles before a request becomes high priority */
#define TC_TIMEOUT1                                     0x28
#define TC_TIMEOUT1_DMA                                 (0xFF << 0)      // DMA
#define TC_TIMEOUT1_DMA_SHIFT                           0
#define TC_TIMEOUT1_Local_bus                           (0xFF << 16)     // Local bus
#define TC_TIMEOUT1_Local_bus_SHIFT                     16

/* Time-out 2: cycles before a request becomes high priority */
#define TC_TIMEOUT2                                     0x2C
#define TC_TIMEOUT2_LCD                                 (0xFF << 0)      // LCD
#define TC_TIMEOUT2_LCD_SHIFT                           0
#define TC_TIMEOUT2_DSP                                 (0xFF << 16)     // DSP
#define TC_TIMEOUT2_DSP_SHIFT                           16

/* Time-out 3 */
#define TC_TIMEOUT3                                     0x30

/* Endian conversion in the DSP MMU */
#define TC_ENDIANISM                                    0x34
#define TC_ENDIANISM_EN                                 (1 << 0)         // Endian conversion enable
#define TC_ENDIANISM_EN_SHIFT                           0
#define TC_ENDIANISM_SWAP                               (1 << 1)         // Swap size
#define TC_ENDIANISM_SWAP_SHIFT                         1
#define TC_ENDIANISM_SWAP_BYTE                          0x0
#define TC_ENDIANISM_SWAP_WORD                          0x2

/* EMIF fast interface SDRAM configuration 2 */
#define TC_EMIFF_SDRAM_CONFIG_2                         0x3C
#define TC_EMIFF_SDRAM_CONFIG_2_RFRSH_STBY              (1 << 0)         // Enter SDRAM self-refresh before acknowledging an idle request
#define TC_EMIFF_SDRAM_CONFIG_2_RFRSH_STBY_SHIFT        0
#define TC_EMIFF_SDRAM_CONFIG_2_RFRSH_RST               (1 << 1)         // Enter SDRAM self-refresh on warm reset
#define TC_EMIFF_SDRAM_CONFIG_2_RFRSH_RST_SHIFT         1

/* EMIF slow wait-state configuration */
#define TC_EMIFS_CFG_DYN_WAIT                           0x40
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS0                  (1 << 0)         // FLASH.RDY function for CS0: 0 = classic, 1 = dynamic not-ready
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS0_SHIFT            0
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS1                  (1 << 1)         // FLASH.RDY function for CS1: 0 = classic, 1 = dynamic not-ready
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS1_SHIFT            1
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS2                  (1 << 2)         // FLASH.RDY function for CS2: 0 = classic, 1 = dynamic not-ready
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS2_SHIFT            2
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS3                  (1 << 3)         // FLASH.RDY function for CS3: 0 = classic, 1 = dynamic not-ready
#define TC_EMIFS_CFG_DYN_WAIT_DYNW_CS3_SHIFT            3

extern const DebugRegs ti_tc_debug_regs;
