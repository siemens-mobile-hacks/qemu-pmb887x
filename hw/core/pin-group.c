/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/core/pinmux.h"
#include "qapi/error.h"
#include "qemu/module.h"

typedef struct PinLinkPath PinLinkPath;
typedef struct PinLink PinLink;
typedef struct PinPort PinPort;
typedef struct PinPortNotifier PinPortNotifier;
typedef struct PinBusPad PinBusPad;

struct PinBuffer {
    Object parent_obj;
    DeviceState *dev;
    char *input;
    char *output;
    bool is_open;
    NotifierList notifiers;
};

struct PinLinkPath {
    bool attached;
    PinPad *pad;
    int alt;
    PinBuffer *buffer;
};

struct PinLink {
    PinGroup *bus_group;
    PinLinkPath *paths;
};

struct PinPort {
    char *name;
    PinLink *active_link;
    unsigned active_flow;
};

struct PinPortNotifier {
    Notifier notifier;
    PinGroup *port_group;
};

struct PinGroup {
    Object parent_obj;
    DeviceState *dev;
    char *name;
    const PinProtocol *protocol;
    char **lines;
    BusState *bus;
    PinPort *ports;
    int ports_count;
    PinPortLinkFunc *link;
    GPtrArray *links;
    GPtrArray *notifiers;
    bool linked;
    bool is_half_duplex;
};

struct PinBusPad {
    Notifier notifier;
    PinBusWatch *watch;
    int role;
    PinLinkPath path;
};

struct PinBusWatch {
    Object parent_obj;
    PinGroup *bus_group;
    GPtrArray *pads;
    PinBusFlowFunc *func;
    void *opaque;
    unsigned flow;
};

PinBuffer *pin_buffer_new(DeviceState *dev, const char *input, const char *output) {
    g_autofree char *child = g_strdup_printf("pin-buffer[%s]", output);
    PinBuffer *buffer = PIN_BUFFER(object_new(TYPE_PIN_BUFFER));

    buffer->dev = dev;
    buffer->input = g_strdup(input);
    buffer->output = g_strdup(output);
    object_property_add_child(OBJECT(dev), child, OBJECT(buffer));
    object_unref(OBJECT(buffer));
    return buffer;
}

void pin_buffer_set_open(PinBuffer *buffer, bool is_open) {
    if (buffer->is_open == is_open)
        return;
    buffer->is_open = is_open;
    notifier_list_notify(&buffer->notifiers, buffer);
}

static PinGroup *pin_group_add(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    BusState *bus,
    const char *const *ports,
    int ports_count
) {
    g_autofree char *child = g_strdup_printf("pin-group[%s]", name);
    PinGroup *group = PIN_GROUP(object_new(TYPE_PIN_GROUP));

    group->dev = dev;
    group->name = g_strdup(name);
    group->protocol = protocol;
    group->lines = g_new0(char *, protocol->roles_count);
    for (unsigned i = 0; i < protocol->roles_count; i++)
        group->lines[i] = g_strdup(lines[i]);
    group->bus = bus;
    group->ports = g_new0(PinPort, ports_count);
    group->ports_count = ports_count;
    for (int i = 0; i < ports_count; i++) {
        group->ports[i].name = g_strdup(ports[i]);
        group->ports[i].active_flow = QDEV_BUS_PORT_FLOW_ALL;
    }
    object_property_add_child(OBJECT(dev), child, OBJECT(group));
    object_unref(OBJECT(group));
    return group;
}

void pin_group_add_bus(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    BusState *bus
) {
    pin_group_add(dev, name, protocol, lines, bus, NULL, 0);
}

void pin_group_add_port(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *port
) {
    pin_group_add(dev, name, protocol, lines, NULL, &port, 1);
}

void pin_group_add_port_link(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *port,
    PinPortLinkFunc *link
) {
    pin_group_add(dev, name, protocol, lines, NULL, &port, 1)->link = link;
}

void pin_group_add_shared_port(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *const *ports,
    int ports_count
) {
    pin_group_add(dev, name, protocol, lines, NULL, ports, ports_count);
}

typedef struct PinGroupSearch PinGroupSearch;

