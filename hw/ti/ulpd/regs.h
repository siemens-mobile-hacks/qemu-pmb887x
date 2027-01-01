#pragma once

#include "qemu/debug-regs.h"

// ULPD
// Ultra low-power device (SPRU678A section 4.1, Table 26)
#define ULPD_IO_SIZE                                        0x00000800
/* Lower 32-kHz tick count during gauging */
#define ULPD_COUNTER_32_LSB                                 0x00

/* Upper 32-kHz tick count during gauging */
#define ULPD_COUNTER_32_MSB                                 0x04

/* Lower high-frequency tick count during gauging */
#define ULPD_COUNTER_HIGH_FREQ_LSB                          0x08

/* Upper high-frequency tick count during gauging */
#define ULPD_COUNTER_HIGH_FREQ_MSB                          0x0C

/* Gauging control */
#define ULPD_GAUGING_CTRL_REG                               0x10
#define ULPD_GAUGING_CTRL_REG_GAUGING_EN                    (1 << 0)     // Enable gauging
#define ULPD_GAUGING_CTRL_REG_GAUGING_EN_SHIFT              0
#define ULPD_GAUGING_CTRL_REG_SELECT_HI_FREQ_CLOCK          (1 << 1)     // High-frequency clock; only 0 (12 MHz) is allowed
#define ULPD_GAUGING_CTRL_REG_SELECT_HI_FREQ_CLOCK_SHIFT    1

/* Interrupt status */
#define ULPD_IT_STATUS_REG                                  0x14
#define ULPD_IT_STATUS_REG_IT_GAUGING                       (1 << 0)     // End of gauging
#define ULPD_IT_STATUS_REG_IT_GAUGING_SHIFT                 0
#define ULPD_IT_STATUS_REG_OVERFLOW_HI_FREQ                 (1 << 1)     // High-frequency counter overflowed during gauging
#define ULPD_IT_STATUS_REG_OVERFLOW_HI_FREQ_SHIFT           1
#define ULPD_IT_STATUS_REG_OVERFLOW_32                      (1 << 2)     // 32-kHz counter overflowed during gauging
#define ULPD_IT_STATUS_REG_OVERFLOW_32_SHIFT                2
#define ULPD_IT_STATUS_REG_IT_WAKEUP_USB                    (1 << 3)     // USB function wake-up interrupt, shared with the gauging interrupt
#define ULPD_IT_STATUS_REG_IT_WAKEUP_USB_SHIFT              3

/* Number of 32-kHz clocks to wake up */
#define ULPD_SETUP_ANALOG_CELL3_ULPD1_REG                   0x24

/* Clock output and inactive values */
#define ULPD_CLOCK_CTRL_REG                                 0x30
#define ULPD_CLOCK_CTRL_REG_MODEM_32K_EN                    (1 << 0)     // Enable the 32-kHz frequency on the UART clock
#define ULPD_CLOCK_CTRL_REG_MODEM_32K_EN_SHIFT              0
#define ULPD_CLOCK_CTRL_REG_COM_MCLK_INV                    (1 << 1)     // MCLK is high when inactive
#define ULPD_CLOCK_CTRL_REG_COM_MCLK_INV_SHIFT              1
#define ULPD_CLOCK_CTRL_REG_SDW_MCLK_INV                    (1 << 2)     // BCLK is high when inactive
#define ULPD_CLOCK_CTRL_REG_SDW_MCLK_INV_SHIFT              2
#define ULPD_CLOCK_CTRL_REG_USB_MCLK_EN                     (1 << 4)     // Enable USB.CLKO
#define ULPD_CLOCK_CTRL_REG_USB_MCLK_EN_SHIFT               4
#define ULPD_CLOCK_CTRL_REG_DIS_USB_PVCI_CLK                (1 << 5)     // Disable the USB function clock for the FAC counter
#define ULPD_CLOCK_CTRL_REG_DIS_USB_PVCI_CLK_SHIFT          5

