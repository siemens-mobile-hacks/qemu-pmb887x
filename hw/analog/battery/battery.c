/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/analog/analog-wire.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"

#define TYPE_BATTERY "battery"
OBJECT_DECLARE_SIMPLE_TYPE(Battery, BATTERY)

#define BATTERY_OHMS 0.1

struct Battery {
    DeviceState parent_obj;
    AnalogWire *vbat;
    AnalogPort bsi;
    uint32_t bsi_ohms;
    uint32_t voltage;
};

static AnalogLoad battery_get_bsi_load(AnalogPort *port) {
    Battery *s = container_of(port, Battery, bsi);
    return (AnalogLoad) { .conductance = s->bsi_ohms ? 1.0 / s->bsi_ohms : 0 };
}

static void battery_get_voltage(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    visit_type_uint32(v, name, &BATTERY(obj)->voltage, errp);
}

static void battery_set_voltage(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    Battery *s = BATTERY(obj);
    uint32_t voltage;
    if (!visit_type_uint32(v, name, &voltage, errp))
        return;
    s->voltage = voltage;
    analog_wire_set_source(s->vbat, voltage / 1000.0, BATTERY_OHMS);
}

static void battery_init(Object *obj) {
    Battery *s = BATTERY(obj);
    s->vbat = analog_wire_init(DEVICE(obj), "VBAT");
    analog_wire_set_source(s->vbat, 0, BATTERY_OHMS);
    analog_port_init(&s->bsi, DEVICE(obj), "BSI", battery_get_bsi_load);
}

static const Property battery_properties[] = {
    DEFINE_PROP_UINT32("bsi", Battery, bsi_ohms, 0),
};

static void battery_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), battery_properties);
    object_class_property_add(klass, "voltage", "uint32", &uint32_type_info,
        battery_get_voltage, battery_set_voltage, NULL, NULL);
}

static const TypeInfo battery_types[] = {
    {
        .name = TYPE_BATTERY,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Battery),
        .instance_init = battery_init,
        .class_init = battery_class_init,
    },
};

DEFINE_TYPES(battery_types)
