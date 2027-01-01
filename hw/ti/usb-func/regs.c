#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField usb_func_rev_fields[] = {
    {"Rev_nb",  USB_FUNC_REV_Rev_nb,    USB_FUNC_REV_Rev_nb_SHIFT,  NULL,   0},
};

static const DebugRegValue usb_func_usb_func_ep_num_ep_dir_values[] = {
    {"OUT", USB_FUNC_EP_NUM_EP_Dir_OUT},
    {"IN",  USB_FUNC_EP_NUM_EP_Dir_IN},
};

static const DebugRegField usb_func_ep_num_fields[] = {
    {"EP_Num",      USB_FUNC_EP_NUM_EP_Num,     USB_FUNC_EP_NUM_EP_Num_SHIFT,       NULL,                                   0},
    {"EP_Dir",      USB_FUNC_EP_NUM_EP_Dir,     USB_FUNC_EP_NUM_EP_Dir_SHIFT,       usb_func_usb_func_ep_num_ep_dir_values, ARRAY_SIZE(usb_func_usb_func_ep_num_ep_dir_values)},
    {"EP_Sel",      USB_FUNC_EP_NUM_EP_Sel,     USB_FUNC_EP_NUM_EP_Sel_SHIFT,       NULL,                                   0},
    {"Setup_Sel",   USB_FUNC_EP_NUM_Setup_Sel,  USB_FUNC_EP_NUM_Setup_Sel_SHIFT,    NULL,                                   0},
};

static const DebugRegField usb_func_ctrl_fields[] = {
    {"Reset_EP",    USB_FUNC_CTRL_Reset_EP,     USB_FUNC_CTRL_Reset_EP_SHIFT,       NULL,   0},
    {"Clr_EP",      USB_FUNC_CTRL_Clr_EP,       USB_FUNC_CTRL_Clr_EP_SHIFT,         NULL,   0},
    {"Set_FIFO_En", USB_FUNC_CTRL_Set_FIFO_En,  USB_FUNC_CTRL_Set_FIFO_En_SHIFT,    NULL,   0},
    {"Set_Halt",    USB_FUNC_CTRL_Set_Halt,     USB_FUNC_CTRL_Set_Halt_SHIFT,       NULL,   0},
    {"Clr_Halt",    USB_FUNC_CTRL_Clr_Halt,     USB_FUNC_CTRL_Clr_Halt_SHIFT,       NULL,   0},
};

static const DebugRegField usb_func_stat_flg_fields[] = {
    {"Non_ISO_FIFO_Full",   USB_FUNC_STAT_FLG_Non_ISO_FIFO_Full,    USB_FUNC_STAT_FLG_Non_ISO_FIFO_Full_SHIFT,  NULL,   0},
    {"Non_ISO_FIFO_Empty",  USB_FUNC_STAT_FLG_Non_ISO_FIFO_Empty,   USB_FUNC_STAT_FLG_Non_ISO_FIFO_Empty_SHIFT, NULL,   0},
    {"FIFO_En",             USB_FUNC_STAT_FLG_FIFO_En,              USB_FUNC_STAT_FLG_FIFO_En_SHIFT,            NULL,   0},
    {"ACK",                 USB_FUNC_STAT_FLG_ACK,                  USB_FUNC_STAT_FLG_ACK_SHIFT,                NULL,   0},
    {"NAK",                 USB_FUNC_STAT_FLG_NAK,                  USB_FUNC_STAT_FLG_NAK_SHIFT,                NULL,   0},
    {"STALL",               USB_FUNC_STAT_FLG_STALL,                USB_FUNC_STAT_FLG_STALL_SHIFT,              NULL,   0},
    {"EP_Halted",           USB_FUNC_STAT_FLG_EP_Halted,            USB_FUNC_STAT_FLG_EP_Halted_SHIFT,          NULL,   0},
    {"ISO_FIFO_Full",       USB_FUNC_STAT_FLG_ISO_FIFO_Full,        USB_FUNC_STAT_FLG_ISO_FIFO_Full_SHIFT,      NULL,   0},
    {"ISO_FIFO_Empty",      USB_FUNC_STAT_FLG_ISO_FIFO_Empty,       USB_FUNC_STAT_FLG_ISO_FIFO_Empty_SHIFT,     NULL,   0},
    {"ISO_Err",             USB_FUNC_STAT_FLG_ISO_Err,              USB_FUNC_STAT_FLG_ISO_Err_SHIFT,            NULL,   0},
    {"Data_Flush",          USB_FUNC_STAT_FLG_Data_Flush,           USB_FUNC_STAT_FLG_Data_Flush_SHIFT,         NULL,   0},
    {"Miss_In",             USB_FUNC_STAT_FLG_Miss_In,              USB_FUNC_STAT_FLG_Miss_In_SHIFT,            NULL,   0},
};

