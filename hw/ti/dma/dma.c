/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/dma/dma-sink.h"
#include "hw/ti/dma.h"
#include "hw/ti/tipb.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "system/address-spaces.h"
#include "system/debug-channel.h"

#include "regs.h"

#define DMA_IRQS 7
#define DMA_IRQ_LCD 6
#define DMA_LCD_FRAMES 2
#define DMA_CHANNELS 9
#define DMA_CHANNEL_STRIDE (DMA_CSDP1 - DMA_CSDP0)
#define DMA_SHARED_IRQ_CHANNELS 3
#define DMA_REQUESTS 32
#define DMA_CSR_EVENTS (DMA_CSR_TOUT | DMA_CSR_DROP | DMA_CSR_HALF | DMA_CSR_FRAME | DMA_CSR_LAST | DMA_CSR_BLOCK)
#define DMA_CICR_RESET (DMA_CICR_TOUT_IE | DMA_CICR_DROP_IE)
#define DMA_GCR_RESET DMA_GCR_AUTOGATING_ON
/* SPRU674 gives no access timing; every element costs one read and one write access of this many DMA clocks. */
#define DMA_ACCESS_CYCLES 2
#define DMA_ELEMENT_CYCLES (2 * DMA_ACCESS_CYCLES)

/* SPRU674 Table 13: DMA_CCR SRC_AMODE and DST_AMODE. */
enum DmaAddressMode {
    DMA_AMODE_CONSTANT,
    DMA_AMODE_POST_INC,
    DMA_AMODE_SINGLE_INDEX,
    DMA_AMODE_DOUBLE_INDEX,
};

/* SPRU674 Table 25: FRAME_MODE, FRAME_IT_IE, BUS_ERROR_IT_IE and LCD_SOURCE are read/write. */
#define DMA_LCD_CTRL_RW_BITS (DMA_LCD_CTRL_FRAME_MODE | DMA_LCD_CTRL_FRAME_IT_IE | DMA_LCD_CTRL_BUS_ERROR_IT_IE | \
    DMA_LCD_CTRL_LCD_SOURCE)

typedef struct DmaLcdFrame DmaLcdFrame;

struct DmaLcdFrame {
    uint32_t top;
    uint32_t bottom;
};

typedef struct DmaChannelConfig DmaChannelConfig;
typedef struct DmaChannel DmaChannel;

/* SPRU674 section 3.1.5: the programming set of a channel, copied to the active set when a transfer starts. */
struct DmaChannelConfig {
    uint32_t src;
    uint32_t dst;
    uint16_t elements;
    uint16_t frames;
    uint16_t frame_index;
    uint16_t element_index;
};

struct DmaChannel {
    TiDma *dma;
    QEMUTimer timer;
    DMAStream stream;
    uint16_t csdp;
    uint16_t ccr;
    uint16_t cicr;
    uint16_t status;
    uint16_t cpc;
    DmaChannelConfig program;
    DmaChannelConfig active;

    bool is_running;
    bool is_waiting_end_prog;
    bool is_request_pending;
    bool is_in_service;
    bool is_moving;
    uint32_t src_addr;
    uint32_t dst_addr;
    uint32_t element;
    uint32_t frame;
    uint32_t service_elements;
    uint32_t service_done;
    int64_t service_start_ns;
};

struct TiDma {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    MemoryRegion *downstream;
    AddressSpace downstream_as;
    DMASinkCache downstream_sink;
    qemu_irq irqs[DMA_IRQS];

    uint16_t gcr;
    uint32_t request_levels;
    DmaChannel channels[DMA_CHANNELS];

    uint16_t lcd_ctrl;
    DmaLcdFrame lcd_frames[DMA_LCD_FRAMES];
    uint32_t lcd_addr;
    int lcd_frame;
};

static void dma_lcd_update_irq(TiDma *p) {
    uint16_t ctrl = p->lcd_ctrl;
    bool is_frame_end = (ctrl & DMA_LCD_CTRL_FRAME_IT_IE) &&
        (ctrl & (DMA_LCD_CTRL_FRAME_1_IT_COND | DMA_LCD_CTRL_FRAME_2_IT_COND));
    bool is_bus_error = (ctrl & DMA_LCD_CTRL_BUS_ERROR_IT_IE) && (ctrl & DMA_LCD_CTRL_BUS_ERROR_IT_COND);

    qemu_set_irq(p->irqs[DMA_IRQ_LCD], is_frame_end || is_bus_error);
}

