/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"
#include "hw/core/irq.h"

#include "regs.h"
#include "w218x.h"

#define PWM_CHANNELS 4
#define PWM_COUNTER_DIVIDER 16
#define PWM_DUTY_BITS 4
#define PWM_PERIOD_LOW_BITS 16
#define PWM_PERIOD_HIGH_BITS 8
#define FLASH_IN_PIN 3

typedef struct GpioGroupConfig GpioGroupConfig;
typedef struct PwmConfig PwmConfig;

/* The three groups share the field layout of GPIO_DATA, GPIO_CNTL1 and GPIO_CNTL2. */
struct GpioGroupConfig {
    const char *pin_format;
    uint8_t first_pin;
    uint16_t data;
    uint16_t pad_control;
    uint16_t input;
};

/* A PWM channel and the pin of the second group that it drives. */
struct PwmConfig {
    uint16_t control;
    uint8_t pin;
    uint32_t function_mask;
    uint32_t function_pwm;
};

static const GpioGroupConfig GROUP_CONFIGS[W218X_GPIO_GROUPS] = {
    [W218X_GPIO_GROUP_0] = { "GPIO%d", 0, W218X_GPIO_DATA, W218X_GPIO_CNTL1, W218X_GPIO_CNTL2 },
    [W218X_GPIO_GROUP_16] = { "GPIO%d", 16, W218X_GPIO_DATA2, W218X_GPIO_CNTL3, W218X_GPIO_CNTL4 },
    [W218X_GPIO_GROUP_C] = { "GPIOC%d", 0, W218X_GPIOC_DATA, W218X_GPIOC_CNTL1, W218X_GPIOC_CNTL2 },
};

static const PwmConfig PWM_CONFIGS[PWM_CHANNELS] = {
    { W218X_PWM_CNTL, 0, W218X_GPIO_FUNC2_GPIO16_FUNC, W218X_GPIO_FUNC2_GPIO16_FUNC_PWM },
    { W218X_PWM_CNTL2, 1, W218X_GPIO_FUNC2_GPIO17_FUNC, W218X_GPIO_FUNC2_GPIO17_FUNC_PWM },
    { W218X_PWM_CNTL3, 2, W218X_GPIO_FUNC2_GPIO18_FUNC, W218X_GPIO_FUNC2_GPIO18_FUNC_PWM },
    { W218X_PWM_CNTL4, 3, W218X_GPIO_FUNC2_GPIO19_FUNC, W218X_GPIO_FUNC2_GPIO19_FUNC_PWM },
};

static bool pwm_is_routed(W218xState *s, const PwmConfig *config) {
    return (s->mm[W218X_GPIO_FUNC2 / 4] & config->function_mask) == config->function_pwm;
}

static uint32_t pwm_get_period(W218xState *s, int channel) {
    uint32_t low = s->mm[PWM_CONFIGS[channel].control / 4] & W218X_PWM_CNTL_PWM_REF_DIV;
    uint32_t high =
        extract32(s->mm[W218X_PWM_PERIOD_HI / 4], channel * PWM_PERIOD_HIGH_BITS, PWM_PERIOD_HIGH_BITS);

    return low | (high << PWM_PERIOD_LOW_BITS);
}

/* Counts of the high part of the period; 0 for a stopped channel. */
static uint32_t pwm_get_high_counts(W218xState *s, int channel) {
    uint32_t control = s->mm[PWM_CONFIGS[channel].control / 4];
    uint32_t duty = extract32(control, W218X_PWM_CNTL_PWM_DUTY_CNTL_SHIFT, PWM_DUTY_BITS);

    if (!(control & W218X_PWM_CNTL_EN_PWM) || !(s->mm[W218X_CLI_CNTL / 4] & W218X_CLI_CNTL_EN_CLI))
        return 0;
    return ((uint64_t) pwm_get_period(s, channel) * duty) >> PWM_DUTY_BITS;
}

static uint32_t pwm_get_counter_hz(W218xState *s) {
    return w218x_clock_get_reference_hz(s) / PWM_COUNTER_DIVIDER;
}

static bool pwm_get_level(W218xState *s, int channel, uint64_t counter) {
    uint32_t high_counts = pwm_get_high_counts(s, channel);

    return high_counts && counter % pwm_get_period(s, channel) < high_counts;
}

static uint32_t gpio_get_outputs(W218xState *s, enum W218xGpioGroup group) {
    return s->mm[GROUP_CONFIGS[group].data / 4] >> W218X_GPIO_DATA_GIO_OE_SHIFT;
}

static uint32_t gpio_get_driven_levels(W218xState *s, enum W218xGpioGroup group, uint64_t pwm_counter) {
    uint32_t levels = s->mm[GROUP_CONFIGS[group].data / 4] & W218X_GPIO_DATA_GIO_OUT;

    if (group == W218X_GPIO_GROUP_16) {
        for (int i = 0; i < PWM_CHANNELS; i++) {
            if (pwm_is_routed(s, &PWM_CONFIGS[i]))
                levels = deposit32(levels, PWM_CONFIGS[i].pin, 1, pwm_get_level(s, i, pwm_counter));
        }
    }
    return w218x_flash_override_levels(s, group, levels);
}

