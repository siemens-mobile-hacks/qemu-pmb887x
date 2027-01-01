/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"
#include "stream-decoder.h"

typedef struct AdspPlayer AdspPlayer;
typedef struct AdspPlayerCells AdspPlayerCells;

/*
 * The shared memory of a program that plays a compressed stream. Sizes and positions are in words, a position is an
 * address in the memory of the DSP. The DSP sets the flags, the ARM clears them. A cell that a program does not have
 * is 0. A program without the cell of the object type plays only AAC LC.
 */
struct AdspPlayerCells {
    enum AdspCodec codec;
    uint32_t buffer_addr;
    uint16_t buffer_words;
    uint32_t buffer_words_cell;
    uint32_t write_position_cell;
    uint32_t request_threshold_cell;
    uint32_t request_words_cell;
    uint32_t request_flag_cell;
    uint32_t reset_flag_cell;
    uint32_t pause_cell;
    uint32_t drained_flag_cell;
    uint32_t error_cell;
    uint32_t stream_volume_cell;
    uint32_t output_volume_cell;
    uint32_t output_pan_cell;
    /* The number of the played samples has 32 bits and a cell with the upper 16 bits. */
    uint32_t time_flag_cell;
    uint32_t time_period_cell;
    uint32_t time_samples_cell;
    uint32_t time_samples_high_cell;
    uint32_t aac_format_cell;
    uint32_t aac_rate_index_cell;
    uint32_t aac_object_type_cell;
    uint32_t aac_channels_cell;
    uint32_t aac_resilient_sections_cell;
    uint32_t aac_resilient_scalefactors_cell;
    uint32_t aac_resilient_spectrum_cell;
    bool has_aac_upsampling;
};

/* The programs that play a compressed stream: the ARM fills a ring buffer when the DSP asks for data. */
AdspPlayer *adsp_player_new(QcomAdsp *dsp);
void adsp_player_free(AdspPlayer *player);

/* Takes the cells of the loaded program and tells the ARM where the ring buffer is; the player must be stopped. */
void adsp_player_configure(AdspPlayer *player, const AdspPlayerCells *cells, uint32_t state_cell);

/* Starts the player, or changes the output of a running one. */
void adsp_player_start(AdspPlayer *player, uint32_t output_channels);
void adsp_player_stop(AdspPlayer *player);

/* Drops the stream in the buffer when the current frame ends. */
void adsp_player_reset(AdspPlayer *player);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_player_pause(AdspPlayer *player);
void adsp_player_resume(AdspPlayer *player);
