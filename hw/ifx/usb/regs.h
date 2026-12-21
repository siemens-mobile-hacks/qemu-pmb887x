#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// USB [MOD_NUM=F047, MOD_REV=00, MOD_32BIT=C0]
// USB [MOD_NUM=F047, MOD_REV=12, MOD_32BIT=C0]
// sci-worx USB device controller
#define USB_IO_SIZE                                             0x00000900
/* Endpoint Enable Register, endpoints 0-7 */
#define USB_EP_ENABLE_LOW                                       0x00
#define USB_EP_ENABLE_LOW_ENDPOINTS                             (0xFF << 0)      // Bit n enables endpoint n
#define USB_EP_ENABLE_LOW_ENDPOINTS_SHIFT                       0

/* Endpoint Enable Register, endpoints 8-10 */
#define USB_EP_ENABLE_HIGH                                      0x04
#define USB_EP_ENABLE_HIGH_ENDPOINTS                            (0x7 << 0)       // Bit n enables endpoint n + 8
#define USB_EP_ENABLE_HIGH_ENDPOINTS_SHIFT                      0

/* USB Device Address Register (bus reset clears ADDRESS) */
#define USB_DEVICE_ADDRESS                                      0x08
#define USB_DEVICE_ADDRESS_ADDRESS                              (0x7F << 0)      // USB device address
#define USB_DEVICE_ADDRESS_ADDRESS_SHIFT                        0
#define USB_DEVICE_ADDRESS_ENABLE                               (1 << 7)         // Enable the device function
#define USB_DEVICE_ADDRESS_ENABLE_SHIFT                         7

/* USB Frame Number High Register */
#define USB_FRAME_NUMBER_HIGH                                   0x0C
#define USB_FRAME_NUMBER_HIGH_VALUE                             (0xF << 0)       // Frame number bits 10:7
#define USB_FRAME_NUMBER_HIGH_VALUE_SHIFT                       0

/* USB Frame Number Low Register */
#define USB_FRAME_NUMBER_LOW                                    0x10
#define USB_FRAME_NUMBER_LOW_VALUE                              (0x7F << 0)      // Frame number bits 6:0
#define USB_FRAME_NUMBER_LOW_VALUE_SHIFT                        0

/* USB Core Control Register */
#define USB_CONTROL                                             0x18
#define USB_CONTROL_ENABLE                                      (1 << 0)         // Enable the core; 0 resets configuration, interrupts and timers, core registers read 0
#define USB_CONTROL_ENABLE_SHIFT                                0

/* Setup Packet Byte Register */
#define USB_SETUP_PACKET0                                       0x1C
#define USB_SETUP_PACKET1                                       0x20
#define USB_SETUP_PACKET2                                       0x24
#define USB_SETUP_PACKET3                                       0x28
#define USB_SETUP_PACKET4                                       0x2C
#define USB_SETUP_PACKET5                                       0x30
#define USB_SETUP_PACKET6                                       0x34
#define USB_SETUP_PACKET7                                       0x38
#define USB_SETUP_PACKET_DATA                                   (0xFF << 0)      // SETUP packet byte
#define USB_SETUP_PACKET_DATA_SHIFT                             0

/* Endpoint Configuration Register; slot 0 = EP0 OUT, 1 = EP0 IN, n + 1 = EPn */
#define USB_EP_CONFIG0                                          0x3C
#define USB_EP_CONFIG1                                          0x40
#define USB_EP_CONFIG2                                          0x44
#define USB_EP_CONFIG3                                          0x48
#define USB_EP_CONFIG4                                          0x4C
#define USB_EP_CONFIG5                                          0x50
#define USB_EP_CONFIG6                                          0x54
#define USB_EP_CONFIG7                                          0x58
#define USB_EP_CONFIG8                                          0x5C
#define USB_EP_CONFIG9                                          0x60
#define USB_EP_CONFIG10                                         0x64
#define USB_EP_CONFIG11                                         0x68
#define USB_EP_CONFIG_ZLP                                       (1 << 0)         // IN: send a zero-length packet; OUT: zero-length packet received
#define USB_EP_CONFIG_ZLP_SHIFT                                 0
#define USB_EP_CONFIG_ISO                                       (1 << 1)         // Isochronous endpoint (EP1-EP10); bits 5:4 read as zero while set
#define USB_EP_CONFIG_ISO_SHIFT                                 1
#define USB_EP_CONFIG_CONTROL                                   (1 << 2)         // Control endpoint (read-only)
#define USB_EP_CONFIG_CONTROL_SHIFT                             2
#define USB_EP_CONFIG_IN                                        (1 << 3)         // IN endpoint (read-only)
#define USB_EP_CONFIG_IN_SHIFT                                  3
#define USB_EP_CONFIG_TOGGLE                                    (1 << 4)         // Data toggle of a non-isochronous endpoint
#define USB_EP_CONFIG_TOGGLE_SHIFT                              4
#define USB_EP_CONFIG_NAK                                       (1 << 5)         // Slot not armed; set when a transfer completes
#define USB_EP_CONFIG_NAK_SHIFT                                 5
#define USB_EP_CONFIG_STALL                                     (1 << 6)         // Answer tokens with STALL
#define USB_EP_CONFIG_STALL_SHIFT                               6
#define USB_EP_CONFIG_SETUP                                     (1 << 7)         // EP0 OUT received a SETUP packet
#define USB_EP_CONFIG_SETUP_SHIFT                               7