static uint64_t gpio_get_pwm_counter(W218xState *s) {
    return muldiv64(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), pwm_get_counter_hz(s), NANOSECONDS_PER_SECOND);
}

uint32_t w218x_gpio_read(W218xState *s, enum W218xGpioGroup group) {
    const GpioGroupConfig *config = &GROUP_CONFIGS[group];
    uint32_t outputs = gpio_get_outputs(s, group);
    uint32_t driven = gpio_get_driven_levels(s, group, gpio_get_pwm_counter(s));
    uint32_t levels = (driven & outputs) | (s->gpio.external_levels[group] & ~outputs);
    uint32_t receivers = s->mm[config->pad_control / 4] >> W218X_GPIO_CNTL1_GIO_SCHMEN_SHIFT;

    return (s->mm[config->input / 4] & ~W218X_GPIO_CNTL2_GIO_IN) | (levels & receivers);
}

/* Only a PWM channel that drives a connected pin needs an event per edge. */
static void gpio_schedule_pwm_edge(W218xState *s, uint64_t counter) {
    uint32_t outputs = gpio_get_outputs(s, W218X_GPIO_GROUP_16);
    uint64_t next_edge = UINT64_MAX;

    for (int i = 0; i < PWM_CHANNELS; i++) {
        const PwmConfig *config = &PWM_CONFIGS[i];
        uint32_t high_counts = pwm_get_high_counts(s, i);
        bool is_driving = s->gpio.pins[W218X_GPIO_GROUP_16][config->pin].out && (outputs & BIT(config->pin));

        if (!high_counts || !is_driving || !pwm_is_routed(s, config))
            continue;

        uint32_t period = pwm_get_period(s, i);
        uint32_t phase = counter % period;
        next_edge = MIN(next_edge, counter + (phase < high_counts ? high_counts : period) - phase);
    }

    if (next_edge == UINT64_MAX) {
        timer_del(&s->gpio.pwm_timer);
        return;
    }
    timer_mod(&s->gpio.pwm_timer, muldiv64_round_up(next_edge, NANOSECONDS_PER_SECOND, pwm_get_counter_hz(s)));
}

static void gpio_update_flash_input(W218xState *s) {
    w218x_flash_handle_input(s, (w218x_gpio_read(s, W218X_GPIO_GROUP_16) & BIT(FLASH_IN_PIN)) != 0);
}

void w218x_gpio_update(W218xState *s) {
    uint64_t pwm_counter = gpio_get_pwm_counter(s);

    for (int group = 0; group < W218X_GPIO_GROUPS; group++) {
        uint32_t outputs = gpio_get_outputs(s, group);
        uint32_t levels = gpio_get_driven_levels(s, group, pwm_counter);
        uint32_t pull_downs = s->mm[GROUP_CONFIGS[group].pad_control / 4] & W218X_GPIO_CNTL1_GIO_PD;

        for (int pin = 0; pin < W218X_GPIO_GROUP_PINS; pin++) {
            int released_level = (pull_downs & BIT(pin)) ? PIN_NET_WEAK_LOW : PIN_NET_RELEASED;

            qemu_set_irq(s->gpio.pins[group][pin].out,
                (outputs & BIT(pin)) ? extract32(levels, pin, 1) : released_level);
        }
    }
    gpio_schedule_pwm_edge(s, pwm_counter);
    gpio_update_flash_input(s);
    w218x_lcd_pads_update(s);
}

static void gpio_handle_pwm_edge(void *opaque) {
    w218x_gpio_update(opaque);
}

static void gpio_handle_pin(void *opaque, int _n, int level) {
    W218xGpioPin *pin = opaque;
    uint16_t *levels = &pin->owner->gpio.external_levels[pin->group];

    *levels = deposit32(*levels, pin->index, 1, level != 0);
    gpio_update_flash_input(pin->owner);
    w218x_lcd_pads_update(pin->owner);
}

void w218x_gpio_init(W218xState *s) {
    DeviceState *dev = DEVICE(s);

    for (int group = 0; group < W218X_GPIO_GROUPS; group++) {
        const GpioGroupConfig *config = &GROUP_CONFIGS[group];

        for (int i = 0; i < W218X_GPIO_GROUP_PINS; i++) {
            W218xGpioPin *pin = &s->gpio.pins[group][i];
            g_autofree char *name = g_strdup_printf(config->pin_format, config->first_pin + i);

            *pin = (W218xGpioPin) { .owner = s, .group = group, .index = i };
            qdev_init_gpio_in_named_with_opaque(dev, gpio_handle_pin, pin, name, 1);
            qdev_init_gpio_out_named(dev, &pin->out, name, 1);
        }
    }
    timer_init_ns(&s->gpio.pwm_timer, QEMU_CLOCK_VIRTUAL, gpio_handle_pwm_edge, s);
}
