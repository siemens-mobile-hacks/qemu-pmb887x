/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#define AT_LINE_MAX 512

typedef struct AtServer AtServer;
typedef struct AtServerOps AtServerOps;

/*
 * execute gets the command line after the "AT" prefix and appends its information text to response; it returns
 * whether the command succeeded.
 */
struct AtServerOps {
    void (*transmit)(void *opaque, const uint8_t *data, size_t size);
    bool (*execute)(void *opaque, AtServer *at, const char *command, GString *response);
};

/* The DCE side of an ITU-T V.250 command line interface. */
struct AtServer {
    const AtServerOps *ops;
    void *opaque;
    char line[AT_LINE_MAX];
    size_t line_size;
    bool is_echo;
};

void at_server_init(AtServer *at, const AtServerOps *ops, void *opaque);
void at_server_reset(AtServer *at);
void at_server_receive(AtServer *at, const uint8_t *data, size_t size);
