#pragma once

#include "qemu/debug-regs.h"
#include "hw/ifx/mod-regs.h"

// EBU [MOD_NUM=0014, MOD_REV=04, MOD_32BIT=C0]
// EBU [MOD_NUM=0014, MOD_REV=05, MOD_32BIT=C0]
// External Bus Unit (see EBU in XMC4500)
#define EBU_IO_SIZE                             0x00100000
/* Clock Control Register */
#define EBU_CLC                                 0x00

/* Module Identifier Register */
#define EBU_ID                                  0x08

/* EBU Configuration Register */
#define EBU_CON                                 0x10
#define EBU_CON_EXTRECON                        (1 << 1)             // External master can reconfigure EXTCON
#define EBU_CON_EXTRECON_SHIFT                  1
#define EBU_CON_EXTSVM                          (1 << 2)             // External accesses to the FPI bus in supervisor mode
#define EBU_CON_EXTSVM_SHIFT                    2
#define EBU_CON_EXTACC                          (1 << 3)             // External device access to the FPI bus
#define EBU_CON_EXTACC_SHIFT                    3
#define EBU_CON_EXTLOCK                         (1 << 4)             // Lock the external bus after gaining ownership
#define EBU_CON_EXTLOCK_SHIFT                   4
#define EBU_CON_ARBSYNC                         (1 << 5)             // Arbitration inputs are asynchronous
#define EBU_CON_ARBSYNC_SHIFT                   5
#define EBU_CON_ARBMODE                         (0x3 << 6)           // Arbitration mode
#define EBU_CON_ARBMODE_SHIFT                   6
#define EBU_CON_ARBMODE_DISABLED                0x0
#define EBU_CON_ARBMODE_EXTERNAL_MASTER         0x40
#define EBU_CON_ARBMODE_EXTERNAL_SLAVE          0x80
#define EBU_CON_ARBMODE_SOLE_MASTER             0xC0
#define EBU_CON_TOUTC                           (0xFF << 8)          // Bus time-out in units of 8 clock cycles, 0 disables it
#define EBU_CON_TOUTC_SHIFT                     8
#define EBU_CON_GLOBALCS                        (0xFF << 16)         // Chip selects that also assert CSglb
#define EBU_CON_GLOBALCS_SHIFT                  16
#define EBU_CON_BUSCLK                          (0x3 << 24)          // EBU clock divider from the LMB clock
#define EBU_CON_BUSCLK_SHIFT                    24
#define EBU_CON_BUSCLK_LMB                      0x0
#define EBU_CON_BUSCLK_LMB_DIV2                 0x1000000
#define EBU_CON_BUSCLK_LMB_DIV4                 0x2000000
#define EBU_CON_SDCMSEL                         (1 << 26)            // SDRAM Clock Mode Select
#define EBU_CON_SDCMSEL_SHIFT                   26
#define EBU_CON_CS0FAM                          (1 << 27)            // CS0 Fills Address Map
#define EBU_CON_CS0FAM_SHIFT                    27
#define EBU_CON_EMUFAM                          (1 << 28)            // CSEMU Fills Address Map
#define EBU_CON_EMUFAM_SHIFT                    28
#define EBU_CON_BFSSS                           (1 << 29)            // Burst FLASH Single Stage Synchronization
#define EBU_CON_BFSSS_SHIFT                     29

