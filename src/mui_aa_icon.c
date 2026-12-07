/* aa_icon (I1542): the baked Lucide icon draw of AAButton, shared with the AAList row action strip. A file of its own in sel_mcc_static
 * (not in mui_aa_draw.c, which every UP-<Name>.mcc compiles itself) so only the classes that draw icons link the icon bodies. */
#include <stddef.h>
#include <stdint.h>

#include "mcc/up.h"
#include "map/mui_icons.h"
#include "mui_aa.h"
#include "mui_aa_draw.h"

/* The baked icon body of exactly px (2 planes, rows interleaved, pen 0 transparent; I667m); a px with no body falls back to the
 * largest body scaled by nearest neighbour (mui_icon_pick). Drawn as horizontal runs of one ramp pen from the face colour to the
 * caption colour. data (not NULL) is a caller alpha mask drawn instead of the baked body. Moved here from mui_aabtn_class.c (I1542). */
/* The icon's pen slot per pixel of row dy at px x ph (0 = no ink), as aa_icon draws it; body/bp/bh/rb as aa_icon resolves them. */
static void aa_icon_row(const UP_IconData* data, const uint8_t* body, int bp, int bh, int rb, int px, int ph, int dy, unsigned char* slots) {
    const uint8_t* row = data != NULL ? data->alpha + (size_t)(dy * bh / ph) * (size_t)bp : body + (size_t)(dy * bh / ph) * (size_t)rb * 2u;
    int dx;
    for (dx = 0; dx < px; dx++) {
        int sx = dx * bp / px, p;
        if (data != NULL) {
            unsigned a = row[sx];
            p = a < 48u ? 0 : a < 112u ? 1 : a < 184u ? 2 : 3;
        } else {
            p = ((row[sx >> 3] >> (7 - (sx & 7))) & 1) | (((row[rb + (sx >> 3)] >> (7 - (sx & 7))) & 1) << 1);
        }
        slots[dx] = (unsigned char)p;
    }
}

/* Resolves the body aa_icon draws: 0 when there is nothing to draw, else 1 with the source size and row bytes. */
static int aa_icon_src(int icon, const UP_IconData* data, int* px, int ph, const uint8_t** body, int* bp, int* bh, int* rb) {
    *bp = *px, *bh = ph;
    /* I949e2: the exact px x ph set (the 16x8 body on tall pixels) first; I1491a: the fallbacks live in mui_icon_pick (the library) */
    *body = icon >= 0 ? mui_icon_pick(icon, *px, ph, bp, bh) : NULL;
    if (data != NULL && (data->alpha == NULL || data->w <= 0 || data->h <= 0)) {
        return 0;
    }
    if ((*body == NULL && data == NULL) || *px <= 0 || ph <= 0) {
        return 0;
    }
    if (data != NULL) {
        *bp = (int)data->w;
        *bh = (int)data->h;
    }
    *rb = ((*bp + 15) / 16) * 2;
    if (*px > 256) {
        *px = 256;
    }
    return 1;
}

/* The ink box of the icon as aa_icon draws it at px x ph, relative to its cell: box = {x0, y0, x1, y1} inclusive. 0: no ink. A baked
 * cell is not always symmetric around its ink, so an icon-only button centres this box, not the cell. */
int aa_icon_ink(int icon, const UP_IconData* data, int px, int ph, int* box) {
    unsigned char slots[256];
    const uint8_t* body;
    int bp, bh, rb, dx, dy, found = 0;
    if (!aa_icon_src(icon, data, &px, ph, &body, &bp, &bh, &rb)) {
        return 0;
    }
    box[0] = px, box[1] = ph, box[2] = -1, box[3] = -1;
    for (dy = 0; dy < ph; dy++) {
        aa_icon_row(data, body, bp, bh, rb, px, ph, dy, slots);
        for (dx = 0; dx < px; dx++) {
            if (slots[dx] != 0) {
                found = 1;
                box[0] = dx < box[0] ? dx : box[0];
                box[2] = dx > box[2] ? dx : box[2];
                box[1] = dy < box[1] ? dy : box[1];
                box[3] = dy;
            }
        }
    }
    return found;
}

void aa_icon(aa_ctx* c, struct RastPort* rp, int icon, const UP_IconData* data, int x, int y, int px, int ph, uint32_t face, uint32_t ink) {
    const uint8_t* body;
    int bp, bh, rb, dy, i;
    uint32_t col[4];
    uint32_t slot_rgb[4];
    unsigned char slots[256];
    if (!aa_icon_src(icon, data, &px, ph, &body, &bp, &bh, &rb)) {
        return;
    }
    for (i = 1; i < 4; i++) {
        col[i] = mui_aa_ramp_rgb(ink, face, 4, i);
        slot_rgb[i] = col[i];
    }
    slot_rgb[0] = face;
    for (dy = 0; dy < ph; dy++) { /* I949e: ph rows for a px wide icon: a square icon on tall pixels is px x ph */
        aa_icon_row(data, body, bp, bh, rb, px, ph, dy, slots);
        aa_runs(c, rp, x, y + dy, slots, px, slot_rgb);
    }
}
