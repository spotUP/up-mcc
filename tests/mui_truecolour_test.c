/* vendored from Selecta tests/ui/mui_truecolour_test.c at 679ff5fc; Selecta will consume this repo, not the reverse */
/* I685w (design 2026-11-06-mui-mcc-package.md section 5.2): on a screen of 15+ bits with a graphics library open, every MCC span reaches
 * the screen as exact RGB and no pen is asked for; on 8 bits the same plan goes through pens. Drives the Button draw plan (the
 * colours of map/mui_aa.c behind aabtn_draw, the AACheck plan, the rounded body, a glyph row) through map/mui_aa_paint.c with a
 * recording ops. mui_aa_draw.c binds the same ops to p96RectFill / FillPixelArray / SetAPen + RectFill. */
#include <stdio.h>
#include <string.h>

#include "mui_aa.h"
#include "mui_aa_paint.h"
#include "mui_theme.h"
#include <selecta/uimodel/theme.h>
#include <selecta/uimodel/tokens.h>

static int fails;
#define CHECK(c, ...)                                  \
    do {                                               \
        if (!(c)) {                                    \
            printf("FAIL %s:%d ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                       \
            printf("\n");                              \
            fails++;                                   \
        }                                              \
    } while (0)

#define MAXREC 4096
typedef struct {
    int n_rgb, n_pen_rect, n_pen_ask;
    uint32_t rgb[MAXREC];
    uint32_t asked[MAXREC];
    int body_span_w; /* widest span of the body fill (the Play button face) */
    uint32_t body_rgb;
} rec;

static void r_rgb(void* ctx, int x0, int y0, int x1, int y1, uint32_t rgb) {
    rec* r = ctx;
    (void)y0;
    (void)y1;
    if (r->n_rgb < MAXREC) {
        r->rgb[r->n_rgb] = rgb;
    }
    if (x1 - x0 + 1 > r->body_span_w) {
        r->body_span_w = x1 - x0 + 1;
        r->body_rgb = rgb;
    }
    r->n_rgb++;
}
static void r_pen_rect(void* ctx, int x0, int y0, int x1, int y1, long pen) {
    rec* r = ctx;
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
    (void)pen;
    r->n_pen_rect++;
}
static long r_pen(void* ctx, uint32_t rgb) {
    rec* r = ctx;
    if (r->n_pen_ask < MAXREC) {
        r->asked[r->n_pen_ask] = rgb;
    }
    r->n_pen_ask++;
    return 7;
}

/* The Button plan: check plan ops, the rounded body in the Play face, a glyph row of three ramp slots. */
static void run_plan(const mui_aa_paint_ops* ops, const uint32_t* token) {
    up_metrics_t m;
    mui_aa_check_op_t cops[MUI_AA_CHECK_OPS];
    uint32_t face, text, slot_rgb[4];
    unsigned char slots[8] = {0, 1, 1, 2, 2, 3, 0, 1};
    int k, n;
    up_metrics(16, &m);
    n = mui_aa_check_plan(token, &m, MUI_AA_SELECTED, cops);
    for (k = 0; k < n; k++) {
        mui_aa_paint_round_fill(ops, 10 + cops[k].inset, 10 + cops[k].inset, m.check_px - 2 * cops[k].inset, m.check_px - 2 * cops[k].inset, cops[k].radius, cops[k].rgb);
    }
    mui_aa_button_rgb(token, 0, 0, &face, &text);
    mui_aa_paint_round_fill(ops, 0, 0, 80, 24, m.radius, face);
    mui_aa_paint_round_frame(ops, 0, 0, 80, 24, m.radius, token[SEL_GUI_TOKEN_FOCUS_RING]);
    slot_rgb[0] = face;
    slot_rgb[1] = mui_aa_ramp_rgb(text, face, 4, 1);
    slot_rgb[2] = mui_aa_ramp_rgb(text, face, 4, 2);
    slot_rgb[3] = text;
    mui_aa_paint_runs(ops, 20, 8, slots, 8, slot_rgb);
}

static int is_plan_colour(const uint32_t* token, uint32_t rgb, uint32_t face, uint32_t text) {
    int i;
    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        if (token[i] == rgb) {
            return 1;
        }
    }
    for (i = 0; i < 4; i++) {
        if (mui_aa_ramp_rgb(text, face, 4, i) == rgb) {
            return 1;
        }
    }
    return mui_aa_pressed_rgb(face) == rgb;
}

/* I685w: a framebuffer behind rect_rgb, to count which pixels a Panel face paint touches. */
#define FBW 40
#define FBH 24
static uint32_t g_fb[FBW * FBH];
static void fb_rgb(void* ctx, int x0, int y0, int x1, int y1, uint32_t rgb) {
    int x, y;
    (void)ctx;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            if (x >= 0 && x < FBW && y >= 0 && y < FBH) {
                g_fb[y * FBW + x] = rgb;
            }
        }
    }
}

