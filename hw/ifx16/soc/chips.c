#include "qemu/osdep.h"
#include "brom-data.h"
#include "chip.h"

static const C166ChipMmio c167_asc0_mmio[] = {
    { 0x0020,   0xFEB0 },
};

static const int c167_asc0_irqs[] = { 42 };

static const C166ChipMmio c167_gpt_mmio[] = {
    { 0x0038,   0xFE42 },
    { 0x0014,   0xFF42 },
};

static const int c167_gpt_irqs[] = { 35 };

static const C166ChipMmio c167_itc_mmio[] = {
    { 0x0046,   0xFF62 },
    { 0x0054,   0xFF6C },
};

static const C166ChipMmio c167_pec_mmio[] = {
    { 0x0000,   0xFEC0 },
    { 0x0002,   0xFEC2 },
    { 0x0004,   0xFEC4 },
    { 0x0006,   0xFEC6 },
    { 0x0008,   0xFEC8 },
    { 0x000A,   0xFECA },
    { 0x000C,   0xFECC },
    { 0x000E,   0xFECE },
};

static const C166ChipMmio c167_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule c167_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x0000, 16, "FASC0",    c167_asc0_mmio, ARRAY_SIZE(c167_asc0_mmio), c167_asc0_irqs, ARRAY_SIZE(c167_asc0_irqs) },
    { "GPT",    "c166-gpt",         0x0000, 16, "FGPT",     c167_gpt_mmio,  ARRAY_SIZE(c167_gpt_mmio),  c167_gpt_irqs,  ARRAY_SIZE(c167_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         c167_itc_mmio,  ARRAY_SIZE(c167_itc_mmio),  NULL,           0 },
    { "PEC",    "c166-pec",         0x0000, 16, "",         c167_pec_mmio,  ARRAY_SIZE(c167_pec_mmio),  NULL,           0 },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     c167_wdt_mmio,  ARRAY_SIZE(c167_wdt_mmio),  NULL,           0 },
};

const C166Chip c167_chip = {
    .modules = c167_modules,
    .modules_count = ARRAY_SIZE(c167_modules),
};

static const C166ChipXbusWindow pmb7850_xbus_windows[] = {
    { 0,    0xEF00, 0x100 },
    { 1,    0xE000, 0x800 },
    { 2,    0xE800, 0x400 },
    { 3,    0xEC00, 0x200 },
};

static const C166ChipConstant pmb7850_constants[] = {
    { "SCU.ID",         0xF00E, 0x6101 },
    { "SCU.IDMEM2",     0xF076, 0x6040 },
    { "SCU.IDMEM",      0xF07A, 0x1000 },
    { "SCU.IDCHIP",     0xF07C, 0x0416 },
    { "SCU.IDMANUF",    0xF07E, 0x1823 },
    { "KEYPAD.ID",      0xEF18, 0xA801 },
    { "SCCU.ID",        0xEF88, 0xAC01 },
    { "CGU.ID",         0xEFC8, 0xAE01 },
    { "AFC.ID",         0xEF08, 0xA701 },
    { "SIM.ID",         0xEF48, 0xAB02 },
    { "I2C.ID",         0xEC08, 0xA300 },
    { "GEA.ID",         0xEC48, 0xA401 },
    { "LPSA.ID",        0xED08, 0xA100 },
    { "SSC.ID",         0xF044, 0x4503 },
    { "CAPCOM1.ID",     0xFFEC, 0x5001 },
    { "CAPCOM2.ID",     0xFFEE, 0x5001 },
    { "SCU.EMU_ID",     0xF074, 0x5145 },
};

static const C166ChipMmio pmb7850_asc0_mmio[] = {
    { 0x0034,   0xF0B8 },
    { 0x0048,   0xF0BA },
    { 0x0044,   0xF0C4 },
    { 0x0040,   0xF0C6 },
    { 0x0030,   0xF1B8 },
    { 0x001C,   0xFEAA },
    { 0x0020,   0xFEB0 },
    { 0x0024,   0xFEB2 },
    { 0x0014,   0xFEB4 },
    { 0x0018,   0xFEB6 },
    { 0x0010,   0xFFB0 },
    { 0x0008,   0xFFF6 },
};

static const int pmb7850_asc0_irqs[] = { 42, 71, 43, 44, 72, 82 };

static const C166ChipMmio pmb7850_asc1_mmio[] = {
    { 0x0044,   0xF0A4 },
    { 0x0040,   0xF0A6 },
    { 0x0048,   0xF0BE },
    { 0x0020,   0xFE70 },
    { 0x0024,   0xFE72 },
    { 0x0014,   0xFE74 },
    { 0x0018,   0xFE76 },
    { 0x001C,   0xFEAC },
    { 0x0010,   0xFFB8 },
    { 0x0008,   0xFFF4 },
};

static const int pmb7850_asc1_irqs[] = { 56, 59, 57, 58 };

static const C166ChipMmio pmb7850_capcom1_mmio[] = {
    { 0x002C,   0xFE2C },
    { 0x0030,   0xFE2E },
    { 0x0040,   0xFE50 },
    { 0x0048,   0xFE52 },
    { 0x0044,   0xFE54 },
    { 0x004C,   0xFE56 },
    { 0x0050,   0xFE80 },
    { 0x0054,   0xFE82 },
    { 0x0058,   0xFE84 },
    { 0x005C,   0xFE86 },
    { 0x0060,   0xFE88 },
    { 0x0064,   0xFE8A },
    { 0x0068,   0xFE8C },
    { 0x006C,   0xFE8E },
    { 0x0010,   0xFF50 },
    { 0x0014,   0xFF52 },
    { 0x0018,   0xFF54 },
    { 0x0034,   0xFF5A },
    { 0x0024,   0xFF5C },
    { 0x0008,   0xFFEC },
};

static const int pmb7850_capcom1_irqs[] = { 32, 33, 16, 17, 18, 19, 20, 21, 22 };

static const C166ChipMmio pmb7850_capcom2_mmio[] = {
    { 0x0040,   0xF050 },
    { 0x0048,   0xF052 },
    { 0x0044,   0xF054 },
    { 0x004C,   0xF056 },
    { 0x002C,   0xFE28 },
    { 0x0030,   0xFE2A },
    { 0x0050,   0xFE60 },
    { 0x0054,   0xFE62 },
    { 0x0058,   0xFE64 },
    { 0x005C,   0xFE66 },
    { 0x0060,   0xFE68 },
    { 0x0064,   0xFE6A },
    { 0x0068,   0xFE6C },
    { 0x006C,   0xFE6E },
    { 0x0010,   0xFF20 },
    { 0x0014,   0xFF22 },
    { 0x0018,   0xFF24 },
    { 0x0034,   0xFF2A },
    { 0x0024,   0xFF2C },
    { 0x0008,   0xFFEE },
};

static const int pmb7850_capcom2_irqs[] = { 61, 62, 48, 49, 50, 51, 52, 53, 54 };

static const C166ChipMmio pmb7850_cgu_mmio[] = {
    { 0x0008,   0xEFC8 },
    { 0x0010,   0xEFD0 },
    { 0x0014,   0xEFD4 },
    { 0x0018,   0xEFD8 },
    { 0x001A,   0xEFDA },
    { 0x0020,   0xEFE0 },
};

static const C166ChipMmio pmb7850_ebu_mmio[] = {
    { 0x0000,   0xFE18 },
    { 0x0002,   0xFE1A },
    { 0x0004,   0xFE1C },
    { 0x0006,   0xFE1E },
    { 0x00F4,   0xFF0C },
    { 0x00FC,   0xFF14 },
    { 0x00FE,   0xFF16 },
    { 0x0100,   0xFF18 },
    { 0x0102,   0xFF1A },
};

static const C166ChipMmio pmb7850_gpt_mmio[] = {
    { 0x0034,   0xFE40 },
    { 0x0038,   0xFE42 },
    { 0x003C,   0xFE44 },
    { 0x0040,   0xFE46 },
    { 0x0044,   0xFE48 },
    { 0x0030,   0xFE4A },
    { 0x0010,   0xFF40 },
    { 0x0014,   0xFF42 },
    { 0x0018,   0xFF44 },
    { 0x001C,   0xFF46 },
    { 0x0020,   0xFF48 },
};

static const int pmb7850_gpt_irqs[] = { 35, 34, 36, 37, 38, 39 };

static const C166ChipMmio pmb7850_i2c_mmio[] = {
    { 0x0008,   0xEC08 },
    { 0x0010,   0xEC10 },
    { 0x0012,   0xEC12 },
    { 0x0014,   0xEC14 },
    { 0x0016,   0xEC16 },
    { 0x0018,   0xEC18 },
    { 0x0080,   0xEC80, 0x80 },
};

