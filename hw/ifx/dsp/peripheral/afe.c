/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

#define AFE_REGISTER_COUNT  (TEAK_AFE_RINGCTRL + 1)

static const uint16_t AFE_CONTROL_MASK = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART |
    TEAK_AFE_BCON_RXRATE | TEAK_AFE_BCON_TXSTART | TEAK_AFE_BCON_TXRATE;

/*
 * The 0x80-word AFE RAM is split into two 0x40-word rings addressed by the
 * 6-bit RD/WR pointers. The DSP transmits its decoded playback samples to the
 * DAC through the upper ring (from word 0x40), paced by the RX sample clock and
 * RXINTPTR; the lower ring (from word 0) is the mic-ADC capture buffer. The
 * receive outputs must therefore read the upper (DAC) ring, not the lower one.
 */
#define AFE_DAC_RING_OFFSET 0x40U

#define AFE_DEFAULT_RATE_HZ 8000
#define AFE_GAIN_STEP_MB    300
#define AFE_OUTPUT_BUFFER_MS    60
#define AFE_RING_POSITIONS  64
#define AFE_MS_CLOCK_DIVIDER    13
#define AFE_TX_UNITY_GAIN_Q16   (1 << 16)
#define AFE_V1_TX_GAIN_STEP_DB  6

/* Measured talk-mode converter offsets; each is the same at every gain setting. */
#define AFE_V1_TX_OFFSET        23
#define AFE_V2_TX_OFFSET        -151

static const uint16_t AFE_POWER_DOWN_SAMPLES[] = {
    0x85EA, 0x85F3, 0xB12F, 0x8000, 0x9048, 0x8A3B, 0x81C2, 0x8BCF,
    0x8000, 0x8B30, 0x8290, 0x87AF, 0x8556, 0x85B5, 0x86BA, 0x84BF,
    0x875B, 0x8465, 0x8773, 0x848D, 0x870E, 0x8524, 0x8659, 0x85DF,
    0x85AE, 0x8669, 0x854D, 0x869E, 0x8544, 0x8682, 0x857A, 0x863A,
    0x85C9, 0x85ED, 0x860D, 0x85B8, 0x8632, 0x85A6, 0x8633, 0x85B3,
    0x861B, 0x85D1, 0x85FA, 0x85F1, 0x85DE, 0x8606, 0x85D0, 0x860D,
    0x85D1, 0x8606, 0x85DC, 0x85F9, 0x85EA, 0x85EC, 0x85F5, 0x85E3,
    0x85FB, 0x85E1, 0x85FA, 0x85E4, 0x85F5, 0x85EA, 0x85EF, 0x85F0,
};

typedef enum AfeInputId AfeInputId;
typedef enum AfeIrq AfeIrq;
typedef enum AfeOutputId AfeOutputId;
typedef struct AfeOutput AfeOutput;
typedef struct IfxDspAfe IfxDspAfe;
typedef struct IfxDspAfeClass IfxDspAfeClass;
typedef struct AfeTransmitControl AfeTransmitControl;

enum AfeInputId {
    AFE_INPUT_MIC1,
    AFE_INPUT_MIC2,
    AFE_INPUT_COUNT,
};

enum AfeOutputId {
    AFE_OUTPUT_LINE_OUT,
    AFE_OUTPUT_POWER_AUDIO,
    AFE_OUTPUT_COUNT,
};

/* In the order of the interrupt sources. */
enum AfeIrq {
    AFE_IRQ_RX,
    AFE_IRQ_TX,
    AFE_IRQ_COUNT,
};

struct AfeOutput {
    uint16_t enable;
    uint16_t ringer_mode;
    uint16_t gain;
    uint16_t gain_shift;
};

static const uint16_t AFE_DAC_ENABLE = TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_RXDAC2;

static const AfeOutput AFE_OUTPUTS[AFE_OUTPUT_COUNT] = {
    [AFE_OUTPUT_LINE_OUT] = {
        TEAK_AFE_VRXCTRL2_VEPSP, TEAK_AFE_VRXCTRL2_RINGSELSP,
        TEAK_AFE_VRXCTRL1_RXGAINSP, TEAK_AFE_VRXCTRL1_RXGAINSP_SHIFT,
    },
    [AFE_OUTPUT_POWER_AUDIO] = {
        TEAK_AFE_VRXCTRL2_VEPPA, TEAK_AFE_VRXCTRL2_RINGSELPA,
        TEAK_AFE_VRXCTRL1_RXGAINPA, TEAK_AFE_VRXCTRL1_RXGAINPA_SHIFT,
    },
};

