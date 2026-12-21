#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"
#include "hw/char/uart-bus.h"
#include "qemu/timer.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"
#include "qemu/fifo32.h"

#define TYPE_PMB887X_USART  "pmb887x-usart"
#define PMB887X_USART(obj)  OBJECT_CHECK(pmb887x_usart_t, (obj), TYPE_PMB887X_USART)

#define USART_FIFO_SIZE         8
#define USART_AUTOBAUD_RATE 115200
#define USART_AUTOBAUD_FRAME_BITS   10
#define USART_FDV_SCALE         512
#define USART_ABSTAT_MASK       (USART_ABSTAT_FCSDET | USART_ABSTAT_FCCDET | USART_ABSTAT_SCSDET | \
    USART_ABSTAT_SCCDET | USART_ABSTAT_DETWAIT)
#define USART_CON_HARDWARE_MODIFIED_MASK    (USART_CON_REN | USART_CON_PE | USART_CON_FE | USART_CON_OE)

enum usart_irq {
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

typedef struct pmb887x_usart_t pmb887x_usart_t;

struct pmb887x_usart_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    pmb887x_clc_reg_t clc;
    pmb887x_srb_reg_t srb;
    qemu_irq irq[USART_IRQ_NR];

    QEMUTimer *tx_timer;
    QEMUTimer *tmo_timer;
    int64_t tmo_remaining_ns;
    QEMUTimer *break_timer;
    int64_t tx_frame_end_ns;
    uint64_t tx_remaining_ns;
    uint32_t tx_baud;
    bool is_tx_busy;
    bool autobaud_pending;
    bool cts_input_active;
    bool rxd_level;