/* EBU Burst Flash Control Register */
#define EBU_BFCON                               0x20
#define EBU_BFCON_FETBLEN0                      (0xF << 0)           // Fetch Burst Length for Burst FLASH Type 0
#define EBU_BFCON_FETBLEN0_SHIFT                0
#define EBU_BFCON_FETBLEN0_1                    0x0
#define EBU_BFCON_FETBLEN0_2                    0x1
#define EBU_BFCON_FETBLEN0_4                    0x2
#define EBU_BFCON_FETBLEN0_8                    0x3
#define EBU_BFCON_FBBMSEL0                      (1 << 4)             // FLASH Burst Buffer Mode Select for Burst FLASH Type 0
#define EBU_BFCON_FBBMSEL0_SHIFT                4
#define EBU_BFCON_WAITFUNC0                     (1 << 5)             // Function of WAIT Input for Burst FLASH Type 0
#define EBU_BFCON_WAITFUNC0_SHIFT               5
#define EBU_BFCON_EXTCLOCK                      (0x3 << 6)           // Frequency of external clock
#define EBU_BFCON_EXTCLOCK_SHIFT                6
#define EBU_BFCON_EXTCLOCK_LMB                  0x0
#define EBU_BFCON_EXTCLOCK_LMB_DIV2             0x40
#define EBU_BFCON_EXTCLOCK_LMB_DIV3             0x80
#define EBU_BFCON_EXTCLOCK_LMB_DIV4             0xC0
#define EBU_BFCON_BFCMSEL                       (1 << 8)             // Burst FLASH Clock Mode Select
#define EBU_BFCON_BFCMSEL_SHIFT                 8
#define EBU_BFCON_EBSE0                         (1 << 9)             // Early Burst Signal Enable for Burst FLASH Type 0
#define EBU_BFCON_EBSE0_SHIFT                   9
#define EBU_BFCON_DBA0                          (1 << 10)            // Disable Burst Address Wrapping
#define EBU_BFCON_DBA0_SHIFT                    10
#define EBU_BFCON_FDBKEN                        (1 << 11)            // Burst FLASH Clock Feedback Enable
#define EBU_BFCON_FDBKEN_SHIFT                  11
#define EBU_BFCON_DTALTNCY                      (0xF << 12)          // Read latency with clock feedback, 2 * (EXTCLOCK + 1)
#define EBU_BFCON_DTALTNCY_SHIFT                12
#define EBU_BFCON_FETBLEN1                      (0xF << 16)          // Fetch Burst Length for Burst FLASH Type 1
#define EBU_BFCON_FETBLEN1_SHIFT                16
#define EBU_BFCON_FETBLEN1_1                    0x0
#define EBU_BFCON_FETBLEN1_2                    0x10000
#define EBU_BFCON_FETBLEN1_4                    0x20000
#define EBU_BFCON_FETBLEN1_8                    0x30000
#define EBU_BFCON_FBBMSEL1                      (1 << 20)            // FLASH Burst Buffer Mode Select for Burst FLASH Type 1
#define EBU_BFCON_FBBMSEL1_SHIFT                20
#define EBU_BFCON_WAITFUNC1                     (1 << 21)            // Function of WAIT Input for Burst FLASH Type 1
#define EBU_BFCON_WAITFUNC1_SHIFT               21
#define EBU_BFCON_EBSE1                         (1 << 25)            // Early Burst Signal Enable for Burst FLASH Type 1
#define EBU_BFCON_EBSE1_SHIFT                   25
#define EBU_BFCON_DBA1                          (1 << 26)            // Disable Burst Address Wrapping for Burst FLASH Type 1
#define EBU_BFCON_DBA1_SHIFT                    26

/* EBU SDRAM Refresh Register */
#define EBU_SDRMREF0                            0x40
#define EBU_SDRMREF1                            0x48
#define EBU_SDRMREF_REFRESHC                    (0x3F << 0)          // Refresh period in units of 64 clock cycles, 0 disables refresh
#define EBU_SDRMREF_REFRESHC_SHIFT              0
#define EBU_SDRMREF_REFRESHR                    (0x7 << 6)           // Additional refresh commands per refresh
#define EBU_SDRMREF_REFRESHR_SHIFT              6
#define EBU_SDRMREF_SELFREXST                   (1 << 9)             // Self refresh exit command was issued
#define EBU_SDRMREF_SELFREXST_SHIFT             9
#define EBU_SDRMREF_SELFREX                     (1 << 10)            // Issue the self refresh exit command
#define EBU_SDRMREF_SELFREX_SHIFT               10
#define EBU_SDRMREF_SELFRENST                   (1 << 11)            // Self refresh entry command was issued
#define EBU_SDRMREF_SELFRENST_SHIFT             11
#define EBU_SDRMREF_SELFREN                     (1 << 12)            // Issue the self refresh entry command
#define EBU_SDRMREF_SELFREN_SHIFT               12
#define EBU_SDRMREF_AUTOSELFR                   (1 << 13)            // Self refresh while the EBU gives up the external bus
#define EBU_SDRMREF_AUTOSELFR_SHIFT             13

