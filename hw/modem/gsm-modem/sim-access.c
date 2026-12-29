/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/modem/sim-access.h"

/* GSM 11.11 section 5.7: the card runs at 1 to 5 MHz; 13/4 MHz is the rate GSM modems derive from 13 MHz. */
#define SIM_ACCESS_CLK_HZ 3250000
/* ISO/IEC 7816-3 section 8.3: TA1 = 0x11 is the default rate, and TA2 marks the specific mode without PPS. */
#define SIM_ACCESS_DEFAULT_FIDI 0x11
#define SIM_ACCESS_ATR_TA1_PRESENT 0x10
#define SIM_ACCESS_ATR_TD1_PRESENT 0x80
#define SIM_ACCESS_ATR_TA2_PRESENT 0x10

/* GSM 11.11 section 10: the files of the MF and the DFs the ME reads at start-up. */
#define SIM_ACCESS_MF 0x3F00
#define SIM_ACCESS_DF_TELECOM 0x7F10
#define SIM_ACCESS_DF_GSM 0x7F20
#define SIM_ACCESS_EF_ICCID 0x2FE2
#define SIM_ACCESS_EF_IMSI 0x6F07
#define SIM_ACCESS_EF_SST 0x6F38
#define SIM_ACCESS_EF_PHASE 0x6FAE

/* GSM 11.11 section 9.2.1: offsets in the response to SELECT. */
#define SIM_SELECT_FILE_ID 4
#define SIM_SELECT_FILE_TYPE 6
#define SIM_SELECT_SIZE 2
#define SIM_SELECT_EF_STATUS 11
#define SIM_SELECT_EF_STRUCTURE 13
#define SIM_SELECT_EF_RECORD_SIZE 14
#define SIM_SELECT_EF_MIN_SIZE 14
#define SIM_SELECT_DF_CHARACTERISTICS 13
#define SIM_SELECT_DF_CHV1 18
#define SIM_SELECT_DF_MIN_SIZE 22
#define SIM_DF_CHV1_DISABLED 0x80
#define SIM_CHV_ATTEMPTS 0x0F
#define SIM_EF_STATUS_VALID 0x01

/* GSM 11.11 section 9.2.9: a CHV is 8 bytes of IA5 digits padded with 0xFF. */
#define SIM_CHV_SIZE 8
#define SIM_CHV_PADDING 0xFF
#define SIM_CHV_MIN_DIGITS 4
#define SIM_UNBLOCK_CHV_DIGITS 8
#define SIM_GSM_RAND_SIZE 16
#define SIM_GSM_SRES_SIZE 4
#define SIM_GSM_KC_SIZE 8
#define SIM_GSM_ALGORITHM_RESPONSE_SIZE 12
#define SIM_INCREASE_VALUE_SIZE 3

static void sim_access_set_state(SimAccess *sa, enum SimAccessState state) {
    if (sa->state == state)
        return;
    sa->state = state;
    sa->state_handler(sa->opaque, state);
}

/* GSM 11.11 section 6.2: an EF lies in the MF, DFTELECOM or DFGSM; the high byte of its ID tells which. */
uint16_t sim_access_get_parent(uint16_t id) {
    if (id == SIM_ACCESS_MF || (id >> 8) == 0x7F || (id >> 8) == 0x2F)
        return SIM_ACCESS_MF;
    if (id >= 0x6F3A && id <= 0x6F4F)
        return SIM_ACCESS_DF_TELECOM;
    return SIM_ACCESS_DF_GSM;
}

/* GSM 11.11 section 10.3.7: each service has an allocated and an activated bit. */
bool sim_access_has_service(SimAccess *sa, unsigned service) {
    size_t index = (service - 1) / 4;
    unsigned shift = ((service - 1) % 4) * 2;

    return index < sa->sst_size && ((sa->sst[index] >> shift) & 0x03) == 0x03;
}

/* GSM 11.11 section 10.3.2: the IMSI is BCD, low nibble first, after its length and the parity nibble. */
void sim_access_get_imsi_digits(SimAccess *sa, char *digits, size_t size) {
    size_t count = 0;
    uint8_t length = MIN(sa->imsi[0], SIM_ACCESS_IMSI_SIZE - 1);

    for (size_t i = 0; i < length * 2 && count + 1 < size; i++) {
        uint8_t nibble = (i & 1) ? sa->imsi[1 + i / 2] >> 4 : sa->imsi[1 + i / 2] & 0x0F;
        if (i == 0)
            continue;
        if (nibble > 9)
            break;
        digits[count++] = '0' + nibble;
    }
    digits[count] = '\0';
}

