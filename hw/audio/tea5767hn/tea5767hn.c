/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/audio/audio-line.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TEA5767HN "tea5767hn"
OBJECT_DECLARE_SIMPLE_TYPE(Tea5767hn, TEA5767HN)

#define TEA5767HN_WRITE_REGS (TEA5767HN_WRITE_BYTE_5 + 1)

#define TEA5767HN_IF_HZ 225000
#define TEA5767HN_CLOCK_32K_REFERENCE_HZ 32768
#define TEA5767HN_CLOCK_13M_REFERENCE_HZ 50000

/* Datasheet Fig 3: one search step is 100 kHz, the level is valid 10 ms after tuning, then the IF count runs. */
#define TEA5767HN_SEARCH_STEP_HZ 100000
#define TEA5767HN_TUNING_NS (10 * SCALE_MS)
#define TEA5767HN_IF_COUNT_NS (15625 * SCALE_US)
#define TEA5767HN_IF_COUNT_RESOLUTION_HZ 4096

/* The modelled ether: one stereo station at every whole megahertz, each of them transmitting noise. */
#define TEA5767HN_STATION_SPACING_HZ 1000000
#define TEA5767HN_STATION_HALF_WIDTH_HZ 50000
#define TEA5767HN_STATION_LEVEL 12
#define TEA5767HN_NOISE_LEVEL 2
#define TEA5767HN_NOISE_PEAK 5675

#define TEA5767HN_AUDIO_RATE_HZ 48000
#define TEA5767HN_AUDIO_CHANNELS 2
#define TEA5767HN_AUDIO_PERIOD_MS 10
#define TEA5767HN_AUDIO_BUFFER_MS 60
#define TEA5767HN_AUDIO_PERIOD_FRAMES (TEA5767HN_AUDIO_RATE_HZ * TEA5767HN_AUDIO_PERIOD_MS / 1000)

enum Tea5767hnTuningState {
    TEA5767HN_TUNING_IDLE,
    TEA5767HN_TUNING_LEVEL,
    TEA5767HN_TUNING_IF_COUNT,
};

struct Tea5767hn {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    PowerInput vcca;
    PowerInput vccd;
    PowerInput vcc;
    DebugChannel dbg;
    AudioLineBus *audio_output;
    bool is_bus_enabled;

    uint8_t regs[TEA5767HN_WRITE_REGS];
    uint8_t byte_index;
    bool is_writing;

    QEMUTimer tuning_timer;
    enum Tea5767hnTuningState tuning_state;
    int64_t tuning_deadline_ns;
    int64_t frequency_hz;
    bool is_ready;
    bool is_band_limit;
    uint8_t level;
    uint8_t if_count;

    QEMUTimer audio_timer;
    int64_t audio_deadline_ns;
    uint32_t noise_state;
    bool is_audio_active;
};

static bool tea5767hn_is_standby(const Tea5767hn *s) {
    return s->regs[TEA5767HN_WRITE_BYTE_4] & TEA5767HN_WRITE_BYTE_4_STBY;
}

static int64_t tea5767hn_get_reference_hz(const Tea5767hn *s) {
    bool is_32k = s->regs[TEA5767HN_WRITE_BYTE_4] & TEA5767HN_WRITE_BYTE_4_XTAL;
    return is_32k ? TEA5767HN_CLOCK_32K_REFERENCE_HZ : TEA5767HN_CLOCK_13M_REFERENCE_HZ;
}

/* Datasheet Table 32 note 1: N = 4 * (fRF + fIF) / fref with high side injection, fRF - fIF with low side. */
static int64_t tea5767hn_get_injection_hz(const Tea5767hn *s) {
    bool is_high_side = s->regs[TEA5767HN_WRITE_BYTE_3] & TEA5767HN_WRITE_BYTE_3_HLSI;
    return is_high_side ? TEA5767HN_IF_HZ : -TEA5767HN_IF_HZ;
}

static int64_t tea5767hn_pll_to_frequency(const Tea5767hn *s, uint16_t pll) {
    return pll * tea5767hn_get_reference_hz(s) / 4 - tea5767hn_get_injection_hz(s);
}

static uint16_t tea5767hn_frequency_to_pll(const Tea5767hn *s, int64_t frequency_hz) {
    int64_t reference_hz = tea5767hn_get_reference_hz(s);
    return (4 * (frequency_hz + tea5767hn_get_injection_hz(s)) + reference_hz / 2) / reference_hz;
}

static bool tea5767hn_has_station(const Tea5767hn *s) {
    int64_t offset_hz = (s->frequency_hz + TEA5767HN_STATION_HALF_WIDTH_HZ) % TEA5767HN_STATION_SPACING_HZ;
    return offset_hz >= 0 && offset_hz < 2 * TEA5767HN_STATION_HALF_WIDTH_HZ;
}

