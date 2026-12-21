#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField ebu_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField ebu_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue ebu_ebu_con_arbmode_values[] = {
    {"DISABLED",        EBU_CON_ARBMODE_DISABLED},
    {"EXTERNAL_MASTER", EBU_CON_ARBMODE_EXTERNAL_MASTER},
    {"EXTERNAL_SLAVE",  EBU_CON_ARBMODE_EXTERNAL_SLAVE},
    {"SOLE_MASTER",     EBU_CON_ARBMODE_SOLE_MASTER},
};

static const DebugRegValue ebu_ebu_con_busclk_values[] = {
    {"LMB",         EBU_CON_BUSCLK_LMB},
    {"LMB_DIV2",    EBU_CON_BUSCLK_LMB_DIV2},
    {"LMB_DIV4",    EBU_CON_BUSCLK_LMB_DIV4},
};

static const DebugRegField ebu_con_fields[] = {
    {"EXTRECON",    EBU_CON_EXTRECON,   EBU_CON_EXTRECON_SHIFT, NULL,                       0},
    {"EXTSVM",      EBU_CON_EXTSVM,     EBU_CON_EXTSVM_SHIFT,   NULL,                       0},
    {"EXTACC",      EBU_CON_EXTACC,     EBU_CON_EXTACC_SHIFT,   NULL,                       0},
    {"EXTLOCK",     EBU_CON_EXTLOCK,    EBU_CON_EXTLOCK_SHIFT,  NULL,                       0},
    {"ARBSYNC",     EBU_CON_ARBSYNC,    EBU_CON_ARBSYNC_SHIFT,  NULL,                       0},
    {"ARBMODE",     EBU_CON_ARBMODE,    EBU_CON_ARBMODE_SHIFT,  ebu_ebu_con_arbmode_values, ARRAY_SIZE(ebu_ebu_con_arbmode_values)},
    {"TOUTC",       EBU_CON_TOUTC,      EBU_CON_TOUTC_SHIFT,    NULL,                       0},
    {"GLOBALCS",    EBU_CON_GLOBALCS,   EBU_CON_GLOBALCS_SHIFT, NULL,                       0},
    {"BUSCLK",      EBU_CON_BUSCLK,     EBU_CON_BUSCLK_SHIFT,   ebu_ebu_con_busclk_values,  ARRAY_SIZE(ebu_ebu_con_busclk_values)},
    {"SDCMSEL",     EBU_CON_SDCMSEL,    EBU_CON_SDCMSEL_SHIFT,  NULL,                       0},
    {"CS0FAM",      EBU_CON_CS0FAM,     EBU_CON_CS0FAM_SHIFT,   NULL,                       0},
    {"EMUFAM",      EBU_CON_EMUFAM,     EBU_CON_EMUFAM_SHIFT,   NULL,                       0},
    {"BFSSS",       EBU_CON_BFSSS,      EBU_CON_BFSSS_SHIFT,    NULL,                       0},
};

static const DebugRegValue ebu_ebu_bfcon_fetblen0_values[] = {
    {"1",   EBU_BFCON_FETBLEN0_1},
    {"2",   EBU_BFCON_FETBLEN0_2},
    {"4",   EBU_BFCON_FETBLEN0_4},
    {"8",   EBU_BFCON_FETBLEN0_8},
};

static const DebugRegValue ebu_ebu_bfcon_extclock_values[] = {
    {"LMB",         EBU_BFCON_EXTCLOCK_LMB},
    {"LMB_DIV2",    EBU_BFCON_EXTCLOCK_LMB_DIV2},
    {"LMB_DIV3",    EBU_BFCON_EXTCLOCK_LMB_DIV3},
    {"LMB_DIV4",    EBU_BFCON_EXTCLOCK_LMB_DIV4},
};

static const DebugRegValue ebu_ebu_bfcon_fetblen1_values[] = {
    {"1",   EBU_BFCON_FETBLEN1_1},
    {"2",   EBU_BFCON_FETBLEN1_2},
    {"4",   EBU_BFCON_FETBLEN1_4},
    {"8",   EBU_BFCON_FETBLEN1_8},
};

