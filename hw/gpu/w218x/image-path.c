/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

/* Measured on a W2182 with images of 256x256 pixels: SCLK clocks for a macroblock of 16x16 output pixels. */
#define COPY_CLOCKS 151
#define COPY_YUV422_CLOCKS 186
#define ZOOM_CLOCKS 202
#define ZOOM_YUV422_CLOCKS 266
#define ENLARGE_CLOCKS 520
#define ENCODER_CLOCKS 380
#define ZOOM_UNIT 16
/* The firmware value of this register that lets the digital zoom work; it is 0 without the zoom. */
#define ZOOM_ROUTE 0x56
#define LINES_PER_PAIR 2

static uint32_t path_get_mode(const W218xImagePath *path) {
    return path->config.control & W218X_JM_CONTROL_JM_CTL_MODE;
}

static bool path_has_yuv422_input(const W218xImagePath *path) {
    return (path->config.control & W218X_JM_CONTROL_JM_CTL_INPUT_FMT) == W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV422;
}

static bool path_has_zoom(const W218xImagePath *path) {
    return (path->config.zoom & W218X_DZ_CNTL_ENABLE) != 0;
}

/* The digital zoom enlarges this many input pixels and lines to a macroblock. */
static uint32_t path_get_zoom_pixels(const W218xImagePath *path) {
    uint32_t zoom = path->config.zoom & W218X_DZ_CNTL_ZOOM;

    return path_has_zoom(path) && zoom ? zoom : ZOOM_UNIT;
}

static bool path_is_enlarged(const W218xImagePath *path) {
    return path_get_zoom_pixels(path) < ZOOM_UNIT;
}

static uint32_t path_get_mcus_per_line(const W218xImagePath *path) {
    uint32_t width = (path->config.image_size & W218X_JM_IMAGE_CNTRL_WIDTH) >> W218X_JM_IMAGE_CNTRL_WIDTH_SHIFT;

    return DIV_ROUND_UP(width, W218X_MCU_PIXELS);
}

static uint32_t path_get_image_mcus(const W218xImagePath *path) {
    uint32_t lines = path->config.image_size & W218X_JM_IMAGE_CNTRL_HEIGHT;

    return path_get_mcus_per_line(path) * DIV_ROUND_UP(lines, W218X_MCU_PIXELS);
}

static uint32_t path_get_mcu_clocks(const W218xImagePath *path) {
    bool is_yuv422 = path_has_yuv422_input(path);

    if (path_get_mode(path) != W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW)
        return ENCODER_CLOCKS;
    if (path_is_enlarged(path))
        return ENLARGE_CLOCKS;
    if (path_has_zoom(path))
        return is_yuv422 ? ZOOM_YUV422_CLOCKS : ZOOM_CLOCKS;
    return is_yuv422 ? COPY_YUV422_CLOCKS : COPY_CLOCKS;
}

static int64_t path_get_mcu_ns(W218xState *s) {
    return muldiv64(path_get_mcu_clocks(&s->image_path), NANOSECONDS_PER_SECOND, w218x_clock_get_system_hz(s));
}

static bool path_is_routed(const W218xImagePath *path) {
    return path->config.zoom_route == (path_has_zoom(path) ? ZOOM_ROUTE : 0);
}

/* Measured on a W2182: these settings read the source for ever and give no output. */
static bool path_is_stuck(const W218xImagePath *path) {
    uint32_t format = path->config.source.control & W218X_RTDMA_VP_RD_BUF_BUF_FORMAT;
    bool is_yuv420_source = (format & W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_YUV420) != 0;

    switch (path_get_mode(path)) {
        case W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE:
        case W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW:
        case W218X_JM_CONTROL_JM_CTL_MODE_MPEG_ENCODE:
        case W218X_JM_CONTROL_JM_CTL_MODE_MPEG_DIFF_ENCODE:
        case W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE_DC:
            break;
        default:
            return true;
    }
    if (path->is_broken || (path->config.control & W218X_JM_CONTROL_JM_SOFT_RESET) || !path_get_image_mcus(path))
        return true;
    if (!path_has_yuv422_input(path) && (path->config.control & W218X_JM_CONTROL_JM_CTL_FMT_CONV))
        return true;
    return is_yuv420_source && path->config.source.lines == 1;
}

