#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ih_sir_irq_code_fields[] = {
    {"IRQ_NUM", IH_SIR_IRQ_CODE_IRQ_NUM,    IH_SIR_IRQ_CODE_IRQ_NUM_SHIFT,  NULL,   0},
};

static const DebugRegField ih_sir_fiq_code_fields[] = {
    {"FIQ_NUM", IH_SIR_FIQ_CODE_FIQ_NUM,    IH_SIR_FIQ_CODE_FIQ_NUM_SHIFT,  NULL,   0},
};

static const DebugRegField ih_control_reg_fields[] = {
    {"NEW_IRQ_AGR", IH_CONTROL_REG_NEW_IRQ_AGR, IH_CONTROL_REG_NEW_IRQ_AGR_SHIFT,   NULL,   0},
    {"NEW_FIQ_AGR", IH_CONTROL_REG_NEW_FIQ_AGR, IH_CONTROL_REG_NEW_FIQ_AGR_SHIFT,   NULL,   0},
};

static const DebugRegValue ih_ih_ilr_fiq_values[] = {
    {"IRQ", IH_ILR_FIQ_IRQ},
    {"FIQ", IH_ILR_FIQ_FIQ},
};

static const DebugRegValue ih_ih_ilr_sens_edge_values[] = {
    {"FALLING_EDGE",    IH_ILR_SENS_EDGE_FALLING_EDGE},
    {"LOW_LEVEL",       IH_ILR_SENS_EDGE_LOW_LEVEL},
};

static const DebugRegField ih_ilr_fields[] = {
    {"FIQ",         IH_ILR_FIQ,         IH_ILR_FIQ_SHIFT,       ih_ih_ilr_fiq_values,       ARRAY_SIZE(ih_ih_ilr_fiq_values)},
    {"SENS_EDGE",   IH_ILR_SENS_EDGE,   IH_ILR_SENS_EDGE_SHIFT, ih_ih_ilr_sens_edge_values, ARRAY_SIZE(ih_ih_ilr_sens_edge_values)},
    {"PRIORITY",    IH_ILR_PRIORITY,    IH_ILR_PRIORITY_SHIFT,  NULL,                       0},
};

static const DebugReg ih_regs[] = {
    {"ITR",             IH_ITR,             NULL,                   0},
    {"MIR",             IH_MIR,             NULL,                   0},
    {"SIR_IRQ_CODE",    IH_SIR_IRQ_CODE,    ih_sir_irq_code_fields, ARRAY_SIZE(ih_sir_irq_code_fields)},
    {"SIR_FIQ_CODE",    IH_SIR_FIQ_CODE,    ih_sir_fiq_code_fields, ARRAY_SIZE(ih_sir_fiq_code_fields)},
    {"CONTROL_REG",     IH_CONTROL_REG,     ih_control_reg_fields,  ARRAY_SIZE(ih_control_reg_fields)},
    {"ILR0",            IH_ILR0,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR1",            IH_ILR1,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR2",            IH_ILR2,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR3",            IH_ILR3,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR4",            IH_ILR4,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR5",            IH_ILR5,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR6",            IH_ILR6,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR7",            IH_ILR7,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR8",            IH_ILR8,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR9",            IH_ILR9,            ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR10",           IH_ILR10,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR11",           IH_ILR11,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR12",           IH_ILR12,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR13",           IH_ILR13,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR14",           IH_ILR14,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR15",           IH_ILR15,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR16",           IH_ILR16,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR17",           IH_ILR17,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR18",           IH_ILR18,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR19",           IH_ILR19,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR20",           IH_ILR20,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR21",           IH_ILR21,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR22",           IH_ILR22,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR23",           IH_ILR23,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR24",           IH_ILR24,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR25",           IH_ILR25,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR26",           IH_ILR26,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR27",           IH_ILR27,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR28",           IH_ILR28,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR29",           IH_ILR29,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR30",           IH_ILR30,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ILR31",           IH_ILR31,           ih_ilr_fields,          ARRAY_SIZE(ih_ilr_fields)},
    {"ISR",             IH_ISR,             NULL,                   0},
};

const DebugRegs ti_ih_debug_regs = {
    .regs = ih_regs,
    .count = ARRAY_SIZE(ih_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
