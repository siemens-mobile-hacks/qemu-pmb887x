/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/audio/i2s.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define I2S_REGISTER_COUNT  (TEAK_I2S_TXINTADDR + 1)
#define I2S_FRACTIONAL_DIVIDER_FACTOR   4U
#define I2S_FRAME_SLOTS         2U
#define I2S_RING_WORDS          (TEAK_I2S_RWADDR_RDADDR + 1U)
#define I2S_OUTPUT_BATCH_FRAMES     256U
#define I2S_TRANSMIT_FIFO_WORDS     4U
#define I2S_PCM_WORD_CLOCKS     17U

static const uint16_t I2S_CONTROL_MASK = TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART |
    TEAK_I2S_CTRL_I2SRXSTART | TEAK_I2S_CTRL_TXPCM | TEAK_I2S_CTRL_RXPCM | TEAK_I2S_CTRL_DAI_EN;

typedef enum I2sClockSelect I2sClockSelect;
typedef enum I2sIrq I2sIrq;
typedef struct I2sTiming I2sTiming;
typedef struct IfxDspI2s IfxDspI2s;

/* In the order of the interrupt sources. */
enum I2sIrq {
    I2S_IRQ_TX,
    I2S_IRQ_RX,
    I2S_IRQ_COUNT,
};

/* The codes of TXCLKSEL and RXCLKSEL. */
enum I2sClockSelect {
    I2S_CLOCK_DIVIDER_0 = 0,
    I2S_CLOCK_LINE = 2,
    I2S_CLOCK_DIVIDER_1 = 3,
};

struct I2sTiming {
    uint32_t sample_rate_hz;
    uint64_t cycle_phase;
    uint64_t frame_phase;
};

struct IfxDspI2s {
    DspPeripheral peripheral;
    uint16_t registers[I2S_REGISTER_COUNT];
    I2STxBus *tx_bus;
    I2SRxBus *rx_bus;
    qemu_irq irqs[I2S_IRQ_COUNT];
    uint16_t transmit_position;
    uint16_t transmit_fifo_words;
    int16_t transmit_fifo[I2S_TRANSMIT_FIFO_WORDS];
    uint16_t receive_position;
    I2SFormat transmit_format;
    I2SFormat receive_format;
    uint64_t transmit_phase;
    uint64_t receive_phase;
    I2sTiming transmit_timing;
    I2sTiming receive_timing;
};

#define TYPE_IFX_DSP_I2S "ifx-dsp-i2s"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspI2s, IFX_DSP_I2S)

static bool i2s_transmit_active(const IfxDspI2s *p) {
    uint16_t control = p->registers[TEAK_I2S_CTRL];
    uint16_t active = TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2STXSTART;
    return (control & active) == active;
}

static bool i2s_receive_active(const IfxDspI2s *p) {
    uint16_t control = p->registers[TEAK_I2S_CTRL];
    uint16_t active = TEAK_I2S_CTRL_I2SON | TEAK_I2S_CTRL_I2SRXSTART;
    return (control & active) == active;
}

static uint32_t i2s_reference_hz(const IfxDspI2s *p, uint16_t numerator_register) {
    switch (numerator_register & TEAK_I2S_NUM0_FREF) {
        case TEAK_I2S_NUM0_FREF_MODULE_CLOCK:
            return p->peripheral.clock_hz;

        case TEAK_I2S_NUM0_FREF_CLOCK_104MHZ:
            return p->peripheral.ms_clock_hz;
    }
    return 0;
}

static uint32_t i2s_period_clocks(uint16_t configuration) {
    switch (configuration & TEAK_I2S_TXCONF_PERIOD) {
        case TEAK_I2S_TXCONF_PERIOD_CLOCKS_64:
            return 64;

        case TEAK_I2S_TXCONF_PERIOD_CLOCKS_48:
            return 48;

        case TEAK_I2S_TXCONF_PERIOD_CLOCKS_32:
            return 32;
    }
    return 0;
}

static uint32_t i2s_pcm_word_clocks(uint16_t configuration, bool transmit) {
    uint16_t long_pulse = transmit ? TEAK_I2S_TXCONF_WA0_LEN : TEAK_I2S_RXCONF_WA1_LEN;
    return I2S_PCM_WORD_CLOCKS + ((configuration & long_pulse) ? 1 : 0);
}

static uint16_t i2s_positions_per_frame(bool pcm) {
    return pcm ? 1 : I2S_FRAME_SLOTS;
}

