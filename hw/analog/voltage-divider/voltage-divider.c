/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/analog/analog-wire.h"
#include "qapi/error.h"

#define TYPE_VOLTAGE_DIVIDER "voltage-divider"
OBJECT_DECLARE_SIMPLE_TYPE(VoltageDivider, VOLTAGE_DIVIDER)

struct VoltageDivider {
    DeviceState parent_obj;
    AnalogPort in;
    AnalogPort out;
    uint32_t top;
    uint32_t bottom;
};

static AnalogLoad voltage_divider_get_in_load(AnalogPort *port) {
    VoltageDivider *s = container_of(port, VoltageDivider, in);
    AnalogLoad load = analog_port_get_far_load(&s->out);
    load.conductance += 1.0 / s->bottom;
    return analog_load_in_series(load, s->top);
}

static AnalogLoad voltage_divider_get_out_load(AnalogPort *port) {
    VoltageDivider *s = container_of(port, VoltageDivider, out);
    AnalogLoad load = analog_load_in_series(analog_port_get_far_load(&s->in), s->top);
    load.conductance += 1.0 / s->bottom;
    return load;
}

static void voltage_divider_init(Object *obj) {
    VoltageDivider *s = VOLTAGE_DIVIDER(obj);
    analog_port_init(&s->in, DEVICE(obj), "in", voltage_divider_get_in_load);
    analog_port_init(&s->out, DEVICE(obj), "out", voltage_divider_get_out_load);
}

static void voltage_divider_realize(DeviceState *dev, Error **errp) {
    VoltageDivider *s = VOLTAGE_DIVIDER(dev);
    if (!s->top || !s->bottom)
        error_setg(errp, "Both resistors of a voltage divider must be above 0 ohm");
}

static const Property voltage_divider_properties[] = {
    DEFINE_PROP_UINT32("top", VoltageDivider, top, 0),
    DEFINE_PROP_UINT32("bottom", VoltageDivider, bottom, 0),
};

static void voltage_divider_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = voltage_divider_realize;
    device_class_set_props(dc, voltage_divider_properties);
}

static const TypeInfo voltage_divider_types[] = {
    {
        .name = TYPE_VOLTAGE_DIVIDER,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(VoltageDivider),
        .instance_init = voltage_divider_init,
        .class_init = voltage_divider_class_init,
    },
};

DEFINE_TYPES(voltage_divider_types)
