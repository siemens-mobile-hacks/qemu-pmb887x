/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/coroutine.h"
#include "hw/modem/sim-host.h"
#include "hw/smartcard/gsm11.h"

#define SIM_ACCESS_ICCID_SIZE 10
#define SIM_ACCESS_IMSI_SIZE 9
#define SIM_ACCESS_SST_MAX 16

/* GSM 11.11 section 9.3: the files a select reaches. */
enum SimAccessFileType {
    SIM_FILE_MF = 0x01,
    SIM_FILE_DF = 0x02,
    SIM_FILE_EF = 0x04,
};

enum SimAccessEfStructure {
    SIM_EF_TRANSPARENT = 0x00,
    SIM_EF_LINEAR_FIXED = 0x01,
    SIM_EF_CYCLIC = 0x03,
};

enum SimAccessState {
    SIM_STATE_ABSENT,
    SIM_STATE_INITIALIZING,
    SIM_STATE_PIN_REQUIRED,
    SIM_STATE_PUK_REQUIRED,
    SIM_STATE_READY,
    SIM_STATE_BLOCKED,
    SIM_STATE_FAILURE,
};

/* GSM 11.11 section 9.3: the secret codes; the UNBLOCK CHV of a CHV has its number. */
enum SimAccessChv {
    SIM_CHV1 = 1,
    SIM_CHV2 = 2,
};

typedef struct SimAccess SimAccess;
typedef struct SimAccessFile SimAccessFile;
typedef struct SimAccessChvStatus SimAccessChvStatus;

struct SimAccessFile {
    uint16_t id;
    enum SimAccessFileType type;
    enum SimAccessEfStructure structure;
    uint16_t size;
    uint8_t record_size;
    uint8_t record_count;
    bool is_invalidated;
};

/* GSM 11.11 section 9.2.1, detail 2: the attempts left of each secret code; 0 means blocked. */
struct SimAccessChvStatus {
    bool is_chv1_enabled;
    uint8_t chv1_attempts;
    uint8_t unblock_chv1_attempts;
    uint8_t chv2_attempts;
    uint8_t unblock_chv2_attempts;
};

typedef void SimAccessStateHandler(void *opaque, enum SimAccessState state);

/* The mobile equipment side of the SIM: GSM 11.11 commands over the T=0 host. */
struct SimAccess {
    SimHost host;
    CoMutex lock;
    enum SimAccessState state;
    SimAccessStateHandler *state_handler;
    void *opaque;
    uint32_t generation;

    uint8_t atr[SIM_HOST_ATR_MAX];
    size_t atr_size;
    uint8_t iccid[SIM_ACCESS_ICCID_SIZE];
    uint8_t imsi[SIM_ACCESS_IMSI_SIZE];
    uint8_t sst[SIM_ACCESS_SST_MAX];
    size_t sst_size;
    SimAccessChvStatus chv;
    uint8_t proactive_length;
};

void sim_access_init(SimAccess *sa, DeviceState *dev, SimAccessStateHandler *handler, void *opaque);
void sim_access_finalize(SimAccess *sa);
void sim_access_start(SimAccess *sa);
void sim_access_stop(SimAccess *sa);

bool sim_access_has_service(SimAccess *sa, unsigned service);
uint16_t sim_access_get_parent(uint16_t id);
void sim_access_get_imsi_digits(SimAccess *sa, char *digits, size_t size);
void sim_access_get_iccid_digits(SimAccess *sa, char *digits, size_t size);

size_t sim_access_get_default_path(uint16_t id, uint16_t *path);
bool coroutine_fn sim_access_transceive(SimAccess *sa, SimHostApdu *apdu);
bool coroutine_fn sim_access_run_on_file(SimAccess *sa, const uint16_t *path, size_t path_size, SimHostApdu *apdu);
bool coroutine_fn sim_access_select(SimAccess *sa, uint16_t id, SimAccessFile *file, uint16_t *sw);
bool coroutine_fn sim_access_select_path(
    SimAccess *sa,
    const uint16_t *path,
    size_t path_size,
    SimAccessFile *file,
    uint16_t *sw
);
uint16_t coroutine_fn sim_access_read_binary(SimAccess *sa, uint16_t id, uint16_t offset, uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_update_binary(
    SimAccess *sa,
    uint16_t id,
    uint16_t offset,
    const uint8_t *data,
    size_t size
);
uint16_t coroutine_fn sim_access_read_record(SimAccess *sa, uint16_t id, uint8_t record, uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_read_records(
    SimAccess *sa,
    uint16_t id,
    uint8_t first,
    size_t count,
    size_t record_size,
    uint8_t *records
);
uint16_t coroutine_fn sim_access_update_record(
    SimAccess *sa,
    uint16_t id,
    uint8_t record,
    const uint8_t *data,
    size_t size
);
uint16_t coroutine_fn sim_access_update_previous_record(SimAccess *sa, uint16_t id, const uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_increase(SimAccess *sa, uint16_t id, uint32_t value, uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_set_invalidated(SimAccess *sa, uint16_t id, bool is_invalidated);

uint16_t coroutine_fn sim_access_verify_chv(SimAccess *sa, enum SimAccessChv chv, const char *code);
uint16_t coroutine_fn sim_access_change_chv(
    SimAccess *sa,
    enum SimAccessChv chv,
    const char *old_code,
    const char *new_code
);
uint16_t coroutine_fn sim_access_set_chv1_enabled(SimAccess *sa, bool is_enabled, const char *code);
uint16_t coroutine_fn sim_access_unblock_chv(
    SimAccess *sa,
    enum SimAccessChv chv,
    const char *unblock_code,
    const char *new_code
);
bool coroutine_fn sim_access_refresh_chv(SimAccess *sa);
uint16_t coroutine_fn sim_access_run_gsm_algorithm(SimAccess *sa, const uint8_t *rand, uint8_t *sres, uint8_t *kc);
uint16_t coroutine_fn sim_access_terminal_profile(SimAccess *sa, const uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_envelope(
    SimAccess *sa,
    const uint8_t *data,
    size_t size,
    uint8_t *reply,
    size_t *reply_size
);
uint16_t coroutine_fn sim_access_terminal_response(SimAccess *sa, const uint8_t *data, size_t size);
uint16_t coroutine_fn sim_access_fetch(SimAccess *sa, uint8_t length, uint8_t *data);