static const DebugRegField usb_func_rxfstat_fields[] = {
    {"RXF_Count",   USB_FUNC_RXFSTAT_RXF_Count, USB_FUNC_RXFSTAT_RXF_Count_SHIFT,   NULL,   0},
};

static const DebugRegValue usb_func_usb_func_syscon1_self_pwr_values[] = {
    {"BUS_POWERED",     USB_FUNC_SYSCON1_Self_Pwr_BUS_POWERED},
    {"SELF_POWERED",    USB_FUNC_SYSCON1_Self_Pwr_SELF_POWERED},
};

static const DebugRegField usb_func_syscon1_fields[] = {
    {"Pullup_En",   USB_FUNC_SYSCON1_Pullup_En, USB_FUNC_SYSCON1_Pullup_En_SHIFT,   NULL,                                       0},
    {"SOFF_Dis",    USB_FUNC_SYSCON1_SOFF_Dis,  USB_FUNC_SYSCON1_SOFF_Dis_SHIFT,    NULL,                                       0},
    {"Self_Pwr",    USB_FUNC_SYSCON1_Self_Pwr,  USB_FUNC_SYSCON1_Self_Pwr_SHIFT,    usb_func_usb_func_syscon1_self_pwr_values,  ARRAY_SIZE(usb_func_usb_func_syscon1_self_pwr_values)},
    {"Nak_En",      USB_FUNC_SYSCON1_Nak_En,    USB_FUNC_SYSCON1_Nak_En_SHIFT,      NULL,                                       0},
    {"Cfg_Lock",    USB_FUNC_SYSCON1_Cfg_Lock,  USB_FUNC_SYSCON1_Cfg_Lock_SHIFT,    NULL,                                       0},
};

static const DebugRegField usb_func_syscon2_fields[] = {
    {"Clr_Cfg",     USB_FUNC_SYSCON2_Clr_Cfg,   USB_FUNC_SYSCON2_Clr_Cfg_SHIFT,     NULL,   0},
    {"Dev_Cfg",     USB_FUNC_SYSCON2_Dev_Cfg,   USB_FUNC_SYSCON2_Dev_Cfg_SHIFT,     NULL,   0},
    {"Stall_Cmd",   USB_FUNC_SYSCON2_Stall_Cmd, USB_FUNC_SYSCON2_Stall_Cmd_SHIFT,   NULL,   0},
    {"Rmt_Wkp",     USB_FUNC_SYSCON2_Rmt_Wkp,   USB_FUNC_SYSCON2_Rmt_Wkp_SHIFT,     NULL,   0},
};

static const DebugRegField usb_func_devstat_fields[] = {
    {"ATT",         USB_FUNC_DEVSTAT_ATT,       USB_FUNC_DEVSTAT_ATT_SHIFT,         NULL,   0},
    {"DEF",         USB_FUNC_DEVSTAT_DEF,       USB_FUNC_DEVSTAT_DEF_SHIFT,         NULL,   0},
    {"ADD",         USB_FUNC_DEVSTAT_ADD,       USB_FUNC_DEVSTAT_ADD_SHIFT,         NULL,   0},
    {"CFG",         USB_FUNC_DEVSTAT_CFG,       USB_FUNC_DEVSTAT_CFG_SHIFT,         NULL,   0},
    {"SUS",         USB_FUNC_DEVSTAT_SUS,       USB_FUNC_DEVSTAT_SUS_SHIFT,         NULL,   0},
    {"USB_Reset",   USB_FUNC_DEVSTAT_USB_Reset, USB_FUNC_DEVSTAT_USB_Reset_SHIFT,   NULL,   0},
    {"R_WK_OK",     USB_FUNC_DEVSTAT_R_WK_OK,   USB_FUNC_DEVSTAT_R_WK_OK_SHIFT,     NULL,   0},
};

