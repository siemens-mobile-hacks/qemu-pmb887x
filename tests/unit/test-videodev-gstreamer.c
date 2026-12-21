/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <gst/gst.h>
#include "qapi/error.h"
#include "qemu/module.h"
#include "qom/object_interfaces.h"

#include "system/videodev.h"

#define FRAME_WIDTH 16
#define FRAME_HEIGHT 8
#define FRAME_BYTES (FRAME_WIDTH * FRAME_HEIGHT * VIDEODEV_RGB_BYTES)
#define MS INT64_C(1000000)
#define DECODE_WAIT_US 200000

static char *video_path;

static void write_video(void) {
    g_autofree char *description = g_strdup_printf(
        "videotestsrc pattern=solid-color foreground-color=0xff102030 num-buffers=5 ! "
        "video/x-raw,format=BGR,width=%d,height=%d,framerate=10/1 ! matroskamux ! filesink location=%s",
        FRAME_WIDTH, FRAME_HEIGHT, video_path);
    g_autoptr(GstElement) pipeline = gst_parse_launch(description, NULL);

    g_assert_nonnull(pipeline);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);
    g_autoptr(GstBus) bus = gst_element_get_bus(pipeline);
    GstMessageType end = GST_MESSAGE_EOS | GST_MESSAGE_ERROR;
    g_autoptr(GstMessage) message = gst_bus_timed_pop_filtered(bus, GST_CLOCK_TIME_NONE, end);
    g_assert_cmpint(GST_MESSAGE_TYPE(message), ==, GST_MESSAGE_EOS);
    gst_element_set_state(pipeline, GST_STATE_NULL);
}

static Videodev *videodev_new(const char *type, const char *property, const char *value) {
    Object *obj = object_new(type);

    object_property_set_str(obj, property, value, &error_abort);
    user_creatable_complete(USER_CREATABLE(obj), &error_abort);
    videodev_start(VIDEODEV(obj), FRAME_WIDTH, FRAME_HEIGHT);
    return VIDEODEV(obj);
}

static void videodev_free(Videodev *dev) {
    videodev_stop(dev);
    object_unref(OBJECT(dev));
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

static GBytes *read_after_decoding(Videodev *dev, int64_t now_ns) {
    g_usleep(DECODE_WAIT_US);
    return videodev_read_frame(dev, now_ns);
}

static void check_solid_color(GBytes *frame) {
    uint8_t expected[FRAME_BYTES];

    for (size_t i = 0; i < FRAME_BYTES; i += VIDEODEV_RGB_BYTES)
        memcpy(&expected[i], (const uint8_t[]) { 0x10, 0x20, 0x30 }, VIDEODEV_RGB_BYTES);
    g_assert_cmpmem(g_bytes_get_data(frame, NULL), g_bytes_get_size(frame), expected, FRAME_BYTES);
}

static void test_video_color(void) {
    Videodev *dev = videodev_new("videodev-video", "file", video_path);
    g_autoptr(GBytes) frame = wait_frame(dev, 0);

    check_solid_color(frame);
    videodev_free(dev);
}

static void test_video_guest_time(void) {
    Videodev *dev = videodev_new("videodev-video", "file", video_path);
    int64_t start_ns = 5000 * MS;

    g_bytes_unref(wait_frame(dev, start_ns));
    g_assert_null(read_after_decoding(dev, start_ns + 50 * MS));
    g_bytes_unref(wait_frame(dev, start_ns + 100 * MS));
    g_assert_null(read_after_decoding(dev, start_ns + 100 * MS));
    g_bytes_unref(wait_frame(dev, start_ns + 450 * MS));
    g_assert_null(read_after_decoding(dev, start_ns + 450 * MS));
    g_bytes_unref(wait_frame(dev, start_ns + 500 * MS));
    g_bytes_unref(wait_frame(dev, start_ns + 3000 * MS));
    videodev_free(dev);
}

static void test_webcam_color(void) {
    Videodev *dev = videodev_new("videodev-webcam", "source",
        "videotestsrc is-live=true pattern=solid-color foreground-color=0xff102030");
    g_autoptr(GBytes) frame = wait_frame(dev, 0);

    check_solid_color(frame);
    videodev_free(dev);
}

int main(int argc, char **argv) {
    g_autofree char *directory = g_dir_make_tmp("videodev-gstreamer-XXXXXX", NULL);
    int result;

    g_test_init(&argc, &argv, NULL);
    gst_init(NULL, NULL);
    module_call_init(MODULE_INIT_QOM);
    video_path = g_build_filename(directory, "video.mkv", NULL);
    write_video();

    g_test_add_func("/videodev-video/color", test_video_color);
    g_test_add_func("/videodev-video/guest-time", test_video_guest_time);
    g_test_add_func("/videodev-webcam/color", test_webcam_color);
    result = g_test_run();

    unlink(video_path);
    rmdir(directory);
    g_free(video_path);
    return result;
}
