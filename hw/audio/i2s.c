/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/audio/i2s.h"
#include "qapi/error.h"

#define TYPE_I2S_SINK_ENDPOINT "i2s-sink-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(I2SSinkEndpoint, I2S_SINK_ENDPOINT)
#define TYPE_I2S_SOURCE_ENDPOINT "i2s-source-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(I2SSourceEndpoint, I2S_SOURCE_ENDPOINT)

struct I2STxBus {
    BusState parent_obj;
    I2SFormat format;
    bool configured;
};

struct I2SRxBus {
    BusState parent_obj;
    I2SFormat format;
    bool configured;
    uint32_t clock_rate_hz;
    I2SClockNotify *clock_notify;
    void *clock_opaque;
};

struct I2SSinkEndpoint {
    DeviceState parent_obj;
    I2SSink *sink;
    I2SSinkClass *klass;
};

struct I2SSourceEndpoint {
    DeviceState parent_obj;
    I2SSourcePort *port;
    I2SSource *source;
    I2SSourceClass *klass;
};

I2STxBus *i2s_tx_bus_init(DeviceState *parent, const char *name)
{
    return I2S_TX_BUS(qbus_new(TYPE_I2S_TX_BUS, parent, name));
}

I2SRxBus *i2s_rx_bus_init(DeviceState *parent, const char *name)
{
    return I2S_RX_BUS(qbus_new(TYPE_I2S_RX_BUS, parent, name));
}

static DeviceState *i2s_sink_port_create_endpoint(QDevBusPort *base,
                                                  Error **errp)
{
    I2SSinkPort *port = container_of(base, I2SSinkPort, parent);
    DeviceState *dev = qdev_new(TYPE_I2S_SINK_ENDPOINT);
    I2SSinkEndpoint *endpoint = I2S_SINK_ENDPOINT(dev);

    endpoint->sink = port->sink;
    endpoint->klass = I2S_SINK_GET_CLASS(port->sink);
    return dev;
}

void i2s_sink_port_init(I2SSinkPort *port, DeviceState *dev,
                        const char *name, I2SSink *sink)
{
    port->sink = sink;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_I2S_TX_BUS,
                       i2s_sink_port_create_endpoint);
}

static DeviceState *i2s_source_port_create_endpoint(QDevBusPort *base,
                                                    Error **errp)
{
    I2SSourcePort *port = container_of(base, I2SSourcePort, parent);
    DeviceState *dev = qdev_new(TYPE_I2S_SOURCE_ENDPOINT);
    I2SSourceEndpoint *endpoint = I2S_SOURCE_ENDPOINT(dev);

    endpoint->port = port;
    endpoint->source = port->source;
    endpoint->klass = I2S_SOURCE_GET_CLASS(port->source);
    return dev;
}

void i2s_source_port_init(I2SSourcePort *port, DeviceState *dev,
                          const char *name, I2SSource *source)
{
    port->source = source;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_I2S_RX_BUS,
                       i2s_source_port_create_endpoint);
}

static void i2s_rx_set_clock(I2SRxBus *bus, uint32_t sample_rate_hz)
{
    if (bus->clock_rate_hz == sample_rate_hz) {
        return;
    }

    bus->clock_rate_hz = sample_rate_hz;
    if (bus->clock_notify != NULL) {
        bus->clock_notify(bus->clock_opaque);
    }
}

void i2s_source_port_set_clock(I2SSourcePort *port, uint32_t sample_rate_hz)
{
    port->clock_rate_hz = sample_rate_hz;
    if (port->parent.endpoint != NULL) {
        i2s_rx_set_clock(I2S_RX_BUS(port->parent.bus), sample_rate_hz);
    }
}

uint32_t i2s_rx_get_clock(I2SRxBus *bus)
{
    return bus->clock_rate_hz;
}

void i2s_rx_set_clock_notify(I2SRxBus *bus, I2SClockNotify *notify,
                             void *opaque)
{
    bus->clock_notify = notify;
    bus->clock_opaque = opaque;
}

