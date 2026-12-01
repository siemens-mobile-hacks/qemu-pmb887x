/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * SD card block I/O for emscripten builds.
 *
 * The block layer runs coroutines, which only the main loop thread can
 * (Asyncify), and a card controller calls the card from the vCPU thread
 * (MMIO, its transfer timers).  sd.c's block I/O from that thread runs
 * here: as a bottom half on the main loop, while the vCPU waits with the
 * BQL dropped.  The main loop may unbind the card meanwhile (sd-slot's
 * "inserted"), so the card and its BlockBackend are held until the
 * bottom half is done, and a card that was unbound is released from the
 * main loop, after its caller has returned.
 */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/thread.h"
#include "qom/object.h"
#include "hw/core/qdev.h"
#include "sd-wasm.h"

typedef struct {
    BlockBackend *blk;
    int64_t addr;
    int64_t len;
    uint8_t *buf;
    bool is_write;
    int ret;
    QemuEvent done;
} SDWasmBlkIO;

static void sd_wasm_blk_io_bh(void *opaque)
{
    SDWasmBlkIO *io = opaque;

    io->ret = io->is_write ? blk_pwrite(io->blk, io->addr, io->len, io->buf, 0)
                           : blk_pread(io->blk, io->addr, io->len, io->buf, 0);
    qemu_event_set(&io->done);
}

/*
 * The slot let the card go while its caller waited.  The caller is still
 * inside the card's code, so the last reference goes from the main loop,
 * which gets the BQL only after the vCPU thread has left the device.
 */
static void sd_wasm_unref_bh(void *opaque)
{
    object_unref(opaque);
}

int sd_wasm_blk_io(Object *owner, BlockBackend *blk, int64_t addr, int64_t len,
                   uint8_t *buf, bool is_write)
{
    SDWasmBlkIO io = { .blk = blk, .addr = addr, .len = len, .buf = buf,
                       .is_write = is_write };
    bool locked = bql_locked();
    bool lazy = false;

    object_ref(owner);
    blk_ref(blk);
    qemu_event_init(&io.done, false);
    aio_bh_schedule_oneshot(qemu_get_aio_context(), sd_wasm_blk_io_bh, &io);
    if (locked) {
        lazy = bql_unlock_for_wait();
    }
    qemu_event_wait(&io.done);
    if (locked) {
        bql_lock_after_wait(lazy);
    }
    qemu_event_destroy(&io.done);
    blk_unref(blk);
    if (locked && !qdev_get_parent_bus(DEVICE(owner))) {
        aio_bh_schedule_oneshot(qemu_get_aio_context(), sd_wasm_unref_bh,
                                owner);
    } else {
        object_unref(owner);
    }
    return io.ret;
}
