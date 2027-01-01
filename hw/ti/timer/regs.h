#pragma once

#include "qemu/debug-regs.h"

// TIMER
// MPU 32-bit OS/general-purpose timer (SPRU682A section 1)
#define TIMER_IO_SIZE                       0x00000100
/* Control timer */
#define TIMER_CNTL_TIMER                    0x00
#define TIMER_CNTL_TIMER_ST                 (1 << 0)     // Start/stop timer
#define TIMER_CNTL_TIMER_ST_SHIFT           0
#define TIMER_CNTL_TIMER_ST_STOP            0x0
#define TIMER_CNTL_TIMER_ST_START           0x1
#define TIMER_CNTL_TIMER_AR                 (1 << 1)     // Autoreload/one-shot timer
#define TIMER_CNTL_TIMER_AR_SHIFT           1
#define TIMER_CNTL_TIMER_AR_ONE_SHOT        0x0
#define TIMER_CNTL_TIMER_AR_AUTORELOAD      0x2
#define TIMER_CNTL_TIMER_PTV                (0x7 << 2)   // Prescale clock timer value: divisor 2 << PTV
#define TIMER_CNTL_TIMER_PTV_SHIFT          2
#define TIMER_CNTL_TIMER_PTV_DIV2           0x0
#define TIMER_CNTL_TIMER_PTV_DIV4           0x4
#define TIMER_CNTL_TIMER_PTV_DIV8           0x8
#define TIMER_CNTL_TIMER_PTV_DIV16          0xC
#define TIMER_CNTL_TIMER_PTV_DIV32          0x10
#define TIMER_CNTL_TIMER_PTV_DIV64          0x14
#define TIMER_CNTL_TIMER_PTV_DIV128         0x18
#define TIMER_CNTL_TIMER_PTV_DIV256         0x1C
#define TIMER_CNTL_TIMER_CLOCK_ENABLE       (1 << 5)     // External timer clock enable (not supported on 5910)
#define TIMER_CNTL_TIMER_CLOCK_ENABLE_SHIFT 5
#define TIMER_CNTL_TIMER_FREE               (1 << 6)     // Timer continues counting in suspend mode
#define TIMER_CNTL_TIMER_FREE_SHIFT         6

/* Load timer */
#define TIMER_LOAD_TIM                      0x04

/* Read timer */
#define TIMER_READ_TIM                      0x08

extern const DebugRegs ti_timer_debug_regs;
