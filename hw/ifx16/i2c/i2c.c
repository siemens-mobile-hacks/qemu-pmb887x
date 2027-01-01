/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pinmux.h"
#include "hw/core/qdev-clock.h"
#include "hw/i2c/i2c.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "regs.h"

#define TYPE_PMB7850_I2C "pmb7850-i2c"
OBJECT_DECLARE_SIMPLE_TYPE(Pmb7850I2c, PMB7850_I2C)

#define I2C_WORDS 64
#define I2C_TXBUF_SIZE (I2C_WORDS * 2)
#define I2C_FLAGS (I2C_STAT_DONE | I2C_STAT_RXRDY | I2C_STAT_ERROR)
#define I2C_WORD_READ BIT(0)
#define I2C_WORD_START BIT(8)
#define I2C_WORD_BITS 16
#define I2C_BYTE_BITS 8
#define I2C_FIRST_DATA_BIT 7
#define I2C_RELEASED_BUS_BYTE 0xFF

/* All times are measured on hardware. */
#define I2C_HALF_BIT_CLOCKS 2
#define I2C_START_HALF_BITS 2
#define I2C_ACK_SAMPLE_HALF_BITS 1
#define I2C_ACK_REST_HALF_BITS 1
#define I2C_STOP_HALF_BITS 2
#define I2C_SERIAL_END_HALF_BITS 1
#define I2C_SERIAL_GAP_HALF_BITS 4

enum I2cPhase {
    I2C_PHASE_DATA,
    I2C_PHASE_ACK,
    I2C_PHASE_STOP,
};

struct Pmb7850I2c {
    Ifx16Module parent_obj;

    Clock *clock;
    I2CBus *bus;
    qemu_irq irq;
    qemu_irq scl;
    qemu_irq sda;
    bool is_sda_open_drain;

    QEMUTimer *timer;
    int64_t deadline_ns;
    int64_t data_start_ns;
    enum I2cPhase phase;
    uint32_t word;
    bool is_receiving;
    uint8_t slave_address;

    uint16_t con;
    uint16_t stat;
    uint16_t len;
    uint16_t rxb;
    uint16_t div;
    uint16_t txbuf[I2C_WORDS];
};

static uint32_t i2c_get_requests(const Pmb7850I2c *p) {
    return ((p->stat & I2C_FLAGS) >> I2C_STAT_DONE_SHIFT) & p->con;
}

static void i2c_update(Pmb7850I2c *p, uint16_t con, uint16_t stat) {
    uint32_t old_requests = i2c_get_requests(p);

    p->con = con;
    p->stat = stat;
    if (i2c_get_requests(p) & ~old_requests)
        qemu_irq_pulse(p->irq);
}

static bool i2c_is_serial(const Pmb7850I2c *p) {
    return p->con & I2C_CON_SERIAL;
}

static uint32_t i2c_get_word_bits(const Pmb7850I2c *p) {
    return p->is_receiving ? I2C_BYTE_BITS : ((p->con & I2C_CON_BITS) >> I2C_CON_BITS_SHIFT) + 1;
}

/* Unverified: a word that runs past bit 0 or bit 15 goes on at the other end. */
static bool i2c_get_tx_bit(const Pmb7850I2c *p, uint32_t index) {
    uint32_t first = p->con & I2C_CON_UNK3 ? 0 : I2C_FIRST_DATA_BIT;
    uint32_t bit = p->con & I2C_CON_SHIFT_UP ? first + index : first - index;

    return p->txbuf[p->word] & BIT(bit % I2C_WORD_BITS);
}

static uint8_t i2c_get_tx_byte(const Pmb7850I2c *p) {
    uint8_t byte = 0;

    for (uint32_t i = 0; i < I2C_BYTE_BITS; i++)
        byte = (byte << 1) | i2c_get_tx_bit(p, i);
    return byte;
}

static bool i2c_has_start(const Pmb7850I2c *p) {
    return p->word == 0 || (p->txbuf[p->word] & I2C_WORD_START);
}

