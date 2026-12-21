/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_MEMORY_BUS_H
#define HW_CORE_MEMORY_BUS_H

#include "hw/core/bus-port.h"
#include "system/memory.h"

/*
 * A memory bus is the shared parallel address and data bus of a memory
 * controller. Every memory on it has a CE input and address pins A0..An-1;
 * pins the board does not wire stay on the address bus of the controller.
 * The controller finds the memory of a chip select by driving its chip
 * select lines and asking which memory sees CE low.
 */
#define TYPE_MEMORY_BUS "memory-bus"
OBJECT_DECLARE_SIMPLE_TYPE(MemoryBus, MEMORY_BUS)

#define MEMORY_BUS_MAX_ADDRESS_PINS 32

typedef struct MemoryBusPort MemoryBusPort;
typedef struct MemoryBusAddressPin MemoryBusAddressPin;

struct MemoryBus {
    BusState parent_obj;
};

struct MemoryBusAddressPin {
    MemoryBusPort *port;
    unsigned index;
};

struct MemoryBusPort {
    QDevBusPort parent;
    MemoryRegion *region;
    bool ce;
    unsigned address_pin_count;
    MemoryBusAddressPin address_pins[MEMORY_BUS_MAX_ADDRESS_PINS];
    uint32_t wired_pins;
    uint32_t pin_levels;
};

/**
 * memory_bus_port_init: give @dev the memory bus port "BUS" for @region.
 *
 * The port has the input CE and @address_pins inputs A0..An-1, where An-1
 * selects the upper half of @region.
 */
void memory_bus_port_init(MemoryBusPort *port, DeviceState *dev, MemoryRegion *region, unsigned address_pins);

/**
 * memory_bus_get_selected: return the window of the memory that sees CE low.
 *
 * The window is the region of that memory, or an alias "DEVICE.@name" of the
 * part its wired address pins select. Wired address pins must be the highest
 * ones and keep the levels they have here. Returns NULL when no memory is
 * selected, and sets @errp when several are.
 */
MemoryRegion *memory_bus_get_selected(MemoryBus *bus, const char *name, Error **errp);

#endif
