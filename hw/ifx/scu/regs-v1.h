#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// SCUv1 [MOD_NUM=F040, MOD_REV=00, MOD_32BIT=C0]
// System Control Unit (see SCU in TC1766 datasheet)
#define SCUv1_IO_SIZE                       0x00100000
/* Clock Control Register */
#define SCUv1_CLC                           0x00

/* Module Identifier Register */
#define SCUv1_ID                            0x08

/* Reset Status Register */
#define SCUv1_RST_SR                        0x10
#define SCUv1_RST_SR_RSSTM                  (1 << 0)             // System Timer Reset Status
#define SCUv1_RST_SR_RSSTM_SHIFT            0
#define SCUv1_RST_SR_RSEXT                  (1 << 1)             // HDRST Line State during Last Reset
#define SCUv1_RST_SR_RSEXT_SHIFT            1
#define SCUv1_RST_SR_HWCFG                  (0x7 << 16)          // Boot Configuration Selection Status
#define SCUv1_RST_SR_HWCFG_SHIFT            16
#define SCUv1_RST_SR_HWBRKIN                (1 << 21)            // Latched State of BRKIN Input
#define SCUv1_RST_SR_HWBRKIN_SHIFT          21
#define SCUv1_RST_SR_TMPLS                  (1 << 22)            // Latched State of TESTMODE Input
#define SCUv1_RST_SR_TMPLS_SHIFT            22
#define SCUv1_RST_SR_PWORST                 (1 << 27)            // The last reset was a power-on reset
#define SCUv1_RST_SR_PWORST_SHIFT           27
#define SCUv1_RST_SR_HDRST                  (1 << 28)            // The last reset was a hardware reset.
#define SCUv1_RST_SR_HDRST_SHIFT            28
#define SCUv1_RST_SR_SFTRST                 (1 << 29)            // The last reset was a software reset.
#define SCUv1_RST_SR_SFTRST_SHIFT           29
#define SCUv1_RST_SR_WDTRST                 (1 << 30)            // The last reset was a watchdog reset.
#define SCUv1_RST_SR_WDTRST_SHIFT           30
#define SCUv1_RST_SR_PWDRST                 (1U << 31)           // The last reset was a wake-up from power-down
#define SCUv1_RST_SR_PWDRST_SHIFT           31

/* Reset Control Register */
#define SCUv1_RST_CON                       0x14
#define SCUv1_RST_CON_SWCFG                 (0x7 << 16)          // Software Boot Configuration
#define SCUv1_RST_CON_SWCFG_SHIFT           16
#define SCUv1_RST_CON_SWBRKIN               (1 << 21)            // Software Break Signal Boot Value
#define SCUv1_RST_CON_SWBRKIN_SHIFT         21
#define SCUv1_RST_CON_SWBOOT                (1 << 24)            // Software Boot Configuration Selection
#define SCUv1_RST_CON_SWBOOT_SHIFT          24

