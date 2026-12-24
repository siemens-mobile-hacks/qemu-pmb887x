#include "qemu/osdep.h"
#include "chip.h"

static const int omap310_ih2_irqs[] = { 0 };

static const int omap310_ulpd_irqs[] = { 56 };

static const int omap310_uart1_irqs[] = { 46 };

static const int omap310_uart2_irqs[] = { 47 };

static const int omap310_timer32k_irqs[] = { 54 };

static const int omap310_uart3_irqs[] = { 15 };

static const int omap310_timer1_irqs[] = { 26 };

static const int omap310_timer2_irqs[] = { 30 };

static const int omap310_timer3_irqs[] = { 16 };

static const int omap310_wdt_irqs[] = { 27 };

static const Omap310ChipModule omap310_modules[] = {
    { "UART_TIPB_SWITCH",   "ti-uart-tipb-switch",  0xFFFBC800, "",             NULL,                   0 },
    { "IH2",                "ti-ih",                0xFFFE0000, "",             omap310_ih2_irqs,       ARRAY_SIZE(omap310_ih2_irqs) },
    { "ULPD",               "ti-ulpd",              0xFFFE0800, "",             omap310_ulpd_irqs,      ARRAY_SIZE(omap310_ulpd_irqs) },
    { "CONFIG",             "ti-config",            0xFFFE1000, "",             NULL,                   0 },
    { "IH1",                "ti-ih",                0xFFFECB00, "",             NULL,                   0 },
    { "DPLL1",              "ti-dpll",              0xFFFECF00, "",             NULL,                   0 },
    { "DSP_CLKM",           "ti-dsp-clkm",          0xE1008000, "",             NULL,                   0 },
    { "CLKM",               "ti-clkm",              0xFFFECE00, "",             NULL,                   0 },
    { "UART1",              "ti-uart",              0xFFFB0000, "",             omap310_uart1_irqs,     ARRAY_SIZE(omap310_uart1_irqs) },
    { "UART2",              "ti-uart",              0xFFFB0800, "",             omap310_uart2_irqs,     ARRAY_SIZE(omap310_uart2_irqs) },
    { "TIMER32K",           "ti-timer32k",          0xFFFB9000, "",             omap310_timer32k_irqs,  ARRAY_SIZE(omap310_timer32k_irqs) },
    { "UART3",              "ti-uart",              0xFFFB9800, "",             omap310_uart3_irqs,     ARRAY_SIZE(omap310_uart3_irqs) },
    { "TIMER1",             "ti-timer",             0xFFFEC500, "MPUTIM_CK",    omap310_timer1_irqs,    ARRAY_SIZE(omap310_timer1_irqs) },
    { "TIMER2",             "ti-timer",             0xFFFEC600, "MPUTIM_CK",    omap310_timer2_irqs,    ARRAY_SIZE(omap310_timer2_irqs) },
    { "TIMER3",             "ti-timer",             0xFFFEC700, "MPUTIM_CK",    omap310_timer3_irqs,    ARRAY_SIZE(omap310_timer3_irqs) },
    { "WDT",                "ti-wdt",               0xFFFEC800, "MPUWD_CK",     omap310_wdt_irqs,       ARRAY_SIZE(omap310_wdt_irqs) },
    { "TC",                 "ti-tc",                0xFFFECC00, "TC_CK",        NULL,                   0 },
};

