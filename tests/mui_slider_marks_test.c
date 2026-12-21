/* Host test of the UP-Slider tick marks (map/mui_aa.c): the copy of UPA_Slider_Marks, where a tick stands, its colour, and that the
 * pills of a value change never reach the part of a tick outside the track. */
#include <stdio.h>
#include "map/mui_aa.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    static const int permille[] = {0, 1, 250, 500, 999, 1000};
    static const int aspect[] = {256, 512};
    static const int font[] = {0, 13, 16, 20};
    uint32_t tok[SEL_GUI_TOKEN_COUNT];
    uint16_t src[UP_SLIDER_MARKS_MAX + 8], dst[UP_SLIDER_MARKS_MAX + 1];
    mui_aa_slider_op_t op, ops[MUI_AA_SLIDER_OPS];
    up_slider_t m;
    int i, a, f, k, n, w = 200;

    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        tok[i] = 0x1000u + (uint32_t)i;
    }
    for (i = 0; i < UP_SLIDER_MARKS_MAX + 8; i++) {
        src[i] = (uint16_t)(i * 10);
    }
    src[1] = 65535;

    /* copy: nothing for NULL, zero or negative; clamped count and values; no write past the array */
    dst[0] = 7;
    CHECK(mui_aa_slider_marks_copy(dst, NULL, 3) == 0 && mui_aa_slider_marks_copy(dst, src, 0) == 0 && mui_aa_slider_marks_copy(dst, src, -1) == 0);
    CHECK(dst[0] == 7);
    dst[UP_SLIDER_MARKS_MAX] = 7;
    CHECK(mui_aa_slider_marks_copy(dst, src, UP_SLIDER_MARKS_MAX + 8) == UP_SLIDER_MARKS_MAX);
    CHECK(dst[0] == 0 && dst[1] == 1000 && dst[2] == 20 && dst[UP_SLIDER_MARKS_MAX - 1] == 630 && dst[UP_SLIDER_MARKS_MAX] == 7);
    CHECK(mui_aa_slider_marks_copy(dst, src, 1) == 1);

    /* every tier and pixel shape: a tick stays in the box and stands out of the track by the same amount above and below */
    for (f = 0; f < 4; f++) {
        for (a = 0; a < 2; a++) {
            up_slider_metrics(font[f], aspect[a], &m);
            for (i = 0; i < 6; i++) {
                int ty = (m.height - m.track_h) / 2;
                CHECK(mui_aa_slider_mark(tok, &m, aspect[a], MUI_AA_NORMAL, w, m.height, permille[i], &op) == 1);
                CHECK(op.kind == MUI_AA_SLIDER_MARK && op.w == 2 && op.radius == 0);
                CHECK(op.x >= 0 && op.x + op.w <= w && op.y >= 0 && op.y + op.h <= m.height);
                CHECK(op.y < ty && ty - op.y == op.y + op.h - (ty + m.track_h));
            }
        }
    }

    up_slider_metrics(13, 256, &m); /* track 6 px in a 16 px box */
    CHECK(mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, w, 16, 0, &op) && op.x == 0 && op.y == 3 && op.h == 10);
    CHECK(mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, w, 16, 500, &op) && op.x == mui_aa_slider_fill_w(w, 50, 0, 100));
    CHECK(mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, w, 16, 1000, &op) && op.x == w - 2);
    CHECK(mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, w, m.track_h, 500, &op) && op.y == 0 && op.h == m.track_h); /* no room: track height */
    CHECK(mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, 2, 16, 500, &op) == 0 && mui_aa_slider_mark(tok, &m, 256, MUI_AA_NORMAL, 0, 16, 500, &op) == 0);

    /* colour: a theme token that differs from the track and the fill in each state */
    for (k = MUI_AA_NORMAL; k <= MUI_AA_DISABLED; k++) {
        uint32_t track, fill;
        mui_aa_slider_rgb(tok, k, &track, &fill);
        CHECK(mui_aa_slider_mark(tok, &m, 256, k, w, 16, 500, &op));
        CHECK(op.rgb == tok[k == MUI_AA_DISABLED ? SEL_GUI_TOKEN_TEXT_MUTED : SEL_GUI_TOKEN_TEXT] && op.rgb != track && op.rgb != fill);
    }

    /* a value change repaints inside the track only, so the ends of a tick stay; the full plan erases the whole box, so old ticks go */
    n = mui_aa_slider_update_plan(tok, &m, MUI_AA_NORMAL, w, 16, 150, 25, 0, 100, ops);
    CHECK(n == 2);
    for (i = 0; i < n; i++) {
        CHECK(ops[i].kind != MUI_AA_SLIDER_ERASE && ops[i].y == 5 && ops[i].h == 6);
    }
    CHECK(mui_aa_slider_update_plan(tok, &m, MUI_AA_NORMAL, w, 16, 50, 25, 0, 100, ops) == 0);
    n = mui_aa_slider_plan(tok, &m, MUI_AA_NORMAL, w, 16, 25, 0, 100, ops);
    CHECK(n == 3 && ops[0].kind == MUI_AA_SLIDER_ERASE && ops[0].x == 0 && ops[0].y == 0 && ops[0].w == w && ops[0].h == 16);

    printf(fails ? "mui_slider_marks_test: %d FAILED\n" : "mui_slider_marks_test: OK\n", fails);
    return fails != 0;
}
