/* Host test: with no Up Rough theme (MUI 3.8, another OpenMUI theme) the UP classes take MUI pens (src/map/mui_aa.c mui_aa_follow_pen,
 * mui_aa_follow_faces). Owner, rig 13: every field, list and button drew in the window background pen, so no input was visible. */
#include "map/mui_aa.h"

#include <stdio.h>

#define CHECK(c)                                                 \
    do {                                                         \
        if (!(c)) {                                              \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                            \
        }                                                        \
    } while (0)

static int lum(uint32_t c) {
    return (int)(((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF));
}

/* every input face differs from the window, and sits between window and text (so the caption stays readable) */
static int faces_ok(uint32_t bg, uint32_t text) {
    static const int face[4] = {SEL_GUI_TOKEN_SURFACE, SEL_GUI_TOKEN_SURFACE_RAISED, SEL_GUI_TOKEN_SURFACE_HOVER, SEL_GUI_TOKEN_TRACK};
    uint32_t tok[SEL_GUI_TOKEN_COUNT] = {0};
    int i, d, prev = 0;
    tok[SEL_GUI_TOKEN_BACKGROUND] = bg;
    tok[SEL_GUI_TOKEN_TEXT] = text;
    mui_aa_follow_faces(tok);
    for (i = 0; i < 4; i++) {
        d = lum(tok[face[i]]) - lum(bg);
        d = d < 0 ? -d : d;
        if (d < 3 * 12 || d <= prev) { /* at least 12 per channel off the window, each step further than the one before */
            return 0;
        }
        prev = d;
        d = lum(text) - lum(tok[face[i]]);
        if ((d < 0 ? -d : d) < 3 * 100) {
            return 0;
        }
    }
    return 1;
}

int main(void) {
    int i;
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_BACKGROUND) == 2); /* MPEN_BACKGROUND: the window stays the MUI window colour */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_PANEL) == 2);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TEXT) == 5);
    /* no input face takes a fixed pen */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE_RAISED) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE_HOVER) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TRACK) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_RADIUS) == -1); /* metrics stay theme values */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_COUNT) == -1);
    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        CHECK(mui_aa_follow_pen(i) >= -1 && mui_aa_follow_pen(i) <= 7);
    }
    CHECK(faces_ok(0x202024, 0xE0E0E0)); /* dark Workbench palette (rig 13) */
    CHECK(faces_ok(0xAAAAAA, 0x000000)); /* MUI 3.8 default grey, black text */
    CHECK(faces_ok(0xF0F0F0, 0x101010)); /* light palette */
    puts("mui-follow-pens ok");
    return 0;
}
