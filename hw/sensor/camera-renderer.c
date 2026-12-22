/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/sensor/camera-renderer.h"

static void *camera_renderer_run(void *opaque) {
    CameraRenderer *renderer = opaque;
    g_autofree void *params = g_malloc(renderer->params_size);
    uint64_t done_id = 0;

    qemu_mutex_lock(&renderer->lock);
    while (!renderer->is_quitting) {
        if (renderer->request_id == done_id) {
            qemu_cond_wait(&renderer->requested, &renderer->lock);
            continue;
        }

        GBytes *scene = renderer->scene ? g_bytes_ref(renderer->scene) : NULL;
        memcpy(params, renderer->params, renderer->params_size);
        done_id = renderer->request_id;
        qemu_mutex_unlock(&renderer->lock);

        GBytes *frame = renderer->render(scene, params);
        g_clear_pointer(&scene, g_bytes_unref);

        qemu_mutex_lock(&renderer->lock);
        g_clear_pointer(&renderer->finished, g_bytes_unref);
        renderer->finished = frame;
        memcpy(renderer->finished_params, params, renderer->params_size);
    }
    qemu_mutex_unlock(&renderer->lock);
    return NULL;
}

void camera_renderer_start(CameraRenderer *renderer, const char *name, CameraRenderFn *render, size_t params_size) {
    *renderer = (CameraRenderer) {
        .render = render,
        .params_size = params_size,
        .params = g_malloc0(params_size),
        .finished_params = g_malloc0(params_size),
    };
    qemu_mutex_init(&renderer->lock);
    qemu_cond_init(&renderer->requested);
    qemu_thread_create(&renderer->thread, name, camera_renderer_run, renderer, QEMU_THREAD_JOINABLE);
}

void camera_renderer_stop(CameraRenderer *renderer) {
    qemu_mutex_lock(&renderer->lock);
    renderer->is_quitting = true;
    qemu_cond_signal(&renderer->requested);
    qemu_mutex_unlock(&renderer->lock);
    qemu_thread_join(&renderer->thread);

    g_clear_pointer(&renderer->scene, g_bytes_unref);
    g_clear_pointer(&renderer->finished, g_bytes_unref);
    g_clear_pointer(&renderer->params, g_free);
    g_clear_pointer(&renderer->finished_params, g_free);
    qemu_cond_destroy(&renderer->requested);
    qemu_mutex_destroy(&renderer->lock);
}

void camera_renderer_request(CameraRenderer *renderer, GBytes *scene, const void *params) {
    qemu_mutex_lock(&renderer->lock);
    if (renderer->scene != scene || memcmp(renderer->params, params, renderer->params_size) != 0) {
        g_clear_pointer(&renderer->scene, g_bytes_unref);
        renderer->scene = scene ? g_bytes_ref(scene) : NULL;
        memcpy(renderer->params, params, renderer->params_size);
        renderer->request_id++;
        qemu_cond_signal(&renderer->requested);
    }
    qemu_mutex_unlock(&renderer->lock);
}

GBytes *camera_renderer_take(CameraRenderer *renderer, void *params) {
    qemu_mutex_lock(&renderer->lock);
    GBytes *frame = g_steal_pointer(&renderer->finished);
    if (frame && params)
        memcpy(params, renderer->finished_params, renderer->params_size);
    qemu_mutex_unlock(&renderer->lock);
    return frame;
}
