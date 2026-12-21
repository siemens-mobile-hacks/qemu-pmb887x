#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "hw/core/hw-error.h"
#include "system/memory.h"
#include "cpu.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "qemu/main-loop.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"
#include "hw/arm/pmb887x/dmac.h"
#include "hw/dma/dma-sink.h"

#define DMAC_MULTIPLEXOR    2
#define DMAC_CHANNELS       8
#define DMAC_REQUESTS       16
#define DMAC_FIFO_SIZE      16
#define DMAC_MAX_BURST_BYTES    (256 * sizeof(uint32_t))
#define DMAC_MAX_TRANSFER_BYTES ((DMAC_CH_CONTROL_TRANSFER_SIZE >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT) * sizeof(uint32_t))
#define DMAC_MAX_BURSTS_PER_PASS    10240

static const uint32_t PCELL_ID = 0xB105F00D;

typedef struct pmb887x_dmac_ch_t pmb887x_dmac_ch_t;
typedef struct pmb887x_dmac_request_t pmb887x_dmac_request_t;
typedef struct pmb887x_dmac_pending_request_t pmb887x_dmac_pending_request_t;

struct pmb887x_dmac_request_t {
    int level[DMAC_MULTIPLEXOR][DMAC_REQUESTS];
    uint16_t soft;
};

struct pmb887x_dmac_ch_t {
    uint8_t id;
    uint32_t src_addr;
    uint32_t dst_addr;
    uint32_t lli;
    uint32_t control;
    uint32_t config;
    uint32_t remaining_last_source_bytes;
    uint32_t remaining_source_count;
    uint32_t fifo_bytes;
    uint32_t delivered_byte_remainder;
    bool is_source_address_final;
    uint8_t fifo[DMAC_MAX_BURST_BYTES];
};

struct pmb887x_dmac_pending_request_t {
    pmb887x_dmac_request_t *request;
    uint32_t count;
    bool last;
};

struct pmb887x_dmac_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;
    uint32_t peripheral_id;

    Clock *clock;
    QEMUTimer *timer;
    MemoryRegion *downstream;
    AddressSpace downstream_as;
    DMASinkCache downstream_sink;
    MemoryListener source_listener;
    hwaddr source_start;
    hwaddr source_end;
    uint8_t *source_host;

    qemu_irq irq_err;
    qemu_irq irq_tc[DMAC_CHANNELS];

    pmb887x_srb_reg_t srb_tc;
    pmb887x_srb_reg_t srb_err;

    pmb887x_dmac_ch_t ch[DMAC_CHANNELS];
    DMAStream stream[DMAC_CHANNELS];

    bool dmac_pending;
    bool is_in_pass;
    uint8_t *stream_data;
    uint32_t config;
    uint32_t sync;

    int sel[DMAC_REQUESTS];

    qemu_irq CLR[DMAC_MULTIPLEXOR][DMAC_REQUESTS];
    qemu_irq TC[DMAC_MULTIPLEXOR][DMAC_REQUESTS];

    pmb887x_dmac_request_t sreq;
    pmb887x_dmac_request_t breq;
    pmb887x_dmac_request_t lbreq;
    pmb887x_dmac_request_t lsreq;
};

static inline uint32_t dmac_get_width(uint32_t s) {
    g_assert(s <= 2);
    return 1 << s;
}

