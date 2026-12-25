/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_SOC_CHIP_H
#define HW_IFX16_SOC_CHIP_H

/* The position of a register in the register map of its module and its data address. */
typedef struct C166ChipMmio {
    uint32_t offset;
    uint32_t addr;
} C166ChipMmio;

/* irqs are the interrupt nodes of the "irq" outputs. */
typedef struct C166ChipModule {
    const char *name;
    const char *type;
    const char *clock;
    const C166ChipMmio *mmio;
    size_t mmio_count;
    const int *irqs;
    size_t irqs_count;
} C166ChipModule;

typedef struct C166Chip {
    const C166ChipModule *modules;
    size_t modules_count;
} C166Chip;

extern const C166Chip c167_chip;
extern const C166Chip pmb7850_chip;
extern const C166Chip pmb7860_chip;
extern const C166Chip pmb7870_chip;
extern const C166Chip pmb7880_chip;
extern const C166Chip pmb78xx_chip;
extern const C166Chip super10_chip;

#endif