static int64_t i2c_half_bits_to_ns(const Pmb7850I2c *p, uint32_t half_bits) {
    return clock_ticks_to_ns(p->clock, (uint64_t) half_bits * I2C_HALF_BIT_CLOCKS * ((p->div & I2C_DIV_DIV) + 1));
}

static void i2c_start_phase(Pmb7850I2c *p, enum I2cPhase phase, int64_t start_ns, uint32_t half_bits) {
    p->phase = phase;
    p->deadline_ns = start_ns + i2c_half_bits_to_ns(p, half_bits);
    timer_mod(p->timer, p->deadline_ns);
}

static void i2c_start_data(Pmb7850I2c *p, int64_t start_ns) {
    uint32_t half_bits = i2c_get_word_bits(p) * 2;

    if (i2c_is_serial(p) && (p->con & I2C_CON_UNK3))
        half_bits += I2C_SERIAL_GAP_HALF_BITS;
    p->data_start_ns = start_ns;
    i2c_start_phase(p, I2C_PHASE_DATA, start_ns, half_bits);
}

static void i2c_start_word(Pmb7850I2c *p, int64_t start_ns) {
    if (!i2c_is_serial(p) && i2c_get_word_bits(p) != I2C_BYTE_BITS)
        DEBUG_UNIMP(&p->parent_obj.dbg, "I2C words of %u bits are not supported\n", i2c_get_word_bits(p));
    if (!i2c_is_serial(p) && i2c_has_start(p))
        start_ns += i2c_half_bits_to_ns(p, I2C_START_HALF_BITS);
    i2c_start_data(p, start_ns);
}

