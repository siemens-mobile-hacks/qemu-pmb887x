/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/i2c/i2c.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_I2C "ti-i2c"
OBJECT_DECLARE_SIMPLE_TYPE(TiI2c, TI_I2C)

/* SPRU681B section 2.7.10: SA resets to all ones. */
#define I2C_SA_RESET I2C_SA_SA
/* SPRU681B section 2.7.7: the FIFO holds two 16-bit words. */
#define I2C_FIFO_BYTES 4
#define I2C_WORD_BYTES 2
/* SPRU681B sections 2.7.12 and 2.7.13: SCL stays low for SCLL + 6 and high for SCLH + 6 ICLK periods. */
#define I2C_SCL_EXTRA_ICLK 6
/* An address or data byte takes eight bits and the acknowledge bit; a start or stop condition one bit period. */
#define I2C_BYTE_BITS 9
#define I2C_CONDITION_BITS 1
#define I2C_ADDRESS_7BIT_MASK 0x7F
#define I2C_INTERRUPT_FLAGS (I2C_STAT_AL | I2C_STAT_NACK | I2C_STAT_ARDY | I2C_STAT_RRDY | I2C_STAT_XRDY)

enum I2cBusState {
    I2C_BUS_IDLE,
    I2C_BUS_START,
    I2C_BUS_ADDRESS,
    I2C_BUS_DATA,
    I2C_BUS_STOP,
    I2C_BUS_HELD,
};

struct TiI2c {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    I2CBus *bus;
    qemu_irq irq;
    qemu_irq dma_tx;
    qemu_irq dma_rx;
    qemu_irq pins[I2C_PINS];
    uint8_t revision;
    bool is_held_in_reset;

    uint16_t ie;
    uint16_t stat;
    uint16_t buf;
    uint16_t cnt;
    uint16_t con;
    uint16_t oa;
    uint16_t sa;
    uint16_t psc;
    uint16_t scll;
    uint16_t sclh;
    uint16_t systest;
    uint16_t last_read;

    enum I2cBusState bus_state;
    QEMUTimer timer;
    int64_t bus_start_ns;
    uint32_t bus_bits;
    bool is_bus_timed;
    bool is_bus_stalled;
    bool is_rx;
    bool is_rx_end;
    bool is_addressed;
    uint8_t address;
    bool is_count_stop;
    uint16_t dcount;
    uint8_t tx_shift;
    bool is_ardy_on_empty;

    uint8_t fifo[I2C_FIFO_BYTES];
    uint32_t fifo_head;
    uint32_t fifo_count;

    uint16_t irq_flags;
    bool is_tx_requested;
    bool is_rx_requested;
};

static bool i2c_is_enabled(TiI2c *p) {
    return p->con & I2C_CON_I2C_EN;
}

static bool i2c_is_master(TiI2c *p) {
    return i2c_is_enabled(p) && (p->con & I2C_CON_MST);
}

static bool i2c_is_repeat_mode(TiI2c *p) {
    return p->con & I2C_CON_RM;
}

/* SPRU681B section 2.4: ICLK = MPUXOR_CK / (PSC + 1). */
static uint64_t i2c_get_bit_period_ns(TiI2c *p) {
    uint64_t iclk_hz = clock_get_hz(p->clk) / (p->psc + 1);
    uint64_t periods = p->scll + p->sclh + 2 * I2C_SCL_EXTRA_ICLK;

    return iclk_hz ? muldiv64(periods, NANOSECONDS_PER_SECOND, iclk_hz) : 0;
}

static void i2c_fifo_reset(TiI2c *p) {
    p->fifo_head = 0;
    p->fifo_count = 0;
}

static void i2c_fifo_push(TiI2c *p, uint8_t byte) {
    p->fifo[(p->fifo_head + p->fifo_count) % I2C_FIFO_BYTES] = byte;
    p->fifo_count++;
}

static uint8_t i2c_fifo_pop(TiI2c *p) {
    uint8_t byte = p->fifo[p->fifo_head];

    p->fifo_head = (p->fifo_head + 1) % I2C_FIFO_BYTES;
    p->fifo_count--;
    return byte;
}