/* EBU SDRAM Control Register */
#define EBU_SDRMCON0                            0x50
#define EBU_SDRMCON1                            0x58
#define EBU_SDRMCON_CRAS                        (0xF << 0)           // Clock cycles from row activate to precharge
#define EBU_SDRMCON_CRAS_SHIFT                  0
#define EBU_SDRMCON_CRFSH                       (0xF << 4)           // Refresh commands during power-up initialization
#define EBU_SDRMCON_CRFSH_SHIFT                 4
#define EBU_SDRMCON_CRSC                        (0x3 << 8)           // NOP cycles after a mode register set command
#define EBU_SDRMCON_CRSC_SHIFT                  8
#define EBU_SDRMCON_CRP                         (0x3 << 10)          // NOP cycles after a precharge command
#define EBU_SDRMCON_CRP_SHIFT                   10
#define EBU_SDRMCON_AWIDTH                      (0x3 << 12)          // Column address width, depends on the port width
#define EBU_SDRMCON_AWIDTH_SHIFT                12
#define EBU_SDRMCON_CRCD                        (0x3 << 14)          // NOP cycles between row and column address
#define EBU_SDRMCON_CRCD_SHIFT                  14
#define EBU_SDRMCON_CRC                         (0x7 << 16)          // NOP cycles between refresh commands during power-up initialization
#define EBU_SDRMCON_CRC_SHIFT                   16
#define EBU_SDRMCON_PAGEM                       (0x7 << 19)          // Mask for page tag
#define EBU_SDRMCON_PAGEM_SHIFT                 19
#define EBU_SDRMCON_PAGEM_ALWAYS_MISS           0x0
#define EBU_SDRMCON_PAGEM_BITS_26_9             0x80000
#define EBU_SDRMCON_PAGEM_BITS_26_10            0x100000
#define EBU_SDRMCON_PAGEM_BITS_26_11            0x180000
#define EBU_SDRMCON_PAGEM_BITS_26_12            0x200000
#define EBU_SDRMCON_PAGEM_BITS_26_13            0x280000
#define EBU_SDRMCON_BANKM                       (0x7 << 22)          // Mask for bank tag
#define EBU_SDRMCON_BANKM_SHIFT                 22
#define EBU_SDRMCON_BANKM_ALWAYS_MISS           0x0
#define EBU_SDRMCON_BANKM_BITS_26_20            0x400000
#define EBU_SDRMCON_BANKM_BITS_26_21            0x800000
#define EBU_SDRMCON_BANKM_BITS_26_22            0xC00000
#define EBU_SDRMCON_BANKM_BITS_26_23            0x1000000
#define EBU_SDRMCON_BANKM_BITS_26_24            0x1400000
#define EBU_SDRMCON_BANKM_BITS_26_25            0x1800000
#define EBU_SDRMCON_BANKM_BIT_26                0x1C00000
#define EBU_SDRMCON_CRCE                        (1 << 25)            // Row cycle time counter extension
#define EBU_SDRMCON_CRCE_SHIFT                  25

/* EBU SDRAM Mode Register */
#define EBU_SDRMOD0                             0x60
#define EBU_SDRMOD1                             0x68
#define EBU_SDRMOD_BURSTL                       (0x7 << 0)           // Locations accessed by a single command
#define EBU_SDRMOD_BURSTL_SHIFT                 0
#define EBU_SDRMOD_BURSTL_1                     0x0
#define EBU_SDRMOD_BURSTL_8                     0x3
#define EBU_SDRMOD_BTYP                         (1 << 3)             // Burst type
#define EBU_SDRMOD_BTYP_SHIFT                   3
#define EBU_SDRMOD_CASLAT                       (0x7 << 4)           // Clocks from a READ command to valid data
#define EBU_SDRMOD_CASLAT_SHIFT                 4
#define EBU_SDRMOD_CASLAT_1                     0x10
#define EBU_SDRMOD_CASLAT_2                     0x20
#define EBU_SDRMOD_CASLAT_3                     0x30
#define EBU_SDRMOD_OPMODE                       (0x7F << 7)          // Operation mode
#define EBU_SDRMOD_OPMODE_SHIFT                 7

