/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define STATUS_BITS (W218X_I2C_CNTL_0_I2C_DONE | W218X_I2C_CNTL_0_I2C_NACK | W218X_I2C_CNTL_0_I2C_HALT)
#define COMMAND_BITS (W218X_I2C_CNTL_0_I2C_SOFT_RST | STATUS_BITS)
/* Measured on a W2182: a larger count moves as many bytes as this one, and the largest one ends without a status. */
#define DATA_COUNT_MAX 15
#define DATA_COUNT_WITHOUT_STATUS 31
/* Measured on a W2182: bit 2 of I2C_ADDR_COUNT changes nothing. */
#define ADDRESS_COUNT_MASK 3

/*
 * Measured on a W2182: a transfer runs in phases, a quarter of an SCL period each. A phase takes
 * PRESCALE[7:0] * (PRESCALE[15:8] + 3/4) system clocks.
 */
#define START_PHASES 4
#define WRITE_BYTE_PHASES 36
#define READ_BYTE_PHASES 38
#define ACK_COUNT_PHASES 4
#define END_PHASES 1
#define STOP_PHASES 4
#define TIME_LIMIT_PHASES 2048
#define TIME_LIMIT_ENDLESS 0xFF
/* Measured on a W2182: with a smaller prescale half a transfer never ends. */
#define PRESCALE_HALF_MIN 2

static uint32_t i2c_get_address_bytes(W218xState *s) {
    uint32_t counts = s->mm[W218X_I2C_CNTL_1 / 4];

    return (counts >> W218X_I2C_CNTL_1_I2C_ADDR_COUNT_SHIFT) & ADDRESS_COUNT_MASK;
}

static uint32_t i2c_get_data_count(W218xState *s) {
    return s->mm[W218X_I2C_CNTL_1 / 4] & W218X_I2C_CNTL_1_I2C_DATA_COUNT;
}

static uint32_t i2c_get_data_bytes(W218xState *s) {
    return MIN(i2c_get_data_count(s), DATA_COUNT_MAX);
}

static uint32_t i2c_get_prescale_low(W218xState *s) {
    return extract32(s->mm[W218X_I2C_CNTL_0 / 4], W218X_I2C_CNTL_0_I2C_PRESCALE_SHIFT, 8);
}

static uint32_t i2c_get_prescale_high(W218xState *s) {
    return extract32(s->mm[W218X_I2C_CNTL_0 / 4], W218X_I2C_CNTL_0_I2C_PRESCALE_SHIFT + 8, 8);
}

static void i2c_schedule(W218xState *s, uint32_t phases) {
    uint64_t quarter_clocks = (uint64_t) phases * i2c_get_prescale_low(s) * (4 * i2c_get_prescale_high(s) + 3);
    int64_t duration_ns = muldiv64(quarter_clocks, NANOSECONDS_PER_SECOND, 4 * w218x_clock_get_system_hz(s));

    timer_mod(&s->i2c.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
}

/* Measured on a W2182: I2C_GO clears without a status bit after I2C_TIME_LIMIT / 2 + 1 units. */
static void i2c_schedule_time_limit(W218xState *s) {
    uint32_t limit = s->mm[W218X_I2C_CNTL_1 / 4] >> W218X_I2C_CNTL_1_I2C_TIME_LIMIT_SHIFT;

    if (limit != TIME_LIMIT_ENDLESS && i2c_get_prescale_low(s) && i2c_get_prescale_high(s))
        i2c_schedule(s, (limit / 2 + 1) * TIME_LIMIT_PHASES);
}

static uint32_t i2c_get_acknowledge_count(W218xState *s) {
    return (s->mm[W218X_I2C_CNTL_1 / 4] & W218X_I2C_CNTL_1_I2C_ACK_COUNT) >> W218X_I2C_CNTL_1_I2C_ACK_COUNT_SHIFT;
}

static bool i2c_has_acknowledge_wait(W218xState *s) {
    return (s->mm[W218X_I2C_CNTL_1 / 4] & W218X_I2C_CNTL_1_I2C_ACK_WAIT) != 0;
}

static uint32_t i2c_get_write_byte_phases(W218xState *s) {
    uint32_t wait_phases = i2c_has_acknowledge_wait(s) ? i2c_get_acknowledge_count(s) * ACK_COUNT_PHASES : 0;

    return WRITE_BYTE_PHASES + wait_phases;
}

static bool i2c_is_receiving(W218xState *s) {
    bool is_receive = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_RECEIVE) != 0;

    return is_receive && s->i2c.bytes_done >= i2c_get_address_bytes(s);
}

