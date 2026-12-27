#pragma once

#include "qemu/debug-regs.h"

// EBI
// External bus interfaces EBI1 (NOR, PSRAM, SDRAM) and EBI2 (NAND, LCD, memory), and the ARM pause timer
#define EBI_IO_SIZE                             0x000001B8
/* HCLK divider of PAUSE_TIMER minus 1 (inferred) */
#define EBI_PAUSE_PRESCALER                     0x20

/* Writing N stops the ARM for N + 4 timer periods */
#define EBI_PAUSE_TIMER                         0x24
#define EBI_PAUSE_TIMER_PERIODS                 (0xFFFF << 0)
#define EBI_PAUSE_TIMER_PERIODS_SHIFT           0

#define EBI_UNK80                               0x80

#define EBI_UNK88                               0x88

#define EBI_UNK8C                               0x8C

#define EBI_UNK90                               0x90

/* EBI1 configuration */
#define EBI_EBI1_CFG                            0xA0
#define EBI_EBI1_CFG_EBI1_CLK_POL               (1 << 9)         // Clock polarity
#define EBI_EBI1_CFG_EBI1_CLK_POL_SHIFT         9

/* SDRAM chip selects of the MPMC */
#define EBI_EBI1_MPMC_STDY_SEL                  0xA8
#define EBI_EBI1_MPMC_STDY_SEL_CS2              (1 << 0)         // Chip select 2 is SDRAM
#define EBI_EBI1_MPMC_STDY_SEL_CS2_SHIFT        0
#define EBI_EBI1_MPMC_STDY_SEL_CS3              (1 << 1)         // Chip select 3 is SDRAM
#define EBI_EBI1_MPMC_STDY_SEL_CS3_SHIFT        1

/* Low-power pin of a PSRAM */
#define EBI_EBI1_PSRAM_CRE                      0xAC
#define EBI_EBI1_PSRAM_CRE_CRE                  (1 << 0)         // Level of the SDRAM1_CLK_EN pin while the MPMC is off
#define EBI_EBI1_PSRAM_CRE_CRE_SHIFT            0

/* EBI1 timing of chip select n */
#define EBI_EBI1_CS_CFG00                       0xB0
#define EBI_EBI1_CS_CFG01                       0xB8
#define EBI_EBI1_CS_CFG02                       0xC0
#define EBI_EBI1_CS_CFG03                       0xC8
#define EBI_EBI1_CS_CFG0_WAIT_RD                (0xF << 0)       // Wait states of every read
#define EBI_EBI1_CS_CFG0_WAIT_RD_SHIFT          0
#define EBI_EBI1_CS_CFG0_WAIT_WR                (0xF << 4)       // Wait states of every write
#define EBI_EBI1_CS_CFG0_WAIT_WR_SHIFT          4
#define EBI_EBI1_CS_CFG0_DELTA_RD               (0xF << 8)       // Additional wait states of the first read in a page or burst
#define EBI_EBI1_CS_CFG0_DELTA_RD_SHIFT         8
#define EBI_EBI1_CS_CFG0_DELTA_WR               (0xF << 12)      // Additional wait states of the first write in a page or burst
#define EBI_EBI1_CS_CFG0_DELTA_WR_SHIFT         12
#define EBI_EBI1_CS_CFG0_HOLD_WAIT              (0xF << 16)      // Hold cycles after every write
#define EBI_EBI1_CS_CFG0_HOLD_WAIT_SHIFT        16
#define EBI_EBI1_CS_CFG0_RECOVERY               (0xF << 20)      // Bus recovery cycles
#define EBI_EBI1_CS_CFG0_RECOVERY_SHIFT         20
#define EBI_EBI1_CS_CFG0_PRECHARGE              (0xF << 24)      // Precharge cycles (position inferred)
#define EBI_EBI1_CS_CFG0_PRECHARGE_SHIFT        24
#define EBI_EBI1_CS_CFG0_AVD_RECOVERY           (0xFU << 28)     // Address valid recovery cycles (position inferred)
#define EBI_EBI1_CS_CFG0_AVD_RECOVERY_SHIFT     28