static uint8_t tea5767hn_get_search_level(const Tea5767hn *s) {
    switch (s->regs[TEA5767HN_WRITE_BYTE_3] & TEA5767HN_WRITE_BYTE_3_SSL) {
        case TEA5767HN_WRITE_BYTE_3_SSL_LOW:
            return 5;
        case TEA5767HN_WRITE_BYTE_3_SSL_MID:
            return 7;
        case TEA5767HN_WRITE_BYTE_3_SSL_HIGH:
            return 10;
        default:
            return 0;
    }
}

static bool tea5767hn_is_outside_band(const Tea5767hn *s) {
    if (s->regs[TEA5767HN_WRITE_BYTE_4] & TEA5767HN_WRITE_BYTE_4_BL)
        return s->frequency_hz < 76000000 || s->frequency_hz > 91000000;
    return s->frequency_hz < 87500000 || s->frequency_hz > 108000000;
}

static void tea5767hn_schedule_tuning(Tea5767hn *s, enum Tea5767hnTuningState state, int64_t start_ns) {
    s->tuning_state = state;
    s->tuning_deadline_ns = start_ns + (state == TEA5767HN_TUNING_LEVEL ? TEA5767HN_TUNING_NS : TEA5767HN_IF_COUNT_NS);
    timer_mod_ns(&s->tuning_timer, s->tuning_deadline_ns);
}

static void tea5767hn_finish_tuning(Tea5767hn *s) {
    s->tuning_state = TEA5767HN_TUNING_IDLE;
    s->is_ready = true;
}

static void tea5767hn_handle_tuning(void *opaque) {
    Tea5767hn *s = opaque;
    bool is_search = s->regs[TEA5767HN_WRITE_BYTE_1] & TEA5767HN_WRITE_BYTE_1_SM;
    bool is_search_up = s->regs[TEA5767HN_WRITE_BYTE_3] & TEA5767HN_WRITE_BYTE_3_SUD;

    if (s->tuning_state == TEA5767HN_TUNING_LEVEL) {
        s->level = tea5767hn_has_station(s) ? TEA5767HN_STATION_LEVEL : TEA5767HN_NOISE_LEVEL;
        if (!is_search || s->level >= tea5767hn_get_search_level(s)) {
            tea5767hn_schedule_tuning(s, TEA5767HN_TUNING_IF_COUNT, s->tuning_deadline_ns);
            return;
        }
    } else {
        s->if_count = tea5767hn_has_station(s) ? TEA5767HN_IF_HZ / TEA5767HN_IF_COUNT_RESOLUTION_HZ : 0;
        if (!is_search || tea5767hn_has_station(s)) {
            tea5767hn_finish_tuning(s);
            return;
        }
    }

    s->frequency_hz += is_search_up ? TEA5767HN_SEARCH_STEP_HZ : -TEA5767HN_SEARCH_STEP_HZ;
    if (tea5767hn_is_outside_band(s)) {
        s->is_band_limit = true;
        tea5767hn_finish_tuning(s);
        return;
    }
    tea5767hn_schedule_tuning(s, TEA5767HN_TUNING_LEVEL, s->tuning_deadline_ns);
}

