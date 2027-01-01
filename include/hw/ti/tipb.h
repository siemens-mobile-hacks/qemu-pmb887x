/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/clock.h"
#include "hw/core/qdev.h"
#include "system/debug-channel.h"
#include "system/memory.h"

#define TI_TIPB_PORT_CLOCKS 2

typedef struct TiTipbPort TiTipbPort;

/*
 * The register window of a module on a TI peripheral bus. The module answers an access only while it owns the bus
 * and every clock of the port runs; otherwise the access never ends and the bridge aborts it on time-out
 * (SPRU671 section 10.3).
 */
struct TiTipbPort {
    MemoryRegion *mmio;
    DebugChannel *dbg;
    const MemoryRegionOps *ops;
    void *opaque;
    MemoryRegionOps timeout_ops;
    Clock *clocks[TI_TIPB_PORT_CLOCKS];
    size_t clocks_count;
    bool is_owner;
};

/**
 * ti_tipb_port_init: Make @mmio a TIPB port, owned by its bus from the start.
 *
 * Call it in instance_init after memory_region_init_io(), then add the clocks of the port.
 */
void ti_tipb_port_init(TiTipbPort *port, MemoryRegion *mmio, DebugChannel *dbg);

/**
 * ti_tipb_port_add_clock: Add the clock input @name of @dev that the port needs.
 */
void ti_tipb_port_add_clock(TiTipbPort *port, DeviceState *dev, const char *name);

/**
 * ti_tipb_port_realize: Take the callbacks of the port as the debug channel wrapped them.
 *
 * Call it in realize after debug_channel_attach_mr().
 */
void ti_tipb_port_realize(TiTipbPort *port);

/**
 * ti_tipb_port_set_owner: Give the bus of the port the module or take it away.
 */
void ti_tipb_port_set_owner(TiTipbPort *port, bool is_owner);
