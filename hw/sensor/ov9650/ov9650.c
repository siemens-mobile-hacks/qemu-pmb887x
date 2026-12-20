/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/i2c/i2c.h"
#include "hw/sensor/camera-bus.h"
#include "system/debug-channel.h"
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
#define OV9650_SCENE_LEVEL          0x80

struct OV9650State {
    I2CSlave parent_obj;
    DebugChannel dbg;
    uint8_t regs[OV9650_REG_COUNT];
    uint8_t index;
    bool has_index;
    bool is_powered;
    Clock *xclk;
    CameraSourcePort video;
    QEMUTimer *frame_timer;
    uint8_t *frame_data;
    bool is_frame_data_valid;
    bool is_running;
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

static void ov9650_fill_frame(OV9650State *s) {
    bool is_color_bar = (s->regs[OV9650_COM23] & OV9650_COM23_COLOR_BAR) != 0;
    uint32_t line_bytes = OV9650_SXGA_WIDTH * OV9650_YUV_PCLK_PER_PIXEL;
    uint32_t bar_width = OV9650_SXGA_WIDTH / OV9650_BAR_COUNT;
    uint8_t *line = s->frame_data;

    for (uint32_t x = 0; x < OV9650_SXGA_WIDTH; x += 2) {
        OV9650Color color = { OV9650_SCENE_LEVEL, OV9650_SCENE_LEVEL, OV9650_SCENE_LEVEL };
        if (is_color_bar)
            color = OV9650_COLOR_BARS[x / bar_width];
        uint8_t *pair = &line[x * OV9650_YUV_PCLK_PER_PIXEL];
        pair[0] = color.y;
        pair[1] = color.cb;
        pair[2] = color.y;
        pair[3] = color.cr;
    }
    for (uint32_t y = 1; y < OV9650_SXGA_HEIGHT; y++)
        memcpy(&s->frame_data[y * line_bytes], line, line_bytes);
    s->is_frame_data_valid = true;
}

static uint64_t ov9650_get_frame_ns(const CameraSignals *signals) {
    uint64_t frame_pclks = (uint64_t) signals->line_pclks * signals->frame_lines;
    return muldiv64(frame_pclks, NANOSECONDS_PER_SECOND, signals->pclk_hz);
}

static void ov9650_send_frame(OV9650State *s) {
    CameraFrame frame;

    ov9650_get_signals(s, clock_get_hz(s->xclk), &frame.signals);
    if (!s->is_frame_data_valid)
        ov9650_fill_frame(s);
    frame.data = s->frame_data;
    camera_source_send_frame(&s->video, &frame);
    timer_mod(s->frame_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + ov9650_get_frame_ns(&frame.signals));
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
        ov9650_send_frame(s);
    } else {
        timer_del(s->frame_timer);
        camera_source_stop(&s->video);
    }
}

static void ov9650_reset_registers(OV9650State *s) {
    memcpy(s->regs, OV9650_RESET_REGS, sizeof(OV9650_RESET_REGS));
    s->is_frame_data_valid = false;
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
        s->is_frame_data_valid = false;
}

static int ov9650_event(I2CSlave *i2c, enum i2c_event event) {
    OV9650State *s = OV9650(i2c);

    if (!s->is_powered)
        return -1;

    if (event == I2C_START_SEND || event == I2C_START_SEND_ASYNC)
        s->has_index = false;
    return 0;
}

static uint8_t ov9650_recv(I2CSlave *i2c) {
    OV9650State *s = OV9650(i2c);
    uint8_t value = s->regs[s->index];

    DEBUG_IO_READ(&s->dbg, s->index, 1, value);
    return value;
}

static int ov9650_send(I2CSlave *i2c, uint8_t data) {
    OV9650State *s = OV9650(i2c);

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

static void ov9650_realize(DeviceState *dev, Error **_errp) {
    OV9650State *s = OV9650(dev);

    debug_channel_init_device_regs(&s->dbg, dev, &ov9650_debug_regs);
    s->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ov9650_frame_timer_cb, s);
    s->frame_data = g_malloc(OV9650_SXGA_WIDTH * OV9650_SXGA_HEIGHT * OV9650_YUV_PCLK_PER_PIXEL);
}

static void ov9650_unrealize(DeviceState *dev) {
    OV9650State *s = OV9650(dev);

    timer_free(s->frame_timer);
    g_free(s->frame_data);
    debug_channel_cleanup(&s->dbg);
}

static void ov9650_init(Object *obj) {
    OV9650State *s = OV9650(obj);
    DeviceState *dev = DEVICE(obj);

    s->xclk = qdev_init_clock_in(dev, "XCLK", ov9650_xclk_update, s, ClockUpdate);
    qdev_init_gpio_in_named(dev, ov9650_handle_dvdd, "DVDD", 1);
    camera_source_port_init(&s->video, dev, "VIDEO");
}

static void ov9650_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CSlaveClass *k = I2C_SLAVE_CLASS(klass);

    device_class_set_legacy_reset(dc, ov9650_reset);
    dc->realize = ov9650_realize;
    dc->unrealize = ov9650_unrealize;
    k->event = ov9650_event;
    k->recv = ov9650_recv;
    k->send = ov9650_send;
}

static const TypeInfo ov9650_info = {
    .name = TYPE_OV9650,
    .parent = TYPE_I2C_SLAVE,
    .instance_size = sizeof(OV9650State),
    .instance_init = ov9650_init,
    .class_init = ov9650_class_init,
};

static void ov9650_register_types(void) {
    type_register_static(&ov9650_info);
}
type_init(ov9650_register_types)
