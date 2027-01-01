#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// RTC [MOD_NUM=F049, MOD_REV=00, MOD_32BIT=C0]
// RTC [MOD_NUM=F049, MOD_REV=11, MOD_32BIT=C0]
// Realtime Clock (see RTC in XC27x5X datasheet)
#define RTC_IO_SIZE                 0x00100000
/* Clock Control Register */
#define RTC_CLC                     0x00

/* Module Identifier Register */
#define RTC_ID                      0x08

/* RTC Shell Control Register */
#define RTC_CTRL                    0x10
#define RTC_CTRL_RTCOUTEN           (1 << 0)             // RTC External Interrupt Output Enable
#define RTC_CTRL_RTCOUTEN_SHIFT     0
#define RTC_CTRL_RTCINT             (1 << 1)             // RTC Interrupt Status
#define RTC_CTRL_RTCINT_SHIFT       1
#define RTC_CTRL_CLK32KEN           (1 << 2)             // 32k Clock Enable
#define RTC_CTRL_CLK32KEN_SHIFT     2
#define RTC_CTRL_PU32K              (1 << 3)             // 32 kHz Oscillator Power Up
#define RTC_CTRL_PU32K_SHIFT        3
#define RTC_CTRL_CLK_SEL            (1 << 4)             // RTC Logic Clock Select
#define RTC_CTRL_CLK_SEL_SHIFT      4
#define RTC_CTRL_CLR_RTCINT         (1 << 8)             // Clears RTCINT
#define RTC_CTRL_CLR_RTCINT_SHIFT   8
#define RTC_CTRL_RTCBAD             (1 << 9)             // RTC Content Inconsistent Due to Power Supply Drop Down
#define RTC_CTRL_RTCBAD_SHIFT       9
#define RTC_CTRL_CLR_RTCBAD         (1 << 10)            // Clears RTCBAD
#define RTC_CTRL_CLR_RTCBAD_SHIFT   10

/* RTC Control Register */
#define RTC_CON                     0x14
#define RTC_CON_RUN                 (1 << 0)             // RTC Enable
#define RTC_CON_RUN_SHIFT           0
#define RTC_CON_PRE                 (1 << 1)             // RTC Input Source Pre-Scaler Enable
#define RTC_CON_PRE_SHIFT           1
#define RTC_CON_T14DEC              (1 << 2)             // Decrement T14 Timer Value
#define RTC_CON_T14DEC_SHIFT        2
#define RTC_CON_T14INC              (1 << 3)             // Increment T14 Timer Value
#define RTC_CON_T14INC_SHIFT        3
#define RTC_CON_ACCPOS              (1 << 15)            // RTC Register Access Possible
#define RTC_CON_ACCPOS_SHIFT        15

/* Timer T14 Count/Reload Register */
#define RTC_T14                     0x18
#define RTC_T14_REL                 (0xFFFF << 0)        // Timer T14 Reload Value
#define RTC_T14_REL_SHIFT           0
#define RTC_T14_CNT                 (0xFFFFU << 16)      // Timer T14 Count Value
#define RTC_T14_CNT_SHIFT           16

/* RTC Count Register */
#define RTC_CNT                     0x1C
#define RTC_CNT_CNT                 (0xFFFFFFFFU << 0)   // RTC Timer Count Value
#define RTC_CNT_CNT_SHIFT           0

/* RTC Reload Register */
#define RTC_REL                     0x20
#define RTC_REL_REL                 (0xFFFFFFFFU << 0)   // RTC Timer Reload Value
#define RTC_REL_REL_SHIFT           0