static const DebugRegField usb_func_sof_fields[] = {
    {"TS",      USB_FUNC_SOF_TS,        USB_FUNC_SOF_TS_SHIFT,      NULL,   0},
    {"TS_OK",   USB_FUNC_SOF_TS_OK,     USB_FUNC_SOF_TS_OK_SHIFT,   NULL,   0},
    {"FT_Lock", USB_FUNC_SOF_FT_Lock,   USB_FUNC_SOF_FT_Lock_SHIFT, NULL,   0},
};

static const DebugRegField usb_func_irq_en_fields[] = {
    {"EP0_IE",      USB_FUNC_IRQ_EN_EP0_IE,     USB_FUNC_IRQ_EN_EP0_IE_SHIFT,       NULL,   0},
    {"DS_Chg_IE",   USB_FUNC_IRQ_EN_DS_Chg_IE,  USB_FUNC_IRQ_EN_DS_Chg_IE_SHIFT,    NULL,   0},
    {"EPn_TX_IE",   USB_FUNC_IRQ_EN_EPn_TX_IE,  USB_FUNC_IRQ_EN_EPn_TX_IE_SHIFT,    NULL,   0},
    {"EPn_RX_IE",   USB_FUNC_IRQ_EN_EPn_RX_IE,  USB_FUNC_IRQ_EN_EPn_RX_IE_SHIFT,    NULL,   0},
    {"SOF_IE",      USB_FUNC_IRQ_EN_SOF_IE,     USB_FUNC_IRQ_EN_SOF_IE_SHIFT,       NULL,   0},
};

static const DebugRegField usb_func_dma_irq_en_fields[] = {
    {"RX0_EOT_IE",  USB_FUNC_DMA_IRQ_EN_RX0_EOT_IE,     USB_FUNC_DMA_IRQ_EN_RX0_EOT_IE_SHIFT,   NULL,   0},
    {"RX0_Cnt_IE",  USB_FUNC_DMA_IRQ_EN_RX0_Cnt_IE,     USB_FUNC_DMA_IRQ_EN_RX0_Cnt_IE_SHIFT,   NULL,   0},
    {"TX0_Done_IE", USB_FUNC_DMA_IRQ_EN_TX0_Done_IE,    USB_FUNC_DMA_IRQ_EN_TX0_Done_IE_SHIFT,  NULL,   0},
    {"RX1_EOT_IE",  USB_FUNC_DMA_IRQ_EN_RX1_EOT_IE,     USB_FUNC_DMA_IRQ_EN_RX1_EOT_IE_SHIFT,   NULL,   0},
    {"RX1_Cnt_IE",  USB_FUNC_DMA_IRQ_EN_RX1_Cnt_IE,     USB_FUNC_DMA_IRQ_EN_RX1_Cnt_IE_SHIFT,   NULL,   0},
    {"TX1_Done_IE", USB_FUNC_DMA_IRQ_EN_TX1_Done_IE,    USB_FUNC_DMA_IRQ_EN_TX1_Done_IE_SHIFT,  NULL,   0},
    {"RX2_EOT_IE",  USB_FUNC_DMA_IRQ_EN_RX2_EOT_IE,     USB_FUNC_DMA_IRQ_EN_RX2_EOT_IE_SHIFT,   NULL,   0},
    {"RX2_Cnt_IE",  USB_FUNC_DMA_IRQ_EN_RX2_Cnt_IE,     USB_FUNC_DMA_IRQ_EN_RX2_Cnt_IE_SHIFT,   NULL,   0},
    {"TX2_Done_IE", USB_FUNC_DMA_IRQ_EN_TX2_Done_IE,    USB_FUNC_DMA_IRQ_EN_TX2_Done_IE_SHIFT,  NULL,   0},
};