/* Peripheral Reset Request Register */
#define SCUv1_RST_REQ                       0x18
#define SCUv1_RST_REQ_DSP                   (1 << 0)             // DSP software reset request
#define SCUv1_RST_REQ_DSP_SHIFT             0
#define SCUv1_RST_REQ_RTC                   (1 << 1)             // RTC software reset request
#define SCUv1_RST_REQ_RTC_SHIFT             1
#define SCUv1_RST_REQ_USART0                (1 << 2)             // USART0 software reset request
#define SCUv1_RST_REQ_USART0_SHIFT          2
#define SCUv1_RST_REQ_SSC0                  (1 << 3)             // SSC0 software reset request
#define SCUv1_RST_REQ_SSC0_SHIFT            3
#define SCUv1_RST_REQ_SIM                   (1 << 4)             // SIM software reset request
#define SCUv1_RST_REQ_SIM_SHIFT             4
#define SCUv1_RST_REQ_USART1                (1 << 5)             // USART1 software reset request
#define SCUv1_RST_REQ_USART1_SHIFT          5
#define SCUv1_RST_REQ_SSC1                  (1 << 6)             // SSC1 software reset request
#define SCUv1_RST_REQ_SSC1_SHIFT            6
#define SCUv1_RST_REQ_MMCI                  (1 << 7)             // MMCI software reset request
#define SCUv1_RST_REQ_MMCI_SHIFT            7
#define SCUv1_RST_REQ_DISP                  (1 << 8)             // Display software reset request
#define SCUv1_RST_REQ_DISP_SHIFT            8
#define SCUv1_RST_REQ_USB                   (1 << 9)             // USB software reset request
#define SCUv1_RST_REQ_USB_SHIFT             9
#define SCUv1_RST_REQ_DMA1                  (1 << 11)            // DMA1 software reset request
#define SCUv1_RST_REQ_DMA1_SHIFT            11
#define SCUv1_RST_REQ_DMA2                  (1 << 12)            // DMA2 software reset request
#define SCUv1_RST_REQ_DMA2_SHIFT            12
#define SCUv1_RST_REQ_DMA3                  (1 << 13)            // DMA3 software reset request
#define SCUv1_RST_REQ_DMA3_SHIFT            13
#define SCUv1_RST_REQ_FIRDA                 (1 << 14)            // FIRDA software reset request
#define SCUv1_RST_REQ_FIRDA_SHIFT           14
#define SCUv1_RST_REQ_I2C                   (1 << 15)            // I2C software reset request
#define SCUv1_RST_REQ_I2C_SHIFT             15

/* Sleep Request Register */
#define SCUv1_SLEEP_REQ                     0x20
#define SCUv1_SLEEP_REQ_REQ                 (1 << 0)             // Sleep request asserted before WFI
#define SCUv1_SLEEP_REQ_REQ_SHIFT           0

#define SCUv1_WDTCON0                       0x24
#define SCUv1_WDTCON0_ENDINIT               (1 << 0)             // End-of-Initialization Control Bit.
#define SCUv1_WDTCON0_ENDINIT_SHIFT         0
#define SCUv1_WDTCON0_WDTLCK                (1 << 1)             // Lock bit to Control Access to WDT_CON0.
#define SCUv1_WDTCON0_WDTLCK_SHIFT          1
#define SCUv1_WDTCON0_WDTHPW0               (0x3 << 2)           // Hardware Password 0.
#define SCUv1_WDTCON0_WDTHPW0_SHIFT         2
#define SCUv1_WDTCON0_WDTHPW1               (0xF << 4)           // Hardware Password 1.
#define SCUv1_WDTCON0_WDTHPW1_SHIFT         4
#define SCUv1_WDTCON0_WDTPW                 (0xFF << 8)          // User-Definable Password Field for Access to WDT_CON0.
#define SCUv1_WDTCON0_WDTPW_SHIFT           8
#define SCUv1_WDTCON0_WDTREL                (0xFFFFU << 16)      // Reload Value for the Watchdog Timer.
#define SCUv1_WDTCON0_WDTREL_SHIFT          16

#define SCUv1_WDTCON1                       0x28
#define SCUv1_WDTCON1_WDTIR                 (1 << 2)             // Watchdog Timer Input Frequency Request Control Bit.
#define SCUv1_WDTCON1_WDTIR_SHIFT           2
#define SCUv1_WDTCON1_WDTDR                 (1 << 3)             // Watchdog Timer Disable Request Control Bit.
#define SCUv1_WDTCON1_WDTDR_SHIFT           3

