#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue mci_mci_power_ctrl_values[] = {
    {"POWER_OFF",   MCI_POWER_CTRL_POWER_OFF},
    {"RESERVED",    MCI_POWER_CTRL_RESERVED},
    {"POWER_UP",    MCI_POWER_CTRL_POWER_UP},
    {"POWER_ON",    MCI_POWER_CTRL_POWER_ON},
};

static const DebugRegField mci_power_fields[] = {
    {"CTRL",        MCI_POWER_CTRL,         MCI_POWER_CTRL_SHIFT,       mci_mci_power_ctrl_values,  ARRAY_SIZE(mci_mci_power_ctrl_values)},
    {"VOLTAGE",     MCI_POWER_VOLTAGE,      MCI_POWER_VOLTAGE_SHIFT,    NULL,                       0},
    {"OPENDRAIN",   MCI_POWER_OPENDRAIN,    MCI_POWER_OPENDRAIN_SHIFT,  NULL,                       0},
    {"ROD",         MCI_POWER_ROD,          MCI_POWER_ROD_SHIFT,        NULL,                       0},
};

static const DebugRegField mci_clock_fields[] = {
    {"CLKDIV",  MCI_CLOCK_CLKDIV,   MCI_CLOCK_CLKDIV_SHIFT,     NULL,   0},
    {"ENABLE",  MCI_CLOCK_ENABLE,   MCI_CLOCK_ENABLE_SHIFT,     NULL,   0},
    {"PWRSAVE", MCI_CLOCK_PWRSAVE,  MCI_CLOCK_PWRSAVE_SHIFT,    NULL,   0},
    {"BYPASS",  MCI_CLOCK_BYPASS,   MCI_CLOCK_BYPASS_SHIFT,     NULL,   0},
    {"WIDEBUS", MCI_CLOCK_WIDEBUS,  MCI_CLOCK_WIDEBUS_SHIFT,    NULL,   0},
};

static const DebugRegField mci_argument_fields[] = {
    {"CMDARG",  MCI_ARGUMENT_CMDARG,    MCI_ARGUMENT_CMDARG_SHIFT,  NULL,   0},
};

static const DebugRegField mci_command_fields[] = {
    {"CMDINDEX",    MCI_COMMAND_CMDINDEX,   MCI_COMMAND_CMDINDEX_SHIFT,     NULL,   0},
    {"RESPONSE",    MCI_COMMAND_RESPONSE,   MCI_COMMAND_RESPONSE_SHIFT,     NULL,   0},
    {"LONGRSP",     MCI_COMMAND_LONGRSP,    MCI_COMMAND_LONGRSP_SHIFT,      NULL,   0},
    {"INTERRUPT",   MCI_COMMAND_INTERRUPT,  MCI_COMMAND_INTERRUPT_SHIFT,    NULL,   0},
    {"PENDING",     MCI_COMMAND_PENDING,    MCI_COMMAND_PENDING_SHIFT,      NULL,   0},
    {"ENABLE",      MCI_COMMAND_ENABLE,     MCI_COMMAND_ENABLE_SHIFT,       NULL,   0},
};

static const DebugRegField mci_respcmd_fields[] = {
    {"RESPCMD", MCI_RESPCMD_RESPCMD,    MCI_RESPCMD_RESPCMD_SHIFT,  NULL,   0},
};

static const DebugRegField mci_response0_fields[] = {
    {"STATUS",  MCI_RESPONSE0_STATUS,   MCI_RESPONSE0_STATUS_SHIFT, NULL,   0},
};

static const DebugRegField mci_response1_fields[] = {
    {"STATUS",  MCI_RESPONSE1_STATUS,   MCI_RESPONSE1_STATUS_SHIFT, NULL,   0},
};

static const DebugRegField mci_response2_fields[] = {
    {"STATUS",  MCI_RESPONSE2_STATUS,   MCI_RESPONSE2_STATUS_SHIFT, NULL,   0},
};

static const DebugRegField mci_response3_fields[] = {
    {"STATUS",  MCI_RESPONSE3_STATUS,   MCI_RESPONSE3_STATUS_SHIFT, NULL,   0},
};

static const DebugRegField mci_datatimer_fields[] = {
    {"DATATIME",    MCI_DATATIMER_DATATIME, MCI_DATATIMER_DATATIME_SHIFT,   NULL,   0},
};

