/* Host test of the rig 32 eye check faults (up-mcc 90c4d89): button captions readable on their face in every role and state, the
 * AGA text ramp drawing that caption ink, and an UP-Cycle as tall as an UP-Button. */
#include <stdio.h>
#include "map/mui_aa.h"
#include "map/mui_theme.h"
#include <selecta/uimodel/tokens.h>
#include <mcc/up_metrics.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    uint32_t tok[SEL_GUI_TOKEN_COUNT], face, text, ramp[MUI_AA_RAMP_MAX];
    int i, role, st;
    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        tok[i] = sel_gui_token_default((sel_gui_token)i);
    }
    /* "light blue with white text": every enabled caption is readable (4.0) on its face */
    for (role = MUI_AA_ROLE_NORMAL; role <= MUI_AA_ROLE_TAB; role++) {
        for (st = MUI_AA_NORMAL; st <= MUI_AA_SELECTED; st++) {
            if (st == MUI_AA_DISABLED) {
                continue;
            }
            mui_aa_button_rgb(tok, role, st, &face, &text);
            if (!mui_theme_readable(text, face)) {
                printf("role %d state %d: %06X on %06X\n", role, st, (unsigned)text, (unsigned)face);
            }
            CHECK(mui_theme_readable(text, face));
        }
    }
    /* "tabs must be flat" (rig 32 UP-Demo): no tab state fills a face (no accent block, no hover fill); the active tab is ACCENT ink */
    for (st = MUI_AA_NORMAL; st <= MUI_AA_SELECTED; st++) {
        mui_aa_button_rgb(tok, MUI_AA_ROLE_TAB, st, &face, &text);
        CHECK(face == tok[SEL_GUI_TOKEN_SURFACE]);
    }
    mui_aa_button_rgb(tok, MUI_AA_ROLE_TAB, MUI_AA_SELECTED, &face, &text);
    CHECK(text == tok[SEL_GUI_TOKEN_ACCENT]);
    mui_aa_button_rgb(tok, MUI_AA_ROLE_TAB, MUI_AA_NORMAL, &face, &text);
    CHECK(text != tok[SEL_GUI_TOKEN_ACCENT]);
    /* a readable designed pair is kept: the normal button caption stays TEXT */
    mui_aa_button_rgb(tok, MUI_AA_ROLE_NORMAL, MUI_AA_NORMAL, &face, &text);
    CHECK(text == tok[SEL_GUI_TOKEN_TEXT]);
    /* AGA ramp: a caption ink other than TEXT is drawn in that ink, TEXT keeps its grey ramp */
    CHECK(mui_aa_ramp_pens(MUI_AA_RAMP_AGA, tok, tok[SEL_GUI_TOKEN_BACKGROUND], tok[SEL_GUI_TOKEN_ACCENT], ramp) == 4);
    CHECK(ramp[3] == tok[SEL_GUI_TOKEN_BACKGROUND] && ramp[2] == tok[SEL_GUI_TOKEN_BACKGROUND]);
    CHECK(mui_aa_ramp_pens(MUI_AA_RAMP_AGA, tok, tok[SEL_GUI_TOKEN_TEXT], tok[SEL_GUI_TOKEN_SURFACE], ramp) == 4);
    CHECK(ramp[3] == tok[SEL_GUI_TOKEN_TEXT] && ramp[2] == tok[SEL_GUI_TOKEN_TEXT_MUTED]);
    /* "the select/dropdown is super tall": cycle height = button rule (text + 2 pad_y), square and 2:1 pixels */
    {
        static const int asp[2] = {256, 512};
        static const int fpx[3] = {0, 13, 20};
        int a, f, th;
        for (a = 0; a < 2; a++) {
            for (f = 0; f < 3; f++) {
                mui_aa_cycle_t m;
                up_metrics_t b;
                int bh;
                mui_aa_cycle_metrics(fpx[f], asp[a], &m);
                up_metrics_aspect(fpx[f], asp[a], &b);
                th = fpx[f] > 0 ? fpx[f] + fpx[f] / 4 : 8;
                bh = th + 2 * b.pad_y;
                CHECK(mui_aa_cycle_h(&m, th) == (bh > b.height ? bh : b.height));
            }
        }
    }
    if (fails == 0) {
        printf("mui_eye_fix_test: all passed\n");
    }
    return fails != 0;
}
