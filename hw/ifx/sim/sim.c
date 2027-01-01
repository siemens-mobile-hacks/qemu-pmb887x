/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/fifo8.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qapi/error.h"

#include "regs.h"
#include "hw/ifx/mod.h"
#include "sim.h"

#define SIM_ID_BASE 0xF000C000
#define SIM_IRQ_MASK (SIM_IMSC_ERR | SIM_IMSC_IN | SIM_IMSC_OK)
#define SIM_EVENT_ENABLE_MASK ( \
    SIM_IRQEN_ENOKINT | \
    SIM_IRQEN_ENPAR | \
    SIM_IRQEN_ENOVR | \
    SIM_IRQEN_ENT0END | \
    SIM_IRQEN_ENCHTIMER | \
    SIM_IRQEN_ENBWTTIMER | \
    SIM_IRQEN_UNK6 \
)
#define SIM_CON_MASK 0xFFFF
#define SIM_T0_TX_FIFO_SIZE 16

#define SIM_BRF_RESET 0x5D
#define SIM_RXSPC_RESET 0x28
#define SIM_CHTIMER_RESET 0x2580
#define SIM_BWT_RESET 0x3C0B

#define SIM_CLOCK_DIVIDER 4
#define SIM_CLOCKS_PER_BRF_ETU 4
#define SIM_CHARACTER_ETU 12

enum {
    SIM_IRQ_ERR,
    SIM_IRQ_IN,
    SIM_IRQ_OK,
    SIM_IRQ_COUNT,
};

enum SimT0State {
    SIM_T0_STATE_IDLE,
    SIM_T0_STATE_HEADER,
    SIM_T0_STATE_PROCEDURE,
    SIM_T0_STATE_TX_DATA,
    SIM_T0_STATE_RX_DATA,
    SIM_T0_STATE_SW1,
    SIM_T0_STATE_SW2,
};

struct IfxSim {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    qemu_irq irq[SIM_IRQ_COUNT];

    IfxClc clc;
    IfxSrb srb;
    UARTBus card_bus;
    QEMUTimer *tx_timer;
    QEMUTimer *character_timer;
    int64_t tx_remaining_ns;
    int64_t character_remaining_ns;
    Fifo8 t0_tx_fifo;

    uint32_t con;
    uint32_t brf;
    uint32_t stat;
    uint32_t irqen;
    uint32_t rxspc;
    uint32_t txspc;
    uint32_t chtimer;
    uint32_t unk3c;
    uint32_t unk40;
    uint32_t bwt;
    uint32_t txb;
    uint32_t rxb;
    uint32_t ins;
    uint32_t p3;
    uint32_t sw1;
    uint32_t sw2;

    bool tx_pending;
    bool rx_pending;
    bool cc_io_input;
    bool dmac_tx_clr;
    bool dmac_rx_clr;
    bool dma_event_pending;
    bool dma_event_last;
    enum SimT0State t0_state;
    uint16_t t0_header_size;
    uint16_t t0_data_size;
    uint16_t t0_data_transferred;
    uint16_t t0_chunk_remaining;

    qemu_irq cc_rst;
    qemu_irq cc_io;
    Clock *cc_clk;
    qemu_irq dmac_tx_breq;
    qemu_irq dmac_rx_breq;
    qemu_irq dmac_tx_lbreq;
    qemu_irq dmac_rx_lbreq;
};

static bool sim_is_uart_running(IfxSim *p) {
    return ifx_clc_get_hz(&p->clc) != 0 &&
        (p->con & (SIM_CON_SIMEN | SIM_CON_UARTON)) == (SIM_CON_SIMEN | SIM_CON_UARTON);
}

static uint32_t sim_get_clock_hz(IfxSim *p) {
    return ifx_clc_get_hz(&p->clc) / SIM_CLOCK_DIVIDER;
}

static uint32_t sim_get_baud(IfxSim *p) {
    return p->brf ? sim_get_clock_hz(p) / (SIM_CLOCKS_PER_BRF_ETU * p->brf) : 0;
}

