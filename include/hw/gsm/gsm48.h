/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 24.007 11.2.3.1.1: the protocol discriminator in the low nibble of the first octet. */
#define GSM48_PD_MASK 0x0F
#define GSM48_MT_MASK 0x3F
#define GSM48_L3_HEADER_BYTES 2
#define GSM48_LAI_BYTES 5
/* 24.008 10.5.5.15 and 10.5.5.8: the routing area identification and the P-TMSI signature. */
#define GSM48_RAI_BYTES 6
#define GSM48_PTMSI_SIGNATURE_BYTES 3
#define GSM48_RAND_BYTES 16
#define GSM48_SRES_BYTES 4
#define GSM48_TMSI_NONE 0xFFFFFFFFU
#define GSM48_CKSN_NONE 7
#define GSM48_CKSN_MASK 0x07
/* 24.008 Table 10.5.1: the IEI of an optional Mobile Identity. */
#define GSM48_MOBILE_IDENTITY_IEI 0x17
/* 24.008 10.5.1.4, 10.5.1.5 and 10.5.1.6: the longest Mobile Identity value (an IMEISV) and the classmarks. */
#define GSM48_MOBILE_IDENTITY_MAX 9
#define GSM48_CLASSMARK_1_BYTES 1
#define GSM48_CLASSMARK_2_BYTES 3

typedef enum GSM48Pd GSM48Pd;
typedef enum GSM48RrMessage GSM48RrMessage;
typedef enum GSM48MmMessage GSM48MmMessage;
typedef enum GSM48MobileIdentityType GSM48MobileIdentityType;
typedef enum GSM48LocationUpdatingType GSM48LocationUpdatingType;
typedef enum GSM48RejectCause GSM48RejectCause;

enum GSM48Pd {
    GSM48_PD_CC = 0x03,
    GSM48_PD_MM = 0x05,
    GSM48_PD_RR = 0x06,
    GSM48_PD_GMM = 0x08,
    GSM48_PD_SMS = 0x09,
    GSM48_PD_SM = 0x0A,
    GSM48_PD_SS = 0x0B,
};

/* 44.018 10.4: the RR message types this stack sends or handles. */
enum GSM48RrMessage {
    GSM48_MT_RR_SYSINFO_13 = 0x00,
    GSM48_MT_RR_CHANNEL_RELEASE = 0x0D,
    GSM48_MT_RR_CLASSMARK_ENQUIRY = 0x13,
    GSM48_MT_RR_MEASUREMENT_REPORT = 0x15,
    GSM48_MT_RR_CLASSMARK_CHANGE = 0x16,
    GSM48_MT_RR_SYSINFO_1 = 0x19,
    GSM48_MT_RR_SYSINFO_2 = 0x1A,
    GSM48_MT_RR_SYSINFO_3 = 0x1B,
    GSM48_MT_RR_SYSINFO_4 = 0x1C,
    GSM48_MT_RR_PAGING_REQUEST_1 = 0x21,
    GSM48_MT_RR_PAGING_REQUEST_2 = 0x22,
    GSM48_MT_RR_PAGING_REQUEST_3 = 0x24,
    GSM48_MT_RR_PAGING_RESPONSE = 0x27,
    GSM48_MT_RR_CIPHERING_MODE_COMPLETE = 0x32,
    GSM48_MT_RR_CIPHERING_MODE_COMMAND = 0x35,
    GSM48_MT_RR_IMMEDIATE_ASSIGNMENT_EXTENDED = 0x39,
    GSM48_MT_RR_IMMEDIATE_ASSIGNMENT_REJECT = 0x3A,
    GSM48_MT_RR_IMMEDIATE_ASSIGNMENT = 0x3F,
};

/* 24.008 10.4: the MM message types. */
enum GSM48MmMessage {
    GSM48_MT_MM_IMSI_DETACH_INDICATION = 0x01,
    GSM48_MT_MM_LOCATION_UPDATING_ACCEPT = 0x02,
    GSM48_MT_MM_LOCATION_UPDATING_REJECT = 0x04,
    GSM48_MT_MM_LOCATION_UPDATING_REQUEST = 0x08,
    GSM48_MT_MM_AUTHENTICATION_REJECT = 0x11,
    GSM48_MT_MM_AUTHENTICATION_REQUEST = 0x12,
    GSM48_MT_MM_AUTHENTICATION_RESPONSE = 0x14,
    GSM48_MT_MM_IDENTITY_REQUEST = 0x18,
    GSM48_MT_MM_IDENTITY_RESPONSE = 0x19,
    GSM48_MT_MM_TMSI_REALLOCATION_COMMAND = 0x1A,
    GSM48_MT_MM_TMSI_REALLOCATION_COMPLETE = 0x1B,
    GSM48_MT_MM_CM_SERVICE_ACCEPT = 0x21,
    GSM48_MT_MM_CM_SERVICE_REJECT = 0x22,
    GSM48_MT_MM_CM_SERVICE_REQUEST = 0x24,
    GSM48_MT_MM_INFORMATION = 0x32,
};

/* 24.008 10.5.1.4: the type of identity in the low three bits of the first identity octet. */
enum GSM48MobileIdentityType {
    GSM48_MI_IMSI = 1,
    GSM48_MI_IMEI = 2,
    GSM48_MI_IMEISV = 3,
    GSM48_MI_TMSI = 4,
};

/* 24.008 10.5.3.5: Location updating type. */
enum GSM48LocationUpdatingType {
    GSM48_LU_NORMAL = 0,
    GSM48_LU_PERIODIC = 1,
    GSM48_LU_IMSI_ATTACH = 2,
};

/* 24.008 10.5.3.6: the reject causes the mobile acts on. */
enum GSM48RejectCause {
    GSM48_REJECT_IMSI_UNKNOWN_IN_HLR = 2,
    GSM48_REJECT_ILLEGAL_MS = 3,
    GSM48_REJECT_ILLEGAL_ME = 6,
    GSM48_REJECT_PLMN_NOT_ALLOWED = 11,
    GSM48_REJECT_LA_NOT_ALLOWED = 12,
    GSM48_REJECT_ROAMING_NOT_ALLOWED = 13,
    GSM48_REJECT_NO_SUITABLE_CELLS_IN_LA = 15,
};
