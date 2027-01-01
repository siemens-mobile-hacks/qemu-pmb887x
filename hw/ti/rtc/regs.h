#pragma once

#include "qemu/debug-regs.h"

// RTC
// Real-time clock (SPRU687 section 1)
#define RTC_IO_SIZE                             0x00000054
/* Seconds (BCD) */
#define RTC_SECONDS_REG                         0x00
#define RTC_SECONDS_REG_SEC0                    (0xF << 0)   // 1st digit of seconds, 0 to 9
#define RTC_SECONDS_REG_SEC0_SHIFT              0
#define RTC_SECONDS_REG_SEC1                    (0x7 << 4)   // 2nd digit of seconds, 0 to 5
#define RTC_SECONDS_REG_SEC1_SHIFT              4

/* Minutes (BCD) */
#define RTC_MINUTES_REG                         0x04
#define RTC_MINUTES_REG_MIN0                    (0xF << 0)   // 1st digit of minutes, 0 to 9
#define RTC_MINUTES_REG_MIN0_SHIFT              0
#define RTC_MINUTES_REG_MIN1                    (0x7 << 4)   // 2nd digit of minutes, 0 to 5
#define RTC_MINUTES_REG_MIN1_SHIFT              4

/* Hours (BCD) */
#define RTC_HOURS_REG                           0x08
#define RTC_HOURS_REG_HOUR0                     (0xF << 0)   // 1st digit of hours, 0 to 9
#define RTC_HOURS_REG_HOUR0_SHIFT               0
#define RTC_HOURS_REG_HOUR1                     (0x3 << 4)   // 2nd digit of hours, 0 to 2
#define RTC_HOURS_REG_HOUR1_SHIFT               4
#define RTC_HOURS_REG_PM_nAM                    (1 << 7)     // Only used in PM/AM mode (otherwise 0)
#define RTC_HOURS_REG_PM_nAM_SHIFT              7
#define RTC_HOURS_REG_PM_nAM_AM                 0x0
#define RTC_HOURS_REG_PM_nAM_PM                 0x80

/* Days (BCD) */
#define RTC_DAYS_REG                            0x0C
#define RTC_DAYS_REG_DAY0                       (0xF << 0)   // 1st digit of days, 0 to 9
#define RTC_DAYS_REG_DAY0_SHIFT                 0
#define RTC_DAYS_REG_DAY1                       (0x3 << 4)   // 2nd digit of days, 0 to 3
#define RTC_DAYS_REG_DAY1_SHIFT                 4

/* Months (BCD), 01 = January */
#define RTC_MONTHS_REG                          0x10
#define RTC_MONTHS_REG_MONTH0                   (0xF << 0)   // 1st digit of months, 0 to 9
#define RTC_MONTHS_REG_MONTH0_SHIFT             0
#define RTC_MONTHS_REG_MONTH1                   (1 << 4)     // 2nd digit of months, 0 to 1
#define RTC_MONTHS_REG_MONTH1_SHIFT             4

/* Years (BCD) */
#define RTC_YEARS_REG                           0x14
#define RTC_YEARS_REG_YEAR0                     (0xF << 0)   // 1st digit of years, 0 to 9
#define RTC_YEARS_REG_YEAR0_SHIFT               0
#define RTC_YEARS_REG_YEAR1                     (0xF << 4)   // 2nd digit of years, 0 to 9
#define RTC_YEARS_REG_YEAR1_SHIFT               4

/* Day of the week */
#define RTC_WEEK_REG                            0x18
#define RTC_WEEK_REG_WEEK                       (0x7 << 0)   // Day of the week, 0 to 6: Sunday = 0, Saturday = 6
#define RTC_WEEK_REG_WEEK_SHIFT                 0

/* Alarm seconds (BCD) */
#define RTC_ALARM_SECOND_REG                    0x20
#define RTC_ALARM_SECOND_REG_ALARM_SEC0         (0xF << 0)   // 1st digit of seconds, 0 to 9
#define RTC_ALARM_SECOND_REG_ALARM_SEC0_SHIFT   0
#define RTC_ALARM_SECOND_REG_ALARM_SEC1         (0x7 << 4)   // 2nd digit of seconds, 0 to 5
#define RTC_ALARM_SECOND_REG_ALARM_SEC1_SHIFT   4

