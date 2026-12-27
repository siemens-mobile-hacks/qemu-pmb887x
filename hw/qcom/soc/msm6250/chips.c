#include "qemu/osdep.h"
#include "chip.h"

static const int msm6250_nand_irqs[] = { 33, 34 };

static const Msm6250ChipModule msm6250_modules[] = {
    { "NAND",   "qcom-nand",    0x64000000, msm6250_nand_irqs,  ARRAY_SIZE(msm6250_nand_irqs) },
    { "INTC",   "qcom-intc",    0x84000240, NULL,               0 },
};

static const Msm6250ChipDedicatedPin msm6250_dedicated_pins[] = {
    { "D2_0",           "NAND", "D0" },
    { "D2_1",           "NAND", "D1" },
    { "D2_2",           "NAND", "D2" },
    { "D2_3",           "NAND", "D3" },
    { "D2_4",           "NAND", "D4" },
    { "D2_5",           "NAND", "D5" },
    { "D2_6",           "NAND", "D6" },
    { "D2_7",           "NAND", "D7" },
    { "GPIO33",         "NAND", "READY" },
    { "LB2_N",          "NAND", "ALE" },
    { "OE2_N",          "NAND", "RE_N" },
    { "UB2_N",          "NAND", "CLE" },
    { "WE2_N",          "NAND", "WE_N" },
    { "XMEM2_CS_N0",    "NAND", "CS_N" },
};

static const Msm6250ChipSram msm6250_sram[] = {
    { 0xFFFF0000,   0x2800 },
    { 0xFFFF4000,   0x2000 },
};

const Msm6250Chip msm6250_chip = {
    .modules = msm6250_modules,
    .modules_count = ARRAY_SIZE(msm6250_modules),
    .dedicated_pins = msm6250_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(msm6250_dedicated_pins),
    .sram = msm6250_sram,
    .sram_count = ARRAY_SIZE(msm6250_sram),
};
