/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define LINES_PER_EVENT 8
#define BYTES_PER_PIXEL 2
#define PIXEL_PAIR_BYTES 4
#define DWORD_BYTES 4
/* Channel 0 takes 16 bytes for Y, 8 for U and 8 for V from the stream in turn, whatever the block size is. */
#define PLANE_UNIT_PIXELS 16
#define STREAM_BLOCK_PIXELS_MAX 16
#define FIFO_DWORDS 16
#define WATERMARK_OVERFLOW 11
#define DECIMATION_CODE_HALF 3

static bool vip_is_routed_to_memory(W218xState *s) {
    uint32_t field = s->mm[W218X_VIP_FIELD_CNTL / 4];

    return !(field & W218X_VIP_FIELD_CNTL_TO_JPEG) || (field & W218X_VIP_FIELD_CNTL_FIELD_CNTL);
}

static bool vip_has_input(W218xState *s) {
    return (s->mm[W218X_VIP_PORT_CONF / 4] & W218X_VIP_PORT_CONF_INPUT_EN) != 0;
}

/* Measured on a W2182: H_HALVE brings frames only with both bits or without them. */
static bool vip_has_valid_halving(uint32_t conf) {
    uint32_t halve = conf & W218X_VIP_CAPTURE_CONF_H_HALVE;

    return !(conf & W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION) || !halve || halve == W218X_VIP_CAPTURE_CONF_H_HALVE;
}

/* A progressive sensor on the first port with the separate sync lines has frames only for this configuration. */
static bool vip_sees_frames(W218xState *s) {
    uint32_t port = s->mm[W218X_VIP_PORT_CONF / 4];
    uint32_t conf = s->mm[W218X_VIP_CAPTURE_CONF / 4];
    uint32_t port_without_frames =
        W218X_VIP_PORT_CONF_FORMAT | W218X_VIP_PORT_CONF_PORT_SELECT | W218X_VIP_PORT_CONF_UNK13;

    return vip_has_input(s) && !(port & port_without_frames) && !(conf & W218X_VIP_CAPTURE_CONF_START_FIELD) &&
        vip_has_valid_halving(conf) && vip_is_routed_to_memory(s);
}

static bool vip_is_one_frame(W218xState *s) {
    return (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_ONE_FRAME) != 0;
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
    uint32_t code = vip_has_separate_decimation(s) ?
        (conf & W218X_VIP_CAPTURE_CONF_H_DECIMATION) >> W218X_VIP_CAPTURE_CONF_H_DECIMATION_SHIFT :
        (conf & W218X_VIP_CAPTURE_CONF_DECIMATION) >> W218X_VIP_CAPTURE_CONF_DECIMATION_SHIFT;

    return code == DECIMATION_CODE_HALF ? 0 : vip_get_decimation_period(code);
}

static bool vip_is_line_halved(W218xState *s) {
    uint32_t conf = s->mm[W218X_VIP_CAPTURE_CONF / 4];

    if (vip_has_separate_decimation(s))
        return (conf & W218X_VIP_CAPTURE_CONF_H_HALVE) != 0;
    return (conf & W218X_VIP_CAPTURE_CONF_DECIMATION) == W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_1_OF_2;
}

static bool vip_is_dropped(uint32_t index, uint32_t period) {
    return period && index % period == period - 1;
}

static uint32_t vip_count_kept(uint32_t count, uint32_t period) {
    return period ? count - count / period : count;
}

static bool vip_is_packed(uint32_t control) {
    return (control & W218X_RTDMA_VIP_BUF_NUM_OF_PLANES) == W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PACKED;
}

static uint32_t vip_get_buffer_bytes(const W218xRtdmaConfig *config) {
    uint32_t pixels = config->width * config->lines;

    if (!vip_is_packed(config->control) && (config->control & W218X_RTDMA_VIP_BUF_BUF_FORMAT_YUV420))
        return pixels * 3 / 2;
    return pixels * BYTES_PER_PIXEL;
}

static uint32_t vip_get_missing_bytes(W218xState *s) {
    W218xVip *vip = &s->vip;

    if (!vip->is_buffer_open) {
        W218xRtdmaConfig config = w218x_rtdma_read_config(s, W218X_RTDMA_VIP);
        return vip_get_buffer_bytes(&config);
    }
    uint32_t size = vip_get_buffer_bytes(&vip->transfer.config);
    return size > vip->written_bytes ? size - vip->written_bytes : 0;
}

