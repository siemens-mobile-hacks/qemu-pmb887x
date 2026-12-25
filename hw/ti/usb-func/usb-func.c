/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "hw/usb/slave.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_USB_FUNC "ti-usb-func"
OBJECT_DECLARE_SIMPLE_TYPE(TiUsbFunc, TI_USB_FUNC)

/* SPRU677 section 11: EP0 and up to 15 endpoints in each direction. */
#define USB_FUNC_ENDPOINTS 16
/* SPRU677 section 14: the endpoint FIFOs share 2048 bytes of RAM; pointers count 8-byte units. */
#define USB_FUNC_RAM_BYTES 2048
#define USB_FUNC_PTR_UNIT 8
#define USB_FUNC_SETUP_BYTES 8
/* SPRU677 Table 70: the 16-bit registers lie 4 bytes apart; the upper halfwords are reserved. */
#define USB_FUNC_RESERVED_HALF 2
/* SPRU677 section 12.9.3: the device suspends after 5 ms without bus activity. */
#define USB_FUNC_SUSPEND_NS (5 * SCALE_MS)
/* SPRU677 sections 13.1.2 and 13.2.2: a corrupted or overrun transaction gets no handshake; the host retries it. */
#define USB_FUNC_NO_HANDSHAKE USB_RET_NAK
#define USB_FUNC_GENI_FLAGS (USB_FUNC_IRQ_SRC_EP0_TX | USB_FUNC_IRQ_SRC_EP0_RX | USB_FUNC_IRQ_SRC_Setup)
#define USB_FUNC_CLEARABLE_FLAGS (USB_FUNC_IRQ_SRC_EP0_TX | USB_FUNC_IRQ_SRC_EP0_RX | USB_FUNC_IRQ_SRC_DS_Chg | \
    USB_FUNC_IRQ_SRC_EPn_TX | USB_FUNC_IRQ_SRC_EPn_RX | USB_FUNC_IRQ_SRC_SOF | USB_FUNC_IRQ_SRC_RXn_EOT | \
    USB_FUNC_IRQ_SRC_RXn_Cnt | USB_FUNC_IRQ_SRC_TXn_Done)
/* SPRU677 section 13.5.2: GET_STATUS returns two bytes. */
#define USB_FUNC_STATUS_BYTES 2
#define USB_FUNC_STATUS_SELF_POWERED BIT(0)
#define USB_FUNC_STATUS_REMOTE_WAKEUP BIT(1)
#define USB_FUNC_STATUS_HALT BIT(0)
#define USB_FUNC_ENDPOINT_NUMBER 0x0F
/* SPRU677 sections 12.15-12.19: three DMA channels per direction, one endpoint nibble each in RXDMA_CFG/TXDMA_CFG. */
#define USB_FUNC_DMA_CHANNELS 3
#define USB_FUNC_DMA_CFG_BITS 4
#define USB_FUNC_NO_CHANNEL (-1)
/* SPRU677 section 12.18.3: TXn_TSC = 0 counts 1024 buffers when TXn_EOT is clear. */
#define USB_FUNC_TX_BUFFERS_MAX 1024
/* The DMA_IRQ_EN bits of channel n sit 4n bits above those of channel 0. */
#define USB_FUNC_DMA_IRQ_EN_BITS 4
#define USB_FUNC_RX_DMA_FLAGS (USB_FUNC_IRQ_SRC_RXn_Cnt | USB_FUNC_IRQ_SRC_RXn_EOT)

typedef struct TiUsbFuncEndpoint TiUsbFuncEndpoint;
typedef struct TiUsbFuncTxDma TiUsbFuncTxDma;
typedef struct TiUsbFuncRxDma TiUsbFuncRxDma;

/* SPRU677 section 13.5: the stage of the control transfer on EP0 and whether the core decodes it. */
typedef enum TiUsbFuncControl {
    USB_FUNC_CONTROL_IDLE,
    USB_FUNC_CONTROL_READ,
    USB_FUNC_CONTROL_WRITE,
    USB_FUNC_CONTROL_AUTO_READ,
    USB_FUNC_CONTROL_AUTO_WRITE,
} TiUsbFuncControl;

struct TiUsbFuncEndpoint {
    uint16_t count;
    uint16_t pos;
    bool is_fifo_enabled;
    bool is_halted;
    bool data1;
    bool is_irq_queued;
    uint16_t status;
};

/* SPRU677 section 17.5: a transmit channel counts the bytes or buffers left to write and ends with TXn_Done. */
struct TiUsbFuncTxDma {
    bool is_active;
    bool is_bytes;
    uint16_t left;
    bool is_zlp_pending;
    bool is_done_pending;
};

/* SPRU677 section 17.2: a receive channel counts transactions and reports RXn_Cnt and RXn_EOT once the FIFO is read. */
struct TiUsbFuncRxDma {
    uint8_t tc_left;
    bool is_eot;
    bool is_odd;
    uint16_t done_flags;
    uint16_t irq_flags;
};

struct TiUsbFunc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq irq_geni;
    qemu_irq irq_iso;
    qemu_irq irq_noniso;
    qemu_irq puen;
    qemu_irq dpll_req;
    qemu_irq dp;
    qemu_irq dm;
    qemu_irq dma_tx[USB_FUNC_DMA_CHANNELS];
    qemu_irq dma_rx[USB_FUNC_DMA_CHANNELS];
    USBSlaveBus *bus;
    QEMUTimer suspend_timer;

    bool is_held_in_reset;
    bool is_vbus;
    bool is_usb_reset;
    bool is_sof_seen;

    uint8_t revision;
    uint16_t ep_num;
    uint16_t syscon1;
    uint16_t devstat;
    uint16_t devstat_shown;
    uint16_t sof;
    uint16_t irq_en;
    uint16_t dma_irq_en;
    uint16_t irq_src;
    uint16_t epn_stat;
    uint16_t dman_stat;
    uint16_t rxdma_cfg;
    uint16_t txdma_cfg;
    uint16_t txdma[USB_FUNC_DMA_CHANNELS];
    uint16_t rxdma[USB_FUNC_DMA_CHANNELS];
    uint16_t ep0;
    uint16_t ep_rx[USB_FUNC_ENDPOINTS - 1];
    uint16_t ep_tx[USB_FUNC_ENDPOINTS - 1];

    uint8_t address;
    uint8_t setup[USB_FUNC_SETUP_BYTES];
    uint8_t setup_pos;
    TiUsbFuncControl control;
    USBSlaveSetup request;
    uint16_t control_bytes;
    bool is_control_stalled;
    TiUsbFuncEndpoint rx[USB_FUNC_ENDPOINTS];
    TiUsbFuncEndpoint tx[USB_FUNC_ENDPOINTS];
    TiUsbFuncTxDma tx_dma[USB_FUNC_DMA_CHANNELS];
    TiUsbFuncRxDma rx_dma[USB_FUNC_DMA_CHANNELS];
    int tx_request;
    int rx_request;
    int tx_signaled;
    int rx_signaled;
    uint8_t ram[USB_FUNC_RAM_BYTES];
};

static bool usb_func_is_ep_in(TiUsbFunc *p) {
    return p->ep_num & USB_FUNC_EP_NUM_EP_Dir;
}

static uint32_t usb_func_selected_number(TiUsbFunc *p) {
    return (p->ep_num & USB_FUNC_EP_NUM_EP_Num) >> USB_FUNC_EP_NUM_EP_Num_SHIFT;
}

static TiUsbFuncEndpoint *usb_func_selected_endpoint(TiUsbFunc *p) {
    uint32_t n = usb_func_selected_number(p);

    return usb_func_is_ep_in(p) ? &p->tx[n] : &p->rx[n];
}

static uint16_t usb_func_get_config(TiUsbFunc *p, uint32_t n, bool is_in) {
    if (n == 0)
        return p->ep0;
    return is_in ? p->ep_tx[n - 1] : p->ep_rx[n - 1];
}