/* SPRU681B section 2.7.3: a master transmitter asks for a word while DCOUNT still needs bytes the FIFO lacks. */
static bool i2c_is_tx_ready(TiI2c *p) {
    bool is_transmitter = i2c_is_master(p) && (p->con & I2C_CON_TRX);
    uint32_t in_flight = p->fifo_count + (p->bus_state == I2C_BUS_DATA ? 1 : 0);
    bool needs_bytes = i2c_is_repeat_mode(p) || p->dcount > in_flight;

    return is_transmitter && needs_bytes && I2C_FIFO_BYTES - p->fifo_count >= I2C_WORD_BYTES;
}

/* SPRU681B section 2.7.3: received data is ready as a word, or as the last odd byte of the transfer. */
static bool i2c_is_rx_ready(TiI2c *p) {
    return p->is_rx && (p->fifo_count >= I2C_WORD_BYTES || (p->fifo_count && p->is_rx_end));
}

static uint16_t i2c_get_stat(TiI2c *p) {
    uint16_t stat = p->stat;

    if (i2c_is_tx_ready(p))
        stat |= I2C_STAT_XRDY;
    if (i2c_is_rx_ready(p))
        stat |= I2C_STAT_RRDY;
    return stat;
}

/*
 * SPRU681B sections 2.5 and 2.6: the interrupt and the DMA requests are pulses, one per newly raised flag and one
 * per word the FIFO can take or give.
 */
static void i2c_update(TiI2c *p) {
    uint16_t flags = i2c_get_stat(p) & p->ie & I2C_INTERRUPT_FLAGS;

    if (flags & ~p->irq_flags)
        qemu_irq_pulse(p->irq);
    p->irq_flags = flags;

    if ((p->buf & I2C_BUF_XDMA_EN) && i2c_is_tx_ready(p) && !p->is_tx_requested) {
        p->is_tx_requested = true;
        qemu_irq_pulse(p->dma_tx);
    }
    if ((p->buf & I2C_BUF_RDMA_EN) && i2c_is_rx_ready(p) && !p->is_rx_requested) {
        p->is_rx_requested = true;
        qemu_irq_pulse(p->dma_rx);
    }
}

/* Without MPUXOR_CK the bus stands still; the step starts again once the clock runs. */
static void i2c_bus_arm(TiI2c *p) {
    uint64_t bit_ns = i2c_get_bit_period_ns(p);

    if (!bit_ns) {
        timer_del(&p->timer);
        p->is_bus_stalled = true;
        return;
    }
    if (p->is_bus_stalled) {
        p->is_bus_stalled = false;
        p->bus_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }
    timer_mod_ns(&p->timer, p->bus_start_ns + bit_ns * p->bus_bits);
}

static void i2c_bus_schedule(TiI2c *p, enum I2cBusState state, uint32_t bits) {
    p->bus_state = state;
    p->is_bus_timed = true;
    p->is_bus_stalled = false;
    p->bus_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->bus_bits = bits;
    i2c_bus_arm(p);
}

static void i2c_bus_hold(TiI2c *p) {
    timer_del(&p->timer);
    p->is_bus_timed = false;
    p->bus_state = I2C_BUS_HELD;
}

static void i2c_bus_abort(TiI2c *p) {
    timer_del(&p->timer);
    p->is_bus_timed = false;
    p->is_rx_end = true;
    if (p->is_addressed)
        i2c_end_transfer(p->bus);
    p->is_addressed = false;
    p->bus_state = I2C_BUS_IDLE;
}

/* SPRU681B Table 15: STT starts or restarts a transfer of DCOUNT bytes, or of bytes until STP in repeat mode. */
static void i2c_bus_start(TiI2c *p) {
    if (p->con & I2C_CON_XA)
        DEBUG_UNIMP(&p->dbg, "10-bit addressing\n");
    if (p->con & I2C_CON_STB)
        DEBUG_UNIMP(&p->dbg, "start byte mode\n");
    p->is_rx = !(p->con & I2C_CON_TRX);
    p->is_rx_end = false;
    p->dcount = p->cnt;
    p->is_ardy_on_empty = false;
    p->stat |= I2C_STAT_BB;
    i2c_bus_schedule(p, I2C_BUS_START, I2C_CONDITION_BITS);
}

