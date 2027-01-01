/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "hw/core/hw-error.h"
#include "system/memory.h"
#include "qemu/error-report.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"

#include "regs-v2.h"
#include "hw/ifx/mod.h"
#include "qemu/fifo32.h"

#define TYPE_IFX_I2C    "ifx-i2c-v2"
OBJECT_DECLARE_SIMPLE_TYPE(IfxI2c, IFX_I2C)

#define I2C_ID_BASE 0xF057C000
#define FIFO_IO_SIZE        0x3FFF
#define FIFO_SIZE           8
#define I2C_DATA_SCL_PERIODS    8
#define I2C_ACK_SCL_PERIODS     1
#define I2C_BYTE_SCL_PERIODS    (I2C_DATA_SCL_PERIODS + I2C_ACK_SCL_PERIODS)

#define FIFO_ICR_MASK       (I2Cv2_ICR_BREQ_INT | I2Cv2_ICR_LBREQ_INT | I2Cv2_ICR_SREQ_INT | I2Cv2_ICR_LSREQ_INT)

typedef enum IfxI2cState {
    I2C_STATE_NONE,
    I2C_STATE_MASTER_TX,
    I2C_STATE_MASTER_RX,
    I2C_STATE_MASTER_RESTART,
} IfxI2cState;

enum {
    I2C_SINGLE_REQ_IRQ = 0,
    I2C_BURST_REQ_IRQ,
    I2C_ERROR_IRQ,
    I2C_PROTOCOL_IRQ,
};

struct IfxI2c {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;

    I2CBus *bus;
    QEMUTimer *timer;
    int64_t timer_remaining_ns;
    bool transfer_pending;

    IfxClc clc;
    IfxSrb srb;
    IfxSrbExt srb_proto;
    IfxSrbExt srb_err;

    IfxI2cState state;
    Fifo32 fifo;
    uint32_t tx_staging;
    bool tx_staging_valid;

    bool is_read;
    uint8_t addr;

    qemu_irq irq[4];
    bool busy;
    bool addr_is_sent;
    bool enddctrl_end;
    bool enddctrl_restart;
    uint32_t rx_total_bytes;
    uint32_t rx_bytes_in_fifo;
    bool rx_unbounded;
    bool rx_overflow_pending;
    bool rx_nack_pending;
    bool rx_packet_done;
    IfxI2cState rx_next_state;

    bool fifo_req;
    uint32_t tx_remaining;
    uint32_t rx_remaining;

    uint32_t runctrl;
    uint32_t fdivcfg;
    uint32_t fdivhighcfg;
    uint32_t addrcfg;
    uint32_t mrpsctrl;
    uint32_t fifocfg;
    uint32_t tpsctrl;
    uint32_t timcfg;
    uint32_t dma_control;
    uint32_t rpsstat;
    int dmac_clr;

    qemu_irq dmac_sreq;
    qemu_irq dmac_breq;
    qemu_irq dmac_lsreq;
    qemu_irq dmac_lbreq;

    qemu_irq gpio_scl;
    qemu_irq gpio_sda;
};

static void i2c_work(IfxI2c *p);
static void i2c_transfer_done(IfxI2c *p);
static void i2c_transfer_error(IfxI2c *p);

static inline bool i2c_is_running(IfxI2c *p) {
    return ifx_clc_is_enabled(&p->clc) && p->runctrl;
}

static int i2c_irq_router(void *opaque, int event_id) {
    switch (1 << event_id) {
        case I2Cv2_ISR_LSREQ_INT:
        case I2Cv2_ISR_SREQ_INT:
        case I2Cv2_ISR_LBREQ_INT:
            return I2C_SINGLE_REQ_IRQ;
        case I2Cv2_ISR_BREQ_INT:
            return I2C_BURST_REQ_IRQ;
        case I2Cv2_ISR_I2C_P_INT:
            return I2C_PROTOCOL_IRQ;
        case I2Cv2_ISR_I2C_ERR_INT:
            return I2C_ERROR_IRQ;
        default:
            hw_error("Unknown event id: %d\n", event_id);
    }
}

static inline uint32_t i2c_get_rx_align(IfxI2c *p) {
    return 1 << ((p->fifocfg & I2Cv2_FIFOCFG_RXFA) >> I2Cv2_FIFOCFG_RXFA_SHIFT);
}

static inline uint32_t i2c_get_tx_align(IfxI2c *p) {
    return 1 << ((p->fifocfg & I2Cv2_FIFOCFG_TXFA) >> I2Cv2_FIFOCFG_TXFA_SHIFT);
}

