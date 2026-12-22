/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define BLOCK_PIXELS 16
#define SCALE_SHIFTS 3
#define FILTER_TAPS_MAX 5
/* Measured on a W2182 for blocks of 16x16 output pixels before the scaler, with a precision of about 20 %. */
#define BLOCK_CLOCKS 200
#define ZOOM_BLOCK_CLOCKS 270
#define ZOOM_ENLARGED_BLOCK_CLOCKS 520
/* The firmware value of this register that lets the digital zoom work; it is 0 without the zoom. */
#define ZOOM_ROUTE 0x56

typedef struct PreviewImage PreviewImage;
typedef struct PreviewLine PreviewLine;
typedef struct ScaleFilter ScaleFilter;

enum PreviewPlane {
    PREVIEW_PLANE_Y,
    PREVIEW_PLANE_U,
    PREVIEW_PLANE_V,
};

/* Where channel 2 reads a line. */
struct PreviewLine {
    uint32_t buffer;
    uint32_t line;
};

/* One row of blocks after the digital zoom. */
struct PreviewImage {
    uint8_t *y;
    uint8_t *u;
    uint8_t *v;
    uint32_t width;
    uint32_t chroma_lines;
};

/*
 * Measured on a W2182 with single bright pixels: the horizontal taps start at the pixel first_tap from the left end of
 * the reduced pixels, a tap left of the image takes the pixel left_edge. The lines are averaged with equal weights.
 */
struct ScaleFilter {
    uint8_t taps[FILTER_TAPS_MAX];
    uint8_t taps_count;
    uint8_t taps_sum;
    int8_t first_tap;
    uint8_t left_edge;
};

static const ScaleFilter LUMA_FILTERS[SCALE_SHIFTS] = {
    { .taps = { 1 }, .taps_count = 1, .taps_sum = 1 },
    { .taps = { 1, 2, 1 }, .taps_count = 3, .taps_sum = 4, .first_tap = -1, .left_edge = 1 },
    { .taps = { 1, 2, 2, 2, 1 }, .taps_count = 5, .taps_sum = 8, .first_tap = -1, .left_edge = 0 },
};

static const ScaleFilter CHROMA_FILTERS[SCALE_SHIFTS] = {
    { .taps = { 1 }, .taps_count = 1, .taps_sum = 1 },
    { .taps = { 1, 2, 1 }, .taps_count = 3, .taps_sum = 4, .first_tap = -1, .left_edge = 1 },
    { .taps = { 1, 1, 1, 1 }, .taps_count = 4, .taps_sum = 4, .first_tap = -1, .left_edge = 0 },
};

static bool preview_has_zoom(W218xState *s) {
    return (s->preview.config.zoom & W218X_DZ_CNTL_ENABLE) != 0;
}

/* The digital zoom enlarges this many input pixels to a block. */
static uint32_t preview_get_block_input(W218xState *s) {
    uint32_t zoom = s->preview.config.zoom & W218X_DZ_CNTL_ZOOM;

    return preview_has_zoom(s) && zoom ? zoom : BLOCK_PIXELS;
}

static uint32_t preview_get_block_clocks(W218xState *s) {
    if (!preview_has_zoom(s))
        return BLOCK_CLOCKS;
    return preview_get_block_input(s) < BLOCK_PIXELS ? ZOOM_ENLARGED_BLOCK_CLOCKS : ZOOM_BLOCK_CLOCKS;
}

static uint32_t preview_get_width(W218xState *s) {
    return (s->preview.config.image_size & W218X_JM_IMAGE_CNTRL_WIDTH) >> W218X_JM_IMAGE_CNTRL_WIDTH_SHIFT;
}

static uint32_t preview_get_rows(W218xState *s) {
    return DIV_ROUND_UP(s->preview.config.image_size & W218X_JM_IMAGE_CNTRL_HEIGHT, BLOCK_PIXELS);
}

static uint32_t preview_get_scale_shift(W218xState *s) {
    return (s->preview.config.control & W218X_JM_CONTROL_JM_DECODE_SCALE) >> W218X_JM_CONTROL_JM_DECODE_SCALE_SHIFT;
}

