/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/osdep.h"

#define PMB887X_GPIO_DIR_IN     (1 << 0)
#define PMB887X_GPIO_DIR_OUT    (1 << 1)

typedef struct Pmb887xChip Pmb887xChip;
typedef struct Pmb887xChipModule Pmb887xChipModule;
typedef struct Pmb887xChipGpioFunction Pmb887xChipGpioFunction;
typedef struct Pmb887xChipDma Pmb887xChipDma;
typedef struct Pmb887xChipPad Pmb887xChipPad;
typedef struct Pmb887xChipDedicatedPin Pmb887xChipDedicatedPin;
typedef struct Pmb887xChipProperty Pmb887xChipProperty;
typedef struct Pmb887xChipWire Pmb887xChipWire;
typedef struct Pmb887xChipMmio Pmb887xChipMmio;

enum Pmb887xGpioPull {
    PMB887X_GPIO_PULL_NONE,
    PMB887X_GPIO_PULL_UP,
    PMB887X_GPIO_PULL_DOWN,
};

enum Pmb887xChipWireKind {
    PMB887X_CHIP_CONNECT,
    PMB887X_CHIP_CLOCK,
    PMB887X_CHIP_LINK,
};

struct Pmb887xChipGpioFunction {
    const char *line;
    int pin;
    int alt;
    uint32_t directions;
    enum Pmb887xGpioPull pull;
};

struct Pmb887xChipDma {
    const char *channel;
    int request;
    int sel;
};

struct Pmb887xChipModule {
    const char *name;
    const char *type;
    uint32_t id;
    uint32_t base;
    const char *clock;
    const char *bus;
    const char *wrapper;
    const int *irqs;
    size_t irqs_count;
    const Pmb887xChipGpioFunction *gpios;
    size_t gpios_count;
    const Pmb887xChipDma *dma;
    size_t dma_count;
};

struct Pmb887xChipPad {
    const char *name;
    uint32_t reset;
};

struct Pmb887xChipDedicatedPin {
    const char *name;
    const char *module;
    const char *line;
};

struct Pmb887xChipProperty {
    const char *module;
    const char *name;
    const char *value;
};

/* For a LINK, out_line names the link property of out_device that points to in_device. */
struct Pmb887xChipWire {
    enum Pmb887xChipWireKind kind;
    const char *out_device;
    const char *out_line;
    int out_n;
    const char *in_device;
    const char *in_line;
    int in_n;
};

struct Pmb887xChipMmio {
    const char *module;
    int index;
    uint32_t addr;
};

struct Pmb887xChip {
    int icache_kb;
    bool has_jazelle;
    bool has_move;
    uint32_t chip_id;
    uint32_t default_revision;
    uint32_t default_uid[3];
    uint32_t sram_base;
    uint32_t sram_size;
    uint32_t sram_mirrors_start;
    uint32_t sram_mirrors_end;
    uint32_t sram_mirrors_step;
    uint32_t brom_base;
    uint16_t dsp_hardware_version;
    uint16_t dsp_rom_version;
    const Pmb887xChipModule *modules;
    size_t modules_count;
    const Pmb887xChipPad *pads;
    size_t pads_count;
    const Pmb887xChipDedicatedPin *dedicated_pins;
    size_t dedicated_pins_count;
    const char *const *irq_names;
    size_t irq_names_count;
    const Pmb887xChipProperty *properties;
    size_t properties_count;
    const Pmb887xChipWire *wires;
    size_t wires_count;
    const Pmb887xChipMmio *mmio;
    size_t mmio_count;
};

extern const Pmb887xChip pmb8875_chip;
extern const Pmb887xChip pmb8876_chip;
