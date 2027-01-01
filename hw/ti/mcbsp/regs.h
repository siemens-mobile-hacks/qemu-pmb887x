#pragma once

#include "qemu/debug-regs.h"

// MCBSP
// Multichannel buffered serial port McBSP1-3 (SPRU708 Tables 5, 16, 32; bit fields from SPRU592E chapter 12)
#define MCBSP_IO_SIZE                       0x00000040
/* Data receive register 2 */
#define MCBSP_DRR2                          0x00

/* Data receive register 1 */
#define MCBSP_DRR1                          0x02

/* Data transmit register 2 */
#define MCBSP_DXR2                          0x04

/* Data transmit register 1 */
#define MCBSP_DXR1                          0x06

/* Serial port control register 2 */
#define MCBSP_SPCR2                         0x08
#define MCBSP_SPCR2_XRST                    (1 << 0)         // Transmitter reset, active low
#define MCBSP_SPCR2_XRST_SHIFT              0
#define MCBSP_SPCR2_XRDY                    (1 << 1)         // Transmitter ready
#define MCBSP_SPCR2_XRDY_SHIFT              1
#define MCBSP_SPCR2_XEMPTY                  (1 << 2)         // Transmitter empty, active low
#define MCBSP_SPCR2_XEMPTY_SHIFT            2
#define MCBSP_SPCR2_XSYNCERR                (1 << 3)         // Transmit frame-sync error
#define MCBSP_SPCR2_XSYNCERR_SHIFT          3
#define MCBSP_SPCR2_XINTM                   (0x3 << 4)       // Transmit interrupt mode
#define MCBSP_SPCR2_XINTM_SHIFT             4
#define MCBSP_SPCR2_XINTM_XRDY              0x0
#define MCBSP_SPCR2_XINTM_END_OF_BLOCK      0x10
#define MCBSP_SPCR2_XINTM_NEW_FRAME         0x20
#define MCBSP_SPCR2_XINTM_XSYNCERR          0x30
#define MCBSP_SPCR2_GRST                    (1 << 6)         // Sample rate generator reset, active low
#define MCBSP_SPCR2_GRST_SHIFT              6
#define MCBSP_SPCR2_FRST                    (1 << 7)         // Frame-sync logic reset, active low
#define MCBSP_SPCR2_FRST_SHIFT              7
#define MCBSP_SPCR2_SOFT                    (1 << 8)         // Soft stop: transmit clock stops after the current word
#define MCBSP_SPCR2_SOFT_SHIFT              8
#define MCBSP_SPCR2_FREE                    (1 << 9)         // Free run: clocks continue on an emulation suspend
#define MCBSP_SPCR2_FREE_SHIFT              9

/* Serial port control register 1 */
#define MCBSP_SPCR1                         0x0A
#define MCBSP_SPCR1_RRST                    (1 << 0)         // Receiver reset, active low
#define MCBSP_SPCR1_RRST_SHIFT              0
#define MCBSP_SPCR1_RRDY                    (1 << 1)         // Receiver ready
#define MCBSP_SPCR1_RRDY_SHIFT              1
#define MCBSP_SPCR1_RFULL                   (1 << 2)         // Receiver full: RSR and RBR full, DRR not read
#define MCBSP_SPCR1_RFULL_SHIFT             2
#define MCBSP_SPCR1_RSYNCERR                (1 << 3)         // Receive frame-sync error
#define MCBSP_SPCR1_RSYNCERR_SHIFT          3
#define MCBSP_SPCR1_RINTM                   (0x3 << 4)       // Receive interrupt mode
#define MCBSP_SPCR1_RINTM_SHIFT             4
#define MCBSP_SPCR1_RINTM_RRDY              0x0
#define MCBSP_SPCR1_RINTM_END_OF_BLOCK      0x10
#define MCBSP_SPCR1_RINTM_NEW_FRAME         0x20
#define MCBSP_SPCR1_RINTM_RSYNCERR          0x30
#define MCBSP_SPCR1_DXENA                   (1 << 7)         // DX delay enabler
#define MCBSP_SPCR1_DXENA_SHIFT             7
#define MCBSP_SPCR1_CLKSTP                  (0x3 << 11)      // Clock stop mode (SPI)
#define MCBSP_SPCR1_CLKSTP_SHIFT            11
#define MCBSP_SPCR1_CLKSTP_DISABLED         0x0
#define MCBSP_SPCR1_CLKSTP_NO_DELAY         0x1000
#define MCBSP_SPCR1_CLKSTP_HALF_CYCLE_DELAY 0x1800
#define MCBSP_SPCR1_RJUST                   (0x3 << 13)      // Receive sign-extension and justification mode
#define MCBSP_SPCR1_RJUST_SHIFT             13
#define MCBSP_SPCR1_RJUST_RIGHT_ZERO        0x0
#define MCBSP_SPCR1_RJUST_RIGHT_SIGN        0x2000
#define MCBSP_SPCR1_RJUST_LEFT_ZERO         0x4000
#define MCBSP_SPCR1_DLB                     (1 << 15)        // Digital loopback mode
#define MCBSP_SPCR1_DLB_SHIFT               15

