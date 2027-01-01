#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField pm6650_id_fields[] = {
    { "SLAVE_ID",   PM6650_ID_SLAVE_ID, PM6650_ID_SLAVE_ID_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_revision_fields[] = {
    { "REVISION",   PM6650_REVISION_REVISION,   PM6650_REVISION_REVISION_SHIFT, NULL,   0 },
};

static const DebugRegValue pm6650_smps_mode_fields_mode_a_values[] = {
    { "PWM",        PM6650_SMPS_MODE_MODE_A_PWM },
    { "TCXO_EN",    PM6650_SMPS_MODE_MODE_A_TCXO_EN },
    { "AUTOMATIC",  PM6650_SMPS_MODE_MODE_A_AUTOMATIC },
    { "PBM",        PM6650_SMPS_MODE_MODE_A_PBM },
};

static const DebugRegField pm6650_smps_mode_fields[] = {
    { "MODE_A", PM6650_SMPS_MODE_MODE_A,    PM6650_SMPS_MODE_MODE_A_SHIFT,  pm6650_smps_mode_fields_mode_a_values,  ARRAY_SIZE(pm6650_smps_mode_fields_mode_a_values) },
    { "MODE_B", PM6650_SMPS_MODE_MODE_B,    PM6650_SMPS_MODE_MODE_B_SHIFT,  NULL,                                   0 },
    { "MODE_C", PM6650_SMPS_MODE_MODE_C,    PM6650_SMPS_MODE_MODE_C_SHIFT,  NULL,                                   0 },
};

static const DebugRegField pm6650_vreg_pa_fields[] = {
    { "VOLTAGE",    PM6650_VREG_PA_VOLTAGE,     PM6650_VREG_PA_VOLTAGE_SHIFT,   NULL,   0 },
    { "FINE",       PM6650_VREG_PA_FINE,        PM6650_VREG_PA_FINE_SHIFT,      NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_PA_LOW_POWER,   PM6650_VREG_PA_LOW_POWER_SHIFT, NULL,   0 },
};

static const DebugRegField pm6650_vreg_msme_fields[] = {
    { "VOLTAGE",    PM6650_VREG_MSME_VOLTAGE,   PM6650_VREG_MSME_VOLTAGE_SHIFT,     NULL,   0 },
    { "FINE",       PM6650_VREG_MSME_FINE,      PM6650_VREG_MSME_FINE_SHIFT,        NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_MSME_LOW_POWER, PM6650_VREG_MSME_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_msmc_fields[] = {
    { "VOLTAGE",    PM6650_VREG_MSMC_VOLTAGE,   PM6650_VREG_MSMC_VOLTAGE_SHIFT,     NULL,   0 },
    { "FINE",       PM6650_VREG_MSMC_FINE,      PM6650_VREG_MSMC_FINE_SHIFT,        NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_MSMC_LOW_POWER, PM6650_VREG_MSMC_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegValue pm6650_vreg_5v_fields_mode_values[] = {
    { "AUTOMATIC",  PM6650_VREG_5V_MODE_AUTOMATIC },
    { "PBM",        PM6650_VREG_5V_MODE_PBM },
};

static const DebugRegField pm6650_vreg_5v_fields[] = {
    { "VOLTAGE",    PM6650_VREG_5V_VOLTAGE, PM6650_VREG_5V_VOLTAGE_SHIFT,   NULL,                               0 },
    { "MODE",       PM6650_VREG_5V_MODE,    PM6650_VREG_5V_MODE_SHIFT,      pm6650_vreg_5v_fields_mode_values,  ARRAY_SIZE(pm6650_vreg_5v_fields_mode_values) },
};

static const DebugRegField pm6650_vreg_msmp_fields[] = {
    { "VOLTAGE",    PM6650_VREG_MSMP_VOLTAGE,   PM6650_VREG_MSMP_VOLTAGE_SHIFT,     NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_MSMP_PULLDOWN,  PM6650_VREG_MSMP_PULLDOWN_SHIFT,    NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_MSMP_LOW_POWER, PM6650_VREG_MSMP_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_msma_fields[] = {
    { "VOLTAGE",    PM6650_VREG_MSMA_VOLTAGE,   PM6650_VREG_MSMA_VOLTAGE_SHIFT,     NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_MSMA_PULLDOWN,  PM6650_VREG_MSMA_PULLDOWN_SHIFT,    NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_MSMA_LOW_POWER, PM6650_VREG_MSMA_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_wlan_fields[] = {
    { "VOLTAGE",    PM6650_VREG_WLAN_VOLTAGE,   PM6650_VREG_WLAN_VOLTAGE_SHIFT,     NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_WLAN_PULLDOWN,  PM6650_VREG_WLAN_PULLDOWN_SHIFT,    NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_WLAN_LOW_POWER, PM6650_VREG_WLAN_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_rfrx2_fields[] = {
    { "VOLTAGE",    PM6650_VREG_RFRX2_VOLTAGE,      PM6650_VREG_RFRX2_VOLTAGE_SHIFT,    NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_RFRX2_PULLDOWN,     PM6650_VREG_RFRX2_PULLDOWN_SHIFT,   NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_RFRX2_LOW_POWER,    PM6650_VREG_RFRX2_LOW_POWER_SHIFT,  NULL,   0 },
};

static const DebugRegField pm6650_vreg_rfrx1_fields[] = {
    { "VOLTAGE",    PM6650_VREG_RFRX1_VOLTAGE,      PM6650_VREG_RFRX1_VOLTAGE_SHIFT,    NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_RFRX1_PULLDOWN,     PM6650_VREG_RFRX1_PULLDOWN_SHIFT,   NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_RFRX1_LOW_POWER,    PM6650_VREG_RFRX1_LOW_POWER_SHIFT,  NULL,   0 },
};

static const DebugRegField pm6650_vreg_rftx_fields[] = {
    { "VOLTAGE",    PM6650_VREG_RFTX_VOLTAGE,   PM6650_VREG_RFTX_VOLTAGE_SHIFT,     NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_RFTX_PULLDOWN,  PM6650_VREG_RFTX_PULLDOWN_SHIFT,    NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_RFTX_LOW_POWER, PM6650_VREG_RFTX_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_synt_fields[] = {
    { "VOLTAGE",    PM6650_VREG_SYNT_VOLTAGE,   PM6650_VREG_SYNT_VOLTAGE_SHIFT,     NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_SYNT_LOW_POWER, PM6650_VREG_SYNT_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_tcxo_fields[] = {
    { "VOLTAGE",    PM6650_VREG_TCXO_VOLTAGE,   PM6650_VREG_TCXO_VOLTAGE_SHIFT,     NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_TCXO_LOW_POWER, PM6650_VREG_TCXO_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_usb_fields[] = {
    { "VOLTAGE",    PM6650_VREG_USB_VOLTAGE,    PM6650_VREG_USB_VOLTAGE_SHIFT,      NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_USB_LOW_POWER,  PM6650_VREG_USB_LOW_POWER_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_vreg_mmc_fields[] = {
    { "VOLTAGE",    PM6650_VREG_MMC_VOLTAGE,    PM6650_VREG_MMC_VOLTAGE_SHIFT,      NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_MMC_PULLDOWN,   PM6650_VREG_MMC_PULLDOWN_SHIFT,     NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_MMC_LOW_POWER,  PM6650_VREG_MMC_LOW_POWER_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_vreg_ruim_fields[] = {
    { "VOLTAGE",    PM6650_VREG_RUIM_VOLTAGE,   PM6650_VREG_RUIM_VOLTAGE_SHIFT,     NULL,   0 },
    { "PULLDOWN",   PM6650_VREG_RUIM_PULLDOWN,  PM6650_VREG_RUIM_PULLDOWN_SHIFT,    NULL,   0 },
    { "LOW_POWER",  PM6650_VREG_RUIM_LOW_POWER, PM6650_VREG_RUIM_LOW_POWER_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_vreg_enable_1_fields[] = {
    { "MSME",   PM6650_VREG_ENABLE_1_MSME,  PM6650_VREG_ENABLE_1_MSME_SHIFT,    NULL,   0 },
    { "MSMC",   PM6650_VREG_ENABLE_1_MSMC,  PM6650_VREG_ENABLE_1_MSMC_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_vreg_enable_2_fields[] = {
    { "RUIM",   PM6650_VREG_ENABLE_2_RUIM,  PM6650_VREG_ENABLE_2_RUIM_SHIFT,    NULL,   0 },
    { "MMC",    PM6650_VREG_ENABLE_2_MMC,   PM6650_VREG_ENABLE_2_MMC_SHIFT,     NULL,   0 },
    { "5V",     PM6650_VREG_ENABLE_2_5V,    PM6650_VREG_ENABLE_2_5V_SHIFT,      NULL,   0 },
    { "USB",    PM6650_VREG_ENABLE_2_USB,   PM6650_VREG_ENABLE_2_USB_SHIFT,     NULL,   0 },
};

static const DebugRegField pm6650_vreg_enable_3_fields[] = {
    { "PA",     PM6650_VREG_ENABLE_3_PA,    PM6650_VREG_ENABLE_3_PA_SHIFT,      NULL,   0 },
    { "TCXO",   PM6650_VREG_ENABLE_3_TCXO,  PM6650_VREG_ENABLE_3_TCXO_SHIFT,    NULL,   0 },
    { "SYNT",   PM6650_VREG_ENABLE_3_SYNT,  PM6650_VREG_ENABLE_3_SYNT_SHIFT,    NULL,   0 },
    { "WLAN",   PM6650_VREG_ENABLE_3_WLAN,  PM6650_VREG_ENABLE_3_WLAN_SHIFT,    NULL,   0 },
    { "RFTX",   PM6650_VREG_ENABLE_3_RFTX,  PM6650_VREG_ENABLE_3_RFTX_SHIFT,    NULL,   0 },
    { "RFRX2",  PM6650_VREG_ENABLE_3_RFRX2, PM6650_VREG_ENABLE_3_RFRX2_SHIFT,   NULL,   0 },
    { "RFRX1",  PM6650_VREG_ENABLE_3_RFRX1, PM6650_VREG_ENABLE_3_RFRX1_SHIFT,   NULL,   0 },
};

static const DebugRegValue pm6650_power_key_fields_debounce_values[] = {
    { "0MS",    PM6650_POWER_KEY_DEBOUNCE_0MS },
    { "1MS",    PM6650_POWER_KEY_DEBOUNCE_1MS },
    { "2MS",    PM6650_POWER_KEY_DEBOUNCE_2MS },
    { "4MS",    PM6650_POWER_KEY_DEBOUNCE_4MS },
    { "8MS",    PM6650_POWER_KEY_DEBOUNCE_8MS },
    { "16MS",   PM6650_POWER_KEY_DEBOUNCE_16MS },
    { "32MS",   PM6650_POWER_KEY_DEBOUNCE_32MS },
    { "64MS",   PM6650_POWER_KEY_DEBOUNCE_64MS },
};

static const DebugRegField pm6650_power_key_fields[] = {
    { "DEBOUNCE",       PM6650_POWER_KEY_DEBOUNCE,          PM6650_POWER_KEY_DEBOUNCE_SHIFT,        pm6650_power_key_fields_debounce_values,    ARRAY_SIZE(pm6650_power_key_fields_debounce_values) },
    { "WDOG_RESET_EN",  PM6650_POWER_KEY_WDOG_RESET_EN,     PM6650_POWER_KEY_WDOG_RESET_EN_SHIFT,   NULL,                                       0 },
    { "UNK4",           PM6650_POWER_KEY_UNK4,              PM6650_POWER_KEY_UNK4_SHIFT,            NULL,                                       0 },
    { "CABLE_PULLUP_1", PM6650_POWER_KEY_CABLE_PULLUP_1,    PM6650_POWER_KEY_CABLE_PULLUP_1_SHIFT,  NULL,                                       0 },
    { "CABLE_PULLUP_0", PM6650_POWER_KEY_CABLE_PULLUP_0,    PM6650_POWER_KEY_CABLE_PULLUP_0_SHIFT,  NULL,                                       0 },
    { "UNK7",           PM6650_POWER_KEY_UNK7,              PM6650_POWER_KEY_UNK7_SHIFT,            NULL,                                       0 },
};

static const DebugRegValue pm6650_amux_fields_scale_values[] = {
    { "OFFSET_0_GAIN_1",        PM6650_AMUX_SCALE_OFFSET_0_GAIN_1 },
    { "OFFSET_0_GAIN_1_25",     PM6650_AMUX_SCALE_OFFSET_0_GAIN_1_25 },
    { "OFFSET_0_GAIN_1_667",    PM6650_AMUX_SCALE_OFFSET_0_GAIN_1_667 },
    { "OFFSET_0_GAIN_2_5",      PM6650_AMUX_SCALE_OFFSET_0_GAIN_2_5 },
    { "OFFSET_0_GAIN_5",        PM6650_AMUX_SCALE_OFFSET_0_GAIN_5 },
    { "OFFSET_0V5_GAIN_1_25",   PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_1_25 },
    { "OFFSET_0V5_GAIN_1_667",  PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_1_667 },
    { "OFFSET_0V5_GAIN_2_5",    PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_2_5 },
    { "OFFSET_0V5_GAIN_5",      PM6650_AMUX_SCALE_OFFSET_0V5_GAIN_5 },
    { "OFFSET_1V_GAIN_1_667",   PM6650_AMUX_SCALE_OFFSET_1V_GAIN_1_667 },
    { "OFFSET_1V_GAIN_2_5",     PM6650_AMUX_SCALE_OFFSET_1V_GAIN_2_5 },
    { "OFFSET_1V_GAIN_5",       PM6650_AMUX_SCALE_OFFSET_1V_GAIN_5 },
    { "OFFSET_1V5_GAIN_2_5",    PM6650_AMUX_SCALE_OFFSET_1V5_GAIN_2_5 },
    { "OFFSET_1V5_GAIN_5",      PM6650_AMUX_SCALE_OFFSET_1V5_GAIN_5 },
    { "OFFSET_2V_GAIN_5",       PM6650_AMUX_SCALE_OFFSET_2V_GAIN_5 },
    { "BYPASS",                 PM6650_AMUX_SCALE_BYPASS },
};

static const DebugRegValue pm6650_amux_fields_input_values[] = {
    { "VCOIN",      PM6650_AMUX_INPUT_VCOIN },
    { "VBAT",       PM6650_AMUX_INPUT_VBAT },
    { "VCHG",       PM6650_AMUX_INPUT_VCHG },
    { "ISNS",       PM6650_AMUX_INPUT_ISNS },
    { "VDD",        PM6650_AMUX_INPUT_VDD },
    { "MPP_A",      PM6650_AMUX_INPUT_MPP_A },
    { "MPP_B",      PM6650_AMUX_INPUT_MPP_B },
    { "MPP_C",      PM6650_AMUX_INPUT_MPP_C },
    { "MPP_D",      PM6650_AMUX_INPUT_MPP_D },
    { "MPP_E",      PM6650_AMUX_INPUT_MPP_E },
    { "USB_VBUS",   PM6650_AMUX_INPUT_USB_VBUS },
    { "DIE_TEMP",   PM6650_AMUX_INPUT_DIE_TEMP },
    { "VREF_HALF",  PM6650_AMUX_INPUT_VREF_HALF },
    { "VREF",       PM6650_AMUX_INPUT_VREF },
    { "OFF",        PM6650_AMUX_INPUT_OFF },
};

static const DebugRegField pm6650_amux_fields[] = {
    { "SCALE",  PM6650_AMUX_SCALE,  PM6650_AMUX_SCALE_SHIFT,    pm6650_amux_fields_scale_values,    ARRAY_SIZE(pm6650_amux_fields_scale_values) },
    { "INPUT",  PM6650_AMUX_INPUT,  PM6650_AMUX_INPUT_SHIFT,    pm6650_amux_fields_input_values,    ARRAY_SIZE(pm6650_amux_fields_input_values) },
};

static const DebugRegValue pm6650_charger_fields_trickle_current_values[] = {
    { "OFF",    PM6650_CHARGER_TRICKLE_CURRENT_OFF },
    { "20MA",   PM6650_CHARGER_TRICKLE_CURRENT_20MA },
    { "30MA",   PM6650_CHARGER_TRICKLE_CURRENT_30MA },
    { "40MA",   PM6650_CHARGER_TRICKLE_CURRENT_40MA },
    { "50MA",   PM6650_CHARGER_TRICKLE_CURRENT_50MA },
    { "60MA",   PM6650_CHARGER_TRICKLE_CURRENT_60MA },
    { "70MA",   PM6650_CHARGER_TRICKLE_CURRENT_70MA },
    { "80MA",   PM6650_CHARGER_TRICKLE_CURRENT_80MA },
};

static const DebugRegField pm6650_charger_fields[] = {
    { "VCP_EN",             PM6650_CHARGER_VCP_EN,          PM6650_CHARGER_VCP_EN_SHIFT,            NULL,                                           0 },
    { "CHARGER_FET_OFF",    PM6650_CHARGER_CHARGER_FET_OFF, PM6650_CHARGER_CHARGER_FET_OFF_SHIFT,   NULL,                                           0 },
    { "USB_FET_OFF",        PM6650_CHARGER_USB_FET_OFF,     PM6650_CHARGER_USB_FET_OFF_SHIFT,       NULL,                                           0 },
    { "BATTERY_FET_ON",     PM6650_CHARGER_BATTERY_FET_ON,  PM6650_CHARGER_BATTERY_FET_ON_SHIFT,    NULL,                                           0 },
    { "TRICKLE_CURRENT",    PM6650_CHARGER_TRICKLE_CURRENT, PM6650_CHARGER_TRICKLE_CURRENT_SHIFT,   pm6650_charger_fields_trickle_current_values,   ARRAY_SIZE(pm6650_charger_fields_trickle_current_values) },
};

static const DebugRegValue pm6650_charger_limit_fields_pmaxsel_values[] = {
    { "OFF",    PM6650_CHARGER_LIMIT_PMAXSEL_OFF },
    { "400MW",  PM6650_CHARGER_LIMIT_PMAXSEL_400MW },
    { "500MW",  PM6650_CHARGER_LIMIT_PMAXSEL_500MW },
    { "600MW",  PM6650_CHARGER_LIMIT_PMAXSEL_600MW },
    { "750MW",  PM6650_CHARGER_LIMIT_PMAXSEL_750MW },
    { "1000MW", PM6650_CHARGER_LIMIT_PMAXSEL_1000MW },
    { "1500MW", PM6650_CHARGER_LIMIT_PMAXSEL_1500MW },
    { "2000MW", PM6650_CHARGER_LIMIT_PMAXSEL_2000MW },
};

static const DebugRegField pm6650_charger_limit_fields[] = {
    { "IMAXSEL",    PM6650_CHARGER_LIMIT_IMAXSEL,   PM6650_CHARGER_LIMIT_IMAXSEL_SHIFT, NULL,                                       0 },
    { "PMAXSEL",    PM6650_CHARGER_LIMIT_PMAXSEL,   PM6650_CHARGER_LIMIT_PMAXSEL_SHIFT, pm6650_charger_limit_fields_pmaxsel_values, ARRAY_SIZE(pm6650_charger_limit_fields_pmaxsel_values) },
};

static const DebugRegField pm6650_usb_charger_limit_fields[] = {
    { "IMAXSEL",    PM6650_USB_CHARGER_LIMIT_IMAXSEL,   PM6650_USB_CHARGER_LIMIT_IMAXSEL_SHIFT, NULL,   0 },
    { "PMAXSEL",    PM6650_USB_CHARGER_LIMIT_PMAXSEL,   PM6650_USB_CHARGER_LIMIT_PMAXSEL_SHIFT, NULL,   0 },
};

static const DebugRegField pm6650_charger_voltage_fields[] = {
    { "VMAXSEL",    PM6650_CHARGER_VOLTAGE_VMAXSEL, PM6650_CHARGER_VOLTAGE_VMAXSEL_SHIFT,   NULL,   0 },
    { "VBATDET",    PM6650_CHARGER_VOLTAGE_VBATDET, PM6650_CHARGER_VOLTAGE_VBATDET_SHIFT,   NULL,   0 },
};

static const DebugRegValue pm6650_pulse_charger_fields_t_done_values[] = {
    { "16",     PM6650_PULSE_CHARGER_T_DONE_16 },
    { "32",     PM6650_PULSE_CHARGER_T_DONE_32 },
    { "64",     PM6650_PULSE_CHARGER_T_DONE_64 },
    { "128",    PM6650_PULSE_CHARGER_T_DONE_128 },
};

static const DebugRegValue pm6650_pulse_charger_fields_t_off_values[] = {
    { "62MS5",  PM6650_PULSE_CHARGER_T_OFF_62MS5 },
    { "125MS",  PM6650_PULSE_CHARGER_T_OFF_125MS },
    { "250MS",  PM6650_PULSE_CHARGER_T_OFF_250MS },
    { "500MS",  PM6650_PULSE_CHARGER_T_OFF_500MS },
};

static const DebugRegValue pm6650_pulse_charger_fields_t_on_values[] = {
    { "62MS5",  PM6650_PULSE_CHARGER_T_ON_62MS5 },
    { "125MS",  PM6650_PULSE_CHARGER_T_ON_125MS },
    { "250MS",  PM6650_PULSE_CHARGER_T_ON_250MS },
    { "500MS",  PM6650_PULSE_CHARGER_T_ON_500MS },
};

static const DebugRegField pm6650_pulse_charger_fields[] = {
    { "T_DONE", PM6650_PULSE_CHARGER_T_DONE,    PM6650_PULSE_CHARGER_T_DONE_SHIFT,  pm6650_pulse_charger_fields_t_done_values,  ARRAY_SIZE(pm6650_pulse_charger_fields_t_done_values) },
    { "T_OFF",  PM6650_PULSE_CHARGER_T_OFF,     PM6650_PULSE_CHARGER_T_OFF_SHIFT,   pm6650_pulse_charger_fields_t_off_values,   ARRAY_SIZE(pm6650_pulse_charger_fields_t_off_values) },
    { "T_ON",   PM6650_PULSE_CHARGER_T_ON,      PM6650_PULSE_CHARGER_T_ON_SHIFT,    pm6650_pulse_charger_fields_t_on_values,    ARRAY_SIZE(pm6650_pulse_charger_fields_t_on_values) },
    { "FET",    PM6650_PULSE_CHARGER_FET,       PM6650_PULSE_CHARGER_FET_SHIFT,     NULL,                                       0 },
    { "EN",     PM6650_PULSE_CHARGER_EN,        PM6650_PULSE_CHARGER_EN_SHIFT,      NULL,                                       0 },
};

static const DebugRegField pm6650_battery_alarm_fields[] = {
    { "LOW",    PM6650_BATTERY_ALARM_LOW,   PM6650_BATTERY_ALARM_LOW_SHIFT,     NULL,   0 },
    { "HIGH",   PM6650_BATTERY_ALARM_HIGH,  PM6650_BATTERY_ALARM_HIGH_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_battery_alarm_ctrl_fields[] = {
    { "STATUS_0",   PM6650_BATTERY_ALARM_CTRL_STATUS_0, PM6650_BATTERY_ALARM_CTRL_STATUS_0_SHIFT,   NULL,   0 },
    { "STATUS_1",   PM6650_BATTERY_ALARM_CTRL_STATUS_1, PM6650_BATTERY_ALARM_CTRL_STATUS_1_SHIFT,   NULL,   0 },
    { "DELAY",      PM6650_BATTERY_ALARM_CTRL_DELAY,    PM6650_BATTERY_ALARM_CTRL_DELAY_SHIFT,      NULL,   0 },
    { "EN",         PM6650_BATTERY_ALARM_CTRL_EN,       PM6650_BATTERY_ALARM_CTRL_EN_SHIFT,         NULL,   0 },
};

static const DebugRegValue pm6650_rtc_ctrl_fields_command_values[] = {
    { "WRITE_TIME",     PM6650_RTC_CTRL_COMMAND_WRITE_TIME },
    { "WRITE_ALARM",    PM6650_RTC_CTRL_COMMAND_WRITE_ALARM },
    { "READ_TIME",      PM6650_RTC_CTRL_COMMAND_READ_TIME },
    { "READ_ALARM",     PM6650_RTC_CTRL_COMMAND_READ_ALARM },
};

static const DebugRegField pm6650_rtc_ctrl_fields[] = {
    { "ALARM_STATUS",   PM6650_RTC_CTRL_ALARM_STATUS,   PM6650_RTC_CTRL_ALARM_STATUS_SHIFT, NULL,                                   0 },
    { "COMMAND",        PM6650_RTC_CTRL_COMMAND,        PM6650_RTC_CTRL_COMMAND_SHIFT,      pm6650_rtc_ctrl_fields_command_values,  ARRAY_SIZE(pm6650_rtc_ctrl_fields_command_values) },
    { "EN",             PM6650_RTC_CTRL_EN,             PM6650_RTC_CTRL_EN_SHIFT,           NULL,                                   0 },
};

static const DebugRegField pm6650_rtc_adjust_fields[] = {
    { "VALUE",  PM6650_RTC_ADJUST_VALUE,    PM6650_RTC_ADJUST_VALUE_SHIFT,  NULL,   0 },
};

static const DebugRegValue pm6650_smpl_fields_time_values[] = {
    { "500MS",  PM6650_SMPL_TIME_500MS },
    { "1000MS", PM6650_SMPL_TIME_1000MS },
    { "1500MS", PM6650_SMPL_TIME_1500MS },
    { "2000MS", PM6650_SMPL_TIME_2000MS },
};

static const DebugRegField pm6650_smpl_fields[] = {
    { "TIME",       PM6650_SMPL_TIME,       PM6650_SMPL_TIME_SHIFT,     pm6650_smpl_fields_time_values, ARRAY_SIZE(pm6650_smpl_fields_time_values) },
    { "EN",         PM6650_SMPL_EN,         PM6650_SMPL_EN_SHIFT,       NULL,                           0 },
    { "XTAL_OFF",   PM6650_SMPL_XTAL_OFF,   PM6650_SMPL_XTAL_OFF_SHIFT, NULL,                           0 },
};

static const DebugRegField pm6650_tcxo_warmup_fields[] = {
    { "TIME_LO",    PM6650_TCXO_WARMUP_TIME_LO, PM6650_TCXO_WARMUP_TIME_LO_SHIFT,   NULL,   0 },
};

static const DebugRegValue pm6650_tcxo_ctrl_fields_mode_values[] = {
    { "MANUAL",     PM6650_TCXO_CTRL_MODE_MANUAL },
    { "AUTOMATIC",  PM6650_TCXO_CTRL_MODE_AUTOMATIC },
};

static const DebugRegField pm6650_tcxo_ctrl_fields[] = {
    { "MODE",           PM6650_TCXO_CTRL_MODE,          PM6650_TCXO_CTRL_MODE_SHIFT,            pm6650_tcxo_ctrl_fields_mode_values,    ARRAY_SIZE(pm6650_tcxo_ctrl_fields_mode_values) },
    { "POLARITY",       PM6650_TCXO_CTRL_POLARITY,      PM6650_TCXO_CTRL_POLARITY_SHIFT,        NULL,                                   0 },
    { "FORCE_TCXO_EN",  PM6650_TCXO_CTRL_FORCE_TCXO_EN, PM6650_TCXO_CTRL_FORCE_TCXO_EN_SHIFT,   NULL,                                   0 },
    { "BUFFER_EN",      PM6650_TCXO_CTRL_BUFFER_EN,     PM6650_TCXO_CTRL_BUFFER_EN_SHIFT,       NULL,                                   0 },
    { "TIME_HI",        PM6650_TCXO_CTRL_TIME_HI,       PM6650_TCXO_CTRL_TIME_HI_SHIFT,         NULL,                                   0 },
};

static const DebugRegValue pm6650_smps_clock_fields_source_values[] = {
    { "TCXO",   PM6650_SMPS_CLOCK_SOURCE_TCXO },
    { "RC",     PM6650_SMPS_CLOCK_SOURCE_RC },
};

static const DebugRegField pm6650_smps_clock_fields[] = {
    { "DIVIDER",    PM6650_SMPS_CLOCK_DIVIDER,  PM6650_SMPS_CLOCK_DIVIDER_SHIFT,    NULL,                                   0 },
    { "SOURCE",     PM6650_SMPS_CLOCK_SOURCE,   PM6650_SMPS_CLOCK_SOURCE_SHIFT,     pm6650_smps_clock_fields_source_values, ARRAY_SIZE(pm6650_smps_clock_fields_source_values) },
};

static const DebugRegValue pm6650_coin_charger_fields_voltage_values[] = {
    { "OFF",    PM6650_COIN_CHARGER_VOLTAGE_OFF },
    { "3V2",    PM6650_COIN_CHARGER_VOLTAGE_3V2 },
    { "3V1",    PM6650_COIN_CHARGER_VOLTAGE_3V1 },
    { "3V",     PM6650_COIN_CHARGER_VOLTAGE_3V },
};

static const DebugRegValue pm6650_coin_charger_fields_resistor_values[] = {
    { "2100OHM",    PM6650_COIN_CHARGER_RESISTOR_2100OHM },
    { "1700OHM",    PM6650_COIN_CHARGER_RESISTOR_1700OHM },
    { "1200OHM",    PM6650_COIN_CHARGER_RESISTOR_1200OHM },
    { "800OHM",     PM6650_COIN_CHARGER_RESISTOR_800OHM },
};

static const DebugRegField pm6650_coin_charger_fields[] = {
    { "VOLTAGE",    PM6650_COIN_CHARGER_VOLTAGE,    PM6650_COIN_CHARGER_VOLTAGE_SHIFT,  pm6650_coin_charger_fields_voltage_values,  ARRAY_SIZE(pm6650_coin_charger_fields_voltage_values) },
    { "RESISTOR",   PM6650_COIN_CHARGER_RESISTOR,   PM6650_COIN_CHARGER_RESISTOR_SHIFT, pm6650_coin_charger_fields_resistor_values, ARRAY_SIZE(pm6650_coin_charger_fields_resistor_values) },
};

static const DebugRegField pm6650_irq_summary_fields[] = {
    { "STATUS_1",   PM6650_IRQ_SUMMARY_STATUS_1,    PM6650_IRQ_SUMMARY_STATUS_1_SHIFT,  NULL,   0 },
    { "STATUS_2",   PM6650_IRQ_SUMMARY_STATUS_2,    PM6650_IRQ_SUMMARY_STATUS_2_SHIFT,  NULL,   0 },
    { "STATUS_3",   PM6650_IRQ_SUMMARY_STATUS_3,    PM6650_IRQ_SUMMARY_STATUS_3_SHIFT,  NULL,   0 },
    { "STATUS_4",   PM6650_IRQ_SUMMARY_STATUS_4,    PM6650_IRQ_SUMMARY_STATUS_4_SHIFT,  NULL,   0 },
    { "STATUS_5",   PM6650_IRQ_SUMMARY_STATUS_5,    PM6650_IRQ_SUMMARY_STATUS_5_SHIFT,  NULL,   0 },
    { "STATUS_6",   PM6650_IRQ_SUMMARY_STATUS_6,    PM6650_IRQ_SUMMARY_STATUS_6_SHIFT,  NULL,   0 },
    { "STATUS_7",   PM6650_IRQ_SUMMARY_STATUS_7,    PM6650_IRQ_SUMMARY_STATUS_7_SHIFT,  NULL,   0 },
};

static const DebugRegField pm6650_irq_status_1_fields[] = {
    { "VCP",            PM6650_IRQ_STATUS_1_VCP,            PM6650_IRQ_STATUS_1_VCP_SHIFT,              NULL,   0 },
    { "PULSE_CHG_DONE", PM6650_IRQ_STATUS_1_PULSE_CHG_DONE, PM6650_IRQ_STATUS_1_PULSE_CHG_DONE_SHIFT,   NULL,   0 },
    { "CHG_P_LIMITING", PM6650_IRQ_STATUS_1_CHG_P_LIMITING, PM6650_IRQ_STATUS_1_CHG_P_LIMITING_SHIFT,   NULL,   0 },
    { "CHG_I_LIMITING", PM6650_IRQ_STATUS_1_CHG_I_LIMITING, PM6650_IRQ_STATUS_1_CHG_I_LIMITING_SHIFT,   NULL,   0 },
    { "INVALID_USB",    PM6650_IRQ_STATUS_1_INVALID_USB,    PM6650_IRQ_STATUS_1_INVALID_USB_SHIFT,      NULL,   0 },
    { "VALID_USB",      PM6650_IRQ_STATUS_1_VALID_USB,      PM6650_IRQ_STATUS_1_VALID_USB_SHIFT,        NULL,   0 },
    { "INVALID_CHG",    PM6650_IRQ_STATUS_1_INVALID_CHG,    PM6650_IRQ_STATUS_1_INVALID_CHG_SHIFT,      NULL,   0 },
    { "VALID_CHG",      PM6650_IRQ_STATUS_1_VALID_CHG,      PM6650_IRQ_STATUS_1_VALID_CHG_SHIFT,        NULL,   0 },
};

static const DebugRegField pm6650_irq_status_2_fields[] = {
    { "KPD_PWRON_EVENT",    PM6650_IRQ_STATUS_2_KPD_PWRON_EVENT,    PM6650_IRQ_STATUS_2_KPD_PWRON_EVENT_SHIFT,  NULL,   0 },
    { "WDOG_TOUT",          PM6650_IRQ_STATUS_2_WDOG_TOUT,          PM6650_IRQ_STATUS_2_WDOG_TOUT_SHIFT,        NULL,   0 },
    { "OVER_TEMP",          PM6650_IRQ_STATUS_2_OVER_TEMP,          PM6650_IRQ_STATUS_2_OVER_TEMP_SHIFT,        NULL,   0 },
    { "CABLE_IN",           PM6650_IRQ_STATUS_2_CABLE_IN,           PM6650_IRQ_STATUS_2_CABLE_IN_SHIFT,         NULL,   0 },
    { "SMPL",               PM6650_IRQ_STATUS_2_SMPL,               PM6650_IRQ_STATUS_2_SMPL_SHIFT,             NULL,   0 },
    { "PWR_RST",            PM6650_IRQ_STATUS_2_PWR_RST,            PM6650_IRQ_STATUS_2_PWR_RST_SHIFT,          NULL,   0 },
    { "OSC_HALT",           PM6650_IRQ_STATUS_2_OSC_HALT,           PM6650_IRQ_STATUS_2_OSC_HALT_SHIFT,         NULL,   0 },
    { "RTC_ALRM",           PM6650_IRQ_STATUS_2_RTC_ALRM,           PM6650_IRQ_STATUS_2_RTC_ALRM_SHIFT,         NULL,   0 },
};

static const DebugRegField pm6650_irq_status_3_fields[] = {
    { "KPD_PWR_KEY_OFF",    PM6650_IRQ_STATUS_3_KPD_PWR_KEY_OFF,    PM6650_IRQ_STATUS_3_KPD_PWR_KEY_OFF_SHIFT,  NULL,   0 },
    { "KPD_PWR_KEY_ON",     PM6650_IRQ_STATUS_3_KPD_PWR_KEY_ON,     PM6650_IRQ_STATUS_3_KPD_PWR_KEY_ON_SHIFT,   NULL,   0 },
    { "BAT_FET_ON",         PM6650_IRQ_STATUS_3_BAT_FET_ON,         PM6650_IRQ_STATUS_3_BAT_FET_ON_SHIFT,       NULL,   0 },
    { "VBAT_DET",           PM6650_IRQ_STATUS_3_VBAT_DET,           PM6650_IRQ_STATUS_3_VBAT_DET_SHIFT,         NULL,   0 },
    { "BAT_STAT_CHANGED",   PM6650_IRQ_STATUS_3_BAT_STAT_CHANGED,   PM6650_IRQ_STATUS_3_BAT_STAT_CHANGED_SHIFT, NULL,   0 },
    { "T_STAT_CHANGED",     PM6650_IRQ_STATUS_3_T_STAT_CHANGED,     PM6650_IRQ_STATUS_3_T_STAT_CHANGED_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_irq_status_4_fields[] = {
    { "MPP1",   PM6650_IRQ_STATUS_4_MPP1,   PM6650_IRQ_STATUS_4_MPP1_SHIFT, NULL,   0 },
    { "MPP2",   PM6650_IRQ_STATUS_4_MPP2,   PM6650_IRQ_STATUS_4_MPP2_SHIFT, NULL,   0 },
    { "MPP3",   PM6650_IRQ_STATUS_4_MPP3,   PM6650_IRQ_STATUS_4_MPP3_SHIFT, NULL,   0 },
    { "MPP4",   PM6650_IRQ_STATUS_4_MPP4,   PM6650_IRQ_STATUS_4_MPP4_SHIFT, NULL,   0 },
    { "MPP5",   PM6650_IRQ_STATUS_4_MPP5,   PM6650_IRQ_STATUS_4_MPP5_SHIFT, NULL,   0 },
    { "MPP6",   PM6650_IRQ_STATUS_4_MPP6,   PM6650_IRQ_STATUS_4_MPP6_SHIFT, NULL,   0 },
    { "MPP7",   PM6650_IRQ_STATUS_4_MPP7,   PM6650_IRQ_STATUS_4_MPP7_SHIFT, NULL,   0 },
    { "MPP8",   PM6650_IRQ_STATUS_4_MPP8,   PM6650_IRQ_STATUS_4_MPP8_SHIFT, NULL,   0 },
};

static const DebugRegField pm6650_irq_status_5_fields[] = {
    { "MPP9",   PM6650_IRQ_STATUS_5_MPP9,   PM6650_IRQ_STATUS_5_MPP9_SHIFT,     NULL,   0 },
    { "MPP10",  PM6650_IRQ_STATUS_5_MPP10,  PM6650_IRQ_STATUS_5_MPP10_SHIFT,    NULL,   0 },
    { "MPP11",  PM6650_IRQ_STATUS_5_MPP11,  PM6650_IRQ_STATUS_5_MPP11_SHIFT,    NULL,   0 },
    { "MPP12",  PM6650_IRQ_STATUS_5_MPP12,  PM6650_IRQ_STATUS_5_MPP12_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_irq_status_6_fields[] = {
    { "CARKIT_INT",     PM6650_IRQ_STATUS_6_CARKIT_INT,     PM6650_IRQ_STATUS_6_CARKIT_INT_SHIFT,   NULL,   0 },
    { "BOFF_AON",       PM6650_IRQ_STATUS_6_BOFF_AON,       PM6650_IRQ_STATUS_6_BOFF_AON_SHIFT,     NULL,   0 },
    { "ID_FLOATING",    PM6650_IRQ_STATUS_6_ID_FLOATING,    PM6650_IRQ_STATUS_6_ID_FLOATING_SHIFT,  NULL,   0 },
    { "D_MINUS_HI",     PM6650_IRQ_STATUS_6_D_MINUS_HI,     PM6650_IRQ_STATUS_6_D_MINUS_HI_SHIFT,   NULL,   0 },
    { "ID_GND",         PM6650_IRQ_STATUS_6_ID_GND,         PM6650_IRQ_STATUS_6_ID_GND_SHIFT,       NULL,   0 },
    { "D_PLUS_HI",      PM6650_IRQ_STATUS_6_D_PLUS_HI,      PM6650_IRQ_STATUS_6_D_PLUS_HI_SHIFT,    NULL,   0 },
    { "SN_VALID",       PM6650_IRQ_STATUS_6_SN_VALID,       PM6650_IRQ_STATUS_6_SN_VALID_SHIFT,     NULL,   0 },
    { "BUS_VALID",      PM6650_IRQ_STATUS_6_BUS_VALID,      PM6650_IRQ_STATUS_6_BUS_VALID_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_irq_status_7_fields[] = {
    { "CARKIT_INT",     PM6650_IRQ_STATUS_7_CARKIT_INT,     PM6650_IRQ_STATUS_7_CARKIT_INT_SHIFT,   NULL,   0 },
    { "BOFF_AON",       PM6650_IRQ_STATUS_7_BOFF_AON,       PM6650_IRQ_STATUS_7_BOFF_AON_SHIFT,     NULL,   0 },
    { "ID_FLOATING",    PM6650_IRQ_STATUS_7_ID_FLOATING,    PM6650_IRQ_STATUS_7_ID_FLOATING_SHIFT,  NULL,   0 },
    { "D_MINUS_HI",     PM6650_IRQ_STATUS_7_D_MINUS_HI,     PM6650_IRQ_STATUS_7_D_MINUS_HI_SHIFT,   NULL,   0 },
    { "ID_GND",         PM6650_IRQ_STATUS_7_ID_GND,         PM6650_IRQ_STATUS_7_ID_GND_SHIFT,       NULL,   0 },
    { "D_PLUS_HI",      PM6650_IRQ_STATUS_7_D_PLUS_HI,      PM6650_IRQ_STATUS_7_D_PLUS_HI_SHIFT,    NULL,   0 },
    { "SN_VALID",       PM6650_IRQ_STATUS_7_SN_VALID,       PM6650_IRQ_STATUS_7_SN_VALID_SHIFT,     NULL,   0 },
    { "BUS_VALID",      PM6650_IRQ_STATUS_7_BUS_VALID,      PM6650_IRQ_STATUS_7_BUS_VALID_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_1_fields[] = {
    { "VCP",            PM6650_IRQ_MASK_1_VCP,              PM6650_IRQ_MASK_1_VCP_SHIFT,            NULL,   0 },
    { "PULSE_CHG_DONE", PM6650_IRQ_MASK_1_PULSE_CHG_DONE,   PM6650_IRQ_MASK_1_PULSE_CHG_DONE_SHIFT, NULL,   0 },
    { "CHG_P_LIMITING", PM6650_IRQ_MASK_1_CHG_P_LIMITING,   PM6650_IRQ_MASK_1_CHG_P_LIMITING_SHIFT, NULL,   0 },
    { "CHG_I_LIMITING", PM6650_IRQ_MASK_1_CHG_I_LIMITING,   PM6650_IRQ_MASK_1_CHG_I_LIMITING_SHIFT, NULL,   0 },
    { "INVALID_USB",    PM6650_IRQ_MASK_1_INVALID_USB,      PM6650_IRQ_MASK_1_INVALID_USB_SHIFT,    NULL,   0 },
    { "VALID_USB",      PM6650_IRQ_MASK_1_VALID_USB,        PM6650_IRQ_MASK_1_VALID_USB_SHIFT,      NULL,   0 },
    { "INVALID_CHG",    PM6650_IRQ_MASK_1_INVALID_CHG,      PM6650_IRQ_MASK_1_INVALID_CHG_SHIFT,    NULL,   0 },
    { "VALID_CHG",      PM6650_IRQ_MASK_1_VALID_CHG,        PM6650_IRQ_MASK_1_VALID_CHG_SHIFT,      NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_2_fields[] = {
    { "KPD_PWRON_EVENT",    PM6650_IRQ_MASK_2_KPD_PWRON_EVENT,  PM6650_IRQ_MASK_2_KPD_PWRON_EVENT_SHIFT,    NULL,   0 },
    { "WDOG_TOUT",          PM6650_IRQ_MASK_2_WDOG_TOUT,        PM6650_IRQ_MASK_2_WDOG_TOUT_SHIFT,          NULL,   0 },
    { "OVER_TEMP",          PM6650_IRQ_MASK_2_OVER_TEMP,        PM6650_IRQ_MASK_2_OVER_TEMP_SHIFT,          NULL,   0 },
    { "CABLE_IN",           PM6650_IRQ_MASK_2_CABLE_IN,         PM6650_IRQ_MASK_2_CABLE_IN_SHIFT,           NULL,   0 },
    { "SMPL",               PM6650_IRQ_MASK_2_SMPL,             PM6650_IRQ_MASK_2_SMPL_SHIFT,               NULL,   0 },
    { "PWR_RST",            PM6650_IRQ_MASK_2_PWR_RST,          PM6650_IRQ_MASK_2_PWR_RST_SHIFT,            NULL,   0 },
    { "OSC_HALT",           PM6650_IRQ_MASK_2_OSC_HALT,         PM6650_IRQ_MASK_2_OSC_HALT_SHIFT,           NULL,   0 },
    { "RTC_ALRM",           PM6650_IRQ_MASK_2_RTC_ALRM,         PM6650_IRQ_MASK_2_RTC_ALRM_SHIFT,           NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_3_fields[] = {
    { "KPD_PWR_KEY_OFF",    PM6650_IRQ_MASK_3_KPD_PWR_KEY_OFF,  PM6650_IRQ_MASK_3_KPD_PWR_KEY_OFF_SHIFT,    NULL,   0 },
    { "KPD_PWR_KEY_ON",     PM6650_IRQ_MASK_3_KPD_PWR_KEY_ON,   PM6650_IRQ_MASK_3_KPD_PWR_KEY_ON_SHIFT,     NULL,   0 },
    { "BAT_FET_ON",         PM6650_IRQ_MASK_3_BAT_FET_ON,       PM6650_IRQ_MASK_3_BAT_FET_ON_SHIFT,         NULL,   0 },
    { "VBAT_DET",           PM6650_IRQ_MASK_3_VBAT_DET,         PM6650_IRQ_MASK_3_VBAT_DET_SHIFT,           NULL,   0 },
    { "BAT_STAT_CHANGED",   PM6650_IRQ_MASK_3_BAT_STAT_CHANGED, PM6650_IRQ_MASK_3_BAT_STAT_CHANGED_SHIFT,   NULL,   0 },
    { "T_STAT_CHANGED",     PM6650_IRQ_MASK_3_T_STAT_CHANGED,   PM6650_IRQ_MASK_3_T_STAT_CHANGED_SHIFT,     NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_4_fields[] = {
    { "MPP1",   PM6650_IRQ_MASK_4_MPP1, PM6650_IRQ_MASK_4_MPP1_SHIFT,   NULL,   0 },
    { "MPP2",   PM6650_IRQ_MASK_4_MPP2, PM6650_IRQ_MASK_4_MPP2_SHIFT,   NULL,   0 },
    { "MPP3",   PM6650_IRQ_MASK_4_MPP3, PM6650_IRQ_MASK_4_MPP3_SHIFT,   NULL,   0 },
    { "MPP4",   PM6650_IRQ_MASK_4_MPP4, PM6650_IRQ_MASK_4_MPP4_SHIFT,   NULL,   0 },
    { "MPP5",   PM6650_IRQ_MASK_4_MPP5, PM6650_IRQ_MASK_4_MPP5_SHIFT,   NULL,   0 },
    { "MPP6",   PM6650_IRQ_MASK_4_MPP6, PM6650_IRQ_MASK_4_MPP6_SHIFT,   NULL,   0 },
    { "MPP7",   PM6650_IRQ_MASK_4_MPP7, PM6650_IRQ_MASK_4_MPP7_SHIFT,   NULL,   0 },
    { "MPP8",   PM6650_IRQ_MASK_4_MPP8, PM6650_IRQ_MASK_4_MPP8_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_5_fields[] = {
    { "MPP9",   PM6650_IRQ_MASK_5_MPP9,     PM6650_IRQ_MASK_5_MPP9_SHIFT,   NULL,   0 },
    { "MPP10",  PM6650_IRQ_MASK_5_MPP10,    PM6650_IRQ_MASK_5_MPP10_SHIFT,  NULL,   0 },
    { "MPP11",  PM6650_IRQ_MASK_5_MPP11,    PM6650_IRQ_MASK_5_MPP11_SHIFT,  NULL,   0 },
    { "MPP12",  PM6650_IRQ_MASK_5_MPP12,    PM6650_IRQ_MASK_5_MPP12_SHIFT,  NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_6_fields[] = {
    { "CARKIT_INT",     PM6650_IRQ_MASK_6_CARKIT_INT,   PM6650_IRQ_MASK_6_CARKIT_INT_SHIFT,     NULL,   0 },
    { "BOFF_AON",       PM6650_IRQ_MASK_6_BOFF_AON,     PM6650_IRQ_MASK_6_BOFF_AON_SHIFT,       NULL,   0 },
    { "ID_FLOATING",    PM6650_IRQ_MASK_6_ID_FLOATING,  PM6650_IRQ_MASK_6_ID_FLOATING_SHIFT,    NULL,   0 },
    { "D_MINUS_HI",     PM6650_IRQ_MASK_6_D_MINUS_HI,   PM6650_IRQ_MASK_6_D_MINUS_HI_SHIFT,     NULL,   0 },
    { "ID_GND",         PM6650_IRQ_MASK_6_ID_GND,       PM6650_IRQ_MASK_6_ID_GND_SHIFT,         NULL,   0 },
    { "D_PLUS_HI",      PM6650_IRQ_MASK_6_D_PLUS_HI,    PM6650_IRQ_MASK_6_D_PLUS_HI_SHIFT,      NULL,   0 },
    { "SN_VALID",       PM6650_IRQ_MASK_6_SN_VALID,     PM6650_IRQ_MASK_6_SN_VALID_SHIFT,       NULL,   0 },
    { "BUS_VALID",      PM6650_IRQ_MASK_6_BUS_VALID,    PM6650_IRQ_MASK_6_BUS_VALID_SHIFT,      NULL,   0 },
};

static const DebugRegField pm6650_irq_mask_7_fields[] = {
    { "CARKIT_INT",     PM6650_IRQ_MASK_7_CARKIT_INT,   PM6650_IRQ_MASK_7_CARKIT_INT_SHIFT,     NULL,   0 },
    { "BOFF_AON",       PM6650_IRQ_MASK_7_BOFF_AON,     PM6650_IRQ_MASK_7_BOFF_AON_SHIFT,       NULL,   0 },
    { "ID_FLOATING",    PM6650_IRQ_MASK_7_ID_FLOATING,  PM6650_IRQ_MASK_7_ID_FLOATING_SHIFT,    NULL,   0 },
    { "D_MINUS_HI",     PM6650_IRQ_MASK_7_D_MINUS_HI,   PM6650_IRQ_MASK_7_D_MINUS_HI_SHIFT,     NULL,   0 },
    { "ID_GND",         PM6650_IRQ_MASK_7_ID_GND,       PM6650_IRQ_MASK_7_ID_GND_SHIFT,         NULL,   0 },
    { "D_PLUS_HI",      PM6650_IRQ_MASK_7_D_PLUS_HI,    PM6650_IRQ_MASK_7_D_PLUS_HI_SHIFT,      NULL,   0 },
    { "SN_VALID",       PM6650_IRQ_MASK_7_SN_VALID,     PM6650_IRQ_MASK_7_SN_VALID_SHIFT,       NULL,   0 },
    { "BUS_VALID",      PM6650_IRQ_MASK_7_BUS_VALID,    PM6650_IRQ_MASK_7_BUS_VALID_SHIFT,      NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_1_fields[] = {
    { "VCP",            PM6650_IRQ_RT_1_VCP,            PM6650_IRQ_RT_1_VCP_SHIFT,              NULL,   0 },
    { "PULSE_CHG_DONE", PM6650_IRQ_RT_1_PULSE_CHG_DONE, PM6650_IRQ_RT_1_PULSE_CHG_DONE_SHIFT,   NULL,   0 },
    { "CHG_P_LIMITING", PM6650_IRQ_RT_1_CHG_P_LIMITING, PM6650_IRQ_RT_1_CHG_P_LIMITING_SHIFT,   NULL,   0 },
    { "CHG_I_LIMITING", PM6650_IRQ_RT_1_CHG_I_LIMITING, PM6650_IRQ_RT_1_CHG_I_LIMITING_SHIFT,   NULL,   0 },
    { "INVALID_USB",    PM6650_IRQ_RT_1_INVALID_USB,    PM6650_IRQ_RT_1_INVALID_USB_SHIFT,      NULL,   0 },
    { "VALID_USB",      PM6650_IRQ_RT_1_VALID_USB,      PM6650_IRQ_RT_1_VALID_USB_SHIFT,        NULL,   0 },
    { "INVALID_CHG",    PM6650_IRQ_RT_1_INVALID_CHG,    PM6650_IRQ_RT_1_INVALID_CHG_SHIFT,      NULL,   0 },
    { "VALID_CHG",      PM6650_IRQ_RT_1_VALID_CHG,      PM6650_IRQ_RT_1_VALID_CHG_SHIFT,        NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_2_fields[] = {
    { "KPD_PWRON_EVENT",    PM6650_IRQ_RT_2_KPD_PWRON_EVENT,    PM6650_IRQ_RT_2_KPD_PWRON_EVENT_SHIFT,  NULL,   0 },
    { "WDOG_TOUT",          PM6650_IRQ_RT_2_WDOG_TOUT,          PM6650_IRQ_RT_2_WDOG_TOUT_SHIFT,        NULL,   0 },
    { "OVER_TEMP",          PM6650_IRQ_RT_2_OVER_TEMP,          PM6650_IRQ_RT_2_OVER_TEMP_SHIFT,        NULL,   0 },
    { "CABLE_IN",           PM6650_IRQ_RT_2_CABLE_IN,           PM6650_IRQ_RT_2_CABLE_IN_SHIFT,         NULL,   0 },
    { "SMPL",               PM6650_IRQ_RT_2_SMPL,               PM6650_IRQ_RT_2_SMPL_SHIFT,             NULL,   0 },
    { "PWR_RST",            PM6650_IRQ_RT_2_PWR_RST,            PM6650_IRQ_RT_2_PWR_RST_SHIFT,          NULL,   0 },
    { "OSC_HALT",           PM6650_IRQ_RT_2_OSC_HALT,           PM6650_IRQ_RT_2_OSC_HALT_SHIFT,         NULL,   0 },
    { "RTC_ALRM",           PM6650_IRQ_RT_2_RTC_ALRM,           PM6650_IRQ_RT_2_RTC_ALRM_SHIFT,         NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_3_fields[] = {
    { "KPD_PWR_KEY_OFF",    PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF,    PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF_SHIFT,  NULL,   0 },
    { "KPD_PWR_KEY_ON",     PM6650_IRQ_RT_3_KPD_PWR_KEY_ON,     PM6650_IRQ_RT_3_KPD_PWR_KEY_ON_SHIFT,   NULL,   0 },
    { "BAT_FET_ON",         PM6650_IRQ_RT_3_BAT_FET_ON,         PM6650_IRQ_RT_3_BAT_FET_ON_SHIFT,       NULL,   0 },
    { "VBAT_DET",           PM6650_IRQ_RT_3_VBAT_DET,           PM6650_IRQ_RT_3_VBAT_DET_SHIFT,         NULL,   0 },
    { "BAT_STAT_CHANGED",   PM6650_IRQ_RT_3_BAT_STAT_CHANGED,   PM6650_IRQ_RT_3_BAT_STAT_CHANGED_SHIFT, NULL,   0 },
    { "T_STAT_CHANGED",     PM6650_IRQ_RT_3_T_STAT_CHANGED,     PM6650_IRQ_RT_3_T_STAT_CHANGED_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_4_fields[] = {
    { "MPP1",   PM6650_IRQ_RT_4_MPP1,   PM6650_IRQ_RT_4_MPP1_SHIFT, NULL,   0 },
    { "MPP2",   PM6650_IRQ_RT_4_MPP2,   PM6650_IRQ_RT_4_MPP2_SHIFT, NULL,   0 },
    { "MPP3",   PM6650_IRQ_RT_4_MPP3,   PM6650_IRQ_RT_4_MPP3_SHIFT, NULL,   0 },
    { "MPP4",   PM6650_IRQ_RT_4_MPP4,   PM6650_IRQ_RT_4_MPP4_SHIFT, NULL,   0 },
    { "MPP5",   PM6650_IRQ_RT_4_MPP5,   PM6650_IRQ_RT_4_MPP5_SHIFT, NULL,   0 },
    { "MPP6",   PM6650_IRQ_RT_4_MPP6,   PM6650_IRQ_RT_4_MPP6_SHIFT, NULL,   0 },
    { "MPP7",   PM6650_IRQ_RT_4_MPP7,   PM6650_IRQ_RT_4_MPP7_SHIFT, NULL,   0 },
    { "MPP8",   PM6650_IRQ_RT_4_MPP8,   PM6650_IRQ_RT_4_MPP8_SHIFT, NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_5_fields[] = {
    { "MPP9",   PM6650_IRQ_RT_5_MPP9,   PM6650_IRQ_RT_5_MPP9_SHIFT,     NULL,   0 },
    { "MPP10",  PM6650_IRQ_RT_5_MPP10,  PM6650_IRQ_RT_5_MPP10_SHIFT,    NULL,   0 },
    { "MPP11",  PM6650_IRQ_RT_5_MPP11,  PM6650_IRQ_RT_5_MPP11_SHIFT,    NULL,   0 },
    { "MPP12",  PM6650_IRQ_RT_5_MPP12,  PM6650_IRQ_RT_5_MPP12_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_irq_rt_6_fields[] = {
    { "CARKIT_INT",     PM6650_IRQ_RT_6_CARKIT_INT,     PM6650_IRQ_RT_6_CARKIT_INT_SHIFT,   NULL,   0 },
    { "BOFF_AON",       PM6650_IRQ_RT_6_BOFF_AON,       PM6650_IRQ_RT_6_BOFF_AON_SHIFT,     NULL,   0 },
    { "ID_FLOATING",    PM6650_IRQ_RT_6_ID_FLOATING,    PM6650_IRQ_RT_6_ID_FLOATING_SHIFT,  NULL,   0 },
    { "D_MINUS_HI",     PM6650_IRQ_RT_6_D_MINUS_HI,     PM6650_IRQ_RT_6_D_MINUS_HI_SHIFT,   NULL,   0 },
    { "ID_GND",         PM6650_IRQ_RT_6_ID_GND,         PM6650_IRQ_RT_6_ID_GND_SHIFT,       NULL,   0 },
    { "D_PLUS_HI",      PM6650_IRQ_RT_6_D_PLUS_HI,      PM6650_IRQ_RT_6_D_PLUS_HI_SHIFT,    NULL,   0 },
    { "SN_VALID",       PM6650_IRQ_RT_6_SN_VALID,       PM6650_IRQ_RT_6_SN_VALID_SHIFT,     NULL,   0 },
    { "BUS_VALID",      PM6650_IRQ_RT_6_BUS_VALID,      PM6650_IRQ_RT_6_BUS_VALID_SHIFT,    NULL,   0 },
};

static const DebugRegField pm6650_lcd_kpd_drv_fields[] = {
    { "LCD_CURRENT",    PM6650_LCD_KPD_DRV_LCD_CURRENT, PM6650_LCD_KPD_DRV_LCD_CURRENT_SHIFT,   NULL,   0 },
    { "KPD_CURRENT",    PM6650_LCD_KPD_DRV_KPD_CURRENT, PM6650_LCD_KPD_DRV_KPD_CURRENT_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_flash_drv_fields[] = {
    { "MODE",       PM6650_FLASH_DRV_MODE,      PM6650_FLASH_DRV_MODE_SHIFT,        NULL,   0 },
    { "POLARITY",   PM6650_FLASH_DRV_POLARITY,  PM6650_FLASH_DRV_POLARITY_SHIFT,    NULL,   0 },
    { "CURRENT",    PM6650_FLASH_DRV_CURRENT,   PM6650_FLASH_DRV_CURRENT_SHIFT,     NULL,   0 },
};

static const DebugRegField pm6650_vib_drv_fields[] = {
    { "MODE",       PM6650_VIB_DRV_MODE,        PM6650_VIB_DRV_MODE_SHIFT,      NULL,   0 },
    { "POLARITY",   PM6650_VIB_DRV_POLARITY,    PM6650_VIB_DRV_POLARITY_SHIFT,  NULL,   0 },
    { "VOLTAGE",    PM6650_VIB_DRV_VOLTAGE,     PM6650_VIB_DRV_VOLTAGE_SHIFT,   NULL,   0 },
};

static const DebugRegField pm6650_speaker_fields[] = {
    { "DELAY",  PM6650_SPEAKER_DELAY,   PM6650_SPEAKER_DELAY_SHIFT,     NULL,   0 },
    { "UNMUTE", PM6650_SPEAKER_UNMUTE,  PM6650_SPEAKER_UNMUTE_SHIFT,    NULL,   0 },
    { "EN",     PM6650_SPEAKER_EN,      PM6650_SPEAKER_EN_SHIFT,        NULL,   0 },
    { "GAIN",   PM6650_SPEAKER_GAIN,    PM6650_SPEAKER_GAIN_SHIFT,      NULL,   0 },
};

static const DebugRegValue pm6650_usb_xcvr_fields_power_values[] = {
    { "ACTIVE",     PM6650_USB_XCVR_POWER_ACTIVE },
    { "OFF",        PM6650_USB_XCVR_POWER_OFF },
    { "SUSPENDED",  PM6650_USB_XCVR_POWER_SUSPENDED },
};

static const DebugRegValue pm6650_usb_xcvr_fields_speed_values[] = {
    { "LOW",    PM6650_USB_XCVR_SPEED_LOW },
    { "FULL",   PM6650_USB_XCVR_SPEED_FULL },
};

static const DebugRegField pm6650_usb_xcvr_fields[] = {
    { "UART_TX_INVERT", PM6650_USB_XCVR_UART_TX_INVERT, PM6650_USB_XCVR_UART_TX_INVERT_SHIFT,   NULL,                                   0 },
    { "UNK1",           PM6650_USB_XCVR_UNK1,           PM6650_USB_XCVR_UNK1_SHIFT,             NULL,                                   0 },
    { "POWER",          PM6650_USB_XCVR_POWER,          PM6650_USB_XCVR_POWER_SHIFT,            pm6650_usb_xcvr_fields_power_values,    ARRAY_SIZE(pm6650_usb_xcvr_fields_power_values) },
    { "UNK6",           PM6650_USB_XCVR_UNK6,           PM6650_USB_XCVR_UNK6_SHIFT,             NULL,                                   0 },
    { "SPEED",          PM6650_USB_XCVR_SPEED,          PM6650_USB_XCVR_SPEED_SHIFT,            pm6650_usb_xcvr_fields_speed_values,    ARRAY_SIZE(pm6650_usb_xcvr_fields_speed_values) },
};

static const DebugRegField pm6650_usb_otg_fields[] = {
    { "VBUS_CHARGE",    PM6650_USB_OTG_VBUS_CHARGE,     PM6650_USB_OTG_VBUS_CHARGE_SHIFT,       NULL,   0 },
    { "VBUS_DISCHARGE", PM6650_USB_OTG_VBUS_DISCHARGE,  PM6650_USB_OTG_VBUS_DISCHARGE_SHIFT,    NULL,   0 },
    { "VBUS_SUPPLY",    PM6650_USB_OTG_VBUS_SUPPLY,     PM6650_USB_OTG_VBUS_SUPPLY_SHIFT,       NULL,   0 },
    { "ID_GROUND",      PM6650_USB_OTG_ID_GROUND,       PM6650_USB_OTG_ID_GROUND_SHIFT,         NULL,   0 },
    { "DM_PULLDOWN",    PM6650_USB_OTG_DM_PULLDOWN,     PM6650_USB_OTG_DM_PULLDOWN_SHIFT,       NULL,   0 },
    { "DP_PULLDOWN",    PM6650_USB_OTG_DP_PULLDOWN,     PM6650_USB_OTG_DP_PULLDOWN_SHIFT,       NULL,   0 },
    { "DM_PULLUP",      PM6650_USB_OTG_DM_PULLUP,       PM6650_USB_OTG_DM_PULLUP_SHIFT,         NULL,   0 },
    { "DP_PULLUP",      PM6650_USB_OTG_DP_PULLUP,       PM6650_USB_OTG_DP_PULLUP_SHIFT,         NULL,   0 },
};

static const DebugRegValue pm6650_usb_carkit_fields_xcvr_supply_values[] = {
    { "VREG_5V",    PM6650_USB_CARKIT_XCVR_SUPPLY_VREG_5V },
    { "VBUS",       PM6650_USB_CARKIT_XCVR_SUPPLY_VBUS },
};

static const DebugRegValue pm6650_usb_carkit_fields_int_hysteresis_values[] = {
    { "LARGE",  PM6650_USB_CARKIT_INT_HYSTERESIS_LARGE },
    { "SMALL",  PM6650_USB_CARKIT_INT_HYSTERESIS_SMALL },
};

static const DebugRegValue pm6650_usb_carkit_fields_audio_values[] = {
    { "OFF",        PM6650_USB_CARKIT_AUDIO_OFF },
    { "MIC",        PM6650_USB_CARKIT_AUDIO_MIC },
    { "MONO",       PM6650_USB_CARKIT_AUDIO_MONO },
    { "MONO_MIC",   PM6650_USB_CARKIT_AUDIO_MONO_MIC },
    { "STEREO",     PM6650_USB_CARKIT_AUDIO_STEREO },
    { "TEST",       PM6650_USB_CARKIT_AUDIO_TEST },
};

static const DebugRegField pm6650_usb_carkit_fields[] = {
    { "UNK0",           PM6650_USB_CARKIT_UNK0,             PM6650_USB_CARKIT_UNK0_SHIFT,           NULL,                                           0 },
    { "UNK1",           PM6650_USB_CARKIT_UNK1,             PM6650_USB_CARKIT_UNK1_SHIFT,           NULL,                                           0 },
    { "XCVR_SUPPLY",    PM6650_USB_CARKIT_XCVR_SUPPLY,      PM6650_USB_CARKIT_XCVR_SUPPLY_SHIFT,    pm6650_usb_carkit_fields_xcvr_supply_values,    ARRAY_SIZE(pm6650_usb_carkit_fields_xcvr_supply_values) },
    { "UNK3",           PM6650_USB_CARKIT_UNK3,             PM6650_USB_CARKIT_UNK3_SHIFT,           NULL,                                           0 },
    { "INT_HYSTERESIS", PM6650_USB_CARKIT_INT_HYSTERESIS,   PM6650_USB_CARKIT_INT_HYSTERESIS_SHIFT, pm6650_usb_carkit_fields_int_hysteresis_values, ARRAY_SIZE(pm6650_usb_carkit_fields_int_hysteresis_values) },
    { "AUDIO",          PM6650_USB_CARKIT_AUDIO,            PM6650_USB_CARKIT_AUDIO_SHIFT,          pm6650_usb_carkit_fields_audio_values,          ARRAY_SIZE(pm6650_usb_carkit_fields_audio_values) },
};

static const DebugRegValue pm6650_mpp_fields_type_values[] = {
    { "DIGITAL_INPUT",  PM6650_MPP_TYPE_DIGITAL_INPUT },
    { "DIGITAL_OUTPUT", PM6650_MPP_TYPE_DIGITAL_OUTPUT },
    { "BIDIRECTIONAL",  PM6650_MPP_TYPE_BIDIRECTIONAL },
    { "ANALOG_INPUT",   PM6650_MPP_TYPE_ANALOG_INPUT },
    { "ANALOG_OUTPUT",  PM6650_MPP_TYPE_ANALOG_OUTPUT },
    { "CURRENT_SINK",   PM6650_MPP_TYPE_CURRENT_SINK },
};

static const DebugRegField pm6650_mpp_fields[] = {
    { "CTRL",   PM6650_MPP_CTRL,    PM6650_MPP_CTRL_SHIFT,  NULL,                           0 },
    { "LEVEL",  PM6650_MPP_LEVEL,   PM6650_MPP_LEVEL_SHIFT, NULL,                           0 },
    { "TYPE",   PM6650_MPP_TYPE,    PM6650_MPP_TYPE_SHIFT,  pm6650_mpp_fields_type_values,  ARRAY_SIZE(pm6650_mpp_fields_type_values) },
};

static const DebugRegValue pm6650_charger_cmd_fields_command_values[] = {
    { "USB_SUSPEND_OFF",    PM6650_CHARGER_CMD_COMMAND_USB_SUSPEND_OFF },
    { "USB_SUSPEND_ON",     PM6650_CHARGER_CMD_COMMAND_USB_SUSPEND_ON },
};

static const DebugRegField pm6650_charger_cmd_fields[] = {
    { "COMMAND",    PM6650_CHARGER_CMD_COMMAND, PM6650_CHARGER_CMD_COMMAND_SHIFT,   pm6650_charger_cmd_fields_command_values,   ARRAY_SIZE(pm6650_charger_cmd_fields_command_values) },
};

static const DebugRegValue pm6650_power_on_cmd_fields_command_values[] = {
    { "TCXO_DRIVE_LOW",     PM6650_POWER_ON_CMD_COMMAND_TCXO_DRIVE_LOW },
    { "TCXO_DRIVE_HIGH",    PM6650_POWER_ON_CMD_COMMAND_TCXO_DRIVE_HIGH },
    { "CANCEL_TIMER_ON",    PM6650_POWER_ON_CMD_COMMAND_CANCEL_TIMER_ON },
    { "CANCEL_TIMER_OFF",   PM6650_POWER_ON_CMD_COMMAND_CANCEL_TIMER_OFF },
};

static const DebugRegField pm6650_power_on_cmd_fields[] = {
    { "COMMAND",    PM6650_POWER_ON_CMD_COMMAND,    PM6650_POWER_ON_CMD_COMMAND_SHIFT,  pm6650_power_on_cmd_fields_command_values,  ARRAY_SIZE(pm6650_power_on_cmd_fields_command_values) },
};

static const DebugRegField pm6650_cable_pwr_on_fields[] = {
    { "DISABLE",            PM6650_CABLE_PWR_ON_DISABLE,            PM6650_CABLE_PWR_ON_DISABLE_SHIFT,          NULL,   0 },
    { "DISABLE_FOREVER",    PM6650_CABLE_PWR_ON_DISABLE_FOREVER,    PM6650_CABLE_PWR_ON_DISABLE_FOREVER_SHIFT,  NULL,   0 },
};

static const DebugRegField pm6650_cable_pwr_on_unlock_fields[] = {
    { "EN", PM6650_CABLE_PWR_ON_UNLOCK_EN,  PM6650_CABLE_PWR_ON_UNLOCK_EN_SHIFT,    NULL,   0 },
};

static const DebugReg pm6650_regs[] = {
    { "RESET",                  PM6650_RESET,               NULL,                               0 },
    { "ID",                     PM6650_ID,                  pm6650_id_fields,                   ARRAY_SIZE(pm6650_id_fields) },
    { "REVISION",               PM6650_REVISION,            pm6650_revision_fields,             ARRAY_SIZE(pm6650_revision_fields) },
    { "SMPS_MODE",              PM6650_SMPS_MODE,           pm6650_smps_mode_fields,            ARRAY_SIZE(pm6650_smps_mode_fields) },
    { "VREG_PA",                PM6650_VREG_PA,             pm6650_vreg_pa_fields,              ARRAY_SIZE(pm6650_vreg_pa_fields) },
    { "VREG_MSME",              PM6650_VREG_MSME,           pm6650_vreg_msme_fields,            ARRAY_SIZE(pm6650_vreg_msme_fields) },
    { "VREG_MSMC",              PM6650_VREG_MSMC,           pm6650_vreg_msmc_fields,            ARRAY_SIZE(pm6650_vreg_msmc_fields) },
    { "VREG_5V",                PM6650_VREG_5V,             pm6650_vreg_5v_fields,              ARRAY_SIZE(pm6650_vreg_5v_fields) },
    { "VREG_MSMP",              PM6650_VREG_MSMP,           pm6650_vreg_msmp_fields,            ARRAY_SIZE(pm6650_vreg_msmp_fields) },
    { "VREG_MSMA",              PM6650_VREG_MSMA,           pm6650_vreg_msma_fields,            ARRAY_SIZE(pm6650_vreg_msma_fields) },
    { "VREG_WLAN",              PM6650_VREG_WLAN,           pm6650_vreg_wlan_fields,            ARRAY_SIZE(pm6650_vreg_wlan_fields) },
    { "VREG_RFRX2",             PM6650_VREG_RFRX2,          pm6650_vreg_rfrx2_fields,           ARRAY_SIZE(pm6650_vreg_rfrx2_fields) },
    { "VREG_RFRX1",             PM6650_VREG_RFRX1,          pm6650_vreg_rfrx1_fields,           ARRAY_SIZE(pm6650_vreg_rfrx1_fields) },
    { "VREG_RFTX",              PM6650_VREG_RFTX,           pm6650_vreg_rftx_fields,            ARRAY_SIZE(pm6650_vreg_rftx_fields) },
    { "VREG_SYNT",              PM6650_VREG_SYNT,           pm6650_vreg_synt_fields,            ARRAY_SIZE(pm6650_vreg_synt_fields) },
    { "VREG_TCXO",              PM6650_VREG_TCXO,           pm6650_vreg_tcxo_fields,            ARRAY_SIZE(pm6650_vreg_tcxo_fields) },
    { "VREG_USB",               PM6650_VREG_USB,            pm6650_vreg_usb_fields,             ARRAY_SIZE(pm6650_vreg_usb_fields) },
    { "VREG_MMC",               PM6650_VREG_MMC,            pm6650_vreg_mmc_fields,             ARRAY_SIZE(pm6650_vreg_mmc_fields) },
    { "VREG_RUIM",              PM6650_VREG_RUIM,           pm6650_vreg_ruim_fields,            ARRAY_SIZE(pm6650_vreg_ruim_fields) },
    { "VREG_ENABLE_1",          PM6650_VREG_ENABLE_1,       pm6650_vreg_enable_1_fields,        ARRAY_SIZE(pm6650_vreg_enable_1_fields) },
    { "VREG_ENABLE_2",          PM6650_VREG_ENABLE_2,       pm6650_vreg_enable_2_fields,        ARRAY_SIZE(pm6650_vreg_enable_2_fields) },
    { "VREG_ENABLE_3",          PM6650_VREG_ENABLE_3,       pm6650_vreg_enable_3_fields,        ARRAY_SIZE(pm6650_vreg_enable_3_fields) },
    { "UNK1B",                  PM6650_UNK1B,               NULL,                               0 },
    { "POWER_KEY",              PM6650_POWER_KEY,           pm6650_power_key_fields,            ARRAY_SIZE(pm6650_power_key_fields) },
    { "AMUX",                   PM6650_AMUX,                pm6650_amux_fields,                 ARRAY_SIZE(pm6650_amux_fields) },
    { "CHARGER",                PM6650_CHARGER,             pm6650_charger_fields,              ARRAY_SIZE(pm6650_charger_fields) },
    { "CHARGER_LIMIT",          PM6650_CHARGER_LIMIT,       pm6650_charger_limit_fields,        ARRAY_SIZE(pm6650_charger_limit_fields) },
    { "USB_CHARGER_LIMIT",      PM6650_USB_CHARGER_LIMIT,   pm6650_usb_charger_limit_fields,    ARRAY_SIZE(pm6650_usb_charger_limit_fields) },
    { "CHARGER_VOLTAGE",        PM6650_CHARGER_VOLTAGE,     pm6650_charger_voltage_fields,      ARRAY_SIZE(pm6650_charger_voltage_fields) },
    { "PULSE_CHARGER",          PM6650_PULSE_CHARGER,       pm6650_pulse_charger_fields,        ARRAY_SIZE(pm6650_pulse_charger_fields) },
    { "BATTERY_ALARM",          PM6650_BATTERY_ALARM,       pm6650_battery_alarm_fields,        ARRAY_SIZE(pm6650_battery_alarm_fields) },
    { "BATTERY_ALARM_CTRL",     PM6650_BATTERY_ALARM_CTRL,  pm6650_battery_alarm_ctrl_fields,   ARRAY_SIZE(pm6650_battery_alarm_ctrl_fields) },
    { "RTC_CTRL",               PM6650_RTC_CTRL,            pm6650_rtc_ctrl_fields,             ARRAY_SIZE(pm6650_rtc_ctrl_fields) },
    { "RTC_DATA0",              PM6650_RTC_DATA(0),         NULL,                               0 },
    { "RTC_DATA1",              PM6650_RTC_DATA(1),         NULL,                               0 },
    { "RTC_DATA2",              PM6650_RTC_DATA(2),         NULL,                               0 },
    { "RTC_DATA3",              PM6650_RTC_DATA(3),         NULL,                               0 },
    { "RTC_ADJUST",             PM6650_RTC_ADJUST,          pm6650_rtc_adjust_fields,           ARRAY_SIZE(pm6650_rtc_adjust_fields) },
    { "SMPL",                   PM6650_SMPL,                pm6650_smpl_fields,                 ARRAY_SIZE(pm6650_smpl_fields) },
    { "TCXO_WARMUP",            PM6650_TCXO_WARMUP,         pm6650_tcxo_warmup_fields,          ARRAY_SIZE(pm6650_tcxo_warmup_fields) },
    { "TCXO_CTRL",              PM6650_TCXO_CTRL,           pm6650_tcxo_ctrl_fields,            ARRAY_SIZE(pm6650_tcxo_ctrl_fields) },
    { "SMPS_CLOCK",             PM6650_SMPS_CLOCK,          pm6650_smps_clock_fields,           ARRAY_SIZE(pm6650_smps_clock_fields) },
    { "COIN_CHARGER",           PM6650_COIN_CHARGER,        pm6650_coin_charger_fields,         ARRAY_SIZE(pm6650_coin_charger_fields) },
    { "IRQ_SUMMARY",            PM6650_IRQ_SUMMARY,         pm6650_irq_summary_fields,          ARRAY_SIZE(pm6650_irq_summary_fields) },
    { "IRQ_STATUS_1",           PM6650_IRQ_STATUS_1,        pm6650_irq_status_1_fields,         ARRAY_SIZE(pm6650_irq_status_1_fields) },
    { "IRQ_STATUS_2",           PM6650_IRQ_STATUS_2,        pm6650_irq_status_2_fields,         ARRAY_SIZE(pm6650_irq_status_2_fields) },
    { "IRQ_STATUS_3",           PM6650_IRQ_STATUS_3,        pm6650_irq_status_3_fields,         ARRAY_SIZE(pm6650_irq_status_3_fields) },
    { "IRQ_STATUS_4",           PM6650_IRQ_STATUS_4,        pm6650_irq_status_4_fields,         ARRAY_SIZE(pm6650_irq_status_4_fields) },
    { "IRQ_STATUS_5",           PM6650_IRQ_STATUS_5,        pm6650_irq_status_5_fields,         ARRAY_SIZE(pm6650_irq_status_5_fields) },
    { "IRQ_STATUS_6",           PM6650_IRQ_STATUS_6,        pm6650_irq_status_6_fields,         ARRAY_SIZE(pm6650_irq_status_6_fields) },
    { "IRQ_STATUS_7",           PM6650_IRQ_STATUS_7,        pm6650_irq_status_7_fields,         ARRAY_SIZE(pm6650_irq_status_7_fields) },
    { "IRQ_MASK_1",             PM6650_IRQ_MASK_1,          pm6650_irq_mask_1_fields,           ARRAY_SIZE(pm6650_irq_mask_1_fields) },
    { "IRQ_MASK_2",             PM6650_IRQ_MASK_2,          pm6650_irq_mask_2_fields,           ARRAY_SIZE(pm6650_irq_mask_2_fields) },
    { "IRQ_MASK_3",             PM6650_IRQ_MASK_3,          pm6650_irq_mask_3_fields,           ARRAY_SIZE(pm6650_irq_mask_3_fields) },
    { "IRQ_MASK_4",             PM6650_IRQ_MASK_4,          pm6650_irq_mask_4_fields,           ARRAY_SIZE(pm6650_irq_mask_4_fields) },
    { "IRQ_MASK_5",             PM6650_IRQ_MASK_5,          pm6650_irq_mask_5_fields,           ARRAY_SIZE(pm6650_irq_mask_5_fields) },
    { "IRQ_MASK_6",             PM6650_IRQ_MASK_6,          pm6650_irq_mask_6_fields,           ARRAY_SIZE(pm6650_irq_mask_6_fields) },
    { "IRQ_MASK_7",             PM6650_IRQ_MASK_7,          pm6650_irq_mask_7_fields,           ARRAY_SIZE(pm6650_irq_mask_7_fields) },
    { "IRQ_RT_1",               PM6650_IRQ_RT_1,            pm6650_irq_rt_1_fields,             ARRAY_SIZE(pm6650_irq_rt_1_fields) },
    { "IRQ_RT_2",               PM6650_IRQ_RT_2,            pm6650_irq_rt_2_fields,             ARRAY_SIZE(pm6650_irq_rt_2_fields) },
    { "IRQ_RT_3",               PM6650_IRQ_RT_3,            pm6650_irq_rt_3_fields,             ARRAY_SIZE(pm6650_irq_rt_3_fields) },
    { "IRQ_RT_4",               PM6650_IRQ_RT_4,            pm6650_irq_rt_4_fields,             ARRAY_SIZE(pm6650_irq_rt_4_fields) },
    { "IRQ_RT_5",               PM6650_IRQ_RT_5,            pm6650_irq_rt_5_fields,             ARRAY_SIZE(pm6650_irq_rt_5_fields) },
    { "IRQ_RT_6",               PM6650_IRQ_RT_6,            pm6650_irq_rt_6_fields,             ARRAY_SIZE(pm6650_irq_rt_6_fields) },
    { "LCD_KPD_DRV",            PM6650_LCD_KPD_DRV,         pm6650_lcd_kpd_drv_fields,          ARRAY_SIZE(pm6650_lcd_kpd_drv_fields) },
    { "FLASH_DRV",              PM6650_FLASH_DRV,           pm6650_flash_drv_fields,            ARRAY_SIZE(pm6650_flash_drv_fields) },
    { "VIB_DRV",                PM6650_VIB_DRV,             pm6650_vib_drv_fields,              ARRAY_SIZE(pm6650_vib_drv_fields) },
    { "SPEAKER",                PM6650_SPEAKER,             pm6650_speaker_fields,              ARRAY_SIZE(pm6650_speaker_fields) },
    { "USB_XCVR",               PM6650_USB_XCVR,            pm6650_usb_xcvr_fields,             ARRAY_SIZE(pm6650_usb_xcvr_fields) },
    { "USB_OTG",                PM6650_USB_OTG,             pm6650_usb_otg_fields,              ARRAY_SIZE(pm6650_usb_otg_fields) },
    { "USB_CARKIT",             PM6650_USB_CARKIT,          pm6650_usb_carkit_fields,           ARRAY_SIZE(pm6650_usb_carkit_fields) },
    { "MPP0",                   PM6650_MPP(0),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP1",                   PM6650_MPP(1),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP2",                   PM6650_MPP(2),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP3",                   PM6650_MPP(3),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP4",                   PM6650_MPP(4),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP5",                   PM6650_MPP(5),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP6",                   PM6650_MPP(6),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP7",                   PM6650_MPP(7),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP8",                   PM6650_MPP(8),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP9",                   PM6650_MPP(9),              pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP10",                  PM6650_MPP(10),             pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "MPP11",                  PM6650_MPP(11),             pm6650_mpp_fields,                  ARRAY_SIZE(pm6650_mpp_fields) },
    { "SMPS_TRIM0",             PM6650_SMPS_TRIM(0),        NULL,                               0 },
    { "SMPS_TRIM1",             PM6650_SMPS_TRIM(1),        NULL,                               0 },
    { "SMPS_TRIM2",             PM6650_SMPS_TRIM(2),        NULL,                               0 },
    { "SMPS_TRIM3",             PM6650_SMPS_TRIM(3),        NULL,                               0 },
    { "CHARGER_CMD",            PM6650_CHARGER_CMD,         pm6650_charger_cmd_fields,          ARRAY_SIZE(pm6650_charger_cmd_fields) },
    { "UNK76",                  PM6650_UNK76,               NULL,                               0 },
    { "UNK79",                  PM6650_UNK79,               NULL,                               0 },
    { "POWER_ON_CMD",           PM6650_POWER_ON_CMD,        pm6650_power_on_cmd_fields,         ARRAY_SIZE(pm6650_power_on_cmd_fields) },
    { "CABLE_PWR_ON",           PM6650_CABLE_PWR_ON,        pm6650_cable_pwr_on_fields,         ARRAY_SIZE(pm6650_cable_pwr_on_fields) },
    { "CABLE_PWR_ON_UNLOCK",    PM6650_CABLE_PWR_ON_UNLOCK, pm6650_cable_pwr_on_unlock_fields,  ARRAY_SIZE(pm6650_cable_pwr_on_unlock_fields) },
};

const DebugRegs pm6650_debug_regs = {
    .regs = pm6650_regs,
    .count = ARRAY_SIZE(pm6650_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
