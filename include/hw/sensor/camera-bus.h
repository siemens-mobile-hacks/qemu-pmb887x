/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SENSOR_CAMERA_BUS_H
#define HW_SENSOR_CAMERA_BUS_H

#include "hw/core/bus-port.h"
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

struct CameraSignals {
    uint64_t pclk_hz;
    uint32_t line_pclks;
    uint32_t frame_lines;
    uint32_t first_active_line;
    uint32_t active_lines;
    uint32_t active_width;
    bool is_vsync_high;
    bool is_href_low;
    bool is_pclk_gated;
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

struct CameraSourcePort {
    QDevBusPort parent;
};

CameraBus *camera_bus_init(DeviceState *parent, const char *name, const CameraReceiverOps *ops, void *opaque);
void camera_source_port_init(CameraSourcePort *port, DeviceState *dev, const char *name);
void camera_source_send_frame(CameraSourcePort *port, const CameraFrame *frame);
void camera_source_stop(CameraSourcePort *port);

#endif
