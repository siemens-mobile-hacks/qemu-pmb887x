/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define STATUS_BITS (W218X_I2C_CNTL_0_I2C_DONE | W218X_I2C_CNTL_0_I2C_NACK | W218X_I2C_CNTL_0_I2C_HALT)
#define COMMAND_BITS (W218X_I2C_CNTL_0_I2C_SOFT_RST | STATUS_BITS)
/* Measured on a W2182: a larger count reads as many bytes as this one. */
#define DATA_COUNT_MAX 15

/* Measured on a W2182: durations in phases of PRESCALE[7:0] * PRESCALE[15:8] system clocks. */
#define START_PHASES 4
#define WRITE_BYTE_PHASES 39
#define READ_BYTE_PHASES 42
#define END_PHASES 1
#define STOP_PHASES 4

static uint32_t i2c_get_address_bytes(W218xState *s) {
    uint32_t counts = s->mm[W218X_I2C_CNTL_1 / 4];

    return (counts & W218X_I2C_CNTL_1_I2C_ADDR_COUNT) >> W218X_I2C_CNTL_1_I2C_ADDR_COUNT_SHIFT;
}

static uint32_t i2c_get_data_bytes(W218xState *s) {
    return MIN(s->mm[W218X_I2C_CNTL_1 / 4] & W218X_I2C_CNTL_1_I2C_DATA_COUNT, DATA_COUNT_MAX);
}

static uint32_t i2c_get_phase_clocks(W218xState *s) {
    uint32_t prescale = s->mm[W218X_I2C_CNTL_0 / 4] >> W218X_I2C_CNTL_0_I2C_PRESCALE_SHIFT;

    return extract32(prescale, 0, 8) * extract32(prescale, 8, 8);
}

static void i2c_schedule(W218xState *s, uint32_t phases) {
    uint64_t clocks = (uint64_t) phases * i2c_get_phase_clocks(s);
    int64_t duration_ns = muldiv64(clocks, NANOSECONDS_PER_SECOND, w218x_clock_get_system_hz(s));

    timer_mod(&s->i2c.byte_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
}

static bool i2c_is_receiving(W218xState *s) {
    bool is_receive = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_RECEIVE) != 0;

    return is_receive && s->i2c.bytes_done >= i2c_get_address_bytes(s);
}

static bool i2c_can_start(W218xState *s) {
    W218xI2c *i2c = &s->i2c;

    if (i2c->is_active || !(s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_GO))
        return false;
    if (!i2c->scl_level || !i2c->sda_level)
        return false;
    /* Measured on a W2182: without address or data bytes and with a zero prescale the transfer never ends. */
    return i2c_get_address_bytes(s) && i2c_get_data_bytes(s) && i2c_get_phase_clocks(s);
}

static void i2c_update(W218xState *s) {
    if (!i2c_can_start(s))
        return;

    bool has_start = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_START) != 0;

    s->i2c.is_active = true;
    s->i2c.bytes_done = 0;
    s->i2c.result = 0;
    i2c_schedule(s, (has_start ? START_PHASES : 0) + WRITE_BYTE_PHASES);
}

static void i2c_schedule_end(W218xState *s, uint32_t result) {
    bool has_stop = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_STOP) != 0;

    s->i2c.result = result;
    i2c_schedule(s, END_PHASES + (has_stop ? STOP_PHASES : 0));
}

static void i2c_finish(W218xState *s) {
    W218xI2c *i2c = &s->i2c;
    uint32_t *control = &s->mm[W218X_I2C_CNTL_0 / 4];

    if ((*control & W218X_I2C_CNTL_0_I2C_STOP) || i2c->result == W218X_I2C_CNTL_0_I2C_NACK)
        i2c_end_transfer(i2c->bus);
    i2c->is_active = false;
    i2c->write_index = 0;
    i2c->read_index = 0;
    *control = (*control & ~W218X_I2C_CNTL_0_I2C_GO) | i2c->result;
}

