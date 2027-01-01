/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"

#include "regs.h"
#include "w218x.h"

/* The signal registers keep their positions in the fields of CRTC_LS. */
#define POSITION_BITS 11
#define WINDOW_START_SHIFT W218X_CRTC_LS_LS_START_SHIFT
#define WINDOW_END_SHIFT W218X_CRTC_LS_LS_END_SHIFT
/* LCD_TYPE of the last panel with a clock that never stops. */
#define LCD_TYPE_TFT_LAST 3
#define SS_DELAY_PIXELS 2
#define FRAME_ADVANCE_PIXELS 2
#define SERIAL_WORDS 3
#define SERIAL_WORD_BITS 16
#define SERIAL_IDLE_LINES 2
#define SERIAL_WORD_CLOCKS (SERIAL_WORD_BITS + 1)
#define SERIAL_WORD_LINES (SERIAL_IDLE_LINES + SERIAL_WORD_CLOCKS)
#define SERIAL_WORD1 0x1000
#define SERIAL_WORD2 0x2000
#define SERIAL_WORD3 0x8000
#define SERIAL_DATA_SHIFT 2

typedef struct RefreshState RefreshState;

/* The partial refresh cycle: the refreshed frames, then the skipped ones. @line counts the lines of the cycle. */
struct RefreshState {
    bool is_partial;
    bool is_skipped;
    uint64_t cycle;
    uint32_t line;
    uint32_t cycle_lines;
    uint32_t last_refreshed_frame_line;
};

static const uint8_t ECK_LINES[] = { 1, 2, 4, 5, 8, 1, 1, 1 };

/* A window with its end before its start goes on into the next period. */
static bool crtc_is_between(uint32_t position, uint32_t start, uint32_t end) {
    if (start <= end)
        return position >= start && position < end;
    return position >= start || position < end;
}

static bool crtc_is_in_window(uint32_t position, uint32_t window) {
    return crtc_is_between(position, extract32(window, WINDOW_START_SHIFT, POSITION_BITS),
        extract32(window, WINDOW_END_SHIFT, POSITION_BITS));
}

static W218xCrtcPoint crtc_move_point(const W218xCrtcPoint *point, int pixels) {
    uint32_t frame_pixels = point->lines * point->line_pixels;
    int64_t position = (int64_t) (point->line * point->line_pixels) + point->pixel + pixels;
    W218xCrtcPoint moved = *point;

    if (position < 0) {
        position += frame_pixels;
        moved.frame--;
    } else if (position >= frame_pixels) {
        position -= frame_pixels;
        moved.frame++;
    }
    moved.line = position / point->line_pixels;
    moved.pixel = position % point->line_pixels;
    return moved;
}

static RefreshState crtc_get_refresh_state(W218xState *s, const W218xCrtcPoint *point) {
    uint32_t control = s->mm[W218X_REFRESH_CNTL / 4];
    uint32_t refreshed =
        ((control & W218X_REFRESH_CNTL_REF_FRAME) >> W218X_REFRESH_CNTL_REF_FRAME_SHIFT) + 1;
    uint32_t skipped =
        ((control & W218X_REFRESH_CNTL_NREF_FRAME) >> W218X_REFRESH_CNTL_NREF_FRAME_SHIFT) + 1;

    if (!(control & W218X_REFRESH_CNTL_REF_CNTL))
        return (RefreshState) { };

    uint64_t frames = point->frame - s->panel.first_refresh_frame;
    uint32_t cycle_frame = frames % (refreshed + skipped);
    return (RefreshState) {
        .is_partial = true,
        .is_skipped = cycle_frame >= refreshed,
        .cycle = frames / (refreshed + skipped),
        .line = cycle_frame * point->lines + point->line,
        .cycle_lines = (refreshed + skipped) * point->lines,
        .last_refreshed_frame_line = (refreshed - 1) * point->lines,
    };
}

static bool crtc_is_active(W218xState *s, const W218xCrtcPoint *point) {
    return crtc_is_in_window(point->pixel, s->mm[W218X_ACTIVE_H_DISP / 4]) &&
        crtc_is_in_window(point->line, s->mm[W218X_ACTIVE_V_DISP / 4]);
}

