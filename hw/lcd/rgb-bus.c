/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/lcd/rgb-bus.h"

#define TYPE_RGB_SOURCE_ENDPOINT "rgb-source-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(RgbSourceEndpoint, RGB_SOURCE_ENDPOINT)

struct RgbBus {
    BusState parent_obj;
    const RgbReceiverOps *ops;
    void *opaque;
};

struct RgbSourceEndpoint {
    DeviceState parent_obj;
};

const PinProtocol rgb_pin_protocol = {
    .name = "rgb",
    .roles = (const PinRole[RGB_PINS]) {
        [RGB_SIGNAL_PCLK] = { "PCLK", RGB_PIN_RECEIVER + RGB_SIGNAL_PCLK, PIN_ROLE_OUTPUT, false, false, true },
        [RGB_SIGNAL_HSYNC] = { "HSYNC", RGB_PIN_RECEIVER + RGB_SIGNAL_HSYNC, PIN_ROLE_OUTPUT, false },
        [RGB_SIGNAL_VSYNC] = { "VSYNC", RGB_PIN_RECEIVER + RGB_SIGNAL_VSYNC, PIN_ROLE_OUTPUT, false },
        [RGB_SIGNAL_DE] = { "DE", RGB_PIN_RECEIVER + RGB_SIGNAL_DE, PIN_ROLE_OUTPUT, false, false, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_PCLK] = { "PCLK", RGB_SIGNAL_PCLK, PIN_ROLE_INPUT, false },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_HSYNC] = { "HSYNC", RGB_SIGNAL_HSYNC, PIN_ROLE_INPUT, false },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_VSYNC] = { "VSYNC", RGB_SIGNAL_VSYNC, PIN_ROLE_INPUT, false },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_DE] = { "DE", RGB_SIGNAL_DE, PIN_ROLE_INPUT, false },
        [RGB_SIGNAL_D0 + 0] = { "D0", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 0, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 1] = { "D1", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 1, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 2] = { "D2", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 2, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 3] = { "D3", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 3, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 4] = { "D4", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 4, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 5] = { "D5", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 5, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 6] = { "D6", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 6, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 7] = { "D7", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 7, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 8] = { "D8", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 8, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 9] = { "D9", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 9, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 10] = { "D10", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 10, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 11] = { "D11", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 11, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 12] = { "D12", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 12, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 13] = { "D13", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 13, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 14] = { "D14", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 14, PIN_ROLE_OUTPUT, true },
        [RGB_SIGNAL_D0 + 15] = { "D15", RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 15, PIN_ROLE_OUTPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 0] = { "D0", RGB_SIGNAL_D0 + 0, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 1] = { "D1", RGB_SIGNAL_D0 + 1, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 2] = { "D2", RGB_SIGNAL_D0 + 2, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 3] = { "D3", RGB_SIGNAL_D0 + 3, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 4] = { "D4", RGB_SIGNAL_D0 + 4, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 5] = { "D5", RGB_SIGNAL_D0 + 5, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 6] = { "D6", RGB_SIGNAL_D0 + 6, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 7] = { "D7", RGB_SIGNAL_D0 + 7, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 8] = { "D8", RGB_SIGNAL_D0 + 8, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 9] = { "D9", RGB_SIGNAL_D0 + 9, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 10] = { "D10", RGB_SIGNAL_D0 + 10, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 11] = { "D11", RGB_SIGNAL_D0 + 11, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 12] = { "D12", RGB_SIGNAL_D0 + 12, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 13] = { "D13", RGB_SIGNAL_D0 + 13, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 14] = { "D14", RGB_SIGNAL_D0 + 14, PIN_ROLE_INPUT, true },
        [RGB_PIN_RECEIVER + RGB_SIGNAL_D0 + 15] = { "D15", RGB_SIGNAL_D0 + 15, PIN_ROLE_INPUT, true },
    },
    .roles_count = RGB_PINS,
};

RgbBus *rgb_bus_init(DeviceState *parent, const char *name, const RgbReceiverOps *ops, void *opaque) {
    RgbBus *bus = RGB_BUS(qbus_new(TYPE_RGB_BUS, parent, name));

    bus->ops = ops;
    bus->opaque = opaque;
    return bus;
}

static void rgb_bus_handle_pin(void *_opaque, int _n, int _level) {
}

void rgb_bus_add_pins(RgbBus *bus, DeviceState *dev, const char *const lines[RGB_SIGNALS]) {
    const char *roles[RGB_PINS] = { NULL };

    for (int i = 0; i < RGB_SIGNALS; i++) {
        if (!lines[i])
            continue;
        qdev_init_gpio_in_named(dev, rgb_bus_handle_pin, lines[i], 1);
        roles[RGB_PIN_RECEIVER + i] = lines[i];
    }
    pin_group_add_bus(dev, BUS(bus)->name, &rgb_pin_protocol, roles, BUS(bus));
}

static DeviceState *rgb_source_port_create_endpoint(QDevBusPort *_port, Error **_errp) {
    return qdev_new(TYPE_RGB_SOURCE_ENDPOINT);
}

void rgb_source_port_init(RgbSourcePort *port, DeviceState *dev, const char *name) {
    qdev_init_bus_port(dev, &port->parent, name, TYPE_RGB_BUS, rgb_source_port_create_endpoint);
}

void rgb_source_port_add_pins(RgbSourcePort *port, const char *const lines[RGB_SIGNALS]) {
    DeviceState *dev = port->parent.dev;
    const char *roles[RGB_PINS] = { NULL };

    for (int i = 0; i < RGB_SIGNALS; i++) {
        qdev_init_gpio_out_named(dev, &port->pins[i], lines[i], 1);
        roles[i] = lines[i];
    }
    pin_group_add_port(dev, port->parent.name, &rgb_pin_protocol, roles, port->parent.name);
}

void rgb_source_send_frame(RgbSourcePort *port, const RgbFrame *frame) {
    if (!port->parent.endpoint)
        return;

    RgbBus *bus = RGB_BUS(qdev_get_parent_bus(port->parent.endpoint));
    bus->ops->frame(bus->opaque, frame);
}

static void rgb_source_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_RGB_BUS;
}

static const TypeInfo rgb_bus_types[] = {
    {
        .name = TYPE_RGB_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(RgbBus),
    },
    {
        .name = TYPE_RGB_SOURCE_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(RgbSourceEndpoint),
        .class_init = rgb_source_endpoint_class_init,
    },
};

DEFINE_TYPES(rgb_bus_types)
