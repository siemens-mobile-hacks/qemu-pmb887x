/*
 * The page's display core: what every transport of the page shares.
 *  - the guest framebuffer, converted into a private XRGB8888 staging
 *    buffer, with adaptive refresh polling,
 *  - linux-keycode input, pushed into a single-producer/single-consumer
 *    ring and drained on the QEMU main loop via a bottom half, with a
 *    virtual-clock timer that spaces edges in guest time,
 *  - a quit request, through the thread-safe qemu_system_shutdown_request(),
 *  - the accessory plugged into the phone, swapped by a bottom half.
 *
 * The transports: ui/page-wasm.c (-display wasm, exports the page calls in
 * shared memory) and ui/page-ipc.c (-display page, a byte stream).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include <pixman.h>

#include "qemu/atomic.h"
#include "qemu/error-report.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "hw/misc/phone/accessory-connector.h"
#include "qapi/error.h"
#include "qom/object.h"
#include "system/runstate.h"
#include "ui/console.h"
#include "ui/input.h"
#include "ui/surface.h"
#include "page.h"

/* ------------------------------------------------------------------ */
/* Framebuffer                                                         */
/* ------------------------------------------------------------------ */

PageFb page_fb;

static void page_fb_resize(int width, int height)
{
    g_free(page_fb.data);
    page_fb.data = NULL;
    page_fb.width = width;
    page_fb.height = height;
    page_fb.stride = width * 4;
    page_fb.data = g_malloc0_n(width, height * 4);
    qatomic_set(&page_fb.dirty, 1);
}

/* Copy the given region of the console surface into the staging buffer. */
static void page_fb_blit(DisplaySurface *surface, int x, int y, int w, int h)
{
    pixman_image_t *dst;

    if (!page_fb.data || !surface || !surface->image) {
        return;
    }
    if (x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > surface_width(surface) || y + h > surface_height(surface) ||
        surface_width(surface) != page_fb.width ||
        surface_height(surface) != page_fb.height) {
        return;
    }

    dst = pixman_image_create_bits(PIXMAN_x8r8g8b8, page_fb.width,
                                   page_fb.height,
                                   (uint32_t *)page_fb.data,
                                   page_fb.stride);
    if (!dst) {
        return;
    }

    pixman_image_composite(PIXMAN_OP_SRC, surface->image, NULL, dst,
                           x, y, 0, 0, x, y, w, h);
    pixman_image_unref(dst);

    page_fb.updates++;
    qatomic_set(&page_fb.dirty, 1);
}

void page_gfx_update(DisplayChangeListener *dcl, int x, int y, int w, int h)
{
    DisplaySurface *surface = qemu_console_surface(dcl->con);

    page_fb_blit(surface, x, y, w, h);
}

void page_gfx_switch(DisplayChangeListener *dcl,
                     struct DisplaySurface *new_surface)
{
    if (!new_surface) {
        return;
    }
    if (page_fb.width != surface_width(new_surface) ||
        page_fb.height != surface_height(new_surface)) {
        page_fb_resize(surface_width(new_surface), surface_height(new_surface));
    }
    page_fb_blit(new_surface, 0, 0, surface_width(new_surface),
                 surface_height(new_surface));
}

void page_refresh(DisplayChangeListener *dcl)
{
    int interval = page_refresh_poll(dcl, dcl->update_interval);

    if (interval != dcl->update_interval) {
        qemu_console_listener_set_refresh(dcl, interval);
    }
}

/* ------------------------------------------------------------------ */
/* Key input: SPSC ring filled by the transport, drained by BH         */
/* ------------------------------------------------------------------ */

PageKeys page_keys;

static QEMUBH *key_bh;
static QEMUTimer *key_timer;

/*
 * Why the ring + bottom half: the wasm transport pushes keys from the
 * browser main thread, but qemu_input_event_send_* must run on the QEMU
 * main loop under the BQL. The lock-free SPSC ring hands the events over;
 * the BH drains them in QEMU's context. (A mutex would need cross-thread
 * blocking, which Asyncify cannot do on the JS main thread.)
 */

/*
 * An edge with a spacing waits on a QEMU_CLOCK_VIRTUAL timer until that
 * much guest time has passed since the edge before it.  The page types a
 * letter as taps a few tens of ms apart, and how fast the phone runs
 * against the page's clock varies with the host: timing them on the page
 * and handing them over as they come would let a late hand-over shorten a
 * hold or a gap the firmware then misses.  An edge that arrives late still
 * goes out at once; the ones after it keep their spacing from it.
 */
