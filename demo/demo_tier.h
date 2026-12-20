/* Which layout UP-Demo builds for a screen. MUI refuses a window whose minimum size passes the screen in width or height, so the
 * layout must be one that fits. The same layout needs about twice the rows on square pixels as on tall ones, and wider gaps.
 * Minimum sizes on square pixels, printed by UP-Demo itself: DEMO_HIGH 728 x 523 (screens up to 600 lines), DEMO_FULL 788 x 1052.
 * Raise the limits here when a layout grows. Pure, host-tested. */
#ifndef DEMO_TIER_H
#define DEMO_TIER_H

enum {
    DEMO_LOW,   /* 256 lines of tall pixels */
    DEMO_HIGH,  /* 512 lines of tall pixels: the cards side by side over the library */
    DEMO_FULL,  /* every class */
    DEMO_NARROW /* square pixels with room for none of the others (640x480, 640x512): the cards stacked in a scroll group */
};

/* res_x, res_y: DrawInfo dri_Resolution, the size of a pixel. Values of 0 count as square, as in the classes. */
static int demo_tier(int width, int height, int res_x, int res_y) {
    if (res_x > 0 && res_y * 2 > res_x * 3) { /* tall pixels */
        return height < 400 ? DEMO_LOW : height < 700 ? DEMO_HIGH : DEMO_FULL;
    }
    if (width >= 788 && height >= 1052) {
        return DEMO_FULL;
    }
    /* above 600 lines the classes use a larger font, so the cards need more width */
    return height >= 523 && width >= (height <= 600 ? 728 : 800) ? DEMO_HIGH : DEMO_NARROW;
}

#endif
