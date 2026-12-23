/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

/* The line of the VLINE event is unknown; it is set with the vertical blank. */
#define CRTC_EVENTS (W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT | W218X_GEN_INT_STATUS_CRTC_VLINE_STAT)

uint32_t w218x_display_get_line_pixels(W218xState *s) {
    return (s->mm[W218X_CRTC_TOTAL / 4] & W218X_CRTC_TOTAL_CRTC_H_TOTAL) + 1;
}

uint32_t w218x_display_get_lines(W218xState *s) {
    uint32_t total = s->mm[W218X_CRTC_TOTAL / 4];

    return ((total & W218X_CRTC_TOTAL_CRTC_V_TOTAL) >> W218X_CRTC_TOTAL_CRTC_V_TOTAL_SHIFT) + 1;
}

static int64_t display_get_lines_ns(W218xState *s, uint32_t lines) {
    uint32_t pixel_clock = s->mm[W218X_PCLK_SCLK_CNTL / 4];
    uint32_t divider =
        ((pixel_clock & W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV) >> W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV_SHIFT) + 1;

    uint64_t clocks = (uint64_t) w218x_display_get_line_pixels(s) * lines * divider;

    return muldiv64(clocks, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));
}

int64_t w218x_display_get_line_ns(W218xState *s) {
    return display_get_lines_ns(s, 1);
}

static int64_t display_get_frame_ns(W218xState *s) {
    return display_get_lines_ns(s, w218x_display_get_lines(s));
}

static bool display_is_enabled(W218xState *s) {
    return (s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_EN_CRTC) != 0;
}

/* With STREAM_EN the TFT-CLI port paces the frames. */
static bool display_is_running(W218xState *s) {
    return display_is_enabled(s) && !(s->mm[W218X_TFT_CLI_CNTL / 4] & W218X_TFT_CLI_CNTL_STREAM_EN);
}

/*
 * OV1_DB_BUF_CNTL has the layout of GRAPHIC_DB_BUF_CNTL with more register groups. Measured on a W2182: every write of
 * them requests an update while the CRTC runs, whatever the value; a request without the CRTC is lost.
 */
void w218x_display_write_latch(W218xState *s, uint32_t offset, uint32_t value) {
    if (display_is_enabled(s)) {
        value |= W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
    } else {
        value &= ~W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
    }
    s->mm[offset / 4] = value;
}

static void display_apply_latch(W218xState *s, uint32_t offset) {
    if (s->mm[offset / 4] & W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF)
        s->mm[offset / 4] &= ~W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
}

static bool display_is_latch_pending(W218xState *s) {
    return (s->mm[W218X_GRAPHIC_DB_BUF_CNTL / 4] & W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE) != 0;
}

void w218x_display_handle_vblank(W218xState *s) {
    bool was_latch_pending = display_is_latch_pending(s);

    w218x_overlay_handle_vblank(s);
    display_apply_latch(s, W218X_GRAPHIC_DB_BUF_CNTL);
    display_apply_latch(s, W218X_OV1_DB_BUF_CNTL);
    s->mm[W218X_GEN_INT_STATUS / 4] |= CRTC_EVENTS;
    w218x_irq_update(s);
    if (was_latch_pending && !display_is_latch_pending(s))
        w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE);
}

uint32_t w218x_display_read_status(W218xState *s) {
    uint32_t status = s->mm[W218X_GEN_STATUS / 4] & ~W218X_GEN_STATUS_CLI_CLK_SEL;

    return w218x_tft_cli_has_cli_clock(s) ? status | W218X_GEN_STATUS_CLI_CLK_SEL : status;
}

struct DisplayClock {
    uint32_t enable;
    uint32_t running;
};

static const struct DisplayClock DISPLAY_CLOCKS[] = {
    { 1u << W218X_DISP_CLK_CNTL_CLK_EN_SHIFT, W218X_DISP_CLK_CNTL_PCLK_RUNNING },
    { 2u << W218X_DISP_CLK_CNTL_CLK_EN_SHIFT, W218X_DISP_CLK_CNTL_UNK5 },
    { W218X_DISP_CLK_CNTL_UNK2, W218X_DISP_CLK_CNTL_UNK21 },
    { 1u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_SCLK_RUNNING },
    { 2u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_UNK7 },
    { 4u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_UNK20 },
};

uint32_t w218x_display_read_clock_control(W218xState *s) {
    uint32_t clock_mode = s->mm[W218X_SCLK_CNTL / 4] & W218X_SCLK_CNTL_SCLK_FORCE_MUX;
    bool is_gated = clock_mode == W218X_SCLK_CNTL_SCLK_FORCE_MUX_GATED;
    uint32_t control = s->mm[W218X_DISP_CLK_CNTL / 4];
    uint32_t value = control;

    for (size_t i = 0; i < ARRAY_SIZE(DISPLAY_CLOCKS); i++) {
        bool is_running = !is_gated || (control & DISPLAY_CLOCKS[i].enable);
        value = is_running ? (value | DISPLAY_CLOCKS[i].running) : (value & ~DISPLAY_CLOCKS[i].running);
    }
    if (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_EN_CLI)
        value |= W218X_DISP_CLK_CNTL_UNK20;
    return value;
}

/* Raise the CRTC events of the frames that ended since the last call. */
void w218x_display_sync(W218xState *s) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!s->display_running || now < s->vblank_ns)
        return;

    int64_t frame_ns = display_get_frame_ns(s);
    s->vblank_ns += ((now - s->vblank_ns) / frame_ns + 1) * frame_ns;
    w218x_display_handle_vblank(s);
}

void w218x_display_update(W218xState *s) {
    bool is_running = display_is_running(s);

    if (is_running && !s->display_running)
        s->vblank_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + display_get_frame_ns(s);
    s->display_running = is_running;
    if (!display_is_enabled(s)) {
        s->mm[W218X_GRAPHIC_DB_BUF_CNTL / 4] &= ~W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
        s->mm[W218X_OV1_DB_BUF_CNTL / 4] &= ~W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
    }

    uint32_t pending = s->mm[W218X_GEN_INT_STATUS / 4];
    bool is_latch_awaited =
        display_is_latch_pending(s) && (s->command_fifo.wait_conditions & W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE);
    bool is_event_awaited = is_latch_awaited || (s->mm[W218X_GEN_INT_CNTL / 4] & ~pending & CRTC_EVENTS) != 0;
    if (is_running && is_event_awaited) {
        timer_mod(&s->vblank_timer, s->vblank_ns);
    } else {
        timer_del(&s->vblank_timer);
    }
}

static void display_handle_vblank_timer(void *opaque) {
    w218x_display_sync(opaque);
}

void w218x_display_init(W218xState *s) {
    timer_init_ns(&s->vblank_timer, QEMU_CLOCK_VIRTUAL, display_handle_vblank_timer, s);
}
