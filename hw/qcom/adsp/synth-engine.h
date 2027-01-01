/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "synth-bank.h"

#define SYNTH_SEQUENCES 4
#define SYNTH_CHANNELS_PER_SEQUENCE 16
/* The channel number of an event for all the channels of its sequence. */
#define SYNTH_ALL_CHANNELS 0x10

enum SynthEvent {
    SYNTH_EVENT_NOTE_OFF = 0x80,
    SYNTH_EVENT_NOTE_ON = 0x90,
    SYNTH_EVENT_KEY_PRESSURE = 0xA0,
    SYNTH_EVENT_CONTROL_CHANGE = 0xB0,
    SYNTH_EVENT_PROGRAM_CHANGE = 0xC0,
    SYNTH_EVENT_CHANNEL_PRESSURE = 0xD0,
    SYNTH_EVENT_PITCH_BEND = 0xE0,
};

typedef struct SynthEngine SynthEngine;

/* Plays the events of up to four sequences with the instruments of @bank, which must stay valid. */
SynthEngine *synth_engine_new(const SynthBank *bank);
void synth_engine_free(SynthEngine *engine);
void synth_engine_reset(SynthEngine *engine);

/* One channel, which ignores the pan and the balance, or two. */
void synth_engine_set_output_channels(SynthEngine *engine, uint32_t channels);

void synth_engine_handle_event(
    SynthEngine *engine,
    enum SynthEvent event,
    uint8_t sequence,
    uint8_t channel,
    uint8_t data1,
    uint8_t data2
);

/* Drops the voices of a sequence and restores its channels, volume, balance and tuning. */
void synth_engine_reset_sequence(SynthEngine *engine, uint8_t sequence);

/* The volume of a sequence, 14 bits. */
void synth_engine_set_master_volume(SynthEngine *engine, uint8_t sequence, uint16_t volume);

/* Moves a sequence between the left (-64) and the right (64). */
void synth_engine_set_balance(SynthEngine *engine, uint8_t sequence, int balance);

/* Shifts all the notes of a sequence, 14 bits: 0x2000 is no shift, a semitone is 0x80. */
void synth_engine_set_tuning(SynthEngine *engine, uint8_t sequence, uint16_t tuning);

/* Adds @count frames at SYNTH_RATE_HZ to @mix, where 1 is the full scale. @count must be a multiple of 6. */
void synth_engine_render(SynthEngine *engine, float *mix, size_t count);
