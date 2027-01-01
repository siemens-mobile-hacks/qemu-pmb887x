/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/qcom/adie.h"
#include "qemu/timer.h"

#include "firmware-voice.h"
#include "tone.h"
#include "vocoder.h"

#define VOICE_FRAME_MS 20
#define VOICE_FRAME_NS (VOICE_FRAME_MS * SCALE_MS)
#define VOICE_SAMPLE_NS (NANOSECONDS_PER_SECOND / ADSP_VOCODER_SAMPLE_RATE_HZ)
#define VOICE_BUFFER_MS 60
/* The tone command gives the duration in units of 5 ms. */
#define VOICE_TONE_UNIT_SAMPLES (ADSP_VOCODER_SAMPLE_RATE_HZ * 5 / 1000)

/* The number of the vocoder in the parameter of the command that starts it. */
#define VOICE_FORMAT_VOCODER 0xF
#define VOICE_AMR_MODE 0x7

/* The cells of the shared memory. The DSP sets the flags, the ARM clears them. */
#define VOICE_TX_FULL 0x8B6
#define VOICE_TX_MODE 0x8B8
#define VOICE_TX_DATA 0x20025C
#define VOICE_TX_VOLUME 0x8D4
#define VOICE_TX_AMR_MODE 0x954
#define VOICE_RX_EMPTY 0x8BA
#define VOICE_RX_MODE 0x8BC
#define VOICE_RX_DATA 0x20027E
#define VOICE_RX_VOLUME 0x8D6
/* 0: the DSP makes the frame reference (VFR) itself, 1: it takes the one of the modem. */
#define VOICE_VFR_IS_EXTERNAL 0x200064

/* What the DSP does in a frame, in the order of the times in the timing command. */
enum VoiceEvent {
    VOICE_EVENT_REQUEST_RX,
    VOICE_EVENT_ENCODE,
    VOICE_EVENT_DECODE,
    VOICE_EVENT_COUNT,
};

enum VoicePcmPort {
    VOICE_PCM_RX_OUT,
    VOICE_PCM_RX_IN,
    VOICE_PCM_TX_OUT,
    VOICE_PCM_TX_IN,
    VOICE_PCM_PORT_COUNT,
};

typedef struct VoicePcmCells VoicePcmCells;

/*
 * A port gives the ARM the samples of a speech path (OUT) or takes new ones from it (IN). The DSP sets @ready, the ARM
 * clears it when it has moved the samples.
 */
struct VoicePcmCells {
    uint32_t enable;
    uint32_t ready;
    uint32_t data;
};

struct AdspVoice {
    QcomAdsp *dsp;
    QEMUTimer *frame_timer;
    QEMUTimer *vfr_timer;
    QEMUTimer *event_timers[VOICE_EVENT_COUNT];
    uint16_t event_samples[VOICE_EVENT_COUNT];
    int64_t next_frame_ns;
    int64_t vfr_ns;
    bool is_running;
    AdspVocoder vocoder;
    bool is_rx_requested;
    AdspTone tone;
    int16_t tone_samples[ADSP_VOCODER_FRAME_SAMPLES];
    uint16_t tone_tx_volume;
    uint16_t tone_rx_volume;
};

static const VoicePcmCells VOICE_PCM_CELLS[VOICE_PCM_PORT_COUNT] = {
    [VOICE_PCM_RX_OUT] = { 0x24B2, 0x24C4, 0x20242C },
    [VOICE_PCM_RX_IN] = { 0x24B4, 0x24C6, 0x236C },
    [VOICE_PCM_TX_OUT] = { 0x24B8, 0x24AE, 0x20EC },
    [VOICE_PCM_TX_IN] = { 0x24BA, 0x24B0, 0x222C },
};

static void voice_receive_frame(AdspVoice *voice, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    QcomAdsp *dsp = voice->dsp;
    bool has_frame = voice->is_rx_requested && !adsp_read16(dsp, VOICE_RX_EMPTY);
    AdspVocoderFrame frame;

    voice->is_rx_requested = false;
    if (!has_frame) {
        voice->vocoder.codec->decode_lost(&voice->vocoder, samples);
        return;
    }
    frame.mode = adsp_read16(dsp, VOICE_RX_MODE);
    for (size_t i = 0; i < ARRAY_SIZE(frame.words); i++)
        frame.words[i] = adsp_read16(dsp, VOICE_RX_DATA + i * 2);
    voice->vocoder.codec->decode(&voice->vocoder, &frame, samples);
}

static void voice_send_frame(AdspVoice *voice, const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    QcomAdsp *dsp = voice->dsp;
    uint8_t amr_mode = adsp_read16(dsp, VOICE_TX_AMR_MODE) & VOICE_AMR_MODE;
    AdspVocoderFrame frame = { 0 };

    voice->vocoder.codec->encode(&voice->vocoder, amr_mode, samples, &frame);
    adsp_write16(dsp, VOICE_TX_MODE, frame.mode);
    for (size_t i = 0; i < ARRAY_SIZE(frame.words); i++)
        adsp_write16(dsp, VOICE_TX_DATA + i * 2, frame.words[i]);
    adsp_write16(dsp, VOICE_TX_FULL, 1);
}

