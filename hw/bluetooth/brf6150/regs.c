#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField brf6150_set_afh_classification_params_fields[] = {
    { "SAMPLE_CAP",     BRF6150_SET_AFH_CLASSIFICATION_PARAMS_SAMPLE_CAP,   BRF6150_SET_AFH_CLASSIFICATION_PARAMS_SAMPLE_CAP_SHIFT,     NULL,   0 },
    { "MIN_SAMPLES",    BRF6150_SET_AFH_CLASSIFICATION_PARAMS_MIN_SAMPLES,  BRF6150_SET_AFH_CLASSIFICATION_PARAMS_MIN_SAMPLES_SHIFT,    NULL,   0 },
    { "MIN_GOOD",       BRF6150_SET_AFH_CLASSIFICATION_PARAMS_MIN_GOOD,     BRF6150_SET_AFH_CLASSIFICATION_PARAMS_MIN_GOOD_SHIFT,       NULL,   0 },
};

static const DebugRegField brf6150_write_codec_config_fields[] = {
    { "CLOCK_KHZ",  BRF6150_WRITE_CODEC_CONFIG_CLOCK_KHZ,   BRF6150_WRITE_CODEC_CONFIG_CLOCK_KHZ_SHIFT, NULL,   0 },
    { "SLAVE",      BRF6150_WRITE_CODEC_CONFIG_SLAVE,       BRF6150_WRITE_CODEC_CONFIG_SLAVE_SHIFT,     NULL,   0 },
    { "UNK17",      BRF6150_WRITE_CODEC_CONFIG_UNK17,       BRF6150_WRITE_CODEC_CONFIG_UNK17_SHIFT,     NULL,   0 },
    { "UNK24",      BRF6150_WRITE_CODEC_CONFIG_UNK24,       BRF6150_WRITE_CODEC_CONFIG_UNK24_SHIFT,     NULL,   0 },
};

static const DebugRegValue brf6150_get_system_status_fields_chip_mode_values[] = {
    { "PALAU",  BRF6150_GET_SYSTEM_STATUS_CHIP_MODE_PALAU },
    { "TI",     BRF6150_GET_SYSTEM_STATUS_CHIP_MODE_TI },
    { "BORNEO", BRF6150_GET_SYSTEM_STATUS_CHIP_MODE_BORNEO },
    { "CAYMAN", BRF6150_GET_SYSTEM_STATUS_CHIP_MODE_CAYMAN },
};

static const DebugRegField brf6150_get_system_status_fields[] = {
    { "SW_MAJOR",   BRF6150_GET_SYSTEM_STATUS_SW_MAJOR,     BRF6150_GET_SYSTEM_STATUS_SW_MAJOR_SHIFT,   NULL,                                               0 },
    { "SW_MINOR",   BRF6150_GET_SYSTEM_STATUS_SW_MINOR,     BRF6150_GET_SYSTEM_STATUS_SW_MINOR_SHIFT,   NULL,                                               0 },
    { "CHIP_REV",   BRF6150_GET_SYSTEM_STATUS_CHIP_REV,     BRF6150_GET_SYSTEM_STATUS_CHIP_REV_SHIFT,   NULL,                                               0 },
    { "CHIP_MODE",  BRF6150_GET_SYSTEM_STATUS_CHIP_MODE,    BRF6150_GET_SYSTEM_STATUS_CHIP_MODE_SHIFT,  brf6150_get_system_status_fields_chip_mode_values,  ARRAY_SIZE(brf6150_get_system_status_fields_chip_mode_values) },
};

static const DebugRegField brf6150_set_temperature_trim_fields[] = {
    { "OFFSET", BRF6150_SET_TEMPERATURE_TRIM_OFFSET,    BRF6150_SET_TEMPERATURE_TRIM_OFFSET_SHIFT,  NULL,   0 },
};

static const DebugRegField brf6150_set_slot_budget_fields[] = {
    { "DIVISOR",    BRF6150_SET_SLOT_BUDGET_DIVISOR,    BRF6150_SET_SLOT_BUDGET_DIVISOR_SHIFT,  NULL,   0 },
};

static const DebugRegField brf6150_set_max_voice_connections_fields[] = {
    { "COUNT",  BRF6150_SET_MAX_VOICE_CONNECTIONS_COUNT,    BRF6150_SET_MAX_VOICE_CONNECTIONS_COUNT_SHIFT,  NULL,   0 },
};

static const DebugRegValue brf6150_set_power_vector_fields_table_values[] = {
    { "FIRST",  BRF6150_SET_POWER_VECTOR_TABLE_FIRST },
    { "SECOND", BRF6150_SET_POWER_VECTOR_TABLE_SECOND },
    { "BOTH",   BRF6150_SET_POWER_VECTOR_TABLE_BOTH },
};

