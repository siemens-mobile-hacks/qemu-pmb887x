/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/bts/bts.h"

#define GSM_BCCH_TYPES 8U
#define GSM48_CHANNEL_LIST_BYTES 16
#define GSM48_CHANNEL_LIST_VARIABLE_BIT_MAP 0x47
#define GSM48_CHANNEL_LIST_FORMAT_BITS 7
#define GSM48_BIT_MAP_0_FIRST_ARFCN 1
#define GSM48_BIT_MAP_0_LAST_ARFCN 124
#define GSM48_ARFCN_BITS 10
#define GSM48_BCD_FILLER 0x0F
#define GSM48_BCD_HIGH_SHIFT 4

#define GSM48_L2_PSEUDO_LENGTH_SHIFT 2
#define GSM48_L2_PSEUDO_LENGTH_SPARE 0x01

#define GSM48_RACH_MAX_RETRANS_7 3
#define GSM48_RACH_MAX_RETRANS_SHIFT 6
#define GSM48_RACH_TX_INTEGER_32_SLOTS 9
#define GSM48_RACH_TX_INTEGER_SHIFT 2
#define GSM48_RACH_REESTABLISHMENT_NOT_ALLOWED 1
#define GSM48_RACH_ALL_ACCESS_CLASSES 0x00
#define GSM48_MSCR_R99 1
#define GSM48_MSCR_SHIFT 7
#define GSM48_ATT_IMSI_ATTACH 1
#define GSM48_ATT_SHIFT 6
#define GSM48_BS_AG_BLKS_RES_SHIFT 3
#define GSM48_CCCH_CONF_COMBINED 1
#define GSM48_CCCH_CONF_TIMESLOTS_SHIFT 1
/* 44.018 10.5.2.11: BS-PA-MFRMS codes n + 2 multiframes. */
#define GSM48_BS_PA_MFRMS_MIN 2
#define GSM48_T3212_NO_PERIODIC_UPDATE 0
#define GSM48_DTX_NOT_USED 2
#define GSM48_DTX_SHIFT 4
#define GSM48_RADIO_LINK_TIMEOUT_64 15
#define GSM48_CELL_RESELECT_HYSTERESIS_4_DB 2
#define GSM48_CELL_RESELECT_HYSTERESIS_SHIFT 5
#define GSM48_MS_TXPWR_MAX_CCH 5
#define GSM48_NECI_SUPPORTED 1
#define GSM48_NECI_SHIFT 6
#define GSM48_RXLEV_ACCESS_MIN 0
#define GSM48_NCC_PERMITTED_ALL 0xFF

#define GSM_BTS_RA_COLOUR 0
#define GSM_BTS_LAC 1
#define GSM_BTS_PLMN_DIGITS_MAX 6
#define GSM_BTS_CELL_IDENTITY 0
#define GSM_BTS_CELL_OPTIONS ((GSM48_DTX_NOT_USED << GSM48_DTX_SHIFT) | GSM48_RADIO_LINK_TIMEOUT_64)
#define SI3_ABSENT_FIELDS_BEFORE_GPRS 5
#define SI4_ABSENT_FIELDS_BEFORE_GPRS 2
#define SI6_ABSENT_FIELDS_BEFORE_BAND_INDICATOR 3
#define SI6_REST_OCTETS_BYTES 7
#define SI13_L2_PSEUDO_LENGTH 0
#define SI13_POSITION_BCCH_NORM 0
#define SI13_BCCH_CHANGE_MARK 0
#define SI13_SI_CHANGE_FIELD 0
#define SI13_NO_PBCCH 0
#define SI13_NO_SPLIT_PAGING_CYCLE 0
#define SI13_PRIORITY_ACCESS_ALL 6
#define SI13_NETWORK_CONTROL_ORDER_NC0 0
#define GPRS_NMO_II 1
#define GPRS_T3168_2000_MS 3
#define GPRS_T3192_500_MS 0
#define GPRS_DRX_TIMER_MAX_4_S 3
#define GPRS_ACCESS_BURST_8_BIT 0
#define GPRS_CONTROL_ACK_RLCMAC_BLOCK 1
#define GPRS_BS_CV_MAX 15
#define GPRS_PAN_DEC 1
#define GPRS_PAN_INC 1
#define GPRS_PAN_MAX 7
#define GPRS_CELL_OPTIONS_EXTENSION_BITS 6
#define GPRS_ALPHA 0
#define GPRS_T_AVG_W 16
#define GPRS_T_AVG_T 16
#define GPRS_PC_MEAS_CHAN_BCCH 0
#define GPRS_N_AVG_I 8

