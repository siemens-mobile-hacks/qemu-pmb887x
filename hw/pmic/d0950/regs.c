#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField d0950_int_status1_fields[] = {
    { "UNK0",           D0950_INT_STATUS1_UNK0,         D0950_INT_STATUS1_UNK0_SHIFT,           NULL,   0 },
    { "UNK2",           D0950_INT_STATUS1_UNK2,         D0950_INT_STATUS1_UNK2_SHIFT,           NULL,   0 },
    { "MEASURE_DONE",   D0950_INT_STATUS1_MEASURE_DONE, D0950_INT_STATUS1_MEASURE_DONE_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_int_status2_fields[] = {
    { "UNK1",   D0950_INT_STATUS2_UNK1, D0950_INT_STATUS2_UNK1_SHIFT,   NULL,   0 },
    { "UNK2",   D0950_INT_STATUS2_UNK2, D0950_INT_STATUS2_UNK2_SHIFT,   NULL,   0 },
    { "UNK4",   D0950_INT_STATUS2_UNK4, D0950_INT_STATUS2_UNK4_SHIFT,   NULL,   0 },
};

static const DebugRegField d0950_unk07_fields[] = {
    { "UNK0",   D0950_UNK07_UNK0,   D0950_UNK07_UNK0_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_unk09_fields[] = {
    { "UNK0",   D0950_UNK09_UNK0,   D0950_UNK09_UNK0_SHIFT, NULL,   0 },
};

static const DebugRegField d0950_charge_fields[] = {
    { "CHANNEL",        D0950_CHARGE_CHANNEL,       D0950_CHARGE_CHANNEL_SHIFT,         NULL,   0 },
    { "CHARGE_EN",      D0950_CHARGE_CHARGE_EN,     D0950_CHARGE_CHARGE_EN_SHIFT,       NULL,   0 },
    { "UNK4",           D0950_CHARGE_UNK4,          D0950_CHARGE_UNK4_SHIFT,            NULL,   0 },
    { "MEASURE_START",  D0950_CHARGE_MEASURE_START, D0950_CHARGE_MEASURE_START_SHIFT,   NULL,   0 },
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
    { "STATUS",         D0950_STATUS,           NULL,                           0 },
    { "INT_STATUS1",    D0950_INT_STATUS1,      d0950_int_status1_fields,       ARRAY_SIZE(d0950_int_status1_fields) },
    { "INT_STATUS2",    D0950_INT_STATUS2,      d0950_int_status2_fields,       ARRAY_SIZE(d0950_int_status2_fields) },
    { "UNK03",          D0950_UNK03,            NULL,                           0 },
    { "UNK04",          D0950_UNK04,            NULL,                           0 },
    { "UNK07",          D0950_UNK07,            d0950_unk07_fields,             ARRAY_SIZE(d0950_unk07_fields) },
    { "UNK09",          D0950_UNK09,            d0950_unk09_fields,             ARRAY_SIZE(d0950_unk09_fields) },
    { "CHARGE",         D0950_CHARGE,           d0950_charge_fields,            ARRAY_SIZE(d0950_charge_fields) },
    { "MEASURE",        D0950_MEASURE,          NULL,                           0 },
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