static bool preview_has_yuv422_input(W218xState *s) {
    return (s->preview.config.control & W218X_JM_CONTROL_JM_CTL_INPUT_FMT) == W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV422;
}

static bool preview_has_fifo_input(W218xState *s) {
    return (s->mm[W218X_RTDMA_VP_RD_BUF / 4] & W218X_RTDMA_VP_RD_BUF_FIFO_MODE) != 0;
}

static bool preview_is_zoom_routed(W218xState *s) {
    uint32_t route = s->mm[W218X_MMREG_13EC / 4];

    return route == (preview_has_zoom(s) ? ZOOM_ROUTE : 0);
}

static bool preview_is_supported(W218xState *s) {
    uint32_t control = s->preview.config.control;
    uint32_t format = control & W218X_JM_CONTROL_JM_CTL_FMT_CONV;
    uint32_t output = s->mm[W218X_RTDMA_VP_WR_BUF / 4];
    uint32_t output_layout = output & (W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES | W218X_RTDMA_VP_WR_BUF_BUF_FORMAT);

    if ((control & W218X_JM_CONTROL_JM_CTL_MODE) != W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW)
        return false;
    if (format != (preview_has_yuv422_input(s) ? W218X_JM_CONTROL_JM_CTL_FMT_CONV_YUV420 : 0))
        return false;
    if (output_layout != (W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PLANAR | W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420))
        return false;
    if (!preview_get_width(s) || !preview_get_rows(s))
        return false;
    return preview_is_zoom_routed(s) && preview_get_scale_shift(s) < SCALE_SHIFTS;
}

/*
 * Measured on a W2182: in the FIFO mode a block row takes the next unread lines, also across the end of a buffer and
 * without a restart at a camera frame. Only the lines that the VIP wrote count, its last buffer of a frame is short.
 */
static void preview_take_lines(W218xState *s, uint32_t count, PreviewLine *lines) {
    W218xPreview *preview = &s->preview;
    bool is_fifo = preview_has_fifo_input(s);

    for (uint32_t i = 0; i < count; i++) {
        if (!is_fifo) {
            lines[i] = (PreviewLine) { .line = preview->row * count + i };
            continue;
        }
        lines[i] = (PreviewLine) { .buffer = preview->fifo_buffer, .line = preview->fifo_line };
        preview->fifo_line++;
        if (preview->fifo_line >= preview->fifo_line_end) {
            preview->fifo_line = 0;
            preview->fifo_buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VIP, preview->fifo_buffer);
            preview->fifo_line_end = preview->fifo_buffer_lines[preview->fifo_buffer];
        }
    }
}

static const uint8_t *preview_get_line(
    W218xState *s,
    enum PreviewPlane plane,
    const PreviewLine *line,
    uint32_t size
) {
    W218xRtdmaPlanes planes = w218x_rtdma_get_planes(s, W218X_RTDMA_VP_RD, line->buffer);
    uint32_t chroma_line = preview_has_yuv422_input(s) ? line->line : line->line / 2;

    switch (plane) {
        case PREVIEW_PLANE_Y:
            return w218x_get_memory(s, planes.y + line->line * planes.pitch, size);
        case PREVIEW_PLANE_U:
            return w218x_get_memory(s, planes.u + chroma_line * planes.pitch / 2, size);
        case PREVIEW_PLANE_V:
            return w218x_get_memory(s, planes.v + chroma_line * planes.pitch / 2, size);
    }
    g_assert_not_reached();
}

/* Measured on a W2182: an interpolated value halfway between two pixels rounds down. */
static uint8_t interpolate(uint8_t first, uint8_t second, uint32_t fraction) {
    return (first * (BLOCK_PIXELS - fraction) + second * fraction + BLOCK_PIXELS / 2 - 1) / BLOCK_PIXELS;
}

