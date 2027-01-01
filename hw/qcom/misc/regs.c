#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField misc_sbi_mode_fields[] = {
    {"UNK2",        MISC_SBI_MODE_UNK2,     MISC_SBI_MODE_UNK2_SHIFT,       NULL,   0},
    {"UNK3",        MISC_SBI_MODE_UNK3,     MISC_SBI_MODE_UNK3_SHIFT,       NULL,   0},
    {"MDSP_CTL",    MISC_SBI_MODE_MDSP_CTL, MISC_SBI_MODE_MDSP_CTL_SHIFT,   NULL,   0},
};

static const DebugRegValue misc_misc_hardware_revision_number_manufacturer_values[] = {
    {"QUALCOMM",    MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER_QUALCOMM},
};

static const DebugRegValue misc_misc_hardware_revision_number_part_values[] = {
    {"MSM6250",     MISC_HARDWARE_REVISION_NUMBER_PART_MSM6250},
    {"MSM6250A",    MISC_HARDWARE_REVISION_NUMBER_PART_MSM6250A},
};

static const DebugRegField misc_hardware_revision_number_fields[] = {
    {"MANUFACTURER",    MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER, MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER_SHIFT,   misc_misc_hardware_revision_number_manufacturer_values, ARRAY_SIZE(misc_misc_hardware_revision_number_manufacturer_values)},
    {"PART",            MISC_HARDWARE_REVISION_NUMBER_PART,         MISC_HARDWARE_REVISION_NUMBER_PART_SHIFT,           misc_misc_hardware_revision_number_part_values,         ARRAY_SIZE(misc_misc_hardware_revision_number_part_values)},
    {"VERSION",         MISC_HARDWARE_REVISION_NUMBER_VERSION,      MISC_HARDWARE_REVISION_NUMBER_VERSION_SHIFT,        NULL,                                                   0},
};

static const DebugRegField misc_unk10_fields[] = {
    {"UNK0",    MISC_UNK10_UNK0,    MISC_UNK10_UNK0_SHIFT,  NULL,   0},
    {"UNK3",    MISC_UNK10_UNK3,    MISC_UNK10_UNK3_SHIFT,  NULL,   0},
    {"UNK4",    MISC_UNK10_UNK4,    MISC_UNK10_UNK4_SHIFT,  NULL,   0},
};

static const DebugRegValue misc_misc_misc_ctl_1_uart_nand_sel_values[] = {
    {"UART",            MISC_MISC_CTL_1_UART_NAND_SEL_UART},
    {"NAND_BOOT_ERR",   MISC_MISC_CTL_1_UART_NAND_SEL_NAND_BOOT_ERR},
};

static const DebugRegField misc_misc_ctl_1_fields[] = {
    {"UART_NAND_SEL",   MISC_MISC_CTL_1_UART_NAND_SEL,  MISC_MISC_CTL_1_UART_NAND_SEL_SHIFT,    misc_misc_misc_ctl_1_uart_nand_sel_values,  ARRAY_SIZE(misc_misc_misc_ctl_1_uart_nand_sel_values)},
    {"UNK10",           MISC_MISC_CTL_1_UNK10,          MISC_MISC_CTL_1_UNK10_SHIFT,            NULL,                                       0},
};

static const DebugRegField misc_usb_pin_config_fields[] = {
    {"USB_UART_SEL",    MISC_USB_PIN_CONFIG_USB_UART_SEL,   MISC_USB_PIN_CONFIG_USB_UART_SEL_SHIFT, NULL,   0},
};

static const DebugRegField misc_unk1c_fields[] = {
    {"UNK0",    MISC_UNK1C_UNK0,    MISC_UNK1C_UNK0_SHIFT,  NULL,   0},
};

static const DebugReg misc_regs[] = {
    {"SBI_MODE",                    MISC_SBI_MODE,                  misc_sbi_mode_fields,                   ARRAY_SIZE(misc_sbi_mode_fields)},
    {"HARDWARE_REVISION_NUMBER",    MISC_HARDWARE_REVISION_NUMBER,  misc_hardware_revision_number_fields,   ARRAY_SIZE(misc_hardware_revision_number_fields)},
    {"UNK10",                       MISC_UNK10,                     misc_unk10_fields,                      ARRAY_SIZE(misc_unk10_fields)},
    {"MISC_CTL_1",                  MISC_MISC_CTL_1,                misc_misc_ctl_1_fields,                 ARRAY_SIZE(misc_misc_ctl_1_fields)},
    {"USB_PIN_CONFIG",              MISC_USB_PIN_CONFIG,            misc_usb_pin_config_fields,             ARRAY_SIZE(misc_usb_pin_config_fields)},
    {"UNK1C",                       MISC_UNK1C,                     misc_unk1c_fields,                      ARRAY_SIZE(misc_unk1c_fields)},
};

const DebugRegs qcom_misc_debug_regs = {
    .regs = misc_regs,
    .count = ARRAY_SIZE(misc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
