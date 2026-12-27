/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_BLOCK_BLOCK_WRITEBACK_H
#define HW_BLOCK_BLOCK_WRITEBACK_H

#include "qemu/timer.h"
#include "system/block-backend.h"

/*
 * A storage chip that keeps its array in memory writes the changed pages back
 * to its image in the background, so that no guest access waits for the host.
 */
typedef struct BlockWriteback BlockWriteback;
typedef struct BlockWritebackArea BlockWritebackArea;

/**
 * BlockWritebackSaveFunc: save the state a device keeps outside of its image.
 */
typedef void BlockWritebackSaveFunc(void *opaque);

struct BlockWriteback {
    BlockBackend *blk;
    const char *name;
    BlockWritebackSaveFunc *save;
    void *opaque;
    QEMUTimer *timer;
    uint32_t in_flight;
    QSLIST_HEAD(, BlockWritebackArea) areas;
};

struct BlockWritebackArea {
    BlockWriteback *writeback;
    uint8_t *storage;
    uint64_t offset;
    uint64_t size;
    unsigned long *dirty_pages;
    QSLIST_ENTRY(BlockWritebackArea) next;
};

/**
 * block_writeback_init: write back to @blk, which must be writable.
 *
 * @name names the device in error messages. @save may be NULL.
 */
void block_writeback_init(
    BlockWriteback *writeback,
    BlockBackend *blk,
    const char *name,
    BlockWritebackSaveFunc *save,
    void *opaque
);

/**
 * block_writeback_add_area: @storage holds @size bytes of the image from @offset.
 */
void block_writeback_add_area(
    BlockWriteback *writeback,
    BlockWritebackArea *area,
    uint8_t *storage,
    uint64_t offset,
    uint64_t size
);

/**
 * block_writeback_mark_dirty: @size bytes at @offset of the storage changed.
 */
void block_writeback_mark_dirty(BlockWritebackArea *area, uint64_t offset, uint64_t size);

/**
 * block_writeback_schedule: write everything back after a short delay.
 *
 * A device calls it when the state its BlockWritebackSaveFunc saves has changed.
 */
void block_writeback_schedule(BlockWriteback *writeback);

#endif
