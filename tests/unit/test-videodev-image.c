/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <png.h>
#include "qapi/error.h"
#include "qemu/module.h"
#include "qom/object_interfaces.h"

#include "system/videodev.h"

#define IMAGE_SIZE 4

typedef struct Pixel Pixel;

struct Pixel {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

static char *image_path;

static Pixel image_pixel(uint32_t x, uint32_t y) {
    return (Pixel) { x * 16 + y, 100 + x, 200 + y };
}

static void write_image(void) {
    Pixel pixels[IMAGE_SIZE * IMAGE_SIZE];
    png_image image = {
        .version = PNG_IMAGE_VERSION,
        .width = IMAGE_SIZE,
        .height = IMAGE_SIZE,
        .format = PNG_FORMAT_RGB,
    };

    for (uint32_t y = 0; y < IMAGE_SIZE; y++) {
        for (uint32_t x = 0; x < IMAGE_SIZE; x++)
            pixels[y * IMAGE_SIZE + x] = image_pixel(x, y);
    }
    g_assert_true(png_image_write_to_file(&image, image_path, 0, pixels, 0, NULL));
}

static Videodev *videodev_image_new(void) {
    Object *obj = object_new("videodev-image");

    object_property_set_str(obj, "file", image_path, &error_abort);
    user_creatable_complete(USER_CREATABLE(obj), &error_abort);
    return VIDEODEV(obj);
}

static GBytes *wait_frame(Videodev *dev, int64_t now_ns) {
    for (int i = 0; i < 500; i++) {
        GBytes *frame = videodev_read_frame(dev, now_ns);
        if (frame)
            return frame;
        g_usleep(10000);
    }
    g_assert_not_reached();
}

static void check_frame(uint32_t width, uint32_t height, const Pixel *expected) {
    Videodev *dev = videodev_image_new();

    videodev_start(dev, width, height);
    g_autoptr(GBytes) frame = wait_frame(dev, 0);
    g_assert_cmpmem(g_bytes_get_data(frame, NULL), g_bytes_get_size(frame), expected, width * height * sizeof(Pixel));
    g_assert_null(videodev_read_frame(dev, 1));
    videodev_stop(dev);
    object_unref(OBJECT(dev));
}

static void test_scale_up(void) {
    Pixel expected[IMAGE_SIZE * 2 * IMAGE_SIZE * 2];

    for (uint32_t y = 0; y < IMAGE_SIZE * 2; y++) {
        for (uint32_t x = 0; x < IMAGE_SIZE * 2; x++)
            expected[y * IMAGE_SIZE * 2 + x] = image_pixel(x / 2, y / 2);
    }
    check_frame(IMAGE_SIZE * 2, IMAGE_SIZE * 2, expected);
}

static void test_scale_down(void) {
    const Pixel expected[] = {
        image_pixel(0, 0), image_pixel(2, 0),
        image_pixel(0, 2), image_pixel(2, 2),
    };
    check_frame(2, 2, expected);
}

static void test_crop_rows(void) {
    const Pixel expected[] = { image_pixel(0, 1), image_pixel(2, 1) };
    check_frame(2, 1, expected);
}

static void test_crop_columns(void) {
    const Pixel expected[] = { image_pixel(1, 0), image_pixel(1, 2) };
    check_frame(1, 2, expected);
}

int main(int argc, char **argv) {
    g_autofree char *directory = g_dir_make_tmp("videodev-image-XXXXXX", NULL);
    int result;

    g_test_init(&argc, &argv, NULL);
    module_call_init(MODULE_INIT_QOM);
    image_path = g_build_filename(directory, "image.png", NULL);
    write_image();

    g_test_add_func("/videodev-image/scale-up", test_scale_up);
    g_test_add_func("/videodev-image/scale-down", test_scale_down);
    g_test_add_func("/videodev-image/crop-rows", test_crop_rows);
    g_test_add_func("/videodev-image/crop-columns", test_crop_columns);
    result = g_test_run();

    unlink(image_path);
    rmdir(directory);
    g_free(image_path);
    return result;
}
