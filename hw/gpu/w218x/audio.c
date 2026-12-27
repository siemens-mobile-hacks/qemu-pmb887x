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
#define EXTERNAL_SLOT_BITS 16
#define COUNTER_MASK (W218X_AUDIO_QUEUE_ENTRIES - 1)
#define BURST_WORDS 16

/* Measured on a W2182: the SSI receiver samples the line with this clock. */
#define SSI_SAMPLE_HZ 18300000

static const uint8_t SAMPLE_BITS[] = { 16, 18, 20, 24, 32, 8, 13, 14 };

static uint32_t audio_get_sample_bits(uint32_t format) {
    return SAMPLE_BITS[(format & W218X_I2S_FORMAT_WORD_LEN) >> W218X_I2S_FORMAT_WORD_LEN_SHIFT];
}

/* Measured on a W2182: both ports share the bit clock. */
static uint32_t audio_get_bit_ticks(W218xState *s) {
    return (s->mm[W218X_I2S_DAC_CNTL / 4] & W218X_I2S_DAC_CNTL_CLK0_DIV) + 1;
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

/* Measured on a W2182: only 16-bit samples share a receive word, the transmitter also packs the shorter ones. */
static uint32_t audio_rx_get_samples_per_word(W218xState *s) {
    return audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]) == SHORT_SAMPLE_BITS ? 2 : 1;
}

static uint32_t audio_tx_get_samples_per_word(W218xState *s) {
    return audio_get_sample_bits(s->mm[W218X_I2S_FORMAT / 4]) <= SHORT_SAMPLE_BITS ? 2 : 1;
}

static uint32_t audio_tx_get_word_ticks(W218xState *s) {
    return audio_tx_get_samples_per_word(s) * audio_tx_get_slot_bits(s) * audio_get_bit_ticks(s);
}

/* The time of a word on the clock of the chip, 0 if the receiver takes nothing from it. */
static uint32_t audio_rx_get_word_ticks(W218xState *s) {
    if (w218x_audio_is_ssi_enabled(s)) {
        bool is_clocked = s->mm[W218X_AUDIO_CLK_CNTL / 4] != 0;
        uint64_t reference_hz = w218x_clock_get_reference_hz(s);
        return is_clocked ? (reference_hz * WORD_BITS + SSI_SAMPLE_HZ / 2) / SSI_SAMPLE_HZ : 0;
    }
    if (w218x_audio_route_is_receiver_external(s))
        return 0;

    uint32_t slot_bits = audio_rx_get_slot_bits(s);
    /* Measured on a W2182: a sample longer than its slot is not received. */
    if (audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]) > slot_bits)
        return 0;
    return audio_rx_get_samples_per_word(s) * slot_bits * audio_get_bit_ticks(s);
}

uint32_t w218x_audio_get_receive_hz(W218xState *s) {
    return w218x_clock_get_reference_hz(s) / (SLOTS_PER_FRAME * audio_rx_get_slot_bits(s) * audio_get_bit_ticks(s));
}

uint32_t w218x_audio_get_transmit_hz(W218xState *s) {
    return w218x_clock_get_reference_hz(s) / (SLOTS_PER_FRAME * audio_tx_get_slot_bits(s) * audio_get_bit_ticks(s));
}

static bool audio_is_in_reset(W218xState *s) {
    return s->mm[W218X_RBBM_SOFT_RESET / 4] & W218X_RBBM_SOFT_RESET_AUDIO;
}

bool w218x_audio_is_ssi_enabled(W218xState *s) {
    return (s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_SSI_EN) &&
        (s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_SSI_EN);
}

static bool audio_rx_get_enable(W218xState *s) {
    if (audio_is_in_reset(s))
        return false;
    if (w218x_audio_is_ssi_enabled(s))
        return s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_RX_EN;
    return s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_PORT2_EN;
}

