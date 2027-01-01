/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/irq.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "system/address-spaces.h"
#include "system/memory.h"

#include "firmware-jpeg.h"

#define JPEG_CONFIGURE_NS (50 * SCALE_US)
#define JPEG_BLOCK_NS (15 * SCALE_US)

#define JPEG_COMPONENTS 3
#define JPEG_STRIP_BUFFERS 2
#define JPEG_BLOCK_SIZE 8
#define JPEG_BLOCK_SAMPLES (JPEG_BLOCK_SIZE * JPEG_BLOCK_SIZE)
#define JPEG_BLOCK_BYTES (JPEG_BLOCK_SAMPLES * 2)

/* The cells of the shared memory. */
#define JPEG_PICTURE_DONE 0x000004
#define JPEG_STATUS 0x20000E
#define JPEG_LUMA_QUANTIZERS 0x203DB8
#define JPEG_CHROMA_QUANTIZERS 0x203E38
#define JPEG_COEFFICIENT_ADDRS 0x400200
#define JPEG_OUTPUT_ADDR 0x400250

enum JpegCommand {
    JPEG_COMMAND_NONE = 0x0000,
    JPEG_COMMAND_RESTART = 0x0002,
    JPEG_COMMAND_STOP = 0x0007,
    JPEG_COMMAND_CONFIGURE = 0x0500,
    JPEG_COMMAND_DECODE_STRIP = 0x0501,
};

enum JpegStatus {
    JPEG_STATUS_NONE = 0,
    JPEG_STATUS_READY = 1,
};

enum JpegFormat {
    JPEG_FORMAT_RGB888 = 1,
    JPEG_FORMAT_RGB565 = 3,
};

typedef struct JpegSampling JpegSampling;
typedef struct JpegStrip JpegStrip;

/* The number of luma blocks in a unit; a unit has one block of each chroma component. */
struct JpegSampling {
    uint32_t components;
    uint32_t horizontal;
    uint32_t vertical;
};

struct JpegStrip {
    uint32_t buffer;
    uint32_t output_addr;
    uint32_t unit_columns;
    uint32_t unit_rows;
    uint32_t decoded_unit_rows;
    const JpegSampling *sampling;
};

struct AdspJpegDecoder {
    QcomAdsp *dsp;
    QEMUTimer *timer;
    enum JpegCommand pending_command;
    int64_t step_end_ns;
    int64_t paused_step_ns;
    enum JpegFormat format;
    uint32_t width;
    /* The last strip has one row of units more than the others, so only it has this number of lines. */
    uint32_t last_strip_lines;
    JpegStrip strip;
    float basis[JPEG_BLOCK_SIZE][JPEG_BLOCK_SIZE];
};

static const JpegSampling JPEG_SAMPLINGS[] = {
    { 1, 1, 1 },
    { 3, 1, 1 },
    { 3, 2, 1 },
    { 3, 1, 2 },
    { 3, 2, 2 },
};

static const uint8_t JPEG_ZIGZAG[JPEG_BLOCK_SAMPLES] = {
    0, 1, 8, 16, 9, 2, 3, 10,
    17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63,
};

static void jpeg_transform_block(
    const AdspJpegDecoder *decoder,
    const float *coefficients,
    uint8_t *samples,
    size_t stride
) {
    float rows[JPEG_BLOCK_SAMPLES] = { 0 };

    for (size_t i = 0; i < JPEG_BLOCK_SAMPLES; i++) {
        float *row = &rows[i / JPEG_BLOCK_SIZE * JPEG_BLOCK_SIZE];

        if (coefficients[i] == 0)
            continue;
        for (size_t x = 0; x < JPEG_BLOCK_SIZE; x++)
            row[x] += coefficients[i] * decoder->basis[i % JPEG_BLOCK_SIZE][x];
    }
    for (size_t y = 0; y < JPEG_BLOCK_SIZE; y++) {
        float line[JPEG_BLOCK_SIZE] = { 0 };

        for (size_t v = 0; v < JPEG_BLOCK_SIZE; v++) {
            for (size_t x = 0; x < JPEG_BLOCK_SIZE; x++)
                line[x] += rows[v * JPEG_BLOCK_SIZE + x] * decoder->basis[v][y];
        }
        for (size_t x = 0; x < JPEG_BLOCK_SIZE; x++)
            samples[y * stride + x] = CLAMP(lrintf(line[x]) + 128, 0, UINT8_MAX);
    }
}

