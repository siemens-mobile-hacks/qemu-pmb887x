/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_CORE_MEMORY_BUS_H
#define HW_CORE_MEMORY_BUS_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "hw/core/pin-net.h"
#include "system/memory.h"

/*
 * A memory bus is the parallel bus between a memory controller and the
 * devices its data lines reach: NOR flash, SRAM, SDRAM and chips with an SRAM
 * style host interface. A device gives the bus one region.
 *
 * A controller that maps its devices has select lines. For each of them the
 * bus works out from the pin nets which device sees its select line low and
 * which part of it the address lines leave visible, and does so again when
 * another line that decides it changes. No line moves for this.
 *
 * A controller without select lines has one device. It either maps the device
 * while the select line of the device is low, for example tied to GND, or runs
 * its cycles with memory_bus_read() and memory_bus_write().
 */
#define TYPE_MEMORY_BUS "memory-bus"
OBJECT_DECLARE_SIMPLE_TYPE(MemoryBus, MEMORY_BUS)

#define MEMORY_BUS_MAX_SELECT_LINES 8
#define MEMORY_BUS_MAX_ADDRESS_LINES 32
#define MEMORY_BUS_MAX_DATA_LINES 32

/**
 * MemoryBusPins: GPIO line names of one side of the bus, NULL for a line it
 * does not have. The address lines start at the one that selects between
 * neighbouring 16-bit words.
 */
typedef struct MemoryBusPins MemoryBusPins;

struct MemoryBusPins {
    const char *select;
    const char *write_enable;
    const char *output_enable;
    const char *wait;
    const char *const *data_lines;
    int data_lines_count;
    const char *const *address_lines;
    int address_lines_count;
};

/**
 * MemoryBusSdram: geometry of an SDRAM, which gets bank, row and column over
 * the same lines. Its region is ordered by bank, row and column.
 */
typedef struct MemoryBusSdram MemoryBusSdram;

struct MemoryBusSdram {
    int bank_bits;
    int row_bits;
    int column_bits;
};

typedef struct MemoryBusWindow MemoryBusWindow;

struct MemoryBusWindow {
    MemoryRegion *region;
    hwaddr offset;
    uint64_t size;
    int data_lines_count;
    const MemoryBusSdram *sdram;
};

/**
 * MemoryBusWindowFunc: @window is what select line @select selects now. Its
 * region is NULL when that is nothing, and its sdram is NULL when the device
 * does not tell an SDRAM geometry.
 */
typedef void MemoryBusWindowFunc(DeviceState *controller, int select, const MemoryBusWindow *window);

struct MemoryBus {
    BusState parent_obj;
    const char *const *select_lines;
    int select_lines_count;
    const char *const *address_lines;
    int address_lines_count;
    MemoryBusWindowFunc *set_window;
    int windows_count;
    PinNetList *nets;
    GPtrArray *watches;
    MemoryBusWindow windows[MEMORY_BUS_MAX_SELECT_LINES];
    bool is_write_address_fixed[MEMORY_BUS_MAX_SELECT_LINES];
};

/**
 * memory_bus_new: create the bus @name of controller @dev behind @pins.
 *
 * The controller creates the lines itself. @pins->select stays NULL when the
 * controller has select lines.
 */
MemoryBus *memory_bus_new(DeviceState *dev, const char *name, const MemoryBusPins *pins);

/**
 * memory_bus_set_select_lines: make @bus map its devices.
 *
 * @set_window gets every window from memory_bus_resolve() and each one that
 * changes later.
 */
void memory_bus_set_select_lines(
    MemoryBus *bus,
    const char *const *lines,
    int count,
    MemoryBusWindowFunc *set_window
);

/**
 * memory_bus_map_device: make @bus, which has no select lines, map its device.
 *
 * @set_window gets the window as select 0 from memory_bus_resolve() and each
 * time it changes later.
 */
void memory_bus_map_device(MemoryBus *bus, MemoryBusWindowFunc *set_window);

/**
 * memory_bus_resolve: find the windows of @bus after pin_groups_resolve().
 *
 * Fails when an address line of a device is not connected or not wired in
 * order, and when one select line selects several devices. The address lines a
 * device has on the bus must be its lowest ones; the levels of the others
 * choose the visible part.
 */
bool memory_bus_resolve(MemoryBus *bus, PinNetList *nets, Error **errp);

/**
 * memory_bus_set_write_address_fixed: put the second 16-bit access of a 32-bit
 * write through @select at the address of the first one (@is_fixed) or at the
 * next one.
 */
void memory_bus_set_write_address_fixed(MemoryBus *bus, int select, bool is_fixed);

/**
 * memory_bus_read: read D15..0 with the number @address on the address lines.
 *
 * Reads all ones without a device, or with a device that has disabled its
 * region because it has no power.
 */
uint16_t memory_bus_read(MemoryBus *bus, uint32_t address);
void memory_bus_write(MemoryBus *bus, uint32_t address, uint16_t value);

typedef struct MemoryBusPort MemoryBusPort;

struct MemoryBusPort {
    QDevBusPort parent;
    MemoryRegion *region;
    MemoryBusPins pins;
    const MemoryBusSdram *sdram;
    PinNet *select_net;
    PinNet *address_nets[MEMORY_BUS_MAX_ADDRESS_LINES];
    int bus_address_lines;
};

/**
 * memory_bus_port_init: give @dev the memory bus port @name for @region.
 *
 * Creates the input lines of @pins that @dev does not have yet. The board must
 * connect every line of @pins except wait. A device whose address lines are
 * not modelled has none in @pins and is always visible as a whole. An SDRAM
 * with a known geometry sets @port->sdram afterwards.
 */
void memory_bus_port_init(
    MemoryBusPort *port,
    DeviceState *dev,
    const char *name,
    MemoryRegion *region,
    const MemoryBusPins *pins
);

/**
 * memory_bus_port_get_write_step: get the address step in bytes, 0 or 2,
 * between the two 16-bit accesses of a 32-bit write at @offset of the port
 * region.
 */
hwaddr memory_bus_port_get_write_step(MemoryBusPort *port, hwaddr offset);

#endif
