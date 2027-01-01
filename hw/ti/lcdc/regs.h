#pragma once

#include "qemu/debug-regs.h"

// LCDC
// LCD controller (SPRU675 section 8, Table 10)
#define LCDC_IO_SIZE                            0x00000100
/* LCD control */
#define LCDC_LcdControl                         0x00
#define LCDC_LcdControl_LCDEN                   (1 << 0)         // LCD controller enable
#define LCDC_LcdControl_LCDEN_SHIFT             0
#define LCDC_LcdControl_LCDBW                   (1 << 1)         // LCD monochrome
#define LCDC_LcdControl_LCDBW_SHIFT             1
#define LCDC_LcdControl_LCDBW_COLOR             0x0
#define LCDC_LcdControl_LCDBW_MONOCHROME        0x2
#define LCDC_LcdControl_DoneMask                (1 << 3)         // Done mask: 0 masks the frame done interrupt
#define LCDC_LcdControl_DoneMask_SHIFT          3
#define LCDC_LcdControl_LoadMask                (1 << 4)         // Load mask: 0 masks the loaded palette interrupt
#define LCDC_LcdControl_LoadMask_SHIFT          4
#define LCDC_LcdControl_LCDTFT                  (1 << 7)         // LCD TFT
#define LCDC_LcdControl_LCDTFT_SHIFT            7
#define LCDC_LcdControl_LCDTFT_PASSIVE          0x0
#define LCDC_LcdControl_LCDTFT_ACTIVE           0x80
#define LCDC_LcdControl_LCDCB0                  (1 << 8)         // LCD control bit 0: maps pixel data to LCD.P[15:0] (SPRU675 Table 16)
#define LCDC_LcdControl_LCDCB0_SHIFT            8
#define LCDC_LcdControl_M8B                     (1 << 9)         // Mono 8-bit mode
#define LCDC_LcdControl_M8B_SHIFT               9
#define LCDC_LcdControl_M8B_PIXEL_4             0x0
#define LCDC_LcdControl_M8B_PIXEL_8             0x200
#define LCDC_LcdControl_FDD                     (0xFF << 12)     // FIFO DMA request delay in memory controller clocks; 0 disables
#define LCDC_LcdControl_FDD_SHIFT               12
#define LCDC_LcdControl_PLM                     (0x3 << 20)      // Palette loading mode
#define LCDC_LcdControl_PLM_SHIFT               20
#define LCDC_LcdControl_PLM_PALETTE_AND_DATA    0x0
#define LCDC_LcdControl_PLM_PALETTE             0x100000
#define LCDC_LcdControl_PLM_DATA                0x200000
#define LCDC_LcdControl_LCDCB1                  (1 << 22)        // LCD control bit 1 (SPRU675 Table 16)
#define LCDC_LcdControl_LCDCB1_SHIFT            22
#define LCDC_LcdControl_TFT_MAP                 (1 << 23)        // TFT alternate signal mapping
#define LCDC_LcdControl_TFT_MAP_SHIFT           23
#define LCDC_LcdControl_TFT_MAP_RIGHT_ALIGNED   0x0
#define LCDC_LcdControl_TFT_MAP_RGB565          0x800000
#define LCDC_LcdControl_STN_565                 (1 << 24)        // 16 BPP (5-6-5) STN mode
#define LCDC_LcdControl_STN_565_SHIFT           24

/* LCD timing 0 */
#define LCDC_LcdTiming0                         0x04
#define LCDC_LcdTiming0_PPL                     (0x3FF << 0)     // Pixels per line, minus one
#define LCDC_LcdTiming0_PPL_SHIFT               0
#define LCDC_LcdTiming0_HSW                     (0x3F << 10)     // Horizontal synchronization pulse width, minus one
#define LCDC_LcdTiming0_HSW_SHIFT               10
#define LCDC_LcdTiming0_HFP                     (0xFF << 16)     // Horizontal front porch, minus one
#define LCDC_LcdTiming0_HFP_SHIFT               16
#define LCDC_LcdTiming0_HBP                     (0xFFU << 24)    // Horizontal back porch, minus one
#define LCDC_LcdTiming0_HBP_SHIFT               24

/* LCD timing 1 */
#define LCDC_LcdTiming1                         0x08
#define LCDC_LcdTiming1_LPP                     (0x3FF << 0)     // Lines per panel, minus one
#define LCDC_LcdTiming1_LPP_SHIFT               0
#define LCDC_LcdTiming1_VSW                     (0x3F << 10)     // Vertical synchronization pulse width, minus one
#define LCDC_LcdTiming1_VSW_SHIFT               10
#define LCDC_LcdTiming1_VFP                     (0xFF << 16)     // Vertical front porch
#define LCDC_LcdTiming1_VFP_SHIFT               16
#define LCDC_LcdTiming1_VBP                     (0xFFU << 24)    // Vertical back porch
#define LCDC_LcdTiming1_VBP_SHIFT               24

