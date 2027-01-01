/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "qemu/error-report.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"

#include "regs-v1.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_I2C    "ifx-i2c-v1"
OBJECT_DECLARE_SIMPLE_TYPE(IfxI2c, IFX_I2C)

#define I2C_ID_BASE 0x4600
#define FIFO_SIZE 4
#define I2C_START_HALF_BITS 1
#define I2C_ADDRESS_SETUP_HALF_BITS 1
#define I2C_BYTE_HALF_BITS 18
#define I2C_STOP_HALF_BITS 2
#define I2C_COUNT_LEAD_NANOBITS (2 * NANOSECONDS_PER_SECOND)
#define I2C_TRX_DELAY_CLOCKS 3
/* Measured on hardware: one register access takes this long, while it takes no guest time here. */
#define I2C_REGISTER_ACCESS_NS 900
#define I2C_RTB_BYTES 4
#define I2C_BYTE_COUNT_MASK 7
#define I2C_RELEASED_BUS_BYTE 0xFF
#define I2C_READ_ONLY_STATUS (I2Cv1_SYSCON_BB | I2Cv1_SYSCON_LRB)
#define I2C_RECIPROCAL_DIVIDER 4
#define I2C_FRACTIONAL_DIVIDER 1024

enum {
    I2C_SINGLE_REQ_IRQ = 0,
    I2C_BURST_REQ_IRQ,
    I2C_ERROR_IRQ,
    I2C_PROTOCOL_IRQ,
};

enum I2cPhase {
    I2C_PHASE_START,
    I2C_PHASE_ADDRESS_SETUP,
    I2C_PHASE_BYTE,
    I2C_PHASE_STOP,
};

struct IfxI2c {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;

    I2CBus *bus;

    IfxClc clc;

    QEMUTimer *timer;
    qemu_irq irq[3];
    IfxSrc end_src;
    IfxSrc proto_src;
    IfxSrc data_src;

    enum I2cPhase phase;
    uint64_t bit_rate_hz;
    int64_t deadline_ns;
    uint64_t paused_nanobits;

    bool is_trx_pending;
    int64_t trx_set_ns;

    bool is_active;
    bool is_start_next;
    bool is_transmitting;
    bool is_slave_reading;
    uint8_t slave_address;
    uint8_t shift_byte;
    uint32_t trx_cnt;

    uint32_t rtb;
    uint32_t buscon;
    uint32_t syscon;
    uint32_t pisel;

    qemu_irq gpio_scl;
    qemu_irq gpio_sda;
};

static bool i2c_is_running(IfxI2c *p) {
    return p->bit_rate_hz != 0 && (p->syscon & I2Cv1_SYSCON_MOD) == I2Cv1_SYSCON_MOD_MASTER;
}

static uint64_t i2c_get_remaining_nanobits(IfxI2c *p) {
    if (!timer_pending(p->timer))
        return p->paused_nanobits;
    int64_t remaining_ns = p->deadline_ns - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    return MAX(remaining_ns, 1) * p->bit_rate_hz;
}

static uint32_t i2c_get_byte_count(IfxI2c *p) {
    uint64_t remaining = i2c_get_remaining_nanobits(p);
    bool is_byte_counted = p->phase == I2C_PHASE_BYTE && remaining != 0 && remaining <= I2C_COUNT_LEAD_NANOBITS;
    return (p->trx_cnt + is_byte_counted) & I2C_BYTE_COUNT_MASK;
}

static bool i2c_is_clock_held(IfxI2c *p) {
    uint32_t requests = I2Cv1_SYSCON_IRQD | I2Cv1_SYSCON_IRQP;
    if (!(p->syscon & I2Cv1_SYSCON_IGE))
        requests |= I2Cv1_SYSCON_IRQE;
    return (p->syscon & I2Cv1_SYSCON_BB) && (p->syscon & requests);
}

