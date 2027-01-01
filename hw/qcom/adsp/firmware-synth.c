/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/qcom/adie.h"
#include "qemu/timer.h"

#include "firmware-synth.h"
#include "synth-engine.h"
#include "tone.h"

#define SYNTH_BLOCK_NS (ADSP_SAMPLER_BLOCK_MS * SCALE_MS)
#define SYNTH_BUFFER_MS 60
#define SYNTH_PACKET_WORDS 0x200
#define SYNTH_BALANCE_CENTER 0x40
#define SYNTH_UNITY_OUTPUT_VOLUME 0x0100
#define SYNTH_FULL_SCALE 32768.0f

/* The codes of a packet that are not events of a channel. An exclusive message starts with F0 plus its sequence. */
enum SynthPacketCode {
    SYNTH_PACKET_EXCLUSIVE = 0xF0,
    SYNTH_PACKET_END_OF_EXCLUSIVE = 0xF7,
    SYNTH_PACKET_RESET = 0xFF,
};

/* The words of a device control message: the start, 7F, the device, 04, the message and its data. */
enum SynthDeviceControl {
    SYNTH_DEVICE_CONTROL_MESSAGE = 4,
    SYNTH_DEVICE_CONTROL_VALUE_LOW = 5,
    SYNTH_DEVICE_CONTROL_VALUE_HIGH = 6,
};

enum SynthDeviceMessage {
    SYNTH_DEVICE_MESSAGE_VOLUME = 0x01,
    SYNTH_DEVICE_MESSAGE_BALANCE = 0x02,
    SYNTH_DEVICE_MESSAGE_TUNING = 0x04,
    SYNTH_DEVICE_MESSAGE_RESET = 0x7F,
};

struct AdspSynth {
    QcomAdsp *dsp;
    QEMUTimer *timer;
    SynthBank bank;
    SynthEngine *engine;
    AdspSampler *sampler;
    const AdspSynthCells *cells;
    bool is_running;
    uint32_t output_channels;
    int64_t next_block_ns;
};

/*
 * An event of a channel has a word for each byte and a word for the channel after the status. The low half of its
 * status is the number of the sequence. Returns 0 for a code that is not known or does not end in @max_words.
 */
static uint32_t synth_get_code_words(AdspSynth *synth, uint32_t code_addr, uint32_t max_words) {
    uint16_t code = adsp_read16(synth->dsp, code_addr);

    if (code == SYNTH_PACKET_RESET)
        return 1;

    switch (code & 0xF0) {
        case SYNTH_PACKET_EXCLUSIVE:
            for (uint32_t words = 1; words <= max_words; words++) {
                if (adsp_read16(synth->dsp, code_addr + (words - 1) * 2) == SYNTH_PACKET_END_OF_EXCLUSIVE)
                    return words;
            }
            return 0;
        case SYNTH_EVENT_NOTE_OFF:
        case SYNTH_EVENT_NOTE_ON:
        case SYNTH_EVENT_KEY_PRESSURE:
        case SYNTH_EVENT_CONTROL_CHANGE:
        case SYNTH_EVENT_PITCH_BEND:
            return 4;
        case SYNTH_EVENT_PROGRAM_CHANGE:
        case SYNTH_EVENT_CHANNEL_PRESSURE:
            return 3;
        default:
            return 0;
    }
}

static void synth_play_event(AdspSynth *synth, uint32_t event_addr, uint32_t words) {
    QcomAdsp *dsp = synth->dsp;
    uint16_t status = adsp_read16(dsp, event_addr);
    enum SynthEvent event = status & 0xF0;
    uint8_t sequence = status & 0x0F;
    uint8_t channel = adsp_read16(dsp, event_addr + 2);
    uint8_t data1 = adsp_read16(dsp, event_addr + 4);
    uint8_t data2 = words > 3 ? adsp_read16(dsp, event_addr + 6) : 0;

    DEBUG_LOG(&dsp->dbg, "synthesizer event %02X: %02X %02X %02X\n", status, channel, data1, data2);
    synth_engine_handle_event(synth->engine, event, sequence, channel, data1, data2);
}