static inline uint32_t i2c_get_rx_burst_size(IfxI2c *p) {
    uint32_t bs = 1 << ((p->fifocfg & I2Cv2_FIFOCFG_RXBS) >> I2Cv2_FIFOCFG_RXBS_SHIFT);
    return bs * (4 / i2c_get_rx_align(p));
}

static uint32_t i2c_get_tx_burst_size(IfxI2c *p) {
    uint32_t bs = 1 << ((p->fifocfg & I2Cv2_FIFOCFG_TXBS) >> I2Cv2_FIFOCFG_TXBS_SHIFT);
    return bs * (4 / i2c_get_tx_align(p));
}

static void i2c_trigger_dma(IfxI2c *p) {
    uint32_t requests = p->dmac_clr ? 0 : ifx_srb_get_ris_dma(&p->srb) & FIFO_ICR_MASK;

    qemu_set_irq(p->dmac_sreq, (requests & I2Cv2_ISR_SREQ_INT) != 0);
    qemu_set_irq(p->dmac_breq, (requests & I2Cv2_ISR_BREQ_INT) != 0);
    qemu_set_irq(p->dmac_lsreq, (requests & I2Cv2_ISR_LSREQ_INT) != 0);
    qemu_set_irq(p->dmac_lbreq, (requests & I2Cv2_ISR_LBREQ_INT) != 0);
}

static void i2c_fifo_req(IfxI2c *p) {
    if (p->fifo_req)
        return;

    if (p->state == I2C_STATE_MASTER_TX) {
        uint32_t burst_req_size = i2c_get_tx_burst_size(p);
        uint32_t single_req_size = 4 / i2c_get_tx_align(p);
        uint32_t burst_req_count = burst_req_size / single_req_size;

        uint32_t tx_remaining = p->tx_remaining - MIN(p->tx_remaining, fifo32_num_used(&p->fifo) * single_req_size);
        if (!tx_remaining)
            return;
        if (tx_remaining >= burst_req_size && fifo32_num_free(&p->fifo) < burst_req_count)
            return;
        if (tx_remaining < burst_req_size && fifo32_num_free(&p->fifo) < 1)
            return;

        bool is_fc = (p->fifocfg & I2Cv2_FIFOCFG_TXFC) != 0;
        if (is_fc) {
            if (tx_remaining > burst_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_BREQ_INT);
            } else if (tx_remaining == burst_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_LBREQ_INT);
            } else if (tx_remaining > single_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_SREQ_INT);
            } else {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_LSREQ_INT);
            }
            p->fifo_req = true;
        } else {
            if (fifo32_num_free(&p->fifo) >= burst_req_count) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_BREQ_INT);
                p->fifo_req = true;
            }
        }

    } else if (p->state == I2C_STATE_MASTER_RX) {
        uint32_t burst_req_size = i2c_get_rx_burst_size(p);
        uint32_t single_req_size = 4 / i2c_get_rx_align(p);

        if (!p->rx_bytes_in_fifo)
            return;

        bool is_fc = (p->fifocfg & I2Cv2_FIFOCFG_RXFC) != 0;
        if (!is_fc || p->rx_unbounded) {
            if (p->rx_bytes_in_fifo >= burst_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_BREQ_INT);
            } else {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_SREQ_INT);
            }
        } else {
            uint32_t rx_pending = p->rx_remaining + p->rx_bytes_in_fifo;
            uint32_t pending_req_count = DIV_ROUND_UP(rx_pending, single_req_size);
            uint32_t burst_req_count = burst_req_size / single_req_size;

            if (rx_pending > burst_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_BREQ_INT);
            } else if (pending_req_count == burst_req_count) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_LBREQ_INT);
            } else if (rx_pending > single_req_size) {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_SREQ_INT);
            } else {
                ifx_srb_set_isr(&p->srb, I2Cv2_ISR_LSREQ_INT);
            }
        }

        p->fifo_req = true;
    }
}

static void i2c_fifo_clr_req(IfxI2c *p) {
    p->fifo_req = false;
}

static void i2c_rx_discard(IfxI2c *p) {
    fifo32_reset(&p->fifo);
    p->rx_bytes_in_fifo = 0;
}

static void i2c_fifo_reset(IfxI2c *p) {
    fifo32_reset(&p->fifo);
    p->tx_staging_valid = false;
}

static void i2c_kernel_reset(IfxI2c *p, IfxI2cState new_state) {
    p->state = new_state;
    p->addr_is_sent = false;
    p->tx_remaining = 0;
    p->rx_remaining = 0;
    p->rx_total_bytes = 0;
    p->rx_bytes_in_fifo = 0;
    p->rx_unbounded = false;
    p->rx_overflow_pending = false;
    p->rx_nack_pending = false;
    p->rx_packet_done = false;
    p->rx_next_state = I2C_STATE_NONE;
    p->enddctrl_end = false;
    p->enddctrl_restart = false;
    i2c_fifo_clr_req(p);
}

