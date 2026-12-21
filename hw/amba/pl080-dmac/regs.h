#pragma once

#include "qemu/debug-regs.h"
#include "hw/amba/primecell-regs.h"

// DMAC [AMBA PL080]
// PrimeCell DMA Controller (PL080)
#define DMAC_IO_SIZE                            0x00100000
/* Status of the DMA interrupts after masking */
#define DMAC_INT_STATUS                         0x00
#define DMAC_INT_STATUS_CH0                     (1 << 0)
#define DMAC_INT_STATUS_CH0_SHIFT               0
#define DMAC_INT_STATUS_CH1                     (1 << 1)
#define DMAC_INT_STATUS_CH1_SHIFT               1
#define DMAC_INT_STATUS_CH2                     (1 << 2)
#define DMAC_INT_STATUS_CH2_SHIFT               2
#define DMAC_INT_STATUS_CH3                     (1 << 3)
#define DMAC_INT_STATUS_CH3_SHIFT               3
#define DMAC_INT_STATUS_CH4                     (1 << 4)
#define DMAC_INT_STATUS_CH4_SHIFT               4
#define DMAC_INT_STATUS_CH5                     (1 << 5)
#define DMAC_INT_STATUS_CH5_SHIFT               5
#define DMAC_INT_STATUS_CH6                     (1 << 6)
#define DMAC_INT_STATUS_CH6_SHIFT               6
#define DMAC_INT_STATUS_CH7                     (1 << 7)
#define DMAC_INT_STATUS_CH7_SHIFT               7

/* Interrupt terminal count request status */
#define DMAC_TC_STATUS                          0x04
#define DMAC_TC_STATUS_CH0                      (1 << 0)
#define DMAC_TC_STATUS_CH0_SHIFT                0
#define DMAC_TC_STATUS_CH1                      (1 << 1)
#define DMAC_TC_STATUS_CH1_SHIFT                1
#define DMAC_TC_STATUS_CH2                      (1 << 2)
#define DMAC_TC_STATUS_CH2_SHIFT                2
#define DMAC_TC_STATUS_CH3                      (1 << 3)
#define DMAC_TC_STATUS_CH3_SHIFT                3
#define DMAC_TC_STATUS_CH4                      (1 << 4)
#define DMAC_TC_STATUS_CH4_SHIFT                4
#define DMAC_TC_STATUS_CH5                      (1 << 5)
#define DMAC_TC_STATUS_CH5_SHIFT                5
#define DMAC_TC_STATUS_CH6                      (1 << 6)
#define DMAC_TC_STATUS_CH6_SHIFT                6
#define DMAC_TC_STATUS_CH7                      (1 << 7)
#define DMAC_TC_STATUS_CH7_SHIFT                7

/* Terminal count request clear. */
#define DMAC_TC_CLEAR                           0x08
#define DMAC_TC_CLEAR_CH0                       (1 << 0)
#define DMAC_TC_CLEAR_CH0_SHIFT                 0
#define DMAC_TC_CLEAR_CH1                       (1 << 1)
#define DMAC_TC_CLEAR_CH1_SHIFT                 1
#define DMAC_TC_CLEAR_CH2                       (1 << 2)
#define DMAC_TC_CLEAR_CH2_SHIFT                 2
#define DMAC_TC_CLEAR_CH3                       (1 << 3)
#define DMAC_TC_CLEAR_CH3_SHIFT                 3
#define DMAC_TC_CLEAR_CH4                       (1 << 4)
#define DMAC_TC_CLEAR_CH4_SHIFT                 4
#define DMAC_TC_CLEAR_CH5                       (1 << 5)
#define DMAC_TC_CLEAR_CH5_SHIFT                 5
#define DMAC_TC_CLEAR_CH6                       (1 << 6)
#define DMAC_TC_CLEAR_CH6_SHIFT                 6
#define DMAC_TC_CLEAR_CH7                       (1 << 7)
#define DMAC_TC_CLEAR_CH7_SHIFT                 7

