/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"
#include "hw/char/uart-bus.h"
#include "qemu/timer.h"

#include "regs.h"
#include "hw/ifx/mod.h"
#include "qemu/fifo32.h"

#define TYPE_IFX_USART  "ifx-usart"
OBJECT_DECLARE_SIMPLE_TYPE(IfxUsart, IFX_USART)

#define USART_FIFO_SIZE         8
#define USART_AUTOBAUD_RATE 115200
#define USART_AUTOBAUD_FRAME_BITS   10
#define USART_FDV_SCALE         512
#define USART_WIRE_STOP_BIT     9
#define USART_SAMPLES_PER_BIT   16
#define USART_FIRST_EDGE_SAMPLES    1
#define USART_SYNC_FIRST_EDGE_SAMPLES   4
#define USART_TMO_ELAPSED_SAMPLES   9
#define USART_PICOSECONDS_PER_SECOND    1000000000000ULL
#define USART_ABSTAT_MASK       (USART_ABSTAT_FCSDET | USART_ABSTAT_FCCDET | USART_ABSTAT_SCSDET | \
    USART_ABSTAT_SCCDET | USART_ABSTAT_DETWAIT)
#define USART_CON_HARDWARE_MODIFIED_MASK    (USART_CON_REN | USART_CON_PE | USART_CON_FE | USART_CON_OE)

enum UsartIrq {
    USART_IRQ_TX,
    USART_IRQ_TBUF,
    USART_IRQ_RX,
    USART_IRQ_ERR,
    USART_IRQ_ABSTART,
    USART_IRQ_ABDET,
    USART_IRQ_CTS,
    USART_IRQ_TMO,
    USART_IRQ_NR
};

struct IfxUsart {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    IfxClc clc;
    IfxSrb srb;
    qemu_irq irq[USART_IRQ_NR];

    QEMUTimer *tx_timer;
    QEMUTimer *tmo_timer;
    int64_t tmo_remaining_ns;
    QEMUTimer *break_timer;
    int64_t tx_data_end_ns;
    int64_t tx_frame_end_ns;
    int64_t rx_end_ns;
    int64_t tx_stopped_ns;
    uint64_t tx_millibaud;
    bool is_tx_running;
    bool is_tx_busy;
    bool is_tx_stalled;
    bool is_tx_looped;
    bool is_rx_pending;
    bool autobaud_pending;
    bool cts_input_active;
    bool rxd_level;
    bool is_break_level;

    UARTBus uart;

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    uint16_t tx_frame;
    uint16_t rx_frame;

    Fifo32 *rx_fifo;
    Fifo32 *tx_fifo;

    uint32_t pisel;
    uint32_t con;
    uint32_t bg;
    uint32_t fdv;
    uint32_t pmw;
    uint16_t txb;
    uint32_t abcon;
    uint32_t abstat;
    uint32_t rxfcon;
    uint32_t txfcon;
    uint32_t whbcon;
    uint32_t fccon;
    uint32_t fcstat;
    uint32_t tmo;
    uint32_t dma_control;

    qemu_irq gpio_txd;
    qemu_irq gpio_rts;

    int dmac_tx_clr;
    int dmac_rx_clr;

    qemu_irq dmac_tx_breq;
    qemu_irq dmac_rx_breq;
};

static void usart_update_state(IfxUsart *p);
static void usart_tx_start(IfxUsart *p);
static void usart_update_rate(IfxUsart *p);
static void usart_start_clocked_reception(IfxUsart *p);

static uint64_t usart_get_millibaud(IfxUsart *p) {
    uint64_t frequency = ifx_clc_get_hz(&p->clc);
    uint64_t reload = (p->bg & 0x1FFF) + 1;
    uint64_t numerator = frequency;
    uint64_t denominator;

    if ((p->con & USART_CON_M) == USART_CON_M_SYNC_8BIT) {
        denominator = ((p->con & USART_CON_BRS) ? 12 : 8) * reload;
    } else if ((p->con & USART_CON_FDE)) {
        numerator = frequency * (p->fdv ? p->fdv : USART_FDV_SCALE);
        denominator = 512 * 16 * reload;
    } else {
        denominator = ((p->con & USART_CON_BRS) ? 48 : 32) * reload;
    }

    return numerator * 1000 / denominator;
}

static uint32_t usart_get_baud_rate(IfxUsart *p) {
    return usart_get_millibaud(p) / 1000;
}

static int64_t usart_samples_to_ns(uint64_t samples, uint64_t millibaud) {
    return samples * (USART_PICOSECONDS_PER_SECOND / USART_SAMPLES_PER_BIT) / millibaud;
}

static int64_t usart_baud_ticks_to_ns(IfxUsart *p, uint64_t ticks) {
    uint64_t millibaud = usart_get_millibaud(p);
    if (millibaud == 0)
        return 0;

    return MAX(1, usart_samples_to_ns(ticks * USART_SAMPLES_PER_BIT, millibaud));
}

static bool usart_is_synchronous(IfxUsart *p) {
    return (p->con & USART_CON_M) == USART_CON_M_SYNC_8BIT;
}

static uint32_t usart_stop_bits(IfxUsart *p) {
    return !usart_is_synchronous(p) && (p->con & USART_CON_STP) != 0 ? 2 : 1;
}

static uint32_t usart_frame_bits(IfxUsart *p) {
    uint32_t mode = (p->con & USART_CON_M);
    if (mode == USART_CON_M_SYNC_8BIT)
        return 8 + usart_stop_bits(p);

    uint32_t data_bits = 8;
    bool has_ninth_bit = mode == USART_CON_M_ASYNC_PARITY_8BIT ||
        mode == USART_CON_M_ASYNC_9BIT ||
        mode == USART_CON_M_ASYNC_WAKE_UP_8BIT;
    if (has_ninth_bit)
        data_bits = 9;

    return 1 + data_bits + usart_stop_bits(p);
}

