#include "qemu/osdep.h"
#include "chip.h"

static const int pmb8876_cgu_irqs[] = { 65 };

static const Pmb887xChipGpioFunction pmb8876_cgu_gpios[] = {
    { "CLK32",      61, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CLKOUT2",    89, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_usart0_irqs[] = { 4, 5, 6, 7, 8, 9, 10, 11 };

static const Pmb887xChipGpioFunction pmb8876_usart0_gpios[] = {
    { "RXD",    11, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "TXD",    12, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RTS",    13, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CTS",    14, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8876_usart0_dma[] = {
    { "TX", 0,  0 },
    { "RX", 1,  0 },
};

static const int pmb8876_ssc_irqs[] = { 12, 13, 14, 15 };

static const Pmb887xChipDma pmb8876_ssc_dma[] = {
    { "TX", 2,  0 },
    { "RX", 3,  0 },
};

static const int pmb8876_sim_irqs[] = { 22, 23, 24 };

static const Pmb887xChipDma pmb8876_sim_dma[] = {
    { "TX", 8,  0 },
    { "RX", 8,  0 },
};

static const int pmb8876_usart1_irqs[] = { 26, 27, 28, 29, 30, 31, 32, 33 };

static const Pmb887xChipGpioFunction pmb8876_usart1_gpios[] = {
    { "RXD",    16,     0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "TXD",    17,     0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RTS",    18,     0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CTS",    19,     0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "TXD",    110,    2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8876_usart1_dma[] = {
    { "TX", 6,  0 },
    { "RX", 7,  0 },
};

static const int pmb8876_usb_irqs[] = { 25 };

static const Pmb887xChipDma pmb8876_usb_dma[] = {
    { "EP1",    9,  0 },
    { "EP2",    10, 0 },
    { "EP3",    11, 0 },
    { "EP4",    12, 0 },
};

static const int pmb8876_dmac_irqs[] = { 35, 36, 37, 38, 39, 40, 41, 42, 43 };

static const int pmb8876_capcom0_irqs[] = { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81 };

static const Pmb887xChipGpioFunction pmb8876_capcom0_gpios[] = {
    { "CC6",    13, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC7",    51, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC5",    58, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC4",    63, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC1",    77, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_capcom1_irqs[] = { 82, 83, 84, 85, 86, 87, 88, 89, 90, 91 };

static const Pmb887xChipGpioFunction pmb8876_capcom1_gpios[] = {
    { "CC2",    14, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC6",    15, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC5",    57, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CC3",    90, 1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipGpioFunction pmb8876_gpio_gpios[] = {
    { "MON3",   3,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   7,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   13, 3,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   20, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   22, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   38, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   40, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   41, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   53, 3,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   54, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   55, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON3",   78, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MON4",   79, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_scu_irqs[] = { 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63 };

static const Pmb887xChipGpioFunction pmb8876_scu_gpios[] = {
    { "EXTI0",  0,      2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI1",  7,      2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI2",  11,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI3",  16,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI0",  18,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI6",  28,     2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI2",  29,     2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI3",  31,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI1",  39,     2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI5",  44,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI6",  47,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI5",  50,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI7",  51,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  56,     1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  58,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  98,     1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI7",  99,     2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI6",  101,    2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI5",  108,    1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_sccu_irqs[] = { 64 };

static const int pmb8876_rtc_irqs[] = { 46 };

static const int pmb8876_gptu0_irqs[] = { 92, 93, 94, 95, 96, 97, 98, 99 };

static const int pmb8876_gptu1_irqs[] = { 100, 101, 102, 103, 104, 105, 106, 107 };

static const int pmb8876_adc_irqs[] = { 70, 71 };

static const int pmb8876_keypad_irqs[] = { 108, 109, 110, 111 };

static const Pmb887xChipGpioFunction pmb8876_keypad_gpios[] = {
    { "IN0",    0,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN1",    1,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN2",    2,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN3",    3,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN4",    4,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT7",   4,      1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN5",    5,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT6",   5,      1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN6",    6,      0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT5",   6,      1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT0",   7,      0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT1",   8,      0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT2",   9,      0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT3",   10,     0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN4",    20,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN5",    22,     3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN6",    31,     2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN7",    49,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT4",   50,     1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN4",    52,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN6",    54,     4,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN4",    96,     1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN6",    100,    1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN5",    101,    1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
};

static const int pmb8876_gprscu_irqs[] = { 121, 122 };

static const int pmb8876_tpu_irqs[] = { 113, 114, 115, 116, 117, 118, 119, 120 };

static const Pmb887xChipGpioFunction pmb8876_tpu_gpios[] = {
    { "RFSTR0", 56, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipGpioFunction pmb8876_dsp_gpios[] = {
    { "DSPOUT0",    15,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_CLK0",  31,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_RX",    32,     0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "I2S2_TX",    33,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_WA0",   34,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_CLK0",  35,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_RX",    36,     0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "I2S1_TX",    37,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_WA0",   38,     0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "DSPIN0",     61,     0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "DSPOUT1",    62,     0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DSPIN1",     63,     0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "I2S2_CLK1",  102,    0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_WA1",   103,    0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_cif_irqs[] = { 138, 139, 140 };

static const Pmb887xChipGpioFunction pmb8876_cif_gpios[] = {
    { "D0",     78, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D1",     79, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D2",     80, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D3",     81, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D4",     82, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D5",     83, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D6",     84, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "D7",     85, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "PCLK",   86, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "HSYNC",  87, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "VSYNC",  88, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_dif_irqs[] = { 134, 135, 136, 137 };

static const Pmb887xChipGpioFunction pmb8876_dif_gpios[] = {
    { "D2",     23, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D0",     24, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CD",     25, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "CS1",    26, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "D1",     30, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D3",     91, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D4",     92, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D5",     93, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D6",     94, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D7",     95, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CS2",    96, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "WR",     97, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "RD",     98, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8876_dif_dma[] = {
    { "TX", 4,  0 },
    { "RX", 5,  0 },
};

static const Pmb887xChipGpioFunction pmb8876_mmci_gpios[] = {
    { "CLK",    11,     4,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "CMD",    12,     4,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DAT0",   13,     4,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DAT1",   39,     0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CLK",    39,     5,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DAT2",   40,     0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "DAT0",   40,     5,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DAT3",   41,     0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CMD",    41,     5,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "CMD",    104,    0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "DAT0",   105,    0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CLK",    106,    0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
};

static const int pmb8876_mci_irqs[] = { 148, 149 };

static const Pmb887xChipDma pmb8876_mci_dma[] = {
    { "TX", 13, 1 },
    { "RX", 6,  1 },
};

static const int pmb8876_usif_irqs[] = { 128, 129, 130, 131, 132, 133 };

static const Pmb887xChipDma pmb8876_usif_dma[] = {
    { "TX", 10, 1 },
    { "RX", 5,  1 },
};

static const int pmb8876_i2c_irqs[] = { 155, 156, 157, 158 };

static const Pmb887xChipGpioFunction pmb8876_i2c_gpios[] = {
    { "SCL",    28, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "SDA",    29, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "SDA",    52, 1,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "SCL",    54, 3,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8876_i2c_dma[] = {
    { "TX", 9,  1 },
    { "RX", 9,  1 },
};

static const int pmb8876_mmicif_irqs[] = { 141, 142, 143 };

static const Pmb887xChipGpioFunction pmb8876_mmicif_gpios[] = {
    { "D10",    23,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D8",     24,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "ADV",    25,     1,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "A17",    25,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "CS0",    26,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "D9",     30,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D0",     78,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D1",     79,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D2",     80,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D3",     81,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D4",     82,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D5",     83,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D6",     84,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D7",     85,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "WAIT",   86,     2,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "AUX",    87,     1,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "AUX",    89,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "D11",    91,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D12",    92,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D13",    93,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D14",    94,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "D15",    95,     2,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "CS1",    96,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "WR",     97,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "RD",     98,     2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "AUX",    113,    1,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "CLK",    113,    2,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8876_mmicif_dma[] = {
    { "TX", 4,  1 },
    { "RX", 4,  1 },
};

static const Pmb887xChipModule pmb8876_modules[] = {
    { "VIC",        "ifx-vic",      0x0031C011, 0xF2800000, "",         "AHB",      "",     NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "CGU",        "ifx-cgu",      0x00000000, 0xF4500000, "",         "FPI2",     "",     pmb8876_cgu_irqs,       ARRAY_SIZE(pmb8876_cgu_irqs),       pmb8876_cgu_gpios,      ARRAY_SIZE(pmb8876_cgu_gpios),      NULL,               0 },
    { "EBU",        "ifx-ebu",      0x0014C005, 0xF0000000, "FSYS",     "",         "",     NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "USART0",     "ifx-usart",    0x000044F1, 0xF1000000, "FPI1",     "FPI1",     "",     pmb8876_usart0_irqs,    ARRAY_SIZE(pmb8876_usart0_irqs),    pmb8876_usart0_gpios,   ARRAY_SIZE(pmb8876_usart0_gpios),   pmb8876_usart0_dma, ARRAY_SIZE(pmb8876_usart0_dma) },
    { "SSC",        "ifx-ssc",      0x00004531, 0xF1100000, "FPI1",     "FPI1",     "",     pmb8876_ssc_irqs,       ARRAY_SIZE(pmb8876_ssc_irqs),       NULL,                   0,                                  pmb8876_ssc_dma,    ARRAY_SIZE(pmb8876_ssc_dma) },
    { "SIM",        "ifx-sim",      0xF000C032, 0xF1300000, "FPI1",     "FPI1",     "",     pmb8876_sim_irqs,       ARRAY_SIZE(pmb8876_sim_irqs),       NULL,                   0,                                  pmb8876_sim_dma,    ARRAY_SIZE(pmb8876_sim_dma) },
    { "USART1",     "ifx-usart",    0x000044F1, 0xF1800000, "FPI1",     "FPI1",     "",     pmb8876_usart1_irqs,    ARRAY_SIZE(pmb8876_usart1_irqs),    pmb8876_usart1_gpios,   ARRAY_SIZE(pmb8876_usart1_gpios),   pmb8876_usart1_dma, ARRAY_SIZE(pmb8876_usart1_dma) },
    { "USB",        "ifx-usb",      0xF047C012, 0xF2200000, "CLK48M",   "FPI1",     "",     pmb8876_usb_irqs,       ARRAY_SIZE(pmb8876_usb_irqs),       NULL,                   0,                                  pmb8876_usb_dma,    ARRAY_SIZE(pmb8876_usb_dma) },
    { "DMAC",       "pl080-dmac",   0x0A141080, 0xF3000000, "DMA",      "ML-AHB",   "",     pmb8876_dmac_irqs,      ARRAY_SIZE(pmb8876_dmac_irqs),      NULL,                   0,                                  NULL,               0 },
    { "CAPCOM0",    "ifx-capcom",   0x00005011, 0xF4000000, "FPI2",     "FPI2",     "",     pmb8876_capcom0_irqs,   ARRAY_SIZE(pmb8876_capcom0_irqs),   pmb8876_capcom0_gpios,  ARRAY_SIZE(pmb8876_capcom0_gpios),  NULL,               0 },
    { "CAPCOM1",    "ifx-capcom",   0x00005011, 0xF4100000, "FPI2",     "FPI2",     "",     pmb8876_capcom1_irqs,   ARRAY_SIZE(pmb8876_capcom1_irqs),   pmb8876_capcom1_gpios,  ARRAY_SIZE(pmb8876_capcom1_gpios),  NULL,               0 },
    { "GPIO",       "ifx-gpio",     0xF023C032, 0xF4300000, "FPI2",     "FPI2",     "",     NULL,                   0,                                  pmb8876_gpio_gpios,     ARRAY_SIZE(pmb8876_gpio_gpios),     NULL,               0 },
    { "SCU",        "ifx-scu-v2",   0xF040C012, 0xF4400000, "WDT",      "FPI2",     "",     pmb8876_scu_irqs,       ARRAY_SIZE(pmb8876_scu_irqs),       pmb8876_scu_gpios,      ARRAY_SIZE(pmb8876_scu_gpios),      NULL,               0 },
    { "SCCU",       "ifx-sccu",     0x00000000, 0xF4600000, "FPI2",     "FPI2",     "",     pmb8876_sccu_irqs,      ARRAY_SIZE(pmb8876_sccu_irqs),      NULL,                   0,                                  NULL,               0 },
    { "RTC",        "ifx-rtc",      0xF049C011, 0xF4700000, "RTC",      "FPI2",     "",     pmb8876_rtc_irqs,       ARRAY_SIZE(pmb8876_rtc_irqs),       NULL,                   0,                                  NULL,               0 },
    { "GPTU0",      "ifx-gptu",     0x0001C011, 0xF4900000, "FPI2",     "FPI2",     "",     pmb8876_gptu0_irqs,     ARRAY_SIZE(pmb8876_gptu0_irqs),     NULL,                   0,                                  NULL,               0 },
    { "GPTU1",      "ifx-gptu",     0x0001C011, 0xF4A00000, "FPI2",     "FPI2",     "",     pmb8876_gptu1_irqs,     ARRAY_SIZE(pmb8876_gptu1_irqs),     NULL,                   0,                                  NULL,               0 },
    { "STM",        "ifx-stm",      0x0000C011, 0xF4B00000, "FPI2",     "FPI2",     "",     NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "ADC",        "ifx-adc",      0xF024C021, 0xF4C00000, "FPI2",     "FPI2",     "",     pmb8876_adc_irqs,       ARRAY_SIZE(pmb8876_adc_irqs),       NULL,                   0,                                  NULL,               0 },
    { "KEYPAD",     "ifx-keypad",   0xF046C021, 0xF4D00000, "",         "FPI2",     "",     pmb8876_keypad_irqs,    ARRAY_SIZE(pmb8876_keypad_irqs),    pmb8876_keypad_gpios,   ARRAY_SIZE(pmb8876_keypad_gpios),   NULL,               0 },
    { "GPRSCU",     "ifx-gprscu",   0xF003C022, 0xF6200000, "FSYS",     "FPI3",     "",     pmb8876_gprscu_irqs,    ARRAY_SIZE(pmb8876_gprscu_irqs),    NULL,                   0,                                  NULL,               0 },
    { "AFC",        "ifx-afc",      0xF004C011, 0xF6300000, "FSYS",     "FPI3",     "",     NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "TPU",        "ifx-tpu",      0xF021C012, 0xF6400000, "FSYS",     "FPI3",     "",     pmb8876_tpu_irqs,       ARRAY_SIZE(pmb8876_tpu_irqs),       pmb8876_tpu_gpios,      ARRAY_SIZE(pmb8876_tpu_gpios),      NULL,               0 },
    { "DSP",        "ifx-dsp",      0xF022C031, 0xF6000000, "DSP",      "FPI3",     "",     NULL,                   0,                                  pmb8876_dsp_gpios,      ARRAY_SIZE(pmb8876_dsp_gpios),      NULL,               0 },
    { "CIF",        "ifx-cif",      0xF052C012, 0xF7000000, "AHB_PER",  "AHB_PER",  "",     pmb8876_cif_irqs,       ARRAY_SIZE(pmb8876_cif_irqs),       pmb8876_cif_gpios,      ARRAY_SIZE(pmb8876_cif_gpios),      NULL,               0 },
    { "DIF",        "ifx-dif-v2",   0xF043C012, 0xF7100000, "AHB_PER",  "AHB_PER",  "",     pmb8876_dif_irqs,       ARRAY_SIZE(pmb8876_dif_irqs),       pmb8876_dif_gpios,      ARRAY_SIZE(pmb8876_dif_gpios),      pmb8876_dif_dma,    ARRAY_SIZE(pmb8876_dif_dma) },
    { "MMCI",       "ifx-mmci",     0xF041C022, 0xF7300000, "MMCI",     "AHB_PER",  "",     NULL,                   0,                                  pmb8876_mmci_gpios,     ARRAY_SIZE(pmb8876_mmci_gpios),     NULL,               0 },
    { "MCI",        "pl180-mci",    0x00041180, 0xF7301000, "",         "AHB_PER",  "MMCI", pmb8876_mci_irqs,       ARRAY_SIZE(pmb8876_mci_irqs),       NULL,                   0,                                  pmb8876_mci_dma,    ARRAY_SIZE(pmb8876_mci_dma) },
    { "USIF",       "ifx-usif",     0xF051C012, 0xF7500000, "MMCI",     "AHB_PER",  "",     pmb8876_usif_irqs,      ARRAY_SIZE(pmb8876_usif_irqs),      NULL,                   0,                                  pmb8876_usif_dma,   ARRAY_SIZE(pmb8876_usif_dma) },
    { "I2C",        "ifx-i2c-v2",   0xF057C012, 0xF7600000, "AHB_PER",  "AHB_PER",  "",     pmb8876_i2c_irqs,       ARRAY_SIZE(pmb8876_i2c_irqs),       pmb8876_i2c_gpios,      ARRAY_SIZE(pmb8876_i2c_gpios),      pmb8876_i2c_dma,    ARRAY_SIZE(pmb8876_i2c_dma) },
    { "MMICIF",     "ifx-mmicif",   0xF053C012, 0xF8000000, "FSYS",     "AHB_PER",  "",     pmb8876_mmicif_irqs,    ARRAY_SIZE(pmb8876_mmicif_irqs),    pmb8876_mmicif_gpios,   ARRAY_SIZE(pmb8876_mmicif_gpios),   pmb8876_mmicif_dma, ARRAY_SIZE(pmb8876_mmicif_dma) },
};

static const Pmb887xChipPad pmb8876_pads[] = {
    { "KP_IN0",         0xA100 },
    { "KP_IN1",         0xA100 },
    { "KP_IN2",         0xA100 },
    { "KP_IN3",         0xA100 },
    { "KP_IN4",         0xA100 },
    { "KP_IN5",         0xA100 },
    { "KP_IN6",         0xA100 },
    { "KP_OUT0",        0xA100 },
    { "KP_OUT1",        0xA100 },
    { "KP_OUT2",        0xA100 },
    { "KP_OUT3",        0xA100 },
    { "USART0_RXD",     0xC100 },
    { "USART0_TXD",     0xC100 },
    { "USART0_RTS",     0xA100 },
    { "USART0_CTS",     0xA100 },
    { "DSPOUT0",        0xA100 },
    { "USART1_RXD",     0xC100 },
    { "USART1_TXD",     0xC100 },
    { "USART1_RTS",     0xC100 },
    { "USART1_CTS",     0xC100 },
    { "SSC1_SCLK",      0xC100 },
    { "SSC1_MTSR",      0xC100 },
    { "SSC1_MRST",      0xC100 },
    { "DIF_D2",         0xC100 },
    { "DIF_D0",         0xC100 },
    { "DIF_CD",         0xA100 },
    { "DIF_CS1",        0xA100 },
    { "DIF_RESET1",     0xC100 },
    { "I2C_SCL",        0x8100 },
    { "I2C_SDA",        0x8100 },
    { "DIF_D1",         0xC100 },
    { "I2S2_CLK0",      0xC100 },
    { "I2S2_RX",        0xC100 },
    { "I2S2_TX",        0xC100 },
    { "I2S2_WA0",       0xC100 },
    { "I2S1_CLK0",      0xC100 },
    { "I2S1_RX",        0xC100 },
    { "I2S1_TX",        0xC100 },
    { "I2S1_WA0",       0xC100 },
    { "MMCI_DAT1",      0xC100 },
    { "MMCI_DAT2",      0xC100 },
    { "MMCI_DAT3",      0xC100 },
    { "PIN42",          0xC801 },
    { "T_OUT0",         0xC100 },
    { "T_OUT1",         0xC100 },
    { "T_OUT2",         0xC100 },
    { "T_OUT3",         0xC100 },
    { "T_OUT4",         0xA100 },
    { "T_OUT5",         0xC100 },
    { "T_OUT6",         0xC100 },
    { "T_OUT7",         0xC100 },
    { "T_OUT8",         0xC100 },
    { "T_OUT9",         0xC100 },
    { "T_OUT10",        0xA100 },
    { "T_OUT11",        0xA100 },
    { "T_OUT12",        0xA100 },
    { "RF_STR0",        0xC100 },
    { "RF_STR1",        0xC100 },
    { "CLKOUT0",        0xC900 },
    { "RF_CLK",         0x8900 },
    { "PIN60",          0x0010 },
    { "DSPIN0",         0xC100 },
    { "DSPOUT1",        0xC100 },
    { "DSPIN1",         0xA100 },
    { "PIN64",          0x0811 },
    { "PIN65",          0x0811 },
    { "PIPESTAT2",      0x0811 },
    { "PIPESTAT1",      0x0811 },
    { "PIPESTAT0",      0x0811 },
    { "TRACEPKT0",      0x0811 },
    { "TRACEPKT1",      0x0811 },
    { "TRACEPKT2",      0x0811 },
    { "TRACEPKT3",      0x0811 },
    { "TRACEPKT4",      0x0811 },
    { "PIN74",          0x0811 },
    { "PIN75",          0x0811 },
    { "PIN76",          0x0811 },
    { "FCDP_RB",        0xA100 },
    { "CIF_D0",         0xC100 },
    { "CIF_D1",         0xC100 },
    { "CIF_D2",         0xC100 },
    { "CIF_D3",         0xC100 },
    { "CIF_D4",         0xC100 },
    { "CIF_D5",         0xC100 },
    { "CIF_D6",         0xC100 },
    { "CIF_D7",         0xC100 },
    { "CIF_PCLK",       0xC100 },
    { "CIF_HSYNC",      0xC100 },
    { "CIF_VSYNC",      0xC100 },
    { "CLKOUT2",        0xC100 },
    { "CIF_RESET",      0xC100 },
    { "DIF_D3",         0xC100 },
    { "DIF_D4",         0xC100 },
    { "DIF_D5",         0xC100 },
    { "DIF_D6",         0xC100 },
    { "DIF_D7",         0xC100 },
    { "DIF_CS2",        0xA100 },
    { "DIF_WR",         0xA100 },
    { "DIF_RD",         0xA100 },
    { "DIF_HD",         0xC100 },
    { "DIF_VD",         0xC100 },
    { "DIF_RESET2",     0xC100 },
    { "I2S2_CLK1",      0xC100 },
    { "I2S2_WA1",       0xC100 },
    { "MMCI_CMD",       0xC100 },
    { "MMCI_DAT0",      0xC100 },
    { "MMCI_CLK",       0xC100 },
    { "USIF_TXD_MTSR",  0xC100 },
    { "USIF_RXD_MRST",  0xC100 },
    { "USIF_SCLK",      0xC100 },
    { "IRDA_TX",        0xC100 },
    { "IRDA_RX",        0xA100 },
    { "I2S1_CLK1",      0xC100 },
    { "CIF_PD",         0xC100 },
};

static const Pmb887xChipDedicatedPin pmb8876_dedicated_pins[] = {
    { "CC_CLK",     "SIM",  "CC_CLK" },
    { "CC_IO",      "SIM",  "CC_IO" },
    { "CC_RST",     "SIM",  "CC_RST" },
    { "EBU_CS0",    "EBU",  "CS0" },
    { "EBU_CS1",    "EBU",  "CS1" },
    { "EBU_CS2",    "EBU",  "CS2" },
    { "EBU_CS3",    "EBU",  "CS3" },
    { "RF_CLK",     "TPU",  "RFCLK" },
    { "RF_DATA",    "TPU",  "RFDATA" },
    { "USB_DMINUS", "USB",  "DMINUS" },
    { "USB_DPLUS",  "USB",  "DPLUS" },
};

static const char *const pmb8876_irq_names[] = {
    "",
    "",
    "",
    "",
    "USART0_TX",
    "USART0_TBUF",
    "USART0_RX",
    "USART0_ERR",
    "USART0_ABSTART",
    "USART0_ABDET",
    "USART0_CTS",
    "USART0_TMO",
    "SSC_TX",
    "SSC_RX",
    "SSC_ERR",
    "SSC_TMO",
    "",
    "",
    "",
    "",
    "",
    "",
    "SIM_ERR",
    "SIM_IN",
    "SIM_OK",
    "USB",
    "USART1_TX",
    "USART1_TBUF",
    "USART1_RX",
    "USART1_ERR",
    "USART1_ABSTART",
    "USART1_ABDET",
    "USART1_CTS",
    "USART1_TMO",
    "",
    "DMAC_ERR",
    "DMAC_CH0",
    "DMAC_CH1",
    "DMAC_CH2",
    "DMAC_CH3",
    "DMAC_CH4",
    "DMAC_CH5",
    "DMAC_CH6",
    "DMAC_CH7",
    "",
    "",
    "RTC",
    "",
    "SCU_EXTI0",
    "SCU_EXTI1",
    "SCU_EXTI2",
    "SCU_EXTI3",
    "SCU_EXTI4",
    "SCU_EXTI5",
    "SCU_EXTI6",
    "SCU_EXTI7",
    "SCU_PM_INT",
    "SCU_DSP0",
    "SCU_DSP1",
    "SCU_DSP2",
    "SCU_DSP3",
    "SCU_UNK0",
    "SCU_UNK1",
    "SCU_UNK2",
    "SCCU_WAKE",
    "CGU",
    "",
    "",
    "",
    "",
    "ADC_INT0",
    "ADC_INT1",
    "CAPCOM0_T0",
    "CAPCOM0_T1",
    "CAPCOM0_CC0",
    "CAPCOM0_CC1",
    "CAPCOM0_CC2",
    "CAPCOM0_CC3",
    "CAPCOM0_CC4",
    "CAPCOM0_CC5",
    "CAPCOM0_CC6",
    "CAPCOM0_CC7",
    "CAPCOM1_T0",
    "CAPCOM1_T1",
    "CAPCOM1_CC0",
    "CAPCOM1_CC1",
    "CAPCOM1_CC2",
    "CAPCOM1_CC3",
    "CAPCOM1_CC4",
    "CAPCOM1_CC5",
    "CAPCOM1_CC6",
    "CAPCOM1_CC7",
    "GPTU0_SRC7",
    "GPTU0_SRC6",
    "GPTU0_SRC5",
    "GPTU0_SRC4",
    "GPTU0_SRC3",
    "GPTU0_SRC2",
    "GPTU0_SRC1",
    "GPTU0_SRC0",
    "GPTU1_SRC7",
    "GPTU1_SRC6",
    "GPTU1_SRC5",
    "GPTU1_SRC4",
    "GPTU1_SRC3",
    "GPTU1_SRC2",
    "GPTU1_SRC1",
    "GPTU1_SRC0",
    "KEYPAD_INT0",
    "KEYPAD_INT1",
    "KEYPAD_INT2",
    "KEYPAD_INT3",
    "",
    "TPU_INT_GP0",
    "TPU_INT_GP1",
    "TPU_INT_GP2",
    "TPU_INT_GP3",
    "TPU_INT_GP4",
    "TPU_INT_GP5",
    "TPU_INT0",
    "TPU_INT1",
    "GPRSCU_INT0",
    "GPRSCU_INT1",
    "",
    "",
    "",
    "",
    "",
    "USIF_RX_SINGLE",
    "USIF_RX_BURST",
    "USIF_TX",
    "USIF_AB",
    "USIF_ERR",
    "USIF_PIRQ",
    "DIF_RX_SINGLE",
    "DIF_RX_BURST",
    "DIF_TX",
    "DIF_ERR",
    "CIF_MBL",
    "CIF_FRAME",
    "CIF_ERR",
    "MMICIF_SINGLE_REQ",
    "MMICIF_BURST_REQ",
    "MMICIF_ERROR",
    "",
    "",
    "",
    "",
    "MCI_INTR0",
    "MCI_INTR1",
    "",
    "",
    "",
    "",
    "",
    "I2C_SINGLE_REQ",
    "I2C_BURST_REQ",
    "I2C_ERROR",
    "I2C_PROTOCOL",
};

static const Pmb887xChipWire pmb8876_wires[] = {
    { PMB887X_CHIP_CONNECT, "CPU",      "standby-wfi",          0,  "SCU",      "STANDBYWFI",   0 },
    { PMB887X_CHIP_CONNECT, "CGU",      "FPI2_PLL_SELECTED",    0,  "STM",      "RMC2_ENABLE",  0 },
    { PMB887X_CHIP_CONNECT, "DSP",      "ACTIVE",               0,  "CGU",      "DSP_ACTIVE",   0 },
    { PMB887X_CHIP_CONNECT, "SCCU",     "CLK_CPU_EN",           0,  "CGU",      "CLK_CPU_EN",   0 },
    { PMB887X_CHIP_CONNECT, "TPU",      "SLPSTART",             0,  "SCCU",     "SLPSTART",     0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "RTCIF",                0,  "RTC",      "RTCIF",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_RESET",            0,  "DSP",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USB_RESET",            0,  "USB",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DMA1_RESET",           0,  "DMAC",     "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SSC0_RESET",           0,  "SSC",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SIM_RESET",            0,  "SIM",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USART0_RESET",         0,  "USART0",   "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USART1_RESET",         0,  "USART1",   "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DISP_RESET",           0,  "DIF",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "I2C_RESET",            0,  "I2C",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "MMCI_RESET",           0,  "MMCI",     "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "RTC_RESET",            0,  "RTC",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              0,  "DSP",      "INT",          0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              1,  "DSP",      "INT",          1 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              2,  "DSP",      "INT",          2 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                0,  "SCU",      "DSP_TOMCU",    0 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                1,  "SCU",      "DSP_TOMCU",    1 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                2,  "SCU",      "DSP_TOMCU",    2 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                3,  "SCU",      "DSP_TOMCU",    3 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "GPTU0",    "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "GPTU1",    "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "CAPCOM0",  "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "CAPCOM1",  "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "RTC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "TPU",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "USART0",   "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "USART1",   "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "USIF",     "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "SSC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "SIM",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "MMCI",     "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "DIF",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "I2C",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "ADC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "RTC",      "WAKEUP",               0,  "SCCU",     "RTC_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "KEYPAD",   "WAKEUP",               0,  "SCCU",     "KPD_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "WAKEUP",               0,  "SCCU",     "EXT_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "VIC",      "WAKEUP",               0,  "SCCU",     "ICU_WAKEUP",   0 },
    { PMB887X_CHIP_CLOCK,   "CGU",      "MS",                   0,  "DSP",      "MS_CLOCK",     0 },
    { PMB887X_CHIP_CLOCK,   "TPU",      "GSM_CLOCK",            0,  "DSP",      "GSM_CLOCK",    0 },
    { PMB887X_CHIP_CLOCK,   "CGU",      "RTC",                  0,  "SCCU",     "clk32",        0 },
    { PMB887X_CHIP_LINK,    "DSP",      "cpu",                  0,  "CPU",      "",             0 },
    { PMB887X_CHIP_LINK,    "SCU",      "sccu",                 0,  "SCCU",     "",             0 },
    { PMB887X_CHIP_LINK,    "SCU",      "dmac",                 0,  "DMAC",     "",             0 },
    { PMB887X_CHIP_LINK,    "SCCU",     "tpu",                  0,  "TPU",      "",             0 },
    { PMB887X_CHIP_LINK,    "TPU",      "dsp",                  0,  "DSP",      "",             0 },
    { PMB887X_CHIP_LINK,    "TPU",      "adc",                  0,  "ADC",      "",             0 },
};

static const Pmb887xChipMmio pmb8876_mmio[] = {
    { "MMICIF", 1,  0xFA000000 },
};

const Pmb887xChip pmb8876_chip = {
    .icache_kb = 16,
    .chip_id = 0x1B00,
    .default_revision = 0x10,
    .default_uid = { 0x006025DB, 0x180121A5, 0x00071303 },
    .sram_base = 0x00800000,
    .sram_size = 0x18000,
    .sram_mirrors_start = 0x00000000,
    .sram_mirrors_end = 0x00800000,
    .sram_mirrors_step = 0x20000,
    .brom_base = 0x00400000,
    .dsp_hardware_version = 0xE101,
    .dsp_rom_version = 0x0801,
    .modules = pmb8876_modules,
    .modules_count = ARRAY_SIZE(pmb8876_modules),
    .pads = pmb8876_pads,
    .pads_count = ARRAY_SIZE(pmb8876_pads),
    .dedicated_pins = pmb8876_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(pmb8876_dedicated_pins),
    .irq_names = pmb8876_irq_names,
    .irq_names_count = ARRAY_SIZE(pmb8876_irq_names),
    .wires = pmb8876_wires,
    .wires_count = ARRAY_SIZE(pmb8876_wires),
    .mmio = pmb8876_mmio,
    .mmio_count = ARRAY_SIZE(pmb8876_mmio),
};

static const int pmb8875_cgu_irqs[] = { 65 };

static const Pmb887xChipGpioFunction pmb8875_cgu_gpios[] = {
    { "CLK32",  21, 3,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CLK32",  61, 1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const int pmb8875_usart0_irqs[] = { 4, 5, 6, 7, 8, 9, 10, 11 };

static const Pmb887xChipGpioFunction pmb8875_usart0_gpios[] = {
    { "RXD",    11, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "TXD",    12, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RTS",    13, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CTS",    14, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8875_usart0_dma[] = {
    { "TX", 0,  0 },
    { "RX", 1,  0 },
};

static const int pmb8875_ssc_irqs[] = { 12, 13, 14, 15 };

static const Pmb887xChipGpioFunction pmb8875_ssc_gpios[] = {
    { "SCLK",   20, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MTSR",   21, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MRST",   22, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8875_ssc_dma[] = {
    { "TX", 2,  0 },
    { "RX", 3,  0 },
};

static const int pmb8875_sim_irqs[] = { 22, 23, 24 };

static const Pmb887xChipDma pmb8875_sim_dma[] = {
    { "TX", 8,  0 },
    { "RX", 8,  0 },
};

static const int pmb8875_usart1_irqs[] = { 26, 27, 28, 29, 30, 31, 32, 33 };

static const Pmb887xChipGpioFunction pmb8875_usart1_gpios[] = {
    { "RXD",    16, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "TXD",    17, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RTS",    18, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CTS",    19, 0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8875_usart1_dma[] = {
    { "TX", 6,  0 },
    { "RX", 7,  0 },
};

static const int pmb8875_dif_irqs[] = { 18, 19, 20, 21 };

static const Pmb887xChipGpioFunction pmb8875_dif_gpios[] = {
    { "SCLK",   23, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MTSR",   24, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RS",     25, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "CS",     26, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "RESET",  27, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "MRST",   63, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipDma pmb8875_dif_dma[] = {
    { "TX", 4,  0 },
    { "RX", 5,  0 },
};

static const int pmb8875_usb_irqs[] = { 25 };

static const Pmb887xChipDma pmb8875_usb_dma[] = {
    { "EP1",    9,  0 },
    { "EP2",    10, 0 },
    { "EP3",    11, 0 },
    { "EP4",    12, 0 },
};

static const int pmb8875_dmac_irqs[] = { 35, 36, 37, 38, 39, 40, 41, 42, 43 };

static const int pmb8875_capcom0_irqs[] = { 72, 73, 74, 75, 76, 77, 78, 79, 80, 81 };

static const Pmb887xChipGpioFunction pmb8875_capcom0_gpios[] = {
    { "CC0",    3,  2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC6",    13, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const int pmb8875_capcom1_irqs[] = { 82, 83, 84, 85, 86, 87, 88, 89, 90, 91 };

static const Pmb887xChipGpioFunction pmb8875_capcom1_gpios[] = {
    { "CC0",    5,  2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC2",    14, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC6",    15, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC3",    19, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC7",    22, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "CC5",    30, 2,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipGpioFunction pmb8875_gpio_gpios[] = {
    { "MON4",   7,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const int pmb8875_scu_irqs[] = { 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 60, 61, 62, 58, 59 };

static const Pmb887xChipGpioFunction pmb8875_scu_gpios[] = {
    { "EXTI0",  0,  2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI0",  0,  6,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI1",  7,  2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI1",  7,  6,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI2",  11, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI3",  16, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI2",  29, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI2",  29, 6,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  56, 1,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  56, 5,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
    { "EXTI4",  58, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_NONE },
};

static const int pmb8875_sccu_irqs[] = { 63, 64 };

static const int pmb8875_rtc_irqs[] = { 46 };

static const int pmb8875_i2c_irqs[] = { 66, 67, 68 };

static const Pmb887xChipGpioFunction pmb8875_i2c_gpios[] = {
    { "SCL",    28, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "SDA",    29, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
};

static const int pmb8875_gptu0_irqs[] = { 92, 93, 94, 95, 96, 97, 98, 99 };

static const int pmb8875_gptu1_irqs[] = { 100, 101, 102, 103, 104, 105, 106, 107 };

static const int pmb8875_adc_irqs[] = { 70, 71 };

static const int pmb8875_keypad_irqs[] = { 108, 109, 110, 111 };

static const Pmb887xChipGpioFunction pmb8875_keypad_gpios[] = {
    { "IN0",    0,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN1",    1,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN2",    2,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN3",    3,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN4",    4,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT7",   4,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN5",    5,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT6",   5,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN6",    6,  0,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "OUT5",   6,  1,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT0",   7,  0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT1",   8,  0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT2",   9,  0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "OUT3",   10, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
    { "IN4",    20, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN5",    22, 3,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
    { "IN6",    31, 2,  PMB887X_GPIO_DIR_IN,    PMB887X_GPIO_PULL_UP },
};

static const int pmb8875_gprscu_irqs[] = { 121, 122 };

static const int pmb8875_tpu_irqs[] = { 113, 114, 115, 116, 117, 118, 119, 120 };

static const Pmb887xChipGpioFunction pmb8875_tpu_gpios[] = {
    { "RFSTR0", 56, 0,  PMB887X_GPIO_DIR_OUT,   PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipGpioFunction pmb8875_dsp_gpios[] = {
    { "DSPOUT0",    15, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_CLK0",  31, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_RX",    32, 0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "I2S2_TX",    33, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S2_WA0",   34, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_CLK0",  35, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_RX",    36, 0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "I2S1_TX",    37, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "I2S1_WA0",   38, 0,  PMB887X_GPIO_DIR_IN | PMB887X_GPIO_DIR_OUT, PMB887X_GPIO_PULL_NONE },
    { "DSPIN0",     61, 0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
    { "DSPOUT1",    62, 0,  PMB887X_GPIO_DIR_OUT,                       PMB887X_GPIO_PULL_NONE },
    { "DSPIN1",     63, 0,  PMB887X_GPIO_DIR_IN,                        PMB887X_GPIO_PULL_NONE },
};

static const Pmb887xChipModule pmb8875_modules[] = {
    { "VIC",        "ifx-vic",      0x0031C001, 0xF2800000, "",         "", "", NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "CGU",        "ifx-cgu",      0x00000000, 0xF4500000, "",         "", "", pmb8875_cgu_irqs,       ARRAY_SIZE(pmb8875_cgu_irqs),       pmb8875_cgu_gpios,      ARRAY_SIZE(pmb8875_cgu_gpios),      NULL,               0 },
    { "EBU",        "ifx-ebu",      0x0014C004, 0xF0000000, "FSYS",     "", "", NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "USART0",     "ifx-usart",    0x000044E2, 0xF1000000, "FPI1",     "", "", pmb8875_usart0_irqs,    ARRAY_SIZE(pmb8875_usart0_irqs),    pmb8875_usart0_gpios,   ARRAY_SIZE(pmb8875_usart0_gpios),   pmb8875_usart0_dma, ARRAY_SIZE(pmb8875_usart0_dma) },
    { "SSC",        "ifx-ssc",      0x00004525, 0xF1100000, "FPI1",     "", "", pmb8875_ssc_irqs,       ARRAY_SIZE(pmb8875_ssc_irqs),       pmb8875_ssc_gpios,      ARRAY_SIZE(pmb8875_ssc_gpios),      pmb8875_ssc_dma,    ARRAY_SIZE(pmb8875_ssc_dma) },
    { "SIM",        "ifx-sim",      0xF000C032, 0xF1300000, "FPI1",     "", "", pmb8875_sim_irqs,       ARRAY_SIZE(pmb8875_sim_irqs),       NULL,                   0,                                  pmb8875_sim_dma,    ARRAY_SIZE(pmb8875_sim_dma) },
    { "USART1",     "ifx-usart",    0x000044E2, 0xF1800000, "FPI1",     "", "", pmb8875_usart1_irqs,    ARRAY_SIZE(pmb8875_usart1_irqs),    pmb8875_usart1_gpios,   ARRAY_SIZE(pmb8875_usart1_gpios),   pmb8875_usart1_dma, ARRAY_SIZE(pmb8875_usart1_dma) },
    { "DIF",        "ifx-dif-v1",   0xF043C000, 0xF1B00000, "FPI1",     "", "", pmb8875_dif_irqs,       ARRAY_SIZE(pmb8875_dif_irqs),       pmb8875_dif_gpios,      ARRAY_SIZE(pmb8875_dif_gpios),      pmb8875_dif_dma,    ARRAY_SIZE(pmb8875_dif_dma) },
    { "USB",        "ifx-usb",      0xF047C000, 0xF2200000, "CLK48M",   "", "", pmb8875_usb_irqs,       ARRAY_SIZE(pmb8875_usb_irqs),       NULL,                   0,                                  pmb8875_usb_dma,    ARRAY_SIZE(pmb8875_usb_dma) },
    { "DMAC",       "pl080-dmac",   0x02041080, 0xF3000000, "DMA",      "", "", pmb8875_dmac_irqs,      ARRAY_SIZE(pmb8875_dmac_irqs),      NULL,                   0,                                  NULL,               0 },
    { "CAPCOM0",    "ifx-capcom",   0x00005003, 0xF4000000, "FPI2",     "", "", pmb8875_capcom0_irqs,   ARRAY_SIZE(pmb8875_capcom0_irqs),   pmb8875_capcom0_gpios,  ARRAY_SIZE(pmb8875_capcom0_gpios),  NULL,               0 },
    { "CAPCOM1",    "ifx-capcom",   0x00005003, 0xF4100000, "FPI2",     "", "", pmb8875_capcom1_irqs,   ARRAY_SIZE(pmb8875_capcom1_irqs),   pmb8875_capcom1_gpios,  ARRAY_SIZE(pmb8875_capcom1_gpios),  NULL,               0 },
    { "GPIO",       "ifx-gpio",     0xF023C000, 0xF4300000, "FPI2",     "", "", NULL,                   0,                                  pmb8875_gpio_gpios,     ARRAY_SIZE(pmb8875_gpio_gpios),     NULL,               0 },
    { "SCU",        "ifx-scu-v1",   0xF040C000, 0xF4400000, "WDT",      "", "", pmb8875_scu_irqs,       ARRAY_SIZE(pmb8875_scu_irqs),       pmb8875_scu_gpios,      ARRAY_SIZE(pmb8875_scu_gpios),      NULL,               0 },
    { "SCCU",       "ifx-sccu",     0x00000000, 0xF4600000, "FPI2",     "", "", pmb8875_sccu_irqs,      ARRAY_SIZE(pmb8875_sccu_irqs),      NULL,                   0,                                  NULL,               0 },
    { "RTC",        "ifx-rtc",      0xF049C000, 0xF4700000, "RTC",      "", "", pmb8875_rtc_irqs,       ARRAY_SIZE(pmb8875_rtc_irqs),       NULL,                   0,                                  NULL,               0 },
    { "I2C",        "ifx-i2c-v1",   0x00004604, 0xF4800000, "FPI2",     "", "", pmb8875_i2c_irqs,       ARRAY_SIZE(pmb8875_i2c_irqs),       pmb8875_i2c_gpios,      ARRAY_SIZE(pmb8875_i2c_gpios),      NULL,               0 },
    { "GPTU0",      "ifx-gptu",     0x0001C002, 0xF4900000, "FPI2",     "", "", pmb8875_gptu0_irqs,     ARRAY_SIZE(pmb8875_gptu0_irqs),     NULL,                   0,                                  NULL,               0 },
    { "GPTU1",      "ifx-gptu",     0x0001C002, 0xF4A00000, "FPI2",     "", "", pmb8875_gptu1_irqs,     ARRAY_SIZE(pmb8875_gptu1_irqs),     NULL,                   0,                                  NULL,               0 },
    { "STM",        "ifx-stm",      0x0000C002, 0xF4B00000, "FPI2",     "", "", NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "ADC",        "ifx-adc",      0xF024C010, 0xF4C00000, "FPI2",     "", "", pmb8875_adc_irqs,       ARRAY_SIZE(pmb8875_adc_irqs),       NULL,                   0,                                  NULL,               0 },
    { "KEYPAD",     "ifx-keypad",   0xF046C000, 0xF4D00000, "",         "", "", pmb8875_keypad_irqs,    ARRAY_SIZE(pmb8875_keypad_irqs),    pmb8875_keypad_gpios,   ARRAY_SIZE(pmb8875_keypad_gpios),   NULL,               0 },
    { "GPRSCU",     "ifx-gprscu",   0xF003C010, 0xF6200000, "FSYS",     "", "", pmb8875_gprscu_irqs,    ARRAY_SIZE(pmb8875_gprscu_irqs),    NULL,                   0,                                  NULL,               0 },
    { "AFC",        "ifx-afc",      0xF004C000, 0xF6300000, "FSYS",     "", "", NULL,                   0,                                  NULL,                   0,                                  NULL,               0 },
    { "TPU",        "ifx-tpu",      0xF021C000, 0xF6400000, "FSYS",     "", "", pmb8875_tpu_irqs,       ARRAY_SIZE(pmb8875_tpu_irqs),       pmb8875_tpu_gpios,      ARRAY_SIZE(pmb8875_tpu_gpios),      NULL,               0 },
    { "DSP",        "ifx-dsp",      0xF022C010, 0xF6000000, "DSP",      "", "", NULL,                   0,                                  pmb8875_dsp_gpios,      ARRAY_SIZE(pmb8875_dsp_gpios),      NULL,               0 },
};

static const Pmb887xChipPad pmb8875_pads[] = {
    { "KP_IN0",     0xA100 },
    { "KP_IN1",     0xA100 },
    { "KP_IN2",     0xA100 },
    { "KP_IN3",     0xA100 },
    { "KP_IN4",     0xA100 },
    { "KP_IN5",     0xA100 },
    { "KP_IN6",     0xA100 },
    { "KP_OUT0",    0xA100 },
    { "KP_OUT1",    0xA100 },
    { "KP_OUT2",    0xA100 },
    { "KP_OUT3",    0xA100 },
    { "USART0_RXD", 0xC100 },
    { "USART0_TXD", 0xC100 },
    { "USART0_RTS", 0xA100 },
    { "USART0_CTS", 0xA100 },
    { "DSPOUT0",    0xA100 },
    { "USART1_RXD", 0xC100 },
    { "USART1_TXD", 0xC100 },
    { "USART1_RTS", 0xC100 },
    { "USART1_CTS", 0xC100 },
    { "SSC2_SCLK",  0xC100 },
    { "SSC2_MTSR",  0xC100 },
    { "SSC2_MRST",  0xC100 },
    { "DIF_CLK",    0xC100 },
    { "DIF_DAT",    0xC100 },
    { "DIF_RS",     0xC100 },
    { "DIF_CS",     0xA100 },
    { "DIF_RESET",  0xC100 },
    { "I2C_SCL",    0x8100 },
    { "I2C_SDA",    0x8100 },
    { "CC_VZ",      0x0810 },
    { "I2S2_CLK0",  0xC100 },
    { "I2S2_RX",    0xC100 },
    { "I2S2_TX",    0xC100 },
    { "I2S2_WA0",   0xC100 },
    { "I2S1_CLK0",  0xC100 },
    { "I2S1_RX",    0xC100 },
    { "I2S1_TX",    0xC100 },
    { "I2S1_WA0",   0xC100 },
    { "PIN39",      0xC100 },
    { "I2S3_TX",    0xC100 },
    { "PIN41",      0xC100 },
    { "PIN42",      0xC801 },
    { "T_OUT0",     0xC100 },
    { "T_OUT1",     0xC100 },
    { "T_OUT2",     0xC100 },
    { "T_OUT3",     0xC100 },
    { "T_OUT4",     0xA100 },
    { "T_OUT5",     0xC100 },
    { "T_OUT6",     0xC100 },
    { "T_OUT7",     0xC100 },
    { "T_OUT8",     0xC100 },
    { "T_OUT9",     0xC100 },
    { "T_OUT10",    0xA100 },
    { "T_OUT11",    0xA100 },
    { "T_OUT12",    0xA100 },
    { "RF_STR0",    0xC100 },
    { "RF_STR1",    0xC100 },
    { "CLKOUT0",    0xC900 },
    { "RF_CLK",     0x8900 },
    { "PIN60",      0x0010 },
    { "DSPIN0",     0xC100 },
    { "DSPOUT1",    0xC100 },
    { "DSPIN1",     0xA100 },
    { "PIN64",      0x0811 },
    { "PIN65",      0x0811 },
    { "PIPESTAT2",  0x0811 },
    { "PIPESTAT1",  0x0811 },
    { "PIPESTAT0",  0x0811 },
    { "TRACEPKT0",  0x0811 },
    { "TRACEPKT1",  0x0811 },
    { "TRACEPKT2",  0x0811 },
    { "TRACEPKT3",  0x0811 },
    { "TRACEPKT4",  0x0811 },
    { "PIN74",      0x0811 },
    { "PIN75",      0x0811 },
    { "PIN76",      0x0811 },
};

static const Pmb887xChipDedicatedPin pmb8875_dedicated_pins[] = {
    { "CC_CLK",     "SIM",  "CC_CLK" },
    { "CC_IO",      "SIM",  "CC_IO" },
    { "CC_RST",     "SIM",  "CC_RST" },
    { "EBU_CS0",    "EBU",  "CS0" },
    { "EBU_CS1",    "EBU",  "CS1" },
    { "EBU_CS2",    "EBU",  "CS2" },
    { "EBU_CS3",    "EBU",  "CS3" },
    { "RF_CLK",     "TPU",  "RFCLK" },
    { "RF_DATA",    "TPU",  "RFDATA" },
    { "USB_DMINUS", "USB",  "DMINUS" },
    { "USB_DPLUS",  "USB",  "DPLUS" },
};

static const char *const pmb8875_irq_names[] = {
    "",
    "",
    "",
    "",
    "USART0_TX",
    "USART0_TBUF",
    "USART0_RX",
    "USART0_ERR",
    "USART0_ABSTART",
    "USART0_ABDET",
    "USART0_CTS",
    "USART0_TMO",
    "SSC_TX",
    "SSC_RX",
    "SSC_ERR",
    "SSC_TMO",
    "",
    "",
    "DIF_TX",
    "DIF_RX",
    "DIF_ERR",
    "DIF_TMO",
    "SIM_ERR",
    "SIM_IN",
    "SIM_OK",
    "USB",
    "USART1_TX",
    "USART1_TBUF",
    "USART1_RX",
    "USART1_ERR",
    "USART1_ABSTART",
    "USART1_ABDET",
    "USART1_CTS",
    "USART1_TMO",
    "",
    "DMAC_ERR",
    "DMAC_CH0",
    "DMAC_CH1",
    "DMAC_CH2",
    "DMAC_CH3",
    "DMAC_CH4",
    "DMAC_CH5",
    "DMAC_CH6",
    "DMAC_CH7",
    "",
    "",
    "RTC",
    "",
    "SCU_EXTI0",
    "SCU_EXTI1",
    "SCU_EXTI2",
    "SCU_EXTI3",
    "SCU_EXTI4",
    "SCU_PM_INT",
    "SCU_DSP0",
    "SCU_DSP1",
    "SCU_DSP2",
    "SCU_DSP3",
    "SCU_UNK3",
    "SCU_UNK4",
    "SCU_UNK0",
    "SCU_UNK1",
    "SCU_UNK2",
    "SCCU_WAKE",
    "SCCU_HWWUP",
    "CGU",
    "I2C_DATA",
    "I2C_PROTO",
    "I2C_END",
    "",
    "ADC_INT0",
    "ADC_INT1",
    "CAPCOM0_T0",
    "CAPCOM0_T1",
    "CAPCOM0_CC0",
    "CAPCOM0_CC1",
    "CAPCOM0_CC2",
    "CAPCOM0_CC3",
    "CAPCOM0_CC4",
    "CAPCOM0_CC5",
    "CAPCOM0_CC6",
    "CAPCOM0_CC7",
    "CAPCOM1_T0",
    "CAPCOM1_T1",
    "CAPCOM1_CC0",
    "CAPCOM1_CC1",
    "CAPCOM1_CC2",
    "CAPCOM1_CC3",
    "CAPCOM1_CC4",
    "CAPCOM1_CC5",
    "CAPCOM1_CC6",
    "CAPCOM1_CC7",
    "GPTU0_SRC7",
    "GPTU0_SRC6",
    "GPTU0_SRC5",
    "GPTU0_SRC4",
    "GPTU0_SRC3",
    "GPTU0_SRC2",
    "GPTU0_SRC1",
    "GPTU0_SRC0",
    "GPTU1_SRC7",
    "GPTU1_SRC6",
    "GPTU1_SRC5",
    "GPTU1_SRC4",
    "GPTU1_SRC3",
    "GPTU1_SRC2",
    "GPTU1_SRC1",
    "GPTU1_SRC0",
    "KEYPAD_INT0",
    "KEYPAD_INT1",
    "KEYPAD_INT2",
    "KEYPAD_INT3",
    "",
    "TPU_INT_GP0",
    "TPU_INT_GP1",
    "TPU_INT_GP2",
    "TPU_INT_GP3",
    "TPU_INT_GP4",
    "TPU_INT_GP5",
    "TPU_INT0",
    "TPU_INT1",
    "GPRSCU_INT0",
    "GPRSCU_INT1",
};

static const Pmb887xChipWire pmb8875_wires[] = {
    { PMB887X_CHIP_CONNECT, "CPU",      "standby-wfi",          0,  "SCU",      "STANDBYWFI",   0 },
    { PMB887X_CHIP_CONNECT, "CGU",      "FPI2_PLL_SELECTED",    0,  "STM",      "RMC2_ENABLE",  0 },
    { PMB887X_CHIP_CONNECT, "DSP",      "ACTIVE",               0,  "CGU",      "DSP_ACTIVE",   0 },
    { PMB887X_CHIP_CONNECT, "SCCU",     "CLK_CPU_EN",           0,  "CGU",      "CLK_CPU_EN",   0 },
    { PMB887X_CHIP_CONNECT, "TPU",      "SLPSTART",             0,  "SCCU",     "SLPSTART",     0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "RTCIF",                0,  "RTC",      "RTCIF",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_RESET",            0,  "DSP",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USB_RESET",            0,  "USB",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DMA1_RESET",           0,  "DMAC",     "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SSC0_RESET",           0,  "SSC",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SIM_RESET",            0,  "SIM",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USART0_RESET",         0,  "USART0",   "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "USART1_RESET",         0,  "USART1",   "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DISP_RESET",           0,  "DIF",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "RTC_RESET",            0,  "RTC",      "MODULE_RESET", 0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              0,  "DSP",      "INT",          0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              1,  "DSP",      "INT",          1 },
    { PMB887X_CHIP_CONNECT, "SCU",      "DSP_INT",              2,  "DSP",      "INT",          2 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                0,  "SCU",      "DSP_TOMCU",    0 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                1,  "SCU",      "DSP_TOMCU",    1 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                2,  "SCU",      "DSP_TOMCU",    2 },
    { PMB887X_CHIP_CONNECT, "DSP",      "TOMCU",                3,  "SCU",      "DSP_TOMCU",    3 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "GPTU0",    "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "GPTU1",    "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "CAPCOM0",  "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "CAPCOM1",  "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "RTC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "TPU",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "USART0",   "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "USART1",   "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "SSC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "SIM",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "DIF",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "I2C",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "SLEEP",                0,  "ADC",      "SLEEP",        0 },
    { PMB887X_CHIP_CONNECT, "RTC",      "WAKEUP",               0,  "SCCU",     "RTC_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "KEYPAD",   "WAKEUP",               0,  "SCCU",     "KPD_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "SCU",      "WAKEUP",               0,  "SCCU",     "EXT_WAKEUP",   0 },
    { PMB887X_CHIP_CONNECT, "VIC",      "WAKEUP",               0,  "SCCU",     "ICU_WAKEUP",   0 },
    { PMB887X_CHIP_CLOCK,   "CGU",      "MS",                   0,  "DSP",      "MS_CLOCK",     0 },
    { PMB887X_CHIP_CLOCK,   "TPU",      "GSM_CLOCK",            0,  "DSP",      "GSM_CLOCK",    0 },
    { PMB887X_CHIP_CLOCK,   "CGU",      "RTC",                  0,  "SCCU",     "clk32",        0 },
    { PMB887X_CHIP_LINK,    "DSP",      "cpu",                  0,  "CPU",      "",             0 },
    { PMB887X_CHIP_LINK,    "SCU",      "sccu",                 0,  "SCCU",     "",             0 },
    { PMB887X_CHIP_LINK,    "SCU",      "dmac",                 0,  "DMAC",     "",             0 },
    { PMB887X_CHIP_LINK,    "SCCU",     "tpu",                  0,  "TPU",      "",             0 },
    { PMB887X_CHIP_LINK,    "TPU",      "dsp",                  0,  "DSP",      "",             0 },
    { PMB887X_CHIP_LINK,    "TPU",      "adc",                  0,  "ADC",      "",             0 },
};

const Pmb887xChip pmb8875_chip = {
    .icache_kb = 8,
    .chip_id = 0x1A00,
    .default_revision = 0x05,
    .default_uid = { 0x1324A000, 0x008D3106, 0x00051F1F },
    .sram_base = 0x00800000,
    .sram_size = 0x18000,
    .sram_mirrors_start = 0x00000000,
    .sram_mirrors_end = 0x00800000,
    .sram_mirrors_step = 0x20000,
    .brom_base = 0x00400000,
    .dsp_hardware_version = 0xE001,
    .dsp_rom_version = 0x0602,
    .modules = pmb8875_modules,
    .modules_count = ARRAY_SIZE(pmb8875_modules),
    .pads = pmb8875_pads,
    .pads_count = ARRAY_SIZE(pmb8875_pads),
    .dedicated_pins = pmb8875_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(pmb8875_dedicated_pins),
    .irq_names = pmb8875_irq_names,
    .irq_names_count = ARRAY_SIZE(pmb8875_irq_names),
    .wires = pmb8875_wires,
    .wires_count = ARRAY_SIZE(pmb8875_wires),
    .mmio = NULL,
    .mmio_count = 0,
};
