/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/char/uart-bus.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/mod.h"
#include "qemu/fifo32.h"
#include "qemu/fifo8.h"
#include "qemu/host-utils.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_UART "qcom-uart"
OBJECT_DECLARE_SIMPLE_TYPE(QcomUart, QCOM_UART)

#define UART_FIFO_SIZE 512
#define UART_SAMPLES_PER_BIT 16
#define UART_STALE_CHAR_BITS 10
#define UART_SIM_CLK_TD8_DIVIDER 8
#define UART_SIM_CLK_FAST_DIVIDER 5

/* A word of the RX FIFO holds the character and, above it, its error bits of SR. */
#define UART_RX_ERRORS_SHIFT 8

struct QcomUart {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    QcomClockGate clock_gate;
    UARTBus uart;
    UARTBus card;
    Clock *clock;
    Clock *tcxo;
    Clock *card_clock;
    qemu_irq irq;
    qemu_irq tx_data;
    qemu_irq rfr_n;
    bool has_usim;

    bool is_tx_data_high;
    bool is_rx_data_high;
    bool is_cts_n_high;

    Fifo8 tx_fifo;
    QcomCycleTimer tx_delay;
    uint8_t tx_char;
    uint32_t tx_baud;
    bool is_tx_enabled;
    bool is_tx_busy;
    bool is_break_requested;
    bool is_sending_break;
    int64_t break_end_ns;

    Fifo32 rx_fifo;
    QcomCycleTimer stale_delay;
    QcomCycleTimer break_delay;
    uint32_t rx_shift;
    bool is_rx_shift_full;
    bool is_rx_enabled;
    bool is_receiving_break;
    bool is_rfr_asserted;

    uint32_t received_errors;
    uint32_t latched_status;
    uint32_t latched_interrupts;

    uint32_t mr1;
    uint32_t mr2;
    uint32_t csr;
    uint32_t imr;
    uint32_t ipr;
    uint32_t tfwr;
    uint32_t rfwr;
    uint32_t hcr;
    uint32_t mreg;
    uint32_t nreg;
    uint32_t dreg;
    uint32_t irda;
    uint32_t sim_cfg;
    uint32_t clk_en;
};

/* Cycles of the M/N counter per sample for every CSR value: 75 to 115200 baud at 1.8432 MHz. */
static const uint16_t uart_sample_cycles[] = {
    1536, 768, 384, 192, 96, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1,
};

static const uint8_t uart_stop_samples[] = { 9, 16, 25, 32 };

static hwaddr uart_get_clk_en_offset(QcomUart *p) {
    return p->has_usim ? UART_CLK_EN : UART_UART1_CLK_EN;
}

static bool uart_is_clocked(QcomUart *p) {
    return (p->clk_en & UART_CLK_EN_EN) && clock_get_hz(p->clock);
}

static bool uart_is_card_selected(QcomUart *p) {
    return p->sim_cfg & UART_SIM_CFG_SIM_SEL;
}

static bool uart_is_card_clock_running(QcomUart *p) {
    return uart_is_card_selected(p) && uart_is_clocked(p) && (p->sim_cfg & UART_SIM_CFG_SIM_CLK_ON);
}

static uint32_t uart_get_mn_hz(QcomUart *p) {
    uint32_t m = (p->mreg & UART_MREG_DATA) >> UART_MREG_DATA_SHIFT;
    uint32_t n_minus_m = (~p->nreg & UART_NREG_DATA) >> UART_NREG_DATA_SHIFT;

    if (!m || !uart_is_clocked(p))
        return 0;
    return muldiv64(clock_get_hz(uart_is_card_selected(p) ? p->tcxo : p->clock), m, m + n_minus_m);
}

static uint32_t uart_get_tx_sample_cycles(QcomUart *p) {
    return uart_sample_cycles[(p->csr & UART_CSR_TX_CLK_SEL) >> UART_CSR_TX_CLK_SEL_SHIFT];
}

static uint32_t uart_get_rx_sample_cycles(QcomUart *p) {
    return uart_sample_cycles[(p->csr & UART_CSR_RX_CLK_SEL) >> UART_CSR_RX_CLK_SEL_SHIFT];
}

static uint32_t uart_get_char_bits(QcomUart *p) {
    return 5 + ((p->mr2 & UART_MR2_BITS_PER_CHAR) >> UART_MR2_BITS_PER_CHAR_SHIFT);
}

