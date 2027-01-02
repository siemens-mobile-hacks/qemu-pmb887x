/*
 * -display page: the display and the keys of a machine over a chardev, for
 * a user interface in another process.
 *
 *   qemu-system-arm ... -display page,chardev=pg \
 *       -chardev socket,id=pg,path=<sock>
 *
 * docs/interop/page-protocol.rst specifies the stream.  The state below has
 * no lock of its own: everything here runs under the BQL.  Keys go through
 * ui/page.c's ring and guest-time timer.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include "qemu/atomic.h"
#include "qemu/audio.h"
#include "qemu/audio-capture.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "chardev/char.h"
#include "chardev/char-fe.h"
#include "crypto/secret_common.h"
#include "hw/misc/phone/accessory-connector.h"
#include "qapi/error.h"
#include "qom/object.h"
#include "system/runstate.h"
#include "ui/console.h"
#include "page.h"

#define PAGE_PROTO_VERSION      1
#define PAGE_MSG_MAX            (1 << 20)   /* type + payload */
#define PAGE_FB_CREDITS         2
#define PAGE_FB_HEADER          12
#define PAGE_STATUS_SIZE        64
#define PAGE_STATUS_PERIOD_MS   20
/*
 * unsent output past which a host has stopped reading: STATUS, CHAN 0 and
 * REC_AUDIO are dropped meanwhile, the relay's bytes wait in its ring
 */
#define PAGE_OUT_HIGH           (8 << 20)
/* serial output before HELLO, kept for after it */
#define PAGE_EARLY_MAX          (1 << 20)
#define PAGE_TOKEN_MAX          256
/* what REC_AUDIO carries of the mixed output */
#define PAGE_REC_FREQ           44100
#define PAGE_REC_CHANNELS       2
/* REC_AUDIO flags: the output voice stopped (no frames come with it) */
#define PAGE_REC_END            0x0001
#define PAGE_CAMERA_HEADER      8

enum {
    MSG_HELLO       = 0x01,
    MSG_FB          = 0x02,
    MSG_STATUS      = 0x03,
    MSG_CHAN        = 0x04,
    MSG_REC_AUDIO   = 0x05,

    MSG_KEY         = 0x81,
    MSG_FB_CREDIT   = 0x82,
    MSG_QUIT        = 0x83,
    MSG_ACCESSORY   = 0x84,
    MSG_CARD        = 0x85,
    MSG_MIC         = 0x86,
    MSG_MUTE        = 0x87,
    MSG_CHAN_IN     = 0x88,
    MSG_CHAN_OPEN   = 0x89,
    MSG_REC         = 0x8A,
    MSG_PAUSE       = 0x8B,
    MSG_CAMERA      = 0x8C,
};

enum {
    CHAN_SERIAL = 0,
    CHAN_RELAY = 1,
};

typedef enum {
    IPC_BEFORE,     /* no HELLO yet: the stream has not opened */
    IPC_UP,
    IPC_CLOSED,
} PageIpcState;

typedef struct PageIpc {
    CharFrontend chr;
    PageIpcState state;
    uint32_t caps;
    char *token;            /* HELLO's tail: the token-secret's bytes */

    GByteArray *out;
    size_t out_off;         /* written so far */
    guint out_watch;
    GByteArray *in;
    uint32_t in_skip;       /* the rest of a message too long to take */
    GByteArray *early;

    DisplayChangeListener dcl;
    uint32_t credits;
    /* what changed and was not sent, empty while dx0 >= dx1 */
    int dx0, dy0, dx1, dy1;
    QEMUBH *fb_bh;

    QEMUTimer *status_timer;
    QEMUBH *status_bh;
    uint8_t status_last[PAGE_STATUS_SIZE];
    bool status_sent;
    bool status_due;        /* the next STATUS goes out even if unchanged */
    uint32_t key_seq_received;
    uint32_t cmd_seq_done;

    QEMUBH *relay_bh;
    bool relay_waits;       /* relay_bh stopped for a backlog */

    AudioBackend *rec_be;
    CaptureVoiceOut *rec_cap;

    bool paused;            /* stopped by PAUSE, so PAUSE off starts it */

    uint8_t *camera;        /* the picture CAMERA is filling, or NULL */
    uint32_t camera_width, camera_height, camera_rows;
} PageIpc;

