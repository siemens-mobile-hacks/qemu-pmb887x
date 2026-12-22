/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define LCD_TYPE_TFT_CLI 3
/* The line of the VLINE event is unknown; it is set with the vertical blank. */
#define CRTC_EVENTS (W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT | W218X_GEN_INT_STATUS_CRTC_VLINE_STAT)
#define TFT_CLI_CONTINUOUS (1u << W218X_TFT_CLI_CNTL_CLOCK_MODE_SHIFT)

static int64_t display_get_frame_ns(W218xState *s) {
    uint32_t total = s->mm[W218X_CRTC_TOTAL / 4];
    uint32_t pixels = (total & W218X_CRTC_TOTAL_CRTC_H_TOTAL) + 1;
    uint32_t lines = ((total & W218X_CRTC_TOTAL_CRTC_V_TOTAL) >> W218X_CRTC_TOTAL_CRTC_V_TOTAL_SHIFT) + 1;
    uint32_t pixel_clock = s->mm[W218X_PCLK_SCLK_CNTL / 4];
    uint32_t divider =
        ((pixel_clock & W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV) >> W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV_SHIFT) + 1;

    return muldiv64((uint64_t) pixels * lines * divider, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s));
}

static bool display_is_running(W218xState *s) {
    if (!(s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_EN_CRTC))
        return false;
    if ((s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_LCD_TYPE) != LCD_TYPE_TFT_CLI)
        return true;
    return (s->mm[W218X_TFT_CLI_CNTL / 4] & TFT_CLI_CONTINUOUS) != 0;
}

uint32_t w218x_display_read_status(W218xState *s) {
    uint32_t cli = s->mm[W218X_TFT_CLI_CNTL / 4];
    bool is_cli_clocked = (cli & W218X_TFT_CLI_CNTL_STREAM_EN) && !(cli & W218X_TFT_CLI_CNTL_CLOCK_MODE);
    uint32_t status = s->mm[W218X_GEN_STATUS / 4] & ~W218X_GEN_STATUS_CLI_CLK_SEL;

    return is_cli_clocked ? status | W218X_GEN_STATUS_CLI_CLK_SEL : status;
}

/* Latch the CRTC events of the frames that ended since the last call. */
void w218x_display_sync(W218xState *s) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!s->display_running || now < s->vblank_ns)
        return;

    int64_t frame_ns = display_get_frame_ns(s);
    s->mm[W218X_GEN_INT_STATUS / 4] |= CRTC_EVENTS;
    s->vblank_ns += ((now - s->vblank_ns) / frame_ns + 1) * frame_ns;
    w218x_irq_update(s);
}

void w218x_display_update(W218xState *s) {
    bool is_running = display_is_running(s);

    if (is_running && !s->display_running)
        s->vblank_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + display_get_frame_ns(s);
    s->display_running = is_running;

    uint32_t pending = s->mm[W218X_GEN_INT_STATUS / 4];
    bool is_event_awaited = (s->mm[W218X_GEN_INT_CNTL / 4] & ~pending & CRTC_EVENTS) != 0;
    if (is_running && is_event_awaited) {
        timer_mod(&s->vblank_timer, s->vblank_ns);
    } else {
        timer_del(&s->vblank_timer);
    }
}

static void display_handle_vblank(void *opaque) {
    w218x_display_sync(opaque);
}

void w218x_display_init(W218xState *s) {
    timer_init_ns(&s->vblank_timer, QEMU_CLOCK_VIRTUAL, display_handle_vblank, s);
}