    UARTBus uart;

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    uint16_t tx_frame;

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

static void usart_update_state(pmb887x_usart_t *p);
static void usart_tx_start(pmb887x_usart_t *p);

static uint32_t usart_get_baud_rate(pmb887x_usart_t *p) {
    uint64_t frequency = pmb887x_clc_get_hz(&p->clc);
    uint64_t reload = (p->bg & 0x1FFF) + 1;
    uint64_t numerator;
    uint64_t denominator;

    if (frequency == 0)
        return 0;

    if ((p->con & USART_CON_M) == USART_CON_M_SYNC_8BIT) {
        numerator = frequency;
        denominator = ((p->con & USART_CON_BRS) ? 12 : 8) * reload;
    } else if ((p->con & USART_CON_FDE)) {
        uint64_t divider = (p->fdv & 0x1FF);
        numerator = frequency * (divider ? divider : 512);
        denominator = 512 * 16 * reload;
    } else {
        numerator = frequency;
        denominator = ((p->con & USART_CON_BRS) ? 48 : 32) * reload;
    }

    return numerator / denominator;
}

static int64_t usart_baud_ticks_to_ns(pmb887x_usart_t *p, uint64_t ticks) {
    uint32_t baud_rate = usart_get_baud_rate(p);
    if (baud_rate == 0)
        return 0;

    return MAX(1, (int64_t) muldiv64(ticks, NANOSECONDS_PER_SECOND, baud_rate));
}

static uint32_t usart_frame_bits(pmb887x_usart_t *p) {
    uint32_t mode = (p->con & USART_CON_M);
    if (mode == USART_CON_M_SYNC_8BIT)
        return 8;

    uint32_t data_bits = 8;
    bool has_ninth_bit = mode == USART_CON_M_ASYNC_PARITY_8BIT ||
        mode == USART_CON_M_ASYNC_9BIT ||
        mode == USART_CON_M_ASYNC_WAKE_UP_8BIT;
    if (has_ninth_bit)
        data_bits = 9;

    uint32_t stop_bits = (p->con & USART_CON_STP) ? 2 : 1;
    return 1 + data_bits + stop_bits;
}

static bool usart_is_rx_fifo_enabled(pmb887x_usart_t *p) {
    return (p->rxfcon & USART_RXFCON_RXFEN) != 0;
}

static bool usart_is_tx_fifo_enabled(pmb887x_usart_t *p) {
    return (p->txfcon & USART_TXFCON_TXFEN) != 0;
}

static void usart_rx_fifo_config(pmb887x_usart_t *p, uint32_t value) {
    bool old_fifo_enabled = (p->rxfcon & USART_RXFCON_RXFEN) != 0;
    bool new_fifo_enabled = (value & USART_RXFCON_RXFEN) != 0;
    if (old_fifo_enabled != new_fifo_enabled) {
        p->rx_fifo = new_fifo_enabled ? &p->rx_fifo_buffered : &p->rx_fifo_single;
        fifo32_reset(p->rx_fifo);
    }
    p->rxfcon = value;
    usart_update_state(p);
}

static void usart_tx_fifo_config(pmb887x_usart_t *p, uint32_t value) {
    bool old_fifo_enabled = (p->txfcon & USART_TXFCON_TXFEN) != 0;
    bool new_fifo_enabled = (value & USART_TXFCON_TXFEN) != 0;
    if (old_fifo_enabled != new_fifo_enabled) {
        p->tx_fifo = new_fifo_enabled ? &p->tx_fifo_buffered : &p->tx_fifo_single;
        fifo32_reset(p->tx_fifo);
    }

    bool old_transparent_mode = (p->txfcon & USART_TXFCON_TXTMEN) != 0 && old_fifo_enabled;
    bool new_transparent_mode = (value & USART_TXFCON_TXTMEN) != 0 && new_fifo_enabled;
    if (!old_transparent_mode && new_transparent_mode)
        pmb887x_srb_set_isr(&p->srb, USART_ISR_TB);

    p->txfcon = value;
    usart_update_state(p);
}

static bool usart_tb_irq(pmb887x_usart_t *p) {
    if (usart_is_tx_fifo_enabled(p)) {
        if ((p->txfcon & USART_TXFCON_TXTMEN))
            return !fifo32_is_full(p->tx_fifo);
        uint32_t tx_level = (p->txfcon & USART_TXFCON_TXFITL) >> USART_TXFCON_TXFITL_SHIFT;
        tx_level = MAX(1, MIN(USART_FIFO_SIZE, tx_level));
        return fifo32_num_used(p->tx_fifo) <= tx_level;
    }
    return fifo32_is_empty(p->tx_fifo);
}

static bool usart_tx_irq(pmb887x_usart_t *p) {
    if (usart_is_tx_fifo_enabled(p)) {
        if ((p->txfcon & USART_TXFCON_TXTMEN))
            return true;
        uint32_t tx_level = (p->txfcon & USART_TXFCON_TXFITL) >> USART_TXFCON_TXFITL_SHIFT;
        tx_level = MAX(1, MIN(USART_FIFO_SIZE, tx_level));
        return fifo32_num_used(p->tx_fifo) <= tx_level;
    }
    return fifo32_is_empty(p->tx_fifo);
}

static bool usart_rx_irq(pmb887x_usart_t *p) {
    if (usart_is_rx_fifo_enabled(p)) {
        if ((p->rxfcon & USART_RXFCON_RXTMEN))
            return !fifo32_is_empty(p->rx_fifo);
        uint32_t rx_level = (p->rxfcon & USART_RXFCON_RXFITL) >> USART_RXFCON_RXFITL_SHIFT;
        rx_level = MAX(1, MIN(USART_FIFO_SIZE, rx_level));
        return fifo32_num_used(p->rx_fifo) >= rx_level;
    }
    return !fifo32_is_empty(p->rx_fifo);
}

static void usart_handle_dma(pmb887x_usart_t *p) {
    bool tx_request = !p->dmac_tx_clr && (p->dma_control & USART_DMAE_TX) && fifo32_is_empty(p->tx_fifo);
    bool rx_request = !p->dmac_rx_clr && (p->dma_control & USART_DMAE_RX) && usart_rx_irq(p);

    qemu_set_irq(p->dmac_tx_breq, tx_request);
    qemu_set_irq(p->dmac_rx_breq, rx_request);
}

static void usart_tmo_timer_expire(void *opaque) {
    pmb887x_usart_t *p = opaque;
    pmb887x_srb_set_isr(&p->srb, USART_ISR_TMO);
}

static bool usart_rts_is_active(pmb887x_usart_t *p) {
    if ((p->fccon & USART_FCCON_RTSEN) == 0)
        return (p->fccon & USART_FCCON_RTS) != 0;
    if (!usart_is_rx_fifo_enabled(p))
        return fifo32_is_empty(p->rx_fifo);

    uint32_t trigger = (p->fccon & USART_FCCON_RTS_TRIGGER) >> USART_FCCON_RTS_TRIGGER_SHIFT;
    return fifo32_num_used(p->rx_fifo) < trigger;
}

static bool usart_cts_is_active(pmb887x_usart_t *p) {
    bool is_async = (p->con & USART_CON_M) != USART_CON_M_SYNC_8BIT;
    if (is_async && (p->con & USART_CON_LB) != 0)
        return usart_rts_is_active(p);
    return p->cts_input_active;
}

static bool usart_cts_allows_transmit(pmb887x_usart_t *p) {
    if ((p->con & USART_CON_M) == USART_CON_M_SYNC_8BIT)
        return true;
    return (p->fccon & USART_FCCON_CTSEN) == 0 || usart_cts_is_active(p);
}

static void usart_flow_control_update(pmb887x_usart_t *p) {
    bool old_cts_active = (p->fcstat & USART_FCSTAT_CTS) != 0;
    bool rts_active = usart_rts_is_active(p);
    bool cts_active = usart_cts_is_active(p);

    qemu_set_irq(p->gpio_rts, !rts_active);
    if (cts_active) {
        p->fcstat |= USART_FCSTAT_CTS;
    } else {
        p->fcstat &= ~USART_FCSTAT_CTS;
    }

    if (pmb887x_clc_is_enabled(&p->clc) && cts_active != old_cts_active)
        pmb887x_srb_set_isr(&p->srb, USART_ISR_CTS);

    if (!p->is_tx_busy && !fifo32_is_empty(p->tx_fifo))
        usart_tx_start(p);
}

static void usart_update_txd(pmb887x_usart_t *p) {
    qemu_set_irq(p->gpio_txd, !p->is_tx_busy);
}

static void usart_update_state(pmb887x_usart_t *p) {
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
            pmb887x_srb_set_isr(&p->srb, USART_ISR_TB);
        }
    }

    if (!pmb887x_clc_is_enabled(&p->clc)) {
        fifo32_reset(p->tx_fifo);
        fifo32_reset(p->rx_fifo);
        timer_del(p->tmo_timer);
        p->tmo_remaining_ns = 0;

        if (p->is_tx_busy) {
            timer_del(p->tx_timer);
            p->is_tx_busy = false;
            usart_update_txd(p);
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

    if (!p->tmo) {
        timer_del(p->tmo_timer);
    }

    usart_flow_control_update(p);
    uart_bus_accept_input(&p->uart);
}

static bool usart_autobaud_receive(pmb887x_usart_t *p, uint8_t value) {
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
            pmb887x_srb_set_isr(&p->srb, USART_ISR_ABDET);
        }
        return true;
    }

    bool lowercase = (p->abstat & USART_ABSTAT_FCSDET) != 0;
    if ((lowercase && value != 't') || (!lowercase && value != 'T'))
        return true;

    uint64_t fdv = p->fdv & 0x1FF;
    uint64_t divider_frequency = pmb887x_clc_get_hz(&p->clc) * (fdv ? fdv : USART_FDV_SCALE) / USART_FDV_SCALE;
    uint64_t baud_divider = 16 * USART_AUTOBAUD_RATE;
    uint64_t reload = (divider_frequency + baud_divider / 2) / baud_divider;
    p->abstat = lowercase ? USART_ABSTAT_SCSDET : USART_ABSTAT_SCCDET;
    p->bg = MAX(1, reload) - 1;
    p->con = (p->con & ~(USART_CON_M | USART_CON_ODD)) | USART_CON_M_ASYNC_8BIT;
    if (p->abcon & USART_ABCON_AUREN)
        p->con |= USART_CON_REN;

    p->abcon &= ~USART_ABCON_ABEN;
    if (p->abcon & USART_ABCON_ABDETEN) {
        p->autobaud_pending = true;
        pmb887x_srb_set_isr(&p->srb, USART_ISR_ABDET);
    }

    return true;
}