static void i2c_timer_reset(void *opaque) {
    IfxI2c *p = (IfxI2c *) opaque;
    p->transfer_pending = false;
    i2c_work(p);
}

static uint32_t i2c_get_baud_rate_hz(IfxI2c *p) {
    uint64_t kernel_clock_hz = ifx_clc_get_hz(&p->clc);
    uint64_t dec = (p->fdivcfg & I2Cv2_FDIVCFG_DEC) >> I2Cv2_FDIVCFG_DEC_SHIFT;
    uint64_t inc = (p->fdivcfg & I2Cv2_FDIVCFG_INC) >> I2Cv2_FDIVCFG_INC_SHIFT;

    if (kernel_clock_hz == 0)
        return 0;
    if (inc == 0)
        return 0;

    /* Normal/fast SCL period is (2 * DEC + 3 * INC) / INC kernel clock cycles. */
    uint64_t scl_period_cycles_x_inc = (2 * dec) + (3 * inc);
    return (kernel_clock_hz * inc) / scl_period_cycles_x_inc;
}

static uint32_t i2c_get_work_scl_periods(IfxI2c *p) {
    if (p->rx_nack_pending)
        return I2C_ACK_SCL_PERIODS;

    bool is_first_data = p->state == I2C_STATE_MASTER_RX && !p->rx_packet_done && p->rx_total_bytes == 0;
    bool is_end_requested = p->enddctrl_end || p->enddctrl_restart;
    if (is_first_data && !is_end_requested)
        return I2C_DATA_SCL_PERIODS;
    return I2C_BYTE_SCL_PERIODS;
}

static int64_t i2c_get_work_delay_ns(IfxI2c *p) {
    uint32_t baud_rate_hz = i2c_get_baud_rate_hz(p);

    if (baud_rate_hz == 0)
        return 0;

    return MAX(1, (int64_t) muldiv64_round_up(i2c_get_work_scl_periods(p), NANOSECONDS_PER_SECOND, baud_rate_hz));
}

static void i2c_timer_schedule(IfxI2c *p) {
    if (p->rx_nack_pending && timer_pending(p->timer))
        return;

    int64_t work_delay_ns = i2c_get_work_delay_ns(p);
    p->transfer_pending = true;
    p->timer_remaining_ns = 0;

    if (work_delay_ns == 0) {
        timer_del(p->timer);
        return;
    }

    timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + work_delay_ns);
}

static void i2c_fifo_write(IfxI2c *p, uint64_t value) {
    // if (p->state == I2C_STATE_MASTER_RX)
    //  hw_error("Wriring to FIFO in MASTER_RX is not allowed!");

    if (!fifo32_num_free(&p->fifo)) {
        if (!p->tx_staging_valid) {
            p->tx_staging = value;
            p->tx_staging_valid = true;
            i2c_timer_schedule(p);
            return;
        }

        DEBUG_LOG(&p->dbg, "TX FIFO overflow!\n");
        ifx_srb_ext_set_isr(&p->srb_err, I2Cv2_ERRIRQSS_TXF_OFL);
        return;
    }

    fifo32_push(&p->fifo, value);
    i2c_timer_schedule(p);
}

static void i2c_fifo_read(IfxI2c *p, uint64_t *value) {
    if (fifo32_is_empty(&p->fifo)) {
        DEBUG_LOG(&p->dbg, "RX FIFO underflow!\n");
        ifx_srb_ext_set_isr(&p->srb_err, I2Cv2_ERRIRQSS_RXF_UFL);
        if (p->state != I2C_STATE_NONE)
            i2c_transfer_error(p);
        return;
    }

    *value = fifo32_pop(&p->fifo);
    p->rx_bytes_in_fifo -= MIN(p->rx_bytes_in_fifo, 4 / i2c_get_rx_align(p));

    if (!p->rx_bytes_in_fifo)
        i2c_timer_schedule(p);
}