static void preview_zoom_line(const uint8_t *in, uint8_t *out, uint32_t width, uint32_t block_input, bool is_filtered) {
    uint32_t last = width * block_input / BLOCK_PIXELS - 1;

    for (uint32_t x = 0; x < width; x++) {
        uint32_t left = x * block_input / BLOCK_PIXELS;
        uint32_t fraction = is_filtered ? x * block_input % BLOCK_PIXELS : 0;
        out[x] = interpolate(in[left], in[MIN(left + 1, last)], fraction);
    }
}

/* Reads one plane of a block row from @source and enlarges it to @width x @lines pixels. */
static bool preview_read_plane(
    W218xState *s,
    enum PreviewPlane plane,
    const PreviewLine *source,
    uint32_t width,
    uint32_t lines,
    uint8_t *out
) {
    bool is_filtered_horizontally = (s->preview.config.zoom & W218X_DZ_CNTL_MODE) != 0;
    bool is_filtered_vertically = (s->preview.config.zoom & W218X_DZ_CNTL_V_FILTER) != 0;
    uint32_t block_input = preview_get_block_input(s);
    uint32_t input_width = width * block_input / BLOCK_PIXELS;
    uint32_t input_lines = DIV_ROUND_UP(lines * block_input, BLOCK_PIXELS);
    uint32_t source_step = BLOCK_PIXELS / lines;
    g_autofree uint8_t *enlarged = g_malloc(input_lines * width);

    for (uint32_t line = 0; line < input_lines; line++) {
        const uint8_t *in = preview_get_line(s, plane, &source[line * source_step], input_width);
        if (!in || !input_width)
            return false;
        preview_zoom_line(in, &enlarged[line * width], width, block_input, is_filtered_horizontally);
    }

    for (uint32_t line = 0; line < lines; line++) {
        uint32_t top = line * block_input / BLOCK_PIXELS;
        uint32_t bottom = MIN(top + 1, input_lines - 1);
        uint32_t fraction = is_filtered_vertically ? line * block_input % BLOCK_PIXELS : 0;
        for (uint32_t x = 0; x < width; x++)
            out[line * width + x] = interpolate(enlarged[top * width + x], enlarged[bottom * width + x], fraction);
    }
    return true;
}

static uint32_t scale_filter_apply(const ScaleFilter *filter, const uint8_t *line, uint32_t width, uint32_t x) {
    uint32_t sum = 0;

    for (uint32_t i = 0; i < filter->taps_count; i++) {
        int position = (int) x + filter->first_tap + (int) i;
        uint32_t pixel = position < 0 ? filter->left_edge : position;
        sum += filter->taps[i] * line[MIN(pixel, width - 1)];
    }
    return sum;
}

/* Reduces @in to every @x_step-th pixel and @y_step-th line. */
static void preview_scale_plane(
    const ScaleFilter *filter,
    const uint8_t *in,
    uint32_t width,
    uint32_t x_step,
    uint32_t y_step,
    uint32_t rounding,
    uint8_t *out,
    uint32_t out_width
) {
    uint32_t divisor = filter->taps_sum * y_step;

    for (uint32_t x = 0; x < out_width; x++) {
        uint32_t sum = rounding * (divisor / 2);
        for (uint32_t line = 0; line < y_step; line++)
            sum += scale_filter_apply(filter, &in[line * width], width, x * x_step);
        out[x] = sum / divisor;
    }
}

