/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define I2S_TX_BUFFER_SAMPLES 32
#define I2S_TX_POSITION_MASK (I2S_TX_BUFFER_SAMPLES - 1)
#define I2S_TX_CHANNELS 2
#define I2S_TX_CTRL_RESET 0x0800

_Static_assert(TEAK_I2S_TXv2_DATA0_WRADDR == I2S_TX_POSITION_MASK, "The position has the size of the buffer");

typedef struct I2sTxBuffer I2sTxBuffer;
typedef struct IfxDspI2sTxV2 IfxDspI2sTxV2;

struct I2sTxBuffer {
    uint8_t write_position;
    uint8_t read_position;
};

/* The model moves no samples: the frame format of the output is unknown. */
struct IfxDspI2sTxV2 {
    DspPeripheral peripheral;
    uint16_t control;
    I2sTxBuffer buffers[I2S_TX_CHANNELS];
    size_t sample_cycles;
    qemu_irq irq;
};

#define TYPE_IFX_DSP_I2S_TX_V2  "ifx-dsp-i2s-tx-v2"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspI2sTxV2, IFX_DSP_I2S_TX_V2)

static bool i2s_tx_v2_active(const IfxDspI2sTxV2 *p) {
    uint16_t active = TEAK_I2S_TXv2_CTRL_I2SON | TEAK_I2S_TXv2_CTRL_I2STXSTART;

    return (p->control & active) == active;
}

static size_t i2s_tx_v2_get_period(const IfxDspI2sTxV2 *p) {
    switch (p->control & TEAK_I2S_TXv2_CTRL_RATE) {
        case TEAK_I2S_TXv2_CTRL_RATE_CLOCKS_3264:
            return 3264;
        case TEAK_I2S_TXv2_CTRL_RATE_CLOCKS_6528:
            return 6528;
    }
    return 13056;
}

static uint8_t i2s_tx_v2_get_samples_until_interrupt(const IfxDspI2sTxV2 *p) {
    const I2sTxBuffer *buffer = &p->buffers[0];
    uint8_t interrupt_level = ((p->control & TEAK_I2S_TXv2_CTRL_INTLEVEL) >> TEAK_I2S_TXv2_CTRL_INTLEVEL_SHIFT) * 2;
    uint8_t samples = (buffer->write_position - buffer->read_position - interrupt_level) & I2S_TX_POSITION_MASK;

    return samples ? samples : I2S_TX_BUFFER_SAMPLES;
}

static void i2s_tx_v2_arm(IfxDspI2sTxV2 *p) {
    if (!i2s_tx_v2_active(p)) {
        timer_del(p->peripheral.event_timer);
        return;
    }
    dsp_peripheral_arm_event(&p->peripheral,
        i2s_tx_v2_get_samples_until_interrupt(p) * i2s_tx_v2_get_period(p) - p->sample_cycles);
}

static void i2s_tx_v2_update(DspPeripheral *peripheral) {
    IfxDspI2sTxV2 *p = container_of(peripheral, IfxDspI2sTxV2, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);
    size_t period = i2s_tx_v2_get_period(p);

    if (!i2s_tx_v2_active(p))
        return;

    size_t samples = (p->sample_cycles + cycles) / period;
    size_t until_interrupt = i2s_tx_v2_get_samples_until_interrupt(p);

    p->sample_cycles = (p->sample_cycles + cycles) % period;
    for (size_t i = 0; i < ARRAY_SIZE(p->buffers); i++)
        p->buffers[i].read_position = (p->buffers[i].read_position + samples) & I2S_TX_POSITION_MASK;
    if (samples >= until_interrupt)
        qemu_irq_pulse(p->irq);
    i2s_tx_v2_arm(p);
}

static bool i2s_tx_v2_is_active(DspPeripheral *peripheral) {
    return i2s_tx_v2_active(container_of(peripheral, IfxDspI2sTxV2, peripheral));
}

static uint64_t i2s_tx_v2_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspI2sTxV2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    i2s_tx_v2_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S_TXv2_DATA0:
        case TEAK_I2S_TXv2_DATA1: {
            const I2sTxBuffer *buffer = &p->buffers[offset - TEAK_I2S_TXv2_DATA0];

            value = buffer->write_position | (buffer->read_position << TEAK_I2S_TXv2_DATA0_RDADDR_SHIFT);
            break;
        }

        case TEAK_I2S_TXv2_CTRL:
            value = p->control;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void i2s_tx_v2_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspI2sTxV2 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    i2s_tx_v2_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S_TXv2_DATA0:
        case TEAK_I2S_TXv2_DATA1: {
            I2sTxBuffer *buffer = &p->buffers[offset - TEAK_I2S_TXv2_DATA0];

            buffer->write_position = (buffer->write_position + 1) & I2S_TX_POSITION_MASK;
            break;
        }

        case TEAK_I2S_TXv2_CTRL:
            p->control = value;
            if (!i2s_tx_v2_active(p))
                p->sample_cycles = 0;
            break;
    }
    i2s_tx_v2_arm(p);
}

static const MemoryRegionOps i2s_tx_v2_mmio_ops = {
    .read = i2s_tx_v2_read,
    .write = i2s_tx_v2_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void i2s_tx_v2_init(Object *obj) {
    IfxDspI2sTxV2 *p = IFX_DSP_I2S_TX_V2(obj);

    /* A reset of the DSP keeps the control register and the positions, measured on hardware. */
    p->control = I2S_TX_CTRL_RESET;
    qdev_init_gpio_out_named(DEVICE(obj), &p->irq, "TX", 1);
}

static void i2s_tx_v2_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &i2s_tx_v2_mmio_ops;
    class->update = i2s_tx_v2_update;
    class->is_active = i2s_tx_v2_is_active;
}

static const TypeInfo i2s_tx_v2_info = {
    .name = TYPE_IFX_DSP_I2S_TX_V2,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspI2sTxV2),
    .instance_init = i2s_tx_v2_init,
    .class_init = i2s_tx_v2_class_init,
};

static void i2s_tx_v2_register_types(void) {
    type_register_static(&i2s_tx_v2_info);
}
type_init(i2s_tx_v2_register_types)