/* Returns the samples of the component in the next row of units. */
static uint8_t *jpeg_decode_component(
    AdspJpegDecoder *decoder,
    uint32_t component,
    uint32_t block_columns,
    uint32_t block_rows
) {
    uint32_t addr_cell = JPEG_COEFFICIENT_ADDRS + (decoder->strip.buffer * JPEG_COMPONENTS + component) * 4;
    uint32_t quantizers_cell = component ? JPEG_CHROMA_QUANTIZERS : JPEG_LUMA_QUANTIZERS;
    uint32_t block_count = block_columns * block_rows;
    uint32_t block_addr =
        adsp_read32(decoder->dsp, addr_cell) + decoder->strip.decoded_unit_rows * block_count * JPEG_BLOCK_BYTES;
    size_t stride = block_columns * JPEG_BLOCK_SIZE;
    uint8_t *samples = g_malloc(stride * block_rows * JPEG_BLOCK_SIZE);
    uint16_t quantizers[JPEG_BLOCK_SAMPLES];

    for (size_t i = 0; i < JPEG_BLOCK_SAMPLES; i++)
        quantizers[i] = adsp_read16(decoder->dsp, quantizers_cell + i * 2);
    for (uint32_t i = 0; i < block_count; i++) {
        uint8_t block[JPEG_BLOCK_BYTES];
        float coefficients[JPEG_BLOCK_SAMPLES];
        size_t first_line = i / block_columns * JPEG_BLOCK_SIZE;
        size_t first_column = i % block_columns * JPEG_BLOCK_SIZE;

        address_space_read(&address_space_memory, block_addr + i * JPEG_BLOCK_BYTES, MEMTXATTRS_UNSPECIFIED,
            block, sizeof(block));
        for (size_t j = 0; j < JPEG_BLOCK_SAMPLES; j++)
            coefficients[JPEG_ZIGZAG[j]] = (int16_t) lduw_le_p(block + j * 2) * quantizers[j];
        jpeg_transform_block(decoder, coefficients, samples + first_line * stride + first_column, stride);
    }
    return samples;
}

static size_t jpeg_get_pixel_bytes(const AdspJpegDecoder *decoder) {
    return decoder->format == JPEG_FORMAT_RGB565 ? 2 : 3;
}

