/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/qcom/adie.h"
#include "qemu/timer.h"

#include "firmware-player.h"
#include "firmware.h"
#include "tone.h"

#define PLAYER_FLAG_SET 0xFFFF
#define PLAYER_UNITY_VOLUME 0x2000
#define PLAYER_DEFAULT_RATE_INDEX 11
/* AAC LC in ISO/IEC 14496-3. */
#define PLAYER_DEFAULT_OBJECT_TYPE 2
/* The period of the player until it knows the one of the frames. */
#define PLAYER_IDLE_FRAME_NS (10 * SCALE_MS)
#define PLAYER_PACKET_MS 20
/* More than the longest frame: 2048 samples at 16 kHz. */
#define PLAYER_BUFFER_MS 200
#define PLAYER_MAX_FRAME_SAMPLES 2048

struct AdspPlayer {
    QcomAdsp *dsp;
    QEMUTimer *timer;
    const AdspPlayerCells *cells;
    uint32_t state_cell;
    AdspStreamDecoder *decoder;
    bool is_running;
    bool is_reset_pending;
    uint32_t read_byte;
    uint32_t output_channels;
    uint32_t output_hz;
    uint32_t frame_samples;
    uint32_t period_samples;
    bool is_time_due;
    bool is_pause_reported;
    int64_t next_frame_ns;
};

static uint16_t player_read_cell(AdspPlayer *player, uint32_t cell) {
    return cell ? adsp_read16(player->dsp, cell) : 0;
}

/* The DSP does not repeat the interrupt for a flag that the ARM has not cleared yet. */
static void player_raise_flag(AdspPlayer *player, uint32_t flag_cell) {
    if ((int16_t) adsp_read16(player->dsp, flag_cell) < 0)
        return;
    adsp_write16(player->dsp, flag_cell, PLAYER_FLAG_SET);
    qemu_irq_pulse(player->dsp->irqs[ADSP_IRQ_INT0]);
}

static uint32_t player_get_buffer_position(AdspPlayer *player) {
    return (player->cells->buffer_addr & 0xFFFFF) / sizeof(uint16_t);
}

static uint32_t player_get_write_word(AdspPlayer *player) {
    uint16_t position = adsp_read16(player->dsp, player->cells->write_position_cell);

    return (uint16_t) (position - player_get_buffer_position(player)) % player->cells->buffer_words;
}

static uint32_t player_get_used_words(AdspPlayer *player) {
    uint32_t size = player->cells->buffer_words;

    return (player_get_write_word(player) + size - player->read_byte / 2) % size;
}

static void player_request_data(AdspPlayer *player) {
    const AdspPlayerCells *cells = player->cells;
    uint32_t free_words = cells->buffer_words - player_get_used_words(player);

    if ((int16_t) adsp_read16(player->dsp, cells->request_flag_cell) < 0)
        return;
    if (free_words <= adsp_read16(player->dsp, cells->request_threshold_cell))
        return;
    adsp_write16(player->dsp, cells->request_words_cell, free_words - 2);
    player_raise_flag(player, cells->request_flag_cell);
}

/* The first byte of the stream is the upper one of a word. */
static size_t player_copy_input(AdspPlayer *player, uint8_t *data) {
    uint32_t size = player_get_used_words(player) * 2;
    uint32_t skipped_bytes = player->read_byte % 2;

    if (!size)
        return 0;
    for (uint32_t i = skipped_bytes; i < size; i++) {
        uint32_t offset = (player->read_byte + i - skipped_bytes) % (player->cells->buffer_words * 2);
        uint16_t word = adsp_read16(player->dsp, player->cells->buffer_addr + (offset & ~1));

        data[i - skipped_bytes] = (offset & 1) ? word & 0xFF : word >> 8;
    }
    return size - skipped_bytes;
}

static void player_read_aac_config(AdspPlayer *player, AdspAacConfig *config) {
    const AdspPlayerCells *cells = player->cells;

    *config = (AdspAacConfig) {
        .object_type = PLAYER_DEFAULT_OBJECT_TYPE,
        .channels = ADSP_MAX_CHANNELS,
        .format = player_read_cell(player, cells->aac_format_cell),
        .rate_index = player_read_cell(player, cells->aac_rate_index_cell),
        .has_resilient_sections = player_read_cell(player, cells->aac_resilient_sections_cell),
        .has_resilient_scalefactors = player_read_cell(player, cells->aac_resilient_scalefactors_cell),
        .has_resilient_spectrum = player_read_cell(player, cells->aac_resilient_spectrum_cell),
        .has_upsampling = cells->has_aac_upsampling,
    };
    if (cells->aac_object_type_cell) {
        config->object_type = adsp_read16(player->dsp, cells->aac_object_type_cell);
        config->channels = adsp_read16(player->dsp, cells->aac_channels_cell);
    }
}

static void player_add_errors(AdspPlayer *player, uint16_t errors) {
    uint32_t cell = player->cells->error_cell;

    if (errors)
        adsp_write16(player->dsp, cell, adsp_read16(player->dsp, cell) | errors);
}