/* Endpoint Maximum Packet Size High Register, endpoints 0-10 */
#define USB_EP_MAX_PACKET_HIGH0                                 0x80
#define USB_EP_MAX_PACKET_HIGH1                                 0x90
#define USB_EP_MAX_PACKET_HIGH2                                 0xA0
#define USB_EP_MAX_PACKET_HIGH3                                 0xB0
#define USB_EP_MAX_PACKET_HIGH4                                 0xC0
#define USB_EP_MAX_PACKET_HIGH5                                 0xD0
#define USB_EP_MAX_PACKET_HIGH6                                 0xE0
#define USB_EP_MAX_PACKET_HIGH7                                 0xF0
#define USB_EP_MAX_PACKET_HIGH8                                 0x100
#define USB_EP_MAX_PACKET_HIGH9                                 0x110
#define USB_EP_MAX_PACKET_HIGH10                                0x120
#define USB_EP_MAX_PACKET_HIGH_VALUE                            (0x7 << 0)       // Maximum packet size bits 10:8
#define USB_EP_MAX_PACKET_HIGH_VALUE_SHIFT                      0

/* Endpoint Maximum Packet Size Low Register, endpoints 0-10 */
#define USB_EP_MAX_PACKET_LOW0                                  0x84
#define USB_EP_MAX_PACKET_LOW1                                  0x94
#define USB_EP_MAX_PACKET_LOW2                                  0xA4
#define USB_EP_MAX_PACKET_LOW3                                  0xB4
#define USB_EP_MAX_PACKET_LOW4                                  0xC4
#define USB_EP_MAX_PACKET_LOW5                                  0xD4
#define USB_EP_MAX_PACKET_LOW6                                  0xE4
#define USB_EP_MAX_PACKET_LOW7                                  0xF4
#define USB_EP_MAX_PACKET_LOW8                                  0x104
#define USB_EP_MAX_PACKET_LOW9                                  0x114
#define USB_EP_MAX_PACKET_LOW10                                 0x124
#define USB_EP_MAX_PACKET_LOW_VALUE                             (0xFF << 0)      // Maximum packet size bits 7:0
#define USB_EP_MAX_PACKET_LOW_VALUE_SHIFT                       0

/* Global Interrupt Status Register (write one to clear) */
#define USB_GLOBAL_INT_STATUS                                   0x180
#define USB_GLOBAL_INT_STATUS_SOF                               (1 << 0)         // Start of frame received
#define USB_GLOBAL_INT_STATUS_SOF_SHIFT                         0
#define USB_GLOBAL_INT_STATUS_EP0_OUT                           (1 << 1)         // EP0 OUT or SETUP packet received
#define USB_GLOBAL_INT_STATUS_EP0_OUT_SHIFT                     1
#define USB_GLOBAL_INT_STATUS_EP0_IN                            (1 << 2)         // EP0 IN packet sent
#define USB_GLOBAL_INT_STATUS_EP0_IN_SHIFT                      2
#define USB_GLOBAL_INT_STATUS_DMA0                              (1 << 3)         // Enabled DMA event of endpoints 1-8
#define USB_GLOBAL_INT_STATUS_DMA0_SHIFT                        3
#define USB_GLOBAL_INT_STATUS_DMA1                              (1 << 4)         // Enabled DMA event of endpoints 9-10
#define USB_GLOBAL_INT_STATUS_DMA1_SHIFT                        4
#define USB_GLOBAL_INT_STATUS_EVENT                             (1 << 5)         // Enabled USB event latched
#define USB_GLOBAL_INT_STATUS_EVENT_SHIFT                       5
#define USB_GLOBAL_INT_STATUS_EP_READY_LOW                      (1 << 6)         // Enabled FIFO ready event of endpoints 0-7
#define USB_GLOBAL_INT_STATUS_EP_READY_LOW_SHIFT                6
#define USB_GLOBAL_INT_STATUS_EP_READY_HIGH                     (1 << 7)         // Enabled FIFO ready event of endpoints 8-10
#define USB_GLOBAL_INT_STATUS_EP_READY_HIGH_SHIFT               7

