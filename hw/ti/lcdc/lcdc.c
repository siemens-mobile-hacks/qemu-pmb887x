/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/lcd/rgb-bus.h"
#include "hw/ti/dma.h"
#include "hw/ti/tipb.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_LCDC "ti-lcdc"
OBJECT_DECLARE_SIMPLE_TYPE(TiLcdc, TI_LCDC)

#define LCDC_PALETTE_ENTRIES 256
#define LCDC_PALETTE_SMALL_ENTRIES 16
#define LCDC_PALETTE_COLOR 0x0FFF
#define LCDC_PALETTE_BPP_SHIFT 12
#define LCDC_PALETTE_BPP_WIDTH 3
#define LCDC_MIN_PCD 2
/* SPRU675 section 8.2: the bottom four bits of PPL are not used and always read 1. */
#define LCDC_PPL_FIXED_BITS 0xF

/* SPRU675 Table 2: bits 14:12 of palette entry 0 select the pixel size; 1xx selects 12 or 16 BPP. */
enum LcdcBpp {
    LCDC_BPP_2 = 1,
    LCDC_BPP_4 = 2,
    LCDC_BPP_8 = 3,
};

/*
 * SPRU675 section 8.3: a frame is VSW + 1 sync lines, VBP back porch lines, LPP + 1 active lines, VFP lines.
 * The controller fetches each active line from the LCD DMA channel as the line starts.
 */
enum LcdcPhase {
    LCDC_PHASE_SYNC,
    LCDC_PHASE_LINE,
    LCDC_PHASE_FRONT_PORCH,
};

typedef struct LcdcFrame LcdcFrame;

/* The timing of the current frame, latched at its VSYNC. */
struct LcdcFrame {
    uint32_t width;
    uint32_t height;
    uint64_t line_ticks;
    uint32_t sync_lines;
    uint32_t back_porch_lines;
    uint32_t front_porch_lines;
};

struct TiLcdc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq irq;
    QEMUTimer timer;
    TiDma *dma;
    RgbSourcePort lcd;

    uint32_t control;
    uint32_t timing0;
    uint32_t timing1;
    uint32_t timing2;
    uint32_t status;
    uint32_t subpanel;

    uint16_t palette[LCDC_PALETTE_ENTRIES];
    bool is_palette_loaded;
    bool is_running;
    enum LcdcPhase phase;
    uint32_t line;
    int64_t frame_start_ns;
    uint64_t frame_elapsed_ticks;
    LcdcFrame frame;
    uint16_t *data;
    uint16_t *pixels;
};

static uint32_t lcdc_get_plm(TiLcdc *p) {
    return p->control & LCDC_LcdControl_PLM;
}

static void lcdc_update_irq(TiLcdc *p) {
    bool is_done = (p->status & LCDC_LcdStatus_Done) && (p->control & LCDC_LcdControl_DoneMask);
    bool is_loaded = (p->status & LCDC_LcdStatus_PL) && (p->control & LCDC_LcdControl_LoadMask);
    bool is_error = p->status & (LCDC_LcdStatus_Sync | LCDC_LcdStatus_ABC | LCDC_LcdStatus_FUF);

    qemu_set_irq(p->irq, is_done || is_loaded || is_error);
}

static enum LcdcBpp lcdc_get_bpp(TiLcdc *p) {
    return extract32(p->palette[0], LCDC_PALETTE_BPP_SHIFT, LCDC_PALETTE_BPP_WIDTH);
}

static unsigned lcdc_get_bits_per_pixel(enum LcdcBpp bpp) {
    switch (bpp) {
        case LCDC_BPP_2:
            return 2;
        case LCDC_BPP_4:
            return 4;
        case LCDC_BPP_8:
            return 8;
        default:
            return 16;
    }
}

/* SPRU675 section 3: the frame buffer starts with 16 palette entries, 256 in the 8 BPP mode. */
static void lcdc_load_palette(TiLcdc *p) {
    ti_dma_lcd_read(p->dma, p->palette, 1);
    size_t entries = lcdc_get_bpp(p) == LCDC_BPP_8 ? LCDC_PALETTE_ENTRIES : LCDC_PALETTE_SMALL_ENTRIES;
    ti_dma_lcd_read(p->dma, &p->palette[1], entries - 1);

    /* SPRZ016F LCD_1: in palette and data loading mode the interrupt comes without LcdStatus.PL. */
    if (lcdc_get_plm(p) == LCDC_LcdControl_PLM_PALETTE_AND_DATA) {
        if (p->control & LCDC_LcdControl_LoadMask)
            qemu_irq_pulse(p->irq);
        lcdc_update_irq(p);
        return;
    }
    p->is_palette_loaded = true;
    p->status |= LCDC_LcdStatus_PL;
    lcdc_update_irq(p);
}

