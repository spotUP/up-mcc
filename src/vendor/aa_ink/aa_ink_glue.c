/* The UP-Term helpers aa_ink.c links against, for the up-mcc gcc build (see UPSTREAM).
 * ce_mix: copied from UP-Term render/emoji.c at 492a1969. ttf_threshold_at: copied from UP-Term render/ttf.c at 492a1969.
 * vr_cgx_write_lut: cybergraphics WriteLUTPixelArray (LVO -198), which aa_ink.h declares in vbcc inline syntax only. */
#include "aa_ink.h"
#include "emoji.h"
#include "ttf.h"

#include <inline/macros.h>

/* x / 255 rounded to nearest, for x up to 255 * 255 */
static vt_u32 div255(vt_u32 x)
{
    return (x + 127) / 255;
}

vt_u32 ce_mix(vt_u32 fg, vt_u32 bg, int a)
{
    vt_u32 c = 0;
    int s;
    for (s = 16; s >= 0; s -= 8)
        c |= div255(((fg >> s) & 0xFF) * (vt_u32)a + ((bg >> s) & 0xFF) * (vt_u32)(255 - a)) << s;
    return c;
}

void ttf_threshold_at(const unsigned char *cov, int w, int h, unsigned char *mask, int bpr, int level)
{
    int x, y, b;
    for (y = 0; y < h; y++) {
        unsigned char *m = mask + (long)y * bpr;
        for (b = 0; b < bpr; b++)
            m[b] = 0;
        for (x = 0; x < w && x / 8 < bpr; x++)
            if (cov[(long)y * w + x] >= level)
                m[x / 8] |= (unsigned char)(0x80 >> (x & 7));
    }
}

LONG vr_cgx_write_lut(struct Library *cgx, APTR src, UWORD sx, UWORD sy, UWORD smod, struct RastPort *rp, APTR ctab, UWORD dx,
                      UWORD dy, UWORD w, UWORD h, UBYTE fmt)
{
    return LP11(0xC6, LONG, WriteLUTPixelArray, APTR, src, a0, UWORD, sx, d0, UWORD, sy, d1, UWORD, smod, d2, struct RastPort *, rp, a1,
                APTR, ctab, a2, UWORD, dx, d3, UWORD, dy, d4, UWORD, w, d5, UWORD, h, d6, UBYTE, fmt, d7, , cgx);
}