static bool voice_is_pcm_enabled(AdspVoice *voice, enum VoicePcmPort port) {
    return adsp_read16(voice->dsp, VOICE_PCM_CELLS[port].enable) != 0;
}

static void voice_write_pcm(
    AdspVoice *voice,
    enum VoicePcmPort port,
    const int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]
) {
    const VoicePcmCells *cells = &VOICE_PCM_CELLS[port];

    if (!voice_is_pcm_enabled(voice, port))
        return;
    for (size_t i = 0; i < ADSP_VOCODER_FRAME_SAMPLES; i++)
        adsp_write16(voice->dsp, cells->data + i * 2, samples[i]);
    adsp_write16(voice->dsp, cells->ready, 1);
}

/* Keeps @samples when the ARM has given no new ones. */
static void voice_read_pcm(AdspVoice *voice, enum VoicePcmPort port, int16_t samples[ADSP_VOCODER_FRAME_SAMPLES]) {
    const VoicePcmCells *cells = &VOICE_PCM_CELLS[port];

    if (!voice_is_pcm_enabled(voice, port))
        return;
    if (!adsp_read16(voice->dsp, cells->ready)) {
        for (size_t i = 0; i < ADSP_VOCODER_FRAME_SAMPLES; i++)
            samples[i] = adsp_read16(voice->dsp, cells->data + i * 2);
    }
    adsp_write16(voice->dsp, cells->ready, 1);
}

static void voice_handle_request_timer(void *opaque) {
    AdspVoice *voice = opaque;

    if (!voice->vocoder.codec)
        return;
    voice->is_rx_requested = true;
    adsp_write16(voice->dsp, VOICE_RX_EMPTY, 1);
    qemu_irq_pulse(voice->dsp->irqs[ADSP_IRQ_INT0]);
}

static void voice_handle_encode_timer(void *opaque) {
    AdspVoice *voice = opaque;
    QcomAdsp *dsp = voice->dsp;
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES];

    qcom_adie_read_capture(dsp->adie, samples, ARRAY_SIZE(samples));
    adsp_scale(samples, ARRAY_SIZE(samples), adsp_read16(dsp, VOICE_TX_VOLUME));
    voice_write_pcm(voice, VOICE_PCM_TX_OUT, samples);
    voice_read_pcm(voice, VOICE_PCM_TX_IN, samples);
    adsp_mix(samples, voice->tone_samples, ARRAY_SIZE(samples), voice->tone_tx_volume);
    if (voice->vocoder.codec)
        voice_send_frame(voice, samples);

    if (voice->vocoder.codec || voice_is_pcm_enabled(voice, VOICE_PCM_TX_OUT) ||
        voice_is_pcm_enabled(voice, VOICE_PCM_TX_IN)) {
        qemu_irq_pulse(dsp->irqs[ADSP_IRQ_INT0]);
    }
}

static void voice_handle_decode_timer(void *opaque) {
    AdspVoice *voice = opaque;
    QcomAdsp *dsp = voice->dsp;
    int16_t samples[ADSP_VOCODER_FRAME_SAMPLES] = { 0 };

    if (voice->vocoder.codec)
        voice_receive_frame(voice, samples);
    voice_write_pcm(voice, VOICE_PCM_RX_OUT, samples);
    voice_read_pcm(voice, VOICE_PCM_RX_IN, samples);
    adsp_scale(samples, ARRAY_SIZE(samples), adsp_read16(dsp, VOICE_RX_VOLUME));
    adsp_tone_generate(&voice->tone, voice->tone_samples, ARRAY_SIZE(voice->tone_samples));
    adsp_mix(samples, voice->tone_samples, ARRAY_SIZE(samples), voice->tone_rx_volume);
    qcom_adie_write_playback(dsp->adie, samples, ARRAY_SIZE(samples));

    if (voice_is_pcm_enabled(voice, VOICE_PCM_RX_OUT) || voice_is_pcm_enabled(voice, VOICE_PCM_RX_IN))
        qemu_irq_pulse(dsp->irqs[ADSP_IRQ_INT0]);
}

static void voice_start_frame(AdspVoice *voice, int64_t start_ns) {
    for (size_t i = 0; i < ARRAY_SIZE(voice->event_timers); i++)
        timer_mod_ns(voice->event_timers[i], start_ns + voice->event_samples[i] * VOICE_SAMPLE_NS);
}

/* The ARM may change the source of the frame reference while the vocoder runs. */
static bool voice_is_vfr_external(AdspVoice *voice) {
    return voice->vocoder.codec && adsp_read16(voice->dsp, VOICE_VFR_IS_EXTERNAL);
}

