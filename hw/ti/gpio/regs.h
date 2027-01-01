#pragma once

#include "qemu/debug-regs.h"

// GPIO
// MPU/DSP shared GPIO (SPRU679A section 1)
#define GPIO_IO_SIZE                0x00000100
/* Data input */
#define GPIO_DATA_INPUT_REG         0x00

/* Data output */
#define GPIO_DATA_OUTPUT_REG        0x04

/* Direction control: 0 output, 1 input */
#define GPIO_DIRECTION_CONTROL_REG  0x08

/* Interrupt control: 0 high-to-low, 1 low-to-high transition */
#define GPIO_INTERRUPT_CONTROL_REG  0x0C

/* Interrupt mask: 0 enables, 1 disables the interrupt */
#define GPIO_INTERRUPT_MASK_REG     0x10

/* Interrupt status: 1 requests an interrupt; write 1 to clear */
#define GPIO_INTERRUPT_STATUS_REG   0x14

/* MPU GPIO pin control: 0 DSP GPIO pin, 1 MPU GPIO pin */
#define GPIO_PIN_CONTROL_REG        0x18

extern const DebugRegs ti_gpio_debug_regs;