static bool i2c_tx_from_fifo(IfxI2c *p) {
    uint32_t align = i2c_get_tx_align(p);
    while (fifo32_num_used(&p->fifo) > 0) {
        uint32_t value = fifo32_pop(&p->fifo);
        if (p->tx_staging_valid) {
            fifo32_push(&p->fifo, p->tx_staging);
            p->tx_staging_valid = false;
        }

        uint32_t bytes_in_fifo_reg = MIN(4, p->tx_remaining);
        if (bytes_in_fifo_reg == 0)
            bytes_in_fifo_reg = 4; /* Real hardware consumes a full FIFO word. */

        for (uint32_t i = 0; i < bytes_in_fifo_reg; i += align) {
            uint8_t byte = (value >> (8 * i)) & 0xFF;
            if (p->tx_remaining > 0)
                p->tx_remaining--;

            if (!p->addr_is_sent) {
                p->addr_is_sent = true;
                p->addr = byte >> 1;
                p->is_read = (byte & 1) != 0;

                if (p->is_read) {
                    DEBUG_LOG(&p->dbg, "[START] %02X (read)\n", p->addr);
                } else {
                    DEBUG_LOG(&p->dbg, "[START] %02X (write)\n", p->addr);
                }

                if (i2c_start_transfer(p->bus, p->addr, p->is_read) != 0)
                    return false;

                if (p->enddctrl_end)
                    return true;

                if (p->enddctrl_restart)
                    return true;
            } else {
                DEBUG_LOG(&p->dbg, "TX: %02X\n", byte);
                if (i2c_send(p->bus, byte) != 0)
                    return false;

                if (p->enddctrl_end)
                    return true;

                if (p->enddctrl_restart)
                    return true;
            }
        }
    }
    return true;
}

static void i2c_rx_to_fifo(IfxI2c *p, uint32_t byte_limit) {
    uint32_t align = i2c_get_rx_align(p);
    uint32_t rx_remaining = p->rx_unbounded ? 4 / align : MIN(p->rx_remaining, i2c_get_rx_burst_size(p));
    rx_remaining = MIN(rx_remaining, byte_limit);

    if (fifo32_is_full(&p->fifo)) {
        ifx_srb_ext_set_isr(&p->srb_err, I2Cv2_ERRIRQSS_RXF_OFL);
        uint32_t request = ifx_srb_get_ris(&p->srb) & FIFO_ICR_MASK;
        ifx_srb_set_icr(&p->srb, request);
        i2c_fifo_reset(p);
        p->rx_bytes_in_fifo = 0;
        ifx_srb_set_isr(&p->srb, I2Cv2_ISR_LBREQ_INT);
        p->fifo_req = true;
        p->rx_overflow_pending = true;
        return;
    }

    uint32_t bytes_read = 0;
    while (bytes_read < rx_remaining && !fifo32_is_full(&p->fifo)) {
        uint32_t value = 0;
        uint32_t bytes_in_fifo_reg = MIN(4, rx_remaining - bytes_read);
        for (uint32_t i = 0; i < bytes_in_fifo_reg; i += align) {
            uint8_t byte = i2c_recv(p->bus);
            DEBUG_LOG(&p->dbg, "RX: %02X\n", byte);
            value |= byte << (8 * i);
            bytes_read++;

            if (p->enddctrl_end)
                break;
        }
        fifo32_push(&p->fifo, value);

        if (p->enddctrl_end)
            break;
    }

    if (!p->rx_unbounded)
        p->rx_remaining -= bytes_read;
    p->rx_total_bytes += bytes_read;
    p->rx_bytes_in_fifo += bytes_read;
}

static void i2c_start_tx(IfxI2c *p) {
    if (!i2c_is_running(p))
        return;

    if (p->state == I2C_STATE_MASTER_RX && p->rx_packet_done) {
        if (!fifo32_is_empty(&p->fifo) || p->fifo_req || p->enddctrl_end)
            return;

        IfxI2cState next_state = p->rx_next_state;
        i2c_kernel_reset(p, next_state);
    }

    if (p->state != I2C_STATE_MASTER_RESTART && p->state != I2C_STATE_NONE)
        return;

    if (p->tpsctrl > 0) {
        i2c_kernel_reset(p, I2C_STATE_MASTER_TX);
        p->tx_remaining = p->tpsctrl;

        i2c_fifo_req(p);
        p->tpsctrl = 0;

        i2c_timer_schedule(p);
    }
}

static void i2c_handle_enddctrl(IfxI2c *p, uint32_t value) {
    if (p->state == I2C_STATE_MASTER_RX && p->rx_packet_done) {
        if ((value & I2Cv2_ENDDCTRL_SETEND) && p->rx_next_state == I2C_STATE_MASTER_RESTART)
            p->enddctrl_end = true;
        i2c_timer_schedule(p);
        return;
    }

    if (p->state == I2C_STATE_MASTER_TX || p->state == I2C_STATE_MASTER_RX) {
        if ((value & I2Cv2_ENDDCTRL_SETEND))
            p->enddctrl_end = true;
        if ((value & I2Cv2_ENDDCTRL_SETRSC))
            p->enddctrl_restart = true;
    } else if (p->state == I2C_STATE_MASTER_RESTART) {
        if ((value & I2Cv2_ENDDCTRL_SETEND))
            p->enddctrl_end = true;
    }
    i2c_timer_schedule(p);
}