/* Interrupt Sub-Node Control Register */
#define RTC_ISNC                    0x24
#define RTC_ISNC_T14IE              (1 << 0)             // T14 Overflow Interrupt Enable Control Bit
#define RTC_ISNC_T14IE_SHIFT        0
#define RTC_ISNC_T14IR              (1 << 1)             // T14 Overflow Interrupt Request Flag
#define RTC_ISNC_T14IR_SHIFT        1
#define RTC_ISNC_RTC0IE             (1 << 2)             // Section CNTx Interrupt Enable Control Bit
#define RTC_ISNC_RTC0IE_SHIFT       2
#define RTC_ISNC_RTC0IR             (1 << 3)             // Section CNTx Interrupt Request Flag
#define RTC_ISNC_RTC0IR_SHIFT       3
#define RTC_ISNC_RTC1IE             (1 << 4)             // Section CNTx Interrupt Enable Control Bit
#define RTC_ISNC_RTC1IE_SHIFT       4
#define RTC_ISNC_RTC1IR             (1 << 5)             // Section CNTx Interrupt Request Flag
#define RTC_ISNC_RTC1IR_SHIFT       5
#define RTC_ISNC_RTC2IE             (1 << 6)             // Section CNTx Interrupt Enable Control Bit
#define RTC_ISNC_RTC2IE_SHIFT       6
#define RTC_ISNC_RTC2IR             (1 << 7)             // Section CNTx Interrupt Request Flag
#define RTC_ISNC_RTC2IR_SHIFT       7
#define RTC_ISNC_RTC3IE             (1 << 8)             // Section CNTx Interrupt Enable Control Bit
#define RTC_ISNC_RTC3IE_SHIFT       8
#define RTC_ISNC_RTC3IR             (1 << 9)             // Section CNTx Interrupt Request Flag
#define RTC_ISNC_RTC3IR_SHIFT       9
#define RTC_ISNC_ALARMIE            (1 << 10)            // Alarm Interrupt Enable Control Bit
#define RTC_ISNC_ALARMIE_SHIFT      10
#define RTC_ISNC_ALARMIR            (1 << 11)            // Alarm Interrupt Request Flag
#define RTC_ISNC_ALARMIR_SHIFT      11

/* Interrupt Sub-Node Request Clear Register */
#define RTC_ISNRC                   0x28
#define RTC_ISNRC_T14               (1 << 0)             // Clear T14 Interrupt Request Flag
#define RTC_ISNRC_T14_SHIFT         0
#define RTC_ISNRC_T14_SET           (1 << 1)             // Set T14 Interrupt Request Flag
#define RTC_ISNRC_T14_SET_SHIFT     1
#define RTC_ISNRC_RTC0              (1 << 2)             // Clear RTC0 Interrupt Request Flag
#define RTC_ISNRC_RTC0_SHIFT        2
#define RTC_ISNRC_RTC0_SET          (1 << 3)             // Set RTC0 Interrupt Request Flag
#define RTC_ISNRC_RTC0_SET_SHIFT    3
#define RTC_ISNRC_RTC1              (1 << 4)             // Clear RTC1 Interrupt Request Flag
#define RTC_ISNRC_RTC1_SHIFT        4
#define RTC_ISNRC_RTC1_SET          (1 << 5)             // Set RTC1 Interrupt Request Flag
#define RTC_ISNRC_RTC1_SET_SHIFT    5
#define RTC_ISNRC_RTC2              (1 << 6)             // Clear RTC2 Interrupt Request Flag
#define RTC_ISNRC_RTC2_SHIFT        6
#define RTC_ISNRC_RTC2_SET          (1 << 7)             // Set RTC2 Interrupt Request Flag
#define RTC_ISNRC_RTC2_SET_SHIFT    7
#define RTC_ISNRC_RTC3              (1 << 8)             // Clear RTC3 Interrupt Request Flag
#define RTC_ISNRC_RTC3_SHIFT        8
#define RTC_ISNRC_RTC3_SET          (1 << 9)             // Set RTC3 Interrupt Request Flag
#define RTC_ISNRC_RTC3_SET_SHIFT    9
#define RTC_ISNRC_ALARM             (1 << 10)            // Clear Alarm Interrupt Request Flag
#define RTC_ISNRC_ALARM_SHIFT       10
#define RTC_ISNRC_ALARM_SET         (1 << 11)            // Set Alarm Interrupt Request Flag
#define RTC_ISNRC_ALARM_SET_SHIFT   11

/* RTC Alarm Register */
#define RTC_ALARM                   0x2C
#define RTC_ALARM_VALUE             (0xFFFFFFFFU << 0)
#define RTC_ALARM_VALUE_SHIFT       0

/* Service Routing Control Register */
#define RTC_SRC                     0xF0

extern const DebugRegs ifx_rtc_debug_regs;
