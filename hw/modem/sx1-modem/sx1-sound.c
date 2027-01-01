/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "sx1-sound.h"

#define SX1_SOUND_ASIC_ADDR 0x31
#define SX1_SOUND_LEVELS 10

/* The timers of the modem firmware count TDMA frames of 60/13 ms. */
#define SX1_SOUND_TDMA_FRAMES_NS(frames) ((frames) * 60LL * SCALE_MS / 13)
#define SX1_SOUND_MEDIA_OFF_DELAY_NS SX1_SOUND_TDMA_FRAMES_NS(866)
#define SX1_SOUND_PATH_OFF_DELAY_NS SX1_SOUND_TDMA_FRAMES_NS(65)
#define SX1_SOUND_VOICE_ENABLE_DELAY_NS SX1_SOUND_TDMA_FRAMES_NS(66)
#define SX1_SOUND_MEDIA_RESTORE_DELAY_NS SX1_SOUND_TDMA_FRAMES_NS(108)

/* A phone keeps the volume of the voice in its EEPROM; the modem firmware falls back to the middle level. */
#define SX1_SOUND_VOICE_LEVEL ((SX1_SOUND_LEVELS - 1) / 2)

/* System tone 2 of the modem firmware: 2500 Hz for 210 ms with a duty cycle of 50 %, counted at 812.5 kHz. */
#define SX1_SOUND_TONE_CLOCK_HZ 812500
#define SX1_SOUND_TONE_HZ 2500
#define SX1_SOUND_TONE_NS (210 * SCALE_MS)

#define SX1_SOUND_MUTE 0xB9
#define SX1_SOUND_RING_MUTE 0x39
/* A phone takes the ring volume from its EEPROM; this is the start-up value of the register. */
#define SX1_SOUND_RING_VOLUME 0x20
#define SX1_SOUND_UNK16_RESET 0x10

#define SX1_SOUND_AUDIO_CTRL_RING_EN BIT(5)
#define SX1_SOUND_AUDIO_POWER_UNK7 BIT(7)
#define SX1_SOUND_POWER_AFTER_AMPLIFIER_OFF 0x70
#define SX1_SOUND_DAC_CTRL_DAC_EN BIT(7)
#define SX1_SOUND_DAC_CTRL_RATE_SHIFT 3

enum Sx1SoundAsicReg {
    SX1_SOUND_ASIC_AUDIO_CTRL = 0x10,
    SX1_SOUND_ASIC_AUDIO_POWER = 0x11,
    SX1_SOUND_ASIC_DAC_CTRL = 0x12,
    SX1_SOUND_ASIC_MIX_13 = 0x13,
    SX1_SOUND_ASIC_MIX_14 = 0x14,
    SX1_SOUND_ASIC_MIX_15 = 0x15,
    SX1_SOUND_ASIC_UNK16 = 0x16,
    SX1_SOUND_ASIC_UNK18 = 0x18,
    SX1_SOUND_ASIC_VOLUME_MONO1 = 0x1A,
    SX1_SOUND_ASIC_VOLUME_MONO2 = 0x1B,
    SX1_SOUND_ASIC_VOLUME_STEREO1 = 0x1C,
    SX1_SOUND_ASIC_VOLUME_STEREO2 = 0x1D,
    SX1_SOUND_ASIC_VOLUME_RING = 0x1F,
};

/* The argument of SetAudioDevice. */
enum Sx1SoundDevice {
    SX1_SOUND_DEVICE_LOUDSPEAKER = 0,
    SX1_SOUND_DEVICE_BLUETOOTH_1F = 1,
    SX1_SOUND_DEVICE_BLUETOOTH_1E = 2,
    SX1_SOUND_DEVICE_HANDSET = 3,
    SX1_SOUND_DEVICE_HEADSET = 4,
    SX1_SOUND_DEVICE_HEADSET_05 = 5,
    SX1_SOUND_DEVICE_ACCESSORY = 6,
};

