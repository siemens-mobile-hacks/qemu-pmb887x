/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/sensor/camera-bus.h"
#include "system/address-spaces.h"
#include "system/debug-channel.h"
#include "system/memory.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_CIF "ifx-cif"
OBJECT_DECLARE_SIMPLE_TYPE(IfxCif, IFX_CIF)

#define CIF_IRQ_COUNT           3
#define CIF_ID_VALUE            0xF052C000
#define CIF_CTRL_MASK           0xFFF
#define CIF_INPUT_CONFIG_MASK   0x7FF
#define CIF_ERR_SOURCES         (CIF_ERRIRQSM_INPUT_END | CIF_ERRIRQSM_OVERRUN | CIF_ERRIRQSM_UNK2)
#define CIF_END_ADDR_MASK       0x3FFFF
#define CIF_SCALE_FRACTION_BITS 22
#define CIF_MBL_LINES           16
#define CIF_LONG_MBL_LINES      32
#define CIF_MBL_BLOCK_PIXELS    16
#define CIF_BLANK_Y             0x10
#define CIF_BLANK_C             0x80
#define CIF_FULL_THROUGHPUT     (1U << 16)
#define CIF_THROUGHPUT_PCLK_FACTOR  3
#define CIF_BYTES_PER_PIXEL     2
#define CIF_YCBCR444_BYTES      4
#define CIF_SCALER_LINE_PIXELS  352
/* Measured at a 12 MHz PCLK and a 52 MHz bus clock: 160 columns keep up, 320 columns overrun. */
#define CIF_UNSCALED_PLANAR_PIXELS  160

typedef struct CifJob CifJob;
typedef struct CifColor CifColor;

struct CifColor {
    uint8_t y;
    uint8_t cb;
    uint8_t cr;
};

struct CifJob {
    CameraSignals signals;
    const uint8_t *data;
    int64_t start_ns;
    uint32_t mode;
    uint32_t format;
    uint32_t planes;
    bool is_y_only;
    bool has_lines;
    bool is_blank;
    bool is_chroma_swapped;
    bool is_luma_first;
    bool is_chroma_filtered;
    uint32_t buf_y;
    uint32_t buf_cb;
    uint32_t buf_cr;
    uint32_t buf_size;
    uint8_t pad;
    uint32_t win_x;
    uint32_t win_y;
    uint32_t win_w;
    uint32_t win_h;
    uint32_t hscale;
    uint32_t vscale;
    uint32_t out_width;
    uint32_t out_height;
    uint32_t valid_width;
    uint32_t lines_per_mbl;
    uint32_t written_lines;
    uint32_t throughput;
    bool has_overrun;
};

struct IfxCif {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    qemu_irq irqs[CIF_IRQ_COUNT];
    IfxClc clc;
    IfxSrb srb;
    IfxSrbExt errirq;
    CameraBus *camera;
    QEMUTimer *timer;
    uint32_t module_id;

    uint32_t unk10;
    uint32_t ctrl;
    uint32_t input_config;
    uint32_t buf_y;
    uint32_t buf_cb;
    uint32_t buf_cr;
    uint32_t buf_size;
    uint32_t out_width0;
    uint32_t out_width1;
    uint32_t hscale;
    uint32_t vscale;
    uint32_t pad;
    uint32_t win_x;
    uint32_t win_y;
    uint32_t win_w;
    uint32_t win_h;
    uint32_t end_addr;
    uint32_t line;

    bool has_source;
    CameraSignals source;
    const uint8_t *source_data;
    int64_t source_start_ns;

    bool is_busy;
    bool is_stop_requested;
    bool is_job_active;
    int64_t job_remaining_ns;
    int64_t clock_stop_ns;
    CifJob job;
    uint8_t *line_buffer;
    size_t line_buffer_size;
};

static void cif_set_mode(IfxCif *p, uint32_t mode) {
    p->ctrl = (p->ctrl & ~CIF_CTRL_MODE) | mode;
}

static bool cif_mode_writes(uint32_t mode) {
    return mode == CIF_CTRL_MODE_SINGLE || mode == CIF_CTRL_MODE_CONTINUOUS;
}

