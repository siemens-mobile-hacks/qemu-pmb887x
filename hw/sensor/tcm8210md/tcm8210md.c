/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "hw/power/power-pin.h"
#include "hw/sensor/camera-bus.h"
#include "hw/sensor/camera-renderer.h"
#include "system/debug-channel.h"
#include "system/videodev.h"
#include "regs.h"

#define TYPE_TCM8210MD "tcm8210md"
OBJECT_DECLARE_SIMPLE_TYPE(Tcm8210mdState, TCM8210MD)

/* TCM8210MD (A) datasheet Ver. 2.07: the internal registers end at 0x5F. */
#define TCM8210MD_REG_COUNT         0x60
#define TCM8210MD_VGA_WIDTH         640
#define TCM8210MD_VGA_HEIGHT        480
/* Data output timing chart: a line is 1560 DCLK in every mode, two DCLK per pixel. */
#define TCM8210MD_LINE_DCLKS        1560
#define TCM8210MD_DCLKS_PER_PIXEL   2
/*
 * Data output timing chart: VD is high for 507 lines and low for 18, for 254 and 9 lines in the low power mode. The
 * first HD line follows the rising edge of VD.
 */
#define TCM8210MD_VD_LINES                  507
#define TCM8210MD_VD_LOW_LINES              18
#define TCM8210MD_LOW_POWER_VD_LINES        254
#define TCM8210MD_LOW_POWER_VD_LOW_LINES    9
/* AC characteristics: the typical EXTCLK with the PLL off, also taken as the PLL output. */
#define TCM8210MD_PLL_HZ            24540000
/* Data output timing chart: the blanking data is Y = 0x00, UV = 0x80. */
#define TCM8210MD_BLACK_Y           0x00
#define TCM8210MD_ZERO_CHROMA       0x80

typedef struct Tcm8210mdPicture Tcm8210mdPicture;

struct Tcm8210mdPicture {
    uint32_t width;
    uint32_t height;
    bool is_low_power;
    /* The VGA pixels the picture shows, counted from 1, end inclusive. */
    uint32_t start_x;
    uint32_t start_y;
    uint32_t end_x;
    uint32_t end_y;
};

/* Image size format table: the size, the operation mode and the VGA window of every PICSIZ. */
static const Tcm8210mdPicture TCM8210MD_PICTURES[] = {
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_VGA >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 640, 480, false, 1, 1, 640, 480 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_FULL >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 320, 240, true, 1, 1, 639, 479 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QVGA_ZOOM >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 320, 240, false, 161, 121, 480, 360 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_FULL >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 160, 120, true, 1, 1, 637, 477 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QQVGA_ZOOM >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 160, 120, true, 161, 121, 479, 359 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_CIF_FULL >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 352, 288, false, 21, 1, 608, 478 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_FULL >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 176, 144, true, 21, 1, 608, 478 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_QCIF_ZOOM >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 176, 144, false, 173, 121, 466, 360 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_FULL >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 128, 96, true, 1, 1, 636, 476 },
    [TCM8210MD_OUTPUT_FORMAT_PICSIZ_SUBQCIF_ZOOM >> TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT] =
        { 128, 96, true, 161, 121, 479, 359 },
};

typedef struct Tcm8210mdRenderParams Tcm8210mdRenderParams;

struct Tcm8210mdRenderParams {
    uint32_t picsiz;
    uint32_t inversion;
};