/* GSM 11.11 section 10.1.1: the ICCID is BCD with swapped nibbles, padded with F. */
void sim_access_get_iccid_digits(SimAccess *sa, char *digits, size_t size) {
    size_t count = 0;

    for (size_t i = 0; i < SIM_ACCESS_ICCID_SIZE * 2 && count + 1 < size; i++) {
        uint8_t nibble = (i & 1) ? sa->iccid[i / 2] >> 4 : sa->iccid[i / 2] & 0x0F;
        if (nibble > 9)
            break;
        digits[count++] = '0' + nibble;
    }
    digits[count] = '\0';
}

static void sim_access_build_header(SimHostApdu *apdu, uint8_t ins, uint8_t p1, uint8_t p2, uint8_t p3) {
    apdu->header[ISO7816_OFFSET_CLA] = GSM11_CLASS;
    apdu->header[ISO7816_OFFSET_INS] = ins;
    apdu->header[ISO7816_OFFSET_P1] = p1;
    apdu->header[ISO7816_OFFSET_P2] = p2;
    apdu->header[ISO7816_OFFSET_P3] = p3;
}

/*
 * GSM 11.11 section 9.4.1: 9Fxx announces xx bytes of response that GET RESPONSE reads; 91xx is a normal ending with
 * a proactive command pending (GSM 11.14 section 6.1).
 */
static bool coroutine_fn sim_access_exchange(SimAccess *sa, SimHostApdu *apdu) {
    if (!sim_host_transceive(&sa->host, apdu))
        return false;
    if ((apdu->sw & 0xFF00) == GSM11_STATUS_PROACTIVE_COMMAND) {
        sa->proactive_length = apdu->sw & 0xFF;
        apdu->sw = GSM11_STATUS_SUCCESS;
    }
    if ((apdu->sw & 0xFF00) != GSM11_STATUS_RESPONSE_AVAILABLE)
        return true;

    SimHostApdu get_response = { 0 };
    sim_access_build_header(&get_response, GSM11_INS_GET_RESPONSE, 0, 0, apdu->sw & 0xFF);
    if (!sim_host_transceive(&sa->host, &get_response))
        return false;
    memcpy(apdu->response, get_response.response, get_response.response_size);
    apdu->response_size = get_response.response_size;
    apdu->sw = get_response.sw;
    return true;
}

static void sim_access_parse_file(const SimHostApdu *apdu, SimAccessFile *file) {
    const uint8_t *r = apdu->response;

    *file = (SimAccessFile) { 0 };
    file->id = lduw_be_p(&r[SIM_SELECT_FILE_ID]);
    file->type = r[SIM_SELECT_FILE_TYPE];
    if (file->type != SIM_FILE_EF || apdu->response_size < SIM_SELECT_EF_MIN_SIZE)
        return;

    file->size = lduw_be_p(&r[SIM_SELECT_SIZE]);
    file->is_invalidated = !(r[SIM_SELECT_EF_STATUS] & SIM_EF_STATUS_VALID);
    file->structure = r[SIM_SELECT_EF_STRUCTURE];
    if (file->structure != SIM_EF_TRANSPARENT && apdu->response_size > SIM_SELECT_EF_RECORD_SIZE) {
        file->record_size = r[SIM_SELECT_EF_RECORD_SIZE];
        file->record_count = file->record_size ? file->size / file->record_size : 0;
    }
}

/* GSM 11.11 section 9.2.1, details 1 and 2: the CHV status in the response for a DF. */
static void sim_access_parse_chv(SimAccess *sa, const SimHostApdu *apdu) {
    const uint8_t *r = apdu->response;

    if (apdu->response_size < SIM_SELECT_DF_MIN_SIZE)
        return;
    sa->chv.is_chv1_enabled = !(r[SIM_SELECT_DF_CHARACTERISTICS] & SIM_DF_CHV1_DISABLED);
    sa->chv.chv1_attempts = r[SIM_SELECT_DF_CHV1] & SIM_CHV_ATTEMPTS;
    sa->chv.unblock_chv1_attempts = r[SIM_SELECT_DF_CHV1 + 1] & SIM_CHV_ATTEMPTS;
    sa->chv.chv2_attempts = r[SIM_SELECT_DF_CHV1 + 2] & SIM_CHV_ATTEMPTS;
    sa->chv.unblock_chv2_attempts = r[SIM_SELECT_DF_CHV1 + 3] & SIM_CHV_ATTEMPTS;
}

