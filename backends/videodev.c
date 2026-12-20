/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qom/object_interfaces.h"

#include "system/videodev.h"

typedef struct VideodevFrame VideodevFrame;

struct VideodevFrame {
    GBytes *data;
    int64_t pts_ns;
};

static void videodev_frame_free(gpointer data) {
    VideodevFrame *frame = data;

    g_bytes_unref(frame->data);
    g_free(frame);
}

bool videodev_check(Videodev **dev, Error **errp) {
    if (*dev)
        return true;

    bool is_ambiguous = false;
    Object *obj = object_resolve_path_type("", TYPE_VIDEODEV, &is_ambiguous);
    if (is_ambiguous) {
        error_setg(errp, "several videodev objects exist; set videodev=ID on the device");
        return false;
    }
    *dev = obj ? VIDEODEV(obj) : NULL;
    return true;
}

static void videodev_drop_frames(Videodev *dev) {
    g_queue_clear_full(&dev->frames, videodev_frame_free);
    qemu_cond_broadcast(&dev->space);
}

static void *videodev_run(void *opaque);

void videodev_start(Videodev *dev, uint32_t width, uint32_t height) {
    if (!dev->has_thread) {
        qemu_thread_create(&dev->thread, "videodev", videodev_run, dev, QEMU_THREAD_JOINABLE);
        dev->has_thread = true;
    }

    qemu_mutex_lock(&dev->lock);
    dev->stream.generation++;
    dev->stream.width = width;
    dev->stream.height = height;
    dev->is_streaming = true;
    dev->has_read = false;
    videodev_drop_frames(dev);
    qemu_cond_signal(&dev->changed);
    qemu_mutex_unlock(&dev->lock);
}

void videodev_stop(Videodev *dev) {
    qemu_mutex_lock(&dev->lock);
    dev->stream.generation++;
    dev->is_streaming = false;
    videodev_drop_frames(dev);
    qemu_cond_signal(&dev->changed);
    qemu_mutex_unlock(&dev->lock);
}

static void *videodev_run(void *opaque) {
    Videodev *dev = opaque;
    VideodevClass *vc = VIDEODEV_GET_CLASS(dev);
    uint64_t served_generation = 0;
    bool is_open = false;

    qemu_mutex_lock(&dev->lock);
    while (!dev->is_quitting) {
        if (dev->stream.generation == served_generation) {
            qemu_cond_wait(&dev->changed, &dev->lock);
            continue;
        }

        VideodevStream stream = dev->stream;
        bool is_streaming = dev->is_streaming;
        served_generation = stream.generation;
        qemu_mutex_unlock(&dev->lock);

        if (is_open && vc->close)
            vc->close(dev);
        is_open = is_streaming;
        if (is_streaming)
            vc->open(dev, &stream);
        qemu_mutex_lock(&dev->lock);
    }
    qemu_mutex_unlock(&dev->lock);

    if (is_open && vc->close)
        vc->close(dev);
    return NULL;
}

void videodev_join_thread(Videodev *dev) {
    if (!dev->has_thread)
        return;

    qemu_mutex_lock(&dev->lock);
    dev->stream.generation++;
    dev->is_streaming = false;
    dev->is_quitting = true;
    videodev_drop_frames(dev);
    qemu_cond_signal(&dev->changed);
    qemu_mutex_unlock(&dev->lock);
    qemu_thread_join(&dev->thread);
}

static bool videodev_frame_is_due(Videodev *dev, const VideodevFrame *frame, int64_t now_ns) {
    return frame->pts_ns == VIDEODEV_PTS_LIVE || frame->pts_ns <= now_ns - dev->first_read_ns;
}