static const int pmb7850_i2c_irqs[] = { 80 };

static const C166ChipMmio pmb7850_intr_ext_mmio[] = {
    { 0x0F7A,   0xF1B2 },
};

static const int pmb7850_intr_ext_irqs[] = { 23, 40, 41 };

static const C166ChipMmio pmb7850_itc_mmio[] = {
    { 0x00A0,   0xF140 },
    { 0x00A2,   0xF142 },
    { 0x00A4,   0xF144 },
    { 0x00A6,   0xF146 },
    { 0x00A8,   0xF148 },
    { 0x00AA,   0xF14A },
    { 0x00AC,   0xF14C },
    { 0x00AE,   0xF14E },
    { 0x00B0,   0xF150 },
    { 0x00B2,   0xF152 },
    { 0x00B4,   0xF154 },
    { 0x00B6,   0xF156 },
    { 0x00B8,   0xF158 },
    { 0x00BA,   0xF15A },
    { 0x00BC,   0xF15C },
    { 0x00BE,   0xF15E },
    { 0x0060,   0xF160 },
    { 0x0062,   0xF162 },
    { 0x0064,   0xF164 },
    { 0x0066,   0xF166 },
    { 0x0068,   0xF168 },
    { 0x006A,   0xF16A },
    { 0x006C,   0xF16C },
    { 0x006E,   0xF16E },
    { 0x0070,   0xF170 },
    { 0x0072,   0xF172 },
    { 0x0074,   0xF174 },
    { 0x0076,   0xF176 },
    { 0x0078,   0xF178 },
    { 0x007A,   0xF17A },
    { 0x007C,   0xF17C },
    { 0x007E,   0xF17E },
    { 0x0098,   0xF180 },
    { 0x0090,   0xF182 },
    { 0x0088,   0xF184 },
    { 0x0080,   0xF186 },
    { 0x009E,   0xF188 },
    { 0x0092,   0xF18A },
    { 0x008A,   0xF18C },
    { 0x0082,   0xF18E },
    { 0x009A,   0xF190 },
    { 0x0094,   0xF192 },
    { 0x008C,   0xF194 },
    { 0x0084,   0xF196 },
    { 0x009C,   0xF198 },
    { 0x0096,   0xF19A },
    { 0x008E,   0xF19C },
    { 0x0086,   0xF19E },
    { 0x0044,   0xFF60 },
    { 0x0046,   0xFF62 },
    { 0x0048,   0xFF64 },
    { 0x004A,   0xFF66 },
    { 0x004C,   0xFF68 },
    { 0x004E,   0xFF6A },
    { 0x0054,   0xFF6C },
    { 0x0056,   0xFF6E },
    { 0x0058,   0xFF70 },
    { 0x005A,   0xFF72 },
    { 0x005C,   0xFF74 },
    { 0x005E,   0xFF76 },
    { 0x0020,   0xFF78 },
    { 0x0022,   0xFF7A },
    { 0x0024,   0xFF7C },
    { 0x0026,   0xFF7E },
    { 0x0028,   0xFF80 },
    { 0x002A,   0xFF82 },
    { 0x002C,   0xFF84 },
    { 0x002E,   0xFF86 },
    { 0x0030,   0xFF88 },
    { 0x0032,   0xFF8A },
    { 0x0034,   0xFF8C },
    { 0x0036,   0xFF8E },
    { 0x0038,   0xFF90 },
    { 0x003A,   0xFF92 },
    { 0x003C,   0xFF94 },
    { 0x003E,   0xFF96 },
    { 0x0050,   0xFF98 },
    { 0x0052,   0xFF9A },
    { 0x0040,   0xFF9C },
    { 0x0042,   0xFF9E },
};

static const C166ChipMmio pmb7850_keypad_mmio[] = {
    { 0x0008,   0xEF18 },
    { 0x000A,   0xEF1A },
    { 0x000C,   0xEF1C },
};

static const int pmb7850_keypad_irqs[] = { 55 };

static const C166ChipMmio pmb7850_mcs_mmio[] = {
    { 0x0008,   0xEF32 },
    { 0x000A,   0xEF34 },
    { 0x000C,   0xEF36 },
    { 0x0006,   0xEF38 },
    { 0x0000,   0xEF3A },
    { 0x0002,   0xEF3C },
    { 0x0004,   0xEF3E },
};

static const C166ChipMmio pmb7850_pec_mmio[] = {
    { 0x0008,   0xFEB8 },
    { 0x000A,   0xFEBA },
    { 0x000C,   0xFEBC },
    { 0x000E,   0xFEBE },
    { 0x0010,   0xFEC0 },
    { 0x0012,   0xFEC2 },
    { 0x0014,   0xFEC4 },
    { 0x0016,   0xFEC6 },
    { 0x0018,   0xFEC8 },
    { 0x001A,   0xFECA },
    { 0x001C,   0xFECC },
    { 0x001E,   0xFECE },
    { 0x0020,   0xFED0 },
    { 0x0022,   0xFED2 },
    { 0x0024,   0xFED4 },
    { 0x0026,   0xFED6 },
    { 0x0028,   0xFED8 },
    { 0x002A,   0xFEDA },
    { 0x002C,   0xFEDC },
    { 0x002E,   0xFEDE },
    { 0x0030,   0xFEE0 },
    { 0x0032,   0xFEE2 },
    { 0x0034,   0xFEE4 },
    { 0x0036,   0xFEE6 },
    { 0x0038,   0xFEE8 },
    { 0x003A,   0xFEEA },
    { 0x003C,   0xFEEC },
    { 0x003E,   0xFEEE },
    { 0x0040,   0xFEF0 },
    { 0x0042,   0xFEF2 },
    { 0x0044,   0xFEF4 },
    { 0x0046,   0xFEF6 },
    { 0x0048,   0xFEF8 },
    { 0x004A,   0xFEFA },
    { 0x004C,   0xFEFC },
    { 0x004E,   0xFEFE },
    { 0x00F8,   0xFFA8 },
    { 0x010A,   0xFFBA },
};

static const int pmb7850_pec_irqs[] = { 76 };

static const C166ChipMmio pmb7850_port_mmio[] = {
    { 0x009A,   0xF09A },
    { 0x009C,   0xF09C },
    { 0x009E,   0xF09E },
    { 0x0024,   0xF124 },
    { 0x0026,   0xF126 },
    { 0x0028,   0xF128 },
    { 0x002A,   0xF12A },
    { 0x002C,   0xF12C },
    { 0x002E,   0xF12E },
    { 0x0030,   0xF130 },
    { 0x0032,   0xF132 },
    { 0x0034,   0xF134 },
    { 0x0036,   0xF136 },
    { 0x0EC4,   0xFFC4 },
    { 0x0EC6,   0xFFC6 },
    { 0x0EC8,   0xFFC8 },
    { 0x0ECA,   0xFFCA },
    { 0x0ECC,   0xFFCC },
    { 0x0ECE,   0xFFCE },
    { 0x0ED0,   0xFFD0 },
    { 0x0ED2,   0xFFD2 },
    { 0x0ED4,   0xFFD4 },
    { 0x0ED6,   0xFFD6 },
};

static const C166ChipMmio pmb7850_scu_mmio[] = {
    { 0x000E,   0xF00E },
    { 0x0074,   0xF074 },
    { 0x0076,   0xF076 },
    { 0x0078,   0xF078 },
    { 0x007A,   0xF07A },
    { 0x007C,   0xF07C },
    { 0x007E,   0xF07E },
    { 0x00C0,   0xF0C0 },
    { 0x00C2,   0xF0C2 },
    { 0x01C0,   0xF1C0 },
    { 0x01DA,   0xF1DA },
    { 0x01DC,   0xF1DC },
};

static const int pmb7850_scu_irqs[] = { 24, 25, 26, 27, 28, 29, 30, 31 };

static const C166ChipMmio pmb7850_ssc_mmio[] = {
    { 0x0008,   0xF044 },
    { 0x0020,   0xF0B0 },
    { 0x0024,   0xF0B2 },
    { 0x0014,   0xF0B4 },
    { 0x0010,   0xFFB2 },
};

static const int pmb7850_ssc_irqs[] = { 45, 46, 47 };

