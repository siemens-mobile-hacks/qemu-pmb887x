/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/fifo8.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "hw/char/uart-bus.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_UART "ti-uart"
OBJECT_DECLARE_SIMPLE_TYPE(TiUart, TI_UART)

#define UART_FIFO_SIZE      64
/* SPRS197D Table 3-68 */
#define UART_MDR1_RESET     UART_MDR1_MODE_SELECT_DISABLE
#define UART_TCR_RESET      0x0F
/* SPRU676 section 5.8: the baud rate generator runs at 16x the baud rate; OSC_12M_SEL adds a 6.5 factor. */
#define UART_OVERSAMPLING   16
#define UART_TRIGGER_STEP   4
/* SPRU676 section 5.7: an RX FIFO with stale data times out after 4 words plus 12 bits. */
#define UART_TIMEOUT_WORDS      4
#define UART_TIMEOUT_EXTRA_BITS 12

struct TiUart {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    /* The DSP view addresses the registers in other steps than the register table of dbg. */
    DebugChannel dsp_dbg;
    UARTBus uart;
    Clock *clk;
    MemoryRegion dsp_mmio;
    TiTipbPort mpu_tipb;
    TiTipbPort dsp_tipb;
    qemu_irq irq;
    qemu_irq txd;
    qemu_irq rts;
    qemu_irq dtr;

    Fifo8 rx_fifo;
    Fifo8 tx_fifo;
    QEMUTimer *tx_timer;
    QEMUTimer *rx_timeout_timer;
    bool is_tx_busy;
    uint8_t tx_frame;
    uint32_t tx_baud;
    int64_t tx_frame_end_ns;
    bool is_rx_timeout;
    bool is_overrun;
    bool is_held_in_reset;

    bool is_cts_pin_active;
    bool is_dsr_pin_active;
    uint8_t msr_changes;
    bool is_cts_released;
    bool is_auto_rts_active;

    uint8_t ier;
    uint8_t fcr;
    uint8_t efr;
    uint8_t lcr;
    uint8_t mcr;
    uint8_t dll;
    uint8_t dlh;
    uint8_t spr;
    uint8_t tcr;
    uint8_t tlr;
    uint8_t xon[2];
    uint8_t xoff[2];
    uint8_t mdr1;
    uint8_t scr;
    uint8_t osc_12m_sel;
};

static const uint8_t uart_fifo_triggers[] = { 8, 16, 56, 60 };

static bool uart_is_enabled(TiUart *p) {
    return (p->mdr1 & UART_MDR1_MODE_SELECT) == UART_MDR1_MODE_SELECT_UART;
}

static bool uart_is_config_b(TiUart *p) {
    return p->lcr == UART_LCR_MODE_MODE_CONFIG_B;
}

static bool uart_is_tcr_tlr_mode(TiUart *p) {
    return (p->efr & UART_EFR_ENHANCED_EN) && (p->mcr & UART_MCR_TCR_TLR);
}

static bool uart_is_loopback(TiUart *p) {
    return p->mcr & UART_MCR_LOOPBACK_EN;
}

/* SPRU676 Table 22: in loopback mode MCR[1] and MCR[0] stand for the CTS and DSR inputs. */
static bool uart_is_cts_active(TiUart *p) {
    return uart_is_loopback(p) ? p->mcr & UART_MCR_RTS : p->is_cts_pin_active;
}

static bool uart_is_dsr_active(TiUart *p) {
    return uart_is_loopback(p) ? p->mcr & UART_MCR_DTR : p->is_dsr_pin_active;
}

/* SPRU676 section 5.9: with automatic CTS the transmitter starts a character only while CTS is active. */
static bool uart_can_transmit(TiUart *p) {
    return !(p->efr & UART_EFR_AUTO_CTS_EN) || uart_is_cts_active(p);
}