/* Interrupt error status */
#define DMAC_ERR_STATUS                         0x0C
#define DMAC_ERR_STATUS_CH0                     (1 << 0)
#define DMAC_ERR_STATUS_CH0_SHIFT               0
#define DMAC_ERR_STATUS_CH1                     (1 << 1)
#define DMAC_ERR_STATUS_CH1_SHIFT               1
#define DMAC_ERR_STATUS_CH2                     (1 << 2)
#define DMAC_ERR_STATUS_CH2_SHIFT               2
#define DMAC_ERR_STATUS_CH3                     (1 << 3)
#define DMAC_ERR_STATUS_CH3_SHIFT               3
#define DMAC_ERR_STATUS_CH4                     (1 << 4)
#define DMAC_ERR_STATUS_CH4_SHIFT               4
#define DMAC_ERR_STATUS_CH5                     (1 << 5)
#define DMAC_ERR_STATUS_CH5_SHIFT               5
#define DMAC_ERR_STATUS_CH6                     (1 << 6)
#define DMAC_ERR_STATUS_CH6_SHIFT               6
#define DMAC_ERR_STATUS_CH7                     (1 << 7)
#define DMAC_ERR_STATUS_CH7_SHIFT               7

/* Interrupt error clear. */
#define DMAC_ERR_CLEAR                          0x10
#define DMAC_ERR_CLEAR_CH0                      (1 << 0)
#define DMAC_ERR_CLEAR_CH0_SHIFT                0
#define DMAC_ERR_CLEAR_CH1                      (1 << 1)
#define DMAC_ERR_CLEAR_CH1_SHIFT                1
#define DMAC_ERR_CLEAR_CH2                      (1 << 2)
#define DMAC_ERR_CLEAR_CH2_SHIFT                2
#define DMAC_ERR_CLEAR_CH3                      (1 << 3)
#define DMAC_ERR_CLEAR_CH3_SHIFT                3
#define DMAC_ERR_CLEAR_CH4                      (1 << 4)
#define DMAC_ERR_CLEAR_CH4_SHIFT                4
#define DMAC_ERR_CLEAR_CH5                      (1 << 5)
#define DMAC_ERR_CLEAR_CH5_SHIFT                5
#define DMAC_ERR_CLEAR_CH6                      (1 << 6)
#define DMAC_ERR_CLEAR_CH6_SHIFT                6
#define DMAC_ERR_CLEAR_CH7                      (1 << 7)
#define DMAC_ERR_CLEAR_CH7_SHIFT                7

/* Status of the terminal count interrupt prior to masking */
#define DMAC_RAW_TC_STATUS                      0x14
#define DMAC_RAW_TC_STATUS_CH0                  (1 << 0)
#define DMAC_RAW_TC_STATUS_CH0_SHIFT            0
#define DMAC_RAW_TC_STATUS_CH1                  (1 << 1)
#define DMAC_RAW_TC_STATUS_CH1_SHIFT            1
#define DMAC_RAW_TC_STATUS_CH2                  (1 << 2)
#define DMAC_RAW_TC_STATUS_CH2_SHIFT            2
#define DMAC_RAW_TC_STATUS_CH3                  (1 << 3)
#define DMAC_RAW_TC_STATUS_CH3_SHIFT            3
#define DMAC_RAW_TC_STATUS_CH4                  (1 << 4)
#define DMAC_RAW_TC_STATUS_CH4_SHIFT            4
#define DMAC_RAW_TC_STATUS_CH5                  (1 << 5)
#define DMAC_RAW_TC_STATUS_CH5_SHIFT            5
#define DMAC_RAW_TC_STATUS_CH6                  (1 << 6)
#define DMAC_RAW_TC_STATUS_CH6_SHIFT            6
#define DMAC_RAW_TC_STATUS_CH7                  (1 << 7)
#define DMAC_RAW_TC_STATUS_CH7_SHIFT            7

