/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define LINES_PER_EVENT 16
#define BYTES_PER_PIXEL 2
#define PIXEL_PAIR_BYTES 4
/* Channel 0 takes 16 bytes for Y, 8 for U and 8 for V from the stream in turn, whatever the block size is. */
#define PLANE_UNIT_PIXELS 16
#define PLANE_UNIT_BYTES (PLANE_UNIT_PIXELS * BYTES_PER_PIXEL)
#define STREAM_BLOCK_PIXELS_MAX 16

static bool vip_is_routed_to_memory(W218xState *s) {
    uint32_t field = s->mm[W218X_VIP_FIELD_CNTL / 4];

    return !(field & W218X_VIP_FIELD_CNTL_TO_JPEG) || (field & W218X_VIP_FIELD_CNTL_FIELD_CNTL);
}

static bool vip_sees_frames(W218xState *s) {
    uint32_t port = s->mm[W218X_VIP_PORT_CONF / 4];

    return (port & W218X_VIP_PORT_CONF_INPUT_EN) && !(port & W218X_VIP_PORT_CONF_FORMAT) && vip_is_routed_to_memory(s);
}

/* The period of a decimation code: the last line or pixel of every period is dropped, 0 keeps all. */
static uint32_t vip_get_decimation_period(uint32_t code) {
    static const uint8_t periods[] = { 0, 3, 5, 2, 7, 9, 0, 0 };

    return periods[code];
}

static bool vip_has_separate_decimation(W218xState *s) {
    return (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION) != 0;
}

static uint32_t vip_get_line_period(W218xState *s) {
    uint32_t conf = s->mm[W218X_VIP_CAPTURE_CONF / 4];

    if (vip_has_separate_decimation(s)) {
        return vip_get_decimation_period(
            (conf & W218X_VIP_CAPTURE_CONF_V_DECIMATION) >> W218X_VIP_CAPTURE_CONF_V_DECIMATION_SHIFT);
    }
    return vip_get_decimation_period(
        (conf & W218X_VIP_CAPTURE_CONF_DECIMATION) >> W218X_VIP_CAPTURE_CONF_DECIMATION_SHIFT);
}

static uint32_t vip_get_pixel_period(W218xState *s) {
    uint32_t conf = s->mm[W218X_VIP_CAPTURE_CONF / 4];

    if (vip_has_separate_decimation(s)) {
        return vip_get_decimation_period(
            (conf & W218X_VIP_CAPTURE_CONF_H_DECIMATION) >> W218X_VIP_CAPTURE_CONF_H_DECIMATION_SHIFT);
    }
    return vip_get_line_period(s);
}

static bool vip_is_dropped(uint32_t index, uint32_t period) {
    return period && index % period == period - 1;
}

static uint32_t vip_get_plane_lines(W218xState *s) {
    return w218x_rtdma_get_planes(s, W218X_RTDMA_VIP, s->vip.buffer).lines;
}

static void vip_schedule_lines(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t kept_lines_max = vip_get_plane_lines(s) - vip->buffer_line;
    uint32_t event_lines_max = MIN(LINES_PER_EVENT, vip->lines - vip->line);
    uint32_t end_line;

    vip->line_period = vip_get_line_period(s);
    vip->event_lines = 0;
    vip->event_kept_lines = 0;
    while (vip->event_lines < event_lines_max && vip->event_kept_lines < kept_lines_max) {
        if (!vip_is_dropped(vip->line + vip->event_lines, vip->line_period))
            vip->event_kept_lines++;
        vip->event_lines++;
    }
    end_line = vip->signals.first_active_line + vip->first_line + vip->line + vip->event_lines;
    timer_mod(&vip->line_timer, vip->frame_start_ns +
        muldiv64((uint64_t) end_line * vip->signals.line_pclks, NANOSECONDS_PER_SECOND, vip->signals.pclk_hz));
}

