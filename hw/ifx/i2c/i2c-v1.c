/*
 * I2C
 * */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "cpu.h"
#include "qemu/error-report.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"

#define TYPE_PMB887X_I2C    "pmb887x-i2c-v1"
OBJECT_DECLARE_SIMPLE_TYPE(pmb887x_i2c_t, PMB887X_I2C);

#define FIFO_SIZE 4
#define I2C_BYTE_BITS 9
#define I2C_RTB_BYTES 4
#define I2C_RECIPROCAL_DIVIDER 4
#define I2C_FRACTIONAL_DIVIDER 1024

enum {
    I2C_STATE_NONE,
    I2C_STATE_TX,
    I2C_STATE_TX_DONE,
    I2C_STATE_RX,
    I2C_STATE_RX_DONE,
    I2C_STATE_END,
};

enum {
    I2C_SINGLE_REQ_IRQ = 0,
    I2C_BURST_REQ_IRQ,
    I2C_ERROR_IRQ,
    I2C_PROTOCOL_IRQ,
};

struct pmb887x_i2c_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    I2CBus *bus;

    pmb887x_clc_reg_t clc;

    int state;

    QEMUTimer *timer;
    qemu_irq irq[3];
    pmb887x_src_reg_t end_src;
    pmb887x_src_reg_t proto_src;
    pmb887x_src_reg_t data_src;

    bool nack_received;
    uint32_t trx_cnt;
    uint32_t wcycle;

    uint32_t rtb;
    uint32_t buscon;
    uint32_t syscon;
    uint32_t pisel;

    qemu_irq gpio_scl;
    qemu_irq gpio_sda;
};

static bool i2c_is_running(pmb887x_i2c_t *p) {
    return pmb887x_clc_is_enabled(&p->clc) &&
        (p->syscon & I2Cv1_SYSCON_MOD) == I2Cv1_SYSCON_MOD_MASTER;
}

static void i2c_update_syscon(pmb887x_i2c_t *p, uint32_t value) {
    if ((p->syscon & I2Cv1_SYSCON_IRQD) && !(value & I2Cv1_SYSCON_IRQD)) {
        DEBUG_LOG(&p->dbg, "reset IRQD\n");
        pmb887x_src_update(&p->data_src, 0, MOD_SRC_CLRR);
    }
    if (!(p->syscon & I2Cv1_SYSCON_IRQD) && (value & I2Cv1_SYSCON_IRQD))
        DEBUG_LOG(&p->dbg, "set IRQD\n");

    if ((p->syscon & I2Cv1_SYSCON_IRQE) && !(value & I2Cv1_SYSCON_IRQE)) {
        DEBUG_LOG(&p->dbg, "reset IRQE\n");
        pmb887x_src_update(&p->end_src, 0, MOD_SRC_CLRR);
    }
    if (!(p->syscon & I2Cv1_SYSCON_IRQE) && (value & I2Cv1_SYSCON_IRQE))
        DEBUG_LOG(&p->dbg, "set IRQE\n");

    if ((p->syscon & I2Cv1_SYSCON_RSC) && !(value & I2Cv1_SYSCON_RSC))
        DEBUG_LOG(&p->dbg, "reset ***RSC***\n");
    if (!(p->syscon & I2Cv1_SYSCON_RSC) && (value & I2Cv1_SYSCON_RSC))
        DEBUG_LOG(&p->dbg, "set ***RSC***\n");

    if ((p->syscon & I2Cv1_SYSCON_BUM) && !(value & I2Cv1_SYSCON_BUM))
        DEBUG_LOG(&p->dbg, "reset ***BUM***\n");
    if (!(p->syscon & I2Cv1_SYSCON_BUM) && (value & I2Cv1_SYSCON_BUM))
        DEBUG_LOG(&p->dbg, "set ***BUM***\n");

    if ((p->syscon & I2Cv1_SYSCON_TRX) && !(value & I2Cv1_SYSCON_TRX))
        DEBUG_LOG(&p->dbg, "reset ***TRX***\n");
    if (!(p->syscon & I2Cv1_SYSCON_TRX) && (value & I2Cv1_SYSCON_TRX))
        DEBUG_LOG(&p->dbg, "set ***TRX***\n");

    if (!(p->syscon & I2Cv1_SYSCON_IRQD) && (value & I2Cv1_SYSCON_IRQD))
        pmb887x_src_update(&p->data_src, 0, MOD_SRC_SETR);

    if ((p->syscon & I2Cv1_SYSCON_IRQP) && !(value & I2Cv1_SYSCON_IRQP))
        pmb887x_src_update(&p->proto_src, 0, MOD_SRC_CLRR);
    if (!(p->syscon & I2Cv1_SYSCON_IRQP) && (value & I2Cv1_SYSCON_IRQP))
        pmb887x_src_update(&p->proto_src, 0, MOD_SRC_SETR);

    if (!(p->syscon & I2Cv1_SYSCON_IRQE) && (value & I2Cv1_SYSCON_IRQE))
        pmb887x_src_update(&p->end_src, 0, MOD_SRC_SETR);

    uint32_t mode = value & I2Cv1_SYSCON_MOD;
    if (mode != I2Cv1_SYSCON_MOD_DISABLED && mode != I2Cv1_SYSCON_MOD_MASTER)
        DEBUG_UNIMP(&p->dbg, "mode %u is not supported\n", (mode >> I2Cv1_SYSCON_MOD_SHIFT));
    if ((value & (I2Cv1_SYSCON_WMEN | I2Cv1_SYSCON_RMEN)))
        DEBUG_UNIMP(&p->dbg, "read/write mirrors are not supported\n");
    if ((value & I2Cv1_SYSCON_SLA))
        DEBUG_UNIMP(&p->dbg, "slave selection is not supported\n");
    if ((value & I2Cv1_SYSCON_M10))
        DEBUG_UNIMP(&p->dbg, "10-bit addressing is not supported\n");

    p->syscon = value;

    if ((p->syscon & I2Cv1_SYSCON_MOD) != I2Cv1_SYSCON_MOD_MASTER) {
        timer_del(p->timer);
        p->state = I2C_STATE_NONE;
        p->nack_received = false;
        p->trx_cnt = 0;
        p->wcycle = 0;
        p->syscon = p->syscon & ~(
            I2Cv1_SYSCON_BB |
            I2Cv1_SYSCON_IRQE |
            I2Cv1_SYSCON_IRQD |
            I2Cv1_SYSCON_IRQP
        );
    }

    if (i2c_is_running(p) && p->state == I2C_STATE_NONE) {
        if ((p->syscon & I2Cv1_SYSCON_BUM)) {
            if ((p->syscon & I2Cv1_SYSCON_TRX)) {
                p->state = I2C_STATE_TX;
                p->nack_received = false;
                p->trx_cnt = 0;
                p->wcycle = 0;
            } else {
                p->state = I2C_STATE_RX;
                p->trx_cnt = 0;
                p->wcycle = 0;
            }
        }
    }
}