static bool dmac_has_valid_widths(uint32_t control) {
    uint32_t src_width = (control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT;
    uint32_t dst_width = (control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT;
    return src_width <= 2 && dst_width <= 2;
}

static inline uint32_t dmac_get_burst_size(uint32_t s) {
    return s ? (1 << (s + 1)) : 1;
}

static uint32_t dmac_destination_count_to_source_count(pmb887x_dmac_ch_t *ch, uint32_t destination_count) {
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    return destination_count * dst_width / src_width;
}

static enum device_endian dmac_master_endian(pmb887x_dmac_t *p, bool is_ahb2) {
    return (p->config & (is_ahb2 ? DMAC_CONFIG_M2 : DMAC_CONFIG_M1)) ? DEVICE_BIG_ENDIAN : DEVICE_LITTLE_ENDIAN;
}

static uint8_t dmac_peripheral_id_byte(const pmb887x_dmac_t *p, unsigned int index) {
    return extract32(p->peripheral_id, index * 8, 8);
}

static bool dmac_lli_uses_master_endian(const pmb887x_dmac_t *p) {
    uint8_t id2 = dmac_peripheral_id_byte(p, 2);
    return extract32(id2, 4, 4) != 0;
}

static bool dmac_has_second_master(const pmb887x_dmac_t *p) {
    uint8_t id3 = dmac_peripheral_id_byte(p, 3);
    return (id3 & BIT(3)) != 0;
}

static void dmac_swap_byte_order(uint8_t *buffer, uint32_t width, uint32_t count) {
    switch (width) {
        case 2:
            for (uint8_t *element = buffer; element < buffer + count * 2; element += 2)
                stw_he_p(element, bswap16(lduw_he_p(element)));
            break;

        case 4:
            for (uint8_t *element = buffer; element < buffer + count * 4; element += 4)
                stl_he_p(element, bswap32(ldl_he_p(element)));
            break;

        default:
            g_assert_not_reached();
    }
}

static void dmac_source_commit(MemoryListener *listener) {
    pmb887x_dmac_t *p = container_of(listener, pmb887x_dmac_t, source_listener);

    p->source_host = NULL;
}

static const uint8_t *dmac_get_direct_source(pmb887x_dmac_t *p, hwaddr addr, hwaddr size) {
    bool is_cached = p->source_host && addr >= p->source_start && addr < p->source_end && size <= p->source_end - addr;
    if (is_cached)
        return p->source_host + (addr - p->source_start);

    RCU_READ_LOCK_GUARD();
    hwaddr mapped_size = UINT64_MAX - addr;
    hwaddr offset;
    MemoryRegion *mr = address_space_translate(&p->downstream_as, addr, &offset, &mapped_size, false,
        MEMTXATTRS_UNSPECIFIED);
    p->source_host = NULL;
    if (!memory_access_is_direct(mr, false, MEMTXATTRS_UNSPECIFIED))
        return NULL;
    /* The translation of a ROM device does not stop at the end of its section */
    if (!memory_region_is_ram(mr))
        mapped_size = size;
    if (mapped_size < size)
        return NULL;

    p->source_start = addr;
    p->source_end = addr + mapped_size;
    p->source_host = (uint8_t *) memory_region_get_ram_ptr(mr) + offset;
    return p->source_host;
}

static void dmac_read(pmb887x_dmac_t *p, hwaddr addr, uint8_t *buffer, uint32_t width, uint32_t count, enum device_endian endian) {
    if (endian == DEVICE_BIG_ENDIAN && width < sizeof(uint32_t)) {
        for (uint32_t i = 0; i < count; i++) {
            hwaddr transfer_addr = (addr + i * width) ^ (sizeof(uint32_t) - width);
            address_space_read(&p->downstream_as, transfer_addr, MEMTXATTRS_UNSPECIFIED, buffer + i * width, width);
        }
        return;
    }

    const uint8_t *source = dmac_get_direct_source(p, addr, (hwaddr) width * count);
    if (source) {
        memcpy(buffer, source, width * count);
    } else {
        address_space_read(&p->downstream_as, addr, MEMTXATTRS_UNSPECIFIED, buffer, width * count);
    }
}

static void dmac_write(pmb887x_dmac_t *p, hwaddr addr, const uint8_t *buffer, uint32_t width) {
    address_space_write(&p->downstream_as, addr, MEMTXATTRS_UNSPECIFIED, buffer, width);
}

static void dmac_schedule(pmb887x_dmac_t *p) {
    p->dmac_pending = true;

    if (!p->is_in_pass && clock_is_enabled(p->clock) && !timer_pending(p->timer))
        timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void dmac_clock_update(void *opaque, ClockEvent _event) {
    pmb887x_dmac_t *p = opaque;

    if (!clock_is_enabled(p->clock)) {
        timer_del(p->timer);
    } else if (p->dmac_pending) {
        timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + 1);
    }
}

static bool dmac_is_request_pending(const pmb887x_dmac_request_t *request, uint8_t sel, uint8_t id) {
    return request->level[sel][id] || (request->soft & (1 << id));
}

static void dmac_ack_request(pmb887x_dmac_t *p, pmb887x_dmac_request_t *request, uint8_t sel, uint8_t id) {
    request->soft &= ~(1 << id);
    if (request->level[sel][id])
        qemu_set_irq(p->CLR[sel][id], 1);
}

static pmb887x_dmac_request_t *dmac_pending_burst(pmb887x_dmac_t *p, uint8_t sel, uint8_t id) {
    if (dmac_is_request_pending(&p->breq, sel, id))
        return &p->breq;
    if (dmac_is_request_pending(&p->lbreq, sel, id))
        return &p->lbreq;
    return NULL;
}

static pmb887x_dmac_request_t *dmac_pending_single(pmb887x_dmac_t *p, uint8_t sel, uint8_t id) {
    if (dmac_is_request_pending(&p->sreq, sel, id))
        return &p->sreq;
    if (dmac_is_request_pending(&p->lsreq, sel, id))
        return &p->lsreq;
    return NULL;
}

static void dmac_clear_software_requests(pmb887x_dmac_t *p) {
    p->sreq.soft = 0;
    p->breq.soft = 0;
    p->lbreq.soft = 0;
    p->lsreq.soft = 0;
}

static void dmac_write_software_request(pmb887x_dmac_t *p, pmb887x_dmac_request_t *request, uint32_t value) {
    if ((p->config & DMAC_CONFIG_ENABLE))
        request->soft |= value;
}

static bool dmac_is_dmac_flow_controller(uint32_t flow_ctrl) {
    switch (flow_ctrl) {
        case DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM:
        case DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER:
        case DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM:
        case DMAC_CH_CONFIG_FLOW_CTRL_PER2PER:
            return true;
        default:
            return false;
    }
}

static bool dmac_is_destination_paced(const pmb887x_dmac_ch_t *ch) {
    uint32_t flow_ctrl = ch->config & DMAC_CH_CONFIG_FLOW_CTRL;
    return flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER || flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER;
}

static bool dmac_is_stream(const pmb887x_dmac_ch_t *ch) {
    return dmac_is_destination_paced(ch) && (ch->control & DMAC_CH_CONTROL_SI);
}

static DMAStream *dmac_get_stream(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch) {
    return dmac_is_stream(ch) ? &p->stream[ch->id] : NULL;
}

static bool dmac_is_ram_destination(pmb887x_dmac_t *p, const pmb887x_dmac_ch_t *ch) {
    hwaddr length = 1;
    hwaddr offset;

    RCU_READ_LOCK_GUARD();
    MemoryRegion *mr = address_space_translate(&p->downstream_as, ch->dst_addr, &offset, &length, true, MEMTXATTRS_UNSPECIFIED);
    return memory_access_is_direct(mr, true, MEMTXATTRS_UNSPECIFIED);
}

static void dmac_update_final_addresses(pmb887x_dmac_ch_t *ch) {
    /* A stopped PL080 channel exposes the addresses of the last transfer. */
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    if ((ch->control & DMAC_CH_CONTROL_SI) && !ch->is_source_address_final)
        ch->src_addr -= src_width;
    if ((ch->control & DMAC_CH_CONTROL_DI))
        ch->dst_addr -= dst_width;
}

static void dmac_transfer_finish(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch) {
    uint32_t flow_ctrl = (ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    uint8_t src_periph = (ch->config & DMAC_CH_CONFIG_SRC_PERIPH) >> DMAC_CH_CONFIG_SRC_PERIPH_SHIFT;
    uint8_t dst_periph = (ch->config & DMAC_CH_CONFIG_DST_PERIPH) >> DMAC_CH_CONFIG_DST_PERIPH_SHIFT;
    uint8_t src_sel = p->sel[src_periph];
    uint8_t dst_sel = p->sel[dst_periph];

    ch->fifo_bytes = 0;
    ch->delivered_byte_remainder = 0;
    ch->remaining_last_source_bytes = 0;
    ch->remaining_source_count = 0;

    uint32_t lli_addr = ch->lli & DMAC_CH_LLI_ITEM;
    if (lli_addr) {
        uint32_t lli[4];
        enum device_endian lli_endian = dmac_lli_uses_master_endian(p) ?
            dmac_master_endian(p, (ch->lli & DMAC_CH_LLI_LM) != 0) : DEVICE_LITTLE_ENDIAN;
        dmac_read(p, lli_addr, (uint8_t *) lli, sizeof(uint32_t), ARRAY_SIZE(lli), lli_endian);
        if (lli_endian == DEVICE_BIG_ENDIAN)
            dmac_swap_byte_order((uint8_t *) lli, sizeof(uint32_t), ARRAY_SIZE(lli));

        if ((ch->control & DMAC_CH_CONTROL_I))
            pmb887x_srb_set_isr(&p->srb_tc, (1 << ch->id));

        ch->src_addr = lli[0];
        ch->dst_addr = lli[1];
        ch->lli = lli[2];
        ch->control = lli[3];

        DEBUG_LOG(&p->dbg, "CH%d LLI=%08X [%08X, %08X, %08X, %08X]\n", ch->id, lli_addr, lli[0], lli[1], lli[2], lli[3]);
    } else {
        DEBUG_LOG(&p->dbg, "CH%d: transfer done\n", ch->id);
        dmac_update_final_addresses(ch);
        ch->config &= ~DMAC_CH_CONFIG_ENABLE;
        if ((ch->control & DMAC_CH_CONTROL_I))
            pmb887x_srb_set_isr(&p->srb_tc, (1 << ch->id));
    }

    bool is_dst_tc = (
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_DST
    );

    bool is_src_tc = (
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM_PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_SRC
    );

    if (is_dst_tc)
        qemu_set_irq(p->TC[dst_sel][dst_periph], 1);

    if (is_src_tc)
        qemu_set_irq(p->TC[src_sel][src_periph], 1);

    ch->is_source_address_final = false;
}

static void dmac_transfer_advance(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t source_count) {
    uint32_t tx_size_mask = DMAC_CH_CONTROL_TRANSFER_SIZE >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
    uint32_t tx_size = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
    tx_size = (tx_size - source_count) & tx_size_mask;
    ch->control &= ~DMAC_CH_CONTROL_TRANSFER_SIZE;
    ch->control |= (tx_size << DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT);

    uint32_t flow_ctrl = (ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    if (tx_size == 0 && dmac_is_dmac_flow_controller(flow_ctrl))
        dmac_transfer_finish(p, ch);
}

static void dmac_transfer_memory(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t burst_size) {
    uint8_t buffer[DMAC_MAX_TRANSFER_BYTES] QEMU_ALIGNED(4);
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    uint32_t flow_ctrl = (ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    uint32_t tx_size = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
    enum device_endian src_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_S_AHB2) != 0);
    enum device_endian dst_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_D_AHB2) != 0);
    bool is_mixed_endian = src_endian != dst_endian;

    bool is_simple_memcpy = (
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM &&
        dst_width == src_width &&
        src_endian == dst_endian &&
        (src_endian == DEVICE_LITTLE_ENDIAN || src_width == sizeof(uint32_t)) &&
        (ch->control & DMAC_CH_CONTROL_SI) != 0 &&
        (ch->control & DMAC_CH_CONTROL_DI) != 0
    );

    bool is_src_memory = (
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER
    );

    ch->src_addr &= ~(src_width - 1);
    ch->dst_addr &= ~(dst_width - 1);

    DEBUG_LOG(&p->dbg, "CH%d: %08X [%dx%d] -> %08X [%dx%d] [%d]\n",
        ch->id, ch->src_addr, src_width, burst_size, ch->dst_addr, dst_width, burst_size, tx_size);

    if (is_simple_memcpy) {
        address_space_read(&p->downstream_as, ch->src_addr, MEMTXATTRS_UNSPECIFIED, buffer, src_width * burst_size);
        address_space_write(&p->downstream_as, ch->dst_addr, MEMTXATTRS_UNSPECIFIED, buffer, dst_width * burst_size);
        ch->src_addr += src_width * burst_size;
        ch->dst_addr += dst_width * burst_size;
    } else if (dst_width == src_width) {
        uint32_t transferred = 0;
        while (transferred < burst_size) {
            dmac_read(p, ch->src_addr, buffer, src_width, 1, src_endian);
            if (src_endian != dst_endian && src_width > 1)
                dmac_swap_byte_order(buffer, dst_width, 1);
            dmac_write(p, ch->dst_addr, buffer, dst_width);

            if ((ch->control & DMAC_CH_CONTROL_SI))
                ch->src_addr += src_width;

            if ((ch->control & DMAC_CH_CONTROL_DI))
                ch->dst_addr += dst_width;

            transferred++;
        }
    } else if (dst_width > src_width) {
        uint32_t transferred = 0;
        uint32_t buffer_size = 0;
        while (transferred < burst_size) {
            dmac_read(p, ch->src_addr, buffer + buffer_size, src_width, 1, src_endian);
            if (is_mixed_endian && src_endian == DEVICE_BIG_ENDIAN && src_width > 1)
                dmac_swap_byte_order(buffer + buffer_size, src_width, 1);
            buffer_size += src_width;

            if ((ch->control & DMAC_CH_CONTROL_SI))
                ch->src_addr += src_width;

            if (buffer_size == dst_width) {
                if (is_mixed_endian && dst_endian == DEVICE_BIG_ENDIAN && dst_width > 1)
                    dmac_swap_byte_order(buffer, dst_width, 1);
                dmac_write(p, ch->dst_addr, buffer, dst_width);
                buffer_size = 0;

                if ((ch->control & DMAC_CH_CONTROL_DI))
                    ch->dst_addr += dst_width;
            }
            transferred++;
        }
    } else {
        uint32_t transferred = 0;
        uint32_t src_burst_size = is_src_memory && (ch->control & DMAC_CH_CONTROL_SI) ? burst_size : 1;
        uint32_t src_burst_size_bytes = src_burst_size * src_width;
        while (transferred < burst_size) {
            dmac_read(p, ch->src_addr, buffer, src_width, src_burst_size, src_endian);
            if (is_mixed_endian && src_endian == DEVICE_BIG_ENDIAN)
                dmac_swap_byte_order(buffer, src_width, src_burst_size);

            if ((ch->control & DMAC_CH_CONTROL_SI))
                ch->src_addr += src_burst_size_bytes;

            for (uint32_t j = 0; j < src_burst_size_bytes; j += dst_width) {
                if (is_mixed_endian && dst_endian == DEVICE_BIG_ENDIAN && dst_width > 1)
                    dmac_swap_byte_order(buffer + j, dst_width, 1);
                dmac_write(p, ch->dst_addr, buffer + j, dst_width);

                if ((ch->control & DMAC_CH_CONTROL_DI))
                    ch->dst_addr += dst_width;
            }
            transferred += src_burst_size;
        }
    }

    dmac_transfer_advance(p, ch, burst_size);
}

static void dmac_fifo_fill(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t max_source_count, uint32_t fifo_size) {
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t fifo_capacity = (fifo_size - ch->fifo_bytes) / src_width;
    uint32_t source_count = MIN(max_source_count, fifo_capacity);

    if (dmac_is_dmac_flow_controller(ch->config & DMAC_CH_CONFIG_FLOW_CTRL)) {
        uint32_t transfer_count = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >>
            DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
        uint32_t buffered_count = (ch->delivered_byte_remainder + ch->fifo_bytes) / src_width;
        source_count = MIN(source_count, transfer_count - buffered_count);
    }

    ch->src_addr &= ~(src_width - 1);
    if (source_count == 0)
        return;

    enum device_endian src_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_S_AHB2) != 0);
    uint8_t *fifo_tail = ch->fifo + ch->fifo_bytes;
    if ((ch->control & DMAC_CH_CONTROL_SI)) {
        dmac_read(p, ch->src_addr, fifo_tail, src_width, source_count, src_endian);
        ch->src_addr += src_width * source_count;
    } else {
        for (uint32_t i = 0; i < source_count; i++)
            dmac_read(p, ch->src_addr, fifo_tail + i * src_width, src_width, 1, src_endian);
    }

    if (src_endian == DEVICE_BIG_ENDIAN && src_width > 1)
        dmac_swap_byte_order(fifo_tail, src_width, source_count);
    ch->fifo_bytes += source_count * src_width;
}

