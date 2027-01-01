/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_PIN_NET_H
#define HW_CORE_PIN_NET_H

#include "hw/core/qdev.h"
#include "qemu/notify.h"

/*
 * A pin net is one electrical connection between named GPIO lines of
 * devices. A device output line drives the net, a device input line
 * receives its level; a line that exists as both is bidirectional.
 *
 * Drivers signal one of the levels below through qemu_set_irq(). Plain
 * device outputs only use 0 and 1. Several strong drivers form a wired AND.
 * Without a strong driver an external pull resistor of the net decides,
 * then the weak levels that model the pull resistors inside pads, then the
 * leakage of a pad that has discharged the net. A released driver does not
 * affect the net, and a net with no defined level keeps its last one.
 *
 * A closed switch joins two nets into one: the level is resolved from the
 * members of all nets that closed switches connect, and a tie to GND or VCC
 * is stronger than every driver. A strong driver against a tie, or two ties
 * to different levels, is a short circuit: the tie keeps its level, and of
 * two ties the one to GND wins.
 *
 * A supply net carries a voltage. Its one supply source sets the millivolts,
 * the supply sinks of the net receive them, and for everything else the net is
 * tied to VCC while the voltage is above zero and to GND while it is not.
 */
enum PinNetLevel {
    PIN_NET_LOW = 0,
    PIN_NET_HIGH = 1,
    PIN_NET_WEAK_LOW = 2,
    PIN_NET_WEAK_HIGH = 3,
    PIN_NET_RELEASED = 4,
    PIN_NET_LEAK_LOW = 5,
};

#define TYPE_PIN_NET "pin-net"
OBJECT_DECLARE_SIMPLE_TYPE(PinNet, PIN_NET)

#define TYPE_PIN_NET_LIST "pin-net-list"
OBJECT_DECLARE_SIMPLE_TYPE(PinNetList, PIN_NET_LIST)

#define TYPE_PIN_SWITCH "pin-switch"
OBJECT_DECLARE_SIMPLE_TYPE(PinSwitch, PIN_SWITCH)

#define TYPE_PIN_SWITCH_LINES "pin-switch-lines"
OBJECT_DECLARE_SIMPLE_TYPE(PinSwitchLines, PIN_SWITCH_LINES)

#define TYPE_PIN_SUPPLY "pin-supply"
OBJECT_DECLARE_SIMPLE_TYPE(PinSupply, PIN_SUPPLY)

typedef void PinSupplyFunc(void *opaque, uint32_t millivolts);

/*
 * A device without state between its lines, such as a logic gate, tells what
 * an output would be for given input levels, without driving it.
 */
#define TYPE_PIN_LOGIC "pin-logic"

typedef struct PinLogic PinLogic;
typedef struct PinLogicClass PinLogicClass;

DECLARE_CLASS_CHECKERS(PinLogicClass, PIN_LOGIC, TYPE_PIN_LOGIC)
#define PIN_LOGIC(obj) INTERFACE_CHECK(PinLogic, (obj), TYPE_PIN_LOGIC)

typedef bool PinLogicGetInput(DeviceState *dev, const char *line, void *opaque);

struct PinLogicClass {
    InterfaceClass parent_class;
    /* Calls @get_input for every input that @line depends on, whatever their levels. */
    bool (*get_output)(PinLogic *logic, const char *line, PinLogicGetInput *get_input, void *opaque);
};

/*
 * A device whose output line carries a waveform, without an event per edge or
 * with events that a timer delivers late, reports the line level at a virtual
 * time. A pad driven by such a line, directly or through its net, reads that
 * level instead of the net level. The same holds for a pad that is not driven
 * and whose selected input line receives such a waveform.
 */
#define TYPE_PIN_LEVEL_SOURCE "pin-level-source"

typedef struct PinLevelSource PinLevelSource;
typedef struct PinLevelSourceClass PinLevelSourceClass;

DECLARE_CLASS_CHECKERS(PinLevelSourceClass, PIN_LEVEL_SOURCE, TYPE_PIN_LEVEL_SOURCE)
#define PIN_LEVEL_SOURCE(obj) INTERFACE_CHECK(PinLevelSource, (obj), TYPE_PIN_LEVEL_SOURCE)

struct PinLevelSourceClass {
    InterfaceClass parent_class;
    /* Returns -1 when @line[@n] is an ordinary output. */
    int (*get_level)(PinLevelSource *source, const char *line, int n, int64_t now_ns);
    /* Optional. Returns -1 when no waveform reaches the input @line[@n]. */
    int (*get_input_level)(PinLevelSource *source, const char *line, int n, int64_t now_ns);
};

/**
 * pin_switch_init_lines: give @dev the lines @prefix0 to @prefix<@count - 1>
 * that only its switches connect, such as the wires of a key matrix.
 *
 * The lines can be attached to nets like GPIO lines.
 */
void pin_switch_init_lines(DeviceState *dev, const char *prefix, unsigned count);

/**
 * pin_switch_new: create an open switch of @dev between its lines @line_a and @line_b.
 *
 * Create the switch before the lines are attached to nets.
 */
PinSwitch *pin_switch_new(DeviceState *dev, const char *line_a, const char *line_b);