static void i2c_bus_stop(TiI2c *p, bool is_count_stop) {
    p->is_rx_end = true;
    p->is_count_stop = is_count_stop;
    i2c_bus_schedule(p, I2C_BUS_STOP, I2C_CONDITION_BITS);
}

/* SPRU681B Table 7: with STP and DCOUNT at 0 ARDY follows the stop, for a receiver once its FIFO is read. */
static void i2c_finish_stop(TiI2c *p) {
    if (p->is_addressed)
        i2c_end_transfer(p->bus);
    p->is_addressed = false;
    p->bus_state = I2C_BUS_IDLE;
    p->is_bus_timed = false;
    p->stat &= ~I2C_STAT_BB;
    p->con &= ~(I2C_CON_MST | I2C_CON_STT | I2C_CON_STP);
    p->dcount = p->cnt;
    if (!p->is_rx)
        i2c_fifo_reset(p);
    if (!p->is_count_stop)
        return;
    if (!p->is_rx || !p->fifo_count) {
        p->stat |= I2C_STAT_ARDY;
    } else {
        p->is_ardy_on_empty = true;
    }
}

/* SPRU681B section 2.7.6: at DCOUNT 0 the master stops if STP is set, otherwise it holds SCL low and sets ARDY. */
static void i2c_end_count(TiI2c *p) {
    if (p->con & I2C_CON_STP) {
        i2c_bus_stop(p, !i2c_is_repeat_mode(p));
        return;
    }
    p->is_rx_end = true;
    p->dcount = p->cnt;
    if (!p->is_rx)
        i2c_fifo_reset(p);
    p->stat |= I2C_STAT_ARDY;
    i2c_bus_hold(p);
}

/*
 * SPRU681B section 2.7.3: the master moves the next byte unless DCOUNT is used up. An empty transmit FIFO (XUDF) or a
 * full receive FIFO (ROVR) holds SCL low until the MPU writes or reads I2C_DATA.
 */
static void i2c_next_byte(TiI2c *p) {
    bool is_repeat_stop = i2c_is_repeat_mode(p) && (p->con & I2C_CON_STP);

    if (is_repeat_stop || (!i2c_is_repeat_mode(p) && p->dcount == 0)) {
        i2c_end_count(p);
        return;
    }
    if (p->is_rx) {
        if (p->fifo_count == I2C_FIFO_BYTES) {
            p->stat |= I2C_STAT_ROVR;
            i2c_bus_hold(p);
            return;
        }
    } else {
        if (!p->fifo_count) {
            p->stat |= I2C_STAT_XUDF;
            i2c_bus_hold(p);
            return;
        }
        p->tx_shift = i2c_fifo_pop(p);
    }
    i2c_bus_schedule(p, I2C_BUS_DATA, I2C_BYTE_BITS);
}

/* A restart to another address ends the transfer of the previous target first; the bus core keeps its target. */
static void i2c_finish_address(TiI2c *p) {
    uint8_t address = p->sa & I2C_ADDRESS_7BIT_MASK;

    p->con &= ~I2C_CON_STT;
    if (p->is_addressed && p->address != address) {
        i2c_end_transfer(p->bus);
        p->is_addressed = false;
    }
    if (i2c_start_transfer(p->bus, address, p->is_rx)) {
        DEBUG_LOG(&p->dbg, "NACK for address %02X\n", address);
        p->stat |= I2C_STAT_NACK;
        i2c_bus_hold(p);
        return;
    }
    p->is_addressed = true;
    p->address = address;
    i2c_next_byte(p);
}

