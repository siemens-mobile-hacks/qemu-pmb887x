#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// D0951BA
// Siemens SX1 power supply ASIC Sofia (D2002, marked D0951BA-SOFIA)
#define D0951BA_I2C_ADDR                0x32

/* Chip identification */
#define D0951BA_ID                      0x00

/* Interrupt status */
#define D0951BA_INT_STATUS              0x01
#define D0951BA_INT_STATUS_UNK3         BIT(3)                   // Power-off request: Symbian completes the PowerOffLdd_SX1 request
#define D0951BA_INT_STATUS_UNK3_SHIFT   3

/* Regulator enables */
#define D0951BA_POWER1                  0x03
#define D0951BA_POWER1_USB              BIT(0)                   // USB LDO (SOF_VDD_USB, 3.10 V)
#define D0951BA_POWER1_USB_SHIFT        0
#define D0951BA_POWER1_MEM              BIT(1)                   // MEM LDO (SOF_VDD_MEM, 1.80 V)
#define D0951BA_POWER1_MEM_SHIFT        1
#define D0951BA_POWER1_MMC              BIT(2)                   // MMC LDO (SOF_VDD_MMC, 3.00 V)
#define D0951BA_POWER1_MMC_SHIFT        2
#define D0951BA_POWER1_BLUETOOTH        BIT(3)                   // BT LDO (SOF_VDD_BT, 2.65 V)
#define D0951BA_POWER1_BLUETOOTH_SHIFT  3
#define D0951BA_POWER1_VIBRA            BIT(4)                   // Vibra LDO (SOF_VDD_IO, 2.85 V)
#define D0951BA_POWER1_VIBRA_SHIFT      4
#define D0951BA_POWER1_MMI              BIT(5)                   // DCDC MMI for the display and keypad backlight (SOF_VDD_MMI)
#define D0951BA_POWER1_MMI_SHIFT        5
#define D0951BA_POWER1_RAM              BIT(6)                   // RAM LDO (SOF_VDD_SDRAM)
#define D0951BA_POWER1_RAM_SHIFT        6
#define D0951BA_POWER1_AUX              BIT(7)                   // AUX LDO (SOF_VDD_FLASH, 2.85 V)
#define D0951BA_POWER1_AUX_SHIFT        7

/* Second power control register */
#define D0951BA_POWER2                  0x04
#define D0951BA_POWER2_UNK0             BIT(0)
#define D0951BA_POWER2_UNK0_SHIFT       0
#define D0951BA_POWER2_UNK2             BIT(2)                   // Set with POWER1.USB whenever USB power is switched on
#define D0951BA_POWER2_UNK2_SHIFT       2
#define D0951BA_POWER2_UNK3             BIT(3)
#define D0951BA_POWER2_UNK3_SHIFT       3
#define D0951BA_POWER2_UNK6             MAKE_64BIT_MASK(6, 2)    // Two-bit field; 3 at Symbian start-up, in the QTopia LCD power-on and in iBoot RFT mode
#define D0951BA_POWER2_UNK6_SHIFT       6

/* Display backlight (SOF_PWM_DISPLAY) */
#define D0951BA_BACKLIGHT               0x06
#define D0951BA_BACKLIGHT_LEVEL         MAKE_64BIT_MASK(0, 6)    // Brightness 0-63; QTopia uses 0x3F at LCD power-on, Linux caps it at 0x2B
#define D0951BA_BACKLIGHT_LEVEL_SHIFT   0
#define D0951BA_BACKLIGHT_DIM           BIT(7)                   // Dim to zero, keeping LEVEL
#define D0951BA_BACKLIGHT_DIM_SHIFT     7

/* Keypad backlight (SOF_PWM_KEY) */
#define D0951BA_KEYLIGHT                0x07
#define D0951BA_KEYLIGHT_LEVEL          MAKE_64BIT_MASK(0, 6)    // Brightness 0-63; QTopia uses 0x3F at LCD power-on, Linux caps it at 0x2B
#define D0951BA_KEYLIGHT_LEVEL_SHIFT    0
#define D0951BA_KEYLIGHT_DIM            BIT(7)                   // Dim to zero, keeping LEVEL
#define D0951BA_KEYLIGHT_DIM_SHIFT      7

/* Backlight dimming */
#define D0951BA_DIMMING                 0x09
#define D0951BA_DIMMING_UNK1            BIT(1)                   // Fade out, set together with UNK2; which PWM output it controls is not known
#define D0951BA_DIMMING_UNK1_SHIFT      1
#define D0951BA_DIMMING_UNK2            BIT(2)                   // Fade out, set together with UNK1; which PWM output it controls is not known
#define D0951BA_DIMMING_UNK2_SHIFT      2

extern const DebugRegs d0951ba_debug_regs;