/* Global Interrupt Enable Register (gates the IRQ line) */
#define USB_GLOBAL_INT_ENABLE                                   0x184
#define USB_GLOBAL_INT_ENABLE_EP0_OUT                           (1 << 1)         // EP0 OUT or SETUP packet received
#define USB_GLOBAL_INT_ENABLE_EP0_OUT_SHIFT                     1
#define USB_GLOBAL_INT_ENABLE_EP0_IN                            (1 << 2)         // EP0 IN packet sent
#define USB_GLOBAL_INT_ENABLE_EP0_IN_SHIFT                      2
#define USB_GLOBAL_INT_ENABLE_EVENT                             (1 << 5)         // Enabled USB event latched
#define USB_GLOBAL_INT_ENABLE_EVENT_SHIFT                       5
#define USB_GLOBAL_INT_ENABLE_EP_READY_LOW                      (1 << 6)         // Enabled FIFO ready event of endpoints 0-7
#define USB_GLOBAL_INT_ENABLE_EP_READY_LOW_SHIFT                6
#define USB_GLOBAL_INT_ENABLE_EP_READY_HIGH                     (1 << 7)         // Enabled FIFO ready event of endpoints 8-10
#define USB_GLOBAL_INT_ENABLE_EP_READY_HIGH_SHIFT               7

/* DMA Channel Group 0 Interrupt Status Register (write one to clear) */
#define USB_DMA0_INT_STATUS                                     0x188
#define USB_DMA0_INT_STATUS_SOURCES                             (0xFF << 0)
#define USB_DMA0_INT_STATUS_SOURCES_SHIFT                       0

/* DMA Channel Group 0 Interrupt Enable Register */
#define USB_DMA0_INT_ENABLE                                     0x18C
#define USB_DMA0_INT_ENABLE_SOURCES                             (0xFF << 0)
#define USB_DMA0_INT_ENABLE_SOURCES_SHIFT                       0

/* DMA Channel Group 1 Interrupt Status Register (write one to clear) */
#define USB_DMA1_INT_STATUS                                     0x190
#define USB_DMA1_INT_STATUS_SOURCES                             (0x3 << 0)
#define USB_DMA1_INT_STATUS_SOURCES_SHIFT                       0

/* DMA Channel Group 1 Interrupt Enable Register */
#define USB_DMA1_INT_ENABLE                                     0x194
#define USB_DMA1_INT_ENABLE_SOURCES                             (0x3 << 0)
#define USB_DMA1_INT_ENABLE_SOURCES_SHIFT                       0

/* USB Event Interrupt Status Register (write one to clear) */
#define USB_EVENT_INT_STATUS                                    0x198
#define USB_EVENT_INT_STATUS_WAKEUP_DONE                        (1 << 0)         // Remote wakeup signalling finished
#define USB_EVENT_INT_STATUS_WAKEUP_DONE_SHIFT                  0
#define USB_EVENT_INT_STATUS_SUSPEND                            (1 << 1)         // Bus idle for 3 ms
#define USB_EVENT_INT_STATUS_SUSPEND_SHIFT                      1
#define USB_EVENT_INT_STATUS_IDLE                               (1 << 2)         // Bus idle for 5 ms (2 ms after SUSPEND)
#define USB_EVENT_INT_STATUS_IDLE_SHIFT                         2
#define USB_EVENT_INT_STATUS_RESET                              (1 << 3)         // Bus reset (SE0) detected
#define USB_EVENT_INT_STATUS_RESET_SHIFT                        3
#define USB_EVENT_INT_STATUS_RESUME                             (1 << 4)         // Resume signalling from the host
#define USB_EVENT_INT_STATUS_RESUME_SHIFT                       4
#define USB_EVENT_INT_STATUS_SETUP                              (1 << 5)         // SETUP packet received
#define USB_EVENT_INT_STATUS_SETUP_SHIFT                        5
#define USB_EVENT_INT_STATUS_EP_DONE_LOW                        (1 << 6)         // Transfer done event of endpoints 0-7
#define USB_EVENT_INT_STATUS_EP_DONE_LOW_SHIFT                  6
#define USB_EVENT_INT_STATUS_EP_DONE_HIGH                       (1 << 7)         // Transfer done event of endpoints 8-10
#define USB_EVENT_INT_STATUS_EP_DONE_HIGH_SHIFT                 7