struct AfeTransmitControl {
    bool powered_down;
    bool talk;
    bool input_enabled;
    int gain_db;
    int offset;
};

struct IfxDspAfe {
    DspPeripheral peripheral;
    AfeTransmitControl (*decode_transmit)(uint16_t control);
    uint16_t registers[AFE_REGISTER_COUNT];
    uint16_t receive_position;
    uint16_t receive_first_word;
    uint16_t transmit_position;
    size_t receive_cycles;
    size_t transmit_cycles;
    uint64_t clock_phase;
    qemu_irq irqs[AFE_IRQ_COUNT];
    AudioLineBus *output_buses[AFE_OUTPUT_COUNT];
    bool output_active[AFE_OUTPUT_COUNT];
    AudioInputBus *input_buses[AFE_INPUT_COUNT];
    AudioInputBus *active_input;
    uint32_t input_rate_hz;
    int32_t input_gain_q16;
};

struct IfxDspAfeClass {
    DspPeripheralClass parent_class;
    AfeTransmitControl (*decode_transmit)(uint16_t control);
};

#define TYPE_IFX_DSP_AFE    "ifx-dsp-afe"
#define TYPE_IFX_DSP_AFE_V2 "ifx-dsp-afe-v2"
OBJECT_DECLARE_TYPE(IfxDspAfe, IfxDspAfeClass, IFX_DSP_AFE)

static bool afe_receive_active(const IfxDspAfe *p) {
    uint16_t control = p->registers[TEAK_AFE_BCON];
    uint16_t active = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART;
    return (control & active) == active;
}

static bool afe_transmit_active(const IfxDspAfe *p) {
    uint16_t control = p->registers[TEAK_AFE_BCON];
    uint16_t active = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_TXSTART;
    return (control & active) == active;
}

/* From 31.746 kHz each receive sample is a pair of ring words. */
static bool afe_receive_is_stereo(const IfxDspAfe *p) {
    switch (p->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
        case TEAK_AFE_BCON_RXRATE_KHZ_8:
        case TEAK_AFE_BCON_RXRATE_KHZ_16:
            return false;
    }
    return true;
}

static size_t afe_receive_word_cycles(const IfxDspAfe *p) {
    switch (p->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
        case TEAK_AFE_BCON_RXRATE_KHZ_8:
            return 1000;
        case TEAK_AFE_BCON_RXRATE_KHZ_16:
            return 500;
        case TEAK_AFE_BCON_RXRATE_KHZ_31_746:
            return 126;
        case TEAK_AFE_BCON_RXRATE_KHZ_44_444:
            return 90;
        case TEAK_AFE_BCON_RXRATE_KHZ_47_619:
            return 84;
    }
    return 1000;
}

static unsigned afe_receive_sample_rate_hz(const IfxDspAfe *p) {
    switch (p->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
        case TEAK_AFE_BCON_RXRATE_KHZ_8:
            return 8000;
        case TEAK_AFE_BCON_RXRATE_KHZ_16:
            return 16000;
        case TEAK_AFE_BCON_RXRATE_KHZ_31_746:
            return 31746;
        case TEAK_AFE_BCON_RXRATE_KHZ_44_444:
            return 44444;
        case TEAK_AFE_BCON_RXRATE_KHZ_47_619:
            return 47619;
    }
    return AFE_DEFAULT_RATE_HZ;
}

static bool afe_output_is_active(const IfxDspAfe *p, const AfeOutput *output) {
    uint16_t control = p->registers[TEAK_AFE_VRXCTRL2];

    if (!afe_receive_active(p))
        return false;
    if ((control & AFE_DAC_ENABLE) == 0)
        return false;
    if ((control & output->enable) == 0)
        return false;
    return (control & output->ringer_mode) == 0;
}