/* EBI1 access modes of chip select n */
#define EBI_EBI1_CS_CFG10                       0xB4
#define EBI_EBI1_CS_CFG11                       0xBC
#define EBI_EBI1_CS_CFG12                       0xC4
#define EBI_EBI1_CS_CFG13                       0xCC
#define EBI_EBI1_CS_CFG1_PAGE_RD_ENA            (1 << 0)         // Page reads
#define EBI_EBI1_CS_CFG1_PAGE_RD_ENA_SHIFT      0
#define EBI_EBI1_CS_CFG1_BURST_RD_ENA           (1 << 2)         // Burst reads
#define EBI_EBI1_CS_CFG1_BURST_RD_ENA_SHIFT     2
#define EBI_EBI1_CS_CFG1_BURST_WR_ENA           (1 << 3)         // Burst writes
#define EBI_EBI1_CS_CFG1_BURST_WR_ENA_SHIFT     3

/* Selects the memory controller of EBI1 */
#define EBI_EBI1_MEM_CTLR_SEL_CMD               0xD0
#define EBI_EBI1_MEM_CTLR_SEL_CMD_MPMC          (1 << 0)         // 1 selects the MPMC
#define EBI_EBI1_MEM_CTLR_SEL_CMD_MPMC_SHIFT    0

/* Active memory controller of EBI1 */
#define EBI_EBI1_MEM_CTLR_SEL_STATUS            0xD4
#define EBI_EBI1_MEM_CTLR_SEL_STATUS_MPMC       (1 << 0)         // The MPMC drives the bus
#define EBI_EBI1_MEM_CTLR_SEL_STATUS_MPMC_SHIFT 0

/* EBI2 configuration */
#define EBI_EBI2_CFG                            0xE0
#define EBI_EBI2_CFG_PRIORITY                   (1 << 0)         // Bus priority
#define EBI_EBI2_CFG_PRIORITY_SHIFT             0
#define EBI_EBI2_CFG_PRIORITY_ARM_FIRST         0x0
#define EBI_EBI2_CFG_PRIORITY_DSP_FIRST         0x1
#define EBI_EBI2_CFG_NAND_BUS_EN                (1 << 1)         // Gives the bus to the NAND controller (position inferred)
#define EBI_EBI2_CFG_NAND_BUS_EN_SHIFT          1

/* EBI2 timing of memory chip select n */
#define EBI_EBI2_MEM_CFG00                      0xE4
#define EBI_EBI2_MEM_CFG01                      0xEC
#define EBI_EBI2_MEM_CFG02                      0xF4
#define EBI_EBI2_MEM_CFG03                      0xFC
#define EBI_EBI2_MEM_CFG0_WAIT_RD               (0xF << 0)       // Wait states of every read
#define EBI_EBI2_MEM_CFG0_WAIT_RD_SHIFT         0
#define EBI_EBI2_MEM_CFG0_WAIT_WR               (0xF << 4)       // Wait states of every write
#define EBI_EBI2_MEM_CFG0_WAIT_WR_SHIFT         4
#define EBI_EBI2_MEM_CFG0_DELTA_RD              (0xF << 8)       // Additional wait states of a single read or the first one of a split access
#define EBI_EBI2_MEM_CFG0_DELTA_RD_SHIFT        8
#define EBI_EBI2_MEM_CFG0_DELTA_WR              (0xF << 12)      // Additional wait states of a single write or the first one of a split access
#define EBI_EBI2_MEM_CFG0_DELTA_WR_SHIFT        12
#define EBI_EBI2_MEM_CFG0_HOLD_RD               (0xF << 16)      // Read hold cycles
#define EBI_EBI2_MEM_CFG0_HOLD_RD_SHIFT         16
#define EBI_EBI2_MEM_CFG0_HOLD_WR               (0xF << 20)      // Write hold cycles
#define EBI_EBI2_MEM_CFG0_HOLD_WR_SHIFT         20
#define EBI_EBI2_MEM_CFG0_RECOVERY              (0xF << 24)      // Bus recovery cycles
#define EBI_EBI2_MEM_CFG0_RECOVERY_SHIFT        24
#define EBI_EBI2_MEM_CFG0_CS_SETUP              (0xFU << 28)     // Chip select setup cycles (position inferred from LCD_CFG0)
#define EBI_EBI2_MEM_CFG0_CS_SETUP_SHIFT        28