static int64_t cif_line_time_ns(const CifJob *job, uint32_t line) {
    uint64_t pclks = (uint64_t) line * job->signals.line_pclks;
    return job->start_ns + muldiv64(pclks, NANOSECONDS_PER_SECOND, job->signals.pclk_hz);
}

static uint32_t cif_source_line(const CifJob *job, uint32_t out_line) {
    return job->win_y + (uint32_t) (((uint64_t) out_line << CIF_SCALE_FRACTION_BITS) / job->vscale);
}

static uint32_t cif_source_column(const CifJob *job, uint32_t out_column) {
    return job->win_x + (uint32_t) (((uint64_t) out_column << CIF_SCALE_FRACTION_BITS) / job->hscale);
}

static int64_t cif_out_line_done_ns(const CifJob *job, uint32_t out_line) {
    return cif_line_time_ns(job, job->signals.first_active_line + cif_source_line(job, out_line) + 1);
}

static int64_t cif_frame_end_ns(const CifJob *job) {
    return cif_line_time_ns(job, job->signals.first_active_line + job->signals.active_lines);
}

static CifColor cif_sample(const CifJob *job, uint32_t out_x, uint32_t out_y) {
    if (job->is_blank || out_x >= job->valid_width)
        return (CifColor) { CIF_BLANK_Y, CIF_BLANK_C, CIF_BLANK_C };

    uint32_t width = job->signals.active_width;
    uint32_t line = MIN(cif_source_line(job, out_y), job->signals.active_lines - 1);
    uint32_t column = MIN(cif_source_column(job, out_x), width - 1);
    const uint8_t *row = &job->data[line * width * CIF_BYTES_PER_PIXEL];
    const uint8_t *pair = &row[(column & ~1U) * CIF_BYTES_PER_PIXEL];

    uint32_t y_index = job->is_luma_first ? 0 : 1;
    uint32_t c_index = job->is_luma_first ? 1 : 0;
    uint32_t cb_index = job->is_chroma_swapped ? c_index + 2 : c_index;
    uint32_t cr_index = job->is_chroma_swapped ? c_index : c_index + 2;
    CifColor color = {
        .y = pair[y_index + (column & 1) * 2],
        .cb = pair[cb_index],
        .cr = pair[cr_index],
    };
    if (job->is_chroma_filtered) {
        uint32_t next_column = MIN(cif_source_column(job, out_x + 2), width - 1);
        const uint8_t *next = &row[(next_column & ~1U) * CIF_BYTES_PER_PIXEL];
        color.cb = (3 * color.cb + next[cb_index]) / 4;
        color.cr = (3 * color.cr + next[cr_index]) / 4;
    }
    return color;
}

static void cif_write(IfxCif *p, uint32_t address, const uint8_t *data, uint32_t size) {
    CifJob *job = &p->job;
    uint64_t end = (uint64_t) job->buf_y + job->buf_size;

    if (address < job->buf_y || address >= end)
        return;
    size = MIN(size, end - address);
    size = (uint64_t) size * job->throughput / CIF_FULL_THROUGHPUT;
    if (size != 0)
        address_space_write(&address_space_memory, address, MEMTXATTRS_UNSPECIFIED, data, size);
}

static uint8_t *cif_get_line_buffer(IfxCif *p, size_t size) {
    if (p->line_buffer_size < size) {
        p->line_buffer = g_realloc(p->line_buffer, size);
        p->line_buffer_size = size;
    }
    return p->line_buffer;
}

