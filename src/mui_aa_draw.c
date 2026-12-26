/* mui_aa_draw: see mui_aa_draw.h. The ttengine V6 calls come from the I665 spike (tags and LVOs from its Developer/include). */
#include "mui_aa_draw.h"
#include "map/mui_log.h"
#include "mui_aatip.h"
#include "map/mui_fontprobe.h"

#include <stdio.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <graphics/text.h>
#include <inline/macros.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
/* I685w run 6: diskfont.library for the PLAIN tone fonts; own base name, opened on first use (same reason as mui_gfxbase.h). */
#define DiskfontBase up_aa_DiskfontBase
#include <proto/diskfont.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include <selecta/uimodel/theme.h>
#include "map/mui_theme.h"
#include "map/mui_aa_paint.h"
#include "mui_aa_rtg.h"
#include "mcc/up.h"
/* font.antialias = 1 compositing: UP-Term's aa_ink, vendored byte-identical (src/vendor/aa_ink/UPSTREAM). VR_HOST_TEST only makes
 * aa_ink.h declare its cybergraphics calls as plain prototypes (aa_ink_glue.c defines them for gcc). */
#define VR_HOST_TEST
#include "vendor/aa_ink/aa_ink.h"
#include "vendor/aa_ink/pen_match.h"
#undef VR_HOST_TEST

/* I1491a: "mcc: Inter font probe N begin|done (PX px[, how])" without libnix snprintf (it costs the class libraries 10 KB of stdio). */
static char* probe_put(char* o, char* end, const char* s) {
    while (*s != '\0' && o < end) {
        *o++ = *s++;
    }
    return o;
}

static char* probe_num(char* o, char* end, unsigned long v) {
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v != 0 && n < 11);
    while (n > 0 && o < end) {
        *o++ = t[--n];
    }
    return o;
}

static void probe_line(char* buf, size_t cap, unsigned long n, int px, const char* phase, const char* how) {
    char* end = buf + cap - 1;
    char* o = probe_put(buf, end, "mcc: Inter font probe ");
    o = probe_num(o, end, n);
    o = probe_put(o, end, " ");
    o = probe_put(o, end, phase);
    o = probe_put(o, end, " (");
    o = probe_num(o, end, (unsigned long)(px < 0 ? 0 : px));
    o = probe_put(o, end, how != NULL ? " px, " : " px");
    if (how != NULL) {
        o = probe_put(o, end, how);
    }
    o = probe_put(o, end, ")");
    *o = '\0';
}

#define TTE_FontFile 0x6EDA0000UL
#define TTE_FontSize 0x6EDA0003UL
#define TTE_Screen 0x6EDA0006UL
struct TTE_Pixmap {
    ULONG size, width, height;
    UBYTE* data;
};
static struct Library* TTEngineBase;
/* I685w: the RTG fill library of the truecolour path, opened once per process in aa_setup, closed in aa_free. */
struct Library* DiskfontBase; /* up_aa_DiskfontBase: proto/diskfont.h declares it extern */
static struct Library* g_p96;
static struct Library* g_cgx;
static int g_rtg_tried;
/* cybergraphics WriteLUTPixelArray for aa_ink on truecolour, opened only when a context gets AA_TC (font.antialias on). */
static struct Library* g_ink_cgx;
static int g_ink_tried;
static APTR tte_open_font(struct TagItem* tl) {
    return LP1(0x1E, APTR, TT_OpenFontA, struct TagItem*, tl, a0, , TTEngineBase);
}
static void tte_close_font(APTR font) {
    LP1NR(0x2A, TT_CloseFont, APTR, font, a0, , TTEngineBase);
}
static struct TTE_Pixmap* tte_pixmap(APTR font, const char* str, ULONG n) {
    struct TagItem none = {TAG_DONE, 0};
    return LP4(0x54, struct TTE_Pixmap*, TT_GetPixmapA, APTR, font, a1, APTR, (APTR)str, a2, ULONG, n, d0, struct TagItem*, &none, a0, , TTEngineBase);
}
static void tte_free_pixmap(struct TTE_Pixmap* pm) {
    LP1NR(0x5A, TT_FreePixmap, struct TTE_Pixmap*, pm, a0, , TTEngineBase);
}

/* One process wide font per px size, reference counted; closed when the last user cleans up. */
#define FONT_SLOTS 4
static struct {
    int px, refs;
    APTR font;
    int cap_top, cap_h, cap_aspect; /* the font's "H" ink rows in its fitted pixmap at cap_aspect, cap_h 0 = not measured yet (cap_box) */
} g_fonts[FONT_SLOTS];
static int g_missing_logged;

/* I625a3: the probe names may sit on an assign or volume that is missing (a host assign); dos.library would open a "Please insert
 * volume" requester. The probe loop runs with the process's pr_WindowPtr = -1 and restores it. Same pattern as I214
 * (src/core/amiga/dos_quiet.c); the package cannot include src/core, so it carries its own copy of the two small calls. */
struct font_probe {
    struct Screen* scr;
    int px;
};
static void* probe_quiet_begin(void* ctx) {
    struct Process* me = (struct Process*)FindTask(NULL);
    void* saved;
    (void)ctx;
    if (me == NULL || me->pr_Task.tc_Node.ln_Type != NT_PROCESS) {
        return (void*)-2L; /* not a DOS process: nothing to change, nothing to restore */
    }
    saved = me->pr_WindowPtr;
    me->pr_WindowPtr = (APTR)-1L;
    return saved;
}
static void probe_quiet_end(void* ctx, void* saved) {
    struct Process* me = (struct Process*)FindTask(NULL);
    (void)ctx;
    if (saved == (void*)-2L || me == NULL) {
        return;
    }
    me->pr_WindowPtr = saved;
}
static void* probe_open(void* ctx, const char* name) {
    const struct font_probe* fp = (const struct font_probe*)ctx;
    struct TagItem tl[4] = {{TTE_FontFile, (ULONG)name}, {TTE_FontSize, (ULONG)fp->px}, {TTE_Screen, (ULONG)fp->scr}, {TAG_DONE, 0}};
    return tte_open_font(tl);
}