static void dmac_fifo_drain(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t bytes) {
    QEMU_UNINITIALIZED uint8_t buffer[DMAC_MAX_BURST_BYTES] QEMU_ALIGNED(4);
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    enum device_endian dst_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_D_AHB2) != 0);
    uint32_t remaining_bytes = ch->fifo_bytes - bytes;
    uint32_t count = DIV_ROUND_UP(bytes, dst_width);
    bool has_whole_transfers = (bytes % dst_width) == 0;
    bool is_swapped = dst_endian == DEVICE_BIG_ENDIAN && dst_width > 1;
    bool is_stream_copy = p->stream_data && has_whole_transfers && !is_swapped;

    if (is_stream_copy) {
        memcpy(p->stream_data, ch->fifo, bytes);
        p->stream_data += bytes;
    } else {
        memcpy(buffer, ch->fifo, bytes);
        memset(buffer + bytes, 0, count * dst_width - bytes);
    }
    memmove(ch->fifo, ch->fifo + bytes, remaining_bytes);
    ch->fifo_bytes -= bytes;

    ch->dst_addr &= ~(dst_width - 1);
    if (is_swapped)
        dmac_swap_byte_order(buffer, dst_width, count);

    bool is_increment = (ch->control & DMAC_CH_CONTROL_DI) != 0;
    if (!p->stream_data) {
        DMAStream *stream = dmac_get_stream(p, ch);
        bool is_block_written = has_whole_transfers &&
            dma_sink_write_block(&p->downstream_sink, ch->dst_addr, buffer, dst_width, count, is_increment, stream);
        if (!is_block_written) {
            for (uint32_t i = 0; i < count; i++) {
                hwaddr addr = is_increment ? ch->dst_addr + i * dst_width : ch->dst_addr;
                dmac_write(p, addr, buffer + i * dst_width, dst_width);
            }
        }
    } else if (!is_stream_copy) {
        memcpy(p->stream_data, buffer, count * dst_width);
        p->stream_data += count * dst_width;
    }
    if (is_increment)
        ch->dst_addr += count * dst_width;

    uint32_t delivered_bytes = ch->delivered_byte_remainder + bytes;
    ch->delivered_byte_remainder = delivered_bytes % src_width;
    dmac_transfer_advance(p, ch, delivered_bytes / src_width);
}

static void dmac_fifo_write_to_memory(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch) {
    uint8_t buffer[sizeof(uint32_t)] QEMU_ALIGNED(4);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    enum device_endian dst_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_D_AHB2) != 0);
    while (ch->fifo_bytes >= dst_width) {
        memcpy(buffer, ch->fifo, dst_width);
        memmove(ch->fifo, ch->fifo + dst_width, ch->fifo_bytes - dst_width);
        ch->fifo_bytes -= dst_width;

        ch->dst_addr &= ~(dst_width - 1);
        if (dst_endian == DEVICE_BIG_ENDIAN && dst_width > 1)
            dmac_swap_byte_order(buffer, dst_width, 1);
        dmac_write(p, ch->dst_addr, buffer, dst_width);
        if ((ch->control & DMAC_CH_CONTROL_DI))
            ch->dst_addr += dst_width;
    }
}