static const DebugRegField ebu_bfcon_fields[] = {
    {"FETBLEN0",    EBU_BFCON_FETBLEN0,     EBU_BFCON_FETBLEN0_SHIFT,   ebu_ebu_bfcon_fetblen0_values,  ARRAY_SIZE(ebu_ebu_bfcon_fetblen0_values)},
    {"FBBMSEL0",    EBU_BFCON_FBBMSEL0,     EBU_BFCON_FBBMSEL0_SHIFT,   NULL,                           0},
    {"WAITFUNC0",   EBU_BFCON_WAITFUNC0,    EBU_BFCON_WAITFUNC0_SHIFT,  NULL,                           0},
    {"EXTCLOCK",    EBU_BFCON_EXTCLOCK,     EBU_BFCON_EXTCLOCK_SHIFT,   ebu_ebu_bfcon_extclock_values,  ARRAY_SIZE(ebu_ebu_bfcon_extclock_values)},
    {"BFCMSEL",     EBU_BFCON_BFCMSEL,      EBU_BFCON_BFCMSEL_SHIFT,    NULL,                           0},
    {"EBSE0",       EBU_BFCON_EBSE0,        EBU_BFCON_EBSE0_SHIFT,      NULL,                           0},
    {"DBA0",        EBU_BFCON_DBA0,         EBU_BFCON_DBA0_SHIFT,       NULL,                           0},
    {"FDBKEN",      EBU_BFCON_FDBKEN,       EBU_BFCON_FDBKEN_SHIFT,     NULL,                           0},
    {"DTALTNCY",    EBU_BFCON_DTALTNCY,     EBU_BFCON_DTALTNCY_SHIFT,   NULL,                           0},
    {"FETBLEN1",    EBU_BFCON_FETBLEN1,     EBU_BFCON_FETBLEN1_SHIFT,   ebu_ebu_bfcon_fetblen1_values,  ARRAY_SIZE(ebu_ebu_bfcon_fetblen1_values)},
    {"FBBMSEL1",    EBU_BFCON_FBBMSEL1,     EBU_BFCON_FBBMSEL1_SHIFT,   NULL,                           0},
    {"WAITFUNC1",   EBU_BFCON_WAITFUNC1,    EBU_BFCON_WAITFUNC1_SHIFT,  NULL,                           0},
    {"EBSE1",       EBU_BFCON_EBSE1,        EBU_BFCON_EBSE1_SHIFT,      NULL,                           0},
    {"DBA1",        EBU_BFCON_DBA1,         EBU_BFCON_DBA1_SHIFT,       NULL,                           0},
};

static const DebugRegField ebu_sdrmref_fields[] = {
    {"REFRESHC",    EBU_SDRMREF_REFRESHC,   EBU_SDRMREF_REFRESHC_SHIFT,     NULL,   0},
    {"REFRESHR",    EBU_SDRMREF_REFRESHR,   EBU_SDRMREF_REFRESHR_SHIFT,     NULL,   0},
    {"SELFREXST",   EBU_SDRMREF_SELFREXST,  EBU_SDRMREF_SELFREXST_SHIFT,    NULL,   0},
    {"SELFREX",     EBU_SDRMREF_SELFREX,    EBU_SDRMREF_SELFREX_SHIFT,      NULL,   0},
    {"SELFRENST",   EBU_SDRMREF_SELFRENST,  EBU_SDRMREF_SELFRENST_SHIFT,    NULL,   0},
    {"SELFREN",     EBU_SDRMREF_SELFREN,    EBU_SDRMREF_SELFREN_SHIFT,      NULL,   0},
    {"AUTOSELFR",   EBU_SDRMREF_AUTOSELFR,  EBU_SDRMREF_AUTOSELFR_SHIFT,    NULL,   0},
};

static const DebugRegValue ebu_ebu_sdrmcon_pagem_values[] = {
    {"ALWAYS_MISS", EBU_SDRMCON_PAGEM_ALWAYS_MISS},
    {"BITS_26_9",   EBU_SDRMCON_PAGEM_BITS_26_9},
    {"BITS_26_10",  EBU_SDRMCON_PAGEM_BITS_26_10},
    {"BITS_26_11",  EBU_SDRMCON_PAGEM_BITS_26_11},
    {"BITS_26_12",  EBU_SDRMCON_PAGEM_BITS_26_12},
    {"BITS_26_13",  EBU_SDRMCON_PAGEM_BITS_26_13},
};