/* Internal register table, default (ROM data) column. */
static const uint8_t TCM8210MD_RESET_REGS[TCM8210MD_REG_COUNT] = {
    [TCM8210MD_VERSION] = 0x30, [TCM8210MD_FRAME_CLOCK] = 0xC0, [TCM8210MD_OUTPUT_FORMAT] = 0x80,
    [TCM8210MD_READOUT] = 0x0F, [TCM8210MD_ALC_SHUTTER] = 0x02, [TCM8210MD_SHUTTER] = 0x0D, [TCM8210MD_GAIN] = 0xC0,
    [TCM8210MD_ALC_MODE] = 0x38, [TCM8210MD_ALC_LEVEL] = 0x40, [TCM8210MD_AWB_RED_GAIN] = 0x40,
    [TCM8210MD_AWB_BLUE_GAIN] = 0x40, [TCM8210MD_H_DETAIL_GAIN] = 0x2F, [TCM8210MD_V_DETAIL_GAIN] = 0x04,
    [TCM8210MD_DETAIL_CORING] = 0x22, [TCM8210MD_CONTRAST] = 0x9A, [TCM8210MD_BRIGHTNESS] = 0x0C,
    [TCM8210MD_V_HUE] = 0x0A, [TCM8210MD_U_HUE] = 0x08, [TCM8210MD_V_GAIN] = 0x38, [TCM8210MD_U_GAIN] = 0x38,
    [TCM8210MD_UV_CORING] = 0x01, [TCM8210MD_SATURATION] = 0x27, [TCM8210MD_LUMA_MODE] = 0x04,
    [TCM8210MD_LENS_SHADING] = 0x20, [TCM8210MD_GAIN_LIMIT] = 0x46, [TCM8210MD_BANDING_50HZ] = 0x9E,
    [TCM8210MD_BANDING_60HZ] = 0x83, [TCM8210MD_SYNC_CODE] = 0x68, [TCM8210MD_HPPH] = 0x01,
    [TCM8210MD_HPPH_VRRPH] = 0x26, [TCM8210MD_HDSPPH] = 0x40, [TCM8210MD_HDSPPH_VDSPPH] = 0x27,
    [TCM8210MD_HAPRPH] = 0x5F, [TCM8210MD_HOUTPH] = 0x16, [TCM8210MD_HOUTPH_VOUTPH] = 0x23,
    [TCM8210MD_FLASH_STROBE] = 0x08, [TCM8210MD_FLASH_STROBE_WIDTH] = 0x08, [TCM8210MD_FLICKERLESS] = 0x8C,
    [TCM8210MD_FLICKER_DETECT] = 0xCF, [TCM8210MD_DIGITAL_GAIN] = 0x80, [TCM8210MD_ALC_SPEED] = 0x17,
    [TCM8210MD_SHUTTER_LIMIT] = 0x85, [TCM8210MD_GAIN_MIN] = 0xC0, [TCM8210MD_PRE_GAIN_R] = 0x15,
    [TCM8210MD_PRE_GAIN_B] = 0x1F, [TCM8210MD_MASK_BR] = 0x44, [TCM8210MD_MASK_GR] = 0x44,
    [TCM8210MD_MASK_RB] = 0x20, [TCM8210MD_MASK_GB] = 0x45, [TCM8210MD_MASK_RG] = 0x66, [TCM8210MD_MASK_BG] = 0x30,
    [TCM8210MD_DETAIL_CORE_LEVEL] = 0xE0, [TCM8210MD_DETAIL_GAIN] = 0x20, [TCM8210MD_DETAIL_LIMIT] = 0x09,
    [TCM8210MD_Y_CUT_LOW] = 0x07, [TCM8210MD_Y_CUT_HIGH] = 0x2F, [TCM8210MD_UV_SKNC] = 0x02,
    [TCM8210MD_AWB_GAIN_MIN] = 0x2B, [TCM8210MD_AWB_GAIN_MAX] = 0x60, [TCM8210MD_AWB_MODE] = 0x40,
    [TCM8210MD_AWB_DIV] = 0x06, [TCM8210MD_AWB_AREA] = 0x22, [TCM8210MD_BLEMISH] = 0x23,
    [TCM8210MD_BLEMISH_DLV] = 0x08, [TCM8210MD_BLEMISH_C1LV] = 0x04, [TCM8210MD_BLEMISH_C2LV] = 0x08,
    [TCM8210MD_BLEMISH_C3LV] = 0x08, [TCM8210MD_BLEMISH_C4LV] = 0x08, [TCM8210MD_BLEMISH_C5LV] = 0x08,
};

struct Tcm8210mdState {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    DebugChannel dbg;
    uint8_t regs[TCM8210MD_REG_COUNT];
    uint8_t index;
    bool has_index;
    PowerInput dvdd;
    bool is_reset_released;
    Clock *extclk;
    CameraSourcePort video;
    QEMUTimer *frame_timer;
    Videodev *videodev;
    GBytes *scene;
    GBytes *frame;
    const Tcm8210mdPicture *frame_picture;
    CameraRenderer renderer;
    bool is_running;
};