void ti_dma_lcd_start(TiDma *p) {
    p->lcd_frame = 0;
    p->lcd_addr = p->lcd_frames[0].top;
}

/* SPRU674 section 4.2.1: after the bottom address of a frame buffer, inclusive, the channel goes on at a top. */
static void dma_lcd_finish_frame(TiDma *p) {
    bool is_dual = p->lcd_ctrl & DMA_LCD_CTRL_FRAME_MODE;

    p->lcd_ctrl |= p->lcd_frame ? DMA_LCD_CTRL_FRAME_2_IT_COND : DMA_LCD_CTRL_FRAME_1_IT_COND;
    if (is_dual)
        p->lcd_frame ^= 1;
    p->lcd_addr = p->lcd_frames[p->lcd_frame].top;
    dma_lcd_update_irq(p);
}

void ti_dma_lcd_read(TiDma *p, uint16_t *data, size_t count) {
    while (count) {
        uint32_t bottom = p->lcd_frames[p->lcd_frame].bottom;
        size_t words = count;
        if (bottom >= p->lcd_addr)
            words = MIN(count, (bottom - p->lcd_addr) / 2 + 1);

        address_space_read(&p->downstream_as, p->lcd_addr, MEMTXATTRS_UNSPECIFIED, data, words * 2);
        for (size_t i = 0; i < words; i++)
            le16_to_cpus(&data[i]);
        data += words;
        count -= words;

        if (p->lcd_addr + (words - 1) * 2 == bottom) {
            dma_lcd_finish_frame(p);
        } else {
            p->lcd_addr += words * 2;
        }
    }
}

/* SPRU674 section 3.1.15: channels 0-2 share their interrupt lines with channels 6-8. */
static int dma_get_irq_line(int n) {
    return n < DMA_IRQS - 1 ? n : n - (DMA_IRQS - 1);
}

static DmaChannel *dma_get_shared_channel(TiDma *p, int n) {
    if (n < DMA_SHARED_IRQ_CHANNELS)
        return &p->channels[n + DMA_IRQS - 1];
    if (n >= DMA_IRQS - 1)
        return &p->channels[n - (DMA_IRQS - 1)];
    return NULL;
}

static int dma_channel_index(DmaChannel *ch) {
    return ch - ch->dma->channels;
}

static void dma_update_channel_irq(DmaChannel *ch) {
    TiDma *p = ch->dma;
    int n = dma_channel_index(ch);
    DmaChannel *shared = dma_get_shared_channel(p, n);
    bool level = ch->status & DMA_CSR_EVENTS;

    if (shared)
        level |= shared->status & DMA_CSR_EVENTS;
    qemu_set_irq(p->irqs[dma_get_irq_line(n)], level);
}

/* SPRU674 section 6.1, Table 14: a status bit is set only when its interrupt enable bit is set. */
static void dma_channel_raise(DmaChannel *ch, uint16_t event, uint16_t enable) {
    if (!(ch->cicr & enable))
        return;
    ch->status |= event;
    dma_update_channel_irq(ch);
}

static unsigned dma_channel_element_bytes(DmaChannel *ch) {
    uint32_t type = (ch->csdp & DMA_CSDP_DATA_TYPE) >> DMA_CSDP_DATA_TYPE_SHIFT;

    /* SPRU674 Table 12 calls DATA_TYPE 3 illegal; the model moves 32-bit elements for it. */
    return 1U << MIN(type, DMA_CSDP_DATA_TYPE_S32);
}

/* SPRU674 sections 3.1.8-3.1.11: the address of the next element, from the last byte of the current one. */
static uint32_t dma_next_address(DmaChannel *ch, uint32_t addr, enum DmaAddressMode mode, bool is_frame_end) {
    unsigned bytes = dma_channel_element_bytes(ch);
    int16_t element_index = ch->active.element_index;
    int16_t frame_index = ch->active.frame_index;

    switch (mode) {
        case DMA_AMODE_CONSTANT:
            return addr;
        case DMA_AMODE_POST_INC:
            return addr + bytes;
        case DMA_AMODE_SINGLE_INDEX:
            return addr + bytes - 1 + element_index;
        case DMA_AMODE_DOUBLE_INDEX:
            return addr + bytes - 1 + (is_frame_end ? frame_index : element_index);
    }
    g_assert_not_reached();
}

