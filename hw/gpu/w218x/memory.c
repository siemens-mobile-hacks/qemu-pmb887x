/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "exec/translation-block.h"
#include "system/physmem.h"
#include "system/ramlist.h"

#include "regs.h"
#include "w218x.h"

#define CHIP_MEMORY_SIZE 0x1000000
#define SRAM_BASE 0x100000
#define SRAM_ALIAS_MASK 0xFFFF
#define SDRAM_BASE 0x800000
#define LOCATION_UNIT_BITS 8
#define SDRAM_COLUMN_MASK 0x1FF
#define SDRAM_BANK_AND_ROW_SHIFT 9
#define SDRAM_ROW_BITS_MIN 9
#define SDRAM_LAYOUT_BLOCK_MAX 0x100
#define SDRAM_LAYOUT_32BIT_BLOCK SDRAM_LAYOUT_BLOCK_MAX
#define SDRAM_LAYOUT_CFG24_BLOCK 0x80
#define BROKEN_SDRAM_LOST_ADDRESS_BIT 4

typedef struct SdramField SdramField;

struct SdramField {
    uint16_t offset;
    uint32_t mask;
    uint32_t working_values;
};

/* Measured on a W2182: the in-package SDRAM returns the right data only with these values. */
static const SdramField SDRAM_FIELDS[] = {
    { W218X_MEM_EXT_CNTL, W218X_MEM_EXT_CNTL_MEM_WDOE_CNTL, BIT(1) },
    { W218X_MEM_EXT_CNTL, W218X_MEM_EXT_CNTL_UNK7, BIT(0) },
    { W218X_MEM_EXT_CNTL, W218X_MEM_EXT_CNTL_UNK22, BIT(0) | BIT(1) | BIT(4) | BIT(5) },
    { W218X_MEM_EXT_CNTL, W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCK, BIT(0) },
    { W218X_MEM_EXT_CNTL, W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCKE, BIT(0) },
    { W218X_MEM_SDRAM_MODE_REG, W218X_MEM_SDRAM_MODE_REG_MEM_READ_LATENCY, BIT(0) },
    { W218X_MEM_SDRAM_MODE_REG, W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_LATENCY, BIT(0) | BIT(1) | BIT(3) },
    { W218X_MEM_SDRAM_MODE_REG, W218X_MEM_SDRAM_MODE_REG_MEM_CAS_LATENCY, BIT(0) | BIT(3) },
    { W218X_MEM_SDRAM_MODE_REG, W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_EXTEND, BIT(1) },
    { W218X_MC_EXT_BLK_CNTL, W218X_MC_EXT_BLK_CNTL_UNK0, BIT(0) },
    { W218X_MC_EXT_BLK_CNTL, W218X_MC_EXT_BLK_CNTL_UNK25, BIT(0) },
};

static bool sdram_is_interface_working(W218xState *s) {
    for (size_t i = 0; i < ARRAY_SIZE(SDRAM_FIELDS); i++) {
        const SdramField *field = &SDRAM_FIELDS[i];
        uint32_t value = (s->mm[field->offset / 4] & field->mask) >> ctz32(field->mask);

        if (!(field->working_values & BIT(value)))
            return false;
    }
    return true;
}

static void sdram_swap_blocks(W218xState *s, uint32_t block_size) {
    uint8_t saved[SDRAM_LAYOUT_BLOCK_MAX];

    for (uint32_t offset = 0; offset < W218X_SDRAM_SIZE; offset += 2 * block_size) {
        uint8_t *low = &s->sdram[offset];
        uint8_t *high = low + block_size;

        memcpy(saved, low, block_size);
        memcpy(low, high, block_size);
        memcpy(high, saved, block_size);
    }
    w218x_memory_written(s, s->sdram, W218X_SDRAM_SIZE);
}

/*
 * Measured on a W2182: data written with one value of these bits are elsewhere in the same few KiB with the other
 * value. The real places are not known: here every bit exchanges blocks of its own size.
 */