static const DebugRegField usb_func_irq_src_fields[] = {
    {"EP0_TX",      USB_FUNC_IRQ_SRC_EP0_TX,    USB_FUNC_IRQ_SRC_EP0_TX_SHIFT,      NULL,   0},
    {"EP0_RX",      USB_FUNC_IRQ_SRC_EP0_RX,    USB_FUNC_IRQ_SRC_EP0_RX_SHIFT,      NULL,   0},
    {"Setup",       USB_FUNC_IRQ_SRC_Setup,     USB_FUNC_IRQ_SRC_Setup_SHIFT,       NULL,   0},
    {"DS_Chg",      USB_FUNC_IRQ_SRC_DS_Chg,    USB_FUNC_IRQ_SRC_DS_Chg_SHIFT,      NULL,   0},
    {"EPn_TX",      USB_FUNC_IRQ_SRC_EPn_TX,    USB_FUNC_IRQ_SRC_EPn_TX_SHIFT,      NULL,   0},
    {"EPn_RX",      USB_FUNC_IRQ_SRC_EPn_RX,    USB_FUNC_IRQ_SRC_EPn_RX_SHIFT,      NULL,   0},
    {"SOF",         USB_FUNC_IRQ_SRC_SOF,       USB_FUNC_IRQ_SRC_SOF_SHIFT,         NULL,   0},
    {"RXn_EOT",     USB_FUNC_IRQ_SRC_RXn_EOT,   USB_FUNC_IRQ_SRC_RXn_EOT_SHIFT,     NULL,   0},
    {"RXn_Cnt",     USB_FUNC_IRQ_SRC_RXn_Cnt,   USB_FUNC_IRQ_SRC_RXn_Cnt_SHIFT,     NULL,   0},
    {"TXn_Done",    USB_FUNC_IRQ_SRC_TXn_Done,  USB_FUNC_IRQ_SRC_TXn_Done_SHIFT,    NULL,   0},
};

static const DebugRegValue usb_func_usb_func_epn_stat_epn_tx_it_src_values[] = {
    {"NONE",    USB_FUNC_EPN_STAT_EPn_TX_IT_src_NONE},
};

static const DebugRegValue usb_func_usb_func_epn_stat_epn_rx_it_src_values[] = {
    {"NONE",    USB_FUNC_EPN_STAT_EPn_RX_IT_src_NONE},
};

static const DebugRegField usb_func_epn_stat_fields[] = {
    {"EPn_TX_IT_src",   USB_FUNC_EPN_STAT_EPn_TX_IT_src,    USB_FUNC_EPN_STAT_EPn_TX_IT_src_SHIFT,  usb_func_usb_func_epn_stat_epn_tx_it_src_values,    ARRAY_SIZE(usb_func_usb_func_epn_stat_epn_tx_it_src_values)},
    {"EPn_RX_IT_src",   USB_FUNC_EPN_STAT_EPn_RX_IT_src,    USB_FUNC_EPN_STAT_EPn_RX_IT_src_SHIFT,  usb_func_usb_func_epn_stat_epn_rx_it_src_values,    ARRAY_SIZE(usb_func_usb_func_epn_stat_epn_rx_it_src_values)},
};

static const DebugRegValue usb_func_usb_func_dman_stat_dman_tx_it_src_values[] = {
    {"NONE",    USB_FUNC_DMAN_STAT_DMAn_TX_IT_src_NONE},
};

static const DebugRegValue usb_func_usb_func_dman_stat_dman_rx_it_src_values[] = {
    {"NONE",    USB_FUNC_DMAN_STAT_DMAn_RX_IT_src_NONE},
};