static uint32_t uart_get_stop_samples(QcomUart *p) {
    if (uart_is_card_selected(p)) {
        uint32_t stop_bits = (p->sim_cfg & UART_SIM_CFG_SIM_STOP_BIT_LEN) >> UART_SIM_CFG_SIM_STOP_BIT_LEN_SHIFT;

        return stop_bits * UART_SAMPLES_PER_BIT;
    }
    return uart_stop_samples[(p->mr2 & UART_MR2_STOP_BIT_LEN) >> UART_MR2_STOP_BIT_LEN_SHIFT];
}

static uint32_t uart_get_frame_samples(QcomUart *p) {
    uint32_t start_bits = 1;
    uint32_t parity_bits = (p->mr2 & UART_MR2_PARITY_MODE) != UART_MR2_PARITY_MODE_NONE;

    return (start_bits + uart_get_char_bits(p) + parity_bits) * UART_SAMPLES_PER_BIT + uart_get_stop_samples(p);
}

static uint32_t uart_get_stale_timeout(QcomUart *p) {
    uint32_t low = (p->ipr & UART_IPR_STALE_TIMEOUT_LSB) >> UART_IPR_STALE_TIMEOUT_LSB_SHIFT;
    uint32_t high = (p->ipr & UART_IPR_STALE_TIMEOUT_MSB) >> UART_IPR_STALE_TIMEOUT_MSB_SHIFT;

    return (high << 5) | low;
}

static uint32_t uart_get_auto_rfr_level(QcomUart *p) {
    uint32_t low = (p->mr1 & UART_MR1_AUTO_RFR_LEVEL0) >> UART_MR1_AUTO_RFR_LEVEL0_SHIFT;
    uint32_t high = (p->mr1 & UART_MR1_AUTO_RFR_LEVEL1) >> UART_MR1_AUTO_RFR_LEVEL1_SHIFT;

    return (high << 6) | low;
}

static bool uart_is_rfr_n_high(QcomUart *p) {
    if (p->mr1 & UART_MR1_RX_RDY_CTL)
        return fifo32_num_used(&p->rx_fifo) >= uart_get_auto_rfr_level(p);
    return !p->is_rfr_asserted;
}

static bool uart_is_loopback(QcomUart *p) {
    return (p->irda & UART_IRDA_IRDA_EN) && (p->irda & UART_IRDA_IRDA_LOOPBACK);
}

static uint32_t uart_get_status(QcomUart *p) {
    uint32_t status = p->latched_status;

    if (!fifo32_is_empty(&p->rx_fifo))
        status |= UART_SR_RXRDY;
    if (fifo32_is_full(&p->rx_fifo))
        status |= UART_SR_RXFULL;
    if (!fifo8_is_full(&p->tx_fifo))
        status |= UART_SR_TXRDY;
    if (fifo8_is_empty(&p->tx_fifo) && !p->is_tx_busy)
        status |= UART_SR_TXEMT;

    if (p->mr2 & UART_MR2_ERROR_MODE) {
        status |= p->received_errors;
    } else if (!fifo32_is_empty(&p->rx_fifo)) {
        status |= fifo32_peek(&p->rx_fifo) >> UART_RX_ERRORS_SHIFT;
    }
    return status;
}

static uint32_t uart_get_interrupts(QcomUart *p) {
    uint32_t interrupts = p->latched_interrupts;

    if (fifo8_num_used(&p->tx_fifo) <= (p->tfwr & UART_TFWR_TFW))
        interrupts |= UART_ISR_TXLEV;
    if (fifo32_num_used(&p->rx_fifo) > (p->rfwr & UART_RFWR_RFW))
        interrupts |= UART_ISR_RXLEV;
    if (p->latched_status & UART_SR_HUNT_CHAR)
        interrupts |= UART_ISR_RXHUNT;
    if (p->is_cts_n_high)
        interrupts |= UART_ISR_CURRENT_CTS;
    return interrupts;
}