/* USB Event Interrupt Enable Register (gates GLOBAL_INT_STATUS.EVENT) */
#define USB_EVENT_INT_ENABLE                                    0x19C
#define USB_EVENT_INT_ENABLE_WAKEUP_DONE                        (1 << 0)         // Remote wakeup signalling finished
#define USB_EVENT_INT_ENABLE_WAKEUP_DONE_SHIFT                  0
#define USB_EVENT_INT_ENABLE_SUSPEND                            (1 << 1)         // Bus idle for 3 ms
#define USB_EVENT_INT_ENABLE_SUSPEND_SHIFT                      1
#define USB_EVENT_INT_ENABLE_IDLE                               (1 << 2)         // Bus idle for 5 ms (2 ms after SUSPEND)
#define USB_EVENT_INT_ENABLE_IDLE_SHIFT                         2
#define USB_EVENT_INT_ENABLE_RESET                              (1 << 3)         // Bus reset (SE0) detected
#define USB_EVENT_INT_ENABLE_RESET_SHIFT                        3
#define USB_EVENT_INT_ENABLE_RESUME                             (1 << 4)         // Resume signalling from the host
#define USB_EVENT_INT_ENABLE_RESUME_SHIFT                       4
#define USB_EVENT_INT_ENABLE_SETUP                              (1 << 5)         // SETUP packet received
#define USB_EVENT_INT_ENABLE_SETUP_SHIFT                        5
#define USB_EVENT_INT_ENABLE_EP_DONE_LOW                        (1 << 6)         // Transfer done event of endpoints 0-7
#define USB_EVENT_INT_ENABLE_EP_DONE_LOW_SHIFT                  6
#define USB_EVENT_INT_ENABLE_EP_DONE_HIGH                       (1 << 7)         // Transfer done event of endpoints 8-10
#define USB_EVENT_INT_ENABLE_EP_DONE_HIGH_SHIFT                 7

/* Endpoint FIFO Ready Status Register, endpoints 0-7 (write one to clear) */
#define USB_EP_READY_INT_STATUS_LOW                             0x1A0
#define USB_EP_READY_INT_STATUS_LOW_ENDPOINTS                   (0xFF << 0)      // Bit n reports endpoint n
#define USB_EP_READY_INT_STATUS_LOW_ENDPOINTS_SHIFT             0

/* Endpoint FIFO Ready Enable Register, endpoints 0-7 */
#define USB_EP_READY_INT_ENABLE_LOW                             0x1A4
#define USB_EP_READY_INT_ENABLE_LOW_ENDPOINTS                   (0xFF << 0)      // Bit n enables endpoint n
#define USB_EP_READY_INT_ENABLE_LOW_ENDPOINTS_SHIFT             0

/* Endpoint FIFO Ready Status Register, endpoints 8-10 (write one to clear) */
#define USB_EP_READY_INT_STATUS_HIGH                            0x1A8
#define USB_EP_READY_INT_STATUS_HIGH_ENDPOINTS                  (0x7 << 0)       // Bit n reports endpoint n + 8
#define USB_EP_READY_INT_STATUS_HIGH_ENDPOINTS_SHIFT            0

/* Endpoint FIFO Ready Enable Register, endpoints 8-10 */
#define USB_EP_READY_INT_ENABLE_HIGH                            0x1AC
#define USB_EP_READY_INT_ENABLE_HIGH_ENDPOINTS                  (0x7 << 0)       // Bit n enables endpoint n + 8
#define USB_EP_READY_INT_ENABLE_HIGH_ENDPOINTS_SHIFT            0

/* Endpoint Transfer Done Status Register, endpoints 0-7 (write one to clear) */
#define USB_EP_DONE_INT_STATUS_LOW                              0x1B0
#define USB_EP_DONE_INT_STATUS_LOW_ENDPOINTS                    (0xFF << 0)      // Bit n reports endpoint n
#define USB_EP_DONE_INT_STATUS_LOW_ENDPOINTS_SHIFT              0