/* The first argument of DacOpenRing and DacOpenDefault. */
enum Sx1SoundRate {
    SX1_SOUND_RATE_12000 = 2,
    SX1_SOUND_RATE_16000 = 3,
};

typedef struct Sx1SoundProfile Sx1SoundProfile;

struct Sx1SoundProfile {
    uint8_t audio_ctrl;
    uint8_t audio_power;
    uint8_t dac_ctrl;
    uint8_t mix_13;
    uint8_t mix_14;
    uint8_t mix_15;
    uint8_t unk16;
    uint8_t unk18;
    uint8_t volume_mono1[SX1_SOUND_LEVELS];
    uint8_t volume_stereo1[SX1_SOUND_LEVELS];
};

/* The default audio profiles of the modem firmware; a phone may replace them from its EEPROM. */
static const Sx1SoundProfile sx1_sound_dac_loudspeaker_profile = {
    .audio_ctrl = 0x80,
    .audio_power = 0xC0,
    .dac_ctrl = 0x82,
    .mix_13 = 0x03,
    .unk16 = 0x10,
    .unk18 = 0x72,
    .volume_mono1 = { 0x9C, 0x99, 0x96, 0x93, 0x90, 0x8D, 0x8A, 0x88, 0x86, 0x84 },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

static const Sx1SoundProfile sx1_sound_dac_handset_profile = {
    .audio_ctrl = 0x80,
    .audio_power = 0xC0,
    .dac_ctrl = 0x80,
    .mix_15 = 0x05,
    .unk16 = 0x90,
    .unk18 = 0x72,
    .volume_mono1 = { 0x9E, 0x9C, 0x9B, 0x9A, 0x99, 0x98, 0x97, 0x96, 0x95, 0x94 },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

static const Sx1SoundProfile sx1_sound_dac_headset_profile = {
    .audio_power = 0xC0,
    .dac_ctrl = 0x80,
    .mix_15 = 0x18,
    .unk16 = 0x10,
    .unk18 = 0x72,
    .volume_mono1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
    .volume_stereo1 = { 0xAE, 0xAB, 0xA8, 0xA5, 0xA2, 0x9F, 0x9C, 0x99, 0x96, 0x93 },
};

/* A ring sounds in the headset and in the loudspeaker. */
static const Sx1SoundProfile sx1_sound_dac_ring_headset_profile = {
    .audio_ctrl = 0x80,
    .audio_power = 0xC0,
    .dac_ctrl = 0x82,
    .mix_13 = 0x03,
    .mix_15 = 0x88,
    .unk16 = 0x90,
    .unk18 = 0x72,
    .volume_mono1 = { 0x9C, 0x99, 0x96, 0x93, 0x90, 0x8D, 0x8A, 0x88, 0x86, 0x84 },
    .volume_stereo1 = { 0xB3, 0xB1, 0xAE, 0xAB, 0xA8, 0xA5, 0xA2, 0x9F, 0x9C, 0x99 },
};

static const Sx1SoundProfile sx1_sound_radio_loudspeaker_profile = {
    .audio_ctrl = 0x80,
    .mix_13 = 0x05,
    .unk16 = 0x20,
    .volume_mono1 = { 0x96, 0x94, 0x92, 0x90, 0x8E, 0x8C, 0x8A, 0x88, 0x87, 0x86 },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

static const Sx1SoundProfile sx1_sound_radio_headset_profile = {
    .audio_power = 0xC0,
    .mix_15 = 0x18,
    .volume_mono1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
    .volume_stereo1 = { 0xAA, 0xA7, 0xA4, 0xA1, 0x9E, 0x9B, 0x98, 0x95, 0x92, 0x8F },
};

static const Sx1SoundProfile sx1_sound_handset_profile = {
    .audio_ctrl = 0x80,
    .audio_power = 0x20,
    .mix_14 = 0x03,
    .volume_mono1 = { 0x9E, 0x9C, 0x9A, 0x99, 0x98, 0x97, 0x96, 0x95, 0x94, 0x93 },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

static const Sx1SoundProfile sx1_sound_loudspeaker_profile = {
    .audio_ctrl = 0x80,
    .audio_power = 0x20,
    .mix_14 = 0x03,
    .volume_mono1 = { 0x93, 0x92, 0x91, 0x90, 0x8F, 0x8E, 0x8D, 0x8C, 0x8B, 0x8A },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

static const Sx1SoundProfile sx1_sound_headset_profile = {
    .audio_power = 0xA0,
    .mix_14 = 0x18,
    .volume_mono1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
    .volume_stereo1 = { 0xA8, 0xA5, 0xA2, 0x9F, 0x9C, 0x99, 0x96, 0x93, 0x90, 0x8D },
};

static const Sx1SoundProfile sx1_sound_bluetooth_profile = {
    .audio_power = 0x20,
    .volume_mono1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
    .volume_stereo1 = { [0 ... SX1_SOUND_LEVELS - 1] = SX1_SOUND_MUTE },
};

/* The firmware keeps a copy of the registers and leaves out writes that change nothing. */
static void sx1_sound_write_asic(Sx1Sound *s, enum Sx1SoundAsicReg reg, uint8_t value) {
    if (s->asic_regs[reg] == value)
        return;
    s->asic_regs[reg] = value;

    if (i2c_start_send(s->i2c, SX1_SOUND_ASIC_ADDR)) {
        DEBUG_LOG(s->dbg, "Sound: no answer from the audio ASIC\n");
    } else {
        i2c_send(s->i2c, reg);
        i2c_send(s->i2c, value);
    }
    i2c_end_transfer(s->i2c);
}

static void sx1_sound_mute(Sx1Sound *s) {
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_MONO1, SX1_SOUND_MUTE);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_MONO2, SX1_SOUND_MUTE);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_STEREO1, SX1_SOUND_MUTE);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_STEREO2, SX1_SOUND_MUTE);
}

static uint8_t sx1_sound_get_dac_rate_range(uint8_t rate) {
    if (rate <= SX1_SOUND_RATE_12000)
        return 2;
    return rate == SX1_SOUND_RATE_16000 ? 1 : 0;
}

static bool sx1_sound_is_dac_open(const Sx1Sound *s) {
    switch (s->mode) {
        case SX1_SOUND_MODE_DAC_LOUDSPEAKER:
        case SX1_SOUND_MODE_DAC_HEADSET:
        case SX1_SOUND_MODE_DAC_RING_HEADSET:
        case SX1_SOUND_MODE_DAC_HANDSET:
            return true;
        default:
            return false;
    }
}

static bool sx1_sound_is_radio_open(const Sx1Sound *s) {
    return s->mode == SX1_SOUND_MODE_RADIO_LOUDSPEAKER || s->mode == SX1_SOUND_MODE_RADIO_HEADSET;
}

static bool sx1_sound_is_media_open(const Sx1Sound *s) {
    return sx1_sound_is_dac_open(s) || sx1_sound_is_radio_open(s);
}

static const Sx1SoundProfile *sx1_sound_get_profile(enum Sx1SoundMode mode) {
    switch (mode) {
        case SX1_SOUND_MODE_HANDSET:
            return &sx1_sound_handset_profile;
        case SX1_SOUND_MODE_HEADSET:
            return &sx1_sound_headset_profile;
        case SX1_SOUND_MODE_LOUDSPEAKER:
            return &sx1_sound_loudspeaker_profile;
        case SX1_SOUND_MODE_DAC_LOUDSPEAKER:
            return &sx1_sound_dac_loudspeaker_profile;
        case SX1_SOUND_MODE_DAC_HEADSET:
            return &sx1_sound_dac_headset_profile;
        case SX1_SOUND_MODE_DAC_RING_HEADSET:
            return &sx1_sound_dac_ring_headset_profile;
        case SX1_SOUND_MODE_DAC_HANDSET:
            return &sx1_sound_dac_handset_profile;
        case SX1_SOUND_MODE_RADIO_LOUDSPEAKER:
            return &sx1_sound_radio_loudspeaker_profile;
        case SX1_SOUND_MODE_RADIO_HEADSET:
            return &sx1_sound_radio_headset_profile;
        case SX1_SOUND_MODE_BLUETOOTH_1E:
        case SX1_SOUND_MODE_BLUETOOTH_1F:
            return &sx1_sound_bluetooth_profile;
    }
    g_assert_not_reached();
}

static void sx1_sound_start_route_timer(Sx1Sound *s, enum Sx1SoundRouteStep step, int64_t delay_ns) {
    s->route_step = step;
    timer_mod_ns(&s->route_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void sx1_sound_write_enables(Sx1Sound *s, const Sx1SoundProfile *profile) {
    uint8_t ring_enable = s->asic_regs[SX1_SOUND_ASIC_AUDIO_CTRL] & SX1_SOUND_AUDIO_CTRL_RING_EN;

    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_CTRL, profile->audio_ctrl | ring_enable);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_POWER, profile->audio_power);
}

static void sx1_sound_write_path(Sx1Sound *s, const Sx1SoundProfile *profile, uint8_t level) {
    uint8_t dac_ctrl = profile->dac_ctrl;

    if (dac_ctrl & SX1_SOUND_DAC_CTRL_DAC_EN)
        dac_ctrl |= sx1_sound_get_dac_rate_range(s->rate) << SX1_SOUND_DAC_CTRL_RATE_SHIFT;
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_15, profile->mix_15);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_14, profile->mix_14);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_13, profile->mix_13);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_UNK16, profile->unk16);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_DAC_CTRL, dac_ctrl);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_UNK18, profile->unk18);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_MONO1, profile->volume_mono1[level]);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_MONO2, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_STEREO1, profile->volume_stereo1[level]);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_STEREO2, 0);
}

