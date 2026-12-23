/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/analog/analog-wire.h"
#include "hw/core/pin-group.h"
#include "qapi/error.h"

#define TYPE_ANALOG_ENDPOINT "analog-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(AnalogEndpoint, ANALOG_ENDPOINT)

#define ANALOG_MIN_OHMS 1e-3

struct AnalogWire {
    BusState parent_obj;
    AnalogLoad source;
    bool is_evaluating;
    bool is_in_loop;
};

struct AnalogEndpoint {
    DeviceState parent_obj;
    AnalogPort *port;
};

static const PinRole analog_role = {
    .name = "LINE",
    .direction = PIN_ROLE_BIDIRECTIONAL,
    .data = true,
};

static const PinProtocol analog_protocol = {
    .name = "analog",
    .roles = &analog_role,
    .roles_count = 1,
};

static void analog_ignore_level(void *_opaque, int _n, int _level) {
}

AnalogWire *analog_wire_init(DeviceState *parent, const char *name) {
    AnalogWire *wire = ANALOG_WIRE(qbus_new(TYPE_ANALOG_WIRE, parent, name));

    qdev_init_gpio_in_named(parent, analog_ignore_level, name, 1);
    pin_group_add_bus(parent, name, &analog_protocol, &name, BUS(wire));
    return wire;
}

void analog_wire_set_source(AnalogWire *wire, double volts, double ohms) {
    wire->source.conductance = 1.0 / MAX(ohms, ANALOG_MIN_OHMS);
    wire->source.current = volts * wire->source.conductance;
}

AnalogLoad analog_wire_get_load(AnalogWire *wire, const AnalogPort *except) {
    if (wire->is_evaluating) {
        wire->is_in_loop = true;
        return (AnalogLoad) { 0 };
    }

    AnalogLoad total = wire->source;
    BusChild *child;
    wire->is_evaluating = true;
    QTAILQ_FOREACH(child, &BUS(wire)->children, sibling) {
        AnalogPort *port = ANALOG_ENDPOINT(child->child)->port;
        if (port == except)
            continue;

        AnalogLoad load = port->get_load(port);
        total.conductance += load.conductance;
        total.current += load.current;
    }
    wire->is_evaluating = false;
    return total;
}

AnalogLoad analog_load_in_series(AnalogLoad load, double ohms) {
    double attenuation = 1.0 + load.conductance * MAX(ohms, ANALOG_MIN_OHMS);
    return (AnalogLoad) {
        .conductance = load.conductance / attenuation,
        .current = load.current / attenuation,
    };
}

AnalogLoad analog_port_get_far_load(const AnalogPort *port) {
    if (!port->parent.endpoint)
        return (AnalogLoad) { 0 };
    return analog_wire_get_load(ANALOG_WIRE(qdev_get_parent_bus(port->parent.endpoint)), port);
}

AnalogLoad analog_port_get_load_through(const AnalogPort *port, double ohms) {
    if (!port->parent.endpoint)
        return (AnalogLoad) { .conductance = 1.0 / MAX(ohms, ANALOG_MIN_OHMS) };
    return analog_load_in_series(analog_port_get_far_load(port), ohms);
}

static DeviceState *analog_create_endpoint(QDevBusPort *base, Error **_errp) {
    DeviceState *dev = qdev_new(TYPE_ANALOG_ENDPOINT);
    ANALOG_ENDPOINT(dev)->port = container_of(base, AnalogPort, parent);
    return dev;
}

void analog_port_init(AnalogPort *port, DeviceState *dev, const char *name,
                      AnalogLoad (*get_load)(AnalogPort *port)) {
    port->get_load = get_load;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_ANALOG_WIRE, analog_create_endpoint);
    qdev_init_gpio_out_named(dev, &port->line, name, 1);
    pin_group_add_port(dev, name, &analog_protocol, &name, name);
}

static void analog_endpoint_realize(DeviceState *dev, Error **errp) {
    AnalogWire *wire = ANALOG_WIRE(qdev_get_parent_bus(dev));
    wire->is_in_loop = false;
    analog_wire_get_load(wire, NULL);
    if (wire->is_in_loop)
        error_setg(errp, "Analog wire '%s' is part of a resistor loop", BUS(wire)->name);
}

static void analog_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->bus_type = TYPE_ANALOG_WIRE;
    dc->realize = analog_endpoint_realize;
}

static const TypeInfo analog_wire_types[] = {
    {
        .name = TYPE_ANALOG_WIRE,
        .parent = TYPE_BUS,
        .instance_size = sizeof(AnalogWire),
    },
    {
        .name = TYPE_ANALOG_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AnalogEndpoint),
        .class_init = analog_endpoint_class_init,
    },
};

DEFINE_TYPES(analog_wire_types)