static const DebugRegValue ebu_ebu_sdrmcon_bankm_values[] = {
    {"ALWAYS_MISS", EBU_SDRMCON_BANKM_ALWAYS_MISS},
    {"BITS_26_20",  EBU_SDRMCON_BANKM_BITS_26_20},
    {"BITS_26_21",  EBU_SDRMCON_BANKM_BITS_26_21},
    {"BITS_26_22",  EBU_SDRMCON_BANKM_BITS_26_22},
    {"BITS_26_23",  EBU_SDRMCON_BANKM_BITS_26_23},
    {"BITS_26_24",  EBU_SDRMCON_BANKM_BITS_26_24},
    {"BITS_26_25",  EBU_SDRMCON_BANKM_BITS_26_25},
    {"BIT_26",      EBU_SDRMCON_BANKM_BIT_26},
};

static const DebugRegField ebu_sdrmcon_fields[] = {
    {"CRAS",    EBU_SDRMCON_CRAS,   EBU_SDRMCON_CRAS_SHIFT,     NULL,                           0},
    {"CRFSH",   EBU_SDRMCON_CRFSH,  EBU_SDRMCON_CRFSH_SHIFT,    NULL,                           0},
    {"CRSC",    EBU_SDRMCON_CRSC,   EBU_SDRMCON_CRSC_SHIFT,     NULL,                           0},
    {"CRP",     EBU_SDRMCON_CRP,    EBU_SDRMCON_CRP_SHIFT,      NULL,                           0},
    {"AWIDTH",  EBU_SDRMCON_AWIDTH, EBU_SDRMCON_AWIDTH_SHIFT,   NULL,                           0},
    {"CRCD",    EBU_SDRMCON_CRCD,   EBU_SDRMCON_CRCD_SHIFT,     NULL,                           0},
    {"CRC",     EBU_SDRMCON_CRC,    EBU_SDRMCON_CRC_SHIFT,      NULL,                           0},
    {"PAGEM",   EBU_SDRMCON_PAGEM,  EBU_SDRMCON_PAGEM_SHIFT,    ebu_ebu_sdrmcon_pagem_values,   ARRAY_SIZE(ebu_ebu_sdrmcon_pagem_values)},
    {"BANKM",   EBU_SDRMCON_BANKM,  EBU_SDRMCON_BANKM_SHIFT,    ebu_ebu_sdrmcon_bankm_values,   ARRAY_SIZE(ebu_ebu_sdrmcon_bankm_values)},
    {"CRCE",    EBU_SDRMCON_CRCE,   EBU_SDRMCON_CRCE_SHIFT,     NULL,                           0},
};

static const DebugRegValue ebu_ebu_sdrmod_burstl_values[] = {
    {"1",   EBU_SDRMOD_BURSTL_1},
    {"8",   EBU_SDRMOD_BURSTL_8},
};

static const DebugRegValue ebu_ebu_sdrmod_caslat_values[] = {
    {"1",   EBU_SDRMOD_CASLAT_1},
    {"2",   EBU_SDRMOD_CASLAT_2},
    {"3",   EBU_SDRMOD_CASLAT_3},
};

static const DebugRegField ebu_sdrmod_fields[] = {
    {"BURSTL",  EBU_SDRMOD_BURSTL,  EBU_SDRMOD_BURSTL_SHIFT,    ebu_ebu_sdrmod_burstl_values,   ARRAY_SIZE(ebu_ebu_sdrmod_burstl_values)},
    {"BTYP",    EBU_SDRMOD_BTYP,    EBU_SDRMOD_BTYP_SHIFT,      NULL,                           0},
    {"CASLAT",  EBU_SDRMOD_CASLAT,  EBU_SDRMOD_CASLAT_SHIFT,    ebu_ebu_sdrmod_caslat_values,   ARRAY_SIZE(ebu_ebu_sdrmod_caslat_values)},
    {"OPMODE",  EBU_SDRMOD_OPMODE,  EBU_SDRMOD_OPMODE_SHIFT,    NULL,                           0},
};

static const DebugRegField ebu_sdrstat_fields[] = {
    {"REFERR",      EBU_SDRSTAT_REFERR,     EBU_SDRSTAT_REFERR_SHIFT,       NULL,   0},
    {"SDRM_BUSY",   EBU_SDRSTAT_SDRM_BUSY,  EBU_SDRSTAT_SDRM_BUSY_SHIFT,    NULL,   0},
    {"UNK8",        EBU_SDRSTAT_UNK8,       EBU_SDRSTAT_UNK8_SHIFT,         NULL,   0},
};

