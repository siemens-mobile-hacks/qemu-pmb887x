/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/static-memory-bus.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_STATIC_MEMORY_ENDPOINT "static-memory-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(StaticMemoryEndpoint, STATIC_MEMORY_ENDPOINT)

struct StaticMemoryEndpoint {
    DeviceState parent_obj;
    StaticMemoryTarget *target;
};

static StaticMemoryTarget *static_memory_bus_get_target(StaticMemoryBus *bus) {
    BusChild *child = QTAILQ_FIRST(&BUS(bus)->children);

    return child ? STATIC_MEMORY_ENDPOINT(child->child)->target : NULL;
}

StaticMemoryBus *static_memory_bus_new(DeviceState *parent, const char *name) {
    return STATIC_MEMORY_BUS(qbus_new(TYPE_STATIC_MEMORY_BUS, parent, name));
}

uint16_t static_memory_bus_read(StaticMemoryBus *bus, bool address) {
    StaticMemoryTarget *target = static_memory_bus_get_target(bus);

    return target ? STATIC_MEMORY_TARGET_GET_CLASS(target)->read(target, address) : UINT16_MAX;
}

void static_memory_bus_write(StaticMemoryBus *bus, bool address, uint16_t value) {
    StaticMemoryTarget *target = static_memory_bus_get_target(bus);

    if (target)
        STATIC_MEMORY_TARGET_GET_CLASS(target)->write(target, address, value);
}

static DeviceState *static_memory_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    StaticMemoryPort *port = container_of(base, StaticMemoryPort, parent);
    DeviceState *dev = qdev_new(TYPE_STATIC_MEMORY_ENDPOINT);

    STATIC_MEMORY_ENDPOINT(dev)->target = port->target;
    return dev;
}

void static_memory_port_init(
    StaticMemoryPort *port,
    DeviceState *dev,
    const char *name,
    StaticMemoryTarget *target
) {
    port->target = target;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_STATIC_MEMORY_BUS, static_memory_port_create_endpoint);
}

const PinProtocol static_memory_pin_protocol = {
    .name = "static memory",
    .roles = (const PinRole[STATIC_MEMORY_PINS]) {
        [STATIC_MEMORY_SIGNAL_CS] = { "CS", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_CS, PIN_ROLE_OUTPUT, false },
        [STATIC_MEMORY_SIGNAL_WR] = { "WR", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_WR, PIN_ROLE_OUTPUT, false },
        [STATIC_MEMORY_SIGNAL_RD] = { "RD", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_RD, PIN_ROLE_OUTPUT, false },
        [STATIC_MEMORY_SIGNAL_WAIT] = { "WAIT", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_WAIT, PIN_ROLE_INPUT, false },
        [STATIC_MEMORY_SIGNAL_ADDRESS] = { "ADDRESS", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_ADDRESS, PIN_ROLE_OUTPUT, false },
        [STATIC_MEMORY_SIGNAL_D0] = { "D0", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 1] = { "D1", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 1, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 2] = { "D2", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 2, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 3] = { "D3", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 3, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 4] = { "D4", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 4, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 5] = { "D5", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 5, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 6] = { "D6", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 6, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 7] = { "D7", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 7, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 8] = { "D8", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 8, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 9] = { "D9", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 9, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 10] = { "D10", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 10, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 11] = { "D11", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 11, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 12] = { "D12", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 12, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 13] = { "D13", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 13, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 14] = { "D14", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 14, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_SIGNAL_D0 + 15] = { "D15", STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 15, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_CS] = { "CS", STATIC_MEMORY_SIGNAL_CS, PIN_ROLE_INPUT, false },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_WR] = { "WR", STATIC_MEMORY_SIGNAL_WR, PIN_ROLE_INPUT, false },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_RD] = { "RD", STATIC_MEMORY_SIGNAL_RD, PIN_ROLE_INPUT, false },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_WAIT] = { "WAIT", STATIC_MEMORY_SIGNAL_WAIT, PIN_ROLE_OUTPUT, false },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_ADDRESS] = { "ADDRESS", STATIC_MEMORY_SIGNAL_ADDRESS, PIN_ROLE_INPUT, false },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0] = { "D0", STATIC_MEMORY_SIGNAL_D0, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 1] = { "D1", STATIC_MEMORY_SIGNAL_D0 + 1, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 2] = { "D2", STATIC_MEMORY_SIGNAL_D0 + 2, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 3] = { "D3", STATIC_MEMORY_SIGNAL_D0 + 3, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 4] = { "D4", STATIC_MEMORY_SIGNAL_D0 + 4, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 5] = { "D5", STATIC_MEMORY_SIGNAL_D0 + 5, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 6] = { "D6", STATIC_MEMORY_SIGNAL_D0 + 6, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 7] = { "D7", STATIC_MEMORY_SIGNAL_D0 + 7, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 8] = { "D8", STATIC_MEMORY_SIGNAL_D0 + 8, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 9] = { "D9", STATIC_MEMORY_SIGNAL_D0 + 9, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 10] = { "D10", STATIC_MEMORY_SIGNAL_D0 + 10, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 11] = { "D11", STATIC_MEMORY_SIGNAL_D0 + 11, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 12] = { "D12", STATIC_MEMORY_SIGNAL_D0 + 12, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 13] = { "D13", STATIC_MEMORY_SIGNAL_D0 + 13, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 14] = { "D14", STATIC_MEMORY_SIGNAL_D0 + 14, PIN_ROLE_BIDIRECTIONAL, true },
        [STATIC_MEMORY_PIN_TARGET + STATIC_MEMORY_SIGNAL_D0 + 15] = { "D15", STATIC_MEMORY_SIGNAL_D0 + 15, PIN_ROLE_BIDIRECTIONAL, true },
    },
    .roles_count = STATIC_MEMORY_PINS,
};

static bool static_memory_bus_check_address(BusState *bus, DeviceState *_dev, Error **errp) {
    if (!QTAILQ_EMPTY(&bus->children)) {
        error_setg(errp, "Static memory bus '%s' already has a device", bus->name);
        return false;
    }
    return true;
}

static void static_memory_bus_class_init(ObjectClass *klass, const void *_data) {
    BUS_CLASS(klass)->check_address = static_memory_bus_check_address;
}

static void static_memory_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->bus_type = TYPE_STATIC_MEMORY_BUS;
    dc->user_creatable = false;
}

static const TypeInfo static_memory_port_types[] = {
    {
        .name = TYPE_STATIC_MEMORY_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(StaticMemoryBus),
        .class_init = static_memory_bus_class_init,
    },
    {
        .name = TYPE_STATIC_MEMORY_TARGET,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(StaticMemoryTargetClass),
    },
    {
        .name = TYPE_STATIC_MEMORY_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(StaticMemoryEndpoint),
        .class_init = static_memory_endpoint_class_init,
    },
};

DEFINE_TYPES(static_memory_port_types)