static void i2c_transfer_error(IfxI2c *p) {
    ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_TX_END);
    DEBUG_LOG(&p->dbg, "------ STOP ------\n");
    i2c_end_transfer(p->bus);
    i2c_fifo_reset(p);
    i2c_kernel_reset(p, I2C_STATE_NONE);
    i2c_timer_schedule(p);
}

static void i2c_transfer_done(IfxI2c *p) {
    p->rpsstat = p->rx_total_bytes;
    ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_TX_END);

    if (p->enddctrl_end) {
        DEBUG_LOG(&p->dbg, "------ STOP ------\n");
        i2c_end_transfer(p->bus);
        i2c_kernel_reset(p, I2C_STATE_NONE);
    } else if (p->enddctrl_restart) {
        i2c_kernel_reset(p, I2C_STATE_MASTER_RESTART);
    } else {
        if ((p->addrcfg & I2Cv2_ADDRCFG_SOPE)) {
            DEBUG_LOG(&p->dbg, "------ STOP ------\n");
            i2c_end_transfer(p->bus);
            i2c_kernel_reset(p, I2C_STATE_NONE);
        } else {
            i2c_kernel_reset(p, I2C_STATE_MASTER_RESTART);
        }
    }
    i2c_timer_schedule(p);
}

static void i2c_receive_done(IfxI2c *p) {
    p->rpsstat = p->rx_total_bytes;
    ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_TX_END);
    i2c_nack(p->bus);

    if (p->enddctrl_end) {
        DEBUG_LOG(&p->dbg, "------ STOP ------\n");
        i2c_end_transfer(p->bus);
        p->rx_next_state = I2C_STATE_NONE;
    } else if (p->enddctrl_restart) {
        p->rx_next_state = I2C_STATE_MASTER_RESTART;
    } else if (p->addrcfg & I2Cv2_ADDRCFG_SOPE) {
        DEBUG_LOG(&p->dbg, "------ STOP ------\n");
        i2c_end_transfer(p->bus);
        p->rx_next_state = I2C_STATE_NONE;
    } else {
        p->rx_next_state = I2C_STATE_MASTER_RESTART;
    }

    p->rx_packet_done = true;
    p->enddctrl_end = false;
    p->enddctrl_restart = false;
    i2c_timer_schedule(p);
}

static void i2c_receive_stop(IfxI2c *p) {
    ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_TX_END);
    DEBUG_LOG(&p->dbg, "------ STOP ------\n");
    i2c_end_transfer(p->bus);
    p->rx_next_state = I2C_STATE_NONE;
    p->enddctrl_end = false;
    i2c_timer_schedule(p);
}

