#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField rtc_seconds_reg_fields[] = {
    {"SEC0",    RTC_SECONDS_REG_SEC0,   RTC_SECONDS_REG_SEC0_SHIFT, NULL,   0},
    {"SEC1",    RTC_SECONDS_REG_SEC1,   RTC_SECONDS_REG_SEC1_SHIFT, NULL,   0},
};

static const DebugRegField rtc_minutes_reg_fields[] = {
    {"MIN0",    RTC_MINUTES_REG_MIN0,   RTC_MINUTES_REG_MIN0_SHIFT, NULL,   0},
    {"MIN1",    RTC_MINUTES_REG_MIN1,   RTC_MINUTES_REG_MIN1_SHIFT, NULL,   0},
};

static const DebugRegValue rtc_rtc_hours_reg_pm_nam_values[] = {
    {"AM",  RTC_HOURS_REG_PM_nAM_AM},
    {"PM",  RTC_HOURS_REG_PM_nAM_PM},
};

static const DebugRegField rtc_hours_reg_fields[] = {
    {"HOUR0",   RTC_HOURS_REG_HOUR0,    RTC_HOURS_REG_HOUR0_SHIFT,  NULL,                               0},
    {"HOUR1",   RTC_HOURS_REG_HOUR1,    RTC_HOURS_REG_HOUR1_SHIFT,  NULL,                               0},
    {"PM_nAM",  RTC_HOURS_REG_PM_nAM,   RTC_HOURS_REG_PM_nAM_SHIFT, rtc_rtc_hours_reg_pm_nam_values,    ARRAY_SIZE(rtc_rtc_hours_reg_pm_nam_values)},
};