static const DebugRegField usb_func_dman_stat_fields[] = {
    {"DMAn_TX_IT_src",  USB_FUNC_DMAN_STAT_DMAn_TX_IT_src,  USB_FUNC_DMAN_STAT_DMAn_TX_IT_src_SHIFT,    usb_func_usb_func_dman_stat_dman_tx_it_src_values,  ARRAY_SIZE(usb_func_usb_func_dman_stat_dman_tx_it_src_values)},
    {"DMAn_RX_IT_src",  USB_FUNC_DMAN_STAT_DMAn_RX_IT_src,  USB_FUNC_DMAN_STAT_DMAn_RX_IT_src_SHIFT,    usb_func_usb_func_dman_stat_dman_rx_it_src_values,  ARRAY_SIZE(usb_func_usb_func_dman_stat_dman_rx_it_src_values)},
    {"DMAn_RX_SB",      USB_FUNC_DMAN_STAT_DMAn_RX_SB,      USB_FUNC_DMAN_STAT_DMAn_RX_SB_SHIFT,        NULL,                                               0},
};

static const DebugRegValue usb_func_usb_func_rxdma_cfg_rxdma0_ep_values[] = {
    {"DISABLED",    USB_FUNC_RXDMA_CFG_RXDMA0_EP_DISABLED},
};

static const DebugRegValue usb_func_usb_func_rxdma_cfg_rxdma1_ep_values[] = {
    {"DISABLED",    USB_FUNC_RXDMA_CFG_RXDMA1_EP_DISABLED},
};

static const DebugRegValue usb_func_usb_func_rxdma_cfg_rxdma2_ep_values[] = {
    {"DISABLED",    USB_FUNC_RXDMA_CFG_RXDMA2_EP_DISABLED},
};

static const DebugRegField usb_func_rxdma_cfg_fields[] = {
    {"RXDMA0_EP",   USB_FUNC_RXDMA_CFG_RXDMA0_EP,   USB_FUNC_RXDMA_CFG_RXDMA0_EP_SHIFT, usb_func_usb_func_rxdma_cfg_rxdma0_ep_values,   ARRAY_SIZE(usb_func_usb_func_rxdma_cfg_rxdma0_ep_values)},
    {"RXDMA1_EP",   USB_FUNC_RXDMA_CFG_RXDMA1_EP,   USB_FUNC_RXDMA_CFG_RXDMA1_EP_SHIFT, usb_func_usb_func_rxdma_cfg_rxdma1_ep_values,   ARRAY_SIZE(usb_func_usb_func_rxdma_cfg_rxdma1_ep_values)},
    {"RXDMA2_EP",   USB_FUNC_RXDMA_CFG_RXDMA2_EP,   USB_FUNC_RXDMA_CFG_RXDMA2_EP_SHIFT, usb_func_usb_func_rxdma_cfg_rxdma2_ep_values,   ARRAY_SIZE(usb_func_usb_func_rxdma_cfg_rxdma2_ep_values)},
};

static const DebugRegValue usb_func_usb_func_txdma_cfg_txdma0_ep_values[] = {
    {"DISABLED",    USB_FUNC_TXDMA_CFG_TXDMA0_EP_DISABLED},
};

static const DebugRegValue usb_func_usb_func_txdma_cfg_txdma1_ep_values[] = {
    {"DISABLED",    USB_FUNC_TXDMA_CFG_TXDMA1_EP_DISABLED},
};

static const DebugRegValue usb_func_usb_func_txdma_cfg_txdma2_ep_values[] = {
    {"DISABLED",    USB_FUNC_TXDMA_CFG_TXDMA2_EP_DISABLED},
};

static const DebugRegField usb_func_txdma_cfg_fields[] = {
    {"TXDMA0_EP",   USB_FUNC_TXDMA_CFG_TXDMA0_EP,   USB_FUNC_TXDMA_CFG_TXDMA0_EP_SHIFT, usb_func_usb_func_txdma_cfg_txdma0_ep_values,   ARRAY_SIZE(usb_func_usb_func_txdma_cfg_txdma0_ep_values)},
    {"TXDMA1_EP",   USB_FUNC_TXDMA_CFG_TXDMA1_EP,   USB_FUNC_TXDMA_CFG_TXDMA1_EP_SHIFT, usb_func_usb_func_txdma_cfg_txdma1_ep_values,   ARRAY_SIZE(usb_func_usb_func_txdma_cfg_txdma1_ep_values)},
    {"TXDMA2_EP",   USB_FUNC_TXDMA_CFG_TXDMA2_EP,   USB_FUNC_TXDMA_CFG_TXDMA2_EP_SHIFT, usb_func_usb_func_txdma_cfg_txdma2_ep_values,   ARRAY_SIZE(usb_func_usb_func_txdma_cfg_txdma2_ep_values)},
};

