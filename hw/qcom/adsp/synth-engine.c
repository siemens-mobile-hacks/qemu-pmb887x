/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "synth-engine.h"
#include "tone.h"

#define ENGINE_CHANNELS (SYNTH_SEQUENCES * SYNTH_CHANNELS_PER_SEQUENCE)
#define ENGINE_DRUM_CHANNEL 9
#define ENGINE_MAX_VOICES 72
/* The envelopes and the LFOs advance once in this number of samples. */
#define ENGINE_STEP_SAMPLES 16
/* The conversion of the HP voices to the rate of the output. Their rate is a multiple of the unit. */
#define ENGINE_HP_PHASES 6
#define ENGINE_HP_RATE_UNIT_HZ (SYNTH_RATE_HZ / ENGINE_HP_PHASES)
#define ENGINE_HP_TAPS 16
#define ENGINE_HP_HISTORY (ENGINE_HP_TAPS - 1)
/* Leaves room for the sum of the voices. The real headroom is not known. */
#define ENGINE_VOICE_GAIN 0.25f
#define ENGINE_SILENCE 0.0005f
#define ENGINE_LINEAR_VOLUME_UNITY 128.0f

/* The filter is not stable much above this step. The limit of the DSP is not known. */
#define ENGINE_MAX_FILTER_STEP 1.0f
#define ENGINE_RESONANCE_DB 1.5

#define MIDI_MAX_VALUE 127
#define MIDI_MAX_DOUBLE_VALUE 0x3FFF
#define MIDI_BEND_CENTER 0x2000
#define MIDI_TUNING_CENTER 0x2000
#define MIDI_UNITS_PER_SEMITONE 128.0f
#define MIDI_PEDAL_ON 0x40
#define MIDI_PAN_CENTER 0x40

enum MidiController {
    MIDI_CONTROL_BANK = 0x00,
    MIDI_CONTROL_MODULATION = 0x01,
    MIDI_CONTROL_DATA_HIGH = 0x06,
    MIDI_CONTROL_VOLUME = 0x07,
    MIDI_CONTROL_PAN = 0x0A,
    MIDI_CONTROL_EXPRESSION = 0x0B,
    MIDI_CONTROL_DATA_LOW = 0x26,
    MIDI_CONTROL_SUSTAIN = 0x40,
    MIDI_CONTROL_INCREMENT = 0x60,
    MIDI_CONTROL_DECREMENT = 0x61,
    MIDI_CONTROL_NRPN_LOW = 0x62,
    MIDI_CONTROL_NRPN_HIGH = 0x63,
    MIDI_CONTROL_RPN_LOW = 0x64,
    MIDI_CONTROL_RPN_HIGH = 0x65,
    MIDI_CONTROL_RESET = 0x79,
    MIDI_CONTROL_NOTES_OFF = 0x7B,
};

enum MidiParameter {
    MIDI_PARAMETER_BEND_RANGE,
    MIDI_PARAMETER_FINE_TUNING,
    MIDI_PARAMETER_COARSE_TUNING,
    MIDI_PARAMETER_COUNT,
    MIDI_PARAMETER_NONE = 0x3FFF,
};

enum EnvelopePhase {
    ENVELOPE_ATTACK,
    ENVELOPE_DECAY,
    ENVELOPE_RELEASE,
};

typedef struct EngineParameterRange EngineParameterRange;
typedef struct EngineChannel EngineChannel;
typedef struct EngineSequence EngineSequence;
typedef struct EngineEnvelope EngineEnvelope;
typedef struct EngineLfo EngineLfo;
typedef struct EngineVoice EngineVoice;

/* How the increment and decrement controllers change a parameter. A result out of the range is dropped. */
struct EngineParameterRange {
    uint16_t step;
    uint16_t min;
    uint16_t max;
};

/* A value of a parameter has 7 bits for each of its two data controllers. */
struct EngineChannel {
    uint8_t bank;
    uint8_t program;
    uint8_t volume;
    uint8_t pan;
    uint8_t expression;
    uint8_t modulation;
    uint8_t pressure;
    uint16_t bend;
    uint16_t parameter;
    uint16_t parameters[MIDI_PARAMETER_COUNT];
    bool is_sustained;
};

struct EngineSequence {
    float gain;
    int balance;
    float tuning;
};

struct EngineEnvelope {
    enum EnvelopePhase phase;
    float value;
    float elapsed_ms;
    float decay_rate;
    float release_rate;
};