static const DebugRegField brf6150_set_power_vector_fields[] = {
    { "PROCESS",        BRF6150_SET_POWER_VECTOR_PROCESS,       BRF6150_SET_POWER_VECTOR_PROCESS_SHIFT,     NULL,                                           0 },
    { "TEMPERATURE",    BRF6150_SET_POWER_VECTOR_TEMPERATURE,   BRF6150_SET_POWER_VECTOR_TEMPERATURE_SHIFT, NULL,                                           0 },
    { "VECTOR",         BRF6150_SET_POWER_VECTOR_VECTOR,        BRF6150_SET_POWER_VECTOR_VECTOR_SHIFT,      NULL,                                           0 },
    { "TABLE",          BRF6150_SET_POWER_VECTOR_TABLE,         BRF6150_SET_POWER_VECTOR_TABLE_SHIFT,       brf6150_set_power_vector_fields_table_values,   ARRAY_SIZE(brf6150_set_power_vector_fields_table_values) },
};

static const DebugRegField brf6150_set_max_acl_links_fields[] = {
    { "COUNT",  BRF6150_SET_MAX_ACL_LINKS_COUNT,    BRF6150_SET_MAX_ACL_LINKS_COUNT_SHIFT,  NULL,   0 },
};

static const DebugRegField brf6150_start_vs_lock_fields[] = {
    { "SW_MAJOR",   BRF6150_START_VS_LOCK_SW_MAJOR, BRF6150_START_VS_LOCK_SW_MAJOR_SHIFT,   NULL,   0 },
    { "SW_MINOR",   BRF6150_START_VS_LOCK_SW_MINOR, BRF6150_START_VS_LOCK_SW_MINOR_SHIFT,   NULL,   0 },
};

static const DebugRegField brf6150_set_afh_trigger_params_fields[] = {
    { "WINDOW_A",   BRF6150_SET_AFH_TRIGGER_PARAMS_WINDOW_A,    BRF6150_SET_AFH_TRIGGER_PARAMS_WINDOW_A_SHIFT,  NULL,   0 },
    { "LIMIT_A",    BRF6150_SET_AFH_TRIGGER_PARAMS_LIMIT_A,     BRF6150_SET_AFH_TRIGGER_PARAMS_LIMIT_A_SHIFT,   NULL,   0 },
    { "WINDOW_B",   BRF6150_SET_AFH_TRIGGER_PARAMS_WINDOW_B,    BRF6150_SET_AFH_TRIGGER_PARAMS_WINDOW_B_SHIFT,  NULL,   0 },
    { "LIMIT_B",    BRF6150_SET_AFH_TRIGGER_PARAMS_LIMIT_B,     BRF6150_SET_AFH_TRIGGER_PARAMS_LIMIT_B_SHIFT,   NULL,   0 },
};

static const DebugRegField brf6150_set_acl_free_max_slots_params_fields[] = {
    { "BUDGET",     BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_BUDGET,       BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_BUDGET_SHIFT,     NULL,   0 },
    { "MAX_SLOTS",  BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_MAX_SLOTS,    BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_MAX_SLOTS_SHIFT,  NULL,   0 },
    { "FIRST",      BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_FIRST,        BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS_FIRST_SHIFT,      NULL,   0 },
};

static const DebugRegField brf6150_set_afh_hv1_params_fields[] = {
    { "ENABLE",     BRF6150_SET_AFH_HV1_PARAMS_ENABLE,      BRF6150_SET_AFH_HV1_PARAMS_ENABLE_SHIFT,    NULL,   0 },
    { "SPAN",       BRF6150_SET_AFH_HV1_PARAMS_SPAN,        BRF6150_SET_AFH_HV1_PARAMS_SPAN_SHIFT,      NULL,   0 },
    { "MAX_GOOD",   BRF6150_SET_AFH_HV1_PARAMS_MAX_GOOD,    BRF6150_SET_AFH_HV1_PARAMS_MAX_GOOD_SHIFT,  NULL,   0 },
    { "MARGIN",     BRF6150_SET_AFH_HV1_PARAMS_MARGIN,      BRF6150_SET_AFH_HV1_PARAMS_MARGIN_SHIFT,    NULL,   0 },
};

static const DebugRegField brf6150_read_hw_register_fields[] = {
    { "ADDRESS",    BRF6150_READ_HW_REGISTER_ADDRESS,   BRF6150_READ_HW_REGISTER_ADDRESS_SHIFT, NULL,   0 },
};

static const DebugRegField brf6150_write_hw_register_fields[] = {
    { "ADDRESS",    BRF6150_WRITE_HW_REGISTER_ADDRESS,  BRF6150_WRITE_HW_REGISTER_ADDRESS_SHIFT,    NULL,   0 },
};