static bool crtc_get_dclk(W218xState *s, const W218xCrtcPoint *point, const RefreshState *refresh) {
    uint32_t type = s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_LCD_TYPE;
    bool is_running = !refresh->is_skipped && (type <= LCD_TYPE_TFT_LAST || crtc_is_active(s, point));
    bool is_inverted = (s->mm[W218X_CRTC_DCLK / 4] & W218X_CRTC_DCLK_DCLK_POL) != 0;

    return (is_running && point->is_first_half) != is_inverted;
}

static bool crtc_get_ss(W218xState *s, const W218xCrtcPoint *point) {
    uint32_t control = s->mm[W218X_CRTC_SS / 4];
    bool is_inverted = (control & W218X_CRTC_SS_SS_POL) != 0;

    if (s->mm[W218X_LCD_FORMAT / 4] & W218X_LCD_FORMAT_HR_TFT) {
        bool is_high = (control & W218X_CRTC_SS_SS_EN) && crtc_is_in_window(point->pixel, control);
        return is_high != is_inverted;
    }

    W218xCrtcPoint delayed = crtc_move_point(point, -SS_DELAY_PIXELS);
    return crtc_is_active(s, &delayed) != is_inverted;
}

static bool crtc_get_line_signal(uint32_t control, uint32_t enable, uint32_t polarity, const W218xCrtcPoint *point) {
    if (!(control & enable))
        return false;
    return crtc_is_in_window(point->pixel, control) != ((control & polarity) != 0);
}

static bool crtc_get_gs(W218xState *s, const W218xCrtcPoint *point, const RefreshState *refresh) {
    uint32_t control = s->mm[W218X_CRTC_GS / 4];
    uint32_t lines = s->mm[W218X_CRTC_VPOS_GS / 4];
    uint32_t first_line = lines & W218X_CRTC_VPOS_GS_GS_VPOS_START;
    uint32_t last_line = (lines & W218X_CRTC_VPOS_GS_GS_VPOS_END) >> W218X_CRTC_VPOS_GS_GS_VPOS_END_SHIFT;
    uint32_t start = (first_line * point->line_pixels) + (control & W218X_CRTC_GS_GS_START);
    uint32_t end =
        (last_line * point->line_pixels) + ((control & W218X_CRTC_GS_GS_END) >> W218X_CRTC_GS_GS_END_SHIFT);
    uint32_t position = (point->line * point->line_pixels) + point->pixel;

    if (!(control & W218X_CRTC_GS_GS_EN))
        return false;

    bool is_high = !refresh->is_skipped && crtc_is_between(position, start, end);
    return is_high != ((control & W218X_CRTC_GS_GS_POL) != 0);
}

/* A FRAME signal with its end before its start lasts almost until the same line of the next frame. */
static bool crtc_get_frame(W218xState *s, const W218xCrtcPoint *point) {
    uint32_t control = s->mm[W218X_CRTC_FRAME / 4];
    uint32_t line_position =
        (s->mm[W218X_CRTC_FRAME_VPOS / 4] & W218X_CRTC_FRAME_VPOS_CRTC_FR_VPOS) * point->line_pixels;
    uint32_t start = line_position + (control & W218X_CRTC_FRAME_CRTC_FR_START);
    uint32_t end =
        line_position + ((control & W218X_CRTC_FRAME_CRTC_FR_END) >> W218X_CRTC_FRAME_CRTC_FR_END_SHIFT);
    W218xCrtcPoint advanced = crtc_move_point(point, FRAME_ADVANCE_PIXELS);
    uint32_t position = (advanced.line * advanced.line_pixels) + advanced.pixel;

    return (control & W218X_CRTC_FRAME_CRTC_FRAME_EN) && crtc_is_between(position, start, end);
}

static bool crtc_get_ps1(W218xState *s, const W218xCrtcPoint *point, const RefreshState *refresh) {
    uint32_t control = s->mm[W218X_CRTC_PS1_ACTIVE / 4];
    bool is_high = (control & W218X_CRTC_PS1_ACTIVE_PS1_EN) && !refresh->is_skipped &&
        crtc_is_in_window(point->pixel, control);

    return is_high != ((control & W218X_CRTC_PS1_ACTIVE_PS1_POL) != 0);
}

