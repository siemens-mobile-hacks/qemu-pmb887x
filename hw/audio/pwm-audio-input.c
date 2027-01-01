/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/audio/pwm-audio-input.h"

#define PWM_AUDIO_RATE_HZ 48000
#define PWM_AUDIO_BATCH_MS 5
#define PWM_AUDIO_BUFFER_MS 60
#define PWM_AUDIO_DC_CUTOFF_HZ 20

/* The output has no DC level: an idle pin is silent. */
static int16_t pwm_audio_input_remove_dc(PWMAudioInput *s, int32_t level) {
    const double pole = 1.0 - 2.0 * M_PI * PWM_AUDIO_DC_CUTOFF_HZ / PWM_AUDIO_RATE_HZ;

    if (!s->is_dc_primed) {
        s->is_dc_primed = true;
        s->dc_last_level = level;
        s->dc_output = 0;
    }
    s->dc_output = level - s->dc_last_level + pole * s->dc_output;
    s->dc_last_level = level;
    return lround(MIN(MAX(s->dc_output, INT16_MIN), INT16_MAX));
}

static void pwm_audio_input_render(PWMAudioInput *s, int64_t now) {
    int16_t frames[PWM_AUDIO_RATE_HZ * PWM_AUDIO_BATCH_MS / 1000];
    uint64_t high_ns = pwm_signal_high_time_ns(&s->signal, s->last_ns);
    size_t count = 0;

    while (s->last_ns < now) {
        uint32_t duration = NANOSECONDS_PER_SECOND + s->remainder;
        uint32_t frame_ns = duration / PWM_AUDIO_RATE_HZ;
        int64_t end_ns = s->frame_start_ns + frame_ns;
        s->last_ns = MIN(now, end_ns);
        uint64_t total_ns = pwm_signal_high_time_ns(&s->signal, s->last_ns);
        s->high_ns += total_ns - high_ns;
        high_ns = total_ns;
        if (now < end_ns)
            break;

        int32_t level = s->is_audible ? (int64_t) INT16_MAX * s->high_ns / frame_ns : 0;
        frames[count++] = pwm_audio_input_remove_dc(s, level);
        s->frame_start_ns = end_ns;
        s->remainder = duration % PWM_AUDIO_RATE_HZ;
        s->high_ns = 0;
        if (count == ARRAY_SIZE(frames)) {
            audio_router_write(s->router, s->input, 0, frames, count);
            count = 0;
        }
    }
    if (count)
        audio_router_write(s->router, s->input, 0, frames, count);
}

static void pwm_audio_input_handle_timer(void *opaque) {
    PWMAudioInput *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    pwm_audio_input_render(s, now);
    timer_mod_ns(&s->timer, now + PWM_AUDIO_BATCH_MS * SCALE_MS);
}

static void pwm_audio_input_handle_signal(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns) {
    PWMAudioInput *s = container_of(port, PWMAudioInput, port);

    if (timer_pending(&s->timer))
        pwm_audio_input_render(s, now_ns);
    s->signal = *signal;
}

static void pwm_audio_input_start(PWMAudioInput *s, int64_t now) {
    AudioLineFormat format = {
        .sample_rate_hz = PWM_AUDIO_RATE_HZ,
        .channels = 1,
        .packet_ms = PWM_AUDIO_BATCH_MS,
        .buffer_ms = PWM_AUDIO_BUFFER_MS,
    };

    s->last_ns = now;
    s->frame_start_ns = now;
    s->remainder = PWM_AUDIO_RATE_HZ - 1;
    s->high_ns = 0;
    s->is_dc_primed = false;
    audio_router_start(s->router, s->input, 0, &format);
    timer_mod_ns(&s->timer, now + PWM_AUDIO_BATCH_MS * SCALE_MS);
}

void pwm_audio_input_update(PWMAudioInput *s, bool is_enabled, bool is_audible) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    bool is_running = timer_pending(&s->timer);

    if (is_running)
        pwm_audio_input_render(s, now);
    s->is_audible = is_audible;
    if (is_enabled && !is_running) {
        pwm_audio_input_start(s, now);
    } else if (!is_enabled && is_running) {
        timer_del(&s->timer);
        audio_router_stop(s->router, s->input, 0);
    }
}

void pwm_audio_input_reset(PWMAudioInput *s) {
    timer_del(&s->timer);
    s->is_audible = false;
}

void pwm_audio_input_init(PWMAudioInput *s, DeviceState *dev, const char *line, AudioRouter *router, unsigned input) {
    s->router = router;
    s->input = input;
    timer_init_ns(&s->timer, QEMU_CLOCK_VIRTUAL, pwm_audio_input_handle_timer, s);
    pwm_sink_port_init(&s->port, dev, line, pwm_audio_input_handle_signal);
    pwm_sink_port_add_pin(&s->port, line);
}

void pwm_audio_input_finalize(PWMAudioInput *s) {
    timer_deinit(&s->timer);
}
