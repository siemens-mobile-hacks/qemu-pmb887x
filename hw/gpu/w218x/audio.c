/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define WORD_BYTES 4
#define WORD_BITS 32
#define SLOTS_PER_FRAME 2
#define SHORT_SAMPLE_BITS 16
#define LINE_FRAME_BITS_MAX 64
#define COUNTER_MASK (W218X_AUDIO_QUEUE_ENTRIES - 1)
#define BURST_FRAMES 16

/* Measured on a W2182: a full ring loses this many words at once, and then the FIFO holds one less. */
#define RX_BURST_WORDS 16

/* Measured on a W2182: of the two-bit clock enables only the lower bit matters. */
#define TX_CLOCK_ON (1u << W218X_AUDIO_CLK_CNTL_CLK0_ON_SHIFT)
#define RX_CLOCK_ON (1u << W218X_AUDIO_CLK_CNTL_CLK1_ON_SHIFT)
#define CLOCK_SOURCE_PLL_32_I2S 3

/* The MUTE codes of both formats. */
enum AudioMute {
    AUDIO_MUTE_OFF,
    AUDIO_MUTE_ON,
    AUDIO_MUTE_OFF_NEXT_BUFFER,
    AUDIO_MUTE_ON_NEXT_BUFFER,
};

static const uint8_t SAMPLE_BITS[] = { 16, 18, 20, 24, 32, 8, 13, 14 };

static uint32_t audio_get_sample_bits(uint32_t format) {
    return SAMPLE_BITS[(format & W218X_I2S_FORMAT_WORD_LEN) >> W218X_I2S_FORMAT_WORD_LEN_SHIFT];
}

static bool audio_is_muted(uint32_t format, bool was_muted, bool is_new_buffer) {
    enum AudioMute mute = (format & W218X_I2S_FORMAT_MUTE) >> W218X_I2S_FORMAT_MUTE_SHIFT;

    switch (mute) {
        case AUDIO_MUTE_OFF:
            return false;
        case AUDIO_MUTE_ON:
            return true;
        case AUDIO_MUTE_OFF_NEXT_BUFFER:
            return was_muted && !is_new_buffer;
        case AUDIO_MUTE_ON_NEXT_BUFFER:
            return was_muted || is_new_buffer;
    }
    return was_muted;
}

static uint64_t audio_get_now(W218xState *s) {
    return w218x_clock_get_reference_ticks(s) << W218X_AUDIO_TIME_BITS;
}

static uint32_t audio_get_timer_count(W218xState *s, uint64_t time) {
    return w218x_timer_get_count(s, time >> W218X_AUDIO_TIME_BITS);
}

/* The time of a bit after @divider, 0 without a clock. */
static uint64_t audio_get_bit_time(W218xState *s, uint32_t clock_on, uint32_t divider) {
    uint32_t control = s->mm[W218X_AUDIO_CLK_CNTL / 4];
    uint64_t reference_hz = w218x_clock_get_reference_hz(s);
    uint64_t clock_hz = (control & W218X_AUDIO_CLK_CNTL_CLK0_SEL) == CLOCK_SOURCE_PLL_32_I2S ?
        w218x_clock_get_audio_pll_hz(s) : reference_hz;

    if (!(control & W218X_AUDIO_CLK_CNTL_CLK_ON) || !(control & clock_on) || !clock_hz)
        return 0;
    return ((reference_hz * divider) << W218X_AUDIO_TIME_BITS) / clock_hz;
}

static uint32_t audio_get_divider0(W218xState *s) {
    return (s->mm[W218X_I2S_DAC_CNTL / 4] & W218X_I2S_DAC_CNTL_CLK0_DIV) + 1;
}

static uint64_t audio_tx_get_bit_time(W218xState *s) {
    return audio_get_bit_time(s, TX_CLOCK_ON, audio_get_divider0(s));
}