static APTR font_get(struct Screen* scr, int px) {
    int i, free_slot = -1;
    for (i = 0; i < FONT_SLOTS; i++) {
        if (g_fonts[i].font != NULL && g_fonts[i].px == px) {
            g_fonts[i].refs++;
            return g_fonts[i].font;
        }
        if (g_fonts[i].font == NULL && free_slot < 0) {
            free_slot = i;
        }
    }
    if (TTEngineBase == NULL) {
        aa_trace("mcc: ttengine.library open begin");
        TTEngineBase = OpenLibrary((CONST_STRPTR) "ttengine.library", 6);
        aa_trace(TTEngineBase != NULL ? "mcc: ttengine.library open done (found)" : "mcc: ttengine.library open done (missing)");
    }
    if (TTEngineBase != NULL && free_slot >= 0) {
        struct font_probe fp;
        char tl_[64];
        static unsigned long n_probe;
        mui_fontprobe_ops ops;
        APTR f;
        fp.scr = scr;
        fp.px = px;
        ops.ctx = &fp;
        ops.quiet_begin = probe_quiet_begin;
        ops.quiet_end = probe_quiet_end;
        ops.open = probe_open;
        n_probe++;
        /* Every probe is one DOS Open per name; tracing each one cost about 8 ms a line on the rig, so only the first probe and every
         * 32nd are traced (the count in the line carries the rest). */
        if (n_probe == 1 || n_probe % 32 == 0) {
            probe_line(tl_, sizeof tl_, n_probe, px, "begin", NULL);
            aa_trace(tl_);
        }
        f = mui_fontprobe_open(&ops, mui_font_files());
        if (n_probe == 1 || n_probe % 32 == 0) {
            probe_line(tl_, sizeof tl_, n_probe, px, "done", f != NULL ? "opened" : "not found");
            aa_trace(tl_);
        }
        if (f != NULL) {
            g_fonts[free_slot].px = px;
            g_fonts[free_slot].refs = 1;
            g_fonts[free_slot].font = f;
            g_fonts[free_slot].cap_h = 0;
            return f;
        }
    }
    if (!g_missing_logged) {
        g_missing_logged = 1;
        aa_log("up-mcc: ttengine or Inter missing, plain text\n");
    }
    return NULL;
}

static void font_put(APTR font) {
    int i;
    for (i = 0; i < FONT_SLOTS; i++) {
        if (g_fonts[i].font == font && --g_fonts[i].refs <= 0) {
            tte_close_font(font);
            g_fonts[i].font = NULL;
        }
    }
}

static LONG obtain(struct ColorMap* cm, uint32_t rgb) {
    int prec[2], n = mui_theme_pen_precisions(prec, 2), i;
    LONG pen = -1;
    for (i = 0; i < n && pen < 0; i++) {
        struct TagItem tl[3] = {{OBP_Precision, (ULONG)(LONG)prec[i]}, {OBP_FailIfBad, (ULONG)(i + 1 < n)}, {TAG_DONE, 0}};
        pen = ObtainBestPenA(cm, ((rgb >> 16) & 0xFFu) * 0x01010101UL, ((rgb >> 8) & 0xFFu) * 0x01010101UL, (rgb & 0xFFu) * 0x01010101UL, tl);
    }
    return pen;
}

static LONG aa_pen(aa_ctx* c, uint32_t rgb);

/* Hover and selection must show on a full palette: the pen of SURFACE_PRESSED (hovered row of a popup list, selected row, hovered
 * or pressed button, numeric and dial face) must be a visible step away from the faces it is drawn on (SURFACE, SURFACE_RAISED,
 * SURFACE_HOVER). With no free pen ObtainBestPen gave them one nearest colour (rig 32, AGA 16 colours: 3e4254 for SURFACE_HOVER and
 * SURFACE_PRESSED, on another boot 3d4052 and 3e4254). Then take the nearest readable colour of the screen that is such a step away
 * (mui_theme_distinct_pen). */
static LONG aa_state_pen(aa_ctx* c, uint32_t rgb, LONG pen) {
    static const int rest[4] = {SEL_GUI_TOKEN_SURFACE, SEL_GUI_TOKEN_SURFACE_RAISED, SEL_GUI_TOKEN_SURFACE_HOVER, SEL_GUI_TOKEN_FIELD};
    uint32_t pal[256], avoid[4], near_rgb, text = c->tok[SEL_GUI_TOKEN_TEXT];
    ULONG v[3];
    LONG p;
    int n = c->cm->Count < 256 ? (int)c->cm->Count : 256, i, na = 0, pick;
    if (pen < 0 || pen >= n) {
        return pen;
    }
    /* The resting faces and the text take their pens first: a new pen changes the colour of its palette entry. Read before that, the
     * entry still held the colour of its last owner, and a Cancel of the prefs page gave PRESSED a purple pen. */
    for (i = 0; i < 4; i++) {
        if (c->tok[rest[i]] != rgb) { /* a token equal to rgb would recurse for ever */
            (void)aa_pen(c, c->tok[rest[i]]);
        }
    }
    if (text != rgb) {
        (void)aa_pen(c, text);
    }
    for (i = 0; i < n; i++) {
        GetRGB32(c->cm, (ULONG)i, 1, v);
        pal[i] = ((v[0] >> 8) & 0xFF0000u) | ((v[1] >> 16) & 0xFF00u) | (v[2] >> 24);
    }
    for (i = 0; i < 4; i++) {
        if (c->tok[rest[i]] != rgb && (p = aa_pen(c, c->tok[rest[i]])) >= 0 && p < n) {
            avoid[na++] = pal[p];
        }
    }
    if (text != rgb && (p = aa_pen(c, text)) >= 0 && p < n) {
        text = pal[p]; /* the colour the text really gets */
    }
    near_rgb = mui_theme_distinct_rgb(rgb, avoid, (uint32_t)na, text);
    if (near_rgb != rgb && (p = obtain(c->cm, near_rgb)) >= 0) {
        if (p < n) {
            GetRGB32(c->cm, (ULONG)p, 1, v);
            pal[p] = ((v[0] >> 8) & 0xFF0000u) | ((v[1] >> 16) & 0xFF00u) | (v[2] >> 24);
            if (mui_theme_readable(text, pal[p]) && mui_theme_distinct_pen(pal, (uint32_t)n, (int)p, rgb, avoid, (uint32_t)na, text) == (int)p) {
                ReleasePen(c->cm, (ULONG)pen);
                return p;
            }
        }
        ReleasePen(c->cm, (ULONG)p);
    }
    pick = mui_theme_distinct_pen(pal, (uint32_t)n, (int)pen, rgb, avoid, (uint32_t)na, text);
    if (pick < 0 || pal[pick] == pal[pen] || (p = obtain(c->cm, pal[pick])) < 0) {
        return pen; /* already apart, or no other readable colour: the pen the screen gave */
    }
    ReleasePen(c->cm, (ULONG)pen);
    return p;
}