static bool usart_is_rx_fifo_enabled(IfxUsart *p) {
    return (p->rxfcon & USART_RXFCON_RXFEN) != 0;
}

static bool usart_is_tx_fifo_enabled(IfxUsart *p) {
    return (p->txfcon & USART_TXFCON_TXFEN) != 0;
}

static void usart_rx_fifo_config(IfxUsart *p, uint32_t value) {
    bool old_fifo_enabled = (p->rxfcon & USART_RXFCON_RXFEN) != 0;
    bool new_fifo_enabled = (value & USART_RXFCON_RXFEN) != 0;
    if (old_fifo_enabled != new_fifo_enabled) {
        p->rx_fifo = new_fifo_enabled ? &p->rx_fifo_buffered : &p->rx_fifo_single;
        fifo32_reset(p->rx_fifo);
    }
    p->rxfcon = value;
    usart_update_state(p);
}

static void usart_tx_fifo_config(IfxUsart *p, uint32_t value) {
    bool old_fifo_enabled = (p->txfcon & USART_TXFCON_TXFEN) != 0;
    bool new_fifo_enabled = (value & USART_TXFCON_TXFEN) != 0;
    if (old_fifo_enabled != new_fifo_enabled) {
        p->tx_fifo = new_fifo_enabled ? &p->tx_fifo_buffered : &p->tx_fifo_single;
        fifo32_reset(p->tx_fifo);
    }

    bool old_transparent_mode = (p->txfcon & USART_TXFCON_TXTMEN) != 0 && old_fifo_enabled;
    bool new_transparent_mode = (value & USART_TXFCON_TXTMEN) != 0 && new_fifo_enabled;
    if (!old_transparent_mode && new_transparent_mode)
        ifx_srb_set_isr(&p->srb, USART_ISR_TB);

    p->txfcon = value;
    usart_update_state(p);
}

static bool usart_tb_irq(IfxUsart *p) {
    if (usart_is_tx_fifo_enabled(p)) {
        if ((p->txfcon & USART_TXFCON_TXTMEN))
            return !fifo32_is_full(p->tx_fifo);
        uint32_t tx_level = (p->txfcon & USART_TXFCON_TXFITL) >> USART_TXFCON_TXFITL_SHIFT;
        tx_level = MAX(1, MIN(USART_FIFO_SIZE, tx_level));
        return fifo32_num_used(p->tx_fifo) <= tx_level;
    }
    return fifo32_is_empty(p->tx_fifo);
}

static bool usart_tx_irq(IfxUsart *p) {
    if (usart_is_tx_fifo_enabled(p)) {
        if ((p->txfcon & USART_TXFCON_TXTMEN))
            return true;
        uint32_t tx_level = (p->txfcon & USART_TXFCON_TXFITL) >> USART_TXFCON_TXFITL_SHIFT;
        tx_level = MAX(1, MIN(USART_FIFO_SIZE, tx_level));
        return fifo32_num_used(p->tx_fifo) <= tx_level;
    }
    return fifo32_is_empty(p->tx_fifo);
}

static bool usart_rx_irq(IfxUsart *p) {
    if (usart_is_rx_fifo_enabled(p)) {
        if ((p->rxfcon & USART_RXFCON_RXTMEN))
            return !fifo32_is_empty(p->rx_fifo);
        uint32_t rx_level = (p->rxfcon & USART_RXFCON_RXFITL) >> USART_RXFCON_RXFITL_SHIFT;
        rx_level = MAX(1, MIN(USART_FIFO_SIZE, rx_level));
        return fifo32_num_used(p->rx_fifo) >= rx_level;
    }
    return !fifo32_is_empty(p->rx_fifo);
}

static void usart_handle_dma(IfxUsart *p) {
    bool tx_request = !p->dmac_tx_clr && (p->dma_control & USART_DMAE_TX) && fifo32_is_empty(p->tx_fifo);
    bool rx_request = !p->dmac_rx_clr && (p->dma_control & USART_DMAE_RX) && usart_rx_irq(p);

    qemu_set_irq(p->dmac_tx_breq, tx_request);
    qemu_set_irq(p->dmac_rx_breq, rx_request);
}

static void usart_tmo_timer_expire(void *opaque) {
    IfxUsart *p = opaque;
    ifx_srb_set_isr(&p->srb, USART_ISR_TMO);
}

static bool usart_rts_is_active(IfxUsart *p) {
    if ((p->fccon & USART_FCCON_RTSEN) == 0)
        return (p->fccon & USART_FCCON_RTS) != 0;
    if (!usart_is_rx_fifo_enabled(p))
        return fifo32_is_empty(p->rx_fifo);

    uint32_t trigger = (p->fccon & USART_FCCON_RTS_TRIGGER) >> USART_FCCON_RTS_TRIGGER_SHIFT;
    return fifo32_num_used(p->rx_fifo) < trigger;
}

static bool usart_cts_is_active(IfxUsart *p) {
    bool is_async = (p->con & USART_CON_M) != USART_CON_M_SYNC_8BIT;
    if (is_async && (p->con & USART_CON_LB) != 0)
        return usart_rts_is_active(p);
    return p->cts_input_active;
}

static bool usart_cts_allows_transmit(IfxUsart *p) {
    if ((p->con & USART_CON_M) == USART_CON_M_SYNC_8BIT)
        return true;
    return (p->fccon & USART_FCCON_CTSEN) == 0 || usart_cts_is_active(p);
}