static int afe_output_get_gain_mb(const IfxDspAfe *p, const AfeOutput *output) {
    uint16_t code = (p->registers[TEAK_AFE_VRXCTRL1] & output->gain) >> output->gain_shift;
    return -AFE_GAIN_STEP_MB * code;
}

static void afe_outputs_update(IfxDspAfe *p) {
    AudioLineFormat format = {
        .sample_rate_hz = afe_receive_sample_rate_hz(p),
        .channels = afe_receive_is_stereo(p) ? 2 : 1,
        .buffer_ms = AFE_OUTPUT_BUFFER_MS,
    };

    for (size_t i = 0; i < AFE_OUTPUT_COUNT; i++) {
        const AfeOutput *output = &AFE_OUTPUTS[i];
        bool active = afe_output_is_active(p, output);

        if (active) {
            audio_line_set_gain(p->output_buses[i], 0, afe_output_get_gain_mb(p, output));
            audio_line_start(p->output_buses[i], 0, &format);
        } else if (p->output_active[i]) {
            audio_line_stop(p->output_buses[i], 0);
        }
        p->output_active[i] = active;
    }
}

static bool afe_transmit_is_rate_16_khz(const IfxDspAfe *p) {
    return (p->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_TXRATE) == TEAK_AFE_BCON_TXRATE_KHZ_16;
}

static AfeTransmitControl afe_transmit_decode_v1(uint16_t control) {
    uint16_t mode = control & TEAK_AFEv1_VTXCTRL_TXMODE;
    uint16_t gain_code = (control & TEAK_AFEv1_VTXCTRL_TXGAIN) >> TEAK_AFEv1_VTXCTRL_TXGAIN_SHIFT;

    return (AfeTransmitControl) {
        .powered_down = mode == TEAK_AFEv1_VTXCTRL_TXMODE_POWER_DOWN,
        .talk = mode == TEAK_AFEv1_VTXCTRL_TXMODE_TALK,
        .input_enabled = (control & TEAK_AFEv1_VTXCTRL_TXINEN) != 0,
        .gain_db = gain_code * AFE_V1_TX_GAIN_STEP_DB,
        .offset = AFE_V1_TX_OFFSET,
    };
}

static AfeTransmitControl afe_transmit_decode_v2(uint16_t control) {
    uint16_t mode = control & TEAK_AFEv2_VTXCTRL_TXMODE;
    int gain_db = 0;

    if (control & TEAK_AFEv2_VTXCTRL_TXGAIN0)
        gain_db += 3;
    if (control & TEAK_AFEv2_VTXCTRL_TXGAIN1)
        gain_db += 6;
    if (control & TEAK_AFEv2_VTXCTRL_TXGAIN2)
        gain_db += 12;
    if (control & TEAK_AFEv2_VTXCTRL_TXGAIN3)
        gain_db += 24;
    return (AfeTransmitControl) {
        .powered_down = mode == TEAK_AFEv2_VTXCTRL_TXMODE_POWER_DOWN,
        .talk = mode == TEAK_AFEv2_VTXCTRL_TXMODE_TALK,
        .input_enabled = (control & TEAK_AFEv2_VTXCTRL_VMIC) != TEAK_AFEv2_VTXCTRL_VMIC_POWER_DOWN,
        .gain_db = gain_db,
        .offset = AFE_V2_TX_OFFSET,
    };
}

static AfeTransmitControl afe_transmit_decode(const IfxDspAfe *p) {
    return p->decode_transmit(p->registers[TEAK_AFE_VTXCTRL]);
}

static AudioInputBus *afe_input_get_selected(const IfxDspAfe *p, const AfeTransmitControl *control) {
    if (!afe_transmit_active(p) || !control->talk || !control->input_enabled)
        return NULL;

    switch (p->registers[TEAK_AFE_VTXCTRL] & TEAK_AFE_VTXCTRL_TXINSEL) {
        case TEAK_AFE_VTXCTRL_TXINSEL_MIC1:
            return p->input_buses[AFE_INPUT_MIC1];
        case TEAK_AFE_VTXCTRL_TXINSEL_MIC2:
            return p->input_buses[AFE_INPUT_MIC2];
    }
    return NULL;
}

