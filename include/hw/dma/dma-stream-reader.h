/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_DMA_DMA_STREAM_READER_H
#define HW_DMA_DMA_STREAM_READER_H

#include "hw/dma/dma-sink.h"
#include "system/physmem.h"

#define DMA_STREAM_READER_MAX_BURSTS 512

/*
 * Reads the stream that feeds a sink ahead of the guest: the reader guards
 * the source the stream has yet to read, so the sink may defer the wakes of
 * its bursts with timer_mod_deferred_ns().
 */
typedef struct DMAStreamReader DMAStreamReader;

struct DMAStreamReader {
    MemoryRegion *sink_mr;
    hwaddr sink_first;
    hwaddr sink_last;
    uint32_t sink_width;
    DMAStream *stream;
    PhysMemWriteGuard guard;
    AddressSpace *guard_as;
    hwaddr guard_start;
    hwaddr guard_end;
    int64_t horizon_ns;
    uint64_t horizon_epoch;
};

/**
 * dma_stream_reader_init:
 * @reader: the reader of the sink
 * @sink_mr: the region of the sink
 * @sink_first: the first offset in @sink_mr the stream may write to
 * @sink_last: the last offset in @sink_mr the stream may write to
 * @sink_width: the bytes of one write the sink takes in a block
 */
void dma_stream_reader_init(DMAStreamReader *reader, MemoryRegion *sink_mr,
                            hwaddr sink_first, hwaddr sink_last,
                            uint32_t sink_width);

/**
 * dma_stream_reader_set_stream:
 * @reader: the reader of the sink
 * @stream: the stream of the last block the sink took, or NULL
 */
void dma_stream_reader_set_stream(DMAStreamReader *reader, DMAStream *stream);

/**
 * dma_stream_reader_reset:
 * @reader: the reader of the sink
 *
 * Forgets the stream and removes the guard.
 */
void dma_stream_reader_reset(DMAStreamReader *reader);

/**
 * dma_stream_reader_reserve_horizon:
 * @reader: the reader of the sink
 * @wake_ns: the guest time of the next burst wake of the sink
 * @burst_bytes: the bytes the sink takes per burst request
 * @burst_ps: the time the sink needs for one burst
 * @max_bursts: the bursts the sink takes before an event the guest sees, at
 *              most DMA_STREAM_READER_MAX_BURSTS
 *
 * Guards the source of the bursts the stream feeds into the sink until an
 * event the guest sees.
 *
 * Returns: the horizon of the wake for timer_mod_deferred_ns(), the time of
 * the last guarded burst, or @wake_ns.  A horizon past @wake_ns stays while
 * qemu_virtual_deferred_epoch does not change.
 */
int64_t dma_stream_reader_reserve_horizon(DMAStreamReader *reader,
                                          int64_t wake_ns,
                                          uint32_t burst_bytes,
                                          uint64_t burst_ps,
                                          uint32_t max_bursts);

#endif
