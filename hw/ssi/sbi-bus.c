/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/pin-group.h"
#include "hw/ssi/sbi-bus.h"

#define TYPE_SBI_SLAVE_ENDPOINT "sbi-slave-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(SbiSlaveEndpoint, SBI_SLAVE_ENDPOINT)

struct SbiSlaveEndpoint {
    DeviceState parent_obj;
    SbiSlave *slave;
};

enum SbiPin {
    SBI_PIN_SBCK,
    SBI_PIN_SBST,
    SBI_PIN_SBDT,
    SBI_PIN_SLAVE_SBCK,
    SBI_PIN_SLAVE_SBST,
    SBI_PIN_SLAVE_SBDT,
    SBI_PINS,
};

static const PinRole sbi_pin_roles[SBI_PINS] = {
    [SBI_PIN_SBCK] = { "SBCK", SBI_PIN_SLAVE_SBCK, PIN_ROLE_OUTPUT, false },
    [SBI_PIN_SBST] = { "SBST", SBI_PIN_SLAVE_SBST, PIN_ROLE_OUTPUT, false },
    [SBI_PIN_SBDT] = { "SBDT", SBI_PIN_SLAVE_SBDT, PIN_ROLE_BIDIRECTIONAL, true },
    [SBI_PIN_SLAVE_SBCK] = { "SBCK", SBI_PIN_SBCK, PIN_ROLE_INPUT, false, true },
    [SBI_PIN_SLAVE_SBST] = { "SBST", SBI_PIN_SBST, PIN_ROLE_INPUT, false, true },
    [SBI_PIN_SLAVE_SBDT] = { "SBDT", SBI_PIN_SBDT, PIN_ROLE_BIDIRECTIONAL, true, true },
};

static const PinProtocol sbi_pin_protocol = {
    .name = "SBI",
    .roles = sbi_pin_roles,
    .roles_count = SBI_PINS,
};

static void sbi_ignore_level(void *_opaque, int _n, int _level) {
}

void sbi_bus_add_pins(SbiBus *bus, const char *sbck, const char *sbst, const char *sbdt) {
    DeviceState *dev = BUS(bus)->parent;
    const char *lines[SBI_PINS] = {
        [SBI_PIN_SBCK] = sbck,
        [SBI_PIN_SBST] = sbst,
        [SBI_PIN_SBDT] = sbdt,
    };

    qdev_init_gpio_out_named(dev, &bus->sbck, sbck, 1);
    qdev_init_gpio_out_named(dev, &bus->sbst, sbst, 1);
    qdev_init_gpio_out_named(dev, &bus->sbdt, sbdt, 1);
    qdev_init_gpio_in_named(dev, sbi_ignore_level, sbdt, 1);
    pin_group_add_bus(dev, BUS(bus)->name, &sbi_pin_protocol, lines, BUS(bus));
}

static DeviceState *sbi_slave_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    SbiSlavePort *port = container_of(base, SbiSlavePort, parent);
    DeviceState *dev = qdev_new(TYPE_SBI_SLAVE_ENDPOINT);

    SBI_SLAVE_ENDPOINT(dev)->slave = port->slave;
    return dev;
}

void sbi_slave_port_init(SbiSlavePort *port, DeviceState *dev, const char *name, SbiSlave *slave) {
    port->slave = slave;
    qdev_init_bus_port(dev, &port->parent, name, TYPE_SBI_BUS, sbi_slave_port_create_endpoint);
}

void sbi_slave_port_add_pins(SbiSlavePort *port, const char *sbck, const char *sbst, const char *sbdt) {
    DeviceState *dev = port->parent.dev;
    const char *lines[SBI_PINS] = {
        [SBI_PIN_SLAVE_SBCK] = sbck,
        [SBI_PIN_SLAVE_SBST] = sbst,
        [SBI_PIN_SLAVE_SBDT] = sbdt,
    };

    qdev_init_gpio_in_named(dev, sbi_ignore_level, sbck, 1);
    qdev_init_gpio_in_named(dev, sbi_ignore_level, sbst, 1);
    qdev_init_gpio_in_named(dev, sbi_ignore_level, sbdt, 1);
    pin_group_add_port(dev, port->parent.name, &sbi_pin_protocol, lines, port->parent.name);
}

static SbiSlave *sbi_bus_find_slave(SbiBus *bus, uint8_t address) {
    BusChild *child;

    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        SbiSlave *slave = SBI_SLAVE_ENDPOINT(child->child)->slave;

        if (SBI_SLAVE_GET_CLASS(slave)->address == address)
            return slave;
    }
    return NULL;
}

uint8_t sbi_bus_read(SbiBus *bus, uint8_t address, uint8_t reg, int64_t end_ns) {
    SbiSlave *slave = sbi_bus_find_slave(bus, address);

    return slave ? SBI_SLAVE_GET_CLASS(slave)->read(slave, reg, end_ns) : 0xFF;
}

void sbi_bus_write(SbiBus *bus, uint8_t address, uint8_t reg, uint8_t value, int64_t end_ns) {
    SbiSlave *slave = sbi_bus_find_slave(bus, address);

    if (slave)
        SBI_SLAVE_GET_CLASS(slave)->write(slave, reg, value, end_ns);
}

static void sbi_slave_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_SBI_BUS;
}

static const TypeInfo sbi_types[] = {
    {
        .name = TYPE_SBI_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(SbiBus),
    }, {
        .name = TYPE_SBI_SLAVE,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(SbiSlaveClass),
    }, {
        .name = TYPE_SBI_SLAVE_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(SbiSlaveEndpoint),
        .class_init = sbi_slave_endpoint_class_init,
    },
};

DEFINE_TYPES(sbi_types)