static uint32_t i2c_get_trx_size(pmb887x_i2c_t *p) {
    return ((p->syscon & I2Cv1_SYSCON_CI) >> I2Cv1_SYSCON_CI_SHIFT) + 1;
}

static uint64_t i2c_get_bit_rate_hz(pmb887x_i2c_t *p) {
    uint64_t module_hz = pmb887x_clc_get_hz(&p->clc);
    uint32_t brp = (p->buscon & I2Cv1_BUSCON_BRP) >> I2Cv1_BUSCON_BRP_SHIFT;
    uint32_t prediv;

    switch (p->buscon & I2Cv1_BUSCON_PREDIV) {
        case I2Cv1_BUSCON_PREDIV_8:
            prediv = 8;
            break;

        case I2Cv1_BUSCON_PREDIV_64:
            prediv = 64;
            break;

        default:
            prediv = 1;
            break;
    }

    if ((p->buscon & I2Cv1_BUSCON_BRPMOD) == I2Cv1_BUSCON_BRPMOD_MODE1)
        return module_hz * brp / (I2C_FRACTIONAL_DIVIDER * prediv);
    return module_hz / (I2C_RECIPROCAL_DIVIDER * (brp + 1) * prediv);
}

static void i2c_schedule_work(pmb887x_i2c_t *p) {
    uint64_t bit_rate_hz = i2c_get_bit_rate_hz(p);

    if (timer_pending(p->timer) || bit_rate_hz == 0)
        return;

    uint64_t bits = (uint64_t) i2c_get_trx_size(p) * I2C_BYTE_BITS;
    timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
        muldiv64(bits, NANOSECONDS_PER_SECOND, bit_rate_hz));
}

