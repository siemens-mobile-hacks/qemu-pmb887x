/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/host-utils.h"
#include "hw/core/irq.h"

#include "regs.h"
#include "w218x.h"

#define FUNCTION_BITS 2
#define FUNCTION_PINS 8
#define HW_INTERRUPTS 2
#define PWM_CHANNELS 4
#define PWM_PHASES 16
#define PWM_DUTY_BITS 5
#define PWM_PERIOD_LOW_BITS 16
#define PWM_PERIOD_HIGH_BITS 8
#define FLASH_IN_GPIO 19
/* The code of GPIO_FUNC2.GPIO20_FUNC that keeps the pin low; the others leave it a GPIO. */
#define GPIO20_FUNCTION_LOW 1

/* Codes of the GPIO_FUNC1 fields. */
enum PinFunction {
    PIN_FUNCTION_GPIO = 0,
    PIN_FUNCTION_PANEL = 1,
    PIN_FUNCTION_CLI = 2,
    PIN_FUNCTION_LEVEL = 3,
};

/* The pins of the panel signals. */
enum PanelPin {
    PANEL_PIN_PS1 = 0,
    PANEL_PIN_REV = 1,
    PANEL_PIN_ECK = 2,
    PANEL_PIN_SERIAL_CLOCK = 4,
    PANEL_PIN_SERIAL_DATA = 5,
    PANEL_PIN_CV4 = 7,
};

/* The pins of the CLI signals. */
enum CliPin {
    CLI_PIN_CHIP_SELECT0 = 4,
    CLI_PIN_CHIP_SELECT1 = 5,
    CLI_PIN_WRITE = 6,
    CLI_PIN_DATA_PHASE = 7,
};

#define PANEL_PINS (BIT(PANEL_PIN_PS1) | BIT(PANEL_PIN_REV) | BIT(PANEL_PIN_ECK) | BIT(PANEL_PIN_SERIAL_CLOCK) | \
    BIT(PANEL_PIN_SERIAL_DATA) | BIT(PANEL_PIN_CV4))
/* The function of GPIO3 was not measured, so it stays a GPIO. */
#define CLI_PINS (MAKE_64BIT_MASK(0, FUNCTION_PINS) & ~BIT(3))
#define CLI_IDLE_LEVELS (BIT(CLI_PIN_CHIP_SELECT0) | BIT(CLI_PIN_CHIP_SELECT1) | BIT(CLI_PIN_WRITE))
#define LEVEL_OVERRIDE_PIN BIT(6)
#define LEVEL_FUNCTION_PINS (BIT(2) | LEVEL_OVERRIDE_PIN)

typedef struct GpioGroupConfig GpioGroupConfig;
typedef struct PwmConfig PwmConfig;

/*
 * Every register holds one bit per pin: the data register the levels and the output enables, the pad control the
 * pull-downs and the receiver enables. The second field of both starts at @field_bits. Two groups share a second
 * register of receiver enables and a register whose set bits turn the pull-ups off; their fields start at
 * @second_shift.
 */
struct GpioGroupConfig {
    const char *pin_format;
    uint8_t first_pin;
    uint8_t pins;
    uint8_t field_bits;
    uint16_t data;
    uint16_t pad_control;
    uint16_t input;
    uint16_t second_receivers;
    uint16_t pull_up_off;
    uint8_t second_shift;
};

/* A PWM channel and the pin of the second group that it drives. */
struct PwmConfig {
    const char *line;
    uint16_t control;
    uint8_t pin;
    uint32_t function_mask;
    uint32_t function_pwm;
};

static const GpioGroupConfig GROUP_CONFIGS[W218X_GPIO_GROUPS] = {
    [W218X_GPIO_GROUP_0] = {
        "GPIO%d", 0, 16, 16, W218X_GPIO_DATA, W218X_GPIO_CNTL1, W218X_GPIO_CNTL2, W218X_MMREG_47C,
        W218X_MMREG_480, 0,
    },
    [W218X_GPIO_GROUP_16] = {
        "GPIO%d", 16, 4, 16, W218X_GPIO_DATA2, W218X_GPIO_CNTL3, W218X_GPIO_CNTL4, W218X_MMREG_47C,
        W218X_MMREG_480, 16,
    },
    [W218X_GPIO_GROUP_20] = {
        "GPIO%d", 20, 16, 16, W218X_GPIO_DATA3, W218X_GPIO_CNTL5, W218X_GPIO_CNTL7, W218X_MMREG_484,
        W218X_MMREG_488, 0,
    },
    [W218X_GPIO_GROUP_36] = {
        "GPIO%d", 36, 2, 2, W218X_GPIO_DATA4, W218X_GPIO_CNTL6, W218X_GPIO_CNTL8, W218X_MMREG_484,
        W218X_MMREG_488, 16,
    },
    [W218X_GPIO_GROUP_C] = {
        "GPIOC%d", 0, 16, 16, W218X_GPIOC_DATA, W218X_GPIOC_CNTL1, W218X_GPIOC_CNTL2,
    },
};

