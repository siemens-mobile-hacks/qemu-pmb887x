/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef SYSTEM_VIDEODEV_H
#define SYSTEM_VIDEODEV_H

#include "qemu/thread.h"
#include "qom/object.h"

/*
 * A video input backend feeds pictures from a host source to an emulated
 * device. The backend opens, decodes and scales its source in its own
 * threads and publishes finished frames; the device takes the frame due at
 * its own frame time in guest time and never waits for the host. A frame is
 * width x height 8-bit sRGB triplets at the size the device started the
 * stream with.
 */
#define TYPE_VIDEODEV "videodev"
OBJECT_DECLARE_TYPE(Videodev, VideodevClass, VIDEODEV)

#define VIDEODEV_RGB_BYTES 3
#define VIDEODEV_PTS_LIVE (-1)

typedef struct VideodevStream VideodevStream;

/* What a backend thread needs to produce frames for one started stream. */
struct VideodevStream {
    uint64_t generation;
    uint32_t width;
    uint32_t height;
};

/*
 * Both run on the backend thread, which serves one request at a time: open
 * may block while it opens or plays its source, and returns when it is done
 * or when videodev_publish_frame() reports that the stream stopped. close is
 * optional and releases what open left running.
 */
struct VideodevClass {
    ObjectClass parent_class;

    void (*open)(Videodev *dev, const VideodevStream *stream);
    void (*close)(Videodev *dev);
};

struct Videodev {
    Object parent_obj;
    QemuThread thread;
    bool has_thread;
    QemuMutex lock;
    QemuCond changed;
    QemuCond space;
    VideodevStream stream;
    bool is_streaming;
    bool is_quitting;
    GQueue frames;
    int64_t first_read_ns;
    bool has_read;
};

/**
 * videodev_check:
 * @dev: the backend a device property names, or NULL
 * @errp: error object
 *
 * Replaces a NULL @dev with the only videodev object, if there is one.
 * Fails when several videodev objects exist and none was named.
 */
bool videodev_check(Videodev **dev, Error **errp);

/**
 * videodev_start:
 * @dev: the backend
 * @width: frame width in pixels
 * @height: frame height in pixels
 *
 * Asks the backend thread to open its source and returns at once; frames
 * follow when they are ready.
 */
void videodev_start(Videodev *dev, uint32_t width, uint32_t height);

/**
 * videodev_stop:
 * @dev: the backend
 *
 * Drops unread frames and asks the backend thread to release its source;
 * returns at once.
 */
void videodev_stop(Videodev *dev);

/**
 * videodev_read_frame:
 * @dev: a started backend
 * @now_ns: guest time of the read, QEMU_CLOCK_VIRTUAL
 *
 * Returns the newest frame that is due at @now_ns and newer than the frame
 * the previous call returned, or NULL. A timed frame is due when its
 * timestamp is at most @now_ns minus the guest time of the first read; a
 * live frame is due at once. Never waits. The caller owns the reference.
 */
GBytes *videodev_read_frame(Videodev *dev, int64_t now_ns);

/**
 * videodev_publish_frame:
 * @dev: the backend
 * @generation: the stream generation the frame was produced for
 * @frame: width * height * VIDEODEV_RGB_BYTES bytes; the call takes it
 * @pts_ns: timestamp from the start of the source, or VIDEODEV_PTS_LIVE
 * @max_queued: timed frames waiting before the call blocks
 *
 * For backend threads. A live frame replaces every unread frame. A timed
 * frame is queued; the call waits while @max_queued frames are unread.
 * Returns false and drops @frame when the stream has stopped or restarted.
 */
bool videodev_publish_frame(
    Videodev *dev,
    uint64_t generation,
    GBytes *frame,
    int64_t pts_ns,
    uint32_t max_queued
);

/**
 * videodev_join_thread:
 * @dev: the backend
 *
 * For backend finalizers: stops the stream and waits for the backend thread,
 * if the first videodev_start() created one, to close the source and exit
 * before the backend frees what it uses.
 */
void videodev_join_thread(Videodev *dev);

/**
 * videodev_scale_frame:
 * @stream: the stream the frame is for
 * @picture: 8-bit sRGB triplets, rows @stride bytes apart
 * @width: picture width in pixels
 * @height: picture height in pixels
 * @stride: bytes from one picture row to the next
 *
 * For backend threads: scales @picture to fill the frame, cropping the excess
 * of the other aspect ratio around the centre.
 */
GBytes *videodev_scale_frame(
    const VideodevStream *stream,
    const uint8_t *picture,
    uint32_t width,
    uint32_t height,
    size_t stride
);

#endif