static void i2c_stop_transfer(pmb887x_i2c_t *p, bool raise_end_irq) {
    uint32_t clear = I2Cv1_SYSCON_BB | I2Cv1_SYSCON_BUM | I2Cv1_SYSCON_STP | I2Cv1_SYSCON_ACKDIS;
    uint32_t syscon = p->syscon & ~clear;

    if (raise_end_irq)
        syscon |= I2Cv1_SYSCON_IRQE;

    timer_del(p->timer);
    i2c_end_transfer(p->bus);
    p->state = I2C_STATE_NONE;
    p->nack_received = false;
    p->wcycle = 0;
    i2c_update_syscon(p, syscon);
}

static bool i2c_tx(pmb887x_i2c_t *p) {
    uint8_t byte = (p->rtb >> (p->trx_cnt * 8)) & 0xFF;
    bool nack;

    if (p->wcycle == 0) {
        if ((byte & 1)) {
            DEBUG_LOG(&p->dbg, "[TX] i2c_start_transfer: %02X (read)\n", byte >> 1);
        } else {
            DEBUG_LOG(&p->dbg, "[TX] i2c_start_transfer: %02X (write)\n", byte >> 1);
        }

        nack = i2c_start_transfer(p->bus, byte >> 1, (byte & 1) != 0);
        p->syscon |= I2Cv1_SYSCON_BB;
        p->syscon &= ~I2Cv1_SYSCON_RSC;
        p->syscon &= ~I2Cv1_SYSCON_IRQE;

        if (nack) {
            p->syscon |= I2Cv1_SYSCON_LRB;
            DEBUG_LOG(&p->dbg, "[TX] NACK for address: %02X\n", byte >> 1);
        } else {
            p->syscon &= ~I2Cv1_SYSCON_LRB;
        }
    } else {
        DEBUG_LOG(&p->dbg, "[TX] send %02X\n", byte);
        nack = i2c_send(p->bus, byte) != 0;
        if (nack) {
            p->syscon |= I2Cv1_SYSCON_LRB;
            DEBUG_LOG(&p->dbg, "[TX] NACK for data: %02X\n", byte);
        } else {
            p->syscon &= ~I2Cv1_SYSCON_LRB;
        }
    }
    p->wcycle++;
    p->trx_cnt++;
    return !nack;
}

