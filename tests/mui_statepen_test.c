/* Hover and selected rows show on a palette screen with no free pen: when SURFACE_PRESSED lands on the colour of the resting
 * face, mui_theme_distinct_pen names another readable colour of the screen. Palette measured on a full AGA 16 colour Workbench
 * (pens 4, 11 and 12 hold the same colour, the one both SURFACE_HOVER 34343E and SURFACE_PRESSED 3E3E4A were matched to). */
#include <stdio.h>

#include "mui_theme.h"

static int fails;
#define CHECK(c, msg)                                           \
    do {                                                        \
        if (!(c)) {                                             \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); \
            fails++;                                            \
        }                                                       \
    } while (0)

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
    if (fails == 0) {
        printf("mui_statepen_test: OK\n");
    }
    return fails != 0;
}