static const DebugRegField ebu_addrsel_fields[] = {
    {"REGENAB", EBU_ADDRSEL_REGENAB,    EBU_ADDRSEL_REGENAB_SHIFT,  NULL,   0},
    {"ALTENAB", EBU_ADDRSEL_ALTENAB,    EBU_ADDRSEL_ALTENAB_SHIFT,  NULL,   0},
    {"MASK",    EBU_ADDRSEL_MASK,       EBU_ADDRSEL_MASK_SHIFT,     NULL,   0},
    {"ALTSEG",  EBU_ADDRSEL_ALTSEG,     EBU_ADDRSEL_ALTSEG_SHIFT,   NULL,   0},
    {"BASE",    EBU_ADDRSEL_BASE,       EBU_ADDRSEL_BASE_SHIFT,     NULL,   0},
};

static const DebugRegValue ebu_ebu_buscon_ctype_values[] = {
    {"NON_MULTIPLEXED",         EBU_BUSCON_CTYPE_NON_MULTIPLEXED},
    {"MULTIPLEXED",             EBU_BUSCON_CTYPE_MULTIPLEXED},
    {"TWIN_16BIT_MULTIPLEXED",  EBU_BUSCON_CTYPE_TWIN_16BIT_MULTIPLEXED},
};

static const DebugRegValue ebu_ebu_buscon_cmult_values[] = {
    {"1",   EBU_BUSCON_CMULT_1},
    {"4",   EBU_BUSCON_CMULT_4},
    {"8",   EBU_BUSCON_CMULT_8},
    {"16",  EBU_BUSCON_CMULT_16},
    {"32",  EBU_BUSCON_CMULT_32},
};

static const DebugRegValue ebu_ebu_buscon_bcgen_values[] = {
    {"CS",              EBU_BUSCON_BCGEN_CS},
    {"CONTROL",         EBU_BUSCON_BCGEN_CONTROL},
    {"WRITE_ENABLE",    EBU_BUSCON_BCGEN_WRITE_ENABLE},
    {"DQM",             EBU_BUSCON_BCGEN_DQM},
};

static const DebugRegValue ebu_ebu_buscon_portw_values[] = {
    {"16BIT",   EBU_BUSCON_PORTW_16BIT},
    {"32BIT",   EBU_BUSCON_PORTW_32BIT},
};

static const DebugRegValue ebu_ebu_buscon_wait_values[] = {
    {"OFF",     EBU_BUSCON_WAIT_OFF},
    {"ASYNC",   EBU_BUSCON_WAIT_ASYNC},
    {"SYNC",    EBU_BUSCON_WAIT_SYNC},
};

static const DebugRegValue ebu_ebu_buscon_xcmddelay_values[] = {
    {"OFF",     EBU_BUSCON_XCMDDELAY_OFF},
    {"ASYNC",   EBU_BUSCON_XCMDDELAY_ASYNC},
    {"SYNC",    EBU_BUSCON_XCMDDELAY_SYNC},
};

static const DebugRegValue ebu_ebu_buscon_agen_values[] = {
    {"ASYNC_DEMULTIPLEXED", EBU_BUSCON_AGEN_ASYNC_DEMULTIPLEXED},
    {"ASYNC_MULTIPLEXED",   EBU_BUSCON_AGEN_ASYNC_MULTIPLEXED},
    {"BURST_FLASH_0",       EBU_BUSCON_AGEN_BURST_FLASH_0},
    {"SDRAM_0",             EBU_BUSCON_AGEN_SDRAM_0},
    {"SDRAM_1",             EBU_BUSCON_AGEN_SDRAM_1},
    {"BURST_FLASH_1",       EBU_BUSCON_AGEN_BURST_FLASH_1},
};

