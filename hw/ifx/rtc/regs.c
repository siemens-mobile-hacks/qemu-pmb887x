#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField rtc_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegField rtc_ctrl_fields[] = {
    {"RTCOUTEN",    RTC_CTRL_RTCOUTEN,      RTC_CTRL_RTCOUTEN_SHIFT,    NULL,   0},
    {"RTCINT",      RTC_CTRL_RTCINT,        RTC_CTRL_RTCINT_SHIFT,      NULL,   0},
    {"CLK32KEN",    RTC_CTRL_CLK32KEN,      RTC_CTRL_CLK32KEN_SHIFT,    NULL,   0},
    {"PU32K",       RTC_CTRL_PU32K,         RTC_CTRL_PU32K_SHIFT,       NULL,   0},
    {"CLK_SEL",     RTC_CTRL_CLK_SEL,       RTC_CTRL_CLK_SEL_SHIFT,     NULL,   0},
    {"CLR_RTCINT",  RTC_CTRL_CLR_RTCINT,    RTC_CTRL_CLR_RTCINT_SHIFT,  NULL,   0},
    {"RTCBAD",      RTC_CTRL_RTCBAD,        RTC_CTRL_RTCBAD_SHIFT,      NULL,   0},
    {"CLR_RTCBAD",  RTC_CTRL_CLR_RTCBAD,    RTC_CTRL_CLR_RTCBAD_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_con_fields[] = {
    {"RUN",     RTC_CON_RUN,    RTC_CON_RUN_SHIFT,      NULL,   0},
    {"PRE",     RTC_CON_PRE,    RTC_CON_PRE_SHIFT,      NULL,   0},
    {"T14DEC",  RTC_CON_T14DEC, RTC_CON_T14DEC_SHIFT,   NULL,   0},
    {"T14INC",  RTC_CON_T14INC, RTC_CON_T14INC_SHIFT,   NULL,   0},
    {"ACCPOS",  RTC_CON_ACCPOS, RTC_CON_ACCPOS_SHIFT,   NULL,   0},
};

static const DebugRegField rtc_t14_fields[] = {
    {"REL", RTC_T14_REL,    RTC_T14_REL_SHIFT,  NULL,   0},
    {"CNT", RTC_T14_CNT,    RTC_T14_CNT_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_cnt_fields[] = {
    {"CNT", RTC_CNT_CNT,    RTC_CNT_CNT_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_rel_fields[] = {
    {"REL", RTC_REL_REL,    RTC_REL_REL_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_isnc_fields[] = {
    {"T14IE",   RTC_ISNC_T14IE,     RTC_ISNC_T14IE_SHIFT,   NULL,   0},
    {"T14IR",   RTC_ISNC_T14IR,     RTC_ISNC_T14IR_SHIFT,   NULL,   0},
    {"RTC0IE",  RTC_ISNC_RTC0IE,    RTC_ISNC_RTC0IE_SHIFT,  NULL,   0},
    {"RTC0IR",  RTC_ISNC_RTC0IR,    RTC_ISNC_RTC0IR_SHIFT,  NULL,   0},
    {"RTC1IE",  RTC_ISNC_RTC1IE,    RTC_ISNC_RTC1IE_SHIFT,  NULL,   0},
    {"RTC1IR",  RTC_ISNC_RTC1IR,    RTC_ISNC_RTC1IR_SHIFT,  NULL,   0},
    {"RTC2IE",  RTC_ISNC_RTC2IE,    RTC_ISNC_RTC2IE_SHIFT,  NULL,   0},
    {"RTC2IR",  RTC_ISNC_RTC2IR,    RTC_ISNC_RTC2IR_SHIFT,  NULL,   0},
    {"RTC3IE",  RTC_ISNC_RTC3IE,    RTC_ISNC_RTC3IE_SHIFT,  NULL,   0},
    {"RTC3IR",  RTC_ISNC_RTC3IR,    RTC_ISNC_RTC3IR_SHIFT,  NULL,   0},
    {"ALARMIE", RTC_ISNC_ALARMIE,   RTC_ISNC_ALARMIE_SHIFT, NULL,   0},
    {"ALARMIR", RTC_ISNC_ALARMIR,   RTC_ISNC_ALARMIR_SHIFT, NULL,   0},
};

static const DebugRegField rtc_isnrc_fields[] = {
    {"T14",         RTC_ISNRC_T14,          RTC_ISNRC_T14_SHIFT,        NULL,   0},
    {"T14_SET",     RTC_ISNRC_T14_SET,      RTC_ISNRC_T14_SET_SHIFT,    NULL,   0},
    {"RTC0",        RTC_ISNRC_RTC0,         RTC_ISNRC_RTC0_SHIFT,       NULL,   0},
    {"RTC0_SET",    RTC_ISNRC_RTC0_SET,     RTC_ISNRC_RTC0_SET_SHIFT,   NULL,   0},
    {"RTC1",        RTC_ISNRC_RTC1,         RTC_ISNRC_RTC1_SHIFT,       NULL,   0},
    {"RTC1_SET",    RTC_ISNRC_RTC1_SET,     RTC_ISNRC_RTC1_SET_SHIFT,   NULL,   0},
    {"RTC2",        RTC_ISNRC_RTC2,         RTC_ISNRC_RTC2_SHIFT,       NULL,   0},
    {"RTC2_SET",    RTC_ISNRC_RTC2_SET,     RTC_ISNRC_RTC2_SET_SHIFT,   NULL,   0},
    {"RTC3",        RTC_ISNRC_RTC3,         RTC_ISNRC_RTC3_SHIFT,       NULL,   0},
    {"RTC3_SET",    RTC_ISNRC_RTC3_SET,     RTC_ISNRC_RTC3_SET_SHIFT,   NULL,   0},
    {"ALARM",       RTC_ISNRC_ALARM,        RTC_ISNRC_ALARM_SHIFT,      NULL,   0},
    {"ALARM_SET",   RTC_ISNRC_ALARM_SET,    RTC_ISNRC_ALARM_SET_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_alarm_fields[] = {
    {"VALUE",   RTC_ALARM_VALUE,    RTC_ALARM_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField rtc_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg rtc_regs[] = {
    {"CLC",     RTC_CLC,    rtc_clc_fields,     ARRAY_SIZE(rtc_clc_fields)},
    {"ID",      RTC_ID,     rtc_id_fields,      ARRAY_SIZE(rtc_id_fields)},
    {"CTRL",    RTC_CTRL,   rtc_ctrl_fields,    ARRAY_SIZE(rtc_ctrl_fields)},
    {"CON",     RTC_CON,    rtc_con_fields,     ARRAY_SIZE(rtc_con_fields)},
    {"T14",     RTC_T14,    rtc_t14_fields,     ARRAY_SIZE(rtc_t14_fields)},
    {"CNT",     RTC_CNT,    rtc_cnt_fields,     ARRAY_SIZE(rtc_cnt_fields)},
    {"REL",     RTC_REL,    rtc_rel_fields,     ARRAY_SIZE(rtc_rel_fields)},
    {"ISNC",    RTC_ISNC,   rtc_isnc_fields,    ARRAY_SIZE(rtc_isnc_fields)},
    {"ISNRC",   RTC_ISNRC,  rtc_isnrc_fields,   ARRAY_SIZE(rtc_isnrc_fields)},
    {"ALARM",   RTC_ALARM,  rtc_alarm_fields,   ARRAY_SIZE(rtc_alarm_fields)},
    {"SRC",     RTC_SRC,    rtc_src_fields,     ARRAY_SIZE(rtc_src_fields)},
};

const DebugRegs ifx_rtc_debug_regs = {
    .regs = rtc_regs,
    .count = ARRAY_SIZE(rtc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