struct EngineLfo {
    float elapsed_ms;
    float phase;
};

struct EngineVoice {
    uint32_t rate_hz;
    bool is_active;
    bool is_key_held;
    uint8_t channel;
    uint8_t key;
    uint32_t age;
    SynthRegion region;
    uint8_t velocity;
    double position;
    float filter_step;
    float damping;
    float filter_low;
    float filter_band;
    EngineEnvelope amplitude;
    EngineEnvelope filter;
    EngineEnvelope frequency;
    EngineLfo lfos[2];
};

struct SynthEngine {
    const SynthBank *bank;
    uint32_t output_channels;
    uint32_t note_count;
    EngineSequence sequences[SYNTH_SEQUENCES];
    float hp_taps[ENGINE_HP_PHASES][ENGINE_HP_TAPS];
    float hp_history[ENGINE_HP_HISTORY * ADSP_MAX_CHANNELS];
    EngineChannel channels[ENGINE_CHANNELS];
    EngineVoice voices[SYNTH_KIND_COUNT][ENGINE_MAX_VOICES];
};

static const EngineParameterRange ENGINE_PARAMETER_RANGES[MIDI_PARAMETER_COUNT] = {
    [MIDI_PARAMETER_BEND_RANGE] = { 128, 0, MIDI_MAX_DOUBLE_VALUE },
    [MIDI_PARAMETER_FINE_TUNING] = { 1, 0, MIDI_MAX_DOUBLE_VALUE },
    [MIDI_PARAMETER_COARSE_TUNING] = { 1, MIDI_TUNING_CENTER - 64, MIDI_TUNING_CENTER + 63 },
};

static float voice_get_step_ms(const EngineVoice *voice) {
    return ENGINE_STEP_SAMPLES * 1000.0f / voice->rate_hz;
}

static float engine_time_to_rate(float time_ms, float step_ms) {
    return time_ms > 0 ? 1.0f - expf(-step_ms / time_ms) : 1.0f;
}

static void envelope_start(EngineEnvelope *envelope, const SynthEnvelope *shape, float step_ms) {
    *envelope = (EngineEnvelope) {
        .phase = ENVELOPE_ATTACK,
        .value = shape->initial,
        .decay_rate = engine_time_to_rate(shape->decay_ms, step_ms),
        .release_rate = engine_time_to_rate(shape->release_ms, step_ms),
    };
}

static void envelope_advance(EngineEnvelope *envelope, const SynthEnvelope *shape, float step_ms) {
    switch (envelope->phase) {
        case ENVELOPE_ATTACK:
            envelope->elapsed_ms += step_ms;
            if (envelope->elapsed_ms >= shape->attack_ms) {
                envelope->value = shape->peak;
                envelope->phase = ENVELOPE_DECAY;
            } else {
                float progress = envelope->elapsed_ms / shape->attack_ms;

                envelope->value = shape->initial + (shape->peak - shape->initial) * progress;
            }
            break;
        case ENVELOPE_DECAY:
            envelope->value += (shape->sustain - envelope->value) * envelope->decay_rate;
            break;
        case ENVELOPE_RELEASE:
            envelope->value += (shape->final - envelope->value) * envelope->release_rate;
            break;
    }
}

/* Returns a value from -1 to 1. */
static float lfo_advance(EngineLfo *lfo, const SynthLfo *settings, float step_ms) {
    bool is_reversed = settings->shape == SYNTH_LFO_TRIANGLE_REVERSED || settings->shape == SYNTH_LFO_SQUARE_REVERSED;
    float value;

    if (lfo->elapsed_ms < settings->delay_ms) {
        lfo->elapsed_ms += step_ms;
        return 0;
    }
    lfo->phase += settings->frequency_hz * step_ms / 1000.0f;
    lfo->phase -= floorf(lfo->phase);

    switch (settings->shape) {
        case SYNTH_LFO_SQUARE:
        case SYNTH_LFO_SQUARE_REVERSED:
            value = lfo->phase < 0.5f ? 1.0f : -1.0f;
            break;
        case SYNTH_LFO_TRIANGLE:
        case SYNTH_LFO_TRIANGLE_REVERSED:
            value = 1.0f - fabsf(4.0f * fmodf(lfo->phase + 0.25f, 1.0f) - 2.0f);
            break;
        default:
            value = sinf(lfo->phase * 2.0f * (float) M_PI);
            break;
    }
    return is_reversed ? -value : value;
}

