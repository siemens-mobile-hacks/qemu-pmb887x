#pragma once

#include "qemu/debug-regs.h"

// GPIO2
// GPIO banks 2 and 3, and the keypad rows
#define GPIO2_IO_SIZE                   0x00000074
/* Output enable, GPIO39-GPIO54 */
#define GPIO2_OE_2                      0x00

/* Output enable, GPIO55-GPIO66 */
#define GPIO2_OE_3                      0x04

/* Output level, GPIO39-GPIO54 */
#define GPIO2_OUT_2                     0x08

/* Output level, GPIO55-GPIO66 */
#define GPIO2_OUT_3                     0x0C

/* Interrupt detection: 0 = level, 1 = edge, GPIO39-GPIO54 */
#define GPIO2_INT_DETECT_CTL_2          0x10

/* Interrupt detection: 0 = level, 1 = edge, GPIO55-GPIO66 */
#define GPIO2_INT_DETECT_CTL_3          0x14

/* Interrupt polarity: 1 = high level or rising edge, GPIO39-GPIO54 */
#define GPIO2_INT_POLARITY_2            0x18

/* Interrupt polarity: 1 = high level or rising edge, GPIO55-GPIO66 */
#define GPIO2_INT_POLARITY_3            0x1C

/* Interrupt enable, GPIO39-GPIO54 */
#define GPIO2_INT_EN_2                  0x20

/* Interrupt enable, GPIO55-GPIO66 */
#define GPIO2_INT_EN_3                  0x24

/* Interrupt clear: write 1 to clear, GPIO39-GPIO54 */
#define GPIO2_INT_CLEAR_2               0x28

/* Interrupt clear: write 1 to clear, GPIO55-GPIO66 */
#define GPIO2_INT_CLEAR_3               0x2C

/* Pull resistor enable, GPIO39-GPIO54 */
#define GPIO2_PULL_EN_2                 0x30

/* Pull resistor enable, GPIO55-GPIO66 */
#define GPIO2_PULL_EN_3                 0x34

/* Pull resistor direction: 0 = down, 1 = up, GPIO39-GPIO54 */
#define GPIO2_PULL_SEL_2                0x38

/* Pull resistor direction: 0 = down, 1 = up, GPIO55-GPIO66 */
#define GPIO2_PULL_SEL_3                0x3C

/* Pin level, GPIO39-GPIO54 */
#define GPIO2_IN_2                      0x60

/* Pin level, GPIO55-GPIO66 */
#define GPIO2_IN_3                      0x64

/* Interrupt status, GPIO39-GPIO54 */
#define GPIO2_INT_STATUS_2              0x68

/* Interrupt status, GPIO55-GPIO66 */
#define GPIO2_INT_STATUS_3              0x6C

/* Levels of the keypad rows, 0 = key pressed */
#define GPIO2_KEYSENSE                  0x70
#define GPIO2_KEYSENSE_KEYSENSE_N       (0x1F << 0)  // KEYSENSE0_N to KEYSENSE4_N
#define GPIO2_KEYSENSE_KEYSENSE_N_SHIFT 0

extern const DebugRegs qcom_gpio2_debug_regs;
