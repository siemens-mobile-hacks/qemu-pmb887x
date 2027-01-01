#pragma once

#include "qemu/debug-regs.h"

// TIMER32K
// 32-kHz OS timer (SPRU682A section 3)
#define TIMER32K_IO_SIZE                    0x00000800
/* Tick value */
#define TIMER32K_TVR                        0x00
#define TIMER32K_TVR_TICK_VALUE_REG         (0xFFFFFF << 0)  // Value loaded when the timer passes through 0 or starts
#define TIMER32K_TVR_TICK_VALUE_REG_SHIFT   0

/* Tick counter */
#define TIMER32K_TCR                        0x04
#define TIMER32K_TCR_TICK_COUNTER_REG       (0xFFFFFF << 0)  // Value of the timer
#define TIMER32K_TCR_TICK_COUNTER_REG_SHIFT 0

/* Timer control */
#define TIMER32K_CR                         0x08
#define TIMER32K_CR_TSS                     (1 << 0)         // Timer start/stop; cleared by hardware at 0 in one-shot mode
#define TIMER32K_CR_TSS_SHIFT               0
#define TIMER32K_CR_TSS_STOP                0x0
#define TIMER32K_CR_TSS_START               0x1
#define TIMER32K_CR_TRB                     (1 << 1)         // Timer reload; cleared by hardware after the reload
#define TIMER32K_CR_TRB_SHIFT               1
#define TIMER32K_CR_IT_ENA                  (1 << 2)         // Interrupt enable
#define TIMER32K_CR_IT_ENA_SHIFT            2
#define TIMER32K_CR_ARL                     (1 << 3)         // Autoreload/start
#define TIMER32K_CR_ARL_SHIFT               3
#define TIMER32K_CR_ARL_ONE_SHOT            0x0
#define TIMER32K_CR_ARL_AUTORELOAD          0x8

extern const DebugRegs ti_timer32k_debug_regs;
