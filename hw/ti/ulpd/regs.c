#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ulpd_gauging_ctrl_reg_fields[] = {
    {"GAUGING_EN",              ULPD_GAUGING_CTRL_REG_GAUGING_EN,           ULPD_GAUGING_CTRL_REG_GAUGING_EN_SHIFT,             NULL,   0},
    {"SELECT_HI_FREQ_CLOCK",    ULPD_GAUGING_CTRL_REG_SELECT_HI_FREQ_CLOCK, ULPD_GAUGING_CTRL_REG_SELECT_HI_FREQ_CLOCK_SHIFT,   NULL,   0},
};

static const DebugRegField ulpd_it_status_reg_fields[] = {
    {"IT_GAUGING",          ULPD_IT_STATUS_REG_IT_GAUGING,          ULPD_IT_STATUS_REG_IT_GAUGING_SHIFT,        NULL,   0},
    {"OVERFLOW_HI_FREQ",    ULPD_IT_STATUS_REG_OVERFLOW_HI_FREQ,    ULPD_IT_STATUS_REG_OVERFLOW_HI_FREQ_SHIFT,  NULL,   0},
    {"OVERFLOW_32",         ULPD_IT_STATUS_REG_OVERFLOW_32,         ULPD_IT_STATUS_REG_OVERFLOW_32_SHIFT,       NULL,   0},
    {"IT_WAKEUP_USB",       ULPD_IT_STATUS_REG_IT_WAKEUP_USB,       ULPD_IT_STATUS_REG_IT_WAKEUP_USB_SHIFT,     NULL,   0},
};

static const DebugRegField ulpd_clock_ctrl_reg_fields[] = {
    {"MODEM_32K_EN",        ULPD_CLOCK_CTRL_REG_MODEM_32K_EN,       ULPD_CLOCK_CTRL_REG_MODEM_32K_EN_SHIFT,     NULL,   0},
    {"COM_MCLK_INV",        ULPD_CLOCK_CTRL_REG_COM_MCLK_INV,       ULPD_CLOCK_CTRL_REG_COM_MCLK_INV_SHIFT,     NULL,   0},
    {"SDW_MCLK_INV",        ULPD_CLOCK_CTRL_REG_SDW_MCLK_INV,       ULPD_CLOCK_CTRL_REG_SDW_MCLK_INV_SHIFT,     NULL,   0},
    {"USB_MCLK_EN",         ULPD_CLOCK_CTRL_REG_USB_MCLK_EN,        ULPD_CLOCK_CTRL_REG_USB_MCLK_EN_SHIFT,      NULL,   0},
    {"DIS_USB_PVCI_CLK",    ULPD_CLOCK_CTRL_REG_DIS_USB_PVCI_CLK,   ULPD_CLOCK_CTRL_REG_DIS_USB_PVCI_CLK_SHIFT, NULL,   0},
};

static const DebugRegField ulpd_soft_req_reg_fields[] = {
    {"SOFT_DPLL_REQ",   ULPD_SOFT_REQ_REG_SOFT_DPLL_REQ,    ULPD_SOFT_REQ_REG_SOFT_DPLL_REQ_SHIFT,  NULL,   0},
    {"SOFT_COM_REQ",    ULPD_SOFT_REQ_REG_SOFT_COM_REQ,     ULPD_SOFT_REQ_REG_SOFT_COM_REQ_SHIFT,   NULL,   0},
    {"SOFT_SDW_REQ",    ULPD_SOFT_REQ_REG_SOFT_SDW_REQ,     ULPD_SOFT_REQ_REG_SOFT_SDW_REQ_SHIFT,   NULL,   0},
    {"SOFT_USB_REQ",    ULPD_SOFT_REQ_REG_SOFT_USB_REQ,     ULPD_SOFT_REQ_REG_SOFT_USB_REQ_SHIFT,   NULL,   0},
    {"USB_REQ_EN",      ULPD_SOFT_REQ_REG_USB_REQ_EN,       ULPD_SOFT_REQ_REG_USB_REQ_EN_SHIFT,     NULL,   0},
};

static const DebugRegField ulpd_counter_32_fiq_reg_fields[] = {
    {"COUNTER_32_FIQ",  ULPD_COUNTER_32_FIQ_REG_COUNTER_32_FIQ, ULPD_COUNTER_32_FIQ_REG_COUNTER_32_FIQ_SHIFT,   NULL,   0},
};