static const Omap310ChipDedicatedPin omap310_dedicated_pins[] = {
    { "FLASH_A1",   "TC",   "FLASH_A1",     OMAP310_PULL_NONE },
    { "FLASH_A10",  "TC",   "FLASH_A10",    OMAP310_PULL_NONE },
    { "FLASH_A11",  "TC",   "FLASH_A11",    OMAP310_PULL_NONE },
    { "FLASH_A12",  "TC",   "FLASH_A12",    OMAP310_PULL_NONE },
    { "FLASH_A13",  "TC",   "FLASH_A13",    OMAP310_PULL_NONE },
    { "FLASH_A14",  "TC",   "FLASH_A14",    OMAP310_PULL_NONE },
    { "FLASH_A15",  "TC",   "FLASH_A15",    OMAP310_PULL_NONE },
    { "FLASH_A16",  "TC",   "FLASH_A16",    OMAP310_PULL_NONE },
    { "FLASH_A17",  "TC",   "FLASH_A17",    OMAP310_PULL_NONE },
    { "FLASH_A18",  "TC",   "FLASH_A18",    OMAP310_PULL_NONE },
    { "FLASH_A19",  "TC",   "FLASH_A19",    OMAP310_PULL_NONE },
    { "FLASH_A2",   "TC",   "FLASH_A2",     OMAP310_PULL_NONE },
    { "FLASH_A20",  "TC",   "FLASH_A20",    OMAP310_PULL_NONE },
    { "FLASH_A21",  "TC",   "FLASH_A21",    OMAP310_PULL_NONE },
    { "FLASH_A22",  "TC",   "FLASH_A22",    OMAP310_PULL_NONE },
    { "FLASH_A23",  "TC",   "FLASH_A23",    OMAP310_PULL_NONE },
    { "FLASH_A24",  "TC",   "FLASH_A24",    OMAP310_PULL_NONE },
    { "FLASH_A3",   "TC",   "FLASH_A3",     OMAP310_PULL_NONE },
    { "FLASH_A4",   "TC",   "FLASH_A4",     OMAP310_PULL_NONE },
    { "FLASH_A5",   "TC",   "FLASH_A5",     OMAP310_PULL_NONE },
    { "FLASH_A6",   "TC",   "FLASH_A6",     OMAP310_PULL_NONE },
    { "FLASH_A7",   "TC",   "FLASH_A7",     OMAP310_PULL_NONE },
    { "FLASH_A8",   "TC",   "FLASH_A8",     OMAP310_PULL_NONE },
    { "FLASH_A9",   "TC",   "FLASH_A9",     OMAP310_PULL_NONE },
    { "FLASH_CS0",  "TC",   "FLASH_CS0",    OMAP310_PULL_NONE },
    { "FLASH_CS1",  "TC",   "FLASH_CS1",    OMAP310_PULL_NONE },
    { "FLASH_CS2",  "TC",   "FLASH_CS2",    OMAP310_PULL_NONE },
    { "FLASH_CS3",  "TC",   "FLASH_CS3",    OMAP310_PULL_NONE },
    { "FLASH_D0",   "TC",   "FLASH_D0",     OMAP310_PULL_NONE },
    { "FLASH_D1",   "TC",   "FLASH_D1",     OMAP310_PULL_NONE },
    { "FLASH_D10",  "TC",   "FLASH_D10",    OMAP310_PULL_NONE },
    { "FLASH_D11",  "TC",   "FLASH_D11",    OMAP310_PULL_NONE },
    { "FLASH_D12",  "TC",   "FLASH_D12",    OMAP310_PULL_NONE },
    { "FLASH_D13",  "TC",   "FLASH_D13",    OMAP310_PULL_NONE },
    { "FLASH_D14",  "TC",   "FLASH_D14",    OMAP310_PULL_NONE },
    { "FLASH_D15",  "TC",   "FLASH_D15",    OMAP310_PULL_NONE },
    { "FLASH_D2",   "TC",   "FLASH_D2",     OMAP310_PULL_NONE },
    { "FLASH_D3",   "TC",   "FLASH_D3",     OMAP310_PULL_NONE },
    { "FLASH_D4",   "TC",   "FLASH_D4",     OMAP310_PULL_NONE },
    { "FLASH_D5",   "TC",   "FLASH_D5",     OMAP310_PULL_NONE },
    { "FLASH_D6",   "TC",   "FLASH_D6",     OMAP310_PULL_NONE },
    { "FLASH_D7",   "TC",   "FLASH_D7",     OMAP310_PULL_NONE },
    { "FLASH_D8",   "TC",   "FLASH_D8",     OMAP310_PULL_NONE },
    { "FLASH_D9",   "TC",   "FLASH_D9",     OMAP310_PULL_NONE },
    { "FLASH_OE",   "TC",   "FLASH_OE",     OMAP310_PULL_NONE },
    { "FLASH_WE",   "TC",   "FLASH_WE",     OMAP310_PULL_NONE },
    { "MPU_BOOT",   "TC",   "MPU_BOOT",     OMAP310_PULL_PULLDOWN },
    { "SDRAM_D0",   "TC",   "SDRAM_D0",     OMAP310_PULL_NONE },
    { "SDRAM_D1",   "TC",   "SDRAM_D1",     OMAP310_PULL_NONE },
    { "SDRAM_D10",  "TC",   "SDRAM_D10",    OMAP310_PULL_NONE },
    { "SDRAM_D11",  "TC",   "SDRAM_D11",    OMAP310_PULL_NONE },
    { "SDRAM_D12",  "TC",   "SDRAM_D12",    OMAP310_PULL_NONE },
    { "SDRAM_D13",  "TC",   "SDRAM_D13",    OMAP310_PULL_NONE },
    { "SDRAM_D14",  "TC",   "SDRAM_D14",    OMAP310_PULL_NONE },
    { "SDRAM_D15",  "TC",   "SDRAM_D15",    OMAP310_PULL_NONE },
    { "SDRAM_D2",   "TC",   "SDRAM_D2",     OMAP310_PULL_NONE },
    { "SDRAM_D3",   "TC",   "SDRAM_D3",     OMAP310_PULL_NONE },
    { "SDRAM_D4",   "TC",   "SDRAM_D4",     OMAP310_PULL_NONE },
    { "SDRAM_D5",   "TC",   "SDRAM_D5",     OMAP310_PULL_NONE },
    { "SDRAM_D6",   "TC",   "SDRAM_D6",     OMAP310_PULL_NONE },
    { "SDRAM_D7",   "TC",   "SDRAM_D7",     OMAP310_PULL_NONE },
    { "SDRAM_D8",   "TC",   "SDRAM_D8",     OMAP310_PULL_NONE },
    { "SDRAM_D9",   "TC",   "SDRAM_D9",     OMAP310_PULL_NONE },
    { "SDRAM_WE",   "TC",   "SDRAM_WE",     OMAP310_PULL_NONE },
};