/* Receive control register 2 */
#define MCBSP_RCR2                          0x0C
#define MCBSP_RCR2_RDATDLY                  (0x3 << 0)       // Receive data delay
#define MCBSP_RCR2_RDATDLY_SHIFT            0
#define MCBSP_RCR2_RDATDLY_DELAY_0          0x0
#define MCBSP_RCR2_RDATDLY_DELAY_1          0x1
#define MCBSP_RCR2_RDATDLY_DELAY_2          0x2
#define MCBSP_RCR2_RFIG                     (1 << 2)         // Receive frame-sync ignore
#define MCBSP_RCR2_RFIG_SHIFT               2
#define MCBSP_RCR2_RCOMPAND                 (0x3 << 3)       // Receive companding mode
#define MCBSP_RCR2_RCOMPAND_SHIFT           3
#define MCBSP_RCR2_RCOMPAND_NONE_MSB_FIRST  0x0
#define MCBSP_RCR2_RCOMPAND_NONE_LSB_FIRST  0x8
#define MCBSP_RCR2_RCOMPAND_ULAW            0x10
#define MCBSP_RCR2_RCOMPAND_ALAW            0x18
#define MCBSP_RCR2_RWDLEN2                  (0x7 << 5)       // Receive word length 2
#define MCBSP_RCR2_RWDLEN2_SHIFT            5
#define MCBSP_RCR2_RWDLEN2_BITS_8           0x0
#define MCBSP_RCR2_RWDLEN2_BITS_12          0x20
#define MCBSP_RCR2_RWDLEN2_BITS_16          0x40
#define MCBSP_RCR2_RWDLEN2_BITS_20          0x60
#define MCBSP_RCR2_RWDLEN2_BITS_24          0x80
#define MCBSP_RCR2_RWDLEN2_BITS_32          0xA0
#define MCBSP_RCR2_RFRLEN2                  (0x7F << 8)      // Receive frame length 2: words in phase 2 minus 1
#define MCBSP_RCR2_RFRLEN2_SHIFT            8
#define MCBSP_RCR2_RPHASE                   (1 << 15)        // Receive phase number
#define MCBSP_RCR2_RPHASE_SHIFT             15
#define MCBSP_RCR2_RPHASE_SINGLE            0x0
#define MCBSP_RCR2_RPHASE_DUAL              0x8000

/* Receive control register 1 */
#define MCBSP_RCR1                          0x0E
#define MCBSP_RCR1_RWDLEN1                  (0x7 << 5)       // Receive word length 1
#define MCBSP_RCR1_RWDLEN1_SHIFT            5
#define MCBSP_RCR1_RWDLEN1_BITS_8           0x0
#define MCBSP_RCR1_RWDLEN1_BITS_12          0x20
#define MCBSP_RCR1_RWDLEN1_BITS_16          0x40
#define MCBSP_RCR1_RWDLEN1_BITS_20          0x60
#define MCBSP_RCR1_RWDLEN1_BITS_24          0x80
#define MCBSP_RCR1_RWDLEN1_BITS_32          0xA0
#define MCBSP_RCR1_RFRLEN1                  (0x7F << 8)      // Receive frame length 1: words in phase 1 minus 1
#define MCBSP_RCR1_RFRLEN1_SHIFT            8

