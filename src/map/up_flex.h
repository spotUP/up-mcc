/* UP-Flexgroup flow packing (pure, host tested in tests/up_flex_test.c). Children go left to right at their default width,
 * clamped to the row width and raised to their minimum, and wrap to a new row when the next one does not fit. The wrapped
 * height depends on the width: MUILM_MINMAX asks it for the last laid out width, MUILM_LAYOUT places with it. */
#ifndef UP_FLEX_H
#define UP_FLEX_H

typedef struct up_flex {
    int W, sp, x, y, rowh, n;
} up_flex;

/* W <= 0: width not known yet, everything on one row */
void up_flex_begin(up_flex* f, int W, int sp);
/* places one child; x, y, w may be NULL */
void up_flex_place(up_flex* f, int minw, int defw, int h, int* x, int* y, int* w);
/* the height of everything placed so far */
int up_flex_height(const up_flex* f);

#endif