static bool i2s_transmit_pcm(const IfxDspI2s *p) {
    return (p->registers[TEAK_I2S_CTRL] & TEAK_I2S_CTRL_TXPCM) != 0;
}

static bool i2s_receive_pcm(const IfxDspI2s *p) {
    return (p->registers[TEAK_I2S_CTRL] & TEAK_I2S_CTRL_RXPCM) != 0;
}

static uint16_t i2s_transmit_frame_words(const IfxDspI2s *p) {
    bool wide_slots = (p->registers[TEAK_I2S_TXCONF] & TEAK_I2S_TXCONF_WIDTH) != TEAK_I2S_TXCONF_WIDTH_BITS_16;
    uint16_t slot_words = wide_slots ? 2 : 1;
    return slot_words * i2s_positions_per_frame(i2s_transmit_pcm(p));
}

static uint16_t i2s_transmit_fifo_capacity(const IfxDspI2s *p) {
    uint16_t start_words = i2s_transmit_pcm(p) ? 1 : I2S_TRANSMIT_FIFO_WORDS;
    return MAX(start_words, i2s_transmit_frame_words(p));
}

static void i2s_transmit_fetch(IfxDspI2s *p, uint16_t words) {
    for (uint16_t i = 0; i < words && i2s_transmit_active(p); i++) {
        uint16_t address = p->peripheral.config->ram_base + p->transmit_position;
        p->transmit_fifo[p->transmit_fifo_words++] = dsp_runtime_ram_read(p->peripheral.runtime, address);
        p->transmit_position = (p->transmit_position + 1) & TEAK_I2S_RWADDR_RDADDR;
        if (p->transmit_position == p->registers[TEAK_I2S_TXINTADDR]) {
            if (i2s_transmit_pcm(p))
                p->registers[TEAK_I2S_CTRL] &= (uint16_t) ~TEAK_I2S_CTRL_I2STXSTART;
            qemu_irq_pulse(p->irqs[I2S_IRQ_TX]);
        }
    }
}

static void i2s_transmit_fill(IfxDspI2s *p) {
    uint16_t capacity = i2s_transmit_fifo_capacity(p);

    if (p->transmit_fifo_words < capacity)
        i2s_transmit_fetch(p, capacity - p->transmit_fifo_words);
}

static void i2s_configure(IfxDspI2s *p, bool transmit, uint32_t sample_rate_hz, uint32_t channels) {
    uint16_t configuration = p->registers[transmit ? TEAK_I2S_TXCONF : TEAK_I2S_RXCONF];
    I2SFormat format = {
        .sample_rate_hz = sample_rate_hz,
        .channels = channels,
        .data_delay = sample_rate_hz != 0 && (configuration & TEAK_I2S_TXCONF_DEL) ? 1 : 0,
        .is_clock_inverted = !transmit && sample_rate_hz != 0 && !(configuration & TEAK_I2S_RXCONF_EDGE),
    };
    I2SFormat *line_format = transmit ? &p->transmit_format : &p->receive_format;

    if (i2s_format_is_equal(line_format, &format))
        return;
    *line_format = format;
    if (transmit) {
        i2s_tx_configure(p->tx_bus, &format);
    } else {
        i2s_rx_configure(p->rx_bus, &format);
    }
}

static I2sClockSelect i2s_receive_clock_select(const IfxDspI2s *p) {
    return (p->registers[TEAK_I2S_CSEL] & TEAK_I2S_CSEL_RXCLKSEL) >> TEAK_I2S_CSEL_RXCLKSEL_SHIFT;
}

static bool i2s_divider_get(const IfxDspI2s *p, bool transmit, uint16_t *numerator, uint16_t *denominator) {
    uint16_t select;
    uint16_t divider;

    if (transmit) {
        select = (p->registers[TEAK_I2S_CSEL] & TEAK_I2S_CSEL_TXCLKSEL) >>
            TEAK_I2S_CSEL_TXCLKSEL_SHIFT;
        if (select != I2S_CLOCK_DIVIDER_0 && select != I2S_CLOCK_DIVIDER_1)
            return false;
        divider = select == I2S_CLOCK_DIVIDER_0 ? 0 : 1;
    } else {
        select = i2s_receive_clock_select(p);
        if (select != I2S_CLOCK_DIVIDER_0 && select != I2S_CLOCK_DIVIDER_1)
            return false;
        divider = select == I2S_CLOCK_DIVIDER_0 ? 1 : 0;
    }

    *numerator = p->registers[divider == 0 ? TEAK_I2S_NUM0 : TEAK_I2S_NUM1];
    *denominator = p->registers[divider == 0 ? TEAK_I2S_DEN0 : TEAK_I2S_DEN1];
    return true;
}