/* SPRU677 Tables 90-93: EP0 and the endpoints share the pointer and size field layout. */
static uint32_t usb_func_fifo_size(TiUsbFunc *p, uint32_t n, bool is_in) {
    uint16_t config = usb_func_get_config(p, n, is_in);

    return 8 << ((config & USB_FUNC_EP0_EP0_Size) >> USB_FUNC_EP0_EP0_Size_SHIFT);
}

static uint8_t *usb_func_fifo_byte(TiUsbFunc *p, uint32_t n, bool is_in, uint32_t index) {
    uint16_t config = usb_func_get_config(p, n, is_in);
    uint32_t base = (config & USB_FUNC_EP0_EP0_ptr) * USB_FUNC_PTR_UNIT;

    return &p->ram[(base + index) % USB_FUNC_RAM_BYTES];
}

static void usb_func_clear_fifo(TiUsbFuncEndpoint *e) {
    e->count = 0;
    e->pos = 0;
}

static uint32_t usb_func_dma_endpoint(uint16_t dma_cfg, int c) {
    return extract32(dma_cfg, c * USB_FUNC_DMA_CFG_BITS, USB_FUNC_DMA_CFG_BITS);
}

/* SPRU677 sections 12.15 and 12.16: the DMA channel that RXDMA_CFG or TXDMA_CFG assigns to endpoint @n. */
static int usb_func_dma_channel(TiUsbFunc *p, uint32_t n, bool is_in) {
    uint16_t dma_cfg = is_in ? p->txdma_cfg : p->rxdma_cfg;

    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        if (n && usb_func_dma_endpoint(dma_cfg, c) == n)
            return c;
    }
    return USB_FUNC_NO_CHANNEL;
}

static bool usb_func_is_dma_irq_enabled(TiUsbFunc *p, int c, uint16_t channel0_enable) {
    return c != USB_FUNC_NO_CHANNEL && (p->dma_irq_en & (channel0_enable << (c * USB_FUNC_DMA_IRQ_EN_BITS)));
}

static void usb_func_update_irq(TiUsbFunc *p) {
    uint16_t pending = p->irq_src;
    bool is_dma = ((pending & USB_FUNC_IRQ_SRC_TXn_Done) &&
            usb_func_is_dma_irq_enabled(p, p->tx_signaled, USB_FUNC_DMA_IRQ_EN_TX0_Done_IE)) ||
        ((pending & USB_FUNC_IRQ_SRC_RXn_Cnt) &&
            usb_func_is_dma_irq_enabled(p, p->rx_signaled, USB_FUNC_DMA_IRQ_EN_RX0_Cnt_IE)) ||
        ((pending & USB_FUNC_IRQ_SRC_RXn_EOT) &&
            usb_func_is_dma_irq_enabled(p, p->rx_signaled, USB_FUNC_DMA_IRQ_EN_RX0_EOT_IE));
    bool is_geni = ((pending & USB_FUNC_GENI_FLAGS) && (p->irq_en & USB_FUNC_IRQ_EN_EP0_IE)) ||
        ((pending & USB_FUNC_IRQ_SRC_DS_Chg) && (p->irq_en & USB_FUNC_IRQ_EN_DS_Chg_IE)) || is_dma;
    bool is_noniso = ((pending & USB_FUNC_IRQ_SRC_EPn_TX) && (p->irq_en & USB_FUNC_IRQ_EN_EPn_TX_IE)) ||
        ((pending & USB_FUNC_IRQ_SRC_EPn_RX) && (p->irq_en & USB_FUNC_IRQ_EN_EPn_RX_IE));
    bool is_iso = (pending & USB_FUNC_IRQ_SRC_SOF) && (p->irq_en & USB_FUNC_IRQ_EN_SOF_IE);

    qemu_set_irq(p->irq_geni, is_geni);
    qemu_set_irq(p->irq_noniso, is_noniso);
    qemu_set_irq(p->irq_iso, is_iso);
}

/*
 * SPRU677 section 12.13: EPN_STAT names the endpoint of a pending EPn interrupt; an interrupt of another endpoint
 * in the same direction waits until the local host clears the flag.
 */
static void usb_func_signal_endpoints(TiUsbFunc *p, bool is_in) {
    uint16_t flag = is_in ? USB_FUNC_IRQ_SRC_EPn_TX : USB_FUNC_IRQ_SRC_EPn_RX;
    uint16_t src_mask = is_in ? USB_FUNC_EPN_STAT_EPn_TX_IT_src : USB_FUNC_EPN_STAT_EPn_RX_IT_src;
    int src_shift = is_in ? USB_FUNC_EPN_STAT_EPn_TX_IT_src_SHIFT : USB_FUNC_EPN_STAT_EPn_RX_IT_src_SHIFT;
    TiUsbFuncEndpoint *endpoints = is_in ? p->tx : p->rx;

    if (p->irq_src & flag)
        return;
    p->epn_stat &= ~src_mask;
    for (uint32_t n = 1; n < USB_FUNC_ENDPOINTS; n++) {
        if (endpoints[n].is_irq_queued) {
            endpoints[n].is_irq_queued = false;
            p->epn_stat |= n << src_shift;
            p->irq_src |= flag;
            break;
        }
    }
}

/*
 * SPRU677 section 12.5: a transaction updates STAT_FLG and interrupts only if no status of the endpoint is pending;
 * the status stays until the local host deselects the endpoint. Section 17.2: an endpoint of a DMA channel reports
 * no ACK or NAK.
 */
static void usb_func_report(TiUsbFunc *p, uint32_t n, bool is_in, uint16_t status) {
    TiUsbFuncEndpoint *e = is_in ? &p->tx[n] : &p->rx[n];
    bool is_dma_endpoint = usb_func_dma_channel(p, n, is_in) != USB_FUNC_NO_CHANNEL;
    bool is_dma_handshake = is_dma_endpoint && status != USB_FUNC_STAT_FLG_STALL;

    if (e->status || is_dma_handshake)
        return;
    e->status = status;
    if (n == 0) {
        p->irq_src |= is_in ? USB_FUNC_IRQ_SRC_EP0_TX : USB_FUNC_IRQ_SRC_EP0_RX;
    } else {
        e->is_irq_queued = true;
        usb_func_signal_endpoints(p, is_in);
    }
    usb_func_update_irq(p);
}

static void usb_func_report_nak(TiUsbFunc *p, uint32_t n, bool is_in) {
    if (p->syscon1 & USB_FUNC_SYSCON1_Nak_En)
        usb_func_report(p, n, is_in, USB_FUNC_STAT_FLG_NAK);
}

/* SPRU677 section 12.14: DMAN_STAT names the endpoint of one DMA interrupt per direction at a time. */
static void usb_func_signal_tx_dma(TiUsbFunc *p) {
    if (p->irq_src & USB_FUNC_IRQ_SRC_TXn_Done)
        return;
    p->dman_stat &= ~USB_FUNC_DMAN_STAT_DMAn_TX_IT_src;
    p->tx_signaled = USB_FUNC_NO_CHANNEL;
    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        if (p->tx_dma[c].is_done_pending) {
            p->tx_dma[c].is_done_pending = false;
            p->dman_stat |= usb_func_dma_endpoint(p->txdma_cfg, c) << USB_FUNC_DMAN_STAT_DMAn_TX_IT_src_SHIFT;
            p->irq_src |= USB_FUNC_IRQ_SRC_TXn_Done;
            p->tx_signaled = c;
            break;
        }
    }
}