/* Endpoint Transfer Done Enable Register, endpoints 0-7 */
#define USB_EP_DONE_INT_ENABLE_LOW                              0x1B4
#define USB_EP_DONE_INT_ENABLE_LOW_ENDPOINTS                    (0xFF << 0)      // Bit n enables endpoint n
#define USB_EP_DONE_INT_ENABLE_LOW_ENDPOINTS_SHIFT              0

/* Endpoint Transfer Done Status Register, endpoints 8-10 (write one to clear) */
#define USB_EP_DONE_INT_STATUS_HIGH                             0x1B8
#define USB_EP_DONE_INT_STATUS_HIGH_ENDPOINTS                   (0x7 << 0)       // Bit n reports endpoint n + 8
#define USB_EP_DONE_INT_STATUS_HIGH_ENDPOINTS_SHIFT             0

/* Endpoint Transfer Done Enable Register, endpoints 8-10 */
#define USB_EP_DONE_INT_ENABLE_HIGH                             0x1BC
#define USB_EP_DONE_INT_ENABLE_HIGH_ENDPOINTS                   (0x7 << 0)       // Bit n enables endpoint n + 8
#define USB_EP_DONE_INT_ENABLE_HIGH_ENDPOINTS_SHIFT             0

/* Endpoint FIFO Data Register, one byte per access; slot as EP_CONFIG */
#define USB_EP_DATA0                                            0x1C0
#define USB_EP_DATA1                                            0x1D0
#define USB_EP_DATA2                                            0x1E0
#define USB_EP_DATA3                                            0x1F0
#define USB_EP_DATA4                                            0x200
#define USB_EP_DATA5                                            0x210
#define USB_EP_DATA6                                            0x220
#define USB_EP_DATA7                                            0x230
#define USB_EP_DATA8                                            0x240
#define USB_EP_DATA9                                            0x250
#define USB_EP_DATA10                                           0x260
#define USB_EP_DATA11                                           0x270
#define USB_EP_DATA_DATA                                        (0xFF << 0)      // FIFO byte
#define USB_EP_DATA_DATA_SHIFT                                  0

/* Endpoint FIFO Control Register; slot as EP_CONFIG */
#define USB_EP_CONTROL0                                         0x1C4
#define USB_EP_CONTROL1                                         0x1D4
#define USB_EP_CONTROL2                                         0x1E4
#define USB_EP_CONTROL3                                         0x1F4
#define USB_EP_CONTROL4                                         0x204
#define USB_EP_CONTROL5                                         0x214
#define USB_EP_CONTROL6                                         0x224
#define USB_EP_CONTROL7                                         0x234
#define USB_EP_CONTROL8                                         0x244
#define USB_EP_CONTROL9                                         0x254
#define USB_EP_CONTROL10                                        0x264
#define USB_EP_CONTROL11                                        0x274
#define USB_EP_CONTROL_FLUSH                                    (1 << 0)         // Discard the FIFO contents (self-clearing)
#define USB_EP_CONTROL_FLUSH_SHIFT                              0
#define USB_EP_CONTROL_ARM                                      (1 << 1)         // Hand the buffer to the SIE (self-clearing)
#define USB_EP_CONTROL_ARM_SHIFT                                1
#define USB_EP_CONTROL_COMMIT                                   (1 << 3)         // IN: end the packet before it reaches the maximum packet size
#define USB_EP_CONTROL_COMMIT_SHIFT                             3
#define USB_EP_CONTROL_IN_ENABLE                                (1 << 6)         // Enable the IN data path
#define USB_EP_CONTROL_IN_ENABLE_SHIFT                          6
#define USB_EP_CONTROL_OUT_ENABLE                               (1 << 7)         // Enable the OUT data path
#define USB_EP_CONTROL_OUT_ENABLE_SHIFT                         7

/* Endpoint FIFO Byte Count Low Register; IN: free bytes, OUT: received bytes */
#define USB_EP_COUNT_LOW0                                       0x1C8
#define USB_EP_COUNT_LOW1                                       0x1D8
#define USB_EP_COUNT_LOW2                                       0x1E8
#define USB_EP_COUNT_LOW3                                       0x1F8
#define USB_EP_COUNT_LOW4                                       0x208
#define USB_EP_COUNT_LOW5                                       0x218
#define USB_EP_COUNT_LOW6                                       0x228
#define USB_EP_COUNT_LOW7                                       0x238
#define USB_EP_COUNT_LOW8                                       0x248
#define USB_EP_COUNT_LOW9                                       0x258
#define USB_EP_COUNT_LOW10                                      0x268
#define USB_EP_COUNT_LOW11                                      0x278
#define USB_EP_COUNT_LOW_VALUE                                  (0xFF << 0)      // Byte count bits 7:0
#define USB_EP_COUNT_LOW_VALUE_SHIFT                            0

