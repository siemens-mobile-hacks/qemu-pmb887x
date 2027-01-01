/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_PIN_GROUP_H
#define HW_CORE_PIN_GROUP_H

#include "hw/core/pin-net.h"

/*
 * A pin group names the GPIO lines that carry one interface of a device.
 * A controller declares a bus group for a bus it owns, a peripheral declares
 * a port group for one of its bus ports. Both list their lines by the roles
 * of the same protocol.
 *
 * After the nets are realized, pin_groups_resolve() follows the nets of
 * every port group to the bus groups whose lines play the peer roles, either
 * on the same net or as functions of a pad on it. Every pad selection then
 * rebinds the port: a data direction is carried when the pads of its line
 * select the controller function, and the port is bound to the first
 * controller that carries at least one direction. A bidirectional data line
 * carries both directions while its pad selects the controller input.
 *
 * A port group must have a net on every line it declares for a required role.
 * A role with an optional peer does not rule out controllers without that line.
 *
 * The one data line of a half-duplex port may be on several nets. The board
 * then joins the separate data lines of a controller in it, so the port is
 * linked to a controller of the split protocol, which hears itself.
 *
 * The path of an input or output line may lead through one buffer. A data line
 * carries its direction only while that buffer is open.
 */

enum PinRoleDirection {
    PIN_ROLE_OUTPUT,
    PIN_ROLE_INPUT,
    PIN_ROLE_BIDIRECTIONAL,
};

typedef struct PinRole PinRole;

struct PinRole {
    const char *name;
    int peer;
    enum PinRoleDirection direction;
    bool data;
    bool required;
    bool peer_optional;
};

typedef struct PinProtocol PinProtocol;

struct PinProtocol {
    const char *name;
    const PinRole *roles;
    unsigned roles_count;
    const PinProtocol *split;
};

#define TYPE_PIN_GROUP "pin-group"
OBJECT_DECLARE_SIMPLE_TYPE(PinGroup, PIN_GROUP)

#define TYPE_PIN_BUFFER "pin-buffer"
OBJECT_DECLARE_SIMPLE_TYPE(PinBuffer, PIN_BUFFER)

/**
 * pin_buffer_new: declare that @dev repeats its line @input on its line @output.
 *
 * The buffer is closed at first. The device drives the level of @output itself.
 */
PinBuffer *pin_buffer_new(DeviceState *dev, const char *input, const char *output);

/**
 * pin_buffer_set_open: tell whether @buffer passes its input on.
 */
void pin_buffer_set_open(PinBuffer *buffer, bool is_open);

/**
 * pin_group_add_bus: declare that @bus of @dev is reached through @lines.
 *
 * @lines has one GPIO line name per role of @protocol, NULL for a role the
 * device does not have.
 */
void pin_group_add_bus(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    BusState *bus
);

/**
 * pin_group_add_port: declare that bus port @port of @dev uses @lines.
 */
void pin_group_add_port(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *port
);

/**
 * pin_group_add_shared_port: like pin_group_add_port(), but for lines that
 * several controllers may use at once. The controllers are bound to @ports in
 * order, and more controllers than ports are an error.
 */
void pin_group_add_shared_port(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *const *ports,
    int ports_count
);

typedef void PinPortLinkFunc(DeviceState *dev, BusState *bus, unsigned flow);

/**
 * pin_group_add_port_link: like pin_group_add_port(), but for a port whose
 * device decides itself when it is bound, for example on card insertion.
 *
 * Instead of binding the port, the resolver calls @link with the bus the
 * pads currently reach and the directions they carry as a
 * QDEV_BUS_PORT_FLOW_* mask. While the pads carry nothing, @flow is 0 and
 * @bus is the first controller the lines can reach.
 */
void pin_group_add_port_link(
    DeviceState *dev,
    const char *name,
    const PinProtocol *protocol,
    const char *const *lines,
    const char *port,
    PinPortLinkFunc *link
);

/**
 * pin_groups_resolve: link the port groups on @nets to their controllers.
 *
 * Fails when the lines of a port group reach no common controller, or more
 * controllers without a pad to select one than the group has ports, when a
 * line of a required role is not on a net, or when a port cannot be bound to
 * its controller.
 */
bool pin_groups_resolve(PinNetList *nets, Error **errp);

/**
 * pin_groups_has_line: whether a bus or a bus port of @dev uses @line.
 */
bool pin_groups_has_line(DeviceState *dev, const char *line);

/**
 * pin_groups_find_bus: the bus that @bus_line of @bus_dev carries for @line.
 *
 * For connections made at run time, without a net. Sets @port to the bus port
 * of @dev that uses @line. Returns NULL when the lines cannot be connected.
 */
BusState *pin_groups_find_bus(
    DeviceState *dev,
    const char *line,
    DeviceState *bus_dev,
    const char *bus_line,
    const char **port
);

/**
 * pin_groups_bus_is_linked: whether a port group can reach @bus.
 *
 * Valid after pin_groups_resolve(). The port may not be bound yet, because
 * the pads decide at run time.
 */
bool pin_groups_bus_is_linked(BusState *bus);

#define TYPE_PIN_BUS_WATCH "pin-bus-watch"
OBJECT_DECLARE_SIMPLE_TYPE(PinBusWatch, PIN_BUS_WATCH)

typedef void PinBusFlowFunc(void *opaque, unsigned flow);

/**
 * pin_bus_watch_new: follow the directions that the pads of @bus carry.
 *
 * For a device that sits on @bus itself, without a net, such as a host
 * console. @func receives a QDEV_BUS_PORT_FLOW_* mask at once and after every
 * change. A data line that several pads offer is carried while one of them
 * selects it, a data line without a pad always. Create the watch after the
 * functions of the pads; object_unref() ends it.
 */
PinBusWatch *pin_bus_watch_new(BusState *bus, PinBusFlowFunc *func, void *opaque);

#endif