static uint64_t audio_rx_get_bit_time(W218xState *s) {
    uint32_t control = s->mm[W218X_AUDIO_CLK_CNTL / 4];
    uint32_t dividers = s->mm[W218X_I2S_DAC_CNTL / 4];
    uint32_t divider1 = ((dividers & W218X_I2S_DAC_CNTL_CLK1_DIV) >> W218X_I2S_DAC_CNTL_CLK1_DIV_SHIFT) + 1;

    switch ((control & W218X_AUDIO_CLK_CNTL_RX_DIV_SEL) >> W218X_AUDIO_CLK_CNTL_RX_DIV_SEL_SHIFT) {
        case 1:
        case 2:
            return audio_get_bit_time(s, RX_CLOCK_ON, audio_get_divider0(s));
    }
    return audio_get_bit_time(s, RX_CLOCK_ON, divider1);
}

static uint32_t audio_rx_get_slot_bits(W218xState *s) {
    static const uint8_t SLOT_BITS[] = { 16, 32, 24, 24 };
    uint32_t format = s->mm[W218X_PORT2_FORMAT / 4];

    return SLOT_BITS[(format & W218X_PORT2_FORMAT_SLOT_WIDTH) >> W218X_PORT2_FORMAT_SLOT_WIDTH_SHIFT];
}

static uint32_t audio_tx_get_slot_bits(W218xState *s) {
    static const uint8_t SLOT_BITS[] = { 16, 32, 24, 32 };
    uint32_t format = s->mm[W218X_I2S_FORMAT / 4];

    return SLOT_BITS[(format & W218X_I2S_FORMAT_SLOT_WIDTH) >> W218X_I2S_FORMAT_SLOT_WIDTH_SHIFT];
}

/* The time of a frame on the clock of the transmitter, 0 without that clock. */
static uint64_t audio_tx_get_frame_time(W218xState *s) {
    uint32_t frame_bits = w218x_audio_is_ssi_enabled(s) ? w218x_audio_route_get_ssi_frame_bits(s) :
        SLOTS_PER_FRAME * audio_tx_get_slot_bits(s);

    return frame_bits * audio_tx_get_bit_time(s);
}

/* The time of a frame, for SSI of a word, on the clock of the receiver; 0 if it takes nothing with that clock. */
static uint64_t audio_rx_get_frame_time(W218xState *s) {
    if (w218x_audio_route_is_receiver_external(s))
        return 0;
    if (w218x_audio_is_ssi_enabled(s)) {
        bool is_clocked = s->mm[W218X_AUDIO_CLK_CNTL / 4] != 0;
        uint64_t word_ticks = w218x_audio_route_get_ssi_frame_bits(s) * audio_get_divider0(s);
        return is_clocked ? word_ticks << W218X_AUDIO_TIME_BITS : 0;
    }

    uint32_t slot_bits = audio_rx_get_slot_bits(s);
    /* Measured on a W2182: a sample longer than its slot is not received. */
    if (audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]) > slot_bits)
        return 0;
    return SLOTS_PER_FRAME * slot_bits * audio_rx_get_bit_time(s);
}

static uint32_t audio_get_sample_hz(W218xState *s, uint64_t frame_time) {
    return frame_time ? ((uint64_t) w218x_clock_get_reference_hz(s) << W218X_AUDIO_TIME_BITS) / frame_time : 0;
}

uint32_t w218x_audio_get_receive_hz(W218xState *s) {
    return audio_get_sample_hz(s, SLOTS_PER_FRAME * audio_rx_get_slot_bits(s) * audio_rx_get_bit_time(s));
}

uint32_t w218x_audio_get_transmit_hz(W218xState *s) {
    return audio_get_sample_hz(s, SLOTS_PER_FRAME * audio_tx_get_slot_bits(s) * audio_tx_get_bit_time(s));
}

static bool audio_is_in_reset(W218xState *s) {
    return s->mm[W218X_RBBM_SOFT_RESET / 4] & W218X_RBBM_SOFT_RESET_AUDIO;
}

static bool audio_is_ssi_selected(W218xState *s) {
    return s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_SSI_SEL;
}

bool w218x_audio_is_ssi_enabled(W218xState *s) {
    return audio_is_ssi_selected(s) && (s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_SSI_EN) &&
        (s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_SSI_EN);
}

static bool audio_rx_get_enable(W218xState *s) {
    if (audio_is_in_reset(s))
        return false;
    if (audio_is_ssi_selected(s))
        return w218x_audio_is_ssi_enabled(s) && (s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_RX_EN);
    return s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_PORT2_EN;
}

