#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField stmr_st_event_ctl_fields[] = {
    {"EVENT_TIME",      STMR_ST_EVENT_CTL_EVENT_TIME,   STMR_ST_EVENT_CTL_EVENT_TIME_SHIFT,     NULL,   0},
    {"ARM_ST_EVENT",    STMR_ST_EVENT_CTL_ARM_ST_EVENT, STMR_ST_EVENT_CTL_ARM_ST_EVENT_SHIFT,   NULL,   0},
};

static const DebugRegValue stmr_stmr_time_cmd_wall_time_cmd_values[] = {
    {"NOW",                 STMR_TIME_CMD_WALL_TIME_CMD_NOW},
    {"ON_LINE_START",       STMR_TIME_CMD_WALL_TIME_CMD_ON_LINE_START},
    {"ST_EVENT",            STMR_TIME_CMD_WALL_TIME_CMD_ST_EVENT},
    {"SAMPLE_RAM_START",    STMR_TIME_CMD_WALL_TIME_CMD_SAMPLE_RAM_START},
};

static const DebugRegValue stmr_stmr_time_cmd_sample_ram_cmd_values[] = {
    {"NONE",            STMR_TIME_CMD_SAMPLE_RAM_CMD_NONE},
    {"ON_LINE_START",   STMR_TIME_CMD_SAMPLE_RAM_CMD_ON_LINE_START},
    {"ST_EVENT",        STMR_TIME_CMD_SAMPLE_RAM_CMD_ST_EVENT},
    {"NOW",             STMR_TIME_CMD_SAMPLE_RAM_CMD_NOW},
};

static const DebugRegField stmr_time_cmd_fields[] = {
    {"WALL_TIME_CMD",   STMR_TIME_CMD_WALL_TIME_CMD,    STMR_TIME_CMD_WALL_TIME_CMD_SHIFT,  stmr_stmr_time_cmd_wall_time_cmd_values,    ARRAY_SIZE(stmr_stmr_time_cmd_wall_time_cmd_values)},
    {"SAMPLE_RAM_CMD",  STMR_TIME_CMD_SAMPLE_RAM_CMD,   STMR_TIME_CMD_SAMPLE_RAM_CMD_SHIFT, stmr_stmr_time_cmd_sample_ram_cmd_values,   ARRAY_SIZE(stmr_stmr_time_cmd_sample_ram_cmd_values)},
};

static const DebugRegField stmr_ref_count_fields[] = {
    {"FRAME_REF_COUNT", STMR_REF_COUNT_FRAME_REF_COUNT, STMR_REF_COUNT_FRAME_REF_COUNT_SHIFT,   NULL,   0},
};

static const DebugRegField stmr_combiner_count_fields[] = {
    {"C0",  STMR_COMBINER_COUNT_C0, STMR_COMBINER_COUNT_C0_SHIFT,   NULL,   0},
    {"C1",  STMR_COMBINER_COUNT_C1, STMR_COMBINER_COUNT_C1_SHIFT,   NULL,   0},
    {"C2",  STMR_COMBINER_COUNT_C2, STMR_COMBINER_COUNT_C2_SHIFT,   NULL,   0},
    {"C3",  STMR_COMBINER_COUNT_C3, STMR_COMBINER_COUNT_C3_SHIFT,   NULL,   0},
};

static const DebugRegField stmr_wall_time_modifier_fields[] = {
    {"TIME",    STMR_WALL_TIME_MODIFIER_TIME,   STMR_WALL_TIME_MODIFIER_TIME_SHIFT, NULL,   0},
    {"SLOT",    STMR_WALL_TIME_MODIFIER_SLOT,   STMR_WALL_TIME_MODIFIER_SLOT_SHIFT, NULL,   0},
};

static const DebugRegValue stmr_stmr_status_dump_cmd_status_dump_values[] = {
    {"NONE",                STMR_STATUS_DUMP_CMD_STATUS_DUMP_NONE},
    {"NOW",                 STMR_STATUS_DUMP_CMD_STATUS_DUMP_NOW},
    {"ST_EVENT",            STMR_STATUS_DUMP_CMD_STATUS_DUMP_ST_EVENT},
    {"SAMPLE_RAM_START",    STMR_STATUS_DUMP_CMD_STATUS_DUMP_SAMPLE_RAM_START},
};

static const DebugRegField stmr_status_dump_cmd_fields[] = {
    {"STATUS_DUMP", STMR_STATUS_DUMP_CMD_STATUS_DUMP,   STMR_STATUS_DUMP_CMD_STATUS_DUMP_SHIFT, stmr_stmr_status_dump_cmd_status_dump_values,   ARRAY_SIZE(stmr_stmr_status_dump_cmd_status_dump_values)},
};

