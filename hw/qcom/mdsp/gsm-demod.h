/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-coding.h"
#include "hw/gsm/iq-bus.h"

#define GSM_QUARTERS_PER_SYMBOL 4
#define GSM_QUALITY_MAX 0x7FFF

/* The number of samples, four per symbol, that gsm_demod_burst() takes for one start position. */
#define GSM_DEMOD_BURST_SAMPLES (GSM_BURST_BITS * GSM_QUARTERS_PER_SYMBOL + 8)

/* gsm_tone_detector_put() finds a burst this number of symbols after its start. */
#define GSM_TONE_DETECTION_SYMBOLS 144

typedef struct GsmToneDetector GsmToneDetector;

/* Finds frequency correction bursts in samples taken once per symbol. Zero is the initial state. */
struct GsmToneDetector {
    IQSample previous;
    uint32_t tone_symbols;
};

/*
 * Adds the next sample. Returns true once per frequency correction burst, GSM_TONE_DETECTION_SYMBOLS after its start
 * with the accuracy of one symbol.
 */
bool gsm_tone_detector_put(GsmToneDetector *detector, IQSample sample);

typedef struct GsmTraining GsmTraining;

/* The bits of the training sequence in a burst. */
struct GsmTraining {
    size_t start;
    size_t count;
};

/*
 * Finds a burst by its training sequence, the bits @training of @reference, and demodulates it into @burst.
 * @samples: four samples per symbol, GSM_DEMOD_BURST_SAMPLES + @starts_count - 1 in total.
 * @starts_count: the number of start positions to try, one sample apart.
 * @start: the sample where the timeslot of the burst starts.
 *
 * Returns false if the training sequence is not there; @start and @burst are then the best guess.
 */
bool gsm_demod_burst(
    const IQSample *samples,
    size_t starts_count,
    const GSMBurst *reference,
    const GsmTraining *training,
    GSMBurst *burst,
    size_t *start
);

/*
 * Compares the soft bits of received bursts with the bits @expected that code the decoded block. The bits of other
 * blocks are GSM_SOFT_BIT_UNKNOWN in @expected. Returns 1 - 2 * BER, GSM_QUALITY_MAX without errors.
 */
uint16_t gsm_get_quality(
    const uint8_t received[][GSM_BURST_DATA_BITS],
    const uint8_t expected[][GSM_BURST_DATA_BITS],
    int bursts_count
);
