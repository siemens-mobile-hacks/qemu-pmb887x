/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define I2S_TX_REGISTER_COUNT   (TEAK_I2S3_TXINTADDR + 1)
#define I2S_TX_FRACTIONAL_DIVIDER_FACTOR    4U
#define I2S_TX_FRAME_SLOTS  2U
#define I2S_TX_RING_WORDS   (TEAK_I2S3_RADDR_RDADDR + 1U)

typedef struct I2sTxTiming I2sTxTiming;
typedef struct IfxDspI2sTx IfxDspI2sTx;

struct I2sTxTiming {
    uint64_t cycle_phase;
    uint64_t frame_phase;
};

struct IfxDspI2sTx {
    DspPeripheral peripheral;
    uint16_t registers[I2S_TX_REGISTER_COUNT];
    qemu_irq irq;
    uint16_t position;
    uint64_t phase;
};

#define TYPE_IFX_DSP_I2S_TX "ifx-dsp-i2s-tx"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspI2sTx, IFX_DSP_I2S_TX)

static bool i2s_tx_active(const IfxDspI2sTx *p) {
    uint16_t control = p->registers[TEAK_I2S3_CTRL];
    uint16_t active = TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART;
    return (control & active) == active;
}

static uint32_t i2s_tx_reference_hz(const IfxDspI2sTx *p) {
    switch (p->registers[TEAK_I2S3_NUM] & TEAK_I2S3_NUM_FREF) {
        case TEAK_I2S3_NUM_FREF_MODULE_CLOCK:
            return p->peripheral.clock_hz;

        case TEAK_I2S3_NUM_FREF_CLOCK_104MHZ:
            return p->peripheral.ms_clock_hz;
    }
    return 0;
}

static uint32_t i2s_tx_period_clocks(const IfxDspI2sTx *p) {
    switch (p->registers[TEAK_I2S3_TXCONF] & TEAK_I2S3_TXCONF_PERIOD) {
        case TEAK_I2S3_TXCONF_PERIOD_CLOCKS_64:
            return 64;

        case TEAK_I2S3_TXCONF_PERIOD_CLOCKS_48:
            return 48;

        case TEAK_I2S3_TXCONF_PERIOD_CLOCKS_32:
            return 32;
    }
    return 0;
}

static uint16_t i2s_tx_positions_per_frame(const IfxDspI2sTx *p) {
    return (p->registers[TEAK_I2S3_CTRL] & TEAK_I2S3_CTRL_TXPCM) != 0 ? 1 : I2S_TX_FRAME_SLOTS;
}

static I2sTxTiming i2s_tx_get_timing(const IfxDspI2sTx *p) {
    uint32_t reference_hz = i2s_tx_reference_hz(p);
    uint16_t numerator = p->registers[TEAK_I2S3_NUM] & TEAK_I2S3_NUM_NUMERATOR;
    uint16_t denominator = p->registers[TEAK_I2S3_DEN];
    uint32_t period_clocks = i2s_tx_period_clocks(p);

    if ((p->registers[TEAK_I2S3_CSEL] & TEAK_I2S3_CSEL_TXCLKSEL) != 0)
        return (I2sTxTiming) {};
    if (reference_hz == 0 || numerator == 0)
        return (I2sTxTiming) {};
    return (I2sTxTiming) {
        .cycle_phase = (uint64_t) reference_hz * numerator,
        .frame_phase = (uint64_t) p->peripheral.clock_hz * denominator * period_clocks *
            I2S_TX_FRACTIONAL_DIVIDER_FACTOR,
    };
}

static void i2s_tx_advance(IfxDspI2sTx *p, size_t cycles) {
    I2sTxTiming timing = i2s_tx_get_timing(p);

    if (timing.frame_phase == 0)
        return;

    p->phase += cycles * timing.cycle_phase;
    size_t frames = p->phase / timing.frame_phase;
    p->phase %= timing.frame_phase;

    while (frames-- != 0) {
        p->position += i2s_tx_positions_per_frame(p);
        p->position &= TEAK_I2S3_RADDR_RDADDR;

        if (p->position == p->registers[TEAK_I2S3_TXINTADDR]) {
            if ((p->registers[TEAK_I2S3_CTRL] & TEAK_I2S3_CTRL_TXPCM) != 0)
                p->registers[TEAK_I2S3_CTRL] &= (uint16_t) ~TEAK_I2S3_CTRL_I2STXSTART;
            qemu_irq_pulse(p->irq);
            p->phase = 0;
            break;
        }
    }
}

