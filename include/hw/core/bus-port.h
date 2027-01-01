/* SPDX-License-Identifier: GPL-2.0-or-later */

#ifndef HW_CORE_BUS_PORT_H
#define HW_CORE_BUS_PORT_H

#include "hw/core/qdev.h"

/*
 * A named bus port connects one logical device to a bus through a
 * protocol-specific proxy device created by its endpoint callback. The
 * callback returns a new, unrealized device. The port owns the endpoint
 * while connected as its child "port.<name>.endpoint", and its link
 * property keeps the selected bus alive.
 * The link property can only be set before realize; qdev_bus_port_bind()
 * also rebinds the port of a realized device.
 *
 * The flow mask says which directions of the link carry data. Endpoints of
 * protocols with separate directions drop the traffic of a direction that
 * is not set. A new port carries both directions. ECHO marks a port whose
 * two directions share one wire, so the bus also gets back what it sends.
 */
#define QDEV_BUS_PORT_FLOW_TO_BUS (1u << 0)
#define QDEV_BUS_PORT_FLOW_TO_PORT (1u << 1)
#define QDEV_BUS_PORT_FLOW_ECHO (1u << 2)
#define QDEV_BUS_PORT_FLOW_ALL \
    (QDEV_BUS_PORT_FLOW_TO_BUS | QDEV_BUS_PORT_FLOW_TO_PORT)

typedef DeviceState *QDevBusPortCreateEndpoint(QDevBusPort *port,
                                               Error **errp);

struct QDevBusPort {
    DeviceState *dev;
    char *name;
    const char *bus_type;
    BusState *bus;
    DeviceState *endpoint;
    QDevBusPortCreateEndpoint *create_endpoint;
    unsigned flow;
    QLIST_ENTRY(QDevBusPort) node;
};

void qdev_init_bus_port(DeviceState *dev, QDevBusPort *port,
                        const char *name, const char *bus_type,
                        QDevBusPortCreateEndpoint *create_endpoint);
void qdev_connect_bus_ports(DeviceState *dev, Error **errp);
void qdev_disconnect_bus_ports(DeviceState *dev);
void qdev_finalize_bus_ports(DeviceState *dev);

/*
 * Bind the bus port @name of @dev to @bus, or disconnect it when @bus is
 * NULL. A realized device gets a new endpoint on @bus at once. If that
 * endpoint cannot be connected, the port is left disconnected. Do not call
 * it from a callback of the bus the port is bound to: the old endpoint is
 * destroyed while that bus may still be iterating over it.
 */
bool qdev_bus_port_bind(DeviceState *dev, const char *name, BusState *bus,
                        Error **errp);

/*
 * Set the directions that the bus port @name of @dev carries.
 */
bool qdev_bus_port_set_flow(DeviceState *dev, const char *name, unsigned flow,
                            Error **errp);

/*
 * Check that @dev has the bus port @name and that it accepts @bus (any bus
 * when NULL), without changing the binding. Whether @bus still has room for
 * another endpoint is only known when binding.
 */
bool qdev_bus_port_check(DeviceState *dev, const char *name, BusState *bus,
                         Error **errp);

#endif