/*
 * SPRU675 Table 11: in TFT mode 1, 2, 4 and 8 BPP entries go right aligned on LCD.P[11:0], or with TFT_MAP
 * converted to 5-6-5 as R3 R2 R1 R0 R3 G3 G2 G1 G0 G3 G2 B3 B2 B1 B0 B3.
 */
static uint16_t lcdc_map_palette_color(TiLcdc *p, uint8_t index) {
    uint16_t color = p->palette[index] & LCDC_PALETTE_COLOR;

    if (!(p->control & LCDC_LcdControl_TFT_MAP))
        return color;

    uint16_t r = extract32(color, 8, 4);
    uint16_t g = extract32(color, 4, 4);
    uint16_t b = extract32(color, 0, 4);
    return (((r << 1) | (r >> 3)) << 11) | (((g << 2) | (g >> 2)) << 5) | ((b << 1) | (b >> 3));
}

/*
 * SPRU675 Figures 5-9: the pixels of a word sit in its bytes in address order, the first pixel of a byte in its
 * most significant bits; 12 and 16 BPP pixels bypass the palette.
 */
static void lcdc_convert_pixels(TiLcdc *p, size_t count) {
    unsigned bits = lcdc_get_bits_per_pixel(lcdc_get_bpp(p));

    if (bits == 16) {
        memcpy(p->pixels, p->data, count * sizeof(uint16_t));
        return;
    }

    unsigned per_byte = 8 / bits;
    for (size_t i = 0; i < count; i++) {
        size_t byte = i / per_byte;
        unsigned shift = (byte % 2) * 8 + 8 - bits * (i % per_byte + 1);
        p->pixels[i] = lcdc_map_palette_color(p, extract32(p->data[byte / 2], shift, bits));
    }
}

static size_t lcdc_get_line_words(TiLcdc *p) {
    return p->frame.width * lcdc_get_bits_per_pixel(lcdc_get_bpp(p)) / 16;
}

/* SPRU675 section 3: the DMA reads the pixels of the frame after the palette, line by line. */
static void lcdc_fetch_line(TiLcdc *p) {
    size_t words = lcdc_get_line_words(p);
    ti_dma_lcd_read(p->dma, &p->data[p->line * words], words);
}

static void lcdc_output_frame(TiLcdc *p) {
    if (!(p->control & LCDC_LcdControl_LCDTFT))
        return;

    lcdc_convert_pixels(p, (size_t) p->frame.width * p->frame.height);
    RgbFrame frame = { .width = p->frame.width, .height = p->frame.height, .data = p->pixels };
    rgb_source_send_frame(&p->lcd, &frame);
}

static void lcdc_latch_frame(TiLcdc *p) {
    uint32_t t0 = p->timing0;
    uint32_t t1 = p->timing1;
    uint32_t width = (extract32(t0, LCDC_LcdTiming0_PPL_SHIFT, 10) | LCDC_PPL_FIXED_BITS) + 1;
    uint32_t line_pclks = width + (extract32(t0, LCDC_LcdTiming0_HSW_SHIFT, 6) + 1) +
        (extract32(t0, LCDC_LcdTiming0_HFP_SHIFT, 8) + 1) + (extract32(t0, LCDC_LcdTiming0_HBP_SHIFT, 8) + 1);
    uint32_t pcd = MAX(extract32(p->timing2, LCDC_LcdTiming2_PCD_SHIFT, 8), LCDC_MIN_PCD);

    p->frame = (LcdcFrame) {
        .width = width,
        .height = extract32(t1, LCDC_LcdTiming1_LPP_SHIFT, 10) + 1,
        .line_ticks = (uint64_t) line_pclks * pcd,
        .sync_lines = extract32(t1, LCDC_LcdTiming1_VSW_SHIFT, 6) + 1,
        .back_porch_lines = extract32(t1, LCDC_LcdTiming1_VBP_SHIFT, 8),
        .front_porch_lines = extract32(t1, LCDC_LcdTiming1_VFP_SHIFT, 8),
    };

    size_t pixels = (size_t) p->frame.width * p->frame.height;
    p->data = g_renew(uint16_t, p->data, pixels);
    p->pixels = g_renew(uint16_t, p->pixels, pixels);
}

