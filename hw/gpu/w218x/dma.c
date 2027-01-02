/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

/*
 * The memory DMA copies between the memory and the MM registers. A table is a list of descriptors that ends with
 * DMA_COMMAND.EOL.
 */

#define DWORD_BYTES 4
#define DESCRIPTOR_DWORDS 4
#define DESCRIPTOR_BYTES (DESCRIPTOR_DWORDS * DWORD_BYTES)
/* A chunk stays inside of one block of the memory map. */
#define CHUNK_BYTES 32
#define REGISTER_MASK (W218X_MM_SIZE - DWORD_BYTES)
#define STATUS_WRITABLE (W218X_DMA_STATUS_ABORT_EN | W218X_DMA_STATUS_SWAP)
/* Measured on a W2182: with DMA_STALL_ENABLE only these conditions let the DMA run, whatever the chip does. */
#define STALL_MASK_RUNNING 0xFE

enum DescriptorWord {
    DESCRIPTOR_SOURCE,
    DESCRIPTOR_DESTINATION,
    DESCRIPTOR_COMMAND,
};

static bool dma_is_stalled(W218xState *s) {
    uint32_t control = s->mm[W218X_DMA_STALL_CNTL / 4];

    return (control & W218X_DMA_STALL_CNTL_DMA_STALL_ENABLE) && !(control & STALL_MASK_RUNNING);
}

static bool dma_is_running(W218xState *s) {
    return s->dma.is_active && !dma_is_stalled(s) && !(s->mm[W218X_DMA_STATUS / 4] & W218X_DMA_STATUS_ABORT_EN);
}

static void dma_start_table(W218xState *s) {
    W218xDma *dma = &s->dma;

    if (dma->is_active || !dma->queued_tables)
        return;
    s->mm[W218X_DMA_ACT_DSCRPTR / 4] = dma->tables[0];
    dma->queued_tables--;
    memmove(&dma->tables[0], &dma->tables[1], dma->queued_tables * sizeof(dma->tables[0]));
    dma->is_active = true;
    dma->has_descriptor = false;
}

static uint32_t dma_read_descriptor_word(W218xState *s, enum DescriptorWord word) {
    uint32_t address = s->mm[W218X_DMA_ACT_DSCRPTR / 4] + word * DWORD_BYTES;
    const uint8_t *memory = w218x_get_memory(s, address, DWORD_BYTES);

    if (!memory) {
        DEBUG_GUEST_ERROR(&s->dbg, "DMA descriptor at unmapped address %08X\n", address);
        return 0;
    }
    return ldl_le_p(memory);
}

static void dma_load_descriptor(W218xState *s) {
    s->mm[W218X_DMA_SRC_ADDR / 4] = dma_read_descriptor_word(s, DESCRIPTOR_SOURCE);
    s->mm[W218X_DMA_DST_ADDR / 4] = dma_read_descriptor_word(s, DESCRIPTOR_DESTINATION);
    s->mm[W218X_DMA_COMMAND / 4] = dma_read_descriptor_word(s, DESCRIPTOR_COMMAND);
    s->dma.has_descriptor = true;
}

static void dma_read_chunk(W218xState *s, uint8_t *chunk, uint32_t bytes) {
    uint32_t command = s->mm[W218X_DMA_COMMAND / 4];
    uint32_t address = s->mm[W218X_DMA_SRC_ADDR / 4];
    uint32_t window = (command & W218X_DMA_COMMAND_SAIC) ? DWORD_BYTES : CHUNK_BYTES;

    if (command & W218X_DMA_COMMAND_SAS) {
        for (uint32_t i = 0; i < bytes; i += DWORD_BYTES)
            stl_le_p(&chunk[i], w218x_mm_read(s, (address + i % window) & REGISTER_MASK));
        return;
    }

    const uint8_t *memory = w218x_get_memory(s, address, MIN(bytes, window));
    if (!memory && w218x_sd_has_address(s, address)) {
        for (uint32_t i = 0; i < bytes; i += DWORD_BYTES)
            stl_le_p(&chunk[i], w218x_sd_read(s, address + i % window));
        return;
    }
    if (!memory) {
        DEBUG_GUEST_ERROR(&s->dbg, "DMA reads unmapped address %08X\n", address);
        return;
    }
    for (uint32_t i = 0; i < bytes; i++)
        chunk[i] = memory[i % window];
}