static const DebugRegValue usb_func_usb_func_txdma_txn_eot_values[] = {
    {"BUFFERS", USB_FUNC_TXDMA_TXn_EOT_BUFFERS},
    {"BYTES",   USB_FUNC_TXDMA_TXn_EOT_BYTES},
};

static const DebugRegField usb_func_txdma_fields[] = {
    {"TXn_TSC",     USB_FUNC_TXDMA_TXn_TSC,     USB_FUNC_TXDMA_TXn_TSC_SHIFT,   NULL,                                   0},
    {"TXn_Start",   USB_FUNC_TXDMA_TXn_Start,   USB_FUNC_TXDMA_TXn_Start_SHIFT, NULL,                                   0},
    {"TXn_EOT",     USB_FUNC_TXDMA_TXn_EOT,     USB_FUNC_TXDMA_TXn_EOT_SHIFT,   usb_func_usb_func_txdma_txn_eot_values, ARRAY_SIZE(usb_func_usb_func_txdma_txn_eot_values)},
};

static const DebugRegField usb_func_rxdma_fields[] = {
    {"RXn_TC",      USB_FUNC_RXDMA_RXn_TC,      USB_FUNC_RXDMA_RXn_TC_SHIFT,    NULL,   0},
    {"RXn_Stop",    USB_FUNC_RXDMA_RXn_Stop,    USB_FUNC_RXDMA_RXn_Stop_SHIFT,  NULL,   0},
};

static const DebugRegValue usb_func_usb_func_ep0_ep0_size_values[] = {
    {"BYTES_8",     USB_FUNC_EP0_EP0_Size_BYTES_8},
    {"BYTES_16",    USB_FUNC_EP0_EP0_Size_BYTES_16},
    {"BYTES_32",    USB_FUNC_EP0_EP0_Size_BYTES_32},
    {"BYTES_64",    USB_FUNC_EP0_EP0_Size_BYTES_64},
};

static const DebugRegField usb_func_ep0_fields[] = {
    {"EP0_ptr",     USB_FUNC_EP0_EP0_ptr,   USB_FUNC_EP0_EP0_ptr_SHIFT,     NULL,                                   0},
    {"EP0_Size",    USB_FUNC_EP0_EP0_Size,  USB_FUNC_EP0_EP0_Size_SHIFT,    usb_func_usb_func_ep0_ep0_size_values,  ARRAY_SIZE(usb_func_usb_func_ep0_ep0_size_values)},
};

static const DebugRegValue usb_func_usb_func_ep_rx_epn_rx_size_values[] = {
    {"BYTES_8",     USB_FUNC_EP_RX_EPn_RX_Size_BYTES_8},
    {"BYTES_16",    USB_FUNC_EP_RX_EPn_RX_Size_BYTES_16},
    {"BYTES_32",    USB_FUNC_EP_RX_EPn_RX_Size_BYTES_32},
    {"BYTES_64",    USB_FUNC_EP_RX_EPn_RX_Size_BYTES_64},
};

static const DebugRegField usb_func_ep_rx_fields[] = {
    {"EPn_RX_ptr",      USB_FUNC_EP_RX_EPn_RX_ptr,      USB_FUNC_EP_RX_EPn_RX_ptr_SHIFT,    NULL,                                       0},
    {"EPn_RX_Iso",      USB_FUNC_EP_RX_EPn_RX_Iso,      USB_FUNC_EP_RX_EPn_RX_Iso_SHIFT,    NULL,                                       0},
    {"EPn_RX_Size",     USB_FUNC_EP_RX_EPn_RX_Size,     USB_FUNC_EP_RX_EPn_RX_Size_SHIFT,   usb_func_usb_func_ep_rx_epn_rx_size_values, ARRAY_SIZE(usb_func_usb_func_ep_rx_epn_rx_size_values)},
    {"EPn_RX_Db",       USB_FUNC_EP_RX_EPn_RX_Db,       USB_FUNC_EP_RX_EPn_RX_Db_SHIFT,     NULL,                                       0},
    {"EPn_RX_Valid",    USB_FUNC_EP_RX_EPn_RX_Valid,    USB_FUNC_EP_RX_EPn_RX_Valid_SHIFT,  NULL,                                       0},
};