/* The registers that report the ALC and AWB state. */
static bool tcm8210md_is_read_only(uint8_t reg) {
    return reg == TCM8210MD_VERSION || (reg >= TCM8210MD_SHUTTER_OUT_HIGH && reg <= TCM8210MD_AWB_BY_DATA);
}

static bool tcm8210md_is_active(Tcm8210mdState *s) {
    return power_input_is_on(&s->dvdd) && s->is_reset_released;
}

static uint32_t tcm8210md_get_picsiz(Tcm8210mdState *s) {
    uint32_t picsiz = (s->regs[TCM8210MD_OUTPUT_FORMAT] & TCM8210MD_OUTPUT_FORMAT_PICSIZ) >>
        TCM8210MD_OUTPUT_FORMAT_PICSIZ_SHIFT;

    if (picsiz >= ARRAY_SIZE(TCM8210MD_PICTURES)) {
        DEBUG_UNIMP(&s->dbg, "PICSIZ %u is not documented\n", picsiz);
        return 0;
    }
    return picsiz;
}

/*
 * ECK = 0 runs DCLK from EXTCLK; another ECK runs the PLL. The low power mode halves DCLK. FPS = 1 doubles the frame
 * period; the datasheet does not say how, the model keeps VD low longer. AC characteristics: with DCLKP = 0 the data
 * changes on the falling edge of DCLK and holds at the rising one.
 */
static void tcm8210md_get_signals(Tcm8210mdState *s, CameraSignals *signals) {
    const Tcm8210mdPicture *picture = &TCM8210MD_PICTURES[tcm8210md_get_picsiz(s)];
    uint8_t frame_clock = s->regs[TCM8210MD_FRAME_CLOCK];
    uint64_t dclk_hz = (frame_clock & TCM8210MD_FRAME_CLOCK_ECK) ? TCM8210MD_PLL_HZ : clock_get_hz(s->extclk);
    uint32_t vd_lines = TCM8210MD_VD_LINES;
    uint32_t vd_low_lines = TCM8210MD_VD_LOW_LINES;

    if (picture->is_low_power) {
        dclk_hz /= 2;
        vd_lines = TCM8210MD_LOW_POWER_VD_LINES;
        vd_low_lines = TCM8210MD_LOW_POWER_VD_LOW_LINES;
    }
    uint32_t frame_lines = vd_lines + vd_low_lines;
    if (frame_clock & TCM8210MD_FRAME_CLOCK_FPS)
        frame_lines *= 2;

    *signals = (CameraSignals) {
        .pclk_hz = dclk_hz,
        .line_pclks = TCM8210MD_LINE_DCLKS,
        .frame_lines = frame_lines,
        .active_lines = picture->height,
        .active_width = picture->width,
        .vsync_lines = vd_lines,
        .is_vsync_high = true,
        .is_data_valid_on_falling_pclk = (frame_clock & TCM8210MD_FRAME_CLOCK_DCLKP) != 0,
    };
}

static uint64_t tcm8210md_get_frame_ns(const CameraSignals *signals) {
    uint64_t frame_dclks = (uint64_t) signals->line_pclks * signals->frame_lines;
    return muldiv64(frame_dclks, NANOSECONDS_PER_SECOND, signals->pclk_hz);
}

static uint8_t tcm8210md_rgb_to_y(const uint8_t *rgb) {
    return (77 * rgb[0] + 150 * rgb[1] + 29 * rgb[2]) >> 8;
}

/* The VGA pixel, counted from 0, that output position @pos of @size takes from the window @start..@end, from 1. */
static uint32_t tcm8210md_get_scene_pos(uint32_t pos, uint32_t size, uint32_t start, uint32_t end, bool is_inverted) {
    uint32_t window = end - start + 1;
    uint32_t offset = pos * window / size;

    return start - 1 + (is_inverted ? window - 1 - offset : offset);
}

/*
 * The picture takes the nearest VGA pixels of its window, in place of the resizing filters of the image size format
 * table; V_INV and H_INV flip it within the window. ITU-R BT.601 full-range YCbCr, sent U Y V Y; a pair carries the
 * mean chroma of its two pixels.
 */