static void usart_flow_control_update(IfxUsart *p) {
    bool old_cts_active = (p->fcstat & USART_FCSTAT_CTS) != 0;
    bool rts_active = usart_rts_is_active(p);
    bool cts_active = usart_cts_is_active(p);

    qemu_set_irq(p->gpio_rts, !rts_active);
    if (cts_active) {
        p->fcstat |= USART_FCSTAT_CTS;
    } else {
        p->fcstat &= ~USART_FCSTAT_CTS;
    }

    if (ifx_clc_is_enabled(&p->clc) && cts_active != old_cts_active)
        ifx_srb_set_isr(&p->srb, USART_ISR_CTS);

    if (!p->is_tx_busy && !fifo32_is_empty(p->tx_fifo))
        usart_tx_start(p);
}

static void usart_update_txd(IfxUsart *p) {
    bool is_inverted = (p->abcon & USART_ABCON_TXINV) != 0;
    qemu_set_irq(p->gpio_txd, p->is_tx_busy == is_inverted);
}

static void usart_update_state(IfxUsart *p) {
    if (usart_is_rx_fifo_enabled(p)) {
        if ((p->rxfcon & USART_RXFCON_RXFFLU)) {
            fifo32_reset(p->rx_fifo);
            p->rxfcon &= ~USART_RXFCON_RXFFLU;
        }
    }

    if (usart_is_tx_fifo_enabled(p)) {
        if ((p->txfcon & USART_TXFCON_TXFFLU)) {
            fifo32_reset(p->tx_fifo);
            p->txfcon &= ~USART_TXFCON_TXFFLU;
            ifx_srb_set_isr(&p->srb, USART_ISR_TB);
        }
    }

    if (p->whbcon) {
        if (p->whbcon & USART_WHBCON_CLRREN)
            p->con &= ~USART_CON_REN;
        if (p->whbcon & USART_WHBCON_SETREN)
            p->con |= USART_CON_REN;

        if (p->whbcon & USART_WHBCON_CLRPE)
            p->con &= ~USART_CON_PE;
        if (p->whbcon & USART_WHBCON_SETPE)
            p->con |= USART_CON_PE;

        if (p->whbcon & USART_WHBCON_CLRFE)
            p->con &= ~USART_CON_FE;
        if (p->whbcon & USART_WHBCON_SETFE)
            p->con |= USART_CON_FE;

        if (p->whbcon & USART_WHBCON_CLROE)
            p->con &= ~USART_CON_OE;
        if (p->whbcon & USART_WHBCON_SETOE)
            p->con |= USART_CON_OE;

        p->whbcon = 0;
    }

    usart_start_clocked_reception(p);
    usart_flow_control_update(p);
    uart_bus_accept_input(&p->uart);
}

static uint8_t usart_get_parity_bit(IfxUsart *p, uint8_t value) {
    bool is_odd_data = (ctpop8(value) % 2) != 0;
    bool is_odd_parity = (p->con & USART_CON_ODD) != 0;
    return is_odd_data != is_odd_parity ? 1 : 0;
}

static bool usart_is_parity_valid(IfxUsart *p, uint16_t value) {
    switch (p->con & USART_CON_M) {
        case USART_CON_M_ASYNC_PARITY_7BIT:
            return extract32(value, 7, 1) == usart_get_parity_bit(p, value & 0x7F);

        case USART_CON_M_ASYNC_PARITY_8BIT:
            return extract32(value, 8, 1) == usart_get_parity_bit(p, value & 0xFF);

        default:
            return true;
    }
}

static void usart_raise_error(IfxUsart *p, uint32_t flag) {
    p->con |= flag;
    ifx_srb_set_isr(&p->srb, USART_ISR_ERR);
}

static void usart_receive_character(IfxUsart *p, uint16_t value, bool is_framing_valid, int64_t frame_end_ns) {
    bool is_transparent = usart_is_rx_fifo_enabled(p) && (p->rxfcon & USART_RXFCON_RXTMEN) != 0;
    bool is_first_character = fifo32_is_empty(p->rx_fifo);

    if (fifo32_is_full(p->rx_fifo)) {
        fifo32_replace_last(p->rx_fifo, value);
        if ((p->con & USART_CON_OEN))
            usart_raise_error(p, USART_CON_OE);
    } else {
        fifo32_push(p->rx_fifo, value);
    }

    if (!is_framing_valid && (p->con & USART_CON_FEN))
        usart_raise_error(p, USART_CON_FE);
    if (!usart_is_parity_valid(p, value) && (p->con & USART_CON_PEN))
        usart_raise_error(p, USART_CON_PE);
    if (usart_is_synchronous(p))
        p->con &= ~USART_CON_REN;

    if (p->tmo > 0) {
        uint32_t timeout_samples = p->tmo * USART_SAMPLES_PER_BIT - USART_TMO_ELAPSED_SAMPLES;
        timer_mod_ns(p->tmo_timer, frame_end_ns + usart_samples_to_ns(timeout_samples, p->tx_millibaud));
    }

    usart_flow_control_update(p);

    bool is_requested = is_transparent ? is_first_character : usart_rx_irq(p);
    if (is_requested)
        ifx_srb_set_isr(&p->srb, USART_ISR_RX);

    usart_handle_dma(p);
}

static bool usart_is_rate_matched(uint32_t rate, uint32_t baud) {
    return rate >= baud - baud / 20 && rate <= baud + baud / 20;
}

static bool usart_get_wire_bit(uint8_t byte, uint32_t position) {
    return position >= USART_WIRE_STOP_BIT || (((uint32_t) byte << 1) & BIT(position)) != 0;
}