#define SCUv1_WDT_SR                        0x2C
#define SCUv1_WDT_SR_WDTAE                  (1 << 0)             // Watchdog Access Error Status Flag
#define SCUv1_WDT_SR_WDTAE_SHIFT            0
#define SCUv1_WDT_SR_WDTOE                  (1 << 1)             // Watchdog Overflow Error Status Flag
#define SCUv1_WDT_SR_WDTOE_SHIFT            1
#define SCUv1_WDT_SR_WDTIS                  (1 << 2)             // Watchdog Input Clock Status Flag
#define SCUv1_WDT_SR_WDTIS_SHIFT            2
#define SCUv1_WDT_SR_WDTDS                  (1 << 3)             // Watchdog Enable/Disable Status Flag
#define SCUv1_WDT_SR_WDTDS_SHIFT            3
#define SCUv1_WDT_SR_WDTTO                  (1 << 4)             // Watchdog Time-out Mode Flag
#define SCUv1_WDT_SR_WDTTO_SHIFT            4
#define SCUv1_WDT_SR_WDTPR                  (1 << 5)             // Watchdog Prewarning Mode Flag
#define SCUv1_WDT_SR_WDTPR_SHIFT            5
#define SCUv1_WDT_SR_WDTTIM                 (0xFFFFU << 16)      // Watchdog Timer Value
#define SCUv1_WDT_SR_WDTTIM_SHIFT           16

/* MCU-to-DSP Interrupt Request Register */
#define SCUv1_DSP_INT                       0x30
#define SCUv1_DSP_INT_REQ                   (0x7 << 0)           // MCU interrupt request lines to the DSP
#define SCUv1_DSP_INT_REQ_SHIFT             0

/* External Interrupt Filter Select Register */
#define SCUv1_EXTI_FILTER                   0x38
#define SCUv1_EXTI_FILTER_EXT0              (0x3 << 0)
#define SCUv1_EXTI_FILTER_EXT0_SHIFT        0
#define SCUv1_EXTI_FILTER_EXT0_OFF          0x0
#define SCUv1_EXTI_FILTER_EXT0_CLOCK_1      0x1
#define SCUv1_EXTI_FILTER_EXT0_CLOCK_2      0x2
#define SCUv1_EXTI_FILTER_EXT0_CLOCK_3      0x3
#define SCUv1_EXTI_FILTER_EXT1              (0x3 << 2)
#define SCUv1_EXTI_FILTER_EXT1_SHIFT        2
#define SCUv1_EXTI_FILTER_EXT1_OFF          0x0
#define SCUv1_EXTI_FILTER_EXT1_CLOCK_1      0x4
#define SCUv1_EXTI_FILTER_EXT1_CLOCK_2      0x8
#define SCUv1_EXTI_FILTER_EXT1_CLOCK_3      0xC
#define SCUv1_EXTI_FILTER_EXT2              (0x3 << 4)
#define SCUv1_EXTI_FILTER_EXT2_SHIFT        4
#define SCUv1_EXTI_FILTER_EXT2_OFF          0x0
#define SCUv1_EXTI_FILTER_EXT2_CLOCK_1      0x10
#define SCUv1_EXTI_FILTER_EXT2_CLOCK_2      0x20
#define SCUv1_EXTI_FILTER_EXT2_CLOCK_3      0x30
#define SCUv1_EXTI_FILTER_EXT3              (0x3 << 6)
#define SCUv1_EXTI_FILTER_EXT3_SHIFT        6
#define SCUv1_EXTI_FILTER_EXT3_OFF          0x0
#define SCUv1_EXTI_FILTER_EXT3_CLOCK_1      0x40
#define SCUv1_EXTI_FILTER_EXT3_CLOCK_2      0x80
#define SCUv1_EXTI_FILTER_EXT3_CLOCK_3      0xC0
#define SCUv1_EXTI_FILTER_EXT4              (0x3 << 8)
#define SCUv1_EXTI_FILTER_EXT4_SHIFT        8
#define SCUv1_EXTI_FILTER_EXT4_OFF          0x0
#define SCUv1_EXTI_FILTER_EXT4_CLOCK_1      0x100
#define SCUv1_EXTI_FILTER_EXT4_CLOCK_2      0x200
#define SCUv1_EXTI_FILTER_EXT4_CLOCK_3      0x300
#define SCUv1_EXTI_FILTER_PM_INT            (0x3 << 10)
#define SCUv1_EXTI_FILTER_PM_INT_SHIFT      10
#define SCUv1_EXTI_FILTER_PM_INT_OFF        0x0
#define SCUv1_EXTI_FILTER_PM_INT_CLOCK_1    0x400
#define SCUv1_EXTI_FILTER_PM_INT_CLOCK_2    0x800
#define SCUv1_EXTI_FILTER_PM_INT_CLOCK_3    0xC00