static int64_t sim_etu_to_ns(IfxSim *p, uint64_t etu) {
    return muldiv64(etu * SIM_CLOCKS_PER_BRF_ETU * p->brf, NANOSECONDS_PER_SECOND, sim_get_clock_hz(p));
}

static bool sim_is_t0_running(IfxSim *p) {
    return sim_is_uart_running(p) && (p->con & (SIM_CON_SIMT0 | SIM_CON_SIMRST)) == (SIM_CON_SIMT0 | SIM_CON_SIMRST);
}

static void sim_set_dma_request(IfxSim *p, bool request, bool last) {
    qemu_set_irq(p->dmac_tx_breq, request && !last);
    qemu_set_irq(p->dmac_rx_breq, request && !last);
    qemu_set_irq(p->dmac_tx_lbreq, request && last);
    qemu_set_irq(p->dmac_rx_lbreq, request && last);
}

static void sim_update_dma_request(IfxSim *p) {
    bool request = !p->dmac_tx_clr && !p->dmac_rx_clr && p->dma_event_pending;

    sim_set_dma_request(p, request, p->dma_event_last);
}

static void sim_update_outputs(IfxSim *p) {
    bool enabled = (p->con & SIM_CON_SIMEN) != 0;
    qemu_set_irq(p->cc_rst, enabled && (p->con & SIM_CON_SIMRST) != 0);
    clock_update_hz(p->cc_clk, enabled && (p->con & SIM_CON_SIMON) != 0 ? sim_get_clock_hz(p) : 0);
    qemu_set_irq(p->cc_io, enabled && (p->con & SIM_CON_SIMIOL) != 0);
}

static void sim_raise_status(IfxSim *p, uint32_t status) {
    p->stat |= status;

    if ((status & SIM_STAT_UARTOK) && (p->irqen & SIM_IRQEN_ENOKINT))
        ifx_srb_set_isr(&p->srb, SIM_ISR_OK);
    if ((status & SIM_STAT_PARINT) && (p->irqen & SIM_IRQEN_ENPAR))
        ifx_srb_set_isr(&p->srb, SIM_ISR_ERR);
    if ((status & SIM_STAT_OVRRUN) && (p->irqen & SIM_IRQEN_ENOVR))
        ifx_srb_set_isr(&p->srb, SIM_ISR_ERR);
    if ((status & SIM_STAT_T0END) && (p->irqen & SIM_IRQEN_ENT0END))
        ifx_srb_set_isr(&p->srb, SIM_ISR_ERR);
    if ((status & SIM_STAT_CHTIMEOUT) && (p->irqen & SIM_IRQEN_ENCHTIMER))
        ifx_srb_set_isr(&p->srb, SIM_ISR_ERR);
}

static void sim_t0_character_ready(IfxSim *p, bool last) {
    p->dma_event_last = last;
    p->dma_event_pending = (ifx_srb_get_dmae(&p->srb) & SIM_DMAE_OK) != 0;
    sim_raise_status(p, SIM_STAT_UARTOK);
    sim_update_dma_request(p);
}

static void sim_t0_transmitter_ready(IfxSim *p) {
    bool sends_data = p->t0_state == SIM_T0_STATE_TX_DATA;

    if (p->tx_pending || (p->t0_state != SIM_T0_STATE_HEADER && !sends_data))
        return;
    sim_t0_character_ready(p, sends_data && p->t0_data_size - p->t0_data_transferred == 1);
}

static void sim_update_character_timer(IfxSim *p) {
    bool character_timer_enabled = (
        sim_is_t0_running(p) &&
        (p->t0_state == SIM_T0_STATE_PROCEDURE || p->t0_state == SIM_T0_STATE_RX_DATA ||
            p->t0_state == SIM_T0_STATE_SW1 || p->t0_state == SIM_T0_STATE_SW2) &&
        (p->con & SIM_CON_RPTOFF) == 0 &&
        p->chtimer != 0 &&
        p->brf != 0 &&
        sim_get_clock_hz(p) != 0
    );
    timer_del(p->character_timer);
    if (!character_timer_enabled)
        return;

    timer_mod(p->character_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + sim_etu_to_ns(p, p->chtimer));
}

