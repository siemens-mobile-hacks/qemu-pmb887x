/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"
#include "hw/core/pinmux.h"

typedef struct Msm6250Chip Msm6250Chip;
typedef struct Msm6250ChipModule Msm6250ChipModule;
typedef struct Msm6250ChipPinFunction Msm6250ChipPinFunction;
typedef struct Msm6250ChipGpio Msm6250ChipGpio;
typedef struct Msm6250ChipDedicatedPin Msm6250ChipDedicatedPin;
typedef struct Msm6250ChipWindow Msm6250ChipWindow;
typedef struct Msm6250ChipSram Msm6250ChipSram;

struct Msm6250ChipModule {
    const char *name;
    const char *type;
    uint32_t id;
    uint32_t base;
    const int *irqs;
    size_t irqs_count;
};

struct Msm6250ChipPinFunction {
    int gpio;
    const char *module;
    const char *line;
    unsigned directions;
};

struct Msm6250ChipGpio {
    const char *name;
    enum PinPadPull pull;
};

struct Msm6250ChipDedicatedPin {
    const char *name;
    const char *module;
    const char *line;
};

struct Msm6250ChipWindow {
    uint32_t base;
    uint32_t size;
    const char *module;
    int region;
};

struct Msm6250ChipSram {
    uint32_t base;
    uint32_t size;
};

struct Msm6250Chip {
    const Msm6250ChipModule *modules;
    size_t modules_count;
    const Msm6250ChipPinFunction *pin_functions;
    size_t pin_functions_count;
    const Msm6250ChipGpio *gpios;
    size_t gpios_count;
    const Msm6250ChipDedicatedPin *dedicated_pins;
    size_t dedicated_pins_count;
    const Msm6250ChipWindow *windows;
    size_t windows_count;
    const Msm6250ChipSram *sram;
    size_t sram_count;
};

extern const Msm6250Chip msm6250_chip;