static const DebugRegValue usb_func_usb_func_ep_tx_epn_tx_size_values[] = {
    {"BYTES_8",     USB_FUNC_EP_TX_EPn_TX_Size_BYTES_8},
    {"BYTES_16",    USB_FUNC_EP_TX_EPn_TX_Size_BYTES_16},
    {"BYTES_32",    USB_FUNC_EP_TX_EPn_TX_Size_BYTES_32},
    {"BYTES_64",    USB_FUNC_EP_TX_EPn_TX_Size_BYTES_64},
};

static const DebugRegField usb_func_ep_tx_fields[] = {
    {"EPn_TX_ptr",      USB_FUNC_EP_TX_EPn_TX_ptr,      USB_FUNC_EP_TX_EPn_TX_ptr_SHIFT,    NULL,                                       0},
    {"EPn_TX_Iso",      USB_FUNC_EP_TX_EPn_TX_Iso,      USB_FUNC_EP_TX_EPn_TX_Iso_SHIFT,    NULL,                                       0},
    {"EPn_TX_Size",     USB_FUNC_EP_TX_EPn_TX_Size,     USB_FUNC_EP_TX_EPn_TX_Size_SHIFT,   usb_func_usb_func_ep_tx_epn_tx_size_values, ARRAY_SIZE(usb_func_usb_func_ep_tx_epn_tx_size_values)},
    {"EPn_TX_Db",       USB_FUNC_EP_TX_EPn_TX_Db,       USB_FUNC_EP_TX_EPn_TX_Db_SHIFT,     NULL,                                       0},
    {"EPn_TX_Valid",    USB_FUNC_EP_TX_EPn_TX_Valid,    USB_FUNC_EP_TX_EPn_TX_Valid_SHIFT,  NULL,                                       0},
};

