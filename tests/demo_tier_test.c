/* Host test of the UP-Demo layout choice: the window did not open on 640x512 interlaced and on 1024x900 with square pixels, because the
 * layout was chosen by height alone and its minimum size passed the screen. */
#include <stdio.h>
#include "../demo/demo_tier.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    /* square pixels: the layout's minimum must fit */
    CHECK(demo_tier(640, 512, 22, 22) == DEMO_NARROW);
    CHECK(demo_tier(640, 480, 22, 22) == DEMO_NARROW);
    CHECK(demo_tier(640, 400, 22, 26) == DEMO_NARROW); /* NTSC interlaced: nearly square */
    CHECK(demo_tier(640, 512, 0, 0) == DEMO_NARROW);   /* no pixel size known */
    CHECK(demo_tier(1024, 900, 22, 22) == DEMO_HIGH);
    CHECK(demo_tier(1024, 768, 22, 22) == DEMO_HIGH);
    CHECK(demo_tier(800, 600, 22, 22) == DEMO_HIGH);
    CHECK(demo_tier(1920, 1080, 22, 22) == DEMO_FULL);
    /* tall pixels: as before */
    CHECK(demo_tier(640, 256, 22, 44) == DEMO_LOW);
    CHECK(demo_tier(1280, 256, 11, 44) == DEMO_LOW);
    CHECK(demo_tier(1280, 512, 11, 22) == DEMO_HIGH);
    CHECK(demo_tier(1280, 1024, 11, 22) == DEMO_FULL);
    printf(fails ? "demo-tier: FAIL\n" : "demo-tier: OK\n");
    return fails != 0;
}
