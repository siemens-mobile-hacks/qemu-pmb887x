#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField mpmc_control_fields[] = {
    {"ENABLE",          MPMC_CONTROL_ENABLE,            MPMC_CONTROL_ENABLE_SHIFT,          NULL,   0},
    {"ADDRESS_MIRROR",  MPMC_CONTROL_ADDRESS_MIRROR,    MPMC_CONTROL_ADDRESS_MIRROR_SHIFT,  NULL,   0},
    {"LOW_POWER",       MPMC_CONTROL_LOW_POWER,         MPMC_CONTROL_LOW_POWER_SHIFT,       NULL,   0},
};

static const DebugRegField mpmc_status_fields[] = {
    {"BUSY",            MPMC_STATUS_BUSY,           MPMC_STATUS_BUSY_SHIFT,         NULL,   0},
    {"WRITE_BUFFER",    MPMC_STATUS_WRITE_BUFFER,   MPMC_STATUS_WRITE_BUFFER_SHIFT, NULL,   0},
    {"SREFACK",         MPMC_STATUS_SREFACK,        MPMC_STATUS_SREFACK_SHIFT,      NULL,   0},
};

static const DebugRegValue mpmc_mpmc_config_clock_ratio_values[] = {
    {"RATIO_1_1",   MPMC_CONFIG_CLOCK_RATIO_RATIO_1_1},
    {"RATIO_1_2",   MPMC_CONFIG_CLOCK_RATIO_RATIO_1_2},
};

static const DebugRegField mpmc_config_fields[] = {
    {"BIG_ENDIAN",  MPMC_CONFIG_BIG_ENDIAN,     MPMC_CONFIG_BIG_ENDIAN_SHIFT,   NULL,                                   0},
    {"CLOCK_RATIO", MPMC_CONFIG_CLOCK_RATIO,    MPMC_CONFIG_CLOCK_RATIO_SHIFT,  mpmc_mpmc_config_clock_ratio_values,    ARRAY_SIZE(mpmc_mpmc_config_clock_ratio_values)},
};

static const DebugRegValue mpmc_mpmc_dynamic_control_initialization_values[] = {
    {"NORMAL",  MPMC_DYNAMIC_CONTROL_INITIALIZATION_NORMAL},
    {"MODE",    MPMC_DYNAMIC_CONTROL_INITIALIZATION_MODE},
    {"PALL",    MPMC_DYNAMIC_CONTROL_INITIALIZATION_PALL},
    {"NOP",     MPMC_DYNAMIC_CONTROL_INITIALIZATION_NOP},
};

static const DebugRegField mpmc_dynamic_control_fields[] = {
    {"CE",              MPMC_DYNAMIC_CONTROL_CE,                MPMC_DYNAMIC_CONTROL_CE_SHIFT,              NULL,                                               0},
    {"CS",              MPMC_DYNAMIC_CONTROL_CS,                MPMC_DYNAMIC_CONTROL_CS_SHIFT,              NULL,                                               0},
    {"SR",              MPMC_DYNAMIC_CONTROL_SR,                MPMC_DYNAMIC_CONTROL_SR_SHIFT,              NULL,                                               0},
    {"MMC",             MPMC_DYNAMIC_CONTROL_MMC,               MPMC_DYNAMIC_CONTROL_MMC_SHIFT,             NULL,                                               0},
    {"INITIALIZATION",  MPMC_DYNAMIC_CONTROL_INITIALIZATION,    MPMC_DYNAMIC_CONTROL_INITIALIZATION_SHIFT,  mpmc_mpmc_dynamic_control_initialization_values,    ARRAY_SIZE(mpmc_mpmc_dynamic_control_initialization_values)},
    {"DP",              MPMC_DYNAMIC_CONTROL_DP,                MPMC_DYNAMIC_CONTROL_DP_SHIFT,              NULL,                                               0},
    {"RPOUT",           MPMC_DYNAMIC_CONTROL_RPOUT,             MPMC_DYNAMIC_CONTROL_RPOUT_SHIFT,           NULL,                                               0},
    {"RPVHHOUT",        MPMC_DYNAMIC_CONTROL_RPVHHOUT,          MPMC_DYNAMIC_CONTROL_RPVHHOUT_SHIFT,        NULL,                                               0},
};

