/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/pin-net.h"
#include "hw/core/split-irq.h"
#include "qapi/error.h"
#include "qemu/module.h"

typedef struct PinNetMember PinNetMember;

struct PinNetMember {
    DeviceState *dev;
    char *line;
    int n;
    Clock *clock;
    bool clock_output;
};

struct PinNet {
    Object parent_obj;
    char *name;
    char *label;
    GArray *members;
    GArray *driver_levels;
    GPtrArray *drivers;
    GPtrArray *receivers;
    bool realized;
    int tie;
    int pull;
    PinNet *pull_supply;
    GPtrArray *pulled_nets;
    NotifierList notifiers;
    int level;
};

struct PinNetList {
    Object parent_obj;
    GHashTable *by_name;
};

static void pin_net_member_clear(gpointer data) {
    PinNetMember *member = data;

    g_free(member->line);
}

static int pin_net_and_levels(PinNet *net, uint8_t low, uint8_t high) {
    bool driven = false;

    for (guint i = 0; i < net->driver_levels->len; i++) {
        uint8_t driver = g_array_index(net->driver_levels, uint8_t, i);

        if (driver == low)
            return 0;
        driven |= driver == high;
    }
    return driven ? 1 : -1;
}

static bool pin_net_has_level(PinNet *net, uint8_t level) {
    for (guint i = 0; i < net->driver_levels->len; i++) {
        if (g_array_index(net->driver_levels, uint8_t, i) == level)
            return true;
    }
    return false;
}

static int pin_net_get_pull(PinNet *net) {
    return net->pull_supply ? net->pull_supply->level : net->pull;
}

static int pin_net_resolve_level(PinNet *net) {
    if (net->tie >= 0)
        return net->tie;

    int level = pin_net_and_levels(net, PIN_NET_LOW, PIN_NET_HIGH);
    if (level >= 0)
        return level;
    level = pin_net_get_pull(net);
    if (level >= 0)
        return level;
    level = pin_net_and_levels(net, PIN_NET_WEAK_LOW, PIN_NET_WEAK_HIGH);
    if (level >= 0)
        return level;
    if (pin_net_has_level(net, PIN_NET_LEAK_LOW))
        return 0;
    return net->level;
}

static void pin_net_update(PinNet *net) {
    int level = pin_net_resolve_level(net);

    if (!net->realized || level < 0 || level == net->level)
        return;
    net->level = level;
    for (guint i = 0; i < net->receivers->len; i++)
        qemu_set_irq(g_ptr_array_index(net->receivers, i), level);
    for (guint i = 0; i < net->pulled_nets->len; i++)
        pin_net_update(g_ptr_array_index(net->pulled_nets, i));
    notifier_list_notify(&net->notifiers, net);
}

static void pin_net_handle_driver(void *opaque, int n, int level) {
    PinNet *net = opaque;

    assert(level >= PIN_NET_LOW && level <= PIN_NET_LEAK_LOW);
    g_array_index(net->driver_levels, uint8_t, n) = level;
    pin_net_update(net);
}

bool pin_net_attach(PinNet *net, DeviceState *dev, const char *line, int n, Error **errp) {
    bool has_output = qdev_has_gpio_out_named(dev, line, n);
    PinNetMember member = {
        .dev = dev,
        .n = n,
    };

    if (n == 0)
        member.clock = qdev_find_clock(dev, line, &member.clock_output);
    if (!qdev_has_gpio_in_named(dev, line, n) && !has_output && !member.clock) {
        error_setg(errp, "Device '%s' has no GPIO line '%s[%d]' for net '%s'",
            object_get_typename(OBJECT(dev)), line, n, net->name);
        return false;
    }
    member.line = g_strdup(line);
    g_array_append_val(net->members, member);
    if (has_output) {
        uint8_t released = PIN_NET_RELEASED;
        qemu_irq driver = qemu_allocate_irq(pin_net_handle_driver, net, net->drivers->len);

        g_array_append_val(net->driver_levels, released);
        g_ptr_array_add(net->drivers, driver);
        split_irq_connect_gpio_out(dev, line, n, driver);
    }
    return true;
}