static void synth_handle_exclusive(AdspSynth *synth, uint32_t code_addr, uint32_t words) {
    static const uint16_t DEVICE_CONTROL[] = { 0x7F, 0x7F, 0x04 };
    QcomAdsp *dsp = synth->dsp;
    uint8_t sequence = adsp_read16(dsp, code_addr) & 0x0F;
    enum SynthDeviceMessage message = adsp_read16(dsp, code_addr + SYNTH_DEVICE_CONTROL_MESSAGE * 2);
    uint8_t value_low = adsp_read16(dsp, code_addr + SYNTH_DEVICE_CONTROL_VALUE_LOW * 2) & 0x7F;
    uint8_t value_high = adsp_read16(dsp, code_addr + SYNTH_DEVICE_CONTROL_VALUE_HIGH * 2) & 0x7F;
    uint16_t value = value_low | (value_high << 7);
    bool is_device_control = words > SYNTH_DEVICE_CONTROL_MESSAGE;

    for (uint32_t i = 0; i < ARRAY_SIZE(DEVICE_CONTROL); i++)
        is_device_control &= adsp_read16(dsp, code_addr + 2 + i * 2) == DEVICE_CONTROL[i];
    if (!is_device_control) {
        DEBUG_UNIMP(&dsp->dbg, "synthesizer system exclusive message, %u words\n", words);
        return;
    }

    switch (message) {
        case SYNTH_DEVICE_MESSAGE_VOLUME:
            synth_engine_set_master_volume(synth->engine, sequence, value);
            break;
        /* The DSP drops the low byte of the balance. */
        case SYNTH_DEVICE_MESSAGE_BALANCE:
            synth_engine_set_balance(synth->engine, sequence, value_high - SYNTH_BALANCE_CENTER);
            break;
        case SYNTH_DEVICE_MESSAGE_TUNING:
            synth_engine_set_tuning(synth->engine, sequence, value);
            break;
        case SYNTH_DEVICE_MESSAGE_RESET:
            synth_engine_reset_sequence(synth->engine, sequence);
            break;
        default:
            DEBUG_UNIMP(&dsp->dbg, "synthesizer device control message %02X\n", message);
            break;
    }
}

static void synth_receive_packet(AdspSynth *synth) {
    QcomAdsp *dsp = synth->dsp;
    uint32_t code_count = adsp_read16(dsp, synth->cells->packet_cell);
    uint32_t position = 0;

    if (!code_count)
        return;
    for (uint32_t i = 0; i < code_count; i++) {
        uint32_t code_addr = synth->cells->packet_cell + 2 + position * 2;
        uint16_t code = adsp_read16(dsp, code_addr);
        uint32_t max_words = SYNTH_PACKET_WORDS - position;
        uint32_t words = synth_get_code_words(synth, code_addr, max_words);

        if (!words || words > max_words) {
            DEBUG_UNIMP(&dsp->dbg, "synthesizer code %04X\n", code);
            break;
        }
        if (code == SYNTH_PACKET_RESET) {
            synth_engine_reset(synth->engine);
        } else if ((code & 0xF0) == SYNTH_PACKET_EXCLUSIVE) {
            synth_handle_exclusive(synth, code_addr, words);
        } else {
            synth_play_event(synth, code_addr, words);
        }
        position += words;
    }
    adsp_write16(dsp, synth->cells->packet_cell, 0);
}