static const DebugRegField ulpd_dpll_ctrl_reg_fields[] = {
    {"LOCK",        ULPD_DPLL_CTRL_REG_LOCK,        ULPD_DPLL_CTRL_REG_LOCK_SHIFT,          NULL,   0},
    {"BREAKLN",     ULPD_DPLL_CTRL_REG_BREAKLN,     ULPD_DPLL_CTRL_REG_BREAKLN_SHIFT,       NULL,   0},
    {"BYPASS_DIV",  ULPD_DPLL_CTRL_REG_BYPASS_DIV,  ULPD_DPLL_CTRL_REG_BYPASS_DIV_SHIFT,    NULL,   0},
    {"PLL_ENABLE",  ULPD_DPLL_CTRL_REG_PLL_ENABLE,  ULPD_DPLL_CTRL_REG_PLL_ENABLE_SHIFT,    NULL,   0},
    {"PLL_DIV",     ULPD_DPLL_CTRL_REG_PLL_DIV,     ULPD_DPLL_CTRL_REG_PLL_DIV_SHIFT,       NULL,   0},
    {"PLL_MULT",    ULPD_DPLL_CTRL_REG_PLL_MULT,    ULPD_DPLL_CTRL_REG_PLL_MULT_SHIFT,      NULL,   0},
    {"IOB",         ULPD_DPLL_CTRL_REG_IOB,         ULPD_DPLL_CTRL_REG_IOB_SHIFT,           NULL,   0},
};

static const DebugRegField ulpd_status_req_reg_fields[] = {
    {"CHIP_IDLE",           ULPD_STATUS_REQ_REG_CHIP_IDLE,          ULPD_STATUS_REQ_REG_CHIP_IDLE_SHIFT,            NULL,   0},
    {"WAKEUP_nREQ",         ULPD_STATUS_REQ_REG_WAKEUP_nREQ,        ULPD_STATUS_REQ_REG_WAKEUP_nREQ_SHIFT,          NULL,   0},
    {"PERIPH_nREQ",         ULPD_STATUS_REQ_REG_PERIPH_nREQ,        ULPD_STATUS_REQ_REG_PERIPH_nREQ_SHIFT,          NULL,   0},
    {"COM_MCLK_REQ",        ULPD_STATUS_REQ_REG_COM_MCLK_REQ,       ULPD_STATUS_REQ_REG_COM_MCLK_REQ_SHIFT,         NULL,   0},
    {"SDW_MCLK_REQ",        ULPD_STATUS_REQ_REG_SDW_MCLK_REQ,       ULPD_STATUS_REQ_REG_SDW_MCLK_REQ_SHIFT,         NULL,   0},
    {"USB_MCLK_REQ",        ULPD_STATUS_REQ_REG_USB_MCLK_REQ,       ULPD_STATUS_REQ_REG_USB_MCLK_REQ_SHIFT,         NULL,   0},
    {"USB_DPLL_MCLK_REQ",   ULPD_STATUS_REQ_REG_USB_DPLL_MCLK_REQ,  ULPD_STATUS_REQ_REG_USB_DPLL_MCLK_REQ_SHIFT,    NULL,   0},
    {"CAM_DPLL_MCLK_REQ",   ULPD_STATUS_REQ_REG_CAM_DPLL_MCLK_REQ,  ULPD_STATUS_REQ_REG_CAM_DPLL_MCLK_REQ_SHIFT,    NULL,   0},
    {"USB_HOST_DPLL_REQ",   ULPD_STATUS_REQ_REG_USB_HOST_DPLL_REQ,  ULPD_STATUS_REQ_REG_USB_HOST_DPLL_REQ_SHIFT,    NULL,   0},
    {"UART1_DPLL_REQ",      ULPD_STATUS_REQ_REG_UART1_DPLL_REQ,     ULPD_STATUS_REQ_REG_UART1_DPLL_REQ_SHIFT,       NULL,   0},
    {"UART2_DPLL_REQ",      ULPD_STATUS_REQ_REG_UART2_DPLL_REQ,     ULPD_STATUS_REQ_REG_UART2_DPLL_REQ_SHIFT,       NULL,   0},
    {"UART3_DPLL_REQ",      ULPD_STATUS_REQ_REG_UART3_DPLL_REQ,     ULPD_STATUS_REQ_REG_UART3_DPLL_REQ_SHIFT,       NULL,   0},
    {"MMC_DPLL_REQ",        ULPD_STATUS_REQ_REG_MMC_DPLL_REQ,       ULPD_STATUS_REQ_REG_MMC_DPLL_REQ_SHIFT,         NULL,   0},
    {"MODEM_NSHUTDOWN",     ULPD_STATUS_REQ_REG_MODEM_NSHUTDOWN,    ULPD_STATUS_REQ_REG_MODEM_NSHUTDOWN_SHIFT,      NULL,   0},
};

static const DebugRegValue ulpd_ulpd_apll_ctrl_reg_apll_ndpll_switch_values[] = {
    {"DPLL",    ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_DPLL},
    {"APLL",    ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_APLL},
};

