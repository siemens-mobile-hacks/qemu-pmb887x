#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue mcbsp_mcbsp_spcr2_xintm_values[] = {
    {"XRDY",            MCBSP_SPCR2_XINTM_XRDY},
    {"END_OF_BLOCK",    MCBSP_SPCR2_XINTM_END_OF_BLOCK},
    {"NEW_FRAME",       MCBSP_SPCR2_XINTM_NEW_FRAME},
    {"XSYNCERR",        MCBSP_SPCR2_XINTM_XSYNCERR},
};

static const DebugRegField mcbsp_spcr2_fields[] = {
    {"XRST",        MCBSP_SPCR2_XRST,       MCBSP_SPCR2_XRST_SHIFT,     NULL,                           0},
    {"XRDY",        MCBSP_SPCR2_XRDY,       MCBSP_SPCR2_XRDY_SHIFT,     NULL,                           0},
    {"XEMPTY",      MCBSP_SPCR2_XEMPTY,     MCBSP_SPCR2_XEMPTY_SHIFT,   NULL,                           0},
    {"XSYNCERR",    MCBSP_SPCR2_XSYNCERR,   MCBSP_SPCR2_XSYNCERR_SHIFT, NULL,                           0},
    {"XINTM",       MCBSP_SPCR2_XINTM,      MCBSP_SPCR2_XINTM_SHIFT,    mcbsp_mcbsp_spcr2_xintm_values, ARRAY_SIZE(mcbsp_mcbsp_spcr2_xintm_values)},
    {"GRST",        MCBSP_SPCR2_GRST,       MCBSP_SPCR2_GRST_SHIFT,     NULL,                           0},
    {"FRST",        MCBSP_SPCR2_FRST,       MCBSP_SPCR2_FRST_SHIFT,     NULL,                           0},
    {"SOFT",        MCBSP_SPCR2_SOFT,       MCBSP_SPCR2_SOFT_SHIFT,     NULL,                           0},
    {"FREE",        MCBSP_SPCR2_FREE,       MCBSP_SPCR2_FREE_SHIFT,     NULL,                           0},
};

static const DebugRegValue mcbsp_mcbsp_spcr1_rintm_values[] = {
    {"RRDY",            MCBSP_SPCR1_RINTM_RRDY},
    {"END_OF_BLOCK",    MCBSP_SPCR1_RINTM_END_OF_BLOCK},
    {"NEW_FRAME",       MCBSP_SPCR1_RINTM_NEW_FRAME},
    {"RSYNCERR",        MCBSP_SPCR1_RINTM_RSYNCERR},
};

static const DebugRegValue mcbsp_mcbsp_spcr1_clkstp_values[] = {
    {"DISABLED",            MCBSP_SPCR1_CLKSTP_DISABLED},
    {"NO_DELAY",            MCBSP_SPCR1_CLKSTP_NO_DELAY},
    {"HALF_CYCLE_DELAY",    MCBSP_SPCR1_CLKSTP_HALF_CYCLE_DELAY},
};

static const DebugRegValue mcbsp_mcbsp_spcr1_rjust_values[] = {
    {"RIGHT_ZERO",  MCBSP_SPCR1_RJUST_RIGHT_ZERO},
    {"RIGHT_SIGN",  MCBSP_SPCR1_RJUST_RIGHT_SIGN},
    {"LEFT_ZERO",   MCBSP_SPCR1_RJUST_LEFT_ZERO},
};

static const DebugRegField mcbsp_spcr1_fields[] = {
    {"RRST",        MCBSP_SPCR1_RRST,       MCBSP_SPCR1_RRST_SHIFT,     NULL,                               0},
    {"RRDY",        MCBSP_SPCR1_RRDY,       MCBSP_SPCR1_RRDY_SHIFT,     NULL,                               0},
    {"RFULL",       MCBSP_SPCR1_RFULL,      MCBSP_SPCR1_RFULL_SHIFT,    NULL,                               0},
    {"RSYNCERR",    MCBSP_SPCR1_RSYNCERR,   MCBSP_SPCR1_RSYNCERR_SHIFT, NULL,                               0},
    {"RINTM",       MCBSP_SPCR1_RINTM,      MCBSP_SPCR1_RINTM_SHIFT,    mcbsp_mcbsp_spcr1_rintm_values,     ARRAY_SIZE(mcbsp_mcbsp_spcr1_rintm_values)},
    {"DXENA",       MCBSP_SPCR1_DXENA,      MCBSP_SPCR1_DXENA_SHIFT,    NULL,                               0},
    {"CLKSTP",      MCBSP_SPCR1_CLKSTP,     MCBSP_SPCR1_CLKSTP_SHIFT,   mcbsp_mcbsp_spcr1_clkstp_values,    ARRAY_SIZE(mcbsp_mcbsp_spcr1_clkstp_values)},
    {"RJUST",       MCBSP_SPCR1_RJUST,      MCBSP_SPCR1_RJUST_SHIFT,    mcbsp_mcbsp_spcr1_rjust_values,     ARRAY_SIZE(mcbsp_mcbsp_spcr1_rjust_values)},
    {"DLB",         MCBSP_SPCR1_DLB,        MCBSP_SPCR1_DLB_SHIFT,      NULL,                               0},
};