static uint8_t lfo_get_depth(const EngineChannel *channel, uint8_t depth, bool is_on_wheel) {
    return is_on_wheel ? MIN(depth + channel->modulation + channel->pressure, MIDI_MAX_VALUE) : depth;
}

static void channel_reset_controllers(EngineChannel *channel) {
    channel->expression = MIDI_MAX_VALUE;
    channel->modulation = 0;
    channel->pressure = 0;
    channel->bend = MIDI_BEND_CENTER;
    channel->parameter = MIDI_PARAMETER_NONE;
    channel->is_sustained = false;
}

/* Returns the offset of the channel in semitones. */
static float channel_get_pitch(const EngineChannel *channel) {
    float bend = (channel->bend - MIDI_BEND_CENTER) / (float) MIDI_BEND_CENTER;
    float bend_range = channel->parameters[MIDI_PARAMETER_BEND_RANGE] / MIDI_UNITS_PER_SEMITONE;
    float fine = (channel->parameters[MIDI_PARAMETER_FINE_TUNING] - MIDI_TUNING_CENTER) / (float) MIDI_TUNING_CENTER;
    int coarse = channel->parameters[MIDI_PARAMETER_COARSE_TUNING] - MIDI_TUNING_CENTER;

    return bend * bend_range + fine + coarse / MIDI_UNITS_PER_SEMITONE;
}

static void channel_set_parameter(EngineChannel *channel, uint16_t mask, uint16_t value) {
    if (channel->parameter < MIDI_PARAMETER_COUNT) {
        uint16_t *parameter = &channel->parameters[channel->parameter];

        *parameter = (*parameter & ~mask) | value;
    }
}

static void channel_step_parameter(EngineChannel *channel, bool is_increment) {
    const EngineParameterRange *range;
    int value;

    if (channel->parameter >= MIDI_PARAMETER_COUNT)
        return;
    range = &ENGINE_PARAMETER_RANGES[channel->parameter];
    value = channel->parameters[channel->parameter] + (is_increment ? range->step : -range->step);
    if (is_increment ? value <= range->max : value >= range->min)
        channel->parameters[channel->parameter] = value;
}

/* The poles of the filter are at the angle of the cutoff, its low-pass output peaks at the gain of the resonance. */
static void voice_init_filter(EngineVoice *voice) {
    double peak_gain = pow(10.0, voice->region.resonance * ENGINE_RESONANCE_DB / 20.0);
    double sine = sin(voice->region.cutoff);
    double cosine = cos(voice->region.cutoff);
    double radius = (cosine + sine * sqrt(peak_gain * peak_gain - 1.0)) / (1.0 + peak_gain * sine);

    voice->filter_step = sqrt(1.0 - 2.0 * radius * cosine + radius * radius);
    voice->damping = (1.0 - radius * radius) / voice->filter_step;
}

static void voice_release(EngineVoice *voice) {
    voice->amplitude.phase = ENVELOPE_RELEASE;
    voice->filter.phase = ENVELOPE_RELEASE;
    voice->frequency.phase = ENVELOPE_RELEASE;
}

static void voice_stop(EngineVoice *voice) {
    voice->is_active = false;
    synth_wave_unload(&voice->region.wave);
}

/* A free voice, or the oldest one; the released voices go first. */
static EngineVoice *engine_allocate_voice(SynthEngine *engine, enum SynthKind kind) {
    EngineVoice *best = NULL;

    for (uint32_t i = 0; i < MIN(engine->bank->voices[kind], ENGINE_MAX_VOICES); i++) {
        EngineVoice *voice = &engine->voices[kind][i];
        bool is_released = voice->amplitude.phase == ENVELOPE_RELEASE;
        bool is_best_released = best && best->amplitude.phase == ENVELOPE_RELEASE;

        if (!voice->is_active)
            return voice;
        if (!best || (is_released && !is_best_released) || (is_released == is_best_released && voice->age < best->age))
            best = voice;
    }
    return best;
}

