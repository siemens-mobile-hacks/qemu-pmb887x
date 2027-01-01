/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/audio/audio-router.h"
#include "hw/audio/i2s.h"
#include "hw/audio/pwm-audio-input.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "migration/vmstate.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_D0950 "d0950"
OBJECT_DECLARE_SIMPLE_TYPE(D0950State, D0950)

#define D0950_WDOG_MIN_NS (360LL * SCALE_MS)
#define D0950_WDOG_PERIOD_NS (2860LL * SCALE_MS)

#define D0950_SUPPLY_OHMS 0.1

#define D0950_CHARGER_MIN_MV 6400
#define D0950_USB_MIN_MV 3600
#define D0950_USB_MAX_MV 5400
/* Measured on hardware, the same with and without a charger. */
#define D0950_CHARGE_MEASUREMENT_NS (164LL * SCALE_MS)

#define D0950_REGS 0x20
/* Measured on hardware after power-on. */
#define D0950_IDENTIFICATION_RESET_VALUE 0x91
#define D0950_UNK07_RESET_VALUE 0x95
#define D0950_UNK09_RESET_VALUE 0x08
#define D0950_AUDIO_BUFFER_MS 60
#define D0950_I2S_CHUNK_FRAMES 256
/* The volume registers attenuate in steps of about 1.5 dB from 0 dB at code 0x0E; code 0x39 mutes. */
#define D0950_ATT_STEP_MB 150
#define D0950_ATT_UNITY 0x0E
#define D0950_ATT_MUTE 0x39
/* Unverified: the mono amplifier gets the sum of both I2S words, as in the D1094XX. The mono input carries the half. */
#define D0950_MONO_SUM_GAIN_MB 602

enum D0950Input {
    D0950_INPUT_DAC_MONO,
    D0950_INPUT_DAC_STEREO,
    D0950_INPUT_AUDI_B,
    D0950_INPUT_AUDI_C,
    D0950_INPUT_RING_IN,
    D0950_INPUTS,
};

enum D0950Output {
    D0950_OUTPUT_MONO,
    D0950_OUTPUT_STEREO,
    D0950_OUTPUTS,
};

enum D0950IrqGroup {
    D0950_IRQ_GROUP_1,
    D0950_IRQ_GROUP_2,
    D0950_IRQ_GROUPS,
};

typedef struct D0950Regulator D0950Regulator;

struct D0950Regulator {
    const char *name;
    uint32_t millivolts;
};

/* The registers of the regulators VREGSIM, VREGA, VREGRF1, VREGRF2 and VLPREG are not known. */
static const D0950Regulator d0950_regulators[] = {
    { "VREG1", 2900 },
    { "VREG2", 1820 },
    { "VREG3", 2650 },
};

/* The charge current is not modelled. */
struct D0950State {
    SysBusDevice parent_obj;

    DebugChannel dbg;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    uint8_t regs[D0950_REGS];
    uint8_t reg;
    bool is_reg_selected;

    I2SSinkPort i2s_port;
    bool is_i2s_running;
    AudioRouterInput audi_b;
    AudioRouterInput audi_c;
    PWMAudioInput ring_in;
    AudioLineBus *outputs[D0950_OUTPUTS];
    AudioRouter router;

    QEMUTimer watchdog;
    int64_t watchdog_edge_ns;
    bool watchdog_level;
    qemu_irq reset2_n;
    PowerOutput supplies[ARRAY_SIZE(d0950_regulators)];

    uint32_t charger_mv;
    QEMUTimer charge_measurement;
    bool is_charge_measured;
    uint8_t irq_status[D0950_IRQ_GROUPS];
    uint8_t irq_events[D0950_IRQ_GROUPS];
    bool is_irq_status_read[D0950_IRQ_GROUPS];
    qemu_irq twi_int;
};

static void d0950_set_supplies(D0950State *s, bool is_on) {
    for (size_t i = 0; i < ARRAY_SIZE(s->supplies); i++)
        power_output_set(&s->supplies[i], is_on ? d0950_regulators[i].millivolts : 0);
}

static void d0950_power_off(D0950State *s, const char *reason) {
    timer_del(&s->watchdog);
    DEBUG_LOG(&s->dbg, "power-off, watchdog edge is %s\n", reason);
    d0950_set_supplies(s, false);
    qemu_irq_lower(s->reset2_n);
}

static void d0950_watchdog_expire(void *opaque) {
    d0950_power_off(opaque, "late");
}