void pin_net_tie(PinNet *net, bool level) {
    net->tie = level;
}

void pin_net_pull(PinNet *net, bool level) {
    net->pull = level;
}

void pin_net_pull_to(PinNet *net, PinNet *supply) {
    net->pull_supply = supply;
    g_ptr_array_add(supply->pulled_nets, net);
}

int pin_net_get_level(PinNet *net) {
    return net->level;
}

void pin_net_add_notifier(PinNet *net, Notifier *notifier) {
    notifier_list_add(&net->notifiers, notifier);
}

void pin_net_foreach_member(PinNet *net, PinNetMemberFunc *func, void *opaque) {
    for (guint i = 0; i < net->members->len; i++) {
        PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

        func(net, member->dev, member->line, member->n, opaque);
    }
}

void pin_net_list_foreach(PinNetList *list, PinNetFunc *func, void *opaque) {
    g_autoptr(GHashTable) visited = g_hash_table_new(NULL, NULL);
    GHashTableIter iter;
    gpointer value;

    g_hash_table_iter_init(&iter, list->by_name);
    while (g_hash_table_iter_next(&iter, NULL, &value)) {
        if (g_hash_table_add(visited, value))
            func(value, opaque);
    }
}

static void pin_net_collect_receivers(PinNet *net) {
    for (guint i = 0; i < net->members->len; i++) {
        PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

        if (qdev_has_gpio_in_named(member->dev, member->line, member->n))
            g_ptr_array_add(net->receivers, qdev_get_gpio_in_named(member->dev, member->line, member->n));
    }
}

static bool pin_net_connect_clocks(PinNet *net, Error **errp) {
    Clock *source = NULL;

    for (guint i = 0; i < net->members->len; i++) {
        PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

        if (!member->clock || !member->clock_output)
            continue;
        if (source) {
            error_setg(errp, "Net '%s' has more than one clock source", net->name);
            return false;
        }
        source = member->clock;
    }
    for (guint i = 0; i < net->members->len; i++) {
        PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

        if (!member->clock || member->clock_output)
            continue;
        if (source)
            clock_set_source(member->clock, source);
    }
    return true;
}

static bool pin_net_realize(PinNet *net, Error **errp) {
    guint drivers = net->drivers->len;

    pin_net_collect_receivers(net);
    if (net->tie >= 0 && drivers) {
        error_setg(errp, "Net '%s' is tied to %s and also driven", net->name, net->tie ? "VCC" : "GND");
        return false;
    }
    if (net->receivers->len && !drivers && net->tie < 0 && net->pull < 0 && !net->pull_supply) {
        error_setg(errp, "Net '%s' has inputs but no driver", net->name);
        return false;
    }
    if (!pin_net_connect_clocks(net, errp))
        return false;
    net->realized = true;
    pin_net_update(net);
    return true;
}

static void pin_net_realize_one(PinNet *net, void *opaque) {
    Error **errp = opaque;

    if (!*errp)
        pin_net_realize(net, errp);
}

bool pin_net_list_realize(PinNetList *list, Error **errp) {
    Error *err = NULL;

    pin_net_list_foreach(list, pin_net_realize_one, &err);
    if (err) {
        error_propagate(errp, err);
        return false;
    }
    return true;
}

PinNetList *pin_net_list_new(Object *owner, const char *name) {
    Object *list = object_new(TYPE_PIN_NET_LIST);

    object_property_add_child(owner, name, list);
    object_unref(list);
    return PIN_NET_LIST(list);
}

PinNet *pin_net_list_find(PinNetList *list, const char *name) {
    return g_hash_table_lookup(list->by_name, name);
}