static bool audio_tx_get_enable(W218xState *s) {
    if (audio_is_ssi_selected(s))
        return w218x_audio_is_ssi_enabled(s);
    return s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_I2S_EN;
}

static uint32_t audio_rx_get_buffer_words(W218xState *s) {
    return (s->mm[W218X_AUDIO_RX_BUF_SIZE / 4] & W218X_AUDIO_RX_BUF_SIZE_SIZE) + 1;
}

static uint32_t audio_rx_get_buffers(W218xState *s) {
    uint32_t size = s->mm[W218X_AUDIO_RX_BUF_SIZE / 4];
    return ((size & W218X_AUDIO_RX_BUF_SIZE_COUNT) >> W218X_AUDIO_RX_BUF_SIZE_COUNT_SHIFT) + 1;
}

static bool audio_rx_is_full(W218xState *s) {
    return s->audio.rx.busy == audio_rx_get_buffers(s);
}

static void audio_rx_update_mute(W218xState *s, bool is_new_buffer) {
    W218xAudioRx *rx = &s->audio.rx;

    rx->is_muted = !w218x_audio_is_ssi_enabled(s) &&
        audio_is_muted(s->mm[W218X_PORT2_FORMAT / 4], rx->is_muted, is_new_buffer);
}

static void audio_rx_finish_buffer(W218xState *s, uint64_t time, uint32_t flags) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t buffers = audio_rx_get_buffers(s);
    uint32_t entry = (rx->read_index + rx->done) & COUNTER_MASK;

    rx->entries[entry] = rx->buffer | flags | ((rx->words - 1) << W218X_AUDIO_RX_DONE_FIFO_SIZE_SHIFT);
    if (rx->was_full)
        rx->entries[entry] |= W218X_AUDIO_RX_DONE_FIFO_OVERRUN;
    rx->times[entry] = audio_get_timer_count(s, rx->buffer_time);
    rx->buffer_time = time;
    rx->done = (rx->done + 1) & COUNTER_MASK;
    rx->busy = (rx->busy + 1) & COUNTER_MASK;
    rx->was_full = rx->busy == buffers;
    rx->buffer = rx->buffer + 1 < buffers ? rx->buffer + 1 : 0;
    rx->words = 0;
    rx->events |= W218X_AUDIO_STATUS_RX_DONE;
    audio_rx_update_mute(s, true);
}

/* Measured on a W2182: the words after a full ring wait in the FIFO until the host releases a buffer. */
static void audio_rx_hold_word(W218xAudioRx *rx, uint32_t word) {
    if (rx->has_lost_burst && rx->held == RX_BURST_WORDS - 1) {
        rx->events |= W218X_AUDIO_STATUS_RX_OVERRUN;
        return;
    }
    rx->held_words[rx->held++] = word;
    if (rx->held == RX_BURST_WORDS) {
        rx->held = 0;
        rx->has_lost_burst = true;
        rx->events |= W218X_AUDIO_STATUS_RX_OVERRUN;
    }
}

/* Stores @count words that ended at @time. Measured on a W2182: a buffer starts where the last one ended. */
static void audio_rx_store(W218xState *s, const uint32_t *words, uint32_t count, uint64_t time, uint64_t word_time) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t buffer_words = audio_rx_get_buffer_words(s);
    uint32_t base = s->mm[W218X_AUDIO_RX_BUF_ADDR / 4] & W218X_AUDIO_RX_BUF_ADDR_ADDR;

    if (!rx->has_buffer_time) {
        rx->has_buffer_time = true;
        rx->buffer_time = time - count * word_time;
    }
    while (count && !audio_rx_is_full(s)) {
        uint32_t size = MIN(count, buffer_words - MIN(rx->words, buffer_words - 1));
        uint32_t address = base + (rx->buffer * buffer_words + rx->words) * WORD_BYTES;
        uint8_t *memory = w218x_get_memory(s, address, size * WORD_BYTES);

        if (memory) {
            for (uint32_t i = 0; i < size; i++)
                stl_le_p(memory + i * WORD_BYTES, rx->is_muted ? 0 : words[i]);
            w218x_memory_written(s, memory, size * WORD_BYTES);
        }
        words += size;
        count -= size;
        rx->words += size;
        if (rx->words >= buffer_words)
            audio_rx_finish_buffer(s, time - count * word_time, 0);
    }
    for (uint32_t i = 0; i < count; i++)
        audio_rx_hold_word(rx, words[i]);
}

