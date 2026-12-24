#include "qemu/osdep.h"
#include "pmb-regs.h"

static const DebugRegField pmb_cache_offset0_fields[] = {
    {"UNK0",    PMB_CACHE_OFFSET0_UNK0,     PMB_CACHE_OFFSET0_UNK0_SHIFT,   NULL,   0},
    {"ADDR",    PMB_CACHE_OFFSET0_ADDR,     PMB_CACHE_OFFSET0_ADDR_SHIFT,   NULL,   0},
    {"UNK24",   PMB_CACHE_OFFSET0_UNK24,    PMB_CACHE_OFFSET0_UNK24_SHIFT,  NULL,   0},
};

static const DebugRegField pmb_cache_size0_fields[] = {
    {"UNK0",    PMB_CACHE_SIZE0_UNK0,   PMB_CACHE_SIZE0_UNK0_SHIFT,     NULL,   0},
    {"SIZE",    PMB_CACHE_SIZE0_SIZE,   PMB_CACHE_SIZE0_SIZE_SHIFT,     NULL,   0},
    {"UNK24",   PMB_CACHE_SIZE0_UNK24,  PMB_CACHE_SIZE0_UNK24_SHIFT,    NULL,   0},
};

static const DebugRegField pmb_cache_offset1_fields[] = {
    {"UNK0",    PMB_CACHE_OFFSET1_UNK0,     PMB_CACHE_OFFSET1_UNK0_SHIFT,   NULL,   0},
    {"ADDR",    PMB_CACHE_OFFSET1_ADDR,     PMB_CACHE_OFFSET1_ADDR_SHIFT,   NULL,   0},
    {"UNK24",   PMB_CACHE_OFFSET1_UNK24,    PMB_CACHE_OFFSET1_UNK24_SHIFT,  NULL,   0},
};

static const DebugRegField pmb_cache_size1_fields[] = {
    {"UNK0",    PMB_CACHE_SIZE1_UNK0,   PMB_CACHE_SIZE1_UNK0_SHIFT,     NULL,   0},
    {"SIZE",    PMB_CACHE_SIZE1_SIZE,   PMB_CACHE_SIZE1_SIZE_SHIFT,     NULL,   0},
    {"UNK24",   PMB_CACHE_SIZE1_UNK24,  PMB_CACHE_SIZE1_UNK24_SHIFT,    NULL,   0},
};

static const DebugRegField pmb_cache_offset2_fields[] = {
    {"UNK0",    PMB_CACHE_OFFSET2_UNK0,     PMB_CACHE_OFFSET2_UNK0_SHIFT,   NULL,   0},
    {"ADDR",    PMB_CACHE_OFFSET2_ADDR,     PMB_CACHE_OFFSET2_ADDR_SHIFT,   NULL,   0},
    {"UNK24",   PMB_CACHE_OFFSET2_UNK24,    PMB_CACHE_OFFSET2_UNK24_SHIFT,  NULL,   0},
};

static const DebugRegField pmb_cache_size2_fields[] = {
    {"UNK0",    PMB_CACHE_SIZE2_UNK0,   PMB_CACHE_SIZE2_UNK0_SHIFT,     NULL,   0},
    {"SIZE",    PMB_CACHE_SIZE2_SIZE,   PMB_CACHE_SIZE2_SIZE_SHIFT,     NULL,   0},
    {"UNK24",   PMB_CACHE_SIZE2_UNK24,  PMB_CACHE_SIZE2_UNK24_SHIFT,    NULL,   0},
};

static const DebugRegField pmb_cache_offset3_fields[] = {
    {"UNK0",    PMB_CACHE_OFFSET3_UNK0,     PMB_CACHE_OFFSET3_UNK0_SHIFT,   NULL,   0},
    {"ADDR",    PMB_CACHE_OFFSET3_ADDR,     PMB_CACHE_OFFSET3_ADDR_SHIFT,   NULL,   0},
    {"UNK24",   PMB_CACHE_OFFSET3_UNK24,    PMB_CACHE_OFFSET3_UNK24_SHIFT,  NULL,   0},
};

static const DebugRegField pmb_cache_size3_fields[] = {
    {"UNK0",    PMB_CACHE_SIZE3_UNK0,   PMB_CACHE_SIZE3_UNK0_SHIFT,     NULL,   0},
    {"SIZE",    PMB_CACHE_SIZE3_SIZE,   PMB_CACHE_SIZE3_SIZE_SHIFT,     NULL,   0},
    {"UNK24",   PMB_CACHE_SIZE3_UNK24,  PMB_CACHE_SIZE3_UNK24_SHIFT,    NULL,   0},
};

static const DebugRegField pmb_noncache_offset0_fields[] = {
    {"UNK0",    PMB_NONCACHE_OFFSET0_UNK0,  PMB_NONCACHE_OFFSET0_UNK0_SHIFT,    NULL,   0},
    {"ADDR",    PMB_NONCACHE_OFFSET0_ADDR,  PMB_NONCACHE_OFFSET0_ADDR_SHIFT,    NULL,   0},
    {"UNK24",   PMB_NONCACHE_OFFSET0_UNK24, PMB_NONCACHE_OFFSET0_UNK24_SHIFT,   NULL,   0},
};