static void cif_write_mbl420_pair(IfxCif *p, uint32_t pair) {
    CifJob *job = &p->job;
    uint32_t width = job->out_width;
    uint32_t pair_bytes = width * 3;
    uint32_t base = job->buf_y + pair * pair_bytes;
    uint8_t *data = cif_get_line_buffer(p, pair_bytes);
    uint32_t even = pair * 2;

    if (job->is_y_only) {
        for (uint32_t x = 0; x < width; x++) {
            data[x] = cif_sample(job, x, even).y;
            data[width + x] = cif_sample(job, x, even + 1).y;
        }
        cif_write(p, base, data, width * 2);
        return;
    }

    for (uint32_t x = 0; x < width; x++) {
        CifColor color = cif_sample(job, x, even);
        uint8_t *block_data = &data[width + (x / CIF_MBL_BLOCK_PIXELS) * CIF_MBL_BLOCK_PIXELS * 2];
        data[x] = color.y;
        block_data[x % CIF_MBL_BLOCK_PIXELS] = cif_sample(job, x, even + 1).y;
        if ((x & 1) == 0) {
            uint32_t chroma = (x % CIF_MBL_BLOCK_PIXELS) / 2;
            block_data[CIF_MBL_BLOCK_PIXELS + chroma] = color.cb;
            block_data[CIF_MBL_BLOCK_PIXELS * 3 / 2 + chroma] = color.cr;
        }
    }
    cif_write(p, base, data, pair_bytes);
}

static void cif_write_planar_line(IfxCif *p, uint32_t y) {
    CifJob *job = &p->job;
    uint32_t width = job->out_width;
    uint8_t *data = cif_get_line_buffer(p, width * 2);
    uint8_t *cb = &data[width];
    uint8_t *cr = &data[width + width / 2];

    for (uint32_t x = 0; x < width; x++) {
        CifColor color = cif_sample(job, x, y);
        data[x] = color.y;
        if ((y & 1) == 0 && (x & 1) == 0) {
            cb[x / 2] = color.cb;
            cr[x / 2] = color.cr;
        }
    }
    cif_write(p, job->buf_y + y * width, data, width);
    if ((y & 1) == 0) {
        uint32_t offset = (y / 2) * (width / 2);
        cif_write(p, job->buf_cb + offset, cb, width / 2);
        cif_write(p, job->buf_cr + offset, cr, width / 2);
    }
}

static void cif_write_packed_line(IfxCif *p, uint32_t y) {
    CifJob *job = &p->job;
    uint32_t width = job->out_width;
    bool is_ycbcr444 = job->format == CIF_CTRL_FORMAT_YCBCR444;
    bool has_chroma = job->format != CIF_CTRL_FORMAT_YCBYCR420 || (y & 1) != 0;
    uint32_t pixel_bytes = is_ycbcr444 ? CIF_YCBCR444_BYTES : CIF_BYTES_PER_PIXEL;
    uint8_t *data = cif_get_line_buffer(p, width * pixel_bytes);

    for (uint32_t x = 0; x < width; x++) {
        CifColor color = cif_sample(job, x, y);
        uint8_t *pixel = &data[x * pixel_bytes];
        if (is_ycbcr444) {
            pixel[0] = color.y;
            pixel[1] = color.cb;
            pixel[2] = color.cr;
            pixel[3] = job->pad;
        } else {
            pixel[0] = color.y;
            pixel[1] = has_chroma ? ((x & 1) ? color.cr : color.cb) : 0;
        }
    }
    cif_write(p, job->buf_y + y * width * pixel_bytes, data, width * pixel_bytes);
}

static void cif_write_lines(IfxCif *p, uint32_t last) {
    CifJob *job = &p->job;

    for (uint32_t y = job->written_lines; y < last; y++) {
        switch (job->format) {
            case CIF_CTRL_FORMAT_MBL420:
            case CIF_CTRL_FORMAT_UNK3:
                if ((y & 1) == 0)
                    cif_write_mbl420_pair(p, y / 2);
                break;

            case CIF_CTRL_FORMAT_PLANAR420:
            case CIF_CTRL_FORMAT_UNK5:
                cif_write_planar_line(p, y);
                break;

            case CIF_CTRL_FORMAT_YCBYCR422:
            case CIF_CTRL_FORMAT_YCBYCR420:
            case CIF_CTRL_FORMAT_YCBCR444:
                cif_write_packed_line(p, y);
                break;

            default:
                break;
        }
    }
    job->written_lines = MAX(job->written_lines, last);
}

static uint32_t cif_get_end_addr(const CifJob *job) {
    if (job->format == CIF_CTRL_FORMAT_NONE)
        return job->buf_y & CIF_END_ADDR_MASK;

    uint32_t pixel_bytes = job->format == CIF_CTRL_FORMAT_YCBCR444 ? CIF_YCBCR444_BYTES : CIF_BYTES_PER_PIXEL;
    return (job->buf_y + job->out_width * job->out_height * pixel_bytes - 1) & CIF_END_ADDR_MASK;
}

