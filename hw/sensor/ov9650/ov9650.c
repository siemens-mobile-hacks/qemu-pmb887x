/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "hw/sensor/camera-bus.h"
#include "qapi/error.h"
#include "system/debug-channel.h"
#include "system/videodev.h"
#include "regs.h"

#define TYPE_OV9650 "ov9650"
OBJECT_DECLARE_SIMPLE_TYPE(OV9650State, OV9650)

#define OV9650_REG_COUNT            256
#define OV9650_SXGA_WIDTH           1280
#define OV9650_SXGA_HEIGHT          1024
/* Implementation Guide 3.4 and 6.1: an SXGA line is 1520 pixel periods, a frame 1050 lines. */
#define OV9650_SXGA_LINE_PIXELS     1520
#define OV9650_SXGA_FRAME_LINES     1050
#define OV9650_SXGA_FIRST_LINE      ((OV9650_SXGA_FRAME_LINES - OV9650_SXGA_HEIGHT) / 2)
#define OV9650_YUV_PCLK_PER_PIXEL   2
/* Implementation Guide table 3-1 rates assume the 4x PLL of the default DBLV. */
#define OV9650_PLL_MULTIPLIER       4
#define OV9650_BAR_COUNT            8
#define OV9650_BLACK_Y              0x00
#define OV9650_ZERO_CHROMA          0x80

typedef struct OV9650Render OV9650Render;

struct OV9650Render {
    uint64_t id;
    GBytes *scene;
    bool is_color_bar;
};

struct OV9650State {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    DebugChannel dbg;
    uint8_t regs[OV9650_REG_COUNT];
    uint8_t index;
    bool has_index;
    bool is_powered;
    Clock *xclk;
    CameraSourcePort video;
    QEMUTimer *frame_timer;
    Videodev *videodev;
    GBytes *scene;
    GBytes *frame;
    bool is_running;

    /* Frame rendering runs on render_thread; the render_* fields below are guarded by render_lock. */
    QemuThread render_thread;
    QemuMutex render_lock;
    QemuCond render_requested;
    OV9650Render render;
    GBytes *rendered;
    bool is_render_quitting;
};

typedef struct OV9650Color OV9650Color;

struct OV9650Color {
    uint8_t y;
    uint8_t cb;
    uint8_t cr;
};

/* Colour bar means measured with AEC, AGC and AWB stopped at zero exposure and gain. */
static const OV9650Color OV9650_COLOR_BARS[OV9650_BAR_COUNT] = {
    { 30, 136, 127 },
    { 47, 240, 114 },
    { 76, 78, 240 },
    { 92, 240, 240 },
    { 111, 16, 16 },
    { 140, 204, 16 },
    { 184, 16, 140 },
    { 231, 151, 129 },
};

