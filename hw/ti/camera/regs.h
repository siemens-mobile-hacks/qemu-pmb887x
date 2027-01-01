#pragma once

#include "qemu/debug-regs.h"

// CAMERA
// Camera interface (SPRU684 section 1.1.10)
#define CAMERA_IO_SIZE                          0x0000001C
/* Clock control */
#define CAMERA_CTRLCLOCK                        0x00
#define CAMERA_CTRLCLOCK_FOSCMOD                (0x7 << 0)   // Frequency of the CAM.EXCLK clock
#define CAMERA_CTRLCLOCK_FOSCMOD_SHIFT          0
#define CAMERA_CTRLCLOCK_FOSCMOD_CLK_12MHZ      0x0
#define CAMERA_CTRLCLOCK_FOSCMOD_CLK_6MHZ       0x2
#define CAMERA_CTRLCLOCK_FOSCMOD_CLK_9_6MHZ     0x4
#define CAMERA_CTRLCLOCK_FOSCMOD_CLK_24MHZ      0x5
#define CAMERA_CTRLCLOCK_FOSCMOD_CLK_8MHZ       0x6
#define CAMERA_CTRLCLOCK_POLCLK                 (1 << 3)     // Polarity of CAM.LCLK
#define CAMERA_CTRLCLOCK_POLCLK_SHIFT           3
#define CAMERA_CTRLCLOCK_POLCLK_RISING          0x0
#define CAMERA_CTRLCLOCK_POLCLK_FALLING         0x8
#define CAMERA_CTRLCLOCK_CAMEXCLK_EN            (1 << 4)     // Enable CAM.EXCLK
#define CAMERA_CTRLCLOCK_CAMEXCLK_EN_SHIFT      4
#define CAMERA_CTRLCLOCK_MCLK_EN                (1 << 5)     // Enable the internal clock of the interface; required before any register access
#define CAMERA_CTRLCLOCK_MCLK_EN_SHIFT          5
#define CAMERA_CTRLCLOCK_DPLL_EN                (1 << 6)     // Enable the DPLL source (48 MHz)
#define CAMERA_CTRLCLOCK_DPLL_EN_SHIFT          6
#define CAMERA_CTRLCLOCK_LCLK_EN                (1 << 7)     // Enable the incoming CAM.LCLK
#define CAMERA_CTRLCLOCK_LCLK_EN_SHIFT          7

/* Interrupt source status; reading clears it */
#define CAMERA_IT_STATUS                        0x04
#define CAMERA_IT_STATUS_V_UP                   (1 << 0)     // Vertical sync rising edge occurred
#define CAMERA_IT_STATUS_V_UP_SHIFT             0
#define CAMERA_IT_STATUS_V_DOWN                 (1 << 1)     // Vertical sync falling edge occurred
#define CAMERA_IT_STATUS_V_DOWN_SHIFT           1
#define CAMERA_IT_STATUS_H_UP                   (1 << 2)     // Horizontal sync rising edge occurred
#define CAMERA_IT_STATUS_H_UP_SHIFT             2
#define CAMERA_IT_STATUS_H_DOWN                 (1 << 3)     // Horizontal sync falling edge occurred
#define CAMERA_IT_STATUS_H_DOWN_SHIFT           3
#define CAMERA_IT_STATUS_FIFO_FULL              (1 << 4)     // Rising edge on the FIFO-full flag
#define CAMERA_IT_STATUS_FIFO_FULL_SHIFT        4
#define CAMERA_IT_STATUS_DATA_TRANSFER          (1 << 5)     // Data transfer: the trigger is reached
#define CAMERA_IT_STATUS_DATA_TRANSFER_SHIFT    5

/* Camera-interface mode configuration */
#define CAMERA_MODE                             0x08
#define CAMERA_MODE_ORDERCAMD                   (1 << 3)     // Order of 2 consecutive bytes received from the camera (YUV)
#define CAMERA_MODE_ORDERCAMD_SHIFT             3
#define CAMERA_MODE_ORDERCAMD_NOT_SWAPPED       0x0
#define CAMERA_MODE_ORDERCAMD_SWAPPED           0x8
#define CAMERA_MODE_EN_V_UP                     (1 << 4)     // Interrupt on the VSYNC rising edge enable
#define CAMERA_MODE_EN_V_UP_SHIFT               4
#define CAMERA_MODE_EN_V_DOWN                   (1 << 5)     // Interrupt on the VSYNC falling edge enable
#define CAMERA_MODE_EN_V_DOWN_SHIFT             5
#define CAMERA_MODE_EN_H_UP                     (1 << 6)     // Interrupt on the HSYNC rising edge enable
#define CAMERA_MODE_EN_H_UP_SHIFT               6
#define CAMERA_MODE_EN_H_DOWN                   (1 << 7)     // Interrupt on the HSYNC falling edge enable
#define CAMERA_MODE_EN_H_DOWN_SHIFT             7
#define CAMERA_MODE_DMA                         (1 << 8)     // DMA mode enable
#define CAMERA_MODE_DMA_SHIFT                   8
#define CAMERA_MODE_THRESHOLD                   (0x7F << 9)  // DMA request when the FIFO counter equals this value; set to 1 in DMA mode
#define CAMERA_MODE_THRESHOLD_SHIFT             9
#define CAMERA_MODE_EN_NIRQ                     (1 << 16)    // Data transfer interrupt enable (bypass DMA mode)
#define CAMERA_MODE_EN_NIRQ_SHIFT               16
#define CAMERA_MODE_EN_FIFO_FULL                (1 << 17)    // Interrupt on FIFO_FULL enable
#define CAMERA_MODE_EN_FIFO_FULL_SHIFT          17
#define CAMERA_MODE_RAZ_FIFO                    (1 << 18)    // Clear the FIFO, its pointers, the FIFO-full interrupt and the peak counter; resynchronize
#define CAMERA_MODE_RAZ_FIFO_SHIFT              18

/* Status */
#define CAMERA_STATUS                           0x0C
#define CAMERA_STATUS_VSTATUS                   (1 << 0)     // CAM.VS status (edge detection)
#define CAMERA_STATUS_VSTATUS_SHIFT             0
#define CAMERA_STATUS_HSTATUS                   (1 << 1)     // CAM.HS status (edge detection)
#define CAMERA_STATUS_HSTATUS_SHIFT             1

/* Image data from the FIFO */
#define CAMERA_CAMDATA                          0x10

/* Camera-interface GPIO */
#define CAMERA_GPIO                             0x14
#define CAMERA_GPIO_CAM_RST                     (1 << 0)     // CAM.RST pin state: reset of the external camera module
#define CAMERA_GPIO_CAM_RST_SHIFT               0

/* FIFO peak counter; read the FIFO empty before clearing it */
#define CAMERA_PEAK_COUNTER                     0x18
#define CAMERA_PEAK_COUNTER_PEAK_COUNTER        (0x7F << 0)  // Maximum number of 32-bit words written to the FIFO during a transfer
#define CAMERA_PEAK_COUNTER_PEAK_COUNTER_SHIFT  0

extern const DebugRegs ti_camera_debug_regs;