static W218xImagePathConfig path_read_config(W218xState *s) {
    return (W218xImagePathConfig) {
        .control = s->mm[W218X_JM_CONTROL / 4],
        .output_options = s->mm[W218X_JM_OUTPUT_CNTL / 4],
        .zoom = s->mm[W218X_DZ_CNTL / 4],
        .zoom_route = s->mm[W218X_DZ_CHANNEL_SELECT / 4],
        .image_size = s->mm[W218X_JM_IMAGE_CNTRL / 4],
        .source = w218x_rtdma_read_config(s, W218X_RTDMA_VP_RD),
        .output = w218x_rtdma_read_config(s, W218X_RTDMA_VP_WR),
    };
}

static uint32_t path_find_free_buffer(W218xState *s, uint32_t buffer) {
    for (uint32_t i = 1; i < W218X_RTDMA_BUFFERS; i++) {
        uint32_t candidate = (buffer + i) % W218X_RTDMA_BUFFERS;
        if (!w218x_rtdma_is_busy(s, W218X_RTDMA_VP_WR, candidate))
            return candidate;
    }
    return buffer;
}

static bool path_skips_busy(const W218xImagePath *path) {
    return (path->config.output.control & W218X_RTDMA_VP_WR_BUF_SKIP_BUSY) != 0;
}

static bool path_holds_last_image(const W218xImagePath *path) {
    return path_skips_busy(path) && (path->config.output.control & W218X_RTDMA_VP_WR_BUF_DROP_BUSY);
}

static void path_publish_held_image(W218xState *s) {
    s->image_path.has_held_image = false;
    w218x_rtdma_publish_buffer(s, W218X_RTDMA_VP_WR, s->image_path.held_buffer);
}

/*
 * Measured on a W2182: the first image after a start goes to START_BUF even if that is busy. Later images of a chain
 * are lost with SKIP_BUSY while all buffers are busy. With DROP_BUSY too an image is held back in its busy buffer while
 * no other buffer is free: the next one replaces it, or publishes it if a buffer became free.
 */
static void path_start_output(W218xState *s) {
    W218xImagePath *path = &s->image_path;
    bool is_discarded = false;

    if (path->is_first_output) {
        bool is_target_free = !w218x_rtdma_is_busy(s, W218X_RTDMA_VP_WR, path->output_buffer);
        if (path->has_held_image && path->held_buffer != path->output_buffer && is_target_free)
            path_publish_held_image(s);
        path->has_held_image = false;
    } else if (path_holds_last_image(path)) {
        uint32_t free_buffer = path_find_free_buffer(s, path->output_buffer);
        if (path->has_held_image && free_buffer != path->output_buffer) {
            path_publish_held_image(s);
            path->output_buffer = free_buffer;
        }
    } else if (path_skips_busy(path) && w218x_rtdma_is_busy(s, W218X_RTDMA_VP_WR, path->output_buffer)) {
        uint32_t free_buffer = path_find_free_buffer(s, path->output_buffer);
        is_discarded = free_buffer == path->output_buffer;
        path->output_buffer = free_buffer;
    }

    w218x_rtdma_transfer_start(&path->output, W218X_RTDMA_VP_WR, &path->config.output);
    path->output.segments[0] = (W218xRtdmaSegment) { .buffer = path->output_buffer };
    path->output.segment_count = 1;
    path->output.is_discarded = is_discarded;
    path->is_first_output = false;
    path->is_output_started = true;
}

static void path_finish_output(W218xState *s) {
    W218xImagePath *path = &s->image_path;
    uint32_t buffer = path->output_buffer;

    w218x_rtdma_count_frame(s, W218X_RTDMA_VP_WR);
    path->is_output_started = false;
    path->has_lost_output |= path->output.has_lost_data;
    if (path->output.is_discarded)
        return;

    if (path_holds_last_image(path)) {
        uint32_t free_buffer = path_find_free_buffer(s, buffer);
        if (free_buffer == buffer) {
            path->has_held_image = true;
            path->held_buffer = buffer;
            w218x_rtdma_mark_busy(s, W218X_RTDMA_VP_WR, buffer);
            return;
        }
        path->has_held_image = false;
        path->output_buffer = free_buffer;
    } else {
        path->output_buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VP_WR, buffer);
    }
    w218x_rtdma_publish_buffer(s, W218X_RTDMA_VP_WR, buffer);
}

