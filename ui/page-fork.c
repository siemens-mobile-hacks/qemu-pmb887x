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
 * firmware: PMB887X-WEB FEATURE, hw/arm/pmb887x/card-assist.c), then the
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
 * Every open or close is a new link, even a close and an open the bottom
 * half sees as one (the page redials within a stall): relay_gen counts
 * them, and the bottom half answers each new count with CLOSED (if the cell
 * had a link) and OPENED (if the page has one). Neither link's bytes reach
 * the other: relay_in is dropped up to relay_in_mark, where it stood at the
 * page's last open or close; the page takes nothing from relay_out until
 * the bottom half has caught up (relay_gen_done) and skips what the cell
 * wrote before it heard CLOSED (relay_out_mark).
 */
#define RELAY_RING_SIZE 65536   /* power of two */
#define RELAY_CHUNK     4096

typedef struct {
    uint8_t data[RELAY_RING_SIZE];
    unsigned int head;
    unsigned int tail;
} PageByteRing;

static PageByteRing relay_out, relay_in;
static Chardev *relay_chr;
static QEMUBH *relay_bh;
static int relay_want_open;     /* what the page asked for */
static unsigned int relay_gen;          /* the page's opens and closes */
static unsigned int relay_in_mark;      /* relay_in.tail at the last one */
static unsigned int relay_gen_done;     /* the last one the cell was told of */
static unsigned int relay_out_mark;     /* relay_out.tail when it was */
static bool relay_is_open;      /* what the cell was told (BQL) */
static QEMUBH *relay_notify_bh; /* a transport that is told of relay_out */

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
    size_t n;

    /*
     * No page: dropped. A full ring (a page that has not read for a while)
     * takes what fits and says so; the cell keeps the rest and its frames
     * stay whole (gsm_relay_flush).
     */
    if (!relay_is_open) {
        return len;
    }
    n = byte_ring_push(&relay_out, buf, len);
    if (n && relay_notify_bh) {
        qemu_bh_schedule(relay_notify_bh);
    }
    return n;
}

static void page_relay_bh(void *opaque)
{
    uint8_t chunk[RELAY_CHUNK];
    unsigned int gen = qatomic_load_acquire(&relay_gen);
    size_t len;

    if (!relay_chr) {
        return;
    }
    if (gen != qatomic_read(&relay_gen_done)) {
        unsigned int mark = qatomic_read(&relay_in_mark);

        if ((int) (mark - qatomic_read(&relay_in.head)) > 0) {
            qatomic_store_release(&relay_in.head, mark);
        }
        if (relay_is_open) {
            relay_is_open = false;
            qemu_chr_be_event(relay_chr, CHR_EVENT_CLOSED);
        }
        qatomic_set(&relay_out_mark, qatomic_read(&relay_out.tail));
        if (qatomic_read(&relay_want_open)) {
            relay_is_open = true;
            qemu_chr_be_event(relay_chr, CHR_EVENT_OPENED);
        }
        qatomic_store_release(&relay_gen_done, gen);
    }
    while (relay_is_open) {
        size_t room = qemu_chr_be_can_write(relay_chr);

        if (!room || !(len = byte_ring_pop(&relay_in, chunk, MIN(room, sizeof(chunk))))) {
            break;
        }
        qemu_chr_be_write(relay_chr, chunk, len);
    }
}

/* not opened here: the cell hears OPENED when the page's link opens */
static bool page_relay_chr_open(Chardev *chr, ChardevBackend *backend,
                                Error **errp)
{
    if (relay_chr) {
        error_setg(errp, "only one %s chardev",
                   object_get_typename(OBJECT(chr)) + strlen("chardev-"));
        return false;
    }
    relay_chr = chr;
    relay_bh = qemu_bh_new(page_relay_bh, NULL);
    return true;
}

static void page_relay_chr_class_init(ObjectClass *oc, const void *data)
{
    ChardevClass *cc = CHARDEV_CLASS(oc);

    cc->chr_open = page_relay_chr_open;
    cc->chr_write = page_relay_chr_write;
}

/* one chardev per transport, named as the page boots it */
static const TypeInfo page_relay_chr_types[] = {
#ifdef CONFIG_WASM_UI
    {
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

/* the machine has the chardev */
bool page_relay_ready(void)
{
    return relay_bh != NULL;
}

/* The page's link to the relay is up or down. */
void page_relay_open(bool open)
{
    if (!relay_bh) {
        return;
    }
    qatomic_set(&relay_in_mark, qatomic_read(&relay_in.tail));
    qatomic_set(&relay_want_open, open);
    qatomic_store_release(&relay_gen, relay_gen + 1);
    qemu_bh_schedule(relay_bh);
}

/* bytes for the relay, at most @max of them copied to @out; 0 if none */
size_t page_relay_take(uint8_t *out, size_t max)
{
    unsigned int mark;

    if (qatomic_load_acquire(&relay_gen_done) != qatomic_read(&relay_gen)) {
        return 0;
    }
    mark = qatomic_read(&relay_out_mark);
    if ((int) (mark - qatomic_read(&relay_out.head)) > 0) {
        qatomic_store_release(&relay_out.head, mark);
    }
    return byte_ring_pop(&relay_out, out, max);
}

/* hand the cell @len bytes; returns how many fit */
size_t page_relay_put(const uint8_t *data, size_t len)
{
    size_t n;

    if (!relay_bh || !len) {
        return 0;
    }
    n = byte_ring_push(&relay_in, data, len);
    qemu_bh_schedule(relay_bh);
    return n;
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
    relay_notify_bh = bh;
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