static uint32_t uart_get_baud_rate(TiUart *p) {
    uint64_t clk_hz = clock_get_hz(p->clk);
    uint32_t divisor = (p->dlh << 8) | p->dll;

    if (!uart_is_enabled(p) || !divisor || !clk_hz)
        return 0;
    if (p->mcr & UART_MCR_CLKSEL)
        clk_hz /= 4;

    uint64_t divider_x2 = (uint64_t) UART_OVERSAMPLING * divisor * 2;
    if (p->osc_12m_sel & UART_OSC_12M_SEL_OSC_12M_SEL)
        divider_x2 = divider_x2 * 13 / 2;
    return clk_hz * 2 / divider_x2;
}

static uint32_t uart_get_data_bits(TiUart *p) {
    return 5 + ((p->lcr & UART_LCR_CHAR_LENGTH) >> UART_LCR_CHAR_LENGTH_SHIFT);
}

static uint32_t uart_get_frame_bits(TiUart *p) {
    uint32_t data_bits = uart_get_data_bits(p);
    uint32_t stop_bits = (p->lcr & UART_LCR_NB_STOP) ? 2 : 1;
    uint32_t parity_bits = (p->lcr & UART_LCR_PARITY_EN) ? 1 : 0;
    return 1 + data_bits + parity_bits + stop_bits;
}

static int64_t uart_bits_to_ns(uint32_t bits, uint32_t baud) {
    return muldiv64(bits, NANOSECONDS_PER_SECOND, baud);
}

static bool uart_is_fifo_enabled(TiUart *p) {
    return p->fcr & UART_FCR_FIFO_EN;
}

/* SPRU676 section 3: with the FIFOs disabled, only location zero of each FIFO holds a character. */
static uint32_t uart_get_fifo_capacity(TiUart *p) {
    return uart_is_fifo_enabled(p) ? UART_FIFO_SIZE : 1;
}

static bool uart_is_rx_full(TiUart *p) {
    return fifo8_num_used(&p->rx_fifo) >= uart_get_fifo_capacity(p);
}

static bool uart_is_tx_full(TiUart *p) {
    return fifo8_num_used(&p->tx_fifo) >= uart_get_fifo_capacity(p);
}

static uint32_t uart_get_rx_trigger(TiUart *p) {
    uint32_t tlr_level = (p->tlr & UART_TLR_RX_FIFO_TRIG_DMA) >> UART_TLR_RX_FIFO_TRIG_DMA_SHIFT;

    if (!uart_is_fifo_enabled(p))
        return 1;
    if (tlr_level)
        return tlr_level * UART_TRIGGER_STEP;
    return uart_fifo_triggers[(p->fcr & UART_FCR_RX_FIFO_TRIG) >> UART_FCR_RX_FIFO_TRIG_SHIFT];
}

/* SPRU676 Table 36: the TX trigger level counts free spaces in the TX FIFO. */
static uint32_t uart_get_tx_trigger_spaces(TiUart *p) {
    uint32_t tlr_level = (p->tlr & UART_TLR_TX_FIFO_TRIG_DMA) >> UART_TLR_TX_FIFO_TRIG_DMA_SHIFT;

    if (!uart_is_fifo_enabled(p))
        return 1;
    if (tlr_level)
        return tlr_level * UART_TRIGGER_STEP;
    return uart_fifo_triggers[(p->fcr & UART_FCR_TX_FIFO_TRIG) >> UART_FCR_TX_FIFO_TRIG_SHIFT];
}

static bool uart_is_tx_empty(TiUart *p) {
    return fifo8_is_empty(&p->tx_fifo) && !p->is_tx_busy;
}

static bool uart_has_thr_request(TiUart *p) {
    if (p->scr & UART_SCR_TX_EMPTY_CTL_IT)
        return uart_is_tx_empty(p);
    return uart_get_fifo_capacity(p) - fifo8_num_used(&p->tx_fifo) >= uart_get_tx_trigger_spaces(p);
}

