/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/analog/analog-wire.h"

#define TYPE_RESISTOR "resistor"
OBJECT_DECLARE_SIMPLE_TYPE(Resistor, RESISTOR)

struct Resistor {
    DeviceState parent_obj;
    AnalogPort a;
    AnalogPort b;
    uint32_t value;
};

static AnalogLoad resistor_get_load_a(AnalogPort *port) {
    Resistor *s = container_of(port, Resistor, a);
    return analog_port_get_load_through(&s->b, s->value);
}

static AnalogLoad resistor_get_load_b(AnalogPort *port) {
    Resistor *s = container_of(port, Resistor, b);
    return analog_port_get_load_through(&s->a, s->value);
}

static void resistor_init(Object *obj) {
    Resistor *s = RESISTOR(obj);
    analog_port_init(&s->a, DEVICE(obj), "a", resistor_get_load_a);
    analog_port_init(&s->b, DEVICE(obj), "b", resistor_get_load_b);
}

static const Property resistor_properties[] = {
    DEFINE_PROP_UINT32("value", Resistor, value, 0),
};

static void resistor_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), resistor_properties);
}

static const TypeInfo resistor_types[] = {
    {
        .name = TYPE_RESISTOR,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Resistor),
        .instance_init = resistor_init,
        .class_init = resistor_class_init,
    },
};

DEFINE_TYPES(resistor_types)
