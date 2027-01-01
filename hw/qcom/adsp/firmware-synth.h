/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "adsp.h"
#include "firmware-sampler.h"
#include "synth-bank.h"

typedef struct AdspSynth AdspSynth;
typedef struct AdspSynthCells AdspSynthCells;

/* The packet cell has the number of the MIDI events that follow it. */
struct AdspSynthCells {
    uint32_t packet_cell;
    uint32_t midi_volume_cell;
    uint32_t output_volume_cell;
    uint32_t output_pan_cell;
    SynthBankLayout bank;
    AdspSamplerCells sampler;
};

/* The programs with the MIDI synthesizer: the ARM leaves packets of events in the shared memory, the DSP plays them. */
AdspSynth *adsp_synth_new(QcomAdsp *dsp);
void adsp_synth_free(AdspSynth *synth);

/* Takes the cells of the loaded program; the synthesizer must be stopped. */
void adsp_synth_configure(AdspSynth *synth, const AdspSynthCells *cells);

/* Starts the synthesizer, or changes the output of a running one. */
void adsp_synth_start(AdspSynth *synth, uint32_t output_channels);
void adsp_synth_stop(AdspSynth *synth);

/* The clock of the DSP: pause when it stops, resume when it runs again. */
void adsp_synth_pause(AdspSynth *synth);
void adsp_synth_resume(AdspSynth *synth);
