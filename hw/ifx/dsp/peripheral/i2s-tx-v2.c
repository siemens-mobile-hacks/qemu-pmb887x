/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "hw/audio/i2s.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define I2S_TX_BUFFER_SAMPLES 32
#define I2S_TX_POSITION_MASK (I2S_TX_BUFFER_SAMPLES - 1)
#define I2S_TX_CTRL_RESET 0x0800
/* Measured on hardware for the reserved values of PERIOD and DIV. */
#define I2S_TX_RESERVED_FRAME_CLOCKS 2368

_Static_assert(TEAK_I2S_TXv2_DATA0_WRADDR == I2S_TX_POSITION_MASK, "The position has the size of the buffer");

/* The words of a frame in the order of the line. */
enum I2sTxChannel {
    I2S_TX_CHANNEL0,
    I2S_TX_CHANNEL1,
    I2S_TX_CHANNELS,
};

typedef struct I2sTxBuffer I2sTxBuffer;
typedef struct IfxDspI2sTxV2 IfxDspI2sTxV2;

struct I2sTxBuffer {
    int16_t samples[I2S_TX_BUFFER_SAMPLES];
    uint8_t write_position;
    uint8_t read_position;
};

struct IfxDspI2sTxV2 {
    DspPeripheral peripheral;
    I2STxBus *tx_bus;
    I2SFormat format;
    uint16_t control;
    I2sTxBuffer buffers[I2S_TX_CHANNELS];
    enum I2sTxChannel channel;
    int16_t words[I2S_TX_CHANNELS];
    size_t word_cycles;
    qemu_irq irq;
};

#define TYPE_IFX_DSP_I2S_TX_V2  "ifx-dsp-i2s-tx-v2"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspI2sTxV2, IFX_DSP_I2S_TX_V2)

static bool i2s_tx_v2_active(const IfxDspI2sTxV2 *p) {
    uint16_t active = TEAK_I2S_TXv2_CTRL_I2SON | TEAK_I2S_TXv2_CTRL_I2STXSTART;

    return (p->control & active) == active;
}

static size_t i2s_tx_v2_get_frame_clocks(const IfxDspI2sTxV2 *p) {
    size_t divider;

    switch (p->control & TEAK_I2S_TXv2_CTRL_DIV) {
        case TEAK_I2S_TXv2_CTRL_DIV_DIV1:
            divider = 1;
            break;
        case TEAK_I2S_TXv2_CTRL_DIV_DIV2:
            divider = 2;
            break;
        case TEAK_I2S_TXv2_CTRL_DIV_DIV4:
            divider = 4;
            break;
        default:
            return I2S_TX_RESERVED_FRAME_CLOCKS;
    }

    switch (p->control & TEAK_I2S_TXv2_CTRL_PERIOD) {
        case TEAK_I2S_TXv2_CTRL_PERIOD_CLOCKS_2368:
            return 2368 * divider;
        case TEAK_I2S_TXv2_CTRL_PERIOD_CLOCKS_2176:
            return 2176 * divider;
        case TEAK_I2S_TXv2_CTRL_PERIOD_CLOCKS_3264:
            return 3264 * divider;
        default:
            return I2S_TX_RESERVED_FRAME_CLOCKS;
    }
}

static uint8_t i2s_tx_v2_get_samples_until_interrupt(const IfxDspI2sTxV2 *p) {
    const I2sTxBuffer *buffer = &p->buffers[I2S_TX_CHANNEL1];
    uint8_t interrupt_level = ((p->control & TEAK_I2S_TXv2_CTRL_INTLEVEL) >> TEAK_I2S_TXv2_CTRL_INTLEVEL_SHIFT) * 2;
    uint8_t samples = (buffer->write_position - buffer->read_position - interrupt_level) & I2S_TX_POSITION_MASK;

    return samples ? samples : I2S_TX_BUFFER_SAMPLES;
}

static void i2s_tx_v2_arm(IfxDspI2sTxV2 *p) {
    if (!i2s_tx_v2_active(p)) {
        timer_del(p->peripheral.event_timer);
        return;
    }

    size_t words = i2s_tx_v2_get_samples_until_interrupt(p) * I2S_TX_CHANNELS;

    if (p->channel == I2S_TX_CHANNEL0)
        words--;

    size_t cycles = words * i2s_tx_v2_get_frame_clocks(p) / I2S_TX_CHANNELS;

    /* After a change to a shorter frame the current word can already be over. */
    dsp_peripheral_arm_event(&p->peripheral, cycles - MIN(cycles, p->word_cycles));
}