static const DebugRegField brf6150_read_memory_fields[] = {
    { "ADDRESS",    BRF6150_READ_MEMORY_ADDRESS,    BRF6150_READ_MEMORY_ADDRESS_SHIFT,  NULL,   0 },
};

static const DebugRegField brf6150_write_memory_fields[] = {
    { "ADDRESS",    BRF6150_WRITE_MEMORY_ADDRESS,   BRF6150_WRITE_MEMORY_ADDRESS_SHIFT, NULL,   0 },
};

static const DebugRegField brf6150_read_memory_block_fields[] = {
    { "ADDRESS",    BRF6150_READ_MEMORY_BLOCK_ADDRESS,  BRF6150_READ_MEMORY_BLOCK_ADDRESS_SHIFT,    NULL,   0 },
};

static const DebugRegField brf6150_write_memory_block_fields[] = {
    { "ADDRESS",    BRF6150_WRITE_MEMORY_BLOCK_ADDRESS, BRF6150_WRITE_MEMORY_BLOCK_ADDRESS_SHIFT,   NULL,   0 },
};

static const DebugRegValue brf6150_set_sleep_mode_fields_sleep_values[] = {
    { "OFF",    BRF6150_SET_SLEEP_MODE_SLEEP_OFF },
    { "ON",     BRF6150_SET_SLEEP_MODE_SLEEP_ON },
};

static const DebugRegValue brf6150_set_sleep_mode_fields_deep_sleep_values[] = {
    { "OFF",    BRF6150_SET_SLEEP_MODE_DEEP_SLEEP_OFF },
    { "ON",     BRF6150_SET_SLEEP_MODE_DEEP_SLEEP_ON },
};

static const DebugRegField brf6150_set_sleep_mode_fields[] = {
    { "SLEEP",      BRF6150_SET_SLEEP_MODE_SLEEP,       BRF6150_SET_SLEEP_MODE_SLEEP_SHIFT,         brf6150_set_sleep_mode_fields_sleep_values,         ARRAY_SIZE(brf6150_set_sleep_mode_fields_sleep_values) },
    { "DEEP_SLEEP", BRF6150_SET_SLEEP_MODE_DEEP_SLEEP,  BRF6150_SET_SLEEP_MODE_DEEP_SLEEP_SHIFT,    brf6150_set_sleep_mode_fields_deep_sleep_values,    ARRAY_SIZE(brf6150_set_sleep_mode_fields_deep_sleep_values) },
};

static const DebugRegField brf6150_read_patch_version_fields[] = {
    { "TRAPS",      BRF6150_READ_PATCH_VERSION_TRAPS,       BRF6150_READ_PATCH_VERSION_TRAPS_SHIFT,     NULL,   0 },
    { "SW_MAJOR",   BRF6150_READ_PATCH_VERSION_SW_MAJOR,    BRF6150_READ_PATCH_VERSION_SW_MAJOR_SHIFT,  NULL,   0 },
    { "SW_MINOR",   BRF6150_READ_PATCH_VERSION_SW_MINOR,    BRF6150_READ_PATCH_VERSION_SW_MINOR_SHIFT,  NULL,   0 },
};

static const DebugRegValue brf6150_set_park_params_fields_unpark_values[] = {
    { "PM_ADDR",    BRF6150_SET_PARK_PARAMS_UNPARK_PM_ADDR },
    { "BD_ADDR",    BRF6150_SET_PARK_PARAMS_UNPARK_BD_ADDR },
};

static const DebugRegField brf6150_set_park_params_fields[] = {
    { "WINDOWS",        BRF6150_SET_PARK_PARAMS_WINDOWS,        BRF6150_SET_PARK_PARAMS_WINDOWS_SHIFT,      NULL,                                           0 },
    { "BEACON_GAP",     BRF6150_SET_PARK_PARAMS_BEACON_GAP,     BRF6150_SET_PARK_PARAMS_BEACON_GAP_SHIFT,   NULL,                                           0 },
    { "WINDOW_SIZE",    BRF6150_SET_PARK_PARAMS_WINDOW_SIZE,    BRF6150_SET_PARK_PARAMS_WINDOW_SIZE_SHIFT,  NULL,                                           0 },
    { "UNPARK",         BRF6150_SET_PARK_PARAMS_UNPARK,         BRF6150_SET_PARK_PARAMS_UNPARK_SHIFT,       brf6150_set_park_params_fields_unpark_values,   ARRAY_SIZE(brf6150_set_park_params_fields_unpark_values) },
};

static const DebugRegField brf6150_update_uart_baud_fields[] = {
    { "BAUD",   BRF6150_UPDATE_UART_BAUD_BAUD,  BRF6150_UPDATE_UART_BAUD_BAUD_SHIFT,    NULL,   0 },
};

