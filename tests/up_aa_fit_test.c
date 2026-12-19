/* Host test of the antialiased text box (AA same metrics): TrueType size and drawn pixmap always fit the bitmap font box the
 * layout measured, so AA on never moves layout; on 640x256 tall pixels the TTF size is non-zero and fits 8 rows. */
#include <stdio.h>
#include <string.h>
#include "map/mui_aa.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    int tall = up_pixel_aspect_q8(22, 44), box, a, w, h, i;
    unsigned char src[40 * 32], dst[40 * 32];
    CHECK(tall == 512);

    /* small screen: topaz 8 box on tall pixels gives a real TTF size whose line box squashes into 8 rows */
    CHECK(up_aa_ttf_px(8, tall) > 0);
    CHECK(up_rows(up_aa_ttf_px(8, tall) * 5 / 4, tall) <= 8);
    for (box = 8; box <= 24; box++) {
        for (a = 256; a <= 512; a += 256) {
            CHECK(up_aa_ttf_px(box, a) > 0);
            CHECK(up_rows(up_aa_ttf_px(box, a) * 5 / 4, a) <= box);
        }
    }

    /* antialiased text needs its shades: none on 16 colours whatever the palette gives, always on truecolour */
    CHECK(!mui_aa_shades_enough(1, 4, 4) && !mui_aa_shades_enough(4, 4, 4));
    CHECK(mui_aa_shades_enough(8, 4, 4) && mui_aa_shades_enough(8, 3, 4));
    CHECK(!mui_aa_shades_enough(8, 2, 4) && !mui_aa_shades_enough(8, 0, 4));
    CHECK(mui_aa_shades_enough(15, 0, 8) && mui_aa_shades_enough(24, 0, 8));

    /* drawn pixmap never exceeds the bitmap box (layout identical AA on and off) */
    for (i = 0; i < (int)sizeof src; i++) src[i] = (unsigned char)(i * 7);
    up_aa_fit_pixmap(src, 40, 32, 256, 40, 10, dst, &w, &h);
    CHECK(w == 40 && h == 10 && memcmp(dst, src, 400) == 0); /* it fits in width, square pixels: copied */
    up_aa_fit_pixmap(src, 40, 32, 256, 30, 10, dst, &w, &h);
    CHECK(w == 30 && h == 10);

    /* a string wider than its box is squeezed, not cut: its last column still shows */
    memset(src, 0, sizeof src);
    src[39] = 255;
    up_aa_fit_pixmap(src, 40, 32, 256, 20, 10, dst, &w, &h);
    CHECK(w == 20 && dst[18] == 0 && dst[19] >= 126 && dst[19] <= 128);
    up_aa_fit_pixmap(src, 40, 32, 256, 30, 10, dst, &w, &h);
    CHECK(w == 30 && dst[28] == 0 && dst[29] >= 188 && dst[29] <= 192);
    up_aa_fit_pixmap(src, 40, 32, 256, 0, 10, dst, &w, &h);
    CHECK(w == 0);

    /* tall pixels: rows halved, box-averaged */
    memset(src, 0, sizeof src);
    memset(src + 40, 255, 40); /* source row 1 full, row 0 empty */
    up_aa_fit_pixmap(src, 40, 32, tall, 40, 100, dst, &w, &h);
    CHECK(w == 40 && h == 16);
    CHECK(dst[0] >= 126 && dst[0] <= 128 && dst[40] == 0);
    up_aa_fit_pixmap(src, 40, 32, tall, 8, 8, dst, &w, &h);
    CHECK(w == 8 && h == 8);

    printf(fails ? "up-aa-fit: FAIL\n" : "up-aa-fit: OK\n");
    return fails != 0;
}