/* Alarm minutes (BCD) */
#define RTC_ALARM_MINUTES_REG                   0x24
#define RTC_ALARM_MINUTES_REG_ALARM_MIN0        (0xF << 0)   // 1st digit of minutes, 0 to 9
#define RTC_ALARM_MINUTES_REG_ALARM_MIN0_SHIFT  0
#define RTC_ALARM_MINUTES_REG_ALARM_MIN1        (0x7 << 4)   // 2nd digit of minutes, 0 to 5
#define RTC_ALARM_MINUTES_REG_ALARM_MIN1_SHIFT  4

/* Alarm hours (BCD) */
#define RTC_ALARM_HOURS_REG                     0x28
#define RTC_ALARM_HOURS_REG_ALARM_HOUR0         (0xF << 0)   // 1st digit of hours, 0 to 9
#define RTC_ALARM_HOURS_REG_ALARM_HOUR0_SHIFT   0
#define RTC_ALARM_HOURS_REG_ALARM_HOUR1         (0x3 << 4)   // 2nd digit of hours, 0 to 2
#define RTC_ALARM_HOURS_REG_ALARM_HOUR1_SHIFT   4
#define RTC_ALARM_HOURS_REG_ALARM_PM_nAM        (1 << 7)     // Only used in PM/AM mode (otherwise 0)
#define RTC_ALARM_HOURS_REG_ALARM_PM_nAM_SHIFT  7
#define RTC_ALARM_HOURS_REG_ALARM_PM_nAM_AM     0x0
#define RTC_ALARM_HOURS_REG_ALARM_PM_nAM_PM     0x80

/* Alarm days (BCD) */
#define RTC_ALARM_DAYS_REG                      0x2C
#define RTC_ALARM_DAYS_REG_ALARM_DAY0           (0xF << 0)   // 1st digit of days, 0 to 9
#define RTC_ALARM_DAYS_REG_ALARM_DAY0_SHIFT     0
#define RTC_ALARM_DAYS_REG_ALARM_DAY1           (0x3 << 4)   // 2nd digit of days, 0 to 3
#define RTC_ALARM_DAYS_REG_ALARM_DAY1_SHIFT     4

/* Alarm months (BCD) */
#define RTC_ALARM_MONTHS_REG                    0x30
#define RTC_ALARM_MONTHS_REG_ALARM_MONTH0       (0xF << 0)   // 1st digit of months, 0 to 9
#define RTC_ALARM_MONTHS_REG_ALARM_MONTH0_SHIFT 0
#define RTC_ALARM_MONTHS_REG_ALARM_MONTH1       (1 << 4)     // 2nd digit of months, 0 to 1
#define RTC_ALARM_MONTHS_REG_ALARM_MONTH1_SHIFT 4

/* Alarm years (BCD) */
#define RTC_ALARM_YEARS_REG                     0x34
#define RTC_ALARM_YEARS_REG_ALARM_YEAR0         (0xF << 0)   // 1st digit of years, 0 to 9
#define RTC_ALARM_YEARS_REG_ALARM_YEAR0_SHIFT   0
#define RTC_ALARM_YEARS_REG_ALARM_YEAR1         (0xF << 4)   // 2nd digit of years, 0 to 9
#define RTC_ALARM_YEARS_REG_ALARM_YEAR1_SHIFT   4

