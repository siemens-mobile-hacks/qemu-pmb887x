/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/fifo32.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "system/debug-channel.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_MMICIF "ifx-mmicif"
OBJECT_DECLARE_SIMPLE_TYPE(IfxMmicif, IFX_MMICIF)

#define MMICIF_ID_BASE 0xF053C000
#define MMICIF_MMAP_A17 BIT(17)
#define MMICIF_DATA_LINES 16
#define MMICIF_HOST_HALFWORD_BITS 16
#define MMICIF_EVENTS 0xFF
#define MMICIF_FIFO_WORDS 8
#define MMICIF_FIFO_PORT_SIZE 0x4000
#define MMICIF_WORD_BUS_CYCLES 2
#define MMICIF_FIFOCFG_RESET (MMICIF_FIFOCFG_TXFC | MMICIF_FIFOCFG_TXFA_4 | MMICIF_FIFOCFG_TXBS_4_WORD | \
    MMICIF_FIFOCFG_RXFC | MMICIF_FIFOCFG_RXFA_4 | MMICIF_FIFOCFG_RXBS_4_WORD)
#define MMICIF_SINGLE_REQUESTS (MMICIF_RIS_LSREQ | MMICIF_RIS_SREQ | MMICIF_RIS_LBREQ)
#define MMICIF_ERRORS (MMICIF_RIS_TIMEOUT | MMICIF_RIS_TXF_OFL | MMICIF_RIS_RXF_UFL | MMICIF_RIS_UNK7)
#define MMICIF_DMA_REQUESTS (MMICIF_DMAE_LSREQ | MMICIF_DMAE_SREQ | MMICIF_DMAE_LBREQ | MMICIF_DMAE_BREQ)

enum MmicifIrqType {
    MMICIF_SINGLE_REQ_IRQ,
    MMICIF_BURST_REQ_IRQ,
    MMICIF_ERROR_IRQ,
    MMICIF_IRQ_COUNT,
};

enum MmicifPacket {
    MMICIF_PACKET_NONE,
    MMICIF_PACKET_TX,
    MMICIF_PACKET_RX,
};

struct IfxMmicif {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion mmap;
    DebugChannel dbg;
    MemoryBus *host_bus;
    qemu_irq data_out[MMICIF_DATA_LINES];
    qemu_irq address_out;
    qemu_irq address_strobe_out;
    qemu_irq cs_out[2];
    qemu_irq wr_out;
    qemu_irq rd_out;
    qemu_irq burst_clock_out;
    qemu_irq aux_out;
    uint32_t module_id;
    IfxClc clc;
    uint32_t config;
    uint32_t dmapace;
    uint32_t timeout;
    uint32_t fifocfg;
    uint32_t fifoaddr;
    uint32_t next_tx_size;
    uint32_t next_rx_size;
    uint32_t received_size;
    uint32_t buscon1;
    uint32_t tima1;
    uint32_t timb1;
    uint32_t timc1;
    uint32_t timd1;
    qemu_irq irq[MMICIF_IRQ_COUNT];
    IfxSrb srb;

    Fifo32 fifo;
    enum MmicifPacket packet;
    uint32_t packet_size;
    uint32_t packet_words;
    uint32_t bus_words;
    uint32_t bus_address;
    uint32_t request;
    uint32_t request_words;
    uint32_t request_words_left;

    uint32_t transfer_words;
    int64_t transfer_end_ns;
    int64_t transfer_remaining_ns;
    QEMUTimer *transfer_timer;

    qemu_irq dmac_sreq;
    qemu_irq dmac_breq;
    qemu_irq dmac_lsreq;
    qemu_irq dmac_lbreq;
};

static uint64_t mmicif_mmap_read(void *opaque, hwaddr haddr, unsigned size);
static void mmicif_mmap_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size);