/* Software clock requests */
#define ULPD_SOFT_REQ_REG                                   0x34
#define ULPD_SOFT_REQ_REG_SOFT_DPLL_REQ                     (1 << 0)     // Software request for the 48-MHz DPLL; not possible with DPLL_CTRL_REG.PLL_ENABLE=0
#define ULPD_SOFT_REQ_REG_SOFT_DPLL_REQ_SHIFT               0
#define ULPD_SOFT_REQ_REG_SOFT_COM_REQ                      (1 << 1)     // Software request for clocking on MCLK
#define ULPD_SOFT_REQ_REG_SOFT_COM_REQ_SHIFT                1
#define ULPD_SOFT_REQ_REG_SOFT_SDW_REQ                      (1 << 2)     // Software request for clocking on BCLK
#define ULPD_SOFT_REQ_REG_SOFT_SDW_REQ_SHIFT                2
#define ULPD_SOFT_REQ_REG_SOFT_USB_REQ                      (1 << 3)     // Software request for clocking on USB.CLK0
#define ULPD_SOFT_REQ_REG_SOFT_USB_REQ_SHIFT                3
#define ULPD_SOFT_REQ_REG_USB_REQ_EN                        (1 << 4)     // Enable the USB function hardware DPLL request
#define ULPD_SOFT_REQ_REG_USB_REQ_EN_SHIFT                  4

/* 32-kHz clocks from active BFAIL/EXT_FIQ to RST_HOST_OUT */
#define ULPD_COUNTER_32_FIQ_REG                             0x38
#define ULPD_COUNTER_32_FIQ_REG_COUNTER_32_FIQ              (0xFF << 0)  // Delay in 32-kHz clocks
#define ULPD_COUNTER_32_FIQ_REG_COUNTER_32_FIQ_SHIFT        0

/* 48-MHz DPLL control */
#define ULPD_DPLL_CTRL_REG                                  0x3C
#define ULPD_DPLL_CTRL_REG_LOCK                             (1 << 0)     // DPLL is in lock mode
#define ULPD_DPLL_CTRL_REG_LOCK_SHIFT                       0
#define ULPD_DPLL_CTRL_REG_BREAKLN                          (1 << 1)     // 0: the DPLL has lost the lock
#define ULPD_DPLL_CTRL_REG_BREAKLN_SHIFT                    1
#define ULPD_DPLL_CTRL_REG_BYPASS_DIV                       (0x3 << 2)   // Reserved; write the reset value
#define ULPD_DPLL_CTRL_REG_BYPASS_DIV_SHIFT                 2
#define ULPD_DPLL_CTRL_REG_PLL_ENABLE                       (1 << 4)     // Request lock mode; 0 switches to bypass mode
#define ULPD_DPLL_CTRL_REG_PLL_ENABLE_SHIFT                 4
#define ULPD_DPLL_CTRL_REG_PLL_DIV                          (0x3 << 5)   // Reserved; write the reset value
#define ULPD_DPLL_CTRL_REG_PLL_DIV_SHIFT                    5
#define ULPD_DPLL_CTRL_REG_PLL_MULT                         (0x1F << 7)  // Reserved; write the reset value
#define ULPD_DPLL_CTRL_REG_PLL_MULT_SHIFT                   7
#define ULPD_DPLL_CTRL_REG_IOB                              (1 << 13)    // Initialize on break: return to bypass mode and relock when the lock is lost
#define ULPD_DPLL_CTRL_REG_IOB_SHIFT                        13