static const uint8_t OV9650_RESET_REGS[OV9650_REG_COUNT] = {
    [OV9650_BLUE] = 0x80, [OV9650_RED] = 0x80, [OV9650_VREF] = 0x12, [OV9650_COM2] = 0x01,
    [OV9650_PID] = 0x96, [OV9650_VER] = 0x52, [OV9650_COM5] = 0x01, [OV9650_COM6] = 0x43,
    [OV9650_AECH] = 0x40, [OV9650_COM8] = 0x8F, [OV9650_COM9] = 0x4A, [OV9650_HSTART] = 0x1A,
    [OV9650_HSTOP] = 0xBA, [OV9650_VSTRT] = 0x01, [OV9650_VSTOP] = 0x81, [OV9650_MIDH] = 0x7F,
    [OV9650_MIDL] = 0xA2, [OV9650_BOS] = 0x80, [OV9650_GBOS] = 0x80, [OV9650_GROS] = 0x80,
    [OV9650_ROS] = 0x80, [OV9650_AEW] = 0x78, [OV9650_AEB] = 0x68, [OV9650_VPT] = 0xD4,
    [OV9650_BBIAS] = 0x80, [OV9650_GBBIAS] = 0x80, [OV9650_RBIAS] = 0x80, [OV9650_HSYST] = 0x08,
    [OV9650_HSYEN] = 0x30, [OV9650_HREF] = 0xA4, [OV9650_ARBLM] = 0x03, [OV9650_ADC] = 0x04,
    [OV9650_ACOM] = 0x12, [OV9650_TSLB] = 0x0C, [OV9650_COM12] = 0x40, [OV9650_COM13] = 0x99,
    [OV9650_COM14] = 0x0E, [OV9650_EDGE] = 0x88, [OV9650_COM15] = 0xC0, [OV9650_COM16] = 0x10,
    [OV9650_COM17] = 0x08, [OV9650_MTX1] = 0x58, [OV9650_MTX2] = 0x48, [OV9650_MTX3] = 0x10,
    [OV9650_MTX4] = 0x28, [OV9650_MTX5] = 0x48, [OV9650_MTX6] = 0x70, [OV9650_MTX7] = 0x40,
    [OV9650_MTX8] = 0x40, [OV9650_MTX9] = 0x40, [OV9650_MTXS] = 0x0F, [OV9650_LCC3] = 0x10,
    [OV9650_LCC4] = 0x80, [OV9650_MANU] = 0x80, [OV9650_MANV] = 0x80, [OV9650_DBLV] = 0x0A,
    [OV9650_COM21] = 0x04, [OV9650_DBLC1] = 0x0F, [OV9650_AECHM] = 0x40, [OV9650_BD50ST] = 0x9D,
    [OV9650_BD60ST] = 0x83, [OV9650_G_GAIN] = 0x80, [OV9650_VGA_ST] = 0x14,
};

static bool ov9650_is_read_only(uint8_t reg) {
    return reg == OV9650_PID || reg == OV9650_VER || reg == OV9650_MIDH || reg == OV9650_MIDL;
}

static void ov9650_get_signals(OV9650State *s, uint32_t xclk_hz, CameraSignals *signals) {
    uint8_t clkrc = s->regs[OV9650_CLKRC];
    uint8_t com10 = s->regs[OV9650_COM10];
    uint32_t dummy_pixel_msb = (s->regs[OV9650_EXHCH] & OV9650_EXHCH_DUMMY) >> OV9650_EXHCH_DUMMY_SHIFT;
    uint32_t dummy_pixels = (dummy_pixel_msb << 8) | s->regs[OV9650_EXHCL];
    uint32_t dummy_lines = (s->regs[OV9650_ADVFH] << 8) | s->regs[OV9650_ADVFL];
    /* Implementation Guide 3.3.1: the input clock is halved unless CLKRC[7] doubles it back. */
    uint32_t clock_halving = (clkrc & OV9650_CLKRC_DOUBLE) ? 1 : 2;
    uint32_t prescaler = (clkrc & OV9650_CLKRC_PRESCALER) + 1;

    *signals = (CameraSignals) {
        .pclk_hz = (uint64_t) xclk_hz * OV9650_PLL_MULTIPLIER / (prescaler * clock_halving),
        .line_pclks = OV9650_YUV_PCLK_PER_PIXEL * (OV9650_SXGA_LINE_PIXELS + dummy_pixels),
        .frame_lines = OV9650_SXGA_FRAME_LINES + dummy_lines,
        .first_active_line = OV9650_SXGA_FIRST_LINE,
        .active_lines = OV9650_SXGA_HEIGHT,
        .active_width = OV9650_SXGA_WIDTH,
        .is_vsync_high = (com10 & OV9650_COM10_VSYNC_NEG) == 0,
        .is_href_low = (com10 & OV9650_COM10_HREF_REV) != 0,
        .is_pclk_gated = (com10 & OV9650_COM10_PCLK_GATED) != 0,
    };
}

static uint8_t ov9650_rgb_to_y(const uint8_t *rgb) {
    return (77 * rgb[0] + 150 * rgb[1] + 29 * rgb[2]) >> 8;
}