/* Status of the error interrupt prior to masking */
#define DMAC_RAW_ERR_STATUS                     0x18
#define DMAC_RAW_ERR_STATUS_CH0                 (1 << 0)
#define DMAC_RAW_ERR_STATUS_CH0_SHIFT           0
#define DMAC_RAW_ERR_STATUS_CH1                 (1 << 1)
#define DMAC_RAW_ERR_STATUS_CH1_SHIFT           1
#define DMAC_RAW_ERR_STATUS_CH2                 (1 << 2)
#define DMAC_RAW_ERR_STATUS_CH2_SHIFT           2
#define DMAC_RAW_ERR_STATUS_CH3                 (1 << 3)
#define DMAC_RAW_ERR_STATUS_CH3_SHIFT           3
#define DMAC_RAW_ERR_STATUS_CH4                 (1 << 4)
#define DMAC_RAW_ERR_STATUS_CH4_SHIFT           4
#define DMAC_RAW_ERR_STATUS_CH5                 (1 << 5)
#define DMAC_RAW_ERR_STATUS_CH5_SHIFT           5
#define DMAC_RAW_ERR_STATUS_CH6                 (1 << 6)
#define DMAC_RAW_ERR_STATUS_CH6_SHIFT           6
#define DMAC_RAW_ERR_STATUS_CH7                 (1 << 7)
#define DMAC_RAW_ERR_STATUS_CH7_SHIFT           7

/* Channel enable status */
#define DMAC_EN_CHAN                            0x1C
#define DMAC_EN_CHAN_CH0                        (1 << 0)
#define DMAC_EN_CHAN_CH0_SHIFT                  0
#define DMAC_EN_CHAN_CH1                        (1 << 1)
#define DMAC_EN_CHAN_CH1_SHIFT                  1
#define DMAC_EN_CHAN_CH2                        (1 << 2)
#define DMAC_EN_CHAN_CH2_SHIFT                  2
#define DMAC_EN_CHAN_CH3                        (1 << 3)
#define DMAC_EN_CHAN_CH3_SHIFT                  3
#define DMAC_EN_CHAN_CH4                        (1 << 4)
#define DMAC_EN_CHAN_CH4_SHIFT                  4
#define DMAC_EN_CHAN_CH5                        (1 << 5)
#define DMAC_EN_CHAN_CH5_SHIFT                  5
#define DMAC_EN_CHAN_CH6                        (1 << 6)
#define DMAC_EN_CHAN_CH6_SHIFT                  6
#define DMAC_EN_CHAN_CH7                        (1 << 7)
#define DMAC_EN_CHAN_CH7_SHIFT                  7

/* Software burst request. */
#define DMAC_SOFT_BREQ                          0x20
#define DMAC_SOFT_BREQ_CH0_0                    (1 << 0)
#define DMAC_SOFT_BREQ_CH0_0_SHIFT              0
#define DMAC_SOFT_BREQ_CH0_1                    (1 << 1)
#define DMAC_SOFT_BREQ_CH0_1_SHIFT              1
#define DMAC_SOFT_BREQ_CH1_0                    (1 << 2)
#define DMAC_SOFT_BREQ_CH1_0_SHIFT              2
#define DMAC_SOFT_BREQ_CH1_1                    (1 << 3)
#define DMAC_SOFT_BREQ_CH1_1_SHIFT              3
#define DMAC_SOFT_BREQ_CH2_0                    (1 << 4)
#define DMAC_SOFT_BREQ_CH2_0_SHIFT              4
#define DMAC_SOFT_BREQ_CH2_1                    (1 << 5)
#define DMAC_SOFT_BREQ_CH2_1_SHIFT              5
#define DMAC_SOFT_BREQ_CH3_0                    (1 << 6)
#define DMAC_SOFT_BREQ_CH3_0_SHIFT              6
#define DMAC_SOFT_BREQ_CH3_1                    (1 << 7)
#define DMAC_SOFT_BREQ_CH3_1_SHIFT              7
#define DMAC_SOFT_BREQ_CH4_0                    (1 << 8)
#define DMAC_SOFT_BREQ_CH4_0_SHIFT              8
#define DMAC_SOFT_BREQ_CH4_1                    (1 << 9)
#define DMAC_SOFT_BREQ_CH4_1_SHIFT              9
#define DMAC_SOFT_BREQ_CH5_0                    (1 << 10)
#define DMAC_SOFT_BREQ_CH5_0_SHIFT              10
#define DMAC_SOFT_BREQ_CH5_1                    (1 << 11)
#define DMAC_SOFT_BREQ_CH5_1_SHIFT              11
#define DMAC_SOFT_BREQ_CH6_0                    (1 << 12)
#define DMAC_SOFT_BREQ_CH6_0_SHIFT              12
#define DMAC_SOFT_BREQ_CH6_1                    (1 << 13)
#define DMAC_SOFT_BREQ_CH6_1_SHIFT              13
#define DMAC_SOFT_BREQ_CH7_0                    (1 << 14)
#define DMAC_SOFT_BREQ_CH7_0_SHIFT              14
#define DMAC_SOFT_BREQ_CH7_1                    (1 << 15)
#define DMAC_SOFT_BREQ_CH7_1_SHIFT              15