static void usart_receive_word(pmb887x_usart_t *p, uint16_t value) {
    if (fifo32_is_full(p->rx_fifo)) {
        fifo32_replace_last(p->rx_fifo, value);
        p->con |= USART_CON_OE;
        pmb887x_srb_set_isr(&p->srb, USART_ISR_RX | USART_ISR_ERR);
    } else {
        fifo32_push(p->rx_fifo, value);
    }
}

static void usart_receive_complete(pmb887x_usart_t *p, int64_t frame_end_ns) {
    if (p->tmo > 0) {
        int64_t timeout_ns = usart_baud_ticks_to_ns(p, p->tmo);
        if (timeout_ns > 0)
            timer_mod_ns(p->tmo_timer, frame_end_ns + timeout_ns);
    }

    usart_flow_control_update(p);

    if (usart_rx_irq(p))
        pmb887x_srb_set_isr(&p->srb, USART_ISR_RX);

    usart_handle_dma(p);
}

static bool usart_receive_frame(pmb887x_usart_t *p, uint8_t value) {
    if (usart_autobaud_receive(p, value))
        return true;
    if ((p->con & USART_CON_REN) == 0)
        return false;
    usart_receive_word(p, value);
    return true;
}

static void usart_rx_start(DeviceState *dev) {
    pmb887x_usart_t *p = PMB887X_USART(dev);
    uint32_t required = USART_ABCON_ABEN | USART_ABCON_ABDETEN | USART_ABCON_ABSTEN;
    if ((p->abcon & required) != required || !(p->abstat & USART_ABSTAT_DETWAIT))
        return;
    if ((p->con & USART_CON_LB) || !(p->con & USART_CON_CON_R) || !pmb887x_clc_get_hz(&p->clc))
        return;

    pmb887x_srb_set_isr(&p->srb, USART_ISR_ABSTART);
}