static void i2c_work(pmb887x_i2c_t *p) {
    if (!i2c_is_running(p))
        return;

    while (i2c_is_running(p)) {
        if ((p->syscon & I2Cv1_SYSCON_RSC)) {
            p->wcycle = 0;
            p->syscon &= ~I2Cv1_SYSCON_RSC;
        }

        switch (p->state) {
            case I2C_STATE_NONE:
                return;

            case I2C_STATE_TX: {
                bool acknowledged = true;

                if ((p->syscon & I2Cv1_SYSCON_IRQD))
                    return;
                while (p->trx_cnt < i2c_get_trx_size(p) && acknowledged)
                    acknowledged = i2c_tx(p);

                p->nack_received = !acknowledged;
                DEBUG_LOG(&p->dbg, "[TX] all bytes transmitted\n");
                i2c_update_syscon(p, p->syscon | I2Cv1_SYSCON_IRQD);
                p->state = I2C_STATE_TX_DONE;
                return;
            }

            case I2C_STATE_TX_DONE:
                if (!(p->syscon & I2Cv1_SYSCON_BUM)) {
                    DEBUG_LOG(&p->dbg, "[TX] STOP\n");
                    i2c_stop_transfer(p, true);
                    p->trx_cnt = 0;
                    return;
                }
                if ((p->syscon & I2Cv1_SYSCON_IRQD))
                    return;
                if (!(p->syscon & I2Cv1_SYSCON_TRX)) {
                    DEBUG_LOG(&p->dbg, "[TX] switch to RX\n");
                    p->state = I2C_STATE_RX;
                    p->trx_cnt = 0;
                    p->wcycle = 0;
                    continue;
                }
                if (p->nack_received) {
                    i2c_update_syscon(p, p->syscon | I2Cv1_SYSCON_IRQE);
                    p->state = I2C_STATE_END;
                    return;
                }

                DEBUG_LOG(&p->dbg, "[TX] new transfer requested\n");
                p->state = I2C_STATE_TX;
                p->trx_cnt = 0;
                continue;

            case I2C_STATE_RX:
                if ((p->syscon & I2Cv1_SYSCON_IRQD))
                    return;
                while (p->trx_cnt < i2c_get_trx_size(p)) {
                    uint8_t byte = i2c_recv(p->bus);

                    if ((p->syscon & I2Cv1_SYSCON_ACKDIS)) {
                        i2c_nack(p->bus);
                    } else {
                        i2c_ack(p->bus);
                    }
                    p->rtb &= ~(0xFF << (8 * p->trx_cnt));
                    p->rtb |= (byte << (8 * p->trx_cnt));
                    p->trx_cnt++;
                    DEBUG_LOG(&p->dbg, "[RX] read %02X\n", byte);
                }

                DEBUG_LOG(&p->dbg, "READ %d %d\n", p->trx_cnt, i2c_get_trx_size(p));
                DEBUG_LOG(&p->dbg, "[RX] all bytes read\n");
                i2c_update_syscon(p, p->syscon | I2Cv1_SYSCON_IRQD);
                if (!(p->syscon & I2Cv1_SYSCON_STP)) {
                    p->state = I2C_STATE_RX_DONE;
                } else {
                    DEBUG_LOG(&p->dbg, "[RX] STOP\n");
                    i2c_stop_transfer(p, true);
                }
                return;

            case I2C_STATE_RX_DONE:
                if ((p->syscon & I2Cv1_SYSCON_IRQD))
                    return;
                if ((p->syscon & I2Cv1_SYSCON_TRX)) {
                    DEBUG_LOG(&p->dbg, "[RX] switch to TX\n");
                    p->state = I2C_STATE_TX;
                    p->trx_cnt = 0;
                    p->wcycle = 0;
                    continue;
                }

                DEBUG_LOG(&p->dbg, "[RX] new transfer requested\n");
                p->state = I2C_STATE_RX;
                p->trx_cnt = 0;
                continue;

            case I2C_STATE_END:
                if ((p->syscon & I2Cv1_SYSCON_IRQD))
                    return;
                if (p->nack_received && (p->syscon & I2Cv1_SYSCON_BUM))
                    return;

                DEBUG_LOG(&p->dbg, "[TRX] i2c_end_transfer\n");
                if (!(p->syscon & I2Cv1_SYSCON_RSC)) {
                    i2c_stop_transfer(p, true);
                } else {
                    uint32_t clear = I2Cv1_SYSCON_BB | I2Cv1_SYSCON_STP | I2Cv1_SYSCON_ACKDIS;

                    i2c_update_syscon(p, (p->syscon & ~clear) | I2Cv1_SYSCON_IRQE);
                    p->state = I2C_STATE_NONE;
                    p->nack_received = false;
                    p->wcycle = 0;
                }
                return;
        }
    }
}