static bool coroutine_fn sim_access_select_one(SimAccess *sa, uint16_t id, SimHostApdu *apdu) {
    uint8_t data[2];

    stw_be_p(data, id);
    *apdu = (SimHostApdu) { .data = data };
    sim_access_build_header(apdu, GSM11_INS_SELECT, 0, 0, sizeof(data));
    if (!sim_access_exchange(sa, apdu))
        return false;
    apdu->data = NULL;
    return true;
}

static bool coroutine_fn sim_access_select_locked(
    SimAccess *sa,
    const uint16_t *path,
    size_t path_size,
    SimAccessFile *file,
    uint16_t *sw
) {
    SimHostApdu apdu;

    for (size_t i = 0; i < path_size; i++) {
        if (!sim_access_select_one(sa, path[i], &apdu))
            return false;
        *sw = apdu.sw;
        if (apdu.sw != GSM11_STATUS_SUCCESS)
            return true;
    }
    if (file)
        sim_access_parse_file(&apdu, file);
    if (apdu.response[SIM_SELECT_FILE_TYPE] != SIM_FILE_EF)
        sim_access_parse_chv(sa, &apdu);
    return true;
}

static size_t sim_access_build_path(uint16_t id, uint16_t *path) {
    uint16_t parent = sim_access_get_parent(id);
    size_t size = 0;

    path[size++] = SIM_ACCESS_MF;
    if (parent != SIM_ACCESS_MF)
        path[size++] = parent;
    if (id != SIM_ACCESS_MF)
        path[size++] = id;
    return size;
}

static bool coroutine_fn sim_access_select_id_locked(SimAccess *sa, uint16_t id, SimAccessFile *file, uint16_t *sw) {
    uint16_t path[3];

    return sim_access_select_locked(sa, path, sim_access_build_path(id, path), file, sw);
}

bool coroutine_fn sim_access_select(SimAccess *sa, uint16_t id, SimAccessFile *file, uint16_t *sw) {
    QEMU_LOCK_GUARD(&sa->lock);
    return sim_access_select_id_locked(sa, id, file, sw);
}

bool coroutine_fn sim_access_select_path(
    SimAccess *sa,
    const uint16_t *path,
    size_t path_size,
    SimAccessFile *file,
    uint16_t *sw
) {
    QEMU_LOCK_GUARD(&sa->lock);
    return sim_access_select_locked(sa, path, path_size, file, sw);
}

/* The status word of the command, or 0 when the card did not answer. */
static uint16_t coroutine_fn sim_access_run(SimAccess *sa, SimHostApdu *apdu) {
    return sim_access_exchange(sa, apdu) ? apdu->sw : 0;
}

static uint16_t coroutine_fn sim_access_select_for(SimAccess *sa, uint16_t id) {
    uint16_t sw;

    return sim_access_select_id_locked(sa, id, NULL, &sw) ? sw : 0;
}

/* 3GPP TS 27.007 section 8.17: the command goes to the card as it is, and so does the reply. */
bool coroutine_fn sim_access_transceive(SimAccess *sa, SimHostApdu *apdu) {
    QEMU_LOCK_GUARD(&sa->lock);
    return sim_host_transceive(&sa->host, apdu);
}

/*
 * 3GPP TS 27.007 section 8.18: the ME selects the file and runs the command under one lock; GET RESPONSE returns the
 * response of the selection.
 */
bool coroutine_fn sim_access_run_on_file(SimAccess *sa, const uint16_t *path, size_t path_size, SimHostApdu *apdu) {
    QEMU_LOCK_GUARD(&sa->lock);
    SimHostApdu selection;

    for (size_t i = 0; i < path_size; i++) {
        if (!sim_access_select_one(sa, path[i], &selection))
            return false;
        if (selection.sw != GSM11_STATUS_SUCCESS) {
            apdu->sw = selection.sw;
            apdu->response_size = 0;
            return true;
        }
    }
    if (apdu->header[ISO7816_OFFSET_INS] != GSM11_INS_GET_RESPONSE)
        return sim_access_exchange(sa, apdu);

    size_t size = MIN(selection.response_size, apdu->header[ISO7816_OFFSET_P3] ?
        apdu->header[ISO7816_OFFSET_P3] : selection.response_size);
    memcpy(apdu->response, selection.response, size);
    apdu->response_size = size;
    apdu->sw = selection.sw;
    return true;
}

