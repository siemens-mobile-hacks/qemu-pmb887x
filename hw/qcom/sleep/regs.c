#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField sleep_sys_reset_status_fields[] = {
    {"WATCHDOG",    SLEEP_SYS_RESET_STATUS_WATCHDOG,    SLEEP_SYS_RESET_STATUS_WATCHDOG_SHIFT,  NULL,   0},
};

static const DebugRegField sleep_sleep_ctl_fields[] = {
    {"WDOG_RESET",      SLEEP_SLEEP_CTL_WDOG_RESET,         SLEEP_SLEEP_CTL_WDOG_RESET_SHIFT,       NULL,   0},
    {"AUTOKICK_SLEEP",  SLEEP_SLEEP_CTL_AUTOKICK_SLEEP,     SLEEP_SLEEP_CTL_AUTOKICK_SLEEP_SHIFT,   NULL,   0},
    {"AUTOKICK_TIMER0", SLEEP_SLEEP_CTL_AUTOKICK_TIMER0,    SLEEP_SLEEP_CTL_AUTOKICK_TIMER0_SHIFT,  NULL,   0},
    {"AUTOKICK_TIMER1", SLEEP_SLEEP_CTL_AUTOKICK_TIMER1,    SLEEP_SLEEP_CTL_AUTOKICK_TIMER1_SHIFT,  NULL,   0},
};

static const DebugRegField sleep_int_status_fields[] = {
    {"ASLEEP",  SLEEP_INT_STATUS_ASLEEP,    SLEEP_INT_STATUS_ASLEEP_SHIFT,  NULL,   0},
    {"WARMUP",  SLEEP_INT_STATUS_WARMUP,    SLEEP_INT_STATUS_WARMUP_SHIFT,  NULL,   0},
    {"WAKEUP",  SLEEP_INT_STATUS_WAKEUP,    SLEEP_INT_STATUS_WAKEUP_SHIFT,  NULL,   0},
    {"UNK11",   SLEEP_INT_STATUS_UNK11,     SLEEP_INT_STATUS_UNK11_SHIFT,   NULL,   0},
};

static const DebugRegField sleep_int_clear_fields[] = {
    {"ASLEEP",  SLEEP_INT_CLEAR_ASLEEP, SLEEP_INT_CLEAR_ASLEEP_SHIFT,   NULL,   0},
    {"WARMUP",  SLEEP_INT_CLEAR_WARMUP, SLEEP_INT_CLEAR_WARMUP_SHIFT,   NULL,   0},
    {"WAKEUP",  SLEEP_INT_CLEAR_WAKEUP, SLEEP_INT_CLEAR_WAKEUP_SHIFT,   NULL,   0},
    {"UNK11",   SLEEP_INT_CLEAR_UNK11,  SLEEP_INT_CLEAR_UNK11_SHIFT,    NULL,   0},
};

static const DebugRegField sleep_int_en_fields[] = {
    {"ASLEEP",  SLEEP_INT_EN_ASLEEP,    SLEEP_INT_EN_ASLEEP_SHIFT,  NULL,   0},
    {"WARMUP",  SLEEP_INT_EN_WARMUP,    SLEEP_INT_EN_WARMUP_SHIFT,  NULL,   0},
    {"WAKEUP",  SLEEP_INT_EN_WAKEUP,    SLEEP_INT_EN_WAKEUP_SHIFT,  NULL,   0},
    {"UNK11",   SLEEP_INT_EN_UNK11,     SLEEP_INT_EN_UNK11_SHIFT,   NULL,   0},
};

static const DebugRegField sleep_fast_cycles_fields[] = {
    {"CYCLES",  SLEEP_FAST_CYCLES_CYCLES,   SLEEP_FAST_CYCLES_CYCLES_SHIFT, NULL,   0},
};

static const DebugRegField sleep_sleep_time_fields[] = {
    {"CYCLES",  SLEEP_SLEEP_TIME_CYCLES,    SLEEP_SLEEP_TIME_CYCLES_SHIFT,  NULL,   0},
};

static const DebugRegField sleep_tick_fields[] = {
    {"CYCLES",  SLEEP_TICK_CYCLES,  SLEEP_TICK_CYCLES_SHIFT,    NULL,   0},
};

static const DebugRegField sleep_timer_fields[] = {
    {"CYCLES",  SLEEP_TIMER_CYCLES, SLEEP_TIMER_CYCLES_SHIFT,   NULL,   0},
};

static const DebugRegField sleep_clk_measure_fields[] = {
    {"CYCLES",  SLEEP_CLK_MEASURE_CYCLES,   SLEEP_CLK_MEASURE_CYCLES_SHIFT, NULL,   0},
};

static const DebugRegField sleep_clk_measure_result_fields[] = {
    {"CYCLES",  SLEEP_CLK_MEASURE_RESULT_CYCLES,    SLEEP_CLK_MEASURE_RESULT_CYCLES_SHIFT,  NULL,   0},
};

static const DebugReg sleep_regs[] = {
    {"SYS_RESET_STATUS",    SLEEP_SYS_RESET_STATUS,     sleep_sys_reset_status_fields,      ARRAY_SIZE(sleep_sys_reset_status_fields)},
    {"SLEEP_CTL",           SLEEP_SLEEP_CTL,            sleep_sleep_ctl_fields,             ARRAY_SIZE(sleep_sleep_ctl_fields)},
    {"INT_STATUS",          SLEEP_INT_STATUS,           sleep_int_status_fields,            ARRAY_SIZE(sleep_int_status_fields)},
    {"INT_CLEAR",           SLEEP_INT_CLEAR,            sleep_int_clear_fields,             ARRAY_SIZE(sleep_int_clear_fields)},
    {"INT_EN",              SLEEP_INT_EN,               sleep_int_en_fields,                ARRAY_SIZE(sleep_int_en_fields)},
    {"FAST_CYCLES",         SLEEP_FAST_CYCLES,          sleep_fast_cycles_fields,           ARRAY_SIZE(sleep_fast_cycles_fields)},
    {"SLEEP_TIME",          SLEEP_SLEEP_TIME,           sleep_sleep_time_fields,            ARRAY_SIZE(sleep_sleep_time_fields)},
    {"WARMUP_TIME",         SLEEP_WARMUP_TIME,          NULL,                               0},
    {"UNK2C",               SLEEP_UNK2C,                NULL,                               0},
    {"TICK",                SLEEP_TICK,                 sleep_tick_fields,                  ARRAY_SIZE(sleep_tick_fields)},
    {"TIMER",               SLEEP_TIMER,                sleep_timer_fields,                 ARRAY_SIZE(sleep_timer_fields)},
    {"CLK_MEASURE",         SLEEP_CLK_MEASURE,          sleep_clk_measure_fields,           ARRAY_SIZE(sleep_clk_measure_fields)},
    {"CLK_MEASURE_RESULT",  SLEEP_CLK_MEASURE_RESULT,   sleep_clk_measure_result_fields,    ARRAY_SIZE(sleep_clk_measure_result_fields)},
};

const DebugRegs qcom_sleep_debug_regs = {
    .regs = sleep_regs,
    .count = ARRAY_SIZE(sleep_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