static I2sTiming i2s_timing_compute(const IfxDspI2s *p, bool transmit) {
    uint16_t configuration = p->registers[transmit ? TEAK_I2S_TXCONF : TEAK_I2S_RXCONF];
    uint16_t numerator_register;
    uint16_t denominator;
    I2sTiming timing = {};

    if (!transmit && i2s_receive_clock_select(p) == I2S_CLOCK_LINE) {
        timing.sample_rate_hz = i2s_rx_get_clock(p->rx_bus);
        if (timing.sample_rate_hz) {
            timing.cycle_phase = timing.sample_rate_hz;
            timing.frame_phase = p->peripheral.clock_hz;
        }
        return timing;
    }

    if (!i2s_divider_get(p, transmit, &numerator_register, &denominator))
        return timing;

    uint32_t reference_hz = i2s_reference_hz(p, numerator_register);
    uint16_t numerator = numerator_register & TEAK_I2S_NUM0_NUMERATOR;
    bool pcm = transmit ? i2s_transmit_pcm(p) : i2s_receive_pcm(p);
    uint32_t period_clocks = pcm ? i2s_pcm_word_clocks(configuration, transmit) : i2s_period_clocks(configuration);

    if (reference_hz == 0 || numerator == 0 || denominator == 0 || period_clocks == 0)
        return timing;

    uint64_t frame_clocks = (uint64_t) denominator * period_clocks * I2S_FRACTIONAL_DIVIDER_FACTOR;
    timing.sample_rate_hz = (uint64_t) reference_hz * numerator / frame_clocks;
    if (p->peripheral.clock_hz != 0) {
        timing.cycle_phase = (uint64_t) reference_hz * numerator;
        timing.frame_phase = p->peripheral.clock_hz * frame_clocks;
    }
    return timing;
}

static void i2s_timing_update(IfxDspI2s *p) {
    p->transmit_timing = i2s_timing_compute(p, true);
    p->receive_timing = i2s_timing_compute(p, false);
    if (!i2s_transmit_active(p) || !p->transmit_timing.frame_phase)
        i2s_configure(p, true, 0, 0);
}

static size_t i2s_advance_frames(const I2sTiming *timing, uint64_t *phase, size_t cycles) {
    if (timing->frame_phase == 0)
        return 0;

    *phase += cycles * timing->cycle_phase;
    size_t frames = *phase / timing->frame_phase;
    *phase %= timing->frame_phase;
    return frames;
}