static void sx1_sound_apply_media_mode(Sx1Sound *s, enum Sx1SoundMode mode) {
    const Sx1SoundProfile *profile = sx1_sound_get_profile(mode);

    timer_del(&s->route_timer);
    if (s->mode != mode)
        sx1_sound_mute(s);
    s->mode = mode;
    sx1_sound_write_enables(s, profile);
    sx1_sound_write_path(s, profile, s->level);
}

/* The voice path of the DSP comes up in two steps: the amplifiers follow the mixers. */
static void sx1_sound_apply_voice_mode(Sx1Sound *s) {
    const Sx1SoundProfile *profile = sx1_sound_get_profile(s->mode);

    if (!(s->asic_regs[SX1_SOUND_ASIC_AUDIO_POWER] & SX1_SOUND_AUDIO_POWER_UNK7))
        sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_POWER, profile->audio_power & SX1_SOUND_AUDIO_POWER_UNK7);
    sx1_sound_write_path(s, profile, SX1_SOUND_VOICE_LEVEL);
    sx1_sound_start_route_timer(s, SX1_SOUND_ROUTE_STEP_ENABLE_VOICE, SX1_SOUND_VOICE_ENABLE_DELAY_NS);
}

static void sx1_sound_set_voice_mode(Sx1Sound *s, enum Sx1SoundMode mode) {
    s->mode = mode;
    if (s->is_voice_on)
        sx1_sound_apply_voice_mode(s);
}

