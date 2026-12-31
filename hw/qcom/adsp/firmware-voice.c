/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/qcom/adie.h"
#include "qemu/timer.h"

#include "firmware-voice.h"
#include "tone.h"

#define VOICE_SAMPLE_RATE_HZ 8000
#define VOICE_FRAME_MS 20
#define VOICE_FRAME_NS (VOICE_FRAME_MS * SCALE_MS)
#define VOICE_FRAME_SAMPLES (VOICE_SAMPLE_RATE_HZ * VOICE_FRAME_MS / 1000)
#define VOICE_BUFFER_MS 60
/* The tone command gives the duration in units of 5 ms. */
#define VOICE_TONE_UNIT_SAMPLES (VOICE_SAMPLE_RATE_HZ * 5 / 1000)

struct AdspVoice {
    QcomAdsp *dsp;
    QEMUTimer *frame_timer;
    int64_t next_frame_ns;
    bool is_running;
    AdspTone tone;
    uint16_t tone_rx_volume;
};

static void voice_handle_frame_timer(void *opaque) {
    AdspVoice *voice = opaque;
    int16_t samples[VOICE_FRAME_SAMPLES];

    voice->next_frame_ns += VOICE_FRAME_NS;
    timer_mod_ns(voice->frame_timer, voice->next_frame_ns);

    adsp_tone_generate(&voice->tone, samples, ARRAY_SIZE(samples));
    adsp_scale(samples, ARRAY_SIZE(samples), voice->tone_rx_volume);
    qcom_adie_write_playback(voice->dsp->adie, samples, ARRAY_SIZE(samples));
}

AdspVoice *adsp_voice_new(QcomAdsp *dsp) {
    AdspVoice *voice = g_new0(AdspVoice, 1);

    voice->dsp = dsp;
    voice->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_frame_timer, voice);
    return voice;
}

void adsp_voice_free(AdspVoice *voice) {
    timer_free(voice->frame_timer);
    g_free(voice);
}

void adsp_voice_start(AdspVoice *voice) {
    AudioLineFormat format = {
        .sample_rate_hz = VOICE_SAMPLE_RATE_HZ,
        .channels = 1,
        .packet_ms = VOICE_FRAME_MS,
        .buffer_ms = VOICE_BUFFER_MS,
    };

    qcom_adie_start_playback(voice->dsp->adie, &format);
    voice->is_running = true;
    adsp_voice_resume(voice);
}

void adsp_voice_stop(AdspVoice *voice) {
    if (!voice->is_running)
        return;
    voice->is_running = false;
    timer_del(voice->frame_timer);
    adsp_tone_stop(&voice->tone);
    qcom_adie_stop_playback(voice->dsp->adie);
}

bool adsp_voice_is_running(AdspVoice *voice) {
    return voice->is_running;
}

void adsp_voice_play_tone(AdspVoice *voice, const uint16_t *params) {
    voice->tone_rx_volume = params[4];
    adsp_tone_start(&voice->tone, params, params[2] * VOICE_TONE_UNIT_SAMPLES);
}

void adsp_voice_pause(AdspVoice *voice) {
    timer_del(voice->frame_timer);
}

void adsp_voice_resume(AdspVoice *voice) {
    if (!voice->is_running || timer_pending(voice->frame_timer))
        return;
    voice->next_frame_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + VOICE_FRAME_NS;
    timer_mod_ns(voice->frame_timer, voice->next_frame_ns);
}
