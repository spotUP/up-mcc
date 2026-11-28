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
void aa_icon(aa_ctx* c, struct RastPort* rp, int icon, const UP_IconData* data, int x, int y, int px, int ph, uint32_t face, uint32_t ink) {
    int bp = px, bh = ph;
    /* I949e2: the exact px x ph set (the 16x8 body on tall pixels) first; I1491a: the fallbacks live in mui_icon_pick (the library) */
    const uint8_t* body = icon >= 0 ? mui_icon_pick(icon, px, ph, &bp, &bh) : NULL;
    if (data != NULL && (data->alpha == NULL || data->w <= 0 || data->h <= 0)) {
        return;
    }
    int rb, dy, dx;
    uint32_t col[4];
    uint32_t slot_rgb[4];
    unsigned char slots[256];
    int i;
    if ((body == NULL && data == NULL) || px <= 0 || ph <= 0) {
        return;
    }
    if (data != NULL) { /* the caller's alpha mask: the same four pen steps the bake uses (48, 112, 184) */
        bp = (int)data->w;
        bh = (int)data->h;
    }
    rb = ((bp + 15) / 16) * 2;
    for (i = 1; i < 4; i++) {
        col[i] = mui_aa_ramp_rgb(ink, face, 4, i);
        slot_rgb[i] = col[i];
    }
    slot_rgb[0] = face;
    if (px > (int)sizeof slots) {
        px = (int)sizeof slots;
    }
    for (dy = 0; dy < ph; dy++) { /* I949e: ph rows for a px wide icon: a square icon on tall pixels is px x ph */
        const uint8_t* row = data != NULL ? data->alpha + (size_t)(dy * bh / ph) * (size_t)bp : body + (size_t)(dy * bh / ph) * (size_t)rb * 2u;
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
        aa_runs(c, rp, x, y + dy, slots, px, slot_rgb);
    }
}