/* External Interrupt Edge Select Register */
#define SCUv1_EXTI_EDGE                     0x3C
#define SCUv1_EXTI_EDGE_EXT0                (0x3 << 0)
#define SCUv1_EXTI_EDGE_EXT0_SHIFT          0
#define SCUv1_EXTI_EDGE_EXT0_OFF            0x0
#define SCUv1_EXTI_EDGE_EXT0_RISING         0x1
#define SCUv1_EXTI_EDGE_EXT0_FALLING        0x2
#define SCUv1_EXTI_EDGE_EXT0_ANY            0x3
#define SCUv1_EXTI_EDGE_EXT1                (0x3 << 2)
#define SCUv1_EXTI_EDGE_EXT1_SHIFT          2
#define SCUv1_EXTI_EDGE_EXT1_OFF            0x0
#define SCUv1_EXTI_EDGE_EXT1_RISING         0x4
#define SCUv1_EXTI_EDGE_EXT1_FALLING        0x8
#define SCUv1_EXTI_EDGE_EXT1_ANY            0xC
#define SCUv1_EXTI_EDGE_EXT2                (0x3 << 4)
#define SCUv1_EXTI_EDGE_EXT2_SHIFT          4
#define SCUv1_EXTI_EDGE_EXT2_OFF            0x0
#define SCUv1_EXTI_EDGE_EXT2_RISING         0x10
#define SCUv1_EXTI_EDGE_EXT2_FALLING        0x20
#define SCUv1_EXTI_EDGE_EXT2_ANY            0x30
#define SCUv1_EXTI_EDGE_EXT3                (0x3 << 6)
#define SCUv1_EXTI_EDGE_EXT3_SHIFT          6
#define SCUv1_EXTI_EDGE_EXT3_OFF            0x0
#define SCUv1_EXTI_EDGE_EXT3_RISING         0x40
#define SCUv1_EXTI_EDGE_EXT3_FALLING        0x80
#define SCUv1_EXTI_EDGE_EXT3_ANY            0xC0
#define SCUv1_EXTI_EDGE_EXT4                (0x3 << 8)
#define SCUv1_EXTI_EDGE_EXT4_SHIFT          8
#define SCUv1_EXTI_EDGE_EXT4_OFF            0x0
#define SCUv1_EXTI_EDGE_EXT4_RISING         0x100
#define SCUv1_EXTI_EDGE_EXT4_FALLING        0x200
#define SCUv1_EXTI_EDGE_EXT4_ANY            0x300
#define SCUv1_EXTI_EDGE_PM_INT              (0x3 << 10)
#define SCUv1_EXTI_EDGE_PM_INT_SHIFT        10
#define SCUv1_EXTI_EDGE_PM_INT_OFF          0x0
#define SCUv1_EXTI_EDGE_PM_INT_RISING       0x400
#define SCUv1_EXTI_EDGE_PM_INT_FALLING      0x800
#define SCUv1_EXTI_EDGE_PM_INT_ANY          0xC00

#define SCUv1_EBUCLC1                       0x40
#define SCUv1_EBUCLC1_FLAG1                 (0xF << 0)
#define SCUv1_EBUCLC1_FLAG1_SHIFT           0
#define SCUv1_EBUCLC1_READY                 (0xF << 4)
#define SCUv1_EBUCLC1_READY_SHIFT           4

