/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <gst/video/video.h>
#include "qapi/error.h"
#include "qemu/error-report.h"

#include "videodev-gst.h"

bool videodev_gst_init(Error **errp) {
    GError *gerror = NULL;

    if (!gst_init_check(NULL, NULL, &gerror)) {
        error_setg(errp, "GStreamer: %s", gerror->message);
        g_error_free(gerror);
        return false;
    }
    return true;
}

static GstBusSyncReply videodev_gst_handle_message(GstBus *_bus, GstMessage *message, gpointer _data) {
    if (GST_MESSAGE_TYPE(message) == GST_MESSAGE_ERROR) {
        GError *gerror = NULL;
        gst_message_parse_error(message, &gerror, NULL);
        warn_report("GStreamer: %s", gerror->message);
        g_error_free(gerror);
    }
    return GST_BUS_DROP;
}

GstElement *videodev_gst_create_pipeline(const char *source, Error **errp) {
    g_autofree char *description = g_strdup_printf(
        "%s ! videoconvert ! video/x-raw,format=RGB ! appsink name=sink sync=false", source);
    GError *gerror = NULL;

    GstElement *pipeline = gst_parse_launch(description, &gerror);
    if (!pipeline) {
        error_setg(errp, "GStreamer: %s", gerror->message);
        g_error_free(gerror);
        return NULL;
    }
    g_autoptr(GstBus) bus = gst_element_get_bus(pipeline);
    gst_bus_set_sync_handler(bus, videodev_gst_handle_message, NULL, NULL);
    return pipeline;
}

GBytes *videodev_gst_scale_sample(const VideodevStream *stream, GstSample *sample) {
    GstVideoInfo info;
    GstVideoFrame frame;

    if (!gst_video_info_from_caps(&info, gst_sample_get_caps(sample)))
        return NULL;
    if (!gst_video_frame_map(&frame, &info, gst_sample_get_buffer(sample), GST_MAP_READ))
        return NULL;
    GBytes *scaled = videodev_scale_frame(stream, GST_VIDEO_FRAME_PLANE_DATA(&frame, 0), GST_VIDEO_FRAME_WIDTH(&frame),
        GST_VIDEO_FRAME_HEIGHT(&frame), GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0));
    gst_video_frame_unmap(&frame);
    return scaled;
}
