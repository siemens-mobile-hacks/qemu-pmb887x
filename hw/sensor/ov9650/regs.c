#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ov9650_com1_fields[] = {
    { "AEC",    OV9650_COM1_AEC,    OV9650_COM1_AEC_SHIFT,  NULL,   0 },
};

static const DebugRegField ov9650_clkrc_fields[] = {
    { "PRESCALER",  OV9650_CLKRC_PRESCALER, OV9650_CLKRC_PRESCALER_SHIFT,   NULL,   0 },
    { "DIRECT",     OV9650_CLKRC_DIRECT,    OV9650_CLKRC_DIRECT_SHIFT,      NULL,   0 },
    { "DOUBLE",     OV9650_CLKRC_DOUBLE,    OV9650_CLKRC_DOUBLE_SHIFT,      NULL,   0 },
};

static const DebugRegField ov9650_com7_fields[] = {
    { "RAW",    OV9650_COM7_RAW,    OV9650_COM7_RAW_SHIFT,      NULL,   0 },
    { "RGB",    OV9650_COM7_RGB,    OV9650_COM7_RGB_SHIFT,      NULL,   0 },
    { "QCIF",   OV9650_COM7_QCIF,   OV9650_COM7_QCIF_SHIFT,     NULL,   0 },
    { "QVGA",   OV9650_COM7_QVGA,   OV9650_COM7_QVGA_SHIFT,     NULL,   0 },
    { "CIF",    OV9650_COM7_CIF,    OV9650_COM7_CIF_SHIFT,      NULL,   0 },
    { "VGA",    OV9650_COM7_VGA,    OV9650_COM7_VGA_SHIFT,      NULL,   0 },
    { "RESET",  OV9650_COM7_RESET,  OV9650_COM7_RESET_SHIFT,    NULL,   0 },
};

static const DebugRegField ov9650_com8_fields[] = {
    { "AEC",        OV9650_COM8_AEC,        OV9650_COM8_AEC_SHIFT,      NULL,   0 },
    { "AWB",        OV9650_COM8_AWB,        OV9650_COM8_AWB_SHIFT,      NULL,   0 },
    { "AGC",        OV9650_COM8_AGC,        OV9650_COM8_AGC_SHIFT,      NULL,   0 },
    { "BANDING",    OV9650_COM8_BANDING,    OV9650_COM8_BANDING_SHIFT,  NULL,   0 },
    { "AEC_STEP",   OV9650_COM8_AEC_STEP,   OV9650_COM8_AEC_STEP_SHIFT, NULL,   0 },
    { "FAST",       OV9650_COM8_FAST,       OV9650_COM8_FAST_SHIFT,     NULL,   0 },
};

static const DebugRegField ov9650_com10_fields[] = {
    { "HSYNC_NEG",  OV9650_COM10_HSYNC_NEG,     OV9650_COM10_HSYNC_NEG_SHIFT,   NULL,   0 },
    { "VSYNC_NEG",  OV9650_COM10_VSYNC_NEG,     OV9650_COM10_VSYNC_NEG_SHIFT,   NULL,   0 },
    { "HREF_REV",   OV9650_COM10_HREF_REV,      OV9650_COM10_HREF_REV_SHIFT,    NULL,   0 },
    { "PCLK_REV",   OV9650_COM10_PCLK_REV,      OV9650_COM10_PCLK_REV_SHIFT,    NULL,   0 },
    { "PCLK_GATED", OV9650_COM10_PCLK_GATED,    OV9650_COM10_PCLK_GATED_SHIFT,  NULL,   0 },
    { "HSYNC",      OV9650_COM10_HSYNC,         OV9650_COM10_HSYNC_SHIFT,       NULL,   0 },
};

static const DebugRegField ov9650_mvfp_fields[] = {
    { "VFLIP",  OV9650_MVFP_VFLIP,  OV9650_MVFP_VFLIP_SHIFT,    NULL,   0 },
    { "MIRROR", OV9650_MVFP_MIRROR, OV9650_MVFP_MIRROR_SHIFT,   NULL,   0 },
};

static const DebugRegField ov9650_exhch_fields[] = {
    { "HSYNC_RISE", OV9650_EXHCH_HSYNC_RISE,    OV9650_EXHCH_HSYNC_RISE_SHIFT,  NULL,   0 },
    { "HSYNC_FALL", OV9650_EXHCH_HSYNC_FALL,    OV9650_EXHCH_HSYNC_FALL_SHIFT,  NULL,   0 },
    { "DUMMY",      OV9650_EXHCH_DUMMY,         OV9650_EXHCH_DUMMY_SHIFT,       NULL,   0 },
};