static void usart_uart_receive(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    pmb887x_usart_t *p = PMB887X_USART(dev);
    if ((p->con & USART_CON_LB) || !(p->con & USART_CON_CON_R))
        return;
    if (baud != UART_BAUD_AUTO) {
        uint32_t rate = usart_get_baud_rate(p);
        if (!rate)
            return;
        if (rate < baud - baud / 20 || rate > baud + baud / 20) {
            p->con |= USART_CON_FE;
            return;
        }
    }
    if (usart_receive_frame(p, byte))
        usart_receive_complete(p, frame_end_ns);
}

static int64_t usart_rx_frame_ns(DeviceState *dev) {
    pmb887x_usart_t *p = PMB887X_USART(dev);
    if (!pmb887x_clc_get_hz(&p->clc) || p->autobaud_pending)
        return 0;
    if (p->abcon & USART_ABCON_ABEN)
        return muldiv64(USART_AUTOBAUD_FRAME_BITS, NANOSECONDS_PER_SECOND, USART_AUTOBAUD_RATE);
    if (!(p->con & USART_CON_LB) && (p->con & USART_CON_REN) && fifo32_is_full(p->rx_fifo))
        return 0;
    return usart_baud_ticks_to_ns(p, usart_frame_bits(p));
}

static void usart_tx_load_frame(pmb887x_usart_t *p, int64_t start_ns) {
    if (!usart_cts_allows_transmit(p))
        return;

    uint32_t baud = usart_get_baud_rate(p);
    if (!baud)
        return;

    int64_t frame_ns = muldiv64(usart_frame_bits(p), NANOSECONDS_PER_SECOND, baud);
    p->tx_baud = baud;
    p->tx_frame = fifo32_pop(p->tx_fifo);
    p->tx_frame_end_ns = start_ns + frame_ns;
    p->is_tx_busy = true;
    usart_update_txd(p);
    if (usart_tb_irq(p))
        pmb887x_srb_set_isr(&p->srb, USART_ISR_TB);
    usart_handle_dma(p);
}