static void sim_character_timeout(void *opaque) {
    IfxSim *p = opaque;
    sim_raise_status(p, SIM_STAT_CHTIMEOUT);
}

static void sim_t0_reset(IfxSim *p, bool start) {
    timer_del(p->tx_timer);
    timer_del(p->character_timer);
    p->tx_remaining_ns = 0;
    p->character_remaining_ns = 0;
    fifo8_reset(&p->t0_tx_fifo);
    p->tx_pending = false;
    p->rx_pending = false;
    p->t0_state = start ? SIM_T0_STATE_HEADER : SIM_T0_STATE_IDLE;
    p->t0_header_size = 0;
    p->t0_data_size = 0;
    p->t0_data_transferred = 0;
    p->t0_chunk_remaining = 0;
    p->dma_event_pending = false;
    p->dma_event_last = false;
    sim_update_dma_request(p);
}

static void sim_t0_finish(IfxSim *p) {
    DEBUG_LOG(&p->dbg, "T=0 complete: SW=%02X%02X\n", p->sw1, p->sw2);
    timer_del(p->character_timer);
    p->t0_state = SIM_T0_STATE_HEADER;
    p->t0_header_size = 0;
    p->t0_data_size = 0;
    p->t0_data_transferred = 0;
    p->t0_chunk_remaining = 0;
    sim_raise_status(p, SIM_STAT_T0END);
}

static void sim_t0_receive(IfxSim *p, uint8_t value) {
    uint8_t instruction = p->ins & SIM_INS_INS;
    timer_del(p->character_timer);

    switch (p->t0_state) {
        case SIM_T0_STATE_PROCEDURE:
            if (value == ISO7816_T0_NULL_BYTE) {
                sim_update_character_timer(p);
                return;
            }
            if (value == instruction || value == (uint8_t) (~instruction)) {
                uint16_t remaining = p->t0_data_size - p->t0_data_transferred;
                p->t0_chunk_remaining = value == instruction ? remaining : MIN(remaining, 1);
                p->t0_state = (p->ins & SIM_INS_INSDIR) ? SIM_T0_STATE_RX_DATA : SIM_T0_STATE_TX_DATA;
                DEBUG_LOG(&p->dbg, "T=0 procedure: %02X, %s %u byte(s)\n", value,
                    (p->ins & SIM_INS_INSDIR) ? "receive" : "transmit", p->t0_chunk_remaining);
                sim_t0_transmitter_ready(p);
                sim_update_character_timer(p);
                return;
            }
            p->sw1 = value;
            p->t0_state = SIM_T0_STATE_SW2;
            sim_update_character_timer(p);
            return;
        case SIM_T0_STATE_RX_DATA: {
            if (p->rx_pending)
                sim_raise_status(p, SIM_STAT_OVRRUN);
            p->rxb = value;
            p->rx_pending = true;
            p->t0_data_transferred++;
            p->t0_chunk_remaining--;
            bool last = p->t0_data_transferred == p->t0_data_size;
            if (last) {
                p->t0_state = SIM_T0_STATE_SW1;
            } else if (p->t0_chunk_remaining == 0) {
                p->t0_state = SIM_T0_STATE_PROCEDURE;
            }
            sim_t0_character_ready(p, last);
            sim_update_character_timer(p);
            return;
        }
        case SIM_T0_STATE_SW1:
            if (value == ISO7816_T0_NULL_BYTE) {
                sim_update_character_timer(p);
                return;
            }
            p->sw1 = value;
            p->t0_state = SIM_T0_STATE_SW2;
            sim_update_character_timer(p);
            return;
        case SIM_T0_STATE_SW2:
            p->sw2 = value;
            sim_t0_finish(p);
            return;
        default:
            sim_raise_status(p, SIM_STAT_OVRRUN);
            return;
    }
}