static const DebugRegValue ulpd_ulpd_apll_ctrl_reg_sel_values[] = {
    {"DIV13",   ULPD_APLL_CTRL_REG_SEL_DIV13},
    {"DIV12",   ULPD_APLL_CTRL_REG_SEL_DIV12},
};

static const DebugRegField ulpd_apll_ctrl_reg_fields[] = {
    {"APLL_NDPLL_SWITCH",   ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH,   ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_SHIFT, ulpd_ulpd_apll_ctrl_reg_apll_ndpll_switch_values,   ARRAY_SIZE(ulpd_ulpd_apll_ctrl_reg_apll_ndpll_switch_values)},
    {"SEL",                 ULPD_APLL_CTRL_REG_SEL,                 ULPD_APLL_CTRL_REG_SEL_SHIFT,               ulpd_ulpd_apll_ctrl_reg_sel_values,                 ARRAY_SIZE(ulpd_ulpd_apll_ctrl_reg_sel_values)},
};

static const DebugRegField ulpd_power_ctrl_reg_fields[] = {
    {"LOW_PWR_EN",      ULPD_POWER_CTRL_REG_LOW_PWR_EN,     ULPD_POWER_CTRL_REG_LOW_PWR_EN_SHIFT,   NULL,   0},
    {"LOW_PWR_REQ",     ULPD_POWER_CTRL_REG_LOW_PWR_REQ,    ULPD_POWER_CTRL_REG_LOW_PWR_REQ_SHIFT,  NULL,   0},
    {"SW_RST",          ULPD_POWER_CTRL_REG_SW_RST,         ULPD_POWER_CTRL_REG_SW_RST_SHIFT,       NULL,   0},
    {"SW_NSHUTDOWN",    ULPD_POWER_CTRL_REG_SW_NSHUTDOWN,   ULPD_POWER_CTRL_REG_SW_NSHUTDOWN_SHIFT, NULL,   0},
};

static const DebugReg ulpd_regs[] = {
    {"COUNTER_32_LSB",                  ULPD_COUNTER_32_LSB,                NULL,                           0},
    {"COUNTER_32_MSB",                  ULPD_COUNTER_32_MSB,                NULL,                           0},
    {"COUNTER_HIGH_FREQ_LSB",           ULPD_COUNTER_HIGH_FREQ_LSB,         NULL,                           0},
    {"COUNTER_HIGH_FREQ_MSB",           ULPD_COUNTER_HIGH_FREQ_MSB,         NULL,                           0},
    {"GAUGING_CTRL_REG",                ULPD_GAUGING_CTRL_REG,              ulpd_gauging_ctrl_reg_fields,   ARRAY_SIZE(ulpd_gauging_ctrl_reg_fields)},
    {"IT_STATUS_REG",                   ULPD_IT_STATUS_REG,                 ulpd_it_status_reg_fields,      ARRAY_SIZE(ulpd_it_status_reg_fields)},
    {"SETUP_ANALOG_CELL3_ULPD1_REG",    ULPD_SETUP_ANALOG_CELL3_ULPD1_REG,  NULL,                           0},
    {"CLOCK_CTRL_REG",                  ULPD_CLOCK_CTRL_REG,                ulpd_clock_ctrl_reg_fields,     ARRAY_SIZE(ulpd_clock_ctrl_reg_fields)},
    {"SOFT_REQ_REG",                    ULPD_SOFT_REQ_REG,                  ulpd_soft_req_reg_fields,       ARRAY_SIZE(ulpd_soft_req_reg_fields)},
    {"COUNTER_32_FIQ_REG",              ULPD_COUNTER_32_FIQ_REG,            ulpd_counter_32_fiq_reg_fields, ARRAY_SIZE(ulpd_counter_32_fiq_reg_fields)},
    {"DPLL_CTRL_REG",                   ULPD_DPLL_CTRL_REG,                 ulpd_dpll_ctrl_reg_fields,      ARRAY_SIZE(ulpd_dpll_ctrl_reg_fields)},
    {"STATUS_REQ_REG",                  ULPD_STATUS_REQ_REG,                ulpd_status_req_reg_fields,     ARRAY_SIZE(ulpd_status_req_reg_fields)},
    {"LOCK_TIME_REGISTER",              ULPD_LOCK_TIME_REGISTER,            NULL,                           0},
    {"APLL_CTRL_REG",                   ULPD_APLL_CTRL_REG,                 ulpd_apll_ctrl_reg_fields,      ARRAY_SIZE(ulpd_apll_ctrl_reg_fields)},
    {"POWER_CTRL_REG",                  ULPD_POWER_CTRL_REG,                ulpd_power_ctrl_reg_fields,     ARRAY_SIZE(ulpd_power_ctrl_reg_fields)},
};

const DebugRegs ti_ulpd_debug_regs = {
    .regs = ulpd_regs,
    .count = ARRAY_SIZE(ulpd_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