static void i2c_start_first_word(Pmb7850I2c *p) {
    p->word = 0;
    p->is_receiving = false;
    i2c_start_word(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static bool i2c_transmit_address(Pmb7850I2c *p, uint8_t byte) {
    uint8_t address = byte >> 1;

    if (i2c_bus_busy(p->bus) && address != p->slave_address)
        i2c_end_transfer(p->bus);
    p->slave_address = address;
    return i2c_start_transfer(p->bus, address, byte & 1) == 0;
}

/* A push-pull output of SDA overrides the acknowledge of the device. */
static bool i2c_transmit_byte(Pmb7850I2c *p, uint8_t byte) {
    bool is_acknowledged = i2c_has_start(p) ? i2c_transmit_address(p, byte) : i2c_send(p->bus, byte) == 0;

    return is_acknowledged && p->is_sda_open_drain;
}

static bool i2c_is_connected(const Pmb7850I2c *p) {
    return !(p->con & (I2C_CON_SERIAL | I2C_CON_UNK3));
}

static void i2c_finish_data(Pmb7850I2c *p) {
    if (p->is_receiving) {
        p->rxb = i2c_is_connected(p) ? i2c_recv(p->bus) : I2C_RELEASED_BUS_BYTE;
        i2c_update(p, p->con, p->stat | I2C_STAT_RXRDY);
    }
    if (!i2c_is_serial(p)) {
        i2c_start_phase(p, I2C_PHASE_ACK, p->deadline_ns, I2C_ACK_SAMPLE_HALF_BITS);
    } else if (p->word < (p->len & I2C_LEN_LEN)) {
        p->word++;
        i2c_start_word(p, p->deadline_ns);
    } else {
        i2c_start_phase(p, I2C_PHASE_STOP, p->deadline_ns, I2C_SERIAL_END_HALF_BITS);
    }
}

static void i2c_finish_ack(Pmb7850I2c *p) {
    int64_t next_ns = p->deadline_ns + i2c_half_bits_to_ns(p, I2C_ACK_REST_HALF_BITS);

    if (p->is_receiving) {
        i2c_nack(p->bus);
        i2c_start_phase(p, I2C_PHASE_STOP, next_ns, I2C_STOP_HALF_BITS);
        return;
    }

    if (i2c_is_connected(p) && !i2c_transmit_byte(p, i2c_get_tx_byte(p))) {
        i2c_update(p, p->con, p->stat | I2C_STAT_ERROR);
        i2c_start_phase(p, I2C_PHASE_STOP, next_ns, I2C_STOP_HALF_BITS);
    } else if (i2c_has_start(p) && (p->txbuf[p->word] & I2C_WORD_READ)) {
        p->is_receiving = true;
        i2c_start_data(p, next_ns);
    } else if (p->word < (p->len & I2C_LEN_LEN)) {
        p->word++;
        i2c_start_word(p, next_ns);
    } else {
        i2c_start_phase(p, I2C_PHASE_STOP, next_ns, I2C_STOP_HALF_BITS);
    }
}

static void i2c_finish_stop(Pmb7850I2c *p) {
    i2c_end_transfer(p->bus);
    i2c_update(p, p->con, (p->stat & ~I2C_STAT_BUSY) | I2C_STAT_DONE);
}

static void i2c_handle_timer(void *opaque) {
    Pmb7850I2c *p = opaque;

    switch (p->phase) {
        case I2C_PHASE_DATA:
            i2c_finish_data(p);
            break;

        case I2C_PHASE_ACK:
            i2c_finish_ack(p);
            break;

        case I2C_PHASE_STOP:
            i2c_finish_stop(p);
            break;
    }
}

static void i2c_stop(Pmb7850I2c *p) {
    timer_del(p->timer);
    i2c_end_transfer(p->bus);
    p->stat = 0;
}

static void i2c_write_status(Pmb7850I2c *p, uint32_t value) {
    if (p->con & I2C_CON_RESET)
        return;

    bool is_started = (value & I2C_STAT_BUSY) && !(p->stat & I2C_STAT_BUSY);
    i2c_update(p, p->con, (value & (I2C_FLAGS | I2C_STAT_BUSY)) | (p->stat & I2C_STAT_BUSY));
    if (is_started)
        i2c_start_first_word(p);
}

static uint32_t i2c_read(Ifx16Module *module, uint32_t offset) {
    Pmb7850I2c *p = PMB7850_I2C(module);

    switch (offset) {
        case I2C_CON:
            return p->con;
        case I2C_STAT:
            return p->stat;
        case I2C_LEN:
            return p->len;
        case I2C_RXB:
            return p->rxb;
        case I2C_DIV:
            return p->div;
        case I2C_TXBUF_BASE ... I2C_TXBUF_BASE + I2C_TXBUF_SIZE - 1:
            return p->txbuf[(offset - I2C_TXBUF_BASE) / 2];
    }
    return 0;
}

static void i2c_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    Pmb7850I2c *p = PMB7850_I2C(module);

    switch (offset) {
        case I2C_CON:
            if (value & I2C_CON_RESET)
                i2c_stop(p);
            i2c_update(p, value, p->stat);
            break;
        case I2C_STAT:
            i2c_write_status(p, value);
            break;
        case I2C_LEN:
            p->len = value;
            break;
        case I2C_DIV:
            p->div = value;
            break;
        case I2C_TXBUF_BASE ... I2C_TXBUF_BASE + I2C_TXBUF_SIZE - 1:
            p->txbuf[(offset - I2C_TXBUF_BASE) / 2] = value;
            break;
    }
}

static Ifx16Window i2c_get_window(uint32_t offset) {
    if (offset == I2C_TXBUF_BASE)
        return (Ifx16Window) { g_strdup("pmb7850-i2c.txbuf"), I2C_TXBUF_SIZE };
    return (Ifx16Window) { g_strdup_printf("pmb7850-i2c.%02x", offset), 2 };
}

/* SCL is low in the first half of a bit. Only the transmitted data bits are visible, all other times read as high. */
static int i2c_get_line_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    Pmb7850I2c *p = PMB7850_I2C(source);
    bool is_sending = timer_pending(p->timer) && p->phase == I2C_PHASE_DATA && !p->is_receiving;

    if (!is_sending || now_ns < p->data_start_ns || (!i2c_is_serial(p) && !i2c_is_connected(p)))
        return 1;

    uint32_t half_bit = (now_ns - p->data_start_ns) / i2c_half_bits_to_ns(p, 1);
    uint32_t bit = half_bit / 2;
    if (bit >= i2c_get_word_bits(p))
        return 1;
    return g_str_equal(line, "SCL") ? half_bit & 1 : i2c_get_tx_bit(p, bit);
}