static void engine_release_keys(SynthEngine *engine, uint8_t channel, uint8_t first_key, uint8_t last_key) {
    if (synth_bank_is_one_shot(engine->bank, engine->channels[channel].bank))
        return;

    for (int kind = 0; kind < SYNTH_KIND_COUNT; kind++) {
        for (int i = 0; i < ENGINE_MAX_VOICES; i++) {
            EngineVoice *voice = &engine->voices[kind][i];

            if (!voice->is_active || voice->channel != channel || voice->key < first_key || voice->key > last_key)
                continue;
            voice->is_key_held = false;
            if (!engine->channels[channel].is_sustained)
                voice_release(voice);
        }
    }
}

static void engine_release_pedal(SynthEngine *engine, uint8_t channel) {
    if (synth_bank_is_one_shot(engine->bank, engine->channels[channel].bank))
        return;

    for (int kind = 0; kind < SYNTH_KIND_COUNT; kind++) {
        for (int i = 0; i < ENGINE_MAX_VOICES; i++) {
            EngineVoice *voice = &engine->voices[kind][i];

            if (voice->is_active && voice->channel == channel && !voice->is_key_held)
                voice_release(voice);
        }
    }
}

static void engine_start_note(SynthEngine *engine, uint8_t channel, uint8_t key, uint8_t velocity) {
    const EngineChannel *state = &engine->channels[channel];
    enum SynthKind kind = synth_bank_get_kind(state->bank);
    SynthRegion regions[SYNTH_MAX_LAYERS];
    int count = synth_bank_find_regions(engine->bank, state->bank, state->program, key, regions);

    engine_release_keys(engine, channel, key, key);
    for (int i = 0; i < count; i++) {
        EngineVoice *voice = engine_allocate_voice(engine, kind);
        float step_ms;

        if (!voice) {
            synth_wave_unload(&regions[i].wave);
            continue;
        }
        voice_stop(voice);
        *voice = (EngineVoice) {
            .rate_hz = kind == SYNTH_KIND_HP ? engine->bank->layout->hp_rate_hz : SYNTH_RATE_HZ,
            .is_active = true,
            .is_key_held = true,
            .channel = channel,
            .key = key,
            .age = engine->note_count++,
            .region = regions[i],
            .velocity = velocity,
        };
        voice_init_filter(voice);
        step_ms = voice_get_step_ms(voice);
        envelope_start(&voice->amplitude, &voice->region.amplitude, step_ms);
        envelope_start(&voice->filter, &voice->region.filter, step_ms);
        envelope_start(&voice->frequency, &voice->region.frequency, step_ms);
    }
}

static void engine_change_control(SynthEngine *engine, uint8_t channel, uint8_t controller, uint8_t value) {
    EngineChannel *state = &engine->channels[channel];
    bool is_drum_channel = channel % SYNTH_CHANNELS_PER_SEQUENCE == ENGINE_DRUM_CHANNEL;

    switch (controller) {
        case MIDI_CONTROL_BANK:
            state->bank = synth_bank_resolve(engine->bank, value, is_drum_channel);
            break;
        case MIDI_CONTROL_MODULATION:
            state->modulation = value;
            break;
        case MIDI_CONTROL_DATA_HIGH:
            channel_set_parameter(state, 0x3F80, value << 7);
            break;
        case MIDI_CONTROL_VOLUME:
            state->volume = value;
            break;
        case MIDI_CONTROL_PAN:
            state->pan = value;
            break;
        case MIDI_CONTROL_EXPRESSION:
            state->expression = value;
            break;
        case MIDI_CONTROL_DATA_LOW:
            channel_set_parameter(state, 0x007F, value);
            break;
        case MIDI_CONTROL_SUSTAIN:
            state->is_sustained = value >= MIDI_PEDAL_ON;
            if (!state->is_sustained)
                engine_release_pedal(engine, channel);
            break;
        case MIDI_CONTROL_INCREMENT:
            channel_step_parameter(state, true);
            break;
        case MIDI_CONTROL_DECREMENT:
            channel_step_parameter(state, false);
            break;
        case MIDI_CONTROL_NRPN_LOW:
        case MIDI_CONTROL_NRPN_HIGH:
            state->parameter = MIDI_PARAMETER_NONE;
            break;
        case MIDI_CONTROL_RPN_LOW:
            state->parameter = (state->parameter & 0x3F80) | value;
            break;
        case MIDI_CONTROL_RPN_HIGH:
            state->parameter = (state->parameter & 0x007F) | (value << 7);
            break;
        case MIDI_CONTROL_RESET:
            channel_reset_controllers(state);
            engine_release_pedal(engine, channel);
            break;
        case MIDI_CONTROL_NOTES_OFF:
            engine_release_keys(engine, channel, 0, MIDI_MAX_VALUE);
            break;
    }
}

