/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/error-report.h"
#include "qom/object_interfaces.h"

#include "videodev-gst.h"

#define TYPE_VIDEODEV_VIDEO "videodev-video"
OBJECT_DECLARE_SIMPLE_TYPE(VideodevVideo, VIDEODEV_VIDEO)

#define VIDEODEV_VIDEO_QUEUED_FRAMES 4

/*
 * Plays a file in a loop in guest time: every frame carries its timestamp
 * from the first frame of the first pass, so the device shows the same frame
 * at the same guest time on every host that decodes ahead of it.
 */
struct VideodevVideo {
    Videodev parent_obj;
    char *file;
};

static void videodev_video_complete(UserCreatable *uc, Error **errp) {
    VideodevVideo *s = VIDEODEV_VIDEO(uc);

    if (!s->file) {
        error_setg(errp, "videodev-video: 'file' is required");
        return;
    }
    videodev_gst_init(errp);
}

static GstClockTime videodev_video_get_pts(GstSample *sample) {
    GstClockTime pts = GST_BUFFER_PTS(gst_sample_get_buffer(sample));
    return GST_CLOCK_TIME_IS_VALID(pts) ? pts : 0;
}

/* Returns the length of the pass, or 0 when the file has no frames or the stream stopped. */
static int64_t videodev_video_play_pass(
    GstAppSink *sink,
    Videodev *dev,
    const VideodevStream *stream,
    int64_t pass_start_ns
) {
    GstClockTime first_pts = GST_CLOCK_TIME_NONE;
    int64_t end_ns = 0;
    GstSample *sample;

    while ((sample = gst_app_sink_pull_sample(sink))) {
        GstBuffer *buffer = gst_sample_get_buffer(sample);
        GstClockTime pts = videodev_video_get_pts(sample);
        if (!GST_CLOCK_TIME_IS_VALID(first_pts))
            first_pts = pts;
        int64_t frame_ns = pts - first_pts;
        GstClockTime duration = GST_BUFFER_DURATION(buffer);
        end_ns = frame_ns + (GST_CLOCK_TIME_IS_VALID(duration) ? duration : 0);

        GBytes *frame = videodev_gst_scale_sample(stream, sample);
        gst_sample_unref(sample);
        if (frame && !videodev_publish_frame(dev, stream->generation, frame, pass_start_ns + frame_ns,
                VIDEODEV_VIDEO_QUEUED_FRAMES)) {
            return 0;
        }
    }
    return GST_CLOCK_TIME_IS_VALID(first_pts) ? MAX(end_ns, 1) : 0;
}

static void videodev_video_play(Videodev *dev, GstElement *pipeline, GstAppSink *sink, const VideodevStream *stream) {
    int64_t pass_start_ns = 0;

    for (;;) {
        int64_t pass_ns = videodev_video_play_pass(sink, dev, stream, pass_start_ns);
        if (pass_ns == 0)
            return;
        pass_start_ns += pass_ns;
        GstSeekFlags flags = GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT;
        if (!gst_element_seek_simple(pipeline, GST_FORMAT_TIME, flags, 0))
            return;
    }
}

static void videodev_video_open(Videodev *dev, const VideodevStream *stream) {
    VideodevVideo *s = VIDEODEV_VIDEO(dev);
    Error *err = NULL;

    g_autoptr(GstElement) pipeline = videodev_gst_create_pipeline("filesrc name=file ! decodebin", &err);
    if (!pipeline) {
        error_report_err(err);
        return;
    }
    g_autoptr(GstElement) file = gst_bin_get_by_name(GST_BIN(pipeline), "file");
    g_object_set(file, "location", s->file, NULL);
    g_autoptr(GstElement) sink = gst_bin_get_by_name(GST_BIN(pipeline), "sink");
    gst_app_sink_set_max_buffers(GST_APP_SINK(sink), 1);

    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        warn_report("videodev-video: cannot play %s", s->file);
    } else {
        videodev_video_play(dev, pipeline, GST_APP_SINK(sink), stream);
    }
    gst_element_set_state(pipeline, GST_STATE_NULL);
}

static char *videodev_video_get_file(Object *obj, Error **_errp) {
    return g_strdup(VIDEODEV_VIDEO(obj)->file);
}

static void videodev_video_set_file(Object *obj, const char *value, Error **_errp) {
    VideodevVideo *s = VIDEODEV_VIDEO(obj);

    g_free(s->file);
    s->file = g_strdup(value);
}

static void videodev_video_finalize(Object *obj) {
    videodev_join_thread(VIDEODEV(obj));
    g_free(VIDEODEV_VIDEO(obj)->file);
}

static void videodev_video_class_init(ObjectClass *klass, const void *_data) {
    VideodevClass *vc = VIDEODEV_CLASS(klass);
    UserCreatableClass *ucc = USER_CREATABLE_CLASS(klass);

    vc->open = videodev_video_open;
    ucc->complete = videodev_video_complete;
    object_class_property_add_str(klass, "file", videodev_video_get_file, videodev_video_set_file);
    object_class_property_set_description(klass, "file", "Video or animation file played in guest time");
}

static const TypeInfo videodev_video_info = {
    .name = TYPE_VIDEODEV_VIDEO,
    .parent = TYPE_VIDEODEV,
    .instance_size = sizeof(VideodevVideo),
    .instance_finalize = videodev_video_finalize,
    .class_init = videodev_video_class_init,
};

static void videodev_video_register_types(void) {
    type_register_static(&videodev_video_info);
}

type_init(videodev_video_register_types)