static void jpeg_write_pixel(const AdspJpegDecoder *decoder, uint8_t *pixel, int luma, int cb, int cr) {
    uint8_t red = CLAMP(luma + lrintf(1.402f * cr), 0, UINT8_MAX);
    uint8_t green = CLAMP(luma - lrintf(0.344136f * cb + 0.714136f * cr), 0, UINT8_MAX);
    uint8_t blue = CLAMP(luma + lrintf(1.772f * cb), 0, UINT8_MAX);

    if (decoder->format == JPEG_FORMAT_RGB565) {
        stw_le_p(pixel, ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
    } else {
        pixel[0] = red;
        pixel[1] = green;
        pixel[2] = blue;
    }
}

static void jpeg_decode_unit_row(AdspJpegDecoder *decoder) {
    const JpegSampling *sampling = decoder->strip.sampling;
    uint32_t unit_columns = decoder->strip.unit_columns;
    uint32_t unit_lines = sampling->vertical * JPEG_BLOCK_SIZE;
    uint32_t first_line = decoder->strip.decoded_unit_rows * unit_lines;
    size_t luma_stride = unit_columns * sampling->horizontal * JPEG_BLOCK_SIZE;
    size_t chroma_stride = unit_columns * JPEG_BLOCK_SIZE;
    size_t pixel_bytes = jpeg_get_pixel_bytes(decoder);
    size_t line_bytes = decoder->width * pixel_bytes;
    g_autofree uint8_t *line = g_malloc(line_bytes);
    g_autofree uint8_t *luma =
        jpeg_decode_component(decoder, 0, unit_columns * sampling->horizontal, sampling->vertical);
    g_autofree uint8_t *cb = NULL;
    g_autofree uint8_t *cr = NULL;

    if (sampling->components == JPEG_COMPONENTS) {
        cb = jpeg_decode_component(decoder, 1, unit_columns, 1);
        cr = jpeg_decode_component(decoder, 2, unit_columns, 1);
    }
    for (uint32_t y = 0; y < unit_lines && first_line + y < decoder->last_strip_lines; y++) {
        for (uint32_t x = 0; x < decoder->width; x++) {
            size_t chroma_index = y / sampling->vertical * chroma_stride + x / sampling->horizontal;
            int cb_sample = cb ? cb[chroma_index] - 128 : 0;
            int cr_sample = cr ? cr[chroma_index] - 128 : 0;

            jpeg_write_pixel(decoder, line + x * pixel_bytes, luma[y * luma_stride + x], cb_sample, cr_sample);
        }
        address_space_write(&address_space_memory, decoder->strip.output_addr + (first_line + y) * line_bytes,
            MEMTXATTRS_UNSPECIFIED, line, line_bytes);
    }
    decoder->strip.decoded_unit_rows++;
}

static bool jpeg_is_last_strip(const AdspJpegDecoder *decoder) {
    return decoder->strip.unit_rows * decoder->strip.sampling->vertical * JPEG_BLOCK_SIZE >= decoder->last_strip_lines;
}

static int64_t jpeg_get_unit_row_ns(const AdspJpegDecoder *decoder) {
    const JpegSampling *sampling = decoder->strip.sampling;
    uint32_t unit_blocks = sampling->horizontal * sampling->vertical + sampling->components - 1;

    return (int64_t) decoder->strip.unit_columns * unit_blocks * JPEG_BLOCK_NS;
}

static void jpeg_schedule_step(AdspJpegDecoder *decoder, int64_t start_ns, int64_t duration_ns) {
    decoder->step_end_ns = start_ns + duration_ns;
    timer_mod_ns(decoder->timer, decoder->step_end_ns);
}

static void jpeg_configure(AdspJpegDecoder *decoder, const uint16_t *params) {
    decoder->format = params[0];
    decoder->width = params[2];
    decoder->last_strip_lines = params[3];
    if (decoder->format != JPEG_FORMAT_RGB888 && decoder->format != JPEG_FORMAT_RGB565)
        DEBUG_UNIMP(&decoder->dsp->dbg, "JPEG output format %d\n", decoder->format);
    decoder->pending_command = JPEG_COMMAND_CONFIGURE;
    jpeg_schedule_step(decoder, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), JPEG_CONFIGURE_NS);
}

static void jpeg_start_strip(AdspJpegDecoder *decoder, const uint16_t *params) {
    uint32_t buffer = params[0];
    uint32_t unit_count = params[2];
    uint32_t sampling_code = params[3];
    const JpegSampling *sampling;
    uint32_t unit_columns;

    if (!decoder->width || buffer >= JPEG_STRIP_BUFFERS) {
        DEBUG_UNIMP(&decoder->dsp->dbg, "JPEG strip in buffer %d, width %d\n", buffer, decoder->width);
        return;
    }
    if (!sampling_code || sampling_code > ARRAY_SIZE(JPEG_SAMPLINGS)) {
        DEBUG_UNIMP(&decoder->dsp->dbg, "JPEG sampling %d\n", sampling_code);
        return;
    }
    sampling = &JPEG_SAMPLINGS[sampling_code - 1];
    unit_columns = DIV_ROUND_UP(decoder->width, sampling->horizontal * JPEG_BLOCK_SIZE);
    if (unit_count < unit_columns) {
        DEBUG_UNIMP(&decoder->dsp->dbg, "JPEG strip of %d units\n", unit_count);
        return;
    }

    decoder->strip = (JpegStrip) {
        .buffer = buffer,
        .output_addr = adsp_read32(decoder->dsp, JPEG_OUTPUT_ADDR),
        .unit_columns = unit_columns,
        .unit_rows = unit_count / unit_columns,
        .sampling = sampling,
    };
    decoder->pending_command = JPEG_COMMAND_DECODE_STRIP;
    jpeg_schedule_step(decoder, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), jpeg_get_unit_row_ns(decoder));
}