static bool cif_has_next_mbl(const CifJob *job) {
    return job->lines_per_mbl != 0 && job->written_lines + job->lines_per_mbl <= job->out_height;
}

static int64_t cif_next_event_ns(const CifJob *job) {
    if (cif_has_next_mbl(job))
        return cif_out_line_done_ns(job, job->written_lines + job->lines_per_mbl - 1);
    return cif_frame_end_ns(job);
}

static void cif_finish_job(IfxCif *p) {
    CifJob *job = &p->job;

    p->is_job_active = false;
    p->line = job->has_lines ? job->signals.active_lines : 1;
    if (cif_mode_writes(job->mode)) {
        cif_write_lines(p, job->out_height);
        p->end_addr = cif_get_end_addr(job);
        uint32_t sources = CIF_ERRIRQSM_INPUT_END;
        if (job->has_overrun)
            sources |= CIF_ERRIRQSM_OVERRUN;
        ifx_srb_ext_set_isr(&p->errirq, sources);
    }
    ifx_srb_set_isr(&p->srb, CIF_ISR_FRAME);

    if (job->mode == CIF_CTRL_MODE_SINGLE || p->is_stop_requested) {
        cif_set_mode(p, CIF_CTRL_MODE_STOP);
        p->is_busy = false;
        p->is_stop_requested = false;
    }
}

static void cif_timer_cb(void *opaque) {
    IfxCif *p = opaque;
    CifJob *job = &p->job;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (p->is_job_active) {
        int64_t event_ns = cif_next_event_ns(job);
        if (event_ns > now) {
            timer_mod(p->timer, event_ns);
            return;
        }

        if (cif_has_next_mbl(job)) {
            cif_write_lines(p, job->written_lines + job->lines_per_mbl);
            ifx_srb_set_isr(&p->srb, CIF_ISR_MBL);
        } else {
            cif_finish_job(p);
        }
    }
}

static uint32_t cif_get_lines_per_mbl(uint32_t format) {
    switch (format) {
        case CIF_CTRL_FORMAT_NONE:
            return 0;
        case CIF_CTRL_FORMAT_UNK3:
        case CIF_CTRL_FORMAT_UNK5:
            return CIF_LONG_MBL_LINES;
        default:
            return CIF_MBL_LINES;
    }
}

static bool cif_format_is_planar(uint32_t format) {
    return format == CIF_CTRL_FORMAT_PLANAR420 || format == CIF_CTRL_FORMAT_UNK5;
}

static bool cif_planes_match_format(uint32_t format, uint32_t planes) {
    if (cif_format_is_planar(format))
        return planes != CIF_CTRL_PLANES_ONE;
    return planes != CIF_CTRL_PLANES_THREE;
}

static void cif_latch_geometry(IfxCif *p, CifJob *job) {
    const CameraSignals *signals = &job->signals;
    bool is_windowed = (p->ctrl & CIF_CTRL_WIN_EN) != 0;
    bool is_scaled = (p->ctrl & CIF_CTRL_SCALE_EN) != 0;

    job->win_x = is_windowed ? p->win_x : 0;
    job->win_y = is_windowed ? p->win_y : 0;
    job->win_w = is_windowed ? p->win_w : signals->active_width;
    job->win_h = is_windowed ? p->win_h : signals->active_lines;
    job->hscale = is_scaled && p->hscale != 0 ? p->hscale : 1U << CIF_SCALE_FRACTION_BITS;
    job->vscale = is_scaled && p->vscale != 0 ? p->vscale : 1U << CIF_SCALE_FRACTION_BITS;
    job->out_width = p->out_width0;
    job->valid_width = is_scaled ? MIN(job->out_width, CIF_SCALER_LINE_PIXELS) : job->out_width;
    /* A partial last output line is still produced: 960 lines at VSCALE (32 << 22) / 960 give 32 lines. */
    job->out_height = DIV_ROUND_UP((uint64_t) job->win_h * job->vscale, 1U << CIF_SCALE_FRACTION_BITS);
}