static int64_t dma_channel_element_ns(DmaChannel *ch, uint32_t elements) {
    return clock_ticks_to_ns(ch->dma->clk, (uint64_t) elements * DMA_ELEMENT_CYCLES);
}

static void dma_channel_arm(DmaChannel *ch) {
    if (!clock_get_hz(ch->dma->clk)) {
        timer_del(&ch->timer);
        return;
    }
    timer_mod(&ch->timer, ch->service_start_ns + dma_channel_element_ns(ch, ch->service_done + 1));
}

static uint32_t dma_channel_elements_left(DmaChannel *ch) {
    uint32_t elements = ch->active.elements;
    return (ch->active.frames - ch->frame) * elements - ch->element;
}

static bool dma_channel_is_synchronized(DmaChannel *ch) {
    return ch->ccr & DMA_CCR_SYNC;
}

/* SPRU674 section 3.1.3: a synchronized channel moves an element or, with FS, a frame per DMA request. */
static void dma_channel_start_service(DmaChannel *ch, int64_t now_ns) {
    uint32_t elements = dma_channel_elements_left(ch);

    if (dma_channel_is_synchronized(ch)) {
        if (!ch->is_request_pending)
            return;
        ch->is_request_pending = false;
        elements = (ch->ccr & DMA_CCR_FS) ? ch->active.elements - ch->element : 1;
    }
    if (!elements)
        return;
    ch->is_in_service = true;
    ch->service_elements = elements;
    ch->service_done = 0;
    ch->service_start_ns = now_ns;
    dma_channel_arm(ch);
}

static void dma_channel_load(DmaChannel *ch) {
    ch->active = ch->program;
    ch->src_addr = ch->active.src;
    ch->dst_addr = ch->active.dst;
    ch->element = 0;
    ch->frame = 0;
}

static void dma_channel_stop(DmaChannel *ch) {
    timer_del(&ch->timer);
    ch->is_running = false;
    ch->is_waiting_end_prog = false;
    ch->is_in_service = false;
}

/* SPRU674 Table 3: autoinitialization reloads the programming set at the end of the block. */
static void dma_channel_restart(DmaChannel *ch, int64_t now_ns) {
    ch->is_waiting_end_prog = false;
    dma_channel_load(ch);
    dma_channel_start_service(ch, now_ns);
}

static void dma_channel_finish_block(DmaChannel *ch, int64_t now_ns) {
    bool is_reload_allowed = ch->ccr & (DMA_CCR_REPEAT | DMA_CCR_END_PROG);

    dma_channel_raise(ch, DMA_CSR_BLOCK, DMA_CICR_BLOCK_IE);
    ch->is_in_service = false;
    if (!(ch->ccr & DMA_CCR_AUTO_INIT)) {
        ch->ccr &= ~DMA_CCR_EN;
        dma_channel_stop(ch);
        return;
    }
    if (is_reload_allowed) {
        dma_channel_restart(ch, now_ns);
        return;
    }
    ch->is_waiting_end_prog = true;
}

/* SPRU674 section 3.1.15 and Table 24: the status events and the progress counter of one moved element. */
static void dma_channel_account_element(DmaChannel *ch, uint32_t dst_addr) {
    uint32_t elements = ch->active.elements;
    bool is_frame_end = ++ch->element == elements;
    bool is_last_frame = ch->frame + 1 == ch->active.frames;

    if (ch->element == 1 && is_last_frame)
        dma_channel_raise(ch, DMA_CSR_LAST, DMA_CICR_LAST_IE);
    if (ch->element * 2 >= elements && (ch->element - 1) * 2 < elements)
        dma_channel_raise(ch, DMA_CSR_HALF, DMA_CICR_HALF_IE);
    bool is_element_synchronized = dma_channel_is_synchronized(ch) && !(ch->ccr & DMA_CCR_FS);
    if (is_element_synchronized || is_frame_end)
        ch->cpc = dst_addr;
    if (!is_frame_end)
        return;
    dma_channel_raise(ch, DMA_CSR_FRAME, DMA_CICR_FRAME_IE);
    ch->element = 0;
    ch->frame++;
}