static const DebugRegField mci_datalength_fields[] = {
    {"DATALENGTH",  MCI_DATALENGTH_DATALENGTH,  MCI_DATALENGTH_DATALENGTH_SHIFT,    NULL,   0},
};

static const DebugRegValue mci_mci_datactrl_direction_values[] = {
    {"WRITE",   MCI_DATACTRL_DIRECTION_WRITE},
    {"READ",    MCI_DATACTRL_DIRECTION_READ},
};

static const DebugRegValue mci_mci_datactrl_mode_values[] = {
    {"BLOCK",   MCI_DATACTRL_MODE_BLOCK},
    {"STREAM",  MCI_DATACTRL_MODE_STREAM},
};

static const DebugRegField mci_datactrl_fields[] = {
    {"ENABLE",      MCI_DATACTRL_ENABLE,    MCI_DATACTRL_ENABLE_SHIFT,      NULL,                               0},
    {"DIRECTION",   MCI_DATACTRL_DIRECTION, MCI_DATACTRL_DIRECTION_SHIFT,   mci_mci_datactrl_direction_values,  ARRAY_SIZE(mci_mci_datactrl_direction_values)},
    {"MODE",        MCI_DATACTRL_MODE,      MCI_DATACTRL_MODE_SHIFT,        mci_mci_datactrl_mode_values,       ARRAY_SIZE(mci_mci_datactrl_mode_values)},
    {"DMAENABLE",   MCI_DATACTRL_DMAENABLE, MCI_DATACTRL_DMAENABLE_SHIFT,   NULL,                               0},
    {"BLOCKSIZE",   MCI_DATACTRL_BLOCKSIZE, MCI_DATACTRL_BLOCKSIZE_SHIFT,   NULL,                               0},
};

static const DebugRegField mci_datacnt_fields[] = {
    {"DATACOUNT",   MCI_DATACNT_DATACOUNT,  MCI_DATACNT_DATACOUNT_SHIFT,    NULL,   0},
};

static const DebugRegField mci_status_fields[] = {
    {"CMDCRCFAIL",      MCI_STATUS_CMDCRCFAIL,      MCI_STATUS_CMDCRCFAIL_SHIFT,        NULL,   0},
    {"DATACRCFAIL",     MCI_STATUS_DATACRCFAIL,     MCI_STATUS_DATACRCFAIL_SHIFT,       NULL,   0},
    {"CMDTIMEOUT",      MCI_STATUS_CMDTIMEOUT,      MCI_STATUS_CMDTIMEOUT_SHIFT,        NULL,   0},
    {"DATATIMEOUT",     MCI_STATUS_DATATIMEOUT,     MCI_STATUS_DATATIMEOUT_SHIFT,       NULL,   0},
    {"TXUNDERRUN",      MCI_STATUS_TXUNDERRUN,      MCI_STATUS_TXUNDERRUN_SHIFT,        NULL,   0},
    {"RXOVERRUN",       MCI_STATUS_RXOVERRUN,       MCI_STATUS_RXOVERRUN_SHIFT,         NULL,   0},
    {"CMDRESPEND",      MCI_STATUS_CMDRESPEND,      MCI_STATUS_CMDRESPEND_SHIFT,        NULL,   0},
    {"CMDSENT",         MCI_STATUS_CMDSENT,         MCI_STATUS_CMDSENT_SHIFT,           NULL,   0},
    {"DATAEND",         MCI_STATUS_DATAEND,         MCI_STATUS_DATAEND_SHIFT,           NULL,   0},
    {"STARTBITERR",     MCI_STATUS_STARTBITERR,     MCI_STATUS_STARTBITERR_SHIFT,       NULL,   0},
    {"DATABLOCKEND",    MCI_STATUS_DATABLOCKEND,    MCI_STATUS_DATABLOCKEND_SHIFT,      NULL,   0},
    {"CMDACTIVE",       MCI_STATUS_CMDACTIVE,       MCI_STATUS_CMDACTIVE_SHIFT,         NULL,   0},
    {"TXACTIVE",        MCI_STATUS_TXACTIVE,        MCI_STATUS_TXACTIVE_SHIFT,          NULL,   0},
    {"RXACTIVE",        MCI_STATUS_RXACTIVE,        MCI_STATUS_RXACTIVE_SHIFT,          NULL,   0},
    {"TXFIFOHALFEMPTY", MCI_STATUS_TXFIFOHALFEMPTY, MCI_STATUS_TXFIFOHALFEMPTY_SHIFT,   NULL,   0},
    {"RXFIFOHALFFULL",  MCI_STATUS_RXFIFOHALFFULL,  MCI_STATUS_RXFIFOHALFFULL_SHIFT,    NULL,   0},
    {"TXFIFOFULL",      MCI_STATUS_TXFIFOFULL,      MCI_STATUS_TXFIFOFULL_SHIFT,        NULL,   0},
    {"RXFIFOFULL",      MCI_STATUS_RXFIFOFULL,      MCI_STATUS_RXFIFOFULL_SHIFT,        NULL,   0},
    {"TXFIFOEMPTY",     MCI_STATUS_TXFIFOEMPTY,     MCI_STATUS_TXFIFOEMPTY_SHIFT,       NULL,   0},
    {"RXFIFOEMPTY",     MCI_STATUS_RXFIFOEMPTY,     MCI_STATUS_RXFIFOEMPTY_SHIFT,       NULL,   0},
    {"TXDATAAVLBL",     MCI_STATUS_TXDATAAVLBL,     MCI_STATUS_TXDATAAVLBL_SHIFT,       NULL,   0},
    {"RXDATAAVLBL",     MCI_STATUS_RXDATAAVLBL,     MCI_STATUS_RXDATAAVLBL_SHIFT,       NULL,   0},
};

