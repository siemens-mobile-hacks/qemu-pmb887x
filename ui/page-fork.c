/*
 * The page's reach into this fork's own features, which upstream's qemu
 * does not have: the memory card while running (card assist), the cell's
 * state for the page's indicator (ms-state) and the GSM relay link.  Kept
 * apart from the display core (ui/page.c), which works without them.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include "qemu/atomic.h"
#include "chardev/char.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qapi/error.h"
#include "qapi/qapi-commands-block.h"
#include "qemu/option.h"
#include "qom/object.h"
#include "system/blockdev.h"
#include "system/cpu-timers.h"
#include "page.h"
#include "page-fork.h"

/* ------------------------------------------------------------------ */
/* Memory card: eject / insert the SD image                            */
/* ------------------------------------------------------------------ */

/*
 * PMB887X-WEB FEATURE (card assist): the page boots with "-drive if=sd,
 * format=raw,file=<path>", its copy of the image (MEMFS on wasm, the run
 * directory natively), and syncs that image with a host folder. To change it
 * under a running phone it ejects the card, waits until page_card_done has
 * counted it, reads or rewrites the file, and inserts it again by path.
 * Each runs as a bottom half under the BQL: the card leaves the sd-slot
 * (through the card assist when the page made one, which tells the
 * firmware: PMB887X-WEB FEATURE, hw/board/generic-board/card-assist.c), then the
 * drive "sd0" is closed; an insert opens the new image, then puts the card
 * back.
 */
int32_t page_card_done;

static void page_card_bh(void *opaque)
{
    g_autofree char *path = opaque;
    Error *err = NULL;

    if (path) {
        qmp_blockdev_change_medium("sd0", NULL, path, "raw", false, false,
                                   false, 0, &err);
        if (!err) {
            pmb887x_card_set_inserted(true, &err);
        }
    } else if (pmb887x_card_set_inserted(false, &err)) {
        qmp_eject("sd0", NULL, true, true, &err);
    }
    if (err) {
        error_report_err(err);
    }
    qatomic_inc(&page_card_done);
}

void page_card_eject(void)
{
    if (!page_machine_ready()) {
        return;
    }
    aio_bh_schedule_oneshot(qemu_get_aio_context(), page_card_bh, NULL);
}

void page_card_insert(const char *path)
{
    if (!page_machine_ready()) {
        return;
    }
    aio_bh_schedule_oneshot(qemu_get_aio_context(), page_card_bh,
                            g_strndup(path, PAGE_CARD_PATH_MAX - 1));
}

/*
 * clean unmount before a change (card-assist.c): the phone writes its FAT
 * and drops its cache, as with "Eject card", so the change that follows
 * gives no "Data lost" note. pmb887x_card_unmount_state: 0 none, 1 pending,
 * 2 sent, 3 not possible (no card assist, no GBS_SendMessage found, no card
 * server). Pending is set on the caller's thread, so a caller that polls
 * the state right after this call sees the unmount it asked for.
 */
static void page_card_unmount_bh(void *opaque)
{
    pmb887x_card_unmount();
}

void page_card_unmount(void)
{
    if (!page_machine_ready()) {
        return;
    }
    qatomic_set(&pmb887x_card_unmount_state, 1);
    aio_bh_schedule_oneshot(qemu_get_aio_context(), page_card_unmount_bh, NULL);
}

/* ------------------------------------------------------------------ */
/* The cell's state                                                    */
/* ------------------------------------------------------------------ */

/*
 * PMB887X-WEB FEATURE (page display): the phone as the GSM cell sees it,
 * for the page's indicator: the gsm-bts object's read-only "ms-state"
 * (GSM_BTS_MS_* in hw/gsm/gsm-bts.h: 1 registered, 2 GPRS attached, 4 PDP
 * context active).
 * The object is read under the BQL in a bottom half; page_gsm_state()
 * returns what the last one read and asks for the next, so a caller
 * polling it once a second sees a change within two polls.
 */
static int gsm_state;
static int gsm_bh_pending;

static void page_gsm_state_bh(void *opaque)
{
    static Object *bts;

    if (!bts) {
        bts = object_resolve_path_type("", "gsm-bts", NULL);
    }
    if (bts) {
        qatomic_set(&gsm_state,
                    object_property_get_uint(bts, "ms-state", NULL));
    }
    qatomic_store_release(&gsm_bh_pending, 0);
}

