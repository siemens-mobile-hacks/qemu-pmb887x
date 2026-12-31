/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_SOC_CHIP_H
#define HW_IFX16_SOC_CHIP_H

#include "hw/core/pinmux.h"

/*
 * The position of a register in the register map of its module and its data address.
 * The size is zero for a register and not zero for a memory of the module.
 */
typedef struct C166ChipMmio {
    uint32_t offset;
    uint32_t addr;
    uint32_t size;
} C166ChipMmio;

/* irqs are the interrupt nodes of the "irq" outputs. */
typedef struct C166ChipModule {
    const char *name;
    const char *type;
    uint32_t id;
    uint32_t width;
    const char *clock;
    const C166ChipMmio *mmio;
    size_t mmio_count;
    const int *irqs;
    size_t irqs_count;
} C166ChipModule;

/* The modules at [address, address + size) are visible only through the X-Bus window. */
typedef struct C166ChipXbusWindow {
    int window;
    uint32_t address;
    uint32_t size;
} C166ChipXbusWindow;

/* A register with a fixed value. */
typedef struct C166ChipConstant {
    const char *name;
    uint32_t address;
    uint16_t value;
} C166ChipConstant;

/* The pads are children of the module PORT with the same names. */
typedef struct C166ChipPad {
    const char *name;
} C166ChipPad;

typedef struct C166ChipGpioFunction {
    const char *pad;
    int function;
    const char *module;
    const char *line;
    unsigned directions;
} C166ChipGpioFunction;

typedef struct C166ChipDedicatedPin {
    const char *name;
    const char *module;
    const char *line;
} C166ChipDedicatedPin;

typedef struct C166ChipProperty {
    const char *module;
    const char *name;
    const char *value;
} C166ChipProperty;

typedef struct C166ChipWire {
    const char *out_device;
    const char *out_line;
    int out_n;
    const char *in_device;
    const char *in_line;
    int in_n;
} C166ChipWire;

typedef struct C166Chip {
    /* NULL when the machine has to choose the core. */
    const char *cpu_model;
    const C166ChipModule *modules;
    size_t modules_count;
    const C166ChipXbusWindow *xbus_windows;
    size_t xbus_windows_count;
    const C166ChipConstant *constants;
    size_t constants_count;
    const C166ChipPad *pads;
    size_t pads_count;
    const C166ChipGpioFunction *gpios;
    size_t gpios_count;
    const C166ChipDedicatedPin *dedicated_pins;
    size_t dedicated_pins_count;
    const C166ChipProperty *properties;
    size_t properties_count;
    const C166ChipWire *wires;
    size_t wires_count;
    /* NULL without a boot ROM. */
    const uint8_t *brom;
    size_t brom_size;
    uint32_t brom_base;
    /* The SRAM on the chip as seen with ROMS1 = 1, zero without it. */
    uint32_t sram_base;
    uint32_t sram_size;
    /* The RAM behind an X-Bus window at the usual address of the window, zero without it. */
    uint32_t xbus_ram_base;
    uint32_t xbus_ram_size;
} C166Chip;

extern const C166Chip c167_chip;
extern const C166Chip pmb7850_chip;
extern const C166Chip pmb7860_chip;
extern const C166Chip pmb7870_chip;
extern const C166Chip pmb7880_chip;
extern const C166Chip pmb78xx_chip;
extern const C166Chip super10_chip;

#endif