/* Endpoint FIFO Byte Count High Register */
#define USB_EP_COUNT_HIGH0                                      0x1CC
#define USB_EP_COUNT_HIGH1                                      0x1DC
#define USB_EP_COUNT_HIGH2                                      0x1EC
#define USB_EP_COUNT_HIGH3                                      0x1FC
#define USB_EP_COUNT_HIGH4                                      0x20C
#define USB_EP_COUNT_HIGH5                                      0x21C
#define USB_EP_COUNT_HIGH6                                      0x22C
#define USB_EP_COUNT_HIGH7                                      0x23C
#define USB_EP_COUNT_HIGH8                                      0x24C
#define USB_EP_COUNT_HIGH9                                      0x25C
#define USB_EP_COUNT_HIGH10                                     0x26C
#define USB_EP_COUNT_HIGH11                                     0x27C
#define USB_EP_COUNT_HIGH_VALUE                                 (0x7 << 0)       // Byte count bits 10:8
#define USB_EP_COUNT_HIGH_VALUE_SHIFT                           0
#define USB_EP_COUNT_HIGH_ARMED                                 (1 << 3)         // OUT FIFO armed
#define USB_EP_COUNT_HIGH_ARMED_SHIFT                           3
#define USB_EP_COUNT_HIGH_LOW_LEVEL                             (1 << 4)         // FIFO used <= 1/4
#define USB_EP_COUNT_HIGH_LOW_LEVEL_SHIFT                       4
#define USB_EP_COUNT_HIGH_HIGH_LEVEL                            (1 << 5)         // FIFO used >= 3/4
#define USB_EP_COUNT_HIGH_HIGH_LEVEL_SHIFT                      5
#define USB_EP_COUNT_HIGH_EMPTY                                 (1 << 6)         // FIFO holds no data
#define USB_EP_COUNT_HIGH_EMPTY_SHIFT                           6
#define USB_EP_COUNT_HIGH_FULL                                  (1 << 7)         // FIFO has no free space
#define USB_EP_COUNT_HIGH_FULL_SHIFT                            7

/* USB PHY Control and Status Register */
#define USB_PHY_CONTROL                                         0x2FC
#define USB_PHY_CONTROL_SUSPEND                                 (1 << 0)         // Bus idle for 3 ms (read-only)
#define USB_PHY_CONTROL_SUSPEND_SHIFT                           0
#define USB_PHY_CONTROL_WAKEUP_STARTED                          (1 << 1)         // Set when remote wakeup K starts (sticky)
#define USB_PHY_CONTROL_WAKEUP_STARTED_SHIFT                    1
#define USB_PHY_CONTROL_LINE_STATE                              (0x3 << 2)       // Received bus state (read-only)
#define USB_PHY_CONTROL_LINE_STATE_SHIFT                        2
#define USB_PHY_CONTROL_LINE_STATE_SE0                          0x0
#define USB_PHY_CONTROL_LINE_STATE_J                            0x4
#define USB_PHY_CONTROL_LINE_STATE_K                            0x8
#define USB_PHY_CONTROL_RESUME                                  (1 << 5)         // Drive remote wakeup K after 5 ms of bus idle
#define USB_PHY_CONTROL_RESUME_SHIFT                            5

/* Endpoint FIFO Start Register, endpoints 0-10 */
#define USB_EP_FIFO_START0                                      0x300
#define USB_EP_FIFO_START1                                      0x308
#define USB_EP_FIFO_START2                                      0x310
#define USB_EP_FIFO_START3                                      0x318
#define USB_EP_FIFO_START4                                      0x320
#define USB_EP_FIFO_START5                                      0x328
#define USB_EP_FIFO_START6                                      0x330
#define USB_EP_FIFO_START7                                      0x338
#define USB_EP_FIFO_START8                                      0x340
#define USB_EP_FIFO_START9                                      0x348
#define USB_EP_FIFO_START10                                     0x350
#define USB_EP_FIFO_START_START                                 (0xFF << 0)      // FIFO start in buffer RAM
#define USB_EP_FIFO_START_START_SHIFT                           0