static void usart_receive_wire_frame(IfxUsart *p, uint8_t byte, uint32_t baud, uint32_t rate, int64_t frame_end_ns) {
    uint32_t data_bits = usart_frame_bits(p) - usart_stop_bits(p) - 1;
    uint32_t position = 0;

    while (position < USART_WIRE_STOP_BIT) {
        uint16_t value = 0;
        for (uint32_t bit = 0; bit < data_bits; bit++) {
            uint32_t sample = position + (2 * bit + 3) * (uint64_t) baud / (2 * (uint64_t) rate);
            if (usart_get_wire_bit(byte, sample))
                value |= BIT(bit);
        }

        position += (2 * data_bits + 3) * (uint64_t) baud / (2 * (uint64_t) rate);
        usart_receive_character(p, value, usart_get_wire_bit(byte, position), frame_end_ns);

        while (!usart_get_wire_bit(byte, position))
            position++;
        while (position < USART_WIRE_STOP_BIT && usart_get_wire_bit(byte, position))
            position++;
    }
}

static bool usart_autobaud_receive(IfxUsart *p, uint8_t value) {
    if (!(p->abcon & USART_ABCON_ABEN))
        return false;

    if (p->abstat & USART_ABSTAT_DETWAIT) {
        if (value == 'a') {
            p->abstat = USART_ABSTAT_FCSDET;
        } else if (value == 'A') {
            p->abstat = USART_ABSTAT_FCCDET;
        } else {
            return true;
        }
        if ((p->abcon & (USART_ABCON_ABDETEN | USART_ABCON_FCDETEN)) ==
            (USART_ABCON_ABDETEN | USART_ABCON_FCDETEN)) {
            p->autobaud_pending = true;
            ifx_srb_set_isr(&p->srb, USART_ISR_ABDET);
        }
        return true;
    }

    bool lowercase = (p->abstat & USART_ABSTAT_FCSDET) != 0;
    if ((lowercase && value != 't') || (!lowercase && value != 'T'))
        return true;

    uint64_t divider_frequency = ifx_clc_get_hz(&p->clc) * (p->fdv ? p->fdv : USART_FDV_SCALE) / USART_FDV_SCALE;
    uint64_t baud_divider = 16 * USART_AUTOBAUD_RATE;
    uint64_t reload = (divider_frequency + baud_divider / 2) / baud_divider;
    p->abstat = lowercase ? USART_ABSTAT_SCSDET : USART_ABSTAT_SCCDET;
    p->bg = MAX(1, reload) - 1;
    p->con = (p->con & ~(USART_CON_M | USART_CON_ODD)) | USART_CON_M_ASYNC_8BIT;
    if (p->abcon & USART_ABCON_AUREN)
        p->con |= USART_CON_REN;

    p->abcon &= ~USART_ABCON_ABEN;
    usart_update_rate(p);
    if (p->abcon & USART_ABCON_ABDETEN) {
        p->autobaud_pending = true;
        ifx_srb_set_isr(&p->srb, USART_ISR_ABDET);
    }

    return true;
}

static void usart_rx_start(DeviceState *dev, uint8_t _byte, int64_t _frame_end_ns) {
    IfxUsart *p = IFX_USART(dev);
    uint32_t required = USART_ABCON_ABEN | USART_ABCON_ABDETEN | USART_ABCON_ABSTEN;
    if ((p->abcon & required) != required || !(p->abstat & USART_ABSTAT_DETWAIT))
        return;
    if ((p->con & USART_CON_LB) || !(p->con & USART_CON_CON_R) || !ifx_clc_get_hz(&p->clc))
        return;

    ifx_srb_set_isr(&p->srb, USART_ISR_ABSTART);
}

static void usart_uart_receive(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    IfxUsart *p = IFX_USART(dev);
    if ((p->con & USART_CON_LB) || !(p->con & USART_CON_CON_R) || (p->abcon & USART_ABCON_RXINV))
        return;

    uint32_t rate = usart_get_baud_rate(p);
    if (!rate)
        return;

    if (baud == UART_BAUD_AUTO)
        baud = rate;

    if (usart_autobaud_receive(p, byte))
        return;
    if ((p->con & USART_CON_REN) && !usart_is_synchronous(p)) {
        uint32_t sampling_rate = usart_is_rate_matched(rate, baud) ? baud : rate;
        usart_receive_wire_frame(p, byte, baud, sampling_rate, frame_end_ns);
    }
}

static int64_t usart_rx_frame_ns(DeviceState *dev) {
    IfxUsart *p = IFX_USART(dev);
    if (!ifx_clc_get_hz(&p->clc) || p->autobaud_pending)
        return 0;
    if (p->abcon & USART_ABCON_ABEN)
        return muldiv64(USART_AUTOBAUD_FRAME_BITS, NANOSECONDS_PER_SECOND, USART_AUTOBAUD_RATE);
    if (!(p->con & USART_CON_LB) && (p->con & USART_CON_REN) && fifo32_is_full(p->rx_fifo))
        return 0;
    return usart_baud_ticks_to_ns(p, usart_frame_bits(p));
}

static void usart_start_reception(IfxUsart *p, uint16_t frame, int64_t end_ns) {
    p->rx_frame = frame;
    p->rx_end_ns = end_ns;
    p->is_rx_pending = true;
}