/* ITU-R BT.601 full-range YCbCr; a pair carries the mean chroma of its two pixels. */
static void ov9650_render_scene(const uint8_t *rgb, uint8_t *frame) {
    for (uint32_t i = 0; i < OV9650_SXGA_WIDTH * OV9650_SXGA_HEIGHT; i += 2) {
        const uint8_t *first = &rgb[i * VIDEODEV_RGB_BYTES];
        const uint8_t *second = &first[VIDEODEV_RGB_BYTES];
        int r = first[0] + second[0];
        int g = first[1] + second[1];
        int b = first[2] + second[2];
        uint8_t *pair = &frame[i * OV9650_YUV_PCLK_PER_PIXEL];
        pair[0] = ov9650_rgb_to_y(first);
        pair[1] = 128 + ((-43 * r - 85 * g + 128 * b) >> 9);
        pair[2] = ov9650_rgb_to_y(second);
        pair[3] = 128 + ((128 * r - 107 * g - 21 * b) >> 9);
    }
}

static void ov9650_render_uniform(bool is_color_bar, uint8_t *frame) {
    uint32_t line_bytes = OV9650_SXGA_WIDTH * OV9650_YUV_PCLK_PER_PIXEL;
    uint32_t bar_width = OV9650_SXGA_WIDTH / OV9650_BAR_COUNT;

    for (uint32_t x = 0; x < OV9650_SXGA_WIDTH; x += 2) {
        OV9650Color color = { OV9650_BLACK_Y, OV9650_ZERO_CHROMA, OV9650_ZERO_CHROMA };
        if (is_color_bar)
            color = OV9650_COLOR_BARS[x / bar_width];
        uint8_t *pair = &frame[x * OV9650_YUV_PCLK_PER_PIXEL];
        pair[0] = color.y;
        pair[1] = color.cb;
        pair[2] = color.y;
        pair[3] = color.cr;
    }
    for (uint32_t y = 1; y < OV9650_SXGA_HEIGHT; y++)
        memcpy(&frame[y * line_bytes], frame, line_bytes);
}

static GBytes *ov9650_render_frame(GBytes *scene, bool is_color_bar) {
    size_t size = OV9650_SXGA_WIDTH * OV9650_SXGA_HEIGHT * OV9650_YUV_PCLK_PER_PIXEL;
    uint8_t *frame = g_malloc(size);

    if (scene && !is_color_bar) {
        ov9650_render_scene(g_bytes_get_data(scene, NULL), frame);
    } else {
        ov9650_render_uniform(is_color_bar, frame);
    }
    return g_bytes_new_take(frame, size);
}

static void *ov9650_render_run(void *opaque) {
    OV9650State *s = opaque;
    uint64_t done_id = 0;

    qemu_mutex_lock(&s->render_lock);
    while (!s->is_render_quitting) {
        if (s->render.id == done_id) {
            qemu_cond_wait(&s->render_requested, &s->render_lock);
            continue;
        }

        OV9650Render render = s->render;
        if (render.scene)
            g_bytes_ref(render.scene);
        qemu_mutex_unlock(&s->render_lock);

        GBytes *frame = ov9650_render_frame(render.scene, render.is_color_bar);
        if (render.scene)
            g_bytes_unref(render.scene);
        done_id = render.id;

        qemu_mutex_lock(&s->render_lock);
        if (s->rendered)
            g_bytes_unref(s->rendered);
        s->rendered = frame;
    }
    qemu_mutex_unlock(&s->render_lock);
    return NULL;
}

/* Asks the render thread for the frame of the current scene and registers, unless it is already asked for. */
static void ov9650_request_render(OV9650State *s) {
    bool is_color_bar = (s->regs[OV9650_COM23] & OV9650_COM23_COLOR_BAR) != 0;

    qemu_mutex_lock(&s->render_lock);
    if (s->render.scene != s->scene || s->render.is_color_bar != is_color_bar) {
        if (s->render.scene)
            g_bytes_unref(s->render.scene);
        s->render.id++;
        s->render.scene = s->scene ? g_bytes_ref(s->scene) : NULL;
        s->render.is_color_bar = is_color_bar;
        qemu_cond_signal(&s->render_requested);
    }
    qemu_mutex_unlock(&s->render_lock);
}