/* Datasheet Fig 3: the bus shows the previous level and IF count until the new ones are ready. */
static void tea5767hn_start_tuning(Tea5767hn *s) {
    uint16_t pll = ((s->regs[TEA5767HN_WRITE_BYTE_1] & TEA5767HN_WRITE_BYTE_1_PLL_13_08) << 8) |
        s->regs[TEA5767HN_WRITE_BYTE_2];

    s->frequency_hz = tea5767hn_pll_to_frequency(s, pll);
    s->is_ready = false;
    s->is_band_limit = false;
    if (tea5767hn_is_standby(s)) {
        s->tuning_state = TEA5767HN_TUNING_IDLE;
        timer_del(&s->tuning_timer);
        return;
    }
    tea5767hn_schedule_tuning(s, TEA5767HN_TUNING_LEVEL, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static int16_t tea5767hn_get_noise_sample(Tea5767hn *s) {
    s->noise_state ^= s->noise_state << 13;
    s->noise_state ^= s->noise_state >> 17;
    s->noise_state ^= s->noise_state << 5;
    return (int32_t) (s->noise_state % (2 * TEA5767HN_NOISE_PEAK + 1)) - TEA5767HN_NOISE_PEAK;
}

static void tea5767hn_handle_audio(void *opaque) {
    Tea5767hn *s = opaque;
    uint8_t control = s->regs[TEA5767HN_WRITE_BYTE_3];
    int16_t frames[TEA5767HN_AUDIO_PERIOD_FRAMES][TEA5767HN_AUDIO_CHANNELS];

    for (int i = 0; i < TEA5767HN_AUDIO_PERIOD_FRAMES; i++) {
        int16_t sample = tea5767hn_get_noise_sample(s);
        frames[i][0] = (control & TEA5767HN_WRITE_BYTE_3_ML) ? 0 : sample;
        frames[i][1] = (control & TEA5767HN_WRITE_BYTE_3_MR) ? 0 : sample;
    }
    audio_line_write(s->audio_output, 0, &frames[0][0], TEA5767HN_AUDIO_PERIOD_FRAMES);

    s->audio_deadline_ns += TEA5767HN_AUDIO_PERIOD_MS * SCALE_MS;
    timer_mod_ns(&s->audio_timer, s->audio_deadline_ns);
}

static void tea5767hn_update_audio(Tea5767hn *s) {
    static const AudioLineFormat format = {
        .sample_rate_hz = TEA5767HN_AUDIO_RATE_HZ,
        .channels = TEA5767HN_AUDIO_CHANNELS,
        .packet_ms = TEA5767HN_AUDIO_PERIOD_MS,
        .buffer_ms = TEA5767HN_AUDIO_BUFFER_MS,
    };
    bool is_active = !tea5767hn_is_standby(s) && !(s->regs[TEA5767HN_WRITE_BYTE_1] & TEA5767HN_WRITE_BYTE_1_MUTE);

    if (is_active == s->is_audio_active)
        return;
    s->is_audio_active = is_active;
    if (is_active) {
        audio_line_start(s->audio_output, 0, &format);
        s->audio_deadline_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + TEA5767HN_AUDIO_PERIOD_MS * SCALE_MS;
        timer_mod_ns(&s->audio_timer, s->audio_deadline_ns);
    } else {
        timer_del(&s->audio_timer);
        audio_line_stop(s->audio_output, 0);
    }
}

static uint8_t tea5767hn_read_reg(const Tea5767hn *s, uint8_t reg) {
    bool is_mono = s->regs[TEA5767HN_WRITE_BYTE_3] &
        (TEA5767HN_WRITE_BYTE_3_MS | TEA5767HN_WRITE_BYTE_3_MR | TEA5767HN_WRITE_BYTE_3_ML);
    uint16_t pll = tea5767hn_frequency_to_pll(s, s->frequency_hz);

    switch (reg) {
        case TEA5767HN_READ_BYTE_1:
            return (s->is_ready ? TEA5767HN_READ_BYTE_1_RF : 0) |
                (s->is_band_limit ? TEA5767HN_READ_BYTE_1_BLF : 0) |
                ((pll >> 8) & TEA5767HN_READ_BYTE_1_PLL_13_08);
        case TEA5767HN_READ_BYTE_2:
            return pll & TEA5767HN_READ_BYTE_2_PLL_07_00;
        case TEA5767HN_READ_BYTE_3:
            return (!is_mono && tea5767hn_has_station(s) ? TEA5767HN_READ_BYTE_3_STEREO : 0) | s->if_count;
        case TEA5767HN_READ_BYTE_4:
            return s->level << TEA5767HN_READ_BYTE_4_LEV_SHIFT;
        default:
            return 0;
    }
}

static bool tea5767hn_is_powered(const Tea5767hn *s) {
    return power_input_is_on(&s->vcca) && power_input_is_on(&s->vccd) && power_input_is_on(&s->vcc);
}

static int tea5767hn_event(I2CTarget *target, enum i2c_event event) {
    Tea5767hn *s = TEA5767HN(target);

    switch (event) {
        case I2C_START_SEND:
        case I2C_START_SEND_ASYNC:
        case I2C_START_RECV:
            if (!s->is_bus_enabled || !tea5767hn_is_powered(s))
                return -1;
            s->byte_index = 0;
            s->is_writing = event != I2C_START_RECV;
            break;
        case I2C_FINISH:
            if (s->is_writing && s->byte_index > 0) {
                tea5767hn_start_tuning(s);
                tea5767hn_update_audio(s);
            }
            s->is_writing = false;
            break;
        case I2C_NACK:
            break;
    }
    return 0;
}

static uint8_t tea5767hn_recv(I2CTarget *target) {
    Tea5767hn *s = TEA5767HN(target);
    uint8_t reg = MIN(TEA5767HN_READ_BYTE_1 + s->byte_index, TEA5767HN_READ_BYTE_5);
    uint8_t value = tea5767hn_read_reg(s, reg);

    DEBUG_IO_READ(&s->dbg, reg, 1, value);
    if (reg < TEA5767HN_READ_BYTE_5)
        s->byte_index++;
    return value;
}

static int tea5767hn_send(I2CTarget *target, uint8_t value) {
    Tea5767hn *s = TEA5767HN(target);

    if (s->byte_index >= TEA5767HN_WRITE_REGS)
        return 0;
    DEBUG_IO_WRITE(&s->dbg, s->byte_index, 1, value);
    s->regs[s->byte_index++] = value;
    return 0;
}

static void tea5767hn_handle_bus_enable(void *opaque, int _n, int level) {
    TEA5767HN(opaque)->is_bus_enabled = level == 1;
}

/* Datasheet section 8.1.2: the power-on reset sets the mute bit and clears the others. */
static void tea5767hn_reset_hold(Object *obj, ResetType _type) {
    Tea5767hn *s = TEA5767HN(obj);

    memset(s->regs, 0, sizeof(s->regs));
    s->regs[TEA5767HN_WRITE_BYTE_1] = TEA5767HN_WRITE_BYTE_1_MUTE;
    s->byte_index = 0;
    s->is_writing = false;

    timer_del(&s->tuning_timer);
    s->tuning_state = TEA5767HN_TUNING_IDLE;
    s->frequency_hz = tea5767hn_pll_to_frequency(s, 0);
    s->is_ready = false;
    s->is_band_limit = false;
    s->level = 0;
    s->if_count = 0;

    s->noise_state = 1;
    tea5767hn_update_audio(s);
}

/* TEA5767HN data sheet, limiting values and characteristics. */
static const PowerInputSpec tea5767hn_vcca = {
    .name = "VCCA",
    .min_mv = 2500,
    .max_mv = 5000,
    .absolute_max_mv = 8000,
};

static const PowerInputSpec tea5767hn_vccd = {
    .name = "VCCD",
    .min_mv = 2500,
    .max_mv = 5000,
    .absolute_max_mv = 5000,
};

static const PowerInputSpec tea5767hn_vcc = {
    .name = "VCC",
    .min_mv = 2500,
    .max_mv = 5000,
};

static void tea5767hn_handle_supply(PowerInput *input) {
    if (!power_input_is_on(input))
        tea5767hn_reset_hold(OBJECT(input->dev), RESET_TYPE_COLD);
}

static void tea5767hn_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&TEA5767HN(dev)->dbg, dev, &tea5767hn_debug_regs);
}