static const DebugRegField mci_clear_fields[] = {
    {"CMDCRCFAILCLR",   MCI_CLEAR_CMDCRCFAILCLR,    MCI_CLEAR_CMDCRCFAILCLR_SHIFT,      NULL,   0},
    {"DATACRCFAILCLR",  MCI_CLEAR_DATACRCFAILCLR,   MCI_CLEAR_DATACRCFAILCLR_SHIFT,     NULL,   0},
    {"CMDTIMEOUTCLR",   MCI_CLEAR_CMDTIMEOUTCLR,    MCI_CLEAR_CMDTIMEOUTCLR_SHIFT,      NULL,   0},
    {"DATATIMEOUTCLR",  MCI_CLEAR_DATATIMEOUTCLR,   MCI_CLEAR_DATATIMEOUTCLR_SHIFT,     NULL,   0},
    {"TXUNDERRUNCLR",   MCI_CLEAR_TXUNDERRUNCLR,    MCI_CLEAR_TXUNDERRUNCLR_SHIFT,      NULL,   0},
    {"RXOVERRUNCLR",    MCI_CLEAR_RXOVERRUNCLR,     MCI_CLEAR_RXOVERRUNCLR_SHIFT,       NULL,   0},
    {"CMDRESPENDCLR",   MCI_CLEAR_CMDRESPENDCLR,    MCI_CLEAR_CMDRESPENDCLR_SHIFT,      NULL,   0},
    {"CMDSENTCLR",      MCI_CLEAR_CMDSENTCLR,       MCI_CLEAR_CMDSENTCLR_SHIFT,         NULL,   0},
    {"DATAENDCLR",      MCI_CLEAR_DATAENDCLR,       MCI_CLEAR_DATAENDCLR_SHIFT,         NULL,   0},
    {"STARTBITERRCLR",  MCI_CLEAR_STARTBITERRCLR,   MCI_CLEAR_STARTBITERRCLR_SHIFT,     NULL,   0},
    {"DATABLOCKENDCLR", MCI_CLEAR_DATABLOCKENDCLR,  MCI_CLEAR_DATABLOCKENDCLR_SHIFT,    NULL,   0},
};

