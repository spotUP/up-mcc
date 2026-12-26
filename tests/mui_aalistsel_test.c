/* Host test of the UP-List multi-selection bitset and column hit (src/map/mui_aalistsel.c). */
#include "map/mui_aa.h"
#include "map/mui_aalistsel.h"

#include <stdio.h>

#define CHECK(c)                                                 \
    do {                                                         \
        if (!(c)) {                                              \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                            \
        }                                                        \
    } while (0)

int main(void) {
    uint32_t s[UP_SEL_WORDS(70)] = {0}, t[UP_SEL_WORDS(40)];
    up_list_t m = {16, 4, 2, 3, 12, 4};
    int cw[3] = {50, 0, 30};
    CHECK(UP_SEL_WORDS(0) == 0 && UP_SEL_WORDS(32) == 1 && UP_SEL_WORDS(33) == 2);
    CHECK(!mui_aa_list_col_muted(0, 0, 0) && mui_aa_list_col_muted(1, 0, 0) && !mui_aa_list_col_muted(1, 1, 0) && !mui_aa_list_col_muted(1, 0, 1));
    {
        long mn, df;
        /* a MaxRows 3 list opened empty and filled later is 3 rows tall, not 1 (Release Dropper Credits clipped to one row) */
        mui_aa_list_rows(0, 3, 0, &mn, &df);
        CHECK(mn == 3 && df == 3);
        mui_aa_list_rows(6, 3, 0, &mn, &df); /* past MaxRows: still 3 rows, the scroller reaches the rest */
        CHECK(mn == 3 && df == 3);
        mui_aa_list_rows(4, 4, 0, &mn, &df); /* CASE 25: MaxRows 4 of 4 rows holds 4 rows */
        CHECK(mn == 4 && df == 4);
        mui_aa_list_rows(2, 0, 0, &mn, &df); /* no MaxRows: 8 rows by default, 1 at the minimum */
        CHECK(mn == 1 && df == 8);
        mui_aa_list_rows(3, 12, 1, &mn, &df); /* a popup body is its items tall */
        CHECK(mn == 3 && df == 3);
        mui_aa_list_rows(20, 12, 1, &mn, &df);
        CHECK(mn == 1 && df == 12);
        mui_aa_list_rows(0, 0, 1, &mn, &df);
        CHECK(mn == 1 && df == 1);
    }
    {   /* CASE 19: the line under the header ran through the foot of its letters; the line is the title row's last pixel row */
        up_list_t lm;
        int px, fh, bl;
        for (px = 0; px <= 18; px += px == 0 ? 11 : 1) {
            up_list_metrics(px, 256, &lm);
            for (fh = 7; fh <= 24; fh++) {
                for (bl = fh / 2; bl < fh; bl++) {
                    int text_y = (lm.row_h - fh) / 2 + (fh - bl - 1) / 2; /* where aalist_draw and aa_text put the font box */
                    int line = mui_aa_list_title_h(&lm, fh, bl) - 1;
                    CHECK(line - (text_y + fh - 1) >= 2); /* one clear row between the last glyph row and the line */
                }
            }
        }
        up_list_metrics(14, 256, &lm);
        CHECK(mui_aa_list_title_h(&lm, 14, 11) == lm.row_h); /* a font with room to spare keeps the row height */
    }
    CHECK(up_sel_next(s, 70, -1) == -1);
    CHECK(up_sel_op(s, 3, 1) == 1 && up_sel_op(s, 3, 3) == 1);
    CHECK(up_sel_op(s, 33, 2) == 1 && up_sel_op(s, 69, 1) == 1);
    CHECK(up_sel_op(s, 3, 2) == 0 && up_sel_op(s, 3, 3) == 0); /* toggle off */
    CHECK(up_sel_op(s, 3, 1) == 1 && up_sel_op(s, 3, 0) == 0);
    CHECK(up_sel_next(s, 70, -1) == 33 && up_sel_next(s, 70, 33) == 69 && up_sel_next(s, 70, 69) == -1);
    CHECK(up_sel_next(s, 50, 33) == -1); /* bounded by count */
    up_sel_copy(t, 40, s, 70); /* shrink: row 69 dropped, 33 kept */
    CHECK(up_sel_next(t, 40, -1) == 33 && up_sel_next(t, 40, 33) == -1);
    t[1] = 0xFFFFFFFFUL;
    up_sel_copy(t, 40, s, 20); /* rows past the source are cleared */
    CHECK(up_sel_next(t, 40, -1) == -1);
    /* columns: x of col 0 = 4, col 1 absent, col 2 = 4 + 50 + 7 = 61; col 2 starts at its divider (61 - gap) */
    CHECK(mui_aa_list_col_at(&m, 0, 3, cw) == 0 && mui_aa_list_col_at(&m, 57, 3, cw) == 0);
    CHECK(mui_aa_list_col_at(&m, 58, 3, cw) == 2 && mui_aa_list_col_at(&m, 500, 3, cw) == 2);
    CHECK(mui_aa_list_col_at(&m, 500, 1, cw) == 0);
    /* content width: pads 2 * 4, 50 + 30, one divider 7 (col 1 absent takes none); widths of that face give the columns back uncut */
    CHECK(mui_aa_list_content_w(&m, 3, cw) == 95);
    {
        int wt[3] = {0, 1, 0}, fx[3] = {12, 0, 40}, need[3] = {12, 90, 40}, out[3];
        mui_aa_list_col_widths(&m, mui_aa_list_content_w(&m, 3, need), 3, wt, fx, out);
        CHECK(out[0] == 12 && out[1] >= 90 && out[2] == 40);
    }
    return 0;
}