static void uart_update_outputs(QcomUart *p) {
    qemu_set_irq(p->irq, (uart_get_interrupts(p) & p->imr & ~UART_IMR_CURRENT_CTS) != 0);

    if (uart_is_card_selected(p)) {
        qemu_set_irq(p->tx_data, p->is_sending_break ? PIN_NET_LOW : PIN_NET_RELEASED);
        qemu_set_irq(p->rfr_n, !uart_is_card_clock_running(p) && (p->sim_cfg & UART_SIM_CFG_SIM_CLK_STOP_HIGH));
    } else {
        qemu_set_irq(p->tx_data, !p->is_sending_break);
        qemu_set_irq(p->rfr_n, uart_is_rfr_n_high(p));
    }
}

static void uart_update_card_clock(QcomUart *p) {
    uint32_t divider = p->sim_cfg & UART_SIM_CFG_SIM_CLK_TD8_SEL ? UART_SIM_CLK_TD8_DIVIDER : UART_SIM_CLK_FAST_DIVIDER;

    clock_update_hz(p->card_clock, uart_is_card_clock_running(p) ? clock_get_hz(p->tcxo) / divider : 0);
}

static void uart_start_tx(QcomUart *p, int64_t start_ns) {
    if (!p->is_tx_enabled || p->is_tx_busy || p->is_sending_break)
        return;
    if (fifo8_is_empty(&p->tx_fifo)) {
        p->is_sending_break = p->is_break_requested;
        return;
    }

    uint32_t mn_hz = uart_get_mn_hz(p);
    if (!mn_hz || ((p->mr1 & UART_MR1_CTS_CTL) && p->is_cts_n_high))
        return;

    uint32_t sample_cycles = uart_get_tx_sample_cycles(p);
    p->tx_char = fifo8_pop(&p->tx_fifo) & MAKE_64BIT_MASK(0, uart_get_char_bits(p));
    p->tx_baud = mn_hz / (sample_cycles * UART_SAMPLES_PER_BIT);
    p->is_tx_busy = true;
    qcom_cycle_timer_start(&p->tx_delay, MAX(start_ns, p->break_end_ns), uart_get_frame_samples(p) * sample_cycles,
        mn_hz);
}

static void uart_start_stale_delay(QcomUart *p, int64_t start_ns) {
    uint32_t bits = uart_get_stale_timeout(p) * UART_STALE_CHAR_BITS;

    if (!bits)
        return;
    qcom_cycle_timer_start(&p->stale_delay, start_ns, bits * UART_SAMPLES_PER_BIT * uart_get_rx_sample_cycles(p),
        uart_get_mn_hz(p));
}

static void uart_receive_char(QcomUart *p, uint8_t value, uint32_t errors, int64_t end_ns) {
    if (!p->is_rx_enabled)
        return;
    if (p->is_rx_shift_full) {
        p->latched_status |= UART_SR_UART_OVERRUN;
        return;
    }

    uint32_t word = value | (errors << UART_RX_ERRORS_SHIFT);
    p->received_errors |= errors;
    if (value == (p->hcr & UART_HCR_DATA))
        p->latched_status |= UART_SR_HUNT_CHAR;
    if (fifo32_is_full(&p->rx_fifo)) {
        p->rx_shift = word;
        p->is_rx_shift_full = true;
        return;
    }

    fifo32_push(&p->rx_fifo, word);
    if ((p->ipr & UART_IPR_RXSTALE_LAST) || fifo32_num_used(&p->rx_fifo) == 1)
        uart_start_stale_delay(p, end_ns);
}

static void uart_receive_frame(QcomUart *p, uint8_t byte, uint32_t baud, int64_t end_ns) {
    uint32_t rx_baud = uart_get_mn_hz(p) / (uart_get_rx_sample_cycles(p) * UART_SAMPLES_PER_BIT);
    if (!rx_baud)
        return;

    uint32_t errors = uart_is_baud_compatible(rx_baud, baud) ? 0 : UART_SR_PAR_FRAME_ERR;
    uart_receive_char(p, byte & MAKE_64BIT_MASK(0, uart_get_char_bits(p)), errors, end_ns);
}

/* The registers hold the logical value, the line may carry it inverted and with the most significant bit first. */
static uint8_t uart_convert_card_byte(QcomUart *p, uint8_t value) {
    if (p->sim_cfg & UART_SIM_CFG_INV_D)
        value = ~value;
    return p->sim_cfg & UART_SIM_CFG_SWAP_D ? revbit8(value) : value;
}