static void mmicif_update_requests(IfxMmicif *p) {
    uint32_t events = ifx_srb_get_mis(&p->srb);
    uint32_t requests = events & ifx_srb_get_dmae(&p->srb);
    uint32_t interrupts = events & ~requests;

    qemu_set_irq(p->irq[MMICIF_SINGLE_REQ_IRQ], (interrupts & MMICIF_SINGLE_REQUESTS) != 0);
    qemu_set_irq(p->irq[MMICIF_BURST_REQ_IRQ], (interrupts & MMICIF_RIS_BREQ) != 0);
    qemu_set_irq(p->irq[MMICIF_ERROR_IRQ], (interrupts & MMICIF_ERRORS) != 0);

    qemu_set_irq(p->dmac_sreq, (requests & MMICIF_RIS_SREQ) != 0);
    qemu_set_irq(p->dmac_breq, (requests & MMICIF_RIS_BREQ) != 0);
    qemu_set_irq(p->dmac_lsreq, (requests & MMICIF_RIS_LSREQ) != 0);
    qemu_set_irq(p->dmac_lbreq, (requests & MMICIF_RIS_LBREQ) != 0);
}

static uint32_t mmicif_get_burst_words(IfxMmicif *p) {
    if (p->packet == MMICIF_PACKET_RX)
        return 1U << ((p->fifocfg & MMICIF_FIFOCFG_RXBS) >> MMICIF_FIFOCFG_RXBS_SHIFT);
    return 1U << ((p->fifocfg & MMICIF_FIFOCFG_TXBS) >> MMICIF_FIFOCFG_TXBS_SHIFT);
}

static uint32_t mmicif_size_to_words(uint32_t size, uint32_t alignment) {
    uint32_t word_characters = MAX(sizeof(uint32_t) >> alignment, 1);
    return DIV_ROUND_UP(size, word_characters);
}

static void mmicif_packet_start(IfxMmicif *p) {
    bool is_rx_enabled = (p->config & MMICIF_CONFIG_RX_EN) && (p->fifocfg & MMICIF_FIFOCFG_RXFC);
    bool is_rx_ready = is_rx_enabled && fifo32_is_empty(&p->fifo);

    if (p->packet != MMICIF_PACKET_NONE)
        return;

    if (p->next_tx_size != 0) {
        uint32_t alignment = (p->fifocfg & MMICIF_FIFOCFG_TXFA) >> MMICIF_FIFOCFG_TXFA_SHIFT;
        p->packet = MMICIF_PACKET_TX;
        p->bus_address = p->fifoaddr;
        p->packet_size = p->next_tx_size;
        p->packet_words = mmicif_size_to_words(p->packet_size, alignment);
        p->next_tx_size = 0;
    } else if (p->next_rx_size != 0 && is_rx_ready) {
        uint32_t alignment = (p->fifocfg & MMICIF_FIFOCFG_RXFA) >> MMICIF_FIFOCFG_RXFA_SHIFT;
        p->packet = MMICIF_PACKET_RX;
        p->bus_address = p->fifoaddr;
        p->packet_size = p->next_rx_size;
        p->packet_words = mmicif_size_to_words(p->packet_size, alignment);
        p->bus_words = p->packet_words;
        p->next_rx_size = 0;
    }
}

static void mmicif_packet_finish(IfxMmicif *p) {
    if (p->packet_words == 0 && p->bus_words == 0 && fifo32_is_empty(&p->fifo))
        p->packet = MMICIF_PACKET_NONE;
}

static void mmicif_request_raise(IfxMmicif *p) {
    if (p->packet_words == 0 || p->request != 0)
        return;

    uint32_t burst_words = mmicif_get_burst_words(p);
    bool is_burst = p->packet_words >= burst_words;
    bool is_last = p->packet_words == (is_burst ? burst_words : 1);
    uint32_t words = is_burst ? burst_words : 1;
    bool is_rx = p->packet == MMICIF_PACKET_RX;
    uint32_t ready_words = is_rx ? fifo32_num_used(&p->fifo) : fifo32_num_free(&p->fifo);
    if (ready_words < words)
        return;

    if (is_burst) {
        p->request = is_last ? MMICIF_RIS_LBREQ : MMICIF_RIS_BREQ;
    } else {
        p->request = is_last ? MMICIF_RIS_LSREQ : MMICIF_RIS_SREQ;
    }
    p->request_words = words;
    p->request_words_left = words;
    ifx_srb_set_isr(&p->srb, p->request);
}