static const DebugRegValue ov9650_tslb_fields_sequence_values[] = {
    { "YUYV",   OV9650_TSLB_SEQUENCE_YUYV },
    { "YVYU",   OV9650_TSLB_SEQUENCE_YVYU },
    { "VYUY",   OV9650_TSLB_SEQUENCE_VYUY },
    { "UYVY",   OV9650_TSLB_SEQUENCE_UYVY },
};

static const DebugRegField ov9650_tslb_fields[] = {
    { "SEQUENCE",   OV9650_TSLB_SEQUENCE,   OV9650_TSLB_SEQUENCE_SHIFT, ov9650_tslb_fields_sequence_values, ARRAY_SIZE(ov9650_tslb_fields_sequence_values) },
};

static const DebugRegField ov9650_com23_fields[] = {
    { "COLOR_GAIN", OV9650_COM23_COLOR_GAIN,    OV9650_COM23_COLOR_GAIN_SHIFT,  NULL,   0 },
    { "COLOR_BAR",  OV9650_COM23_COLOR_BAR,     OV9650_COM23_COLOR_BAR_SHIFT,   NULL,   0 },
};

static const DebugRegField ov9650_aechm_fields[] = {
    { "AEC",    OV9650_AECHM_AEC,   OV9650_AECHM_AEC_SHIFT, NULL,   0 },
};