static void engine_handle_channel_event(
    SynthEngine *engine,
    enum SynthEvent event,
    uint8_t channel,
    uint8_t data1,
    uint8_t data2
) {
    EngineChannel *state = &engine->channels[channel];

    switch (event) {
        case SYNTH_EVENT_NOTE_OFF:
            engine_release_keys(engine, channel, data1, data1);
            break;
        case SYNTH_EVENT_NOTE_ON:
            if (data2) {
                engine_start_note(engine, channel, data1, data2);
            } else {
                engine_release_keys(engine, channel, data1, data1);
            }
            break;
        case SYNTH_EVENT_KEY_PRESSURE:
            break;
        case SYNTH_EVENT_CONTROL_CHANGE:
            engine_change_control(engine, channel, data1, data2);
            break;
        case SYNTH_EVENT_PROGRAM_CHANGE:
            state->program = data1;
            break;
        case SYNTH_EVENT_CHANNEL_PRESSURE:
            state->pressure = data1;
            break;
        case SYNTH_EVENT_PITCH_BEND:
            state->bend = data1 | (data2 << 7);
            break;
    }
}

void synth_engine_handle_event(
    SynthEngine *engine,
    enum SynthEvent event,
    uint8_t sequence,
    uint8_t channel,
    uint8_t data1,
    uint8_t data2
) {
    int first_channel = sequence % SYNTH_SEQUENCES * SYNTH_CHANNELS_PER_SEQUENCE;

    data1 &= MIDI_MAX_VALUE;
    data2 &= MIDI_MAX_VALUE;
    if (channel < SYNTH_CHANNELS_PER_SEQUENCE) {
        engine_handle_channel_event(engine, event, first_channel + channel, data1, data2);
    } else if (channel == SYNTH_ALL_CHANNELS && event == SYNTH_EVENT_CONTROL_CHANGE) {
        for (int i = 0; i < SYNTH_CHANNELS_PER_SEQUENCE; i++)
            engine_handle_channel_event(engine, event, first_channel + i, data1, data2);
    }
}

static float voice_get_sample(EngineVoice *voice, float step) {
    const SynthWave *wave = &voice->region.wave;
    uint32_t index = voice->position;
    uint32_t next_index = index + 1 < wave->loop_end ? index + 1 : wave->loop_start;
    float sample = synth_wave_get_sample(wave, index);
    float next_sample = synth_wave_get_sample(wave, next_index);
    float fraction = voice->position - index;

    voice->position += step;
    if (voice->position >= wave->loop_end) {
        uint32_t loop_samples = MAX(wave->loop_end - wave->loop_start, 1);

        voice->position = wave->loop_start + fmod(voice->position - wave->loop_start, loop_samples);
    }
    return sample + (next_sample - sample) * fraction;
}

static float voice_filter_sample(EngineVoice *voice, float sample, float filter_step) {
    float high;

    voice->filter_low += filter_step * voice->filter_band;
    high = sample - voice->filter_low - voice->damping * voice->filter_band;
    voice->filter_band += filter_step * high;

    switch (voice->region.filter_type) {
        case SYNTH_FILTER_LOW_PASS:
            return voice->filter_low;
        case SYNTH_FILTER_HIGH_PASS:
            return high;
        default:
            return voice->damping * voice->filter_band;
    }
}

/* The volume, the expression and the velocity of a SMAF file are linear. */
static float engine_level_to_gain(const SynthEngine *engine, uint8_t level) {
    return engine->bank->is_smaf ? level / ENGINE_LINEAR_VOLUME_UNITY : synth_level_to_gain(level);
}