/**
 * pin_switch_set_closed: close or open @sw.
 */
void pin_switch_set_closed(PinSwitch *sw, bool is_closed);

/**
 * pin_supply_new_source: make @line of @dev the source of a supply net.
 *
 * Create supplies before the lines are attached to nets.
 */
PinSupply *pin_supply_new_source(DeviceState *dev, const char *line);

/**
 * pin_supply_new_sink: make @line of @dev a supply input.
 *
 * @func receives every new voltage of the net. An unconnected sink stays at 0.
 */
PinSupply *pin_supply_new_sink(DeviceState *dev, const char *line, PinSupplyFunc *func, void *opaque);

/**
 * pin_supply_is_source: whether @line of @dev is the source of a supply net.
 */
bool pin_supply_is_source(DeviceState *dev, const char *line);

/**
 * pin_supply_set: set the voltage of @source.
 */
void pin_supply_set(PinSupply *source, uint32_t millivolts);

/**
 * pin_supply_get: the voltage on the line of @supply.
 */
uint32_t pin_supply_get(PinSupply *supply);

/**
 * pin_supply_get_net: the net of @supply, or NULL while it is unconnected.
 */
PinNet *pin_supply_get_net(PinSupply *supply);

/**
 * pin_net_list_new: create the nets of @owner as its child @name.
 */
PinNetList *pin_net_list_new(Object *owner, const char *name);

/**
 * pin_net_list_get: return the net called @name, creating it if needed.
 */
PinNet *pin_net_list_get(PinNetList *list, const char *name);

/**
 * pin_net_list_find: return the net called @name or NULL.
 */
PinNet *pin_net_list_find(PinNetList *list, const char *name);

/**
 * pin_net_list_find_line: return the net GPIO line @line[0] of @dev is
 * attached to, or NULL.
 */
PinNet *pin_net_list_find_line(PinNetList *list, DeviceState *dev, const char *line);

/**
 * pin_net_list_get_line: return the net of GPIO line @line[@n] of @dev.
 *
 * The net is named "ID:LINE" ("ID:LINE[N]" for @n > 0) after the device id,
 * or after its canonical path when it has no id, and the line is attached
 * when the net is created.
 */
PinNet *pin_net_list_get_line(PinNetList *list, DeviceState *dev, const char *line, int n, Error **errp);

/**
 * pin_net_list_add_name: make @name another name of @net.
 */
bool pin_net_list_add_name(PinNetList *list, PinNet *net, const char *name, Error **errp);

/**
 * pin_net_get_label: the name last added to @net, or its own name.
 */
const char *pin_net_get_label(PinNet *net);

/**
 * pin_net_attach: connect GPIO line @line[@n] of @dev to @net.
 *
 * The line must exist as an input, an output or both, or be a clock, a switch
 * line or a supply line of @dev (with @n 0). An output drives the net from now on;
 * inputs receive its level once the list is realized. The one clock output of
 * a net feeds all its clock inputs.
 */
bool pin_net_attach(PinNet *net, DeviceState *dev, const char *line, int n, Error **errp);

/**
 * pin_net_tie: tie @net to a fixed level, as a connection to GND or VCC.
 */
void pin_net_tie(PinNet *net, bool level);

/**
 * pin_net_pull: give @net an external pull resistor to @level.
 *
 * The external resistor is stronger than the pull resistors inside pads.
 */
void pin_net_pull(PinNet *net, bool level);

/**
 * pin_net_pull_to: give @net an external pull resistor to @supply.
 *
 * The resistor pulls to the current level of @supply, so a switched supply
 * that is off pulls the net low.
 */
void pin_net_pull_to(PinNet *net, PinNet *supply);

/**
 * pin_net_get_level: the level of @net, -1 while it never had one.
 */
int pin_net_get_level(PinNet *net);

/**
 * pin_net_get_waveform_level: the level that a pin level source attached to
 * @net reports for @now_ns, -1 while no waveform drives the net.
 *
 * A waveform is the only strong driver of its net.
 */
int pin_net_get_waveform_level(PinNet *net, int64_t now_ns);

/**
 * pin_net_add_notifier: call @notifier with @net after every level change.
 */
void pin_net_add_notifier(PinNet *net, Notifier *notifier);

/**
 * pin_net_list_realize: validate and wire every net of @list.
 *
 * A net with receivers needs a driver, a tie, a pull or a switch, and a tied
 * net cannot have drivers of its own. A supply sink needs a supply source, and
 * a net has at most one of them. Receivers get the current level of
 * every net with a defined level, including levels its drivers set before.
 */
bool pin_net_list_realize(PinNetList *list, Error **errp);

typedef void PinNetMemberFunc(PinNet *net, DeviceState *dev, const char *line, int n, void *opaque);

/**
 * pin_net_foreach_member: call @func for every line attached to @net.
 */
void pin_net_foreach_member(PinNet *net, PinNetMemberFunc *func, void *opaque);

typedef void PinNetFunc(PinNet *net, void *opaque);

/**
 * pin_net_list_foreach: call @func once for every net of @list.
 */
void pin_net_list_foreach(PinNetList *list, PinNetFunc *func, void *opaque);

#endif