static uint32_t vip_get_kept_line_bytes(W218xState *s) {
    uint32_t pixels = s->vip.line_bytes / BYTES_PER_PIXEL;

    if (vip_is_line_halved(s))
        pixels /= 2;
    return ROUND_UP(vip_count_kept(pixels, vip_get_pixel_period(s)), 2) * BYTES_PER_PIXEL;
}

/* An event has at least one line and ends with the line that fills the buffer. */
static void vip_schedule_lines(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t missing_bytes = vip_get_missing_bytes(s);
    uint32_t kept_line_bytes = vip_get_kept_line_bytes(s);
    uint32_t event_lines_max = MIN(LINES_PER_EVENT, vip->lines - vip->line);
    uint32_t line_period = vip_get_line_period(s);

    vip->event_lines = 0;
    vip->event_bytes = 0;
    do {
        if (!vip_is_dropped(vip->line + vip->event_lines, line_period))
            vip->event_bytes += kept_line_bytes;
        vip->event_lines++;
    } while (vip->event_lines < event_lines_max && vip->event_bytes < missing_bytes);

    uint32_t end_line = vip->signals.first_active_line + vip->first_line + vip->line + vip->event_lines;
    timer_mod(&vip->line_timer, vip->frame_start_ns +
        muldiv64((uint64_t) end_line * vip->signals.line_pclks, NANOSECONDS_PER_SECOND, vip->signals.pclk_hz));
}

/* Measured on a W2182: SWAP_BYTES comes before SWAP_CHROMA. */
static void vip_order_bytes(W218xState *s, uint8_t *line, uint32_t bytes) {
    uint32_t port = s->mm[W218X_VIP_PORT_CONF / 4];

    for (uint32_t i = 0; i < bytes; i += PIXEL_PAIR_BYTES) {
        uint8_t *pair = &line[i];
        if (port & W218X_VIP_PORT_CONF_SWAP_BYTES) {
            uint32_t value = ldl_le_p(pair);
            stl_le_p(pair, ((value & 0x00FF00FF) << 8) | ((value >> 8) & 0x00FF00FF));
        }
        if (port & W218X_VIP_PORT_CONF_SWAP_CHROMA) {
            uint8_t first_chroma = pair[0];
            pair[0] = pair[2];
            pair[2] = first_chroma;
        }
    }
}

static uint8_t vip_average(uint8_t first, uint8_t second) {
    return (first + second) / 2;
}

/* Measured on a W2182: two pixels become one with their average, two pairs share the average of their chroma. */
static uint32_t vip_halve_line(uint8_t *line, uint32_t bytes) {
    uint32_t halved_bytes = QEMU_ALIGN_DOWN(bytes, 2 * PIXEL_PAIR_BYTES) / 2;

    for (uint32_t i = 0; i < halved_bytes; i += PIXEL_PAIR_BYTES) {
        const uint8_t *first = &line[i * 2];
        const uint8_t *second = &first[PIXEL_PAIR_BYTES];
        uint8_t pair[PIXEL_PAIR_BYTES] = {
            vip_average(first[0], second[0]),
            vip_average(first[1], first[3]),
            vip_average(first[2], second[2]),
            vip_average(second[1], second[3]),
        };
        memcpy(&line[i], pair, sizeof(pair));
    }
    return halved_bytes;
}

/* Measured on a W2182: a pair of the remaining pixels takes the average of their chroma. */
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
        } else {
            pair[0] = vip_average(pair[0], source[0]);
            pair[2] = vip_average(pair[2], source[2]);
        }
        pair[kept % 2 * BYTES_PER_PIXEL + 1] = luma;
        kept++;
    }
    return ROUND_UP(kept, 2) * BYTES_PER_PIXEL;
}

static uint32_t vip_decimate_line(W218xState *s, uint8_t *line, uint32_t bytes) {
    uint32_t period = vip_get_pixel_period(s);

    if (vip_is_line_halved(s))
        bytes = vip_halve_line(line, bytes);
    if (period)
        bytes = vip_drop_pixels(line, bytes, period);
    return bytes;
}