/* SPRU677 sections 12.14.1 and 12.14.2: DMAn_RX_SB tells an odd byte count in the transaction of an EOT. */
static void usb_func_signal_rx_dma(TiUsbFunc *p) {
    if (p->irq_src & USB_FUNC_RX_DMA_FLAGS)
        return;
    p->dman_stat &= ~(USB_FUNC_DMAN_STAT_DMAn_RX_IT_src | USB_FUNC_DMAN_STAT_DMAn_RX_SB);
    p->rx_signaled = USB_FUNC_NO_CHANNEL;
    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        TiUsbFuncRxDma *r = &p->rx_dma[c];
        if (r->irq_flags) {
            p->dman_stat |= usb_func_dma_endpoint(p->rxdma_cfg, c) << USB_FUNC_DMAN_STAT_DMAn_RX_IT_src_SHIFT;
            if ((r->irq_flags & USB_FUNC_IRQ_SRC_RXn_EOT) && r->is_odd)
                p->dman_stat |= USB_FUNC_DMAN_STAT_DMAn_RX_SB;
            p->irq_src |= r->irq_flags;
            r->irq_flags = 0;
            p->rx_signaled = c;
            break;
        }
    }
}

/*
 * SPRU677 sections 17.5 and 17.7: a transmit channel requests a frame of data while its endpoint buffer is empty and
 * data is left; one transmit request is active at a time.
 */
static void usb_func_request_tx_dma(TiUsbFunc *p) {
    if (p->tx_request != USB_FUNC_NO_CHANNEL)
        return;
    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        TiUsbFuncTxDma *t = &p->tx_dma[c];
        uint32_t n = usb_func_dma_endpoint(p->txdma_cfg, c);
        if (!t->is_active || !n || !t->left || p->tx[n].count || p->tx[n].is_fifo_enabled)
            continue;
        p->tx_request = c;
        qemu_irq_pulse(p->dma_tx[c]);
        return;
    }
}

/*
 * SPRU677 sections 12.12.1 and 12.18.1: after an IN transaction the channel writes on, sends the zero-length packet
 * that ends a byte count of whole buffers, or reports TXn_Done.
 */
static void usb_func_continue_tx_dma(TiUsbFunc *p, int c) {
    TiUsbFuncTxDma *t = &p->tx_dma[c];

    if (t->left) {
        usb_func_request_tx_dma(p);
        return;
    }
    if (t->is_zlp_pending) {
        t->is_zlp_pending = false;
        p->tx[usb_func_dma_endpoint(p->txdma_cfg, c)].is_fifo_enabled = true;
        return;
    }
    t->is_active = false;
    t->is_done_pending = true;
    usb_func_signal_tx_dma(p);
    usb_func_update_irq(p);
}

/* SPRU677 sections 12.18.1-12.18.3: TXn_Start starts a transfer of TXn_TSC bytes or buffers. */
static void usb_func_start_tx_dma(TiUsbFunc *p, int c) {
    TiUsbFuncTxDma *t = &p->tx_dma[c];

    t->is_bytes = p->txdma[c] & USB_FUNC_TXDMA_TXn_EOT;
    t->left = p->txdma[c] & USB_FUNC_TXDMA_TXn_TSC;
    if (!t->is_bytes && !t->left)
        t->left = USB_FUNC_TX_BUFFERS_MAX;
    t->is_zlp_pending = t->is_bytes;
    t->is_active = true;
    if (usb_func_dma_endpoint(p->txdma_cfg, c))
        usb_func_continue_tx_dma(p, c);
}

/* SPRU677 section 17.5: the request ends when the buffer is full or no byte is left; the buffer then goes out. */
static void usb_func_write_dma_byte(TiUsbFunc *p, uint8_t value) {
    int c = p->tx_request;

    if (c == USB_FUNC_NO_CHANNEL)
        return;
    TiUsbFuncTxDma *t = &p->tx_dma[c];
    uint32_t n = usb_func_dma_endpoint(p->txdma_cfg, c);
    TiUsbFuncEndpoint *e = &p->tx[n];
    *usb_func_fifo_byte(p, n, true, e->count++) = value;
    if (t->is_bytes)
        t->left--;

    bool is_full = e->count == usb_func_fifo_size(p, n, true);
    bool is_last_byte = t->is_bytes && !t->left;
    if (!is_full && !is_last_byte)
        return;
    if (!t->is_bytes)
        t->left--;
    if (is_last_byte)
        t->is_zlp_pending = is_full;
    e->is_fifo_enabled = true;
    p->tx_request = USB_FUNC_NO_CHANNEL;
    usb_func_request_tx_dma(p);
}

/* SPRU677 sections 17.2 and 17.7: a receive channel requests each element of its FIFO; one request at a time. */
static void usb_func_request_rx_dma(TiUsbFunc *p) {
    if (p->rx_request != USB_FUNC_NO_CHANNEL)
        return;
    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        uint32_t n = usb_func_dma_endpoint(p->rxdma_cfg, c);
        if (n && p->rx[n].count > p->rx[n].pos) {
            p->rx_request = c;
            qemu_irq_pulse(p->dma_rx[c]);
            return;
        }
    }
}

/*
 * SPRU677 sections 12.12.2 and 12.12.3: RXn_Cnt and RXn_EOT follow the read of the FIFO. Without an EOT the core
 * enables the FIFO for the next packet; after one the local host does.
 */
static void usb_func_finish_rx_dma(TiUsbFunc *p, int c) {
    TiUsbFuncRxDma *r = &p->rx_dma[c];

    r->irq_flags |= r->done_flags;
    r->done_flags = 0;
    if (!r->is_eot)
        p->rx[usb_func_dma_endpoint(p->rxdma_cfg, c)].is_fifo_enabled = true;
    usb_func_signal_rx_dma(p);
    usb_func_update_irq(p);
}

/*
 * SPRU677 sections 12.19 and 17.2, Figure 68: a transaction with RXn_TC at 0 counts and reloads it; a short packet,
 * or the count with RXn_Stop, ends the transfer.
 */
static void usb_func_receive_dma(TiUsbFunc *p, int c, uint32_t length, uint32_t size) {
    TiUsbFuncRxDma *r = &p->rx_dma[c];
    bool is_count = r->tc_left == 0;

    r->tc_left = is_count ? (p->rxdma[c] & USB_FUNC_RXDMA_RXn_TC) : r->tc_left - 1;
    r->is_eot = length < size || (is_count && (p->rxdma[c] & USB_FUNC_RXDMA_RXn_Stop));
    r->is_odd = length & 1;
    r->done_flags = (is_count ? USB_FUNC_IRQ_SRC_RXn_Cnt : 0) | (r->is_eot ? USB_FUNC_IRQ_SRC_RXn_EOT : 0);
    if (length) {
        usb_func_request_rx_dma(p);
    } else {
        usb_func_finish_rx_dma(p, c);
    }
}

/* SPRU677 section 12.17: DATA_DMA reads the FIFO of the endpoint whose receive request is active. */
static uint8_t usb_func_read_dma_byte(TiUsbFunc *p) {
    int c = p->rx_request;

    if (c == USB_FUNC_NO_CHANNEL)
        return 0;
    uint32_t n = usb_func_dma_endpoint(p->rxdma_cfg, c);
    TiUsbFuncEndpoint *e = &p->rx[n];
    uint8_t value = *usb_func_fifo_byte(p, n, false, e->pos++);
    if (e->pos < e->count)
        return value;
    usb_func_clear_fifo(e);
    p->rx_request = USB_FUNC_NO_CHANNEL;
    usb_func_finish_rx_dma(p, c);
    return value;
}

/* Clearing the endpoint of a channel in RXDMA_CFG or TXDMA_CFG stops it at once, with its request. */
static void usb_func_deselect_dma(TiUsbFunc *p) {
    for (int c = 0; c < USB_FUNC_DMA_CHANNELS; c++) {
        if (!usb_func_dma_endpoint(p->txdma_cfg, c)) {
            p->tx_dma[c].is_active = false;
            if (p->tx_request == c)
                p->tx_request = USB_FUNC_NO_CHANNEL;
        }
        if (!usb_func_dma_endpoint(p->rxdma_cfg, c) && p->rx_request == c)
            p->rx_request = USB_FUNC_NO_CHANNEL;
    }
    usb_func_request_tx_dma(p);
    usb_func_request_rx_dma(p);
}