static bool cif_sees_frame(IfxCif *p, const CameraSignals *signals) {
    bool is_vsync_high = (p->input_config & CIF_INPUT_CONFIG_VSYNC_POL) == CIF_INPUT_CONFIG_VSYNC_POL_HIGH;

    if ((p->input_config & CIF_INPUT_CONFIG_EN) == 0 || (p->unk10 & CIF_UNK10_INPUT_OFF) != 0)
        return false;
    if (ifx_clc_get_hz(&p->clc) == 0)
        return false;
    return is_vsync_high == signals->is_vsync_high;
}

static void cif_start_job(IfxCif *p, int64_t start_ns) {
    CifJob *job = &p->job;
    uint32_t input_mode = p->input_config & CIF_INPUT_CONFIG_MODE;
    bool is_sync_on_pclk = (p->input_config & CIF_INPUT_CONFIG_SYNC_PCLK) != 0;
    if (is_sync_on_pclk && p->source.is_pclk_gated) {
        p->line = 1;
        return;
    }

    uint32_t mode = p->ctrl & CIF_CTRL_MODE;
    uint32_t format = p->ctrl & CIF_CTRL_FORMAT;
    uint32_t planes = p->ctrl & CIF_CTRL_PLANES;
    bool has_output = cif_mode_writes(mode) && input_mode == CIF_INPUT_CONFIG_MODE_YUV;
    uint32_t output_format = has_output ? format : CIF_CTRL_FORMAT_NONE;
    bool is_href_low = (p->input_config & CIF_INPUT_CONFIG_HREF_POL) == CIF_INPUT_CONFIG_HREF_POL_LOW;
    uint32_t order = p->input_config & CIF_INPUT_CONFIG_ORDER;
    bool is_luma_swapped = (p->input_config & CIF_INPUT_CONFIG_SWAP_C_Y) != 0;
    uint32_t clock_hz = ifx_clc_get_hz(&p->clc);
    uint64_t pclk_hz = p->source.pclk_hz;

    *job = (CifJob) {
        .signals = p->source,
        .data = p->source_data,
        .start_ns = start_ns,
        .mode = mode,
        .format = output_format,
        .planes = planes,
        .is_y_only = (p->ctrl & CIF_CTRL_Y_ONLY) != 0,
        .has_lines = input_mode != 0,
        .is_blank = is_href_low != p->source.is_href_low,
        .is_chroma_swapped = order == CIF_INPUT_CONFIG_ORDER_CRYCBY,
        .is_luma_first = (order == CIF_INPUT_CONFIG_ORDER_YCBYCR) != is_luma_swapped,
        .is_chroma_filtered = (p->input_config & CIF_INPUT_CONFIG_CHROMA_FLT) != 0,
        .buf_y = p->buf_y,
        .buf_cb = p->buf_cb,
        .buf_cr = p->buf_cr,
        .buf_size = p->buf_size,
        .pad = (p->pad & CIF_PAD_VALUE) >> CIF_PAD_VALUE_SHIFT,
        .lines_per_mbl = cif_get_lines_per_mbl(output_format),
        .throughput = clock_hz >= pclk_hz ? CIF_FULL_THROUGHPUT :
            muldiv64(clock_hz, CIF_FULL_THROUGHPUT, pclk_hz * CIF_THROUGHPUT_PCLK_FACTOR),
    };
    cif_latch_geometry(p, job);

    uint32_t scaled_width = ((uint64_t) job->win_w * job->hscale) >> CIF_SCALE_FRACTION_BITS;
    bool is_line_too_long = job->out_width < scaled_width;
    bool is_unscaled_planar = cif_format_is_planar(format) && (p->ctrl & CIF_CTRL_SCALE_EN) == 0;
    bool is_too_fast = is_unscaled_planar && job->out_width > CIF_UNSCALED_PLANAR_PIXELS;
    job->has_overrun = input_mode == 0 || is_line_too_long || is_too_fast || !cif_planes_match_format(format, planes);

    p->is_job_active = true;
    timer_mod(p->timer, cif_next_event_ns(job));
}

