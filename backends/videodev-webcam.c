/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/error-report.h"
#include "qom/object_interfaces.h"

#include "videodev-gst.h"

#define TYPE_VIDEODEV_WEBCAM "videodev-webcam"
OBJECT_DECLARE_SIMPLE_TYPE(VideodevWebcam, VIDEODEV_WEBCAM)

#define VIDEODEV_WEBCAM_DEFAULT_SOURCE "autovideosrc"

/*
 * A live source in host time: the device shows the newest frame. The camera
 * opens on the backend thread and its frames are scaled on the GStreamer
 * streaming thread.
 */
struct VideodevWebcam {
    Videodev parent_obj;
    char *source;
    GstElement *pipeline;
    VideodevStream stream;
};

static void videodev_webcam_complete(UserCreatable *_uc, Error **errp) {
    videodev_gst_init(errp);
}

static GstFlowReturn videodev_webcam_handle_sample(GstAppSink *sink, gpointer opaque) {
    VideodevWebcam *s = opaque;
    GstSample *sample = gst_app_sink_pull_sample(sink);

    if (!sample)
        return GST_FLOW_EOS;
    GBytes *frame = videodev_gst_scale_sample(&s->stream, sample);
    gst_sample_unref(sample);
    if (frame)
        videodev_publish_frame(VIDEODEV(s), s->stream.generation, frame, VIDEODEV_PTS_LIVE, 1);
    return GST_FLOW_OK;
}

static void videodev_webcam_open(Videodev *dev, const VideodevStream *stream) {
    VideodevWebcam *s = VIDEODEV_WEBCAM(dev);
    const char *source = s->source ? s->source : VIDEODEV_WEBCAM_DEFAULT_SOURCE;
    GstAppSinkCallbacks callbacks = { .new_sample = videodev_webcam_handle_sample };
    Error *err = NULL;

    s->pipeline = videodev_gst_create_pipeline(source, &err);
    if (!s->pipeline) {
        error_report_err(err);
        return;
    }
    s->stream = *stream;
    g_autoptr(GstElement) sink = gst_bin_get_by_name(GST_BIN(s->pipeline), "sink");
    gst_app_sink_set_max_buffers(GST_APP_SINK(sink), 1);
    gst_app_sink_set_drop(GST_APP_SINK(sink), true);
    gst_app_sink_set_callbacks(GST_APP_SINK(sink), &callbacks, s, NULL);

    if (gst_element_set_state(s->pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE)
        warn_report("videodev-webcam: cannot start '%s'", source);
}

static void videodev_webcam_close(Videodev *dev) {
    VideodevWebcam *s = VIDEODEV_WEBCAM(dev);

    if (!s->pipeline)
        return;
    gst_element_set_state(s->pipeline, GST_STATE_NULL);
    g_clear_pointer(&s->pipeline, gst_object_unref);
}

static char *videodev_webcam_get_source(Object *obj, Error **_errp) {
    return g_strdup(VIDEODEV_WEBCAM(obj)->source);
}

static void videodev_webcam_set_source(Object *obj, const char *value, Error **_errp) {
    VideodevWebcam *s = VIDEODEV_WEBCAM(obj);

    g_free(s->source);
    s->source = g_strdup(value);
}

static void videodev_webcam_finalize(Object *obj) {
    videodev_join_thread(VIDEODEV(obj));
    g_free(VIDEODEV_WEBCAM(obj)->source);
}

static void videodev_webcam_class_init(ObjectClass *klass, const void *_data) {
    VideodevClass *vc = VIDEODEV_CLASS(klass);
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);

    vc->open = videodev_webcam_open;
    vc->close = videodev_webcam_close;
    ucc->complete = videodev_webcam_complete;
    object_class_property_add_str(klass, "source", videodev_webcam_get_source, videodev_webcam_set_source);
    object_class_property_set_description(klass, "source",
        "gst-launch description of the live source (default: " VIDEODEV_WEBCAM_DEFAULT_SOURCE ")");
}

static const TypeInfo videodev_webcam_info = {
    .name = TYPE_VIDEODEV_WEBCAM,
    .parent = TYPE_VIDEODEV,
    .instance_size = sizeof(VideodevWebcam),
    .instance_finalize = videodev_webcam_finalize,
    .class_init = videodev_webcam_class_init,
};

static void videodev_webcam_register_types(void) {
    type_register_static(&videodev_webcam_info);
}

type_init(videodev_webcam_register_types)