#define GSM_BTS_RA_COLOUR_BITS 3
#define GSM_BTS_RAC_BITS 8
#define SI13_BCCH_CHANGE_MARK_BITS 3
#define SI13_SI_CHANGE_FIELD_BITS 4
#define SI13_PRIORITY_ACCESS_BITS 3
#define SI13_NETWORK_CONTROL_ORDER_BITS 2
#define GPRS_NMO_BITS 2
#define GPRS_T3168_BITS 3
#define GPRS_T3192_BITS 3
#define GPRS_DRX_TIMER_MAX_BITS 3
#define GPRS_BS_CV_MAX_BITS 4
#define GPRS_PAN_BITS 3
#define GPRS_EXTENSION_LENGTH_BITS 6
#define GPRS_ALPHA_BITS 4
#define GPRS_T_AVG_BITS 5
#define GPRS_N_AVG_I_BITS 4

/* 44.018 9.1.37 and 9.1.40. */
#define SI5_L2_PSEUDO_LENGTH 18
#define SI6_L2_PSEUDO_LENGTH 11
#define SACCH_TIMING_ADVANCE 0
#define SACCH_UI_COMMAND_SAPI_0 0x03
#define SACCH_UI_CONTROL 0x03

typedef struct GSMSystemInformation1 GSMSystemInformation1;
typedef struct GSMSystemInformation2 GSMSystemInformation2;
typedef struct GSMSystemInformation3 GSMSystemInformation3;
typedef struct GSMSystemInformation4 GSMSystemInformation4;
typedef struct GSMSystemInformation13 GSMSystemInformation13;
typedef struct GSMSacchHeader GSMSacchHeader;
typedef struct GSMSacchSystemInformation5 GSMSacchSystemInformation5;
typedef struct GSMSacchSystemInformation6 GSMSacchSystemInformation6;

struct QEMU_PACKED GSMSystemInformation1 {
    GSMSystemInformationHeader header;
    uint8_t cell_channels[GSM48_CHANNEL_LIST_BYTES];
    uint8_t rach_control[3];
    uint8_t rest_octets[1];
};

struct QEMU_PACKED GSMSystemInformation2 {
    GSMSystemInformationHeader header;
    uint8_t neighbour_cells[GSM48_CHANNEL_LIST_BYTES];
    uint8_t ncc_permitted;
    uint8_t rach_control[3];
};

struct QEMU_PACKED GSMSystemInformation3 {
    GSMSystemInformationHeader header;
    uint16_t cell_identity;
    uint8_t lai[GSM48_LAI_BYTES];
    uint8_t control_channels[3];
    uint8_t cell_options;
    uint8_t cell_selection[2];
    uint8_t rach_control[3];
    uint8_t rest_octets[4];
};

struct QEMU_PACKED GSMSystemInformation4 {
    GSMSystemInformationHeader header;
    uint8_t lai[GSM48_LAI_BYTES];
    uint8_t cell_selection[2];
    uint8_t rach_control[3];
    uint8_t rest_octets[10];
};

struct QEMU_PACKED GSMSystemInformation13 {
    GSMSystemInformationHeader header;
    uint8_t rest_octets[20];
};

/* 44.004 7.1 and 44.006 5.1: the L1 header and the UI frame of format B4, whose third octet is the L2 pseudo length. */
struct QEMU_PACKED GSMSacchHeader {
    uint8_t ms_power_level;
    uint8_t timing_advance;
    uint8_t address;
    uint8_t control;
    uint8_t l2_pseudo_length;
};

struct QEMU_PACKED GSMSacchSystemInformation5 {
    uint8_t protocol_discriminator;
    uint8_t message_type;
    uint8_t neighbour_cells[GSM48_CHANNEL_LIST_BYTES];
};