static uint32_t i2c_get_byte_phases(W218xState *s) {
    return i2c_is_receiving(s) ? READ_BYTE_PHASES : i2c_get_write_byte_phases(s);
}

static bool i2c_is_bus_free(W218xState *s) {
    uint32_t pad = s->mm[W218X_I2C_PAD / 4];

    if (!(pad & W218X_I2C_PAD_I2C_SCHMEN) || (pad & W218X_I2C_PAD_UNK11))
        return false;
    if (s->mm[W218X_CAMERA_CNTL / 4] & W218X_CAMERA_CNTL_UNK2)
        return false;
    return s->i2c.scl_level && s->i2c.sda_level;
}

static void i2c_finish(W218xState *s) {
    W218xI2c *i2c = &s->i2c;
    uint32_t *control = &s->mm[W218X_I2C_CNTL_0 / 4];
    uint32_t status = i2c->result;

    if ((*control & W218X_I2C_CNTL_0_I2C_STOP) || i2c->result != W218X_I2C_CNTL_0_I2C_DONE)
        i2c_end_transfer(i2c->bus);
    if (i2c_get_data_count(s) == DATA_COUNT_WITHOUT_STATUS)
        status &= ~W218X_I2C_CNTL_0_I2C_DONE;
    i2c->state = W218X_I2C_IDLE;
    i2c->write_index = 0;
    i2c->read_index = 0;
    *control = (*control & ~W218X_I2C_CNTL_0_I2C_GO) | status;
    i2c->result = 0;
    /* Measured on a W2182: a disabled I2C_DATA interrupt does not reach the status. */
    if (s->mm[W218X_GEN_INT_CNTL / 4] & W218X_GEN_INT_CNTL_I2C_DATA_INT_EN) {
        s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_I2C_DATA_STAT;
        w218x_irq_update(s);
    }
}

static void i2c_start(W218xState *s) {
    bool has_start = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_START) != 0;

    timer_del(&s->i2c.timer);
    s->i2c.bytes_done = 0;
    s->i2c.is_aborted = false;
    if (i2c_get_prescale_low(s) < PRESCALE_HALF_MIN || i2c_get_prescale_high(s) < PRESCALE_HALF_MIN) {
        s->i2c.state = W218X_I2C_STUCK;
        return;
    }
    /* Measured on a W2182: a transfer without data bytes ends at once without a status. */
    if (!i2c_get_data_count(s)) {
        i2c_finish(s);
        return;
    }
    s->i2c.state = W218X_I2C_RUNNING;
    i2c_schedule(s, (has_start ? START_PHASES : 0) + i2c_get_byte_phases(s));
}

/* A transfer waits for a free bus until the time limit. */
void w218x_i2c_update(W218xState *s) {
    W218xI2c *i2c = &s->i2c;
    bool is_requested = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_GO) != 0;

    if (i2c->state == W218X_I2C_RUNNING)
        return;
    if (!is_requested) {
        timer_del(&i2c->timer);
        i2c->state = W218X_I2C_IDLE;
        return;
    }
    if (i2c->state == W218X_I2C_STUCK)
        return;
    if (i2c_is_bus_free(s)) {
        i2c_start(s);
    } else if (i2c->state == W218X_I2C_IDLE) {
        i2c->state = W218X_I2C_BLOCKED;
        i2c_schedule_time_limit(s);
    }
}

static void i2c_schedule_end(W218xState *s, uint32_t result) {
    bool has_stop = (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_STOP) != 0;

    s->i2c.result = result;
    i2c_schedule(s, END_PHASES + (has_stop ? STOP_PHASES : 0));
}