static void dma_write_chunk(W218xState *s, const uint8_t *chunk, uint32_t bytes) {
    uint32_t command = s->mm[W218X_DMA_COMMAND / 4];
    uint32_t address = s->mm[W218X_DMA_DST_ADDR / 4];
    uint32_t window = (command & W218X_DMA_COMMAND_DAIC) ? DWORD_BYTES : CHUNK_BYTES;

    if (command & W218X_DMA_COMMAND_DAS) {
        for (uint32_t i = 0; i < bytes; i += DWORD_BYTES) {
            uint32_t offset = (address + i % window) & REGISTER_MASK;
            uint32_t value = ldl_le_p(&chunk[i]);

            if (w218x_is_blocking_write(offset, value, false))
                s->is_silent = true;
            w218x_mm_write(s, offset, value, true);
        }
        return;
    }

    uint32_t written_bytes = MIN(bytes, window);
    uint8_t *memory = w218x_get_memory(s, address, written_bytes);
    if (!memory && w218x_sd_has_address(s, address)) {
        for (uint32_t i = 0; i < bytes; i += DWORD_BYTES)
            w218x_sd_write(s, address + i % window, ldl_le_p(&chunk[i]), DWORD_BYTES);
        return;
    }
    if (!memory) {
        DEBUG_GUEST_ERROR(&s->dbg, "DMA writes to unmapped address %08X\n", address);
        return;
    }
    for (uint32_t i = 0; i < bytes; i++)
        memory[i % window] = chunk[i];
    w218x_memory_written(s, memory, written_bytes);
}

static uint32_t dma_get_chunk_bytes(W218xState *s) {
    uint32_t bytes_left = s->mm[W218X_DMA_COMMAND / 4] & W218X_DMA_COMMAND_BYTE_COUNT;
    uint32_t source_room = CHUNK_BYTES - s->mm[W218X_DMA_SRC_ADDR / 4] % CHUNK_BYTES;
    uint32_t destination_room = CHUNK_BYTES - s->mm[W218X_DMA_DST_ADDR / 4] % CHUNK_BYTES;

    return MIN(bytes_left, MIN(source_room, destination_room));
}

static void dma_copy_chunk(W218xState *s, uint32_t bytes) {
    uint32_t *command = &s->mm[W218X_DMA_COMMAND / 4];
    uint8_t chunk[CHUNK_BYTES] = { };

    dma_read_chunk(s, chunk, bytes);
    dma_write_chunk(s, chunk, bytes);
    if (!(*command & W218X_DMA_COMMAND_SAIC))
        s->mm[W218X_DMA_SRC_ADDR / 4] += bytes;
    if (!(*command & W218X_DMA_COMMAND_DAIC))
        s->mm[W218X_DMA_DST_ADDR / 4] += bytes;
    *command -= bytes;
}

static void dma_finish_descriptor(W218xState *s) {
    uint32_t command = s->mm[W218X_DMA_COMMAND / 4];

    s->dma.has_descriptor = false;
    if (!(command & W218X_DMA_COMMAND_EOL)) {
        s->mm[W218X_DMA_ACT_DSCRPTR / 4] += DESCRIPTOR_BYTES;
        return;
    }
    s->dma.is_active = false;
    if (!(command & W218X_DMA_COMMAND_INTDIS)) {
        s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_DMA_STAT;
        w218x_irq_update(s);
    }
    dma_start_table(s);
}

/* Measured on a W2182: a copy inside of the SRAM takes one system clock per dword. */
void w218x_dma_run(W218xState *s, uint32_t clocks) {
    W218xDma *dma = &s->dma;

    if (!dma_is_running(s))
        return;

    dma->clocks_left += clocks;
    while (dma->is_active && dma->clocks_left > 0) {
        if (!dma->has_descriptor) {
            dma_load_descriptor(s);
            dma->clocks_left -= DESCRIPTOR_DWORDS;
            continue;
        }
        uint32_t bytes = dma_get_chunk_bytes(s);
        if (bytes) {
            dma_copy_chunk(s, bytes);
            dma->clocks_left -= DIV_ROUND_UP(bytes, DWORD_BYTES);
        } else {
            dma_finish_descriptor(s);
        }
    }
    if (dma->is_active) {
        w218x_engine_kick(s);
    } else {
        dma->clocks_left = 0;
    }
}

/*
 * Measured on a W2182: with a stopped DMA one table too many makes the registers of the DMA read 0 until a reset, a
 * running one takes the table when it has a place. A table started under ABORT_EN waits.
 */