static void i2c_update_syscon(IfxI2c *p, uint32_t value) {
    if ((p->syscon & I2Cv1_SYSCON_IRQD) && !(value & I2Cv1_SYSCON_IRQD))
        DEBUG_LOG(&p->dbg, "reset IRQD\n");
    if (!(p->syscon & I2Cv1_SYSCON_IRQD) && (value & I2Cv1_SYSCON_IRQD))
        DEBUG_LOG(&p->dbg, "set IRQD\n");

    if ((p->syscon & I2Cv1_SYSCON_IRQE) && !(value & I2Cv1_SYSCON_IRQE))
        DEBUG_LOG(&p->dbg, "reset IRQE\n");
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
        ifx_src_update(&p->data_src, 0, MOD_SRC_SETR);

    if (!(p->syscon & I2Cv1_SYSCON_IRQP) && (value & I2Cv1_SYSCON_IRQP))
        ifx_src_update(&p->proto_src, 0, MOD_SRC_SETR);

    if (!(p->syscon & I2Cv1_SYSCON_IRQE) && (value & I2Cv1_SYSCON_IRQE))
        ifx_src_update(&p->end_src, 0, MOD_SRC_SETR);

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
        if (p->is_active)
            i2c_end_transfer(p->bus);
        if (i2c_get_remaining_nanobits(p) != 0)
            p->trx_cnt = 0;
        timer_del(p->timer);
        p->paused_nanobits = 0;
        p->is_active = false;
        p->syscon &= ~(I2Cv1_SYSCON_BB | I2Cv1_SYSCON_BUM);
    }

    if (i2c_is_running(p) && !p->is_active && (p->syscon & I2Cv1_SYSCON_BUM)) {
        p->is_active = true;
        p->is_start_next = true;
    }
}

static uint32_t i2c_get_trx_size(IfxI2c *p) {
    return ((p->syscon & I2Cv1_SYSCON_CI) >> I2Cv1_SYSCON_CI_SHIFT) + 1;
}

/* Measured on hardware: a transfer running past RTB repeats its last byte once and then sends zeros. */
static uint8_t i2c_get_tx_byte(IfxI2c *p) {
    if (p->trx_cnt > I2C_RTB_BYTES)
        return 0;
    return p->rtb >> (MIN(p->trx_cnt, I2C_RTB_BYTES - 1) * 8);
}

static void i2c_start_phase(IfxI2c *p, enum I2cPhase phase, int64_t start_ns, uint32_t half_bits) {
    p->phase = phase;
    p->deadline_ns = start_ns + muldiv64(half_bits, NANOSECONDS_PER_SECOND, p->bit_rate_hz * 2);
    timer_mod(p->timer, p->deadline_ns);
}

static void i2c_start_byte(IfxI2c *p, int64_t start_ns) {
    p->is_transmitting = (p->syscon & I2Cv1_SYSCON_TRX) != 0;
    p->shift_byte = p->is_transmitting ? i2c_get_tx_byte(p) : I2C_RELEASED_BUS_BYTE;
    i2c_start_phase(p, I2C_PHASE_BYTE, start_ns, I2C_BYTE_HALF_BITS);
}

static void i2c_advance(IfxI2c *p, int64_t start_ns) {
    if (!p->is_active || !i2c_is_running(p) || timer_pending(p->timer))
        return;

    if (!i2c_is_clock_held(p)) {
        if ((p->syscon & I2Cv1_SYSCON_RSC))
            p->is_start_next = true;
        if (p->is_start_next) {
            i2c_start_phase(p, I2C_PHASE_START, start_ns, I2C_START_HALF_BITS);
        } else {
            i2c_start_byte(p, start_ns);
        }
    } else if (!(p->syscon & I2Cv1_SYSCON_BUM)) {
        i2c_start_phase(p, I2C_PHASE_STOP, start_ns, I2C_STOP_HALF_BITS);
    }
}

