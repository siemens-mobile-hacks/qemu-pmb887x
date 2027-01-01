#include "qemu/osdep.h"
#include "cfg_regs.h"

static const DebugRegField w218x_cfg_ind_addr_a_0_fields[] = {
    { "IND_ADDR_A", W218X_CFG_IND_ADDR_A_0_IND_ADDR_A,  W218X_CFG_IND_ADDR_A_0_IND_ADDR_A_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_addr_a_1_fields[] = {
    { "IND_ADDR_A", W218X_CFG_IND_ADDR_A_1_IND_ADDR_A,  W218X_CFG_IND_ADDR_A_1_IND_ADDR_A_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_addr_a_2_fields[] = {
    { "IND_ADDR_A", W218X_CFG_IND_ADDR_A_2_IND_ADDR_A,  W218X_CFG_IND_ADDR_A_2_IND_ADDR_A_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_data_a_0_fields[] = {
    { "IND_DATA_A", W218X_CFG_IND_DATA_A_0_IND_DATA_A,  W218X_CFG_IND_DATA_A_0_IND_DATA_A_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_reg_base_fields[] = {
    { "REG_BASE",   W218X_CFG_REG_BASE_REG_BASE,    W218X_CFG_REG_BASE_REG_BASE_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cfg_intf_cntl_fields[] = {
    { "AD_INC_A",           W218X_CFG_INTF_CNTL_AD_INC_A,           W218X_CFG_INTF_CNTL_AD_INC_A_SHIFT,             NULL,   0 },
    { "RING_BUF_A",         W218X_CFG_INTF_CNTL_RING_BUF_A,         W218X_CFG_INTF_CNTL_RING_BUF_A_SHIFT,           NULL,   0 },
    { "RD_FETCH_TRIGGER_A", W218X_CFG_INTF_CNTL_RD_FETCH_TRIGGER_A, W218X_CFG_INTF_CNTL_RD_FETCH_TRIGGER_A_SHIFT,   NULL,   0 },
    { "RD_DATA_RDY_A",      W218X_CFG_INTF_CNTL_RD_DATA_RDY_A,      W218X_CFG_INTF_CNTL_RD_DATA_RDY_A_SHIFT,        NULL,   0 },
    { "AD_INC_B",           W218X_CFG_INTF_CNTL_AD_INC_B,           W218X_CFG_INTF_CNTL_AD_INC_B_SHIFT,             NULL,   0 },
    { "RING_BUF_B",         W218X_CFG_INTF_CNTL_RING_BUF_B,         W218X_CFG_INTF_CNTL_RING_BUF_B_SHIFT,           NULL,   0 },
    { "RD_FETCH_TRIGGER_B", W218X_CFG_INTF_CNTL_RD_FETCH_TRIGGER_B, W218X_CFG_INTF_CNTL_RD_FETCH_TRIGGER_B_SHIFT,   NULL,   0 },
    { "RD_DATA_RDY_B",      W218X_CFG_INTF_CNTL_RD_DATA_RDY_B,      W218X_CFG_INTF_CNTL_RD_DATA_RDY_B_SHIFT,        NULL,   0 },
};

static const DebugRegValue w218x_cfg_status_fields_system_pwm_mode_values[] = {
    { "FAST",       W218X_CFG_STATUS_SYSTEM_PWM_MODE_FAST },
    { "NORMAL",     W218X_CFG_STATUS_SYSTEM_PWM_MODE_NORMAL },
    { "TURBO",      W218X_CFG_STATUS_SYSTEM_PWM_MODE_TURBO },
    { "SUSPEND",    W218X_CFG_STATUS_SYSTEM_PWM_MODE_SUSPEND },
};

static const DebugRegField w218x_cfg_status_fields[] = {
    { "WR_FIFO_AVAILABLE_SPACE",    W218X_CFG_STATUS_WR_FIFO_AVAILABLE_SPACE,   W218X_CFG_STATUS_WR_FIFO_AVAILABLE_SPACE_SHIFT, NULL,                                           0 },
    { "FBUF_WR_PIPE_EMP",           W218X_CFG_STATUS_FBUF_WR_PIPE_EMP,          W218X_CFG_STATUS_FBUF_WR_PIPE_EMP_SHIFT,        NULL,                                           0 },
    { "SOFT_RESET",                 W218X_CFG_STATUS_SOFT_RESET,                W218X_CFG_STATUS_SOFT_RESET_SHIFT,              NULL,                                           0 },
    { "SYSTEM_PWM_MODE",            W218X_CFG_STATUS_SYSTEM_PWM_MODE,           W218X_CFG_STATUS_SYSTEM_PWM_MODE_SHIFT,         w218x_cfg_status_fields_system_pwm_mode_values, ARRAY_SIZE(w218x_cfg_status_fields_system_pwm_mode_values) },
    { "MEM_ACCESS_DIS",             W218X_CFG_STATUS_MEM_ACCESS_DIS,            W218X_CFG_STATUS_MEM_ACCESS_DIS_SHIFT,          NULL,                                           0 },
    { "EN_PRE_FETCH",               W218X_CFG_STATUS_EN_PRE_FETCH,              W218X_CFG_STATUS_EN_PRE_FETCH_SHIFT,            NULL,                                           0 },
};

static const DebugRegField w218x_cfg_cpu_defaults_fields[] = {
    { "UNPACK_RD_DATA",         W218X_CFG_CPU_DEFAULTS_UNPACK_RD_DATA,          W218X_CFG_CPU_DEFAULTS_UNPACK_RD_DATA_SHIFT,            NULL,   0 },
    { "ACCESS_IND_ADDR_A",      W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_A,       W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_A_SHIFT,         NULL,   0 },
    { "ACCESS_IND_ADDR_B",      W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_B,       W218X_CFG_CPU_DEFAULTS_ACCESS_IND_ADDR_B_SHIFT,         NULL,   0 },
    { "ACCESS_SCRATCH_REG",     W218X_CFG_CPU_DEFAULTS_ACCESS_SCRATCH_REG,      W218X_CFG_CPU_DEFAULTS_ACCESS_SCRATCH_REG_SHIFT,        NULL,   0 },
    { "PACK_WR_DATA",           W218X_CFG_CPU_DEFAULTS_PACK_WR_DATA,            W218X_CFG_CPU_DEFAULTS_PACK_WR_DATA_SHIFT,              NULL,   0 },
    { "TRANSITION_SIZE",        W218X_CFG_CPU_DEFAULTS_TRANSITION_SIZE,         W218X_CFG_CPU_DEFAULTS_TRANSITION_SIZE_SHIFT,           NULL,   0 },
    { "UPDATE_RECTANGLE_PARAM", W218X_CFG_CPU_DEFAULTS_UPDATE_RECTANGLE_PARAM,  W218X_CFG_CPU_DEFAULTS_UPDATE_RECTANGLE_PARAM_SHIFT,    NULL,   0 },
    { "RD_FETCH_SCRATCH",       W218X_CFG_CPU_DEFAULTS_RD_FETCH_SCRATCH,        W218X_CFG_CPU_DEFAULTS_RD_FETCH_SCRATCH_SHIFT,          NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_addr_b_0_fields[] = {
    { "IND_ADDR_B", W218X_CFG_IND_ADDR_B_0_IND_ADDR_B,  W218X_CFG_IND_ADDR_B_0_IND_ADDR_B_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_addr_b_1_fields[] = {
    { "IND_ADDR_B", W218X_CFG_IND_ADDR_B_1_IND_ADDR_B,  W218X_CFG_IND_ADDR_B_1_IND_ADDR_B_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_addr_b_2_fields[] = {
    { "IND_ADDR_B", W218X_CFG_IND_ADDR_B_2_IND_ADDR_B,  W218X_CFG_IND_ADDR_B_2_IND_ADDR_B_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_ind_data_b_0_fields[] = {
    { "IND_DATA_B", W218X_CFG_IND_DATA_B_0_IND_DATA_B,  W218X_CFG_IND_DATA_B_0_IND_DATA_B_SHIFT,    NULL,   0 },
};

static const DebugRegField w218x_cfg_pm4_rptr_fields[] = {
    { "PM4_RPTR",   W218X_CFG_PM4_RPTR_PM4_RPTR,    W218X_CFG_PM4_RPTR_PM4_RPTR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cfg_bus_cntl_fields[] = {
    { "DIS_WAITB",                  W218X_CFG_BUS_CNTL_DIS_WAITB,                   W218X_CFG_BUS_CNTL_DIS_WAITB_SHIFT,                 NULL,   0 },
    { "SEL_BE",                     W218X_CFG_BUS_CNTL_SEL_BE,                      W218X_CFG_BUS_CNTL_SEL_BE_SHIFT,                    NULL,   0 },
    { "UPDATE_RECTANGLE_PARAM_W",   W218X_CFG_BUS_CNTL_UPDATE_RECTANGLE_PARAM_W,    W218X_CFG_BUS_CNTL_UPDATE_RECTANGLE_PARAM_W_SHIFT,  NULL,   0 },
    { "RECTANGLE_ACCESS",           W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS,            W218X_CFG_BUS_CNTL_RECTANGLE_ACCESS_SHIFT,          NULL,   0 },
    { "EN_SUSTAIN_DWORD_ADDR_A",    W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_A,     W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_A_SHIFT,   NULL,   0 },
    { "EN_SUSTAIN_DWORD_ADDR_B",    W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_B,     W218X_CFG_BUS_CNTL_EN_SUSTAIN_DWORD_ADDR_B_SHIFT,   NULL,   0 },
    { "EN_4BIT_ADDR",               W218X_CFG_BUS_CNTL_EN_4BIT_ADDR,                W218X_CFG_BUS_CNTL_EN_4BIT_ADDR_SHIFT,              NULL,   0 },
    { "PACK_QSPI",                  W218X_CFG_BUS_CNTL_PACK_QSPI,                   W218X_CFG_BUS_CNTL_PACK_QSPI_SHIFT,                 NULL,   0 },
};

static const DebugRegField w218x_cfg_pm4_wrptr_0_fields[] = {
    { "PM4_WRPTR",  W218X_CFG_PM4_WRPTR_0_PM4_WRPTR,    W218X_CFG_PM4_WRPTR_0_PM4_WRPTR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cfg_pm4_wrptr_1_fields[] = {
    { "PM4_WRPTR",  W218X_CFG_PM4_WRPTR_1_PM4_WRPTR,    W218X_CFG_PM4_WRPTR_1_PM4_WRPTR_SHIFT,  NULL,   0 },
};

static const DebugRegField w218x_cfg_scratch_fields[] = {
    { "SCRATCH",    W218X_CFG_SCRATCH_SCRATCH,  W218X_CFG_SCRATCH_SCRATCH_SHIFT,    NULL,   0 },
};

static const DebugReg w218x_cfg_regs[] = {
    { "IND_ADDR_A_0",   W218X_CFG_IND_ADDR_A_0, w218x_cfg_ind_addr_a_0_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_a_0_fields) },
    { "IND_ADDR_A_1",   W218X_CFG_IND_ADDR_A_1, w218x_cfg_ind_addr_a_1_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_a_1_fields) },
    { "IND_ADDR_A_2",   W218X_CFG_IND_ADDR_A_2, w218x_cfg_ind_addr_a_2_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_a_2_fields) },
    { "IND_DATA_A_0",   W218X_CFG_IND_DATA_A_0, w218x_cfg_ind_data_a_0_fields,  ARRAY_SIZE(w218x_cfg_ind_data_a_0_fields) },
    { "REG_BASE",       W218X_CFG_REG_BASE,     w218x_cfg_reg_base_fields,      ARRAY_SIZE(w218x_cfg_reg_base_fields) },
    { "INTF_CNTL",      W218X_CFG_INTF_CNTL,    w218x_cfg_intf_cntl_fields,     ARRAY_SIZE(w218x_cfg_intf_cntl_fields) },
    { "STATUS",         W218X_CFG_STATUS,       w218x_cfg_status_fields,        ARRAY_SIZE(w218x_cfg_status_fields) },
    { "CPU_DEFAULTS",   W218X_CFG_CPU_DEFAULTS, w218x_cfg_cpu_defaults_fields,  ARRAY_SIZE(w218x_cfg_cpu_defaults_fields) },
    { "IND_ADDR_B_0",   W218X_CFG_IND_ADDR_B_0, w218x_cfg_ind_addr_b_0_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_b_0_fields) },
    { "IND_ADDR_B_1",   W218X_CFG_IND_ADDR_B_1, w218x_cfg_ind_addr_b_1_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_b_1_fields) },
    { "IND_ADDR_B_2",   W218X_CFG_IND_ADDR_B_2, w218x_cfg_ind_addr_b_2_fields,  ARRAY_SIZE(w218x_cfg_ind_addr_b_2_fields) },
    { "IND_DATA_B_0",   W218X_CFG_IND_DATA_B_0, w218x_cfg_ind_data_b_0_fields,  ARRAY_SIZE(w218x_cfg_ind_data_b_0_fields) },
    { "PM4_RPTR",       W218X_CFG_PM4_RPTR,     w218x_cfg_pm4_rptr_fields,      ARRAY_SIZE(w218x_cfg_pm4_rptr_fields) },
    { "BUS_CNTL",       W218X_CFG_BUS_CNTL,     w218x_cfg_bus_cntl_fields,      ARRAY_SIZE(w218x_cfg_bus_cntl_fields) },
    { "PM4_WRPTR_0",    W218X_CFG_PM4_WRPTR_0,  w218x_cfg_pm4_wrptr_0_fields,   ARRAY_SIZE(w218x_cfg_pm4_wrptr_0_fields) },
    { "PM4_WRPTR_1",    W218X_CFG_PM4_WRPTR_1,  w218x_cfg_pm4_wrptr_1_fields,   ARRAY_SIZE(w218x_cfg_pm4_wrptr_1_fields) },
    { "SCRATCH",        W218X_CFG_SCRATCH,      w218x_cfg_scratch_fields,       ARRAY_SIZE(w218x_cfg_scratch_fields) },
};

const DebugRegs w218x_cfg_debug_regs = {
    .regs = w218x_cfg_regs,
    .count = ARRAY_SIZE(w218x_cfg_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