#define SCUv1_EBUCLC2                       0x44
#define SCUv1_EBUCLC2_FLAG1                 (0xF << 0)
#define SCUv1_EBUCLC2_FLAG1_SHIFT           0
#define SCUv1_EBUCLC2_READY                 (0xF << 4)
#define SCUv1_EBUCLC2_READY_SHIFT           4

#define SCUv1_EBUCLC                        0x48
#define SCUv1_EBUCLC_LOCK                   (1 << 0)
#define SCUv1_EBUCLC_LOCK_SHIFT             0
#define SCUv1_EBUCLC_VCOBYP                 (1 << 8)
#define SCUv1_EBUCLC_VCOBYP_SHIFT           8

/* Emulator identification register */
#define SCUv1_EMU_ID                        0x4C
#define SCUv1_EMU_ID_VALUE                  (0xFFFFFFFFU << 0)
#define SCUv1_EMU_ID_VALUE_SHIFT            0
#define SCUv1_EMU_ID_VALUE_QEMU             0x51454D55

#define SCUv1_MANID                         0x5C
#define SCUv1_MANID_DEPT                    (0xF << 0)
#define SCUv1_MANID_DEPT_SHIFT              0
#define SCUv1_MANID_MANUF                   (0x7FF << 4)
#define SCUv1_MANID_MANUF_SHIFT             4

#define SCUv1_CHIPID                        0x60
#define SCUv1_CHIPID_CHREV                  (0xFF << 0)
#define SCUv1_CHIPID_CHREV_SHIFT            0
#define SCUv1_CHIPID_CHIPD                  (0xFF << 8)
#define SCUv1_CHIPID_CHIPD_SHIFT            8
#define SCUv1_CHIPID_CHIPD_PMB8875          0x1A00
#define SCUv1_CHIPID_CHIPD_PMB8876          0x1B00
#define SCUv1_CHIPID_CHIPD_PMB8877          0x1C00

/* Real Time Clock Interface Enable Register */
#define SCUv1_RTCIF                         0x64
#define SCUv1_RTCIF_RTCIFEN                 (0xFF << 0)          // RTC interface enable field; 0xAA enables access
#define SCUv1_RTCIF_RTCIFEN_SHIFT           0

#define SCUv1_UID0                          0x6C

#define SCUv1_UID1                          0x70
#define SCUv1_UID1_SECBOOT                  (1 << 24)            // Secure boot
#define SCUv1_UID1_SECBOOT_SHIFT            24
#define SCUv1_UID1_PLATFORM                 (0x3 << 25)
#define SCUv1_UID1_PLATFORM_SHIFT           25
#define SCUv1_UID1_PLATFORM_800             0x0
#define SCUv1_UID1_PLATFORM_801             0x2000000
#define SCUv1_UID1_PLATFORM_802             0x4000000
#define SCUv1_UID1_PLATFORM_803             0x6000000

#define SCUv1_UID2                          0x74
#define SCUv1_UID2_BOOT_USART1              (1 << 28)            // Allow boot from USART1
#define SCUv1_UID2_BOOT_USART1_SHIFT        28
#define SCUv1_UID2_BOOT_BSL                 (1 << 29)            // Force boot from BSL, bypass firmware
#define SCUv1_UID2_BOOT_BSL_SHIFT           29
#define SCUv1_UID2_BOOT_USB                 (1 << 30)            // Allow boot from USB
#define SCUv1_UID2_BOOT_USB_SHIFT           30

#define SCUv1_BOOT_FLAG                     0x78
#define SCUv1_BOOT_FLAG_BOOT_OK             (1 << 0)
#define SCUv1_BOOT_FLAG_BOOT_OK_SHIFT       0

#define SCUv1_ROMAMCR                       0x7C
#define SCUv1_ROMAMCR_MOUNT_BROM            (1 << 0)
#define SCUv1_ROMAMCR_MOUNT_BROM_SHIFT      0