struct QEMU_PACKED GSMSacchSystemInformation6 {
    uint8_t protocol_discriminator;
    uint8_t message_type;
    uint16_t cell_identity;
    uint8_t lai[GSM48_LAI_BYTES];
    uint8_t cell_options;
    uint8_t ncc_permitted;
    uint8_t rest_octets[SI6_REST_OCTETS_BYTES];
};

_Static_assert(sizeof(GSMSystemInformation1) == GSM_XCCH_BLOCK_BYTES, "SI1 layout");
_Static_assert(sizeof(GSMSystemInformation2) == GSM_XCCH_BLOCK_BYTES, "SI2 layout");
_Static_assert(sizeof(GSMSystemInformation3) == GSM_XCCH_BLOCK_BYTES, "SI3 layout");
_Static_assert(sizeof(GSMSystemInformation4) == GSM_XCCH_BLOCK_BYTES, "SI4 layout");
_Static_assert(sizeof(GSMSystemInformation13) == GSM_XCCH_BLOCK_BYTES, "SI13 layout");
_Static_assert(sizeof(GSMSacchHeader) + sizeof(GSMSacchSystemInformation5) == GSM_XCCH_BLOCK_BYTES, "SI5 layout");
_Static_assert(sizeof(GSMSacchHeader) + sizeof(GSMSacchSystemInformation6) == GSM_XCCH_BLOCK_BYTES, "SI6 layout");

static const uint8_t GSM_BTS_RACH_CONTROL[] = {
    (GSM48_RACH_MAX_RETRANS_7 << GSM48_RACH_MAX_RETRANS_SHIFT) |
        (GSM48_RACH_TX_INTEGER_32_SLOTS << GSM48_RACH_TX_INTEGER_SHIFT) | GSM48_RACH_REESTABLISHMENT_NOT_ALLOWED,
    GSM48_RACH_ALL_ACCESS_CLASSES,
    GSM48_RACH_ALL_ACCESS_CLASSES,
};
static const uint8_t GSM_BTS_CONTROL_CHANNELS[] = {
    (GSM48_MSCR_R99 << GSM48_MSCR_SHIFT) | (GSM48_ATT_IMSI_ATTACH << GSM48_ATT_SHIFT) |
        (GSM_BTS_AG_BLOCKS_RESERVED << GSM48_BS_AG_BLKS_RES_SHIFT),
    GSM_BTS_PAGING_MULTIFRAMES - GSM48_BS_PA_MFRMS_MIN,
    GSM48_T3212_NO_PERIODIC_UPDATE,
};
static const uint8_t GSM_BTS_CELL_SELECTION[] = {
    (GSM48_CELL_RESELECT_HYSTERESIS_4_DB << GSM48_CELL_RESELECT_HYSTERESIS_SHIFT) | GSM48_MS_TXPWR_MAX_CCH,
    (GSM48_NECI_SUPPORTED << GSM48_NECI_SHIFT) | GSM48_RXLEV_ACCESS_MIN,
};

/* 3GPP TS 24.008 10.5.1.3: the MCC and MNC digits of @plmn and the LAC; a two-digit MNC fills its third digit. */
bool gsm_bts_encode_lai(const char *plmn, uint8_t lai[GSM48_LAI_BYTES]) {
    size_t length = strlen(plmn);
    uint8_t digits[GSM_BTS_PLMN_DIGITS_MAX];

    if (length != GSM_BTS_PLMN_DIGITS_MAX - 1 && length != GSM_BTS_PLMN_DIGITS_MAX)
        return false;
    if (strspn(plmn, "0123456789") != length)
        return false;
    for (size_t i = 0; i < length; i++)
        digits[i] = plmn[i] - '0';
    uint8_t mnc3 = length == GSM_BTS_PLMN_DIGITS_MAX ? digits[5] : GSM48_BCD_FILLER;
    lai[0] = (digits[1] << GSM48_BCD_HIGH_SHIFT) | digits[0];
    lai[1] = (mnc3 << GSM48_BCD_HIGH_SHIFT) | digits[2];
    lai[2] = (digits[4] << GSM48_BCD_HIGH_SHIFT) | digits[3];
    stw_be_p(&lai[3], GSM_BTS_LAC);
    return true;
}

