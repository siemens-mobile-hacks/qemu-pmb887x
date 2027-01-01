/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/pin-net.h"
#include "hw/core/split-irq.h"
#include "qapi/error.h"
#include "qemu/cutils.h"
#include "qemu/log.h"
#include "qemu/module.h"

typedef struct PinNetMember PinNetMember;
typedef struct PinNetDrive PinNetDrive;
typedef struct PinNetSwitchBinding PinNetSwitchBinding;

struct PinNetMember {
    DeviceState *dev;
    char *line;
    int n;
    Clock *clock;
    bool clock_output;
    PinLevelSource *level_source;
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
    GPtrArray *switches;
    PinSupply *supply_source;
    GPtrArray *supply_sinks;
    NotifierList notifiers;
    int level;
};

struct PinSwitchLines {
    Object parent_obj;
    char *prefix;
    unsigned count;
};

struct PinSwitch {
    Object parent_obj;
    char *lines[2];
    PinNet *nets[2];
    bool is_closed;
};

struct PinSupply {
    Object parent_obj;
    PinSupplyFunc *func;
    void *opaque;
    PinNet *net;
    uint32_t millivolts;
};

/* The levels, as BIT(level), that the members of joined nets set in each class of strength. */
struct PinNetDrive {
    uint8_t ties;
    uint8_t strong;
    uint8_t pulls;
    uint8_t weak;
    bool is_leaking_low;
};

struct PinNetSwitchBinding {
    PinNet *net;
    const char *line;
};

struct PinNetList {
    Object parent_obj;
    GHashTable *by_name;
};

static void pin_net_member_clear(gpointer data) {
    PinNetMember *member = data;

    g_free(member->line);
}

static int pin_net_get_pull(PinNet *net) {
    return net->pull_supply ? net->pull_supply->level : net->pull;
}

static void pin_net_add_level(uint8_t *levels, int level) {
    if (level >= 0)
        *levels |= BIT(level);
}

static int pin_net_and_levels(uint8_t levels) {
    if (levels & BIT(0))
        return 0;
    if (levels & BIT(1))
        return 1;
    return -1;
}

static void pin_net_add_drive(PinNetDrive *drive, PinNet *net) {
    pin_net_add_level(&drive->ties, net->supply_source ? net->supply_source->millivolts > 0 : net->tie);
    pin_net_add_level(&drive->pulls, pin_net_get_pull(net));
    for (guint i = 0; i < net->driver_levels->len; i++) {
        switch (g_array_index(net->driver_levels, uint8_t, i)) {
            case PIN_NET_LOW:
                pin_net_add_level(&drive->strong, 0);
                break;
            case PIN_NET_HIGH:
                pin_net_add_level(&drive->strong, 1);
                break;
            case PIN_NET_WEAK_LOW:
                pin_net_add_level(&drive->weak, 0);
                break;
            case PIN_NET_WEAK_HIGH:
                pin_net_add_level(&drive->weak, 1);
                break;
            case PIN_NET_LEAK_LOW:
                drive->is_leaking_low = true;
                break;
        }
    }
}

static int pin_net_resolve_drive(const PinNetDrive *drive) {
    const uint8_t classes[] = { drive->ties, drive->strong, drive->pulls, drive->weak };

    for (size_t i = 0; i < ARRAY_SIZE(classes); i++) {
        int level = pin_net_and_levels(classes[i]);
        if (level >= 0)
            return level;
    }
    return drive->is_leaking_low ? 0 : -1;
}

static int pin_net_resolve(PinNet *net, PinNet **nets, guint count) {
    PinNetDrive drive = { 0 };

    for (guint i = 0; i < count; i++)
        pin_net_add_drive(&drive, nets[i]);

    bool is_shorted = drive.ties == (BIT(0) | BIT(1)) || (drive.ties && (drive.strong & ~drive.ties));
    if (is_shorted)
        qemu_log_mask(LOG_GUEST_ERROR, "Net '%s': a tie to GND or VCC meets the other level\n", pin_net_get_label(net));
    return pin_net_resolve_drive(&drive);
}

static void pin_net_collect_group(PinNet *net, GPtrArray *group) {
    g_ptr_array_add(group, net);
    for (guint i = 0; i < group->len; i++) {
        PinNet *member = g_ptr_array_index(group, i);

        for (guint j = 0; j < member->switches->len; j++) {
            PinSwitch *sw = g_ptr_array_index(member->switches, j);
            PinNet *other = sw->nets[0] == member ? sw->nets[1] : sw->nets[0];

            if (sw->is_closed && other && !g_ptr_array_find(group, other, NULL))
                g_ptr_array_add(group, other);
        }
    }
}

static void pin_net_update(PinNet *net);

static void pin_net_set_level(PinNet *net, int level) {
    if (!net->realized || level < 0 || level == net->level)
        return;
    net->level = level;
    for (guint i = 0; i < net->receivers->len; i++)
        qemu_set_irq(g_ptr_array_index(net->receivers, i), level);
    for (guint i = 0; i < net->pulled_nets->len; i++)
        pin_net_update(g_ptr_array_index(net->pulled_nets, i));
    notifier_list_notify(&net->notifiers, net);
}

