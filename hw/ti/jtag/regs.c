#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue jtag_jtag_idcode_manufacturer_identity_values[] = {
    {"TI",  JTAG_IDCODE_MANUFACTURER_IDENTITY_TI},
};

static const DebugRegValue jtag_jtag_idcode_part_number_values[] = {
    {"OMAP5910",    JTAG_IDCODE_PART_NUMBER_OMAP5910},
    {"OMAP310",     JTAG_IDCODE_PART_NUMBER_OMAP310},
};

static const DebugRegField jtag_idcode_fields[] = {
    {"FIXED_LSB",               JTAG_IDCODE_FIXED_LSB,              JTAG_IDCODE_FIXED_LSB_SHIFT,                NULL,                                           0},
    {"MANUFACTURER_IDENTITY",   JTAG_IDCODE_MANUFACTURER_IDENTITY,  JTAG_IDCODE_MANUFACTURER_IDENTITY_SHIFT,    jtag_jtag_idcode_manufacturer_identity_values,  ARRAY_SIZE(jtag_jtag_idcode_manufacturer_identity_values)},
    {"PART_NUMBER",             JTAG_IDCODE_PART_NUMBER,            JTAG_IDCODE_PART_NUMBER_SHIFT,              jtag_jtag_idcode_part_number_values,            ARRAY_SIZE(jtag_jtag_idcode_part_number_values)},
    {"VERSION_NUMBER",          JTAG_IDCODE_VERSION_NUMBER,         JTAG_IDCODE_VERSION_NUMBER_SHIFT,           NULL,                                           0},
};

static const DebugReg jtag_regs[] = {
    {"OMAP32_ID_0", JTAG_OMAP32_ID_0,   NULL,               0},
    {"IDCODE",      JTAG_IDCODE,        jtag_idcode_fields, ARRAY_SIZE(jtag_idcode_fields)},
};

const DebugRegs ti_jtag_debug_regs = {
    .regs = jtag_regs,
    .count = ARRAY_SIZE(jtag_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
