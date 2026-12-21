/*
 * videodev-page: the user interface's camera as an emulated phone's.
 *
 * The user interface opens its camera only while the phone has its own on,
 * and it sends a picture only when the last one has been used: at the
 * sensor's 1280x1024 a picture is 4 MB, and an emulated phone takes far
 * fewer of them than a webcam makes.  page_camera_state() tells it both.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include "qemu/atomic.h"
#include "qemu/module.h"
#include "qemu/thread.h"
#include "system/videodev.h"
#include "page.h"

#define TYPE_VIDEODEV_PAGE "videodev-page"
OBJECT_DECLARE_SIMPLE_TYPE(VideodevPage, VIDEODEV_PAGE)

/* how soon the backend thread sees that the phone took a frame or stopped */
#define PAGE_CAMERA_POLL_MS 20

struct VideodevPage {
    Videodev parent_obj;
};

typedef struct PagePicture {
    uint32_t width;
    uint32_t height;
    uint8_t rgb[];
} PagePicture;

static PagePicture *filling;    /* the transport's thread only */
static PagePicture *ready;
static QemuSemaphore ready_sem;
static int camera_state;

int page_camera_state(void)
{
    return qatomic_read(&camera_state);
}

uint8_t *page_camera_buf(uint32_t width, uint32_t height)
{
    g_clear_pointer(&filling, g_free);
    if (!width || !height || width > PAGE_CAMERA_MAX_SIDE ||
        height > PAGE_CAMERA_MAX_SIDE) {
        return NULL;
    }
    filling = g_malloc(sizeof(*filling) +
                       (size_t)width * height * VIDEODEV_RGB_BYTES);
    filling->width = width;
    filling->height = height;
    return filling->rgb;
}

void page_camera_put(void)
{
    if (filling) {
        g_free(qatomic_xchg(&ready, g_steal_pointer(&filling)));
        qemu_sem_post(&ready_sem);
    }
}

static void videodev_page_open(Videodev *dev, const VideodevStream *stream)
{
    /* a picture from before the phone last closed its camera */
    g_free(qatomic_xchg(&ready, NULL));

    for (;;) {
        g_autofree PagePicture *picture = NULL;
        bool is_current, is_used;

        qemu_mutex_lock(&dev->lock);
        is_current = dev->is_streaming &&
                     dev->stream.generation == stream->generation;
        is_used = g_queue_is_empty(&dev->frames);
        qemu_mutex_unlock(&dev->lock);
        if (!is_current) {
            break;
        }

        picture = qatomic_xchg(&ready, NULL);
        if (picture) {
            GBytes *frame = videodev_scale_frame(
                stream, picture->rgb, picture->width, picture->height,
                (size_t)picture->width * VIDEODEV_RGB_BYTES);

            qatomic_set(&camera_state, PAGE_CAMERA_ON);
            videodev_publish_frame(dev, stream->generation, frame,
                                   VIDEODEV_PTS_LIVE, 1);
            continue;
        }
        qatomic_set(&camera_state,
                    PAGE_CAMERA_ON | (is_used ? PAGE_CAMERA_WANTS : 0));
        qemu_sem_timedwait(&ready_sem, PAGE_CAMERA_POLL_MS);
    }
    qatomic_set(&camera_state, 0);
}

static void videodev_page_finalize(Object *obj)
{
    videodev_join_thread(VIDEODEV(obj));
}

static void videodev_page_class_init(ObjectClass *klass, const void *data)
{
    VIDEODEV_CLASS(klass)->open = videodev_page_open;
}

static const TypeInfo videodev_page_info = {
    .name = TYPE_VIDEODEV_PAGE,
    .parent = TYPE_VIDEODEV,
    .instance_size = sizeof(VideodevPage),
    .instance_finalize = videodev_page_finalize,
    .class_init = videodev_page_class_init,
};

static void videodev_page_register_types(void)
{
    qemu_sem_init(&ready_sem, 0);
    type_register_static(&videodev_page_info);
}

type_init(videodev_page_register_types)