static void afe_inputs_update(IfxDspAfe *p) {
    AfeTransmitControl control = afe_transmit_decode(p);
    AudioInputBus *input = afe_input_get_selected(p, &control);
    uint32_t rate_hz = afe_transmit_is_rate_16_khz(p) ? 16000 : 8000;

    p->input_gain_q16 = lround(AFE_TX_UNITY_GAIN_Q16 * pow(10.0, control.gain_db / 20.0));
    if (input == p->active_input && (input == NULL || rate_hz == p->input_rate_hz))
        return;

    if (p->active_input != NULL)
        audio_input_stop(p->active_input);
    if (input != NULL)
        audio_input_start(input, rate_hz);
    p->active_input = input;
    p->input_rate_hz = rate_hz;
}

static size_t afe_transmit_sample_cycles(const IfxDspAfe *p) {
    return afe_transmit_is_rate_16_khz(p) ? 500 : 1000;
}

static void afe_receive_write(IfxDspAfe *p, const uint16_t *frame) {
    for (size_t i = 0; i < AFE_OUTPUT_COUNT; i++) {
        if (p->output_active[i])
            audio_line_write(p->output_buses[i], 0, (const int16_t *) frame, 1);
    }
}

static void afe_receive_publish(IfxDspAfe *p, uint16_t word) {
    if (!afe_receive_is_stereo(p)) {
        afe_receive_write(p, &word);
        return;
    }
    if ((p->receive_position & 1) == 0) {
        p->receive_first_word = word;
        return;
    }
    uint16_t frame[] = { p->receive_first_word, word };
    afe_receive_write(p, frame);
}

static void afe_receive_word(IfxDspAfe *p) {
    uint16_t interrupt_position = p->registers[TEAK_AFE_INTPTR] & TEAK_AFE_INTPTR_RXINTPTR;
    uint16_t word = p->peripheral.ram[AFE_DAC_RING_OFFSET + p->receive_position];

    afe_receive_publish(p, word);

    p->receive_position++;
    p->receive_position &= TEAK_AFE_RWADDR_RDADDR;
    if (p->receive_position == interrupt_position)
        qemu_irq_pulse(p->irqs[AFE_IRQ_RX]);
}

static uint16_t afe_transmit_convert(IfxDspAfe *p) {
    AfeTransmitControl control = afe_transmit_decode(p);

    if (control.powered_down)
        return AFE_POWER_DOWN_SAMPLES[p->transmit_position];
    if (!control.talk)
        return 0;

    int16_t input = 0;
    if (p->active_input != NULL)
        audio_input_read(p->active_input, &input, 1);

    int64_t sample = (((int64_t) input * p->input_gain_q16) >> 16) + control.offset;
    return (uint16_t) MIN(MAX(sample, INT16_MIN), INT16_MAX);
}

static void afe_transmit_sample(IfxDspAfe *p) {
    uint16_t interrupt_position = p->registers[TEAK_AFE_INTPTR] >> TEAK_AFE_INTPTR_TXINTPTR_SHIFT;

    p->peripheral.ram[p->transmit_position] = afe_transmit_convert(p);

    p->transmit_position++;
    p->transmit_position &= TEAK_AFE_RWADDR_WRADDR >> TEAK_AFE_RWADDR_WRADDR_SHIFT;
    if (p->transmit_position == interrupt_position)
        qemu_irq_pulse(p->irqs[AFE_IRQ_TX]);
}

static uint32_t afe_get_clock_hz(const IfxDspAfe *p) {
    return p->peripheral.ms_clock_hz / AFE_MS_CLOCK_DIVIDER;
}

static size_t afe_dsp_cycles_to_afe_cycles(IfxDspAfe *p, size_t dsp_cycles) {
    if (p->peripheral.clock_hz == 0)
        return 0;

    p->clock_phase += (uint64_t) dsp_cycles * afe_get_clock_hz(p);
    size_t afe_cycles = p->clock_phase / p->peripheral.clock_hz;
    p->clock_phase %= p->peripheral.clock_hz;
    return afe_cycles;
}