GBytes *videodev_read_frame(Videodev *dev, int64_t now_ns) {
    GBytes *newest = NULL;

    qemu_mutex_lock(&dev->lock);
    if (!dev->has_read) {
        dev->first_read_ns = now_ns;
        dev->has_read = true;
    }
    while (!g_queue_is_empty(&dev->frames) && videodev_frame_is_due(dev, g_queue_peek_head(&dev->frames), now_ns)) {
        VideodevFrame *frame = g_queue_pop_head(&dev->frames);
        if (newest)
            g_bytes_unref(newest);
        newest = frame->data;
        g_free(frame);
    }
    if (newest)
        qemu_cond_broadcast(&dev->space);
    qemu_mutex_unlock(&dev->lock);
    return newest;
}

bool videodev_publish_frame(
    Videodev *dev,
    uint64_t generation,
    GBytes *frame,
    int64_t pts_ns,
    uint32_t max_queued
) {
    qemu_mutex_lock(&dev->lock);
    while (generation == dev->stream.generation && pts_ns != VIDEODEV_PTS_LIVE &&
           g_queue_get_length(&dev->frames) >= max_queued) {
        qemu_cond_wait(&dev->space, &dev->lock);
    }

    bool is_current = dev->is_streaming && generation == dev->stream.generation;
    if (is_current) {
        if (pts_ns == VIDEODEV_PTS_LIVE)
            g_queue_clear_full(&dev->frames, videodev_frame_free);
        VideodevFrame *entry = g_new(VideodevFrame, 1);
        *entry = (VideodevFrame) { frame, pts_ns };
        g_queue_push_tail(&dev->frames, entry);
    }
    qemu_mutex_unlock(&dev->lock);

    if (!is_current)
        g_bytes_unref(frame);
    return is_current;
}

GBytes *videodev_scale_frame(
    const VideodevStream *stream,
    const uint8_t *picture,
    uint32_t width,
    uint32_t height,
    size_t stride
) {
    size_t row_bytes = (size_t) stream->width * VIDEODEV_RGB_BYTES;
    uint8_t *rgb = g_malloc(row_bytes * stream->height);
    uint64_t crop_width = width;
    uint64_t crop_height = height;

    if ((uint64_t) width * stream->height > (uint64_t) height * stream->width) {
        crop_width = (uint64_t) height * stream->width / stream->height;
    } else {
        crop_height = (uint64_t) width * stream->height / stream->width;
    }
    uint32_t left = (width - crop_width) / 2;
    uint32_t top = (height - crop_height) / 2;

    for (uint32_t y = 0; y < stream->height; y++) {
        const uint8_t *picture_row = &picture[(top + y * crop_height / stream->height) * stride];
        uint8_t *row = &rgb[y * row_bytes];
        for (uint32_t x = 0; x < stream->width; x++) {
            uint32_t picture_x = left + x * crop_width / stream->width;
            memcpy(&row[x * VIDEODEV_RGB_BYTES], &picture_row[picture_x * VIDEODEV_RGB_BYTES], VIDEODEV_RGB_BYTES);
        }
    }
    return g_bytes_new_take(rgb, row_bytes * stream->height);
}

static void videodev_instance_init(Object *obj) {
    Videodev *dev = VIDEODEV(obj);

    qemu_mutex_init(&dev->lock);
    qemu_cond_init(&dev->changed);
    qemu_cond_init(&dev->space);
    g_queue_init(&dev->frames);
}

static void videodev_instance_finalize(Object *obj) {
    Videodev *dev = VIDEODEV(obj);

    g_queue_clear_full(&dev->frames, videodev_frame_free);
    qemu_cond_destroy(&dev->changed);
    qemu_cond_destroy(&dev->space);
    qemu_mutex_destroy(&dev->lock);
}

static const TypeInfo videodev_info = {
    .name = TYPE_VIDEODEV,
    .parent = TYPE_OBJECT,
    .abstract = true,
    .instance_size = sizeof(Videodev),
    .instance_init = videodev_instance_init,
    .instance_finalize = videodev_instance_finalize,
    .class_size = sizeof(VideodevClass),
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_USER_CREATABLE },
        { NULL },
    },
};

static void videodev_register_types(void) {
    type_register_static(&videodev_info);
}

type_init(videodev_register_types)