static void jpeg_handle_timer(void *opaque) {
    AdspJpegDecoder *decoder = opaque;
    bool is_picture_done = false;

    if (decoder->pending_command == JPEG_COMMAND_DECODE_STRIP) {
        jpeg_decode_unit_row(decoder);
        if (decoder->strip.decoded_unit_rows < decoder->strip.unit_rows) {
            jpeg_schedule_step(decoder, decoder->step_end_ns, jpeg_get_unit_row_ns(decoder));
            return;
        }
        is_picture_done = jpeg_is_last_strip(decoder);
    }

    decoder->pending_command = JPEG_COMMAND_NONE;
    if (is_picture_done) {
        adsp_write16(decoder->dsp, JPEG_PICTURE_DONE, 1);
    } else {
        adsp_write16(decoder->dsp, JPEG_STATUS, JPEG_STATUS_READY);
    }
    qemu_irq_pulse(decoder->dsp->irqs[ADSP_IRQ_INT0]);
}

AdspJpegDecoder *adsp_jpeg_decoder_new(QcomAdsp *dsp) {
    AdspJpegDecoder *decoder = g_new0(AdspJpegDecoder, 1);

    decoder->dsp = dsp;
    decoder->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, jpeg_handle_timer, decoder);
    for (size_t u = 0; u < JPEG_BLOCK_SIZE; u++) {
        double scale = u ? 0.5 : 0.5 * M_SQRT1_2;

        for (size_t x = 0; x < JPEG_BLOCK_SIZE; x++)
            decoder->basis[u][x] = scale * cos((2 * x + 1) * u * M_PI / (2 * JPEG_BLOCK_SIZE));
    }
    return decoder;
}

void adsp_jpeg_decoder_free(AdspJpegDecoder *decoder) {
    timer_free(decoder->timer);
    g_free(decoder);
}

void adsp_jpeg_decoder_start(AdspJpegDecoder *decoder) {
    decoder->width = 0;
    adsp_write16(decoder->dsp, JPEG_PICTURE_DONE, 0);
    adsp_write16(decoder->dsp, JPEG_STATUS, JPEG_STATUS_NONE);
}

void adsp_jpeg_decoder_stop(AdspJpegDecoder *decoder) {
    timer_del(decoder->timer);
    decoder->pending_command = JPEG_COMMAND_NONE;
}

void adsp_jpeg_decoder_execute_command(AdspJpegDecoder *decoder, uint16_t command, const uint16_t *params) {
    switch (command) {
        case JPEG_COMMAND_RESTART:
        case JPEG_COMMAND_STOP:
            adsp_jpeg_decoder_stop(decoder);
            break;
        case JPEG_COMMAND_CONFIGURE:
            jpeg_configure(decoder, params);
            break;
        case JPEG_COMMAND_DECODE_STRIP:
            jpeg_start_strip(decoder, params);
            break;
        default:
            DEBUG_UNIMP(&decoder->dsp->dbg, "JPEG command %04X\n", command);
            break;
    }
}

void adsp_jpeg_decoder_pause(AdspJpegDecoder *decoder) {
    if (!timer_pending(decoder->timer))
        return;
    timer_del(decoder->timer);
    decoder->paused_step_ns = decoder->step_end_ns - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

void adsp_jpeg_decoder_resume(AdspJpegDecoder *decoder) {
    if (!decoder->pending_command || timer_pending(decoder->timer))
        return;
    jpeg_schedule_step(decoder, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), decoder->paused_step_ns);
}