static void dma_channel_finish_element(DmaChannel *ch) {
    bool is_frame_end = ch->element + 1 == ch->active.elements;
    uint32_t dst_addr = ch->dst_addr;
    enum DmaAddressMode src_mode = (ch->ccr & DMA_CCR_SRC_AMODE) >> DMA_CCR_SRC_AMODE_SHIFT;
    enum DmaAddressMode dst_mode = (ch->ccr & DMA_CCR_DST_AMODE) >> DMA_CCR_DST_AMODE_SHIFT;

    ch->src_addr = dma_next_address(ch, ch->src_addr, src_mode, is_frame_end);
    ch->dst_addr = dma_next_address(ch, dst_addr, dst_mode, is_frame_end);
    dma_channel_account_element(ch, dst_addr);
}

/* SPRU674 section 3.1.12: the element moves with accesses of its own size on both ports. */
static void dma_channel_move_element(DmaChannel *ch) {
    TiDma *p = ch->dma;
    unsigned bytes = dma_channel_element_bytes(ch);
    uint8_t data[4];

    address_space_read(&p->downstream_as, ch->src_addr, MEMTXATTRS_UNSPECIFIED, data, bytes);
    if (!dma_sink_write_block(&p->downstream_sink, ch->dst_addr, data, bytes, 1, false, &ch->stream))
        address_space_write(&p->downstream_as, ch->dst_addr, MEMTXATTRS_UNSPECIFIED, data, bytes);
    dma_channel_finish_element(ch);
}

static bool dma_channel_is_ram_destination(DmaChannel *ch) {
    hwaddr length = 1;
    hwaddr offset;

    RCU_READ_LOCK_GUARD();
    MemoryRegion *mr = address_space_translate(&ch->dma->downstream_as, ch->dst_addr, &offset, &length, true,
        MEMTXATTRS_UNSPECIFIED);
    return memory_access_is_direct(mr, true, MEMTXATTRS_UNSPECIFIED);
}

/* A memory-to-device transfer of one element per request that raises no event before the end of its block. */
static bool dma_channel_is_stream(DmaChannel *ch) {
    enum DmaAddressMode src_mode = (ch->ccr & DMA_CCR_SRC_AMODE) >> DMA_CCR_SRC_AMODE_SHIFT;
    enum DmaAddressMode dst_mode = (ch->ccr & DMA_CCR_DST_AMODE) >> DMA_CCR_DST_AMODE_SHIFT;

    if (!ch->is_running || ch->is_waiting_end_prog)
        return false;
    if (!dma_channel_is_synchronized(ch) || (ch->ccr & DMA_CCR_FS))
        return false;
    if (ch->cicr & (DMA_CICR_HALF_IE | DMA_CICR_FRAME_IE | DMA_CICR_LAST_IE))
        return false;
    return src_mode == DMA_AMODE_POST_INC && dst_mode == DMA_AMODE_CONSTANT;
}

static bool dma_stream_get_state(DMAStream *stream, DMAStreamState *state) {
    DmaChannel *stream_ch = stream->controller;
    TiDma *p = stream_ch->dma;
    unsigned bytes = dma_channel_element_bytes(stream_ch);

    if (!clock_get_hz(p->clk) || !dma_channel_is_stream(stream_ch))
        return false;
    for (int i = 0; i < DMA_CHANNELS; i++) {
        DmaChannel *ch = &p->channels[i];

        if (ch != stream_ch && ch->is_running && !dma_channel_is_ram_destination(ch))
            return false;
    }

    *state = (DMAStreamState) {
        .as = &p->downstream_as,
        .source_addr = stream_ch->src_addr,
        .dest_addr = stream_ch->dst_addr,
        .dest_width = bytes,
        .burst_bytes = bytes,
        .request_ns = dma_channel_element_ns(stream_ch, 1),
        .bursts_left = dma_channel_elements_left(stream_ch),
    };
    return true;
}

static void dma_stream_read_bursts(DMAStream *stream, uint8_t *data, uint32_t bursts) {
    DmaChannel *ch = stream->controller;
    unsigned bytes = dma_channel_element_bytes(ch);

    for (uint32_t i = 0; i < bursts; i++) {
        address_space_read(&ch->dma->downstream_as, ch->src_addr, MEMTXATTRS_UNSPECIFIED, data + i * bytes, bytes);
        dma_channel_finish_element(ch);
    }
}

/*
 * The elements of the current service whose time has come move in one pass, each at its own time. The service of a
 * request ends once its last element is read: a peripheral that answers that read with its next request, as the
 * MMC/SD controller does after AF_Level + 1 reads (SPRU680 section 1.9.1), is not dropped.
 */