static const DebugRegValue mcbsp_mcbsp_rcr2_rdatdly_values[] = {
    {"DELAY_0", MCBSP_RCR2_RDATDLY_DELAY_0},
    {"DELAY_1", MCBSP_RCR2_RDATDLY_DELAY_1},
    {"DELAY_2", MCBSP_RCR2_RDATDLY_DELAY_2},
};

static const DebugRegValue mcbsp_mcbsp_rcr2_rcompand_values[] = {
    {"NONE_MSB_FIRST",  MCBSP_RCR2_RCOMPAND_NONE_MSB_FIRST},
    {"NONE_LSB_FIRST",  MCBSP_RCR2_RCOMPAND_NONE_LSB_FIRST},
    {"ULAW",            MCBSP_RCR2_RCOMPAND_ULAW},
    {"ALAW",            MCBSP_RCR2_RCOMPAND_ALAW},
};

static const DebugRegValue mcbsp_mcbsp_rcr2_rwdlen2_values[] = {
    {"BITS_8",  MCBSP_RCR2_RWDLEN2_BITS_8},
    {"BITS_12", MCBSP_RCR2_RWDLEN2_BITS_12},
    {"BITS_16", MCBSP_RCR2_RWDLEN2_BITS_16},
    {"BITS_20", MCBSP_RCR2_RWDLEN2_BITS_20},
    {"BITS_24", MCBSP_RCR2_RWDLEN2_BITS_24},
    {"BITS_32", MCBSP_RCR2_RWDLEN2_BITS_32},
};

static const DebugRegValue mcbsp_mcbsp_rcr2_rphase_values[] = {
    {"SINGLE",  MCBSP_RCR2_RPHASE_SINGLE},
    {"DUAL",    MCBSP_RCR2_RPHASE_DUAL},
};

static const DebugRegField mcbsp_rcr2_fields[] = {
    {"RDATDLY",     MCBSP_RCR2_RDATDLY,     MCBSP_RCR2_RDATDLY_SHIFT,   mcbsp_mcbsp_rcr2_rdatdly_values,    ARRAY_SIZE(mcbsp_mcbsp_rcr2_rdatdly_values)},
    {"RFIG",        MCBSP_RCR2_RFIG,        MCBSP_RCR2_RFIG_SHIFT,      NULL,                               0},
    {"RCOMPAND",    MCBSP_RCR2_RCOMPAND,    MCBSP_RCR2_RCOMPAND_SHIFT,  mcbsp_mcbsp_rcr2_rcompand_values,   ARRAY_SIZE(mcbsp_mcbsp_rcr2_rcompand_values)},
    {"RWDLEN2",     MCBSP_RCR2_RWDLEN2,     MCBSP_RCR2_RWDLEN2_SHIFT,   mcbsp_mcbsp_rcr2_rwdlen2_values,    ARRAY_SIZE(mcbsp_mcbsp_rcr2_rwdlen2_values)},
    {"RFRLEN2",     MCBSP_RCR2_RFRLEN2,     MCBSP_RCR2_RFRLEN2_SHIFT,   NULL,                               0},
    {"RPHASE",      MCBSP_RCR2_RPHASE,      MCBSP_RCR2_RPHASE_SHIFT,    mcbsp_mcbsp_rcr2_rphase_values,     ARRAY_SIZE(mcbsp_mcbsp_rcr2_rphase_values)},
};