/* The transmitter and the receiver share the data line of the card. */
static void uart_send_char_to_card(QcomUart *p, int64_t end_ns) {
    if (!(p->sim_cfg & UART_SIM_CFG_MASK_RX))
        uart_receive_char(p, p->tx_char, 0, end_ns);
    uart_bus_send(&p->card, uart_convert_card_byte(p, p->tx_char), p->tx_baud, end_ns);
}

static void uart_send_char(QcomUart *p, int64_t end_ns) {
    uart_bus_send(&p->uart, p->tx_char, p->tx_baud, end_ns);
    if (uart_is_loopback(p))
        uart_receive_frame(p, p->tx_char, p->tx_baud, end_ns);
}

static void uart_handle_tx_timer(void *opaque) {
    QcomUart *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (p->is_tx_busy && p->tx_delay.end_ns <= now_ns) {
        int64_t end_ns = p->tx_delay.end_ns;

        qcom_cycle_timer_stop(&p->tx_delay);
        p->is_tx_busy = false;
        if (uart_is_card_selected(p)) {
            uart_send_char_to_card(p, end_ns);
        } else {
            uart_send_char(p, end_ns);
        }
        uart_start_tx(p, end_ns);
    }
    uart_update_outputs(p);
}

static void uart_handle_stale_timer(void *opaque) {
    QcomUart *p = opaque;

    qcom_cycle_timer_stop(&p->stale_delay);
    if (fifo32_num_used(&p->rx_fifo) <= (p->rfwr & UART_RFWR_RFW))
        p->latched_interrupts |= UART_ISR_RXSTALE;
    uart_update_outputs(p);
}

static void uart_handle_break_timer(void *opaque) {
    QcomUart *p = opaque;
    int64_t end_ns = p->break_delay.end_ns;

    qcom_cycle_timer_stop(&p->break_delay);
    p->is_receiving_break = true;
    p->latched_interrupts |= UART_ISR_RXBREAK;
    uart_receive_char(p, 0, UART_SR_RX_BREAK, end_ns);
    uart_update_outputs(p);
}

/*
 * A device on the UART bus sends its characters as transactions and holds the line high between them. Without one the
 * level of RX_DATA counts, and an open pin is low because of its pull-down.
 */
static bool uart_is_rx_line_low(QcomUart *p) {
    if (uart_is_card_selected(p))
        return !p->is_tx_data_high && !(p->sim_cfg & UART_SIM_CFG_MASK_RX);
    return !p->is_rx_data_high && QTAILQ_EMPTY(&BUS(&p->uart)->children) && !(p->irda & UART_IRDA_IRDA_EN);
}

static void uart_update_break(QcomUart *p) {
    if (!p->is_rx_enabled || !uart_is_rx_line_low(p)) {
        qcom_cycle_timer_stop(&p->break_delay);
        if (p->is_receiving_break && p->is_rx_enabled)
            p->latched_interrupts |= UART_ISR_RXBREAK;
        p->is_receiving_break = false;
        return;
    }
    if (p->is_receiving_break || p->break_delay.is_running)
        return;
    qcom_cycle_timer_start(&p->break_delay, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL),
        uart_get_frame_samples(p) * uart_get_rx_sample_cycles(p), uart_get_mn_hz(p));
}