static PageIpc ipc;

static void ipc_flush(void);
static bool ipc_room(void);

static gboolean ipc_out_ready(void *do_not_use, GIOCondition cond,
                              void *opaque)
{
    ipc.out_watch = 0;
    ipc_flush();
    return G_SOURCE_REMOVE;
}

/* writes what the stream takes now; a watch calls back for the rest */
static void ipc_flush(void)
{
    while (ipc.out_off < ipc.out->len) {
        const uint8_t *buf = ipc.out->data + ipc.out_off;
        int len = MIN(ipc.out->len - ipc.out_off, INT_MAX);
        int n = qemu_chr_fe_write(&ipc.chr, buf, len);

        if (n > 0) {
            ipc.out_off += n;
            continue;
        }
        if (n == 0 || errno == EAGAIN) {
            if (!ipc.out_watch) {
                ipc.out_watch = qemu_chr_fe_add_watch(&ipc.chr,
                                                      G_IO_OUT | G_IO_HUP,
                                                      ipc_out_ready, NULL);
            }
            if (ipc.out_watch) {
                break;
            }
            /* a backend without watches: wait here */
            qemu_chr_fe_write_all(&ipc.chr, buf, len);
        }
        /* written, or the stream is gone and its CLOSED ends the run */
        ipc.out_off = ipc.out->len;
    }
    if (ipc.out_off == ipc.out->len) {
        g_byte_array_set_size(ipc.out, 0);
        ipc.out_off = 0;
    } else if (ipc.out_off >= PAGE_MSG_MAX) {
        g_byte_array_remove_range(ipc.out, 0, ipc.out_off);
        ipc.out_off = 0;
    }
    if (ipc.relay_waits && ipc_room()) {
        ipc.relay_waits = false;
        qemu_bh_schedule(ipc.relay_bh);
    }
}

static bool ipc_room(void)
{
    return ipc.state == IPC_UP && ipc.out->len - ipc.out_off < PAGE_OUT_HIGH;
}

/* appends a message of @len payload bytes; returns where the payload goes */
static uint8_t *ipc_msg(uint8_t type, size_t len)
{
    size_t at = ipc.out->len;

    g_byte_array_set_size(ipc.out, at + 5 + len);
    stl_le_p(ipc.out->data + at, len + 1);
    ipc.out->data[at + 4] = type;
    return ipc.out->data + at + 5;
}

static void ipc_chan(uint8_t channel, const uint8_t *buf, size_t len)
{
    while (len) {
        size_t n = MIN(len, PAGE_MSG_MAX - 2);
        uint8_t *p = ipc_msg(MSG_CHAN, n + 1);

        p[0] = channel;
        memcpy(p + 1, buf, n);
        buf += n;
        len -= n;
    }
}

static uint32_t ipc_caps(void)
{
    uint32_t caps = PAGE_CAP_KEYS_TIMED | PAGE_CAP_MUTE | PAGE_CAP_REC_AUDIO |
                    PAGE_CAP_PAUSE | PAGE_CAP_CAMERA;

    if (object_class_by_name(TYPE_ACCESSORY_CONNECTOR)) {
        caps |= PAGE_CAP_ACCESSORY;
    }
    if (page_features && page_features->caps) {
        caps |= page_features->caps();
    }
    return caps;
}

static void ipc_hello(void)
{
    size_t token_len = ipc.token ? strlen(ipc.token) : 0;
    uint8_t *p;

    ipc.caps = ipc_caps();
    p = ipc_msg(MSG_HELLO, 8 + token_len);
    stw_le_p(p, PAGE_PROTO_VERSION);
    stw_le_p(p + 2, 0);
    stl_le_p(p + 4, ipc.caps);
    if (token_len) {
        memcpy(p + 8, ipc.token, token_len);
    }
    ipc.state = IPC_UP;
    if (ipc.early) {
        ipc_chan(CHAN_SERIAL, ipc.early->data, ipc.early->len);
        g_byte_array_free(ipc.early, true);
        ipc.early = NULL;
    }
    /* what the guest drew before the stream opened has not gone out yet */
    qemu_bh_schedule(ipc.fb_bh);
    ipc_flush();
}