static void audio_rx_store_held(W218xState *s, uint64_t now) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t words[RX_BURST_WORDS];
    uint32_t count = rx->held;

    if (audio_rx_is_full(s))
        return;
    memcpy(words, rx->held_words, count * sizeof(*words));
    rx->held = 0;
    rx->has_lost_burst = false;
    if (count)
        audio_rx_store(s, words, count, now, 0);
}

/* Both clock registers have the swap bits in one place. */
static uint32_t audio_swap_samples(uint32_t word, uint32_t layout) {
    if (layout & W218X_PORT2_CLOCK_SWAP_CHANNELS)
        word = rol32(word, 16);
    if (layout & W218X_PORT2_CLOCK_SWAP_BYTES)
        word = rol32(bswap32(word), 16);
    return word;
}

/*
 * Measured on a W2182: the receiver keeps the top bits of a slot, right-aligned in the word. Only samples of 16 bits
 * share a word. The swaps act on the whole word at every length.
 */
static uint32_t audio_rx_unpack_frame(W218xState *s, uint64_t frame, uint32_t slot_bits, uint32_t *words) {
    uint32_t sample_bits = audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]);
    uint32_t layout = s->mm[W218X_PORT2_CLOCK / 4];
    uint32_t left = extract64(frame, 2 * slot_bits - sample_bits, sample_bits);
    uint32_t right = extract64(frame, slot_bits - sample_bits, sample_bits);

    if (sample_bits == SHORT_SAMPLE_BITS) {
        words[0] = audio_swap_samples((left << SHORT_SAMPLE_BITS) | right, layout);
        return 1;
    }
    words[0] = audio_swap_samples(left, layout);
    words[1] = audio_swap_samples(right, layout);
    return 2;
}

void w218x_audio_receive(
    W218xState *s,
    const uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
) {
    if (!s->audio.rx.is_enabled || audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]) > slot_bits)
        return;

    while (count) {
        uint32_t words[BURST_FRAMES * SLOTS_PER_FRAME];
        uint32_t burst = MIN(count, BURST_FRAMES);
        uint32_t word_count = 0;

        for (uint32_t i = 0; i < burst; i++) {
            uint64_t frame = w218x_audio_route_align_received(s, frames[i], slot_bits);
            word_count += audio_rx_unpack_frame(s, frame, slot_bits, &words[word_count]);
        }
        frames += burst;
        count -= burst;
        audio_rx_store(s, words, word_count, time - count * frame_time, frame_time * burst / word_count);
    }
}

void w218x_audio_receive_ssi(W218xState *s, uint32_t word, uint64_t time, uint64_t word_time) {
    if (s->audio.rx.is_enabled)
        audio_rx_store(s, &word, 1, time, word_time);
}

static void audio_rx_clear(W218xAudioRx *rx) {
    rx->busy = 0;
    rx->done = 0;
    rx->buffer = 0;
    rx->words = 0;
    rx->was_full = false;
    rx->events = 0;
    rx->line_bits = 0;
    rx->held = 0;
    rx->has_lost_burst = false;
}

static void audio_rx_update_enable(W218xState *s, uint64_t now) {
    W218xAudioRx *rx = &s->audio.rx;
    bool is_enabled = audio_rx_get_enable(s);

    if (audio_is_in_reset(s)) {
        audio_rx_clear(rx);
    } else if (rx->is_enabled && !is_enabled) {
        if (rx->words)
            audio_rx_finish_buffer(s, now, W218X_AUDIO_RX_DONE_FIFO_PARTIAL);
        rx->buffer = 0;
        rx->line_bits = 0;
    }
    if (!is_enabled) {
        s->audio.lines.receiver_shift_frame = 0;
        rx->has_buffer_time = false;
        rx->held = 0;
        rx->has_lost_burst = false;
    }
    rx->is_enabled = is_enabled;
    audio_rx_update_mute(s, false);
}

