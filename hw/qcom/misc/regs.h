#pragma once

#include "qemu/debug-regs.h"

// MISC
// Chip ID and pin configuration
#define MISC_IO_SIZE                                        0x00000020
/* Mode of the SBI controllers */
#define MISC_SBI_MODE                                       0x00
#define MISC_SBI_MODE_UNK2                                  (1 << 2)         // The firmware sets it for SBI controller option 1 and clears it for option 0
#define MISC_SBI_MODE_UNK2_SHIFT                            2
#define MISC_SBI_MODE_UNK3                                  (1 << 3)         // The firmware sets it for SBI modes 1 and 3
#define MISC_SBI_MODE_UNK3_SHIFT                            3
#define MISC_SBI_MODE_MDSP_CTL                              (1 << 4)         // Gives the modem to the modem DSP: its SBI, or its switch to GSM (inferred)
#define MISC_SBI_MODE_MDSP_CTL_SHIFT                        4

/* Chip ID, same value as the JTAG ID */
#define MISC_HARDWARE_REVISION_NUMBER                       0x04
#define MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER          (0x7FF << 1)     // JEDEC manufacturer
#define MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER_SHIFT    1
#define MISC_HARDWARE_REVISION_NUMBER_MANUFACTURER_QUALCOMM 0xE0
#define MISC_HARDWARE_REVISION_NUMBER_PART                  (0xFFFF << 12)   // Part number
#define MISC_HARDWARE_REVISION_NUMBER_PART_SHIFT            12
#define MISC_HARDWARE_REVISION_NUMBER_PART_MSM6250          0x40000
#define MISC_HARDWARE_REVISION_NUMBER_PART_MSM6250A         0x2040000
#define MISC_HARDWARE_REVISION_NUMBER_VERSION               (0xFU << 28)     // Chip version
#define MISC_HARDWARE_REVISION_NUMBER_VERSION_SHIFT         28

#define MISC_UNK10                                          0x10
#define MISC_UNK10_UNK0                                     (1 << 0)         // Set at start
#define MISC_UNK10_UNK0_SHIFT                               0
#define MISC_UNK10_UNK3                                     (1 << 3)         // Set at start
#define MISC_UNK10_UNK3_SHIFT                               3
#define MISC_UNK10_UNK4                                     (1 << 4)         // Set at start; cleared before the HKADC is set up
#define MISC_UNK10_UNK4_SHIFT                               4

/* Miscellaneous control */
#define MISC_MISC_CTL_1                                     0x14
#define MISC_MISC_CTL_1_UART_NAND_SEL                       (1 << 0)         // Function of the DP_TX_DATA pin; 1 after reset
#define MISC_MISC_CTL_1_UART_NAND_SEL_SHIFT                 0
#define MISC_MISC_CTL_1_UART_NAND_SEL_UART                  0x0
#define MISC_MISC_CTL_1_UART_NAND_SEL_NAND_BOOT_ERR         0x1
#define MISC_MISC_CTL_1_UNK10                               (1 << 10)        // Set before the HKADC is set up
#define MISC_MISC_CTL_1_UNK10_SHIFT                         10

/* Function of the USB pins */
#define MISC_USB_PIN_CONFIG                                 0x18
#define MISC_USB_PIN_CONFIG_USB_UART_SEL                    (1 << 0)         // UART on the USB pins, when USB_REG_SEL is set too (position inferred)
#define MISC_USB_PIN_CONFIG_USB_UART_SEL_SHIFT              0

#define MISC_UNK1C                                          0x1C
#define MISC_UNK1C_UNK0                                     (0x3F << 0)      // The firmware writes 1 at start
#define MISC_UNK1C_UNK0_SHIFT                               0

extern const DebugRegs qcom_misc_debug_regs;
