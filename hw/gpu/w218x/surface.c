/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

#define WORD_BYTES 4
#define WORD_BITS 32
#define PAIR_PIXELS 2
/* Measured on a W2182: every format with fewer than 8 bits per channel, whatever its depth. */
#define SHORT_CHANNEL_LOW_BITS 3
#define PACKED_PAIR_BYTES 4
/* The bytes of a plane that shares the queue of a layer. */
#define LUMA_QUEUE_BYTES (W218X_LAYER_QUEUE_BYTES / 2)
#define CHROMA_QUEUE_BYTES (W218X_LAYER_QUEUE_BYTES / 4)

/* The FORMAT codes of GRAPHIC_CNTL and OV1_VIDEO_CNTL. */
enum SurfaceFormat {
    FORMAT_4BPP = 1,
    FORMAT_8BPP = 2,
    FORMAT_RGB332 = 3,
    FORMAT_ARGB4444 = 4,
    FORMAT_ARGB1555 = 5,
    FORMAT_RGB565 = 6,
    FORMAT_YUV422 = 32,
    FORMAT_YUV420 = 33,
    FORMAT_VYUY = 40,
    FORMAT_UYVY = 42,
    FORMAT_YVYU = 44,
    FORMAT_YUYV = 46,
    FORMAT_NV16 = 48,
    FORMAT_NV12 = 49,
    FORMAT_NV61 = 50,
    FORMAT_NV21 = 51,
};

enum ChromaLayout {
    CHROMA_NONE,
    CHROMA_PLANAR,
    CHROMA_INTERLEAVED,
    CHROMA_PACKED,
};

typedef struct SurfaceLayout SurfaceLayout;
typedef struct SurfacePlane SurfacePlane;
typedef struct SurfacePosition SurfacePosition;

/* The offsets are the places of the channels in the bytes that a pixel pair has in one plane. */
struct SurfaceLayout {
    uint8_t pixel_bits;
    enum ChromaLayout chroma;
    bool has_half_chroma_lines;
    uint8_t y_offset;
    uint8_t u_offset;
    uint8_t v_offset;
};

/* The memory lines of a plane make one stream of bytes. A layer line takes the next step_bytes of it. */
struct SurfacePlane {
    uint32_t address;
    uint32_t pitch;
    uint32_t line_bytes;
    uint32_t step_bytes;
    uint32_t total_bytes;
    uint32_t queue_offset;
    uint32_t queue_bytes;
    bool has_half_lines;
};

/* A place relative to the address of a rotated surface. */
struct SurfacePosition {
    int line;
    int column;
    bool goes_left;
};

static const SurfaceLayout LAYOUTS[] = {
    [FORMAT_4BPP] = { .pixel_bits = 4 },
    [FORMAT_8BPP] = { .pixel_bits = 8 },
    [FORMAT_RGB332] = { .pixel_bits = 8 },
    [FORMAT_ARGB4444] = { .pixel_bits = 16 },
    [FORMAT_ARGB1555] = { .pixel_bits = 16 },
    [FORMAT_RGB565] = { .pixel_bits = 16 },
    [FORMAT_YUV422] = { .pixel_bits = 8, .chroma = CHROMA_PLANAR },
    [FORMAT_YUV420] = { .pixel_bits = 8, .chroma = CHROMA_PLANAR, .has_half_chroma_lines = true },
    [FORMAT_VYUY] = { 16, CHROMA_PACKED, false, 1, 2, 0 },
    [FORMAT_UYVY] = { 16, CHROMA_PACKED, false, 1, 0, 2 },
    [FORMAT_YVYU] = { 16, CHROMA_PACKED, false, 0, 3, 1 },
    [FORMAT_YUYV] = { 16, CHROMA_PACKED, false, 0, 1, 3 },
    [FORMAT_NV16] = { 8, CHROMA_INTERLEAVED, false, 0, 0, 1 },
    [FORMAT_NV12] = { 8, CHROMA_INTERLEAVED, true, 0, 0, 1 },
    [FORMAT_NV61] = { 8, CHROMA_INTERLEAVED, false, 0, 1, 0 },
    [FORMAT_NV21] = { 8, CHROMA_INTERLEAVED, true, 0, 1, 0 },
};