static void sim_receive(DeviceState *dev, uint8_t value, uint32_t baud, int64_t _frame_end_ns) {
    IfxSim *p = IFX_SIM(dev);

    if (!sim_is_uart_running(p))
        return;
    if (!uart_is_baud_compatible(sim_get_baud(p), baud)) {
        DEBUG_LOG(&p->dbg, "character at %u baud, the receiver runs at %u\n", baud, sim_get_baud(p));
        sim_raise_status(p, SIM_STAT_PARINT);
        return;
    }
    if (sim_is_t0_running(p)) {
        sim_t0_receive(p, value);
        return;
    }

    if (p->rx_pending) {
        sim_raise_status(p, SIM_STAT_OVRRUN);
        return;
    }

    p->rxb = value;
    p->rx_pending = true;
    sim_raise_status(p, SIM_STAT_UARTOK);
}

static void sim_transmit(IfxSim *p, uint8_t value) {
    uint32_t baud = sim_get_baud(p);

    if (baud)
        uart_bus_send(&p->card_bus, value, baud, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void sim_t0_tx_advance(IfxSim *p) {
    if (p->t0_state == SIM_T0_STATE_HEADER) {
        p->t0_header_size++;
        if (p->t0_header_size == ISO7816_HEADER_SIZE) {
            p->t0_state = SIM_T0_STATE_PROCEDURE;
            p->t0_data_size = p->p3 ? p->p3 : ISO7816_MAX_DATA_SIZE;
            DEBUG_LOG(&p->dbg, "T=0 header sent: INS=%02X, P3=%u\n", p->ins & SIM_INS_INS, p->t0_data_size);
        }
    } else if (p->t0_state == SIM_T0_STATE_TX_DATA) {
        p->t0_data_transferred++;
        p->t0_chunk_remaining--;
        if (p->t0_data_transferred == p->t0_data_size)
            p->t0_state = SIM_T0_STATE_SW1;
        else if (p->t0_chunk_remaining == 0)
            p->t0_state = SIM_T0_STATE_PROCEDURE;
    }
}

static void sim_schedule_tx(IfxSim *p) {
    if (sim_get_clock_hz(p) == 0)
        return;
    int64_t character_ns = sim_etu_to_ns(p, SIM_CHARACTER_ETU + p->txspc);
    timer_mod(p->tx_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + character_ns);
}

static void sim_tx_complete(void *opaque) {
    IfxSim *p = opaque;

    if (!fifo8_is_empty(&p->t0_tx_fifo)) {
        sim_transmit(p, fifo8_pop(&p->t0_tx_fifo));
        sim_t0_tx_advance(p);
        if (!fifo8_is_empty(&p->t0_tx_fifo)) {
            sim_schedule_tx(p);
        } else {
            p->tx_pending = false;
            sim_t0_transmitter_ready(p);
            sim_update_character_timer(p);
        }
        return;
    }

    p->tx_pending = false;
    sim_transmit(p, p->txb);
    sim_raise_status(p, SIM_STAT_UARTOK);
}

static void sim_t0_write_txb(IfxSim *p, uint8_t value) {
    if (fifo8_is_full(&p->t0_tx_fifo)) {
        sim_raise_status(p, SIM_STAT_OVRRUN);
        return;
    }
    if (p->t0_state != SIM_T0_STATE_HEADER && p->t0_state != SIM_T0_STATE_TX_DATA) {
        sim_raise_status(p, SIM_STAT_OVRRUN);
        return;
    }

    p->txb = value;
    fifo8_push(&p->t0_tx_fifo, value);

    if (!p->tx_pending) {
        p->tx_pending = true;
        sim_schedule_tx(p);
    }
}

static void sim_write_txb(IfxSim *p, uint8_t value) {
    if (!sim_is_uart_running(p))
        return;
    if (sim_is_t0_running(p)) {
        sim_t0_write_txb(p, value);
        return;
    }

    if (p->tx_pending) {
        sim_raise_status(p, SIM_STAT_OVRRUN);
        return;
    }

    p->txb = value;
    p->tx_pending = true;
    sim_schedule_tx(p);
}

static uint64_t sim_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxSim *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case SIM_CLC:
            value = ifx_clc_get(&p->clc);
            break;
        case SIM_ID:
            value = p->module_id;
            break;
        case SIM_CON:
            value = p->con;
            break;
        case SIM_BRF:
            value = p->brf;
            break;
        case SIM_STAT:
            value = p->stat;
            break;
        case SIM_IRQEN:
            value = p->irqen;
            break;
        case SIM_RXSPC:
            value = p->rxspc;
            break;
        case SIM_TXSPC:
            value = p->txspc;
            break;
        case SIM_CHTIMER:
            value = p->chtimer;
            break;
        case SIM_UNK3C:
            value = p->unk3c;
            break;
        case SIM_UNK40:
            value = p->unk40;
            break;
        case SIM_BWT:
            value = p->bwt;
            break;
        case SIM_TXB:
            value = p->txb;
            break;
        case SIM_RXB:
            value = p->rxb;
            p->rx_pending = false;
            break;
        case SIM_INS:
            value = p->ins;
            break;
        case SIM_P3:
            value = p->p3;
            break;
        case SIM_SW1:
            value = p->sw1;
            break;
        case SIM_SW2:
            value = p->sw2;
            break;
        case SIM_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;
        case SIM_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;
        case SIM_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;
        case SIM_ICR:
        case SIM_ISR:
            break;
        case SIM_DMAE:
            value = ifx_srb_get_dmae(&p->srb);
            break;
        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            return 0;
    }

    return value;
}