static void afe_advance(IfxDspAfe *p, size_t cycles) {
    size_t remaining_cycles = afe_dsp_cycles_to_afe_cycles(p, cycles);

    while (remaining_cycles != 0) {
        bool receive_active = afe_receive_active(p);
        bool transmit_active = afe_transmit_active(p);

        if (!receive_active && !transmit_active)
            return;

        size_t receive_period = afe_receive_word_cycles(p);
        size_t transmit_period = afe_transmit_sample_cycles(p);

        if (receive_active && p->receive_cycles >= receive_period) {
            p->receive_cycles -= receive_period;
            afe_receive_word(p);
        }
        if (transmit_active && p->transmit_cycles >= transmit_period) {
            p->transmit_cycles -= transmit_period;
            afe_transmit_sample(p);
        }

        size_t receive_step = receive_active ? receive_period - p->receive_cycles : SIZE_MAX;
        size_t transmit_step = transmit_active ? transmit_period - p->transmit_cycles : SIZE_MAX;
        size_t step = MIN(remaining_cycles, MIN(receive_step, transmit_step));

        if (receive_active)
            p->receive_cycles += step;
        if (transmit_active)
            p->transmit_cycles += step;
        remaining_cycles -= step;

        if (receive_active && p->receive_cycles == receive_period) {
            p->receive_cycles = 0;
            afe_receive_word(p);
        }
        if (transmit_active && p->transmit_cycles == transmit_period) {
            p->transmit_cycles = 0;
            afe_transmit_sample(p);
        }
    }
}

static size_t afe_cycles_until_interrupt(size_t cycles, size_t period, uint16_t position, uint16_t interrupt_position) {
    size_t following_positions = (interrupt_position - position - 1) & (AFE_RING_POSITIONS - 1);
    return period - MIN(cycles, period) + following_positions * period;
}

static size_t afe_cycles_to_dsp_cycles(const IfxDspAfe *p, size_t afe_cycles) {
    uint32_t afe_clock_hz = afe_get_clock_hz(p);

    if (afe_cycles == SIZE_MAX || p->peripheral.clock_hz == 0 || afe_clock_hz == 0)
        return SIZE_MAX;
    if (afe_cycles == 0)
        return 0;
    return DIV_ROUND_UP((uint64_t) afe_cycles * p->peripheral.clock_hz - p->clock_phase, afe_clock_hz);
}

static void afe_arm(IfxDspAfe *p) {
    uint16_t interrupt_positions = p->registers[TEAK_AFE_INTPTR];
    size_t word_cycles = SIZE_MAX;
    size_t interrupt_cycles = SIZE_MAX;

    if (afe_receive_active(p)) {
        size_t period = afe_receive_word_cycles(p);

        word_cycles = period - MIN(p->receive_cycles, period);
        interrupt_cycles = afe_cycles_until_interrupt(p->receive_cycles, period, p->receive_position,
            interrupt_positions & TEAK_AFE_INTPTR_RXINTPTR);
    }
    if (afe_transmit_active(p)) {
        size_t period = afe_transmit_sample_cycles(p);

        word_cycles = MIN(word_cycles, period - MIN(p->transmit_cycles, period));
        interrupt_cycles = MIN(interrupt_cycles, afe_cycles_until_interrupt(p->transmit_cycles, period,
            p->transmit_position, interrupt_positions >> TEAK_AFE_INTPTR_TXINTPTR_SHIFT));
    }
    dsp_peripheral_arm_background(&p->peripheral, afe_cycles_to_dsp_cycles(p, word_cycles));
    dsp_peripheral_arm_event(&p->peripheral, afe_cycles_to_dsp_cycles(p, interrupt_cycles));
}

static bool afe_is_active(DspPeripheral *peripheral) {
    IfxDspAfe *p = container_of(peripheral, IfxDspAfe, peripheral);
    return afe_receive_active(p) || afe_transmit_active(p);
}

static void afe_update(DspPeripheral *peripheral) {
    IfxDspAfe *p = container_of(peripheral, IfxDspAfe, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!afe_is_active(peripheral))
        return;
    afe_advance(p, cycles);
    afe_arm(p);
}

static void afe_clock_changed(DspPeripheral *peripheral) {
    container_of(peripheral, IfxDspAfe, peripheral)->clock_phase = 0;
}

