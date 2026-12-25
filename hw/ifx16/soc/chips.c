#include "qemu/osdep.h"
#include "chip.h"

static const C166ChipMmio c167_asc0_mmio[] = {
    { 0x0000,   0xFEB0 },
};

static const int c167_asc0_irqs[] = { 42 };

static const C166ChipMmio c167_gpt_mmio[] = {
    { 0x0000,   0xFE42 },
    { 0x0002,   0xFF42 },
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
    { 0x0000,   0xFEB0 },
};

static const int pmb7850_asc0_irqs[] = { 42 };

static const C166ChipMmio pmb7850_gpt_mmio[] = {
    { 0x0000,   0xFE42 },
    { 0x0002,   0xFF42 },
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
    { 0x0000,   0xF03E },
};

static const int pmb7860_asc0_irqs[] = { 44 };

static const C166ChipMmio pmb7860_gpt_mmio[] = {
    { 0x0000,   0xF0C8 },
    { 0x0002,   0xFFB2 },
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
    { 0x0000,   0xF03E },
};

static const int pmb7870_asc0_irqs[] = { 42 };

static const C166ChipMmio pmb7870_gpt_mmio[] = {
    { 0x0000,   0xF0C8 },
    { 0x0002,   0xFFB2 },
};

static const int pmb7870_gpt_irqs[] = { 35 };

static const C166ChipMmio pmb7870_itc_mmio[] = {
    { 0x00BE,   0xF15E },
    { 0x0054,   0xF166 },
    { 0x0046,   0xFF62 },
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

static const C166ChipMmio super10_asc0_mmio[] = {
    { 0x0000,   0xFEB0 },
};

static const int super10_asc0_irqs[] = { 42 };

static const C166ChipMmio super10_gpt_mmio[] = {
    { 0x0000,   0xFE42 },
    { 0x0002,   0xFF42 },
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