static void dmac_transfer_source_to_memory(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t source_count) {
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    enum device_endian src_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_S_AHB2) != 0);
    ch->src_addr &= ~(src_width - 1);
    for (uint32_t i = 0; i < source_count; i++) {
        uint8_t *destination = ch->fifo + ch->fifo_bytes;
        dmac_read(p, ch->src_addr, destination, src_width, 1, src_endian);
        if (src_endian == DEVICE_BIG_ENDIAN && src_width > 1)
            dmac_swap_byte_order(destination, src_width, 1);
        ch->fifo_bytes += src_width;

        if ((ch->control & DMAC_CH_CONTROL_SI))
            ch->src_addr += src_width;
        dmac_fifo_write_to_memory(p, ch);
    }

    dmac_transfer_advance(p, ch, source_count);
}

static bool dmac_is_source_direct(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch, uint32_t bytes) {
    if (!(ch->control & DMAC_CH_CONTROL_SI))
        return false;

    hwaddr start = ch->src_addr & ~(hwaddr) (sizeof(uint32_t) - 1);
    hwaddr size = ROUND_UP(ch->src_addr + bytes, sizeof(uint32_t)) - start;
    return dmac_get_direct_source(p, start, size) != NULL;
}

static bool dmac_transfer_memory_to_destination(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    uint32_t destination_count,
    bool prefetch_after_transfer
) {
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    uint32_t remaining_bytes = destination_count * dst_width;
    uint32_t source_bytes = ROUND_UP(remaining_bytes, src_width);
    bool is_burst_staged = source_bytes > DMAC_FIFO_SIZE && dmac_is_source_direct(p, ch, source_bytes);
    uint32_t fifo_size = is_burst_staged ? source_bytes : DMAC_FIFO_SIZE;
    while (remaining_bytes > 0 && (ch->config & DMAC_CH_CONFIG_ENABLE)) {
        if (ch->fifo_bytes == 0) {
            if ((ch->config & DMAC_CH_CONFIG_HALT))
                break;
            uint32_t source_count = DIV_ROUND_UP(remaining_bytes, src_width);
            dmac_fifo_fill(p, ch, prefetch_after_transfer ? UINT32_MAX : source_count, fifo_size);
            if (ch->fifo_bytes == 0)
                break;
        }

        uint32_t bytes = MIN(remaining_bytes, ch->fifo_bytes);
        dmac_fifo_drain(p, ch, bytes);
        remaining_bytes -= bytes;
    }

    if (prefetch_after_transfer && (ch->config & DMAC_CH_CONFIG_ENABLE) && !(ch->config & DMAC_CH_CONFIG_HALT))
        dmac_fifo_fill(p, ch, UINT32_MAX, DMAC_FIFO_SIZE);
    return remaining_bytes == 0 || !(ch->config & DMAC_CH_CONFIG_ENABLE);
}

static bool dmac_service_destination_request(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    pmb887x_dmac_request_t *request,
    pmb887x_dmac_request_t *last_request,
    uint8_t sel,
    uint8_t id,
    uint32_t count
) {
    bool is_last = dmac_is_request_pending(last_request, sel, id);
    if (!is_last && !dmac_is_request_pending(request, sel, id))
        return false;

    if (!dmac_transfer_memory_to_destination(p, ch, count, false))
        return false;
    if (is_last)
        dmac_transfer_finish(p, ch);
    dmac_ack_request(p, is_last ? last_request : request, sel, id);
    return true;
}

static bool dmac_service_source_request(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    pmb887x_dmac_request_t *request,
    pmb887x_dmac_request_t *last_request,
    uint8_t sel,
    uint8_t id,
    uint32_t count
) {
    bool is_last = dmac_is_request_pending(last_request, sel, id);
    if (!is_last && !dmac_is_request_pending(request, sel, id))
        return false;

    dmac_transfer_source_to_memory(p, ch, count);
    if (is_last)
        dmac_transfer_finish(p, ch);
    dmac_ack_request(p, is_last ? last_request : request, sel, id);
    return true;
}

static bool dmac_get_pending_request(
    pmb887x_dmac_t *p,
    uint8_t sel,
    uint8_t id,
    uint32_t burst_size,
    pmb887x_dmac_pending_request_t *pending
) {
    if (dmac_is_request_pending(&p->lsreq, sel, id)) {
        *pending = (pmb887x_dmac_pending_request_t) { &p->lsreq, 1, true };
        return true;
    }

    if (dmac_is_request_pending(&p->lbreq, sel, id)) {
        *pending = (pmb887x_dmac_pending_request_t) { &p->lbreq, burst_size, true };
        return true;
    }

    if (dmac_is_request_pending(&p->sreq, sel, id)) {
        *pending = (pmb887x_dmac_pending_request_t) { &p->sreq, 1, false };
        return true;
    }

    if (dmac_is_request_pending(&p->breq, sel, id)) {
        *pending = (pmb887x_dmac_pending_request_t) { &p->breq, burst_size, false };
        return true;
    }

    return false;
}

static void dmac_run_per2per_destination(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    uint8_t src_sel,
    uint8_t src_periph,
    uint32_t src_burst_size,
    uint8_t dst_sel,
    uint8_t dst_periph,
    uint32_t dst_burst_size
) {
    pmb887x_dmac_pending_request_t source;
    pmb887x_dmac_pending_request_t destination;
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    if (!dmac_get_pending_request(p, dst_sel, dst_periph, dst_burst_size, &destination))
        return;

    uint32_t destination_bytes = destination.count * dst_width;
    if (ch->fifo_bytes != 0 || destination_bytes < src_width) {
        if (ch->fifo_bytes < destination_bytes) {
            if (!dmac_get_pending_request(p, src_sel, src_periph, src_burst_size, &source))
                return;

            uint32_t capacity = (DMAC_FIFO_SIZE - ch->fifo_bytes) / src_width;
            if (source.count > capacity)
                return;

            dmac_fifo_fill(p, ch, source.count, DMAC_FIFO_SIZE);
            dmac_ack_request(p, source.request, src_sel, src_periph);
        }
        if (ch->fifo_bytes < destination_bytes)
            return;

        dmac_fifo_drain(p, ch, destination_bytes);
        dmac_ack_request(p, destination.request, dst_sel, dst_periph);
        if (destination.last)
            dmac_transfer_finish(p, ch);
        return;
    }

    if (!dmac_get_pending_request(p, src_sel, src_periph, src_burst_size, &source))
        return;

    uint32_t source_count = dmac_destination_count_to_source_count(ch, destination.count);
    if (source.count < source_count)
        return;

    dmac_transfer_memory(p, ch, source_count);
    dmac_ack_request(p, source.request, src_sel, src_periph);
    dmac_ack_request(p, destination.request, dst_sel, dst_periph);
    if (destination.last)
        dmac_transfer_finish(p, ch);
}

static void dmac_last_source_capture(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    uint8_t src_sel,
    uint8_t src_periph,
    uint32_t src_width
) {
    uint32_t capacity = (DMAC_FIFO_SIZE - ch->fifo_bytes) / src_width;
    uint32_t count = MIN(ch->remaining_source_count, capacity);
    if (count) {
        dmac_fifo_fill(p, ch, count, DMAC_FIFO_SIZE);
        ch->remaining_source_count -= count;
    }
    if (ch->remaining_source_count || ch->is_source_address_final)
        return;

    pmb887x_dmac_request_t *request = dmac_is_request_pending(&p->lsreq, src_sel, src_periph) ?
        &p->lsreq : &p->lbreq;
    dmac_ack_request(p, request, src_sel, src_periph);
    if ((ch->control & DMAC_CH_CONTROL_SI))
        ch->src_addr -= src_width;
    ch->is_source_address_final = true;
}

