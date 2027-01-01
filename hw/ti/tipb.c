/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/qdev-clock.h"
#include "hw/ti/tipb.h"

static const char *tipb_port_get_stop_reason(TiTipbPort *port) {
    if (!port->is_owner)
        return "the bus";
    for (size_t i = 0; i < port->clocks_count; i++) {
        if (!clock_get_hz(port->clocks[i]))
            return object_get_canonical_path_component(OBJECT(port->clocks[i]));
    }
    return NULL;
}

static MemTxResult tipb_port_read_timeout(
    void *opaque,
    hwaddr addr,
    uint64_t *value,
    unsigned _size,
    MemTxAttrs _attrs
) {
    TiTipbPort *port = opaque;

    DEBUG_GUEST_ERROR(port->dbg, "read of %02"HWADDR_PRIX" without %s\n", addr, tipb_port_get_stop_reason(port));
    *value = 0;
    return MEMTX_ERROR;
}

static MemTxResult tipb_port_write_timeout(
    void *opaque,
    hwaddr addr,
    uint64_t value,
    unsigned _size,
    MemTxAttrs _attrs
) {
    TiTipbPort *port = opaque;

    DEBUG_GUEST_ERROR(port->dbg, "write of %02"HWADDR_PRIX" = %08"PRIX64" without %s\n", addr, value,
        tipb_port_get_stop_reason(port));
    return MEMTX_ERROR;
}

static void tipb_port_update(TiTipbPort *port) {
    if (!port->ops)
        return;
    qemu_clock_revoke_deferred_cb(NULL);
    if (tipb_port_get_stop_reason(port)) {
        memory_region_set_ops(port->mmio, &port->timeout_ops, port);
    } else {
        memory_region_set_ops(port->mmio, port->ops, port->opaque);
    }
}

static void tipb_port_clock_update(void *opaque, ClockEvent _event) {
    tipb_port_update(opaque);
}

void ti_tipb_port_init(TiTipbPort *port, MemoryRegion *mmio, DebugChannel *dbg) {
    *port = (TiTipbPort) {
        .mmio = mmio,
        .dbg = dbg,
        .timeout_ops = *mmio->ops,
        .is_owner = true,
    };
    port->timeout_ops.read = NULL;
    port->timeout_ops.write = NULL;
    port->timeout_ops.read_with_attrs = tipb_port_read_timeout;
    port->timeout_ops.write_with_attrs = tipb_port_write_timeout;
}

void ti_tipb_port_add_clock(TiTipbPort *port, DeviceState *dev, const char *name) {
    g_assert(port->clocks_count < TI_TIPB_PORT_CLOCKS);
    port->clocks[port->clocks_count++] = qdev_init_clock_in(dev, name, tipb_port_clock_update, port, ClockUpdate);
}

void ti_tipb_port_realize(TiTipbPort *port) {
    port->ops = port->mmio->ops;
    port->opaque = port->mmio->opaque;
    tipb_port_update(port);
}

void ti_tipb_port_set_owner(TiTipbPort *port, bool is_owner) {
    port->is_owner = is_owner;
    tipb_port_update(port);
}