uint8_t gsm_l2_pseudo_length(size_t length) {
    return (length << GSM48_L2_PSEUDO_LENGTH_SHIFT) | GSM48_L2_PSEUDO_LENGTH_SPARE;
}

void gsm_bts_encode_header(GSMSystemInformationHeader *header, uint8_t message_type, size_t rest_offset) {
    header->l2_pseudo_length = gsm_l2_pseudo_length(rest_offset - sizeof(header->l2_pseudo_length));
    header->protocol_discriminator = GSM48_PD_RR;
    header->message_type = message_type;
}

static void gsm_bts_encode_cell_channels(const GSMBts *bts, uint8_t list[GSM48_CHANNEL_LIST_BYTES]) {
    bool bit_map_0 = !bts->pcs1900 && bts->arfcn >= GSM48_BIT_MAP_0_FIRST_ARFCN &&
        bts->arfcn <= GSM48_BIT_MAP_0_LAST_ARFCN;

    memset(list, 0, GSM48_CHANNEL_LIST_BYTES);
    if (bit_map_0) {
        list[GSM48_CHANNEL_LIST_BYTES - 1 - ((bts->arfcn - 1) / 8)] = 1 << ((bts->arfcn - 1) % 8);
        return;
    }

    GSMBitWriter writer = { .data = list };
    gsm_bit_writer_put(&writer, GSM48_CHANNEL_LIST_VARIABLE_BIT_MAP, GSM48_CHANNEL_LIST_FORMAT_BITS);
    gsm_bit_writer_put(&writer, bts->arfcn, GSM48_ARFCN_BITS);
}

static void gsm_bts_encode_si1(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSystemInformation1 *si = (GSMSystemInformation1 *) block;
    GSMBitWriter rest = { .data = si->rest_octets };

    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    gsm_bts_encode_header(&si->header, GSM48_MT_RR_SYSINFO_1, offsetof(GSMSystemInformation1, rest_octets));
    gsm_bts_encode_cell_channels(bts, si->cell_channels);
    memcpy(si->rach_control, GSM_BTS_RACH_CONTROL, sizeof(si->rach_control));

    gsm_bit_writer_put_lh(&rest, CSN_ABSENT);
    gsm_bit_writer_put_lh(&rest, bts->pcs1900);
}

static void gsm_bts_encode_si2(const GSMBts *_bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSystemInformation2 *si = (GSMSystemInformation2 *) block;

    gsm_bts_encode_header(&si->header, GSM48_MT_RR_SYSINFO_2, sizeof(GSMSystemInformation2));
    memset(si->neighbour_cells, 0, sizeof(si->neighbour_cells));
    si->ncc_permitted = GSM48_NCC_PERMITTED_ALL;
    memcpy(si->rach_control, GSM_BTS_RACH_CONTROL, sizeof(si->rach_control));
}

static void gsm_bts_put_gprs_indicator(GSMBitWriter *writer) {
    gsm_bit_writer_put_lh(writer, true);
    gsm_bit_writer_put(writer, GSM_BTS_RA_COLOUR, GSM_BTS_RA_COLOUR_BITS);
    gsm_bit_writer_put(writer, SI13_POSITION_BCCH_NORM, 1);
}

/* 45.002 6.5.1: a single CCCH shares TS0 with SDCCH/4. */
bool gsm_bts_is_combined(const GSMBts *bts) {
    return bts->ccch_timeslots == 1;
}

static void gsm_bts_encode_si3(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSystemInformation3 *si = (GSMSystemInformation3 *) block;
    GSMBitWriter rest = { .data = si->rest_octets };

    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    gsm_bts_encode_header(&si->header, GSM48_MT_RR_SYSINFO_3, offsetof(GSMSystemInformation3, rest_octets));
    stw_be_p(&si->cell_identity, GSM_BTS_CELL_IDENTITY);
    memcpy(si->lai, bts->lai, GSM48_LAI_BYTES);
    memcpy(si->control_channels, GSM_BTS_CONTROL_CHANNELS, sizeof(si->control_channels));
    si->control_channels[0] |= gsm_bts_is_combined(bts) ? GSM48_CCCH_CONF_COMBINED :
        (bts->ccch_timeslots - 1) << GSM48_CCCH_CONF_TIMESLOTS_SHIFT;
    si->cell_options = GSM_BTS_CELL_OPTIONS;
    memcpy(si->cell_selection, GSM_BTS_CELL_SELECTION, sizeof(si->cell_selection));
    memcpy(si->rach_control, GSM_BTS_RACH_CONTROL, sizeof(si->rach_control));

    for (size_t i = 0; i < SI3_ABSENT_FIELDS_BEFORE_GPRS; i++)
        gsm_bit_writer_put_lh(&rest, false);
    gsm_bts_put_gprs_indicator(&rest);
    gsm_bit_writer_put_lh(&rest, false);
}