/* A word leaves its buffer when it starts on the line. */
static void i2s_tx_v2_start_word(IfxDspI2sTxV2 *p) {
    I2sTxBuffer *buffer = &p->buffers[p->channel];

    p->words[p->channel] = buffer->samples[buffer->read_position];
    buffer->read_position = (buffer->read_position + 1) & I2S_TX_POSITION_MASK;
}

/* A frame of the bus begins with the low level of the word select line, which belongs to the channel 1. */
static void i2s_tx_v2_send_frame(IfxDspI2sTxV2 *p) {
    const int16_t frame[] = { p->words[I2S_TX_CHANNEL1], p->words[I2S_TX_CHANNEL0] };

    i2s_tx_write(p->tx_bus, frame, 1);
}

static void i2s_tx_v2_update(DspPeripheral *peripheral) {
    IfxDspI2sTxV2 *p = container_of(peripheral, IfxDspI2sTxV2, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!i2s_tx_v2_active(p))
        return;

    size_t word_clocks = i2s_tx_v2_get_frame_clocks(p) / I2S_TX_CHANNELS;

    p->word_cycles += cycles;
    while (p->word_cycles >= word_clocks) {
        p->word_cycles -= word_clocks;
        if (p->channel == I2S_TX_CHANNEL1) {
            i2s_tx_v2_send_frame(p);
            p->channel = I2S_TX_CHANNEL0;
            i2s_tx_v2_start_word(p);
            continue;
        }

        bool is_interrupt = i2s_tx_v2_get_samples_until_interrupt(p) == 1;

        p->channel = I2S_TX_CHANNEL1;
        i2s_tx_v2_start_word(p);
        if (is_interrupt)
            qemu_irq_pulse(p->irq);
    }
    i2s_tx_v2_arm(p);
}

static void i2s_tx_v2_configure_line(IfxDspI2sTxV2 *p) {
    I2SFormat format = { };

    if (i2s_tx_v2_active(p)) {
        size_t frame_clocks = i2s_tx_v2_get_frame_clocks(p);

        format = (I2SFormat) {
            .sample_rate_hz = (p->peripheral.clock_hz + (frame_clocks / 2)) / frame_clocks,
            .channels = I2S_TX_CHANNELS,
            .data_delay = p->control & TEAK_I2S_TXv2_CTRL_LEFT_ALIGNED ? 0 : 1,
        };
    }
    if (i2s_format_is_equal(&p->format, &format))
        return;
    p->format = format;
    i2s_tx_configure(p->tx_bus, &format);
}

static void i2s_tx_v2_clock_changed(DspPeripheral *peripheral) {
    i2s_tx_v2_configure_line(container_of(peripheral, IfxDspI2sTxV2, peripheral));
}

static void i2s_tx_v2_write_control(IfxDspI2sTxV2 *p, uint16_t value) {
    bool was_active = i2s_tx_v2_active(p);

    p->control = value;
    i2s_tx_v2_configure_line(p);
    if (!i2s_tx_v2_active(p) || was_active)
        return;
    p->channel = I2S_TX_CHANNEL0;
    p->word_cycles = 0;
    i2s_tx_v2_start_word(p);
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

            buffer->samples[buffer->write_position] = value;
            buffer->write_position = (buffer->write_position + 1) & I2S_TX_POSITION_MASK;
            break;
        }

        case TEAK_I2S_TXv2_CTRL:
            i2s_tx_v2_write_control(p, value);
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

/* A reset of the DSP alone keeps the control register and the positions, measured on hardware. */
static void i2s_tx_v2_handle_chip_reset(void *opaque, int _n, int level) {
    IfxDspI2sTxV2 *p = opaque;

    if (!level)
        return;
    i2s_tx_v2_write_control(p, I2S_TX_CTRL_RESET);
    memset(p->buffers, 0, sizeof(p->buffers));
    i2s_tx_v2_arm(p);
}

static const Property i2s_tx_v2_properties[] = {
    DEFINE_PROP_LINK("tx-bus", IfxDspI2sTxV2, tx_bus, TYPE_I2S_TX_BUS, I2STxBus *),
};

static void i2s_tx_v2_init(Object *obj) {
    IfxDspI2sTxV2 *p = IFX_DSP_I2S_TX_V2(obj);

    qdev_init_gpio_in_named(DEVICE(obj), i2s_tx_v2_handle_chip_reset, "CHIP_RESET", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irq, "TX", 1);
}

static void i2s_tx_v2_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &i2s_tx_v2_mmio_ops;
    class->update = i2s_tx_v2_update;
    class->clock_changed = i2s_tx_v2_clock_changed;
    device_class_set_props(DEVICE_CLASS(klass), i2s_tx_v2_properties);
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