static const C166ChipMmio pmb7850_tpu_mmio[] = {
    { 0x0008,   0xE008 },
    { 0x001C,   0xE020 },
    { 0x0020,   0xE022 },
    { 0x0024,   0xE024 },
    { 0x0028,   0xE026 },
    { 0x002C,   0xE030 },
    { 0x0030,   0xE032 },
    { 0x0034,   0xE034 },
    { 0x0040,   0xE040 },
    { 0x003C,   0xE042 },
    { 0x0046,   0xE046 },
    { 0x0044,   0xE048 },
    { 0x0048,   0xE060 },
    { 0x004C,   0xE062 },
    { 0x004E,   0xE064 },
    { 0x0080,   0xE080, 0x380 },
    { 0x0400,   0xE400, 0x400 },
};

static const int pmb7850_tpu_irqs[] = { 64, 65, 66, 67, 77, 78 };

static const C166ChipMmio pmb7850_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipMmio pmb7850_xbus_mmio[] = {
    { 0x0000,   0xF014 },
    { 0x0002,   0xF016 },
    { 0x0004,   0xF018 },
    { 0x0006,   0xF01A },
    { 0x0008,   0xF01C },
    { 0x000A,   0xF01E },
    { 0x0100,   0xF114 },
    { 0x0102,   0xF116 },
    { 0x0104,   0xF118 },
    { 0x0106,   0xF11A },
    { 0x0108,   0xF11C },
    { 0x010A,   0xF11E },
};

static const C166ChipModule pmb7850_modules[] = {
    { "ASC0",       "ifx-usart-direct",     0x44E2, 16, "FASC0",    pmb7850_asc0_mmio,      ARRAY_SIZE(pmb7850_asc0_mmio),      pmb7850_asc0_irqs,      ARRAY_SIZE(pmb7850_asc0_irqs) },
    { "ASC1",       "ifx-usart-direct",     0x4462, 16, "FASC0",    pmb7850_asc1_mmio,      ARRAY_SIZE(pmb7850_asc1_mmio),      pmb7850_asc1_irqs,      ARRAY_SIZE(pmb7850_asc1_irqs) },
    { "CAPCOM1",    "ifx-capcom-direct",    0x5001, 16, "FCAPCOM",  pmb7850_capcom1_mmio,   ARRAY_SIZE(pmb7850_capcom1_mmio),   pmb7850_capcom1_irqs,   ARRAY_SIZE(pmb7850_capcom1_irqs) },
    { "CAPCOM2",    "ifx-capcom-direct",    0x5001, 16, "FCAPCOM",  pmb7850_capcom2_mmio,   ARRAY_SIZE(pmb7850_capcom2_mmio),   pmb7850_capcom2_irqs,   ARRAY_SIZE(pmb7850_capcom2_irqs) },
    { "CGU",        "pmb7850-cgu",          0xAE01, 16, "",         pmb7850_cgu_mmio,       ARRAY_SIZE(pmb7850_cgu_mmio),       NULL,                   0 },
    { "EBU",        "c166-ebu",             0x0000, 16, "",         pmb7850_ebu_mmio,       ARRAY_SIZE(pmb7850_ebu_mmio),       NULL,                   0 },
    { "GPT",        "c166-gpt",             0x0000, 16, "FGPT",     pmb7850_gpt_mmio,       ARRAY_SIZE(pmb7850_gpt_mmio),       pmb7850_gpt_irqs,       ARRAY_SIZE(pmb7850_gpt_irqs) },
    { "I2C",        "pmb7850-i2c",          0xA300, 16, "FMODULE",  pmb7850_i2c_mmio,       ARRAY_SIZE(pmb7850_i2c_mmio),       pmb7850_i2c_irqs,       ARRAY_SIZE(pmb7850_i2c_irqs) },
    { "INTR_EXT",   "c166-intr-ext",        0x0000, 16, "",         pmb7850_intr_ext_mmio,  ARRAY_SIZE(pmb7850_intr_ext_mmio),  pmb7850_intr_ext_irqs,  ARRAY_SIZE(pmb7850_intr_ext_irqs) },
    { "ITC",        "c166-itc",             0x0000, 16, "",         pmb7850_itc_mmio,       ARRAY_SIZE(pmb7850_itc_mmio),       NULL,                   0 },
    { "KEYPAD",     "pmb7850-keypad",       0xA801, 16, "",         pmb7850_keypad_mmio,    ARRAY_SIZE(pmb7850_keypad_mmio),    pmb7850_keypad_irqs,    ARRAY_SIZE(pmb7850_keypad_irqs) },
    { "MCS",        "ifx-dsp-direct",       0xAA01, 16, "",         pmb7850_mcs_mmio,       ARRAY_SIZE(pmb7850_mcs_mmio),       NULL,                   0 },
    { "PEC",        "c166s-pec",            0x0000, 16, "",         pmb7850_pec_mmio,       ARRAY_SIZE(pmb7850_pec_mmio),       pmb7850_pec_irqs,       ARRAY_SIZE(pmb7850_pec_irqs) },
    { "PORT",       "pmb7850-port",         0x0000, 16, "",         pmb7850_port_mmio,      ARRAY_SIZE(pmb7850_port_mmio),      NULL,                   0 },
    { "SCU",        "c166-scu",             0x6101, 16, "",         pmb7850_scu_mmio,       ARRAY_SIZE(pmb7850_scu_mmio),       pmb7850_scu_irqs,       ARRAY_SIZE(pmb7850_scu_irqs) },
    { "SSC",        "ifx-ssc-direct",       0x4503, 16, "FSSC",     pmb7850_ssc_mmio,       ARRAY_SIZE(pmb7850_ssc_mmio),       pmb7850_ssc_irqs,       ARRAY_SIZE(pmb7850_ssc_irqs) },
    { "TPU",        "ifx-tpu-direct",       0xAF01, 16, "FMODULE",  pmb7850_tpu_mmio,       ARRAY_SIZE(pmb7850_tpu_mmio),       pmb7850_tpu_irqs,       ARRAY_SIZE(pmb7850_tpu_irqs) },
    { "WDT",        "c166s-wdt",            0x0000, 16, "FCPU",     pmb7850_wdt_mmio,       ARRAY_SIZE(pmb7850_wdt_mmio),       NULL,                   0 },
    { "XBUS",       "c166-xbus",            0x0000, 16, "",         pmb7850_xbus_mmio,      ARRAY_SIZE(pmb7850_xbus_mmio),      NULL,                   0 },
};

static const C166ChipPad pmb7850_pads[] = {
    { "P3_0" },
    { "P3_1" },
    { "P3_2" },
    { "P3_3" },
    { "P3_4" },
    { "P3_5" },
    { "P3_6" },
    { "P3_7" },
    { "P3_8" },
    { "P3_9" },
    { "P3_10" },
    { "P3_11" },
    { "P4_1" },
    { "P4_2" },
    { "P4_5" },
    { "P4_6" },
    { "P4_7" },
    { "P6_12" },
    { "P6_13" },
    { "P7_3" },
    { "P7_4" },
    { "P7_5" },
    { "P7_7" },
    { "P7_10" },
    { "P8_2" },
    { "P8_13" },
};