static const Omap310ChipMmio omap310_mmio[] = {
    { "UART1",              1,  0xE1010000 },
    { "UART2",              1,  0xE1010800 },
    { "UART3",              1,  0xE1019800 },
    { "UART_TIPB_SWITCH",   1,  0xE101C800 },
};

static const Omap310ChipWire omap310_wires[] = {
    { OMAP310_CHIP_CONNECT, "CPU",              "standby-wfi",      0,  "CLKM",             "STANDBYWFI",       0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         0,  "UART1",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         1,  "UART2",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "MPU_LOCK",         2,  "UART3",            "MPU_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         0,  "UART1",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         1,  "UART2",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "UART_TIPB_SWITCH", "DSP_LOCK",         2,  "UART3",            "DSP_LOCK",         0 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    0,  "ULPD",             "UART_DPLL_REQ",    0 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    1,  "ULPD",             "UART_DPLL_REQ",    1 },
    { OMAP310_CHIP_CONNECT, "CONFIG",           "UART_DPLL_REQ",    2,  "ULPD",             "UART_DPLL_REQ",    2 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "DPLL_IDLE",        0,  "DPLL1",            "IDLE",             0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "CHIP_IDLE",        0,  "ULPD",             "CHIP_IDLE",        0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "WAKEUP_nREQ",      0,  "ULPD",             "WAKEUP_nREQ",      0 },
    { OMAP310_CHIP_CONNECT, "ULPD",             "CHIP_nWAKEUP",     0,  "CLKM",             "CHIP_nWAKEUP",     0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART1",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART2",            "NRESET",           0 },
    { OMAP310_CHIP_CONNECT, "CLKM",             "MPUPER_nRST",      0,  "UART3",            "NRESET",           0 },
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
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "IH1",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "DPLL1",            "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER1",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER2",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TIMER3",           "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "WDT",              "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "CLKM",             "TIPB_CK",          0,  "TC",               "TIPB_CK",          0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART1",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART2",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "DSP_CLKM",         "DSPXOR_CK",        0,  "UART3",            "CLKIN_DSP",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLK32K",           0,  "TIMER32K",         "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CONFIG",           "UART1_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "UART_MCKO",        0,  "CONFIG",           "UART2_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "CLKIN",            0,  "CONFIG",           "UART3_12M",        0 },
    { OMAP310_CHIP_CLOCK,   "ULPD",             "UART_DPLL_CLK",    0,  "CONFIG",           "UART_48M",         0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART1_CK",         0,  "UART1",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART2_CK",         0,  "UART2",            "clk",              0 },
    { OMAP310_CHIP_CLOCK,   "CONFIG",           "UART3_CK",         0,  "UART3",            "clk",              0 },
    { OMAP310_CHIP_LINK,    "CLKM",             "cpu",              0,  "CPU",              "",                 0 },
};

const Omap310Chip omap310_chip = {
    .sram_base = 0x20000000,
    .sram_size = 0x30000,
    .modules = omap310_modules,
    .modules_count = ARRAY_SIZE(omap310_modules),
    .dedicated_pins = omap310_dedicated_pins,
    .dedicated_pins_count = ARRAY_SIZE(omap310_dedicated_pins),
    .mmio = omap310_mmio,
    .mmio_count = ARRAY_SIZE(omap310_mmio),
    .wires = omap310_wires,
    .wires_count = ARRAY_SIZE(omap310_wires),
};