/*
 * Turns the camera bytes Cb Y0 Cr Y1 into blocks of luma and chroma; the last block of a line may be shorter.
 * BUF_MODE 1 keeps Cb and Cr in pairs, 2 and 3 put all Cb of a block before its Cr.
 */
static uint32_t vip_convert_line(W218xState *s, const uint8_t *in, uint8_t *out, uint32_t bytes, bool has_chroma) {
    uint32_t mode = s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_BUF_MODE;
    bool is_chroma_paired = mode == (1U << W218X_VIP_CAPTURE_CONF_BUF_MODE_SHIFT);
    bool has_large_blocks = (s->mm[W218X_VIP_FIFO_CNTL / 4] & W218X_VIP_FIFO_CNTL_BLOCK_SIZE) != 0;
    uint32_t block_pixels_max = has_large_blocks ? STREAM_BLOCK_PIXELS_MAX : STREAM_BLOCK_PIXELS_MAX / 2;
    uint32_t pixels = bytes / BYTES_PER_PIXEL;
    uint32_t size = 0;

    for (uint32_t first = 0; first < pixels; first += block_pixels_max) {
        uint32_t block_pixels = MIN(block_pixels_max, pixels - first);
        uint32_t cr_offset = is_chroma_paired ? 1 : block_pixels / 2;
        uint32_t chroma_step = is_chroma_paired ? 2 : 1;
        uint8_t *luma = &out[size];
        uint8_t *chroma = &luma[block_pixels];
        for (uint32_t pair = 0; pair < block_pixels / 2; pair++) {
            const uint8_t *source = &in[first * BYTES_PER_PIXEL + pair * PIXEL_PAIR_BYTES];
            luma[pair * 2] = source[1];
            luma[pair * 2 + 1] = source[3];
            if (has_chroma) {
                chroma[pair * chroma_step] = source[0];
                chroma[pair * chroma_step + cr_offset] = source[2];
            }
        }
        size += has_chroma ? block_pixels * BYTES_PER_PIXEL : block_pixels;
    }
    return size;
}

/* Measured on a W2182: whole lines come first, with V_DECIMATION the shortened ones do. */
static bool vip_is_line_shortened(W218xState *s) {
    uint32_t line_period = vip_get_line_period(s);
    uint32_t kept_line = vip_count_kept(s->vip.line, line_period);

    if (!(s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_SHORTEN_ODD_LINES))
        return false;
    return kept_line % 2 == (line_period ? 0 : 1);
}

/* Measured on a W2182: BUF_MODE 3 replaces a shortened line by the last luma bytes of the line before. */
static uint32_t vip_order_planes(W218xState *s, const uint8_t *line, uint8_t *stream, uint32_t bytes) {
    W218xVip *vip = &s->vip;
    uint32_t mode = s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_BUF_MODE;
    bool is_shortened = vip_is_line_shortened(s);

    if (is_shortened && mode == W218X_VIP_CAPTURE_CONF_BUF_MODE) {
        memcpy(stream, vip->last_luma, sizeof(vip->last_luma));
        return sizeof(vip->last_luma);
    }
    if (bytes >= 2 * PIXEL_PAIR_BYTES) {
        const uint8_t *end = &line[bytes - 2 * PIXEL_PAIR_BYTES];
        for (size_t i = 0; i < sizeof(vip->last_luma); i++)
            vip->last_luma[i] = end[i * BYTES_PER_PIXEL + 1];
    }
    return vip_convert_line(s, line, stream, bytes, !is_shortened);
}

/*
 * Measured on a W2182: the FIFO overflows with a WATERMARK of 11 and more. From 12 on every 32 dwords of a line lose
 * the first 16, and 16 - WATERMARK stale dwords follow the rest. That they are the last ones is an assumption.
 */