struct PinGroupSearch {
    GPtrArray *groups;
    bool ports;
};

static int pin_group_collect(Object *child, void *opaque) {
    PinGroupSearch *search = opaque;
    PinGroup *group = (PinGroup *) object_dynamic_cast(child, TYPE_PIN_GROUP);

    if (group && (group->ports_count > 0) == search->ports)
        g_ptr_array_add(search->groups, group);
    return 0;
}

static GPtrArray *pin_group_list(DeviceState *dev, bool ports) {
    PinGroupSearch search = {
        .groups = g_ptr_array_new(),
        .ports = ports,
    };

    object_child_foreach(OBJECT(dev), pin_group_collect, &search);
    return search.groups;
}

static char *pin_line_key(DeviceState *dev, const char *line, int n) {
    return g_strdup_printf("%p/%s/%d", dev, line, n);
}

typedef struct PinResolver PinResolver;

struct PinResolver {
    GHashTable *line_nets;
    GHashTable *port_groups;
    GPtrArray *port_order;
};

static GPtrArray *pin_resolver_get_nets(PinResolver *resolver, DeviceState *dev, const char *line) {
    g_autofree char *key = pin_line_key(dev, line, 0);

    return g_hash_table_lookup(resolver->line_nets, key);
}

static void pin_resolver_add_line(PinResolver *resolver, DeviceState *dev, const char *line, int n, PinNet *net) {
    g_autofree char *key = pin_line_key(dev, line, n);
    GPtrArray *nets = g_hash_table_lookup(resolver->line_nets, key);

    if (!nets) {
        nets = g_ptr_array_new();
        g_hash_table_insert(resolver->line_nets, g_steal_pointer(&key), nets);
    }
    g_ptr_array_add(nets, net);
}

static void pin_resolver_add_member(PinNet *net, DeviceState *dev, const char *line, int n, void *opaque) {
    PinResolver *resolver = opaque;
    g_autoptr(GPtrArray) ports = pin_group_list(dev, true);

    pin_resolver_add_line(resolver, dev, line, n, net);
    for (guint i = 0; i < ports->len; i++) {
        if (g_hash_table_add(resolver->port_groups, ports->pdata[i]))
            g_ptr_array_add(resolver->port_order, ports->pdata[i]);
    }
}

static void pin_resolver_add_net(PinNet *net, void *opaque) {
    pin_net_foreach_member(net, pin_resolver_add_member, opaque);
}

typedef struct PinCandidates PinCandidates;

struct PinCandidates {
    PinResolver *resolver;
    const PinProtocol *protocol;
    int role;
    PinBuffer *buffer;
    GPtrArray *bus_groups;
    GArray *paths;
};

static void pin_candidates_add(PinCandidates *candidates, DeviceState *dev, const char *line, PinPad *pad, int alt) {
    g_autoptr(GPtrArray) buses = pin_group_list(dev, false);

    for (guint i = 0; i < buses->len; i++) {
        PinGroup *bus_group = buses->pdata[i];
        const char *peer_line = bus_group->lines[candidates->role];

        if (bus_group->protocol != candidates->protocol || !peer_line || strcmp(peer_line, line) != 0)
            continue;

        PinLinkPath path = {
            .attached = true,
            .pad = pad,
            .alt = alt,
            .buffer = candidates->buffer,
        };
        g_ptr_array_add(candidates->bus_groups, bus_group);
        g_array_append_val(candidates->paths, path);
    }
}

static void pin_candidates_add_pad_function(
    PinPad *pad,
    int alt,
    DeviceState *dev,
    const char *line,
    int _n,
    void *opaque
) {
    pin_candidates_add(opaque, dev, line, pad, alt);
}

typedef struct PinBufferSearch PinBufferSearch;

struct PinBufferSearch {
    PinCandidates *candidates;
    const char *line;
};

static void pin_candidates_add_behind_buffer(PinCandidates *candidates, DeviceState *dev, const char *line);

