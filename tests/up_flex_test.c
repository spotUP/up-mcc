/* Host test of the UP-Flexgroup flow packing (map/up_flex.c): one row while the width is unknown, wrapping, height for width. */
#include <stdio.h>
#include "map/up_flex.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static int height(int W) { /* five 40x10 children, spacing 4 */
    up_flex f;
    int i;
    up_flex_begin(&f, W, 4);
    for (i = 0; i < 5; i++) up_flex_place(&f, 20, 40, 10, 0, 0, 0);
    return up_flex_height(&f);
}

int main(void) {
    up_flex f;
    int x, y, w;
    CHECK(height(0) == 10);   /* width unknown: one row */
    CHECK(height(216) == 10); /* 5*40 + 4*4 = 216 fits */
    CHECK(height(215) == 24); /* four fit, one wraps */
    CHECK(height(84) == 38);  /* two per row: three rows */
    CHECK(height(40) == 66);  /* one per row */
    CHECK(height(30) == 66);  /* narrower than default: clamped to 30, still one per row */
    up_flex_begin(&f, 30, 4);
    up_flex_place(&f, 35, 40, 10, &x, &y, &w);
    CHECK(x == 0 && y == 0 && w == 35); /* minimum wins over the row width */
    up_flex_place(&f, 10, 10, 12, &x, &y, &w);
    CHECK(x == 0 && y == 14 && w == 10);
    CHECK(up_flex_height(&f) == 26);
    up_flex_begin(&f, 100, 4);
    CHECK(up_flex_height(&f) == 0); /* empty group */
    printf(fails ? "up_flex_test: %d failures\n" : "up_flex_test: ok\n", fails);
    return fails != 0;
}
