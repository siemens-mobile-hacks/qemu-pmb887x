/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"

#include "sx1-pcm.h"

#define SX1_PCM_RATE_HZ 8000
#define SX1_PCM_BLOCK_MS 20
#define SX1_PCM_BLOCK_NS (SX1_PCM_BLOCK_MS * SCALE_MS)
#define SX1_PCM_VOICE_BUFFER_MS 60
/* After PcmClose the modem firmware plays four silent blocks before it stops the DSP and replies. */
#define SX1_PCM_CLOSING_BLOCKS 4

/* The mixing gains that the modem firmware gives to the DSP. */
#define SX1_PCM_GAIN_SHIFT 15
#define SX1_PCM_GAIN_UNITY (1 << SX1_PCM_GAIN_SHIFT)
#define SX1_PCM_RECORD_GAIN 0x6000

typedef struct Sx1PcmGains Sx1PcmGains;

/* The speaker gets the downlink and the played samples, the uplink the microphone and the played samples. */
struct Sx1PcmGains {
    int speaker_downlink;
    int speaker_played;
    int uplink_microphone;
    int uplink_played;
};

static const Sx1PcmGains *sx1_pcm_get_gains(const Sx1Pcm *s) {
    static const Sx1PcmGains call_gains = {
        .speaker_downlink = SX1_PCM_GAIN_UNITY,
        .uplink_microphone = SX1_PCM_GAIN_UNITY,
    };
    static const Sx1PcmGains play_gains[] = {
        [SX1_PCM_ROUTE_BOTH] = { 0x2000, 0x6000, 0x2000, 0x6000 },
        [SX1_PCM_ROUTE_DOWNLINK] = { 0x1000, 0x7000, SX1_PCM_GAIN_UNITY, 0 },
        [SX1_PCM_ROUTE_UPLINK] = { SX1_PCM_GAIN_UNITY, 0, 0x2000, 0x6000 },
    };

    return s->is_dsp_running && s->state != SX1_PCM_STATE_RECORD ? &play_gains[s->route] : &call_gains;
}

static void sx1_pcm_mix(int16_t *frames, const int16_t *first, int first_gain, const int16_t *second, int second_gain) {
    for (size_t i = 0; i < SX1_PCM_BLOCK_FRAMES; i++) {
        int32_t sum = ((first[i] * first_gain) + (second[i] * second_gain)) >> SX1_PCM_GAIN_SHIFT;
        frames[i] = MIN(MAX(sum, INT16_MIN), INT16_MAX);
    }
}

static void sx1_pcm_request_block(Sx1Pcm *s) {
    s->position = 0;
    qemu_irq_raise(s->sync);
}

static void sx1_pcm_update_microphone(Sx1Pcm *s) {
    bool is_on = s->is_call_on || (s->is_dsp_running && s->state == SX1_PCM_STATE_RECORD);

    if (s->is_microphone_on == is_on)
        return;
    s->is_microphone_on = is_on;
    if (is_on) {
        audio_input_start(s->microphone, SX1_PCM_RATE_HZ);
    } else {
        audio_input_stop(s->microphone);
    }
}

static void sx1_pcm_update_speaker(Sx1Pcm *s) {
    static const AudioLineFormat FORMAT = {
        .sample_rate_hz = SX1_PCM_RATE_HZ,
        .channels = 1,
        .packet_ms = SX1_PCM_BLOCK_MS,
        .buffer_ms = SX1_PCM_VOICE_BUFFER_MS,
    };
    bool is_on = s->is_call_on || (s->is_dsp_running && s->state != SX1_PCM_STATE_RECORD);

    if (s->is_speaker_on == is_on)
        return;
    s->is_speaker_on = is_on;
    if (is_on) {
        audio_line_start(s->voice, 0, &FORMAT);
    } else {
        audio_line_stop(s->voice, 0);
    }
}

/* The frames of the traffic channel set the pace of the DSP during a call and the block timer otherwise. */
static void sx1_pcm_update_dsp(Sx1Pcm *s) {
    sx1_pcm_update_microphone(s);
    sx1_pcm_update_speaker(s);
    if (!s->is_dsp_running || s->is_call_on) {
        timer_del(&s->block_timer);
    } else if (!timer_pending(&s->block_timer)) {
        s->block_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + SX1_PCM_BLOCK_NS;
        timer_mod_ns(&s->block_timer, s->block_ns);
    }
}

void sx1_pcm_reset(Sx1Pcm *s) {
    s->state = SX1_PCM_STATE_IDLE;
    s->is_dsp_running = false;
    sx1_pcm_update_dsp(s);
    qemu_irq_lower(s->sync);
}

/* A block that the application processor has not finished stays: the DSP drops its own samples or plays silence. */
static void sx1_pcm_exchange_block(Sx1Pcm *s, const int16_t *microphone, int16_t *played) {
    if (s->state == SX1_PCM_STATE_PLAY_CLOSING) {
        s->closing_blocks--;
        return;
    }
    if (s->position != SX1_PCM_BLOCK_FRAMES) {
        DEBUG_LOG(s->dbg, "PCM block is late: %u words\n", s->position);
        return;
    }
    if (s->state == SX1_PCM_STATE_RECORD) {
        sx1_pcm_mix(s->block, microphone, SX1_PCM_RECORD_GAIN, s->downlink, SX1_PCM_RECORD_GAIN);
    } else {
        memcpy(played, s->block, sizeof(s->block));
    }
    sx1_pcm_request_block(s);
}

