#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_arm_periph_lock_values[] = {
    {"NO_LOCK", UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_NO_LOCK},
    {"LOCK",    UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_LOCK},
};

static const DebugRegValue uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_dsp_periph_lock_values[] = {
    {"NO_LOCK", UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_NO_LOCK},
    {"LOCK",    UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_LOCK},
};

static const DebugRegField uart_tipb_switch_rhsw_arm_cnf_fields[] = {
    {"ARM_PERIPH_LOCK", UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK,  UART_TIPB_SWITCH_RHSW_ARM_CNF_ARM_PERIPH_LOCK_SHIFT,    uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_arm_periph_lock_values,  ARRAY_SIZE(uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_arm_periph_lock_values)},
    {"DSP_PERIPH_LOCK", UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK,  UART_TIPB_SWITCH_RHSW_ARM_CNF_DSP_PERIPH_LOCK_SHIFT,    uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_dsp_periph_lock_values,  ARRAY_SIZE(uart_tipb_switch_uart_tipb_switch_rhsw_arm_cnf_dsp_periph_lock_values)},
};

static const DebugRegValue uart_tipb_switch_uart_tipb_switch_rhsw_arm_sta_rhsw_err_nirq_values[] = {
    {"CLEAR",   UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_CLEAR},
    {"NORMAL",  UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_NORMAL},
};

static const DebugRegField uart_tipb_switch_rhsw_arm_sta_fields[] = {
    {"RHSW_ERR_NIRQ",       UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ,        UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ERR_NIRQ_SHIFT,      uart_tipb_switch_uart_tipb_switch_rhsw_arm_sta_rhsw_err_nirq_values,    ARRAY_SIZE(uart_tipb_switch_uart_tipb_switch_rhsw_arm_sta_rhsw_err_nirq_values)},
    {"RHSW_DMAREQ_ERR",     UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_DMAREQ_ERR,      UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_DMAREQ_ERR_SHIFT,    NULL,                                                                   0},
    {"RHSW_ITPEND_ERR",     UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ITPEND_ERR,      UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_ITPEND_ERR_SHIFT,    NULL,                                                                   0},
    {"RHSW_BOTH_LCK_ERR",   UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_BOTH_LCK_ERR,    UART_TIPB_SWITCH_RHSW_ARM_STA_RHSW_BOTH_LCK_ERR_SHIFT,  NULL,                                                                   0},
};

static const DebugReg uart_tipb_switch_regs[] = {
    {"RHSW_ARM_CNF0",   UART_TIPB_SWITCH_RHSW_ARM_CNF0, uart_tipb_switch_rhsw_arm_cnf_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_cnf_fields)},
    {"RHSW_ARM_CNF1",   UART_TIPB_SWITCH_RHSW_ARM_CNF1, uart_tipb_switch_rhsw_arm_cnf_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_cnf_fields)},
    {"RHSW_ARM_CNF2",   UART_TIPB_SWITCH_RHSW_ARM_CNF2, uart_tipb_switch_rhsw_arm_cnf_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_cnf_fields)},
    {"RHSW_ARM_STA0",   UART_TIPB_SWITCH_RHSW_ARM_STA0, uart_tipb_switch_rhsw_arm_sta_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_sta_fields)},
    {"RHSW_ARM_STA1",   UART_TIPB_SWITCH_RHSW_ARM_STA1, uart_tipb_switch_rhsw_arm_sta_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_sta_fields)},
    {"RHSW_ARM_STA2",   UART_TIPB_SWITCH_RHSW_ARM_STA2, uart_tipb_switch_rhsw_arm_sta_fields,   ARRAY_SIZE(uart_tipb_switch_rhsw_arm_sta_fields)},
};

const DebugRegs ti_uart_tipb_switch_debug_regs = {
    .regs = uart_tipb_switch_regs,
    .count = ARRAY_SIZE(uart_tipb_switch_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