size_t sim_access_get_default_path(uint16_t id, uint16_t *path) {
    return sim_access_build_path(id, path);
}

static uint16_t coroutine_fn sim_access_read_binary_locked(
    SimAccess *sa,
    uint16_t id,
    uint16_t offset,
    uint8_t *data,
    size_t size
) {
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { 0 };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_READ_BINARY, offset >> 8, offset, size);
    sw = sim_access_run(sa, &apdu);
    if (sw == GSM11_STATUS_SUCCESS)
        memcpy(data, apdu.response, MIN(size, apdu.response_size));
    return sw;
}

uint16_t coroutine_fn sim_access_read_binary(SimAccess *sa, uint16_t id, uint16_t offset, uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    return sim_access_read_binary_locked(sa, id, offset, data, size);
}

uint16_t coroutine_fn sim_access_update_binary(
    SimAccess *sa,
    uint16_t id,
    uint16_t offset,
    const uint8_t *data,
    size_t size
) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { .data = data };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_UPDATE_BINARY, offset >> 8, offset, size);
    return sim_access_run(sa, &apdu);
}

/* GSM 11.11 section 9.2.5: mode 04 reads the record with the given number. */
uint16_t coroutine_fn sim_access_read_record(SimAccess *sa, uint16_t id, uint8_t record, uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { 0 };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_READ_RECORD, record, 0x04, size);
    sw = sim_access_run(sa, &apdu);
    if (sw == GSM11_STATUS_SUCCESS)
        memcpy(data, apdu.response, MIN(size, apdu.response_size));
    return sw;
}

/* Reads the records first to first + count - 1 of one selection; records holds count * record_size bytes. */
uint16_t coroutine_fn sim_access_read_records(
    SimAccess *sa,
    uint16_t id,
    uint8_t first,
    size_t count,
    size_t record_size,
    uint8_t *records
) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);

    for (size_t i = 0; i < count && sw == GSM11_STATUS_SUCCESS; i++) {
        SimHostApdu apdu = { 0 };

        sim_access_build_header(&apdu, GSM11_INS_READ_RECORD, first + i, 0x04, record_size);
        sw = sim_access_run(sa, &apdu);
        if (sw == GSM11_STATUS_SUCCESS)
            memcpy(&records[i * record_size], apdu.response, MIN(record_size, apdu.response_size));
    }
    return sw;
}

uint16_t coroutine_fn sim_access_update_record(
    SimAccess *sa,
    uint16_t id,
    uint8_t record,
    const uint8_t *data,
    size_t size
) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { .data = data };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_UPDATE_RECORD, record, 0x04, size);
    return sim_access_run(sa, &apdu);
}

/* GSM 11.11 section 9.2.6: a cyclic EF is updated with mode 03, which writes over the oldest record. */
uint16_t coroutine_fn sim_access_update_previous_record(SimAccess *sa, uint16_t id, const uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { .data = data };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_UPDATE_RECORD, 0, 0x03, size);
    return sim_access_run(sa, &apdu);
}

/* GSM 11.11 section 9.2.7: INCREASE adds a 3-byte value and returns the new record and the added value. */
uint16_t coroutine_fn sim_access_increase(SimAccess *sa, uint16_t id, uint32_t value, uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint8_t increment[SIM_INCREASE_VALUE_SIZE] = { value >> 16, value >> 8, value };
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { .data = increment };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_INCREASE, 0, 0, sizeof(increment));
    sw = sim_access_run(sa, &apdu);
    if (sw == GSM11_STATUS_SUCCESS && data)
        memcpy(data, apdu.response, MIN(size, apdu.response_size));
    return sw;
}

uint16_t coroutine_fn sim_access_set_invalidated(SimAccess *sa, uint16_t id, bool is_invalidated) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, id);
    SimHostApdu apdu = { 0 };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, is_invalidated ? GSM11_INS_INVALIDATE : GSM11_INS_REHABILITATE, 0, 0, 0);
    return sim_access_run(sa, &apdu);
}

