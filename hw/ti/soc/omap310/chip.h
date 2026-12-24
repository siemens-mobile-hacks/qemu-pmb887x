/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"

typedef struct Omap310Chip Omap310Chip;
typedef struct Omap310ChipModule Omap310ChipModule;
typedef struct Omap310ChipDedicatedPin Omap310ChipDedicatedPin;
typedef struct Omap310ChipMmio Omap310ChipMmio;
typedef struct Omap310ChipWire Omap310ChipWire;

enum Omap310Pull {
    OMAP310_PULL_NONE,
    OMAP310_PULL_PULLUP,
    OMAP310_PULL_PULLDOWN,
};

enum Omap310ChipWireKind {
    OMAP310_CHIP_CONNECT,
    OMAP310_CHIP_CLOCK,
    OMAP310_CHIP_LINK,
};

struct Omap310ChipModule {
    const char *name;
    const char *type;
    uint32_t base;
    const char *clock;
    const int *irqs;
    size_t irqs_count;
};

struct Omap310ChipDedicatedPin {
    const char *name;
    const char *module;
    const char *line;
    enum Omap310Pull pull;
};

/* An MMIO region of a module beyond region 0, for example the DSP view of a UART through the MPUI. */
struct Omap310ChipMmio {
    const char *module;
    int index;
    uint32_t addr;
};

/* For a LINK, out_line names the link property of out_device that points to in_device. */
struct Omap310ChipWire {
    enum Omap310ChipWireKind kind;
    const char *out_device;
    const char *out_line;
    int out_n;
    const char *in_device;
    const char *in_line;
    int in_n;
};

struct Omap310Chip {
    uint32_t sram_base;
    uint32_t sram_size;
    const Omap310ChipModule *modules;
    size_t modules_count;
    const Omap310ChipDedicatedPin *dedicated_pins;
    size_t dedicated_pins_count;
    const Omap310ChipMmio *mmio;
    size_t mmio_count;
    const Omap310ChipWire *wires;
    size_t wires_count;
};

extern const Omap310Chip omap310_chip;