static const DebugRegField mci_mask0_fields[] = {
    {"CMDCRCFAIL",      MCI_MASK0_CMDCRCFAIL,       MCI_MASK0_CMDCRCFAIL_SHIFT,         NULL,   0},
    {"DATACRCFAIL",     MCI_MASK0_DATACRCFAIL,      MCI_MASK0_DATACRCFAIL_SHIFT,        NULL,   0},
    {"CMDTIMEOUT",      MCI_MASK0_CMDTIMEOUT,       MCI_MASK0_CMDTIMEOUT_SHIFT,         NULL,   0},
    {"DATATIMEOUT",     MCI_MASK0_DATATIMEOUT,      MCI_MASK0_DATATIMEOUT_SHIFT,        NULL,   0},
    {"TXUNDERRUN",      MCI_MASK0_TXUNDERRUN,       MCI_MASK0_TXUNDERRUN_SHIFT,         NULL,   0},
    {"RXOVERRUN",       MCI_MASK0_RXOVERRUN,        MCI_MASK0_RXOVERRUN_SHIFT,          NULL,   0},
    {"CMDRESPEND",      MCI_MASK0_CMDRESPEND,       MCI_MASK0_CMDRESPEND_SHIFT,         NULL,   0},
    {"CMDSENT",         MCI_MASK0_CMDSENT,          MCI_MASK0_CMDSENT_SHIFT,            NULL,   0},
    {"DATAEND",         MCI_MASK0_DATAEND,          MCI_MASK0_DATAEND_SHIFT,            NULL,   0},
    {"STARTBITERR",     MCI_MASK0_STARTBITERR,      MCI_MASK0_STARTBITERR_SHIFT,        NULL,   0},
    {"DATABLOCKEND",    MCI_MASK0_DATABLOCKEND,     MCI_MASK0_DATABLOCKEND_SHIFT,       NULL,   0},
    {"CMDACTIVE",       MCI_MASK0_CMDACTIVE,        MCI_MASK0_CMDACTIVE_SHIFT,          NULL,   0},
    {"TXACTIVE",        MCI_MASK0_TXACTIVE,         MCI_MASK0_TXACTIVE_SHIFT,           NULL,   0},
    {"RXACTIVE",        MCI_MASK0_RXACTIVE,         MCI_MASK0_RXACTIVE_SHIFT,           NULL,   0},
    {"TXFIFOHALFEMPTY", MCI_MASK0_TXFIFOHALFEMPTY,  MCI_MASK0_TXFIFOHALFEMPTY_SHIFT,    NULL,   0},
    {"RXFIFOHALFFULL",  MCI_MASK0_RXFIFOHALFFULL,   MCI_MASK0_RXFIFOHALFFULL_SHIFT,     NULL,   0},
    {"TXFIFOFULL",      MCI_MASK0_TXFIFOFULL,       MCI_MASK0_TXFIFOFULL_SHIFT,         NULL,   0},
    {"RXFIFOFULL",      MCI_MASK0_RXFIFOFULL,       MCI_MASK0_RXFIFOFULL_SHIFT,         NULL,   0},
    {"TXFIFOEMPTY",     MCI_MASK0_TXFIFOEMPTY,      MCI_MASK0_TXFIFOEMPTY_SHIFT,        NULL,   0},
    {"RXFIFOEMPTY",     MCI_MASK0_RXFIFOEMPTY,      MCI_MASK0_RXFIFOEMPTY_SHIFT,        NULL,   0},
    {"TXDATAAVLBL",     MCI_MASK0_TXDATAAVLBL,      MCI_MASK0_TXDATAAVLBL_SHIFT,        NULL,   0},
    {"RXDATAAVLBL",     MCI_MASK0_RXDATAAVLBL,      MCI_MASK0_RXDATAAVLBL_SHIFT,        NULL,   0},
};