/* Measured on a W2182: a code that is not a format shows the queue in the layout of another format. */
static enum SurfaceFormat surface_get_layout_format(uint32_t format) {
    if (format >= FORMAT_NV16)
        return format <= FORMAT_NV21 ? format : FORMAT_NV61;
    if (format >= FORMAT_VYUY)
        return format & ~1U;
    if (format == FORMAT_YUV420 || (format >= FORMAT_4BPP && format <= FORMAT_RGB565))
        return format;
    return FORMAT_YUV422;
}

static const SurfaceLayout *surface_get_layout(const W218xSurface *surface) {
    return &LAYOUTS[surface_get_layout_format(surface->format)];
}

bool w218x_surface_has_format(const W218xSurface *surface) {
    return surface->format == surface_get_layout_format(surface->format);
}

bool w218x_surface_is_yuv(const W218xSurface *surface) {
    return surface_get_layout(surface)->chroma != CHROMA_NONE;
}

/* Measured on a W2182: the scaler takes only the low half of every word of 4 bpp pixels. */
bool w218x_surface_is_scaled_from_half_words(const W218xSurface *surface) {
    return surface->format == FORMAT_4BPP;
}

uint32_t w218x_surface_get_line_pixels(const W218xSurface *surface) {
    return surface->line_bytes * 8 / surface_get_layout(surface)->pixel_bits;
}

uint32_t w218x_surface_get_line_bytes(const W218xSurface *surface, uint32_t pixels) {
    return DIV_ROUND_UP(pixels * surface_get_layout(surface)->pixel_bits, WORD_BITS) * WORD_BYTES;
}

static bool surface_has_plane(const W218xSurface *surface, enum W218xSurfacePlane index) {
    enum ChromaLayout chroma = surface_get_layout(surface)->chroma;

    switch (index) {
        case W218X_SURFACE_U:
            return chroma == CHROMA_PLANAR || chroma == CHROMA_INTERLEAVED;
        case W218X_SURFACE_V:
            return chroma == CHROMA_PLANAR;
        default:
            return true;
    }
}

static SurfacePlane surface_get_plane(const W218xSurface *surface, enum W218xSurfacePlane index) {
    const SurfaceLayout *layout = surface_get_layout(surface);
    uint32_t lines = surface->lines;
    SurfacePlane plane = {
        .address = surface->pointers[index],
        .pitch = surface->pitches[index],
        .line_bytes = surface->line_bytes,
        .step_bytes = surface->step_bytes,
        .queue_bytes = surface_has_plane(surface, W218X_SURFACE_U) ? LUMA_QUEUE_BYTES : W218X_LAYER_QUEUE_BYTES,
    };

    if (index != W218X_SURFACE_Y) {
        plane.queue_offset = LUMA_QUEUE_BYTES + (index == W218X_SURFACE_V ? CHROMA_QUEUE_BYTES : 0);
        plane.has_half_lines = layout->has_half_chroma_lines;
        if (layout->chroma == CHROMA_PLANAR) {
            plane.line_bytes /= 2;
            plane.step_bytes /= 2;
            plane.queue_bytes = CHROMA_QUEUE_BYTES;
        }
        if (plane.has_half_lines)
            lines = DIV_ROUND_UP(lines, 2);
    }
    plane.total_bytes = plane.line_bytes * lines;
    return plane;
}

static void surface_copy_memory(W218xState *s, uint32_t address, uint8_t *out, uint32_t size) {
    const uint8_t *memory = w218x_get_memory(s, address, size);

    if (memory) {
        memcpy(out, memory, size);
    } else {
        memset(out, 0, size);
    }
}

