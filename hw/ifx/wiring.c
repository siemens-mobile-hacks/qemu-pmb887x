/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/core/hw-error.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/split-irq.h"

#include "hw/ifx/wiring.h"

qemu_irq ifx_wiring_get_gpio_in(DeviceState *dev, const char *name, int n) {
    if (!qdev_has_gpio_in_named(dev, name, n))
        hw_error("GPIO input '%s[%d]' not found in '%s'", name, n, object_get_typename(OBJECT(dev)));
    return qdev_get_gpio_in_named(dev, name, n);
}

static void wiring_connect_gpio(const IfxWire *wire, DeviceState *out, DeviceState *in) {
    if (!qdev_has_gpio_out_named(out, wire->out_line, wire->out_n))
        hw_error("GPIO output '%s[%d]' not found in '%s'", wire->out_line, wire->out_n,
            object_get_typename(OBJECT(out)));
    split_irq_connect_gpio_out(out, wire->out_line, wire->out_n, ifx_wiring_get_gpio_in(in, wire->in_line, wire->in_n));
}

static Object *wiring_get_link_target(const IfxWire *wire, DeviceState *in) {
    if (!wire->in_line[0])
        return OBJECT(in);

    Object *target = object_resolve_path_component(OBJECT(in), wire->in_line);

    if (target == NULL)
        hw_error("Child '%s' not found in '%s'", wire->in_line, object_get_typename(OBJECT(in)));
    return target;
}

void ifx_wiring_connect(const IfxWire *wire, DeviceState *out, DeviceState *in) {
    switch (wire->kind) {
        case IFX_WIRE_CONNECT:
            wiring_connect_gpio(wire, out, in);
            break;

        case IFX_WIRE_CLOCK:
            qdev_connect_clock_in(in, wire->in_line, qdev_get_clock_out(out, wire->out_line));
            break;

        case IFX_WIRE_LINK:
            object_property_set_link(OBJECT(out), wire->out_line, wiring_get_link_target(wire, in), &error_abort);
            break;
    }
}