static void cif_handle_frame(void *opaque, const CameraFrame *frame) {
    IfxCif *p = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    p->has_source = true;
    p->source = frame->signals;
    p->source_data = frame->data;
    p->source_start_ns = now;
    if (p->is_job_active) {
        p->job.signals = frame->signals;
        p->job.data = frame->data;
    }
    if (p->is_busy && !p->is_job_active && cif_sees_frame(p, &frame->signals))
        cif_start_job(p, now);
}

static void cif_handle_source_stop(void *opaque) {
    IfxCif *p = opaque;

    p->has_source = false;
    p->is_job_active = false;
    p->job_remaining_ns = 0;
    timer_del(p->timer);
}

static void cif_handle_clock(void *opaque) {
    IfxCif *p = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (ifx_clc_get_hz(&p->clc) == 0) {
        p->clock_stop_ns = now;
        ifx_clc_pause_timer(p->timer, &p->job_remaining_ns);
    } else if (ifx_clc_resume_timer(p->timer, &p->job_remaining_ns)) {
        p->job.start_ns += now - p->clock_stop_ns;
    }
}

static const CameraReceiverOps cif_camera_ops = {
    .frame = cif_handle_frame,
    .stop = cif_handle_source_stop,
};

static void cif_write_ctrl(IfxCif *p, uint32_t value) {
    p->ctrl = value & CIF_CTRL_MASK;
    if ((p->ctrl & CIF_CTRL_MODE) == CIF_CTRL_MODE_STOP) {
        if (p->is_job_active) {
            p->is_stop_requested = true;
        } else {
            p->is_busy = false;
        }
        return;
    }
    p->is_busy = true;
    p->is_stop_requested = false;
}

static uint32_t cif_get_line(IfxCif *p) {
    CifJob *job = &p->job;
    if (!p->is_job_active)
        return p->line;
    if (!job->has_lines)
        return 1;

    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - job->start_ns;
    uint64_t pclks = muldiv64(MAX(elapsed_ns, 0), job->signals.pclk_hz, NANOSECONDS_PER_SECOND);
    uint64_t line = pclks / job->signals.line_pclks;
    if (line < job->signals.first_active_line)
        return 0;
    return MIN(line - job->signals.first_active_line + 1, job->signals.active_lines);
}

static uint32_t cif_get_input_pins(IfxCif *p) {
    if ((p->unk10 & CIF_UNK10_INPUT_OFF) != 0 || !p->has_source)
        return 0;

    const CameraSignals *signals = &p->source;
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->source_start_ns;
    uint64_t pclks = muldiv64(MAX(elapsed_ns, 0), signals->pclk_hz, NANOSECONDS_PER_SECOND);
    uint64_t line = (pclks / signals->line_pclks) % signals->frame_lines;
    uint64_t column = pclks % signals->line_pclks;
    uint32_t pins = (pclks & 1) ? CIF_INPUT_PINS_PCLK : 0;
    uint32_t line_bytes = signals->active_width * CIF_BYTES_PER_PIXEL;
    bool is_active_line = line >= signals->first_active_line &&
        line < signals->first_active_line + signals->active_lines;

    if (is_active_line && column < line_bytes)
        pins |= p->source_data[(line - signals->first_active_line) * line_bytes + column];
    return pins;
}

