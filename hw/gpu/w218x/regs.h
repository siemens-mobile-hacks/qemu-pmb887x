#pragma once

#include "qemu/bitops.h"
#include "qemu/debug-regs.h"

// W218X
// ATI Imageon W218x MM registers, offsets from the MM base set by REG_BASE
/* Vendor and device ID */
#define W218X_CHIP_ID                                                   0x0000
#define W218X_CHIP_ID_VENDOR_ID                                         MAKE_64BIT_MASK(0, 16)   // Marvin map; partly writable on the W2182
#define W218X_CHIP_ID_VENDOR_ID_SHIFT                                   0
#define W218X_CHIP_ID_DEVICE_ID                                         MAKE_64BIT_MASK(16, 16)  // Marvin map; partly writable on the W2182
#define W218X_CHIP_ID_DEVICE_ID_SHIFT                                   16

/* Chip revision */
#define W218X_REVISION_ID                                               0x0004
#define W218X_REVISION_ID_MINOR_REV_ID                                  MAKE_64BIT_MASK(0, 4)    // Marvin map; reads 0 after writes on the W2182
#define W218X_REVISION_ID_MINOR_REV_ID_SHIFT                            0
#define W218X_REVISION_ID_MAJOR_REV_ID                                  MAKE_64BIT_MASK(4, 4)    // Marvin map; partly writable on the W2182
#define W218X_REVISION_ID_MAJOR_REV_ID_SHIFT                            4
#define W218X_REVISION_ID_UNK8                                          MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REVISION_ID_UNK8_SHIFT                                    8

/* Channel A frame buffer wrap window */
#define W218X_WRAP_BUF_A                                                0x0008
#define W218X_WRAP_BUF_A_OFFSET_ADDR_A                                  MAKE_64BIT_MASK(0, 24)   // Window start address
#define W218X_WRAP_BUF_A_OFFSET_ADDR_A_SHIFT                            0
#define W218X_WRAP_BUF_A_BLOCK_SIZE_A                                   MAKE_64BIT_MASK(24, 3)   // Window size, 4 KiB << BLOCK_SIZE_A
#define W218X_WRAP_BUF_A_BLOCK_SIZE_A_SHIFT                             24
#define W218X_WRAP_BUF_A_UNK27                                          MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WRAP_BUF_A_UNK27_SHIFT                                    27

/* Channel B frame buffer wrap window */
#define W218X_WRAP_BUF_B                                                0x000C
#define W218X_WRAP_BUF_B_OFFSET_ADDR_B                                  MAKE_64BIT_MASK(0, 24)   // Window start address
#define W218X_WRAP_BUF_B_OFFSET_ADDR_B_SHIFT                            0
#define W218X_WRAP_BUF_B_BLOCK_SIZE_B                                   MAKE_64BIT_MASK(24, 3)   // Window size, 4 KiB << BLOCK_SIZE_B
#define W218X_WRAP_BUF_B_BLOCK_SIZE_B_SHIFT                             24
#define W218X_WRAP_BUF_B_UNK27                                          MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WRAP_BUF_B_UNK27_SHIFT                                    27

/* End of the wrap window, exclusive */
#define W218X_WRAP_TOP_DIR                                              0x0010
#define W218X_WRAP_TOP_DIR_TOP_ADDR                                     MAKE_64BIT_MASK(0, 23)   // Address bits 23:1; compared per dword
#define W218X_WRAP_TOP_DIR_TOP_ADDR_SHIFT                               0
#define W218X_WRAP_TOP_DIR_UNK23                                        MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WRAP_TOP_DIR_UNK23_SHIFT                                  23

/* Start of the wrap window; host channel x accesses it at OFFSET_ADDR_x + address modulo BLOCK_SIZE_x */
#define W218X_WRAP_START_DIR                                            0x0014
#define W218X_WRAP_START_DIR_START_ADDR                                 MAKE_64BIT_MASK(0, 23)   // Address bits 23:1
#define W218X_WRAP_START_DIR_START_ADDR_SHIFT                           0
#define W218X_WRAP_START_DIR_UNK23                                      MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WRAP_START_DIR_UNK23_SHIFT                                23

/* CPU interface control */
#define W218X_CIF_CNTL                                                  0x0018
#define W218X_CIF_CNTL_SWAP_REG                                         MAKE_64BIT_MASK(0, 2)    // Byte swap of host accesses to MM registers
#define W218X_CIF_CNTL_SWAP_REG_SHIFT                                   0
#define W218X_CIF_CNTL_SWAP_FBUF_1                                      MAKE_64BIT_MASK(2, 2)    // Byte swap of host accesses to the SRAM
#define W218X_CIF_CNTL_SWAP_FBUF_1_SHIFT                                2
#define W218X_CIF_CNTL_SWAP_FBUF_2                                      MAKE_64BIT_MASK(4, 2)    // Byte swap control 2; leaves SRAM accesses unchanged
#define W218X_CIF_CNTL_SWAP_FBUF_2_SHIFT                                4
#define W218X_CIF_CNTL_SWAP_FBUF_3                                      MAKE_64BIT_MASK(6, 2)    // Byte swap control 3; leaves SRAM accesses unchanged
#define W218X_CIF_CNTL_SWAP_FBUF_3_SHIFT                                6
#define W218X_CIF_CNTL_PMI_INT_DISABLE                                  BIT(8)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_PMI_INT_DISABLE_SHIFT                            8
#define W218X_CIF_CNTL_PMI_SCHMEN_DISABLE                               BIT(9)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_PMI_SCHMEN_DISABLE_SHIFT                         9
#define W218X_CIF_CNTL_INTB_OE                                          BIT(10)                  // Drive the MM_INT0 interrupt pin
#define W218X_CIF_CNTL_INTB_OE_SHIFT                                    10
#define W218X_CIF_CNTL_EN_WAIT_TO_COMPENSATE_DQ_PROP_DLY                BIT(11)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_WAIT_TO_COMPENSATE_DQ_PROP_DLY_SHIFT          11
#define W218X_CIF_CNTL_COMPENSATE_WAIT_RD_SIZE                          MAKE_64BIT_MASK(12, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_COMPENSATE_WAIT_RD_SIZE_SHIFT                    12
#define W218X_CIF_CNTL_WAIT_ASSERTED_TIMEOUT_VAL                        MAKE_64BIT_MASK(14, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_WAIT_ASSERTED_TIMEOUT_VAL_SHIFT                  14
#define W218X_CIF_CNTL_WAIT_MASKED_VAL                                  MAKE_64BIT_MASK(16, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_WAIT_MASKED_VAL_SHIFT                            16
#define W218X_CIF_CNTL_EN_WAIT_TIMEOUT                                  BIT(18)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_WAIT_TIMEOUT_SHIFT                            18
#define W218X_CIF_CNTL_EN_ONE_CLK_SETUP_BEFORE_WAIT                     BIT(19)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_ONE_CLK_SETUP_BEFORE_WAIT_SHIFT               19
#define W218X_CIF_CNTL_INTERRUPT_ACTIVE_HIGH                            BIT(20)                  // A pending interrupt drives the pin high instead of low; the idle pin is released without CIF_WRITE_DBG.INT0_ALWAYS_DRIVEN (ati-irq)
#define W218X_CIF_CNTL_INTERRUPT_ACTIVE_HIGH_SHIFT                      20
#define W218X_CIF_CNTL_EN_OVERWRITE_STRAPS                              BIT(21)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_OVERWRITE_STRAPS_SHIFT                        21
#define W218X_CIF_CNTL_STRAP_WAIT_ACTIVE_HI                             BIT(22)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_STRAP_WAIT_ACTIVE_HI_SHIFT                       22
#define W218X_CIF_CNTL_LAT_BUSY_COUNT                                   MAKE_64BIT_MASK(23, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_LAT_BUSY_COUNT_SHIFT                             23
#define W218X_CIF_CNTL_LAT_RD_PM4_SCLK_BUSY                             BIT(25)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_LAT_RD_PM4_SCLK_BUSY_SHIFT                       25
#define W218X_CIF_CNTL_DIS_SYSTEM_BITS                                  BIT(26)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DIS_SYSTEM_BITS_SHIFT                            26
#define W218X_CIF_CNTL_DIS_MR                                           BIT(27)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DIS_MR_SHIFT                                     27
#define W218X_CIF_CNTL_ENDIANESS_BOUNDARY_IN_16BIT                      MAKE_64BIT_MASK(28, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_ENDIANESS_BOUNDARY_IN_16BIT_SHIFT                28
#define W218X_CIF_CNTL_EN_BYPASS_FBUF_READ_REQ                          BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_BYPASS_FBUF_READ_REQ_SHIFT                    30
#define W218X_CIF_CNTL_EN_MASK_WRITE_OP_DURING_SUSPEND                  BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_EN_MASK_WRITE_OP_DURING_SUSPEND_SHIFT            31

/* Base of the configuration registers in the MM space */
#define W218X_CFGREG_BASE                                               0x001C
#define W218X_CFGREG_BASE_CFGREG_BASE                                   MAKE_64BIT_MASK(0, 24)   // Marvin map; writable on the W2182
#define W218X_CFGREG_BASE_CFGREG_BASE_SHIFT                             0
#define W218X_CFGREG_BASE_UNK24                                         MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CFGREG_BASE_UNK24_SHIFT                                   24

/* CPU interface pad control */
#define W218X_CIF_IO                                                    0x0020
#define W218X_CIF_IO_DQ_SRP                                             BIT(0)                   // Marvin map; writable on the W2182
#define W218X_CIF_IO_DQ_SRP_SHIFT                                       0
#define W218X_CIF_IO_DQ_SRN                                             BIT(1)                   // Marvin map; writable on the W2182
#define W218X_CIF_IO_DQ_SRN_SHIFT                                       1
#define W218X_CIF_IO_DQ_SP                                              MAKE_64BIT_MASK(2, 4)    // Marvin map; writable on the W2182
#define W218X_CIF_IO_DQ_SP_SHIFT                                        2
#define W218X_CIF_IO_DQ_SN                                              MAKE_64BIT_MASK(6, 4)    // Marvin map; writable on the W2182
#define W218X_CIF_IO_DQ_SN_SHIFT                                        6
#define W218X_CIF_IO_WAITB_SRP                                          BIT(10)                  // Marvin map; writable on the W2182
#define W218X_CIF_IO_WAITB_SRP_SHIFT                                    10
#define W218X_CIF_IO_WAITB_SRN                                          BIT(11)                  // Marvin map; writable on the W2182
#define W218X_CIF_IO_WAITB_SRN_SHIFT                                    11
#define W218X_CIF_IO_WAITB_SP                                           MAKE_64BIT_MASK(12, 4)   // Marvin map; writable on the W2182
#define W218X_CIF_IO_WAITB_SP_SHIFT                                     12
#define W218X_CIF_IO_WAITB_SN                                           MAKE_64BIT_MASK(16, 4)   // Marvin map; writable on the W2182
#define W218X_CIF_IO_WAITB_SN_SHIFT                                     16
#define W218X_CIF_IO_INTB_SRP                                           BIT(20)                  // INTB pad slew-rate control, positive edge (Marvin map)
#define W218X_CIF_IO_INTB_SRP_SHIFT                                     20
#define W218X_CIF_IO_INTB_SRN                                           BIT(21)                  // Marvin map; writable on the W2182
#define W218X_CIF_IO_INTB_SRN_SHIFT                                     21
#define W218X_CIF_IO_INTB_SP                                            MAKE_64BIT_MASK(22, 4)   // Marvin map; writable on the W2182
#define W218X_CIF_IO_INTB_SP_SHIFT                                      22
#define W218X_CIF_IO_INTB_SN                                            MAKE_64BIT_MASK(26, 4)   // Marvin map; writable on the W2182
#define W218X_CIF_IO_INTB_SN_SHIFT                                      26
#define W218X_CIF_IO_EN_INTB_PD                                         BIT(30)                  // Pull the released MM_INT0 pin down, only with INTERRUPT_ACTIVE_HIGH (ati-irq)
#define W218X_CIF_IO_EN_INTB_PD_SHIFT                                   30
#define W218X_CIF_IO_DIS_IO_PD_CNTL                                     BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CIF_IO_DIS_IO_PD_CNTL_SHIFT                               31

/* CPU interface read path debug and tuning */
#define W218X_CIF_READ_DBG                                              0x0024
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_1_0                    MAKE_64BIT_MASK(0, 2)    // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_1_0_SHIFT              0
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_2                      BIT(2)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_2_SHIFT                2
#define W218X_CIF_READ_DBG_RST_RD_BURST_ID                              BIT(3)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_RST_RD_BURST_ID_SHIFT                        3
#define W218X_CIF_READ_DBG_DIS_RD_BURST_ID                              BIT(4)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_RD_BURST_ID_SHIFT                        4
#define W218X_CIF_READ_DBG_EN_BLOCK_RD_WHEN_PACKER_IS_NOT_EMP           BIT(5)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_EN_BLOCK_RD_WHEN_PACKER_IS_NOT_EMP_SHIFT     5
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_6                      BIT(6)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_6_SHIFT                6
#define W218X_CIF_READ_DBG_RBBM_CHRNCY_DIS                              BIT(7)                   // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_RBBM_CHRNCY_DIS_SHIFT                        7
#define W218X_CIF_READ_DBG_RBBM_RD_AFTER_WR_LAT                         MAKE_64BIT_MASK(8, 2)    // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_RBBM_RD_AFTER_WR_LAT_SHIFT                   8
#define W218X_CIF_READ_DBG_DIS_BE_DURING_RD                             BIT(10)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_BE_DURING_RD_SHIFT                       10
#define W218X_CIF_READ_DBG_ONE_CLK_INVALIDATE_PULSE                     BIT(11)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_ONE_CLK_INVALIDATE_PULSE_SHIFT               11
#define W218X_CIF_READ_DBG_EN_CHNL_PRIORITY                             BIT(12)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_EN_CHNL_PRIORITY_SHIFT                       12
#define W218X_CIF_READ_DBG_RST_READ_PATH_A_PLS                          BIT(13)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_RST_READ_PATH_A_PLS_SHIFT                    13
#define W218X_CIF_READ_DBG_RST_READ_PATH_B_PLS                          BIT(14)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_RST_READ_PATH_B_PLS_SHIFT                    14
#define W218X_CIF_READ_DBG_DIS_REG_RD_FETCH_TRIG                        BIT(15)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_REG_RD_FETCH_TRIG_SHIFT                  15
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_16                     BIT(16)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_16_SHIFT               16
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_17                     BIT(17)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CIF_READ_DBG_REZERVED_17_SHIFT               17
#define W218X_CIF_READ_DBG_DIS_DIR_WRAP                                 BIT(18)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_DIR_WRAP_SHIFT                           18
#define W218X_CIF_READ_DBG_DIS_RING_BUF_TO_FORCE_DEC                    BIT(19)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_RING_BUF_TO_FORCE_DEC_SHIFT              19
#define W218X_CIF_READ_DBG_DIS_ADDR_COMP_IN_DIRMODE                     BIT(20)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_ADDR_COMP_IN_DIRMODE_SHIFT               20
#define W218X_CIF_READ_DBG_CLR_W                                        BIT(21)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_CLR_W_SHIFT                                  21
#define W218X_CIF_READ_DBG_ERR_RD_TAG_IS_3                              BIT(22)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_READ_DBG_ERR_RD_TAG_IS_3_SHIFT                        22
#define W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_A                          BIT(23)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_A_SHIFT                    23
#define W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_B                          BIT(24)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_READ_DBG_ERR_LOAD_WHEN_FUL_B_SHIFT                    24
#define W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYLE                           BIT(25)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYLE_SHIFT                     25
#define W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYCLE_INVAL_CNTL               BIT(26)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_UNTRIG_RD_CYCLE_INVAL_CNTL_SHIFT         26
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_ADDR              BIT(27)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_ADDR_SHIFT        27
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_UPPER_BYTE                  BIT(28)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_UPPER_BYTE_SHIFT            28
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_DATA              BIT(29)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_WR_TO_IND_DATA_SHIFT        29
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_DW_ADDR_CHANGED             BIT(30)                  // 1: a read that puts another dword into the read buffer of the last one (even or odd dwords) is never answered, and neither is any later read (ati-control-bits)
#define W218X_CIF_READ_DBG_EN_INVALIDATE_BY_DW_ADDR_CHANGED_SHIFT       30
#define W218X_CIF_READ_DBG_DIS_WAIT_INVALIDATE_COND                     BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CIF_READ_DBG_DIS_WAIT_INVALIDATE_COND_SHIFT               31

/* CPU interface write path debug and tuning; all ones at once cut the host off, single bits do not (ati-reg-probe-bits) */
#define W218X_CIF_WRITE_DBG                                             0x0028
#define W218X_CIF_WRITE_DBG_PACKER_TIMEOUT_COUNT                        MAKE_64BIT_MASK(0, 2)    // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_PACKER_TIMEOUT_COUNT_SHIFT                  0
#define W218X_CIF_WRITE_DBG_EN_UPPER_LOAD_COND                          BIT(2)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_UPPER_LOAD_COND_SHIFT                    2
#define W218X_CIF_WRITE_DBG_EN_CHNL_CHANGE_COND                         BIT(3)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_CHNL_CHANGE_COND_SHIFT                   3
#define W218X_CIF_WRITE_DBG_DIS_ADDR_COMP_COND                          BIT(4)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_ADDR_COMP_COND_SHIFT                    4
#define W218X_CIF_WRITE_DBG_DIS_LOAD_SAME_BYTE_ADDR_COND                BIT(5)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_LOAD_SAME_BYTE_ADDR_COND_SHIFT          5
#define W218X_CIF_WRITE_DBG_DIS_TIMEOUT_COND                            BIT(6)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_TIMEOUT_COND_SHIFT                      6
#define W218X_CIF_WRITE_DBG_DIS_TIMEOUT_DURING_RBBM                     BIT(7)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_TIMEOUT_DURING_RBBM_SHIFT               7
#define W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_DURING_RBBM_TIMEOUT          BIT(8)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_DURING_RBBM_TIMEOUT_SHIFT    8
#define W218X_CIF_WRITE_DBG_EN_DWORD_SPLIT_TO_RBBM                      BIT(9)                   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_DWORD_SPLIT_TO_RBBM_SHIFT                9
#define W218X_CIF_WRITE_DBG_EN_DUMMY_VAL                                BIT(10)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_DUMMY_VAL_SHIFT                          10
#define W218X_CIF_WRITE_DBG_DUMMY_VAL_SEL                               BIT(11)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DUMMY_VAL_SEL_SHIFT                         11
#define W218X_CIF_WRITE_DBG_MASK_PM4_WRPTR_DEC                          BIT(12)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_MASK_PM4_WRPTR_DEC_SHIFT                    12
#define W218X_CIF_WRITE_DBG_DIS_MC_CLEAN_COND                           BIT(13)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_MC_CLEAN_COND_SHIFT                     13
#define W218X_CIF_WRITE_DBG_ERR_TWO_REQI_DURING_FUL                     BIT(14)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_WRITE_DBG_ERR_TWO_REQI_DURING_FUL_SHIFT               14
#define W218X_CIF_WRITE_DBG_ERR_LOAD_DURING_WR_BUF_FULL                 BIT(15)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_WRITE_DBG_ERR_LOAD_DURING_WR_BUF_FULL_SHIFT           15
#define W218X_CIF_WRITE_DBG_ERR_GLOBAL                                  BIT(16)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_WRITE_DBG_ERR_GLOBAL_SHIFT                            16
#define W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_LOAD                          BIT(17)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_LOAD_SHIFT                    17
#define W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_PATH                          BIT(18)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_EN_WR_BUF_DBG_PATH_SHIFT                    18
#define W218X_CIF_WRITE_DBG_SEL_WR_BUF_BYTE                             MAKE_64BIT_MASK(19, 3)   // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_SEL_WR_BUF_BYTE_SHIFT                       19
#define W218X_CIF_WRITE_DBG_DIS_RD_FLUSH_WR                             BIT(22)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_RD_FLUSH_WR_SHIFT                       22
#define W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_COND                         BIT(23)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_PACKER_FUL_COND_SHIFT                   23
#define W218X_CIF_WRITE_DBG_DIS_INVALIDATE_BY_OPS_CHNL                  BIT(24)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_INVALIDATE_BY_OPS_CHNL_SHIFT            24
#define W218X_CIF_WRITE_DBG_CIF_SPARE_2                                 BIT(25)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_CIF_SPARE_2_SHIFT                           25
#define W218X_CIF_WRITE_DBG_DIS_PC_FLPEN                                BIT(26)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_DIS_PC_FLPEN_SHIFT                          26
#define W218X_CIF_WRITE_DBG_CIF_WRITE_DBG_REZERVED_27                   BIT(27)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_CIF_WRITE_DBG_REZERVED_27_SHIFT             27
#define W218X_CIF_WRITE_DBG_INT0_ALWAYS_DRIVEN                          BIT(28)                  // The idle MM_INT0 pin is driven to its inactive level instead of released, while INTB_OE is set (ati-irq)
#define W218X_CIF_WRITE_DBG_INT0_ALWAYS_DRIVEN_SHIFT                    28
#define W218X_CIF_WRITE_DBG_INT1_ALWAYS_DRIVEN                          BIT(29)                  // The same for MM_INT1 and INT1_OE (ati-irq)
#define W218X_CIF_WRITE_DBG_INT1_ALWAYS_DRIVEN_SHIFT                    29
#define W218X_CIF_WRITE_DBG_CIF_SPARE_3                                 BIT(30)                  // Upper bit of the Marvin field CIF_SPARE_3; writable on the W2182
#define W218X_CIF_WRITE_DBG_CIF_SPARE_3_SHIFT                           30
#define W218X_CIF_WRITE_DBG_MUX_DBG_BUS                                 BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CIF_WRITE_DBG_MUX_DBG_BUS_SHIFT                           31

/* Quad SPI control 1; the power init clears WAKEUP_SELECT; writing 1 to bit 17 cuts the host off the chip (ati-reg-probe-bits) */
#define W218X_QSPI_CONTROL_1                                            0x002C
#define W218X_QSPI_CONTROL_1_MSBFE                                      BIT(0)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_MSBFE_SHIFT                                0
#define W218X_QSPI_CONTROL_1_UNK1                                       BIT(1)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_1_UNK1_SHIFT                                 1
#define W218X_QSPI_CONTROL_1_CPHA                                       BIT(2)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_CPHA_SHIFT                                 2
#define W218X_QSPI_CONTROL_1_CPOL                                       BIT(3)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_CPOL_SHIFT                                 3
#define W218X_QSPI_CONTROL_1_SPOL                                       BIT(4)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_SPOL_SHIFT                                 4
#define W218X_QSPI_CONTROL_1_UNK5                                       BIT(5)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_1_UNK5_SHIFT                                 5
#define W218X_QSPI_CONTROL_1_SPE                                        BIT(6)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_SPE_SHIFT                                  6
#define W218X_QSPI_CONTROL_1_UNK7                                       BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_1_UNK7_SHIFT                                 7
#define W218X_QSPI_CONTROL_1_ABORT_DELAY                                MAKE_64BIT_MASK(8, 8)    // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_ABORT_DELAY_SHIFT                          8
#define W218X_QSPI_CONTROL_1_WAKEUP_SELECT                              BIT(16)                  // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_1_WAKEUP_SELECT_SHIFT                        16
#define W218X_QSPI_CONTROL_1_QSPI_SPARE_1                               MAKE_64BIT_MASK(17, 4)   // Marvin map; writing 1 to bit 17 cuts the host off on the W2182
#define W218X_QSPI_CONTROL_1_QSPI_SPARE_1_SHIFT                         17
#define W218X_QSPI_CONTROL_1_UNK21                                      MAKE_64BIT_MASK(21, 3)   // Writable, reset 0x0
#define W218X_QSPI_CONTROL_1_UNK21_SHIFT                                21
#define W218X_QSPI_CONTROL_1_UNK24                                      MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_1_UNK24_SHIFT                                24

/* Quad SPI control 2 */
#define W218X_QSPI_CONTROL_2                                            0x0030
#define W218X_QSPI_CONTROL_2_SPCO                                       BIT(0)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_SPCO_SHIFT                                 0
#define W218X_QSPI_CONTROL_2_UNK1                                       BIT(1)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_2_UNK1_SHIFT                                 1
#define W218X_QSPI_CONTROL_2_BIDIROE                                    BIT(2)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_BIDIROE_SHIFT                              2
#define W218X_QSPI_CONTROL_2_MODFEN                                     BIT(3)                   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_MODFEN_SHIFT                               3
#define W218X_QSPI_CONTROL_2_WRITE_LATENCY                              MAKE_64BIT_MASK(4, 3)    // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_WRITE_LATENCY_SHIFT                        4
#define W218X_QSPI_CONTROL_2_UNK7                                       BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_2_UNK7_SHIFT                                 7
#define W218X_QSPI_CONTROL_2_READ_LATENCY                               MAKE_64BIT_MASK(8, 3)    // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_READ_LATENCY_SHIFT                         8
#define W218X_QSPI_CONTROL_2_QSPI_SPARE_2                               MAKE_64BIT_MASK(11, 5)   // Marvin map; writable on the W2182
#define W218X_QSPI_CONTROL_2_QSPI_SPARE_2_SHIFT                         11
#define W218X_QSPI_CONTROL_2_UNK16                                      MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_CONTROL_2_UNK16_SHIFT                                16

/* Quad SPI status */
#define W218X_QSPI_STATUS                                               0x0034
#define W218X_QSPI_STATUS_BUSY                                          BIT(0)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_QSPI_STATUS_BUSY_SHIFT                                    0
#define W218X_QSPI_STATUS_UNK1                                          MAKE_64BIT_MASK(1, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_STATUS_UNK1_SHIFT                                    1
#define W218X_QSPI_STATUS_FORMAT_ERROR                                  BIT(3)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_QSPI_STATUS_FORMAT_ERROR_SHIFT                            3
#define W218X_QSPI_STATUS_FORMAT_ERROR_EN                               BIT(4)                   // Marvin map; writable on the W2182
#define W218X_QSPI_STATUS_FORMAT_ERROR_EN_SHIFT                         4
#define W218X_QSPI_STATUS_UNK5                                          MAKE_64BIT_MASK(5, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_STATUS_UNK5_SHIFT                                    5
#define W218X_QSPI_STATUS_READ_FAILURE                                  BIT(8)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_QSPI_STATUS_READ_FAILURE_SHIFT                            8
#define W218X_QSPI_STATUS_READ_FAILURE_EN                               BIT(9)                   // Marvin map; writable on the W2182
#define W218X_QSPI_STATUS_READ_FAILURE_EN_SHIFT                         9
#define W218X_QSPI_STATUS_WRITE_FAILURE                                 BIT(10)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_QSPI_STATUS_WRITE_FAILURE_SHIFT                           10
#define W218X_QSPI_STATUS_WRITE_FAILURE_EN                              BIT(11)                  // Marvin map; writable on the W2182
#define W218X_QSPI_STATUS_WRITE_FAILURE_EN_SHIFT                        11
#define W218X_QSPI_STATUS_UNK12                                         MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_QSPI_STATUS_UNK12_SHIFT                                   12

/* Quad SPI debug */
#define W218X_QSPI_DEBUG                                                0x0038
#define W218X_QSPI_DEBUG_QSPI_DEBUG                                     MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_QSPI_DEBUG_QSPI_DEBUG_SHIFT                               0

/* CPU interface debug control; no single bit stops a block (ati-control-bits) */
#define W218X_CIF_CNTL_DBG                                              0x003C
#define W218X_CIF_CNTL_DBG_UNK0                                         BIT(0)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CIF_CNTL_DBG_UNK0_SHIFT                                   0
#define W218X_CIF_CNTL_DBG_DIS_SUSTAIN_DWORD_ADDR                       BIT(1)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_SUSTAIN_DWORD_ADDR_SHIFT                 1
#define W218X_CIF_CNTL_DBG_EN_SW_CLR_SUSTAIN_BIT                        BIT(2)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_SW_CLR_SUSTAIN_BIT_SHIFT                  2
#define W218X_CIF_CNTL_DBG_DIS_RECTANGLE_ACCEESS                        BIT(3)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_RECTANGLE_ACCEESS_SHIFT                  3
#define W218X_CIF_CNTL_DBG_EN_SW_CLR_RECTANGLE_ACCESS                   BIT(4)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_SW_CLR_RECTANGLE_ACCESS_SHIFT             4
#define W218X_CIF_CNTL_DBG_EN_INT_TO_RST_PENDING_ACCESS                 BIT(5)                   // Marvin map; an interrupt between two halfword writes loses nothing with or without it (ati-control-bits)
#define W218X_CIF_CNTL_DBG_EN_INT_TO_RST_PENDING_ACCESS_SHIFT           5
#define W218X_CIF_CNTL_DBG_DIS_DW_ACCESS_TO_IND_ADDR                    BIT(6)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_DW_ACCESS_TO_IND_ADDR_SHIFT              6
#define W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE                            BIT(7)                   // 0: the chip counts the dwords that the host writes into the ring, CP_RB_WPTR follows the count and ignores register writes; 1 clears the count (ati-cp-registers); reset 1
#define W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE_SHIFT                      7
#define W218X_CIF_CNTL_DBG_DIS_ADDR_COMP_PM4_SW_UPDATE                  BIT(8)                   // With DIS_PM4_HW_UPDATE 0: a register write sets CP_RB_WPTR until the next ring write (ati-cp-registers)
#define W218X_CIF_CNTL_DBG_DIS_ADDR_COMP_PM4_SW_UPDATE_SHIFT            8
#define W218X_CIF_CNTL_DBG_DIS_SEL_BE_FOR_CHNL_B                        BIT(9)                   // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_SEL_BE_FOR_CHNL_B_SHIFT                  9
#define W218X_CIF_CNTL_DBG_DIS_RBBM_POLL_TO_WAIT_FOR_RRTS               BIT(10)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_RBBM_POLL_TO_WAIT_FOR_RRTS_SHIFT         10
#define W218X_CIF_CNTL_DBG_EN_INT_TO_RST_INDIRECT_MODES                 BIT(11)                  // An enabled interrupt that becomes pending resets BAM 2 to 6 and their configuration bits (ati-bus-modes)
#define W218X_CIF_CNTL_DBG_EN_INT_TO_RST_INDIRECT_MODES_SHIFT           11
#define W218X_CIF_CNTL_DBG_DIS_BYTE_WRITE_MODE_TO_CANCEL_SWAPPING       BIT(12)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_BYTE_WRITE_MODE_TO_CANCEL_SWAPPING_SHIFT 12
#define W218X_CIF_CNTL_DBG_DIS_BIG_ENDIAN_INVALID_BYTE                  BIT(13)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_BIG_ENDIAN_INVALID_BYTE_SHIFT            13
#define W218X_CIF_CNTL_DBG_DIS_WAIT_PAD                                 BIT(14)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_WAIT_PAD_SHIFT                           14
#define W218X_CIF_CNTL_DBG_DIS_BE_IO                                    BIT(15)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_BE_IO_SHIFT                              15
#define W218X_CIF_CNTL_DBG_MASK_DIS_WAITB_BIT                           BIT(16)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_MASK_DIS_WAITB_BIT_SHIFT                     16
#define W218X_CIF_CNTL_DBG_DIS_PF_DURING_RECTANGLE_RD                   BIT(17)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_PF_DURING_RECTANGLE_RD_SHIFT             17
#define W218X_CIF_CNTL_DBG_EN_BYTE_ACCESS_DURING_RECTANGLE              BIT(18)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_BYTE_ACCESS_DURING_RECTANGLE_SHIFT        18
#define W218X_CIF_CNTL_DBG_EN_LT_ENDIAN_DW_ACCESS_TO_IND_ADDR           BIT(19)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_LT_ENDIAN_DW_ACCESS_TO_IND_ADDR_SHIFT     19
#define W218X_CIF_CNTL_DBG_UNK20                                        BIT(20)                  // Writable, reset 0
#define W218X_CIF_CNTL_DBG_UNK20_SHIFT                                  20
#define W218X_CIF_CNTL_DBG_INT1_OE                                      BIT(21)                  // Drive the MM_INT1 pin (ati_initialize_interrupt_manager, srmintmgr.cpp)
#define W218X_CIF_CNTL_DBG_INT1_OE_SHIFT                                21
#define W218X_CIF_CNTL_DBG_EN_INT1_PD                                   BIT(22)                  // Pull the released MM_INT1 pin down, only with INT1_ACTIVE_HIGH (ati-irq)
#define W218X_CIF_CNTL_DBG_EN_INT1_PD_SHIFT                             22
#define W218X_CIF_CNTL_DBG_INT1_ACTIVE_HIGH                             BIT(23)                  // MM_INT1 active high; the OEM polarity of CIF_CNTL.INTERRUPT_ACTIVE_HIGH
#define W218X_CIF_CNTL_DBG_INT1_ACTIVE_HIGH_SHIFT                       23
#define W218X_CIF_CNTL_DBG_UNK24                                        BIT(24)                  // Writable, reset 0
#define W218X_CIF_CNTL_DBG_UNK24_SHIFT                                  24
#define W218X_CIF_CNTL_DBG_DIS_WAITB_IN_4BIT                            BIT(25)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_WAITB_IN_4BIT_SHIFT                      25
#define W218X_CIF_CNTL_DBG_EN_RETRY_INTERRUPT                           BIT(26)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_RETRY_INTERRUPT_SHIFT                     26
#define W218X_CIF_CNTL_DBG_DIS_QSPI_READ_CFGREGS                        BIT(27)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_QSPI_READ_CFGREGS_SHIFT                  27
#define W218X_CIF_CNTL_DBG_DIS_SDBUF0_DEC_FOR_QSPI                      BIT(28)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_DIS_SDBUF0_DEC_FOR_QSPI_SHIFT                28
#define W218X_CIF_CNTL_DBG_EN_READ_CACHE                                BIT(29)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_READ_CACHE_SHIFT                          29
#define W218X_CIF_CNTL_DBG_EN_SWAP_PARAM_DURING_PACK                    BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_EN_SWAP_PARAM_DURING_PACK_SHIFT              30
#define W218X_CIF_CNTL_DBG_CIF_SPARE_5                                  BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CIF_CNTL_DBG_CIF_SPARE_5_SHIFT                            31

/* CPU interface prefetch control and rectangle access parameters */
#define W218X_CIF_PF_CNTL                                               0x0040
#define W218X_CIF_PF_CNTL_RECTANGLE_PITCH                               MAKE_64BIT_MASK(0, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_RECTANGLE_PITCH_SHIFT                         0
#define W218X_CIF_PF_CNTL_RECTANGLE_LENGTH                              MAKE_64BIT_MASK(8, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_RECTANGLE_LENGTH_SHIFT                        8
#define W218X_CIF_PF_CNTL_DIS_UPPER_BYTE_TO_RST_READ_PATH               BIT(16)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_DIS_UPPER_BYTE_TO_RST_READ_PATH_SHIFT         16
#define W218X_CIF_PF_CNTL_DIS_PRE_FETCH_MODE_INVAL                      BIT(17)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_DIS_PRE_FETCH_MODE_INVAL_SHIFT                17
#define W218X_CIF_PF_CNTL_PF_SEL_FIFO_RDYI                              BIT(18)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_PF_SEL_FIFO_RDYI_SHIFT                        18
#define W218X_CIF_PF_CNTL_PF_ASSERT_RD_DATA_RDY                         MAKE_64BIT_MASK(19, 2)   // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_PF_ASSERT_RD_DATA_RDY_SHIFT                   19
#define W218X_CIF_PF_CNTL_EN_POLL_DURING_PF                             BIT(21)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_SHIFT                       21
#define W218X_CIF_PF_CNTL_DIS_4DW_PF_BUF                                BIT(22)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_DIS_4DW_PF_BUF_SHIFT                          22
#define W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_FROM_SD                     BIT(23)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_EN_POLL_DURING_PF_FROM_SD_SHIFT               23
#define W218X_CIF_PF_CNTL_ABORT_READ_WHOLE_SECTOR_DURING_PF             BIT(24)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_ABORT_READ_WHOLE_SECTOR_DURING_PF_SHIFT       24
#define W218X_CIF_PF_CNTL_DIS_SD_PF                                     BIT(25)                  // Marvin map; writable on the W2182
#define W218X_CIF_PF_CNTL_DIS_SD_PF_SHIFT                               25
#define W218X_CIF_PF_CNTL_DATA_LOST_ERR                                 BIT(26)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_DATA_LOST_ERR_SHIFT                           26
#define W218X_CIF_PF_CNTL_PF_ADDR_ERR                                   BIT(27)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_PF_ADDR_ERR_SHIFT                             27
#define W218X_CIF_PF_CNTL_PF_LOAD_MISMATCH_ERR                          BIT(28)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_PF_LOAD_MISMATCH_ERR_SHIFT                    28
#define W218X_CIF_PF_CNTL_PF_LOAD_EMP_FIFO_ERR                          BIT(29)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CIF_PF_CNTL_PF_LOAD_EMP_FIFO_ERR_SHIFT                    29
#define W218X_CIF_PF_CNTL_CIF_SPARE_6_R                                 MAKE_64BIT_MASK(30, 2)   // Bit 0: host reads of the memory return one constant word (ati-control-bits)
#define W218X_CIF_PF_CNTL_CIF_SPARE_6_R_SHIFT                           30

/* Not referenced by host firmware; ati-host checks its reset value; reset 0x6680 */
#define W218X_MMREG_048                                                 0x0048
#define W218X_MMREG_048_UNK0                                            MAKE_64BIT_MASK(0, 15)   // Writable
#define W218X_MMREG_048_UNK0_SHIFT                                      0
#define W218X_MMREG_048_UNK15                                           BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_048_UNK15_SHIFT                                     15
#define W218X_MMREG_048_UNK16                                           MAKE_64BIT_MASK(16, 8)   // Writable
#define W218X_MMREG_048_UNK16_SHIFT                                     16
#define W218X_MMREG_048_UNK24                                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_048_UNK24_SHIFT                                     24

/* Not referenced by host firmware; ati-host checks its reset value; reset 0xFFFFFC, like a 24-bit dword address */
#define W218X_MMREG_04C                                                 0x004C
#define W218X_MMREG_04C_UNK0                                            MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_04C_UNK0_SHIFT                                      0
#define W218X_MMREG_04C_UNK2                                            MAKE_64BIT_MASK(2, 22)   // Writable
#define W218X_MMREG_04C_UNK2_SHIFT                                      2
#define W218X_MMREG_04C_UNK24                                           MAKE_64BIT_MASK(24, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_04C_UNK24_SHIFT                                     24
#define W218X_MMREG_04C_UNK28                                           BIT(28)                  // Writable
#define W218X_MMREG_04C_UNK28_SHIFT                                     28
#define W218X_MMREG_04C_UNK29                                           MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_04C_UNK29_SHIFT                                     29

/* Not referenced by host firmware; ati-host checks its reset value; reset 0xFFFFF0, like a 24-bit dword address */
#define W218X_MMREG_050                                                 0x0050
#define W218X_MMREG_050_UNK0                                            MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_050_UNK0_SHIFT                                      0
#define W218X_MMREG_050_UNK2                                            MAKE_64BIT_MASK(2, 22)   // Writable
#define W218X_MMREG_050_UNK2_SHIFT                                      2
#define W218X_MMREG_050_UNK24                                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_050_UNK24_SHIFT                                     24

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x00FFFFFC */
#define W218X_MMREG_054                                                 0x0054

/* Host interface options; bit 9 lets DIF_BYPASS disconnect the host interface */
#define W218X_HOST_IF_CNTL                                              0x0058
#define W218X_HOST_IF_CNTL_UNK0                                         MAKE_64BIT_MASK(0, 9)    // Writable, reset 0x0
#define W218X_HOST_IF_CNTL_UNK0_SHIFT                                   0
#define W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT                        BIT(9)                   // Let DIF_BYPASS disconnect the host interface
#define W218X_HOST_IF_CNTL_DIF_BYPASS_DISCONNECT_SHIFT                  9
#define W218X_HOST_IF_CNTL_UNK10                                        MAKE_64BIT_MASK(10, 3)   // Writable, reset 0x0
#define W218X_HOST_IF_CNTL_UNK10_SHIFT                                  10
#define W218X_HOST_IF_CNTL_UNK13                                        MAKE_64BIT_MASK(13, 19)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_HOST_IF_CNTL_UNK13_SHIFT                                  13

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFF00F480 */
#define W218X_MMREG_080                                                 0x0080

/* PLL2 reference and feedback dividers */
#define W218X_PLL_REF_FB_DIV                                            0x0084
#define W218X_PLL_REF_FB_DIV_PLL_REF_DIV                                MAKE_64BIT_MASK(0, 2)    // Reference divider minus 1
#define W218X_PLL_REF_FB_DIV_PLL_REF_DIV_SHIFT                          0
#define W218X_PLL_REF_FB_DIV_UNK2                                       MAKE_64BIT_MASK(2, 6)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_REF_FB_DIV_UNK2_SHIFT                                 2
#define W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT                             MAKE_64BIT_MASK(8, 5)    // Feedback divider integer part minus 1
#define W218X_PLL_REF_FB_DIV_PLL_FB_DIV_INT_SHIFT                       8
#define W218X_PLL_REF_FB_DIV_UNK13                                      MAKE_64BIT_MASK(13, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_REF_FB_DIV_UNK13_SHIFT                                13
#define W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC                            MAKE_64BIT_MASK(16, 3)   // Code of the fraction added to the multiplier: 0 and 4 none, 1 and 5 1/2, 2 1/3, 3 1/4, 6 2/3, 7 3/4 (ati-clock-dividers)
#define W218X_PLL_REF_FB_DIV_PLL_FB_DIV_FRAC_SHIFT                      16
#define W218X_PLL_REF_FB_DIV_UNK19                                      BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_REF_FB_DIV_UNK19_SHIFT                                19
#define W218X_PLL_REF_FB_DIV_PLL_RESET_TIME                             MAKE_64BIT_MASK(20, 4)   // No effect on the frequency and the lock time (ati-clock-dividers)
#define W218X_PLL_REF_FB_DIV_PLL_RESET_TIME_SHIFT                       20
#define W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME                              MAKE_64BIT_MASK(24, 8)   // CLK_TEST_CNTL.PLL_LOCKED rises 64 * (value + 1) reference periods after the reset or the power-down ends (ati-clock-dividers); also the length of the clock test while PLL2 runs in reference periods minus 1 (ati-clock)
#define W218X_PLL_REF_FB_DIV_PLL_LOCK_TIME_SHIFT                        24

/* PLL2 control */
#define W218X_PLL_CNTL                                                  0x0088
#define W218X_PLL_CNTL_PLL_PWDN                                         BIT(0)                   // Power down
#define W218X_PLL_CNTL_PLL_PWDN_SHIFT                                   0
#define W218X_PLL_CNTL_PLL_RESET                                        BIT(1)                   // Clears PLL_LOCKED; the VCO runs on by itself (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_RESET_SHIFT                                  1
#define W218X_PLL_CNTL_PLL_PM_EN                                        BIT(2)                   // Marvin map; writable on the W2182
#define W218X_PLL_CNTL_PLL_PM_EN_SHIFT                                  2
#define W218X_PLL_CNTL_PLL_MODE                                         BIT(3)                   // 1 passes the reference clock instead of the VCO (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_MODE_SHIFT                                   3
#define W218X_PLL_CNTL_PLL_REFCLK_SEL                                   BIT(4)                   // 1 selects an input without a clock: PLL2 loses its frequency, PLL_LOCKED stays set (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_REFCLK_SEL_SHIFT                             4
#define W218X_PLL_CNTL_PLL_FBCLK_SEL                                    BIT(5)                   // Marvin map; writable on the W2182
#define W218X_PLL_CNTL_PLL_FBCLK_SEL_SHIFT                              5
#define W218X_PLL_CNTL_PLL_TCPOFF                                       BIT(6)                   // Raises the locked frequency by 1 to 6 %, different in every run
#define W218X_PLL_CNTL_PLL_TCPOFF_SHIFT                                 6
#define W218X_PLL_CNTL_PLL_RING_OFF                                     BIT(7)                   // 1 stops the output (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_RING_OFF_SHIFT                               7
#define W218X_PLL_CNTL_PLL_PCP                                          MAKE_64BIT_MASK(8, 3)    // Marvin map; writable on the W2182
#define W218X_PLL_CNTL_PLL_PCP_SHIFT                                    8
#define W218X_PLL_CNTL_PLL_PVG                                          MAKE_64BIT_MASK(11, 3)   // VCO gain: raises the highest frequency, 6 and 7 are close (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_PVG_SHIFT                                    11
#define W218X_PLL_CNTL_PLL_IOFFSET                                      MAKE_64BIT_MASK(14, 2)   // VCO current offset: raises the highest frequency in small steps (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_IOFFSET_SHIFT                                14
#define W218X_PLL_CNTL_UNK16                                            BIT(16)                  // 1 raises the highest VCO frequency more than PLL_PVG 4 (ati-clock-dividers)
#define W218X_PLL_CNTL_UNK16_SHIFT                                      16
#define W218X_PLL_CNTL_UNK17                                            MAKE_64BIT_MASK(17, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_CNTL_UNK17_SHIFT                                      17
#define W218X_PLL_CNTL_PLL_DACTAL                                       MAKE_64BIT_MASK(20, 4)   // VCO calibration code: 0 closes the loop, others set a fixed place in the frequency range
#define W218X_PLL_CNTL_PLL_DACTAL_SHIFT                                 20
#define W218X_PLL_CNTL_PLL_CP_CLIP                                      MAKE_64BIT_MASK(24, 2)   // Marvin map; writable on the W2182
#define W218X_PLL_CNTL_PLL_CP_CLIP_SHIFT                                24
#define W218X_PLL_CNTL_PLL_CONF                                         MAKE_64BIT_MASK(26, 3)   // Marvin map; writable on the W2182
#define W218X_PLL_CNTL_PLL_CONF_SHIFT                                   26
#define W218X_PLL_CNTL_PLL_MBCTRL                                       MAKE_64BIT_MASK(29, 2)   // VCO range
#define W218X_PLL_CNTL_PLL_MBCTRL_SHIFT                                 29
#define W218X_PLL_CNTL_PLL_VCOFR                                        BIT(31)                  // Lowers the highest VCO frequency to about 70 % (ati-clock-dividers)
#define W218X_PLL_CNTL_PLL_VCOFR_SHIFT                                  31

/* S domain clock source control */
#define W218X_SCLK_CNTL                                                 0x008C
#define W218X_SCLK_CNTL_SCLK_SRC_SEL                                    MAKE_64BIT_MASK(0, 2)    // SCLK source; 0, 2 and 3 are the reference clock (ati-clock-dividers)
#define W218X_SCLK_CNTL_SCLK_SRC_SEL_SHIFT                              0
#define W218X_SCLK_CNTL_SCLK_SRC_SEL_PLL2                               0x1
#define W218X_SCLK_CNTL_UNK2                                            MAKE_64BIT_MASK(2, 4)    // Writable, reset 0x0
#define W218X_SCLK_CNTL_UNK2_SHIFT                                      2
#define W218X_SCLK_CNTL_SCLK_POST_DIV_FAST                              MAKE_64BIT_MASK(6, 4)    // Divider minus 1 with SCLK from PLL2 (2D fill time on a W2182)
#define W218X_SCLK_CNTL_SCLK_POST_DIV_FAST_SHIFT                        6
#define W218X_SCLK_CNTL_UNK10                                           BIT(10)                  // Writable, reset 0
#define W218X_SCLK_CNTL_UNK10_SHIFT                                     10
#define W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW                              MAKE_64BIT_MASK(11, 4)   // Divider minus 1 with SCLK from the reference clock (2D fill time on a W2182)
#define W218X_SCLK_CNTL_SCLK_POST_DIV_SLOW_SHIFT                        11
#define W218X_SCLK_CNTL_DISP_CG_OK2SWITCH_EN                            BIT(15)                  // Marvin map; writable on the W2182
#define W218X_SCLK_CNTL_DISP_CG_OK2SWITCH_EN_SHIFT                      15
#define W218X_SCLK_CNTL_SCLK_FORCE_MUX                                  MAKE_64BIT_MASK(16, 6)   // Selects free-running or gated display clocks (ati-display)
#define W218X_SCLK_CNTL_SCLK_FORCE_MUX_SHIFT                            16
#define W218X_SCLK_CNTL_SCLK_FORCE_MUX_GATED                            0x10000
#define W218X_SCLK_CNTL_BUSY_EXTEND_MUX                                 MAKE_64BIT_MASK(22, 5)   // Marvin map; writable on the W2182
#define W218X_SCLK_CNTL_BUSY_EXTEND_MUX_SHIFT                           22
#define W218X_SCLK_CNTL_UNK27                                           MAKE_64BIT_MASK(27, 2)   // Writable, reset 0x0
#define W218X_SCLK_CNTL_UNK27_SHIFT                                     27
#define W218X_SCLK_CNTL_UNK29                                           MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SCLK_CNTL_UNK29_SHIFT                                     29

/* P domain clock source control */
#define W218X_PCLK_SCLK_CNTL                                            0x0090
#define W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL                               MAKE_64BIT_MASK(0, 2)    // 1 selects PLL2, the others the reference clock (ati-clock-dividers)
#define W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL_SHIFT                         0
#define W218X_PCLK_SCLK_CNTL_PCLK_SRC_SEL_PLL2                          0x1
#define W218X_PCLK_SCLK_CNTL_CG_DEBUG_PCLK                              MAKE_64BIT_MASK(2, 2)    // Marvin map; writable on the W2182
#define W218X_PCLK_SCLK_CNTL_CG_DEBUG_PCLK_SHIFT                        2
#define W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV                              MAKE_64BIT_MASK(4, 4)    // Pixel clock divider minus 1 (ati-tft-cli)
#define W218X_PCLK_SCLK_CNTL_PCLK_POST_DIV_SHIFT                        4
#define W218X_PCLK_SCLK_CNTL_UNK8                                       BIT(8)                   // Writable, reset 0
#define W218X_PCLK_SCLK_CNTL_UNK8_SHIFT                                 8
#define W218X_PCLK_SCLK_CNTL_PE_PWR                                     BIT(9)                   // Pixel engine power (ASIC_ACTION_PWRMGT_PE_PWR_SET); reset 1
#define W218X_PCLK_SCLK_CNTL_PE_PWR_SHIFT                               9
#define W218X_PCLK_SCLK_CNTL_UNK10                                      MAKE_64BIT_MASK(10, 2)   // CRTC and pixel clock divider minus 1; with RGB6_EN DCLK does not take part in it: 2 gives three DCLK per pixel (ati-clock-dividers, ati-crtc-waveform); reset 0
#define W218X_PCLK_SCLK_CNTL_UNK10_SHIFT                                10
#define W218X_PCLK_SCLK_CNTL_UNK12                                      MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PCLK_SCLK_CNTL_UNK12_SHIFT                                12

/* Clock frequency test counter */
#define W218X_CLK_TEST_CNTL                                             0x0094
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL                                 MAKE_64BIT_MASK(0, 5)    // Clock to count
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_SHIFT                           0
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_PLL2                            0x1
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_SCLK                            0x2
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_PCLK                            0x3
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_CCLK                            0x10
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK                            0x11
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_TFT_CLI_CLK                     0x13
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_VCLK_SOURCE                     0x16
#define W218X_CLK_TEST_CNTL_TESTCLK_SEL_REFERENCE                       0x19
#define W218X_CLK_TEST_CNTL_CG_DEBUG_TESTSEL                            MAKE_64BIT_MASK(5, 3)    // Marvin map; writable on the W2182
#define W218X_CLK_TEST_CNTL_CG_DEBUG_TESTSEL_SHIFT                      5
#define W218X_CLK_TEST_CNTL_START_CHECK_FREQ                            BIT(8)                   // Start counting
#define W218X_CLK_TEST_CNTL_START_CHECK_FREQ_SHIFT                      8
#define W218X_CLK_TEST_CNTL_TSTCOUNT_RST                                BIT(9)                   // Reset the counter
#define W218X_CLK_TEST_CNTL_TSTCOUNT_RST_SHIFT                          9
#define W218X_CLK_TEST_CNTL_TESTCLK_THROUGH_VCLKO                       BIT(10)                  // Marvin map; writable on the W2182
#define W218X_CLK_TEST_CNTL_TESTCLK_THROUGH_VCLKO_SHIFT                 10
#define W218X_CLK_TEST_CNTL_UNK11                                       BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_CNTL_UNK11_SHIFT                                 11
#define W218X_CLK_TEST_CNTL_PLL_LOCKED                                  BIT(12)                  // 1 while PLL2 is powered and out of its reset, from PLL_REF_FB_DIV.PLL_LOCK_TIME on (ati-clock-dividers)
#define W218X_CLK_TEST_CNTL_PLL_LOCKED_SHIFT                            12
#define W218X_CLK_TEST_CNTL_UNK13                                       BIT(13)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_CNTL_UNK13_SHIFT                                 13
#define W218X_CLK_TEST_CNTL_PLL_32_LOCKED                               BIT(14)                  // 1 after a reset (ati-clock-dividers)
#define W218X_CLK_TEST_CNTL_PLL_32_LOCKED_SHIFT                         14
#define W218X_CLK_TEST_CNTL_UNK15                                       BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_CNTL_UNK15_SHIFT                                 15
#define W218X_CLK_TEST_CNTL_TEST_COUNT                                  MAKE_64BIT_MASK(16, 8)   // Counted clock edges
#define W218X_CLK_TEST_CNTL_TEST_COUNT_SHIFT                            16
#define W218X_CLK_TEST_CNTL_UNK24                                       MAKE_64BIT_MASK(24, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_CNTL_UNK24_SHIFT                                 24
#define W218X_CLK_TEST_CNTL_UNK28                                       BIT(28)                  // 1 stops the test counter (ati-clock-dividers)
#define W218X_CLK_TEST_CNTL_UNK28_SHIFT                                 28
#define W218X_CLK_TEST_CNTL_UNK29                                       MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_CNTL_UNK29_SHIFT                                 29

/* Power management control */
#define W218X_PWRMGT_CNTL                                               0x0098
#define W218X_PWRMGT_CNTL_PWM_ENABLE                                    BIT(0)                   // PWM_MODE_REQ takes effect; without it the chip stays in Normal mode (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_ENABLE_SHIFT                              0
#define W218X_PWRMGT_CNTL_CG_DEBUG_PWM                                  BIT(1)                   // Marvin map; writable on the W2182
#define W218X_PWRMGT_CNTL_CG_DEBUG_PWM_SHIFT                            1
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ                                  MAKE_64BIT_MASK(2, 2)    // Requested mode, reported in STATUS.SYSTEM_PWM_MODE: 0 Fast and 2 Turbo need PLL2, Turbo starts through Fast, 1 Normal, 3 Suspend; after Turbo and Normal it starts only once PWM_ENABLE or PLL2 was off (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ_SHIFT                            2
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ_FAST                             0x0
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ_NORMAL                           0x4
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ_TURBO                            0x8
#define W218X_PWRMGT_CNTL_PWM_MODE_REQ_SUSPEND                          0xC
#define W218X_PWRMGT_CNTL_PWM_WAKEUP_COND                               MAKE_64BIT_MASK(4, 2)    // Bit 0: a status port read does not wake the chip from Suspend; every other access does. Bit 1 changes nothing for host accesses (ati-suspend)
#define W218X_PWRMGT_CNTL_PWM_WAKEUP_COND_SHIFT                         4
#define W218X_PWRMGT_CNTL_PWM_FAST_NOML_HW_EN                           BIT(6)                   // The chip leaves Fast mode for Normal by itself after PWM_IDLE_TIMER (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_FAST_NOML_HW_EN_SHIFT                     6
#define W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN                           BIT(7)                   // The chip enters Fast mode by itself on PWM_NOML_FAST_COND (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_NOML_FAST_HW_EN_SHIFT                     7
#define W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND                            MAKE_64BIT_MASK(8, 4)    // 0, 2, 7, 8 and 10 hold Fast mode while the 2D engine works, the other values do not (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_FAST_NOML_COND_SHIFT                      8
#define W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND                            MAKE_64BIT_MASK(12, 4)   // 4, 6, 7, 8 and 10 enter Fast mode for 2D work, the other values do not (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_SHIFT                      12
#define W218X_PWRMGT_CNTL_PWM_NOML_FAST_COND_ACTIVITY                   0x4000
#define W218X_PWRMGT_CNTL_PWM_IDLE_TIMER                                MAKE_64BIT_MASK(16, 8)   // Idle time before Fast returns to Normal, in steps of 2 * PWM_TIMER_EXTENDED + 1 reference clocks (ati-power-modes)
#define W218X_PWRMGT_CNTL_PWM_IDLE_TIMER_SHIFT                          16
#define W218X_PWRMGT_CNTL_UNK24                                         MAKE_64BIT_MASK(24, 8)   // Writable, reset 0x0
#define W218X_PWRMGT_CNTL_UNK24_SHIFT                                   24

/* Power management control 2; the power init sets bits 5, 8, 13 and 14 */
#define W218X_PWRMGT_CNTL_2                                             0x009C
#define W218X_PWRMGT_CNTL_2_PWM_TIMER_EXTENDED                          MAKE_64BIT_MASK(0, 4)    // PWM_BUSY_SUSPEND_TIMER counts 2 * PWM_TIMER_EXTENDED + 1 reference clocks per step (ati-suspend)
#define W218X_PWRMGT_CNTL_2_PWM_TIMER_EXTENDED_SHIFT                    0
#define W218X_PWRMGT_CNTL_2_SCLK_SEL_IGNORE_PWM                         BIT(4)                   // Keep PLL2 as the SCLK source in Normal and Suspend mode (ati-power-modes)
#define W218X_PWRMGT_CNTL_2_SCLK_SEL_IGNORE_PWM_SHIFT                   4
#define W218X_PWRMGT_CNTL_2_PCLK_SEL_IGNORE_PWM                         BIT(5)                   // Keep PLL2 as the PCLK source in Normal mode (ati-power-modes)
#define W218X_PWRMGT_CNTL_2_PCLK_SEL_IGNORE_PWM_SHIFT                   5
#define W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC               BIT(6)                   // SCLK from the reference clock follows the mode: 1 divides by SCLK_POST_DIV_FAST in Fast mode, 0 always by SCLK_POST_DIV_SLOW
#define W218X_PWRMGT_CNTL_2_SCLK_FREQ_CHANGE_ONLY_PLL_SRC_SHIFT         6
#define W218X_PWRMGT_CNTL_2_PWM_AUTO_SUSPEND_EN                         BIT(7)                   // The chip suspends itself after every host access; a running CRTC does not keep it awake (ati-suspend)
#define W218X_PWRMGT_CNTL_2_PWM_AUTO_SUSPEND_EN_SHIFT                   7
#define W218X_PWRMGT_CNTL_2_PWM_WAKEUP_COND_EXT                         BIT(8)                   // Marvin map; no effect on the accesses that wake the chip (ati-suspend)
#define W218X_PWRMGT_CNTL_2_PWM_WAKEUP_COND_EXT_SHIFT                   8
#define W218X_PWRMGT_CNTL_2_UNK9                                        BIT(9)                   // Cleared by ati_set_power_state for standby
#define W218X_PWRMGT_CNTL_2_UNK9_SHIFT                                  9
#define W218X_PWRMGT_CNTL_2_KEEP_AWAKE                                  BIT(10)                  // The chip no longer suspends itself (ati-suspend); set by ati_set_power_state for standby mode 6 (PLL_32 off)
#define W218X_PWRMGT_CNTL_2_KEEP_AWAKE_SHIFT                            10
#define W218X_PWRMGT_CNTL_2_UNK11                                       BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PWRMGT_CNTL_2_UNK11_SHIFT                                 11
#define W218X_PWRMGT_CNTL_2_UNK12                                       BIT(12)                  // PWM_NOML_FAST_HW_EN leaves a requested Turbo mode alone (ati-power-modes); set for OEM hwAutoFastTurboSwitch
#define W218X_PWRMGT_CNTL_2_UNK12_SHIFT                                 12
#define W218X_PWRMGT_CNTL_2_VCLK_SEL_IGNORE_PWM                         BIT(13)                  // Keep PLL2 as the VCLK source in Normal mode (ati-power-modes)
#define W218X_PWRMGT_CNTL_2_VCLK_SEL_IGNORE_PWM_SHIFT                   13
#define W218X_PWRMGT_CNTL_2_CCLK_SEL_IGNORE_PWM                         BIT(14)                  // Keep PLL2 as the CCLK source in Normal mode (ati-power-modes)
#define W218X_PWRMGT_CNTL_2_CCLK_SEL_IGNORE_PWM_SHIFT                   14
#define W218X_PWRMGT_CNTL_2_UNK15                                       BIT(15)                  // A requested Turbo mode falls back to Fast (ati-power-modes); set for OEM hwAutoModeSwitch or hwAutoFastTurboSwitch
#define W218X_PWRMGT_CNTL_2_UNK15_SHIFT                                 15
#define W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER                      MAKE_64BIT_MASK(16, 8)   // Delay of the automatic Suspend after an access; PWM_TIMER_EXTENDED sets its step (ati-suspend)
#define W218X_PWRMGT_CNTL_2_PWM_BUSY_SUSPEND_TIMER_SHIFT                16
#define W218X_PWRMGT_CNTL_2_UNK24                                       MAKE_64BIT_MASK(24, 8)   // Writable, reset 0x0
#define W218X_PWRMGT_CNTL_2_UNK24_SHIFT                                 24

/* Clock test status; bit 2 marks an invalid count */
#define W218X_CLK_TEST_STATUS                                           0x00A0
#define W218X_CLK_TEST_STATUS_UNK0                                      BIT(0)                   // Reads 1 after writing ones or zeros
#define W218X_CLK_TEST_STATUS_UNK0_SHIFT                                0
#define W218X_CLK_TEST_STATUS_UNK1                                      BIT(1)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_STATUS_UNK1_SHIFT                                1
#define W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID                        BIT(2)                   // CLK_TEST_CNTL.TEST_COUNT overflowed; the firmware then reports 0x100
#define W218X_CLK_TEST_STATUS_TEST_COUNT_INVALID_SHIFT                  2
#define W218X_CLK_TEST_STATUS_UNK3                                      BIT(3)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_STATUS_UNK3_SHIFT                                3
#define W218X_CLK_TEST_STATUS_UNK4                                      BIT(4)                   // Reads 1 after writing ones or zeros
#define W218X_CLK_TEST_STATUS_UNK4_SHIFT                                4
#define W218X_CLK_TEST_STATUS_UNK5                                      MAKE_64BIT_MASK(5, 11)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_STATUS_UNK5_SHIFT                                5
#define W218X_CLK_TEST_STATUS_UNK16                                     MAKE_64BIT_MASK(16, 12)  // Writable, reset 0x0
#define W218X_CLK_TEST_STATUS_UNK16_SHIFT                               16
#define W218X_CLK_TEST_STATUS_UNK28                                     MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLK_TEST_STATUS_UNK28_SHIFT                               28

/* PLL_32 reference and feedback dividers */
#define W218X_PLL_32_REF_FB_DIV                                         0x00B4
#define W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV                           MAKE_64BIT_MASK(0, 8)    // Feedback divider minus 1, bits 7:0 (ati-clock-dividers)
#define W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_SHIFT                     0
#define W218X_PLL_32_REF_FB_DIV_PLL_32_RESET_TIME                       MAKE_64BIT_MASK(8, 2)    // Marvin map; writable on the W2182
#define W218X_PLL_32_REF_FB_DIV_PLL_32_RESET_TIME_SHIFT                 8
#define W218X_PLL_32_REF_FB_DIV_PLL_32_LOCK_TIME                        MAKE_64BIT_MASK(10, 6)   // Marvin map; writable on the W2182
#define W218X_PLL_32_REF_FB_DIV_PLL_32_LOCK_TIME_SHIFT                  10
#define W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV                          MAKE_64BIT_MASK(16, 2)   // Divider minus 1 (ati-clock-dividers)
#define W218X_PLL_32_REF_FB_DIV_PLL_32_REF_DIV_SHIFT                    16
#define W218X_PLL_32_REF_FB_DIV_UNK18                                   BIT(18)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_32_REF_FB_DIV_UNK18_SHIFT                             18
#define W218X_PLL_32_REF_FB_DIV_UNK19                                   MAKE_64BIT_MASK(19, 9)   // Writable, reset 0x20
#define W218X_PLL_32_REF_FB_DIV_UNK19_SHIFT                             19
#define W218X_PLL_32_REF_FB_DIV_UNK28                                   MAKE_64BIT_MASK(28, 2)   // 1 while the PLL runs; 0, 2 and 3 stop the clock of the timer (ati-clock-dividers)
#define W218X_PLL_32_REF_FB_DIV_UNK28_SHIFT                             28
#define W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI                        MAKE_64BIT_MASK(30, 2)   // Feedback divider bits 9:8 (ati_configure_pll32)
#define W218X_PLL_32_REF_FB_DIV_PLL_32_FB_DIV_HI_SHIFT                  30

/* PLL_32 control */
#define W218X_PLL_32_CNTL                                               0x00B8
#define W218X_PLL_32_CNTL_PLL_32_PWDN                                   BIT(0)                   // Stops the PLL output (ati-clock-dividers)
#define W218X_PLL_32_CNTL_PLL_32_PWDN_SHIFT                             0
#define W218X_PLL_32_CNTL_PLL_32_RESET                                  BIT(1)                   // Stops the PLL output (ati-clock-dividers)
#define W218X_PLL_32_CNTL_PLL_32_RESET_SHIFT                            1
#define W218X_PLL_32_CNTL_PLL_32_PM_EN                                  BIT(2)                   // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_PM_EN_SHIFT                            2
#define W218X_PLL_32_CNTL_PLL_32_PCP                                    MAKE_64BIT_MASK(3, 3)    // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_PCP_SHIFT                              3
#define W218X_PLL_32_CNTL_PLL_32_PDC                                    MAKE_64BIT_MASK(6, 2)    // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_PDC_SHIFT                              6
#define W218X_PLL_32_CNTL_PLL_32_MODE                                   BIT(8)                   // 1 passes the crystal clock instead of the PLL (ati-clock-dividers)
#define W218X_PLL_32_CNTL_PLL_32_MODE_SHIFT                             8
#define W218X_PLL_32_CNTL_PLL_32_REFCLK_SEL                             BIT(9)                   // 1 leaves the chip without a clock until the next power-up
#define W218X_PLL_32_CNTL_PLL_32_REFCLK_SEL_SHIFT                       9
#define W218X_PLL_32_CNTL_PLL_32_FBCLK_SEL                              BIT(10)                  // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_FBCLK_SEL_SHIFT                        10
#define W218X_PLL_32_CNTL_PLL_32_TMONEN                                 BIT(11)                  // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_TMONEN_SHIFT                           11
#define W218X_PLL_32_CNTL_PLL_32_PVG                                    MAKE_64BIT_MASK(12, 4)   // Marvin map; writable on the W2182
#define W218X_PLL_32_CNTL_PLL_32_PVG_SHIFT                              12
#define W218X_PLL_32_CNTL_UNK16                                         MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_32_CNTL_UNK16_SHIFT                                   16

/* CCLK source and divider */
#define W218X_CCLK_CNTL                                                 0x00BC
#define W218X_CCLK_CNTL_CCLK_SRC_SEL                                    MAKE_64BIT_MASK(0, 2)    // 1 selects PLL2, the others the reference clock (measured with the clock test)
#define W218X_CCLK_CNTL_CCLK_SRC_SEL_SHIFT                              0
#define W218X_CCLK_CNTL_CCLK_SRC_SEL_PLL2                               0x1
#define W218X_CCLK_CNTL_CCLK_POST_DIV                                   MAKE_64BIT_MASK(2, 3)    // Divider minus 1 (ati-clock-dividers)
#define W218X_CCLK_CNTL_CCLK_POST_DIV_SHIFT                             2
#define W218X_CCLK_CNTL_UNK5                                            MAKE_64BIT_MASK(5, 3)    // Bit 0 divides CCLK by 9; bits 2:1 have no effect (ati-clock-dividers)
#define W218X_CCLK_CNTL_UNK5_SHIFT                                      5
#define W218X_CCLK_CNTL_UNK8                                            MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CCLK_CNTL_UNK8_SHIFT                                      8

/* VIP clock control */
#define W218X_VCLK_CNTL                                                 0x00C0
#define W218X_VCLK_CNTL_VCLK_SRC_SEL                                    MAKE_64BIT_MASK(0, 2)    // Clock source
#define W218X_VCLK_CNTL_VCLK_SRC_SEL_SHIFT                              0
#define W218X_VCLK_CNTL_VCLK_SRC_SEL_XTAL                               0x0
#define W218X_VCLK_CNTL_VCLK_SRC_SEL_PLL2                               0x1
#define W218X_VCLK_CNTL_VCLK_POST_DIV                                   MAKE_64BIT_MASK(2, 4)    // Divider minus 1
#define W218X_VCLK_CNTL_VCLK_POST_DIV_SHIFT                             2
#define W218X_VCLK_CNTL_VIPCLKO_EN                                      BIT(6)                   // Drive VCLK on the VIPCLKO camera clock pin
#define W218X_VCLK_CNTL_VIPCLKO_EN_SHIFT                                6
#define W218X_VCLK_CNTL_UNK7                                            BIT(7)                   // Writable, reset 0
#define W218X_VCLK_CNTL_UNK7_SHIFT                                      7
#define W218X_VCLK_CNTL_UNK8                                            MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VCLK_CNTL_UNK8_SHIFT                                      8

/* Dynamic core voltage control, set from AhiPwrMgtParms_t dynVolt* at power init; the firmware keeps it off */
#define W218X_DYN_VOLT_CNTL                                             0x00C4
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_EN                                 BIT(0)                   // OEM dynVoltEn; the firmware rejects anything but 0
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_EN_SHIFT                           0
#define W218X_DYN_VOLT_CNTL_UNK1                                        BIT(1)                   // Writable, reset 0
#define W218X_DYN_VOLT_CNTL_UNK1_SHIFT                                  1
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_MODE                               BIT(2)                   // OEM dynVoltMode: 0 VID or DAC, 1 PWM
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_MODE_SHIFT                         2
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_THRESH                             BIT(3)                   // OEM dynVoltThresh: 0 for 64 XCLK, 1 for 128 XCLK
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_THRESH_SHIFT                       3
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_RISE                         MAKE_64BIT_MASK(4, 2)    // OEM dynVoltDelayRise: 0-3 for 260, 520, 780, 1040 XCLK
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_RISE_SHIFT                   4
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_FALL                         MAKE_64BIT_MASK(6, 2)    // OEM dynVoltDelayFall: 0-3 for 260, 520, 780, 1040 XCLK
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_DELAY_FALL_SHIFT                   6
#define W218X_DYN_VOLT_CNTL_UNK8                                        BIT(8)                   // Applies the level of UNK9 by software; the firmware then waits 1 ms
#define W218X_DYN_VOLT_CNTL_UNK8_SHIFT                                  8
#define W218X_DYN_VOLT_CNTL_UNK9                                        MAKE_64BIT_MASK(9, 2)    // Software level, 0 low or 1 high; written with UNK8
#define W218X_DYN_VOLT_CNTL_UNK9_SHIFT                                  9
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_V0                                 MAKE_64BIT_MASK(11, 5)   // OEM dynVoltV0: PWM duty, 0 low, 8 half, 16 and more high; 2 bits in VID mode
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_V0_SHIFT                           11
#define W218X_DYN_VOLT_CNTL_UNK16                                       MAKE_64BIT_MASK(16, 3)   // Writable, reset 0x0
#define W218X_DYN_VOLT_CNTL_UNK16_SHIFT                                 16
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_V1                                 MAKE_64BIT_MASK(19, 5)   // OEM dynVoltV1, coded as DYN_VOLT_V0
#define W218X_DYN_VOLT_CNTL_DYN_VOLT_V1_SHIFT                           19
#define W218X_DYN_VOLT_CNTL_UNK24                                       BIT(24)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DYN_VOLT_CNTL_UNK24_SHIFT                                 24
#define W218X_DYN_VOLT_CNTL_UNK25                                       BIT(25)                  // Reads 1 after writing ones or zeros
#define W218X_DYN_VOLT_CNTL_UNK25_SHIFT                                 25
#define W218X_DYN_VOLT_CNTL_UNK26                                       MAKE_64BIT_MASK(26, 3)   // Writable, reset 0x0
#define W218X_DYN_VOLT_CNTL_UNK26_SHIFT                                 26
#define W218X_DYN_VOLT_CNTL_UNK29                                       MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DYN_VOLT_CNTL_UNK29_SHIFT                                 29

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x0000FFFF */
#define W218X_MMREG_0C8                                                 0x00C8

/* TFT-CLI clock, VCLK_CNTL layout; set from the pixel clock and the CLI clocks per pixel; POST_DIV slows down the panel bus */
#define W218X_TFT_CLI_CLK_CNTL                                          0x00CC
#define W218X_TFT_CLI_CLK_CNTL_SRC_SEL                                  MAKE_64BIT_MASK(0, 2)    // Clock source; 2 and 3 give the reference clock (ati-tft-cli-waveform)
#define W218X_TFT_CLI_CLK_CNTL_SRC_SEL_SHIFT                            0
#define W218X_TFT_CLI_CLK_CNTL_SRC_SEL_XTAL                             0x0
#define W218X_TFT_CLI_CLK_CNTL_SRC_SEL_PLL2                             0x1
#define W218X_TFT_CLI_CLK_CNTL_POST_DIV                                 MAKE_64BIT_MASK(2, 4)    // Divider minus 1 (ati-tft-cli-waveform)
#define W218X_TFT_CLI_CLK_CNTL_POST_DIV_SHIFT                           2

/* PLL_32_I2S dividers (W2282 TRM Figure 3.64: 9-bit and 10-bit); programmed by ati_configure_pll32_i2s, left off on the W2182 */
#define W218X_PLL_32_I2S_REF_FB_DIV                                     0x00D0
#define W218X_PLL_32_I2S_REF_FB_DIV_FB_DIV                              MAKE_64BIT_MASK(0, 10)   // Divider - 1: 32768 Hz * (FB_DIV + 1) / (REF_DIV + 1), no clock for 39/19, 99/9 and 316/500 (ati-audio-loopback)
#define W218X_PLL_32_I2S_REF_FB_DIV_FB_DIV_SHIFT                        0
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK10                               MAKE_64BIT_MASK(10, 2)   // From the clock table
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK10_SHIFT                         10
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK12                               MAKE_64BIT_MASK(12, 7)   // Writable, reset 0x0
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK12_SHIFT                         12
#define W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV                             MAKE_64BIT_MASK(19, 9)   // Divider - 1 (ati-audio-loopback)
#define W218X_PLL_32_I2S_REF_FB_DIV_REF_DIV_SHIFT                       19
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK28                               BIT(28)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK28_SHIFT                         28
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK29                               MAKE_64BIT_MASK(29, 2)   // Written 3; no clock with 0 (ati-audio-loopback)
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK29_SHIFT                         29
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK31                               BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_32_I2S_REF_FB_DIV_UNK31_SHIFT                         31

/* PLL_32_I2S control, PLL_32_CNTL layout (W2282 TRM Figure 3.64); the output is reference * (feedback + 1) / (REF_DIV + 1) at every REF_DIV (ati-audio-loopback) */
#define W218X_PLL_32_I2S_CNTL                                           0x00D4
#define W218X_PLL_32_I2S_CNTL_PWDN                                      BIT(0)                   // Power down
#define W218X_PLL_32_I2S_CNTL_PWDN_SHIFT                                0
#define W218X_PLL_32_I2S_CNTL_RESET                                     BIT(1)                   // Reset
#define W218X_PLL_32_I2S_CNTL_RESET_SHIFT                               1
#define W218X_PLL_32_I2S_CNTL_PM_EN                                     BIT(2)
#define W218X_PLL_32_I2S_CNTL_PM_EN_SHIFT                               2
#define W218X_PLL_32_I2S_CNTL_PCP                                       MAKE_64BIT_MASK(3, 3)    // Written 1
#define W218X_PLL_32_I2S_CNTL_PCP_SHIFT                                 3
#define W218X_PLL_32_I2S_CNTL_PDC                                       MAKE_64BIT_MASK(6, 2)    // Written 2
#define W218X_PLL_32_I2S_CNTL_PDC_SHIFT                                 6
#define W218X_PLL_32_I2S_CNTL_UNK8                                      MAKE_64BIT_MASK(8, 4)    // Bit 8 stops the clock (ati-audio-loopback), bit 9 mostly does, bits 10 and 11 change nothing
#define W218X_PLL_32_I2S_CNTL_UNK8_SHIFT                                8
#define W218X_PLL_32_I2S_CNTL_PVG                                       MAKE_64BIT_MASK(12, 4)   // Written 4
#define W218X_PLL_32_I2S_CNTL_PVG_SHIFT                                 12
#define W218X_PLL_32_I2S_CNTL_UNK16                                     MAKE_64BIT_MASK(16, 7)   // OEM value
#define W218X_PLL_32_I2S_CNTL_UNK16_SHIFT                               16
#define W218X_PLL_32_I2S_CNTL_UNK23                                     BIT(23)                  // OEM flag
#define W218X_PLL_32_I2S_CNTL_UNK23_SHIFT                               23
#define W218X_PLL_32_I2S_CNTL_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PLL_32_I2S_CNTL_UNK24_SHIFT                               24

/* i2s_dac_cntl of W2282 TRM Figure 3.64: the 7-bit dividers of I2S_TX_CLK, I2S_RX_CLK and I2S_DAC_CLK from PLL_32_I2S; written only by ati_configure_i2s_clocks */
#define W218X_I2S_DAC_CNTL                                              0x00D8
#define W218X_I2S_DAC_CNTL_CLK0_DIV                                     MAKE_64BIT_MASK(0, 7)    // Divider - 1 from the TIMER_COUNT clock to the bit clock of the transmitter, and of the receiver by AUDIO_CLK_CNTL.RX_DIV_SEL (ati-audio, ati-audio-loopback)
#define W218X_I2S_DAC_CNTL_CLK0_DIV_SHIFT                               0
#define W218X_I2S_DAC_CNTL_UNK7                                         BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_DAC_CNTL_UNK7_SHIFT                                   7
#define W218X_I2S_DAC_CNTL_CLK1_DIV                                     MAKE_64BIT_MASK(8, 7)    // Divider - 1 of the receive bit clock when AUDIO_CLK_CNTL.RX_DIV_SEL selects it (ati-audio-loopback)
#define W218X_I2S_DAC_CNTL_CLK1_DIV_SHIFT                               8
#define W218X_I2S_DAC_CNTL_UNK15                                        MAKE_64BIT_MASK(15, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_DAC_CNTL_UNK15_SHIFT                                  15
#define W218X_I2S_DAC_CNTL_CLK2_DIV                                     MAKE_64BIT_MASK(20, 7)   // Divider - 1 of one of I2S_TX_CLK, I2S_RX_CLK, I2S_DAC_CLK
#define W218X_I2S_DAC_CNTL_CLK2_DIV_SHIFT                               20
#define W218X_I2S_DAC_CNTL_UNK27                                        MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_DAC_CNTL_UNK27_SHIFT                                  27

/* Audio clock selects, written only by ati_configure_i2s_clocks */
#define W218X_AUDIO_CLK_CNTL                                            0x00DC
#define W218X_AUDIO_CLK_CNTL_CLK0_SEL                                   MAKE_64BIT_MASK(0, 2)    // Audio clock: 3 PLL_32_I2S, 0 to 2 the TIMER_COUNT clock (ati-audio-loopback)
#define W218X_AUDIO_CLK_CNTL_CLK0_SEL_SHIFT                             0
#define W218X_AUDIO_CLK_CNTL_UNK2                                       BIT(2)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK2_SHIFT                                 2
#define W218X_AUDIO_CLK_CNTL_UNK3                                       BIT(3)                   // Always set
#define W218X_AUDIO_CLK_CNTL_UNK3_SHIFT                                 3
#define W218X_AUDIO_CLK_CNTL_UNK4                                       MAKE_64BIT_MASK(4, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK4_SHIFT                                 4
#define W218X_AUDIO_CLK_CNTL_CLK_ON                                     BIT(6)                   // Clock of both ports (ati-audio-loopback); set by audio clock modes 0, 2, 4; together with CLK0_ON it samples the data to the host with the ATI clock and distorts it on a host clock
#define W218X_AUDIO_CLK_CNTL_CLK_ON_SHIFT                               6
#define W218X_AUDIO_CLK_CNTL_UNK7                                       BIT(7)                   // Set by every audio clock mode on chips with an OEM flag
#define W218X_AUDIO_CLK_CNTL_UNK7_SHIFT                                 7
#define W218X_AUDIO_CLK_CNTL_CLK0_ON                                    MAKE_64BIT_MASK(8, 2)    // Transmit clock, only bit 8 matters (ati-audio-loopback)
#define W218X_AUDIO_CLK_CNTL_CLK0_ON_SHIFT                              8
#define W218X_AUDIO_CLK_CNTL_UNK10                                      MAKE_64BIT_MASK(10, 2)   // Modes 0 and 1 without the OEM flag
#define W218X_AUDIO_CLK_CNTL_UNK10_SHIFT                                10
#define W218X_AUDIO_CLK_CNTL_UNK12                                      MAKE_64BIT_MASK(12, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK12_SHIFT                                12
#define W218X_AUDIO_CLK_CNTL_UNK15                                      BIT(15)                  // Set by mode 2
#define W218X_AUDIO_CLK_CNTL_UNK15_SHIFT                                15
#define W218X_AUDIO_CLK_CNTL_UNK16                                      BIT(16)                  // Set by every mode
#define W218X_AUDIO_CLK_CNTL_UNK16_SHIFT                                16
#define W218X_AUDIO_CLK_CNTL_RX_DIV_SEL                                 MAKE_64BIT_MASK(17, 2)   // Receive clock divider: 1 and 2 CLK0_DIV, 0 and 3 CLK1_DIV; a receiver on the clock of its source ignores it (ati-audio-loopback). The firmware uses 1 for modes 0-1, 0 for 2-3, 2 for 4-5
#define W218X_AUDIO_CLK_CNTL_RX_DIV_SEL_SHIFT                           17
#define W218X_AUDIO_CLK_CNTL_UNK19                                      BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK19_SHIFT                                19
#define W218X_AUDIO_CLK_CNTL_CLK1_ON                                    MAKE_64BIT_MASK(20, 2)   // Receive clock, only bit 20 matters (ati-audio-loopback)
#define W218X_AUDIO_CLK_CNTL_CLK1_ON_SHIFT                              20
#define W218X_AUDIO_CLK_CNTL_UNK22                                      MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK22_SHIFT                                22
#define W218X_AUDIO_CLK_CNTL_UNK24                                      BIT(24)                  // Cleared
#define W218X_AUDIO_CLK_CNTL_UNK24_SHIFT                                24
#define W218X_AUDIO_CLK_CNTL_CLK2_ON                                    BIT(25)                  // Third audio clock active
#define W218X_AUDIO_CLK_CNTL_CLK2_ON_SHIFT                              25
#define W218X_AUDIO_CLK_CNTL_UNK26                                      MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_CLK_CNTL_UNK26_SHIFT                                26

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x0000007F */
#define W218X_MMREG_0E0                                                 0x00E0

/* Engine status */
#define W218X_RBBM_STATUS                                               0x0140
#define W218X_RBBM_STATUS_CMDFIFO_AVAIL                                 MAKE_64BIT_MASK(0, 7)    // Free entries of the 16-entry command FIFO
#define W218X_RBBM_STATUS_CMDFIFO_AVAIL_SHIFT                           0
#define W218X_RBBM_STATUS_UNK7                                          BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_STATUS_UNK7_SHIFT                                    7
#define W218X_RBBM_STATUS_HIRQ_ON_RBB                                   BIT(8)                   // 1 on every host read
#define W218X_RBBM_STATUS_HIRQ_ON_RBB_SHIFT                             8
#define W218X_RBBM_STATUS_CPRQ_ON_RBB                                   BIT(9)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_CPRQ_ON_RBB_SHIFT                             9
#define W218X_RBBM_STATUS_CFRQ_ON_RBB                                   BIT(10)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_CFRQ_ON_RBB_SHIFT                             10
#define W218X_RBBM_STATUS_HIRQ_IN_RTBUF                                 BIT(11)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_HIRQ_IN_RTBUF_SHIFT                           11
#define W218X_RBBM_STATUS_CPRQ_IN_RTBUF                                 BIT(12)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_CPRQ_IN_RTBUF_SHIFT                           12
#define W218X_RBBM_STATUS_CFRQ_IN_RTBUF                                 BIT(13)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_CFRQ_IN_RTBUF_SHIFT                           13
#define W218X_RBBM_STATUS_CF_PIPE_BUSY                                  BIT(14)                  // 1 while WAIT_UNTIL or a 2D operation holds the command FIFO
#define W218X_RBBM_STATUS_CF_PIPE_BUSY_SHIFT                            14
#define W218X_RBBM_STATUS_ENG_EV_BUSY                                   BIT(15)                  // 1 while WAIT_UNTIL holds the command FIFO
#define W218X_RBBM_STATUS_ENG_EV_BUSY_SHIFT                             15
#define W218X_RBBM_STATUS_CP_CMDSTRM_BUSY                               BIT(16)                  // 1 while the CP has a packet
#define W218X_RBBM_STATUS_CP_CMDSTRM_BUSY_SHIFT                         16
#define W218X_RBBM_STATUS_E2_BUSY                                       BIT(17)                  // 1 while a 2D operation runs or unused host data is left
#define W218X_RBBM_STATUS_E2_BUSY_SHIFT                                 17
#define W218X_RBBM_STATUS_JM_BUSY                                       BIT(18)                  // 1 while the image path works (ati-irq-media)
#define W218X_RBBM_STATUS_JM_BUSY_SHIFT                                 18
#define W218X_RBBM_STATUS_BM_NOT_CLEAN                                  BIT(19)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_BM_NOT_CLEAN_SHIFT                            19
#define W218X_RBBM_STATUS_E3_BUSY                                       BIT(20)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_E3_BUSY_SHIFT                                 20
#define W218X_RBBM_STATUS_SAB_BUSY                                      BIT(21)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_STATUS_SAB_BUSY_SHIFT                                21
#define W218X_RBBM_STATUS_UNK22                                         MAKE_64BIT_MASK(22, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_STATUS_UNK22_SHIFT                                   22
#define W218X_RBBM_STATUS_GUI_ACTIVE                                    BIT(31)                  // CP, command FIFO or 2D engine busy
#define W218X_RBBM_STATUS_GUI_ACTIVE_SHIFT                              31

/* Register backbone control: settle and abort timing; any single bit written to a copy at +0x4000 silences the chip (ati-hang) */
#define W218X_RBBM_CNTL                                                 0x0144
#define W218X_RBBM_CNTL_RB_SETTLE                                       MAKE_64BIT_MASK(0, 4)    // Marvin map; writable on the W2182
#define W218X_RBBM_CNTL_RB_SETTLE_SHIFT                                 0
#define W218X_RBBM_CNTL_ABORTCLKS_HI                                    MAKE_64BIT_MASK(4, 3)    // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_ABORTCLKS_HI_SHIFT                              4
#define W218X_RBBM_CNTL_UNK7                                            BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_CNTL_UNK7_SHIFT                                      7
#define W218X_RBBM_CNTL_ABORTCLKS_CP                                    MAKE_64BIT_MASK(8, 3)    // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_ABORTCLKS_CP_SHIFT                              8
#define W218X_RBBM_CNTL_UNK11                                           BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_CNTL_UNK11_SHIFT                                     11
#define W218X_RBBM_CNTL_ABORTCLKS_CFIFO                                 MAKE_64BIT_MASK(12, 3)   // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_ABORTCLKS_CFIFO_SHIFT                           12
#define W218X_RBBM_CNTL_UNK15                                           BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_CNTL_UNK15_SHIFT                                     15
#define W218X_RBBM_CNTL_CPQ_DATA_SWAP                                   BIT(16)                  // Marvin map; writable on the W2182
#define W218X_RBBM_CNTL_CPQ_DATA_SWAP_SHIFT                             16
#define W218X_RBBM_CNTL_NO_ABORT_I2C                                    BIT(17)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_I2C_SHIFT                              17
#define W218X_RBBM_CNTL_NO_ABORT_E3                                     BIT(18)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_E3_SHIFT                               18
#define W218X_RBBM_CNTL_NO_ABORT_RTDMA                                  BIT(19)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_RTDMA_SHIFT                            19
#define W218X_RBBM_CNTL_NO_ABORT_SAB                                    BIT(20)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_SAB_SHIFT                              20
#define W218X_RBBM_CNTL_NO_ABORT_IDCT                                   BIT(21)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_IDCT_SHIFT                             21
#define W218X_RBBM_CNTL_NO_ABORT_USB                                    BIT(22)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_USB_SHIFT                              22
#define W218X_RBBM_CNTL_NO_ABORT_TS                                     BIT(23)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_TS_SHIFT                               23
#define W218X_RBBM_CNTL_NO_ABORT_CP                                     BIT(24)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_CP_SHIFT                               24
#define W218X_RBBM_CNTL_NO_ABORT_HI                                     BIT(25)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_HI_SHIFT                               25
#define W218X_RBBM_CNTL_NO_ABORT_SD                                     BIT(26)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_SD_SHIFT                               26
#define W218X_RBBM_CNTL_NO_ABORT_MC                                     BIT(27)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_MC_SHIFT                               27
#define W218X_RBBM_CNTL_NO_ABORT_BM                                     BIT(28)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_BM_SHIFT                               28
#define W218X_RBBM_CNTL_NO_ABORT_VIP                                    BIT(29)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_VIP_SHIFT                              29
#define W218X_RBBM_CNTL_NO_ABORT_DISP                                   BIT(30)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_DISP_SHIFT                             30
#define W218X_RBBM_CNTL_NO_ABORT_CG                                     BIT(31)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_RBBM_CNTL_NO_ABORT_CG_SHIFT                               31

/* Block soft resets; a pulse clears the internal state of a block and keeps its registers (ati-soft-reset); bit 20 holds media DSP 0 */
#define W218X_RBBM_SOFT_RESET                                           0x0148
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_CP                             BIT(0)                   // Command processor reset, see SOFT_RESET_HI; holding it silences the chip on the next MM register write (ati-control-bits)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_CP_SHIFT                       0
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_HI                             BIT(1)                   // Host interface reset; silences the chip until CFG_STATUS.SOFT_RESET when it follows SOFT_RESET_CP without a 2D operation in between, or comes together with SOFT_RESET_CP after an earlier SOFT_RESET_HI (ati-soft-reset)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_HI_SHIFT                       1
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_TS                             BIT(2)                   // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_TS_SHIFT                       2
#define W218X_RBBM_SOFT_RESET_JPEG                                      BIT(3)                   // JPEG reset; a pulse before each encode lets the output channel finish (ati-vip)
#define W218X_RBBM_SOFT_RESET_JPEG_SHIFT                                3
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_E3                             BIT(4)                   // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_E3_SHIFT                       4
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_E2                             BIT(5)                   // 2D engine reset; ends a running or hung operation at once (ati-soft-reset)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_E2_SHIFT                       5
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_USB                            BIT(6)                   // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_USB_SHIFT                      6
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_SD                             BIT(7)                   // SD core reset; also returns its registers to their reset values (ati-sd)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_SD_SHIFT                       7
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_MC                             BIT(8)                   // Memory controller reset; holding it silences the chip until CFG_STATUS.SOFT_RESET when memory is accessed (ati-control-bits)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_MC_SHIFT                       8
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_BM                             BIT(9)                   // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_BM_SHIFT                       9
#define W218X_RBBM_SOFT_RESET_VIP                                       BIT(10)                  // VIP reset; a pulse rearms capture after a stop in mid-frame (ati-vip)
#define W218X_RBBM_SOFT_RESET_VIP_SHIFT                                 10
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_DISP                           BIT(11)                  // Display reset; the CRTC stands still while it is held and runs on after the release (ati-control-bits)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_DISP_SHIFT                     11
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_CG                             BIT(12)                  // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_CG_SHIFT                       12
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_SAB                            BIT(13)                  // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_SAB_SHIFT                      13
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_I2C                            BIT(14)                  // Marvin map; holding it leaves the blocks working, but the chip goes silent after an I2C transfer is started (ati-control-bits)
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_I2C_SHIFT                      14
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_QSPI                           BIT(15)                  // Marvin map; writable on the W2182
#define W218X_RBBM_SOFT_RESET_SOFT_RESET_QSPI_SHIFT                     15
#define W218X_RBBM_SOFT_RESET_AUDIO                                     BIT(16)                  // Audio port reset; empties both queues and stops the buffers (ati-audio)
#define W218X_RBBM_SOFT_RESET_AUDIO_SHIFT                               16
#define W218X_RBBM_SOFT_RESET_UNK17                                     MAKE_64BIT_MASK(17, 3)   // Writable, reset 0x0
#define W218X_RBBM_SOFT_RESET_UNK17_SHIFT                               17
#define W218X_RBBM_SOFT_RESET_DSP0                                      BIT(20)                  // Hold media DSP 0 in reset
#define W218X_RBBM_SOFT_RESET_DSP0_SHIFT                                20
#define W218X_RBBM_SOFT_RESET_DSP1                                      BIT(21)                  // Hold media DSP 1 in reset; releasing it boots the core (ati-media)
#define W218X_RBBM_SOFT_RESET_DSP1_SHIFT                                21
#define W218X_RBBM_SOFT_RESET_UNK22                                     BIT(22)                  // Writable, reset 0
#define W218X_RBBM_SOFT_RESET_UNK22_SHIFT                               22
#define W218X_RBBM_SOFT_RESET_UNK23                                     MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RBBM_SOFT_RESET_UNK23_SHIFT                               23

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_14C                                                 0x014C

/* Function unknown. Reads 0; writing 1 to bit 2, 3 or 4 blocks the host until CFG_STATUS.SOFT_RESET or a copy at +0x4000 (ati-hang) */
#define W218X_MMREG_150                                                 0x0150

/* Not referenced by host firmware; ati-host checks its reset value; reset 0x800 */
#define W218X_MMREG_154                                                 0x0154
#define W218X_MMREG_154_UNK0                                            MAKE_64BIT_MASK(0, 10)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_154_UNK0_SHIFT                                      0
#define W218X_MMREG_154_UNK10                                           MAKE_64BIT_MASK(10, 22)  // Writable
#define W218X_MMREG_154_UNK10_SHIFT                                     10

/* Host firmware writes 0x244 with the display interfaces (ati_configure_display_interfaces) */
#define W218X_MMREG_158                                                 0x0158
#define W218X_MMREG_158_UNK0                                            MAKE_64BIT_MASK(0, 32)   // Written 0x244 by host firmware
#define W218X_MMREG_158_UNK0_SHIFT                                      0

/* Interrupt groups to keep off MM_INT0; GEN_INT_STATUS still latches; the firmware clears a bit to let a media DSP interrupt the host */
#define W218X_DSP_INT_MASK                                              0x015C
#define W218X_DSP_INT_MASK_CRTC_INT_MASK                                BIT(0)                   // VBLANK, VLINE, HWINT1, HWINT2, CLI and TFT-CLI frame interrupts (ati-irq, ati-irq-media, ati-gpio-interrupts)
#define W218X_DSP_INT_MASK_CRTC_INT_MASK_SHIFT                          0
#define W218X_DSP_INT_MASK_SD_INT_MASK                                  BIT(1)                   // SD interrupt (ati-irq-media)
#define W218X_DSP_INT_MASK_SD_INT_MASK_SHIFT                            1
#define W218X_DSP_INT_MASK_PM4_IDLE_INT_MASK                            BIT(2)                   // PM4_IDLE interrupt (ati-irq)
#define W218X_DSP_INT_MASK_PM4_IDLE_INT_MASK_SHIFT                      2
#define W218X_DSP_INT_MASK_DMA_INT_MASK                                 BIT(3)                   // Memory DMA interrupt (ati-dma)
#define W218X_DSP_INT_MASK_DMA_INT_MASK_SHIFT                           3
#define W218X_DSP_INT_MASK_UNK4                                         BIT(4)                   // No known interrupt
#define W218X_DSP_INT_MASK_UNK4_SHIFT                                   4
#define W218X_DSP_INT_MASK_I2C_INT_MASK                                 BIT(5)                   // I2C_DATA interrupt (ati-irq)
#define W218X_DSP_INT_MASK_I2C_INT_MASK_SHIFT                           5
#define W218X_DSP_INT_MASK_UNK6                                         BIT(6)                   // No known interrupt
#define W218X_DSP_INT_MASK_UNK6_SHIFT                                   6
#define W218X_DSP_INT_MASK_RB_WATERMARK_INT_MASK                        BIT(7)                   // RB_WATERMARK interrupt (ati-cp-registers)
#define W218X_DSP_INT_MASK_RB_WATERMARK_INT_MASK_SHIFT                  7
#define W218X_DSP_INT_MASK_UNK8                                         BIT(8)                   // No known interrupt
#define W218X_DSP_INT_MASK_UNK8_SHIFT                                   8
#define W218X_DSP_INT_MASK_RTDMA_INT_MASK                               BIT(9)                   // RTDMA interrupt (ati-irq-media)
#define W218X_DSP_INT_MASK_RTDMA_INT_MASK_SHIFT                         9
#define W218X_DSP_INT_MASK_UNK10                                        MAKE_64BIT_MASK(10, 4)   // No known interrupt
#define W218X_DSP_INT_MASK_UNK10_SHIFT                                  10
#define W218X_DSP_INT_MASK_DSP0_INT_MASK                                BIT(14)                  // DSP 0 interrupt (ati-dsp-control)
#define W218X_DSP_INT_MASK_DSP0_INT_MASK_SHIFT                          14
#define W218X_DSP_INT_MASK_UNK15                                        MAKE_64BIT_MASK(15, 11)  // No known interrupt
#define W218X_DSP_INT_MASK_UNK15_SHIFT                                  15
#define W218X_DSP_INT_MASK_DSP1_INT_MASK                                BIT(26)                  // DSP 1 interrupt (ati-dsp-control)
#define W218X_DSP_INT_MASK_DSP1_INT_MASK_SHIFT                          26
#define W218X_DSP_INT_MASK_UNK27                                        MAKE_64BIT_MASK(27, 4)   // No known interrupt
#define W218X_DSP_INT_MASK_UNK27_SHIFT                                  27
#define W218X_DSP_INT_MASK_GUI_IDLE_INT_MASK                            BIT(31)                  // GUI_IDLE interrupt (ati-irq)
#define W218X_DSP_INT_MASK_GUI_IDLE_INT_MASK_SHIFT                      31

/* Function unknown. Reads 0xBAD24661 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_16C                                                 0x016C

/* Function unknown. Read only or locked, reads 0x0CC05C46 after power-up */
#define W218X_MMREG_174                                                 0x0174

/* Function unknown. Read only or locked, reads 0x00001040 after power-up */
#define W218X_MMREG_178                                                 0x0178

/* Memory controller channel enables; the firmware sets EN_MEM_CH1 and EN_MEM_CH2 */
#define W218X_MEM_CNTL                                                  0x0180
#define W218X_MEM_CNTL_EN_MEM_CH0                                       BIT(0)                   // First 64 KiB of the SRAM; without it reads return the second block (ati-memory)
#define W218X_MEM_CNTL_EN_MEM_CH0_SHIFT                                 0
#define W218X_MEM_CNTL_EN_MEM_CH1                                       BIT(1)                   // Second 64 KiB of the SRAM; without it reads return the first block (ati-memory)
#define W218X_MEM_CNTL_EN_MEM_CH1_SHIFT                                 1
#define W218X_MEM_CNTL_EN_MEM_CH2                                       BIT(2)                   // Marvin map; writable on the W2182
#define W218X_MEM_CNTL_EN_MEM_CH2_SHIFT                                 2
#define W218X_MEM_CNTL_INT_MEM_MAPPING                                  BIT(3)                   // Marvin map; writable on the W2182
#define W218X_MEM_CNTL_INT_MEM_MAPPING_SHIFT                            3
#define W218X_MEM_CNTL_MC_CIF_CLEAN_DELAY                               MAKE_64BIT_MASK(4, 2)    // Marvin map; writable on the W2182
#define W218X_MEM_CNTL_MC_CIF_CLEAN_DELAY_SHIFT                         4
#define W218X_MEM_CNTL_UNK6                                             MAKE_64BIT_MASK(6, 5)    // Writable, reset 0xD
#define W218X_MEM_CNTL_UNK6_SHIFT                                       6
#define W218X_MEM_CNTL_UNK11                                            MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_CNTL_UNK11_SHIFT                                      11

/* Memory arbiter; no single bit stops a block (ati-control-bits) */
#define W218X_MEM_ARB                                                   0x0184
#define W218X_MEM_ARB_DISP_TIME_SLOT                                    MAKE_64BIT_MASK(0, 4)    // Marvin map; writable on the W2182
#define W218X_MEM_ARB_DISP_TIME_SLOT_SHIFT                              0
#define W218X_MEM_ARB_DISP_TIMER                                        MAKE_64BIT_MASK(4, 4)    // Marvin map; writable on the W2182
#define W218X_MEM_ARB_DISP_TIMER_SHIFT                                  4
#define W218X_MEM_ARB_ARB_OPTION                                        BIT(8)                   // Marvin map; writable on the W2182
#define W218X_MEM_ARB_ARB_OPTION_SHIFT                                  8
#define W218X_MEM_ARB_UNK9                                              BIT(9)                   // Writable, reset 0
#define W218X_MEM_ARB_UNK9_SHIFT                                        9
#define W218X_MEM_ARB_UNK10                                             MAKE_64BIT_MASK(10, 22)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_ARB_UNK10_SHIFT                                       10

/* Frame buffer location in the chip address space */
#define W218X_MC_FB_LOCATION                                            0x0188
#define W218X_MC_FB_LOCATION_MC_FB_START                                MAKE_64BIT_MASK(0, 16)   // Start address bits 23:8
#define W218X_MC_FB_LOCATION_MC_FB_START_SHIFT                          0
#define W218X_MC_FB_LOCATION_MC_FB_TOP                                  MAKE_64BIT_MASK(16, 16)  // Last address bits 23:8
#define W218X_MC_FB_LOCATION_MC_FB_TOP_SHIFT                            16

/* External SDRAM control */
#define W218X_MEM_EXT_CNTL                                              0x018C
#define W218X_MEM_EXT_CNTL_MEM_EXT_ENABLE                               BIT(0)                   // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_EXT_ENABLE_SHIFT                         0
#define W218X_MEM_EXT_CNTL_MEM_AP_ENABLE                                BIT(1)                   // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_AP_ENABLE_SHIFT                          1
#define W218X_MEM_EXT_CNTL_MEM_ADDR_MAPPING                             MAKE_64BIT_MASK(2, 2)    // Only bit 0 is writable; does not change the mapping of the 2 MiB SDRAM (measured with a probe)
#define W218X_MEM_EXT_CNTL_MEM_ADDR_MAPPING_SHIFT                       2
#define W218X_MEM_EXT_CNTL_MEM_WDOE_CNTL                                MAKE_64BIT_MASK(4, 2)    // Write data output timing; the in-package SDRAM needs 1 (ati-memory)
#define W218X_MEM_EXT_CNTL_MEM_WDOE_CNTL_SHIFT                          4
#define W218X_MEM_EXT_CNTL_MEM_WDOE_EXTEND                              BIT(6)                   // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_WDOE_EXTEND_SHIFT                        6
#define W218X_MEM_EXT_CNTL_UNK7                                         BIT(7)                   // 1 breaks the SDRAM writes (ati-memory)
#define W218X_MEM_EXT_CNTL_UNK7_SHIFT                                   7
#define W218X_MEM_EXT_CNTL_MEM_PAGE_TIMER                               MAKE_64BIT_MASK(8, 8)    // Changes only the speed (ati-memory)
#define W218X_MEM_EXT_CNTL_MEM_PAGE_TIMER_SHIFT                         8
#define W218X_MEM_EXT_CNTL_MEM_DYNAMIC_CKE                              BIT(16)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_DYNAMIC_CKE_SHIFT                        16
#define W218X_MEM_EXT_CNTL_MEM_SDRAM_TRI_EN                             BIT(17)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_SDRAM_TRI_EN_SHIFT                       17
#define W218X_MEM_EXT_CNTL_MEM_SELF_REFRESH_EN                          BIT(18)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_SELF_REFRESH_EN_SHIFT                    18
#define W218X_MEM_EXT_CNTL_MEM_POWER_DOWN                               BIT(19)                  // Power the SDRAM down; clearing it powers the SDRAM up
#define W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_SHIFT                         19
#define W218X_MEM_EXT_CNTL_MEM_HW_POWER_DOWN_EN                         BIT(20)                  // Changes only the speed (ati-memory)
#define W218X_MEM_EXT_CNTL_MEM_HW_POWER_DOWN_EN_SHIFT                   20
#define W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_STAT                          BIT(21)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_POWER_DOWN_STAT_SHIFT                    21
#define W218X_MEM_EXT_CNTL_UNK22                                        MAKE_64BIT_MASK(22, 3)   // Read timing; bit 1 breaks every second word (ati-memory)
#define W218X_MEM_EXT_CNTL_UNK22_SHIFT                                  22
#define W218X_MEM_EXT_CNTL_MEM_PD_MCK                                   BIT(25)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_PD_MCK_SHIFT                             25
#define W218X_MEM_EXT_CNTL_MEM_PD_MA                                    BIT(26)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_PD_MA_SHIFT                              26
#define W218X_MEM_EXT_CNTL_MEM_PD_MDQ                                   BIT(27)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_PD_MDQ_SHIFT                             27
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCK                             BIT(28)                  // 1 stops the SDRAM accesses (ati-memory)
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCK_SHIFT                       28
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MA                              BIT(29)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MA_SHIFT                        29
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCKE                            BIT(30)                  // 1 stops the SDRAM accesses (ati-memory)
#define W218X_MEM_EXT_CNTL_MEM_TRISTATE_MCKE_SHIFT                      30
#define W218X_MEM_EXT_CNTL_MEM_INVERT_MCK                               BIT(31)                  // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_CNTL_MEM_INVERT_MCK_SHIFT                         31

/* External SDRAM location in the chip address space */
#define W218X_MC_EXT_MEM_LOCATION                                       0x0190
#define W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_START                      MAKE_64BIT_MASK(0, 16)   // Start address bits 23:8; does not limit or move the window (ati-memory)
#define W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_START_SHIFT                0
#define W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_TOP                        MAKE_64BIT_MASK(16, 16)  // Last address bits 23:8; addresses after it are unmapped (ati-memory)
#define W218X_MC_EXT_MEM_LOCATION_MC_EXT_MEM_TOP_SHIFT                  16

/* External SDRAM timing; the firmware writes the refresh period to bits 31:24 */
#define W218X_MEM_EXT_TIMING_CNTL                                       0x0194
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRP                               MAKE_64BIT_MASK(0, 2)    // Precharge time; the largest value makes copies slower (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRP_SHIFT                         0
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRCD                              MAKE_64BIT_MASK(2, 2)    // Changes the time of a copy by up to 7 % in either direction, depending on the other accesses (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRCD_SHIFT                        2
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRAS                              MAKE_64BIT_MASK(4, 3)    // Wallaby map; no effect on the time of a copy from an idle SDRAM (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRAS_SHIFT                        4
#define W218X_MEM_EXT_TIMING_CNTL_UNK7                                  BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_EXT_TIMING_CNTL_UNK7_SHIFT                            7
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRRD                              MAKE_64BIT_MASK(8, 2)    // Wallaby map; no effect on the time of a copy from an idle SDRAM (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TRRD_SHIFT                        8
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TR2W                              MAKE_64BIT_MASK(10, 2)   // Read to write time; the largest value makes copies slower (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TR2W_SHIFT                        10
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TWR                               MAKE_64BIT_MASK(12, 2)   // Write recovery time; the largest value makes copies slower (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_SHIFT                         12
#define W218X_MEM_EXT_TIMING_CNTL_UNK14                                 MAKE_64BIT_MASK(14, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_EXT_TIMING_CNTL_UNK14_SHIFT                           14
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_MODE                          BIT(18)                  // Set makes copies slower (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_TWR_MODE_SHIFT                    18
#define W218X_MEM_EXT_TIMING_CNTL_UNK19                                 BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_EXT_TIMING_CNTL_UNK19_SHIFT                           19
#define W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_DIS                       BIT(20)                  // 1 stops the refresh and makes the accesses faster (ati-memory)
#define W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_DIS_SHIFT                 20
#define W218X_MEM_EXT_TIMING_CNTL_UNK21                                 MAKE_64BIT_MASK(21, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_EXT_TIMING_CNTL_UNK21_SHIFT                           21
#define W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_RATE                      MAKE_64BIT_MASK(24, 8)   // Wallaby map; writable on the W2182
#define W218X_MEM_EXT_TIMING_CNTL_MEM_REFRESH_RATE_SHIFT                24

/* External SDRAM mode register; the firmware pulses bit 31 to load it */
#define W218X_MEM_SDRAM_MODE_REG                                        0x0198
#define W218X_MEM_SDRAM_MODE_REG_MEM_MODE_REG                           MAKE_64BIT_MASK(0, 14)   // Wallaby map; writable on the W2182
#define W218X_MEM_SDRAM_MODE_REG_MEM_MODE_REG_SHIFT                     0
#define W218X_MEM_SDRAM_MODE_REG_UNK14                                  MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_SDRAM_MODE_REG_UNK14_SHIFT                            14
#define W218X_MEM_SDRAM_MODE_REG_MEM_READ_LATENCY                       MAKE_64BIT_MASK(16, 2)   // The in-package SDRAM needs 0 (ati-memory)
#define W218X_MEM_SDRAM_MODE_REG_MEM_READ_LATENCY_SHIFT                 16
#define W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_LATENCY                     MAKE_64BIT_MASK(18, 2)   // 2 breaks the SDRAM reads (ati-memory)
#define W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_LATENCY_SHIFT               18
#define W218X_MEM_SDRAM_MODE_REG_MEM_CAS_LATENCY                        MAKE_64BIT_MASK(20, 2)   // 0 and 3 work, 1 and 2 break every second word (ati-memory)
#define W218X_MEM_SDRAM_MODE_REG_MEM_CAS_LATENCY_SHIFT                  20
#define W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_EXTEND                      BIT(22)                  // 0 breaks the SDRAM reads (ati-memory)
#define W218X_MEM_SDRAM_MODE_REG_MEM_SCHMEN_EXTEND_SHIFT                22
#define W218X_MEM_SDRAM_MODE_REG_UNK23                                  BIT(23)                  // Writable, reset 0
#define W218X_MEM_SDRAM_MODE_REG_UNK23_SHIFT                            23
#define W218X_MEM_SDRAM_MODE_REG_DATA_BUS_32BIT                         BIT(24)                  // Moves the data in the SDRAM; a value works for data written with it (ati-memory)
#define W218X_MEM_SDRAM_MODE_REG_DATA_BUS_32BIT_SHIFT                   24
#define W218X_MEM_SDRAM_MODE_REG_UNK25                                  MAKE_64BIT_MASK(25, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_SDRAM_MODE_REG_UNK25_SHIFT                            25
#define W218X_MEM_SDRAM_MODE_REG_MEM_SDRAM_RESET                        BIT(31)                  // Wallaby map; writable on the W2182
#define W218X_MEM_SDRAM_MODE_REG_MEM_SDRAM_RESET_SHIFT                  31

/* External memory pad control */
#define W218X_MEM_IO_CNTL                                               0x019C
#define W218X_MEM_IO_CNTL_MEM_SN_MCK                                    MAKE_64BIT_MASK(0, 4)    // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SN_MCK_SHIFT                              0
#define W218X_MEM_IO_CNTL_MEM_SN_MA                                     MAKE_64BIT_MASK(4, 4)    // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SN_MA_SHIFT                               4
#define W218X_MEM_IO_CNTL_MEM_SN_MDQ                                    MAKE_64BIT_MASK(8, 4)    // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SN_MDQ_SHIFT                              8
#define W218X_MEM_IO_CNTL_MEM_SRN_MCK                                   BIT(12)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRN_MCK_SHIFT                             12
#define W218X_MEM_IO_CNTL_MEM_SRN_MA                                    BIT(13)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRN_MA_SHIFT                              13
#define W218X_MEM_IO_CNTL_MEM_SRN_MDQ                                   BIT(14)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRN_MDQ_SHIFT                             14
#define W218X_MEM_IO_CNTL_UNK15                                         BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_IO_CNTL_UNK15_SHIFT                                   15
#define W218X_MEM_IO_CNTL_MEM_SP_MCK                                    MAKE_64BIT_MASK(16, 4)   // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SP_MCK_SHIFT                              16
#define W218X_MEM_IO_CNTL_MEM_SP_MA                                     MAKE_64BIT_MASK(20, 4)   // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SP_MA_SHIFT                               20
#define W218X_MEM_IO_CNTL_MEM_SP_MDQ                                    MAKE_64BIT_MASK(24, 4)   // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SP_MDQ_SHIFT                              24
#define W218X_MEM_IO_CNTL_MEM_SRP_MCK                                   BIT(28)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRP_MCK_SHIFT                             28
#define W218X_MEM_IO_CNTL_MEM_SRP_MA                                    BIT(29)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRP_MA_SHIFT                              29
#define W218X_MEM_IO_CNTL_MEM_SRP_MDQ                                   BIT(30)                  // Wallaby map; writable on the W2182
#define W218X_MEM_IO_CNTL_MEM_SRP_MDQ_SHIFT                             30
#define W218X_MEM_IO_CNTL_UNK31                                         BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MEM_IO_CNTL_UNK31_SHIFT                                   31

/* External SDRAM geometry, set from OEM extMemCfg (asicextmemv1.cpp) */
#define W218X_MC_EXT_BLK_CNTL                                           0x01A0
#define W218X_MC_EXT_BLK_CNTL_UNK0                                      BIT(0)                   // 1 stops the SDRAM accesses and loses data (ati-memory)
#define W218X_MC_EXT_BLK_CNTL_UNK0_SHIFT                                0
#define W218X_MC_EXT_BLK_CNTL_UNK1                                      MAKE_64BIT_MASK(1, 7)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_EXT_BLK_CNTL_UNK1_SHIFT                                1
#define W218X_MC_EXT_BLK_CNTL_MEM_ENHIO_ENABLE                          BIT(8)                   // Open the enhanced IO window; without it the addresses are SRAM (ati-sd)
#define W218X_MC_EXT_BLK_CNTL_MEM_ENHIO_ENABLE_SHIFT                    8
#define W218X_MC_EXT_BLK_CNTL_UNK9                                      MAKE_64BIT_MASK(9, 7)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_EXT_BLK_CNTL_UNK9_SHIFT                                9
#define W218X_MC_EXT_BLK_CNTL_COL_BITS                                  MAKE_64BIT_MASK(16, 2)   // SDRAM column address bits minus 7
#define W218X_MC_EXT_BLK_CNTL_COL_BITS_SHIFT                            16
#define W218X_MC_EXT_BLK_CNTL_ROW_BITS                                  MAKE_64BIT_MASK(18, 2)   // SDRAM row address bits minus 9
#define W218X_MC_EXT_BLK_CNTL_ROW_BITS_SHIFT                            18
#define W218X_MC_EXT_BLK_CNTL_BANKS_4                                   BIT(20)                  // 0 for 2 banks, 1 for 4
#define W218X_MC_EXT_BLK_CNTL_BANKS_4_SHIFT                             20
#define W218X_MC_EXT_BLK_CNTL_UNK21                                     MAKE_64BIT_MASK(21, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_EXT_BLK_CNTL_UNK21_SHIFT                               21
#define W218X_MC_EXT_BLK_CNTL_EXT_MEM_CFG24                             BIT(24)                  // Moves the data in the SDRAM; a value works for data written with it (ati-memory)
#define W218X_MC_EXT_BLK_CNTL_EXT_MEM_CFG24_SHIFT                       24
#define W218X_MC_EXT_BLK_CNTL_UNK25                                     BIT(25)                  // 1 breaks the SDRAM reads (ati-memory)
#define W218X_MC_EXT_BLK_CNTL_UNK25_SHIFT                               25
#define W218X_MC_EXT_BLK_CNTL_UNK26                                     MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_EXT_BLK_CNTL_UNK26_SHIFT                               26

/* Memory controller built-in self test; no single bit stops a block (ati-control-bits) */
#define W218X_MC_BIST_CNTL                                              0x01A4
#define W218X_MC_BIST_CNTL_MC_BIST_CNTL                                 MAKE_64BIT_MASK(0, 16)   // Marvin map; writable on the W2182
#define W218X_MC_BIST_CNTL_MC_BIST_CNTL_SHIFT                           0
#define W218X_MC_BIST_CNTL_UNK16                                        MAKE_64BIT_MASK(16, 7)   // Writable, reset 0x0
#define W218X_MC_BIST_CNTL_UNK16_SHIFT                                  16
#define W218X_MC_BIST_CNTL_UNK23                                        MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_BIST_CNTL_UNK23_SHIFT                                  23

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_1A8                                                 0x01A8

/* MC_PERF_MON_CNTL in the Marvin map with the same writable bits; the counters at 0x1B4 stay 0 with every operation and period */
#define W218X_MMREG_1B0                                                 0x01B0

/* Memory controller status */
#define W218X_MC_STATUS                                                 0x01B8
#define W218X_MC_STATUS_MEM_POWER_UP_STAT                               BIT(0)                   // The SDRAM power-up has completed
#define W218X_MC_STATUS_MEM_POWER_UP_STAT_SHIFT                         0
#define W218X_MC_STATUS_MEM_POWER_DOWN_STAT                             BIT(1)                   // The SDRAM power-down has completed
#define W218X_MC_STATUS_MEM_POWER_DOWN_STAT_SHIFT                       1
#define W218X_MC_STATUS_UNK2                                            MAKE_64BIT_MASK(2, 4)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_STATUS_UNK2_SHIFT                                      2
#define W218X_MC_STATUS_ENHIO_MEM_BUSY_STAT                             BIT(6)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_MC_STATUS_ENHIO_MEM_BUSY_STAT_SHIFT                       6
#define W218X_MC_STATUS_UNK7                                            BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_STATUS_UNK7_SHIFT                                      7
#define W218X_MC_STATUS_INVALID_WRITE_STAT                              BIT(8)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_MC_STATUS_INVALID_WRITE_STAT_SHIFT                        8
#define W218X_MC_STATUS_INVALID_READ_STAT                               BIT(9)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_MC_STATUS_INVALID_READ_STAT_SHIFT                         9
#define W218X_MC_STATUS_READ_DATA_ERROR_STAT                            BIT(10)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_MC_STATUS_READ_DATA_ERROR_STAT_SHIFT                      10
#define W218X_MC_STATUS_UNK11                                           BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_STATUS_UNK11_SHIFT                                     11
#define W218X_MC_STATUS_INT_MEM_CH0_BUSY_STAT                           BIT(12)                  // 1 while the first 64 KiB of the SRAM are used (ati-dma)
#define W218X_MC_STATUS_INT_MEM_CH0_BUSY_STAT_SHIFT                     12
#define W218X_MC_STATUS_INT_MEM_CH1_BUSY_STAT                           BIT(13)                  // 1 while the second 64 KiB of the SRAM are used (ati-dma)
#define W218X_MC_STATUS_INT_MEM_CH1_BUSY_STAT_SHIFT                     13
#define W218X_MC_STATUS_INT_MEM_CH2_BUSY_STAT                           BIT(14)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_MC_STATUS_INT_MEM_CH2_BUSY_STAT_SHIFT                     14
#define W218X_MC_STATUS_UNK15                                           BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_STATUS_UNK15_SHIFT                                     15
#define W218X_MC_STATUS_UNK16                                           MAKE_64BIT_MASK(16, 2)   // Reads 1 after writing ones or zeros
#define W218X_MC_STATUS_UNK16_SHIFT                                     16
#define W218X_MC_STATUS_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MC_STATUS_UNK18_SHIFT                                     18

/* Enhanced IO and SD location in the chip address space */
#define W218X_MC_ENHIO_MEM_LOCATION                                     0x01C0
#define W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_START                  MAKE_64BIT_MASK(0, 16)   // Start address bits 23:8
#define W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_START_SHIFT            0
#define W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_TOP                    MAKE_64BIT_MASK(16, 16)  // Last address bits 23:8
#define W218X_MC_ENHIO_MEM_LOCATION_MC_ENHIO_MEM_TOP_SHIFT              16

/* Memory controller debug; the power test toggles bit 0 */
#define W218X_MC_DEBUG                                                  0x01C4
#define W218X_MC_DEBUG_UNK0                                             BIT(0)                   // Set by ati_set_power_state for standby, cleared on wake; no effect on the accesses that wake the chip
#define W218X_MC_DEBUG_UNK0_SHIFT                                       0
#define W218X_MC_DEBUG_UNK1                                             MAKE_64BIT_MASK(1, 27)   // Writable, reset 0x7
#define W218X_MC_DEBUG_UNK1_SHIFT                                       1
#define W218X_MC_DEBUG_MC_DEBUG_SEL                                     MAKE_64BIT_MASK(28, 4)   // Marvin map; writable on the W2182
#define W218X_MC_DEBUG_MC_DEBUG_SEL_SHIFT                               28

/* Not referenced by host firmware; ati-host checks its reset value; reset 0x1080 */
#define W218X_MMREG_1C8                                                 0x01C8
#define W218X_MMREG_1C8_UNK0                                            MAKE_64BIT_MASK(0, 16)   // Writable
#define W218X_MMREG_1C8_UNK0_SHIFT                                      0
#define W218X_MMREG_1C8_UNK16                                           MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_1C8_UNK16_SHIFT                                     16

/* External memory control, written after the SDRAM is ready: bits 29:24 and 23:8 = 0x03826A3C pattern */
#define W218X_MMREG_1CC                                                 0x01CC
#define W218X_MMREG_1CC_UNK0                                            MAKE_64BIT_MASK(0, 6)    // Changes only the speed of the SDRAM (ati-memory)
#define W218X_MMREG_1CC_UNK0_SHIFT                                      0
#define W218X_MMREG_1CC_UNK6                                            MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_1CC_UNK6_SHIFT                                      6
#define W218X_MMREG_1CC_UNK8                                            MAKE_64BIT_MASK(8, 16)   // Changes only the speed of the SDRAM (ati-memory)
#define W218X_MMREG_1CC_UNK8_SHIFT                                      8
#define W218X_MMREG_1CC_UNK24                                           MAKE_64BIT_MASK(24, 7)   // Bits 1:0: 0 to 3 make the SDRAM accesses faster (ati-memory); bits 6:2 have no effect
#define W218X_MMREG_1CC_UNK24_SHIFT                                     24
#define W218X_MMREG_1CC_UNK31                                           BIT(31)                  // 1 makes the SDRAM accesses faster (ati-memory)
#define W218X_MMREG_1CC_UNK31_SHIFT                                     31

/* Function unknown; no effect on the access counters of MMREG_1D4 to MMREG_1EC */
#define W218X_MMREG_1D0                                                 0x01D0

/* Counts the 32-bit writes of the host in a memory window in MMREG_1E4.COUNT_LO; writes of the DMA, the 2D engine and the media DSPs do not count (ati-memory) */
#define W218X_MMREG_1D4                                                 0x01D4
#define W218X_MMREG_1D4_FIRST                                           MAKE_64BIT_MASK(0, 22)   // First word of the window, address bits 23:2
#define W218X_MMREG_1D4_FIRST_SHIFT                                     0
#define W218X_MMREG_1D4_UNK22                                           MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1D4_UNK22_SHIFT                                     22
#define W218X_MMREG_1D4_SIZE                                            MAKE_64BIT_MASK(24, 3)   // The window has 1 KiB << SIZE
#define W218X_MMREG_1D4_SIZE_SHIFT                                      24
#define W218X_MMREG_1D4_UNK27                                           MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1D4_UNK27_SHIFT                                     27
#define W218X_MMREG_1D4_EN                                              BIT(31)                  // Count; 0 clears the counter
#define W218X_MMREG_1D4_EN_SHIFT                                        31

/* Counts the 32-bit writes of the host in a memory window in MMREG_1E4.COUNT_HI; writes of the DMA, the 2D engine and the media DSPs do not count (ati-memory) */
#define W218X_MMREG_1D8                                                 0x01D8
#define W218X_MMREG_1D8_FIRST                                           MAKE_64BIT_MASK(0, 22)   // First word of the window, address bits 23:2
#define W218X_MMREG_1D8_FIRST_SHIFT                                     0
#define W218X_MMREG_1D8_UNK22                                           MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1D8_UNK22_SHIFT                                     22
#define W218X_MMREG_1D8_SIZE                                            MAKE_64BIT_MASK(24, 3)   // The window has 1 KiB << SIZE
#define W218X_MMREG_1D8_SIZE_SHIFT                                      24
#define W218X_MMREG_1D8_UNK27                                           MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1D8_UNK27_SHIFT                                     27
#define W218X_MMREG_1D8_EN                                              BIT(31)                  // Count; 0 clears the counter
#define W218X_MMREG_1D8_EN_SHIFT                                        31

/* Counts the 32-bit writes of the host in a memory window in MMREG_1E8.COUNT_LO; writes of the DMA, the 2D engine and the media DSPs do not count (ati-memory) */
#define W218X_MMREG_1DC                                                 0x01DC
#define W218X_MMREG_1DC_FIRST                                           MAKE_64BIT_MASK(0, 22)   // First word of the window, address bits 23:2
#define W218X_MMREG_1DC_FIRST_SHIFT                                     0
#define W218X_MMREG_1DC_UNK22                                           MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1DC_UNK22_SHIFT                                     22
#define W218X_MMREG_1DC_SIZE                                            MAKE_64BIT_MASK(24, 3)   // The window has 1 KiB << SIZE
#define W218X_MMREG_1DC_SIZE_SHIFT                                      24
#define W218X_MMREG_1DC_UNK27                                           MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1DC_UNK27_SHIFT                                     27
#define W218X_MMREG_1DC_EN                                              BIT(31)                  // Count; 0 clears the counter
#define W218X_MMREG_1DC_EN_SHIFT                                        31

/* Counts the 32-bit writes of the host in a memory window in MMREG_1E8.COUNT_HI; writes of the DMA, the 2D engine and the media DSPs do not count (ati-memory) */
#define W218X_MMREG_1E0                                                 0x01E0
#define W218X_MMREG_1E0_FIRST                                           MAKE_64BIT_MASK(0, 22)   // First word of the window, address bits 23:2
#define W218X_MMREG_1E0_FIRST_SHIFT                                     0
#define W218X_MMREG_1E0_UNK22                                           MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1E0_UNK22_SHIFT                                     22
#define W218X_MMREG_1E0_SIZE                                            MAKE_64BIT_MASK(24, 3)   // The window has 1 KiB << SIZE
#define W218X_MMREG_1E0_SIZE_SHIFT                                      24
#define W218X_MMREG_1E0_UNK27                                           MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1E0_UNK27_SHIFT                                     27
#define W218X_MMREG_1E0_EN                                              BIT(31)                  // Count; 0 clears the counter
#define W218X_MMREG_1E0_EN_SHIFT                                        31

/* Access counters of MMREG_1D4 and MMREG_1D8, read only */
#define W218X_MMREG_1E4                                                 0x01E4
#define W218X_MMREG_1E4_COUNT_LO                                        MAKE_64BIT_MASK(0, 16)   // Wraps at 65536
#define W218X_MMREG_1E4_COUNT_LO_SHIFT                                  0
#define W218X_MMREG_1E4_COUNT_HI                                        MAKE_64BIT_MASK(16, 16)  // Wraps at 65536
#define W218X_MMREG_1E4_COUNT_HI_SHIFT                                  16

/* Access counters of MMREG_1DC and MMREG_1E0, read only */
#define W218X_MMREG_1E8                                                 0x01E8
#define W218X_MMREG_1E8_COUNT_LO                                        MAKE_64BIT_MASK(0, 16)   // Wraps at 65536
#define W218X_MMREG_1E8_COUNT_LO_SHIFT                                  0
#define W218X_MMREG_1E8_COUNT_HI                                        MAKE_64BIT_MASK(16, 16)  // Wraps at 65536
#define W218X_MMREG_1E8_COUNT_HI_SHIFT                                  16

/* Counts the 32-bit reads of the host in a memory window in MMREG_1F0, like MMREG_1D4 (ati-memory) */
#define W218X_MMREG_1EC                                                 0x01EC
#define W218X_MMREG_1EC_FIRST                                           MAKE_64BIT_MASK(0, 22)   // First word of the window, address bits 23:2
#define W218X_MMREG_1EC_FIRST_SHIFT                                     0
#define W218X_MMREG_1EC_UNK22                                           MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1EC_UNK22_SHIFT                                     22
#define W218X_MMREG_1EC_SIZE                                            MAKE_64BIT_MASK(24, 3)   // The window has 1 KiB << SIZE
#define W218X_MMREG_1EC_SIZE_SHIFT                                      24
#define W218X_MMREG_1EC_UNK27                                           MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_1EC_UNK27_SHIFT                                     27
#define W218X_MMREG_1EC_EN                                              BIT(31)                  // Count; 0 clears the counter
#define W218X_MMREG_1EC_EN_SHIFT                                        31

/* Access counter of MMREG_1EC, read only */
#define W218X_MMREG_1F0                                                 0x01F0

/* External memory control, written after the SDRAM is ready */
#define W218X_MMREG_1F4                                                 0x01F4
#define W218X_MMREG_1F4_UNK0                                            MAKE_64BIT_MASK(0, 4)    // Written 1 at SDRAM init
#define W218X_MMREG_1F4_UNK0_SHIFT                                      0
#define W218X_MMREG_1F4_UNK4                                            MAKE_64BIT_MASK(4, 4)    // Set to 0xF at SDRAM init
#define W218X_MMREG_1F4_UNK4_SHIFT                                      4
#define W218X_MMREG_1F4_UNK8                                            MAKE_64BIT_MASK(8, 10)   // Written 0x1FA at SDRAM init
#define W218X_MMREG_1F4_UNK8_SHIFT                                      8
#define W218X_MMREG_1F4_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_1F4_UNK18_SHIFT                                     18

/* Not referenced by host firmware; ati-host checks its reset value; reset 0x1FA00, the same as MMREG_1F4 */
#define W218X_MMREG_1F8                                                 0x01F8
#define W218X_MMREG_1F8_UNK0                                            MAKE_64BIT_MASK(0, 18)   // Writable
#define W218X_MMREG_1F8_UNK0_SHIFT                                      0
#define W218X_MMREG_1F8_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_1F8_UNK18_SHIFT                                     18

/* Interrupt enables */
#define W218X_GEN_INT_CNTL                                              0x0200
#define W218X_GEN_INT_CNTL_CRTC_VBLANK_INT_EN                           BIT(0)                   // Drive MM_INT0 while CRTC_VBLANK_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_CRTC_VBLANK_INT_EN_SHIFT                     0
#define W218X_GEN_INT_CNTL_CRTC_VLINE_INT_EN                            BIT(1)                   // Drive MM_INT0 while CRTC_VLINE_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_CRTC_VLINE_INT_EN_SHIFT                      1
#define W218X_GEN_INT_CNTL_CRTC_HWINT1_INT_EN                           BIT(2)                   // Drive MM_INT0 while CRTC_HWINT1_STAT is set (ati-gpio-interrupts)
#define W218X_GEN_INT_CNTL_CRTC_HWINT1_INT_EN_SHIFT                     2
#define W218X_GEN_INT_CNTL_CRTC_HWINT2_INT_EN                           BIT(3)                   // Drive MM_INT0 while CRTC_HWINT2_STAT is set (ati-gpio-interrupts)
#define W218X_GEN_INT_CNTL_CRTC_HWINT2_INT_EN_SHIFT                     3
#define W218X_GEN_INT_CNTL_USB_MAIN_INT_EN                              BIT(4)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_CNTL_USB_MAIN_INT_EN_SHIFT                        4
#define W218X_GEN_INT_CNTL_USB_TOP_INT_EN                               BIT(5)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_CNTL_USB_TOP_INT_EN_SHIFT                         5
#define W218X_GEN_INT_CNTL_USB_FUNC_INT_EN                              BIT(6)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_CNTL_USB_FUNC_INT_EN_SHIFT                        6
#define W218X_GEN_INT_CNTL_USB_HOST_INT_EN                              BIT(7)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_CNTL_USB_HOST_INT_EN_SHIFT                        7
#define W218X_GEN_INT_CNTL_TS_EVENT_INT_EN                              BIT(8)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_CNTL_TS_EVENT_INT_EN_SHIFT                        8
#define W218X_GEN_INT_CNTL_UNK9                                         BIT(9)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_CNTL_UNK9_SHIFT                                   9
#define W218X_GEN_INT_CNTL_I2C_DATA_INT_EN                              BIT(10)                  // Drive MM_INT0 while I2C_DATA_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_I2C_DATA_INT_EN_SHIFT                        10
#define W218X_GEN_INT_CNTL_CLI_ACTIVE_INT_EN                            BIT(11)                  // Drive MM_INT0 while CLI_ACTIVE_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_CLI_ACTIVE_INT_EN_SHIFT                      11
#define W218X_GEN_INT_CNTL_UNK12                                        BIT(12)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_CNTL_UNK12_SHIFT                                  12
#define W218X_GEN_INT_CNTL_UNK13                                        BIT(13)                  // Writable, reset 0
#define W218X_GEN_INT_CNTL_UNK13_SHIFT                                  13
#define W218X_GEN_INT_CNTL_DSP0_INT_EN                                  BIT(14)                  // Drive MM_INT0 while DSP0_INT_STAT is set
#define W218X_GEN_INT_CNTL_DSP0_INT_EN_SHIFT                            14
#define W218X_GEN_INT_CNTL_UNK15                                        MAKE_64BIT_MASK(15, 2)   // Writable, reset 0x0
#define W218X_GEN_INT_CNTL_UNK15_SHIFT                                  15
#define W218X_GEN_INT_CNTL_VIP_INT_EN                                   BIT(17)                  // Marvin map; writable on the W2182
#define W218X_GEN_INT_CNTL_VIP_INT_EN_SHIFT                             17
#define W218X_GEN_INT_CNTL_RTDMA_INT_EN                                 BIT(18)                  // Drive MM_INT0 while JPEG_STAT is set (ati-irq-media)
#define W218X_GEN_INT_CNTL_RTDMA_INT_EN_SHIFT                           18
#define W218X_GEN_INT_CNTL_GUI_IDLE_INT_EN                              BIT(19)                  // Drive MM_INT0 while GUI_IDLE_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_GUI_IDLE_INT_EN_SHIFT                        19
#define W218X_GEN_INT_CNTL_RB_WATERMARK_INT_EN                          BIT(20)                  // Drive MM_INT0 while RB_WATERMARK_STAT is set (ati-cp-registers)
#define W218X_GEN_INT_CNTL_RB_WATERMARK_INT_EN_SHIFT                    20
#define W218X_GEN_INT_CNTL_TFT_CLI_FRAME_INT_EN                         BIT(21)                  // Drive MM_INT0 while TFT_CLI_FRAME_STAT is set (ati-irq-media)
#define W218X_GEN_INT_CNTL_TFT_CLI_FRAME_INT_EN_SHIFT                   21
#define W218X_GEN_INT_CNTL_UNK22                                        BIT(22)                  // Writable, reset 0
#define W218X_GEN_INT_CNTL_UNK22_SHIFT                                  22
#define W218X_GEN_INT_CNTL_UNK23                                        MAKE_64BIT_MASK(23, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_CNTL_UNK23_SHIFT                                  23
#define W218X_GEN_INT_CNTL_SD_INT_EN                                    BIT(25)                  // Drive MM_INT0 while SD_INT is set (ati-irq-media)
#define W218X_GEN_INT_CNTL_SD_INT_EN_SHIFT                              25
#define W218X_GEN_INT_CNTL_DSP1_INT_EN                                  BIT(26)                  // Drive MM_INT0 while DSP1_INT_STAT is set (ati-media)
#define W218X_GEN_INT_CNTL_DSP1_INT_EN_SHIFT                            26
#define W218X_GEN_INT_CNTL_UNK27                                        BIT(27)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_CNTL_UNK27_SHIFT                                  27
#define W218X_GEN_INT_CNTL_PM4_IDLE_INT_EN                              BIT(28)                  // Drive MM_INT0 while PM4_IDLE_INT_STAT is set (ati-irq)
#define W218X_GEN_INT_CNTL_PM4_IDLE_INT_EN_SHIFT                        28
#define W218X_GEN_INT_CNTL_QSPI_INT_EN                                  BIT(29)                  // Marvin map; writable on the W2182
#define W218X_GEN_INT_CNTL_QSPI_INT_EN_SHIFT                            29
#define W218X_GEN_INT_CNTL_DMA_INT_EN                                   BIT(30)                  // Drive MM_INT0 while DMA_STAT is set (ati-dma)
#define W218X_GEN_INT_CNTL_DMA_INT_EN_SHIFT                             30
#define W218X_GEN_INT_CNTL_UNK31                                        BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_CNTL_UNK31_SHIFT                                  31

/* Interrupt status; writing 1 acknowledges */
#define W218X_GEN_INT_STATUS                                            0x0204
#define W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT                           BIT(0)                   // End or start of the vertical blank, see DISP_INT_CNTL.VBLANK_INT_POL
#define W218X_GEN_INT_STATUS_CRTC_VBLANK_STAT_SHIFT                     0
#define W218X_GEN_INT_STATUS_CRTC_VLINE_STAT                            BIT(1)                   // Line DISP_INT_CNTL.VLINE_INT_POS
#define W218X_GEN_INT_STATUS_CRTC_VLINE_STAT_SHIFT                      1
#define W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT                           BIT(2)                   // The edge selected by HW_INT.HWINT1_POL on GPIO HWINT1_POS, set also while disabled (ati-gpio-interrupts)
#define W218X_GEN_INT_STATUS_CRTC_HWINT1_STAT_SHIFT                     2
#define W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT                           BIT(3)                   // The edge selected by HW_INT.HWINT2_POL on GPIO HWINT2_POS, set also while disabled (ati-gpio-interrupts)
#define W218X_GEN_INT_STATUS_CRTC_HWINT2_STAT_SHIFT                     3
#define W218X_GEN_INT_STATUS_USB_MAIN_STAT                              BIT(4)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_USB_MAIN_STAT_SHIFT                        4
#define W218X_GEN_INT_STATUS_USB_TOP_STAT                               BIT(5)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_USB_TOP_STAT_SHIFT                         5
#define W218X_GEN_INT_STATUS_USB_FUNC_STAT                              BIT(6)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_USB_FUNC_STAT_SHIFT                        6
#define W218X_GEN_INT_STATUS_USB_HOST_STAT                              BIT(7)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_USB_HOST_STAT_SHIFT                        7
#define W218X_GEN_INT_STATUS_TS_EVENT_STAT                              BIT(8)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_TS_EVENT_STAT_SHIFT                        8
#define W218X_GEN_INT_STATUS_UNK9                                       BIT(9)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK9_SHIFT                                 9
#define W218X_GEN_INT_STATUS_I2C_DATA_STAT                              BIT(10)                  // An I2C transfer ended, with or without an acknowledge; set only while I2C_DATA_INT_EN is set (ati-irq)
#define W218X_GEN_INT_STATUS_I2C_DATA_STAT_SHIFT                        10
#define W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT                            BIT(11)                  // CLI transfer done
#define W218X_GEN_INT_STATUS_CLI_ACTIVE_STAT_SHIFT                      11
#define W218X_GEN_INT_STATUS_I2C_BUSY                                   BIT(12)                  // 1 while I2C_CNTL_0.I2C_GO is set, also when the source is disabled (ati-irq)
#define W218X_GEN_INT_STATUS_I2C_BUSY_SHIFT                             12
#define W218X_GEN_INT_STATUS_UNK13                                      BIT(13)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK13_SHIFT                                13
#define W218X_GEN_INT_STATUS_DSP0_INT_STAT                              BIT(14)                  // Media DSP 0 interrupt: latched by an event enabled in DSP0_CTRL_INT_ENABLE (ati-dsp-control)
#define W218X_GEN_INT_STATUS_DSP0_INT_STAT_SHIFT                        14
#define W218X_GEN_INT_STATUS_UNK15                                      MAKE_64BIT_MASK(15, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK15_SHIFT                                15
#define W218X_GEN_INT_STATUS_VIP_STAT                                   BIT(17)                  // Marvin map; camera captures never set it (ati-irq-media)
#define W218X_GEN_INT_STATUS_VIP_STAT_SHIFT                             17
#define W218X_GEN_INT_STATUS_JPEG_STAT                                  BIT(18)                  // An RTDMA channel with INT_CNTRL.INT_EN finished a buffer; all channels share the bit (ati-vip checks the end of a JPEG encode)
#define W218X_GEN_INT_STATUS_JPEG_STAT_SHIFT                            18
#define W218X_GEN_INT_STATUS_GUI_IDLE_STAT                              BIT(19)                  // Engine idle; set after the CP has processed the ring (Marvin GEN_INT_STATUS layout)
#define W218X_GEN_INT_STATUS_GUI_IDLE_STAT_SHIFT                        19
#define W218X_GEN_INT_STATUS_RB_WATERMARK_STAT                          BIT(20)                  // More of the ring waits than CP_RB_CNTL.RB_WATERMARK; stays after the ring is empty until acknowledged (ati-cp-registers)
#define W218X_GEN_INT_STATUS_RB_WATERMARK_STAT_SHIFT                    20
#define W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT                         BIT(21)                  // A triggered TFT-CLI frame is sent; stays 0 when the pixel clock overruns the panel bus (ati-display), but a small overrun loses pixels and still sets it
#define W218X_GEN_INT_STATUS_TFT_CLI_FRAME_STAT_SHIFT                   21
#define W218X_GEN_INT_STATUS_UNK22                                      MAKE_64BIT_MASK(22, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK22_SHIFT                                22
#define W218X_GEN_INT_STATUS_SD_INT                                     BIT(25)                  // An unmasked SD core event, set also without SD_INT_EN; stays until the event and then this bit are cleared (ati-sd)
#define W218X_GEN_INT_STATUS_SD_INT_SHIFT                               25
#define W218X_GEN_INT_STATUS_DSP1_INT_STAT                              BIT(26)                  // Media DSP 1 interrupt: latched by an event enabled in DSP1_CTRL_INT_ENABLE (ati-dsp-control)
#define W218X_GEN_INT_STATUS_DSP1_INT_STAT_SHIFT                        26
#define W218X_GEN_INT_STATUS_UNK27                                      BIT(27)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK27_SHIFT                                27
#define W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT                          BIT(28)                  // Command processor idle
#define W218X_GEN_INT_STATUS_PM4_IDLE_INT_STAT_SHIFT                    28
#define W218X_GEN_INT_STATUS_QSPI_INT_STAT                              BIT(29)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_GEN_INT_STATUS_QSPI_INT_STAT_SHIFT                        29
#define W218X_GEN_INT_STATUS_DMA_STAT                                   BIT(30)                  // The memory DMA finished a table whose last descriptor has no INTDIS, set also while disabled (ati-dma)
#define W218X_GEN_INT_STATUS_DMA_STAT_SHIFT                             30
#define W218X_GEN_INT_STATUS_UNK31                                      BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_INT_STATUS_UNK31_SHIFT                                31

/* Ring buffer control */
#define W218X_CP_RB_CNTL                                                0x0210
#define W218X_CP_RB_CNTL_RB_BUFSZ                                       MAKE_64BIT_MASK(0, 6)    // Ring size, 2^(RB_BUFSZ + 1) dwords
#define W218X_CP_RB_CNTL_RB_BUFSZ_SHIFT                                 0
#define W218X_CP_RB_CNTL_RB_WATERMARK                                   MAKE_64BIT_MASK(6, 2)    // RB_WATERMARK_STAT is set when 1/2, 3/4, 7/8 or 15/16 of the ring waits outside of the 16 dword queue (ati-cp-registers)
#define W218X_CP_RB_CNTL_RB_WATERMARK_SHIFT                             6
#define W218X_CP_RB_CNTL_RB_BLKSZ                                       MAKE_64BIT_MASK(8, 6)    // CP_RB_RPTR_ADDR is written every 2^(RB_BLKSZ + 1) dwords and when the CP becomes idle (ati-cp-registers)
#define W218X_CP_RB_CNTL_RB_BLKSZ_SHIFT                                 8
#define W218X_CP_RB_CNTL_UNK14                                          MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_CNTL_UNK14_SHIFT                                    14
#define W218X_CP_RB_CNTL_BUF_SWAP                                       MAKE_64BIT_MASK(16, 2)   // No effect on a ring in the SRAM
#define W218X_CP_RB_CNTL_BUF_SWAP_SHIFT                                 16
#define W218X_CP_RB_CNTL_MAX_FETCH                                      MAKE_64BIT_MASK(18, 2)   // 2 stops the ring reads; 0, 1 and 3 work, 1 is about 20 % slower (ati-cp-registers)
#define W218X_CP_RB_CNTL_MAX_FETCH_SHIFT                                18
#define W218X_CP_RB_CNTL_UNK20                                          MAKE_64BIT_MASK(20, 7)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_CNTL_UNK20_SHIFT                                    20
#define W218X_CP_RB_CNTL_RB_NO_UPDATE                                   BIT(27)                  // Do not write the read pointer back to memory
#define W218X_CP_RB_CNTL_RB_NO_UPDATE_SHIFT                             27
#define W218X_CP_RB_CNTL_UNK28                                          MAKE_64BIT_MASK(28, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_CNTL_UNK28_SHIFT                                    28
#define W218X_CP_RB_CNTL_RB_RPTR_WR_ENA                                 BIT(31)                  // Let CP_RB_RPTR_WR set the read pointer (ati-cp-registers)
#define W218X_CP_RB_CNTL_RB_RPTR_WR_ENA_SHIFT                           31

/* Ring buffer base address */
#define W218X_CP_RB_BASE                                                0x0214
#define W218X_CP_RB_BASE_UNK0                                           MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_BASE_UNK0_SHIFT                                     0
#define W218X_CP_RB_BASE_RB_BASE                                        MAKE_64BIT_MASK(2, 22)   // Chip address bits 23:2
#define W218X_CP_RB_BASE_RB_BASE_SHIFT                                  2
#define W218X_CP_RB_BASE_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_BASE_UNK24_SHIFT                                    24

/* Where the CP writes its read pointer, see CP_RB_CNTL.RB_BLKSZ (ati-cp-registers) */
#define W218X_CP_RB_RPTR_ADDR                                           0x0218
#define W218X_CP_RB_RPTR_ADDR_RB_RPTR_SWAP                              MAKE_64BIT_MASK(0, 2)    // No effect on the word in the SRAM
#define W218X_CP_RB_RPTR_ADDR_RB_RPTR_SWAP_SHIFT                        0
#define W218X_CP_RB_RPTR_ADDR_RB_RPTR_ADDR                              MAKE_64BIT_MASK(2, 22)   // Chip address bits 23:2
#define W218X_CP_RB_RPTR_ADDR_RB_RPTR_ADDR_SHIFT                        2
#define W218X_CP_RB_RPTR_ADDR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_RPTR_ADDR_UNK24_SHIFT                               24

/* Ring buffer read pointer in dwords; CSQ_MODE OFF or a write of CP_RB_BASE clears it */
#define W218X_CP_RB_RPTR                                                0x021C
#define W218X_CP_RB_RPTR_RB_RPTR                                        MAKE_64BIT_MASK(0, 23)   // Next dword to read
#define W218X_CP_RB_RPTR_RB_RPTR_SHIFT                                  0
#define W218X_CP_RB_RPTR_UNK23                                          MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_RPTR_UNK23_SHIFT                                    23

/* Ring buffer write pointer in dwords */
#define W218X_CP_RB_WPTR                                                0x0220
#define W218X_CP_RB_WPTR_RB_WPTR                                        MAKE_64BIT_MASK(0, 23)   // Dword after the last one
#define W218X_CP_RB_WPTR_RB_WPTR_SHIFT                                  0
#define W218X_CP_RB_WPTR_UNK23                                          MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_WPTR_UNK23_SHIFT                                    23

/* Indirect buffer address */
#define W218X_CP_IB_BASE                                                0x0228
#define W218X_CP_IB_BASE_UNK0                                           MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_IB_BASE_UNK0_SHIFT                                     0
#define W218X_CP_IB_BASE_IB_BASE                                        MAKE_64BIT_MASK(2, 22)   // Chip address bits 23:2
#define W218X_CP_IB_BASE_IB_BASE_SHIFT                                  2
#define W218X_CP_IB_BASE_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_IB_BASE_UNK24_SHIFT                                    24

/* Indirect buffer size in dwords; writing it runs the buffer, reads 0 once consumed */
#define W218X_CP_IB_BUFSZ                                               0x022C
#define W218X_CP_IB_BUFSZ_IB_BUFSZ                                      MAKE_64BIT_MASK(0, 23)   // Marvin map; reads 0 after writes on the W2182
#define W218X_CP_IB_BUFSZ_IB_BUFSZ_SHIFT                                0
#define W218X_CP_IB_BUFSZ_UNK23                                         MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_IB_BUFSZ_UNK23_SHIFT                                   23

/* Command stream queue control */
#define W218X_CP_CSQ_CNTL                                               0x0230
#define W218X_CP_CSQ_CNTL_CSQ_CNT_PRIMARY                               MAKE_64BIT_MASK(0, 8)    // Free places in the ring queue, 15 when idle; read only (ati-cp-registers)
#define W218X_CP_CSQ_CNTL_CSQ_CNT_PRIMARY_SHIFT                         0
#define W218X_CP_CSQ_CNTL_CSQ_CNT_INDIRECT                              MAKE_64BIT_MASK(8, 8)    // Free places in the indirect buffer queue, 15 when idle; read only (ati-cp-registers)
#define W218X_CP_CSQ_CNTL_CSQ_CNT_INDIRECT_SHIFT                        8
#define W218X_CP_CSQ_CNTL_UNK16                                         MAKE_64BIT_MASK(16, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_CSQ_CNTL_UNK16_SHIFT                                   16
#define W218X_CP_CSQ_CNTL_CSQ_MODE                                      MAKE_64BIT_MASK(28, 4)   // Queue mode; OFF clears CP_RB_RPTR and drops the queued words; the 21 words already taken still execute (ati-cp-ring)
#define W218X_CP_CSQ_CNTL_CSQ_MODE_SHIFT                                28
#define W218X_CP_CSQ_CNTL_CSQ_MODE_OFF                                  0x0
#define W218X_CP_CSQ_CNTL_CSQ_MODE_RING_INDIRECT                        0x80000000

/* Micro engine control */
#define W218X_CP_ME_CNTL                                                0x0240
#define W218X_CP_ME_CNTL_ME_STAT                                        MAKE_64BIT_MASK(0, 16)   // Internal state selected by ME_STATMUX
#define W218X_CP_ME_CNTL_ME_STAT_SHIFT                                  0
#define W218X_CP_ME_CNTL_ME_STATMUX                                     MAKE_64BIT_MASK(16, 5)   // ME_STAT source
#define W218X_CP_ME_CNTL_ME_STATMUX_SHIFT                               16
#define W218X_CP_ME_CNTL_ME_STATMUX_BASE                                0x10000
#define W218X_CP_ME_CNTL_ME_STATMUX_INDEX                               0x30000
#define W218X_CP_ME_CNTL_ME_STATMUX_INPUT_LO                            0x40000
#define W218X_CP_ME_CNTL_ME_STATMUX_INPUT_HI                            0x50000
#define W218X_CP_ME_CNTL_ME_STATMUX_ACC_LO                              0x60000
#define W218X_CP_ME_CNTL_ME_STATMUX_ACC_HI                              0x70000
#define W218X_CP_ME_CNTL_ME_STATMUX_SCR                                 0x80000
#define W218X_CP_ME_CNTL_ME_STATMUX_PC                                  0xF0000
#define W218X_CP_ME_CNTL_UNK21                                          MAKE_64BIT_MASK(21, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_ME_CNTL_UNK21_SHIFT                                    21
#define W218X_CP_ME_CNTL_ME_BUSY                                        BIT(29)                  // 1 while the CP has a packet
#define W218X_CP_ME_CNTL_ME_BUSY_SHIFT                                  29
#define W218X_CP_ME_CNTL_ME_MODE                                        BIT(30)                  // 1 runs the micro engine, 0 halts it (ati-cp-ring)
#define W218X_CP_ME_CNTL_ME_MODE_SHIFT                                  30
#define W218X_CP_ME_CNTL_ME_STEP                                        BIT(31)                  // With ME_MODE 0 runs one packet; reads 0 (ati-cp-registers)
#define W218X_CP_ME_CNTL_ME_STEP_SHIFT                                  31

/* Micro engine RAM write address */
#define W218X_CP_ME_RAM_ADDR                                            0x0244
#define W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR                                MAKE_64BIT_MASK(0, 8)    // Marvin map; writable on the W2182
#define W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR_SHIFT                          0
#define W218X_CP_ME_RAM_ADDR_UNK8                                       MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_ME_RAM_ADDR_UNK8_SHIFT                                 8

/* Micro engine RAM read address */
#define W218X_CP_ME_RAM_RADDR                                           0x0248
#define W218X_CP_ME_RAM_RADDR_ME_RAM_RADDR                              MAKE_64BIT_MASK(0, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_CP_ME_RAM_RADDR_ME_RAM_RADDR_SHIFT                        0
#define W218X_CP_ME_RAM_RADDR_UNK8                                      MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_ME_RAM_RADDR_UNK8_SHIFT                                8

/* Micro engine RAM data bits 37:32 */
#define W218X_CP_ME_RAM_DATAH                                           0x024C
#define W218X_CP_ME_RAM_DATAH_ME_RAM_DATAH                              MAKE_64BIT_MASK(0, 6)    // Marvin map; partly writable on the W2182
#define W218X_CP_ME_RAM_DATAH_ME_RAM_DATAH_SHIFT                        0
#define W218X_CP_ME_RAM_DATAH_UNK6                                      MAKE_64BIT_MASK(6, 26)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_ME_RAM_DATAH_UNK6_SHIFT                                6

/* Micro engine RAM data bits 31:0; a read advances the read address */
#define W218X_CP_ME_RAM_DATAL                                           0x0250
#define W218X_CP_ME_RAM_DATAL_ME_RAM_DATAL                              MAKE_64BIT_MASK(0, 32)   // Marvin map; partly writable on the W2182
#define W218X_CP_ME_RAM_DATAL_ME_RAM_DATAL_SHIFT                        0

/* Scratch register 0, mirrored by the SCRATCH configuration register */
#define W218X_SCRATCH_REG0                                              0x0260
#define W218X_SCRATCH_REG0_SCRATCH_REG0                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG0_SCRATCH_REG0_SHIFT                           0

/* Scratch register 1 */
#define W218X_SCRATCH_REG1                                              0x0264
#define W218X_SCRATCH_REG1_SCRATCH_REG1                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG1_SCRATCH_REG1_SHIFT                           0

/* Scratch register 2 */
#define W218X_SCRATCH_REG2                                              0x0268
#define W218X_SCRATCH_REG2_SCRATCH_REG2                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG2_SCRATCH_REG2_SHIFT                           0

/* Scratch register 3 */
#define W218X_SCRATCH_REG3                                              0x026C
#define W218X_SCRATCH_REG3_SCRATCH_REG3                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG3_SCRATCH_REG3_SHIFT                           0

/* Scratch register 4 */
#define W218X_SCRATCH_REG4                                              0x0270
#define W218X_SCRATCH_REG4_SCRATCH_REG4                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG4_SCRATCH_REG4_SHIFT                           0

/* Scratch register 5 */
#define W218X_SCRATCH_REG5                                              0x0274
#define W218X_SCRATCH_REG5_SCRATCH_REG5                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_SCRATCH_REG5_SCRATCH_REG5_SHIFT                           0

/* Scratch registers copied to memory (ati-cp-registers) */
#define W218X_SCRATCH_UMSK                                              0x0280
#define W218X_SCRATCH_UMSK_SCRATCH_UMSK                                 MAKE_64BIT_MASK(0, 6)    // Bit n: a write of SCRATCH_REGn, by the CP or the host, is copied to SCRATCH_ADDR + 4 * n
#define W218X_SCRATCH_UMSK_SCRATCH_UMSK_SHIFT                           0
#define W218X_SCRATCH_UMSK_UNK6                                         MAKE_64BIT_MASK(6, 10)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SCRATCH_UMSK_UNK6_SHIFT                                   6
#define W218X_SCRATCH_UMSK_SCRATCH_SWAP                                 MAKE_64BIT_MASK(16, 2)   // No effect on the words in the SRAM
#define W218X_SCRATCH_UMSK_SCRATCH_SWAP_SHIFT                           16
#define W218X_SCRATCH_UMSK_UNK18                                        MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SCRATCH_UMSK_UNK18_SHIFT                                  18

/* Chip address of the scratch register copies (ati-cp-registers) */
#define W218X_SCRATCH_ADDR                                              0x0284
#define W218X_SCRATCH_ADDR_UNK0                                         MAKE_64BIT_MASK(0, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SCRATCH_ADDR_UNK0_SHIFT                                   0
#define W218X_SCRATCH_ADDR_SCRATCH_ADDR                                 MAKE_64BIT_MASK(5, 27)   // Address bits 31:5
#define W218X_SCRATCH_ADDR_SCRATCH_ADDR_SHIFT                           5

/* Memory DMA: a write queues the descriptor table at this address; reads 0. Random words as a table can block the host until CFG_STATUS.SOFT_RESET. See ati-dma. A descriptor has the words source, destination, DMA_COMMAND and one unused word */
#define W218X_DMA_TABLE_ADDR                                            0x02A0
#define W218X_DMA_TABLE_ADDR_CP_SYNC                                    BIT(0)                   // No effect: the CP does not wait for the DMA
#define W218X_DMA_TABLE_ADDR_CP_SYNC_SHIFT                              0
#define W218X_DMA_TABLE_ADDR_UNK1                                       MAKE_64BIT_MASK(1, 3)    // Ignored
#define W218X_DMA_TABLE_ADDR_UNK1_SHIFT                                 1
#define W218X_DMA_TABLE_ADDR_TABLE_ADDR                                 MAKE_64BIT_MASK(4, 28)   // Address bits 31:4
#define W218X_DMA_TABLE_ADDR_TABLE_ADDR_SHIFT                           4

/* Memory DMA: current source address, read only; random after power-up */
#define W218X_DMA_SRC_ADDR                                              0x02A4
#define W218X_DMA_SRC_ADDR_SRC_ADDR                                     MAKE_64BIT_MASK(0, 32)   // Loaded from the descriptor
#define W218X_DMA_SRC_ADDR_SRC_ADDR_SHIFT                               0

/* Memory DMA: current destination address, read only; random after power-up */
#define W218X_DMA_DST_ADDR                                              0x02A8
#define W218X_DMA_DST_ADDR_DST_ADDR                                     MAKE_64BIT_MASK(0, 32)   // Loaded from the descriptor
#define W218X_DMA_DST_ADDR_DST_ADDR_SHIFT                               0

/* Memory DMA: third word of the current descriptor, read only (ati-dma) */
#define W218X_DMA_COMMAND                                               0x02AC
#define W218X_DMA_COMMAND_BYTE_COUNT                                    MAKE_64BIT_MASK(0, 21)   // Bytes to copy, any alignment; reads 0 at the end
#define W218X_DMA_COMMAND_BYTE_COUNT_SHIFT                              0
#define W218X_DMA_COMMAND_UNK21                                         BIT(21)                  // No effect on a copy inside of the SRAM (ati-dma)
#define W218X_DMA_COMMAND_UNK21_SHIFT                                   21
#define W218X_DMA_COMMAND_SRC_SWAP                                      MAKE_64BIT_MASK(22, 2)   // No effect on a copy inside of the SRAM
#define W218X_DMA_COMMAND_SRC_SWAP_SHIFT                                22
#define W218X_DMA_COMMAND_DST_SWAP                                      MAKE_64BIT_MASK(24, 2)   // No effect on a copy inside of the SRAM
#define W218X_DMA_COMMAND_DST_SWAP_SHIFT                                24
#define W218X_DMA_COMMAND_SAS                                           BIT(26)                  // The source is an MM register
#define W218X_DMA_COMMAND_SAS_SHIFT                                     26
#define W218X_DMA_COMMAND_DAS                                           BIT(27)                  // The destination is an MM register
#define W218X_DMA_COMMAND_DAS_SHIFT                                     27
#define W218X_DMA_COMMAND_SAIC                                          BIT(28)                  // The source address stays
#define W218X_DMA_COMMAND_SAIC_SHIFT                                    28
#define W218X_DMA_COMMAND_DAIC                                          BIT(29)                  // The destination address stays
#define W218X_DMA_COMMAND_DAIC_SHIFT                                    29
#define W218X_DMA_COMMAND_INTDIS                                        BIT(30)                  // Do not set DMA_STAT at the end of the table; without effect in the other descriptors (ati-dma)
#define W218X_DMA_COMMAND_INTDIS_SHIFT                                  30
#define W218X_DMA_COMMAND_EOL                                           BIT(31)                  // Last descriptor of the table
#define W218X_DMA_COMMAND_EOL_SHIFT                                     31

/* Memory DMA status (ati-dma) */
#define W218X_DMA_STATUS                                                0x02B0
#define W218X_DMA_STATUS_DTAQ_AVAIL                                     MAKE_64BIT_MASK(0, 5)    // Free places in the queue of two tables
#define W218X_DMA_STATUS_DTAQ_AVAIL_SHIFT                               0
#define W218X_DMA_STATUS_UNK5                                           MAKE_64BIT_MASK(5, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DMA_STATUS_UNK5_SHIFT                                     5
#define W218X_DMA_STATUS_LAST_TABLE_NUM                                 MAKE_64BIT_MASK(8, 4)    // Number of the last queued table, 0 and 1 in turn
#define W218X_DMA_STATUS_LAST_TABLE_NUM_SHIFT                           8
#define W218X_DMA_STATUS_CURRENT_TABLE_NUM                              MAKE_64BIT_MASK(12, 4)   // Number of the running table
#define W218X_DMA_STATUS_CURRENT_TABLE_NUM_SHIFT                        12
#define W218X_DMA_STATUS_UNK16                                          MAKE_64BIT_MASK(16, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DMA_STATUS_UNK16_SHIFT                                    16
#define W218X_DMA_STATUS_ABORT_EN                                       BIT(20)                  // Stop the running copy, drop the rest of its table and the queued tables; while it is set a new table waits and is dropped when the bit clears
#define W218X_DMA_STATUS_ABORT_EN_SHIFT                                 20
#define W218X_DMA_STATUS_ACTIVE                                         BIT(21)                  // A table is running or stalled
#define W218X_DMA_STATUS_ACTIVE_SHIFT                                   21
#define W218X_DMA_STATUS_SWAP                                           MAKE_64BIT_MASK(22, 2)   // No effect on a table in the SRAM
#define W218X_DMA_STATUS_SWAP_SHIFT                                     22
#define W218X_DMA_STATUS_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DMA_STATUS_UNK24_SHIFT                                    24

/* Memory DMA: current descriptor, read only; random after power-up */
#define W218X_DMA_ACT_DSCRPTR                                           0x02B4
#define W218X_DMA_ACT_DSCRPTR_UNK0                                      MAKE_64BIT_MASK(0, 4)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DMA_ACT_DSCRPTR_UNK0_SHIFT                                0
#define W218X_DMA_ACT_DSCRPTR_TABLE_ADDR                                MAKE_64BIT_MASK(4, 28)   // Address bits 31:4 of the descriptor
#define W218X_DMA_ACT_DSCRPTR_TABLE_ADDR_SHIFT                          4

/* Memory DMA stall (ati-dma) */
#define W218X_DMA_STALL_CNTL                                            0x02B8
#define W218X_DMA_STALL_CNTL_DMA_STALL_MASK                             MAKE_64BIT_MASK(0, 8)    // The DMA runs only with a bit from 7:1 set; bit 0 alone or no bit stalls it. The idle chip, CLI, CRTC, DSP and a blocked CP give the same result
#define W218X_DMA_STALL_CNTL_DMA_STALL_MASK_SHIFT                       0
#define W218X_DMA_STALL_CNTL_UNK8                                       MAKE_64BIT_MASK(8, 22)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DMA_STALL_CNTL_UNK8_SHIFT                                 8
#define W218X_DMA_STALL_CNTL_DMA_STALL_SOURCE                           BIT(30)                  // No effect on the stall
#define W218X_DMA_STALL_CNTL_DMA_STALL_SOURCE_SHIFT                     30
#define W218X_DMA_STALL_CNTL_DMA_STALL_ENABLE                           BIT(31)                  // Use the mask
#define W218X_DMA_STALL_CNTL_DMA_STALL_ENABLE_SHIFT                     31

/* Function unknown. Read only or locked, reads 0x40013F43 after power-up */
#define W218X_MMREG_2E8                                                 0x02E8

/* Command stream queue pointers */
#define W218X_CP_CSQ_STAT                                               0x02EC
#define W218X_CP_CSQ_STAT_CSQ_RPTR_PRIMARY                              MAKE_64BIT_MASK(0, 8)    // 0x10 + read position in the ring queue of 16 dwords (ati-cp-registers)
#define W218X_CP_CSQ_STAT_CSQ_RPTR_PRIMARY_SHIFT                        0
#define W218X_CP_CSQ_STAT_CSQ_WPTR_PRIMARY                              MAKE_64BIT_MASK(8, 8)    // 0x10 + write position in the ring queue (ati-cp-registers)
#define W218X_CP_CSQ_STAT_CSQ_WPTR_PRIMARY_SHIFT                        8
#define W218X_CP_CSQ_STAT_CSQ_RPTR_INDIRECT                             MAKE_64BIT_MASK(16, 8)   // Read position in the indirect buffer queue
#define W218X_CP_CSQ_STAT_CSQ_RPTR_INDIRECT_SHIFT                       16
#define W218X_CP_CSQ_STAT_CSQ_WPTR_INDIRECT                             MAKE_64BIT_MASK(24, 8)   // Write position in the indirect buffer queue
#define W218X_CP_CSQ_STAT_CSQ_WPTR_INDIRECT_SHIFT                       24

/* Command processor busy flags */
#define W218X_CP_STAT                                                   0x02F0
#define W218X_CP_STAT_MRU_BUSY                                          BIT(0)                   // 1 while the memory DMA reads (ati-dma)
#define W218X_CP_STAT_MRU_BUSY_SHIFT                                    0
#define W218X_CP_STAT_MWU_BUSY                                          BIT(1)                   // 1 while the memory DMA writes (ati-dma)
#define W218X_CP_STAT_MWU_BUSY_SHIFT                                    1
#define W218X_CP_STAT_RSIU_BUSY                                         BIT(2)                   // 1 also on the idle chip
#define W218X_CP_STAT_RSIU_BUSY_SHIFT                                   2
#define W218X_CP_STAT_RCIU_BUSY                                         BIT(3)                   // 1 while a register write of the CP waits for the command FIFO
#define W218X_CP_STAT_RCIU_BUSY_SHIFT                                   3
#define W218X_CP_STAT_UNK4                                              MAKE_64BIT_MASK(4, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_STAT_UNK4_SHIFT                                        4
#define W218X_CP_STAT_CSF_PRIMARY_BUSY                                  BIT(9)                   // 1 while the ring has unread dwords
#define W218X_CP_STAT_CSF_PRIMARY_BUSY_SHIFT                            9
#define W218X_CP_STAT_CSF_INDIRECT_BUSY                                 BIT(10)                  // 1 while the indirect buffer has unread dwords
#define W218X_CP_STAT_CSF_INDIRECT_BUSY_SHIFT                           10
#define W218X_CP_STAT_CSQ_PRIMARY_BUSY                                  BIT(11)                  // 1 while the ring queue has dwords
#define W218X_CP_STAT_CSQ_PRIMARY_BUSY_SHIFT                            11
#define W218X_CP_STAT_CSQ_INDIRECT_BUSY                                 BIT(12)                  // 1 while the indirect buffer queue has dwords
#define W218X_CP_STAT_CSQ_INDIRECT_BUSY_SHIFT                           12
#define W218X_CP_STAT_CSI_BUSY                                          BIT(13)                  // 1 while the CP has a packet
#define W218X_CP_STAT_CSI_BUSY_SHIFT                                    13
#define W218X_CP_STAT_UNK14                                             MAKE_64BIT_MASK(14, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_STAT_UNK14_SHIFT                                       14
#define W218X_CP_STAT_GUIDMA_BUSY                                       BIT(28)                  // 1 while the memory DMA runs (ati-dma)
#define W218X_CP_STAT_GUIDMA_BUSY_SHIFT                                 28
#define W218X_CP_STAT_VIDDMA_BUSY                                       BIT(29)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_CP_STAT_VIDDMA_BUSY_SHIFT                                 29
#define W218X_CP_STAT_CMDSTRM_BUSY                                      BIT(30)                  // 1 while the CP has a packet
#define W218X_CP_STAT_CMDSTRM_BUSY_SHIFT                                30
#define W218X_CP_STAT_CP_BUSY                                           BIT(31)                  // 1 while the CP has a packet
#define W218X_CP_STAT_CP_BUSY_SHIFT                                     31

/* Ring buffer read pointer write (ati-cp-registers) */
#define W218X_CP_RB_RPTR_WR                                             0x02F8
#define W218X_CP_RB_RPTR_WR_RB_RPTR_WR                                  MAKE_64BIT_MASK(0, 23)   // With CP_RB_CNTL.RB_RPTR_WR_ENA the CP starts at this dword; CP_RB_RPTR shows it only once the CP reads the ring
#define W218X_CP_RB_RPTR_WR_RB_RPTR_WR_SHIFT                            0
#define W218X_CP_RB_RPTR_WR_UNK23                                       MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CP_RB_RPTR_WR_UNK23_SHIFT                                 23

/* LCD panel format */
#define W218X_LCD_FORMAT                                                0x0400
#define W218X_LCD_FORMAT_LCD_TYPE                                       MAKE_64BIT_MASK(0, 4)    // Panel type: 0-3 TFT with 3 + type bits per colour channel (ati-display), 4 colour STN 4 bits, 5 colour STN 8 bits in two halves with a clock line, 6 colour STN 8 bits, 7 colour STN 16 bits, 8 and 9 STN 4 and 8 bits from the red channel (ati-lcd-format), 10-15 only ones (ati-tft-cli)
#define W218X_LCD_FORMAT_LCD_TYPE_SHIFT                                 0
#define W218X_LCD_FORMAT_COLOR_TO_MONO                                  BIT(4)                   // All channels get (5 red + 9 green + 2 blue) / 16; every LCD_TYPE group fills the low bits in its own way (ati-lcd-format)
#define W218X_LCD_FORMAT_COLOR_TO_MONO_SHIFT                            4
#define W218X_LCD_FORMAT_DATA_INV                                       BIT(5)                   // A word is sent inverted when it changes more than half of the data lines since the last sent word; TFT lines are high before every row (ati-lcd-format)
#define W218X_LCD_FORMAT_DATA_INV_SHIFT                                 5
#define W218X_LCD_FORMAT_STN_FM                                         MAKE_64BIT_MASK(6, 2)    // Frame modulation of LCD_TYPE 4-9: 0 on or off at the middle, 1 eight shares of lit pixels, 2 sixteen shares, 3 both pattern sets; the patterns move every row and frame (ati-lcd-format)
#define W218X_LCD_FORMAT_STN_FM_SHIFT                                   6
#define W218X_LCD_FORMAT_TFT_FM                                         MAKE_64BIT_MASK(8, 2)    // Frame modulation of LCD_TYPE 0-2: 1 and 2 show one and two dropped bits as shares of brighter pixels and move the scale one step down, 3 only moves it down, also for type 3 (ati-lcd-format)
#define W218X_LCD_FORMAT_TFT_FM_SHIFT                                   8
#define W218X_LCD_FORMAT_SCAN_LR_EN                                     BIT(10)                  // Marvin map; no effect on the control signals (ati-crtc-waveform) and the frame bytes
#define W218X_LCD_FORMAT_SCAN_LR_EN_SHIFT                               10
#define W218X_LCD_FORMAT_SCAN_UD_EN                                     BIT(11)                  // Marvin map; no effect on the control signals (ati-crtc-waveform) and the frame bytes
#define W218X_LCD_FORMAT_SCAN_UD_EN_SHIFT                               11
#define W218X_LCD_FORMAT_POL_INV                                        BIT(12)                  // Marvin map; no effect on the control signals (ati-crtc-waveform) and the frame bytes
#define W218X_LCD_FORMAT_POL_INV_SHIFT                                  12
#define W218X_LCD_FORMAT_RST_FM                                         BIT(13)                  // Marvin map; no effect on the control signals (ati-crtc-waveform) and the frame bytes
#define W218X_LCD_FORMAT_RST_FM_SHIFT                                   13
#define W218X_LCD_FORMAT_YUV_TO_RGB                                     BIT(14)                  // Marvin map; no effect on the frame bytes
#define W218X_LCD_FORMAT_YUV_TO_RGB_SHIFT                               14
#define W218X_LCD_FORMAT_HR_TFT                                         BIT(15)                  // The SS pad is high from SS_START to SS_END of every line (ati-crtc)
#define W218X_LCD_FORMAT_HR_TFT_SHIFT                                   15
#define W218X_LCD_FORMAT_ULC_PANEL                                      BIT(16)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_LCD_FORMAT_ULC_PANEL_SHIFT                                16
#define W218X_LCD_FORMAT_UNK17                                          MAKE_64BIT_MASK(17, 15)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_FORMAT_UNK17_SHIFT                                    17

/* Colour outside the graphic window */
#define W218X_LCD_BACKGROUND_COLOR                                      0x0404
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_RED                           MAKE_64BIT_MASK(0, 8)    // Marvin map; writable on the W2182
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_RED_SHIFT                     0
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_GREEN                         MAKE_64BIT_MASK(8, 8)    // Marvin map; writable on the W2182
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_GREEN_SHIFT                   8
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_BLUE                          MAKE_64BIT_MASK(16, 8)   // Marvin map; writable on the W2182
#define W218X_LCD_BACKGROUND_COLOR_LCD_BG_BLUE_SHIFT                    16
#define W218X_LCD_BACKGROUND_COLOR_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_BACKGROUND_COLOR_UNK24_SHIFT                          24

/* LCD data pad pull-down and drive strength */
#define W218X_LCDD_CNTL1                                                0x0408
#define W218X_LCDD_CNTL1_LCDD_PD                                        MAKE_64BIT_MASK(0, 18)   // Marvin map; writable on the W2182
#define W218X_LCDD_CNTL1_LCDD_PD_SHIFT                                  0
#define W218X_LCDD_CNTL1_LCDD_SRP                                       BIT(18)                  // Marvin map; drive strength, no effect on the pad levels
#define W218X_LCDD_CNTL1_LCDD_SRP_SHIFT                                 18
#define W218X_LCDD_CNTL1_LCDD_SRN                                       BIT(19)                  // Marvin map; drive strength, no effect on the pad levels
#define W218X_LCDD_CNTL1_LCDD_SRN_SHIFT                                 19
#define W218X_LCDD_CNTL1_LCDD_SP                                        MAKE_64BIT_MASK(20, 4)   // Marvin map; drive strength, no effect on the pad levels
#define W218X_LCDD_CNTL1_LCDD_SP_SHIFT                                  20
#define W218X_LCDD_CNTL1_LCDD_SN                                        MAKE_64BIT_MASK(24, 4)   // Marvin map; drive strength, no effect on the pad levels
#define W218X_LCDD_CNTL1_LCDD_SN_SHIFT                                  24
#define W218X_LCDD_CNTL1_LCDD_ALIGN                                     BIT(28)                  // Marvin map; no effect on the pads of the TFT-CLI port
#define W218X_LCDD_CNTL1_LCDD_ALIGN_SHIFT                               28
#define W218X_LCDD_CNTL1_UNK29                                          MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCDD_CNTL1_UNK29_SHIFT                                    29

/* LCD data pad output enables, one bit per LCDD pad */
#define W218X_LCDD_CNTL2                                                0x040C
#define W218X_LCDD_CNTL2_LCDD_OE                                        MAKE_64BIT_MASK(0, 18)   // Marvin map; writable on the W2182
#define W218X_LCDD_CNTL2_LCDD_OE_SHIFT                                  0
#define W218X_LCDD_CNTL2_UNK18                                          MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCDD_CNTL2_UNK18_SHIFT                                    18

/* LCD control pad configuration */
#define W218X_GENLCD_CNTL1                                              0x0410
#define W218X_GENLCD_CNTL1_DCLK_OE                                      BIT(0)                   // Drive the DCLK pad
#define W218X_GENLCD_CNTL1_DCLK_OE_SHIFT                                0
#define W218X_GENLCD_CNTL1_DCLK_PD                                      BIT(1)                   // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_DCLK_PD_SHIFT                                1
#define W218X_GENLCD_CNTL1_DCLK_SRP                                     BIT(2)                   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL1_DCLK_SRP_SHIFT                               2
#define W218X_GENLCD_CNTL1_DCLK_SRN                                     BIT(3)                   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL1_DCLK_SRN_SHIFT                               3
#define W218X_GENLCD_CNTL1_DCLK_SP                                      MAKE_64BIT_MASK(4, 4)    // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL1_DCLK_SP_SHIFT                                4
#define W218X_GENLCD_CNTL1_DCLK_SN                                      MAKE_64BIT_MASK(8, 4)    // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL1_DCLK_SN_SHIFT                                8
#define W218X_GENLCD_CNTL1_SS_OE                                        BIT(12)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_SS_OE_SHIFT                                  12
#define W218X_GENLCD_CNTL1_SS_PD                                        BIT(13)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_SS_PD_SHIFT                                  13
#define W218X_GENLCD_CNTL1_LS_OE                                        BIT(14)                  // Drive the LS pad
#define W218X_GENLCD_CNTL1_LS_OE_SHIFT                                  14
#define W218X_GENLCD_CNTL1_LS_PD                                        BIT(15)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_LS_PD_SHIFT                                  15
#define W218X_GENLCD_CNTL1_GS_OE                                        BIT(16)                  // Drive the GS pad
#define W218X_GENLCD_CNTL1_GS_OE_SHIFT                                  16
#define W218X_GENLCD_CNTL1_GS_PD                                        BIT(17)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_GS_PD_SHIFT                                  17
#define W218X_GENLCD_CNTL1_GOE_OE                                       BIT(18)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_GOE_OE_SHIFT                                 18
#define W218X_GENLCD_CNTL1_GOE_PD                                       BIT(19)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_GOE_PD_SHIFT                                 19
#define W218X_GENLCD_CNTL1_REV_OE                                       BIT(20)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_REV_OE_SHIFT                                 20
#define W218X_GENLCD_CNTL1_REV_PD                                       BIT(21)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_REV_PD_SHIFT                                 21
#define W218X_GENLCD_CNTL1_FRAME_OE                                     BIT(22)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_FRAME_OE_SHIFT                               22
#define W218X_GENLCD_CNTL1_FRAME_PD                                     BIT(23)                  // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL1_FRAME_PD_SHIFT                               23
#define W218X_GENLCD_CNTL1_UNK24                                        MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GENLCD_CNTL1_UNK24_SHIFT                                  24

/* LCD control pad configuration */
#define W218X_GENLCD_CNTL2                                              0x0414
#define W218X_GENLCD_CNTL2_GCLK_OE                                      BIT(0)                   // Drive the GCLK pad
#define W218X_GENLCD_CNTL2_GCLK_OE_SHIFT                                0
#define W218X_GENLCD_CNTL2_GCLK_PD                                      BIT(1)                   // Marvin map; writable on the W2182
#define W218X_GENLCD_CNTL2_GCLK_PD_SHIFT                                1
#define W218X_GENLCD_CNTL2_GCLK_SRP                                     BIT(2)                   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GCLK_SRP_SHIFT                               2
#define W218X_GENLCD_CNTL2_GCLK_SRN                                     BIT(3)                   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GCLK_SRN_SHIFT                               3
#define W218X_GENLCD_CNTL2_GCLK_SP                                      MAKE_64BIT_MASK(4, 4)    // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GCLK_SP_SHIFT                                4
#define W218X_GENLCD_CNTL2_GCLK_SN                                      MAKE_64BIT_MASK(8, 4)    // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GCLK_SN_SHIFT                                8
#define W218X_GENLCD_CNTL2_GENLCD_SRP                                   BIT(12)                  // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GENLCD_SRP_SHIFT                             12
#define W218X_GENLCD_CNTL2_GENLCD_SRN                                   BIT(13)                  // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GENLCD_SRN_SHIFT                             13
#define W218X_GENLCD_CNTL2_GENLCD_SP                                    MAKE_64BIT_MASK(14, 4)   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GENLCD_SP_SHIFT                              14
#define W218X_GENLCD_CNTL2_GENLCD_SN                                    MAKE_64BIT_MASK(18, 4)   // Marvin map; drive strength, no effect on the pad levels
#define W218X_GENLCD_CNTL2_GENLCD_SN_SHIFT                              18
#define W218X_GENLCD_CNTL2_UNK22                                        MAKE_64BIT_MASK(22, 10)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GENLCD_CNTL2_UNK22_SHIFT                                  22

/* LCD panel pad configuration */
#define W218X_GENLCD_CNTL3                                              0x0418
#define W218X_GENLCD_CNTL3_PS1_OE                                       BIT(0)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PS1_OE_SHIFT                                 0
#define W218X_GENLCD_CNTL3_PS1_PD                                       BIT(1)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PS1_PD_SHIFT                                 1
#define W218X_GENLCD_CNTL3_PS2_OE                                       BIT(2)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PS2_OE_SHIFT                                 2
#define W218X_GENLCD_CNTL3_PS2_PD                                       BIT(3)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PS2_PD_SHIFT                                 3
#define W218X_GENLCD_CNTL3_REV2_OE                                      BIT(4)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_REV2_OE_SHIFT                                4
#define W218X_GENLCD_CNTL3_REV2_PD                                      BIT(5)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_REV2_PD_SHIFT                                5
#define W218X_GENLCD_CNTL3_AWL_OE                                       BIT(6)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_AWL_OE_SHIFT                                 6
#define W218X_GENLCD_CNTL3_AWL_PD                                       BIT(7)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_AWL_PD_SHIFT                                 7
#define W218X_GENLCD_CNTL3_DINV_OE                                      BIT(8)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_DINV_OE_SHIFT                                8
#define W218X_GENLCD_CNTL3_DINV_PD                                      BIT(9)                   // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_DINV_PD_SHIFT                                9
#define W218X_GENLCD_CNTL3_PSK_OUT                                      BIT(10)                  // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PSK_OUT_SHIFT                                10
#define W218X_GENLCD_CNTL3_PSD_OUT                                      BIT(11)                  // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PSD_OUT_SHIFT                                11
#define W218X_GENLCD_CNTL3_ECK_OUT                                      BIT(12)                  // ECK on GPIO2 in every pin function (ati-panel-signals)
#define W218X_GENLCD_CNTL3_ECK_OUT_SHIFT                                12
#define W218X_GENLCD_CNTL3_CV4_OUT                                      BIT(13)                  // CV4 on GPIO7 in every pin function (ati-panel-signals)
#define W218X_GENLCD_CNTL3_CV4_OUT_SHIFT                                13
#define W218X_GENLCD_CNTL3_PS1_OUT                                      BIT(14)                  // PS1 on GPIO0 in every pin function (ati-panel-signals)
#define W218X_GENLCD_CNTL3_PS1_OUT_SHIFT                                14
#define W218X_GENLCD_CNTL3_PS2_OUT                                      BIT(15)                  // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_PS2_OUT_SHIFT                                15
#define W218X_GENLCD_CNTL3_REV_OUT                                      BIT(16)                  // REV on GPIO1 in every pin function (ati-panel-signals)
#define W218X_GENLCD_CNTL3_REV_OUT_SHIFT                                16
#define W218X_GENLCD_CNTL3_REV2_OUT                                     BIT(17)                  // Marvin map; no pad or GPIO input follows it
#define W218X_GENLCD_CNTL3_REV2_OUT_SHIFT                               17
#define W218X_GENLCD_CNTL3_UNK18                                        MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GENLCD_CNTL3_UNK18_SHIFT                                  18

/* GPIO 0-15 data */
#define W218X_GPIO_DATA                                                 0x041C
#define W218X_GPIO_DATA_GIO_OUT                                         MAKE_64BIT_MASK(0, 16)   // Output value
#define W218X_GPIO_DATA_GIO_OUT_SHIFT                                   0
#define W218X_GPIO_DATA_GIO_OE                                          MAKE_64BIT_MASK(16, 16)  // Output enable
#define W218X_GPIO_DATA_GIO_OE_SHIFT                                    16

/* GPIO 16-19 data; the W2250 TRM has GPIO 16-31 here, on the W2182 GPIO 20 and up are in GPIO_DATA3 (ati-gpio-interrupts) */
#define W218X_GPIO_DATA2                                                0x0420
#define W218X_GPIO_DATA2_GIO2_OUT                                       MAKE_64BIT_MASK(0, 16)   // Output value
#define W218X_GPIO_DATA2_GIO2_OUT_SHIFT                                 0
#define W218X_GPIO_DATA2_GIO2_OE                                        MAKE_64BIT_MASK(16, 16)  // Output enable
#define W218X_GPIO_DATA2_GIO2_OE_SHIFT                                  16

/* GPIO 0-15 pad control */
#define W218X_GPIO_CNTL1                                                0x0424
#define W218X_GPIO_CNTL1_GIO_PD                                         MAKE_64BIT_MASK(0, 16)   // Pull-down enable; released pins keep their level without it
#define W218X_GPIO_CNTL1_GIO_PD_SHIFT                                   0
#define W218X_GPIO_CNTL1_GIO_SCHMEN                                     MAKE_64BIT_MASK(16, 16)  // Input receiver enable
#define W218X_GPIO_CNTL1_GIO_SCHMEN_SHIFT                               16

/* GPIO 0-15 input */
#define W218X_GPIO_CNTL2                                                0x0428
#define W218X_GPIO_CNTL2_GIO_IN                                         MAKE_64BIT_MASK(0, 16)   // Pad level, 0 while the receiver is disabled
#define W218X_GPIO_CNTL2_GIO_IN_SHIFT                                   0
#define W218X_GPIO_CNTL2_GIO_SRP                                        BIT(16)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL2_GIO_SRP_SHIFT                                  16
#define W218X_GPIO_CNTL2_GIO_SRN                                        BIT(17)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL2_GIO_SRN_SHIFT                                  17
#define W218X_GPIO_CNTL2_GIO_SP                                         MAKE_64BIT_MASK(18, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL2_GIO_SP_SHIFT                                   18
#define W218X_GPIO_CNTL2_GIO_SN                                         MAKE_64BIT_MASK(22, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL2_GIO_SN_SHIFT                                   22
#define W218X_GPIO_CNTL2_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_CNTL2_UNK26_SHIFT                                    26

/* GPIO 16-31 pad control */
#define W218X_GPIO_CNTL3                                                0x042C
#define W218X_GPIO_CNTL3_GIO2_PD                                        MAKE_64BIT_MASK(0, 16)   // Pull-down enable; released pins keep their level without it
#define W218X_GPIO_CNTL3_GIO2_PD_SHIFT                                  0
#define W218X_GPIO_CNTL3_GIO2_SCHMEN                                    MAKE_64BIT_MASK(16, 16)  // Input receiver enable
#define W218X_GPIO_CNTL3_GIO2_SCHMEN_SHIFT                              16

/* GPIO 16-31 input */
#define W218X_GPIO_CNTL4                                                0x0430
#define W218X_GPIO_CNTL4_GIO2_IN                                        MAKE_64BIT_MASK(0, 16)   // Pad level, 0 while the receiver is disabled
#define W218X_GPIO_CNTL4_GIO2_IN_SHIFT                                  0
#define W218X_GPIO_CNTL4_GIO2_SRP                                       BIT(16)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL4_GIO2_SRP_SHIFT                                 16
#define W218X_GPIO_CNTL4_GIO2_SRN                                       BIT(17)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL4_GIO2_SRN_SHIFT                                 17
#define W218X_GPIO_CNTL4_GIO2_SP                                        MAKE_64BIT_MASK(18, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL4_GIO2_SP_SHIFT                                  18
#define W218X_GPIO_CNTL4_GIO2_SN                                        MAKE_64BIT_MASK(22, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL4_GIO2_SN_SHIFT                                  22
#define W218X_GPIO_CNTL4_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_CNTL4_UNK26_SHIFT                                    26

/* GPIO 20-35 data, GPIO_DATA layout (ati-gpio) */
#define W218X_GPIO_DATA3                                                0x0434
#define W218X_GPIO_DATA3_GIO3_OUT                                       MAKE_64BIT_MASK(0, 16)   // Output value
#define W218X_GPIO_DATA3_GIO3_OUT_SHIFT                                 0
#define W218X_GPIO_DATA3_GIO3_OE                                        MAKE_64BIT_MASK(16, 16)  // Output enable
#define W218X_GPIO_DATA3_GIO3_OE_SHIFT                                  16

/* GPIO 36-37 data (ati-gpio) */
#define W218X_GPIO_DATA4                                                0x0438
#define W218X_GPIO_DATA4_GIO4_OUT                                       MAKE_64BIT_MASK(0, 2)    // Output value
#define W218X_GPIO_DATA4_GIO4_OUT_SHIFT                                 0
#define W218X_GPIO_DATA4_GIO4_OE                                        MAKE_64BIT_MASK(2, 2)    // Output enable
#define W218X_GPIO_DATA4_GIO4_OE_SHIFT                                  2
#define W218X_GPIO_DATA4_UNK4                                           MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_DATA4_UNK4_SHIFT                                     4

/* GPIO 20-35 pad control, GPIO_CNTL1 layout (ati-gpio) */
#define W218X_GPIO_CNTL5                                                0x043C
#define W218X_GPIO_CNTL5_GIO3_PD                                        MAKE_64BIT_MASK(0, 16)   // Pull-down enable; no effect together with the pull-up (ati-gpio-functions)
#define W218X_GPIO_CNTL5_GIO3_PD_SHIFT                                  0
#define W218X_GPIO_CNTL5_GIO3_SCHMEN                                    MAKE_64BIT_MASK(16, 16)  // Input receiver enable
#define W218X_GPIO_CNTL5_GIO3_SCHMEN_SHIFT                              16

/* GPIO 36-37 pad control (ati-gpio) */
#define W218X_GPIO_CNTL6                                                0x0440
#define W218X_GPIO_CNTL6_GIO4_PD                                        MAKE_64BIT_MASK(0, 2)    // Pull-down enable
#define W218X_GPIO_CNTL6_GIO4_PD_SHIFT                                  0
#define W218X_GPIO_CNTL6_GIO4_SCHMEN                                    MAKE_64BIT_MASK(2, 2)    // Input receiver enable
#define W218X_GPIO_CNTL6_GIO4_SCHMEN_SHIFT                              2
#define W218X_GPIO_CNTL6_UNK4                                           MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_CNTL6_UNK4_SHIFT                                     4

/* GPIO 20-35 input, GPIO_CNTL2 layout (ati-gpio) */
#define W218X_GPIO_CNTL7                                                0x0444
#define W218X_GPIO_CNTL7_GIO3_IN                                        MAKE_64BIT_MASK(0, 16)   // Pad level, 0 while the receiver is disabled
#define W218X_GPIO_CNTL7_GIO3_IN_SHIFT                                  0
#define W218X_GPIO_CNTL7_GIO3_SRP                                       BIT(16)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL7_GIO3_SRP_SHIFT                                 16
#define W218X_GPIO_CNTL7_GIO3_SRN                                       BIT(17)                  // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL7_GIO3_SRN_SHIFT                                 17
#define W218X_GPIO_CNTL7_GIO3_SP                                        MAKE_64BIT_MASK(18, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL7_GIO3_SP_SHIFT                                  18
#define W218X_GPIO_CNTL7_GIO3_SN                                        MAKE_64BIT_MASK(22, 4)   // Drive strength; no effect on the levels that a program can read
#define W218X_GPIO_CNTL7_GIO3_SN_SHIFT                                  22
#define W218X_GPIO_CNTL7_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_CNTL7_UNK26_SHIFT                                    26

/* GPIO 36-37 input (ati-gpio) */
#define W218X_GPIO_CNTL8                                                0x0448
#define W218X_GPIO_CNTL8_GIO4_IN                                        MAKE_64BIT_MASK(0, 2)    // Pad level, 0 while the receiver is disabled
#define W218X_GPIO_CNTL8_GIO4_IN_SHIFT                                  0

/* GPIO 0-15 pad function select, 2 bits per GPIO (bits 2n+1:2n): 0 GPIO, 1 TFT panel signals, 2 CLI, 3 PWM on GPIO 13-15 (W2282 TRM Table 5.2) */
#define W218X_GPIO_FUNC1                                                0x044C
#define W218X_GPIO_FUNC1_GPIO0_FUNC                                     MAKE_64BIT_MASK(0, 2)    // PS1 (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO0_FUNC_SHIFT                               0
#define W218X_GPIO_FUNC1_GPIO1_FUNC                                     MAKE_64BIT_MASK(2, 2)    // REV (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO1_FUNC_SHIFT                               2
#define W218X_GPIO_FUNC1_GPIO2_FUNC                                     MAKE_64BIT_MASK(4, 2)    // ECK (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO2_FUNC_SHIFT                               4
#define W218X_GPIO_FUNC1_GPIO3_FUNC                                     MAKE_64BIT_MASK(6, 2)
#define W218X_GPIO_FUNC1_GPIO3_FUNC_SHIFT                               6
#define W218X_GPIO_FUNC1_GPIO4_FUNC                                     MAKE_64BIT_MASK(8, 2)    // SE CK; CLI: chip select 0 (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO4_FUNC_SHIFT                               8
#define W218X_GPIO_FUNC1_GPIO5_FUNC                                     MAKE_64BIT_MASK(10, 2)   // SE DO; CLI: chip select 1 (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO5_FUNC_SHIFT                               10
#define W218X_GPIO_FUNC1_GPIO6_FUNC                                     MAKE_64BIT_MASK(12, 2)   // CLI: write strobe (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO6_FUNC_SHIFT                               12
#define W218X_GPIO_FUNC1_GPIO7_FUNC                                     MAKE_64BIT_MASK(14, 2)   // CV4; CLI: command/data (ati-panel-signals)
#define W218X_GPIO_FUNC1_GPIO7_FUNC_SHIFT                               14
#define W218X_GPIO_FUNC1_GPIO8_FUNC                                     MAKE_64BIT_MASK(16, 2)
#define W218X_GPIO_FUNC1_GPIO8_FUNC_SHIFT                               16
#define W218X_GPIO_FUNC1_GPIO9_FUNC                                     MAKE_64BIT_MASK(18, 2)
#define W218X_GPIO_FUNC1_GPIO9_FUNC_SHIFT                               18
#define W218X_GPIO_FUNC1_GPIO10_FUNC                                    MAKE_64BIT_MASK(20, 2)
#define W218X_GPIO_FUNC1_GPIO10_FUNC_SHIFT                              20
#define W218X_GPIO_FUNC1_GPIO11_FUNC                                    MAKE_64BIT_MASK(22, 2)
#define W218X_GPIO_FUNC1_GPIO11_FUNC_SHIFT                              22
#define W218X_GPIO_FUNC1_GPIO12_FUNC                                    MAKE_64BIT_MASK(24, 2)
#define W218X_GPIO_FUNC1_GPIO12_FUNC_SHIFT                              24
#define W218X_GPIO_FUNC1_GPIO13_FUNC                                    MAKE_64BIT_MASK(26, 2)
#define W218X_GPIO_FUNC1_GPIO13_FUNC_SHIFT                              26
#define W218X_GPIO_FUNC1_GPIO14_FUNC                                    MAKE_64BIT_MASK(28, 2)
#define W218X_GPIO_FUNC1_GPIO14_FUNC_SHIFT                              28
#define W218X_GPIO_FUNC1_GPIO15_FUNC                                    MAKE_64BIT_MASK(30, 2)
#define W218X_GPIO_FUNC1_GPIO15_FUNC_SHIFT                              30

/* GPIO 16-19 pad function select; 1 = PWM (ati_pwm_configure) */
#define W218X_GPIO_FUNC2                                                0x0450
#define W218X_GPIO_FUNC2_UNK0                                           MAKE_64BIT_MASK(0, 14)   // Writable, reset 0x0
#define W218X_GPIO_FUNC2_UNK0_SHIFT                                     0
#define W218X_GPIO_FUNC2_GPIO16_FUNC                                    MAKE_64BIT_MASK(14, 2)   // PWM1 output when 1
#define W218X_GPIO_FUNC2_GPIO16_FUNC_SHIFT                              14
#define W218X_GPIO_FUNC2_GPIO16_FUNC_PWM                                0x4000
#define W218X_GPIO_FUNC2_GPIO20_FUNC                                    MAKE_64BIT_MASK(16, 2)   // Low in function 1, GPIO20 output in the others (ati-gpio-functions)
#define W218X_GPIO_FUNC2_GPIO20_FUNC_SHIFT                              16
#define W218X_GPIO_FUNC2_GPIO17_FUNC                                    MAKE_64BIT_MASK(18, 2)   // PWM2 output when 1
#define W218X_GPIO_FUNC2_GPIO17_FUNC_SHIFT                              18
#define W218X_GPIO_FUNC2_GPIO17_FUNC_PWM                                0x40000
#define W218X_GPIO_FUNC2_GPIO18_FUNC                                    MAKE_64BIT_MASK(20, 2)   // PWM3 output when 1
#define W218X_GPIO_FUNC2_GPIO18_FUNC_SHIFT                              20
#define W218X_GPIO_FUNC2_GPIO18_FUNC_PWM                                0x100000
#define W218X_GPIO_FUNC2_GPIO19_FUNC                                    MAKE_64BIT_MASK(22, 2)   // PWM4 output when 1
#define W218X_GPIO_FUNC2_GPIO19_FUNC_SHIFT                              22
#define W218X_GPIO_FUNC2_GPIO19_FUNC_PWM                                0x400000
#define W218X_GPIO_FUNC2_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIO_FUNC2_UNK24_SHIFT                                    24

/* Order of the LCD data lines for LCD_TYPE 0 to 3, on the TFT pads and in the TFT-CLI frames (ati-lcd-format) */
#define W218X_MMREG_454                                                 0x0454
#define W218X_MMREG_454_RED_REVERSE                                     BIT(0)                   // Line n of the six red lines carries bit 5 - n; a type with fewer bits loses the lines above its width
#define W218X_MMREG_454_RED_REVERSE_SHIFT                               0
#define W218X_MMREG_454_GREEN_REVERSE                                   BIT(1)                   // The same for green
#define W218X_MMREG_454_GREEN_REVERSE_SHIFT                             1
#define W218X_MMREG_454_BLUE_REVERSE                                    BIT(2)                   // The same for blue
#define W218X_MMREG_454_BLUE_REVERSE_SHIFT                              2
#define W218X_MMREG_454_SWAP_RED_BLUE                                   BIT(3)                   // Red and blue change places before the lines are reversed
#define W218X_MMREG_454_SWAP_RED_BLUE_SHIFT                             3

/* Straps; bits 27:24 are writable, writing 1 to bit 28 cuts the host off the chip (ati-reg-probe-bits) */
#define W218X_STRAPS                                                    0x0458
#define W218X_STRAPS_UNK0                                               MAKE_64BIT_MASK(0, 22)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_STRAPS_UNK0_SHIFT                                         0
#define W218X_STRAPS_XCLK_SRC                                           BIT(22)                  // 0: the PLL_32 runs from the 32 kHz clock, 1: direct crystal (ati_initialize_clock_parameters)
#define W218X_STRAPS_XCLK_SRC_SHIFT                                     22
#define W218X_STRAPS_UNK23                                              BIT(23)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_STRAPS_UNK23_SHIFT                                        23
#define W218X_STRAPS_UNK24                                              MAKE_64BIT_MASK(24, 4)   // Writable, reset 0x0
#define W218X_STRAPS_UNK24_SHIFT                                        24
#define W218X_STRAPS_UNK28                                              BIT(28)                  // A written 1 silences the chip until the next power-up (ati-control-bits); reads 0
#define W218X_STRAPS_UNK28_SHIFT                                        28
#define W218X_STRAPS_UNK29                                              MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_STRAPS_UNK29_SHIFT                                        29

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x01FF07FF */
#define W218X_MMREG_45C                                                 0x045C

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x01FF07FF */
#define W218X_MMREG_460                                                 0x0460

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x01FF01FF */
#define W218X_MMREG_464                                                 0x0464

/* Serial port of the TFT panel (SE CK on GPIO4, SE DO on GPIO5, function 1): three words of 16 bits, one bit per CRTC line, high bit first, two idle lines before every word (ati-panel-signals) */
#define W218X_MMREG_468                                                 0x0468
#define W218X_MMREG_468_UNK0                                            BIT(0)                   // No effect on the sent words
#define W218X_MMREG_468_UNK0_SHIFT                                      0
#define W218X_MMREG_468_DATA1                                           MAKE_64BIT_MASK(1, 10)   // Bits 11:2 of the first word, whose bits 15:12 are 1
#define W218X_MMREG_468_DATA1_SHIFT                                     1
#define W218X_MMREG_468_DATA2                                           MAKE_64BIT_MASK(11, 10)  // Bits 11:2 of the second word, whose bits 15:12 are 2; the third word is 0x8000
#define W218X_MMREG_468_DATA2_SHIFT                                     11
#define W218X_MMREG_468_OUTPUT_EN                                       BIT(21)                  // Port on GPIO4 and GPIO5 in every pin function
#define W218X_MMREG_468_OUTPUT_EN_SHIFT                                 21
#define W218X_MMREG_468_START                                           BIT(22)                  // A change from 0 to 1 sends the words while the CRTC runs
#define W218X_MMREG_468_START_SHIFT                                     22
#define W218X_MMREG_468_UNK23                                           MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_468_UNK23_SHIFT                                     23

/* 6-bit RGB panel interface: red, green and blue of a pixel in three DCLK; needs PCLK_SCLK_CNTL.UNK10 = 2 (ati-crtc-waveform) */
#define W218X_RGB6_CNTL                                                 0x046C
#define W218X_RGB6_CNTL_RGB6_EN                                         BIT(0)                   // Send one colour channel per DCLK; about one start of three leaves the CRTC on the undivided clock (ati-crtc-waveform)
#define W218X_RGB6_CNTL_RGB6_EN_SHIFT                                   0
#define W218X_RGB6_CNTL_RGB6_IO_SELECT                                  MAKE_64BIT_MASK(1, 2)    // Data lines of the interface; the others stay low (ati-crtc-waveform)
#define W218X_RGB6_CNTL_RGB6_IO_SELECT_SHIFT                            1
#define W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_5_0                         0x0
#define W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_11_6                        0x2
#define W218X_RGB6_CNTL_RGB6_IO_SELECT_LCDD_17_12                       0x4

/* LCD pad input enables (srmgpiov3 op 1) */
#define W218X_LCD_PAD_IE                                                0x0470
#define W218X_LCD_PAD_IE_PADS                                           MAKE_64BIT_MASK(0, 26)   // Bit n = LCDD n (17:0); LS 18, GS 19, SS 20, GOE 21, REV 22, DCLK 23, GCLK 24, FRAME 25 (ati-lcd-pads)
#define W218X_LCD_PAD_IE_PADS_SHIFT                                     0
#define W218X_LCD_PAD_IE_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_PAD_IE_UNK26_SHIFT                                    26

/* Second input enable of the LCD pads: a pad reads its level when its bit is set here or in LCD_PAD_IE (ati-lcd-pads) */
#define W218X_MMREG_474                                                 0x0474
#define W218X_MMREG_474_PADS                                            MAKE_64BIT_MASK(0, 26)   // Bits as in LCD_PAD_IE; REV has an input only here
#define W218X_MMREG_474_PADS_SHIFT                                      0
#define W218X_MMREG_474_UNK26                                           MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_474_UNK26_SHIFT                                     26

/* LCD pad pull-ups, srmgpiov3 op 5; same bit per pad as LCD_PAD_IE */
#define W218X_MMREG_478                                                 0x0478
#define W218X_MMREG_478_PULL_UP_OFF                                     MAKE_64BIT_MASK(0, 26)   // Pull-up disable per pad, reset ones (ati-lcd-pads)
#define W218X_MMREG_478_PULL_UP_OFF_SHIFT                               0
#define W218X_MMREG_478_UNK26                                           MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_478_UNK26_SHIFT                                     26

/* Second input enable of GPIO0 to GPIO19: a pin reads its level when its bit is set here or in GIO_SCHMEN (ati-gpio-functions) */
#define W218X_MMREG_47C                                                 0x047C
#define W218X_MMREG_47C_INPUT_EN                                        MAKE_64BIT_MASK(0, 20)   // Bit n enables GPIO n
#define W218X_MMREG_47C_INPUT_EN_SHIFT                                  0
#define W218X_MMREG_47C_UNK20                                           MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros
#define W218X_MMREG_47C_UNK20_SHIFT                                     20

/* GPIO 0-19 pull-ups, srmgpiov3 op 5 */
#define W218X_MMREG_480                                                 0x0480
#define W218X_MMREG_480_PULL_UP_OFF                                     MAKE_64BIT_MASK(0, 20)   // Pull-up disable, bit n = GPIO n, reset ones (ati-gpio-functions)
#define W218X_MMREG_480_PULL_UP_OFF_SHIFT                               0
#define W218X_MMREG_480_UNK20                                           MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_480_UNK20_SHIFT                                     20

/* Second input enable of GPIO20 to GPIO37, like MMREG_47C (ati-gpio-functions) */
#define W218X_MMREG_484                                                 0x0484
#define W218X_MMREG_484_INPUT_EN                                        MAKE_64BIT_MASK(0, 18)   // Bit n enables GPIO 20 + n
#define W218X_MMREG_484_INPUT_EN_SHIFT                                  0
#define W218X_MMREG_484_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros
#define W218X_MMREG_484_UNK18_SHIFT                                     18

/* GPIO 20-37 pull-ups, MMREG_480 layout */
#define W218X_MMREG_488                                                 0x0488
#define W218X_MMREG_488_PULL_UP_OFF                                     MAKE_64BIT_MASK(0, 18)   // Pull-up disable, bit n = GPIO 20 + n, reset ones (ati-gpio-functions)
#define W218X_MMREG_488_PULL_UP_OFF_SHIFT                               0
#define W218X_MMREG_488_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_488_UNK18_SHIFT                                     18

/* LCD pad GPIO output levels */
#define W218X_LCD_PAD_OUT                                               0x048C
#define W218X_LCD_PAD_OUT_PADS                                          MAKE_64BIT_MASK(0, 26)   // Bit n = srmgpiov3 LCD pad n: LCDD0-17 in bits 17:0, DCLK 18, SS 19, LS 20, GS 21, GCLK 22, GOE 23, REV 24, FRAME 25
#define W218X_LCD_PAD_OUT_PADS_SHIFT                                    0
#define W218X_LCD_PAD_OUT_UNK26                                         MAKE_64BIT_MASK(26, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_PAD_OUT_UNK26_SHIFT                                   26
#define W218X_LCD_PAD_OUT_GPIO_ALL                                      BIT(31)                  // Put every LCD pad in GPIO mode; used instead of LCD_PAD_GPIO on revision 0 chips
#define W218X_LCD_PAD_OUT_GPIO_ALL_SHIFT                                31

/* LCD pad input levels, read only */
#define W218X_LCD_PAD_IN                                                0x0490
#define W218X_LCD_PAD_IN_PADS                                           MAKE_64BIT_MASK(0, 26)   // Bit n = srmgpiov3 LCD pad n: LCDD0-17 in bits 17:0, DCLK 18, SS 19, LS 20, GS 21, GCLK 22, GOE 23, REV 24, FRAME 25
#define W218X_LCD_PAD_IN_PADS_SHIFT                                     0
#define W218X_LCD_PAD_IN_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_PAD_IN_UNK26_SHIFT                                    26

/* Per-pad GPIO mode: a set bit drives that LCD pad from LCD_PAD_OUT while the others stay with the CLI core (ati_gpio_apply) */
#define W218X_LCD_PAD_GPIO                                              0x0494
#define W218X_LCD_PAD_GPIO_PADS                                         MAKE_64BIT_MASK(0, 26)   // Bit n = srmgpiov3 LCD pad n: LCDD0-17 in bits 17:0, DCLK 18, SS 19, LS 20, GS 21, GCLK 22, GOE 23, REV 24, FRAME 25
#define W218X_LCD_PAD_GPIO_PADS_SHIFT                                   0
#define W218X_LCD_PAD_GPIO_UNK26                                        MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_LCD_PAD_GPIO_UNK26_SHIFT                                  26

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x0000FFFF */
#define W218X_MMREG_4A0                                                 0x04A0

/* Level override of GPIO2 and GPIO6; bits 5:0, 13:8 and 19:16 do not reach GPIO0-2, GPIO4-7, GPIO19 and GPIOC0 (ati-gpio-functions) */
#define W218X_MMREG_4A4                                                 0x04A4
#define W218X_MMREG_4A4_GPIO6_OVERRIDE                                  BIT(20)                  // Functions 0 to 2: an enabled GPIO6 takes GPIO6_LEVEL
#define W218X_MMREG_4A4_GPIO6_OVERRIDE_SHIFT                            20
#define W218X_MMREG_4A4_GPIO6_LEVEL                                     BIT(21)                  // Level for GPIO6_OVERRIDE; function 3 gives it to GPIO2 and GPIO6 without GPIO6_OVERRIDE
#define W218X_MMREG_4A4_GPIO6_LEVEL_SHIFT                               21

/* Display status */
#define W218X_GEN_STATUS                                                0x04B0
#define W218X_GEN_STATUS_LINE                                           MAKE_64BIT_MASK(0, 10)   // Line counter, 0 to CRTC_V_TOTAL, one line ahead of the pads (ati-crtc-waveform); stays on the last line after a triggered frame (ati-display, ati-tft-cli)
#define W218X_GEN_STATUS_LINE_SHIFT                                     0
#define W218X_GEN_STATUS_ACTIVE_V                                       BIT(10)                  // LINE is in ACTIVE_V_DISP, one line later (ati-display)
#define W218X_GEN_STATUS_ACTIVE_V_SHIFT                                 10
#define W218X_GEN_STATUS_LAST_ACTIVE_LINE                               BIT(11)                  // LINE is ACTIVE_V_END, the last active line (ati-crtc-waveform)
#define W218X_GEN_STATUS_LAST_ACTIVE_LINE_SHIFT                         11
#define W218X_GEN_STATUS_GS                                             BIT(12)                  // The GS signal of CRTC_GS, one pixel after its pad (ati-crtc-waveform)
#define W218X_GEN_STATUS_GS_SHIFT                                       12
#define W218X_GEN_STATUS_VBLANK                                         BIT(13)                  // Lines without active pixels, from the second one after the last active line (ati-crtc-waveform)
#define W218X_GEN_STATUS_VBLANK_SHIFT                                   13
#define W218X_GEN_STATUS_ACTIVE_H                                       BIT(14)                  // Active pixels of an active line (ati-crtc-waveform)
#define W218X_GEN_STATUS_ACTIVE_H_SHIFT                                 14
#define W218X_GEN_STATUS_FRAME                                          BIT(15)                  // The FRAME signal of CRTC_FRAME, two pixels after its pad (ati-crtc-waveform)
#define W218X_GEN_STATUS_FRAME_SHIFT                                    15
#define W218X_GEN_STATUS_CLI_CLK_SEL                                    BIT(16)                  // Display clock runs from the CLI clock; clear while a triggered frame runs (ati-display, ati-tft-cli)
#define W218X_GEN_STATUS_CLI_CLK_SEL_SHIFT                              16
#define W218X_GEN_STATUS_UNK17                                          MAKE_64BIT_MASK(17, 15)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GEN_STATUS_UNK17_SHIFT                                    17

/* Graphic window control (shadow in the driver context; also written by PM4 as index 0x12D) */
#define W218X_GRAPHIC_CNTL                                              0x04B4
#define W218X_GRAPHIC_CNTL_EN_CRTC                                      BIT(0)                   // CRTC enable (Marvin GRAPHIC_CTRL bit 10)
#define W218X_GRAPHIC_CNTL_EN_CRTC_SHIFT                                0
#define W218X_GRAPHIC_CNTL_UNK1                                         BIT(1)                   // Set and cleared with bits 0 and 2 by ati_set_display_engine_active
#define W218X_GRAPHIC_CNTL_UNK1_SHIFT                                   1
#define W218X_GRAPHIC_CNTL_EN_GRAPHIC                                   BIT(2)                   // Graphic window enable (Marvin GRAPHIC_CTRL bit 12); without it the background shows, OV1_GRAPHIC_KEY hides nothing and the overlay blends with the background (ati-overlay-key)
#define W218X_GRAPHIC_CNTL_EN_GRAPHIC_SHIFT                             2
#define W218X_GRAPHIC_CNTL_UNK3                                         BIT(3)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_CNTL_UNK3_SHIFT                                   3
#define W218X_GRAPHIC_CNTL_FORMAT                                       MAKE_64BIT_MASK(4, 6)    // Pixel format; 0 and 7 show white, codes from 8 are not formats (ati-graphic)
#define W218X_GRAPHIC_CNTL_FORMAT_SHIFT                                 4
#define W218X_GRAPHIC_CNTL_FORMAT_4BPP                                  0x10
#define W218X_GRAPHIC_CNTL_FORMAT_8BPP                                  0x20
#define W218X_GRAPHIC_CNTL_FORMAT_RGB332                                0x30
#define W218X_GRAPHIC_CNTL_FORMAT_ARGB4444                              0x40
#define W218X_GRAPHIC_CNTL_FORMAT_ARGB1555                              0x50
#define W218X_GRAPHIC_CNTL_FORMAT_RGB565                                0x60
#define W218X_GRAPHIC_CNTL_UNK10                                        MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_CNTL_UNK10_SHIFT                                  10
#define W218X_GRAPHIC_CNTL_LINE_WORDS                                   MAKE_64BIT_MASK(12, 10)  // Words read from every memory line. The window takes pixels from that stream without a break, so a wrong length shifts the next lines (ati-graphic)
#define W218X_GRAPHIC_CNTL_LINE_WORDS_SHIFT                             12
#define W218X_GRAPHIC_CNTL_UNK22                                        MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_CNTL_UNK22_SHIFT                                  22
#define W218X_GRAPHIC_CNTL_UNK24                                        MAKE_64BIT_MASK(24, 2)   // Writable, reset 0x0; no effect on the frame bytes
#define W218X_GRAPHIC_CNTL_UNK24_SHIFT                                  24
#define W218X_GRAPHIC_CNTL_UNK26                                        MAKE_64BIT_MASK(26, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_CNTL_UNK26_SHIFT                                  26
#define W218X_GRAPHIC_CNTL_SWAP_RED_BLUE                                BIT(30)                  // Exchange the red and the blue channel (ati-graphic)
#define W218X_GRAPHIC_CNTL_SWAP_RED_BLUE_SHIFT                          30
#define W218X_GRAPHIC_CNTL_SWAP_BYTES                                   BIT(31)                  // Exchange the bytes of a 16-bit pixel (ati-graphic)
#define W218X_GRAPHIC_CNTL_SWAP_BYTES_SHIFT                             31

/* Graphic window rotation and mirroring */
#define W218X_GRAPHIC_ROTATE                                            0x04B8
#define W218X_GRAPHIC_ROTATE_ROTATE                                     MAKE_64BIT_MASK(0, 2)    // 0 none, 1 90, 3 180, 2 270 degrees
#define W218X_GRAPHIC_ROTATE_ROTATE_SHIFT                               0
#define W218X_GRAPHIC_ROTATE_MIRROR_HORZ                                BIT(2)                   // Take the pixels of a window line in the opposite direction (ati-graphic)
#define W218X_GRAPHIC_ROTATE_MIRROR_HORZ_SHIFT                          2
#define W218X_GRAPHIC_ROTATE_MIRROR_VERT                                BIT(3)                   // Take the window lines in the opposite direction (ati-graphic)
#define W218X_GRAPHIC_ROTATE_MIRROR_VERT_SHIFT                          3
#define W218X_GRAPHIC_ROTATE_UNK4                                       MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_ROTATE_UNK4_SHIFT                                 4

/* Graphic surface address */
#define W218X_GRAPHIC_OFFSET                                            0x04BC
#define W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET                             MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_GRAPHIC_OFFSET_GRAPHIC_OFFSET_SHIFT                       0
#define W218X_GRAPHIC_OFFSET_UNK24                                      MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_OFFSET_UNK24_SHIFT                                24

/* Graphic surface address of buffer 1, bits 23:2 (ati-graphic) */
#define W218X_GRAPHIC_BUF1_OFFSET                                       0x04C0

/* Graphic surface address of buffer 2, bits 23:2 (ati-graphic) */
#define W218X_GRAPHIC_BUF2_OFFSET                                       0x04C4

/* Graphic buffer, 0 is GRAPHIC_OFFSET (ati-graphic); a write inside a frame takes effect with the next frame (ati-latch) */
#define W218X_GRAPHIC_BUF_SELECT                                        0x04CC
#define W218X_GRAPHIC_BUF_SELECT_BUF                                    MAKE_64BIT_MASK(0, 2)    // Buffer number; 3 shows buffer 0
#define W218X_GRAPHIC_BUF_SELECT_BUF_SHIFT                              0

/* Graphic register double buffering; without a request the graphic registers still take effect only at the start of a frame, LCD_BACKGROUND_COLOR and GAMMA_CNTL at once (ati-latch) */
#define W218X_GRAPHIC_DB_BUF_CNTL                                       0x04D0
#define W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF                             BIT(0)                   // Latch the graphic registers at the next frame (AHI ASIC_GRAPHIC_DB_BUF_CNTL__DB_BUF_EN)
#define W218X_GRAPHIC_DB_BUF_CNTL_EN_DB_BUF_SHIFT                       0
#define W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE                    BIT(1)                   // Latched graphic registers wait for the next frame
#define W218X_GRAPHIC_DB_BUF_CNTL_UPDATE_DB_BUF_DONE_SHIFT              1
#define W218X_GRAPHIC_DB_BUF_CNTL_UNK2                                  MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_DB_BUF_CNTL_UNK2_SHIFT                            2
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL                           MAKE_64BIT_MASK(4, 8)    // Register groups that wait for a request; a group whose bit is 0 applies at once (AHI ASIC_GRAPHIC_DB_BUF_CNTL__DB_BUF_CNTL, ati-latch)
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_SHIFT                     4
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CNTL                      0x10
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_ROTATE                    0x20
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_OFFSET                    0x40
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_PITCH                     0x80
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_WINDOW                    0x100
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CURSOR1                   0x200
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_CURSOR2                   0x400
#define W218X_GRAPHIC_DB_BUF_CNTL_DB_BUF_CNTL_UPDATE                    0x7F0
#define W218X_GRAPHIC_DB_BUF_CNTL_UNK12                                 MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_DB_BUF_CNTL_UNK12_SHIFT                           12

/* Graphic surface pitch in bytes */
#define W218X_GRAPHIC_PITCH                                             0x04D4
#define W218X_GRAPHIC_PITCH_GRAPHIC_PITCH                               MAKE_64BIT_MASK(0, 12)   // Marvin map; partly writable on the W2182
#define W218X_GRAPHIC_PITCH_GRAPHIC_PITCH_SHIFT                         0
#define W218X_GRAPHIC_PITCH_UNK12                                       MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_PITCH_UNK12_SHIFT                                 12

/* Graphic window horizontal position */
#define W218X_GRAPHIC_H_DISP                                            0x04D8
#define W218X_GRAPHIC_H_DISP_GRAPHIC_H_START                            MAKE_64BIT_MASK(0, 11)   // First pixel
#define W218X_GRAPHIC_H_DISP_GRAPHIC_H_START_SHIFT                      0
#define W218X_GRAPHIC_H_DISP_UNK11                                      MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_H_DISP_UNK11_SHIFT                                11
#define W218X_GRAPHIC_H_DISP_GRAPHIC_H_END                              MAKE_64BIT_MASK(16, 11)  // Pixel after the last one
#define W218X_GRAPHIC_H_DISP_GRAPHIC_H_END_SHIFT                        16
#define W218X_GRAPHIC_H_DISP_UNK27                                      MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_H_DISP_UNK27_SHIFT                                27

/* Graphic window vertical position */
#define W218X_GRAPHIC_V_DISP                                            0x04DC
#define W218X_GRAPHIC_V_DISP_GRAPHIC_V_START                            MAKE_64BIT_MASK(0, 10)   // First line
#define W218X_GRAPHIC_V_DISP_GRAPHIC_V_START_SHIFT                      0
#define W218X_GRAPHIC_V_DISP_UNK10                                      MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_V_DISP_UNK10_SHIFT                                10
#define W218X_GRAPHIC_V_DISP_GRAPHIC_V_END                              MAKE_64BIT_MASK(16, 10)  // Line after the last one
#define W218X_GRAPHIC_V_DISP_GRAPHIC_V_END_SHIFT                        16
#define W218X_GRAPHIC_V_DISP_UNK26                                      MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GRAPHIC_V_DISP_UNK26_SHIFT                                26

/* Active area horizontal position */
#define W218X_ACTIVE_H_DISP                                             0x04E0
#define W218X_ACTIVE_H_DISP_ACTIVE_H_START                              MAKE_64BIT_MASK(0, 11)   // First pixel
#define W218X_ACTIVE_H_DISP_ACTIVE_H_START_SHIFT                        0
#define W218X_ACTIVE_H_DISP_UNK11                                       MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_ACTIVE_H_DISP_UNK11_SHIFT                                 11
#define W218X_ACTIVE_H_DISP_ACTIVE_H_END                                MAKE_64BIT_MASK(16, 11)  // Pixel after the last one
#define W218X_ACTIVE_H_DISP_ACTIVE_H_END_SHIFT                          16
#define W218X_ACTIVE_H_DISP_UNK27                                       MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_ACTIVE_H_DISP_UNK27_SHIFT                                 27

/* Active area vertical position */
#define W218X_ACTIVE_V_DISP                                             0x04E4
#define W218X_ACTIVE_V_DISP_ACTIVE_V_START                              MAKE_64BIT_MASK(0, 10)   // First line
#define W218X_ACTIVE_V_DISP_ACTIVE_V_START_SHIFT                        0
#define W218X_ACTIVE_V_DISP_UNK10                                       MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_ACTIVE_V_DISP_UNK10_SHIFT                                 10
#define W218X_ACTIVE_V_DISP_ACTIVE_V_END                                MAKE_64BIT_MASK(16, 10)  // Line after the last one
#define W218X_ACTIVE_V_DISP_ACTIVE_V_END_SHIFT                          16
#define W218X_ACTIVE_V_DISP_UNK26                                       MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_ACTIVE_V_DISP_UNK26_SHIFT                                 26

/* Lines of the CRTC events, Marvin layout (ati-display) */
#define W218X_DISP_INT_CNTL                                             0x04E8
#define W218X_DISP_INT_CNTL_VLINE_INT_POS                               MAKE_64BIT_MASK(0, 10)   // Line that sets CRTC_VLINE_STAT; no event past CRTC_V_TOTAL
#define W218X_DISP_INT_CNTL_VLINE_INT_POS_SHIFT                         0
#define W218X_DISP_INT_CNTL_UNK10                                       MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_INT_CNTL_UNK10_SHIFT                                 10
#define W218X_DISP_INT_CNTL_HPOS_INT_POS                                MAKE_64BIT_MASK(16, 10)  // Marvin map; no effect on the VBLANK and VLINE events
#define W218X_DISP_INT_CNTL_HPOS_INT_POS_SHIFT                          16
#define W218X_DISP_INT_CNTL_UNK26                                       MAKE_64BIT_MASK(26, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_INT_CNTL_UNK26_SHIFT                                 26
#define W218X_DISP_INT_CNTL_UNK28                                       MAKE_64BIT_MASK(28, 2)   // Writable, reset 0x0
#define W218X_DISP_INT_CNTL_UNK28_SHIFT                                 28
#define W218X_DISP_INT_CNTL_VBLANK_INT_POL                              BIT(30)                  // CRTC_VBLANK_STAT is set by line ACTIVE_V_START (0) or ACTIVE_V_END (1)
#define W218X_DISP_INT_CNTL_VBLANK_INT_POL_SHIFT                        30
#define W218X_DISP_INT_CNTL_FRAME_INT_POL                               BIT(31)                  // Marvin map; no effect on the VBLANK and VLINE events
#define W218X_DISP_INT_CNTL_FRAME_INT_POL_SHIFT                         31

/* GPIO interrupts HWINT1 and HWINT2 (ati-gpio-interrupts) */
#define W218X_HW_INT                                                    0x04EC
#define W218X_HW_INT_HWINT1_POS                                         MAKE_64BIT_MASK(0, 5)    // GPIO whose edge sets CRTC_HWINT1_STAT
#define W218X_HW_INT_HWINT1_POS_SHIFT                                   0
#define W218X_HW_INT_HWINT2_POS                                         MAKE_64BIT_MASK(5, 5)    // GPIO whose edge sets CRTC_HWINT2_STAT
#define W218X_HW_INT_HWINT2_POS_SHIFT                                   5
#define W218X_HW_INT_HWINT1_POL                                         BIT(10)                  // Rising edge (0) or falling edge (1)
#define W218X_HW_INT_HWINT1_POL_SHIFT                                   10
#define W218X_HW_INT_HWINT2_POL                                         BIT(11)                  // Rising edge (0) or falling edge (1)
#define W218X_HW_INT_HWINT2_POL_SHIFT                                   11
#define W218X_HW_INT_HWINT1_EN_DB                                       BIT(12)                  // Marvin map; no effect, pulses of a few register writes of the CP still count
#define W218X_HW_INT_HWINT1_EN_DB_SHIFT                                 12
#define W218X_HW_INT_HWINT2_EN_DB                                       BIT(13)                  // Marvin map; no effect, pulses of a few register writes of the CP still count
#define W218X_HW_INT_HWINT2_EN_DB_SHIFT                                 13
#define W218X_HW_INT_UNK14                                              MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_HW_INT_UNK14_SHIFT                                        14

/* Scan area size */
#define W218X_CRTC_TOTAL                                                0x04F0
#define W218X_CRTC_TOTAL_CRTC_H_TOTAL                                   MAKE_64BIT_MASK(0, 11)   // Pixels per line minus 1
#define W218X_CRTC_TOTAL_CRTC_H_TOTAL_SHIFT                             0
#define W218X_CRTC_TOTAL_UNK11                                          MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_TOTAL_UNK11_SHIFT                                    11
#define W218X_CRTC_TOTAL_CRTC_V_TOTAL                                   MAKE_64BIT_MASK(16, 10)  // Lines per frame minus 1
#define W218X_CRTC_TOTAL_CRTC_V_TOTAL_SHIFT                             16
#define W218X_CRTC_TOTAL_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_TOTAL_UNK26_SHIFT                                    26

/* Scan start signal; without LCD_FORMAT.HR_TFT the SS pad shows ACTIVE_H_DISP and ACTIVE_V_DISP, and only SS_POL has an effect (ati-crtc) */
#define W218X_CRTC_SS                                                   0x04F4
#define W218X_CRTC_SS_SS_START                                          MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_SS_SS_START_SHIFT                                    0
#define W218X_CRTC_SS_UNK11                                             MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_SS_UNK11_SHIFT                                       11
#define W218X_CRTC_SS_SS_END                                            MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_SS_SS_END_SHIFT                                      16
#define W218X_CRTC_SS_UNK27                                             BIT(27)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_SS_UNK27_SHIFT                                       27
#define W218X_CRTC_SS_SS_ALIGN                                          BIT(28)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_SS_SS_ALIGN_SHIFT                                    28
#define W218X_CRTC_SS_SS_POL                                            BIT(29)                  // Marvin map; writable on the W2182
#define W218X_CRTC_SS_SS_POL_SHIFT                                      29
#define W218X_CRTC_SS_SS_RUN_MODE                                       BIT(30)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_SS_SS_RUN_MODE_SHIFT                                 30
#define W218X_CRTC_SS_SS_EN                                             BIT(31)                  // Marvin map; needed for SS_START and SS_END with HR_TFT (ati-crtc)
#define W218X_CRTC_SS_SS_EN_SHIFT                                       31

/* Latch start signal, high from START to END of every line; an END before START ends on the next line (ati-crtc) */
#define W218X_CRTC_LS                                                   0x04F8
#define W218X_CRTC_LS_LS_START                                          MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_LS_LS_START_SHIFT                                    0
#define W218X_CRTC_LS_UNK11                                             MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_LS_UNK11_SHIFT                                       11
#define W218X_CRTC_LS_LS_END                                            MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_LS_LS_END_SHIFT                                      16
#define W218X_CRTC_LS_UNK27                                             BIT(27)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_LS_UNK27_SHIFT                                       27
#define W218X_CRTC_LS_LS_ALIGN                                          BIT(28)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_LS_LS_ALIGN_SHIFT                                    28
#define W218X_CRTC_LS_LS_POL                                            BIT(29)                  // Marvin map; writable on the W2182
#define W218X_CRTC_LS_LS_POL_SHIFT                                      29
#define W218X_CRTC_LS_LS_RUN_MODE                                       BIT(30)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_LS_LS_RUN_MODE_SHIFT                                 30
#define W218X_CRTC_LS_LS_EN                                             BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CRTC_LS_LS_EN_SHIFT                                       31

/* REV signal of the panel on GPIO1; it changes once per line, but not in one line of a frame (ati-panel-signals). The REV pad input never changes (ati-crtc-waveform) */
#define W218X_CRTC_REV                                                  0x04FC
#define W218X_CRTC_REV_REV_POS                                          MAKE_64BIT_MASK(0, 11)   // Clock of the line that changes the signal
#define W218X_CRTC_REV_REV_POS_SHIFT                                    0
#define W218X_CRTC_REV_UNK11                                            MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_REV_UNK11_SHIFT                                      11
#define W218X_CRTC_REV_REV_ALIGN                                        BIT(16)                  // Marvin map; no effect on the signal
#define W218X_CRTC_REV_REV_ALIGN_SHIFT                                  16
#define W218X_CRTC_REV_REV_FREQ_NREF                                    MAKE_64BIT_MASK(17, 5)   // Lines between two changes minus 1 in the frames without refresh
#define W218X_CRTC_REV_REV_FREQ_NREF_SHIFT                              17
#define W218X_CRTC_REV_REV_EN                                           BIT(22)                  // Enable
#define W218X_CRTC_REV_REV_EN_SHIFT                                     22
#define W218X_CRTC_REV_UNK23                                            MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_REV_UNK23_SHIFT                                      23

/* DCLK signal; the pad ignores it and runs all the time for LCD_TYPE 0-3, in the active area for 4-8 (ati-crtc) */
#define W218X_CRTC_DCLK                                                 0x0500
#define W218X_CRTC_DCLK_DCLK_START                                      MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_DCLK_DCLK_START_SHIFT                                0
#define W218X_CRTC_DCLK_UNK11                                           MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_DCLK_UNK11_SHIFT                                     11
#define W218X_CRTC_DCLK_DCLK_END                                        MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_DCLK_DCLK_END_SHIFT                                  16
#define W218X_CRTC_DCLK_DCLK_RUN_MODE                                   MAKE_64BIT_MASK(27, 2)   // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_DCLK_DCLK_RUN_MODE_SHIFT                             27
#define W218X_CRTC_DCLK_DCLK_POL                                        BIT(29)                  // Marvin map; inverts DCLK (ati-crtc-waveform)
#define W218X_CRTC_DCLK_DCLK_POL_SHIFT                                  29
#define W218X_CRTC_DCLK_DCLK_ALIGN                                      BIT(30)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_DCLK_DCLK_ALIGN_SHIFT                                30
#define W218X_CRTC_DCLK_DCLK_EN                                         BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CRTC_DCLK_DCLK_EN_SHIFT                                   31

/* Gate start signal, high from GS_START of line GS_VPOS_START to GS_END of line GS_VPOS_END (ati-crtc) */
#define W218X_CRTC_GS                                                   0x0504
#define W218X_CRTC_GS_GS_START                                          MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_GS_GS_START_SHIFT                                    0
#define W218X_CRTC_GS_UNK11                                             MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GS_UNK11_SHIFT                                       11
#define W218X_CRTC_GS_GS_END                                            MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_GS_GS_END_SHIFT                                      16
#define W218X_CRTC_GS_UNK27                                             MAKE_64BIT_MASK(27, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GS_UNK27_SHIFT                                       27
#define W218X_CRTC_GS_GS_ALIGN                                          BIT(29)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_GS_GS_ALIGN_SHIFT                                    29
#define W218X_CRTC_GS_GS_POL                                            BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GS_GS_POL_SHIFT                                      30
#define W218X_CRTC_GS_GS_EN                                             BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GS_GS_EN_SHIFT                                       31

/* Gate start vertical position */
#define W218X_CRTC_VPOS_GS                                              0x0508
#define W218X_CRTC_VPOS_GS_GS_VPOS_START                                MAKE_64BIT_MASK(0, 10)   // Marvin map; writable on the W2182
#define W218X_CRTC_VPOS_GS_GS_VPOS_START_SHIFT                          0
#define W218X_CRTC_VPOS_GS_UNK10                                        MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_VPOS_GS_UNK10_SHIFT                                  10
#define W218X_CRTC_VPOS_GS_GS_VPOS_END                                  MAKE_64BIT_MASK(16, 10)  // Marvin map; writable on the W2182
#define W218X_CRTC_VPOS_GS_GS_VPOS_END_SHIFT                            16
#define W218X_CRTC_VPOS_GS_UNK26                                        MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_VPOS_GS_UNK26_SHIFT                                  26

/* GCLK signal, high from START to END of every line (ati-crtc) */
#define W218X_CRTC_GCLK                                                 0x050C
#define W218X_CRTC_GCLK_GCLK_START                                      MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_GCLK_GCLK_START_SHIFT                                0
#define W218X_CRTC_GCLK_UNK11                                           MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GCLK_UNK11_SHIFT                                     11
#define W218X_CRTC_GCLK_GCLK_END                                        MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_GCLK_GCLK_END_SHIFT                                  16
#define W218X_CRTC_GCLK_UNK27                                           MAKE_64BIT_MASK(27, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GCLK_UNK27_SHIFT                                     27
#define W218X_CRTC_GCLK_GCLK_ALIGN                                      BIT(29)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_GCLK_GCLK_ALIGN_SHIFT                                29
#define W218X_CRTC_GCLK_GCLK_POL                                        BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GCLK_GCLK_POL_SHIFT                                  30
#define W218X_CRTC_GCLK_GCLK_EN                                         BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GCLK_GCLK_EN_SHIFT                                   31

/* Gate output enable signal on the pad 0x77, high from START to END of every line (ati-crtc) */
#define W218X_CRTC_GOE                                                  0x0510
#define W218X_CRTC_GOE_GOE_START                                        MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_GOE_GOE_START_SHIFT                                  0
#define W218X_CRTC_GOE_UNK11                                            MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GOE_UNK11_SHIFT                                      11
#define W218X_CRTC_GOE_GOE_END                                          MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_GOE_GOE_END_SHIFT                                    16
#define W218X_CRTC_GOE_UNK27                                            MAKE_64BIT_MASK(27, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GOE_UNK27_SHIFT                                      27
#define W218X_CRTC_GOE_GOE_ALIGN                                        BIT(29)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_GOE_GOE_ALIGN_SHIFT                                  29
#define W218X_CRTC_GOE_GOE_POL                                          BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GOE_GOE_POL_SHIFT                                    30
#define W218X_CRTC_GOE_GOE_EN                                           BIT(31)                  // Marvin map; writable on the W2182
#define W218X_CRTC_GOE_GOE_EN_SHIFT                                     31

/* FRAME signal on the pad 0x79, high from START to END of line CRTC_FR_VPOS (ati-crtc); it comes 2 pixels before the signals of the other registers with the same START (ati-crtc-waveform) */
#define W218X_CRTC_FRAME                                                0x0514
#define W218X_CRTC_FRAME_CRTC_FR_START                                  MAKE_64BIT_MASK(0, 11)   // Marvin map; writable on the W2182
#define W218X_CRTC_FRAME_CRTC_FR_START_SHIFT                            0
#define W218X_CRTC_FRAME_UNK11                                          MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_FRAME_UNK11_SHIFT                                    11
#define W218X_CRTC_FRAME_CRTC_FR_END                                    MAKE_64BIT_MASK(16, 11)  // Marvin map; writable on the W2182
#define W218X_CRTC_FRAME_CRTC_FR_END_SHIFT                              16
#define W218X_CRTC_FRAME_UNK27                                          MAKE_64BIT_MASK(27, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_FRAME_UNK27_SHIFT                                    27
#define W218X_CRTC_FRAME_CRTC_FRAME_EN                                  BIT(30)                  // Marvin map; writable on the W2182
#define W218X_CRTC_FRAME_CRTC_FRAME_EN_SHIFT                            30
#define W218X_CRTC_FRAME_CRTC_FRAME_ALIGN                               BIT(31)                  // Marvin map; no effect on the pad (ati-crtc-waveform)
#define W218X_CRTC_FRAME_CRTC_FRAME_ALIGN_SHIFT                         31

/* FRAME signal vertical position */
#define W218X_CRTC_FRAME_VPOS                                           0x0518
#define W218X_CRTC_FRAME_VPOS_CRTC_FR_VPOS                              MAKE_64BIT_MASK(0, 10)   // Marvin map; writable on the W2182
#define W218X_CRTC_FRAME_VPOS_CRTC_FR_VPOS_SHIFT                        0
#define W218X_CRTC_FRAME_VPOS_UNK10                                     MAKE_64BIT_MASK(10, 22)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_FRAME_VPOS_UNK10_SHIFT                               10

/* PS2 signal of the panel (GPIO10), Marvin layout */
#define W218X_CRTC_PS2                                                  0x051C
#define W218X_CRTC_PS2_PS2_START                                        MAKE_64BIT_MASK(0, 11)   // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_PS2_START_SHIFT                                  0
#define W218X_CRTC_PS2_UNK11                                            MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS2_UNK11_SHIFT                                      11
#define W218X_CRTC_PS2_PS2_END                                          MAKE_64BIT_MASK(16, 11)  // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_PS2_END_SHIFT                                    16
#define W218X_CRTC_PS2_UNK27                                            MAKE_64BIT_MASK(27, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS2_UNK27_SHIFT                                      27
#define W218X_CRTC_PS2_PS2_POL                                          BIT(30)                  // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_PS2_POL_SHIFT                                    30
#define W218X_CRTC_PS2_PS2_EN                                           BIT(31)                  // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_PS2_EN_SHIFT                                     31

/* PS2 signal vertical position, Marvin layout */
#define W218X_CRTC_PS2_VPOS                                             0x0520
#define W218X_CRTC_PS2_VPOS_PS2_VPOS_START                              MAKE_64BIT_MASK(0, 10)   // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_VPOS_PS2_VPOS_START_SHIFT                        0
#define W218X_CRTC_PS2_VPOS_UNK10                                       MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS2_VPOS_UNK10_SHIFT                                 10
#define W218X_CRTC_PS2_VPOS_PS2_VPOS_END                                MAKE_64BIT_MASK(16, 10)  // Marvin map; its pin is not reachable
#define W218X_CRTC_PS2_VPOS_PS2_VPOS_END_SHIFT                          16
#define W218X_CRTC_PS2_VPOS_UNK26                                       MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS2_VPOS_UNK26_SHIFT                                 26

/* PS1 signal of the panel on GPIO0, high from START to END of every line; off in the frames without refresh (ati-panel-signals) */
#define W218X_CRTC_PS1_ACTIVE                                           0x0524
#define W218X_CRTC_PS1_ACTIVE_PS1_H_START                               MAKE_64BIT_MASK(0, 11)   // First clock
#define W218X_CRTC_PS1_ACTIVE_PS1_H_START_SHIFT                         0
#define W218X_CRTC_PS1_ACTIVE_UNK11                                     MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS1_ACTIVE_UNK11_SHIFT                               11
#define W218X_CRTC_PS1_ACTIVE_PS1_H_END                                 MAKE_64BIT_MASK(16, 11)  // Clock after the last one; END = START gives no pulse
#define W218X_CRTC_PS1_ACTIVE_PS1_H_END_SHIFT                           16
#define W218X_CRTC_PS1_ACTIVE_UNK27                                     MAKE_64BIT_MASK(27, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS1_ACTIVE_UNK27_SHIFT                               27
#define W218X_CRTC_PS1_ACTIVE_PS1_POL                                   BIT(29)                  // Invert the signal, also while it is disabled
#define W218X_CRTC_PS1_ACTIVE_PS1_POL_SHIFT                             29
#define W218X_CRTC_PS1_ACTIVE_PS1_EN                                    BIT(30)                  // Enable the pulses
#define W218X_CRTC_PS1_ACTIVE_PS1_EN_SHIFT                              30
#define W218X_CRTC_PS1_ACTIVE_PS1_USE_NACTIVE                           BIT(31)                  // Marvin map; no effect on the signal
#define W218X_CRTC_PS1_ACTIVE_PS1_USE_NACTIVE_SHIFT                     31

/* Second PS1 window, Marvin layout; no effect on the signal */
#define W218X_CRTC_PS1_NACTIVE                                          0x0528
#define W218X_CRTC_PS1_NACTIVE_PS1_H_START_NA                           MAKE_64BIT_MASK(0, 11)   // Marvin map; no effect on the signal
#define W218X_CRTC_PS1_NACTIVE_PS1_H_START_NA_SHIFT                     0
#define W218X_CRTC_PS1_NACTIVE_UNK11                                    MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS1_NACTIVE_UNK11_SHIFT                              11
#define W218X_CRTC_PS1_NACTIVE_PS1_H_END_NA                             MAKE_64BIT_MASK(16, 11)  // Marvin map; no effect on the signal
#define W218X_CRTC_PS1_NACTIVE_PS1_H_END_NA_SHIFT                       16
#define W218X_CRTC_PS1_NACTIVE_UNK27                                    MAKE_64BIT_MASK(27, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PS1_NACTIVE_UNK27_SHIFT                              27
#define W218X_CRTC_PS1_NACTIVE_PS1_EN_NA                                BIT(31)                  // Marvin map; no effect on the signal
#define W218X_CRTC_PS1_NACTIVE_PS1_EN_NA_SHIFT                          31

/* Second GCLK pulse, Marvin layout */
#define W218X_CRTC_GCLK_EXT                                             0x052C
#define W218X_CRTC_GCLK_EXT_GCLK_ALTER_START                            MAKE_64BIT_MASK(0, 10)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_GCLK_EXT_GCLK_ALTER_START_SHIFT                      0
#define W218X_CRTC_GCLK_EXT_UNK10                                       MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GCLK_EXT_UNK10_SHIFT                                 10
#define W218X_CRTC_GCLK_EXT_GCLK_ALTER_WIDTH                            MAKE_64BIT_MASK(16, 2)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_GCLK_EXT_GCLK_ALTER_WIDTH_SHIFT                      16
#define W218X_CRTC_GCLK_EXT_GCLK_EN_ALTER                               BIT(18)                  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_GCLK_EXT_GCLK_EN_ALTER_SHIFT                         18
#define W218X_CRTC_GCLK_EXT_GCLK_DB_WIDTH                               MAKE_64BIT_MASK(19, 2)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_GCLK_EXT_GCLK_DB_WIDTH_SHIFT                         19
#define W218X_CRTC_GCLK_EXT_UNK21                                       MAKE_64BIT_MASK(21, 11)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_GCLK_EXT_UNK21_SHIFT                                 21

/* ALW signal of the panel, Marvin layout; for the FRAME pad of an ULC panel */
#define W218X_CRTC_ALW                                                  0x0530
#define W218X_CRTC_ALW_ALW_HSTART                                       MAKE_64BIT_MASK(0, 11)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_ALW_HSTART_SHIFT                                 0
#define W218X_CRTC_ALW_UNK11                                            MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_ALW_UNK11_SHIFT                                      11
#define W218X_CRTC_ALW_ALW_HEND                                         MAKE_64BIT_MASK(16, 11)  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_ALW_HEND_SHIFT                                   16
#define W218X_CRTC_ALW_UNK27                                            MAKE_64BIT_MASK(27, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_ALW_UNK27_SHIFT                                      27
#define W218X_CRTC_ALW_ALW_DELAY                                        BIT(30)                  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_ALW_DELAY_SHIFT                                  30
#define W218X_CRTC_ALW_ALW_EN                                           BIT(31)                  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_ALW_EN_SHIFT                                     31

/* ALW signal vertical position, Marvin layout */
#define W218X_CRTC_ALW_VPOS                                             0x0534
#define W218X_CRTC_ALW_VPOS_ALW_VSTART                                  MAKE_64BIT_MASK(0, 10)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_VPOS_ALW_VSTART_SHIFT                            0
#define W218X_CRTC_ALW_VPOS_UNK10                                       MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_ALW_VPOS_UNK10_SHIFT                                 10
#define W218X_CRTC_ALW_VPOS_ALW_VEND                                    MAKE_64BIT_MASK(16, 10)  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_ALW_VPOS_ALW_VEND_SHIFT                              16
#define W218X_CRTC_ALW_VPOS_UNK26                                       MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_ALW_VPOS_UNK26_SHIFT                                 26

/* PSK signal, Marvin layout; ECK runs only while it is high (ati-panel-signals). High in a partial refresh outside of the window, low in a normal refresh. Its pin is GPIO8 */
#define W218X_CRTC_PSK                                                  0x0538
#define W218X_CRTC_PSK_PSK_VSTART                                       MAKE_64BIT_MASK(0, 10)   // Line of the first refreshed frame that starts the window
#define W218X_CRTC_PSK_PSK_VSTART_SHIFT                                 0
#define W218X_CRTC_PSK_UNK10                                            MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PSK_UNK10_SHIFT                                      10
#define W218X_CRTC_PSK_PSK_VEND                                         MAKE_64BIT_MASK(16, 10)  // Line of the last refreshed frame that ends the window
#define W218X_CRTC_PSK_PSK_VEND_SHIFT                                   16
#define W218X_CRTC_PSK_UNK26                                            MAKE_64BIT_MASK(26, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PSK_UNK26_SHIFT                                      26
#define W218X_CRTC_PSK_PSK_POL                                          BIT(30)                  // Invert the signal, also while it is disabled
#define W218X_CRTC_PSK_PSK_POL_SHIFT                                    30
#define W218X_CRTC_PSK_PSK_EN                                           BIT(31)                  // Enable; a disabled signal is low
#define W218X_CRTC_PSK_PSK_EN_SHIFT                                     31

/* PSK signal horizontal position, Marvin layout */
#define W218X_CRTC_PSK_HPOS                                             0x053C
#define W218X_CRTC_PSK_HPOS_PSK_HSTART                                  MAKE_64BIT_MASK(0, 11)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_PSK_HPOS_PSK_HSTART_SHIFT                            0
#define W218X_CRTC_PSK_HPOS_UNK11                                       MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PSK_HPOS_UNK11_SHIFT                                 11
#define W218X_CRTC_PSK_HPOS_PSK_HEND                                    MAKE_64BIT_MASK(16, 11)  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_PSK_HPOS_PSK_HEND_SHIFT                              16
#define W218X_CRTC_PSK_HPOS_UNK27                                       MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_PSK_HPOS_UNK27_SHIFT                                 27

/* CV4 signal of the panel on GPIO7; without REFRESH_CNTL.REF_CNTL it stays high, or low with CV4_POL (ati-panel-signals) */
#define W218X_CRTC_CV4_START                                            0x0540
#define W218X_CRTC_CV4_START_CV4_VSTART                                 MAKE_64BIT_MASK(0, 10)   // Line of the first refreshed frame that sets the signal
#define W218X_CRTC_CV4_START_CV4_VSTART_SHIFT                           0
#define W218X_CRTC_CV4_START_UNK10                                      MAKE_64BIT_MASK(10, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_CV4_START_UNK10_SHIFT                                10
#define W218X_CRTC_CV4_START_CV4_POL                                    BIT(30)                  // Invert the signal
#define W218X_CRTC_CV4_START_CV4_POL_SHIFT                              30
#define W218X_CRTC_CV4_START_CV4_EN                                     BIT(31)                  // Enable
#define W218X_CRTC_CV4_START_CV4_EN_SHIFT                               31

/* End of the CV4 signal in the last refreshed frame (ati-panel-signals) */
#define W218X_CRTC_CV4_END                                              0x0544
#define W218X_CRTC_CV4_END_CV4_VEND1                                    MAKE_64BIT_MASK(0, 10)   // Line that clears the signal in every second refresh
#define W218X_CRTC_CV4_END_CV4_VEND1_SHIFT                              0
#define W218X_CRTC_CV4_END_UNK10                                        MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_CV4_END_UNK10_SHIFT                                  10
#define W218X_CRTC_CV4_END_CV4_VEND2                                    MAKE_64BIT_MASK(16, 10)  // Line that clears the signal in the other refreshes
#define W218X_CRTC_CV4_END_CV4_VEND2_SHIFT                              16
#define W218X_CRTC_CV4_END_UNK26                                        MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_CV4_END_UNK26_SHIFT                                  26

/* CV4 signal horizontal position, Marvin layout */
#define W218X_CRTC_CV4_HPOS                                             0x0548
#define W218X_CRTC_CV4_HPOS_CV4_HSTART                                  MAKE_64BIT_MASK(0, 11)   // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_CV4_HPOS_CV4_HSTART_SHIFT                            0
#define W218X_CRTC_CV4_HPOS_UNK11                                       MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_CV4_HPOS_UNK11_SHIFT                                 11
#define W218X_CRTC_CV4_HPOS_CV4_HEND                                    MAKE_64BIT_MASK(16, 11)  // Marvin map; no effect on any LCD pad or GPIO
#define W218X_CRTC_CV4_HPOS_CV4_HEND_SHIFT                              16
#define W218X_CRTC_CV4_HPOS_UNK27                                       MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_CV4_HPOS_UNK27_SHIFT                                 27

/* ECK signal of the panel on GPIO2; runs only while PSK is high (ati-panel-signals) */
#define W218X_CRTC_ECK                                                  0x054C
#define W218X_CRTC_ECK_ECK_FREQ1                                        MAKE_64BIT_MASK(0, 3)    // Lines between two changes: 1, 2, 4, 5 and 8 for 0 to 4, 1 for 5 to 7
#define W218X_CRTC_ECK_ECK_FREQ1_SHIFT                                  0
#define W218X_CRTC_ECK_ECK_EN                                           BIT(3)                   // Enable
#define W218X_CRTC_ECK_ECK_EN_SHIFT                                     3
#define W218X_CRTC_ECK_UNK4                                             MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_ECK_UNK4_SHIFT                                       4

/* CRTC counter value while stopped */
#define W218X_CRTC_DEFAULT_COUNT                                        0x0550
#define W218X_CRTC_DEFAULT_COUNT_CRTC_HCOUNT_DEF                        MAKE_64BIT_MASK(0, 11)   // Marvin map; no effect on the start of a single frame
#define W218X_CRTC_DEFAULT_COUNT_CRTC_HCOUNT_DEF_SHIFT                  0
#define W218X_CRTC_DEFAULT_COUNT_UNK11                                  MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_DEFAULT_COUNT_UNK11_SHIFT                            11
#define W218X_CRTC_DEFAULT_COUNT_CRTC_VCOUNT_DEF                        MAKE_64BIT_MASK(16, 10)  // Marvin map; no effect on the start of a single frame
#define W218X_CRTC_DEFAULT_COUNT_CRTC_VCOUNT_DEF_SHIFT                  16
#define W218X_CRTC_DEFAULT_COUNT_UNK26                                  MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CRTC_DEFAULT_COUNT_UNK26_SHIFT                            26

/* Partial refresh, Marvin layout; in the frames without refresh DCLK, LS, GS and GCLK keep their inactive level (ati-crtc-waveform) */
#define W218X_REFRESH_CNTL                                              0x0554
#define W218X_REFRESH_CNTL_REF_FRAME                                    MAKE_64BIT_MASK(0, 3)    // Refreshed frames of a cycle minus 1
#define W218X_REFRESH_CNTL_REF_FRAME_SHIFT                              0
#define W218X_REFRESH_CNTL_NREF_FRAME                                   MAKE_64BIT_MASK(3, 5)    // Frames without refresh of a cycle minus 1
#define W218X_REFRESH_CNTL_NREF_FRAME_SHIFT                             3
#define W218X_REFRESH_CNTL_REF_CNTL                                     BIT(8)                   // Enable the partial refresh
#define W218X_REFRESH_CNTL_REF_CNTL_SHIFT                               8
#define W218X_REFRESH_CNTL_STOP_SM_NREF                                 BIT(9)                   // Marvin map; no effect on the signals of the panel
#define W218X_REFRESH_CNTL_STOP_SM_NREF_SHIFT                           9
#define W218X_REFRESH_CNTL_STOP_REQ_NREF                                BIT(10)                  // Marvin map; no effect on the signals of the panel
#define W218X_REFRESH_CNTL_STOP_REQ_NREF_SHIFT                          10
#define W218X_REFRESH_CNTL_UNK11                                        MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REFRESH_CNTL_UNK11_SHIFT                                  11

/* Hardware cursor 1: 32 pixels per line, 2 bits per pixel, bits 7:6 of a byte first; 0 COLOR0, 1 COLOR1, 2 transparent, 3 inverts the picture below (ati-cursor) */
#define W218X_CURSOR1_CNTL                                              0x0558
#define W218X_CURSOR1_CNTL_ENABLE                                       BIT(0)                   // Show the cursor
#define W218X_CURSOR1_CNTL_ENABLE_SHIFT                                 0
#define W218X_CURSOR1_CNTL_EARLY_LINE                                   BIT(1)                   // With ENABLE: the window starts one line earlier (ati-cursor)
#define W218X_CURSOR1_CNTL_EARLY_LINE_SHIFT                             1

/* Address of the image, a multiple of 4; takes effect without a latch request, at the start of a frame */
#define W218X_CURSOR1_OFFSET                                            0x055C

/* Cursor 1 window, horizontal; counted from the first pixel of the scan, not of the graphic window (ati-cursor) */
#define W218X_CURSOR1_H_POS                                             0x0560
#define W218X_CURSOR1_H_POS_START                                       MAKE_64BIT_MASK(0, 11)   // First pixel
#define W218X_CURSOR1_H_POS_START_SHIFT                                 0
#define W218X_CURSOR1_H_POS_END                                         MAKE_64BIT_MASK(16, 11)  // Pixel after the last one
#define W218X_CURSOR1_H_POS_END_SHIFT                                   16

/* Cursor 1 window, vertical */
#define W218X_CURSOR1_V_POS                                             0x0564
#define W218X_CURSOR1_V_POS_START                                       MAKE_64BIT_MASK(0, 10)   // First line
#define W218X_CURSOR1_V_POS_START_SHIFT                                 0
#define W218X_CURSOR1_V_POS_END                                         MAKE_64BIT_MASK(16, 10)  // Line after the last one
#define W218X_CURSOR1_V_POS_END_SHIFT                                   16

/* Colour of the code 0 */
#define W218X_CURSOR1_COLOR0                                            0x0568
#define W218X_CURSOR1_COLOR0_RED                                        MAKE_64BIT_MASK(0, 8)
#define W218X_CURSOR1_COLOR0_RED_SHIFT                                  0
#define W218X_CURSOR1_COLOR0_GREEN                                      MAKE_64BIT_MASK(8, 8)
#define W218X_CURSOR1_COLOR0_GREEN_SHIFT                                8
#define W218X_CURSOR1_COLOR0_BLUE                                       MAKE_64BIT_MASK(16, 8)
#define W218X_CURSOR1_COLOR0_BLUE_SHIFT                                 16

/* Colour of the code 1 */
#define W218X_CURSOR1_COLOR1                                            0x056C
#define W218X_CURSOR1_COLOR1_RED                                        MAKE_64BIT_MASK(0, 8)
#define W218X_CURSOR1_COLOR1_RED_SHIFT                                  0
#define W218X_CURSOR1_COLOR1_GREEN                                      MAKE_64BIT_MASK(8, 8)
#define W218X_CURSOR1_COLOR1_GREEN_SHIFT                                8
#define W218X_CURSOR1_COLOR1_BLUE                                       MAKE_64BIT_MASK(16, 8)
#define W218X_CURSOR1_COLOR1_BLUE_SHIFT                                 16

/* Hardware cursor 2: 32 pixels per line, 2 bits per pixel, bits 7:6 of a byte first; 0 COLOR0, 1 COLOR1, 2 transparent, 3 inverts the picture below (ati-cursor) */
#define W218X_CURSOR2_CNTL                                              0x0570
#define W218X_CURSOR2_CNTL_ENABLE                                       BIT(0)                   // Show the cursor
#define W218X_CURSOR2_CNTL_ENABLE_SHIFT                                 0
#define W218X_CURSOR2_CNTL_EARLY_LINE                                   BIT(1)                   // With ENABLE: the window starts one line earlier (ati-cursor)
#define W218X_CURSOR2_CNTL_EARLY_LINE_SHIFT                             1

/* Address of the image, a multiple of 4; takes effect without a latch request */
#define W218X_CURSOR2_OFFSET                                            0x0574

/* Cursor 2 window, horizontal */
#define W218X_CURSOR2_H_POS                                             0x0578
#define W218X_CURSOR2_H_POS_START                                       MAKE_64BIT_MASK(0, 11)   // First pixel
#define W218X_CURSOR2_H_POS_START_SHIFT                                 0
#define W218X_CURSOR2_H_POS_END                                         MAKE_64BIT_MASK(16, 11)  // Pixel after the last one
#define W218X_CURSOR2_H_POS_END_SHIFT                                   16

/* Cursor 2 window, vertical */
#define W218X_CURSOR2_V_POS                                             0x057C
#define W218X_CURSOR2_V_POS_START                                       MAKE_64BIT_MASK(0, 10)   // First line
#define W218X_CURSOR2_V_POS_START_SHIFT                                 0
#define W218X_CURSOR2_V_POS_END                                         MAKE_64BIT_MASK(16, 10)  // Line after the last one
#define W218X_CURSOR2_V_POS_END_SHIFT                                   16

/* Colour of the code 0 */
#define W218X_CURSOR2_COLOR0                                            0x0580
#define W218X_CURSOR2_COLOR0_RED                                        MAKE_64BIT_MASK(0, 8)
#define W218X_CURSOR2_COLOR0_RED_SHIFT                                  0
#define W218X_CURSOR2_COLOR0_GREEN                                      MAKE_64BIT_MASK(8, 8)
#define W218X_CURSOR2_COLOR0_GREEN_SHIFT                                8
#define W218X_CURSOR2_COLOR0_BLUE                                       MAKE_64BIT_MASK(16, 8)
#define W218X_CURSOR2_COLOR0_BLUE_SHIFT                                 16

/* Colour of the code 1 */
#define W218X_CURSOR2_COLOR1                                            0x0584
#define W218X_CURSOR2_COLOR1_RED                                        MAKE_64BIT_MASK(0, 8)
#define W218X_CURSOR2_COLOR1_RED_SHIFT                                  0
#define W218X_CURSOR2_COLOR1_GREEN                                      MAKE_64BIT_MASK(8, 8)
#define W218X_CURSOR2_COLOR1_GREEN_SHIFT                                8
#define W218X_CURSOR2_COLOR1_BLUE                                       MAKE_64BIT_MASK(16, 8)
#define W218X_CURSOR2_COLOR1_BLUE_SHIFT                                 16

/* Image position of the first pixel of the window */
#define W218X_CURSOR1_XY_OFFSET                                         0x0588
#define W218X_CURSOR1_XY_OFFSET_X                                       MAKE_64BIT_MASK(0, 5)    // Pixel; the line repeats after 32 pixels
#define W218X_CURSOR1_XY_OFFSET_X_SHIFT                                 0
#define W218X_CURSOR1_XY_OFFSET_Y                                       MAKE_64BIT_MASK(8, 5)    // Line
#define W218X_CURSOR1_XY_OFFSET_Y_SHIFT                                 8

/* Image position of the first pixel of the window */
#define W218X_CURSOR2_XY_OFFSET                                         0x058C
#define W218X_CURSOR2_XY_OFFSET_X                                       MAKE_64BIT_MASK(0, 5)    // Pixel; the line repeats after 32 pixels
#define W218X_CURSOR2_XY_OFFSET_X_SHIFT                                 0
#define W218X_CURSOR2_XY_OFFSET_Y                                       MAKE_64BIT_MASK(8, 5)    // Line
#define W218X_CURSOR2_XY_OFFSET_Y_SHIFT                                 8

/* YUV to RGB conversion of the overlays (AHI ahioverlayv1 VIDEO_CTRL) */
#define W218X_DISP_YUV_CNTL                                             0x0590
#define W218X_DISP_YUV_CNTL_YUV2RGB_EN                                  BIT(0)                   // Convert; the firmware sets it for the YUV overlay formats
#define W218X_DISP_YUV_CNTL_YUV2RGB_EN_SHIFT                            0
#define W218X_DISP_YUV_CNTL_YUV2RGB_OPTION                              BIT(1)                   // AHI sets it for a colour temperature of 9800 K; the V factor of red is 25/16, not 2 (ati-overlay)
#define W218X_DISP_YUV_CNTL_YUV2RGB_OPTION_SHIFT                        1
#define W218X_DISP_YUV_CNTL_DIS_LIMIT                                   BIT(2)                   // Limit Y and UV only from below, to 16 (Marvin VIDEO_CTRL.DIS_LIMIT; ati-overlay)
#define W218X_DISP_YUV_CNTL_DIS_LIMIT_SHIFT                             2
#define W218X_DISP_YUV_CNTL_UNK3                                        BIT(3)                   // Writable, reset 0; no effect on the picture
#define W218X_DISP_YUV_CNTL_UNK3_SHIFT                                  3
#define W218X_DISP_YUV_CNTL_UNK4                                        MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_YUV_CNTL_UNK4_SHIFT                                  4

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x0000007F */
#define W218X_MMREG_594                                                 0x0594

/* Gamma correction enables (W2294 TRM 3.10.3.4 GAMMA CTRL; ati-gamma); it takes 8 bits per channel, the unscaled formats with fewer bits have the two low bits set */
#define W218X_GAMMA_CNTL                                                0x0598
#define W218X_GAMMA_CNTL_GRAPHIC_EN                                     BIT(0)                   // Graphics and background; set for rgbGammaSelect 2 and 3
#define W218X_GAMMA_CNTL_GRAPHIC_EN_SHIFT                               0
#define W218X_GAMMA_CNTL_OV1_EN                                         BIT(1)                   // Overlay 1; set with OV2_EN for rgbGammaSelect 1 and 3
#define W218X_GAMMA_CNTL_OV1_EN_SHIFT                                   1
#define W218X_GAMMA_CNTL_OV2_EN                                         BIT(2)                   // Overlay 2
#define W218X_GAMMA_CNTL_OV2_EN_SHIFT                                   2

/* Red curve points 1-4, Marvin layout; OEM redGammaValue1. Point 0 is 0; the value 4 * c + 3 of a 6-bit channel selects a segment of 32 (ati-gamma) */
#define W218X_GAMMA_VALUE1                                              0x059C
#define W218X_GAMMA_VALUE1_GAMMA1                                       MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE1_GAMMA1_SHIFT                                 0
#define W218X_GAMMA_VALUE1_GAMMA2                                       MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE1_GAMMA2_SHIFT                                 8
#define W218X_GAMMA_VALUE1_GAMMA3                                       MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE1_GAMMA3_SHIFT                                 16
#define W218X_GAMMA_VALUE1_GAMMA4                                       MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE1_GAMMA4_SHIFT                                 24

/* Red curve points 5-8, Marvin layout; OEM redGammaValue2 */
#define W218X_GAMMA_VALUE2                                              0x05A0
#define W218X_GAMMA_VALUE2_GAMMA5                                       MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE2_GAMMA5_SHIFT                                 0
#define W218X_GAMMA_VALUE2_GAMMA6                                       MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE2_GAMMA6_SHIFT                                 8
#define W218X_GAMMA_VALUE2_GAMMA7                                       MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE2_GAMMA7_SHIFT                                 16
#define W218X_GAMMA_VALUE2_GAMMA8                                       MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE2_GAMMA8_SHIFT                                 24

/* Red curve segment slopes, Marvin layout; OEM redGammaSlope. 0: 1, 1: 2, 2: 3, 3: 4, 4: 1/2, 5: 1/4, 6 and 7: 1; the next point limits the result (ati-gamma) */
#define W218X_GAMMA_SLOPE                                               0x05A4
#define W218X_GAMMA_SLOPE_SLOPE1                                        MAKE_64BIT_MASK(0, 3)
#define W218X_GAMMA_SLOPE_SLOPE1_SHIFT                                  0
#define W218X_GAMMA_SLOPE_SLOPE2                                        MAKE_64BIT_MASK(3, 3)
#define W218X_GAMMA_SLOPE_SLOPE2_SHIFT                                  3
#define W218X_GAMMA_SLOPE_SLOPE3                                        MAKE_64BIT_MASK(6, 3)
#define W218X_GAMMA_SLOPE_SLOPE3_SHIFT                                  6
#define W218X_GAMMA_SLOPE_SLOPE4                                        MAKE_64BIT_MASK(9, 3)
#define W218X_GAMMA_SLOPE_SLOPE4_SHIFT                                  9
#define W218X_GAMMA_SLOPE_SLOPE5                                        MAKE_64BIT_MASK(12, 3)
#define W218X_GAMMA_SLOPE_SLOPE5_SHIFT                                  12
#define W218X_GAMMA_SLOPE_SLOPE6                                        MAKE_64BIT_MASK(15, 3)
#define W218X_GAMMA_SLOPE_SLOPE6_SHIFT                                  15
#define W218X_GAMMA_SLOPE_SLOPE7                                        MAKE_64BIT_MASK(18, 3)
#define W218X_GAMMA_SLOPE_SLOPE7_SHIFT                                  18
#define W218X_GAMMA_SLOPE_SLOPE8                                        MAKE_64BIT_MASK(21, 3)
#define W218X_GAMMA_SLOPE_SLOPE8_SHIFT                                  21

/* Green curve points 1-4, Marvin layout; OEM greenGammaValue1 */
#define W218X_GAMMA_VALUE1_GREEN                                        0x05A8
#define W218X_GAMMA_VALUE1_GREEN_GAMMA1                                 MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE1_GREEN_GAMMA1_SHIFT                           0
#define W218X_GAMMA_VALUE1_GREEN_GAMMA2                                 MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE1_GREEN_GAMMA2_SHIFT                           8
#define W218X_GAMMA_VALUE1_GREEN_GAMMA3                                 MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE1_GREEN_GAMMA3_SHIFT                           16
#define W218X_GAMMA_VALUE1_GREEN_GAMMA4                                 MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE1_GREEN_GAMMA4_SHIFT                           24

/* Green curve points 5-8, Marvin layout; OEM greenGammaValue2 */
#define W218X_GAMMA_VALUE2_GREEN                                        0x05AC
#define W218X_GAMMA_VALUE2_GREEN_GAMMA5                                 MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE2_GREEN_GAMMA5_SHIFT                           0
#define W218X_GAMMA_VALUE2_GREEN_GAMMA6                                 MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE2_GREEN_GAMMA6_SHIFT                           8
#define W218X_GAMMA_VALUE2_GREEN_GAMMA7                                 MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE2_GREEN_GAMMA7_SHIFT                           16
#define W218X_GAMMA_VALUE2_GREEN_GAMMA8                                 MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE2_GREEN_GAMMA8_SHIFT                           24

/* Green curve segment slopes, Marvin layout; OEM greenGammaSlope */
#define W218X_GAMMA_SLOPE_GREEN                                         0x05B0
#define W218X_GAMMA_SLOPE_GREEN_SLOPE1                                  MAKE_64BIT_MASK(0, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE1_SHIFT                            0
#define W218X_GAMMA_SLOPE_GREEN_SLOPE2                                  MAKE_64BIT_MASK(3, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE2_SHIFT                            3
#define W218X_GAMMA_SLOPE_GREEN_SLOPE3                                  MAKE_64BIT_MASK(6, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE3_SHIFT                            6
#define W218X_GAMMA_SLOPE_GREEN_SLOPE4                                  MAKE_64BIT_MASK(9, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE4_SHIFT                            9
#define W218X_GAMMA_SLOPE_GREEN_SLOPE5                                  MAKE_64BIT_MASK(12, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE5_SHIFT                            12
#define W218X_GAMMA_SLOPE_GREEN_SLOPE6                                  MAKE_64BIT_MASK(15, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE6_SHIFT                            15
#define W218X_GAMMA_SLOPE_GREEN_SLOPE7                                  MAKE_64BIT_MASK(18, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE7_SHIFT                            18
#define W218X_GAMMA_SLOPE_GREEN_SLOPE8                                  MAKE_64BIT_MASK(21, 3)
#define W218X_GAMMA_SLOPE_GREEN_SLOPE8_SHIFT                            21

/* Blue curve points 1-4, Marvin layout; OEM blueGammaValue1 */
#define W218X_GAMMA_VALUE1_BLUE                                         0x05B4
#define W218X_GAMMA_VALUE1_BLUE_GAMMA1                                  MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE1_BLUE_GAMMA1_SHIFT                            0
#define W218X_GAMMA_VALUE1_BLUE_GAMMA2                                  MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE1_BLUE_GAMMA2_SHIFT                            8
#define W218X_GAMMA_VALUE1_BLUE_GAMMA3                                  MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE1_BLUE_GAMMA3_SHIFT                            16
#define W218X_GAMMA_VALUE1_BLUE_GAMMA4                                  MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE1_BLUE_GAMMA4_SHIFT                            24

/* Blue curve points 5-8, Marvin layout; OEM blueGammaValue2 */
#define W218X_GAMMA_VALUE2_BLUE                                         0x05B8
#define W218X_GAMMA_VALUE2_BLUE_GAMMA5                                  MAKE_64BIT_MASK(0, 8)
#define W218X_GAMMA_VALUE2_BLUE_GAMMA5_SHIFT                            0
#define W218X_GAMMA_VALUE2_BLUE_GAMMA6                                  MAKE_64BIT_MASK(8, 8)
#define W218X_GAMMA_VALUE2_BLUE_GAMMA6_SHIFT                            8
#define W218X_GAMMA_VALUE2_BLUE_GAMMA7                                  MAKE_64BIT_MASK(16, 8)
#define W218X_GAMMA_VALUE2_BLUE_GAMMA7_SHIFT                            16
#define W218X_GAMMA_VALUE2_BLUE_GAMMA8                                  MAKE_64BIT_MASK(24, 8)
#define W218X_GAMMA_VALUE2_BLUE_GAMMA8_SHIFT                            24

/* Blue curve segment slopes, Marvin layout; OEM blueGammaSlope */
#define W218X_GAMMA_SLOPE_BLUE                                          0x05BC
#define W218X_GAMMA_SLOPE_BLUE_SLOPE1                                   MAKE_64BIT_MASK(0, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE1_SHIFT                             0
#define W218X_GAMMA_SLOPE_BLUE_SLOPE2                                   MAKE_64BIT_MASK(3, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE2_SHIFT                             3
#define W218X_GAMMA_SLOPE_BLUE_SLOPE3                                   MAKE_64BIT_MASK(6, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE3_SHIFT                             6
#define W218X_GAMMA_SLOPE_BLUE_SLOPE4                                   MAKE_64BIT_MASK(9, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE4_SHIFT                             9
#define W218X_GAMMA_SLOPE_BLUE_SLOPE5                                   MAKE_64BIT_MASK(12, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE5_SHIFT                             12
#define W218X_GAMMA_SLOPE_BLUE_SLOPE6                                   MAKE_64BIT_MASK(15, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE6_SHIFT                             15
#define W218X_GAMMA_SLOPE_BLUE_SLOPE7                                   MAKE_64BIT_MASK(18, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE7_SHIFT                             18
#define W218X_GAMMA_SLOPE_BLUE_SLOPE8                                   MAKE_64BIT_MASK(21, 3)
#define W218X_GAMMA_SLOPE_BLUE_SLOPE8_SHIFT                             21

/* Display clock control (shadow in the driver context) */
#define W218X_DISP_CLK_CNTL                                             0x05C0
#define W218X_DISP_CLK_CNTL_CLK_EN                                      MAKE_64BIT_MASK(0, 2)    // Display clocks on, set and cleared together (ati_set_display_clock_gate)
#define W218X_DISP_CLK_CNTL_CLK_EN_SHIFT                                0
#define W218X_DISP_CLK_CNTL_UNK2                                        BIT(2)                   // Set with the display engine; also toggled by the OEM hook 0xC006. While it is gated, GEN_STATUS and the CRTC events stand still but the scan goes on (ati-display)
#define W218X_DISP_CLK_CNTL_UNK2_SHIFT                                  2
#define W218X_DISP_CLK_CNTL_UNK3                                        BIT(3)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_CLK_CNTL_UNK3_SHIFT                                  3
#define W218X_DISP_CLK_CNTL_PCLK_RUNNING                                BIT(4)                   // State of CLK_EN bit 0, which stops the scan; every state bit reads 1 unless SCLK_FORCE_MUX is GATED (ati-display)
#define W218X_DISP_CLK_CNTL_PCLK_RUNNING_SHIFT                          4
#define W218X_DISP_CLK_CNTL_UNK5                                        BIT(5)                   // State of CLK_EN bit 1
#define W218X_DISP_CLK_CNTL_UNK5_SHIFT                                  5
#define W218X_DISP_CLK_CNTL_SCLK_RUNNING                                BIT(6)                   // State of UNK16 bit 0; S75 V30.x polls it after clearing UNK2
#define W218X_DISP_CLK_CNTL_SCLK_RUNNING_SHIFT                          6
#define W218X_DISP_CLK_CNTL_UNK7                                        BIT(7)                   // State of UNK16 bit 1
#define W218X_DISP_CLK_CNTL_UNK7_SHIFT                                  7
#define W218X_DISP_CLK_CNTL_UNK8                                        MAKE_64BIT_MASK(8, 2)    // Writable, reset 0x0; no effect on the frame bytes
#define W218X_DISP_CLK_CNTL_UNK8_SHIFT                                  8
#define W218X_DISP_CLK_CNTL_LOW_POWER_ON                                BIT(10)                  // Marvin GRAPHIC_CTRL bit 5 from the OEM display mode; no effect on the frame bytes
#define W218X_DISP_CLK_CNTL_LOW_POWER_ON_SHIFT                          10
#define W218X_DISP_CLK_CNTL_UNK11                                       BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_CLK_CNTL_UNK11_SHIFT                                 11
#define W218X_DISP_CLK_CNTL_REQ_FREQ                                    MAKE_64BIT_MASK(12, 4)   // Marvin GRAPHIC_CTRL bits 9:6 from the OEM display mode; no effect on the frame bytes
#define W218X_DISP_CLK_CNTL_REQ_FREQ_SHIFT                              12
#define W218X_DISP_CLK_CNTL_UNK16                                       MAKE_64BIT_MASK(16, 3)   // Clock enables with the state in SCLK_RUNNING, UNK7 and UNK20
#define W218X_DISP_CLK_CNTL_UNK16_SHIFT                                 16
#define W218X_DISP_CLK_CNTL_UNK19                                       BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_CLK_CNTL_UNK19_SHIFT                                 19
#define W218X_DISP_CLK_CNTL_UNK20                                       BIT(20)                  // State of UNK16 bit 2; also 1 while CLI_CNTL.EN_CLI is set
#define W218X_DISP_CLK_CNTL_UNK20_SHIFT                                 20
#define W218X_DISP_CLK_CNTL_UNK21                                       BIT(21)                  // State of UNK2
#define W218X_DISP_CLK_CNTL_UNK21_SHIFT                                 21
#define W218X_DISP_CLK_CNTL_UNK22                                       MAKE_64BIT_MASK(22, 10)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DISP_CLK_CNTL_UNK22_SHIFT                                 22

/* Written once with 0x000C0000 by ati_configure_display_interfaces; Marvin has PWM_CNTL here, the W218x PWM is at 0x770 */
#define W218X_MMREG_5C4                                                 0x05C4
#define W218X_MMREG_5C4_UNK0                                            MAKE_64BIT_MASK(0, 32)   // Reset 0x07E3FFFF
#define W218X_MMREG_5C4_UNK0_SHIFT                                      0

/* Not referenced by host firmware; reset 0x07E3FFFF, the same as MMREG_5C4 */
#define W218X_MMREG_5C8                                                 0x05C8
#define W218X_MMREG_5C8_UNK0                                            MAKE_64BIT_MASK(0, 18)   // Read only, reads 0x3FFFF
#define W218X_MMREG_5C8_UNK0_SHIFT                                      0
#define W218X_MMREG_5C8_UNK18                                           MAKE_64BIT_MASK(18, 3)   // Writable, reset 0; no effect on the control pads (ati-crtc-waveform)
#define W218X_MMREG_5C8_UNK18_SHIFT                                     18
#define W218X_MMREG_5C8_UNK21                                           MAKE_64BIT_MASK(21, 6)   // Read only, reads 0x3F
#define W218X_MMREG_5C8_UNK21_SHIFT                                     21
#define W218X_MMREG_5C8_UNK27                                           MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_5C8_UNK27_SHIFT                                     27

/* Display debug control */
#define W218X_DISP_DEBUG                                                0x0604
#define W218X_DISP_DEBUG_LAYERS_LATE                                    BIT(0)                   // First line black, then graphics 124 pixels ahead; overlay one line later and 128 pixels ahead, sometimes 256; with GRAPHIC_SKIP the first line stays and the graphics are 4194 pixels ahead (ati-display-debug)
#define W218X_DISP_DEBUG_LAYERS_LATE_SHIFT                              0
#define W218X_DISP_DEBUG_GRAPHIC_SKIP                                   BIT(1)                   // Graphics 102 pixels ahead (ati-display-debug)
#define W218X_DISP_DEBUG_GRAPHIC_SKIP_SHIFT                             1
#define W218X_DISP_DEBUG_OVERLAY_ALL_LINES                              BIT(2)                   // Overlay on every line, the vertical window is ignored; past its source it repeats the last 128 pixels (ati-display-debug)
#define W218X_DISP_DEBUG_OVERLAY_ALL_LINES_SHIFT                        2
#define W218X_DISP_DEBUG_EN_VID_START_FIRST_LINE                        BIT(3)                   // Marvin map; no effect on graphics and overlay (ati-display-debug)
#define W218X_DISP_DEBUG_EN_VID_START_FIRST_LINE_SHIFT                  3
#define W218X_DISP_DEBUG_GRAPHIC_SKIP_WORD                              BIT(4)                   // Graphics 2 pixels ahead; no effect with GRAPHIC_SKIP (ati-display-debug)
#define W218X_DISP_DEBUG_GRAPHIC_SKIP_WORD_SHIFT                        4
#define W218X_DISP_DEBUG_OVERLAY_EARLY_LINE                             BIT(5)                   // Overlay starts one line above its window and ends with it; no effect with OVERLAY_ALL_LINES (ati-display-debug)
#define W218X_DISP_DEBUG_OVERLAY_EARLY_LINE_SHIFT                       5
#define W218X_DISP_DEBUG_UNK6                                           MAKE_64BIT_MASK(6, 2)    // No effect on graphics and overlay (ati-display-debug)
#define W218X_DISP_DEBUG_UNK6_SHIFT                                     6
#define W218X_DISP_DEBUG_EN_OVERLAY_COL_DEPTHS_565                      BIT(8)                   // Marvin map; no effect on graphics and overlay (ati-display-debug)
#define W218X_DISP_DEBUG_EN_OVERLAY_COL_DEPTHS_565_SHIFT                8
#define W218X_DISP_DEBUG_EN_MODE_332                                    BIT(9)                   // Marvin map; no effect on graphics and overlay (ati-display-debug)
#define W218X_DISP_DEBUG_EN_MODE_332_SHIFT                              9
#define W218X_DISP_DEBUG_DISP_RESV0                                     MAKE_64BIT_MASK(10, 5)   // Marvin map; no effect on graphics and overlay (ati-display-debug)
#define W218X_DISP_DEBUG_DISP_RESV0_SHIFT                               10
#define W218X_DISP_DEBUG_R_SEL                                          BIT(15)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_DISP_DEBUG_R_SEL_SHIFT                                    15
#define W218X_DISP_DEBUG_G_SEL                                          BIT(16)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_DISP_DEBUG_G_SEL_SHIFT                                    16
#define W218X_DISP_DEBUG_B_SEL                                          BIT(17)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_DISP_DEBUG_B_SEL_SHIFT                                    17
#define W218X_DISP_DEBUG_SWAP_R_B                                       BIT(18)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_DISP_DEBUG_SWAP_R_B_SHIFT                                 18
#define W218X_DISP_DEBUG_DISP_RESV                                      MAKE_64BIT_MASK(19, 13)  // Marvin map; reads 0 after writes on the W2182
#define W218X_DISP_DEBUG_DISP_RESV_SHIFT                                19

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x0000FFFF */
#define W218X_MMREG_608                                                 0x0608

/* Overlay 1 control (AHI ASIC_REG_OV1_VIDEO_CNTL) */
#define W218X_OV1_VIDEO_CNTL                                            0x0610
#define W218X_OV1_VIDEO_CNTL_ENABLE                                     MAKE_64BIT_MASK(0, 2)    // Overlay on, both bits
#define W218X_OV1_VIDEO_CNTL_ENABLE_SHIFT                               0
#define W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN                             BIT(2)                   // Compare the graphics with OV1_GRAPHIC_KEY
#define W218X_OV1_VIDEO_CNTL_GRAPHIC_KEY_EN_SHIFT                       2
#define W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN                               BIT(3)                   // Compare the graphics with OV1_VIDEO_KEY
#define W218X_OV1_VIDEO_CNTL_VIDEO_KEY_EN_SHIFT                         3
#define W218X_OV1_VIDEO_CNTL_FORMAT                                     MAKE_64BIT_MASK(4, 6)    // Pixel format; packed names follow the memory bytes (ati-overlay). The other codes read no memory and show the 256-byte queue of the previous layer (ati-overlay-queue)
#define W218X_OV1_VIDEO_CNTL_FORMAT_SHIFT                               4
#define W218X_OV1_VIDEO_CNTL_FORMAT_4BPP                                0x10
#define W218X_OV1_VIDEO_CNTL_FORMAT_8BPP                                0x20
#define W218X_OV1_VIDEO_CNTL_FORMAT_RGB332                              0x30
#define W218X_OV1_VIDEO_CNTL_FORMAT_ARGB4444                            0x40
#define W218X_OV1_VIDEO_CNTL_FORMAT_ARGB1555                            0x50
#define W218X_OV1_VIDEO_CNTL_FORMAT_RGB565                              0x60
#define W218X_OV1_VIDEO_CNTL_FORMAT_YUV422                              0x200
#define W218X_OV1_VIDEO_CNTL_FORMAT_YUV420                              0x210
#define W218X_OV1_VIDEO_CNTL_FORMAT_VYUY                                0x280
#define W218X_OV1_VIDEO_CNTL_FORMAT_UYVY                                0x2A0
#define W218X_OV1_VIDEO_CNTL_FORMAT_YVYU                                0x2C0
#define W218X_OV1_VIDEO_CNTL_FORMAT_YUYV                                0x2E0
#define W218X_OV1_VIDEO_CNTL_FORMAT_NV16                                0x300
#define W218X_OV1_VIDEO_CNTL_FORMAT_NV12                                0x310
#define W218X_OV1_VIDEO_CNTL_FORMAT_NV61                                0x320
#define W218X_OV1_VIDEO_CNTL_FORMAT_NV21                                0x330
#define W218X_OV1_VIDEO_CNTL_UNK10                                      MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_VIDEO_CNTL_UNK10_SHIFT                                10
#define W218X_OV1_VIDEO_CNTL_LINE_WORDS                                 MAKE_64BIT_MASK(12, 10)  // Line length in 32-bit words. With SCALE_EN every output line adds this many words of its memory line to one stream, and the scaler takes a fixed number of pixels for a line: the last position + 2, rounded up to 8 for YUV and to 4 for the other formats; a word gives 4 pixels of the formats up to 8 bits, the 4-bit one takes them from its low half (ati-overlay-scale)
#define W218X_OV1_VIDEO_CNTL_LINE_WORDS_SHIFT                           12
#define W218X_OV1_VIDEO_CNTL_UNK22                                      MAKE_64BIT_MASK(22, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_VIDEO_CNTL_UNK22_SHIFT                                22
#define W218X_OV1_VIDEO_CNTL_UNK24                                      MAKE_64BIT_MASK(24, 2)   // Writable, reset 0x0; no effect on the picture. Changed between the display start and the frame, it breaks the pixels after the first 64 >> UNK24, so it looks like a read size
#define W218X_OV1_VIDEO_CNTL_UNK24_SHIFT                                24
#define W218X_OV1_VIDEO_CNTL_UNK26                                      MAKE_64BIT_MASK(26, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_VIDEO_CNTL_UNK26_SHIFT                                26
#define W218X_OV1_VIDEO_CNTL_CHROMA_FILTER                              BIT(29)                  // YUV formats: mix the chroma of a pixel with the nearest neighbour pair, weights 3/4 and 1/4; the last of every 8 pixels stays as it is (ati-overlay)
#define W218X_OV1_VIDEO_CNTL_CHROMA_FILTER_SHIFT                        29
#define W218X_OV1_VIDEO_CNTL_SWAP_RED_BLUE                              BIT(30)                  // Exchange the red and the blue channel (ati-overlay)
#define W218X_OV1_VIDEO_CNTL_SWAP_RED_BLUE_SHIFT                        30
#define W218X_OV1_VIDEO_CNTL_SWAP_BYTES                                 BIT(31)                  // Exchange the bytes of a 16-bit pixel (ati-overlay)
#define W218X_OV1_VIDEO_CNTL_SWAP_BYTES_SHIFT                           31

/* Overlay 1 horizontal window (ati_overlay_set_window_scale) */
#define W218X_OV1_H_WINDOW                                              0x0614
#define W218X_OV1_H_WINDOW_START                                        MAKE_64BIT_MASK(0, 11)   // First pixel, counted from the graphic start
#define W218X_OV1_H_WINDOW_START_SHIFT                                  0
#define W218X_OV1_H_WINDOW_UNK11                                        MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_H_WINDOW_UNK11_SHIFT                                  11
#define W218X_OV1_H_WINDOW_END                                          MAKE_64BIT_MASK(16, 11)  // Pixel after the last one
#define W218X_OV1_H_WINDOW_END_SHIFT                                    16
#define W218X_OV1_H_WINDOW_UNK27                                        MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_H_WINDOW_UNK27_SHIFT                                  27

/* Overlay 1 vertical window (ati_overlay_set_window_scale) */
#define W218X_OV1_V_WINDOW                                              0x0618
#define W218X_OV1_V_WINDOW_START                                        MAKE_64BIT_MASK(0, 10)   // First line, counted from the graphic start
#define W218X_OV1_V_WINDOW_START_SHIFT                                  0
#define W218X_OV1_V_WINDOW_UNK10                                        MAKE_64BIT_MASK(10, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_V_WINDOW_UNK10_SHIFT                                  10
#define W218X_OV1_V_WINDOW_END                                          MAKE_64BIT_MASK(16, 10)  // Line after the last one
#define W218X_OV1_V_WINDOW_END_SHIFT                                    16
#define W218X_OV1_V_WINDOW_UNK26                                        MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_V_WINDOW_UNK26_SHIFT                                  26

/* Overlay 1 Y or packed plane pitch */
#define W218X_OV1_Y_PITCH                                               0x061C
#define W218X_OV1_Y_PITCH_UNK0                                          MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_Y_PITCH_UNK0_SHIFT                                    0
#define W218X_OV1_Y_PITCH_PITCH                                         MAKE_64BIT_MASK(2, 10)   // Pitch, bits 11:2
#define W218X_OV1_Y_PITCH_PITCH_SHIFT                                   2
#define W218X_OV1_Y_PITCH_UNK12                                         MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_Y_PITCH_UNK12_SHIFT                                   12

/* Overlay 1 U plane pitch */
#define W218X_OV1_U_PITCH                                               0x0620
#define W218X_OV1_U_PITCH_UNK0                                          MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_U_PITCH_UNK0_SHIFT                                    0
#define W218X_OV1_U_PITCH_PITCH                                         MAKE_64BIT_MASK(2, 10)   // Pitch, bits 11:2
#define W218X_OV1_U_PITCH_PITCH_SHIFT                                   2
#define W218X_OV1_U_PITCH_UNK12                                         MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_U_PITCH_UNK12_SHIFT                                   12

/* Overlay 1 V plane pitch */
#define W218X_OV1_V_PITCH                                               0x0624
#define W218X_OV1_V_PITCH_UNK0                                          MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_V_PITCH_UNK0_SHIFT                                    0
#define W218X_OV1_V_PITCH_PITCH                                         MAKE_64BIT_MASK(2, 10)   // Pitch, bits 11:2
#define W218X_OV1_V_PITCH_PITCH_SHIFT                                   2
#define W218X_OV1_V_PITCH_UNK12                                         MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_V_PITCH_UNK12_SHIFT                                   12

/* Overlay 1 buffer 0 Y plane address; a write inside a frame takes effect with the next frame (ati-latch) */
#define W218X_OV1_BUF0_Y_PNTR                                           0x0628
#define W218X_OV1_BUF0_Y_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_Y_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF0_Y_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF0_Y_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF0_Y_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_Y_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 0 U plane address */
#define W218X_OV1_BUF0_U_PNTR                                           0x062C
#define W218X_OV1_BUF0_U_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_U_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF0_U_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF0_U_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF0_U_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_U_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 0 V plane address */
#define W218X_OV1_BUF0_V_PNTR                                           0x0630
#define W218X_OV1_BUF0_V_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_V_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF0_V_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF0_V_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF0_V_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF0_V_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 1 Y plane address */
#define W218X_OV1_BUF1_Y_PNTR                                           0x0634
#define W218X_OV1_BUF1_Y_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_Y_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF1_Y_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF1_Y_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF1_Y_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_Y_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 1 U plane address */
#define W218X_OV1_BUF1_U_PNTR                                           0x0638
#define W218X_OV1_BUF1_U_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_U_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF1_U_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF1_U_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF1_U_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_U_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 1 V plane address */
#define W218X_OV1_BUF1_V_PNTR                                           0x063C
#define W218X_OV1_BUF1_V_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_V_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF1_V_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF1_V_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF1_V_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF1_V_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 2 Y plane address */
#define W218X_OV1_BUF2_Y_PNTR                                           0x0640
#define W218X_OV1_BUF2_Y_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_Y_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF2_Y_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF2_Y_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF2_Y_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_Y_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 2 U plane address */
#define W218X_OV1_BUF2_U_PNTR                                           0x0644
#define W218X_OV1_BUF2_U_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_U_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF2_U_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF2_U_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF2_U_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_U_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer 2 V plane address */
#define W218X_OV1_BUF2_V_PNTR                                           0x0648
#define W218X_OV1_BUF2_V_PNTR_UNK0                                      MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_V_PNTR_UNK0_SHIFT                                0
#define W218X_OV1_BUF2_V_PNTR_PNTR                                      MAKE_64BIT_MASK(2, 22)   // Chip address, bits 23:2
#define W218X_OV1_BUF2_V_PNTR_PNTR_SHIFT                                2
#define W218X_OV1_BUF2_V_PNTR_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF2_V_PNTR_UNK24_SHIFT                               24

/* Overlay 1 buffer without OV1_BUF_SOURCE.HARDWARE_SELECT; a write inside a frame takes effect with the next frame (ati-latch) */
#define W218X_OV1_BUF_SELECT                                            0x064C
#define W218X_OV1_BUF_SELECT_BUF                                        MAKE_64BIT_MASK(0, 2)    // Buffer number
#define W218X_OV1_BUF_SELECT_BUF_SHIFT                                  0
#define W218X_OV1_BUF_SELECT_UNK2                                       MAKE_64BIT_MASK(2, 30)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF_SELECT_UNK2_SHIFT                                 2

/* Overlay 1 register double buffering */
#define W218X_OV1_DB_BUF_CNTL                                           0x0650
#define W218X_OV1_DB_BUF_CNTL_EN_DB_BUF                                 BIT(0)                   // Latch the overlay registers at the next frame; without it a request stays pending until a write sets the bit, with any groups (ati-display, ati-latch)
#define W218X_OV1_DB_BUF_CNTL_EN_DB_BUF_SHIFT                           0
#define W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE                        BIT(1)                   // Latched overlay registers wait for the next frame
#define W218X_OV1_DB_BUF_CNTL_UPDATE_DB_BUF_DONE_SHIFT                  1
#define W218X_OV1_DB_BUF_CNTL_UNK2                                      MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_DB_BUF_CNTL_UNK2_SHIFT                                2
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL                               MAKE_64BIT_MASK(4, 10)   // Register groups that wait for a request; a group whose bit is 0 applies at once, also inside a frame, except for the buffer addresses (ati-latch)
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SHIFT                         4
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_CNTL                          0x10
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_WINDOW                        0x20
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_PITCH                         0x40
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_PNTR                          0x80
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SOURCE                        0x100
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_ROTATE                        0x200
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_SCALE                         0x400
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_KEY                           0x800
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_UPDATE                        0x1FF0
#define W218X_OV1_DB_BUF_CNTL_DB_BUF_CNTL_BLEND                         0x2000
#define W218X_OV1_DB_BUF_CNTL_UNK14                                     MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_DB_BUF_CNTL_UNK14_SHIFT                               14

/* Overlay 1 buffer selection (ati_overlay_configure) */
#define W218X_OV1_BUF_SOURCE                                            0x0654
#define W218X_OV1_BUF_SOURCE_HARDWARE_SELECT                            BIT(0)                   // Show the buffer that the RTDMA channel of SOURCE filled last instead of OV1_BUF_SELECT; the overlay takes a new number only when the parity of the channel image count differs from the one it took last; the buffer 3 shows as 0; an image dropped by SKIP_BUSY counts but keeps the number (ati-overlay-buffers)
#define W218X_OV1_BUF_SOURCE_HARDWARE_SELECT_SHIFT                      0
#define W218X_OV1_BUF_SOURCE_UNK1                                       BIT(1)                   // Writable, reset 0; no effect on the picture
#define W218X_OV1_BUF_SOURCE_UNK1_SHIFT                                 1
#define W218X_OV1_BUF_SOURCE_UNK2                                       MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF_SOURCE_UNK2_SHIFT                                 2
#define W218X_OV1_BUF_SOURCE_SOURCE                                     MAKE_64BIT_MASK(4, 4)    // Channel that fills the buffers; the names follow the firmware, which selects 0 or 1
#define W218X_OV1_BUF_SOURCE_SOURCE_SHIFT                               4
#define W218X_OV1_BUF_SOURCE_SOURCE_VIP                                 0x0
#define W218X_OV1_BUF_SOURCE_SOURCE_VP_WR                               0x10
#define W218X_OV1_BUF_SOURCE_UNK8                                       MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BUF_SOURCE_UNK8_SHIFT                                 8

/* Overlay 1 rotation and mirroring (ati_overlay_configure) */
#define W218X_OV1_ROTATE                                                0x0658
#define W218X_OV1_ROTATE_ROTATION                                       MAKE_64BIT_MASK(0, 2)    // Firmware rotation 1, 2, 3 written as 1, 3, 2
#define W218X_OV1_ROTATE_ROTATION_SHIFT                                 0
#define W218X_OV1_ROTATE_FLIP                                           MAKE_64BIT_MASK(2, 2)    // Firmware flip 1, 2, 3 written as 2, 1, 3
#define W218X_OV1_ROTATE_FLIP_SHIFT                                     2
#define W218X_OV1_ROTATE_UNK4                                           BIT(4)                   // Set for the rotations 1 and 2 of a wide window; no effect on the picture
#define W218X_OV1_ROTATE_UNK4_SHIFT                                     4
#define W218X_OV1_ROTATE_UNK5                                           MAKE_64BIT_MASK(5, 27)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_ROTATE_UNK5_SHIFT                                     5

/* Overlay 1 scaler control */
#define W218X_OV1_SCALE_CNTL                                            0x065C
#define W218X_OV1_SCALE_CNTL_SCALE_EN                                   BIT(0)                   // Step through the source by OV1_H_STEP and OV1_V_STEP
#define W218X_OV1_SCALE_CNTL_SCALE_EN_SHIFT                             0
#define W218X_OV1_SCALE_CNTL_UNK1                                       MAKE_64BIT_MASK(1, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SCALE_CNTL_UNK1_SHIFT                                 1
#define W218X_OV1_SCALE_CNTL_FILTER_HORZ                                BIT(4)                   // AHIFLAG_FILTER_HORZ; set, a line takes the pixel at the integer part of the position instead of interpolating (ati-overlay-scale)
#define W218X_OV1_SCALE_CNTL_FILTER_HORZ_SHIFT                          4
#define W218X_OV1_SCALE_CNTL_UNK5                                       BIT(5)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SCALE_CNTL_UNK5_SHIFT                                 5
#define W218X_OV1_SCALE_CNTL_FILTER_VERT                                BIT(6)                   // AHIFLAG_FILTER_VERT; set, enlarging does not interpolate lines (ati-overlay-scale); the firmware also sets it for a wide window
#define W218X_OV1_SCALE_CNTL_FILTER_VERT_SHIFT                          6
#define W218X_OV1_SCALE_CNTL_UNK7                                       BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SCALE_CNTL_UNK7_SHIFT                                 7
#define W218X_OV1_SCALE_CNTL_ROTATE_PERF_MODE                           BIT(8)                   // AHIFLAG_ROTATE_PERF_MODE: with a rotation by 90 or 270 degrees and a reduction only the shown pixels are read, LINE_WORDS counts them instead of the source pixels (ati-overlay-scale)
#define W218X_OV1_SCALE_CNTL_ROTATE_PERF_MODE_SHIFT                     8
#define W218X_OV1_SCALE_CNTL_UNK9                                       MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SCALE_CNTL_UNK9_SHIFT                                 9

/* Overlay 1 horizontal source step per output pixel */
#define W218X_OV1_H_STEP                                                0x0660
#define W218X_OV1_H_STEP_STEP                                           MAKE_64BIT_MASK(0, 15)   // Step in 1/4096 of a source pixel
#define W218X_OV1_H_STEP_STEP_SHIFT                                     0
#define W218X_OV1_H_STEP_UNK15                                          MAKE_64BIT_MASK(15, 17)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_H_STEP_UNK15_SHIFT                                    15

/* Overlay 1 vertical source step per output pixel */
#define W218X_OV1_V_STEP                                                0x0664
#define W218X_OV1_V_STEP_STEP                                           MAKE_64BIT_MASK(0, 15)   // Step in 1/4096 of a source pixel
#define W218X_OV1_V_STEP_STEP_SHIFT                                     0
#define W218X_OV1_V_STEP_UNK15                                          MAKE_64BIT_MASK(15, 17)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_V_STEP_UNK15_SHIFT                                    15

/* Overlay 1 source width in pixels */
#define W218X_OV1_SRC_WIDTH                                             0x0668
#define W218X_OV1_SRC_WIDTH_SIZE                                        MAKE_64BIT_MASK(0, 12)   // Counts only with SCALE_EN and a rotation by 90 or 270 degrees: the panel lines after the last source column repeat it. The scaler looks for the exact column, an odd size does not stop a step of 2 (ati-overlay-scale)
#define W218X_OV1_SRC_WIDTH_SIZE_SHIFT                                  0
#define W218X_OV1_SRC_WIDTH_UNK12                                       MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SRC_WIDTH_UNK12_SHIFT                                 12

/* Overlay 1 source height in lines */
#define W218X_OV1_SRC_HEIGHT                                            0x066C
#define W218X_OV1_SRC_HEIGHT_SIZE                                       MAKE_64BIT_MASK(0, 12)   // Size
#define W218X_OV1_SRC_HEIGHT_SIZE_SHIFT                                 0
#define W218X_OV1_SRC_HEIGHT_UNK12                                      MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_SRC_HEIGHT_UNK12_SHIFT                                12

/* Overlay 1 blending with the graphics on 8 bits per channel; the formats with fewer bits have the two low bits set (ati-overlay-key) */
#define W218X_OV1_BLEND_CNTL                                            0x0670
#define W218X_OV1_BLEND_CNTL_BLEND_EN                                   BIT(0)                   // Blend the overlay with the graphics
#define W218X_OV1_BLEND_CNTL_BLEND_EN_SHIFT                             0
#define W218X_OV1_BLEND_CNTL_OPAQUE                                     BIT(1)                   // The overlay covers the graphics in the ALPHA mode
#define W218X_OV1_BLEND_CNTL_OPAQUE_SHIFT                               1
#define W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER                            BIT(2)                   // ALPHA mode: 1/4 of the graphics instead of 1/2
#define W218X_OV1_BLEND_CNTL_GRAPHIC_QUARTER_SHIFT                      2
#define W218X_OV1_BLEND_CNTL_OV1_QUARTER                                BIT(3)                   // ALPHA mode: 1/4 of the overlay instead of 1/2
#define W218X_OV1_BLEND_CNTL_OV1_QUARTER_SHIFT                          3
#define W218X_OV1_BLEND_CNTL_UNK4                                       MAKE_64BIT_MASK(4, 4)    // Writable, reset 0x0; no effect in the ALPHA mode
#define W218X_OV1_BLEND_CNTL_UNK4_SHIFT                                 4
#define W218X_OV1_BLEND_CNTL_MODE                                       MAKE_64BIT_MASK(8, 2)    // Blending function
#define W218X_OV1_BLEND_CNTL_MODE_SHIFT                                 8
#define W218X_OV1_BLEND_CNTL_MODE_ALPHA                                 0x0
#define W218X_OV1_BLEND_CNTL_MODE_AND                                   0x100
#define W218X_OV1_BLEND_CNTL_MODE_OR                                    0x200
#define W218X_OV1_BLEND_CNTL_MODE_INVERT                                0x300
#define W218X_OV1_BLEND_CNTL_UNK10                                      MAKE_64BIT_MASK(10, 22)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_OV1_BLEND_CNTL_UNK10_SHIFT                                10

/* Graphics colour key: with GRAPHIC_KEY_EN overlay 1 shows where the graphics pixel matches */
#define W218X_OV1_GRAPHIC_KEY                                           0x0674
#define W218X_OV1_GRAPHIC_KEY_VALUE                                     MAKE_64BIT_MASK(0, 16)   // Pixel value as it is in memory, for every graphic format; the 4 and 8-bit formats have zeros above it (ati-overlay-key)
#define W218X_OV1_GRAPHIC_KEY_VALUE_SHIFT                               0
#define W218X_OV1_GRAPHIC_KEY_MASK                                      MAKE_64BIT_MASK(16, 16)  // Compared pixel bits
#define W218X_OV1_GRAPHIC_KEY_MASK_SHIFT                                16

/* Second graphics colour key, enabled by VIDEO_KEY_EN: blend only where it matches */
#define W218X_OV1_VIDEO_KEY                                             0x0678
#define W218X_OV1_VIDEO_KEY_VALUE                                       MAKE_64BIT_MASK(0, 16)   // Pixel value as it is in memory, see OV1_GRAPHIC_KEY
#define W218X_OV1_VIDEO_KEY_VALUE_SHIFT                                 0
#define W218X_OV1_VIDEO_KEY_MASK                                        MAKE_64BIT_MASK(16, 16)  // Compared pixel bits
#define W218X_OV1_VIDEO_KEY_MASK_SHIFT                                  16

/* Not referenced by host firmware */
#define W218X_MMREG_67C                                                 0x067C
#define W218X_MMREG_67C_UNK0                                            BIT(0)                   // Writable, reset 0; no effect on the control pads (ati-crtc-waveform)
#define W218X_MMREG_67C_UNK0_SHIFT                                      0
#define W218X_MMREG_67C_UNK1                                            MAKE_64BIT_MASK(1, 31)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_67C_UNK1_SHIFT                                      1

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x000001FF */
#define W218X_MMREG_750                                                 0x0750

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x000001FF */
#define W218X_MMREG_754                                                 0x0754

/* CLI command and data bytes */
#define W218X_CLI_OFFSET                                                0x0758
#define W218X_CLI_OFFSET_CLI_OFFSET                                     MAKE_64BIT_MASK(0, 24)   // Chip address of the bytes
#define W218X_CLI_OFFSET_CLI_OFFSET_SHIFT                               0
#define W218X_CLI_OFFSET_UNK24                                          BIT(24)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_OFFSET_UNK24_SHIFT                                    24
#define W218X_CLI_OFFSET_TRIGGER_CLI                                    BIT(25)                  // Start the transfer; reads 0
#define W218X_CLI_OFFSET_TRIGGER_CLI_SHIFT                              25
#define W218X_CLI_OFFSET_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_OFFSET_UNK26_SHIFT                                    26

/* CLI command byte count */
#define W218X_CLI_COMMAND_LENGTH                                        0x075C
#define W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH                         MAKE_64BIT_MASK(0, 18)   // Command byte count; 18 bits on the W218x (property 0x40003)
#define W218X_CLI_COMMAND_LENGTH_COMMAND_LENGTH_SHIFT                   0
#define W218X_CLI_COMMAND_LENGTH_UNK18                                  MAKE_64BIT_MASK(18, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_COMMAND_LENGTH_UNK18_SHIFT                            18
#define W218X_CLI_COMMAND_LENGTH_UNK22                                  BIT(22)                  // Reads 0; a command count of 1 completes with it set; no effect on the byte time (ati-cli)
#define W218X_CLI_COMMAND_LENGTH_UNK22_SHIFT                            22
#define W218X_CLI_COMMAND_LENGTH_UNK23                                  MAKE_64BIT_MASK(23, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_COMMAND_LENGTH_UNK23_SHIFT                            23
#define W218X_CLI_COMMAND_LENGTH_UNK29                                  BIT(29)                  // Reads 0; a command count of 1 completes with it set (ati-cli)
#define W218X_CLI_COMMAND_LENGTH_UNK29_SHIFT                            29
#define W218X_CLI_COMMAND_LENGTH_UNK30                                  BIT(30)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_COMMAND_LENGTH_UNK30_SHIFT                            30
#define W218X_CLI_COMMAND_LENGTH_UNK31                                  BIT(31)                  // Reads 0; a command count of 1 completes with it set (ati-cli)
#define W218X_CLI_COMMAND_LENGTH_UNK31_SHIFT                            31

/* CLI data byte count */
#define W218X_CLI_DATA_LENGTH                                           0x0760
#define W218X_CLI_DATA_LENGTH_DATA_LENGTH                               MAKE_64BIT_MASK(0, 18)   // Data byte count; 18 bits on the W218x, higher bits are dropped (property 0x40002; ati-cli)
#define W218X_CLI_DATA_LENGTH_DATA_LENGTH_SHIFT                         0
#define W218X_CLI_DATA_LENGTH_UNK18                                     MAKE_64BIT_MASK(18, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_DATA_LENGTH_UNK18_SHIFT                               18
#define W218X_CLI_DATA_LENGTH_UNK22                                     BIT(22)                  // Reads 0; no effect on the byte time; an odd count still never completes (ati-cli)
#define W218X_CLI_DATA_LENGTH_UNK22_SHIFT                               22
#define W218X_CLI_DATA_LENGTH_UNK23                                     MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_DATA_LENGTH_UNK23_SHIFT                               23

/* CLI control */
#define W218X_CLI_CNTL                                                  0x0764
#define W218X_CLI_CNTL_EN_CLI                                           BIT(0)                   // Enable the CLI; the PWM of the W2182 runs without it
#define W218X_CLI_CNTL_EN_CLI_SHIFT                                     0
#define W218X_CLI_CNTL_CLI_DEBUG                                        BIT(1)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_CLI_CNTL_CLI_DEBUG_SHIFT                                  1
#define W218X_CLI_CNTL_RESET_CLI                                        BIT(2)                   // 0 holds the CLI in reset; transfers do not complete
#define W218X_CLI_CNTL_RESET_CLI_SHIFT                                  2
#define W218X_CLI_CNTL_CSB_CNTL                                         BIT(3)                   // Select the second chip select: GPIO5 instead of GPIO4 with the pin function 2; no effect on the LCD pads (ati-panel-signals)
#define W218X_CLI_CNTL_CSB_CNTL_SHIFT                                   3
#define W218X_CLI_CNTL_CCLK_POL                                         BIT(4)                   // No effect on the pads during a transfer
#define W218X_CLI_CNTL_CCLK_POL_SHIFT                                   4
#define W218X_CLI_CNTL_CCLK_CLK_OPT                                     MAKE_64BIT_MASK(5, 2)    // No effect on the pads during a transfer
#define W218X_CLI_CNTL_CCLK_CLK_OPT_SHIFT                               5
#define W218X_CLI_CNTL_RESET_PRIORITY                                   BIT(7)                   // No effect on the pads during a transfer
#define W218X_CLI_CNTL_RESET_PRIORITY_SHIFT                             7
#define W218X_CLI_CNTL_UNK8                                             BIT(8)                   // No effect on the pads during a transfer
#define W218X_CLI_CNTL_UNK8_SHIFT                                       8
#define W218X_CLI_CNTL_UNK9                                             MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_CNTL_UNK9_SHIFT                                       9

/* CLI clock pad control; property 0x40009 (ASIC_PROP_CLI_IO_CNTRL1) writes it raw; Marvin offset + 0x1AC */
#define W218X_CLI_IO_CNTL1                                              0x0768
#define W218X_CLI_IO_CNTL1_CCLK_OE                                      BIT(0)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_OE_SHIFT                                0
#define W218X_CLI_IO_CNTL1_CCLK_PD                                      BIT(1)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_PD_SHIFT                                1
#define W218X_CLI_IO_CNTL1_CCLK_SRP                                     BIT(2)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_SRP_SHIFT                               2
#define W218X_CLI_IO_CNTL1_CCLK_SRN                                     BIT(3)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_SRN_SHIFT                               3
#define W218X_CLI_IO_CNTL1_CCLK_SP                                      MAKE_64BIT_MASK(4, 4)    // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_SP_SHIFT                                4
#define W218X_CLI_IO_CNTL1_CCLK_SN                                      MAKE_64BIT_MASK(8, 4)    // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL1_CCLK_SN_SHIFT                                8
#define W218X_CLI_IO_CNTL1_UNK12                                        MAKE_64BIT_MASK(12, 20)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_IO_CNTL1_UNK12_SHIFT                                  12

/* CLI pad control; ati_cli_acquire and property 0x4000A set the five output enables (| 0x155) */
#define W218X_CLI_IO_CNTL2                                              0x076C
#define W218X_CLI_IO_CNTL2_CMD_OE                                       BIT(0)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CMD_OE_SHIFT                                 0
#define W218X_CLI_IO_CNTL2_CMD_PD                                       BIT(1)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CMD_PD_SHIFT                                 1
#define W218X_CLI_IO_CNTL2_DOUT_OE                                      BIT(2)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_DOUT_OE_SHIFT                                2
#define W218X_CLI_IO_CNTL2_DOUT_PD                                      BIT(3)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_DOUT_PD_SHIFT                                3
#define W218X_CLI_IO_CNTL2_CSB_OE                                       BIT(4)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CSB_OE_SHIFT                                 4
#define W218X_CLI_IO_CNTL2_CSB_PD                                       BIT(5)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CSB_PD_SHIFT                                 5
#define W218X_CLI_IO_CNTL2_CSB2_OE                                      BIT(6)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CSB2_OE_SHIFT                                6
#define W218X_CLI_IO_CNTL2_CSB2_PD                                      BIT(7)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_CSB2_PD_SHIFT                                7
#define W218X_CLI_IO_CNTL2_RST_OE                                       BIT(8)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_RST_OE_SHIFT                                 8
#define W218X_CLI_IO_CNTL2_RST_PD                                       BIT(9)                   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_RST_PD_SHIFT                                 9
#define W218X_CLI_IO_CNTL2_GEN_CLI_SRP                                  BIT(10)                  // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_GEN_CLI_SRP_SHIFT                            10
#define W218X_CLI_IO_CNTL2_GEN_CLI_SRN                                  BIT(11)                  // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_GEN_CLI_SRN_SHIFT                            11
#define W218X_CLI_IO_CNTL2_GEN_CLI_SP                                   MAKE_64BIT_MASK(12, 4)   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_GEN_CLI_SP_SHIFT                             12
#define W218X_CLI_IO_CNTL2_GEN_CLI_SN                                   MAKE_64BIT_MASK(16, 4)   // No effect on the pads during a transfer
#define W218X_CLI_IO_CNTL2_GEN_CLI_SN_SHIFT                             16
#define W218X_CLI_IO_CNTL2_UNK20                                        MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_IO_CNTL2_UNK20_SHIFT                                  20

/* PWM modulator 1 */
#define W218X_PWM_CNTL                                                  0x0770
#define W218X_PWM_CNTL_PWM_REF_DIV                                      MAKE_64BIT_MASK(0, 16)   // Period in reference clocks / 16
#define W218X_PWM_CNTL_PWM_REF_DIV_SHIFT                                0
#define W218X_PWM_CNTL_PWM_DUTY_CNTL                                    MAKE_64BIT_MASK(16, 8)   // High time in sixteenths of the period, bits 20:16; 16 to 31 keep the output high; bits 23:21 are ignored
#define W218X_PWM_CNTL_PWM_DUTY_CNTL_SHIFT                              16
#define W218X_PWM_CNTL_EN_PWM                                           BIT(24)                  // Enable the modulator; a disabled one holds the output high, with duty 0 low
#define W218X_PWM_CNTL_EN_PWM_SHIFT                                     24
#define W218X_PWM_CNTL_UNK25                                            MAKE_64BIT_MASK(25, 7)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PWM_CNTL_UNK25_SHIFT                                      25

/* Not referenced by host firmware; at Marvin CLI_CRC + 0x1AC, but its reset value 0x1FFFF does not fit that layout */
#define W218X_MMREG_774                                                 0x0774
#define W218X_MMREG_774_UNK0                                            MAKE_64BIT_MASK(0, 17)   // Read only, reads 0x1FFFF
#define W218X_MMREG_774_UNK0_SHIFT                                      0
#define W218X_MMREG_774_UNK17                                           BIT(17)                  // Writable, reset 0; no effect on the control pads (ati-crtc-waveform)
#define W218X_MMREG_774_UNK17_SHIFT                                     17
#define W218X_MMREG_774_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_774_UNK18_SHIFT                                     18

/* CLI port configuration; fields set by the firmware ASIC_PROP_CLI_* properties (AHI asiccommon.h) */
#define W218X_CLI_PORT_CNTL                                             0x0778
#define W218X_CLI_PORT_CNTL_LCD_TYPE                                    MAKE_64BIT_MASK(0, 2)    // ASIC_PROP_CLI_LCD_TYPE: panel type 1-4 as 0-3
#define W218X_CLI_PORT_CNTL_LCD_TYPE_SHIFT                              0
#define W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH                               MAKE_64BIT_MASK(2, 2)    // ASIC_PROP_CLI_LCD_BUS_WIDTH: argument 1 sets 2, argument 2 sets 3; also sets the CLI pad mux; selects the byte time
#define W218X_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT                         2
#define W218X_CLI_PORT_CNTL_RGB565_TO_RGB444                            BIT(4)                   // Cut an RGB565 word to 0RGB444; set only for the RGB format pair (5, 3) by property RGB_FORMAT (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_RGB565_TO_RGB444_SHIFT                      4
#define W218X_CLI_PORT_CNTL_UNK5                                        BIT(5)                   // Cleared by property RGB_FORMAT
#define W218X_CLI_PORT_CNTL_UNK5_SHIFT                                  5
#define W218X_CLI_PORT_CNTL_SWAP_WE_WITH_CSB                            BIT(6)                   // OEM tftCliSwapWeWithCsb: exchange the write strobe and the chip select (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_SWAP_WE_WITH_CSB_SHIFT                      6
#define W218X_CLI_PORT_CNTL_UNK7                                        BIT(7)                   // No effect on the pads during a transfer
#define W218X_CLI_PORT_CNTL_UNK7_SHIFT                                  7
#define W218X_CLI_PORT_CNTL_UNK8                                        BIT(8)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PORT_CNTL_UNK8_SHIFT                                  8
#define W218X_CLI_PORT_CNTL_REDBLUE_SWAP                                BIT(9)                   // ASIC_PROP_CLI_REDBLUE_SWAP: exchange red and blue of an RGB565 word (ati-cli-byte-order)
#define W218X_CLI_PORT_CNTL_REDBLUE_SWAP_SHIFT                          9
#define W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP                          BIT(10)                  // ASIC_PROP_CLI_COLOR_MSB_LSB_FLIP: reverse the bits of every channel
#define W218X_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP_SHIFT                    10
#define W218X_CLI_PORT_CNTL_RGB_FORMAT                                  MAKE_64BIT_MASK(11, 3)   // ASIC_PROP_CLI_RGB_FORMAT: format 0 as 7, 2 as 3, 3 as 0, 5 as 1
#define W218X_CLI_PORT_CNTL_RGB_FORMAT_SHIFT                            11
#define W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT                  BIT(14)                  // ASIC_PROP_CLI_COMMAND_IMAGE_PHASE_INVERT: 1 makes the command/data line high for commands (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT_SHIFT            14
#define W218X_CLI_PORT_CNTL_CHIP_SELECT_INVERT                          BIT(15)                  // OEM tftCliChipSelectInvert: 0 active low (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_CHIP_SELECT_INVERT_SHIFT                    15
#define W218X_CLI_PORT_CNTL_WRITE_ENABLE_INVERT                         BIT(16)                  // ASIC_PROP_CLI_WRITE_ENABLE_INVERT: active high write strobe (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_WRITE_ENABLE_INVERT_SHIFT                   16
#define W218X_CLI_PORT_CNTL_UNK17                                       BIT(17)                  // No effect on the pads during a transfer
#define W218X_CLI_PORT_CNTL_UNK17_SHIFT                                 17
#define W218X_CLI_PORT_CNTL_SOFTWARE_PACK_DATA                          BIT(18)                  // ASIC_PROP_CLI_SOFTWARE_PACK_DATA: the data starts at CLI_OFFSET, CLI_DATA_OFFSET is ignored
#define W218X_CLI_PORT_CNTL_SOFTWARE_PACK_DATA_SHIFT                    18
#define W218X_CLI_PORT_CNTL_UNK19                                       MAKE_64BIT_MASK(19, 5)   // Writable, reset 0x0; no effect on the waveform
#define W218X_CLI_PORT_CNTL_UNK19_SHIFT                                 19
#define W218X_CLI_PORT_CNTL_LATE_CHIP_SELECT                            BIT(24)                  // The chip select waits for the data and falls 3 + CS_SETUP clocks before the strobe; two more clocks before the first command (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_LATE_CHIP_SELECT_SHIFT                      24
#define W218X_CLI_PORT_CNTL_UNK25                                       BIT(25)                  // Cleared by property RGB_FORMAT; reset 1; no effect on the byte time (ati-cli)
#define W218X_CLI_PORT_CNTL_UNK25_SHIFT                                 25
#define W218X_CLI_PORT_CNTL_LCDD16_LOW                                  BIT(26)                  // Hold the LCDD16 pad low; it is high without the bit (ati-cli-waveform)
#define W218X_CLI_PORT_CNTL_LCDD16_LOW_SHIFT                            26
#define W218X_CLI_PORT_CNTL_VIP_TRIGGER                                 BIT(27)                  // ASIC_PROP_CLI_VIP_TRIGGER; every finished image of RTDMA channel 1 starts a transfer (ati-cli-image-trigger), one started with TRIGGER_CLI does not complete (ati-cli)
#define W218X_CLI_PORT_CNTL_VIP_TRIGGER_SHIFT                           27
#define W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE2                          BIT(28)                  // ASIC_PROP_CLI_COMMAND_SWAP argument 2: swap the halfwords of a word
#define W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE2_SHIFT                    28
#define W218X_CLI_PORT_CNTL_DATA_SWAP_MODE2                             BIT(29)                  // ASIC_PROP_CLI_DATA_SWAP argument 2: swap the halfwords of a word
#define W218X_CLI_PORT_CNTL_DATA_SWAP_MODE2_SHIFT                       29
#define W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE1                          BIT(30)                  // ASIC_PROP_CLI_COMMAND_SWAP argument 1: swap the bytes of a halfword
#define W218X_CLI_PORT_CNTL_COMMAND_SWAP_MODE1_SHIFT                    30
#define W218X_CLI_PORT_CNTL_DATA_SWAP_MODE1                             BIT(31)                  // ASIC_PROP_CLI_DATA_SWAP argument 1: swap the bytes of a halfword
#define W218X_CLI_PORT_CNTL_DATA_SWAP_MODE1_SHIFT                       31

/* CLI signal timing, TFT_CLI_SIGNAL_ADJUST layout; firmware property 0x4000B (AHI ASIC_PROP_CLI_SUBDISPLAYSIGNALADJUST) writes it */
#define W218X_CLI_SIGNAL_ADJUST                                         0x077C
#define W218X_CLI_SIGNAL_ADJUST_PHASE_SETUP                             MAKE_64BIT_MASK(0, 2)    // Clocks minus 1 from the command/data line to the chip select of the data; CS_HIGH counts if it is larger (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_PHASE_SETUP_SHIFT                       0
#define W218X_CLI_SIGNAL_ADJUST_CS_HIGH                                 MAKE_64BIT_MASK(2, 2)    // The transfer ends 4 + CS_HIGH clocks after the chip select goes high (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_CS_HIGH_SHIFT                           2
#define W218X_CLI_SIGNAL_ADJUST_CS_SETUP                                MAKE_64BIT_MASK(4, 2)    // Clocks from the chip select to the first write strobe (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_CS_SETUP_SHIFT                          4
#define W218X_CLI_SIGNAL_ADJUST_CS_HOLD                                 MAKE_64BIT_MASK(6, 2)    // The chip select goes high 3 + CS_HOLD clocks after the last strobe (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_CS_HOLD_SHIFT                           6
#define W218X_CLI_SIGNAL_ADJUST_WRITE_LOW                               MAKE_64BIT_MASK(8, 3)    // Low clocks of the write strobe minus 1; a byte takes WRITE_LOW + WRITE_HIGH + 2 clocks (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_WRITE_LOW_SHIFT                         8
#define W218X_CLI_SIGNAL_ADJUST_WRITE_HIGH                              MAKE_64BIT_MASK(11, 3)   // High clocks of the write strobe minus 1; below 2 the next word comes too late, 1 puts a zero after the first four data bytes and loses the last byte (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_WRITE_HIGH_SHIFT                        11
#define W218X_CLI_SIGNAL_ADJUST_DATA_DELAY                              MAKE_64BIT_MASK(14, 3)   // 0 changes the data with the strobe, 1 one clock later; from 2 on the data lines stay low (ati-cli-waveform)
#define W218X_CLI_SIGNAL_ADJUST_DATA_DELAY_SHIFT                        14
#define W218X_CLI_SIGNAL_ADJUST_UNK17                                   MAKE_64BIT_MASK(17, 15)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_SIGNAL_ADJUST_UNK17_SHIFT                             17

/* CLI data source address */
#define W218X_CLI_DATA_OFFSET                                           0x0780
#define W218X_CLI_DATA_OFFSET_DATA_OFFSET                               MAKE_64BIT_MASK(0, 24)   // Local memory address; SENDCOMMAND writes command start + command length; the chip ignores the low two bits
#define W218X_CLI_DATA_OFFSET_DATA_OFFSET_SHIFT                         0
#define W218X_CLI_DATA_OFFSET_UNK24                                     MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_DATA_OFFSET_UNK24_SHIFT                               24

/* Second VIP data buffer for the CLI (property 0x40013 SETVIP) */
#define W218X_CLI_VIP_OFFSET                                            0x0784
#define W218X_CLI_VIP_OFFSET_VIP_OFFSET                                 MAKE_64BIT_MASK(0, 24)   // Image bytes instead of CLI_DATA_OFFSET when RTDMA filled an odd buffer (ati-cli-image-trigger)
#define W218X_CLI_VIP_OFFSET_VIP_OFFSET_SHIFT                           0
#define W218X_CLI_VIP_OFFSET_UNK24                                      MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_VIP_OFFSET_UNK24_SHIFT                                24

/* PWM modulator 2 */
#define W218X_PWM_CNTL2                                                 0x0788
#define W218X_PWM_CNTL2_PWM_REF_DIV                                     MAKE_64BIT_MASK(0, 16)   // Period bits 15:0
#define W218X_PWM_CNTL2_PWM_REF_DIV_SHIFT                               0
#define W218X_PWM_CNTL2_PWM_DUTY_CNTL                                   MAKE_64BIT_MASK(16, 8)
#define W218X_PWM_CNTL2_PWM_DUTY_CNTL_SHIFT                             16
#define W218X_PWM_CNTL2_EN_PWM                                          BIT(24)
#define W218X_PWM_CNTL2_EN_PWM_SHIFT                                    24
#define W218X_PWM_CNTL2_UNK25                                           MAKE_64BIT_MASK(25, 7)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PWM_CNTL2_UNK25_SHIFT                                     25

/* PWM modulator 3 */
#define W218X_PWM_CNTL3                                                 0x078C
#define W218X_PWM_CNTL3_PWM_REF_DIV                                     MAKE_64BIT_MASK(0, 16)   // Period bits 15:0
#define W218X_PWM_CNTL3_PWM_REF_DIV_SHIFT                               0
#define W218X_PWM_CNTL3_PWM_DUTY_CNTL                                   MAKE_64BIT_MASK(16, 8)
#define W218X_PWM_CNTL3_PWM_DUTY_CNTL_SHIFT                             16
#define W218X_PWM_CNTL3_EN_PWM                                          BIT(24)
#define W218X_PWM_CNTL3_EN_PWM_SHIFT                                    24
#define W218X_PWM_CNTL3_UNK25                                           MAKE_64BIT_MASK(25, 7)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PWM_CNTL3_UNK25_SHIFT                                     25

/* PWM modulator 4 */
#define W218X_PWM_CNTL4                                                 0x0790
#define W218X_PWM_CNTL4_PWM_REF_DIV                                     MAKE_64BIT_MASK(0, 16)   // Period bits 15:0
#define W218X_PWM_CNTL4_PWM_REF_DIV_SHIFT                               0
#define W218X_PWM_CNTL4_PWM_DUTY_CNTL                                   MAKE_64BIT_MASK(16, 8)
#define W218X_PWM_CNTL4_PWM_DUTY_CNTL_SHIFT                             16
#define W218X_PWM_CNTL4_EN_PWM                                          BIT(24)
#define W218X_PWM_CNTL4_EN_PWM_SHIFT                                    24
#define W218X_PWM_CNTL4_UNK25                                           MAKE_64BIT_MASK(25, 7)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PWM_CNTL4_UNK25_SHIFT                                     25

/* Period bits 23:16 of the PWM modulators (ati-gpio-functions) */
#define W218X_PWM_PERIOD_HI                                             0x0794
#define W218X_PWM_PERIOD_HI_PWM1_PERIOD_HI                              MAKE_64BIT_MASK(0, 8)
#define W218X_PWM_PERIOD_HI_PWM1_PERIOD_HI_SHIFT                        0
#define W218X_PWM_PERIOD_HI_PWM2_PERIOD_HI                              MAKE_64BIT_MASK(8, 8)
#define W218X_PWM_PERIOD_HI_PWM2_PERIOD_HI_SHIFT                        8
#define W218X_PWM_PERIOD_HI_PWM3_PERIOD_HI                              MAKE_64BIT_MASK(16, 8)
#define W218X_PWM_PERIOD_HI_PWM3_PERIOD_HI_SHIFT                        16
#define W218X_PWM_PERIOD_HI_PWM4_PERIOD_HI                              MAKE_64BIT_MASK(24, 8)
#define W218X_PWM_PERIOD_HI_PWM4_PERIOD_HI_SHIFT                        24

/* Write 1 to send one display frame through TFT-CLI; completion raises GEN_INT_STATUS bit 21 */
#define W218X_TFT_CLI_FRAME_START                                       0x0798
#define W218X_TFT_CLI_FRAME_START_START                                 BIT(0)                   // Writing 1 while a frame runs counts the lines of a whole frame again from the current line; the scan goes on (ati-tft-cli)
#define W218X_TFT_CLI_FRAME_START_START_SHIFT                           0
#define W218X_TFT_CLI_FRAME_START_UNK1                                  MAKE_64BIT_MASK(1, 31)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TFT_CLI_FRAME_START_UNK1_SHIFT                            1

/* Command bytes sent before each TFT-CLI frame (property 0x40019); CPU transfers go without them */
#define W218X_CLI_CMD_PREFIX                                            0x079C
#define W218X_CLI_CMD_PREFIX_COUNT                                      MAKE_64BIT_MASK(0, 18)   // Prefix byte count; above 8 the bytes repeat; an odd count on 16 lines repeats the prefix without end (ati-frame-prefix)
#define W218X_CLI_CMD_PREFIX_COUNT_SHIFT                                0
#define W218X_CLI_CMD_PREFIX_UNK18                                      MAKE_64BIT_MASK(18, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_CMD_PREFIX_UNK18_SHIFT                                18
#define W218X_CLI_CMD_PREFIX_ENABLE                                     BIT(31)                  // Set by the firmware together with a non-zero COUNT; COUNT alone sends the prefix (ati-frame-prefix)
#define W218X_CLI_CMD_PREFIX_ENABLE_SHIFT                               31

/* Function unknown. No effect on the panel pads, the panel picture and the GPIO signals. Reads 0x00000000 after power-up, writable bits 0x8003FFFF */
#define W218X_MMREG_7A0                                                 0x07A0

/* TFT-CLI port configuration (firmware asictftcliv2.cpp); the firmware writes it with CLI register access enabled, but writes take effect without it (ati-cli) */
#define W218X_TFT_CLI_CNTL                                              0x07A4
#define W218X_TFT_CLI_CNTL_STREAM_EN                                    BIT(0)                   // Feed TFT-CLI from the display engine (CLI bypass mode 0)
#define W218X_TFT_CLI_CNTL_STREAM_EN_SHIFT                              0
#define W218X_TFT_CLI_CNTL_CLOCK_MODE                                   MAKE_64BIT_MASK(1, 2)    // TFT-CLI clock mode, property 0x40009 values 0, 1, 3
#define W218X_TFT_CLI_CNTL_CLOCK_MODE_SHIFT                             1
#define W218X_TFT_CLI_CNTL_CHIP_SELECT                                  MAKE_64BIT_MASK(3, 3)    // OEM tftCliChipSelect: 0 LCDD17, 1 DCLK, 2 SS, 3 GCLK pad
#define W218X_TFT_CLI_CNTL_CHIP_SELECT_SHIFT                            3
#define W218X_TFT_CLI_CNTL_CHIP_SELECT_LCDD17                           0x0
#define W218X_TFT_CLI_CNTL_CHIP_SELECT_DCLK                             0x8
#define W218X_TFT_CLI_CNTL_CHIP_SELECT_SS                               0x10
#define W218X_TFT_CLI_CNTL_CHIP_SELECT_GCLK                             0x18
#define W218X_TFT_CLI_CNTL_UNK6                                         MAKE_64BIT_MASK(6, 2)    // No effect on the frame bytes
#define W218X_TFT_CLI_CNTL_UNK6_SHIFT                                   6
#define W218X_TFT_CLI_CNTL_NATIVE_666                                   BIT(8)                   // Send RGB666 natively (LCD_FORMAT 3 and OEM tftCliEn_666_native); without it RGB_FORMAT 4 on 8 lines sends the low 32 of the 36 bits of a pixel pair as two x1R5G5B5 words, low word first, one byte per channel (ati-tft-cli)
#define W218X_TFT_CLI_CNTL_NATIVE_666_SHIFT                             8
#define W218X_TFT_CLI_CNTL_UNK9                                         BIT(9)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TFT_CLI_CNTL_UNK9_SHIFT                                   9
#define W218X_TFT_CLI_CNTL_UNK10                                        BIT(10)                  // From an OEM field beyond the AHI header; no effect on the frame bytes
#define W218X_TFT_CLI_CNTL_UNK10_SHIFT                                  10
#define W218X_TFT_CLI_CNTL_UNK11                                        MAKE_64BIT_MASK(11, 12)  // No effect on the frame bytes
#define W218X_TFT_CLI_CNTL_UNK11_SHIFT                                  11
#define W218X_TFT_CLI_CNTL_UNK23                                        MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TFT_CLI_CNTL_UNK23_SHIFT                                  23

/* TFT-CLI port format, CLI_PORT_CNTL layout; property 0x4000A writes it from the OEM tftCli* fields */
#define W218X_TFT_CLI_PORT_CNTL                                         0x07A8
#define W218X_TFT_CLI_PORT_CNTL_LCD_TYPE                                MAKE_64BIT_MASK(0, 2)    // OEM tftCliLCDType. 1 and 2 put the six bits of an RGB666 channel into the high bits of the byte (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_LCD_TYPE_SHIFT                          0
#define W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH                           MAKE_64BIT_MASK(2, 2)    // Bit 3 = 1; bit 2 = OEM tftCliDataBusWidth != 1. 0 and 1 give no strobe with data (ati-tft-cli)
#define W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_SHIFT                     2
#define W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_8BIT                      0x8
#define W218X_TFT_CLI_PORT_CNTL_LCD_BUS_WIDTH_16BIT                     0xC
#define W218X_TFT_CLI_PORT_CNTL_RGB565_TO_RGB444                        BIT(4)                   // Cut every 16-bit word of the packed stream from RGB565 to 0RGB444, also for the other formats; RGB666 loses the high four bits of a pixel pair (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_RGB565_TO_RGB444_SHIFT                  4
#define W218X_TFT_CLI_PORT_CNTL_UNK5                                    BIT(5)                   // No effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK5_SHIFT                              5
#define W218X_TFT_CLI_PORT_CNTL_SWAP_WE_WITH_CSB                        BIT(6)                   // OEM tftCliSwapWeWithCsb: exchange the write strobe and the chip select (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_SWAP_WE_WITH_CSB_SHIFT                  6
#define W218X_TFT_CLI_PORT_CNTL_UNK7                                    BIT(7)                   // No effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK7_SHIFT                              7
#define W218X_TFT_CLI_PORT_CNTL_UNK8                                    BIT(8)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TFT_CLI_PORT_CNTL_UNK8_SHIFT                              8
#define W218X_TFT_CLI_PORT_CNTL_REDBLUE_SWAP                            BIT(9)                   // Exchange the red and the blue channel (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_REDBLUE_SWAP_SHIFT                      9
#define W218X_TFT_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP                      BIT(10)                  // Reverse the bits of every channel (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_COLOR_MSB_LSB_FLIP_SHIFT                10
#define W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT                              MAKE_64BIT_MASK(11, 3)   // From LCD_FORMAT: 0 -> 3, 1 -> 0, 3 -> 1, 4 with NATIVE_666. 0: RGB444 packed (8 lines) or a word (16 lines), 1: RGB565, 2: 0RGB444 word, 3: RGB332, 4: RGB666, 5-7: as 2 on 8 lines, not measured on 16 (ati-tft-cli)
#define W218X_TFT_CLI_PORT_CNTL_RGB_FORMAT_SHIFT                        11
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT              BIT(14)                  // 1 makes the command/data line low for the image (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_IMAGE_PHASE_INVERT_SHIFT        14
#define W218X_TFT_CLI_PORT_CNTL_CHIP_SELECT_INVERT                      BIT(15)                  // OEM tftCliChipSelectInvert: 0 active low (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_CHIP_SELECT_INVERT_SHIFT                15
#define W218X_TFT_CLI_PORT_CNTL_WRITE_ENABLE_INVERT                     BIT(16)                  // Active high write strobe (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_WRITE_ENABLE_INVERT_SHIFT               16
#define W218X_TFT_CLI_PORT_CNTL_UNK17                                   BIT(17)                  // No effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK17_SHIFT                             17
#define W218X_TFT_CLI_PORT_CNTL_SOFTWARE_PACK_DATA                      BIT(18)                  // No effect on the frame bytes, only when copied into CLI_PORT_CNTL
#define W218X_TFT_CLI_PORT_CNTL_SOFTWARE_PACK_DATA_SHIFT                18
#define W218X_TFT_CLI_PORT_CNTL_UNK19                                   MAKE_64BIT_MASK(19, 5)   // No effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK19_SHIFT                             19
#define W218X_TFT_CLI_PORT_CNTL_LATE_CHIP_SELECT                        BIT(24)                  // The chip select waits for the data, the first strobe comes two clocks later (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_LATE_CHIP_SELECT_SHIFT                  24
#define W218X_TFT_CLI_PORT_CNTL_UNK25                                   BIT(25)                  // Reset 1; no effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK25_SHIFT                             25
#define W218X_TFT_CLI_PORT_CNTL_LCDD16_LOW                              BIT(26)                  // Hold the LCDD16 pad low (ati-tft-cli-waveform)
#define W218X_TFT_CLI_PORT_CNTL_LCDD16_LOW_SHIFT                        26
#define W218X_TFT_CLI_PORT_CNTL_UNK27                                   BIT(27)                  // No effect on the frame bytes
#define W218X_TFT_CLI_PORT_CNTL_UNK27_SHIFT                             27
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE2                      BIT(28)                  // Applied only when copied into CLI_PORT_CNTL
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE2_SHIFT                28
#define W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE2                         BIT(29)                  // No effect on the frame bytes, only when copied into CLI_PORT_CNTL
#define W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE2_SHIFT                   29
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE1                      BIT(30)                  // No effect on the frame bytes, only when copied into CLI_PORT_CNTL
#define W218X_TFT_CLI_PORT_CNTL_COMMAND_SWAP_MODE1_SHIFT                30
#define W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE1                         BIT(31)                  // No effect on the frame bytes, only when copied into CLI_PORT_CNTL
#define W218X_TFT_CLI_PORT_CNTL_DATA_SWAP_MODE1_SHIFT                   31

/* TFT-CLI signal timing (OEM tftCliSignalAdjust, AHI default 0x1055) */
#define W218X_TFT_CLI_SIGNAL_ADJUST                                     0x07AC
#define W218X_TFT_CLI_SIGNAL_ADJUST_PHASE_SETUP                         MAKE_64BIT_MASK(0, 2)    // CLI_SIGNAL_ADJUST layout; no effect on a single frame (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_PHASE_SETUP_SHIFT                   0
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_HIGH                             MAKE_64BIT_MASK(2, 2)    // The command/data line goes low 4 + CS_HIGH clocks after the chip select goes high (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_HIGH_SHIFT                       2
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_SETUP                            MAKE_64BIT_MASK(4, 2)    // Clocks from the chip select to the first write strobe (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_SETUP_SHIFT                      4
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_HOLD                             MAKE_64BIT_MASK(6, 2)    // The chip select goes high 3 + CS_HOLD clocks after the last strobe (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_CS_HOLD_SHIFT                       6
#define W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_LOW                           MAKE_64BIT_MASK(8, 3)    // Low clocks of the write strobe minus 1; a byte takes WRITE_LOW + WRITE_HIGH + 2 clocks (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_LOW_SHIFT                     8
#define W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_HIGH                          MAKE_64BIT_MASK(11, 3)   // High clocks of the write strobe minus 1 (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_WRITE_HIGH_SHIFT                    11
#define W218X_TFT_CLI_SIGNAL_ADJUST_DATA_DELAY                          MAKE_64BIT_MASK(14, 3)   // 0 changes the data with the strobe, 1 one clock later; from 2 on the data lines stay low (ati-tft-cli-waveform)
#define W218X_TFT_CLI_SIGNAL_ADJUST_DATA_DELAY_SHIFT                    14
#define W218X_TFT_CLI_SIGNAL_ADJUST_UNK17                               MAKE_64BIT_MASK(17, 15)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TFT_CLI_SIGNAL_ADJUST_UNK17_SHIFT                         17

/* Not referenced by host firmware; same bits as MMREG_774 */
#define W218X_MMREG_7B0                                                 0x07B0
#define W218X_MMREG_7B0_UNK0                                            MAKE_64BIT_MASK(0, 17)   // Read only, reads 0x1FFFF
#define W218X_MMREG_7B0_UNK0_SHIFT                                      0
#define W218X_MMREG_7B0_UNK17                                           BIT(17)                  // Writable, reset 0; no effect on the control pads (ati-crtc-waveform)
#define W218X_MMREG_7B0_UNK17_SHIFT                                     17
#define W218X_MMREG_7B0_UNK18                                           MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_7B0_UNK18_SHIFT                                     18

/* Command prefix items 0-3 (8-bit mode) or 0-1 (16-bit mode), property 0x40019 */
#define W218X_CLI_CMD_PREFIX_DATA0                                      0x07B4
#define W218X_CLI_CMD_PREFIX_DATA0_DATA                                 MAKE_64BIT_MASK(0, 32)
#define W218X_CLI_CMD_PREFIX_DATA0_DATA_SHIFT                           0

/* Command prefix items 4-7 (8-bit mode) or 2-3 (16-bit mode) */
#define W218X_CLI_CMD_PREFIX_DATA1                                      0x07B8
#define W218X_CLI_CMD_PREFIX_DATA1_DATA                                 MAKE_64BIT_MASK(0, 32)
#define W218X_CLI_CMD_PREFIX_DATA1_DATA_SHIFT                           0

/* Command prefix item types */
#define W218X_CLI_CMD_PREFIX_TYPE                                       0x07BC
#define W218X_CLI_CMD_PREFIX_TYPE_UNK0                                  MAKE_64BIT_MASK(0, 2)    // Cleared when a prefix is programmed
#define W218X_CLI_CMD_PREFIX_TYPE_UNK0_SHIFT                            0
#define W218X_CLI_CMD_PREFIX_TYPE_UNK2                                  MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_CMD_PREFIX_TYPE_UNK2_SHIFT                            2
#define W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM                             MAKE_64BIT_MASK(4, 8)    // Item is data (AhiCliCommandData): one bit per byte in 8-bit mode, on 16 lines the bit of the first byte of a pair counts (ati-frame-prefix)
#define W218X_CLI_CMD_PREFIX_TYPE_DATA_ITEM_SHIFT                       4
#define W218X_CLI_CMD_PREFIX_TYPE_UNK12                                 MAKE_64BIT_MASK(12, 8)   // Writable, reset 0x0
#define W218X_CLI_CMD_PREFIX_TYPE_UNK12_SHIFT                           12
#define W218X_CLI_CMD_PREFIX_TYPE_UNK20                                 MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_CMD_PREFIX_TYPE_UNK20_SHIFT                           20

/* CLI bypass control */
#define W218X_CLIBYP                                                    0x07C0
#define W218X_CLIBYP_CLIBYP_ENABLE                                      BIT(0)                   // Let the selected pin switch the bypass
#define W218X_CLIBYP_CLIBYP_ENABLE_SHIFT                                0
#define W218X_CLIBYP_CLIBYP_PIN                                         MAKE_64BIT_MASK(1, 2)    // Control pin: MR, GPIO2, GPIO18 or GPIO19 (ati-bypass)
#define W218X_CLIBYP_CLIBYP_PIN_SHIFT                                   1
#define W218X_CLIBYP_CLIBYP_PIN_POL                                     BIT(3)                   // Bypass control pin active high
#define W218X_CLIBYP_CLIBYP_PIN_POL_SHIFT                               3
#define W218X_CLIBYP_CLIBYP_CLI_PORT_SELECT                             BIT(4)                   // Route the bypassed signals to CLI2 instead of CLI1
#define W218X_CLIBYP_CLIBYP_CLI_PORT_SELECT_SHIFT                       4
#define W218X_CLIBYP_CLIBYP_DATA_BYTE_SWAP                              BIT(5)                   // Take the bypassed panel data from DQ15:8 (TRM bypass mode 2)
#define W218X_CLIBYP_CLIBYP_DATA_BYTE_SWAP_SHIFT                        5
#define W218X_CLIBYP_CLIBYP_PIN_SELECT                                  BIT(6)                   // Take the control pin from CLIBYP SEC PIN instead of CLIBYP PIN
#define W218X_CLIBYP_CLIBYP_PIN_SELECT_SHIFT                            6
#define W218X_CLIBYP_UNK7                                               BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLIBYP_UNK7_SHIFT                                         7
#define W218X_CLIBYP_CLIBYP_SEC_PIN                                     MAKE_64BIT_MASK(8, 6)    // Control pin: 0 AD2, 0x1F MR, 0x20 + n GPIOn
#define W218X_CLIBYP_CLIBYP_SEC_PIN_SHIFT                               8
#define W218X_CLIBYP_CLIBYP_SEC_PIN_AD2                                 0x0
#define W218X_CLIBYP_CLIBYP_SEC_PIN_MR                                  0x1F00
#define W218X_CLIBYP_UNK14                                              BIT(14)                  // Reads 0 after writing 0 and 1
#define W218X_CLIBYP_UNK14_SHIFT                                        14
#define W218X_CLIBYP_UNK15                                              MAKE_64BIT_MASK(15, 17)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLIBYP_UNK15_SHIFT                                        15

/* CLI port access */
#define W218X_CLI_ACCESS_CNTL                                           0x07C4
#define W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT                          BIT(0)                   // CLI1 drives the TFT-CLI port (CPU bypass mode)
#define W218X_CLI_ACCESS_CNTL_CLI1_ON_TFT_PORT_SHIFT                    0
#define W218X_CLI_ACCESS_CNTL_REG_ACCESS                                MAKE_64BIT_MASK(1, 2)    // Register access unlock, set with bit 4; the low bit drives the GCLK pad high (ati-cli-waveform)
#define W218X_CLI_ACCESS_CNTL_REG_ACCESS_SHIFT                          1
#define W218X_CLI_ACCESS_CNTL_WRITE_STROBE_EN                           BIT(3)                   // Reset 1; without it the write line stays low during a transfer (ati-cli-waveform)
#define W218X_CLI_ACCESS_CNTL_WRITE_STROBE_EN_SHIFT                     3
#define W218X_CLI_ACCESS_CNTL_REG_ACCESS4                               BIT(4)                   // Register access unlock, set with bits 2:1; keeps the write line high (ati-cli-waveform)
#define W218X_CLI_ACCESS_CNTL_REG_ACCESS4_SHIFT                         4
#define W218X_CLI_ACCESS_CNTL_UNK5                                      MAKE_64BIT_MASK(5, 11)   // No effect on the pads during a transfer
#define W218X_CLI_ACCESS_CNTL_UNK5_SHIFT                                5
#define W218X_CLI_ACCESS_CNTL_TFT_PORT_OFF                              BIT(16)                  // The TFT port shows no transfer (ati-cli-waveform); cleared when CLI1_ON_TFT_PORT is set
#define W218X_CLI_ACCESS_CNTL_TFT_PORT_OFF_SHIFT                        16
#define W218X_CLI_ACCESS_CNTL_UNK17                                     MAKE_64BIT_MASK(17, 15)  // No effect on the pads during a transfer
#define W218X_CLI_ACCESS_CNTL_UNK17_SHIFT                               17

/* CLI ownership of the LCD pads (ati_gpio_check_cli_pin_free); its levels were measured on pads in GPIO mode */
#define W218X_CLI_PAD_OWNER                                             0x07C8
#define W218X_CLI_PAD_OWNER_ACTIVE                                      BIT(0)                   // Enables the pad fields; without it the pads follow LCD_PAD_OUT (ati-tft-cli)
#define W218X_CLI_PAD_OWNER_ACTIVE_SHIFT                                0
#define W218X_CLI_PAD_OWNER_UNK1                                        MAKE_64BIT_MASK(1, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK1_SHIFT                                  1
#define W218X_CLI_PAD_OWNER_CTRL_PADS                                   MAKE_64BIT_MASK(4, 3)    // Owner of pads 0x70-0x79; non-zero blocks GPIO use. LCDD16, LCDD17, DCLK, GS and GCLK are low with 4 and high with the other codes, LS is low with 1, 2 and 4 (ati-tft-cli). 2 shows the CLI1 control lines without the TFT port: chip select on LCDD17, command/data on LS, write strobe on GS (ati-cli-waveform)
#define W218X_CLI_PAD_OWNER_CTRL_PADS_SHIFT                             4
#define W218X_CLI_PAD_OWNER_UNK7                                        BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK7_SHIFT                                  7
#define W218X_CLI_PAD_OWNER_UNK8                                        MAKE_64BIT_MASK(8, 3)    // Writable, reset 0x0; no code changes a pad in GPIO mode
#define W218X_CLI_PAD_OWNER_UNK8_SHIFT                                  8
#define W218X_CLI_PAD_OWNER_UNK11                                       BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK11_SHIFT                                 11
#define W218X_CLI_PAD_OWNER_LCDD0_7                                     MAKE_64BIT_MASK(12, 3)   // Owner of LCDD0-7: 0 leaves them to LCD_PAD_OUT, 1-4 hold them low, 5-7 high (ati-tft-cli); 3 and 4 show the CLI1 data
#define W218X_CLI_PAD_OWNER_LCDD0_7_SHIFT                               12
#define W218X_CLI_PAD_OWNER_UNK15                                       BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK15_SHIFT                                 15
#define W218X_CLI_PAD_OWNER_LCDD8_15                                    MAKE_64BIT_MASK(16, 3)   // Owner of LCDD8-15: 0 leaves them to LCD_PAD_OUT, 1-4 hold them low, 5-7 high (ati-tft-cli); 3 and 4 show the CLI1 data
#define W218X_CLI_PAD_OWNER_LCDD8_15_SHIFT                              16
#define W218X_CLI_PAD_OWNER_UNK19                                       BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK19_SHIFT                                 19
#define W218X_CLI_PAD_OWNER_UNK20                                       MAKE_64BIT_MASK(20, 3)   // Writable, reset 0x0; no code changes a pad in GPIO mode
#define W218X_CLI_PAD_OWNER_UNK20_SHIFT                                 20
#define W218X_CLI_PAD_OWNER_UNK23                                       MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLI_PAD_OWNER_UNK23_SHIFT                                 23

/* VIP vertical capture window; a change applies only after a new capture start (ati-vip-window) */
#define W218X_VIP_V_WINDOW                                              0x0808
#define W218X_VIP_V_WINDOW_START                                        MAKE_64BIT_MASK(0, 12)   // First line
#define W218X_VIP_V_WINDOW_START_SHIFT                                  0
#define W218X_VIP_V_WINDOW_UNK12                                        MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_V_WINDOW_UNK12_SHIFT                                  12
#define W218X_VIP_V_WINDOW_END                                          MAKE_64BIT_MASK(16, 12)  // Last line, captured too; a value below START does not end the window
#define W218X_VIP_V_WINDOW_END_SHIFT                                    16
#define W218X_VIP_V_WINDOW_UNK28                                        MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_V_WINDOW_UNK28_SHIFT                                  28

/* VIP horizontal capture window; a change applies from the next frame (ati-vip-window) */
#define W218X_VIP_H_WINDOW                                              0x080C
#define W218X_VIP_H_WINDOW_OFFSET                                       MAKE_64BIT_MASK(0, 12)   // Marvin map; partly writable on the W2182
#define W218X_VIP_H_WINDOW_OFFSET_SHIFT                                 0
#define W218X_VIP_H_WINDOW_UNK12                                        MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_H_WINDOW_UNK12_SHIFT                                  12
#define W218X_VIP_H_WINDOW_WIDTH                                        MAKE_64BIT_MASK(16, 12)  // Marvin map; partly writable on the W2182
#define W218X_VIP_H_WINDOW_WIDTH_SHIFT                                  16
#define W218X_VIP_H_WINDOW_UNK28                                        BIT(28)                  // Writable, reset 0
#define W218X_VIP_H_WINDOW_UNK28_SHIFT                                  28
#define W218X_VIP_H_WINDOW_UNK29                                        MAKE_64BIT_MASK(29, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_H_WINDOW_UNK29_SHIFT                                  29

/* VIP port configuration */
#define W218X_VIP_PORT_CONF                                             0x0810
#define W218X_VIP_PORT_CONF_FORMAT                                      MAKE_64BIT_MASK(0, 3)    // Port format; 0 syncs on the VIPHREF/VIPVSYNC lines (firmware codes its format flags 1, 2, 4, 8 as 0-3; ati-vip)
#define W218X_VIP_PORT_CONF_FORMAT_SHIFT                                0
#define W218X_VIP_PORT_CONF_UNK3                                        BIT(3)                   // Writable, reset 0
#define W218X_VIP_PORT_CONF_UNK3_SHIFT                                  3
#define W218X_VIP_PORT_CONF_Y_ONLY_LINE                                 BIT(4)                   // Drops the first line of the window, the window ends one line later (ati-vip-port)
#define W218X_VIP_PORT_CONF_Y_ONLY_LINE_SHIFT                           4
#define W218X_VIP_PORT_CONF_INV_VIP_CLK                                 BIT(5)                   // Marvin map; no effect on the captured data (ati-vip-port)
#define W218X_VIP_PORT_CONF_INV_VIP_CLK_SHIFT                           5
#define W218X_VIP_PORT_CONF_SCHMIDT_EN                                  BIT(6)                   // Marvin map; the captured stream starts one byte later (ati-vip-port)
#define W218X_VIP_PORT_CONF_SCHMIDT_EN_SHIFT                            6
#define W218X_VIP_PORT_CONF_INPUT_EN                                    BIT(7)                   // Without it no frame arrives; the firmware sets it when it opens the VIP (ati-vip)
#define W218X_VIP_PORT_CONF_INPUT_EN_SHIFT                              7
#define W218X_VIP_PORT_CONF_SWAP_CHROMA                                 BIT(8)                   // Swaps bytes 0 and 2 of every dword, after SWAP_BYTES (ati-vip-port)
#define W218X_VIP_PORT_CONF_SWAP_CHROMA_SHIFT                           8
#define W218X_VIP_PORT_CONF_SWAP_BYTES                                  BIT(9)                   // Swaps the bytes of every halfword (ati-vip-port)
#define W218X_VIP_PORT_CONF_SWAP_BYTES_SHIFT                            9
#define W218X_VIP_PORT_CONF_PORT_SELECT                                 BIT(10)                  // Second camera port; the firmware sets it for port 1 only; without a sensor on it no frame arrives
#define W218X_VIP_PORT_CONF_PORT_SELECT_SHIFT                           10
#define W218X_VIP_PORT_CONF_UNK11                                       MAKE_64BIT_MASK(11, 2)   // Writable, reset 0x0; no effect on the captured data
#define W218X_VIP_PORT_CONF_UNK11_SHIFT                                 11
#define W218X_VIP_PORT_CONF_UNK13                                       BIT(13)                  // Writable, reset 0; no frame arrives while it is set
#define W218X_VIP_PORT_CONF_UNK13_SHIFT                                 13
#define W218X_VIP_PORT_CONF_UNK14                                       BIT(14)                  // Writable, reset 0; no effect on the captured data
#define W218X_VIP_PORT_CONF_UNK14_SHIFT                                 14
#define W218X_VIP_PORT_CONF_UNK15                                       MAKE_64BIT_MASK(15, 17)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_PORT_CONF_UNK15_SHIFT                                 15

/* VIP capture configuration */
#define W218X_VIP_CAPTURE_CONF                                          0x0814
#define W218X_VIP_CAPTURE_CONF_ONE_FRAME                                BIT(0)                   // Capture one frame, then the channel goes idle (ati-vip)
#define W218X_VIP_CAPTURE_CONF_ONE_FRAME_SHIFT                          0
#define W218X_VIP_CAPTURE_CONF_FIELD_MODE                               BIT(1)                   // With ONE_FRAME the channel becomes idle only when the next frame starts (ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_FIELD_MODE_SHIFT                         1
#define W218X_VIP_CAPTURE_CONF_START_FIELD                              BIT(2)                   // Alone it lets no frame of a progressive sensor arrive (ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_START_FIELD_SHIFT                        2
#define W218X_VIP_CAPTURE_CONF_BUF_MODE                                 MAKE_64BIT_MASK(3, 2)    // Order of the stream (ati-vip-port): 0 camera bytes, 1 blocks of Y and Cb/Cr pairs, 2 and 3 blocks of Y, Cb and Cr; a line may end with a shorter block
#define W218X_VIP_CAPTURE_CONF_BUF_MODE_SHIFT                           3
#define W218X_VIP_CAPTURE_CONF_DECIMATION                               MAKE_64BIT_MASK(5, 3)    // Part of the pixels and of the lines that stays, the same for both axes, applies at once (ati-vip-window); 6 and 7 keep all; KEEP_1_OF_2 averages two pixels, the others drop the last one; two pixels share their average chroma (ati-vip-port)
#define W218X_VIP_CAPTURE_CONF_DECIMATION_SHIFT                         5
#define W218X_VIP_CAPTURE_CONF_DECIMATION_OFF                           0x0
#define W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_2_OF_3                   0x20
#define W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_4_OF_5                   0x40
#define W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_1_OF_2                   0x60
#define W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_6_OF_7                   0x80
#define W218X_VIP_CAPTURE_CONF_DECIMATION_KEEP_8_OF_9                   0xA0
#define W218X_VIP_CAPTURE_CONF_SHORTEN_ODD_LINES                        BIT(8)                   // 4:2:0 output: every second line that the decimation keeps, counted from the start of the frame, has only luma with BUF_MODE 1 and 2, repeats the last 4 luma bytes of the line before with 3, is whole with 0 (ati-vip-port, ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_SHORTEN_ODD_LINES_SHIFT                  8
#define W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION                         MAKE_64BIT_MASK(9, 2)    // One frame of 1, 2, 3 or 6 arrives (ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_FRAME_DECIMATION_SHIFT                   9
#define W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION                      BIT(11)                  // V_DECIMATION, H_HALVE and H_DECIMATION replace DECIMATION (ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_SEPARATE_DECIMATION_SHIFT                11
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION                             MAKE_64BIT_MASK(12, 3)   // Part of the lines that stays with SEPARATE_DECIMATION (ati-vip-window)
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_SHIFT                       12
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_OFF                         0x0
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_2_OF_3                 0x1000
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_4_OF_5                 0x2000
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_1_OF_2                 0x3000
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_6_OF_7                 0x4000
#define W218X_VIP_CAPTURE_CONF_V_DECIMATION_KEEP_8_OF_9                 0x5000
#define W218X_VIP_CAPTURE_CONF_H_HALVE                                  MAKE_64BIT_MASK(15, 2)   // 3 averages two pixels before H_DECIMATION (ati-vip-window); with 1 and 2 no frame arrives
#define W218X_VIP_CAPTURE_CONF_H_HALVE_SHIFT                            15
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION                             MAKE_64BIT_MASK(17, 3)   // Part of the pixels that stays with SEPARATE_DECIMATION (ati-vip-window); 3 keeps all
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_SHIFT                       17
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_OFF                         0x0
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_2_OF_3                 0x20000
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_4_OF_5                 0x40000
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_6_OF_7                 0x80000
#define W218X_VIP_CAPTURE_CONF_H_DECIMATION_KEEP_8_OF_9                 0xA0000
#define W218X_VIP_CAPTURE_CONF_UNK20                                    MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_CAPTURE_CONF_UNK20_SHIFT                              20

/* VIP invalid pixel code */
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL                               0x0818
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE              MAKE_64BIT_MASK(0, 8)    // Code; a code that the stream contains changes nothing (ati-vip-port)
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_SHIFT        0
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_EN           BIT(8)                   // Enable the code
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_INVALID_PIX_CODE_EN_SHIFT     8
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_UNK9                          MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_INVALID_PIXEL_CODE_CNTL_UNK9_SHIFT                    9

/* VIP field control (Marvin VIP_FIELD_CNTL); ati_jpeg_rtdma_start writes 4 before a direct VIP to JPEG encode; bit 2 is Marvin FIELD_CNTL_EN */
#define W218X_VIP_FIELD_CNTL                                            0x081C
#define W218X_VIP_FIELD_CNTL_FIELD_CNTL                                 MAKE_64BIT_MASK(0, 2)    // Marvin map; the firmware writes 1 for the viewfinder; with 1 channel 0 captures also while TO_JPEG is set
#define W218X_VIP_FIELD_CNTL_FIELD_CNTL_SHIFT                           0
#define W218X_VIP_FIELD_CNTL_TO_JPEG                                    BIT(2)                   // Sends VIP frames to the JPEG path instead of RTDMA channel 0 while FIELD_CNTL is 0; the firmware sets it to encode straight from the camera (ati-vip)
#define W218X_VIP_FIELD_CNTL_TO_JPEG_SHIFT                              2
#define W218X_VIP_FIELD_CNTL_UNK3                                       MAKE_64BIT_MASK(3, 29)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_FIELD_CNTL_UNK3_SHIFT                                 3

/* VIP capture control */
#define W218X_VIP_CAPTURE_CNTL                                          0x0820
#define W218X_VIP_CAPTURE_CNTL_START                                    BIT(0)                   // Start the capture; reads 0, but a new start needs a write of 0 in between (ati-vip-port)
#define W218X_VIP_CAPTURE_CNTL_START_SHIFT                              0
#define W218X_VIP_CAPTURE_CNTL_UNK1                                     MAKE_64BIT_MASK(1, 31)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_CAPTURE_CNTL_UNK1_SHIFT                               1

/* VIP FIFO setup */
#define W218X_VIP_FIFO_CNTL                                             0x0824
#define W218X_VIP_FIFO_CNTL_WATERMARK                                   MAKE_64BIT_MASK(0, 4)    // Reset 8; matters only with BUF_MODE 0. Dwords in the FIFO that start a burst of 8 (4 to 8) or 16 (9 to 15); a burst that finds fewer on the way repeats the last dword. 0 to 3 read without a pause and send the whole FIFO again when it runs empty. Only 8 is exact for every line, a whole frame with 0 to 11 (ati-vip-port)
#define W218X_VIP_FIFO_CNTL_WATERMARK_SHIFT                             0
#define W218X_VIP_FIFO_CNTL_BLOCK_SIZE                                  BIT(4)                   // Pixels per block of the stream: 0 for 8 pixels (8 Y, 4 Cb, 4 Cr bytes), 1 for 16 pixels (16 Y, 8 Cb, 8 Cr); with 1 and WATERMARK 8 a probe found the first Cb/Cr or Cr dword of a block replaced by the one two blocks later
#define W218X_VIP_FIFO_CNTL_BLOCK_SIZE_SHIFT                            4
#define W218X_VIP_FIFO_CNTL_UNK5                                        MAKE_64BIT_MASK(5, 27)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_FIFO_CNTL_UNK5_SHIFT                                  5

/* VIP status; keeps what is written, no camera frame set a bit in it */
#define W218X_VIP_STA                                                   0x0828
#define W218X_VIP_STA_OVERFLOW                                          BIT(0)                   // Keeps what is written; a lost frame sets VIP_FIFO_STATUS.OVERFLOW instead
#define W218X_VIP_STA_OVERFLOW_SHIFT                                    0
#define W218X_VIP_STA_FLUSH_ERROR                                       BIT(1)                   // Keeps what is written, never set by the chip
#define W218X_VIP_STA_FLUSH_ERROR_SHIFT                                 1
#define W218X_VIP_STA_UNK8                                              BIT(8)                   // Cleared by the flash controller init
#define W218X_VIP_STA_UNK8_SHIFT                                        8

/* Camera input FIFO status; raises no interrupt; reset 0x200, reads 0 once the VIP clock runs */
#define W218X_VIP_FIFO_STATUS                                           0x082C
#define W218X_VIP_FIFO_STATUS_OVERFLOW                                  BIT(0)                   // The 16 dwords of the FIFO were full or it ran empty: lines of 16 dwords and more with VIP_FIFO_CNTL.WATERMARK 11 and more, decimated lines with 0 to 3; write 1 or RBBM_SOFT_RESET.VIP clears (ati-vip-port)
#define W218X_VIP_FIFO_STATUS_OVERFLOW_SHIFT                            0
#define W218X_VIP_FIFO_STATUS_UNK1                                      MAKE_64BIT_MASK(1, 8)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_FIFO_STATUS_UNK1_SHIFT                                1
#define W218X_VIP_FIFO_STATUS_UNK9                                      BIT(9)                   // Set after power-up until the VIP clock runs
#define W218X_VIP_FIFO_STATUS_UNK9_SHIFT                                9
#define W218X_VIP_FIFO_STATUS_UNK10                                     BIT(10)                  // Read 1 after a capture with H_HALVE 1 or 2, which brings no frame
#define W218X_VIP_FIFO_STATUS_UNK10_SHIFT                               10
#define W218X_VIP_FIFO_STATUS_UNK11                                     MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_VIP_FIFO_STATUS_UNK11_SHIFT                               11

/* GPIOC data, GPIO_DATA layout */
#define W218X_GPIOC_DATA                                                0x0830
#define W218X_GPIOC_DATA_GIOC_OUT                                       MAKE_64BIT_MASK(0, 16)   // Output levels
#define W218X_GPIOC_DATA_GIOC_OUT_SHIFT                                 0
#define W218X_GPIOC_DATA_GIOC_OE                                        MAKE_64BIT_MASK(16, 16)  // Output enables
#define W218X_GPIOC_DATA_GIOC_OE_SHIFT                                  16

/* GPIOC pad control, GPIO_CNTL1 layout */
#define W218X_GPIOC_CNTL1                                               0x0834
#define W218X_GPIOC_CNTL1_GIOC_PD                                       MAKE_64BIT_MASK(0, 16)   // Pull-down enables (srmgpiov3 AHI_GPIO_PULLDOWN_ENABLE)
#define W218X_GPIOC_CNTL1_GIOC_PD_SHIFT                                 0
#define W218X_GPIOC_CNTL1_GIOC_IE                                       MAKE_64BIT_MASK(16, 16)  // Input enables
#define W218X_GPIOC_CNTL1_GIOC_IE_SHIFT                                 16

/* GPIOC input and pad drive, GPIO_CNTL2 layout */
#define W218X_GPIOC_CNTL2                                               0x0838
#define W218X_GPIOC_CNTL2_GIOC_IN                                       MAKE_64BIT_MASK(0, 16)   // Pad level, 0 while the receiver is disabled (ati-gpio)
#define W218X_GPIOC_CNTL2_GIOC_IN_SHIFT                                 0
#define W218X_GPIOC_CNTL2_UNK16                                         MAKE_64BIT_MASK(16, 2)   // Writable, reset 0x0
#define W218X_GPIOC_CNTL2_UNK16_SHIFT                                   16
#define W218X_GPIOC_CNTL2_GIOC_SP                                       MAKE_64BIT_MASK(18, 4)   // Drive strength, the firmware writes 0xF; no effect on the level that a program can read
#define W218X_GPIOC_CNTL2_GIOC_SP_SHIFT                                 18
#define W218X_GPIOC_CNTL2_UNK22                                         MAKE_64BIT_MASK(22, 4)   // Writable, reset 0x0
#define W218X_GPIOC_CNTL2_UNK22_SHIFT                                   22
#define W218X_GPIOC_CNTL2_UNK26                                         MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_GPIOC_CNTL2_UNK26_SHIFT                                   26

/* Camera interface clock and pads (ati_update_camera_clock, OEM AhiCameraParms_t) */
#define W218X_CAMERA_CNTL                                               0x083C
#define W218X_CAMERA_CNTL_UNK0                                          MAKE_64BIT_MASK(0, 2)    // Writable, reset 0x0; no effect on the capture and on I2C
#define W218X_CAMERA_CNTL_UNK0_SHIFT                                    0
#define W218X_CAMERA_CNTL_UNK2                                          BIT(2)                   // While 1 the I2C bus is dead and the capture still runs
#define W218X_CAMERA_CNTL_UNK2_SHIFT                                    2
#define W218X_CAMERA_CNTL_UNK3                                          BIT(3)                   // Writable, reset 0; no effect on the capture and on I2C
#define W218X_CAMERA_CNTL_UNK3_SHIFT                                    3
#define W218X_CAMERA_CNTL_VIPCLKO_OE                                    BIT(4)                   // Drive the VIPCLKO pad; VIPCLKO also needs VCLK_CNTL.VIPCLKO_EN (ati-i2c); set while the camera is open
#define W218X_CAMERA_CNTL_VIPCLKO_OE_SHIFT                              4
#define W218X_CAMERA_CNTL_CAMERA_PD                                     BIT(5)                   // OEM cameraPd
#define W218X_CAMERA_CNTL_CAMERA_PD_SHIFT                               5
#define W218X_CAMERA_CNTL_CAMERA_SRP                                    BIT(6)                   // OEM cameraSrp
#define W218X_CAMERA_CNTL_CAMERA_SRP_SHIFT                              6
#define W218X_CAMERA_CNTL_CAMERA_SRN                                    BIT(7)                   // OEM cameraSrn
#define W218X_CAMERA_CNTL_CAMERA_SRN_SHIFT                              7
#define W218X_CAMERA_CNTL_CAMERA_SP                                     MAKE_64BIT_MASK(8, 4)    // OEM cameraSp
#define W218X_CAMERA_CNTL_CAMERA_SP_SHIFT                               8
#define W218X_CAMERA_CNTL_CAMERA_SN                                     MAKE_64BIT_MASK(12, 4)   // OEM cameraSn
#define W218X_CAMERA_CNTL_CAMERA_SN_SHIFT                               12
#define W218X_CAMERA_CNTL_UNK16                                         BIT(16)                  // Set while the camera is open
#define W218X_CAMERA_CNTL_UNK16_SHIFT                                   16
#define W218X_CAMERA_CNTL_UNK17                                         BIT(17)                  // Writable, reset 0
#define W218X_CAMERA_CNTL_UNK17_SHIFT                                   17
#define W218X_CAMERA_CNTL_UNK18                                         MAKE_64BIT_MASK(18, 14)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CAMERA_CNTL_UNK18_SHIFT                                   18

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x00000003 */
#define W218X_MMREG_840                                                 0x0840

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_844                                                 0x0844

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_848                                                 0x0848

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0xFF0F03FF */
#define W218X_MMREG_84C                                                 0x084C

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x07FFFFFF */
#define W218X_MMREG_850                                                 0x0850

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x00FFFFFF */
#define W218X_MMREG_854                                                 0x0854

/* Camera flash start; reads 0 (ati-flash) */
#define W218X_FLASH_START                                               0x0858
#define W218X_FLASH_START_START                                         BIT(0)                   // A change from 0 to 1 applies FLASH_CNTL.SINGLE and makes a one-frame capture wait for the pulse; with 0 the enabled outputs flash every 2 frames of a capture; FLASH_CNTL.FLASH_RESET stops the sequence
#define W218X_FLASH_START_START_SHIFT                                   0

/* Camera flash controller (W2294 TRM section 3 flash control: VSYNC or FLASH_IN trigger, preflash and mainflash delays, pulse counts, frames to capture; FLASH_OUT on GPIO17, GPIO18 or GPIO3); OEM flashGpioPin, flashPinPolarity */
#define W218X_FLASH_CNTL                                                0x085C
#define W218X_FLASH_CNTL_FLASH_IN_TRIGGER                               BIT(0)                   // Trigger from FLASH_IN on GPIO19 instead of the camera VSYNC; the first edge gives the preflash, the second one the main flash (ati-flash)
#define W218X_FLASH_CNTL_FLASH_IN_TRIGGER_SHIFT                         0
#define W218X_FLASH_CNTL_PREFLASH_EN                                    BIT(1)                   // Preflash before the main flash (ati-flash)
#define W218X_FLASH_CNTL_PREFLASH_EN_SHIFT                              1
#define W218X_FLASH_CNTL_SINGLE                                         BIT(2)                   // Flash once per start; without it the sequence repeats until FLASH_RESET (ati-flash); set at init
#define W218X_FLASH_CNTL_SINGLE_SHIFT                                   2
#define W218X_FLASH_CNTL_FLASH_IN_FALLING                               BIT(3)                   // FLASH_IN triggers on the falling edge (ati-flash)
#define W218X_FLASH_CNTL_FLASH_IN_FALLING_SHIFT                         3
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN                            BIT(4)                   // Flash on GPIO17; needs its GIO2_OE (ati-flash)
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO17_EN_SHIFT                      4
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO17_POL                           BIT(5)                   // Active low
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO17_POL_SHIFT                     5
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN                            BIT(6)                   // Flash on GPIO18; needs its GIO2_OE (ati-flash)
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO18_EN_SHIFT                      6
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO18_POL                           BIT(7)                   // Active low
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO18_POL_SHIFT                     7
#define W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH                   MAKE_64BIT_MASK(8, 8)    // Main flash N + 1 frames after the preflash (ati-flash); AHI redEyeSkipFrame
#define W218X_FLASH_CNTL_FRAMES_PREFLASH_TO_MAINFLASH_SHIFT             8
#define W218X_FLASH_CNTL_UNK16                                          MAKE_64BIT_MASK(16, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_FLASH_CNTL_UNK16_SHIFT                                    16
#define W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE                        MAKE_64BIT_MASK(24, 4)   // One-frame capture N + 1 frames after the main flash (ati-flash); AHI flashSkipFrame
#define W218X_FLASH_CNTL_FRAMES_FLASH_TO_CAPTURE_SHIFT                  24
#define W218X_FLASH_CNTL_UNK28                                          BIT(28)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_FLASH_CNTL_UNK28_SHIFT                                    28
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN                             BIT(29)                  // Flash on GPIO3; needs its GIO_OE (ati-flash)
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO3_EN_SHIFT                       29
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO3_POL                            BIT(30)                  // Active low
#define W218X_FLASH_CNTL_FLASH_OUT_GPIO3_POL_SHIFT                      30
#define W218X_FLASH_CNTL_FLASH_RESET                                    BIT(31)                  // Holds the flash controller in reset (W2294 TRM); set at init and after flash off, cleared before capture
#define W218X_FLASH_CNTL_FLASH_RESET_SHIFT                              31

/* Camera flash time base */
#define W218X_FLASH_TICK                                                0x0860
#define W218X_FLASH_TICK_TICK_DIV                                       MAKE_64BIT_MASK(0, 16)   // VCLK periods per tick (ati-flash); the firmware writes VIPCLK in kHz for a 1 ms tick
#define W218X_FLASH_TICK_TICK_DIV_SHIFT                                 0

/* Preflash (red-eye) pulse timing in ticks (ati-flash) */
#define W218X_PREFLASH_PULSE                                            0x0864
#define W218X_PREFLASH_PULSE_PULSE_PAUSE                                MAKE_64BIT_MASK(0, 16)   // Pause between pulses, AHI redEyePulseDelay
#define W218X_PREFLASH_PULSE_PULSE_PAUSE_SHIFT                          0
#define W218X_PREFLASH_PULSE_PULSE_WIDTH                                MAKE_64BIT_MASK(16, 16)  // AHI redEyePulseWidth
#define W218X_PREFLASH_PULSE_PULSE_WIDTH_SHIFT                          16

/* Main flash pulse timing in ticks (ati-flash) */
#define W218X_FLASH_PULSE                                               0x0868
#define W218X_FLASH_PULSE_PULSE_PAUSE                                   MAKE_64BIT_MASK(0, 16)   // Pause between pulses; the firmware writes 0 and reads flashPulseDelay back from here although it writes it to 0x86C
#define W218X_FLASH_PULSE_PULSE_PAUSE_SHIFT                             0
#define W218X_FLASH_PULSE_PULSE_WIDTH                                   MAKE_64BIT_MASK(16, 16)  // AHI flashPulseWidth
#define W218X_FLASH_PULSE_PULSE_WIDTH_SHIFT                             16

/* Delays from the trigger in ticks (ati-flash) */
#define W218X_FLASH_DELAY                                               0x086C
#define W218X_FLASH_DELAY_PREFLASH_DELAY                                MAKE_64BIT_MASK(0, 16)   // Written 0 by the firmware
#define W218X_FLASH_DELAY_PREFLASH_DELAY_SHIFT                          0
#define W218X_FLASH_DELAY_FLASH_DELAY                                   MAKE_64BIT_MASK(16, 16)  // AHI flashPulseDelay
#define W218X_FLASH_DELAY_FLASH_DELAY_SHIFT                             16

/* Camera flash pulse counts (ati-flash) */
#define W218X_FLASH_PULSE_COUNT                                         0x0870
#define W218X_FLASH_PULSE_COUNT_PREFLASH_PULSES                         MAKE_64BIT_MASK(0, 8)    // AHI redEyePulseCount, at most 15; read back plus 1
#define W218X_FLASH_PULSE_COUNT_PREFLASH_PULSES_SHIFT                   0
#define W218X_FLASH_PULSE_COUNT_FLASH_PULSES                            MAKE_64BIT_MASK(8, 8)    // 0 gives no main flash; the firmware writes 1
#define W218X_FLASH_PULSE_COUNT_FLASH_PULSES_SHIFT                      8

/* Control of a 16-word table in the camera port; no field fills the table during a capture (ati-vip-window) */
#define W218X_MMREG_878                                                 0x0878
#define W218X_MMREG_878_UNK0                                            MAKE_64BIT_MASK(0, 2)    // Writable
#define W218X_MMREG_878_UNK0_SHIFT                                      0
#define W218X_MMREG_878_UNK2                                            MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros
#define W218X_MMREG_878_UNK2_SHIFT                                      2
#define W218X_MMREG_878_INDEX_RESET                                     BIT(4)                   // A change from 0 to 1 clears MMREG_888.INDEX
#define W218X_MMREG_878_INDEX_RESET_SHIFT                               4
#define W218X_MMREG_878_UNK5                                            MAKE_64BIT_MASK(5, 3)    // Reads 0 after writing ones or zeros
#define W218X_MMREG_878_UNK5_SHIFT                                      5
#define W218X_MMREG_878_UNK8                                            MAKE_64BIT_MASK(8, 6)    // Writable
#define W218X_MMREG_878_UNK8_SHIFT                                      8
#define W218X_MMREG_878_UNK14                                           MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_878_UNK14_SHIFT                                     14
#define W218X_MMREG_878_UNK16                                           MAKE_64BIT_MASK(16, 8)   // Writable
#define W218X_MMREG_878_UNK16_SHIFT                                     16
#define W218X_MMREG_878_UNK24                                           MAKE_64BIT_MASK(24, 7)   // Reads 0 after writing ones or zeros
#define W218X_MMREG_878_UNK24_SHIFT                                     24
#define W218X_MMREG_878_UNK31                                           BIT(31)                  // Writable
#define W218X_MMREG_878_UNK31_SHIFT                                     31

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x07FF07FF */
#define W218X_MMREG_87C                                                 0x087C

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x07FF07FF */
#define W218X_MMREG_880                                                 0x0880

/* Data port of the table of MMREG_878; every read moves MMREG_888.INDEX on (ati-vip-window) */
#define W218X_MMREG_884                                                 0x0884

/* Position of the table of MMREG_878, read only */
#define W218X_MMREG_888                                                 0x0888
#define W218X_MMREG_888_UNK0                                            MAKE_64BIT_MASK(0, 24)   // Reads 0
#define W218X_MMREG_888_UNK0_SHIFT                                      0
#define W218X_MMREG_888_INDEX                                           MAKE_64BIT_MASK(24, 4)   // Next word that MMREG_884 reads; a read moves it on and it wraps at 16
#define W218X_MMREG_888_INDEX_SHIFT                                     24
#define W218X_MMREG_888_UNK28                                           MAKE_64BIT_MASK(28, 4)   // Reads 0
#define W218X_MMREG_888_UNK28_SHIFT                                     28

/* Function unknown. No effect on the captured picture. Reads 0x00000000 after power-up, writable bits 0x0FFFFFFF */
#define W218X_MMREG_88C                                                 0x088C

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x0000FFFF */
#define W218X_MMREG_890                                                 0x0890

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_894                                                 0x0894

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_898                                                 0x0898

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_89C                                                 0x089C

/* SD pad drive strength (srmiodrv SetIODrvSDCClck/Cmd/Dq); same layout as Marvin */
#define W218X_SD_IO_CNTL                                                0x0908
#define W218X_SD_IO_CNTL_SDCCLK_SRP                                     BIT(0)                   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCLK_SRP_SHIFT                               0
#define W218X_SD_IO_CNTL_SDCCLK_SRN                                     BIT(1)                   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCLK_SRN_SHIFT                               1
#define W218X_SD_IO_CNTL_SDCCLK_SP                                      MAKE_64BIT_MASK(2, 4)    // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCLK_SP_SHIFT                                2
#define W218X_SD_IO_CNTL_SDCCLK_SN                                      MAKE_64BIT_MASK(6, 4)    // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCLK_SN_SHIFT                                6
#define W218X_SD_IO_CNTL_SDCCMD_SRP                                     BIT(10)                  // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCMD_SRP_SHIFT                               10
#define W218X_SD_IO_CNTL_SDCCMD_SRN                                     BIT(11)                  // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCMD_SRN_SHIFT                               11
#define W218X_SD_IO_CNTL_SDCCMD_SP                                      MAKE_64BIT_MASK(12, 4)   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCMD_SP_SHIFT                                12
#define W218X_SD_IO_CNTL_SDCCMD_SN                                      MAKE_64BIT_MASK(16, 4)   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCCMD_SN_SHIFT                                16
#define W218X_SD_IO_CNTL_SDCDQ_SRP                                      BIT(20)                  // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCDQ_SRP_SHIFT                                20
#define W218X_SD_IO_CNTL_SDCDQ_SRN                                      BIT(21)                  // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCDQ_SRN_SHIFT                                21
#define W218X_SD_IO_CNTL_SDCDQ_SP                                       MAKE_64BIT_MASK(22, 4)   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCDQ_SP_SHIFT                                 22
#define W218X_SD_IO_CNTL_SDCDQ_SN                                       MAKE_64BIT_MASK(26, 4)   // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_SDCDQ_SN_SHIFT                                 26
#define W218X_SD_IO_CNTL_DIS_IO_AFTER_C0DAT3_DETECTION                  BIT(30)                  // Marvin map; writable on the W2182
#define W218X_SD_IO_CNTL_DIS_IO_AFTER_C0DAT3_DETECTION_SHIFT            30
#define W218X_SD_IO_CNTL_UNK31                                          BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_IO_CNTL_UNK31_SHIFT                                    31

/* SD core debug; Marvin map, bits 0 and 23 act as named there */
#define W218X_SD_DEBUG                                                  0x090C
#define W218X_SD_DEBUG_BYPASS_CORE                                      BIT(0)                   // Commands never end (ati-sd)
#define W218X_SD_DEBUG_BYPASS_CORE_SHIFT                                0
#define W218X_SD_DEBUG_UNK1                                             MAKE_64BIT_MASK(1, 22)   // Writable
#define W218X_SD_DEBUG_UNK1_SHIFT                                       1
#define W218X_SD_DEBUG_DIS_CDpin_DETECTION                              BIT(23)                  // SD_STATUS does not report the CD pin; INFO1 of the core still does (ati-sd)
#define W218X_SD_DEBUG_DIS_CDpin_DETECTION_SHIFT                        23
#define W218X_SD_DEBUG_DIS_CD_TO_CNTL_IO                                BIT(24)                  // Inverts CARD_DETECTED_TO_SDC0CD_PIN and clears WRITE_PROT_CARD_0 (ati-sd)
#define W218X_SD_DEBUG_DIS_CD_TO_CNTL_IO_SHIFT                          24
#define W218X_SD_DEBUG_UNK25                                            BIT(25)                  // Writable
#define W218X_SD_DEBUG_UNK25_SHIFT                                      25
#define W218X_SD_DEBUG_UNK26                                            MAKE_64BIT_MASK(26, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_DEBUG_UNK26_SHIFT                                      26
#define W218X_SD_DEBUG_UNK28                                            MAKE_64BIT_MASK(28, 4)   // Writable
#define W218X_SD_DEBUG_UNK28_SHIFT                                      28

/* SD status; the 0x900 block is the Marvin SD block; not referenced by the firmware */
#define W218X_SD_STATUS                                                 0x0910
#define W218X_SD_STATUS_WRITE_PROT_CARD_0                               BIT(0)                   // 1 while the WP pin is high (ati-sd)
#define W218X_SD_STATUS_WRITE_PROT_CARD_0_SHIFT                         0
#define W218X_SD_STATUS_UNK1                                            BIT(1)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_STATUS_UNK1_SHIFT                                      1
#define W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN                     BIT(2)                   // 1 while the CD pin is low (ati-sd)
#define W218X_SD_STATUS_CARD_DETECTED_TO_SDC0CD_PIN_SHIFT               2
#define W218X_SD_STATUS_UNK3                                            BIT(3)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_STATUS_UNK3_SHIFT                                      3
#define W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN                   BIT(4)                   // 1 after DAT3 was high for 129 to 295 ms, a delay that drifts smoothly and does not follow SCLK; WP then reads low; a low CD clears it (ati-sd)
#define W218X_SD_STATUS_CARD_DETECTED_TO_SDC0DAT3_PIN_SHIFT             4
#define W218X_SD_STATUS_UNK5                                            BIT(5)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_STATUS_UNK5_SHIFT                                      5
#define W218X_SD_STATUS_ERR_BE_INVALID                                  BIT(6)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_SD_STATUS_ERR_BE_INVALID_SHIFT                            6
#define W218X_SD_STATUS_SD_STATUS_SPARE                                 MAKE_64BIT_MASK(7, 3)    // Bit 0 reads 1 from the power-up until CLR_W (ati-sd)
#define W218X_SD_STATUS_SD_STATUS_SPARE_SHIFT                           7
#define W218X_SD_STATUS_CLR_W                                           BIT(10)                  // Clears SD_STATUS_SPARE (ati-sd)
#define W218X_SD_STATUS_CLR_W_SHIFT                                     10
#define W218X_SD_STATUS_UNK11                                           MAKE_64BIT_MASK(11, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_STATUS_UNK11_SHIFT                                     11
#define W218X_SD_STATUS_SD_DISABLE                                      BIT(15)                  // Turn the SD core off, reset 1; its window reads a constant (ati-sd)
#define W218X_SD_STATUS_SD_DISABLE_SHIFT                                15
#define W218X_SD_STATUS_EN_FAST_CORE_OP                                 BIT(16)                  // Marvin map; writable on the W2182
#define W218X_SD_STATUS_EN_FAST_CORE_OP_SHIFT                           16
#define W218X_SD_STATUS_FAST_CORE_WR_LATENCY                            BIT(17)                  // Marvin map; writable on the W2182
#define W218X_SD_STATUS_FAST_CORE_WR_LATENCY_SHIFT                      17
#define W218X_SD_STATUS_UNK18                                           MAKE_64BIT_MASK(18, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SD_STATUS_UNK18_SHIFT                                     18
#define W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE                           BIT(20)                  // An access past the first 0x200 bytes of the core; CLR_W does not clear it (ati-sd)
#define W218X_SD_STATUS_ERR_ADDR_OUT_OF_RANGE_SHIFT                     20
#define W218X_SD_STATUS_INV_CLKIN                                       BIT(21)                  // Marvin map; writable on the W2182
#define W218X_SD_STATUS_INV_CLKIN_SHIFT                                 21
#define W218X_SD_STATUS_DLY_CLKIN                                       BIT(22)                  // Marvin map; writable on the W2182
#define W218X_SD_STATUS_DLY_CLKIN_SHIFT                                 22
#define W218X_SD_STATUS_MEM_EN_SEL                                      MAKE_64BIT_MASK(23, 2)   // Marvin map; writable on the W2182
#define W218X_SD_STATUS_MEM_EN_SEL_SHIFT                                23
#define W218X_SD_STATUS_EN_DIV3_SDCLK                                   BIT(25)                  // The core clock is SCLK / 3, whatever CLK_CTRL.DIV is (ati-sd)
#define W218X_SD_STATUS_EN_DIV3_SDCLK_SHIFT                             25
#define W218X_SD_STATUS_EN_DIV1_SDCLK                                   BIT(26)                  // The core clock is SCLK, whatever CLK_CTRL.DIV is; wins over EN_DIV3_SDCLK (ati-sd)
#define W218X_SD_STATUS_EN_DIV1_SDCLK_SHIFT                             26
#define W218X_SD_STATUS_SD_SPARE_WRITE                                  MAKE_64BIT_MASK(27, 3)   // Marvin map; writable on the W2182
#define W218X_SD_STATUS_SD_SPARE_WRITE_SHIFT                            27
#define W218X_SD_STATUS_SD_CORE_PWR                                     MAKE_64BIT_MASK(30, 2)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SD_STATUS_SD_CORE_PWR_SHIFT                               30

/* Pulls of the SD pins; not referenced by host firmware; reset 0x920F0 */
#define W218X_MMREG_914                                                 0x0914
#define W218X_MMREG_914_DAT0_PULL_DOWN0                                 BIT(0)                   // DAT0 is low while this and DAT0_PULL_DOWN4 are set and DAT0_PULL_UP is clear (ati-sd)
#define W218X_MMREG_914_DAT0_PULL_DOWN0_SHIFT                           0
#define W218X_MMREG_914_UNK1                                            MAKE_64BIT_MASK(1, 2)    // No effect on CD, WP, DAT0, DAT3 and CMD
#define W218X_MMREG_914_UNK1_SHIFT                                      1
#define W218X_MMREG_914_DAT3_KEEP                                       BIT(3)                   // With DAT3_PULL_DOWN clear: 0 pulls DAT3 up, 1 keeps its last level (ati-sd)
#define W218X_MMREG_914_DAT3_KEEP_SHIFT                                 3
#define W218X_MMREG_914_DAT0_PULL_DOWN4                                 BIT(4)                   // See DAT0_PULL_DOWN0 (ati-sd)
#define W218X_MMREG_914_DAT0_PULL_DOWN4_SHIFT                           4
#define W218X_MMREG_914_UNK5                                            MAKE_64BIT_MASK(5, 2)    // No effect on CD, WP, DAT0, DAT3 and CMD
#define W218X_MMREG_914_UNK5_SHIFT                                      5
#define W218X_MMREG_914_DAT3_PULL_DOWN                                  BIT(7)                   // DAT3 is low (ati-sd)
#define W218X_MMREG_914_DAT3_PULL_DOWN_SHIFT                            7
#define W218X_MMREG_914_DAT0_PULL_UP                                    BIT(8)                   // DAT0 is high while set and both pull-down bits are clear (ati-sd)
#define W218X_MMREG_914_DAT0_PULL_UP_SHIFT                              8
#define W218X_MMREG_914_UNK9                                            MAKE_64BIT_MASK(9, 3)    // No effect on CD, WP, DAT0, DAT3 and CMD
#define W218X_MMREG_914_UNK9_SHIFT                                      9
#define W218X_MMREG_914_CMD_PULL_DOWN                                   MAKE_64BIT_MASK(12, 2)   // CMD is low with 3 and CMD_PULL_UP clear (ati-sd)
#define W218X_MMREG_914_CMD_PULL_DOWN_SHIFT                             12
#define W218X_MMREG_914_CMD_PULL_UP                                     BIT(14)                  // CMD is high while set and CMD_PULL_DOWN is not 3 (ati-sd)
#define W218X_MMREG_914_CMD_PULL_UP_SHIFT                               14
#define W218X_MMREG_914_UNK15                                           MAKE_64BIT_MASK(15, 3)   // No effect on CD, WP, DAT0, DAT3 and CMD
#define W218X_MMREG_914_UNK15_SHIFT                                     15
#define W218X_MMREG_914_CD_WP_PULL                                      MAKE_64BIT_MASK(18, 2)   // Pull of CD and WP (ati-sd)
#define W218X_MMREG_914_CD_WP_PULL_SHIFT                                18
#define W218X_MMREG_914_CD_WP_PULL_UP                                   0x0
#define W218X_MMREG_914_CD_WP_PULL_KEEP_1                               0x40000
#define W218X_MMREG_914_CD_WP_PULL_KEEP_2                               0x80000
#define W218X_MMREG_914_CD_WP_PULL_DOWN                                 0xC0000
#define W218X_MMREG_914_UNK20                                           BIT(20)                  // No effect on CD, WP, DAT0, DAT3 and CMD
#define W218X_MMREG_914_UNK20_SHIFT                                     20
#define W218X_MMREG_914_UNK21                                           MAKE_64BIT_MASK(21, 11)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_914_UNK21_SHIFT                                     21

/* Media DSP power (ASIC_ACTION_PWRMGT_VCOD_PWR_SET): two enables, each sets a pair of bits; it reads 0 after writing 0x01010101 and DSP loads from 0x9FFE0000 still never complete */
#define W218X_VCOD_PWR_CNTL                                             0x0A54
#define W218X_VCOD_PWR_CNTL_ENABLE0                                     BIT(0)                   // Reads 0; the media DSPs start and run alike with 0 and 1
#define W218X_VCOD_PWR_CNTL_ENABLE0_SHIFT                               0
#define W218X_VCOD_PWR_CNTL_ENABLE0_B                                   BIT(8)                   // Reads 0; the media DSPs start and run alike with 0 and 1
#define W218X_VCOD_PWR_CNTL_ENABLE0_B_SHIFT                             8
#define W218X_VCOD_PWR_CNTL_ENABLE1_B                                   BIT(16)                  // Reads 0; the media DSPs start and run alike with 0 and 1
#define W218X_VCOD_PWR_CNTL_ENABLE1_B_SHIFT                             16
#define W218X_VCOD_PWR_CNTL_ENABLE1                                     BIT(24)                  // Reads 0; the media DSPs start and run alike with 0 and 1
#define W218X_VCOD_PWR_CNTL_ENABLE1_SHIFT                               24

/* Zero runs of the next four coefficients; reads return JM_CONTROL (ati-motion-compensation) */
#define W218X_IDCT_RUNS                                                 0x0C00
#define W218X_IDCT_RUNS_RUNS_3                                          MAKE_64BIT_MASK(0, 8)    // Zero coefficients before level 3; 0xFF ends the block
#define W218X_IDCT_RUNS_RUNS_3_SHIFT                                    0
#define W218X_IDCT_RUNS_RUNS_2                                          MAKE_64BIT_MASK(8, 8)    // Zero coefficients before level 2; 0xFF ends the block
#define W218X_IDCT_RUNS_RUNS_2_SHIFT                                    8
#define W218X_IDCT_RUNS_RUNS_1                                          MAKE_64BIT_MASK(16, 8)   // Zero coefficients before level 1; 0xFF ends the block
#define W218X_IDCT_RUNS_RUNS_1_SHIFT                                    16
#define W218X_IDCT_RUNS_RUNS_0                                          MAKE_64BIT_MASK(24, 8)   // Zero coefficients before level 0; 0xFF ends the block, no levels follow when all four end it
#define W218X_IDCT_RUNS_RUNS_0_SHIFT                                    24

/* Levels of the last runs, two writes: levels 0 and 1, then 2 and 3 (ati-motion-compensation) */
#define W218X_IDCT_LEVELS                                               0x0C04
#define W218X_IDCT_LEVELS_LEVEL_HI                                      MAKE_64BIT_MASK(0, 16)   // Signed level 1 or 3
#define W218X_IDCT_LEVELS_LEVEL_HI_SHIFT                                0
#define W218X_IDCT_LEVELS_LEVEL_LO                                      MAKE_64BIT_MASK(16, 16)  // Signed level 0 or 2
#define W218X_IDCT_LEVELS_LEVEL_LO_SHIFT                                16

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C08                                                 0x0C08
#define W218X_MMREG_C08_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C08_JM_CONTROL_SHIFT                                0

/* JPEG codec control */
#define W218X_JM_CONTROL                                                0x0C10
#define W218X_JM_CONTROL_JM_SOFT_RESET                                  BIT(0)                   // Hold the codec in reset
#define W218X_JM_CONTROL_JM_SOFT_RESET_SHIFT                            0
#define W218X_JM_CONTROL_JM_CTL_MODE                                    MAKE_64BIT_MASK(1, 3)    // Mode: 1 encode, 2 YUV scaling (ati-vip)
#define W218X_JM_CONTROL_JM_CTL_MODE_SHIFT                              1
#define W218X_JM_CONTROL_JM_CTL_MODE_IDCT                               0x0
#define W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE                        0x2
#define W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW                       0x4
#define W218X_JM_CONTROL_JM_CTL_MODE_MPEG_ENCODE                        0x6
#define W218X_JM_CONTROL_JM_CTL_MODE_MPEG_DIFF_ENCODE                   0x8
#define W218X_JM_CONTROL_JM_CTL_MODE_JPEG_ENCODE_DC                     0xA
#define W218X_JM_CONTROL_JM_CTL_INPUT_FMT                               MAKE_64BIT_MASK(4, 2)    // YUV input format
#define W218X_JM_CONTROL_JM_CTL_INPUT_FMT_SHIFT                         4
#define W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV420                        0x0
#define W218X_JM_CONTROL_JM_CTL_INPUT_FMT_YUV422                        0x10
#define W218X_JM_CONTROL_JM_CTL_FMT_CONV                                MAKE_64BIT_MASK(6, 2)    // Output format
#define W218X_JM_CONTROL_JM_CTL_FMT_CONV_SHIFT                          6
#define W218X_JM_CONTROL_JM_CTL_FMT_CONV_YUV420                         0x40
#define W218X_JM_CONTROL_JM_DECODE_SCALE                                MAKE_64BIT_MASK(8, 2)    // Mode 2 output scale 1/2^n; 1/1 copies the planes exactly (ati-vip)
#define W218X_JM_CONTROL_JM_DECODE_SCALE_SHIFT                          8
#define W218X_JM_CONTROL_JM_CTL_RESTART_FREQ                            MAKE_64BIT_MASK(10, 3)   // Restart marker every 4 * n MCUs, 0 for none (ati-image-path-encoder)
#define W218X_JM_CONTROL_JM_CTL_RESTART_FREQ_SHIFT                      10
#define W218X_JM_CONTROL_JM_CTL_ENABLE_EOI                              BIT(13)                  // End the stream with FF D9 (ati-image-path-encoder)
#define W218X_JM_CONTROL_JM_CTL_ENABLE_EOI_SHIFT                        13
#define W218X_JM_CONTROL_JM_QTABLE_SELECT                               MAKE_64BIT_MASK(14, 2)   // Table that JM_QTABLE writes fill: 0 luma, 1 chroma (ati-vip)
#define W218X_JM_CONTROL_JM_QTABLE_SELECT_SHIFT                         14
#define W218X_JM_CONTROL_JM_CTL_WR_WMK                                  MAKE_64BIT_MASK(16, 4)   // Preview works with 0 to 8, the encoder with 0 to 3 and 8; other values damage the image or stop the path (ati-image-path-control)
#define W218X_JM_CONTROL_JM_CTL_WR_WMK_SHIFT                            16
#define W218X_JM_CONTROL_JM_CTL_RD_WMK                                  MAKE_64BIT_MASK(20, 4)   // No value changes the image (ati-image-path-control)
#define W218X_JM_CONTROL_JM_CTL_RD_WMK_SHIFT                            20
#define W218X_JM_CONTROL_JM_CTL_BIGENDIAN                               BIT(24)                  // Swap the bytes of every stream word (ati-image-path-encoder)
#define W218X_JM_CONTROL_JM_CTL_BIGENDIAN_SHIFT                         24
#define W218X_JM_CONTROL_JM_CTL_AUTO_MS_EN                              BIT(25)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_JM_CONTROL_JM_CTL_AUTO_MS_EN_SHIFT                        25
#define W218X_JM_CONTROL_UNK26                                          MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_JM_CONTROL_UNK26_SHIFT                                    26

/* JPEG quantizer table, four reciprocals per write */
#define W218X_JM_QTABLE                                                 0x0C14
#define W218X_JM_QTABLE_JM_QT_VALUE3                                    MAKE_64BIT_MASK(0, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_JM_QTABLE_JM_QT_VALUE3_SHIFT                              0
#define W218X_JM_QTABLE_JM_QT_VALUE2                                    MAKE_64BIT_MASK(8, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_JM_QTABLE_JM_QT_VALUE2_SHIFT                              8
#define W218X_JM_QTABLE_JM_QT_VALUE1                                    MAKE_64BIT_MASK(16, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_JM_QTABLE_JM_QT_VALUE1_SHIFT                              16
#define W218X_JM_QTABLE_JM_QT_VALUE0                                    MAKE_64BIT_MASK(24, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_JM_QTABLE_JM_QT_VALUE0_SHIFT                              24

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C18                                                 0x0C18
#define W218X_MMREG_C18_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C18_JM_CONTROL_SHIFT                                0

/* JPEG image size and output type */
#define W218X_JM_IMAGE_CNTRL                                            0x0C1C
#define W218X_JM_IMAGE_CNTRL_HEIGHT                                     MAKE_64BIT_MASK(0, 12)   // Image height (ati-vip)
#define W218X_JM_IMAGE_CNTRL_HEIGHT_SHIFT                               0
#define W218X_JM_IMAGE_CNTRL_UNK12                                      MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_JM_IMAGE_CNTRL_UNK12_SHIFT                                12
#define W218X_JM_IMAGE_CNTRL_WIDTH                                      MAKE_64BIT_MASK(16, 12)  // Image width (ati-vip)
#define W218X_JM_IMAGE_CNTRL_WIDTH_SHIFT                                16
#define W218X_JM_IMAGE_CNTRL_UNK28                                      MAKE_64BIT_MASK(28, 3)   // Writable, reset 0x0
#define W218X_JM_IMAGE_CNTRL_UNK28_SHIFT                                28
#define W218X_JM_IMAGE_CNTRL_UNK31                                      BIT(31)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_JM_IMAGE_CNTRL_UNK31_SHIFT                                31

/* JPEG output word count */
#define W218X_JM_JPEG_CNT                                               0x0C20
#define W218X_JM_JPEG_CNT_JM_JPEG_CNT                                   MAKE_64BIT_MASK(0, 20)   // Words of the stream; grows during the image, JM_SOFT_RESET does not clear it (ati-image-path-control)
#define W218X_JM_JPEG_CNT_JM_JPEG_CNT_SHIFT                             0
#define W218X_JM_JPEG_CNT_UNK20                                         MAKE_64BIT_MASK(20, 12)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_JM_JPEG_CNT_UNK20_SHIFT                                   20

/* JPEG output options */
#define W218X_JM_OUTPUT_CNTL                                            0x0C24
#define W218X_JM_OUTPUT_CNTL_UNK0                                       BIT(0)                   // Writable, reset 0
#define W218X_JM_OUTPUT_CNTL_UNK0_SHIFT                                 0
#define W218X_JM_OUTPUT_CNTL_NV12                                       BIT(1)                   // Semi-planar NV12 output (ati_jpeg_set_output_format)
#define W218X_JM_OUTPUT_CNTL_NV12_SHIFT                                 1
#define W218X_JM_OUTPUT_CNTL_UNK2                                       MAKE_64BIT_MASK(2, 30)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_JM_OUTPUT_CNTL_UNK2_SHIFT                                 2

/* Digital zoom (ati_dz_set_zoom) */
#define W218X_DZ_CNTL                                                   0x0C28
#define W218X_DZ_CNTL_ZOOM                                              MAKE_64BIT_MASK(0, 4)    // Enlarge n input pixels to 16, 16 stored as 0
#define W218X_DZ_CNTL_ZOOM_SHIFT                                        0
#define W218X_DZ_CNTL_MODE                                              MAKE_64BIT_MASK(4, 2)    // Horizontal filter (ati-image-path-scaler)
#define W218X_DZ_CNTL_MODE_SHIFT                                        4
#define W218X_DZ_CNTL_MODE_REPEAT                                       0x0
#define W218X_DZ_CNTL_MODE_LINEAR                                       0x10
#define W218X_DZ_CNTL_MODE_SHARP_LUMA                                   0x20
#define W218X_DZ_CNTL_MODE_SHARP                                        0x30
#define W218X_DZ_CNTL_V_FILTER                                          BIT(6)                   // Interpolate vertically, otherwise lines repeat
#define W218X_DZ_CNTL_V_FILTER_SHIFT                                    6
#define W218X_DZ_CNTL_UNK7                                              BIT(7)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DZ_CNTL_UNK7_SHIFT                                        7
#define W218X_DZ_CNTL_ENABLE                                            BIT(8)                   // Pass the data of channel 2 through the zoom; with the wrong DZ_CHANNEL_SELECT the output goes idle without a finished image or never completes (ati-image-path-buffers)
#define W218X_DZ_CNTL_ENABLE_SHIFT                                      8
#define W218X_DZ_CNTL_UNK9                                              MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DZ_CNTL_UNK9_SHIFT                                        9

/* Function unknown; the firmware writes 0x2A15 to bits 13:8 and 5:0 when it opens the JPEG codec; no effect on preview, encoder, coefficients and IDCT */
#define W218X_MMREG_C2C                                                 0x0C2C
#define W218X_MMREG_C2C_UNK0                                            MAKE_64BIT_MASK(0, 6)    // From JPEG property 0x40000C02, default 0x15
#define W218X_MMREG_C2C_UNK0_SHIFT                                      0
#define W218X_MMREG_C2C_UNK6                                            MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_C2C_UNK6_SHIFT                                      6
#define W218X_MMREG_C2C_UNK8                                            MAKE_64BIT_MASK(8, 6)    // From JPEG property 0x40000C02, default 0x2A
#define W218X_MMREG_C2C_UNK8_SHIFT                                      8
#define W218X_MMREG_C2C_UNK14                                           MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_C2C_UNK14_SHIFT                                     14

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF; no effect on preview, encoder, coefficients and IDCT */
#define W218X_MMREG_C30                                                 0x0C30

/* Performance counter of the IDCT */
#define W218X_IDCT_PERF                                                 0x0C38
#define W218X_IDCT_PERF_COUNT                                           MAKE_64BIT_MASK(0, 21)   // Counts with COUNT_EN; stays 0 with the types 3 to 7 (ati-motion-compensation)
#define W218X_IDCT_PERF_COUNT_SHIFT                                     0
#define W218X_IDCT_PERF_UNK21                                           MAKE_64BIT_MASK(21, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_IDCT_PERF_UNK21_SHIFT                                     21
#define W218X_IDCT_PERF_COUNT_TYPE                                      MAKE_64BIT_MASK(24, 3)   // 0 and 2: every clock, 1: clocks in which the IDCT works on a block or holds one that waits for the 2D engine (ati-motion-compensation)
#define W218X_IDCT_PERF_COUNT_TYPE_SHIFT                                24
#define W218X_IDCT_PERF_COUNT_RESET                                     BIT(27)                  // Clears COUNT
#define W218X_IDCT_PERF_COUNT_RESET_SHIFT                               27
#define W218X_IDCT_PERF_COUNT_EN                                        BIT(28)                  // Run the counter
#define W218X_IDCT_PERF_COUNT_EN_SHIFT                                  28
#define W218X_IDCT_PERF_TRANS                                           BIT(29)                  // Marvin map; no effect on preview, encoder, coefficients and IDCT
#define W218X_IDCT_PERF_TRANS_SHIFT                                     29
#define W218X_IDCT_PERF_DPMEM                                           BIT(30)                  // Marvin map; no effect on preview, encoder, coefficients and IDCT
#define W218X_IDCT_PERF_DPMEM_SHIFT                                     30
#define W218X_IDCT_PERF_BLMIN                                           BIT(31)                  // Blocks with few coefficients take fewer clocks: 25 with the DC level alone instead of 142; the pixels stay the same (ati-motion-compensation)
#define W218X_IDCT_PERF_BLMIN_SHIFT                                     31

/* Control of the IDCT; only bits 7 and 9 read back (ati-motion-compensation) */
#define W218X_IDCT_CONTROL                                              0x0C3C
#define W218X_IDCT_CONTROL_LUMA_RD_FORMAT                               MAKE_64BIT_MASK(0, 2)    // Line order of the four luma blocks
#define W218X_IDCT_CONTROL_LUMA_RD_FORMAT_SHIFT                         0
#define W218X_IDCT_CONTROL_LUMA_RD_FORMAT_FRAME                         0x0
#define W218X_IDCT_CONTROL_LUMA_RD_FORMAT_SPLIT_FIELDS                  0x1
#define W218X_IDCT_CONTROL_LUMA_RD_FORMAT_JOIN_FIELDS                   0x2
#define W218X_IDCT_CONTROL_CHROMA_RD_FORMAT                             MAKE_64BIT_MASK(2, 2)    // Bit 0 puts the even lines of a chroma block before the odd ones, bit 1 has no effect
#define W218X_IDCT_CONTROL_CHROMA_RD_FORMAT_SHIFT                       2
#define W218X_IDCT_CONTROL_SCAN_PATTERN                                 BIT(4)                   // Order of the coefficients: 0 zigzag, 1 alternate vertical scan; with ALT_SCAN_HORIZONTAL the transposed zigzag
#define W218X_IDCT_CONTROL_SCAN_PATTERN_SHIFT                           4
#define W218X_IDCT_CONTROL_INTRA                                        BIT(5)                   // Add 128 to the result of IDCT_ONLY_IFRAME
#define W218X_IDCT_CONTROL_INTRA_SHIFT                                  5
#define W218X_IDCT_CONTROL_UNK6                                         BIT(6)                   // No effect
#define W218X_IDCT_CONTROL_UNK6_SHIFT                                   6
#define W218X_IDCT_CONTROL_DCT_BYPASS                                   BIT(7)                   // 1: the quantizer gets the pixels in place of the DCT coefficients, in every encoder mode; the preview does not change (ati-image-path-control); the IDCT gives the low bytes of the levels column by column
#define W218X_IDCT_CONTROL_DCT_BYPASS_SHIFT                             7
#define W218X_IDCT_CONTROL_SW_RESET                                     BIT(8)                   // Marvin map; no effect on the blocks written after it
#define W218X_IDCT_CONTROL_SW_RESET_SHIFT                               8
#define W218X_IDCT_CONTROL_CONSTREQ                                     BIT(9)                   // Every block is 0; no effect on preview, encoder and coefficients (ati-image-path-control)
#define W218X_IDCT_CONTROL_CONSTREQ_SHIFT                               9
#define W218X_IDCT_CONTROL_UNK10                                        BIT(10)                  // No effect
#define W218X_IDCT_CONTROL_UNK10_SHIFT                                  10
#define W218X_IDCT_CONTROL_ALT_SCAN                                     MAKE_64BIT_MASK(11, 2)   // Order of the coefficients in place of SCAN_PATTERN; 3 is the same as 1
#define W218X_IDCT_CONTROL_ALT_SCAN_SHIFT                               11
#define W218X_IDCT_CONTROL_ALT_SCAN_NONE                                0x0
#define W218X_IDCT_CONTROL_ALT_SCAN_HORIZONTAL                          0x800
#define W218X_IDCT_CONTROL_ALT_SCAN_COLUMNS                             0x1000
#define W218X_IDCT_CONTROL_OUTPUT_MODE                                  MAKE_64BIT_MASK(13, 2)   // Marvin map; no effect on IDCT_ONLY_IFRAME
#define W218X_IDCT_CONTROL_OUTPUT_MODE_SHIFT                            13
#define W218X_IDCT_CONTROL_INTRA_BIAS_DIS                               BIT(15)                  // Marvin map; no effect without INTRA
#define W218X_IDCT_CONTROL_INTRA_BIAS_DIS_SHIFT                         15
#define W218X_IDCT_CONTROL_UNK16                                        MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_IDCT_CONTROL_UNK16_SHIFT                                  16

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C40                                                 0x0C40
#define W218X_MMREG_C40_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C40_JM_CONTROL_SHIFT                                0

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C48                                                 0x0C48
#define W218X_MMREG_C48_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C48_JM_CONTROL_SHIFT                                0

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C50                                                 0x0C50
#define W218X_MMREG_C50_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C50_JM_CONTROL_SHIFT                                0

/* No register of its own: reads return JM_CONTROL (ati-host reset table) */
#define W218X_MMREG_C58                                                 0x0C58
#define W218X_MMREG_C58_JM_CONTROL                                      MAKE_64BIT_MASK(0, 32)   // Reads JM_CONTROL
#define W218X_MMREG_C58_JM_CONTROL_SHIFT                                0

/* I2C master control and status */
#define W218X_I2C_CNTL_0                                                0x0F08
#define W218X_I2C_CNTL_0_I2C_DONE                                       BIT(0)                   // Transfer done
#define W218X_I2C_CNTL_0_I2C_DONE_SHIFT                                 0
#define W218X_I2C_CNTL_0_I2C_NACK                                       BIT(1)                   // Slave did not acknowledge
#define W218X_I2C_CNTL_0_I2C_NACK_SHIFT                                 1
#define W218X_I2C_CNTL_0_I2C_HALT                                       BIT(2)                   // Never set by a time limit, an abort or a missing acknowledge
#define W218X_I2C_CNTL_0_I2C_HALT_SHIFT                                 2
#define W218X_I2C_CNTL_0_UNK3                                           MAKE_64BIT_MASK(3, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_CNTL_0_UNK3_SHIFT                                     3
#define W218X_I2C_CNTL_0_I2C_SOFT_RST                                   BIT(5)                   // Reset the I2C master and the FIFO indexes, reads 0; the first transfer after a stuck one gets no acknowledge (ati-i2c-limits)
#define W218X_I2C_CNTL_0_I2C_SOFT_RST_SHIFT                             5
#define W218X_I2C_CNTL_0_I2C_DRIVE_EN                                   BIT(6)                   // A transfer takes the same time without it (ati-i2c-limits)
#define W218X_I2C_CNTL_0_I2C_DRIVE_EN_SHIFT                             6
#define W218X_I2C_CNTL_0_I2C_DRIVE_SEL                                  BIT(7)                   // A transfer takes the same time without it (ati-i2c-limits)
#define W218X_I2C_CNTL_0_I2C_DRIVE_SEL_SHIFT                            7
#define W218X_I2C_CNTL_0_I2C_START                                      BIT(8)                   // Send a start condition
#define W218X_I2C_CNTL_0_I2C_START_SHIFT                                8
#define W218X_I2C_CNTL_0_I2C_STOP                                       BIT(9)                   // Send a stop condition
#define W218X_I2C_CNTL_0_I2C_STOP_SHIFT                                 9
#define W218X_I2C_CNTL_0_I2C_RECEIVE                                    BIT(10)                  // Read from the slave
#define W218X_I2C_CNTL_0_I2C_RECEIVE_SHIFT                              10
#define W218X_I2C_CNTL_0_I2C_ABORT                                      BIT(11)                  // Clears I2C_GO; a write still runs to its end and sets I2C_DONE, a read stops after the byte with I2C_NACK
#define W218X_I2C_CNTL_0_I2C_ABORT_SHIFT                                11
#define W218X_I2C_CNTL_0_I2C_GO                                         BIT(12)                  // Start the transfer, clears together with the status bit at its end
#define W218X_I2C_CNTL_0_I2C_GO_SHIFT                                   12
#define W218X_I2C_CNTL_0_UNK13                                          MAKE_64BIT_MASK(13, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_CNTL_0_UNK13_SHIFT                                    13
#define W218X_I2C_CNTL_0_I2C_PRESCALE                                   MAKE_64BIT_MASK(16, 16)  // An SCL period is 4 * bits 7:0 * bits 15:8 SCLK clocks; 0 or 1 in either half never ends a transfer (ati-i2c-limits)
#define W218X_I2C_CNTL_0_I2C_PRESCALE_SHIFT                             16

/* I2C transfer lengths */
#define W218X_I2C_CNTL_1                                                0x0F0C
#define W218X_I2C_CNTL_1_I2C_DATA_COUNT                                 MAKE_64BIT_MASK(0, 5)    // Data bytes, 1 to 15; 16 to 30 work as 15, 0 ends at once and 31 after the full time, both without a status bit (ati-i2c-limits)
#define W218X_I2C_CNTL_1_I2C_DATA_COUNT_SHIFT                           0
#define W218X_I2C_CNTL_1_UNK5                                           MAKE_64BIT_MASK(5, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_CNTL_1_UNK5_SHIFT                                     5
#define W218X_I2C_CNTL_1_I2C_ADDR_COUNT                                 MAKE_64BIT_MASK(8, 3)    // Address bytes, 0 to 3; bit 2 is ignored
#define W218X_I2C_CNTL_1_I2C_ADDR_COUNT_SHIFT                           8
#define W218X_I2C_CNTL_1_UNK11                                          MAKE_64BIT_MASK(11, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_CNTL_1_UNK11_SHIFT                                    11
#define W218X_I2C_CNTL_1_I2C_SEL                                        BIT(16)                  // No effect on a transfer
#define W218X_I2C_CNTL_1_I2C_SEL_SHIFT                                  16
#define W218X_I2C_CNTL_1_UNK17                                          MAKE_64BIT_MASK(17, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_CNTL_1_UNK17_SHIFT                                    17
#define W218X_I2C_CNTL_1_I2C_ACK_WAIT                                   BIT(19)                  // Lengthens the acknowledge by I2C_ACK_COUNT
#define W218X_I2C_CNTL_1_I2C_ACK_WAIT_SHIFT                             19
#define W218X_I2C_CNTL_1_I2C_ACK_COUNT                                  MAKE_64BIT_MASK(20, 4)   // Used with I2C_ACK_WAIT; without it a nonzero count runs into the time limit
#define W218X_I2C_CNTL_1_I2C_ACK_COUNT_SHIFT                            20
#define W218X_I2C_CNTL_1_I2C_TIME_LIMIT                                 MAKE_64BIT_MASK(24, 8)   // I2C_GO clears without a status bit after (limit / 2 + 1) * 2048 * prescale 7:0 * (prescale 15:8 + 3/4) clocks of a bus held low; 0xFF never ends
#define W218X_I2C_CNTL_1_I2C_TIME_LIMIT_SHIFT                           24

/* I2C data FIFO */
#define W218X_I2C_DATA                                                  0x0F10
#define W218X_I2C_DATA_I2C_DATA                                         MAKE_64BIT_MASK(0, 8)    // Next byte of the 16-byte FIFO; the host has separate read and write indexes, the end of a transfer resets them
#define W218X_I2C_DATA_I2C_DATA_SHIFT                                   0
#define W218X_I2C_DATA_UNK8                                             MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_DATA_UNK8_SHIFT                                       8

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x01000000 */
#define W218X_MMREG_F14                                                 0x0F14

/* I2C pad control */
#define W218X_I2C_PAD                                                   0x0F18
#define W218X_I2C_PAD_I2C_SRN                                           BIT(0)                   // Pad drive; no effect on a transfer
#define W218X_I2C_PAD_I2C_SRN_SHIFT                                     0
#define W218X_I2C_PAD_I2C_SRP                                           BIT(1)                   // Pad drive; no effect on a transfer
#define W218X_I2C_PAD_I2C_SRP_SHIFT                                     1
#define W218X_I2C_PAD_I2C_SP                                            MAKE_64BIT_MASK(2, 4)    // Pad drive; no effect on a transfer
#define W218X_I2C_PAD_I2C_SP_SHIFT                                      2
#define W218X_I2C_PAD_I2C_SN                                            MAKE_64BIT_MASK(6, 4)    // Pad drive; no effect on a transfer
#define W218X_I2C_PAD_I2C_SN_SHIFT                                      6
#define W218X_I2C_PAD_I2C_SCHMEN                                        BIT(10)                  // Enables the bus inputs; while 0 a transfer runs into the time limit
#define W218X_I2C_PAD_I2C_SCHMEN_SHIFT                                  10
#define W218X_I2C_PAD_UNK11                                             BIT(11)                  // While 1 a transfer runs into the time limit
#define W218X_I2C_PAD_UNK11_SHIFT                                       11
#define W218X_I2C_PAD_UNK12                                             BIT(12)                  // Read only, 1 while a transfer runs
#define W218X_I2C_PAD_UNK12_SHIFT                                       12
#define W218X_I2C_PAD_UNK13                                             MAKE_64BIT_MASK(13, 19)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2C_PAD_UNK13_SHIFT                                       13

/* Reads 0 from the host; from the DSP only bit 26 (DSP 0: bit 14) keeps a written value; it neither reflects nor changes GEN_INT_STATUS, INT_STATUS or the doorbell */
#define W218X_DSP0_CTRL_UNK00                                           0x1000
#define W218X_DSP0_CTRL_UNK00_UNK0                                      MAKE_64BIT_MASK(0, 14)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK00_UNK0_SHIFT                                0
#define W218X_DSP0_CTRL_UNK00_UNK14                                     BIT(14)                  // DSP 0 block: keeps a value written by the DSP; the host reads 0
#define W218X_DSP0_CTRL_UNK00_UNK14_SHIFT                               14
#define W218X_DSP0_CTRL_UNK00_UNK15                                     MAKE_64BIT_MASK(15, 11)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK00_UNK15_SHIFT                               15
#define W218X_DSP0_CTRL_UNK00_UNK26                                     BIT(26)                  // DSP 1 block: keeps a value written by the DSP; the host reads 0
#define W218X_DSP0_CTRL_UNK00_UNK26_SHIFT                               26
#define W218X_DSP0_CTRL_UNK00_UNK27                                     MAKE_64BIT_MASK(27, 5)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK00_UNK27_SHIFT                               27

/* No writable bits */
#define W218X_DSP0_CTRL_UNK04                                           0x1004
#define W218X_DSP0_CTRL_UNK04_UNK0                                      MAKE_64BIT_MASK(0, 32)   // No writable bits
#define W218X_DSP0_CTRL_UNK04_UNK0_SHIFT                                0

/* Host interrupt enables; an enabled event latches GEN_INT_STATUS bit 14 (DSP 0) or 26 (DSP 1) */
#define W218X_DSP0_CTRL_INT_ENABLE                                      0x1008
#define W218X_DSP0_CTRL_INT_ENABLE_UNMAPPED_ACCESS                      BIT(0)                   // Latch the host interrupt on INT_STATUS.UNMAPPED_ACCESS
#define W218X_DSP0_CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT                0
#define W218X_DSP0_CTRL_INT_ENABLE_MEMORY_READ                          BIT(1)                   // Latch the host interrupt on INT_STATUS.MEMORY_READ
#define W218X_DSP0_CTRL_INT_ENABLE_MEMORY_READ_SHIFT                    1
#define W218X_DSP0_CTRL_INT_ENABLE_MEMORY_WRITE                         BIT(2)                   // Latch the host interrupt on INT_STATUS.MEMORY_WRITE
#define W218X_DSP0_CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT                   2
#define W218X_DSP0_CTRL_INT_ENABLE_UNK3                                 BIT(3)                   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_INT_ENABLE_UNK3_SHIFT                           3
#define W218X_DSP0_CTRL_INT_ENABLE_DOORBELL                             BIT(4)                   // Latch the host interrupt on a non-zero DOORBELL write
#define W218X_DSP0_CTRL_INT_ENABLE_DOORBELL_SHIFT                       4
#define W218X_DSP0_CTRL_INT_ENABLE_UNK1C_ZERO                           BIT(5)                   // Latch the host interrupt on INT_STATUS.UNK1C_ZERO
#define W218X_DSP0_CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT                     5
#define W218X_DSP0_CTRL_INT_ENABLE_UNK6                                 MAKE_64BIT_MASK(6, 26)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_INT_ENABLE_UNK6_SHIFT                           6

/* Host interrupt status; write 1 to clear, from the host or the DSP */
#define W218X_DSP0_CTRL_INT_STATUS                                      0x100C
#define W218X_DSP0_CTRL_INT_STATUS_UNMAPPED_ACCESS                      BIT(0)                   // The core accessed an address without a register or memory, for example 0x9FFD0010
#define W218X_DSP0_CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT                0
#define W218X_DSP0_CTRL_INT_STATUS_MEMORY_READ                          BIT(1)                   // The core fetched or loaded from ATI memory; register accesses do not count
#define W218X_DSP0_CTRL_INT_STATUS_MEMORY_READ_SHIFT                    1
#define W218X_DSP0_CTRL_INT_STATUS_MEMORY_WRITE                         BIT(2)                   // The core stored to ATI memory; register accesses do not count
#define W218X_DSP0_CTRL_INT_STATUS_MEMORY_WRITE_SHIFT                   2
#define W218X_DSP0_CTRL_INT_STATUS_UNK3                                 BIT(3)                   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_INT_STATUS_UNK3_SHIFT                           3
#define W218X_DSP0_CTRL_INT_STATUS_DOORBELL                             BIT(4)                   // A non-zero write to DOORBELL happened
#define W218X_DSP0_CTRL_INT_STATUS_DOORBELL_SHIFT                       4
#define W218X_DSP0_CTRL_INT_STATUS_UNK1C_ZERO                           BIT(5)                   // Set by UNK1C.UNK8 = 0; stays set until 1 is written with a non-zero UNK8
#define W218X_DSP0_CTRL_INT_STATUS_UNK1C_ZERO_SHIFT                     5
#define W218X_DSP0_CTRL_INT_STATUS_UNK6                                 MAKE_64BIT_MASK(6, 26)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_INT_STATUS_UNK6_SHIFT                           6

/* Software interrupt word; a non-zero write from the DSP or the host stores it and sets INT_STATUS.DOORBELL */
#define W218X_DSP0_CTRL_DOORBELL                                        0x1010
#define W218X_DSP0_CTRL_DOORBELL_VALUE                                  MAKE_64BIT_MASK(0, 32)   // Last value written
#define W218X_DSP0_CTRL_DOORBELL_VALUE_SHIFT                            0

/* Core run control */
#define W218X_DSP0_CTRL_RUN                                             0x1014
#define W218X_DSP0_CTRL_RUN_RUN                                         BIT(0)                   // 0 freezes the core, 1 runs it; out of reset with RUN 0 the core waits at the reset vector
#define W218X_DSP0_CTRL_RUN_RUN_SHIFT                                   0
#define W218X_DSP0_CTRL_RUN_UNK1                                        BIT(1)                   // Writable, no visible effect
#define W218X_DSP0_CTRL_RUN_UNK1_SHIFT                                  1
#define W218X_DSP0_CTRL_RUN_HALT                                        BIT(2)                   // Stop the core even with RUN set; resumes in place only when RUN was cleared with it, with RUN set a pending bus access never completes and the core hangs until a reset
#define W218X_DSP0_CTRL_RUN_HALT_SHIFT                                  2
#define W218X_DSP0_CTRL_RUN_UNK3                                        MAKE_64BIT_MASK(3, 29)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_RUN_UNK3_SHIFT                                  3

/* Read-only status; bits 8, 2:0 read 1 */
#define W218X_DSP0_CTRL_UNK18                                           0x1018
#define W218X_DSP0_CTRL_UNK18_UNK0                                      MAKE_64BIT_MASK(0, 3)    // Reads 1 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK0_SHIFT                                0
#define W218X_DSP0_CTRL_UNK18_UNK3                                      MAKE_64BIT_MASK(3, 5)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK3_SHIFT                                3
#define W218X_DSP0_CTRL_UNK18_UNK8                                      BIT(8)                   // Reads 1 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK8_SHIFT                                8
#define W218X_DSP0_CTRL_UNK18_UNK9                                      MAKE_64BIT_MASK(9, 7)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK9_SHIFT                                9
#define W218X_DSP0_CTRL_UNK18_RELEASED                                  BIT(16)                  // 0 in reset and while RUN.HALT is set, 1 otherwise
#define W218X_DSP0_CTRL_UNK18_RELEASED_SHIFT                            16
#define W218X_DSP0_CTRL_UNK18_UNK17                                     MAKE_64BIT_MASK(17, 3)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK17_SHIFT                               17
#define W218X_DSP0_CTRL_UNK18_UNK20                                     MAKE_64BIT_MASK(20, 3)   // Counts bus transactions modulo 8, see DEBUG_UNK34.UNK12
#define W218X_DSP0_CTRL_UNK18_UNK20_SHIFT                               20
#define W218X_DSP0_CTRL_UNK18_UNK23                                     MAKE_64BIT_MASK(23, 9)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK18_UNK23_SHIFT                               23

/* Writable, reset 0xFF0F; doorbells, semaphores and mailbox writes do not change it */
#define W218X_DSP0_CTRL_UNK1C                                           0x101C
#define W218X_DSP0_CTRL_UNK1C_UNK0                                      MAKE_64BIT_MASK(0, 5)    // Writable, function unknown
#define W218X_DSP0_CTRL_UNK1C_UNK0_SHIFT                                0
#define W218X_DSP0_CTRL_UNK1C_UNK5                                      MAKE_64BIT_MASK(5, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK1C_UNK5_SHIFT                                5
#define W218X_DSP0_CTRL_UNK1C_UNK8                                      MAKE_64BIT_MASK(8, 8)    // INT_STATUS.UNK1C_ZERO is set while this field is 0
#define W218X_DSP0_CTRL_UNK1C_UNK8_SHIFT                                8
#define W218X_DSP0_CTRL_UNK1C_UNK16                                     MAKE_64BIT_MASK(16, 16)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_CTRL_UNK1C_UNK16_SHIFT                               16

/* Plain 32-bit storage; the firmware passes shared block addresses and message masks here */
#define W218X_DSP0_MAILBOX(n)                                           (0x1020 + ((n) * 0x4))
#define W218X_DSP0_MAILBOX_DATA                                         MAKE_64BIT_MASK(0, 32)
#define W218X_DSP0_MAILBOX_DATA_SHIFT                                   0

/* Cacheable window 0 (DSP 0x60xxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_CACHE_OFFSET0                                    0x1040
#define W218X_DSP0_PMB_CACHE_OFFSET0_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET0_UNK0_SHIFT                         0
#define W218X_DSP0_PMB_CACHE_OFFSET0_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_CACHE_OFFSET0_ADDR_SHIFT                         3
#define W218X_DSP0_PMB_CACHE_OFFSET0_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET0_UNK24_SHIFT                        24

/* Cacheable window 0 size; accesses are not checked against it */
#define W218X_DSP0_PMB_CACHE_SIZE0                                      0x1044
#define W218X_DSP0_PMB_CACHE_SIZE0_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE0_UNK0_SHIFT                           0
#define W218X_DSP0_PMB_CACHE_SIZE0_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_CACHE_SIZE0_SIZE_SHIFT                           3
#define W218X_DSP0_PMB_CACHE_SIZE0_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE0_UNK24_SHIFT                          24

/* Cacheable window 1 (DSP 0x61xxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_CACHE_OFFSET1                                    0x1048
#define W218X_DSP0_PMB_CACHE_OFFSET1_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET1_UNK0_SHIFT                         0
#define W218X_DSP0_PMB_CACHE_OFFSET1_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_CACHE_OFFSET1_ADDR_SHIFT                         3
#define W218X_DSP0_PMB_CACHE_OFFSET1_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET1_UNK24_SHIFT                        24

/* Cacheable window 1 size; accesses are not checked against it */
#define W218X_DSP0_PMB_CACHE_SIZE1                                      0x104C
#define W218X_DSP0_PMB_CACHE_SIZE1_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE1_UNK0_SHIFT                           0
#define W218X_DSP0_PMB_CACHE_SIZE1_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_CACHE_SIZE1_SIZE_SHIFT                           3
#define W218X_DSP0_PMB_CACHE_SIZE1_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE1_UNK24_SHIFT                          24

/* Cacheable window 2 (DSP 0x62xxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_CACHE_OFFSET2                                    0x1050
#define W218X_DSP0_PMB_CACHE_OFFSET2_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET2_UNK0_SHIFT                         0
#define W218X_DSP0_PMB_CACHE_OFFSET2_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_CACHE_OFFSET2_ADDR_SHIFT                         3
#define W218X_DSP0_PMB_CACHE_OFFSET2_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET2_UNK24_SHIFT                        24

/* Cacheable window 2 size; accesses are not checked against it */
#define W218X_DSP0_PMB_CACHE_SIZE2                                      0x1054
#define W218X_DSP0_PMB_CACHE_SIZE2_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE2_UNK0_SHIFT                           0
#define W218X_DSP0_PMB_CACHE_SIZE2_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_CACHE_SIZE2_SIZE_SHIFT                           3
#define W218X_DSP0_PMB_CACHE_SIZE2_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE2_UNK24_SHIFT                          24

/* Cacheable window 3 (DSP 0x63xxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_CACHE_OFFSET3                                    0x1058
#define W218X_DSP0_PMB_CACHE_OFFSET3_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET3_UNK0_SHIFT                         0
#define W218X_DSP0_PMB_CACHE_OFFSET3_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_CACHE_OFFSET3_ADDR_SHIFT                         3
#define W218X_DSP0_PMB_CACHE_OFFSET3_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_OFFSET3_UNK24_SHIFT                        24

/* Cacheable window 3 size; accesses are not checked against it */
#define W218X_DSP0_PMB_CACHE_SIZE3                                      0x105C
#define W218X_DSP0_PMB_CACHE_SIZE3_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE3_UNK0_SHIFT                           0
#define W218X_DSP0_PMB_CACHE_SIZE3_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_CACHE_SIZE3_SIZE_SHIFT                           3
#define W218X_DSP0_PMB_CACHE_SIZE3_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_CACHE_SIZE3_UNK24_SHIFT                          24

/* Non-cacheable window 0 (DSP 0x8xxxxxxx, 0xAxxxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_NONCACHE_OFFSET0                                 0x1060
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK0                            MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK0_SHIFT                      0
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_ADDR                            MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_ADDR_SHIFT                      3
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK24                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_OFFSET0_UNK24_SHIFT                     24

/* Non-cacheable window 0 size; accesses are not checked against it */
#define W218X_DSP0_PMB_NONCACHE_SIZE0                                   0x1064
#define W218X_DSP0_PMB_NONCACHE_SIZE0_UNK0                              MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_SIZE0_UNK0_SHIFT                        0
#define W218X_DSP0_PMB_NONCACHE_SIZE0_SIZE                              MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_NONCACHE_SIZE0_SIZE_SHIFT                        3
#define W218X_DSP0_PMB_NONCACHE_SIZE0_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_SIZE0_UNK24_SHIFT                       24

/* Non-cacheable window 1 (DSP 0xCxxxxxxx, 0xExxxxxxx): base in ATI memory */
#define W218X_DSP0_PMB_NONCACHE_OFFSET1                                 0x1068
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK0                            MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK0_SHIFT                      0
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_ADDR                            MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_ADDR_SHIFT                      3
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK24                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_OFFSET1_UNK24_SHIFT                     24

/* Non-cacheable window 1 size; accesses are not checked against it */
#define W218X_DSP0_PMB_NONCACHE_SIZE1                                   0x106C
#define W218X_DSP0_PMB_NONCACHE_SIZE1_UNK0                              MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_SIZE1_UNK0_SHIFT                        0
#define W218X_DSP0_PMB_NONCACHE_SIZE1_SIZE                              MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP0_PMB_NONCACHE_SIZE1_SIZE_SHIFT                        3
#define W218X_DSP0_PMB_NONCACHE_SIZE1_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_NONCACHE_SIZE1_UNK24_SHIFT                       24

/* Least distance between two DSP transfers of the ATI memory; registers are not delayed (ati-dsp-timing) */
#define W218X_DSP0_PMB_ACCESS_DELAY                                     0x107C
#define W218X_DSP0_PMB_ACCESS_DELAY_DELAY0                              MAKE_64BIT_MASK(0, 10)   // The larger field N allows a transfer every N + 1 cycles; the firmware writes 1
#define W218X_DSP0_PMB_ACCESS_DELAY_DELAY0_SHIFT                        0
#define W218X_DSP0_PMB_ACCESS_DELAY_UNK10                               MAKE_64BIT_MASK(10, 10)  // Writable, no visible effect
#define W218X_DSP0_PMB_ACCESS_DELAY_UNK10_SHIFT                         10
#define W218X_DSP0_PMB_ACCESS_DELAY_DELAY1                              MAKE_64BIT_MASK(20, 10)  // Same effect as DELAY0
#define W218X_DSP0_PMB_ACCESS_DELAY_DELAY1_SHIFT                        20
#define W218X_DSP0_PMB_ACCESS_DELAY_UNK30                               MAKE_64BIT_MASK(30, 2)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_PMB_ACCESS_DELAY_UNK30_SHIFT                         30

/* A read returns the state and takes the semaphore; a write with bit 0 of the value = 0 releases it, in any byte or halfword lane (ati-dsp-memory) */
#define W218X_DSP0_SEMAPHORE(n)                                         (0x1080 + ((n) * 0x4))
#define W218X_DSP0_SEMAPHORE_LOCKED                                     BIT(0)                   // The semaphore was already taken
#define W218X_DSP0_SEMAPHORE_LOCKED_SHIFT                               0
#define W218X_DSP0_SEMAPHORE_UNK1                                       MAKE_64BIT_MASK(1, 31)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_SEMAPHORE_UNK1_SHIFT                                 1

/* Read-only state of the instruction in DEBUG_UNK20 (ati-dsp-debug-registers) */
#define W218X_DSP0_DEBUG_UNK00                                          0x10C0
#define W218X_DSP0_DEBUG_UNK00_UNK0                                     MAKE_64BIT_MASK(0, 2)    // 0 in every sample
#define W218X_DSP0_DEBUG_UNK00_UNK0_SHIFT                               0
#define W218X_DSP0_DEBUG_UNK00_LOAD_WAIT                                BIT(2)                   // The core waits for a load
#define W218X_DSP0_DEBUG_UNK00_LOAD_WAIT_SHIFT                          2
#define W218X_DSP0_DEBUG_UNK00_UNK3                                     MAKE_64BIT_MASK(3, 3)    // 1 in every sample
#define W218X_DSP0_DEBUG_UNK00_UNK3_SHIFT                               3
#define W218X_DSP0_DEBUG_UNK00_DEST                                     MAKE_64BIT_MASK(6, 4)    // Register number that the instruction writes; its r field when it writes none
#define W218X_DSP0_DEBUG_UNK00_DEST_SHIFT                               6
#define W218X_DSP0_DEBUG_UNK00_UNK10                                    MAKE_64BIT_MASK(10, 22)  // 0 in every sample
#define W218X_DSP0_DEBUG_UNK00_UNK10_SHIFT                              10

/* Read-only value of the last register write (trace port data), at times 0 or a jump target, held while the core is frozen */
#define W218X_DSP0_DEBUG_TRACE_DATA                                     0x10C4
#define W218X_DSP0_DEBUG_TRACE_DATA_DATA                                MAKE_64BIT_MASK(0, 32)   // Value of the last register write
#define W218X_DSP0_DEBUG_TRACE_DATA_DATA_SHIFT                          0

/* Read-only fetch-stage PC, at times the address of a data access (ati-dsp-debug-registers); 0 in reset, 0x60000180 when released but stopped */
#define W218X_DSP0_DEBUG_PC_FETCH                                       0x10C8
#define W218X_DSP0_DEBUG_PC_FETCH_PC                                    MAKE_64BIT_MASK(0, 32)
#define W218X_DSP0_DEBUG_PC_FETCH_PC_SHIFT                              0

/* Read-only instruction word, constant in reset and while frozen (ati-dsp-debug-registers) */
#define W218X_DSP0_DEBUG_UNK20                                          0x10E0
#define W218X_DSP0_DEBUG_UNK20_INST                                     MAKE_64BIT_MASK(0, 24)   // Instruction at PC_EXECUTE. While the code bypasses the cache only its bytes inside of the 32-bit word at the PC are right, and none at a word boundary; the others keep one value per address, like an unused cache memory
#define W218X_DSP0_DEBUG_UNK20_INST_SHIFT                               0
#define W218X_DSP0_DEBUG_UNK20_STATE                                    MAKE_64BIT_MASK(24, 2)   // WAIT while the core waits for a load
#define W218X_DSP0_DEBUG_UNK20_STATE_SHIFT                              24
#define W218X_DSP0_DEBUG_UNK20_STATE_WAIT                               0x1000000
#define W218X_DSP0_DEBUG_UNK20_STATE_RUN                                0x2000000
#define W218X_DSP0_DEBUG_UNK20_UNK26                                    MAKE_64BIT_MASK(26, 6)   // 0 in every sample
#define W218X_DSP0_DEBUG_UNK20_UNK26_SHIFT                              26

/* Read-only PC of a later pipeline stage */
#define W218X_DSP0_DEBUG_PC_EXECUTE                                     0x10E4
#define W218X_DSP0_DEBUG_PC_EXECUTE_PC                                  MAKE_64BIT_MASK(0, 32)
#define W218X_DSP0_DEBUG_PC_EXECUTE_PC_SHIFT                            0

/* Read-only ATI memory address of the last transfer, a fetch or a data access (ati-dsp-debug-registers) */
#define W218X_DSP0_DEBUG_FETCH_ADDR                                     0x10F0
#define W218X_DSP0_DEBUG_FETCH_ADDR_ADDR                                MAKE_64BIT_MASK(0, 24)
#define W218X_DSP0_DEBUG_FETCH_ADDR_ADDR_SHIFT                          0
#define W218X_DSP0_DEBUG_FETCH_ADDR_IS_WRITE                            BIT(24)                  // Set for a data store
#define W218X_DSP0_DEBUG_FETCH_ADDR_IS_WRITE_SHIFT                      24
#define W218X_DSP0_DEBUG_FETCH_ADDR_UNK25                               MAKE_64BIT_MASK(25, 7)   // 0 in every sample
#define W218X_DSP0_DEBUG_FETCH_ADDR_UNK25_SHIFT                         25

/* Read-only, changes while the core runs */
#define W218X_DSP0_DEBUG_UNK34                                          0x10F4
#define W218X_DSP0_DEBUG_UNK34_UNK0                                     MAKE_64BIT_MASK(0, 2)    // Reads 1 after host writes of ones or zeros
#define W218X_DSP0_DEBUG_UNK34_UNK0_SHIFT                               0
#define W218X_DSP0_DEBUG_UNK34_UNK2                                     MAKE_64BIT_MASK(2, 6)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_DEBUG_UNK34_UNK2_SHIFT                               2
#define W218X_DSP0_DEBUG_UNK34_READ_COUNT                               MAKE_64BIT_MASK(8, 3)    // Counts the reads of this word by the host and the DSP, wraps after 7 (ati-dsp-debug-registers)
#define W218X_DSP0_DEBUG_UNK34_READ_COUNT_SHIFT                         8
#define W218X_DSP0_DEBUG_UNK34_UNK11                                    BIT(11)                  // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_DEBUG_UNK34_UNK11_SHIFT                              11
#define W218X_DSP0_DEBUG_UNK34_UNK12                                    MAKE_64BIT_MASK(12, 3)   // Counts bus transactions modulo 8; keeps its distance to CTRL_UNK18.UNK20 while the core stores nothing (ati-dsp-debug-registers)
#define W218X_DSP0_DEBUG_UNK34_UNK12_SHIFT                              12
#define W218X_DSP0_DEBUG_UNK34_UNK15                                    MAKE_64BIT_MASK(15, 17)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP0_DEBUG_UNK34_UNK15_SHIFT                              15

/* Read-only address of the last bus transaction, fetch or data */
#define W218X_DSP0_DEBUG_BUS_ADDR                                       0x10F8
#define W218X_DSP0_DEBUG_BUS_ADDR_ADDR                                  MAKE_64BIT_MASK(0, 32)
#define W218X_DSP0_DEBUG_BUS_ADDR_ADDR_SHIFT                            0

/* Writable, reset 0xFF000010; changes nothing in the other DEBUG words */
#define W218X_DSP0_DEBUG_UNK3C                                          0x10FC
#define W218X_DSP0_DEBUG_UNK3C_UNK0                                     MAKE_64BIT_MASK(0, 32)   // Writable, reset 0xFF000010
#define W218X_DSP0_DEBUG_UNK3C_UNK0_SHIFT                               0

/* 100 us timer counter, counts the PLL_32 output; the firmware writes 0 to restart it */
#define W218X_TIMER_COUNT                                               0x1108
#define W218X_TIMER_COUNT_COUNT                                         MAKE_64BIT_MASK(0, 32)
#define W218X_TIMER_COUNT_COUNT_SHIFT                                   0

/* 100 us timer period in timer clocks - 1 (ati_configure_timer_period_us); reads the clocks passed since the last count (ati-timer) */
#define W218X_TIMER_PERIOD                                              0x110C
#define W218X_TIMER_PERIOD_PERIOD                                       MAKE_64BIT_MASK(0, 32)
#define W218X_TIMER_PERIOD_PERIOD_SHIFT                                 0

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0xFFFFFFFF */
#define W218X_MMREG_1110                                                0x1110

/* 100 us timer control */
#define W218X_TIMER_CNTL                                                0x1114
#define W218X_TIMER_CNTL_TIMER_EN                                       BIT(0)
#define W218X_TIMER_CNTL_TIMER_EN_SHIFT                                 0
#define W218X_TIMER_CNTL_UNK1                                           MAKE_64BIT_MASK(1, 31)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_TIMER_CNTL_UNK1_SHIFT                                     1

/* Reads 0 from the host; from the DSP only bit 26 (DSP 0: bit 14) keeps a written value; it neither reflects nor changes GEN_INT_STATUS, INT_STATUS or the doorbell */
#define W218X_DSP1_CTRL_UNK00                                           0x1200
#define W218X_DSP1_CTRL_UNK00_UNK0                                      MAKE_64BIT_MASK(0, 14)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK00_UNK0_SHIFT                                0
#define W218X_DSP1_CTRL_UNK00_UNK14                                     BIT(14)                  // DSP 0 block: keeps a value written by the DSP; the host reads 0
#define W218X_DSP1_CTRL_UNK00_UNK14_SHIFT                               14
#define W218X_DSP1_CTRL_UNK00_UNK15                                     MAKE_64BIT_MASK(15, 11)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK00_UNK15_SHIFT                               15
#define W218X_DSP1_CTRL_UNK00_UNK26                                     BIT(26)                  // DSP 1 block: keeps a value written by the DSP; the host reads 0
#define W218X_DSP1_CTRL_UNK00_UNK26_SHIFT                               26
#define W218X_DSP1_CTRL_UNK00_UNK27                                     MAKE_64BIT_MASK(27, 5)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK00_UNK27_SHIFT                               27

/* No writable bits */
#define W218X_DSP1_CTRL_UNK04                                           0x1204
#define W218X_DSP1_CTRL_UNK04_UNK0                                      MAKE_64BIT_MASK(0, 32)   // No writable bits
#define W218X_DSP1_CTRL_UNK04_UNK0_SHIFT                                0

/* Host interrupt enables; an enabled event latches GEN_INT_STATUS bit 14 (DSP 0) or 26 (DSP 1) */
#define W218X_DSP1_CTRL_INT_ENABLE                                      0x1208
#define W218X_DSP1_CTRL_INT_ENABLE_UNMAPPED_ACCESS                      BIT(0)                   // Latch the host interrupt on INT_STATUS.UNMAPPED_ACCESS
#define W218X_DSP1_CTRL_INT_ENABLE_UNMAPPED_ACCESS_SHIFT                0
#define W218X_DSP1_CTRL_INT_ENABLE_MEMORY_READ                          BIT(1)                   // Latch the host interrupt on INT_STATUS.MEMORY_READ
#define W218X_DSP1_CTRL_INT_ENABLE_MEMORY_READ_SHIFT                    1
#define W218X_DSP1_CTRL_INT_ENABLE_MEMORY_WRITE                         BIT(2)                   // Latch the host interrupt on INT_STATUS.MEMORY_WRITE
#define W218X_DSP1_CTRL_INT_ENABLE_MEMORY_WRITE_SHIFT                   2
#define W218X_DSP1_CTRL_INT_ENABLE_UNK3                                 BIT(3)                   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_INT_ENABLE_UNK3_SHIFT                           3
#define W218X_DSP1_CTRL_INT_ENABLE_DOORBELL                             BIT(4)                   // Latch the host interrupt on a non-zero DOORBELL write
#define W218X_DSP1_CTRL_INT_ENABLE_DOORBELL_SHIFT                       4
#define W218X_DSP1_CTRL_INT_ENABLE_UNK1C_ZERO                           BIT(5)                   // Latch the host interrupt on INT_STATUS.UNK1C_ZERO
#define W218X_DSP1_CTRL_INT_ENABLE_UNK1C_ZERO_SHIFT                     5
#define W218X_DSP1_CTRL_INT_ENABLE_UNK6                                 MAKE_64BIT_MASK(6, 26)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_INT_ENABLE_UNK6_SHIFT                           6

/* Host interrupt status; write 1 to clear, from the host or the DSP */
#define W218X_DSP1_CTRL_INT_STATUS                                      0x120C
#define W218X_DSP1_CTRL_INT_STATUS_UNMAPPED_ACCESS                      BIT(0)                   // The core accessed an address without a register or memory, for example 0x9FFD0010
#define W218X_DSP1_CTRL_INT_STATUS_UNMAPPED_ACCESS_SHIFT                0
#define W218X_DSP1_CTRL_INT_STATUS_MEMORY_READ                          BIT(1)                   // The core fetched or loaded from ATI memory; register accesses do not count
#define W218X_DSP1_CTRL_INT_STATUS_MEMORY_READ_SHIFT                    1
#define W218X_DSP1_CTRL_INT_STATUS_MEMORY_WRITE                         BIT(2)                   // The core stored to ATI memory; register accesses do not count
#define W218X_DSP1_CTRL_INT_STATUS_MEMORY_WRITE_SHIFT                   2
#define W218X_DSP1_CTRL_INT_STATUS_UNK3                                 BIT(3)                   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_INT_STATUS_UNK3_SHIFT                           3
#define W218X_DSP1_CTRL_INT_STATUS_DOORBELL                             BIT(4)                   // A non-zero write to DOORBELL happened
#define W218X_DSP1_CTRL_INT_STATUS_DOORBELL_SHIFT                       4
#define W218X_DSP1_CTRL_INT_STATUS_UNK1C_ZERO                           BIT(5)                   // Set by UNK1C.UNK8 = 0; stays set until 1 is written with a non-zero UNK8
#define W218X_DSP1_CTRL_INT_STATUS_UNK1C_ZERO_SHIFT                     5
#define W218X_DSP1_CTRL_INT_STATUS_UNK6                                 MAKE_64BIT_MASK(6, 26)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_INT_STATUS_UNK6_SHIFT                           6

/* Software interrupt word; a non-zero write from the DSP or the host stores it and sets INT_STATUS.DOORBELL */
#define W218X_DSP1_CTRL_DOORBELL                                        0x1210
#define W218X_DSP1_CTRL_DOORBELL_VALUE                                  MAKE_64BIT_MASK(0, 32)   // Last value written
#define W218X_DSP1_CTRL_DOORBELL_VALUE_SHIFT                            0

/* Core run control */
#define W218X_DSP1_CTRL_RUN                                             0x1214
#define W218X_DSP1_CTRL_RUN_RUN                                         BIT(0)                   // 0 freezes the core, 1 runs it; out of reset with RUN 0 the core waits at the reset vector
#define W218X_DSP1_CTRL_RUN_RUN_SHIFT                                   0
#define W218X_DSP1_CTRL_RUN_UNK1                                        BIT(1)                   // Writable, no visible effect
#define W218X_DSP1_CTRL_RUN_UNK1_SHIFT                                  1
#define W218X_DSP1_CTRL_RUN_HALT                                        BIT(2)                   // Stop the core even with RUN set; resumes in place only when RUN was cleared with it, with RUN set a pending bus access never completes and the core hangs until a reset
#define W218X_DSP1_CTRL_RUN_HALT_SHIFT                                  2
#define W218X_DSP1_CTRL_RUN_UNK3                                        MAKE_64BIT_MASK(3, 29)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_RUN_UNK3_SHIFT                                  3

/* Read-only status; bits 8, 2:0 read 1 */
#define W218X_DSP1_CTRL_UNK18                                           0x1218
#define W218X_DSP1_CTRL_UNK18_UNK0                                      MAKE_64BIT_MASK(0, 3)    // Reads 1 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK0_SHIFT                                0
#define W218X_DSP1_CTRL_UNK18_UNK3                                      MAKE_64BIT_MASK(3, 5)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK3_SHIFT                                3
#define W218X_DSP1_CTRL_UNK18_UNK8                                      BIT(8)                   // Reads 1 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK8_SHIFT                                8
#define W218X_DSP1_CTRL_UNK18_UNK9                                      MAKE_64BIT_MASK(9, 7)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK9_SHIFT                                9
#define W218X_DSP1_CTRL_UNK18_RELEASED                                  BIT(16)                  // 0 in reset and while RUN.HALT is set, 1 otherwise
#define W218X_DSP1_CTRL_UNK18_RELEASED_SHIFT                            16
#define W218X_DSP1_CTRL_UNK18_UNK17                                     MAKE_64BIT_MASK(17, 3)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK17_SHIFT                               17
#define W218X_DSP1_CTRL_UNK18_UNK20                                     MAKE_64BIT_MASK(20, 3)   // Counts bus transactions modulo 8, see DEBUG_UNK34.UNK12
#define W218X_DSP1_CTRL_UNK18_UNK20_SHIFT                               20
#define W218X_DSP1_CTRL_UNK18_UNK23                                     MAKE_64BIT_MASK(23, 9)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK18_UNK23_SHIFT                               23

/* Writable, reset 0xFF0F; doorbells, semaphores and mailbox writes do not change it */
#define W218X_DSP1_CTRL_UNK1C                                           0x121C
#define W218X_DSP1_CTRL_UNK1C_UNK0                                      MAKE_64BIT_MASK(0, 5)    // Writable, function unknown
#define W218X_DSP1_CTRL_UNK1C_UNK0_SHIFT                                0
#define W218X_DSP1_CTRL_UNK1C_UNK5                                      MAKE_64BIT_MASK(5, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK1C_UNK5_SHIFT                                5
#define W218X_DSP1_CTRL_UNK1C_UNK8                                      MAKE_64BIT_MASK(8, 8)    // INT_STATUS.UNK1C_ZERO is set while this field is 0
#define W218X_DSP1_CTRL_UNK1C_UNK8_SHIFT                                8
#define W218X_DSP1_CTRL_UNK1C_UNK16                                     MAKE_64BIT_MASK(16, 16)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_CTRL_UNK1C_UNK16_SHIFT                               16

/* Plain 32-bit storage; the firmware passes shared block addresses and message masks here */
#define W218X_DSP1_MAILBOX(n)                                           (0x1220 + ((n) * 0x4))
#define W218X_DSP1_MAILBOX_DATA                                         MAKE_64BIT_MASK(0, 32)
#define W218X_DSP1_MAILBOX_DATA_SHIFT                                   0

/* Cacheable window 0 (DSP 0x60xxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_CACHE_OFFSET0                                    0x1240
#define W218X_DSP1_PMB_CACHE_OFFSET0_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET0_UNK0_SHIFT                         0
#define W218X_DSP1_PMB_CACHE_OFFSET0_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_CACHE_OFFSET0_ADDR_SHIFT                         3
#define W218X_DSP1_PMB_CACHE_OFFSET0_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET0_UNK24_SHIFT                        24

/* Cacheable window 0 size; accesses are not checked against it */
#define W218X_DSP1_PMB_CACHE_SIZE0                                      0x1244
#define W218X_DSP1_PMB_CACHE_SIZE0_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE0_UNK0_SHIFT                           0
#define W218X_DSP1_PMB_CACHE_SIZE0_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_CACHE_SIZE0_SIZE_SHIFT                           3
#define W218X_DSP1_PMB_CACHE_SIZE0_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE0_UNK24_SHIFT                          24

/* Cacheable window 1 (DSP 0x61xxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_CACHE_OFFSET1                                    0x1248
#define W218X_DSP1_PMB_CACHE_OFFSET1_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET1_UNK0_SHIFT                         0
#define W218X_DSP1_PMB_CACHE_OFFSET1_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_CACHE_OFFSET1_ADDR_SHIFT                         3
#define W218X_DSP1_PMB_CACHE_OFFSET1_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET1_UNK24_SHIFT                        24

/* Cacheable window 1 size; accesses are not checked against it */
#define W218X_DSP1_PMB_CACHE_SIZE1                                      0x124C
#define W218X_DSP1_PMB_CACHE_SIZE1_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE1_UNK0_SHIFT                           0
#define W218X_DSP1_PMB_CACHE_SIZE1_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_CACHE_SIZE1_SIZE_SHIFT                           3
#define W218X_DSP1_PMB_CACHE_SIZE1_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE1_UNK24_SHIFT                          24

/* Cacheable window 2 (DSP 0x62xxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_CACHE_OFFSET2                                    0x1250
#define W218X_DSP1_PMB_CACHE_OFFSET2_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET2_UNK0_SHIFT                         0
#define W218X_DSP1_PMB_CACHE_OFFSET2_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_CACHE_OFFSET2_ADDR_SHIFT                         3
#define W218X_DSP1_PMB_CACHE_OFFSET2_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET2_UNK24_SHIFT                        24

/* Cacheable window 2 size; accesses are not checked against it */
#define W218X_DSP1_PMB_CACHE_SIZE2                                      0x1254
#define W218X_DSP1_PMB_CACHE_SIZE2_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE2_UNK0_SHIFT                           0
#define W218X_DSP1_PMB_CACHE_SIZE2_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_CACHE_SIZE2_SIZE_SHIFT                           3
#define W218X_DSP1_PMB_CACHE_SIZE2_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE2_UNK24_SHIFT                          24

/* Cacheable window 3 (DSP 0x63xxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_CACHE_OFFSET3                                    0x1258
#define W218X_DSP1_PMB_CACHE_OFFSET3_UNK0                               MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET3_UNK0_SHIFT                         0
#define W218X_DSP1_PMB_CACHE_OFFSET3_ADDR                               MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_CACHE_OFFSET3_ADDR_SHIFT                         3
#define W218X_DSP1_PMB_CACHE_OFFSET3_UNK24                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_OFFSET3_UNK24_SHIFT                        24

/* Cacheable window 3 size; accesses are not checked against it */
#define W218X_DSP1_PMB_CACHE_SIZE3                                      0x125C
#define W218X_DSP1_PMB_CACHE_SIZE3_UNK0                                 MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE3_UNK0_SHIFT                           0
#define W218X_DSP1_PMB_CACHE_SIZE3_SIZE                                 MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_CACHE_SIZE3_SIZE_SHIFT                           3
#define W218X_DSP1_PMB_CACHE_SIZE3_UNK24                                MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_CACHE_SIZE3_UNK24_SHIFT                          24

/* Non-cacheable window 0 (DSP 0x8xxxxxxx, 0xAxxxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_NONCACHE_OFFSET0                                 0x1260
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK0                            MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK0_SHIFT                      0
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_ADDR                            MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_ADDR_SHIFT                      3
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK24                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_OFFSET0_UNK24_SHIFT                     24

/* Non-cacheable window 0 size; accesses are not checked against it */
#define W218X_DSP1_PMB_NONCACHE_SIZE0                                   0x1264
#define W218X_DSP1_PMB_NONCACHE_SIZE0_UNK0                              MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_SIZE0_UNK0_SHIFT                        0
#define W218X_DSP1_PMB_NONCACHE_SIZE0_SIZE                              MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_NONCACHE_SIZE0_SIZE_SHIFT                        3
#define W218X_DSP1_PMB_NONCACHE_SIZE0_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_SIZE0_UNK24_SHIFT                       24

/* Non-cacheable window 1 (DSP 0xCxxxxxxx, 0xExxxxxxx): base in ATI memory */
#define W218X_DSP1_PMB_NONCACHE_OFFSET1                                 0x1268
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK0                            MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK0_SHIFT                      0
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_ADDR                            MAKE_64BIT_MASK(3, 21)   // Base address bits 23:3
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_ADDR_SHIFT                      3
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK24                           MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_OFFSET1_UNK24_SHIFT                     24

/* Non-cacheable window 1 size; accesses are not checked against it */
#define W218X_DSP1_PMB_NONCACHE_SIZE1                                   0x126C
#define W218X_DSP1_PMB_NONCACHE_SIZE1_UNK0                              MAKE_64BIT_MASK(0, 3)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_SIZE1_UNK0_SHIFT                        0
#define W218X_DSP1_PMB_NONCACHE_SIZE1_SIZE                              MAKE_64BIT_MASK(3, 21)   // No effect: 0 does not close the window (ati-dsp-memory)
#define W218X_DSP1_PMB_NONCACHE_SIZE1_SIZE_SHIFT                        3
#define W218X_DSP1_PMB_NONCACHE_SIZE1_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_NONCACHE_SIZE1_UNK24_SHIFT                       24

/* Least distance between two DSP transfers of the ATI memory; registers are not delayed (ati-dsp-timing) */
#define W218X_DSP1_PMB_ACCESS_DELAY                                     0x127C
#define W218X_DSP1_PMB_ACCESS_DELAY_DELAY0                              MAKE_64BIT_MASK(0, 10)   // The larger field N allows a transfer every N + 1 cycles; the firmware writes 1
#define W218X_DSP1_PMB_ACCESS_DELAY_DELAY0_SHIFT                        0
#define W218X_DSP1_PMB_ACCESS_DELAY_UNK10                               MAKE_64BIT_MASK(10, 10)  // Writable, no visible effect
#define W218X_DSP1_PMB_ACCESS_DELAY_UNK10_SHIFT                         10
#define W218X_DSP1_PMB_ACCESS_DELAY_DELAY1                              MAKE_64BIT_MASK(20, 10)  // Same effect as DELAY0
#define W218X_DSP1_PMB_ACCESS_DELAY_DELAY1_SHIFT                        20
#define W218X_DSP1_PMB_ACCESS_DELAY_UNK30                               MAKE_64BIT_MASK(30, 2)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_PMB_ACCESS_DELAY_UNK30_SHIFT                         30

/* A read returns the state and takes the semaphore; a write with bit 0 of the value = 0 releases it, in any byte or halfword lane (ati-dsp-memory) */
#define W218X_DSP1_SEMAPHORE(n)                                         (0x1280 + ((n) * 0x4))
#define W218X_DSP1_SEMAPHORE_LOCKED                                     BIT(0)                   // The semaphore was already taken
#define W218X_DSP1_SEMAPHORE_LOCKED_SHIFT                               0
#define W218X_DSP1_SEMAPHORE_UNK1                                       MAKE_64BIT_MASK(1, 31)   // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_SEMAPHORE_UNK1_SHIFT                                 1

/* Read-only state of the instruction in DEBUG_UNK20 (ati-dsp-debug-registers) */
#define W218X_DSP1_DEBUG_UNK00                                          0x12C0
#define W218X_DSP1_DEBUG_UNK00_UNK0                                     MAKE_64BIT_MASK(0, 2)    // 0 in every sample
#define W218X_DSP1_DEBUG_UNK00_UNK0_SHIFT                               0
#define W218X_DSP1_DEBUG_UNK00_LOAD_WAIT                                BIT(2)                   // The core waits for a load
#define W218X_DSP1_DEBUG_UNK00_LOAD_WAIT_SHIFT                          2
#define W218X_DSP1_DEBUG_UNK00_UNK3                                     MAKE_64BIT_MASK(3, 3)    // 1 in every sample
#define W218X_DSP1_DEBUG_UNK00_UNK3_SHIFT                               3
#define W218X_DSP1_DEBUG_UNK00_DEST                                     MAKE_64BIT_MASK(6, 4)    // Register number that the instruction writes; its r field when it writes none
#define W218X_DSP1_DEBUG_UNK00_DEST_SHIFT                               6
#define W218X_DSP1_DEBUG_UNK00_UNK10                                    MAKE_64BIT_MASK(10, 22)  // 0 in every sample
#define W218X_DSP1_DEBUG_UNK00_UNK10_SHIFT                              10

/* Read-only value of the last register write (trace port data), at times 0 or a jump target, held while the core is frozen */
#define W218X_DSP1_DEBUG_TRACE_DATA                                     0x12C4
#define W218X_DSP1_DEBUG_TRACE_DATA_DATA                                MAKE_64BIT_MASK(0, 32)   // Value of the last register write
#define W218X_DSP1_DEBUG_TRACE_DATA_DATA_SHIFT                          0

/* Read-only fetch-stage PC, at times the address of a data access (ati-dsp-debug-registers); 0 in reset, 0x60000180 when released but stopped */
#define W218X_DSP1_DEBUG_PC_FETCH                                       0x12C8
#define W218X_DSP1_DEBUG_PC_FETCH_PC                                    MAKE_64BIT_MASK(0, 32)
#define W218X_DSP1_DEBUG_PC_FETCH_PC_SHIFT                              0

/* Read-only instruction word, constant in reset and while frozen (ati-dsp-debug-registers) */
#define W218X_DSP1_DEBUG_UNK20                                          0x12E0
#define W218X_DSP1_DEBUG_UNK20_INST                                     MAKE_64BIT_MASK(0, 24)   // Instruction at PC_EXECUTE. While the code bypasses the cache only its bytes inside of the 32-bit word at the PC are right, and none at a word boundary; the others keep one value per address, like an unused cache memory
#define W218X_DSP1_DEBUG_UNK20_INST_SHIFT                               0
#define W218X_DSP1_DEBUG_UNK20_STATE                                    MAKE_64BIT_MASK(24, 2)   // WAIT while the core waits for a load
#define W218X_DSP1_DEBUG_UNK20_STATE_SHIFT                              24
#define W218X_DSP1_DEBUG_UNK20_STATE_WAIT                               0x1000000
#define W218X_DSP1_DEBUG_UNK20_STATE_RUN                                0x2000000
#define W218X_DSP1_DEBUG_UNK20_UNK26                                    MAKE_64BIT_MASK(26, 6)   // 0 in every sample
#define W218X_DSP1_DEBUG_UNK20_UNK26_SHIFT                              26

/* Read-only PC of a later pipeline stage */
#define W218X_DSP1_DEBUG_PC_EXECUTE                                     0x12E4
#define W218X_DSP1_DEBUG_PC_EXECUTE_PC                                  MAKE_64BIT_MASK(0, 32)
#define W218X_DSP1_DEBUG_PC_EXECUTE_PC_SHIFT                            0

/* Read-only ATI memory address of the last transfer, a fetch or a data access (ati-dsp-debug-registers) */
#define W218X_DSP1_DEBUG_FETCH_ADDR                                     0x12F0
#define W218X_DSP1_DEBUG_FETCH_ADDR_ADDR                                MAKE_64BIT_MASK(0, 24)
#define W218X_DSP1_DEBUG_FETCH_ADDR_ADDR_SHIFT                          0
#define W218X_DSP1_DEBUG_FETCH_ADDR_IS_WRITE                            BIT(24)                  // Set for a data store
#define W218X_DSP1_DEBUG_FETCH_ADDR_IS_WRITE_SHIFT                      24
#define W218X_DSP1_DEBUG_FETCH_ADDR_UNK25                               MAKE_64BIT_MASK(25, 7)   // 0 in every sample
#define W218X_DSP1_DEBUG_FETCH_ADDR_UNK25_SHIFT                         25

/* Read-only, changes while the core runs */
#define W218X_DSP1_DEBUG_UNK34                                          0x12F4
#define W218X_DSP1_DEBUG_UNK34_UNK0                                     MAKE_64BIT_MASK(0, 2)    // Reads 1 after host writes of ones or zeros
#define W218X_DSP1_DEBUG_UNK34_UNK0_SHIFT                               0
#define W218X_DSP1_DEBUG_UNK34_UNK2                                     MAKE_64BIT_MASK(2, 6)    // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_DEBUG_UNK34_UNK2_SHIFT                               2
#define W218X_DSP1_DEBUG_UNK34_READ_COUNT                               MAKE_64BIT_MASK(8, 3)    // Counts the reads of this word by the host and the DSP, wraps after 7 (ati-dsp-debug-registers)
#define W218X_DSP1_DEBUG_UNK34_READ_COUNT_SHIFT                         8
#define W218X_DSP1_DEBUG_UNK34_UNK11                                    BIT(11)                  // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_DEBUG_UNK34_UNK11_SHIFT                              11
#define W218X_DSP1_DEBUG_UNK34_UNK12                                    MAKE_64BIT_MASK(12, 3)   // Counts bus transactions modulo 8; keeps its distance to CTRL_UNK18.UNK20 while the core stores nothing (ati-dsp-debug-registers)
#define W218X_DSP1_DEBUG_UNK34_UNK12_SHIFT                              12
#define W218X_DSP1_DEBUG_UNK34_UNK15                                    MAKE_64BIT_MASK(15, 17)  // Reads 0 after host writes of ones or zeros
#define W218X_DSP1_DEBUG_UNK34_UNK15_SHIFT                              15

/* Read-only address of the last bus transaction, fetch or data */
#define W218X_DSP1_DEBUG_BUS_ADDR                                       0x12F8
#define W218X_DSP1_DEBUG_BUS_ADDR_ADDR                                  MAKE_64BIT_MASK(0, 32)
#define W218X_DSP1_DEBUG_BUS_ADDR_ADDR_SHIFT                            0

/* Writable, reset 0xFF000010; changes nothing in the other DEBUG words */
#define W218X_DSP1_DEBUG_UNK3C                                          0x12FC
#define W218X_DSP1_DEBUG_UNK3C_UNK0                                     MAKE_64BIT_MASK(0, 32)   // Writable, reset 0xFF000010
#define W218X_DSP1_DEBUG_UNK3C_UNK0_SHIFT                               0

/* VIP channel configuration */
#define W218X_RTDMA_VIP_BUF                                             0x1308
#define W218X_RTDMA_VIP_BUF_NUM_OF_BUF                                  MAKE_64BIT_MASK(0, 2)    // Marvin map; writable on the W2182
#define W218X_RTDMA_VIP_BUF_NUM_OF_BUF_SHIFT                            0
#define W218X_RTDMA_VIP_BUF_START_BUF                                   MAKE_64BIT_MASK(2, 2)    // Buffer of the first frame after the start (ati-vip)
#define W218X_RTDMA_VIP_BUF_START_BUF_SHIFT                             2
#define W218X_RTDMA_VIP_BUF_NUM_OF_PLANES                               MAKE_64BIT_MASK(4, 2)    // Marvin map; writable on the W2182
#define W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_SHIFT                         4
#define W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PACKED                        0x0
#define W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_SEMI_PLANAR                   0x10
#define W218X_RTDMA_VIP_BUF_NUM_OF_PLANES_PLANAR                        0x20
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT                                  MAKE_64BIT_MASK(6, 2)    // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT_SHIFT                            6
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT_YUV422                           0x0
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT_YUV420                           0x40
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT_RGB16                            0x80
#define W218X_RTDMA_VIP_BUF_BUF_FORMAT_RGB8                             0xC0
#define W218X_RTDMA_VIP_BUF_Y_ONLY_LINE                                 BIT(8)                   // No effect on a capture
#define W218X_RTDMA_VIP_BUF_Y_ONLY_LINE_SHIFT                           8
#define W218X_RTDMA_VIP_BUF_MIRROR                                      BIT(9)                   // Pixels go left from the pointer (ati-vip-window)
#define W218X_RTDMA_VIP_BUF_MIRROR_SHIFT                                9
#define W218X_RTDMA_VIP_BUF_FLIP                                        BIT(10)                  // Lines go up from the pointer (ati-vip-window)
#define W218X_RTDMA_VIP_BUF_FLIP_SHIFT                                  10
#define W218X_RTDMA_VIP_BUF_UNK11                                       MAKE_64BIT_MASK(11, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF_UNK11_SHIFT                                 11
#define W218X_RTDMA_VIP_BUF_SKIP_BUSY                                   BIT(13)                  // Fill only buffers that are free in BUF_STATUS.BUSY; with all of them busy the frame is dropped (ati-vip, ati-image-path-camera)
#define W218X_RTDMA_VIP_BUF_SKIP_BUSY_SHIFT                             13
#define W218X_RTDMA_VIP_BUF_DROP_BUSY                                   BIT(14)                  // With SKIP_BUSY: write over the last buffer while the others are busy and publish it with the first frame that finds a free one (ati-image-path-camera)
#define W218X_RTDMA_VIP_BUF_DROP_BUSY_SHIFT                             14
#define W218X_RTDMA_VIP_BUF_BUSY_INIT                                   MAKE_64BIT_MASK(15, 4)   // Buffers that become busy with the first filled one; the firmware marks buffers 2 and 3
#define W218X_RTDMA_VIP_BUF_BUSY_INIT_SHIFT                             15
#define W218X_RTDMA_VIP_BUF_UNK19                                       MAKE_64BIT_MASK(19, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF_UNK19_SHIFT                                 19

/* Buffer 0 Y plane address; the channel takes all plane addresses when a capture starts (ati-vip-window) */
#define W218X_RTDMA_VIP_BUF0_Y_PNTR                                     0x130C
#define W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF0_Y_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF0_Y_PNTR_UNK24_SHIFT                         24

/* Buffer 0 U plane address */
#define W218X_RTDMA_VIP_BUF0_U_PNTR                                     0x1310
#define W218X_RTDMA_VIP_BUF0_U_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF0_U_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF0_U_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF0_U_PNTR_UNK24_SHIFT                         24

/* Buffer 0 V plane address */
#define W218X_RTDMA_VIP_BUF0_V_PNTR                                     0x1314
#define W218X_RTDMA_VIP_BUF0_V_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF0_V_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF0_V_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF0_V_PNTR_UNK24_SHIFT                         24

/* Buffer 1 Y plane address */
#define W218X_RTDMA_VIP_BUF1_Y_PNTR                                     0x1318
#define W218X_RTDMA_VIP_BUF1_Y_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF1_Y_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF1_Y_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF1_Y_PNTR_UNK24_SHIFT                         24

/* Buffer 1 U plane address */
#define W218X_RTDMA_VIP_BUF1_U_PNTR                                     0x131C
#define W218X_RTDMA_VIP_BUF1_U_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF1_U_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF1_U_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF1_U_PNTR_UNK24_SHIFT                         24

/* Buffer 1 V plane address */
#define W218X_RTDMA_VIP_BUF1_V_PNTR                                     0x1320
#define W218X_RTDMA_VIP_BUF1_V_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF1_V_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF1_V_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF1_V_PNTR_UNK24_SHIFT                         24

/* Buffer 2 Y plane address */
#define W218X_RTDMA_VIP_BUF2_Y_PNTR                                     0x1324
#define W218X_RTDMA_VIP_BUF2_Y_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF2_Y_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF2_Y_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF2_Y_PNTR_UNK24_SHIFT                         24

/* Buffer 2 U plane address */
#define W218X_RTDMA_VIP_BUF2_U_PNTR                                     0x1328
#define W218X_RTDMA_VIP_BUF2_U_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF2_U_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF2_U_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF2_U_PNTR_UNK24_SHIFT                         24

/* Buffer 2 V plane address */
#define W218X_RTDMA_VIP_BUF2_V_PNTR                                     0x132C
#define W218X_RTDMA_VIP_BUF2_V_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF2_V_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF2_V_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF2_V_PNTR_UNK24_SHIFT                         24

/* Buffer 3 Y plane address */
#define W218X_RTDMA_VIP_BUF3_Y_PNTR                                     0x1330
#define W218X_RTDMA_VIP_BUF3_Y_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF3_Y_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF3_Y_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF3_Y_PNTR_UNK24_SHIFT                         24

/* Buffer 3 U plane address */
#define W218X_RTDMA_VIP_BUF3_U_PNTR                                     0x1334
#define W218X_RTDMA_VIP_BUF3_U_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF3_U_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF3_U_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF3_U_PNTR_UNK24_SHIFT                         24

/* Buffer 3 V plane address */
#define W218X_RTDMA_VIP_BUF3_V_PNTR                                     0x1338
#define W218X_RTDMA_VIP_BUF3_V_PNTR_PNTR                                MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF3_V_PNTR_PNTR_SHIFT                          0
#define W218X_RTDMA_VIP_BUF3_V_PNTR_UNK24                               MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF3_V_PNTR_UNK24_SHIFT                         24

/* Pitch */
#define W218X_RTDMA_VIP_BUF_PITCH                                       0x133C
#define W218X_RTDMA_VIP_BUF_PITCH_PITCH                                 MAKE_64BIT_MASK(0, 13)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VIP_BUF_PITCH_PITCH_SHIFT                           0
#define W218X_RTDMA_VIP_BUF_PITCH_UNK13                                 MAKE_64BIT_MASK(13, 19)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BUF_PITCH_UNK13_SHIFT                           13

/* Plane size minus 1 */
#define W218X_RTDMA_VIP_PLANE_SIZE                                      0x1340
#define W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE                          MAKE_64BIT_MASK(0, 12)   // Marvin map; writable on the W2182
#define W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE_SHIFT                    0
#define W218X_RTDMA_VIP_PLANE_SIZE_UNK12                                MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_PLANE_SIZE_UNK12_SHIFT                          12
#define W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE                          MAKE_64BIT_MASK(16, 12)  // Marvin map; writable on the W2182
#define W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE_SHIFT                    16
#define W218X_RTDMA_VIP_PLANE_SIZE_UNK28                                MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_PLANE_SIZE_UNK28_SHIFT                          28

/* Block count minus 1 */
#define W218X_RTDMA_VIP_BLOCK_SIZE                                      0x1344
#define W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE                          MAKE_64BIT_MASK(0, 12)   // Pixels per block minus 1; a block takes whole dwords of the stream for every plane, other sizes than multiples of the stream block lose data (ati-vip-port, ati-vip-window)
#define W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE_SHIFT                    0
#define W218X_RTDMA_VIP_BLOCK_SIZE_UNK12                                MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BLOCK_SIZE_UNK12_SHIFT                          12
#define W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE                          MAKE_64BIT_MASK(16, 12)  // Marvin map; reads 0 after writes on the W2182
#define W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE_SHIFT                    16
#define W218X_RTDMA_VIP_BLOCK_SIZE_UNK28                                MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_BLOCK_SIZE_UNK28_SHIFT                          28

/* Watermark */
#define W218X_RTDMA_VIP_WATERMARK                                       0x1348
#define W218X_RTDMA_VIP_WATERMARK_WATERMARK                             MAKE_64BIT_MASK(0, 8)    // No value from 0 to 15 changes a capture
#define W218X_RTDMA_VIP_WATERMARK_WATERMARK_SHIFT                       0
#define W218X_RTDMA_VIP_WATERMARK_UNK8                                  MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_WATERMARK_UNK8_SHIFT                            8

/* Interrupt control */
#define W218X_RTDMA_VIP_INT_CNTRL                                       0x134C
#define W218X_RTDMA_VIP_INT_CNTRL_INT_EN                                BIT(0)                   // Raise the interrupt together with STA_ACK.INT_STA (ati-irq-media)
#define W218X_RTDMA_VIP_INT_CNTRL_INT_EN_SHIFT                          0
#define W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF                        MAKE_64BIT_MASK(1, 2)    // Set STA_ACK.INT_STA when the 2-bit count of finished buffers equals this value, then restart the count; only SOFT_RESET_JPEG clears it (ati-irq-media)
#define W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF_SHIFT                  1
#define W218X_RTDMA_VIP_INT_CNTRL_UNK3                                  MAKE_64BIT_MASK(3, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_INT_CNTRL_UNK3_SHIFT                            3
#define W218X_RTDMA_VIP_INT_CNTRL_INT_IDLE                              BIT(8)                   // Raise the interrupt when the channel becomes idle: after every image, a one-frame capture or a stopped capture (ati-irq-media)
#define W218X_RTDMA_VIP_INT_CNTRL_INT_IDLE_SHIFT                        8
#define W218X_RTDMA_VIP_INT_CNTRL_UNK9                                  MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_INT_CNTRL_UNK9_SHIFT                            9

/* Status; writing 1 acknowledges */
#define W218X_RTDMA_VIP_STA_ACK                                         0x1350
#define W218X_RTDMA_VIP_STA_ACK_INT_STA                                 BIT(0)                   // A buffer is finished; set without INT_CNTRL.INT_EN too
#define W218X_RTDMA_VIP_STA_ACK_INT_STA_SHIFT                           0
#define W218X_RTDMA_VIP_STA_ACK_BUF0_STA                                BIT(1)                   // Buffer 0 finished
#define W218X_RTDMA_VIP_STA_ACK_BUF0_STA_SHIFT                          1
#define W218X_RTDMA_VIP_STA_ACK_BUF1_STA                                BIT(2)                   // Buffer 1 finished
#define W218X_RTDMA_VIP_STA_ACK_BUF1_STA_SHIFT                          2
#define W218X_RTDMA_VIP_STA_ACK_BUF2_STA                                BIT(3)                   // Buffer 2 finished
#define W218X_RTDMA_VIP_STA_ACK_BUF2_STA_SHIFT                          3
#define W218X_RTDMA_VIP_STA_ACK_BUF3_STA                                BIT(4)                   // Buffer 3 finished
#define W218X_RTDMA_VIP_STA_ACK_BUF3_STA_SHIFT                          4
#define W218X_RTDMA_VIP_STA_ACK_INT_BUF                                 MAKE_64BIT_MASK(5, 2)    // Buffer finished last
#define W218X_RTDMA_VIP_STA_ACK_INT_BUF_SHIFT                           5
#define W218X_RTDMA_VIP_STA_ACK_INT_TAG                                 BIT(7)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_RTDMA_VIP_STA_ACK_INT_TAG_SHIFT                           7
#define W218X_RTDMA_VIP_STA_ACK_IDLE                                    BIT(8)                   // Channel idle
#define W218X_RTDMA_VIP_STA_ACK_IDLE_SHIFT                              8
#define W218X_RTDMA_VIP_STA_ACK_BUF_DONE                                BIT(9)                   // Set with the first buffer finished after the channel left IDLE; the next buffers of a running capture do not set it again (ati-image-path-camera); the firmware acknowledges it apart from the other bits
#define W218X_RTDMA_VIP_STA_ACK_BUF_DONE_SHIFT                          9
#define W218X_RTDMA_VIP_STA_ACK_UNK10                                   BIT(10)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_STA_ACK_UNK10_SHIFT                             10
#define W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT                             MAKE_64BIT_MASK(11, 5)   // Buffers finished since the channel reset, wraps
#define W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT_SHIFT                       11
#define W218X_RTDMA_VIP_STA_ACK_UNK16                                   MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VIP_STA_ACK_UNK16_SHIFT                             16

/* VP write channel configuration */
#define W218X_RTDMA_VP_WR_BUF                                           0x1354
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_BUF                                MAKE_64BIT_MASK(0, 2)    // No effect on images started by RTDMA_CNTL.START (ati-image-path-buffers)
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_BUF_SHIFT                          0
#define W218X_RTDMA_VP_WR_BUF_START_BUF                                 MAKE_64BIT_MASK(2, 2)    // Buffer of every image started by RTDMA_CNTL.START (ati-image-path-buffers)
#define W218X_RTDMA_VP_WR_BUF_START_BUF_SHIFT                           2
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES                             MAKE_64BIT_MASK(4, 2)    // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_SHIFT                       4
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PACKED                      0x0
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_SEMI_PLANAR                 0x10
#define W218X_RTDMA_VP_WR_BUF_NUM_OF_PLANES_PLANAR                      0x20
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT                                MAKE_64BIT_MASK(6, 2)    // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_SHIFT                          6
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV422                         0x0
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_YUV420                         0x40
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB16                          0x80
#define W218X_RTDMA_VP_WR_BUF_BUF_FORMAT_RGB8                           0xC0
#define W218X_RTDMA_VP_WR_BUF_Y_ONLY_LINE                               BIT(8)                   // No effect on preview, encoder and coefficients (ati-image-path-control)
#define W218X_RTDMA_VP_WR_BUF_Y_ONLY_LINE_SHIFT                         8
#define W218X_RTDMA_VP_WR_BUF_MIRROR                                    BIT(9)                   // Pixels go left from the pointer (ati-image-path-formats)
#define W218X_RTDMA_VP_WR_BUF_MIRROR_SHIFT                              9
#define W218X_RTDMA_VP_WR_BUF_FLIP                                      MAKE_64BIT_MASK(10, 3)   // The three bits combine by XOR, also with MIRROR (ati-image-path-formats)
#define W218X_RTDMA_VP_WR_BUF_FLIP_SHIFT                                10
#define W218X_RTDMA_VP_WR_BUF_FLIP_VERTICAL                             0x400
#define W218X_RTDMA_VP_WR_BUF_FLIP_MIRROR_COLUMNS                       0x800
#define W218X_RTDMA_VP_WR_BUF_FLIP_ROTATE_180                           0x1000
#define W218X_RTDMA_VP_WR_BUF_SKIP_BUSY                                 BIT(13)                  // Skip the images of a chain that find both buffers busy, instead of writing over the oldest one (ati-video-pipe)
#define W218X_RTDMA_VP_WR_BUF_SKIP_BUSY_SHIFT                           13
#define W218X_RTDMA_VP_WR_BUF_DROP_BUSY                                 BIT(14)                  // With SKIP_BUSY: write over the last image while the other buffer is busy and publish it with the next free buffer (ati-video-pipe); a single image is dropped when all four buffers are busy, otherwise it goes to START_BUF (ati-vip)
#define W218X_RTDMA_VP_WR_BUF_DROP_BUSY_SHIFT                           14
#define W218X_RTDMA_VP_WR_BUF_BUSY_INIT                                 MAKE_64BIT_MASK(15, 4)   // Buffers that become busy with every image started by RTDMA_CNTL.START (ati-image-path-buffers); the firmware marks buffers 2 and 3
#define W218X_RTDMA_VP_WR_BUF_BUSY_INIT_SHIFT                           15
#define W218X_RTDMA_VP_WR_BUF_UNK19                                     MAKE_64BIT_MASK(19, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF_UNK19_SHIFT                               19

/* Buffer 0 Y plane address */
#define W218X_RTDMA_VP_WR_BUF0_Y_PNTR                                   0x1358
#define W218X_RTDMA_VP_WR_BUF0_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF0_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF0_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF0_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 0 U plane address */
#define W218X_RTDMA_VP_WR_BUF0_U_PNTR                                   0x135C
#define W218X_RTDMA_VP_WR_BUF0_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF0_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF0_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF0_U_PNTR_UNK24_SHIFT                       24

/* Buffer 0 V plane address */
#define W218X_RTDMA_VP_WR_BUF0_V_PNTR                                   0x1360
#define W218X_RTDMA_VP_WR_BUF0_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF0_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF0_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF0_V_PNTR_UNK24_SHIFT                       24

/* Buffer 1 Y plane address */
#define W218X_RTDMA_VP_WR_BUF1_Y_PNTR                                   0x1364
#define W218X_RTDMA_VP_WR_BUF1_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF1_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF1_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF1_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 1 U plane address */
#define W218X_RTDMA_VP_WR_BUF1_U_PNTR                                   0x1368
#define W218X_RTDMA_VP_WR_BUF1_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF1_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF1_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF1_U_PNTR_UNK24_SHIFT                       24

/* Buffer 1 V plane address */
#define W218X_RTDMA_VP_WR_BUF1_V_PNTR                                   0x136C
#define W218X_RTDMA_VP_WR_BUF1_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF1_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF1_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF1_V_PNTR_UNK24_SHIFT                       24

/* Buffer 2 Y plane address */
#define W218X_RTDMA_VP_WR_BUF2_Y_PNTR                                   0x1370
#define W218X_RTDMA_VP_WR_BUF2_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF2_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF2_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF2_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 2 U plane address */
#define W218X_RTDMA_VP_WR_BUF2_U_PNTR                                   0x1374
#define W218X_RTDMA_VP_WR_BUF2_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF2_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF2_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF2_U_PNTR_UNK24_SHIFT                       24

/* Buffer 2 V plane address */
#define W218X_RTDMA_VP_WR_BUF2_V_PNTR                                   0x1378
#define W218X_RTDMA_VP_WR_BUF2_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF2_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF2_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF2_V_PNTR_UNK24_SHIFT                       24

/* Buffer 3 Y plane address */
#define W218X_RTDMA_VP_WR_BUF3_Y_PNTR                                   0x137C
#define W218X_RTDMA_VP_WR_BUF3_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF3_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF3_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF3_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 3 U plane address */
#define W218X_RTDMA_VP_WR_BUF3_U_PNTR                                   0x1380
#define W218X_RTDMA_VP_WR_BUF3_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF3_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF3_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF3_U_PNTR_UNK24_SHIFT                       24

/* Buffer 3 V plane address */
#define W218X_RTDMA_VP_WR_BUF3_V_PNTR                                   0x1384
#define W218X_RTDMA_VP_WR_BUF3_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF3_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_WR_BUF3_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF3_V_PNTR_UNK24_SHIFT                       24

/* Pitch */
#define W218X_RTDMA_VP_WR_BUF_PITCH                                     0x1388
#define W218X_RTDMA_VP_WR_BUF_PITCH_PITCH                               MAKE_64BIT_MASK(0, 13)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BUF_PITCH_PITCH_SHIFT                         0
#define W218X_RTDMA_VP_WR_BUF_PITCH_UNK13                               MAKE_64BIT_MASK(13, 19)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BUF_PITCH_UNK13_SHIFT                         13

/* Plane size minus 1 */
#define W218X_RTDMA_VP_WR_PLANE_SIZE                                    0x138C
#define W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_HSIZE                        MAKE_64BIT_MASK(0, 12)   // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_HSIZE_SHIFT                  0
#define W218X_RTDMA_VP_WR_PLANE_SIZE_UNK12                              MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_PLANE_SIZE_UNK12_SHIFT                        12
#define W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_VSIZE                        MAKE_64BIT_MASK(16, 12)  // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_WR_PLANE_SIZE_PLANE_VSIZE_SHIFT                  16
#define W218X_RTDMA_VP_WR_PLANE_SIZE_UNK28                              MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_PLANE_SIZE_UNK28_SHIFT                        28

/* Block size minus 1 */
#define W218X_RTDMA_VP_WR_BLOCK_SIZE                                    0x1390
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_HSIZE                        MAKE_64BIT_MASK(0, 12)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_HSIZE_SHIFT                  0
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK12                              MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK12_SHIFT                        12
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_VSIZE                        MAKE_64BIT_MASK(16, 12)  // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_BLOCK_VSIZE_SHIFT                  16
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK28                              MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_BLOCK_SIZE_UNK28_SHIFT                        28

/* Watermark */
#define W218X_RTDMA_VP_WR_WATERMARK                                     0x1394
#define W218X_RTDMA_VP_WR_WATERMARK_WATERMARK                           MAKE_64BIT_MASK(0, 8)    // Only 8 gives a right image and stream; others damage the data or stop the path
#define W218X_RTDMA_VP_WR_WATERMARK_WATERMARK_SHIFT                     0
#define W218X_RTDMA_VP_WR_WATERMARK_UNK8                                MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_WATERMARK_UNK8_SHIFT                          8

/* Enable, bits 0 and 8 */
#define W218X_RTDMA_VP_WR_INT_CNTRL                                     0x1398
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_EN                              BIT(0)                   // Raise the interrupt together with STA_ACK.INT_STA (ati-image-path-buffers)
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_EN_SHIFT                        0
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_NUM_OF_BUF                      MAKE_64BIT_MASK(1, 2)    // Set STA_ACK.INT_STA when the 2-bit count of finished buffers equals this value, then restart the count; only SOFT_RESET_JPEG clears it (ati-irq-media)
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_NUM_OF_BUF_SHIFT                1
#define W218X_RTDMA_VP_WR_INT_CNTRL_UNK3                                MAKE_64BIT_MASK(3, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_INT_CNTRL_UNK3_SHIFT                          3
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_IDLE                            BIT(8)                   // Raise the interrupt when the channel becomes idle: after every image, a one-frame capture or a stopped capture (ati-irq-media)
#define W218X_RTDMA_VP_WR_INT_CNTRL_INT_IDLE_SHIFT                      8
#define W218X_RTDMA_VP_WR_INT_CNTRL_UNK9                                MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_INT_CNTRL_UNK9_SHIFT                          9

/* Status; writing 1 acknowledges */
#define W218X_RTDMA_VP_WR_STA_ACK                                       0x139C
#define W218X_RTDMA_VP_WR_STA_ACK_INT_STA                               BIT(0)                   // A buffer is finished; set without INT_CNTRL.INT_EN too
#define W218X_RTDMA_VP_WR_STA_ACK_INT_STA_SHIFT                         0
#define W218X_RTDMA_VP_WR_STA_ACK_BUF0_STA                              BIT(1)                   // Buffer 0 finished
#define W218X_RTDMA_VP_WR_STA_ACK_BUF0_STA_SHIFT                        1
#define W218X_RTDMA_VP_WR_STA_ACK_BUF1_STA                              BIT(2)                   // Buffer 1 finished
#define W218X_RTDMA_VP_WR_STA_ACK_BUF1_STA_SHIFT                        2
#define W218X_RTDMA_VP_WR_STA_ACK_BUF2_STA                              BIT(3)                   // Buffer 2 finished
#define W218X_RTDMA_VP_WR_STA_ACK_BUF2_STA_SHIFT                        3
#define W218X_RTDMA_VP_WR_STA_ACK_BUF3_STA                              BIT(4)                   // Buffer 3 finished
#define W218X_RTDMA_VP_WR_STA_ACK_BUF3_STA_SHIFT                        4
#define W218X_RTDMA_VP_WR_STA_ACK_INT_BUF                               MAKE_64BIT_MASK(5, 2)    // Buffer finished last
#define W218X_RTDMA_VP_WR_STA_ACK_INT_BUF_SHIFT                         5
#define W218X_RTDMA_VP_WR_STA_ACK_INT_TAG                               BIT(7)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_RTDMA_VP_WR_STA_ACK_INT_TAG_SHIFT                         7
#define W218X_RTDMA_VP_WR_STA_ACK_IDLE                                  BIT(8)                   // Channel idle
#define W218X_RTDMA_VP_WR_STA_ACK_IDLE_SHIFT                            8
#define W218X_RTDMA_VP_WR_STA_ACK_BUF_DONE                              BIT(9)                   // Set with the first buffer finished after the channel left IDLE; the next buffers of a running capture do not set it again (ati-image-path-camera); the firmware acknowledges it apart from the other bits
#define W218X_RTDMA_VP_WR_STA_ACK_BUF_DONE_SHIFT                        9
#define W218X_RTDMA_VP_WR_STA_ACK_UNK10                                 BIT(10)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_STA_ACK_UNK10_SHIFT                           10
#define W218X_RTDMA_VP_WR_STA_ACK_FRAME_COUNT                           MAKE_64BIT_MASK(11, 5)   // Buffers finished since the channel reset, wraps
#define W218X_RTDMA_VP_WR_STA_ACK_FRAME_COUNT_SHIFT                     11
#define W218X_RTDMA_VP_WR_STA_ACK_UNK16                                 MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_WR_STA_ACK_UNK16_SHIFT                           16

/* VP read channel configuration; bit 14 FIFO mode */
#define W218X_RTDMA_VP_RD_BUF                                           0x13A0
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_BUF                                MAKE_64BIT_MASK(0, 2)    // No effect after a host START; with FOLLOW_VIP the buffers of channel 0 are read (ati-image-path-buffers, ati-image-path-camera)
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_BUF_SHIFT                          0
#define W218X_RTDMA_VP_RD_BUF_START_BUF                                 MAKE_64BIT_MASK(2, 2)    // No effect after a host START (ati-image-path-buffers)
#define W218X_RTDMA_VP_RD_BUF_START_BUF_SHIFT                           2
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES                             MAKE_64BIT_MASK(4, 2)    // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_SHIFT                       4
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_PACKED                      0x0
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_SEMI_PLANAR                 0x10
#define W218X_RTDMA_VP_RD_BUF_NUM_OF_PLANES_PLANAR                      0x20
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT                                MAKE_64BIT_MASK(6, 2)    // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_SHIFT                          6
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_YUV422                         0x0
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_YUV420                         0x40
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_RGB16                          0x80
#define W218X_RTDMA_VP_RD_BUF_BUF_FORMAT_RGB8                           0xC0
#define W218X_RTDMA_VP_RD_BUF_Y_ONLY_LINE                               BIT(8)                   // No effect on preview, encoder and coefficients (ati-image-path-control)
#define W218X_RTDMA_VP_RD_BUF_Y_ONLY_LINE_SHIFT                         8
#define W218X_RTDMA_VP_RD_BUF_MIRROR                                    BIT(9)                   // Pixels go left from the pointer (ati-image-path-formats)
#define W218X_RTDMA_VP_RD_BUF_MIRROR_SHIFT                              9
#define W218X_RTDMA_VP_RD_BUF_FLIP_VERTICAL                             BIT(10)                  // Lines go up from the pointer (ati-image-path-formats); INIT_AUTO in the Marvin map
#define W218X_RTDMA_VP_RD_BUF_FLIP_VERTICAL_SHIFT                       10
#define W218X_RTDMA_VP_RD_BUF_UNK11                                     MAKE_64BIT_MASK(11, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF_UNK11_SHIFT                               11
#define W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP                                BIT(13)                  // Channels 1 and 2 process every buffer that the VIP fills, without RTDMA_CNTL.START
#define W218X_RTDMA_VP_RD_BUF_FOLLOW_VIP_SHIFT                          13
#define W218X_RTDMA_VP_RD_BUF_FIFO_MODE                                 BIT(14)                  // Read the buffers of the VIP in turn instead of one plane
#define W218X_RTDMA_VP_RD_BUF_FIFO_MODE_SHIFT                           14
#define W218X_RTDMA_VP_RD_BUF_UNK15                                     BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF_UNK15_SHIFT                               15
#define W218X_RTDMA_VP_RD_BUF_UNK16                                     MAKE_64BIT_MASK(16, 6)   // Line pairs read from every buffer that the VIP fills in FIFO_MODE, half of the buffer height; 0 or half of the image height reads the whole plane (ati-video-pipe)
#define W218X_RTDMA_VP_RD_BUF_UNK16_SHIFT                               16
#define W218X_RTDMA_VP_RD_BUF_UNK22                                     MAKE_64BIT_MASK(22, 10)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF_UNK22_SHIFT                               22

/* Buffer 0 Y plane address */
#define W218X_RTDMA_VP_RD_BUF0_Y_PNTR                                   0x13A4
#define W218X_RTDMA_VP_RD_BUF0_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF0_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF0_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF0_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 0 U plane address */
#define W218X_RTDMA_VP_RD_BUF0_U_PNTR                                   0x13A8
#define W218X_RTDMA_VP_RD_BUF0_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF0_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF0_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF0_U_PNTR_UNK24_SHIFT                       24

/* Buffer 0 V plane address */
#define W218X_RTDMA_VP_RD_BUF0_V_PNTR                                   0x13AC
#define W218X_RTDMA_VP_RD_BUF0_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF0_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF0_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF0_V_PNTR_UNK24_SHIFT                       24

/* Buffer 1 Y plane address */
#define W218X_RTDMA_VP_RD_BUF1_Y_PNTR                                   0x13B0
#define W218X_RTDMA_VP_RD_BUF1_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF1_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF1_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF1_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 1 U plane address */
#define W218X_RTDMA_VP_RD_BUF1_U_PNTR                                   0x13B4
#define W218X_RTDMA_VP_RD_BUF1_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF1_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF1_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF1_U_PNTR_UNK24_SHIFT                       24

/* Buffer 1 V plane address */
#define W218X_RTDMA_VP_RD_BUF1_V_PNTR                                   0x13B8
#define W218X_RTDMA_VP_RD_BUF1_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF1_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF1_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF1_V_PNTR_UNK24_SHIFT                       24

/* Buffer 2 Y plane address */
#define W218X_RTDMA_VP_RD_BUF2_Y_PNTR                                   0x13BC
#define W218X_RTDMA_VP_RD_BUF2_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF2_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF2_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF2_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 2 U plane address */
#define W218X_RTDMA_VP_RD_BUF2_U_PNTR                                   0x13C0
#define W218X_RTDMA_VP_RD_BUF2_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF2_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF2_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF2_U_PNTR_UNK24_SHIFT                       24

/* Buffer 2 V plane address */
#define W218X_RTDMA_VP_RD_BUF2_V_PNTR                                   0x13C4
#define W218X_RTDMA_VP_RD_BUF2_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF2_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF2_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF2_V_PNTR_UNK24_SHIFT                       24

/* Buffer 3 Y plane address */
#define W218X_RTDMA_VP_RD_BUF3_Y_PNTR                                   0x13C8
#define W218X_RTDMA_VP_RD_BUF3_Y_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF3_Y_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF3_Y_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF3_Y_PNTR_UNK24_SHIFT                       24

/* Buffer 3 U plane address */
#define W218X_RTDMA_VP_RD_BUF3_U_PNTR                                   0x13CC
#define W218X_RTDMA_VP_RD_BUF3_U_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF3_U_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF3_U_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF3_U_PNTR_UNK24_SHIFT                       24

/* Buffer 3 V plane address */
#define W218X_RTDMA_VP_RD_BUF3_V_PNTR                                   0x13D0
#define W218X_RTDMA_VP_RD_BUF3_V_PNTR_PNTR                              MAKE_64BIT_MASK(0, 24)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF3_V_PNTR_PNTR_SHIFT                        0
#define W218X_RTDMA_VP_RD_BUF3_V_PNTR_UNK24                             MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF3_V_PNTR_UNK24_SHIFT                       24

/* Pitch */
#define W218X_RTDMA_VP_RD_BUF_PITCH                                     0x13D4
#define W218X_RTDMA_VP_RD_BUF_PITCH_PITCH                               MAKE_64BIT_MASK(0, 13)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BUF_PITCH_PITCH_SHIFT                         0
#define W218X_RTDMA_VP_RD_BUF_PITCH_UNK13                               MAKE_64BIT_MASK(13, 19)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BUF_PITCH_UNK13_SHIFT                         13

/* Plane size minus 1 */
#define W218X_RTDMA_VP_RD_PLANE_SIZE                                    0x13D8
#define W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_HSIZE                        MAKE_64BIT_MASK(0, 12)   // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_HSIZE_SHIFT                  0
#define W218X_RTDMA_VP_RD_PLANE_SIZE_UNK12                              MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_PLANE_SIZE_UNK12_SHIFT                        12
#define W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_VSIZE                        MAKE_64BIT_MASK(16, 12)  // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_RD_PLANE_SIZE_PLANE_VSIZE_SHIFT                  16
#define W218X_RTDMA_VP_RD_PLANE_SIZE_UNK28                              MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_PLANE_SIZE_UNK28_SHIFT                        28

/* Block size minus 1 */
#define W218X_RTDMA_VP_RD_BLOCK_SIZE                                    0x13DC
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_HSIZE                        MAKE_64BIT_MASK(0, 12)   // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_HSIZE_SHIFT                  0
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK12                              MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK12_SHIFT                        12
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_VSIZE                        MAKE_64BIT_MASK(16, 12)  // Marvin map; partly writable on the W2182
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_BLOCK_VSIZE_SHIFT                  16
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK28                              MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_BLOCK_SIZE_UNK28_SHIFT                        28

/* Watermark */
#define W218X_RTDMA_VP_RD_WATERMARK                                     0x13E0
#define W218X_RTDMA_VP_RD_WATERMARK_WATERMARK                           MAKE_64BIT_MASK(0, 8)    // 1 to 8 work, other values lose data (ati-image-path-control)
#define W218X_RTDMA_VP_RD_WATERMARK_WATERMARK_SHIFT                     0
#define W218X_RTDMA_VP_RD_WATERMARK_UNK8                                MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_WATERMARK_UNK8_SHIFT                          8

/* Enable */
#define W218X_RTDMA_VP_RD_INT_CNTRL                                     0x13E4
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_EN                              BIT(0)                   // Marvin map; writable on the W2182
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_EN_SHIFT                        0
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_NUM_OF_BUF                      MAKE_64BIT_MASK(1, 2)    // INT_STA and the interrupt come after N + 1 images (ati-image-path-buffers)
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_NUM_OF_BUF_SHIFT                1
#define W218X_RTDMA_VP_RD_INT_CNTRL_UNK3                                MAKE_64BIT_MASK(3, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_INT_CNTRL_UNK3_SHIFT                          3
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_IDLE                            BIT(8)                   // Raise the interrupt when the channel becomes idle: after every image, a one-frame capture or a stopped capture (ati-irq-media)
#define W218X_RTDMA_VP_RD_INT_CNTRL_INT_IDLE_SHIFT                      8
#define W218X_RTDMA_VP_RD_INT_CNTRL_UNK9                                MAKE_64BIT_MASK(9, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_INT_CNTRL_UNK9_SHIFT                          9

/* Status; writing 1 acknowledges */
#define W218X_RTDMA_VP_RD_STA_ACK                                       0x13E8
#define W218X_RTDMA_VP_RD_STA_ACK_INT_STA                               BIT(0)                   // A buffer is finished; set without INT_CNTRL.INT_EN too
#define W218X_RTDMA_VP_RD_STA_ACK_INT_STA_SHIFT                         0
#define W218X_RTDMA_VP_RD_STA_ACK_BUF0_STA                              BIT(1)                   // Buffer 0 finished
#define W218X_RTDMA_VP_RD_STA_ACK_BUF0_STA_SHIFT                        1
#define W218X_RTDMA_VP_RD_STA_ACK_BUF1_STA                              BIT(2)                   // Buffer 1 finished
#define W218X_RTDMA_VP_RD_STA_ACK_BUF1_STA_SHIFT                        2
#define W218X_RTDMA_VP_RD_STA_ACK_BUF2_STA                              BIT(3)                   // Buffer 2 finished
#define W218X_RTDMA_VP_RD_STA_ACK_BUF2_STA_SHIFT                        3
#define W218X_RTDMA_VP_RD_STA_ACK_BUF3_STA                              BIT(4)                   // Buffer 3 finished
#define W218X_RTDMA_VP_RD_STA_ACK_BUF3_STA_SHIFT                        4
#define W218X_RTDMA_VP_RD_STA_ACK_INT_BUF                               MAKE_64BIT_MASK(5, 2)    // Buffer finished last; may already name the next one when a camera frame ends during the image
#define W218X_RTDMA_VP_RD_STA_ACK_INT_BUF_SHIFT                         5
#define W218X_RTDMA_VP_RD_STA_ACK_INT_TAG                               BIT(7)                   // Marvin map; reads 0 after writes on the W2182
#define W218X_RTDMA_VP_RD_STA_ACK_INT_TAG_SHIFT                         7
#define W218X_RTDMA_VP_RD_STA_ACK_IDLE                                  BIT(8)                   // Channel idle
#define W218X_RTDMA_VP_RD_STA_ACK_IDLE_SHIFT                            8
#define W218X_RTDMA_VP_RD_STA_ACK_BUF_DONE                              BIT(9)                   // Set with the first buffer finished after the channel left IDLE; the next buffers of a running capture do not set it again (ati-image-path-camera)
#define W218X_RTDMA_VP_RD_STA_ACK_BUF_DONE_SHIFT                        9
#define W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW                        BIT(10)                  // A camera buffer was lost: channel 2 keeps the one it reads and three waiting ones (ati-image-path-camera)
#define W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW_SHIFT                  10
#define W218X_RTDMA_VP_RD_STA_ACK_UNK11                                 MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_VP_RD_STA_ACK_UNK11_SHIFT                           11

/* Selects the digital zoom for channels 1 and 2: the firmware (dz_v2.cpp) writes 0x56 with DZ_CNTL.ENABLE and 0 without it; every other pair stops or mixes up the data (ati-image-path-sizes) */
#define W218X_DZ_CHANNEL_SELECT                                         0x13EC
#define W218X_DZ_CHANNEL_SELECT_UNK0                                    MAKE_64BIT_MASK(0, 2)    // 2 with the digital zoom
#define W218X_DZ_CHANNEL_SELECT_UNK0_SHIFT                              0
#define W218X_DZ_CHANNEL_SELECT_UNK2                                    MAKE_64BIT_MASK(2, 2)    // 1 with the digital zoom
#define W218X_DZ_CHANNEL_SELECT_UNK2_SHIFT                              2
#define W218X_DZ_CHANNEL_SELECT_UNK4                                    MAKE_64BIT_MASK(4, 2)    // 1 with the digital zoom
#define W218X_DZ_CHANNEL_SELECT_UNK4_SHIFT                              4
#define W218X_DZ_CHANNEL_SELECT_UNK6                                    MAKE_64BIT_MASK(6, 2)    // 1 with the digital zoom
#define W218X_DZ_CHANNEL_SELECT_UNK6_SHIFT                              6
#define W218X_DZ_CHANNEL_SELECT_UNK8                                    MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DZ_CHANNEL_SELECT_UNK8_SHIFT                              8

/* RTDMA channels 1 and 2 control */
#define W218X_RTDMA_CNTL                                                0x13F0
#define W218X_RTDMA_CNTL_START                                          BIT(0)                   // Starts channels 1 and 2 on every write of 1; reads 0
#define W218X_RTDMA_CNTL_START_SHIFT                                    0
#define W218X_RTDMA_CNTL_UNK1                                           MAKE_64BIT_MASK(1, 2)    // Channel 2 configuration byte bits 1:0 (guess: source)
#define W218X_RTDMA_CNTL_UNK1_SHIFT                                     1
#define W218X_RTDMA_CNTL_UNK3                                           MAKE_64BIT_MASK(3, 29)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_RTDMA_CNTL_UNK3_SHIFT                                     3

/* Not referenced by host firmware; reset 4; no effect on preview, encoder and coefficients (ati-image-path-control) */
#define W218X_MMREG_13F4                                                0x13F4
#define W218X_MMREG_13F4_UNK0                                           MAKE_64BIT_MASK(0, 4)    // Writable
#define W218X_MMREG_13F4_UNK0_SHIFT                                     0
#define W218X_MMREG_13F4_UNK4                                           MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_13F4_UNK4_SHIFT                                     4

/* VIP channel buffer ownership */
#define W218X_RTDMA_VIP_BUF_STATUS                                      0x13F8
#define W218X_RTDMA_VIP_BUF_STATUS_BUSY                                 MAKE_64BIT_MASK(0, 4)    // Buffer n is filled and not released; writing 1 releases it, writing RTDMA_VIP_BUF or SOFT_RESET_JPEG clears all, SOFT_RESET_VIP none (ati-vip, ati-image-path-camera)
#define W218X_RTDMA_VIP_BUF_STATUS_BUSY_SHIFT                           0
#define W218X_RTDMA_VIP_BUF_STATUS_UNK4                                 MAKE_64BIT_MASK(4, 4)    // Reads 0
#define W218X_RTDMA_VIP_BUF_STATUS_UNK4_SHIFT                           4
#define W218X_RTDMA_VIP_BUF_STATUS_UNREAD                               MAKE_64BIT_MASK(8, 4)    // Buffer n is filled and channel 2 has not finished reading it; releasing it does not clear the bit (ati-image-path-camera)
#define W218X_RTDMA_VIP_BUF_STATUS_UNREAD_SHIFT                         8
#define W218X_RTDMA_VIP_BUF_STATUS_UNK12                                MAKE_64BIT_MASK(12, 20)  // Reads 0
#define W218X_RTDMA_VIP_BUF_STATUS_UNK12_SHIFT                          12

/* Entries in RTDMA_VIP_DONE_FIFO */
#define W218X_RTDMA_VIP_DONE_COUNT                                      0x13FC
#define W218X_RTDMA_VIP_DONE_COUNT_COUNT                                MAKE_64BIT_MASK(0, 32)   // 0 to 4
#define W218X_RTDMA_VIP_DONE_COUNT_COUNT_SHIFT                          0

/* Drained by the firmware like the VP write channel; stayed empty during VIP capture */
#define W218X_RTDMA_VIP_DONE_FIFO                                       0x1400
#define W218X_RTDMA_VIP_DONE_FIFO_BUF                                   MAKE_64BIT_MASK(0, 2)    // Buffer number
#define W218X_RTDMA_VIP_DONE_FIFO_BUF_SHIFT                             0
#define W218X_RTDMA_VIP_DONE_FIFO_UNK2                                  MAKE_64BIT_MASK(2, 30)   // Read 0
#define W218X_RTDMA_VIP_DONE_FIFO_UNK2_SHIFT                            2

/* VP write channel buffer ownership */
#define W218X_RTDMA_VP_WR_BUF_STATUS                                    0x1408
#define W218X_RTDMA_VP_WR_BUF_STATUS_BUSY                               MAKE_64BIT_MASK(0, 4)    // Buffer n is filled and not released; writing 1 releases it, writing RTDMA_VP_WR_BUF clears all (ati-vip)
#define W218X_RTDMA_VP_WR_BUF_STATUS_BUSY_SHIFT                         0
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK4                               MAKE_64BIT_MASK(4, 4)    // Reads 0
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK4_SHIFT                         4
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK8                               MAKE_64BIT_MASK(8, 4)    // Reads 0
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK8_SHIFT                         8
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK12                              MAKE_64BIT_MASK(12, 20)  // Reads 0
#define W218X_RTDMA_VP_WR_BUF_STATUS_UNK12_SHIFT                        12

/* Entries in RTDMA_VP_WR_DONE_FIFO */
#define W218X_RTDMA_VP_WR_DONE_COUNT                                    0x140C
#define W218X_RTDMA_VP_WR_DONE_COUNT_COUNT                              MAKE_64BIT_MASK(0, 32)   // 0 to 4
#define W218X_RTDMA_VP_WR_DONE_COUNT_COUNT_SHIFT                        0

/* Finished buffers, one entry for INT_NUM_OF_BUF + 1 images, four entries, more are lost; a read removes the oldest one, an empty FIFO repeats it (ati-vip) */
#define W218X_RTDMA_VP_WR_DONE_FIFO                                     0x1410
#define W218X_RTDMA_VP_WR_DONE_FIFO_BUF                                 MAKE_64BIT_MASK(0, 2)    // Buffer number
#define W218X_RTDMA_VP_WR_DONE_FIFO_BUF_SHIFT                           0
#define W218X_RTDMA_VP_WR_DONE_FIFO_UNK2                                MAKE_64BIT_MASK(2, 30)   // 0xB after a preview image, 0x9 after an encoded one
#define W218X_RTDMA_VP_WR_DONE_FIFO_UNK2_SHIFT                          2

/* Ten bits like the events of AUDIO_STATUS; raises neither GEN_INT_STATUS nor INTERRUPT of a media DSP */
#define W218X_MMREG_1D08                                                0x1D08

/* Audio events, write 1 to clear; a stopped port keeps its bit set. The audio block reset clears the receive events only (ati-audio-loopback) */
#define W218X_AUDIO_STATUS                                              0x1D0C
#define W218X_AUDIO_STATUS_RX_DONE                                      BIT(0)                   // A receive buffer ended
#define W218X_AUDIO_STATUS_RX_DONE_SHIFT                                0
#define W218X_AUDIO_STATUS_RX_OVERRUN                                   BIT(1)                   // Received words were lost
#define W218X_AUDIO_STATUS_RX_OVERRUN_SHIFT                             1
#define W218X_AUDIO_STATUS_RX_STOPPED                                   BIT(2)                   // The receive port is off, read only
#define W218X_AUDIO_STATUS_RX_STOPPED_SHIFT                             2
#define W218X_AUDIO_STATUS_UNK3                                         BIT(3)                   // Reads 0
#define W218X_AUDIO_STATUS_UNK3_SHIFT                                   3
#define W218X_AUDIO_STATUS_TX_DONE                                      BIT(4)                   // A transmit buffer ended
#define W218X_AUDIO_STATUS_TX_DONE_SHIFT                                4
#define W218X_AUDIO_STATUS_TX_UNDERRUN                                  BIT(5)                   // The last buffer ended without a next one; not set for a port that never had a buffer or waits for a TIMED one (ati-audio-loopback)
#define W218X_AUDIO_STATUS_TX_UNDERRUN_SHIFT                            5
#define W218X_AUDIO_STATUS_TX_STOPPED                                   BIT(6)                   // The transmit port is off, read only
#define W218X_AUDIO_STATUS_TX_STOPPED_SHIFT                             6
#define W218X_AUDIO_STATUS_UNK7                                         MAKE_64BIT_MASK(7, 2)    // Reads 0
#define W218X_AUDIO_STATUS_UNK7_SHIFT                                   7
#define W218X_AUDIO_STATUS_TX_STARTED                                   BIT(9)                   // A transmit buffer started
#define W218X_AUDIO_STATUS_TX_STARTED_SHIFT                             9
#define W218X_AUDIO_STATUS_UNK10                                        MAKE_64BIT_MASK(10, 22)  // Reads 0
#define W218X_AUDIO_STATUS_UNK10_SHIFT                                  10

/* Audio port enables */
#define W218X_AUDIO_ENABLE                                              0x1D14
#define W218X_AUDIO_ENABLE_SSI_SEL                                      BIT(0)                   // 1 gives both buffer queues to the SSI port, 0 to the I2S transmitter and port 2 (ati-audio-ssi)
#define W218X_AUDIO_ENABLE_SSI_SEL_SHIFT                                0
#define W218X_AUDIO_ENABLE_I2S_EN                                       BIT(1)                   // Transmit port; once set, the audio chip plays the host I2S about 12 dB quieter until a chip soft reset, the words to the host stay exact (ati-audio-output)
#define W218X_AUDIO_ENABLE_I2S_EN_SHIFT                                 1
#define W218X_AUDIO_ENABLE_PORT2_EN                                     BIT(2)                   // Receive port
#define W218X_AUDIO_ENABLE_PORT2_EN_SHIFT                               2
#define W218X_AUDIO_ENABLE_SSI_EN                                       BIT(3)
#define W218X_AUDIO_ENABLE_SSI_EN_SHIFT                                 3
#define W218X_AUDIO_ENABLE_UNK4                                         MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_ENABLE_UNK4_SHIFT                                   4

/* I2S format (ati_audio_i2s_configure_format) */
#define W218X_I2S_FORMAT                                                0x1D18
#define W218X_I2S_FORMAT_MODE                                           MAKE_64BIT_MASK(0, 2)    // 1 sends every sample one bit clock later than the other values (ati-audio-loopback)
#define W218X_I2S_FORMAT_MODE_SHIFT                                     0
#define W218X_I2S_FORMAT_UNK2                                           BIT(2)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_FORMAT_UNK2_SHIFT                                     2
#define W218X_I2S_FORMAT_WORD_LEN                                       MAKE_64BIT_MASK(3, 3)    // 16 0, 18 1, 20 2, 24 3, 32 4, 8 5, 13 6, 14 7 bits
#define W218X_I2S_FORMAT_WORD_LEN_SHIFT                                 3
#define W218X_I2S_FORMAT_SLOT_WIDTH                                     MAKE_64BIT_MASK(6, 2)    // 16 0, 32 1, 24 2, 32 3 bits
#define W218X_I2S_FORMAT_SLOT_WIDTH_SHIFT                               6
#define W218X_I2S_FORMAT_UNK8                                           BIT(8)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_FORMAT_UNK8_SHIFT                                     8
#define W218X_I2S_FORMAT_UNK9                                           BIT(9)                   // Writable, reset 0
#define W218X_I2S_FORMAT_UNK9_SHIFT                                     9
#define W218X_I2S_FORMAT_MONO                                           BIT(10)                  // Send every sample in both channels (ati-audio-loopback)
#define W218X_I2S_FORMAT_MONO_SHIFT                                     10
#define W218X_I2S_FORMAT_UNK11                                          BIT(11)                  // Cleared when a port is configured
#define W218X_I2S_FORMAT_UNK11_SHIFT                                    11
#define W218X_I2S_FORMAT_UNK12                                          MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_FORMAT_UNK12_SHIFT                                    12
#define W218X_I2S_FORMAT_UNK16                                          BIT(16)                  // Writable, reset 1
#define W218X_I2S_FORMAT_UNK16_SHIFT                                    16
#define W218X_I2S_FORMAT_MUTE                                           MAKE_64BIT_MASK(17, 2)   // Silence (ati-audio-loopback)
#define W218X_I2S_FORMAT_MUTE_SHIFT                                     17
#define W218X_I2S_FORMAT_MUTE_OFF                                       0x0
#define W218X_I2S_FORMAT_MUTE_ON                                        0x20000
#define W218X_I2S_FORMAT_MUTE_OFF_NEXT_BUFFER                           0x40000
#define W218X_I2S_FORMAT_MUTE_ON_NEXT_BUFFER                            0x60000
#define W218X_I2S_FORMAT_UNK19                                          MAKE_64BIT_MASK(19, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_FORMAT_UNK19_SHIFT                                    19

/* I2S clock */
#define W218X_I2S_CLOCK                                                 0x1D1C
#define W218X_I2S_CLOCK_UNK0                                            BIT(0)                   // Writable, reset 0
#define W218X_I2S_CLOCK_UNK0_SHIFT                                      0
#define W218X_I2S_CLOCK_SWAP_BYTES                                      BIT(1)                   // Reverse the bytes of every halfword of a buffer word, at every sample length (ati-audio-loopback)
#define W218X_I2S_CLOCK_SWAP_BYTES_SHIFT                                1
#define W218X_I2S_CLOCK_SWAP_CHANNELS                                   BIT(2)                   // Exchange the halfwords of a buffer word, at every sample length (ati-audio-loopback)
#define W218X_I2S_CLOCK_SWAP_CHANNELS_SHIFT                             2
#define W218X_I2S_CLOCK_UNK3                                            BIT(3)                   // Writable, reset 0
#define W218X_I2S_CLOCK_UNK3_SHIFT                                      3
#define W218X_I2S_CLOCK_DIV                                             MAKE_64BIT_MASK(4, 4)    // Clock divider / 2; no effect on the ATI clock (ati-audio)
#define W218X_I2S_CLOCK_DIV_SHIFT                                       4
#define W218X_I2S_CLOCK_DIV_EN                                          BIT(8)                   // Divider enable
#define W218X_I2S_CLOCK_DIV_EN_SHIFT                                    8
#define W218X_I2S_CLOCK_UNK9                                            BIT(9)                   // Always cleared
#define W218X_I2S_CLOCK_UNK9_SHIFT                                      9
#define W218X_I2S_CLOCK_UNK10                                           MAKE_64BIT_MASK(10, 22)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_I2S_CLOCK_UNK10_SHIFT                                     10

/* Audio port 2 format (ati_audio_port2_configure_format) */
#define W218X_PORT2_FORMAT                                              0x1D24
#define W218X_PORT2_FORMAT_UNK0                                         MAKE_64BIT_MASK(0, 2)    // Writable, reset 0x0
#define W218X_PORT2_FORMAT_UNK0_SHIFT                                   0
#define W218X_PORT2_FORMAT_UNK2                                         BIT(2)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_FORMAT_UNK2_SHIFT                                   2
#define W218X_PORT2_FORMAT_WORD_LEN                                     MAKE_64BIT_MASK(3, 3)    // 16 0, 18 1, 20 2, 24 3, 32 4 bits; 16 bits fit two samples in a buffer word, the other codes, 5 to 7 included, one (ati-audio)
#define W218X_PORT2_FORMAT_WORD_LEN_SHIFT                               3
#define W218X_PORT2_FORMAT_SLOT_WIDTH                                   MAKE_64BIT_MASK(6, 2)    // 16 0, 32 1, 24 2, 24 3 bits; a longer sample fills no buffer (ati-audio)
#define W218X_PORT2_FORMAT_SLOT_WIDTH_SHIFT                             6
#define W218X_PORT2_FORMAT_UNK8                                         BIT(8)                   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_FORMAT_UNK8_SHIFT                                   8
#define W218X_PORT2_FORMAT_UNK9                                         BIT(9)                   // Writable, reset 0
#define W218X_PORT2_FORMAT_UNK9_SHIFT                                   9
#define W218X_PORT2_FORMAT_MODE                                         MAKE_64BIT_MASK(10, 2)   // 1 takes every sample one bit clock later than 0 and 3 (ati-audio-input, ati-audio-loopback)
#define W218X_PORT2_FORMAT_MODE_SHIFT                                   10
#define W218X_PORT2_FORMAT_UNK12                                        MAKE_64BIT_MASK(12, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_FORMAT_UNK12_SHIFT                                  12
#define W218X_PORT2_FORMAT_UNK16                                        BIT(16)                  // Writable, reset 1
#define W218X_PORT2_FORMAT_UNK16_SHIFT                                  16
#define W218X_PORT2_FORMAT_MUTE                                         MAKE_64BIT_MASK(17, 2)   // Silence (ati-audio-loopback)
#define W218X_PORT2_FORMAT_MUTE_SHIFT                                   17
#define W218X_PORT2_FORMAT_MUTE_OFF                                     0x0
#define W218X_PORT2_FORMAT_MUTE_ON                                      0x20000
#define W218X_PORT2_FORMAT_MUTE_OFF_NEXT_BUFFER                         0x40000
#define W218X_PORT2_FORMAT_MUTE_ON_NEXT_BUFFER                          0x60000
#define W218X_PORT2_FORMAT_UNK19                                        BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_FORMAT_UNK19_SHIFT                                  19
#define W218X_PORT2_FORMAT_UNK20                                        BIT(20)                  // Writable, reset 0
#define W218X_PORT2_FORMAT_UNK20_SHIFT                                  20
#define W218X_PORT2_FORMAT_UNK21                                        MAKE_64BIT_MASK(21, 11)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_FORMAT_UNK21_SHIFT                                  21

/* Audio port 2 clock (ati_audio_port2_configure_clock) */
#define W218X_PORT2_CLOCK                                               0x1D2C
#define W218X_PORT2_CLOCK_UNK0                                          BIT(0)                   // Writable, reset 0
#define W218X_PORT2_CLOCK_UNK0_SHIFT                                    0
#define W218X_PORT2_CLOCK_SWAP_BYTES                                    BIT(1)                   // Reverse the bytes of every halfword of a buffer word, at every sample length (ati-audio-loopback)
#define W218X_PORT2_CLOCK_SWAP_BYTES_SHIFT                              1
#define W218X_PORT2_CLOCK_SWAP_CHANNELS                                 BIT(2)                   // Left sample in bits 15:0; 0 puts it in bits 31:16
#define W218X_PORT2_CLOCK_SWAP_CHANNELS_SHIFT                           2
#define W218X_PORT2_CLOCK_UNK3                                          BIT(3)                   // Writable, reset 0
#define W218X_PORT2_CLOCK_UNK3_SHIFT                                    3
#define W218X_PORT2_CLOCK_DIV                                           MAKE_64BIT_MASK(4, 4)    // Clock divider / 2; no effect on the ATI clock (ati-audio)
#define W218X_PORT2_CLOCK_DIV_SHIFT                                     4
#define W218X_PORT2_CLOCK_UNK8                                          MAKE_64BIT_MASK(8, 24)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_PORT2_CLOCK_UNK8_SHIFT                                    8

/* SSI configuration (ati_audio_ssi_configure) */
#define W218X_SSI_CNTL                                                  0x1D30
#define W218X_SSI_CNTL_SSI_EN                                           BIT(0)                   // 0 halves the frame rate and exchanges the halves of a word on the SSI loop
#define W218X_SSI_CNTL_SSI_EN_SHIFT                                     0
#define W218X_SSI_CNTL_UNK1                                             BIT(1)                   // Format bit 30
#define W218X_SSI_CNTL_UNK1_SHIFT                                       1
#define W218X_SSI_CNTL_RX_EN                                            BIT(2)                   // The SSI receiver fills buffers only with this bit, on the audio clock of the ATI (ati-audio-output)
#define W218X_SSI_CNTL_RX_EN_SHIFT                                      2
#define W218X_SSI_CNTL_UNK3                                             MAKE_64BIT_MASK(3, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SSI_CNTL_UNK3_SHIFT                                       3
#define W218X_SSI_CNTL_SLOTS                                            MAKE_64BIT_MASK(5, 3)    // Slots per frame - 1, reset 3; the I2S transmitter on an external clock uses it too and sends in one slot of the frame (ati-audio-output)
#define W218X_SSI_CNTL_SLOTS_SHIFT                                      5
#define W218X_SSI_CNTL_TX_SLOT                                          MAKE_64BIT_MASK(8, 3)    // First slot of the transmitted word; its second half takes the next slot (ati-audio-ssi)
#define W218X_SSI_CNTL_TX_SLOT_SHIFT                                    8
#define W218X_SSI_CNTL_UNK11                                            BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SSI_CNTL_UNK11_SHIFT                                      11
#define W218X_SSI_CNTL_UNK12                                            BIT(12)                  // Writable, reset 0
#define W218X_SSI_CNTL_UNK12_SHIFT                                      12
#define W218X_SSI_CNTL_ROUTE                                            MAKE_64BIT_MASK(13, 2)   // 1 connects the SSI port to the lines of the processor, 0 and 3 connect its receiver to its transmitter (ati-audio-ssi), 2 connects nothing; takes effect with the next write of AUDIO_ROUTE_CNTL (ati-audio-output). Path type 3 -> 2, type 4 -> 1
#define W218X_SSI_CNTL_ROUTE_SHIFT                                      13
#define W218X_SSI_CNTL_UNK15                                            MAKE_64BIT_MASK(15, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SSI_CNTL_UNK15_SHIFT                                      15
#define W218X_SSI_CNTL_RX_SLOT                                          MAKE_64BIT_MASK(17, 3)   // First slot of the received word; no buffer fills when the next slot is not in the frame (ati-audio-ssi)
#define W218X_SSI_CNTL_RX_SLOT_SHIFT                                    17
#define W218X_SSI_CNTL_UNK20                                            MAKE_64BIT_MASK(20, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SSI_CNTL_UNK20_SHIFT                                      20
#define W218X_SSI_CNTL_WORD_LEN                                         MAKE_64BIT_MASK(23, 3)   // 16 0, 8 1, 13 2, 14 3 bits, sent from the top bit of the slot (ati-audio-output)
#define W218X_SSI_CNTL_WORD_LEN_SHIFT                                   23
#define W218X_SSI_CNTL_UNK26                                            MAKE_64BIT_MASK(26, 2)   // Cleared for 16-bit samples
#define W218X_SSI_CNTL_UNK26_SHIFT                                      26
#define W218X_SSI_CNTL_UNK28                                            MAKE_64BIT_MASK(28, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SSI_CNTL_UNK28_SHIFT                                      28

/* Audio receive buffers (ati_audio_set_rx_buffer) */
#define W218X_AUDIO_RX_BUF_SIZE                                         0x1D40
#define W218X_AUDIO_RX_BUF_SIZE_SIZE                                    MAKE_64BIT_MASK(0, 16)   // Buffer size in words - 1
#define W218X_AUDIO_RX_BUF_SIZE_SIZE_SHIFT                              0
#define W218X_AUDIO_RX_BUF_SIZE_COUNT                                   MAKE_64BIT_MASK(16, 3)   // Buffer count - 1
#define W218X_AUDIO_RX_BUF_SIZE_COUNT_SHIFT                             16
#define W218X_AUDIO_RX_BUF_SIZE_UNK19                                   MAKE_64BIT_MASK(19, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_RX_BUF_SIZE_UNK19_SHIFT                             19

/* Audio receive buffer address */
#define W218X_AUDIO_RX_BUF_ADDR                                         0x1D44
#define W218X_AUDIO_RX_BUF_ADDR_ADDR                                    MAKE_64BIT_MASK(0, 24)
#define W218X_AUDIO_RX_BUF_ADDR_ADDR_SHIFT                              0
#define W218X_AUDIO_RX_BUF_ADDR_UNK24                                   MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_RX_BUF_ADDR_UNK24_SHIFT                             24

/* Finished receive buffers; a read removes the oldest entry (ati-audio) */
#define W218X_AUDIO_RX_DONE_FIFO                                        0x1D48
#define W218X_AUDIO_RX_DONE_FIFO_BUF                                    MAKE_64BIT_MASK(0, 3)    // Buffer number
#define W218X_AUDIO_RX_DONE_FIFO_BUF_SHIFT                              0
#define W218X_AUDIO_RX_DONE_FIFO_OVERRUN                                BIT(3)                   // First buffer after the ring was full
#define W218X_AUDIO_RX_DONE_FIFO_OVERRUN_SHIFT                          3
#define W218X_AUDIO_RX_DONE_FIFO_PARTIAL                                BIT(4)                   // Buffer that ended because the port was disabled
#define W218X_AUDIO_RX_DONE_FIFO_PARTIAL_SHIFT                          4
#define W218X_AUDIO_RX_DONE_FIFO_UNK5                                   MAKE_64BIT_MASK(5, 11)   // Read 0
#define W218X_AUDIO_RX_DONE_FIFO_UNK5_SHIFT                             5
#define W218X_AUDIO_RX_DONE_FIFO_SIZE                                   MAKE_64BIT_MASK(16, 16)  // Received words - 1; equal to AUDIO_RX_BUF_SIZE.SIZE unless PARTIAL is set
#define W218X_AUDIO_RX_DONE_FIFO_SIZE_SHIFT                             16

/* TIMER_COUNT at the start of the oldest buffer in AUDIO_RX_DONE_FIFO (ati-audio-ssi); reading it removes nothing */
#define W218X_AUDIO_RX_DONE_TIME                                        0x1D4C

/* Receive buffer counters; both wrap below 0 */
#define W218X_AUDIO_RX_LEVEL                                            0x1D50
#define W218X_AUDIO_RX_LEVEL_DONE                                       MAKE_64BIT_MASK(0, 4)    // Entries in AUDIO_RX_DONE_FIFO
#define W218X_AUDIO_RX_LEVEL_DONE_SHIFT                                 0
#define W218X_AUDIO_RX_LEVEL_BUSY                                       MAKE_64BIT_MASK(4, 4)    // Filled buffers that were not released; reception stops when all are busy
#define W218X_AUDIO_RX_LEVEL_BUSY_SHIFT                                 4

/* Receive buffer commands, reads 0; the firmware writes 0xF2 per consumed buffer */
#define W218X_AUDIO_RX_CNTL                                             0x1D54
#define W218X_AUDIO_RX_CNTL_RELEASE                                     BIT(1)                   // Release one buffer
#define W218X_AUDIO_RX_CNTL_RELEASE_SHIFT                               1
#define W218X_AUDIO_RX_CNTL_RESET                                       BIT(2)                   // Clear both counters; the ring continues with the next buffer
#define W218X_AUDIO_RX_CNTL_RESET_SHIFT                                 2

/* Audio transmit buffer (ati_audio_set_tx_buffer_size) */
#define W218X_AUDIO_TX_BUF_SIZE                                         0x1D5C
#define W218X_AUDIO_TX_BUF_SIZE_SIZE                                    MAKE_64BIT_MASK(0, 16)   // Buffer size in words - 1
#define W218X_AUDIO_TX_BUF_SIZE_SIZE_SHIFT                              0
#define W218X_AUDIO_TX_BUF_SIZE_UNK16                                   BIT(16)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_TX_BUF_SIZE_UNK16_SHIFT                             16
#define W218X_AUDIO_TX_BUF_SIZE_UNK17                                   MAKE_64BIT_MASK(17, 2)   // Cleared by the firmware
#define W218X_AUDIO_TX_BUF_SIZE_UNK17_SHIFT                             17
#define W218X_AUDIO_TX_BUF_SIZE_UNK19                                   MAKE_64BIT_MASK(19, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_TX_BUF_SIZE_UNK19_SHIFT                             19

/* Appends a transmit buffer to the queue, reads 0 (ati-audio) */
#define W218X_AUDIO_TX_BUF_ADDR                                         0x1D60
#define W218X_AUDIO_TX_BUF_ADDR_ADDR                                    MAKE_64BIT_MASK(0, 24)   // Buffer address
#define W218X_AUDIO_TX_BUF_ADDR_ADDR_SHIFT                              0
#define W218X_AUDIO_TX_BUF_ADDR_TIMED                                   BIT(31)                  // Start the buffer when TIMER_COUNT reaches AUDIO_TX_START_TIME; a past time starts it at once
#define W218X_AUDIO_TX_BUF_ADDR_TIMED_SHIFT                             31

/* TIMER_COUNT value that starts a TIMED buffer; reads 0, reset 0 */
#define W218X_AUDIO_TX_START_TIME                                       0x1D64

/* Transmit queue counters; both wrap to 0 with the 16th buffer */
#define W218X_AUDIO_TX_LEVEL                                            0x1D68
#define W218X_AUDIO_TX_LEVEL_WAITING                                    MAKE_64BIT_MASK(0, 4)    // Queued buffers whose data fetch has not started
#define W218X_AUDIO_TX_LEVEL_WAITING_SHIFT                              0
#define W218X_AUDIO_TX_LEVEL_BUSY                                       MAKE_64BIT_MASK(4, 4)    // Queued buffers whose data fetch has not finished
#define W218X_AUDIO_TX_LEVEL_BUSY_SHIFT                                 4

/* Transmit queue commands, reads 0; the firmware writes 0xC or 4 */
#define W218X_AUDIO_TX_CNTL                                             0x1D6C
#define W218X_AUDIO_TX_CNTL_RESET                                       BIT(2)                   // Empty the queue
#define W218X_AUDIO_TX_CNTL_RESET_SHIFT                                 2
#define W218X_AUDIO_TX_CNTL_UNK3                                        BIT(3)                   // No visible effect
#define W218X_AUDIO_TX_CNTL_UNK3_SHIFT                                  3

/* TIMER_COUNT - AUDIO_TX_START_TIME when the current buffer started */
#define W218X_AUDIO_TX_TIME                                             0x1D70

/* Memory rate of the receive port: 2^BURST words in the longer of both intervals; 0 sets no limit (ati-audio-loopback) */
#define W218X_AUDIO_RX_MEMORY_LIMIT                                     0x1D78
#define W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL0                           MAKE_64BIT_MASK(0, 10)   // TIMER_COUNT ticks
#define W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL0_SHIFT                     0
#define W218X_AUDIO_RX_MEMORY_LIMIT_UNK10                               MAKE_64BIT_MASK(10, 10)  // Moves only the first accesses
#define W218X_AUDIO_RX_MEMORY_LIMIT_UNK10_SHIFT                         10
#define W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL1                           MAKE_64BIT_MASK(20, 10)  // TIMER_COUNT ticks
#define W218X_AUDIO_RX_MEMORY_LIMIT_INTERVAL1_SHIFT                     20
#define W218X_AUDIO_RX_MEMORY_LIMIT_BURST                               MAKE_64BIT_MASK(30, 2)   // 2^BURST words per interval
#define W218X_AUDIO_RX_MEMORY_LIMIT_BURST_SHIFT                         30

/* Memory rate of the transmit port: 2^BURST words in the longer of both intervals; 0 sets no limit (ati-audio-loopback) */
#define W218X_AUDIO_TX_MEMORY_LIMIT                                     0x1D7C
#define W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL0                           MAKE_64BIT_MASK(0, 10)   // TIMER_COUNT ticks
#define W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL0_SHIFT                     0
#define W218X_AUDIO_TX_MEMORY_LIMIT_UNK10                               MAKE_64BIT_MASK(10, 10)  // Moves only the first accesses
#define W218X_AUDIO_TX_MEMORY_LIMIT_UNK10_SHIFT                         10
#define W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL1                           MAKE_64BIT_MASK(20, 10)  // TIMER_COUNT ticks
#define W218X_AUDIO_TX_MEMORY_LIMIT_INTERVAL1_SHIFT                     20
#define W218X_AUDIO_TX_MEMORY_LIMIT_BURST                               MAKE_64BIT_MASK(30, 2)   // 2^BURST words per interval
#define W218X_AUDIO_TX_MEMORY_LIMIT_BURST_SHIFT                         30

/* No effect on the I2S loop and on the SSI loop, reads back */
#define W218X_MMREG_1D80                                                0x1D80

/* Audio routing enable; write it after the port routes, which it applies (ati-audio-input); the OEM default is 0x800000F3 */
#define W218X_AUDIO_ROUTE_CNTL                                          0x1D84
#define W218X_AUDIO_ROUTE_CNTL_ROUTE0                                   MAKE_64BIT_MASK(0, 2)    // Bit 0 passes the data of the host, bit 1 the data to the host (ati-audio-input, ati-audio-output)
#define W218X_AUDIO_ROUTE_CNTL_ROUTE0_SHIFT                             0
#define W218X_AUDIO_ROUTE_CNTL_UNK2                                     MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_ROUTE_CNTL_UNK2_SHIFT                               2
#define W218X_AUDIO_ROUTE_CNTL_ROUTE4                                   MAKE_64BIT_MASK(4, 2)    // Bit 4 passes the data of the host, bit 5 the data to the host (ati-audio-input, ati-audio-output)
#define W218X_AUDIO_ROUTE_CNTL_ROUTE4_SHIFT                             4
#define W218X_AUDIO_ROUTE_CNTL_ROUTE6                                   MAKE_64BIT_MASK(6, 2)    // Bit 6 passes the data of the audio chip, bit 7 the sound to it (ati-audio-microphone, ati-audio-route)
#define W218X_AUDIO_ROUTE_CNTL_ROUTE6_SHIFT                             6
#define W218X_AUDIO_ROUTE_CNTL_UNK8                                     MAKE_64BIT_MASK(8, 23)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_ROUTE_CNTL_UNK8_SHIFT                               8
#define W218X_AUDIO_ROUTE_CNTL_ROUTE_EN                                 BIT(31)                  // Always set
#define W218X_AUDIO_ROUTE_CNTL_ROUTE_EN_SHIFT                           31

/* Audio route of port 0, the data to the host on GPIOC7 with its clock on GPIOC5 (ati_audio_path_configure_i2s/_ssi) */
#define W218X_AUDIO_PORT0_ROUTE                                         0x1D88
#define W218X_AUDIO_PORT0_ROUTE_EXT_CLOCK                               BIT(0)                   // 1 takes the bit clock and word select from the source; 0 silences port 1 while it takes the same source; the firmware clears it for the active sub-port 1
#define W218X_AUDIO_PORT0_ROUTE_EXT_CLOCK_SHIFT                         0
#define W218X_AUDIO_PORT0_ROUTE_UNK1                                    MAKE_64BIT_MASK(1, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT0_ROUTE_UNK1_SHIFT                              1
#define W218X_AUDIO_PORT0_ROUTE_SRC_SEL                                 MAKE_64BIT_MASK(4, 2)    // Source: 0 host I2S, 1 audio chip, 2 ATI I2S transmitter
#define W218X_AUDIO_PORT0_ROUTE_SRC_SEL_SHIFT                           4
#define W218X_AUDIO_PORT0_ROUTE_UNK6                                    MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT0_ROUTE_UNK6_SHIFT                              6
#define W218X_AUDIO_PORT0_ROUTE_FMT31                                   BIT(8)                   // Format bit 31; inverts the bit clock that the port sends, no effect on the clock of the processor (ati-audio-output)
#define W218X_AUDIO_PORT0_ROUTE_FMT31_SHIFT                             8
#define W218X_AUDIO_PORT0_ROUTE_FMT30                                   BIT(9)                   // Format bit 30; no effect (ati-audio-output)
#define W218X_AUDIO_PORT0_ROUTE_FMT30_SHIFT                             9
#define W218X_AUDIO_PORT0_ROUTE_FMT29                                   BIT(10)                  // Format bit 29; inverts the data (ati-audio-output)
#define W218X_AUDIO_PORT0_ROUTE_FMT29_SHIFT                             10
#define W218X_AUDIO_PORT0_ROUTE_UNK11                                   MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT0_ROUTE_UNK11_SHIFT                             11

/* Audio route of port 1, the audio chip on GPIOD0-2 (ati_audio_path_configure_i2s/_ssi) */
#define W218X_AUDIO_PORT1_ROUTE                                         0x1D8C
#define W218X_AUDIO_PORT1_ROUTE_EXT_CLOCK                               BIT(0)                   // 1 takes the bit clock and word select from the source, the audio chip gets no sound with 0 (ati-audio-route); the firmware clears it for the active sub-port 0
#define W218X_AUDIO_PORT1_ROUTE_EXT_CLOCK_SHIFT                         0
#define W218X_AUDIO_PORT1_ROUTE_UNK1                                    MAKE_64BIT_MASK(1, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT1_ROUTE_UNK1_SHIFT                              1
#define W218X_AUDIO_PORT1_ROUTE_SRC_SEL                                 MAKE_64BIT_MASK(4, 2)    // Source, 0 for the host I2S, 2 for the ATI I2S transmitter; 1 and 3 are silent (ati-audio-route)
#define W218X_AUDIO_PORT1_ROUTE_SRC_SEL_SHIFT                           4
#define W218X_AUDIO_PORT1_ROUTE_UNK6                                    MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT1_ROUTE_UNK6_SHIFT                              6
#define W218X_AUDIO_PORT1_ROUTE_FMT31                                   BIT(8)                   // Format bit 31; only the audio chip listens to this port, not measured
#define W218X_AUDIO_PORT1_ROUTE_FMT31_SHIFT                             8
#define W218X_AUDIO_PORT1_ROUTE_FMT30                                   BIT(9)                   // Format bit 30; only the audio chip listens to this port, not measured
#define W218X_AUDIO_PORT1_ROUTE_FMT30_SHIFT                             9
#define W218X_AUDIO_PORT1_ROUTE_FMT29                                   BIT(10)                  // Format bit 29; only the audio chip listens to this port, not measured
#define W218X_AUDIO_PORT1_ROUTE_FMT29_SHIFT                             10
#define W218X_AUDIO_PORT1_ROUTE_UNK11                                   MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT1_ROUTE_UNK11_SHIFT                             11

/* Audio route of port 2 (ati_audio_path_configure_i2s/_ssi); the reset value 0x10 takes the audio chip on the ATI clock and stops the clock of the audio chip (ati-audio-output) */
#define W218X_AUDIO_PORT2_ROUTE                                         0x1D90
#define W218X_AUDIO_PORT2_ROUTE_EXT_CLOCK                               BIT(0)                   // 1 takes the bit clock and word select from the source, 0 from the ATI clock (ati-audio-input); 0 silences port 1 while it takes the same source; the firmware clears it for the active sub-port 2
#define W218X_AUDIO_PORT2_ROUTE_EXT_CLOCK_SHIFT                         0
#define W218X_AUDIO_PORT2_ROUTE_UNK1                                    MAKE_64BIT_MASK(1, 3)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT2_ROUTE_UNK1_SHIFT                              1
#define W218X_AUDIO_PORT2_ROUTE_SRC_SEL                                 MAKE_64BIT_MASK(4, 2)    // Source, 0 for the host I2S on GPIOC2-4, 2 for the ATI I2S transmitter, 3 for its data without its clock (ati-audio-loopback); 0-2 by path type
#define W218X_AUDIO_PORT2_ROUTE_SRC_SEL_SHIFT                           4
#define W218X_AUDIO_PORT2_ROUTE_UNK6                                    MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT2_ROUTE_UNK6_SHIFT                              6
#define W218X_AUDIO_PORT2_ROUTE_FMT31                                   BIT(8)                   // Format bit 31; on the ATI clock moves the words by half a frame and one bit clock, no effect on an external clock (ati-audio-loopback)
#define W218X_AUDIO_PORT2_ROUTE_FMT31_SHIFT                             8
#define W218X_AUDIO_PORT2_ROUTE_FMT30                                   BIT(9)                   // Format bit 30; swaps the channels of the word select (ati-audio-loopback)
#define W218X_AUDIO_PORT2_ROUTE_FMT30_SHIFT                             9
#define W218X_AUDIO_PORT2_ROUTE_FMT29                                   BIT(10)                  // Format bit 29; inverts the data (ati-audio-loopback)
#define W218X_AUDIO_PORT2_ROUTE_FMT29_SHIFT                             10
#define W218X_AUDIO_PORT2_ROUTE_UNK11                                   MAKE_64BIT_MASK(11, 21)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT2_ROUTE_UNK11_SHIFT                             11

/* Format flags of the routed ports */
#define W218X_AUDIO_PORT_FLAGS                                          0x1D94
#define W218X_AUDIO_PORT_FLAGS_PORT0_FLAGS                              MAKE_64BIT_MASK(0, 2)    // Format bits 31:30; no effect (ati-audio-output)
#define W218X_AUDIO_PORT_FLAGS_PORT0_FLAGS_SHIFT                        0
#define W218X_AUDIO_PORT_FLAGS_UNK2                                     MAKE_64BIT_MASK(2, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT_FLAGS_UNK2_SHIFT                               2
#define W218X_AUDIO_PORT_FLAGS_PORT1_FLAGS                              MAKE_64BIT_MASK(4, 2)    // Format bits 31:30; only the audio chip listens to this port, not measured
#define W218X_AUDIO_PORT_FLAGS_PORT1_FLAGS_SHIFT                        4
#define W218X_AUDIO_PORT_FLAGS_UNK6                                     MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT_FLAGS_UNK6_SHIFT                               6
#define W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS                              MAKE_64BIT_MASK(8, 2)    // Format bits 31:30, on the ATI clock like FMT31 (bit 8) and FMT30 (bit 9) (ati-audio-loopback)
#define W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS_SHIFT                        8
#define W218X_AUDIO_PORT_FLAGS_UNK10                                    MAKE_64BIT_MASK(10, 22)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PORT_FLAGS_UNK10_SHIFT                              10

/* Not referenced by host firmware */
#define W218X_MMREG_1D98                                                0x1D98
#define W218X_MMREG_1D98_UNK0                                           MAKE_64BIT_MASK(0, 32)   // Reads 0, no writable bits
#define W218X_MMREG_1D98_UNK0_SHIFT                                     0

/* Not referenced by host firmware */
#define W218X_MMREG_1D9C                                                0x1D9C
#define W218X_MMREG_1D9C_UNK0                                           MAKE_64BIT_MASK(0, 32)   // Reads 0, no writable bits
#define W218X_MMREG_1D9C_UNK0_SHIFT                                     0

/* Not referenced by host firmware */
#define W218X_MMREG_1DA0                                                0x1DA0
#define W218X_MMREG_1DA0_UNK0                                           MAKE_64BIT_MASK(0, 32)   // Reads 0, no writable bits
#define W218X_MMREG_1DA0_UNK0_SHIFT                                     0

/* Audio path control */
#define W218X_AUDIO_PATH0_CNTL                                          0x1DA4
#define W218X_AUDIO_PATH0_CNTL_UNK0                                     MAKE_64BIT_MASK(0, 10)   // Writable, reset 0x183
#define W218X_AUDIO_PATH0_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH0_CNTL_UNK10                                    MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH0_CNTL_UNK10_SHIFT                              10
#define W218X_AUDIO_PATH0_CNTL_ENABLES                                  MAKE_64BIT_MASK(12, 3)   // Written as !enable by ati_audio_path_set_enable
#define W218X_AUDIO_PATH0_CNTL_ENABLES_SHIFT                            12
#define W218X_AUDIO_PATH0_CNTL_UNK15                                    MAKE_64BIT_MASK(15, 2)
#define W218X_AUDIO_PATH0_CNTL_UNK15_SHIFT                              15
#define W218X_AUDIO_PATH0_CNTL_UNK17                                    BIT(17)                  // Writable, reset 0
#define W218X_AUDIO_PATH0_CNTL_UNK17_SHIFT                              17
#define W218X_AUDIO_PATH0_CNTL_UNK18                                    MAKE_64BIT_MASK(18, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH0_CNTL_UNK18_SHIFT                              18
#define W218X_AUDIO_PATH0_CNTL_PATH_EN                                  BIT(23)
#define W218X_AUDIO_PATH0_CNTL_PATH_EN_SHIFT                            23
#define W218X_AUDIO_PATH0_CNTL_OEM_FLAGS                                MAKE_64BIT_MASK(24, 3)   // OEM flags, any set means busy
#define W218X_AUDIO_PATH0_CNTL_OEM_FLAGS_SHIFT                          24
#define W218X_AUDIO_PATH0_CNTL_UNK27                                    MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH0_CNTL_UNK27_SHIFT                              27

/* Audio path control */
#define W218X_AUDIO_PATH1_CNTL                                          0x1DA8
#define W218X_AUDIO_PATH1_CNTL_UNK0                                     MAKE_64BIT_MASK(0, 10)   // Writable, reset 0x183
#define W218X_AUDIO_PATH1_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH1_CNTL_UNK10                                    MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH1_CNTL_UNK10_SHIFT                              10
#define W218X_AUDIO_PATH1_CNTL_ENABLES                                  MAKE_64BIT_MASK(12, 3)   // Written as !enable by ati_audio_path_set_enable
#define W218X_AUDIO_PATH1_CNTL_ENABLES_SHIFT                            12
#define W218X_AUDIO_PATH1_CNTL_UNK15                                    MAKE_64BIT_MASK(15, 3)
#define W218X_AUDIO_PATH1_CNTL_UNK15_SHIFT                              15
#define W218X_AUDIO_PATH1_CNTL_UNK18                                    MAKE_64BIT_MASK(18, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH1_CNTL_UNK18_SHIFT                              18
#define W218X_AUDIO_PATH1_CNTL_OEM_FLAGS                                MAKE_64BIT_MASK(24, 3)
#define W218X_AUDIO_PATH1_CNTL_OEM_FLAGS_SHIFT                          24
#define W218X_AUDIO_PATH1_CNTL_UNK27                                    MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH1_CNTL_UNK27_SHIFT                              27

/* Audio path control */
#define W218X_AUDIO_PATH2_CNTL                                          0x1DAC
#define W218X_AUDIO_PATH2_CNTL_UNK0                                     BIT(0)                   // Set when on
#define W218X_AUDIO_PATH2_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH2_CNTL_UNK1                                     BIT(1)                   // Set when off
#define W218X_AUDIO_PATH2_CNTL_UNK1_SHIFT                               1
#define W218X_AUDIO_PATH2_CNTL_UNK2                                     BIT(2)                   // Cleared
#define W218X_AUDIO_PATH2_CNTL_UNK2_SHIFT                               2
#define W218X_AUDIO_PATH2_CNTL_UNK3                                     BIT(3)
#define W218X_AUDIO_PATH2_CNTL_UNK3_SHIFT                               3
#define W218X_AUDIO_PATH2_CNTL_UNK4                                     MAKE_64BIT_MASK(4, 28)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH2_CNTL_UNK4_SHIFT                               4

/* Audio path selects */
#define W218X_AUDIO_PATH3_CNTL                                          0x1DB0
#define W218X_AUDIO_PATH3_CNTL_UNK0                                     MAKE_64BIT_MASK(0, 10)   // Writable, reset 0x183
#define W218X_AUDIO_PATH3_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH3_CNTL_UNK10                                    MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH3_CNTL_UNK10_SHIFT                              10
#define W218X_AUDIO_PATH3_CNTL_SEL0                                     MAKE_64BIT_MASK(12, 3)
#define W218X_AUDIO_PATH3_CNTL_SEL0_SHIFT                               12
#define W218X_AUDIO_PATH3_CNTL_UNK15                                    BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH3_CNTL_UNK15_SHIFT                              15
#define W218X_AUDIO_PATH3_CNTL_SEL1                                     MAKE_64BIT_MASK(16, 3)
#define W218X_AUDIO_PATH3_CNTL_SEL1_SHIFT                               16
#define W218X_AUDIO_PATH3_CNTL_UNK19                                    BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH3_CNTL_UNK19_SHIFT                              19
#define W218X_AUDIO_PATH3_CNTL_SEL2                                     MAKE_64BIT_MASK(20, 3)   // Written 1
#define W218X_AUDIO_PATH3_CNTL_SEL2_SHIFT                               20
#define W218X_AUDIO_PATH3_CNTL_UNK23                                    MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH3_CNTL_UNK23_SHIFT                              23

/* Audio path selects */
#define W218X_AUDIO_PATH4_CNTL                                          0x1DB4
#define W218X_AUDIO_PATH4_CNTL_UNK0                                     MAKE_64BIT_MASK(0, 10)   // Writable, reset 0x183
#define W218X_AUDIO_PATH4_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH4_CNTL_UNK10                                    MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH4_CNTL_UNK10_SHIFT                              10
#define W218X_AUDIO_PATH4_CNTL_SEL0                                     MAKE_64BIT_MASK(12, 3)
#define W218X_AUDIO_PATH4_CNTL_SEL0_SHIFT                               12
#define W218X_AUDIO_PATH4_CNTL_UNK15                                    BIT(15)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH4_CNTL_UNK15_SHIFT                              15
#define W218X_AUDIO_PATH4_CNTL_SEL1                                     MAKE_64BIT_MASK(16, 3)
#define W218X_AUDIO_PATH4_CNTL_SEL1_SHIFT                               16
#define W218X_AUDIO_PATH4_CNTL_UNK19                                    BIT(19)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH4_CNTL_UNK19_SHIFT                              19
#define W218X_AUDIO_PATH4_CNTL_SEL2                                     MAKE_64BIT_MASK(20, 3)   // Written 2
#define W218X_AUDIO_PATH4_CNTL_SEL2_SHIFT                               20
#define W218X_AUDIO_PATH4_CNTL_UNK23                                    MAKE_64BIT_MASK(23, 9)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH4_CNTL_UNK23_SHIFT                              23

/* Audio path control */
#define W218X_AUDIO_PATH5_CNTL                                          0x1DB8
#define W218X_AUDIO_PATH5_CNTL_UNK0                                     MAKE_64BIT_MASK(0, 10)   // Writable, reset 0x183
#define W218X_AUDIO_PATH5_CNTL_UNK0_SHIFT                               0
#define W218X_AUDIO_PATH5_CNTL_UNK10                                    MAKE_64BIT_MASK(10, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH5_CNTL_UNK10_SHIFT                              10
#define W218X_AUDIO_PATH5_CNTL_UNK12                                    BIT(12)                  // Written as !enable
#define W218X_AUDIO_PATH5_CNTL_UNK12_SHIFT                              12
#define W218X_AUDIO_PATH5_CNTL_UNK13                                    MAKE_64BIT_MASK(13, 2)   // Writable, reset 0x2
#define W218X_AUDIO_PATH5_CNTL_UNK13_SHIFT                              13
#define W218X_AUDIO_PATH5_CNTL_UNK15                                    MAKE_64BIT_MASK(15, 17)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_AUDIO_PATH5_CNTL_UNK15_SHIFT                              15

/* Destination chip address */
#define W218X_DST_OFFSET                                                0x2004
#define W218X_DST_OFFSET_DST_OFFSET                                     MAKE_64BIT_MASK(0, 24)   // Bits 3:0 read 0
#define W218X_DST_OFFSET_DST_OFFSET_SHIFT                               0
#define W218X_DST_OFFSET_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_OFFSET_UNK24_SHIFT                                    24

/* Destination pitch in pixels */
#define W218X_DST_PITCH                                                 0x2008
#define W218X_DST_PITCH_DST_PITCH                                       MAKE_64BIT_MASK(0, 14)   // Bits 2:0 read 0
#define W218X_DST_PITCH_DST_PITCH_SHIFT                                 0
#define W218X_DST_PITCH_MC_DST_PITCH_MUL                                MAKE_64BIT_MASK(14, 2)   // Marvin map; does not change the pitch
#define W218X_DST_PITCH_MC_DST_PITCH_MUL_SHIFT                          14
#define W218X_DST_PITCH_UNK16                                           MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_PITCH_UNK16_SHIFT                                     16

/* Width of DST_WIDTH_HEIGHT; a write starts the operation (ati-2d-registers) */
#define W218X_DST_WIDTH                                                 0x200C

/* Height of DST_WIDTH_HEIGHT; a write does not start (ati-2d-registers) */
#define W218X_DST_HEIGHT                                                0x2010

/* X of SRC_X_Y (ati-2d-registers) */
#define W218X_SRC_X                                                     0x2014

/* Y of SRC_X_Y (ati-2d-registers) */
#define W218X_SRC_Y                                                     0x2018

/* X of DST_X_Y (ati-2d-registers) */
#define W218X_DST_X                                                     0x201C

/* Y of DST_X_Y (ati-2d-registers) */
#define W218X_DST_Y                                                     0x2020

/* Source pitch and offset; set by microcode for GMC_SRC_PITCH_OFFSET_CNTL */
#define W218X_SRC_PITCH_OFFSET                                          0x2028
#define W218X_SRC_PITCH_OFFSET_SRC_OFFSET                               MAKE_64BIT_MASK(0, 20)   // Address in units of 16 bytes, replaces SRC_OFFSET; reads 0 (ati-2d-registers)
#define W218X_SRC_PITCH_OFFSET_SRC_OFFSET_SHIFT                         0
#define W218X_SRC_PITCH_OFFSET_SRC_PITCH                                MAKE_64BIT_MASK(20, 10)  // Pitch in units of 16 pixels, replaces SRC_PITCH; reads 0 (ati-2d-registers)
#define W218X_SRC_PITCH_OFFSET_SRC_PITCH_SHIFT                          20
#define W218X_SRC_PITCH_OFFSET_SRC_PITCH_MUL                            MAKE_64BIT_MASK(30, 2)   // Marvin map; does not change the pitch
#define W218X_SRC_PITCH_OFFSET_SRC_PITCH_MUL_SHIFT                      30

/* Destination pitch and offset; set by microcode for GMC_DST_PITCH_OFFSET_CNTL */
#define W218X_DST_PITCH_OFFSET                                          0x202C
#define W218X_DST_PITCH_OFFSET_DST_OFFSET                               MAKE_64BIT_MASK(0, 20)   // Address in units of 16 bytes, replaces DST_OFFSET; reads 0 (ati-2d-registers)
#define W218X_DST_PITCH_OFFSET_DST_OFFSET_SHIFT                         0
#define W218X_DST_PITCH_OFFSET_DST_PITCH                                MAKE_64BIT_MASK(20, 10)  // Pitch in units of 16 pixels, replaces DST_PITCH; reads 0 (ati-2d-registers)
#define W218X_DST_PITCH_OFFSET_DST_PITCH_SHIFT                          20
#define W218X_DST_PITCH_OFFSET_MC_DST_PITCH_MUL                         MAKE_64BIT_MASK(30, 2)   // Marvin map; does not change the pitch
#define W218X_DST_PITCH_OFFSET_MC_DST_PITCH_MUL_SHIFT                   30

/* Source position, Y in bits 31:16; reads 0 (ati-2d-registers) */
#define W218X_SRC_Y_X                                                   0x2034
#define W218X_SRC_Y_X_SRC_X                                             MAKE_64BIT_MASK(0, 14)   // X
#define W218X_SRC_Y_X_SRC_X_SHIFT                                       0
#define W218X_SRC_Y_X_SRC_Y                                             MAKE_64BIT_MASK(16, 14)  // Y
#define W218X_SRC_Y_X_SRC_Y_SHIFT                                       16

/* Destination position, Y in bits 31:16 */
#define W218X_DST_Y_X                                                   0x2038
#define W218X_DST_Y_X_DST_X                                             MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_Y_X_DST_X_SHIFT                                       0
#define W218X_DST_Y_X_UNK14                                             MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_Y_X_UNK14_SHIFT                                       14
#define W218X_DST_Y_X_DST_Y                                             MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_Y_X_DST_Y_SHIFT                                       16
#define W218X_DST_Y_X_UNK30                                             MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_Y_X_UNK30_SHIFT                                       30

/* Operation size, height in bits 31:16; a write starts the operation */
#define W218X_DST_HEIGHT_WIDTH                                          0x203C
#define W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B0                             MAKE_64BIT_MASK(0, 8)    // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B0_SHIFT                       0
#define W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B1                             MAKE_64BIT_MASK(8, 6)    // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_WIDTH_DST_WIDTH_B1_SHIFT                       8
#define W218X_DST_HEIGHT_WIDTH_UNK14                                    MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_HEIGHT_WIDTH_UNK14_SHIFT                              14
#define W218X_DST_HEIGHT_WIDTH_DST_HEIGHT                               MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_WIDTH_DST_HEIGHT_SHIFT                         16
#define W218X_DST_HEIGHT_WIDTH_UNK30                                    MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_HEIGHT_WIDTH_UNK30_SHIFT                              30

/* E2 source width */
#define W218X_SRC_WIDTH                                                 0x2040
#define W218X_SRC_WIDTH_SRC_WIDTH                                       MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_SRC_WIDTH_SRC_WIDTH_SHIFT                                 0
#define W218X_SRC_WIDTH_UNK14                                           MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_WIDTH_UNK14_SHIFT                                     14

/* E2 source height */
#define W218X_SRC_HEIGHT                                                0x2044
#define W218X_SRC_HEIGHT_SRC_HEIGHT                                     MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_SRC_HEIGHT_SRC_HEIGHT_SHIFT                               0
#define W218X_SRC_HEIGHT_UNK14                                          MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_HEIGHT_UNK14_SHIFT                                    14

/* E2 source increment */
#define W218X_SRC_INC                                                   0x2048
#define W218X_SRC_INC_SRC_XINC                                          MAKE_64BIT_MASK(0, 14)   // Horizontal step, 0x1000 = one pixel; 14 bits (ati-reg-probe)
#define W218X_SRC_INC_SRC_XINC_SHIFT                                    0
#define W218X_SRC_INC_UNK14                                             MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_INC_UNK14_SHIFT                                       14
#define W218X_SRC_INC_SRC_YINC                                          MAKE_64BIT_MASK(16, 14)  // Vertical step, 0x1000 = one row; 14 bits (ati-reg-probe)
#define W218X_SRC_INC_SRC_YINC_SHIFT                                    16
#define W218X_SRC_INC_UNK30                                             MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_INC_UNK30_SHIFT                                       30

/* X of SRC2_X_Y (ati-2d-registers) */
#define W218X_SRC2_X                                                    0x2050

/* Y of SRC2_X_Y (ati-2d-registers) */
#define W218X_SRC2_Y                                                    0x2054

/* Second source position, signed quarter pixels for MC2; E2 scaling takes quarter pixels, start of the lower row of every pixel */
#define W218X_SRC2_X_Y                                                  0x2058
#define W218X_SRC2_X_Y_SRC_Y                                            MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC2_X_Y_SRC_Y_SHIFT                                      0
#define W218X_SRC2_X_Y_UNK14                                            MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_X_Y_UNK14_SHIFT                                      14
#define W218X_SRC2_X_Y_SRC_X                                            MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC2_X_Y_SRC_X_SHIFT                                      16
#define W218X_SRC2_X_Y_UNK30                                            MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_X_Y_UNK30_SHIFT                                      30

/* Second source chip address */
#define W218X_SRC2_OFFSET                                               0x2060
#define W218X_SRC2_OFFSET_SRC2_OFFSET                                   MAKE_64BIT_MASK(0, 24)   // Bits 3:0 read 0
#define W218X_SRC2_OFFSET_SRC2_OFFSET_SHIFT                             0
#define W218X_SRC2_OFFSET_UNK24                                         MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_OFFSET_UNK24_SHIFT                                   24

/* Second source pitch in pixels */
#define W218X_SRC2_PITCH                                                0x2064
#define W218X_SRC2_PITCH_SRC2_PITCH                                     MAKE_64BIT_MASK(0, 14)   // Bits 2:0 read 0
#define W218X_SRC2_PITCH_SRC2_PITCH_SHIFT                               0
#define W218X_SRC2_PITCH_SRC2_PITCH_MUL                                 MAKE_64BIT_MASK(14, 2)   // Marvin map; does not change the pitch
#define W218X_SRC2_PITCH_SRC2_PITCH_MUL_SHIFT                           14
#define W218X_SRC2_PITCH_UNK16                                          MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_PITCH_UNK16_SHIFT                                    16

/* Second source pitch and offset; reads 0 (ati-e2-control) */
#define W218X_SRC2_PITCH_OFFSET                                         0x2068
#define W218X_SRC2_PITCH_OFFSET_SRC2_OFFSET                             MAKE_64BIT_MASK(0, 20)   // Address in units of 16 bytes, replaces SRC2_OFFSET
#define W218X_SRC2_PITCH_OFFSET_SRC2_OFFSET_SHIFT                       0
#define W218X_SRC2_PITCH_OFFSET_SRC2_PITCH                              MAKE_64BIT_MASK(20, 10)  // Pitch in units of 16 pixels, replaces SRC2_PITCH
#define W218X_SRC2_PITCH_OFFSET_SRC2_PITCH_SHIFT                        20

/* 2D operation setup; a write also sets DST_X_DIR and DST_Y_DIR */
#define W218X_DP_GUI_MASTER_CNTL                                        0x206C
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_PITCH_OFFSET_CNTL              BIT(0)                   // Take the source from SRC_OFFSET and SRC_PITCH
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_PITCH_OFFSET_CNTL_SHIFT        0
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_PITCH_OFFSET_CNTL              BIT(1)                   // Take the destination from DST_OFFSET and DST_PITCH
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_PITCH_OFFSET_CNTL_SHIFT        1
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_CLIPPING                       BIT(2)                   // Clip the source to SRC_SC_BOTTOM_RIGHT
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_CLIPPING_SHIFT                 2
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_CLIPPING                       BIT(3)                   // Clip the destination to the scissor
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_CLIPPING_SHIFT                 3
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE                     MAKE_64BIT_MASK(4, 4)    // Brush type; 3, 4, 5, 9, 11 and 12 hang the engine, 14 is a solid colour
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_SHIFT               4
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOOPA          0x0
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOTRA          0x10
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8MONOTRA_INV      0x20
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOOPA         0x60
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOTRA         0x70
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_32x1MONOTRA_INV     0x80
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_8x8COLOR            0xA0
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_SOLIDCOLOR          0xD0
#define W218X_DP_GUI_MASTER_CNTL_GMC_BRUSH_DATATYPE_NONE                0xF0
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE                       MAKE_64BIT_MASK(8, 4)    // Destination pixel format; 0 and 6-15 draw nothing (ati-2d-geometry)
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_SHIFT                 8
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_4BPP                  0x100
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_8BPP                  0x200
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_1555            0x300
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_565             0x400
#define W218X_DP_GUI_MASTER_CNTL_GMC_DST_DATATYPE_16BPP_444             0x500
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE                       MAKE_64BIT_MASK(12, 3)   // Source pixel format
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_SHIFT                 12
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_OPA              0x0
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_TRA              0x1000
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_1BPP_TRA_INV          0x2000
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_COLOR_SAME_AS_DST     0x3000
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_SOLID_COLOR_BLT       0x4000
#define W218X_DP_GUI_MASTER_CNTL_GMC_SRC_DATATYPE_4BPP                  0x5000
#define W218X_DP_GUI_MASTER_CNTL_GMC_BYTE_PIX_ORDER                     BIT(15)                  // Mono pixels of a byte from the least significant bit, 0 from the most significant one (ati-2d-brush)
#define W218X_DP_GUI_MASTER_CNTL_GMC_BYTE_PIX_ORDER_SHIFT               15
#define W218X_DP_GUI_MASTER_CNTL_GMC_DEFAULT_SEL                        BIT(16)                  // Without GMC_DST_CLIPPING clip to DEFAULT2_SC_BOTTOM_RIGHT instead of DEFAULT_SC_BOTTOM_RIGHT (ati-2d-registers)
#define W218X_DP_GUI_MASTER_CNTL_GMC_DEFAULT_SEL_SHIFT                  16
#define W218X_DP_GUI_MASTER_CNTL_GMC_ROP3                               MAKE_64BIT_MASK(17, 8)   // Raster operation
#define W218X_DP_GUI_MASTER_CNTL_GMC_ROP3_SHIFT                         17
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE                      MAKE_64BIT_MASK(25, 3)   // Source location; 0 and 5-7 read zeros (ati-2d-geometry)
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_SHIFT                25
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_MEM_LINEAR           0x2000000
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_MEM_RECTANGULAR      0x4000000
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_HOSTDATA_BIT         0x6000000
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_SRC_SOURCE_HOSTDATA_BYTE        0x8000000
#define W218X_DP_GUI_MASTER_CNTL_GMC_CLR_CMP_FCN_DIS                    BIT(28)                  // Disable colour compare
#define W218X_DP_GUI_MASTER_CNTL_GMC_CLR_CMP_FCN_DIS_SHIFT              28
#define W218X_DP_GUI_MASTER_CNTL_UNK29                                  BIT(29)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_GUI_MASTER_CNTL_UNK29_SHIFT                            29
#define W218X_DP_GUI_MASTER_CNTL_GMC_WR_MSK_DIS                         BIT(30)                  // Disable DP_WRITE_MSK
#define W218X_DP_GUI_MASTER_CNTL_GMC_WR_MSK_DIS_SHIFT                   30
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_OP                              BIT(31)                  // Route the operation through E2 arithmetic
#define W218X_DP_GUI_MASTER_CNTL_GMC_DP_OP_SHIFT                        31

/* Brush origin */
#define W218X_BRUSH_Y_X                                                 0x2074
#define W218X_BRUSH_Y_X_BRUSH_X                                         MAKE_64BIT_MASK(0, 6)    // Horizontal origin, modulo the brush size; start bit of a pen in lines (ati-2d-brush)
#define W218X_BRUSH_Y_X_BRUSH_X_SHIFT                                   0
#define W218X_BRUSH_Y_X_UNK6                                            MAKE_64BIT_MASK(6, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_BRUSH_Y_X_UNK6_SHIFT                                      6
#define W218X_BRUSH_Y_X_BRUSH_Y                                         MAKE_64BIT_MASK(8, 6)    // Vertical origin, modulo the brush size (ati-2d-brush)
#define W218X_BRUSH_Y_X_BRUSH_Y_SHIFT                                   8
#define W218X_BRUSH_Y_X_UNK14                                           MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_BRUSH_Y_X_UNK14_SHIFT                                     14

/* Brush background colour */
#define W218X_DP_BRUSH_BKGD_CLR                                         0x2078
#define W218X_DP_BRUSH_BKGD_CLR_DP_BRUSH_BKGD_CLR                       MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_DP_BRUSH_BKGD_CLR_DP_BRUSH_BKGD_CLR_SHIFT                 0

/* Brush foreground colour */
#define W218X_DP_BRUSH_FRGD_CLR                                         0x207C
#define W218X_DP_BRUSH_FRGD_CLR_DP_BRUSH_FRGD_CLR                       MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_DP_BRUSH_FRGD_CLR_DP_BRUSH_FRGD_CLR_SHIFT                 0

/* Second source width */
#define W218X_SRC2_WIDTH                                                0x2080
#define W218X_SRC2_WIDTH_SRC2_WIDTH                                     MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_SRC2_WIDTH_SRC2_WIDTH_SHIFT                               0
#define W218X_SRC2_WIDTH_UNK14                                          MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_WIDTH_UNK14_SHIFT                                    14

/* Second source height */
#define W218X_SRC2_HEIGHT                                               0x2084
#define W218X_SRC2_HEIGHT_SRC2_HEIGHT                                   MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_SRC2_HEIGHT_SRC2_HEIGHT_SHIFT                             0
#define W218X_SRC2_HEIGHT_UNK14                                         MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_HEIGHT_UNK14_SHIFT                                   14

/* Second source increment */
#define W218X_SRC2_INC                                                  0x2088
#define W218X_SRC2_INC_SRC2_XINC                                        MAKE_64BIT_MASK(0, 14)   // Horizontal step, 0x1000 = one pixel (SRC_INC layout, ati-reg-probe)
#define W218X_SRC2_INC_SRC2_XINC_SHIFT                                  0
#define W218X_SRC2_INC_UNK14                                            MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_INC_UNK14_SHIFT                                      14
#define W218X_SRC2_INC_SRC2_YINC                                        MAKE_64BIT_MASK(16, 14)  // Vertical step, 0x1000 = one row (SRC_INC layout, ati-reg-probe)
#define W218X_SRC2_INC_SRC2_YINC_SHIFT                                  16
#define W218X_SRC2_INC_UNK30                                            MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC2_INC_UNK30_SHIFT                                      30

/* Brush pattern chip address */
#define W218X_BRUSH_OFFSET                                              0x208C
#define W218X_BRUSH_OFFSET_BRUSH_OFFSET                                 MAKE_64BIT_MASK(0, 24)   // Bits 3:0 read 0; the bits below the size of the pattern are ignored (ati-2d-brush)
#define W218X_BRUSH_OFFSET_BRUSH_OFFSET_SHIFT                           0
#define W218X_BRUSH_OFFSET_UNK24                                        MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_BRUSH_OFFSET_UNK24_SHIFT                                  24

/* Line start point, Y in bits 31:16 */
#define W218X_DST_LINE_START                                            0x2090
#define W218X_DST_LINE_START_DST_START_X                                MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_DST_LINE_START_DST_START_X_SHIFT                          0
#define W218X_DST_LINE_START_UNK14                                      MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_LINE_START_UNK14_SHIFT                                14
#define W218X_DST_LINE_START_DST_START_Y                                MAKE_64BIT_MASK(16, 14)  // Marvin map; writable on the W2182
#define W218X_DST_LINE_START_DST_START_Y_SHIFT                          16
#define W218X_DST_LINE_START_UNK30                                      MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_LINE_START_UNK30_SHIFT                                30

/* Line end point, Y in bits 31:16; a write draws the line without the end point, a line of zero length as one point (ati-2d-geometry) */
#define W218X_DST_LINE_END                                              0x2094
#define W218X_DST_LINE_END_DST_END_X                                    MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_DST_LINE_END_DST_END_X_SHIFT                              0
#define W218X_DST_LINE_END_UNK14                                        MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_LINE_END_UNK14_SHIFT                                  14
#define W218X_DST_LINE_END_DST_END_Y_B0                                 MAKE_64BIT_MASK(16, 8)   // Marvin map; writable on the W2182
#define W218X_DST_LINE_END_DST_END_Y_B0_SHIFT                           16
#define W218X_DST_LINE_END_DST_END_Y_B1                                 MAKE_64BIT_MASK(24, 6)   // Marvin map; writable on the W2182
#define W218X_DST_LINE_END_DST_END_Y_B1_SHIFT                           24
#define W218X_DST_LINE_END_UNK30                                        MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_LINE_END_UNK30_SHIFT                                  30

/* Surface of the source and the destination while their GMC_*_PITCH_OFFSET_CNTL is 0 (ati-2d-registers) */
#define W218X_DEFAULT_PITCH_OFFSET                                      0x20A0
#define W218X_DEFAULT_PITCH_OFFSET_OFFSET                               MAKE_64BIT_MASK(0, 20)   // Address in units of 16 bytes
#define W218X_DEFAULT_PITCH_OFFSET_OFFSET_SHIFT                         0
#define W218X_DEFAULT_PITCH_OFFSET_PITCH                                MAKE_64BIT_MASK(20, 10)  // Pitch in units of 16 pixels
#define W218X_DEFAULT_PITCH_OFFSET_PITCH_SHIFT                          20

/* Default scissor; 0 at reset clips everything */
#define W218X_DEFAULT_SC_BOTTOM_RIGHT                                   0x20A8
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT                  MAKE_64BIT_MASK(0, 14)   // Marvin map; writable on the W2182
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT_SHIFT            0
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK14                             MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK14_SHIFT                       14
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM                 MAKE_64BIT_MASK(16, 14)  // Marvin map; writable on the W2182
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM_SHIFT           16
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK30                             MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEFAULT_SC_BOTTOM_RIGHT_UNK30_SHIFT                       30

/* Default scissor while GMC_DEFAULT_SEL is 1; 0 at reset clips everything (ati-2d-registers) */
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT                                  0x20AC
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT                 MAKE_64BIT_MASK(0, 14)   // Right, exclusive
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_RIGHT_SHIFT           0
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK14                            MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK14_SHIFT                      14
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM                MAKE_64BIT_MASK(16, 14)  // Bottom, exclusive
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_DEFAULT_SC_BOTTOM_SHIFT          16
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK30                            MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEFAULT2_SC_BOTTOM_RIGHT_UNK30_SHIFT                      30

/* Reference surface 1 of the motion compensation, index 0 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF1_PITCH_OFFSET                                         0x20B8
#define W218X_REF1_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF1_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF1_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF1_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF1_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF1_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF1_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF1_PITCH_OFFSET_UNK30_SHIFT                             30

/* Reference surface 2 of the motion compensation, index 1 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF2_PITCH_OFFSET                                         0x20BC
#define W218X_REF2_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF2_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF2_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF2_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF2_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF2_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF2_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF2_PITCH_OFFSET_UNK30_SHIFT                             30

/* Reference surface 3 of the motion compensation, index 2 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF3_PITCH_OFFSET                                         0x20C0
#define W218X_REF3_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF3_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF3_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF3_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF3_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF3_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF3_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF3_PITCH_OFFSET_UNK30_SHIFT                             30

/* Reference surface 4 of the motion compensation, index 3 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF4_PITCH_OFFSET                                         0x20C4
#define W218X_REF4_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF4_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF4_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF4_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF4_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF4_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF4_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF4_PITCH_OFFSET_UNK30_SHIFT                             30

/* Reference surface 5 of the motion compensation, index 4 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF5_PITCH_OFFSET                                         0x20C8
#define W218X_REF5_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF5_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF5_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF5_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF5_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF5_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF5_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF5_PITCH_OFFSET_UNK30_SHIFT                             30

/* Reference surface 6 of the motion compensation, index 5 of MVC_CNTL_START (ati-motion-compensation) */
#define W218X_REF6_PITCH_OFFSET                                         0x20CC
#define W218X_REF6_PITCH_OFFSET_OFFSET                                  MAKE_64BIT_MASK(0, 20)   // Chip address bits 23:4
#define W218X_REF6_PITCH_OFFSET_OFFSET_SHIFT                            0
#define W218X_REF6_PITCH_OFFSET_UNK20                                   MAKE_64BIT_MASK(20, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF6_PITCH_OFFSET_UNK20_SHIFT                             20
#define W218X_REF6_PITCH_OFFSET_PITCH                                   MAKE_64BIT_MASK(22, 8)   // Bytes per line in units of 8
#define W218X_REF6_PITCH_OFFSET_PITCH_SHIFT                             22
#define W218X_REF6_PITCH_OFFSET_UNK30                                   MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_REF6_PITCH_OFFSET_UNK30_SHIFT                             30

/* Left of SC_TOP_LEFT (ati-2d-registers) */
#define W218X_SC_LEFT                                                   0x2140

/* Right of SC_BOTTOM_RIGHT (ati-2d-registers) */
#define W218X_SC_RIGHT                                                  0x2144

/* Top of SC_TOP_LEFT (ati-2d-registers) */
#define W218X_SC_TOP                                                    0x2148

/* Bottom of SC_BOTTOM_RIGHT (ati-2d-registers) */
#define W218X_SC_BOTTOM                                                 0x214C

/* Right of SRC_SC_BOTTOM_RIGHT (ati-2d-registers) */
#define W218X_SRC_SC_RIGHT                                              0x2154

/* Bottom of SRC_SC_BOTTOM_RIGHT (ati-2d-registers) */
#define W218X_SRC_SC_BOTTOM                                             0x215C

/* Span width in bits 31:16 and X; a write fills the span at DST_HEIGHT_Y */
#define W218X_DST_WIDTH_X                                               0x2188
#define W218X_DST_WIDTH_X_DST_X                                         MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_X_DST_X_SHIFT                                   0
#define W218X_DST_WIDTH_X_UNK14                                         MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_WIDTH_X_UNK14_SHIFT                                   14
#define W218X_DST_WIDTH_X_DST_WIDTH_B0                                  MAKE_64BIT_MASK(16, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_X_DST_WIDTH_B0_SHIFT                            16
#define W218X_DST_WIDTH_X_DST_WIDTH_B1                                  MAKE_64BIT_MASK(24, 6)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_X_DST_WIDTH_B1_SHIFT                            24
#define W218X_DST_WIDTH_X_UNK30                                         MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_WIDTH_X_UNK30_SHIFT                                   30

/* Glyph height in bits 31:24, width in 23:16; a write starts the operation */
#define W218X_DST_HEIGHT_WIDTH_8                                        0x218C
#define W218X_DST_HEIGHT_WIDTH_8_UNK0                                   MAKE_64BIT_MASK(0, 16)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_HEIGHT_WIDTH_8_UNK0_SHIFT                             0
#define W218X_DST_HEIGHT_WIDTH_8_DST_WIDTH_B0                           MAKE_64BIT_MASK(16, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_WIDTH_8_DST_WIDTH_B0_SHIFT                     16
#define W218X_DST_HEIGHT_WIDTH_8_DST_HEIGHT                             MAKE_64BIT_MASK(24, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_WIDTH_8_DST_HEIGHT_SHIFT                       24

/* Source position, X in bits 31:16; E2 scaling takes quarter pixels; the motion compensation takes signed quarter pixels with bit 0 ignored */
#define W218X_SRC_X_Y                                                   0x2190
#define W218X_SRC_X_Y_SRC_Y                                             MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC_X_Y_SRC_Y_SHIFT                                       0
#define W218X_SRC_X_Y_UNK14                                             MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_X_Y_UNK14_SHIFT                                       14
#define W218X_SRC_X_Y_SRC_X                                             MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC_X_Y_SRC_X_SHIFT                                       16
#define W218X_SRC_X_Y_UNK30                                             MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_X_Y_UNK30_SHIFT                                       30

/* Destination position, X in bits 31:16 */
#define W218X_DST_X_Y                                                   0x2194
#define W218X_DST_X_Y_DST_Y                                             MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_X_Y_DST_Y_SHIFT                                       0
#define W218X_DST_X_Y_UNK14                                             MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_X_Y_UNK14_SHIFT                                       14
#define W218X_DST_X_Y_DST_X                                             MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_X_Y_DST_X_SHIFT                                       16
#define W218X_DST_X_Y_UNK30                                             MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_X_Y_UNK30_SHIFT                                       30

/* Operation size, width in bits 31:16; a write starts the operation */
#define W218X_DST_WIDTH_HEIGHT                                          0x2198
#define W218X_DST_WIDTH_HEIGHT_DST_HEIGHT                               MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_HEIGHT_DST_HEIGHT_SHIFT                         0
#define W218X_DST_WIDTH_HEIGHT_UNK14                                    MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_WIDTH_HEIGHT_UNK14_SHIFT                              14
#define W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B0                             MAKE_64BIT_MASK(16, 8)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B0_SHIFT                       16
#define W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B1                             MAKE_64BIT_MASK(24, 6)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_WIDTH_HEIGHT_DST_WIDTH_B1_SHIFT                       24
#define W218X_DST_WIDTH_HEIGHT_UNK30                                    MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_WIDTH_HEIGHT_UNK30_SHIFT                              30

/* Span height in bits 31:16 and Y */
#define W218X_DST_HEIGHT_Y                                              0x21A0
#define W218X_DST_HEIGHT_Y_DST_Y                                        MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_Y_DST_Y_SHIFT                                  0
#define W218X_DST_HEIGHT_Y_UNK14                                        MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_HEIGHT_Y_UNK14_SHIFT                                  14
#define W218X_DST_HEIGHT_Y_DST_HEIGHT                                   MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_DST_HEIGHT_Y_DST_HEIGHT_SHIFT                             16
#define W218X_DST_HEIGHT_Y_UNK30                                        MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DST_HEIGHT_Y_UNK30_SHIFT                                  30

/* Source chip address */
#define W218X_SRC_OFFSET                                                0x21AC
#define W218X_SRC_OFFSET_SRC_OFFSET                                     MAKE_64BIT_MASK(0, 24)   // Bits 3:0 read 0
#define W218X_SRC_OFFSET_SRC_OFFSET_SHIFT                               0
#define W218X_SRC_OFFSET_UNK24                                          MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_OFFSET_UNK24_SHIFT                                    24

/* Source pitch in pixels */
#define W218X_SRC_PITCH                                                 0x21B0
#define W218X_SRC_PITCH_SRC_PITCH                                       MAKE_64BIT_MASK(0, 14)   // Bits 2:0 read 0
#define W218X_SRC_PITCH_SRC_PITCH_SHIFT                                 0
#define W218X_SRC_PITCH_SRC_PITCH_MUL                                   MAKE_64BIT_MASK(14, 2)   // Marvin map; does not change the pitch
#define W218X_SRC_PITCH_SRC_PITCH_MUL_SHIFT                             14
#define W218X_SRC_PITCH_UNK16                                           MAKE_64BIT_MASK(16, 16)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_PITCH_UNK16_SHIFT                                     16

/* Scissor top left, inclusive */
#define W218X_SC_TOP_LEFT                                               0x21BC
#define W218X_SC_TOP_LEFT_SC_LEFT                                       MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SC_TOP_LEFT_SC_LEFT_SHIFT                                 0
#define W218X_SC_TOP_LEFT_UNK14                                         MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SC_TOP_LEFT_UNK14_SHIFT                                   14
#define W218X_SC_TOP_LEFT_SC_TOP                                        MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_SC_TOP_LEFT_SC_TOP_SHIFT                                  16
#define W218X_SC_TOP_LEFT_UNK30                                         MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SC_TOP_LEFT_UNK30_SHIFT                                   30

/* Scissor bottom right, exclusive */
#define W218X_SC_BOTTOM_RIGHT                                           0x21C0
#define W218X_SC_BOTTOM_RIGHT_SC_RIGHT                                  MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SC_BOTTOM_RIGHT_SC_RIGHT_SHIFT                            0
#define W218X_SC_BOTTOM_RIGHT_UNK14                                     MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SC_BOTTOM_RIGHT_UNK14_SHIFT                               14
#define W218X_SC_BOTTOM_RIGHT_SC_BOTTOM                                 MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_SC_BOTTOM_RIGHT_SC_BOTTOM_SHIFT                           16
#define W218X_SC_BOTTOM_RIGHT_UNK30                                     MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SC_BOTTOM_RIGHT_UNK30_SHIFT                               30

/* Source clip bottom right, exclusive; the last column and line of the motion compensation, which repeats them outside; reads 0 */
#define W218X_SRC_SC_BOTTOM_RIGHT                                       0x21C4
#define W218X_SRC_SC_BOTTOM_RIGHT_SC_RIGHT                              MAKE_64BIT_MASK(0, 14)   // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC_SC_BOTTOM_RIGHT_SC_RIGHT_SHIFT                        0
#define W218X_SRC_SC_BOTTOM_RIGHT_UNK14                                 MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_SC_BOTTOM_RIGHT_UNK14_SHIFT                           14
#define W218X_SRC_SC_BOTTOM_RIGHT_SC_BOTTOM                             MAKE_64BIT_MASK(16, 14)  // Marvin map; reads 0 after writes on the W2182
#define W218X_SRC_SC_BOTTOM_RIGHT_SC_BOTTOM_SHIFT                       16
#define W218X_SRC_SC_BOTTOM_RIGHT_UNK30                                 MAKE_64BIT_MASK(30, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_SRC_SC_BOTTOM_RIGHT_UNK30_SHIFT                           30

/* Directions */
#define W218X_DP_CNTL                                                   0x21C8
#define W218X_DP_CNTL_DST_X_DIR                                         BIT(0)                   // Destination left to right
#define W218X_DP_CNTL_DST_X_DIR_SHIFT                                   0
#define W218X_DP_CNTL_DST_Y_DIR                                         BIT(1)                   // Destination top to bottom
#define W218X_DP_CNTL_DST_Y_DIR_SHIFT                                   1
#define W218X_DP_CNTL_SRC_X_DIR                                         BIT(2)                   // Source left to right
#define W218X_DP_CNTL_SRC_X_DIR_SHIFT                                   2
#define W218X_DP_CNTL_SRC_Y_DIR                                         BIT(3)                   // Source top to bottom
#define W218X_DP_CNTL_SRC_Y_DIR_SHIFT                                   3
#define W218X_DP_CNTL_DST_MAJOR_X                                       BIT(4)                   // Destination walks rows first
#define W218X_DP_CNTL_DST_MAJOR_X_SHIFT                                 4
#define W218X_DP_CNTL_SRC_MAJOR_X                                       BIT(5)                   // Source walks rows first
#define W218X_DP_CNTL_SRC_MAJOR_X_SHIFT                                 5
#define W218X_DP_CNTL_UNK6                                              MAKE_64BIT_MASK(6, 26)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_CNTL_UNK6_SHIFT                                        6

/* Destination directions of DP_CNTL */
#define W218X_DP_CNTL_DST_DIR                                           0x21CC
#define W218X_DP_CNTL_DST_DIR_UNK0                                      MAKE_64BIT_MASK(0, 15)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_CNTL_DST_DIR_UNK0_SHIFT                                0
#define W218X_DP_CNTL_DST_DIR_DST_Y_DIR                                 BIT(15)                  // Marvin map; writable on the W2182
#define W218X_DP_CNTL_DST_DIR_DST_Y_DIR_SHIFT                           15
#define W218X_DP_CNTL_DST_DIR_UNK16                                     MAKE_64BIT_MASK(16, 15)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_CNTL_DST_DIR_UNK16_SHIFT                               16
#define W218X_DP_CNTL_DST_DIR_DST_X_DIR                                 BIT(31)                  // Marvin map; writable on the W2182
#define W218X_DP_CNTL_DST_DIR_DST_X_DIR_SHIFT                           31

/* Loads the destination and starts a motion compensation when E2_ARITHMETIC_CNTL.OPCODE is MC1 to IDCT_ONLY_IFRAME (ati-motion-compensation); starts no other operation (ati-2d-registers) */
#define W218X_MVC_CNTL_START                                            0x21E0
#define W218X_MVC_CNTL_START_MC_CNTL_SRC_1_INDEX                        MAKE_64BIT_MASK(0, 4)    // First source: 0 to 5 are REF1 to REF6, 6 is SRC_OFFSET, 7 is SRC2_OFFSET, bit 3 has no effect
#define W218X_MVC_CNTL_START_MC_CNTL_SRC_1_INDEX_SHIFT                  0
#define W218X_MVC_CNTL_START_MC_CNTL_DST_OFFSET                         MAKE_64BIT_MASK(4, 20)   // Written to DST_OFFSET in units of 16 bytes
#define W218X_MVC_CNTL_START_MC_CNTL_DST_OFFSET_SHIFT                   4
#define W218X_MVC_CNTL_START_MC_DST_PITCH_MUL                           MAKE_64BIT_MASK(24, 2)   // Written to MC_DST_PITCH_MUL of DST_PITCH; 1 doubles the line step and the source clip of the motion compensation, 2 multiplies them by 4, 3 is the same as 0
#define W218X_MVC_CNTL_START_MC_DST_PITCH_MUL_SHIFT                     24
#define W218X_MVC_CNTL_START_MC_CNTL_SRC_2_INDEX                        MAKE_64BIT_MASK(26, 3)   // Second source of MC2 and MC2_IDCT, numbered like the first one
#define W218X_MVC_CNTL_START_MC_CNTL_SRC_2_INDEX_SHIFT                  26
#define W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL                   MAKE_64BIT_MASK(29, 3)   // Size of the motion compensation; 2 to 7 finish without output
#define W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SHIFT             29
#define W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X4          0x0
#define W218X_MVC_CNTL_START_MC_CNTL_WIDTH_HEIGHT_SEL_SIZE_8X8          0x20000000

/* E2 global alpha, one byte per channel (ati-2d) */
#define W218X_GLOBAL_ALPHA                                              0x2210
#define W218X_GLOBAL_ALPHA_ALPHA_R                                      MAKE_64BIT_MASK(0, 8)    // Red and grey
#define W218X_GLOBAL_ALPHA_ALPHA_R_SHIFT                                0
#define W218X_GLOBAL_ALPHA_ALPHA_G                                      MAKE_64BIT_MASK(8, 8)    // Green
#define W218X_GLOBAL_ALPHA_ALPHA_G_SHIFT                                8
#define W218X_GLOBAL_ALPHA_ALPHA_B                                      MAKE_64BIT_MASK(16, 8)   // Blue
#define W218X_GLOBAL_ALPHA_ALPHA_B_SHIFT                                16
#define W218X_GLOBAL_ALPHA_ALPHA_A                                      MAKE_64BIT_MASK(24, 8)   // Alpha channel: weight in the blends at ARGB4444, bit 0 is added or subtracted at ARGB1555
#define W218X_GLOBAL_ALPHA_ALPHA_A_SHIFT                                24

/* Marvin map: E2 filter coefficients; no effect, LF_SRC2 still writes 0 (ati-e2-control) */
#define W218X_FILTER_COEF                                               0x2214

/* No effect on fills, copies, lines and E2 operations; reads 0x00000000 after power-up, all bits writable */
#define W218X_MMREG_2218                                                0x2218

/* E2 arithmetic setup */
#define W218X_E2_ARITHMETIC_CNTL                                        0x2220
#define W218X_E2_ARITHMETIC_CNTL_OPCODE                                 MAKE_64BIT_MASK(0, 5)    // Operation
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_SHIFT                           0
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_GLBALP_ADD_SRC2                 0x0
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_GLBALP_SUB_SRC2                 0x1
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_ADD_SRC2                   0x2
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_SUB_SRC2                   0x3
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_SADDBLEND_SRC2              0x4
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_CADDBLEND_SRC2              0x5
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_DST_CSUBBLEND_SRC2              0x6
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_LF_SRC2                         0x7
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_SCALE_SRC2                      0x8
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_STRETCH_SRC2                    0x9
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_SRC1_4BPPCPYWEXP                0xA
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_MC1                             0xB
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_MC2                             0xC
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_MC1_IDCT                        0xD
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_MC2_IDCT                        0xE
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_IDCT_ONLY_IFRAME                0xF
#define W218X_E2_ARITHMETIC_CNTL_OPCODE_DELTA                           0x10
#define W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT                             MAKE_64BIT_MASK(5, 4)    // Arithmetic shift of the result by bits 2:0, to the right without SHIFT_LEFT; 6 shifts by 8, 7 is the OR of the shifts by 3, 5 and 8 (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_SHIFTRIGHT_SHIFT                       5
#define W218X_E2_ARITHMETIC_CNTL_CLAMP                                  BIT(9)                   // Saturate instead of wrapping
#define W218X_E2_ARITHMETIC_CNTL_CLAMP_SHIFT                            9
#define W218X_E2_ARITHMETIC_CNTL_ROUNDING                               MAKE_64BIT_MASK(10, 2)   // Changes nothing (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_ROUNDING_SHIFT                         10
#define W218X_E2_ARITHMETIC_CNTL_FILTER_N                               MAKE_64BIT_MASK(12, 3)   // Changes nothing, also LF_SRC2 still writes 0 (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_FILTER_N_SHIFT                         12
#define W218X_E2_ARITHMETIC_CNTL_SHIFT_LEFT                             BIT(15)                  // SHIFTRIGHT shifts left (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_SHIFT_LEFT_SHIFT                       15
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV                           BIT(16)                  // Use 15 minus the source factor
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_INV_SHIFT                     16
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND                               MAKE_64BIT_MASK(17, 4)   // Source factor
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SHIFT                         17
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_GLOBALALPHA                   0x0
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_ZERO                          0x20000
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_SRC2ALPHA                     0x40000
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_DSTALPHA                      0x60000
#define W218X_E2_ARITHMETIC_CNTL_SRCBLEND_ALPHA1PLANE                   0x80000
#define W218X_E2_ARITHMETIC_CNTL_UNK21                                  MAKE_64BIT_MASK(21, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_E2_ARITHMETIC_CNTL_UNK21_SHIFT                            21
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV                           BIT(24)                  // Use 15 minus the destination factor
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND_INV_SHIFT                     24
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND                               MAKE_64BIT_MASK(25, 4)   // Destination factor
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND_SHIFT                         25
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND_GLOBALALPHA                   0x0
#define W218X_E2_ARITHMETIC_CNTL_DSTBLEND_ZERO                          0x2000000
#define W218X_E2_ARITHMETIC_CNTL_DST_SIGNED                             BIT(29)                  // Operations 2 and 3 become a saturating SRC2 plus SRC1; at 8 bpp bit 3 of SRC1 makes it negative (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_DST_SIGNED_SHIFT                       29
#define W218X_E2_ARITHMETIC_CNTL_AUTOINC                                BIT(30)                  // Every row repeats its first SRC2 pixel, SRC1 counts as 0 (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_AUTOINC_SHIFT                          30
#define W218X_E2_ARITHMETIC_CNTL_MC_BLEND_ROUND_DISABLE                 BIT(31)                  // Changes nothing (ati-e2-control)
#define W218X_E2_ARITHMETIC_CNTL_MC_BLEND_ROUND_DISABLE_SHIFT           31

/* Colour compare control */
#define W218X_CLR_CMP_CNTL                                              0x2230
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC                              MAKE_64BIT_MASK(0, 3)    // Source compare function
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_SHIFT                        0
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_FALSE                        0x0
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_TRUE                         0x1
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_DRAWONEQ                     0x4
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_DRAWONNEQ                    0x5
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_SRC_FLIPONEQ                     0x7
#define W218X_CLR_CMP_CNTL_UNK3                                         MAKE_64BIT_MASK(3, 5)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLR_CMP_CNTL_UNK3_SHIFT                                   3
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST                              MAKE_64BIT_MASK(8, 3)    // Destination compare function
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_SHIFT                        8
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_FALSE                        0x0
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_TRUE                         0x100
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_DRAWONEQ                     0x400
#define W218X_CLR_CMP_CNTL_CLR_CMP_FCN_DST_DRAWONNEQ                    0x500
#define W218X_CLR_CMP_CNTL_UNK11                                        MAKE_64BIT_MASK(11, 13)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLR_CMP_CNTL_UNK11_SHIFT                                  11
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC                                  MAKE_64BIT_MASK(24, 2)   // Compared pixels
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SHIFT                            24
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC_DST                              0x0
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SRC                              0x1000000
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC_SRCANDDST                        0x2000000
#define W218X_CLR_CMP_CNTL_CLR_CMP_SRC_HILITE                           0x3000000
#define W218X_CLR_CMP_CNTL_UNK26                                        MAKE_64BIT_MASK(26, 6)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_CLR_CMP_CNTL_UNK26_SHIFT                                  26

/* Source key colour */
#define W218X_CLR_CMP_CLR_SRC                                           0x2234
#define W218X_CLR_CMP_CLR_SRC_CLR_CMP_CLR_SRC                           MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_CLR_CMP_CLR_SRC_CLR_CMP_CLR_SRC_SHIFT                     0

/* Destination key colour */
#define W218X_CLR_CMP_CLR_DST                                           0x2238
#define W218X_CLR_CMP_CLR_DST_CLR_CMP_CLR_DST                           MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_CLR_CMP_CLR_DST_CLR_CMP_CLR_DST_SHIFT                     0

/* Compared colour bits */
#define W218X_CLR_CMP_MSK                                               0x223C
#define W218X_CLR_CMP_MSK_CLR_CMP_MSK                                   MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_CLR_CMP_MSK_CLR_CMP_MSK_SHIFT                             0

/* Source foreground colour */
#define W218X_DP_SRC_FRGD_CLR                                           0x2240
#define W218X_DP_SRC_FRGD_CLR_DP_SRC_FRGD_CLR                           MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_DP_SRC_FRGD_CLR_DP_SRC_FRGD_CLR_SHIFT                     0

/* Source background colour */
#define W218X_DP_SRC_BKGD_CLR                                           0x2244
#define W218X_DP_SRC_BKGD_CLR_DP_SRC_BKGD_CLR                           MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_DP_SRC_BKGD_CLR_DP_SRC_BKGD_CLR_SHIFT                     0

/* 2D engine debug switches */
#define W218X_DEBUG0                                                    0x2280
#define W218X_DEBUG0_UNK0                                               MAKE_64BIT_MASK(0, 16)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEBUG0_UNK0_SHIFT                                         0
#define W218X_DEBUG0_UNK16                                              BIT(16)                  // No effect on fills, copies, lines and E2 operations
#define W218X_DEBUG0_UNK16_SHIFT                                        16
#define W218X_DEBUG0_LINE_LAST_POINT                                    BIT(17)                  // A line also draws its end point (ati-2d-registers)
#define W218X_DEBUG0_LINE_LAST_POINT_SHIFT                              17
#define W218X_DEBUG0_SRC_BIT_REVERSE                                    BIT(18)                  // Reverse the bits of every byte of a colour source (ati-2d-registers)
#define W218X_DEBUG0_SRC_BIT_REVERSE_SHIFT                              18
#define W218X_DEBUG0_UNK19                                              MAKE_64BIT_MASK(19, 5)   // No effect on fills, copies, lines and E2 operations
#define W218X_DEBUG0_UNK19_SHIFT                                        19
#define W218X_DEBUG0_UNK24                                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEBUG0_UNK24_SHIFT                                        24

/* 2D engine debug switches */
#define W218X_DEBUG1                                                    0x2284
#define W218X_DEBUG1_UNK0                                               MAKE_64BIT_MASK(0, 16)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEBUG1_UNK0_SHIFT                                         0
#define W218X_DEBUG1_UNK16                                              MAKE_64BIT_MASK(16, 2)   // No effect on fills, copies, lines and E2 operations
#define W218X_DEBUG1_UNK16_SHIFT                                        16
#define W218X_DEBUG1_FORCE_DELTA                                        BIT(18)                  // SRC1_ADD_SRC2 writes the result of DELTA (ati-e2-control); copies and brush fills come out wrong
#define W218X_DEBUG1_FORCE_DELTA_SHIFT                                  18
#define W218X_DEBUG1_UNK19                                              MAKE_64BIT_MASK(19, 5)   // No effect on fills, copies, lines and E2 operations
#define W218X_DEBUG1_UNK19_SHIFT                                        19
#define W218X_DEBUG1_UNK24                                              MAKE_64BIT_MASK(24, 8)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DEBUG1_UNK24_SHIFT                                        24

/* 2D engine debug switches; bits 23:16 are writable, no effect on fills, copies, lines and E2 operations */
#define W218X_DEBUG2                                                    0x2288

/* Data types */
#define W218X_DP_DATATYPE                                               0x22C4
#define W218X_DP_DATATYPE_DP_DST_DATATYPE                               MAKE_64BIT_MASK(0, 4)    // Destination pixel format; with 0 the E2 operations 2, 3 and 8-16 hang (ati-hang)
#define W218X_DP_DATATYPE_DP_DST_DATATYPE_SHIFT                         0
#define W218X_DP_DATATYPE_DP_DST_DATATYPE_BPP16_565                     0x4
#define W218X_DP_DATATYPE_UNK4                                          MAKE_64BIT_MASK(4, 4)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_DATATYPE_UNK4_SHIFT                                    4
#define W218X_DP_DATATYPE_DP_BRUSH_DATATYPE                             MAKE_64BIT_MASK(8, 4)    // Brush type
#define W218X_DP_DATATYPE_DP_BRUSH_DATATYPE_SHIFT                       8
#define W218X_DP_DATATYPE_DP_BRUSH_DATATYPE_NONE                        0xF00
#define W218X_DP_DATATYPE_DP_SRC2_TYPE                                  BIT(12)                  // Second source
#define W218X_DP_DATATYPE_DP_SRC2_TYPE_SHIFT                            12
#define W218X_DP_DATATYPE_DP_SRC2_TYPE_BRUSH                            0x0
#define W218X_DP_DATATYPE_DP_SRC2_TYPE_SRC                              0x1000
#define W218X_DP_DATATYPE_DP_SRC2_DATATYPE                              MAKE_64BIT_MASK(13, 3)   // Second source pixel format
#define W218X_DP_DATATYPE_DP_SRC2_DATATYPE_SHIFT                        13
#define W218X_DP_DATATYPE_DP_SRC2_DATATYPE_COLOR_SAME_AS_DST            0x6000
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE                               MAKE_64BIT_MASK(16, 3)   // Source pixel format
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_SHIFT                         16
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_1BPP_OPA                      0x0
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_1BPP_TRA                      0x10000
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_COLOR_SAME_AS_DST             0x30000
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_SOLID_COLOR_BLT               0x40000
#define W218X_DP_DATATYPE_DP_SRC_DATATYPE_4BPP                          0x50000
#define W218X_DP_DATATYPE_UNK19                                         MAKE_64BIT_MASK(19, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_DATATYPE_UNK19_SHIFT                                   19
#define W218X_DP_DATATYPE_BRUSH_SIZE                                    MAKE_64BIT_MASK(24, 2)   // Width and height of a colour brush and of an 8x8 mono brush type (ati-2d-brush)
#define W218X_DP_DATATYPE_BRUSH_SIZE_SHIFT                              24
#define W218X_DP_DATATYPE_BRUSH_SIZE_8X8                                0x0
#define W218X_DP_DATATYPE_BRUSH_SIZE_16X16                              0x1000000
#define W218X_DP_DATATYPE_BRUSH_SIZE_32X32                              0x2000000
#define W218X_DP_DATATYPE_BRUSH_SIZE_64X64                              0x3000000
#define W218X_DP_DATATYPE_UNK26                                         MAKE_64BIT_MASK(26, 4)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_DATATYPE_UNK26_SHIFT                                   26
#define W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER                             BIT(30)                  // Mono pixels of a byte from the least significant bit, 0 from the most significant one (ati-2d-brush)
#define W218X_DP_DATATYPE_DP_BYTE_PIX_ORDER_SHIFT                       30
#define W218X_DP_DATATYPE_UNK31                                         BIT(31)                  // No effect on fills, copies, lines and E2 operations
#define W218X_DP_DATATYPE_UNK31_SHIFT                                   31

/* Raster operation setup */
#define W218X_DP_MIX                                                    0x22C8
#define W218X_DP_MIX_DP_ROP4_BKGD                                       MAKE_64BIT_MASK(0, 8)    // Raster operation where the ROP4 mask is 0
#define W218X_DP_MIX_DP_ROP4_BKGD_SHIFT                                 0
#define W218X_DP_MIX_DP_SRC_SOURCE                                      MAKE_64BIT_MASK(8, 3)    // Source location
#define W218X_DP_MIX_DP_SRC_SOURCE_SHIFT                                8
#define W218X_DP_MIX_DP_SRC_SOURCE_MEM_LINEAR                           0x100
#define W218X_DP_MIX_DP_SRC_SOURCE_MEM_RECTANGULAR                      0x200
#define W218X_DP_MIX_DP_SRC_SOURCE_HOSTDATA_BIT                         0x300
#define W218X_DP_MIX_DP_SRC_SOURCE_HOSTDATA_BYTE                        0x400
#define W218X_DP_MIX_DP_SRC2_SOURCE                                     MAKE_64BIT_MASK(11, 3)   // Second source location and the brush pattern; 0 reads zeros (ati-2d-geometry)
#define W218X_DP_MIX_DP_SRC2_SOURCE_SHIFT                               11
#define W218X_DP_MIX_DP_SRC2_SOURCE_MEM_LINEAR                          0x800
#define W218X_DP_MIX_DP_SRC2_SOURCE_MEM_RECTANGULAR                     0x1000
#define W218X_DP_MIX_DP_SRC2_SOURCE_HOSTDATA_BIT                        0x1800
#define W218X_DP_MIX_DP_SRC2_SOURCE_HOSTDATA_BYTE                       0x2000
#define W218X_DP_MIX_UNK14                                              MAKE_64BIT_MASK(14, 2)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_MIX_UNK14_SHIFT                                        14
#define W218X_DP_MIX_DP_ROP3                                            MAKE_64BIT_MASK(16, 8)   // Raster operation
#define W218X_DP_MIX_DP_ROP3_SHIFT                                      16
#define W218X_DP_MIX_DP_OP                                              BIT(24)                  // Route the operation through E2 arithmetic
#define W218X_DP_MIX_DP_OP_SHIFT                                        24
#define W218X_DP_MIX_DP_ROP_TYPE                                        BIT(25)                  // Use ROP4
#define W218X_DP_MIX_DP_ROP_TYPE_SHIFT                                  25
#define W218X_DP_MIX_DP_ROP4_MASK_SOURCE                                MAKE_64BIT_MASK(26, 3)   // ROP4 mask location
#define W218X_DP_MIX_DP_ROP4_MASK_SOURCE_SHIFT                          26
#define W218X_DP_MIX_DP_ROP4_MASK_SOURCE_HOSTDATA_BIT                   0xC000000
#define W218X_DP_MIX_UNK29                                              BIT(29)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_DP_MIX_UNK29_SHIFT                                        29
#define W218X_DP_MIX_DIS_ROP_SRC_USES_DST_W_H                           BIT(30)                  // A copy reads SRC_WIDTH * SRC_HEIGHT pixels as a repeated stream; DP_GUI_MASTER_CNTL does not clear it (ati-2d-registers)
#define W218X_DP_MIX_DIS_ROP_SRC_USES_DST_W_H_SHIFT                     30
#define W218X_DP_MIX_DIS_SRC_USES_DST_DIRMAJ                            BIT(31)                  // Walk the source in its own direction and major; without it the source follows the destination (ati-2d-geometry)
#define W218X_DP_MIX_DIS_SRC_USES_DST_DIRMAJ_SHIFT                      31

/* Written colour bits */
#define W218X_DP_WRITE_MSK                                              0x22CC
#define W218X_DP_WRITE_MSK_DP_WRITE_MSK                                 MAKE_64BIT_MASK(0, 32)   // Marvin map; writable on the W2182
#define W218X_DP_WRITE_MSK_DP_WRITE_MSK_SHIFT                           0

/* Host data; without an operation 11 words wait in the engine, the twelfth blocks the host until CFG_STATUS.SOFT_RESET (ati-hang) */
#define W218X_HOST_DATA(n)                                              (0x23C0 + ((n) * 0x4))
#define W218X_HOST_DATA_HOST_DATA                                       MAKE_64BIT_MASK(0, 32)
#define W218X_HOST_DATA_HOST_DATA_SHIFT                                 0

/* Host data like HOST_DATA; an operation ends with its last pixel, not with this write */
#define W218X_HOST_DATA_LAST                                            0x23E0
#define W218X_HOST_DATA_LAST_HOST_DATA_LAST                             MAKE_64BIT_MASK(0, 32)   // Marvin map; reads 0 after writes on the W2182
#define W218X_HOST_DATA_LAST_HOST_DATA_LAST_SHIFT                       0

/* Function unknown. Reads 0; writes change nothing visible */
#define W218X_MMREG_23E4                                                0x23E4

/* Written once at host interface init by ati_configure_display_interfaces */
#define W218X_MMREG_23E8                                                0x23E8
#define W218X_MMREG_23E8_UNK0                                           BIT(0)                   // Writable, reset 1
#define W218X_MMREG_23E8_UNK0_SHIFT                                     0
#define W218X_MMREG_23E8_UNK1                                           BIT(1)                   // Cleared at host interface init
#define W218X_MMREG_23E8_UNK1_SHIFT                                     1
#define W218X_MMREG_23E8_UNK2                                           MAKE_64BIT_MASK(2, 2)    // Bit 1 keeps the 2D engine from writing its result (ati-control-bits)
#define W218X_MMREG_23E8_UNK2_SHIFT                                     2
#define W218X_MMREG_23E8_UNK4                                           MAKE_64BIT_MASK(4, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_23E8_UNK4_SHIFT                                     4
#define W218X_MMREG_23E8_UNK6                                           MAKE_64BIT_MASK(6, 2)    // Writable, reset 0x0
#define W218X_MMREG_23E8_UNK6_SHIFT                                     6
#define W218X_MMREG_23E8_UNK8                                           MAKE_64BIT_MASK(8, 2)    // Cleared at host interface init
#define W218X_MMREG_23E8_UNK8_SHIFT                                     8
#define W218X_MMREG_23E8_UNK10                                          BIT(10)                  // Set at host interface init
#define W218X_MMREG_23E8_UNK10_SHIFT                                    10
#define W218X_MMREG_23E8_UNK11                                          BIT(11)                  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_23E8_UNK11_SHIFT                                    11
#define W218X_MMREG_23E8_UNK12                                          MAKE_64BIT_MASK(12, 2)   // Writable, reset 0x0
#define W218X_MMREG_23E8_UNK12_SHIFT                                    12
#define W218X_MMREG_23E8_UNK14                                          MAKE_64BIT_MASK(14, 18)  // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_MMREG_23E8_UNK14_SHIFT                                    14

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x11F00000 */
#define W218X_MMREG_23F0                                                0x23F0

/* Wait conditions of the command FIFO; the register writes behind it wait in the FIFO */
#define W218X_WAIT_UNTIL                                                0x2400
#define W218X_WAIT_UNTIL_UNK0                                           MAKE_64BIT_MASK(0, 2)    // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WAIT_UNTIL_UNK0_SHIFT                                     0
#define W218X_WAIT_UNTIL_WAIT_OV1_DB_BUF_UPDATE                         BIT(2)                   // Stall until a frame applies an OV1_DB_BUF_CNTL update (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_OV1_DB_BUF_UPDATE_SHIFT                   2
#define W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE                             BIT(3)                   // Stall while a GRAPHIC_DB_BUF_CNTL update is pending; released by the frame that applies it (ati-display); an OV1_DB_BUF_CNTL update does not release it (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_DB_BUF_UPDATE_SHIFT                       3
#define W218X_WAIT_UNTIL_WAIT_VSYNC                                     BIT(4)                   // Stall until a frame applies a GRAPHIC_DB_BUF_CNTL or OV1_DB_BUF_CNTL update; a plain frame does not release it (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_VSYNC_SHIFT                               4
#define W218X_WAIT_UNTIL_UNK5                                           BIT(5)                   // Stall until RTDMA channel 1 ends an image, as WAIT_RTDMA_VP_WRITE_IDLE (ati-cp-ring)
#define W218X_WAIT_UNTIL_UNK5_SHIFT                                     5
#define W218X_WAIT_UNTIL_WAIT_RTDMA_IDLE                                BIT(6)                   // Stall while the image path works (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_RTDMA_IDLE_SHIFT                          6
#define W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE                      BIT(7)                   // Stall until RTDMA channel 0 ends a camera frame (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_RTDMA_VIP_WRITE_IDLE_SHIFT                7
#define W218X_WAIT_UNTIL_WAIT_RTDMA_VP_WRITE_IDLE                       BIT(8)                   // Stall until RTDMA channel 1 ends an image; an image that ended before does not count (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_RTDMA_VP_WRITE_IDLE_SHIFT                 8
#define W218X_WAIT_UNTIL_WAIT_DMA_IDLE                                  BIT(9)                   // No effect: the CP does not wait for the memory DMA
#define W218X_WAIT_UNTIL_WAIT_DMA_IDLE_SHIFT                            9
#define W218X_WAIT_UNTIL_WAIT_CMDFIFO                                   BIT(10)                  // Marvin map; reads 0 after writes on the W2182
#define W218X_WAIT_UNTIL_WAIT_CMDFIFO_SHIFT                             10
#define W218X_WAIT_UNTIL_UNK11                                          MAKE_64BIT_MASK(11, 3)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WAIT_UNTIL_UNK11_SHIFT                                    11
#define W218X_WAIT_UNTIL_WAIT_2D_IDLE                                   BIT(14)                  // Stall until the 2D engine is idle
#define W218X_WAIT_UNTIL_WAIT_2D_IDLE_SHIFT                             14
#define W218X_WAIT_UNTIL_WAIT_3D_IDLECLEAN                              BIT(15)                  // Marvin map; no wait (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_3D_IDLECLEAN_SHIFT                        15
#define W218X_WAIT_UNTIL_WAIT_2D_IDLECLEAN                              BIT(16)                  // Stall until the 2D engine is idle
#define W218X_WAIT_UNTIL_WAIT_2D_IDLECLEAN_SHIFT                        16
#define W218X_WAIT_UNTIL_UNK17                                          BIT(17)                  // Reads 1 after writing ones or zeros
#define W218X_WAIT_UNTIL_UNK17_SHIFT                                    17
#define W218X_WAIT_UNTIL_WAIT_BM_CLEAN                                  BIT(18)                  // Marvin map; no wait (ati-cp-ring)
#define W218X_WAIT_UNTIL_WAIT_BM_CLEAN_SHIFT                            18
#define W218X_WAIT_UNTIL_UNK19                                          BIT(19)                  // Reads 1 after writing ones or zeros
#define W218X_WAIT_UNTIL_UNK19_SHIFT                                    19
#define W218X_WAIT_UNTIL_CMDFIFO_ENTRIES                                MAKE_64BIT_MASK(20, 7)   // Marvin map; partly writable on the W2182
#define W218X_WAIT_UNTIL_CMDFIFO_ENTRIES_SHIFT                          20
#define W218X_WAIT_UNTIL_UNK27                                          MAKE_64BIT_MASK(27, 5)   // Reads 0 after writing ones or zeros (read only, write only or locked)
#define W218X_WAIT_UNTIL_UNK27_SHIFT                                    27

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x0000003F */
#define W218X_MMREG_2404                                                0x2404

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x00000003 */
#define W218X_MMREG_2408                                                0x2408

/* Not referenced by host firmware */
#define W218X_MMREG_240C                                                0x240C
#define W218X_MMREG_240C_UNK0                                           MAKE_64BIT_MASK(0, 32)   // Read only, reads 0x110
#define W218X_MMREG_240C_UNK0_SHIFT                                     0

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x00000FFF */
#define W218X_MMREG_2410                                                0x2410

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x00000003 */
#define W218X_MMREG_24B0                                                0x24B0

/* Function unknown. Reads 0x00000000 after power-up, writable bits 0x00000003 */
#define W218X_MMREG_24B4                                                0x24B4

extern const DebugRegs w218x_debug_regs;
