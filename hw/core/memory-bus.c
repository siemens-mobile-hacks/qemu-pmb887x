/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/memory-bus.h"
#include "hw/core/qdev.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_MEMORY_BUS_ENDPOINT "memory-bus-endpoint"
OBJECT_DECLARE_SIMPLE_TYPE(MemoryBusEndpoint, MEMORY_BUS_ENDPOINT)

struct MemoryBusEndpoint {
    DeviceState parent_obj;
    MemoryBusPort *port;
};

enum MemoryBusSignal {
    MEMORY_BUS_SIGNAL_D0,
    MEMORY_BUS_SIGNAL_SELECT = MEMORY_BUS_SIGNAL_D0 + MEMORY_BUS_MAX_DATA_LINES,
    MEMORY_BUS_SIGNAL_WR,
    MEMORY_BUS_SIGNAL_RD,
    MEMORY_BUS_SIGNAL_WAIT,
    MEMORY_BUS_SIGNAL_A0,
    MEMORY_BUS_SIGNALS,
};

#define MEMORY_BUS_ROLES (2 * MEMORY_BUS_SIGNALS)
#define DEVICE_ROLE(signal) (MEMORY_BUS_SIGNALS + (signal))

#define DATA_ROLES(n) \
    [MEMORY_BUS_SIGNAL_D0 + (n)] = { \
        .name = "D" #n, \
        .peer = DEVICE_ROLE(MEMORY_BUS_SIGNAL_D0 + (n)), \
        .direction = PIN_ROLE_BIDIRECTIONAL, \
        .data = true, \
    }, \
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_D0 + (n))] = { \
        .name = "D" #n, \
        .peer = MEMORY_BUS_SIGNAL_D0 + (n), \
        .direction = PIN_ROLE_BIDIRECTIONAL, \
        .data = true, \
        .required = true, \
    }

static const PinRole memory_bus_roles[MEMORY_BUS_ROLES] = {
    DATA_ROLES(0), DATA_ROLES(1), DATA_ROLES(2), DATA_ROLES(3),
    DATA_ROLES(4), DATA_ROLES(5), DATA_ROLES(6), DATA_ROLES(7),
    DATA_ROLES(8), DATA_ROLES(9), DATA_ROLES(10), DATA_ROLES(11),
    DATA_ROLES(12), DATA_ROLES(13), DATA_ROLES(14), DATA_ROLES(15),
    DATA_ROLES(16), DATA_ROLES(17), DATA_ROLES(18), DATA_ROLES(19),
    DATA_ROLES(20), DATA_ROLES(21), DATA_ROLES(22), DATA_ROLES(23),
    DATA_ROLES(24), DATA_ROLES(25), DATA_ROLES(26), DATA_ROLES(27),
    DATA_ROLES(28), DATA_ROLES(29), DATA_ROLES(30), DATA_ROLES(31),
    [MEMORY_BUS_SIGNAL_SELECT] = { "CS", DEVICE_ROLE(MEMORY_BUS_SIGNAL_SELECT), PIN_ROLE_OUTPUT },
    [MEMORY_BUS_SIGNAL_WR] = { "WR", DEVICE_ROLE(MEMORY_BUS_SIGNAL_WR), PIN_ROLE_OUTPUT },
    [MEMORY_BUS_SIGNAL_RD] = { "RD", DEVICE_ROLE(MEMORY_BUS_SIGNAL_RD), PIN_ROLE_OUTPUT },
    [MEMORY_BUS_SIGNAL_WAIT] = { "WAIT", DEVICE_ROLE(MEMORY_BUS_SIGNAL_WAIT), PIN_ROLE_INPUT },
    [MEMORY_BUS_SIGNAL_A0] = { "A0", DEVICE_ROLE(MEMORY_BUS_SIGNAL_A0), PIN_ROLE_OUTPUT },
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_SELECT)] = {
        .name = "CS",
        .peer = MEMORY_BUS_SIGNAL_SELECT,
        .direction = PIN_ROLE_INPUT,
        .required = true,
        .peer_optional = true,
    },
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_WR)] = {
        .name = "WR",
        .peer = MEMORY_BUS_SIGNAL_WR,
        .direction = PIN_ROLE_INPUT,
        .required = true,
    },
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_RD)] = {
        .name = "RD",
        .peer = MEMORY_BUS_SIGNAL_RD,
        .direction = PIN_ROLE_INPUT,
        .required = true,
    },
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_WAIT)] = { "WAIT", MEMORY_BUS_SIGNAL_WAIT, PIN_ROLE_OUTPUT },
    [DEVICE_ROLE(MEMORY_BUS_SIGNAL_A0)] = {
        .name = "A0",
        .peer = MEMORY_BUS_SIGNAL_A0,
        .direction = PIN_ROLE_INPUT,
        .required = true,
    },
};