static const DebugRegField ebu_buscon_fields[] = {
    {"MULTMAP",     EBU_BUSCON_MULTMAP,     EBU_BUSCON_MULTMAP_SHIFT,   NULL,                               0},
    {"UNK7",        EBU_BUSCON_UNK7,        EBU_BUSCON_UNK7_SHIFT,      NULL,                               0},
    {"WPRE",        EBU_BUSCON_WPRE,        EBU_BUSCON_WPRE_SHIFT,      NULL,                               0},
    {"AALIGN",      EBU_BUSCON_AALIGN,      EBU_BUSCON_AALIGN_SHIFT,    NULL,                               0},
    {"CTYPE",       EBU_BUSCON_CTYPE,       EBU_BUSCON_CTYPE_SHIFT,     ebu_ebu_buscon_ctype_values,        ARRAY_SIZE(ebu_ebu_buscon_ctype_values)},
    {"CMULT",       EBU_BUSCON_CMULT,       EBU_BUSCON_CMULT_SHIFT,     ebu_ebu_buscon_cmult_values,        ARRAY_SIZE(ebu_ebu_buscon_cmult_values)},
    {"ENDIAN",      EBU_BUSCON_ENDIAN,      EBU_BUSCON_ENDIAN_SHIFT,    NULL,                               0},
    {"DLOAD",       EBU_BUSCON_DLOAD,       EBU_BUSCON_DLOAD_SHIFT,     NULL,                               0},
    {"PRE",         EBU_BUSCON_PRE,         EBU_BUSCON_PRE_SHIFT,       NULL,                               0},
    {"WAITINV",     EBU_BUSCON_WAITINV,     EBU_BUSCON_WAITINV_SHIFT,   NULL,                               0},
    {"BCGEN",       EBU_BUSCON_BCGEN,       EBU_BUSCON_BCGEN_SHIFT,     ebu_ebu_buscon_bcgen_values,        ARRAY_SIZE(ebu_ebu_buscon_bcgen_values)},
    {"PORTW",       EBU_BUSCON_PORTW,       EBU_BUSCON_PORTW_SHIFT,     ebu_ebu_buscon_portw_values,        ARRAY_SIZE(ebu_ebu_buscon_portw_values)},
    {"WAIT",        EBU_BUSCON_WAIT,        EBU_BUSCON_WAIT_SHIFT,      ebu_ebu_buscon_wait_values,         ARRAY_SIZE(ebu_ebu_buscon_wait_values)},
    {"XCMDDELAY",   EBU_BUSCON_XCMDDELAY,   EBU_BUSCON_XCMDDELAY_SHIFT, ebu_ebu_buscon_xcmddelay_values,    ARRAY_SIZE(ebu_ebu_buscon_xcmddelay_values)},
    {"AGEN",        EBU_BUSCON_AGEN,        EBU_BUSCON_AGEN_SHIFT,      ebu_ebu_buscon_agen_values,         ARRAY_SIZE(ebu_ebu_buscon_agen_values)},
    {"WRITE",       EBU_BUSCON_WRITE,       EBU_BUSCON_WRITE_SHIFT,     NULL,                               0},
};

static const DebugRegField ebu_busap_fields[] = {
    {"DTACS",       EBU_BUSAP_DTACS,    EBU_BUSAP_DTACS_SHIFT,      NULL,   0},
    {"DTARDWR",     EBU_BUSAP_DTARDWR,  EBU_BUSAP_DTARDWR_SHIFT,    NULL,   0},
    {"WRRECOVC",    EBU_BUSAP_WRRECOVC, EBU_BUSAP_WRRECOVC_SHIFT,   NULL,   0},
    {"RDRECOVC",    EBU_BUSAP_RDRECOVC, EBU_BUSAP_RDRECOVC_SHIFT,   NULL,   0},
    {"DATAC",       EBU_BUSAP_DATAC,    EBU_BUSAP_DATAC_SHIFT,      NULL,   0},
    {"BURSTC",      EBU_BUSAP_BURSTC,   EBU_BUSAP_BURSTC_SHIFT,     NULL,   0},
    {"WAITWRC",     EBU_BUSAP_WAITWRC,  EBU_BUSAP_WAITWRC_SHIFT,    NULL,   0},
    {"WAITRDC",     EBU_BUSAP_WAITRDC,  EBU_BUSAP_WAITRDC_SHIFT,    NULL,   0},
    {"CMDDELAY",    EBU_BUSAP_CMDDELAY, EBU_BUSAP_CMDDELAY_SHIFT,   NULL,   0},
    {"AHOLDC",      EBU_BUSAP_AHOLDC,   EBU_BUSAP_AHOLDC_SHIFT,     NULL,   0},
    {"ADDRC",       EBU_BUSAP_ADDRC,    EBU_BUSAP_ADDRC_SHIFT,      NULL,   0},
};