int32_t page_gsm_state(void)
{
    if (page_machine_ready() && !qatomic_xchg(&gsm_bh_pending, 1)) {
        aio_bh_schedule_oneshot(qemu_get_aio_context(), page_gsm_state_bh,
                                NULL);
    }
    return qatomic_read(&gsm_state);
}

/* ------------------------------------------------------------------ */
/* GSM relay: the cell's link to the PC relay, through the page        */
/* ------------------------------------------------------------------ */

/*
 * PMB887X-WEB FEATURE (relay): the gsm-bts cell's services
 * (hw/gsm/gsm-relay.c, doc/gsm-relay.md) talk to a relay server over a
 * chardev; a browser has no TCP, so the page boots "-chardev wasm-gsm,
 * id=gsmrelay -object gsm-bts,...,relay=gsmrelay" and carries the bytes
 * over a WebSocket (site/gsm-relay.js); natively "-chardev page-relay" is
 * the same link, carried as the protocol's CHAN 1 (ui/page-ipc.c).  What
 * the cell writes waits in
 * relay_out until the page takes it with page_relay_take(); what the page
 * puts with page_relay_put() waits in relay_in for a bottom half that hands
 * it to the cell under the BQL.  The page says when its WebSocket opens or
 * closes (page_relay_open), which the cell sees as the chardev's
 * OPENED/CLOSED.  Byte rings with one producer and one consumer each, like
 * the key ring.
 *
 * Each PageLink has independent rings and a generation counter. A close
 * followed by an open during a stall still emits both events. Discard
 * input before in_mark and output before out_mark so a new connection
 * never receives stale bytes. The wasm-bt link carries the BRF6150 H4
 * stream and uses the same open, close and backpressure semantics.
 */
#define RELAY_RING_SIZE 65536   /* power of two */
#define RELAY_CHUNK     4096

typedef struct {
    uint8_t data[RELAY_RING_SIZE];
    unsigned int head;
    unsigned int tail;
} PageByteRing;

/* Independent streams so GSM and Bluetooth can run simultaneously. */
typedef struct {
    PageByteRing out, in;
    Chardev *chr;
    QEMUBH *bh;
    int want_open;         /* what the page asked for */
    unsigned int gen;          /* the page's opens and closes */
    unsigned int in_mark;      /* in.tail at the last one */
    unsigned int gen_done;     /* last generation seen by the guest */
    unsigned int out_mark;     /* out.tail when it was */
    bool is_open;      /* guest-visible state (BQL) */
    QEMUBH *notify_bh; /* output notification for native IPC */
} PageLink;

static PageLink gsm, bluetooth;
static int bt_powered;

static PageLink *page_link(Chardev *chr)
{
    return !strcmp(object_get_typename(OBJECT(chr)), "chardev-wasm-bt")
        ? &bluetooth : &gsm;
}

static size_t byte_ring_push(PageByteRing *r, const uint8_t *data, size_t len)
{
    unsigned int tail = qatomic_read(&r->tail);
    size_t room = RELAY_RING_SIZE - (tail - qatomic_load_acquire(&r->head));
    size_t i;

    len = MIN(len, room);
    for (i = 0; i < len; i++) {
        r->data[(tail + i) & (RELAY_RING_SIZE - 1)] = data[i];
    }
    qatomic_store_release(&r->tail, tail + len);
    return len;
}

static size_t byte_ring_pop(PageByteRing *r, uint8_t *out, size_t max)
{
    unsigned int head = qatomic_read(&r->head);
    size_t len = MIN(max, qatomic_load_acquire(&r->tail) - head);
    size_t i;

    for (i = 0; i < len; i++) {
        out[i] = r->data[(head + i) & (RELAY_RING_SIZE - 1)];
    }
    qatomic_store_release(&r->head, head + len);
    return len;
}

static int page_relay_chr_write(Chardev *chr, const uint8_t *buf, int len)
{
    PageLink *link = page_link(chr);
    size_t n;

    /*
     * No page: dropped. A full ring (a page that has not read for a while)
     * takes what fits and says so; the cell keeps the rest and its frames
     * stay whole (gsm_relay_flush).
     */
    if (!link->is_open) {
        return len;
    }
    n = byte_ring_push(&link->out, buf, len);
    if (n && link->notify_bh) {
        qemu_bh_schedule(link->notify_bh);
    }
    return n;
}