/* After each element the active receive request repeats while data is left, then another channel may request. */
static void usb_func_continue_rx_dma(TiUsbFunc *p) {
    int c = p->rx_request;

    if (c != USB_FUNC_NO_CHANNEL) {
        qemu_irq_pulse(p->dma_rx[c]);
        return;
    }
    usb_func_request_rx_dma(p);
}

/*
 * SPRU677 section 12.9: DEVSTAT is double buffered; with DS_Chg_IE set, a change becomes visible only once the
 * local host clears the pending DS_Chg.
 */
static void usb_func_set_devstat(TiUsbFunc *p, uint16_t devstat) {
    bool is_change_hidden = (p->irq_en & USB_FUNC_IRQ_EN_DS_Chg_IE) && (p->irq_src & USB_FUNC_IRQ_SRC_DS_Chg);

    if (devstat == p->devstat)
        return;
    p->devstat = devstat;
    if (!is_change_hidden)
        p->devstat_shown = devstat;
    p->irq_src |= USB_FUNC_IRQ_SRC_DS_Chg;
    usb_func_update_irq(p);
}

/* SPRU677 sections 11.3 and 12.7.4-12.7.5: the core needs the 48-MHz clock unless Pullup_En or suspend stops it. */
static void usb_func_update_dpll_request(TiUsbFunc *p) {
    bool is_suspended_off = (p->devstat & USB_FUNC_DEVSTAT_SUS) && !(p->syscon1 & USB_FUNC_SYSCON1_SOFF_Dis);
    bool is_requested = !p->is_held_in_reset && (p->syscon1 & USB_FUNC_SYSCON1_Pullup_En) && !is_suspended_off;

    qemu_set_irq(p->dpll_req, is_requested);
}

/* SPRU677 section 11.6: Pullup_En drives USB.PUEN, which switches the external D+ pullup. */
static void usb_func_update_pullup(TiUsbFunc *p) {
    qemu_set_irq(p->puen, (p->syscon1 & USB_FUNC_SYSCON1_Pullup_En) != 0);
    usb_func_update_dpll_request(p);
}

static void usb_func_reset_endpoints(TiUsbFunc *p) {
    for (uint32_t n = 0; n < USB_FUNC_ENDPOINTS; n++) {
        p->rx[n] = (TiUsbFuncEndpoint) { 0 };
        p->tx[n] = (TiUsbFuncEndpoint) { 0 };
    }
    p->control = USB_FUNC_CONTROL_IDLE;
    p->is_control_stalled = false;
}

/* SPRU677 sections 12.9.3 and 12.9.6-12.9.7: losing VBUS depowers the device. */
static void usb_func_update_attached(TiUsbFunc *p) {
    if (p->is_vbus) {
        usb_func_set_devstat(p, p->devstat | USB_FUNC_DEVSTAT_ATT);
        return;
    }
    timer_del(&p->suspend_timer);
    p->is_usb_reset = false;
    p->address = 0;
    usb_func_reset_endpoints(p);
    usb_func_set_devstat(p, 0);
}

/* SPRU677 section 12: the state that both a local host reset and a USB reset clear. */
static void usb_func_reset_transfers(TiUsbFunc *p) {
    p->is_sof_seen = false;
    p->ep_num = 0;
    p->sof = 0;
    p->dma_irq_en = 0;
    p->epn_stat = 0;
    p->rxdma_cfg = 0;
    p->txdma_cfg = 0;
    memset(p->txdma, 0, sizeof(p->txdma));
    memset(p->rxdma, 0, sizeof(p->rxdma));
    memset(p->tx_dma, 0, sizeof(p->tx_dma));
    memset(p->rx_dma, 0, sizeof(p->rx_dma));
    p->dman_stat = 0;
    p->tx_request = USB_FUNC_NO_CHANNEL;
    p->rx_request = USB_FUNC_NO_CHANNEL;
    p->tx_signaled = USB_FUNC_NO_CHANNEL;
    p->rx_signaled = USB_FUNC_NO_CHANNEL;
    p->address = 0;
    p->setup_pos = 0;
    usb_func_reset_endpoints(p);
}

/* SPRU677 section 12: the local host reset values; DEVSTAT.ATT follows the attachment. */
static void usb_func_reset(TiUsbFunc *p) {
    timer_del(&p->suspend_timer);
    p->is_usb_reset = false;
    usb_func_reset_transfers(p);
    p->syscon1 = 0;
    p->irq_en = 0;
    p->irq_src = 0;
    p->ep0 = 0;
    memset(p->ep_rx, 0, sizeof(p->ep_rx));
    memset(p->ep_tx, 0, sizeof(p->ep_tx));
    p->devstat = p->is_vbus ? USB_FUNC_DEVSTAT_ATT : 0;
    p->devstat_shown = p->devstat;
    usb_func_update_pullup(p);
    usb_func_update_irq(p);
}

/* The core sees the bus only with its 48-MHz clock and a locked configuration (SPRU677 sections 11.3 and 14). */
static bool usb_func_is_running(TiUsbFunc *p) {
    return !p->is_held_in_reset && clock_get_hz(p->clk) && (p->syscon1 & USB_FUNC_SYSCON1_Cfg_Lock);
}

static void usb_func_resume(TiUsbFunc *p) {
    timer_del(&p->suspend_timer);
    if (p->devstat & USB_FUNC_DEVSTAT_SUS) {
        usb_func_set_devstat(p, p->devstat & ~USB_FUNC_DEVSTAT_SUS);
        usb_func_update_dpll_request(p);
    }
}

static void usb_func_handle_suspend_timer(void *opaque) {
    TiUsbFunc *p = opaque;

    usb_func_set_devstat(p, p->devstat | USB_FUNC_DEVSTAT_SUS);
    usb_func_update_dpll_request(p);
}

static void usb_func_link_changed(void *opaque, USBSlaveLink link) {
    TiUsbFunc *p = opaque;

    if (link != USB_SLAVE_ATTACHED && (p->devstat & USB_FUNC_DEVSTAT_DEF))
        timer_mod(&p->suspend_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + USB_FUNC_SUSPEND_NS);
}

/*
 * SPRU677 sections 12.9.2 and 12: a USB reset clears the FIFOs, the address and the control registers except
 * Cfg_Lock, Self_Pwr, SOFF_Dis, DS_Chg_IE and the endpoint configuration; Pullup_En and DS_Chg read 1.
 */
static void usb_func_host_reset(void *opaque) {
    TiUsbFunc *p = opaque;
    uint16_t kept = USB_FUNC_SYSCON1_Cfg_Lock | USB_FUNC_SYSCON1_Self_Pwr | USB_FUNC_SYSCON1_SOFF_Dis;

    if (!usb_func_is_running(p))
        return;
    usb_func_resume(p);
    p->is_usb_reset = true;
    usb_func_reset_transfers(p);
    p->syscon1 = (p->syscon1 & kept) | USB_FUNC_SYSCON1_Pullup_En;
    p->irq_en &= USB_FUNC_IRQ_EN_DS_Chg_IE;
    p->irq_src &= USB_FUNC_IRQ_SRC_DS_Chg;
    usb_func_update_pullup(p);
    usb_func_set_devstat(p, USB_FUNC_DEVSTAT_ATT | USB_FUNC_DEVSTAT_DEF | USB_FUNC_DEVSTAT_USB_Reset);
    usb_func_update_irq(p);
}

/* SPRU677 sections 12.10 and 12.12.4: the frame timer locks after two valid SOFs. */
static void usb_func_host_sof(void *opaque, uint16_t frame) {
    TiUsbFunc *p = opaque;
    uint16_t lock = p->is_sof_seen ? USB_FUNC_SOF_FT_Lock : 0;

    if (!usb_func_is_running(p))
        return;
    usb_func_resume(p);
    if (p->is_usb_reset) {
        p->is_usb_reset = false;
        usb_func_set_devstat(p, p->devstat & ~USB_FUNC_DEVSTAT_USB_Reset);
    }
    p->is_sof_seen = true;
    p->sof = lock | USB_FUNC_SOF_TS_OK | (frame & USB_FUNC_SOF_TS);
    p->irq_src |= USB_FUNC_IRQ_SRC_SOF;
    usb_func_update_irq(p);
}

