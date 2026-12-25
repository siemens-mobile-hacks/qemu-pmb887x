/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"
#include "hw/core/pinmux.h"

typedef struct Omap310Chip Omap310Chip;
typedef struct Omap310ChipModule Omap310ChipModule;
typedef struct Omap310ChipDedicatedPin Omap310ChipDedicatedPin;
typedef struct Omap310ChipPad Omap310ChipPad;
typedef struct Omap310ChipPadFunction Omap310ChipPadFunction;
typedef struct Omap310ChipMmio Omap310ChipMmio;
typedef struct Omap310ChipWire Omap310ChipWire;
typedef struct Omap310ChipProp Omap310ChipProp;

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

/* The module line behind a multiplexer value of a pad; idle_level is what the input sees while deselected, or -1. */
struct Omap310ChipPadFunction {
    uint8_t mode;
    const char *module;
    const char *line;
    unsigned directions;
    int idle_level;
};

/*
 * A pin that CONFIG multiplexes or pulls. A field is a register offset and a bit position in CONFIG, the offset -1
 * when the pin has no such field; low_modes are the multiplexer values that drive the pin low.
 */
struct Omap310ChipPad {
    const char *name;
    int mux_offset;
    uint8_t mux_shift;
    int pulldown_offset;
    uint8_t pulldown_bit;
    enum PinPadPull pull;
    uint8_t low_modes;
    const Omap310ChipPadFunction *functions;
    size_t functions_count;
};

/* An MMIO region of a module beyond region 0, for example the DSP view of a UART through the MPUI. */
struct Omap310ChipMmio {
    const char *module;
    int index;
    uint32_t addr;
};

/* A property of a module that the chip fixes, given as its text value. */
struct Omap310ChipProp {
    const char *module;
    const char *name;
    const char *value;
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
    const Omap310ChipPad *pads;
    size_t pads_count;
    const Omap310ChipMmio *mmio;
    size_t mmio_count;
    const Omap310ChipProp *props;
    size_t props_count;
    const Omap310ChipWire *wires;
    size_t wires_count;
};

extern const Omap310Chip omap310_chip;
