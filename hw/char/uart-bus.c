/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/char/uart-bus.h"
#include "qapi/error.h"

#define UART_BAUD_TOLERANCE_DIVIDER 20

void uart_start_frame(UARTDevice *dev, uint8_t byte, int64_t frame_end_ns) {
    UARTBus *bus = UART_BUS(qdev_get_parent_bus(DEVICE(dev)));
    if (bus->rx_start)
        bus->rx_start(bus->parent_obj.parent, byte, frame_end_ns);
}

void uart_send(UARTDevice *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    BusState *bus = qdev_get_parent_bus(DEVICE(dev));
    UART_BUS(bus)->receive(bus->parent, byte, baud, frame_end_ns);
}

static UARTDevice *uart_bus_get_device(UARTBus *bus) {
    BusChild *child = QTAILQ_FIRST(&bus->parent_obj.children);
    if (!child || !qdev_is_realized(child->child))
        return NULL;
    return UART_DEVICE(child->child);
}

void uart_bus_accept_input(UARTBus *bus) {
    UARTDevice *dev = uart_bus_get_device(bus);
    if (!dev)
        return;
    UARTDeviceClass *klass = UART_DEVICE_GET_CLASS(dev);
    if (klass->accept_input)
        klass->accept_input(dev);
}

void uart_bus_send(UARTBus *bus, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    UARTDevice *dev = uart_bus_get_device(bus);
    if (dev)
        UART_DEVICE_GET_CLASS(dev)->receive(dev, byte, baud, frame_end_ns);
}

const PinProtocol uart_pin_protocol = {
    .name = "UART",
    .roles = (const PinRole[UART_PINS]) {
        [UART_PIN_TXD] = { "TXD", UART_PIN_RXD, PIN_ROLE_OUTPUT, true },
        [UART_PIN_RXD] = { "RXD", UART_PIN_TXD, PIN_ROLE_INPUT, true },
        [UART_PIN_RTS] = { "RTS", UART_PIN_CTS, PIN_ROLE_OUTPUT, false },
        [UART_PIN_CTS] = { "CTS", UART_PIN_RTS, PIN_ROLE_INPUT, false },
    },
    .roles_count = UART_PINS,
};

const PinProtocol uart_single_wire_pin_protocol = {
    .name = "single-wire UART",
    .roles = (const PinRole[UART_SINGLE_WIRE_PINS]) {
        [UART_SINGLE_WIRE_PIN_CONTROLLER] = { "DATA", UART_SINGLE_WIRE_PIN_DEVICE, PIN_ROLE_BIDIRECTIONAL, true },
        [UART_SINGLE_WIRE_PIN_DEVICE] = { "DATA", UART_SINGLE_WIRE_PIN_CONTROLLER, PIN_ROLE_BIDIRECTIONAL, true },
    },
    .roles_count = UART_SINGLE_WIRE_PINS,
    .split = &uart_pin_protocol,
};

bool uart_is_baud_compatible(uint32_t rx_baud, uint32_t tx_baud) {
    if (tx_baud == UART_BAUD_AUTO)
        return true;

    uint32_t tolerance = tx_baud / UART_BAUD_TOLERANCE_DIVIDER;
    return rx_baud >= tx_baud - tolerance && rx_baud <= tx_baud + tolerance;
}

#define TYPE_UART_PORT_ENDPOINT "uart-port-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(UARTPortEndpoint, UART_PORT_ENDPOINT)

struct UARTPortEndpoint {
    UARTDevice parent_obj;
    UARTPort *port;
};

static void uart_port_endpoint_receive(UARTDevice *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    UARTPort *port = UART_PORT_ENDPOINT(dev)->port;
    if (port->port.flow & QDEV_BUS_PORT_FLOW_ECHO)
        uart_send(dev, byte, baud, frame_end_ns);
    if (port->port.flow & QDEV_BUS_PORT_FLOW_TO_PORT)
        port->ops->receive(port, byte, baud, frame_end_ns);
}

static DeviceState *uart_port_create_endpoint(QDevBusPort *bus_port, Error **_errp) {
    DeviceState *endpoint = qdev_new(TYPE_UART_PORT_ENDPOINT);
    UART_PORT_ENDPOINT(endpoint)->port = container_of(bus_port, UARTPort, port);
    return endpoint;
}

void uart_port_init(DeviceState *dev, UARTPort *port, const char *name, const UARTPortOps *ops) {
    port->ops = ops;
    qdev_init_bus_port(dev, &port->port, name, TYPE_UART_BUS, uart_port_create_endpoint);
}

static UARTDevice *uart_port_get_sender(UARTPort *port) {
    if (!port->port.endpoint || !(port->port.flow & QDEV_BUS_PORT_FLOW_TO_BUS))
        return NULL;
    return UART_DEVICE(port->port.endpoint);
}

void uart_port_start_frame(UARTPort *port, uint8_t byte, int64_t frame_end_ns) {
    UARTDevice *sender = uart_port_get_sender(port);
    if (sender)
        uart_start_frame(sender, byte, frame_end_ns);
}

void uart_port_send(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    UARTDevice *sender = uart_port_get_sender(port);
    if (sender)
        uart_send(sender, byte, baud, frame_end_ns);
}

static void uart_port_endpoint_class_init(ObjectClass *klass, const void *_data) {
    UART_DEVICE_CLASS(klass)->receive = uart_port_endpoint_receive;
}

static bool uart_bus_check_address(BusState *bus, DeviceState *dev, Error **errp) {
    if (bus->num_children && qdev_get_parent_bus(dev) != bus) {
        error_setg(errp, "UART bus '%s' already has a device", bus->name);
        return false;
    }
    return true;
}

static void uart_bus_class_init(ObjectClass *klass, const void *_data) {
    BusClass *bc = BUS_CLASS(klass);
    bc->max_dev = 1;
    bc->check_address = uart_bus_check_address;
}

static void uart_device_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_UART_BUS;
}

static const TypeInfo uart_types[] = {
    {
        .name = TYPE_UART_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(UARTBus),
        .class_init = uart_bus_class_init,
    }, {
        .name = TYPE_UART_DEVICE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(UARTDevice),
        .class_size = sizeof(UARTDeviceClass),
        .class_init = uart_device_class_init,
        .abstract = true,
    }, {
        .name = TYPE_UART_PORT_ENDPOINT,
        .parent = TYPE_UART_DEVICE,
        .instance_size = sizeof(UARTPortEndpoint),
        .class_init = uart_port_endpoint_class_init,
    },
};

DEFINE_TYPES(uart_types)