static void sdram_update_layout(W218xState *s) {
    bool is_32bit = (s->mm[W218X_MEM_SDRAM_MODE_REG / 4] & W218X_MEM_SDRAM_MODE_REG_DATA_BUS_32BIT) != 0;
    bool is_cfg24 = (s->mm[W218X_MC_EXT_BLK_CNTL / 4] & W218X_MC_EXT_BLK_CNTL_EXT_MEM_CFG24) != 0;

    if (is_32bit != s->sdram_is_32bit)
        sdram_swap_blocks(s, SDRAM_LAYOUT_32BIT_BLOCK);
    if (is_cfg24 != s->sdram_is_cfg24)
        sdram_swap_blocks(s, SDRAM_LAYOUT_CFG24_BLOCK);
    s->sdram_is_32bit = is_32bit;
    s->sdram_is_cfg24 = is_cfg24;
}

/* Measured on a W2182: a disabled block of the SRAM is replaced by the other one. */
static void sram_update_map(W218xState *s) {
    W218xMemoryMap *map = &s->memory_map;
    uint32_t location = s->mm[W218X_MC_FB_LOCATION / 4];
    uint32_t blocks = s->mm[W218X_MEM_CNTL / 4] & (W218X_MEM_CNTL_EN_MEM_CH0 | W218X_MEM_CNTL_EN_MEM_CH1);
    uint32_t start = extract32(location, W218X_MC_FB_LOCATION_MC_FB_START_SHIFT, 16) << LOCATION_UNIT_BITS;
    uint32_t end = (extract32(location, W218X_MC_FB_LOCATION_MC_FB_TOP_SHIFT, 16) + 1) << LOCATION_UNIT_BITS;

    map->sram_start = start;
    map->sram_size = end > start ? MIN(end - start, W218X_SRAM_SIZE) : 0;
    map->sram_offset_mask = W218X_SRAM_SIZE - 1;
    map->sram_block = 0;
    if (blocks == W218X_MEM_CNTL_EN_MEM_CH0) {
        map->sram_offset_mask = W218X_SRAM_BLOCK_SIZE - 1;
    } else if (blocks == W218X_MEM_CNTL_EN_MEM_CH1) {
        map->sram_offset_mask = W218X_SRAM_BLOCK_SIZE - 1;
        map->sram_block = W218X_SRAM_BLOCK_SIZE;
    }
}

/* Measured on a W2182: the offset holds column, bank and row from the low bits up, MC_EXT_MEM_START has no effect. */
static void sdram_update_map(W218xState *s, bool is_open) {
    W218xMemoryMap *map = &s->memory_map;
    uint32_t location = s->mm[W218X_MC_EXT_MEM_LOCATION / 4];
    uint32_t geometry = s->mm[W218X_MC_EXT_BLK_CNTL / 4];
    uint32_t end = (extract32(location, W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_TOP_SHIFT, 16) + 1) << LOCATION_UNIT_BITS;
    uint32_t row_bits = SDRAM_ROW_BITS_MIN + extract32(geometry, W218X_MC_EXT_BLK_CNTL_ROW_BITS_SHIFT, 2);
    uint32_t bank_and_row_mask = MAKE_64BIT_MASK(SDRAM_BANK_AND_ROW_SHIFT, row_bits + 1);

    map->sdram_size = is_open && end > SDRAM_BASE ? end - SDRAM_BASE : 0;
    map->sdram_extra_column_bits = extract32(geometry, W218X_MC_EXT_BLK_CNTL_COL_BITS_SHIFT, 2);
    map->sdram_bank_and_row_mask = bank_and_row_mask & (W218X_SDRAM_SIZE - 1);
    map->sdram_column_mask = SDRAM_COLUMN_MASK;
    /* Measured on a W2182 for two of the fields: every second word is wrong. */
    if (!sdram_is_interface_working(s))
        map->sdram_column_mask &= ~BROKEN_SDRAM_LOST_ADDRESS_BIT;
}

