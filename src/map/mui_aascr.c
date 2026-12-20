#include "mui_aascr.h"

static uint32_t g_calls;

long mui_aa_scr_clamp(long off, long content, long view) {
    long max = content - view;
    g_calls++;
    if (max < 0) {
        max = 0;
    }
    return off < 0 ? 0 : off > max ? max : off;
}

int mui_aa_scr_need(long content, long view) {
    g_calls++;
    return content > view;
}

static int aa_scr_fit(int view, int min, int max) {
    int v = view < max ? view : max;
    return v > min ? v : min;
}

void mui_aa_scr_inner(int view_w, int view_h, int min_w, int min_h, int max_w, int max_h, int* w, int* h) {
    g_calls++;
    *w = aa_scr_fit(view_w, min_w, max_w);
    *h = aa_scr_fit(view_h, min_h, max_h);
}

void mui_aa_scr_split(int w, int h, int content_h, int bar_w, int* need_bar, int* view_w) {
    g_calls++;
    *need_bar = content_h > h && bar_w > 0 && w > bar_w;
    *view_w = *need_bar ? w - bar_w : w;
}

int mui_aa_grip_size(int start, int delta, int min, int max, int room) {
    int v = start + delta;
    g_calls++;
    if (room < max) {
        max = room;
    }
    if (v > max) {
        v = max;
    }
    return v < min ? min : v;
}

int mui_aa_scr_pri(int depth) {
    g_calls++;
    return depth < 30 ? depth - 32 : -2; /* shortcut: groups nested 30 deep or more share -2, widen the range if a window ever is */
}

uint32_t mui_aascr_calls(void) {
    return g_calls;
}