/* Hardware request status */
#define ULPD_STATUS_REQ_REG                                 0x40
#define ULPD_STATUS_REQ_REG_CHIP_IDLE                       (1 << 0)     // Internal CHIP_IDLE
#define ULPD_STATUS_REQ_REG_CHIP_IDLE_SHIFT                 0
#define ULPD_STATUS_REQ_REG_WAKEUP_nREQ                     (1 << 1)     // Internal WAKEUP_nREQ, active low
#define ULPD_STATUS_REQ_REG_WAKEUP_nREQ_SHIFT               1
#define ULPD_STATUS_REQ_REG_PERIPH_nREQ                     (1 << 2)     // Internal peripheral clock request, active low
#define ULPD_STATUS_REQ_REG_PERIPH_nREQ_SHIFT               2
#define ULPD_STATUS_REQ_REG_COM_MCLK_REQ                    (1 << 3)     // Clock request from MCLKREQ
#define ULPD_STATUS_REQ_REG_COM_MCLK_REQ_SHIFT              3
#define ULPD_STATUS_REQ_REG_SDW_MCLK_REQ                    (1 << 4)     // Clock request from BCLKREQ
#define ULPD_STATUS_REQ_REG_SDW_MCLK_REQ_SHIFT              4
#define ULPD_STATUS_REQ_REG_USB_MCLK_REQ                    (1 << 5)     // Clock request from the USB host
#define ULPD_STATUS_REQ_REG_USB_MCLK_REQ_SHIFT              5
#define ULPD_STATUS_REQ_REG_USB_DPLL_MCLK_REQ               (1 << 6)     // 48-MHz DPLL wake-up request from the USB interface
#define ULPD_STATUS_REQ_REG_USB_DPLL_MCLK_REQ_SHIFT         6
#define ULPD_STATUS_REQ_REG_CAM_DPLL_MCLK_REQ               (1 << 7)     // 48-MHz DPLL wake-up request from the camera interface
#define ULPD_STATUS_REQ_REG_CAM_DPLL_MCLK_REQ_SHIFT         7
#define ULPD_STATUS_REQ_REG_USB_HOST_DPLL_REQ               (1 << 8)     // DPLL wake-up request from the USB host
#define ULPD_STATUS_REQ_REG_USB_HOST_DPLL_REQ_SHIFT         8
#define ULPD_STATUS_REQ_REG_UART1_DPLL_REQ                  (1 << 9)     // DPLL wake-up request from UART1
#define ULPD_STATUS_REQ_REG_UART1_DPLL_REQ_SHIFT            9
#define ULPD_STATUS_REQ_REG_UART2_DPLL_REQ                  (1 << 10)    // DPLL wake-up request from UART2
#define ULPD_STATUS_REQ_REG_UART2_DPLL_REQ_SHIFT            10
#define ULPD_STATUS_REQ_REG_UART3_DPLL_REQ                  (1 << 11)    // DPLL wake-up request from UART3
#define ULPD_STATUS_REQ_REG_UART3_DPLL_REQ_SHIFT            11
#define ULPD_STATUS_REQ_REG_MMC_DPLL_REQ                    (1 << 12)    // DPLL wake-up request from the MMC
#define ULPD_STATUS_REQ_REG_MMC_DPLL_REQ_SHIFT              12
#define ULPD_STATUS_REQ_REG_MODEM_NSHUTDOWN                 (1 << 13)    // State of the RST_HOST_OUT pin
#define ULPD_STATUS_REQ_REG_MODEM_NSHUTDOWN_SHIFT           13

/* APLL lock time in CLK (12/13 MHz) periods */
#define ULPD_LOCK_TIME_REGISTER                             0x48

/* APLL control and APLL/DPLL selection */
#define ULPD_APLL_CTRL_REG                                  0x4C
#define ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH                (1 << 0)     // 48-MHz source
#define ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_SHIFT          0
#define ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_DPLL           0x0
#define ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH_APLL           0x1
#define ULPD_APLL_CTRL_REG_SEL                              (1 << 3)     // Reference divider for 48-MHz APLL generation
#define ULPD_APLL_CTRL_REG_SEL_SHIFT                        3
#define ULPD_APLL_CTRL_REG_SEL_DIV13                        0x0
#define ULPD_APLL_CTRL_REG_SEL_DIV12                        0x8

/* Power control */
#define ULPD_POWER_CTRL_REG                                 0x50
#define ULPD_POWER_CTRL_REG_LOW_PWR_EN                      (1 << 0)     // Enable the LOW_PWR output pin
#define ULPD_POWER_CTRL_REG_LOW_PWR_EN_SHIFT                0
#define ULPD_POWER_CTRL_REG_LOW_PWR_REQ                     (1 << 1)     // Low-power software request; drives LOW_PWR high with LOW_PWR_EN
#define ULPD_POWER_CTRL_REG_LOW_PWR_REQ_SHIFT               1
#define ULPD_POWER_CTRL_REG_SW_RST                          (1 << 2)     // RST_HOST_OUT follows SW_NSHUTDOWN instead of BFAIL/EXT_FIQ and the 32k counter
#define ULPD_POWER_CTRL_REG_SW_RST_SHIFT                    2
#define ULPD_POWER_CTRL_REG_SW_NSHUTDOWN                    (1 << 3)     // RST_HOST_OUT level when SW_RST=1; 0 is active low
#define ULPD_POWER_CTRL_REG_SW_NSHUTDOWN_SHIFT              3

extern const DebugRegs ti_ulpd_debug_regs;
