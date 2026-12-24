/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/analog/analog-wire.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"

#define TYPE_VOLTAGE_SOURCE "voltage-source"
OBJECT_DECLARE_SIMPLE_TYPE(VoltageSource, VOLTAGE_SOURCE)

#define VOLTAGE_SOURCE_OHMS 0.1

struct VoltageSource {
    DeviceState parent_obj;
    AnalogWire *out;
    uint32_t voltage;
};

static void voltage_source_get_voltage(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    visit_type_uint32(v, name, &VOLTAGE_SOURCE(obj)->voltage, errp);
}

static void voltage_source_set_voltage(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    VoltageSource *s = VOLTAGE_SOURCE(obj);
    uint32_t voltage;
    if (!visit_type_uint32(v, name, &voltage, errp))
        return;
    s->voltage = voltage;
    analog_wire_set_source(s->out, voltage / 1000.0, VOLTAGE_SOURCE_OHMS);
}

static void voltage_source_init(Object *obj) {
    VoltageSource *s = VOLTAGE_SOURCE(obj);
    s->out = analog_wire_init(DEVICE(obj), "OUT");
    analog_wire_set_source(s->out, 0, VOLTAGE_SOURCE_OHMS);
}

static void voltage_source_class_init(ObjectClass *klass, const void *_data) {
    object_class_property_add(klass, "voltage", "uint32", &uint32_type_info,
        voltage_source_get_voltage, voltage_source_set_voltage, NULL, NULL);
}

static const TypeInfo voltage_source_types[] = {
    {
        .name = TYPE_VOLTAGE_SOURCE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(VoltageSource),
        .instance_init = voltage_source_init,
        .class_init = voltage_source_class_init,
    },
};

DEFINE_TYPES(voltage_source_types)
