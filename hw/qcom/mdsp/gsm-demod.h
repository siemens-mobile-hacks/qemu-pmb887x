/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-network.h"
#include "hw/gsm/iq-bus.h"

#define GSM_QUARTERS_PER_SYMBOL 4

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

/*
 * Finds a burst by its training sequence, the bits from @training_start on of @reference, and demodulates it into
 * @burst.
 * @samples: four samples per symbol, GSM_DEMOD_BURST_SAMPLES + @starts_count - 1 in total.
 * @starts_count: the number of start positions to try, one sample apart.
 *
 * Returns the sample where the timeslot of the burst starts.
 */
size_t gsm_demod_burst(
    const IQSample *samples,
    size_t starts_count,
    const GSMBurst *reference,
    size_t training_start,
    size_t training_bits,
    GSMBurst *burst
);