static bool sim_access_encode_chv(const char *code, size_t min_digits, uint8_t *chv) {
    size_t length = strlen(code);

    if (length < min_digits || length > SIM_CHV_SIZE)
        return false;
    for (size_t i = 0; i < length; i++) {
        if (!g_ascii_isdigit(code[i]))
            return false;
    }
    memset(chv, SIM_CHV_PADDING, SIM_CHV_SIZE);
    memcpy(chv, code, length);
    return true;
}

static bool coroutine_fn sim_access_refresh_chv_locked(SimAccess *sa) {
    uint16_t sw;

    return sim_access_select_id_locked(sa, SIM_ACCESS_DF_GSM, NULL, &sw) && sw == GSM11_STATUS_SUCCESS;
}

bool coroutine_fn sim_access_refresh_chv(SimAccess *sa) {
    QEMU_LOCK_GUARD(&sa->lock);
    return sim_access_refresh_chv_locked(sa);
}

/* GSM 11.11 section 11.2.1: once CHV1 is satisfied, the ME reads the IMSI and the service table. */
static void coroutine_fn sim_access_finish_init(SimAccess *sa) {
    uint32_t generation = sa->generation;
    uint8_t sst[SIM_ACCESS_SST_MAX];
    SimAccessFile file;
    uint16_t sw;

    if (sim_access_read_binary_locked(sa, SIM_ACCESS_EF_IMSI, 0, sa->imsi, sizeof(sa->imsi)) != GSM11_STATUS_SUCCESS) {
        if (generation == sa->generation)
            sim_access_set_state(sa, SIM_STATE_FAILURE);
        return;
    }
    if (sim_access_select_id_locked(sa, SIM_ACCESS_EF_SST, &file, &sw) && sw == GSM11_STATUS_SUCCESS) {
        sa->sst_size = MIN(file.size, sizeof(sst));
        if (sim_access_read_binary_locked(sa, SIM_ACCESS_EF_SST, 0, sst, sa->sst_size) == GSM11_STATUS_SUCCESS)
            memcpy(sa->sst, sst, sa->sst_size);
    }
    if (generation == sa->generation)
        sim_access_set_state(sa, SIM_STATE_READY);
}

static void sim_access_update_chv_state(SimAccess *sa) {
    if (!sa->chv.is_chv1_enabled)
        return;
    if (sa->chv.chv1_attempts) {
        sim_access_set_state(sa, SIM_STATE_PIN_REQUIRED);
    } else if (sa->chv.unblock_chv1_attempts) {
        sim_access_set_state(sa, SIM_STATE_PUK_REQUIRED);
    } else {
        sim_access_set_state(sa, SIM_STATE_BLOCKED);
    }
}

static uint16_t coroutine_fn sim_access_run_chv(
    SimAccess *sa,
    uint8_t ins,
    uint8_t chv,
    const uint8_t *data,
    size_t size
) {
    uint16_t sw = sim_access_select_for(sa, SIM_ACCESS_DF_GSM);
    SimHostApdu apdu = { .data = data };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, ins, 0, chv, size);
    sw = sim_access_run(sa, &apdu);
    sim_access_refresh_chv_locked(sa);
    return sw;
}

static void coroutine_fn sim_access_handle_chv1_result(SimAccess *sa, uint16_t sw) {
    if (sw == GSM11_STATUS_SUCCESS && sa->state != SIM_STATE_READY) {
        sim_access_finish_init(sa);
    } else if (sw != GSM11_STATUS_SUCCESS && sa->state != SIM_STATE_READY) {
        sim_access_update_chv_state(sa);
    }
}

uint16_t coroutine_fn sim_access_verify_chv(SimAccess *sa, enum SimAccessChv chv, const char *code) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint8_t data[SIM_CHV_SIZE];

    if (!sim_access_encode_chv(code, SIM_CHV_MIN_DIGITS, data))
        return GSM11_STATUS_WRONG_PARAMETERS;
    uint16_t sw = sim_access_run_chv(sa, GSM11_INS_VERIFY_CHV, chv, data, sizeof(data));
    if (chv == SIM_CHV1)
        sim_access_handle_chv1_result(sa, sw);
    return sw;
}

uint16_t coroutine_fn sim_access_change_chv(
    SimAccess *sa,
    enum SimAccessChv chv,
    const char *old_code,
    const char *new_code
) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint8_t data[SIM_CHV_SIZE * 2];

    if (!sim_access_encode_chv(old_code, SIM_CHV_MIN_DIGITS, data) ||
        !sim_access_encode_chv(new_code, SIM_CHV_MIN_DIGITS, &data[SIM_CHV_SIZE]))
        return GSM11_STATUS_WRONG_PARAMETERS;
    return sim_access_run_chv(sa, GSM11_INS_CHANGE_CHV, chv, data, sizeof(data));
}