static bool player_decode_frame(AdspPlayer *player, AdspStreamFrame *frame) {
    uint32_t buffer_bytes = player->cells->buffer_words * 2;
    g_autofree uint8_t *data = g_malloc(buffer_bytes);
    size_t size = player_copy_input(player, data);
    size_t position = 0;
    enum AdspStreamStatus status;
    AdspAacConfig config;

    player_read_aac_config(player, &config);
    do {
        *frame = (AdspStreamFrame) { };
        status = player->decoder->ops->decode(player->decoder, &config, data + position, size - position, frame);
        player_add_errors(player, frame->errors);
        position += frame->consumed_bytes;
    } while (status == ADSP_STREAM_SKIPPED);

    player->read_byte = (player->read_byte + position) % buffer_bytes;
    return status == ADSP_STREAM_FRAME;
}

static void player_clear_time(AdspPlayer *player) {
    const AdspPlayerCells *cells = player->cells;

    player->period_samples = 0;
    if (!cells->time_flag_cell)
        return;
    adsp_write16(player->dsp, cells->time_samples_cell, 0);
    adsp_write16(player->dsp, cells->time_samples_cell + 2, 0);
    adsp_write16(player->dsp, cells->time_samples_high_cell, 0);
}

static void player_count_samples(AdspPlayer *player, uint32_t samples) {
    const AdspPlayerCells *cells = player->cells;
    uint32_t period = cells->time_flag_cell ? adsp_read32(player->dsp, cells->time_period_cell) : 0;
    uint64_t total;

    if (!period) {
        player_clear_time(player);
        return;
    }

    total = adsp_read32(player->dsp, cells->time_samples_cell);
    total |= (uint64_t) adsp_read16(player->dsp, cells->time_samples_high_cell) << 32;
    total += samples;
    adsp_write16(player->dsp, cells->time_samples_cell, total);
    adsp_write16(player->dsp, cells->time_samples_cell + 2, total >> 16);
    adsp_write16(player->dsp, cells->time_samples_high_cell, total >> 32);

    player->period_samples += samples;
    if (player->period_samples >= period || player->is_time_due)
        player_raise_flag(player, cells->time_flag_cell);
    player->period_samples %= period;
    player->is_time_due = false;
    player->is_pause_reported = false;
}

/* The ARM learns the time at which the stream stopped. */
static void player_report_pause(AdspPlayer *player) {
    const AdspPlayerCells *cells = player->cells;

    if (player->is_pause_reported || !cells->time_flag_cell || !adsp_read32(player->dsp, cells->time_period_cell))
        return;
    player_raise_flag(player, cells->time_flag_cell);
    player->is_pause_reported = true;
}

static void player_start_output(AdspPlayer *player, uint32_t sample_rate_hz) {
    AudioLineFormat format = {
        .sample_rate_hz = sample_rate_hz,
        .channels = player->output_channels,
        .packet_ms = PLAYER_PACKET_MS,
        .buffer_ms = PLAYER_BUFFER_MS,
    };

    player->output_hz = sample_rate_hz;
    qcom_adie_start_playback(player->dsp->adie, &format);
}

static void player_stop_output(AdspPlayer *player) {
    if (player->output_hz)
        qcom_adie_stop_playback(player->dsp->adie);
    player->output_hz = 0;
}

static void player_write_silence(AdspPlayer *player) {
    static const int16_t SILENCE[PLAYER_MAX_FRAME_SAMPLES * ADSP_MAX_CHANNELS];

    if (player->output_hz)
        qcom_adie_write_playback(player->dsp->adie, SILENCE, player->frame_samples);
}

/* A mono output gets the mean of the channels. */
static void player_write_frame(AdspPlayer *player, const AdspStreamFrame *frame) {
    const AdspPlayerCells *cells = player->cells;
    uint32_t channels = player->output_channels;
    int16_t samples[PLAYER_MAX_FRAME_SAMPLES * ADSP_MAX_CHANNELS];
    float gains[ADSP_MAX_CHANNELS];
    float volume = adsp_read16(player->dsp, cells->stream_volume_cell) / (float) PLAYER_UNITY_VOLUME;

    if (cells->output_volume_cell)
        volume *= adsp_read16(player->dsp, cells->output_volume_cell) / (float) PLAYER_UNITY_VOLUME;
    adsp_get_pan_gains((int16_t) adsp_read16(player->dsp, cells->output_pan_cell), 1.0f, channels, gains);

    for (size_t i = 0; i < frame->sample_count; i++) {
        float left = frame->samples[i * frame->channels];
        float right = frame->samples[i * frame->channels + frame->channels - 1];
        float inputs[ADSP_MAX_CHANNELS] = { left, right };

        if (channels == 1)
            inputs[0] = (left + right) / 2;
        for (uint32_t j = 0; j < channels; j++)
            samples[i * channels + j] = CLAMP(inputs[j] * volume * gains[j], INT16_MIN, INT16_MAX);
    }

    if (player->output_hz != frame->sample_rate_hz) {
        player_stop_output(player);
        player_start_output(player, frame->sample_rate_hz);
    }
    qcom_adie_write_playback(player->dsp->adie, samples, frame->sample_count);
}

