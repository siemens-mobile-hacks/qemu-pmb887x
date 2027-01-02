/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"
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

#define ACCESS_WINDOW_DWORDS_MIN 256

typedef struct AccessCounter AccessCounter;
typedef struct SdramField SdramField;

/* A window of MMREG_1D4 to MMREG_1EC, which have the same fields, and the place of its count. */
struct AccessCounter {
    uint16_t control;
    uint16_t result;
    uint32_t count;
    bool counts_writes;
};

static const AccessCounter ACCESS_COUNTERS[] = {
    { W218X_MMREG_1D4, W218X_MMREG_1E4, W218X_MMREG_1E4_COUNT_LO, true },
    { W218X_MMREG_1D8, W218X_MMREG_1E4, W218X_MMREG_1E4_COUNT_HI, true },
    { W218X_MMREG_1DC, W218X_MMREG_1E8, W218X_MMREG_1E8_COUNT_LO, true },
    { W218X_MMREG_1E0, W218X_MMREG_1E8, W218X_MMREG_1E8_COUNT_HI, true },
    { W218X_MMREG_1EC, W218X_MMREG_1F0, UINT32_MAX, false },
};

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

/* The DSPs use these regions as plain memory; memory_map_region serves every other address of the chip. */
static void memory_update_regions(W218xState *s) {
    const W218xMemoryMap *map = &s->memory_map;
    bool is_linear = !map->sdram_extra_column_bits && map->sdram_column_mask == SDRAM_COLUMN_MASK;
    uint32_t linear_size = is_linear ? MIN(map->sdram_size, map->sdram_bank_and_row_mask + SDRAM_COLUMN_MASK + 1) : 0;

    memory_region_transaction_begin();
    for (uint32_t i = 0; i < W218X_SRAM_BLOCKS; i++) {
        uint32_t offset = i * W218X_SRAM_BLOCK_SIZE;
        uint32_t size = map->sram_size > offset ? MIN(map->sram_size - offset, W218X_SRAM_BLOCK_SIZE) : 0;
        MemoryRegion *block = &s->sram_blocks[i];

        memory_region_set_enabled(block, size != 0);
        memory_region_set_address(block, map->sram_start + offset);
        memory_region_set_alias_offset(block, map->sram_block | (offset & map->sram_offset_mask));
        memory_region_set_size(block, MAX(size, 1));
    }
    memory_region_set_enabled(&s->sdram_linear, linear_size != 0);
    memory_region_set_size(&s->sdram_linear, MAX(linear_size, 1));
    memory_region_transaction_commit();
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
    memory_update_regions(s);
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

static bool access_counter_is_enabled(W218xState *s, const AccessCounter *counter) {
    return (s->mm[counter->control / 4] & W218X_MMREG_1D4_EN) != 0;
}

void w218x_memory_update_counter(W218xState *s, uint32_t offset) {
    s->is_counting_accesses = false;
    for (size_t i = 0; i < ARRAY_SIZE(ACCESS_COUNTERS); i++) {
        const AccessCounter *counter = &ACCESS_COUNTERS[i];

        if (access_counter_is_enabled(s, counter)) {
            s->is_counting_accesses = true;
        } else if (counter->control == offset) {
            s->mm[counter->result / 4] &= ~counter->count;
        }
    }
}

void w218x_memory_count_access(W218xState *s, uint32_t address, bool is_write) {
    for (size_t i = 0; i < ARRAY_SIZE(ACCESS_COUNTERS); i++) {
        const AccessCounter *counter = &ACCESS_COUNTERS[i];
        uint32_t window = s->mm[counter->control / 4];
        uint32_t size = ACCESS_WINDOW_DWORDS_MIN << ((window & W218X_MMREG_1D4_SIZE) >> W218X_MMREG_1D4_SIZE_SHIFT);
        uint32_t *result = &s->mm[counter->result / 4];

        if (!access_counter_is_enabled(s, counter) || counter->counts_writes != is_write)
            continue;
        if (address / sizeof(uint32_t) - (window & W218X_MMREG_1D4_FIRST) >= size)
            continue;
        uint32_t count = *result + (1u << ctz32(counter->count));
        *result = (*result & ~counter->count) | (count & counter->count);
    }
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

static uint64_t memory_map_read(void *opaque, hwaddr address, unsigned size) {
    W218xState *s = opaque;
    const uint8_t *memory = w218x_get_memory(s, address, size);

    return ldn_le_p(memory ? memory : w218x_get_unmapped_memory(s, address), size);
}

static void memory_map_write(void *opaque, hwaddr address, uint64_t value, unsigned size) {
    W218xState *s = opaque;
    uint8_t *memory = w218x_get_memory(s, address, size);

    if (!memory)
        return;
    stn_le_p(memory, size, value);
    w218x_memory_written(s, memory, size);
}

static const MemoryRegionOps memory_map_ops = {
    .read = memory_map_read,
    .write = memory_map_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
    .valid = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
};

bool w218x_memory_realize(W218xState *s, Error **errp) {
    if (!memory_region_init_ram(&s->sram_region, OBJECT(s), "w218x-sram", W218X_SRAM_SIZE, errp) ||
        !memory_region_init_ram(&s->sdram_region, OBJECT(s), "w218x-sdram", W218X_SDRAM_SIZE, errp)) {
        return false;
    }
    s->sram = memory_region_get_ram_ptr(&s->sram_region);
    s->sdram = memory_region_get_ram_ptr(&s->sdram_region);
    memory_region_init_io(&s->memory_map_region, OBJECT(s), &memory_map_ops, s, "w218x-memory-map", CHIP_MEMORY_SIZE);
    memory_region_enable_lockless_io(&s->memory_map_region);
    memory_region_add_subregion_overlap(&s->memory, 0, &s->memory_map_region, -1);
    for (uint32_t i = 0; i < W218X_SRAM_BLOCKS; i++) {
        uint32_t offset = i * W218X_SRAM_BLOCK_SIZE;

        memory_region_init_alias(&s->sram_blocks[i], OBJECT(s), "w218x-sram-block", &s->sram_region, offset,
            W218X_SRAM_BLOCK_SIZE);
        memory_region_add_subregion_overlap(&s->memory, SRAM_BASE + offset, &s->sram_blocks[i], 1);
    }
    memory_region_init_alias(&s->sdram_linear, OBJECT(s), "w218x-sdram-linear", &s->sdram_region, 0,
        W218X_SDRAM_SIZE);
    memory_region_add_subregion(&s->memory, SDRAM_BASE, &s->sdram_linear);
    memory_region_set_enabled(&s->sdram_linear, false);
    return true;
}

void w218x_memory_init(W218xState *s) {
    memory_region_init(&s->memory, OBJECT(s), "w218x-memory", CHIP_MEMORY_SIZE);
}