/* That a pair of the remaining pixels takes the chroma of its first pixel is an assumption. */
static uint32_t vip_drop_pixels(uint8_t *line, uint32_t bytes, uint32_t period) {
    uint32_t kept = 0;

    for (uint32_t pixel = 0; pixel < bytes / BYTES_PER_PIXEL; pixel++) {
        if (vip_is_dropped(pixel, period))
            continue;
        const uint8_t *source = &line[pixel / 2 * PIXEL_PAIR_BYTES];
        uint8_t *pair = &line[kept / 2 * PIXEL_PAIR_BYTES];
        uint8_t luma = source[pixel % 2 * BYTES_PER_PIXEL + 1];
        if (kept % 2 == 0) {
            pair[0] = source[0];
            pair[2] = source[2];
        }
        pair[kept % 2 * BYTES_PER_PIXEL + 1] = luma;
        kept++;
    }
    return ROUND_UP(kept, 2) * BYTES_PER_PIXEL;
}

static uint32_t vip_decimate_line(W218xState *s, uint8_t *line, uint32_t bytes) {
    bool is_halved = vip_has_separate_decimation(s) &&
        (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_H_HALVE);
    uint32_t period = vip_get_pixel_period(s);

    if (is_halved)
        bytes = vip_drop_pixels(line, bytes, 2);
    if (period)
        bytes = vip_drop_pixels(line, bytes, period);
    return bytes;
}

/* Turns the camera bytes Cb Y0 Cr Y1 into blocks of Y, Cb and Cr. */
static void vip_convert_line(const uint8_t *in, uint8_t *out, uint32_t bytes, uint32_t block_pixels) {
    uint32_t block_bytes = block_pixels * BYTES_PER_PIXEL;

    for (uint32_t block = 0; block + block_bytes <= bytes; block += block_bytes) {
        uint8_t *y = &out[block];
        uint8_t *cb = &y[block_pixels];
        uint8_t *cr = &cb[block_pixels / 2];
        for (uint32_t pair = 0; pair < block_pixels / 2; pair++) {
            const uint8_t *pixels = &in[block + pair * PIXEL_PAIR_BYTES];
            cb[pair] = pixels[0];
            y[pair * 2] = pixels[1];
            cr[pair] = pixels[2];
            y[pair * 2 + 1] = pixels[3];
        }
    }
}

static void vip_write_packed_line(
    W218xState *s,
    const W218xRtdmaPlanes *planes,
    const uint8_t *stream,
    uint32_t bytes
) {
    uint32_t size = MIN(bytes, planes->width * BYTES_PER_PIXEL);
    uint8_t *memory = w218x_get_memory(s, planes->y + s->vip.buffer_line * planes->pitch, size);

    if (memory) {
        memcpy(memory, stream, size);
        w218x_memory_written(s, memory, size);
    }
}

static void vip_write_planar_line(
    W218xState *s,
    const W218xRtdmaPlanes *planes,
    const uint8_t *stream,
    uint32_t bytes
) {
    uint32_t units = MIN(bytes / PLANE_UNIT_BYTES, planes->width / PLANE_UNIT_PIXELS);
    uint32_t chroma_bytes = PLANE_UNIT_PIXELS / 2;
    uint32_t chroma_offset = s->vip.buffer_line * planes->pitch / 2;
    uint8_t *y = w218x_get_memory(s, planes->y + s->vip.buffer_line * planes->pitch, units * PLANE_UNIT_PIXELS);
    uint8_t *u = w218x_get_memory(s, planes->u + chroma_offset, units * chroma_bytes);
    uint8_t *v = w218x_get_memory(s, planes->v + chroma_offset, units * chroma_bytes);

    if (!y || !u || !v)
        return;

    for (uint32_t i = 0; i < units; i++) {
        const uint8_t *unit = &stream[i * PLANE_UNIT_BYTES];
        memcpy(&y[i * PLANE_UNIT_PIXELS], unit, PLANE_UNIT_PIXELS);
        memcpy(&u[i * chroma_bytes], &unit[PLANE_UNIT_PIXELS], chroma_bytes);
        memcpy(&v[i * chroma_bytes], &unit[PLANE_UNIT_PIXELS + chroma_bytes], chroma_bytes);
    }
    w218x_memory_written(s, y, units * PLANE_UNIT_PIXELS);
    w218x_memory_written(s, u, units * chroma_bytes);
    w218x_memory_written(s, v, units * chroma_bytes);
}