/* SPRU676 Table 42 */
static uint8_t uart_get_iir(TiUart *p) {
    if ((p->ier & UART_IER_LINE_STS_IT) && p->is_overrun)
        return UART_IIR_IT_TYPE_LINE_STS;
    if ((p->ier & UART_IER_RHR_IT) && p->is_rx_timeout)
        return UART_IIR_IT_TYPE_RX_TIMEOUT;
    if ((p->ier & UART_IER_RHR_IT) && fifo8_num_used(&p->rx_fifo) >= uart_get_rx_trigger(p))
        return UART_IIR_IT_TYPE_RHR;
    if ((p->ier & UART_IER_THR_IT) && uart_has_thr_request(p))
        return UART_IIR_IT_TYPE_THR;
    if ((p->ier & UART_IER_MODEM_STS_IT) && p->msr_changes)
        return UART_IIR_IT_TYPE_MODEM;
    if ((p->ier & UART_IER_CTS_IT) && p->is_cts_released)
        return UART_IIR_IT_TYPE_CTS_RTS_DSR;
    return UART_IIR_IT_PENDING_NONE;
}

static void uart_update_irq(TiUart *p) {
    qemu_set_irq(p->irq, uart_get_iir(p) != UART_IIR_IT_PENDING_NONE);
}

/*
 * SPRU676 Tables 1 and 21: RTS and DTR are active low and inactive in loopback mode; with automatic RTS the
 * receiver threshold logic drives RTS instead of MCR[1].
 */
static void uart_update_modem_outputs(TiUart *p) {
    bool is_rts_requested = (p->efr & UART_EFR_AUTO_RTS_EN) ? p->is_auto_rts_active : p->mcr & UART_MCR_RTS;
    bool is_rts_active = !uart_is_loopback(p) && is_rts_requested;
    bool is_dtr_active = !uart_is_loopback(p) && (p->mcr & UART_MCR_DTR);

    qemu_set_irq(p->rts, !is_rts_active);
    qemu_set_irq(p->dtr, !is_dtr_active);
}

/* SPRU676 section 5.9: RTS goes inactive at the TCR HALT level and active again at the RESTORE level. */
static void uart_update_auto_rts(TiUart *p) {
    uint32_t level = fifo8_num_used(&p->rx_fifo);
    uint32_t halt = ((p->tcr & UART_TCR_RX_FIFO_TRIG_HALT) >> UART_TCR_RX_FIFO_TRIG_HALT_SHIFT) * UART_TRIGGER_STEP;
    uint32_t start = ((p->tcr & UART_TCR_RX_FIFO_TRIG_START) >> UART_TCR_RX_FIFO_TRIG_START_SHIFT) *
        UART_TRIGGER_STEP;

    if (level >= halt) {
        p->is_auto_rts_active = false;
    } else if (level <= start) {
        p->is_auto_rts_active = true;
    }
    uart_update_modem_outputs(p);
}

/*
 * SPRU676 Tables 22 and 24: a change of CTS or DSR sets its MSR change bit; CTS turning inactive also raises the
 * CTS interrupt.
 */
static void uart_update_modem_inputs(TiUart *p, bool was_cts_active, bool was_dsr_active) {
    bool is_cts_active = uart_is_cts_active(p);

    if (is_cts_active != was_cts_active) {
        p->msr_changes |= UART_MSR_CTS_STS;
        p->is_cts_released |= !is_cts_active;
    }
    if (uart_is_dsr_active(p) != was_dsr_active)
        p->msr_changes |= UART_MSR_DSR_STS;
}