/* The line of the frame at which the event of the current phase comes. */
static uint32_t lcdc_get_event_line(TiLcdc *p) {
    uint32_t active_start = p->frame.sync_lines + p->frame.back_porch_lines;

    switch (p->phase) {
        case LCDC_PHASE_SYNC:
            return p->frame.sync_lines;
        case LCDC_PHASE_LINE:
            return active_start + p->line;
        case LCDC_PHASE_FRONT_PORCH:
            return active_start + p->frame.height + p->frame.front_porch_lines;
    }
    g_assert_not_reached();
}

static int64_t lcdc_get_event_ns(TiLcdc *p) {
    uint64_t ticks = p->frame.line_ticks * lcdc_get_event_line(p);
    return p->frame_start_ns + clock_ticks_to_ns(p->clk, ticks);
}

static void lcdc_schedule(TiLcdc *p, enum LcdcPhase phase, uint32_t line) {
    p->phase = phase;
    p->line = line;
    timer_mod(&p->timer, lcdc_get_event_ns(p));
}

/* With LCD_CK stopped the frame waits at its start for the clock. */
static void lcdc_start_frame(TiLcdc *p, int64_t now_ns) {
    lcdc_latch_frame(p);
    p->frame_start_ns = now_ns;
    p->frame_elapsed_ticks = 0;
    p->phase = LCDC_PHASE_SYNC;
    p->line = 0;
    if (clock_get_hz(p->clk))
        timer_mod(&p->timer, lcdc_get_event_ns(p));
}

/* SPRU675 section 8.1: with LCDEN cleared the controller completes the current frame, then sets Done. */
static void lcdc_finish_frame(TiLcdc *p, int64_t end_ns) {
    if (p->control & LCDC_LcdControl_LCDEN) {
        lcdc_start_frame(p, end_ns);
        return;
    }
    p->is_running = false;
    p->status |= LCDC_LcdStatus_Done;
    lcdc_update_irq(p);
}

/* In palette loading mode the palette loads once after enabling, in palette and data loading mode every frame. */
static bool lcdc_is_palette_due(TiLcdc *p) {
    switch (lcdc_get_plm(p)) {
        case LCDC_LcdControl_PLM_PALETTE_AND_DATA:
            return true;
        case LCDC_LcdControl_PLM_PALETTE:
            return !p->is_palette_loaded;
        default:
            return false;
    }
}

/* In palette loading mode the frame carries no pixel data. */
static void lcdc_handle_line(TiLcdc *p) {
    if (lcdc_get_plm(p) == LCDC_LcdControl_PLM_PALETTE) {
        lcdc_schedule(p, LCDC_PHASE_FRONT_PORCH, 0);
        return;
    }
    if (p->line == p->frame.height) {
        lcdc_output_frame(p);
        lcdc_schedule(p, LCDC_PHASE_FRONT_PORCH, 0);
        return;
    }
    lcdc_fetch_line(p);
    lcdc_schedule(p, LCDC_PHASE_LINE, p->line + 1);
}

static void lcdc_handle_timer(void *opaque) {
    TiLcdc *p = opaque;

    switch (p->phase) {
        case LCDC_PHASE_SYNC:
            if (lcdc_is_palette_due(p))
                lcdc_load_palette(p);
            lcdc_schedule(p, LCDC_PHASE_LINE, 0);
            break;
        case LCDC_PHASE_LINE:
            lcdc_handle_line(p);
            break;
        case LCDC_PHASE_FRONT_PORCH:
            lcdc_finish_frame(p, lcdc_get_event_ns(p));
            break;
    }
}

/* SPRU678A Table 11: a stopped LCD_CK holds the controller in its state; the frame goes on when the clock returns. */
static void lcdc_clock_update(void *opaque, ClockEvent event) {
    TiLcdc *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!p->is_running || !clock_get_hz(p->clk))
        return;
    if (event == ClockPreUpdate) {
        p->frame_elapsed_ticks = clock_ns_to_ticks(p->clk, now_ns - p->frame_start_ns);
        timer_del(&p->timer);
        return;
    }
    p->frame_start_ns = now_ns - clock_ticks_to_ns(p->clk, p->frame_elapsed_ticks);
    timer_mod(&p->timer, lcdc_get_event_ns(p));
}

/*
 * SPRU675 Table 22: enabling the controller clears Done and starts the LCD DMA at the top of the frame buffer;
 * disabling it clears FUF and Sync, and PL, which Linux omapfb relies on outside palette loading mode.
 */