/* The master acknowledges every received byte except the last one of DCOUNT. */
static void i2c_finish_data(TiI2c *p) {
    bool is_counted = !i2c_is_repeat_mode(p);

    if (p->is_rx) {
        uint8_t byte = i2c_recv(p->bus);

        if (is_counted && p->dcount == 1) {
            i2c_nack(p->bus);
        } else {
            i2c_ack(p->bus);
        }
        i2c_fifo_push(p, byte);
        if (is_counted)
            p->dcount--;
        i2c_next_byte(p);
        return;
    }
    bool is_nacked = i2c_send(p->bus, p->tx_shift) != 0;
    if (is_counted)
        p->dcount--;
    if (is_nacked) {
        DEBUG_LOG(&p->dbg, "NACK for data %02X\n", p->tx_shift);
        p->stat |= I2C_STAT_NACK;
        i2c_bus_hold(p);
        return;
    }
    i2c_next_byte(p);
}

static void i2c_handle_timer(void *opaque) {
    TiI2c *p = opaque;

    p->is_bus_timed = false;
    switch (p->bus_state) {
        case I2C_BUS_START:
            i2c_bus_schedule(p, I2C_BUS_ADDRESS, I2C_BYTE_BITS);
            break;
        case I2C_BUS_ADDRESS:
            i2c_finish_address(p);
            break;
        case I2C_BUS_DATA:
            i2c_finish_data(p);
            break;
        case I2C_BUS_STOP:
            i2c_finish_stop(p);
            break;
        case I2C_BUS_IDLE:
        case I2C_BUS_HELD:
            break;
    }
    i2c_update(p);
}

/* SPRU681B section 2.7.8: I2C_EN = 0 resets the controller, clears both FIFOs and returns every status bit. */
static void i2c_disable(TiI2c *p) {
    i2c_bus_abort(p);
    i2c_fifo_reset(p);
    p->stat = 0;
    p->is_ardy_on_empty = false;
    p->is_tx_requested = false;
    p->is_rx_requested = false;
    p->dcount = p->cnt;
}

/* SPRU681B Tables 15 and 16: STT starts or restarts, STP alone ends a held transfer or a repeat-mode stream. */
static void i2c_write_con(TiI2c *p, uint16_t value) {
    bool was_enabled = i2c_is_enabled(p);

    p->con = value;
    if (!i2c_is_enabled(p)) {
        if (was_enabled)
            i2c_disable(p);
        return;
    }
    if (!(p->con & I2C_CON_MST))
        return;
    /*
     * SPRU681B section 2.7.8: a bus held after DCOUNT reached 0 takes a restart or a stop at once. A bus held for data
     * (XUDF, ROVR) keeps the transfer; STP then stops it once DCOUNT passes 0.
     */
    bool is_count_held = p->bus_state == I2C_BUS_HELD && !(p->stat & (I2C_STAT_XUDF | I2C_STAT_ROVR));
    if ((p->con & I2C_CON_STT) && (p->bus_state == I2C_BUS_IDLE || is_count_held)) {
        i2c_bus_start(p);
    } else if ((p->con & I2C_CON_STP) && is_count_held) {
        i2c_bus_stop(p, false);
    }
}

/* SPRU681B section 2.7.7: a word write stores two bytes in BE order, a byte write the last odd byte. */
static void i2c_write_data(TiI2c *p, uint16_t value, unsigned size) {
    bool is_big_endian = p->con & I2C_CON_BE;
    uint8_t bytes[I2C_WORD_BYTES] = { value, value >> 8 };

    if (size == I2C_WORD_BYTES && is_big_endian) {
        bytes[0] = value >> 8;
        bytes[1] = value;
    }
    if (I2C_FIFO_BYTES - p->fifo_count < size)
        DEBUG_GUEST_ERROR(&p->dbg, "I2C_DATA write with a full FIFO\n");
    for (unsigned i = 0; i < size && p->fifo_count < I2C_FIFO_BYTES; i++)
        i2c_fifo_push(p, bytes[i]);
    p->is_tx_requested = false;
    if (p->stat & I2C_STAT_XUDF) {
        p->stat &= ~I2C_STAT_XUDF;
        i2c_next_byte(p);
    }
}

/*
 * SPRU681B sections 2.7.3 and 2.7.7: a read takes up to two bytes; a single byte sets SBD and leaves the other byte
 * 0x00. A read of an empty FIFO returns the previous value.
 */