uint16_t coroutine_fn sim_access_set_chv1_enabled(SimAccess *sa, bool is_enabled, const char *code) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint8_t data[SIM_CHV_SIZE];

    if (!sim_access_encode_chv(code, SIM_CHV_MIN_DIGITS, data))
        return GSM11_STATUS_WRONG_PARAMETERS;
    uint8_t ins = is_enabled ? GSM11_INS_ENABLE_CHV : GSM11_INS_DISABLE_CHV;
    return sim_access_run_chv(sa, ins, SIM_CHV1, data, sizeof(data));
}

/* GSM 11.11 section 9.2.13: UNBLOCK CHV takes the 8-digit UNBLOCK CHV and the new CHV; P2 0 means CHV1. */
uint16_t coroutine_fn sim_access_unblock_chv(
    SimAccess *sa,
    enum SimAccessChv chv,
    const char *unblock_code,
    const char *new_code
) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint8_t data[SIM_CHV_SIZE * 2];
    uint16_t sw = sim_access_select_for(sa, SIM_ACCESS_DF_GSM);
    SimHostApdu apdu = { .data = data };

    if (!sim_access_encode_chv(unblock_code, SIM_UNBLOCK_CHV_DIGITS, data) ||
        !sim_access_encode_chv(new_code, SIM_CHV_MIN_DIGITS, &data[SIM_CHV_SIZE]))
        return GSM11_STATUS_WRONG_PARAMETERS;
    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_UNBLOCK_CHV, 0, chv == SIM_CHV1 ? 0 : SIM_CHV2, sizeof(data));
    sw = sim_access_run(sa, &apdu);
    sim_access_refresh_chv_locked(sa);
    if (chv == SIM_CHV1)
        sim_access_handle_chv1_result(sa, sw);
    return sw;
}

/* GSM 11.11 section 9.2.16: RUN GSM ALGORITHM returns SRES and Kc for RAND. */
uint16_t coroutine_fn sim_access_run_gsm_algorithm(SimAccess *sa, const uint8_t *rand, uint8_t *sres, uint8_t *kc) {
    QEMU_LOCK_GUARD(&sa->lock);
    uint16_t sw = sim_access_select_for(sa, SIM_ACCESS_DF_GSM);
    SimHostApdu apdu = { .data = rand };

    if (sw != GSM11_STATUS_SUCCESS)
        return sw;
    sim_access_build_header(&apdu, GSM11_INS_RUN_GSM_ALGORITHM, 0, 0, SIM_GSM_RAND_SIZE);
    sw = sim_access_run(sa, &apdu);
    if (sw == GSM11_STATUS_SUCCESS && apdu.response_size >= SIM_GSM_ALGORITHM_RESPONSE_SIZE) {
        memcpy(sres, apdu.response, SIM_GSM_SRES_SIZE);
        memcpy(kc, &apdu.response[SIM_GSM_SRES_SIZE], SIM_GSM_KC_SIZE);
    }
    return sw;
}

/* GSM 11.14 sections 6.4 and 7: TERMINAL PROFILE, ENVELOPE, FETCH and TERMINAL RESPONSE. */
uint16_t coroutine_fn sim_access_terminal_profile(SimAccess *sa, const uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    SimHostApdu apdu = { .data = data };

    sim_access_build_header(&apdu, GSM11_INS_TERMINAL_PROFILE, 0, 0, size);
    return sim_access_run(sa, &apdu);
}

uint16_t coroutine_fn sim_access_envelope(
    SimAccess *sa,
    const uint8_t *data,
    size_t size,
    uint8_t *reply,
    size_t *reply_size
) {
    QEMU_LOCK_GUARD(&sa->lock);
    SimHostApdu apdu = { .data = data };

    sim_access_build_header(&apdu, GSM11_INS_ENVELOPE, 0, 0, size);
    uint16_t sw = sim_access_run(sa, &apdu);
    memcpy(reply, apdu.response, apdu.response_size);
    *reply_size = apdu.response_size;
    return sw;
}