static void mmicif_transfer_start(IfxMmicif *p, int64_t start_ns) {
    uint32_t frequency_hz = ifx_clc_get_hz(&p->clc);
    if (p->transfer_words != 0 || frequency_hz == 0)
        return;

    uint32_t ready_words = fifo32_num_used(&p->fifo);
    if (p->packet == MMICIF_PACKET_RX)
        ready_words = MIN(p->bus_words, fifo32_num_free(&p->fifo));
    p->transfer_words = MIN(ready_words, mmicif_get_burst_words(p));
    if (p->transfer_words == 0)
        return;

    uint32_t word_clocks = MMICIF_WORD_BUS_CYCLES * MAX(p->tima1 & MMICIF_TIMA_CYCLE, 1);
    p->transfer_end_ns = start_ns + muldiv64(p->transfer_words * word_clocks, NANOSECONDS_PER_SECOND, frequency_hz);
    timer_mod(p->transfer_timer, p->transfer_end_ns);
}

static void mmicif_fifo_update(IfxMmicif *p, int64_t now_ns) {
    mmicif_packet_finish(p);
    mmicif_packet_start(p);
    mmicif_request_raise(p);
    mmicif_transfer_start(p, now_ns);
}

static void mmicif_transfer_complete(void *opaque) {
    IfxMmicif *p = opaque;

    for (; p->transfer_words != 0; p->transfer_words--) {
        uint32_t address = p->packet == MMICIF_PACKET_NONE ? p->fifoaddr : p->bus_address;
        bool is_window = address >= MMICIF_MMAP_BASE && address < MMICIF_MMAP_BASE + MMICIF_MMAP_SIZE;
        hwaddr window_offset = address & (MMICIF_MMAP_SIZE - 1);

        if (p->packet == MMICIF_PACKET_RX) {
            uint32_t value = is_window ? mmicif_mmap_read(p, window_offset, sizeof(uint32_t)) : UINT32_MAX;
            fifo32_push(&p->fifo, value);
            p->bus_words--;
            if (p->bus_words == 0)
                p->received_size = p->packet_size;
        } else {
            uint32_t value = fifo32_pop(&p->fifo);
            if (is_window)
                mmicif_mmap_write(p, window_offset, value, sizeof(uint32_t));
        }
        p->bus_address += sizeof(uint32_t);
    }
    mmicif_fifo_update(p, p->transfer_end_ns);
}

