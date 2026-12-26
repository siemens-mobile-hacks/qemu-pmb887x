#pragma once

#include "qemu/debug-regs.h"

// WDTv2
// Watchdog timer of the C166S V1 chips: the input clock is selected by software, a reset keeps the flags of the earlier ones
#define WDTv2_IO_SIZE               0x00000006
/* Counter */
#define WDTv2_WDT                   0x00

/* Control */
#define WDTv2_WDTCON                0x02
#define WDTv2_WDTCON_WDTIN          (1 << 0)     // Input clock selection
#define WDTv2_WDTCON_WDTIN_SHIFT    0
#define WDTv2_WDTCON_WDTR           (1 << 1)     // Reset by the watchdog
#define WDTv2_WDTCON_WDTR_SHIFT     1
#define WDTv2_WDTCON_SWR            (1 << 2)     // Reset by software
#define WDTv2_WDTCON_SWR_SHIFT      2
#define WDTv2_WDTCON_SHWR           (1 << 3)     // Short hardware reset
#define WDTv2_WDTCON_SHWR_SHIFT     3
#define WDTv2_WDTCON_LHWR           (1 << 4)     // Long hardware reset
#define WDTv2_WDTCON_LHWR_SHIFT     4
#define WDTv2_WDTCON_PONR           (1 << 5)     // Power-on reset
#define WDTv2_WDTCON_PONR_SHIFT     5
#define WDTv2_WDTCON_WDTPRE         (1 << 7)     // Input prescaler
#define WDTv2_WDTCON_WDTPRE_SHIFT   7
#define WDTv2_WDTCON_WDTREL         (0xFF << 8)  // Reload value of the high byte
#define WDTv2_WDTCON_WDTREL_SHIFT   8

extern const DebugRegs c166_wdtv2_debug_regs;