static const PinProtocol memory_bus_protocol = {
    .name = "memory bus",
    .roles = memory_bus_roles,
    .roles_count = MEMORY_BUS_ROLES,
};

static void memory_bus_fill_roles(const char **roles, const MemoryBusPins *pins) {
    assert(pins->data_lines_count <= MEMORY_BUS_MAX_DATA_LINES);
    for (int i = 0; i < pins->data_lines_count; i++)
        roles[MEMORY_BUS_SIGNAL_D0 + i] = pins->data_lines[i];
    roles[MEMORY_BUS_SIGNAL_SELECT] = pins->select;
    roles[MEMORY_BUS_SIGNAL_WR] = pins->write_enable;
    roles[MEMORY_BUS_SIGNAL_RD] = pins->output_enable;
    roles[MEMORY_BUS_SIGNAL_WAIT] = pins->wait;
    if (pins->address_lines_count)
        roles[MEMORY_BUS_SIGNAL_A0] = pins->address_lines[0];
}

typedef struct MemoryBusWatch MemoryBusWatch;

struct MemoryBusWatch {
    Notifier notifier;
    MemoryBus *bus;
    PinNet *net;
};

typedef struct MemoryBusCycle MemoryBusCycle;

struct MemoryBusCycle {
    MemoryBus *bus;
    int select;
    Error *err;
};

typedef struct MemoryBusLineSource MemoryBusLineSource;

struct MemoryBusLineSource {
    MemoryBus *bus;
    int index;
    PinLogic *logic;
    const char *logic_line;
};

static int memory_bus_find_line(const char *const *lines, int count, const char *line) {
    for (int i = 0; i < count; i++) {
        if (strcmp(lines[i], line) == 0)
            return i;
    }
    return -1;
}

static void memory_bus_find_source(PinNet *_net, DeviceState *dev, const char *line, int _n, void *opaque) {
    MemoryBusLineSource *source = opaque;
    MemoryBus *bus = source->bus;

    if (dev == BUS(bus)->parent) {
        source->index = MAX(source->index, memory_bus_find_line(bus->select_lines, bus->select_lines_count, line));
    } else if (object_dynamic_cast(OBJECT(dev), TYPE_PIN_LOGIC) && qdev_has_gpio_out_named(dev, line, 0)) {
        source->logic = PIN_LOGIC(dev);
        source->logic_line = line;
    }
}

static void memory_bus_update(Notifier *notifier, void *_data);

static void memory_bus_watch(MemoryBus *bus, PinNet *net) {
    for (guint i = 0; i < bus->watches->len; i++) {
        MemoryBusWatch *watch = bus->watches->pdata[i];

        if (watch->net == net)
            return;
    }

    MemoryBusWatch *watch = g_new0(MemoryBusWatch, 1);
    watch->notifier.notify = memory_bus_update;
    watch->bus = bus;
    watch->net = PIN_NET(object_ref(OBJECT(net)));
    pin_net_add_notifier(net, &watch->notifier);
    g_ptr_array_add(bus->watches, watch);
}

static void memory_bus_watch_free(gpointer data) {
    MemoryBusWatch *watch = data;

    notifier_remove(&watch->notifier);
    object_unref(OBJECT(watch->net));
    g_free(watch);
}