static const DebugRegField stmr_ref_count_status_fields[] = {
    {"FRAME_REF_COUNT", STMR_REF_COUNT_STATUS_FRAME_REF_COUNT,  STMR_REF_COUNT_STATUS_FRAME_REF_COUNT_SHIFT,    NULL,   0},
};

static const DebugRegField stmr_tx_time_status_fields[] = {
    {"TX_FRAME_COUNT",  STMR_TX_TIME_STATUS_TX_FRAME_COUNT, STMR_TX_TIME_STATUS_TX_FRAME_COUNT_SHIFT,   NULL,   0},
};

static const DebugRegField stmr_combiner_count_status_fields[] = {
    {"COUNT",   STMR_COMBINER_COUNT_STATUS_COUNT,   STMR_COMBINER_COUNT_STATUS_COUNT_SHIFT, NULL,   0},
};

static const DebugRegField stmr_prog_int0_status_fields[] = {
    {"EVENT",   STMR_PROG_INT0_STATUS_EVENT,    STMR_PROG_INT0_STATUS_EVENT_SHIFT,  NULL,   0},
};

static const DebugRegField stmr_prog_int1_status_fields[] = {
    {"EVENT",   STMR_PROG_INT1_STATUS_EVENT,    STMR_PROG_INT1_STATUS_EVENT_SHIFT,  NULL,   0},
};

static const DebugRegField stmr_prog_int2_status_fields[] = {
    {"EVENT",   STMR_PROG_INT2_STATUS_EVENT,    STMR_PROG_INT2_STATUS_EVENT_SHIFT,  NULL,   0},
};

static const DebugRegField stmr_prog_int0_cmd_fields[] = {
    {"EVENT",   STMR_PROG_INT0_CMD_EVENT,   STMR_PROG_INT0_CMD_EVENT_SHIFT, NULL,   0},
};

static const DebugRegField stmr_prog_int1_cmd_fields[] = {
    {"EVENT",   STMR_PROG_INT1_CMD_EVENT,   STMR_PROG_INT1_CMD_EVENT_SHIFT, NULL,   0},
};

static const DebugRegField stmr_prog_int2_cmd_fields[] = {
    {"EVENT",   STMR_PROG_INT2_CMD_EVENT,   STMR_PROG_INT2_CMD_EVENT_SHIFT, NULL,   0},
};

static const DebugRegValue stmr_stmr_prog_int0_ctl_ref_sel_values[] = {
    {"C0",          STMR_PROG_INT0_CTL_REF_SEL_C0},
    {"C1",          STMR_PROG_INT0_CTL_REF_SEL_C1},
    {"C2",          STMR_PROG_INT0_CTL_REF_SEL_C2},
    {"C3",          STMR_PROG_INT0_CTL_REF_SEL_C3},
    {"REF_COUNT",   STMR_PROG_INT0_CTL_REF_SEL_REF_COUNT},
};

static const DebugRegField stmr_prog_int0_ctl_fields[] = {
    {"ENABLE",  STMR_PROG_INT0_CTL_ENABLE,  STMR_PROG_INT0_CTL_ENABLE_SHIFT,    NULL,                                   0},
    {"OFFSET",  STMR_PROG_INT0_CTL_OFFSET,  STMR_PROG_INT0_CTL_OFFSET_SHIFT,    NULL,                                   0},
    {"REF_SEL", STMR_PROG_INT0_CTL_REF_SEL, STMR_PROG_INT0_CTL_REF_SEL_SHIFT,   stmr_stmr_prog_int0_ctl_ref_sel_values, ARRAY_SIZE(stmr_stmr_prog_int0_ctl_ref_sel_values)},
};

static const DebugRegValue stmr_stmr_prog_int1_ctl_ref_sel_values[] = {
    {"C0",          STMR_PROG_INT1_CTL_REF_SEL_C0},
    {"C1",          STMR_PROG_INT1_CTL_REF_SEL_C1},
    {"C2",          STMR_PROG_INT1_CTL_REF_SEL_C2},
    {"C3",          STMR_PROG_INT1_CTL_REF_SEL_C3},
    {"REF_COUNT",   STMR_PROG_INT1_CTL_REF_SEL_REF_COUNT},
};

static const DebugRegField stmr_prog_int1_ctl_fields[] = {
    {"ENABLE",  STMR_PROG_INT1_CTL_ENABLE,  STMR_PROG_INT1_CTL_ENABLE_SHIFT,    NULL,                                   0},
    {"OFFSET",  STMR_PROG_INT1_CTL_OFFSET,  STMR_PROG_INT1_CTL_OFFSET_SHIFT,    NULL,                                   0},
    {"REF_SEL", STMR_PROG_INT1_CTL_REF_SEL, STMR_PROG_INT1_CTL_REF_SEL_SHIFT,   stmr_stmr_prog_int1_ctl_ref_sel_values, ARRAY_SIZE(stmr_stmr_prog_int1_ctl_ref_sel_values)},
};