/* Software single request. */
#define DMAC_SOFT_SREQ                          0x24
#define DMAC_SOFT_SREQ_CH0_0                    (1 << 0)
#define DMAC_SOFT_SREQ_CH0_0_SHIFT              0
#define DMAC_SOFT_SREQ_CH0_1                    (1 << 1)
#define DMAC_SOFT_SREQ_CH0_1_SHIFT              1
#define DMAC_SOFT_SREQ_CH1_0                    (1 << 2)
#define DMAC_SOFT_SREQ_CH1_0_SHIFT              2
#define DMAC_SOFT_SREQ_CH1_1                    (1 << 3)
#define DMAC_SOFT_SREQ_CH1_1_SHIFT              3
#define DMAC_SOFT_SREQ_CH2_0                    (1 << 4)
#define DMAC_SOFT_SREQ_CH2_0_SHIFT              4
#define DMAC_SOFT_SREQ_CH2_1                    (1 << 5)
#define DMAC_SOFT_SREQ_CH2_1_SHIFT              5
#define DMAC_SOFT_SREQ_CH3_0                    (1 << 6)
#define DMAC_SOFT_SREQ_CH3_0_SHIFT              6
#define DMAC_SOFT_SREQ_CH3_1                    (1 << 7)
#define DMAC_SOFT_SREQ_CH3_1_SHIFT              7
#define DMAC_SOFT_SREQ_CH4_0                    (1 << 8)
#define DMAC_SOFT_SREQ_CH4_0_SHIFT              8
#define DMAC_SOFT_SREQ_CH4_1                    (1 << 9)
#define DMAC_SOFT_SREQ_CH4_1_SHIFT              9
#define DMAC_SOFT_SREQ_CH5_0                    (1 << 10)
#define DMAC_SOFT_SREQ_CH5_0_SHIFT              10
#define DMAC_SOFT_SREQ_CH5_1                    (1 << 11)
#define DMAC_SOFT_SREQ_CH5_1_SHIFT              11
#define DMAC_SOFT_SREQ_CH6_0                    (1 << 12)
#define DMAC_SOFT_SREQ_CH6_0_SHIFT              12
#define DMAC_SOFT_SREQ_CH6_1                    (1 << 13)
#define DMAC_SOFT_SREQ_CH6_1_SHIFT              13
#define DMAC_SOFT_SREQ_CH7_0                    (1 << 14)
#define DMAC_SOFT_SREQ_CH7_0_SHIFT              14
#define DMAC_SOFT_SREQ_CH7_1                    (1 << 15)
#define DMAC_SOFT_SREQ_CH7_1_SHIFT              15

