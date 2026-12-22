/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_STATIC_MEMORY_BUS_H
#define HW_CORE_STATIC_MEMORY_BUS_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"

/*
 * Static memory bus (SRAM, PSRAM and NOR style) between a controller and one
 * device that reacts to every bus cycle. A cycle reads or writes D15..0 with
 * the address line at the given level, and reads all ones without a device.
 * A device that is plain memory uses the memory bus instead.
 */
#define TYPE_STATIC_MEMORY_BUS "static-memory-bus"
OBJECT_DECLARE_SIMPLE_TYPE(StaticMemoryBus, STATIC_MEMORY_BUS)

struct StaticMemoryBus {
    BusState parent_obj;
};

StaticMemoryBus *static_memory_bus_new(DeviceState *parent, const char *name);
uint16_t static_memory_bus_read(StaticMemoryBus *bus, bool address);
void static_memory_bus_write(StaticMemoryBus *bus, bool address, uint16_t value);

#define TYPE_STATIC_MEMORY_TARGET "static-memory-target"

typedef struct StaticMemoryTarget StaticMemoryTarget;
typedef struct StaticMemoryTargetClass StaticMemoryTargetClass;

DECLARE_CLASS_CHECKERS(StaticMemoryTargetClass, STATIC_MEMORY_TARGET, TYPE_STATIC_MEMORY_TARGET)
#define STATIC_MEMORY_TARGET(obj) INTERFACE_CHECK(StaticMemoryTarget, (obj), TYPE_STATIC_MEMORY_TARGET)

struct StaticMemoryTargetClass {
    InterfaceClass parent_class;
    uint16_t (*read)(StaticMemoryTarget *target, bool address);
    void (*write)(StaticMemoryTarget *target, bool address, uint16_t value);
};

typedef struct StaticMemoryPort StaticMemoryPort;

struct StaticMemoryPort {
    QDevBusPort parent;
    StaticMemoryTarget *target;
};

/**
 * static_memory_port_init: give @dev the bus port @name; @target gets the
 * cycles of the bus the port is bound to.
 */
void static_memory_port_init(
    StaticMemoryPort *port,
    DeviceState *dev,
    const char *name,
    StaticMemoryTarget *target
);

#define STATIC_MEMORY_DATA_LINES 16

enum StaticMemorySignal {
    STATIC_MEMORY_SIGNAL_CS,
    STATIC_MEMORY_SIGNAL_WR,
    STATIC_MEMORY_SIGNAL_RD,
    STATIC_MEMORY_SIGNAL_WAIT,
    STATIC_MEMORY_SIGNAL_ADDRESS,
    STATIC_MEMORY_SIGNAL_D0,
    STATIC_MEMORY_SIGNALS = STATIC_MEMORY_SIGNAL_D0 + STATIC_MEMORY_DATA_LINES,
};

/*
 * Roles of static_memory_pin_protocol: the controller line of each signal, then
 * the device line of each signal at STATIC_MEMORY_PIN_TARGET + signal. The
 * cycles travel on the bus; the lines only decide whether it is connected.
 */
enum StaticMemoryPin {
    STATIC_MEMORY_PIN_TARGET = STATIC_MEMORY_SIGNALS,
    STATIC_MEMORY_PINS = 2 * STATIC_MEMORY_SIGNALS,
};

extern const PinProtocol static_memory_pin_protocol;

#endif
