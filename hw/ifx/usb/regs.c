#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField usb_ep_enable_low_fields[] = {
    {"ENDPOINTS",   USB_EP_ENABLE_LOW_ENDPOINTS,    USB_EP_ENABLE_LOW_ENDPOINTS_SHIFT,  NULL,   0},
};

static const DebugRegField usb_ep_enable_high_fields[] = {
    {"ENDPOINTS",   USB_EP_ENABLE_HIGH_ENDPOINTS,   USB_EP_ENABLE_HIGH_ENDPOINTS_SHIFT, NULL,   0},
};

static const DebugRegField usb_device_address_fields[] = {
    {"ADDRESS", USB_DEVICE_ADDRESS_ADDRESS, USB_DEVICE_ADDRESS_ADDRESS_SHIFT,   NULL,   0},
    {"ENABLE",  USB_DEVICE_ADDRESS_ENABLE,  USB_DEVICE_ADDRESS_ENABLE_SHIFT,    NULL,   0},
};

static const DebugRegField usb_frame_number_high_fields[] = {
    {"VALUE",   USB_FRAME_NUMBER_HIGH_VALUE,    USB_FRAME_NUMBER_HIGH_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField usb_frame_number_low_fields[] = {
    {"VALUE",   USB_FRAME_NUMBER_LOW_VALUE, USB_FRAME_NUMBER_LOW_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usb_control_fields[] = {
    {"ENABLE",  USB_CONTROL_ENABLE, USB_CONTROL_ENABLE_SHIFT,   NULL,   0},
};

static const DebugRegField usb_setup_packet_fields[] = {
    {"DATA",    USB_SETUP_PACKET_DATA,  USB_SETUP_PACKET_DATA_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_config_fields[] = {
    {"ZLP",     USB_EP_CONFIG_ZLP,      USB_EP_CONFIG_ZLP_SHIFT,        NULL,   0},
    {"ISO",     USB_EP_CONFIG_ISO,      USB_EP_CONFIG_ISO_SHIFT,        NULL,   0},
    {"CONTROL", USB_EP_CONFIG_CONTROL,  USB_EP_CONFIG_CONTROL_SHIFT,    NULL,   0},
    {"IN",      USB_EP_CONFIG_IN,       USB_EP_CONFIG_IN_SHIFT,         NULL,   0},
    {"TOGGLE",  USB_EP_CONFIG_TOGGLE,   USB_EP_CONFIG_TOGGLE_SHIFT,     NULL,   0},
    {"NAK",     USB_EP_CONFIG_NAK,      USB_EP_CONFIG_NAK_SHIFT,        NULL,   0},
    {"STALL",   USB_EP_CONFIG_STALL,    USB_EP_CONFIG_STALL_SHIFT,      NULL,   0},
    {"SETUP",   USB_EP_CONFIG_SETUP,    USB_EP_CONFIG_SETUP_SHIFT,      NULL,   0},
};

static const DebugRegField usb_ep_max_packet_high_fields[] = {
    {"VALUE",   USB_EP_MAX_PACKET_HIGH_VALUE,   USB_EP_MAX_PACKET_HIGH_VALUE_SHIFT, NULL,   0},
};

static const DebugRegField usb_ep_max_packet_low_fields[] = {
    {"VALUE",   USB_EP_MAX_PACKET_LOW_VALUE,    USB_EP_MAX_PACKET_LOW_VALUE_SHIFT,  NULL,   0},
};

static const DebugRegField usb_global_int_status_fields[] = {
    {"SOF",             USB_GLOBAL_INT_STATUS_SOF,              USB_GLOBAL_INT_STATUS_SOF_SHIFT,            NULL,   0},
    {"EP0_OUT",         USB_GLOBAL_INT_STATUS_EP0_OUT,          USB_GLOBAL_INT_STATUS_EP0_OUT_SHIFT,        NULL,   0},
    {"EP0_IN",          USB_GLOBAL_INT_STATUS_EP0_IN,           USB_GLOBAL_INT_STATUS_EP0_IN_SHIFT,         NULL,   0},
    {"DMA0",            USB_GLOBAL_INT_STATUS_DMA0,             USB_GLOBAL_INT_STATUS_DMA0_SHIFT,           NULL,   0},
    {"DMA1",            USB_GLOBAL_INT_STATUS_DMA1,             USB_GLOBAL_INT_STATUS_DMA1_SHIFT,           NULL,   0},
    {"EVENT",           USB_GLOBAL_INT_STATUS_EVENT,            USB_GLOBAL_INT_STATUS_EVENT_SHIFT,          NULL,   0},
    {"EP_READY_LOW",    USB_GLOBAL_INT_STATUS_EP_READY_LOW,     USB_GLOBAL_INT_STATUS_EP_READY_LOW_SHIFT,   NULL,   0},
    {"EP_READY_HIGH",   USB_GLOBAL_INT_STATUS_EP_READY_HIGH,    USB_GLOBAL_INT_STATUS_EP_READY_HIGH_SHIFT,  NULL,   0},
};

static const DebugRegField usb_global_int_enable_fields[] = {
    {"EP0_OUT",         USB_GLOBAL_INT_ENABLE_EP0_OUT,          USB_GLOBAL_INT_ENABLE_EP0_OUT_SHIFT,        NULL,   0},
    {"EP0_IN",          USB_GLOBAL_INT_ENABLE_EP0_IN,           USB_GLOBAL_INT_ENABLE_EP0_IN_SHIFT,         NULL,   0},
    {"EVENT",           USB_GLOBAL_INT_ENABLE_EVENT,            USB_GLOBAL_INT_ENABLE_EVENT_SHIFT,          NULL,   0},
    {"EP_READY_LOW",    USB_GLOBAL_INT_ENABLE_EP_READY_LOW,     USB_GLOBAL_INT_ENABLE_EP_READY_LOW_SHIFT,   NULL,   0},
    {"EP_READY_HIGH",   USB_GLOBAL_INT_ENABLE_EP_READY_HIGH,    USB_GLOBAL_INT_ENABLE_EP_READY_HIGH_SHIFT,  NULL,   0},
};

static const DebugRegField usb_dma0_int_status_fields[] = {
    {"SOURCES", USB_DMA0_INT_STATUS_SOURCES,    USB_DMA0_INT_STATUS_SOURCES_SHIFT,  NULL,   0},
};

static const DebugRegField usb_dma0_int_enable_fields[] = {
    {"SOURCES", USB_DMA0_INT_ENABLE_SOURCES,    USB_DMA0_INT_ENABLE_SOURCES_SHIFT,  NULL,   0},
};

static const DebugRegField usb_dma1_int_status_fields[] = {
    {"SOURCES", USB_DMA1_INT_STATUS_SOURCES,    USB_DMA1_INT_STATUS_SOURCES_SHIFT,  NULL,   0},
};

static const DebugRegField usb_dma1_int_enable_fields[] = {
    {"SOURCES", USB_DMA1_INT_ENABLE_SOURCES,    USB_DMA1_INT_ENABLE_SOURCES_SHIFT,  NULL,   0},
};

static const DebugRegField usb_event_int_status_fields[] = {
    {"WAKEUP_DONE",     USB_EVENT_INT_STATUS_WAKEUP_DONE,   USB_EVENT_INT_STATUS_WAKEUP_DONE_SHIFT,     NULL,   0},
    {"SUSPEND",         USB_EVENT_INT_STATUS_SUSPEND,       USB_EVENT_INT_STATUS_SUSPEND_SHIFT,         NULL,   0},
    {"IDLE",            USB_EVENT_INT_STATUS_IDLE,          USB_EVENT_INT_STATUS_IDLE_SHIFT,            NULL,   0},
    {"RESET",           USB_EVENT_INT_STATUS_RESET,         USB_EVENT_INT_STATUS_RESET_SHIFT,           NULL,   0},
    {"RESUME",          USB_EVENT_INT_STATUS_RESUME,        USB_EVENT_INT_STATUS_RESUME_SHIFT,          NULL,   0},
    {"SETUP",           USB_EVENT_INT_STATUS_SETUP,         USB_EVENT_INT_STATUS_SETUP_SHIFT,           NULL,   0},
    {"EP_DONE_LOW",     USB_EVENT_INT_STATUS_EP_DONE_LOW,   USB_EVENT_INT_STATUS_EP_DONE_LOW_SHIFT,     NULL,   0},
    {"EP_DONE_HIGH",    USB_EVENT_INT_STATUS_EP_DONE_HIGH,  USB_EVENT_INT_STATUS_EP_DONE_HIGH_SHIFT,    NULL,   0},
};

static const DebugRegField usb_event_int_enable_fields[] = {
    {"WAKEUP_DONE",     USB_EVENT_INT_ENABLE_WAKEUP_DONE,   USB_EVENT_INT_ENABLE_WAKEUP_DONE_SHIFT,     NULL,   0},
    {"SUSPEND",         USB_EVENT_INT_ENABLE_SUSPEND,       USB_EVENT_INT_ENABLE_SUSPEND_SHIFT,         NULL,   0},
    {"IDLE",            USB_EVENT_INT_ENABLE_IDLE,          USB_EVENT_INT_ENABLE_IDLE_SHIFT,            NULL,   0},
    {"RESET",           USB_EVENT_INT_ENABLE_RESET,         USB_EVENT_INT_ENABLE_RESET_SHIFT,           NULL,   0},
    {"RESUME",          USB_EVENT_INT_ENABLE_RESUME,        USB_EVENT_INT_ENABLE_RESUME_SHIFT,          NULL,   0},
    {"SETUP",           USB_EVENT_INT_ENABLE_SETUP,         USB_EVENT_INT_ENABLE_SETUP_SHIFT,           NULL,   0},
    {"EP_DONE_LOW",     USB_EVENT_INT_ENABLE_EP_DONE_LOW,   USB_EVENT_INT_ENABLE_EP_DONE_LOW_SHIFT,     NULL,   0},
    {"EP_DONE_HIGH",    USB_EVENT_INT_ENABLE_EP_DONE_HIGH,  USB_EVENT_INT_ENABLE_EP_DONE_HIGH_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_ready_int_status_low_fields[] = {
    {"ENDPOINTS",   USB_EP_READY_INT_STATUS_LOW_ENDPOINTS,  USB_EP_READY_INT_STATUS_LOW_ENDPOINTS_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_ready_int_enable_low_fields[] = {
    {"ENDPOINTS",   USB_EP_READY_INT_ENABLE_LOW_ENDPOINTS,  USB_EP_READY_INT_ENABLE_LOW_ENDPOINTS_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_ready_int_status_high_fields[] = {
    {"ENDPOINTS",   USB_EP_READY_INT_STATUS_HIGH_ENDPOINTS, USB_EP_READY_INT_STATUS_HIGH_ENDPOINTS_SHIFT,   NULL,   0},
};

static const DebugRegField usb_ep_ready_int_enable_high_fields[] = {
    {"ENDPOINTS",   USB_EP_READY_INT_ENABLE_HIGH_ENDPOINTS, USB_EP_READY_INT_ENABLE_HIGH_ENDPOINTS_SHIFT,   NULL,   0},
};

static const DebugRegField usb_ep_done_int_status_low_fields[] = {
    {"ENDPOINTS",   USB_EP_DONE_INT_STATUS_LOW_ENDPOINTS,   USB_EP_DONE_INT_STATUS_LOW_ENDPOINTS_SHIFT, NULL,   0},
};

static const DebugRegField usb_ep_done_int_enable_low_fields[] = {
    {"ENDPOINTS",   USB_EP_DONE_INT_ENABLE_LOW_ENDPOINTS,   USB_EP_DONE_INT_ENABLE_LOW_ENDPOINTS_SHIFT, NULL,   0},
};

static const DebugRegField usb_ep_done_int_status_high_fields[] = {
    {"ENDPOINTS",   USB_EP_DONE_INT_STATUS_HIGH_ENDPOINTS,  USB_EP_DONE_INT_STATUS_HIGH_ENDPOINTS_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_done_int_enable_high_fields[] = {
    {"ENDPOINTS",   USB_EP_DONE_INT_ENABLE_HIGH_ENDPOINTS,  USB_EP_DONE_INT_ENABLE_HIGH_ENDPOINTS_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_data_fields[] = {
    {"DATA",    USB_EP_DATA_DATA,   USB_EP_DATA_DATA_SHIFT, NULL,   0},
};

static const DebugRegField usb_ep_control_fields[] = {
    {"FLUSH",       USB_EP_CONTROL_FLUSH,       USB_EP_CONTROL_FLUSH_SHIFT,         NULL,   0},
    {"ARM",         USB_EP_CONTROL_ARM,         USB_EP_CONTROL_ARM_SHIFT,           NULL,   0},
    {"COMMIT",      USB_EP_CONTROL_COMMIT,      USB_EP_CONTROL_COMMIT_SHIFT,        NULL,   0},
    {"IN_ENABLE",   USB_EP_CONTROL_IN_ENABLE,   USB_EP_CONTROL_IN_ENABLE_SHIFT,     NULL,   0},
    {"OUT_ENABLE",  USB_EP_CONTROL_OUT_ENABLE,  USB_EP_CONTROL_OUT_ENABLE_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep_count_low_fields[] = {
    {"VALUE",   USB_EP_COUNT_LOW_VALUE, USB_EP_COUNT_LOW_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usb_ep_count_high_fields[] = {
    {"VALUE",       USB_EP_COUNT_HIGH_VALUE,        USB_EP_COUNT_HIGH_VALUE_SHIFT,      NULL,   0},
    {"ARMED",       USB_EP_COUNT_HIGH_ARMED,        USB_EP_COUNT_HIGH_ARMED_SHIFT,      NULL,   0},
    {"LOW_LEVEL",   USB_EP_COUNT_HIGH_LOW_LEVEL,    USB_EP_COUNT_HIGH_LOW_LEVEL_SHIFT,  NULL,   0},
    {"HIGH_LEVEL",  USB_EP_COUNT_HIGH_HIGH_LEVEL,   USB_EP_COUNT_HIGH_HIGH_LEVEL_SHIFT, NULL,   0},
    {"EMPTY",       USB_EP_COUNT_HIGH_EMPTY,        USB_EP_COUNT_HIGH_EMPTY_SHIFT,      NULL,   0},
    {"FULL",        USB_EP_COUNT_HIGH_FULL,         USB_EP_COUNT_HIGH_FULL_SHIFT,       NULL,   0},
};

static const DebugRegValue usb_usb_phy_control_line_state_values[] = {
    {"SE0", USB_PHY_CONTROL_LINE_STATE_SE0},
    {"J",   USB_PHY_CONTROL_LINE_STATE_J},
    {"K",   USB_PHY_CONTROL_LINE_STATE_K},
};

static const DebugRegField usb_phy_control_fields[] = {
    {"SUSPEND",         USB_PHY_CONTROL_SUSPEND,        USB_PHY_CONTROL_SUSPEND_SHIFT,          NULL,                                   0},
    {"WAKEUP_STARTED",  USB_PHY_CONTROL_WAKEUP_STARTED, USB_PHY_CONTROL_WAKEUP_STARTED_SHIFT,   NULL,                                   0},
    {"LINE_STATE",      USB_PHY_CONTROL_LINE_STATE,     USB_PHY_CONTROL_LINE_STATE_SHIFT,       usb_usb_phy_control_line_state_values,  ARRAY_SIZE(usb_usb_phy_control_line_state_values)},
    {"RESUME",          USB_PHY_CONTROL_RESUME,         USB_PHY_CONTROL_RESUME_SHIFT,           NULL,                                   0},
};

static const DebugRegField usb_ep_fifo_start_fields[] = {
    {"START",   USB_EP_FIFO_START_START,    USB_EP_FIFO_START_START_SHIFT,  NULL,   0},
};

static const DebugRegField usb_ep_fifo_size_fields[] = {
    {"SIZE",    USB_EP_FIFO_SIZE_SIZE,  USB_EP_FIFO_SIZE_SIZE_SHIFT,    NULL,   0},
};

static const DebugRegValue usb_usb_dma_threshold_in_values[] = {
    {"DISABLED",    USB_DMA_THRESHOLD_IN_DISABLED},
    {"BYTES_1",     USB_DMA_THRESHOLD_IN_BYTES_1},
    {"BYTES_2",     USB_DMA_THRESHOLD_IN_BYTES_2},
    {"BYTES_4",     USB_DMA_THRESHOLD_IN_BYTES_4},
    {"BYTES_8",     USB_DMA_THRESHOLD_IN_BYTES_8},
    {"BYTES_16",    USB_DMA_THRESHOLD_IN_BYTES_16},
    {"BYTES_32",    USB_DMA_THRESHOLD_IN_BYTES_32},
    {"BYTES_64",    USB_DMA_THRESHOLD_IN_BYTES_64},
};

static const DebugRegValue usb_usb_dma_threshold_out_values[] = {
    {"DISABLED",    USB_DMA_THRESHOLD_OUT_DISABLED},
    {"BYTES_1",     USB_DMA_THRESHOLD_OUT_BYTES_1},
    {"BYTES_2",     USB_DMA_THRESHOLD_OUT_BYTES_2},
    {"BYTES_4",     USB_DMA_THRESHOLD_OUT_BYTES_4},
    {"BYTES_8",     USB_DMA_THRESHOLD_OUT_BYTES_8},
    {"BYTES_16",    USB_DMA_THRESHOLD_OUT_BYTES_16},
    {"BYTES_32",    USB_DMA_THRESHOLD_OUT_BYTES_32},
    {"BYTES_64",    USB_DMA_THRESHOLD_OUT_BYTES_64},
};

static const DebugRegField usb_dma_threshold_fields[] = {
    {"IN",  USB_DMA_THRESHOLD_IN,   USB_DMA_THRESHOLD_IN_SHIFT,     usb_usb_dma_threshold_in_values,    ARRAY_SIZE(usb_usb_dma_threshold_in_values)},
    {"OUT", USB_DMA_THRESHOLD_OUT,  USB_DMA_THRESHOLD_OUT_SHIFT,    usb_usb_dma_threshold_out_values,   ARRAY_SIZE(usb_usb_dma_threshold_out_values)},
};

static const DebugRegField usb_frame_number_fields[] = {
    {"LOW_BITS",    USB_FRAME_NUMBER_LOW_BITS,  USB_FRAME_NUMBER_LOW_BITS_SHIFT,    NULL,   0},
    {"HIGH_BITS",   USB_FRAME_NUMBER_HIGH_BITS, USB_FRAME_NUMBER_HIGH_BITS_SHIFT,   NULL,   0},
};

static const DebugRegField usb_global_event_int_status_fields[] = {
    {"GLOBAL",  USB_GLOBAL_EVENT_INT_STATUS_GLOBAL, USB_GLOBAL_EVENT_INT_STATUS_GLOBAL_SHIFT,   NULL,   0},
    {"EVENT",   USB_GLOBAL_EVENT_INT_STATUS_EVENT,  USB_GLOBAL_EVENT_INT_STATUS_EVENT_SHIFT,    NULL,   0},
};

static const DebugRegField usb_dma_ep_ready_int_status_fields[] = {
    {"DMA0",            USB_DMA_EP_READY_INT_STATUS_DMA0,           USB_DMA_EP_READY_INT_STATUS_DMA0_SHIFT,         NULL,   0},
    {"DMA1",            USB_DMA_EP_READY_INT_STATUS_DMA1,           USB_DMA_EP_READY_INT_STATUS_DMA1_SHIFT,         NULL,   0},
    {"EP_READY_LOW",    USB_DMA_EP_READY_INT_STATUS_EP_READY_LOW,   USB_DMA_EP_READY_INT_STATUS_EP_READY_LOW_SHIFT, NULL,   0},
};

static const DebugRegField usb_global_event_ep_done_int_enable_fields[] = {
    {"GLOBAL",          USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_GLOBAL,         USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_GLOBAL_SHIFT,       NULL,   0},
    {"EVENT",           USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EVENT,          USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EVENT_SHIFT,        NULL,   0},
    {"EP_DONE_LOW",     USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_LOW,    USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_LOW_SHIFT,  NULL,   0},
    {"EP_DONE_HIGH",    USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_HIGH,   USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_HIGH_SHIFT, NULL,   0},
};

static const DebugRegField usb_dma_ep_ready_int_enable_fields[] = {
    {"DMA0",            USB_DMA_EP_READY_INT_ENABLE_DMA0,           USB_DMA_EP_READY_INT_ENABLE_DMA0_SHIFT,             NULL,   0},
    {"DMA1",            USB_DMA_EP_READY_INT_ENABLE_DMA1,           USB_DMA_EP_READY_INT_ENABLE_DMA1_SHIFT,             NULL,   0},
    {"EP_READY_LOW",    USB_DMA_EP_READY_INT_ENABLE_EP_READY_LOW,   USB_DMA_EP_READY_INT_ENABLE_EP_READY_LOW_SHIFT,     NULL,   0},
    {"EP_READY_HIGH",   USB_DMA_EP_READY_INT_ENABLE_EP_READY_HIGH,  USB_DMA_EP_READY_INT_ENABLE_EP_READY_HIGH_SHIFT,    NULL,   0},
};

static const DebugRegField usb_ep0_count_fields[] = {
    {"OUT", USB_EP0_COUNT_OUT,  USB_EP0_COUNT_OUT_SHIFT,    NULL,   0},
    {"IN",  USB_EP0_COUNT_IN,   USB_EP0_COUNT_IN_SHIFT,     NULL,   0},
};

static const DebugRegField usb_ep_count_fields[] = {
    {"VALUE",   USB_EP_COUNT_VALUE, USB_EP_COUNT_VALUE_SHIFT,   NULL,   0},
};

static const DebugRegField usb_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField usb_cfg_fields[] = {
    {"PHY_ENABLE",      USB_CFG_PHY_ENABLE,     USB_CFG_PHY_ENABLE_SHIFT,   NULL,   0},
    {"DRIVE_ENABLE",    USB_CFG_DRIVE_ENABLE,   USB_CFG_DRIVE_ENABLE_SHIFT, NULL,   0},
};

static const DebugRegField usb_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugReg usb_regs[] = {
    {"EP_ENABLE_LOW",                   USB_EP_ENABLE_LOW,                      usb_ep_enable_low_fields,                   ARRAY_SIZE(usb_ep_enable_low_fields)},
    {"EP_ENABLE_HIGH",                  USB_EP_ENABLE_HIGH,                     usb_ep_enable_high_fields,                  ARRAY_SIZE(usb_ep_enable_high_fields)},
    {"DEVICE_ADDRESS",                  USB_DEVICE_ADDRESS,                     usb_device_address_fields,                  ARRAY_SIZE(usb_device_address_fields)},
    {"FRAME_NUMBER_HIGH",               USB_FRAME_NUMBER_HIGH,                  usb_frame_number_high_fields,               ARRAY_SIZE(usb_frame_number_high_fields)},
    {"FRAME_NUMBER_LOW",                USB_FRAME_NUMBER_LOW,                   usb_frame_number_low_fields,                ARRAY_SIZE(usb_frame_number_low_fields)},
    {"CONTROL",                         USB_CONTROL,                            usb_control_fields,                         ARRAY_SIZE(usb_control_fields)},
    {"SETUP_PACKET0",                   USB_SETUP_PACKET0,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET1",                   USB_SETUP_PACKET1,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET2",                   USB_SETUP_PACKET2,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET3",                   USB_SETUP_PACKET3,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET4",                   USB_SETUP_PACKET4,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET5",                   USB_SETUP_PACKET5,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET6",                   USB_SETUP_PACKET6,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"SETUP_PACKET7",                   USB_SETUP_PACKET7,                      usb_setup_packet_fields,                    ARRAY_SIZE(usb_setup_packet_fields)},
    {"EP_CONFIG0",                      USB_EP_CONFIG0,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG1",                      USB_EP_CONFIG1,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG2",                      USB_EP_CONFIG2,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG3",                      USB_EP_CONFIG3,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG4",                      USB_EP_CONFIG4,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG5",                      USB_EP_CONFIG5,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG6",                      USB_EP_CONFIG6,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG7",                      USB_EP_CONFIG7,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG8",                      USB_EP_CONFIG8,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG9",                      USB_EP_CONFIG9,                         usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG10",                     USB_EP_CONFIG10,                        usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_CONFIG11",                     USB_EP_CONFIG11,                        usb_ep_config_fields,                       ARRAY_SIZE(usb_ep_config_fields)},
    {"EP_MAX_PACKET_HIGH0",             USB_EP_MAX_PACKET_HIGH0,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH1",             USB_EP_MAX_PACKET_HIGH1,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH2",             USB_EP_MAX_PACKET_HIGH2,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH3",             USB_EP_MAX_PACKET_HIGH3,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH4",             USB_EP_MAX_PACKET_HIGH4,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH5",             USB_EP_MAX_PACKET_HIGH5,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH6",             USB_EP_MAX_PACKET_HIGH6,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH7",             USB_EP_MAX_PACKET_HIGH7,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH8",             USB_EP_MAX_PACKET_HIGH8,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH9",             USB_EP_MAX_PACKET_HIGH9,                usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_HIGH10",            USB_EP_MAX_PACKET_HIGH10,               usb_ep_max_packet_high_fields,              ARRAY_SIZE(usb_ep_max_packet_high_fields)},
    {"EP_MAX_PACKET_LOW0",              USB_EP_MAX_PACKET_LOW0,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW1",              USB_EP_MAX_PACKET_LOW1,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW2",              USB_EP_MAX_PACKET_LOW2,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW3",              USB_EP_MAX_PACKET_LOW3,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW4",              USB_EP_MAX_PACKET_LOW4,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW5",              USB_EP_MAX_PACKET_LOW5,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW6",              USB_EP_MAX_PACKET_LOW6,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW7",              USB_EP_MAX_PACKET_LOW7,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW8",              USB_EP_MAX_PACKET_LOW8,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW9",              USB_EP_MAX_PACKET_LOW9,                 usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"EP_MAX_PACKET_LOW10",             USB_EP_MAX_PACKET_LOW10,                usb_ep_max_packet_low_fields,               ARRAY_SIZE(usb_ep_max_packet_low_fields)},
    {"GLOBAL_INT_STATUS",               USB_GLOBAL_INT_STATUS,                  usb_global_int_status_fields,               ARRAY_SIZE(usb_global_int_status_fields)},
    {"GLOBAL_INT_ENABLE",               USB_GLOBAL_INT_ENABLE,                  usb_global_int_enable_fields,               ARRAY_SIZE(usb_global_int_enable_fields)},
    {"DMA0_INT_STATUS",                 USB_DMA0_INT_STATUS,                    usb_dma0_int_status_fields,                 ARRAY_SIZE(usb_dma0_int_status_fields)},
    {"DMA0_INT_ENABLE",                 USB_DMA0_INT_ENABLE,                    usb_dma0_int_enable_fields,                 ARRAY_SIZE(usb_dma0_int_enable_fields)},
    {"DMA1_INT_STATUS",                 USB_DMA1_INT_STATUS,                    usb_dma1_int_status_fields,                 ARRAY_SIZE(usb_dma1_int_status_fields)},
    {"DMA1_INT_ENABLE",                 USB_DMA1_INT_ENABLE,                    usb_dma1_int_enable_fields,                 ARRAY_SIZE(usb_dma1_int_enable_fields)},
    {"EVENT_INT_STATUS",                USB_EVENT_INT_STATUS,                   usb_event_int_status_fields,                ARRAY_SIZE(usb_event_int_status_fields)},
    {"EVENT_INT_ENABLE",                USB_EVENT_INT_ENABLE,                   usb_event_int_enable_fields,                ARRAY_SIZE(usb_event_int_enable_fields)},
    {"EP_READY_INT_STATUS_LOW",         USB_EP_READY_INT_STATUS_LOW,            usb_ep_ready_int_status_low_fields,         ARRAY_SIZE(usb_ep_ready_int_status_low_fields)},
    {"EP_READY_INT_ENABLE_LOW",         USB_EP_READY_INT_ENABLE_LOW,            usb_ep_ready_int_enable_low_fields,         ARRAY_SIZE(usb_ep_ready_int_enable_low_fields)},
    {"EP_READY_INT_STATUS_HIGH",        USB_EP_READY_INT_STATUS_HIGH,           usb_ep_ready_int_status_high_fields,        ARRAY_SIZE(usb_ep_ready_int_status_high_fields)},
    {"EP_READY_INT_ENABLE_HIGH",        USB_EP_READY_INT_ENABLE_HIGH,           usb_ep_ready_int_enable_high_fields,        ARRAY_SIZE(usb_ep_ready_int_enable_high_fields)},
    {"EP_DONE_INT_STATUS_LOW",          USB_EP_DONE_INT_STATUS_LOW,             usb_ep_done_int_status_low_fields,          ARRAY_SIZE(usb_ep_done_int_status_low_fields)},
    {"EP_DONE_INT_ENABLE_LOW",          USB_EP_DONE_INT_ENABLE_LOW,             usb_ep_done_int_enable_low_fields,          ARRAY_SIZE(usb_ep_done_int_enable_low_fields)},
    {"EP_DONE_INT_STATUS_HIGH",         USB_EP_DONE_INT_STATUS_HIGH,            usb_ep_done_int_status_high_fields,         ARRAY_SIZE(usb_ep_done_int_status_high_fields)},
    {"EP_DONE_INT_ENABLE_HIGH",         USB_EP_DONE_INT_ENABLE_HIGH,            usb_ep_done_int_enable_high_fields,         ARRAY_SIZE(usb_ep_done_int_enable_high_fields)},
    {"EP_DATA0",                        USB_EP_DATA0,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA1",                        USB_EP_DATA1,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA2",                        USB_EP_DATA2,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA3",                        USB_EP_DATA3,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA4",                        USB_EP_DATA4,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA5",                        USB_EP_DATA5,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA6",                        USB_EP_DATA6,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA7",                        USB_EP_DATA7,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA8",                        USB_EP_DATA8,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA9",                        USB_EP_DATA9,                           usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA10",                       USB_EP_DATA10,                          usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_DATA11",                       USB_EP_DATA11,                          usb_ep_data_fields,                         ARRAY_SIZE(usb_ep_data_fields)},
    {"EP_CONTROL0",                     USB_EP_CONTROL0,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL1",                     USB_EP_CONTROL1,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL2",                     USB_EP_CONTROL2,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL3",                     USB_EP_CONTROL3,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL4",                     USB_EP_CONTROL4,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL5",                     USB_EP_CONTROL5,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL6",                     USB_EP_CONTROL6,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL7",                     USB_EP_CONTROL7,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL8",                     USB_EP_CONTROL8,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL9",                     USB_EP_CONTROL9,                        usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL10",                    USB_EP_CONTROL10,                       usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_CONTROL11",                    USB_EP_CONTROL11,                       usb_ep_control_fields,                      ARRAY_SIZE(usb_ep_control_fields)},
    {"EP_COUNT_LOW0",                   USB_EP_COUNT_LOW0,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW1",                   USB_EP_COUNT_LOW1,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW2",                   USB_EP_COUNT_LOW2,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW3",                   USB_EP_COUNT_LOW3,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW4",                   USB_EP_COUNT_LOW4,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW5",                   USB_EP_COUNT_LOW5,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW6",                   USB_EP_COUNT_LOW6,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW7",                   USB_EP_COUNT_LOW7,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW8",                   USB_EP_COUNT_LOW8,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW9",                   USB_EP_COUNT_LOW9,                      usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW10",                  USB_EP_COUNT_LOW10,                     usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_LOW11",                  USB_EP_COUNT_LOW11,                     usb_ep_count_low_fields,                    ARRAY_SIZE(usb_ep_count_low_fields)},
    {"EP_COUNT_HIGH0",                  USB_EP_COUNT_HIGH0,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH1",                  USB_EP_COUNT_HIGH1,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH2",                  USB_EP_COUNT_HIGH2,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH3",                  USB_EP_COUNT_HIGH3,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH4",                  USB_EP_COUNT_HIGH4,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH5",                  USB_EP_COUNT_HIGH5,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH6",                  USB_EP_COUNT_HIGH6,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH7",                  USB_EP_COUNT_HIGH7,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH8",                  USB_EP_COUNT_HIGH8,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH9",                  USB_EP_COUNT_HIGH9,                     usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH10",                 USB_EP_COUNT_HIGH10,                    usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"EP_COUNT_HIGH11",                 USB_EP_COUNT_HIGH11,                    usb_ep_count_high_fields,                   ARRAY_SIZE(usb_ep_count_high_fields)},
    {"PHY_CONTROL",                     USB_PHY_CONTROL,                        usb_phy_control_fields,                     ARRAY_SIZE(usb_phy_control_fields)},
    {"EP_FIFO_START0",                  USB_EP_FIFO_START0,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START1",                  USB_EP_FIFO_START1,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START2",                  USB_EP_FIFO_START2,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START3",                  USB_EP_FIFO_START3,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START4",                  USB_EP_FIFO_START4,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START5",                  USB_EP_FIFO_START5,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START6",                  USB_EP_FIFO_START6,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START7",                  USB_EP_FIFO_START7,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START8",                  USB_EP_FIFO_START8,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START9",                  USB_EP_FIFO_START9,                     usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_START10",                 USB_EP_FIFO_START10,                    usb_ep_fifo_start_fields,                   ARRAY_SIZE(usb_ep_fifo_start_fields)},
    {"EP_FIFO_SIZE0",                   USB_EP_FIFO_SIZE0,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE1",                   USB_EP_FIFO_SIZE1,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE2",                   USB_EP_FIFO_SIZE2,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE3",                   USB_EP_FIFO_SIZE3,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE4",                   USB_EP_FIFO_SIZE4,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE5",                   USB_EP_FIFO_SIZE5,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE6",                   USB_EP_FIFO_SIZE6,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE7",                   USB_EP_FIFO_SIZE7,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE8",                   USB_EP_FIFO_SIZE8,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE9",                   USB_EP_FIFO_SIZE9,                      usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"EP_FIFO_SIZE10",                  USB_EP_FIFO_SIZE10,                     usb_ep_fifo_size_fields,                    ARRAY_SIZE(usb_ep_fifo_size_fields)},
    {"DMA_THRESHOLD0",                  USB_DMA_THRESHOLD0,                     usb_dma_threshold_fields,                   ARRAY_SIZE(usb_dma_threshold_fields)},
    {"DMA_THRESHOLD1",                  USB_DMA_THRESHOLD1,                     usb_dma_threshold_fields,                   ARRAY_SIZE(usb_dma_threshold_fields)},
    {"FRAME_NUMBER",                    USB_FRAME_NUMBER,                       usb_frame_number_fields,                    ARRAY_SIZE(usb_frame_number_fields)},
    {"GLOBAL_EVENT_INT_STATUS",         USB_GLOBAL_EVENT_INT_STATUS,            usb_global_event_int_status_fields,         ARRAY_SIZE(usb_global_event_int_status_fields)},
    {"DMA_EP_READY_INT_STATUS",         USB_DMA_EP_READY_INT_STATUS,            usb_dma_ep_ready_int_status_fields,         ARRAY_SIZE(usb_dma_ep_ready_int_status_fields)},
    {"GLOBAL_EVENT_EP_DONE_INT_ENABLE", USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE,    usb_global_event_ep_done_int_enable_fields, ARRAY_SIZE(usb_global_event_ep_done_int_enable_fields)},
    {"DMA_EP_READY_INT_ENABLE",         USB_DMA_EP_READY_INT_ENABLE,            usb_dma_ep_ready_int_enable_fields,         ARRAY_SIZE(usb_dma_ep_ready_int_enable_fields)},
    {"EP0_COUNT",                       USB_EP0_COUNT,                          usb_ep0_count_fields,                       ARRAY_SIZE(usb_ep0_count_fields)},
    {"EP_COUNT0",                       USB_EP_COUNT0,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT1",                       USB_EP_COUNT1,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT2",                       USB_EP_COUNT2,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT3",                       USB_EP_COUNT3,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT4",                       USB_EP_COUNT4,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT5",                       USB_EP_COUNT5,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT6",                       USB_EP_COUNT6,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT7",                       USB_EP_COUNT7,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT8",                       USB_EP_COUNT8,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"EP_COUNT9",                       USB_EP_COUNT9,                          usb_ep_count_fields,                        ARRAY_SIZE(usb_ep_count_fields)},
    {"CLC",                             USB_CLC,                                usb_clc_fields,                             ARRAY_SIZE(usb_clc_fields)},
    {"CFG",                             USB_CFG,                                usb_cfg_fields,                             ARRAY_SIZE(usb_cfg_fields)},
    {"ID",                              USB_ID,                                 usb_id_fields,                              ARRAY_SIZE(usb_id_fields)},
};

const DebugRegs ifx_usb_debug_regs = {
    .regs = usb_regs,
    .count = ARRAY_SIZE(usb_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