static void usb_func_set_address(TiUsbFunc *p, uint8_t address) {
    uint16_t devstat = p->devstat & ~USB_FUNC_DEVSTAT_ADD;

    p->address = address;
    usb_func_set_devstat(p, address ? (devstat | USB_FUNC_DEVSTAT_ADD) : devstat);
}

/* SPRU677 Table 94: the endpoint of an endpoint request, NULL if it is not part of the configuration. */
static TiUsbFuncEndpoint *usb_func_request_endpoint(TiUsbFunc *p) {
    uint16_t index = le16_to_cpu(p->request.index);
    uint32_t n = index & USB_FUNC_ENDPOINT_NUMBER;
    bool is_in = index & USB_DIR_IN;

    if (n == 0)
        return is_in ? &p->tx[0] : &p->rx[0];
    if (!(p->devstat & USB_FUNC_DEVSTAT_CFG))
        return NULL;
    if (!(usb_func_get_config(p, n, is_in) & USB_FUNC_EP_RX_EPn_RX_Valid))
        return NULL;
    return is_in ? &p->tx[n] : &p->rx[n];
}

/* SPRU677 section 13.5.1 and Table 94: SET/CLEAR_FEATURE takes effect after the setup stage. */
static bool usb_func_handle_feature(TiUsbFunc *p, bool is_set) {
    uint8_t recipient = p->request.type & USB_RECIP_MASK;

    if (recipient != USB_RECIP_DEVICE || le16_to_cpu(p->request.value) != USB_DEVICE_REMOTE_WAKEUP)
        return false;
    uint16_t devstat = p->devstat & ~USB_FUNC_DEVSTAT_R_WK_OK;
    usb_func_set_devstat(p, is_set ? (devstat | USB_FUNC_DEVSTAT_R_WK_OK) : devstat);
    return true;
}

/*
 * SPRU677 section 13.5 and Table 94: the core answers GET_STATUS of the device and of an endpoint, SET_ADDRESS and
 * SET/CLEAR_FEATURE of the device and of an interface itself; it stalls the standard requests that USB 1.1 does not
 * define. Every other request goes to the local host. Returns false for a request of the local host.
 */
static bool usb_func_handle_standard_request(TiUsbFunc *p) {
    uint8_t type = p->request.type;
    uint8_t recipient = type & USB_RECIP_MASK;
    bool is_ep0_halted = p->rx[0].is_halted || p->tx[0].is_halted;

    if ((type & USB_TYPE_MASK) != USB_TYPE_STANDARD)
        return false;
    switch (p->request.request) {
        case USB_REQ_GET_STATUS:
            if (recipient == USB_RECIP_INTERFACE)
                return false;
            p->control = USB_FUNC_CONTROL_AUTO_READ;
            if (recipient == USB_RECIP_ENDPOINT) {
                p->is_control_stalled = !usb_func_request_endpoint(p);
            } else {
                p->is_control_stalled = recipient != USB_RECIP_DEVICE;
            }
            return true;
        case USB_REQ_CLEAR_FEATURE:
        case USB_REQ_SET_FEATURE:
            if (recipient == USB_RECIP_ENDPOINT)
                return false;
            p->control = USB_FUNC_CONTROL_AUTO_WRITE;
            p->is_control_stalled = !usb_func_handle_feature(p, p->request.request == USB_REQ_SET_FEATURE);
            return true;
        case USB_REQ_SET_ADDRESS:
            p->control = USB_FUNC_CONTROL_AUTO_WRITE;
            p->is_control_stalled = is_ep0_halted || (p->devstat & USB_FUNC_DEVSTAT_CFG);
            return true;
        case USB_REQ_GET_DESCRIPTOR:
        case USB_REQ_SET_DESCRIPTOR:
        case USB_REQ_GET_CONFIGURATION:
        case USB_REQ_SET_CONFIGURATION:
        case USB_REQ_GET_INTERFACE:
        case USB_REQ_SET_INTERFACE:
        case USB_REQ_SYNCH_FRAME:
            if (!is_ep0_halted)
                return false;
            break;
        default:
            break;
    }
    p->control = USB_FUNC_CONTROL_AUTO_WRITE;
    p->is_control_stalled = true;
    return true;
}

/* SPRU677 section 13.5: a valid setup restarts the control transfer; its data stage begins with DATA1. */
static int usb_func_handle_setup(TiUsbFunc *p, USBSlavePacket *packet) {
    if (packet->endpoint || packet->length != sizeof(p->request))
        return USB_FUNC_NO_HANDSHAKE;

    memcpy(&p->request, packet->data, sizeof(p->request));
    p->control_bytes = 0;
    p->is_control_stalled = false;
    p->rx[0].data1 = true;
    p->tx[0].data1 = true;
    if (usb_func_handle_standard_request(p))
        return USB_RET_SUCCESS;

    p->control = (p->request.type & USB_DIR_IN) ? USB_FUNC_CONTROL_READ : USB_FUNC_CONTROL_WRITE;
    memcpy(p->setup, packet->data, sizeof(p->setup));
    p->setup_pos = 0;
    usb_func_clear_fifo(&p->rx[0]);
    usb_func_clear_fifo(&p->tx[0]);
    p->rx[0].is_fifo_enabled = false;
    p->tx[0].is_fifo_enabled = false;
    p->irq_src |= USB_FUNC_IRQ_SRC_Setup;
    usb_func_update_irq(p);
    return USB_RET_SUCCESS;
}

static int usb_func_stall(TiUsbFunc *p, uint32_t n, bool is_in) {
    TiUsbFuncEndpoint *e = is_in ? &p->tx[n] : &p->rx[n];

    if (e->is_fifo_enabled) {
        e->is_fifo_enabled = false;
        if (!is_in)
            usb_func_clear_fifo(e);
    }
    usb_func_report(p, n, is_in, USB_FUNC_STAT_FLG_STALL);
    return USB_RET_STALL;
}

/* SPRU677 section 13.2: FIFO_En sends the TX FIFO, an empty one as a zero-length packet. */
static int usb_func_transmit(TiUsbFunc *p, uint32_t n, USBSlavePacket *packet) {
    TiUsbFuncEndpoint *e = &p->tx[n];

    if (e->is_halted)
        return usb_func_stall(p, n, true);
    if (!e->is_fifo_enabled) {
        usb_func_report_nak(p, n, true);
        return USB_RET_NAK;
    }
    if (e->count > packet->length)
        return USB_RET_BABBLE;

    for (uint32_t i = 0; i < e->count; i++)
        packet->data[i] = *usb_func_fifo_byte(p, n, true, i);
    packet->length = e->count;
    packet->data1 = e->data1;
    e->data1 = !e->data1;
    usb_func_clear_fifo(e);
    e->is_fifo_enabled = false;
    usb_func_report(p, n, true, USB_FUNC_STAT_FLG_ACK);

    int c = usb_func_dma_channel(p, n, true);
    if (c != USB_FUNC_NO_CHANNEL && p->tx_dma[c].is_active)
        usb_func_continue_tx_dma(p, c);
    return USB_RET_SUCCESS;
}

/*
 * SPRU677 section 13.1: FIFO_En accepts one packet into the RX FIFO. A repeated data PID is acknowledged and
 * dropped; a packet that does not fit gets no handshake.
 */