static int64_t usart_get_bit_edge_ns(IfxUsart *p, int64_t now) {
    if (now <= p->tx_frame_end_ns) {
        uint64_t remaining_ns = p->tx_frame_end_ns - now;
        uint64_t whole_bits = remaining_ns * p->tx_millibaud / USART_PICOSECONDS_PER_SECOND;
        return p->tx_frame_end_ns - usart_samples_to_ns(whole_bits * USART_SAMPLES_PER_BIT, p->tx_millibaud);
    }

    uint64_t idle_ns = now - p->tx_frame_end_ns;
    uint64_t idle_millibits = idle_ns / NANOSECONDS_PER_SECOND * p->tx_millibaud +
        DIV_ROUND_UP(idle_ns % NANOSECONDS_PER_SECOND * p->tx_millibaud, NANOSECONDS_PER_SECOND);
    uint64_t remaining_millibits = QEMU_ALIGN_UP(idle_millibits, 1000) - idle_millibits;
    return now + remaining_millibits * NANOSECONDS_PER_SECOND / p->tx_millibaud;
}

static bool usart_is_half_duplex_receiver(IfxUsart *p) {
    return usart_is_synchronous(p) && (p->con & USART_CON_REN) != 0 && (p->con & USART_CON_LB) == 0;
}

static void usart_load_character(IfxUsart *p, int64_t now) {
    if (!p->is_tx_running || p->is_tx_busy || fifo32_is_empty(p->tx_fifo))
        return;
    if (usart_is_half_duplex_receiver(p))
        p->is_tx_stalled = true;
    if (p->is_tx_stalled || !usart_cts_allows_transmit(p))
        return;

    uint32_t frame_samples = usart_frame_bits(p) * USART_SAMPLES_PER_BIT;
    uint32_t data_samples = frame_samples - usart_stop_bits(p) * USART_SAMPLES_PER_BIT;
    int64_t start_ns = MAX(p->tx_frame_end_ns, usart_get_bit_edge_ns(p, now));

    p->tx_frame = fifo32_pop(p->tx_fifo);
    p->tx_data_end_ns = start_ns + usart_samples_to_ns(data_samples, p->tx_millibaud);
    p->tx_frame_end_ns = start_ns + usart_samples_to_ns(frame_samples, p->tx_millibaud);
    p->is_tx_busy = true;
    p->is_tx_looped = (p->con & USART_CON_LB) != 0 && (p->con & USART_CON_REN) != 0;
    if (p->is_tx_looped && usart_is_synchronous(p)) {
        uint32_t latch_samples = data_samples - USART_SAMPLES_PER_BIT / 2;
        usart_start_reception(p, p->tx_frame, start_ns + usart_samples_to_ns(latch_samples, p->tx_millibaud));
    }

    if (usart_tb_irq(p))
        ifx_srb_set_isr(&p->srb, USART_ISR_TB);
}

static uint16_t usart_get_frame_data(IfxUsart *p, uint16_t value) {
    uint32_t mode = (p->con & USART_CON_M);
    if (mode == USART_CON_M_ASYNC_PARITY_7BIT) {
        value &= 0x7F;
        value |= (usart_get_parity_bit(p, value) << 7);
    } else if (mode == USART_CON_M_ASYNC_PARITY_8BIT) {
        value &= 0xFF;
        value |= (usart_get_parity_bit(p, value) << 8);
    } else if (mode == USART_CON_M_ASYNC_9BIT || mode == USART_CON_M_ASYNC_WAKE_UP_8BIT) {
        value &= 0x1FF;
    } else {
        value &= 0xFF;
    }

    return value;
}

static void usart_finish_reception(IfxUsart *p) {
    p->is_rx_pending = false;

    uint16_t value = usart_get_frame_data(p, p->rx_frame);
    bool is_wake_up_mode = (p->con & USART_CON_M) == USART_CON_M_ASYNC_WAKE_UP_8BIT;
    if (!is_wake_up_mode || (value & BIT(8)))
        usart_receive_character(p, value, true, p->rx_end_ns);
}

static bool usart_is_pulse_suppressed(IfxUsart *p) {
    bool is_irda = (p->con & USART_CON_M) == USART_CON_M_ASYNC_IRDA_8BIT;
    return is_irda && (p->pmw & USART_PMW_IRPW) != 0 && (p->pmw & USART_PMW_PW_VALUE) == 0;
}

static void usart_finish_character(IfxUsart *p) {
    int64_t data_end_ns = p->tx_data_end_ns;

    if (!usart_is_synchronous(p) && !usart_is_pulse_suppressed(p)) {
        if ((p->con & USART_CON_LB) == 0) {
            uint8_t byte = usart_get_frame_data(p, p->tx_frame);
            uint32_t baud = MAX(1, p->tx_millibaud / 1000);
            uart_bus_send(&p->uart, byte, baud, p->tx_frame_end_ns);
        } else if (p->is_tx_looped) {
            uint32_t samples = usart_stop_bits(p) * USART_SAMPLES_PER_BIT - USART_SAMPLES_PER_BIT / 2;
            usart_start_reception(p, p->tx_frame, data_end_ns + usart_samples_to_ns(samples, p->tx_millibaud));
        }
    }

    p->is_tx_busy = false;
    if (usart_tx_irq(p))
        ifx_srb_set_isr(&p->srb, USART_ISR_TX);
    usart_load_character(p, data_end_ns);
    usart_handle_dma(p);
}

static void usart_tx_advance(IfxUsart *p, int64_t now) {
    while (p->is_tx_running) {
        bool is_reception_next = p->is_rx_pending &&
            (!p->is_tx_busy || p->rx_end_ns <= p->tx_data_end_ns);

        if (is_reception_next && p->rx_end_ns <= now) {
            usart_finish_reception(p);
        } else if (p->is_tx_busy && p->tx_data_end_ns <= now) {
            usart_finish_character(p);
        } else {
            break;
        }
    }
}

