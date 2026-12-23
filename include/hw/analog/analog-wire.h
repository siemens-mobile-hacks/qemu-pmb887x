/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_ANALOG_ANALOG_WIRE_H
#define HW_ANALOG_ANALOG_WIRE_H

#include "hw/core/bus-port.h"
#include "qom/object.h"

/*
 * A bus of this type is one analog wire. Every attached port describes its
 * side of the wire as a load: a conductance to ground and a current into the
 * wire. Loads in parallel simply add up, and the voltage of the wire is the
 * total current divided by the total conductance. Networks must not contain
 * loops.
 *
 * In pin nets a wire is a GPIO input and a port is a GPIO output of the same
 * name. They only name the pins and carry no level. A net with ports needs
 * exactly one wire.
 */
#define TYPE_ANALOG_WIRE "analog-wire"
OBJECT_DECLARE_SIMPLE_TYPE(AnalogWire, ANALOG_WIRE)

typedef struct AnalogLoad AnalogLoad;
typedef struct AnalogPort AnalogPort;

/**
 * AnalogLoad - everything seen at one side of a wire
 * @conductance: the conductance to ground in 1/ohm
 * @current: the current into the wire in amperes
 */
struct AnalogLoad {
    double conductance;
    double current;
};

struct AnalogPort {
    QDevBusPort parent;
    qemu_irq line;
    AnalogLoad (*get_load)(AnalogPort *port);
};

AnalogWire *analog_wire_init(DeviceState *parent, const char *name);

/**
 * analog_wire_set_source - drive the wire by its owner
 * @wire: the wire
 * @volts: the open-circuit voltage
 * @ohms: the resistance of the source
 */
void analog_wire_set_source(AnalogWire *wire, double volts, double ohms);

/**
 * analog_wire_get_load - describe everything attached to the wire
 * @wire: the wire
 * @except: a port to leave out, or NULL
 */
AnalogLoad analog_wire_get_load(AnalogWire *wire, const AnalogPort *except);

void analog_port_init(AnalogPort *port, DeviceState *dev, const char *name,
                      AnalogLoad (*get_load)(AnalogPort *port));

/**
 * analog_load_in_series - look at a load through a resistor
 * @load: the load behind the resistor
 * @ohms: the resistance
 */
AnalogLoad analog_load_in_series(AnalogLoad load, double ohms);

/**
 * analog_port_get_far_load - describe the rest of the wire of a port
 * @port: the port, seeing nothing while it is unconnected
 */
AnalogLoad analog_port_get_far_load(const AnalogPort *port);

/**
 * analog_port_get_load_through - look at the wire of a port through a resistor
 * @port: the far port of a two-pin device, grounded while it is unconnected
 * @ohms: the resistance of the device
 */
AnalogLoad analog_port_get_load_through(const AnalogPort *port, double ohms);

#endif