static void i2c_work(IfxI2c *p) {
    if (!i2c_is_running(p))
        return;

    if (p->state == I2C_STATE_NONE) {
        if (p->tpsctrl > 0)
            i2c_start_tx(p);
    } else if (p->state == I2C_STATE_MASTER_TX) {
        if (!i2c_tx_from_fifo(p)) {
            DEBUG_LOG(&p->dbg, "NACK!\n");
            i2c_fifo_reset(p);
            if ((p->addrcfg & (I2Cv2_ADDRCFG_SONA | I2Cv2_ADDRCFG_SOPE)) != 0) {
                p->enddctrl_end = true;
            } else {
                p->enddctrl_restart = true;
            }
            ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_NACK);
            i2c_transfer_done(p);
            return;
        }

        if (p->enddctrl_restart) {
            i2c_fifo_reset(p);
            i2c_transfer_done(p);
            return;
        }

        if (p->enddctrl_end) {
            i2c_transfer_done(p);
            return;
        }

        i2c_fifo_req(p);

        if (p->tx_remaining == 0) {
            bool rx_flow_control = (p->fifocfg & I2Cv2_FIFOCFG_RXFC) != 0;

            if (p->is_read) {
                uint32_t packet_size = p->mrpsctrl;
                p->mrpsctrl = 0;
                p->rx_unbounded = !rx_flow_control || packet_size == 0;
                p->rx_remaining = p->rx_unbounded ? 0 : packet_size;
                p->state = I2C_STATE_MASTER_RX;
                ifx_srb_ext_set_isr(&p->srb_proto, I2Cv2_PIRQSS_RX);
                i2c_fifo_clr_req(p);
            } else {
                i2c_transfer_done(p);
            }
            i2c_timer_schedule(p);
        }
    } else if (p->state == I2C_STATE_MASTER_RX) {
        if (p->rx_packet_done) {
            if (p->enddctrl_end) {
                i2c_receive_stop(p);
                return;
            }
            if (!p->fifo_req && p->rx_bytes_in_fifo) {
                i2c_fifo_req(p);
                return;
            }
            i2c_start_tx(p);
            return;
        }
        if (p->rx_nack_pending) {
            p->rx_nack_pending = false;
            i2c_receive_done(p);
            return;
        }
        if (p->rx_overflow_pending) {
            if (!p->fifo_req)
                i2c_transfer_error(p);
            return;
        }
        if (p->enddctrl_restart) {
            i2c_rx_to_fifo(p, 1);
            if (p->rx_overflow_pending)
                return;
            i2c_receive_done(p);
            return;
        }
        if (p->enddctrl_end) {
            i2c_rx_to_fifo(p, 1);
            if (p->rx_overflow_pending)
                return;
            i2c_receive_done(p);
            return;
        }

        i2c_rx_to_fifo(p, i2c_get_rx_burst_size(p));
        if (p->rx_overflow_pending)
            return;

        p->rx_nack_pending = !p->rx_unbounded && p->rx_remaining == 0;
        i2c_fifo_req(p);
        if (p->rx_nack_pending || (p->fifocfg & I2Cv2_FIFOCFG_RXFC) == 0)
            i2c_timer_schedule(p);
    } else if (p->state == I2C_STATE_MASTER_RESTART) {
        if (p->enddctrl_end) {
            i2c_transfer_done(p);
        } else if (p->tpsctrl > 0) {
            i2c_start_tx(p);
        }
    }
}

