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

static int dist(uint32_t a, uint32_t b) {
    int d = lum(a) - lum(b);
    return d < 0 ? -d : d;
}

/* Owner, rig 13 after 8687403: placeholders, input text and the Cycle chevrons drew dark on the dark faces. Every text and glyph
 * token stays off every face it is drawn on: TEXT and TEXT_MUTED by at least 40 per channel, TEXT_DISABLED 20; DIVIDER
 * (a line on the window) 20 off the window. */
static int ink_ok(uint32_t bg, uint32_t text) {
    static const int face[4] = {SEL_GUI_TOKEN_SURFACE, SEL_GUI_TOKEN_SURFACE_RAISED, SEL_GUI_TOKEN_SURFACE_HOVER, SEL_GUI_TOKEN_BACKGROUND};
    static const int ink[3][2] = {{SEL_GUI_TOKEN_TEXT, 40}, {SEL_GUI_TOKEN_TEXT_MUTED, 40}, {SEL_GUI_TOKEN_TEXT_DISABLED, 20}};
    uint32_t tok[SEL_GUI_TOKEN_COUNT] = {0};
    int i, j;
    tok[SEL_GUI_TOKEN_BACKGROUND] = bg;
    tok[SEL_GUI_TOKEN_TEXT] = text;
    mui_aa_follow_faces(tok);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            if (dist(tok[ink[i][0]], tok[face[j]]) < 3 * ink[i][1]) {
                fprintf(stderr, "ink %d on face %d: %06X on %06X\n", ink[i][0], face[j], (unsigned)tok[ink[i][0]], (unsigned)tok[face[j]]);
                return 0;
            }
        }
    }
    if (dist(tok[SEL_GUI_TOKEN_DIVIDER], bg) < 3 * 20) {
        return 0;
    }
    /* muted text and glyphs sit on the text side of every face, never past the window */
    return dist(tok[SEL_GUI_TOKEN_TEXT_MUTED], text) < dist(tok[SEL_GUI_TOKEN_TEXT_MUTED], bg);
}

/* Clean-install rig 14 (no theme, OpenMUI dark): a selected list row drew FILL (7AA2F7) under TEXT (A9B1D6), 1.2:1. Text on the
 * pressed/selected face and ACCENT_TEXT on ACCENT stay 40 per channel apart; the pressed face stays off the plain faces. ctx_tokens
 * reads SURFACE_PRESSED, ACCENT and ACCENT_TEXT from the FILL and TEXT pens before mui_aa_follow_faces runs. */
static int fill_ok(uint32_t bg, uint32_t text, uint32_t fill) {
    uint32_t tok[SEL_GUI_TOKEN_COUNT] = {0};
    tok[SEL_GUI_TOKEN_BACKGROUND] = bg;
    tok[SEL_GUI_TOKEN_TEXT] = tok[SEL_GUI_TOKEN_ACCENT_TEXT] = text;
    tok[SEL_GUI_TOKEN_SURFACE_PRESSED] = tok[SEL_GUI_TOKEN_ACCENT] = fill;
    mui_aa_follow_faces(tok);
    if (dist(text, tok[SEL_GUI_TOKEN_SURFACE_PRESSED]) < 3 * 40 || dist(tok[SEL_GUI_TOKEN_ACCENT_TEXT], fill) < 3 * 40) {
        fprintf(stderr, "fill %06X: pressed %06X accent text %06X\n", (unsigned)fill, (unsigned)tok[SEL_GUI_TOKEN_SURFACE_PRESSED],
                (unsigned)tok[SEL_GUI_TOKEN_ACCENT_TEXT]);
        return 0;
    }
    return tok[SEL_GUI_TOKEN_SURFACE_PRESSED] != tok[SEL_GUI_TOKEN_SURFACE] && tok[SEL_GUI_TOKEN_SURFACE_PRESSED] != tok[SEL_GUI_TOKEN_SURFACE_RAISED];
}

/* Owner 2026-12-14: input fields (string, cycle, list) have their own face, at least 12 per channel off the SURFACE and SURFACE_RAISED
 * cards they sit on; TEXT and TEXT_MUTED stay 40 per channel off it. */
static int field_ok(uint32_t bg, uint32_t text) {
    static const int other[4][2] = {{SEL_GUI_TOKEN_SURFACE, 12}, {SEL_GUI_TOKEN_SURFACE_RAISED, 12}, {SEL_GUI_TOKEN_TEXT, 40}, {SEL_GUI_TOKEN_TEXT_MUTED, 40}};
    uint32_t tok[SEL_GUI_TOKEN_COUNT] = {0};
    int i, sh, d;
    tok[SEL_GUI_TOKEN_BACKGROUND] = bg;
    tok[SEL_GUI_TOKEN_TEXT] = text;
    mui_aa_follow_faces(tok);
    for (i = 0; i < 4; i++) {
        for (sh = 0; sh < 24; sh += 8) {
            d = (int)((tok[SEL_GUI_TOKEN_FIELD] >> sh) & 0xFFu) - (int)((tok[other[i][0]] >> sh) & 0xFFu);
            if ((d < 0 ? -d : d) < other[i][1]) {
                fprintf(stderr, "field %06X vs token %d %06X\n", (unsigned)tok[SEL_GUI_TOKEN_FIELD], other[i][0], (unsigned)tok[other[i][0]]);
                return 0;
            }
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
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TEXT_MUTED) == -1); /* HALFSHADOW: dark on a dark palette */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TEXT_DISABLED) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_DIVIDER) == -1);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_RADIUS) == -1); /* metrics stay theme values */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_COUNT) == -1);
    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        CHECK(mui_aa_follow_pen(i) >= -1 && mui_aa_follow_pen(i) <= 7);
    }
    CHECK(faces_ok(0x202024, 0xE0E0E0)); /* dark Workbench palette (rig 13) */
    CHECK(faces_ok(0xAAAAAA, 0x000000)); /* MUI 3.8 default grey, black text */
    CHECK(faces_ok(0xF0F0F0, 0x101010)); /* light palette */
    CHECK(ink_ok(0x202024, 0xE0E0E0));
    CHECK(ink_ok(0xAAAAAA, 0x000000));
    CHECK(ink_ok(0xF0F0F0, 0x101010));
    CHECK(fill_ok(0x171B25, 0xA9B1D6, 0x7AA2F7)); /* OpenMUI dark palette, measured on rig 14 */
    CHECK(fill_ok(0xAAAAAA, 0x000000, 0x6688BB)); /* MUI 3.8 grey, the Workbench blue as FILL */
    CHECK(fill_ok(0xAAAAAA, 0x000000, 0x203060)); /* grey with a dark FILL: the face moves lighter */
    CHECK(fill_ok(0xF0F0F0, 0x101010, 0x7AA2F7)); /* light palette */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_FIELD) == -1);
    CHECK(field_ok(0x171B25, 0xA9B1D6)); /* OpenMUI dark palette, rig 14 */
    CHECK(field_ok(0x202024, 0xE0E0E0)); /* dark Workbench palette */
    CHECK(field_ok(0xAAAAAA, 0x000000)); /* MUI 3.8 grey */
    CHECK(field_ok(0xF0F0F0, 0x101010)); /* light palette */
    puts("mui-follow-pens ok");
    return 0;
}
