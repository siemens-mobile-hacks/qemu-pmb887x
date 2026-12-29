#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue d0950_identification_fields_vendor_values[] = {
    { "DIALOG", D0950_IDENTIFICATION_VENDOR_DIALOG },
};

static const DebugRegField d0950_identification_fields[] = {
    { "MODEL",      D0950_IDENTIFICATION_MODEL,     D0950_IDENTIFICATION_MODEL_SHIFT,       NULL,                                       0 },
    { "REVISION",   D0950_IDENTIFICATION_REVISION,  D0950_IDENTIFICATION_REVISION_SHIFT,    NULL,                                       0 },
    { "VENDOR",     D0950_IDENTIFICATION_VENDOR,    D0950_IDENTIFICATION_VENDOR_SHIFT,      d0950_identification_fields_vendor_values,  ARRAY_SIZE(d0950_identification_fields_vendor_values) },
};

static const DebugRegField d0950_irq_status_1_fields[] = {
    { "CHARGER",            D0950_IRQ_STATUS_1_CHARGER,         D0950_IRQ_STATUS_1_CHARGER_SHIFT,           NULL,   0 },
    { "OVER_TEMP",          D0950_IRQ_STATUS_1_OVER_TEMP,       D0950_IRQ_STATUS_1_OVER_TEMP_SHIFT,         NULL,   0 },
    { "CHARGE_MEASURED",    D0950_IRQ_STATUS_1_CHARGE_MEASURED, D0950_IRQ_STATUS_1_CHARGE_MEASURED_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_irq_status_2_fields[] = {
    { "SUPPLY_SHORT",   D0950_IRQ_STATUS_2_SUPPLY_SHORT,    D0950_IRQ_STATUS_2_SUPPLY_SHORT_SHIFT,  NULL,   0 },
    { "UNEXP_CHARGE",   D0950_IRQ_STATUS_2_UNEXP_CHARGE,    D0950_IRQ_STATUS_2_UNEXP_CHARGE_SHIFT,  NULL,   0 },
    { "USB_PRESENT",    D0950_IRQ_STATUS_2_USB_PRESENT,     D0950_IRQ_STATUS_2_USB_PRESENT_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_irq_mask_1_fields[] = {
    { "VALUE",  D0950_IRQ_MASK_1_VALUE, D0950_IRQ_MASK_1_VALUE_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_irq_mask_2_fields[] = {
    { "VALUE",  D0950_IRQ_MASK_2_VALUE, D0950_IRQ_MASK_2_VALUE_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_unk07_fields[] = {
    { "AUDIO_OFF",  D0950_UNK07_AUDIO_OFF,  D0950_UNK07_AUDIO_OFF_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_unk09_fields[] = {
    { "UNK0",   D0950_UNK09_UNK0,   D0950_UNK09_UNK0_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_charge_control_fields[] = {
    { "CURRENT",        D0950_CHARGE_CONTROL_CURRENT,       D0950_CHARGE_CONTROL_CURRENT_SHIFT,         NULL,   0 },
    { "ACCESSORY_EN",   D0950_CHARGE_CONTROL_ACCESSORY_EN,  D0950_CHARGE_CONTROL_ACCESSORY_EN_SHIFT,    NULL,   0 },
    { "UNK4",           D0950_CHARGE_CONTROL_UNK4,          D0950_CHARGE_CONTROL_UNK4_SHIFT,            NULL,   0 },
    { "CURRENT_EN",     D0950_CHARGE_CONTROL_CURRENT_EN,    D0950_CHARGE_CONTROL_CURRENT_EN_SHIFT,      NULL,   0 },
};

static const DebugRegField d0950_charge_status_fields[] = {
    { "CURRENT",    D0950_CHARGE_STATUS_CURRENT,    D0950_CHARGE_STATUS_CURRENT_SHIFT,  NULL,   0 },
    { "START",      D0950_CHARGE_STATUS_START,      D0950_CHARGE_STATUS_START_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_audio_ctrl_fields[] = {
    { "UNK4",       D0950_AUDIO_CTRL_UNK4,      D0950_AUDIO_CTRL_UNK4_SHIFT,    NULL,   0 },
    { "RING_EN",    D0950_AUDIO_CTRL_RING_EN,   D0950_AUDIO_CTRL_RING_EN_SHIFT, NULL,   0 },
    { "UNK6",       D0950_AUDIO_CTRL_UNK6,      D0950_AUDIO_CTRL_UNK6_SHIFT,    NULL,   0 },
    { "MONO_EN",    D0950_AUDIO_CTRL_MONO_EN,   D0950_AUDIO_CTRL_MONO_EN_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_audio_power_fields[] = {
    { "UNK3",   D0950_AUDIO_POWER_UNK3, D0950_AUDIO_POWER_UNK3_SHIFT,   NULL,   0 },
    { "UNK4",   D0950_AUDIO_POWER_UNK4, D0950_AUDIO_POWER_UNK4_SHIFT,   NULL,   0 },
    { "UNK5",   D0950_AUDIO_POWER_UNK5, D0950_AUDIO_POWER_UNK5_SHIFT,   NULL,   0 },
    { "UNK6",   D0950_AUDIO_POWER_UNK6, D0950_AUDIO_POWER_UNK6_SHIFT,   NULL,   0 },
    { "UNK7",   D0950_AUDIO_POWER_UNK7, D0950_AUDIO_POWER_UNK7_SHIFT,   NULL,   0 },
};

static const DebugRegValue d0950_dac_ctrl_fields_rate_values[] = {
    { "FROM_22050",     D0950_DAC_CTRL_RATE_FROM_22050 },
    { "16000",          D0950_DAC_CTRL_RATE_16000 },
    { "UP_TO_12000",    D0950_DAC_CTRL_RATE_UP_TO_12000 },
};

static const DebugRegField d0950_dac_ctrl_fields[] = {
    { "UNK1",   D0950_DAC_CTRL_UNK1,    D0950_DAC_CTRL_UNK1_SHIFT,      NULL,                               0 },
    { "RATE",   D0950_DAC_CTRL_RATE,    D0950_DAC_CTRL_RATE_SHIFT,      d0950_dac_ctrl_fields_rate_values,  ARRAY_SIZE(d0950_dac_ctrl_fields_rate_values) },
    { "DAC_EN", D0950_DAC_CTRL_DAC_EN,  D0950_DAC_CTRL_DAC_EN_SHIFT,    NULL,                               0 },
};

static const DebugRegField d0950_mix_13_fields[] = {
    { "MONO",   D0950_MIX_13_MONO,  D0950_MIX_13_MONO_SHIFT,    NULL,   0 },
    { "UNK1",   D0950_MIX_13_UNK1,  D0950_MIX_13_UNK1_SHIFT,    NULL,   0 },
    { "UNK2",   D0950_MIX_13_UNK2,  D0950_MIX_13_UNK2_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_mix_14_fields[] = {
    { "MONO",   D0950_MIX_14_MONO,      D0950_MIX_14_MONO_SHIFT,    NULL,   0 },
    { "UNK1",   D0950_MIX_14_UNK1,      D0950_MIX_14_UNK1_SHIFT,    NULL,   0 },
    { "STEREO", D0950_MIX_14_STEREO,    D0950_MIX_14_STEREO_SHIFT,  NULL,   0 },
    { "UNK4",   D0950_MIX_14_UNK4,      D0950_MIX_14_UNK4_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_mix_15_fields[] = {
    { "MONO",   D0950_MIX_15_MONO,      D0950_MIX_15_MONO_SHIFT,    NULL,   0 },
    { "UNK1",   D0950_MIX_15_UNK1,      D0950_MIX_15_UNK1_SHIFT,    NULL,   0 },
    { "UNK2",   D0950_MIX_15_UNK2,      D0950_MIX_15_UNK2_SHIFT,    NULL,   0 },
    { "STEREO", D0950_MIX_15_STEREO,    D0950_MIX_15_STEREO_SHIFT,  NULL,   0 },
    { "UNK4",   D0950_MIX_15_UNK4,      D0950_MIX_15_UNK4_SHIFT,    NULL,   0 },
    { "UNK7",   D0950_MIX_15_UNK7,      D0950_MIX_15_UNK7_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_unk16_fields[] = {
    { "UNK4",   D0950_UNK16_UNK4,   D0950_UNK16_UNK4_SHIFT, NULL,   0 },
    { "UNK5",   D0950_UNK16_UNK5,   D0950_UNK16_UNK5_SHIFT, NULL,   0 },
    { "UNK7",   D0950_UNK16_UNK7,   D0950_UNK16_UNK7_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_unk18_fields[] = {
    { "UNK1",   D0950_UNK18_UNK1,   D0950_UNK18_UNK1_SHIFT, NULL,   0 },
    { "UNK3",   D0950_UNK18_UNK3,   D0950_UNK18_UNK3_SHIFT, NULL,   0 },
    { "UNK4",   D0950_UNK18_UNK4,   D0950_UNK18_UNK4_SHIFT, NULL,   0 },
    { "UNK5",   D0950_UNK18_UNK5,   D0950_UNK18_UNK5_SHIFT, NULL,   0 },
    { "UNK6",   D0950_UNK18_UNK6,   D0950_UNK18_UNK6_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_volume_mono1_fields[] = {
    { "ATT",    D0950_VOLUME_MONO1_ATT,     D0950_VOLUME_MONO1_ATT_SHIFT,   NULL,   0 },
    { "UNK7",   D0950_VOLUME_MONO1_UNK7,    D0950_VOLUME_MONO1_UNK7_SHIFT,  NULL,   0 },
};

static const DebugRegField d0950_volume_mono2_fields[] = {
    { "ATT",    D0950_VOLUME_MONO2_ATT,     D0950_VOLUME_MONO2_ATT_SHIFT,   NULL,   0 },
    { "UNK7",   D0950_VOLUME_MONO2_UNK7,    D0950_VOLUME_MONO2_UNK7_SHIFT,  NULL,   0 },
};

static const DebugRegField d0950_volume_stereo1_fields[] = {
    { "ATT",    D0950_VOLUME_STEREO1_ATT,   D0950_VOLUME_STEREO1_ATT_SHIFT,     NULL,   0 },
    { "UNK7",   D0950_VOLUME_STEREO1_UNK7,  D0950_VOLUME_STEREO1_UNK7_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_volume_stereo2_fields[] = {
    { "ATT",    D0950_VOLUME_STEREO2_ATT,   D0950_VOLUME_STEREO2_ATT_SHIFT,     NULL,   0 },
    { "UNK7",   D0950_VOLUME_STEREO2_UNK7,  D0950_VOLUME_STEREO2_UNK7_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_unk1e_fields[] = {
    { "VALUE",  D0950_UNK1E_VALUE,  D0950_UNK1E_VALUE_SHIFT,    NULL,   0 },
};

static const DebugRegField d0950_volume_ring_fields[] = {
    { "ATT",    D0950_VOLUME_RING_ATT,  D0950_VOLUME_RING_ATT_SHIFT,    NULL,   0 },
};

static const DebugReg d0950_regs[] = {
    { "IDENTIFICATION", D0950_IDENTIFICATION,   d0950_identification_fields,    ARRAY_SIZE(d0950_identification_fields) },
    { "IRQ_STATUS_1",   D0950_IRQ_STATUS_1,     d0950_irq_status_1_fields,      ARRAY_SIZE(d0950_irq_status_1_fields) },
    { "IRQ_STATUS_2",   D0950_IRQ_STATUS_2,     d0950_irq_status_2_fields,      ARRAY_SIZE(d0950_irq_status_2_fields) },
    { "IRQ_MASK_1",     D0950_IRQ_MASK_1,       d0950_irq_mask_1_fields,        ARRAY_SIZE(d0950_irq_mask_1_fields) },
    { "IRQ_MASK_2",     D0950_IRQ_MASK_2,       d0950_irq_mask_2_fields,        ARRAY_SIZE(d0950_irq_mask_2_fields) },
    { "UNK07",          D0950_UNK07,            d0950_unk07_fields,             ARRAY_SIZE(d0950_unk07_fields) },
    { "UNK09",          D0950_UNK09,            d0950_unk09_fields,             ARRAY_SIZE(d0950_unk09_fields) },
    { "CHARGE_CONTROL", D0950_CHARGE_CONTROL,   d0950_charge_control_fields,    ARRAY_SIZE(d0950_charge_control_fields) },
    { "CHARGE_STATUS",  D0950_CHARGE_STATUS,    d0950_charge_status_fields,     ARRAY_SIZE(d0950_charge_status_fields) },
    { "AUDIO_CTRL",     D0950_AUDIO_CTRL,       d0950_audio_ctrl_fields,        ARRAY_SIZE(d0950_audio_ctrl_fields) },
    { "AUDIO_POWER",    D0950_AUDIO_POWER,      d0950_audio_power_fields,       ARRAY_SIZE(d0950_audio_power_fields) },
    { "DAC_CTRL",       D0950_DAC_CTRL,         d0950_dac_ctrl_fields,          ARRAY_SIZE(d0950_dac_ctrl_fields) },
    { "MIX_13",         D0950_MIX_13,           d0950_mix_13_fields,            ARRAY_SIZE(d0950_mix_13_fields) },
    { "MIX_14",         D0950_MIX_14,           d0950_mix_14_fields,            ARRAY_SIZE(d0950_mix_14_fields) },
    { "MIX_15",         D0950_MIX_15,           d0950_mix_15_fields,            ARRAY_SIZE(d0950_mix_15_fields) },
    { "UNK16",          D0950_UNK16,            d0950_unk16_fields,             ARRAY_SIZE(d0950_unk16_fields) },
    { "UNK17",          D0950_UNK17,            NULL,                           0 },
    { "UNK18",          D0950_UNK18,            d0950_unk18_fields,             ARRAY_SIZE(d0950_unk18_fields) },
    { "VOLUME_MONO1",   D0950_VOLUME_MONO1,     d0950_volume_mono1_fields,      ARRAY_SIZE(d0950_volume_mono1_fields) },
    { "VOLUME_MONO2",   D0950_VOLUME_MONO2,     d0950_volume_mono2_fields,      ARRAY_SIZE(d0950_volume_mono2_fields) },
    { "VOLUME_STEREO1", D0950_VOLUME_STEREO1,   d0950_volume_stereo1_fields,    ARRAY_SIZE(d0950_volume_stereo1_fields) },
    { "VOLUME_STEREO2", D0950_VOLUME_STEREO2,   d0950_volume_stereo2_fields,    ARRAY_SIZE(d0950_volume_stereo2_fields) },
    { "UNK1E",          D0950_UNK1E,            d0950_unk1e_fields,             ARRAY_SIZE(d0950_unk1e_fields) },
    { "VOLUME_RING",    D0950_VOLUME_RING,      d0950_volume_ring_fields,       ARRAY_SIZE(d0950_volume_ring_fields) },
};

const DebugRegs d0950_debug_regs = {
    .regs = d0950_regs,
    .count = ARRAY_SIZE(d0950_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