static void dma_channel_handle_timer(void *opaque) {
    DmaChannel *ch = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (ch->is_in_service) {
        int64_t due_ns = ch->service_start_ns + dma_channel_element_ns(ch, ch->service_done + 1);
        bool is_service_end = ch->service_done + 1 == ch->service_elements;

        if (due_ns > now_ns) {
            dma_channel_arm(ch);
            return;
        }
        ch->is_in_service = !is_service_end;
        ch->is_moving = true;
        dma_channel_move_element(ch);
        ch->is_moving = false;
        ch->service_done++;
        if (ch->frame == ch->active.frames) {
            dma_channel_finish_block(ch, due_ns);
        } else if (is_service_end) {
            dma_channel_start_service(ch, due_ns);
        }
    }
}

static void dma_handle_clock(void *opaque, ClockEvent _event) {
    TiDma *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    qemu_clock_revoke_deferred_cb(NULL);
    for (int i = 0; i < DMA_CHANNELS; i++) {
        DmaChannel *ch = &p->channels[i];

        if (!ch->is_in_service)
            continue;
        ch->service_elements -= ch->service_done;
        ch->service_done = 0;
        ch->service_start_ns = now_ns;
        dma_channel_arm(ch);
    }
}

/*
 * SPRU674 sections 3.1.3 and 3.1.15: a DMA request triggers the channels synchronized on it; a request before the
 * previous one is served is dropped. SPRZ016F SYS_DMA_2: a request also stays pending while the channel is disabled.
 */
static void dma_handle_request(void *opaque, int n, int level) {
    TiDma *p = opaque;
    bool is_rising = level && !extract32(p->request_levels, n, 1);
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    p->request_levels = deposit32(p->request_levels, n, 1, level != 0);
    if (!is_rising)
        return;
    for (int i = 0; i < DMA_CHANNELS; i++) {
        DmaChannel *ch = &p->channels[i];

        if ((ch->ccr & DMA_CCR_SYNC) != n)
            continue;
        if (ch->is_request_pending || ch->is_in_service) {
            dma_channel_raise(ch, DMA_CSR_DROP, DMA_CICR_DROP_IE);
            continue;
        }
        ch->is_request_pending = true;
        if (ch->is_running && !ch->is_waiting_end_prog && !ch->is_moving)
            dma_channel_start_service(ch, now_ns);
    }
}

static void dma_channel_write_ccr(DmaChannel *ch, uint16_t value) {
    bool is_enabling = !(ch->ccr & DMA_CCR_EN) && (value & DMA_CCR_EN);
    bool is_disabling = (ch->ccr & DMA_CCR_EN) && !(value & DMA_CCR_EN);
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    ch->ccr = value;
    if (is_disabling) {
        dma_channel_stop(ch);
        return;
    }
    if (is_enabling) {
        ch->is_running = true;
        dma_channel_restart(ch, now_ns);
        return;
    }
    if (ch->is_waiting_end_prog && (value & DMA_CCR_END_PROG))
        dma_channel_restart(ch, now_ns);
}

/* SPRU674 Table 15: a read returns the status of both channels of a shared interrupt line and clears them. */
static uint16_t dma_channel_read_csr(DmaChannel *ch) {
    TiDma *p = ch->dma;
    DmaChannel *shared = dma_get_shared_channel(p, dma_channel_index(ch));
    uint16_t sync = (ch->is_request_pending || ch->is_in_service) ? DMA_CSR_SYNC : 0;
    uint16_t value = ch->status | sync;

    ch->status = 0;
    if (shared) {
        uint16_t shared_sync = (shared->is_request_pending || shared->is_in_service) ? DMA_CSR_SYNC : 0;

        value |= (shared->status | shared_sync) << DMA_CSR_ALT_STATUS_SHIFT;
        shared->status = 0;
    }
    dma_update_channel_irq(ch);
    return value;
}