static void voice_handle_frame_timer(void *opaque) {
    AdspVoice *voice = opaque;

    if (!voice_is_vfr_external(voice))
        voice_start_frame(voice, voice->next_frame_ns);
    voice->next_frame_ns += VOICE_FRAME_NS;
    timer_mod_ns(voice->frame_timer, voice->next_frame_ns);
}

static void voice_handle_vfr_timer(void *opaque) {
    AdspVoice *voice = opaque;

    if (voice_is_vfr_external(voice))
        voice_start_frame(voice, voice->vfr_ns);
}

AdspVoice *adsp_voice_new(QcomAdsp *dsp) {
    AdspVoice *voice = g_new0(AdspVoice, 1);

    voice->dsp = dsp;
    voice->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_frame_timer, voice);
    voice->vfr_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_vfr_timer, voice);
    voice->event_timers[VOICE_EVENT_REQUEST_RX] =
        timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_request_timer, voice);
    voice->event_timers[VOICE_EVENT_ENCODE] = timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_encode_timer, voice);
    voice->event_timers[VOICE_EVENT_DECODE] = timer_new_ns(QEMU_CLOCK_VIRTUAL, voice_handle_decode_timer, voice);
    return voice;
}

void adsp_voice_free(AdspVoice *voice) {
    timer_free(voice->frame_timer);
    timer_free(voice->vfr_timer);
    for (size_t i = 0; i < ARRAY_SIZE(voice->event_timers); i++)
        timer_free(voice->event_timers[i]);
    adsp_vocoder_stop(&voice->vocoder);
    g_free(voice);
}

void adsp_voice_start(AdspVoice *voice) {
    AudioLineFormat format = {
        .sample_rate_hz = ADSP_VOCODER_SAMPLE_RATE_HZ,
        .channels = 1,
        .packet_ms = VOICE_FRAME_MS,
        .buffer_ms = VOICE_BUFFER_MS,
    };

    qcom_adie_start_playback(voice->dsp->adie, &format);
    qcom_adie_start_capture(voice->dsp->adie, ADSP_VOCODER_SAMPLE_RATE_HZ);
    voice->is_running = true;
    adsp_voice_resume(voice);
}

void adsp_voice_stop(AdspVoice *voice) {
    adsp_vocoder_stop(&voice->vocoder);
    memset(voice->event_samples, 0, sizeof(voice->event_samples));
    adsp_tone_stop(&voice->tone);
    memset(voice->tone_samples, 0, sizeof(voice->tone_samples));
    if (!voice->is_running)
        return;
    voice->is_running = false;
    adsp_voice_pause(voice);
    qcom_adie_stop_playback(voice->dsp->adie);
    qcom_adie_stop_capture(voice->dsp->adie);
}

bool adsp_voice_is_running(AdspVoice *voice) {
    return voice->is_running;
}

void adsp_voice_set_timing(AdspVoice *voice, const uint16_t *params) {
    for (size_t i = 0; i < ARRAY_SIZE(voice->event_samples); i++)
        voice->event_samples[i] = params[i];
}

void adsp_voice_start_vocoder(AdspVoice *voice, const uint16_t *params) {
    enum AdspVocoderType type = params[0] & VOICE_FORMAT_VOCODER;

    voice->is_rx_requested = false;
    if (!adsp_vocoder_start(&voice->vocoder, type))
        DEBUG_UNIMP(&voice->dsp->dbg, "vocoder %d\n", type);
}

void adsp_voice_stop_vocoder(AdspVoice *voice) {
    if (!voice->vocoder.codec)
        return;
    adsp_vocoder_stop(&voice->vocoder);
    adsp_write16(voice->dsp, VOICE_TX_FULL, 0);
    adsp_write16(voice->dsp, VOICE_RX_EMPTY, 0);
}

/* The timer puts a late pulse after the events of the last frame that have not run yet. */
void adsp_voice_handle_vfr(AdspVoice *voice, int64_t vfr_ns) {
    if (!voice->is_running)
        return;
    voice->vfr_ns = vfr_ns;
    timer_mod_ns(voice->vfr_timer, vfr_ns);
}

void adsp_voice_play_tone(AdspVoice *voice, const uint16_t *params) {
    voice->tone_tx_volume = params[3];
    voice->tone_rx_volume = params[4];
    adsp_tone_start(&voice->tone, params, params[2] * VOICE_TONE_UNIT_SAMPLES);
}

void adsp_voice_pause(AdspVoice *voice) {
    timer_del(voice->frame_timer);
    timer_del(voice->vfr_timer);
    for (size_t i = 0; i < ARRAY_SIZE(voice->event_timers); i++)
        timer_del(voice->event_timers[i]);
}

void adsp_voice_resume(AdspVoice *voice) {
    if (!voice->is_running || timer_pending(voice->frame_timer))
        return;
    voice->next_frame_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + VOICE_FRAME_NS;
    timer_mod_ns(voice->frame_timer, voice->next_frame_ns);
}