static void i2s_advance(IfxDspI2s *p, size_t cycles) {
    if (i2s_transmit_active(p) && p->transmit_timing.frame_phase) {
        uint16_t configuration = p->registers[TEAK_I2S_TXCONF];
        size_t frames = i2s_advance_frames(&p->transmit_timing, &p->transmit_phase, cycles);
        uint32_t sample_rate_hz = p->transmit_timing.sample_rate_hz;
        bool pcm = i2s_transmit_pcm(p);
        uint32_t channels = pcm ? 1 : I2S_FRAME_SLOTS;
        i2s_configure(p, true, sample_rate_hz, channels);

        while (i2s_transmit_active(p) && frames != 0) {
            QEMU_UNINITIALIZED int16_t samples[I2S_OUTPUT_BATCH_FRAMES * I2S_FRAME_SLOTS];
            size_t output_frames = 0;

            while (i2s_transmit_active(p) && frames != 0 && output_frames < I2S_OUTPUT_BATCH_FRAMES) {
                uint16_t frame_words = i2s_transmit_frame_words(p);
                int16_t *frame = &samples[output_frames * channels];

                i2s_transmit_fill(p);
                if (p->transmit_fifo_words < frame_words)
                    break;

                frame[0] = p->transmit_fifo[0];
                if (!pcm) {
                    frame[1] = p->transmit_fifo[frame_words / I2S_FRAME_SLOTS];

                    switch (configuration & TEAK_I2S_TXCONF_MONO) {
                        case TEAK_I2S_TXCONF_MONO_RIGHT:
                            frame[0] = frame[1];
                            break;

                        case TEAK_I2S_TXCONF_MONO_LEFT:
                            frame[1] = frame[0];
                            break;
                    }
                }

                p->transmit_fifo_words -= frame_words;
                memmove(p->transmit_fifo, &p->transmit_fifo[frame_words],
                    p->transmit_fifo_words * sizeof(*p->transmit_fifo));
                i2s_transmit_fill(p);

                frames--;
                output_frames++;
            }
            i2s_tx_write(p->tx_bus, samples, output_frames);
        }
        if (!i2s_transmit_active(p))
            i2s_configure(p, true, 0, 0);
    }
    if (i2s_receive_active(p)) {
        size_t frames = i2s_advance_frames(&p->receive_timing, &p->receive_phase, cycles);
        uint32_t sample_rate_hz = p->receive_timing.sample_rate_hz;
        bool pcm = i2s_receive_pcm(p);
        uint32_t channels = pcm ? 1 : I2S_FRAME_SLOTS;
        i2s_configure(p, false, sample_rate_hz, channels);

        while (i2s_receive_active(p) && frames != 0) {
            int16_t samples[I2S_OUTPUT_BATCH_FRAMES * I2S_FRAME_SLOTS] = {};
            size_t input_frames = MIN(frames, (size_t) I2S_OUTPUT_BATCH_FRAMES);
            uint16_t position = p->receive_position;

            for (size_t i = 0; i < input_frames; i++) {
                position += i2s_positions_per_frame(pcm);
                position &= TEAK_I2S_RWADDR_RDADDR;
                if (position == p->registers[TEAK_I2S_RXINTADDR]) {
                    input_frames = i + 1;
                    break;
                }
            }
            i2s_rx_read(p->rx_bus, samples, input_frames);

            for (size_t i = 0; i < input_frames; i++) {
                uint16_t address = p->peripheral.config->ram_base + I2S_RING_WORDS + p->receive_position;
                const int16_t *frame = &samples[i * channels];

                dsp_runtime_ram_write(p->peripheral.runtime, address, frame[0]);
                if (!pcm)
                    dsp_runtime_ram_write(p->peripheral.runtime, address + 1, frame[1]);

                frames--;
                p->receive_position += i2s_positions_per_frame(pcm);
                p->receive_position &= TEAK_I2S_RWADDR_RDADDR;
                if (p->receive_position == p->registers[TEAK_I2S_RXINTADDR]) {
                    if (pcm)
                        p->registers[TEAK_I2S_CTRL] &= (uint16_t) ~TEAK_I2S_CTRL_I2SRXSTART;
                    qemu_irq_pulse(p->irqs[I2S_IRQ_RX]);
                }
            }
        }
    }
}

static size_t i2s_get_cycles_until_receive_interrupt(const IfxDspI2s *p) {
    const I2sTiming *timing = &p->receive_timing;

    if (!i2s_receive_active(p))
        return SIZE_MAX;
    if (timing->frame_phase == 0)
        return SIZE_MAX;

    uint16_t frame_positions = i2s_positions_per_frame(i2s_receive_pcm(p));
    uint16_t positions = (p->registers[TEAK_I2S_RXINTADDR] - p->receive_position) & TEAK_I2S_RWADDR_RDADDR;
    if (positions == 0)
        positions = I2S_RING_WORDS;
    if (positions % frame_positions != 0)
        return SIZE_MAX;

    uint64_t remaining_phase = positions / frame_positions * timing->frame_phase - p->receive_phase;
    return DIV_ROUND_UP(remaining_phase, timing->cycle_phase);
}

/* The format reaches the line with the first cycle, before the first frame. */
static size_t i2s_get_cycles_until_line_event(const I2sTiming *timing, uint64_t phase, uint32_t line_channels) {
    if (timing->frame_phase == 0)
        return SIZE_MAX;
    if (line_channels == 0)
        return 1;
    return DIV_ROUND_UP(timing->frame_phase - phase, timing->cycle_phase);
}

static void i2s_arm(IfxDspI2s *p) {
    size_t line_cycles = SIZE_MAX;

    if (i2s_transmit_active(p)) {
        line_cycles =
            i2s_get_cycles_until_line_event(&p->transmit_timing, p->transmit_phase, p->transmit_format.channels);
    }
    if (i2s_receive_active(p)) {
        line_cycles = MIN(line_cycles,
            i2s_get_cycles_until_line_event(&p->receive_timing, p->receive_phase, p->receive_format.channels));
    }
    dsp_peripheral_arm_background(&p->peripheral, line_cycles);
    dsp_peripheral_arm_event(&p->peripheral, i2s_get_cycles_until_receive_interrupt(p));
}

static bool i2s_is_active(DspPeripheral *peripheral) {
    IfxDspI2s *p = container_of(peripheral, IfxDspI2s, peripheral);
    return i2s_transmit_active(p) || i2s_receive_active(p);
}