static bool memory_bus_get_logic_input(DeviceState *dev, const char *line, void *opaque);

static bool memory_bus_get_net_level(MemoryBusCycle *cycle, PinNet *net) {
    MemoryBusLineSource source = {
        .bus = cycle->bus,
        .index = -1,
    };

    pin_net_foreach_member(net, memory_bus_find_source, &source);
    if (source.index >= 0)
        return source.index != cycle->select;
    if (source.logic) {
        PinLogicClass *lc = PIN_LOGIC_GET_CLASS(source.logic);

        return lc->get_output(source.logic, source.logic_line, memory_bus_get_logic_input, cycle);
    }
    memory_bus_watch(cycle->bus, net);
    return pin_net_get_level(net) != 0;
}

static bool memory_bus_get_logic_input(DeviceState *dev, const char *line, void *opaque) {
    MemoryBusCycle *cycle = opaque;
    PinNet *net = pin_net_list_find_line(cycle->bus->nets, dev, line);

    if (net)
        return memory_bus_get_net_level(cycle, net);
    if (!cycle->err) {
        g_autofree char *dev_name = qdev_get_human_name(dev);
        error_setg(&cycle->err, "%s: line '%s' is not connected", dev_name, line);
    }
    return true;
}

static MemoryBusWindow memory_bus_port_get_window(MemoryBusPort *port, MemoryBusCycle *cycle) {
    int bus_lines = port->bus_address_lines;
    int lines = port->pins.address_lines_count;
    MemoryBusWindow window = {
        .region = port->region,
        .size = memory_region_size(port->region) >> (lines - bus_lines),
        .data_lines_count = port->pins.data_lines_count,
        .sdram = port->sdram,
    };

    for (int i = bus_lines; i < lines; i++) {
        if (memory_bus_get_net_level(cycle, port->address_nets[i]))
            window.offset += window.size << (i - bus_lines);
    }
    return window;
}

static bool memory_bus_find_window(MemoryBus *bus, int select, MemoryBusWindow *window, Error **errp) {
    MemoryBusCycle cycle = {
        .bus = bus,
        .select = select,
    };
    MemoryBusPort *selected = NULL;
    BusChild *child;

    *window = (MemoryBusWindow) { };
    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        MemoryBusPort *port = MEMORY_BUS_ENDPOINT(child->child)->port;

        if (memory_bus_get_net_level(&cycle, port->select_net))
            continue;
        if (selected) {
            g_autofree char *first = qdev_get_human_name(selected->parent.dev);
            g_autofree char *second = qdev_get_human_name(port->parent.dev);
            error_free(cycle.err);
            error_setg(errp, "%s selects both '%s' and '%s'", bus->select_lines[select], first, second);
            *window = (MemoryBusWindow) { };
            return false;
        }
        selected = port;
        *window = memory_bus_port_get_window(port, &cycle);
    }
    if (cycle.err) {
        error_propagate(errp, cycle.err);
        return false;
    }
    return true;
}

static void memory_bus_update(Notifier *notifier, void *_data) {
    MemoryBus *bus = container_of(notifier, MemoryBusWatch, notifier)->bus;

    for (int i = 0; i < bus->windows_count; i++) {
        MemoryBusWindow window;
        MemoryBusWindow *current = &bus->windows[i];

        /* Lines that switch one after another may select two devices in between; the bus then reads as empty. */
        memory_bus_find_window(bus, i, &window, NULL);
        if (window.region == current->region && window.offset == current->offset)
            continue;
        *current = window;
        bus->set_window(BUS(bus)->parent, i, current);
    }
}

static void memory_bus_find_address_line(PinNet *_net, DeviceState *dev, const char *line, int _n, void *opaque) {
    MemoryBusLineSource *source = opaque;
    MemoryBus *bus = source->bus;

    if (dev == BUS(bus)->parent)
        source->index = MAX(source->index, memory_bus_find_line(bus->address_lines, bus->address_lines_count, line));
}