static void i2c_set_open_drain(void *opaque, int _n, int level) {
    PMB7850_I2C(opaque)->is_sda_open_drain = level != 0;
}

/* The bus carries the bytes, the input lines have no state of their own. */
static void i2c_handle_line(void *_opaque, int _n, int _level) {
}

static void i2c_reset_hold(Object *obj, ResetType _type) {
    Pmb7850I2c *p = PMB7850_I2C(obj);

    i2c_stop(p);
    p->con = 0;
    p->len = 0;
    p->rxb = 0;
    p->div = 0;
    memset(p->txbuf, 0, sizeof(p->txbuf));
    qemu_irq_raise(p->scl);
    qemu_irq_raise(p->sda);
}

static void i2c_init(Object *obj) {
    static const char *const lines[I2C_PINS] = {
        [I2C_PIN_SCL] = "SCL",
        [I2C_PIN_SDA] = "SDA",
    };
    Pmb7850I2c *p = PMB7850_I2C(obj);
    DeviceState *dev = DEVICE(obj);

    p->clock = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, i2c_handle_timer, p);
    p->bus = i2c_init_bus(dev, NULL);
    qdev_init_gpio_out_named(dev, &p->irq, "irq", 1);
    qdev_init_gpio_in_named(dev, i2c_set_open_drain, "SDA_OPEN_DRAIN", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_line, "SCL", 1);
    qdev_init_gpio_out_named(dev, &p->scl, "SCL", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_line, "SDA", 1);
    qdev_init_gpio_out_named(dev, &p->sda, "SDA", 1);
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, lines, BUS(p->bus));
}

static const VMStateDescription vmstate_i2c = {
    .name = TYPE_PMB7850_I2C,
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_BOOL(is_sda_open_drain, Pmb7850I2c),
        VMSTATE_TIMER_PTR(timer, Pmb7850I2c),
        VMSTATE_INT64(deadline_ns, Pmb7850I2c),
        VMSTATE_INT64(data_start_ns, Pmb7850I2c),
        VMSTATE_UINT32(phase, Pmb7850I2c),
        VMSTATE_UINT32(word, Pmb7850I2c),
        VMSTATE_BOOL(is_receiving, Pmb7850I2c),
        VMSTATE_UINT8(slave_address, Pmb7850I2c),
        VMSTATE_UINT16(con, Pmb7850I2c),
        VMSTATE_UINT16(stat, Pmb7850I2c),
        VMSTATE_UINT16(len, Pmb7850I2c),
        VMSTATE_UINT16(rxb, Pmb7850I2c),
        VMSTATE_UINT16(div, Pmb7850I2c),
        VMSTATE_UINT16_ARRAY(txbuf, Pmb7850I2c, I2C_WORDS),
        VMSTATE_END_OF_LIST()
    }
};

static void i2c_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_i2c_debug_regs;
    mc->read = i2c_read;
    mc->write = i2c_write;
    mc->get_window = i2c_get_window;
    PIN_LEVEL_SOURCE_CLASS(oc)->get_level = i2c_get_line_level;
    RESETTABLE_CLASS(oc)->phases.hold = i2c_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_i2c;
}

static const TypeInfo i2c_types[] = {
    {
        .name = TYPE_PMB7850_I2C,
        .parent = TYPE_IFX16_MODULE,
        .instance_size = sizeof(Pmb7850I2c),
        .instance_init = i2c_init,
        .class_init = i2c_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_PIN_LEVEL_SOURCE },
            { }
        },
    },
};

DEFINE_TYPES(i2c_types)