/* 8 colours or fewer: a neutral token leaves the pen that shows the accent (mui_theme_neutral_pen). */
static LONG aa_neutral_pen(aa_ctx* c, uint32_t rgb, LONG pen) {
    static const int key[3] = {SEL_GUI_TOKEN_ACCENT, SEL_GUI_TOKEN_SURFACE, SEL_GUI_TOKEN_TEXT};
    uint32_t pal[8]; /* lowcol 1: 3 bits at most */
    ULONG v[3];
    LONG held[3], p;
    int i, n, pick, is_face = rgb == c->tok[SEL_GUI_TOKEN_SURFACE_HOVER];
    if ((!is_face && rgb != c->tok[SEL_GUI_TOKEN_TRACK] && rgb != c->tok[SEL_GUI_TOKEN_DIVIDER]) || rgb == c->tok[SEL_GUI_TOKEN_SURFACE_PRESSED]) {
        return pen;
    }
    for (i = 0; i < 3; i++) {
        if (rgb == c->tok[key[i]]) {
            return pen; /* a theme that gives a neutral token one of these colours means it */
        }
    }
    for (i = 0; i < 3; i++) {
        held[i] = obtain(c->cm, c->tok[key[i]]); /* not aa_pen: ACCENT may equal SURFACE_PRESSED, whose pen asks for this one */
    }
    n = 1 << (int)GetBitMapAttr(c->scr->RastPort.BitMap, BMA_DEPTH); /* the colour map may hold more entries than the screen shows */
    n = c->cm->Count < n ? (int)c->cm->Count : n;
    for (i = 0; i < n && i < 8; i++) {
        GetRGB32(c->cm, (ULONG)i, 1, v);
        pal[i] = ((v[0] >> 8) & 0xFF0000u) | ((v[1] >> 16) & 0xFF00u) | (v[2] >> 24);
    }
    pick = mui_theme_neutral_pen(pal, (uint32_t)i, (int)pen, rgb, (int)held[0], (int)held[1], (int)held[2], is_face);
    p = pick != (int)pen ? obtain(c->cm, pal[pick]) : -1;
    for (i = 0; i < 3; i++) {
        if (held[i] >= 0) {
            ReleasePen(c->cm, (ULONG)held[i]);
        }
    }
    if (p < 0) {
        return pen;
    }
    ReleasePen(c->cm, (ULONG)pen);
    return p;
}

static LONG aa_pen(aa_ctx* c, uint32_t rgb) {
    int i;
    LONG pen;
    for (i = 0; i < c->npens; i++) {
        if (c->pen_rgb[i] == rgb) {
            return c->pen[i];
        }
    }
    if (c->npens >= AA_MAX_PENS) {
        return -1;
    }
    pen = obtain(c->cm, rgb);
    if (!c->tc && rgb == c->tok[SEL_GUI_TOKEN_SURFACE_PRESSED]) {
        pen = aa_state_pen(c, rgb, pen); /* may add the resting faces to the table, so the slot is taken after it */
    } else if (c->lowcol == 1) {
        pen = aa_neutral_pen(c, rgb, pen);
    }
    if (c->npens >= AA_MAX_PENS) {
        if (pen >= 0) {
            ReleasePen(c->cm, (ULONG)pen);
        }
        return -1;
    }
    c->pen_rgb[c->npens] = rgb;
    c->pen[c->npens] = pen;
    return c->pen[c->npens++];
}

static aa_ctx* g_ctx_list;
#if defined(UP_CLASS_LIBRARY) || defined(UP_DRAW_LIBRARY)
#include <clib/alib_protos.h>
#include "map/up_store.h"
#endif
#ifdef UP_DRAW_LIBRARY
/* I1491a2: the copy inside up-mcc.library. Every class library's contexts live in this one list, so the list and the font cache are
 * one per system. Several application tasks call in, so the list is guarded by one semaphore; the registry is attached directly. */
#include <exec/semaphores.h>
#include <exec/memory.h>
#include <proto/exec.h>
static struct SignalSemaphore g_list_sem;
#define LIST_LOCK() ObtainSemaphore(&g_list_sem)
#define LIST_UNLOCK() ReleaseSemaphore(&g_list_sem)
#define REG_ATTACH(key, obj, app, hook) up_registry_attach((key), (obj), (app), (hook))
#define REG_DETACH(key) up_registry_detach((key))
void up_draw_init(void) {
    InitSemaphore(&g_list_sem);
}
#else
#define LIST_LOCK() ((void)0)
#define LIST_UNLOCK() ((void)0)
#define REG_ATTACH(key, obj, app, hook) up_store_attach((key), (obj), (app), (hook))
#define REG_DETACH(key) up_store_detach((key))
#endif
#if defined(UP_CLASS_LIBRARY) || defined(UP_DRAW_LIBRARY)
static ULONG retheme_hook_fn(struct Hook* hook, APTR app, ULONG* msg);
static struct Hook g_retheme_hook;
static void retheme_hook_init(void) {
    if (g_retheme_hook.h_Entry == NULL) {
        g_retheme_hook.h_Entry = (__typeof__(g_retheme_hook.h_Entry))(void (*)(void))HookEntry;
        g_retheme_hook.h_SubEntry = (__typeof__(g_retheme_hook.h_SubEntry))(void (*)(void))retheme_hook_fn;
    }
}
#endif

static void ctx_unlink(aa_ctx* c) {
    aa_ctx** p;
    LIST_LOCK();
    for (p = &g_ctx_list; *p != NULL; p = &(*p)->next) {
        if (*p == c) {
            *p = c->next;
            break;
        }
    }
    c->next = NULL;
    c->linked = 0;
    LIST_UNLOCK();
#if defined(UP_CLASS_LIBRARY) || defined(UP_DRAW_LIBRARY)
    (void)REG_DETACH(c);
#endif
}

/* I685w: the colour aa_erase fills: the role colour of the nearest UP-Panel above the object (design 5.2 item 2), else BACKGROUND.
 * Run 6: a plain MUI Group (a by-name panel's inner group) passes the Role OM_GET on to its children, so the answer came from a
 * nested card below and the text face was the child card's colour. A Role answer counts only when Self names the asked object. */
static uint32_t ctx_bg(const aa_ctx* c) {
    ULONG p = 0, role = 0, self = 0;
    Object* o = c->obj;
    int depth;
    for (depth = 0; depth < 12 && o != NULL; depth++) {
        p = 0;
        GetAttr(MUIA_Parent, o, &p);
        o = (Object*)p;
        self = 0;
        if (o != NULL && GetAttr(UPA_Panel_Self, o, &self) && (Object*)self == o && GetAttr(UPA_Panel_Role, o, &role)) {
            return mui_aa_parent_rgb(c->tok, (int)role);
        }
    }
    return mui_aa_parent_rgb(c->tok, -1);
}

/* The context's palette. Library build: OpenMUI 0x516 (MUICFG_Theme, per application; MUI 3.8 has no such item) names an Up Rough
 * theme: its tokens. No Up Rough theme and no user theme in the store (up_theme_user): the colour tokens come from the MUI pens of
 * this object, so the UP classes follow the MUI look. The static build keeps its own store tokens. */
#ifdef UP_DRAW_LIBRARY
/* Ledger 1786: per application. The OpenMUI theme comes from this object's own application (its ENVARC:MUI/<app>.prefs, else the
 * global prefs), so an app with its own saved prefs keeps its look and never recolours another app; the shared store holds only the
 * user theme. Needs the object connected to its application (MUIM_Setup, or a window added to one). */
