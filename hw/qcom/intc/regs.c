#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField intc_unk40_fields[] = {
    {"UNK0",    INTC_UNK40_UNK0,    INTC_UNK40_UNK0_SHIFT,  NULL,   0},
};

static const DebugRegValue intc_intc_irq_vec_index_rd_index_values[] = {
    {"NONE",    INTC_IRQ_VEC_INDEX_RD_INDEX_NONE},
};

static const DebugRegField intc_irq_vec_index_rd_fields[] = {
    {"INDEX",   INTC_IRQ_VEC_INDEX_RD_INDEX,    INTC_IRQ_VEC_INDEX_RD_INDEX_SHIFT,  intc_intc_irq_vec_index_rd_index_values,    ARRAY_SIZE(intc_intc_irq_vec_index_rd_index_values)},
};

static const DebugRegValue intc_intc_irq_vec_index_pend_rd_index_values[] = {
    {"NONE",    INTC_IRQ_VEC_INDEX_PEND_RD_INDEX_NONE},
};

static const DebugRegField intc_irq_vec_index_pend_rd_fields[] = {
    {"INDEX",   INTC_IRQ_VEC_INDEX_PEND_RD_INDEX,   INTC_IRQ_VEC_INDEX_PEND_RD_INDEX_SHIFT, intc_intc_irq_vec_index_pend_rd_index_values,   ARRAY_SIZE(intc_intc_irq_vec_index_pend_rd_index_values)},
};

static const DebugRegField intc_event_status_fields[] = {
    {"DECIPHER_DONE",   INTC_EVENT_STATUS_DECIPHER_DONE,    INTC_EVENT_STATUS_DECIPHER_DONE_SHIFT,  NULL,   0},
};

static const DebugRegField intc_event_clear_fields[] = {
    {"DECIPHER_DONE",   INTC_EVENT_CLEAR_DECIPHER_DONE, INTC_EVENT_CLEAR_DECIPHER_DONE_SHIFT,   NULL,   0},
};

static const DebugRegField intc_irq_priority_fields[] = {
    {"PRIORITY",    INTC_IRQ_PRIORITY_PRIORITY, INTC_IRQ_PRIORITY_PRIORITY_SHIFT,   NULL,   0},
};

static const DebugReg intc_regs[] = {
    {"IRQ_STATUS_0",            INTC_IRQ_STATUS_0,          NULL,                               0},
    {"IRQ_STATUS_1",            INTC_IRQ_STATUS_1,          NULL,                               0},
    {"IRQ_CLEAR_0",             INTC_IRQ_CLEAR_0,           NULL,                               0},
    {"IRQ_CLEAR_1",             INTC_IRQ_CLEAR_1,           NULL,                               0},
    {"IRQ_MASK_0",              INTC_IRQ_MASK_0,            NULL,                               0},
    {"IRQ_MASK_1",              INTC_IRQ_MASK_1,            NULL,                               0},
    {"FIQ_CLEAR_0",             INTC_FIQ_CLEAR_0,           NULL,                               0},
    {"FIQ_CLEAR_1",             INTC_FIQ_CLEAR_1,           NULL,                               0},
    {"FIQ_MASK_0",              INTC_FIQ_MASK_0,            NULL,                               0},
    {"FIQ_MASK_1",              INTC_FIQ_MASK_1,            NULL,                               0},
    {"UNK40",                   INTC_UNK40,                 intc_unk40_fields,                  ARRAY_SIZE(intc_unk40_fields)},
    {"UNK44",                   INTC_UNK44,                 NULL,                               0},
    {"UNK48",                   INTC_UNK48,                 NULL,                               0},
    {"UNK4C",                   INTC_UNK4C,                 NULL,                               0},
    {"IRQ_VEC_INDEX_RD",        INTC_IRQ_VEC_INDEX_RD,      intc_irq_vec_index_rd_fields,       ARRAY_SIZE(intc_irq_vec_index_rd_fields)},
    {"IRQ_VEC_INDEX_PEND_RD",   INTC_IRQ_VEC_INDEX_PEND_RD, intc_irq_vec_index_pend_rd_fields,  ARRAY_SIZE(intc_irq_vec_index_pend_rd_fields)},
    {"EVENT_STATUS",            INTC_EVENT_STATUS,          intc_event_status_fields,           ARRAY_SIZE(intc_event_status_fields)},
    {"EVENT_CLEAR",             INTC_EVENT_CLEAR,           intc_event_clear_fields,            ARRAY_SIZE(intc_event_clear_fields)},
    {"IRQ_PRIORITY0",           INTC_IRQ_PRIORITY0,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY1",           INTC_IRQ_PRIORITY1,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY2",           INTC_IRQ_PRIORITY2,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY3",           INTC_IRQ_PRIORITY3,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY4",           INTC_IRQ_PRIORITY4,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY5",           INTC_IRQ_PRIORITY5,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY6",           INTC_IRQ_PRIORITY6,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY7",           INTC_IRQ_PRIORITY7,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY8",           INTC_IRQ_PRIORITY8,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY9",           INTC_IRQ_PRIORITY9,         intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY10",          INTC_IRQ_PRIORITY10,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY11",          INTC_IRQ_PRIORITY11,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY12",          INTC_IRQ_PRIORITY12,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY13",          INTC_IRQ_PRIORITY13,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY14",          INTC_IRQ_PRIORITY14,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY15",          INTC_IRQ_PRIORITY15,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY16",          INTC_IRQ_PRIORITY16,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY17",          INTC_IRQ_PRIORITY17,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY18",          INTC_IRQ_PRIORITY18,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY19",          INTC_IRQ_PRIORITY19,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY20",          INTC_IRQ_PRIORITY20,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY21",          INTC_IRQ_PRIORITY21,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY22",          INTC_IRQ_PRIORITY22,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY23",          INTC_IRQ_PRIORITY23,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY24",          INTC_IRQ_PRIORITY24,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY25",          INTC_IRQ_PRIORITY25,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY26",          INTC_IRQ_PRIORITY26,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY27",          INTC_IRQ_PRIORITY27,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY28",          INTC_IRQ_PRIORITY28,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY29",          INTC_IRQ_PRIORITY29,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY30",          INTC_IRQ_PRIORITY30,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY31",          INTC_IRQ_PRIORITY31,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY32",          INTC_IRQ_PRIORITY32,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY33",          INTC_IRQ_PRIORITY33,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY34",          INTC_IRQ_PRIORITY34,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY35",          INTC_IRQ_PRIORITY35,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY36",          INTC_IRQ_PRIORITY36,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY37",          INTC_IRQ_PRIORITY37,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY38",          INTC_IRQ_PRIORITY38,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY39",          INTC_IRQ_PRIORITY39,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
    {"IRQ_PRIORITY40",          INTC_IRQ_PRIORITY40,        intc_irq_priority_fields,           ARRAY_SIZE(intc_irq_priority_fields)},
};

const DebugRegs qcom_intc_debug_regs = {
    .regs = intc_regs,
    .count = ARRAY_SIZE(intc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