PinNet *pin_net_list_find_line(PinNetList *list, DeviceState *dev, const char *line) {
    GHashTableIter iter;
    gpointer value;

    g_hash_table_iter_init(&iter, list->by_name);
    while (g_hash_table_iter_next(&iter, NULL, &value)) {
        PinNet *net = value;

        for (guint i = 0; i < net->members->len; i++) {
            PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

            if (member->dev == dev && member->n == 0 && strcmp(member->line, line) == 0)
                return net;
        }
    }
    return NULL;
}

PinNet *pin_net_list_get(PinNetList *list, const char *name) {
    PinNet *net = pin_net_list_find(list, name);

    if (net)
        return net;
    net = PIN_NET(object_new(TYPE_PIN_NET));
    net->name = g_strdup(name);
    object_property_add_child(OBJECT(list), name, OBJECT(net));
    object_unref(OBJECT(net));
    g_hash_table_insert(list->by_name, g_strdup(name), net);
    return net;
}

PinNet *pin_net_list_get_line(PinNetList *list, DeviceState *dev, const char *line, int n, Error **errp) {
    g_autofree char *path = dev->id ? NULL : object_get_canonical_path(OBJECT(dev));
    const char *owner = dev->id ? dev->id : path;
    g_autofree char *name = n ? g_strdup_printf("%s:%s[%d]", owner, line, n) : g_strdup_printf("%s:%s", owner, line);
    PinNet *net = pin_net_list_find(list, name);

    if (net)
        return net;
    net = pin_net_list_get(list, name);
    if (!pin_net_attach(net, dev, line, n, errp))
        return NULL;
    return net;
}

bool pin_net_list_add_name(PinNetList *list, PinNet *net, const char *name, Error **errp) {
    PinNet *existing = pin_net_list_find(list, name);

    if (existing == net)
        return true;
    if (existing) {
        error_setg(errp, "Net name '%s' is already used by net '%s'", name, existing->name);
        return false;
    }
    g_hash_table_insert(list->by_name, g_strdup(name), net);
    g_free(net->label);
    net->label = g_strdup(name);
    return true;
}

const char *pin_net_get_label(PinNet *net) {
    return net->label ? net->label : net->name;
}

static void pin_net_init(Object *obj) {
    PinNet *net = PIN_NET(obj);

    net->members = g_array_new(false, true, sizeof(PinNetMember));
    g_array_set_clear_func(net->members, pin_net_member_clear);
    net->driver_levels = g_array_new(false, true, sizeof(uint8_t));
    net->drivers = g_ptr_array_new_with_free_func((GDestroyNotify) qemu_free_irq);
    net->receivers = g_ptr_array_new();
    net->pulled_nets = g_ptr_array_new();
    notifier_list_init(&net->notifiers);
    net->tie = -1;
    net->pull = -1;
    net->level = -1;
}

static void pin_net_finalize(Object *obj) {
    PinNet *net = PIN_NET(obj);

    g_ptr_array_free(net->drivers, true);
    g_array_free(net->members, true);
    g_array_free(net->driver_levels, true);
    g_ptr_array_free(net->receivers, true);
    g_ptr_array_free(net->pulled_nets, true);
    g_free(net->name);
    g_free(net->label);
}

static void pin_net_list_init(Object *obj) {
    PinNetList *list = PIN_NET_LIST(obj);

    list->by_name = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
}

static void pin_net_list_finalize(Object *obj) {
    PinNetList *list = PIN_NET_LIST(obj);

    g_hash_table_destroy(list->by_name);
}

static const TypeInfo pin_net_types[] = {
    {
        .name = TYPE_PIN_LOGIC,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(PinLogicClass),
    },
    {
        .name = TYPE_PIN_NET,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinNet),
        .instance_init = pin_net_init,
        .instance_finalize = pin_net_finalize,
    },
    {
        .name = TYPE_PIN_NET_LIST,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinNetList),
        .instance_init = pin_net_list_init,
        .instance_finalize = pin_net_list_finalize,
    },
};

DEFINE_TYPES(pin_net_types)