static void page_relay_bh(void *opaque)
{
    PageLink *link = opaque;
    uint8_t chunk[RELAY_CHUNK];
    unsigned int gen = qatomic_load_acquire(&link->gen);
    size_t len;

    if (!link->chr) {
        return;
    }
    if (gen != qatomic_read(&link->gen_done)) {
        unsigned int mark = qatomic_read(&link->in_mark);

        if ((int) (mark - qatomic_read(&link->in.head)) > 0) {
            qatomic_store_release(&link->in.head, mark);
        }
        if (link->is_open) {
            link->is_open = false;
            qemu_chr_be_event(link->chr, CHR_EVENT_CLOSED);
        }
        qatomic_set(&link->out_mark, qatomic_read(&link->out.tail));
        if (qatomic_read(&link->want_open)) {
            link->is_open = true;
            qemu_chr_be_event(link->chr, CHR_EVENT_OPENED);
        }
        qatomic_store_release(&link->gen_done, gen);
    }
    while (link->is_open) {
        size_t room = qemu_chr_be_can_write(link->chr);

        if (!room || !(len = byte_ring_pop(&link->in, chunk, MIN(room, sizeof(chunk))))) {
            break;
        }
        qemu_chr_be_write(link->chr, chunk, len);
    }
}

/* not opened here: the cell hears OPENED when the page's link opens */
static bool page_relay_chr_open(Chardev *chr, ChardevBackend *backend,
                                Error **errp)
{
    PageLink *link = page_link(chr);

    if (link->chr) {
        error_setg(errp, "only one %s chardev",
                   object_get_typename(OBJECT(chr)) + strlen("chardev-"));
        return false;
    }
    link->chr = chr;
    link->bh = qemu_bh_new(page_relay_bh, link);
    return true;
}

static void page_link_accept_input(Chardev *chr)
{
    PageLink *link = page_link(chr);
    if (link->bh && qatomic_read(&link->in.head) != qatomic_read(&link->in.tail)) {
        qemu_bh_schedule(link->bh);
    }
}

static void page_relay_chr_class_init(ObjectClass *oc, const void *data)
{
    ChardevClass *cc = CHARDEV_CLASS(oc);

    cc->chr_accept_input = page_link_accept_input;
    cc->chr_open = page_relay_chr_open;
    cc->chr_write = page_relay_chr_write;
}

#ifdef CONFIG_WASM_UI
static void page_bt_power(Chardev *chr, int on)
{
    qatomic_set(&bt_powered, on);
}

static void page_bt_chr_class_init(ObjectClass *oc, const void *data)
{
    page_relay_chr_class_init(oc, data);
    CHARDEV_CLASS(oc)->chr_set_fe_open = page_bt_power;
}
#endif

/* one chardev per transport, named as the page boots it */
static const TypeInfo page_relay_chr_types[] = {
#ifdef CONFIG_WASM_UI
    {
        .name = "chardev-wasm-bt",
        .parent = TYPE_CHARDEV,
        .class_init = page_bt_chr_class_init,
    }, {
        .name = "chardev-wasm-gsm",
        .parent = TYPE_CHARDEV,
        .class_init = page_relay_chr_class_init,
    },
#endif
#ifdef CONFIG_PAGE_DISPLAY
    {
        .name = "chardev-page-relay",
        .parent = TYPE_CHARDEV,
        .class_init = page_relay_chr_class_init,
    },
#endif
};

DEFINE_TYPES(page_relay_chr_types)

/* The page's link to the relay is up or down. */
static void page_link_open(PageLink *link, bool open)
{
    if (!link->bh) {
        return;
    }
    qatomic_set(&link->in_mark, qatomic_read(&link->in.tail));
    qatomic_set(&link->want_open, open);
    qatomic_store_release(&link->gen, link->gen + 1);
    qemu_bh_schedule(link->bh);
}

/* bytes for the relay, at most @max of them copied to @out; 0 if none */
static size_t page_link_take(PageLink *link, uint8_t *out, size_t max)
{
    unsigned int mark;

    if (qatomic_load_acquire(&link->gen_done) != qatomic_read(&link->gen)) {
        return 0;
    }
    mark = qatomic_read(&link->out_mark);
    if ((int) (mark - qatomic_read(&link->out.head)) > 0) {
        qatomic_store_release(&link->out.head, mark);
    }
    return byte_ring_pop(&link->out, out, max);
}