/* The first rising edge starts the watchdog. */
static void d0950_watchdog_input(void *opaque, int _n, int level) {
    D0950State *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool is_running = timer_pending(&s->watchdog);

    if (s->watchdog_level == (level != 0))
        return;
    s->watchdog_level = level != 0;
    if (!is_running && !s->watchdog_level)
        return;
    if (is_running && now >= timer_expire_time_ns(&s->watchdog)) {
        d0950_power_off(s, "late");
        return;
    }
    if (is_running && now - s->watchdog_edge_ns < D0950_WDOG_MIN_NS) {
        d0950_power_off(s, "early");
        return;
    }

    s->watchdog_edge_ns = now;
    timer_mod_ns(&s->watchdog, now + D0950_WDOG_PERIOD_NS);
}

static void d0950_update_twi_int(D0950State *s) {
    qemu_set_irq(s->twi_int, s->irq_events[D0950_IRQ_GROUP_1] || s->irq_events[D0950_IRQ_GROUP_2]);
}

/* The status holds the state of the first event until it is read. A masked source has no events. */
static void d0950_update_irq_group(D0950State *s, enum D0950IrqGroup group, uint8_t state, uint8_t mask) {
    uint8_t held = s->irq_events[group] & ~mask;
    uint8_t changed = (s->irq_status[group] ^ state) & ~held;
    /* Measured: after power-on there are no events until both status registers were read. */
    bool is_enabled = s->is_irq_status_read[D0950_IRQ_GROUP_1] && s->is_irq_status_read[D0950_IRQ_GROUP_2];

    s->irq_status[group] ^= changed;
    s->irq_events[group] = held | (is_enabled ? changed & ~mask : 0);
}

static void d0950_update_irqs(D0950State *s) {
    bool is_charger = s->charger_mv > D0950_CHARGER_MIN_MV;
    bool is_usb = s->charger_mv >= D0950_USB_MIN_MV && s->charger_mv <= D0950_USB_MAX_MV;
    uint8_t group_1 = (is_charger ? D0950_IRQ_STATUS_1_CHARGER : 0) |
        (s->is_charge_measured ? D0950_IRQ_STATUS_1_CHARGE_MEASURED : 0);
    uint8_t group_2 = is_usb ? D0950_IRQ_STATUS_2_USB_PRESENT : 0;

    d0950_update_irq_group(s, D0950_IRQ_GROUP_1, group_1, s->regs[D0950_IRQ_MASK_1]);
    d0950_update_irq_group(s, D0950_IRQ_GROUP_2, group_2, s->regs[D0950_IRQ_MASK_2]);
    d0950_update_twi_int(s);
}

static uint8_t d0950_read_irq_status(D0950State *s, enum D0950IrqGroup group) {
    uint8_t status = s->irq_status[group];

    s->is_irq_status_read[group] = true;
    s->irq_events[group] = 0;
    d0950_update_twi_int(s);
    if (group == D0950_IRQ_GROUP_1) {
        s->irq_status[group] &= ~D0950_IRQ_STATUS_1_CHARGE_MEASURED;
        s->is_charge_measured = false;
    }
    d0950_update_irqs(s);
    return status;
}

/* No charge current flows in the model, so the result is always zero. */
static void d0950_finish_charge_measurement(void *opaque) {
    D0950State *s = opaque;

    s->regs[D0950_CHARGE_STATUS] = 0;
    s->is_charge_measured = true;
    d0950_update_irqs(s);
}

static void d0950_get_charger_mv(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    visit_type_uint32(v, name, &D0950(obj)->charger_mv, errp);
}

static void d0950_set_charger_mv(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    D0950State *s = D0950(obj);

    if (visit_type_uint32(v, name, &s->charger_mv, errp))
        d0950_update_irqs(s);
}

static int d0950_get_gain_mb(const D0950State *s, uint8_t reg) {
    return (D0950_ATT_UNITY - (s->regs[reg] & D0950_VOLUME_MONO1_ATT)) * D0950_ATT_STEP_MB;
}

static bool d0950_is_muted(const D0950State *s, uint8_t reg) {
    return (s->regs[reg] & D0950_VOLUME_MONO1_ATT) >= D0950_ATT_MUTE;
}