static const C166ChipGpioFunction pmb7850_gpios[] = {
    { "P3_0",   1,  "KEYPAD",   "OUT0",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_1",   1,  "KEYPAD",   "OUT1",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_2",   1,  "KEYPAD",   "OUT2",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_3",   1,  "KEYPAD",   "OUT3",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_4",   1,  "KEYPAD",   "OUT4",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_5",   1,  "KEYPAD",   "OUT5",     PIN_PAD_OUTPUT,                 -1 },
    { "P3_6",   1,  "KEYPAD",   "IN0",      PIN_PAD_INPUT,                  1 },
    { "P3_7",   1,  "KEYPAD",   "IN1",      PIN_PAD_INPUT,                  1 },
    { "P3_8",   1,  "KEYPAD",   "IN2",      PIN_PAD_INPUT,                  1 },
    { "P3_9",   1,  "KEYPAD",   "IN3",      PIN_PAD_INPUT,                  1 },
    { "P4_5",   3,  "MCS",      "I2S_TX",   PIN_PAD_OUTPUT,                 -1 },
    { "P4_6",   3,  "MCS",      "I2S_CLK",  PIN_PAD_OUTPUT,                 -1 },
    { "P4_7",   3,  "MCS",      "I2S_WA",   PIN_PAD_OUTPUT,                 -1 },
    { "P6_12",  1,  "I2C",      "SCL",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { "P6_13",  1,  "I2C",      "SDA",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { "P7_3",   1,  "ASC0",     "RXD",      PIN_PAD_INPUT,                  -1 },
    { "P7_4",   1,  "ASC0",     "TXD",      PIN_PAD_OUTPUT,                 -1 },
    { "P7_5",   1,  "SSC",      "SCLK",     PIN_PAD_OUTPUT,                 -1 },
    { "P7_7",   1,  "SSC",      "MTSR",     PIN_PAD_OUTPUT,                 -1 },
    { "P8_2",   1,  "SCU",      "EXA6",     PIN_PAD_INPUT,                  -1 },
};

static const C166ChipDedicatedPin pmb7850_dedicated_pins[] = {
    { "A0",         "EBU",  "A0" },
    { "A1",         "EBU",  "A1" },
    { "A10",        "EBU",  "A10" },
    { "A11",        "EBU",  "A11" },
    { "A12",        "EBU",  "A12" },
    { "A13",        "EBU",  "A13" },
    { "A14",        "EBU",  "A14" },
    { "A15",        "EBU",  "A15" },
    { "A16",        "EBU",  "A16" },
    { "A17",        "EBU",  "A17" },
    { "A18",        "EBU",  "A18" },
    { "A19",        "EBU",  "A19" },
    { "A2",         "EBU",  "A2" },
    { "A20",        "EBU",  "A20" },
    { "A21",        "EBU",  "A21" },
    { "A22",        "EBU",  "A22" },
    { "A23",        "EBU",  "A23" },
    { "A3",         "EBU",  "A3" },
    { "A4",         "EBU",  "A4" },
    { "A5",         "EBU",  "A5" },
    { "A6",         "EBU",  "A6" },
    { "A7",         "EBU",  "A7" },
    { "A8",         "EBU",  "A8" },
    { "A9",         "EBU",  "A9" },
    { "BHE",        "EBU",  "BHE" },
    { "CS0",        "EBU",  "CS0" },
    { "CS1",        "EBU",  "CS1" },
    { "CS2",        "EBU",  "CS2" },
    { "CS3",        "EBU",  "CS3" },
    { "CS4",        "EBU",  "CS4" },
    { "D0",         "EBU",  "D0" },
    { "D1",         "EBU",  "D1" },
    { "D10",        "EBU",  "D10" },
    { "D11",        "EBU",  "D11" },
    { "D12",        "EBU",  "D12" },
    { "D13",        "EBU",  "D13" },
    { "D14",        "EBU",  "D14" },
    { "D15",        "EBU",  "D15" },
    { "D2",         "EBU",  "D2" },
    { "D3",         "EBU",  "D3" },
    { "D4",         "EBU",  "D4" },
    { "D5",         "EBU",  "D5" },
    { "D6",         "EBU",  "D6" },
    { "D7",         "EBU",  "D7" },
    { "D8",         "EBU",  "D8" },
    { "D9",         "EBU",  "D9" },
    { "RD",         "EBU",  "RD" },
    { "RESET_IN",   "SCU",  "RESET" },
    { "WR",         "EBU",  "WR" },
};

static const IfxProperty pmb7850_properties[] = {
    { "ASC0",       "whb",                  "off" },
    { "ASC0",       "baud-reload-read",     "off" },
    { "ASC1",       "whb",                  "off" },
    { "ASC1",       "baud-reload-read",     "off" },
    { "SSC",        "whb",                  "off" },
    { "SSC",        "masked-error-flags",   "on" },
    { "CAPCOM1",    "timer-write-compare",  "on" },
    { "CAPCOM2",    "timer-write-compare",  "on" },
};

static const IfxWire pmb7850_wires[] = {
    { IFX_WIRE_CONNECT, "PORT",     "OPEN_DRAIN",       6,  "I2C",      "SDA_OPEN_DRAIN",   0 },
    { IFX_WIRE_CONNECT, "CPU",      "EINIT",            0,  "PORT",     "EINIT",            0 },
    { IFX_WIRE_CONNECT, "ASC0",     "sysbus-irq",       2,  "SCU",      "EXB",              0 },
    { IFX_WIRE_CONNECT, "GPT",      "T6OFL",            0,  "CAPCOM1",  "T6OFL",            0 },
    { IFX_WIRE_CONNECT, "GPT",      "T6OFL",            0,  "CAPCOM2",  "T6OFL",            0 },
    { IFX_WIRE_CONNECT, "CGU",      "DSP_RESET",        0,  "MCS",      "MODULE_RESET",     0 },
    { IFX_WIRE_CONNECT, "TPU",      "EQON",             0,  "MCS",      "EQON",             0 },
    { IFX_WIRE_CONNECT, "TPU",      "MONON",            0,  "MCS",      "MONON",            0 },
    { IFX_WIRE_CONNECT, "TPU",      "SCON",             0,  "MCS",      "SCON",             0 },
    { IFX_WIRE_CONNECT, "TPU",      "FCON",             0,  "MCS",      "FCON",             0 },
    { IFX_WIRE_CONNECT, "TPU",      "RXON",             0,  "MCS",      "RXON",             0 },
    { IFX_WIRE_CONNECT, "TPU",      "TXON",             0,  "MCS",      "TXON",             0 },
    { IFX_WIRE_CONNECT, "TPU",      "CODON",            0,  "MCS",      "CODON",            0 },
    { IFX_WIRE_CONNECT, "TPU",      "FRAME",            0,  "MCS",      "FRAME",            0 },
    { IFX_WIRE_CONNECT, "TPU",      "SYSMCU",           0,  "MCS",      "SYSMCU",           0 },
    { IFX_WIRE_CONNECT, "TPU",      "MONON2",           0,  "MCS",      "MONON2",           0 },
    { IFX_WIRE_CONNECT, "TPU",      "TPU14",            0,  "MCS",      "TPU14",            0 },
    { IFX_WIRE_CONNECT, "TPU",      "TPU15",            0,  "MCS",      "TPU15",            0 },
    { IFX_WIRE_CONNECT, "INTR_EXT", "TO_DSP",           0,  "MCS",      "INT",              0 },
    { IFX_WIRE_CONNECT, "INTR_EXT", "TO_DSP",           1,  "MCS",      "INT",              1 },
    { IFX_WIRE_CONNECT, "INTR_EXT", "TO_DSP",           2,  "MCS",      "INT",              2 },
    { IFX_WIRE_CONNECT, "INTR_EXT", "TO_DSP",           3,  "MCS",      "INT",              3 },
    { IFX_WIRE_CONNECT, "MCS",      "TOMCU",            0,  "INTR_EXT", "FROM_DSP",         0 },
    { IFX_WIRE_CONNECT, "MCS",      "TOMCU",            1,  "INTR_EXT", "FROM_DSP",         1 },
    { IFX_WIRE_CONNECT, "MCS",      "TOMCU",            2,  "INTR_EXT", "FROM_DSP",         2 },
    { IFX_WIRE_CLOCK,   "CGU",      "FDSP",             0,  "MCS",      "CORE",             0 },
    { IFX_WIRE_CLOCK,   "CGU",      "FDSP_PERIPHERALS", 0,  "MCS",      "PERIPHERALS",      0 },
    { IFX_WIRE_CLOCK,   "CGU",      "FAFE",             0,  "MCS",      "AFE",              0 },
    { IFX_WIRE_CLOCK,   "CGU",      "FBASEBAND",        0,  "MCS",      "BASEBAND",         0 },
    { IFX_WIRE_LINK,    "MCS",      "cpu",              0,  "CPU",      "",                 0 },
    { IFX_WIRE_LINK,    "MCS",      "mcu-memory",       0,  "CPU",      "memory",           0 },
};

const C166Chip pmb7850_chip = {
    .cpu_model = "c166s",
    .xbus_windows = pmb7850_xbus_windows,
    .xbus_windows_count = ARRAY_SIZE(pmb7850_xbus_windows),
    .constants = pmb7850_constants,
    .constants_count = ARRAY_SIZE(pmb7850_constants),
    .modules = pmb7850_modules,
    .modules_count = ARRAY_SIZE(pmb7850_modules),
    .pads = pmb7850_pads,
    .pads_count = ARRAY_SIZE(pmb7850_pads),
    .gpios = pmb7850_gpios,
    .gpios_count = ARRAY_SIZE(pmb7850_gpios),
    .dedicated_pins = pmb7850_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(pmb7850_dedicated_pins),
    .properties = pmb7850_properties,
    .properties_count = ARRAY_SIZE(pmb7850_properties),
    .wires = pmb7850_wires,
    .wires_count = ARRAY_SIZE(pmb7850_wires),
    .brom_base = 0x000000,
    .brom = pmb7850_brom,
    .brom_size = sizeof(pmb7850_brom),
    .sram_base = 0x010800,
    .sram_size = 0x3F800,
    .xbus_ram_module = "MCS",
    .xbus_ram_base = 0xE800,
    .dsp_hardware_version = 0xA030,
    .dsp_rom_version = 0x1203,
};

static const C166ChipMmio pmb7860_asc0_mmio[] = {
    { 0x0008,   0xF036 },
    { 0x0014,   0xF038 },
    { 0x0018,   0xF03A },
    { 0x001C,   0xF03C },
    { 0x0020,   0xF03E },
    { 0x0024,   0xF040 },
    { 0x0034,   0xF042 },
    { 0x0040,   0xF044 },
    { 0x0044,   0xF046 },
    { 0x0048,   0xF048 },
    { 0x007C,   0xF04A },
    { 0x0004,   0xFF52 },
    { 0x0010,   0xFF54 },
    { 0x0030,   0xFF56 },
    { 0x005C,   0xFF58 },
    { 0x0060,   0xFF5A },
};

static const int pmb7860_asc0_irqs[] = { 44 };

static const C166ChipMmio pmb7860_ebu_mmio[] = {
    { 0x0000,   0xFE18 },
    { 0x0002,   0xFE1A },
    { 0x0004,   0xFE1C },
    { 0x0006,   0xFE1E },
    { 0x00F4,   0xFF0C },
    { 0x00FC,   0xFF14 },
    { 0x00FE,   0xFF16 },
    { 0x0100,   0xFF18 },
    { 0x0102,   0xFF1A },
};

static const C166ChipMmio pmb7860_gpt_mmio[] = {
    { 0x0008,   0xF0C4 },
    { 0x0034,   0xF0C6 },
    { 0x0038,   0xF0C8 },
    { 0x003C,   0xF0CA },
    { 0x0040,   0xF0CC },
    { 0x0044,   0xF0CE },
    { 0x0030,   0xF0D0 },
    { 0x0004,   0xF0D2 },
    { 0x0010,   0xFFB0 },
    { 0x0014,   0xFFB2 },
    { 0x0018,   0xFFB4 },
    { 0x001C,   0xFFB6 },
    { 0x0020,   0xFFB8 },
};

static const int pmb7860_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb7860_itc_mmio[] = {
    { 0x00BE,   0xF15E },
    { 0x0046,   0xFF62 },
    { 0x0058,   0xFF70 },
};

static const C166ChipMmio pmb7860_pec_mmio[] = {
    { 0x0000,   0xFEB0 },
    { 0x0002,   0xFEB2 },
    { 0x0004,   0xFEB4 },
    { 0x0006,   0xFEB6 },
    { 0x0008,   0xFEB8 },
    { 0x000A,   0xFEBA },
    { 0x000C,   0xFEBC },
    { 0x000E,   0xFEBE },
    { 0x0010,   0xFEC0 },
    { 0x0012,   0xFEC2 },
    { 0x0014,   0xFEC4 },
    { 0x0016,   0xFEC6 },
    { 0x0018,   0xFEC8 },
    { 0x001A,   0xFECA },
    { 0x001C,   0xFECC },
    { 0x001E,   0xFECE },
    { 0x0020,   0xFED0 },
    { 0x0022,   0xFED2 },
    { 0x0024,   0xFED4 },
    { 0x0026,   0xFED6 },
    { 0x0028,   0xFED8 },
    { 0x002A,   0xFEDA },
    { 0x002C,   0xFEDC },
    { 0x002E,   0xFEDE },
    { 0x0030,   0xFEE0 },
    { 0x0032,   0xFEE2 },
    { 0x0034,   0xFEE4 },
    { 0x0036,   0xFEE6 },
    { 0x0038,   0xFEE8 },
    { 0x003A,   0xFEEA },
    { 0x003C,   0xFEEC },
    { 0x003E,   0xFEEE },
    { 0x0040,   0xFEF0 },
    { 0x0042,   0xFEF2 },
    { 0x0044,   0xFEF4 },
    { 0x0046,   0xFEF6 },
    { 0x0048,   0xFEF8 },
    { 0x004A,   0xFEFA },
    { 0x004C,   0xFEFC },
    { 0x004E,   0xFEFE },
    { 0x00F8,   0xFFA8 },
    { 0x010A,   0xFFBA },
};

static const int pmb7860_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7860_scu_mmio[] = {
    { 0x000E,   0xF00E },
    { 0x0070,   0xF070 },
    { 0x0074,   0xF074 },
    { 0x0076,   0xF076 },
    { 0x0078,   0xF078 },
    { 0x007A,   0xF07A },
    { 0x007C,   0xF07C },
    { 0x007E,   0xF07E },
    { 0x00C0,   0xF0C0 },
    { 0x00C2,   0xF0C2 },
    { 0x0108,   0xF108 },
    { 0x010A,   0xF10A },
    { 0x01C0,   0xF1C0 },
    { 0x01D0,   0xF1D0 },
    { 0x01D4,   0xF1D4 },
    { 0x01DA,   0xF1DA },
    { 0x01DC,   0xF1DC },
    { 0x01E0,   0xF1E0 },
    { 0x0FAA,   0xFFAA },
};

static const C166ChipMmio pmb7860_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipMmio pmb7860_xbus_mmio[] = {
    { 0x0000,   0xF014 },
    { 0x0002,   0xF016 },
    { 0x0004,   0xF018 },
    { 0x0006,   0xF01A },
    { 0x0008,   0xF01C },
    { 0x000A,   0xF01E },
    { 0x0100,   0xF114 },
    { 0x0102,   0xF116 },
    { 0x0104,   0xF118 },
    { 0x0106,   0xF11A },
    { 0x0108,   0xF11C },
    { 0x010A,   0xF11E },
};

static const C166ChipModule pmb7860_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x0000, 16, "FASC0",    pmb7860_asc0_mmio,  ARRAY_SIZE(pmb7860_asc0_mmio),  pmb7860_asc0_irqs,  ARRAY_SIZE(pmb7860_asc0_irqs) },
    { "EBU",    "c166-ebu",         0x0000, 16, "",         pmb7860_ebu_mmio,   ARRAY_SIZE(pmb7860_ebu_mmio),   NULL,               0 },
    { "GPT",    "c166-gpt",         0x0000, 16, "FGPT",     pmb7860_gpt_mmio,   ARRAY_SIZE(pmb7860_gpt_mmio),   pmb7860_gpt_irqs,   ARRAY_SIZE(pmb7860_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         pmb7860_itc_mmio,   ARRAY_SIZE(pmb7860_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",        0x0000, 16, "",         pmb7860_pec_mmio,   ARRAY_SIZE(pmb7860_pec_mmio),   pmb7860_pec_irqs,   ARRAY_SIZE(pmb7860_pec_irqs) },
    { "SCU",    "c166-scu",         0x0000, 16, "",         pmb7860_scu_mmio,   ARRAY_SIZE(pmb7860_scu_mmio),   NULL,               0 },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     pmb7860_wdt_mmio,   ARRAY_SIZE(pmb7860_wdt_mmio),   NULL,               0 },
    { "XBUS",   "c166-xbus",        0x0000, 16, "",         pmb7860_xbus_mmio,  ARRAY_SIZE(pmb7860_xbus_mmio),  NULL,               0 },
};

const C166Chip pmb7860_chip = {
    .modules = pmb7860_modules,
    .modules_count = ARRAY_SIZE(pmb7860_modules),
};

static const C166ChipMmio pmb7870_asc0_mmio[] = {
    { 0x0008,   0xF036 },
    { 0x0014,   0xF038 },
    { 0x0018,   0xF03A },
    { 0x001C,   0xF03C },
    { 0x0020,   0xF03E },
    { 0x0024,   0xF040 },
    { 0x0034,   0xF042 },
    { 0x0040,   0xF044 },
    { 0x0044,   0xF046 },
    { 0x0048,   0xF048 },
    { 0x007C,   0xF04A },
    { 0x0004,   0xFF52 },
    { 0x0010,   0xFF54 },
    { 0x0030,   0xFF56 },
    { 0x005C,   0xFF58 },
    { 0x0060,   0xFF5A },
};

static const int pmb7870_asc0_irqs[] = { 44, 47, 45, 46, 48, 49, 50, 51, 64 };

static const C166ChipMmio pmb7870_ebu_mmio[] = {
    { 0x0000,   0xFE18 },
    { 0x0002,   0xFE1A },
    { 0x0004,   0xFE1C },
    { 0x0006,   0xFE1E },
    { 0x00F4,   0xFF0C },
    { 0x00FC,   0xFF14 },
    { 0x00FE,   0xFF16 },
    { 0x0100,   0xFF18 },
    { 0x0102,   0xFF1A },
};

static const C166ChipMmio pmb7870_gpt_mmio[] = {
    { 0x0008,   0xF0C4 },
    { 0x0034,   0xF0C6 },
    { 0x0038,   0xF0C8 },
    { 0x003C,   0xF0CA },
    { 0x0040,   0xF0CC },
    { 0x0044,   0xF0CE },
    { 0x0030,   0xF0D0 },
    { 0x0004,   0xF0D2 },
    { 0x0010,   0xFFB0 },
    { 0x0014,   0xFFB2 },
    { 0x0018,   0xFFB4 },
    { 0x001C,   0xFFB6 },
    { 0x0020,   0xFFB8 },
};

static const int pmb7870_gpt_irqs[] = { 35, 34, 36, 37, 38, 41 };

static const C166ChipMmio pmb7870_itc_mmio[] = {
    { 0x00C0,   0xF112 },
    { 0x00A0,   0xF140 },
    { 0x00A2,   0xF142 },
    { 0x00A4,   0xF144 },
    { 0x00A6,   0xF146 },
    { 0x00A8,   0xF148 },
    { 0x00AA,   0xF14A },
    { 0x00AC,   0xF14C },
    { 0x00AE,   0xF14E },
    { 0x00B0,   0xF150 },
    { 0x00B2,   0xF152 },
    { 0x00B4,   0xF154 },
    { 0x00B6,   0xF156 },
    { 0x00B8,   0xF158 },
    { 0x00BA,   0xF15A },
    { 0x00BC,   0xF15C },
    { 0x00BE,   0xF15E },
    { 0x0060,   0xF160 },
    { 0x0062,   0xF162 },
    { 0x0064,   0xF164 },
    { 0x0066,   0xF166 },
    { 0x0068,   0xF168 },
    { 0x006A,   0xF16A },
    { 0x006C,   0xF16C },
    { 0x006E,   0xF16E },
    { 0x0070,   0xF170 },
    { 0x0072,   0xF172 },
    { 0x0074,   0xF174 },
    { 0x0076,   0xF176 },
    { 0x0078,   0xF178 },
    { 0x007A,   0xF17A },
    { 0x007C,   0xF17C },
    { 0x007E,   0xF17E },
    { 0x0098,   0xF180 },
    { 0x0090,   0xF182 },
    { 0x0088,   0xF184 },
    { 0x0080,   0xF186 },
    { 0x009E,   0xF188 },
    { 0x0092,   0xF18A },
    { 0x008A,   0xF18C },
    { 0x0082,   0xF18E },
    { 0x009A,   0xF190 },
    { 0x0094,   0xF192 },
    { 0x008C,   0xF194 },
    { 0x0084,   0xF196 },
    { 0x009C,   0xF198 },
    { 0x0096,   0xF19A },
    { 0x008E,   0xF19C },
    { 0x0086,   0xF19E },
    { 0x0044,   0xFF60 },
    { 0x0046,   0xFF62 },
    { 0x0048,   0xFF64 },
    { 0x004A,   0xFF66 },
    { 0x004C,   0xFF68 },
    { 0x004E,   0xFF6A },
    { 0x0054,   0xFF6C },
    { 0x0056,   0xFF6E },
    { 0x0058,   0xFF70 },
    { 0x005A,   0xFF72 },
    { 0x005C,   0xFF74 },
    { 0x005E,   0xFF76 },
    { 0x0020,   0xFF78 },
    { 0x0022,   0xFF7A },
    { 0x0024,   0xFF7C },
    { 0x0026,   0xFF7E },
    { 0x0028,   0xFF80 },
    { 0x002A,   0xFF82 },
    { 0x002C,   0xFF84 },
    { 0x002E,   0xFF86 },
    { 0x0030,   0xFF88 },
    { 0x0032,   0xFF8A },
    { 0x0034,   0xFF8C },
    { 0x0036,   0xFF8E },
    { 0x0038,   0xFF90 },
    { 0x003A,   0xFF92 },
    { 0x003C,   0xFF94 },
    { 0x003E,   0xFF96 },
    { 0x0050,   0xFF98 },
    { 0x0052,   0xFF9A },
    { 0x0040,   0xFF9C },
    { 0x0042,   0xFF9E },
};

static const C166ChipMmio pmb7870_pec_mmio[] = {
    { 0x0000,   0xFEB0 },
    { 0x0002,   0xFEB2 },
    { 0x0004,   0xFEB4 },
    { 0x0006,   0xFEB6 },
    { 0x0008,   0xFEB8 },
    { 0x000A,   0xFEBA },
    { 0x000C,   0xFEBC },
    { 0x000E,   0xFEBE },
    { 0x0010,   0xFEC0 },
    { 0x0012,   0xFEC2 },
    { 0x0014,   0xFEC4 },
    { 0x0016,   0xFEC6 },
    { 0x0018,   0xFEC8 },
    { 0x001A,   0xFECA },
    { 0x001C,   0xFECC },
    { 0x001E,   0xFECE },
    { 0x0020,   0xFED0 },
    { 0x0022,   0xFED2 },
    { 0x0024,   0xFED4 },
    { 0x0026,   0xFED6 },
    { 0x0028,   0xFED8 },
    { 0x002A,   0xFEDA },
    { 0x002C,   0xFEDC },
    { 0x002E,   0xFEDE },
    { 0x0030,   0xFEE0 },
    { 0x0032,   0xFEE2 },
    { 0x0034,   0xFEE4 },
    { 0x0036,   0xFEE6 },
    { 0x0038,   0xFEE8 },
    { 0x003A,   0xFEEA },
    { 0x003C,   0xFEEC },
    { 0x003E,   0xFEEE },
    { 0x0040,   0xFEF0 },
    { 0x0042,   0xFEF2 },
    { 0x0044,   0xFEF4 },
    { 0x0046,   0xFEF6 },
    { 0x0048,   0xFEF8 },
    { 0x004A,   0xFEFA },
    { 0x004C,   0xFEFC },
    { 0x004E,   0xFEFE },
    { 0x00F8,   0xFFA8 },
    { 0x010A,   0xFFBA },
};

static const int pmb7870_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7870_scu_mmio[] = {
    { 0x000E,   0xF00E },
    { 0x0070,   0xF070 },
    { 0x0074,   0xF074 },
    { 0x0076,   0xF076 },
    { 0x0078,   0xF078 },
    { 0x007A,   0xF07A },
    { 0x007C,   0xF07C },
    { 0x007E,   0xF07E },
    { 0x00C0,   0xF0C0 },
    { 0x00C2,   0xF0C2 },
    { 0x0108,   0xF108 },
    { 0x010A,   0xF10A },
    { 0x01C0,   0xF1C0 },
    { 0x01D0,   0xF1D0 },
    { 0x01D4,   0xF1D4 },
    { 0x01DA,   0xF1DA },
    { 0x01DC,   0xF1DC },
    { 0x01E0,   0xF1E0 },
    { 0x0FAA,   0xFFAA },
};

static const int pmb7870_scu_irqs[] = { 83, 84, 85, 86, 87, 88, 89, 90 };

static const C166ChipMmio pmb7870_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipMmio pmb7870_xbus_mmio[] = {
    { 0x0000,   0xF014 },
    { 0x0002,   0xF016 },
    { 0x0004,   0xF018 },
    { 0x0006,   0xF01A },
    { 0x0008,   0xF01C },
    { 0x000A,   0xF01E },
    { 0x0100,   0xF114 },
    { 0x0102,   0xF116 },
    { 0x0104,   0xF118 },
    { 0x0106,   0xF11A },
    { 0x0108,   0xF11C },
    { 0x010A,   0xF11E },
};

static const C166ChipModule pmb7870_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x44E4, 16, "FASC0",    pmb7870_asc0_mmio,  ARRAY_SIZE(pmb7870_asc0_mmio),  pmb7870_asc0_irqs,  ARRAY_SIZE(pmb7870_asc0_irqs) },
    { "EBU",    "c166-ebu",         0x0000, 16, "",         pmb7870_ebu_mmio,   ARRAY_SIZE(pmb7870_ebu_mmio),   NULL,               0 },
    { "GPT",    "c166-gpt",         0x5803, 16, "FGPT",     pmb7870_gpt_mmio,   ARRAY_SIZE(pmb7870_gpt_mmio),   pmb7870_gpt_irqs,   ARRAY_SIZE(pmb7870_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         pmb7870_itc_mmio,   ARRAY_SIZE(pmb7870_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",        0x0000, 16, "",         pmb7870_pec_mmio,   ARRAY_SIZE(pmb7870_pec_mmio),   pmb7870_pec_irqs,   ARRAY_SIZE(pmb7870_pec_irqs) },
    { "SCU",    "c166-scu",         0x6101, 16, "",         pmb7870_scu_mmio,   ARRAY_SIZE(pmb7870_scu_mmio),   pmb7870_scu_irqs,   ARRAY_SIZE(pmb7870_scu_irqs) },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     pmb7870_wdt_mmio,   ARRAY_SIZE(pmb7870_wdt_mmio),   NULL,               0 },
    { "XBUS",   "c166-xbus",        0x0000, 16, "",         pmb7870_xbus_mmio,  ARRAY_SIZE(pmb7870_xbus_mmio),  NULL,               0 },
};

const C166Chip pmb7870_chip = {
    .modules = pmb7870_modules,
    .modules_count = ARRAY_SIZE(pmb7870_modules),
};

static const C166ChipMmio pmb7880_asc0_mmio[] = {
    { 0x0008,   0xF036 },
    { 0x0014,   0xF038 },
    { 0x0018,   0xF03A },
    { 0x001C,   0xF03C },
    { 0x0020,   0xF03E },
    { 0x0024,   0xF040 },
    { 0x0034,   0xF042 },
    { 0x0040,   0xF044 },
    { 0x0044,   0xF046 },
    { 0x0048,   0xF048 },
    { 0x007C,   0xF04A },
    { 0x0004,   0xFF52 },
    { 0x0010,   0xFF54 },
    { 0x0030,   0xFF56 },
    { 0x005C,   0xFF58 },
    { 0x0060,   0xFF5A },
};

static const int pmb7880_asc0_irqs[] = { 44, 47, 45, 46, 48, 49, 50, 51, 64 };

static const C166ChipMmio pmb7880_ebu_mmio[] = {
    { 0x0000,   0xFE18 },
    { 0x0002,   0xFE1A },
    { 0x0004,   0xFE1C },
    { 0x00F4,   0xFF0C },
    { 0x00FC,   0xFF14 },
    { 0x00FE,   0xFF16 },
    { 0x0100,   0xFF18 },
};

static const C166ChipMmio pmb7880_gpt_mmio[] = {
    { 0x0008,   0xF0C4 },
    { 0x0034,   0xF0C6 },
    { 0x0038,   0xF0C8 },
    { 0x003C,   0xF0CA },
    { 0x0040,   0xF0CC },
    { 0x0044,   0xF0CE },
    { 0x0030,   0xF0D0 },
    { 0x0004,   0xF0D2 },
    { 0x0010,   0xFFB0 },
    { 0x0014,   0xFFB2 },
    { 0x0018,   0xFFB4 },
    { 0x001C,   0xFFB6 },
    { 0x0020,   0xFFB8 },
};

static const int pmb7880_gpt_irqs[] = { 35, 34, 36, 37, 38, 41 };

static const C166ChipMmio pmb7880_itc_mmio[] = {
    { 0x00A0,   0xF140 },
    { 0x00A2,   0xF142 },
    { 0x00A4,   0xF144 },
    { 0x00A6,   0xF146 },
    { 0x00A8,   0xF148 },
    { 0x00AA,   0xF14A },
    { 0x00AC,   0xF14C },
    { 0x00AE,   0xF14E },
    { 0x00B0,   0xF150 },
    { 0x00B2,   0xF152 },
    { 0x00B4,   0xF154 },
    { 0x00B6,   0xF156 },
    { 0x00B8,   0xF158 },
    { 0x00BA,   0xF15A },
    { 0x00BC,   0xF15C },
    { 0x00BE,   0xF15E },
    { 0x0060,   0xF160 },
    { 0x0062,   0xF162 },
    { 0x0064,   0xF164 },
    { 0x0066,   0xF166 },
    { 0x0070,   0xF170 },
    { 0x0072,   0xF172 },
    { 0x0074,   0xF174 },
    { 0x0078,   0xF178 },
    { 0x007C,   0xF17C },
    { 0x007E,   0xF17E },
    { 0x0098,   0xF180 },
    { 0x0090,   0xF182 },
    { 0x0088,   0xF184 },
    { 0x0080,   0xF186 },
    { 0x009E,   0xF188 },
    { 0x0092,   0xF18A },
    { 0x008A,   0xF18C },
    { 0x0082,   0xF18E },
    { 0x009A,   0xF190 },
    { 0x0094,   0xF192 },
    { 0x008C,   0xF194 },
    { 0x0084,   0xF196 },
    { 0x009C,   0xF198 },
    { 0x0096,   0xF19A },
    { 0x008E,   0xF19C },
    { 0x0086,   0xF19E },
    { 0x0044,   0xFF60 },
    { 0x0046,   0xFF62 },
    { 0x0048,   0xFF64 },
    { 0x004A,   0xFF66 },
    { 0x004C,   0xFF68 },
    { 0x004E,   0xFF6A },
    { 0x0054,   0xFF6C },
    { 0x0056,   0xFF6E },
    { 0x0058,   0xFF70 },
    { 0x005A,   0xFF72 },
    { 0x005C,   0xFF74 },
    { 0x005E,   0xFF76 },
    { 0x0020,   0xFF78 },
    { 0x0022,   0xFF7A },
    { 0x0024,   0xFF7C },
    { 0x0026,   0xFF7E },
    { 0x0028,   0xFF80 },
    { 0x002A,   0xFF82 },
    { 0x002C,   0xFF84 },
    { 0x002E,   0xFF86 },
    { 0x0030,   0xFF88 },
    { 0x0032,   0xFF8A },
    { 0x0034,   0xFF8C },
    { 0x0036,   0xFF8E },
    { 0x0038,   0xFF90 },
    { 0x003A,   0xFF92 },
    { 0x003C,   0xFF94 },
    { 0x003E,   0xFF96 },
    { 0x0050,   0xFF98 },
    { 0x0052,   0xFF9A },
    { 0x0040,   0xFF9C },
    { 0x0042,   0xFF9E },
};

static const C166ChipMmio pmb7880_pec_mmio[] = {
    { 0x0000,   0xFEB0 },
    { 0x0002,   0xFEB2 },
    { 0x0004,   0xFEB4 },
    { 0x0006,   0xFEB6 },
    { 0x0008,   0xFEB8 },
    { 0x000A,   0xFEBA },
    { 0x000C,   0xFEBC },
    { 0x000E,   0xFEBE },
    { 0x0010,   0xFEC0 },
    { 0x0012,   0xFEC2 },
    { 0x0014,   0xFEC4 },
    { 0x0016,   0xFEC6 },
    { 0x0018,   0xFEC8 },
    { 0x001A,   0xFECA },
    { 0x001C,   0xFECC },
    { 0x001E,   0xFECE },
    { 0x0020,   0xFED0 },
    { 0x0022,   0xFED2 },
    { 0x0024,   0xFED4 },
    { 0x0026,   0xFED6 },
    { 0x0028,   0xFED8 },
    { 0x002A,   0xFEDA },
    { 0x002C,   0xFEDC },
    { 0x002E,   0xFEDE },
    { 0x0030,   0xFEE0 },
    { 0x0032,   0xFEE2 },
    { 0x0034,   0xFEE4 },
    { 0x0036,   0xFEE6 },
    { 0x0038,   0xFEE8 },
    { 0x003A,   0xFEEA },
    { 0x003C,   0xFEEC },
    { 0x003E,   0xFEEE },
    { 0x0040,   0xFEF0 },
    { 0x0042,   0xFEF2 },
    { 0x0044,   0xFEF4 },
    { 0x0046,   0xFEF6 },
    { 0x0048,   0xFEF8 },
    { 0x004A,   0xFEFA },
    { 0x004C,   0xFEFC },
    { 0x004E,   0xFEFE },
    { 0x00F8,   0xFFA8 },
    { 0x010A,   0xFFBA },
};

static const int pmb7880_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7880_scu_mmio[] = {
    { 0x000E,   0xF00E },
    { 0x0070,   0xF070 },
    { 0x0074,   0xF074 },
    { 0x0076,   0xF076 },
    { 0x0078,   0xF078 },
    { 0x007A,   0xF07A },
    { 0x007C,   0xF07C },
    { 0x007E,   0xF07E },
    { 0x00C0,   0xF0C0 },
    { 0x00C2,   0xF0C2 },
    { 0x0108,   0xF108 },
    { 0x010A,   0xF10A },
    { 0x01C0,   0xF1C0 },
    { 0x01D0,   0xF1D0 },
    { 0x01D4,   0xF1D4 },
    { 0x01DA,   0xF1DA },
    { 0x01DC,   0xF1DC },
    { 0x01E0,   0xF1E0 },
    { 0x0FAA,   0xFFAA },
};

static const int pmb7880_scu_irqs[] = { 83, 84, 85, 86, 87, 88, 89, 90 };

static const C166ChipMmio pmb7880_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipMmio pmb7880_xbus_mmio[] = {
    { 0x0000,   0xF014 },
    { 0x0002,   0xF016 },
    { 0x0004,   0xF018 },
    { 0x0006,   0xF01A },
    { 0x0008,   0xF01C },
    { 0x000A,   0xF01E },
    { 0x0100,   0xF114 },
    { 0x0102,   0xF116 },
    { 0x0104,   0xF118 },
    { 0x0106,   0xF11A },
    { 0x0108,   0xF11C },
    { 0x010A,   0xF11E },
};

static const C166ChipModule pmb7880_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x44E4, 16, "FASC0",    pmb7880_asc0_mmio,  ARRAY_SIZE(pmb7880_asc0_mmio),  pmb7880_asc0_irqs,  ARRAY_SIZE(pmb7880_asc0_irqs) },
    { "EBU",    "c166-ebu",         0x0000, 16, "",         pmb7880_ebu_mmio,   ARRAY_SIZE(pmb7880_ebu_mmio),   NULL,               0 },
    { "GPT",    "c166-gpt",         0x5803, 16, "FGPT",     pmb7880_gpt_mmio,   ARRAY_SIZE(pmb7880_gpt_mmio),   pmb7880_gpt_irqs,   ARRAY_SIZE(pmb7880_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         pmb7880_itc_mmio,   ARRAY_SIZE(pmb7880_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",        0x0000, 16, "",         pmb7880_pec_mmio,   ARRAY_SIZE(pmb7880_pec_mmio),   pmb7880_pec_irqs,   ARRAY_SIZE(pmb7880_pec_irqs) },
    { "SCU",    "c166-scu",         0x0000, 16, "",         pmb7880_scu_mmio,   ARRAY_SIZE(pmb7880_scu_mmio),   pmb7880_scu_irqs,   ARRAY_SIZE(pmb7880_scu_irqs) },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     pmb7880_wdt_mmio,   ARRAY_SIZE(pmb7880_wdt_mmio),   NULL,               0 },
    { "XBUS",   "c166-xbus",        0x0000, 16, "",         pmb7880_xbus_mmio,  ARRAY_SIZE(pmb7880_xbus_mmio),  NULL,               0 },
};

const C166Chip pmb7880_chip = {
    .modules = pmb7880_modules,
    .modules_count = ARRAY_SIZE(pmb7880_modules),
};

static const C166ChipMmio pmb78xx_asc0_mmio[] = {
    { 0x0020,   0xF03E },
};

static const int pmb78xx_asc0_irqs[] = { 42 };

static const C166ChipMmio pmb78xx_gpt_mmio[] = {
    { 0x0038,   0xF0C8 },
    { 0x0014,   0xFFB2 },
};

static const int pmb78xx_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb78xx_itc_mmio[] = {
    { 0x00BE,   0xF15E },
    { 0x0054,   0xF166 },
    { 0x0046,   0xFF62 },
};

static const C166ChipMmio pmb78xx_pec_mmio[] = {
    { 0x0000,   0xFEB0 },
    { 0x0002,   0xFEB2 },
    { 0x0004,   0xFEB4 },
    { 0x0006,   0xFEB6 },
    { 0x0008,   0xFEB8 },
    { 0x000A,   0xFEBA },
    { 0x000C,   0xFEBC },
    { 0x000E,   0xFEBE },
    { 0x0010,   0xFEC0 },
    { 0x0012,   0xFEC2 },
    { 0x0014,   0xFEC4 },
    { 0x0016,   0xFEC6 },
    { 0x0018,   0xFEC8 },
    { 0x001A,   0xFECA },
    { 0x001C,   0xFECC },
    { 0x001E,   0xFECE },
    { 0x0020,   0xFED0 },
    { 0x0022,   0xFED2 },
    { 0x0024,   0xFED4 },
    { 0x0026,   0xFED6 },
    { 0x0028,   0xFED8 },
    { 0x002A,   0xFEDA },
    { 0x002C,   0xFEDC },
    { 0x002E,   0xFEDE },
    { 0x0030,   0xFEE0 },
    { 0x0032,   0xFEE2 },
    { 0x0034,   0xFEE4 },
    { 0x0036,   0xFEE6 },
    { 0x0038,   0xFEE8 },
    { 0x003A,   0xFEEA },
    { 0x003C,   0xFEEC },
    { 0x003E,   0xFEEE },
    { 0x0040,   0xFEF0 },
    { 0x0042,   0xFEF2 },
    { 0x0044,   0xFEF4 },
    { 0x0046,   0xFEF6 },
    { 0x0048,   0xFEF8 },
    { 0x004A,   0xFEFA },
    { 0x004C,   0xFEFC },
    { 0x004E,   0xFEFE },
    { 0x00F8,   0xFFA8 },
    { 0x010A,   0xFFBA },
};

static const int pmb78xx_pec_irqs[] = { 95 };

static const C166ChipMmio pmb78xx_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb78xx_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x0000, 16, "FASC0",    pmb78xx_asc0_mmio,  ARRAY_SIZE(pmb78xx_asc0_mmio),  pmb78xx_asc0_irqs,  ARRAY_SIZE(pmb78xx_asc0_irqs) },
    { "GPT",    "c166-gpt",         0x0000, 16, "FGPT",     pmb78xx_gpt_mmio,   ARRAY_SIZE(pmb78xx_gpt_mmio),   pmb78xx_gpt_irqs,   ARRAY_SIZE(pmb78xx_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         pmb78xx_itc_mmio,   ARRAY_SIZE(pmb78xx_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",        0x0000, 16, "",         pmb78xx_pec_mmio,   ARRAY_SIZE(pmb78xx_pec_mmio),   pmb78xx_pec_irqs,   ARRAY_SIZE(pmb78xx_pec_irqs) },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     pmb78xx_wdt_mmio,   ARRAY_SIZE(pmb78xx_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb78xx_chip = {
    .modules = pmb78xx_modules,
    .modules_count = ARRAY_SIZE(pmb78xx_modules),
};

static const C166ChipMmio super10_asc0_mmio[] = {
    { 0x0020,   0xFEB0 },
};

static const int super10_asc0_irqs[] = { 42 };

static const C166ChipMmio super10_gpt_mmio[] = {
    { 0x0038,   0xFE42 },
    { 0x0014,   0xFF42 },
};

static const int super10_gpt_irqs[] = { 35 };

static const C166ChipMmio super10_itc_mmio[] = {
    { 0x0100,   0xEC20, 0x8 },
    { 0x0046,   0xFF62 },
    { 0x0054,   0xFF6C },
};

static const C166ChipMmio super10_pec_mmio[] = {
    { 0x0000,   0xFEC0 },
    { 0x0002,   0xFEC2 },
    { 0x0004,   0xFEC4 },
    { 0x0006,   0xFEC6 },
    { 0x0008,   0xFEC8 },
    { 0x000A,   0xFECA },
    { 0x000C,   0xFECC },
    { 0x000E,   0xFECE },
};

static const C166ChipMmio super10_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule super10_modules[] = {
    { "ASC0",   "ifx-usart-direct", 0x0000, 16, "FASC0",    super10_asc0_mmio,  ARRAY_SIZE(super10_asc0_mmio),  super10_asc0_irqs,  ARRAY_SIZE(super10_asc0_irqs) },
    { "GPT",    "c166-gpt",         0x0000, 16, "FGPT",     super10_gpt_mmio,   ARRAY_SIZE(super10_gpt_mmio),   super10_gpt_irqs,   ARRAY_SIZE(super10_gpt_irqs) },
    { "ITC",    "c166-itc",         0x0000, 16, "",         super10_itc_mmio,   ARRAY_SIZE(super10_itc_mmio),   NULL,               0 },
    { "PEC",    "c166-pec",         0x0000, 16, "",         super10_pec_mmio,   ARRAY_SIZE(super10_pec_mmio),   NULL,               0 },
    { "WDT",    "c166-wdt",         0x0000, 16, "FCPU",     super10_wdt_mmio,   ARRAY_SIZE(super10_wdt_mmio),   NULL,               0 },
};

const C166Chip super10_chip = {
    .modules = super10_modules,
    .modules_count = ARRAY_SIZE(super10_modules),
};