static bool memory_bus_resolve_port(MemoryBus *bus, MemoryBusPort *port, Error **errp) {
    DeviceState *dev = port->parent.dev;
    g_autofree char *dev_name = qdev_get_human_name(dev);

    port->select_net = pin_net_list_find_line(bus->nets, dev, port->pins.select);
    port->bus_address_lines = 0;
    for (int i = 0; i < port->pins.address_lines_count; i++) {
        const char *line = port->pins.address_lines[i];
        PinNet *net = pin_net_list_find_line(bus->nets, dev, line);
        MemoryBusLineSource source = {
            .bus = bus,
            .index = -1,
        };

        if (!net) {
            error_setg(errp, "%s: address line '%s' is not connected", dev_name, line);
            return false;
        }
        port->address_nets[i] = net;
        pin_net_foreach_member(net, memory_bus_find_address_line, &source);
        if (source.index < 0)
            continue;
        if (source.index != i || port->bus_address_lines != i) {
            error_setg(errp, "%s: address line '%s' is wired out of order to '%s'",
                dev_name, line, bus->address_lines[source.index]);
            return false;
        }
        port->bus_address_lines++;
    }
    return true;
}

bool memory_bus_resolve(MemoryBus *bus, PinNetList *nets, Error **errp) {
    BusChild *child;

    bus->nets = nets;
    QTAILQ_FOREACH(child, &BUS(bus)->children, sibling) {
        if (!memory_bus_resolve_port(bus, MEMORY_BUS_ENDPOINT(child->child)->port, errp))
            return false;
    }
    for (int i = 0; i < bus->windows_count; i++) {
        if (!memory_bus_find_window(bus, i, &bus->windows[i], errp))
            return false;
    }
    for (int i = 0; i < bus->windows_count; i++)
        bus->set_window(BUS(bus)->parent, i, &bus->windows[i]);
    return true;
}

MemoryBus *memory_bus_new(DeviceState *dev, const char *name, const MemoryBusPins *pins) {
    MemoryBus *bus = MEMORY_BUS(qbus_new(TYPE_MEMORY_BUS, dev, name));
    const char *roles[MEMORY_BUS_ROLES] = { };

    bus->address_lines = pins->address_lines;
    bus->address_lines_count = pins->address_lines_count;
    memory_bus_fill_roles(roles, pins);
    pin_group_add_bus(dev, name, &memory_bus_protocol, roles, BUS(bus));
    return bus;
}

void memory_bus_set_select_lines(
    MemoryBus *bus,
    const char *const *lines,
    int count,
    MemoryBusWindowFunc *set_window
) {
    assert(count <= MEMORY_BUS_MAX_SELECT_LINES);
    bus->select_lines = lines;
    bus->select_lines_count = count;
    bus->set_window = set_window;
    bus->windows_count = count;
}

void memory_bus_map_device(MemoryBus *bus, MemoryBusWindowFunc *set_window) {
    assert(!bus->select_lines_count);
    bus->set_window = set_window;
    bus->windows_count = 1;
}

void memory_bus_set_write_address_fixed(MemoryBus *bus, int select, bool is_fixed) {
    assert(select < bus->windows_count);
    bus->is_write_address_fixed[select] = is_fixed;
}

hwaddr memory_bus_port_get_write_step(MemoryBusPort *port, hwaddr offset) {
    MemoryBus *bus = MEMORY_BUS(port->parent.bus);

    for (int i = 0; i < bus->windows_count; i++) {
        MemoryBusWindow *window = &bus->windows[i];
        bool is_in_window = offset >= window->offset && offset - window->offset < window->size;

        if (window->region == port->region && is_in_window)
            return bus->is_write_address_fixed[i] ? 0 : sizeof(uint16_t);
    }
    return sizeof(uint16_t);
}

static MemoryRegion *memory_bus_get_region(MemoryBus *bus) {
    BusChild *child = QTAILQ_FIRST(&BUS(bus)->children);
    MemoryRegion *region = child ? MEMORY_BUS_ENDPOINT(child->child)->port->region : NULL;

    return region && region->enabled ? region : NULL;
}