static uint32_t vip_overflow_fifo(W218xState *s, uint8_t *stream, uint32_t bytes) {
    uint32_t watermark = s->mm[W218X_VIP_FIFO_CNTL / 4] & W218X_VIP_FIFO_CNTL_WATERMARK;
    uint32_t dwords = bytes / DWORD_BYTES;
    uint32_t kept = 0;

    if (watermark < WATERMARK_OVERFLOW || dwords < FIFO_DWORDS)
        return bytes;
    s->mm[W218X_VIP_FIFO_STATUS / 4] |= W218X_VIP_FIFO_STATUS_OVERFLOW;
    if (watermark == WATERMARK_OVERFLOW)
        return bytes;

    for (uint32_t first = 0; first < dwords; first += 2 * FIFO_DWORDS) {
        uint32_t end = MIN(first + 2 * FIFO_DWORDS, dwords);
        uint32_t source = end - first > FIFO_DWORDS ? first + FIFO_DWORDS : first;
        uint32_t stale = end - first == 2 * FIFO_DWORDS ? FIFO_DWORDS - watermark : 0;
        memmove(&stream[kept * DWORD_BYTES], &stream[source * DWORD_BYTES], (end - source) * DWORD_BYTES);
        kept += end - source;
        memmove(&stream[kept * DWORD_BYTES], &stream[(kept - stale) * DWORD_BYTES], stale * DWORD_BYTES);
        kept += stale;
    }
    return kept * DWORD_BYTES;
}

/*
 * Measured on a W2182: a packed plane with an odd BLOCK_HSIZE loses about one pixel after every block. The chip also
 * writes zeros into the gaps, which are left out here.
 */
static uint32_t vip_lose_odd_blocks(W218xState *s, uint8_t *stream, uint32_t bytes) {
    uint32_t block_pixels =
        (s->mm[W218X_RTDMA_VIP_BLOCK_SIZE / 4] & W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE) + 1;
    uint32_t kept = 0;

    if (block_pixels % 2 == 0 || !vip_is_packed(s->mm[W218X_RTDMA_VIP_BUF / 4]))
        return bytes;
    for (uint32_t pixel = 0; pixel < bytes / BYTES_PER_PIXEL; pixel++) {
        if (vip_is_dropped(pixel, block_pixels + 1))
            continue;
        memmove(&stream[kept * BYTES_PER_PIXEL], &stream[pixel * BYTES_PER_PIXEL], BYTES_PER_PIXEL);
        kept++;
    }
    return kept * BYTES_PER_PIXEL;
}

/* Measured on a W2182: BUF_MODE 0 keeps the byte order of the camera. */
static uint32_t vip_read_line(W218xState *s, uint8_t *line, uint8_t *stream) {
    W218xVip *vip = &s->vip;
    size_t source_line = (size_t) (vip->first_line + vip->line) * vip->signals.active_width * BYTES_PER_PIXEL;

    memcpy(line, &vip->data[source_line + vip->first_byte], vip->line_bytes);
    vip_order_bytes(s, line, vip->line_bytes);
    uint32_t bytes = vip_decimate_line(s, line, vip->line_bytes);
    if (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_BUF_MODE)
        return vip_order_planes(s, line, stream, bytes);
    memcpy(stream, line, bytes);
    return vip_overflow_fifo(s, stream, bytes);
}

/* Measured on a W2182: channel 0 has blocks of one line, and an even BLOCK_HSIZE does not change the frame. */
static void vip_open_buffer(W218xState *s) {
    W218xVip *vip = &s->vip;
    W218xRtdmaConfig config = w218x_rtdma_read_config(s, W218X_RTDMA_VIP);
    bool has_buffer = w218x_rtdma_find_capture_buffer(s, &vip->buffer);

    config.block_width = vip_is_packed(config.control) ? config.width : PLANE_UNIT_PIXELS;
    config.block_lines = 1;
    w218x_rtdma_transfer_start(&vip->transfer, W218X_RTDMA_VIP, &config);
    vip->transfer.segments[0] = (W218xRtdmaSegment) { .buffer = vip->buffer };
    vip->transfer.is_discarded = !has_buffer;
    vip->written_bytes = 0;
    vip->is_buffer_open = true;
}

static void vip_finish_buffer(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t buffer = vip->buffer;

    vip->is_buffer_open = false;
    w218x_rtdma_count_frame(s, W218X_RTDMA_VIP);
    if (vip->transfer.is_discarded)
        return;
    vip->buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VIP, buffer);
    w218x_rtdma_publish_buffer(s, W218X_RTDMA_VIP, buffer);
    w218x_image_path_handle_vip_buffer(s, buffer);
}