static const DebugReg ov9650_regs[] = {
    { "GAIN",   OV9650_GAIN,    NULL,                   0 },
    { "BLUE",   OV9650_BLUE,    NULL,                   0 },
    { "RED",    OV9650_RED,     NULL,                   0 },
    { "VREF",   OV9650_VREF,    NULL,                   0 },
    { "COM1",   OV9650_COM1,    ov9650_com1_fields,     ARRAY_SIZE(ov9650_com1_fields) },
    { "BAVE",   OV9650_BAVE,    NULL,                   0 },
    { "GEAVE",  OV9650_GEAVE,   NULL,                   0 },
    { "RAVE",   OV9650_RAVE,    NULL,                   0 },
    { "COM2",   OV9650_COM2,    NULL,                   0 },
    { "PID",    OV9650_PID,     NULL,                   0 },
    { "VER",    OV9650_VER,     NULL,                   0 },
    { "COM3",   OV9650_COM3,    NULL,                   0 },
    { "COM4",   OV9650_COM4,    NULL,                   0 },
    { "COM5",   OV9650_COM5,    NULL,                   0 },
    { "COM6",   OV9650_COM6,    NULL,                   0 },
    { "AECH",   OV9650_AECH,    NULL,                   0 },
    { "CLKRC",  OV9650_CLKRC,   ov9650_clkrc_fields,    ARRAY_SIZE(ov9650_clkrc_fields) },
    { "COM7",   OV9650_COM7,    ov9650_com7_fields,     ARRAY_SIZE(ov9650_com7_fields) },
    { "COM8",   OV9650_COM8,    ov9650_com8_fields,     ARRAY_SIZE(ov9650_com8_fields) },
    { "COM9",   OV9650_COM9,    NULL,                   0 },
    { "COM10",  OV9650_COM10,   ov9650_com10_fields,    ARRAY_SIZE(ov9650_com10_fields) },
    { "HSTART", OV9650_HSTART,  NULL,                   0 },
    { "HSTOP",  OV9650_HSTOP,   NULL,                   0 },
    { "VSTRT",  OV9650_VSTRT,   NULL,                   0 },
    { "VSTOP",  OV9650_VSTOP,   NULL,                   0 },
    { "PSHFT",  OV9650_PSHFT,   NULL,                   0 },
    { "MIDH",   OV9650_MIDH,    NULL,                   0 },
    { "MIDL",   OV9650_MIDL,    NULL,                   0 },
    { "MVFP",   OV9650_MVFP,    ov9650_mvfp_fields,     ARRAY_SIZE(ov9650_mvfp_fields) },
    { "LAEC",   OV9650_LAEC,    NULL,                   0 },
    { "BOS",    OV9650_BOS,     NULL,                   0 },
    { "GBOS",   OV9650_GBOS,    NULL,                   0 },
    { "GROS",   OV9650_GROS,    NULL,                   0 },
    { "ROS",    OV9650_ROS,     NULL,                   0 },
    { "AEW",    OV9650_AEW,     NULL,                   0 },
    { "AEB",    OV9650_AEB,     NULL,                   0 },
    { "VPT",    OV9650_VPT,     NULL,                   0 },
    { "BBIAS",  OV9650_BBIAS,   NULL,                   0 },
    { "GBBIAS", OV9650_GBBIAS,  NULL,                   0 },
    { "EXHCH",  OV9650_EXHCH,   ov9650_exhch_fields,    ARRAY_SIZE(ov9650_exhch_fields) },
    { "EXHCL",  OV9650_EXHCL,   NULL,                   0 },
    { "RBIAS",  OV9650_RBIAS,   NULL,                   0 },
    { "ADVFL",  OV9650_ADVFL,   NULL,                   0 },
    { "ADVFH",  OV9650_ADVFH,   NULL,                   0 },
    { "YAVE",   OV9650_YAVE,    NULL,                   0 },
    { "HSYST",  OV9650_HSYST,   NULL,                   0 },
    { "HSYEN",  OV9650_HSYEN,   NULL,                   0 },
    { "HREF",   OV9650_HREF,    NULL,                   0 },
    { "CHLF",   OV9650_CHLF,    NULL,                   0 },
    { "ARBLM",  OV9650_ARBLM,   NULL,                   0 },
    { "ADC",    OV9650_ADC,     NULL,                   0 },
    { "ACOM",   OV9650_ACOM,    NULL,                   0 },
    { "OFON",   OV9650_OFON,    NULL,                   0 },
    { "TSLB",   OV9650_TSLB,    ov9650_tslb_fields,     ARRAY_SIZE(ov9650_tslb_fields) },
    { "COM11",  OV9650_COM11,   NULL,                   0 },
    { "COM12",  OV9650_COM12,   NULL,                   0 },
    { "COM13",  OV9650_COM13,   NULL,                   0 },
    { "COM14",  OV9650_COM14,   NULL,                   0 },
    { "EDGE",   OV9650_EDGE,    NULL,                   0 },
    { "COM15",  OV9650_COM15,   NULL,                   0 },
    { "COM16",  OV9650_COM16,   NULL,                   0 },
    { "COM17",  OV9650_COM17,   NULL,                   0 },
    { "MTX1",   OV9650_MTX1,    NULL,                   0 },
    { "MTX2",   OV9650_MTX2,    NULL,                   0 },
    { "MTX3",   OV9650_MTX3,    NULL,                   0 },
    { "MTX4",   OV9650_MTX4,    NULL,                   0 },
    { "MTX5",   OV9650_MTX5,    NULL,                   0 },
    { "MTX6",   OV9650_MTX6,    NULL,                   0 },
    { "MTX7",   OV9650_MTX7,    NULL,                   0 },
    { "MTX8",   OV9650_MTX8,    NULL,                   0 },
    { "MTX9",   OV9650_MTX9,    NULL,                   0 },
    { "MTXS",   OV9650_MTXS,    NULL,                   0 },
    { "LCC1",   OV9650_LCC1,    NULL,                   0 },
    { "LCC2",   OV9650_LCC2,    NULL,                   0 },
    { "LCC3",   OV9650_LCC3,    NULL,                   0 },
    { "LCC4",   OV9650_LCC4,    NULL,                   0 },
    { "LCC5",   OV9650_LCC5,    NULL,                   0 },
    { "MANU",   OV9650_MANU,    NULL,                   0 },
    { "MANV",   OV9650_MANV,    NULL,                   0 },
    { "HV",     OV9650_HV,      NULL,                   0 },
    { "MBD",    OV9650_MBD,     NULL,                   0 },
    { "DBLV",   OV9650_DBLV,    NULL,                   0 },
    { "COM21",  OV9650_COM21,   NULL,                   0 },
    { "COM22",  OV9650_COM22,   NULL,                   0 },
    { "COM23",  OV9650_COM23,   ov9650_com23_fields,    ARRAY_SIZE(ov9650_com23_fields) },
    { "COM24",  OV9650_COM24,   NULL,                   0 },
    { "DBLC1",  OV9650_DBLC1,   NULL,                   0 },
    { "DBLC_B", OV9650_DBLC_B,  NULL,                   0 },
    { "DBLC_R", OV9650_DBLC_R,  NULL,                   0 },
    { "DM_LNL", OV9650_DM_LNL,  NULL,                   0 },
    { "DM_LNH", OV9650_DM_LNH,  NULL,                   0 },
    { "LCCFB",  OV9650_LCCFB,   NULL,                   0 },
    { "LCCFR",  OV9650_LCCFR,   NULL,                   0 },
    { "AECHM",  OV9650_AECHM,   ov9650_aechm_fields,    ARRAY_SIZE(ov9650_aechm_fields) },
    { "BD50ST", OV9650_BD50ST,  NULL,                   0 },
    { "BD60ST", OV9650_BD60ST,  NULL,                   0 },
    { "COM25",  OV9650_COM25,   NULL,                   0 },
    { "COM26",  OV9650_COM26,   NULL,                   0 },
    { "G_GAIN", OV9650_G_GAIN,  NULL,                   0 },
    { "VGA_ST", OV9650_VGA_ST,  NULL,                   0 },
};

const DebugRegs ov9650_debug_regs = {
    .regs = ov9650_regs,
    .count = ARRAY_SIZE(ov9650_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