static const DebugRegField stmr_prog_int2_ctl_fields[] = {
    {"ENABLE",  STMR_PROG_INT2_CTL_ENABLE,  STMR_PROG_INT2_CTL_ENABLE_SHIFT,    NULL,   0},
    {"OFFSET",  STMR_PROG_INT2_CTL_OFFSET,  STMR_PROG_INT2_CTL_OFFSET_SHIFT,    NULL,   0},
    {"REF_SEL", STMR_PROG_INT2_CTL_REF_SEL, STMR_PROG_INT2_CTL_REF_SEL_SHIFT,   NULL,   0},
};

static const DebugRegField stmr_prog_int0_event_fields[] = {
    {"TIME",    STMR_PROG_INT0_EVENT_TIME,  STMR_PROG_INT0_EVENT_TIME_SHIFT,    NULL,   0},
};

static const DebugRegField stmr_prog_int1_event_fields[] = {
    {"TIME",    STMR_PROG_INT1_EVENT_TIME,  STMR_PROG_INT1_EVENT_TIME_SHIFT,    NULL,   0},
};

static const DebugRegField stmr_prog_int2_event_fields[] = {
    {"TIME",    STMR_PROG_INT2_EVENT_TIME,  STMR_PROG_INT2_EVENT_TIME_SHIFT,    NULL,   0},
};

static const DebugRegField stmr_gsm_count_fields[] = {
    {"PRESCALE_TIME",   STMR_GSM_COUNT_PRESCALE_TIME,   STMR_GSM_COUNT_PRESCALE_TIME_SHIFT, NULL,   0},
    {"QSYMBOL",         STMR_GSM_COUNT_QSYMBOL,         STMR_GSM_COUNT_QSYMBOL_SHIFT,       NULL,   0},
    {"ODD_FRAME",       STMR_GSM_COUNT_ODD_FRAME,       STMR_GSM_COUNT_ODD_FRAME_SHIFT,     NULL,   0},
};

static const DebugRegField stmr_clk_ena_fields[] = {
    {"EN",  STMR_CLK_ENA_EN,    STMR_CLK_ENA_EN_SHIFT,  NULL,   0},
};

