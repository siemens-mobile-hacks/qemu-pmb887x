/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/qdev-properties.h"
#include "hw/analog/analog-wire.h"
#include "qapi/error.h"
#include "qapi/qapi-builtin-type-infos.h"
#include "qapi/visitor.h"

#define TYPE_THERMISTOR "thermistor"
OBJECT_DECLARE_SIMPLE_TYPE(Thermistor, THERMISTOR)

#define KELVIN_AT_0_CELSIUS 273.15
#define THERMISTOR_NOMINAL_CELSIUS 25

struct Thermistor {
    DeviceState parent_obj;
    AnalogPort a;
    AnalogPort b;
    uint32_t r25;
    uint32_t beta;
    uint32_t shunt;
    int32_t temperature;
};

static double thermistor_get_ohms(const Thermistor *s) {
    double nominal_kelvin = THERMISTOR_NOMINAL_CELSIUS + KELVIN_AT_0_CELSIUS;
    double kelvin = s->temperature + KELVIN_AT_0_CELSIUS;
    double ohms = s->r25 * exp(s->beta * (1.0 / kelvin - 1.0 / nominal_kelvin));
    return s->shunt ? 1.0 / (1.0 / ohms + 1.0 / s->shunt) : ohms;
}

static AnalogLoad thermistor_get_load_a(AnalogPort *port) {
    Thermistor *s = container_of(port, Thermistor, a);
    return analog_port_get_load_through(&s->b, thermistor_get_ohms(s));
}

static AnalogLoad thermistor_get_load_b(AnalogPort *port) {
    Thermistor *s = container_of(port, Thermistor, b);
    return analog_port_get_load_through(&s->a, thermistor_get_ohms(s));
}

static void thermistor_get_temperature(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    visit_type_int32(v, name, &THERMISTOR(obj)->temperature, errp);
}

static void thermistor_set_temperature(Object *obj, Visitor *v, const char *name, void *_opaque, Error **errp) {
    int32_t temperature;
    if (!visit_type_int32(v, name, &temperature, errp))
        return;
    if (temperature <= -KELVIN_AT_0_CELSIUS) {
        error_setg(errp, "Thermistor temperature %d is below absolute zero", temperature);
        return;
    }
    THERMISTOR(obj)->temperature = temperature;
}

static void thermistor_init(Object *obj) {
    Thermistor *s = THERMISTOR(obj);
    s->temperature = THERMISTOR_NOMINAL_CELSIUS;
    analog_port_init(&s->a, DEVICE(obj), "A", thermistor_get_load_a);
    analog_port_init(&s->b, DEVICE(obj), "B", thermistor_get_load_b);
}

static const Property thermistor_properties[] = {
    DEFINE_PROP_UINT32("r25", Thermistor, r25, 10000),
    DEFINE_PROP_UINT32("beta", Thermistor, beta, 3435),
    DEFINE_PROP_UINT32("shunt", Thermistor, shunt, 0),
};

static void thermistor_class_init(ObjectClass *klass, const void *_data) {
    device_class_set_props(DEVICE_CLASS(klass), thermistor_properties);
    object_class_property_add(klass, "temperature", "int32", &int32_type_info,
        thermistor_get_temperature, thermistor_set_temperature, NULL, NULL);
}

static const TypeInfo thermistor_types[] = {
    {
        .name = TYPE_THERMISTOR,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Thermistor),
        .instance_init = thermistor_init,
        .class_init = thermistor_class_init,
    },
};

DEFINE_TYPES(thermistor_types)