/* Returns the frame the video port showed so far if a newer rendered frame replaced it, or NULL. */
static GBytes *ov9650_take_rendered(OV9650State *s) {
    GBytes *replaced = NULL;

    qemu_mutex_lock(&s->render_lock);
    if (s->rendered) {
        replaced = s->frame;
        s->frame = g_steal_pointer(&s->rendered);
    }
    qemu_mutex_unlock(&s->render_lock);
    return replaced;
}

static uint64_t ov9650_get_frame_ns(const CameraSignals *signals) {
    uint64_t frame_pclks = (uint64_t) signals->line_pclks * signals->frame_lines;
    return muldiv64(frame_pclks, NANOSECONDS_PER_SECOND, signals->pclk_hz);
}

/*
 * A frame rendered after the previous VSYNC shows from this one on, so the
 * device thread never waits for rendering.
 */
static void ov9650_send_frame(OV9650State *s) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    CameraFrame frame;

    GBytes *scene = s->videodev ? videodev_read_frame(s->videodev, now) : NULL;
    if (scene) {
        if (s->scene)
            g_bytes_unref(s->scene);
        s->scene = scene;
        ov9650_request_render(s);
    }

    g_autoptr(GBytes) replaced = ov9650_take_rendered(s);
    ov9650_get_signals(s, clock_get_hz(s->xclk), &frame.signals);
    frame.data = g_bytes_get_data(s->frame, NULL);
    camera_source_send_frame(&s->video, &frame);
    timer_mod(s->frame_timer, now + ov9650_get_frame_ns(&frame.signals));
}

static void ov9650_frame_timer_cb(void *opaque) {
    ov9650_send_frame(opaque);
}

static void ov9650_update_output(OV9650State *s) {
    bool is_running = s->is_powered && clock_get_hz(s->xclk) != 0;

    if (is_running == s->is_running)
        return;

    s->is_running = is_running;
    if (is_running) {
        if (s->videodev)
            videodev_start(s->videodev, OV9650_SXGA_WIDTH, OV9650_SXGA_HEIGHT);
        ov9650_send_frame(s);
    } else {
        timer_del(s->frame_timer);
        camera_source_stop(&s->video);
        if (s->videodev)
            videodev_stop(s->videodev);
        g_clear_pointer(&s->scene, g_bytes_unref);
        ov9650_request_render(s);
    }
}

static void ov9650_reset_registers(OV9650State *s) {
    memcpy(s->regs, OV9650_RESET_REGS, sizeof(OV9650_RESET_REGS));
    ov9650_request_render(s);
}

static void ov9650_write(OV9650State *s, uint8_t reg, uint8_t value) {
    DEBUG_IO_WRITE(&s->dbg, reg, 1, value);
    if (ov9650_is_read_only(reg))
        return;

    if (reg == OV9650_COM7 && (value & OV9650_COM7_RESET) != 0) {
        ov9650_reset_registers(s);
        return;
    }
    s->regs[reg] = value;
    if (reg == OV9650_COM23)
        ov9650_request_render(s);
}

static int ov9650_event(I2CTarget *target, enum i2c_event event) {
    OV9650State *s = OV9650(OBJECT(target));

    if (!s->is_powered)
        return -1;

    if (event == I2C_START_SEND || event == I2C_START_SEND_ASYNC)
        s->has_index = false;
    return 0;
}

static uint8_t ov9650_recv(I2CTarget *target) {
    OV9650State *s = OV9650(OBJECT(target));
    uint8_t value = s->regs[s->index];

    DEBUG_IO_READ(&s->dbg, s->index, 1, value);
    return value;
}

static int ov9650_send(I2CTarget *target, uint8_t data) {
    OV9650State *s = OV9650(OBJECT(target));

    if (!s->has_index) {
        s->index = data;
        s->has_index = true;
        return 0;
    }
    ov9650_write(s, s->index, data);
    s->index++;
    return 0;
}