void w218x_image_path_write_output(W218xState *s, const uint8_t *data, uint32_t size) {
    W218xImagePath *path = &s->image_path;

    while (size) {
        if (!path->is_output_started)
            path_start_output(s);
        uint32_t written = w218x_rtdma_transfer_write(s, &path->output, data, size);
        data += written;
        size -= written;
        if (path->output.is_done)
            path_finish_output(s);
    }
}

static void path_write_preview(W218xState *s, const W218xMcu *mcu) {
    W218xImagePath *path = &s->image_path;
    uint32_t scale = path->config.control & W218X_JM_CONTROL_JM_DECODE_SCALE;
    bool is_line_start = path->mcu % path_get_mcus_per_line(path) == 0;
    W218xReducedMcu reduced = w218x_scaler_reduce(&path->scaler, mcu,
        scale >> W218X_JM_CONTROL_JM_DECODE_SCALE_SHIFT, is_line_start);

    w218x_image_path_write_output(s, reduced.luma, reduced.luma_size);
    if (path->config.output_options & W218X_JM_OUTPUT_CNTL_NV12) {
        uint8_t pairs[sizeof(reduced.chroma)];
        for (uint32_t i = 0; i < reduced.chroma_size; i++) {
            pairs[2 * i] = reduced.chroma[0][i];
            pairs[2 * i + 1] = reduced.chroma[1][i];
        }
        w218x_image_path_write_output(s, pairs, 2 * reduced.chroma_size);
    } else {
        w218x_image_path_write_output(s, reduced.chroma[0], reduced.chroma_size);
        w218x_image_path_write_output(s, reduced.chroma[1], reduced.chroma_size);
    }
}

/* The lines of the current source plane that are in its buffers. */
static uint32_t path_get_ready_end_line(const W218xImagePath *path) {
    const W218xRtdmaTransfer *source = &path->source;
    uint32_t end_line = 0;

    for (uint32_t i = 0; i < source->segment_count; i++) {
        const W218xRtdmaSegment *segment = &source->segments[i];
        if (i && segment->first_line <= source->segments[i - 1].first_line)
            break;
        end_line = segment->first_line + segment->lines;
    }
    return end_line;
}

static uint32_t path_get_row_line(const W218xImagePath *path) {
    return path->source.block_y * path->source.config.block_lines;
}

static bool path_is_row_ready(const W218xImagePath *path) {
    uint32_t row_end = path_get_row_line(path) + path->source.config.block_lines;

    return !path_is_stuck(path) && path->source.segment_count &&
        MIN(row_end, path->source.config.lines) <= path_get_ready_end_line(path);
}

static void path_drop_first_segment(W218xState *s) {
    W218xRtdmaTransfer *source = &s->image_path.source;

    if (s->image_path.is_following_vip)
        w218x_rtdma_mark_read(s, source->segments[0].buffer);
    source->segment_count--;
    memmove(&source->segments[0], &source->segments[1], source->segment_count * sizeof(source->segments[0]));
}

/* The buffers of the next plane may already be in the queue. */
static void path_start_plane(W218xState *s) {
    W218xImagePath *path = &s->image_path;
    W218xRtdmaTransfer previous = path->source;

    path->config = path->next_config;
    w218x_rtdma_transfer_start(&path->source, W218X_RTDMA_VP_RD, &path->config.source);
    memcpy(path->source.segments, previous.segments, sizeof(previous.segments));
    path->source.segment_count = previous.segment_count;
}

static void path_set_output_idle(W218xState *s) {
    const W218xImagePath *path = &s->image_path;

    if (!path->is_output_started && !path->has_lost_output)
        w218x_rtdma_set_idle(s, W218X_RTDMA_VP_WR, true);
}