static int usb_func_receive(TiUsbFunc *p, uint32_t n, USBSlavePacket *packet) {
    TiUsbFuncEndpoint *e = &p->rx[n];
    uint32_t size = usb_func_fifo_size(p, n, false);

    if (e->is_halted)
        return usb_func_stall(p, n, false);
    if (packet->data1 != e->data1)
        return USB_RET_SUCCESS;
    if (!e->is_fifo_enabled) {
        usb_func_report_nak(p, n, false);
        return USB_RET_NAK;
    }
    if (e->count + packet->length > size)
        return USB_FUNC_NO_HANDSHAKE;

    for (uint32_t i = 0; i < packet->length; i++)
        *usb_func_fifo_byte(p, n, false, e->count + i) = packet->data[i];
    e->count += packet->length;
    e->data1 = !e->data1;
    e->is_fifo_enabled = false;
    usb_func_report(p, n, false, USB_FUNC_STAT_FLG_ACK);

    int c = usb_func_dma_channel(p, n, false);
    if (c != USB_FUNC_NO_CHANNEL)
        usb_func_receive_dma(p, c, packet->length, size);
    return USB_RET_SUCCESS;
}

static void usb_func_finish_auto_write(TiUsbFunc *p) {
    if (p->request.request == USB_REQ_SET_ADDRESS)
        usb_func_set_address(p, le16_to_cpu(p->request.value));
    p->control = USB_FUNC_CONTROL_IDLE;
}

/* SPRU677 section 13.5.2: GET_STATUS reports Self_Pwr and R_WK_OK of the device or the halt of an endpoint. */
static int usb_func_send_status(TiUsbFunc *p, USBSlavePacket *packet) {
    uint16_t status;

    if ((p->request.type & USB_RECIP_MASK) == USB_RECIP_DEVICE) {
        status = (p->syscon1 & USB_FUNC_SYSCON1_Self_Pwr) ? USB_FUNC_STATUS_SELF_POWERED : 0;
        if (p->devstat & USB_FUNC_DEVSTAT_R_WK_OK)
            status |= USB_FUNC_STATUS_REMOTE_WAKEUP;
    } else {
        status = usb_func_request_endpoint(p)->is_halted ? USB_FUNC_STATUS_HALT : 0;
    }
    packet->length = MIN(MIN(le16_to_cpu(p->request.length), USB_FUNC_STATUS_BYTES), packet->length);
    stw_le_p(packet->data, status);
    packet->data1 = true;
    p->control_bytes = packet->length;
    return USB_RET_SUCCESS;
}

/* SPRU677 sections 13.5.2-13.5.4 and 13.5.6: IN transactions of EP0 for each kind of control transfer. */
static int usb_func_control_in(TiUsbFunc *p, USBSlavePacket *packet) {
    switch (p->control) {
        case USB_FUNC_CONTROL_AUTO_READ:
            if (p->is_control_stalled || p->control_bytes)
                break;
            return usb_func_send_status(p, packet);
        case USB_FUNC_CONTROL_AUTO_WRITE:
            if (p->is_control_stalled)
                break;
            packet->length = 0;
            packet->data1 = true;
            usb_func_finish_auto_write(p);
            return USB_RET_SUCCESS;
        case USB_FUNC_CONTROL_READ: {
            if (p->is_control_stalled)
                return usb_func_stall(p, 0, true);
            if (p->tx[0].is_fifo_enabled && p->control_bytes >= le16_to_cpu(p->request.length)) {
                p->is_control_stalled = true;
                return usb_func_stall(p, 0, true);
            }
            uint16_t count = p->tx[0].count;
            int ret = usb_func_transmit(p, 0, packet);
            if (ret == USB_RET_SUCCESS)
                p->control_bytes += count;
            return ret;
        }
        case USB_FUNC_CONTROL_WRITE:
            if (p->is_control_stalled)
                return usb_func_stall(p, 0, true);
            return usb_func_transmit(p, 0, packet);
        case USB_FUNC_CONTROL_IDLE:
            break;
    }
    return USB_RET_STALL;
}

static int usb_func_control_out(TiUsbFunc *p, USBSlavePacket *packet) {
    switch (p->control) {
        case USB_FUNC_CONTROL_AUTO_READ:
            if (p->is_control_stalled || !packet->data1)
                break;
            p->control = USB_FUNC_CONTROL_IDLE;
            return USB_RET_SUCCESS;
        case USB_FUNC_CONTROL_READ: {
            TiUsbFuncEndpoint *e = &p->rx[0];
            if (p->is_control_stalled || !packet->data1)
                return usb_func_stall(p, 0, false);
            if (e->is_halted)
                return usb_func_stall(p, 0, false);
            if (!e->is_fifo_enabled) {
                usb_func_report_nak(p, 0, false);
                return USB_RET_NAK;
            }
            e->is_fifo_enabled = false;
            usb_func_report(p, 0, false, USB_FUNC_STAT_FLG_ACK);
            return USB_RET_SUCCESS;
        }
        case USB_FUNC_CONTROL_WRITE: {
            TiUsbFuncEndpoint *e = &p->rx[0];
            bool is_accepting = e->is_fifo_enabled && !e->is_halted && packet->data1 == e->data1;
            if (p->is_control_stalled)
                return usb_func_stall(p, 0, false);
            if (is_accepting && p->control_bytes + packet->length > le16_to_cpu(p->request.length)) {
                p->is_control_stalled = true;
                return usb_func_stall(p, 0, false);
            }
            uint16_t count = e->count;
            int ret = usb_func_receive(p, 0, packet);
            p->control_bytes += e->count - count;
            return ret;
        }
        case USB_FUNC_CONTROL_AUTO_WRITE:
        case USB_FUNC_CONTROL_IDLE:
            break;
    }
    return USB_RET_STALL;
}

static int usb_func_host_packet(void *opaque, USBSlavePacket *packet) {
    TiUsbFunc *p = opaque;
    uint32_t n = packet->endpoint;
    bool is_in = packet->pid == USB_TOKEN_IN;

    if (!usb_func_is_running(p) || packet->address != p->address || n >= USB_FUNC_ENDPOINTS)
        return USB_FUNC_NO_HANDSHAKE;
    if (packet->pid == USB_TOKEN_SETUP)
        return usb_func_handle_setup(p, packet);
    if (n == 0)
        return is_in ? usb_func_control_in(p, packet) : usb_func_control_out(p, packet);

    /* SPRU677 sections 12.9.4 and 12.21.1: only a configured device answers its valid endpoints. */
    uint16_t config = usb_func_get_config(p, n, is_in);
    if (!(p->devstat & USB_FUNC_DEVSTAT_CFG) || !(config & USB_FUNC_EP_RX_EPn_RX_Valid))
        return USB_FUNC_NO_HANDSHAKE;
    if (config & USB_FUNC_EP_RX_EPn_RX_Iso)
        return USB_FUNC_NO_HANDSHAKE;
    return is_in ? usb_func_transmit(p, n, packet) : usb_func_receive(p, n, packet);
}

static const USBSlaveOps usb_func_ops = {
    .link_changed = usb_func_link_changed,
    .reset = usb_func_host_reset,
    .sof = usb_func_host_sof,
    .packet = usb_func_host_packet,
};

/* SPRU677 section 12.3: DATA reads the setup FIFO with Setup_Sel or the RX FIFO of the selected endpoint. */
static uint8_t usb_func_read_data_byte(TiUsbFunc *p) {
    uint32_t n = usb_func_selected_number(p);
    TiUsbFuncEndpoint *e = &p->rx[n];

    if (p->ep_num & USB_FUNC_EP_NUM_Setup_Sel)
        return p->setup_pos < sizeof(p->setup) ? p->setup[p->setup_pos++] : 0;
    if (!(p->ep_num & USB_FUNC_EP_NUM_EP_Sel) || usb_func_is_ep_in(p) || e->pos >= e->count)
        return 0;
    uint8_t value = *usb_func_fifo_byte(p, n, false, e->pos++);
    if (e->pos == e->count)
        usb_func_clear_fifo(e);
    return value;
}

