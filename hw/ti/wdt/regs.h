#pragma once

#include "qemu/debug-regs.h"

// WDT
// MPU watchdog timer (SPRU682A section 2)
#define WDT_IO_SIZE                         0x00000100
/* Control timer */
#define WDT_CNTL_TIMER                      0x00
#define WDT_CNTL_TIMER_FREE                 (1 << 1)     // Timer runs free, regardless of the suspend value
#define WDT_CNTL_TIMER_FREE_SHIFT           1
#define WDT_CNTL_TIMER_ST                   (1 << 7)     // Start/stop timer
#define WDT_CNTL_TIMER_ST_SHIFT             7
#define WDT_CNTL_TIMER_ST_STOP              0x0
#define WDT_CNTL_TIMER_ST_START             0x80
#define WDT_CNTL_TIMER_AR                   (1 << 8)     // Autoreload/one-shot timer
#define WDT_CNTL_TIMER_AR_SHIFT             8
#define WDT_CNTL_TIMER_AR_ONE_SHOT          0x0
#define WDT_CNTL_TIMER_AR_AUTORELOAD        0x100
#define WDT_CNTL_TIMER_PTV                  (0x7 << 9)   // Prescale clock timer value
#define WDT_CNTL_TIMER_PTV_SHIFT            9

/* Load timer */
#define WDT_LOAD_TIM                        0x04

/* Read timer */
#define WDT_READ_TIM                        0x04

/* Timer mode */
#define WDT_TIMER_MODE                      0x08
#define WDT_TIMER_MODE_WATCHDOG_DIS         (0xFF << 0)  // Write 0xF5 then 0xA0 to disable the watchdog; any other second write resets the MPU
#define WDT_TIMER_MODE_WATCHDOG_DIS_SHIFT   0
#define WDT_TIMER_MODE_WATCHDOG             (1 << 15)    // Write 1 to switch back to watchdog mode
#define WDT_TIMER_MODE_WATCHDOG_SHIFT       15

extern const DebugRegs ti_wdt_debug_regs;