const uint32_t* up_theme_obj_tokens(void* obj) {
    ULONG theme = 0;
    const uint32_t* t = NULL;
    if (obj != NULL && muiGlobalInfo((Object*)obj) != NULL &&
        DoMethod((Object*)obj, MUIM_GetConfigItem, 0x516UL, (ULONG)(uintptr_t)&theme) && theme != 0) {
        t = up_theme_follow_mui((const char*)(uintptr_t)theme);
    } else {
        (void)up_theme_follow_mui(NULL); /* the live ENV check still runs */
    }
    if (t != NULL) {
        return t;
    }
    return up_theme_user() ? mui_theme_tokens() : NULL;
}
#endif

static void ctx_tokens(aa_ctx* c) {
#ifdef UP_DRAW_LIBRARY
    ULONG v[3];
    int i, pen;
    const uint32_t* t = up_theme_obj_tokens(c->obj);
    memcpy(c->tok, t != NULL ? t : mui_theme_tokens(), sizeof c->tok);
    if (t != NULL || _pens(c->obj) == NULL) {
        return;
    }
    for (i = 0; i < SEL_GUI_TOKEN_COUNT; i++) {
        if ((pen = mui_aa_follow_pen(i)) < 0) {
            continue;
        }
        GetRGB32(c->cm, (ULONG)_pens(c->obj)[pen], 1, v);
        c->tok[i] = ((v[0] >> 8) & 0xFF0000u) | ((v[1] >> 16) & 0xFF00u) | (v[2] >> 24);
    }
    mui_aa_follow_faces(c->tok);
#else
    memcpy(c->tok, mui_theme_tokens(), sizeof c->tok);
#endif
}

/* aa_ink's screen hooks for one aa_text call: pens from the context's cache, colours from the screen's colour map. */
struct ink_bind {
    aa_ctx* c;
    struct RastPort* rp;
};
static ULONG ink_pen_rgb(void* u, UBYTE pen) {
    ULONG v[3];
    GetRGB32(((struct ink_bind*)u)->c->cm, pen, 1, v);
    return ((v[0] >> 8) & 0xFF0000UL) | ((v[1] >> 16) & 0xFF00UL) | (v[2] >> 24);
}
static long ink_dist(ULONG want, ULONG c) {
    pm_target t; /* as UP-Term amiga_render.c aa_dist */
    pm_aim(want, &t);
    return pm_dist(&t, c);
}

/* Can this pen screen show antialiased text? Takes the pens of the theme's text on its background and on its card face, then those of
 * the shades between them, counts the shades aa_ink would use (its accept rule, one pen per shade) and gives every pen back. */
static int shades_shown(aa_ctx* c, int depth) {
    static const int face[2] = {SEL_GUI_TOKEN_BACKGROUND, SEL_GUI_TOKEN_SURFACE};
    struct ink_bind b;
    struct ColorMap* cm = c->cm;
    const uint32_t* tok = c->tok;
    LONG held[3 + 2 * AA_INK_MAX_SHADES];
    uint32_t fg = tok[SEL_GUI_TOKEN_TEXT];
    int n = aa_ink_shades_for_depth(depth), nheld = 0, least = n, f, i, j;
    b.c = c;
    b.rp = NULL;
    held[nheld++] = obtain(cm, fg);
    held[nheld++] = obtain(cm, tok[face[0]]);
    held[nheld++] = obtain(cm, tok[face[1]]);
    for (f = 0; f < 2; f++) {
        uint32_t bg = tok[face[f]];
        int first = nheld, got = 0;
        for (i = 0; i < n; i++) {
            ULONG want = ce_mix(fg, bg, aa_ink_level(i + 1, n)), rgb;
            LONG pen = obtain(cm, want);
            held[nheld++] = pen;
            if (pen < 0) {
                continue;
            }
            rgb = ink_pen_rgb(&b, (UBYTE)pen);
            for (j = first; j < nheld - 1 && held[j] != pen; j++) {
            }
            got += j == nheld - 1 && aa_ink_shade_accept(ink_dist(want, rgb), ink_dist(want, fg), ink_dist(want, bg));
        }
        least = got < least ? got : least;
    }
    for (i = 0; i < nheld; i++) {
        if (held[i] >= 0) {
            ReleasePen(cm, (ULONG)held[i]);
        }
    }
    return mui_aa_shades_enough(depth, least, n);
}

/* The answer of shades_shown for one screen and one set of colours, kept while any object is set up on that screen: the objects of a
 * window take pens one after the other, and a fresh answer for each would mix two fonts in one window. */
static struct {
    struct Screen* scr; /* NULL = no answer held */
    uint32_t rgb[3];
    int ok;
} g_shades;

static int screen_antialias(aa_ctx* c, int depth) {
    uint32_t rgb[3];
    int ok = -1;
    if (depth <= 4 || depth >= 15) {
        return mui_aa_shades_enough(depth, 0, 1);
    }
    rgb[0] = c->tok[SEL_GUI_TOKEN_TEXT];
    rgb[1] = c->tok[SEL_GUI_TOKEN_BACKGROUND];
    rgb[2] = c->tok[SEL_GUI_TOKEN_SURFACE];
    LIST_LOCK();
    if (g_shades.scr == c->scr && memcmp(g_shades.rgb, rgb, sizeof rgb) == 0) {
        ok = g_shades.ok;
    }
    LIST_UNLOCK();
    if (ok < 0) {
        ok = shades_shown(c, depth);
        LIST_LOCK();
        g_shades.scr = c->scr;
        memcpy(g_shades.rgb, rgb, sizeof rgb);
        g_shades.ok = ok;
        LIST_UNLOCK();
        if (!ok) {
            aa_log("up-mcc: too few free pens for antialiased text, plain text\n");
        }
    }
    return ok;
}