/* Measured on a W2182: a layer that runs past its source repeats the last bytes that fill its queue. */
static void plane_read_stream(
    W218xState *s,
    const SurfacePlane *plane,
    uint32_t position,
    uint8_t *out,
    uint32_t size
) {
    while (size) {
        if (position >= plane->total_bytes) {
            uint32_t repeated_bytes = ROUND_UP(position - plane->total_bytes + 1, plane->queue_bytes);
            if (repeated_bytes > position) {
                memset(out, 0, size);
                return;
            }
            position -= repeated_bytes;
        }
        uint32_t column = position % plane->line_bytes;
        uint32_t run = MIN(size, plane->line_bytes - column);
        surface_copy_memory(s, plane->address + position / plane->line_bytes * plane->pitch + column, out, run);
        position += run;
        out += run;
        size -= run;
    }
}

static void surface_read_stream_line(
    W218xState *s,
    const W218xSurface *surface,
    uint32_t line,
    uint8_t *planes[W218X_SURFACE_PLANES],
    uint32_t size
) {
    for (uint32_t i = 0; i < W218X_SURFACE_PLANES; i++) {
        if (!surface_has_plane(surface, i))
            continue;
        SurfacePlane plane = surface_get_plane(surface, i);
        uint32_t plane_line = plane.has_half_lines ? line / 2 : line;
        uint32_t skip = surface->skipped_bytes * plane.queue_bytes / W218X_LAYER_QUEUE_BYTES;
        uint32_t position = plane_line * plane.step_bytes + skip;

        if (w218x_surface_has_format(surface)) {
            plane_read_stream(s, &plane, position, planes[i], size);
            continue;
        }
        for (uint32_t byte = 0; byte < size; byte++)
            planes[i][byte] = surface->queue[plane.queue_offset + (position + byte) % plane.queue_bytes];
    }
}

/* The queue is a ring that starts from its first byte in every frame. */
void w218x_surface_fill_queue(W218xState *s, const W218xSurface *surface, uint8_t *queue) {
    for (uint32_t i = 0; i < W218X_SURFACE_PLANES; i++) {
        if (!surface_has_plane(surface, i))
            continue;
        SurfacePlane plane = surface_get_plane(surface, i);
        uint32_t queued_bytes = MIN(plane.total_bytes, plane.queue_bytes);

        for (uint32_t position = plane.total_bytes - queued_bytes; position < plane.total_bytes; position++) {
            uint8_t *slot = &queue[plane.queue_offset + position % plane.queue_bytes];
            plane_read_stream(s, &plane, position, slot, 1);
        }
    }
}

/* Measured on a W2182: @x counts the pixels of a layer line and @y the layer lines. */
static SurfacePosition surface_rotate(uint32_t rotate, int x, int y) {
    bool is_x_reversed = (rotate & W218X_GRAPHIC_ROTATE_MIRROR_HORZ) != 0;
    bool is_y_reversed = (rotate & W218X_GRAPHIC_ROTATE_MIRROR_VERT) != 0;
    int pixel = is_x_reversed ? -x : x;
    int line = is_y_reversed ? -y : y;

    switch (rotate & W218X_GRAPHIC_ROTATE_ROTATE) {
        case W218X_ROTATION_0:
            return (SurfacePosition) { line, pixel, is_x_reversed };
        case W218X_ROTATION_90:
            return (SurfacePosition) { -pixel, line, is_y_reversed };
        case W218X_ROTATION_270:
            return (SurfacePosition) { pixel, -line, !is_y_reversed };
        default:
            return (SurfacePosition) { -line, -pixel, !is_x_reversed };
    }
}

/*
 * The offset of a unit of @unit_bits from the address of the plane. Measured on a W2182: the address names a word, and
 * steps to the left start at the last unit of that word.
 */
static int plane_get_rotated_bit(const SurfacePlane *plane, SurfacePosition position, int unit_bits) {
    int first_unit = position.goes_left ? WORD_BITS / unit_bits - 1 : 0;

    return position.line * (int) plane->pitch * 8 + (first_unit + position.column) * unit_bits;
}

