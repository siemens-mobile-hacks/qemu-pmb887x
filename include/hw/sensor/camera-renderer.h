/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SENSOR_CAMERA_RENDERER_H
#define HW_SENSOR_CAMERA_RENDERER_H

#include "qemu/thread.h"

typedef struct CameraRenderer CameraRenderer;

/* Makes the output frame of an image sensor from an RGB scene, or from no scene when @scene is NULL. */
typedef GBytes *CameraRenderFn(GBytes *scene, const void *params);

/*
 * Renders the frames of an image sensor on its own thread, so that the
 * device thread never waits for a conversion. Only the newest request
 * counts. @params_size bytes of parameters describe the frame; they are
 * compared as memory and must not contain padding.
 */
struct CameraRenderer {
    CameraRenderFn *render;
    size_t params_size;
    QemuThread thread;
    QemuMutex lock;
    QemuCond requested;

    /* Guarded by lock. */
    bool is_quitting;
    uint64_t request_id;
    GBytes *scene;
    void *params;
    GBytes *finished;
    void *finished_params;
};

void camera_renderer_start(CameraRenderer *renderer, const char *name, CameraRenderFn *render, size_t params_size);
void camera_renderer_stop(CameraRenderer *renderer);

/* Asks for the frame of @scene and @params, unless it is the last request already. */
void camera_renderer_request(CameraRenderer *renderer, GBytes *scene, const void *params);

/*
 * Returns the newest finished frame and copies the parameters it was
 * rendered with to @params unless that is NULL. Returns NULL when no new
 * frame is finished. The caller owns the reference.
 */
GBytes *camera_renderer_take(CameraRenderer *renderer, void *params);

#endif
