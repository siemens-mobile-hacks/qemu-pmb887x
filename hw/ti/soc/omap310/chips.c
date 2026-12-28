#include "qemu/osdep.h"
#include "chip.h"

static const int omap310_microwire_irqs[] = { 34, 35 };

static const int omap310_ih2_irqs[] = { 0 };

static const int omap310_ulpd_irqs[] = { 56 };

static const int omap310_usb_func_irqs[] = { 52, 61, 62 };

static const int omap310_rtc_irqs[] = { 57, 58 };

static const int omap310_mpuio_irqs[] = { 33, 37 };

static const int omap310_camera_irqs[] = { 1 };

static const int omap310_mcbsp1_irqs[] = { 44, 45 };

static const int omap310_mcbsp3_irqs[] = { 42, 43 };

static const int omap310_uart1_irqs[] = { 46 };

static const int omap310_uart2_irqs[] = { 47 };

static const int omap310_mcbsp2_irqs[] = { 4, 5, 63 };

static const int omap310_i2c_irqs[] = { 36 };

static const int omap310_mmc_irqs[] = { 55 };

static const int omap310_timer32k_irqs[] = { 54 };

static const int omap310_uart3_irqs[] = { 15 };

static const int omap310_gpio_irqs[] = { 14 };

static const int omap310_lcdc_irqs[] = { 31 };

static const int omap310_timer1_irqs[] = { 26 };

static const int omap310_timer2_irqs[] = { 30 };

static const int omap310_timer3_irqs[] = { 16 };

static const int omap310_wdt_irqs[] = { 27 };

static const int omap310_dma_irqs[] = { 19, 20, 21, 22, 23, 24, 25 };

static const Omap310ChipModule omap310_modules[] = {
    { "MICROWIRE",          "ti-microwire",         0xFFFB3000, "",             omap310_microwire_irqs, ARRAY_SIZE(omap310_microwire_irqs) },
    { "UART_TIPB_SWITCH",   "ti-uart-tipb-switch",  0xFFFBC800, "",             NULL,                   0 },
    { "IH2",                "ti-ih",                0xFFFE0000, "",             omap310_ih2_irqs,       ARRAY_SIZE(omap310_ih2_irqs) },
    { "ULPD",               "ti-ulpd",              0xFFFE0800, "",             omap310_ulpd_irqs,      ARRAY_SIZE(omap310_ulpd_irqs) },
    { "USB_FUNC",           "ti-usb-func",          0xFFFB4000, "",             omap310_usb_func_irqs,  ARRAY_SIZE(omap310_usb_func_irqs) },
    { "RTC",                "ti-rtc",               0xFFFB4800, "",             omap310_rtc_irqs,       ARRAY_SIZE(omap310_rtc_irqs) },
    { "MPUIO",              "ti-mpuio",             0xFFFB5000, "",             omap310_mpuio_irqs,     ARRAY_SIZE(omap310_mpuio_irqs) },
    { "CAMERA",             "ti-camera",            0xFFFB6800, "",             omap310_camera_irqs,    ARRAY_SIZE(omap310_camera_irqs) },
    { "CONFIG",             "ti-config",            0xFFFE1000, "",             NULL,                   0 },
    { "IH1",                "ti-ih",                0xFFFECB00, "",             NULL,                   0 },
    { "DPLL1",              "ti-dpll",              0xFFFECF00, "",             NULL,                   0 },
    { "DSP_CLKM",           "ti-dsp-clkm",          0xE1008000, "",             NULL,                   0 },
    { "MCBSP1",             "ti-mcbsp",             0xE1011800, "",             omap310_mcbsp1_irqs,    ARRAY_SIZE(omap310_mcbsp1_irqs) },
    { "MCBSP3",             "ti-mcbsp",             0xE1017000, "",             omap310_mcbsp3_irqs,    ARRAY_SIZE(omap310_mcbsp3_irqs) },
    { "CLKM",               "ti-clkm",              0xFFFECE00, "",             NULL,                   0 },
    { "UART1",              "ti-uart",              0xFFFB0000, "",             omap310_uart1_irqs,     ARRAY_SIZE(omap310_uart1_irqs) },
    { "UART2",              "ti-uart",              0xFFFB0800, "",             omap310_uart2_irqs,     ARRAY_SIZE(omap310_uart2_irqs) },
    { "MCBSP2",             "ti-mcbsp",             0xFFFB1000, "",             omap310_mcbsp2_irqs,    ARRAY_SIZE(omap310_mcbsp2_irqs) },
    { "I2C",                "ti-i2c",               0xFFFB3800, "",             omap310_i2c_irqs,       ARRAY_SIZE(omap310_i2c_irqs) },
    { "MMC",                "ti-mmc",               0xFFFB7800, "",             omap310_mmc_irqs,       ARRAY_SIZE(omap310_mmc_irqs) },
    { "TIMER32K",           "ti-timer32k",          0xFFFB9000, "",             omap310_timer32k_irqs,  ARRAY_SIZE(omap310_timer32k_irqs) },
    { "UART3",              "ti-uart",              0xFFFB9800, "",             omap310_uart3_irqs,     ARRAY_SIZE(omap310_uart3_irqs) },
    { "GPIO",               "ti-gpio",              0xFFFCE000, "ARM_GPIO_CK",  omap310_gpio_irqs,      ARRAY_SIZE(omap310_gpio_irqs) },
    { "LCDC",               "ti-lcdc",              0xFFFEC000, "LCD_CK",       omap310_lcdc_irqs,      ARRAY_SIZE(omap310_lcdc_irqs) },
    { "TIMER1",             "ti-timer",             0xFFFEC500, "MPUTIM_CK",    omap310_timer1_irqs,    ARRAY_SIZE(omap310_timer1_irqs) },
    { "TIMER2",             "ti-timer",             0xFFFEC600, "MPUTIM_CK",    omap310_timer2_irqs,    ARRAY_SIZE(omap310_timer2_irqs) },
    { "TIMER3",             "ti-timer",             0xFFFEC700, "MPUTIM_CK",    omap310_timer3_irqs,    ARRAY_SIZE(omap310_timer3_irqs) },
    { "WDT",                "ti-wdt",               0xFFFEC800, "MPUWD_CK",     omap310_wdt_irqs,       ARRAY_SIZE(omap310_wdt_irqs) },
    { "TC",                 "ti-tc",                0xFFFECC00, "TC_CK",        NULL,                   0 },
    { "JTAG",               "ti-jtag",              0xFFFED400, "",             NULL,                   0 },
    { "DMA",                "ti-dma",               0xFFFED800, "TC_CK",        omap310_dma_irqs,       ARRAY_SIZE(omap310_dma_irqs) },
};