static void tea5767hn_init(Object *obj) {
    Tea5767hn *s = TEA5767HN(obj);
    DeviceState *dev = DEVICE(obj);

    timer_init_ns(&s->tuning_timer, QEMU_CLOCK_VIRTUAL, tea5767hn_handle_tuning, s);
    timer_init_ns(&s->audio_timer, QEMU_CLOCK_VIRTUAL, tea5767hn_handle_audio, s);
    s->audio_output = audio_line_bus_init(dev, "OUT");
    audio_line_bus_add_pins(s->audio_output, "VAFL", "VAFR");
    power_input_init(&s->vcca, dev, &tea5767hn_vcca, tea5767hn_handle_supply);
    power_input_init(&s->vccd, dev, &tea5767hn_vccd, tea5767hn_handle_supply);
    power_input_init(&s->vcc, dev, &tea5767hn_vcc, tea5767hn_handle_supply);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "CLOCK", "DATA");
    qdev_init_gpio_in_named(dev, tea5767hn_handle_bus_enable, "BUSENABLE", 1);
}

static void tea5767hn_finalize(Object *obj) {
    Tea5767hn *s = TEA5767HN(obj);

    timer_deinit(&s->tuning_timer);
    timer_deinit(&s->audio_timer);
    debug_channel_cleanup(&s->dbg);
}

static const Property tea5767hn_properties[] = {
    DEFINE_PROP_UINT32("addr", Tea5767hn, i2c_address, TEA5767HN_I2C_ADDR),
};

static void tea5767hn_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *target_class = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, tea5767hn_properties);
    RESETTABLE_CLASS(klass)->phases.hold = tea5767hn_reset_hold;
    dc->realize = tea5767hn_realize;
    target_class->event = tea5767hn_event;
    target_class->recv = tea5767hn_recv;
    target_class->send = tea5767hn_send;
}

static const TypeInfo tea5767hn_types[] = {
    {
        .name = TYPE_TEA5767HN,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Tea5767hn),
        .instance_init = tea5767hn_init,
        .instance_finalize = tea5767hn_finalize,
        .class_init = tea5767hn_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_I2C_TARGET },
            { NULL },
        },
    },
};

DEFINE_TYPES(tea5767hn_types)
