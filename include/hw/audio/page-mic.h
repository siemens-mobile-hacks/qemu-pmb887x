/* PMB887X-WEB FEATURE (mic): the page's microphone (hw/audio/page-mic.c) */
#ifndef HW_AUDIO_PAGE_MIC_H
#define HW_AUDIO_PAGE_MIC_H

/* there is a PMB887X_MIC_FILE, or the page has sent samples */
bool pmb887x_mic_active(void);

/*
 * the next 8 kHz sample for an ADC that is at @position (its own counter, 0 when it starts):
 * PMB887X_MIC_FILE, else the live samples, else silence
 */
int16_t pmb887x_mic_read(uint64_t *position);

/* the page's microphone (ui/page-fork.h page_mic_put): queue @count samples, returns how many were kept */
size_t pmb887x_mic_push(const int16_t *samples, size_t count);

/* the live microphone stopped: drop what it queued */
void pmb887x_mic_flush(void);

#endif