/* The DSP works on 20 ms of speech at a time: it fills @uplink and the speaker from the other sides. */
void sx1_pcm_run_dsp(Sx1Pcm *s, int16_t uplink[SX1_PCM_BLOCK_FRAMES]) {
    int16_t microphone[SX1_PCM_BLOCK_FRAMES] = { 0 };
    int16_t played[SX1_PCM_BLOCK_FRAMES] = { 0 };
    int16_t speaker[SX1_PCM_BLOCK_FRAMES];

    if (s->state == SX1_PCM_STATE_PLAY_CLOSING && s->closing_blocks == 0) {
        sx1_pcm_reset(s);
        s->handle_closed(s->opaque);
    }
    if (s->is_microphone_on)
        audio_input_read(s->microphone, microphone, SX1_PCM_BLOCK_FRAMES);
    if (s->is_dsp_running)
        sx1_pcm_exchange_block(s, microphone, played);

    const Sx1PcmGains *gains = sx1_pcm_get_gains(s);
    sx1_pcm_mix(uplink, microphone, gains->uplink_microphone, played, gains->uplink_played);
    if (s->is_speaker_on) {
        sx1_pcm_mix(speaker, s->downlink, gains->speaker_downlink, played, gains->speaker_played);
        audio_line_write(s->voice, 0, speaker, SX1_PCM_BLOCK_FRAMES);
    }
}

static void sx1_pcm_handle_block(void *opaque) {
    Sx1Pcm *s = opaque;
    int16_t uplink[SX1_PCM_BLOCK_FRAMES];

    sx1_pcm_run_dsp(s, uplink);
    if (!s->is_dsp_running)
        return;
    s->block_ns += SX1_PCM_BLOCK_NS;
    timer_mod_ns(&s->block_timer, s->block_ns);
}

/* The DSP starts after the first block, so that a silent block comes first in a recording and playback is one ahead. */
static void sx1_pcm_finish_block(Sx1Pcm *s) {
    int16_t uplink[SX1_PCM_BLOCK_FRAMES];

    qemu_irq_lower(s->sync);
    if (s->is_dsp_running)
        return;
    s->is_dsp_running = true;
    sx1_pcm_update_dsp(s);
    if (s->state == SX1_PCM_STATE_PLAY && !s->is_call_on)
        sx1_pcm_run_dsp(s, uplink);
}

uint16_t sx1_pcm_transfer(Sx1Pcm *s, uint16_t value) {
    bool is_streaming = s->state == SX1_PCM_STATE_RECORD || s->state == SX1_PCM_STATE_PLAY;
    uint16_t reply = 0;

    if (!is_streaming || s->position == SX1_PCM_BLOCK_FRAMES)
        return 0;
    if (s->state == SX1_PCM_STATE_RECORD) {
        reply = s->block[s->position];
    } else {
        s->block[s->position] = value;
    }
    s->position++;
    if (s->position == SX1_PCM_BLOCK_FRAMES)
        sx1_pcm_finish_block(s);
    return reply;
}

static bool sx1_pcm_open(Sx1Pcm *s, enum Sx1PcmState state) {
    if (s->state != SX1_PCM_STATE_IDLE) {
        DEBUG_GUEST_ERROR(s->dbg, "The PCM stream is already open\n");
        return false;
    }
    s->state = state;
    memset(s->block, 0, sizeof(s->block));
    sx1_pcm_request_block(s);
    return true;
}

void sx1_pcm_record(Sx1Pcm *s) {
    sx1_pcm_open(s, SX1_PCM_STATE_RECORD);
}

/* The modem firmware takes an unknown route for the downlink. */
void sx1_pcm_play(Sx1Pcm *s, uint8_t route) {
    if (sx1_pcm_open(s, SX1_PCM_STATE_PLAY))
        s->route = route <= SX1_PCM_ROUTE_UPLINK ? route : SX1_PCM_ROUTE_DOWNLINK;
}

void sx1_pcm_close(Sx1Pcm *s) {
    if (s->state == SX1_PCM_STATE_PLAY_CLOSING)
        return;
    if (s->state == SX1_PCM_STATE_PLAY && s->is_dsp_running) {
        s->state = SX1_PCM_STATE_PLAY_CLOSING;
        s->closing_blocks = SX1_PCM_CLOSING_BLOCKS;
        qemu_irq_lower(s->sync);
        return;
    }
    sx1_pcm_reset(s);
    s->handle_closed(s->opaque);
}

void sx1_pcm_set_call(Sx1Pcm *s, bool is_on) {
    s->is_call_on = is_on;
    memset(s->downlink, 0, sizeof(s->downlink));
    sx1_pcm_update_dsp(s);
}

void sx1_pcm_write_downlink(Sx1Pcm *s, const int16_t samples[SX1_PCM_BLOCK_FRAMES]) {
    memcpy(s->downlink, samples, sizeof(s->downlink));
}

void sx1_pcm_init(
    Sx1Pcm *s,
    DeviceState *dev,
    const DebugChannel *dbg,
    void (*handle_closed)(void *opaque),
    void *opaque
) {
    s->dbg = dbg;
    s->handle_closed = handle_closed;
    s->opaque = opaque;
    timer_init_ns(&s->block_timer, QEMU_CLOCK_VIRTUAL, sx1_pcm_handle_block, s);
    ssi_target_port_init(&s->ssc, dev, "SSC", SSI_TARGET(dev));
    ssi_target_port_add_serial_pins(&s->ssc, "SSCCLK", "MTSR", "MRST");
    qdev_init_gpio_out_named(dev, &s->sync, "PCM_SYNC", 1);
    s->microphone = audio_input_bus_init(dev, "MIC1");
    audio_input_bus_add_pins(s->microphone, "MICP1", "MICN1");
    s->voice = audio_line_bus_init(dev, "EP2");
    audio_line_bus_add_pins(s->voice, "EPP2", "EPN2");
}

void sx1_pcm_finalize(Sx1Pcm *s) {
    timer_deinit(&s->block_timer);
}
