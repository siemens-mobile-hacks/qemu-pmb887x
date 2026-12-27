#pragma once

#include "qemu/debug-regs.h"

// SLEEP
// Sleep controller: watchdog, sleep timers and the measurement of the sleep clock
#define SLEEP_IO_SIZE                           0x00000060
/* Source of the last reset */
#define SLEEP_SYS_RESET_STATUS                  0x00
#define SLEEP_SYS_RESET_STATUS_WATCHDOG         (1 << 0)             // 1 = watchdog, 0 = RESIN_N
#define SLEEP_SYS_RESET_STATUS_WATCHDOG_SHIFT   0

/* Sleep and watchdog control */
#define SLEEP_SLEEP_CTL                         0x04
#define SLEEP_SLEEP_CTL_WDOG_RESET              (1 << 0)             // Writing 1 and then 0 resets the watchdog
#define SLEEP_SLEEP_CTL_WDOG_RESET_SHIFT        0
#define SLEEP_SLEEP_CTL_AUTOKICK_SLEEP          (1 << 1)             // Bit 4 of the 25-bit sleep clock counter
#define SLEEP_SLEEP_CTL_AUTOKICK_SLEEP_SHIFT    1
#define SLEEP_SLEEP_CTL_AUTOKICK_TIMER0         (1 << 8)             // Bit 4 of sleep timer 0
#define SLEEP_SLEEP_CTL_AUTOKICK_TIMER0_SHIFT   8
#define SLEEP_SLEEP_CTL_AUTOKICK_TIMER1         (1 << 9)             // Bit 4 of sleep timer 1
#define SLEEP_SLEEP_CTL_AUTOKICK_TIMER1_SHIFT   9

/* Reasons of the interrupt SLEEP */
#define SLEEP_INT_STATUS                        0x10
#define SLEEP_INT_STATUS_ASLEEP                 (1 << 0)             // The chip is asleep
#define SLEEP_INT_STATUS_ASLEEP_SHIFT           0
#define SLEEP_INT_STATUS_WARMUP                 (1 << 1)             // The warm-up has started
#define SLEEP_INT_STATUS_WARMUP_SHIFT           1
#define SLEEP_INT_STATUS_WAKEUP                 (1 << 10)            // End of the sleep
#define SLEEP_INT_STATUS_WAKEUP_SHIFT           10
#define SLEEP_INT_STATUS_UNK11                  (1 << 11)            // The firmware only clears it
#define SLEEP_INT_STATUS_UNK11_SHIFT            11

/* Clears bits of INT_STATUS: write 1 to clear */
#define SLEEP_INT_CLEAR                         0x14
#define SLEEP_INT_CLEAR_ASLEEP                  (1 << 0)
#define SLEEP_INT_CLEAR_ASLEEP_SHIFT            0
#define SLEEP_INT_CLEAR_WARMUP                  (1 << 1)
#define SLEEP_INT_CLEAR_WARMUP_SHIFT            1
#define SLEEP_INT_CLEAR_WAKEUP                  (1 << 10)
#define SLEEP_INT_CLEAR_WAKEUP_SHIFT            10
#define SLEEP_INT_CLEAR_UNK11                   (1 << 11)
#define SLEEP_INT_CLEAR_UNK11_SHIFT             11

/* Enables the bits of INT_STATUS */
#define SLEEP_INT_EN                            0x18
#define SLEEP_INT_EN_ASLEEP                     (1 << 0)
#define SLEEP_INT_EN_ASLEEP_SHIFT               0
#define SLEEP_INT_EN_WARMUP                     (1 << 1)
#define SLEEP_INT_EN_WARMUP_SHIFT               1
#define SLEEP_INT_EN_WAKEUP                     (1 << 10)
#define SLEEP_INT_EN_WAKEUP_SHIFT               10
#define SLEEP_INT_EN_UNK11                      (1 << 11)
#define SLEEP_INT_EN_UNK11_SHIFT                11

/* Remainder of the sleep in cycles of the fast clock */
#define SLEEP_FAST_CYCLES                       0x20
#define SLEEP_FAST_CYCLES_CYCLES                (0x1FFF << 0)
#define SLEEP_FAST_CYCLES_CYCLES_SHIFT          0

/* Write: length of the sleep in 32768 Hz cycles; read: present count */
#define SLEEP_SLEEP_TIME                        0x24
#define SLEEP_SLEEP_TIME_CYCLES                 (0x3FFFFF << 0)
#define SLEEP_SLEEP_TIME_CYCLES_SHIFT           0

/* Warm-up time in 32768 Hz cycles, 0xE5 or 0xA3 */
#define SLEEP_WARMUP_TIME                       0x28

/* The firmware writes 4 */
#define SLEEP_UNK2C                             0x2C

/* Write: period of the tick in 32768 Hz cycles, 0 stops it; read: cycles since the last tick */
#define SLEEP_TICK                              0x50
#define SLEEP_TICK_CYCLES                       (0xFFFF << 0)
#define SLEEP_TICK_CYCLES_SHIFT                 0

/* Write: period of the interrupt TIMER in 32768 Hz cycles, 0 stops it; read: present count */
#define SLEEP_TIMER                             0x54
#define SLEEP_TIMER_CYCLES                      (0xFFFF << 0)
#define SLEEP_TIMER_CYCLES_SHIFT                0

/* Starts a measurement over this number of 32768 Hz cycles, 0 stops it */
#define SLEEP_CLK_MEASURE                       0x58
#define SLEEP_CLK_MEASURE_CYCLES                (0xFFFF << 0)
#define SLEEP_CLK_MEASURE_CYCLES_SHIFT          0

/* Fast clock cycles counted in the measurement */
#define SLEEP_CLK_MEASURE_RESULT                0x5C
#define SLEEP_CLK_MEASURE_RESULT_CYCLES         (0x7FFFFFF << 0)
#define SLEEP_CLK_MEASURE_RESULT_CYCLES_SHIFT   0

extern const DebugRegs qcom_sleep_debug_regs;