/* A pen screen: the nearest colour of g_pal, as ObtainBestPen on a full palette. */
static const uint32_t* g_pal;
static int g_npal;
static long fb_pen(void* ctx, uint32_t rgb) {
    long best = 0, best_d = 0x7FFFFFFF;
    int i, sh;
    (void)ctx;
    for (i = 0; i < g_npal; i++) {
        long d = 0;
        for (sh = 0; sh <= 16; sh += 8) {
            long v = (long)((g_pal[i] >> sh) & 0xFF) - (long)((rgb >> sh) & 0xFF);
            d += v * v;
        }
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}
static void fb_pen_rect(void* ctx, int x0, int y0, int x1, int y1, long pen) {
    fb_rgb(ctx, x0, y0, x1, y1, (uint32_t)pen);
}

/* The same root panel on a truecolour screen: border pixels not in want_edge plus interior pixels not in the face colour. */
static int panel_edge_tc_bad(uint32_t face, uint32_t want_edge) {
    mui_aa_paint_ops po;
    int x, y, bad = 0;
    memset(&po, 0, sizeof po);
    po.tc = 1;
    po.aspect_q8 = 256;
    po.rect_rgb = fb_rgb;
    mui_aa_paint_rect(&po, 0, 0, FBW - 1, FBH - 1, face);
    if (mui_aa_lowcol(24) == 0) {
        mui_aa_paint_round_frame(&po, 0, 0, FBW, FBH, 0, mui_theme_edge_rgb(face));
    }
    for (y = 0; y < FBH; y++) {
        for (x = 0; x < FBW; x++) {
            int border = x == 0 || x == FBW - 1 || y == 0 || y == FBH - 1;
            bad += g_fb[y * FBW + x] != (border ? want_edge : face);
        }
    }
    return bad;
}

/* UP-Demo's root panel (radius 0) on a 16 colour screen, the steps of aa_panel_edge: g_fb holds pen numbers. Returns the border
 * pixels in the pen of the face or not in want_pen, plus the interior pixels not in the pen of the face. */
static int panel_edge_bad(int depth, const uint32_t* pal, uint32_t face, long want_pen) {
    mui_aa_paint_ops po;
    long face_pen;
    int x, y, bad = 0, edge;
    g_pal = pal;
    g_npal = 1 << depth;
    memset(&po, 0, sizeof po);
    po.aspect_q8 = 256;
    po.rect_pen = fb_pen_rect;
    po.pen = fb_pen;
    face_pen = fb_pen(NULL, face);
    mui_aa_paint_rect(&po, 0, 0, FBW - 1, FBH - 1, face);
    edge = mui_theme_edge_pen(pal, (uint32_t)g_npal, pal[face_pen]);
    if (mui_aa_lowcol(depth) == 2 && edge >= 0) {
        mui_aa_paint_round_frame(&po, 0, 0, FBW, FBH, 0, pal[edge]);
    }
    for (y = 0; y < FBH; y++) {
        for (x = 0; x < FBW; x++) {
            long p = (long)g_fb[y * FBW + x];
            int border = x == 0 || x == FBW - 1 || y == 0 || y == FBH - 1;
            bad += border ? p == face_pen || p != want_pen : p != face_pen;
        }
    }
    return bad;
}

int main(void) {
    txt_theme th;
    static rec r;
    mui_aa_paint_ops ops;
    uint32_t face, text;
    int i;
    txt_theme_default(&th);
    mui_aa_button_rgb(th.token, 0, 0, &face, &text);

    /* Which draw path a screen takes. */
    CHECK(mui_aa_truecolour(24, 1, 0) == 1, "24 bit with P96 is truecolour");
    CHECK(mui_aa_truecolour(24, 0, 1) == 1, "24 bit with CGX is truecolour");
    CHECK(mui_aa_truecolour(15, 1, 0) == 1, "15 bit with P96 is truecolour");
    CHECK(mui_aa_truecolour(24, 0, 0) == 0, "24 bit with no RTG library keeps pens");
    CHECK(mui_aa_truecolour(8, 1, 1) == 0, "8 bit keeps pens even with both libraries");

    /* Tall pixels (aspect 512): a radius 4 corner spans 4 columns but only up_rows(4) = 2 rows; square: 4 rows, as before. Insets per
     * row are 1,0 tall and 1,1,0,0 square: the last corner rows round to 0 (row 3 half chord is 3.97 of 4 columns), so the taller
     * square corner shows as a non-zero inset on row 1, where the tall-pixel corner is already 0. */
    CHECK(mui_aa_round_inset(40, 20, 4, 0, 512) > 0 && mui_aa_round_inset(40, 20, 4, 2, 512) == 0, "tall-pixel corner is 2 rows");
    CHECK(mui_aa_round_inset(40, 20, 4, 1, 256) > 0 && mui_aa_round_inset(40, 20, 4, 1, 512) == 0, "square corner is taller than tall-pixel");
    CHECK(mui_aa_round_inset(40, 20, 4, 4, 256) == 0, "square corner ends after 4 rows");
    /* tc = 1: spans go out as exact RGB. */
    memset(&r, 0, sizeof r);
    ops.ctx = &r;
    ops.tc = 1;
    ops.aspect_q8 = 256;
    ops.rect_rgb = r_rgb;
    ops.rect_pen = r_pen_rect;
    ops.pen = r_pen;
    run_plan(&ops, th.token);
    CHECK(r.n_pen_ask == 0, "truecolour asked for %d pens", r.n_pen_ask);
    CHECK(r.n_pen_rect == 0, "truecolour made %d pen fills", r.n_pen_rect);
    CHECK(r.n_rgb > 0, "truecolour made no RGB fills");
    CHECK(r.body_span_w == 80 - 2 * mui_aa_round_inset(80, 24, 8, 12, 256) || r.body_span_w >= 70, "body span width %d", r.body_span_w);
    CHECK(r.body_rgb == face && face == 0x2A2A32u, "Play body is %06X, want 2A2A32 exactly", (unsigned)r.body_rgb);
    for (i = 0; i < r.n_rgb && i < MAXREC; i++) {
        CHECK(is_plan_colour(th.token, r.rgb[i], face, text), "span %d colour %06X is neither a Dark token nor a ramp step", i, (unsigned)r.rgb[i]);
    }

    /* tc = 0: the same plan goes through pens. */
    memset(&r, 0, sizeof r);
    ops.tc = 0;
    run_plan(&ops, th.token);
    CHECK(r.n_pen_rect > 0, "8 bit made no pen fills");
    CHECK(r.n_rgb == 0, "8 bit made %d RGB fills", r.n_rgb);
    {
        int got = 0;
        for (i = 0; i < r.n_pen_ask && i < MAXREC; i++) {
            got |= r.asked[i] == 0x2A2A32u;
        }
        CHECK(got, "8 bit never asked for a pen of 2A2A32");
    }
    /* I685w: the Panel face around two child rectangles: every pixel of the face is painted, none inside a child. Two columns of a
     * grid with a gap between them, a third child that overlaps the first (nested spacers must not double-count or repaint). */
    {
        const int holes[] = {2, 2, 10, 8, 16, 2, 10, 8, 30, 10, 6, 6, 4, 4, 4, 4};
        int x, y, bad_in = 0, bad_out = 0;
        mui_aa_paint_ops fo = ops;
        memset(g_fb, 0, sizeof g_fb);
        fo.ctx = NULL;
        fo.tc = 1;
        fo.rect_rgb = fb_rgb;
        mui_aa_paint_round_fill_holes(&fo, 0, 0, FBW, FBH, 0, 0x141418u, holes, 4);
        for (y = 0; y < FBH; y++) {
            for (x = 0; x < FBW; x++) {
                int in = 0, k;
                for (k = 0; k < 4; k++) {
                    in |= x >= holes[4 * k] && x < holes[4 * k] + holes[4 * k + 2] && y >= holes[4 * k + 1] && y < holes[4 * k + 1] + holes[4 * k + 3];
                }
                if (in && g_fb[y * FBW + x] != 0) {
                    bad_in++;
                }
                if (!in && g_fb[y * FBW + x] != 0x141418u) {
                    bad_out++;
                }
            }
        }
        CHECK(bad_in == 0, "%d face pixels inside a child rectangle", bad_in);
        CHECK(bad_out == 0, "%d pixels of the gaps and margins not in the face colour", bad_out);
    }
    /* UP-Demo CASE 3 on 640x256x2 was one black box: a square frame paints its 1 pixel border and leaves the interior alone. */
    {
        int x, y, bad_edge = 0, bad_in = 0;
        mui_aa_paint_ops fo = ops;
        memset(g_fb, 0, sizeof g_fb);
        fo.ctx = NULL;
        fo.tc = 1;
        fo.rect_rgb = fb_rgb;
        mui_aa_paint_round_frame(&fo, 0, 0, FBW, FBH, 0, 0x141418u);
        for (y = 0; y < FBH; y++) {
            for (x = 0; x < FBW; x++) {
                if (x == 0 || x == FBW - 1 || y == 0 || y == FBH - 1) {
                    bad_edge += g_fb[y * FBW + x] != 0x141418u;
                } else {
                    bad_in += g_fb[y * FBW + x] != 0;
                }
            }
        }
        CHECK(bad_edge == 0, "%d border pixels of a radius 0 frame not painted", bad_edge);
        CHECK(bad_in == 0, "%d interior pixels painted by a radius 0 frame", bad_in);
    }
    /* The UP-Demo window on a 16 colour Workbench had no edge: its face is the grey of the backdrop. */
    {
        static const uint32_t wb16[16] = {0xAAAAAA, 0x000000, 0xFFFFFF, 0x6688BB, 0xEE4444, 0x55DD55, 0x0044DD, 0xEE9E00,
                                          0x999999, 0x444444, 0xCCCCCC, 0x777777, 0xBB8866, 0xFFCCAA, 0x225588, 0xDDDDDD};
        static const uint32_t dark[4] = {0xFFFFFF, 0x000004, 0x808080, 0x303038};
        int d, bad = panel_edge_bad(4, wb16, 0xAAAAAA, 1);
        CHECK(bad == 0, "16 colours: %d pixels of the window wrong, want a 1 pixel black edge on a grey face", bad);
        CHECK(mui_theme_edge_pen(dark, 4, 0x000000) == 3, "a dark face takes the next darkest pen that is a visible step away");
        CHECK(mui_theme_edge_pen(wb16, 1, 0xAAAAAA) == -1, "no pen differs from the face: no edge");
        for (d = 1; d <= 32; d++) {
            CHECK(mui_aa_lowcol(d) == (d <= 3 ? 1 : d <= 8 ? 2 : 0), "outline mode at depth %d is %d", d, mui_aa_lowcol(d));
        }
    }
    /* On 24 bits the same window was AAAAAA on the AAAAAA backdrop: no edge at all. */
    {
        int g, bad = panel_edge_tc_bad(0xAAAAAA, 0x555555);
        CHECK(bad == 0, "24 bit: %d pixels of the window wrong, want a 1 pixel 555555 edge on an AAAAAA face", bad);
        bad = panel_edge_tc_bad(0x141418, 0x0A0A0C);
        CHECK(bad == 0, "24 bit: %d pixels of a Dark panel wrong, want a 1 pixel darker edge", bad);
        for (g = 0; g < 256; g++) {
            int e = (int)(mui_theme_edge_rgb((uint32_t)g * 0x010101u) & 0xFF), diff = e > g ? e - g : g - e;
            CHECK(3 * diff >= MUI_THEME_FACE_STEP, "grey %d: edge %d is no visible step away", g, e);
        }
    }
    if (fails == 0) {
        printf("mcc-truecolour-path OK\n");
    }
    return fails != 0;
}