/* RTC control */
#define RTC_CTRL_REG                            0x40
#define RTC_CTRL_REG_STOP_RTC                   (1 << 0)     // Freeze/run the RTC
#define RTC_CTRL_REG_STOP_RTC_SHIFT             0
#define RTC_CTRL_REG_STOP_RTC_FROZEN            0x0
#define RTC_CTRL_REG_STOP_RTC_RUNNING           0x1
#define RTC_CTRL_REG_ROUND_30S                  (1 << 1)     // Round to the closest minute at the next second; write 1, cleared by the RTC
#define RTC_CTRL_REG_ROUND_30S_SHIFT            1
#define RTC_CTRL_REG_AUTO_COMP                  (1 << 2)     // Autocompensation enable
#define RTC_CTRL_REG_AUTO_COMP_SHIFT            2
#define RTC_CTRL_REG_MODE_12_24                 (1 << 3)     // Hour mode
#define RTC_CTRL_REG_MODE_12_24_SHIFT           3
#define RTC_CTRL_REG_MODE_12_24_HOUR_24         0x0
#define RTC_CTRL_REG_MODE_12_24_HOUR_12         0x8
#define RTC_CTRL_REG_TEST_MODE                  (1 << 4)     // Test mode: autocompensation when the 32-kHz counter reaches its end
#define RTC_CTRL_REG_TEST_MODE_SHIFT            4
#define RTC_CTRL_REG_TEST_MODE_FUNCTIONAL       0x0
#define RTC_CTRL_REG_TEST_MODE_TEST             0x10
#define RTC_CTRL_REG_SET_32_COUNTER             (1 << 5)     // Set the 32-kHz counter with COMP_REG[14:0]; only while the RTC is frozen
#define RTC_CTRL_REG_SET_32_COUNTER_SHIFT       5
#define RTC_CTRL_REG_RTC_DISABLE                (1 << 6)     // Disable the RTC (no 32-kHz clock); unpredictable if cleared after being set
#define RTC_CTRL_REG_RTC_DISABLE_SHIFT          6
#define RTC_CTRL_REG_RTC_DISABLE_ENABLED        0x0
#define RTC_CTRL_REG_RTC_DISABLE_DISABLED       0x40

/* RTC status */
#define RTC_STATUS_REG                          0x44
#define RTC_STATUS_REG_BUSY                     (1 << 0)     // Updating event; 0: no update in the next 15 us
#define RTC_STATUS_REG_BUSY_SHIFT               0
#define RTC_STATUS_REG_RUN                      (1 << 1)     // Actual RTC state
#define RTC_STATUS_REG_RUN_SHIFT                1
#define RTC_STATUS_REG_RUN_FROZEN               0x0
#define RTC_STATUS_REG_RUN_RUNNING              0x2
#define RTC_STATUS_REG_1S_EVENT                 (1 << 2)     // One second has occurred
#define RTC_STATUS_REG_1S_EVENT_SHIFT           2
#define RTC_STATUS_REG_1M_EVENT                 (1 << 3)     // One minute has occurred
#define RTC_STATUS_REG_1M_EVENT_SHIFT           3
#define RTC_STATUS_REG_1H_EVENT                 (1 << 4)     // One hour has occurred
#define RTC_STATUS_REG_1H_EVENT_SHIFT           4
#define RTC_STATUS_REG_1D_EVENT                 (1 << 5)     // One day has occurred
#define RTC_STATUS_REG_1D_EVENT_SHIFT           5
#define RTC_STATUS_REG_ALARM                    (1 << 6)     // Alarm interrupt generated; write 1 to release the interrupt line
#define RTC_STATUS_REG_ALARM_SHIFT              6
#define RTC_STATUS_REG_POWER_UP                 (1 << 7)     // A reset occurred; write 1 to clear
#define RTC_STATUS_REG_POWER_UP_SHIFT           7

/* RTC interrupts */
#define RTC_INTERRUPTS_REG                      0x48
#define RTC_INTERRUPTS_REG_EVERY                (0x3 << 0)   // Periodic interrupt period
#define RTC_INTERRUPTS_REG_EVERY_SHIFT          0
#define RTC_INTERRUPTS_REG_EVERY_SECOND         0x0
#define RTC_INTERRUPTS_REG_EVERY_MINUTE         0x1
#define RTC_INTERRUPTS_REG_EVERY_HOUR           0x2
#define RTC_INTERRUPTS_REG_EVERY_DAY            0x3
#define RTC_INTERRUPTS_REG_IT_TIMER             (1 << 2)     // Periodic interrupt enable
#define RTC_INTERRUPTS_REG_IT_TIMER_SHIFT       2
#define RTC_INTERRUPTS_REG_IT_ALARM             (1 << 3)     // Alarm interrupt enable
#define RTC_INTERRUPTS_REG_IT_ALARM_SHIFT       3

/* RTC compensation LSB */
#define RTC_COMP_LSB_REG                        0x4C

/* RTC compensation MSB */
#define RTC_COMP_MSB_REG                        0x50

extern const DebugRegs ti_rtc_debug_regs;