/* Inferred, not measured: MIX_15 routes the DAC while it is enabled and AUDI_C otherwise. RING_IN needs no MONO_EN. */
static void d0950_update_routes(D0950State *s) {
    uint8_t mix_13 = s->regs[D0950_MIX_13];
    uint8_t mix_14 = s->regs[D0950_MIX_14];
    uint8_t mix_15 = s->regs[D0950_MIX_15];
    bool is_dac_on = s->regs[D0950_DAC_CTRL] & D0950_DAC_CTRL_DAC_EN;
    bool is_mono_on = (s->regs[D0950_AUDIO_CTRL] & D0950_AUDIO_CTRL_MONO_EN) &&
        !d0950_is_muted(s, D0950_VOLUME_MONO1);
    bool is_stereo_on = !d0950_is_muted(s, D0950_VOLUME_STEREO1);
    bool is_ring_on = s->regs[D0950_AUDIO_CTRL] & D0950_AUDIO_CTRL_RING_EN;
    int mono_gain = d0950_get_gain_mb(s, D0950_VOLUME_MONO1);
    int stereo_gain = d0950_get_gain_mb(s, D0950_VOLUME_STEREO1);

    bool is_mono_dac = is_dac_on && ((mix_15 & D0950_MIX_15_MONO) ||
        ((mix_13 & D0950_MIX_13_MONO) && (mix_13 & D0950_MIX_13_UNK1)));
    bool is_mono_audi_c = (!is_dac_on && (mix_15 & D0950_MIX_15_MONO)) ||
        ((mix_13 & D0950_MIX_13_MONO) && (mix_13 & D0950_MIX_13_UNK2));
    bool is_stereo_mix_15 = is_stereo_on && (mix_15 & D0950_MIX_15_STEREO);

    audio_router_set_route(&s->router, D0950_OUTPUT_MONO, D0950_INPUT_DAC_MONO, is_mono_on && is_mono_dac,
        mono_gain + D0950_MONO_SUM_GAIN_MB);
    audio_router_set_route(&s->router, D0950_OUTPUT_MONO, D0950_INPUT_AUDI_C, is_mono_on && is_mono_audi_c, mono_gain);
    audio_router_set_route(&s->router, D0950_OUTPUT_MONO, D0950_INPUT_AUDI_B,
        is_mono_on && (mix_14 & D0950_MIX_14_MONO), mono_gain);
    audio_router_set_route(&s->router, D0950_OUTPUT_STEREO, D0950_INPUT_DAC_STEREO,
        is_stereo_mix_15 && is_dac_on, stereo_gain);
    audio_router_set_route(&s->router, D0950_OUTPUT_STEREO, D0950_INPUT_AUDI_C,
        is_stereo_mix_15 && !is_dac_on, stereo_gain);
    audio_router_set_route(&s->router, D0950_OUTPUT_STEREO, D0950_INPUT_AUDI_B,
        is_stereo_on && (mix_14 & D0950_MIX_14_STEREO), stereo_gain);

    pwm_audio_input_update(&s->ring_in, is_ring_on, !d0950_is_muted(s, D0950_VOLUME_RING));
    audio_router_set_route(&s->router, D0950_OUTPUT_MONO, D0950_INPUT_RING_IN, is_ring_on,
        d0950_get_gain_mb(s, D0950_VOLUME_RING));
    audio_router_update(&s->router);
}

static uint8_t d0950_recv(I2CTarget *target) {
    D0950State *s = D0950(OBJECT(target));
    uint8_t value = s->reg < D0950_REGS ? s->regs[s->reg] : 0;

    switch (s->reg) {
        case D0950_IRQ_STATUS_1:
            value = d0950_read_irq_status(s, D0950_IRQ_GROUP_1);
            break;
        case D0950_IRQ_STATUS_2:
            value = d0950_read_irq_status(s, D0950_IRQ_GROUP_2);
            break;
    }
    DEBUG_IO_READ(&s->dbg, s->reg, 1, value);
    s->reg++;
    return value;
}

/* Unverified: the register pointer advances after every data byte. */
static int d0950_send(I2CTarget *target, uint8_t data) {
    D0950State *s = D0950(OBJECT(target));

    if (!s->is_reg_selected) {
        s->reg = data;
        s->is_reg_selected = true;
        return 0;
    }
    DEBUG_IO_WRITE(&s->dbg, s->reg, 1, data);
    if (s->reg < D0950_REGS) {
        s->regs[s->reg] = data;
        d0950_update_routes(s);
    }
    switch (s->reg) {
        case D0950_IRQ_MASK_1:
        case D0950_IRQ_MASK_2:
            d0950_update_irqs(s);
            break;
        case D0950_CHARGE_STATUS:
            if (data & D0950_CHARGE_STATUS_START)
                timer_mod_ns(&s->charge_measurement,
                    qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + D0950_CHARGE_MEASUREMENT_NS);
            break;
    }
    s->reg++;
    return 0;
}

