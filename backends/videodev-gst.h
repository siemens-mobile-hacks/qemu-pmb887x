/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BACKENDS_VIDEODEV_GST_H
#define BACKENDS_VIDEODEV_GST_H

#include <gst/app/gstappsink.h>

#include "system/videodev.h"

bool videodev_gst_init(Error **errp);

/*
 * Builds "@source ! videoconvert ! RGB ! appsink" with an appsink named
 * "sink" and a bus that reports errors and keeps no messages.
 */
GstElement *videodev_gst_create_pipeline(const char *source, Error **errp);

GBytes *videodev_gst_scale_sample(const VideodevStream *stream, GstSample *sample);

#endif