static void usb_func_write_data_byte(TiUsbFunc *p, uint8_t value) {
    uint32_t n = usb_func_selected_number(p);
    TiUsbFuncEndpoint *e = &p->tx[n];

    if (!(p->ep_num & USB_FUNC_EP_NUM_EP_Sel) || !usb_func_is_ep_in(p))
        return;
    if (e->count >= usb_func_fifo_size(p, n, true))
        return;
    *usb_func_fifo_byte(p, n, true, e->count++) = value;
}

/* SPRS197D Table 3-27 and SPRU677 section 12.5.4: STAT_FLG resets to 0202h, an empty FIFO reads ISO_FIFO_Empty. */
static uint16_t usb_func_read_stat_flg(TiUsbFunc *p) {
    uint32_t n = usb_func_selected_number(p);
    bool is_in = usb_func_is_ep_in(p);
    TiUsbFuncEndpoint *e = usb_func_selected_endpoint(p);
    uint32_t level = is_in ? e->count : e->count - e->pos;
    uint16_t value = e->status;

    if (level == 0)
        value |= USB_FUNC_STAT_FLG_Non_ISO_FIFO_Empty | USB_FUNC_STAT_FLG_ISO_FIFO_Empty;
    if (level >= usb_func_fifo_size(p, n, is_in))
        value |= USB_FUNC_STAT_FLG_Non_ISO_FIFO_Full;
    if (e->is_fifo_enabled)
        value |= USB_FUNC_STAT_FLG_FIFO_En;
    if (e->is_halted)
        value |= USB_FUNC_STAT_FLG_EP_Halted;
    return value;
}

static uint16_t usb_func_read_reg(TiUsbFunc *p, hwaddr addr) {
    switch (addr) {
        case USB_FUNC_REV:
            return p->revision;
        case USB_FUNC_EP_NUM:
            return p->ep_num;
        case USB_FUNC_STAT_FLG:
            return usb_func_read_stat_flg(p);
        case USB_FUNC_RXFSTAT: {
            TiUsbFuncEndpoint *e = &p->rx[usb_func_selected_number(p)];
            return usb_func_is_ep_in(p) ? 0 : e->count - e->pos;
        }
        case USB_FUNC_SYSCON1:
            return p->syscon1;
        case USB_FUNC_DEVSTAT:
            return p->devstat_shown;
        case USB_FUNC_SOF:
            return p->sof;
        case USB_FUNC_IRQ_EN:
            return p->irq_en;
        case USB_FUNC_DMA_IRQ_EN:
            return p->dma_irq_en;
        case USB_FUNC_IRQ_SRC:
            return p->irq_src;
        case USB_FUNC_EPN_STAT:
            return p->epn_stat;
        case USB_FUNC_DMAN_STAT:
            return p->dman_stat;
        case USB_FUNC_RXDMA_CFG:
            return p->rxdma_cfg;
        case USB_FUNC_TXDMA_CFG:
            return p->txdma_cfg;
        case USB_FUNC_TXDMA0 ... USB_FUNC_TXDMA2: {
            int c = (addr - USB_FUNC_TXDMA0) / 4;
            return (p->txdma[c] & USB_FUNC_TXDMA_TXn_EOT) | (p->tx_dma[c].left & USB_FUNC_TXDMA_TXn_TSC);
        }
        case USB_FUNC_RXDMA0 ... USB_FUNC_RXDMA2: {
            int c = (addr - USB_FUNC_RXDMA0) / 4;
            return (p->rxdma[c] & USB_FUNC_RXDMA_RXn_Stop) | p->rx_dma[c].tc_left;
        }
        case USB_FUNC_EP0:
            return p->ep0;
        case USB_FUNC_EP_RX0 ... USB_FUNC_EP_RX14:
            return p->ep_rx[(addr - USB_FUNC_EP_RX0) / 4];
        case USB_FUNC_EP_TX0 ... USB_FUNC_EP_TX14:
            return p->ep_tx[(addr - USB_FUNC_EP_TX0) / 4];
        default:
            return 0;
    }
}

static uint64_t usb_func_io_read(void *opaque, hwaddr addr, unsigned size) {
    TiUsbFunc *p = opaque;
    hwaddr reg = addr & ~1;

    if (addr & USB_FUNC_RESERVED_HALF)
        return 0;
    if (reg == USB_FUNC_DATA) {
        uint16_t value = usb_func_read_data_byte(p);
        if (size == 2)
            value |= usb_func_read_data_byte(p) << 8;
        return value;
    }
    if (reg == USB_FUNC_DATA_DMA) {
        uint16_t value = usb_func_read_dma_byte(p);
        if (size == 2)
            value |= usb_func_read_dma_byte(p) << 8;
        usb_func_continue_rx_dma(p);
        return value;
    }
    return extract32(usb_func_read_reg(p, reg), (addr & 1) * 8, size * 8);
}

/* SPRU677 sections 12.5-12.6: deselecting an endpoint ends the handling of its status and interrupt. */
static void usb_func_write_ep_num(TiUsbFunc *p, uint16_t value) {
    if (p->ep_num & USB_FUNC_EP_NUM_EP_Sel) {
        bool is_same = !((p->ep_num ^ value) & (USB_FUNC_EP_NUM_EP_Num | USB_FUNC_EP_NUM_EP_Dir));
        if (!(value & USB_FUNC_EP_NUM_EP_Sel) || !is_same)
            usb_func_selected_endpoint(p)->status = 0;
    }
    if (value & USB_FUNC_EP_NUM_Setup_Sel) {
        p->irq_src &= ~USB_FUNC_IRQ_SRC_Setup;
        if (!(p->ep_num & USB_FUNC_EP_NUM_Setup_Sel))
            p->setup_pos = 0;
    }
    p->ep_num = value;
    usb_func_update_irq(p);
}

/* SPRU677 section 12.4: CTRL acts on the endpoint that EP_NUM addresses. */
static void usb_func_write_ctrl(TiUsbFunc *p, uint16_t value) {
    TiUsbFuncEndpoint *e = usb_func_selected_endpoint(p);
    bool is_control = usb_func_selected_number(p) == 0;

    if (value & USB_FUNC_CTRL_Clr_Halt)
        e->is_halted = false;
    if (value & USB_FUNC_CTRL_Set_Halt)
        e->is_halted = true;
    if (value & USB_FUNC_CTRL_Clr_EP) {
        usb_func_clear_fifo(e);
        e->is_fifo_enabled = false;
        e->status = 0;
    }
    if ((value & USB_FUNC_CTRL_Reset_EP) && !is_control) {
        usb_func_clear_fifo(e);
        e->is_halted = false;
        e->data1 = false;
        e->status = 0;
    }
    if (value & USB_FUNC_CTRL_Set_FIFO_En)
        e->is_fifo_enabled = true;
}

/* SPRU677 section 12.8: Dev_Cfg and Clr_Cfg move between the addressed and configured states. */
static void usb_func_write_syscon2(TiUsbFunc *p, uint16_t value) {
    if (value & USB_FUNC_SYSCON2_Stall_Cmd)
        p->is_control_stalled = p->control == USB_FUNC_CONTROL_READ || p->control == USB_FUNC_CONTROL_WRITE;
    if ((value & USB_FUNC_SYSCON2_Dev_Cfg) && (p->devstat & USB_FUNC_DEVSTAT_ADD))
        usb_func_set_devstat(p, p->devstat | USB_FUNC_DEVSTAT_CFG);
    if (value & USB_FUNC_SYSCON2_Clr_Cfg)
        usb_func_set_devstat(p, p->devstat & ~USB_FUNC_DEVSTAT_CFG);
}