/* Redesign Tracing Identification Register */
#define SCUv1_RTID                          0x80
#define SCUv1_RTID_RT                       (0xFFFF << 0)        // Redesign tracing value
#define SCUv1_RTID_RT_SHIFT                 0

/* DMA Request Select */
#define SCUv1_DMARS                         0x84
#define SCUv1_DMARS_SEL0                    (1 << 0)
#define SCUv1_DMARS_SEL0_SHIFT              0
#define SCUv1_DMARS_SEL1                    (1 << 1)
#define SCUv1_DMARS_SEL1_SHIFT              1
#define SCUv1_DMARS_SEL2                    (1 << 2)
#define SCUv1_DMARS_SEL2_SHIFT              2
#define SCUv1_DMARS_SEL3                    (1 << 3)
#define SCUv1_DMARS_SEL3_SHIFT              3
#define SCUv1_DMARS_SEL4                    (1 << 4)
#define SCUv1_DMARS_SEL4_SHIFT              4
#define SCUv1_DMARS_SEL5                    (1 << 5)
#define SCUv1_DMARS_SEL5_SHIFT              5
#define SCUv1_DMARS_SEL6                    (1 << 6)
#define SCUv1_DMARS_SEL6_SHIFT              6
#define SCUv1_DMARS_SEL7                    (1 << 7)
#define SCUv1_DMARS_SEL7_SHIFT              7
#define SCUv1_DMARS_SEL8                    (1 << 8)
#define SCUv1_DMARS_SEL8_SHIFT              8
#define SCUv1_DMARS_SEL9                    (1 << 9)
#define SCUv1_DMARS_SEL9_SHIFT              9
#define SCUv1_DMARS_SEL10                   (1 << 10)
#define SCUv1_DMARS_SEL10_SHIFT             10
#define SCUv1_DMARS_SEL11                   (1 << 11)
#define SCUv1_DMARS_SEL11_SHIFT             11
#define SCUv1_DMARS_SEL12                   (1 << 12)
#define SCUv1_DMARS_SEL12_SHIFT             12
#define SCUv1_DMARS_SEL13                   (1 << 13)
#define SCUv1_DMARS_SEL13_SHIFT             13
#define SCUv1_DMARS_SEL14                   (1 << 14)
#define SCUv1_DMARS_SEL14_SHIFT             14
#define SCUv1_DMARS_SEL15                   (1 << 15)
#define SCUv1_DMARS_SEL15_SHIFT             15

/* Service Routing Control Register */
#define SCUv1_EXTI0_SRC                     0xB8

/* Service Routing Control Register */
#define SCUv1_EXTI1_SRC                     0xBC

/* Service Routing Control Register */
#define SCUv1_EXTI2_SRC                     0xC0

/* Service Routing Control Register */
#define SCUv1_EXTI3_SRC                     0xC4

/* Service Routing Control Register */
#define SCUv1_EXTI4_SRC                     0xC8

/* Power ASIC/PMIC Interrupt Service Request Register */
#define SCUv1_PM_INT_SRC                    0xCC

/* DSP-to-MCU Interrupt Service Request Registers; INT_TOMCU[3:0], D:E610 (8875) or D:DE10 (8876) */
#define SCUv1_DSP_SRC0                      0xD0
#define SCUv1_DSP_SRC1                      0xD4
#define SCUv1_DSP_SRC2                      0xD8
#define SCUv1_DSP_SRC3                      0xDC

/* Service Routing Control Register */
#define SCUv1_UNK3_SRC                      0xE0

/* Service Routing Control Register */
#define SCUv1_UNK4_SRC                      0xE4

/* Service Routing Control Register */
#define SCUv1_UNK0_SRC                      0xE8

/* Service Routing Control Register */
#define SCUv1_UNK1_SRC                      0xEC

/* Service Routing Control Register */
#define SCUv1_UNK2_SRC                      0xF0

extern const DebugRegs ifx_scuv1_debug_regs;