static void gsm_bts_encode_si4(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSystemInformation4 *si = (GSMSystemInformation4 *) block;
    GSMBitWriter rest = { .data = si->rest_octets };

    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    gsm_bts_encode_header(&si->header, GSM48_MT_RR_SYSINFO_4, offsetof(GSMSystemInformation4, rest_octets));
    memcpy(si->lai, bts->lai, GSM48_LAI_BYTES);
    memcpy(si->cell_selection, GSM_BTS_CELL_SELECTION, sizeof(si->cell_selection));
    memcpy(si->rach_control, GSM_BTS_RACH_CONTROL, sizeof(si->rach_control));

    for (size_t i = 0; i < SI4_ABSENT_FIELDS_BEFORE_GPRS; i++)
        gsm_bit_writer_put_lh(&rest, false);
    gsm_bts_put_gprs_indicator(&rest);
}

static void gsm_bts_put_gprs_cell_options(GSMBitWriter *writer) {
    gsm_bit_writer_put(writer, GPRS_NMO_II, GPRS_NMO_BITS);
    gsm_bit_writer_put(writer, GPRS_T3168_2000_MS, GPRS_T3168_BITS);
    gsm_bit_writer_put(writer, GPRS_T3192_500_MS, GPRS_T3192_BITS);
    gsm_bit_writer_put(writer, GPRS_DRX_TIMER_MAX_4_S, GPRS_DRX_TIMER_MAX_BITS);
    gsm_bit_writer_put(writer, GPRS_ACCESS_BURST_8_BIT, 1);
    gsm_bit_writer_put(writer, GPRS_CONTROL_ACK_RLCMAC_BLOCK, 1);
    gsm_bit_writer_put(writer, GPRS_BS_CV_MAX, GPRS_BS_CV_MAX_BITS);
    gsm_bit_writer_put(writer, CSN_PRESENT, 1);
    gsm_bit_writer_put(writer, GPRS_PAN_DEC, GPRS_PAN_BITS);
    gsm_bit_writer_put(writer, GPRS_PAN_INC, GPRS_PAN_BITS);
    gsm_bit_writer_put(writer, GPRS_PAN_MAX, GPRS_PAN_BITS);
    gsm_bit_writer_put(writer, CSN_PRESENT, 1);
    gsm_bit_writer_put(writer, GPRS_CELL_OPTIONS_EXTENSION_BITS - 1, GPRS_EXTENSION_LENGTH_BITS);
    gsm_bit_writer_put(writer, 0, GPRS_CELL_OPTIONS_EXTENSION_BITS);
}

void gsm_bts_put_si13_content(GSMBitWriter *writer) {
    gsm_bit_writer_put(writer, SI13_BCCH_CHANGE_MARK, SI13_BCCH_CHANGE_MARK_BITS);
    gsm_bit_writer_put(writer, SI13_SI_CHANGE_FIELD, SI13_SI_CHANGE_FIELD_BITS);
    gsm_bit_writer_put(writer, CSN_ABSENT, 1);
    gsm_bit_writer_put(writer, SI13_NO_PBCCH, 1);
    gsm_bit_writer_put(writer, GSM_BTS_RAC, GSM_BTS_RAC_BITS);
    gsm_bit_writer_put(writer, SI13_NO_SPLIT_PAGING_CYCLE, 1);
    gsm_bit_writer_put(writer, SI13_PRIORITY_ACCESS_ALL, SI13_PRIORITY_ACCESS_BITS);
    gsm_bit_writer_put(writer, SI13_NETWORK_CONTROL_ORDER_NC0, SI13_NETWORK_CONTROL_ORDER_BITS);
    gsm_bts_put_gprs_cell_options(writer);
    gsm_bit_writer_put(writer, GPRS_ALPHA, GPRS_ALPHA_BITS);
    gsm_bit_writer_put(writer, GPRS_T_AVG_W, GPRS_T_AVG_BITS);
    gsm_bit_writer_put(writer, GPRS_T_AVG_T, GPRS_T_AVG_BITS);
    gsm_bit_writer_put(writer, GPRS_PC_MEAS_CHAN_BCCH, 1);
    gsm_bit_writer_put(writer, GPRS_N_AVG_I, GPRS_N_AVG_I_BITS);
}