/* EBI2 access modes of memory chip select n */
#define EBI_EBI2_MEM_CFG10                      0xE8
#define EBI_EBI2_MEM_CFG11                      0xF0
#define EBI_EBI2_MEM_CFG12                      0xF8
#define EBI_EBI2_MEM_CFG13                      0x100

/* LCD timing */
#define EBI_LCD_CFG0                            0x104
#define EBI_LCD_CFG0_WAIT_RD                    (0xFF << 0)      // Read wait states
#define EBI_LCD_CFG0_WAIT_RD_SHIFT              0
#define EBI_LCD_CFG0_WAIT_WR                    (0xFF << 8)      // Write wait states
#define EBI_LCD_CFG0_WAIT_WR_SHIFT              8
#define EBI_LCD_CFG0_HOLD_RD                    (0x3 << 16)      // Read hold cycles
#define EBI_LCD_CFG0_HOLD_RD_SHIFT              16
#define EBI_LCD_CFG0_HOLD_WR                    (0x3 << 20)      // Write hold cycles
#define EBI_LCD_CFG0_HOLD_WR_SHIFT              20
#define EBI_LCD_CFG0_RECOVERY                   (0xF << 24)      // Bus recovery cycles
#define EBI_LCD_CFG0_RECOVERY_SHIFT             24
#define EBI_LCD_CFG0_CS_SETUP                   (0xFU << 28)     // Chip select setup cycles
#define EBI_LCD_CFG0_CS_SETUP_SHIFT             28

/* LCD interface */
#define EBI_LCD_CFG1                            0x108
#define EBI_LCD_CFG1_LCD_E_HIGH_RD              (0x7F << 0)      // High time of LCD_E in reads
#define EBI_LCD_CFG1_LCD_E_HIGH_RD_SHIFT        0
#define EBI_LCD_CFG1_LCD_E_HIGH_WR              (0x7F << 7)      // High time of LCD_E in writes
#define EBI_LCD_CFG1_LCD_E_HIGH_WR_SHIFT        7
#define EBI_LCD_CFG1_LCD_E_SETUP_RD             (0xF << 14)      // Setup time of LCD_E in reads
#define EBI_LCD_CFG1_LCD_E_SETUP_RD_SHIFT       14
#define EBI_LCD_CFG1_LCD_E_SETUP_WR             (0xF << 18)      // Setup time of LCD_E in writes
#define EBI_LCD_CFG1_LCD_E_SETUP_WR_SHIFT       18
#define EBI_LCD_CFG1_INTERFACE_TYPE             (1 << 24)        // Bus type
#define EBI_LCD_CFG1_INTERFACE_TYPE_SHIFT       24
#define EBI_LCD_CFG1_INTERFACE_TYPE_INTEL       0x0
#define EBI_LCD_CFG1_INTERFACE_TYPE_MOTOROLA    0x1000000

/* External memory of the modem DSP (inferred) */
#define EBI_MDSP_EXT_MEM                        0x1B0
#define EBI_MDSP_EXT_MEM_VALUE                  (0x1FF << 0)
#define EBI_MDSP_EXT_MEM_VALUE_SHIFT            0

#define EBI_UNK1B4                              0x1B4

extern const DebugRegs qcom_ebi_debug_regs;