static uint16_t i2c_read_data(TiI2c *p) {
    bool is_big_endian = p->con & I2C_CON_BE;

    if (!p->fifo_count)
        return p->last_read;
    uint8_t first = i2c_fifo_pop(p);
    uint8_t second = 0;
    if (p->fifo_count) {
        second = i2c_fifo_pop(p);
        p->stat &= ~I2C_STAT_SBD;
    } else {
        p->stat |= I2C_STAT_SBD;
    }
    p->last_read = is_big_endian ? ((first << 8) | second) : (first | (second << 8));
    p->is_rx_requested = false;
    if (p->is_ardy_on_empty && !p->fifo_count) {
        p->is_ardy_on_empty = false;
        p->stat |= I2C_STAT_ARDY;
    }
    if (p->stat & I2C_STAT_ROVR) {
        p->stat &= ~I2C_STAT_ROVR;
        i2c_next_byte(p);
    }
    return p->last_read;
}

/*
 * SPRU681B section 2.7.4 and Table 9: I2C_IV returns the enabled flag of highest priority and clears it; RRDY and
 * XRDY follow the FIFO. An ARDY code also clears SBD. A flag still pending raises a new interrupt.
 */
static uint16_t i2c_read_iv(TiI2c *p) {
    uint16_t flags = i2c_get_stat(p) & p->ie & I2C_INTERRUPT_FLAGS;

    if (!flags)
        return I2C_IV_INTCODE_NONE;
    int bit = ctz32(flags);
    uint16_t flag = BIT(bit);
    p->stat &= ~(flag & (I2C_STAT_AL | I2C_STAT_NACK | I2C_STAT_ARDY));
    if (flag == I2C_STAT_ARDY)
        p->stat &= ~I2C_STAT_SBD;
    p->irq_flags = 0;
    return I2C_IV_INTCODE_AL + bit;
}

/* SPRU681B section 2.7.5: enabling a DMA channel disables the matching data interrupt. */
static void i2c_write_buf(TiI2c *p, uint16_t value) {
    p->buf = value;
    if (value & I2C_BUF_XDMA_EN)
        p->ie &= ~I2C_IE_XRDY_IE;
    if (value & I2C_BUF_RDMA_EN)
        p->ie &= ~I2C_IE_RRDY_IE;
}

static void i2c_write_systest(TiI2c *p, uint16_t value) {
    if ((value & I2C_SYSTEST_ST_EN) && (value & I2C_SYSTEST_TMODE))
        DEBUG_UNIMP(&p->dbg, "system test mode %u\n", (value & I2C_SYSTEST_TMODE) >> I2C_SYSTEST_TMODE_SHIFT);
    p->systest = value;
}

/* SPRU681B section 2.7.6: DCOUNT reads back the bytes still to move during a transfer. */
static uint64_t i2c_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiI2c *p = opaque;
    uint64_t value;

    switch (addr) {
        case I2C_REV:
            return p->revision;
        case I2C_IE:
            return p->ie;
        case I2C_STAT:
            return i2c_get_stat(p);
        case I2C_IV:
            value = i2c_read_iv(p);
            i2c_update(p);
            return value;
        case I2C_BUF:
            return p->buf;
        case I2C_CNT:
            return p->dcount;
        case I2C_DATA:
            value = i2c_read_data(p);
            i2c_update(p);
            return value;
        case I2C_CON:
            return p->con;
        case I2C_OA:
            return p->oa;
        case I2C_SA:
            return p->sa;
        case I2C_PSC:
            return p->psc;
        case I2C_SCLL:
            return p->scll;
        case I2C_SCLH:
            return p->sclh;
        case I2C_SYSTEST:
            return p->systest;
        default:
            return 0;
    }
}