/* EBU SDRAM Status Register */
#define EBU_SDRSTAT0                            0x70
#define EBU_SDRSTAT1                            0x78
#define EBU_SDRSTAT_REFERR                      (1 << 0)             // Refresh request collided with a pending refresh
#define EBU_SDRSTAT_REFERR_SHIFT                0
#define EBU_SDRSTAT_SDRM_BUSY                   (1 << 1)             // Power-up initialization sequence is running
#define EBU_SDRSTAT_SDRM_BUSY_SHIFT             1
#define EBU_SDRSTAT_UNK8                        (1 << 8)             // Undocumented status bit, reads as one
#define EBU_SDRSTAT_UNK8_SHIFT                  8

/* EBU Address Select Register */
#define EBU_ADDRSEL0                            0x80
#define EBU_ADDRSEL1                            0x88
#define EBU_ADDRSEL2                            0x90
#define EBU_ADDRSEL3                            0x98
#define EBU_ADDRSEL4                            0xA0
#define EBU_ADDRSEL5                            0xA8
#define EBU_ADDRSEL6                            0xB0
#define EBU_ADDRSEL_REGENAB                     (1 << 0)             // Memory region enable
#define EBU_ADDRSEL_REGENAB_SHIFT               0
#define EBU_ADDRSEL_ALTENAB                     (1 << 1)             // Compare the alternate segment
#define EBU_ADDRSEL_ALTENAB_SHIFT               1
#define EBU_ADDRSEL_MASK                        (0xF << 4)           // Number of base address bits from bit 26 included in the comparison
#define EBU_ADDRSEL_MASK_SHIFT                  4
#define EBU_ADDRSEL_ALTSEG                      (0xF << 8)           // Alternate segment compared with address bits 31-28
#define EBU_ADDRSEL_ALTSEG_SHIFT                8
#define EBU_ADDRSEL_BASE                        (0xFFFFFU << 12)     // Memory region base address
#define EBU_ADDRSEL_BASE_SHIFT                  12

/* EBU Bus Configuration Register */
#define EBU_BUSCON0                             0xC0
#define EBU_BUSCON1                             0xC8
#define EBU_BUSCON2                             0xD0
#define EBU_BUSCON3                             0xD8
#define EBU_BUSCON4                             0xE0
#define EBU_BUSCON5                             0xE8
#define EBU_BUSCON6                             0xF0
#define EBU_BUSCON_MULTMAP                      (0x7F << 0)          // Delay cycle fields that use the CMULT multiplier
#define EBU_BUSCON_MULTMAP_SHIFT                0
#define EBU_BUSCON_UNK7                         (1 << 7)             // Undocumented writable field
#define EBU_BUSCON_UNK7_SHIFT                   7
#define EBU_BUSCON_WPRE                         (1 << 8)             // A data access can abort a running prefetch
#define EBU_BUSCON_WPRE_SHIFT                   8
#define EBU_BUSCON_AALIGN                       (1 << 9)             // Align the address to the port width
#define EBU_BUSCON_AALIGN_SHIFT                 9
#define EBU_BUSCON_CTYPE                        (0x3 << 10)          // Address and data bus multiplexing for burst flash
#define EBU_BUSCON_CTYPE_SHIFT                  10
#define EBU_BUSCON_CTYPE_NON_MULTIPLEXED        0x0
#define EBU_BUSCON_CTYPE_MULTIPLEXED            0x400
#define EBU_BUSCON_CTYPE_TWIN_16BIT_MULTIPLEXED 0x800
#define EBU_BUSCON_CMULT                        (0x7 << 13)          // Multiplier for the delay cycles selected by MULTMAP
#define EBU_BUSCON_CMULT_SHIFT                  13
#define EBU_BUSCON_CMULT_1                      0x0
#define EBU_BUSCON_CMULT_4                      0x2000
#define EBU_BUSCON_CMULT_8                      0x4000
#define EBU_BUSCON_CMULT_16                     0x6000
#define EBU_BUSCON_CMULT_32                     0x8000
#define EBU_BUSCON_ENDIAN                       (1 << 16)            // Big endian access mode
#define EBU_BUSCON_ENDIAN_SHIFT                 16
#define EBU_BUSCON_DLOAD                        (1 << 17)            // Data accesses always come from the external bus, not the write buffer
#define EBU_BUSCON_DLOAD_SHIFT                  17
#define EBU_BUSCON_PRE                          (1 << 18)            // Code accesses use the prefetch buffer
#define EBU_BUSCON_PRE_SHIFT                    18
#define EBU_BUSCON_WAITINV                      (1 << 19)            // WAIT input is active high
#define EBU_BUSCON_WAITINV_SHIFT                19
#define EBU_BUSCON_BCGEN                        (0x3 << 20)          // Byte control signal timing
#define EBU_BUSCON_BCGEN_SHIFT                  20
#define EBU_BUSCON_BCGEN_CS                     0x0
#define EBU_BUSCON_BCGEN_CONTROL                0x100000
#define EBU_BUSCON_BCGEN_WRITE_ENABLE           0x200000
#define EBU_BUSCON_BCGEN_DQM                    0x300000
#define EBU_BUSCON_PORTW                        (0x3 << 22)          // Port width
#define EBU_BUSCON_PORTW_SHIFT                  22
#define EBU_BUSCON_PORTW_16BIT                  0x400000
#define EBU_BUSCON_PORTW_32BIT                  0x800000
#define EBU_BUSCON_WAIT                         (0x3 << 24)          // External wait state input
#define EBU_BUSCON_WAIT_SHIFT                   24
#define EBU_BUSCON_WAIT_OFF                     0x0
#define EBU_BUSCON_WAIT_ASYNC                   0x1000000
#define EBU_BUSCON_WAIT_SYNC                    0x2000000
#define EBU_BUSCON_XCMDDELAY                    (0x3 << 26)          // External command delay input
#define EBU_BUSCON_XCMDDELAY_SHIFT              26
#define EBU_BUSCON_XCMDDELAY_OFF                0x0
#define EBU_BUSCON_XCMDDELAY_ASYNC              0x4000000
#define EBU_BUSCON_XCMDDELAY_SYNC               0x8000000
#define EBU_BUSCON_AGEN                         (0x7 << 28)          // Address generation
#define EBU_BUSCON_AGEN_SHIFT                   28
#define EBU_BUSCON_AGEN_ASYNC_DEMULTIPLEXED     0x0
#define EBU_BUSCON_AGEN_ASYNC_MULTIPLEXED       0x10000000
#define EBU_BUSCON_AGEN_BURST_FLASH_0           0x20000000
#define EBU_BUSCON_AGEN_SDRAM_0                 0x30000000
#define EBU_BUSCON_AGEN_SDRAM_1                 0x40000000
#define EBU_BUSCON_AGEN_BURST_FLASH_1           0x50000000
#define EBU_BUSCON_WRITE                        (1U << 31)           // Memory region write protection
#define EBU_BUSCON_WRITE_SHIFT                  31