static void plane_read_rotated_bytes(
    W218xState *s,
    const SurfacePlane *plane,
    SurfacePosition position,
    uint8_t *out,
    uint32_t size
) {
    surface_copy_memory(s, plane->address + plane_get_rotated_bit(plane, position, size * 8) / 8, out, size);
}

static uint8_t plane_read_rotated_nibble(W218xState *s, const SurfacePlane *plane, SurfacePosition position) {
    int bit = plane_get_rotated_bit(plane, position, 4);
    uint8_t pair;

    surface_copy_memory(s, plane->address + (bit >> 3), &pair, 1);
    return extract32(pair, bit & 4, 4);
}

/* Measured on a W2182: two pixels of a layer line share the chroma of the first one. */
static void surface_read_rotated_chroma(
    W218xState *s,
    const W218xSurface *surface,
    SurfacePosition position,
    uint32_t pair,
    uint8_t *planes[W218X_SURFACE_PLANES]
) {
    const SurfaceLayout *layout = surface_get_layout(surface);

    if (layout->chroma == CHROMA_PACKED) {
        const SurfacePlane plane = surface_get_plane(surface, W218X_SURFACE_Y);
        uint8_t *out = &planes[W218X_SURFACE_Y][pair * PACKED_PAIR_BYTES];
        uint8_t source[PACKED_PAIR_BYTES];

        position.column = (position.column + position.goes_left) >> 1;
        position.goes_left = false;
        plane_read_rotated_bytes(s, &plane, position, source, PACKED_PAIR_BYTES);
        out[layout->u_offset] = source[layout->u_offset];
        out[layout->v_offset] = source[layout->v_offset];
        return;
    }

    position.column /= PAIR_PIXELS;
    if (layout->has_half_chroma_lines)
        position.line /= 2;
    for (uint32_t i = W218X_SURFACE_U; i < W218X_SURFACE_PLANES; i++) {
        if (!surface_has_plane(surface, i))
            continue;
        const SurfacePlane plane = surface_get_plane(surface, i);
        uint32_t chroma_bytes = layout->chroma == CHROMA_INTERLEAVED ? 2 : 1;
        plane_read_rotated_bytes(s, &plane, position, &planes[i][pair * chroma_bytes], chroma_bytes);
    }
}

/* Puts the pixels in the order that they have in a line without a rotation. */
static void surface_read_rotated_line(
    W218xState *s,
    const W218xSurface *surface,
    uint32_t line,
    uint32_t count,
    uint8_t *planes[W218X_SURFACE_PLANES]
) {
    const SurfaceLayout *layout = surface_get_layout(surface);
    const SurfacePlane plane = surface_get_plane(surface, W218X_SURFACE_Y);
    uint8_t *out = planes[W218X_SURFACE_Y];
    uint32_t pixel_bytes = layout->pixel_bits / 8;

    for (uint32_t x = 0; x < count; x++) {
        SurfacePosition position = surface_rotate(surface->rotate, x, line);

        if (pixel_bytes) {
            plane_read_rotated_bytes(s, &plane, position, &out[x * pixel_bytes], pixel_bytes);
        } else {
            uint8_t nibble = plane_read_rotated_nibble(s, &plane, position);
            out[x / 2] = deposit32(out[x / 2], x % 2 * 4, 4, nibble);
        }
    }
    for (uint32_t x = 0; x < count && layout->chroma != CHROMA_NONE; x += PAIR_PIXELS)
        surface_read_rotated_chroma(s, surface, surface_rotate(surface->rotate, x, line), x / PAIR_PIXELS, planes);
}

static uint8_t expand_channel(uint32_t pixel, uint32_t shift, uint32_t bits) {
    uint32_t value = extract32(pixel, shift, bits) << (8 - bits);

    for (uint32_t filled = bits; filled < 8; filled *= 2)
        value |= value >> filled;
    return value;
}

/* Blue is in the low bits. */
static W218xColor expand_color(uint16_t pixel, uint32_t red_bits, uint32_t green_bits, uint32_t blue_bits) {
    return (W218xColor) {
        .red = expand_channel(pixel, green_bits + blue_bits, red_bits),
        .green = expand_channel(pixel, blue_bits, green_bits),
        .blue = expand_channel(pixel, 0, blue_bits),
        .low_bits = SHORT_CHANNEL_LOW_BITS,
    };
}