/* Endpoint FIFO Size Register, endpoints 0-10 */
#define USB_EP_FIFO_SIZE0                                       0x304
#define USB_EP_FIFO_SIZE1                                       0x30C
#define USB_EP_FIFO_SIZE2                                       0x314
#define USB_EP_FIFO_SIZE3                                       0x31C
#define USB_EP_FIFO_SIZE4                                       0x324
#define USB_EP_FIFO_SIZE5                                       0x32C
#define USB_EP_FIFO_SIZE6                                       0x334
#define USB_EP_FIFO_SIZE7                                       0x33C
#define USB_EP_FIFO_SIZE8                                       0x344
#define USB_EP_FIFO_SIZE9                                       0x34C
#define USB_EP_FIFO_SIZE10                                      0x354
#define USB_EP_FIFO_SIZE_SIZE                                   (0x7 << 4)       // FIFO size 16 << SIZE bytes; 0 = no FIFO
#define USB_EP_FIFO_SIZE_SIZE_SHIFT                             4

/* DMA request thresholds in FIFO bytes for EP1/EP2 and EP3/EP4 */
#define USB_DMA_THRESHOLD0                                      0x3C4
#define USB_DMA_THRESHOLD1                                      0x3C8
#define USB_DMA_THRESHOLD_IN                                    (0x7 << 0)       // Min free
#define USB_DMA_THRESHOLD_IN_SHIFT                              0
#define USB_DMA_THRESHOLD_IN_DISABLED                           0x0
#define USB_DMA_THRESHOLD_IN_BYTES_1                            0x1
#define USB_DMA_THRESHOLD_IN_BYTES_2                            0x2
#define USB_DMA_THRESHOLD_IN_BYTES_4                            0x3
#define USB_DMA_THRESHOLD_IN_BYTES_8                            0x4
#define USB_DMA_THRESHOLD_IN_BYTES_16                           0x5
#define USB_DMA_THRESHOLD_IN_BYTES_32                           0x6
#define USB_DMA_THRESHOLD_IN_BYTES_64                           0x7
#define USB_DMA_THRESHOLD_OUT                                   (0x7 << 4)       // Min used
#define USB_DMA_THRESHOLD_OUT_SHIFT                             4
#define USB_DMA_THRESHOLD_OUT_DISABLED                          0x0
#define USB_DMA_THRESHOLD_OUT_BYTES_1                           0x10
#define USB_DMA_THRESHOLD_OUT_BYTES_2                           0x20
#define USB_DMA_THRESHOLD_OUT_BYTES_4                           0x30
#define USB_DMA_THRESHOLD_OUT_BYTES_8                           0x40
#define USB_DMA_THRESHOLD_OUT_BYTES_16                          0x50
#define USB_DMA_THRESHOLD_OUT_BYTES_32                          0x60
#define USB_DMA_THRESHOLD_OUT_BYTES_64                          0x70

/* USB Frame Number Register */
#define USB_FRAME_NUMBER                                        0x400
#define USB_FRAME_NUMBER_LOW_BITS                               (0x7F << 0)      // Frame number bits 6:0
#define USB_FRAME_NUMBER_LOW_BITS_SHIFT                         0
#define USB_FRAME_NUMBER_HIGH_BITS                              (0xF << 8)       // Frame number bits 10:7
#define USB_FRAME_NUMBER_HIGH_BITS_SHIFT                        8

/* Packed GLOBAL and EVENT Interrupt Status Register (write one to clear) */
#define USB_GLOBAL_EVENT_INT_STATUS                             0x40C
#define USB_GLOBAL_EVENT_INT_STATUS_GLOBAL                      (0xFF << 0)      // GLOBAL_INT_STATUS
#define USB_GLOBAL_EVENT_INT_STATUS_GLOBAL_SHIFT                0
#define USB_GLOBAL_EVENT_INT_STATUS_EVENT                       (0xFF << 8)      // EVENT_INT_STATUS
#define USB_GLOBAL_EVENT_INT_STATUS_EVENT_SHIFT                 8