static void path_finish_plane(W218xState *s) {
    W218xImagePath *path = &s->image_path;
    uint32_t last_buffer;

    do {
        last_buffer = path->source.segments[0].buffer;
        path_drop_first_segment(s);
    } while (path->source.segment_count && path->source.segments[0].first_line);
    w218x_rtdma_publish_buffer(s, W218X_RTDMA_VP_RD, last_buffer);

    if (path->is_following_vip && (path->source.segment_count || !path->is_vip_ended)) {
        path_start_plane(s);
        return;
    }
    path->is_active = false;
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, true);
    path_set_output_idle(s);
}

static void path_drop_read_segments(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    while (path->source.segment_count) {
        const W218xRtdmaSegment *segment = &path->source.segments[0];
        if (segment->first_line + segment->lines > path_get_row_line(path))
            return;
        path_drop_first_segment(s);
    }
}

static bool path_read_mcu(W218xState *s, W218xMcu *mcu) {
    W218xImagePath *path = &s->image_path;
    uint32_t chroma_size = W218X_MCU_PIXELS / 2 * mcu->chroma_lines;

    if (path_is_enlarged(path)) {
        W218xZoomInput input = {
            .source = &path->source,
            .control = path->config.zoom,
            .pixels = path_get_zoom_pixels(path),
            .end_line = path_get_ready_end_line(path),
        };
        w218x_scaler_enlarge(s, &input, mcu);
        w218x_rtdma_transfer_advance_block(&path->source);
        return true;
    }
    return w218x_rtdma_transfer_read(s, &path->source, mcu->luma, sizeof(mcu->luma)) == sizeof(mcu->luma) &&
        w218x_rtdma_transfer_read(s, &path->source, mcu->chroma[0], chroma_size) == chroma_size &&
        w218x_rtdma_transfer_read(s, &path->source, mcu->chroma[1], chroma_size) == chroma_size;
}

/* Measured on a W2182: the end of the image in the JPEG block also ends the image of the output channel. */
static void path_finish_mcu(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    path->mcu++;
    if (path->mcu < path_get_image_mcus(path))
        return;
    path->mcu = 0;
    if (!w218x_jpeg_finish_image(s))
        return;
    path->has_finished_image = true;
    if (path->is_output_started)
        path_finish_output(s);
}

static void path_process_mcu(W218xState *s) {
    W218xImagePath *path = &s->image_path;
    bool is_preview = path_get_mode(path) == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW;
    bool is_converted = path_has_yuv422_input(path) &&
        (!is_preview || (path->config.control & W218X_JM_CONTROL_JM_CTL_FMT_CONV));
    W218xMcu mcu = { .chroma_lines = path_has_yuv422_input(path) ? W218X_MCU_PIXELS : W218X_MCU_PIXELS / 2 };

    if (path_read_mcu(s, &mcu)) {
        if (is_converted)
            w218x_scaler_halve_chroma(&mcu, path_is_enlarged(path));
        if (is_preview) {
            path_write_preview(s, &mcu);
        } else {
            w218x_jpeg_encode_mcu(s, path->mcu, &mcu);
        }
        path_finish_mcu(s);
    }

    if (path->source.is_done) {
        path_finish_plane(s);
    } else {
        path_drop_read_segments(s);
    }
}

/*
 * The timer ends the rest of the block row or of the image, whichever comes first. A finished image that a register
 * access has found needs it at once.
 */
static void path_schedule(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    if (path->has_finished_image) {
        timer_mod(&path->timer, path->mcu_end_ns);
        return;
    }
    if (!path->is_processing)
        return;

    uint32_t blocks_per_line = DIV_ROUND_UP(path->source.config.width, path->source.config.block_width);
    uint32_t row_left = blocks_per_line - path->source.block_x;
    uint32_t image_mcus = MAX(path_get_image_mcus(path), path->mcu + 1);
    uint32_t image_left = image_mcus - path->mcu;
    timer_mod(&path->timer, path->mcu_end_ns + (MIN(row_left, image_left) - 1) * path_get_mcu_ns(s));
}