static const DebugRegField pmb_noncache_size0_fields[] = {
    {"UNK0",    PMB_NONCACHE_SIZE0_UNK0,    PMB_NONCACHE_SIZE0_UNK0_SHIFT,  NULL,   0},
    {"SIZE",    PMB_NONCACHE_SIZE0_SIZE,    PMB_NONCACHE_SIZE0_SIZE_SHIFT,  NULL,   0},
    {"UNK24",   PMB_NONCACHE_SIZE0_UNK24,   PMB_NONCACHE_SIZE0_UNK24_SHIFT, NULL,   0},
};

static const DebugRegField pmb_noncache_offset1_fields[] = {
    {"UNK0",    PMB_NONCACHE_OFFSET1_UNK0,  PMB_NONCACHE_OFFSET1_UNK0_SHIFT,    NULL,   0},
    {"ADDR",    PMB_NONCACHE_OFFSET1_ADDR,  PMB_NONCACHE_OFFSET1_ADDR_SHIFT,    NULL,   0},
    {"UNK24",   PMB_NONCACHE_OFFSET1_UNK24, PMB_NONCACHE_OFFSET1_UNK24_SHIFT,   NULL,   0},
};

static const DebugRegField pmb_noncache_size1_fields[] = {
    {"UNK0",    PMB_NONCACHE_SIZE1_UNK0,    PMB_NONCACHE_SIZE1_UNK0_SHIFT,  NULL,   0},
    {"SIZE",    PMB_NONCACHE_SIZE1_SIZE,    PMB_NONCACHE_SIZE1_SIZE_SHIFT,  NULL,   0},
    {"UNK24",   PMB_NONCACHE_SIZE1_UNK24,   PMB_NONCACHE_SIZE1_UNK24_SHIFT, NULL,   0},
};

static const DebugRegField pmb_access_delay_fields[] = {
    {"DELAY0",  PMB_ACCESS_DELAY_DELAY0,    PMB_ACCESS_DELAY_DELAY0_SHIFT,  NULL,   0},
    {"UNK10",   PMB_ACCESS_DELAY_UNK10,     PMB_ACCESS_DELAY_UNK10_SHIFT,   NULL,   0},
    {"DELAY1",  PMB_ACCESS_DELAY_DELAY1,    PMB_ACCESS_DELAY_DELAY1_SHIFT,  NULL,   0},
    {"UNK30",   PMB_ACCESS_DELAY_UNK30,     PMB_ACCESS_DELAY_UNK30_SHIFT,   NULL,   0},
};

static const DebugReg pmb_regs[] = {
    {"CACHE_OFFSET0",       PMB_CACHE_OFFSET0,      pmb_cache_offset0_fields,       ARRAY_SIZE(pmb_cache_offset0_fields)},
    {"CACHE_SIZE0",         PMB_CACHE_SIZE0,        pmb_cache_size0_fields,         ARRAY_SIZE(pmb_cache_size0_fields)},
    {"CACHE_OFFSET1",       PMB_CACHE_OFFSET1,      pmb_cache_offset1_fields,       ARRAY_SIZE(pmb_cache_offset1_fields)},
    {"CACHE_SIZE1",         PMB_CACHE_SIZE1,        pmb_cache_size1_fields,         ARRAY_SIZE(pmb_cache_size1_fields)},
    {"CACHE_OFFSET2",       PMB_CACHE_OFFSET2,      pmb_cache_offset2_fields,       ARRAY_SIZE(pmb_cache_offset2_fields)},
    {"CACHE_SIZE2",         PMB_CACHE_SIZE2,        pmb_cache_size2_fields,         ARRAY_SIZE(pmb_cache_size2_fields)},
    {"CACHE_OFFSET3",       PMB_CACHE_OFFSET3,      pmb_cache_offset3_fields,       ARRAY_SIZE(pmb_cache_offset3_fields)},
    {"CACHE_SIZE3",         PMB_CACHE_SIZE3,        pmb_cache_size3_fields,         ARRAY_SIZE(pmb_cache_size3_fields)},
    {"NONCACHE_OFFSET0",    PMB_NONCACHE_OFFSET0,   pmb_noncache_offset0_fields,    ARRAY_SIZE(pmb_noncache_offset0_fields)},
    {"NONCACHE_SIZE0",      PMB_NONCACHE_SIZE0,     pmb_noncache_size0_fields,      ARRAY_SIZE(pmb_noncache_size0_fields)},
    {"NONCACHE_OFFSET1",    PMB_NONCACHE_OFFSET1,   pmb_noncache_offset1_fields,    ARRAY_SIZE(pmb_noncache_offset1_fields)},
    {"NONCACHE_SIZE1",      PMB_NONCACHE_SIZE1,     pmb_noncache_size1_fields,      ARRAY_SIZE(pmb_noncache_size1_fields)},
    {"ACCESS_DELAY",        PMB_ACCESS_DELAY,       pmb_access_delay_fields,        ARRAY_SIZE(pmb_access_delay_fields)},
};

const DebugRegs ati_dsp_pmb_debug_regs = {
    .regs = pmb_regs,
    .count = ARRAY_SIZE(pmb_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
