/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/char/uart-bus.h"
#include "qapi/error.h"

void uart_start_frame(UARTDevice *dev) {
    UARTBus *bus = UART_BUS(qdev_get_parent_bus(DEVICE(dev)));
    if (bus->rx_start)
        bus->rx_start(bus->parent_obj.parent);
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
    },
};

DEFINE_TYPES(uart_types)