static void sim_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxSim *p = opaque;

    switch (haddr) {
        case SIM_CLC:
            ifx_clc_set(&p->clc, value);
            if (!ifx_clc_is_enabled(&p->clc))
                sim_t0_reset(p, false);
            sim_update_dma_request(p);
            break;
        case SIM_CON: {
            bool was_t0_running = sim_is_t0_running(p);
            p->con = value & SIM_CON_MASK;
            if (!sim_is_uart_running(p)) {
                sim_t0_reset(p, false);
            } else {
                bool is_t0_running = sim_is_t0_running(p);
                if (!was_t0_running && is_t0_running) {
                    sim_t0_reset(p, true);
                } else if (was_t0_running && !is_t0_running) {
                    sim_t0_reset(p, false);
                }
            }
            sim_update_outputs(p);
            sim_update_dma_request(p);
            break;
        }
        case SIM_BRF:
            p->brf = value & SIM_BRF_BRF;
            sim_update_character_timer(p);
            break;
        case SIM_IRQEN:
            p->irqen = value & SIM_EVENT_ENABLE_MASK;
            break;
        case SIM_RXSPC:
            p->rxspc = value & SIM_RXSPC_RXSPC;
            break;
        case SIM_TXSPC:
            p->txspc = value & SIM_TXSPC_TXSPC;
            break;
        case SIM_CHTIMER:
            p->chtimer = value & SIM_CHTIMER_CHTIMER;
            sim_update_character_timer(p);
            break;
        case SIM_UNK3C:
            p->unk3c = value & SIM_UNK3C_VALUE;
            break;
        case SIM_UNK40:
            p->unk40 = value & SIM_UNK40_VALUE;
            break;
        case SIM_BWT:
            p->bwt = value & SIM_BWT_BWT;
            break;
        case SIM_TXB:
            sim_write_txb(p, value);
            break;
        case SIM_INS:
            p->ins = value & (SIM_INS_INS | SIM_INS_INSDIR);
            if (sim_is_t0_running(p))
                sim_t0_transmitter_ready(p);
            break;
        case SIM_P3:
            p->p3 = value & SIM_P3_P3;
            break;
        case SIM_SW1:
            p->sw1 = value & SIM_SW1_SW1;
            break;
        case SIM_SW2:
            p->sw2 = value & SIM_SW2_SW2;
            break;
        case SIM_IMSC:
            ifx_srb_set_imsc(&p->srb, value & SIM_IRQ_MASK);
            break;
        case SIM_ICR:
            ifx_srb_set_icr(&p->srb, value & SIM_IRQ_MASK);
            if ((value & SIM_ICR_ERR))
                p->stat &= ~(SIM_STAT_PARINT | SIM_STAT_OVRRUN | SIM_STAT_T0END | SIM_STAT_CHTIMEOUT);
            break;
        case SIM_ISR:
            ifx_srb_set_isr(&p->srb, value & SIM_IRQ_MASK);
            break;
        case SIM_DMAE: {
            ifx_srb_set_dmae(&p->srb, value & SIM_DMAE_OK);
            if ((value & SIM_DMAE_OK) == 0)
                p->dma_event_pending = false;
            sim_update_dma_request(p);
            break;
        }
        case SIM_ID:
        case SIM_STAT:
        case SIM_RXB:
        case SIM_RIS:
        case SIM_MIS:
            break;
        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps sim_io_ops = {
    .read = sim_io_read,
    .write = sim_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void sim_handle_cc_io(void *opaque, int id, int level) {
    IfxSim *p = opaque;
    p->cc_io_input = level != 0;
}

static void sim_handle_dmac_tx_clr(void *opaque, int id, int level) {
    IfxSim *p = opaque;
    p->dmac_tx_clr = level != 0;
    if (level)
        ifx_srb_set_icr(&p->srb, SIM_ICR_OK);
    sim_update_dma_request(p);
}

static void sim_handle_dmac_rx_clr(void *opaque, int id, int level) {
    IfxSim *p = opaque;
    p->dmac_rx_clr = level != 0;
    if (level)
        ifx_srb_set_icr(&p->srb, SIM_ICR_OK);
    sim_update_dma_request(p);
}

static void sim_event_handler(void *opaque, uint32_t events, int level) {
    IfxSim *p = opaque;
    if (!(events & SIM_RIS_OK))
        return;
    if (!level) {
        p->stat &= ~SIM_STAT_UARTOK;
        p->dma_event_pending = false;
        p->dma_event_last = false;
    } else if ((ifx_srb_get_dmae(&p->srb) & SIM_DMAE_OK) != 0) {
        p->dma_event_pending = true;
    }
    sim_update_dma_request(p);
}

static void sim_clock_update(void *opaque) {
    IfxSim *p = opaque;
    sim_update_outputs(p);
    if (sim_get_clock_hz(p) == 0) {
        ifx_clc_pause_timer(p->tx_timer, &p->tx_remaining_ns);
        ifx_clc_pause_timer(p->character_timer, &p->character_remaining_ns);
        return;
    }

    ifx_clc_resume_timer(p->character_timer, &p->character_remaining_ns);
    bool is_tx_resumed = ifx_clc_resume_timer(p->tx_timer, &p->tx_remaining_ns);
    if (!is_tx_resumed && p->tx_pending && !timer_pending(p->tx_timer))
        sim_schedule_tx(p);
}

static void sim_reset(DeviceState *dev);

static void sim_handle_reset(void *opaque, int _line, int level) {
    if (level)
        sim_reset(DEVICE(opaque));
}

static void sim_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxSim *p = IFX_SIM(obj);
    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, sim_clock_update, p);

    memory_region_init_io(&p->mmio, obj, &sim_io_ops, p, TYPE_IFX_SIM, SIM_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (size_t i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    const char *card_lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_CONTROLLER] = "CC_IO" };
    qbus_init(&p->card_bus, sizeof(p->card_bus), TYPE_UART_BUS, dev, "CARD");
    p->card_bus.receive = sim_receive;
    pin_group_add_bus(dev, "CARD", &uart_single_wire_pin_protocol, card_lines, BUS(&p->card_bus));
    qdev_init_gpio_in_named(dev, sim_handle_cc_io, "CC_IO", 1);
    qdev_init_gpio_out_named(dev, &p->cc_io, "CC_IO", 1);
    qdev_init_gpio_out_named(dev, &p->cc_rst, "CC_RST", 1);
    p->cc_clk = qdev_init_clock_out(dev, "CC_CLK");

    qdev_init_gpio_in_named(dev, sim_handle_dmac_tx_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_breq, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_tx_lbreq, "DMAC_TX_LBREQ", 1);
    qdev_init_gpio_in_named(dev, sim_handle_dmac_rx_clr, "DMAC_RX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_breq, "DMAC_RX_BREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_rx_lbreq, "DMAC_RX_LBREQ", 1);
    qdev_init_gpio_in_named(dev, sim_handle_reset, "MODULE_RESET", 1);
}

