/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/pinmux.h"
#include "hw/core/qdev.h"

#define GPIO_CHIP_PINS 99
#define GPIO_BANK_MAX_PINS 32

typedef struct GpioBank GpioBank;
typedef void GpioBankUpdateIrqFunc(DeviceState *dev);

struct GpioBank {
    DeviceState *dev;
    GpioBankUpdateIrqFunc *update_irq;
    int first_pin;
    int pins_count;

    uint32_t oe;
    uint32_t out;
    uint32_t in;
    uint32_t func_sel;
    uint32_t pull_en;
    uint32_t pull_sel;
    uint32_t int_en;
    uint32_t int_polarity;
    uint32_t int_detect_ctl;
    uint32_t int_status;

    PinPad *pads[GPIO_BANK_MAX_PINS];
    qemu_irq manual_out[GPIO_BANK_MAX_PINS];
};

void gpio_bank_init(
    GpioBank *bank,
    DeviceState *dev,
    const char *line,
    int first_pin,
    int pins_count,
    GpioBankUpdateIrqFunc *update_irq
);
/* @reset_pulls has the enum PinPadPull of every pin of the chip after a reset, in the order of the pin numbers. */
void gpio_bank_reset(GpioBank *bank, const uint8_t *reset_pulls);

void gpio_bank_set_out(GpioBank *bank, uint32_t value);
/* @reg is oe, func_sel, pull_en or pull_sel of @bank. */
void gpio_bank_set_pad_control(GpioBank *bank, uint32_t *reg, uint32_t value);
/* @reg is int_en, int_polarity or int_detect_ctl of @bank. */
void gpio_bank_set_int_control(GpioBank *bank, uint32_t *reg, uint32_t value);
void gpio_bank_clear_int(GpioBank *bank, uint32_t mask);
bool gpio_bank_has_pending_int(const GpioBank *bank);
