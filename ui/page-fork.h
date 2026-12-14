/*
 * PMB887X-WEB FEATURE (card assist, mic, relay, page display): what the
 * page's transports reach of this fork's features
 * (ui/page-fork.c).  Upstream's qemu has none of them; ui/page.c and
 * ui/page-ipc.c never include this.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef UI_PAGE_FORK_H
#define UI_PAGE_FORK_H

#include "hw/arm/pmb887x/card-assist.h"
#include "hw/arm/pmb887x/dsp/afe-mic.h"

/*
 * The memory card: eject, insert (an image path, at most
 * PAGE_CARD_PATH_MAX - 1 bytes), and the clean unmount before a change.
 * Each runs as a bottom half under the BQL; page_card_done counts the
 * ejects and inserts finished.
 */
#define PAGE_CARD_PATH_MAX 512

extern int32_t page_card_done;

void page_card_eject(void);
void page_card_insert(const char *path);
void page_card_unmount(void);

/*
 * The microphone: hand the AFE's mic ADC @count signed 16-bit samples at
 * 8 kHz; returns how many it kept. 0 = the mic stopped: what it queued is
 * dropped.
 */
static inline size_t page_mic_put(const int16_t *samples, size_t count)
{
    if (count == 0) {
        pmb887x_afe_mic_flush();
        return 0;
    }
    return pmb887x_afe_mic_push(samples, count);
}

/* the cell's GSM_BTS_MS_* bits, as the last bottom half read them */
int32_t page_gsm_state(void);

/* The GSM relay link (see ui/page-fork.c) */
bool page_relay_ready(void);
void page_relay_open(bool open);
size_t page_relay_take(uint8_t *out, size_t max);
size_t page_relay_put(const uint8_t *data, size_t len);

/* BRF6150 HCI stream */
bool page_bt_ready(void);
void page_bt_open(bool open);
size_t page_bt_take(uint8_t *out, size_t max);
size_t page_bt_put(const uint8_t *data, size_t len);

#endif /* UI_PAGE_FORK_H */