const PinProtocol i2s_pin_protocol = {
    .name = "I2S",
    .roles = (const PinRole[I2S_PINS]) {
        [I2S_PIN_DATA_OUT] = { "DATA_OUT", I2S_PIN_DATA_IN, PIN_ROLE_OUTPUT,
                               true },
        [I2S_PIN_DATA_IN] = { "DATA_IN", I2S_PIN_DATA_OUT, PIN_ROLE_INPUT,
                              true },
    },
    .roles_count = I2S_PINS,
};

static void i2s_sink_port_handle_line(void *_opaque, int _n, int _level)
{
}

void i2s_sink_port_add_pin(I2SSinkPort *port, const char *line)
{
    DeviceState *dev = port->parent.dev;
    const char *lines[I2S_PINS] = { [I2S_PIN_DATA_IN] = line };

    qdev_init_gpio_in_named(dev, i2s_sink_port_handle_line, line, 1);
    pin_group_add_port(dev, port->parent.name, &i2s_pin_protocol, lines,
                       port->parent.name);
}

void i2s_source_port_add_pin(I2SSourcePort *port, const char *line)
{
    DeviceState *dev = port->parent.dev;
    const char *lines[I2S_PINS] = { [I2S_PIN_DATA_OUT] = line };

    qdev_init_gpio_out_named(dev, &port->data_out, line, 1);
    pin_group_add_port(dev, port->parent.name, &i2s_pin_protocol, lines,
                       port->parent.name);
}

void i2s_tx_configure(I2STxBus *bus, const I2SFormat *format)
{
    BusChild *child = QTAILQ_FIRST(&BUS(bus)->children);

    bus->format = *format;
    bus->configured = format->sample_rate_hz != 0 && format->channels != 0;
    if (child == NULL) {
        return;
    }

    I2SSinkEndpoint *endpoint = I2S_SINK_ENDPOINT(child->child);

    if (endpoint->klass->configure != NULL) {
        endpoint->klass->configure(endpoint->sink, format);
    }
}

void i2s_tx_write(I2STxBus *bus, const int16_t *samples,
                  size_t frame_count)
{
    BusChild *child = QTAILQ_FIRST(&bus->parent_obj.children);

    if (!bus->configured || child == NULL) {
        return;
    }

    I2SSinkEndpoint *endpoint = container_of(child->child, I2SSinkEndpoint, parent_obj);

    if (endpoint->klass->write != NULL) {
        endpoint->klass->write(endpoint->sink, samples, frame_count);
    }
}

void i2s_rx_configure(I2SRxBus *bus, const I2SFormat *format)
{
    BusChild *child = QTAILQ_FIRST(&BUS(bus)->children);

    bus->format = *format;
    bus->configured = format->sample_rate_hz != 0 && format->channels != 0;
    if (child == NULL) {
        return;
    }

    I2SSourceEndpoint *endpoint = I2S_SOURCE_ENDPOINT(child->child);

    if (endpoint->klass->configure != NULL) {
        endpoint->klass->configure(endpoint->source, format);
    }
}

size_t i2s_rx_read(I2SRxBus *bus, int16_t *samples,
                   size_t frame_capacity)
{
    BusChild *child = QTAILQ_FIRST(&bus->parent_obj.children);

    if (!bus->configured || child == NULL) {
        return 0;
    }

    I2SSourceEndpoint *endpoint = container_of(child->child, I2SSourceEndpoint, parent_obj);

    if (endpoint->klass->read == NULL) {
        return 0;
    }

    return endpoint->klass->read(endpoint->source, samples, frame_capacity);
}

static bool i2s_bus_check_address(BusState *bus, DeviceState *dev,
                                  Error **errp)
{
    if (!QTAILQ_EMPTY(&bus->children)) {
        error_setg(errp, "I2S bus already has an endpoint");
        return false;
    }

    return true;
}

static void i2s_bus_class_init(ObjectClass *klass, const void *data)
{
    BusClass *bus_class = BUS_CLASS(klass);

    bus_class->check_address = i2s_bus_check_address;
}

static void i2s_sink_endpoint_configure(DeviceState *dev,
                                        const I2SFormat *format)
{
    I2SSinkEndpoint *endpoint = I2S_SINK_ENDPOINT(dev);

    if (endpoint->klass->configure != NULL) {
        endpoint->klass->configure(endpoint->sink, format);
    }
}