static void tcm8210md_render_scene(const Tcm8210mdRenderParams *params, const uint8_t *rgb, uint8_t *frame) {
    const Tcm8210mdPicture *picture = &TCM8210MD_PICTURES[params->picsiz];
    bool is_v_inverted = params->inversion & TCM8210MD_READOUT_V_INV;
    bool is_h_inverted = params->inversion & TCM8210MD_READOUT_H_INV;

    for (uint32_t y = 0; y < picture->height; y++) {
        uint32_t scene_y = tcm8210md_get_scene_pos(y, picture->height, picture->start_y, picture->end_y, is_v_inverted);
        const uint8_t *scene_line = &rgb[scene_y * TCM8210MD_VGA_WIDTH * VIDEODEV_RGB_BYTES];
        uint8_t *line = &frame[y * picture->width * TCM8210MD_DCLKS_PER_PIXEL];

        for (uint32_t x = 0; x < picture->width; x += 2) {
            uint32_t first_x = tcm8210md_get_scene_pos(x, picture->width, picture->start_x, picture->end_x,
                is_h_inverted);
            uint32_t second_x = tcm8210md_get_scene_pos(x + 1, picture->width, picture->start_x, picture->end_x,
                is_h_inverted);
            const uint8_t *first = &scene_line[first_x * VIDEODEV_RGB_BYTES];
            const uint8_t *second = &scene_line[second_x * VIDEODEV_RGB_BYTES];
            int r = first[0] + second[0];
            int g = first[1] + second[1];
            int b = first[2] + second[2];
            uint8_t *pair = &line[x * TCM8210MD_DCLKS_PER_PIXEL];

            pair[0] = 128 + ((-43 * r - 85 * g + 128 * b) >> 9);
            pair[1] = tcm8210md_rgb_to_y(first);
            pair[2] = 128 + ((128 * r - 107 * g - 21 * b) >> 9);
            pair[3] = tcm8210md_rgb_to_y(second);
        }
    }
}

/* Without a scene the module sees darkness: the blanking level, sent as U Y V Y. */
static GBytes *tcm8210md_render_frame(GBytes *scene, const void *opaque) {
    const Tcm8210mdRenderParams *params = opaque;
    const Tcm8210mdPicture *picture = &TCM8210MD_PICTURES[params->picsiz];
    size_t size = (size_t) picture->width * picture->height * TCM8210MD_DCLKS_PER_PIXEL;
    uint8_t *frame = g_malloc(size);

    if (scene) {
        tcm8210md_render_scene(params, g_bytes_get_data(scene, NULL), frame);
    } else {
        for (size_t i = 0; i < size; i += 2) {
            frame[i] = TCM8210MD_ZERO_CHROMA;
            frame[i + 1] = TCM8210MD_BLACK_Y;
        }
    }
    return g_bytes_new_take(frame, size);
}

static Tcm8210mdRenderParams tcm8210md_get_render_params(Tcm8210mdState *s) {
    return (Tcm8210mdRenderParams) {
        .picsiz = tcm8210md_get_picsiz(s),
        .inversion = s->regs[TCM8210MD_READOUT] & (TCM8210MD_READOUT_V_INV | TCM8210MD_READOUT_H_INV),
    };
}

/*
 * A frame rendered after the previous VD shows from this one on, so the device thread never waits for rendering. Until
 * a frame of the current picture size is ready, the module sends the blanking level of that size.
 */
static void tcm8210md_send_frame(Tcm8210mdState *s) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    Tcm8210mdRenderParams params = tcm8210md_get_render_params(s);
    const Tcm8210mdPicture *picture = &TCM8210MD_PICTURES[params.picsiz];

    GBytes *scene = s->videodev ? videodev_read_frame(s->videodev, now) : NULL;
    if (scene) {
        if (s->scene)
            g_bytes_unref(s->scene);
        s->scene = scene;
    }
    camera_renderer_request(&s->renderer, s->scene, &params);

    g_autoptr(GBytes) replaced = NULL;
    Tcm8210mdRenderParams rendered_params;
    GBytes *rendered = camera_renderer_take(&s->renderer, &rendered_params);
    if (rendered && rendered_params.picsiz == params.picsiz) {
        replaced = s->frame;
        s->frame = rendered;
        s->frame_picture = picture;
    } else if (rendered) {
        g_bytes_unref(rendered);
    }
    if (s->frame_picture != picture) {
        replaced = s->frame;
        s->frame = tcm8210md_render_frame(NULL, &params);
        s->frame_picture = picture;
    }

    CameraFrame frame = { .data = g_bytes_get_data(s->frame, NULL) };
    tcm8210md_get_signals(s, &frame.signals);
    camera_source_send_frame(&s->video, &frame);
    timer_mod(s->frame_timer, now + tcm8210md_get_frame_ns(&frame.signals));
}

