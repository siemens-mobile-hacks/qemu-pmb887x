#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField gptu_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField gptu_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue gptu_gptu_t01irs_t0ains_values[] = {
    {"BYPASS",  GPTU_T01IRS_T0AINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T0AINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T0AINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T0AINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t0bins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T0BINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T0BINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T0BINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T0BINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t0cins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T0CINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T0CINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T0CINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T0CINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t0dins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T0DINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T0DINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T0DINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T0DINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t1ains_values[] = {
    {"BYPASS",  GPTU_T01IRS_T1AINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T1AINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T1AINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T1AINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t1bins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T1BINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T1BINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T1BINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T1BINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t1cins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T1CINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T1CINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T1CINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T1CINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t1dins_values[] = {
    {"BYPASS",  GPTU_T01IRS_T1DINS_BYPASS},
    {"CNT0",    GPTU_T01IRS_T1DINS_CNT0},
    {"CNT1",    GPTU_T01IRS_T1DINS_CNT1},
    {"CONCAT",  GPTU_T01IRS_T1DINS_CONCAT},
};

static const DebugRegValue gptu_gptu_t01irs_t01in0_values[] = {
    {"OUV_T2A",     GPTU_T01IRS_T01IN0_OUV_T2A},
    {"POS_IN0",     GPTU_T01IRS_T01IN0_POS_IN0},
    {"NEG_IN0",     GPTU_T01IRS_T01IN0_NEG_IN0},
    {"BOTH_IN0",    GPTU_T01IRS_T01IN0_BOTH_IN0},
};

static const DebugRegValue gptu_gptu_t01irs_t01in1_values[] = {
    {"OUV_T2B",     GPTU_T01IRS_T01IN1_OUV_T2B},
    {"POS_IN1",     GPTU_T01IRS_T01IN1_POS_IN1},
    {"NEG_IN1",     GPTU_T01IRS_T01IN1_NEG_IN1},
    {"BOTH_IN1",    GPTU_T01IRS_T01IN1_BOTH_IN1},
};

static const DebugRegField gptu_t01irs_fields[] = {
    {"T0AINS",  GPTU_T01IRS_T0AINS, GPTU_T01IRS_T0AINS_SHIFT,   gptu_gptu_t01irs_t0ains_values, ARRAY_SIZE(gptu_gptu_t01irs_t0ains_values)},
    {"T0BINS",  GPTU_T01IRS_T0BINS, GPTU_T01IRS_T0BINS_SHIFT,   gptu_gptu_t01irs_t0bins_values, ARRAY_SIZE(gptu_gptu_t01irs_t0bins_values)},
    {"T0CINS",  GPTU_T01IRS_T0CINS, GPTU_T01IRS_T0CINS_SHIFT,   gptu_gptu_t01irs_t0cins_values, ARRAY_SIZE(gptu_gptu_t01irs_t0cins_values)},
    {"T0DINS",  GPTU_T01IRS_T0DINS, GPTU_T01IRS_T0DINS_SHIFT,   gptu_gptu_t01irs_t0dins_values, ARRAY_SIZE(gptu_gptu_t01irs_t0dins_values)},
    {"T1AINS",  GPTU_T01IRS_T1AINS, GPTU_T01IRS_T1AINS_SHIFT,   gptu_gptu_t01irs_t1ains_values, ARRAY_SIZE(gptu_gptu_t01irs_t1ains_values)},
    {"T1BINS",  GPTU_T01IRS_T1BINS, GPTU_T01IRS_T1BINS_SHIFT,   gptu_gptu_t01irs_t1bins_values, ARRAY_SIZE(gptu_gptu_t01irs_t1bins_values)},
    {"T1CINS",  GPTU_T01IRS_T1CINS, GPTU_T01IRS_T1CINS_SHIFT,   gptu_gptu_t01irs_t1cins_values, ARRAY_SIZE(gptu_gptu_t01irs_t1cins_values)},
    {"T1DINS",  GPTU_T01IRS_T1DINS, GPTU_T01IRS_T1DINS_SHIFT,   gptu_gptu_t01irs_t1dins_values, ARRAY_SIZE(gptu_gptu_t01irs_t1dins_values)},
    {"T0AREL",  GPTU_T01IRS_T0AREL, GPTU_T01IRS_T0AREL_SHIFT,   NULL,                           0},
    {"T0BREL",  GPTU_T01IRS_T0BREL, GPTU_T01IRS_T0BREL_SHIFT,   NULL,                           0},
    {"T0CREL",  GPTU_T01IRS_T0CREL, GPTU_T01IRS_T0CREL_SHIFT,   NULL,                           0},
    {"T0DREL",  GPTU_T01IRS_T0DREL, GPTU_T01IRS_T0DREL_SHIFT,   NULL,                           0},
    {"T1AREL",  GPTU_T01IRS_T1AREL, GPTU_T01IRS_T1AREL_SHIFT,   NULL,                           0},
    {"T1BREL",  GPTU_T01IRS_T1BREL, GPTU_T01IRS_T1BREL_SHIFT,   NULL,                           0},
    {"T1CREL",  GPTU_T01IRS_T1CREL, GPTU_T01IRS_T1CREL_SHIFT,   NULL,                           0},
    {"T1DREL",  GPTU_T01IRS_T1DREL, GPTU_T01IRS_T1DREL_SHIFT,   NULL,                           0},
    {"T0INC",   GPTU_T01IRS_T0INC,  GPTU_T01IRS_T0INC_SHIFT,    NULL,                           0},
    {"T1INC",   GPTU_T01IRS_T1INC,  GPTU_T01IRS_T1INC_SHIFT,    NULL,                           0},
    {"T01IN0",  GPTU_T01IRS_T01IN0, GPTU_T01IRS_T01IN0_SHIFT,   gptu_gptu_t01irs_t01in0_values, ARRAY_SIZE(gptu_gptu_t01irs_t01in0_values)},
    {"T01IN1",  GPTU_T01IRS_T01IN1, GPTU_T01IRS_T01IN1_SHIFT,   gptu_gptu_t01irs_t01in1_values, ARRAY_SIZE(gptu_gptu_t01irs_t01in1_values)},
};

static const DebugRegValue gptu_gptu_t01ots_sout00_values[] = {
    {"A",   GPTU_T01OTS_SOUT00_A},
    {"B",   GPTU_T01OTS_SOUT00_B},
    {"C",   GPTU_T01OTS_SOUT00_C},
    {"D",   GPTU_T01OTS_SOUT00_D},
};

static const DebugRegValue gptu_gptu_t01ots_sout01_values[] = {
    {"A",   GPTU_T01OTS_SOUT01_A},
    {"B",   GPTU_T01OTS_SOUT01_B},
    {"C",   GPTU_T01OTS_SOUT01_C},
    {"D",   GPTU_T01OTS_SOUT01_D},
};

static const DebugRegValue gptu_gptu_t01ots_strg00_values[] = {
    {"A",   GPTU_T01OTS_STRG00_A},
    {"B",   GPTU_T01OTS_STRG00_B},
    {"C",   GPTU_T01OTS_STRG00_C},
    {"D",   GPTU_T01OTS_STRG00_D},
};

static const DebugRegValue gptu_gptu_t01ots_strg01_values[] = {
    {"A",   GPTU_T01OTS_STRG01_A},
    {"B",   GPTU_T01OTS_STRG01_B},
    {"C",   GPTU_T01OTS_STRG01_C},
    {"D",   GPTU_T01OTS_STRG01_D},
};

static const DebugRegValue gptu_gptu_t01ots_ssr00_values[] = {
    {"A",   GPTU_T01OTS_SSR00_A},
    {"B",   GPTU_T01OTS_SSR00_B},
    {"C",   GPTU_T01OTS_SSR00_C},
    {"D",   GPTU_T01OTS_SSR00_D},
};

static const DebugRegValue gptu_gptu_t01ots_ssr01_values[] = {
    {"A",   GPTU_T01OTS_SSR01_A},
    {"B",   GPTU_T01OTS_SSR01_B},
    {"C",   GPTU_T01OTS_SSR01_C},
    {"D",   GPTU_T01OTS_SSR01_D},
};

static const DebugRegValue gptu_gptu_t01ots_sout10_values[] = {
    {"A",   GPTU_T01OTS_SOUT10_A},
    {"B",   GPTU_T01OTS_SOUT10_B},
    {"C",   GPTU_T01OTS_SOUT10_C},
    {"D",   GPTU_T01OTS_SOUT10_D},
};

static const DebugRegValue gptu_gptu_t01ots_sout11_values[] = {
    {"A",   GPTU_T01OTS_SOUT11_A},
    {"B",   GPTU_T01OTS_SOUT11_B},
    {"C",   GPTU_T01OTS_SOUT11_C},
    {"D",   GPTU_T01OTS_SOUT11_D},
};

static const DebugRegValue gptu_gptu_t01ots_strg10_values[] = {
    {"A",   GPTU_T01OTS_STRG10_A},
    {"B",   GPTU_T01OTS_STRG10_B},
    {"C",   GPTU_T01OTS_STRG10_C},
    {"D",   GPTU_T01OTS_STRG10_D},
};

static const DebugRegValue gptu_gptu_t01ots_strg11_values[] = {
    {"A",   GPTU_T01OTS_STRG11_A},
    {"B",   GPTU_T01OTS_STRG11_B},
    {"C",   GPTU_T01OTS_STRG11_C},
    {"D",   GPTU_T01OTS_STRG11_D},
};

static const DebugRegValue gptu_gptu_t01ots_ssr10_values[] = {
    {"A",   GPTU_T01OTS_SSR10_A},
    {"B",   GPTU_T01OTS_SSR10_B},
    {"C",   GPTU_T01OTS_SSR10_C},
    {"D",   GPTU_T01OTS_SSR10_D},
};

static const DebugRegValue gptu_gptu_t01ots_ssr11_values[] = {
    {"A",   GPTU_T01OTS_SSR11_A},
    {"B",   GPTU_T01OTS_SSR11_B},
    {"C",   GPTU_T01OTS_SSR11_C},
    {"D",   GPTU_T01OTS_SSR11_D},
};

static const DebugRegField gptu_t01ots_fields[] = {
    {"SOUT00",  GPTU_T01OTS_SOUT00, GPTU_T01OTS_SOUT00_SHIFT,   gptu_gptu_t01ots_sout00_values, ARRAY_SIZE(gptu_gptu_t01ots_sout00_values)},
    {"SOUT01",  GPTU_T01OTS_SOUT01, GPTU_T01OTS_SOUT01_SHIFT,   gptu_gptu_t01ots_sout01_values, ARRAY_SIZE(gptu_gptu_t01ots_sout01_values)},
    {"STRG00",  GPTU_T01OTS_STRG00, GPTU_T01OTS_STRG00_SHIFT,   gptu_gptu_t01ots_strg00_values, ARRAY_SIZE(gptu_gptu_t01ots_strg00_values)},
    {"STRG01",  GPTU_T01OTS_STRG01, GPTU_T01OTS_STRG01_SHIFT,   gptu_gptu_t01ots_strg01_values, ARRAY_SIZE(gptu_gptu_t01ots_strg01_values)},
    {"SSR00",   GPTU_T01OTS_SSR00,  GPTU_T01OTS_SSR00_SHIFT,    gptu_gptu_t01ots_ssr00_values,  ARRAY_SIZE(gptu_gptu_t01ots_ssr00_values)},
    {"SSR01",   GPTU_T01OTS_SSR01,  GPTU_T01OTS_SSR01_SHIFT,    gptu_gptu_t01ots_ssr01_values,  ARRAY_SIZE(gptu_gptu_t01ots_ssr01_values)},
    {"SOUT10",  GPTU_T01OTS_SOUT10, GPTU_T01OTS_SOUT10_SHIFT,   gptu_gptu_t01ots_sout10_values, ARRAY_SIZE(gptu_gptu_t01ots_sout10_values)},
    {"SOUT11",  GPTU_T01OTS_SOUT11, GPTU_T01OTS_SOUT11_SHIFT,   gptu_gptu_t01ots_sout11_values, ARRAY_SIZE(gptu_gptu_t01ots_sout11_values)},
    {"STRG10",  GPTU_T01OTS_STRG10, GPTU_T01OTS_STRG10_SHIFT,   gptu_gptu_t01ots_strg10_values, ARRAY_SIZE(gptu_gptu_t01ots_strg10_values)},
    {"STRG11",  GPTU_T01OTS_STRG11, GPTU_T01OTS_STRG11_SHIFT,   gptu_gptu_t01ots_strg11_values, ARRAY_SIZE(gptu_gptu_t01ots_strg11_values)},
    {"SSR10",   GPTU_T01OTS_SSR10,  GPTU_T01OTS_SSR10_SHIFT,    gptu_gptu_t01ots_ssr10_values,  ARRAY_SIZE(gptu_gptu_t01ots_ssr10_values)},
    {"SSR11",   GPTU_T01OTS_SSR11,  GPTU_T01OTS_SSR11_SHIFT,    gptu_gptu_t01ots_ssr11_values,  ARRAY_SIZE(gptu_gptu_t01ots_ssr11_values)},
};

static const DebugRegValue gptu_gptu_t2con_t2acsrc_values[] = {
    {"BYPASS",      GPTU_T2CON_T2ACSRC_BYPASS},
    {"EXT_COUNT",   GPTU_T2CON_T2ACSRC_EXT_COUNT},
    {"QUADRATURE",  GPTU_T2CON_T2ACSRC_QUADRATURE},
};

static const DebugRegValue gptu_gptu_t2con_t2acdir_values[] = {
    {"COUNT_UP",        GPTU_T2CON_T2ACDIR_COUNT_UP},
    {"COUNT_DOWN",      GPTU_T2CON_T2ACDIR_COUNT_DOWN},
    {"EXT_CONT_UP",     GPTU_T2CON_T2ACDIR_EXT_CONT_UP},
    {"EXT_COUNT_DOWN",  GPTU_T2CON_T2ACDIR_EXT_COUNT_DOWN},
};

static const DebugRegValue gptu_gptu_t2con_t2acclr_values[] = {
    {"EXT",     GPTU_T2CON_T2ACCLR_EXT},
    {"CP0_T2",  GPTU_T2CON_T2ACCLR_CP0_T2},
    {"CP1_T2",  GPTU_T2CON_T2ACCLR_CP1_T2},
};

static const DebugRegValue gptu_gptu_t2con_t2acov_values[] = {
    {"MODE0",   GPTU_T2CON_T2ACOV_MODE0},
    {"MODE1",   GPTU_T2CON_T2ACOV_MODE1},
    {"MODE2",   GPTU_T2CON_T2ACOV_MODE2},
    {"MODE3",   GPTU_T2CON_T2ACOV_MODE3},
};

static const DebugRegValue gptu_gptu_t2con_t2adir_values[] = {
    {"COUNT_UP",    GPTU_T2CON_T2ADIR_COUNT_UP},
    {"COUNT_DOWN",  GPTU_T2CON_T2ADIR_COUNT_DOWN},
};

static const DebugRegValue gptu_gptu_t2con_t2bcsrc_values[] = {
    {"BYPASS",      GPTU_T2CON_T2BCSRC_BYPASS},
    {"EXT_COUNT",   GPTU_T2CON_T2BCSRC_EXT_COUNT},
    {"QUADRATURE",  GPTU_T2CON_T2BCSRC_QUADRATURE},
};

static const DebugRegValue gptu_gptu_t2con_t2bcdir_values[] = {
    {"COUNT_UP",        GPTU_T2CON_T2BCDIR_COUNT_UP},
    {"COUNT_DOWN",      GPTU_T2CON_T2BCDIR_COUNT_DOWN},
    {"EXT_CONT_UP",     GPTU_T2CON_T2BCDIR_EXT_CONT_UP},
    {"EXT_COUNT_DOWN",  GPTU_T2CON_T2BCDIR_EXT_COUNT_DOWN},
};

static const DebugRegValue gptu_gptu_t2con_t2bcclr_values[] = {
    {"EXT",     GPTU_T2CON_T2BCCLR_EXT},
    {"CP0_T2",  GPTU_T2CON_T2BCCLR_CP0_T2},
    {"CP1_T2",  GPTU_T2CON_T2BCCLR_CP1_T2},
};

static const DebugRegValue gptu_gptu_t2con_t2bcov_values[] = {
    {"MODE0",   GPTU_T2CON_T2BCOV_MODE0},
    {"MODE1",   GPTU_T2CON_T2BCOV_MODE1},
    {"MODE2",   GPTU_T2CON_T2BCOV_MODE2},
    {"MODE3",   GPTU_T2CON_T2BCOV_MODE3},
};

static const DebugRegValue gptu_gptu_t2con_t2bdir_values[] = {
    {"COUNT_UP",    GPTU_T2CON_T2BDIR_COUNT_UP},
    {"COUNT_DOWN",  GPTU_T2CON_T2BDIR_COUNT_DOWN},
};

static const DebugRegField gptu_t2con_fields[] = {
    {"T2ACSRC", GPTU_T2CON_T2ACSRC, GPTU_T2CON_T2ACSRC_SHIFT,   gptu_gptu_t2con_t2acsrc_values, ARRAY_SIZE(gptu_gptu_t2con_t2acsrc_values)},
    {"T2ACDIR", GPTU_T2CON_T2ACDIR, GPTU_T2CON_T2ACDIR_SHIFT,   gptu_gptu_t2con_t2acdir_values, ARRAY_SIZE(gptu_gptu_t2con_t2acdir_values)},
    {"T2ACCLR", GPTU_T2CON_T2ACCLR, GPTU_T2CON_T2ACCLR_SHIFT,   gptu_gptu_t2con_t2acclr_values, ARRAY_SIZE(gptu_gptu_t2con_t2acclr_values)},
    {"T2ACOV",  GPTU_T2CON_T2ACOV,  GPTU_T2CON_T2ACOV_SHIFT,    gptu_gptu_t2con_t2acov_values,  ARRAY_SIZE(gptu_gptu_t2con_t2acov_values)},
    {"T2ACOS",  GPTU_T2CON_T2ACOS,  GPTU_T2CON_T2ACOS_SHIFT,    NULL,                           0},
    {"T2ADIR",  GPTU_T2CON_T2ADIR,  GPTU_T2CON_T2ADIR_SHIFT,    gptu_gptu_t2con_t2adir_values,  ARRAY_SIZE(gptu_gptu_t2con_t2adir_values)},
    {"T2SPLIT", GPTU_T2CON_T2SPLIT, GPTU_T2CON_T2SPLIT_SHIFT,   NULL,                           0},
    {"T2BCSRC", GPTU_T2CON_T2BCSRC, GPTU_T2CON_T2BCSRC_SHIFT,   gptu_gptu_t2con_t2bcsrc_values, ARRAY_SIZE(gptu_gptu_t2con_t2bcsrc_values)},
    {"T2BCDIR", GPTU_T2CON_T2BCDIR, GPTU_T2CON_T2BCDIR_SHIFT,   gptu_gptu_t2con_t2bcdir_values, ARRAY_SIZE(gptu_gptu_t2con_t2bcdir_values)},
    {"T2BCCLR", GPTU_T2CON_T2BCCLR, GPTU_T2CON_T2BCCLR_SHIFT,   gptu_gptu_t2con_t2bcclr_values, ARRAY_SIZE(gptu_gptu_t2con_t2bcclr_values)},
    {"T2BCOV",  GPTU_T2CON_T2BCOV,  GPTU_T2CON_T2BCOV_SHIFT,    gptu_gptu_t2con_t2bcov_values,  ARRAY_SIZE(gptu_gptu_t2con_t2bcov_values)},
    {"T2BCOS",  GPTU_T2CON_T2BCOS,  GPTU_T2CON_T2BCOS_SHIFT,    NULL,                           0},
    {"T2BDIR",  GPTU_T2CON_T2BDIR,  GPTU_T2CON_T2BDIR_SHIFT,    gptu_gptu_t2con_t2bdir_values,  ARRAY_SIZE(gptu_gptu_t2con_t2bdir_values)},
};

static const DebugRegField gptu_t2rccon_fields[] = {
    {"T2AMRC0", GPTU_T2RCCON_T2AMRC0,   GPTU_T2RCCON_T2AMRC0_SHIFT, NULL,   0},
    {"T2AMRC1", GPTU_T2RCCON_T2AMRC1,   GPTU_T2RCCON_T2AMRC1_SHIFT, NULL,   0},
    {"T2BMRC0", GPTU_T2RCCON_T2BMRC0,   GPTU_T2RCCON_T2BMRC0_SHIFT, NULL,   0},
    {"T2BMRC1", GPTU_T2RCCON_T2BMRC1,   GPTU_T2RCCON_T2BMRC1_SHIFT, NULL,   0},
};

static const DebugRegField gptu_t2ais_fields[] = {
    {"T2AICNT", GPTU_T2AIS_T2AICNT, GPTU_T2AIS_T2AICNT_SHIFT,   NULL,   0},
    {"T2AISTR", GPTU_T2AIS_T2AISTR, GPTU_T2AIS_T2AISTR_SHIFT,   NULL,   0},
    {"T2AISTP", GPTU_T2AIS_T2AISTP, GPTU_T2AIS_T2AISTP_SHIFT,   NULL,   0},
    {"T2AIUD",  GPTU_T2AIS_T2AIUD,  GPTU_T2AIS_T2AIUD_SHIFT,    NULL,   0},
    {"T2AICLR", GPTU_T2AIS_T2AICLR, GPTU_T2AIS_T2AICLR_SHIFT,   NULL,   0},
    {"T2AIRC0", GPTU_T2AIS_T2AIRC0, GPTU_T2AIS_T2AIRC0_SHIFT,   NULL,   0},
    {"T2AIRC1", GPTU_T2AIS_T2AIRC1, GPTU_T2AIS_T2AIRC1_SHIFT,   NULL,   0},
};

static const DebugRegField gptu_t2bis_fields[] = {
    {"T2BICNT", GPTU_T2BIS_T2BICNT, GPTU_T2BIS_T2BICNT_SHIFT,   NULL,   0},
    {"T2BISTR", GPTU_T2BIS_T2BISTR, GPTU_T2BIS_T2BISTR_SHIFT,   NULL,   0},
    {"T2BISTP", GPTU_T2BIS_T2BISTP, GPTU_T2BIS_T2BISTP_SHIFT,   NULL,   0},
    {"T2BIUD",  GPTU_T2BIS_T2BIUD,  GPTU_T2BIS_T2BIUD_SHIFT,    NULL,   0},
    {"T2BICLR", GPTU_T2BIS_T2BICLR, GPTU_T2BIS_T2BICLR_SHIFT,   NULL,   0},
    {"T2BIRC0", GPTU_T2BIS_T2BIRC0, GPTU_T2BIS_T2BIRC0_SHIFT,   NULL,   0},
    {"T2BIRC1", GPTU_T2BIS_T2BIRC1, GPTU_T2BIS_T2BIRC1_SHIFT,   NULL,   0},
};

static const DebugRegField gptu_t2es_fields[] = {
    {"T2AECNT", GPTU_T2ES_T2AECNT,  GPTU_T2ES_T2AECNT_SHIFT,    NULL,   0},
    {"T2AESTR", GPTU_T2ES_T2AESTR,  GPTU_T2ES_T2AESTR_SHIFT,    NULL,   0},
    {"T2AESTP", GPTU_T2ES_T2AESTP,  GPTU_T2ES_T2AESTP_SHIFT,    NULL,   0},
    {"T2AEUD",  GPTU_T2ES_T2AEUD,   GPTU_T2ES_T2AEUD_SHIFT,     NULL,   0},
    {"T2AECLR", GPTU_T2ES_T2AECLR,  GPTU_T2ES_T2AECLR_SHIFT,    NULL,   0},
    {"T2AERC0", GPTU_T2ES_T2AERC0,  GPTU_T2ES_T2AERC0_SHIFT,    NULL,   0},
    {"T2AERC1", GPTU_T2ES_T2AERC1,  GPTU_T2ES_T2AERC1_SHIFT,    NULL,   0},
    {"T2BECNT", GPTU_T2ES_T2BECNT,  GPTU_T2ES_T2BECNT_SHIFT,    NULL,   0},
    {"T2BESTR", GPTU_T2ES_T2BESTR,  GPTU_T2ES_T2BESTR_SHIFT,    NULL,   0},
    {"T2BESTP", GPTU_T2ES_T2BESTP,  GPTU_T2ES_T2BESTP_SHIFT,    NULL,   0},
    {"T2BEUD",  GPTU_T2ES_T2BEUD,   GPTU_T2ES_T2BEUD_SHIFT,     NULL,   0},
    {"T2BECLR", GPTU_T2ES_T2BECLR,  GPTU_T2ES_T2BECLR_SHIFT,    NULL,   0},
    {"T2BERC0", GPTU_T2ES_T2BERC0,  GPTU_T2ES_T2BERC0_SHIFT,    NULL,   0},
    {"T2BERC1", GPTU_T2ES_T2BERC1,  GPTU_T2ES_T2BERC1_SHIFT,    NULL,   0},
};

static const DebugRegValue gptu_gptu_osel_so0_values[] = {
    {"OUT00",   GPTU_OSEL_SO0_OUT00},
    {"OUT01",   GPTU_OSEL_SO0_OUT01},
    {"OUT10",   GPTU_OSEL_SO0_OUT10},
    {"OUT11",   GPTU_OSEL_SO0_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO0_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO0_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO0_UNK0},
    {"UNK1",    GPTU_OSEL_SO0_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so1_values[] = {
    {"OUT00",   GPTU_OSEL_SO1_OUT00},
    {"OUT01",   GPTU_OSEL_SO1_OUT01},
    {"OUT10",   GPTU_OSEL_SO1_OUT10},
    {"OUT11",   GPTU_OSEL_SO1_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO1_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO1_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO1_UNK0},
    {"UNK1",    GPTU_OSEL_SO1_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so2_values[] = {
    {"OUT00",   GPTU_OSEL_SO2_OUT00},
    {"OUT01",   GPTU_OSEL_SO2_OUT01},
    {"OUT10",   GPTU_OSEL_SO2_OUT10},
    {"OUT11",   GPTU_OSEL_SO2_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO2_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO2_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO2_UNK0},
    {"UNK1",    GPTU_OSEL_SO2_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so3_values[] = {
    {"OUT00",   GPTU_OSEL_SO3_OUT00},
    {"OUT01",   GPTU_OSEL_SO3_OUT01},
    {"OUT10",   GPTU_OSEL_SO3_OUT10},
    {"OUT11",   GPTU_OSEL_SO3_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO3_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO3_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO3_UNK0},
    {"UNK1",    GPTU_OSEL_SO3_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so4_values[] = {
    {"OUT00",   GPTU_OSEL_SO4_OUT00},
    {"OUT01",   GPTU_OSEL_SO4_OUT01},
    {"OUT10",   GPTU_OSEL_SO4_OUT10},
    {"OUT11",   GPTU_OSEL_SO4_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO4_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO4_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO4_UNK0},
    {"UNK1",    GPTU_OSEL_SO4_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so5_values[] = {
    {"OUT00",   GPTU_OSEL_SO5_OUT00},
    {"OUT01",   GPTU_OSEL_SO5_OUT01},
    {"OUT10",   GPTU_OSEL_SO5_OUT10},
    {"OUT11",   GPTU_OSEL_SO5_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO5_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO5_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO5_UNK0},
    {"UNK1",    GPTU_OSEL_SO5_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so6_values[] = {
    {"OUT00",   GPTU_OSEL_SO6_OUT00},
    {"OUT01",   GPTU_OSEL_SO6_OUT01},
    {"OUT10",   GPTU_OSEL_SO6_OUT10},
    {"OUT11",   GPTU_OSEL_SO6_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO6_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO6_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO6_UNK0},
    {"UNK1",    GPTU_OSEL_SO6_UNK1},
};

static const DebugRegValue gptu_gptu_osel_so7_values[] = {
    {"OUT00",   GPTU_OSEL_SO7_OUT00},
    {"OUT01",   GPTU_OSEL_SO7_OUT01},
    {"OUT10",   GPTU_OSEL_SO7_OUT10},
    {"OUT11",   GPTU_OSEL_SO7_OUT11},
    {"OUV_T2A", GPTU_OSEL_SO7_OUV_T2A},
    {"OUV_T2B", GPTU_OSEL_SO7_OUV_T2B},
    {"UNK0",    GPTU_OSEL_SO7_UNK0},
    {"UNK1",    GPTU_OSEL_SO7_UNK1},
};

static const DebugRegField gptu_osel_fields[] = {
    {"SO0", GPTU_OSEL_SO0,  GPTU_OSEL_SO0_SHIFT,    gptu_gptu_osel_so0_values,  ARRAY_SIZE(gptu_gptu_osel_so0_values)},
    {"SO1", GPTU_OSEL_SO1,  GPTU_OSEL_SO1_SHIFT,    gptu_gptu_osel_so1_values,  ARRAY_SIZE(gptu_gptu_osel_so1_values)},
    {"SO2", GPTU_OSEL_SO2,  GPTU_OSEL_SO2_SHIFT,    gptu_gptu_osel_so2_values,  ARRAY_SIZE(gptu_gptu_osel_so2_values)},
    {"SO3", GPTU_OSEL_SO3,  GPTU_OSEL_SO3_SHIFT,    gptu_gptu_osel_so3_values,  ARRAY_SIZE(gptu_gptu_osel_so3_values)},
    {"SO4", GPTU_OSEL_SO4,  GPTU_OSEL_SO4_SHIFT,    gptu_gptu_osel_so4_values,  ARRAY_SIZE(gptu_gptu_osel_so4_values)},
    {"SO5", GPTU_OSEL_SO5,  GPTU_OSEL_SO5_SHIFT,    gptu_gptu_osel_so5_values,  ARRAY_SIZE(gptu_gptu_osel_so5_values)},
    {"SO6", GPTU_OSEL_SO6,  GPTU_OSEL_SO6_SHIFT,    gptu_gptu_osel_so6_values,  ARRAY_SIZE(gptu_gptu_osel_so6_values)},
    {"SO7", GPTU_OSEL_SO7,  GPTU_OSEL_SO7_SHIFT,    gptu_gptu_osel_so7_values,  ARRAY_SIZE(gptu_gptu_osel_so7_values)},
};

static const DebugRegField gptu_out_fields[] = {
    {"OUT0",    GPTU_OUT_OUT0,  GPTU_OUT_OUT0_SHIFT,    NULL,   0},
    {"OUT1",    GPTU_OUT_OUT1,  GPTU_OUT_OUT1_SHIFT,    NULL,   0},
    {"OUT2",    GPTU_OUT_OUT2,  GPTU_OUT_OUT2_SHIFT,    NULL,   0},
    {"OUT3",    GPTU_OUT_OUT3,  GPTU_OUT_OUT3_SHIFT,    NULL,   0},
    {"OUT4",    GPTU_OUT_OUT4,  GPTU_OUT_OUT4_SHIFT,    NULL,   0},
    {"OUT5",    GPTU_OUT_OUT5,  GPTU_OUT_OUT5_SHIFT,    NULL,   0},
    {"OUT6",    GPTU_OUT_OUT6,  GPTU_OUT_OUT6_SHIFT,    NULL,   0},
    {"OUT7",    GPTU_OUT_OUT7,  GPTU_OUT_OUT7_SHIFT,    NULL,   0},
    {"CLRO0",   GPTU_OUT_CLRO0, GPTU_OUT_CLRO0_SHIFT,   NULL,   0},
    {"CLRO1",   GPTU_OUT_CLRO1, GPTU_OUT_CLRO1_SHIFT,   NULL,   0},
    {"CLRO2",   GPTU_OUT_CLRO2, GPTU_OUT_CLRO2_SHIFT,   NULL,   0},
    {"CLRO3",   GPTU_OUT_CLRO3, GPTU_OUT_CLRO3_SHIFT,   NULL,   0},
    {"CLRO4",   GPTU_OUT_CLRO4, GPTU_OUT_CLRO4_SHIFT,   NULL,   0},
    {"CLRO5",   GPTU_OUT_CLRO5, GPTU_OUT_CLRO5_SHIFT,   NULL,   0},
    {"CLRO6",   GPTU_OUT_CLRO6, GPTU_OUT_CLRO6_SHIFT,   NULL,   0},
    {"CLRO7",   GPTU_OUT_CLRO7, GPTU_OUT_CLRO7_SHIFT,   NULL,   0},
    {"SETO0",   GPTU_OUT_SETO0, GPTU_OUT_SETO0_SHIFT,   NULL,   0},
    {"SETO1",   GPTU_OUT_SETO1, GPTU_OUT_SETO1_SHIFT,   NULL,   0},
    {"SETO2",   GPTU_OUT_SETO2, GPTU_OUT_SETO2_SHIFT,   NULL,   0},
    {"SETO3",   GPTU_OUT_SETO3, GPTU_OUT_SETO3_SHIFT,   NULL,   0},
    {"SETO4",   GPTU_OUT_SETO4, GPTU_OUT_SETO4_SHIFT,   NULL,   0},
    {"SETO5",   GPTU_OUT_SETO5, GPTU_OUT_SETO5_SHIFT,   NULL,   0},
    {"SETO6",   GPTU_OUT_SETO6, GPTU_OUT_SETO6_SHIFT,   NULL,   0},
    {"SETO7",   GPTU_OUT_SETO7, GPTU_OUT_SETO7_SHIFT,   NULL,   0},
};

static const DebugRegField gptu_t0dcba_fields[] = {
    {"T0A", GPTU_T0DCBA_T0A,    GPTU_T0DCBA_T0A_SHIFT,  NULL,   0},
    {"T0B", GPTU_T0DCBA_T0B,    GPTU_T0DCBA_T0B_SHIFT,  NULL,   0},
    {"T0C", GPTU_T0DCBA_T0C,    GPTU_T0DCBA_T0C_SHIFT,  NULL,   0},
    {"T0D", GPTU_T0DCBA_T0D,    GPTU_T0DCBA_T0D_SHIFT,  NULL,   0},
};

static const DebugRegField gptu_t0cba_fields[] = {
    {"T0A", GPTU_T0CBA_T0A, GPTU_T0CBA_T0A_SHIFT,   NULL,   0},
    {"T0B", GPTU_T0CBA_T0B, GPTU_T0CBA_T0B_SHIFT,   NULL,   0},
    {"T0C", GPTU_T0CBA_T0C, GPTU_T0CBA_T0C_SHIFT,   NULL,   0},
};

static const DebugRegField gptu_t0rdcba_fields[] = {
    {"T0RA",    GPTU_T0RDCBA_T0RA,  GPTU_T0RDCBA_T0RA_SHIFT,    NULL,   0},
    {"T0RB",    GPTU_T0RDCBA_T0RB,  GPTU_T0RDCBA_T0RB_SHIFT,    NULL,   0},
    {"T0RC",    GPTU_T0RDCBA_T0RC,  GPTU_T0RDCBA_T0RC_SHIFT,    NULL,   0},
    {"T0RD",    GPTU_T0RDCBA_T0RD,  GPTU_T0RDCBA_T0RD_SHIFT,    NULL,   0},
};

static const DebugRegField gptu_t0rcba_fields[] = {
    {"T0RA",    GPTU_T0RCBA_T0RA,   GPTU_T0RCBA_T0RA_SHIFT, NULL,   0},
    {"T0RB",    GPTU_T0RCBA_T0RB,   GPTU_T0RCBA_T0RB_SHIFT, NULL,   0},
    {"T0RC",    GPTU_T0RCBA_T0RC,   GPTU_T0RCBA_T0RC_SHIFT, NULL,   0},
};

static const DebugRegField gptu_t1dcba_fields[] = {
    {"T1A", GPTU_T1DCBA_T1A,    GPTU_T1DCBA_T1A_SHIFT,  NULL,   0},
    {"T1B", GPTU_T1DCBA_T1B,    GPTU_T1DCBA_T1B_SHIFT,  NULL,   0},
    {"T1C", GPTU_T1DCBA_T1C,    GPTU_T1DCBA_T1C_SHIFT,  NULL,   0},
    {"T1D", GPTU_T1DCBA_T1D,    GPTU_T1DCBA_T1D_SHIFT,  NULL,   0},
};

static const DebugRegField gptu_t1cba_fields[] = {
    {"T1A", GPTU_T1CBA_T1A, GPTU_T1CBA_T1A_SHIFT,   NULL,   0},
    {"T1B", GPTU_T1CBA_T1B, GPTU_T1CBA_T1B_SHIFT,   NULL,   0},
    {"T1C", GPTU_T1CBA_T1C, GPTU_T1CBA_T1C_SHIFT,   NULL,   0},
};

static const DebugRegField gptu_t1rdcba_fields[] = {
    {"T1RA",    GPTU_T1RDCBA_T1RA,  GPTU_T1RDCBA_T1RA_SHIFT,    NULL,   0},
    {"T1RB",    GPTU_T1RDCBA_T1RB,  GPTU_T1RDCBA_T1RB_SHIFT,    NULL,   0},
    {"T1RC",    GPTU_T1RDCBA_T1RC,  GPTU_T1RDCBA_T1RC_SHIFT,    NULL,   0},
    {"T1RD",    GPTU_T1RDCBA_T1RD,  GPTU_T1RDCBA_T1RD_SHIFT,    NULL,   0},
};

static const DebugRegField gptu_t1rcba_fields[] = {
    {"T1RA",    GPTU_T1RCBA_T1RA,   GPTU_T1RCBA_T1RA_SHIFT, NULL,   0},
    {"T1RB",    GPTU_T1RCBA_T1RB,   GPTU_T1RCBA_T1RB_SHIFT, NULL,   0},
    {"T1RC",    GPTU_T1RCBA_T1RC,   GPTU_T1RCBA_T1RC_SHIFT, NULL,   0},
};

static const DebugRegField gptu_t2_fields[] = {
    {"T2A", GPTU_T2_T2A,    GPTU_T2_T2A_SHIFT,  NULL,   0},
    {"T2B", GPTU_T2_T2B,    GPTU_T2_T2B_SHIFT,  NULL,   0},
};

static const DebugRegField gptu_t2rc0_fields[] = {
    {"T2ARC0",  GPTU_T2RC0_T2ARC0,  GPTU_T2RC0_T2ARC0_SHIFT,    NULL,   0},
    {"T2BRC0",  GPTU_T2RC0_T2BRC0,  GPTU_T2RC0_T2BRC0_SHIFT,    NULL,   0},
};

static const DebugRegField gptu_t2rc1_fields[] = {
    {"T2ARC1",  GPTU_T2RC1_T2ARC1,  GPTU_T2RC1_T2ARC1_SHIFT,    NULL,   0},
    {"T2BRC1",  GPTU_T2RC1_T2BRC1,  GPTU_T2RC1_T2BRC1_SHIFT,    NULL,   0},
};

static const DebugRegField gptu_t012run_fields[] = {
    {"T0ARUN",  GPTU_T012RUN_T0ARUN,    GPTU_T012RUN_T0ARUN_SHIFT,  NULL,   0},
    {"T0BRUN",  GPTU_T012RUN_T0BRUN,    GPTU_T012RUN_T0BRUN_SHIFT,  NULL,   0},
    {"T0CRUN",  GPTU_T012RUN_T0CRUN,    GPTU_T012RUN_T0CRUN_SHIFT,  NULL,   0},
    {"T0DRUN",  GPTU_T012RUN_T0DRUN,    GPTU_T012RUN_T0DRUN_SHIFT,  NULL,   0},
    {"T1ARUN",  GPTU_T012RUN_T1ARUN,    GPTU_T012RUN_T1ARUN_SHIFT,  NULL,   0},
    {"T1BRUN",  GPTU_T012RUN_T1BRUN,    GPTU_T012RUN_T1BRUN_SHIFT,  NULL,   0},
    {"T1CRUN",  GPTU_T012RUN_T1CRUN,    GPTU_T012RUN_T1CRUN_SHIFT,  NULL,   0},
    {"T1DRUN",  GPTU_T012RUN_T1DRUN,    GPTU_T012RUN_T1DRUN_SHIFT,  NULL,   0},
    {"T2ARUN",  GPTU_T012RUN_T2ARUN,    GPTU_T012RUN_T2ARUN_SHIFT,  NULL,   0},
    {"T2ASETR", GPTU_T012RUN_T2ASETR,   GPTU_T012RUN_T2ASETR_SHIFT, NULL,   0},
    {"T2ACLRR", GPTU_T012RUN_T2ACLRR,   GPTU_T012RUN_T2ACLRR_SHIFT, NULL,   0},
    {"T2BRUN",  GPTU_T012RUN_T2BRUN,    GPTU_T012RUN_T2BRUN_SHIFT,  NULL,   0},
    {"T2BSETR", GPTU_T012RUN_T2BSETR,   GPTU_T012RUN_T2BSETR_SHIFT, NULL,   0},
    {"T2BCLRR", GPTU_T012RUN_T2BCLRR,   GPTU_T012RUN_T2BCLRR_SHIFT, NULL,   0},
};

static const DebugRegValue gptu_gptu_srsel_ssr7_values[] = {
    {"START_A",     GPTU_SRSEL_SSR7_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR7_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR7_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR7_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR7_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR7_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR7_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR7_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR7_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR7_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR7_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR7_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR7_SR00},
    {"SR01",        GPTU_SRSEL_SSR7_SR01},
    {"SR10",        GPTU_SRSEL_SSR7_SR10},
    {"SR11",        GPTU_SRSEL_SSR7_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr6_values[] = {
    {"START_A",     GPTU_SRSEL_SSR6_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR6_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR6_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR6_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR6_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR6_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR6_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR6_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR6_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR6_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR6_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR6_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR6_SR00},
    {"SR01",        GPTU_SRSEL_SSR6_SR01},
    {"SR10",        GPTU_SRSEL_SSR6_SR10},
    {"SR11",        GPTU_SRSEL_SSR6_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr5_values[] = {
    {"START_A",     GPTU_SRSEL_SSR5_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR5_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR5_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR5_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR5_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR5_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR5_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR5_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR5_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR5_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR5_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR5_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR5_SR00},
    {"SR01",        GPTU_SRSEL_SSR5_SR01},
    {"SR10",        GPTU_SRSEL_SSR5_SR10},
    {"SR11",        GPTU_SRSEL_SSR5_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr4_values[] = {
    {"START_A",     GPTU_SRSEL_SSR4_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR4_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR4_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR4_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR4_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR4_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR4_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR4_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR4_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR4_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR4_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR4_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR4_SR00},
    {"SR01",        GPTU_SRSEL_SSR4_SR01},
    {"SR10",        GPTU_SRSEL_SSR4_SR10},
    {"SR11",        GPTU_SRSEL_SSR4_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr3_values[] = {
    {"START_A",     GPTU_SRSEL_SSR3_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR3_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR3_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR3_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR3_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR3_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR3_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR3_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR3_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR3_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR3_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR3_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR3_SR00},
    {"SR01",        GPTU_SRSEL_SSR3_SR01},
    {"SR10",        GPTU_SRSEL_SSR3_SR10},
    {"SR11",        GPTU_SRSEL_SSR3_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr2_values[] = {
    {"START_A",     GPTU_SRSEL_SSR2_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR2_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR2_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR2_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR2_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR2_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR2_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR2_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR2_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR2_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR2_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR2_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR2_SR00},
    {"SR01",        GPTU_SRSEL_SSR2_SR01},
    {"SR10",        GPTU_SRSEL_SSR2_SR10},
    {"SR11",        GPTU_SRSEL_SSR2_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr1_values[] = {
    {"START_A",     GPTU_SRSEL_SSR1_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR1_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR1_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR1_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR1_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR1_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR1_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR1_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR1_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR1_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR1_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR1_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR1_SR00},
    {"SR01",        GPTU_SRSEL_SSR1_SR01},
    {"SR10",        GPTU_SRSEL_SSR1_SR10},
    {"SR11",        GPTU_SRSEL_SSR1_SR11},
};

static const DebugRegValue gptu_gptu_srsel_ssr0_values[] = {
    {"START_A",     GPTU_SRSEL_SSR0_START_A},
    {"STOP_A",      GPTU_SRSEL_SSR0_STOP_A},
    {"UPDOWN_A",    GPTU_SRSEL_SSR0_UPDOWN_A},
    {"CLEAR_A",     GPTU_SRSEL_SSR0_CLEAR_A},
    {"RLCP0_A",     GPTU_SRSEL_SSR0_RLCP0_A},
    {"RLCP1_A",     GPTU_SRSEL_SSR0_RLCP1_A},
    {"OUV_T2A",     GPTU_SRSEL_SSR0_OUV_T2A},
    {"OUV_T2B",     GPTU_SRSEL_SSR0_OUV_T2B},
    {"START_B",     GPTU_SRSEL_SSR0_START_B},
    {"STOP_B",      GPTU_SRSEL_SSR0_STOP_B},
    {"RLCP0_B",     GPTU_SRSEL_SSR0_RLCP0_B},
    {"RLCP1_B",     GPTU_SRSEL_SSR0_RLCP1_B},
    {"SR00",        GPTU_SRSEL_SSR0_SR00},
    {"SR01",        GPTU_SRSEL_SSR0_SR01},
    {"SR10",        GPTU_SRSEL_SSR0_SR10},
    {"SR11",        GPTU_SRSEL_SSR0_SR11},
};

static const DebugRegField gptu_srsel_fields[] = {
    {"SSR7",    GPTU_SRSEL_SSR7,    GPTU_SRSEL_SSR7_SHIFT,  gptu_gptu_srsel_ssr7_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr7_values)},
    {"SSR6",    GPTU_SRSEL_SSR6,    GPTU_SRSEL_SSR6_SHIFT,  gptu_gptu_srsel_ssr6_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr6_values)},
    {"SSR5",    GPTU_SRSEL_SSR5,    GPTU_SRSEL_SSR5_SHIFT,  gptu_gptu_srsel_ssr5_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr5_values)},
    {"SSR4",    GPTU_SRSEL_SSR4,    GPTU_SRSEL_SSR4_SHIFT,  gptu_gptu_srsel_ssr4_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr4_values)},
    {"SSR3",    GPTU_SRSEL_SSR3,    GPTU_SRSEL_SSR3_SHIFT,  gptu_gptu_srsel_ssr3_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr3_values)},
    {"SSR2",    GPTU_SRSEL_SSR2,    GPTU_SRSEL_SSR2_SHIFT,  gptu_gptu_srsel_ssr2_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr2_values)},
    {"SSR1",    GPTU_SRSEL_SSR1,    GPTU_SRSEL_SSR1_SHIFT,  gptu_gptu_srsel_ssr1_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr1_values)},
    {"SSR0",    GPTU_SRSEL_SSR0,    GPTU_SRSEL_SSR0_SHIFT,  gptu_gptu_srsel_ssr0_values,    ARRAY_SIZE(gptu_gptu_srsel_ssr0_values)},
};

static const DebugRegField gptu_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg gptu_regs[] = {
    {"CLC",     GPTU_CLC,       gptu_clc_fields,        ARRAY_SIZE(gptu_clc_fields)},
    {"ID",      GPTU_ID,        gptu_id_fields,         ARRAY_SIZE(gptu_id_fields)},
    {"T01IRS",  GPTU_T01IRS,    gptu_t01irs_fields,     ARRAY_SIZE(gptu_t01irs_fields)},
    {"T01OTS",  GPTU_T01OTS,    gptu_t01ots_fields,     ARRAY_SIZE(gptu_t01ots_fields)},
    {"T2CON",   GPTU_T2CON,     gptu_t2con_fields,      ARRAY_SIZE(gptu_t2con_fields)},
    {"T2RCCON", GPTU_T2RCCON,   gptu_t2rccon_fields,    ARRAY_SIZE(gptu_t2rccon_fields)},
    {"T2AIS",   GPTU_T2AIS,     gptu_t2ais_fields,      ARRAY_SIZE(gptu_t2ais_fields)},
    {"T2BIS",   GPTU_T2BIS,     gptu_t2bis_fields,      ARRAY_SIZE(gptu_t2bis_fields)},
    {"T2ES",    GPTU_T2ES,      gptu_t2es_fields,       ARRAY_SIZE(gptu_t2es_fields)},
    {"OSEL",    GPTU_OSEL,      gptu_osel_fields,       ARRAY_SIZE(gptu_osel_fields)},
    {"OUT",     GPTU_OUT,       gptu_out_fields,        ARRAY_SIZE(gptu_out_fields)},
    {"T0DCBA",  GPTU_T0DCBA,    gptu_t0dcba_fields,     ARRAY_SIZE(gptu_t0dcba_fields)},
    {"T0CBA",   GPTU_T0CBA,     gptu_t0cba_fields,      ARRAY_SIZE(gptu_t0cba_fields)},
    {"T0RDCBA", GPTU_T0RDCBA,   gptu_t0rdcba_fields,    ARRAY_SIZE(gptu_t0rdcba_fields)},
    {"T0RCBA",  GPTU_T0RCBA,    gptu_t0rcba_fields,     ARRAY_SIZE(gptu_t0rcba_fields)},
    {"T1DCBA",  GPTU_T1DCBA,    gptu_t1dcba_fields,     ARRAY_SIZE(gptu_t1dcba_fields)},
    {"T1CBA",   GPTU_T1CBA,     gptu_t1cba_fields,      ARRAY_SIZE(gptu_t1cba_fields)},
    {"T1RDCBA", GPTU_T1RDCBA,   gptu_t1rdcba_fields,    ARRAY_SIZE(gptu_t1rdcba_fields)},
    {"T1RCBA",  GPTU_T1RCBA,    gptu_t1rcba_fields,     ARRAY_SIZE(gptu_t1rcba_fields)},
    {"T2",      GPTU_T2,        gptu_t2_fields,         ARRAY_SIZE(gptu_t2_fields)},
    {"T2RC0",   GPTU_T2RC0,     gptu_t2rc0_fields,      ARRAY_SIZE(gptu_t2rc0_fields)},
    {"T2RC1",   GPTU_T2RC1,     gptu_t2rc1_fields,      ARRAY_SIZE(gptu_t2rc1_fields)},
    {"T012RUN", GPTU_T012RUN,   gptu_t012run_fields,    ARRAY_SIZE(gptu_t012run_fields)},
    {"SRSEL",   GPTU_SRSEL,     gptu_srsel_fields,      ARRAY_SIZE(gptu_srsel_fields)},
    {"SRC0",    GPTU_SRC0,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC1",    GPTU_SRC1,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC2",    GPTU_SRC2,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC3",    GPTU_SRC3,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC4",    GPTU_SRC4,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC5",    GPTU_SRC5,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC6",    GPTU_SRC6,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
    {"SRC7",    GPTU_SRC7,      gptu_src_fields,        ARRAY_SIZE(gptu_src_fields)},
};

const DebugRegs ifx_gptu_debug_regs = {
    .regs = gptu_regs,
    .count = ARRAY_SIZE(gptu_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