static const DebugRegField ebu_emuas_fields[] = {
    {"REGENAB", EBU_EMUAS_REGENAB,  EBU_EMUAS_REGENAB_SHIFT,    NULL,   0},
    {"ALTENAB", EBU_EMUAS_ALTENAB,  EBU_EMUAS_ALTENAB_SHIFT,    NULL,   0},
    {"MASK",    EBU_EMUAS_MASK,     EBU_EMUAS_MASK_SHIFT,       NULL,   0},
    {"ALTSEG",  EBU_EMUAS_ALTSEG,   EBU_EMUAS_ALTSEG_SHIFT,     NULL,   0},
    {"BASE",    EBU_EMUAS_BASE,     EBU_EMUAS_BASE_SHIFT,       NULL,   0},
};

static const DebugRegValue ebu_ebu_emubc_ctype_values[] = {
    {"NON_MULTIPLEXED",         EBU_EMUBC_CTYPE_NON_MULTIPLEXED},
    {"MULTIPLEXED",             EBU_EMUBC_CTYPE_MULTIPLEXED},
    {"TWIN_16BIT_MULTIPLEXED",  EBU_EMUBC_CTYPE_TWIN_16BIT_MULTIPLEXED},
};

static const DebugRegValue ebu_ebu_emubc_cmult_values[] = {
    {"1",   EBU_EMUBC_CMULT_1},
    {"4",   EBU_EMUBC_CMULT_4},
    {"8",   EBU_EMUBC_CMULT_8},
    {"16",  EBU_EMUBC_CMULT_16},
    {"32",  EBU_EMUBC_CMULT_32},
};

static const DebugRegValue ebu_ebu_emubc_bcgen_values[] = {
    {"CS",              EBU_EMUBC_BCGEN_CS},
    {"CONTROL",         EBU_EMUBC_BCGEN_CONTROL},
    {"WRITE_ENABLE",    EBU_EMUBC_BCGEN_WRITE_ENABLE},
    {"DQM",             EBU_EMUBC_BCGEN_DQM},
};

static const DebugRegValue ebu_ebu_emubc_portw_values[] = {
    {"16BIT",   EBU_EMUBC_PORTW_16BIT},
    {"32BIT",   EBU_EMUBC_PORTW_32BIT},
};

static const DebugRegValue ebu_ebu_emubc_wait_values[] = {
    {"OFF",     EBU_EMUBC_WAIT_OFF},
    {"ASYNC",   EBU_EMUBC_WAIT_ASYNC},
    {"SYNC",    EBU_EMUBC_WAIT_SYNC},
};

static const DebugRegValue ebu_ebu_emubc_xcmddelay_values[] = {
    {"OFF",     EBU_EMUBC_XCMDDELAY_OFF},
    {"ASYNC",   EBU_EMUBC_XCMDDELAY_ASYNC},
    {"SYNC",    EBU_EMUBC_XCMDDELAY_SYNC},
};

static const DebugRegValue ebu_ebu_emubc_agen_values[] = {
    {"ASYNC_DEMULTIPLEXED", EBU_EMUBC_AGEN_ASYNC_DEMULTIPLEXED},
    {"ASYNC_MULTIPLEXED",   EBU_EMUBC_AGEN_ASYNC_MULTIPLEXED},
    {"BURST_FLASH_0",       EBU_EMUBC_AGEN_BURST_FLASH_0},
    {"SDRAM_0",             EBU_EMUBC_AGEN_SDRAM_0},
    {"SDRAM_1",             EBU_EMUBC_AGEN_SDRAM_1},
    {"BURST_FLASH_1",       EBU_EMUBC_AGEN_BURST_FLASH_1},
};