static void preview_write_block_row(W218xState *s, const PreviewImage *image) {
    W218xRtdmaPlanes planes = w218x_rtdma_get_planes(s, W218X_RTDMA_VP_WR, s->preview.output_buffer);
    uint32_t shift = preview_get_scale_shift(s);
    uint32_t step = 1 << shift;
    uint32_t row_lines = BLOCK_PIXELS >> shift;
    uint32_t first_line = s->preview.row * row_lines;
    uint32_t end_line = MIN(first_line + row_lines, planes.lines);
    uint32_t width = MIN(image->width >> shift, planes.width);
    uint32_t chroma_width = image->width / 2;
    uint32_t chroma_step = step * image->chroma_lines / (BLOCK_PIXELS / 2);
    const ScaleFilter *luma = &LUMA_FILTERS[shift];
    const ScaleFilter *chroma = &CHROMA_FILTERS[shift];

    for (uint32_t line = first_line; line < end_line; line++) {
        uint8_t *y = w218x_get_memory(s, planes.y + line * planes.pitch, width);
        const uint8_t *in = &image->y[(line - first_line) * step * image->width];
        if (y)
            preview_scale_plane(luma, in, image->width, step, step, 1, y, width);
    }
    for (uint32_t line = first_line / 2; line < end_line / 2; line++) {
        uint8_t *u = w218x_get_memory(s, planes.u + line * planes.pitch / 2, width / 2);
        uint8_t *v = w218x_get_memory(s, planes.v + line * planes.pitch / 2, width / 2);
        uint32_t offset = (line - first_line / 2) * chroma_step * chroma_width;
        if (u)
            preview_scale_plane(chroma, &image->u[offset], chroma_width, step, chroma_step, 0, u, width / 2);
        if (v)
            preview_scale_plane(chroma, &image->v[offset], chroma_width, step, chroma_step, 0, v, width / 2);
    }
}

static void preview_process_block_row(W218xState *s) {
    uint32_t width = ROUND_UP(preview_get_width(s), BLOCK_PIXELS);
    uint32_t chroma_lines = preview_has_yuv422_input(s) ? BLOCK_PIXELS : BLOCK_PIXELS / 2;
    g_autofree uint8_t *y = g_malloc(width * BLOCK_PIXELS);
    g_autofree uint8_t *u = g_malloc(width / 2 * chroma_lines);
    g_autofree uint8_t *v = g_malloc(width / 2 * chroma_lines);
    PreviewImage image = { .y = y, .u = u, .v = v, .width = width, .chroma_lines = chroma_lines };
    PreviewLine source[BLOCK_PIXELS];

    preview_take_lines(s, preview_get_block_input(s), source);
    if (preview_read_plane(s, PREVIEW_PLANE_Y, source, width, BLOCK_PIXELS, y) &&
        preview_read_plane(s, PREVIEW_PLANE_U, source, width / 2, chroma_lines, u) &&
        preview_read_plane(s, PREVIEW_PLANE_V, source, width / 2, chroma_lines, v)) {
        preview_write_block_row(s, &image);
    }
}

static W218xPreviewConfig preview_read_config(W218xState *s) {
    return (W218xPreviewConfig) {
        .control = s->mm[W218X_JM_CONTROL / 4],
        .zoom = s->mm[W218X_DZ_CNTL / 4],
        .image_size = s->mm[W218X_JM_IMAGE_CNTRL / 4],
    };
}

/* Starts the next block row at @start_ns when all of its lines are there. */
static void preview_continue(W218xState *s, int64_t start_ns) {
    W218xPreview *preview = &s->preview;

    if (preview->row == 0)
        preview->config = preview->next_config;
    if (preview->lines_ready < preview_get_block_input(s))
        return;
    if (!preview_is_supported(s)) {
        DEBUG_UNIMP(&s->dbg, "RTDMA channels 1 and 2 with JM_CONTROL %08X, output %08X, zoom %08X\n",
            preview->config.control, s->mm[W218X_RTDMA_VP_WR_BUF / 4], preview->config.zoom);
        preview->lines_ready = 0;
        return;
    }

    uint32_t blocks = DIV_ROUND_UP(preview_get_width(s), BLOCK_PIXELS);
    preview->row_end_ns =
        start_ns + muldiv64(blocks * preview_get_block_clocks(s), NANOSECONDS_PER_SECOND, w218x_clock_get_system_hz(s));
    timer_mod(&preview->timer, preview->row_end_ns);
}

static void preview_finish_image(W218xState *s) {
    W218xPreview *preview = &s->preview;
    uint32_t buffer = preview->output_buffer;

    preview->row = 0;
    preview->output_buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VP_WR, buffer);
    w218x_rtdma_finish_buffer(s, W218X_RTDMA_VP_WR, buffer);
    if (!preview->is_following_vip) {
        w218x_rtdma_finish_buffer(s, W218X_RTDMA_VP_RD, 0);
        w218x_rtdma_set_idle(s, W218X_RTDMA_VP_WR, true);
        w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, true);
    }
}