static void vip_capture_line(W218xState *s, uint8_t *line, uint8_t *stream) {
    W218xVip *vip = &s->vip;
    uint32_t plane_layout = s->mm[W218X_RTDMA_VIP_BUF / 4] & W218X_RTDMA_VIP_BUF_NUM_OF_PLANES;
    W218xRtdmaPlanes planes = w218x_rtdma_get_planes(s, W218X_RTDMA_VIP, vip->buffer);
    size_t source_line = (size_t) (vip->first_line + vip->line) * vip->signals.active_width * BYTES_PER_PIXEL;
    uint32_t bytes;

    memcpy(line, &vip->data[source_line + vip->first_byte], vip->line_bytes);
    bytes = vip_decimate_line(s, line, vip->line_bytes);
    /* Measured on a W2182: BUF_MODE 0 keeps the byte order of the camera. */
    if (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_BUF_MODE) {
        bool has_large_blocks = (s->mm[W218X_VIP_FIFO_CNTL / 4] & W218X_VIP_FIFO_CNTL_BLOCK_SIZE) != 0;
        uint32_t block_pixels = has_large_blocks ? STREAM_BLOCK_PIXELS_MAX : STREAM_BLOCK_PIXELS_MAX / 2;

        vip_convert_line(line, stream, bytes, block_pixels);
    } else {
        memcpy(stream, line, bytes);
    }
    if (plane_layout == W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PLANAR) {
        vip_write_planar_line(s, &planes, stream, bytes);
    } else {
        vip_write_packed_line(s, &planes, stream, bytes);
    }
}

static void vip_finish_buffer(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t buffer = vip->buffer;

    vip->buffer_line = 0;
    w218x_rtdma_count_frame(s, W218X_RTDMA_VIP);
    if (!vip->has_buffer)
        return;
    vip->buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VIP, buffer);
    w218x_rtdma_publish_buffer(s, W218X_RTDMA_VIP, buffer);
    w218x_image_path_handle_vip_buffer(s, buffer);
}

static void vip_finish_frame(W218xState *s) {
    bool is_one_frame = (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_ONE_FRAME) != 0;

    if (!s->vip.is_started || is_one_frame) {
        s->vip.is_started = false;
        w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
        w218x_image_path_handle_vip_end(s);
    }
    /* The released commands can start the next capture. */
    w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE);
}

static void vip_capture_lines(W218xState *s) {
    W218xVip *vip = &s->vip;
    g_autofree uint8_t *line = g_malloc0(vip->line_bytes + PIXEL_PAIR_BYTES);
    g_autofree uint8_t *stream = g_malloc0(vip->line_bytes + PIXEL_PAIR_BYTES);

    for (uint32_t i = 0; i < vip->event_lines; i++, vip->line++) {
        if (vip_is_dropped(vip->line, vip->line_period))
            continue;
        if (vip->has_buffer)
            vip_capture_line(s, line, stream);
        vip->buffer_line++;
    }
}

/* Measured on a W2182: the capture loses the lines that would replace lines the image path has not read yet. */
static void vip_handle_lines(void *opaque) {
    W218xState *s = opaque;
    W218xVip *vip = &s->vip;

    bool is_buffer_start = vip->buffer_line == 0;
    if (is_buffer_start)
        vip->has_buffer = w218x_rtdma_find_capture_buffer(s, &vip->buffer);

    bool can_overwrite_lines = is_buffer_start && vip->has_buffer;
    if (can_overwrite_lines && w218x_image_path_has_unread_lines(s, vip->buffer, vip->event_kept_lines)) {
        vip->line += vip->event_lines;
    } else {
        vip_capture_lines(s);
    }

    bool is_frame_done = vip->line == vip->lines;
    if ((is_frame_done && vip->buffer_line) || vip->buffer_line >= vip_get_plane_lines(s))
        vip_finish_buffer(s);
    if (is_frame_done) {
        vip_finish_frame(s);
    } else {
        vip_schedule_lines(s);
    }
}

static void vip_latch_window(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t vertical = s->mm[W218X_VIP_V_WINDOW / 4];
    uint32_t horizontal = s->mm[W218X_VIP_H_WINDOW / 4];
    uint32_t last_line = (vertical & W218X_VIP_V_WINDOW_END) >> W218X_VIP_V_WINDOW_END_SHIFT;
    uint32_t end_line = MIN(last_line + 1, vip->signals.active_lines);
    uint32_t source_bytes = vip->signals.active_width * BYTES_PER_PIXEL;
    uint32_t width = (horizontal & W218X_VIP_H_WINDOW_WIDTH) >> W218X_VIP_H_WINDOW_WIDTH_SHIFT;

    vip->first_line = vertical & W218X_VIP_V_WINDOW_START;
    vip->lines = end_line > vip->first_line ? end_line - vip->first_line : 0;
    vip->first_byte = MIN(horizontal & W218X_VIP_H_WINDOW_OFFSET, source_bytes);
    vip->line_bytes = MIN(width, source_bytes - vip->first_byte);
}