static void path_run(W218xState *s, int64_t start_ns) {
    W218xImagePath *path = &s->image_path;

    if (path->is_processing || !path->is_active || !path_is_row_ready(path))
        return;
    w218x_jpeg_latch_tables(s);
    qatomic_set(&path->mcu_end_ns, start_ns + path_get_mcu_ns(s));
    qatomic_store_release(&path->is_processing, true);
    path_schedule(s);
}

bool w218x_image_path_is_due(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    return s->power.mode != W218X_POWER_SUSPEND && qatomic_load_acquire(&path->is_processing) &&
        qatomic_load_acquire(&path->mcu_end_ns) <= qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

void w218x_image_path_sync(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    if (!w218x_image_path_is_due(s))
        return;

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    while (path->is_processing && path->mcu_end_ns <= now) {
        path_process_mcu(s);
        qatomic_store_release(&path->is_processing, path->is_active && path_is_row_ready(path));
        qatomic_store_release(&path->mcu_end_ns, path->mcu_end_ns + path_get_mcu_ns(s));
        w218x_jpeg_latch_tables(s);
    }
    path_schedule(s);
}

/* Only the timer releases the commands: a register access in the middle of another operation must not run them. */
static void path_handle_timer(void *opaque) {
    W218xState *s = opaque;
    W218xImagePath *path = &s->image_path;

    w218x_image_path_sync(s);
    if (!path->has_finished_image)
        return;
    path->has_finished_image = false;
    path_schedule(s);
    uint32_t conditions = W218X_WAIT_UNTIL_WAIT_RTDMA_VP_WRITE_IDLE | W218X_WAIT_UNTIL_UNK5;
    if (!path->is_processing)
        conditions |= W218X_WAIT_UNTIL_WAIT_RTDMA_IDLE;
    w218x_command_fifo_release(s, conditions);
}

static void path_add_lines(W218xImagePath *path, uint32_t buffer, uint32_t lines) {
    uint32_t plane_lines = path->next_config.source.lines;
    W218xRtdmaTransfer *source = &path->source;

    source->segments[source->segment_count++] = (W218xRtdmaSegment) {
        .buffer = buffer,
        .first_line = path->filled_lines,
        .lines = MIN(lines, plane_lines - path->filled_lines),
    };
    path->filled_lines += lines;
    if (path->filled_lines >= plane_lines)
        path->filled_lines = 0;
}

static void path_activate(W218xState *s, bool is_following_vip) {
    W218xImagePath *path = &s->image_path;

    path->is_active = true;
    qatomic_set(&path->is_processing, false);
    path->is_following_vip = is_following_vip;
    path->is_vip_ended = false;
    path->has_finished_image = false;
    path->source.segment_count = 0;
    path->filled_lines = 0;
    path->next_config = path_read_config(s);
    path_start_plane(s);

    path->is_first_output = true;
    path->is_output_started = false;
    path->has_lost_output = false;
    path->output_buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VP_WR);
    s->rtdma_has_filled[W218X_RTDMA_VP_WR] = false;
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_WR, false);
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, false);
    if (path_is_stuck(path)) {
        DEBUG_LOG(&s->dbg, "image path waits: JM_CONTROL %08X, JM_IMAGE_CNTRL %08X, source %08X\n",
            path->config.control, path->config.image_size, path->config.source.control);
    }
}

/* Measured on a W2182: with a route that does not match the zoom the channels end without an image. */
void w218x_image_path_start(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    path_activate(s, false);
    if (!path_is_routed(path)) {
        DEBUG_LOG(&s->dbg, "DZ_CHANNEL_SELECT %02X does not match DZ_CNTL %08X\n", path->config.zoom_route,
            path->config.zoom);
        path->is_active = false;
        w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, true);
        w218x_rtdma_set_idle(s, W218X_RTDMA_VP_WR, true);
        return;
    }
    path_add_lines(path, 0, path->config.source.lines);
    path_run(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void w218x_image_path_handle_vip_start(W218xState *s) {
    w218x_image_path_sync(s);
    if (s->mm[W218X_RTDMA_VP_RD_BUF / 4] & W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP) {
        path_activate(s, true);
    } else {
        s->image_path.is_following_vip = false;
    }
}

static bool path_is_at_plane_start(const W218xImagePath *path) {
    const W218xRtdmaTransfer *source = &path->source;

    return !source->segment_count && !source->block_x && !source->block_y;
}

/*
 * Measured on a W2182: a size or zoom written in the middle of a camera frame takes effect with the next frame,
 * together with the capture window.
 */
void w218x_image_path_handle_vip_frame(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    if (!path->is_active || !path->is_following_vip)
        return;
    w218x_image_path_sync(s);
    path->next_config = path_read_config(s);
    if (path->filled_lines >= path->next_config.source.lines)
        path->filled_lines = 0;
    if (path_is_at_plane_start(path))
        path_start_plane(s);
}

/* The camera sends no more frames; the image in progress still completes. */
void w218x_image_path_handle_vip_end(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    if (!path->is_active || !path->is_following_vip)
        return;
    w218x_image_path_sync(s);
    path->is_vip_ended = true;
    if (!path->is_active || !path_is_at_plane_start(path))
        return;
    path->is_active = false;
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, true);
    path_set_output_idle(s);
}

