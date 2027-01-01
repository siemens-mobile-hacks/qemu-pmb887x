/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_CONFIG_H
#define HW_IFX_DSP_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "hw/ifx/wiring.h"
#include "qemu/debug-regs.h"

#define IFX_DSP_ADDRESS_SPACE_WORDS 0x10000U
#define IFX_DSP_HW_VERSION_A030 0xA030U
#define IFX_DSP_HW_VERSION_E001 0xE001U
#define IFX_DSP_HW_VERSION_E101 0xE101U

typedef struct IfxDspConfig IfxDspConfig;
typedef struct IfxDspExternal IfxDspExternal;
typedef struct IfxDspPeripheralConfig IfxDspPeripheralConfig;
typedef struct IfxDspWaitRegion IfxDspWaitRegion;

struct IfxDspPeripheralConfig {
    const char *name;
    const char *type;
    uint16_t base;
    uint16_t size;
    uint16_t ram_base;
    uint16_t ram_size;
    uint8_t ram_bits;
    const DebugRegs *regs;
    uint8_t version;
};

/* The block implements the external register of the core with this index. */
struct IfxDspExternal {
    const char *peripheral;
    uint8_t index;
};

struct IfxDspWaitRegion {
    uint16_t base;
    uint16_t size;
    uint8_t cycles;
};

struct IfxDspConfig {
    const char *name;
    uint16_t hardware_version;
    uint16_t page_field_mask;
    uint8_t program_page_shift;
    uint16_t program_rom_base;
    uint16_t program_bank_base;
    size_t program_bank_count;
    uint16_t data_rom_base;
    uint16_t data_bank_base;
    uint16_t data_bank_size;
    size_t data_bank_count;
    uint16_t shared_base;
    uint16_t shared_size;
    uint16_t y_space_base;
    uint16_t mmio_base;
    uint16_t mmio_size;
    const IfxDspPeripheralConfig *peripherals;
    size_t peripheral_count;
    const IfxWire *wires;
    size_t wire_count;
    const IfxDspExternal *externals;
    size_t external_count;
    const IfxDspWaitRegion *wait_regions;
    size_t wait_region_count;
};

const IfxDspConfig *ifx_dsp_config_find(uint16_t hardware_version);

#endif
