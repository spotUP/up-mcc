/* Host test of the UP-Thebar brush decoder and strip cell math (map/mui_aa.c): chunky RGB8 and RGB32 palettes, ARGB with and without
 * an alpha mask, ByteRun1 streams (repeat, literal, -128 no-op, overrun, short stream), rectangles outside the data. */
#include <stdio.h>
#include <string.h>
#include "map/mui_aa.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    struct MUIS_TheBar_Brush b;
    uint32_t o[8];
    int x, y, w, h;
    { /* chunky 2x2, RGB8 palette, index 1 transparent */
        static const unsigned char px[] = {0, 1, 2, 0};
        static ULONG pal[] = {0x112233, 0x445566, 0x778899};
        memset(&b, 0, sizeof b);
        b.data = (APTR)px, b.dataWidth = 2, b.dataHeight = 2, b.dataTotalWidth = 2, b.colors = pal, b.numColors = 3, b.trColor = 1;
        b.flags = BRFLG_ColorRGB8;
        CHECK(mui_aa_brush_argb(&b, 0, 0, 2, 2, o) == 1);
        CHECK(o[0] == 0xFF112233u && o[1] == 0 && o[2] == 0xFF778899u && o[3] == 0xFF112233u);
        CHECK(mui_aa_brush_argb(&b, 1, 1, 1, 1, o) == 1 && o[0] == 0xFF112233u);
        CHECK(mui_aa_brush_argb(&b, 1, 1, 2, 1, o) == 0); /* past the right edge */
        CHECK(mui_aa_brush_argb(&b, 0, 0, 0, 1, o) == 0);
    }
    { /* chunky RGB32 triples: the top byte of each component */
        static const unsigned char px[] = {1};
        static ULONG pal[] = {0, 0, 0, 0xAAFFFFFF, 0xBB000000, 0xCC123456};
        memset(&b, 0, sizeof b);
        b.data = (APTR)px, b.dataWidth = 1, b.dataHeight = 1, b.dataTotalWidth = 1, b.colors = pal, b.numColors = 2, b.trColor = 0;
        CHECK(mui_aa_brush_argb(&b, 0, 0, 1, 1, o) == 1 && o[0] == 0xFFAABBCCu);
    }
    { /* ARGB 2x1: no alpha mask keys out the trColor RGB, alpha mask keeps alpha */
        static const unsigned char px[] = {0x10, 0x01, 0x02, 0x03, 0x20, 0xAB, 0xCD, 0xEF};
        memset(&b, 0, sizeof b);
        b.data = (APTR)px, b.dataWidth = 2, b.dataHeight = 1, b.dataTotalWidth = 8, b.trColor = 0xABCDEF, b.flags = BRFLG_ARGB;
        CHECK(mui_aa_brush_argb(&b, 0, 0, 2, 1, o) == 1 && o[0] == 0xFF010203u && o[1] == 0);
        b.flags = BRFLG_ARGB | BRFLG_AlphaMask;
        CHECK(mui_aa_brush_argb(&b, 0, 0, 2, 1, o) == 1 && o[0] == 0x10010203u && o[1] == 0x20ABCDEFu);
        b.dataTotalWidth = 4; /* rows narrower than the pixels */
        CHECK(mui_aa_brush_argb(&b, 0, 0, 2, 1, o) == 0);
    }
    { /* chunky 4x2 ByteRun1: rows 0 0 0 0 / 1 1 0 2 */
        static const unsigned char rle[] = {0xFD, 0, 0x80, 0xFF, 1, 0x01, 0, 2};
        static ULONG pal[] = {0x000001, 0x000002, 0x000003};
        memset(&b, 0, sizeof b);
        b.data = (APTR)rle, b.dataWidth = 4, b.dataHeight = 2, b.dataTotalWidth = 4, b.colors = pal, b.numColors = 3, b.trColor = 0;
        b.flags = BRFLG_ColorRGB8, b.compressedSize = sizeof rle;
        CHECK(mui_aa_brush_argb(&b, 1, 1, 3, 1, o) == 1 && o[0] == 0xFF000002u && o[1] == 0 && o[2] == 0xFF000003u);
        CHECK(mui_aa_brush_argb(&b, 0, 0, 4, 2, o) == 1 && o[0] == 0 && o[4] == 0xFF000002u);
        b.compressedSize = sizeof rle - 1; /* short stream */
        CHECK(mui_aa_brush_argb(&b, 0, 0, 4, 2, o) == 0);
    }
    { /* a literal run past the end of the picture */
        static const unsigned char rle[] = {0x07, 1, 1, 1, 1, 1, 1, 1, 1};
        memset(&b, 0, sizeof b);
        b.data = (APTR)rle, b.dataWidth = 2, b.dataHeight = 2, b.dataTotalWidth = 2, b.flags = BRFLG_ColorRGB8, b.compressedSize = sizeof rle;
        CHECK(mui_aa_brush_argb(&b, 0, 0, 2, 2, o) == 0);
    }
    /* strip cells: 50 wide, 3 columns, 1 pixel gaps -> 16 wide cells at 0, 17, 34 */
    CHECK(mui_aa_strip_cell(50, 16, 3, 0, -1, -1, 2, &x, &y, &w, &h) == 1 && x == 34 && y == 0 && w == 16 && h == 16);
    CHECK(mui_aa_strip_cell(50, 16, 3, 0, 1, 1, 3, &x, &y, &w, &h) == 0);
    CHECK(mui_aa_strip_cell(20, 41, 2, 2, 0, 1, 3, &x, &y, &w, &h) == 1 && x == 10 && y == 21 && w == 10 && h == 20);
    { /* a 24x20 picture and a label 30..100 wide, 11 high, gap 1: 32 high in every label position */
        static const int minw[2] = {24, 30}, maxw[2] = {24, 100}, ph[2] = {20, 11};
        static const int rminw[2] = {30, 24}, rmaxw[2] = {100, 24}, rh[2] = {11, 20};
        int px[2], py[2], pw[2];
        CHECK(mui_aa_pair_h(2, 1, ph) == 32 && mui_aa_pair_h(2, 1, rh) == 32);
        CHECK(mui_aa_pair_h(1, 1, ph) == 20 && mui_aa_pair_h(1, 1, rh) == 11); /* a button with one of them */
        mui_aa_pair_place(2, 0, 1, 40, 32, minw, maxw, ph, px, py, pw); /* below */
        CHECK(px[0] == 8 && py[0] == 0 && pw[0] == 24 && px[1] == 0 && py[1] == 21 && pw[1] == 40);
        mui_aa_pair_place(2, 1, 1, 65, 32, minw, maxw, ph, px, py, pw); /* right: both centred down, the label takes the rest */
        CHECK(px[0] == 0 && py[0] == 6 && pw[0] == 24 && px[1] == 25 && py[1] == 10 && pw[1] == 40);
        mui_aa_pair_place(2, 1, 1, 65, 32, rminw, rmaxw, rh, px, py, pw); /* left */
        CHECK(px[0] == 0 && py[0] == 10 && pw[0] == 40 && px[1] == 41 && py[1] == 6 && pw[1] == 24);
        mui_aa_pair_place(1, 0, 1, 40, 32, rminw, rmaxw, rh, px, py, pw); /* the label alone in the height of both: centred down */
        CHECK(px[0] == 0 && py[0] == 10 && pw[0] == 40);
    }
    if (fails == 0) printf("mui_thebar_brush_test: all passed\n");
    return fails != 0;
}