static MemTxResult cif_io_read(void *opaque, hwaddr haddr, uint64_t *data, unsigned size, MemTxAttrs _attrs) {
    IfxCif *p = opaque;
    uint64_t value = 0;

    switch (haddr) {
        case CIF_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case CIF_ID:
            value = p->module_id;
            break;

        case CIF_UNK10:
            value = p->unk10;
            break;

        case CIF_INPUT_PINS:
            value = cif_get_input_pins(p);
            break;

        case CIF_CTRL:
            value = p->ctrl;
            break;

        case CIF_INPUT_CONFIG:
            value = p->input_config;
            break;

        case CIF_STAT:
            value = cif_get_line(p) | (p->is_busy ? CIF_STAT_BUSY : 0);
            break;

        case CIF_BUF_Y:
            value = p->buf_y;
            break;

        case CIF_BUF_CB:
            value = p->buf_cb;
            break;

        case CIF_BUF_CR:
            value = p->buf_cr;
            break;

        case CIF_BUF_SIZE:
            value = p->buf_size;
            break;

        case CIF_OUT_WIDTH0:
            value = p->out_width0;
            break;

        case CIF_END_ADDR:
            value = p->end_addr;
            break;

        case CIF_HSCALE:
            value = p->hscale;
            break;

        case CIF_VSCALE:
            value = p->vscale;
            break;

        case CIF_PAD:
            value = p->pad;
            break;

        case CIF_OUT_WIDTH1:
            value = p->out_width1;
            break;

        case CIF_WIN_X:
            value = p->win_x;
            break;

        case CIF_WIN_Y:
            value = p->win_y;
            break;

        case CIF_WIN_W:
            value = p->win_w;
            break;

        case CIF_WIN_H:
            value = p->win_h;
            break;

        case CIF_ERRIRQSM:
            value = ifx_srb_ext_get_imsc(&p->errirq);
            break;

        case CIF_ERRIRQSS:
            value = ifx_srb_ext_get_ris(&p->errirq);
            break;

        case CIF_ERRIRQSC:
        case CIF_ICR:
        case CIF_ISR:
            break;

        case CIF_RIS:
            value = ifx_srb_get_ris(&p->srb);
            break;

        case CIF_IMSC:
            value = ifx_srb_get_imsc(&p->srb);
            break;

        case CIF_MIS:
            value = ifx_srb_get_mis(&p->srb);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "read of unmapped offset %02"PRIX64"\n", haddr);
            *data = 0;
            return MEMTX_DECODE_ERROR;
    }

    *data = value;
    return MEMTX_OK;
}