static const DebugRegField rtc_days_reg_fields[] = {
    {"DAY0",    RTC_DAYS_REG_DAY0,  RTC_DAYS_REG_DAY0_SHIFT,    NULL,   0},
    {"DAY1",    RTC_DAYS_REG_DAY1,  RTC_DAYS_REG_DAY1_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_months_reg_fields[] = {
    {"MONTH0",  RTC_MONTHS_REG_MONTH0,  RTC_MONTHS_REG_MONTH0_SHIFT,    NULL,   0},
    {"MONTH1",  RTC_MONTHS_REG_MONTH1,  RTC_MONTHS_REG_MONTH1_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_years_reg_fields[] = {
    {"YEAR0",   RTC_YEARS_REG_YEAR0,    RTC_YEARS_REG_YEAR0_SHIFT,  NULL,   0},
    {"YEAR1",   RTC_YEARS_REG_YEAR1,    RTC_YEARS_REG_YEAR1_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_week_reg_fields[] = {
    {"WEEK",    RTC_WEEK_REG_WEEK,  RTC_WEEK_REG_WEEK_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_alarm_second_reg_fields[] = {
    {"ALARM_SEC0",  RTC_ALARM_SECOND_REG_ALARM_SEC0,    RTC_ALARM_SECOND_REG_ALARM_SEC0_SHIFT,  NULL,   0},
    {"ALARM_SEC1",  RTC_ALARM_SECOND_REG_ALARM_SEC1,    RTC_ALARM_SECOND_REG_ALARM_SEC1_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_alarm_minutes_reg_fields[] = {
    {"ALARM_MIN0",  RTC_ALARM_MINUTES_REG_ALARM_MIN0,   RTC_ALARM_MINUTES_REG_ALARM_MIN0_SHIFT, NULL,   0},
    {"ALARM_MIN1",  RTC_ALARM_MINUTES_REG_ALARM_MIN1,   RTC_ALARM_MINUTES_REG_ALARM_MIN1_SHIFT, NULL,   0},
};

static const DebugRegValue rtc_rtc_alarm_hours_reg_alarm_pm_nam_values[] = {
    {"AM",  RTC_ALARM_HOURS_REG_ALARM_PM_nAM_AM},
    {"PM",  RTC_ALARM_HOURS_REG_ALARM_PM_nAM_PM},
};

static const DebugRegField rtc_alarm_hours_reg_fields[] = {
    {"ALARM_HOUR0",     RTC_ALARM_HOURS_REG_ALARM_HOUR0,    RTC_ALARM_HOURS_REG_ALARM_HOUR0_SHIFT,  NULL,                                           0},
    {"ALARM_HOUR1",     RTC_ALARM_HOURS_REG_ALARM_HOUR1,    RTC_ALARM_HOURS_REG_ALARM_HOUR1_SHIFT,  NULL,                                           0},
    {"ALARM_PM_nAM",    RTC_ALARM_HOURS_REG_ALARM_PM_nAM,   RTC_ALARM_HOURS_REG_ALARM_PM_nAM_SHIFT, rtc_rtc_alarm_hours_reg_alarm_pm_nam_values,    ARRAY_SIZE(rtc_rtc_alarm_hours_reg_alarm_pm_nam_values)},
};

static const DebugRegField rtc_alarm_days_reg_fields[] = {
    {"ALARM_DAY0",  RTC_ALARM_DAYS_REG_ALARM_DAY0,  RTC_ALARM_DAYS_REG_ALARM_DAY0_SHIFT,    NULL,   0},
    {"ALARM_DAY1",  RTC_ALARM_DAYS_REG_ALARM_DAY1,  RTC_ALARM_DAYS_REG_ALARM_DAY1_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_alarm_months_reg_fields[] = {
    {"ALARM_MONTH0",    RTC_ALARM_MONTHS_REG_ALARM_MONTH0,  RTC_ALARM_MONTHS_REG_ALARM_MONTH0_SHIFT,    NULL,   0},
    {"ALARM_MONTH1",    RTC_ALARM_MONTHS_REG_ALARM_MONTH1,  RTC_ALARM_MONTHS_REG_ALARM_MONTH1_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_alarm_years_reg_fields[] = {
    {"ALARM_YEAR0", RTC_ALARM_YEARS_REG_ALARM_YEAR0,    RTC_ALARM_YEARS_REG_ALARM_YEAR0_SHIFT,  NULL,   0},
    {"ALARM_YEAR1", RTC_ALARM_YEARS_REG_ALARM_YEAR1,    RTC_ALARM_YEARS_REG_ALARM_YEAR1_SHIFT,  NULL,   0},
};

static const DebugRegValue rtc_rtc_ctrl_reg_stop_rtc_values[] = {
    {"FROZEN",  RTC_CTRL_REG_STOP_RTC_FROZEN},
    {"RUNNING", RTC_CTRL_REG_STOP_RTC_RUNNING},
};

static const DebugRegValue rtc_rtc_ctrl_reg_mode_12_24_values[] = {
    {"HOUR_24", RTC_CTRL_REG_MODE_12_24_HOUR_24},
    {"HOUR_12", RTC_CTRL_REG_MODE_12_24_HOUR_12},
};

static const DebugRegValue rtc_rtc_ctrl_reg_test_mode_values[] = {
    {"FUNCTIONAL",  RTC_CTRL_REG_TEST_MODE_FUNCTIONAL},
    {"TEST",        RTC_CTRL_REG_TEST_MODE_TEST},
};

static const DebugRegValue rtc_rtc_ctrl_reg_rtc_disable_values[] = {
    {"ENABLED",     RTC_CTRL_REG_RTC_DISABLE_ENABLED},
    {"DISABLED",    RTC_CTRL_REG_RTC_DISABLE_DISABLED},
};

static const DebugRegField rtc_ctrl_reg_fields[] = {
    {"STOP_RTC",        RTC_CTRL_REG_STOP_RTC,          RTC_CTRL_REG_STOP_RTC_SHIFT,        rtc_rtc_ctrl_reg_stop_rtc_values,       ARRAY_SIZE(rtc_rtc_ctrl_reg_stop_rtc_values)},
    {"ROUND_30S",       RTC_CTRL_REG_ROUND_30S,         RTC_CTRL_REG_ROUND_30S_SHIFT,       NULL,                                   0},
    {"AUTO_COMP",       RTC_CTRL_REG_AUTO_COMP,         RTC_CTRL_REG_AUTO_COMP_SHIFT,       NULL,                                   0},
    {"MODE_12_24",      RTC_CTRL_REG_MODE_12_24,        RTC_CTRL_REG_MODE_12_24_SHIFT,      rtc_rtc_ctrl_reg_mode_12_24_values,     ARRAY_SIZE(rtc_rtc_ctrl_reg_mode_12_24_values)},
    {"TEST_MODE",       RTC_CTRL_REG_TEST_MODE,         RTC_CTRL_REG_TEST_MODE_SHIFT,       rtc_rtc_ctrl_reg_test_mode_values,      ARRAY_SIZE(rtc_rtc_ctrl_reg_test_mode_values)},
    {"SET_32_COUNTER",  RTC_CTRL_REG_SET_32_COUNTER,    RTC_CTRL_REG_SET_32_COUNTER_SHIFT,  NULL,                                   0},
    {"RTC_DISABLE",     RTC_CTRL_REG_RTC_DISABLE,       RTC_CTRL_REG_RTC_DISABLE_SHIFT,     rtc_rtc_ctrl_reg_rtc_disable_values,    ARRAY_SIZE(rtc_rtc_ctrl_reg_rtc_disable_values)},
};

static const DebugRegValue rtc_rtc_status_reg_run_values[] = {
    {"FROZEN",  RTC_STATUS_REG_RUN_FROZEN},
    {"RUNNING", RTC_STATUS_REG_RUN_RUNNING},
};

static const DebugRegField rtc_status_reg_fields[] = {
    {"BUSY",        RTC_STATUS_REG_BUSY,        RTC_STATUS_REG_BUSY_SHIFT,      NULL,                           0},
    {"RUN",         RTC_STATUS_REG_RUN,         RTC_STATUS_REG_RUN_SHIFT,       rtc_rtc_status_reg_run_values,  ARRAY_SIZE(rtc_rtc_status_reg_run_values)},
    {"1S_EVENT",    RTC_STATUS_REG_1S_EVENT,    RTC_STATUS_REG_1S_EVENT_SHIFT,  NULL,                           0},
    {"1M_EVENT",    RTC_STATUS_REG_1M_EVENT,    RTC_STATUS_REG_1M_EVENT_SHIFT,  NULL,                           0},
    {"1H_EVENT",    RTC_STATUS_REG_1H_EVENT,    RTC_STATUS_REG_1H_EVENT_SHIFT,  NULL,                           0},
    {"1D_EVENT",    RTC_STATUS_REG_1D_EVENT,    RTC_STATUS_REG_1D_EVENT_SHIFT,  NULL,                           0},
    {"ALARM",       RTC_STATUS_REG_ALARM,       RTC_STATUS_REG_ALARM_SHIFT,     NULL,                           0},
    {"POWER_UP",    RTC_STATUS_REG_POWER_UP,    RTC_STATUS_REG_POWER_UP_SHIFT,  NULL,                           0},
};

static const DebugRegValue rtc_rtc_interrupts_reg_every_values[] = {
    {"SECOND",  RTC_INTERRUPTS_REG_EVERY_SECOND},
    {"MINUTE",  RTC_INTERRUPTS_REG_EVERY_MINUTE},
    {"HOUR",    RTC_INTERRUPTS_REG_EVERY_HOUR},
    {"DAY",     RTC_INTERRUPTS_REG_EVERY_DAY},
};

static const DebugRegField rtc_interrupts_reg_fields[] = {
    {"EVERY",       RTC_INTERRUPTS_REG_EVERY,       RTC_INTERRUPTS_REG_EVERY_SHIFT,     rtc_rtc_interrupts_reg_every_values,    ARRAY_SIZE(rtc_rtc_interrupts_reg_every_values)},
    {"IT_TIMER",    RTC_INTERRUPTS_REG_IT_TIMER,    RTC_INTERRUPTS_REG_IT_TIMER_SHIFT,  NULL,                                   0},
    {"IT_ALARM",    RTC_INTERRUPTS_REG_IT_ALARM,    RTC_INTERRUPTS_REG_IT_ALARM_SHIFT,  NULL,                                   0},
};

static const DebugReg rtc_regs[] = {
    {"SECONDS_REG",         RTC_SECONDS_REG,        rtc_seconds_reg_fields,         ARRAY_SIZE(rtc_seconds_reg_fields)},
    {"MINUTES_REG",         RTC_MINUTES_REG,        rtc_minutes_reg_fields,         ARRAY_SIZE(rtc_minutes_reg_fields)},
    {"HOURS_REG",           RTC_HOURS_REG,          rtc_hours_reg_fields,           ARRAY_SIZE(rtc_hours_reg_fields)},
    {"DAYS_REG",            RTC_DAYS_REG,           rtc_days_reg_fields,            ARRAY_SIZE(rtc_days_reg_fields)},
    {"MONTHS_REG",          RTC_MONTHS_REG,         rtc_months_reg_fields,          ARRAY_SIZE(rtc_months_reg_fields)},
    {"YEARS_REG",           RTC_YEARS_REG,          rtc_years_reg_fields,           ARRAY_SIZE(rtc_years_reg_fields)},
    {"WEEK_REG",            RTC_WEEK_REG,           rtc_week_reg_fields,            ARRAY_SIZE(rtc_week_reg_fields)},
    {"ALARM_SECOND_REG",    RTC_ALARM_SECOND_REG,   rtc_alarm_second_reg_fields,    ARRAY_SIZE(rtc_alarm_second_reg_fields)},
    {"ALARM_MINUTES_REG",   RTC_ALARM_MINUTES_REG,  rtc_alarm_minutes_reg_fields,   ARRAY_SIZE(rtc_alarm_minutes_reg_fields)},
    {"ALARM_HOURS_REG",     RTC_ALARM_HOURS_REG,    rtc_alarm_hours_reg_fields,     ARRAY_SIZE(rtc_alarm_hours_reg_fields)},
    {"ALARM_DAYS_REG",      RTC_ALARM_DAYS_REG,     rtc_alarm_days_reg_fields,      ARRAY_SIZE(rtc_alarm_days_reg_fields)},
    {"ALARM_MONTHS_REG",    RTC_ALARM_MONTHS_REG,   rtc_alarm_months_reg_fields,    ARRAY_SIZE(rtc_alarm_months_reg_fields)},
    {"ALARM_YEARS_REG",     RTC_ALARM_YEARS_REG,    rtc_alarm_years_reg_fields,     ARRAY_SIZE(rtc_alarm_years_reg_fields)},
    {"CTRL_REG",            RTC_CTRL_REG,           rtc_ctrl_reg_fields,            ARRAY_SIZE(rtc_ctrl_reg_fields)},
    {"STATUS_REG",          RTC_STATUS_REG,         rtc_status_reg_fields,          ARRAY_SIZE(rtc_status_reg_fields)},
    {"INTERRUPTS_REG",      RTC_INTERRUPTS_REG,     rtc_interrupts_reg_fields,      ARRAY_SIZE(rtc_interrupts_reg_fields)},
    {"COMP_LSB_REG",        RTC_COMP_LSB_REG,       NULL,                           0},
    {"COMP_MSB_REG",        RTC_COMP_MSB_REG,       NULL,                           0},
};

const DebugRegs ti_rtc_debug_regs = {
    .regs = rtc_regs,
    .count = ARRAY_SIZE(rtc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