/* Packed DMA and Endpoint FIFO Ready Status Register */
#define USB_DMA_EP_READY_INT_STATUS                             0x410
#define USB_DMA_EP_READY_INT_STATUS_DMA0                        (0xFF << 0)      // DMA0_INT_STATUS
#define USB_DMA_EP_READY_INT_STATUS_DMA0_SHIFT                  0
#define USB_DMA_EP_READY_INT_STATUS_DMA1                        (0x3 << 8)       // DMA1_INT_STATUS
#define USB_DMA_EP_READY_INT_STATUS_DMA1_SHIFT                  8
#define USB_DMA_EP_READY_INT_STATUS_EP_READY_LOW                (0xFF << 16)     // EP_READY_INT_STATUS_LOW
#define USB_DMA_EP_READY_INT_STATUS_EP_READY_LOW_SHIFT          16

/* Packed GLOBAL, EVENT and Endpoint Transfer Done Enable Register */
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE                     0x414
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_GLOBAL              (0xFF << 0)      // GLOBAL_INT_ENABLE
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_GLOBAL_SHIFT        0
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EVENT               (0xFF << 8)      // EVENT_INT_ENABLE
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EVENT_SHIFT         8
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_LOW         (0xFF << 16)     // EP_DONE_INT_ENABLE_LOW
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_LOW_SHIFT   16
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_HIGH        (0x7 << 24)      // EP_DONE_INT_ENABLE_HIGH
#define USB_GLOBAL_EVENT_EP_DONE_INT_ENABLE_EP_DONE_HIGH_SHIFT  24

/* Packed DMA and Endpoint FIFO Ready Enable Register */
#define USB_DMA_EP_READY_INT_ENABLE                             0x418
#define USB_DMA_EP_READY_INT_ENABLE_DMA0                        (0xFF << 0)      // DMA0_INT_ENABLE
#define USB_DMA_EP_READY_INT_ENABLE_DMA0_SHIFT                  0
#define USB_DMA_EP_READY_INT_ENABLE_DMA1                        (0x3 << 8)       // DMA1_INT_ENABLE
#define USB_DMA_EP_READY_INT_ENABLE_DMA1_SHIFT                  8
#define USB_DMA_EP_READY_INT_ENABLE_EP_READY_LOW                (0xFF << 16)     // EP_READY_INT_ENABLE_LOW
#define USB_DMA_EP_READY_INT_ENABLE_EP_READY_LOW_SHIFT          16
#define USB_DMA_EP_READY_INT_ENABLE_EP_READY_HIGH               (0x7 << 24)      // EP_READY_INT_ENABLE_HIGH
#define USB_DMA_EP_READY_INT_ENABLE_EP_READY_HIGH_SHIFT         24

/* Packed EP0 FIFO Byte Count Register */
#define USB_EP0_COUNT                                           0x41C
#define USB_EP0_COUNT_OUT                                       (0xFFFF << 0)    // EP_COUNT_HIGH(0) and EP_COUNT_LOW(0)
#define USB_EP0_COUNT_OUT_SHIFT                                 0
#define USB_EP0_COUNT_IN                                        (0xFFFFU << 16)  // EP_COUNT_HIGH(1) and EP_COUNT_LOW(1)
#define USB_EP0_COUNT_IN_SHIFT                                  16

/* Packed FIFO Byte Count Register, endpoints 1-10 */
#define USB_EP_COUNT0                                           0x420
#define USB_EP_COUNT1                                           0x424
#define USB_EP_COUNT2                                           0x428
#define USB_EP_COUNT3                                           0x42C
#define USB_EP_COUNT4                                           0x430
#define USB_EP_COUNT5                                           0x434
#define USB_EP_COUNT6                                           0x438
#define USB_EP_COUNT7                                           0x43C
#define USB_EP_COUNT8                                           0x440
#define USB_EP_COUNT9                                           0x444
#define USB_EP_COUNT_VALUE                                      (0xFFFF << 0)    // EP_COUNT_HIGH and EP_COUNT_LOW of the endpoint
#define USB_EP_COUNT_VALUE_SHIFT                                0

/* Clock Control Register */
#define USB_CLC                                                 0x800

/* Wrapper Configuration Register */
#define USB_CFG                                                 0x804
#define USB_CFG_PHY_ENABLE                                      (1 << 0)         // Enable the transceiver; SE0 while the core is enabled signals a bus reset
#define USB_CFG_PHY_ENABLE_SHIFT                                0
#define USB_CFG_DRIVE_ENABLE                                    (1 << 1)         // Allow the device to drive K; reads 0 and has no effect on PMB8875, which always drives K
#define USB_CFG_DRIVE_ENABLE_SHIFT                              1

/* Module Identifier Register */
#define USB_ID                                                  0x808

extern const DebugRegs ifx_usb_debug_regs;