/* LCD timing 2 */
#define LCDC_LcdTiming2                         0x0C
#define LCDC_LcdTiming2_PCD                     (0xFF << 0)      // Pixel clock divider: pixel clock = LCD_CK / PCD
#define LCDC_LcdTiming2_PCD_SHIFT               0
#define LCDC_LcdTiming2_ACB                     (0xFF << 8)      // ac-bias pin frequency: line clocks per LCD.AC toggle
#define LCDC_LcdTiming2_ACB_SHIFT               8
#define LCDC_LcdTiming2_ACBI                    (0xF << 16)      // ac-bias line transitions per interrupt; 0 disables
#define LCDC_LcdTiming2_ACBI_SHIFT              16
#define LCDC_LcdTiming2_IVS                     (1 << 20)        // Invert VSYNC: LCD.VS active low
#define LCDC_LcdTiming2_IVS_SHIFT               20
#define LCDC_LcdTiming2_IHS                     (1 << 21)        // Invert HSYNC: LCD.HS active low
#define LCDC_LcdTiming2_IHS_SHIFT               21
#define LCDC_LcdTiming2_IPC                     (1 << 22)        // Invert pixel clock: data driven on the falling edge of LCD.PCLK
#define LCDC_LcdTiming2_IPC_SHIFT               22
#define LCDC_LcdTiming2_IEO                     (1 << 23)        // Invert output enable: LCD.AC active low in active mode
#define LCDC_LcdTiming2_IEO_SHIFT               23
#define LCDC_LcdTiming2_PHSVS_RISE_FALL         (1 << 24)        // HSYNC/VSYNC edge when PHSVS_ON_OFF = 1
#define LCDC_LcdTiming2_PHSVS_RISE_FALL_SHIFT   24
#define LCDC_LcdTiming2_PHSVS_RISE_FALL_FALLING 0x0
#define LCDC_LcdTiming2_PHSVS_RISE_FALL_RISING  0x1000000
#define LCDC_LcdTiming2_PHSVS_ON_OFF            (1 << 25)        // HSYNC/VSYNC pixel clock edge control (TFT mode only)
#define LCDC_LcdTiming2_PHSVS_ON_OFF_SHIFT      25
#define LCDC_LcdTiming2_PHSVS_ON_OFF_OPPOSITE   0x0
#define LCDC_LcdTiming2_PHSVS_ON_OFF_SELECTED   0x2000000

/* LCD status */
#define LCDC_LcdStatus                          0x10
#define LCDC_LcdStatus_Done                     (1 << 0)         // Frame done: LCD disabled and the active frame has completed
#define LCDC_LcdStatus_Done_SHIFT               0
#define LCDC_LcdStatus_Sync                     (1 << 2)         // Frame synchronization lost; cleared by LCDEN = 0
#define LCDC_LcdStatus_Sync_SHIFT               2
#define LCDC_LcdStatus_ABC                      (1 << 3)         // ac-bias count reached zero; cleared by software
#define LCDC_LcdStatus_ABC_SHIFT                3
#define LCDC_LcdStatus_FUF                      (1 << 5)         // FIFO underflow; cleared by LCDEN = 0
#define LCDC_LcdStatus_FUF_SHIFT                5
#define LCDC_LcdStatus_PL                       (1 << 6)         // Palette loaded
#define LCDC_LcdStatus_PL_SHIFT                 6

/* LCD subpanel display */
#define LCDC_LcdSubpanel                        0x14
#define LCDC_LcdSubpanel_DPD                    (0xFFFF << 0)    // Default pixel data for lines outside the subpanel
#define LCDC_LcdSubpanel_DPD_SHIFT              0
#define LCDC_LcdSubpanel_LPPT                   (0x3FF << 16)    // Line per panel threshold, minus one
#define LCDC_LcdSubpanel_LPPT_SHIFT             16
#define LCDC_LcdSubpanel_HOLS                   (1 << 29)        // Position of the subpanel compared to LPPT
#define LCDC_LcdSubpanel_HOLS_SHIFT             29
#define LCDC_LcdSubpanel_SPEN                   (1U << 31)       // Subpanel enable
#define LCDC_LcdSubpanel_SPEN_SHIFT             31

extern const DebugRegs ti_lcdc_debug_regs;