static void dmac_run_per2per_source(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    uint8_t src_sel,
    uint8_t src_periph,
    uint32_t src_burst_size,
    uint8_t dst_sel,
    uint8_t dst_periph,
    uint32_t dst_burst_size
) {
    pmb887x_dmac_pending_request_t source;
    bool destination_pending = dmac_is_request_pending(&p->breq, dst_sel, dst_periph);
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    uint32_t destination_bytes = dst_burst_size * dst_width;
    if (ch->remaining_last_source_bytes == 0) {
        if (ch->fifo_bytes != 0) {
            if (!destination_pending)
                return;

            dmac_fifo_drain(p, ch, MIN(destination_bytes, ch->fifo_bytes));
            dmac_ack_request(p, &p->breq, dst_sel, dst_periph);
            return;
        }

        if (!dmac_get_pending_request(p, src_sel, src_periph, src_burst_size, &source))
            return;

        if (source.last) {
            ch->remaining_last_source_bytes = source.count * src_width;
            ch->remaining_source_count = source.count;
        } else {
            if (!destination_pending)
                return;

            uint32_t capacity = (DMAC_FIFO_SIZE - ch->fifo_bytes) / src_width;
            if (source.count > capacity)
                return;

            dmac_fifo_fill(p, ch, source.count, DMAC_FIFO_SIZE);
            dmac_fifo_drain(p, ch, MIN(destination_bytes, ch->fifo_bytes));
            dmac_ack_request(p, source.request, src_sel, src_periph);
            dmac_ack_request(p, &p->breq, dst_sel, dst_periph);
            return;
        }
    }

    dmac_last_source_capture(p, ch, src_sel, src_periph, src_width);

    if (!destination_pending)
        return;

    while (destination_bytes && ch->fifo_bytes) {
        uint32_t bytes = MIN(destination_bytes, ch->fifo_bytes);
        dmac_fifo_drain(p, ch, bytes);
        ch->remaining_last_source_bytes -= bytes;
        destination_bytes -= bytes;

        dmac_last_source_capture(p, ch, src_sel, src_periph, src_width);
    }
    if (destination_bytes && ch->remaining_last_source_bytes)
        return;

    dmac_ack_request(p, &p->breq, dst_sel, dst_periph);
    if (ch->remaining_last_source_bytes == 0)
        dmac_transfer_finish(p, ch);
}