/* Fetches the next queued buffer as soon as the whole playing buffer is fetched. */
static void audio_tx_fetch_next(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;

    if (!tx->is_enabled || tx->has_next || !tx->waiting || (tx->is_playing && tx->fetched < tx->words))
        return;
    tx->next = tx->queue[tx->read_index];
    tx->has_next = true;
    tx->is_next_blocked = audio_is_in_reset(s);
    tx->waiting = (tx->waiting - 1) & COUNTER_MASK;
    tx->read_index = (tx->read_index + 1) & COUNTER_MASK;
}

static void audio_tx_fill_fifo(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t end = MIN(tx->position + W218X_AUDIO_FIFO_WORDS, tx->words);

    if (tx->fetched == end)
        return;
    for (; tx->fetched < end; tx->fetched++) {
        const uint8_t *memory = w218x_get_memory(s, tx->playing.address + tx->fetched * WORD_BYTES, WORD_BYTES);
        tx->fifo[tx->fetched % W218X_AUDIO_FIFO_WORDS] = memory ? ldl_le_p(memory) : 0;
    }
    audio_tx_fetch_next(s);
}

static void audio_tx_update_mute(W218xState *s, bool is_new_buffer) {
    W218xAudioTx *tx = &s->audio.tx;

    tx->is_muted = !w218x_audio_is_ssi_enabled(s) &&
        audio_is_muted(s->mm[W218X_I2S_FORMAT / 4], tx->is_muted, is_new_buffer);
}

static bool audio_tx_start_buffer(W218xState *s, uint64_t time) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t delay = audio_get_timer_count(s, time) - tx->start_time;

    if (!tx->has_next || tx->is_next_blocked || (tx->next.is_timed && (int32_t) delay < 0))
        return false;
    tx->playing = tx->next;
    tx->has_next = false;
    tx->is_playing = true;
    tx->position = 0;
    tx->fetched = 0;
    tx->words = (s->mm[W218X_AUDIO_TX_BUF_SIZE / 4] & W218X_AUDIO_TX_BUF_SIZE_SIZE) + 1;
    tx->start_delay = delay;
    tx->events |= W218X_AUDIO_STATUS_TX_STARTED;
    audio_tx_update_mute(s, true);
    return true;
}

/* Measured on a W2182: only the end of the last buffer is an underrun, not the wait for the first or a timed one. */
uint32_t w218x_audio_take_word(W218xState *s, uint64_t time) {
    W218xAudioTx *tx = &s->audio.tx;

    if (!tx->is_playing && !audio_tx_start_buffer(s, time))
        return 0;

    audio_tx_fill_fifo(s);
    uint32_t word = tx->fifo[tx->position % W218X_AUDIO_FIFO_WORDS];
    tx->position++;
    if (tx->position == tx->words) {
        tx->is_playing = false;
        tx->events |= W218X_AUDIO_STATUS_TX_DONE;
        audio_tx_fetch_next(s);
        if (!tx->has_next)
            tx->events |= W218X_AUDIO_STATUS_TX_UNDERRUN;
    }
    return tx->is_muted ? 0 : word;
}

/*
 * The next sample from the top bit of its slot. Measured on a W2182: the port sends the low bits of a sample; two
 * samples of up to 16 bits share a word.
 */
static uint32_t audio_tx_take_sample(W218xState *s, uint64_t time, uint32_t slot_bits) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t sample_bits = audio_get_sample_bits(s->mm[W218X_I2S_FORMAT / 4]);
    uint32_t sample;

    if (sample_bits > SHORT_SAMPLE_BITS) {
        sample = audio_swap_samples(w218x_audio_take_word(s, time), s->mm[W218X_I2S_CLOCK / 4]);
    } else if (tx->has_second_sample) {
        sample = tx->second_sample;
        tx->has_second_sample = false;
    } else {
        uint32_t word = audio_swap_samples(w218x_audio_take_word(s, time), s->mm[W218X_I2S_CLOCK / 4]);
        sample = word >> SHORT_SAMPLE_BITS;
        tx->second_sample = word;
        tx->has_second_sample = true;
    }
    return (sample << (WORD_BITS - sample_bits)) >> (WORD_BITS - slot_bits);
}

