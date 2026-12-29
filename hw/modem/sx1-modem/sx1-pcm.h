/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/ssi/ssi-port.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define SX1_PCM_BLOCK_FRAMES 160

enum Sx1PcmState {
    SX1_PCM_STATE_IDLE,
    SX1_PCM_STATE_RECORD,
    SX1_PCM_STATE_PLAY,
    SX1_PCM_STATE_PLAY_CLOSING,
};

/* The argument of PcmPlay: where the DSP mixes the played samples. */
enum Sx1PcmRoute {
    SX1_PCM_ROUTE_BOTH = 0,
    SX1_PCM_ROUTE_DOWNLINK = 1,
    SX1_PCM_ROUTE_UPLINK = 2,
};

typedef struct Sx1Pcm Sx1Pcm;

/*
 * The PCM stream between the application processor and the DSP of the SX1 modem. The application processor clocks one
 * block of 16-bit words through the SSC, a slave, after each rising edge of PCM_SYNC.
 */
struct Sx1Pcm {
    const DebugChannel *dbg;
    SSITargetPort ssc;
    qemu_irq sync;
    AudioInputBus *microphone;
    AudioLineBus *voice;
    QEMUTimer block_timer;
    int64_t block_ns;
    void (*handle_closed)(void *opaque);
    void *opaque;
    enum Sx1PcmState state;
    enum Sx1PcmRoute route;
    bool is_dsp_running;
    uint32_t closing_blocks;
    int16_t block[SX1_PCM_BLOCK_FRAMES];
    uint32_t position;
};

void sx1_pcm_init(
    Sx1Pcm *s,
    DeviceState *dev,
    const DebugChannel *dbg,
    void (*handle_closed)(void *opaque),
    void *opaque
);
void sx1_pcm_finalize(Sx1Pcm *s);
void sx1_pcm_reset(Sx1Pcm *s);
bool sx1_pcm_record(Sx1Pcm *s);
bool sx1_pcm_play(Sx1Pcm *s, uint8_t route);
void sx1_pcm_close(Sx1Pcm *s);
uint16_t sx1_pcm_transfer(Sx1Pcm *s, uint16_t value);