/* EBU Bus Access Parameter Register */
#define EBU_BUSAP0                              0x100
#define EBU_BUSAP1                              0x108
#define EBU_BUSAP2                              0x110
#define EBU_BUSAP3                              0x118
#define EBU_BUSAP4                              0x120
#define EBU_BUSAP5                              0x128
#define EBU_BUSAP6                              0x130
#define EBU_BUSAP_DTACS                         (0xF << 0)           // Recovery cycles between accesses to different regions
#define EBU_BUSAP_DTACS_SHIFT                   0
#define EBU_BUSAP_DTARDWR                       (0xF << 4)           // Recovery cycles between read and write accesses
#define EBU_BUSAP_DTARDWR_SHIFT                 4
#define EBU_BUSAP_WRRECOVC                      (0x7 << 8)           // Recovery cycles after write accesses
#define EBU_BUSAP_WRRECOVC_SHIFT                8
#define EBU_BUSAP_RDRECOVC                      (0x7 << 11)          // Recovery cycles after read accesses
#define EBU_BUSAP_RDRECOVC_SHIFT                11
#define EBU_BUSAP_DATAC                         (0x3 << 14)          // Data hold cycles for write accesses
#define EBU_BUSAP_DATAC_SHIFT                   14
#define EBU_BUSAP_BURSTC                        (0x7 << 16)          // Data cycles during burst accesses
#define EBU_BUSAP_BURSTC_SHIFT                  16
#define EBU_BUSAP_WAITWRC                       (0x7 << 19)          // Wait states for write accesses
#define EBU_BUSAP_WAITWRC_SHIFT                 19
#define EBU_BUSAP_WAITRDC                       (0x7 << 22)          // Wait states for read accesses
#define EBU_BUSAP_WAITRDC_SHIFT                 22
#define EBU_BUSAP_CMDDELAY                      (0x7 << 25)          // Command delay cycles
#define EBU_BUSAP_CMDDELAY_SHIFT                25
#define EBU_BUSAP_AHOLDC                        (0x3 << 28)          // Address hold cycles for multiplexed accesses
#define EBU_BUSAP_AHOLDC_SHIFT                  28
#define EBU_BUSAP_ADDRC                         (0x3U << 30)         // Address phase cycles
#define EBU_BUSAP_ADDRC_SHIFT                   30

