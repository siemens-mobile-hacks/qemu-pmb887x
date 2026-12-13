/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/module.h"
#include "qemu/rcu.h"
#include "hw/dma/dma-sink.h"

static void dma_sink_cache_commit(MemoryListener *listener)
{
    DMASinkCache *cache = container_of(listener, DMASinkCache, listener);

    cache->mr = NULL;
}

void dma_sink_cache_init(DMASinkCache *cache, AddressSpace *as)
{
    *cache = (DMASinkCache) {
        .as = as,
        .listener = {
            .name = "dma-sink",
            .commit = dma_sink_cache_commit,
        },
    };
    memory_listener_register(&cache->listener, as);
}

static void dma_sink_cache_fill(DMASinkCache *cache, hwaddr addr, hwaddr size)
{
    hwaddr mapped_size = UINT64_MAX - addr;
    hwaddr offset;
    MemoryRegion *mr = address_space_translate(cache->as, addr, &offset, &mapped_size, true, MEMTXATTRS_UNSPECIFIED);

    /* The translation of MMIO does not stop at the end of its section */
    if (!memory_region_is_ram(mr)) {
        mapped_size = size;
    }

    if (mr != cache->mr) {
        cache->sink = (DMASink *) object_dynamic_cast(memory_region_owner(mr), TYPE_DMA_SINK);
        cache->klass = cache->sink ? DMA_SINK_GET_CLASS(cache->sink) : NULL;
    }
    cache->mr = mr;
    cache->start = addr;
    cache->end = addr + mapped_size;
    cache->start_offset = offset;
}

bool dma_sink_write_block(DMASinkCache *cache, hwaddr addr,
                          const uint8_t *data, uint32_t width, uint32_t count,
                          bool is_increment, DMAStream *stream)
{
    RCU_READ_LOCK_GUARD();
    hwaddr size = is_increment ? (hwaddr) width * count : width;

    bool is_cached = cache->mr && addr >= cache->start && addr < cache->end && size <= cache->end - addr;

    if (!is_cached) {
        dma_sink_cache_fill(cache, addr, size);
        if (size > cache->end - addr) {
            return false;
        }
    }
    if (!cache->sink) {
        return false;
    }

    return cache->klass->write_block(cache->sink, cache->mr, cache->start_offset + (addr - cache->start),
        data, width, count, is_increment, stream);
}

static const TypeInfo dma_sink_info = {
    .name = TYPE_DMA_SINK,
    .parent = TYPE_INTERFACE,
    .class_size = sizeof(DMASinkClass),
};

static void dma_sink_register_types(void)
{
    type_register_static(&dma_sink_info);
}

type_init(dma_sink_register_types)
