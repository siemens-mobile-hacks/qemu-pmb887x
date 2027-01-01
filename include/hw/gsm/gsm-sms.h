/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 24.011 8.1.4.1: CP-User data, an LV of up to 249 octets, holds an RPDU of up to 248. */
#define GSM_SMS_RPDU_MAX 248
/* 24.011 8.2.5.3: a TPDU next to the longest address in an RPDU. */
#define GSM_SMS_TPDU_MAX 232
/* 23.040 9.2.3.11. */
#define GSM_SMS_TIMESTAMP_BYTES 7
/* 24.011 8.2.5.1 and 8.2.5.2: the value of an RP address, its type and up to 20 digits. */
#define GSM_SMS_RP_ADDRESS_MIN 2
#define GSM_SMS_RP_ADDRESS_MAX 11
/* 24.011 8.2: the RP message type indicator, then the message reference, then the fields of the message. */
#define GSM_SMS_RP_MTI_MASK 0x07
#define GSM_SMS_RP_REFERENCE 1
#define GSM_SMS_RP_FIELDS 2
/* 24.011 8.2.5.4: the cause value without its extension bit. */
#define GSM_SMS_RP_CAUSE_VALUE_MASK 0x7F
/* 24.011 8.2.5.3: the RP-User-Data IE of RP-ACK and RP-ERROR. */
#define GSM_SMS_RP_USER_DATA_IEI 0x41

typedef enum GSMCpMessage GSMCpMessage;
typedef enum GSMRpMessage GSMRpMessage;
typedef enum GSMRpCause GSMRpCause;

/* 24.011 8.1.3. */
enum GSMCpMessage {
    GSM_CP_DATA = 0x01,
    GSM_CP_ACK = 0x04,
    GSM_CP_ERROR = 0x10,
};

/* 24.011 8.2.2: the even types go from the mobile to the network. */
enum GSMRpMessage {
    GSM_RP_DATA_MS = 0x00,
    GSM_RP_DATA_NETWORK = 0x01,
    GSM_RP_ACK_MS = 0x02,
    GSM_RP_ACK_NETWORK = 0x03,
    GSM_RP_ERROR_MS = 0x04,
    GSM_RP_ERROR_NETWORK = 0x05,
    GSM_RP_SMMA = 0x06,
};

/* 24.011 8.2.5.4. */
enum GSMRpCause {
    GSM_RP_CAUSE_NONE = 0,
    GSM_RP_CAUSE_CALL_BARRED = 10,
    GSM_RP_CAUSE_TRANSFER_REJECTED = 21,
    GSM_RP_CAUSE_MEMORY_CAPACITY_EXCEEDED = 22,
    GSM_RP_CAUSE_TEMPORARY_FAILURE = 41,
    GSM_RP_CAUSE_CONGESTION = 42,
    GSM_RP_CAUSE_INVALID_MANDATORY_INFORMATION = 96,
    GSM_RP_CAUSE_MESSAGE_TYPE_UNKNOWN = 97,
    GSM_RP_CAUSE_PROTOCOL_ERROR = 111,
};