/* Measured on a W2182: every frame starts with the other level, so an even number of lines hides one change. */
static bool crtc_get_rev(W218xState *s, const W218xCrtcPoint *point) {
    uint32_t control = s->mm[W218X_CRTC_REV / 4];
    int change_pixel = control & W218X_CRTC_REV_REV_POS;
    uint32_t skipped_frame_lines =
        ((control & W218X_CRTC_REV_REV_FREQ_NREF) >> W218X_CRTC_REV_REV_FREQ_NREF_SHIFT) + 1;

    if (!(control & W218X_CRTC_REV_REV_EN))
        return false;

    W218xCrtcPoint changed = crtc_move_point(point, -change_pixel);
    RefreshState refresh = crtc_get_refresh_state(s, &changed);
    uint32_t changes = changed.line / (refresh.is_skipped ? skipped_frame_lines : 1);
    return ((changed.frame + changes) & 1) != 0;
}

/* ECK runs from the rise of PSK and ends its last high phase after the fall of PSK. */
static bool crtc_get_eck(W218xState *s, const W218xCrtcPoint *point, const RefreshState *refresh) {
    uint32_t control = s->mm[W218X_CRTC_ECK / 4];
    uint32_t psk = s->mm[W218X_CRTC_PSK / 4];
    uint32_t period = ECK_LINES[control & W218X_CRTC_ECK_ECK_FREQ1];
    bool is_psk_inverted = (psk & W218X_CRTC_PSK_PSK_POL) != 0;

    if (!(control & W218X_CRTC_ECK_ECK_EN))
        return false;
    if (!refresh->is_partial || !(psk & W218X_CRTC_PSK_PSK_EN))
        return is_psk_inverted && !(((point->frame * point->lines + point->line) / period) & 1);

    uint32_t window_start = psk & W218X_CRTC_PSK_PSK_VSTART;
    uint32_t window_end = refresh->last_refreshed_frame_line +
        ((psk & W218X_CRTC_PSK_PSK_VEND) >> W218X_CRTC_PSK_PSK_VEND_SHIFT);
    uint32_t rise = (is_psk_inverted ? window_start : window_end) % refresh->cycle_lines;
    uint32_t fall = (is_psk_inverted ? window_end : window_start) % refresh->cycle_lines;
    uint32_t high_lines = (fall + refresh->cycle_lines - rise) % refresh->cycle_lines;
    uint32_t phase = (refresh->line + refresh->cycle_lines - rise) % refresh->cycle_lines / period;
    return !(phase & 1) && phase * period < high_lines;
}

/* Every second refresh cycle ends the signal at the other line. */
static bool crtc_get_cv4(W218xState *s, const RefreshState *refresh) {
    uint32_t control = s->mm[W218X_CRTC_CV4_START / 4];
    uint32_t ends = s->mm[W218X_CRTC_CV4_END / 4];
    uint32_t end = (refresh->cycle & 1)
        ? (ends & W218X_CRTC_CV4_END_CV4_VEND2) >> W218X_CRTC_CV4_END_CV4_VEND2_SHIFT
        : (ends & W218X_CRTC_CV4_END_CV4_VEND1);
    bool is_high = true;

    if (refresh->is_partial && (control & W218X_CRTC_CV4_START_CV4_EN)) {
        is_high = crtc_is_between(refresh->line, control & W218X_CRTC_CV4_START_CV4_VSTART,
            refresh->last_refreshed_frame_line + end);
    }
    return is_high != ((control & W218X_CRTC_CV4_START_CV4_POL) != 0);
}

/* The data changes when the clock falls. */
static void crtc_get_serial_port(W218xState *s, int64_t time_ns, W218xCrtcSignals *signals) {
    uint32_t value = s->panel.serial_value;
    uint32_t data1 = (value & W218X_MMREG_468_DATA1) >> W218X_MMREG_468_DATA1_SHIFT;
    uint32_t data2 = (value & W218X_MMREG_468_DATA2) >> W218X_MMREG_468_DATA2_SHIFT;
    const uint32_t words[SERIAL_WORDS] = {
        SERIAL_WORD1 | (data1 << SERIAL_DATA_SHIFT),
        SERIAL_WORD2 | (data2 << SERIAL_DATA_SHIFT),
        SERIAL_WORD3,
    };
    int64_t half_line = (time_ns - s->panel.serial_start_ns) * 2 / s->scan.line_ns;
    int64_t line = half_line / 2;
    int bit = line % SERIAL_WORD_LINES - SERIAL_IDLE_LINES;

    if (!s->panel.is_serial_started || half_line < 0 || line >= SERIAL_WORDS * SERIAL_WORD_LINES || bit < 0)
        return;
    signals->serial_clock = half_line & 1;
    signals->serial_data = bit < SERIAL_WORD_BITS &&
        extract32(words[line / SERIAL_WORD_LINES], SERIAL_WORD_BITS - 1 - bit, 1);
}