static uint16_t surface_get_raw_pixel(const SurfaceLayout *layout, const uint8_t *bytes, uint32_t x) {
    switch (layout->pixel_bits) {
        case 4:
            return extract32(bytes[x / 2], x % 2 * 4, 4);
        case 8:
            return bytes[x];
        default:
            return lduw_le_p(&bytes[x * 2]);
    }
}

static W218xColor decode_rgb(enum SurfaceFormat format, uint16_t pixel) {
    switch (format) {
        case FORMAT_4BPP: {
            uint8_t grey = expand_channel(pixel, 0, 4);
            return (W218xColor) { grey, grey, grey, SHORT_CHANNEL_LOW_BITS };
        }
        case FORMAT_8BPP:
            return (W218xColor) { pixel, pixel, pixel };
        case FORMAT_RGB332:
            return expand_color(pixel, 3, 3, 2);
        case FORMAT_ARGB4444:
            return expand_color(pixel, 4, 4, 4);
        case FORMAT_ARGB1555:
            return expand_color(pixel, 5, 5, 5);
        default:
            return expand_color(pixel, 5, 6, 5);
    }
}

static W218xColor decode_yuv(const SurfaceLayout *layout, uint8_t *planes[W218X_SURFACE_PLANES], uint32_t x) {
    const uint8_t *luma = planes[W218X_SURFACE_Y];
    uint32_t pair = x / PAIR_PIXELS;

    switch (layout->chroma) {
        case CHROMA_PACKED: {
            const uint8_t *bytes = &luma[pair * PACKED_PAIR_BYTES];
            return (W218xColor) {
                bytes[layout->y_offset + x % PAIR_PIXELS * 2], bytes[layout->u_offset], bytes[layout->v_offset]
            };
        }
        case CHROMA_INTERLEAVED: {
            const uint8_t *chroma = &planes[W218X_SURFACE_U][pair * 2];
            return (W218xColor) { luma[x], chroma[layout->u_offset], chroma[layout->v_offset] };
        }
        default:
            return (W218xColor) { luma[x], planes[W218X_SURFACE_U][pair], planes[W218X_SURFACE_V][pair] };
    }
}

static void swap_bytes(uint8_t *bytes, uint32_t size) {
    for (uint32_t i = 0; i < size; i += 2)
        stw_be_p(&bytes[i], lduw_le_p(&bytes[i]));
}

void w218x_surface_read_line(
    W218xState *s,
    const W218xSurface *surface,
    uint32_t line,
    uint32_t count,
    W218xColor *colors,
    uint16_t *raw_pixels
) {
    const SurfaceLayout *layout = surface_get_layout(surface);
    uint32_t size = w218x_surface_get_line_bytes(surface, ROUND_UP(count, PAIR_PIXELS));
    g_autofree uint8_t *bytes = g_malloc0(size * W218X_SURFACE_PLANES);
    uint8_t *planes[W218X_SURFACE_PLANES] = { bytes, &bytes[size], &bytes[size * 2] };

    if (surface->rotate) {
        surface_read_rotated_line(s, surface, line, count, planes);
    } else {
        surface_read_stream_line(s, surface, line, planes, size);
    }
    if (surface->swaps_bytes)
        swap_bytes(planes[W218X_SURFACE_Y], size);

    for (uint32_t x = 0; x < count; x++) {
        uint16_t raw_pixel = surface_get_raw_pixel(layout, planes[W218X_SURFACE_Y], x);
        W218xColor color = layout->chroma == CHROMA_NONE ?
            decode_rgb(surface->format, raw_pixel) :
            decode_yuv(layout, planes, x);
        if (surface->swaps_red_blue)
            color = (W218xColor) { color.blue, color.green, color.red, color.low_bits };
        colors[x] = color;
        if (raw_pixels)
            raw_pixels[x] = raw_pixel;
    }
}