static void i2c_advance_now(IfxI2c *p) {
    i2c_advance(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static uint64_t i2c_calculate_bit_rate_hz(IfxI2c *p) {
    uint64_t module_hz = ifx_clc_get_hz(&p->clc);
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

static void i2c_update_bit_rate(void *opaque) {
    IfxI2c *p = opaque;

    p->paused_nanobits = i2c_get_remaining_nanobits(p);
    timer_del(p->timer);
    p->bit_rate_hz = i2c_calculate_bit_rate_hz(p);

    if (p->paused_nanobits != 0 && p->bit_rate_hz != 0) {
        int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        p->deadline_ns = now_ns + DIV_ROUND_UP(p->paused_nanobits, p->bit_rate_hz);
        p->paused_nanobits = 0;
        timer_mod(p->timer, p->deadline_ns);
    }

    i2c_update_syscon(p, p->syscon);
    i2c_advance_now(p);
}

static void i2c_schedule_trx(IfxI2c *p) {
    uint32_t module_hz = ifx_clc_get_hz(&p->clc);
    int64_t delay_ns = 0;
    if (module_hz != 0)
        delay_ns = muldiv64(I2C_TRX_DELAY_CLOCKS, NANOSECONDS_PER_SECOND, module_hz) - I2C_REGISTER_ACCESS_NS;

    p->is_trx_pending = true;
    p->trx_set_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + MAX(delay_ns, 0);
}

static void i2c_update_trx(IfxI2c *p) {
    if (!p->is_trx_pending || qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) < p->trx_set_ns)
        return;

    p->is_trx_pending = false;
    i2c_update_syscon(p, p->syscon | I2Cv1_SYSCON_TRX);
}

static bool i2c_transmit_address(IfxI2c *p) {
    uint8_t address = p->shift_byte >> 1;
    bool is_read = (p->shift_byte & 1) != 0;

    DEBUG_LOG(&p->dbg, "[TX] i2c_start_transfer: %02X (%s)\n", address, is_read ? "read" : "write");
    if (i2c_bus_busy(p->bus) && address != p->slave_address)
        i2c_end_transfer(p->bus);
    p->slave_address = address;
    p->is_slave_reading = is_read;
    return i2c_start_transfer(p->bus, address, is_read) == 0;
}

static bool i2c_transmit_byte(IfxI2c *p) {
    if (p->is_start_next)
        return i2c_transmit_address(p);

    DEBUG_LOG(&p->dbg, "[TX] send %02X\n", p->shift_byte);
    if (p->is_slave_reading && i2c_bus_busy(p->bus))
        return true;
    return i2c_send(p->bus, p->shift_byte) == 0;
}

static bool i2c_receive_byte(IfxI2c *p) {
    bool acknowledged = !(p->syscon & I2Cv1_SYSCON_ACKDIS);
    uint8_t byte = p->shift_byte;

    if (p->is_slave_reading) {
        byte = i2c_recv(p->bus);
        if (acknowledged) {
            i2c_ack(p->bus);
        } else {
            i2c_nack(p->bus);
        }
    } else {
        i2c_send(p->bus, byte);
    }
    DEBUG_LOG(&p->dbg, "[RX] read %02X\n", byte);

    if (p->trx_cnt < I2C_RTB_BYTES)
        p->rtb = deposit32(p->rtb, p->trx_cnt * 8, 8, byte);
    return acknowledged;
}

static void i2c_finish_start(IfxI2c *p) {
    p->trx_cnt = 0;
    i2c_update_syscon(p, (p->syscon & ~I2Cv1_SYSCON_IRQE) | I2Cv1_SYSCON_BB);
    i2c_start_phase(p, I2C_PHASE_ADDRESS_SETUP, p->deadline_ns, I2C_ADDRESS_SETUP_HALF_BITS);
}

static void i2c_finish_byte(IfxI2c *p) {
    uint32_t trx_size = i2c_get_trx_size(p);
    uint32_t syscon = p->syscon & ~I2Cv1_SYSCON_LRB;

    if ((syscon & I2Cv1_SYSCON_STP) && p->trx_cnt + 1 >= trx_size) {
        syscon = (syscon & ~I2Cv1_SYSCON_BUM) | I2Cv1_SYSCON_ACKDIS;
        p->syscon = syscon;
    }

    bool acknowledged = p->is_transmitting ? i2c_transmit_byte(p) : i2c_receive_byte(p);
    p->trx_cnt = (p->trx_cnt + 1) & I2C_BYTE_COUNT_MASK;
    if (p->is_start_next)
        syscon &= ~I2Cv1_SYSCON_RSC;
    p->is_start_next = false;

    if (!acknowledged)
        syscon |= I2Cv1_SYSCON_LRB;
    if (p->trx_cnt == trx_size)
        syscon |= I2Cv1_SYSCON_IRQD;
    if (p->is_transmitting && !acknowledged)
        syscon |= I2Cv1_SYSCON_IRQD | I2Cv1_SYSCON_IRQE;
    i2c_update_syscon(p, syscon);

    if (!(p->syscon & I2Cv1_SYSCON_BUM)) {
        i2c_start_phase(p, I2C_PHASE_STOP, p->deadline_ns, I2C_STOP_HALF_BITS);
    } else {
        i2c_advance(p, p->deadline_ns);
    }
}

static void i2c_finish_stop(IfxI2c *p) {
    DEBUG_LOG(&p->dbg, "STOP\n");
    i2c_end_transfer(p->bus);
    p->is_active = false;
    if ((p->syscon & I2Cv1_SYSCON_TRX))
        p->trx_cnt = 0;

    uint32_t clear = I2Cv1_SYSCON_BB | I2Cv1_SYSCON_STP | I2Cv1_SYSCON_ACKDIS;
    i2c_update_syscon(p, (p->syscon & ~clear) | I2Cv1_SYSCON_IRQE);
    i2c_advance(p, p->deadline_ns);
}

static uint64_t i2c_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxI2c *p = opaque;

    uint64_t value = 0;

    i2c_update_trx(p);
    switch (haddr) {
        case I2Cv1_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case I2Cv1_ID:
            value = p->module_id;
            break;

        case I2Cv1_PISEL:
            value = p->pisel;
            break;

        case I2Cv1_SYSCON:
            value = p->syscon;
            value &= ~I2Cv1_SYSCON_CO;
            value |= (i2c_get_byte_count(p) << I2Cv1_SYSCON_CO_SHIFT);
            break;

        case I2Cv1_BUSCON:
            value = p->buscon;
            break;

        case I2Cv1_RTB:
            DEBUG_LOG(&p->dbg, "R I2Cv1_RTB\n");

            value = p->rtb;
            if ((p->syscon & I2Cv1_SYSCON_TRX))
                break;

            p->trx_cnt = 0;
            if (!(p->syscon & I2Cv1_SYSCON_INT) && (p->syscon & I2Cv1_SYSCON_IRQD)) {
                i2c_update_syscon(p, p->syscon & ~I2Cv1_SYSCON_IRQD);
                i2c_advance_now(p);
            }
            break;

        case I2Cv1_WHBSYSCON:
            value = 0;
            break;

        case I2Cv1_END_SRC:
            value = ifx_src_get(&p->end_src);
            break;

        case I2Cv1_PROTO_SRC:
            value = ifx_src_get(&p->proto_src);
            break;

        case I2Cv1_DATA_SRC:
            value = ifx_src_get(&p->data_src);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void i2c_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxI2c *p = opaque;

    i2c_update_trx(p);
    switch (haddr) {
        case I2Cv1_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case I2Cv1_PISEL:
            p->pisel = value;
            break;

        case I2Cv1_SYSCON:
            i2c_update_syscon(p, (value & ~I2C_READ_ONLY_STATUS) | (p->syscon & I2C_READ_ONLY_STATUS));
            i2c_advance_now(p);
            break;

        case I2Cv1_BUSCON:
            p->buscon = value;
            i2c_update_bit_rate(p);
            break;

        case I2Cv1_RTB:
            DEBUG_LOG(&p->dbg, "W I2Cv1_RTB\n");

            p->rtb = value;
            if ((p->syscon & I2Cv1_SYSCON_TRX)) {
                p->trx_cnt = 0;
                if (!(p->syscon & I2Cv1_SYSCON_INT))
                    i2c_update_syscon(p, p->syscon & ~I2Cv1_SYSCON_IRQD);
            }
            i2c_schedule_trx(p);
            i2c_update_trx(p);
            i2c_advance_now(p);
            break;

        case I2Cv1_WHBSYSCON: {
            uint32_t new_syscon = p->syscon;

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
            i2c_advance_now(p);
            break;
        }

        case I2Cv1_END_SRC:
            ifx_src_set(&p->end_src, value);
            break;

        case I2Cv1_PROTO_SRC:
            ifx_src_set(&p->proto_src, value);
            break;

        case I2Cv1_DATA_SRC:
            ifx_src_set(&p->data_src, value);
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
    IfxI2c *p = opaque;

    i2c_update_trx(p);
    switch (p->phase) {
        case I2C_PHASE_START:
            i2c_finish_start(p);
            break;

        case I2C_PHASE_ADDRESS_SETUP:
            i2c_start_byte(p, p->deadline_ns);
            break;

        case I2C_PHASE_BYTE:
            i2c_finish_byte(p);
            break;

        case I2C_PHASE_STOP:
            i2c_finish_stop(p);
            break;
    }
}

static void i2c_handle_gpio_input(void *_opaque, int _id, int _level) {
    // nothing
}

static void i2c_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxI2c *p = IFX_I2C(obj);
    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, i2c_update_bit_rate, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-i2c-v1", I2Cv1_IO_SIZE);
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
    IfxI2c *p = IFX_I2C(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == I2C_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_i2cv1_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    ifx_src_init(&p->data_src, p->irq[0]);
    ifx_src_init(&p->proto_src, p->irq[1]);
    ifx_src_init(&p->end_src, p->irq[2]);
}

static void i2c_reset(DeviceState *dev) {
    IfxI2c *p = IFX_I2C(dev);

    timer_del(p->timer);
    if (p->is_active)
        i2c_end_transfer(p->bus);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);

    ifx_src_reset(&p->data_src);
    ifx_src_reset(&p->proto_src);
    ifx_src_reset(&p->end_src);

    p->phase = I2C_PHASE_START;
    p->bit_rate_hz = 0;
    p->deadline_ns = 0;
    p->paused_nanobits = 0;
    p->is_trx_pending = false;
    p->trx_set_ns = 0;
    p->is_active = false;
    p->is_start_next = false;
    p->is_transmitting = false;
    p->is_slave_reading = false;
    p->slave_address = 0;
    p->shift_byte = 0;
    p->trx_cnt = 0;

    p->rtb = 0;
    p->buscon = 0;
    p->syscon = 0;
    p->pisel = 0;
}

static const Property i2c_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxI2c, module_id, I2C_ID_BASE),
};

static void i2c_class_init(ObjectClass *klass, const void *_data) {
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
