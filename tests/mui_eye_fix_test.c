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
    /* "light blue with white text": every enabled caption is readable on its face (4.0, white 3.0) */
    for (role = MUI_AA_ROLE_NORMAL; role <= MUI_AA_ROLE_TAB; role++) {
        for (st = MUI_AA_NORMAL; st <= MUI_AA_SELECTED; st++) {
            if (st == MUI_AA_DISABLED) {
                continue;
            }
            mui_aa_button_rgb(tok, role, st, &face, &text);
            if (!mui_theme_ink_ok(text, face)) {
                printf("role %d state %d: %06X on %06X\n", role, st, (unsigned)text, (unsigned)face);
            }
            CHECK(mui_theme_ink_ok(text, face));
        }
    }
    /* "blue buttons needs white text to be readable": also from a theme file that still has the old E4E4EA; a light accent keeps dark ink */
    {
        uint32_t old[SEL_GUI_TOKEN_COUNT];
        for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
            old[i] = tok[i];
        }
        mui_aa_button_rgb(tok, MUI_AA_ROLE_ACCENT, MUI_AA_NORMAL, &face, &text);
        CHECK(face == tok[SEL_GUI_TOKEN_ACCENT] && text == 0xFFFFFFu);
        CHECK(mui_theme_text_uses_token(0, 0, text, face)); /* palette screens keep it */
        old[SEL_GUI_TOKEN_ACCENT_TEXT] = 0xE4E4EAu;
        mui_aa_button_rgb(old, MUI_AA_ROLE_ACCENT, MUI_AA_NORMAL, &face, &text);
        CHECK(text == 0xFFFFFFu);
        mui_aa_button_rgb(old, MUI_AA_ROLE_TOGGLE, MUI_AA_SELECTED, &face, &text);
        CHECK(text == 0xFFFFFFu);
        old[SEL_GUI_TOKEN_ACCENT] = 0x7AA2F7u;
        mui_aa_button_rgb(old, MUI_AA_ROLE_ACCENT, MUI_AA_NORMAL, &face, &text);
        CHECK(text == old[SEL_GUI_TOKEN_BACKGROUND]);
    }
    /* "the text is too small against the icons": the icon follows the caption font, the tier caps it, the height stays */
    {
        static const int c[][4] = {{15, 256, 8, 12}, {15, 256, 11, 12}, {15, 256, 12, 16}, {15, 256, 13, 18}, {15, 256, 15, 20}, {15, 256, 30, 20},
                                   {17, 256, 17, 24}, {13, 512, 8, 18}, {0, 256, 8, 12}, {0, 512, 8, 16}}; /* font_px, aspect, text rows, icon */
        for (i = 0; i < (int)(sizeof c / sizeof c[0]); i++) {
            up_metrics_t m;
            int h;
            up_metrics_aspect(c[i][0], c[i][1], &m);
            h = m.height;
            up_metrics_fit_icon(&m, c[i][2]);
            CHECK(m.icon_px == c[i][3] && m.icon_h == up_rows(c[i][3], c[i][1]) && m.height == h);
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
    /* row 93: a TheBar text toggle (role TOGGLE with a caption) is a button with its caption, not the AACheck square */
    CHECK(mui_aabtn_is_check(MUI_AA_ROLE_TOGGLE, "") == 1);
    CHECK(mui_aabtn_is_check(MUI_AA_ROLE_TOGGLE, NULL) == 1);
    CHECK(mui_aabtn_is_check(MUI_AA_ROLE_TOGGLE, "Bold") == 0);
    CHECK(mui_aabtn_is_check(MUI_AA_ROLE_NORMAL, "") == 0);
    return fails != 0;
}