static void ipc_fb_dirty(int x, int y, int w, int h)
{
    if (ipc.dx0 >= ipc.dx1) {
        ipc.dx0 = x;
        ipc.dy0 = y;
        ipc.dx1 = x + w;
        ipc.dy1 = y + h;
    } else {
        ipc.dx0 = MIN(ipc.dx0, x);
        ipc.dy0 = MIN(ipc.dy0, y);
        ipc.dx1 = MAX(ipc.dx1, x + w);
        ipc.dy1 = MAX(ipc.dy1, y + h);
    }
    if (ipc.credits) {
        qemu_bh_schedule(ipc.fb_bh);
    }
}

/*
 * One FB per credit, of the rectangle that changed since the last one.  A
 * rectangle over the message limit (a console far larger than a phone's)
 * goes as bands of rows, one per credit.
 */
static void ipc_fb_bh(void *opaque)
{
    int x, y, w, h, rows, r, c;
    uint8_t *p;

    if (ipc.state != IPC_UP || !ipc.credits || !page_fb.data ||
        ipc.dx0 >= ipc.dx1) {
        return;
    }
    if (page_fb.width > UINT16_MAX || page_fb.height > UINT16_MAX) {
        /* FB's sizes are u16: a console this large is not sent */
        ipc.dx1 = ipc.dx0;
        return;
    }
    x = MAX(ipc.dx0, 0);
    y = MAX(ipc.dy0, 0);
    w = MIN(ipc.dx1, page_fb.width) - x;
    h = MIN(ipc.dy1, page_fb.height) - y;
    if (w <= 0 || h <= 0) {
        ipc.dx1 = ipc.dx0;
        return;
    }
    rows = MIN(h, (PAGE_MSG_MAX - 1 - PAGE_FB_HEADER) / (w * 4));

    p = ipc_msg(MSG_FB, PAGE_FB_HEADER + (size_t)w * rows * 4);
    stw_le_p(p, page_fb.width);
    stw_le_p(p + 2, page_fb.height);
    stw_le_p(p + 4, x);
    stw_le_p(p + 6, y);
    stw_le_p(p + 8, w);
    stw_le_p(p + 10, rows);
    p += PAGE_FB_HEADER;
    for (r = 0; r < rows; r++) {
        const uint32_t *src = (const uint32_t *)(page_fb.data +
                                                 (y + r) * page_fb.stride) + x;

        for (c = 0; c < w; c++, p += 4) {
            stl_le_p(p, src[c] & 0xffffff);
        }
    }
    ipc.credits--;

    if (rows < h) {
        ipc.dx0 = x;
        ipc.dx1 = x + w;
        ipc.dy0 = y + rows;
        ipc.dy1 = y + h;
        if (ipc.credits) {
            qemu_bh_schedule(ipc.fb_bh);
        }
    } else {
        ipc.dx1 = ipc.dx0;
    }
    ipc_flush();
}

static void ipc_gfx_update(DisplayChangeListener *dcl,
                           int x, int y, int w, int h)
{
    page_gfx_update(dcl, x, y, w, h);
    ipc_fb_dirty(x, y, w, h);
}

/* the first FB after a new surface covers all of it */
static void ipc_gfx_switch(DisplayChangeListener *dcl,
                           struct DisplaySurface *new_surface)
{
    page_gfx_switch(dcl, new_surface);
    if (new_surface) {
        ipc.dx1 = ipc.dx0;
        ipc_fb_dirty(0, 0, page_fb.width, page_fb.height);
    }
}

/* paused: the refresh timer runs at the idle rate and polls nothing */
static void ipc_refresh(DisplayChangeListener *dcl)
{
    if (!ipc.paused) {
        page_refresh(dcl);
    }
}

static const DisplayChangeListenerOps ipc_dcl_ops = {
    .dpy_name             = "page",
    .dpy_refresh          = ipc_refresh,
    .dpy_gfx_update       = ipc_gfx_update,
    .dpy_gfx_switch       = ipc_gfx_switch,
};

/*
 * Every KEY up to this seq has been handed to the phone or dropped: the
 * last one handed over while edges are queued, the last one received once
 * none is.  The ring's tail only moves on this thread.
 */