static void pin_candidates_add_member(PinNet *_net, DeviceState *dev, const char *line, int _n, void *opaque) {
    PinPad *pad = (PinPad *) object_dynamic_cast(OBJECT(dev), TYPE_PIN_PAD);

    if (pad) {
        pin_pad_foreach_function(pad, pin_candidates_add_pad_function, opaque);
    } else {
        pin_candidates_add(opaque, dev, line, NULL, 0);
        pin_candidates_add_behind_buffer(opaque, dev, line);
    }
}

static void pin_candidates_add_line(PinCandidates *candidates, DeviceState *dev, const char *line) {
    GPtrArray *nets = pin_resolver_get_nets(candidates->resolver, dev, line);

    for (guint i = 0; nets && i < nets->len; i++)
        pin_net_foreach_member(nets->pdata[i], pin_candidates_add_member, candidates);
}

static int pin_candidates_add_through_buffer(Object *child, void *opaque) {
    PinBuffer *buffer = (PinBuffer *) object_dynamic_cast(child, TYPE_PIN_BUFFER);
    PinBufferSearch *search = opaque;
    PinCandidates *candidates = search->candidates;

    if (!buffer)
        return 0;

    bool is_bus_output = candidates->protocol->roles[candidates->role].direction == PIN_ROLE_OUTPUT;
    const char *near_line = is_bus_output ? buffer->output : buffer->input;
    const char *far_line = is_bus_output ? buffer->input : buffer->output;
    if (strcmp(near_line, search->line) != 0)
        return 0;

    candidates->buffer = buffer;
    pin_candidates_add_line(candidates, buffer->dev, far_line);
    candidates->buffer = NULL;
    return 0;
}

static void pin_candidates_add_behind_buffer(PinCandidates *candidates, DeviceState *dev, const char *line) {
    PinBufferSearch search = {
        .candidates = candidates,
        .line = line,
    };

    if (candidates->buffer || candidates->protocol->roles[candidates->role].direction == PIN_ROLE_BIDIRECTIONAL)
        return;
    object_child_foreach(OBJECT(dev), pin_candidates_add_through_buffer, &search);
}

static PinLink *pin_link_find(GPtrArray *links, PinGroup *bus_group) {
    for (guint i = 0; i < links->len; i++) {
        PinLink *link = links->pdata[i];

        if (link->bus_group == bus_group)
            return link;
    }
    return NULL;
}

static void pin_link_free(gpointer data) {
    PinLink *link = data;

    g_free(link->paths);
    g_free(link);
}

static void pin_group_intersect_links(PinGroup *port_group, int role, PinResolver *resolver, bool first) {
    const PinProtocol *protocol = port_group->protocol;
    PinCandidates candidates = {
        .resolver = resolver,
        .protocol = protocol,
        .role = protocol->roles[role].peer,
        .bus_groups = g_ptr_array_new(),
        .paths = g_array_new(false, false, sizeof(PinLinkPath)),
    };

    pin_candidates_add_line(&candidates, port_group->dev, port_group->lines[role]);
    if (first) {
        for (guint i = 0; i < candidates.bus_groups->len; i++) {
            if (pin_link_find(port_group->links, candidates.bus_groups->pdata[i]))
                continue;
            PinLink *link = g_new0(PinLink, 1);
            link->bus_group = candidates.bus_groups->pdata[i];
            link->paths = g_new0(PinLinkPath, protocol->roles_count);
            g_ptr_array_add(port_group->links, link);
        }
    }

    for (guint i = 0; i < port_group->links->len;) {
        PinLink *link = port_group->links->pdata[i];
        guint found;

        if (protocol->roles[role].peer_optional && !link->bus_group->lines[candidates.role]) {
            i++;
            continue;
        }
        if (!g_ptr_array_find(candidates.bus_groups, link->bus_group, &found)) {
            g_ptr_array_remove_index(port_group->links, i);
            continue;
        }
        link->paths[role] = g_array_index(candidates.paths, PinLinkPath, found);
        i++;
    }
    g_ptr_array_free(candidates.bus_groups, true);
    g_array_free(candidates.paths, true);
}

