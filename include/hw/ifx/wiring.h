/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_WIRING_H
#define HW_IFX_WIRING_H

#include "hw/core/qdev.h"

typedef struct IfxProperty IfxProperty;
typedef struct IfxWire IfxWire;

enum IfxWireKind {
    IFX_WIRE_CONNECT,
    IFX_WIRE_CLOCK,
    IFX_WIRE_LINK,
};

/*
 * For a LINK, out_line names the link property of out_device.  It points to in_device, or to the child of in_device
 * named in_line.
 */
struct IfxWire {
    enum IfxWireKind kind;
    const char *out_device;
    const char *out_line;
    int out_n;
    const char *in_device;
    const char *in_line;
    int in_n;
};

/* The value has the form of a -device argument. */
struct IfxProperty {
    const char *device;
    const char *name;
    const char *value;
};

/* Reports an input that the device does not have as a fatal error of the chip table. */
qemu_irq ifx_wiring_get_gpio_in(DeviceState *dev, const char *name, int n);

/* A CLOCK or a LINK is made before the device it feeds realizes, a CONNECT needs the GPIO lines of both devices. */
void ifx_wiring_connect(const IfxWire *wire, DeviceState *out, DeviceState *in);

#endif