static bool audio_tx_get_enable(W218xState *s) {
    return (s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_I2S_EN) || w218x_audio_is_ssi_enabled(s);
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

static void audio_rx_finish_buffer(W218xState *s, uint64_t tick, uint32_t flags) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t buffers = audio_rx_get_buffers(s);
    uint32_t entry = (rx->read_index + rx->done) & COUNTER_MASK;

    rx->entries[entry] = rx->buffer | flags | ((rx->words - 1) << W218X_AUDIO_RX_DONE_FIFO_SIZE_SHIFT);
    if (rx->was_full)
        rx->entries[entry] |= W218X_AUDIO_RX_DONE_FIFO_OVERRUN;
    rx->times[entry] = w218x_timer_get_count(s, tick);
    rx->done = (rx->done + 1) & COUNTER_MASK;
    rx->busy = (rx->busy + 1) & COUNTER_MASK;
    rx->was_full = rx->busy == buffers;
    rx->buffer = rx->buffer + 1 < buffers ? rx->buffer + 1 : 0;
    rx->words = 0;
}

/* Stores @count words that ended at @tick; a full ring drops them. */
static void audio_rx_store(W218xState *s, const uint32_t *words, uint32_t count, uint64_t tick, uint32_t word_ticks) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t buffer_words = audio_rx_get_buffer_words(s);
    uint32_t base = s->mm[W218X_AUDIO_RX_BUF_ADDR / 4] & W218X_AUDIO_RX_BUF_ADDR_ADDR;

    while (count && !audio_rx_is_full(s)) {
        uint32_t size = MIN(count, buffer_words - MIN(rx->words, buffer_words - 1));
        uint32_t address = base + (rx->buffer * buffer_words + rx->words) * WORD_BYTES;
        uint8_t *memory = w218x_get_memory(s, address, size * WORD_BYTES);

        if (memory) {
            for (uint32_t i = 0; i < size; i++)
                stl_le_p(memory + i * WORD_BYTES, words[i]);
            w218x_memory_written(s, memory, size * WORD_BYTES);
        }
        words += size;
        count -= size;
        rx->words += size;
        if (rx->words >= buffer_words)
            audio_rx_finish_buffer(s, tick - (uint64_t) count * word_ticks, 0);
    }
}

static uint32_t audio_rx_pack_frame(W218xState *s, uint32_t frame) {
    uint32_t layout = s->mm[W218X_PORT2_CLOCK / 4];

    if (layout & W218X_PORT2_CLOCK_SWAP_CHANNELS)
        frame = rol32(frame, 16);
    if (layout & W218X_PORT2_CLOCK_SWAP_BYTES)
        frame = rol32(bswap32(frame), 16);
    return frame;
}

void w218x_audio_receive(W218xState *s, const uint32_t *frames, uint32_t count, uint64_t tick, uint32_t frame_ticks) {
    uint32_t words_per_frame = SLOTS_PER_FRAME / audio_rx_get_samples_per_word(s);

    if (!s->audio.rx.is_enabled || audio_get_sample_bits(s->mm[W218X_PORT2_FORMAT / 4]) > EXTERNAL_SLOT_BITS)
        return;

    while (count) {
        uint32_t words[BURST_WORDS * SLOTS_PER_FRAME];
        uint32_t burst = MIN(count, BURST_WORDS);

        for (uint32_t i = 0; i < burst; i++) {
            uint32_t frame = audio_rx_pack_frame(s, frames[i]);
            if (words_per_frame == SLOTS_PER_FRAME) {
                words[i * SLOTS_PER_FRAME] = frame & 0xFFFF0000;
                words[i * SLOTS_PER_FRAME + 1] = frame << 16;
            } else {
                words[i] = frame;
            }
        }
        frames += burst;
        count -= burst;
        audio_rx_store(s, words, burst * words_per_frame, tick - (uint64_t) count * frame_ticks,
            frame_ticks / words_per_frame);
    }
}

static void audio_rx_clear(W218xAudioRx *rx) {
    rx->busy = 0;
    rx->done = 0;
    rx->buffer = 0;
    rx->words = 0;
    rx->was_full = false;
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
    }
    rx->is_enabled = is_enabled;
}