static const DebugRegValue mcbsp_mcbsp_rcr1_rwdlen1_values[] = {
    {"BITS_8",  MCBSP_RCR1_RWDLEN1_BITS_8},
    {"BITS_12", MCBSP_RCR1_RWDLEN1_BITS_12},
    {"BITS_16", MCBSP_RCR1_RWDLEN1_BITS_16},
    {"BITS_20", MCBSP_RCR1_RWDLEN1_BITS_20},
    {"BITS_24", MCBSP_RCR1_RWDLEN1_BITS_24},
    {"BITS_32", MCBSP_RCR1_RWDLEN1_BITS_32},
};

static const DebugRegField mcbsp_rcr1_fields[] = {
    {"RWDLEN1", MCBSP_RCR1_RWDLEN1, MCBSP_RCR1_RWDLEN1_SHIFT,   mcbsp_mcbsp_rcr1_rwdlen1_values,    ARRAY_SIZE(mcbsp_mcbsp_rcr1_rwdlen1_values)},
    {"RFRLEN1", MCBSP_RCR1_RFRLEN1, MCBSP_RCR1_RFRLEN1_SHIFT,   NULL,                               0},
};

static const DebugRegValue mcbsp_mcbsp_xcr2_xdatdly_values[] = {
    {"DELAY_0", MCBSP_XCR2_XDATDLY_DELAY_0},
    {"DELAY_1", MCBSP_XCR2_XDATDLY_DELAY_1},
    {"DELAY_2", MCBSP_XCR2_XDATDLY_DELAY_2},
};

static const DebugRegValue mcbsp_mcbsp_xcr2_xcompand_values[] = {
    {"NONE_MSB_FIRST",  MCBSP_XCR2_XCOMPAND_NONE_MSB_FIRST},
    {"NONE_LSB_FIRST",  MCBSP_XCR2_XCOMPAND_NONE_LSB_FIRST},
    {"ULAW",            MCBSP_XCR2_XCOMPAND_ULAW},
    {"ALAW",            MCBSP_XCR2_XCOMPAND_ALAW},
};

static const DebugRegValue mcbsp_mcbsp_xcr2_xwdlen2_values[] = {
    {"BITS_8",  MCBSP_XCR2_XWDLEN2_BITS_8},
    {"BITS_12", MCBSP_XCR2_XWDLEN2_BITS_12},
    {"BITS_16", MCBSP_XCR2_XWDLEN2_BITS_16},
    {"BITS_20", MCBSP_XCR2_XWDLEN2_BITS_20},
    {"BITS_24", MCBSP_XCR2_XWDLEN2_BITS_24},
    {"BITS_32", MCBSP_XCR2_XWDLEN2_BITS_32},
};

static const DebugRegValue mcbsp_mcbsp_xcr2_xphase_values[] = {
    {"SINGLE",  MCBSP_XCR2_XPHASE_SINGLE},
    {"DUAL",    MCBSP_XCR2_XPHASE_DUAL},
};

static const DebugRegField mcbsp_xcr2_fields[] = {
    {"XDATDLY",     MCBSP_XCR2_XDATDLY,     MCBSP_XCR2_XDATDLY_SHIFT,   mcbsp_mcbsp_xcr2_xdatdly_values,    ARRAY_SIZE(mcbsp_mcbsp_xcr2_xdatdly_values)},
    {"XFIG",        MCBSP_XCR2_XFIG,        MCBSP_XCR2_XFIG_SHIFT,      NULL,                               0},
    {"XCOMPAND",    MCBSP_XCR2_XCOMPAND,    MCBSP_XCR2_XCOMPAND_SHIFT,  mcbsp_mcbsp_xcr2_xcompand_values,   ARRAY_SIZE(mcbsp_mcbsp_xcr2_xcompand_values)},
    {"XWDLEN2",     MCBSP_XCR2_XWDLEN2,     MCBSP_XCR2_XWDLEN2_SHIFT,   mcbsp_mcbsp_xcr2_xwdlen2_values,    ARRAY_SIZE(mcbsp_mcbsp_xcr2_xwdlen2_values)},
    {"XFRLEN2",     MCBSP_XCR2_XFRLEN2,     MCBSP_XCR2_XFRLEN2_SHIFT,   NULL,                               0},
    {"XPHASE",      MCBSP_XCR2_XPHASE,      MCBSP_XCR2_XPHASE_SHIFT,    mcbsp_mcbsp_xcr2_xphase_values,     ARRAY_SIZE(mcbsp_mcbsp_xcr2_xphase_values)},
};

