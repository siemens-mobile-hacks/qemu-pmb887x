/*
 * The page's display core (ui/page.c), shared by its transports: the wasm
 * exports (ui/page-wasm.c) and, natively, a byte stream (ui/page-ipc.c).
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
 * burn the single-threaded-ish browser main loop; the adaptive interval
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

/* Key input: an SPSC ring filled by the transport, drained on the main loop */
#define PAGE_KEY_RING_SIZE 256       /* power of two */

typedef struct PageKeys {
    struct {
        uint32_t lnx;
        uint8_t down;
        int64_t after;      /* ns of guest time after the edge before, or -1 */
    } ring[PAGE_KEY_RING_SIZE];
    unsigned int head;      /* consumer (main loop) */
    unsigned int tail;      /* producer (the transport's thread) */
    /* guest time the last edge was handed to the guest */
    int64_t last_at;
    /*
     * Release-published once the machine exists (page_core_init).  A flag of
     * its own rather than an atomic read of a QEMUBH pointer: QEMUBH is
     * opaque, and qatomic's typeof_strip_qual() needs a complete type to
     * form (expr)+0.
     */
    int ready;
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
void page_key_push(uint32_t lnx, bool down, int64_t after);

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

#endif /* UI_PAGE_H */
