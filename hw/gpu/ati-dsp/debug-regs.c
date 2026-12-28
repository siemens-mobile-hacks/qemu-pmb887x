#include "qemu/osdep.h"
#include "debug-regs.h"

static const DebugRegField debug_unk00_fields[] = {
    {"UNK0",        DEBUG_UNK00_UNK0,       DEBUG_UNK00_UNK0_SHIFT,         NULL,   0},
    {"LOAD_WAIT",   DEBUG_UNK00_LOAD_WAIT,  DEBUG_UNK00_LOAD_WAIT_SHIFT,    NULL,   0},
    {"UNK3",        DEBUG_UNK00_UNK3,       DEBUG_UNK00_UNK3_SHIFT,         NULL,   0},
    {"DEST",        DEBUG_UNK00_DEST,       DEBUG_UNK00_DEST_SHIFT,         NULL,   0},
    {"UNK10",       DEBUG_UNK00_UNK10,      DEBUG_UNK00_UNK10_SHIFT,        NULL,   0},
};

static const DebugRegField debug_trace_data_fields[] = {
    {"DATA",    DEBUG_TRACE_DATA_DATA,  DEBUG_TRACE_DATA_DATA_SHIFT,    NULL,   0},
};

static const DebugRegField debug_pc_fetch_fields[] = {
    {"PC",  DEBUG_PC_FETCH_PC,  DEBUG_PC_FETCH_PC_SHIFT,    NULL,   0},
};

static const DebugRegValue debug_debug_unk20_state_values[] = {
    {"WAIT",    DEBUG_UNK20_STATE_WAIT},
    {"RUN",     DEBUG_UNK20_STATE_RUN},
};

static const DebugRegField debug_unk20_fields[] = {
    {"INST",    DEBUG_UNK20_INST,   DEBUG_UNK20_INST_SHIFT,     NULL,                           0},
    {"STATE",   DEBUG_UNK20_STATE,  DEBUG_UNK20_STATE_SHIFT,    debug_debug_unk20_state_values, ARRAY_SIZE(debug_debug_unk20_state_values)},
    {"UNK26",   DEBUG_UNK20_UNK26,  DEBUG_UNK20_UNK26_SHIFT,    NULL,                           0},
};

static const DebugRegField debug_pc_execute_fields[] = {
    {"PC",  DEBUG_PC_EXECUTE_PC,    DEBUG_PC_EXECUTE_PC_SHIFT,  NULL,   0},
};

static const DebugRegField debug_fetch_addr_fields[] = {
    {"ADDR",        DEBUG_FETCH_ADDR_ADDR,      DEBUG_FETCH_ADDR_ADDR_SHIFT,        NULL,   0},
    {"IS_WRITE",    DEBUG_FETCH_ADDR_IS_WRITE,  DEBUG_FETCH_ADDR_IS_WRITE_SHIFT,    NULL,   0},
    {"UNK25",       DEBUG_FETCH_ADDR_UNK25,     DEBUG_FETCH_ADDR_UNK25_SHIFT,       NULL,   0},
};

static const DebugRegField debug_unk34_fields[] = {
    {"UNK0",        DEBUG_UNK34_UNK0,       DEBUG_UNK34_UNK0_SHIFT,         NULL,   0},
    {"UNK2",        DEBUG_UNK34_UNK2,       DEBUG_UNK34_UNK2_SHIFT,         NULL,   0},
    {"READ_COUNT",  DEBUG_UNK34_READ_COUNT, DEBUG_UNK34_READ_COUNT_SHIFT,   NULL,   0},
    {"UNK11",       DEBUG_UNK34_UNK11,      DEBUG_UNK34_UNK11_SHIFT,        NULL,   0},
    {"UNK12",       DEBUG_UNK34_UNK12,      DEBUG_UNK34_UNK12_SHIFT,        NULL,   0},
    {"UNK15",       DEBUG_UNK34_UNK15,      DEBUG_UNK34_UNK15_SHIFT,        NULL,   0},
};

static const DebugRegField debug_bus_addr_fields[] = {
    {"ADDR",    DEBUG_BUS_ADDR_ADDR,    DEBUG_BUS_ADDR_ADDR_SHIFT,  NULL,   0},
};

static const DebugRegField debug_unk3c_fields[] = {
    {"UNK0",    DEBUG_UNK3C_UNK0,   DEBUG_UNK3C_UNK0_SHIFT, NULL,   0},
};

static const DebugReg debug_regs[] = {
    {"UNK00",       DEBUG_UNK00,        debug_unk00_fields,         ARRAY_SIZE(debug_unk00_fields)},
    {"TRACE_DATA",  DEBUG_TRACE_DATA,   debug_trace_data_fields,    ARRAY_SIZE(debug_trace_data_fields)},
    {"PC_FETCH",    DEBUG_PC_FETCH,     debug_pc_fetch_fields,      ARRAY_SIZE(debug_pc_fetch_fields)},
    {"UNK20",       DEBUG_UNK20,        debug_unk20_fields,         ARRAY_SIZE(debug_unk20_fields)},
    {"PC_EXECUTE",  DEBUG_PC_EXECUTE,   debug_pc_execute_fields,    ARRAY_SIZE(debug_pc_execute_fields)},
    {"FETCH_ADDR",  DEBUG_FETCH_ADDR,   debug_fetch_addr_fields,    ARRAY_SIZE(debug_fetch_addr_fields)},
    {"UNK34",       DEBUG_UNK34,        debug_unk34_fields,         ARRAY_SIZE(debug_unk34_fields)},
    {"BUS_ADDR",    DEBUG_BUS_ADDR,     debug_bus_addr_fields,      ARRAY_SIZE(debug_bus_addr_fields)},
    {"UNK3C",       DEBUG_UNK3C,        debug_unk3c_fields,         ARRAY_SIZE(debug_unk3c_fields)},
};

const DebugRegs ati_dsp_debug_debug_regs = {
    .regs = debug_regs,
    .count = ARRAY_SIZE(debug_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