static void tcm8210md_handle_frame_timer(void *opaque) {
    tcm8210md_send_frame(opaque);
}

static void tcm8210md_update_output(Tcm8210mdState *s) {
    bool is_output_on = !(s->regs[TCM8210MD_OUTPUT_FORMAT] & TCM8210MD_OUTPUT_FORMAT_DOUTSW);
    bool is_awake = !(s->regs[TCM8210MD_POWER] & TCM8210MD_POWER_SLEEPSW);
    bool is_running = tcm8210md_is_active(s) && is_output_on && is_awake && clock_get_hz(s->extclk) != 0;

    if (is_running == s->is_running)
        return;
    s->is_running = is_running;
    if (is_running) {
        if (s->videodev)
            videodev_start(s->videodev, TCM8210MD_VGA_WIDTH, TCM8210MD_VGA_HEIGHT);
        tcm8210md_send_frame(s);
    } else {
        timer_del(s->frame_timer);
        camera_source_stop(&s->video);
        if (s->videodev)
            videodev_stop(s->videodev);
        g_clear_pointer(&s->scene, g_bytes_unref);
    }
}

static void tcm8210md_reset_registers(Tcm8210mdState *s) {
    memcpy(s->regs, TCM8210MD_RESET_REGS, sizeof(TCM8210MD_RESET_REGS));
}

static void tcm8210md_write(Tcm8210mdState *s, uint8_t reg, uint8_t value) {
    DEBUG_IO_WRITE(&s->dbg, reg, 1, value);
    if (reg >= TCM8210MD_REG_COUNT || tcm8210md_is_read_only(reg))
        return;

    switch (reg) {
        case TCM8210MD_SYNC_CODE:
            if (!(value & TCM8210MD_SYNC_CODE_HSYNCSEL))
                DEBUG_UNIMP(&s->dbg, "HD as a short pulse (HSYNCSEL = 0)\n");
            if (value & (TCM8210MD_SYNC_CODE_CODESW | TCM8210MD_SYNC_CODE_TESPIC))
                DEBUG_UNIMP(&s->dbg, "synchronization codes and test pictures\n");
            break;
        case TCM8210MD_OUTPUT_FORMAT:
            if (value & (TCM8210MD_OUTPUT_FORMAT_PICFMT | TCM8210MD_OUTPUT_FORMAT_CM))
                DEBUG_UNIMP(&s->dbg, "RGB565 and black and white output\n");
            break;
        case TCM8210MD_POWER:
            if (value & TCM8210MD_POWER_SRST) {
                tcm8210md_reset_registers(s);
                tcm8210md_update_output(s);
                return;
            }
            break;
    }
    s->regs[reg] = value;
    tcm8210md_update_output(s);
}

static int tcm8210md_event(I2CTarget *target, enum i2c_event event) {
    Tcm8210mdState *s = TCM8210MD(OBJECT(target));

    if (!tcm8210md_is_active(s))
        return -1;
    if (event == I2C_START_SEND || event == I2C_START_SEND_ASYNC)
        s->has_index = false;
    return 0;
}

/* Control I/F: a read continues from the sub address the last write set and steps it. */
static uint8_t tcm8210md_recv(I2CTarget *target) {
    Tcm8210mdState *s = TCM8210MD(OBJECT(target));
    uint8_t value = s->index < TCM8210MD_REG_COUNT ? s->regs[s->index] : 0;

    DEBUG_IO_READ(&s->dbg, s->index, 1, value);
    s->index++;
    return value;
}

static int tcm8210md_send(I2CTarget *target, uint8_t data) {
    Tcm8210mdState *s = TCM8210MD(OBJECT(target));

    if (!s->has_index) {
        s->index = data;
        s->has_index = true;
        return 0;
    }
    tcm8210md_write(s, s->index, data);
    s->index++;
    return 0;
}