/* Software last burst request. */
#define DMAC_SOFT_LBREQ                         0x28
#define DMAC_SOFT_LBREQ_CH0_0                   (1 << 0)
#define DMAC_SOFT_LBREQ_CH0_0_SHIFT             0
#define DMAC_SOFT_LBREQ_CH0_1                   (1 << 1)
#define DMAC_SOFT_LBREQ_CH0_1_SHIFT             1
#define DMAC_SOFT_LBREQ_CH1_0                   (1 << 2)
#define DMAC_SOFT_LBREQ_CH1_0_SHIFT             2
#define DMAC_SOFT_LBREQ_CH1_1                   (1 << 3)
#define DMAC_SOFT_LBREQ_CH1_1_SHIFT             3
#define DMAC_SOFT_LBREQ_CH2_0                   (1 << 4)
#define DMAC_SOFT_LBREQ_CH2_0_SHIFT             4
#define DMAC_SOFT_LBREQ_CH2_1                   (1 << 5)
#define DMAC_SOFT_LBREQ_CH2_1_SHIFT             5
#define DMAC_SOFT_LBREQ_CH3_0                   (1 << 6)
#define DMAC_SOFT_LBREQ_CH3_0_SHIFT             6
#define DMAC_SOFT_LBREQ_CH3_1                   (1 << 7)
#define DMAC_SOFT_LBREQ_CH3_1_SHIFT             7
#define DMAC_SOFT_LBREQ_CH4_0                   (1 << 8)
#define DMAC_SOFT_LBREQ_CH4_0_SHIFT             8
#define DMAC_SOFT_LBREQ_CH4_1                   (1 << 9)
#define DMAC_SOFT_LBREQ_CH4_1_SHIFT             9
#define DMAC_SOFT_LBREQ_CH5_0                   (1 << 10)
#define DMAC_SOFT_LBREQ_CH5_0_SHIFT             10
#define DMAC_SOFT_LBREQ_CH5_1                   (1 << 11)
#define DMAC_SOFT_LBREQ_CH5_1_SHIFT             11
#define DMAC_SOFT_LBREQ_CH6_0                   (1 << 12)
#define DMAC_SOFT_LBREQ_CH6_0_SHIFT             12
#define DMAC_SOFT_LBREQ_CH6_1                   (1 << 13)
#define DMAC_SOFT_LBREQ_CH6_1_SHIFT             13
#define DMAC_SOFT_LBREQ_CH7_0                   (1 << 14)
#define DMAC_SOFT_LBREQ_CH7_0_SHIFT             14
#define DMAC_SOFT_LBREQ_CH7_1                   (1 << 15)
#define DMAC_SOFT_LBREQ_CH7_1_SHIFT             15

/* Software last single request. */
#define DMAC_SOFT_LSREQ                         0x2C
#define DMAC_SOFT_LSREQ_CH0_0                   (1 << 0)
#define DMAC_SOFT_LSREQ_CH0_0_SHIFT             0
#define DMAC_SOFT_LSREQ_CH0_1                   (1 << 1)
#define DMAC_SOFT_LSREQ_CH0_1_SHIFT             1
#define DMAC_SOFT_LSREQ_CH1_0                   (1 << 2)
#define DMAC_SOFT_LSREQ_CH1_0_SHIFT             2
#define DMAC_SOFT_LSREQ_CH1_1                   (1 << 3)
#define DMAC_SOFT_LSREQ_CH1_1_SHIFT             3
#define DMAC_SOFT_LSREQ_CH2_0                   (1 << 4)
#define DMAC_SOFT_LSREQ_CH2_0_SHIFT             4
#define DMAC_SOFT_LSREQ_CH2_1                   (1 << 5)
#define DMAC_SOFT_LSREQ_CH2_1_SHIFT             5
#define DMAC_SOFT_LSREQ_CH3_0                   (1 << 6)
#define DMAC_SOFT_LSREQ_CH3_0_SHIFT             6
#define DMAC_SOFT_LSREQ_CH3_1                   (1 << 7)
#define DMAC_SOFT_LSREQ_CH3_1_SHIFT             7
#define DMAC_SOFT_LSREQ_CH4_0                   (1 << 8)
#define DMAC_SOFT_LSREQ_CH4_0_SHIFT             8
#define DMAC_SOFT_LSREQ_CH4_1                   (1 << 9)
#define DMAC_SOFT_LSREQ_CH4_1_SHIFT             9
#define DMAC_SOFT_LSREQ_CH5_0                   (1 << 10)
#define DMAC_SOFT_LSREQ_CH5_0_SHIFT             10
#define DMAC_SOFT_LSREQ_CH5_1                   (1 << 11)
#define DMAC_SOFT_LSREQ_CH5_1_SHIFT             11
#define DMAC_SOFT_LSREQ_CH6_0                   (1 << 12)
#define DMAC_SOFT_LSREQ_CH6_0_SHIFT             12
#define DMAC_SOFT_LSREQ_CH6_1                   (1 << 13)
#define DMAC_SOFT_LSREQ_CH6_1_SHIFT             13
#define DMAC_SOFT_LSREQ_CH7_0                   (1 << 14)
#define DMAC_SOFT_LSREQ_CH7_0_SHIFT             14
#define DMAC_SOFT_LSREQ_CH7_1                   (1 << 15)
#define DMAC_SOFT_LSREQ_CH7_1_SHIFT             15