/* EBU Emulator Address Select Register */
#define EBU_EMUAS                               0x160
#define EBU_EMUAS_REGENAB                       (1 << 0)             // Memory region enable
#define EBU_EMUAS_REGENAB_SHIFT                 0
#define EBU_EMUAS_ALTENAB                       (1 << 1)             // Compare the alternate segment
#define EBU_EMUAS_ALTENAB_SHIFT                 1
#define EBU_EMUAS_MASK                          (0xF << 4)           // Number of base address bits from bit 26 included in the comparison
#define EBU_EMUAS_MASK_SHIFT                    4
#define EBU_EMUAS_ALTSEG                        (0xF << 8)           // Alternate segment compared with address bits 31-28
#define EBU_EMUAS_ALTSEG_SHIFT                  8
#define EBU_EMUAS_BASE                          (0xFFFFFU << 12)     // Memory region base address
#define EBU_EMUAS_BASE_SHIFT                    12

/* EBU Emulator Bus Configuration Register */
#define EBU_EMUBC                               0x168
#define EBU_EMUBC_MULTMAP                       (0x7F << 0)          // Delay cycle fields that use the CMULT multiplier
#define EBU_EMUBC_MULTMAP_SHIFT                 0
#define EBU_EMUBC_UNK7                          (1 << 7)             // Undocumented writable field
#define EBU_EMUBC_UNK7_SHIFT                    7
#define EBU_EMUBC_WPRE                          (1 << 8)             // A data access can abort a running prefetch
#define EBU_EMUBC_WPRE_SHIFT                    8
#define EBU_EMUBC_AALIGN                        (1 << 9)             // Align the address to the port width
#define EBU_EMUBC_AALIGN_SHIFT                  9
#define EBU_EMUBC_CTYPE                         (0x3 << 10)          // Address and data bus multiplexing for burst flash
#define EBU_EMUBC_CTYPE_SHIFT                   10
#define EBU_EMUBC_CTYPE_NON_MULTIPLEXED         0x0
#define EBU_EMUBC_CTYPE_MULTIPLEXED             0x400
#define EBU_EMUBC_CTYPE_TWIN_16BIT_MULTIPLEXED  0x800
#define EBU_EMUBC_CMULT                         (0x7 << 13)          // Multiplier for the delay cycles selected by MULTMAP
#define EBU_EMUBC_CMULT_SHIFT                   13
#define EBU_EMUBC_CMULT_1                       0x0
#define EBU_EMUBC_CMULT_4                       0x2000
#define EBU_EMUBC_CMULT_8                       0x4000
#define EBU_EMUBC_CMULT_16                      0x6000
#define EBU_EMUBC_CMULT_32                      0x8000
#define EBU_EMUBC_ENDIAN                        (1 << 16)            // Big endian access mode
#define EBU_EMUBC_ENDIAN_SHIFT                  16
#define EBU_EMUBC_DLOAD                         (1 << 17)            // Data accesses always come from the external bus, not the write buffer
#define EBU_EMUBC_DLOAD_SHIFT                   17
#define EBU_EMUBC_PRE                           (1 << 18)            // Code accesses use the prefetch buffer
#define EBU_EMUBC_PRE_SHIFT                     18
#define EBU_EMUBC_WAITINV                       (1 << 19)            // WAIT input is active high
#define EBU_EMUBC_WAITINV_SHIFT                 19
#define EBU_EMUBC_BCGEN                         (0x3 << 20)          // Byte control signal timing
#define EBU_EMUBC_BCGEN_SHIFT                   20
#define EBU_EMUBC_BCGEN_CS                      0x0
#define EBU_EMUBC_BCGEN_CONTROL                 0x100000
#define EBU_EMUBC_BCGEN_WRITE_ENABLE            0x200000
#define EBU_EMUBC_BCGEN_DQM                     0x300000
#define EBU_EMUBC_PORTW                         (0x3 << 22)          // Port width
#define EBU_EMUBC_PORTW_SHIFT                   22
#define EBU_EMUBC_PORTW_16BIT                   0x400000
#define EBU_EMUBC_PORTW_32BIT                   0x800000
#define EBU_EMUBC_WAIT                          (0x3 << 24)          // External wait state input
#define EBU_EMUBC_WAIT_SHIFT                    24
#define EBU_EMUBC_WAIT_OFF                      0x0
#define EBU_EMUBC_WAIT_ASYNC                    0x1000000
#define EBU_EMUBC_WAIT_SYNC                     0x2000000
#define EBU_EMUBC_XCMDDELAY                     (0x3 << 26)          // External command delay input
#define EBU_EMUBC_XCMDDELAY_SHIFT               26
#define EBU_EMUBC_XCMDDELAY_OFF                 0x0
#define EBU_EMUBC_XCMDDELAY_ASYNC               0x4000000
#define EBU_EMUBC_XCMDDELAY_SYNC                0x8000000
#define EBU_EMUBC_AGEN                          (0x7 << 28)          // Address generation
#define EBU_EMUBC_AGEN_SHIFT                    28
#define EBU_EMUBC_AGEN_ASYNC_DEMULTIPLEXED      0x0
#define EBU_EMUBC_AGEN_ASYNC_MULTIPLEXED        0x10000000
#define EBU_EMUBC_AGEN_BURST_FLASH_0            0x20000000
#define EBU_EMUBC_AGEN_SDRAM_0                  0x30000000
#define EBU_EMUBC_AGEN_SDRAM_1                  0x40000000
#define EBU_EMUBC_AGEN_BURST_FLASH_1            0x50000000
#define EBU_EMUBC_WRITE                         (1U << 31)           // Memory region write protection
#define EBU_EMUBC_WRITE_SHIFT                   31

