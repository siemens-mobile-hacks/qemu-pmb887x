#pragma once

#include "qemu/debug-regs.h"

// NAND
// NAND flash controller with hardware ECC
#define NAND_IO_SIZE                        0x00000324
#define NAND_BUFFER_BASE                    0x0
#define NAND_BUFFER0                        NAND_BUFFER_BASE
#define NAND_BUFFER(n)                      (NAND_BUFFER_BASE + ((n) * 0x4))

/* Starts an operation */
#define NAND_FLASH_CMD                      0x300
#define NAND_FLASH_CMD_OP_CMD               (0x7 << 0)                           // Operation
#define NAND_FLASH_CMD_OP_CMD_SHIFT         0
#define NAND_FLASH_CMD_OP_CMD_SOFT_RESET    0x0
#define NAND_FLASH_CMD_OP_CMD_PAGE_READ     0x1
#define NAND_FLASH_CMD_OP_CMD_FLAG_READ     0x2
#define NAND_FLASH_CMD_OP_CMD_PAGE_WRITE    0x3
#define NAND_FLASH_CMD_OP_CMD_BLOCK_ERASE   0x4
#define NAND_FLASH_CMD_OP_CMD_ID_FETCH      0x5
#define NAND_FLASH_CMD_OP_CMD_STATUS_CHECK  0x6
#define NAND_FLASH_CMD_OP_CMD_FLASH_RESET   0x7

/* Flash address */
#define NAND_FLASH_ADDR                     0x304
#define NAND_FLASH_ADDR_BYTE                (0x1FF << 0)                         // Byte in the page, for FLAG_READ
#define NAND_FLASH_ADDR_BYTE_SHIFT          0
#define NAND_FLASH_ADDR_PAGE                (0x7FFFFFU << 9)                     // Page number
#define NAND_FLASH_ADDR_PAGE_SHIFT          9

/* Controller and flash status */
#define NAND_FLASH_STATUS                   0x308
#define NAND_FLASH_STATUS_OP_FAILURE        (1 << 0)                             // The operation failed
#define NAND_FLASH_STATUS_OP_FAILURE_SHIFT  0
#define NAND_FLASH_STATUS_BUSY              (1 << 1)                             // The controller is busy
#define NAND_FLASH_STATUS_BUSY_SHIFT        1
#define NAND_FLASH_STATUS_UNK3              (1 << 3)                             // Error
#define NAND_FLASH_STATUS_UNK3_SHIFT        3
#define NAND_FLASH_STATUS_UNK7              (1 << 7)                             // Error
#define NAND_FLASH_STATUS_UNK7_SHIFT        7
#define NAND_FLASH_STATUS_DEVICE_ID         (0xFF << 15)                         // Device ID after ID_FETCH
#define NAND_FLASH_STATUS_DEVICE_ID_SHIFT   15
#define NAND_FLASH_STATUS_MAKER_ID          (0xFF << 23)                         // Manufacturer ID after ID_FETCH
#define NAND_FLASH_STATUS_MAKER_ID_SHIFT    23

/* Flash configuration */
#define NAND_FLASH_CFG                      0x31C
#define NAND_FLASH_CFG_ECC_DISABLED         (1 << 0)                             // Disables the ECC
#define NAND_FLASH_CFG_ECC_DISABLED_SHIFT   0
#define NAND_FLASH_CFG_WAIT_STATE_SEL       (0x7 << 2)                           // Flash access time: n + 2 HCLK cycles
#define NAND_FLASH_CFG_WAIT_STATE_SEL_SHIFT 2

/* Byte read by FLAG_READ */
#define NAND_FLAG_DATA                      0x320

extern const DebugRegs qcom_nand_debug_regs;
