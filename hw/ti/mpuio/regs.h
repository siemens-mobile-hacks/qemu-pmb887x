#pragma once

#include "qemu/debug-regs.h"

// MPUIO
// MPU I/O and keyboard interface (SPRU679A section 2)
#define MPUIO_IO_SIZE                                       0x00000100
/* General-purpose inputs */
#define MPUIO_INPUT_LATCH                                   0x00

/* General-purpose outputs */
#define MPUIO_OUTPUT_REG                                    0x04

/* Input/output control: 0 output, 1 input */
#define MPUIO_IO_CNTL                                       0x08

/* Keyboard row inputs */
#define MPUIO_KBR_LATCH                                     0x10
#define MPUIO_KBR_LATCH_KBR_LATCH                           (0x1F << 0)      // Keyboard row inputs
#define MPUIO_KBR_LATCH_KBR_LATCH_SHIFT                     0

/* Keyboard column outputs */
#define MPUIO_KBC_REG                                       0x14
#define MPUIO_KBC_REG_KBC_REG                               (0xFF << 0)      // Keyboard column outputs
#define MPUIO_KBC_REG_KBC_REG_SHIFT                         0

/* GPIO event mode */
#define MPUIO_GPIO_EVENT_MODE_REG                           0x18
#define MPUIO_GPIO_EVENT_MODE_REG_SET_GPIO_EVENT_MODE       (1 << 0)         // GPIO event mode enable
#define MPUIO_GPIO_EVENT_MODE_REG_SET_GPIO_EVENT_MODE_SHIFT 0
#define MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT                (0xF << 1)       // MPUIO_IN pin number used as the GPIO_CLK event
#define MPUIO_GPIO_EVENT_MODE_REG_PIN_SELECT_SHIFT          1

/* GPIO interrupt edge: 0 falling, 1 rising edge */
#define MPUIO_GPIO_INT_EDGE_REG                             0x1C

/* Keyboard interrupt */
#define MPUIO_KBD_INT                                       0x20
#define MPUIO_KBD_INT_KBD_INT                               (1 << 0)         // Keyboard interrupt (active high)
#define MPUIO_KBD_INT_KBD_INT_SHIFT                         0

/* GPIO interrupts (active high), after the mask; cleared on read */
#define MPUIO_GPIO_INT                                      0x24

/* Keyboard mask interrupt */
#define MPUIO_KBD_MASKIT                                    0x28
#define MPUIO_KBD_MASKIT_KBD_MASKIT                         (1 << 0)         // Mask is active at 1
#define MPUIO_KBD_MASKIT_KBD_MASKIT_SHIFT                   0

/* GPIO mask interrupt: mask is active at 1 */
#define MPUIO_GPIO_MASKIT                                   0x2C

/* GPIO debouncing */
#define MPUIO_GPIO_DEBOUNCING_REG                           0x30
#define MPUIO_GPIO_DEBOUNCING_REG_GPIO_DEBOUNCING_REG       (0x1FF << 0)     // Debouncing time in 31-us steps
#define MPUIO_GPIO_DEBOUNCING_REG_GPIO_DEBOUNCING_REG_SHIFT 0

/* MPUIO inputs latched after the debouncing time */
#define MPUIO_GPIO_LATCH_REG                                0x34

extern const DebugRegs ti_mpuio_debug_regs;
