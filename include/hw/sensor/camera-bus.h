/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SENSOR_CAMERA_BUS_H
#define HW_SENSOR_CAMERA_BUS_H

#include "hw/core/bus-port.h"
#include "hw/core/pin-group.h"
#include "qom/object.h"

/*
 * A camera bus is the parallel video port of a receiver. An image sensor
 * attaches to it through a source port and announces every frame at its
 * VSYNC with the pin timing and the bytes it drives on D[7:0] during the
 * active lines. The receiver derives every later event of the frame from
 * that timing.
 */
#define TYPE_CAMERA_BUS "camera-bus"
OBJECT_DECLARE_SIMPLE_TYPE(CameraBus, CAMERA_BUS)

typedef struct CameraSignals CameraSignals;
typedef struct CameraFrame CameraFrame;
typedef struct CameraReceiverOps CameraReceiverOps;
typedef struct CameraSourcePort CameraSourcePort;

/*
 * @vsync_lines: the lines from the frame start during which VSYNC is active.
 * @is_data_valid_on_falling_pclk: D[7:0] changes on the rising PCLK edge and
 * holds at the falling one; otherwise the other way round.
 */
struct CameraSignals {
    uint64_t pclk_hz;
    uint32_t line_pclks;
    uint32_t frame_lines;
    uint32_t first_active_line;
    uint32_t active_lines;
    uint32_t active_width;
    uint32_t vsync_lines;
    bool is_vsync_high;
    bool is_href_low;
    bool is_pclk_gated;
    bool is_data_valid_on_falling_pclk;
};

/* @data holds active_lines lines of active_width * 2 bytes as driven on D[7:0]. */
struct CameraFrame {
    CameraSignals signals;
    const uint8_t *data;
};

struct CameraReceiverOps {
    void (*frame)(void *opaque, const CameraFrame *frame);
    void (*stop)(void *opaque);
};

enum CameraSignal {
    CAMERA_SIGNAL_PCLK,
    CAMERA_SIGNAL_HREF,
    CAMERA_SIGNAL_VSYNC,
    CAMERA_SIGNAL_D0,
    CAMERA_SIGNALS = CAMERA_SIGNAL_D0 + 8,
};

/*
 * Roles of camera_pin_protocol: the sensor output of each signal, then the
 * receiver input of each signal at CAMERA_PIN_RECEIVER + signal.
 */
enum CameraPin {
    CAMERA_PIN_RECEIVER = CAMERA_SIGNALS,
    CAMERA_PINS = 2 * CAMERA_SIGNALS,
};

extern const PinProtocol camera_pin_protocol;

struct CameraSourcePort {
    QDevBusPort parent;
    qemu_irq pins[CAMERA_SIGNALS];
};

CameraBus *camera_bus_init(DeviceState *parent, const char *name, const CameraReceiverOps *ops, void *opaque);
void camera_source_port_init(CameraSourcePort *port, DeviceState *dev, const char *name);
/*
 * Give the source port the output lines @lines, in enum CameraSignal order,
 * and declare them as the port's pin group. Frames still travel on the
 * camera bus; the lines carry no state of their own.
 */
void camera_source_port_add_pins(CameraSourcePort *port, const char *const lines[CAMERA_SIGNALS]);
void camera_source_send_frame(CameraSourcePort *port, const CameraFrame *frame);
void camera_source_stop(CameraSourcePort *port);

#endif