/* SPRU677 sections 12.9 and 12.12: clearing DS_Chg shows the background DEVSTAT; clearing EPn shows the next. */
static void usb_func_write_irq_src(TiUsbFunc *p, uint16_t value) {
    p->irq_src &= ~(value & USB_FUNC_CLEARABLE_FLAGS);
    if (value & USB_FUNC_IRQ_SRC_DS_Chg)
        p->devstat_shown = p->devstat;
    if (value & USB_FUNC_IRQ_SRC_EPn_TX)
        usb_func_signal_endpoints(p, true);
    if (value & USB_FUNC_IRQ_SRC_EPn_RX)
        usb_func_signal_endpoints(p, false);
    usb_func_signal_tx_dma(p);
    usb_func_signal_rx_dma(p);
    usb_func_update_irq(p);
}

static void usb_func_write_reg(TiUsbFunc *p, hwaddr addr, uint16_t value) {
    switch (addr) {
        case USB_FUNC_EP_NUM:
            usb_func_write_ep_num(p, value);
            break;
        case USB_FUNC_CTRL:
            usb_func_write_ctrl(p, value);
            break;
        case USB_FUNC_SYSCON1:
            p->syscon1 = value;
            usb_func_update_pullup(p);
            break;
        case USB_FUNC_SYSCON2:
            usb_func_write_syscon2(p, value);
            break;
        case USB_FUNC_IRQ_EN:
            p->irq_en = value;
            if (!(value & USB_FUNC_IRQ_EN_DS_Chg_IE))
                p->devstat_shown = p->devstat;
            usb_func_update_irq(p);
            break;
        case USB_FUNC_DMA_IRQ_EN:
            p->dma_irq_en = value;
            usb_func_update_irq(p);
            break;
        case USB_FUNC_IRQ_SRC:
            usb_func_write_irq_src(p, value);
            break;
        case USB_FUNC_RXDMA_CFG:
            p->rxdma_cfg = value;
            usb_func_deselect_dma(p);
            break;
        case USB_FUNC_TXDMA_CFG:
            p->txdma_cfg = value;
            usb_func_deselect_dma(p);
            break;
        case USB_FUNC_TXDMA0 ... USB_FUNC_TXDMA2: {
            int c = (addr - USB_FUNC_TXDMA0) / 4;
            p->txdma[c] = value & ~USB_FUNC_TXDMA_TXn_Start;
            if (value & USB_FUNC_TXDMA_TXn_Start)
                usb_func_start_tx_dma(p, c);
            break;
        }
        case USB_FUNC_RXDMA0 ... USB_FUNC_RXDMA2: {
            int c = (addr - USB_FUNC_RXDMA0) / 4;
            p->rxdma[c] = value;
            p->rx_dma[c].tc_left = value & USB_FUNC_RXDMA_RXn_TC;
            break;
        }
        case USB_FUNC_EP0:
            p->ep0 = value;
            break;
        case USB_FUNC_EP_RX0 ... USB_FUNC_EP_RX14:
            p->ep_rx[(addr - USB_FUNC_EP_RX0) / 4] = value;
            break;
        case USB_FUNC_EP_TX0 ... USB_FUNC_EP_TX14:
            p->ep_tx[(addr - USB_FUNC_EP_TX0) / 4] = value;
            break;
        default:
            break;
    }
}

/*
 * SPRU677 section 12: a byte access reaches one half of a register. The set-only and clear-only registers take
 * the written byte alone; the others keep their other half.
 */
static void usb_func_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    TiUsbFunc *p = opaque;
    hwaddr reg = addr & ~1;
    int shift = (addr & 1) * 8;

    if (addr & USB_FUNC_RESERVED_HALF)
        return;
    if (reg == USB_FUNC_DATA) {
        usb_func_write_data_byte(p, value);
        if (size == 2)
            usb_func_write_data_byte(p, value >> 8);
        return;
    }
    if (reg == USB_FUNC_DATA_DMA) {
        usb_func_write_dma_byte(p, value);
        if (size == 2)
            usb_func_write_dma_byte(p, value >> 8);
        return;
    }
    if (size == 1) {
        bool is_action = reg == USB_FUNC_CTRL || reg == USB_FUNC_SYSCON2 || reg == USB_FUNC_IRQ_SRC;
        uint16_t kept = is_action ? 0 : usb_func_read_reg(p, reg);
        value = deposit32(kept, shift, 8, value);
    }
    usb_func_write_reg(p, reg, value);
}

static const MemoryRegionOps usb_func_io_ops = {
    .read = usb_func_io_read,
    .write = usb_func_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 2,
    },
};

/* SPRU678A Table 14: MPU_PER_RST resets the MPU TIPB peripherals. */
static void usb_func_handle_nreset(void *opaque, int _n, int level) {
    TiUsbFunc *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        usb_func_reset(p);
    usb_func_update_dpll_request(p);
}

static void usb_func_handle_vbus(void *opaque, int _n, int level) {
    TiUsbFunc *p = opaque;

    p->is_vbus = level;
    usb_func_update_attached(p);
}

/* The bus signals travel as USB packets; the pin lines only route the bus through the pads. */
static void usb_func_handle_pin(void *_opaque, int _n, int _level) {
}

static const char *const usb_func_lines[USB_PINS] = {
    [USB_PIN_DEVICE_DPLUS] = "DP",
    [USB_PIN_DEVICE_DMINUS] = "DM",
};

static void usb_func_init(Object *obj) {
    TiUsbFunc *p = TI_USB_FUNC(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &usb_func_io_ops, p, TYPE_TI_USB_FUNC, USB_FUNC_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_geni);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_iso);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq_noniso);
    p->clk = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, usb_func_handle_nreset, "NRESET", 1);
    qdev_init_gpio_in_named(dev, usb_func_handle_vbus, "VBUS", 1);
    qdev_init_gpio_out_named(dev, &p->dpll_req, "USB_DPLL_REQ", 1);
    qdev_init_gpio_out_named(dev, p->dma_rx, "DMA_RX", USB_FUNC_DMA_CHANNELS);
    qdev_init_gpio_out_named(dev, p->dma_tx, "DMA_TX", USB_FUNC_DMA_CHANNELS);
    qdev_init_gpio_out_named(dev, &p->puen, "PUEN", 1);
    qdev_init_gpio_out_named(dev, &p->dp, usb_func_lines[USB_PIN_DEVICE_DPLUS], 1);
    qdev_init_gpio_out_named(dev, &p->dm, usb_func_lines[USB_PIN_DEVICE_DMINUS], 1);
    qdev_init_gpio_in_named(dev, usb_func_handle_pin, usb_func_lines[USB_PIN_DEVICE_DPLUS], 1);
    qdev_init_gpio_in_named(dev, usb_func_handle_pin, usb_func_lines[USB_PIN_DEVICE_DMINUS], 1);
    p->bus = usb_slave_bus_init(dev, "USB", &usb_func_ops, p);
    timer_init_ns(&p->suspend_timer, QEMU_CLOCK_VIRTUAL, usb_func_handle_suspend_timer, p);
}

static void usb_func_realize(DeviceState *dev, Error **_errp) {
    TiUsbFunc *p = TI_USB_FUNC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_usb_func_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
    pin_group_add_bus(dev, "USB", &usb_pin_protocol, usb_func_lines, BUS(p->bus));
    usb_slave_bus_set_enabled(p->bus, true);
}

/* NRESET and VBUS are levels driven by other modules; reset keeps them. */
static void usb_func_reset_hold(Object *obj, ResetType _type) {
    usb_func_reset(TI_USB_FUNC(obj));
}

/* SPRU677 section 12.1.1: the revision is fixed by the silicon; the SoC sets it. */
static const Property usb_func_properties[] = {
    DEFINE_PROP_UINT8("revision", TiUsbFunc, revision, 0),
};

static void usb_func_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, usb_func_properties);
    dc->realize = usb_func_realize;
    RESETTABLE_CLASS(klass)->phases.hold = usb_func_reset_hold;
}

static const TypeInfo usb_func_types[] = {
    {
        .name = TYPE_TI_USB_FUNC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiUsbFunc),
        .instance_init = usb_func_init,
        .class_init = usb_func_class_init,
    },
};

DEFINE_TYPES(usb_func_types)