static void sx1_sound_disable_amplifier(Sx1Sound *s) {
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_POWER,
        s->asic_regs[SX1_SOUND_ASIC_AUDIO_POWER] & SX1_SOUND_POWER_AFTER_AMPLIFIER_OFF);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_CTRL,
        s->asic_regs[SX1_SOUND_ASIC_AUDIO_CTRL] & SX1_SOUND_AUDIO_CTRL_RING_EN);
}

static void sx1_sound_disable_path(Sx1Sound *s) {
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_POWER, 0);
    sx1_sound_mute(s);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_15, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_14, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_MIX_13, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_DAC_CTRL, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_UNK18, 0);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_UNK16, 0);
}

static void sx1_sound_handle_route_timer(void *opaque) {
    Sx1Sound *s = opaque;

    switch (s->route_step) {
        case SX1_SOUND_ROUTE_STEP_ENABLE_VOICE:
            sx1_sound_write_enables(s, sx1_sound_get_profile(s->mode));
            break;
        case SX1_SOUND_ROUTE_STEP_DISABLE_AMPLIFIER:
            sx1_sound_disable_amplifier(s);
            sx1_sound_start_route_timer(s, SX1_SOUND_ROUTE_STEP_DISABLE_PATH, SX1_SOUND_PATH_OFF_DELAY_NS);
            break;
        case SX1_SOUND_ROUTE_STEP_DISABLE_PATH:
            sx1_sound_disable_path(s);
            break;
        case SX1_SOUND_ROUTE_STEP_RESTORE_MEDIA:
            sx1_sound_apply_media_mode(s, s->mode);
            break;
    }
}