static void page_key_pump(void *opaque)
{
    bool handed = false;

    while (qatomic_load_acquire(&page_keys.tail) != page_keys.head) {
        unsigned int i = page_keys.head & (PAGE_KEY_RING_SIZE - 1);
        int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

        if (page_keys.ring[i].after >= 0 &&
            page_keys.last_at + page_keys.ring[i].after > now) {
            timer_mod(key_timer, page_keys.last_at + page_keys.ring[i].after);
            return;
        }
        qemu_input_event_send_key_linux(NULL, page_keys.ring[i].lnx,
                                        page_keys.ring[i].down);
        qatomic_set(&page_keys.last_at, now);
        qatomic_set(&page_keys.seq_handed, page_keys.ring[i].seq);
        qatomic_store_release(&page_keys.head, page_keys.head + 1);
        handed = true;
    }
    if (handed && page_keys.drained_bh) {
        qemu_bh_schedule(page_keys.drained_bh);
    }
}

static void page_key_bh(void *opaque)
{
    /* an edge waiting on the timer keeps the ones behind it */
    if (!timer_pending(key_timer)) {
        page_key_pump(NULL);
    }
}

void page_key_push(uint32_t lnx, bool down, int64_t after, uint32_t seq)
{
    unsigned int tail, head;
    /*
     * A transport can deliver a key long before page_core_init() creates the
     * bottom half: the wasm exports are callable from JS the moment the
     * module instantiates, and the page's keypad is live from its first
     * render, so a pointer resting where a key lands (or a touch during
     * the boot) delivers a key event to a machine that does not exist yet.
     *
     * That used to take the whole module down.  With a NULL @bh,
     * qemu_bh_schedule()'s atomic on bh->flags succeeds -- offset 40 is a
     * perfectly valid wasm address -- so nothing catches it there; bh->ctx
     * then reads address 0 and the list insert at ctx+184 traps with
     * "memory access out of bounds".  A guest key press cannot be
     * delivered before there is a guest, so drop it.
     */
    if (!page_machine_ready()) {
        return;
    }

    tail = qatomic_read(&page_keys.tail);
    head = qatomic_read(&page_keys.head);

    if (tail - head >= PAGE_KEY_RING_SIZE) {
        return; /* full: drop */
    }
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].lnx = lnx;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].down = down;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].seq = seq;
    page_keys.ring[tail & (PAGE_KEY_RING_SIZE - 1)].after = after;
    /* release: publish the slot stores before the tail, so the consumer
     * can never observe the new tail with stale slot contents */
    qatomic_store_release(&page_keys.tail, tail + 1);

    qemu_bh_schedule(key_bh);
}

/* ------------------------------------------------------------------ */
/* Quit: thread-safe shutdown request                                  */
/* ------------------------------------------------------------------ */

void page_quit(void)
{
    qemu_system_shutdown_request(SHUTDOWN_CAUSE_HOST_QMP_QUIT);
}

/* ------------------------------------------------------------------ */
/* Accessory: what is plugged into the phone's system connector        */
/* ------------------------------------------------------------------ */

/*
 * A profile name of the board's accessory-connector ("headset-stereo", or
 * the unplugged one, "none"). The name is copied on the caller's thread, so
 * the caller may reuse its buffer at once; the QOM property is set by a
 * bottom half on the main loop, under the BQL. Replacing one accessory
 * with another goes through the connector's own unplugged gap.
 */
static void page_accessory_bh(void *opaque)
{
    g_autofree char *name = opaque;
    Object *connector = object_resolve_path_type("", TYPE_ACCESSORY_CONNECTOR,
                                                 NULL);
    Error *err = NULL;

    if (!connector) {
        error_report("page: the board has no accessory connector");
        return;
    }
    if (!object_property_set_str(connector, "accessory", name, &err)) {
        error_report_err(err);
    }
}

void page_accessory_plug(const char *name)
{
    /* the machine exists once the display does (see page_key_push) */
    if (!page_machine_ready()) {
        return;
    }
    aio_bh_schedule_oneshot(qemu_get_aio_context(), page_accessory_bh,
                            g_strndup(name, PAGE_ACCESSORY_NAME_MAX - 1));
}

const PageFeatures *page_features;

void page_core_init(void)
{
    key_bh = qemu_bh_new(page_key_bh, NULL);
    key_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, page_key_pump, NULL);
    /* release: pairs with the acquire in page_machine_ready() */
    qatomic_store_release(&page_keys.ready, 1);
}