static uint32_t ipc_key_seq_done(void)
{
    if (qatomic_load_acquire(&page_keys.head) == page_keys.tail) {
        return ipc.key_seq_received;
    }
    return qatomic_read(&page_keys.seq_handed);
}

static void ipc_status_fill(uint8_t *r)
{
    const PageFeatures *f = page_features;
    int32_t card[4] = { -1, 0, 0, 0 };

    memset(r, 0, PAGE_STATUS_SIZE);
    stq_le_p(r, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    stq_le_p(r + 8, page_fb.updates);
    if ((ipc.caps & PAGE_CAP_HALTS) && f->halts) {
        stq_le_p(r + 16, f->halts());
    }
    stq_le_p(r + 24, qatomic_read(&page_keys.last_at));
    stl_le_p(r + 32, ipc_key_seq_done());
    stl_le_p(r + 36, ipc.cmd_seq_done);
    if ((ipc.caps & PAGE_CAP_CARD) && f->card_status) {
        f->card_status(card);
    }
    stl_le_p(r + 40, card[0]);
    stl_le_p(r + 44, card[1]);
    stl_le_p(r + 48, card[2]);
    stl_le_p(r + 52, card[3]);
    stl_le_p(r + 56, (ipc.caps & PAGE_CAP_GSM_STATE) && f->gsm_state ?
                     f->gsm_state() : -1);
    r[60] = (ipc.caps & PAGE_CAP_BANKED) && f->clock_banked &&
            f->clock_banked();
    r[61] = page_camera_state();
}

/* sends a STATUS only when a field changed since the last one, or is due */
static void ipc_status_send(void)
{
    uint8_t r[PAGE_STATUS_SIZE];

    if (!ipc_room()) {
        return;
    }
    ipc_status_fill(r);
    if (ipc.status_sent && !ipc.status_due &&
        !memcmp(r, ipc.status_last, sizeof(r))) {
        return;
    }
    memcpy(ipc.status_last, r, sizeof(r));
    ipc.status_sent = true;
    ipc.status_due = false;
    memcpy(ipc_msg(MSG_STATUS, sizeof(r)), r, sizeof(r));
    ipc_flush();
}

static void ipc_status_tick(void *opaque)
{
    ipc_status_send();
    timer_mod(ipc.status_timer,
              qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + PAGE_STATUS_PERIOD_MS);
}

/* at once: the key queue drained, or a command was applied */
static void ipc_status_bh(void *opaque)
{
    ipc_status_send();
}

static void ipc_cmd_done(uint32_t seq)
{
    ipc.cmd_seq_done = seq;
    qemu_bh_schedule(ipc.status_bh);
}

/*
 * The relay link: bytes the cell wrote go out as CHAN 1.  What does not
 * fit behind a backlog waits in the ring until it drains.
 */
static void ipc_relay_bh(void *opaque)
{
    uint8_t buf[4096];
    size_t n;

    while (ipc_room() &&
           (n = page_features->relay_take(buf, sizeof(buf)))) {
        ipc_chan(CHAN_RELAY, buf, n);
    }
    ipc.relay_waits = ipc.state == IPC_UP && !ipc_room();
    ipc_flush();
}

static void ipc_rec_send(const void *buf, int size, uint16_t flags)
{
    uint8_t *p;

    if (!ipc_room()) {
        return;
    }
    p = ipc_msg(MSG_REC_AUDIO, 8 + size);
    stl_le_p(p, PAGE_REC_FREQ);
    stw_le_p(p + 4, PAGE_REC_CHANNELS);
    stw_le_p(p + 6, flags);
    if (size) {
        memcpy(p + 8, buf, size);
    }
    ipc_flush();
}

/*
 * DISABLE comes when the output voice stops, once its queue has played
 * out.  A host that plays the stream cannot tell that from frames that
 * are late, so END tells it to play what it has instead of waiting for
 * more.
 */
static void ipc_rec_notify(void *opaque, audcnotification_e cmd)
{
    if (cmd == AUD_CNOTIFY_DISABLE) {
        ipc_rec_send(NULL, 0, PAGE_REC_END);
    }
}

static void ipc_rec_destroy(void *opaque)
{
}

static void ipc_rec_capture(void *opaque, const void *buf, int size)
{
    if (size > 0) {
        ipc_rec_send(buf, size, 0);
    }
}

/* a capture of the backend the board's sound plays through, as wavcapture */
static void ipc_rec(bool on)
{
    static const struct audio_capture_ops ops = {
        .notify = ipc_rec_notify,
        .capture = ipc_rec_capture,
        .destroy = ipc_rec_destroy,
    };
    struct audsettings as = {
        .freq = PAGE_REC_FREQ,
        .nchannels = PAGE_REC_CHANNELS,
        .fmt = AUDIO_FORMAT_S16,
        .big_endian = false,
    };
    Error *err = NULL;

    if (on && !ipc.rec_cap) {
        ipc.rec_be = audio_get_default_audio_be(&err);
        if (!ipc.rec_be) {
            error_report_err(err);
            return;
        }
        ipc.rec_cap = audio_be_add_capture(ipc.rec_be, &as, &ops, &ipc);
    } else if (!on && ipc.rec_cap) {
        audio_be_del_capture(ipc.rec_be, ipc.rec_cap, &ipc);
        ipc.rec_cap = NULL;
    }
}

/*
 * PAUSE is for a host whose window is away (an Android app off screen).
 * The guest stops, and guest time with it, as on QMP's stop.  This side
 * goes quiet too, or its timers would keep waking a paused qemu: the STATUS
 * timer off and this listener's refresh at the idle rate.  PAUSE off starts
 * only a guest that PAUSE stopped.
 *
 * Either way the host hears back at once, as after any command, and even
 * when nothing in the record changed: just after vm_start() the clock
 * still reads what it was held at, and a host waiting for the report would
 * otherwise wait for the next tick.
 */
static void ipc_pause(bool on)
{
    if (on && runstate_is_running()) {
        vm_stop(RUN_STATE_PAUSED);
        ipc.paused = true;
        timer_del(ipc.status_timer);
        if (ipc.dcl.ds) {
            qemu_console_listener_set_refresh(&ipc.dcl,
                                              GUI_REFRESH_INTERVAL_IDLE);
        }
    } else if (!on && ipc.paused) {
        ipc.paused = false;
        if (runstate_check(RUN_STATE_PAUSED)) {
            vm_start();
        }
        if (ipc.dcl.ds) {
            qemu_console_listener_set_refresh(&ipc.dcl,
                                              PAGE_REFRESH_INTERVAL_MIN);
        }
        timer_mod(ipc.status_timer,
                  qemu_clock_get_ms(QEMU_CLOCK_REALTIME) +
                  PAGE_STATUS_PERIOD_MS);
    }
    ipc.status_due = true;
    qemu_bh_schedule(ipc.status_bh);
}

static void ipc_mic(const uint8_t *p, size_t len)
{
    int16_t samples[1024];
    size_t count = len / 2, done = 0, i;

    if (!(ipc.caps & PAGE_CAP_MIC) || !page_features->mic_put) {
        return;
    }
    if (!count) {
        page_features->mic_put(NULL, 0);
        return;
    }
    while (done < count) {
        size_t n = MIN(count - done, ARRAY_SIZE(samples));

        for (i = 0; i < n; i++) {
            samples[i] = lduw_le_p(p + 2 * (done + i));
        }
        page_features->mic_put(samples, n);
        done += n;
    }
}

/* a picture is over the message limit, so it comes as bands of rows in order */
static void ipc_camera(const uint8_t *p, size_t len)
{
    uint32_t width, height, y, rows;
    size_t row_bytes;

    if (len < PAGE_CAMERA_HEADER) {
        return;
    }
    width = lduw_le_p(p);
    height = lduw_le_p(p + 2);
    y = lduw_le_p(p + 4);
    rows = lduw_le_p(p + 6);
    row_bytes = (size_t)width * 3;

    if (y == 0) {
        ipc.camera = page_camera_buf(width, height);
        ipc.camera_width = width;
        ipc.camera_height = height;
        ipc.camera_rows = 0;
    }
    if (!ipc.camera || width != ipc.camera_width ||
        height != ipc.camera_height || y != ipc.camera_rows ||
        !rows || rows > height - y ||
        len - PAGE_CAMERA_HEADER != row_bytes * rows) {
        ipc.camera = NULL;
        return;
    }
    memcpy(ipc.camera + row_bytes * y, p + PAGE_CAMERA_HEADER,
           row_bytes * rows);
    ipc.camera_rows += rows;
    if (ipc.camera_rows == height) {
        ipc.camera = NULL;
        page_camera_put();
    }
}

static void ipc_handle(uint8_t type, const uint8_t *p, size_t len)
{
    const PageFeatures *f = page_features;

    switch (type) {
    case MSG_KEY: {
        uint32_t seq, lnx;
        int32_t after_us;

        if (len < 16) {
            return;
        }
        seq = ldl_le_p(p);
        lnx = ldl_le_p(p + 4);
        after_us = ldl_le_p(p + 12);
        ipc.key_seq_received = seq;
        page_key_push(lnx, p[8], after_us < 0 ? -1 : after_us * 1000LL, seq);
        break;
    }
    case MSG_FB_CREDIT:
        if (len < 4) {
            return;
        }
        ipc.credits += MIN(ldl_le_p(p), UINT32_MAX - ipc.credits);
        qemu_bh_schedule(ipc.fb_bh);
        break;
    case MSG_QUIT:
        page_quit();
        break;
    case MSG_ACCESSORY: {
        g_autofree char *name = NULL;

        if (len < 4) {
            return;
        }
        name = g_strndup((const char *)p + 4,
                         MIN(len - 4, PAGE_ACCESSORY_NAME_MAX - 1));
        if (ipc.caps & PAGE_CAP_ACCESSORY) {
            page_accessory_plug(name);
        }
        ipc_cmd_done(ldl_le_p(p));
        break;
    }
    case MSG_CARD: {
        g_autofree char *path = NULL;

        if (len < 8) {
            return;
        }
        if ((ipc.caps & PAGE_CAP_CARD) && f->card) {
            path = g_strndup((const char *)p + 8, len - 8);
            f->card(p[4], path);
        }
        ipc_cmd_done(ldl_le_p(p));
        break;
    }
    case MSG_MIC:
        ipc_mic(p, len);
        break;
    case MSG_CAMERA:
        ipc_camera(p, len);
        break;
    case MSG_MUTE:
        if (len >= 1) {
            audio_set_output_muted(p[0]);
        }
        break;
    case MSG_REC:
        if (len >= 1) {
            ipc_rec(p[0]);
        }
        break;
    case MSG_PAUSE:
        if (len >= 1) {
            ipc_pause(p[0]);
        }
        break;
    case MSG_CHAN_IN:
        if (len >= 1 && p[0] == CHAN_RELAY && (ipc.caps & PAGE_CAP_RELAY) &&
            f->relay_put && f->relay_put(p + 1, len - 1) < len - 1) {
            warn_report_once("page: the relay's input ring is full, "
                             "bytes dropped");
        }
        break;
    case MSG_CHAN_OPEN:
        if (len >= 2 && p[0] == CHAN_RELAY && (ipc.caps & PAGE_CAP_RELAY) &&
            f->relay_open) {
            f->relay_open(p[1]);
        }
        break;
    default:
        /* a type this side does not know: dropped */
        break;
    }
}

static int ipc_can_read(void *opaque)
{
    return 65536;
}

static void ipc_read(void *opaque, const uint8_t *buf, int size)
{
    size_t off = 0;

    if (ipc.in_skip) {
        uint32_t n = MIN(ipc.in_skip, size);

        ipc.in_skip -= n;
        buf += n;
        size -= n;
    }
    g_byte_array_append(ipc.in, buf, size);

    while (ipc.in->len - off >= 4) {
        uint32_t len = ldl_le_p(ipc.in->data + off);
        size_t avail = ipc.in->len - off - 4;

        if (len == 0 || len > PAGE_MSG_MAX) {
            warn_report_once("page: dropped a message of length %" PRIu32,
                             len);
            off += 4 + MIN(len, avail);
            ipc.in_skip = len - MIN(len, avail);
            continue;
        }
        if (avail < len) {
            break;
        }
        ipc_handle(ipc.in->data[off + 4], ipc.in->data + off + 5, len - 1);
        off += 4 + len;
    }
    g_byte_array_remove_range(ipc.in, 0, off);
}

static void ipc_event(void *opaque, QEMUChrEvent event)
{
    switch (event) {
    case CHR_EVENT_OPENED:
        if (ipc.state == IPC_BEFORE) {
            ipc_hello();
        }
        break;
    case CHR_EVENT_CLOSED:
        /* a host that went away must not leave an orphaned emulator */
        if (ipc.state != IPC_CLOSED) {
            ipc.state = IPC_CLOSED;
            page_quit();
        }
        break;
    default:
        break;
    }
}

/* -chardev page-serial: what the guest writes goes out as CHAN 0 */
static int page_serial_write(Chardev *chr, const uint8_t *buf, int len)
{
    if (ipc.state == IPC_BEFORE) {
        if (!ipc.early) {
            ipc.early = g_byte_array_new();
        }
        if (ipc.early->len < PAGE_EARLY_MAX) {
            g_byte_array_append(ipc.early, buf,
                                MIN(len, PAGE_EARLY_MAX - ipc.early->len));
        }
    } else if (ipc_room()) {
        ipc_chan(CHAN_SERIAL, buf, len);
        ipc_flush();
    }
    return len;
}

static void page_serial_class_init(ObjectClass *oc, const void *data)
{
    ChardevClass *cc = CHARDEV_CLASS(oc);

    cc->chr_write = page_serial_write;
}

static const TypeInfo page_serial_type = {
    .name = "chardev-page-serial",
    .parent = TYPE_CHARDEV,
    .class_init = page_serial_class_init,
};

static void page_ipc_display_init(DisplayState *ds, DisplayOptions *opts)
{
    Chardev *chr = qemu_chr_find(opts->u.page.chardev);
    QemuConsole *con;

    if (!chr) {
        error_report("page display: no chardev '%s'", opts->u.page.chardev);
        exit(1);
    }
    if (opts->u.page.token_secret) {
        ipc.token = qcrypto_secret_lookup_as_utf8(opts->u.page.token_secret,
                                                  &error_fatal);
        if (strlen(ipc.token) > PAGE_TOKEN_MAX) {
            error_report("page display: the token is over %d bytes",
                         PAGE_TOKEN_MAX);
            exit(1);
        }
    }
    ipc.out = g_byte_array_new();
    ipc.in = g_byte_array_new();
    ipc.credits = PAGE_FB_CREDITS;
    ipc.fb_bh = qemu_bh_new(ipc_fb_bh, NULL);
    ipc.status_bh = qemu_bh_new(ipc_status_bh, NULL);
    ipc.status_timer = timer_new_ms(QEMU_CLOCK_REALTIME, ipc_status_tick, NULL);
    page_keys.drained_bh = ipc.status_bh;
    if (page_features && page_features->relay_notify) {
        ipc.relay_bh = qemu_bh_new(ipc_relay_bh, NULL);
        page_features->relay_notify(ipc.relay_bh);
    }

    /* HELLO goes out from here when the stream is open already */
    qemu_chr_fe_init(&ipc.chr, chr, &error_fatal);
    qemu_chr_fe_set_handlers(&ipc.chr, ipc_can_read, ipc_read, ipc_event,
                             NULL, NULL, NULL, true);

    page_core_init();
    timer_mod(ipc.status_timer,
              qemu_clock_get_ms(QEMU_CLOCK_REALTIME) + PAGE_STATUS_PERIOD_MS);

    /*
     * Console 0 is the machine's first graphic console when it has one:
     * graphic consoles are numbered before text ones.  A run without any
     * console, such as -machine none -monitor none to read HELLO's caps, gets
     * no listener.
     */
    con = qemu_console_lookup_by_index(0);
    if (!con) {
        return;
    }
    qemu_console_register_listener(con, &ipc.dcl, &ipc_dcl_ops);
    qemu_console_listener_set_refresh(&ipc.dcl, PAGE_REFRESH_INTERVAL_MIN);
}

static QemuDisplay qemu_display_page = {
    .type   = DISPLAY_TYPE_PAGE,
    .init   = page_ipc_display_init,
};

static void register_page_display(void)
{
    qemu_display_register(&qemu_display_page);
    type_register_static(&page_serial_type);
}
type_init(register_page_display);
