/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/memory-bus.h"
#include "hw/core/qdev.h"
#include "qapi/error.h"
#include "qemu/host-utils.h"
#include "qemu/module.h"

#define TYPE_MEMORY_BUS_ENDPOINT "memory-bus-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(MemoryBusEndpoint, MEMORY_BUS_ENDPOINT)

struct MemoryBusEndpoint {
    DeviceState parent_obj;
    MemoryBusPort *port;
};

static MemoryRegion *memory_bus_port_get_window(MemoryBusPort *port, const char *name, Error **errp) {
    if (!port->wired_pins)
        return port->region;

    g_autofree char *dev_name = qdev_get_human_name(port->parent.dev);
    unsigned wired_count = ctpop32(port->wired_pins);
    uint32_t highest_pins = MAKE_64BIT_MASK(port->address_pin_count - wired_count, wired_count);
    if (port->wired_pins != highest_pins) {
        error_setg(errp, "Device '%s' wires address pins other than its highest ones", dev_name);
        return NULL;
    }

    uint64_t region_size = memory_region_size(port->region);
    uint64_t size = region_size >> wired_count;
    uint64_t offset = (port->pin_levels & port->wired_pins) * (region_size >> port->address_pin_count);
    g_autofree char *alias_name = g_strdup_printf("%s.%s", dev_name, name);
    MemoryRegion *alias = g_new0(MemoryRegion, 1);
    memory_region_init_alias(alias, OBJECT(port->parent.dev), alias_name, port->region, offset, size);
    return alias;
}

MemoryRegion *memory_bus_get_selected(MemoryBus *bus, const char *name, Error **errp) {
    MemoryBusPort *selected = NULL;
    BusChild *child;

    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        MemoryBusPort *port = MEMORY_BUS_ENDPOINT(child->child)->port;
        if (port->ce)
            continue;
        if (selected) {
            g_autofree char *first = qdev_get_human_name(selected->parent.dev);
            g_autofree char *second = qdev_get_human_name(port->parent.dev);
            error_setg(errp, "%s selects both '%s' and '%s'", name, first, second);
            return NULL;
        }
        selected = port;
    }
    return selected ? memory_bus_port_get_window(selected, name, errp) : NULL;
}

static void memory_bus_port_set_ce(void *opaque, int _n, int level) {
    MemoryBusPort *port = opaque;

    port->ce = level;
}

static void memory_bus_port_set_address_pin(void *opaque, int _n, int level) {
    MemoryBusAddressPin *pin = opaque;
    MemoryBusPort *port = pin->port;

    port->wired_pins |= BIT(pin->index);
    port->pin_levels = deposit32(port->pin_levels, pin->index, 1, level);
}

static DeviceState *memory_bus_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    DeviceState *dev = qdev_new(TYPE_MEMORY_BUS_ENDPOINT);

    MEMORY_BUS_ENDPOINT(dev)->port = container_of(base, MemoryBusPort, parent);
    return dev;
}

void memory_bus_port_init(MemoryBusPort *port, DeviceState *dev, MemoryRegion *region, unsigned address_pins) {
    assert(address_pins <= MEMORY_BUS_MAX_ADDRESS_PINS);
    port->region = region;
    port->ce = true;
    port->address_pin_count = address_pins;
    qdev_init_gpio_in_named_with_opaque(dev, memory_bus_port_set_ce, port, "CE", 1);
    for (unsigned i = 0; i < address_pins; i++) {
        g_autofree char *name = g_strdup_printf("A%u", i);
        port->address_pins[i] = (MemoryBusAddressPin) { port, i };
        qdev_init_gpio_in_named_with_opaque(dev, memory_bus_port_set_address_pin, &port->address_pins[i], name, 1);
    }
    qdev_init_bus_port(dev, &port->parent, "BUS", TYPE_MEMORY_BUS, memory_bus_port_create_endpoint);
}

static void memory_bus_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->bus_type = TYPE_MEMORY_BUS;
}

static const TypeInfo memory_bus_types[] = {
    {
        .name = TYPE_MEMORY_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(MemoryBus),
    }, {
        .name = TYPE_MEMORY_BUS_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(MemoryBusEndpoint),
        .class_init = memory_bus_endpoint_class_init,
    },
};

DEFINE_TYPES(memory_bus_types)