/* EBU Emulator Bus Access Parameter Register */
#define EBU_EMUBAP                              0x170
#define EBU_EMUBAP_DTACS                        (0xF << 0)           // Recovery cycles between accesses to different regions
#define EBU_EMUBAP_DTACS_SHIFT                  0
#define EBU_EMUBAP_DTARDWR                      (0xF << 4)           // Recovery cycles between read and write accesses
#define EBU_EMUBAP_DTARDWR_SHIFT                4
#define EBU_EMUBAP_WRRECOVC                     (0x7 << 8)           // Recovery cycles after write accesses
#define EBU_EMUBAP_WRRECOVC_SHIFT               8
#define EBU_EMUBAP_RDRECOVC                     (0x7 << 11)          // Recovery cycles after read accesses
#define EBU_EMUBAP_RDRECOVC_SHIFT               11
#define EBU_EMUBAP_DATAC                        (0x3 << 14)          // Data hold cycles for write accesses
#define EBU_EMUBAP_DATAC_SHIFT                  14
#define EBU_EMUBAP_BURSTC                       (0x7 << 16)          // Data cycles during burst accesses
#define EBU_EMUBAP_BURSTC_SHIFT                 16
#define EBU_EMUBAP_WAITWRC                      (0x7 << 19)          // Wait states for write accesses
#define EBU_EMUBAP_WAITWRC_SHIFT                19
#define EBU_EMUBAP_WAITRDC                      (0x7 << 22)          // Wait states for read accesses
#define EBU_EMUBAP_WAITRDC_SHIFT                22
#define EBU_EMUBAP_CMDDELAY                     (0x7 << 25)          // Command delay cycles
#define EBU_EMUBAP_CMDDELAY_SHIFT               25
#define EBU_EMUBAP_AHOLDC                       (0x3 << 28)          // Address hold cycles for multiplexed accesses
#define EBU_EMUBAP_AHOLDC_SHIFT                 28
#define EBU_EMUBAP_ADDRC                        (0x3U << 30)         // Address phase cycles
#define EBU_EMUBAP_ADDRC_SHIFT                  30

/* EBU Emulator Overlay Register */
#define EBU_EMUOVL                              0x178
#define EBU_EMUOVL_OVERLAY                      (0xFF << 0)          // Chip selects that also assert CSovl
#define EBU_EMUOVL_OVERLAY_SHIFT                0

/* EBU Test/Control Configuration Register */
#define EBU_USERCON                             0x190

extern const DebugRegs ifx_ebu_debug_regs;