static void vip_start_frame(W218xState *s) {
    W218xVip *vip = &s->vip;

    vip_latch_window(s);
    w218x_image_path_handle_vip_frame(s);
    vip->line = 0;
    vip->buffer_line = 0;
    if (vip->lines)
        vip_schedule_lines(s);
}

static void vip_handle_frame(void *opaque, const CameraFrame *frame) {
    W218xState *s = opaque;
    W218xVip *vip = &s->vip;

    timer_del(&vip->line_timer);
    vip->has_source = true;
    vip->signals = frame->signals;
    vip->data = frame->data;
    vip->frame_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (vip->is_stopping) {
        vip->is_stopping = false;
        w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
    }
    if (vip->is_started && vip_sees_frames(s))
        vip_start_frame(s);
}

static void vip_handle_source_stop(void *opaque) {
    W218xState *s = opaque;

    s->vip.has_source = false;
    timer_del(&s->vip.line_timer);
}

static const CameraReceiverOps VIP_CAMERA_OPS = {
    .frame = vip_handle_frame,
    .stop = vip_handle_source_stop,
};

static void vip_start(W218xState *s) {
    W218xVip *vip = &s->vip;

    vip->is_started = true;
    vip->is_stopping = false;
    vip->buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VIP);
    vip->buffer_line = 0;
    timer_del(&vip->line_timer);
    w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, false);
    w218x_image_path_handle_vip_start(s);
    if (s->mm[W218X_RTDMA_VIP_BUF / 4] & W218X_RTDMA_VIP_BUF_BUF_FORMAT)
        DEBUG_UNIMP(&s->dbg, "VIP capture to buffer format %08X\n", s->mm[W218X_RTDMA_VIP_BUF / 4]);
}

/*
 * Measured on a W2182: a frame in progress completes after the stop. Between two frames of a running camera the channel
 * becomes idle some time after the stop.
 */
static void vip_stop(W218xState *s) {
    s->vip.is_started = false;
    if (timer_pending(&s->vip.line_timer))
        return;
    w218x_image_path_handle_vip_end(s);
    if (s->vip.has_source) {
        s->vip.is_stopping = true;
    } else {
        w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
    }
}

void w218x_vip_write_capture_control(W218xState *s, uint32_t value) {
    bool is_started = (value & W218X_VIP_CAPTURE_CNTL_START) != 0;

    if (is_started == s->vip.is_started)
        return;
    if (is_started) {
        vip_start(s);
    } else {
        vip_stop(s);
    }
}

void w218x_vip_reset(W218xState *s) {
    s->vip.is_started = false;
    s->vip.is_stopping = false;
    timer_del(&s->vip.line_timer);
    w218x_rtdma_reset(s, W218X_RTDMA_VIP);
}

static void vip_handle_pin(void *_opaque, int _n, int _level) {
}

void w218x_vip_init(W218xState *s) {
    static const char *const lines[CAMERA_SIGNALS] = {
        "VIP0CLK", "VIP0HREF", "VIP0VSYNC", "VIP0DATA0", "VIP0DATA1", "VIP0DATA2", "VIP0DATA3", "VIP0DATA4",
        "VIP0DATA5", "VIP0DATA6", "VIP0DATA7",
    };
    DeviceState *dev = DEVICE(s);
    const char *roles[CAMERA_PINS] = { NULL };

    for (int i = 0; i < CAMERA_SIGNALS; i++) {
        qdev_init_gpio_in_named(dev, vip_handle_pin, lines[i], 1);
        roles[CAMERA_PIN_RECEIVER + i] = lines[i];
    }
    s->vip.camera = camera_bus_init(dev, "CAMERA", &VIP_CAMERA_OPS, s);
    pin_group_add_bus(dev, "CAMERA", &camera_pin_protocol, roles, BUS(s->vip.camera));
    timer_init_ns(&s->vip.line_timer, QEMU_CLOCK_VIRTUAL, vip_handle_lines, s);
}