static uint8_t uart_read_rx_fifo(QcomUart *p) {
    if (fifo32_is_empty(&p->rx_fifo))
        return 0;

    uint8_t value = fifo32_pop(&p->rx_fifo);
    if (p->is_rx_shift_full) {
        fifo32_push(&p->rx_fifo, p->rx_shift);
        p->is_rx_shift_full = false;
    }

    p->latched_interrupts &= ~UART_ISR_RXSTALE;
    qcom_cycle_timer_stop(&p->stale_delay);
    if (!fifo32_is_empty(&p->rx_fifo))
        uart_start_stale_delay(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    uart_update_outputs(p);
    uart_bus_accept_input(&p->uart);
    return value;
}

static void uart_write_tx_fifo(QcomUart *p, uint8_t value) {
    if (fifo8_is_full(&p->tx_fifo))
        return;
    fifo8_push(&p->tx_fifo, value);
    uart_start_tx(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    uart_update_outputs(p);
}

static void uart_reset_receiver(QcomUart *p) {
    p->is_rx_enabled = false;
    p->is_rx_shift_full = false;
    p->is_receiving_break = false;
    p->received_errors = 0;
    p->latched_status = 0;
    p->latched_interrupts &= ~(UART_ISR_RXSTALE | UART_ISR_RXBREAK);
    fifo32_reset(&p->rx_fifo);
    qcom_cycle_timer_stop(&p->stale_delay);
    qcom_cycle_timer_stop(&p->break_delay);
}

static void uart_reset_transmitter(QcomUart *p) {
    p->is_tx_enabled = false;
    p->is_tx_busy = false;
    p->is_break_requested = false;
    p->is_sending_break = false;
    p->break_end_ns = 0;
    fifo8_reset(&p->tx_fifo);
    qcom_cycle_timer_stop(&p->tx_delay);
}

/* The line stays high for at least one bit after a break. */
static void uart_stop_break(QcomUart *p) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint32_t mn_hz = uart_get_mn_hz(p);

    if (p->is_sending_break && mn_hz) {
        uint32_t bit_cycles = uart_get_tx_sample_cycles(p) * UART_SAMPLES_PER_BIT;
        p->break_end_ns = now_ns + muldiv64(bit_cycles, NANOSECONDS_PER_SECOND, mn_hz);
    }
    p->is_break_requested = false;
    p->is_sending_break = false;
    uart_start_tx(p, now_ns);
}

static void uart_execute_channel_command(QcomUart *p, uint32_t command) {
    switch (command) {
        case UART_CR_CHANNEL_COMMAND_RESET_RX:
            uart_reset_receiver(p);
            break;
        case UART_CR_CHANNEL_COMMAND_RESET_TX:
            uart_reset_transmitter(p);
            break;
        case UART_CR_CHANNEL_COMMAND_RESET_ERROR:
            p->received_errors = 0;
            p->latched_status = 0;
            break;
        case UART_CR_CHANNEL_COMMAND_RESET_BREAK_INT:
            p->latched_interrupts &= ~UART_ISR_RXBREAK;
            break;
        case UART_CR_CHANNEL_COMMAND_START_BREAK:
            p->is_break_requested = p->is_tx_enabled;
            uart_start_tx(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            break;
        case UART_CR_CHANNEL_COMMAND_STOP_BREAK:
            uart_stop_break(p);
            break;
        case UART_CR_CHANNEL_COMMAND_RESET_CTS_N:
            p->latched_interrupts &= ~UART_ISR_DELTA_CTS;
            break;
        case UART_CR_CHANNEL_COMMAND_SET_RFR_N:
            p->is_rfr_asserted = true;
            break;
        case UART_CR_CHANNEL_COMMAND_RESET_RFR_N:
            p->is_rfr_asserted = false;
            break;
        default:
            break;
    }
}

static void uart_write_command(QcomUart *p, uint32_t value) {
    uart_execute_channel_command(p, value & UART_CR_CHANNEL_COMMAND);

    if (value & UART_CR_RX_DISABLE) {
        p->is_rx_enabled = false;
    } else if (value & UART_CR_RX_EN) {
        p->is_rx_enabled = true;
    }
    uart_update_break(p);

    if (value & UART_CR_TX_DISABLE) {
        p->is_tx_enabled = false;
    } else if (value & UART_CR_TX_EN) {
        p->is_tx_enabled = true;
        uart_start_tx(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
    uart_update_outputs(p);
}

static void uart_update_rate(QcomUart *p) {
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint32_t mn_hz = uart_get_mn_hz(p);

    qcom_cycle_timer_set_hz(&p->tx_delay, now_ns, mn_hz);
    qcom_cycle_timer_set_hz(&p->stale_delay, now_ns, mn_hz);
    qcom_cycle_timer_set_hz(&p->break_delay, now_ns, mn_hz);
    uart_start_tx(p, now_ns);
    uart_update_outputs(p);
    uart_bus_accept_input(&p->uart);
}

static void uart_update_clock(QcomUart *p) {
    qcom_clock_gate_set_open(&p->clock_gate, uart_is_clocked(p));
    uart_update_card_clock(p);
    uart_update_rate(p);
}

static void uart_clock_update(void *opaque, ClockEvent _event) {
    QcomUart *p = opaque;

    if (DEVICE(p)->realized)
        uart_update_clock(p);
}

static uint64_t uart_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomUart *p = opaque;

    if (addr == uart_get_clk_en_offset(p))
        return p->clk_en;

    switch (addr) {
        case UART_MR1:
            return p->mr1;
        case UART_MR2:
            return p->mr2;
        case UART_CSR:
            return p->csr;
        case UART_SR:
            return uart_get_status(p);
        case UART_RF:
            return uart_read_rx_fifo(p);
        case UART_IMR:
            return p->imr;
        case UART_ISR:
            return uart_get_interrupts(p);
        case UART_MISR:
            return uart_get_interrupts(p) & p->imr;
        case UART_IPR:
            return p->ipr;
        case UART_TFWR:
            return p->tfwr;
        case UART_RFWR:
            return p->rfwr;
        case UART_HCR:
            return p->hcr;
        case UART_MREG:
            return p->mreg;
        case UART_NREG:
            return p->nreg;
        case UART_DREG:
            return p->dreg;
        case UART_IRDA:
            return p->irda;
        case UART_SIM_CFG:
            return p->sim_cfg;
        default:
            return 0;
    }
}

static void uart_write_sim_cfg(QcomUart *p, uint32_t value) {
    p->sim_cfg = value;
    uart_update_card_clock(p);
    uart_update_break(p);
    uart_update_rate(p);
}

static void uart_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomUart *p = opaque;

    if (addr == uart_get_clk_en_offset(p)) {
        p->clk_en = value;
        uart_update_clock(p);
        return;
    }

    switch (addr) {
        case UART_MR1:
            p->mr1 = value;
            uart_start_tx(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            uart_update_outputs(p);
            break;
        case UART_MR2:
            p->mr2 = value;
            break;
        case UART_CSR:
            p->csr = value;
            break;
        case UART_TF:
            uart_write_tx_fifo(p, value);
            break;
        case UART_CR:
            uart_write_command(p, value);
            break;
        case UART_IMR:
            p->imr = value;
            uart_update_outputs(p);
            break;
        case UART_IPR:
            p->ipr = value;
            break;
        case UART_TFWR:
            p->tfwr = value;
            uart_update_outputs(p);
            break;
        case UART_RFWR:
            p->rfwr = value;
            uart_update_outputs(p);
            break;
        case UART_HCR:
            p->hcr = value;
            break;
        case UART_MREG:
            p->mreg = value;
            uart_update_rate(p);
            break;
        case UART_NREG:
            p->nreg = value;
            uart_update_rate(p);
            break;
        case UART_DREG:
            p->dreg = value;
            break;
        case UART_IRDA:
            p->irda = value;
            uart_update_break(p);
            uart_update_outputs(p);
            break;
        case UART_SIM_CFG:
            uart_write_sim_cfg(p, value);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps uart_io_ops = {
    .read = uart_io_read,
    .write = uart_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static int64_t uart_rx_frame_ns(DeviceState *dev) {
    QcomUart *p = QCOM_UART(dev);
    uint32_t mn_hz = uart_get_mn_hz(p);

    if (!mn_hz || (p->is_rx_enabled && fifo32_is_full(&p->rx_fifo)))
        return 0;
    return muldiv64(uart_get_frame_samples(p) * uart_get_rx_sample_cycles(p), NANOSECONDS_PER_SECOND, mn_hz);
}

static void uart_receive(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    QcomUart *p = QCOM_UART(dev);

    if (uart_is_loopback(p) || uart_is_card_selected(p))
        return;
    uart_receive_frame(p, byte, baud, frame_end_ns);
    uart_update_outputs(p);
}

static void uart_receive_from_card(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    QcomUart *p = QCOM_UART(dev);

    if (!uart_is_card_selected(p) || (p->sim_cfg & UART_SIM_CFG_MASK_RX))
        return;
    uart_receive_frame(p, uart_convert_card_byte(p, byte), baud, frame_end_ns);
    uart_update_outputs(p);
}

/* The line carries the data of the card in both directions. */
static void uart_handle_tx_data(void *opaque, int _n, int level) {
    QcomUart *p = opaque;

    p->is_tx_data_high = level;
    uart_update_break(p);
    uart_update_outputs(p);
}

static void uart_handle_rx_data(void *opaque, int _n, int level) {
    QcomUart *p = opaque;

    p->is_rx_data_high = level;
    uart_update_break(p);
    uart_update_outputs(p);
}

static void uart_handle_cts_n(void *opaque, int _n, int level) {
    QcomUart *p = opaque;
    bool is_high = level;

    if (is_high == p->is_cts_n_high)
        return;
    p->is_cts_n_high = is_high;
    if (uart_is_clocked(p))
        p->latched_interrupts |= UART_ISR_DELTA_CTS;
    uart_start_tx(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    uart_update_outputs(p);
}

static void uart_init(Object *obj) {
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TX_DATA",
        [UART_PIN_RXD] = "RX_DATA",
        [UART_PIN_RTS] = "RFR_N",
        [UART_PIN_CTS] = "CTS_N",
    };
    static const char *const card_lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_CONTROLLER] = "TX_DATA" };
    QcomUart *p = QCOM_UART(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &uart_io_ops, p, TYPE_QCOM_UART, UART_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clock = qdev_init_clock_in(dev, "UART_CLK", uart_clock_update, p, ClockUpdate);
    p->tcxo = qdev_init_clock_in(dev, "TCXO", uart_clock_update, p, ClockUpdate);
    p->card_clock = qdev_init_clock_out(dev, "RFR_N");

    qbus_init(&p->uart, sizeof(p->uart), TYPE_UART_BUS, dev, "UART");
    p->uart.rx_frame_ns = uart_rx_frame_ns;
    p->uart.receive = uart_receive;
    pin_group_add_bus(dev, "UART", &uart_pin_protocol, uart_lines, BUS(&p->uart));
    qbus_init(&p->card, sizeof(p->card), TYPE_UART_BUS, dev, "CARD");
    p->card.receive = uart_receive_from_card;
    pin_group_add_bus(dev, "CARD", &uart_single_wire_pin_protocol, card_lines, BUS(&p->card));

    qdev_init_gpio_out_named(dev, &p->tx_data, "TX_DATA", 1);
    qdev_init_gpio_out_named(dev, &p->rfr_n, "RFR_N", 1);
    qdev_init_gpio_in_named(dev, uart_handle_tx_data, "TX_DATA", 1);
    qdev_init_gpio_in_named(dev, uart_handle_rx_data, "RX_DATA", 1);
    qdev_init_gpio_in_named(dev, uart_handle_cts_n, "CTS_N", 1);
    p->is_tx_data_high = true;
    p->is_rx_data_high = true;

    fifo8_create(&p->tx_fifo, UART_FIFO_SIZE);
    fifo32_create(&p->rx_fifo, UART_FIFO_SIZE);
    qcom_cycle_timer_init(&p->tx_delay, uart_handle_tx_timer, p);
    qcom_cycle_timer_init(&p->stale_delay, uart_handle_stale_timer, p);
    qcom_cycle_timer_init(&p->break_delay, uart_handle_break_timer, p);
}

static void uart_realize(DeviceState *dev, Error **_errp) {
    QcomUart *p = QCOM_UART(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_uart_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, uart_get_clk_en_offset(p));
}

static void uart_finalize(Object *obj) {
    QcomUart *p = QCOM_UART(obj);

    qcom_cycle_timer_destroy(&p->tx_delay);
    qcom_cycle_timer_destroy(&p->stale_delay);
    qcom_cycle_timer_destroy(&p->break_delay);
    fifo8_destroy(&p->tx_fifo);
    fifo32_destroy(&p->rx_fifo);
}

static void uart_reset(DeviceState *dev) {
    QcomUart *p = QCOM_UART(dev);

    uart_reset_receiver(p);
    uart_reset_transmitter(p);
    p->is_rfr_asserted = false;
    p->latched_interrupts = 0;
    p->mr1 = 0;
    p->mr2 = 0;
    p->csr = 0;
    p->imr = 0;
    p->ipr = 0;
    p->tfwr = 0;
    p->rfwr = 0;
    p->hcr = 0;
    p->mreg = 0;
    p->nreg = 0;
    p->dreg = 0;
    p->irda = 0;
    p->sim_cfg = 0;
    p->clk_en = 0;
    uart_update_clock(p);
}

static const Property uart_properties[] = {
    DEFINE_PROP_BOOL("has-usim", QcomUart, has_usim, false),
};

static void uart_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, uart_properties);
    dc->realize = uart_realize;
    device_class_set_legacy_reset(dc, uart_reset);
}

static const TypeInfo uart_types[] = {
    {
        .name = TYPE_QCOM_UART,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomUart),
        .instance_init = uart_init,
        .instance_finalize = uart_finalize,
        .class_init = uart_class_init,
    },
};

DEFINE_TYPES(uart_types)