static bool i2c_send_byte(W218xState *s, uint8_t value) {
    bool is_start = s->i2c.bytes_done == 0 && (s->mm[W218X_I2C_CNTL_0 / 4] & W218X_I2C_CNTL_0_I2C_START);

    if (is_start)
        return i2c_start_transfer(s->i2c.bus, value >> 1, value & 1) == 0;
    return i2c_send(s->i2c.bus, value) == 0;
}

static void i2c_handle_byte_end(W218xState *s) {
    W218xI2c *i2c = &s->i2c;
    uint32_t byte_count = i2c_get_address_bytes(s) + i2c_get_data_bytes(s);
    bool is_last = i2c->bytes_done + 1 >= byte_count;

    if (i2c_is_receiving(s)) {
        i2c->fifo[(i2c->bytes_done - i2c_get_address_bytes(s)) % W218X_I2C_FIFO_BYTES] = i2c_recv(i2c->bus);
        if (is_last || i2c->is_aborted) {
            i2c_nack(i2c->bus);
            i2c_schedule_end(s, i2c->is_aborted ? W218X_I2C_CNTL_0_I2C_NACK : W218X_I2C_CNTL_0_I2C_DONE);
            return;
        }
    } else {
        if (i2c_get_acknowledge_count(s) && !i2c_has_acknowledge_wait(s)) {
            i2c->state = W218X_I2C_STUCK;
            i2c_schedule_time_limit(s);
            return;
        }
        if (!i2c_send_byte(s, i2c->fifo[i2c->bytes_done % W218X_I2C_FIFO_BYTES])) {
            i2c_schedule_end(s, W218X_I2C_CNTL_0_I2C_NACK | (is_last ? W218X_I2C_CNTL_0_I2C_DONE : 0));
            return;
        }
        if (is_last) {
            i2c_schedule_end(s, W218X_I2C_CNTL_0_I2C_DONE);
            return;
        }
    }

    i2c->bytes_done++;
    i2c_schedule(s, i2c_get_byte_phases(s));
}

static void i2c_handle_timer(void *opaque) {
    W218xState *s = opaque;

    if (s->i2c.state == W218X_I2C_RUNNING && !s->i2c.result) {
        i2c_handle_byte_end(s);
    } else {
        i2c_finish(s);
    }
}

static void i2c_stop(W218xState *s) {
    timer_del(&s->i2c.timer);
    i2c_end_transfer(s->i2c.bus);
    s->i2c.state = W218X_I2C_IDLE;
    s->i2c.result = 0;
}

void w218x_i2c_write_control(W218xState *s, uint32_t value) {
    uint32_t *control = &s->mm[W218X_I2C_CNTL_0 / 4];
    uint32_t status = *control & STATUS_BITS & ~value;

    if (value & W218X_I2C_CNTL_0_I2C_SOFT_RST)
        w218x_i2c_reset(s);
    /* Measured on a W2182: an aborted write runs to its end, an aborted read ends after its byte. */
    if (value & W218X_I2C_CNTL_0_I2C_ABORT) {
        value &= ~W218X_I2C_CNTL_0_I2C_GO;
        s->i2c.is_aborted = true;
    }
    /* Measured on a W2182: an old status stops the next transfer. */
    if (status & (W218X_I2C_CNTL_0_I2C_DONE | W218X_I2C_CNTL_0_I2C_NACK))
        value &= ~W218X_I2C_CNTL_0_I2C_GO;
    *control = (value & ~COMMAND_BITS) | status;
    /* Measured on a W2182: the chip goes silent. */
    if ((value & W218X_I2C_CNTL_0_I2C_GO) && (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_I2C)) {
        s->is_silent = true;
        return;
    }
    w218x_i2c_update(s);
}

uint32_t w218x_i2c_read_pad(W218xState *s) {
    uint32_t value = s->mm[W218X_I2C_PAD / 4] & ~W218X_I2C_PAD_UNK12;

    return value | (s->i2c.state != W218X_I2C_IDLE ? W218X_I2C_PAD_UNK12 : 0);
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
    w218x_i2c_update(s);
}

static void i2c_handle_sda(void *opaque, int _n, int level) {
    W218xState *s = W218X(opaque);

    s->i2c.sda_level = level != 0;
    w218x_i2c_update(s);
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
    timer_init_ns(&s->i2c.timer, QEMU_CLOCK_VIRTUAL, i2c_handle_timer, s);
}