void w218x_audio_transmit(
    W218xState *s,
    uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
) {
    bool is_mono = (s->mm[W218X_I2S_FORMAT / 4] & W218X_I2S_FORMAT_MONO) != 0;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t left = audio_tx_take_sample(s, time, slot_bits);
        uint32_t right = is_mono ? left : audio_tx_take_sample(s, time + frame_time / 2, slot_bits);

        frames[i] = ((uint64_t) left << slot_bits) | right;
        time += frame_time;
    }
}

static void audio_tx_update_enable(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;

    tx->is_enabled = audio_tx_get_enable(s);
    if (!tx->is_enabled) {
        tx->is_playing = false;
        tx->has_next = false;
        tx->has_second_sample = false;
    }
    if (!audio_is_in_reset(s))
        tx->is_next_blocked = false;
    audio_tx_update_mute(s, false);
    audio_tx_fetch_next(s);
}

/* With a full ring and a full FIFO the receiver needs no samples until the host releases a buffer. */
static bool audio_rx_is_taking(W218xState *s) {
    const W218xAudioRx *rx = &s->audio.rx;
    bool is_fifo_full = rx->has_lost_burst && rx->held == RX_BURST_WORDS - 1;

    return rx->is_enabled && !(audio_rx_is_full(s) && is_fifo_full);
}

static bool audio_tx_is_active(W218xState *s) {
    const W218xAudioTx *tx = &s->audio.tx;

    if (!tx->is_enabled || w218x_audio_route_is_transmitter_external(s))
        return false;
    return tx->is_playing || tx->has_next || w218x_audio_route_plays_transmitter(s) ||
        (w218x_audio_route_feeds_receiver(s) && audio_rx_is_taking(s));
}

static void audio_tx_send_ssi(W218xState *s, uint32_t count, uint64_t frame_time) {
    W218xAudioTx *tx = &s->audio.tx;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t word = w218x_audio_take_word(s, tx->time);
        tx->time += frame_time;
        w218x_audio_route_send_ssi(s, word, tx->time, frame_time);
    }
}

static void audio_tx_send_frames(W218xState *s, uint32_t count, uint64_t frame_time) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t slot_bits = audio_tx_get_slot_bits(s);
    uint64_t frames[BURST_FRAMES];

    w218x_audio_transmit(s, frames, count, tx->time, frame_time, slot_bits);
    tx->time += count * frame_time;
    tx->line_frame = frames[count - 1];
    w218x_audio_route_send(s, frames, count, tx->time, frame_time, slot_bits);
}

static void audio_tx_sync(W218xState *s, uint64_t now) {
    W218xAudioTx *tx = &s->audio.tx;
    bool is_clocked = tx->is_enabled && !w218x_audio_route_is_transmitter_external(s);
    uint64_t frame_time = is_clocked ? audio_tx_get_frame_time(s) : 0;

    if (!frame_time) {
        tx->time = now;
        tx->line_frame = 0;
        return;
    }

    while (tx->time <= now) {
        uint64_t count = (now - tx->time) / frame_time + 1;

        if (!audio_tx_is_active(s)) {
            tx->time += count * frame_time;
            tx->line_frame = 0;
            if (w218x_audio_route_feeds_receiver(s) && s->audio.rx.is_enabled)
                s->audio.rx.events |= W218X_AUDIO_STATUS_RX_OVERRUN;
            return;
        }
        if (w218x_audio_is_ssi_enabled(s)) {
            audio_tx_send_ssi(s, MIN(count, BURST_FRAMES), frame_time);
        } else {
            audio_tx_send_frames(s, MIN(count, BURST_FRAMES), frame_time);
        }
    }
}

/* The level that the transmitter drives at @time, 0 before the frame under way. */
static uint32_t audio_tx_get_line(W218xState *s, uint64_t time) {
    const W218xAudioTx *tx = &s->audio.tx;
    uint64_t bit_time = audio_tx_get_bit_time(s);

    audio_tx_sync(s, time);
    if (tx->time <= time)
        return 0;

    uint64_t bits_left = (tx->time - time - 1) / bit_time;
    return bits_left < LINE_FRAME_BITS_MAX ? extract64(tx->line_frame, bits_left, 1) : 0;
}

