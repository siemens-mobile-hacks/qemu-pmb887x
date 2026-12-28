/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/rcu.h"
#include "qemu/timer.h"
#include "hw/dma/dma-stream-reader.h"

#define DMA_STREAM_READER_GUARD_BURSTS 8192
#define DMA_STREAM_READER_VISIBLE_END_BURSTS 2

void dma_stream_reader_init(DMAStreamReader *reader, MemoryRegion *sink_mr,
                            hwaddr sink_first, hwaddr sink_last,
                            uint32_t sink_width)
{
    *reader = (DMAStreamReader) {
        .sink_mr = sink_mr,
        .sink_first = sink_first,
        .sink_last = sink_last,
        .sink_width = sink_width,
    };
}

void dma_stream_reader_set_stream(DMAStreamReader *reader, DMAStream *stream)
{
    if (reader->stream != stream) {
        reader->stream = stream;
        reader->horizon_ns = 0;
    }
}

void dma_stream_reader_reset(DMAStreamReader *reader)
{
    physical_memory_unguard_writes(&reader->guard);
    reader->stream = NULL;
    reader->horizon_ns = 0;
}

static uint32_t dma_stream_reader_count_bursts(DMAStreamReader *reader,
                                               const DMAStreamState *state,
                                               uint32_t max_bursts)
{
    hwaddr length = state->dest_width;
    hwaddr offset;
    uint32_t bursts = max_bursts;

    RCU_READ_LOCK_GUARD();
    MemoryRegion *mr = address_space_translate(state->as, state->dest_addr,
                                               &offset, &length, true,
                                               MEMTXATTRS_UNSPECIFIED);
    if (mr != reader->sink_mr) {
        return 0;
    }
    if (offset < reader->sink_first || offset > reader->sink_last) {
        return 0;
    }
    if (state->is_dest_increment) {
        hwaddr sink_bytes = reader->sink_last + 1 - offset;

        bursts = MIN(bursts, sink_bytes / state->burst_bytes);
    }
    if (!state->is_device_flow_controller) {
        if (state->bursts_left <= DMA_STREAM_READER_VISIBLE_END_BURSTS) {
            return 0;
        }
        bursts = MIN(bursts, state->bursts_left -
                             DMA_STREAM_READER_VISIBLE_END_BURSTS);
    }
    return bursts;
}

static bool dma_stream_reader_guard_range(DMAStreamReader *reader,
                                          AddressSpace *as, hwaddr start,
                                          hwaddr bytes)
{
    if (!physical_memory_guard_writes(&reader->guard, as, start, bytes,
                                      qemu_clock_revoke_deferred_cb, NULL)) {
        return false;
    }

    reader->guard_as = as;
    reader->guard_start = start;
    reader->guard_end = start + bytes;
    return true;
}

static bool dma_stream_reader_guard_source(DMAStreamReader *reader,
                                           const DMAStreamState *state,
                                           uint32_t bursts)
{
    hwaddr needed_bytes = (hwaddr) (bursts +
                                    DMA_STREAM_READER_VISIBLE_END_BURSTS) *
                          state->burst_bytes;
    hwaddr needed_end = state->source_addr + needed_bytes;
    bool is_guarded = reader->guard.length && reader->guard_as == state->as &&
                      state->source_addr >= reader->guard_start &&
                      needed_end <= reader->guard_end;
    if (is_guarded) {
        return true;
    }

    /* The next transfers of a frame usually continue in the window */
    hwaddr window_bytes = (hwaddr) DMA_STREAM_READER_GUARD_BURSTS *
                          state->burst_bytes;
    return dma_stream_reader_guard_range(reader, state->as, state->source_addr,
                                         MAX(window_bytes, needed_bytes)) ||
           dma_stream_reader_guard_range(reader, state->as, state->source_addr,
                                         needed_bytes);
}

int64_t dma_stream_reader_reserve_horizon(DMAStreamReader *reader,
                                          int64_t wake_ns,
                                          uint32_t burst_bytes,
                                          uint64_t burst_ps,
                                          uint32_t max_bursts)
{
    DMAStreamState state = { 0 };

    if (!qemu_virtual_timers_on_vcpu) {
        return wake_ns;
    }
    bool is_cached = wake_ns < reader->horizon_ns && reader->guard.length &&
                     reader->horizon_epoch == qemu_virtual_deferred_epoch;
    if (is_cached) {
        return reader->horizon_ns;
    }

    reader->horizon_ns = 0;
    if (!reader->stream || !reader->stream->get_state(reader->stream, &state)) {
        return wake_ns;
    }
    if (state.dest_width != reader->sink_width ||
        state.burst_bytes != burst_bytes) {
        return wake_ns;
    }
    if (state.request_ns * 1000 >= burst_ps) {
        return wake_ns;
    }
    uint32_t bursts = dma_stream_reader_count_bursts(reader, &state,
                                                     max_bursts);
    if (bursts < 2 || burst_ps == 0) {
        return wake_ns;
    }
    if (!dma_stream_reader_guard_source(reader, &state, bursts)) {
        return wake_ns;
    }

    reader->horizon_ns = wake_ns + (int64_t) ((bursts - 1) * burst_ps / 1000);
    reader->horizon_epoch = qemu_virtual_deferred_epoch;
    return reader->horizon_ns;
}