static void ov9650_handle_dvdd(void *opaque, int _line, int level) {
    OV9650State *s = opaque;

    if (s->is_powered == (level != 0))
        return;

    s->is_powered = level != 0;
    if (s->is_powered)
        ov9650_reset_registers(s);
    ov9650_update_output(s);
}

static void ov9650_xclk_update(void *opaque, ClockEvent _event) {
    ov9650_update_output(opaque);
}

static void ov9650_reset(DeviceState *dev) {
    OV9650State *s = OV9650(dev);

    ov9650_reset_registers(s);
    s->index = 0;
    s->has_index = false;
    ov9650_update_output(s);
}

static void ov9650_realize(DeviceState *dev, Error **errp) {
    OV9650State *s = OV9650(dev);

    if (!videodev_check(&s->videodev, errp))
        return;
    debug_channel_init_device_regs(&s->dbg, dev, &ov9650_debug_regs);
    s->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ov9650_frame_timer_cb, s);
    s->frame = ov9650_render_frame(NULL, false);
    qemu_thread_create(&s->render_thread, "ov9650-render", ov9650_render_run, s, QEMU_THREAD_JOINABLE);
}

static void ov9650_unrealize(DeviceState *dev) {
    OV9650State *s = OV9650(dev);

    qemu_mutex_lock(&s->render_lock);
    s->is_render_quitting = true;
    qemu_cond_signal(&s->render_requested);
    qemu_mutex_unlock(&s->render_lock);
    qemu_thread_join(&s->render_thread);

    if (s->is_running && s->videodev)
        videodev_stop(s->videodev);
    timer_free(s->frame_timer);
    g_clear_pointer(&s->render.scene, g_bytes_unref);
    g_clear_pointer(&s->rendered, g_bytes_unref);
    g_clear_pointer(&s->scene, g_bytes_unref);
    g_clear_pointer(&s->frame, g_bytes_unref);
    debug_channel_cleanup(&s->dbg);
}

static const Property ov9650_properties[] = {
    DEFINE_PROP_UINT32("addr", OV9650State, i2c_address, 0),
    DEFINE_PROP_LINK("videodev", OV9650State, videodev, TYPE_VIDEODEV, Videodev *),
};

static void ov9650_init(Object *obj) {
    static const char *const video_lines[CAMERA_SIGNALS] = {
        "PCLK", "HREF", "VSYNC", "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
    };
    OV9650State *s = OV9650(obj);
    DeviceState *dev = DEVICE(obj);

    qemu_mutex_init(&s->render_lock);
    qemu_cond_init(&s->render_requested);
    s->xclk = qdev_init_clock_in(dev, "XCLK", ov9650_xclk_update, s, ClockUpdate);
    qdev_init_gpio_in_named(dev, ov9650_handle_dvdd, "DVDD", 1);
    camera_source_port_init(&s->video, dev, "VIDEO");
    camera_source_port_add_pins(&s->video, video_lines);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCL", "SDA");
}

static void ov9650_finalize(Object *obj) {
    OV9650State *s = OV9650(obj);

    qemu_cond_destroy(&s->render_requested);
    qemu_mutex_destroy(&s->render_lock);
}

static void ov9650_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *k = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, ov9650_properties);
    device_class_set_legacy_reset(dc, ov9650_reset);
    dc->realize = ov9650_realize;
    dc->unrealize = ov9650_unrealize;
    k->event = ov9650_event;
    k->recv = ov9650_recv;
    k->send = ov9650_send;
}

static const TypeInfo ov9650_info = {
    .name = TYPE_OV9650,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(OV9650State),
    .instance_init = ov9650_init,
    .instance_finalize = ov9650_finalize,
    .class_init = ov9650_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2C_TARGET },
        { NULL },
    },
};

static void ov9650_register_types(void) {
    type_register_static(&ov9650_info);
}
type_init(ov9650_register_types)