static void dmac_channel_run(pmb887x_dmac_t *p, pmb887x_dmac_ch_t *ch) {
    if (!(ch->config & DMAC_CH_CONFIG_ENABLE) || !(p->config & DMAC_CONFIG_ENABLE))
        return;
    if (!dmac_has_valid_widths(ch->control)) {
        DEBUG_GUEST_ERROR(&p->dbg, "CH%d: reserved transfer width in control %08X\n", ch->id, ch->control);
        return;
    }
    if (!dmac_has_second_master(p) &&
        (ch->config & DMAC_CH_CONFIG_FLOW_CTRL) == DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM &&
        (ch->control & (DMAC_CH_CONTROL_S_AHB2 | DMAC_CH_CONTROL_D_AHB2)) ==
            (DMAC_CH_CONTROL_S_AHB2 | DMAC_CH_CONTROL_D_AHB2)) {
        return;
    }

    uint32_t src_burst_size = dmac_get_burst_size((ch->control & DMAC_CH_CONTROL_SB_SIZE) >> DMAC_CH_CONTROL_SB_SIZE_SHIFT);
    uint32_t dst_burst_size = dmac_get_burst_size((ch->control & DMAC_CH_CONTROL_DB_SIZE) >> DMAC_CH_CONTROL_DB_SIZE_SHIFT);
    uint8_t src_periph = (ch->config & DMAC_CH_CONFIG_SRC_PERIPH) >> DMAC_CH_CONFIG_SRC_PERIPH_SHIFT;
    uint8_t dst_periph = (ch->config & DMAC_CH_CONFIG_DST_PERIPH) >> DMAC_CH_CONFIG_DST_PERIPH_SHIFT;
    uint8_t src_sel = p->sel[src_periph];
    uint8_t dst_sel = p->sel[dst_periph];
    uint32_t flow_ctrl = (ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    uint32_t tx_size = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
    if (dmac_is_dmac_flow_controller(flow_ctrl) && !tx_size)
        return;

    bool can_drain_fifo = ch->fifo_bytes && (
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER ||
        flow_ctrl == DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_SRC
    );
    if ((ch->config & DMAC_CH_CONFIG_HALT) && !can_drain_fifo)
        return;

    switch (flow_ctrl) {
        case DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM: {
            while ((ch->config & DMAC_CH_CONFIG_ENABLE) != 0) {
                tx_size = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
                if (!tx_size)
                    break;
                dmac_transfer_memory(p, ch, tx_size);
            }
            break;
        }

        case DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER: {
            pmb887x_dmac_request_t *req = dmac_pending_burst(p, dst_sel, dst_periph);
            if (req && dmac_transfer_memory_to_destination(p, ch, dst_burst_size, true))
                dmac_ack_request(p, req, dst_sel, dst_periph);
            break;
        }

        case DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER: {
            if (!dmac_service_destination_request(p, ch, &p->breq, &p->lbreq, dst_sel, dst_periph, dst_burst_size))
                dmac_service_destination_request(p, ch, &p->sreq, &p->lsreq, dst_sel, dst_periph, 1);
            break;
        }

        case DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM: {
            pmb887x_dmac_request_t *req = dmac_pending_burst(p, src_sel, src_periph);
            uint32_t count = src_burst_size;
            if (!req) {
                req = dmac_pending_single(p, src_sel, src_periph);
                count = 1;
            }
            if (req) {
                dmac_transfer_source_to_memory(p, ch, MIN(tx_size, count));
                dmac_ack_request(p, req, src_sel, src_periph);
            }
            break;
        }

        case DMAC_CH_CONFIG_FLOW_CTRL_PER2PER:
            if (dmac_is_request_pending(&p->breq, src_sel, src_periph) &&
                dmac_is_request_pending(&p->breq, dst_sel, dst_periph)) {
                uint32_t source_count = dmac_destination_count_to_source_count(ch, dst_burst_size);
                dmac_transfer_memory(p, ch, MIN(tx_size, MIN(src_burst_size, source_count)));
                dmac_ack_request(p, &p->breq, src_sel, src_periph);
                dmac_ack_request(p, &p->breq, dst_sel, dst_periph);
            }
            break;

        case DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_DST:
            dmac_run_per2per_destination(p, ch, src_sel, src_periph, src_burst_size,
                dst_sel, dst_periph, dst_burst_size);
            break;

        case DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_SRC:
            dmac_run_per2per_source(p, ch, src_sel, src_periph, src_burst_size,
                dst_sel, dst_periph, dst_burst_size);
            break;

        case DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM_PER:
            if (!dmac_service_source_request(p, ch, &p->breq, &p->lbreq, src_sel, src_periph, src_burst_size))
                dmac_service_source_request(p, ch, &p->sreq, &p->lsreq, src_sel, src_periph, 1);
            break;

        default:
            g_assert_not_reached();
    }
}

static void dmac_update(pmb887x_dmac_t *p) {
    uint32_t err_mask = 0;
    uint32_t tc_mask = 0;

    for (int i = 0; i < DMAC_CHANNELS; i++) {
        pmb887x_dmac_ch_t *ch = &p->ch[i];
        uint8_t mask = 1 << i;

        if ((ch->config & DMAC_CH_CONFIG_INT_MASK_ERR))
            err_mask |= mask;

        if ((ch->config & DMAC_CH_CONFIG_INT_MASK_TC))
            tc_mask |= mask;
    }

    pmb887x_srb_set_imsc(&p->srb_tc, tc_mask);
    pmb887x_srb_set_imsc(&p->srb_err, err_mask);

    dmac_schedule(p);
}

static const char *dmac_request_name(pmb887x_dmac_t *p, const pmb887x_dmac_request_t *request) {
    if (request == &p->sreq) {
        return "SREQ";
    } else if (request == &p->lsreq) {
        return "LSREQ";
    } else if (request == &p->breq) {
        return "BREQ";
    } else if (request == &p->lbreq) {
        return "LBREQ";
    }
    return "UNK";
}

static void dmac_handle_signal(pmb887x_dmac_t *p, pmb887x_dmac_request_t *request, int sel, int id, int level) {
    if (request->level[sel][id] == level)
        return;

    DEBUG_LOG(&p->dbg, "%s request=%d, level=%d\n", dmac_request_name(p, request), id, level);
    request->level[sel][id] = level;

    if (level == 0) {
        bool is_pending = (
            p->sreq.level[sel][id] || p->lsreq.level[sel][id] ||
            p->breq.level[sel][id] || p->lbreq.level[sel][id]
        );
        if (!is_pending) {
            qemu_set_irq(p->CLR[sel][id], 0);
            qemu_set_irq(p->TC[sel][id], 0);
        }
    }

    if (level != 0)
        dmac_schedule(p);
}

static uint64_t dmac_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    pmb887x_dmac_t *p = opaque;

    uint64_t value = 0;

    if (!clock_is_enabled(p->clock))
        return value;

    switch (haddr) {
        case DMAC_CONFIG:
            value = p->config;
            break;

        case DMAC_INT_STATUS:
            value = pmb887x_srb_get_mis(&p->srb_tc) | pmb887x_srb_get_mis(&p->srb_err);
            break;

        case DMAC_TC_STATUS:
            value = pmb887x_srb_get_mis(&p->srb_tc);
            break;

        case DMAC_ERR_STATUS:
            value = pmb887x_srb_get_mis(&p->srb_err);
            break;

        case DMAC_RAW_TC_STATUS:
            value = pmb887x_srb_get_ris(&p->srb_tc);
            break;

        case DMAC_RAW_ERR_STATUS:
            value = pmb887x_srb_get_ris(&p->srb_err);
            break;

        case DMAC_TC_CLEAR:
        case DMAC_ERR_CLEAR:
            value = 0;
            break;

        case DMAC_EN_CHAN: {
            for (int i = 0; i < DMAC_CHANNELS; i++) {
                pmb887x_dmac_ch_t *ch = &p->ch[i];
                if ((ch->config & DMAC_CH_CONFIG_ENABLE))
                    value |= 1 << i;
            }
            break;
        }

        case DMAC_PCELL_ID0:
        case DMAC_PCELL_ID1:
        case DMAC_PCELL_ID2:
        case DMAC_PCELL_ID3:
            value = (PCELL_ID >> ((haddr - DMAC_PCELL_ID0) * 2)) & 0xFF;
            break;

        case DMAC_PERIPH_ID0:
        case DMAC_PERIPH_ID1:
        case DMAC_PERIPH_ID2:
        case DMAC_PERIPH_ID3:
            value = (p->peripheral_id >> ((haddr - DMAC_PERIPH_ID0) * 2)) & 0xFF;
            break;

        case DMAC_CH_SRC_ADDR0:
        case DMAC_CH_SRC_ADDR1:
        case DMAC_CH_SRC_ADDR2:
        case DMAC_CH_SRC_ADDR3:
        case DMAC_CH_SRC_ADDR4:
        case DMAC_CH_SRC_ADDR5:
        case DMAC_CH_SRC_ADDR6:
        case DMAC_CH_SRC_ADDR7:
            value = p->ch[(haddr - DMAC_CH_SRC_ADDR0) / 0x20].src_addr;
            break;

        case DMAC_CH_DST_ADDR0:
        case DMAC_CH_DST_ADDR1:
        case DMAC_CH_DST_ADDR2:
        case DMAC_CH_DST_ADDR3:
        case DMAC_CH_DST_ADDR4:
        case DMAC_CH_DST_ADDR5:
        case DMAC_CH_DST_ADDR6:
        case DMAC_CH_DST_ADDR7:
            value = p->ch[(haddr - DMAC_CH_DST_ADDR0) / 0x20].dst_addr;
            break;

        case DMAC_CH_CONFIG0:
        case DMAC_CH_CONFIG1:
        case DMAC_CH_CONFIG2:
        case DMAC_CH_CONFIG3:
        case DMAC_CH_CONFIG4:
        case DMAC_CH_CONFIG5:
        case DMAC_CH_CONFIG6:
        case DMAC_CH_CONFIG7: {
            pmb887x_dmac_ch_t *ch = &p->ch[(haddr - DMAC_CH_CONFIG0) / 0x20];
            value = ch->config | (ch->fifo_bytes ? DMAC_CH_CONFIG_ACTIVE : 0);
            break;
        }

        case DMAC_CH_CONTROL0:
        case DMAC_CH_CONTROL1:
        case DMAC_CH_CONTROL2:
        case DMAC_CH_CONTROL3:
        case DMAC_CH_CONTROL4:
        case DMAC_CH_CONTROL5:
        case DMAC_CH_CONTROL6:
        case DMAC_CH_CONTROL7:
            value = p->ch[(haddr - DMAC_CH_CONTROL0) / 0x20].control;
            break;

        case DMAC_CH_LLI0:
        case DMAC_CH_LLI1:
        case DMAC_CH_LLI2:
        case DMAC_CH_LLI3:
        case DMAC_CH_LLI4:
        case DMAC_CH_LLI5:
        case DMAC_CH_LLI6:
        case DMAC_CH_LLI7:
            value = p->ch[(haddr - DMAC_CH_LLI0) / 0x20].lli;
            break;

        case DMAC_SOFT_BREQ:
            value = p->breq.soft;
            break;

        case DMAC_SOFT_SREQ:
            value = p->sreq.soft;
            break;

        case DMAC_SOFT_LBREQ:
            value = p->lbreq.soft;
            break;

        case DMAC_SOFT_LSREQ:
            value = p->lsreq.soft;
            break;

        case DMAC_SYNC:
            value = p->sync;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void dmac_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    pmb887x_dmac_t *p = opaque;

    if (!clock_is_enabled(p->clock))
        return;

    switch (haddr) {
        case DMAC_CONFIG:
            p->config = value & (DMAC_CONFIG_ENABLE | DMAC_CONFIG_M1 | DMAC_CONFIG_M2);
            if (!(p->config & DMAC_CONFIG_ENABLE))
                dmac_clear_software_requests(p);
            break;

        case DMAC_TC_CLEAR:
            pmb887x_srb_set_icr(&p->srb_tc, value);
            break;

        case DMAC_ERR_CLEAR:
            pmb887x_srb_set_icr(&p->srb_err, value);
            break;

        case DMAC_CH_SRC_ADDR0:
        case DMAC_CH_SRC_ADDR1:
        case DMAC_CH_SRC_ADDR2:
        case DMAC_CH_SRC_ADDR3:
        case DMAC_CH_SRC_ADDR4:
        case DMAC_CH_SRC_ADDR5:
        case DMAC_CH_SRC_ADDR6:
        case DMAC_CH_SRC_ADDR7:
            p->ch[(haddr - DMAC_CH_SRC_ADDR0) / 0x20].src_addr = value;
            break;

        case DMAC_CH_DST_ADDR0:
        case DMAC_CH_DST_ADDR1:
        case DMAC_CH_DST_ADDR2:
        case DMAC_CH_DST_ADDR3:
        case DMAC_CH_DST_ADDR4:
        case DMAC_CH_DST_ADDR5:
        case DMAC_CH_DST_ADDR6:
        case DMAC_CH_DST_ADDR7:
            p->ch[(haddr - DMAC_CH_DST_ADDR0) / 0x20].dst_addr = value;
            break;

        case DMAC_CH_CONFIG0:
        case DMAC_CH_CONFIG1:
        case DMAC_CH_CONFIG2:
        case DMAC_CH_CONFIG3:
        case DMAC_CH_CONFIG4:
        case DMAC_CH_CONFIG5:
        case DMAC_CH_CONFIG6:
        case DMAC_CH_CONFIG7: {
            pmb887x_dmac_ch_t *ch = &p->ch[(haddr - DMAC_CH_CONFIG0) / 0x20];
            if (!(ch->config & DMAC_CH_CONFIG_ENABLE) && (value & DMAC_CH_CONFIG_ENABLE)) {
                ch->remaining_last_source_bytes = 0;
                ch->remaining_source_count = 0;
                ch->fifo_bytes = 0;
                ch->delivered_byte_remainder = 0;
                ch->is_source_address_final = false;
            }
            if (!(value & DMAC_CH_CONFIG_ENABLE)) {
                ch->fifo_bytes = 0;
                ch->delivered_byte_remainder = 0;
            }
            ch->config = value & ~DMAC_CH_CONFIG_ACTIVE;
            break;
        }

        case DMAC_CH_CONTROL0:
        case DMAC_CH_CONTROL1:
        case DMAC_CH_CONTROL2:
        case DMAC_CH_CONTROL3:
        case DMAC_CH_CONTROL4:
        case DMAC_CH_CONTROL5:
        case DMAC_CH_CONTROL6:
        case DMAC_CH_CONTROL7:
            p->ch[(haddr - DMAC_CH_CONTROL0) / 0x20].control = value;
            break;

        case DMAC_CH_LLI0:
        case DMAC_CH_LLI1:
        case DMAC_CH_LLI2:
        case DMAC_CH_LLI3:
        case DMAC_CH_LLI4:
        case DMAC_CH_LLI5:
        case DMAC_CH_LLI6:
        case DMAC_CH_LLI7:
            p->ch[(haddr - DMAC_CH_LLI0) / 0x20].lli = value;
            break;

        case DMAC_SOFT_BREQ:
            dmac_write_software_request(p, &p->breq, value);
            break;

        case DMAC_SOFT_SREQ:
            dmac_write_software_request(p, &p->sreq, value);
            break;

        case DMAC_SOFT_LBREQ:
            dmac_write_software_request(p, &p->lbreq, value);
            break;

        case DMAC_SOFT_LSREQ:
            dmac_write_software_request(p, &p->lsreq, value);
            break;

        case DMAC_SYNC:
            p->sync = value;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    dmac_update(p);
}

void pmb887x_dmac_set_sel(pmb887x_dmac_t *p, uint32_t value) {
    for (int i = 0; i < DMAC_REQUESTS; i++)
        p->sel[i] = (value & (1 << i)) ? 1 : 0;
    dmac_schedule(p);
}

uint32_t pmb887x_dmac_get_sel(pmb887x_dmac_t *p) {
    uint32_t value = 0;
    for (int i = 0; i < DMAC_REQUESTS; i++)
        value |= p->sel[i] << i;
    return value;
}

static void dmac_run_channels(void *opaque) {
    pmb887x_dmac_t *p = opaque;

    if (!clock_is_enabled(p->clock))
        return;

    RCU_READ_LOCK_GUARD();
    int budget = DMAC_MAX_BURSTS_PER_PASS;
    p->is_in_pass = true;
    while (p->dmac_pending && budget-- > 0) {
        p->dmac_pending = false;
        for (int i = 0; i < DMAC_CHANNELS; i++)
            dmac_channel_run(p, &p->ch[i]);
        if (pmb887x_srb_get_ris(&p->srb_tc) || pmb887x_srb_get_ris(&p->srb_err))
            break;
    }
    p->is_in_pass = false;
    if (p->dmac_pending)
        timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + 1);
}

static void dmac_handle_signal_sel0_sreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->sreq, 0, request, level);
}

