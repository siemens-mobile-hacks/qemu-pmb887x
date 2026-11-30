/*
 * The page's display core (ui/page.c), shared by its transports: a byte
 * stream (ui/page-ipc.c, -display page) and, in the browser build of
 * qemu-pmb887x (pmb887x-emu-web), the wasm exports.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef UI_PAGE_H
#define UI_PAGE_H

#include "qemu/atomic.h"
#include "ui/console.h"

/*
 * The console, converted into a private XRGB8888 staging buffer.  Why a
 * copy instead of the console surface: a transport reads a fixed linear
 * layout at a stable address, while the pixman surface's format, layout and
 * stride are an implementation detail and can change per guest mode switch.
 */
typedef struct PageFb {
    int32_t width;
    int32_t height;
    int32_t stride;         /* bytes per row of the staging buffer */
    int32_t dirty;          /* 1 => staging buffer changed since last take */
    uint64_t updates;       /* total blits (refresh-rate control) */
    uint8_t *data;          /* XRGB8888, width*height*4 */
} PageFb;

extern PageFb page_fb;

void page_gfx_update(DisplayChangeListener *dcl, int x, int y, int w, int h);
void page_gfx_switch(DisplayChangeListener *dcl,
                     struct DisplaySurface *new_surface);

#define PAGE_REFRESH_INTERVAL_MIN  16    /* ~60 fps when busy   */
#define PAGE_REFRESH_INTERVAL_MAX  500   /* idle polling        */

/*
 * Why polling (and why adaptive): the pmb887x LCD model has no dirty
 * interrupt — it only repaints while GraphicHwOps.gfx_update is called,
 * so the display goes stale unless we poll. Polling at max rate would
 * burn the main loop; the adaptive interval
 * backs off to 500 ms when nothing changed and spins up to ~60 fps as
 * soon as the guest animates (boot splash, menus).
 *
 * Returns the interval to poll at next, after one at @interval.
 */
static inline int page_refresh_poll(DisplayChangeListener *dcl, int interval)
{
    uint64_t before = page_fb.updates;

    qemu_console_hw_update(dcl->con);

    if (page_fb.updates != before) {
        return MAX(interval / 2, PAGE_REFRESH_INTERVAL_MIN);
    }
    return MIN(interval * 2, PAGE_REFRESH_INTERVAL_MAX);
}

/* dpy_refresh: the console's own timer, on the main loop */
void page_refresh(DisplayChangeListener *dcl);

/* Key input: an SPSC ring filled by the transport, drained under the BQL */
#define PAGE_KEY_RING_SIZE 256       /* power of two */

typedef struct PageKeys {
    struct {
        uint32_t lnx;
        uint8_t down;
        uint32_t seq;       /* the transport's number for the edge */
        int64_t after;      /* ns of guest time after the edge before, or -1 */
    } ring[PAGE_KEY_RING_SIZE];
    unsigned int head;      /* consumer (under the BQL) */
    unsigned int tail;      /* producer (the transport's thread) */
    /* guest time the last edge was handed to the guest, and its seq */
    int64_t last_at;
    uint32_t seq_handed;
    /*
     * Release-published once the machine exists (page_core_init).  A flag of
     * its own rather than an atomic read of a QEMUBH pointer: QEMUBH is
     * opaque, and qatomic's typeof_strip_qual() needs a complete type to
     * form (expr)+0.
     */
    int ready;
    /* scheduled when the pump has emptied the queue, if a transport set it */
    QEMUBH *drained_bh;
} PageKeys;

extern PageKeys page_keys;

/* The machine exists: what a transport hands over now has somewhere to go. */
static inline bool page_machine_ready(void)
{
    return qatomic_load_acquire(&page_keys.ready);
}

/* edges queued and not yet handed to the guest */
static inline uint32_t page_keys_queued(void)
{
    return qatomic_load_acquire(&page_keys.tail) -
           qatomic_load_acquire(&page_keys.head);
}

/*
 * Queue a key edge (linux keycode) for when @after ns of guest time have
 * passed since the edge queued before it went to the guest, or at once for
 * @after < 0.  Dropped while the machine does not exist or the ring is full.
 */
void page_key_push(uint32_t lnx, bool down, int64_t after, uint32_t seq);

/* thread-safe shutdown request */
void page_quit(void);

#define PAGE_ACCESSORY_NAME_MAX 64

/*
 * Plug the accessory-connector profile @name (at most
 * PAGE_ACCESSORY_NAME_MAX - 1 bytes are used); copied at once, set from a
 * bottom half under the BQL.
 */
void page_accessory_plug(const char *name);

/* Once at display init, before the console is looked up. */
void page_core_init(void);

/* What a qemu can do for the page (the protocol's HELLO caps) */
#define PAGE_CAP_KEYS_TIMED     0x0001
#define PAGE_CAP_ACCESSORY      0x0002
#define PAGE_CAP_CARD           0x0004
#define PAGE_CAP_MIC            0x0008
#define PAGE_CAP_RELAY          0x0010
#define PAGE_CAP_GSM_STATE      0x0020
#define PAGE_CAP_BANKED         0x0040
#define PAGE_CAP_HALTS          0x0080
#define PAGE_CAP_MUTE           0x0100
#define PAGE_CAP_REC_AUDIO      0x0200
#define PAGE_CAP_PAUSE          0x0400

/* PageFeatures.card ops */
#define PAGE_CARD_EJECT     1
#define PAGE_CARD_INSERT    2
#define PAGE_CARD_UNMOUNT   3

/*
 * Features a tree has beyond the core, for a transport that cannot link
 * against them: a tree that has them registers this table at startup (the
 * browser build's fork does, for its card assist, mic, GSM relay and cell
 * state).  Without one, page_features stays NULL and the caps say so.  Each
 * hook is called on the main loop under the BQL; a NULL hook is a feature
 * the tree lacks.
 */
typedef struct PageFeatures {
    /* the PAGE_CAP_* bits this table serves */
    uint32_t (*caps)(void);
    /* PAGE_CARD_*; @path for an insert */
    void (*card)(unsigned int op, const char *path);
    /* state, writes, done, unmount state (the card assist's) */
    void (*card_status)(int32_t out[4]);
    /* 8 kHz samples for the mic ADC; 0 samples flush */
    size_t (*mic_put)(const int16_t *samples, size_t count);
    /* gsm-bts ms-state, -1 without a cell */
    int32_t (*gsm_state)(void);
    bool (*clock_banked)(void);
    uint64_t (*halts)(void);
    /* the GSM relay link: open, bytes in, bytes the cell wrote */
    void (*relay_open)(bool open);
    size_t (*relay_put)(const uint8_t *data, size_t len);
    size_t (*relay_take)(uint8_t *out, size_t max);
    /* @bh is scheduled when the cell wrote bytes relay_take can return */
    void (*relay_notify)(QEMUBH *bh);
} PageFeatures;

extern const PageFeatures *page_features;

#endif /* UI_PAGE_H */