static const DebugRegField ebu_emubc_fields[] = {
    {"MULTMAP",     EBU_EMUBC_MULTMAP,      EBU_EMUBC_MULTMAP_SHIFT,    NULL,                           0},
    {"UNK7",        EBU_EMUBC_UNK7,         EBU_EMUBC_UNK7_SHIFT,       NULL,                           0},
    {"WPRE",        EBU_EMUBC_WPRE,         EBU_EMUBC_WPRE_SHIFT,       NULL,                           0},
    {"AALIGN",      EBU_EMUBC_AALIGN,       EBU_EMUBC_AALIGN_SHIFT,     NULL,                           0},
    {"CTYPE",       EBU_EMUBC_CTYPE,        EBU_EMUBC_CTYPE_SHIFT,      ebu_ebu_emubc_ctype_values,     ARRAY_SIZE(ebu_ebu_emubc_ctype_values)},
    {"CMULT",       EBU_EMUBC_CMULT,        EBU_EMUBC_CMULT_SHIFT,      ebu_ebu_emubc_cmult_values,     ARRAY_SIZE(ebu_ebu_emubc_cmult_values)},
    {"ENDIAN",      EBU_EMUBC_ENDIAN,       EBU_EMUBC_ENDIAN_SHIFT,     NULL,                           0},
    {"DLOAD",       EBU_EMUBC_DLOAD,        EBU_EMUBC_DLOAD_SHIFT,      NULL,                           0},
    {"PRE",         EBU_EMUBC_PRE,          EBU_EMUBC_PRE_SHIFT,        NULL,                           0},
    {"WAITINV",     EBU_EMUBC_WAITINV,      EBU_EMUBC_WAITINV_SHIFT,    NULL,                           0},
    {"BCGEN",       EBU_EMUBC_BCGEN,        EBU_EMUBC_BCGEN_SHIFT,      ebu_ebu_emubc_bcgen_values,     ARRAY_SIZE(ebu_ebu_emubc_bcgen_values)},
    {"PORTW",       EBU_EMUBC_PORTW,        EBU_EMUBC_PORTW_SHIFT,      ebu_ebu_emubc_portw_values,     ARRAY_SIZE(ebu_ebu_emubc_portw_values)},
    {"WAIT",        EBU_EMUBC_WAIT,         EBU_EMUBC_WAIT_SHIFT,       ebu_ebu_emubc_wait_values,      ARRAY_SIZE(ebu_ebu_emubc_wait_values)},
    {"XCMDDELAY",   EBU_EMUBC_XCMDDELAY,    EBU_EMUBC_XCMDDELAY_SHIFT,  ebu_ebu_emubc_xcmddelay_values, ARRAY_SIZE(ebu_ebu_emubc_xcmddelay_values)},
    {"AGEN",        EBU_EMUBC_AGEN,         EBU_EMUBC_AGEN_SHIFT,       ebu_ebu_emubc_agen_values,      ARRAY_SIZE(ebu_ebu_emubc_agen_values)},
    {"WRITE",       EBU_EMUBC_WRITE,        EBU_EMUBC_WRITE_SHIFT,      NULL,                           0},
};

static const DebugRegField ebu_emubap_fields[] = {
    {"DTACS",       EBU_EMUBAP_DTACS,       EBU_EMUBAP_DTACS_SHIFT,     NULL,   0},
    {"DTARDWR",     EBU_EMUBAP_DTARDWR,     EBU_EMUBAP_DTARDWR_SHIFT,   NULL,   0},
    {"WRRECOVC",    EBU_EMUBAP_WRRECOVC,    EBU_EMUBAP_WRRECOVC_SHIFT,  NULL,   0},
    {"RDRECOVC",    EBU_EMUBAP_RDRECOVC,    EBU_EMUBAP_RDRECOVC_SHIFT,  NULL,   0},
    {"DATAC",       EBU_EMUBAP_DATAC,       EBU_EMUBAP_DATAC_SHIFT,     NULL,   0},
    {"BURSTC",      EBU_EMUBAP_BURSTC,      EBU_EMUBAP_BURSTC_SHIFT,    NULL,   0},
    {"WAITWRC",     EBU_EMUBAP_WAITWRC,     EBU_EMUBAP_WAITWRC_SHIFT,   NULL,   0},
    {"WAITRDC",     EBU_EMUBAP_WAITRDC,     EBU_EMUBAP_WAITRDC_SHIFT,   NULL,   0},
    {"CMDDELAY",    EBU_EMUBAP_CMDDELAY,    EBU_EMUBAP_CMDDELAY_SHIFT,  NULL,   0},
    {"AHOLDC",      EBU_EMUBAP_AHOLDC,      EBU_EMUBAP_AHOLDC_SHIFT,    NULL,   0},
    {"ADDRC",       EBU_EMUBAP_ADDRC,       EBU_EMUBAP_ADDRC_SHIFT,     NULL,   0},
};