static const DebugReg stmr_regs[] = {
    {"ST_EVENT_CTL",            STMR_ST_EVENT_CTL,              stmr_st_event_ctl_fields,           ARRAY_SIZE(stmr_st_event_ctl_fields)},
    {"TIME_CMD",                STMR_TIME_CMD,                  stmr_time_cmd_fields,               ARRAY_SIZE(stmr_time_cmd_fields)},
    {"REF_COUNT",               STMR_REF_COUNT,                 stmr_ref_count_fields,              ARRAY_SIZE(stmr_ref_count_fields)},
    {"COMBINER_COUNT",          STMR_COMBINER_COUNT,            stmr_combiner_count_fields,         ARRAY_SIZE(stmr_combiner_count_fields)},
    {"WALL_TIME_MODIFIER",      STMR_WALL_TIME_MODIFIER,        stmr_wall_time_modifier_fields,     ARRAY_SIZE(stmr_wall_time_modifier_fields)},
    {"STATUS_DUMP_CMD",         STMR_STATUS_DUMP_CMD,           stmr_status_dump_cmd_fields,        ARRAY_SIZE(stmr_status_dump_cmd_fields)},
    {"REF_COUNT_STATUS",        STMR_REF_COUNT_STATUS,          stmr_ref_count_status_fields,       ARRAY_SIZE(stmr_ref_count_status_fields)},
    {"TX_TIME_STATUS",          STMR_TX_TIME_STATUS,            stmr_tx_time_status_fields,         ARRAY_SIZE(stmr_tx_time_status_fields)},
    {"COMBINER_COUNT_STATUS0",  STMR_COMBINER_COUNT_STATUS0,    stmr_combiner_count_status_fields,  ARRAY_SIZE(stmr_combiner_count_status_fields)},
    {"COMBINER_COUNT_STATUS1",  STMR_COMBINER_COUNT_STATUS1,    stmr_combiner_count_status_fields,  ARRAY_SIZE(stmr_combiner_count_status_fields)},
    {"COMBINER_COUNT_STATUS2",  STMR_COMBINER_COUNT_STATUS2,    stmr_combiner_count_status_fields,  ARRAY_SIZE(stmr_combiner_count_status_fields)},
    {"COMBINER_COUNT_STATUS3",  STMR_COMBINER_COUNT_STATUS3,    stmr_combiner_count_status_fields,  ARRAY_SIZE(stmr_combiner_count_status_fields)},
    {"PROG_INT0_STATUS",        STMR_PROG_INT0_STATUS,          stmr_prog_int0_status_fields,       ARRAY_SIZE(stmr_prog_int0_status_fields)},
    {"PROG_INT1_STATUS",        STMR_PROG_INT1_STATUS,          stmr_prog_int1_status_fields,       ARRAY_SIZE(stmr_prog_int1_status_fields)},
    {"PROG_INT2_STATUS",        STMR_PROG_INT2_STATUS,          stmr_prog_int2_status_fields,       ARRAY_SIZE(stmr_prog_int2_status_fields)},
    {"PROG_INT0_CMD",           STMR_PROG_INT0_CMD,             stmr_prog_int0_cmd_fields,          ARRAY_SIZE(stmr_prog_int0_cmd_fields)},
    {"PROG_INT1_CMD",           STMR_PROG_INT1_CMD,             stmr_prog_int1_cmd_fields,          ARRAY_SIZE(stmr_prog_int1_cmd_fields)},
    {"PROG_INT2_CMD",           STMR_PROG_INT2_CMD,             stmr_prog_int2_cmd_fields,          ARRAY_SIZE(stmr_prog_int2_cmd_fields)},
    {"PROG_INT0_CTL",           STMR_PROG_INT0_CTL,             stmr_prog_int0_ctl_fields,          ARRAY_SIZE(stmr_prog_int0_ctl_fields)},
    {"PROG_INT1_CTL",           STMR_PROG_INT1_CTL,             stmr_prog_int1_ctl_fields,          ARRAY_SIZE(stmr_prog_int1_ctl_fields)},
    {"PROG_INT2_CTL",           STMR_PROG_INT2_CTL,             stmr_prog_int2_ctl_fields,          ARRAY_SIZE(stmr_prog_int2_ctl_fields)},
    {"PROG_INT0_EVENT0",        STMR_PROG_INT0_EVENT0,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT1",        STMR_PROG_INT0_EVENT1,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT2",        STMR_PROG_INT0_EVENT2,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT3",        STMR_PROG_INT0_EVENT3,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT4",        STMR_PROG_INT0_EVENT4,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT5",        STMR_PROG_INT0_EVENT5,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT6",        STMR_PROG_INT0_EVENT6,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT7",        STMR_PROG_INT0_EVENT7,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT8",        STMR_PROG_INT0_EVENT8,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT9",        STMR_PROG_INT0_EVENT9,          stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT10",       STMR_PROG_INT0_EVENT10,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT11",       STMR_PROG_INT0_EVENT11,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT12",       STMR_PROG_INT0_EVENT12,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT13",       STMR_PROG_INT0_EVENT13,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT14",       STMR_PROG_INT0_EVENT14,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT0_EVENT15",       STMR_PROG_INT0_EVENT15,         stmr_prog_int0_event_fields,        ARRAY_SIZE(stmr_prog_int0_event_fields)},
    {"PROG_INT1_EVENT0",        STMR_PROG_INT1_EVENT0,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT1",        STMR_PROG_INT1_EVENT1,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT2",        STMR_PROG_INT1_EVENT2,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT3",        STMR_PROG_INT1_EVENT3,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT4",        STMR_PROG_INT1_EVENT4,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT5",        STMR_PROG_INT1_EVENT5,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT6",        STMR_PROG_INT1_EVENT6,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT1_EVENT7",        STMR_PROG_INT1_EVENT7,          stmr_prog_int1_event_fields,        ARRAY_SIZE(stmr_prog_int1_event_fields)},
    {"PROG_INT2_EVENT0",        STMR_PROG_INT2_EVENT0,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT1",        STMR_PROG_INT2_EVENT1,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT2",        STMR_PROG_INT2_EVENT2,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT3",        STMR_PROG_INT2_EVENT3,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT4",        STMR_PROG_INT2_EVENT4,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT5",        STMR_PROG_INT2_EVENT5,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT6",        STMR_PROG_INT2_EVENT6,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"PROG_INT2_EVENT7",        STMR_PROG_INT2_EVENT7,          stmr_prog_int2_event_fields,        ARRAY_SIZE(stmr_prog_int2_event_fields)},
    {"GSM_COUNT",               STMR_GSM_COUNT,                 stmr_gsm_count_fields,              ARRAY_SIZE(stmr_gsm_count_fields)},
    {"CLK_ENA",                 STMR_CLK_ENA,                   stmr_clk_ena_fields,                ARRAY_SIZE(stmr_clk_ena_fields)},
};

const DebugRegs qcom_stmr_debug_regs = {
    .regs = stmr_regs,
    .count = ARRAY_SIZE(stmr_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