static uint64_t dma_channel_read(DmaChannel *ch, hwaddr reg) {
    switch (reg) {
        case DMA_CSDP0:
            return ch->csdp;
        case DMA_CCR0:
            return ch->ccr;
        case DMA_CICR0:
            return ch->cicr;
        case DMA_CSR0:
            return dma_channel_read_csr(ch);
        case DMA_CSSA_L0:
            return extract32(ch->program.src, 0, 16);
        case DMA_CSSA_U0:
            return extract32(ch->program.src, 16, 16);
        case DMA_CDSA_L0:
            return extract32(ch->program.dst, 0, 16);
        case DMA_CDSA_U0:
            return extract32(ch->program.dst, 16, 16);
        case DMA_CEN0:
            return ch->program.elements;
        case DMA_CFN0:
            return ch->program.frames;
        case DMA_CFI0:
            return ch->program.frame_index;
        case DMA_CEI0:
            return ch->program.element_index;
        case DMA_CPC0:
            return ch->cpc;
        default:
            return 0;
    }
}

static void dma_channel_write(DmaChannel *ch, hwaddr reg, uint16_t value) {
    switch (reg) {
        case DMA_CSDP0:
            ch->csdp = value;
            break;
        case DMA_CCR0:
            dma_channel_write_ccr(ch, value);
            break;
        case DMA_CICR0:
            ch->cicr = value;
            break;
        case DMA_CSSA_L0:
            ch->program.src = deposit32(ch->program.src, 0, 16, value);
            break;
        case DMA_CSSA_U0:
            ch->program.src = deposit32(ch->program.src, 16, 16, value);
            break;
        case DMA_CDSA_L0:
            ch->program.dst = deposit32(ch->program.dst, 0, 16, value);
            break;
        case DMA_CDSA_U0:
            ch->program.dst = deposit32(ch->program.dst, 16, 16, value);
            break;
        case DMA_CEN0:
            ch->program.elements = value;
            break;
        case DMA_CFN0:
            ch->program.frames = value;
            break;
        case DMA_CFI0:
            ch->program.frame_index = value;
            break;
        case DMA_CEI0:
            ch->program.element_index = value;
            break;
        default:
            break;
    }
}

static bool dma_is_channel_register(hwaddr addr) {
    return addr < DMA_CHANNELS * DMA_CHANNEL_STRIDE && addr % DMA_CHANNEL_STRIDE <= DMA_CPC0;
}

static uint64_t dma_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiDma *p = opaque;

    if (dma_is_channel_register(addr))
        return dma_channel_read(&p->channels[addr / DMA_CHANNEL_STRIDE], addr % DMA_CHANNEL_STRIDE);
    switch (addr) {
        case DMA_GCR:
            return p->gcr;
        case DMA_LCD_CTRL: {
            /* SPRU674 section 6 (DMA_LCD_CTRL): reading the register clears the condition bits. */
            uint16_t value = p->lcd_ctrl;
            p->lcd_ctrl &= DMA_LCD_CTRL_RW_BITS;
            dma_lcd_update_irq(p);
            return value;
        }
        case DMA_LCD_TOP_F1_L:
            return extract32(p->lcd_frames[0].top, 0, 16);
        case DMA_LCD_TOP_F1_U:
            return extract32(p->lcd_frames[0].top, 16, 16);
        case DMA_LCD_BOT_F1_L:
            return extract32(p->lcd_frames[0].bottom, 0, 16);
        case DMA_LCD_BOT_F1_U:
            return extract32(p->lcd_frames[0].bottom, 16, 16);
        case DMA_LCD_TOP_F2_L:
            return extract32(p->lcd_frames[1].top, 0, 16);
        case DMA_LCD_TOP_F2_U:
            return extract32(p->lcd_frames[1].top, 16, 16);
        case DMA_LCD_BOT_F2_L:
            return extract32(p->lcd_frames[1].bottom, 0, 16);
        case DMA_LCD_BOT_F2_U:
            return extract32(p->lcd_frames[1].bottom, 16, 16);
        default:
            return 0;
    }
}

