/*
 * PMB887X-WEB ANDROID: Android 11 and later put a tag in the top byte of an
 * arm64 process's heap pointers.  Termux's qemu turns that off first thing
 * in qemu_init() (termux-packages, qemu patch 0016, after OpenJDK's), and so
 * does this one, from the same place (system/vl.c).  Not earlier: run as a
 * constructor ahead of qemu's own, it left the phone's firmware stopping
 * with an EXIT in about one boot in three after the app was away and back
 * (android-smoke's pause and capture on the Motorola; none in 24 rounds
 * called from qemu_init()).  mallopt() from Android 12, the private
 * android_mallopt() on 11.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "qemu/osdep.h"

#include <android/api-level.h>
#include <dlfcn.h>
#include <malloc.h>

#include "system/android-heap-tags.h"

void android_heap_tags_off(void)
{
    void *libc;
    bool (*android_mallopt_fn)(int, void *, size_t);
    int level = 0;

    if (android_get_device_api_level() >= 31) {
        mallopt(M_BIONIC_SET_HEAP_TAGGING_LEVEL, M_HEAP_TAGGING_LEVEL_NONE);
        return;
    }
    libc = dlopen("libc.so", RTLD_LAZY);
    if (!libc) {
        return;
    }
    android_mallopt_fn = dlsym(libc, "android_mallopt");
    if (android_mallopt_fn) {
        /* M_SET_HEAP_TAGGING_LEVEL */
        android_mallopt_fn(8, &level, sizeof(level));
    }
    dlclose(libc);
}