uint16_t memory_bus_read(MemoryBus *bus, uint32_t address) {
    MemoryRegion *region = memory_bus_get_region(bus);
    uint64_t value = UINT16_MAX;

    if (region)
        memory_region_dispatch_read(region, address * sizeof(uint16_t), &value, MO_LEUW, MEMTXATTRS_UNSPECIFIED);
    return value;
}

void memory_bus_write(MemoryBus *bus, uint32_t address, uint16_t value) {
    MemoryRegion *region = memory_bus_get_region(bus);

    if (region)
        memory_region_dispatch_write(region, address * sizeof(uint16_t), value, MO_LEUW, MEMTXATTRS_UNSPECIFIED);
}

static void memory_bus_port_handle_line(void *_opaque, int _n, int _level) {
}

static void memory_bus_port_add_line(DeviceState *dev, const char *line) {
    if (line && !qdev_has_gpio_in_named(dev, line, 0))
        qdev_init_gpio_in_named(dev, memory_bus_port_handle_line, line, 1);
}

static DeviceState *memory_bus_port_create_endpoint(QDevBusPort *base, Error **_errp) {
    DeviceState *dev = qdev_new(TYPE_MEMORY_BUS_ENDPOINT);

    MEMORY_BUS_ENDPOINT(dev)->port = container_of(base, MemoryBusPort, parent);
    return dev;
}

void memory_bus_port_init(
    MemoryBusPort *port,
    DeviceState *dev,
    const char *name,
    MemoryRegion *region,
    const MemoryBusPins *pins
) {
    const char *roles[MEMORY_BUS_ROLES] = { };

    assert(pins->address_lines_count <= MEMORY_BUS_MAX_ADDRESS_LINES);
    port->region = region;
    port->pins = *pins;
    memory_bus_port_add_line(dev, pins->select);
    memory_bus_port_add_line(dev, pins->write_enable);
    memory_bus_port_add_line(dev, pins->output_enable);
    for (int i = 0; i < pins->data_lines_count; i++)
        memory_bus_port_add_line(dev, pins->data_lines[i]);
    for (int i = 0; i < pins->address_lines_count; i++)
        memory_bus_port_add_line(dev, pins->address_lines[i]);

    memory_bus_fill_roles(&roles[MEMORY_BUS_SIGNALS], pins);
    qdev_init_bus_port(dev, &port->parent, name, TYPE_MEMORY_BUS, memory_bus_port_create_endpoint);
    pin_group_add_port(dev, name, &memory_bus_protocol, roles, name);
}

static bool memory_bus_check_address(BusState *qbus, DeviceState *_dev, Error **errp) {
    if (!MEMORY_BUS(qbus)->select_lines_count && !QTAILQ_EMPTY(&qbus->children)) {
        error_setg(errp, "Memory bus '%s' already has a device", qbus->name);
        return false;
    }
    return true;
}

static void memory_bus_init(Object *obj) {
    MEMORY_BUS(obj)->watches = g_ptr_array_new_with_free_func(memory_bus_watch_free);
}

static void memory_bus_finalize(Object *obj) {
    g_ptr_array_free(MEMORY_BUS(obj)->watches, true);
}

static void memory_bus_class_init(ObjectClass *klass, const void *_data) {
    BUS_CLASS(klass)->check_address = memory_bus_check_address;
}

static void memory_bus_endpoint_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->bus_type = TYPE_MEMORY_BUS;
    dc->user_creatable = false;
}

static const TypeInfo memory_bus_types[] = {
    {
        .name = TYPE_MEMORY_BUS,
        .parent = TYPE_BUS,
        .instance_size = sizeof(MemoryBus),
        .instance_init = memory_bus_init,
        .instance_finalize = memory_bus_finalize,
        .class_init = memory_bus_class_init,
    },
    {
        .name = TYPE_MEMORY_BUS_ENDPOINT,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(MemoryBusEndpoint),
        .class_init = memory_bus_endpoint_class_init,
    },
};

DEFINE_TYPES(memory_bus_types)