static const DebugReg usb_func_regs[] = {
    {"REV",         USB_FUNC_REV,           usb_func_rev_fields,        ARRAY_SIZE(usb_func_rev_fields)},
    {"EP_NUM",      USB_FUNC_EP_NUM,        usb_func_ep_num_fields,     ARRAY_SIZE(usb_func_ep_num_fields)},
    {"DATA",        USB_FUNC_DATA,          NULL,                       0},
    {"CTRL",        USB_FUNC_CTRL,          usb_func_ctrl_fields,       ARRAY_SIZE(usb_func_ctrl_fields)},
    {"STAT_FLG",    USB_FUNC_STAT_FLG,      usb_func_stat_flg_fields,   ARRAY_SIZE(usb_func_stat_flg_fields)},
    {"RXFSTAT",     USB_FUNC_RXFSTAT,       usb_func_rxfstat_fields,    ARRAY_SIZE(usb_func_rxfstat_fields)},
    {"SYSCON1",     USB_FUNC_SYSCON1,       usb_func_syscon1_fields,    ARRAY_SIZE(usb_func_syscon1_fields)},
    {"SYSCON2",     USB_FUNC_SYSCON2,       usb_func_syscon2_fields,    ARRAY_SIZE(usb_func_syscon2_fields)},
    {"DEVSTAT",     USB_FUNC_DEVSTAT,       usb_func_devstat_fields,    ARRAY_SIZE(usb_func_devstat_fields)},
    {"SOF",         USB_FUNC_SOF,           usb_func_sof_fields,        ARRAY_SIZE(usb_func_sof_fields)},
    {"IRQ_EN",      USB_FUNC_IRQ_EN,        usb_func_irq_en_fields,     ARRAY_SIZE(usb_func_irq_en_fields)},
    {"DMA_IRQ_EN",  USB_FUNC_DMA_IRQ_EN,    usb_func_dma_irq_en_fields, ARRAY_SIZE(usb_func_dma_irq_en_fields)},
    {"IRQ_SRC",     USB_FUNC_IRQ_SRC,       usb_func_irq_src_fields,    ARRAY_SIZE(usb_func_irq_src_fields)},
    {"EPN_STAT",    USB_FUNC_EPN_STAT,      usb_func_epn_stat_fields,   ARRAY_SIZE(usb_func_epn_stat_fields)},
    {"DMAN_STAT",   USB_FUNC_DMAN_STAT,     usb_func_dman_stat_fields,  ARRAY_SIZE(usb_func_dman_stat_fields)},
    {"RXDMA_CFG",   USB_FUNC_RXDMA_CFG,     usb_func_rxdma_cfg_fields,  ARRAY_SIZE(usb_func_rxdma_cfg_fields)},
    {"TXDMA_CFG",   USB_FUNC_TXDMA_CFG,     usb_func_txdma_cfg_fields,  ARRAY_SIZE(usb_func_txdma_cfg_fields)},
    {"DATA_DMA",    USB_FUNC_DATA_DMA,      NULL,                       0},
    {"TXDMA0",      USB_FUNC_TXDMA0,        usb_func_txdma_fields,      ARRAY_SIZE(usb_func_txdma_fields)},
    {"TXDMA1",      USB_FUNC_TXDMA1,        usb_func_txdma_fields,      ARRAY_SIZE(usb_func_txdma_fields)},
    {"TXDMA2",      USB_FUNC_TXDMA2,        usb_func_txdma_fields,      ARRAY_SIZE(usb_func_txdma_fields)},
    {"RXDMA0",      USB_FUNC_RXDMA0,        usb_func_rxdma_fields,      ARRAY_SIZE(usb_func_rxdma_fields)},
    {"RXDMA1",      USB_FUNC_RXDMA1,        usb_func_rxdma_fields,      ARRAY_SIZE(usb_func_rxdma_fields)},
    {"RXDMA2",      USB_FUNC_RXDMA2,        usb_func_rxdma_fields,      ARRAY_SIZE(usb_func_rxdma_fields)},
    {"EP0",         USB_FUNC_EP0,           usb_func_ep0_fields,        ARRAY_SIZE(usb_func_ep0_fields)},
    {"EP_RX0",      USB_FUNC_EP_RX0,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX1",      USB_FUNC_EP_RX1,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX2",      USB_FUNC_EP_RX2,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX3",      USB_FUNC_EP_RX3,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX4",      USB_FUNC_EP_RX4,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX5",      USB_FUNC_EP_RX5,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX6",      USB_FUNC_EP_RX6,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX7",      USB_FUNC_EP_RX7,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX8",      USB_FUNC_EP_RX8,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX9",      USB_FUNC_EP_RX9,        usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX10",     USB_FUNC_EP_RX10,       usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX11",     USB_FUNC_EP_RX11,       usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX12",     USB_FUNC_EP_RX12,       usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX13",     USB_FUNC_EP_RX13,       usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_RX14",     USB_FUNC_EP_RX14,       usb_func_ep_rx_fields,      ARRAY_SIZE(usb_func_ep_rx_fields)},
    {"EP_TX0",      USB_FUNC_EP_TX0,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX1",      USB_FUNC_EP_TX1,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX2",      USB_FUNC_EP_TX2,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX3",      USB_FUNC_EP_TX3,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX4",      USB_FUNC_EP_TX4,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX5",      USB_FUNC_EP_TX5,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX6",      USB_FUNC_EP_TX6,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX7",      USB_FUNC_EP_TX7,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX8",      USB_FUNC_EP_TX8,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX9",      USB_FUNC_EP_TX9,        usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX10",     USB_FUNC_EP_TX10,       usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX11",     USB_FUNC_EP_TX11,       usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX12",     USB_FUNC_EP_TX12,       usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX13",     USB_FUNC_EP_TX13,       usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
    {"EP_TX14",     USB_FUNC_EP_TX14,       usb_func_ep_tx_fields,      ARRAY_SIZE(usb_func_ep_tx_fields)},
};

const DebugRegs ti_usb_func_debug_regs = {
    .regs = usb_func_regs,
    .count = ARRAY_SIZE(usb_func_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