static void i2c_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    TiI2c *p = opaque;

    if (p->is_held_in_reset)
        return;
    switch (addr) {
        case I2C_IE:
            p->ie = value;
            break;
        case I2C_BUF:
            i2c_write_buf(p, value);
            break;
        case I2C_CNT:
            p->cnt = value;
            if (p->bus_state == I2C_BUS_IDLE)
                p->dcount = value;
            break;
        case I2C_DATA:
            i2c_write_data(p, value, size);
            break;
        case I2C_CON:
            i2c_write_con(p, value);
            break;
        case I2C_OA:
            p->oa = value;
            break;
        case I2C_SA:
            p->sa = value;
            break;
        case I2C_PSC:
            p->psc = value;
            break;
        case I2C_SCLL:
            p->scll = value;
            break;
        case I2C_SCLH:
            p->sclh = value;
            break;
        case I2C_SYSTEST:
            i2c_write_systest(p, value);
            break;
        default:
            return;
    }
    i2c_update(p);
}

static const MemoryRegionOps i2c_io_ops = {
    .read = i2c_io_read,
    .write = i2c_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 2,
    },
};

static void i2c_handle_clock(void *opaque, ClockEvent _event) {
    TiI2c *p = opaque;

    if (p->is_bus_timed)
        i2c_bus_arm(p);
}

/* SPRU681B sections 2.7.1-2.7.14: every register resets to 0 except I2C_SA (0x3FF). */
static void i2c_reset(TiI2c *p) {
    i2c_disable(p);
    p->ie = 0;
    p->buf = 0;
    p->cnt = 0;
    p->dcount = 0;
    p->con = 0;
    p->oa = 0;
    p->sa = I2C_SA_RESET;
    p->psc = 0;
    p->scll = 0;
    p->sclh = 0;
    p->systest = 0;
    p->last_read = 0;
    p->irq_flags = 0;
}

/* SPRU678A Table 14: MPU_PER_RST resets the MPU TIPB peripherals. */
static void i2c_handle_nreset(void *opaque, int _n, int level) {
    TiI2c *p = opaque;

    p->is_held_in_reset = !level;
    if (p->is_held_in_reset)
        i2c_reset(p);
}

/* The bus signals travel as I2C bus transactions; the pin lines only route the bus through the pads. */
static void i2c_handle_pin(void *_opaque, int _n, int _level) {
}

static const char *const i2c_lines[I2C_PINS] = {
    [I2C_PIN_SCL] = "SCL",
    [I2C_PIN_SDA] = "SDA",
};

static void i2c_init(Object *obj) {
    TiI2c *p = TI_I2C(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &i2c_io_ops, p, TYPE_TI_I2C, I2C_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(dev, "clk", i2c_handle_clock, p, ClockUpdate);
    qdev_init_gpio_out_named(dev, &p->dma_tx, "DMA_TX", 1);
    qdev_init_gpio_out_named(dev, &p->dma_rx, "DMA_RX", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_nreset, "NRESET", 1);
    for (int i = 0; i < I2C_PINS; i++) {
        qdev_init_gpio_out_named(dev, &p->pins[i], i2c_lines[i], 1);
        qdev_init_gpio_in_named(dev, i2c_handle_pin, i2c_lines[i], 1);
    }
    p->bus = i2c_init_bus(dev, "I2C");
    timer_init_ns(&p->timer, QEMU_CLOCK_VIRTUAL, i2c_handle_timer, p);
}

static void i2c_realize(DeviceState *dev, Error **_errp) {
    TiI2c *p = TI_I2C(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_i2c_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, i2c_lines, BUS(p->bus));
}

/* NRESET is a level driven by the clock module; reset keeps it. */
static void i2c_reset_hold(Object *obj, ResetType _type) {
    i2c_reset(TI_I2C(obj));
}

static const Property i2c_properties[] = {
    DEFINE_PROP_UINT8("revision", TiI2c, revision, 0),
};

static void i2c_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = i2c_realize;
    device_class_set_props(dc, i2c_properties);
    RESETTABLE_CLASS(klass)->phases.hold = i2c_reset_hold;
}

static const TypeInfo i2c_types[] = {
    {
        .name = TYPE_TI_I2C,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiI2c),
        .instance_init = i2c_init,
        .class_init = i2c_class_init,
    },
};

DEFINE_TYPES(i2c_types)
