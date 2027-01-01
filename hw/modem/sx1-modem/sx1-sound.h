/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/i2c/i2c.h"
#include "hw/timer/pwm-bus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define SX1_SOUND_ASIC_REGS 0x20

/* The audio modes of the modem firmware that the sound commands reach without an accessory or with a headset. */
enum Sx1SoundMode {
    SX1_SOUND_MODE_HANDSET = 0x01,
    SX1_SOUND_MODE_HEADSET = 0x0C,
    SX1_SOUND_MODE_LOUDSPEAKER = 0x0D,
    SX1_SOUND_MODE_DAC_LOUDSPEAKER = 0x14,
    SX1_SOUND_MODE_DAC_HEADSET = 0x15,
    SX1_SOUND_MODE_DAC_RING_HEADSET = 0x16,
    SX1_SOUND_MODE_DAC_HANDSET = 0x18,
    SX1_SOUND_MODE_RADIO_LOUDSPEAKER = 0x1C,
    SX1_SOUND_MODE_RADIO_HEADSET = 0x1D,
    SX1_SOUND_MODE_BLUETOOTH_1E = 0x1E,
    SX1_SOUND_MODE_BLUETOOTH_1F = 0x1F,
};

/* What the route timer does when it expires. */
enum Sx1SoundRouteStep {
    SX1_SOUND_ROUTE_STEP_ENABLE_VOICE,
    SX1_SOUND_ROUTE_STEP_DISABLE_AMPLIFIER,
    SX1_SOUND_ROUTE_STEP_DISABLE_PATH,
    SX1_SOUND_ROUTE_STEP_RESTORE_MEDIA,
};

typedef struct Sx1Sound Sx1Sound;

/* The sound control of the SX1 modem: it switches the paths and the volume of the power supply ASIC over I2C. */
struct Sx1Sound {
    const DebugChannel *dbg;
    I2CBus *i2c;
    qemu_irq i2c_pins[I2C_PINS];
    PWMBus *ring;
    QEMUTimer route_timer;
    enum Sx1SoundRouteStep route_step;
    QEMUTimer tone_timer;
    uint8_t asic_regs[SX1_SOUND_ASIC_REGS];
    enum Sx1SoundMode mode;
    enum Sx1SoundMode accessory_mode;
    uint8_t rate;
    uint8_t level;
    bool is_ring;
    bool is_headset_connected;
    bool is_voice_on;
};

void sx1_sound_init(Sx1Sound *s, DeviceState *dev, const DebugChannel *dbg);
void sx1_sound_finalize(Sx1Sound *s);
void sx1_sound_reset(Sx1Sound *s);
void sx1_sound_set_volume(Sx1Sound *s, uint8_t level);
void sx1_sound_set_device(Sx1Sound *s, uint8_t device);
void sx1_sound_open_dac(Sx1Sound *s, uint8_t rate, uint8_t level, bool is_ring);
void sx1_sound_close_dac(Sx1Sound *s);
void sx1_sound_open_radio(Sx1Sound *s, uint8_t level);
void sx1_sound_close_radio(Sx1Sound *s);
void sx1_sound_open_voice(Sx1Sound *s);
void sx1_sound_close_voice(Sx1Sound *s);
void sx1_sound_play_tone(Sx1Sound *s);