static bool path_has_fifo_input(const W218xImagePath *path) {
    return (path->next_config.source.control & W218X_RTDMA_VP_RD_BUF_FIFO_MODE) != 0;
}

/* Measured on a W2182: in the FIFO mode every filled buffer gives UNK16 line pairs, otherwise the whole plane. */
static uint32_t path_get_lines_per_buffer(const W218xImagePath *path) {
    uint32_t line_pairs = (path->next_config.source.control & W218X_RTDMA_VP_RD_BUF_UNK16) >>
        W218X_RTDMA_VP_RD_BUF_UNK16_SHIFT;

    if (!path_has_fifo_input(path) || !line_pairs)
        return path->next_config.source.lines;
    return line_pairs * LINES_PER_PAIR;
}

bool w218x_image_path_has_unread_lines(W218xState *s, uint32_t buffer, uint32_t lines) {
    W218xImagePath *path = &s->image_path;

    w218x_image_path_sync(s);
    if (!path->is_processing || !path->is_following_vip || !path_has_fifo_input(path))
        return false;
    for (uint32_t i = 0; i < path->source.segment_count; i++) {
        const W218xRtdmaSegment *segment = &path->source.segments[i];
        if (segment->buffer == buffer)
            return i > 0 || path_get_row_line(path) < segment->first_line + lines;
    }
    return false;
}

void w218x_image_path_handle_vip_buffer(W218xState *s, uint32_t buffer) {
    W218xImagePath *path = &s->image_path;

    if (!path->is_active || !path->is_following_vip || !path_is_routed(path))
        return;
    w218x_image_path_sync(s);
    if (path->source.segment_count == W218X_RTDMA_SEGMENTS) {
        s->mm[W218X_RTDMA_VP_RD_STA_ACK / 4] |= W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW;
        return;
    }
    path_add_lines(path, buffer, path_get_lines_per_buffer(path));
    path_run(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* Measured on a W2182: after JM_SOFT_RESET in the middle of an image only SOFT_RESET_JPEG makes the path work again. */
void w218x_image_path_reset_codec(W218xState *s) {
    W218xImagePath *path = &s->image_path;

    if (path->is_processing) {
        path->is_broken = true;
        qatomic_set(&path->is_processing, false);
    }
    path->mcu = 0;
    w218x_jpeg_reset_stream(s);
    w218x_idct_reset(s);
}

void w218x_image_path_reset(W218xState *s) {
    s->image_path.is_active = false;
    qatomic_set(&s->image_path.is_processing, false);
    s->image_path.is_broken = false;
    s->image_path.has_held_image = false;
    s->image_path.mcu = 0;
    w218x_jpeg_reset(s);
    w218x_idct_reset(s);
    w218x_rtdma_reset(s, W218X_RTDMA_VP_WR);
    w218x_rtdma_reset(s, W218X_RTDMA_VP_RD);
    w218x_rtdma_release_all(s, W218X_RTDMA_VIP);
    w218x_rtdma_reset_counters(s);
}

void w218x_image_path_init(W218xState *s) {
    timer_init_ns(&s->image_path.timer, QEMU_CLOCK_VIRTUAL, path_handle_timer, s);
}