static bool pin_link_path_is_active(const PinLinkPath *path, enum PinRoleDirection bus_direction) {
    if (path->buffer && !path->buffer->is_open)
        return false;
    if (!path->pad)
        return true;

    const PinPadSelection *selection = pin_pad_get_selection(path->pad);
    switch (bus_direction) {
        case PIN_ROLE_OUTPUT:
            return selection->output_enable && selection->output_alt == path->alt;
        case PIN_ROLE_INPUT:
        case PIN_ROLE_BIDIRECTIONAL:
            return selection->input_alt == path->alt;
    }
    g_assert_not_reached();
}

static unsigned pin_link_get_flow(PinGroup *port_group, PinLink *link) {
    const PinProtocol *protocol = port_group->protocol;
    unsigned flow = 0;

    for (unsigned i = 0; i < protocol->roles_count; i++) {
        const PinRole *role = &protocol->roles[i];
        const PinRole *peer = &protocol->roles[role->peer];

        if (!role->data || !link->paths[i].attached || !pin_link_path_is_active(&link->paths[i], peer->direction))
            continue;
        switch (role->direction) {
            case PIN_ROLE_OUTPUT:
                flow |= QDEV_BUS_PORT_FLOW_TO_BUS;
                break;
            case PIN_ROLE_INPUT:
                flow |= QDEV_BUS_PORT_FLOW_TO_PORT;
                break;
            case PIN_ROLE_BIDIRECTIONAL:
                flow |= QDEV_BUS_PORT_FLOW_ALL;
                break;
        }
    }
    if (port_group->is_half_duplex && flow == QDEV_BUS_PORT_FLOW_ALL)
        flow |= QDEV_BUS_PORT_FLOW_ECHO;
    return flow;
}

static bool pin_group_update_port(PinGroup *port_group, PinPort *port, PinLink *active, unsigned flow, Error **errp) {
    if (active == port->active_link && flow == port->active_flow)
        return true;

    port->active_link = active;
    port->active_flow = flow;
    if (port_group->link) {
        PinLink *reachable = active ? active : port_group->links->pdata[0];

        port_group->link(port_group->dev, reachable->bus_group->bus, flow);
        return true;
    }
    qdev_bus_port_set_flow(port_group->dev, port->name, flow, &error_abort);
    if (!qdev_bus_port_bind(port_group->dev, port->name, active ? active->bus_group->bus : NULL, errp)) {
        port->active_link = NULL;
        return false;
    }
    return true;
}

static bool pin_group_update_ports(PinGroup *port_group, Error **errp) {
    guint next_link = 0;

    for (int i = 0; i < port_group->ports_count; i++) {
        PinLink *active = NULL;
        unsigned flow = 0;

        while (!flow && next_link < port_group->links->len) {
            active = port_group->links->pdata[next_link++];
            flow = pin_link_get_flow(port_group, active);
        }
        if (!pin_group_update_port(port_group, &port_group->ports[i], flow ? active : NULL, flow, errp))
            return false;
    }
    return true;
}

static void pin_group_handle_path(Notifier *notifier, void *_data) {
    PinPortNotifier *port_notifier = container_of(notifier, PinPortNotifier, notifier);

    pin_group_update_ports(port_notifier->port_group, &error_abort);
}

static PinPortNotifier *pin_group_new_notifier(PinGroup *port_group) {
    PinPortNotifier *port_notifier = g_new0(PinPortNotifier, 1);

    port_notifier->notifier.notify = pin_group_handle_path;
    port_notifier->port_group = port_group;
    g_ptr_array_add(port_group->notifiers, port_notifier);
    return port_notifier;
}

static void pin_group_watch_paths(PinGroup *port_group) {
    g_autoptr(GHashTable) watched = g_hash_table_new(NULL, NULL);

    for (guint i = 0; i < port_group->links->len; i++) {
        PinLink *link = port_group->links->pdata[i];

        for (unsigned role = 0; role < port_group->protocol->roles_count; role++) {
            PinPad *pad = link->paths[role].pad;
            PinBuffer *buffer = link->paths[role].buffer;

            if (pad && g_hash_table_add(watched, pad))
                pin_pad_add_notifier(pad, &pin_group_new_notifier(port_group)->notifier);
            if (buffer && g_hash_table_add(watched, buffer))
                notifier_list_add(&buffer->notifiers, &pin_group_new_notifier(port_group)->notifier);
        }
    }
}