static void pin_net_update(PinNet *net) {
    if (!net->switches->len) {
        pin_net_set_level(net, pin_net_resolve(net, &net, 1));
        return;
    }

    g_autoptr(GPtrArray) group = g_ptr_array_new();
    pin_net_collect_group(net, group);
    int level = pin_net_resolve(net, (PinNet **) group->pdata, group->len);
    for (guint i = 0; i < group->len; i++)
        pin_net_set_level(g_ptr_array_index(group, i), level);
}

static void pin_net_handle_driver(void *opaque, int n, int level) {
    PinNet *net = opaque;

    assert(level >= PIN_NET_LOW && level <= PIN_NET_LEAK_LOW);
    g_array_index(net->driver_levels, uint8_t, n) = level;
    pin_net_update(net);
}

static void pin_net_update_supply(PinNet *net) {
    if (!net->realized)
        return;

    for (guint i = 0; i < net->supply_sinks->len; i++) {
        PinSupply *sink = g_ptr_array_index(net->supply_sinks, i);
        uint32_t millivolts = net->supply_source->millivolts;

        if (sink->millivolts == millivolts)
            continue;
        sink->millivolts = millivolts;
        sink->func(sink->opaque, millivolts);
    }
    pin_net_update(net);
}

static int pin_net_find_switch_line(Object *child, void *opaque) {
    PinSwitchLines *lines = (PinSwitchLines *) object_dynamic_cast(child, TYPE_PIN_SWITCH_LINES);
    const char *line = opaque;
    unsigned index;

    if (!lines || !g_str_has_prefix(line, lines->prefix))
        return 0;
    const char *digits = line + strlen(lines->prefix);
    if (!g_ascii_isdigit(digits[0]) || qemu_strtoui(digits, NULL, 10, &index) < 0)
        return 0;
    return index < lines->count;
}

static int pin_net_bind_switch(Object *child, void *opaque) {
    PinSwitch *sw = (PinSwitch *) object_dynamic_cast(child, TYPE_PIN_SWITCH);
    PinNetSwitchBinding *binding = opaque;

    if (!sw)
        return 0;
    for (size_t i = 0; i < ARRAY_SIZE(sw->lines); i++) {
        if (strcmp(sw->lines[i], binding->line) != 0)
            continue;
        sw->nets[i] = binding->net;
        g_ptr_array_add(binding->net->switches, sw);
    }
    return 0;
}

static PinSupply *pin_net_find_supply(DeviceState *dev, const char *line) {
    g_autofree char *child = g_strdup_printf("supply[%s]", line);

    return (PinSupply *) object_dynamic_cast(object_resolve_path_component(OBJECT(dev), child), TYPE_PIN_SUPPLY);
}

static bool pin_net_attach_supply(PinNet *net, PinSupply *supply, Error **errp) {
    if (!supply->func && net->supply_source) {
        error_setg(errp, "Net '%s' has more than one supply source", pin_net_get_label(net));
        return false;
    }
    supply->net = net;
    if (supply->func)
        g_ptr_array_add(net->supply_sinks, supply);
    else
        net->supply_source = supply;
    return true;
}