/* Configuration Register */
#define DMAC_CONFIG                             0x30
#define DMAC_CONFIG_ENABLE                      (1 << 0)             // DMAC Enable
#define DMAC_CONFIG_ENABLE_SHIFT                0
#define DMAC_CONFIG_M1                          (1 << 1)             // AHB Master 1 endianness configuration
#define DMAC_CONFIG_M1_SHIFT                    1
#define DMAC_CONFIG_M1_LE                       0x0
#define DMAC_CONFIG_M1_BE                       0x2
#define DMAC_CONFIG_M2                          (1 << 2)             // AHB Master 2 endianness configuration
#define DMAC_CONFIG_M2_SHIFT                    2
#define DMAC_CONFIG_M2_LE                       0x0
#define DMAC_CONFIG_M2_BE                       0x4

/* Synchronization Register */
#define DMAC_SYNC                               0x34
#define DMAC_SYNC_CH0_0                         (1 << 0)
#define DMAC_SYNC_CH0_0_SHIFT                   0
#define DMAC_SYNC_CH0_1                         (1 << 1)
#define DMAC_SYNC_CH0_1_SHIFT                   1
#define DMAC_SYNC_CH1_0                         (1 << 2)
#define DMAC_SYNC_CH1_0_SHIFT                   2
#define DMAC_SYNC_CH1_1                         (1 << 3)
#define DMAC_SYNC_CH1_1_SHIFT                   3
#define DMAC_SYNC_CH2_0                         (1 << 4)
#define DMAC_SYNC_CH2_0_SHIFT                   4
#define DMAC_SYNC_CH2_1                         (1 << 5)
#define DMAC_SYNC_CH2_1_SHIFT                   5
#define DMAC_SYNC_CH3_0                         (1 << 6)
#define DMAC_SYNC_CH3_0_SHIFT                   6
#define DMAC_SYNC_CH3_1                         (1 << 7)
#define DMAC_SYNC_CH3_1_SHIFT                   7
#define DMAC_SYNC_CH4_0                         (1 << 8)
#define DMAC_SYNC_CH4_0_SHIFT                   8
#define DMAC_SYNC_CH4_1                         (1 << 9)
#define DMAC_SYNC_CH4_1_SHIFT                   9
#define DMAC_SYNC_CH5_0                         (1 << 10)
#define DMAC_SYNC_CH5_0_SHIFT                   10
#define DMAC_SYNC_CH5_1                         (1 << 11)
#define DMAC_SYNC_CH5_1_SHIFT                   11
#define DMAC_SYNC_CH6_0                         (1 << 12)
#define DMAC_SYNC_CH6_0_SHIFT                   12
#define DMAC_SYNC_CH6_1                         (1 << 13)
#define DMAC_SYNC_CH6_1_SHIFT                   13
#define DMAC_SYNC_CH7_0                         (1 << 14)
#define DMAC_SYNC_CH7_0_SHIFT                   14
#define DMAC_SYNC_CH7_1                         (1 << 15)
#define DMAC_SYNC_CH7_1_SHIFT                   15

#define DMAC_CH_SRC_ADDR0                       0x100
#define DMAC_CH_SRC_ADDR1                       0x120
#define DMAC_CH_SRC_ADDR2                       0x140
#define DMAC_CH_SRC_ADDR3                       0x160
#define DMAC_CH_SRC_ADDR4                       0x180
#define DMAC_CH_SRC_ADDR5                       0x1A0
#define DMAC_CH_SRC_ADDR6                       0x1C0
#define DMAC_CH_SRC_ADDR7                       0x1E0

#define DMAC_CH_DST_ADDR0                       0x104
#define DMAC_CH_DST_ADDR1                       0x124
#define DMAC_CH_DST_ADDR2                       0x144
#define DMAC_CH_DST_ADDR3                       0x164
#define DMAC_CH_DST_ADDR4                       0x184
#define DMAC_CH_DST_ADDR5                       0x1A4
#define DMAC_CH_DST_ADDR6                       0x1C4
#define DMAC_CH_DST_ADDR7                       0x1E4