static void usart_tx_schedule(IfxUsart *p) {
    usart_update_txd(p);

    if (!p->is_tx_running || (!p->is_tx_busy && !p->is_rx_pending)) {
        timer_del(p->tx_timer);
        return;
    }

    int64_t next_ns = p->is_tx_busy ? p->tx_data_end_ns : p->rx_end_ns;
    if (p->is_rx_pending)
        next_ns = MIN(next_ns, p->rx_end_ns);
    timer_mod_ns(p->tx_timer, next_ns);
}

static void usart_tx_start(IfxUsart *p) {
    usart_load_character(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    usart_handle_dma(p);
    usart_tx_schedule(p);
}

static void usart_tx_timer(void *opaque) {
    IfxUsart *p = opaque;
    usart_tx_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    usart_tx_schedule(p);
}

static void usart_start_clocked_reception(IfxUsart *p) {
    if (!p->is_tx_running || p->is_rx_pending || !usart_is_half_duplex_receiver(p))
        return;

    bool is_inverted = (p->abcon & USART_ABCON_RXINV) != 0;
    uint16_t frame = p->rxd_level != is_inverted ? 0xFF : 0x00;
    uint32_t samples = 8 * USART_SAMPLES_PER_BIT - USART_SAMPLES_PER_BIT / 2;
    int64_t start_ns = usart_get_bit_edge_ns(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    usart_start_reception(p, frame, start_ns + usart_samples_to_ns(samples, p->tx_millibaud));
    usart_tx_schedule(p);
}

static void usart_update_rate(IfxUsart *p) {
    uint64_t millibaud = (p->con & USART_CON_CON_R) ? usart_get_millibaud(p) : 0;
    if (millibaud == (p->is_tx_running ? p->tx_millibaud : 0))
        return;

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (p->is_tx_running) {
        usart_tx_advance(p, now);
        p->tx_frame_end_ns = MAX(p->tx_frame_end_ns, usart_get_bit_edge_ns(p, now));
        p->tx_stopped_ns = now;
        p->is_tx_running = false;
        ifx_clc_pause_timer(p->tmo_timer, &p->tmo_remaining_ns);
    }

    if (millibaud) {
        int64_t *deadlines[] = { &p->tx_data_end_ns, &p->tx_frame_end_ns, &p->rx_end_ns };
        for (int i = 0; i < ARRAY_SIZE(deadlines); i++) {
            uint64_t remaining_ns = MAX(0, *deadlines[i] - p->tx_stopped_ns);
            *deadlines[i] = now + remaining_ns * p->tx_millibaud / millibaud;
        }
        if (p->tmo_remaining_ns)
            p->tmo_remaining_ns = MAX(1, p->tmo_remaining_ns * p->tx_millibaud / millibaud);
        if (!p->tx_millibaud) {
            uint32_t samples = usart_is_synchronous(p) ? USART_SYNC_FIRST_EDGE_SAMPLES : USART_FIRST_EDGE_SAMPLES;
            p->tx_frame_end_ns = now + usart_samples_to_ns(samples, millibaud);
        }
        p->tx_millibaud = millibaud;
        p->is_tx_running = true;
        ifx_clc_resume_timer(p->tmo_timer, &p->tmo_remaining_ns);
    }
    usart_start_clocked_reception(p);
    usart_tx_start(p);
}

static void usart_clock_changed(void *opaque) {
    IfxUsart *p = opaque;
    usart_update_rate(p);
    uart_bus_accept_input(&p->uart);
}

static void usart_write_txb(IfxUsart *p, uint16_t value) {
    p->txb = (value & 0x1FF);
    if (!usart_is_tx_fifo_enabled(p) || fifo32_is_empty(p->tx_fifo))
        p->is_tx_stalled = false;

    if (fifo32_is_full(p->tx_fifo)) {
        fifo32_replace_last(p->tx_fifo, p->txb);
        if (usart_is_tx_fifo_enabled(p) && (p->con & USART_CON_OEN))
            usart_raise_error(p, USART_CON_OE);
        if (!p->is_tx_busy)
            usart_tx_start(p);
        return;
    }

    fifo32_push(p->tx_fifo, p->txb);

    if (p->is_tx_busy) {
        if (usart_tb_irq(p))
            ifx_srb_set_isr(&p->srb, USART_ISR_TB);
        usart_handle_dma(p);
    } else {
        usart_tx_start(p);
    }
}

static void usart_update_break(IfxUsart *p) {
    bool is_inverted = (p->abcon & USART_ABCON_RXINV) != 0;
    bool is_break_level = p->rxd_level == is_inverted;
    if (is_break_level == p->is_break_level)
        return;

    p->is_break_level = is_break_level;
    if (!is_break_level) {
        timer_del(p->break_timer);
        return;
    }

    int64_t frame_time_ns = usart_baud_ticks_to_ns(p, usart_frame_bits(p));
    timer_mod_ns(p->break_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + MAX(1, frame_time_ns));
}

static uint64_t usart_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    IfxUsart *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case USART_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case USART_PISEL:
            value = p->pisel;
            break;

        case USART_ID:
            value = 0x00004400 | p->revision;
            break;

        case USART_CON:
            value = p->con;
            break;

        case USART_BG:
            value = p->bg;
            break;

        case USART_FDV:
            value = p->fdv;
            break;

        case USART_PMW:
            value = p->pmw;
            break;

        case USART_TXB:
            value = p->txb;
            break;

        case USART_RXB:
            if (!fifo32_is_empty(p->rx_fifo)) {
                bool is_full = fifo32_is_full(p->rx_fifo);
                value = fifo32_pop(p->rx_fifo);
                usart_flow_control_update(p);
                if (is_full)
                    uart_bus_accept_input(&p->uart);
                if ((p->rxfcon & USART_RXFCON_RXTMEN) && !fifo32_is_empty(p->rx_fifo))
                    ifx_srb_set_isr(&p->srb, USART_ISR_RX);
            } else if (usart_is_rx_fifo_enabled(p) && (p->con & USART_CON_OEN)) {
                usart_raise_error(p, USART_CON_OE);
            }
            break;

        case USART_ABCON:
            value = p->abcon;
            break;

        case USART_ABSTAT:
            value = p->abstat;
            break;

        case USART_RXFCON:
            value = p->rxfcon;
            break;

        case USART_TXFCON:
            value = p->txfcon;
            break;

        case USART_FSTAT:
            if (usart_is_tx_fifo_enabled(p))
                value |= fifo32_num_used(p->tx_fifo) << USART_FSTAT_TXFFL_SHIFT;

            if (usart_is_rx_fifo_enabled(p))
                value |= fifo32_num_used(p->rx_fifo) << USART_FSTAT_RXFFL_SHIFT;
            break;

        case USART_WHBCON:
            value = p->whbcon;
            break;

        case USART_WHBABCON:
        case USART_WHBABSTAT:
            value = 0;
            break;

        case USART_FCCON:
            value = p->fccon;
            break;

        case USART_FCSTAT:
            value = p->fcstat;
            break;

        case USART_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case USART_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case USART_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case USART_ICR:
            value = 0;
            break;

        case USART_ISR:
            value = 0;
            break;

        case USART_DMAE:
            value = p->dma_control;
            break;

        case USART_TMO:
            value = p->tmo;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void usart_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    IfxUsart *p = opaque;

    switch (haddr) {
        case USART_CLC:
            ifx_clc_set(&p->clc, value);
            usart_update_state(p);
            break;

        case USART_PISEL:
            p->pisel = value & 1;
            break;

        case USART_ID:
            break;

        case USART_CON: {
            bool baudrate_generator_start = (p->con & USART_CON_CON_R) == 0 && (value & USART_CON_CON_R) != 0;
            p->con = (value & ~USART_CON_HARDWARE_MODIFIED_MASK) | (p->con & USART_CON_HARDWARE_MODIFIED_MASK);
            usart_update_rate(p);
            usart_start_clocked_reception(p);
            usart_flow_control_update(p);
            uart_bus_accept_input(&p->uart);
            if (baudrate_generator_start)
                DEBUG_LOG(&p->dbg, "baudrate=%u\n", usart_get_baud_rate(p));
            break;
        }

        case USART_BG:
            p->bg = value;
            usart_update_rate(p);
            break;

        case USART_FDV:
            p->fdv = value & 0x1FF;
            usart_update_rate(p);
            break;

        case USART_PMW:
            p->pmw = value;
            break;

        case USART_TXB:
            usart_write_txb(p, value);
            break;

        case USART_ABCON:
            p->abcon = value;
            usart_update_txd(p);
            usart_update_break(p);
            break;

        case USART_RXFCON:
            usart_rx_fifo_config(p, value);
            break;

        case USART_TXFCON:
            usart_tx_fifo_config(p, value);
            break;

        case USART_WHBCON:
            p->whbcon = value;
            usart_update_state(p);
            break;

        case USART_WHBABCON:
            if (value & USART_WHBABCON_SETABEN) {
                p->abcon |= USART_ABCON_ABEN;
                p->abstat = USART_ABSTAT_DETWAIT;
                p->autobaud_pending = false;
                if (p->abcon & USART_ABCON_AUREN)
                    p->con &= ~USART_CON_REN;
                uart_bus_accept_input(&p->uart);
            }
            if (value & USART_WHBABCON_CLRABEN)
                p->abcon &= ~USART_ABCON_ABEN;
            break;

        case USART_WHBABSTAT:
            p->abstat &= ~(value & USART_ABSTAT_MASK);
            p->abstat |= ((value >> USART_WHBABSTAT_SETFCSDET_SHIFT) & USART_ABSTAT_MASK);
            break;

        case USART_FCCON:
            p->fccon = value;
            usart_flow_control_update(p);
            break;

        case USART_IMSC:
            ifx_srb_set_imsc(&p->srb, value);
            break;

        case USART_ICR:
            ifx_srb_set_icr(&p->srb, value);
            if (value & USART_ICR_ABDET) {
                p->autobaud_pending = false;
                uart_bus_accept_input(&p->uart);
            }
            break;

        case USART_ISR:
            ifx_srb_set_isr(&p->srb, value);
            break;

        case USART_DMAE:
            p->dma_control = value;
            usart_update_state(p);
            usart_handle_dma(p);
            break;

        case USART_TMO:
            p->tmo = value & 0xFFFF;
            timer_del(p->tmo_timer);
            p->tmo_remaining_ns = 0;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = usart_io_read,
    .write          = usart_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void usart_break_timer_expire(void *opaque) {
    IfxUsart *p = opaque;
    bool is_receiving = ifx_clc_get_hz(&p->clc) != 0 && !usart_is_synchronous(p) &&
        (p->con & USART_CON_LB) == 0 && (p->con & USART_CON_CON_R) != 0 && (p->con & USART_CON_REN) != 0;
    if (!is_receiving)
        return;

    DEBUG_LOG(&p->dbg, "break received\n");
    usart_receive_character(p, 0, false, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void usart_handle_rx_input(void *opaque, int _id, int level) {
    IfxUsart *p = opaque;
    p->rxd_level = level != 0;
    usart_update_break(p);
}

static void usart_handle_cts_input(void *opaque, int _id, int level) {
    IfxUsart *p = opaque;
    p->cts_input_active = level == 0;
    usart_flow_control_update(p);
}

static void usart_handle_dmac_tx_clr(void *opaque, int _id, int level) {
    IfxUsart *p = opaque;
    p->dmac_tx_clr = level;
    usart_handle_dma(p);
}

static void usart_handle_dmac_rx_clr(void *opaque, int _id, int level) {
    IfxUsart *p = opaque;
    p->dmac_rx_clr = level;
    usart_handle_dma(p);
}

static void usart_reset(DeviceState *dev);

static void usart_handle_reset(void *opaque, int _line, int level) {
    if (level)
        usart_reset(DEVICE(opaque));
}

static void usart_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxUsart *p = IFX_USART(obj);
    qbus_init(&p->uart, sizeof(p->uart), TYPE_UART_BUS, dev, "UART");
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
        [UART_PIN_RTS] = "RTS",
        [UART_PIN_CTS] = "CTS",
    };
    pin_group_add_bus(dev, "UART", &uart_pin_protocol, uart_lines, BUS(&p->uart));
    p->rxd_level = true;
    p->uart.rx_start = usart_rx_start;
    p->uart.receive = usart_uart_receive;
    p->uart.rx_frame_ns = usart_rx_frame_ns;
    ifx_clc_init(&p->clc, dev);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-usart", USART_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    qdev_init_gpio_in_named(dev, usart_handle_dmac_tx_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_breq, "DMAC_TX_BREQ", 1);

    qdev_init_gpio_in_named(dev, usart_handle_dmac_rx_clr, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_breq, "DMAC_RX_BREQ", 1);

    qdev_init_gpio_in_named(dev, usart_handle_rx_input, "RXD", 1);
    qdev_init_gpio_in_named(dev, usart_handle_cts_input, "CTS", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_txd, "TXD", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_rts, "RTS", 1);
    qdev_init_gpio_in_named(dev, usart_handle_reset, "MODULE_RESET", 1);
}

static void usart_realize(DeviceState *dev, Error **errp) {
    IfxUsart *p = IFX_USART(dev);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_usart_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++) {
        if (!p->irq[i]) {
            error_setg(errp, "%s: IRQ %d is not connected", object_get_typename(OBJECT(dev)), i);
            return;
        }
    }

    fifo32_create(&p->tx_fifo_buffered, USART_FIFO_SIZE);
    fifo32_create(&p->rx_fifo_buffered, USART_FIFO_SIZE);

    fifo32_create(&p->tx_fifo_single, 1);
    fifo32_create(&p->rx_fifo_single, 1);

    ifx_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));

    ifx_clc_set_callback(&p->clc, usart_clock_changed, p);
    p->tx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, usart_tx_timer, p);
    p->tmo_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, usart_tmo_timer_expire, p);
    p->break_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, usart_break_timer_expire, p);
    p->tx_fifo = &p->tx_fifo_single;
    p->rx_fifo = &p->rx_fifo_single;
    usart_tx_fifo_config(p, 0);
    usart_rx_fifo_config(p, 0);
    usart_update_state(p);
}