static const DebugRegField brf6150_set_afh_rssi_scan_params_fields[] = {
    { "SCAN_COUNT", BRF6150_SET_AFH_RSSI_SCAN_PARAMS_SCAN_COUNT,    BRF6150_SET_AFH_RSSI_SCAN_PARAMS_SCAN_COUNT_SHIFT,  NULL,   0 },
    { "INTERVAL",   BRF6150_SET_AFH_RSSI_SCAN_PARAMS_INTERVAL,      BRF6150_SET_AFH_RSSI_SCAN_PARAMS_INTERVAL_SHIFT,    NULL,   0 },
    { "THRESHOLD",  BRF6150_SET_AFH_RSSI_SCAN_PARAMS_THRESHOLD,     BRF6150_SET_AFH_RSSI_SCAN_PARAMS_THRESHOLD_SHIFT,   NULL,   0 },
};

static const DebugRegField brf6150_set_afh_rssi_pattern_params_fields[] = {
    { "ENABLE",     BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_ENABLE,     BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_ENABLE_SHIFT,   NULL,   0 },
    { "SPAN",       BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_SPAN,       BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_SPAN_SHIFT,     NULL,   0 },
    { "MAX_GOOD",   BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_MAX_GOOD,   BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_MAX_GOOD_SHIFT, NULL,   0 },
    { "MARGIN",     BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_MARGIN,     BRF6150_SET_AFH_RSSI_PATTERN_PARAMS_MARGIN_SHIFT,   NULL,   0 },
};

static const DebugRegValue brf6150_set_auto_hold_fields_mode_values[] = {
    { "OFF",                    BRF6150_SET_AUTO_HOLD_MODE_OFF },
    { "ENABLED",                BRF6150_SET_AUTO_HOLD_MODE_ENABLED },
    { "SINGLE_ACL_WITH_VOICE",  BRF6150_SET_AUTO_HOLD_MODE_SINGLE_ACL_WITH_VOICE },
    { "CENTRAL_ONLY",           BRF6150_SET_AUTO_HOLD_MODE_CENTRAL_ONLY },
};

static const DebugRegField brf6150_set_auto_hold_fields[] = {
    { "MODE",   BRF6150_SET_AUTO_HOLD_MODE, BRF6150_SET_AUTO_HOLD_MODE_SHIFT,   brf6150_set_auto_hold_fields_mode_values,   ARRAY_SIZE(brf6150_set_auto_hold_fields_mode_values) },
};

static const DebugRegField brf6150_write_rf_register_fields[] = {
    { "REGISTER",   BRF6150_WRITE_RF_REGISTER_REGISTER, BRF6150_WRITE_RF_REGISTER_REGISTER_SHIFT,   NULL,   0 },
    { "VALUE",      BRF6150_WRITE_RF_REGISTER_VALUE,    BRF6150_WRITE_RF_REGISTER_VALUE_SHIFT,      NULL,   0 },
};

static const DebugRegField brf6150_goto_address_fields[] = {
    { "ADDRESS",    BRF6150_GOTO_ADDRESS_ADDRESS,   BRF6150_GOTO_ADDRESS_ADDRESS_SHIFT, NULL,   0 },
};

static const DebugRegValue brf6150_set_rf_cal_params_fields_action_values[] = {
    { "KEEP",       BRF6150_SET_RF_CAL_PARAMS_ACTION_KEEP },
    { "DEFAULT",    BRF6150_SET_RF_CAL_PARAMS_ACTION_DEFAULT },
};

static const DebugRegField brf6150_set_rf_cal_params_fields[] = {
    { "ACTION", BRF6150_SET_RF_CAL_PARAMS_ACTION,   BRF6150_SET_RF_CAL_PARAMS_ACTION_SHIFT, brf6150_set_rf_cal_params_fields_action_values, ARRAY_SIZE(brf6150_set_rf_cal_params_fields_action_values) },
};

static const DebugRegValue brf6150_rf_calibration_control_fields_interval_values[] = {
    { "TRIGGER",    BRF6150_RF_CALIBRATION_CONTROL_INTERVAL_TRIGGER },
    { "MASK_ONLY",  BRF6150_RF_CALIBRATION_CONTROL_INTERVAL_MASK_ONLY },
    { "STOP",       BRF6150_RF_CALIBRATION_CONTROL_INTERVAL_STOP },
};

static const DebugRegField brf6150_rf_calibration_control_fields[] = {
    { "INTERVAL",   BRF6150_RF_CALIBRATION_CONTROL_INTERVAL,    BRF6150_RF_CALIBRATION_CONTROL_INTERVAL_SHIFT,  brf6150_rf_calibration_control_fields_interval_values,  ARRAY_SIZE(brf6150_rf_calibration_control_fields_interval_values) },
    { "MASK",       BRF6150_RF_CALIBRATION_CONTROL_MASK,        BRF6150_RF_CALIBRATION_CONTROL_MASK_SHIFT,      NULL,                                                   0 },
    { "KEEP_MASK",  BRF6150_RF_CALIBRATION_CONTROL_KEEP_MASK,   BRF6150_RF_CALIBRATION_CONTROL_KEEP_MASK_SHIFT, NULL,                                                   0 },
};