#define DMAC_CH_LLI0                            0x108
#define DMAC_CH_LLI1                            0x128
#define DMAC_CH_LLI2                            0x148
#define DMAC_CH_LLI3                            0x168
#define DMAC_CH_LLI4                            0x188
#define DMAC_CH_LLI5                            0x1A8
#define DMAC_CH_LLI6                            0x1C8
#define DMAC_CH_LLI7                            0x1E8
#define DMAC_CH_LLI_LM                          (1 << 0)             // AHB master select for loading the next LLI
#define DMAC_CH_LLI_LM_SHIFT                    0
#define DMAC_CH_LLI_LM_AHB1                     0x0
#define DMAC_CH_LLI_LM_AHB2                     0x1
#define DMAC_CH_LLI_ITEM                        (0x3FFFFFFFU << 2)   // Linked list item
#define DMAC_CH_LLI_ITEM_SHIFT                  2

#define DMAC_CH_CONTROL0                        0x10C
#define DMAC_CH_CONTROL1                        0x12C
#define DMAC_CH_CONTROL2                        0x14C
#define DMAC_CH_CONTROL3                        0x16C
#define DMAC_CH_CONTROL4                        0x18C
#define DMAC_CH_CONTROL5                        0x1AC
#define DMAC_CH_CONTROL6                        0x1CC
#define DMAC_CH_CONTROL7                        0x1EC
#define DMAC_CH_CONTROL_TRANSFER_SIZE           (0xFFF << 0)         // Transfer size.
#define DMAC_CH_CONTROL_TRANSFER_SIZE_SHIFT     0
#define DMAC_CH_CONTROL_SB_SIZE                 (0x7 << 12)          // Source burst size
#define DMAC_CH_CONTROL_SB_SIZE_SHIFT           12
#define DMAC_CH_CONTROL_SB_SIZE_SZ_1            0x0
#define DMAC_CH_CONTROL_SB_SIZE_SZ_4            0x1000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_8            0x2000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_16           0x3000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_32           0x4000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_64           0x5000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_128          0x6000
#define DMAC_CH_CONTROL_SB_SIZE_SZ_256          0x7000
#define DMAC_CH_CONTROL_DB_SIZE                 (0x7 << 15)          // Destination burst size
#define DMAC_CH_CONTROL_DB_SIZE_SHIFT           15
#define DMAC_CH_CONTROL_DB_SIZE_SZ_1            0x0
#define DMAC_CH_CONTROL_DB_SIZE_SZ_4            0x8000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_8            0x10000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_16           0x18000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_32           0x20000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_64           0x28000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_128          0x30000
#define DMAC_CH_CONTROL_DB_SIZE_SZ_256          0x38000
#define DMAC_CH_CONTROL_S_WIDTH                 (0x7 << 18)          // Source transfer width
#define DMAC_CH_CONTROL_S_WIDTH_SHIFT           18
#define DMAC_CH_CONTROL_S_WIDTH_BYTE            0x0
#define DMAC_CH_CONTROL_S_WIDTH_WORD            0x40000
#define DMAC_CH_CONTROL_S_WIDTH_DWORD           0x80000
#define DMAC_CH_CONTROL_D_WIDTH                 (0x7 << 21)          // Destination transfer width
#define DMAC_CH_CONTROL_D_WIDTH_SHIFT           21
#define DMAC_CH_CONTROL_D_WIDTH_BYTE            0x0
#define DMAC_CH_CONTROL_D_WIDTH_WORD            0x200000
#define DMAC_CH_CONTROL_D_WIDTH_DWORD           0x400000
#define DMAC_CH_CONTROL_S                       (1 << 24)            // Source AHB master select
#define DMAC_CH_CONTROL_S_SHIFT                 24
#define DMAC_CH_CONTROL_S_AHB1                  0x0
#define DMAC_CH_CONTROL_S_AHB2                  0x1000000
#define DMAC_CH_CONTROL_D                       (1 << 25)            // Destination AHB master select
#define DMAC_CH_CONTROL_D_SHIFT                 25
#define DMAC_CH_CONTROL_D_AHB1                  0x0
#define DMAC_CH_CONTROL_D_AHB2                  0x2000000
#define DMAC_CH_CONTROL_SI                      (1 << 26)            // Source increment.
#define DMAC_CH_CONTROL_SI_SHIFT                26
#define DMAC_CH_CONTROL_DI                      (1 << 27)            // Destination increment.
#define DMAC_CH_CONTROL_DI_SHIFT                27
#define DMAC_CH_CONTROL_PROTECTION              (0x7 << 28)          // Protection.
#define DMAC_CH_CONTROL_PROTECTION_SHIFT        28
#define DMAC_CH_CONTROL_I                       (1U << 31)           // Terminal count interrupt enable bit.
#define DMAC_CH_CONTROL_I_SHIFT                 31