/* Transmit control register 2 */
#define MCBSP_XCR2                          0x10
#define MCBSP_XCR2_XDATDLY                  (0x3 << 0)       // Transmit data delay
#define MCBSP_XCR2_XDATDLY_SHIFT            0
#define MCBSP_XCR2_XDATDLY_DELAY_0          0x0
#define MCBSP_XCR2_XDATDLY_DELAY_1          0x1
#define MCBSP_XCR2_XDATDLY_DELAY_2          0x2
#define MCBSP_XCR2_XFIG                     (1 << 2)         // Transmit frame-sync ignore
#define MCBSP_XCR2_XFIG_SHIFT               2
#define MCBSP_XCR2_XCOMPAND                 (0x3 << 3)       // Transmit companding mode
#define MCBSP_XCR2_XCOMPAND_SHIFT           3
#define MCBSP_XCR2_XCOMPAND_NONE_MSB_FIRST  0x0
#define MCBSP_XCR2_XCOMPAND_NONE_LSB_FIRST  0x8
#define MCBSP_XCR2_XCOMPAND_ULAW            0x10
#define MCBSP_XCR2_XCOMPAND_ALAW            0x18
#define MCBSP_XCR2_XWDLEN2                  (0x7 << 5)       // Transmit word length 2
#define MCBSP_XCR2_XWDLEN2_SHIFT            5
#define MCBSP_XCR2_XWDLEN2_BITS_8           0x0
#define MCBSP_XCR2_XWDLEN2_BITS_12          0x20
#define MCBSP_XCR2_XWDLEN2_BITS_16          0x40
#define MCBSP_XCR2_XWDLEN2_BITS_20          0x60
#define MCBSP_XCR2_XWDLEN2_BITS_24          0x80
#define MCBSP_XCR2_XWDLEN2_BITS_32          0xA0
#define MCBSP_XCR2_XFRLEN2                  (0x7F << 8)      // Transmit frame length 2: words in phase 2 minus 1
#define MCBSP_XCR2_XFRLEN2_SHIFT            8
#define MCBSP_XCR2_XPHASE                   (1 << 15)        // Transmit phase number
#define MCBSP_XCR2_XPHASE_SHIFT             15
#define MCBSP_XCR2_XPHASE_SINGLE            0x0
#define MCBSP_XCR2_XPHASE_DUAL              0x8000

/* Transmit control register 1 */
#define MCBSP_XCR1                          0x12
#define MCBSP_XCR1_XWDLEN1                  (0x7 << 5)       // Transmit word length 1
#define MCBSP_XCR1_XWDLEN1_SHIFT            5
#define MCBSP_XCR1_XWDLEN1_BITS_8           0x0
#define MCBSP_XCR1_XWDLEN1_BITS_12          0x20
#define MCBSP_XCR1_XWDLEN1_BITS_16          0x40
#define MCBSP_XCR1_XWDLEN1_BITS_20          0x60
#define MCBSP_XCR1_XWDLEN1_BITS_24          0x80
#define MCBSP_XCR1_XWDLEN1_BITS_32          0xA0
#define MCBSP_XCR1_XFRLEN1                  (0x7F << 8)      // Transmit frame length 1: words in phase 1 minus 1
#define MCBSP_XCR1_XFRLEN1_SHIFT            8

/* Sample rate generator register 2 */
#define MCBSP_SRGR2                         0x14
#define MCBSP_SRGR2_FPER                    (0xFFF << 0)     // Frame-sync period for FSG minus 1, in CLKG periods
#define MCBSP_SRGR2_FPER_SHIFT              0
#define MCBSP_SRGR2_FSGM                    (1 << 12)        // Transmit frame-sync mode: 0 on DXR-to-XSR copy, 1 from FSG
#define MCBSP_SRGR2_FSGM_SHIFT              12
#define MCBSP_SRGR2_CLKSM                   (1 << 13)        // Sample rate generator input clock mode, with PCR0.SCLKME
#define MCBSP_SRGR2_CLKSM_SHIFT             13
#define MCBSP_SRGR2_CLKSM_CLKS              0x0
#define MCBSP_SRGR2_CLKSM_INTERNAL          0x2000
#define MCBSP_SRGR2_CLKSP                   (1 << 14)        // CLKS pin polarity
#define MCBSP_SRGR2_CLKSP_SHIFT             14
#define MCBSP_SRGR2_CLKSP_RISING            0x0
#define MCBSP_SRGR2_CLKSP_FALLING           0x4000
#define MCBSP_SRGR2_GSYNC                   (1 << 15)        // Sample rate generator clock synchronization
#define MCBSP_SRGR2_GSYNC_SHIFT             15

/* Sample rate generator register 1 */
#define MCBSP_SRGR1                         0x16
#define MCBSP_SRGR1_CLKGDV                  (0xFF << 0)      // Divide-down value for CLKG minus 1
#define MCBSP_SRGR1_CLKGDV_SHIFT            0
#define MCBSP_SRGR1_FWID                    (0xFF << 8)      // Frame-sync pulse width for FSG minus 1, in CLKG periods
#define MCBSP_SRGR1_FWID_SHIFT              8