static void synth_handle_timer(void *opaque) {
    AdspSynth *synth = opaque;
    QcomAdsp *dsp = synth->dsp;
    uint32_t channels = synth->output_channels;
    float mix[ADSP_SAMPLER_BLOCK_SAMPLES * ADSP_MAX_CHANNELS] = { 0 };
    int16_t samples[ADSP_SAMPLER_BLOCK_SAMPLES * ADSP_MAX_CHANNELS];
    float midi_volume = adsp_read16(dsp, synth->cells->midi_volume_cell) / (float) ADSP_SAMPLER_UNITY_VOLUME;
    float output_volume = adsp_read16(dsp, synth->cells->output_volume_cell) / (float) SYNTH_UNITY_OUTPUT_VOLUME;
    int16_t output_pan = adsp_read16(dsp, synth->cells->output_pan_cell);
    float pan_gains[ADSP_MAX_CHANNELS];

    synth_receive_packet(synth);
    synth_engine_render(synth->engine, mix, ADSP_SAMPLER_BLOCK_SAMPLES);
    for (size_t i = 0; i < ADSP_SAMPLER_BLOCK_SAMPLES * channels; i++)
        mix[i] *= midi_volume;
    adsp_sampler_mix(synth->sampler, mix, channels);

    adsp_get_pan_gains(output_pan, 1.0f, channels, pan_gains);
    for (size_t i = 0; i < ADSP_SAMPLER_BLOCK_SAMPLES * channels; i++) {
        float sample = mix[i] * output_volume * pan_gains[i % channels];

        samples[i] = CLAMP(sample * SYNTH_FULL_SCALE, INT16_MIN, INT16_MAX);
    }
    qcom_adie_write_playback(dsp->adie, samples, ADSP_SAMPLER_BLOCK_SAMPLES);

    synth->next_block_ns += SYNTH_BLOCK_NS;
    timer_mod_ns(synth->timer, synth->next_block_ns);
}

AdspSynth *adsp_synth_new(QcomAdsp *dsp) {
    AdspSynth *synth = g_new0(AdspSynth, 1);

    synth->dsp = dsp;
    synth->engine = synth_engine_new(&synth->bank);
    synth->sampler = adsp_sampler_new(dsp);
    synth->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, synth_handle_timer, synth);
    return synth;
}

void adsp_synth_free(AdspSynth *synth) {
    timer_free(synth->timer);
    synth_engine_free(synth->engine);
    synth_bank_unload(&synth->bank);
    adsp_sampler_free(synth->sampler);
    g_free(synth);
}

void adsp_synth_configure(AdspSynth *synth, const AdspSynthCells *cells) {
    synth->cells = cells;
    adsp_sampler_configure(synth->sampler, &cells->sampler);
    adsp_write16(synth->dsp, cells->packet_cell, 0);
}

static void synth_start_playback(AdspSynth *synth, uint32_t output_channels) {
    AudioLineFormat format = {
        .sample_rate_hz = ADSP_SAMPLER_RATE_HZ,
        .channels = output_channels,
        .packet_ms = ADSP_SAMPLER_BLOCK_MS,
        .buffer_ms = SYNTH_BUFFER_MS,
    };

    synth->output_channels = output_channels;
    synth_engine_set_output_channels(synth->engine, output_channels);
    qcom_adie_start_playback(synth->dsp->adie, &format);
}

void adsp_synth_start(AdspSynth *synth, uint32_t output_channels) {
    if (synth->is_running) {
        if (synth->output_channels != output_channels) {
            qcom_adie_stop_playback(synth->dsp->adie);
            synth_start_playback(synth, output_channels);
        }
        return;
    }
    if (!synth_bank_load(&synth->bank, synth->dsp, &synth->cells->bank))
        DEBUG_UNIMP(&synth->dsp->dbg, "the instrument bank is not readable\n");
    synth_engine_reset(synth->engine);
    synth_start_playback(synth, output_channels);
    synth->is_running = true;
    adsp_synth_resume(synth);
}

void adsp_synth_stop(AdspSynth *synth) {
    if (!synth->is_running)
        return;
    synth->is_running = false;
    timer_del(synth->timer);
    qcom_adie_stop_playback(synth->dsp->adie);
    synth_bank_unload(&synth->bank);
}

void adsp_synth_pause(AdspSynth *synth) {
    timer_del(synth->timer);
}

void adsp_synth_resume(AdspSynth *synth) {
    if (!synth->is_running || timer_pending(synth->timer))
        return;
    synth->next_block_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + SYNTH_BLOCK_NS;
    timer_mod_ns(synth->timer, synth->next_block_ns);
}