static void usart_unrealize(DeviceState *dev) {
    IfxUsart *p = IFX_USART(dev);

    timer_free(p->tx_timer);
    timer_free(p->tmo_timer);
    timer_free(p->break_timer);
    ifx_srb_destroy(&p->srb);
    fifo32_destroy(&p->tx_fifo_single);
    fifo32_destroy(&p->rx_fifo_single);
    fifo32_destroy(&p->tx_fifo_buffered);
    fifo32_destroy(&p->rx_fifo_buffered);
}

static void usart_reset(DeviceState *dev) {
    IfxUsart *p = IFX_USART(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    timer_del(p->tx_timer);
    timer_del(p->tmo_timer);
    timer_del(p->break_timer);
    p->tmo_remaining_ns = 0;

    ifx_srb_reset(&p->srb);

    fifo32_reset(&p->tx_fifo_buffered);
    fifo32_reset(&p->rx_fifo_buffered);
    fifo32_reset(&p->tx_fifo_single);
    fifo32_reset(&p->rx_fifo_single);

    p->is_tx_running = false;
    p->is_tx_busy = false;
    p->is_tx_stalled = false;
    p->is_rx_pending = false;
    p->tx_millibaud = 0;
    p->autobaud_pending = false;

    p->pisel = 0;
    p->con = 0;
    p->bg = 0;
    p->fdv = 0;
    p->pmw = 0;
    p->txb = 0;
    p->abcon = 0;
    p->abstat = 0;
    p->rxfcon = 1 << USART_RXFCON_RXFITL_SHIFT;
    p->txfcon = 1 << USART_TXFCON_TXFITL_SHIFT;
    p->whbcon = 0;
    p->fccon = 0;
    p->fcstat = 0;
    p->tmo = 0;
    p->dma_control = 0;
    p->dmac_tx_clr = 0;
    p->dmac_rx_clr = 0;

    p->tx_fifo = &p->tx_fifo_single;
    p->rx_fifo = &p->rx_fifo_single;

    usart_update_txd(p);
    usart_update_break(p);
    usart_update_state(p);
    usart_handle_dma(p);
}

static const Property usart_properties[] = {
    DEFINE_PROP_UINT32("revision", IfxUsart, revision, 0),
};

static void usart_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, usart_properties);
    device_class_set_legacy_reset(dc, usart_reset);
    dc->realize = usart_realize;
    dc->unrealize = usart_unrealize;
}

static const TypeInfo usart_info = {
    .name           = TYPE_IFX_USART,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxUsart),
    .instance_init  = usart_init,
    .class_init     = usart_class_init,
};

static void usart_register_types(void) {
    type_register_static(&usart_info);
}
type_init(usart_register_types)