uint16_t coroutine_fn sim_access_terminal_response(SimAccess *sa, const uint8_t *data, size_t size) {
    QEMU_LOCK_GUARD(&sa->lock);
    SimHostApdu apdu = { .data = data };

    sim_access_build_header(&apdu, GSM11_INS_TERMINAL_RESPONSE, 0, 0, size);
    return sim_access_run(sa, &apdu);
}

uint16_t coroutine_fn sim_access_fetch(SimAccess *sa, uint8_t length, uint8_t *data) {
    QEMU_LOCK_GUARD(&sa->lock);
    SimHostApdu apdu = { 0 };

    sim_access_build_header(&apdu, GSM11_INS_FETCH, 0, 0, length);
    uint16_t sw = sim_access_run(sa, &apdu);
    if (sw == GSM11_STATUS_SUCCESS)
        memcpy(data, apdu.response, MIN(length, apdu.response_size));
    sa->proactive_length = 0;
    return sw;
}

/* ISO/IEC 7816-3 section 8.3: the card offers its rate in TA1; TA2 forbids PPS. */
static bool coroutine_fn sim_access_negotiate_rate(SimAccess *sa) {
    bool has_ta1 = sa->atr_size > 2 && (sa->atr[1] & SIM_ACCESS_ATR_TA1_PRESENT);
    bool has_td1 = sa->atr[1] & SIM_ACCESS_ATR_TD1_PRESENT;

    if (!has_ta1 || sa->atr[2] == SIM_ACCESS_DEFAULT_FIDI)
        return true;
    if (has_td1) {
        size_t td1 = 2 + ctpop8(sa->atr[1] & 0x70);
        if (td1 < sa->atr_size && (sa->atr[td1] & SIM_ACCESS_ATR_TA2_PRESENT))
            return true;
    }
    return sim_host_negotiate(&sa->host, sa->atr[2]);
}

/* GSM 11.11 section 11.1: the ME powers the card, reads the phase and the ICCID and checks CHV1. */
static void coroutine_fn sim_access_initialize(SimAccess *sa, uint32_t generation) {
    if (!sim_host_power_on(&sa->host, sa->atr, &sa->atr_size)) {
        if (generation == sa->generation)
            sim_access_set_state(sa, SIM_STATE_ABSENT);
        return;
    }
    if (!sim_access_negotiate_rate(sa) || !sim_access_refresh_chv_locked(sa)) {
        if (generation == sa->generation)
            sim_access_set_state(sa, SIM_STATE_FAILURE);
        return;
    }
    uint8_t phase;
    sim_access_read_binary_locked(sa, SIM_ACCESS_EF_PHASE, 0, &phase, sizeof(phase));
    sim_access_read_binary_locked(sa, SIM_ACCESS_EF_ICCID, 0, sa->iccid, sizeof(sa->iccid));
    if (generation != sa->generation)
        return;

    sim_access_update_chv_state(sa);
    if (sa->state == SIM_STATE_INITIALIZING)
        sim_access_finish_init(sa);
}

static void coroutine_fn sim_access_run_init(void *opaque) {
    SimAccess *sa = opaque;
    uint32_t generation = sa->generation;
    QEMU_LOCK_GUARD(&sa->lock);

    if (generation != sa->generation)
        return;
    sim_access_set_state(sa, SIM_STATE_INITIALIZING);
    sim_access_initialize(sa, generation);
}

void sim_access_start(SimAccess *sa) {
    sim_access_stop(sa);
    Coroutine *co = qemu_coroutine_create(sim_access_run_init, sa);
    qemu_coroutine_enter(co);
}

void sim_access_stop(SimAccess *sa) {
    sa->generation++;
    sim_host_power_off(&sa->host);
    sa->atr_size = 0;
    sa->sst_size = 0;
    sa->proactive_length = 0;
    memset(sa->iccid, 0xFF, sizeof(sa->iccid));
    memset(sa->imsi, 0, sizeof(sa->imsi));
    sa->chv = (SimAccessChvStatus) { 0 };
    sim_access_set_state(sa, SIM_STATE_ABSENT);
}

void sim_access_init(SimAccess *sa, DeviceState *dev, SimAccessStateHandler *handler, void *opaque) {
    sa->state_handler = handler;
    sa->opaque = opaque;
    sa->state = SIM_STATE_ABSENT;
    qemu_co_mutex_init(&sa->lock);
    sim_host_init(&sa->host, dev, SIM_ACCESS_CLK_HZ);
}

void sim_access_finalize(SimAccess *sa) {
    sim_host_finalize(&sa->host);
}
