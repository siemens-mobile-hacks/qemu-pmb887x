/*
 * PMB887X-WEB FEATURE (mic): the page's microphone, a file of the fork.
 * Upstream's microphone device needs a capturing audio backend, which the
 * page has not, and most boards declare none. So audio_input_read() adds
 * these samples to whichever input line a converter reads.
 */
#include "qemu/osdep.h"
#include "qemu/atomic.h"

#include "hw/audio/page-mic.h"

/*
 * Test microphone: PMB887X_MIC_FILE = raw signed 16-bit little-endian mono samples at the ADC rate
 * (8 kHz), looped into the mic-ADC ring instead of silence. Unset = silence as before.
 */
static int16_t *page_mic_samples;
static size_t page_mic_count, page_mic_pos;
static bool page_mic_loaded;
static bool page_mic_fed;

/*
 * The page's microphone (ui/page-fork.h page_mic_put: wasm_mic_put on wasm, MIC natively): 8 kHz samples pushed by
 * another thread, one producer and one consumer. Used when there is no PMB887X_MIC_FILE; empty = silence.
 * The page sends at wall-clock pace and the ADC takes them at guest pace: more than PAGE_MIC_LIVE_MAX
 * waiting (a guest slower than real time) and new ones are dropped, so the delay stays under 0.25 s.
 */
#define PAGE_MIC_LIVE_SIZE 4096      /* power of two */
#define PAGE_MIC_LIVE_MAX 2000
static int16_t page_mic_live[PAGE_MIC_LIVE_SIZE];
static unsigned int page_mic_live_head, page_mic_live_tail;
static unsigned int page_mic_live_flush;    /* the producer's ask: drop what waits up to here */

/* the mic stopped: what it said is not for the next call (the ADC may not be reading now) */
void pmb887x_mic_flush(void) {
	qatomic_store_release(&page_mic_live_flush, qatomic_read(&page_mic_live_tail));
}

size_t pmb887x_mic_push(const int16_t *samples, size_t count) {
	unsigned int tail = qatomic_read(&page_mic_live_tail);
	unsigned int head = qatomic_load_acquire(&page_mic_live_head);
	unsigned int flush = qatomic_read(&page_mic_live_flush);
	unsigned int fill = tail - ((int) (flush - head) > 0 ? flush : head);
	size_t n = 0;

	while (n < count && fill + n < PAGE_MIC_LIVE_MAX) {
		page_mic_live[(tail + n) & (PAGE_MIC_LIVE_SIZE - 1)] = samples[n];
		n++;
	}
	qatomic_store_release(&page_mic_live_tail, tail + n);
	qatomic_set(&page_mic_fed, true);
	return n;
}

static bool page_mic_live_pop(int16_t *v) {
	unsigned int head = qatomic_read(&page_mic_live_head);
	unsigned int flush = qatomic_load_acquire(&page_mic_live_flush);

	if ((int) (flush - head) > 0)
		head = flush;
	if (qatomic_load_acquire(&page_mic_live_tail) == head)
		return false;
	*v = page_mic_live[head & (PAGE_MIC_LIVE_SIZE - 1)];
	qatomic_store_release(&page_mic_live_head, head + 1);
	return true;
}

bool pmb887x_mic_active(void) {
	if (!page_mic_loaded) {
		const char *path = getenv("PMB887X_MIC_FILE");
		gchar *data = NULL;
		gsize len = 0;
		page_mic_loaded = true;
		if (path && g_file_get_contents(path, &data, &len, NULL) && len >= 2) {
			page_mic_samples = (int16_t *) data;
			page_mic_count = len / 2;
		}
	}
	return page_mic_count || qatomic_read(&page_mic_fed);
}

static int16_t page_mic_source_next(void) {
	int16_t live;

	if (!page_mic_count)
		return page_mic_live_pop(&live) ? live : 0;
	const uint8_t *b = (const uint8_t *) &page_mic_samples[page_mic_pos];
	int16_t v = (int16_t) (b[0] | (b[1] << 8));
	page_mic_pos = (page_mic_pos + 1) % page_mic_count;
	return v;
}

/*
 * The AFE's ADC and the PMIC's hear one microphone. Each keeps its own position in the samples taken
 * from it, so two ADCs on at once both hear every sample instead of taking turns. Both run on the DSP's thread.
 * An ADC further behind than the history (it was off) starts again at the newest sample.
 */
#define PAGE_MIC_HISTORY 256     /* power of two */
static int16_t page_mic_history[PAGE_MIC_HISTORY];
static uint64_t page_mic_taken;

int16_t pmb887x_mic_read(uint64_t *position) {
	if (page_mic_taken - *position >= PAGE_MIC_HISTORY)
		*position = page_mic_taken;
	if (*position == page_mic_taken)
		page_mic_history[page_mic_taken++ & (PAGE_MIC_HISTORY - 1)] = page_mic_source_next();
	return page_mic_history[(*position)++ & (PAGE_MIC_HISTORY - 1)];
}