static void sx1_sound_set_level(Sx1Sound *s, uint8_t level) {
    if (level >= SX1_SOUND_LEVELS) {
        DEBUG_GUEST_ERROR(s->dbg, "Sound: volume level %u\n", level);
        level = SX1_SOUND_LEVELS - 1;
    }
    s->level = level;
}

void sx1_sound_set_volume(Sx1Sound *s, uint8_t level) {
    if (!sx1_sound_is_media_open(s))
        return;
    sx1_sound_set_level(s, level);
    sx1_sound_apply_media_mode(s, s->mode);
}

static void sx1_sound_set_accessory_mode(Sx1Sound *s, enum Sx1SoundMode mode) {
    s->accessory_mode = mode;
    if (!sx1_sound_is_media_open(s)) {
        sx1_sound_set_voice_mode(s, mode);
    } else if (sx1_sound_is_radio_open(s)) {
        sx1_sound_apply_media_mode(s,
            mode == SX1_SOUND_MODE_HEADSET ? SX1_SOUND_MODE_RADIO_HEADSET : SX1_SOUND_MODE_RADIO_LOUDSPEAKER);
    } else if (mode == SX1_SOUND_MODE_HEADSET) {
        sx1_sound_apply_media_mode(s, s->is_ring ? SX1_SOUND_MODE_DAC_RING_HEADSET : SX1_SOUND_MODE_DAC_HEADSET);
    } else if (mode == SX1_SOUND_MODE_HANDSET) {
        sx1_sound_apply_media_mode(s, SX1_SOUND_MODE_DAC_HANDSET);
    } else {
        sx1_sound_apply_media_mode(s, SX1_SOUND_MODE_DAC_LOUDSPEAKER);
    }
}

void sx1_sound_set_device(Sx1Sound *s, uint8_t device) {
    switch (device) {
        case SX1_SOUND_DEVICE_LOUDSPEAKER:
            if (sx1_sound_is_dac_open(s)) {
                sx1_sound_apply_media_mode(s, SX1_SOUND_MODE_DAC_LOUDSPEAKER);
            } else if (sx1_sound_is_radio_open(s)) {
                sx1_sound_apply_media_mode(s, SX1_SOUND_MODE_RADIO_LOUDSPEAKER);
            } else {
                sx1_sound_set_voice_mode(s, SX1_SOUND_MODE_LOUDSPEAKER);
            }
            break;

        case SX1_SOUND_DEVICE_BLUETOOTH_1F:
            sx1_sound_set_accessory_mode(s, SX1_SOUND_MODE_BLUETOOTH_1F);
            break;

        case SX1_SOUND_DEVICE_BLUETOOTH_1E:
            sx1_sound_set_accessory_mode(s, SX1_SOUND_MODE_BLUETOOTH_1E);
            break;

        case SX1_SOUND_DEVICE_HANDSET:
            sx1_sound_set_accessory_mode(s, SX1_SOUND_MODE_HANDSET);
            break;

        case SX1_SOUND_DEVICE_HEADSET:
            if (s->is_headset_connected) {
                sx1_sound_set_accessory_mode(s, SX1_SOUND_MODE_HEADSET);
            } else {
                DEBUG_LOG(s->dbg, "Sound: the headset is not connected\n");
            }
            break;

        case SX1_SOUND_DEVICE_HEADSET_05:
        case SX1_SOUND_DEVICE_ACCESSORY:
            DEBUG_LOG(s->dbg, "Sound: device %u is not connected\n", device);
            break;

        default:
            DEBUG_GUEST_ERROR(s->dbg, "Sound: device %u\n", device);
            break;
    }
}

