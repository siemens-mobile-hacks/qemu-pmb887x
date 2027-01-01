/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/i2c/i2c.h"

#define BYTE_BITS 8

static int bitbang_send_event(I2CTargetPort *port, enum i2c_event event) {
    I2CTargetClass *tc = I2C_TARGET_GET_CLASS(port->target);

    return tc->event ? tc->event(port->target, event) : 0;
}

static void bitbang_finish(I2CTargetPort *port) {
    if (port->bitbang.is_addressed)
        bitbang_send_event(port, I2C_FINISH);
    port->bitbang.is_addressed = false;
}

static bool bitbang_receive_address(I2CTargetPort *port, uint8_t byte) {
    I2CTargetBitbang *bitbang = &port->bitbang;
    bool is_read = byte & 1;

    if ((byte >> 1) != *port->address) {
        bitbang_finish(port);
        return false;
    }
    bitbang->is_addressed = true;
    bitbang->phase = is_read ? I2C_TARGET_READ : I2C_TARGET_WRITE;
    return bitbang_send_event(port, is_read ? I2C_START_RECV : I2C_START_SEND) == 0;
}

static bool bitbang_receive_byte(I2CTargetPort *port, uint8_t byte) {
    I2CTargetClass *tc = I2C_TARGET_GET_CLASS(port->target);

    if (port->bitbang.phase == I2C_TARGET_ADDRESS)
        return bitbang_receive_address(port, byte);
    return tc->send && tc->send(port->target, byte) == 0;
}

static uint8_t bitbang_read_byte(I2CTargetPort *port) {
    I2CTargetClass *tc = I2C_TARGET_GET_CLASS(port->target);

    return tc->recv ? tc->recv(port->target) : 0xFF;
}

static void bitbang_drive_sda(I2CTargetPort *port, bool level) {
    qemu_set_irq(port->bitbang.sda_output, level ? PIN_NET_RELEASED : PIN_NET_LOW);
}

static void bitbang_sample_bit(I2CTargetPort *port) {
    I2CTargetBitbang *bitbang = &port->bitbang;

    if (bitbang->phase != I2C_TARGET_READ) {
        if (bitbang->bit < BYTE_BITS)
            bitbang->byte = (bitbang->byte << 1) | bitbang->sda;
    } else if (bitbang->bit == BYTE_BITS && bitbang->sda) {
        bitbang_send_event(port, I2C_NACK);
        bitbang->phase = I2C_TARGET_IDLE;
    }
    bitbang->bit++;
}

/* The target changes SDA only while SCL is low. */
static void bitbang_advance_bit(I2CTargetPort *port) {
    I2CTargetBitbang *bitbang = &port->bitbang;

    if (bitbang->bit == BYTE_BITS && bitbang->phase != I2C_TARGET_READ) {
        bool is_acknowledged = bitbang_receive_byte(port, bitbang->byte);

        if (!is_acknowledged)
            bitbang->phase = I2C_TARGET_IDLE;
        bitbang_drive_sda(port, !is_acknowledged);
        return;
    }
    if (bitbang->bit > BYTE_BITS) {
        bitbang->bit = 0;
        if (bitbang->phase == I2C_TARGET_READ)
            bitbang->byte = bitbang_read_byte(port);
    }

    bool is_sending = bitbang->phase == I2C_TARGET_READ && bitbang->bit < BYTE_BITS;
    bitbang_drive_sda(port, !is_sending || (bitbang->byte & (0x80 >> bitbang->bit)));
}

static void bitbang_handle_scl(void *opaque, int _n, int level) {
    I2CTargetPort *port = opaque;
    I2CTargetBitbang *bitbang = &port->bitbang;

    if (bitbang->scl == (level != 0))
        return;
    bitbang->scl = level != 0;
    if (bitbang->phase == I2C_TARGET_IDLE)
        return;
    if (bitbang->scl) {
        bitbang_sample_bit(port);
    } else {
        bitbang_advance_bit(port);
    }
}

static void bitbang_handle_sda(void *opaque, int _n, int level) {
    I2CTargetPort *port = opaque;
    I2CTargetBitbang *bitbang = &port->bitbang;

    if (bitbang->sda == (level != 0))
        return;
    bitbang->sda = level != 0;
    if (!bitbang->scl)
        return;

    if (bitbang->sda) {
        bitbang_finish(port);
        bitbang->phase = I2C_TARGET_IDLE;
    } else {
        bitbang->phase = I2C_TARGET_ADDRESS;
        bitbang->bit = 0;
    }
}

void i2c_target_bitbang_init(I2CTargetPort *port, const char *scl, const char *sda) {
    DeviceState *dev = port->parent.dev;

    qdev_init_gpio_in_named_with_opaque(dev, bitbang_handle_scl, port, scl, 1);
    qdev_init_gpio_in_named_with_opaque(dev, bitbang_handle_sda, port, sda, 1);
    qdev_init_gpio_out_named(dev, &port->bitbang.sda_output, sda, 1);
}