static const DebugRegField mci_mask1_fields[] = {
    {"CMDCRCFAIL",      MCI_MASK1_CMDCRCFAIL,       MCI_MASK1_CMDCRCFAIL_SHIFT,         NULL,   0},
    {"DATACRCFAIL",     MCI_MASK1_DATACRCFAIL,      MCI_MASK1_DATACRCFAIL_SHIFT,        NULL,   0},
    {"CMDTIMEOUT",      MCI_MASK1_CMDTIMEOUT,       MCI_MASK1_CMDTIMEOUT_SHIFT,         NULL,   0},
    {"DATATIMEOUT",     MCI_MASK1_DATATIMEOUT,      MCI_MASK1_DATATIMEOUT_SHIFT,        NULL,   0},
    {"TXUNDERRUN",      MCI_MASK1_TXUNDERRUN,       MCI_MASK1_TXUNDERRUN_SHIFT,         NULL,   0},
    {"RXOVERRUN",       MCI_MASK1_RXOVERRUN,        MCI_MASK1_RXOVERRUN_SHIFT,          NULL,   0},
    {"CMDRESPEND",      MCI_MASK1_CMDRESPEND,       MCI_MASK1_CMDRESPEND_SHIFT,         NULL,   0},
    {"CMDSENT",         MCI_MASK1_CMDSENT,          MCI_MASK1_CMDSENT_SHIFT,            NULL,   0},
    {"DATAEND",         MCI_MASK1_DATAEND,          MCI_MASK1_DATAEND_SHIFT,            NULL,   0},
    {"STARTBITERR",     MCI_MASK1_STARTBITERR,      MCI_MASK1_STARTBITERR_SHIFT,        NULL,   0},
    {"DATABLOCKEND",    MCI_MASK1_DATABLOCKEND,     MCI_MASK1_DATABLOCKEND_SHIFT,       NULL,   0},
    {"CMDACTIVE",       MCI_MASK1_CMDACTIVE,        MCI_MASK1_CMDACTIVE_SHIFT,          NULL,   0},
    {"TXACTIVE",        MCI_MASK1_TXACTIVE,         MCI_MASK1_TXACTIVE_SHIFT,           NULL,   0},
    {"RXACTIVE",        MCI_MASK1_RXACTIVE,         MCI_MASK1_RXACTIVE_SHIFT,           NULL,   0},
    {"TXFIFOHALFEMPTY", MCI_MASK1_TXFIFOHALFEMPTY,  MCI_MASK1_TXFIFOHALFEMPTY_SHIFT,    NULL,   0},
    {"RXFIFOHALFFULL",  MCI_MASK1_RXFIFOHALFFULL,   MCI_MASK1_RXFIFOHALFFULL_SHIFT,     NULL,   0},
    {"TXFIFOFULL",      MCI_MASK1_TXFIFOFULL,       MCI_MASK1_TXFIFOFULL_SHIFT,         NULL,   0},
    {"RXFIFOFULL",      MCI_MASK1_RXFIFOFULL,       MCI_MASK1_RXFIFOFULL_SHIFT,         NULL,   0},
    {"TXFIFOEMPTY",     MCI_MASK1_TXFIFOEMPTY,      MCI_MASK1_TXFIFOEMPTY_SHIFT,        NULL,   0},
    {"RXFIFOEMPTY",     MCI_MASK1_RXFIFOEMPTY,      MCI_MASK1_RXFIFOEMPTY_SHIFT,        NULL,   0},
    {"TXDATAAVLBL",     MCI_MASK1_TXDATAAVLBL,      MCI_MASK1_TXDATAAVLBL_SHIFT,        NULL,   0},
    {"RXDATAAVLBL",     MCI_MASK1_RXDATAAVLBL,      MCI_MASK1_RXDATAAVLBL_SHIFT,        NULL,   0},
};

static const DebugRegField mci_select_fields[] = {
    {"SDCARD",  MCI_SELECT_SDCARD,  MCI_SELECT_SDCARD_SHIFT,    NULL,   0},
};

static const DebugRegField mci_fifocnt_fields[] = {
    {"DATACOUNT",   MCI_FIFOCNT_DATACOUNT,  MCI_FIFOCNT_DATACOUNT_SHIFT,    NULL,   0},
};

static const DebugRegField mci_fifo_fields[] = {
    {"DATA",    MCI_FIFO_DATA,  MCI_FIFO_DATA_SHIFT,    NULL,   0},
};

static const DebugRegValue mci_mci_tcr_fifotest_values[] = {
    {"NORMAL",      MCI_TCR_FIFOTEST_NORMAL},
    {"DIRECT",      MCI_TCR_FIFOTEST_DIRECT},
    {"RESERVED",    MCI_TCR_FIFOTEST_RESERVED},
    {"LOOPBACK",    MCI_TCR_FIFOTEST_LOOPBACK},
};