static enum Sx1SoundMode sx1_sound_select_dac_mode(enum Sx1SoundMode mode, bool is_ring) {
    switch (mode) {
        case SX1_SOUND_MODE_HANDSET:
            return is_ring ? SX1_SOUND_MODE_DAC_LOUDSPEAKER : SX1_SOUND_MODE_DAC_HANDSET;
        case SX1_SOUND_MODE_HEADSET:
        case SX1_SOUND_MODE_DAC_HEADSET:
        case SX1_SOUND_MODE_DAC_RING_HEADSET:
            return is_ring ? SX1_SOUND_MODE_DAC_RING_HEADSET : SX1_SOUND_MODE_DAC_HEADSET;
        case SX1_SOUND_MODE_DAC_HANDSET:
            return SX1_SOUND_MODE_DAC_HANDSET;
        default:
            return SX1_SOUND_MODE_DAC_LOUDSPEAKER;
    }
}

void sx1_sound_open_dac(Sx1Sound *s, uint8_t rate, uint8_t level, bool is_ring) {
    if (sx1_sound_is_radio_open(s))
        s->accessory_mode = s->mode;
    s->rate = rate;
    s->is_ring = is_ring;
    sx1_sound_set_level(s, level);
    sx1_sound_apply_media_mode(s, sx1_sound_select_dac_mode(s->mode, is_ring));
}

/* The loudspeaker that SetAudioDevice selected lasts until the DAC or radio closes; then the accessory mode is back. */
static void sx1_sound_leave_media_mode(Sx1Sound *s) {
    sx1_sound_mute(s);
    if (s->mode == SX1_SOUND_MODE_RADIO_LOUDSPEAKER)
        sx1_sound_disable_amplifier(s);
    sx1_sound_start_route_timer(s, SX1_SOUND_ROUTE_STEP_DISABLE_AMPLIFIER, SX1_SOUND_MEDIA_OFF_DELAY_NS);
    sx1_sound_set_voice_mode(s, s->accessory_mode);
}

void sx1_sound_close_dac(Sx1Sound *s) {
    if (sx1_sound_is_dac_open(s))
        sx1_sound_leave_media_mode(s);
}

void sx1_sound_open_radio(Sx1Sound *s, uint8_t level) {
    enum Sx1SoundMode mode = s->mode;

    if (!sx1_sound_is_radio_open(s)) {
        if (s->mode != SX1_SOUND_MODE_LOUDSPEAKER)
            s->accessory_mode = s->mode;
        mode = s->mode == SX1_SOUND_MODE_HEADSET ? SX1_SOUND_MODE_RADIO_HEADSET : SX1_SOUND_MODE_RADIO_LOUDSPEAKER;
    }
    sx1_sound_set_level(s, level);
    sx1_sound_apply_media_mode(s, mode);
}

void sx1_sound_close_radio(Sx1Sound *s) {
    if (sx1_sound_is_radio_open(s))
        sx1_sound_leave_media_mode(s);
}

/* An open DAC or radio already holds the ASIC. */
void sx1_sound_open_voice(Sx1Sound *s) {
    s->is_voice_on = true;
    if (!sx1_sound_is_media_open(s))
        sx1_sound_apply_voice_mode(s);
}