static void i2s_update(DspPeripheral *peripheral) {
    IfxDspI2s *p = container_of(peripheral, IfxDspI2s, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!i2s_is_active(peripheral))
        return;
    i2s_advance(p, cycles);
    i2s_arm(p);
}

static void i2s_clock_changed(DspPeripheral *peripheral) {
    IfxDspI2s *p = container_of(peripheral, IfxDspI2s, peripheral);

    p->transmit_phase = 0;
    p->receive_phase = 0;
    i2s_timing_update(p);
}

static uint64_t i2s_register_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspI2s *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    i2s_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S_RWADDR:
            value = p->receive_position << TEAK_I2S_RWADDR_WRADDR_SHIFT | p->transmit_position;
            break;

        default:
            value = offset < I2S_REGISTER_COUNT ? p->registers[offset] : 0;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void i2s_register_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspI2s *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    i2s_update(&p->peripheral);
    switch (offset) {
        case TEAK_I2S_CTRL:
            p->registers[offset] = value & I2S_CONTROL_MASK;
            if ((value & TEAK_I2S_CTRL_I2SON) == 0) {
                p->transmit_position = 0;
                p->receive_position = 0;
                p->transmit_phase = 0;
                p->receive_phase = 0;
                p->transmit_fifo_words = 0;
                p->registers[TEAK_I2S_RXINTADDR] = 0;
                p->registers[TEAK_I2S_TXINTADDR] = 0;
            }
            i2s_transmit_fill(p);
            break;

        case TEAK_I2S_RXINTADDR:
        case TEAK_I2S_TXINTADDR:
            if ((p->registers[TEAK_I2S_CTRL] & TEAK_I2S_CTRL_I2SON) != 0)
                p->registers[offset] = value & TEAK_I2S_RXINTADDR_RXINTPTR;
            break;

        case TEAK_I2S_RWADDR:
            break;

        default:
            if (offset < I2S_REGISTER_COUNT)
                p->registers[offset] = value;
            break;
    }
    i2s_timing_update(p);
    i2s_arm(p);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps i2s_mmio_ops = {
    .read = i2s_register_read,
    .write = i2s_register_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void i2s_handle_line_clock(void *opaque) {
    IfxDspI2s *p = opaque;

    if (i2s_receive_clock_select(p) != I2S_CLOCK_LINE)
        return;

    i2s_update(&p->peripheral);
    p->receive_phase = 0;
    i2s_timing_update(p);
    i2s_arm(p);
}

static void i2s_realize(DspPeripheral *peripheral) {
    IfxDspI2s *p = container_of(peripheral, IfxDspI2s, peripheral);

    i2s_rx_set_clock_notify(p->rx_bus, i2s_handle_line_clock, p);
}

static const Property i2s_properties[] = {
    DEFINE_PROP_LINK("tx-bus", IfxDspI2s, tx_bus, TYPE_I2S_TX_BUS, I2STxBus *),
    DEFINE_PROP_LINK("rx-bus", IfxDspI2s, rx_bus, TYPE_I2S_RX_BUS, I2SRxBus *),
};

static void i2s_reset(DeviceState *dev) {
    IfxDspI2s *p = IFX_DSP_I2S(dev);

    i2s_configure(p, true, 0, 0);
    memset(p->registers, 0, sizeof(p->registers));
    p->registers[TEAK_I2S_NUM0] = 1;
    p->registers[TEAK_I2S_DEN0] = 2;
    p->registers[TEAK_I2S_NUM1] = 1;
    p->registers[TEAK_I2S_DEN1] = 2;
    p->transmit_position = 0;
    p->transmit_fifo_words = 0;
    p->receive_position = 0;
    p->receive_format = (I2SFormat) { };
    p->transmit_phase = 0;
    p->receive_phase = 0;
    i2s_timing_update(p);
}

static void i2s_init(Object *obj) {
    IfxDspI2s *p = IFX_DSP_I2S(obj);

    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[I2S_IRQ_TX], "TX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[I2S_IRQ_RX], "RX", 1);
}

static void i2s_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &i2s_mmio_ops;
    class->realize = i2s_realize;
    class->update = i2s_update;
    class->clock_changed = i2s_clock_changed;
    class->is_active = i2s_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), i2s_reset);
    device_class_set_props(DEVICE_CLASS(klass), i2s_properties);
}

static const TypeInfo i2s_info = {
    .name = TYPE_IFX_DSP_I2S,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspI2s),
    .instance_init = i2s_init,
    .class_init = i2s_class_init,
};

static void i2s_register_types(void) {
    type_register_static(&i2s_info);
}
type_init(i2s_register_types)