static const DebugRegField mci_tcr_fields[] = {
    {"ITEN",        MCI_TCR_ITEN,       MCI_TCR_ITEN_SHIFT,     NULL,                           0},
    {"FIFOTEST",    MCI_TCR_FIFOTEST,   MCI_TCR_FIFOTEST_SHIFT, mci_mci_tcr_fifotest_values,    ARRAY_SIZE(mci_mci_tcr_fifotest_values)},
    {"REGTEST",     MCI_TCR_REGTEST,    MCI_TCR_REGTEST_SHIFT,  NULL,                           0},
};

static const DebugRegField mci_itip_fields[] = {
    {"DMACLR",  MCI_ITIP_DMACLR,    MCI_ITIP_DMACLR_SHIFT,  NULL,   0},
    {"DATIN",   MCI_ITIP_DATIN,     MCI_ITIP_DATIN_SHIFT,   NULL,   0},
    {"CMDIN",   MCI_ITIP_CMDIN,     MCI_ITIP_CMDIN_SHIFT,   NULL,   0},
};

static const DebugRegField mci_itop_fields[] = {
    {"INTR0",       MCI_ITOP_INTR0,     MCI_ITOP_INTR0_SHIFT,       NULL,   0},
    {"INTR1",       MCI_ITOP_INTR1,     MCI_ITOP_INTR1_SHIFT,       NULL,   0},
    {"DMASREQ",     MCI_ITOP_DMASREQ,   MCI_ITOP_DMASREQ_SHIFT,     NULL,   0},
    {"DMABREQ",     MCI_ITOP_DMABREQ,   MCI_ITOP_DMABREQ_SHIFT,     NULL,   0},
    {"DMALSREQ",    MCI_ITOP_DMALSREQ,  MCI_ITOP_DMALSREQ_SHIFT,    NULL,   0},
    {"DMALBREQ",    MCI_ITOP_DMALBREQ,  MCI_ITOP_DMALBREQ_SHIFT,    NULL,   0},
    {"DATOUT",      MCI_ITOP_DATOUT,    MCI_ITOP_DATOUT_SHIFT,      NULL,   0},
    {"CMDOUT",      MCI_ITOP_CMDOUT,    MCI_ITOP_CMDOUT_SHIFT,      NULL,   0},
    {"POWER",       MCI_ITOP_POWER,     MCI_ITOP_POWER_SHIFT,       NULL,   0},
};

static const DebugRegField mci_periph_id0_fields[] = {
    {"PARTNUMBER0", AMBA_PERIPH_ID0_PARTNUMBER0,    AMBA_PERIPH_ID0_PARTNUMBER0_SHIFT,  NULL,   0},
};

static const DebugRegField mci_periph_id1_fields[] = {
    {"PARTNUMBER1", AMBA_PERIPH_ID1_PARTNUMBER1,    AMBA_PERIPH_ID1_PARTNUMBER1_SHIFT,  NULL,   0},
    {"DESIGNER0",   AMBA_PERIPH_ID1_DESIGNER0,      AMBA_PERIPH_ID1_DESIGNER0_SHIFT,    NULL,   0},
};

static const DebugRegField mci_periph_id2_fields[] = {
    {"DESIGNER1",   AMBA_PERIPH_ID2_DESIGNER1,  AMBA_PERIPH_ID2_DESIGNER1_SHIFT,    NULL,   0},
    {"REVISION",    AMBA_PERIPH_ID2_REVISION,   AMBA_PERIPH_ID2_REVISION_SHIFT,     NULL,   0},
};

static const DebugRegField mci_periph_id3_fields[] = {
    {"CONFIGURATION",   AMBA_PERIPH_ID3_CONFIGURATION,  AMBA_PERIPH_ID3_CONFIGURATION_SHIFT,    NULL,   0},
};

