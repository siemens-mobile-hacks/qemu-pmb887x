/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_DMA_DMA_SINK_H
#define HW_DMA_DMA_SINK_H

#include "qom/object.h"
#include "system/memory.h"

/*
 * A device that takes a run of DMA writes in one call, so the DMA controller
 * does not dispatch every transfer through the memory API.
 */
#define TYPE_DMA_SINK "dma-sink"
typedef struct DMASink DMASink;
typedef struct DMASinkClass DMASinkClass;
typedef struct DMAStream DMAStream;
typedef struct DMAStreamState DMAStreamState;

struct DMAStreamState {
    AddressSpace *as;
    hwaddr source_addr;
    hwaddr dest_addr;
    uint32_t dest_width;
    bool is_dest_increment;
    uint32_t burst_bytes;
    bool is_device_flow_controller;
    /* From a request to the end of its burst; 0 when it is served at once */
    uint64_t request_ns;
    /* Valid only when the controller ends the transfer */
    uint32_t bursts_left;
};

/*
 * A memory-to-device transfer of a DMA controller paced by device requests,
 * owned by the controller for its whole life.
 *
 * @get_state describes the transfer, or returns false when the controller
 * cannot promise that it reads increasing source addresses and that no other
 * transfer of it writes outside RAM.
 *
 * @read_bursts moves the next @bursts bursts of the transfer into @data, as
 * the controller would write them to the device on as many burst requests;
 * the caller takes no more bursts than the last state allows.
 */
struct DMAStream {
    void *controller;
    bool (*get_state)(DMAStream *stream, DMAStreamState *state);
    void (*read_bursts)(DMAStream *stream, uint8_t *data, uint32_t bursts);
};

DECLARE_CLASS_CHECKERS(DMASinkClass, DMA_SINK, TYPE_DMA_SINK)
#define DMA_SINK(obj) INTERFACE_CHECK(DMASink, (obj), TYPE_DMA_SINK)

struct DMASinkClass {
    InterfaceClass parent_class;
    /*
     * Accepts @count transfers of @width bytes only when the result equals
     * @count sequential bus writes at the current time; returns false without
     * side effects otherwise.  @stream is the transfer the block belongs to,
     * or NULL.
     */
    bool (*write_block)(DMASink *sink, MemoryRegion *mr, hwaddr addr,
                        const uint8_t *data, uint32_t width, uint32_t count,
                        bool is_increment, DMAStream *stream);
};

/* [start, end) maps @mr from start_offset until the address space changes */
typedef struct DMASinkCache {
    AddressSpace *as;
    MemoryListener listener;
    MemoryRegion *mr;
    hwaddr start;
    hwaddr end;
    hwaddr start_offset;
    DMASink *sink;
    DMASinkClass *klass;
} DMASinkCache;

void dma_sink_cache_init(DMASinkCache *cache, AddressSpace *as);

/* Returns false when nothing was written and the caller must use the bus. */
bool dma_sink_write_block(DMASinkCache *cache, hwaddr addr,
                          const uint8_t *data, uint32_t width, uint32_t count,
                          bool is_increment, DMAStream *stream);

#endif