/* Receives the data of the transmitter bit by bit, as its clock is not known here. */
static void audio_rx_sample_line(W218xState *s, uint64_t now) {
    W218xAudioRx *rx = &s->audio.rx;
    uint64_t bit_time = audio_rx_get_bit_time(s);
    uint32_t slot_bits = audio_rx_get_slot_bits(s);
    uint32_t frame_bits = SLOTS_PER_FRAME * slot_bits;

    while (rx->time + bit_time <= now && audio_rx_is_taking(s)) {
        rx->time += bit_time;
        rx->line_frame = (rx->line_frame << 1) | audio_tx_get_line(s, rx->time);
        rx->line_bits++;
        if (rx->line_bits == frame_bits) {
            uint64_t frame = extract64(rx->line_frame, 0, frame_bits);
            w218x_audio_receive(s, &frame, 1, rx->time, frame_bits * bit_time, slot_bits);
            rx->line_bits = 0;
        }
    }
}

static void audio_rx_receive_frames(W218xState *s, uint32_t count, uint64_t frame_time) {
    W218xAudioRx *rx = &s->audio.rx;

    if (w218x_audio_is_ssi_enabled(s)) {
        uint32_t words[BURST_FRAMES];
        w218x_audio_route_receive_ssi(s, words, count);
        rx->time += count * frame_time;
        audio_rx_store(s, words, count, rx->time, frame_time);
    } else {
        uint32_t slot_bits = audio_rx_get_slot_bits(s);
        uint64_t frames[BURST_FRAMES];
        w218x_audio_route_receive(s, frames, count, rx->time, frame_time, slot_bits);
        rx->time += count * frame_time;
        w218x_audio_receive(s, frames, count, rx->time, frame_time, slot_bits);
    }
}

/* A full ring stops no transmitter that runs on the clock of the receiver. */
static bool audio_rx_is_active(W218xState *s) {
    return audio_rx_is_taking(s) || (s->audio.rx.is_enabled && w218x_audio_route_has_receiver_clock(s));
}

static void audio_rx_sync(W218xState *s, uint64_t now) {
    W218xAudioRx *rx = &s->audio.rx;
    uint64_t frame_time = rx->is_enabled ? audio_rx_get_frame_time(s) : 0;

    if (!frame_time) {
        rx->time = now;
        return;
    }
    if (w218x_audio_route_samples_transmitter(s))
        audio_rx_sample_line(s, now);
    while (now - rx->time >= frame_time && audio_rx_is_active(s))
        audio_rx_receive_frames(s, MIN((now - rx->time) / frame_time, BURST_FRAMES), frame_time);

    uint64_t lost_frames = (now - rx->time) / frame_time;
    if (lost_frames) {
        rx->time += lost_frames * frame_time;
        rx->events |= W218X_AUDIO_STATUS_RX_OVERRUN;
    }
}

/* The receiver comes first: it may take the frames of the transmitter or sample its line. */
void w218x_audio_sync(W218xState *s) {
    uint64_t now = audio_get_now(s);

    audio_rx_sync(s, now);
    audio_tx_sync(s, now);
}

static void audio_schedule(W218xState *s) {
    uint64_t rx_frame_time = audio_rx_is_active(s) ? audio_rx_get_frame_time(s) : 0;
    uint64_t tx_frame_time = audio_tx_is_active(s) ? audio_tx_get_frame_time(s) : 0;
    uint64_t time = UINT64_MAX;

    if (rx_frame_time)
        time = s->audio.rx.time + BURST_FRAMES * rx_frame_time;
    if (tx_frame_time)
        time = MIN(time, s->audio.tx.time + (BURST_FRAMES - 1) * tx_frame_time);

    if (time == UINT64_MAX || s->power.mode == W218X_POWER_SUSPEND) {
        timer_del(&s->audio.timer);
        return;
    }
    timer_mod(&s->audio.timer, w218x_clock_get_tick_ns(s, DIV_ROUND_UP(time, 1u << W218X_AUDIO_TIME_BITS)));
}

void w218x_audio_update(W218xState *s) {
    audio_rx_update_enable(s, audio_get_now(s));
    audio_tx_update_enable(s);
    w218x_audio_route_update(s);
    w218x_audio_sync(s);
    audio_schedule(s);
}

static uint32_t audio_rx_pop(W218xAudioRx *rx) {
    uint32_t entry = rx->entries[rx->read_index];

    rx->read_index = (rx->read_index + 1) & COUNTER_MASK;
    rx->done = (rx->done - 1) & COUNTER_MASK;
    return entry;
}