#define DMAC_CH_CONFIG0                         0x110
#define DMAC_CH_CONFIG1                         0x130
#define DMAC_CH_CONFIG2                         0x150
#define DMAC_CH_CONFIG3                         0x170
#define DMAC_CH_CONFIG4                         0x190
#define DMAC_CH_CONFIG5                         0x1B0
#define DMAC_CH_CONFIG6                         0x1D0
#define DMAC_CH_CONFIG7                         0x1F0
#define DMAC_CH_CONFIG_ENABLE                   (1 << 0)             // Channel enable.
#define DMAC_CH_CONFIG_ENABLE_SHIFT             0
#define DMAC_CH_CONFIG_SRC_PERIPH               (0xF << 1)           // Source peripheral.
#define DMAC_CH_CONFIG_SRC_PERIPH_SHIFT         1
#define DMAC_CH_CONFIG_DST_PERIPH               (0xF << 6)           // Destination peripheral.
#define DMAC_CH_CONFIG_DST_PERIPH_SHIFT         6
#define DMAC_CH_CONFIG_FLOW_CTRL                (0x7 << 11)          // Flow control and transfer type
#define DMAC_CH_CONFIG_FLOW_CTRL_SHIFT          11
#define DMAC_CH_CONFIG_FLOW_CTRL_MEM2MEM        0x0
#define DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER        0x800
#define DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM        0x1000
#define DMAC_CH_CONFIG_FLOW_CTRL_PER2PER        0x1800
#define DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_DST    0x2000
#define DMAC_CH_CONFIG_FLOW_CTRL_MEM2PER_PER    0x2800
#define DMAC_CH_CONFIG_FLOW_CTRL_PER2MEM_PER    0x3000
#define DMAC_CH_CONFIG_FLOW_CTRL_PER2PER_SRC    0x3800
#define DMAC_CH_CONFIG_INT_MASK_ERR             (1 << 14)            // Interrupt error mask.
#define DMAC_CH_CONFIG_INT_MASK_ERR_SHIFT       14
#define DMAC_CH_CONFIG_INT_MASK_TC              (1 << 15)            // Terminal count interrupt mask.
#define DMAC_CH_CONFIG_INT_MASK_TC_SHIFT        15
#define DMAC_CH_CONFIG_LOCK                     (1 << 16)            // Lock.
#define DMAC_CH_CONFIG_LOCK_SHIFT               16
#define DMAC_CH_CONFIG_ACTIVE                   (1 << 17)            // Active.
#define DMAC_CH_CONFIG_ACTIVE_SHIFT             17
#define DMAC_CH_CONFIG_HALT                     (1 << 18)            // Halt.
#define DMAC_CH_CONFIG_HALT_SHIFT               18

/* Peripheral identification register 0 */
#define DMAC_PERIPH_ID0                         0xFE0

/* Peripheral identification register 1 */
#define DMAC_PERIPH_ID1                         0xFE4

/* Peripheral identification register 2 */
#define DMAC_PERIPH_ID2                         0xFE8

/* Peripheral identification register 3 */
#define DMAC_PERIPH_ID3                         0xFEC

/* PrimeCell identification register 0 */
#define DMAC_PCELL_ID0                          0xFF0

/* PrimeCell identification register 1 */
#define DMAC_PCELL_ID1                          0xFF4

/* PrimeCell identification register 2 */
#define DMAC_PCELL_ID2                          0xFF8

/* PrimeCell identification register 3 */
#define DMAC_PCELL_ID3                          0xFFC

extern const DebugRegs pl080_dmac_debug_regs;