static bool i2c_send_byte(W218xState *s, uint8_t value) {
    bool is_start = s->i2c.bytes_done == 0 && (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_START);

    if (is_start)
        return i2c_start_transfer(s->i2c.bus, value >> 1, value & 1) == 0;
    return i2c_send(s->i2c.bus, value) == 0;
}

static void i2c_handle_byte_end(void *opaque) {
    W218xState *s = opaque;
    W218xI2c *i2c = &s->i2c;

    if (i2c->result) {
        i2c_finish(s);
        return;
    }

    if (i2c_is_receiving(s)) {
        i2c->fifo[i2c->bytes_done - i2c_get_address_bytes(s)] = i2c_recv(i2c->bus);
    } else if (!i2c_send_byte(s, i2c->fifo[i2c->bytes_done % W218X_I2C_FIFO_BYTES])) {
        i2c_schedule_end(s, W218X_I2C_CNTL_0_I2C_NACK);
        return;
    }

    i2c->bytes_done++;
    if (i2c->bytes_done == i2c_get_address_bytes(s) + i2c_get_data_bytes(s)) {
        if (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_RECEIVE)
            i2c_nack(i2c->bus);
        i2c_schedule_end(s, W218X_I2C_CNTL_0_I2C_DONE);
        return;
    }
    i2c_schedule(s, i2c_is_receiving(s) ? READ_BYTE_PHASES : WRITE_BYTE_PHASES);
}

static void i2c_stop(W218xState *s) {
    timer_del(&s->i2c.byte_timer);
    i2c_end_transfer(s->i2c.bus);
    s->i2c.is_active = false;
}

void w218x_i2c_write_control(W218xState *s, uint32_t value) {
    uint32_t *control = &s->mm[W218X_I2C_CNTL_0 / 4];
    uint32_t status = *control & STATUS_BITS & ~value;

    if (value & W218X_I2C_CNTL_0_I2C_SOFT_RST)
        w218x_i2c_reset(s);
    if (value & W218X_I2C_CNTL_0_I2C_ABORT) {
        status |= s->i2c.is_active ? W218X_I2C_CNTL_0_I2C_DONE : 0;
        value &= ~W218X_I2C_CNTL_0_I2C_GO;
        i2c_stop(s);
    }
    *control = (value & ~COMMAND_BITS) | status;
    i2c_update(s);
}

void w218x_i2c_write_data(W218xState *s, uint8_t value) {
    W218xI2c *i2c = &s->i2c;

    i2c->fifo[i2c->write_index] = value;
    i2c->write_index = (i2c->write_index + 1) % W218X_I2C_FIFO_BYTES;
}

uint8_t w218x_i2c_read_data(W218xState *s) {
    W218xI2c *i2c = &s->i2c;
    uint8_t value = i2c->fifo[i2c->read_index];

    i2c->read_index = (i2c->read_index + 1) % W218X_I2C_FIFO_BYTES;
    return value;
}

void w218x_i2c_reset(W218xState *s) {
    i2c_stop(s);
    s->i2c.write_index = 0;
    s->i2c.read_index = 0;
}

static void i2c_handle_scl(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->i2c.scl_level = level != 0;
    i2c_update(s);
}

static void i2c_handle_sda(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->i2c.sda_level = level != 0;
    i2c_update(s);
}

void w218x_i2c_init(W218xState *s) {
    static const char *const lines[I2C_PINS] = {
        [I2C_PIN_SCL] = "SCL",
        [I2C_PIN_SDA] = "SDA",
    };
    DeviceState *dev = DEVICE(s);

    s->i2c.bus = i2c_init_bus(dev, "I2C");
    qdev_init_gpio_in_named(dev, i2c_handle_scl, "SCL", 1);
    qdev_init_gpio_in_named(dev, i2c_handle_sda, "SDA", 1);
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, lines, BUS(s->i2c.bus));
    timer_init_ns(&s->i2c.byte_timer, QEMU_CLOCK_VIRTUAL, i2c_handle_byte_end, s);
}