static const PwmConfig PWM_CONFIGS[PWM_CHANNELS] = {
    { "GPIO16", W218X_PWM_CNTL, 0, W218X_GPIO_FUNC2_GPIO16_FUNC, W218X_GPIO_FUNC2_GPIO16_FUNC_PWM },
    { "GPIO17", W218X_PWM_CNTL2, 1, W218X_GPIO_FUNC2_GPIO17_FUNC, W218X_GPIO_FUNC2_GPIO17_FUNC_PWM },
    { "GPIO18", W218X_PWM_CNTL3, 2, W218X_GPIO_FUNC2_GPIO18_FUNC, W218X_GPIO_FUNC2_GPIO18_FUNC_PWM },
    { "GPIO19", W218X_PWM_CNTL4, 3, W218X_GPIO_FUNC2_GPIO19_FUNC, W218X_GPIO_FUNC2_GPIO19_FUNC_PWM },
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

static uint32_t pwm_get_duty(W218xState *s, int channel) {
    uint32_t control = s->mm[PWM_CONFIGS[channel].control / 4];

    return extract32(control, W218X_PWM_CNTL_PWM_DUTY_CNTL_SHIFT, PWM_DUTY_BITS);
}

static bool pwm_is_running(W218xState *s, int channel) {
    return (s->mm[PWM_CONFIGS[channel].control / 4] & W218X_PWM_CNTL_EN_PWM) != 0;
}

/* The period counts the reference clocks of one of the 16 phases. */
static uint64_t pwm_get_phase_count(W218xState *s, int channel, uint64_t reference_clocks) {
    return reference_clocks / MAX(pwm_get_period(s, channel), 1);
}

/* Measured on a W2182: a disabled modulator holds its first phase. */
static bool pwm_get_level(W218xState *s, int channel, uint64_t reference_clocks) {
    uint32_t phase = pwm_is_running(s, channel) ? pwm_get_phase_count(s, channel, reference_clocks) % PWM_PHASES : 0;

    return phase < pwm_get_duty(s, channel);
}

static uint64_t gpio_get_reference_clocks(W218xState *s, int64_t time_ns) {
    return muldiv64(time_ns, w218x_clock_get_reference_hz(s), NANOSECONDS_PER_SECOND);
}

static uint32_t gpio_get_pins(enum W218xGpioGroup group) {
    return MAKE_64BIT_MASK(0, GROUP_CONFIGS[group].pins);
}

static uint32_t gpio_get_outputs(W218xState *s, enum W218xGpioGroup group) {
    const GpioGroupConfig *config = &GROUP_CONFIGS[group];

    return (s->mm[config->data / 4] >> config->field_bits) & gpio_get_pins(group);
}

static uint32_t gpio_get_pull_downs(W218xState *s, enum W218xGpioGroup group) {
    return s->mm[GROUP_CONFIGS[group].pad_control / 4] & gpio_get_pins(group);
}

static uint32_t gpio_get_receivers(W218xState *s, enum W218xGpioGroup group) {
    const GpioGroupConfig *config = &GROUP_CONFIGS[group];
    uint32_t enables = s->mm[config->pad_control / 4] >> config->field_bits;

    if (config->second_receivers)
        enables |= s->mm[config->second_receivers / 4] >> config->second_shift;
    return enables & gpio_get_pins(group);
}

static uint32_t gpio_get_pull_ups(W218xState *s, enum W218xGpioGroup group) {
    const GpioGroupConfig *config = &GROUP_CONFIGS[group];

    if (!config->pull_up_off)
        return 0;
    return ~(s->mm[config->pull_up_off / 4] >> config->second_shift) & gpio_get_pins(group);
}

static uint32_t gpio_get_pins_with_function(W218xState *s, enum PinFunction function) {
    uint32_t pins = 0;

    for (int pin = 0; pin < FUNCTION_PINS; pin++) {
        if (extract32(s->mm[W218X_GPIO_FUNC1 / 4], pin * FUNCTION_BITS, FUNCTION_BITS) == function)
            pins |= BIT(pin);
    }
    return pins;
}

/* The panel signals reach their pins with the panel function or with an enable of their own. */
static uint32_t gpio_get_panel_pins(W218xState *s) {
    uint32_t control = s->mm[W218X_GENLCD_CNTL3 / 4];
    uint32_t pins = gpio_get_pins_with_function(s, PIN_FUNCTION_PANEL) & PANEL_PINS;

    pins |= (control & W218X_GENLCD_CNTL3_PS1_OUT) ? BIT(PANEL_PIN_PS1) : 0;
    pins |= (control & W218X_GENLCD_CNTL3_REV_OUT) ? BIT(PANEL_PIN_REV) : 0;
    pins |= (control & W218X_GENLCD_CNTL3_ECK_OUT) ? BIT(PANEL_PIN_ECK) : 0;
    pins |= (control & W218X_GENLCD_CNTL3_CV4_OUT) ? BIT(PANEL_PIN_CV4) : 0;
    if (s->mm[W218X_MMREG_468 / 4] & W218X_MMREG_468_OUTPUT_EN)
        pins |= BIT(PANEL_PIN_SERIAL_CLOCK) | BIT(PANEL_PIN_SERIAL_DATA);
    return pins;
}

static uint32_t gpio_get_panel_levels(const W218xCrtcSignals *signals) {
    uint32_t levels = 0;

    levels |= signals->ps1 ? BIT(PANEL_PIN_PS1) : 0;
    levels |= signals->rev ? BIT(PANEL_PIN_REV) : 0;
    levels |= signals->eck ? BIT(PANEL_PIN_ECK) : 0;
    levels |= signals->serial_clock ? BIT(PANEL_PIN_SERIAL_CLOCK) : 0;
    levels |= signals->serial_data ? BIT(PANEL_PIN_SERIAL_DATA) : 0;
    levels |= signals->cv4 ? BIT(PANEL_PIN_CV4) : 0;
    return levels;
}

static uint32_t gpio_apply_level_control(W218xState *s, uint32_t levels) {
    uint32_t control = s->mm[W218X_MMREG_4A4 / 4];
    uint32_t pins = gpio_get_pins_with_function(s, PIN_FUNCTION_LEVEL) & LEVEL_FUNCTION_PINS;

    if (control & W218X_MMREG_4A4_GPIO6_OVERRIDE)
        pins |= LEVEL_OVERRIDE_PIN;
    return (control & W218X_MMREG_4A4_GPIO6_LEVEL) ? (levels | pins) : (levels & ~pins);
}

static uint32_t gpio_get_driven_levels(W218xState *s, enum W218xGpioGroup group, const W218xCrtcSignals *signals) {
    uint32_t levels = s->mm[GROUP_CONFIGS[group].data / 4] & gpio_get_pins(group);

    if (group == W218X_GPIO_GROUP_0) {
        uint32_t cli_pins = gpio_get_pins_with_function(s, PIN_FUNCTION_CLI) & CLI_PINS;
        uint32_t panel_pins = gpio_get_panel_pins(s);

        levels = (levels & ~cli_pins) | (CLI_IDLE_LEVELS & cli_pins);
        levels = (levels & ~panel_pins) | (gpio_get_panel_levels(signals) & panel_pins);
        levels = gpio_apply_level_control(s, levels);
    } else if (group == W218X_GPIO_GROUP_16) {
        uint64_t reference_clocks = gpio_get_reference_clocks(s, w218x_clock_get_access_ns(s));

        for (int i = 0; i < PWM_CHANNELS; i++) {
            if (pwm_is_routed(s, &PWM_CONFIGS[i]))
                levels = deposit32(levels, PWM_CONFIGS[i].pin, 1, pwm_get_level(s, i, reference_clocks));
        }
    } else if (group == W218X_GPIO_GROUP_20) {
        uint32_t function =
            (s->mm[W218X_GPIO_FUNC2 / 4] & W218X_GPIO_FUNC2_GPIO20_FUNC) >> W218X_GPIO_FUNC2_GPIO20_FUNC_SHIFT;
        if (function == GPIO20_FUNCTION_LOW)
            levels &= ~BIT(0);
    }
    return w218x_flash_override_levels(s, group, levels);
}

static uint32_t gpio_get_inputs(W218xState *s, enum W218xGpioGroup group, const W218xCrtcSignals *signals) {
    uint32_t outputs = gpio_get_outputs(s, group);
    uint32_t levels = gpio_get_driven_levels(s, group, signals) & outputs;

    levels |= s->gpio.released_levels[group] & ~outputs;
    return levels & gpio_get_receivers(s, group);
}

uint32_t w218x_gpio_read(W218xState *s, enum W218xGpioGroup group) {
    const GpioGroupConfig *config = &GROUP_CONFIGS[group];
    bool has_panel_signals = group == W218X_GPIO_GROUP_0 && gpio_get_panel_pins(s) != 0;
    W218xCrtcSignals signals = has_panel_signals ? w218x_crtc_get_signals(s) : w218x_crtc_get_idle_signals(s);
    uint32_t control = s->mm[config->input / 4] & ~MAKE_64BIT_MASK(0, config->field_bits);

    return control | gpio_get_inputs(s, group, &signals);
}

bool w218x_gpio_get_input(W218xState *s, uint32_t gpio) {
    W218xCrtcSignals signals = w218x_crtc_get_idle_signals(s);
    enum W218xGpioGroup group = W218X_GPIO_GROUP_0;

    while (gpio >= GROUP_CONFIGS[group].first_pin + GROUP_CONFIGS[group].pins)
        group++;
    return (gpio_get_inputs(s, group, &signals) & BIT(gpio - GROUP_CONFIGS[group].first_pin)) != 0;
}

int w218x_gpio_get_waveform_level(PinLevelSource *source, const char *line, int _n, int64_t now_ns) {
    W218xState *s = W218X(source);

    for (int i = 0; i < PWM_CHANNELS; i++) {
        const PwmConfig *config = &PWM_CONFIGS[i];

        if (!g_str_equal(line, config->line))
            continue;
        if (!(gpio_get_outputs(s, W218X_GPIO_GROUP_16) & BIT(config->pin)) || !pwm_is_routed(s, config))
            return -1;

        int64_t chip_ns = w218x_clock_virtual_to_chip_ns(s, now_ns);
        uint32_t level = pwm_get_level(s, i, gpio_get_reference_clocks(s, chip_ns)) ? BIT(config->pin) : 0;
        return extract32(w218x_flash_override_levels(s, W218X_GPIO_GROUP_16, level), config->pin, 1);
    }
    return -1;
}

/*
 * Measured on a W2182: the status follows a rise of the input level xor POL, whatever changed it: the pin, its receiver
 * or HW_INT.
 */
static void gpio_update_interrupts(W218xState *s) {
    static const uint32_t STATUS[HW_INTERRUPTS] = {
        W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT, W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT,
    };
    uint32_t control = s->mm[W218X_HW_INT / 4];
    const uint32_t gpios[HW_INTERRUPTS] = {
        (control & W218X_HW_INT_HWINT1_POS) >> W218X_HW_INT_HWINT1_POS_SHIFT,
        (control & W218X_HW_INT_HWINT2_POS) >> W218X_HW_INT_HWINT2_POS_SHIFT,
    };
    const bool is_falling[HW_INTERRUPTS] = {
        (control & W218X_HW_INT_HWINT1_POL) != 0, (control & W218X_HW_INT_HWINT2_POL) != 0,
    };
    uint32_t raised = 0;

    for (int i = 0; i < HW_INTERRUPTS; i++) {
        bool level = w218x_gpio_get_input(s, gpios[i]) != is_falling[i];

        if (level && !(s->gpio.interrupt_levels & BIT(i)))
            raised |= STATUS[i];
        s->gpio.interrupt_levels = deposit32(s->gpio.interrupt_levels, i, 1, level);
    }
    if (raised) {
        s->mm[W218X_GEN_INT_STATUS / 4] |= raised;
        w218x_irq_update(s);
    }
}

/* Only a PWM channel that drives a connected pin needs an event per edge. */
static void gpio_schedule_pwm_edge(W218xState *s) {
    uint64_t reference_clocks = gpio_get_reference_clocks(s, w218x_clock_get_access_ns(s));
    uint32_t outputs = gpio_get_outputs(s, W218X_GPIO_GROUP_16);
    uint64_t next_edge = UINT64_MAX;

    for (int i = 0; i < PWM_CHANNELS; i++) {
        const PwmConfig *config = &PWM_CONFIGS[i];
        uint32_t duty = pwm_get_duty(s, i);
        bool has_edges = pwm_is_running(s, i) && duty > 0 && duty < PWM_PHASES;
        bool is_driving = s->gpio.pins[W218X_GPIO_GROUP_16][config->pin].out && (outputs & BIT(config->pin));

        if (!has_edges || !is_driving || !pwm_is_routed(s, config))
            continue;

        uint64_t phase_count = pwm_get_phase_count(s, i, reference_clocks);
        uint32_t phase = phase_count % PWM_PHASES;
        uint64_t edge_count = phase_count - phase + (phase < duty ? duty : PWM_PHASES);
        next_edge = MIN(next_edge, edge_count * MAX(pwm_get_period(s, i), 1));
    }

    if (next_edge == UINT64_MAX || s->power.mode == W218X_POWER_SUSPEND) {
        timer_del(&s->gpio.pwm_timer);
        return;
    }
    timer_mod(&s->gpio.pwm_timer, s->power.slept_ns +
        muldiv64_round_up(next_edge, NANOSECONDS_PER_SECOND, w218x_clock_get_reference_hz(s)));
}

static void gpio_handle_level_change(W218xState *s) {
    w218x_flash_handle_input(s, w218x_gpio_get_input(s, FLASH_IN_GPIO));
    gpio_update_interrupts(s);
    w218x_lcd_pads_update(s);
}

static int gpio_get_released_level(uint32_t pull_ups, uint32_t pull_downs, int pin) {
    bool is_pulled_up = (pull_ups & BIT(pin)) != 0;
    bool is_pulled_down = (pull_downs & BIT(pin)) != 0;

    if (is_pulled_up == is_pulled_down)
        return PIN_NET_RELEASED;
    return is_pulled_up ? PIN_NET_WEAK_HIGH : PIN_NET_WEAK_LOW;
}

/* An unconnected pin has no net that keeps its level, so the model keeps it here. */
static void gpio_drive_pin(W218xGpioPin *pin, int level) {
    uint16_t *released_levels = &pin->owner->gpio.released_levels[pin->group];

    if (pin->out) {
        qemu_set_irq(pin->out, level);
    } else if (level != PIN_NET_RELEASED) {
        *released_levels = deposit32(*released_levels, pin->index, 1,
            level == PIN_NET_HIGH || level == PIN_NET_WEAK_HIGH);
    }
}

void w218x_gpio_update(W218xState *s) {
    W218xCrtcSignals signals = w218x_crtc_get_idle_signals(s);

    for (int group = 0; group < W218X_GPIO_GROUPS; group++) {
        uint32_t outputs = gpio_get_outputs(s, group);
        uint32_t levels = gpio_get_driven_levels(s, group, &signals);
        uint32_t pull_ups = gpio_get_pull_ups(s, group);
        uint32_t pull_downs = gpio_get_pull_downs(s, group);

        for (int pin = 0; pin < GROUP_CONFIGS[group].pins; pin++) {
            int released_level = gpio_get_released_level(pull_ups, pull_downs, pin);

            gpio_drive_pin(&s->gpio.pins[group][pin],
                (outputs & BIT(pin)) ? extract32(levels, pin, 1) : released_level);
        }
    }
    gpio_schedule_pwm_edge(s);
    gpio_handle_level_change(s);
}

static void gpio_handle_pwm_edge(void *opaque) {
    w218x_gpio_update(opaque);
}

static void gpio_handle_pin(void *opaque, int _n, int level) {
    W218xGpioPin *pin = opaque;
    uint16_t *levels = &pin->owner->gpio.released_levels[pin->group];

    *levels = deposit32(*levels, pin->index, 1, level != 0);
    gpio_handle_level_change(pin->owner);
}

void w218x_gpio_init(W218xState *s) {
    DeviceState *dev = DEVICE(s);

    for (int group = 0; group < W218X_GPIO_GROUPS; group++) {
        const GpioGroupConfig *config = &GROUP_CONFIGS[group];

        for (int i = 0; i < config->pins; i++) {
            W218xGpioPin *pin = &s->gpio.pins[group][i];
            g_autofree char *name = g_strdup_printf(config->pin_format, config->first_pin + i);

            *pin = (W218xGpioPin) { .owner = s, .group = group, .index = i };
            qdev_init_gpio_in_named_with_opaque(dev, gpio_handle_pin, pin, name, 1);
            qdev_init_gpio_out_named(dev, &pin->out, name, 1);
        }
    }
    timer_init_ns(&s->gpio.pwm_timer, QEMU_CLOCK_VIRTUAL, gpio_handle_pwm_edge, s);
}
