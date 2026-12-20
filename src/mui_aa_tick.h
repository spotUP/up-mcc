/* The tick of a checked box (UP-Checkmark, UP-Button role Toggle). Inline: the class libraries get their drawing through the shim. */
#ifndef MUI_AA_TICK_H
#define MUI_AA_TICK_H

#include "map/mui_aasel.h"
#include "mui_aa_draw.h"

/* (bx, by) is the top left of the m->check_px x m->check_h box. */
static inline void aa_tick(aa_ctx* c, struct RastPort* rp, const up_metrics_t* m, int bx, int by, uint32_t rgb) {
    mui_aa_tick_t cols[32];
    int in = up_rows(2, m->aspect_q8), thick = up_rows(m->check_px >= 16 ? 2 : 1, m->aspect_q8), k;
    int n = mui_aa_tick_cols(m->check_px - 4, m->check_h - 2 * in, thick, cols);
    for (k = 0; k < n; k++) {
        int x = bx + 2 + cols[k].x, y = by + in + cols[k].y;
        aa_rect(c, rp, x, y, x, y + thick - 1, rgb);
    }
}

#endif
