/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/block/block-writeback.h"
#include "qemu/aio-wait.h"
#include "qemu/bitmap.h"
#include "qemu/error-report.h"
#include "system/runstate.h"

#define BLOCK_WRITEBACK_PAGE_SIZE   4096
#define BLOCK_WRITEBACK_DELAY_MS    1000

typedef struct BlockWritebackRequest BlockWritebackRequest;

struct BlockWritebackRequest {
    BlockWriteback *writeback;
    QEMUIOVector qiov;
};

static void block_writeback_done(void *opaque, int ret) {
    BlockWritebackRequest *request = opaque;
    BlockWriteback *writeback = request->writeback;

    g_free(request);
    writeback->in_flight--;
    aio_wait_kick();
    if (ret < 0) {
        error_report("%s: Can't write to the image: %d, %s", writeback->name, ret, strerror(-ret));
        exit(1);
    }
}

static void block_writeback_start_area(BlockWritebackArea *area) {
    BlockWriteback *writeback = area->writeback;
    uint64_t pages_n = DIV_ROUND_UP(area->size, BLOCK_WRITEBACK_PAGE_SIZE);
    uint64_t page = find_first_bit(area->dirty_pages, pages_n);

    while (page < pages_n) {
        uint64_t end_page = find_next_zero_bit(area->dirty_pages, pages_n, page);
        uint64_t offset = page * BLOCK_WRITEBACK_PAGE_SIZE;
        uint64_t size = MIN(end_page * BLOCK_WRITEBACK_PAGE_SIZE, area->size) - offset;
        BlockWritebackRequest *request = g_new(BlockWritebackRequest, 1);

        bitmap_clear(area->dirty_pages, page, end_page - page);
        request->writeback = writeback;
        qemu_iovec_init_buf(&request->qiov, area->storage + offset, size);
        writeback->in_flight++;
        blk_aio_pwritev(writeback->blk, area->offset + offset, &request->qiov, 0, block_writeback_done, request);

        page = find_next_bit(area->dirty_pages, pages_n, end_page);
    }
}

static void block_writeback_start(BlockWriteback *writeback) {
    BlockWritebackArea *area;

    QSLIST_FOREACH(area, &writeback->areas, next)
        block_writeback_start_area(area);
    if (writeback->save)
        writeback->save(writeback->opaque);
}

static void block_writeback_expire(void *opaque) {
    BlockWriteback *writeback = opaque;

    if (writeback->in_flight > 0) {
        block_writeback_schedule(writeback);
        return;
    }
    block_writeback_start(writeback);
}

static void block_writeback_vm_state_change(void *opaque, bool running, RunState _state) {
    BlockWriteback *writeback = opaque;

    if (running)
        return;

    timer_del(writeback->timer);
    AIO_WAIT_WHILE(NULL, writeback->in_flight > 0);
    block_writeback_start(writeback);
    AIO_WAIT_WHILE(NULL, writeback->in_flight > 0);
}

void block_writeback_init(
    BlockWriteback *writeback,
    BlockBackend *blk,
    const char *name,
    BlockWritebackSaveFunc *save,
    void *opaque
) {
    writeback->blk = blk;
    writeback->name = name;
    writeback->save = save;
    writeback->opaque = opaque;
    writeback->timer = timer_new_ms(QEMU_CLOCK_REALTIME, block_writeback_expire, writeback);
    QSLIST_INIT(&writeback->areas);
    qemu_add_vm_change_state_handler(block_writeback_vm_state_change, writeback);
}

void block_writeback_schedule(BlockWriteback *writeback) {
    if (!timer_pending(writeback->timer))
        timer_mod(writeback->timer, qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + BLOCK_WRITEBACK_DELAY_MS);
}

void block_writeback_add_area(
    BlockWriteback *writeback,
    BlockWritebackArea *area,
    uint8_t *storage,
    uint64_t offset,
    uint64_t size
) {
    area->writeback = writeback;
    area->storage = storage;
    area->offset = offset;
    area->size = size;
    area->dirty_pages = bitmap_new(DIV_ROUND_UP(size, BLOCK_WRITEBACK_PAGE_SIZE));
    QSLIST_INSERT_HEAD(&writeback->areas, area, next);
}

void block_writeback_mark_dirty(BlockWritebackArea *area, uint64_t offset, uint64_t size) {
    uint64_t first_page = offset / BLOCK_WRITEBACK_PAGE_SIZE;
    uint64_t end_page = DIV_ROUND_UP(offset + size, BLOCK_WRITEBACK_PAGE_SIZE);

    bitmap_set(area->dirty_pages, first_page, end_page - first_page);
    block_writeback_schedule(area->writeback);
}