static uint32_t audio_tx_get_level(const W218xAudioTx *tx) {
    bool is_fetching = tx->has_next || (tx->is_playing && tx->fetched < tx->words);
    uint32_t busy = (tx->waiting + (is_fetching ? 1 : 0)) & COUNTER_MASK;

    return tx->waiting | (busy << W218X_AUDIO_TX_LEVEL_BUSY_SHIFT);
}

static uint32_t audio_get_status(W218xState *s) {
    const W218xAudioRx *rx = &s->audio.rx;
    const W218xAudioTx *tx = &s->audio.tx;

    return rx->events | tx->events | (rx->is_enabled ? 0 : W218X_AUDIO_STATUS_RX_STOPPED) |
        (tx->is_enabled ? 0 : W218X_AUDIO_STATUS_TX_STOPPED);
}

uint32_t w218x_audio_read(W218xState *s, uint32_t offset) {
    W218xAudioRx *rx = &s->audio.rx;
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
        case W218X_AUDIO_STATUS:
            return audio_get_status(s);
        case W218X_AUDIO_RX_DONE_FIFO:
            return audio_rx_pop(rx);
        case W218X_AUDIO_RX_DONE_TIME:
            return rx->times[rx->read_index];
        case W218X_AUDIO_RX_LEVEL:
            return rx->done | (rx->busy << W218X_AUDIO_RX_LEVEL_BUSY_SHIFT);
        case W218X_AUDIO_TX_LEVEL:
            return audio_tx_get_level(tx);
        case W218X_AUDIO_TX_TIME:
            return tx->start_delay;
    }
    return 0;
}

static void audio_rx_write_control(W218xState *s, uint32_t value) {
    W218xAudioRx *rx = &s->audio.rx;

    if (value & W218X_AUDIO_RX_CNTL_RELEASE)
        rx->busy = (rx->busy - 1) & COUNTER_MASK;
    if (value & W218X_AUDIO_RX_CNTL_RESET) {
        rx->busy = 0;
        rx->done = 0;
    }
    audio_rx_store_held(s, audio_get_now(s));
}

static void audio_tx_queue_buffer(W218xAudioTx *tx, uint32_t value) {
    tx->queue[(tx->read_index + tx->waiting) & COUNTER_MASK] = (W218xAudioTxBuffer) {
        .address = value & W218X_AUDIO_TX_BUF_ADDR_ADDR,
        .is_timed = (value & W218X_AUDIO_TX_BUF_ADDR_TIMED) != 0,
    };
    tx->waiting = (tx->waiting + 1) & COUNTER_MASK;
}

static void audio_tx_clear(W218xAudioTx *tx) {
    tx->waiting = 0;
    tx->has_next = false;
    tx->is_playing = false;
    tx->has_second_sample = false;
}

void w218x_audio_write(W218xState *s, uint32_t offset, uint32_t value) {
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
        case W218X_AUDIO_STATUS:
            s->audio.rx.events &= ~value;
            tx->events &= ~value;
            break;
        case W218X_AUDIO_RX_CNTL:
            audio_rx_write_control(s, value);
            break;
        case W218X_AUDIO_TX_BUF_ADDR:
            audio_tx_queue_buffer(tx, value);
            break;
        case W218X_AUDIO_TX_START_TIME:
            tx->start_time = value;
            break;
        case W218X_AUDIO_TX_CNTL:
            if (value & W218X_AUDIO_TX_CNTL_RESET)
                audio_tx_clear(tx);
            break;
    }
    w218x_audio_update(s);
}

void w218x_audio_reset(W218xState *s) {
    s->audio.rx = (W218xAudioRx) { };
    s->audio.tx = (W218xAudioTx) { };
    w218x_audio_route_reset(s);
    w218x_audio_update(s);
}

static void audio_handle_timer(void *opaque) {
    W218xState *s = opaque;

    w218x_audio_sync(s);
    audio_schedule(s);
}

void w218x_audio_init(W218xState *s) {
    timer_init_ns(&s->audio.timer, QEMU_CLOCK_VIRTUAL, audio_handle_timer, s);
    w218x_audio_route_init(s);
}