static bool pin_link_is_fixed(PinLink *link, int roles_count) {
    for (int i = 0; i < roles_count; i++) {
        if (link->paths[i].pad || link->paths[i].buffer)
            return false;
    }
    return true;
}

static int pin_group_count_fixed_links(PinGroup *port_group) {
    int count = 0;

    for (guint i = 0; i < port_group->links->len; i++)
        count += pin_link_is_fixed(port_group->links->pdata[i], port_group->protocol->roles_count);
    return count;
}

static void pin_group_free_lines(PinGroup *group) {
    for (unsigned i = 0; i < group->protocol->roles_count; i++)
        g_free(group->lines[i]);
    g_free(group->lines);
}

static void pin_group_split_data_line(PinGroup *port_group, const char *data_line) {
    const PinProtocol *split = port_group->protocol->split;
    char **lines = g_new0(char *, split->roles_count);

    for (unsigned i = 0; i < split->roles_count; i++)
        lines[i] = split->roles[i].data ? g_strdup(data_line) : NULL;
    pin_group_free_lines(port_group);
    port_group->protocol = split;
    port_group->lines = lines;
    port_group->is_half_duplex = true;
}

static void pin_group_detect_joined_lines(PinGroup *port_group, PinResolver *resolver) {
    const PinProtocol *protocol = port_group->protocol;

    if (!protocol->split)
        return;
    for (unsigned i = 0; i < protocol->roles_count; i++) {
        const char *line = port_group->lines[i];
        GPtrArray *nets = line ? pin_resolver_get_nets(resolver, port_group->dev, line) : NULL;

        if (nets && nets->len > 1) {
            pin_group_split_data_line(port_group, line);
            return;
        }
    }
}

static bool pin_group_resolve_port(PinGroup *port_group, PinResolver *resolver, Error **errp) {
    pin_group_detect_joined_lines(port_group, resolver);

    const PinProtocol *protocol = port_group->protocol;
    bool has_data = false;
    bool first = true;

    for (unsigned i = 0; i < protocol->roles_count; i++) {
        if (!port_group->lines[i])
            continue;

        bool is_connected = pin_resolver_get_nets(resolver, port_group->dev, port_group->lines[i]);
        if (!is_connected && protocol->roles[i].required) {
            g_autofree char *dev_name = qdev_get_human_name(port_group->dev);
            error_setg(errp, "%s: %s line '%s' is not connected", dev_name, protocol->name, port_group->lines[i]);
            return false;
        }
        if (!is_connected)
            continue;
        pin_group_intersect_links(port_group, i, resolver, first);
        first = false;
        has_data |= protocol->roles[i].data;
    }
    if (first)
        return true;
    if (!has_data) {
        error_setg(errp, "Pin group '%s' of '%s' has no %s data line on a net",
            port_group->name, object_get_typename(OBJECT(port_group->dev)), protocol->name);
        return false;
    }

    int fixed_count = pin_group_count_fixed_links(port_group);
    if (!port_group->links->len || fixed_count > port_group->ports_count) {
        error_setg(errp, "Pin group '%s' of '%s' reaches no single %s controller: %d found, %d allowed",
            port_group->name, object_get_typename(OBJECT(port_group->dev)), protocol->name,
            fixed_count, port_group->ports_count);
        return false;
    }
    for (guint i = 0; i < port_group->links->len; i++) {
        PinLink *link = port_group->links->pdata[i];

        link->bus_group->linked = true;
    }
    pin_group_watch_paths(port_group);
    return pin_group_update_ports(port_group, errp);
}

static int pin_group_find_linked_bus(Object *child, void *opaque) {
    PinGroup *group = (PinGroup *) object_dynamic_cast(child, TYPE_PIN_GROUP);

    return group && group->bus == opaque && group->linked;
}

bool pin_groups_bus_is_linked(BusState *bus) {
    return object_child_foreach(OBJECT(bus->parent), pin_group_find_linked_bus, bus);
}

static int pin_group_find_role(PinGroup *group, const char *line) {
    for (int i = 0; i < group->protocol->roles_count; i++) {
        if (g_strcmp0(group->lines[i], line) == 0)
            return i;
    }
    return -1;
}