/* hand the cell @len bytes; returns how many fit */
static size_t page_link_put(PageLink *link, const uint8_t *data, size_t len)
{
    size_t n;

    if (!link->bh || !len) {
        return 0;
    }
    n = byte_ring_push(&link->in, data, len);
    qemu_bh_schedule(link->bh);
    return n;
}

bool page_relay_ready(void)
{
    return gsm.bh != NULL;
}

void page_relay_open(bool open)
{
    page_link_open(&gsm, open);
}

size_t page_relay_take(uint8_t *out, size_t max)
{
    return page_link_take(&gsm, out, max);
}

size_t page_relay_put(const uint8_t *data, size_t len)
{
    return page_link_put(&gsm, data, len);
}

bool page_bt_ready(void)
{
    return bluetooth.bh != NULL && qatomic_read(&bt_powered);
}

void page_bt_open(bool open)
{
    page_link_open(&bluetooth, open);
}

size_t page_bt_take(uint8_t *out, size_t max)
{
    return page_link_take(&bluetooth, out, max);
}

size_t page_bt_put(const uint8_t *data, size_t len)
{
    return page_link_put(&bluetooth, data, len);
}

/* ------------------------------------------------------------------ */
/* The features, for a transport that cannot link against them        */
/* ------------------------------------------------------------------ */

static uint32_t page_fork_caps(void)
{
    uint32_t caps = PAGE_CAP_MIC | PAGE_CAP_BANKED;

    if (object_class_by_name("pmb887x-card-assist")) {
        caps |= PAGE_CAP_CARD;
    }
    if (object_class_by_name("gsm-bts")) {
        caps |= PAGE_CAP_GSM_STATE | PAGE_CAP_RELAY;
    }
    return caps;
}

/*
 * The image the card was booted with: the only one a host's insert may name.
 * Any other path would be opened read-write as the card, whatever file it
 * is, or whatever a json: or protocol name makes of it.
 */
static bool page_fork_card_image(const char *path)
{
    DriveInfo *dinfo = drive_get(IF_SD, 0, 0);
    const char *booted = dinfo ? qemu_opt_get(dinfo->opts, "file") : NULL;

    return booted && !strcmp(path, booted);
}

static void page_fork_card(unsigned int op, const char *path)
{
    switch (op) {
    case PAGE_CARD_EJECT:
        page_card_eject();
        break;
    case PAGE_CARD_INSERT:
        if (!page_fork_card_image(path)) {
            error_report("page: a card insert names '%s', not the card's image",
                         path);
            break;
        }
        page_card_insert(path);
        break;
    case PAGE_CARD_UNMOUNT:
        page_card_unmount();
        break;
    }
}

static void page_fork_card_status(int32_t out[4])
{
    out[0] = qatomic_read(&pmb887x_card_state);
    out[1] = qatomic_read(&pmb887x_card_writes);
    out[2] = qatomic_read(&page_card_done);
    out[3] = qatomic_read(&pmb887x_card_unmount_state);
}

static size_t page_fork_mic_put(const int16_t *samples, size_t count)
{
    return page_mic_put(samples, count);
}

/* under the BQL, read at once; the cell exists from the machine's start */
static int32_t page_fork_gsm_state(void)
{
    static Object *bts;
    static bool looked;

    if (!looked) {
        bts = object_resolve_path_type("", "gsm-bts", NULL);
        looked = true;
    }
    return bts ? object_property_get_uint(bts, "ms-state", NULL) : -1;
}

static bool page_fork_clock_banked(void)
{
    return cpu_clock_banked();
}

static void page_fork_relay_notify(QEMUBH *bh)
{
    gsm.notify_bh = bh;
}

static const PageFeatures page_fork_features = {
    .caps = page_fork_caps,
    .card = page_fork_card,
    .card_status = page_fork_card_status,
    .mic_put = page_fork_mic_put,
    .gsm_state = page_fork_gsm_state,
    .clock_banked = page_fork_clock_banked,
    .relay_open = page_relay_open,
    .relay_put = page_relay_put,
    .relay_take = page_relay_take,
    .relay_notify = page_fork_relay_notify,
};

static void page_fork_register(void)
{
    page_features = &page_fork_features;
}
type_init(page_fork_register);
