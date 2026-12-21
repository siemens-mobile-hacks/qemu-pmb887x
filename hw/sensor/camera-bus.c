/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/sensor/camera-bus.h"

#define TYPE_CAMERA_SOURCE_ENDPOINT "camera-source-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(CameraSourceEndpoint, CAMERA_SOURCE_ENDPOINT)

struct CameraBus {
    BusState parent_obj;
    const CameraReceiverOps *ops;
    void *opaque;
};

struct CameraSourceEndpoint {
    DeviceState parent_obj;
};

CameraBus *camera_bus_init(DeviceState *parent, const char *name, const CameraReceiverOps *ops, void *opaque) {
    CameraBus *bus = CAMERA_BUS(qbus_new(TYPE_CAMERA_BUS, parent, name));

    bus->ops = ops;
    bus->opaque = opaque;
    return bus;
}

static DeviceState *camera_source_port_create_endpoint(QDevBusPort *_port, Error **_errp) {
    return qdev_new(TYPE_CAMERA_SOURCE_ENDPOINT);
}

void camera_source_port_init(CameraSourcePort *port, DeviceState *dev, const char *name) {
    qdev_init_bus_port(dev, &port->parent, name, TYPE_CAMERA_BUS, camera_source_port_create_endpoint);
}

static CameraBus *camera_source_port_get_bus(CameraSourcePort *port) {
    if (!port->parent.endpoint)
        return NULL;
    return CAMERA_BUS(qdev_get_parent_bus(port->parent.endpoint));
}

const PinProtocol camera_pin_protocol = {
    .name = "camera",
    .roles = (const PinRole[CAMERA_PINS]) {
        [CAMERA_SIGNAL_PCLK] = { "PCLK", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_PCLK, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_HREF] = { "HREF", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_HREF, PIN_ROLE_OUTPUT, false },
        [CAMERA_SIGNAL_VSYNC] = { "VSYNC", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_VSYNC, PIN_ROLE_OUTPUT, false },
        [CAMERA_SIGNAL_D0] = { "D0", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 1] = { "D1", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 1, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 2] = { "D2", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 2, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 3] = { "D3", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 3, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 4] = { "D4", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 4, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 5] = { "D5", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 5, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 6] = { "D6", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 6, PIN_ROLE_OUTPUT, true },
        [CAMERA_SIGNAL_D0 + 7] = { "D7", CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 7, PIN_ROLE_OUTPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_PCLK] = { "PCLK", CAMERA_SIGNAL_PCLK, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_HREF] = { "HREF", CAMERA_SIGNAL_HREF, PIN_ROLE_INPUT, false },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_VSYNC] = { "VSYNC", CAMERA_SIGNAL_VSYNC, PIN_ROLE_INPUT, false },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0] = { "D0", CAMERA_SIGNAL_D0, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 1] = { "D1", CAMERA_SIGNAL_D0 + 1, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 2] = { "D2", CAMERA_SIGNAL_D0 + 2, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 3] = { "D3", CAMERA_SIGNAL_D0 + 3, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 4] = { "D4", CAMERA_SIGNAL_D0 + 4, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 5] = { "D5", CAMERA_SIGNAL_D0 + 5, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 6] = { "D6", CAMERA_SIGNAL_D0 + 6, PIN_ROLE_INPUT, true },
        [CAMERA_PIN_RECEIVER + CAMERA_SIGNAL_D0 + 7] = { "D7", CAMERA_SIGNAL_D0 + 7, PIN_ROLE_INPUT, true },
    },
    .roles_count = CAMERA_PINS,
};

void camera_source_port_add_pins(CameraSourcePort *port, const char *const lines[CAMERA_SIGNALS]) {
    DeviceState *dev = port->parent.dev;
    const char *roles[CAMERA_PINS] = { NULL };

    for (int i = 0; i < CAMERA_SIGNALS; i++) {
        qdev_init_gpio_out_named(dev, &port->pins[i], lines[i], 1);
        roles[i] = lines[i];
    }
    pin_group_add_port(dev, port->parent.name, &camera_pin_protocol, roles, port->parent.name);
}

void camera_source_send_frame(CameraSourcePort *port, const CameraFrame *frame) {
    CameraBus *bus = camera_source_port_get_bus(port);

    if (bus)
        bus->ops->frame(bus->opaque, frame);
}

void camera_source_stop(CameraSourcePort *port) {
    CameraBus *bus = camera_source_port_get_bus(port);

    if (bus)
        bus->ops->stop(bus->opaque);
}

static void camera_source_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_CAMERA_BUS;
}

static const TypeInfo camera_bus_types[] = {
    {
        .name = TYPE_CAMERA_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(CameraBus),
    },
    {
        .name = TYPE_CAMERA_SOURCE_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(CameraSourceEndpoint),
        .class_init = camera_source_endpoint_class_init,
    },
};

DEFINE_TYPES(camera_bus_types)
