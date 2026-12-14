/* Host test: with no Up Rough theme (MUI 3.8, another OpenMUI theme) the UP classes take MUI pens (src/map/mui_aa.c mui_aa_follow_pen).
 * Owner, rig 13: every field and list drew in the window background pen, so no input was visible. */
#include "map/mui_aa.h"

#include <stdio.h>

#define CHECK(c)                                                 \
    do {                                                         \
        if (!(c)) {                                              \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                            \
        }                                                        \
    } while (0)

int main(void) {
    int bg = mui_aa_follow_pen(SEL_GUI_TOKEN_BACKGROUND);
    CHECK(bg == 2); /* MPEN_BACKGROUND: the window stays the MUI window colour */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_PANEL) == bg);
    /* inputs are visible on the window: field/list face, its hover and the scroller thumb on it all differ from the window */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE) >= 0 && mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE) != bg);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE_HOVER) != mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE));
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TRACK) != mui_aa_follow_pen(SEL_GUI_TOKEN_SURFACE));
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_TEXT) == 5);
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_RADIUS) == -1); /* metrics stay theme values */
    CHECK(mui_aa_follow_pen(SEL_GUI_TOKEN_COUNT) == -1);
    puts("mui-follow-pens ok");
    return 0;
}
