/* Hover and selected rows show on a palette screen with no free pen: when SURFACE_PRESSED lands on the colour of the resting
 * face, mui_theme_distinct_pen names another readable colour of the screen. Palette measured on a full AGA 16 colour Workbench
 * (pens 4, 11 and 12 hold the same colour, the one both SURFACE_HOVER 34343E and SURFACE_PRESSED 3E3E4A were matched to). */
#include <stdio.h>

#include "mui_aa.h"
#include "mui_theme.h"
#include <selecta/uimodel/tokens.h>

static int fails;
#define CHECK(c, msg)                                           \
    do {                                                        \
        if (!(c)) {                                             \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); \
            fails++;                                            \
        }                                                       \
    } while (0)

/* The pen a full palette gives rgb: the nearest colour. */
static int nearest(const uint32_t* pal, int n, uint32_t rgb) {
    long best_d = 0;
    int i, sh, best = -1;
    for (i = 0; i < n; i++) {
        long d = 0;
        for (sh = 0; sh <= 16; sh += 8) {
            long v = (long)((pal[i] >> sh) & 0xFF) - (long)((rgb >> sh) & 0xFF);
            d += v * v;
        }
        if (best < 0 || d < best_d) {
            best = i;
            best_d = d;
        }
    }
    return best;
}

/* The pen aa_pen gives a neutral token on a screen of 8 colours or fewer. */
static int neutral(const uint32_t* pal, int n, const uint32_t* tok, int id) {
    return mui_theme_neutral_pen(pal, (uint32_t)n, nearest(pal, n, tok[id]), tok[id], nearest(pal, n, tok[SEL_GUI_TOKEN_ACCENT]),
                                 nearest(pal, n, tok[SEL_GUI_TOKEN_SURFACE]), nearest(pal, n, tok[SEL_GUI_TOKEN_TEXT]), id == SEL_GUI_TOKEN_SURFACE_HOVER);
}

/* The 4 colour Workbench holds the accent 6688BB as pen 3, but the hover grey 7E7E7E is nearest to that pen too, so accent, focus and
 * pressed left it and were drawn grey. */
static void accent_on_4_colours(void) {
    static const uint32_t wb4[4] = {0xAAAAAA, 0x000000, 0xFFFFFF, 0x6688BB};
    static const uint32_t no_accent[4] = {0xAAAAAA, 0x000000, 0xFFFFFF, 0xA8A8AE};
    uint32_t tok[SEL_GUI_TOKEN_COUNT] = {0}, avoid[4];
    int hover, pressed;
    tok[SEL_GUI_TOKEN_BACKGROUND] = 0xAAAAAA;
    tok[SEL_GUI_TOKEN_SURFACE_PRESSED] = tok[SEL_GUI_TOKEN_ACCENT] = tok[SEL_GUI_TOKEN_FOCUS_RING] = 0x6688BB;
    mui_aa_follow_faces(tok); /* TEXT and ACCENT_TEXT are black */
    CHECK(nearest(wb4, 4, tok[SEL_GUI_TOKEN_SURFACE_HOVER]) == 3, "the measured clash: the hover grey is nearest to the accent's pen");
    hover = neutral(wb4, 4, tok, SEL_GUI_TOKEN_SURFACE_HOVER);
    CHECK(hover == 2, "the hover face leaves the accent's pen for a pen black text reads on (white)");
    avoid[0] = wb4[nearest(wb4, 4, tok[SEL_GUI_TOKEN_SURFACE])];
    avoid[1] = wb4[nearest(wb4, 4, tok[SEL_GUI_TOKEN_SURFACE_RAISED])];
    avoid[2] = wb4[hover];
    avoid[3] = wb4[nearest(wb4, 4, tok[SEL_GUI_TOKEN_FIELD])];
    pressed = mui_theme_distinct_pen(wb4, 4, nearest(wb4, 4, 0x6688BB), 0x6688BB, avoid, 4, 0x000000);
    CHECK(pressed == 3, "accent, focus and pressed are drawn in the accent's own pen");
    CHECK(neutral(wb4, 4, tok, SEL_GUI_TOKEN_TRACK) == 1, "a track differs from the accent fill on it and from the card");
    CHECK(neutral(wb4, 4, tok, SEL_GUI_TOKEN_DIVIDER) == 1, "a line differs from the accent frame and from the card");
    CHECK(neutral(wb4, 4, tok, SEL_GUI_TOKEN_SURFACE) == 0, "a neutral colour on another pen keeps it");
    CHECK(mui_theme_neutral_pen(no_accent, 4, 3, 0x7E7E7E, 3, 0, 1, 1) == 3, "the accent's pen is no visible step from the face: as before");
    CHECK(mui_theme_neutral_pen(wb4, 4, 3, 0x7E7E7E, 3, 0, 3, 1) == 3, "the text has the accent's pen: as before");
    CHECK(mui_theme_neutral_pen(wb4, 4, 3, 0x7E7E7E, -1, 0, 1, 1) == 3, "no pen for the accent: as before");
}