static uint64_t i2c_io_read(void *opaque, hwaddr haddr, unsigned size) {
    pmb887x_i2c_t *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case I2Cv2_CLC:
            value = pmb887x_clc_get(&p->clc);
            break;

        case I2Cv2_ID:
            value = 0x00004600 | p->revision;
            break;

        case I2Cv1_PISEL:
            value = p->pisel;
            break;

        case I2Cv1_SYSCON:
            value = p->syscon;
            value &= ~I2Cv1_SYSCON_CO;
            value |= (p->trx_cnt << I2Cv1_SYSCON_CO_SHIFT);
            break;

        case I2Cv1_BUSCON:
            value = p->buscon;
            break;

        case I2Cv1_RTB: {
            bool data_irq_cleared = !(p->syscon & I2Cv1_SYSCON_INT) &&
                (p->syscon & I2Cv1_SYSCON_IRQD);

            DEBUG_LOG(&p->dbg, "R I2Cv1_RTB\n");

            value = p->rtb;
            if (data_irq_cleared)
                i2c_update_syscon(p, p->syscon & ~I2Cv1_SYSCON_IRQD);
            p->trx_cnt = 0;
            if (data_irq_cleared)
                i2c_schedule_work(p);
            break;
        }

        case I2Cv1_WHBSYSCON:
            value = 0;
            break;

        case I2Cv1_END_SRC:
            value = pmb887x_src_get(&p->end_src);
            break;

        case I2Cv1_PROTO_SRC:
            value = pmb887x_src_get(&p->proto_src);
            break;

        case I2Cv1_DATA_SRC:
            value = pmb887x_src_get(&p->data_src);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void i2c_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    pmb887x_i2c_t *p = opaque;

    switch (haddr) {
        case I2Cv2_CLC:
            pmb887x_clc_set(&p->clc, value);
            i2c_update_syscon(p, p->syscon);
            break;

        case I2Cv1_PISEL:
            p->pisel = value;
            break;

        case I2Cv1_SYSCON: {
            bool stop_requested = p->state != I2C_STATE_NONE && (p->syscon & I2Cv1_SYSCON_BUM) &&
                !(value & I2Cv1_SYSCON_BUM);
            bool start_requested = !(p->syscon & I2Cv1_SYSCON_BUM) && (value & I2Cv1_SYSCON_BUM);
            bool resume_requested = (p->syscon & I2Cv1_SYSCON_IRQD) && !(value & I2Cv1_SYSCON_IRQD);
            bool restart_requested = !(p->syscon & I2Cv1_SYSCON_RSC) && (value & I2Cv1_SYSCON_RSC);

            i2c_update_syscon(p, value);
            if (stop_requested) {
                i2c_stop_transfer(p, true);
            } else if (start_requested || resume_requested || restart_requested) {
                i2c_schedule_work(p);
            }
            break;
        }

        case I2Cv1_BUSCON:
            p->buscon = value;
            break;

        case I2Cv1_RTB: {
            bool data_irq_cleared = !(p->syscon & I2Cv1_SYSCON_INT) &&
                (p->syscon & I2Cv1_SYSCON_IRQD);

            p->rtb = value;

            DEBUG_LOG(&p->dbg, "W I2Cv1_RTB\n");

            uint32_t syscon = p->syscon;
            syscon |= I2Cv1_SYSCON_TRX;

            if (data_irq_cleared)
                syscon &= ~I2Cv1_SYSCON_IRQD;

            i2c_update_syscon(p, syscon);
            p->trx_cnt = 0;
            if (data_irq_cleared)
                i2c_schedule_work(p);
            break;
        }

        case I2Cv1_WHBSYSCON: {
            uint32_t new_syscon = p->syscon;
            bool stop_requested = p->state != I2C_STATE_NONE && (p->syscon & I2Cv1_SYSCON_BUM) &&
                (value & I2Cv1_WHBSYSCON_CLRBUM);
            bool resume_requested = (p->syscon & I2Cv1_SYSCON_IRQD) &&
                (value & I2Cv1_WHBSYSCON_CLRIRQD);
            /*
             * Clearing IRQD starts the next transfer at once, so a STOP requested in the same write follows
             * one more byte from the buffer. Only buffers shorter than RTB have been measured.
             */
            bool trailing_byte = stop_requested && resume_requested && p->state == I2C_STATE_TX_DONE &&
                p->trx_cnt < I2C_RTB_BYTES;

            if ((value & I2Cv1_WHBSYSCON_CLRAL))
                new_syscon &= ~I2Cv1_SYSCON_AL;
            if ((value & I2Cv1_WHBSYSCON_SETAL))
                new_syscon |= I2Cv1_SYSCON_AL;

            if ((value & I2Cv1_WHBSYSCON_CLRIRQD))
                new_syscon &= ~I2Cv1_SYSCON_IRQD;
            if ((value & I2Cv1_WHBSYSCON_SETIRQD))
                new_syscon |= I2Cv1_SYSCON_IRQD;

            if ((value & I2Cv1_WHBSYSCON_CLRIRQP))
                new_syscon &= ~I2Cv1_SYSCON_IRQP;
            if ((value & I2Cv1_WHBSYSCON_SETIRQP))
                new_syscon |= I2Cv1_SYSCON_IRQP;

            if ((value & I2Cv1_WHBSYSCON_CLRIRQE))
                new_syscon &= ~I2Cv1_SYSCON_IRQE;
            if ((value & I2Cv1_WHBSYSCON_SETIRQE))
                new_syscon |= I2Cv1_SYSCON_IRQE;

            if ((value & I2Cv1_WHBSYSCON_CLRRMEN))
                new_syscon &= ~I2Cv1_SYSCON_RMEN;
            if ((value & I2Cv1_WHBSYSCON_SETRMEN))
                new_syscon |= I2Cv1_SYSCON_RMEN;

            if ((value & I2Cv1_WHBSYSCON_CLRWMEN))
                new_syscon &= ~I2Cv1_SYSCON_WMEN;
            if ((value & I2Cv1_WHBSYSCON_SETWMEN))
                new_syscon |= I2Cv1_SYSCON_WMEN;

            if ((value & I2Cv1_WHBSYSCON_CLRRSC))
                new_syscon &= ~I2Cv1_SYSCON_RSC;
            if ((value & I2Cv1_WHBSYSCON_SETRSC))
                new_syscon |= I2Cv1_SYSCON_RSC;

            if ((value & I2Cv1_WHBSYSCON_CLRBUM))
                new_syscon &= ~I2Cv1_SYSCON_BUM;
            if ((value & I2Cv1_WHBSYSCON_SETBUM))
                new_syscon |= I2Cv1_SYSCON_BUM;

            if ((value & I2Cv1_WHBSYSCON_CLRSTP))
                new_syscon &= ~I2Cv1_SYSCON_STP;
            if ((value & I2Cv1_WHBSYSCON_SETSTP))
                new_syscon |= I2Cv1_SYSCON_STP;

            if ((value & I2Cv1_WHBSYSCON_CLRACKDIS))
                new_syscon &= ~I2Cv1_SYSCON_ACKDIS;
            if ((value & I2Cv1_WHBSYSCON_SETACKDIS))
                new_syscon |= I2Cv1_SYSCON_ACKDIS;

            if ((value & I2Cv1_WHBSYSCON_CLRTRX))
                new_syscon &= ~I2Cv1_SYSCON_TRX;
            if ((value & I2Cv1_WHBSYSCON_SETTRX))
                new_syscon |= I2Cv1_SYSCON_TRX;

            i2c_update_syscon(p, new_syscon);
            if (trailing_byte)
                i2c_tx(p);
            if (stop_requested) {
                i2c_stop_transfer(p, !(value & I2Cv1_WHBSYSCON_CLRIRQE));
            } else if ((value & (I2Cv1_WHBSYSCON_SETBUM | I2Cv1_WHBSYSCON_SETRSC)) || resume_requested) {
                i2c_schedule_work(p);
            }
            break;
        }

        case I2Cv1_END_SRC:
            pmb887x_src_set(&p->end_src, value);
            break;

        case I2Cv1_PROTO_SRC:
            pmb887x_src_set(&p->proto_src, value);
            break;

        case I2Cv1_DATA_SRC:
            pmb887x_src_set(&p->data_src, value);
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

static void i2c_handle_timer(void *opaque) {
    i2c_work(opaque);
}

static void i2c_handle_gpio_input(void *_opaque, int _id, int _level) {
    // nothing
}

static void i2c_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    pmb887x_i2c_t *p = PMB887X_I2C(obj);
    pmb887x_clc_init(&p->clc, dev);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-i2c-v1", I2Cv1_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->bus = i2c_init_bus(DEVICE(obj), NULL);
    static const char *const i2c_lines[I2C_PINS] = {
        [I2C_PIN_SCL] = "SCL",
        [I2C_PIN_SDA] = "SDA",
    };
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, i2c_lines, BUS(p->bus));
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, i2c_handle_timer, p);

    for (int i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    qdev_init_gpio_in_named(dev, i2c_handle_gpio_input, "SCL", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_scl, "SCL", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_gpio_input, "SDA", 1);
    qdev_init_gpio_out_named(dev, &p->gpio_sda, "SDA", 1);
}