static const DebugRegValue mcbsp_mcbsp_xcr1_xwdlen1_values[] = {
    {"BITS_8",  MCBSP_XCR1_XWDLEN1_BITS_8},
    {"BITS_12", MCBSP_XCR1_XWDLEN1_BITS_12},
    {"BITS_16", MCBSP_XCR1_XWDLEN1_BITS_16},
    {"BITS_20", MCBSP_XCR1_XWDLEN1_BITS_20},
    {"BITS_24", MCBSP_XCR1_XWDLEN1_BITS_24},
    {"BITS_32", MCBSP_XCR1_XWDLEN1_BITS_32},
};

static const DebugRegField mcbsp_xcr1_fields[] = {
    {"XWDLEN1", MCBSP_XCR1_XWDLEN1, MCBSP_XCR1_XWDLEN1_SHIFT,   mcbsp_mcbsp_xcr1_xwdlen1_values,    ARRAY_SIZE(mcbsp_mcbsp_xcr1_xwdlen1_values)},
    {"XFRLEN1", MCBSP_XCR1_XFRLEN1, MCBSP_XCR1_XFRLEN1_SHIFT,   NULL,                               0},
};

static const DebugRegValue mcbsp_mcbsp_srgr2_clksm_values[] = {
    {"CLKS",        MCBSP_SRGR2_CLKSM_CLKS},
    {"INTERNAL",    MCBSP_SRGR2_CLKSM_INTERNAL},
};

static const DebugRegValue mcbsp_mcbsp_srgr2_clksp_values[] = {
    {"RISING",  MCBSP_SRGR2_CLKSP_RISING},
    {"FALLING", MCBSP_SRGR2_CLKSP_FALLING},
};

static const DebugRegField mcbsp_srgr2_fields[] = {
    {"FPER",    MCBSP_SRGR2_FPER,   MCBSP_SRGR2_FPER_SHIFT,     NULL,                           0},
    {"FSGM",    MCBSP_SRGR2_FSGM,   MCBSP_SRGR2_FSGM_SHIFT,     NULL,                           0},
    {"CLKSM",   MCBSP_SRGR2_CLKSM,  MCBSP_SRGR2_CLKSM_SHIFT,    mcbsp_mcbsp_srgr2_clksm_values, ARRAY_SIZE(mcbsp_mcbsp_srgr2_clksm_values)},
    {"CLKSP",   MCBSP_SRGR2_CLKSP,  MCBSP_SRGR2_CLKSP_SHIFT,    mcbsp_mcbsp_srgr2_clksp_values, ARRAY_SIZE(mcbsp_mcbsp_srgr2_clksp_values)},
    {"GSYNC",   MCBSP_SRGR2_GSYNC,  MCBSP_SRGR2_GSYNC_SHIFT,    NULL,                           0},
};

static const DebugRegField mcbsp_srgr1_fields[] = {
    {"CLKGDV",  MCBSP_SRGR1_CLKGDV, MCBSP_SRGR1_CLKGDV_SHIFT,   NULL,   0},
    {"FWID",    MCBSP_SRGR1_FWID,   MCBSP_SRGR1_FWID_SHIFT,     NULL,   0},
};

static const DebugRegValue mcbsp_mcbsp_mcr2_xmcm_values[] = {
    {"OFF",             MCBSP_MCR2_XMCM_OFF},
    {"ENABLE_SELECTED", MCBSP_MCR2_XMCM_ENABLE_SELECTED},
    {"UNMASK_SELECTED", MCBSP_MCR2_XMCM_UNMASK_SELECTED},
    {"SYMMETRIC",       MCBSP_MCR2_XMCM_SYMMETRIC},
};

static const DebugRegValue mcbsp_mcbsp_mcr2_xpablk_values[] = {
    {"BLOCK_0", MCBSP_MCR2_XPABLK_BLOCK_0},
    {"BLOCK_2", MCBSP_MCR2_XPABLK_BLOCK_2},
    {"BLOCK_4", MCBSP_MCR2_XPABLK_BLOCK_4},
    {"BLOCK_6", MCBSP_MCR2_XPABLK_BLOCK_6},
};

static const DebugRegValue mcbsp_mcbsp_mcr2_xpbblk_values[] = {
    {"BLOCK_1", MCBSP_MCR2_XPBBLK_BLOCK_1},
    {"BLOCK_3", MCBSP_MCR2_XPBBLK_BLOCK_3},
    {"BLOCK_5", MCBSP_MCR2_XPBBLK_BLOCK_5},
    {"BLOCK_7", MCBSP_MCR2_XPBBLK_BLOCK_7},
};

