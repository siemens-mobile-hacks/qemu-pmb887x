/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "at.h"

/* ITU-T V.250 sections 5.2.1 and 5.2.2: S3 and S5 default to carriage return and backspace. */
#define AT_CR '\r'
#define AT_BS '\b'

static void at_server_transmit_text(AtServer *at, const char *text) {
    at->ops->transmit(at->opaque, (const uint8_t *) text, strlen(text));
}

/* ITU-T V.250 sections 5.7.1 and 6.2.6: with V1 information text and result codes are framed by CR LF. */
static void at_server_execute_line(AtServer *at) {
    g_autoptr(GString) response = g_string_new(NULL);

    at->line[at->line_size] = '\0';
    bool is_command = at->line_size >= 2 && g_ascii_strncasecmp(at->line, "AT", 2) == 0;
    at->line_size = 0;
    if (!is_command)
        return;

    bool is_ok = at->ops->execute(at->opaque, at, at->line + 2, response);
    if (response->len) {
        at_server_transmit_text(at, "\r\n");
        at_server_transmit_text(at, response->str);
        at_server_transmit_text(at, "\r\n");
    }
    at_server_transmit_text(at, is_ok ? "\r\nOK\r\n" : "\r\nERROR\r\n");
}

/*
 * ITU-T V.250 sections 5.2.2 and 5.2.3: the DCE echoes characters while E1 is set, executes a line on S3, deletes a
 * character on S5 and ignores the other control characters.
 */
void at_server_receive(AtServer *at, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        char c = data[i];

        if (at->is_echo)
            at->ops->transmit(at->opaque, (const uint8_t *) &c, 1);
        if (c == AT_CR) {
            at_server_execute_line(at);
        } else if (c == AT_BS) {
            if (at->line_size)
                at->line_size--;
        } else if (!g_ascii_iscntrl(c) && at->line_size < AT_LINE_MAX - 1) {
            at->line[at->line_size++] = c;
        }
    }
}

/* ITU-T V.250 section 6.2.4: E1 is the default. */
void at_server_reset(AtServer *at) {
    at->line_size = 0;
    at->is_echo = true;
}

void at_server_init(AtServer *at, const AtServerOps *ops, void *opaque) {
    at->ops = ops;
    at->opaque = opaque;
    at_server_reset(at);
}