static const Omap310ChipDedicatedPin omap310_dedicated_pins[] = {
    { "DVDD2",          "CONFIG",   "DVDD2",        OMAP310_PULL_NONE },
    { "FLASH_A1",       "TC",       "FLASH_A1",     OMAP310_PULL_NONE },
    { "FLASH_A10",      "TC",       "FLASH_A10",    OMAP310_PULL_NONE },
    { "FLASH_A11",      "TC",       "FLASH_A11",    OMAP310_PULL_NONE },
    { "FLASH_A12",      "TC",       "FLASH_A12",    OMAP310_PULL_NONE },
    { "FLASH_A13",      "TC",       "FLASH_A13",    OMAP310_PULL_NONE },
    { "FLASH_A14",      "TC",       "FLASH_A14",    OMAP310_PULL_NONE },
    { "FLASH_A15",      "TC",       "FLASH_A15",    OMAP310_PULL_NONE },
    { "FLASH_A16",      "TC",       "FLASH_A16",    OMAP310_PULL_NONE },
    { "FLASH_A17",      "TC",       "FLASH_A17",    OMAP310_PULL_NONE },
    { "FLASH_A18",      "TC",       "FLASH_A18",    OMAP310_PULL_NONE },
    { "FLASH_A19",      "TC",       "FLASH_A19",    OMAP310_PULL_NONE },
    { "FLASH_A2",       "TC",       "FLASH_A2",     OMAP310_PULL_NONE },
    { "FLASH_A20",      "TC",       "FLASH_A20",    OMAP310_PULL_NONE },
    { "FLASH_A21",      "TC",       "FLASH_A21",    OMAP310_PULL_NONE },
    { "FLASH_A22",      "TC",       "FLASH_A22",    OMAP310_PULL_NONE },
    { "FLASH_A23",      "TC",       "FLASH_A23",    OMAP310_PULL_NONE },
    { "FLASH_A24",      "TC",       "FLASH_A24",    OMAP310_PULL_NONE },
    { "FLASH_A3",       "TC",       "FLASH_A3",     OMAP310_PULL_NONE },
    { "FLASH_A4",       "TC",       "FLASH_A4",     OMAP310_PULL_NONE },
    { "FLASH_A5",       "TC",       "FLASH_A5",     OMAP310_PULL_NONE },
    { "FLASH_A6",       "TC",       "FLASH_A6",     OMAP310_PULL_NONE },
    { "FLASH_A7",       "TC",       "FLASH_A7",     OMAP310_PULL_NONE },
    { "FLASH_A8",       "TC",       "FLASH_A8",     OMAP310_PULL_NONE },
    { "FLASH_A9",       "TC",       "FLASH_A9",     OMAP310_PULL_NONE },
    { "FLASH_CS0",      "TC",       "FLASH_CS0",    OMAP310_PULL_NONE },
    { "FLASH_CS1",      "TC",       "FLASH_CS1",    OMAP310_PULL_NONE },
    { "FLASH_CS2",      "TC",       "FLASH_CS2",    OMAP310_PULL_NONE },
    { "FLASH_CS3",      "TC",       "FLASH_CS3",    OMAP310_PULL_NONE },
    { "FLASH_D0",       "TC",       "FLASH_D0",     OMAP310_PULL_NONE },
    { "FLASH_D1",       "TC",       "FLASH_D1",     OMAP310_PULL_NONE },
    { "FLASH_D10",      "TC",       "FLASH_D10",    OMAP310_PULL_NONE },
    { "FLASH_D11",      "TC",       "FLASH_D11",    OMAP310_PULL_NONE },
    { "FLASH_D12",      "TC",       "FLASH_D12",    OMAP310_PULL_NONE },
    { "FLASH_D13",      "TC",       "FLASH_D13",    OMAP310_PULL_NONE },
    { "FLASH_D14",      "TC",       "FLASH_D14",    OMAP310_PULL_NONE },
    { "FLASH_D15",      "TC",       "FLASH_D15",    OMAP310_PULL_NONE },
    { "FLASH_D2",       "TC",       "FLASH_D2",     OMAP310_PULL_NONE },
    { "FLASH_D3",       "TC",       "FLASH_D3",     OMAP310_PULL_NONE },
    { "FLASH_D4",       "TC",       "FLASH_D4",     OMAP310_PULL_NONE },
    { "FLASH_D5",       "TC",       "FLASH_D5",     OMAP310_PULL_NONE },
    { "FLASH_D6",       "TC",       "FLASH_D6",     OMAP310_PULL_NONE },
    { "FLASH_D7",       "TC",       "FLASH_D7",     OMAP310_PULL_NONE },
    { "FLASH_D8",       "TC",       "FLASH_D8",     OMAP310_PULL_NONE },
    { "FLASH_D9",       "TC",       "FLASH_D9",     OMAP310_PULL_NONE },
    { "FLASH_OE",       "TC",       "FLASH_OE",     OMAP310_PULL_NONE },
    { "FLASH_WE",       "TC",       "FLASH_WE",     OMAP310_PULL_NONE },
    { "I2C_SCL",        "I2C",      "SCL",          OMAP310_PULL_NONE },
    { "I2C_SDA",        "I2C",      "SDA",          OMAP310_PULL_NONE },
    { "KB_C0",          "MPUIO",    "KB_C0",        OMAP310_PULL_NONE },
    { "KB_C1",          "MPUIO",    "KB_C1",        OMAP310_PULL_NONE },
    { "KB_C2",          "MPUIO",    "KB_C2",        OMAP310_PULL_NONE },
    { "KB_C3",          "MPUIO",    "KB_C3",        OMAP310_PULL_NONE },
    { "KB_C4",          "MPUIO",    "KB_C4",        OMAP310_PULL_NONE },
    { "KB_C5",          "MPUIO",    "KB_C5",        OMAP310_PULL_NONE },
    { "KB_R0",          "MPUIO",    "KB_R0",        OMAP310_PULL_NONE },
    { "KB_R1",          "MPUIO",    "KB_R1",        OMAP310_PULL_NONE },
    { "KB_R2",          "MPUIO",    "KB_R2",        OMAP310_PULL_NONE },
    { "KB_R3",          "MPUIO",    "KB_R3",        OMAP310_PULL_NONE },
    { "KB_R4",          "MPUIO",    "KB_R4",        OMAP310_PULL_NONE },
    { "LCD_AC",         "LCDC",     "LCD_AC",       OMAP310_PULL_NONE },
    { "LCD_HS",         "LCDC",     "LCD_HS",       OMAP310_PULL_NONE },
    { "LCD_P0",         "LCDC",     "LCD_P0",       OMAP310_PULL_NONE },
    { "LCD_P1",         "LCDC",     "LCD_P1",       OMAP310_PULL_NONE },
    { "LCD_P10",        "LCDC",     "LCD_P10",      OMAP310_PULL_NONE },
    { "LCD_P11",        "LCDC",     "LCD_P11",      OMAP310_PULL_NONE },
    { "LCD_P12",        "LCDC",     "LCD_P12",      OMAP310_PULL_NONE },
    { "LCD_P13",        "LCDC",     "LCD_P13",      OMAP310_PULL_NONE },
    { "LCD_P14",        "LCDC",     "LCD_P14",      OMAP310_PULL_NONE },
    { "LCD_P15",        "LCDC",     "LCD_P15",      OMAP310_PULL_NONE },
    { "LCD_P2",         "LCDC",     "LCD_P2",       OMAP310_PULL_NONE },
    { "LCD_P3",         "LCDC",     "LCD_P3",       OMAP310_PULL_NONE },
    { "LCD_P4",         "LCDC",     "LCD_P4",       OMAP310_PULL_NONE },
    { "LCD_P5",         "LCDC",     "LCD_P5",       OMAP310_PULL_NONE },
    { "LCD_P6",         "LCDC",     "LCD_P6",       OMAP310_PULL_NONE },
    { "LCD_P7",         "LCDC",     "LCD_P7",       OMAP310_PULL_NONE },
    { "LCD_P8",         "LCDC",     "LCD_P8",       OMAP310_PULL_NONE },
    { "LCD_P9",         "LCDC",     "LCD_P9",       OMAP310_PULL_NONE },
    { "LCD_PCLK",       "LCDC",     "LCD_PCLK",     OMAP310_PULL_NONE },
    { "LCD_VS",         "LCDC",     "LCD_VS",       OMAP310_PULL_NONE },
    { "MCBSP1_CLKS",    "MCBSP1",   "CLKS",         OMAP310_PULL_NONE },
    { "MMC_CLK",        "MMC",      "CLK",          OMAP310_PULL_NONE },
    { "MPUIO1",         "MPUIO",    "MPUIO1",       OMAP310_PULL_NONE },
    { "SDRAM_D0",       "TC",       "SDRAM_D0",     OMAP310_PULL_NONE },
    { "SDRAM_D1",       "TC",       "SDRAM_D1",     OMAP310_PULL_NONE },
    { "SDRAM_D10",      "TC",       "SDRAM_D10",    OMAP310_PULL_NONE },
    { "SDRAM_D11",      "TC",       "SDRAM_D11",    OMAP310_PULL_NONE },
    { "SDRAM_D12",      "TC",       "SDRAM_D12",    OMAP310_PULL_NONE },
    { "SDRAM_D13",      "TC",       "SDRAM_D13",    OMAP310_PULL_NONE },
    { "SDRAM_D14",      "TC",       "SDRAM_D14",    OMAP310_PULL_NONE },
    { "SDRAM_D15",      "TC",       "SDRAM_D15",    OMAP310_PULL_NONE },
    { "SDRAM_D2",       "TC",       "SDRAM_D2",     OMAP310_PULL_NONE },
    { "SDRAM_D3",       "TC",       "SDRAM_D3",     OMAP310_PULL_NONE },
    { "SDRAM_D4",       "TC",       "SDRAM_D4",     OMAP310_PULL_NONE },
    { "SDRAM_D5",       "TC",       "SDRAM_D5",     OMAP310_PULL_NONE },
    { "SDRAM_D6",       "TC",       "SDRAM_D6",     OMAP310_PULL_NONE },
    { "SDRAM_D7",       "TC",       "SDRAM_D7",     OMAP310_PULL_NONE },
    { "SDRAM_D8",       "TC",       "SDRAM_D8",     OMAP310_PULL_NONE },
    { "SDRAM_D9",       "TC",       "SDRAM_D9",     OMAP310_PULL_NONE },
    { "SDRAM_WE",       "TC",       "SDRAM_WE",     OMAP310_PULL_NONE },
    { "USB_DM",         "USB_FUNC", "DM",           OMAP310_PULL_NONE },
    { "USB_DP",         "USB_FUNC", "DP",           OMAP310_PULL_NONE },
    { "USB_PUEN",       "USB_FUNC", "PUEN",         OMAP310_PULL_NONE },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp1_fsx_functions[] = {
    { 0,    "MCBSP1",   "FSX",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
    { 1,    "MCBSP1",   "DX",   PIN_PAD_OUTPUT,                 -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp1_dx_functions[] = {
    { 0,    "MCBSP1",   "DX",   PIN_PAD_OUTPUT,                 -1 },
    { 1,    "MCBSP1",   "FSX",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp1_dr_functions[] = {
    { 0,    "MCBSP1",   "DR",   PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_exclk_functions[] = {
    { 0,    "CAMERA",   "EXCLK",    PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_lclk_functions[] = {
    { 0,    "CAMERA",   "LCLK", PIN_PAD_INPUT,  0 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d7_functions[] = {
    { 0,    "CAMERA",       "D7",   PIN_PAD_INPUT,  -1 },
    { 2,    "MICROWIRE",    "CS0",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d6_functions[] = {
    { 0,    "CAMERA",       "D6",   PIN_PAD_INPUT,  -1 },
    { 2,    "MICROWIRE",    "CS3",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d5_functions[] = {
    { 0,    "CAMERA",   "D5",   PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d4_functions[] = {
    { 0,    "CAMERA",   "D4",   PIN_PAD_INPUT,  -1 },
    { 2,    "UART3",    "TXD",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d3_functions[] = {
    { 0,    "CAMERA",   "D3",   PIN_PAD_INPUT,  -1 },
    { 2,    "UART3",    "RXD",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d2_functions[] = {
    { 0,    "CAMERA",   "D2",   PIN_PAD_INPUT,  -1 },
    { 2,    "UART3",    "CTS",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d1_functions[] = {
    { 0,    "CAMERA",   "D1",   PIN_PAD_INPUT,  -1 },
    { 2,    "UART3",    "RTS",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_d0_functions[] = {
    { 0,    "CAMERA",   "D0",       PIN_PAD_INPUT,                  -1 },
    { 2,    "MPUIO",    "MPUIO12",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_vs_functions[] = {
    { 0,    "CAMERA",   "VS",   PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_hs_functions[] = {
    { 0,    "CAMERA",   "HS",   PIN_PAD_INPUT,  -1 },
    { 2,    "UART2",    "CTS",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_cam_rstz_functions[] = {
    { 0,    "CAMERA",   "RSTZ", PIN_PAD_OUTPUT, -1 },
    { 2,    "UART2",    "RTS",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart3_tx_functions[] = {
    { 1,    "UART3",    "TXD",  PIN_PAD_OUTPUT, -1 },
    { 4,    "UART2",    "TXD",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart3_rx_functions[] = {
    { 0,    "UART3",    "RXD",  PIN_PAD_INPUT,  1 },
    { 3,    "UART2",    "RXD",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio15_functions[] = {
    { 0,    "GPIO",     "GPIO15",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "MPUIO",    "KB_R7",    PIN_PAD_INPUT,                  1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio14_functions[] = {
    { 0,    "GPIO",     "GPIO14",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "MPUIO",    "KB_R6",    PIN_PAD_INPUT,                  1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio13_functions[] = {
    { 0,    "GPIO",     "GPIO13",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "MPUIO",    "KB_R5",    PIN_PAD_INPUT,                  1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio12_functions[] = {
    { 0,    "GPIO",     "GPIO12",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "MCBSP3",   "FSX",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
};

static const Omap310ChipPadFunction omap310_pad_gpio11_functions[] = {
    { 0,    "GPIO", "GPIO11",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio7_functions[] = {
    { 0,    "GPIO", "GPIO7",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "MMC",  "DAT2",     PIN_PAD_INPUT | PIN_PAD_OUTPUT, 1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio6_functions[] = {
    { 0,    "GPIO",     "GPIO6",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 2,    "MCBSP3",   "FSX",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio4_functions[] = {
    { 0,    "GPIO",     "GPIO4",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 2,    "MCBSP3",   "FSX",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio3_functions[] = {
    { 0,    "GPIO",     "GPIO3",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 2,    "MCBSP3",   "FSX",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio2_functions[] = {
    { 0,    "GPIO", "GPIO2",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio1_functions[] = {
    { 0,    "GPIO",     "GPIO1",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 1,    "UART3",    "RTS",      PIN_PAD_OUTPUT,                 -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio0_functions[] = {
    { 0,    "GPIO",     "GPIO0",        PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
    { 2,    "CONFIG",   "GPIO0_VBUS",   PIN_PAD_INPUT,                  0 },
};

static const Omap310ChipPadFunction omap310_pad_mpuio5_functions[] = {
    { 0,    "MPUIO",    "MPUIO5",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mpuio4_functions[] = {
    { 0,    "MPUIO",    "MPUIO4",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mpuio2_functions[] = {
    { 0,    "MPUIO",    "MPUIO2",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uwire_sdi_functions[] = {
    { 1,    "UART3",    "DSR",  PIN_PAD_INPUT,  1 },
    { 2,    "UART1",    "DSR",  PIN_PAD_INPUT,  1 },
    { 3,    "MCBSP3",   "DR",   PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_uwire_sdo_functions[] = {
    { 1,    "UART3",    "DTR",  PIN_PAD_OUTPUT, -1 },
    { 2,    "UART1",    "DTR",  PIN_PAD_OUTPUT, -1 },
    { 3,    "MCBSP3",   "DX",   PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uwire_sclk_functions[] = {
    { 1,    "MPUIO",    "KB_C7",    PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uwire_cs0_functions[] = {
    { 1,    "MICROWIRE",    "CS0",  PIN_PAD_OUTPUT,                 -1 },
    { 2,    "MCBSP3",       "CLKX", PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uwire_cs3_functions[] = {
    { 1,    "MICROWIRE",    "CS3",      PIN_PAD_OUTPUT, -1 },
    { 2,    "MPUIO",        "KB_C6",    PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mpu_boot_functions[] = {
    { 0,    "TC",       "MPU_BOOT", PIN_PAD_INPUT,  -1 },
    { 1,    "MCBSP3",   "DR",       PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_rst_host_out_functions[] = {
    { 1,    "MCBSP3",   "DX",   PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp3_clkx_functions[] = {
    { 1,    "MCBSP3",   "CLKX", PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart1_rts_functions[] = {
    { 1,    "UART1",    "RTS",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart1_cts_functions[] = {
    { 0,    "UART1",    "CTS",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart1_rx_functions[] = {
    { 0,    "UART1",    "RXD",  PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart1_tx_functions[] = {
    { 1,    "UART1",    "TXD",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcsi1_dout_functions[] = {
    { 1,    "UART1",    "TXD",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart3_clkreq_functions[] = {
    { 1,    "UART3",    "CTS",  PIN_PAD_INPUT,  0 },
    { 2,    "UART1",    "DSR",  PIN_PAD_INPUT,  1 },
};

static const Omap310ChipPadFunction omap310_pad_bclk_functions[] = {
    { 1,    "UART3",    "RTS",  PIN_PAD_OUTPUT, -1 },
    { 2,    "UART1",    "DTR",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcsi1_clk_functions[] = {
    { 1,    "UART1",    "RXD",  PIN_PAD_INPUT,  0 },
};

static const Omap310ChipPadFunction omap310_pad_mcsi1_din_functions[] = {
    { 1,    "UART1",    "CTS",  PIN_PAD_INPUT,  0 },
};

static const Omap310ChipPadFunction omap310_pad_clk32k_out_functions[] = {
    { 1,    "MPUIO",    "MPUIO0",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mmc_dat3_functions[] = {
    { 0,    "MMC",      "DAT3",     PIN_PAD_INPUT | PIN_PAD_OUTPUT, 1 },
    { 2,    "MPUIO",    "MPUIO6",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mmc_dat0_functions[] = {
    { 0,    "MMC",  "DAT0", PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mmc_dat2_functions[] = {
    { 0,    "MMC",      "DAT2",     PIN_PAD_INPUT | PIN_PAD_OUTPUT, 1 },
    { 2,    "MPUIO",    "MPUIO11",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mmc_dat1_functions[] = {
    { 0,    "MMC",      "DAT1",     PIN_PAD_INPUT | PIN_PAD_OUTPUT, 1 },
    { 2,    "MPUIO",    "MPUIO7",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mmc_cmd_functions[] = {
    { 0,    "MMC",  "CMD",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcsi2_sync_functions[] = {
    { 1,    "GPIO", "GPIO7",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio9_functions[] = {
    { 0,    "GPIO", "GPIO9",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_gpio8_functions[] = {
    { 0,    "GPIO", "GPIO8",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mpuio3_functions[] = {
    { 0,    "MPUIO",    "MPUIO3",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_dr_functions[] = {
    { 0,    "MCBSP2",   "DR",   PIN_PAD_INPUT,  -1 },
    { 1,    "MCBSP2",   "DX",   PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_fsx_functions[] = {
    { 0,    "MCBSP2",   "FSX",  PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_clkr_functions[] = {
    { 0,    "MCBSP2",   "CLKR",     PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
    { 1,    "GPIO",     "GPIO11",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_clkx_functions[] = {
    { 0,    "MCBSP2",   "CLKX", PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_fsr_functions[] = {
    { 0,    "MCBSP2",   "FSR",      PIN_PAD_INPUT | PIN_PAD_OUTPUT, 0 },
    { 1,    "GPIO",     "GPIO12",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_mcbsp2_dout_functions[] = {
    { 0,    "MCBSP2",   "DX",   PIN_PAD_OUTPUT, -1 },
    { 1,    "MCBSP2",   "DR",   PIN_PAD_INPUT,  -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart2_rx_functions[] = {
    { 0,    "UART2",    "RXD",  PIN_PAD_INPUT,  1 },
};

static const Omap310ChipPadFunction omap310_pad_uart2_cts_functions[] = {
    { 0,    "UART2",    "CTS",      PIN_PAD_INPUT,                  1 },
    { 2,    "GPIO",     "GPIO7",    PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart2_rts_functions[] = {
    { 1,    "UART2",    "RTS",      PIN_PAD_OUTPUT,                 -1 },
    { 3,    "MPUIO",    "MPUIO5",   PIN_PAD_INPUT | PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPadFunction omap310_pad_uart2_tx_functions[] = {
    { 1,    "UART2",    "TXD",  PIN_PAD_OUTPUT, -1 },
};

static const Omap310ChipPad omap310_pads[] = {
    { "MCBSP1_FSX",     20, 12, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_mcbsp1_fsx_functions,   ARRAY_SIZE(omap310_pad_mcbsp1_fsx_functions) },
    { "MCBSP1_DX",      20, 15, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_mcbsp1_dx_functions,    ARRAY_SIZE(omap310_pad_mcbsp1_dx_functions) },
    { "MCBSP1_DR",      -1, 0,  64, 16, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp1_dr_functions,    ARRAY_SIZE(omap310_pad_mcbsp1_dr_functions) },
    { "CAM_EXCLK",      20, 21, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_exclk_functions,    ARRAY_SIZE(omap310_pad_cam_exclk_functions) },
    { "CAM_LCLK",       20, 24, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_lclk_functions,     ARRAY_SIZE(omap310_pad_cam_lclk_functions) },
    { "CAM_D7",         20, 27, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_d7_functions,       ARRAY_SIZE(omap310_pad_cam_d7_functions) },
    { "CAM_D6",         24, 0,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_d6_functions,       ARRAY_SIZE(omap310_pad_cam_d6_functions) },
    { "CAM_D5",         24, 3,  64, 21, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_cam_d5_functions,       ARRAY_SIZE(omap310_pad_cam_d5_functions) },
    { "CAM_D4",         24, 6,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_d4_functions,       ARRAY_SIZE(omap310_pad_cam_d4_functions) },
    { "CAM_D3",         24, 9,  64, 23, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_cam_d3_functions,       ARRAY_SIZE(omap310_pad_cam_d3_functions) },
    { "CAM_D2",         24, 12, 64, 24, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_cam_d2_functions,       ARRAY_SIZE(omap310_pad_cam_d2_functions) },
    { "CAM_D1",         24, 15, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_d1_functions,       ARRAY_SIZE(omap310_pad_cam_d1_functions) },
    { "CAM_D0",         24, 18, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_d0_functions,       ARRAY_SIZE(omap310_pad_cam_d0_functions) },
    { "CAM_VS",         24, 21, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_vs_functions,       ARRAY_SIZE(omap310_pad_cam_vs_functions) },
    { "CAM_HS",         24, 24, 64, 28, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_cam_hs_functions,       ARRAY_SIZE(omap310_pad_cam_hs_functions) },
    { "CAM_RSTZ",       24, 27, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_cam_rstz_functions,     ARRAY_SIZE(omap310_pad_cam_rstz_functions) },
    { "UART3_TX",       28, 0,  -1, 0,  PIN_PAD_PULL_NONE,  0x01,   omap310_pad_uart3_tx_functions,     ARRAY_SIZE(omap310_pad_uart3_tx_functions) },
    { "UART3_RX",       28, 3,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_uart3_rx_functions,     ARRAY_SIZE(omap310_pad_uart3_rx_functions) },
    { "GPIO15",         28, 6,  68, 0,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio15_functions,       ARRAY_SIZE(omap310_pad_gpio15_functions) },
    { "GPIO14",         28, 9,  68, 1,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio14_functions,       ARRAY_SIZE(omap310_pad_gpio14_functions) },
    { "GPIO13",         28, 12, 68, 2,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio13_functions,       ARRAY_SIZE(omap310_pad_gpio13_functions) },
    { "GPIO12",         28, 15, 68, 3,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio12_functions,       ARRAY_SIZE(omap310_pad_gpio12_functions) },
    { "GPIO11",         28, 18, 68, 4,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio11_functions,       ARRAY_SIZE(omap310_pad_gpio11_functions) },
    { "GPIO7",          28, 21, 68, 5,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio7_functions,        ARRAY_SIZE(omap310_pad_gpio7_functions) },
    { "GPIO6",          28, 24, 68, 6,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio6_functions,        ARRAY_SIZE(omap310_pad_gpio6_functions) },
    { "GPIO4",          28, 27, 68, 7,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio4_functions,        ARRAY_SIZE(omap310_pad_gpio4_functions) },
    { "GPIO3",          32, 0,  68, 8,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio3_functions,        ARRAY_SIZE(omap310_pad_gpio3_functions) },
    { "GPIO2",          32, 3,  68, 9,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio2_functions,        ARRAY_SIZE(omap310_pad_gpio2_functions) },
    { "GPIO1",          32, 6,  68, 10, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio1_functions,        ARRAY_SIZE(omap310_pad_gpio1_functions) },
    { "GPIO0",          32, 9,  68, 11, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio0_functions,        ARRAY_SIZE(omap310_pad_gpio0_functions) },
    { "MPUIO5",         32, 12, 68, 12, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mpuio5_functions,       ARRAY_SIZE(omap310_pad_mpuio5_functions) },
    { "MPUIO4",         32, 15, 68, 13, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mpuio4_functions,       ARRAY_SIZE(omap310_pad_mpuio4_functions) },
    { "MPUIO2",         32, 18, 68, 14, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mpuio2_functions,       ARRAY_SIZE(omap310_pad_mpuio2_functions) },
    { "UWIRE_SDI",      36, 0,  68, 18, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uwire_sdi_functions,    ARRAY_SIZE(omap310_pad_uwire_sdi_functions) },
    { "UWIRE_SDO",      36, 3,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_uwire_sdo_functions,    ARRAY_SIZE(omap310_pad_uwire_sdo_functions) },
    { "UWIRE_SCLK",     36, 6,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_uwire_sclk_functions,   ARRAY_SIZE(omap310_pad_uwire_sclk_functions) },
    { "UWIRE_CS0",      36, 9,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_uwire_cs0_functions,    ARRAY_SIZE(omap310_pad_uwire_cs0_functions) },
    { "UWIRE_CS3",      36, 12, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_uwire_cs3_functions,    ARRAY_SIZE(omap310_pad_uwire_cs3_functions) },
    { "CONF",           -1, 0,  76, 9,  PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "TDI",            -1, 0,  76, 10, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "TMS",            -1, 0,  76, 11, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "TCK",            -1, 0,  76, 12, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "TRST",           -1, 0,  76, 13, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "EMU0",           -1, 0,  68, 25, PIN_PAD_PULL_UP,    0x00,   NULL,                               0 },
    { "EMU1",           -1, 0,  68, 26, PIN_PAD_PULL_UP,    0x00,   NULL,                               0 },
    { "MPU_BOOT",       36, 27, 68, 27, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mpu_boot_functions,     ARRAY_SIZE(omap310_pad_mpu_boot_functions) },
    { "RST_HOST_OUT",   40, 0,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_rst_host_out_functions, ARRAY_SIZE(omap310_pad_rst_host_out_functions) },
    { "MCBSP3_CLKX",    40, 3,  68, 29, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp3_clkx_functions,  ARRAY_SIZE(omap310_pad_mcbsp3_clkx_functions) },
    { "UART1_RTS",      40, 12, -1, 0,  PIN_PAD_PULL_NONE,  0x01,   omap310_pad_uart1_rts_functions,    ARRAY_SIZE(omap310_pad_uart1_rts_functions) },
    { "UART1_CTS",      -1, 0,  72, 1,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uart1_cts_functions,    ARRAY_SIZE(omap310_pad_uart1_cts_functions) },
    { "UART1_RX",       -1, 0,  72, 2,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uart1_rx_functions,     ARRAY_SIZE(omap310_pad_uart1_rx_functions) },
    { "UART1_TX",       40, 21, -1, 0,  PIN_PAD_PULL_NONE,  0x01,   omap310_pad_uart1_tx_functions,     ARRAY_SIZE(omap310_pad_uart1_tx_functions) },
    { "MCSI1_DOUT",     40, 24, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_mcsi1_dout_functions,   ARRAY_SIZE(omap310_pad_mcsi1_dout_functions) },
    { "UART3_CLKREQ",   40, 27, 72, 5,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uart3_clkreq_functions, ARRAY_SIZE(omap310_pad_uart3_clkreq_functions) },
    { "BCLK",           44, 0,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_bclk_functions,         ARRAY_SIZE(omap310_pad_bclk_functions) },
    { "MCSI1_SYNC",     44, 3,  72, 7,  PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "MCSI1_CLK",      44, 6,  72, 8,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcsi1_clk_functions,    ARRAY_SIZE(omap310_pad_mcsi1_clk_functions) },
    { "MCSI1_DIN",      44, 9,  72, 9,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcsi1_din_functions,    ARRAY_SIZE(omap310_pad_mcsi1_din_functions) },
    { "CLK32K_OUT",     44, 12, -1, 0,  PIN_PAD_PULL_NONE,  0x00,   omap310_pad_clk32k_out_functions,   ARRAY_SIZE(omap310_pad_clk32k_out_functions) },
    { "MMC_DAT3",       56, 12, 76, 8,  PIN_PAD_PULL_UP,    0x00,   omap310_pad_mmc_dat3_functions,     ARRAY_SIZE(omap310_pad_mmc_dat3_functions) },
    { "MMC_DAT0",       -1, 0,  72, 16, PIN_PAD_PULL_UP,    0x00,   omap310_pad_mmc_dat0_functions,     ARRAY_SIZE(omap310_pad_mmc_dat0_functions) },
    { "MMC_DAT2",       44, 18, 72, 12, PIN_PAD_PULL_UP,    0x00,   omap310_pad_mmc_dat2_functions,     ARRAY_SIZE(omap310_pad_mmc_dat2_functions) },
    { "MMC_DAT1",       44, 24, 72, 14, PIN_PAD_PULL_UP,    0x00,   omap310_pad_mmc_dat1_functions,     ARRAY_SIZE(omap310_pad_mmc_dat1_functions) },
    { "MMC_CMD",        -1, 0,  72, 15, PIN_PAD_PULL_UP,    0x00,   omap310_pad_mmc_cmd_functions,      ARRAY_SIZE(omap310_pad_mmc_cmd_functions) },
    { "MCSI2_CLK",      48, 3,  72, 17, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "MCSI2_DIN",      48, 6,  72, 18, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "MCSI2_DOUT",     48, 9,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   NULL,                               0 },
    { "MCSI2_SYNC",     48, 12, 72, 20, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcsi2_sync_functions,   ARRAY_SIZE(omap310_pad_mcsi2_sync_functions) },
    { "UART2_CLKREQ",   48, 18, 72, 22, PIN_PAD_PULL_DOWN,  0x00,   NULL,                               0 },
    { "GPIO9",          -1, 0,  72, 23, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio9_functions,        ARRAY_SIZE(omap310_pad_gpio9_functions) },
    { "GPIO8",          -1, 0,  72, 24, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_gpio8_functions,        ARRAY_SIZE(omap310_pad_gpio8_functions) },
    { "MPUIO3",         -1, 0,  72, 25, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mpuio3_functions,       ARRAY_SIZE(omap310_pad_mpuio3_functions) },
    { "MCBSP2_DR",      52, 0,  72, 26, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_dr_functions,    ARRAY_SIZE(omap310_pad_mcbsp2_dr_functions) },
    { "MCBSP2_FSX",     -1, 0,  72, 27, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_fsx_functions,   ARRAY_SIZE(omap310_pad_mcbsp2_fsx_functions) },
    { "MCBSP2_CLKR",    52, 6,  72, 28, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_clkr_functions,  ARRAY_SIZE(omap310_pad_mcbsp2_clkr_functions) },
    { "MCBSP2_CLKX",    -1, 0,  72, 29, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_clkx_functions,  ARRAY_SIZE(omap310_pad_mcbsp2_clkx_functions) },
    { "MCBSP2_FSR",     52, 12, 72, 30, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_fsr_functions,   ARRAY_SIZE(omap310_pad_mcbsp2_fsr_functions) },
    { "MCBSP2_DOUT",    52, 15, 72, 31, PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_mcbsp2_dout_functions,  ARRAY_SIZE(omap310_pad_mcbsp2_dout_functions) },
    { "UART2_RX",       52, 18, 76, 0,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uart2_rx_functions,     ARRAY_SIZE(omap310_pad_uart2_rx_functions) },
    { "UART2_CTS",      52, 21, 76, 1,  PIN_PAD_PULL_DOWN,  0x00,   omap310_pad_uart2_cts_functions,    ARRAY_SIZE(omap310_pad_uart2_cts_functions) },
    { "UART2_RTS",      52, 24, -1, 0,  PIN_PAD_PULL_NONE,  0x01,   omap310_pad_uart2_rts_functions,    ARRAY_SIZE(omap310_pad_uart2_rts_functions) },
    { "UART2_TX",       52, 27, -1, 0,  PIN_PAD_PULL_NONE,  0x01,   omap310_pad_uart2_tx_functions,     ARRAY_SIZE(omap310_pad_uart2_tx_functions) },
    { "FLASH_CS2",      56, 6,  -1, 0,  PIN_PAD_PULL_NONE,  0x00,   NULL,                               0 },
};

static const Omap310ChipMmio omap310_mmio[] = {
    { "UART1",              1,  0xE1010000 },
    { "UART2",              1,  0xE1010800 },
    { "UART3",              1,  0xE1019800 },
    { "UART_TIPB_SWITCH",   1,  0xE101C800 },
};

static const Omap310ChipWire omap310_wires[] = {
    { OMAP310_CHIP_CONNECT, "CPU",              "standby-wfi",      0,  "CLKM",             "STANDBYWFI",       0 },
    { OMAP310_CHIP_CONNECT, "MCBSP1",           "DMA_TX",           0,  "DMA",              "DMA_REQ",          8 },
    { OMAP310_CHIP_CONNECT, "MCBSP1",           "DMA_RX",           0,  "DMA",              "DMA_REQ",          9 },
    { OMAP310_CHIP_CONNECT, "MCBSP3",           "DMA_TX",           0,  "DMA",              "DMA_REQ",          10 },
    { OMAP310_CHIP_CONNECT, "MCBSP3",           "DMA_RX",           0,  "DMA",              "DMA_REQ",          11 },
    { OMAP310_CHIP_CONNECT, "MCBSP2",           "DMA_TX",           0,  "DMA",              "DMA_REQ",          16 },
    { OMAP310_CHIP_CONNECT, "MCBSP2",           "DMA_RX",           0,  "DMA",              "DMA_REQ",          17 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         0,  "UART1",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         1,  "UART2",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         2,  "UART3",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         0,  "UART1",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         1,  "UART2",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         2,  "UART3",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    0,  "ULPD",             "UART_DPLL_REQ",    0 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    1,  "ULPD",             "UART_DPLL_REQ",    1 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    2,  "ULPD",             "UART_DPLL_REQ",    2 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "MMC_DPLL_REQ",     0,  "ULPD",             "MMC_DPLL_REQ",     0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "MMC",              "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "MMC",              "DMA_TX",           0,  "DMA",              "DMA_REQ",          21 },
    { OMAP310_CHIP_CONNECT, "MMC",              "DMA_RX",           0,  "DMA",              "DMA_REQ",          22 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "I2C",              "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "I2C",              "DMA_RX",           0,  "DMA",              "DMA_REQ",          3 },
    { OMAP310_CHIP_CONNECT, "I2C",              "DMA_TX",           0,  "DMA",              "DMA_REQ",          4 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "USB_DPLL_REQ",     0,  "ULPD",             "USB_DPLL_REQ",     0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "USB_FUNC",         "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "USB_VBUS",         0,  "USB_FUNC",         "VBUS",             0 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_RX",           0,  "DMA",              "DMA_REQ",          26 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_RX",           1,  "DMA",              "DMA_REQ",          27 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_RX",           2,  "DMA",              "DMA_REQ",          28 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_TX",           0,  "DMA",              "DMA_REQ",          29 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_TX",           1,  "DMA",              "DMA_REQ",          30 },
    { OMAP310_CHIP_CONNECT, "USB_FUNC",         "DMA_TX",           2,  "DMA",              "DMA_REQ",          31 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "MICROWIRE",        "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CAMERA",           "DPLL_REQ",         0,  "ULPD",             "CAM_DPLL_REQ",     0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "CAMERA",           "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CAMERA",           "DMA_REQ",          0,  "DMA",              "DMA_REQ",          20 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "DPLL_IDLE",        0,  "DPLL1",            "IDLE",             0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "CHIP_IDLE",        0,  "ULPD",             "CHIP_IDLE",        0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "WAKEUP_nREQ",      0,  "ULPD",             "WAKEUP_nREQ",      0 },
    { OMAP310_CHIP_CONNECT, "ULPD",             "CHIP_nWAKEUP",     0,  "CLKM",             "CHIP_nWAKEUP",     0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART1",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART2",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART3",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "MPUIO",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "MCBSP2",           "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "DSP_CLKM",         "DSPPER_nRST",      0,  "MCBSP1",           "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "DSP_CLKM",         "DSPPER_nRST",      0,  "MCBSP3",           "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "WDT",              "RESET",            0,  "CLKM",             "WDT_RESET",        0 },
    { OMAP310_CHIP_CONNECT, "WDT",              "WATCHDOG",         0,  "CLKM",             "WDT_WATCHDOG",     0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "DPLL1",            "CLKREF",           0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CLKM",             "CLKIN",            0 },
    { OMAP310_CHIP_CLOCK,   "DPLL1",            "CLKOUT",           0,  "CLKM",             "CK_GEN1",          0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "DSP_CLKM",         "CLKIN",            0 },
    { OMAP310_CHIP_CLOCK,   "DPLL1",            "CLKOUT",           0,  "DSP_CLKM",         "CK_GEN2",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUXOR_CK",        0,  "UART1",            "CLKIN_MPU",        0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUXOR_CK",        0,  "UART2",            "CLKIN_MPU",        0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUXOR_CK",        0,  "UART3",            "CLKIN_MPU",        0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUXOR_CK",        0,  "TIMER32K",         "MPUXOR_CK",        0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "UART1",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "UART2",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "UART3",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER32K",         "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "UART_TIPB_SWITCH", "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "IH2",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "ULPD",             "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "CONFIG",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "JTAG",             "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "RTC",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "IH1",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "DPLL1",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER1",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER2",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER3",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "WDT",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TC",               "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "GPIO",             "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "MPUIO",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "LCDC",             "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "DMA",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "MCBSP2",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART1",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART2",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART3",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "MCBSP1",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "MCBSP3",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "MCBSP1",           "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUPER_CK",        0,  "MCBSP2",           "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "MCBSP3",           "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLK32K",           0,  "TIMER32K",         "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLK32K",           0,  "MPUIO",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLK32K",           0,  "RTC",              "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CONFIG",           "UART1_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "UART_MCKO",        0,  "CONFIG",           "UART2_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CONFIG",           "UART3_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "UART_DPLL_CLK",    0,  "CONFIG",           "UART_48M",         0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART1_CK",         0,  "UART1",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART2_CK",         0,  "UART2",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART3_CK",         0,  "UART3",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "MMC_DPLL_CLK",     0,  "MMC",              "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "MMC",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "PERCLK",           0,  "MMC",              "PERCLK",           0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "MPUXOR_CK",        0,  "I2C",              "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "I2C",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "USB_FUNC",         "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "USB_DPLL_CLK",     0,  "USB_FUNC",         "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "MICROWIRE",        "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "CAMERA",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CAMERA",           "MCLK",             0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CAM_MCKO",         0,  "CAMERA",           "DPLL_CLK",         0 },
    { OMAP310_CHIP_LINK,    "CLKM",             "cpu",              0,  "CPU",              "",                 0 },
    { OMAP310_CHIP_LINK,    "LCDC",             "dma",              0,  "DMA",              "",                 0 },
};

const Omap310Chip omap310_chip = {
    .sram_base = 0x20000000,
    .sram_size = 0x30000,
    .modules = omap310_modules,
    .modules_count = ARRAY_SIZE(omap310_modules),
    .dedicated_pins = omap310_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(omap310_dedicated_pins),
    .pads = omap310_pads,
    .pads_count = ARRAY_SIZE(omap310_pads),
    .mmio = omap310_mmio,
    .mmio_count = ARRAY_SIZE(omap310_mmio),
    .wires = omap310_wires,
    .wires_count = ARRAY_SIZE(omap310_wires),
};