static void i2s_sink_endpoint_realize(DeviceState *dev, Error **_errp)
{
    I2STxBus *bus = I2S_TX_BUS(qdev_get_parent_bus(dev));

    if (bus->configured) {
        i2s_sink_endpoint_configure(dev, &bus->format);
    }
}

static void i2s_sink_endpoint_unrealize(DeviceState *dev)
{
    if (I2S_TX_BUS(qdev_get_parent_bus(dev))->configured) {
        i2s_sink_endpoint_configure(dev, &(I2SFormat) { });
    }
}

static void i2s_source_endpoint_configure(DeviceState *dev,
                                          const I2SFormat *format)
{
    I2SSourceEndpoint *endpoint = I2S_SOURCE_ENDPOINT(dev);

    if (endpoint->klass->configure != NULL) {
        endpoint->klass->configure(endpoint->source, format);
    }
}

static void i2s_source_endpoint_realize(DeviceState *dev, Error **_errp)
{
    I2SRxBus *bus = I2S_RX_BUS(qdev_get_parent_bus(dev));

    if (bus->configured) {
        i2s_source_endpoint_configure(dev, &bus->format);
    }
    i2s_rx_set_clock(bus, I2S_SOURCE_ENDPOINT(dev)->port->clock_rate_hz);
}

static void i2s_source_endpoint_unrealize(DeviceState *dev)
{
    I2SRxBus *bus = I2S_RX_BUS(qdev_get_parent_bus(dev));

    if (bus->configured) {
        i2s_source_endpoint_configure(dev, &(I2SFormat) { });
    }
    i2s_rx_set_clock(bus, 0);
}

static void i2s_sink_endpoint_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *device_class = DEVICE_CLASS(klass);

    device_class->bus_type = TYPE_I2S_TX_BUS;
    device_class->realize = i2s_sink_endpoint_realize;
    device_class->unrealize = i2s_sink_endpoint_unrealize;
}

static void i2s_source_endpoint_class_init(ObjectClass *klass,
                                           const void *data)
{
    DeviceClass *device_class = DEVICE_CLASS(klass);

    device_class->bus_type = TYPE_I2S_RX_BUS;
    device_class->realize = i2s_source_endpoint_realize;
    device_class->unrealize = i2s_source_endpoint_unrealize;
}

static const TypeInfo i2s_tx_bus_info = {
    .name = TYPE_I2S_TX_BUS,
    .parent = TYPE_BUS,
    .instance_size = sizeof(I2STxBus),
    .class_init = i2s_bus_class_init,
};

static const TypeInfo i2s_rx_bus_info = {
    .name = TYPE_I2S_RX_BUS,
    .parent = TYPE_BUS,
    .instance_size = sizeof(I2SRxBus),
    .class_init = i2s_bus_class_init,
};

static const TypeInfo i2s_sink_endpoint_info = {
    .name = TYPE_I2S_SINK_ENDPOINT,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(I2SSinkEndpoint),
    .class_init = i2s_sink_endpoint_class_init,
};

static const TypeInfo i2s_source_endpoint_info = {
    .name = TYPE_I2S_SOURCE_ENDPOINT,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(I2SSourceEndpoint),
    .class_init = i2s_source_endpoint_class_init,
};

static const TypeInfo i2s_sink_info = {
    .name = TYPE_I2S_SINK,
    .parent = TYPE_INTERFACE,
    .class_size = sizeof(I2SSinkClass),
};

static const TypeInfo i2s_source_info = {
    .name = TYPE_I2S_SOURCE,
    .parent = TYPE_INTERFACE,
    .class_size = sizeof(I2SSourceClass),
};

static void i2s_register_types(void)
{
    type_register_static(&i2s_tx_bus_info);
    type_register_static(&i2s_rx_bus_info);
    type_register_static(&i2s_sink_endpoint_info);
    type_register_static(&i2s_source_endpoint_info);
    type_register_static(&i2s_sink_info);
    type_register_static(&i2s_source_info);
}

type_init(i2s_register_types)