/* Fetches the next queued buffer as soon as the whole playing buffer is fetched. */
static void audio_tx_fetch_next(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;

    if (!tx->is_enabled || tx->has_next || !tx->waiting || (tx->is_playing && !tx->is_fetched))
        return;
    tx->next = tx->queue[tx->read_index];
    tx->has_next = true;
    tx->is_next_blocked = audio_is_in_reset(s);
    tx->waiting = (tx->waiting - 1) & COUNTER_MASK;
    tx->read_index = (tx->read_index + 1) & COUNTER_MASK;
}

static void audio_tx_read_memory(W218xState *s, uint32_t position, uint32_t *words, uint32_t count) {
    uint32_t address = s->audio.tx.playing.address + position * WORD_BYTES;
    const uint8_t *memory = w218x_get_memory(s, address, count * WORD_BYTES);

    for (uint32_t i = 0; i < count; i++)
        words[i] = memory ? ldl_le_p(memory + i * WORD_BYTES) : 0;
}

static uint32_t audio_tx_get_fifo_position(const W218xAudioTx *tx) {
    return tx->words - MIN(tx->words, W218X_AUDIO_FIFO_WORDS);
}

/* The memory of the buffer is free once the FIFO holds the rest of it. */
static void audio_tx_finish_fetch(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t fifo_position = audio_tx_get_fifo_position(tx);

    if (tx->position < fifo_position)
        return;
    audio_tx_read_memory(s, fifo_position, tx->fifo, tx->words - fifo_position);
    tx->is_fetched = true;
    audio_tx_fetch_next(s);
}

static bool audio_tx_start_buffer(W218xState *s, uint64_t tick) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t delay = w218x_timer_get_count(s, tick) - tx->start_time;

    if (!tx->has_next || tx->is_next_blocked || (tx->next.is_timed && (int32_t) delay < 0))
        return false;
    tx->playing = tx->next;
    tx->has_next = false;
    tx->is_playing = true;
    tx->is_fetched = false;
    tx->position = 0;
    tx->words = (s->mm[W218X_AUDIO_TX_BUF_SIZE / 4] & W218X_AUDIO_TX_BUF_SIZE_SIZE) + 1;
    tx->start_delay = delay;
    audio_tx_finish_fetch(s);
    return true;
}

static uint32_t audio_tx_play_words(W218xState *s, uint32_t *words, uint32_t capacity) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t fifo_position = audio_tx_get_fifo_position(tx);
    uint32_t end = tx->is_fetched ? tx->words : fifo_position;
    uint32_t count = MIN(capacity, end - tx->position);

    if (tx->is_fetched) {
        memcpy(words, &tx->fifo[tx->position - fifo_position], count * sizeof(*words));
    } else {
        audio_tx_read_memory(s, tx->position, words, count);
    }
    tx->position += count;
    if (!tx->is_fetched)
        audio_tx_finish_fetch(s);
    if (tx->position == tx->words) {
        tx->is_playing = false;
        audio_tx_fetch_next(s);
    }
    return count;
}

void w218x_audio_transmit(W218xState *s, uint32_t *words, uint32_t count, uint64_t tick, uint32_t word_ticks) {
    for (uint32_t i = 0; i < count;) {
        if (s->audio.tx.is_playing || audio_tx_start_buffer(s, tick + (uint64_t) i * word_ticks)) {
            i += audio_tx_play_words(s, &words[i], count - i);
        } else {
            words[i++] = 0;
        }
    }
}

static void audio_tx_update_enable(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;

    tx->is_enabled = audio_tx_get_enable(s);
    if (!tx->is_enabled) {
        tx->is_playing = false;
        tx->has_next = false;
    }
    if (!audio_is_in_reset(s))
        tx->is_next_blocked = false;
    audio_tx_fetch_next(s);
}

static bool audio_tx_is_active(W218xState *s) {
    const W218xAudioTx *tx = &s->audio.tx;

    if (!tx->is_enabled || w218x_audio_route_has_host_clock(s))
        return false;
    return tx->is_playing || tx->has_next || w218x_audio_route_plays_transmitter(s);
}