void aa_setup(Object* obj, aa_ctx* c, const uint32_t* rgb, int n) {
    aa_ctx** p;
    int i, depth, shared = 0;
    if (c->linked) {
        ctx_unlink(c);
    }
    memset(c, 0, sizeof *c);
    c->obj = obj;
    c->scr = _screen(obj);
    LIST_LOCK();
    /* at the tail, children before parents: aa_retheme_all redraws in this order (as up_registry_each does) */
    for (p = &g_ctx_list; *p != NULL; p = &(*p)->next) {
        shared |= (*p)->scr == c->scr;
    }
    if (!shared && g_shades.scr == c->scr) {
        g_shades.scr = NULL; /* the first object on this screen: the pens, or the screen at this address, may be others by now */
    }
    c->next = NULL;
    *p = c;
    c->linked = 1;
    LIST_UNLOCK();
#if defined(UP_CLASS_LIBRARY) || defined(UP_DRAW_LIBRARY)
    /* I685n: a recolour started in another process (the prefs Save) reaches this object through the registry of up-mcc.library. */
    retheme_hook_init();
    (void)REG_ATTACH(c, obj, (void*)_app(obj), &g_retheme_hook);
#endif
    c->cm = c->scr->ViewPort.ColorMap;
    ctx_tokens(c);
    depth = (int)GetBitMapAttr(c->scr->RastPort.BitMap, BMA_DEPTH);
    /* I685e1: the screen's pixel shape from its DrawInfo (valid MUIM_Setup..MUIM_Cleanup, as this context); no display database call per object. */
    c->aspect_q8 = _dri(obj) != NULL ? up_pixel_aspect_q8((int)_dri(obj)->dri_Resolution.X, (int)_dri(obj)->dri_Resolution.Y) : 256;
    if (!g_rtg_tried && depth >= 15) { /* only truecolour drawing uses them; opening Picasso96 runs its 68020 code, a Guru on a 68000 */
        g_rtg_tried = 1;
        g_p96 = OpenLibrary((CONST_STRPTR) "Picasso96API.library", 0);
        if (g_p96 == NULL) {
            g_cgx = OpenLibrary((CONST_STRPTR) "cybergraphics.library", 41);
        }
    }
    c->tc = mui_aa_truecolour(depth, g_p96 != NULL, g_cgx != NULL);
    c->lowcol = mui_aa_lowcol(depth);
    c->bg_rgb = ctx_bg(c);
    {
        static int logged;
        if (!logged && (c->tc || depth >= 15)) {
            logged = 1;
            aa_log(c->tc ? (g_p96 != NULL ? "up-mcc: truecolour via Picasso96API\n" : "up-mcc: truecolour via cybergraphics\n")
                         : "up-mcc: no RTG library, pens on a truecolour screen\n");
        }
    }
    c->font_px = up_font_px(c->scr->Height, c->scr->Width);
    /* The one antialias gate: theme key font.antialias off (the default) means no TTF font, so AA_PLAIN, and every backend and class
     * measures and draws with the bitmap screen font. ctx_tokens above has resolved the theme (lazy load or MUI theme follow). A change
     * takes effect at the object's next MUIM_Setup (ctx_retheme keeps the backend).
     * Owner 2026-12-19: also no TTF on a screen that cannot show the shades (16 colours or fewer, or too few free pens): without
     * them the letters got hard edges in the text colour, worse than the bitmap font. */
    /* Owner 2026-12-14: AA on keeps the AA off layout. c->font_px stays the layout tier and every measure reads the bitmap font; the TTF
     * is sized to fit that font's rows (up_aa_ttf_px, tall pixels too, so 640x256 gets AA) and aa_plain_font refits it to a tone font. */
    c->font = mui_font_antialias() && screen_antialias(c, depth) ? font_get(c->scr, up_aa_ttf_px((int)_font(obj)->tf_YSize, c->aspect_q8)) : NULL;
    if (c->font == NULL) {
        c->backend = AA_PLAIN;
    } else if (depth >= 15) {
        c->backend = AA_TC;
        c->kind = MUI_AA_RAMP_TC;
        if (c->tc && !g_ink_tried) {
            g_ink_tried = 1;
            g_ink_cgx = OpenLibrary((CONST_STRPTR) "cybergraphics.library", 41);
        }
    } else {
        c->backend = AA_PAL;
        c->kind = MUI_AA_RAMP_RTG;
    }
    for (i = 0; i < n && !c->tc; i++) {
        aa_pen(c, rgb[i]);
    }
}

void aa_set_font_px(aa_ctx* c, int px) {
    /* Kept for ABI 2 (UP_DrawFont). It grew the TTF and font_px, so AA on laid text out larger than AA off; the tone size now comes
     * from aa_plain_font on every backend and the TTF follows that bitmap font. */
    (void)c, (void)px;
}

/* The TTF re-opened at the size that fits the bitmap font this context measures with; the old one kept when the open fails. */
static void ttf_refit(aa_ctx* c, Object* obj) {
    APTR f;
    if (c->font == NULL) {
        return;
    }
    f = font_get(c->scr, up_aa_ttf_px((int)aa_plain_textfont(c, obj)->tf_YSize, c->aspect_q8));
    if (f != NULL) {
        font_put(c->font);
        c->font = f;
    }
}

void aa_plain_font(aa_ctx* c, Object* obj, int px, int bold) {
    up_screen_font_t sf;
    struct TextAttr ta;
    struct TextFont* f;
    if (px <= 0) {
        return;
    }
    c->plain_bold = bold; /* every backend: the bitmap tone font is what lays the text out, the TTF only draws inside it */
    if (!up_screen_font(px, &sf) || sf.ysize <= (int)_font(obj)->tf_YSize) {
        return; /* no larger stock size than the MUI font: keep it */
    }
    if (DiskfontBase == NULL) {
        DiskfontBase = OpenLibrary((CONST_STRPTR) "diskfont.library", 36);
    }
    if (DiskfontBase == NULL) {
        return;
    }
    /* I1349: the tone font is the MUI font's own family (bold for title and heading) when that family has the size as a drawn font */
    ta.ta_Name = (STRPTR)_font(obj)->tf_Message.mn_Node.ln_Name;
    if (ta.ta_Name == NULL) {
        return;
    }
    ta.ta_YSize = (UWORD)sf.ysize;
    ta.ta_Style = FS_NORMAL;
    ta.ta_Flags = 0;
    f = OpenDiskFont(&ta);
    if (f != NULL && !(f->tf_Flags & FPF_DESIGNED) && (_font(obj)->tf_Flags & FPF_DESIGNED)) {
        /* The family has no such size (topaz stops at 11), so diskfont stretched a smaller one: doubled rows, fused letters. The stock
         * helvetica has every size of the table. An outline family is never FPF_DESIGNED, in either size, and stays. */
        CloseFont(f);
        f = NULL;
        if (mui_aa_tone_font_fits(c->aspect_q8, 0, 0, 0)) {
            ta.ta_Name = (STRPTR)sf.name;
            f = OpenDiskFont(&ta);
        }
        if (f != NULL && !(f->tf_Flags & FPF_DESIGNED)) {
            CloseFont(f); /* no real one either: the MUI font stays, bold */
            f = NULL;
        }
    } else if (f != NULL && !mui_aa_tone_font_fits(c->aspect_q8, 1, (int)_font(obj)->tf_XSize, (int)f->tf_XSize)) {
        CloseFont(f); /* taller but no wider, on pixels that are tall already: the MUI font stays, bold */
        f = NULL;
    }
    if (f != NULL) {
        if (c->plain != NULL) {
            CloseFont(c->plain);
        }
        c->plain = f;
        aa_log("up-mcc: plain tone font opened\n");
        ttf_refit(c, obj);
    }
}

struct TextFont* aa_plain_textfont(const aa_ctx* c, Object* obj) {
    return c->plain != NULL ? c->plain : _font(obj);
}

int aa_live(Object* obj) {
    return obj != NULL && muiRenderInfo(obj) != NULL && _win(obj) != NULL;
}