static const DebugReg mci_regs[] = {
    {"POWER",       MCI_POWER,      mci_power_fields,       ARRAY_SIZE(mci_power_fields)},
    {"CLOCK",       MCI_CLOCK,      mci_clock_fields,       ARRAY_SIZE(mci_clock_fields)},
    {"ARGUMENT",    MCI_ARGUMENT,   mci_argument_fields,    ARRAY_SIZE(mci_argument_fields)},
    {"COMMAND",     MCI_COMMAND,    mci_command_fields,     ARRAY_SIZE(mci_command_fields)},
    {"RESPCMD",     MCI_RESPCMD,    mci_respcmd_fields,     ARRAY_SIZE(mci_respcmd_fields)},
    {"RESPONSE0",   MCI_RESPONSE0,  mci_response0_fields,   ARRAY_SIZE(mci_response0_fields)},
    {"RESPONSE1",   MCI_RESPONSE1,  mci_response1_fields,   ARRAY_SIZE(mci_response1_fields)},
    {"RESPONSE2",   MCI_RESPONSE2,  mci_response2_fields,   ARRAY_SIZE(mci_response2_fields)},
    {"RESPONSE3",   MCI_RESPONSE3,  mci_response3_fields,   ARRAY_SIZE(mci_response3_fields)},
    {"DATATIMER",   MCI_DATATIMER,  mci_datatimer_fields,   ARRAY_SIZE(mci_datatimer_fields)},
    {"DATALENGTH",  MCI_DATALENGTH, mci_datalength_fields,  ARRAY_SIZE(mci_datalength_fields)},
    {"DATACTRL",    MCI_DATACTRL,   mci_datactrl_fields,    ARRAY_SIZE(mci_datactrl_fields)},
    {"DATACNT",     MCI_DATACNT,    mci_datacnt_fields,     ARRAY_SIZE(mci_datacnt_fields)},
    {"STATUS",      MCI_STATUS,     mci_status_fields,      ARRAY_SIZE(mci_status_fields)},
    {"CLEAR",       MCI_CLEAR,      mci_clear_fields,       ARRAY_SIZE(mci_clear_fields)},
    {"MASK0",       MCI_MASK0,      mci_mask0_fields,       ARRAY_SIZE(mci_mask0_fields)},
    {"MASK1",       MCI_MASK1,      mci_mask1_fields,       ARRAY_SIZE(mci_mask1_fields)},
    {"SELECT",      MCI_SELECT,     mci_select_fields,      ARRAY_SIZE(mci_select_fields)},
    {"FIFOCNT",     MCI_FIFOCNT,    mci_fifocnt_fields,     ARRAY_SIZE(mci_fifocnt_fields)},
    {"FIFO0",       MCI_FIFO0,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO1",       MCI_FIFO1,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO2",       MCI_FIFO2,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO3",       MCI_FIFO3,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO4",       MCI_FIFO4,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO5",       MCI_FIFO5,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO6",       MCI_FIFO6,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO7",       MCI_FIFO7,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO8",       MCI_FIFO8,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO9",       MCI_FIFO9,      mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO10",      MCI_FIFO10,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO11",      MCI_FIFO11,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO12",      MCI_FIFO12,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO13",      MCI_FIFO13,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO14",      MCI_FIFO14,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"FIFO15",      MCI_FIFO15,     mci_fifo_fields,        ARRAY_SIZE(mci_fifo_fields)},
    {"TCR",         MCI_TCR,        mci_tcr_fields,         ARRAY_SIZE(mci_tcr_fields)},
    {"ITIP",        MCI_ITIP,       mci_itip_fields,        ARRAY_SIZE(mci_itip_fields)},
    {"ITOP",        MCI_ITOP,       mci_itop_fields,        ARRAY_SIZE(mci_itop_fields)},
    {"PERIPH_ID0",  MCI_PERIPH_ID0, mci_periph_id0_fields,  ARRAY_SIZE(mci_periph_id0_fields)},
    {"PERIPH_ID1",  MCI_PERIPH_ID1, mci_periph_id1_fields,  ARRAY_SIZE(mci_periph_id1_fields)},
    {"PERIPH_ID2",  MCI_PERIPH_ID2, mci_periph_id2_fields,  ARRAY_SIZE(mci_periph_id2_fields)},
    {"PERIPH_ID3",  MCI_PERIPH_ID3, mci_periph_id3_fields,  ARRAY_SIZE(mci_periph_id3_fields)},
    {"PCELL_ID0",   MCI_PCELL_ID0,  NULL,                   0},
    {"PCELL_ID1",   MCI_PCELL_ID1,  NULL,                   0},
    {"PCELL_ID2",   MCI_PCELL_ID2,  NULL,                   0},
    {"PCELL_ID3",   MCI_PCELL_ID3,  NULL,                   0},
};

const DebugRegs pl180_mci_debug_regs = {
    .regs = mci_regs,
    .count = ARRAY_SIZE(mci_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