static void preview_handle_block_row(void *opaque) {
    W218xState *s = opaque;
    W218xPreview *preview = &s->preview;

    preview_process_block_row(s);
    preview->lines_ready -= preview_get_block_input(s);
    preview->row++;
    if (preview->row >= preview_get_rows(s))
        preview_finish_image(s);
    if (preview->lines_ready)
        preview_continue(s, preview->row_end_ns);
}

static void preview_start(W218xState *s, bool is_following_vip) {
    W218xPreview *preview = &s->preview;

    preview->is_following_vip = is_following_vip;
    preview->row = 0;
    preview->lines_ready = 0;
    preview->fifo_line = 0;
    preview->fifo_buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VIP);
    preview->output_buffer = w218x_rtdma_get_first_buffer(s, W218X_RTDMA_VP_WR);
    preview->next_config = preview_read_config(s);
    preview->config = preview->next_config;
    timer_del(&preview->timer);
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_WR, false);
    w218x_rtdma_set_idle(s, W218X_RTDMA_VP_RD, false);
}

void w218x_preview_write_start(W218xState *s, uint32_t value) {
    bool is_started = (value & W218X_RTDMA_CNTL_START) != 0;

    if (is_started && !s->preview.is_started) {
        preview_start(s, false);
        s->preview.lines_ready = preview_get_rows(s) * preview_get_block_input(s);
        preview_continue(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
    s->preview.is_started = is_started;
}

void w218x_preview_handle_vip_start(W218xState *s) {
    if (s->mm[W218X_RTDMA_VP_RD_BUF / 4] & W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP) {
        preview_start(s, true);
    } else {
        s->preview.is_following_vip = false;
    }
}

/*
 * Measured on a W2182: a size or zoom written in the middle of a camera frame takes effect with the next frame,
 * together with the capture window.
 */
void w218x_preview_handle_vip_frame(W218xState *s) {
    s->preview.next_config = preview_read_config(s);
}

bool w218x_preview_has_unread_lines(W218xState *s, uint32_t buffer, uint32_t lines) {
    W218xPreview *preview = &s->preview;
    uint32_t unread_buffer = preview->fifo_buffer;
    uint32_t first_line = preview->fifo_line;
    uint32_t end_line = preview->fifo_line_end;
    uint32_t lines_left = preview->lines_ready;

    if (!preview->is_following_vip || !preview_has_fifo_input(s))
        return false;
    for (uint32_t i = 0; i < W218X_RTDMA_BUFFERS && lines_left; i++) {
        if (unread_buffer == buffer)
            return first_line < lines;
        lines_left -= MIN(lines_left, end_line - first_line);
        unread_buffer = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VIP, unread_buffer);
        first_line = 0;
        end_line = preview->fifo_buffer_lines[unread_buffer];
    }
    return false;
}

void w218x_preview_handle_vip_buffer(W218xState *s, uint32_t buffer, uint32_t lines) {
    W218xPreview *preview = &s->preview;

    if (!preview->is_following_vip)
        return;
    preview->fifo_buffer_lines[buffer] = lines;
    if (buffer == preview->fifo_buffer && preview->fifo_line == 0)
        preview->fifo_line_end = lines;
    preview->lines_ready += lines;
    if (!timer_pending(&preview->timer))
        preview_continue(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void w218x_preview_reset(W218xState *s) {
    s->preview.is_started = false;
    s->preview.is_following_vip = false;
    s->preview.lines_ready = 0;
    timer_del(&s->preview.timer);
    w218x_rtdma_reset(s, W218X_RTDMA_VP_WR);
    w218x_rtdma_reset(s, W218X_RTDMA_VP_RD);
}

void w218x_preview_init(W218xState *s) {
    timer_init_ns(&s->preview.timer, QEMU_CLOCK_VIRTUAL, preview_handle_block_row, s);
}
