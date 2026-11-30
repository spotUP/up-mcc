/* Host test of the panel pad and page gap on tall pixels (UPMCC-TABS-GAP): 640x256 PAL halves the vertical pad and page gap,
 * horizontal and card gaps unchanged; square pixels keep the Mac 24/16/8 px. */
#include <stdio.h>
#include <string.h>
#include "map/mui_aa.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    uint32_t tok[SEL_GUI_TOKEN_COUNT];
    int tall = up_pixel_aspect_q8(22, 44), x, y;
    memset(tok, 0, sizeof tok);
    tok[SEL_GUI_TOKEN_SPACING] = 8;
    CHECK(tall == 512);

    mui_aa_panel_pad(tok, 256, &x, &y);
    CHECK(x == 24 && y == 24);
    mui_aa_panel_pad(tok, tall, &x, &y);
    CHECK(x == 12 && y == 6); /* was 12 rows */

    up_panel_gap(8, 256, 1, &x, &y);
    CHECK(x == 16 && y == 16);
    up_panel_gap(8, tall, 1, &x, &y);
    CHECK(x == 8 && y == 4); /* was 8 rows */
    up_panel_gap(8, tall, 0, &x, &y);
    CHECK(x == 4 && y == 4); /* card gap unchanged */

    CHECK(up_pad_rows(1, tall) == 1); /* never zero */
    printf(fails ? "up-panel-pad: FAIL\n" : "up-panel-pad: OK\n");
    return fails != 0;
}