void aa_cleanup(aa_ctx* c) {
    int i;
    if (c->linked) {
        ctx_unlink(c);
    }
    if (c->cm != NULL) {
        for (i = 0; i < c->npens; i++) {
            if (c->pen[i] >= 0) {
                ReleasePen(c->cm, c->pen[i]);
            }
        }
    }
    c->npens = 0;
    c->cm = NULL;
    if (c->plain != NULL) {
        CloseFont(c->plain);
        c->plain = NULL;
    }
    if (c->font != NULL) {
        font_put(c->font);
        c->font = NULL;
    }
}

/* The stock String gadget draws through pens even on a truecolour screen, so its background needs a real pen. */
LONG aa_nearest_pen(aa_ctx* c, uint32_t rgb) {
    return aa_pen(c, rgb);
}

void aa_hold(aa_ctx* c, uint32_t rgb) {
    if (!c->tc) {
        (void)aa_pen(c, rgb);
    }
}

/* I685w: the three thin bindings of the mui_aa_paint_ops seam. The shapes themselves live in map/mui_aa_paint.c (host tested). */
struct paint_bind {
    aa_ctx* c;
    struct RastPort* rp;
};

static void bind_rect_rgb(void* ctx, int x0, int y0, int x1, int y1, uint32_t rgb) {
    struct paint_bind* b = (struct paint_bind*)ctx;
    if (g_p96 != NULL) {
        aa_p96_rect_fill(g_p96, b->rp, x0, y0, x1, y1, rgb & 0xFFFFFFu);
    } else {
        aa_cgx_fill_pixel_array(g_cgx, b->rp, x0, y0, x1 - x0 + 1, y1 - y0 + 1, rgb & 0xFFFFFFu);
    }
}

static void bind_rect_pen(void* ctx, int x0, int y0, int x1, int y1, long pen) {
    struct paint_bind* b = (struct paint_bind*)ctx;
    SetAPen(b->rp, (ULONG)pen);
    RectFill(b->rp, x0, y0, x1, y1);
}

static long bind_pen(void* ctx, uint32_t rgb) {
    return (long)aa_pen(((struct paint_bind*)ctx)->c, rgb);
}

static void bind_init(mui_aa_paint_ops* ops, struct paint_bind* b, aa_ctx* c, struct RastPort* rp) {
    b->c = c;
    b->rp = rp;
    ops->ctx = b;
    ops->tc = c->tc;
    ops->aspect_q8 = c->aspect_q8;
    ops->rect_rgb = bind_rect_rgb;
    ops->rect_pen = bind_rect_pen;
    ops->pen = bind_pen;
}

void aa_rect(aa_ctx* c, struct RastPort* rp, int x0, int y0, int x1, int y1, uint32_t rgb) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_rect(&ops, x0, y0, x1, y1, rgb);
}

void aa_round_fill(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_round_fill(&ops, x, y, w, h, radius, rgb);
}

void aa_round_fill_hole(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb, int hx, int hy, int hw, int hh) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_round_fill_hole(&ops, x, y, w, h, radius, rgb, hx, hy, hw, hh);
}

void aa_round_fill_holes(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb, const int* holes, int n) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_round_fill_holes(&ops, x, y, w, h, radius, rgb, holes, n);
}

void aa_round_corners(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_round_corners(&ops, x, y, w, h, radius, rgb);
}

void aa_round_frame(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_round_frame(&ops, x, y, w, h, radius, rgb);
}

void aa_low_outline(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius) {
    if (c->lowcol == 1) { /* I1349: 4 colours collapse background, card and field fill to one pen; the muted text colour draws the edge */
        aa_round_frame(c, rp, x, y, w, h, radius, c->tok[SEL_GUI_TOKEN_TEXT_MUTED]);
    }
}

void aa_panel_edge(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t face) {
    struct ink_bind b;
    uint32_t pal[256];
    LONG pen;
    int i, n;
    if (c->lowcol == 1) {
        aa_low_outline(c, rp, x, y, w, h, radius);
        return;
    }
    if (c->lowcol == 0) { /* 15 bits or more */
        aa_round_frame(c, rp, x, y, w, h, radius, mui_theme_edge_rgb(face));
        return;
    }
    b.c = c;
    b.rp = rp;
    pen = aa_pen(c, face); /* before the palette is read: a new pen changes the colour of its entry */
    n = 1 << (int)GetBitMapAttr(c->scr->RastPort.BitMap, BMA_DEPTH); /* the colour map may hold more entries than the screen shows */
    n = c->cm->Count < n ? (int)c->cm->Count : n;
    for (i = 0; i < n; i++) {
        pal[i] = ink_pen_rgb(&b, (UBYTE)i);
    }
    i = mui_theme_edge_pen(pal, (uint32_t)n, pen >= 0 && pen < n ? pal[pen] : face);
    if (i >= 0) {
        aa_round_frame(c, rp, x, y, w, h, radius, pal[i]);
    }
}

void aa_runs(aa_ctx* c, struct RastPort* rp, int x, int y, const unsigned char* slot, int n, const uint32_t* slot_rgb) {
    mui_aa_paint_ops ops;
    struct paint_bind b;
    bind_init(&ops, &b, c, rp);
    mui_aa_paint_runs(&ops, x, y, slot, n, slot_rgb);
}

void aa_erase(aa_ctx* c, Object* obj, int x, int y, int w, int h) {
    if (c->tc) {
        struct RastPort* rp = _rp(obj);
        if (rp != NULL) {
            aa_rect(c, rp, x, y, x + w - 1, y + h - 1, c->bg_rgb);
        }
        return;
    }
    DoMethod(obj, MUIM_DrawBackground, x, y, w, h, x, y, 0);
}

/* I685w: plain (no ttengine) text on a truecolour screen. Text() draws into a one plane scratch bitmap; each run of set bits goes out
 * as one aa_rect in fg. The glyphs are the screen font, one bit coverage, exact token colour. The bitmap lives for this call only. */
static void plain_text_tc(aa_ctx* c, Object* obj, struct RastPort* rp, int x, int y, const char* str, uint32_t fg) {
    struct TextFont* f = aa_plain_textfont(c, obj);
    struct RastPort tmp;
    struct BitMap* bm;
    int len = (int)strlen(str), tw, th, row;
    InitRastPort(&tmp);
    SetFont(&tmp, f);
    if (c->plain_bold) {
        SetSoftStyle(&tmp, FSF_BOLD, AskSoftStyle(&tmp));
    }
    tw = (int)TextLength(&tmp, (CONST_STRPTR)str, (ULONG)len) + (c->plain_bold ? 1 : 0);
    th = (int)f->tf_YSize;
    if (tw <= 0 || th <= 0) {
        return;
    }
    bm = AllocBitMap((ULONG)tw, (ULONG)th, 1, BMF_CLEAR, NULL);
    if (bm == NULL) {
        return;
    }
    tmp.BitMap = bm;
    SetAPen(&tmp, 1);
    SetDrMd(&tmp, JAM1);
    Move(&tmp, 0, f->tf_Baseline);
    Text(&tmp, (CONST_STRPTR)str, (ULONG)len);
    WaitBlit();
    for (row = 0; row < th; row++) {
        const UBYTE* bits = (const UBYTE*)bm->Planes[0] + (size_t)row * bm->BytesPerRow;
        int px;
        for (px = 0; px < tw;) {
            int run;
            if (!(bits[px >> 3] & (0x80u >> (px & 7)))) {
                px++;
                continue;
            }
            run = px + 1;
            while (run < tw && (bits[run >> 3] & (0x80u >> (run & 7)))) {
                run++;
            }
            aa_rect(c, rp, x + px, y + row, x + run - 1, y + row, fg);
            px = run;
        }
    }
    FreeBitMap(bm);
}

