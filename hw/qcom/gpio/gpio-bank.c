/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/qcom/gpio.h"
#include "qapi/error.h"

#include "gpio-bank.h"

static enum PinPadPull gpio_bank_get_pull(const GpioBank *bank, int id) {
    if (!extract32(bank->pull_en, id, 1))
        return PIN_PAD_PULL_NONE;
    return extract32(bank->pull_sel, id, 1) ? PIN_PAD_PULL_UP : PIN_PAD_PULL_DOWN;
}

static PinPadSelection gpio_bank_get_selection(const GpioBank *bank, int id) {
    bool is_manual = !extract32(bank->func_sel, id, 1);
    int function = is_manual ? QCOM_GPIO_FUNCTION_MANUAL : QCOM_GPIO_FUNCTION_ALT0;

    return (PinPadSelection) {
        .input_alt = function,
        .output_alt = function,
        .output_enable = is_manual ? extract32(bank->oe, id, 1) : pin_pad_has_output(bank->pads[id], function),
        .pull = gpio_bank_get_pull(bank, id),
    };
}

static void gpio_bank_sync_pads(GpioBank *bank, uint32_t mask) {
    for (int id = 0; id < bank->pins_count; id++) {
        if (!extract32(mask, id, 1))
            continue;
        PinPadSelection selection = gpio_bank_get_selection(bank, id);
        pin_pad_select(bank->pads[id], &selection);
    }
}

static void gpio_bank_sync_outputs(GpioBank *bank, uint32_t mask) {
    for (int id = 0; id < bank->pins_count; id++) {
        if (extract32(mask, id, 1))
            qemu_set_irq(bank->manual_out[id], extract32(bank->out, id, 1));
    }
}

/* INT_STATUS also records the pins that INT_EN masks. */
static void gpio_bank_latch_int(GpioBank *bank, uint32_t changed_pins) {
    uint32_t matching_pins = ~(bank->in ^ bank->int_polarity) & MAKE_64BIT_MASK(0, bank->pins_count);

    bank->int_status |= matching_pins & (~bank->int_detect_ctl | changed_pins);
    bank->update_irq(bank->dev);
}

static void gpio_bank_handle_input(void *opaque, int id, int level) {
    GpioBank *bank = opaque;
    uint32_t previous = bank->in;

    bank->in = deposit32(bank->in, id, 1, level);
    if (bank->in != previous)
        gpio_bank_latch_int(bank, bank->in ^ previous);
}

void gpio_bank_set_out(GpioBank *bank, uint32_t value) {
    uint32_t changed = bank->out ^ value;

    bank->out = value;
    gpio_bank_sync_outputs(bank, changed);
}

void gpio_bank_set_pad_control(GpioBank *bank, uint32_t *reg, uint32_t value) {
    uint32_t changed = *reg ^ value;

    *reg = value;
    gpio_bank_sync_pads(bank, changed);
}

void gpio_bank_set_int_control(GpioBank *bank, uint32_t *reg, uint32_t value) {
    *reg = value;
    gpio_bank_latch_int(bank, 0);
}

void gpio_bank_clear_int(GpioBank *bank, uint32_t mask) {
    bank->int_status &= ~mask;
    gpio_bank_latch_int(bank, 0);
}

bool gpio_bank_has_pending_int(const GpioBank *bank) {
    return (bank->int_status & bank->int_en) != 0;
}

void gpio_bank_reset(GpioBank *bank, const uint8_t *reset_pulls) {
    bank->oe = 0;
    bank->out = 0;
    bank->func_sel = 0;
    bank->pull_en = 0;
    bank->pull_sel = 0;
    bank->int_en = 0;
    bank->int_polarity = 0;
    bank->int_detect_ctl = 0;

    for (int id = 0; id < bank->pins_count; id++) {
        enum PinPadPull pull = reset_pulls[bank->first_pin + id];

        bank->pull_en = deposit32(bank->pull_en, id, 1, pull != PIN_PAD_PULL_NONE);
        bank->pull_sel = deposit32(bank->pull_sel, id, 1, pull == PIN_PAD_PULL_UP);
    }
    gpio_bank_sync_pads(bank, UINT32_MAX);
    gpio_bank_sync_outputs(bank, UINT32_MAX);

    bank->int_status = 0;
    gpio_bank_latch_int(bank, 0);
}

void gpio_bank_init(
    GpioBank *bank,
    DeviceState *dev,
    const char *line,
    int first_pin,
    int pins_count,
    GpioBankUpdateIrqFunc *update_irq
) {
    bank->dev = dev;
    bank->update_irq = update_irq;
    bank->first_pin = first_pin;
    bank->pins_count = pins_count;

    qdev_init_gpio_out_named(dev, bank->manual_out, line, pins_count);
    qdev_init_gpio_in_named_with_opaque(dev, gpio_bank_handle_input, bank, line, pins_count);
    for (int id = 0; id < pins_count; id++) {
        g_autofree char *name = g_strdup_printf("pad[%d]", first_pin + id);

        bank->pads[id] = pin_pad_new(OBJECT(dev), name);
        pin_pad_add_function(bank->pads[id], QCOM_GPIO_FUNCTION_MANUAL, dev, line, id,
            PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1, &error_fatal);
        /* The input registers show the level of the pad with either function. */
        pin_pad_add_function(bank->pads[id], QCOM_GPIO_FUNCTION_ALT0, dev, line, id,
            PIN_PAD_INPUT, -1, &error_fatal);
    }
}