/* Multichannel control register 2 */
#define MCBSP_MCR2                          0x18
#define MCBSP_MCR2_XMCM                     (0x3 << 0)       // Transmit multichannel selection mode
#define MCBSP_MCR2_XMCM_SHIFT               0
#define MCBSP_MCR2_XMCM_OFF                 0x0
#define MCBSP_MCR2_XMCM_ENABLE_SELECTED     0x1
#define MCBSP_MCR2_XMCM_UNMASK_SELECTED     0x2
#define MCBSP_MCR2_XMCM_SYMMETRIC           0x3
#define MCBSP_MCR2_XCBLK                    (0x7 << 2)       // Transmit current block indicator: block 0-7 (16 channels each)
#define MCBSP_MCR2_XCBLK_SHIFT              2
#define MCBSP_MCR2_XPABLK                   (0x3 << 5)       // Transmit partition A block
#define MCBSP_MCR2_XPABLK_SHIFT             5
#define MCBSP_MCR2_XPABLK_BLOCK_0           0x0
#define MCBSP_MCR2_XPABLK_BLOCK_2           0x20
#define MCBSP_MCR2_XPABLK_BLOCK_4           0x40
#define MCBSP_MCR2_XPABLK_BLOCK_6           0x60
#define MCBSP_MCR2_XPBBLK                   (0x3 << 7)       // Transmit partition B block
#define MCBSP_MCR2_XPBBLK_SHIFT             7
#define MCBSP_MCR2_XPBBLK_BLOCK_1           0x0
#define MCBSP_MCR2_XPBBLK_BLOCK_3           0x80
#define MCBSP_MCR2_XPBBLK_BLOCK_5           0x100
#define MCBSP_MCR2_XPBBLK_BLOCK_7           0x180
#define MCBSP_MCR2_XMCME                    (1 << 9)         // Transmit multichannel partition mode
#define MCBSP_MCR2_XMCME_SHIFT              9
#define MCBSP_MCR2_XMCME_PARTITIONS_2       0x0
#define MCBSP_MCR2_XMCME_PARTITIONS_8       0x200

/* Multichannel control register 1 */
#define MCBSP_MCR1                          0x1A
#define MCBSP_MCR1_RMCM                     (1 << 0)         // Receive multichannel selection mode
#define MCBSP_MCR1_RMCM_SHIFT               0
#define MCBSP_MCR1_RMCM_ALL                 0x0
#define MCBSP_MCR1_RMCM_SELECTED            0x1
#define MCBSP_MCR1_RCBLK                    (0x7 << 2)       // Receive current block indicator: block 0-7 (16 channels each)
#define MCBSP_MCR1_RCBLK_SHIFT              2
#define MCBSP_MCR1_RPABLK                   (0x3 << 5)       // Receive partition A block
#define MCBSP_MCR1_RPABLK_SHIFT             5
#define MCBSP_MCR1_RPABLK_BLOCK_0           0x0
#define MCBSP_MCR1_RPABLK_BLOCK_2           0x20
#define MCBSP_MCR1_RPABLK_BLOCK_4           0x40
#define MCBSP_MCR1_RPABLK_BLOCK_6           0x60
#define MCBSP_MCR1_RPBBLK                   (0x3 << 7)       // Receive partition B block
#define MCBSP_MCR1_RPBBLK_SHIFT             7
#define MCBSP_MCR1_RPBBLK_BLOCK_1           0x0
#define MCBSP_MCR1_RPBBLK_BLOCK_3           0x80
#define MCBSP_MCR1_RPBBLK_BLOCK_5           0x100
#define MCBSP_MCR1_RPBBLK_BLOCK_7           0x180
#define MCBSP_MCR1_RMCME                    (1 << 9)         // Receive multichannel partition mode
#define MCBSP_MCR1_RMCME_SHIFT              9
#define MCBSP_MCR1_RMCME_PARTITIONS_2       0x0
#define MCBSP_MCR1_RMCME_PARTITIONS_8       0x200

/* Receive channel enable register partition A */
#define MCBSP_RCERA                         0x1C

/* Receive channel enable register partition B */
#define MCBSP_RCERB                         0x1E

/* Transmit channel enable register partition A */
#define MCBSP_XCERA                         0x20

/* Transmit channel enable register partition B */
#define MCBSP_XCERB                         0x22