static uint64_t afe_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspAfe *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    afe_update(&p->peripheral);
    switch (offset) {
        case TEAK_AFE_RWADDR:
            value = p->receive_position | p->transmit_position << TEAK_AFE_RWADDR_WRADDR_SHIFT;
            break;

        default:
            value = offset < AFE_REGISTER_COUNT ? p->registers[offset] : 0;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void afe_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspAfe *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    afe_update(&p->peripheral);
    switch (offset) {
        case TEAK_AFE_INTPTR:
            p->registers[offset] = value & (TEAK_AFE_INTPTR_RXINTPTR | TEAK_AFE_INTPTR_TXINTPTR);
            break;

        case TEAK_AFE_BCON:
            p->registers[offset] = value & AFE_CONTROL_MASK;
            if (!afe_receive_active(p)) {
                p->receive_position = 0;
                p->receive_cycles = 0;
            }
            if (!afe_transmit_active(p)) {
                p->transmit_position = 0;
                p->transmit_cycles = 0;
            }
            afe_outputs_update(p);
            afe_inputs_update(p);
            break;

        case TEAK_AFE_VRXCTRL1:
        case TEAK_AFE_VRXCTRL2:
            p->registers[offset] = value;
            afe_outputs_update(p);
            break;

        case TEAK_AFE_VTXCTRL:
            p->registers[offset] = value;
            afe_inputs_update(p);
            break;

        case TEAK_AFE_RWADDR:
            break;

        default:
            if (offset < AFE_REGISTER_COUNT)
                p->registers[offset] = value;
            break;
    }

    afe_arm(p);
    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps afe_mmio_ops = {
    .read = afe_read,
    .write = afe_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static const Property afe_properties[] = {
    DEFINE_PROP_LINK("ep-bus", IfxDspAfe, output_buses[AFE_OUTPUT_LINE_OUT], TYPE_AUDIO_LINE_BUS, AudioLineBus *),
    DEFINE_PROP_LINK("eppa-bus", IfxDspAfe, output_buses[AFE_OUTPUT_POWER_AUDIO], TYPE_AUDIO_LINE_BUS, AudioLineBus *),
    DEFINE_PROP_LINK("mic1-bus", IfxDspAfe, input_buses[AFE_INPUT_MIC1], TYPE_AUDIO_INPUT_BUS, AudioInputBus *),
    DEFINE_PROP_LINK("mic2-bus", IfxDspAfe, input_buses[AFE_INPUT_MIC2], TYPE_AUDIO_INPUT_BUS, AudioInputBus *),
};

static void afe_reset(DeviceState *dev) {
    IfxDspAfe *p = IFX_DSP_AFE(dev);

    memset(p->registers, 0, sizeof(p->registers));
    p->receive_position = 0;
    p->receive_first_word = 0;
    p->transmit_position = 0;
    p->receive_cycles = 0;
    p->transmit_cycles = 0;
    p->clock_phase = 0;
    afe_outputs_update(p);
    afe_inputs_update(p);
}

static void afe_init(Object *obj) {
    IfxDspAfe *p = IFX_DSP_AFE(obj);

    p->decode_transmit = IFX_DSP_AFE_GET_CLASS(obj)->decode_transmit;
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[AFE_IRQ_RX], "RX", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->irqs[AFE_IRQ_TX], "TX", 1);
}

static void afe_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &afe_mmio_ops;
    class->update = afe_update;
    class->clock_changed = afe_clock_changed;
    class->is_active = afe_is_active;
    IFX_DSP_AFE_CLASS(klass)->decode_transmit = afe_transmit_decode_v1;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), afe_reset);
    device_class_set_props(DEVICE_CLASS(klass), afe_properties);
}

static void afe_v2_class_init(ObjectClass *klass, const void *_data) {
    IFX_DSP_AFE_CLASS(klass)->decode_transmit = afe_transmit_decode_v2;
}

static const TypeInfo afe_info = {
    .name = TYPE_IFX_DSP_AFE,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspAfe),
    .instance_init = afe_init,
    .class_size = sizeof(IfxDspAfeClass),
    .class_init = afe_class_init,
};

static const TypeInfo afe_v2_info = {
    .name = TYPE_IFX_DSP_AFE_V2,
    .parent = TYPE_IFX_DSP_AFE,
    .class_init = afe_v2_class_init,
};

static void afe_register_types(void) {
    type_register_static(&afe_info);
    type_register_static(&afe_v2_info);
}
type_init(afe_register_types)