static void engine_render_step(SynthEngine *engine, EngineVoice *voice, float *mix, size_t count) {
    const EngineChannel *channel = &engine->channels[voice->channel];
    const EngineSequence *sequence = &engine->sequences[voice->channel / SYNTH_CHANNELS_PER_SEQUENCE];
    const SynthRegion *region = &voice->region;
    float step_ms = voice_get_step_ms(voice);
    float previous_level = voice->amplitude.value;
    float pitch = region->pitch + channel_get_pitch(channel) + sequence->tuning;
    float pitch_octaves = 0;
    float filter_octaves = 0;
    float volume_octaves = 0;
    float gain = ENGINE_VOICE_GAIN * sequence->gain;
    float pan_gains[ADSP_MAX_CHANNELS];
    float balance_gains[ADSP_MAX_CHANNELS];
    float step;
    float filter_step;

    for (size_t i = 0; i < ARRAY_SIZE(voice->lfos); i++) {
        const SynthLfo *lfo = &region->lfos[i];
        float value = lfo_advance(&voice->lfos[i], lfo, step_ms) / 64.0f;

        filter_octaves += value * lfo_get_depth(channel, lfo->filter_depth, lfo->is_filter_on_wheel);
        volume_octaves += value * lfo_get_depth(channel, lfo->volume_depth, lfo->is_volume_on_wheel);
        pitch_octaves += value * lfo_get_depth(channel, lfo->pitch_depth, lfo->is_pitch_on_wheel) / 32.0f;
    }
    envelope_advance(&voice->amplitude, &region->amplitude, step_ms);
    envelope_advance(&voice->filter, &region->filter, step_ms);
    envelope_advance(&voice->frequency, &region->frequency, step_ms);

    gain *= synth_level_to_gain(region->volume) * exp2f(volume_octaves);
    gain *= engine_level_to_gain(engine, voice->velocity);
    gain *= engine_level_to_gain(engine, channel->volume) * engine_level_to_gain(engine, channel->expression);
    adsp_get_pan_gains(channel->pan - MIDI_PAN_CENTER, (float) M_SQRT1_2, engine->output_channels, pan_gains);
    adsp_get_pan_gains(sequence->balance, 1.0f, engine->output_channels, balance_gains);
    pitch_octaves += voice->frequency.value + (pitch - SYNTH_TUNE_KEY) / 12.0f;
    step = region->wave.tune * exp2f(pitch_octaves);
    filter_step = MIN(voice->filter_step * exp2f(voice->filter.value + filter_octaves), ENGINE_MAX_FILTER_STEP);

    for (size_t i = 0; i < count; i++) {
        float level = previous_level + (voice->amplitude.value - previous_level) * (i + 1) / count;
        float sample = voice_filter_sample(voice, voice_get_sample(voice, step), filter_step) * gain * level;

        for (uint32_t side = 0; side < engine->output_channels; side++)
            *mix++ += sample * pan_gains[side] * balance_gains[side];
    }
    if (voice->amplitude.phase != ENVELOPE_ATTACK && voice->amplitude.value < ENGINE_SILENCE)
        voice_stop(voice);
}

static void engine_render_voices(SynthEngine *engine, enum SynthKind kind, float *mix, size_t count) {
    for (int i = 0; i < ENGINE_MAX_VOICES; i++) {
        EngineVoice *voice = &engine->voices[kind][i];

        for (size_t start = 0; start < count && voice->is_active; start += ENGINE_STEP_SAMPLES) {
            size_t step_count = MIN(count - start, ENGINE_STEP_SAMPLES);

            engine_render_step(engine, voice, mix + start * engine->output_channels, step_count);
        }
    }
}

/* Each phase is a windowed sinc for one position of an output sample between two input samples. */
static void engine_init_hp_taps(SynthEngine *engine) {
    for (int phase = 0; phase < ENGINE_HP_PHASES; phase++) {
        float *taps = engine->hp_taps[phase];
        float sum = 0;

        for (int i = 0; i < ENGINE_HP_TAPS; i++) {
            float distance = (float) M_PI * (i - ENGINE_HP_TAPS / 2 + phase / (float) ENGINE_HP_PHASES);
            float window = 0.5f + 0.5f * cosf(distance * 2.0f / ENGINE_HP_TAPS);

            taps[i] = distance != 0 ? window * sinf(distance) / distance : 1.0f;
            sum += taps[i];
        }
        for (int i = 0; i < ENGINE_HP_TAPS; i++)
            taps[i] /= sum;
    }
}

