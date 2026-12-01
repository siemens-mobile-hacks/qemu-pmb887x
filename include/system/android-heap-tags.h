/*
 * Android: heap pointer tags off (system/android-heap-tags.c)
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef SYSTEM_ANDROID_HEAP_TAGS_H
#define SYSTEM_ANDROID_HEAP_TAGS_H

#ifdef __ANDROID__
void android_heap_tags_off(void);
#else
static inline void android_heap_tags_off(void) {}
#endif

#endif
