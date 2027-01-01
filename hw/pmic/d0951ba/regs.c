#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField d0951ba_int_status_fields[] = {
    { "UNK3",   D0951BA_INT_STATUS_UNK3,    D0951BA_INT_STATUS_UNK3_SHIFT,  NULL,   0 },
};

static const DebugRegField d0951ba_power1_fields[] = {
    { "USB",        D0951BA_POWER1_USB,         D0951BA_POWER1_USB_SHIFT,       NULL,   0 },
    { "MEM",        D0951BA_POWER1_MEM,         D0951BA_POWER1_MEM_SHIFT,       NULL,   0 },
    { "MMC",        D0951BA_POWER1_MMC,         D0951BA_POWER1_MMC_SHIFT,       NULL,   0 },
    { "BLUETOOTH",  D0951BA_POWER1_BLUETOOTH,   D0951BA_POWER1_BLUETOOTH_SHIFT, NULL,   0 },
    { "VIBRA",      D0951BA_POWER1_VIBRA,       D0951BA_POWER1_VIBRA_SHIFT,     NULL,   0 },
    { "MMI",        D0951BA_POWER1_MMI,         D0951BA_POWER1_MMI_SHIFT,       NULL,   0 },
    { "RAM",        D0951BA_POWER1_RAM,         D0951BA_POWER1_RAM_SHIFT,       NULL,   0 },
    { "AUX",        D0951BA_POWER1_AUX,         D0951BA_POWER1_AUX_SHIFT,       NULL,   0 },
};

static const DebugRegField d0951ba_power2_fields[] = {
    { "UNK0",   D0951BA_POWER2_UNK0,    D0951BA_POWER2_UNK0_SHIFT,  NULL,   0 },
    { "UNK2",   D0951BA_POWER2_UNK2,    D0951BA_POWER2_UNK2_SHIFT,  NULL,   0 },
    { "UNK3",   D0951BA_POWER2_UNK3,    D0951BA_POWER2_UNK3_SHIFT,  NULL,   0 },
    { "UNK6",   D0951BA_POWER2_UNK6,    D0951BA_POWER2_UNK6_SHIFT,  NULL,   0 },
};

static const DebugRegField d0951ba_backlight_fields[] = {
    { "LEVEL",  D0951BA_BACKLIGHT_LEVEL,    D0951BA_BACKLIGHT_LEVEL_SHIFT,  NULL,   0 },
    { "DIM",    D0951BA_BACKLIGHT_DIM,      D0951BA_BACKLIGHT_DIM_SHIFT,    NULL,   0 },
};

static const DebugRegField d0951ba_keylight_fields[] = {
    { "LEVEL",  D0951BA_KEYLIGHT_LEVEL, D0951BA_KEYLIGHT_LEVEL_SHIFT,   NULL,   0 },
    { "DIM",    D0951BA_KEYLIGHT_DIM,   D0951BA_KEYLIGHT_DIM_SHIFT,     NULL,   0 },
};

static const DebugRegField d0951ba_dimming_fields[] = {
    { "UNK1",   D0951BA_DIMMING_UNK1,   D0951BA_DIMMING_UNK1_SHIFT, NULL,   0 },
    { "UNK2",   D0951BA_DIMMING_UNK2,   D0951BA_DIMMING_UNK2_SHIFT, NULL,   0 },
};

static const DebugReg d0951ba_regs[] = {
    { "ID",         D0951BA_ID,         NULL,                       0 },
    { "INT_STATUS", D0951BA_INT_STATUS, d0951ba_int_status_fields,  ARRAY_SIZE(d0951ba_int_status_fields) },
    { "POWER1",     D0951BA_POWER1,     d0951ba_power1_fields,      ARRAY_SIZE(d0951ba_power1_fields) },
    { "POWER2",     D0951BA_POWER2,     d0951ba_power2_fields,      ARRAY_SIZE(d0951ba_power2_fields) },
    { "BACKLIGHT",  D0951BA_BACKLIGHT,  d0951ba_backlight_fields,   ARRAY_SIZE(d0951ba_backlight_fields) },
    { "KEYLIGHT",   D0951BA_KEYLIGHT,   d0951ba_keylight_fields,    ARRAY_SIZE(d0951ba_keylight_fields) },
    { "DIMMING",    D0951BA_DIMMING,    d0951ba_dimming_fields,     ARRAY_SIZE(d0951ba_dimming_fields) },
};

const DebugRegs d0951ba_debug_regs = {
    .regs = d0951ba_regs,
    .count = ARRAY_SIZE(d0951ba_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