static int pin_group_has_line(Object *child, void *opaque) {
    PinGroup *group = (PinGroup *) object_dynamic_cast(child, TYPE_PIN_GROUP);

    return group && pin_group_find_role(group, opaque) >= 0;
}

bool pin_groups_has_line(DeviceState *dev, const char *line) {
    return object_child_foreach(OBJECT(dev), pin_group_has_line, (gpointer) line);
}

BusState *pin_groups_find_bus(
    DeviceState *dev,
    const char *line,
    DeviceState *bus_dev,
    const char *bus_line,
    const char **port
) {
    g_autoptr(GPtrArray) port_groups = pin_group_list(dev, true);
    g_autoptr(GPtrArray) bus_groups = pin_group_list(bus_dev, false);

    for (guint i = 0; i < port_groups->len; i++) {
        PinGroup *port_group = port_groups->pdata[i];
        int role = pin_group_find_role(port_group, line);

        if (role < 0)
            continue;
        for (guint j = 0; j < bus_groups->len; j++) {
            PinGroup *bus_group = bus_groups->pdata[j];
            const char *peer_line = bus_group->lines[port_group->protocol->roles[role].peer];

            if (bus_group->protocol != port_group->protocol || g_strcmp0(peer_line, bus_line) != 0)
                continue;
            *port = port_group->ports[0].name;
            return bus_group->bus;
        }
    }
    return NULL;
}

bool pin_groups_resolve(PinNetList *nets, Error **errp) {
    PinResolver resolver = {
        .line_nets = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify) g_ptr_array_unref),
        .port_groups = g_hash_table_new(NULL, NULL),
        .port_order = g_ptr_array_new(),
    };
    bool ok = true;

    pin_net_list_foreach(nets, pin_resolver_add_net, &resolver);
    for (guint i = 0; i < resolver.port_order->len && ok; i++)
        ok = pin_group_resolve_port(resolver.port_order->pdata[i], &resolver, errp);
    g_hash_table_destroy(resolver.line_nets);
    g_hash_table_destroy(resolver.port_groups);
    g_ptr_array_free(resolver.port_order, true);
    return ok;
}

static bool pin_bus_watch_carries_role(PinBusWatch *watch, int role) {
    enum PinRoleDirection direction = watch->bus_group->protocol->roles[role].direction;
    bool has_pad = false;

    for (guint i = 0; i < watch->pads->len; i++) {
        PinBusPad *bus_pad = watch->pads->pdata[i];

        if (bus_pad->role != role)
            continue;
        if (pin_link_path_is_active(&bus_pad->path, direction))
            return true;
        has_pad = true;
    }
    return !has_pad;
}

static unsigned pin_bus_watch_get_flow(PinBusWatch *watch) {
    const PinProtocol *protocol = watch->bus_group->protocol;
    unsigned flow = 0;

    for (unsigned i = 0; i < protocol->roles_count; i++) {
        if (!protocol->roles[i].data || !watch->bus_group->lines[i] || !pin_bus_watch_carries_role(watch, i))
            continue;
        switch (protocol->roles[i].direction) {
            case PIN_ROLE_OUTPUT:
                flow |= QDEV_BUS_PORT_FLOW_TO_PORT;
                break;
            case PIN_ROLE_INPUT:
                flow |= QDEV_BUS_PORT_FLOW_TO_BUS;
                break;
            case PIN_ROLE_BIDIRECTIONAL:
                flow |= QDEV_BUS_PORT_FLOW_ALL;
                break;
        }
    }
    return flow;
}

static void pin_bus_watch_handle_pad(Notifier *notifier, void *_data) {
    PinBusWatch *watch = container_of(notifier, PinBusPad, notifier)->watch;
    unsigned flow = pin_bus_watch_get_flow(watch);

    if (flow == watch->flow)
        return;
    watch->flow = flow;
    watch->func(watch->opaque, flow);
}

