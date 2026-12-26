#include "qemu/osdep.h"
#include "chip.h"

static const Msm6250ChipSram msm6250_sram[] = {
    { 0xFFFF0000,   0x2800 },
    { 0xFFFF4000,   0x2000 },
};

const Msm6250Chip msm6250_chip = {
    .sram = msm6250_sram,
    .sram_count = ARRAY_SIZE(msm6250_sram),
};