static uint64_t i2c_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxI2c *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case I2Cv2_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case I2Cv2_ID:
            value = p->module_id;
            break;

        case I2Cv2_RUNCTRL:
            value = p->runctrl;
            break;

        case I2Cv2_ENDDCTRL:
            value = 0;
            break;

        case I2Cv2_FDIVCFG:
            value = p->fdivcfg;
            break;

        case I2Cv2_FDIVHIGHCFG:
            value = p->fdivhighcfg;
            break;

        case I2Cv2_ADDRCFG:
            value = p->addrcfg;
            break;

        case I2Cv2_BUSSTAT:
            if (p->state == I2C_STATE_MASTER_RX && p->rx_packet_done) {
                value = p->rx_next_state == I2C_STATE_NONE ?
                    I2Cv2_BUSSTAT_BS_FREE : I2Cv2_BUSSTAT_BS_BUSY_MASTER;
            } else if (p->state != I2C_STATE_NONE) {
                value = I2Cv2_BUSSTAT_BS_BUSY_MASTER;
            } else if (i2c_bus_busy(p->bus)) {
                value = I2Cv2_BUSSTAT_BS_BUSY_OTHER_MASTER;
            } else {
                value = I2Cv2_BUSSTAT_BS_FREE;
            }

            if (p->state == I2C_STATE_MASTER_RX && !p->rx_packet_done)
                value |= I2Cv2_BUSSTAT_RnW;
            break;

        case I2Cv2_MRPSCTRL:
            value = 0;
            break;

        case I2Cv2_FIFOCFG:
            value = p->fifocfg;
            break;

        case I2Cv2_RPSSTAT:
            value = p->rpsstat;
            break;

        case I2Cv2_TPSCTRL:
            value = 0;
            break;

        case I2Cv2_FFSSTAT:
            value = fifo32_num_used(&p->fifo);
            break;

        case I2Cv2_TIMCFG:
            value = p->timcfg;
            break;

        case I2Cv2_TXD ... (I2Cv2_TXD + FIFO_IO_SIZE):
            value = 0;
            break;

        case I2Cv2_RXD ... (I2Cv2_RXD + FIFO_IO_SIZE):
            i2c_fifo_read(p, &value);
            break;

        case I2Cv2_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case I2Cv2_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case I2Cv2_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        case I2Cv2_ICR:
        case I2Cv2_ISR:
            value = 0;
            break;

        case I2Cv2_PIRQSS:
            value = ifx_srb_ext_get_ris(&p->srb_proto);
            break;

        case I2Cv2_PIRQSM:
            value = ifx_srb_ext_get_imsc(&p->srb_proto);
            break;

        case I2Cv2_PIRQSC:
            value = 0;
            break;

        case I2Cv2_ERRIRQSS:
            value = ifx_srb_ext_get_mis(&p->srb_err);
            break;

        case I2Cv2_ERRIRQSM:
            value = ifx_srb_ext_get_imsc(&p->srb_err);
            break;

        case I2Cv2_ERRIRQSC:
            value = 0;
            break;

        case I2Cv2_DMAE:
            value = p->dma_control;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void i2c_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxI2c *p = opaque;

    switch (haddr) {
        case I2Cv2_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case I2Cv2_RUNCTRL:
            p->runctrl = value;
            if (!p->runctrl) {
                if (p->state == I2C_STATE_MASTER_RX || p->state == I2C_STATE_MASTER_TX || p->state == I2C_STATE_MASTER_RESTART) {
                    DEBUG_LOG(&p->dbg, "------ STOP ------\n");
                    i2c_end_transfer(p->bus);
                    i2c_kernel_reset(p, I2C_STATE_NONE);
                    i2c_fifo_reset(p);
                }
            }
            break;

        case I2Cv2_ENDDCTRL:
            i2c_handle_enddctrl(p, value);
            break;

        case I2Cv2_FDIVCFG:
            p->fdivcfg = value;
            break;

        case I2Cv2_FDIVHIGHCFG:
            p->fdivhighcfg = value;
            break;

        case I2Cv2_ADDRCFG:
            p->addrcfg = value;
            break;

        case I2Cv2_MRPSCTRL:
            p->rx_total_bytes = 0;
            p->mrpsctrl = value;
            break;

        case I2Cv2_FIFOCFG:
            p->fifocfg = value;
            break;

        case I2Cv2_TPSCTRL:
            p->tpsctrl = value;
            i2c_start_tx(p);
            break;

        case I2Cv2_TIMCFG:
            p->timcfg = value;
            break;

        case I2Cv2_TXD ... (I2Cv2_TXD + FIFO_IO_SIZE):
            i2c_fifo_write(p, value);
            break;

        case I2Cv2_IMSC:
            ifx_srb_set_imsc(&p->srb, value);
            break;

        case I2Cv2_ICR:
            value &= ~(I2Cv2_ICR_I2C_ERR_INT | I2Cv2_ICR_I2C_P_INT); // unclearable IRQ's
            ifx_srb_set_icr(&p->srb, value);
            break;

        case I2Cv2_ISR:
            ifx_srb_set_isr(&p->srb, value);
            break;

        case I2Cv2_PIRQSM:
            ifx_srb_ext_set_imsc(&p->srb_proto, value);
            break;

        case I2Cv2_PIRQSC:
            ifx_srb_ext_set_icr(&p->srb_proto, value);
            break;

        case I2Cv2_ERRIRQSM:
            ifx_srb_ext_set_imsc(&p->srb_err, value);
            break;

        case I2Cv2_ERRIRQSC:
            ifx_srb_ext_set_icr(&p->srb_err, value);
            break;

        case I2Cv2_DMAE:
            p->dma_control = value;
            ifx_srb_set_dmae(&p->srb, value);
            i2c_trigger_dma(p);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = i2c_io_read,
    .write          = i2c_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 4,
        .max_access_size    = 4
    }
};

static void i2c_handle_gpio_input(void *opaque, int id, int level) {
    // nothing
}

static void i2c_reset(DeviceState *dev);

static void i2c_handle_reset(void *opaque, int id, int level) {
    if (level)
        i2c_reset(DEVICE(opaque));
}

static void i2c_handle_dmac_clr(void *opaque, int id, int level) {
    IfxI2c *p = opaque;

    p->dmac_clr = level;
    if (level) {
        uint32_t request = ifx_srb_get_ris(&p->srb) & FIFO_ICR_MASK;

        ifx_srb_set_icr(&p->srb, request);
    }
    i2c_trigger_dma(p);
}

static void i2c_event_handler(void *opaque, uint32_t events, int level) {
    IfxI2c *p = opaque;

    i2c_trigger_dma(p);
    if (level == 0 && (events & FIFO_ICR_MASK) != 0) {
        if (p->state == I2C_STATE_MASTER_RX && (events & (I2Cv2_ICR_LSREQ_INT | I2Cv2_ICR_LBREQ_INT)) != 0)
            i2c_rx_discard(p);
        if (p->state == I2C_STATE_MASTER_RX || p->state == I2C_STATE_MASTER_TX) {
            i2c_fifo_clr_req(p);
            i2c_timer_schedule(p);
        }
    }
}

