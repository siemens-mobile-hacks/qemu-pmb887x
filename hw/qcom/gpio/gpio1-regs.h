#pragma once

#include "qemu/debug-regs.h"

// GPIO1
// GPIO banks 0, 1 and 4, and the GP_MN clock output
#define GPIO1_IO_SIZE                   0x000000FC
/* Interrupt enable, GPIO0-GPIO31 */
#define GPIO1_INT_EN_0                  0x00

/* Interrupt enable, GPIO32-GPIO38 */
#define GPIO1_INT_EN_1                  0x04

/* Interrupt enable, GPIO67-GPIO98 */
#define GPIO1_INT_EN_4                  0x08

/* Interrupt polarity: 1 = high level or rising edge, GPIO0-GPIO31 */
#define GPIO1_INT_POLARITY_0            0x0C

/* Interrupt polarity: 1 = high level or rising edge, GPIO32-GPIO38 */
#define GPIO1_INT_POLARITY_1            0x10

/* Interrupt polarity: 1 = high level or rising edge, GPIO67-GPIO98 */
#define GPIO1_INT_POLARITY_4            0x14

/* Interrupt clear: write 1 to clear, GPIO0-GPIO31 */
#define GPIO1_INT_CLEAR_0               0x18

/* Interrupt clear: write 1 to clear, GPIO32-GPIO38 */
#define GPIO1_INT_CLEAR_1               0x1C

/* Interrupt clear: write 1 to clear, GPIO67-GPIO98 */
#define GPIO1_INT_CLEAR_4               0x20

/* Interrupt status, GPIO0-GPIO31 */
#define GPIO1_INT_STATUS_0              0x24

/* Interrupt status, GPIO32-GPIO38 */
#define GPIO1_INT_STATUS_1              0x28

/* Interrupt status, GPIO67-GPIO98 */
#define GPIO1_INT_STATUS_4              0x2C

/* Output enable, GPIO0-GPIO31 */
#define GPIO1_OE_0                      0x30

/* Output enable, GPIO32-GPIO38 */
#define GPIO1_OE_1                      0x34

/* Output enable, GPIO67-GPIO98 */
#define GPIO1_OE_4                      0x38

/* Output level, GPIO0-GPIO31 */
#define GPIO1_OUT_0                     0x3C

/* Output level, GPIO32-GPIO38 */
#define GPIO1_OUT_1                     0x40

/* Output level, GPIO67-GPIO98 */
#define GPIO1_OUT_4                     0x44

/* Pin level, GPIO0-GPIO31 */
#define GPIO1_IN_0                      0x48

/* Pin level, GPIO32-GPIO38 */
#define GPIO1_IN_1                      0x4C

/* Pin level, GPIO67-GPIO98 */
#define GPIO1_IN_4                      0x50

/* Pin function: 0 = GPIO, 1 = alternate function, GPIO0-GPIO31 */
#define GPIO1_FUNC_SEL_0                0x54

/* Pin function: 0 = GPIO, 1 = alternate function, GPIO32-GPIO38 */
#define GPIO1_FUNC_SEL_1                0x58

/* Pin function: 0 = GPIO, 1 = alternate function, GPIO67-GPIO98 */
#define GPIO1_FUNC_SEL_4                0x5C

#define GPIO1_UNK60                     0x60

/* Interrupt detection: 0 = level, 1 = edge, GPIO0-GPIO31 */
#define GPIO1_INT_DETECT_CTL_0          0x64

/* Interrupt detection: 0 = level, 1 = edge, GPIO32-GPIO38 */
#define GPIO1_INT_DETECT_CTL_1          0x68

/* Interrupt detection: 0 = level, 1 = edge, GPIO67-GPIO98 */
#define GPIO1_INT_DETECT_CTL_4          0x6C

/* M */
#define GPIO1_GP_MN_CLK_MDIV            0x80
#define GPIO1_GP_MN_CLK_MDIV_MDIV       (0x1FF << 0)
#define GPIO1_GP_MN_CLK_MDIV_MDIV_SHIFT 0

/* One's complement of N - M */
#define GPIO1_GP_MN_CLK_NDIV            0x84
#define GPIO1_GP_MN_CLK_NDIV_NDIV       (0x1FFF << 0)
#define GPIO1_GP_MN_CLK_NDIV_NDIV_SHIFT 0

/* Duty cycle, N / 2 for 50% */
#define GPIO1_GP_MN_CLK_DUTY            0x88
#define GPIO1_GP_MN_CLK_DUTY_DUTY       (0x1FFF << 0)
#define GPIO1_GP_MN_CLK_DUTY_DUTY_SHIFT 0

/* Drive strength: 0 = lower, 1 = higher current of 80-V5842-1, GPIO0-GPIO31 */
#define GPIO1_PAD_CTL_0                 0xCC

/* Drive strength: 0 = lower, 1 = higher current of 80-V5842-1, GPIO32-GPIO38 */
#define GPIO1_PAD_CTL_1                 0xD0

/* Drive strength: 0 = lower, 1 = higher current of 80-V5842-1, GPIO39-GPIO54 */
#define GPIO1_PAD_CTL_2                 0xD4

/* Drive strength: 0 = lower, 1 = higher current of 80-V5842-1, GPIO55-GPIO66 */
#define GPIO1_PAD_CTL_3                 0xD8

/* Drive strength: 0 = lower, 1 = higher current of 80-V5842-1, GPIO67-GPIO98 */
#define GPIO1_PAD_CTL_4                 0xDC

/* Pull resistor enable, GPIO0-GPIO31 */
#define GPIO1_PULL_EN_0                 0xE4

/* Pull resistor enable, GPIO32-GPIO38 */
#define GPIO1_PULL_EN_1                 0xE8

/* Pull resistor enable, GPIO67-GPIO98 */
#define GPIO1_PULL_EN_4                 0xEC

/* Pull resistor direction: 0 = down, 1 = up, GPIO0-GPIO31 */
#define GPIO1_PULL_SEL_0                0xF0

/* Pull resistor direction: 0 = down, 1 = up, GPIO32-GPIO38 */
#define GPIO1_PULL_SEL_1                0xF4

/* Pull resistor direction: 0 = down, 1 = up, GPIO67-GPIO98 */
#define GPIO1_PULL_SEL_4                0xF8

extern const DebugRegs qcom_gpio1_debug_regs;
