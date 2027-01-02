/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define CRTC_EVENTS (W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT | W218X_GEN_INT_STATUS_CRTC_VLINE_STAT)
/* Frames repeat without a trigger. */
#define CLOCK_MODE_CONTINUOUS (1u << W218X_TFT_CLI_CNTL_CLOCK_MODE_SHIFT)
#define SCAN_CLOCK_ENABLE (1u << W218X_DISP_CLK_CNTL_CLK_EN_SHIFT)

static uint32_t display_get_line_pixels(W218xState *s) {
    return (s->mm[W218X_CRTC_TOTAL / 4] & W218X_CRTC_TOTAL_CRTC_H_TOTAL) + 1;
}

static uint32_t display_get_first_line(W218xState *s) {
    return s->mm[W218X_ACTIVE_V_DISP / 4] & W218X_ACTIVE_V_DISP_ACTIVE_V_START;
}

static uint32_t display_get_end_line(W218xState *s) {
    return (s->mm[W218X_ACTIVE_V_DISP / 4] & W218X_ACTIVE_V_DISP_ACTIVE_V_END) >>
        W218X_ACTIVE_V_DISP_ACTIVE_V_END_SHIFT;
}

static bool display_is_streaming(W218xState *s) {
    return s->scan.mode == W218X_SCAN_CONTINUOUS || s->scan.mode == W218X_SCAN_TRIGGERED;
}

static uint32_t display_get_lines(W218xState *s) {
    uint32_t total = s->mm[W218X_CRTC_TOTAL / 4];
    uint32_t lines = ((total & W218X_CRTC_TOTAL_CRTC_V_TOTAL) >> W218X_CRTC_TOTAL_CRTC_V_TOTAL_SHIFT) + 1;

    return display_is_streaming(s) ? MAX(lines, display_get_end_line(s)) : lines;
}

static bool display_is_enabled(W218xState *s) {
    return (s->mm[W218X_GRAPHIC_CNTL / 4] & W218X_GRAPHIC_CNTL_EN_CRTC) != 0;
}

static enum W218xScanMode display_get_scan_mode(W218xState *s) {
    uint32_t port = s->mm[W218X_TFT_CLI_CNTL / 4];

    if (!display_is_enabled(s))
        return W218X_SCAN_OFF;
    if (!(port & W218X_TFT_CLI_CNTL_STREAM_EN))
        return W218X_SCAN_FREE;
    return (port & W218X_TFT_CLI_CNTL_CLOCK_MODE) == CLOCK_MODE_CONTINUOUS ? W218X_SCAN_CONTINUOUS
                                                                          : W218X_SCAN_TRIGGERED;
}