/* Measured on a W2182: the lines of the window join into one stream, what does not fit goes to the next buffer. */
static void vip_write_stream(W218xState *s, const uint8_t *data, uint32_t size) {
    W218xVip *vip = &s->vip;
    uint32_t done = 0;

    while (done < size) {
        if (!vip->is_buffer_open)
            vip_open_buffer(s);
        uint32_t written = w218x_rtdma_transfer_write(s, &vip->transfer, &data[done], size - done);
        vip->written_bytes += written;
        done += written;
        if (vip->transfer.is_done)
            vip_finish_buffer(s);
    }
}

static void vip_finish_capture(W218xState *s) {
    s->vip.is_capturing = false;
    w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
    w218x_image_path_handle_vip_end(s);
}

/* Measured on a W2182: in the FIELD_MODE the last frame ends the capture only when the next one starts. */
static void vip_finish_frame(W218xState *s) {
    bool has_fields = (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_FIELD_MODE) != 0;

    s->vip.is_frame_open = false;
    s->vip.has_captured_frame = true;
    if (!s->vip.is_capturing || (vip_is_one_frame(s) && !has_fields))
        vip_finish_capture(s);
    /* The released commands can start the next capture. */
    w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE);
}

static void vip_capture_lines(W218xState *s) {
    W218xVip *vip = &s->vip;
    g_autofree uint8_t *line = g_malloc0(vip->line_bytes);
    g_autofree uint8_t *stream = g_malloc0(vip->line_bytes + sizeof(vip->last_luma));
    uint32_t end_line = vip->line + vip->event_lines;

    for (; vip->line < end_line; vip->line++) {
        if (!vip_is_dropped(vip->line, vip_get_line_period(s)))
            vip_write_stream(s, stream, vip_lose_odd_blocks(s, stream, vip_read_line(s, line, stream)));
    }
}

/* Measured on a W2182: the capture loses the lines that would replace lines the image path has not read yet. */
static bool vip_is_blocked(W218xState *s) {
    W218xVip *vip = &s->vip;
    const W218xRtdmaConfig *config = &vip->transfer.config;
    uint32_t event_lines = DIV_ROUND_UP(vip->event_bytes, vip_get_buffer_bytes(config) / config->lines);

    return !vip->transfer.is_discarded && w218x_image_path_has_unread_lines(s, vip->buffer, event_lines);
}

/* Measured on a W2182: a frame that loses its input stays open, also after a stop, and ends when the input returns. */
static void vip_handle_lines(void *opaque) {
    W218xState *s = opaque;
    W218xVip *vip = &s->vip;

    if (!vip_has_input(s))
        return;
    if (!vip->is_buffer_open) {
        vip_open_buffer(s);
        vip->is_buffer_open = !vip_is_blocked(s);
    }
    if (vip->is_buffer_open) {
        vip_capture_lines(s);
    } else {
        vip->line += vip->event_lines;
    }

    if (vip->line < vip->lines) {
        vip_schedule_lines(s);
        return;
    }
    if (vip->is_buffer_open && vip->written_bytes)
        vip_finish_buffer(s);
    vip_finish_frame(s);
}

/*
 * Measured on a W2182: V_WINDOW stays as it was at the start, an END below START does not end the window. Y_ONLY_LINE
 * moves the window by a line and SCHMIDT_EN by a byte.
 */
static void vip_latch_window(W218xState *s) {
    W218xVip *vip = &s->vip;
    uint32_t port = s->mm[W218X_VIP_PORT_CONF / 4];
    uint32_t horizontal = s->mm[W218X_VIP_H_WINDOW / 4];
    uint32_t first_line = vip->vertical_window & W218X_VIP_V_WINDOW_START;
    uint32_t last_line = (vip->vertical_window & W218X_VIP_V_WINDOW_END) >> W218X_VIP_V_WINDOW_END_SHIFT;
    uint32_t end_line = last_line < first_line ? vip->signals.active_lines : last_line + 1;
    uint32_t source_bytes = vip->signals.active_width * BYTES_PER_PIXEL;
    uint32_t first_byte = horizontal & W218X_VIP_H_WINDOW_OFFSET;
    uint32_t width = (horizontal & W218X_VIP_H_WINDOW_WIDTH) >> W218X_VIP_H_WINDOW_WIDTH_SHIFT;

    if (port & W218X_VIP_PORT_CONF_Y_ONLY_LINE) {
        first_line++;
        end_line++;
    }
    if (port & W218X_VIP_PORT_CONF_SCHMIDT_EN)
        first_byte++;
    end_line = MIN(end_line, vip->signals.active_lines);
    vip->first_line = first_line;
    vip->lines = end_line > first_line ? end_line - first_line : 0;
    vip->first_byte = MIN(first_byte, source_bytes);
    vip->line_bytes = QEMU_ALIGN_DOWN(MIN(width, source_bytes - vip->first_byte), PIXEL_PAIR_BYTES);
}

