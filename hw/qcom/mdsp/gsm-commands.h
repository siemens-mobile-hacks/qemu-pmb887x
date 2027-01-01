/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* What the commands and the answers of the GSM module have in common. */

/* The status of a received block. */
#define GSM_STATUS_FACCH BIT(0)
#define GSM_STATUS_CRC_OK BIT(1)
#define GSM_STATUS_AMR_RATSCCH BIT(2)
#define GSM_STATUS_AMR_RATSCCH_DATA BIT(3)
#define GSM_STATUS_AMR_SID_FIRST BIT(4)
#define GSM_STATUS_AMR_SID_UPDATE BIT(5)
#define GSM_STATUS_AMR_SID_INHIBIT BIT(7)
#define GSM_STATUS_AMR_INDICATION BIT(11)
#define GSM_STATUS_AMR_MODE_INDICATION_SHIFT 12
#define GSM_STATUS_AMR_MODE_COMMAND_SHIFT 14
/* The channels without the adaptive multi rate have the SID flag of 46.031 6.1.1 there. */
#define GSM_STATUS_SID_SHIFT 5

/* The stealing flags of a normal burst are in the middle of its data bits. */
#define GSM_STEALING_FLAGS_POSITION 57
#define GSM_STEALING_FLAGS_COUNT 2

/* The channels of the GSM commands. The other ones are not received or sent. */
enum GsmChannel {
    GSM_CHANNEL_TCH_FS = 0x00,
    GSM_CHANNEL_TCH_EFS = 0x01,
    GSM_CHANNEL_TCH_F96 = 0x02,
    GSM_CHANNEL_TCH_F144 = 0x03,
    GSM_CHANNEL_XCCH = 0x04,
    GSM_CHANNEL_FACCH_FS = 0x05,
    GSM_CHANNEL_SCH = 0x06,
    GSM_CHANNEL_RACH = 0x07,
    GSM_CHANNEL_PDTCH_TX_CS1 = 0x08,
    GSM_CHANNEL_PDTCH_TX_CS4 = 0x0B,
    GSM_CHANNEL_PDTCH_RX = 0x0C,
    GSM_CHANNEL_PACCH_ACCESS_BURST = 0x0D,
    GSM_CHANNEL_PACCH_EXTENDED_ACCESS_BURST = 0x0F,
    GSM_CHANNEL_PTCCH_TX = 0x10,
    GSM_CHANNEL_PTCCH_TX_EXTENDED = 0x11,
    GSM_CHANNEL_TCH_F96_WITH_FACCH = 0x12,
    GSM_CHANNEL_TCH_F144_WITH_FACCH = 0x13,
    GSM_CHANNEL_TCH_HS = 0x14,
    GSM_CHANNEL_TCH_AFS = 0x15,
    GSM_CHANNEL_TCH_AHS = 0x16,
    GSM_CHANNEL_BCCH_LIST = 0x1D,
    GSM_CHANNEL_FACCH_HS = 0x1E,
    GSM_CHANNEL_FACCH_AFS = 0x1F,
    GSM_CHANNEL_FACCH_AHS = 0x20,
};