static MemTxResult cif_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size, MemTxAttrs _attrs) {
    IfxCif *p = opaque;

    switch (haddr) {
        case CIF_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case CIF_UNK10:
            p->unk10 = value & CIF_UNK10_INPUT_OFF;
            break;

        case CIF_INPUT_PINS:
            break;

        case CIF_CTRL:
            cif_write_ctrl(p, value);
            break;

        case CIF_INPUT_CONFIG:
            p->input_config = value & CIF_INPUT_CONFIG_MASK;
            break;

        case CIF_BUF_Y:
            p->buf_y = value;
            break;

        case CIF_BUF_CB:
            p->buf_cb = value;
            break;

        case CIF_BUF_CR:
            p->buf_cr = value;
            break;

        case CIF_BUF_SIZE:
            p->buf_size = value;
            break;

        case CIF_OUT_WIDTH0:
            p->out_width0 = value;
            break;

        case CIF_HSCALE:
            p->hscale = value;
            break;

        case CIF_VSCALE:
            p->vscale = value;
            break;

        case CIF_PAD:
            p->pad = value & CIF_PAD_VALUE;
            break;

        case CIF_OUT_WIDTH1:
            p->out_width1 = value;
            break;

        case CIF_WIN_X:
            p->win_x = value;
            break;

        case CIF_WIN_Y:
            p->win_y = value;
            break;

        case CIF_WIN_W:
            p->win_w = value;
            break;

        case CIF_WIN_H:
            p->win_h = value;
            break;

        case CIF_ERRIRQSM:
            ifx_srb_ext_set_imsc(&p->errirq, value & CIF_ERR_SOURCES);
            break;

        case CIF_ERRIRQSC:
            ifx_srb_ext_set_icr(&p->errirq, value & CIF_ERR_SOURCES);
            break;

        case CIF_IMSC:
            ifx_srb_set_imsc(&p->srb, value & (CIF_IMSC_MBL | CIF_IMSC_FRAME | CIF_IMSC_ERR));
            break;

        case CIF_MIS:
            break;

        case CIF_ICR:
            ifx_srb_set_icr(&p->srb, value);
            break;

        case CIF_ISR:
            ifx_srb_set_isr(&p->srb, value & (CIF_ISR_MBL | CIF_ISR_FRAME | CIF_ISR_ERR));
            break;

        case CIF_ID:
        case CIF_STAT:
            break;

        case CIF_END_ADDR:
        case CIF_ERRIRQSS:
        case CIF_RIS:
            DEBUG_GUEST_ERROR(&p->dbg, "write of read-only %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            return MEMTX_DECODE_ERROR;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "write of unmapped offset %02"PRIX64"\n", haddr);
            return MEMTX_DECODE_ERROR;
    }
    return MEMTX_OK;
}

static const MemoryRegionOps cif_io_ops = {
    .read_with_attrs = cif_io_read,
    .write_with_attrs = cif_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void cif_handle_pin(void *_opaque, int _n, int _level) {
}

static void cif_init_pins(IfxCif *p, DeviceState *dev) {
    static const char *const lines[CAMERA_SIGNALS] = {
        "PCLK", "HSYNC", "VSYNC", "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
    };
    const char *roles[CAMERA_PINS] = { NULL };

    for (int i = 0; i < CAMERA_SIGNALS; i++) {
        qdev_init_gpio_in_named(dev, cif_handle_pin, lines[i], 1);
        roles[CAMERA_PIN_RECEIVER + i] = lines[i];
    }
    pin_group_add_bus(dev, "CAMERA", &camera_pin_protocol, roles, BUS(p->camera));
}

static void cif_init(Object *obj) {
    IfxCif *p = IFX_CIF(obj);
    DeviceState *dev = DEVICE(obj);

    ifx_clc_init(&p->clc, dev);
    ifx_clc_set_callback(&p->clc, cif_handle_clock, p);
    ifx_clc_set_flags(&p->clc, IFX_CLC_GATE_ON_RMC | IFX_CLC_ABORT_READ_WHEN_OFF);
    memory_region_init_io(&p->mmio, obj, &cif_io_ops, p, TYPE_IFX_CIF, CIF_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < CIF_IRQ_COUNT; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irqs[i]);
    p->camera = camera_bus_init(dev, "CAMERA", &cif_camera_ops, p);
    cif_init_pins(p, dev);
}

static void cif_reset(DeviceState *dev) {
    IfxCif *p = IFX_CIF(dev);

    timer_del(p->timer);
    p->job_remaining_ns = 0;
    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    /* Power-on CLC reads DISR | DISS, unlike a later write of DISR with RMC = 0. */
    p->clc.value |= MOD_CLC_DISS;
    ifx_srb_reset(&p->srb);
    ifx_srb_ext_reset(&p->errirq);
    ifx_srb_ext_set_imsc(&p->errirq, CIF_ERR_SOURCES);
    p->unk10 = 0;
    p->ctrl = 0;
    p->input_config = CIF_INPUT_CONFIG_HREF_POL_LOW | CIF_INPUT_CONFIG_VSYNC_POL_HIGH | CIF_INPUT_CONFIG_MODE_YUV;
    p->buf_y = 0;
    p->buf_cb = 0;
    p->buf_cr = 0;
    p->buf_size = 0;
    p->out_width0 = 0;
    p->out_width1 = 0;
    p->hscale = 0;
    p->vscale = 0;
    p->pad = 0;
    p->win_x = 0;
    p->win_y = 0;
    p->win_w = 0;
    p->win_h = 0;
    p->end_addr = 0;
    p->line = 0;
    p->is_busy = false;
    p->is_stop_requested = false;
    p->is_job_active = false;
}

static void cif_realize(DeviceState *dev, Error **errp) {
    IfxCif *p = IFX_CIF(dev);

    g_assert((p->module_id & ~MOD_ID_REV) == CIF_ID_VALUE);
    ifx_srb_init(&p->srb, p->irqs, CIF_IRQ_COUNT);
    ifx_srb_ext_init(&p->errirq, &p->srb, CIF_ISR_ERR);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, cif_timer_cb, p);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_cif_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, CIF_CLC);
}

static const Property cif_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxCif, module_id, CIF_ID_VALUE),
};

static void cif_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, cif_properties);
    device_class_set_legacy_reset(dc, cif_reset);
    dc->realize = cif_realize;
}

static const TypeInfo cif_info = {
    .name = TYPE_IFX_CIF,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(IfxCif),
    .instance_init = cif_init,
    .class_init = cif_class_init,
};

static void cif_register_types(void) {
    type_register_static(&cif_info);
}
type_init(cif_register_types)
