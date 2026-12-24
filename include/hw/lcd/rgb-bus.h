/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_LCD_RGB_BUS_H
#define HW_LCD_RGB_BUS_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "qom/object.h"

/*
 * An RGB bus is the parallel pixel interface of a display panel. A display
 * controller attaches to it through a source port and announces every frame
 * with the words it drives on D[15:0] during the active pixels.
 */
#define TYPE_RGB_BUS "rgb-bus"
OBJECT_DECLARE_SIMPLE_TYPE(RgbBus, RGB_BUS)

typedef struct RgbFrame RgbFrame;
typedef struct RgbReceiverOps RgbReceiverOps;
typedef struct RgbSourcePort RgbSourcePort;

/* @data holds @height lines of @width words as driven on D[15:0]. */
struct RgbFrame {
    uint32_t width;
    uint32_t height;
    const uint16_t *data;
};

struct RgbReceiverOps {
    void (*frame)(void *opaque, const RgbFrame *frame);
};

enum RgbSignal {
    RGB_SIGNAL_PCLK,
    RGB_SIGNAL_HSYNC,
    RGB_SIGNAL_VSYNC,
    RGB_SIGNAL_DE,
    RGB_SIGNAL_D0,
    RGB_SIGNALS = RGB_SIGNAL_D0 + 16,
};

/*
 * Roles of rgb_pin_protocol: the controller output of each signal, then the
 * panel input of each signal at RGB_PIN_RECEIVER + signal.
 */
enum RgbPin {
    RGB_PIN_RECEIVER = RGB_SIGNALS,
    RGB_PINS = 2 * RGB_SIGNALS,
};

extern const PinProtocol rgb_pin_protocol;

struct RgbSourcePort {
    QDevBusPort parent;
    qemu_irq pins[RGB_SIGNALS];
};

RgbBus *rgb_bus_init(DeviceState *parent, const char *name, const RgbReceiverOps *ops, void *opaque);
void rgb_source_port_init(RgbSourcePort *port, DeviceState *dev, const char *name);
/*
 * Give the source port the output lines @lines, in enum RgbSignal order, and
 * declare them as the port's pin group. Frames still travel on the RGB bus;
 * the lines carry no state of their own.
 */
void rgb_source_port_add_pins(RgbSourcePort *port, const char *const lines[RGB_SIGNALS]);
/*
 * Declare the input lines @lines of @dev, in enum RgbSignal order, as the pin group of @bus. A NULL line is a
 * signal the panel does not have. PCLK and DE may be missing or left without a net.
 */
void rgb_bus_add_pins(RgbBus *bus, DeviceState *dev, const char *const lines[RGB_SIGNALS]);
void rgb_source_send_frame(RgbSourcePort *port, const RgbFrame *frame);

#endif