/* Layout measures read the bitmap font on every backend (owner 2026-12-14: AA on = AA off layout); the TTF draws inside these boxes. */
int aa_text_width(aa_ctx* c, Object* obj, const char* str) {
    struct RastPort tmp;
    InitRastPort(&tmp);
    SetFont(&tmp, aa_plain_textfont(c, obj));
    if (c->plain_bold) {
        SetSoftStyle(&tmp, FSF_BOLD, AskSoftStyle(&tmp));
    }
    return (int)TextLength(&tmp, (CONST_STRPTR)str, (ULONG)strlen(str)) + (c->plain_bold ? 1 : 0);
}

int aa_text_height(aa_ctx* c, Object* obj) {
    return (int)aa_plain_textfont(c, obj)->tf_YSize;
}

/* The TTF coverage of str fitted into a max_w x max_h box (rows squashed on tall pixels, columns when it is too wide, up_aa_fit_pixmap). AllocVec'd: FreeVec. */
static UBYTE* ttf_fit(aa_ctx* c, const char* str, int len, int max_w, int max_h, int* w, int* h) {
    struct TTE_Pixmap* pm = tte_pixmap(c->font, str, (ULONG)len);
    UBYTE* out = pm != NULL && pm->width > 0 && pm->height > 0 ? (UBYTE*)AllocVec(pm->width * pm->height, MEMF_ANY) : NULL;
    if (out != NULL) {
        up_aa_fit_pixmap(pm->data, (int)pm->width, (int)pm->height, c->aspect_q8, max_w, max_h, out, w, h);
    }
    if (pm != NULL) {
        tte_free_pixmap(pm);
    }
    return out;
}

/* The TTF's cap ink: first row and height of an "H" in its pixmap at half coverage, measured once per font slot. */
static int cap_box(aa_ctx* c, int* top) {
    int i, slot = -1, py, px, t = -1, b = -1, pw = 0, ph = 0;
    UBYTE* pm;
    for (i = 0; i < FONT_SLOTS; i++) {
        if (g_fonts[i].font == c->font) {
            slot = i;
            if (g_fonts[i].cap_h > 0 && g_fonts[i].cap_aspect == c->aspect_q8) {
                *top = g_fonts[i].cap_top;
                return g_fonts[i].cap_h;
            }
        }
    }
    pm = ttf_fit(c, "H", 1, 0x7FFF, 0x7FFF, &pw, &ph);
    for (py = 0; pm != NULL && py < ph; py++) {
        for (px = 0; px < pw; px++) {
            if (pm[(size_t)py * pw + px] >= 128) {
                t = t < 0 ? py : t;
                b = py;
                break;
            }
        }
    }
    if (pm != NULL) {
        FreeVec(pm);
    }
    if (t < 0) {
        *top = 0;
        return 0;
    }
    if (slot >= 0) {
        g_fonts[slot].cap_top = t;
        g_fonts[slot].cap_h = b - t + 1;
        g_fonts[slot].cap_aspect = c->aspect_q8;
    }
    *top = t;
    return b - t + 1;
}

/* Rows to move a caption down so its cap ink (cap top to baseline), not the whole aa_text_height box, sits in the middle of the
 * box: every caller centres that box in its face, and the box carries the descender room (and on the TTF the 1.25 line factor)
 * under the baseline, which drew captions high (rig 3, 800x600 TC, UP-Button "Back": 4 rows over the ink, 9 under it on a
 * 24 row face). asc is the TTF baseline row under y (TTE_FontAscender), -1 = the pixmap paths, whose ink rows are cap_box's own. */
static int plain_cap_dy(aa_ctx* c, Object* obj) {
    struct TextFont* f = aa_plain_textfont(c, obj);
    return ((int)f->tf_YSize - (int)f->tf_Baseline - 1) / 2; /* caps fill rows 0..tf_Baseline of a bitmap font */
}
static int cap_dy(aa_ctx* c, Object* obj, int asc) {
    int top, h;
    if (c->backend == AA_PLAIN) {
        return plain_cap_dy(c, obj);
    }
    h = cap_box(c, &top);
    if (h <= 0) {
        return 0;
    }
    return (aa_text_height(c, obj) - h) / 2 - (asc >= 0 ? asc - h : top);
}

static ULONG ink_truecolor(void* u, ULONG rgb) {
    (void)u;
    return rgb; /* never asked: truecolour is only passed with cybergraphics, which takes the LUT path */
}
static UBYTE ink_nearest_pen(void* u, ULONG rgb) {
    struct ink_bind* b = (struct ink_bind*)u;
    LONG pen = aa_pen(b->c, rgb);
    if (pen < 0) { /* the pen cache is full: the nearest colour the screen has, nothing allocated */
        pen = FindColor(b->c->cm, ((rgb >> 16) & 0xFF) * 0x01010101UL, ((rgb >> 8) & 0xFF) * 0x01010101UL, (rgb & 0xFF) * 0x01010101UL, -1);
    }
    return (UBYTE)pen;
}
static void ink_set_pen(void* u, ULONG ink) {
    SetAPen(((struct ink_bind*)u)->rp, (LONG)ink);
}
static void ink_fill(void* u, WORD x0, WORD y0, WORD x1, WORD y1, ULONG ink) {
    (void)u, (void)x0, (void)y0, (void)x1, (void)y1, (void)ink; /* the text lies on the background the class already drew */
}

/* One line in the bitmap font at the row a class gave aa_text, in a pen. */
static void plain_text(aa_ctx* c, Object* obj, struct RastPort* rp, int x, int y, const char* str, LONG pen) {
    struct TextFont* tf = aa_plain_textfont(c, obj);
    SetFont(rp, tf);
    SetSoftStyle(rp, c->plain_bold ? FSF_BOLD : FS_NORMAL, AskSoftStyle(rp));
    SetAPen(rp, pen);
    SetDrMd(rp, JAM1);
    Move(rp, x, y + plain_cap_dy(c, obj) + tf->tf_Baseline);
    Text(rp, (CONST_STRPTR)str, (ULONG)strlen(str));
}