void w218x_dma_queue_table(W218xState *s, uint32_t address) {
    W218xDma *dma = &s->dma;

    if (dma->queued_tables >= W218X_DMA_TABLES && !dma_is_running(s)) {
        DEBUG_GUEST_ERROR(&s->dbg, "DMA queue overflow without a running table\n");
        w218x_dma_reset(s);
        dma->is_blocked = true;
        return;
    }
    if (dma->is_blocked || dma->queued_tables == ARRAY_SIZE(dma->tables)) {
        DEBUG_GUEST_ERROR(&s->dbg, "DMA table %08X is lost\n", address);
        return;
    }
    dma->tables[dma->queued_tables++] = address & W218X_DMA_TABLE_ADDR_TABLE_ADDR;
    dma->last_table_number ^= 1;
    dma_start_table(s);
    w218x_engine_kick(s);
    w218x_engine_update(s);
}

/* Measured on a W2182: both edges of ABORT_EN drop the tables, but not those that wait for the end of a stall. */
void w218x_dma_write_status(W218xState *s, uint32_t value) {
    uint32_t *status = &s->mm[W218X_DMA_STATUS / 4];
    bool is_abort_changed = ((*status ^ value) & W218X_DMA_STATUS_ABORT_EN) != 0;

    *status = value & STATUS_WRITABLE;
    if (is_abort_changed && !dma_is_stalled(s)) {
        s->dma.is_active = false;
        s->dma.queued_tables = 0;
        s->dma.clocks_left = 0;
        w218x_engine_update(s);
    }
    w218x_engine_kick(s);
}

/* A table without a place waits in the CPU interface, and every later register access too. */
bool w218x_dma_holds_host(W218xState *s) {
    return s->dma.queued_tables > W218X_DMA_TABLES;
}

static uint32_t dma_read_status(W218xState *s) {
    const W218xDma *dma = &s->dma;
    uint32_t running_number = dma->last_table_number ^ (dma->queued_tables & 1);

    return s->mm[W218X_DMA_STATUS / 4] | (W218X_DMA_TABLES - MIN(dma->queued_tables, W218X_DMA_TABLES)) |
        (dma->last_table_number << W218X_DMA_STATUS_LAST_TABLE_NUM_SHIFT) |
        (running_number << W218X_DMA_STATUS_CURRENT_TABLE_NUM_SHIFT) |
        (dma->is_active ? W218X_DMA_STATUS_ACTIVE : 0);
}

uint32_t w218x_dma_read(W218xState *s, uint32_t offset) {
    if (s->dma.is_blocked)
        return 0;
    return offset == W218X_DMA_STATUS ? dma_read_status(s) : s->mm[offset / 4];
}

uint32_t w218x_dma_get_busy_units(W218xState *s) {
    if (!s->dma.is_active)
        return 0;
    if (dma_is_stalled(s))
        return W218X_CP_STAT_GUIDMA_BUSY | W218X_CP_STAT_CP_BUSY;
    return W218X_CP_STAT_GUIDMA_BUSY | W218X_CP_STAT_CP_BUSY | W218X_CP_STAT_MRU_BUSY | W218X_CP_STAT_MWU_BUSY;
}

static uint32_t dma_get_busy_block(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 1);

    if (!memory || memory < s->sram || memory >= s->sram + W218X_SRAM_SIZE)
        return 0;
    return W218X_MC_STATUS_INT_MEM_CH0_BUSY_STAT << ((memory - s->sram) / W218X_SRAM_BLOCK_SIZE);
}

uint32_t w218x_dma_get_busy_memory(W218xState *s) {
    uint32_t command = s->mm[W218X_DMA_COMMAND / 4];
    uint32_t blocks = 0;

    if (!s->dma.is_active || dma_is_stalled(s))
        return 0;
    if (!s->dma.has_descriptor)
        return dma_get_busy_block(s, s->mm[W218X_DMA_ACT_DSCRPTR / 4]);
    if (!(command & W218X_DMA_COMMAND_SAS))
        blocks |= dma_get_busy_block(s, s->mm[W218X_DMA_SRC_ADDR / 4]);
    if (!(command & W218X_DMA_COMMAND_DAS))
        blocks |= dma_get_busy_block(s, s->mm[W218X_DMA_DST_ADDR / 4]);
    return blocks;
}

void w218x_dma_reset(W218xState *s) {
    s->dma = (W218xDma) { };
}