static void vip_start_frame(W218xState *s) {
    W218xVip *vip = &s->vip;

    vip_latch_window(s);
    w218x_image_path_handle_vip_frame(s);
    vip->line = 0;
    vip->is_buffer_open = false;
    vip->is_frame_open = vip->lines != 0;
    if (vip->is_frame_open)
        vip_schedule_lines(s);
}

/* Measured on a W2182: the first frame of every period arrives. */
static uint32_t vip_get_frame_period(W218xState *s) {
    static const uint8_t periods[] = { 1, 2, 3, 6 };
    uint32_t code = (s->mm[W218X_VIP_CAPTURE_CONF / 4] & W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION) >>
        W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION_SHIFT;

    return periods[code];
}

static void vip_handle_frame(void *opaque, const CameraFrame *frame) {
    W218xState *s = opaque;
    W218xVip *vip = &s->vip;

    timer_del(&vip->line_timer);
    vip->has_source = true;
    vip->signals = frame->signals;
    vip->data = frame->data;
    vip->frame_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    s->mm[W218X_VIP_FIFO_STATUS / 4] &= ~W218X_VIP_FIFO_STATUS_UNK9;
    w218x_flash_handle_frame(s);
    if (vip->is_stopping) {
        vip->is_stopping = false;
        w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
    }
    if (!vip_sees_frames(s))
        return;
    if (vip->is_frame_open) {
        vip_start_frame(s);
        return;
    }
    if (!vip->is_capturing)
        return;
    if (vip_is_one_frame(s)) {
        if (vip->has_captured_frame) {
            vip_finish_capture(s);
            w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE);
            return;
        }
        if (s->flash.is_capture_held)
            return;
    }

    bool is_kept = vip->seen_frames % vip_get_frame_period(s) == 0;
    vip->seen_frames++;
    if (is_kept)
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

    vip->is_capturing = true;
    vip->is_stopping = false;
    vip->has_captured_frame = false;
    vip->seen_frames = 0;
    vip->vertical_window = s->mm[W218X_VIP_V_WINDOW / 4];
    vip->buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VIP);
    vip->is_buffer_open = false;
    vip->is_frame_open = false;
    timer_del(&vip->line_timer);
    w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, false);
    w218x_image_path_handle_vip_start(s);
}

/*
 * Measured on a W2182: a frame in progress completes after the stop. Between two frames of a running camera the channel
 * becomes idle some time after the stop.
 */
static void vip_stop(W218xState *s) {
    s->vip.is_capturing = false;
    if (s->vip.is_frame_open)
        return;
    w218x_image_path_handle_vip_end(s);
    if (s->vip.has_source) {
        s->vip.is_stopping = true;
    } else {
        w218x_rtdma_set_idle(s, W218X_RTDMA_VIP, true);
    }
}

/* Measured on a W2182: a new start needs a write of 0 after the last one, also when the capture ended by itself. */
void w218x_vip_write_capture_control(W218xState *s, uint32_t value) {
    bool is_started = (value & W218X_VIP_CAPTURE_CNTL_START) != 0;

    if (is_started == s->vip.is_started)
        return;
    s->vip.is_started = is_started;
    if (is_started) {
        vip_start(s);
    } else if (s->vip.is_capturing) {
        vip_stop(s);
    }
}

/* Measured on a W2182: RBBM_SOFT_RESET keeps the START bit. */
void w218x_vip_reset(W218xState *s) {
    s->vip.is_capturing = false;
    s->vip.is_stopping = false;
    s->vip.is_frame_open = false;
    timer_del(&s->vip.line_timer);
    s->mm[W218X_VIP_FIFO_STATUS / 4] &= ~W218X_VIP_FIFO_STATUS_OVERFLOW;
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