static void dmac_handle_signal_sel0_breq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->breq, 0, request, level);
}

static void dmac_handle_signal_sel0_lsreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->lsreq, 0, request, level);
}

static void dmac_handle_signal_sel0_lbreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->lbreq, 0, request, level);
}

static void dmac_handle_signal_sel1_sreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->sreq, 1, request, level);
}

static void dmac_handle_signal_sel1_breq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->breq, 1, request, level);
}

static void dmac_handle_signal_sel1_lsreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->lsreq, 1, request, level);
}

static void dmac_handle_signal_sel1_lbreq(void *opaque, int request, int level) {
    pmb887x_dmac_t *p = opaque;
    dmac_handle_signal(p, &p->lbreq, 1, request, level);
}

static bool dmac_stream_get_state(DMAStream *stream, DMAStreamState *state) {
    pmb887x_dmac_t *p = stream->controller;
    pmb887x_dmac_ch_t *stream_ch = &p->ch[stream - p->stream];
    uint32_t control = stream_ch->control;

    if (!clock_is_enabled(p->clock))
        return false;
    if (!(p->config & DMAC_CONFIG_ENABLE) || !(stream_ch->config & DMAC_CH_CONFIG_ENABLE))
        return false;
    if (stream_ch->config & DMAC_CH_CONFIG_HALT)
        return false;
    if (!dmac_is_stream(stream_ch))
        return false;
    if (!dmac_has_valid_widths(control))
        return false;

    for (int i = 0; i < DMAC_CHANNELS; i++) {
        pmb887x_dmac_ch_t *ch = &p->ch[i];
        if (ch != stream_ch && (ch->config & DMAC_CH_CONFIG_ENABLE) && !dmac_is_ram_destination(p, ch))
            return false;
    }

    uint32_t src_width = dmac_get_width((control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    uint32_t dst_burst_size = dmac_get_burst_size((control & DMAC_CH_CONTROL_DB_SIZE) >> DMAC_CH_CONTROL_DB_SIZE_SHIFT);
    uint32_t tx_size = (control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;

    state->as = &p->downstream_as;
    state->source_addr = stream_ch->src_addr;
    state->dest_addr = stream_ch->dst_addr;
    state->dest_width = dst_width;
    state->is_dest_increment = (control & DMAC_CH_CONTROL_DI) != 0;
    state->burst_bytes = dst_burst_size * dst_width;
    state->is_device_flow_controller = !dmac_is_dmac_flow_controller(stream_ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    state->bursts_left = state->is_device_flow_controller ? 0 : tx_size * src_width / state->burst_bytes;
    return true;
}

/*
 * Bursts of a stream from little-endian RAM, read in one go: the bytes already in the FIFO go out first, the source
 * follows, and a prefetching channel fills the FIFO again, as dmac_transfer_memory_to_destination ends burst by
 * burst while the transfer does not end.
 */
static bool dmac_stream_copy_bursts(
    pmb887x_dmac_t *p,
    pmb887x_dmac_ch_t *ch,
    uint8_t *data,
    uint32_t bytes,
    bool is_prefetching
) {
    uint32_t src_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_S_WIDTH) >> DMAC_CH_CONTROL_S_WIDTH_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    uint32_t tx_size = (ch->control & DMAC_CH_CONTROL_TRANSFER_SIZE) >> DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT;
    bool is_dmac_flow_controller = dmac_is_dmac_flow_controller(ch->config & DMAC_CH_CONFIG_FLOW_CTRL);
    bool is_little_endian = dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_S_AHB2) != 0) == DEVICE_LITTLE_ENDIAN &&
        dmac_master_endian(p, (ch->control & DMAC_CH_CONTROL_D_AHB2) != 0) == DEVICE_LITTLE_ENDIAN;

    if (!(ch->config & DMAC_CH_CONFIG_ENABLE) || (ch->config & DMAC_CH_CONFIG_HALT))
        return false;
    if (src_width != dst_width || !(ch->control & DMAC_CH_CONTROL_SI) || !is_little_endian)
        return false;
    if (ch->delivered_byte_remainder != 0 || ch->fifo_bytes > bytes || ch->fifo_bytes % src_width != 0)
        return false;
    if ((ch->src_addr | ch->dst_addr) & (src_width - 1))
        return false;
    uint32_t prefetch_bytes = is_prefetching ? DMAC_FIFO_SIZE : 0;
    if (is_dmac_flow_controller && tx_size * src_width <= bytes + prefetch_bytes)
        return false;

    uint32_t source_bytes = bytes - ch->fifo_bytes;
    const uint8_t *source = dmac_get_direct_source(p, ch->src_addr, source_bytes + prefetch_bytes);
    if (!source)
        return false;

    memcpy(data, ch->fifo, ch->fifo_bytes);
    memcpy(data + ch->fifo_bytes, source, source_bytes);
    memcpy(ch->fifo, source + source_bytes, prefetch_bytes);
    ch->fifo_bytes = prefetch_bytes;
    ch->src_addr += source_bytes + prefetch_bytes;
    if (ch->control & DMAC_CH_CONTROL_DI)
        ch->dst_addr += bytes;
    dmac_transfer_advance(p, ch, bytes / src_width);
    return true;
}

static void dmac_stream_read_bursts(DMAStream *stream, uint8_t *data, uint32_t bursts) {
    pmb887x_dmac_t *p = stream->controller;
    pmb887x_dmac_ch_t *ch = &p->ch[stream - p->stream];
    uint32_t dst_burst_size = dmac_get_burst_size((ch->control & DMAC_CH_CONTROL_DB_SIZE) >> DMAC_CH_CONTROL_DB_SIZE_SHIFT);
    uint32_t dst_width = dmac_get_width((ch->control & DMAC_CH_CONTROL_D_WIDTH) >> DMAC_CH_CONTROL_D_WIDTH_SHIFT);
    bool is_prefetching = (ch->config & DMAC_CH_CONFIG_FLOW_CTRL) == DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER;

    if (dmac_stream_copy_bursts(p, ch, data, bursts * dst_burst_size * dst_width, is_prefetching))
        return;
    p->stream_data = data;
    for (uint32_t i = 0; i < bursts; i++)
        dmac_transfer_memory_to_destination(p, ch, dst_burst_size, is_prefetching);
    p->stream_data = NULL;
}

static const MemoryRegionOps io_ops = {
    .read           = dmac_io_read,
    .write          = dmac_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 4,
        .max_access_size    = 4
    }
};