static const DebugRegField ebu_emuovl_fields[] = {
    {"OVERLAY", EBU_EMUOVL_OVERLAY, EBU_EMUOVL_OVERLAY_SHIFT,   NULL,   0},
};

static const DebugReg ebu_regs[] = {
    {"CLC",         EBU_CLC,        ebu_clc_fields,     ARRAY_SIZE(ebu_clc_fields)},
    {"ID",          EBU_ID,         ebu_id_fields,      ARRAY_SIZE(ebu_id_fields)},
    {"CON",         EBU_CON,        ebu_con_fields,     ARRAY_SIZE(ebu_con_fields)},
    {"BFCON",       EBU_BFCON,      ebu_bfcon_fields,   ARRAY_SIZE(ebu_bfcon_fields)},
    {"SDRMREF0",    EBU_SDRMREF0,   ebu_sdrmref_fields, ARRAY_SIZE(ebu_sdrmref_fields)},
    {"SDRMREF1",    EBU_SDRMREF1,   ebu_sdrmref_fields, ARRAY_SIZE(ebu_sdrmref_fields)},
    {"SDRMCON0",    EBU_SDRMCON0,   ebu_sdrmcon_fields, ARRAY_SIZE(ebu_sdrmcon_fields)},
    {"SDRMCON1",    EBU_SDRMCON1,   ebu_sdrmcon_fields, ARRAY_SIZE(ebu_sdrmcon_fields)},
    {"SDRMOD0",     EBU_SDRMOD0,    ebu_sdrmod_fields,  ARRAY_SIZE(ebu_sdrmod_fields)},
    {"SDRMOD1",     EBU_SDRMOD1,    ebu_sdrmod_fields,  ARRAY_SIZE(ebu_sdrmod_fields)},
    {"SDRSTAT0",    EBU_SDRSTAT0,   ebu_sdrstat_fields, ARRAY_SIZE(ebu_sdrstat_fields)},
    {"SDRSTAT1",    EBU_SDRSTAT1,   ebu_sdrstat_fields, ARRAY_SIZE(ebu_sdrstat_fields)},
    {"ADDRSEL0",    EBU_ADDRSEL0,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL1",    EBU_ADDRSEL1,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL2",    EBU_ADDRSEL2,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL3",    EBU_ADDRSEL3,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL4",    EBU_ADDRSEL4,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL5",    EBU_ADDRSEL5,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"ADDRSEL6",    EBU_ADDRSEL6,   ebu_addrsel_fields, ARRAY_SIZE(ebu_addrsel_fields)},
    {"BUSCON0",     EBU_BUSCON0,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON1",     EBU_BUSCON1,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON2",     EBU_BUSCON2,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON3",     EBU_BUSCON3,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON4",     EBU_BUSCON4,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON5",     EBU_BUSCON5,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSCON6",     EBU_BUSCON6,    ebu_buscon_fields,  ARRAY_SIZE(ebu_buscon_fields)},
    {"BUSAP0",      EBU_BUSAP0,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP1",      EBU_BUSAP1,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP2",      EBU_BUSAP2,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP3",      EBU_BUSAP3,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP4",      EBU_BUSAP4,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP5",      EBU_BUSAP5,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"BUSAP6",      EBU_BUSAP6,     ebu_busap_fields,   ARRAY_SIZE(ebu_busap_fields)},
    {"EMUAS",       EBU_EMUAS,      ebu_emuas_fields,   ARRAY_SIZE(ebu_emuas_fields)},
    {"EMUBC",       EBU_EMUBC,      ebu_emubc_fields,   ARRAY_SIZE(ebu_emubc_fields)},
    {"EMUBAP",      EBU_EMUBAP,     ebu_emubap_fields,  ARRAY_SIZE(ebu_emubap_fields)},
    {"EMUOVL",      EBU_EMUOVL,     ebu_emuovl_fields,  ARRAY_SIZE(ebu_emuovl_fields)},
    {"USERCON",     EBU_USERCON,    NULL,               0},
};

const DebugRegs ifx_ebu_debug_regs = {
    .regs = ebu_regs,
    .count = ARRAY_SIZE(ebu_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
