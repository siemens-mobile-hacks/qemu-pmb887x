/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 3GPP TS 27.010 section 5.2.1.2: the DLCI has six bits; DLCI 0 carries the control channel. */
#define CMUX_DLCIS 64
/* 3GPP TS 27.010 section 5.7.2: the default maximum information field length in basic mode. */
#define CMUX_DEFAULT_N1 31
/* The longest information field the model takes; longer frames are dropped. */
#define CMUX_INFO_MAX 1024
/* Address, control, two length octets, the information field and the FCS. */
#define CMUX_FRAME_MAX (4 + CMUX_INFO_MAX + 1)

typedef struct CmuxServer CmuxServer;
typedef struct CmuxServerOps CmuxServerOps;

struct CmuxServerOps {
    void (*transmit)(void *opaque, const uint8_t *data, size_t size);
    void (*receive)(void *opaque, uint8_t dlci, const uint8_t *data, size_t size);
    /* The TE closed the multiplexer with CLD or DISC of DLCI 0. */
    void (*close)(void *opaque);
    /* The TE closed one channel with DISC. */
    void (*close_channel)(void *opaque, uint8_t dlci);
    /* 3GPP TS 27.010 section 5.4.6.3.7: the RTC signal of a channel, the DTR of the TE. */
    void (*set_ready)(void *opaque, uint8_t dlci, bool is_ready);
};

/* The responding station of a 3GPP TS 27.010 basic option multiplexer. */
struct CmuxServer {
    const CmuxServerOps *ops;
    void *opaque;
    uint8_t frame[CMUX_FRAME_MAX];
    size_t frame_size;
    bool is_in_frame;
    bool is_open[CMUX_DLCIS];
};

void cmux_server_init(CmuxServer *s, const CmuxServerOps *ops, void *opaque);
void cmux_server_reset(CmuxServer *s);
void cmux_server_receive_byte(CmuxServer *s, uint8_t byte);
void cmux_server_send(CmuxServer *s, uint8_t dlci, const uint8_t *data, size_t size);