static void dmac_reset(DeviceState *dev);

static void dmac_handle_reset(void *opaque, int _id, int level) {
    if (level)
        dmac_reset(DEVICE(opaque));
}

static void dmac_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    pmb887x_dmac_t *p = PMB887X_DMAC(obj);
    p->clock = qdev_init_clock_in(dev, "clk", dmac_clock_update, p, ClockUpdate);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, dmac_run_channels, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-dmac", DMAC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_err);

    for (int i = 0; i < DMAC_CHANNELS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_tc[i]);

    qdev_init_gpio_out_named(dev, p->TC[0], "SEL0_TC", DMAC_REQUESTS);
    qdev_init_gpio_out_named(dev, p->TC[1], "SEL1_TC", DMAC_REQUESTS);

    qdev_init_gpio_out_named(dev, p->CLR[0], "SEL0_CLR", DMAC_REQUESTS);
    qdev_init_gpio_out_named(dev, p->CLR[1], "SEL1_CLR", DMAC_REQUESTS);

    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel0_sreq, "SEL0_SREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel0_breq, "SEL0_BREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel0_lsreq, "SEL0_LSREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel0_lbreq, "SEL0_LBREQ", DMAC_REQUESTS);

    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel1_sreq, "SEL1_SREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel1_breq, "SEL1_BREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel1_lsreq, "SEL1_LSREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_signal_sel1_lbreq, "SEL1_LBREQ", DMAC_REQUESTS);
    qdev_init_gpio_in_named(dev, dmac_handle_reset, "MODULE_RESET", 3);
}

static int dmac_tc_irq_router(void *_opaque, int event_id) {
    if (event_id < DMAC_CHANNELS)
        return event_id;

    hw_error("Unknown event id: %d\n", event_id);
}

static int dmac_err_irq_router(void *_opaque, int _event_id) {
    return 0;
}

static void dmac_realize(DeviceState *dev, Error **errp) {
    pmb887x_dmac_t *p = PMB887X_DMAC(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_dmac_regs);

    if (!clock_has_source(p->clock)) {
        error_setg(errp, "DMAC 'clk' input is not connected");
        return;
    }
    if (!p->downstream) {
        error_setg(errp, "DMAC 'downstream' link not set");
        return;
    }

    address_space_init(&p->downstream_as, p->downstream, "pl080-downstream");
    dma_sink_cache_init(&p->downstream_sink, &p->downstream_as);
    p->source_listener = (MemoryListener) {
        .name = "pmb887x-dmac-source",
        .commit = dmac_source_commit,
    };
    memory_listener_register(&p->source_listener, &p->downstream_as);

    for (int i = 0; i < DMAC_CHANNELS; i++) {
        p->ch[i].id = i;
        p->stream[i] = (DMAStream) {
            .controller = p,
            .get_state = dmac_stream_get_state,
            .read_bursts = dmac_stream_read_bursts,
        };
    }

    pmb887x_srb_init(&p->srb_err, &p->irq_err, 1);
    pmb887x_srb_set_irq_router(&p->srb_err, p, dmac_err_irq_router);

    pmb887x_srb_init(&p->srb_tc, p->irq_tc, ARRAY_SIZE(p->irq_tc));
    pmb887x_srb_set_irq_router(&p->srb_tc, p, dmac_tc_irq_router);
}

static void dmac_reset(DeviceState *dev) {
    pmb887x_dmac_t *p = PMB887X_DMAC(dev);

    timer_del(p->timer);

    pmb887x_srb_reset(&p->srb_err);
    pmb887x_srb_reset(&p->srb_tc);

    for (int i = 0; i < DMAC_CHANNELS; i++)
        p->ch[i] = (pmb887x_dmac_ch_t) { .id = i };

    p->dmac_pending = false;
    p->is_in_pass = false;
    p->config = 0;
    p->sync = 0;
    memset(p->sel, 0, sizeof(p->sel));
    dmac_clear_software_requests(p);

    for (size_t sel = 0; sel < DMAC_MULTIPLEXOR; sel++) {
        for (size_t request = 0; request < DMAC_REQUESTS; request++) {
            qemu_set_irq(p->CLR[sel][request], 0);
            qemu_set_irq(p->TC[sel][request], 0);
        }
    }
}

static const Property dmac_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_dmac_t, revision, 0),
    DEFINE_PROP_UINT32("peripheral-id", pmb887x_dmac_t, peripheral_id, 0),
    DEFINE_PROP_LINK("downstream", pmb887x_dmac_t, downstream, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void dmac_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, dmac_properties);
    device_class_set_legacy_reset(dc, dmac_reset);
    dc->realize = dmac_realize;
}

static const TypeInfo dmac_info = {
    .name           = TYPE_PMB887X_DMAC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_dmac_t),
    .instance_init  = dmac_init,
    .class_init     = dmac_class_init,
};

static void dmac_register_types(void) {
    type_register_static(&dmac_info);
}
type_init(dmac_register_types)