bool pin_net_attach(PinNet *net, DeviceState *dev, const char *line, int n, Error **errp) {
    bool has_output = qdev_has_gpio_out_named(dev, line, n);
    bool is_switch_line = false;
    PinSupply *supply = NULL;
    PinNetMember member = {
        .dev = dev,
        .n = n,
    };

    if (n == 0) {
        member.clock = qdev_find_clock(dev, line, &member.clock_output);
        is_switch_line = object_child_foreach(OBJECT(dev), pin_net_find_switch_line, (void *) line);
        supply = pin_net_find_supply(dev, line);
    }
    if (!qdev_has_gpio_in_named(dev, line, n) && !has_output && !member.clock && !is_switch_line && !supply) {
        error_setg(errp, "Device '%s' has no GPIO line '%s[%d]' for net '%s'",
            object_get_typename(OBJECT(dev)), line, n, net->name);
        return false;
    }
    if (supply && !pin_net_attach_supply(net, supply, errp))
        return false;
    if (has_output && object_dynamic_cast(OBJECT(dev), TYPE_PIN_LEVEL_SOURCE))
        member.level_source = PIN_LEVEL_SOURCE(dev);
    member.line = g_strdup(line);
    g_array_append_val(net->members, member);
    if (is_switch_line) {
        PinNetSwitchBinding binding = { .net = net, .line = line };
        object_child_foreach(OBJECT(dev), pin_net_bind_switch, &binding);
    }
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

int pin_net_get_waveform_level(PinNet *net, int64_t now_ns) {
    for (guint i = 0; i < net->members->len; i++) {
        PinNetMember *member = &g_array_index(net->members, PinNetMember, i);

        if (!member->level_source)
            continue;
        PinLevelSourceClass *klass = PIN_LEVEL_SOURCE_GET_CLASS(member->level_source);
        int level = klass->get_level(member->level_source, member->line, member->n, now_ns);
        if (level >= 0)
            return level;
    }
    return -1;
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
    if (net->supply_sinks->len && !net->supply_source) {
        error_setg(errp, "Net '%s' supplies a chip but has no supply source", pin_net_get_label(net));
        return false;
    }
    if (net->supply_source && net->tie >= 0) {
        error_setg(errp, "Supply net '%s' is tied to %s", pin_net_get_label(net), net->tie ? "VCC" : "GND");
        return false;
    }
    if (net->tie >= 0 && drivers) {
        error_setg(errp, "Net '%s' is tied to %s and also driven", net->name, net->tie ? "VCC" : "GND");
        return false;
    }
    bool has_source = drivers || net->tie >= 0 || net->pull >= 0 || net->pull_supply || net->switches->len ||
        net->supply_source;
    if (net->receivers->len && !has_source) {
        error_setg(errp, "Net '%s' has inputs but no driver", net->name);
        return false;
    }
    if (!pin_net_connect_clocks(net, errp))
        return false;
    net->realized = true;
    if (net->supply_source)
        pin_net_update_supply(net);
    else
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

void pin_switch_init_lines(DeviceState *dev, const char *prefix, unsigned count) {
    PinSwitchLines *lines = PIN_SWITCH_LINES(object_new(TYPE_PIN_SWITCH_LINES));

    lines->prefix = g_strdup(prefix);
    lines->count = count;
    object_property_add_child(OBJECT(dev), "switch-lines[*]", OBJECT(lines));
    object_unref(OBJECT(lines));
}

PinSwitch *pin_switch_new(DeviceState *dev, const char *line_a, const char *line_b) {
    PinSwitch *sw = PIN_SWITCH(object_new(TYPE_PIN_SWITCH));

    sw->lines[0] = g_strdup(line_a);
    sw->lines[1] = g_strdup(line_b);
    object_property_add_child(OBJECT(dev), "switch[*]", OBJECT(sw));
    object_unref(OBJECT(sw));
    return sw;
}

void pin_switch_set_closed(PinSwitch *sw, bool is_closed) {
    if (is_closed == sw->is_closed)
        return;
    sw->is_closed = is_closed;
    for (size_t i = 0; i < ARRAY_SIZE(sw->nets); i++) {
        if (sw->nets[i])
            pin_net_update(sw->nets[i]);
    }
}

static PinSupply *pin_supply_new(DeviceState *dev, const char *line) {
    g_autofree char *child = g_strdup_printf("supply[%s]", line);
    PinSupply *supply = PIN_SUPPLY(object_new(TYPE_PIN_SUPPLY));

    object_property_add_child(OBJECT(dev), child, OBJECT(supply));
    object_unref(OBJECT(supply));
    return supply;
}

bool pin_supply_is_source(DeviceState *dev, const char *line) {
    PinSupply *supply = pin_net_find_supply(dev, line);

    return supply && !supply->func;
}

PinSupply *pin_supply_new_source(DeviceState *dev, const char *line) {
    return pin_supply_new(dev, line);
}

PinSupply *pin_supply_new_sink(DeviceState *dev, const char *line, PinSupplyFunc *func, void *opaque) {
    PinSupply *supply = pin_supply_new(dev, line);

    supply->func = func;
    supply->opaque = opaque;
    return supply;
}

void pin_supply_set(PinSupply *source, uint32_t millivolts) {
    if (source->millivolts == millivolts)
        return;
    source->millivolts = millivolts;
    if (source->net)
        pin_net_update_supply(source->net);
}

uint32_t pin_supply_get(PinSupply *supply) {
    return supply->millivolts;
}

PinNet *pin_supply_get_net(PinSupply *supply) {
    return supply->net;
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
    net->switches = g_ptr_array_new();
    net->supply_sinks = g_ptr_array_new();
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
    g_ptr_array_free(net->switches, true);
    g_ptr_array_free(net->supply_sinks, true);
    g_free(net->name);
    g_free(net->label);
}

static void pin_switch_lines_finalize(Object *obj) {
    g_free(PIN_SWITCH_LINES(obj)->prefix);
}

static void pin_switch_finalize(Object *obj) {
    PinSwitch *sw = PIN_SWITCH(obj);

    g_free(sw->lines[0]);
    g_free(sw->lines[1]);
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
        .name = TYPE_PIN_LEVEL_SOURCE,
        .parent = TYPE_INTERFACE,
        .class_size = sizeof(PinLevelSourceClass),
    },
    {
        .name = TYPE_PIN_NET,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinNet),
        .instance_init = pin_net_init,
        .instance_finalize = pin_net_finalize,
    },
    {
        .name = TYPE_PIN_SWITCH_LINES,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinSwitchLines),
        .instance_finalize = pin_switch_lines_finalize,
    },
    {
        .name = TYPE_PIN_SWITCH,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinSwitch),
        .instance_finalize = pin_switch_finalize,
    },
    {
        .name = TYPE_PIN_SUPPLY,
        .parent = TYPE_OBJECT,
        .instance_size = sizeof(PinSupply),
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