static void i2c_realize(DeviceState *dev, Error **_errp) {
    pmb887x_i2c_t *p = PMB887X_I2C(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_i2cv1_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    pmb887x_src_init(&p->data_src, p->irq[0]);
    pmb887x_src_init(&p->proto_src, p->irq[1]);
    pmb887x_src_init(&p->end_src, p->irq[2]);
}

static void i2c_reset(DeviceState *dev) {
    pmb887x_i2c_t *p = PMB887X_I2C(dev);

    timer_del(p->timer);
    if (p->state != I2C_STATE_NONE)
        i2c_end_transfer(p->bus);

    pmb887x_clc_set(&p->clc, MOD_CLC_DISR);

    pmb887x_src_reset(&p->data_src);
    pmb887x_src_reset(&p->proto_src);
    pmb887x_src_reset(&p->end_src);

    p->state = I2C_STATE_NONE;
    p->nack_received = false;
    p->trx_cnt = 0;
    p->wcycle = 0;

    p->rtb = 0;
    p->buscon = 0;
    p->syscon = 0;
    p->pisel = 0;
}

static const Property i2c_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_i2c_t, revision, 0),
};

static void i2c_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, i2c_properties);
    device_class_set_legacy_reset(dc, i2c_reset);
    dc->realize = i2c_realize;
}

static const TypeInfo i2c_info = {
    .name           = TYPE_PMB887X_I2C,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_i2c_t),
    .instance_init  = i2c_init,
    .class_init     = i2c_class_init,
};

static void i2c_register_types(void) {
    type_register_static(&i2c_info);
}
type_init(i2c_register_types)