static int d0950_event(I2CTarget *target, enum i2c_event _event) {
    D0950(OBJECT(target))->is_reg_selected = false;
    return 0;
}

static void d0950_i2s_configure(I2SSink *sink, const I2SFormat *format) {
    D0950State *s = D0950(OBJECT(sink));

    s->is_i2s_running = format->sample_rate_hz && format->channels == 2;
    if (!s->is_i2s_running) {
        audio_router_stop(&s->router, D0950_INPUT_DAC_MONO, 0);
        audio_router_stop(&s->router, D0950_INPUT_DAC_STEREO, 0);
        return;
    }
    AudioLineFormat line = {
        .sample_rate_hz = format->sample_rate_hz,
        .channels = 1,
        .buffer_ms = D0950_AUDIO_BUFFER_MS,
    };
    audio_router_start(&s->router, D0950_INPUT_DAC_MONO, 0, &line);
    line.channels = 2;
    audio_router_start(&s->router, D0950_INPUT_DAC_STEREO, 0, &line);
}

/*
 * Inferred, not measured: the frame is left-justified, so the word that comes first, while the word select line is low,
 * belongs to the right channel.
 */
static void d0950_i2s_write(I2SSink *sink, const int16_t *samples, size_t frame_count) {
    D0950State *s = D0950(OBJECT(sink));

    if (!s->is_i2s_running)
        return;
    while (frame_count) {
        int16_t stereo[D0950_I2S_CHUNK_FRAMES * 2];
        int16_t mono[D0950_I2S_CHUNK_FRAMES];
        size_t count = MIN(frame_count, D0950_I2S_CHUNK_FRAMES);

        for (size_t i = 0; i < count; i++) {
            int16_t right = samples[i * 2];
            int16_t left = samples[(i * 2) + 1];

            stereo[i * 2] = left;
            stereo[(i * 2) + 1] = right;
            mono[i] = (left + right) / 2;
        }
        audio_router_write(&s->router, D0950_INPUT_DAC_STEREO, 0, stereo, count);
        audio_router_write(&s->router, D0950_INPUT_DAC_MONO, 0, mono, count);
        samples += count * 2;
        frame_count -= count;
    }
}

static void d0950_reset_hold(Object *obj, ResetType _type) {
    D0950State *s = D0950(obj);

    timer_del(&s->watchdog);
    s->watchdog_level = false;
    d0950_set_supplies(s, true);
    qemu_irq_raise(s->reset2_n);

    s->is_reg_selected = false;
    memset(s->regs, 0, sizeof(s->regs));
    s->regs[D0950_IDENTIFICATION] = D0950_IDENTIFICATION_RESET_VALUE;
    s->regs[D0950_UNK07] = D0950_UNK07_RESET_VALUE;
    s->regs[D0950_UNK09] = D0950_UNK09_RESET_VALUE;
    s->regs[D0950_UNK16] = D0950_UNK16_UNK4;

    timer_del(&s->charge_measurement);
    s->is_charge_measured = false;
    memset(s->irq_events, 0, sizeof(s->irq_events));
    memset(s->is_irq_status_read, 0, sizeof(s->is_irq_status_read));
    d0950_update_irqs(s);

    s->is_i2s_running = false;
    pwm_audio_input_reset(&s->ring_in);
    audio_router_reset(&s->router);
}

static void d0950_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&D0950(dev)->dbg, dev, &d0950_debug_regs);
}