/* Power on sequence: the module starts from its ROM data after power-up and after RESET. */
static void tcm8210md_update_active(Tcm8210mdState *s, bool was_active) {
    if (tcm8210md_is_active(s) && !was_active) {
        tcm8210md_reset_registers(s);
        s->has_index = false;
    }
    tcm8210md_update_output(s);
}

/* TCM8210MD datasheet, absolute maximum ratings and operating conditions. */
static const PowerInputSpec tcm8210md_dvdd = {
    .name = "DVDD",
    .min_mv = 2600,
    .max_mv = 3000,
    .absolute_max_mv = 3600,
};

static void tcm8210md_handle_dvdd(PowerInput *input) {
    tcm8210md_update_active(container_of(input, Tcm8210mdState, dvdd), false);
}

static void tcm8210md_handle_reset(void *opaque, int _line, int level) {
    Tcm8210mdState *s = opaque;
    bool was_active = tcm8210md_is_active(s);

    s->is_reset_released = level > 0;
    tcm8210md_update_active(s, was_active);
}

static void tcm8210md_handle_extclk(void *opaque, ClockEvent _event) {
    tcm8210md_update_output(opaque);
}

static void tcm8210md_reset(DeviceState *dev) {
    Tcm8210mdState *s = TCM8210MD(dev);

    tcm8210md_reset_registers(s);
    s->index = 0;
    s->has_index = false;
    tcm8210md_update_output(s);
}

static void tcm8210md_realize(DeviceState *dev, Error **errp) {
    Tcm8210mdState *s = TCM8210MD(dev);

    if (!videodev_check(&s->videodev, errp))
        return;
    debug_channel_init_device_regs(&s->dbg, dev, &tcm8210md_debug_regs);
    s->frame_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, tcm8210md_handle_frame_timer, s);
    camera_renderer_start(&s->renderer, "tcm8210md-render", tcm8210md_render_frame, sizeof(Tcm8210mdRenderParams));
}

static void tcm8210md_unrealize(DeviceState *dev) {
    Tcm8210mdState *s = TCM8210MD(dev);

    camera_renderer_stop(&s->renderer);
    if (s->is_running && s->videodev)
        videodev_stop(s->videodev);
    timer_free(s->frame_timer);
    g_clear_pointer(&s->scene, g_bytes_unref);
    g_clear_pointer(&s->frame, g_bytes_unref);
    debug_channel_cleanup(&s->dbg);
}

static const Property tcm8210md_properties[] = {
    DEFINE_PROP_UINT32("addr", Tcm8210mdState, i2c_address, 0),
    DEFINE_PROP_LINK("videodev", Tcm8210mdState, videodev, TYPE_VIDEODEV, Videodev *),
};

static void tcm8210md_init(Object *obj) {
    static const char *const video_lines[CAMERA_SIGNALS] = {
        "DCLK", "HD", "VD", "DOUT0", "DOUT1", "DOUT2", "DOUT3", "DOUT4", "DOUT5", "DOUT6", "DOUT7",
    };
    Tcm8210mdState *s = TCM8210MD(obj);
    DeviceState *dev = DEVICE(obj);

    s->extclk = qdev_init_clock_in(dev, "EXTCLK", tcm8210md_handle_extclk, s, ClockUpdate);
    power_input_init(&s->dvdd, dev, &tcm8210md_dvdd, tcm8210md_handle_dvdd);
    qdev_init_gpio_in_named(dev, tcm8210md_handle_reset, "RESET", 1);
    camera_source_port_init(&s->video, dev, "VIDEO");
    camera_source_port_add_pins(&s->video, video_lines);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCL", "SDA");
}

static void tcm8210md_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *k = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, tcm8210md_properties);
    device_class_set_legacy_reset(dc, tcm8210md_reset);
    dc->realize = tcm8210md_realize;
    dc->unrealize = tcm8210md_unrealize;
    k->event = tcm8210md_event;
    k->recv = tcm8210md_recv;
    k->send = tcm8210md_send;
}

static const TypeInfo tcm8210md_types[] = {
    {
        .name = TYPE_TCM8210MD,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Tcm8210mdState),
        .instance_init = tcm8210md_init,
        .class_init = tcm8210md_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_I2C_TARGET },
            { NULL },
        },
    },
};

DEFINE_TYPES(tcm8210md_types)