static const DebugRegValue mcbsp_mcbsp_mcr2_xmcme_values[] = {
    {"PARTITIONS_2",    MCBSP_MCR2_XMCME_PARTITIONS_2},
    {"PARTITIONS_8",    MCBSP_MCR2_XMCME_PARTITIONS_8},
};

static const DebugRegField mcbsp_mcr2_fields[] = {
    {"XMCM",    MCBSP_MCR2_XMCM,    MCBSP_MCR2_XMCM_SHIFT,      mcbsp_mcbsp_mcr2_xmcm_values,   ARRAY_SIZE(mcbsp_mcbsp_mcr2_xmcm_values)},
    {"XCBLK",   MCBSP_MCR2_XCBLK,   MCBSP_MCR2_XCBLK_SHIFT,     NULL,                           0},
    {"XPABLK",  MCBSP_MCR2_XPABLK,  MCBSP_MCR2_XPABLK_SHIFT,    mcbsp_mcbsp_mcr2_xpablk_values, ARRAY_SIZE(mcbsp_mcbsp_mcr2_xpablk_values)},
    {"XPBBLK",  MCBSP_MCR2_XPBBLK,  MCBSP_MCR2_XPBBLK_SHIFT,    mcbsp_mcbsp_mcr2_xpbblk_values, ARRAY_SIZE(mcbsp_mcbsp_mcr2_xpbblk_values)},
    {"XMCME",   MCBSP_MCR2_XMCME,   MCBSP_MCR2_XMCME_SHIFT,     mcbsp_mcbsp_mcr2_xmcme_values,  ARRAY_SIZE(mcbsp_mcbsp_mcr2_xmcme_values)},
};

static const DebugRegValue mcbsp_mcbsp_mcr1_rmcm_values[] = {
    {"ALL",         MCBSP_MCR1_RMCM_ALL},
    {"SELECTED",    MCBSP_MCR1_RMCM_SELECTED},
};

static const DebugRegValue mcbsp_mcbsp_mcr1_rpablk_values[] = {
    {"BLOCK_0", MCBSP_MCR1_RPABLK_BLOCK_0},
    {"BLOCK_2", MCBSP_MCR1_RPABLK_BLOCK_2},
    {"BLOCK_4", MCBSP_MCR1_RPABLK_BLOCK_4},
    {"BLOCK_6", MCBSP_MCR1_RPABLK_BLOCK_6},
};

static const DebugRegValue mcbsp_mcbsp_mcr1_rpbblk_values[] = {
    {"BLOCK_1", MCBSP_MCR1_RPBBLK_BLOCK_1},
    {"BLOCK_3", MCBSP_MCR1_RPBBLK_BLOCK_3},
    {"BLOCK_5", MCBSP_MCR1_RPBBLK_BLOCK_5},
    {"BLOCK_7", MCBSP_MCR1_RPBBLK_BLOCK_7},
};

static const DebugRegValue mcbsp_mcbsp_mcr1_rmcme_values[] = {
    {"PARTITIONS_2",    MCBSP_MCR1_RMCME_PARTITIONS_2},
    {"PARTITIONS_8",    MCBSP_MCR1_RMCME_PARTITIONS_8},
};