static void sim_realize(DeviceState *dev, Error **errp) {
    IfxSim *p = IFX_SIM(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == SIM_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_sim_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    ifx_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));
    ifx_srb_set_event_handler(&p->srb, p, sim_event_handler);
    p->tx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sim_tx_complete, p);
    p->character_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sim_character_timeout, p);
    fifo8_create(&p->t0_tx_fifo, SIM_T0_TX_FIFO_SIZE);
}

static void sim_reset(DeviceState *dev) {
    IfxSim *p = IFX_SIM(dev);

    timer_del(p->tx_timer);
    timer_del(p->character_timer);
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_srb_reset(&p->srb);

    p->con = 0;
    p->brf = SIM_BRF_RESET;
    p->stat = 0;
    p->irqen = 0;
    p->rxspc = SIM_RXSPC_RESET;
    p->txspc = 0;
    p->chtimer = SIM_CHTIMER_RESET;
    p->unk3c = 0;
    p->unk40 = 0;
    p->bwt = SIM_BWT_RESET;
    p->txb = 0;
    p->rxb = 0;
    p->ins = 0;
    p->p3 = 0;
    p->sw1 = 0;
    p->sw2 = 0;
    p->tx_pending = false;
    p->tx_remaining_ns = 0;
    p->character_remaining_ns = 0;
    p->rx_pending = false;
    p->cc_io_input = false;
    p->dmac_tx_clr = false;
    p->dmac_rx_clr = false;
    p->dma_event_pending = false;
    p->dma_event_last = false;
    p->t0_state = SIM_T0_STATE_IDLE;
    p->t0_header_size = 0;
    p->t0_data_size = 0;
    p->t0_data_transferred = 0;
    p->t0_chunk_remaining = 0;
    fifo8_reset(&p->t0_tx_fifo);

    sim_set_dma_request(p, false, false);
    sim_update_outputs(p);
}

static void sim_finalize(Object *obj) {
    IfxSim *p = IFX_SIM(obj);
    if (p->tx_timer)
        timer_free(p->tx_timer);
    if (p->character_timer)
        timer_free(p->character_timer);
    if (p->t0_tx_fifo.data)
        fifo8_destroy(&p->t0_tx_fifo);
}

static const Property sim_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxSim, module_id, SIM_ID_BASE),
};

static void sim_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *device_class = DEVICE_CLASS(klass);
    device_class_set_props(device_class, sim_properties);
    device_class_set_legacy_reset(device_class, sim_reset);
    device_class->realize = sim_realize;
}

static const TypeInfo sim_info = {
    .name = TYPE_IFX_SIM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxSim),
    .instance_init = sim_init,
    .instance_finalize = sim_finalize,
    .class_init = sim_class_init,
};

static void sim_register_types(void) {
    type_register_static(&sim_info);
}
type_init(sim_register_types)