/* Pin control register 0 */
#define MCBSP_PCR0                          0x24
#define MCBSP_PCR0_CLKRP                    (1 << 0)         // Receive clock polarity: 0 samples receive data on the falling edge of CLKR
#define MCBSP_PCR0_CLKRP_SHIFT              0
#define MCBSP_PCR0_CLKXP                    (1 << 1)         // Transmit clock polarity: edge that drives transmit data
#define MCBSP_PCR0_CLKXP_SHIFT              1
#define MCBSP_PCR0_CLKXP_RISING             0x0
#define MCBSP_PCR0_CLKXP_FALLING            0x2
#define MCBSP_PCR0_FSRP                     (1 << 2)         // Receive frame-sync polarity
#define MCBSP_PCR0_FSRP_SHIFT               2
#define MCBSP_PCR0_FSRP_ACTIVE_HIGH         0x0
#define MCBSP_PCR0_FSRP_ACTIVE_LOW          0x4
#define MCBSP_PCR0_FSXP                     (1 << 3)         // Transmit frame-sync polarity
#define MCBSP_PCR0_FSXP_SHIFT               3
#define MCBSP_PCR0_FSXP_ACTIVE_HIGH         0x0
#define MCBSP_PCR0_FSXP_ACTIVE_LOW          0x8
#define MCBSP_PCR0_DRSTAT                   (1 << 4)         // DR pin status
#define MCBSP_PCR0_DRSTAT_SHIFT             4
#define MCBSP_PCR0_DXSTAT                   (1 << 5)         // DX pin status
#define MCBSP_PCR0_DXSTAT_SHIFT             5
#define MCBSP_PCR0_CLKSSTAT                 (1 << 6)         // CLKS pin status
#define MCBSP_PCR0_CLKSSTAT_SHIFT           6
#define MCBSP_PCR0_SCLKME                   (1 << 7)         // Sample rate generator input clock mode, with SRGR2.CLKSM
#define MCBSP_PCR0_SCLKME_SHIFT             7
#define MCBSP_PCR0_CLKRM                    (1 << 8)         // Receive clock mode
#define MCBSP_PCR0_CLKRM_SHIFT              8
#define MCBSP_PCR0_CLKXM                    (1 << 9)         // Transmit clock mode
#define MCBSP_PCR0_CLKXM_SHIFT              9
#define MCBSP_PCR0_CLKXM_EXTERNAL           0x0
#define MCBSP_PCR0_CLKXM_INTERNAL           0x200
#define MCBSP_PCR0_FSRM                     (1 << 10)        // Receive frame-sync mode
#define MCBSP_PCR0_FSRM_SHIFT               10
#define MCBSP_PCR0_FSRM_EXTERNAL            0x0
#define MCBSP_PCR0_FSRM_INTERNAL            0x400
#define MCBSP_PCR0_FSXM                     (1 << 11)        // Transmit frame-sync mode
#define MCBSP_PCR0_FSXM_SHIFT               11
#define MCBSP_PCR0_FSXM_EXTERNAL            0x0
#define MCBSP_PCR0_FSXM_INTERNAL            0x800
#define MCBSP_PCR0_RIOEN                    (1 << 12)        // Receive I/O enable: CLKR, FSR, DR as GPIO while RRST = 0
#define MCBSP_PCR0_RIOEN_SHIFT              12
#define MCBSP_PCR0_RIOEN_SERIAL_PORT        0x0
#define MCBSP_PCR0_RIOEN_GPIO               0x1000
#define MCBSP_PCR0_XIOEN                    (1 << 13)        // Transmit I/O enable: CLKX, FSX, DX as GPIO while XRST = 0
#define MCBSP_PCR0_XIOEN_SHIFT              13
#define MCBSP_PCR0_XIOEN_SERIAL_PORT        0x0
#define MCBSP_PCR0_XIOEN_GPIO               0x2000

/* Receive channel enable register partition C */
#define MCBSP_RCERC                         0x26

/* Receive channel enable register partition D */
#define MCBSP_RCERD                         0x28

/* Transmit channel enable register partition C */
#define MCBSP_XCERC                         0x2A

/* Transmit channel enable register partition D */
#define MCBSP_XCERD                         0x2C

/* Receive channel enable register partition E */
#define MCBSP_RCERE                         0x2E

/* Receive channel enable register partition F */
#define MCBSP_RCERF                         0x30

/* Transmit channel enable register partition E */
#define MCBSP_XCERE                         0x32

/* Transmit channel enable register partition F */
#define MCBSP_XCERF                         0x34

/* Receive channel enable register partition G */
#define MCBSP_RCERG                         0x36

/* Receive channel enable register partition H */
#define MCBSP_RCERH                         0x38

/* Transmit channel enable register partition G */
#define MCBSP_XCERG                         0x3A

/* Transmit channel enable register partition H */
#define MCBSP_XCERH                         0x3C

extern const DebugRegs ti_mcbsp_debug_regs;