/* The end of the voice path also silences an open DAC or radio for a moment. */
void sx1_sound_close_voice(Sx1Sound *s) {
    if (!s->is_voice_on)
        return;
    s->is_voice_on = false;
    sx1_sound_mute(s);
    sx1_sound_disable_amplifier(s);
    if (sx1_sound_is_media_open(s)) {
        sx1_sound_start_route_timer(s, SX1_SOUND_ROUTE_STEP_RESTORE_MEDIA, SX1_SOUND_MEDIA_RESTORE_DELAY_NS);
    } else {
        sx1_sound_start_route_timer(s, SX1_SOUND_ROUTE_STEP_DISABLE_PATH, SX1_SOUND_PATH_OFF_DELAY_NS);
    }
}

static void sx1_sound_stop_ring_output(Sx1Sound *s) {
    static const PWMSignal low = { 0 };

    pwm_bus_set(s->ring, &low, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void sx1_sound_stop_tone(void *opaque) {
    Sx1Sound *s = opaque;

    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_RING, SX1_SOUND_RING_MUTE);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_CTRL,
        s->asic_regs[SX1_SOUND_ASIC_AUDIO_CTRL] & ~SX1_SOUND_AUDIO_CTRL_RING_EN);
    sx1_sound_stop_ring_output(s);
}

void sx1_sound_play_tone(Sx1Sound *s) {
    const uint32_t period = SX1_SOUND_TONE_CLOCK_HZ / SX1_SOUND_TONE_HZ;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    PWMSignal tone = {
        .epoch_ns = now,
        .clock_hz = SX1_SOUND_TONE_CLOCK_HZ,
        .rise_ticks = period - (period / 2),
        .high_ticks = period / 2,
        .period_ticks = period,
    };

    pwm_bus_set(s->ring, &tone, now);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_VOLUME_RING, SX1_SOUND_RING_VOLUME);
    sx1_sound_write_asic(s, SX1_SOUND_ASIC_AUDIO_CTRL,
        s->asic_regs[SX1_SOUND_ASIC_AUDIO_CTRL] | SX1_SOUND_AUDIO_CTRL_RING_EN);
    timer_mod_ns(&s->tone_timer, now + SX1_SOUND_TONE_NS);
}

void sx1_sound_reset(Sx1Sound *s) {
    timer_del(&s->route_timer);
    timer_del(&s->tone_timer);
    sx1_sound_stop_ring_output(s);
    memset(s->asic_regs, 0, sizeof(s->asic_regs));
    s->asic_regs[SX1_SOUND_ASIC_UNK16] = SX1_SOUND_UNK16_RESET;
    s->mode = SX1_SOUND_MODE_HANDSET;
    s->accessory_mode = SX1_SOUND_MODE_HANDSET;
    s->rate = 0;
    s->level = 0;
    s->is_ring = false;
    s->is_voice_on = false;
}

void sx1_sound_init(Sx1Sound *s, DeviceState *dev, const DebugChannel *dbg) {
    static const char *const i2c_lines[I2C_PINS] = {
        [I2C_PIN_SCL] = "SCL",
        [I2C_PIN_SDA] = "SDA",
    };

    s->dbg = dbg;
    s->i2c = i2c_init_bus(dev, "I2C");
    for (size_t i = 0; i < I2C_PINS; i++)
        qdev_init_gpio_out_named(dev, &s->i2c_pins[i], i2c_lines[i], 1);
    pin_group_add_bus(dev, "I2C", &i2c_pin_protocol, i2c_lines, BUS(s->i2c));
    s->ring = pwm_bus_init(dev, "RINGIN", NULL);
    pwm_bus_add_pin(s->ring);
    timer_init_ns(&s->route_timer, QEMU_CLOCK_VIRTUAL, sx1_sound_handle_route_timer, s);
    timer_init_ns(&s->tone_timer, QEMU_CLOCK_VIRTUAL, sx1_sound_stop_tone, s);
}

void sx1_sound_finalize(Sx1Sound *s) {
    timer_deinit(&s->route_timer);
    timer_deinit(&s->tone_timer);
}
