/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/bus-port.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "hw/usb/slave.h"
#include "hw/usb/slave-host.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_USB_SLAVE_BUS "usb-slave-bus"
#define TYPE_USB_SLAVE_ENDPOINT "usb-slave-endpoint"

OBJECT_DECLARE_SIMPLE_TYPE(USBSlaveBus, USB_SLAVE_BUS)
OBJECT_DECLARE_SIMPLE_TYPE(USBSlavePort, USB_SLAVE_PORT)

struct USBSlaveBus {
    BusState parent_obj;
    const USBSlaveOps *ops;
    void *device;
    USBSlavePort *port;
    bool enabled;
    USBSlaveLink link;
};

#define USB_SLAVE_PORT_VBUS_MV 5000
#define USB_SLAVE_PORT_VBUS_OHMS 0.1

struct USBSlavePort {
    DeviceState parent_obj;
    QDevBusPort device;
    USBSlaveHost *host;
    PowerInput power;
    bool pullup;
    PowerOutput vbus;
    qemu_irq dplus;
    qemu_irq dminus;
};

USBSlaveBus *usb_slave_bus_init(DeviceState *parent, const char *name, const USBSlaveOps *ops, void *device) {
    USBSlaveBus *bus = USB_SLAVE_BUS(qbus_new(TYPE_USB_SLAVE_BUS, parent, name));
    bus->ops = ops;
    bus->device = device;
    return bus;
}

static void usb_slave_bus_update(USBSlaveBus *bus) {
    USBSlavePort *port = bus->port;
    USBSlaveLink link = bus->enabled ? USB_SLAVE_DISCONNECTED : USB_SLAVE_DISABLED;
    if (bus->enabled && port && port->host && power_input_is_on(&port->power) && port->pullup)
        link = USB_SLAVE_ATTACHED;
    if (link == bus->link)
        return;

    bus->link = link;
    if (port && port->host)
        usb_slave_set_attached(port->host, link == USB_SLAVE_ATTACHED);
    bus->ops->link_changed(bus->device, link);
}

void usb_slave_bus_set_enabled(USBSlaveBus *bus, bool enabled) {
    bus->enabled = enabled;
    usb_slave_bus_update(bus);
}

static void usb_slave_endpoint_realize(DeviceState *dev, Error **errp) {
    USBSlaveBus *bus = USB_SLAVE_BUS(qdev_get_parent_bus(dev));
    USBSlavePort *port = USB_SLAVE_PORT(OBJECT(dev)->parent);
    if (bus->port) {
        error_setg(errp, "USB slave bus already has a port");
        return;
    }
    if (port->host && !usb_slave_bind(port->host, bus->ops, bus->device, errp))
        return;

    bus->port = port;
    usb_slave_bus_update(bus);
}

static void usb_slave_endpoint_unrealize(DeviceState *dev) {
    USBSlaveBus *bus = USB_SLAVE_BUS(qdev_get_parent_bus(dev));
    if (bus->port->host)
        usb_slave_unbind(bus->port->host);
    bus->port = NULL;
    usb_slave_bus_update(bus);
}

static void usb_slave_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->user_creatable = false;
    dc->bus_type = TYPE_USB_SLAVE_BUS;
    dc->realize = usb_slave_endpoint_realize;
    dc->unrealize = usb_slave_endpoint_unrealize;
}

static DeviceState *usb_slave_port_create_endpoint(QDevBusPort *_port, Error **_errp) {
    return qdev_new(TYPE_USB_SLAVE_ENDPOINT);
}

static void usb_slave_port_update(USBSlavePort *port) {
    if (port->device.endpoint)
        usb_slave_bus_update(USB_SLAVE_BUS(port->device.bus));
}

/* USB 2.0 specification, section 7.1.5: the voltage of the D+ pull-up. */
static const PowerInputSpec usb_slave_port_power = {
    .name = "POWER",
    .min_mv = 3000,
    .max_mv = 3600,
};

static void usb_slave_port_handle_power(PowerInput *input) {
    usb_slave_port_update(container_of(input, USBSlavePort, power));
}

static void usb_slave_port_set_pullup(void *opaque, int _id, int level) {
    USBSlavePort *port = opaque;
    port->pullup = level;
    usb_slave_port_update(port);
}

const PinProtocol usb_pin_protocol = {
    .name = "USB",
    .roles = (const PinRole[USB_PINS]) {
        [USB_PIN_DEVICE_DPLUS] = { "D+", USB_PIN_PORT_DPLUS, PIN_ROLE_BIDIRECTIONAL, false },
        [USB_PIN_DEVICE_DMINUS] = { "D-", USB_PIN_PORT_DMINUS, PIN_ROLE_BIDIRECTIONAL, false },
        [USB_PIN_PORT_DPLUS] = { "D+", USB_PIN_DEVICE_DPLUS, PIN_ROLE_BIDIRECTIONAL, true },
        [USB_PIN_PORT_DMINUS] = { "D-", USB_PIN_DEVICE_DMINUS, PIN_ROLE_BIDIRECTIONAL, true },
    },
    .roles_count = USB_PINS,
};

static void usb_slave_port_handle_data(void *_opaque, int _id, int _level) {
}

static void usb_slave_port_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    USBSlavePort *port = USB_SLAVE_PORT(obj);
    port->pullup = true;
    power_input_init(&port->power, dev, &usb_slave_port_power, usb_slave_port_handle_power);
    qdev_init_gpio_in_named(dev, usb_slave_port_set_pullup, "PULLUP", 1);
    qdev_init_bus_port(dev, &port->device, "DEVICE", TYPE_USB_SLAVE_BUS, usb_slave_port_create_endpoint);

    static const char *const lines[USB_PINS] = {
        [USB_PIN_PORT_DPLUS] = "DPLUS",
        [USB_PIN_PORT_DMINUS] = "DMINUS",
    };
    power_output_init(&port->vbus, dev, "VBUS", USB_SLAVE_PORT_VBUS_OHMS);
    power_output_set(&port->vbus, USB_SLAVE_PORT_VBUS_MV);
    qdev_init_gpio_in_named(dev, usb_slave_port_handle_data, "DPLUS", 1);
    qdev_init_gpio_in_named(dev, usb_slave_port_handle_data, "DMINUS", 1);
    qdev_init_gpio_out_named(dev, &port->dplus, "DPLUS", 1);
    qdev_init_gpio_out_named(dev, &port->dminus, "DMINUS", 1);
    pin_group_add_port(dev, "DEVICE", &usb_pin_protocol, lines, "DEVICE");
}

static const Property usb_slave_port_properties[] = {
    DEFINE_PROP_LINK("host", USBSlavePort, host, TYPE_USB_SLAVE_HOST, USBSlaveHost *),
};

static void usb_slave_port_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->user_creatable = false;
    device_class_set_props(dc, usb_slave_port_properties);
}

static const TypeInfo usb_slave_port_types[] = {
    {
        .name = TYPE_USB_SLAVE_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(USBSlaveBus),
    }, {
        .name = TYPE_USB_SLAVE_ENDPOINT,
        .parent = TYPE_DEVICE,
        .class_init = usb_slave_endpoint_class_init,
    }, {
        .name = TYPE_USB_SLAVE_PORT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(USBSlavePort),
        .instance_init = usb_slave_port_init,
        .class_init = usb_slave_port_class_init,
    },
};

DEFINE_TYPES(usb_slave_port_types)