static size_t i2s_tx_get_cycles_until_interrupt(const IfxDspI2sTx *p) {
    I2sTxTiming timing = i2s_tx_get_timing(p);
    uint16_t frame_positions = i2s_tx_positions_per_frame(p);
    uint16_t positions = (p->registers[TEAK_I2S3_TXINTADDR] - p->position) & TEAK_I2S3_RADDR_RDADDR;

    if (positions == 0)
        positions = I2S_TX_RING_WORDS;
    if (!i2s_tx_active(p) || timing.frame_phase == 0 || positions % frame_positions != 0)
        return SIZE_MAX;
    return DIV_ROUND_UP(positions / frame_positions * timing.frame_phase - p->phase, timing.cycle_phase);
}

/* The model moves no data, so the frames before the interrupt need no event. */
static void i2s_tx_arm(IfxDspI2sTx *p) {
    dsp_peripheral_arm_background(&p->peripheral, i2s_tx_get_cycles_until_interrupt(p));
}

static bool i2s_tx_is_active(DspPeripheral *peripheral) {
    return i2s_tx_active(container_of(peripheral, IfxDspI2sTx, peripheral));
}

static void i2s_tx_update(DspPeripheral *peripheral) {
    IfxDspI2sTx *p = container_of(peripheral, IfxDspI2sTx, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!i2s_tx_active(p))
        return;
    i2s_tx_advance(p, cycles);
    i2s_tx_arm(p);
}

static void i2s_tx_clock_changed(DspPeripheral *peripheral) {
    container_of(peripheral, IfxDspI2sTx, peripheral)->phase = 0;
}

static uint64_t i2s_tx_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspI2sTx *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    i2s_tx_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S3_RADDR:
            value = p->position;
            break;

        default:
            value = offset < I2S_TX_REGISTER_COUNT ? p->registers[offset] : 0;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void i2s_tx_register_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspI2sTx *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    i2s_tx_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S3_CTRL:
            p->registers[offset] = value &
                (TEAK_I2S3_CTRL_I2SON | TEAK_I2S3_CTRL_I2STXSTART | TEAK_I2S3_CTRL_TXPCM);
            if ((value & TEAK_I2S3_CTRL_I2SON) == 0) {
                p->position = 0;
                p->phase = 0;
            }
            break;

        case TEAK_I2S3_TXINTADDR:
            p->registers[offset] = value & TEAK_I2S3_RADDR_RDADDR;
            break;

        case TEAK_I2S3_RADDR:
            break;

        default:
            if (offset < I2S_TX_REGISTER_COUNT)
                p->registers[offset] = value;
            break;
    }

    i2s_tx_arm(p);
    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps i2s_tx_mmio_ops = {
    .read = i2s_tx_read,
    .write = i2s_tx_register_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void i2s_tx_reset(DeviceState *dev) {
    IfxDspI2sTx *p = IFX_DSP_I2S_TX(dev);

    memset(p->registers, 0, sizeof(p->registers));
    p->registers[TEAK_I2S3_NUM] = 1;
    p->registers[TEAK_I2S3_DEN] = 2;
    p->position = 0;
    p->phase = 0;
}

static void i2s_tx_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &IFX_DSP_I2S_TX(obj)->irq, "TX", 1);
}

static void i2s_tx_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &i2s_tx_mmio_ops;
    class->update = i2s_tx_update;
    class->clock_changed = i2s_tx_clock_changed;
    class->is_active = i2s_tx_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), i2s_tx_reset);
}

static const TypeInfo i2s_tx_info = {
    .name = TYPE_IFX_DSP_I2S_TX,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspI2sTx),
    .instance_init = i2s_tx_init,
    .class_init = i2s_tx_class_init,
};

static void i2s_tx_register_types(void) {
    type_register_static(&i2s_tx_info);
}
type_init(i2s_tx_register_types)
