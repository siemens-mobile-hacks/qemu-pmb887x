/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "hw/audio/pcm-out.h"

#define PCM_OUT_PACKET_TIMEOUT_MS 20
#define PCM_OUT_MAX_RATE_HZ     48000
#define PCM_OUT_MAX_CHANNELS    2
#define PCM_OUT_FIFO_BYTES      (PCM_OUT_MAX_RATE_HZ * PCM_OUT_MAX_CHANNELS * \
                                 sizeof(int16_t))

static void pcm_out_drop_queue(PCMOut *out)
{
    fifo8_reset(&out->fifo);
    out->playing = false;
    out->next_frame = 0;
    out->starting = true;
    out->start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

static void pcm_out_fill_gap(PCMOut *out) {
    static const uint8_t silence[1024];
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t frame = muldiv64(now, out->rate_hz, NANOSECONDS_PER_SECOND);
    size_t stride = out->channels * sizeof(int16_t);

    if (fifo8_is_empty(&out->fifo)) {
        out->starting = true;
        out->start_ns = now;
        out->next_frame = frame;
        return;
    }
    while (out->next_frame < frame) {
        size_t space = MIN(fifo8_num_free(&out->fifo), sizeof(silence));
        size_t count = MIN(frame - out->next_frame, space / stride);
        if (!count)
            break;
        fifo8_push_all(&out->fifo, silence, count * stride);
        out->next_frame += count;
    }
}

static void pcm_out_play(void *opaque, int free_bytes)
{
    PCMOut *out = opaque;

    assert(bql_locked());
    if (out->active && !out->burst && fifo8_is_empty(&out->fifo)) {
        uint64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        uint64_t frame = muldiv64(now, out->rate_hz, NANOSECONDS_PER_SECOND);
        uint32_t timeout_ms = MAX(out->packet_ms, PCM_OUT_PACKET_TIMEOUT_MS);
        uint64_t timeout = muldiv64(timeout_ms, out->rate_hz, 1000);
        if (frame <= out->next_frame + timeout)
            return;
        out->starting = true;
        out->playing = false;
        audio_be_set_active_out(out->be, out->voice, false);
        return;
    }
    if (out->active && !out->playing)
        return;

    out->starting = false;
    while (free_bytes > 0 && !fifo8_is_empty(&out->fifo)) {
        uint32_t max = MIN(fifo8_num_used(&out->fifo), (uint32_t) free_bytes);
        uint32_t size;
        const uint8_t *data = fifo8_peek_bufptr(&out->fifo, max, &size);
        size_t written = audio_be_write(out->be, out->voice, (void *) data, size);
        if (!written)
            return;
        fifo8_drop(&out->fifo, written);
        free_bytes -= written;
    }

    if (!fifo8_is_empty(&out->fifo))
        return;
    if (out->active && (!out->prefill_bytes || !free_bytes))
        return;

    out->playing = false;
    if (!out->active)
        audio_be_set_active_out(out->be, out->voice, false);
}

void pcm_out_init(PCMOut *out, AudioBackend *be, const char *name,
                  uint32_t prefill_ms, const DebugChannel *dbg)
{
    *out = (PCMOut) {
        .be = be,
        .name = name,
        .dbg = dbg,
        .prefill_ms = prefill_ms,
    };
    if (!audio_be_check(&out->be, NULL)) {
        DEBUG_LOG(dbg, "no audio backend, %s is silent\n", name);
        return;
    }
    fifo8_create(&out->fifo, PCM_OUT_FIFO_BYTES);
    out->has_fifo = true;
}

void pcm_out_cleanup(PCMOut *out)
{
    if (out->voice) {
        audio_be_set_active_out(out->be, out->voice, false);
        audio_be_close_out(out->be, out->voice);
        out->voice = NULL;
    }
    if (out->has_fifo) {
        fifo8_destroy(&out->fifo);
        out->has_fifo = false;
    }
}

static void pcm_out_start_stream(PCMOut *out) {
    pcm_out_fill_gap(out);
    if (!out->starting || out->burst || !out->packet_ms)
        return;

    audio_be_set_active_out(out->be, out->voice, true);
    audio_voice_set_start(out->voice, out->start_ns, MAX(out->prefill_ms, out->packet_ms), out->buffer_ms);
}

void pcm_out_set_format(PCMOut *out, const AudioLineFormat *format) {
    uint32_t rate_hz = format->sample_rate_hz;
    uint32_t channels = format->channels;
    bool burst = format->burst;
    struct audsettings settings = {
        .freq = rate_hz,
        .nchannels = channels,
        .fmt = AUDIO_FORMAT_S16,
        .big_endian = HOST_BIG_ENDIAN,
    };

    assert(bql_locked());
    if (!out->has_fifo) {
        return;
    }
    out->packet_ms = format->packet_ms;
    out->buffer_ms = format->buffer_ms;
    if (out->voice && out->rate_hz == rate_hz && out->channels == channels && out->burst == burst) {
        return;
    }

    DEBUG_LOG(out->dbg, "%s: %u Hz x%u -> %u Hz x%u\n", out->name,
              out->rate_hz, out->channels, rate_hz, channels);
    pcm_out_drop_queue(out);
    out->rate_hz = rate_hz;
    out->channels = channels;
    out->burst = burst;
    out->voice = audio_be_open_out(out->be, out->voice, out->name, out,
                                   pcm_out_play, &settings);
    if (!out->voice) {
        DEBUG_LOG(out->dbg, "cannot open audio voice %s\n", out->name);
        return;
    }
    audio_voice_set_timing(out->voice, burst ? AUDIO_TIMING_BURST : AUDIO_TIMING_PCM);
    audio_be_set_active_out(out->be, out->voice, false);
    if (out->active)
        pcm_out_start_stream(out);
}

void pcm_out_set_active(PCMOut *out, bool active)
{
    assert(bql_locked());
    if (active == out->active) {
        return;
    }
    out->active = active;
    if (!out->voice)
        return;
    if (!active) {
        if (fifo8_is_empty(&out->fifo)) {
            audio_be_set_active_out(out->be, out->voice, false);
        } else if (out->burst && out->playing) {
            audio_voice_drain_burst(out->voice);
        }
        return;
    }
    pcm_out_start_stream(out);
}

void pcm_out_stop(PCMOut *out)
{
    assert(bql_locked());
    if (out->voice) {
        audio_be_set_active_out(out->be, out->voice, false);
    }
    if (out->has_fifo) {
        pcm_out_drop_queue(out);
    }
    out->active = false;
    out->rate_hz = 0;
    out->channels = 0;
}

static void pcm_out_update_stats(PCMOut *out, const int16_t *samples,
                                 size_t count)
{
    for (size_t i = 0; i < count; i++) {
        int16_t sample = samples[i];

        out->stats_samples++;
        if (sample == 0) {
            continue;
        }
        if (out->stats_nonzero++ == 0) {
            out->stats_min = sample;
            out->stats_max = sample;
        }
        out->stats_min = MIN(out->stats_min, sample);
        out->stats_max = MAX(out->stats_max, sample);
    }

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (now < out->stats_deadline_ns) {
        return;
    }
    if (out->stats_deadline_ns != 0 && out->stats_samples != 0) {
        DEBUG_LOG(out->dbg, "%s: samples=%" PRIu64 " nonzero=%" PRIu64
                  " min=%d max=%d\n", out->name, out->stats_samples,
                  out->stats_nonzero, out->stats_min, out->stats_max);
    }
    out->stats_deadline_ns = now + NANOSECONDS_PER_SECOND;
    out->stats_samples = 0;
    out->stats_nonzero = 0;
}

void pcm_out_write(PCMOut *out, const int16_t *frames, size_t frame_count)
{
    size_t count = frame_count * out->channels;
    size_t size = count * sizeof(int16_t);

    assert(bql_locked());
    if (!out->active || !out->voice || !frame_count)
        return;
    if (unlikely(debug_channel_is_enabled(out->dbg, DEBUG_CH_LOG))) {
        pcm_out_update_stats(out, frames, count);
    }
    if (fifo8_num_free(&out->fifo) < size) {
        return;
    }
    if (out->starting) {
        int64_t start_ns = out->start_ns;
        uint32_t prefill_ms = out->burst ? 0 : MAX(out->prefill_ms, out->packet_ms);
        out->starting = false;
        if (!out->burst) {
            int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
            uint32_t timeout_ms = MAX(out->packet_ms, PCM_OUT_PACKET_TIMEOUT_MS);
            if (now - start_ns > (int64_t) timeout_ms * SCALE_MS) {
                size_t queued = fifo8_num_used(&out->fifo) / (out->channels * sizeof(int16_t));
                int64_t duration = muldiv64(queued + frame_count, NANOSECONDS_PER_SECOND, out->rate_hz);
                start_ns = MAX(start_ns, now - duration);
                out->next_frame = muldiv64(start_ns, out->rate_hz, NANOSECONDS_PER_SECOND) + queued;
                out->starting = true;
            }
        }
        audio_be_set_active_out(out->be, out->voice, true);
        /* A burst has no prefill, so its buffer also covers the period in which the mixer hands frames over. */
        uint32_t buffer_ms = out->buffer_ms + (out->burst ? out->prefill_ms : 0);
        bool mixed = audio_voice_set_start(out->voice, start_ns, prefill_ms, buffer_ms);
        out->prefill_bytes = mixed ? 0 : out->channels * sizeof(int16_t) * out->rate_hz * prefill_ms / 1000;
    }
    fifo8_push_all(&out->fifo, (const uint8_t *) frames, size);
    out->next_frame += frame_count;
    if (!out->playing && fifo8_num_used(&out->fifo) >= out->prefill_bytes)
        out->playing = true;
    if (out->burst && out->playing)
        audio_voice_push(out->voice);
}
