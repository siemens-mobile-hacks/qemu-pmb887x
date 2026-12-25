#pragma once

#include "qemu/debug-regs.h"

// WDT
// Watchdog timer of the C166 family (XC167-16 System Units, C167CR)
#define WDT_IO_SIZE             0x00000006
/* Counter */
#define WDT_WDT                 0x00

/* Control */
#define WDT_WDTCON              0x02
#define WDT_WDTCON_WDTIN        (1 << 0)     // Input clock selection
#define WDT_WDTCON_WDTIN_SHIFT  0
#define WDT_WDTCON_WDTR         (1 << 1)     // Reset by the watchdog
#define WDT_WDTCON_WDTR_SHIFT   1
#define WDT_WDTCON_SWR          (1 << 2)     // Reset by software
#define WDT_WDTCON_SWR_SHIFT    2
#define WDT_WDTCON_SHWR         (1 << 3)     // Short hardware reset
#define WDT_WDTCON_SHWR_SHIFT   3
#define WDT_WDTCON_LHWR         (1 << 4)     // Long hardware reset
#define WDT_WDTCON_LHWR_SHIFT   4
#define WDT_WDTCON_PONR         (1 << 5)     // Power-on reset
#define WDT_WDTCON_PONR_SHIFT   5
#define WDT_WDTCON_WDTPRE       (1 << 7)     // Input prescaler
#define WDT_WDTCON_WDTPRE_SHIFT 7
#define WDT_WDTCON_WDTREL       (0xFF << 8)  // Reload value of the high byte
#define WDT_WDTCON_WDTREL_SHIFT 8

extern const DebugRegs c166_wdt_debug_regs;