static void usart_tx_start(pmb887x_usart_t *p) {
    usart_tx_load_frame(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    if (p->is_tx_busy)
        timer_mod_ns(p->tx_timer, p->tx_frame_end_ns);
}

static void usart_clock_changed(void *opaque) {
    pmb887x_usart_t *p = opaque;
    if (pmb887x_clc_get_hz(&p->clc) == 0) {
        pmb887x_clc_pause_timer(p->tmo_timer, &p->tmo_remaining_ns);
    } else {
        pmb887x_clc_resume_timer(p->tmo_timer, &p->tmo_remaining_ns);
    }

    if (p->is_tx_busy) {
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        uint32_t baud = usart_get_baud_rate(p);
        if (timer_pending(p->tx_timer) && p->tx_frame_end_ns > now) {
            p->tx_remaining_ns = p->tx_frame_end_ns - now;
            timer_del(p->tx_timer);
        }
        if (baud && !timer_pending(p->tx_timer)) {
            p->tx_frame_end_ns = now + muldiv64(p->tx_remaining_ns, p->tx_baud, baud);
            p->tx_baud = baud;
            timer_mod_ns(p->tx_timer, p->tx_frame_end_ns);
        }
    } else if (!fifo32_is_empty(p->tx_fifo)) {
        usart_tx_start(p);
    }
    uart_bus_accept_input(&p->uart);
}

static uint8_t usart_get_parity_bit(pmb887x_usart_t *p, uint8_t value) {
    bool is_odd_data = (ctpop8(value) % 2) != 0;
    bool is_odd_parity = (p->con & USART_CON_ODD) != 0;
    return is_odd_data != is_odd_parity ? 1 : 0;
}

static uint16_t usart_loopback_frame(pmb887x_usart_t *p, uint16_t value) {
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

static void usart_tx_timer(void *opaque) {
    pmb887x_usart_t *p = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (p->is_tx_busy && p->tx_frame_end_ns <= now) {
        if (!(p->con & USART_CON_LB)) {
            uart_bus_send(&p->uart, p->tx_frame, p->tx_baud, p->tx_frame_end_ns);
        } else if (p->con & USART_CON_REN) {
            uint16_t frame = usart_loopback_frame(p, p->tx_frame);
            if ((p->con & USART_CON_M) != USART_CON_M_ASYNC_WAKE_UP_8BIT || (frame & BIT(8))) {
                usart_receive_word(p, frame);
                usart_receive_complete(p, p->tx_frame_end_ns);
            }
        }

        p->is_tx_busy = false;
        if (usart_tb_irq(p))
            pmb887x_srb_set_isr(&p->srb, USART_ISR_TB);
        if (usart_tx_irq(p))
            pmb887x_srb_set_isr(&p->srb, USART_ISR_TX);
        usart_handle_dma(p);

        if (!p->is_tx_busy && !fifo32_is_empty(p->tx_fifo))
            usart_tx_load_frame(p, p->tx_frame_end_ns);
    }

    usart_update_txd(p);
    if (p->is_tx_busy)
        timer_mod_ns(p->tx_timer, p->tx_frame_end_ns);
}

static void usart_write_txb(pmb887x_usart_t *p, uint16_t value) {
    p->txb = (value & 0x1FF);

    if (fifo32_is_full(p->tx_fifo)) {
        fifo32_replace_last(p->tx_fifo, p->txb);
        if (usart_is_tx_fifo_enabled(p)) {
            p->con |= USART_CON_OE;
            pmb887x_srb_set_isr(&p->srb, USART_ISR_ERR);
        }
        return;
    }

    fifo32_push(p->tx_fifo, p->txb);

    if (p->is_tx_busy) {
        if (usart_tb_irq(p))
            pmb887x_srb_set_isr(&p->srb, USART_ISR_TB);
        usart_handle_dma(p);
    } else {
        usart_tx_start(p);
    }
}

static uint64_t usart_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    pmb887x_usart_t *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case USART_CLC:
            value = pmb887x_clc_get(&p->clc);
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
                    pmb887x_srb_set_isr(&p->srb, USART_ISR_RX);
            } else {
                pmb887x_srb_set_isr(&p->srb, USART_ISR_ERR);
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
            value = pmb887x_srb_get_imsc(&p->srb);
            break;

        case USART_RIS:
            value = pmb887x_srb_get_ris(&p->srb);
            break;

        case USART_MIS:
            value = pmb887x_srb_get_mis(&p->srb);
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
    pmb887x_usart_t *p = opaque;

    switch (haddr) {
        case USART_CLC:
            pmb887x_clc_set(&p->clc, value);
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
            usart_flow_control_update(p);
            uart_bus_accept_input(&p->uart);
            if (baudrate_generator_start)
                DEBUG_LOG(&p->dbg, "baudrate=%u\n", usart_get_baud_rate(p));
            break;
        }

        case USART_BG:
            p->bg = value;
            break;

        case USART_FDV:
            p->fdv = value;
            break;

        case USART_PMW:
            p->pmw = value;
            break;

        case USART_TXB:
            usart_write_txb(p, value);
            break;

        case USART_ABCON:
            p->abcon = value;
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
            pmb887x_srb_set_imsc(&p->srb, value);
            break;

        case USART_ICR:
            pmb887x_srb_set_icr(&p->srb, value);
            if (value & USART_ICR_ABDET) {
                p->autobaud_pending = false;
                uart_bus_accept_input(&p->uart);
            }
            break;

        case USART_ISR:
            pmb887x_srb_set_isr(&p->srb, value);
            break;

        case USART_DMAE:
            p->dma_control = value;
            usart_update_state(p);
            usart_handle_dma(p);
            break;

        case USART_TMO:
            p->tmo = value;
            usart_update_state(p);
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
    pmb887x_usart_t *p = opaque;
    bool is_async = (p->con & USART_CON_M) != USART_CON_M_SYNC_8BIT;
    if (!pmb887x_clc_get_hz(&p->clc) || !is_async || (p->con & USART_CON_REN) == 0)
        return;

    DEBUG_LOG(&p->dbg, "break received\n");
    usart_receive_word(p, 0);
    if (p->con & USART_CON_FEN) {
        p->con |= USART_CON_FE;
        pmb887x_srb_set_isr(&p->srb, USART_ISR_ERR);
    }
    usart_receive_complete(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void usart_handle_rx_input(void *opaque, int _id, int level) {
    pmb887x_usart_t *p = opaque;
    bool rxd_level = level != 0;
    if (rxd_level == p->rxd_level)
        return;

    p->rxd_level = rxd_level;
    if (rxd_level) {
        timer_del(p->break_timer);
        return;
    }

    int64_t frame_time_ns = usart_baud_ticks_to_ns(p, usart_frame_bits(p));
    timer_mod_ns(p->break_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + MAX(1, frame_time_ns));
}

static void usart_handle_cts_input(void *opaque, int _id, int level) {
    pmb887x_usart_t *p = opaque;
    p->cts_input_active = level == 0;
    usart_flow_control_update(p);
}

static void usart_handle_dmac_tx_clr(void *opaque, int _id, int level) {
    pmb887x_usart_t *p = opaque;
    p->dmac_tx_clr = level;
    usart_handle_dma(p);
}

static void usart_handle_dmac_rx_clr(void *opaque, int _id, int level) {
    pmb887x_usart_t *p = opaque;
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
    pmb887x_usart_t *p = PMB887X_USART(obj);
    qbus_init(&p->uart, sizeof(p->uart), TYPE_UART_BUS, dev, "UART");
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
        [UART_PIN_RTS] = "RTS",
        [UART_PIN_CTS] = "CTS",
    };
    pin_group_add_bus(dev, "UART", &uart_pin_protocol, uart_lines, BUS(&p->uart));
    p->uart.rx_start = usart_rx_start;
    p->uart.receive = usart_uart_receive;
    p->uart.rx_frame_ns = usart_rx_frame_ns;
    pmb887x_clc_init(&p->clc, dev);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-usart", USART_IO_SIZE);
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
    pmb887x_usart_t *p = PMB887X_USART(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_usart_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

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

    pmb887x_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));

    pmb887x_clc_set_callback(&p->clc, usart_clock_changed, p);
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
    pmb887x_usart_t *p = PMB887X_USART(dev);

    timer_free(p->tx_timer);
    timer_free(p->tmo_timer);
    timer_free(p->break_timer);
    pmb887x_srb_destroy(&p->srb);
    fifo32_destroy(&p->tx_fifo_single);
    fifo32_destroy(&p->rx_fifo_single);
    fifo32_destroy(&p->tx_fifo_buffered);
    fifo32_destroy(&p->rx_fifo_buffered);
}

static void usart_reset(DeviceState *dev) {
    pmb887x_usart_t *p = PMB887X_USART(dev);

    timer_del(p->tx_timer);
    timer_del(p->tmo_timer);
    timer_del(p->break_timer);
    p->tmo_remaining_ns = 0;

    pmb887x_clc_set(&p->clc, MOD_CLC_DISR);
    pmb887x_srb_reset(&p->srb);

    fifo32_reset(&p->tx_fifo_buffered);
    fifo32_reset(&p->rx_fifo_buffered);
    fifo32_reset(&p->tx_fifo_single);
    fifo32_reset(&p->rx_fifo_single);

    p->is_tx_busy = false;
    usart_update_txd(p);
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

    usart_update_state(p);
    usart_handle_dma(p);
}

static const Property usart_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_usart_t, revision, 0),
};

static void usart_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, usart_properties);
    device_class_set_legacy_reset(dc, usart_reset);
    dc->realize = usart_realize;
    dc->unrealize = usart_unrealize;
}

static const TypeInfo usart_info = {
    .name           = TYPE_PMB887X_USART,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct pmb887x_usart_t),
    .instance_init  = usart_init,
    .class_init     = usart_class_init,
};

static void usart_register_types(void) {
    type_register_static(&usart_info);
}
type_init(usart_register_types)
