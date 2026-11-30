/* UPDEMO-DIALOGS: Intuition's EasyRequest never wraps text; a line wider than the screen makes the requester screen-wide and
 * lays its button out for the unclipped width, so the button sits off centre or off screen. demo_wrap breaks the text at
 * spaces so no line passes cols characters (a word longer than cols is cut). Existing newlines stay. Pure, host-tested. */
#ifndef DEMO_WRAP_H
#define DEMO_WRAP_H

#include <stddef.h>

static void demo_wrap(const char* in, char* out, size_t size, int cols) {
    size_t o = 0;
    int col = 0;
    if (size == 0) {
        return;
    }
    if (cols < 8) {
        cols = 8;
    }
    while (*in != '\0' && o + 1 < size) {
        if (*in == '\n') {
            out[o++] = *in++;
            col = 0;
        } else if (*in == ' ') {
            const char* w = in + 1;
            int len = 0;
            while (w[len] != '\0' && w[len] != ' ' && w[len] != '\n') {
                len++;
            }
            in++;
            if (col == 0) {
                continue; /* no space at the start of a line */
            }
            if (col + 1 + len > cols) {
                out[o++] = '\n';
                col = 0;
            } else {
                out[o++] = ' ';
                col++;
            }
        } else {
            if (col >= cols) {
                out[o++] = '\n';
                col = 0;
                continue;
            }
            out[o++] = *in++;
            col++;
        }
    }
    out[o] = '\0';
}

#endif