static void lcdc_write_control(TiLcdc *p, uint32_t value) {
    bool is_enabling = !(p->control & LCDC_LcdControl_LCDEN) && (value & LCDC_LcdControl_LCDEN);
    bool is_disabling = (p->control & LCDC_LcdControl_LCDEN) && !(value & LCDC_LcdControl_LCDEN);

    p->control = value;
    if (is_disabling) {
        p->status &= ~(LCDC_LcdStatus_PL | LCDC_LcdStatus_FUF | LCDC_LcdStatus_Sync);
        p->is_palette_loaded = false;
    }
    if (is_enabling) {
        p->status &= ~LCDC_LcdStatus_Done;
        if (!p->is_running) {
            p->is_running = true;
            ti_dma_lcd_start(p->dma);
            lcdc_start_frame(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        }
    }
    lcdc_update_irq(p);
}

static uint64_t lcdc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiLcdc *p = opaque;

    switch (addr) {
        case LCDC_LcdControl:
            return p->control;
        case LCDC_LcdTiming0:
            return p->timing0 | (LCDC_PPL_FIXED_BITS << LCDC_LcdTiming0_PPL_SHIFT);
        case LCDC_LcdTiming1:
            return p->timing1;
        case LCDC_LcdTiming2:
            return p->timing2;
        case LCDC_LcdStatus:
            return p->status;
        case LCDC_LcdSubpanel:
            return p->subpanel;
        default:
            return 0;
    }
}

static void lcdc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiLcdc *p = opaque;

    switch (addr) {
        case LCDC_LcdControl:
            lcdc_write_control(p, value);
            break;
        case LCDC_LcdTiming0:
            p->timing0 = value;
            break;
        case LCDC_LcdTiming1:
            p->timing1 = value;
            break;
        case LCDC_LcdTiming2:
            p->timing2 = value;
            break;
        case LCDC_LcdStatus:
            /* SPRU675 Table 22: ABC is the only status bit software clears, by writing 1. */
            p->status &= ~(value & LCDC_LcdStatus_ABC);
            lcdc_update_irq(p);
            break;
        case LCDC_LcdSubpanel:
            p->subpanel = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps lcdc_io_ops = {
    .read = lcdc_io_read,
    .write = lcdc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void lcdc_init(Object *obj) {
    static const char *const lines[RGB_SIGNALS] = {
        "LCD_PCLK", "LCD_HS", "LCD_VS", "LCD_AC", "LCD_P0", "LCD_P1", "LCD_P2", "LCD_P3", "LCD_P4", "LCD_P5",
        "LCD_P6", "LCD_P7", "LCD_P8", "LCD_P9", "LCD_P10", "LCD_P11", "LCD_P12", "LCD_P13", "LCD_P14", "LCD_P15",
    };
    TiLcdc *p = TI_LCDC(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &lcdc_io_ops, p, TYPE_TI_LCDC, LCDC_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk = qdev_init_clock_in(dev, "clk", lcdc_clock_update, p, ClockPreUpdate | ClockUpdate);
    timer_init_ns(&p->timer, QEMU_CLOCK_VIRTUAL, lcdc_handle_timer, p);
    rgb_source_port_init(&p->lcd, dev, "LCD");
    rgb_source_port_add_pins(&p->lcd, lines);
}

static void lcdc_realize(DeviceState *dev, Error **errp) {
    TiLcdc *p = TI_LCDC(dev);

    if (!p->dma) {
        error_setg(errp, "ti-lcdc needs the system DMA of its LCD channel");
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &ti_lcdc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRU675 Tables 11-23: every register resets to 0. */
static void lcdc_reset_hold(Object *obj, ResetType _type) {
    TiLcdc *p = TI_LCDC(obj);

    timer_del(&p->timer);
    p->control = 0;
    p->timing0 = 0;
    p->timing1 = 0;
    p->timing2 = 0;
    p->status = 0;
    p->subpanel = 0;
    p->is_palette_loaded = false;
    p->is_running = false;
    lcdc_update_irq(p);
}

static const Property lcdc_props[] = {
    DEFINE_PROP_LINK("dma", TiLcdc, dma, TYPE_TI_DMA, TiDma *),
};

static void lcdc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = lcdc_realize;
    device_class_set_props(dc, lcdc_props);
    RESETTABLE_CLASS(klass)->phases.hold = lcdc_reset_hold;
}

static const TypeInfo lcdc_types[] = {
    {
        .name = TYPE_TI_LCDC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiLcdc),
        .instance_init = lcdc_init,
        .class_init = lcdc_class_init,
    },
};

DEFINE_TYPES(lcdc_types)