/* Measured on a W2182: without the scan only the polarity bits of DCLK, SS, PS1 and CV4 still count. */
W218xCrtcSignals w218x_crtc_get_idle_signals(W218xState *s) {
    return (W218xCrtcSignals) {
        .dclk = !(s->mm[W218X_CRTC_DCLK / 4] & W218X_CRTC_DCLK_DCLK_POL),
        .ss = (s->mm[W218X_CRTC_SS / 4] & W218X_CRTC_SS_SS_POL) != 0,
        .ps1 = (s->mm[W218X_CRTC_PS1_ACTIVE / 4] & W218X_CRTC_PS1_ACTIVE_PS1_POL) != 0,
        .cv4 = !(s->mm[W218X_CRTC_CV4_START / 4] & W218X_CRTC_CV4_START_CV4_POL),
    };
}

W218xCrtcSignals w218x_crtc_get_signals(W218xState *s) {
    int64_t time_ns = w218x_clock_get_access_ns(s);
    W218xCrtcPoint point;

    if (!w218x_display_get_crtc_point(s, time_ns, &point))
        return w218x_crtc_get_idle_signals(s);

    RefreshState refresh = crtc_get_refresh_state(s, &point);
    bool ls = crtc_get_line_signal(
        s->mm[W218X_CRTC_LS / 4], W218X_CRTC_LS_LS_EN, W218X_CRTC_LS_LS_POL, &point);
    bool gclk = crtc_get_line_signal(
        s->mm[W218X_CRTC_GCLK / 4], W218X_CRTC_GCLK_GCLK_EN, W218X_CRTC_GCLK_GCLK_POL, &point);
    W218xCrtcSignals signals = {
        .dclk = crtc_get_dclk(s, &point, &refresh),
        .ss = crtc_get_ss(s, &point),
        .ls = ls && !refresh.is_skipped,
        .gs = crtc_get_gs(s, &point, &refresh),
        .gclk = gclk && !refresh.is_skipped,
        .goe = crtc_get_line_signal(
            s->mm[W218X_CRTC_GOE / 4], W218X_CRTC_GOE_GOE_EN, W218X_CRTC_GOE_GOE_POL, &point),
        .frame = crtc_get_frame(s, &point),
        .ps1 = crtc_get_ps1(s, &point, &refresh),
        .rev = crtc_get_rev(s, &point),
        .eck = crtc_get_eck(s, &point, &refresh),
        .cv4 = crtc_get_cv4(s, &refresh),
    };
    crtc_get_serial_port(s, time_ns, &signals);
    return signals;
}

void w218x_crtc_write_refresh_control(W218xState *s) {
    W218xCrtcPoint point;

    if (w218x_display_get_crtc_point(s, w218x_clock_get_access_ns(s), &point))
        s->panel.first_refresh_frame = point.frame;
}

void w218x_crtc_write_serial_port(W218xState *s, uint32_t value) {
    bool has_start = (value & W218X_MMREG_468_START) != 0;
    bool is_started = has_start && !s->panel.has_serial_start;

    s->panel.has_serial_start = has_start;
    if (!is_started)
        return;

    int64_t time_ns = w218x_clock_get_access_ns(s);
    W218xCrtcPoint point;
    s->panel.is_serial_started = w218x_display_get_crtc_point(s, time_ns, &point);
    if (!s->panel.is_serial_started)
        return;
    s->panel.serial_value = value;
    s->panel.serial_start_ns =
        time_ns + muldiv64(point.line_pixels - point.pixel, s->scan.line_ns, point.line_pixels);
}