/* SPRU674 Tables 26-33: bit 0 of the lower address words is fixed at 0. */
static void dma_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiDma *p = opaque;

    if (dma_is_channel_register(addr)) {
        dma_channel_write(&p->channels[addr / DMA_CHANNEL_STRIDE], addr % DMA_CHANNEL_STRIDE, value);
        return;
    }
    switch (addr) {
        case DMA_GCR:
            p->gcr = value;
            break;
        case DMA_LCD_CTRL:
            p->lcd_ctrl = (p->lcd_ctrl & ~DMA_LCD_CTRL_RW_BITS) | (value & DMA_LCD_CTRL_RW_BITS);
            dma_lcd_update_irq(p);
            break;
        case DMA_LCD_TOP_F1_L:
            p->lcd_frames[0].top = deposit32(p->lcd_frames[0].top, 0, 16, value & ~1);
            break;
        case DMA_LCD_TOP_F1_U:
            p->lcd_frames[0].top = deposit32(p->lcd_frames[0].top, 16, 16, value);
            break;
        case DMA_LCD_BOT_F1_L:
            p->lcd_frames[0].bottom = deposit32(p->lcd_frames[0].bottom, 0, 16, value & ~1);
            break;
        case DMA_LCD_BOT_F1_U:
            p->lcd_frames[0].bottom = deposit32(p->lcd_frames[0].bottom, 16, 16, value);
            break;
        case DMA_LCD_TOP_F2_L:
            p->lcd_frames[1].top = deposit32(p->lcd_frames[1].top, 0, 16, value & ~1);
            break;
        case DMA_LCD_TOP_F2_U:
            p->lcd_frames[1].top = deposit32(p->lcd_frames[1].top, 16, 16, value);
            break;
        case DMA_LCD_BOT_F2_L:
            p->lcd_frames[1].bottom = deposit32(p->lcd_frames[1].bottom, 0, 16, value & ~1);
            break;
        case DMA_LCD_BOT_F2_U:
            p->lcd_frames[1].bottom = deposit32(p->lcd_frames[1].bottom, 16, 16, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps dma_io_ops = {
    .read = dma_io_read,
    .write = dma_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void dma_init(Object *obj) {
    TiDma *p = TI_DMA(obj);

    memory_region_init_io(&p->mmio, obj, &dma_io_ops, p, TYPE_TI_DMA, DMA_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < DMA_IRQS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
    p->clk = qdev_init_clock_in(DEVICE(obj), "clk", dma_handle_clock, p, ClockUpdate);
    qdev_init_gpio_in_named(DEVICE(obj), dma_handle_request, "DMA_REQ", DMA_REQUESTS);
    for (int i = 0; i < DMA_CHANNELS; i++) {
        p->channels[i].dma = p;
        p->channels[i].stream = (DMAStream) {
            .controller = &p->channels[i],
            .get_state = dma_stream_get_state,
            .read_bursts = dma_stream_read_bursts,
        };
        timer_init_ns(&p->channels[i].timer, QEMU_CLOCK_VIRTUAL, dma_channel_handle_timer, &p->channels[i]);
    }
}

static void dma_realize(DeviceState *dev, Error **errp) {
    TiDma *p = TI_DMA(dev);

    if (!p->downstream) {
        error_setg(errp, "ti-dma needs its downstream memory");
        return;
    }
    address_space_init(&p->downstream_as, p->downstream, "ti-dma");
    dma_sink_cache_init(&p->downstream_sink, &p->downstream_as);
    debug_channel_init_device_regs(&p->dbg, dev, &ti_dma_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/*
 * SPRU674 Tables 10-33: DMA_GCR resets to 0x0008, DMA_CICR to 0x0003, the other control and status registers to 0;
 * the address and count registers are undefined.
 */
static void dma_reset_hold(Object *obj, ResetType _type) {
    TiDma *p = TI_DMA(obj);

    p->gcr = DMA_GCR_RESET;
    for (int i = 0; i < DMA_CHANNELS; i++) {
        DmaChannel *ch = &p->channels[i];

        dma_channel_stop(ch);
        ch->csdp = 0;
        ch->ccr = 0;
        ch->cicr = DMA_CICR_RESET;
        ch->status = 0;
        ch->cpc = 0;
        ch->is_request_pending = false;
        memset(&ch->program, 0, sizeof(ch->program));
        dma_update_channel_irq(ch);
    }

    p->lcd_ctrl = 0;
    memset(p->lcd_frames, 0, sizeof(p->lcd_frames));
    p->lcd_addr = 0;
    p->lcd_frame = 0;
    dma_lcd_update_irq(p);
}

static const Property dma_props[] = {
    DEFINE_PROP_LINK("downstream", TiDma, downstream, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void dma_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = dma_realize;
    device_class_set_props(dc, dma_props);
    RESETTABLE_CLASS(klass)->phases.hold = dma_reset_hold;
}

static const TypeInfo dma_types[] = {
    {
        .name = TYPE_TI_DMA,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiDma),
        .instance_init = dma_init,
        .class_init = dma_class_init,
    },
};

DEFINE_TYPES(dma_types)