static const DebugRegField mcbsp_mcr1_fields[] = {
    {"RMCM",    MCBSP_MCR1_RMCM,    MCBSP_MCR1_RMCM_SHIFT,      mcbsp_mcbsp_mcr1_rmcm_values,   ARRAY_SIZE(mcbsp_mcbsp_mcr1_rmcm_values)},
    {"RCBLK",   MCBSP_MCR1_RCBLK,   MCBSP_MCR1_RCBLK_SHIFT,     NULL,                           0},
    {"RPABLK",  MCBSP_MCR1_RPABLK,  MCBSP_MCR1_RPABLK_SHIFT,    mcbsp_mcbsp_mcr1_rpablk_values, ARRAY_SIZE(mcbsp_mcbsp_mcr1_rpablk_values)},
    {"RPBBLK",  MCBSP_MCR1_RPBBLK,  MCBSP_MCR1_RPBBLK_SHIFT,    mcbsp_mcbsp_mcr1_rpbblk_values, ARRAY_SIZE(mcbsp_mcbsp_mcr1_rpbblk_values)},
    {"RMCME",   MCBSP_MCR1_RMCME,   MCBSP_MCR1_RMCME_SHIFT,     mcbsp_mcbsp_mcr1_rmcme_values,  ARRAY_SIZE(mcbsp_mcbsp_mcr1_rmcme_values)},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_clkxp_values[] = {
    {"RISING",  MCBSP_PCR0_CLKXP_RISING},
    {"FALLING", MCBSP_PCR0_CLKXP_FALLING},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_fsrp_values[] = {
    {"ACTIVE_HIGH", MCBSP_PCR0_FSRP_ACTIVE_HIGH},
    {"ACTIVE_LOW",  MCBSP_PCR0_FSRP_ACTIVE_LOW},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_fsxp_values[] = {
    {"ACTIVE_HIGH", MCBSP_PCR0_FSXP_ACTIVE_HIGH},
    {"ACTIVE_LOW",  MCBSP_PCR0_FSXP_ACTIVE_LOW},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_clkxm_values[] = {
    {"EXTERNAL",    MCBSP_PCR0_CLKXM_EXTERNAL},
    {"INTERNAL",    MCBSP_PCR0_CLKXM_INTERNAL},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_fsrm_values[] = {
    {"EXTERNAL",    MCBSP_PCR0_FSRM_EXTERNAL},
    {"INTERNAL",    MCBSP_PCR0_FSRM_INTERNAL},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_fsxm_values[] = {
    {"EXTERNAL",    MCBSP_PCR0_FSXM_EXTERNAL},
    {"INTERNAL",    MCBSP_PCR0_FSXM_INTERNAL},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_rioen_values[] = {
    {"SERIAL_PORT", MCBSP_PCR0_RIOEN_SERIAL_PORT},
    {"GPIO",        MCBSP_PCR0_RIOEN_GPIO},
};

static const DebugRegValue mcbsp_mcbsp_pcr0_xioen_values[] = {
    {"SERIAL_PORT", MCBSP_PCR0_XIOEN_SERIAL_PORT},
    {"GPIO",        MCBSP_PCR0_XIOEN_GPIO},
};

static const DebugRegField mcbsp_pcr0_fields[] = {
    {"CLKRP",       MCBSP_PCR0_CLKRP,       MCBSP_PCR0_CLKRP_SHIFT,     NULL,                           0},
    {"CLKXP",       MCBSP_PCR0_CLKXP,       MCBSP_PCR0_CLKXP_SHIFT,     mcbsp_mcbsp_pcr0_clkxp_values,  ARRAY_SIZE(mcbsp_mcbsp_pcr0_clkxp_values)},
    {"FSRP",        MCBSP_PCR0_FSRP,        MCBSP_PCR0_FSRP_SHIFT,      mcbsp_mcbsp_pcr0_fsrp_values,   ARRAY_SIZE(mcbsp_mcbsp_pcr0_fsrp_values)},
    {"FSXP",        MCBSP_PCR0_FSXP,        MCBSP_PCR0_FSXP_SHIFT,      mcbsp_mcbsp_pcr0_fsxp_values,   ARRAY_SIZE(mcbsp_mcbsp_pcr0_fsxp_values)},
    {"DRSTAT",      MCBSP_PCR0_DRSTAT,      MCBSP_PCR0_DRSTAT_SHIFT,    NULL,                           0},
    {"DXSTAT",      MCBSP_PCR0_DXSTAT,      MCBSP_PCR0_DXSTAT_SHIFT,    NULL,                           0},
    {"CLKSSTAT",    MCBSP_PCR0_CLKSSTAT,    MCBSP_PCR0_CLKSSTAT_SHIFT,  NULL,                           0},
    {"SCLKME",      MCBSP_PCR0_SCLKME,      MCBSP_PCR0_SCLKME_SHIFT,    NULL,                           0},
    {"CLKRM",       MCBSP_PCR0_CLKRM,       MCBSP_PCR0_CLKRM_SHIFT,     NULL,                           0},
    {"CLKXM",       MCBSP_PCR0_CLKXM,       MCBSP_PCR0_CLKXM_SHIFT,     mcbsp_mcbsp_pcr0_clkxm_values,  ARRAY_SIZE(mcbsp_mcbsp_pcr0_clkxm_values)},
    {"FSRM",        MCBSP_PCR0_FSRM,        MCBSP_PCR0_FSRM_SHIFT,      mcbsp_mcbsp_pcr0_fsrm_values,   ARRAY_SIZE(mcbsp_mcbsp_pcr0_fsrm_values)},
    {"FSXM",        MCBSP_PCR0_FSXM,        MCBSP_PCR0_FSXM_SHIFT,      mcbsp_mcbsp_pcr0_fsxm_values,   ARRAY_SIZE(mcbsp_mcbsp_pcr0_fsxm_values)},
    {"RIOEN",       MCBSP_PCR0_RIOEN,       MCBSP_PCR0_RIOEN_SHIFT,     mcbsp_mcbsp_pcr0_rioen_values,  ARRAY_SIZE(mcbsp_mcbsp_pcr0_rioen_values)},
    {"XIOEN",       MCBSP_PCR0_XIOEN,       MCBSP_PCR0_XIOEN_SHIFT,     mcbsp_mcbsp_pcr0_xioen_values,  ARRAY_SIZE(mcbsp_mcbsp_pcr0_xioen_values)},
};

static const DebugReg mcbsp_regs[] = {
    {"DRR2",    MCBSP_DRR2,     NULL,               0},
    {"DRR1",    MCBSP_DRR1,     NULL,               0},
    {"DXR2",    MCBSP_DXR2,     NULL,               0},
    {"DXR1",    MCBSP_DXR1,     NULL,               0},
    {"SPCR2",   MCBSP_SPCR2,    mcbsp_spcr2_fields, ARRAY_SIZE(mcbsp_spcr2_fields)},
    {"SPCR1",   MCBSP_SPCR1,    mcbsp_spcr1_fields, ARRAY_SIZE(mcbsp_spcr1_fields)},
    {"RCR2",    MCBSP_RCR2,     mcbsp_rcr2_fields,  ARRAY_SIZE(mcbsp_rcr2_fields)},
    {"RCR1",    MCBSP_RCR1,     mcbsp_rcr1_fields,  ARRAY_SIZE(mcbsp_rcr1_fields)},
    {"XCR2",    MCBSP_XCR2,     mcbsp_xcr2_fields,  ARRAY_SIZE(mcbsp_xcr2_fields)},
    {"XCR1",    MCBSP_XCR1,     mcbsp_xcr1_fields,  ARRAY_SIZE(mcbsp_xcr1_fields)},
    {"SRGR2",   MCBSP_SRGR2,    mcbsp_srgr2_fields, ARRAY_SIZE(mcbsp_srgr2_fields)},
    {"SRGR1",   MCBSP_SRGR1,    mcbsp_srgr1_fields, ARRAY_SIZE(mcbsp_srgr1_fields)},
    {"MCR2",    MCBSP_MCR2,     mcbsp_mcr2_fields,  ARRAY_SIZE(mcbsp_mcr2_fields)},
    {"MCR1",    MCBSP_MCR1,     mcbsp_mcr1_fields,  ARRAY_SIZE(mcbsp_mcr1_fields)},
    {"RCERA",   MCBSP_RCERA,    NULL,               0},
    {"RCERB",   MCBSP_RCERB,    NULL,               0},
    {"XCERA",   MCBSP_XCERA,    NULL,               0},
    {"XCERB",   MCBSP_XCERB,    NULL,               0},
    {"PCR0",    MCBSP_PCR0,     mcbsp_pcr0_fields,  ARRAY_SIZE(mcbsp_pcr0_fields)},
    {"RCERC",   MCBSP_RCERC,    NULL,               0},
    {"RCERD",   MCBSP_RCERD,    NULL,               0},
    {"XCERC",   MCBSP_XCERC,    NULL,               0},
    {"XCERD",   MCBSP_XCERD,    NULL,               0},
    {"RCERE",   MCBSP_RCERE,    NULL,               0},
    {"RCERF",   MCBSP_RCERF,    NULL,               0},
    {"XCERE",   MCBSP_XCERE,    NULL,               0},
    {"XCERF",   MCBSP_XCERF,    NULL,               0},
    {"RCERG",   MCBSP_RCERG,    NULL,               0},
    {"RCERH",   MCBSP_RCERH,    NULL,               0},
    {"XCERG",   MCBSP_XCERG,    NULL,               0},
    {"XCERH",   MCBSP_XCERH,    NULL,               0},
};

const DebugRegs ti_mcbsp_debug_regs = {
    .regs = mcbsp_regs,
    .count = ARRAY_SIZE(mcbsp_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
