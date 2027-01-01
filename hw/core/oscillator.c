/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/clock.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "qemu/module.h"

#define TYPE_OSCILLATOR "oscillator"
OBJECT_DECLARE_SIMPLE_TYPE(Oscillator, OSCILLATOR)

/* A crystal oscillator module that runs while its output enable OE is high. */
struct Oscillator {
    DeviceState parent_obj;
    PowerInput vcc;
    bool is_enabled;
    Clock *out;
    uint32_t frequency;
};

static const PowerInputSpec oscillator_vcc = {
    .name = "VCC",
};

static void oscillator_update(Oscillator *s) {
    clock_update_hz(s->out, s->is_enabled && power_input_is_on(&s->vcc) ? s->frequency : 0);
}

static void oscillator_handle_vcc(PowerInput *input) {
    oscillator_update(OSCILLATOR(input->dev));
}

static void oscillator_set_enabled(void *opaque, int _n, int level) {
    Oscillator *s = opaque;

    s->is_enabled = level == 1;
    oscillator_update(s);
}

static void oscillator_init(Object *obj) {
    Oscillator *s = OSCILLATOR(obj);

    s->out = qdev_init_clock_out(DEVICE(obj), "OUT");
    power_input_init(&s->vcc, DEVICE(obj), &oscillator_vcc, oscillator_handle_vcc);
    qdev_init_gpio_in_named(DEVICE(obj), oscillator_set_enabled, "OE", 1);
}

static const Property oscillator_properties[] = {
    DEFINE_PROP_UINT32("frequency", Oscillator, frequency, 0),
};

static void oscillator_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), oscillator_properties);
}

static const TypeInfo oscillator_types[] = {
    {
        .name = TYPE_OSCILLATOR,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Oscillator),
        .instance_init = oscillator_init,
        .class_init = oscillator_class_init,
    },
};

DEFINE_TYPES(oscillator_types)