static const DebugRegField mpmc_dynamic_refresh_fields[] = {
    {"REFRESH", MPMC_DYNAMIC_REFRESH_REFRESH,   MPMC_DYNAMIC_REFRESH_REFRESH_SHIFT, NULL,   0},
};

static const DebugRegValue mpmc_mpmc_dynamic_read_config_rd_values[] = {
    {"CLOCK_DELAYED",       MPMC_DYNAMIC_READ_CONFIG_RD_CLOCK_DELAYED},
    {"COMMAND_DELAYED",     MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED},
    {"COMMAND_DELAYED_1",   MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED_1},
    {"COMMAND_DELAYED_2",   MPMC_DYNAMIC_READ_CONFIG_RD_COMMAND_DELAYED_2},
};

static const DebugRegField mpmc_dynamic_read_config_fields[] = {
    {"RD",  MPMC_DYNAMIC_READ_CONFIG_RD,    MPMC_DYNAMIC_READ_CONFIG_RD_SHIFT,  mpmc_mpmc_dynamic_read_config_rd_values,    ARRAY_SIZE(mpmc_mpmc_dynamic_read_config_rd_values)},
};

static const DebugRegField mpmc_dynamic_rp_fields[] = {
    {"TRP", MPMC_DYNAMIC_RP_TRP,    MPMC_DYNAMIC_RP_TRP_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_dynamic_ras_fields[] = {
    {"TRAS",    MPMC_DYNAMIC_RAS_TRAS,  MPMC_DYNAMIC_RAS_TRAS_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_srex_fields[] = {
    {"TSREX",   MPMC_DYNAMIC_SREX_TSREX,    MPMC_DYNAMIC_SREX_TSREX_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_dynamic_apr_fields[] = {
    {"TAPR",    MPMC_DYNAMIC_APR_TAPR,  MPMC_DYNAMIC_APR_TAPR_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_dal_fields[] = {
    {"TDAL",    MPMC_DYNAMIC_DAL_TDAL,  MPMC_DYNAMIC_DAL_TDAL_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_wr_fields[] = {
    {"TWR", MPMC_DYNAMIC_WR_TWR,    MPMC_DYNAMIC_WR_TWR_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_dynamic_rc_fields[] = {
    {"TRC", MPMC_DYNAMIC_RC_TRC,    MPMC_DYNAMIC_RC_TRC_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_dynamic_rfc_fields[] = {
    {"TRFC",    MPMC_DYNAMIC_RFC_TRFC,  MPMC_DYNAMIC_RFC_TRFC_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_xsr_fields[] = {
    {"TXSR",    MPMC_DYNAMIC_XSR_TXSR,  MPMC_DYNAMIC_XSR_TXSR_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_rrd_fields[] = {
    {"TRRD",    MPMC_DYNAMIC_RRD_TRRD,  MPMC_DYNAMIC_RRD_TRRD_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_dynamic_mrd_fields[] = {
    {"TMRD",    MPMC_DYNAMIC_MRD_TMRD,  MPMC_DYNAMIC_MRD_TMRD_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_static_extended_wait_fields[] = {
    {"EXTENDEDWAIT",    MPMC_STATIC_EXTENDED_WAIT_EXTENDEDWAIT, MPMC_STATIC_EXTENDED_WAIT_EXTENDEDWAIT_SHIFT,   NULL,   0},
};

static const DebugRegValue mpmc_mpmc_dynamic_config_md_values[] = {
    {"SDRAM",           MPMC_DYNAMIC_CONFIG_MD_SDRAM},
    {"LOW_POWER_SDRAM", MPMC_DYNAMIC_CONFIG_MD_LOW_POWER_SDRAM},
    {"SYNCFLASH",       MPMC_DYNAMIC_CONFIG_MD_SYNCFLASH},
};

static const DebugRegField mpmc_dynamic_config_fields[] = {
    {"MD",      MPMC_DYNAMIC_CONFIG_MD,         MPMC_DYNAMIC_CONFIG_MD_SHIFT,       mpmc_mpmc_dynamic_config_md_values, ARRAY_SIZE(mpmc_mpmc_dynamic_config_md_values)},
    {"AM",      MPMC_DYNAMIC_CONFIG_AM,         MPMC_DYNAMIC_CONFIG_AM_SHIFT,       NULL,                               0},
    {"AM14",    MPMC_DYNAMIC_CONFIG_AM14,       MPMC_DYNAMIC_CONFIG_AM14_SHIFT,     NULL,                               0},
    {"BUFFER",  MPMC_DYNAMIC_CONFIG_BUFFER,     MPMC_DYNAMIC_CONFIG_BUFFER_SHIFT,   NULL,                               0},
    {"PROTECT", MPMC_DYNAMIC_CONFIG_PROTECT,    MPMC_DYNAMIC_CONFIG_PROTECT_SHIFT,  NULL,                               0},
};

static const DebugRegField mpmc_dynamic_ras_cas_fields[] = {
    {"RAS", MPMC_DYNAMIC_RAS_CAS_RAS,   MPMC_DYNAMIC_RAS_CAS_RAS_SHIFT, NULL,   0},
    {"CAS", MPMC_DYNAMIC_RAS_CAS_CAS,   MPMC_DYNAMIC_RAS_CAS_CAS_SHIFT, NULL,   0},
};

static const DebugRegValue mpmc_mpmc_static_config_mw_values[] = {
    {"WIDTH_8",     MPMC_STATIC_CONFIG_MW_WIDTH_8},
    {"WIDTH_16",    MPMC_STATIC_CONFIG_MW_WIDTH_16},
    {"WIDTH_32",    MPMC_STATIC_CONFIG_MW_WIDTH_32},
};

static const DebugRegField mpmc_static_config_fields[] = {
    {"MW",      MPMC_STATIC_CONFIG_MW,      MPMC_STATIC_CONFIG_MW_SHIFT,        mpmc_mpmc_static_config_mw_values,  ARRAY_SIZE(mpmc_mpmc_static_config_mw_values)},
    {"PM",      MPMC_STATIC_CONFIG_PM,      MPMC_STATIC_CONFIG_PM_SHIFT,        NULL,                               0},
    {"PC",      MPMC_STATIC_CONFIG_PC,      MPMC_STATIC_CONFIG_PC_SHIFT,        NULL,                               0},
    {"PB",      MPMC_STATIC_CONFIG_PB,      MPMC_STATIC_CONFIG_PB_SHIFT,        NULL,                               0},
    {"EW",      MPMC_STATIC_CONFIG_EW,      MPMC_STATIC_CONFIG_EW_SHIFT,        NULL,                               0},
    {"BUFFER",  MPMC_STATIC_CONFIG_BUFFER,  MPMC_STATIC_CONFIG_BUFFER_SHIFT,    NULL,                               0},
    {"PROTECT", MPMC_STATIC_CONFIG_PROTECT, MPMC_STATIC_CONFIG_PROTECT_SHIFT,   NULL,                               0},
};

static const DebugRegField mpmc_static_wait_wen_fields[] = {
    {"WAITWEN", MPMC_STATIC_WAIT_WEN_WAITWEN,   MPMC_STATIC_WAIT_WEN_WAITWEN_SHIFT, NULL,   0},
};

static const DebugRegField mpmc_static_wait_oen_fields[] = {
    {"WAITOEN", MPMC_STATIC_WAIT_OEN_WAITOEN,   MPMC_STATIC_WAIT_OEN_WAITOEN_SHIFT, NULL,   0},
};

static const DebugRegField mpmc_static_wait_rd_fields[] = {
    {"WAITRD",  MPMC_STATIC_WAIT_RD_WAITRD, MPMC_STATIC_WAIT_RD_WAITRD_SHIFT,   NULL,   0},
};

static const DebugRegField mpmc_static_wait_page_fields[] = {
    {"WAITPAGE",    MPMC_STATIC_WAIT_PAGE_WAITPAGE, MPMC_STATIC_WAIT_PAGE_WAITPAGE_SHIFT,   NULL,   0},
};

static const DebugRegField mpmc_static_wait_wr_fields[] = {
    {"WAITWR",  MPMC_STATIC_WAIT_WR_WAITWR, MPMC_STATIC_WAIT_WR_WAITWR_SHIFT,   NULL,   0},
};

static const DebugRegField mpmc_static_wait_turn_fields[] = {
    {"WAITTURN",    MPMC_STATIC_WAIT_TURN_WAITTURN, MPMC_STATIC_WAIT_TURN_WAITTURN_SHIFT,   NULL,   0},
};

static const DebugRegField mpmc_itcr_fields[] = {
    {"T",   MPMC_ITCR_T,    MPMC_ITCR_T_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_itip_fields[] = {
    {"SREFREQ",     MPMC_ITIP_SREFREQ,      MPMC_ITIP_SREFREQ_SHIFT,    NULL,   0},
    {"BIGENDIAN",   MPMC_ITIP_BIGENDIAN,    MPMC_ITIP_BIGENDIAN_SHIFT,  NULL,   0},
    {"STCS1MW",     MPMC_ITIP_STCS1MW,      MPMC_ITIP_STCS1MW_SHIFT,    NULL,   0},
    {"STCS0POL",    MPMC_ITIP_STCS0POL,     MPMC_ITIP_STCS0POL_SHIFT,   NULL,   0},
    {"STCS1POL",    MPMC_ITIP_STCS1POL,     MPMC_ITIP_STCS1POL_SHIFT,   NULL,   0},
    {"STCS2POL",    MPMC_ITIP_STCS2POL,     MPMC_ITIP_STCS2POL_SHIFT,   NULL,   0},
    {"STCS3POL",    MPMC_ITIP_STCS3POL,     MPMC_ITIP_STCS3POL_SHIFT,   NULL,   0},
    {"STCS1PB",     MPMC_ITIP_STCS1PB,      MPMC_ITIP_STCS1PB_SHIFT,    NULL,   0},
    {"REL1CONFIG",  MPMC_ITIP_REL1CONFIG,   MPMC_ITIP_REL1CONFIG_SHIFT, NULL,   0},
};

static const DebugRegField mpmc_itop_fields[] = {
    {"SREFACK",     MPMC_ITOP_SREFACK,  MPMC_ITOP_SREFACK_SHIFT,    NULL,   0},
    {"RPVHHOUT",    MPMC_ITOP_RPVHHOUT, MPMC_ITOP_RPVHHOUT_SHIFT,   NULL,   0},
};

static const DebugRegField mpmc_periph_id4_fields[] = {
    {"PORTS",   MPMC_PERIPH_ID4_PORTS,      MPMC_PERIPH_ID4_PORTS_SHIFT,    NULL,   0},
    {"BUFFERS", MPMC_PERIPH_ID4_BUFFERS,    MPMC_PERIPH_ID4_BUFFERS_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_periph_id0_fields[] = {
    {"PARTNUMBER0", AMBA_PERIPH_ID0_PARTNUMBER0,    AMBA_PERIPH_ID0_PARTNUMBER0_SHIFT,  NULL,   0},
};

static const DebugRegField mpmc_periph_id1_fields[] = {
    {"PARTNUMBER1", AMBA_PERIPH_ID1_PARTNUMBER1,    AMBA_PERIPH_ID1_PARTNUMBER1_SHIFT,  NULL,   0},
    {"DESIGNER0",   AMBA_PERIPH_ID1_DESIGNER0,      AMBA_PERIPH_ID1_DESIGNER0_SHIFT,    NULL,   0},
};

static const DebugRegField mpmc_periph_id2_fields[] = {
    {"DESIGNER1",   AMBA_PERIPH_ID2_DESIGNER1,  AMBA_PERIPH_ID2_DESIGNER1_SHIFT,    NULL,   0},
    {"REVISION",    AMBA_PERIPH_ID2_REVISION,   AMBA_PERIPH_ID2_REVISION_SHIFT,     NULL,   0},
};

static const DebugRegField mpmc_periph_id3_fields[] = {
    {"CONFIGURATION",   AMBA_PERIPH_ID3_CONFIGURATION,  AMBA_PERIPH_ID3_CONFIGURATION_SHIFT,    NULL,   0},
};

static const DebugReg mpmc_regs[] = {
    {"CONTROL",                 MPMC_CONTROL,               mpmc_control_fields,                ARRAY_SIZE(mpmc_control_fields)},
    {"STATUS",                  MPMC_STATUS,                mpmc_status_fields,                 ARRAY_SIZE(mpmc_status_fields)},
    {"CONFIG",                  MPMC_CONFIG,                mpmc_config_fields,                 ARRAY_SIZE(mpmc_config_fields)},
    {"DYNAMIC_CONTROL",         MPMC_DYNAMIC_CONTROL,       mpmc_dynamic_control_fields,        ARRAY_SIZE(mpmc_dynamic_control_fields)},
    {"DYNAMIC_REFRESH",         MPMC_DYNAMIC_REFRESH,       mpmc_dynamic_refresh_fields,        ARRAY_SIZE(mpmc_dynamic_refresh_fields)},
    {"DYNAMIC_READ_CONFIG",     MPMC_DYNAMIC_READ_CONFIG,   mpmc_dynamic_read_config_fields,    ARRAY_SIZE(mpmc_dynamic_read_config_fields)},
    {"DYNAMIC_RP",              MPMC_DYNAMIC_RP,            mpmc_dynamic_rp_fields,             ARRAY_SIZE(mpmc_dynamic_rp_fields)},
    {"DYNAMIC_RAS",             MPMC_DYNAMIC_RAS,           mpmc_dynamic_ras_fields,            ARRAY_SIZE(mpmc_dynamic_ras_fields)},
    {"DYNAMIC_SREX",            MPMC_DYNAMIC_SREX,          mpmc_dynamic_srex_fields,           ARRAY_SIZE(mpmc_dynamic_srex_fields)},
    {"DYNAMIC_APR",             MPMC_DYNAMIC_APR,           mpmc_dynamic_apr_fields,            ARRAY_SIZE(mpmc_dynamic_apr_fields)},
    {"DYNAMIC_DAL",             MPMC_DYNAMIC_DAL,           mpmc_dynamic_dal_fields,            ARRAY_SIZE(mpmc_dynamic_dal_fields)},
    {"DYNAMIC_WR",              MPMC_DYNAMIC_WR,            mpmc_dynamic_wr_fields,             ARRAY_SIZE(mpmc_dynamic_wr_fields)},
    {"DYNAMIC_RC",              MPMC_DYNAMIC_RC,            mpmc_dynamic_rc_fields,             ARRAY_SIZE(mpmc_dynamic_rc_fields)},
    {"DYNAMIC_RFC",             MPMC_DYNAMIC_RFC,           mpmc_dynamic_rfc_fields,            ARRAY_SIZE(mpmc_dynamic_rfc_fields)},
    {"DYNAMIC_XSR",             MPMC_DYNAMIC_XSR,           mpmc_dynamic_xsr_fields,            ARRAY_SIZE(mpmc_dynamic_xsr_fields)},
    {"DYNAMIC_RRD",             MPMC_DYNAMIC_RRD,           mpmc_dynamic_rrd_fields,            ARRAY_SIZE(mpmc_dynamic_rrd_fields)},
    {"DYNAMIC_MRD",             MPMC_DYNAMIC_MRD,           mpmc_dynamic_mrd_fields,            ARRAY_SIZE(mpmc_dynamic_mrd_fields)},
    {"STATIC_EXTENDED_WAIT",    MPMC_STATIC_EXTENDED_WAIT,  mpmc_static_extended_wait_fields,   ARRAY_SIZE(mpmc_static_extended_wait_fields)},
    {"DYNAMIC_CONFIG0",         MPMC_DYNAMIC_CONFIG0,       mpmc_dynamic_config_fields,         ARRAY_SIZE(mpmc_dynamic_config_fields)},
    {"DYNAMIC_CONFIG1",         MPMC_DYNAMIC_CONFIG1,       mpmc_dynamic_config_fields,         ARRAY_SIZE(mpmc_dynamic_config_fields)},
    {"DYNAMIC_CONFIG2",         MPMC_DYNAMIC_CONFIG2,       mpmc_dynamic_config_fields,         ARRAY_SIZE(mpmc_dynamic_config_fields)},
    {"DYNAMIC_CONFIG3",         MPMC_DYNAMIC_CONFIG3,       mpmc_dynamic_config_fields,         ARRAY_SIZE(mpmc_dynamic_config_fields)},
    {"DYNAMIC_RAS_CAS0",        MPMC_DYNAMIC_RAS_CAS0,      mpmc_dynamic_ras_cas_fields,        ARRAY_SIZE(mpmc_dynamic_ras_cas_fields)},
    {"DYNAMIC_RAS_CAS1",        MPMC_DYNAMIC_RAS_CAS1,      mpmc_dynamic_ras_cas_fields,        ARRAY_SIZE(mpmc_dynamic_ras_cas_fields)},
    {"DYNAMIC_RAS_CAS2",        MPMC_DYNAMIC_RAS_CAS2,      mpmc_dynamic_ras_cas_fields,        ARRAY_SIZE(mpmc_dynamic_ras_cas_fields)},
    {"DYNAMIC_RAS_CAS3",        MPMC_DYNAMIC_RAS_CAS3,      mpmc_dynamic_ras_cas_fields,        ARRAY_SIZE(mpmc_dynamic_ras_cas_fields)},
    {"STATIC_CONFIG0",          MPMC_STATIC_CONFIG0,        mpmc_static_config_fields,          ARRAY_SIZE(mpmc_static_config_fields)},
    {"STATIC_CONFIG1",          MPMC_STATIC_CONFIG1,        mpmc_static_config_fields,          ARRAY_SIZE(mpmc_static_config_fields)},
    {"STATIC_CONFIG2",          MPMC_STATIC_CONFIG2,        mpmc_static_config_fields,          ARRAY_SIZE(mpmc_static_config_fields)},
    {"STATIC_CONFIG3",          MPMC_STATIC_CONFIG3,        mpmc_static_config_fields,          ARRAY_SIZE(mpmc_static_config_fields)},
    {"STATIC_WAIT_WEN0",        MPMC_STATIC_WAIT_WEN0,      mpmc_static_wait_wen_fields,        ARRAY_SIZE(mpmc_static_wait_wen_fields)},
    {"STATIC_WAIT_WEN1",        MPMC_STATIC_WAIT_WEN1,      mpmc_static_wait_wen_fields,        ARRAY_SIZE(mpmc_static_wait_wen_fields)},
    {"STATIC_WAIT_WEN2",        MPMC_STATIC_WAIT_WEN2,      mpmc_static_wait_wen_fields,        ARRAY_SIZE(mpmc_static_wait_wen_fields)},
    {"STATIC_WAIT_WEN3",        MPMC_STATIC_WAIT_WEN3,      mpmc_static_wait_wen_fields,        ARRAY_SIZE(mpmc_static_wait_wen_fields)},
    {"STATIC_WAIT_OEN0",        MPMC_STATIC_WAIT_OEN0,      mpmc_static_wait_oen_fields,        ARRAY_SIZE(mpmc_static_wait_oen_fields)},
    {"STATIC_WAIT_OEN1",        MPMC_STATIC_WAIT_OEN1,      mpmc_static_wait_oen_fields,        ARRAY_SIZE(mpmc_static_wait_oen_fields)},
    {"STATIC_WAIT_OEN2",        MPMC_STATIC_WAIT_OEN2,      mpmc_static_wait_oen_fields,        ARRAY_SIZE(mpmc_static_wait_oen_fields)},
    {"STATIC_WAIT_OEN3",        MPMC_STATIC_WAIT_OEN3,      mpmc_static_wait_oen_fields,        ARRAY_SIZE(mpmc_static_wait_oen_fields)},
    {"STATIC_WAIT_RD0",         MPMC_STATIC_WAIT_RD0,       mpmc_static_wait_rd_fields,         ARRAY_SIZE(mpmc_static_wait_rd_fields)},
    {"STATIC_WAIT_RD1",         MPMC_STATIC_WAIT_RD1,       mpmc_static_wait_rd_fields,         ARRAY_SIZE(mpmc_static_wait_rd_fields)},
    {"STATIC_WAIT_RD2",         MPMC_STATIC_WAIT_RD2,       mpmc_static_wait_rd_fields,         ARRAY_SIZE(mpmc_static_wait_rd_fields)},
    {"STATIC_WAIT_RD3",         MPMC_STATIC_WAIT_RD3,       mpmc_static_wait_rd_fields,         ARRAY_SIZE(mpmc_static_wait_rd_fields)},
    {"STATIC_WAIT_PAGE0",       MPMC_STATIC_WAIT_PAGE0,     mpmc_static_wait_page_fields,       ARRAY_SIZE(mpmc_static_wait_page_fields)},
    {"STATIC_WAIT_PAGE1",       MPMC_STATIC_WAIT_PAGE1,     mpmc_static_wait_page_fields,       ARRAY_SIZE(mpmc_static_wait_page_fields)},
    {"STATIC_WAIT_PAGE2",       MPMC_STATIC_WAIT_PAGE2,     mpmc_static_wait_page_fields,       ARRAY_SIZE(mpmc_static_wait_page_fields)},
    {"STATIC_WAIT_PAGE3",       MPMC_STATIC_WAIT_PAGE3,     mpmc_static_wait_page_fields,       ARRAY_SIZE(mpmc_static_wait_page_fields)},
    {"STATIC_WAIT_WR0",         MPMC_STATIC_WAIT_WR0,       mpmc_static_wait_wr_fields,         ARRAY_SIZE(mpmc_static_wait_wr_fields)},
    {"STATIC_WAIT_WR1",         MPMC_STATIC_WAIT_WR1,       mpmc_static_wait_wr_fields,         ARRAY_SIZE(mpmc_static_wait_wr_fields)},
    {"STATIC_WAIT_WR2",         MPMC_STATIC_WAIT_WR2,       mpmc_static_wait_wr_fields,         ARRAY_SIZE(mpmc_static_wait_wr_fields)},
    {"STATIC_WAIT_WR3",         MPMC_STATIC_WAIT_WR3,       mpmc_static_wait_wr_fields,         ARRAY_SIZE(mpmc_static_wait_wr_fields)},
    {"STATIC_WAIT_TURN0",       MPMC_STATIC_WAIT_TURN0,     mpmc_static_wait_turn_fields,       ARRAY_SIZE(mpmc_static_wait_turn_fields)},
    {"STATIC_WAIT_TURN1",       MPMC_STATIC_WAIT_TURN1,     mpmc_static_wait_turn_fields,       ARRAY_SIZE(mpmc_static_wait_turn_fields)},
    {"STATIC_WAIT_TURN2",       MPMC_STATIC_WAIT_TURN2,     mpmc_static_wait_turn_fields,       ARRAY_SIZE(mpmc_static_wait_turn_fields)},
    {"STATIC_WAIT_TURN3",       MPMC_STATIC_WAIT_TURN3,     mpmc_static_wait_turn_fields,       ARRAY_SIZE(mpmc_static_wait_turn_fields)},
    {"ITCR",                    MPMC_ITCR,                  mpmc_itcr_fields,                   ARRAY_SIZE(mpmc_itcr_fields)},
    {"ITIP",                    MPMC_ITIP,                  mpmc_itip_fields,                   ARRAY_SIZE(mpmc_itip_fields)},
    {"ITOP",                    MPMC_ITOP,                  mpmc_itop_fields,                   ARRAY_SIZE(mpmc_itop_fields)},
    {"PERIPH_ID4",              MPMC_PERIPH_ID4,            mpmc_periph_id4_fields,             ARRAY_SIZE(mpmc_periph_id4_fields)},
    {"PERIPH_ID5",              MPMC_PERIPH_ID5,            NULL,                               0},
    {"PERIPH_ID6",              MPMC_PERIPH_ID6,            NULL,                               0},
    {"PERIPH_ID7",              MPMC_PERIPH_ID7,            NULL,                               0},
    {"PERIPH_ID0",              MPMC_PERIPH_ID0,            mpmc_periph_id0_fields,             ARRAY_SIZE(mpmc_periph_id0_fields)},
    {"PERIPH_ID1",              MPMC_PERIPH_ID1,            mpmc_periph_id1_fields,             ARRAY_SIZE(mpmc_periph_id1_fields)},
    {"PERIPH_ID2",              MPMC_PERIPH_ID2,            mpmc_periph_id2_fields,             ARRAY_SIZE(mpmc_periph_id2_fields)},
    {"PERIPH_ID3",              MPMC_PERIPH_ID3,            mpmc_periph_id3_fields,             ARRAY_SIZE(mpmc_periph_id3_fields)},
    {"PCELL_ID0",               MPMC_PCELL_ID0,             NULL,                               0},
    {"PCELL_ID1",               MPMC_PCELL_ID1,             NULL,                               0},
    {"PCELL_ID2",               MPMC_PCELL_ID2,             NULL,                               0},
    {"PCELL_ID3",               MPMC_PCELL_ID3,             NULL,                               0},
};

const DebugRegs pl172_mpmc_debug_regs = {
    .regs = mpmc_regs,
    .count = ARRAY_SIZE(mpmc_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