static void player_play_frame(AdspPlayer *player, const AdspStreamFrame *frame) {
    g_assert(frame->sample_count <= PLAYER_MAX_FRAME_SAMPLES);
    player->frame_samples = frame->sample_count;
    adsp_write16(player->dsp, player->cells->drained_flag_cell, 0);
    if (player->cells->aac_rate_index_cell)
        adsp_write16(player->dsp, player->cells->aac_rate_index_cell, frame->rate_index);
    player_write_frame(player, frame);
    player_count_samples(player, frame->sample_count);
}

static void player_handle_reset(AdspPlayer *player) {
    player->decoder->ops->free(player->decoder);
    player->decoder = adsp_stream_decoder_new(player->cells->codec);
    player->read_byte = player_get_write_word(player) * 2;
    player_clear_time(player);
    player->is_time_due = true;
    player->is_reset_pending = false;
    if (player->cells->reset_flag_cell)
        adsp_write16(player->dsp, player->cells->reset_flag_cell, 0);
    adsp_write16(player->dsp, player->state_cell, ADSP_STATE_IDLE);
}

static void player_handle_timer(void *opaque) {
    AdspPlayer *player = opaque;
    AdspStreamFrame frame;

    if (player->is_reset_pending)
        player_handle_reset(player);
    player_request_data(player);

    if (adsp_read16(player->dsp, player->cells->pause_cell)) {
        player_report_pause(player);
        player_write_silence(player);
    } else if (player_decode_frame(player, &frame)) {
        player_play_frame(player, &frame);
    } else {
        player_raise_flag(player, player->cells->drained_flag_cell);
        player_write_silence(player);
    }

    if (player->output_hz) {
        player->next_frame_ns += muldiv64(player->frame_samples, NANOSECONDS_PER_SECOND, player->output_hz);
    } else {
        player->next_frame_ns += PLAYER_IDLE_FRAME_NS;
    }
    timer_mod_ns(player->timer, player->next_frame_ns);
}

AdspPlayer *adsp_player_new(QcomAdsp *dsp) {
    AdspPlayer *player = g_new0(AdspPlayer, 1);

    player->dsp = dsp;
    player->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, player_handle_timer, player);
    return player;
}

static void player_free_decoder(AdspPlayer *player) {
    if (player->decoder)
        player->decoder->ops->free(player->decoder);
    player->decoder = NULL;
}

void adsp_player_free(AdspPlayer *player) {
    timer_free(player->timer);
    player_free_decoder(player);
    g_free(player);
}

void adsp_player_configure(AdspPlayer *player, const AdspPlayerCells *cells, uint32_t state_cell) {
    player->cells = cells;
    player->state_cell = state_cell;
    player->read_byte = 0;
    player->is_reset_pending = false;
    if (cells->codec == ADSP_CODEC_NONE)
        return;

    adsp_write16(player->dsp, cells->buffer_words_cell, cells->buffer_words);
    adsp_write16(player->dsp, cells->write_position_cell, player_get_buffer_position(player));
    adsp_write16(player->dsp, cells->request_flag_cell, 0);
    adsp_write16(player->dsp, cells->drained_flag_cell, 0);
    if (cells->aac_rate_index_cell)
        adsp_write16(player->dsp, cells->aac_rate_index_cell, PLAYER_DEFAULT_RATE_INDEX);
}

void adsp_player_start(AdspPlayer *player, uint32_t output_channels) {
    if (player->is_running) {
        if (player->output_channels != output_channels)
            player_stop_output(player);
        player->output_channels = output_channels;
        return;
    }

    player->decoder = adsp_stream_decoder_new(player->cells->codec);
    if (!player->decoder) {
        DEBUG_UNIMP(&player->dsp->dbg, "no decoder for the stream\n");
        return;
    }
    player->output_channels = output_channels;
    player->is_time_due = false;
    player->is_pause_reported = false;
    player->is_running = true;
    player_clear_time(player);
    player_request_data(player);
    adsp_player_resume(player);
}

void adsp_player_stop(AdspPlayer *player) {
    if (!player->is_running)
        return;
    player->is_running = false;
    timer_del(player->timer);
    player_stop_output(player);
    player_free_decoder(player);
}

void adsp_player_reset(AdspPlayer *player) {
    if (!player->is_running)
        return;
    if (player->cells->reset_flag_cell)
        adsp_write16(player->dsp, player->cells->reset_flag_cell, PLAYER_FLAG_SET);
    adsp_write16(player->dsp, player->state_cell, ADSP_STATE_STANDBY);
    player->is_reset_pending = true;
}

void adsp_player_pause(AdspPlayer *player) {
    timer_del(player->timer);
}

void adsp_player_resume(AdspPlayer *player) {
    if (!player->is_running || timer_pending(player->timer))
        return;
    player->next_frame_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PLAYER_IDLE_FRAME_NS;
    timer_mod_ns(player->timer, player->next_frame_ns);
}