void aa_text(aa_ctx* c, Object* obj, struct RastPort* rp, int x, int y, const char* str, uint32_t fg, uint32_t bg) {
    int centre = (fg & AA_TEXT_CENTRE) != 0;
    fg &= 0xFFFFFFu;
    if (c->backend == AA_PLAIN && c->tc) {
        plain_text_tc(c, obj, rp, x, y + plain_cap_dy(c, obj), str, fg);
        return;
    }
    if (!mui_theme_text_uses_token(c->backend == AA_TC, c->backend == AA_PLAIN, fg, bg)) {
        /* an unreadable theme pair on an antialiased pen screen takes the MUI text pen; the layout is the bitmap font's on every backend */
        plain_text(c, obj, rp, x, y, str, c->backend != AA_PLAIN ? (LONG)_dri(obj)->dri_Pens[TEXTPEN] : aa_pen(c, fg));
        return;
    }
    {
        /* font.antialias on: the ttengine coverage composited by aa_ink. Truecolour with cybergraphics: one WriteLUTPixelArray of
         * fg over bg (the whole box, coverage 0 in bg). Otherwise pens: one BltTemplate per shade the screen shows closer than fg and bg,
         * the background left as it is. The aa_ink is per call, so aa_ctx keeps its ABI 2 size and tasks share nothing. */
        int pw = 0, ph = 0, shaded; /* drawn inside the bitmap layout box: a wider TTF string is squeezed into it, a taller one cropped */
        int tw = aa_text_width(c, obj, str);
        UBYTE* pm = ttf_fit(c, str, (int)strlen(str), tw, aa_text_height(c, obj), &pw, &ph);
        struct ink_bind b;
        aa_ink_ops ops;
        aa_ink a;
        struct Library* cgx = c->backend == AA_TC && c->tc ? g_ink_cgx : NULL;
        ULONG drmd = GetDrMd(rp), fg_pen = 0;
        if (pm == NULL) {
            return;
        }
        b.c = c;
        b.rp = rp;
        ops.u = &b;
        ops.truecolor_ink = ink_truecolor;
        ops.nearest_pen = ink_nearest_pen;
        ops.pen_rgb = ink_pen_rgb;
        ops.dist = ink_dist;
        ops.set_pen = ink_set_pen;
        ops.fill = ink_fill;
        aa_ink_init(&a, &ops);
        aa_ink_set_depth(&a, (int)GetBitMapAttr(rp->BitMap, BMA_DEPTH));
        if (cgx == NULL) {
            fg_pen = ink_nearest_pen(&b, fg);
        }
        shaded = aa_ink_draw(&a, rp, cgx, cgx != NULL, (WORD)(centre ? x + (tw - pw) / 2 : x), (WORD)(y + cap_dy(c, obj, -1)), pm, (WORD)pw, (WORD)ph, fg_pen, fg, 0, bg);
        aa_ink_free(&a);
        if (!shaded) { /* no pen near any shade of this pair: the bitmap font, not the TTF with hard edges */
            plain_text(c, obj, rp, x, y, str, (LONG)fg_pen);
        }
        SetDrMd(rp, drmd);
        FreeVec(pm);
    }
}

void aa_free(void) {
    if (TTEngineBase != NULL) {
        CloseLibrary(TTEngineBase);
        TTEngineBase = NULL;
    }
    if (g_p96 != NULL) {
        CloseLibrary(g_p96);
        g_p96 = NULL;
    }
    if (g_ink_cgx != NULL) {
        CloseLibrary(g_ink_cgx);
        g_ink_cgx = NULL;
    }
    g_ink_tried = 0;
    if (g_cgx != NULL) {
        CloseLibrary(g_cgx);
        g_cgx = NULL;
    }
    g_rtg_tried = 0;
}

static void ctx_release_pens(aa_ctx* c) {
    int i;
    if (c->cm != NULL) {
        for (i = 0; i < c->npens; i++) {
            if (c->pen[i] >= 0) {
                ReleasePen(c->cm, c->pen[i]);
            }
        }
    }
    c->npens = 0;
}

/* A recolour reaches the objects of a program one by one. On a screen with few free pens the first ones then found the pens still
 * held by the others in the old colours, and Cancel brought the theme back in other greys. So the first one releases the old pens of
 * all objects of its program. The others hold none when their turn comes, so the list is walked once per recolour. Called with the
 * list locked (retheme_hook_fn); other programs release theirs on their own task. */
static void ctx_release_app_pens(const aa_ctx* c) {
    aa_ctx* o;
    for (o = g_ctx_list; o != NULL; o = o->next) {
        if (o != c && o->npens > 0 && o->cm == c->cm && _app(o->obj) == _app(c->obj) && memcmp(o->tok, c->tok, sizeof o->tok) != 0) {
            ctx_release_pens(o);
        }
    }
}

static void ctx_retheme(aa_ctx* c) {
    int had = c->npens;
    ctx_release_pens(c);
    ctx_tokens(c);
    if (had > 0) {
        ctx_release_app_pens(c);
    }
    c->bg_rgb = ctx_bg(c);
    if (aa_live(c->obj)) {
        /* the faces MUI paints (MUIA_Background of UP-Panel, UP-Title, the window root) belong to the classes; others ignore the method */
        DoMethod(_app(c->obj), UPM_Theme_Face);
        DoMethod(_win(c->obj), UPM_Theme_Face);
        DoMethod(c->obj, UPM_Theme_Face);
        aa_redraw(c->obj, MADF_DRAWOBJECT);
    }
}

uint32_t aa_retheme_all(void) {
    aa_ctx* c;
    uint32_t n = 0;
    aatip_drop(NULL); /* I731: an open tip holds pens of the old palette */
#ifdef UP_DRAW_LIBRARY
    (void)c; /* every context here belongs to an object of some application: the registry push redraws it on its own task */
#else
    for (c = g_ctx_list; c != NULL; c = c->next) {
        ctx_retheme(c);
        n++;
    }
#endif
    return n;
}

#if defined(UP_CLASS_LIBRARY) || defined(UP_DRAW_LIBRARY)
/* I685n: runs on the application's task (MUIM_Application_PushMethod + MUIM_CallHook from up-mcc.library). msg[0] is the key given to
 * UP_ThemeAttach, the context. The method may arrive after the object left the window, so the context is looked up in this
 * library's own list first; a gone context is ignored. */
static ULONG retheme_hook_fn(struct Hook* hook, APTR app, ULONG* msg) {
    aa_ctx* c;
    (void)hook;
    (void)app;
    aatip_drop(NULL);
    LIST_LOCK();
    for (c = g_ctx_list; c != NULL; c = c->next) {
        if ((ULONG)(uintptr_t)c == msg[0]) {
            ctx_retheme(c);
            break;
        }
    }
    LIST_UNLOCK();
    return 0;
}

#endif