static void engine_mix_hp_voices(SynthEngine *engine, float *mix, size_t count) {
    uint32_t channels = engine->output_channels;
    uint32_t step = engine->bank->layout->hp_rate_hz / ENGINE_HP_RATE_UNIT_HZ;
    size_t hp_count = count * step / ENGINE_HP_PHASES;
    g_autofree float *hp_mix = g_new0(float, (ENGINE_HP_HISTORY + hp_count) * channels);
    size_t history_bytes = ENGINE_HP_HISTORY * channels * sizeof(hp_mix[0]);

    memcpy(hp_mix, engine->hp_history, history_bytes);
    engine_render_voices(engine, SYNTH_KIND_HP, hp_mix + ENGINE_HP_HISTORY * channels, hp_count);

    for (size_t i = 0; i < count; i++) {
        size_t position = i * step;
        const float *oldest = hp_mix + position / ENGINE_HP_PHASES * channels;
        const float *taps = engine->hp_taps[position % ENGINE_HP_PHASES];

        for (int tap = 0; tap < ENGINE_HP_TAPS; tap++) {
            for (uint32_t side = 0; side < channels; side++)
                mix[i * channels + side] += taps[ENGINE_HP_HISTORY - tap] * oldest[tap * channels + side];
        }
    }
    memcpy(engine->hp_history, hp_mix + hp_count * channels, history_bytes);
}

void synth_engine_render(SynthEngine *engine, float *mix, size_t count) {
    g_assert(count % ENGINE_HP_PHASES == 0);
    engine_mix_hp_voices(engine, mix, count);
    engine_render_voices(engine, SYNTH_KIND_HQ, mix, count);
}

void synth_engine_set_master_volume(SynthEngine *engine, uint8_t sequence, uint16_t volume) {
    engine->sequences[sequence % SYNTH_SEQUENCES].gain = volume / (float) MIDI_MAX_DOUBLE_VALUE;
}

void synth_engine_set_balance(SynthEngine *engine, uint8_t sequence, int balance) {
    engine->sequences[sequence % SYNTH_SEQUENCES].balance = balance;
}

void synth_engine_set_tuning(SynthEngine *engine, uint8_t sequence, uint16_t tuning) {
    engine->sequences[sequence % SYNTH_SEQUENCES].tuning = (tuning - MIDI_TUNING_CENTER) / MIDI_UNITS_PER_SEMITONE;
}

SynthEngine *synth_engine_new(const SynthBank *bank) {
    SynthEngine *engine = g_new0(SynthEngine, 1);

    engine->bank = bank;
    synth_engine_set_output_channels(engine, 1);
    engine_init_hp_taps(engine);
    return engine;
}

void synth_engine_set_output_channels(SynthEngine *engine, uint32_t channels) {
    engine->output_channels = channels;
    memset(engine->hp_history, 0, sizeof(engine->hp_history));
}

void synth_engine_free(SynthEngine *engine) {
    for (int kind = 0; kind < SYNTH_KIND_COUNT; kind++) {
        for (int i = 0; i < ENGINE_MAX_VOICES; i++)
            voice_stop(&engine->voices[kind][i]);
    }
    g_free(engine);
}

void synth_engine_reset_sequence(SynthEngine *engine, uint8_t sequence) {
    int first_channel = sequence % SYNTH_SEQUENCES * SYNTH_CHANNELS_PER_SEQUENCE;

    for (int kind = 0; kind < SYNTH_KIND_COUNT; kind++) {
        for (int i = 0; i < ENGINE_MAX_VOICES; i++) {
            EngineVoice *voice = &engine->voices[kind][i];

            if (voice->channel / SYNTH_CHANNELS_PER_SEQUENCE == sequence % SYNTH_SEQUENCES)
                voice_stop(voice);
        }
    }
    engine->sequences[sequence % SYNTH_SEQUENCES] = (EngineSequence) { .gain = 1.0f };
    for (int i = 0; i < SYNTH_CHANNELS_PER_SEQUENCE; i++) {
        EngineChannel *channel = &engine->channels[first_channel + i];

        *channel = (EngineChannel) {
            .bank = synth_bank_resolve(engine->bank, SYNTH_BANK_DEFAULT, i == ENGINE_DRUM_CHANNEL),
            .volume = 100,
            .pan = MIDI_PAN_CENTER,
            .parameters = {
                [MIDI_PARAMETER_BEND_RANGE] = 2 << 7,
                [MIDI_PARAMETER_FINE_TUNING] = MIDI_TUNING_CENTER,
                [MIDI_PARAMETER_COARSE_TUNING] = MIDI_TUNING_CENTER,
            },
        };
        channel_reset_controllers(channel);
    }
}

void synth_engine_reset(SynthEngine *engine) {
    for (int i = 0; i < SYNTH_SEQUENCES; i++)
        synth_engine_reset_sequence(engine, i);
}
