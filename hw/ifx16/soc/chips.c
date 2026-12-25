#include "qemu/osdep.h"
#include "chip.h"

static const C166ChipMmio c167_asc0_mmio[] = {
    { 0xF03E,   0xFEB0 },
};

static const int c167_asc0_irqs[] = { 42 };

static const C166ChipMmio c167_gpt_mmio[] = {
    { 0xF0C8,   0xFE42 },
    { 0xFFB2,   0xFF42 },
};

static const int c167_gpt_irqs[] = { 35 };

static const C166ChipMmio c167_itc_mmio[] = {
    { 0x0046,   0xFF62 },
    { 0x0054,   0xFF6C },
};

static const C166ChipMmio c167_pec_mmio[] = {
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
};

static const C166ChipMmio c167_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule c167_modules[] = {
    { "ASC0",   "c166-asc0",    "",     c167_asc0_mmio, ARRAY_SIZE(c167_asc0_mmio), c167_asc0_irqs, ARRAY_SIZE(c167_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", c167_gpt_mmio,  ARRAY_SIZE(c167_gpt_mmio),  c167_gpt_irqs,  ARRAY_SIZE(c167_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     c167_itc_mmio,  ARRAY_SIZE(c167_itc_mmio),  NULL,           0 },
    { "PEC",    "c166-pec",     "",     c167_pec_mmio,  ARRAY_SIZE(c167_pec_mmio),  NULL,           0 },
    { "WDT",    "c166-wdt",     "FCPU", c167_wdt_mmio,  ARRAY_SIZE(c167_wdt_mmio),  NULL,           0 },
};

const C166Chip c167_chip = {
    .modules = c167_modules,
    .modules_count = ARRAY_SIZE(c167_modules),
};

static const C166ChipMmio pmb7850_asc0_mmio[] = {
    { 0xF03E,   0xFEB0 },
    { 0xF040,   0xFEB2 },
    { 0xF038,   0xFEB4 },
    { 0xF03A,   0xFEB6 },
    { 0xFF54,   0xFFB0 },
};

static const int pmb7850_asc0_irqs[] = { 42 };

static const C166ChipMmio pmb7850_gpt_mmio[] = {
    { 0xF0C8,   0xFE42 },
    { 0xF0CC,   0xFE46 },
    { 0xF0CE,   0xFE48 },
    { 0xFFB0,   0xFF40 },
    { 0xFFB2,   0xFF42 },
    { 0xFFB4,   0xFF44 },
    { 0xFFB6,   0xFF46 },
    { 0xFFB8,   0xFF48 },
};

static const int pmb7850_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb7850_itc_mmio[] = {
    { 0x0098,   0xF180 },
    { 0x0046,   0xFF62 },
    { 0x0054,   0xFF6C },
};

static const C166ChipMmio pmb7850_pec_mmio[] = {
    { 0xFEB8,   0xFEB8 },
    { 0xFEBA,   0xFEBA },
    { 0xFEBC,   0xFEBC },
    { 0xFEBE,   0xFEBE },
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
    { 0xFED0,   0xFED0 },
    { 0xFED2,   0xFED2 },
    { 0xFED4,   0xFED4 },
    { 0xFED6,   0xFED6 },
    { 0xFED8,   0xFED8 },
    { 0xFEDA,   0xFEDA },
    { 0xFEDC,   0xFEDC },
    { 0xFEDE,   0xFEDE },
    { 0xFEE0,   0xFEE0 },
    { 0xFEE2,   0xFEE2 },
    { 0xFEE4,   0xFEE4 },
    { 0xFEE6,   0xFEE6 },
    { 0xFEE8,   0xFEE8 },
    { 0xFEEA,   0xFEEA },
    { 0xFEEC,   0xFEEC },
    { 0xFEEE,   0xFEEE },
    { 0xFEF0,   0xFEF0 },
    { 0xFEF2,   0xFEF2 },
    { 0xFEF4,   0xFEF4 },
    { 0xFEF6,   0xFEF6 },
    { 0xFEF8,   0xFEF8 },
    { 0xFEFA,   0xFEFA },
    { 0xFEFC,   0xFEFC },
    { 0xFEFE,   0xFEFE },
    { 0xFFA8,   0xFFA8 },
    { 0xFFBA,   0xFFBA },
};

static const int pmb7850_pec_irqs[] = { 76 };

static const C166ChipMmio pmb7850_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb7850_modules[] = {
    { "ASC0",   "c166-asc0",    "",     pmb7850_asc0_mmio,  ARRAY_SIZE(pmb7850_asc0_mmio),  pmb7850_asc0_irqs,  ARRAY_SIZE(pmb7850_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", pmb7850_gpt_mmio,   ARRAY_SIZE(pmb7850_gpt_mmio),   pmb7850_gpt_irqs,   ARRAY_SIZE(pmb7850_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     pmb7850_itc_mmio,   ARRAY_SIZE(pmb7850_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",    "",     pmb7850_pec_mmio,   ARRAY_SIZE(pmb7850_pec_mmio),   pmb7850_pec_irqs,   ARRAY_SIZE(pmb7850_pec_irqs) },
    { "WDT",    "c166-wdt",     "FCPU", pmb7850_wdt_mmio,   ARRAY_SIZE(pmb7850_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb7850_chip = {
    .modules = pmb7850_modules,
    .modules_count = ARRAY_SIZE(pmb7850_modules),
};

static const C166ChipMmio pmb7860_asc0_mmio[] = {
    { 0xF036,   0xF036 },
    { 0xF038,   0xF038 },
    { 0xF03A,   0xF03A },
    { 0xF03C,   0xF03C },
    { 0xF03E,   0xF03E },
    { 0xF040,   0xF040 },
    { 0xF042,   0xF042 },
    { 0xF044,   0xF044 },
    { 0xF046,   0xF046 },
    { 0xF048,   0xF048 },
    { 0xF04A,   0xF04A },
    { 0xFF52,   0xFF52 },
    { 0xFF54,   0xFF54 },
    { 0xFF56,   0xFF56 },
    { 0xFF58,   0xFF58 },
    { 0xFF5A,   0xFF5A },
};

static const int pmb7860_asc0_irqs[] = { 44 };

static const C166ChipMmio pmb7860_gpt_mmio[] = {
    { 0xF0C4,   0xF0C4 },
    { 0xF0C6,   0xF0C6 },
    { 0xF0C8,   0xF0C8 },
    { 0xF0CA,   0xF0CA },
    { 0xF0CC,   0xF0CC },
    { 0xF0CE,   0xF0CE },
    { 0xF0D0,   0xF0D0 },
    { 0xF0D2,   0xF0D2 },
    { 0xFFB0,   0xFFB0 },
    { 0xFFB2,   0xFFB2 },
    { 0xFFB4,   0xFFB4 },
    { 0xFFB6,   0xFFB6 },
    { 0xFFB8,   0xFFB8 },
};

static const int pmb7860_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb7860_itc_mmio[] = {
    { 0x00BE,   0xF15E },
    { 0x0046,   0xFF62 },
    { 0x0058,   0xFF70 },
};

static const C166ChipMmio pmb7860_pec_mmio[] = {
    { 0xFEB0,   0xFEB0 },
    { 0xFEB2,   0xFEB2 },
    { 0xFEB4,   0xFEB4 },
    { 0xFEB6,   0xFEB6 },
    { 0xFEB8,   0xFEB8 },
    { 0xFEBA,   0xFEBA },
    { 0xFEBC,   0xFEBC },
    { 0xFEBE,   0xFEBE },
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
    { 0xFED0,   0xFED0 },
    { 0xFED2,   0xFED2 },
    { 0xFED4,   0xFED4 },
    { 0xFED6,   0xFED6 },
    { 0xFED8,   0xFED8 },
    { 0xFEDA,   0xFEDA },
    { 0xFEDC,   0xFEDC },
    { 0xFEDE,   0xFEDE },
    { 0xFEE0,   0xFEE0 },
    { 0xFEE2,   0xFEE2 },
    { 0xFEE4,   0xFEE4 },
    { 0xFEE6,   0xFEE6 },
    { 0xFEE8,   0xFEE8 },
    { 0xFEEA,   0xFEEA },
    { 0xFEEC,   0xFEEC },
    { 0xFEEE,   0xFEEE },
    { 0xFEF0,   0xFEF0 },
    { 0xFEF2,   0xFEF2 },
    { 0xFEF4,   0xFEF4 },
    { 0xFEF6,   0xFEF6 },
    { 0xFEF8,   0xFEF8 },
    { 0xFEFA,   0xFEFA },
    { 0xFEFC,   0xFEFC },
    { 0xFEFE,   0xFEFE },
    { 0xFFA8,   0xFFA8 },
    { 0xFFBA,   0xFFBA },
};

static const int pmb7860_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7860_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb7860_modules[] = {
    { "ASC0",   "c166-asc0",    "",     pmb7860_asc0_mmio,  ARRAY_SIZE(pmb7860_asc0_mmio),  pmb7860_asc0_irqs,  ARRAY_SIZE(pmb7860_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", pmb7860_gpt_mmio,   ARRAY_SIZE(pmb7860_gpt_mmio),   pmb7860_gpt_irqs,   ARRAY_SIZE(pmb7860_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     pmb7860_itc_mmio,   ARRAY_SIZE(pmb7860_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",    "",     pmb7860_pec_mmio,   ARRAY_SIZE(pmb7860_pec_mmio),   pmb7860_pec_irqs,   ARRAY_SIZE(pmb7860_pec_irqs) },
    { "WDT",    "c166-wdt",     "FCPU", pmb7860_wdt_mmio,   ARRAY_SIZE(pmb7860_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb7860_chip = {
    .modules = pmb7860_modules,
    .modules_count = ARRAY_SIZE(pmb7860_modules),
};

static const C166ChipMmio pmb7870_asc0_mmio[] = {
    { 0xF036,   0xF036 },
    { 0xF038,   0xF038 },
    { 0xF03A,   0xF03A },
    { 0xF03C,   0xF03C },
    { 0xF03E,   0xF03E },
    { 0xF040,   0xF040 },
    { 0xF042,   0xF042 },
    { 0xF044,   0xF044 },
    { 0xF046,   0xF046 },
    { 0xF048,   0xF048 },
    { 0xF04A,   0xF04A },
    { 0xFF52,   0xFF52 },
    { 0xFF54,   0xFF54 },
    { 0xFF56,   0xFF56 },
    { 0xFF58,   0xFF58 },
    { 0xFF5A,   0xFF5A },
};

static const int pmb7870_asc0_irqs[] = { 44, 45, 46, 47, 48, 49, 50, 51, 64 };

static const C166ChipMmio pmb7870_gpt_mmio[] = {
    { 0xF0C4,   0xF0C4 },
    { 0xF0C6,   0xF0C6 },
    { 0xF0C8,   0xF0C8 },
    { 0xF0CA,   0xF0CA },
    { 0xF0CC,   0xF0CC },
    { 0xF0CE,   0xF0CE },
    { 0xF0D0,   0xF0D0 },
    { 0xF0D2,   0xF0D2 },
    { 0xFFB0,   0xFFB0 },
    { 0xFFB2,   0xFFB2 },
    { 0xFFB4,   0xFFB4 },
    { 0xFFB6,   0xFFB6 },
    { 0xFFB8,   0xFFB8 },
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
    { 0xFEB0,   0xFEB0 },
    { 0xFEB2,   0xFEB2 },
    { 0xFEB4,   0xFEB4 },
    { 0xFEB6,   0xFEB6 },
    { 0xFEB8,   0xFEB8 },
    { 0xFEBA,   0xFEBA },
    { 0xFEBC,   0xFEBC },
    { 0xFEBE,   0xFEBE },
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
    { 0xFED0,   0xFED0 },
    { 0xFED2,   0xFED2 },
    { 0xFED4,   0xFED4 },
    { 0xFED6,   0xFED6 },
    { 0xFED8,   0xFED8 },
    { 0xFEDA,   0xFEDA },
    { 0xFEDC,   0xFEDC },
    { 0xFEDE,   0xFEDE },
    { 0xFEE0,   0xFEE0 },
    { 0xFEE2,   0xFEE2 },
    { 0xFEE4,   0xFEE4 },
    { 0xFEE6,   0xFEE6 },
    { 0xFEE8,   0xFEE8 },
    { 0xFEEA,   0xFEEA },
    { 0xFEEC,   0xFEEC },
    { 0xFEEE,   0xFEEE },
    { 0xFEF0,   0xFEF0 },
    { 0xFEF2,   0xFEF2 },
    { 0xFEF4,   0xFEF4 },
    { 0xFEF6,   0xFEF6 },
    { 0xFEF8,   0xFEF8 },
    { 0xFEFA,   0xFEFA },
    { 0xFEFC,   0xFEFC },
    { 0xFEFE,   0xFEFE },
    { 0xFFA8,   0xFFA8 },
    { 0xFFBA,   0xFFBA },
};

static const int pmb7870_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7870_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb7870_modules[] = {
    { "ASC0",   "c166-asc0",    "",     pmb7870_asc0_mmio,  ARRAY_SIZE(pmb7870_asc0_mmio),  pmb7870_asc0_irqs,  ARRAY_SIZE(pmb7870_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", pmb7870_gpt_mmio,   ARRAY_SIZE(pmb7870_gpt_mmio),   pmb7870_gpt_irqs,   ARRAY_SIZE(pmb7870_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     pmb7870_itc_mmio,   ARRAY_SIZE(pmb7870_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",    "",     pmb7870_pec_mmio,   ARRAY_SIZE(pmb7870_pec_mmio),   pmb7870_pec_irqs,   ARRAY_SIZE(pmb7870_pec_irqs) },
    { "WDT",    "c166-wdt",     "FCPU", pmb7870_wdt_mmio,   ARRAY_SIZE(pmb7870_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb7870_chip = {
    .modules = pmb7870_modules,
    .modules_count = ARRAY_SIZE(pmb7870_modules),
};

static const C166ChipMmio pmb7880_asc0_mmio[] = {
    { 0xF036,   0xF036 },
    { 0xF038,   0xF038 },
    { 0xF03A,   0xF03A },
    { 0xF03C,   0xF03C },
    { 0xF03E,   0xF03E },
    { 0xF040,   0xF040 },
    { 0xF042,   0xF042 },
    { 0xF044,   0xF044 },
    { 0xF046,   0xF046 },
    { 0xF048,   0xF048 },
    { 0xF04A,   0xF04A },
    { 0xFF52,   0xFF52 },
    { 0xFF54,   0xFF54 },
    { 0xFF56,   0xFF56 },
    { 0xFF58,   0xFF58 },
    { 0xFF5A,   0xFF5A },
};

static const int pmb7880_asc0_irqs[] = { 44, 45, 46, 47, 48, 49, 50, 51, 64 };

static const C166ChipMmio pmb7880_gpt_mmio[] = {
    { 0xF0C4,   0xF0C4 },
    { 0xF0C6,   0xF0C6 },
    { 0xF0C8,   0xF0C8 },
    { 0xF0CA,   0xF0CA },
    { 0xF0CC,   0xF0CC },
    { 0xF0CE,   0xF0CE },
    { 0xF0D0,   0xF0D0 },
    { 0xF0D2,   0xF0D2 },
    { 0xFFB0,   0xFFB0 },
    { 0xFFB2,   0xFFB2 },
    { 0xFFB4,   0xFFB4 },
    { 0xFFB6,   0xFFB6 },
    { 0xFFB8,   0xFFB8 },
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
    { 0xFEB0,   0xFEB0 },
    { 0xFEB2,   0xFEB2 },
    { 0xFEB4,   0xFEB4 },
    { 0xFEB6,   0xFEB6 },
    { 0xFEB8,   0xFEB8 },
    { 0xFEBA,   0xFEBA },
    { 0xFEBC,   0xFEBC },
    { 0xFEBE,   0xFEBE },
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
    { 0xFED0,   0xFED0 },
    { 0xFED2,   0xFED2 },
    { 0xFED4,   0xFED4 },
    { 0xFED6,   0xFED6 },
    { 0xFED8,   0xFED8 },
    { 0xFEDA,   0xFEDA },
    { 0xFEDC,   0xFEDC },
    { 0xFEDE,   0xFEDE },
    { 0xFEE0,   0xFEE0 },
    { 0xFEE2,   0xFEE2 },
    { 0xFEE4,   0xFEE4 },
    { 0xFEE6,   0xFEE6 },
    { 0xFEE8,   0xFEE8 },
    { 0xFEEA,   0xFEEA },
    { 0xFEEC,   0xFEEC },
    { 0xFEEE,   0xFEEE },
    { 0xFEF0,   0xFEF0 },
    { 0xFEF2,   0xFEF2 },
    { 0xFEF4,   0xFEF4 },
    { 0xFEF6,   0xFEF6 },
    { 0xFEF8,   0xFEF8 },
    { 0xFEFA,   0xFEFA },
    { 0xFEFC,   0xFEFC },
    { 0xFEFE,   0xFEFE },
    { 0xFFA8,   0xFFA8 },
    { 0xFFBA,   0xFFBA },
};

static const int pmb7880_pec_irqs[] = { 95 };

static const C166ChipMmio pmb7880_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb7880_modules[] = {
    { "ASC0",   "c166-asc0",    "",     pmb7880_asc0_mmio,  ARRAY_SIZE(pmb7880_asc0_mmio),  pmb7880_asc0_irqs,  ARRAY_SIZE(pmb7880_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", pmb7880_gpt_mmio,   ARRAY_SIZE(pmb7880_gpt_mmio),   pmb7880_gpt_irqs,   ARRAY_SIZE(pmb7880_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     pmb7880_itc_mmio,   ARRAY_SIZE(pmb7880_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",    "",     pmb7880_pec_mmio,   ARRAY_SIZE(pmb7880_pec_mmio),   pmb7880_pec_irqs,   ARRAY_SIZE(pmb7880_pec_irqs) },
    { "WDT",    "c166-wdt",     "FCPU", pmb7880_wdt_mmio,   ARRAY_SIZE(pmb7880_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb7880_chip = {
    .modules = pmb7880_modules,
    .modules_count = ARRAY_SIZE(pmb7880_modules),
};

static const C166ChipMmio pmb78xx_asc0_mmio[] = {
    { 0xF03E,   0xF03E },
};

static const int pmb78xx_asc0_irqs[] = { 42 };

static const C166ChipMmio pmb78xx_gpt_mmio[] = {
    { 0xF0C8,   0xF0C8 },
    { 0xFFB2,   0xFFB2 },
};

static const int pmb78xx_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb78xx_itc_mmio[] = {
    { 0x00BE,   0xF15E },
    { 0x0054,   0xF166 },
    { 0x0046,   0xFF62 },
};

static const C166ChipMmio pmb78xx_pec_mmio[] = {
    { 0xFEB0,   0xFEB0 },
    { 0xFEB2,   0xFEB2 },
    { 0xFEB4,   0xFEB4 },
    { 0xFEB6,   0xFEB6 },
    { 0xFEB8,   0xFEB8 },
    { 0xFEBA,   0xFEBA },
    { 0xFEBC,   0xFEBC },
    { 0xFEBE,   0xFEBE },
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
    { 0xFED0,   0xFED0 },
    { 0xFED2,   0xFED2 },
    { 0xFED4,   0xFED4 },
    { 0xFED6,   0xFED6 },
    { 0xFED8,   0xFED8 },
    { 0xFEDA,   0xFEDA },
    { 0xFEDC,   0xFEDC },
    { 0xFEDE,   0xFEDE },
    { 0xFEE0,   0xFEE0 },
    { 0xFEE2,   0xFEE2 },
    { 0xFEE4,   0xFEE4 },
    { 0xFEE6,   0xFEE6 },
    { 0xFEE8,   0xFEE8 },
    { 0xFEEA,   0xFEEA },
    { 0xFEEC,   0xFEEC },
    { 0xFEEE,   0xFEEE },
    { 0xFEF0,   0xFEF0 },
    { 0xFEF2,   0xFEF2 },
    { 0xFEF4,   0xFEF4 },
    { 0xFEF6,   0xFEF6 },
    { 0xFEF8,   0xFEF8 },
    { 0xFEFA,   0xFEFA },
    { 0xFEFC,   0xFEFC },
    { 0xFEFE,   0xFEFE },
    { 0xFFA8,   0xFFA8 },
    { 0xFFBA,   0xFFBA },
};

static const int pmb78xx_pec_irqs[] = { 95 };

static const C166ChipMmio pmb78xx_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule pmb78xx_modules[] = {
    { "ASC0",   "c166-asc0",    "",     pmb78xx_asc0_mmio,  ARRAY_SIZE(pmb78xx_asc0_mmio),  pmb78xx_asc0_irqs,  ARRAY_SIZE(pmb78xx_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", pmb78xx_gpt_mmio,   ARRAY_SIZE(pmb78xx_gpt_mmio),   pmb78xx_gpt_irqs,   ARRAY_SIZE(pmb78xx_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     pmb78xx_itc_mmio,   ARRAY_SIZE(pmb78xx_itc_mmio),   NULL,               0 },
    { "PEC",    "c166s-pec",    "",     pmb78xx_pec_mmio,   ARRAY_SIZE(pmb78xx_pec_mmio),   pmb78xx_pec_irqs,   ARRAY_SIZE(pmb78xx_pec_irqs) },
    { "WDT",    "c166-wdt",     "FCPU", pmb78xx_wdt_mmio,   ARRAY_SIZE(pmb78xx_wdt_mmio),   NULL,               0 },
};

const C166Chip pmb78xx_chip = {
    .modules = pmb78xx_modules,
    .modules_count = ARRAY_SIZE(pmb78xx_modules),
};

static const C166ChipMmio super10_asc0_mmio[] = {
    { 0xF03E,   0xFEB0 },
};

static const int super10_asc0_irqs[] = { 42 };

static const C166ChipMmio super10_gpt_mmio[] = {
    { 0xF0C8,   0xFE42 },
    { 0xFFB2,   0xFF42 },
};

static const int super10_gpt_irqs[] = { 35 };

static const C166ChipMmio super10_itc_mmio[] = {
    { 0x0100,   0xEC20 },
    { 0x0046,   0xFF62 },
    { 0x0054,   0xFF6C },
};

static const C166ChipMmio super10_pec_mmio[] = {
    { 0xFEC0,   0xFEC0 },
    { 0xFEC2,   0xFEC2 },
    { 0xFEC4,   0xFEC4 },
    { 0xFEC6,   0xFEC6 },
    { 0xFEC8,   0xFEC8 },
    { 0xFECA,   0xFECA },
    { 0xFECC,   0xFECC },
    { 0xFECE,   0xFECE },
};

static const C166ChipMmio super10_wdt_mmio[] = {
    { 0x0000,   0xFEAE },
    { 0x0002,   0xFFAE },
};

static const C166ChipModule super10_modules[] = {
    { "ASC0",   "c166-asc0",    "",     super10_asc0_mmio,  ARRAY_SIZE(super10_asc0_mmio),  super10_asc0_irqs,  ARRAY_SIZE(super10_asc0_irqs) },
    { "GPT",    "c166-gpt",     "FGPT", super10_gpt_mmio,   ARRAY_SIZE(super10_gpt_mmio),   super10_gpt_irqs,   ARRAY_SIZE(super10_gpt_irqs) },
    { "ITC",    "c166-itc",     "",     super10_itc_mmio,   ARRAY_SIZE(super10_itc_mmio),   NULL,               0 },
    { "PEC",    "c166-pec",     "",     super10_pec_mmio,   ARRAY_SIZE(super10_pec_mmio),   NULL,               0 },
    { "WDT",    "c166-wdt",     "FCPU", super10_wdt_mmio,   ARRAY_SIZE(super10_wdt_mmio),   NULL,               0 },
};

const C166Chip super10_chip = {
    .modules = super10_modules,
    .modules_count = ARRAY_SIZE(super10_modules),
};