int main(void) {
    static const uint32_t pal[16] = {0x1a1b26, 0x0e0e14, 0xa9b1d6, 0x7aa2f7, 0x3e4254, 0x414868, 0x9ece6a, 0x0e0e14,
                                     0x1f2130, 0x414868, 0x61677f, 0x3e4254, 0x3e4254, 0x414868, 0x9ece6a, 0x0e0e14};
    static const uint32_t rest[3] = {0x1f2130, 0x1f2130, 0x3e4254}; /* colours SURFACE, SURFACE_RAISED, SURFACE_HOVER got */
    static const uint32_t all[6] = {0x1a1b26, 0x0e0e14, 0x3e4254, 0x414868, 0x1f2130, 0x61677f};
    /* second measured boot: the resting row got 3d4052 and the hover row 3e4254, two pens nobody can tell apart */
    static const uint32_t near_pal[4] = {0x3d4052, 0x3e4254, 0x414868, 0xa9b1d6};
    static const uint32_t near_rest[1] = {0x3d4052};
    int p = mui_theme_distinct_pen(pal, 16, 4, 0x3E3E4A, rest, 3, 0xa9b1d6);
    CHECK(p == 5, "hover row on the resting row's colour moves to the nearest colour a visible step away (414868)");
    CHECK(p >= 0 && mui_theme_readable(0xa9b1d6, pal[p]), "row text stays readable on the hover row");
    CHECK(mui_theme_distinct_pen(near_pal, 4, 1, 0x3E3E4A, near_rest, 1, 0xa9b1d6) == 2, "a hover colour 5 steps from the resting row counts as the same");
    CHECK(mui_theme_distinct_pen(pal, 16, 5, 0x3E3E4A, rest, 3, 0xa9b1d6) == 5, "a pen already a visible step away is kept");
    /* 61677f is the wanted colour itself here, but the text is not readable on it */
    CHECK(mui_theme_distinct_pen(pal, 16, 4, 0x61677F, rest, 3, 0xa9b1d6) == 5, "an unreadable colour is never picked");
    CHECK(mui_theme_distinct_pen(pal, 16, 4, 0x3E3E4A, all, 6, 0xa9b1d6) == -1, "no distinct readable colour: -1, the caller keeps its pen");
    CHECK(mui_theme_distinct_pen(pal, 16, 4, 0x3E3E4A, NULL, 0, 0xa9b1d6) == 4, "nothing to avoid: the pen itself");
    CHECK(mui_theme_distinct_pen(pal, 16, 16, 0x3E3E4A, rest, 3, 0xa9b1d6) == -1, "pen out of range: -1");
    CHECK(mui_theme_distinct_pen(NULL, 16, 4, 0x3E3E4A, rest, 3, 0xa9b1d6) == -1, "no palette: -1");
    {
        static const uint32_t light[3] = {0xF9F9FB, 0xDCDCE2, 0xEDEDF0};
        uint32_t rgb = mui_theme_distinct_rgb(0xD8D8E0, light, 3, 0x1E1E24);
        CHECK(rgb == 0xD4D4DC, "Light: PRESSED moves one step towards the text, away from the hover face");
        CHECK(mui_theme_distinct_rgb(0x3E3E4A, near_rest, 0, 0xa9b1d6) == 0x3E3E4A, "nothing to avoid: the wanted colour");
        CHECK(mui_theme_distinct_rgb(0x3d4052, near_rest, 1, 0x3d4052) == 0x3d4052, "text on its own colour: ends, wanted colour");
    }
    accent_on_4_colours();
    if (fails == 0) {
        printf("mui_statepen_test: OK\n");
    }
    return fails != 0;
}