static const DebugReg brf6150_regs[] = {
    { "PALAU_HCI_OPCODE",               BRF6150_PALAU_HCI_OPCODE,               NULL,                                           0 },
    { "WRITE_BD_ADDR",                  BRF6150_WRITE_BD_ADDR,                  NULL,                                           0 },
    { "SEND_LMP_EXTENDED",              BRF6150_SEND_LMP_EXTENDED,              NULL,                                           0 },
    { "LONG_BUFFERS_MODE",              BRF6150_LONG_BUFFERS_MODE,              NULL,                                           0 },
    { "SET_AFH_CLASSIFICATION_PARAMS",  BRF6150_SET_AFH_CLASSIFICATION_PARAMS,  brf6150_set_afh_classification_params_fields,   ARRAY_SIZE(brf6150_set_afh_classification_params_fields) },
    { "OVERRIDE_POWER",                 BRF6150_OVERRIDE_POWER,                 NULL,                                           0 },
    { "SET_PROTOCOL_MODE",              BRF6150_SET_PROTOCOL_MODE,              NULL,                                           0 },
    { "WRITE_CODEC_CONFIG",             BRF6150_WRITE_CODEC_CONFIG,             brf6150_write_codec_config_fields,              ARRAY_SIZE(brf6150_write_codec_config_fields) },
    { "SET_ACK_THRESHOLD",              BRF6150_SET_ACK_THRESHOLD,              NULL,                                           0 },
    { "SET_RF_PROFILE",                 BRF6150_SET_RF_PROFILE,                 NULL,                                           0 },
    { "SET_SETTLING_TIME",              BRF6150_SET_SETTLING_TIME,              NULL,                                           0 },
    { "RF_CALIBRATION",                 BRF6150_RF_CALIBRATION,                 NULL,                                           0 },
    { "WRITE_I2C_REGISTER",             BRF6150_WRITE_I2C_REGISTER,             NULL,                                           0 },
    { "READ_I2C_REGISTER",              BRF6150_READ_I2C_REGISTER,              NULL,                                           0 },
    { "WRITE_SCO_CONFIG",               BRF6150_WRITE_SCO_CONFIG,               NULL,                                           0 },
    { "READ_SCO_CONFIG",                BRF6150_READ_SCO_CONFIG,                NULL,                                           0 },
    { "SET_POWER_MANAGEMENT",           BRF6150_SET_POWER_MANAGEMENT,           NULL,                                           0 },
    { "READ_CONSUMPTION",               BRF6150_READ_CONSUMPTION,               NULL,                                           0 },
    { "SET_CONSUMPTION_1",              BRF6150_SET_CONSUMPTION_1,              NULL,                                           0 },
    { "CONFIGURE_GIU",                  BRF6150_CONFIGURE_GIU,                  NULL,                                           0 },
    { "SET_PULL_GROUP_1",               BRF6150_SET_PULL_GROUP_1,               NULL,                                           0 },
    { "SET_PULL_GROUP_2",               BRF6150_SET_PULL_GROUP_2,               NULL,                                           0 },
    { "READ_PULL_RESISTORS",            BRF6150_READ_PULL_RESISTORS,            NULL,                                           0 },
    { "RF_BER_SELF_TEST",               BRF6150_RF_BER_SELF_TEST,               NULL,                                           0 },
    { "ENABLE_MLSE",                    BRF6150_ENABLE_MLSE,                    NULL,                                           0 },
    { "SET_MLSE_THRESHOLD",             BRF6150_SET_MLSE_THRESHOLD,             NULL,                                           0 },
    { "SET_XTAL_CURRENT",               BRF6150_SET_XTAL_CURRENT,               NULL,                                           0 },
    { "GET_SYSTEM_STATUS",              BRF6150_GET_SYSTEM_STATUS,              brf6150_get_system_status_fields,               ARRAY_SIZE(brf6150_get_system_status_fields) },
    { "SET_RF_TRIM",                    BRF6150_SET_RF_TRIM,                    NULL,                                           0 },
    { "SET_TEMPERATURE_TRIM",           BRF6150_SET_TEMPERATURE_TRIM,           brf6150_set_temperature_trim_fields,            ARRAY_SIZE(brf6150_set_temperature_trim_fields) },
    { "SET_MLSE_AFC",                   BRF6150_SET_MLSE_AFC,                   NULL,                                           0 },
    { "H5_DEEP_SLEEP",                  BRF6150_H5_DEEP_SLEEP,                  NULL,                                           0 },
    { "H5_PARAMETERS",                  BRF6150_H5_PARAMETERS,                  NULL,                                           0 },
    { "SET_PCM_LOOPBACK",               BRF6150_SET_PCM_LOOPBACK,               NULL,                                           0 },
    { "ENABLE_PCM_LOOPBACK",            BRF6150_ENABLE_PCM_LOOPBACK,            NULL,                                           0 },
    { "CONFIGURE_PIN_ROUTING",          BRF6150_CONFIGURE_PIN_ROUTING,          NULL,                                           0 },
    { "CONFIGURE_0_DBM",                BRF6150_CONFIGURE_0_DBM,                NULL,                                           0 },
    { "SET_SLOT_BUDGET",                BRF6150_SET_SLOT_BUDGET,                brf6150_set_slot_budget_fields,                 ARRAY_SIZE(brf6150_set_slot_budget_fields) },
    { "SET_MIN_SLEEP_TIME",             BRF6150_SET_MIN_SLEEP_TIME,             NULL,                                           0 },
    { "RF_CALIBRATION_2",               BRF6150_RF_CALIBRATION_2,               NULL,                                           0 },
    { "SET_MAX_VOICE_CONNECTIONS",      BRF6150_SET_MAX_VOICE_CONNECTIONS,      brf6150_set_max_voice_connections_fields,       ARRAY_SIZE(brf6150_set_max_voice_connections_fields) },
    { "SET_POWER_VECTOR",               BRF6150_SET_POWER_VECTOR,               brf6150_set_power_vector_fields,                ARRAY_SIZE(brf6150_set_power_vector_fields) },
    { "SET_SELF_TEST_PARAMS",           BRF6150_SET_SELF_TEST_PARAMS,           NULL,                                           0 },
    { "RUN_LONG_SELF_TEST",             BRF6150_RUN_LONG_SELF_TEST,             NULL,                                           0 },
    { "SET_CONSUMPTION_2",              BRF6150_SET_CONSUMPTION_2,              NULL,                                           0 },
    { "SET_MAX_ACL_LINKS",              BRF6150_SET_MAX_ACL_LINKS,              brf6150_set_max_acl_links_fields,               ARRAY_SIZE(brf6150_set_max_acl_links_fields) },
    { "REPORT_FREF_DRIFT",              BRF6150_REPORT_FREF_DRIFT,              NULL,                                           0 },
    { "REPORT_FREF_TEMP",               BRF6150_REPORT_FREF_TEMP,               NULL,                                           0 },
    { "START_VS_LOCK",                  BRF6150_START_VS_LOCK,                  brf6150_start_vs_lock_fields,                   ARRAY_SIZE(brf6150_start_vs_lock_fields) },
    { "STOP_VS_LOCK",                   BRF6150_STOP_VS_LOCK,                   NULL,                                           0 },
    { "HW_RESET",                       BRF6150_HW_RESET,                       NULL,                                           0 },
    { "ROM_CHECKSUM",                   BRF6150_ROM_CHECKSUM,                   NULL,                                           0 },
    { "START_LOCK_PACKAGE",             BRF6150_START_LOCK_PACKAGE,             NULL,                                           0 },
    { "SET_AFH_TRIGGER_PARAMS",         BRF6150_SET_AFH_TRIGGER_PARAMS,         brf6150_set_afh_trigger_params_fields,          ARRAY_SIZE(brf6150_set_afh_trigger_params_fields) },
    { "UART_CONFIGURATION",             BRF6150_UART_CONFIGURATION,             NULL,                                           0 },
    { "SCAN_SYNC_TO_HOST",              BRF6150_SCAN_SYNC_TO_HOST,              NULL,                                           0 },
    { "ADJUST_RF_TRIM",                 BRF6150_ADJUST_RF_TRIM,                 NULL,                                           0 },
    { "SET_CAYMAN_MODE",                BRF6150_SET_CAYMAN_MODE,                NULL,                                           0 },
    { "READ_LINK_STATE",                BRF6150_READ_LINK_STATE,                NULL,                                           0 },
    { "SET_ACL_FREE_MAX_SLOTS_PARAMS",  BRF6150_SET_ACL_FREE_MAX_SLOTS_PARAMS,  brf6150_set_acl_free_max_slots_params_fields,   ARRAY_SIZE(brf6150_set_acl_free_max_slots_params_fields) },
    { "WRITE_POWER_VECTOR",             BRF6150_WRITE_POWER_VECTOR,             NULL,                                           0 },
    { "RESET_PCM_INTERFACE",            BRF6150_RESET_PCM_INTERFACE,            NULL,                                           0 },
    { "SET_AFH_HV1_PARAMS",             BRF6150_SET_AFH_HV1_PARAMS,             brf6150_set_afh_hv1_params_fields,              ARRAY_SIZE(brf6150_set_afh_hv1_params_fields) },
    { "SET_BORNEO_MODE",                BRF6150_SET_BORNEO_MODE,                NULL,                                           0 },
    { "READ_HW_REGISTER",               BRF6150_READ_HW_REGISTER,               brf6150_read_hw_register_fields,                ARRAY_SIZE(brf6150_read_hw_register_fields) },
    { "WRITE_HW_REGISTER",              BRF6150_WRITE_HW_REGISTER,              brf6150_write_hw_register_fields,               ARRAY_SIZE(brf6150_write_hw_register_fields) },
    { "READ_MEMORY",                    BRF6150_READ_MEMORY,                    brf6150_read_memory_fields,                     ARRAY_SIZE(brf6150_read_memory_fields) },
    { "WRITE_MEMORY",                   BRF6150_WRITE_MEMORY,                   brf6150_write_memory_fields,                    ARRAY_SIZE(brf6150_write_memory_fields) },
    { "READ_MEMORY_BLOCK",              BRF6150_READ_MEMORY_BLOCK,              brf6150_read_memory_block_fields,               ARRAY_SIZE(brf6150_read_memory_block_fields) },
    { "WRITE_MEMORY_BLOCK",             BRF6150_WRITE_MEMORY_BLOCK,             brf6150_write_memory_block_fields,              ARRAY_SIZE(brf6150_write_memory_block_fields) },
    { "SET_FREQUENCY_MODE",             BRF6150_SET_FREQUENCY_MODE,             NULL,                                           0 },
    { "GET_FREQUENCY_MODE",             BRF6150_GET_FREQUENCY_MODE,             NULL,                                           0 },
    { "SET_WHITENING_MODE",             BRF6150_SET_WHITENING_MODE,             NULL,                                           0 },
    { "SET_SLEEP_MODE",                 BRF6150_SET_SLEEP_MODE,                 brf6150_set_sleep_mode_fields,                  ARRAY_SIZE(brf6150_set_sleep_mode_fields) },
    { "SET_RX_TIMER",                   BRF6150_SET_RX_TIMER,                   NULL,                                           0 },
    { "SET_LBT",                        BRF6150_SET_LBT,                        NULL,                                           0 },
    { "CONTINUOUS_TX",                  BRF6150_CONTINUOUS_TX,                  NULL,                                           0 },
    { "CONTINUOUS_RX",                  BRF6150_CONTINUOUS_RX,                  NULL,                                           0 },
    { "PACKET_TEST",                    BRF6150_PACKET_TEST,                    NULL,                                           0 },
    { "STOP_RF_TEST",                   BRF6150_STOP_RF_TEST,                   NULL,                                           0 },
    { "SEND_LMP_FRAME",                 BRF6150_SEND_LMP_FRAME,                 NULL,                                           0 },
    { "SET_LM_BYPASS",                  BRF6150_SET_LM_BYPASS,                  NULL,                                           0 },
    { "CONFIGURE_ARM_IO",               BRF6150_CONFIGURE_ARM_IO,               NULL,                                           0 },
    { "WRITE_ARM_IO_PORT",              BRF6150_WRITE_ARM_IO_PORT,              NULL,                                           0 },
    { "READ_ARM_IO_PORT",               BRF6150_READ_ARM_IO_PORT,               NULL,                                           0 },
    { "SET_LINK_POWER",                 BRF6150_SET_LINK_POWER,                 NULL,                                           0 },
    { "READ_PATCH_VERSION",             BRF6150_READ_PATCH_VERSION,             brf6150_read_patch_version_fields,              ARRAY_SIZE(brf6150_read_patch_version_fields) },
    { "SET_LINK_KEY_TYPE",              BRF6150_SET_LINK_KEY_TYPE,              NULL,                                           0 },
    { "GET_ENCRYPTION_KEY_PARAMS",      BRF6150_GET_ENCRYPTION_KEY_PARAMS,      NULL,                                           0 },
    { "SET_ENCRYPTION_KEY_PARAMS",      BRF6150_SET_ENCRYPTION_KEY_PARAMS,      NULL,                                           0 },
    { "SET_SUPPORTED_FEATURES",         BRF6150_SET_SUPPORTED_FEATURES,         NULL,                                           0 },
    { "SET_PARK_PARAMS",                BRF6150_SET_PARK_PARAMS,                brf6150_set_park_params_fields,                 ARRAY_SIZE(brf6150_set_park_params_fields) },
    { "GET_FIXED_PIN_CODE",             BRF6150_GET_FIXED_PIN_CODE,             NULL,                                           0 },
    { "SET_FIXED_PIN_CODE",             BRF6150_SET_FIXED_PIN_CODE,             NULL,                                           0 },
    { "SET_HCID_ACK_PERIOD",            BRF6150_SET_HCID_ACK_PERIOD,            NULL,                                           0 },
    { "SET_BIG_SLEEP_TIMER",            BRF6150_SET_BIG_SLEEP_TIMER,            NULL,                                           0 },
    { "SET_DBG_PINS",                   BRF6150_SET_DBG_PINS,                   NULL,                                           0 },
    { "SET_QOS_INTERVAL",               BRF6150_SET_QOS_INTERVAL,               NULL,                                           0 },
    { "UPDATE_UART_BAUD",               BRF6150_UPDATE_UART_BAUD,               brf6150_update_uart_baud_fields,                ARRAY_SIZE(brf6150_update_uart_baud_fields) },
    { "SELF_TEST_RESULT",               BRF6150_SELF_TEST_RESULT,               NULL,                                           0 },
    { "SET_AFH_MODE",                   BRF6150_SET_AFH_MODE,                   NULL,                                           0 },
    { "SET_CLASSIFICATION_REQ",         BRF6150_SET_CLASSIFICATION_REQ,         NULL,                                           0 },
    { "SUSPEND_DATA_PATH",              BRF6150_SUSPEND_DATA_PATH,              NULL,                                           0 },
    { "SET_AFH_RSSI_SCAN_PARAMS",       BRF6150_SET_AFH_RSSI_SCAN_PARAMS,       brf6150_set_afh_rssi_scan_params_fields,        ARRAY_SIZE(brf6150_set_afh_rssi_scan_params_fields) },
    { "SET_AFH_RSSI_PATTERN_PARAMS",    BRF6150_SET_AFH_RSSI_PATTERN_PARAMS,    brf6150_set_afh_rssi_pattern_params_fields,     ARRAY_SIZE(brf6150_set_afh_rssi_pattern_params_fields) },
    { "SET_AUTO_HOLD",                  BRF6150_SET_AUTO_HOLD,                  brf6150_set_auto_hold_fields,                   ARRAY_SIZE(brf6150_set_auto_hold_fields) },
    { "READ_RF_REGISTER",               BRF6150_READ_RF_REGISTER,               NULL,                                           0 },
    { "WRITE_RF_REGISTER",              BRF6150_WRITE_RF_REGISTER,              brf6150_write_rf_register_fields,               ARRAY_SIZE(brf6150_write_rf_register_fields) },
    { "SET_INQUIRY_SCAN_MODE",          BRF6150_SET_INQUIRY_SCAN_MODE,          NULL,                                           0 },
    { "WRITE_POWER_LEVEL",              BRF6150_WRITE_POWER_LEVEL,              NULL,                                           0 },
    { "MEASURE_CPU_IDLE_TIME",          BRF6150_MEASURE_CPU_IDLE_TIME,          NULL,                                           0 },
    { "ENABLE_PROTOCOL_VIEWER",         BRF6150_ENABLE_PROTOCOL_VIEWER,         NULL,                                           0 },
    { "SET_WAKEUP_TIMER",               BRF6150_SET_WAKEUP_TIMER,               NULL,                                           0 },
    { "CDC_ENABLE",                     BRF6150_CDC_ENABLE,                     NULL,                                           0 },
    { "SET_RF_LINK_TIMER",              BRF6150_SET_RF_LINK_TIMER,              NULL,                                           0 },
    { "GOTO_ADDRESS",                   BRF6150_GOTO_ADDRESS,                   brf6150_goto_address_fields,                    ARRAY_SIZE(brf6150_goto_address_fields) },
    { "I2C_READ_STREAM",                BRF6150_I2C_READ_STREAM,                NULL,                                           0 },
    { "I2C_WRITE_STREAM",               BRF6150_I2C_WRITE_STREAM,               NULL,                                           0 },
    { "SET_RF_PROFILE_PARAMS",          BRF6150_SET_RF_PROFILE_PARAMS,          NULL,                                           0 },
    { "SET_RF_CAL_PARAMS",              BRF6150_SET_RF_CAL_PARAMS,              brf6150_set_rf_cal_params_fields,               ARRAY_SIZE(brf6150_set_rf_cal_params_fields) },
    { "RF_CALIBRATION_CONTROL",         BRF6150_RF_CALIBRATION_CONTROL,         brf6150_rf_calibration_control_fields,          ARRAY_SIZE(brf6150_rf_calibration_control_fields) },
    { "CONFIGURE_ERROR_STATS",          BRF6150_CONFIGURE_ERROR_STATS,          NULL,                                           0 },
    { "READ_ERROR_STATS",               BRF6150_READ_ERROR_STATS,               NULL,                                           0 },
};

const DebugRegs brf6150_debug_regs = {
    .regs = brf6150_regs,
    .count = ARRAY_SIZE(brf6150_regs),
    .reg_size = 1,
    .addr_digits = 4,
};