static bool display_is_clock_running(W218xState *s, uint32_t enable) {
    uint32_t clock_mode = s->mm[W218X_SCLK_CNTL / 4] & W218X_SCLK_CNTL_SCLK_FORCE_MUX;

    return clock_mode != W218X_SCLK_CNTL_SCLK_FORCE_MUX_GATED || (s->mm[W218X_DISP_CLK_CNTL / 4] & enable);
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

static bool display_is_latch_pending(W218xState *s, uint32_t offset) {
    return (s->mm[offset / 4] & W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE) != 0;
}

/* The WAIT_UNTIL conditions that the next frame releases. */
static uint32_t display_get_latch_conditions(W218xState *s) {
    uint32_t conditions = 0;

    if (display_is_latch_pending(s, W218X_GRAPHIC_DB_BUF_CNTL))
        conditions |= W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE | W218X_WAIT_UNTIL_WAIT_VSYNC;
    if (display_is_latch_pending(s, W218X_OV1_DB_BUF_CNTL))
        conditions |= W218X_WAIT_UNTIL_WAIT_OV1_DB_BUF_UPDATE | W218X_WAIT_UNTIL_WAIT_VSYNC;
    return conditions;
}

static void display_raise_events(W218xState *s, uint32_t events) {
    if (!events || s->scan.is_status_frozen)
        return;
    s->mm[W218X_GEN_INT_STATUS / 4] |= events;
    w218x_irq_update(s);
}

static uint32_t display_get_line_events(W218xState *s, uint32_t line) {
    uint32_t control = s->mm[W218X_DISP_INT_CNTL / 4];
    uint32_t blank_line =
        (control & W218X_DISP_INT_CNTL_VBLANK_INT_POL) ? display_get_end_line(s) : display_get_first_line(s);
    uint32_t events = 0;

    if (line == blank_line)
        events |= W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT;
    if (line == (control & W218X_DISP_INT_CNTL_VLINE_INT_POS))
        events |= W218X_GEN_INT_STATUS_CRTC_VLINE_STAT;
    return events;
}

static void display_begin_port_frame(W218xState *s) {
    uint32_t first_line = display_get_first_line(s);

    w218x_tft_cli_begin_frame(s, MAX(display_get_end_line(s), first_line) - first_line);
}

/* A frame takes the double-buffered registers with its first active line. */
static void display_begin_active_lines(W218xState *s) {
    uint32_t conditions = display_get_latch_conditions(s);

    w218x_layers_begin_frame(s);
    if (s->scan.mode == W218X_SCAN_CONTINUOUS || (display_is_streaming(s) && !s->tft_cli.lines_left))
        display_begin_port_frame(s);
    display_apply_latch(s, W218X_GRAPHIC_DB_BUF_CNTL);
    display_apply_latch(s, W218X_OV1_DB_BUF_CNTL);
    w218x_command_fifo_release(s, conditions & ~display_get_latch_conditions(s));
}

static void display_begin_line(W218xState *s) {
    display_raise_events(s, display_get_line_events(s, s->scan.line));
    if (s->scan.line == display_get_first_line(s))
        display_begin_active_lines(s);
}

/* Measured on a W2182: a stopped scan stays on its last line. */
static void display_finish_frame(W218xState *s) {
    if (s->scan.mode == W218X_SCAN_TRIGGERED && --s->scan.frames_left == 0) {
        s->scan.line = display_get_lines(s) - 1;
        s->scan.is_running = false;
        s->scan.is_stopping = false;
        return;
    }
    s->scan.line = 0;
    s->scan.frame++;
}

/* The line before @line has ended. A released command can write registers, so the scan state is complete by then. */
static void display_enter_line(W218xState *s, uint32_t line) {
    uint32_t ended_line = line - 1;
    bool is_streaming = display_is_streaming(s);
    bool is_line_active = ended_line >= display_get_first_line(s) && ended_line < display_get_end_line(s);
    bool is_frame_ended = is_streaming && is_line_active &&
        w218x_tft_cli_send_line(s, ended_line - display_get_first_line(s), s->scan.line_ns);

    if (is_streaming && line == display_get_end_line(s))
        w218x_overlay_end_frame(s);
    bool is_frame_sent = is_frame_ended && w218x_tft_cli_end_frame(s);
    s->scan.line = line;
    if (line >= display_get_lines(s))
        display_finish_frame(s);
    if (s->scan.is_running)
        display_begin_line(s);
    if (is_frame_sent)
        w218x_command_fifo_release(s, W218X_WAIT_UNTIL_WAIT_VSYNC);
}

/* The next line that has an event, or the end of the frame. */
static uint32_t display_get_next_event_line(W218xState *s) {
    uint32_t line = s->scan.line;
    uint32_t first_line = display_get_first_line(s);
    uint32_t end_line = display_get_end_line(s);
    uint32_t next_sent_line = MAX(line, first_line) + 1;
    uint32_t next = MAX(display_get_lines(s), line + 1);
    const uint32_t candidates[] = {
        first_line,
        end_line,
        s->mm[W218X_DISP_INT_CNTL / 4] & W218X_DISP_INT_CNTL_VLINE_INT_POS,
    };

    if (display_is_streaming(s) && next_sent_line <= end_line)
        next = next_sent_line;
    for (size_t i = 0; i < ARRAY_SIZE(candidates); i++) {
        if (candidates[i] > line)
            next = MIN(next, candidates[i]);
    }
    return next;
}

static int64_t display_get_next_event_ns(W218xState *s) {
    return s->scan.line_start_ns + (display_get_next_event_line(s) - s->scan.line) * s->scan.line_ns;
}

/* Frames that nobody watched repeat the events of the last one. */
static void display_skip_frames(W218xState *s, int64_t now) {
    int64_t frame_ns = display_get_lines(s) * s->scan.line_ns;
    int64_t frames = (now - s->scan.line_start_ns) / frame_ns;

    if (s->scan.mode == W218X_SCAN_FREE && frames > 1) {
        s->scan.line_start_ns += (frames - 1) * frame_ns;
        s->scan.frame += frames - 1;
    }
}

void w218x_display_sync(W218xState *s) {
    int64_t now = w218x_clock_get_ns(s);

    if (s->scan.is_running)
        display_skip_frames(s, now);
    while (s->scan.is_running) {
        int64_t event_ns = display_get_next_event_ns(s);

        if (event_ns > now) {
            /* A command released by an event may have moved the scan past @now. */
            int64_t lines = MAX(now - s->scan.line_start_ns, 0) / s->scan.line_ns;

            s->scan.line += lines;
            s->scan.line_start_ns += lines * s->scan.line_ns;
            return;
        }

        uint32_t line = display_get_next_event_line(s);
        s->scan.line_start_ns = event_ns;
        display_enter_line(s, line);
    }
}

uint32_t w218x_display_read_status(W218xState *s) {
    w218x_display_sync(s);

    uint32_t status = s->mm[W218X_GEN_STATUS / 4] &
        ~(W218X_GEN_STATUS_LINE | W218X_GEN_STATUS_ACTIVE_V | W218X_GEN_STATUS_CLI_CLK_SEL);
    uint32_t port = s->mm[W218X_TFT_CLI_CNTL / 4];
    uint32_t line = s->scan.is_status_frozen ? s->scan.frozen_line : s->scan.line;
    status |= line & W218X_GEN_STATUS_LINE;
    if (line > display_get_first_line(s) && line <= display_get_end_line(s))
        status |= W218X_GEN_STATUS_ACTIVE_V;

    bool has_cli_clock = (port & W218X_TFT_CLI_CNTL_STREAM_EN) && !(port & W218X_TFT_CLI_CNTL_CLOCK_MODE);
    if (has_cli_clock && !s->scan.is_running)
        status |= W218X_GEN_STATUS_CLI_CLK_SEL;
    return status;
}

struct DisplayClock {
    uint32_t enable;
    uint32_t running;
};

static const struct DisplayClock DISPLAY_CLOCKS[] = {
    { SCAN_CLOCK_ENABLE, W218X_DISP_CLK_CNTL_PCLK_RUNNING },
    { 2u << W218X_DISP_CLK_CNTL_CLK_EN_SHIFT, W218X_DISP_CLK_CNTL_UNK5 },
    { W218X_DISP_CLK_CNTL_UNK2, W218X_DISP_CLK_CNTL_UNK21 },
    { 1u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_SCLK_RUNNING },
    { 2u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_UNK7 },
    { 4u << W218X_DISP_CLK_CNTL_UNK16_SHIFT, W218X_DISP_CLK_CNTL_UNK20 },
};

uint32_t w218x_display_read_clock_control(W218xState *s) {
    uint32_t value = s->mm[W218X_DISP_CLK_CNTL / 4];

    for (size_t i = 0; i < ARRAY_SIZE(DISPLAY_CLOCKS); i++) {
        bool is_running = display_is_clock_running(s, DISPLAY_CLOCKS[i].enable);
        value = is_running ? (value | DISPLAY_CLOCKS[i].running) : (value & ~DISPLAY_CLOCKS[i].running);
    }
    if (s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_EN_CLI)
        value |= W218X_DISP_CLK_CNTL_UNK20;
    return value;
}

/*
 * Continuous frames start in the vertical blank. Measured on a W2182: without CLOCK_MODE the current frame, or in the
 * vertical blank the next one, is still sent completely before the port runs from the CLI clock.
 */
static void display_change_scan_mode(W218xState *s, enum W218xScanMode mode) {
    W218xScan *scan = &s->scan;
    bool was_continuous = scan->mode == W218X_SCAN_CONTINUOUS;
    bool has_frame = scan->mode == W218X_SCAN_TRIGGERED && scan->frames_left;
    bool was_streaming = display_is_streaming(s);

    scan->mode = mode;
    if (display_is_streaming(s) && !was_streaming)
        w218x_tft_cli_start_stream(s);
    scan->is_stopping = mode == W218X_SCAN_TRIGGERED && was_continuous;
    if (scan->is_stopping) {
        scan->frames_left = scan->line < display_get_end_line(s) ? 1 : 2;
        return;
    }
    scan->frames_left = 0;
    if (mode != W218X_SCAN_CONTINUOUS) {
        scan->line = 0;
        scan->is_running = false;
    } else if (!has_frame) {
        scan->line = display_get_end_line(s) % display_get_lines(s);
        scan->is_running = false;
    }
}

/* Measured on a W2182: without its clock the scan stops in its line, without UNK2 only the reported state does. */
static void display_update_clocks(W218xState *s) {
    W218xScan *scan = &s->scan;
    bool has_frames = scan->mode == W218X_SCAN_FREE || scan->mode == W218X_SCAN_CONTINUOUS || scan->frames_left;
    uint32_t pixel_hz = w218x_clock_get_pixel_hz(s);
    bool is_in_reset = (s->held_resets & W218X_RBBM_SOFT_RESET_SOFT_RESET_DISP) != 0;
    bool is_running = has_frames && pixel_hz && !is_in_reset && display_is_clock_running(s, SCAN_CLOCK_ENABLE);
    bool is_status_frozen = !display_is_clock_running(s, W218X_DISP_CLK_CNTL_UNK2);

    if (is_running && !scan->is_running)
        scan->line_start_ns = w218x_clock_get_ns(s);
    if (is_status_frozen && !scan->is_status_frozen)
        scan->frozen_line = scan->line;
    if (pixel_hz)
        scan->line_ns = muldiv64(display_get_line_pixels(s), NANOSECONDS_PER_SECOND, pixel_hz);
    scan->is_running = is_running;
    scan->is_status_frozen = is_status_frozen;
}

static bool display_is_event_awaited(W218xState *s) {
    uint32_t pending = s->mm[W218X_GEN_INT_STATUS / 4];
    bool is_latch_awaited = (s->command_fifo.wait_conditions & display_get_latch_conditions(s)) != 0;

    return is_latch_awaited || (s->mm[W218X_GEN_INT_CNTL / 4] & ~pending & CRTC_EVENTS) != 0;
}

static void display_schedule(W218xState *s) {
    bool is_awaited = display_is_streaming(s) || display_is_event_awaited(s);

    if (s->scan.is_running && is_awaited && s->power.mode != W218X_POWER_SUSPEND) {
        timer_mod(&s->scan.timer, s->power.slept_ns + display_get_next_event_ns(s));
    } else {
        timer_del(&s->scan.timer);
    }
}

void w218x_display_update(W218xState *s) {
    enum W218xScanMode mode = display_get_scan_mode(s);
    bool is_first_line = mode != s->scan.mode && mode == W218X_SCAN_FREE;

    if (mode != s->scan.mode)
        display_change_scan_mode(s, mode);
    if (mode == W218X_SCAN_OFF) {
        s->mm[W218X_GRAPHIC_DB_BUF_CNTL / 4] &= ~W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
        s->mm[W218X_OV1_DB_BUF_CNTL / 4] &= ~W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE;
    }
    display_update_clocks(s);
    if (is_first_line && s->scan.is_running)
        display_begin_line(s);
    display_schedule(s);
}

/*
 * Measured on a W2182: a trigger does not move a running scan. The port counts the lines of a whole frame from the
 * current one, so the rest of them comes from the next scan.
 */
void w218x_display_trigger_frame(W218xState *s) {
    w218x_display_sync(s);
    if (s->scan.mode != W218X_SCAN_TRIGGERED || s->scan.is_stopping)
        return;

    s->tft_cli.lines_left = 0;
    if (s->scan.is_running) {
        uint32_t first_line = display_get_first_line(s);

        s->scan.frames_left = s->scan.line > first_line ? 2 : 1;
        if (s->scan.line >= first_line && s->scan.line < display_get_end_line(s))
            display_begin_port_frame(s);
        return;
    }

    s->scan.frames_left = 1;
    s->scan.line = 0;
    s->scan.is_running = false;
    display_update_clocks(s);
    if (s->scan.is_running)
        display_begin_line(s);
    display_schedule(s);
}

bool w218x_display_get_stream_position(W218xState *s, W218xScanPosition *position) {
    w218x_display_sync(s);
    if (!display_is_streaming(s) || !s->scan.is_running || s->scan.line >= display_get_end_line(s))
        return false;

    *position = (W218xScanPosition) {
        .is_active = s->scan.line >= display_get_first_line(s),
        .active_line = s->scan.line - display_get_first_line(s),
        .time_ns = w218x_clock_get_ns(s) - s->scan.line_start_ns,
        .line_ns = s->scan.line_ns,
        .line_pixels = display_get_line_pixels(s),
    };
    return true;
}

/* Measured on a W2182: the LINE counter, which the scan state follows, is one line ahead of the pads. */
bool w218x_display_get_crtc_point(W218xState *s, int64_t time_ns, W218xCrtcPoint *point) {
    uint32_t line_pixels = display_get_line_pixels(s);
    uint32_t lines = display_get_lines(s);

    w218x_display_sync(s);
    if (!s->scan.is_running)
        return false;

    int64_t line_ns = s->scan.line_ns;
    int64_t position_ns = ((int64_t) s->scan.line - 1) * line_ns + time_ns - s->scan.line_start_ns;
    uint64_t frame = s->scan.frame;

    for (; position_ns < 0; frame--)
        position_ns += lines * line_ns;

    uint64_t half_pixels = muldiv64(position_ns, line_pixels * 2, line_ns);
    uint32_t pixels = half_pixels / 2;
    *point = (W218xCrtcPoint) {
        .frame = frame,
        .lines = lines,
        .line_pixels = line_pixels,
        .line = pixels / line_pixels,
        .pixel = pixels % line_pixels,
        .is_first_half = !(half_pixels & 1),
    };
    return true;
}

static void display_handle_timer(void *opaque) {
    W218xState *s = opaque;

    w218x_display_sync(s);
    display_schedule(s);
}

void w218x_display_init(W218xState *s) {
    timer_init_ns(&s->scan.timer, QEMU_CLOCK_VIRTUAL, display_handle_timer, s);
}