static void pin_bus_watch_add_function(
    PinPad *pad,
    int alt,
    DeviceState *dev,
    const char *line,
    int _line_index,
    void *opaque
) {
    PinBusWatch *watch = opaque;
    int role = dev == watch->bus_group->dev ? pin_group_find_role(watch->bus_group, line) : -1;

    if (role < 0)
        return;

    PinBusPad *bus_pad = g_new0(PinBusPad, 1);
    bus_pad->notifier.notify = pin_bus_watch_handle_pad;
    bus_pad->watch = watch;
    bus_pad->role = role;
    bus_pad->path.pad = pad;
    bus_pad->path.alt = alt;
    g_ptr_array_add(watch->pads, bus_pad);
    pin_pad_add_notifier(pad, &bus_pad->notifier);
}

static int pin_bus_watch_add_pad(Object *child, void *opaque) {
    PinPad *pad = (PinPad *) object_dynamic_cast(child, TYPE_PIN_PAD);

    if (pad)
        pin_pad_foreach_function(pad, pin_bus_watch_add_function, opaque);
    return 0;
}

static PinGroup *pin_group_find_by_bus(BusState *bus) {
    g_autoptr(GPtrArray) bus_groups = pin_group_list(bus->parent, false);

    for (guint i = 0; i < bus_groups->len; i++) {
        PinGroup *bus_group = bus_groups->pdata[i];

        if (bus_group->bus == bus)
            return bus_group;
    }
    return NULL;
}

PinBusWatch *pin_bus_watch_new(BusState *bus, PinBusFlowFunc *func, void *opaque) {
    PinBusWatch *watch = PIN_BUS_WATCH(object_new(TYPE_PIN_BUS_WATCH));

    watch->bus_group = pin_group_find_by_bus(bus);
    watch->func = func;
    watch->opaque = opaque;
    watch->flow = QDEV_BUS_PORT_FLOW_ALL;
    if (watch->bus_group) {
        object_child_foreach_recursive(object_get_root(), pin_bus_watch_add_pad, watch);
        watch->flow = pin_bus_watch_get_flow(watch);
    }
    func(opaque, watch->flow);
    return watch;
}

static void pin_bus_pad_free(gpointer data) {
    PinBusPad *bus_pad = data;

    notifier_remove(&bus_pad->notifier);
    g_free(bus_pad);
}

static void pin_bus_watch_init(Object *obj) {
    PIN_BUS_WATCH(obj)->pads = g_ptr_array_new_with_free_func(pin_bus_pad_free);
}

static void pin_bus_watch_finalize(Object *obj) {
    g_ptr_array_free(PIN_BUS_WATCH(obj)->pads, true);
}

static void pin_group_init(Object *obj) {
    PinGroup *group = PIN_GROUP(obj);

    group->links = g_ptr_array_new_with_free_func(pin_link_free);
    group->notifiers = g_ptr_array_new();
}

static void pin_group_finalize(Object *obj) {
    PinGroup *group = PIN_GROUP(obj);

    for (guint i = 0; i < group->notifiers->len; i++) {
        PinPortNotifier *port_notifier = group->notifiers->pdata[i];

        notifier_remove(&port_notifier->notifier);
        g_free(port_notifier);
    }
    g_ptr_array_free(group->notifiers, true);
    g_ptr_array_free(group->links, true);
    pin_group_free_lines(group);
    for (int i = 0; i < group->ports_count; i++)
        g_free(group->ports[i].name);
    g_free(group->ports);
    g_free(group->name);
}

static void pin_buffer_init(Object *obj) {
    notifier_list_init(&PIN_BUFFER(obj)->notifiers);
}

static void pin_buffer_finalize(Object *obj) {
    PinBuffer *buffer = PIN_BUFFER(obj);

    g_free(buffer->input);
    g_free(buffer->output);
}

static const TypeInfo pin_group_types[] = {
    {
        .name = TYPE_PIN_BUFFER,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinBuffer),
        .instance_init = pin_buffer_init,
        .instance_finalize = pin_buffer_finalize,
    },
    {
        .name = TYPE_PIN_GROUP,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinGroup),
        .instance_init = pin_group_init,
        .instance_finalize = pin_group_finalize,
    },
    {
        .name = TYPE_PIN_BUS_WATCH,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinBusWatch),
        .instance_init = pin_bus_watch_init,
        .instance_finalize = pin_bus_watch_finalize,
    },
};

DEFINE_TYPES(pin_group_types)