static void d0950_init(Object *obj) {
    D0950State *s = D0950(obj);
    DeviceState *dev = DEVICE(obj);

    timer_init_ns(&s->watchdog, QEMU_CLOCK_VIRTUAL, d0950_watchdog_expire, s);
    qdev_init_gpio_in_named(dev, d0950_watchdog_input, "WDOG", 1);
    qdev_init_gpio_out_named(dev, &s->reset2_n, "RESET2_N", 1);
    for (size_t i = 0; i < ARRAY_SIZE(s->supplies); i++)
        power_output_init(&s->supplies[i], dev, d0950_regulators[i].name, D0950_SUPPLY_OHMS);
    timer_init_ns(&s->charge_measurement, QEMU_CLOCK_VIRTUAL, d0950_finish_charge_measurement, s);
    qdev_init_gpio_out_named(dev, &s->twi_int, "TWI_INT", 1);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "TWI_CLK", "TWI_DATA");
    i2s_sink_port_init(&s->i2s_port, dev, "I2S", I2S_SINK(obj));
    i2s_sink_port_add_pin(&s->i2s_port, "DAO");
    s->outputs[D0950_OUTPUT_MONO] = audio_line_bus_init(dev, "MONO");
    s->outputs[D0950_OUTPUT_STEREO] = audio_line_bus_init(dev, "STEREO");
    audio_line_bus_add_pins(s->outputs[D0950_OUTPUT_MONO], "MONO1", "MONO2");
    audio_line_bus_add_pins(s->outputs[D0950_OUTPUT_STEREO], "STEREO1", "STEREO2");
    audio_router_init(&s->router, s->outputs, D0950_OUTPUTS, D0950_INPUTS, &s->dbg);
    audio_router_input_init(&s->audi_b, dev, "AUDI_B", &s->router, D0950_INPUT_AUDI_B);
    audio_line_sink_port_add_pins(&s->audi_b.port, "AUDI_B1", "AUDI_B2");
    audio_router_input_init(&s->audi_c, dev, "AUDI_C", &s->router, D0950_INPUT_AUDI_C);
    audio_line_sink_port_add_pins(&s->audi_c.port, "AUDI_C1", "AUDI_C2");
    pwm_audio_input_init(&s->ring_in, dev, "RING_IN", &s->router, D0950_INPUT_RING_IN);
}

static void d0950_finalize(Object *obj) {
    D0950State *s = D0950(obj);

    timer_deinit(&s->watchdog);
    timer_deinit(&s->charge_measurement);
    pwm_audio_input_finalize(&s->ring_in);
    audio_router_cleanup(&s->router);
}

static int d0950_post_load(void *opaque, int _version_id) {
    d0950_update_routes(opaque);
    return 0;
}

static const VMStateDescription vmstate_d0950 = {
    .name = TYPE_D0950,
    .version_id = 2,
    .minimum_version_id = 2,
    .post_load = d0950_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_TIMER(watchdog, D0950State),
        VMSTATE_INT64(watchdog_edge_ns, D0950State),
        VMSTATE_BOOL(watchdog_level, D0950State),
        VMSTATE_UINT8_ARRAY(regs, D0950State, D0950_REGS),
        VMSTATE_UINT8(reg, D0950State),
        VMSTATE_BOOL(is_reg_selected, D0950State),
        VMSTATE_UINT32(charger_mv, D0950State),
        VMSTATE_TIMER(charge_measurement, D0950State),
        VMSTATE_BOOL(is_charge_measured, D0950State),
        VMSTATE_UINT8_ARRAY(irq_status, D0950State, D0950_IRQ_GROUPS),
        VMSTATE_UINT8_ARRAY(irq_events, D0950State, D0950_IRQ_GROUPS),
        VMSTATE_BOOL_ARRAY(is_irq_status_read, D0950State, D0950_IRQ_GROUPS),
        VMSTATE_END_OF_LIST()
    }
};

static const Property d0950_properties[] = {
    DEFINE_PROP_UINT32("addr", D0950State, i2c_address, D0950_I2C_ADDR),
};

static void d0950_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *target_class = I2C_TARGET_CLASS(klass);
    I2SSinkClass *sink_class = I2S_SINK_CLASS(klass);

    dc->realize = d0950_realize;
    dc->vmsd = &vmstate_d0950;
    device_class_set_props(dc, d0950_properties);
    object_class_property_add(klass, "charger-mv", "uint32", &uint32_type_info,
        d0950_get_charger_mv, d0950_set_charger_mv, NULL, NULL);
    RESETTABLE_CLASS(klass)->phases.hold = d0950_reset_hold;
    target_class->event = d0950_event;
    target_class->recv = d0950_recv;
    target_class->send = d0950_send;
    sink_class->configure = d0950_i2s_configure;
    sink_class->write = d0950_i2s_write;
    audio_router_sink_class_init(AUDIO_LINE_SINK_CLASS(klass));
}

static const TypeInfo d0950_info = {
    .name = TYPE_D0950,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(D0950State),
    .instance_init = d0950_init,
    .instance_finalize = d0950_finalize,
    .class_init = d0950_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2C_TARGET },
        { TYPE_I2S_SINK },
        { TYPE_AUDIO_LINE_SINK },
        { NULL },
    },
};

static void d0950_register_types(void) {
    type_register_static(&d0950_info);
}

type_init(d0950_register_types)