static void uart_restart_rx_timeout(TiUart *p) {
    uint32_t baud = uart_get_baud_rate(p);

    p->is_rx_timeout = false;
    if (fifo8_is_empty(&p->rx_fifo) || !baud) {
        timer_del(p->rx_timeout_timer);
        return;
    }

    int64_t timeout_ns = uart_bits_to_ns((UART_TIMEOUT_WORDS * uart_get_data_bits(p)) + UART_TIMEOUT_EXTRA_BITS, baud);
    timer_mod_ns(p->rx_timeout_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
}

static void uart_rx_timeout(void *opaque) {
    TiUart *p = opaque;

    p->is_rx_timeout = !fifo8_is_empty(&p->rx_fifo);
    uart_update_irq(p);
}

static void uart_receive_byte(TiUart *p, uint8_t byte) {
    if (uart_is_rx_full(p)) {
        p->is_overrun = true;
    } else {
        fifo8_push(&p->rx_fifo, byte);
    }
    uart_update_auto_rts(p);
    uart_restart_rx_timeout(p);
    uart_update_irq(p);
}

static void uart_tx_load_frame(TiUart *p, int64_t start_ns) {
    uint32_t baud = uart_get_baud_rate(p);

    if (!baud || fifo8_is_empty(&p->tx_fifo) || !uart_can_transmit(p))
        return;
    p->tx_baud = baud;
    p->tx_frame = fifo8_pop(&p->tx_fifo);
    p->tx_frame_end_ns = start_ns + uart_bits_to_ns(uart_get_frame_bits(p), baud);
    p->is_tx_busy = true;
    timer_mod_ns(p->tx_timer, p->tx_frame_end_ns);
}

static void uart_tx_timer(void *opaque) {
    TiUart *p = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (p->is_tx_busy && p->tx_frame_end_ns <= now) {
        if (p->mcr & UART_MCR_LOOPBACK_EN) {
            uart_receive_byte(p, p->tx_frame);
        } else {
            uart_bus_send(&p->uart, p->tx_frame, p->tx_baud, p->tx_frame_end_ns);
        }
        p->is_tx_busy = false;
        uart_tx_load_frame(p, p->tx_frame_end_ns);
    }
    uart_update_irq(p);
}

static void uart_resume_tx(TiUart *p) {
    if (!p->is_tx_busy)
        uart_tx_load_frame(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void uart_write_thr(TiUart *p, uint8_t value) {
    if (uart_is_tx_full(p)) {
        DEBUG_GUEST_ERROR(&p->dbg, "THR write with a full TX FIFO\n");
        return;
    }
    fifo8_push(&p->tx_fifo, value);
    uart_resume_tx(p);
    uart_update_irq(p);
}

static uint8_t uart_read_rhr(TiUart *p) {
    if (fifo8_is_empty(&p->rx_fifo))
        return 0;

    uint8_t value = fifo8_pop(&p->rx_fifo);
    uart_update_auto_rts(p);
    uart_restart_rx_timeout(p);
    uart_update_irq(p);
    uart_bus_accept_input(&p->uart);
    return value;
}

static uint8_t uart_read_lsr(TiUart *p) {
    uint8_t value = 0;

    if (!fifo8_is_empty(&p->rx_fifo))
        value |= UART_LSR_RX_FIFO_E;
    if (p->is_overrun)
        value |= UART_LSR_RX_OE;
    if (fifo8_is_empty(&p->tx_fifo))
        value |= UART_LSR_TX_FIFO_E;
    if (uart_is_tx_empty(p))
        value |= UART_LSR_TX_SR_E;

    p->is_overrun = false;
    uart_update_irq(p);
    return value;
}

/* SPRU676 Table 22: reading MSR clears the change bits. */
static uint8_t uart_read_msr(TiUart *p) {
    uint8_t value = p->msr_changes;

    if (uart_is_cts_active(p))
        value |= UART_MSR_NCTS_STS;
    if (uart_is_dsr_active(p))
        value |= UART_MSR_NDSR_STS;
    p->msr_changes = 0;
    uart_update_irq(p);
    return value;
}

/* SPRU676 Table 42: reading IIR clears the CTS interrupt it reports. */
static uint8_t uart_read_iir(TiUart *p) {
    uint8_t iir = uart_get_iir(p);

    if (iir == UART_IIR_IT_TYPE_CTS_RTS_DSR) {
        p->is_cts_released = false;
        uart_update_irq(p);
    }
    return iir | (uart_is_fifo_enabled(p) ? UART_IIR_FCR_MIRROR : 0);
}

static void uart_write_mcr(TiUart *p, uint8_t value) {
    bool was_cts_active = uart_is_cts_active(p);
    bool was_dsr_active = uart_is_dsr_active(p);

    p->mcr = value;
    uart_update_modem_inputs(p, was_cts_active, was_dsr_active);
    uart_update_modem_outputs(p);
    uart_resume_tx(p);
    uart_update_irq(p);
}

static void uart_write_efr(TiUart *p, uint8_t value) {
    p->efr = value;
    uart_update_auto_rts(p);
    uart_resume_tx(p);
}

/* SPRU676 Table 16: the clear bits reset the FIFOs and return to 0; FCR[5:4] needs EFR[4]. */
static void uart_write_fcr(TiUart *p, uint8_t value) {
    if (value & UART_FCR_RX_FIFO_CLEAR) {
        fifo8_reset(&p->rx_fifo);
        uart_update_auto_rts(p);
        uart_restart_rx_timeout(p);
        uart_bus_accept_input(&p->uart);
    }
    if (value & UART_FCR_TX_FIFO_CLEAR)
        fifo8_reset(&p->tx_fifo);
    if (!(p->efr & UART_EFR_ENHANCED_EN))
        value = (value & ~UART_FCR_TX_FIFO_TRIG) | (p->fcr & UART_FCR_TX_FIFO_TRIG);
    p->fcr = value & ~(UART_FCR_RX_FIFO_CLEAR | UART_FCR_TX_FIFO_CLEAR);
    uart_update_irq(p);
}

static void uart_write_mdr1(TiUart *p, uint8_t value) {
    uint8_t mode = value & UART_MDR1_MODE_SELECT;

    if (mode != UART_MDR1_MODE_SELECT_UART && mode != UART_MDR1_MODE_SELECT_DISABLE)
        DEBUG_UNIMP(&p->dbg, "MDR1 mode %d\n", mode);
    p->mdr1 = value;
    uart_resume_tx(p);
    uart_bus_accept_input(&p->uart);
}

static uint64_t uart_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiUart *p = opaque;
    bool is_div = p->lcr & UART_LCR_DIV_EN;

    switch (addr) {
        case UART_RHR:
            return is_div ? p->dll : uart_read_rhr(p);
        case UART_IER:
            return is_div ? p->dlh : p->ier;
        case UART_IIR:
            if (uart_is_config_b(p))
                return p->efr;
            return uart_read_iir(p);
        case UART_LCR:
            return p->lcr;
        case UART_MCR:
            return uart_is_config_b(p) ? p->xon[0] : p->mcr;
        case UART_LSR:
            return uart_is_config_b(p) ? p->xon[1] : uart_read_lsr(p);
        case UART_MSR:
            if (uart_is_tcr_tlr_mode(p))
                return p->tcr;
            return uart_is_config_b(p) ? p->xoff[0] : uart_read_msr(p);
        case UART_SPR:
            if (uart_is_tcr_tlr_mode(p))
                return p->tlr;
            return uart_is_config_b(p) ? p->xoff[1] : p->spr;
        case UART_MDR1:
            return p->mdr1;
        case UART_SCR:
            return p->scr;
        case UART_SSR:
            return uart_is_tx_full(p) ? UART_SSR_TX_FIFO_FULL : 0;
        default:
            return 0;
    }
}

static void uart_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiUart *p = opaque;
    bool is_div = p->lcr & UART_LCR_DIV_EN;

    if (p->is_held_in_reset)
        return;

    switch (addr) {
        case UART_THR:
            if (is_div) {
                p->dll = value;
            } else {
                uart_write_thr(p, value);
            }
            break;
        case UART_IER:
            if (is_div) {
                p->dlh = value;
            } else {
                p->ier = value;
                uart_update_irq(p);
            }
            break;
        case UART_FCR:
            if (uart_is_config_b(p)) {
                uart_write_efr(p, value);
            } else {
                uart_write_fcr(p, value);
            }
            break;
        case UART_LCR:
            p->lcr = value;
            break;
        case UART_MCR:
            if (uart_is_config_b(p)) {
                p->xon[0] = value;
            } else {
                uart_write_mcr(p, value);
            }
            break;
        case UART_XON2:
            if (uart_is_config_b(p))
                p->xon[1] = value;
            break;
        case UART_TCR:
            if (uart_is_tcr_tlr_mode(p)) {
                p->tcr = value;
                uart_update_auto_rts(p);
            } else if (uart_is_config_b(p)) {
                p->xoff[0] = value;
            }
            break;
        case UART_SPR:
            if (uart_is_tcr_tlr_mode(p)) {
                p->tlr = value;
                uart_update_irq(p);
            } else if (uart_is_config_b(p)) {
                p->xoff[1] = value;
            } else {
                p->spr = value;
            }
            break;
        case UART_MDR1:
            uart_write_mdr1(p, value);
            break;
        case UART_SCR:
            p->scr = value;
            uart_update_irq(p);
            break;
        case UART_OSC_12M_SEL:
            p->osc_12m_sel = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps uart_io_ops = {
    .read = uart_io_read,
    .write = uart_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* SPRS197D Table 3-68: the DSP and the MPUI address the registers in 16-bit steps instead of 32-bit ones. */
static uint64_t uart_dsp_io_read(void *opaque, hwaddr addr, unsigned size) {
    return uart_io_read(opaque, addr * 2, size);
}

static void uart_dsp_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    uart_io_write(opaque, addr * 2, value, size);
}

static const MemoryRegionOps uart_dsp_io_ops = {
    .read = uart_dsp_io_read,
    .write = uart_dsp_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* SPRU676 section 2.4: the TIPB switch gives the UART to the MPU or to the DSP public TIPB. */
static void uart_handle_mpu_lock(void *opaque, int _n, int level) {
    TiUart *p = opaque;

    ti_tipb_port_set_owner(&p->mpu_tipb, level);
}

static void uart_handle_dsp_lock(void *opaque, int _n, int level) {
    TiUart *p = opaque;

    ti_tipb_port_set_owner(&p->dsp_tipb, level);
}

static void uart_uart_receive(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t _frame_end_ns) {
    TiUart *p = TI_UART(dev);
    uint32_t rate = uart_get_baud_rate(p);

    if (!rate || (p->mcr & UART_MCR_LOOPBACK_EN))
        return;
    if (baud != UART_BAUD_AUTO && (rate < baud - baud / 20 || rate > baud + baud / 20))
        return;
    uart_receive_byte(p, byte);
}

static int64_t uart_rx_frame_ns(DeviceState *dev) {
    TiUart *p = TI_UART(dev);
    uint32_t baud = uart_get_baud_rate(p);

    if (!baud || uart_is_rx_full(p))
        return 0;
    return uart_bits_to_ns(uart_get_frame_bits(p), baud);
}

static void uart_clock_update(void *opaque, ClockEvent _event) {
    TiUart *p = opaque;

    uart_resume_tx(p);
    uart_bus_accept_input(&p->uart);
}

static void uart_reset(TiUart *p) {
    fifo8_reset(&p->rx_fifo);
    fifo8_reset(&p->tx_fifo);
    timer_del(p->tx_timer);
    timer_del(p->rx_timeout_timer);
    p->is_tx_busy = false;
    p->is_rx_timeout = false;
    p->is_overrun = false;
    p->ier = 0;
    p->fcr = 0;
    p->efr = 0;
    p->lcr = 0;
    p->mcr = 0;
    p->dll = 0;
    p->dlh = 0;
    p->spr = 0;
    p->tcr = UART_TCR_RESET;
    p->tlr = 0;
    memset(p->xon, 0, sizeof(p->xon));
    memset(p->xoff, 0, sizeof(p->xoff));
    p->mdr1 = UART_MDR1_RESET;
    p->scr = 0;
    p->osc_12m_sel = 0;
    p->msr_changes = 0;
    p->is_cts_released = false;
    p->is_auto_rts_active = true;
    qemu_set_irq(p->txd, 1);
    uart_update_modem_outputs(p);
    uart_update_irq(p);
}

static void uart_handle_cts(void *opaque, int _n, int level) {
    TiUart *p = opaque;
    bool was_cts_active = uart_is_cts_active(p);
    bool was_dsr_active = uart_is_dsr_active(p);

    p->is_cts_pin_active = !level;
    uart_update_modem_inputs(p, was_cts_active, was_dsr_active);
    uart_resume_tx(p);
    uart_update_irq(p);
}

static void uart_handle_dsr(void *opaque, int _n, int level) {
    TiUart *p = opaque;
    bool was_cts_active = uart_is_cts_active(p);
    bool was_dsr_active = uart_is_dsr_active(p);

    p->is_dsr_pin_active = !level;
    uart_update_modem_inputs(p, was_cts_active, was_dsr_active);
    uart_update_irq(p);
}

/*
 * The characters travel as UART bus transactions; TXD only idles high (SPRU676 Table 1) and RXD only routes the bus
 * through the pads.
 */
static void uart_handle_rxd(void *_opaque, int _n, int _level) {
}

/* SPRU678A Table 14: the UART stays in reset while MPUPER_nRST is active. */
static void uart_handle_nreset(void *opaque, int _n, int level) {
    TiUart *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        uart_reset(p);
}

static void uart_init(Object *obj) {
    TiUart *p = TI_UART(obj);
    DeviceState *dev = DEVICE(obj);
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
        [UART_PIN_RTS] = "RTS",
        [UART_PIN_CTS] = "CTS",
    };

    qbus_init(&p->uart, sizeof(p->uart), TYPE_UART_BUS, dev, "UART");
    pin_group_add_bus(dev, "UART", &uart_pin_protocol, uart_lines, BUS(&p->uart));
    p->uart.receive = uart_uart_receive;
    p->uart.rx_frame_ns = uart_rx_frame_ns;

    memory_region_init_io(&p->mmio, obj, &uart_io_ops, p, TYPE_TI_UART, UART_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->dsp_mmio, obj, &uart_dsp_io_ops, p, TYPE_TI_UART "-dsp", UART_IO_SIZE / 2);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->dsp_mmio);

    /* SPRU676 Figure 5: CLKIN_MPU and CLKIN_DSP run the TIPB side of the UART on each bus. */
    ti_tipb_port_init(&p->mpu_tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->mpu_tipb, dev, "TIPB_CK");
    ti_tipb_port_add_clock(&p->mpu_tipb, dev, "CLKIN_MPU");
    ti_tipb_port_init(&p->dsp_tipb, &p->dsp_mmio, &p->dsp_dbg);
    ti_tipb_port_add_clock(&p->dsp_tipb, dev, "CLKIN_DSP");
    ti_tipb_port_set_owner(&p->dsp_tipb, false);
    qdev_init_gpio_in_named(dev, uart_handle_mpu_lock, "MPU_LOCK", 1);
    qdev_init_gpio_in_named(dev, uart_handle_dsp_lock, "DSP_LOCK", 1);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(dev, "clk", uart_clock_update, p, ClockUpdate);
    qdev_init_gpio_in_named(dev, uart_handle_nreset, "NRESET", 1);
    qdev_init_gpio_out_named(dev, &p->txd, "TXD", 1);
    qdev_init_gpio_in_named(dev, uart_handle_rxd, "RXD", 1);
    qdev_init_gpio_out_named(dev, &p->rts, "RTS", 1);
    qdev_init_gpio_in_named(dev, uart_handle_cts, "CTS", 1);
    qdev_init_gpio_out_named(dev, &p->dtr, "DTR", 1);
    qdev_init_gpio_in_named(dev, uart_handle_dsr, "DSR", 1);

    fifo8_create(&p->rx_fifo, UART_FIFO_SIZE);
    fifo8_create(&p->tx_fifo, UART_FIFO_SIZE);
    p->tx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, uart_tx_timer, p);
    p->rx_timeout_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, uart_rx_timeout, p);
}

static void uart_realize(DeviceState *dev, Error **_errp) {
    TiUart *p = TI_UART(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_uart_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    debug_channel_init_device(&p->dsp_dbg, dev);
    debug_channel_attach_mr(&p->dsp_dbg, &p->dsp_mmio, 0);
    ti_tipb_port_realize(&p->mpu_tipb);
    ti_tipb_port_realize(&p->dsp_tipb);
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void uart_reset_hold(Object *obj, ResetType _type) {
    uart_reset(TI_UART(obj));
}

static void uart_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = uart_realize;
    RESETTABLE_CLASS(klass)->phases.hold = uart_reset_hold;
}

static const TypeInfo uart_types[] = {
    {
        .name = TYPE_TI_UART,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiUart),
        .instance_init = uart_init,
        .class_init = uart_class_init,
    },
};

DEFINE_TYPES(uart_types)
