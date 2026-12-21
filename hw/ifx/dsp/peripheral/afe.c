#include "qemu/osdep.h"

#include <math.h>

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/arm/pmb887x/dsp/peripheral/internal.h"
#include "hw/arm/pmb887x/gen/dsp.h"

#define AFE_REGISTER_COUNT  (TEAK_AFE_RINGCTRL + 1)
#define AFE_INTERRUPT_GROUP 1

static const uint16_t AFE_CONTROL_MASK = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART |
    TEAK_AFE_BCON_RXRATE | TEAK_AFE_BCON_TXSTART | TEAK_AFE_BCON_TXRATE;

/*
 * The 0x80-word AFE RAM is split into two 0x40-word rings addressed by the
 * 6-bit RD/WR pointers. The DSP transmits its decoded playback samples to the
 * DAC through the upper ring (ram_base + 0x40), paced by the RX sample clock and
 * RXINTPTR; the lower ring (ram_base + 0) is the mic-ADC capture buffer. The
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

typedef enum afe_input_id_t afe_input_id_t;
typedef enum afe_output_id_t afe_output_id_t;
typedef enum afe_version_t afe_version_t;
typedef struct afe_output_t afe_output_t;
typedef struct afe_state_t afe_state_t;
typedef struct afe_transmit_control_t afe_transmit_control_t;

enum afe_version_t {
    AFE_VERSION_1 = 1,
    AFE_VERSION_2 = 2,
};

enum afe_input_id_t {
    AFE_INPUT_MIC1,
    AFE_INPUT_MIC2,
    AFE_INPUT_COUNT,
};

enum afe_output_id_t {
    AFE_OUTPUT_LINE_OUT,
    AFE_OUTPUT_POWER_AUDIO,
    AFE_OUTPUT_COUNT,
};

struct afe_output_t {
    uint16_t enable;
    uint16_t ringer_mode;
    uint16_t gain;
    uint16_t gain_shift;
};

static const uint16_t AFE_DAC_ENABLE = TEAK_AFE_VRXCTRL2_RXDAC | TEAK_AFE_VRXCTRL2_RXDAC2;

static const afe_output_t AFE_OUTPUTS[AFE_OUTPUT_COUNT] = {
    [AFE_OUTPUT_LINE_OUT] = {
        TEAK_AFE_VRXCTRL2_VEPSP, TEAK_AFE_VRXCTRL2_RINGSELSP,
        TEAK_AFE_VRXCTRL1_RXGAINSP, TEAK_AFE_VRXCTRL1_RXGAINSP_SHIFT,
    },
    [AFE_OUTPUT_POWER_AUDIO] = {
        TEAK_AFE_VRXCTRL2_VEPPA, TEAK_AFE_VRXCTRL2_RINGSELPA,
        TEAK_AFE_VRXCTRL1_RXGAINPA, TEAK_AFE_VRXCTRL1_RXGAINPA_SHIFT,
    },
};

struct afe_transmit_control_t {
    bool powered_down;
    bool talk;
    bool input_enabled;
    int gain_db;
    int offset;
};

struct afe_state_t {
    afe_version_t version;
    uint16_t registers[AFE_REGISTER_COUNT];
    dsp_device_t *interrupt;
    dsp_host_t host;
    uint16_t ram_base;
    uint16_t receive_position;
    uint16_t receive_first_word;
    uint16_t transmit_position;
    size_t receive_cycles;
    size_t transmit_cycles;
    uint32_t clock_hz;
    uint32_t ms_clock_hz;
    uint64_t clock_phase;
    AudioLineBus *output_buses[AFE_OUTPUT_COUNT];
    bool output_active[AFE_OUTPUT_COUNT];
    AudioInputBus *input_buses[AFE_INPUT_COUNT];
    AudioInputBus *active_input;
    uint32_t input_rate_hz;
    int32_t input_gain_q16;
};

static bool afe_receive_active(const afe_state_t *state) {
    uint16_t control = state->registers[TEAK_AFE_BCON];
    uint16_t active = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_RXSTART;
    return (control & active) == active;
}

static bool afe_transmit_active(const afe_state_t *state) {
    uint16_t control = state->registers[TEAK_AFE_BCON];
    uint16_t active = TEAK_AFE_BCON_MODE | TEAK_AFE_BCON_TXSTART;
    return (control & active) == active;
}

static void afe_destroy(dsp_device_t *device) {
    g_free(device->state);
}

static bool afe_read(dsp_device_t *device, uint16_t offset, uint32_t pc, uint16_t *value) {
    afe_state_t *state = device->state;

    switch (offset) {
        case TEAK_AFE_RWADDR:
            *value = state->receive_position | state->transmit_position << TEAK_AFE_RWADDR_WRADDR_SHIFT;
            break;

        default:
            *value = offset < AFE_REGISTER_COUNT ? state->registers[offset] : 0;
            break;
    }

    dsp_device_debug_io(device, offset, *value, false, pc);
    return true;
}

/* From 31.746 kHz each receive sample is a pair of ring words. */
static bool afe_receive_is_stereo(const afe_state_t *state) {
    switch (state->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
        case TEAK_AFE_BCON_RXRATE_KHZ_8:
        case TEAK_AFE_BCON_RXRATE_KHZ_16:
            return false;
    }
    return true;
}

