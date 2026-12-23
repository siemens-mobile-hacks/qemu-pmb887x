/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/pin-group.h"
#include "hw/gsm/iq-bus.h"

#define TYPE_IQ_SOURCE_ENDPOINT "iq-source-endpoint"

OBJECT_DECLARE_SIMPLE_TYPE(IQSourceEndpoint, IQ_SOURCE_ENDPOINT)

static const PinRole iq_bus_roles[IQ_BUS_PINS] = {
    { "I", 0, PIN_ROLE_BIDIRECTIONAL, true, true },
    { "IX", 1, PIN_ROLE_BIDIRECTIONAL, true, true },
    { "Q", 2, PIN_ROLE_BIDIRECTIONAL, true, true },
    { "QX", 3, PIN_ROLE_BIDIRECTIONAL, true, true },
};

static const PinProtocol iq_bus_protocol = {
    .name = "I/Q",
    .roles = iq_bus_roles,
    .roles_count = IQ_BUS_PINS,
};

struct IQBus {
    BusState parent_obj;
};

struct IQSourceEndpoint {
    DeviceState parent_obj;
    IQSource *source;
    IQSourceClass *source_class;
};

static void iq_bus_ignore_level(void *_opaque, int _n, int _level) {
}

void iq_bus_add_pins(IQBus *bus, const char *i, const char *ix, const char *q, const char *qx) {
    DeviceState *dev = BUS(bus)->parent;
    const char *straight[IQ_BUS_PINS] = { i, ix, q, qx };
    const char *inverted[IQ_BUS_PINS] = { ix, i, qx, q };
    g_autofree char *inverted_name = g_strdup_printf("%s.inverted", BUS(bus)->name);

    for (int pin = 0; pin < IQ_BUS_PINS; pin++)
        qdev_init_gpio_in_named(dev, iq_bus_ignore_level, straight[pin], 1);
    pin_group_add_bus(dev, BUS(bus)->name, &iq_bus_protocol, straight, BUS(bus));
    pin_group_add_bus(dev, inverted_name, &iq_bus_protocol, inverted, BUS(bus));
}

static DeviceState *iq_source_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    IQSourcePort *port = container_of(base, IQSourcePort, parent);
    DeviceState *dev = qdev_new(TYPE_IQ_SOURCE_ENDPOINT);
    IQSourceEndpoint *endpoint = IQ_SOURCE_ENDPOINT(dev);
    endpoint->source = port->source;
    endpoint->source_class = IQ_SOURCE_GET_CLASS(port->source);
    return dev;
}

void iq_source_port_init(IQSourcePort *port, DeviceState *dev, const char *name, IQSource *source) {
    port->source = source;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_IQ_BUS, iq_source_port_create_endpoint);
}

void iq_source_port_add_pins(IQSourcePort *port, const char *i, const char *ix, const char *q, const char *qx) {
    DeviceState *dev = port->parent.dev;
    const char *pins[IQ_BUS_PINS] = { i, ix, q, qx };

    for (int pin = 0; pin < IQ_BUS_PINS; pin++)
        qdev_init_gpio_out_named(dev, &port->pins[pin], pins[pin], 1);
    pin_group_add_port(dev, port->parent.name, &iq_bus_protocol, pins, port->parent.name);
}

bool iq_bus_has_source(const IQBus *bus) {
    return bus != NULL && !QTAILQ_EMPTY(&bus->parent_obj.children);
}

static IQSourceEndpoint *iq_bus_get_endpoint(IQBus *bus) {
    BusChild *child = QTAILQ_FIRST(&bus->parent_obj.children);
    return container_of(child->child, IQSourceEndpoint, parent_obj);
}

IQSample iq_bus_read(IQBus *bus, int64_t timestamp, uint64_t sample_index) {
    if (!iq_bus_has_source(bus))
        return (IQSample) { 0, 0 };

    IQSourceEndpoint *endpoint = iq_bus_get_endpoint(bus);
    return endpoint->source_class->read(endpoint->source, timestamp, sample_index);
}

void iq_bus_transmit(IQBus *bus, int64_t timestamp, bool symbol) {
    if (!iq_bus_has_source(bus))
        return;

    IQSourceEndpoint *endpoint = iq_bus_get_endpoint(bus);
    if (endpoint->source_class->transmit != NULL)
        endpoint->source_class->transmit(endpoint->source, timestamp, symbol);
}

void iq_bus_transmit_until(IQBus *bus, int64_t timestamp) {
    if (!iq_bus_has_source(bus))
        return;

    IQSourceEndpoint *endpoint = iq_bus_get_endpoint(bus);
    if (endpoint->source_class->transmit_until != NULL)
        endpoint->source_class->transmit_until(endpoint->source, timestamp);
}

static bool iq_bus_check_address(BusState *bus, DeviceState *_dev, Error **errp) {
    if (!QTAILQ_EMPTY(&bus->children)) {
        error_setg(errp, "I/Q bus already has a source");
        return false;
    }
    return true;
}

static void iq_bus_class_init(ObjectClass *klass, const void *_data) {
    BusClass *bus_class = BUS_CLASS(klass);
    bus_class->check_address = iq_bus_check_address;
}

static void iq_source_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *device_class = DEVICE_CLASS(klass);
    device_class->bus_type = TYPE_IQ_BUS;
}

static const TypeInfo iq_source_info = {
    .name           = TYPE_IQ_SOURCE,
    .parent         = TYPE_INTERFACE,
    .class_size     = sizeof(IQSourceClass),
};

static const TypeInfo iq_bus_info = {
    .name           = TYPE_IQ_BUS,
    .parent         = TYPE_BUS,
    .instance_size  = sizeof(IQBus),
    .class_init     = iq_bus_class_init,
};

static const TypeInfo iq_source_endpoint_info = {
    .name           = TYPE_IQ_SOURCE_ENDPOINT,
    .parent         = TYPE_DEVICE,
    .instance_size  = sizeof(IQSourceEndpoint),
    .class_init     = iq_source_endpoint_class_init,
};

static void iq_bus_register_types(void) {
    type_register_static(&iq_source_info);
    type_register_static(&iq_bus_info);
    type_register_static(&iq_source_endpoint_info);
}

type_init(iq_bus_register_types)