static void i2c_clock_changed(void *opaque) {
    IfxI2c *p = opaque;

    if (ifx_clc_get_hz(&p->clc) == 0) {
        ifx_clc_pause_timer(p->timer, &p->timer_remaining_ns);
        return;
    }

    bool is_resumed = ifx_clc_resume_timer(p->timer, &p->timer_remaining_ns);
    if (!is_resumed && p->transfer_pending && !timer_pending(p->timer))
        i2c_timer_schedule(p);
}

static void i2c_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxI2c *p = IFX_I2C(obj);
    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, i2c_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, TYPE_IFX_I2C, I2Cv2_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    /* I2C TX and RX share one DMA request on PMB8876. */
    qdev_init_gpio_in_named(dev, i2c_handle_dmac_clr, "DMAC_TX_CLR", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_sreq, "DMAC_TX_SREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_breq, "DMAC_TX_BREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_lsreq, "DMAC_TX_LSREQ", 1);
    qdev_init_gpio_out_named(dev, &p->dmac_lbreq, "DMAC_TX_LBREQ", 1);

    qdev_init_gpio_in_named(dev, i2c_handle_gpio_input, "SCL", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_scl, "SCL", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_gpio_input, "SDA", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_sda, "SDA", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_reset, "MODULE_RESET", 1);
}

static void i2c_realize(DeviceState *dev, Error **errp) {
    IfxI2c *p = IFX_I2C(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == I2C_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_i2cv2_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    p->bus = i2c_init_bus(dev, TYPE_IFX_I2C);
    static const char *const i2c_lines[I2C_PINS] = {
        [I2C_PIN_SCL] = "SCL",
        [I2C_PIN_SDA] = "SDA",
    };
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, i2c_lines, BUS(p->bus));

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    ifx_srb_init(&p->srb, p->irq, ARRAY_SIZE(p->irq));
    ifx_srb_set_irq_router(&p->srb, p, i2c_irq_router);
    ifx_srb_set_event_handler(&p->srb, p, i2c_event_handler);

    ifx_srb_ext_init(&p->srb_err, &p->srb, I2Cv2_ISR_I2C_ERR_INT);
    ifx_srb_ext_init(&p->srb_proto, &p->srb, I2Cv2_ISR_I2C_P_INT);

    fifo32_create(&p->fifo, FIFO_SIZE);

    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, i2c_timer_reset, p);
}

static void i2c_reset(DeviceState *dev) {
    IfxI2c *p = IFX_I2C(dev);

    timer_del(p->timer);
    if (p->state != I2C_STATE_NONE)
        i2c_end_transfer(p->bus);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    ifx_srb_reset(&p->srb);
    ifx_srb_ext_reset(&p->srb_proto);
    ifx_srb_ext_reset(&p->srb_err);
    ifx_srb_ext_set_imsc(&p->srb_proto, I2Cv2_PIRQSM_AM | I2Cv2_PIRQSM_GC | I2Cv2_PIRQSM_MC |
        I2Cv2_PIRQSM_AL | I2Cv2_PIRQSM_NACK | I2Cv2_PIRQSM_TX_END | I2Cv2_PIRQSM_RX);
    ifx_srb_ext_set_imsc(&p->srb_err,
        I2Cv2_ERRIRQSM_RXF_UFL | I2Cv2_ERRIRQSM_RXF_OFL | I2Cv2_ERRIRQSM_TXF_UFL | I2Cv2_ERRIRQSM_TXF_OFL);
    i2c_fifo_reset(p);

    p->transfer_pending = false;
    p->timer_remaining_ns = 0;
    p->is_read = false;
    p->addr = 0;
    p->busy = false;

    p->runctrl = 0;
    p->fdivcfg = 0;
    p->fdivhighcfg = 0;
    p->addrcfg = 0;
    p->mrpsctrl = 0;
    p->fifocfg = I2Cv2_FIFOCFG_RXBS_4_WORD | I2Cv2_FIFOCFG_TXBS_4_WORD;
    p->tpsctrl = 0;
    p->timcfg = 0;
    p->dma_control = 0;
    p->rpsstat = 0;
    p->dmac_clr = 0;

    i2c_kernel_reset(p, I2C_STATE_NONE);
    i2c_trigger_dma(p);
}

static const Property i2c_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxI2c, module_id, I2C_ID_BASE),
};

static void i2c_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, i2c_properties);
    device_class_set_legacy_reset(dc, i2c_reset);
    dc->realize = i2c_realize;
}

static const TypeInfo i2c_info = {
    .name           = TYPE_IFX_I2C,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxI2c),
    .instance_init  = i2c_init,
    .class_init     = i2c_class_init,
};

static void i2c_register_types(void) {
    type_register_static(&i2c_info);
}
type_init(i2c_register_types)