static void mmicif_fifo_write(IfxMmicif *p, uint32_t value) {
    if (p->packet == MMICIF_PACKET_RX) {
        DEBUG_GUEST_ERROR(&p->dbg, "TXD write during a reception: %08X\n", value);
        return;
    }
    if (fifo32_is_full(&p->fifo)) {
        ifx_srb_set_isr(&p->srb, MMICIF_RIS_TXF_OFL);
        return;
    }

    fifo32_push(&p->fifo, value);
    if (p->request_words_left != 0)
        p->request_words_left--;
    mmicif_transfer_start(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static uint32_t mmicif_fifo_read(IfxMmicif *p) {
    if (p->packet != MMICIF_PACKET_RX || fifo32_is_empty(&p->fifo)) {
        ifx_srb_set_isr(&p->srb, MMICIF_RIS_RXF_UFL);
        return 0;
    }

    uint32_t value = fifo32_pop(&p->fifo);
    if (p->request_words_left != 0)
        p->request_words_left--;
    mmicif_transfer_start(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    return value;
}

static void mmicif_request_acknowledge(IfxMmicif *p) {
    if (p->request_words_left == 0)
        p->packet_words -= p->request_words;
    p->request = 0;
    p->request_words = 0;
    p->request_words_left = 0;
    mmicif_fifo_update(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void mmicif_handle_event(void *opaque, uint32_t events, int level) {
    IfxMmicif *p = opaque;

    mmicif_update_requests(p);
    if (level == 0 && (events & p->request) != 0)
        mmicif_request_acknowledge(p);
}

static void mmicif_handle_dmac_clr(void *opaque, int _id, int level) {
    IfxMmicif *p = opaque;

    if (level != 0)
        ifx_srb_set_icr(&p->srb, ifx_srb_get_ris(&p->srb) & MMICIF_DMA_REQUESTS);
}

static void mmicif_clock_changed(void *opaque) {
    IfxMmicif *p = opaque;

    if (ifx_clc_get_hz(&p->clc) == 0) {
        ifx_clc_pause_timer(p->transfer_timer, &p->transfer_remaining_ns);
    } else if (ifx_clc_resume_timer(p->transfer_timer, &p->transfer_remaining_ns)) {
        p->transfer_end_ns = timer_expire_time_ns(p->transfer_timer);
    } else {
        mmicif_transfer_start(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
}

static uint64_t mmicif_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxMmicif *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case MMICIF_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case MMICIF_ID:
            value = p->module_id;
            break;

        case MMICIF_CONFIG:
            value = p->config;
            break;

        case MMICIF_DMAPACE:
            value = p->dmapace;
            break;

        case MMICIF_TIMEOUT:
            value = p->timeout;
            break;

        case MMICIF_FIFOCFG:
            value = p->fifocfg;
            break;

        case MMICIF_MRPSCTRL:
            value = p->next_rx_size;
            break;

        case MMICIF_RPSSTAT:
            value = p->received_size;
            break;

        case MMICIF_TPSCTRL:
            value = p->next_tx_size;
            break;

        case MMICIF_FFSSTAT:
            value = fifo32_num_used(&p->fifo);
            break;

        case MMICIF_FIFOADDR:
            value = p->fifoaddr;
            break;

        case MMICIF_BUSCON1:
            value = p->buscon1;
            break;

        case MMICIF_TIMA1:
            value = p->tima1;
            break;

        case MMICIF_TIMB1:
            value = p->timb1;
            break;

        case MMICIF_TIMC1:
            value = p->timc1;
            break;

        case MMICIF_TIMD1:
            value = p->timd1;
            break;

        case MMICIF_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case MMICIF_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case MMICIF_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case MMICIF_ICR:
        case MMICIF_ISR:
            break;

        case MMICIF_DMAE:
            value = ifx_srb_get_dmae(&p->srb);
            break;

        case MMICIF_RXD ... MMICIF_RXD + MMICIF_FIFO_PORT_SIZE - 1:
            value = mmicif_fifo_read(p);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void mmicif_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmicif *p = opaque;

    switch (haddr) {
        case MMICIF_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case MMICIF_CONFIG:
            p->config = value;
            mmicif_fifo_update(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            break;

        case MMICIF_DMAPACE:
            p->dmapace = value & MMICIF_DMAPACE_INTERVAL;
            break;

        case MMICIF_TIMEOUT:
            p->timeout = value & MMICIF_TIMEOUT_CYCLES;
            break;

        case MMICIF_FIFOCFG:
            p->fifocfg = value;
            break;

        case MMICIF_MRPSCTRL:
            p->next_rx_size = value & MMICIF_MRPSCTRL_MRPS;
            mmicif_fifo_update(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            break;

        case MMICIF_TPSCTRL:
            p->next_tx_size = value & MMICIF_TPSCTRL_TPS;
            mmicif_fifo_update(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            break;

        case MMICIF_FIFOADDR:
            p->fifoaddr = value;
            break;

        case MMICIF_BUSCON1:
            p->buscon1 = value;
            break;

        case MMICIF_TIMA1:
            p->tima1 = value;
            break;

        case MMICIF_TIMB1:
            p->timb1 = value;
            break;

        case MMICIF_TIMC1:
            p->timc1 = value;
            break;

        case MMICIF_TIMD1:
            p->timd1 = value;
            break;

        case MMICIF_IMSC:
            ifx_srb_set_imsc(&p->srb, value & MMICIF_EVENTS);
            mmicif_update_requests(p);
            break;

        case MMICIF_ICR:
            ifx_srb_set_icr(&p->srb, value & MMICIF_EVENTS);
            break;

        case MMICIF_ISR:
            ifx_srb_set_isr(&p->srb, value & MMICIF_EVENTS);
            break;

        case MMICIF_DMAE:
            ifx_srb_set_dmae(&p->srb, value & MMICIF_DMA_REQUESTS);
            mmicif_update_requests(p);
            break;

        case MMICIF_TXD0 ... MMICIF_TXD0 + MMICIF_FIFO_PORT_SIZE - 1:
            mmicif_fifo_write(p, value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps mmicif_io_ops = {
    .read = mmicif_io_read,
    .write = mmicif_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static uint64_t mmicif_mmap_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxMmicif *p = opaque;
    bool a17 = haddr & MMICIF_MMAP_A17;
    uint32_t value = memory_bus_read(p->host_bus, a17);

    switch (size) {
        case 1:
            return extract32(value, (haddr & 1) * 8, 8);
        case 2:
            return value;
        default:
            return value | ((uint32_t) memory_bus_read(p->host_bus, a17) << MMICIF_HOST_HALFWORD_BITS);
    }
}

static void mmicif_mmap_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxMmicif *p = opaque;
    bool a17 = haddr & MMICIF_MMAP_A17;

    switch (size) {
        case 1:
            memory_bus_write(p->host_bus, a17, (value & 0xFF) << ((haddr & 1) * 8));
            break;
        case 2:
            memory_bus_write(p->host_bus, a17, value);
            break;
        default:
            memory_bus_write(p->host_bus, a17, value);
            memory_bus_write(p->host_bus, a17, value >> MMICIF_HOST_HALFWORD_BITS);
            break;
    }
}

static const MemoryRegionOps mmicif_mmap_ops = {
    .read = mmicif_mmap_read,
    .write = mmicif_mmap_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void mmicif_handle_pin(void *_opaque, int _n, int _level) {
}

/* The mapped window belongs to timing set 1, whose chip select is CS1. */
static void mmicif_init_pins(IfxMmicif *p, DeviceState *dev) {
    static const char *const data_lines[MMICIF_DATA_LINES] = {
        "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "D11", "D12", "D13", "D14", "D15",
    };
    static const char *const address_lines[] = { "A17" };
    const MemoryBusPins pins = {
        .select = "CS1",
        .write_enable = "WR",
        .output_enable = "RD",
        .wait = "WAIT",
        .data_lines = data_lines,
        .data_lines_count = MMICIF_DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = ARRAY_SIZE(address_lines),
    };

    for (int i = 0; i < MMICIF_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, mmicif_handle_pin, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_out[i], data_lines[i], 1);
    }
    qdev_init_gpio_in_named(dev, mmicif_handle_pin, "WAIT", 1);
    qdev_init_gpio_out_named(dev, &p->address_out, "A17", 1);
    qdev_init_gpio_out_named(dev, &p->address_strobe_out, "ADV", 1);
    qdev_init_gpio_out_named(dev, &p->cs_out[0], "CS0", 1);
    qdev_init_gpio_out_named(dev, &p->cs_out[1], "CS1", 1);
    qdev_init_gpio_out_named(dev, &p->wr_out, "WR", 1);
    qdev_init_gpio_out_named(dev, &p->rd_out, "RD", 1);
    qdev_init_gpio_out_named(dev, &p->burst_clock_out, "CLK", 1);
    qdev_init_gpio_out_named(dev, &p->aux_out, "AUX", 1);
    p->host_bus = memory_bus_new(dev, "HOST", &pins);
}

static void mmicif_init(Object *obj) {
    IfxMmicif *p = IFX_MMICIF(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, mmicif_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &mmicif_io_ops, p, TYPE_IFX_MMICIF, MMICIF_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->mmap, obj, &mmicif_mmap_ops, p, "ifx-mmicif-mmap", MMICIF_MMAP_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmap);
    mmicif_init_pins(p, DEVICE(obj));
    for (int i = 0; i < MMICIF_IRQ_COUNT; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    /* TX and RX share one DMA request. */
    qdev_init_gpio_in_named(DEVICE(obj), mmicif_handle_dmac_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->dmac_sreq, "DMAC_TX_SREQ", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->dmac_breq, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->dmac_lsreq, "DMAC_TX_LSREQ", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->dmac_lbreq, "DMAC_TX_LBREQ", 1);
}

static void mmicif_reset(DeviceState *dev) {
    IfxMmicif *p = IFX_MMICIF(dev);
    timer_del(p->transfer_timer);
    p->transfer_remaining_ns = 0;
    p->transfer_words = 0;
    fifo32_reset(&p->fifo);
    p->packet = MMICIF_PACKET_NONE;
    p->packet_words = 0;
    p->bus_words = 0;
    p->request = 0;
    p->request_words = 0;
    p->request_words_left = 0;
    p->next_tx_size = 0;
    p->next_rx_size = 0;
    p->received_size = 0;
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    p->config = 0;
    p->dmapace = 0;
    p->timeout = 0;
    p->fifocfg = MMICIF_FIFOCFG_RESET;
    p->fifoaddr = 0;
    p->buscon1 = 0;
    p->tima1 = 0;
    p->timb1 = 0;
    p->timc1 = 0;
    p->timd1 = 0;
    ifx_srb_reset(&p->srb);
    mmicif_update_requests(p);
    qemu_irq_raise(p->address_strobe_out);
    qemu_irq_raise(p->cs_out[0]);
    qemu_irq_raise(p->cs_out[1]);
    qemu_irq_raise(p->wr_out);
    qemu_irq_raise(p->rd_out);
}

static void mmicif_realize(DeviceState *dev, Error **errp) {
    IfxMmicif *p = IFX_MMICIF(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == MMICIF_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_mmicif_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    debug_channel_attach_mr(&p->dbg, &p->mmap, MMICIF_MMAP_BASE);
    ifx_clc_guard_extra_mmio(&p->clc, &p->dbg, &p->mmap, IFX_CLC_ABORT_READ_WHEN_OFF);
    ifx_srb_init(&p->srb, NULL, 0);
    ifx_srb_set_event_handler(&p->srb, p, mmicif_handle_event);
    fifo32_create(&p->fifo, MMICIF_FIFO_WORDS);
    p->transfer_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, mmicif_transfer_complete, p);
}

static void mmicif_unrealize(DeviceState *dev) {
    IfxMmicif *p = IFX_MMICIF(dev);
    timer_free(p->transfer_timer);
    fifo32_destroy(&p->fifo);
    ifx_srb_destroy(&p->srb);
}

static const Property mmicif_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxMmicif, module_id, MMICIF_ID_BASE),
};

static void mmicif_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, mmicif_properties);
    device_class_set_legacy_reset(dc, mmicif_reset);
    dc->realize = mmicif_realize;
    dc->unrealize = mmicif_unrealize;
}

static const TypeInfo mmicif_info = {
    .name = TYPE_IFX_MMICIF,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxMmicif),
    .instance_init = mmicif_init,
    .class_init = mmicif_class_init,
};

static void mmicif_register_types(void) {
    type_register_static(&mmicif_info);
}
type_init(mmicif_register_types)