void w218x_memory_update(W218xState *s) {
    uint32_t control = s->mm[W218X_MEM_EXT_CNTL / 4];
    bool is_enabled = (control & W218X_MEM_EXT_CNTL_MEM_EXT_ENABLE) != 0;
    bool is_powered_down = (control & W218X_MEM_EXT_CNTL_MEM_POWER_DOWN) != 0;
    bool is_reset = (s->mm[W218X_MEM_SDRAM_MODE_REG / 4] & W218X_MEM_SDRAM_MODE_REG_MEM_SDRAM_RESET) != 0;
    uint32_t status = s->mm[W218X_MC_STATUS / 4];

    s->sdram_started = is_enabled && (s->sdram_started || is_reset);
    status &= ~(W218X_MC_STATUS_MEM_POWER_UP_STAT | W218X_MC_STATUS_MEM_POWER_DOWN_STAT);
    if (s->sdram_started)
        status |= W218X_MC_STATUS_MEM_POWER_UP_STAT;
    if (is_enabled && is_powered_down)
        status |= W218X_MC_STATUS_MEM_POWER_DOWN_STAT;
    s->mm[W218X_MC_STATUS / 4] = status;

    bool is_open = power_input_is_on(&s->i_vdd) && s->sdram_started && !is_powered_down;
    if (is_open)
        sdram_update_layout(s);
    sram_update_map(s);
    sdram_update_map(s, is_open);
    memory_region_set_enabled(&s->sdram_region, is_open);
}

uint8_t *w218x_get_memory(W218xState *s, uint32_t address, uint32_t size) {
    const W218xMemoryMap *map = &s->memory_map;
    uint32_t sram_offset = address - map->sram_start;
    uint32_t sdram_offset = address - SDRAM_BASE;

    if (sram_offset < map->sram_size) {
        uint32_t cell = map->sram_block | (sram_offset & map->sram_offset_mask);
        return size <= W218X_SRAM_SIZE - cell ? &s->sram[cell] : NULL;
    }
    if (sdram_offset < map->sdram_size) {
        uint32_t bank_and_row = (sdram_offset >> map->sdram_extra_column_bits) & map->sdram_bank_and_row_mask;
        uint32_t cell = (sdram_offset & map->sdram_column_mask) | bank_and_row;
        return size <= W218X_SDRAM_SIZE - cell ? &s->sdram[cell] : NULL;
    }
    return NULL;
}

const uint8_t *w218x_get_unmapped_memory(W218xState *s, uint32_t address) {
    return &s->sram[address & SRAM_ALIAS_MASK];
}

void w218x_memory_written(W218xState *s, const uint8_t *memory, uint32_t size) {
    bool is_sram = memory >= s->sram && memory < s->sram + W218X_SRAM_SIZE;
    ram_addr_t start = is_sram ? memory_region_get_ram_addr(&s->sram_region) + (memory - s->sram)
                               : memory_region_get_ram_addr(&s->sdram_region) + (memory - s->sdram);

    if (physical_memory_range_includes_clean(start, size, 1 << DIRTY_MEMORY_CODE))
        tb_invalidate_phys_range(NULL, start, start + size - 1);
}

void w218x_sdram_clear(W218xState *s) {
    memset(s->sdram, 0, W218X_SDRAM_SIZE);
    w218x_memory_written(s, s->sdram, W218X_SDRAM_SIZE);
}

void w218x_memory_clear(W218xState *s) {
    memset(s->sram, 0, W218X_SRAM_SIZE);
    w218x_memory_written(s, s->sram, W218X_SRAM_SIZE);
    w218x_sdram_clear(s);
}

bool w218x_memory_realize(W218xState *s, Error **errp) {
    if (!memory_region_init_ram(&s->sram_region, OBJECT(s), "w218x-sram", W218X_SRAM_SIZE, errp) ||
        !memory_region_init_ram(&s->sdram_region, OBJECT(s), "w218x-sdram", W218X_SDRAM_SIZE, errp)) {
        return false;
    }
    s->sram = memory_region_get_ram_ptr(&s->sram_region);
    s->sdram = memory_region_get_ram_ptr(&s->sdram_region);
    memory_region_add_subregion(&s->memory, SRAM_BASE, &s->sram_region);
    memory_region_add_subregion(&s->memory, SDRAM_BASE, &s->sdram_region);
    memory_region_set_enabled(&s->sdram_region, false);
    return true;
}

void w218x_memory_init(W218xState *s) {
    memory_region_init(&s->memory, OBJECT(s), "w218x-memory", CHIP_MEMORY_SIZE);
}
