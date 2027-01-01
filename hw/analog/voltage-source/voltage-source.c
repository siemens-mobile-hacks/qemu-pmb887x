/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/power/power-pin.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"

#define TYPE_VOLTAGE_SOURCE "voltage-source"
OBJECT_DECLARE_SIMPLE_TYPE(VoltageSource, VOLTAGE_SOURCE)

#define VOLTAGE_SOURCE_OHMS 0.1

struct VoltageSource {
    DeviceState parent_obj;
    PowerOutput out;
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
    power_output_set(&s->out, voltage);
}

static void voltage_source_init(Object *obj) {
    VoltageSource *s = VOLTAGE_SOURCE(obj);
    power_output_init(&s->out, DEVICE(obj), "OUT", VOLTAGE_SOURCE_OHMS);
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