static void gsm_bts_encode_si13(const GSMBts *_bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSystemInformation13 *si = (GSMSystemInformation13 *) block;
    GSMBitWriter rest = { .data = si->rest_octets };

    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    si->header.l2_pseudo_length = gsm_l2_pseudo_length(SI13_L2_PSEUDO_LENGTH);
    si->header.protocol_discriminator = GSM48_PD_RR;
    si->header.message_type = GSM48_MT_RR_SYSINFO_13;

    gsm_bit_writer_put_lh(&rest, true);
    gsm_bts_put_si13_content(&rest);
    gsm_bit_writer_put_lh(&rest, true);
    gsm_bit_writer_put(&rest, GSM_BTS_SGSN_RELEASE_99, 1);
}

void gsm_bts_encode_bcch(const GSMBts *bts, uint32_t frame_number, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    static void (*const schedule[GSM_BCCH_TYPES])(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) = {
        gsm_bts_encode_si1,
        gsm_bts_encode_si2,
        gsm_bts_encode_si3,
        gsm_bts_encode_si4,
        gsm_bts_encode_si13,
        gsm_bts_encode_si2,
        gsm_bts_encode_si3,
        gsm_bts_encode_si4,
    };

    schedule[(frame_number / GSM_CONTROL_MULTIFRAME_FRAMES) % GSM_BCCH_TYPES](bts, block);
}

static void gsm_bts_encode_sacch_header(GSMSacchHeader *header, uint8_t l2_pseudo_length) {
    header->ms_power_level = GSM_BTS_MS_POWER_LEVEL;
    header->timing_advance = SACCH_TIMING_ADVANCE;
    header->address = SACCH_UI_COMMAND_SAPI_0;
    header->control = SACCH_UI_CONTROL;
    header->l2_pseudo_length = gsm_l2_pseudo_length(l2_pseudo_length);
}

void gsm_bts_encode_si5(uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSacchHeader *header = (GSMSacchHeader *) block;
    GSMSacchSystemInformation5 *si = (GSMSacchSystemInformation5 *) (header + 1);

    gsm_bts_encode_sacch_header(header, SI5_L2_PSEUDO_LENGTH);
    si->protocol_discriminator = GSM48_PD_RR;
    si->message_type = GSM48_MT_RR_SYSINFO_5;
    memset(si->neighbour_cells, 0, sizeof(si->neighbour_cells));
}

void gsm_bts_encode_si6(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMSacchHeader *header = (GSMSacchHeader *) block;
    GSMSacchSystemInformation6 *si = (GSMSacchSystemInformation6 *) (header + 1);
    GSMBitWriter rest = { .data = si->rest_octets };

    gsm_bts_encode_sacch_header(header, SI6_L2_PSEUDO_LENGTH);
    si->protocol_discriminator = GSM48_PD_RR;
    si->message_type = GSM48_MT_RR_SYSINFO_6;
    stw_be_p(&si->cell_identity, GSM_BTS_CELL_IDENTITY);
    memcpy(si->lai, bts->lai, GSM48_LAI_BYTES);
    si->cell_options = GSM_BTS_CELL_OPTIONS;
    si->ncc_permitted = GSM48_NCC_PERMITTED_ALL;
    memset(si->rest_octets, GSM_MACBLOCK_PADDING, sizeof(si->rest_octets));
    for (size_t i = 0; i < SI6_ABSENT_FIELDS_BEFORE_BAND_INDICATOR; i++)
        gsm_bit_writer_put_lh(&rest, false);
    gsm_bit_writer_put_lh(&rest, bts->pcs1900);
}