static void audio_rx_sync(W218xState *s, uint64_t now) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t word_ticks = rx->is_enabled ? audio_rx_get_word_ticks(s) : 0;

    if (!word_ticks) {
        rx->tick = now;
        return;
    }

    uint64_t count = (now - rx->tick) / word_ticks;
    while (count && !audio_rx_is_full(s)) {
        uint32_t words[BURST_WORDS] = { };
        uint32_t burst = MIN(count, BURST_WORDS);

        if (w218x_audio_is_ssi_enabled(s)) {
            w218x_audio_route_receive_ssi(s, words, burst);
        } else if (audio_rx_get_samples_per_word(s) == SLOTS_PER_FRAME) {
            w218x_audio_route_receive(s, words, burst);
            for (uint32_t i = 0; i < burst; i++)
                words[i] = audio_rx_pack_frame(s, words[i]);
        }
        count -= burst;
        rx->tick += burst * word_ticks;
        audio_rx_store(s, words, burst, rx->tick, word_ticks);
    }
    rx->tick += count * word_ticks;
}

static void audio_tx_sync(W218xState *s, uint64_t now) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t word_ticks = audio_tx_get_word_ticks(s);

    if (!tx->is_enabled || w218x_audio_route_has_host_clock(s)) {
        tx->tick = now;
        return;
    }

    while (tx->tick <= now) {
        uint32_t words[BURST_WORDS];
        uint64_t count = (now - tx->tick) / word_ticks + 1;

        if (!audio_tx_is_active(s)) {
            tx->tick += count * word_ticks;
            return;
        }
        count = MIN(count, BURST_WORDS);
        w218x_audio_transmit(s, words, count, tx->tick, word_ticks);
        tx->tick += count * word_ticks;
        if (audio_tx_get_samples_per_word(s) == SLOTS_PER_FRAME)
            w218x_audio_route_send(s, words, count);
    }
}

void w218x_audio_sync(W218xState *s) {
    uint64_t now = w218x_clock_get_reference_ticks(s);

    audio_rx_sync(s, now);
    audio_tx_sync(s, now);
}

static void audio_schedule(W218xState *s) {
    const W218xAudioRx *rx = &s->audio.rx;
    uint32_t rx_word_ticks = rx->is_enabled && !audio_rx_is_full(s) ? audio_rx_get_word_ticks(s) : 0;
    uint64_t tick = UINT64_MAX;

    if (rx_word_ticks)
        tick = rx->tick + BURST_WORDS * rx_word_ticks;
    if (audio_tx_is_active(s))
        tick = MIN(tick, s->audio.tx.tick + (BURST_WORDS - 1) * audio_tx_get_word_ticks(s));

    if (tick == UINT64_MAX || s->power.mode == W218X_POWER_SUSPEND) {
        timer_del(&s->audio.timer);
        return;
    }
    timer_mod(&s->audio.timer, w218x_clock_get_tick_ns(s, tick));
}

void w218x_audio_update(W218xState *s) {
    audio_rx_update_enable(s, w218x_clock_get_reference_ticks(s));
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
    bool is_fetching = tx->has_next || (tx->is_playing && !tx->is_fetched);
    uint32_t busy = (tx->waiting + (is_fetching ? 1 : 0)) & COUNTER_MASK;

    return tx->waiting | (busy << W218X_AUDIO_TX_LEVEL_BUSY_SHIFT);
}

uint32_t w218x_audio_read(W218xState *s, uint32_t offset) {
    W218xAudioRx *rx = &s->audio.rx;
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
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

static void audio_rx_write_control(W218xAudioRx *rx, uint32_t value) {
    if (value & W218X_AUDIO_RX_CNTL_RELEASE)
        rx->busy = (rx->busy - 1) & COUNTER_MASK;
    if (value & W218X_AUDIO_RX_CNTL_RESET) {
        rx->busy = 0;
        rx->done = 0;
    }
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
}

void w218x_audio_write(W218xState *s, uint32_t offset, uint32_t value) {
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
        case W218X_AUDIO_RX_CNTL:
            audio_rx_write_control(&s->audio.rx, value);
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
