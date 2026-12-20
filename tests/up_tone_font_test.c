/* Host test of the title and heading font on tall and square pixels: the size in rows, and which bitmap font may replace the MUI font. */
#include <stdio.h>
#include "map/mui_aa.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    int pal = up_pixel_aspect_q8(22, 44), shires_lace = up_pixel_aspect_q8(11, 22);
    int lace = up_pixel_aspect_q8(22, 22), ntsc_lace = up_pixel_aspect_q8(22, 26);

    /* size: 4 square pixels more are 2 rows on tall pixels; the heading factor holds in rows on both */
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_TITLE, 8, lace) == 12);
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_TITLE, 8, pal) == 10);
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_HEADING, 8, lace) == 16);
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_HEADING, 8, pal) == 16);
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_NORMAL, 8, pal) == 8);
    CHECK(mui_aa_tone_font_px(MUI_AA_TONE_TITLE, 0, pal) == 0);

    /* square pixels, NTSC interlaced included: helvetica and every own size */
    CHECK(mui_aa_tone_font_fits(lace, 0, 0, 0));
    CHECK(mui_aa_tone_font_fits(ntsc_lace, 0, 0, 0));
    CHECK(mui_aa_tone_font_fits(lace, 1, 8, 8));

    /* tall pixels: no helvetica stand-in, topaz 11 is no wider than topaz 8, courier 15 (9) is wider than courier 13 (7) */
    CHECK(!mui_aa_tone_font_fits(pal, 0, 0, 0));
    CHECK(!mui_aa_tone_font_fits(shires_lace, 0, 0, 0));
    CHECK(!mui_aa_tone_font_fits(pal, 1, 8, 8));
    CHECK(mui_aa_tone_font_fits(pal, 1, 7, 9));

    printf(fails ? "up-tone-font: FAIL\n" : "up-tone-font: OK\n");
    return fails != 0;
}
