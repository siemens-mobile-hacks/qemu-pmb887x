/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <png.h>
#include "qapi/error.h"
#include "qom/object_interfaces.h"

#include "system/videodev.h"

#define TYPE_VIDEODEV_IMAGE "videodev-image"
OBJECT_DECLARE_SIMPLE_TYPE(VideodevImage, VIDEODEV_IMAGE)

struct VideodevImage {
    Videodev parent_obj;
    char *file;
    uint8_t *image;
    uint32_t image_width;
    uint32_t image_height;
};

static void videodev_image_complete(UserCreatable *uc, Error **errp) {
    VideodevImage *s = VIDEODEV_IMAGE(uc);
    png_image image = { .version = PNG_IMAGE_VERSION };

    if (!s->file) {
        error_setg(errp, "videodev-image: 'file' is required");
        return;
    }
    if (!png_image_begin_read_from_file(&image, s->file)) {
        error_setg(errp, "videodev-image: %s: %s", s->file, image.message);
        return;
    }

    image.format = PNG_FORMAT_RGB;
    g_autofree uint8_t *pixels = g_malloc(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, NULL, pixels, 0, NULL)) {
        error_setg(errp, "videodev-image: %s: %s", s->file, image.message);
        png_image_free(&image);
        return;
    }
    s->image = g_steal_pointer(&pixels);
    s->image_width = image.width;
    s->image_height = image.height;
}

static void videodev_image_open(Videodev *dev, const VideodevStream *stream) {
    VideodevImage *s = VIDEODEV_IMAGE(dev);
    size_t stride = (size_t) s->image_width * VIDEODEV_RGB_BYTES;
    GBytes *frame = videodev_scale_frame(stream, s->image, s->image_width, s->image_height, stride);

    videodev_publish_frame(dev, stream->generation, frame, 0, 1);
}

static char *videodev_image_get_file(Object *obj, Error **_errp) {
    return g_strdup(VIDEODEV_IMAGE(obj)->file);
}

static void videodev_image_set_file(Object *obj, const char *value, Error **_errp) {
    VideodevImage *s = VIDEODEV_IMAGE(obj);

    g_free(s->file);
    s->file = g_strdup(value);
}

static void videodev_image_finalize(Object *obj) {
    VideodevImage *s = VIDEODEV_IMAGE(obj);

    videodev_join_thread(VIDEODEV(obj));
    g_free(s->file);
    g_free(s->image);
}

static void videodev_image_class_init(ObjectClass *klass, const void *_data) {
    VideodevClass *vc = VIDEODEV_CLASS(klass);
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);

    vc->open = videodev_image_open;
    ucc->complete = videodev_image_complete;
    object_class_property_add_str(klass, "file", videodev_image_get_file, videodev_image_set_file);
    object_class_property_set_description(klass, "file", "PNG image in front of the camera");
}

static const TypeInfo videodev_image_info = {
    .name = TYPE_VIDEODEV_IMAGE,
    .parent = TYPE_VIDEODEV,
    .instance_size = sizeof(VideodevImage),
    .instance_finalize = videodev_image_finalize,
    .class_init = videodev_image_class_init,
};

static void videodev_image_register_types(void) {
    type_register_static(&videodev_image_info);
}

type_init(videodev_image_register_types)