static size_t afe_receive_word_cycles(const afe_state_t *state) {
    switch (state->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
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

static unsigned afe_receive_sample_rate_hz(const afe_state_t *state) {
    switch (state->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_RXRATE) {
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

static bool afe_output_is_active(const afe_state_t *state, const afe_output_t *output) {
    uint16_t control = state->registers[TEAK_AFE_VRXCTRL2];

    if (!afe_receive_active(state))
        return false;
    if ((control & AFE_DAC_ENABLE) == 0)
        return false;
    if ((control & output->enable) == 0)
        return false;
    return (control & output->ringer_mode) == 0;
}

static int afe_output_get_gain_mb(const afe_state_t *state, const afe_output_t *output) {
    uint16_t code = (state->registers[TEAK_AFE_VRXCTRL1] & output->gain) >> output->gain_shift;
    return -AFE_GAIN_STEP_MB * code;
}

static void afe_outputs_update(afe_state_t *state) {
    AudioLineFormat format = {
        .sample_rate_hz = afe_receive_sample_rate_hz(state),
        .channels = afe_receive_is_stereo(state) ? 2 : 1,
        .buffer_ms = AFE_OUTPUT_BUFFER_MS,
    };

    for (size_t i = 0; i < AFE_OUTPUT_COUNT; i++) {
        const afe_output_t *output = &AFE_OUTPUTS[i];
        bool active = afe_output_is_active(state, output);

        if (active) {
            audio_line_set_gain(state->output_buses[i], 0, afe_output_get_gain_mb(state, output));
            audio_line_start(state->output_buses[i], 0, &format);
        } else if (state->output_active[i]) {
            audio_line_stop(state->output_buses[i], 0);
        }
        state->output_active[i] = active;
    }
}

static bool afe_transmit_is_rate_16_khz(const afe_state_t *state) {
    return (state->registers[TEAK_AFE_BCON] & TEAK_AFE_BCON_TXRATE) == TEAK_AFE_BCON_TXRATE_KHZ_16;
}

static afe_transmit_control_t afe_transmit_decode_v1(uint16_t control) {
    uint16_t mode = control & TEAK_AFEv1_VTXCTRL_TXMODE;
    uint16_t gain_code = (control & TEAK_AFEv1_VTXCTRL_TXGAIN) >> TEAK_AFEv1_VTXCTRL_TXGAIN_SHIFT;

    return (afe_transmit_control_t) {
        .powered_down = mode == TEAK_AFEv1_VTXCTRL_TXMODE_POWER_DOWN,
        .talk = mode == TEAK_AFEv1_VTXCTRL_TXMODE_TALK,
        .input_enabled = (control & TEAK_AFEv1_VTXCTRL_TXINEN) != 0,
        .gain_db = gain_code * AFE_V1_TX_GAIN_STEP_DB,
        .offset = AFE_V1_TX_OFFSET,
    };
}

static afe_transmit_control_t afe_transmit_decode_v2(uint16_t control) {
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
    return (afe_transmit_control_t) {
        .powered_down = mode == TEAK_AFEv2_VTXCTRL_TXMODE_POWER_DOWN,
        .talk = mode == TEAK_AFEv2_VTXCTRL_TXMODE_TALK,
        .input_enabled = (control & TEAK_AFEv2_VTXCTRL_VMIC) != TEAK_AFEv2_VTXCTRL_VMIC_POWER_DOWN,
        .gain_db = gain_db,
        .offset = AFE_V2_TX_OFFSET,
    };
}

static afe_transmit_control_t afe_transmit_decode(const afe_state_t *state) {
    uint16_t control = state->registers[TEAK_AFE_VTXCTRL];

    switch (state->version) {
        case AFE_VERSION_1:
            return afe_transmit_decode_v1(control);
        case AFE_VERSION_2:
            return afe_transmit_decode_v2(control);
    }
    g_assert_not_reached();
}

static AudioInputBus *afe_input_get_selected(const afe_state_t *state, const afe_transmit_control_t *control) {
    if (!afe_transmit_active(state) || !control->talk || !control->input_enabled)
        return NULL;

    switch (state->registers[TEAK_AFE_VTXCTRL] & TEAK_AFE_VTXCTRL_TXINSEL) {
        case TEAK_AFE_VTXCTRL_TXINSEL_MIC1:
            return state->input_buses[AFE_INPUT_MIC1];
        case TEAK_AFE_VTXCTRL_TXINSEL_MIC2:
            return state->input_buses[AFE_INPUT_MIC2];
    }
    return NULL;
}

static void afe_inputs_update(afe_state_t *state) {
    afe_transmit_control_t control = afe_transmit_decode(state);
    AudioInputBus *input = afe_input_get_selected(state, &control);
    uint32_t rate_hz = afe_transmit_is_rate_16_khz(state) ? 16000 : 8000;

    state->input_gain_q16 = lround(AFE_TX_UNITY_GAIN_Q16 * pow(10.0, control.gain_db / 20.0));
    if (input == state->active_input && (input == NULL || rate_hz == state->input_rate_hz))
        return;

    if (state->active_input != NULL)
        audio_input_stop(state->active_input);
    if (input != NULL)
        audio_input_start(input, rate_hz);
    state->active_input = input;
    state->input_rate_hz = rate_hz;
}

static void afe_reset(dsp_device_t *device) {
    afe_state_t *state = device->state;
    afe_version_t version = state->version;
    dsp_device_t *interrupt = state->interrupt;
    dsp_host_t host = state->host;
    uint16_t ram_base = state->ram_base;
    uint32_t clock_hz = state->clock_hz;
    uint32_t ms_clock_hz = state->ms_clock_hz;
    AudioLineBus *output_buses[AFE_OUTPUT_COUNT];
    AudioInputBus *input_buses[AFE_INPUT_COUNT];

    state->registers[TEAK_AFE_BCON] = 0;
    afe_outputs_update(state);
    afe_inputs_update(state);
    memcpy(output_buses, state->output_buses, sizeof(output_buses));
    memcpy(input_buses, state->input_buses, sizeof(input_buses));

    memset(state, 0, sizeof(*state));
    state->version = version;
    state->interrupt = interrupt;
    state->host = host;
    state->ram_base = ram_base;
    state->clock_hz = clock_hz;
    state->ms_clock_hz = ms_clock_hz;
    memcpy(state->output_buses, output_buses, sizeof(output_buses));
    memcpy(state->input_buses, input_buses, sizeof(input_buses));
}

static size_t afe_transmit_sample_cycles(const afe_state_t *state) {
    return afe_transmit_is_rate_16_khz(state) ? 500 : 1000;
}

static bool afe_write(dsp_device_t *device, uint16_t offset, uint32_t pc, uint16_t value) {
    afe_state_t *state = device->state;

    switch (offset) {
        case TEAK_AFE_INTPTR:
            state->registers[offset] = value & (TEAK_AFE_INTPTR_RXINTPTR | TEAK_AFE_INTPTR_TXINTPTR);
            break;

        case TEAK_AFE_BCON:
            state->registers[offset] = value & AFE_CONTROL_MASK;
            if (!afe_receive_active(state)) {
                state->receive_position = 0;
                state->receive_cycles = 0;
            }
            if (!afe_transmit_active(state)) {
                state->transmit_position = 0;
                state->transmit_cycles = 0;
            }
            afe_outputs_update(state);
            afe_inputs_update(state);
            break;

        case TEAK_AFE_VRXCTRL1:
        case TEAK_AFE_VRXCTRL2:
            state->registers[offset] = value;
            afe_outputs_update(state);
            break;

        case TEAK_AFE_VTXCTRL:
            state->registers[offset] = value;
            afe_inputs_update(state);
            break;

        case TEAK_AFE_RWADDR:
            break;

        default:
            if (offset < AFE_REGISTER_COUNT)
                state->registers[offset] = value;
            break;
    }

    dsp_device_debug_io(device, offset, value, true, pc);
    return true;
}


static const dsp_device_ops_t afe_ops = {
    .destroy = afe_destroy,
    .reset = afe_reset,
    .read = afe_read,
    .write = afe_write,
};

dsp_device_t *afe_create(
    const pmb887x_dsp_peripheral_config_t *config,
    const DebugChannel *parent,
    dsp_device_t *interrupt,
    const dsp_host_t *host,
    AudioLineBus *ep_bus,
    AudioLineBus *eppa_bus,
    AudioInputBus *mic1_bus,
    AudioInputBus *mic2_bus
) {
    afe_state_t *state = g_new0(afe_state_t, 1);
    state->version = config->version;
    state->interrupt = interrupt;
    state->host = *host;
    state->ram_base = config->ram_base;
    state->output_buses[AFE_OUTPUT_LINE_OUT] = ep_bus;
    state->output_buses[AFE_OUTPUT_POWER_AUDIO] = eppa_bus;
    state->input_buses[AFE_INPUT_MIC1] = mic1_bus;
    state->input_buses[AFE_INPUT_MIC2] = mic2_bus;
    return dsp_device_create(config, parent, &afe_ops, state);
}

static void afe_receive_write(afe_state_t *state, const uint16_t *frame) {
    for (size_t i = 0; i < AFE_OUTPUT_COUNT; i++) {
        if (state->output_active[i])
            audio_line_write(state->output_buses[i], 0, (const int16_t *) frame, 1);
    }
}

static void afe_receive_publish(afe_state_t *state, uint16_t word) {
    if (!afe_receive_is_stereo(state)) {
        afe_receive_write(state, &word);
        return;
    }
    if ((state->receive_position & 1) == 0) {
        state->receive_first_word = word;
        return;
    }
    uint16_t frame[] = { state->receive_first_word, word };
    afe_receive_write(state, frame);
}

static void afe_receive_word(afe_state_t *state) {
    uint16_t interrupt_position = state->registers[TEAK_AFE_INTPTR] & TEAK_AFE_INTPTR_RXINTPTR;
    uint16_t word = state->host.data_read(state->host.opaque,
        state->ram_base + AFE_DAC_RING_OFFSET + state->receive_position);

    afe_receive_publish(state, word);

    state->receive_position++;
    state->receive_position &= TEAK_AFE_RWADDR_RDADDR;
    if (state->receive_position == interrupt_position)
        dsp_int_set_flags(state->interrupt, AFE_INTERRUPT_GROUP, TEAK_INT_FINTB0_VBRX);
}

static uint16_t afe_transmit_convert(afe_state_t *state) {
    afe_transmit_control_t control = afe_transmit_decode(state);

    if (control.powered_down)
        return AFE_POWER_DOWN_SAMPLES[state->transmit_position];
    if (!control.talk)
        return 0;

    int16_t input = 0;
    if (state->active_input != NULL)
        audio_input_read(state->active_input, &input, 1);

    int64_t sample = (((int64_t) input * state->input_gain_q16) >> 16) + control.offset;
    return (uint16_t) MIN(MAX(sample, INT16_MIN), INT16_MAX);
}

static void afe_transmit_sample(afe_state_t *state) {
    uint16_t interrupt_position = state->registers[TEAK_AFE_INTPTR] >> TEAK_AFE_INTPTR_TXINTPTR_SHIFT;

    state->host.data_write(state->host.opaque, state->ram_base + state->transmit_position,
        afe_transmit_convert(state));

    state->transmit_position++;
    state->transmit_position &= TEAK_AFE_RWADDR_WRADDR >> TEAK_AFE_RWADDR_WRADDR_SHIFT;
    if (state->transmit_position == interrupt_position)
        dsp_int_set_flags(state->interrupt, AFE_INTERRUPT_GROUP, TEAK_INT_FINTB0_VBTX);
}

static uint32_t afe_get_clock_hz(const afe_state_t *state) {
    return state->ms_clock_hz / AFE_MS_CLOCK_DIVIDER;
}

static size_t afe_dsp_cycles_to_afe_cycles(afe_state_t *state, size_t dsp_cycles) {
    if (state->clock_hz == 0)
        return 0;

    state->clock_phase += (uint64_t) dsp_cycles * afe_get_clock_hz(state);
    size_t afe_cycles = state->clock_phase / state->clock_hz;
    state->clock_phase %= state->clock_hz;
    return afe_cycles;
}

void afe_advance(dsp_device_t *device, size_t cycles) {
    afe_state_t *state = device->state;
    size_t remaining_cycles = afe_dsp_cycles_to_afe_cycles(state, cycles);

    while (remaining_cycles != 0) {
        bool receive_active = afe_receive_active(state);
        bool transmit_active = afe_transmit_active(state);

        if (!receive_active && !transmit_active)
            return;

        size_t receive_period = afe_receive_word_cycles(state);
        size_t transmit_period = afe_transmit_sample_cycles(state);

        if (receive_active && state->receive_cycles >= receive_period) {
            state->receive_cycles -= receive_period;
            afe_receive_word(state);
        }
        if (transmit_active && state->transmit_cycles >= transmit_period) {
            state->transmit_cycles -= transmit_period;
            afe_transmit_sample(state);
        }

        size_t receive_step = receive_active ? receive_period - state->receive_cycles : SIZE_MAX;
        size_t transmit_step = transmit_active ? transmit_period - state->transmit_cycles : SIZE_MAX;
        size_t step = MIN(remaining_cycles, MIN(receive_step, transmit_step));

        if (receive_active)
            state->receive_cycles += step;
        if (transmit_active)
            state->transmit_cycles += step;
        remaining_cycles -= step;

        if (receive_active && state->receive_cycles == receive_period) {
            state->receive_cycles = 0;
            afe_receive_word(state);
        }
        if (transmit_active && state->transmit_cycles == transmit_period) {
            state->transmit_cycles = 0;
            afe_transmit_sample(state);
        }
    }
}

static size_t afe_cycles_until_interrupt(size_t cycles, size_t period, uint16_t position, uint16_t interrupt_position) {
    size_t following_positions = (interrupt_position - position - 1) & (AFE_RING_POSITIONS - 1);
    return period - MIN(cycles, period) + following_positions * period;
}

size_t afe_get_cycles_until_event(const dsp_device_t *device) {
    const afe_state_t *state = device->state;
    uint32_t afe_clock_hz = afe_get_clock_hz(state);
    uint16_t interrupt_positions = state->registers[TEAK_AFE_INTPTR];
    size_t afe_cycles = SIZE_MAX;

    if (state->clock_hz == 0 || afe_clock_hz == 0)
        return SIZE_MAX;
    if (afe_receive_active(state)) {
        afe_cycles = MIN(afe_cycles, afe_cycles_until_interrupt(state->receive_cycles,
            afe_receive_word_cycles(state), state->receive_position,
            interrupt_positions & TEAK_AFE_INTPTR_RXINTPTR));
    }
    if (afe_transmit_active(state)) {
        afe_cycles = MIN(afe_cycles, afe_cycles_until_interrupt(state->transmit_cycles,
            afe_transmit_sample_cycles(state), state->transmit_position,
            interrupt_positions >> TEAK_AFE_INTPTR_TXINTPTR_SHIFT));
    }
    if (afe_cycles == SIZE_MAX)
        return SIZE_MAX;
    if (afe_cycles == 0)
        return 0;
    return DIV_ROUND_UP((uint64_t) afe_cycles * state->clock_hz - state->clock_phase, afe_clock_hz);
}

void afe_set_clock_hz(dsp_device_t *device, uint32_t frequency_hz) {
    afe_state_t *state = device->state;
    state->clock_hz = frequency_hz;
    state->clock_phase = 0;
}

void afe_set_ms_clock_hz(dsp_device_t *device, uint32_t frequency_hz) {
    afe_state_t *state = device->state;
    state->ms_clock_hz = frequency_hz;
}

bool afe_is_active(const dsp_device_t *device) {
    const afe_state_t *state = device->state;
    return afe_receive_active(state) || afe_transmit_active(state);
}
