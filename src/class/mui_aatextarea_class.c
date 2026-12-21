/* UP-TextArea: the TextEditor.mcc replacement. Area subclass; the look is UP-Field's (face, outline, placeholder, tooltip from
 * map/mui_aa.c and mui_aatip.c). The document (text plus one attribute word per byte, undo, search, import / export hooks,
 * keybindings, ARexx) is map/te_core.c; wrapping and caret maths is mui_text_lines.c (mtl_*). This file is glue between those, the
 * aa_* draw calls and the MUI events. Keys: RAWKEY codes go through the te_core keybinding table, then the character they map to
 * (aaedit_map_key) as code + 500; VANILLAKEY codes only come when another object asks for them. Selection is anchor..caret (empty when
 * equal); the clipboard is clipboard.device unit 0 holding FORM FTXT (mui_aaedit.c). Every MUIA/MUIM TextEditor id is handled:
 * see the shortcut lines in include/mcc/up.h for what is plain where TextEditor does more. */
#include "mui_aatextarea_class.h"
#include "mui_aa_class.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <devices/inputevent.h>
#include <dos/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <intuition/intuition.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "map/mui_aa.h"
#include "map/te_core.h"
#include "mui_aa_draw.h"
#include "mui_aatip.h"
#include "mui_aaedit.h"
#include "mui_text_lines.h"

extern struct Library* MUIMasterBase;

#define TA_WHEEL_UP 0x7A /* as aalist */
#define TA_WHEEL_DOWN 0x7B
#define TA_WHEEL_STEP 3
#define TA_WHEEL_LEFT 0x7C /* NM_WHEEL_LEFT / RIGHT: scroll a NoWrap text sideways */
#define TA_WHEEL_RIGHT 0x7D
#define TA_SHIFT (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)
#define TA_CMD (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)
#define TA_IS_HOOK(v) ((v) >= 16) /* below 16 a MUIV_TextEditor_ImportHook / ExportHook builtin, else a struct Hook pointer */

/* the values the class announces with notifications, in ta_values order; OM_GET reads the same table */
static const ULONG ta_note_tags[] = {MUIA_TextEditor_CursorX, MUIA_TextEditor_CursorY, MUIA_TextEditor_CursorIndex, MUIA_TextEditor_UndoAvailable,
                                     MUIA_TextEditor_RedoAvailable, MUIA_TextEditor_AreaMarked, MUIA_TextEditor_StyleBold, MUIA_TextEditor_StyleItalic,
                                     MUIA_TextEditor_StyleUnderline, MUIA_TextEditor_Pen, MUIA_TextEditor_Flow, MUIA_TextEditor_Separator,
                                     MUIA_TextEditor_Prop_Entries, MUIA_TextEditor_Prop_Visible, MUIA_TextEditor_Prop_First, MUIA_TextEditor_HasChanged};
#define TA_NOTES ((int)(sizeof ta_note_tags / sizeof ta_note_tags[0]))

typedef struct ta_data {
    te_doc doc;
    int pref_x, top;
    int arrived;  /* became the active object; cleared by the next input event (aaedit_is_tab) */
    int dragging; /* left button held after a click inside: 1 mouse moves extend the selection, 2 they drag the scroll bar thumb, 3 the HorizontalSlider thumb */
    int sb_grab;  /* thumb drag: pointer offset below the thumb top */
    int clicks, click_off; /* as UP-Field: quick clicks on one spot (1 caret, 2 word, 3 line) and the text offset of the last one */
    ULONG click_s, click_us;
    int sbw; /* width of the UP-Scroller bar the class draws on its right (aa_bar); 0 with an external MUIA_TextEditor_Slider */
    MtlLine* lines;
    int nlines, line_cap, wrap_w;
    int left;   /* NoWrap: pixels the text is scrolled to the left */
    char* sbuf; /* NUL-terminated copy of a text range for aa_text, grown to the longest one (ta_cstr) */
    int scap;
    int dirty;  /* text changed: wrap again */
    int reveal; /* caret moved: the next draw scrolls it into view (the wheel does not set it) */
    const char* placeholder;
    const char* inactive; /* MUIA_TextEditor_InactiveContents: shown muted while the editor is empty and another object is active */
    mui_aa_field_t m;
    aa_ctx aa;
    int shown; /* MUIM_Show seen, MUIM_Hide not yet (AA_SHOWN_CASES); outside aa_ctx, whose ABI 2 layout is frozen */
    struct MUI_EventHandlerNode ehn;
    aatip_slot tip;
    int error;    /* UPA_TextArea_Error: ERROR outline until the next edit */
    int own_font; /* MUIA_Font or FixedFont given at OM_NEW: the text draws in that bitmap font (the PLAIN backend), not the TTF */
    int readonly, changed, quiet, quiet_draw, notifying;
    int wrapmode, wrapborder, wrapwords, importwrap, exportwrap, globalflow;
    ULONG importhook, exporthook; /* a builtin (TE_IMPORT_* / TE_EXPORT_*) or a struct Hook pointer */
    int numlock, typespell, autoclip, pastestyles, pastecolors, multiquote, rgbmode, activeonclick, invgroup, freehoriz, freevert;
    int rows, cols, contents_changed, meta_changed, hslider;
    const te_key* keys;  /* MUIA_TextEditor_KeyBindings: replaces the default table */
    const te_key* extra; /* MUIM_TextEditor_AddKeyBindings: searched first */
    const char* keywords;
    char matched[64];
    char* lookup_cmd;
    char* suggest_cmd;
    char suggest_word[64];
    int suggest_lo, suggest_hi, suggest_n;
    struct Hook* dblhook;
    ULONG* colormap;
    Object* slider;
    Object* keyupfocus;
    struct Rectangle crect; /* MUIA_TextEditor_CursorPosition */
    ULONG note[TA_NOTES];
} ta_data;

typedef struct ta_geom {
    int x, y, w, lh, vis; /* text origin, text width, line height, whole lines that fit */
    int bx, bh;           /* scroll bar left edge and height (its top is y) */
    int hy;               /* NoWrap HorizontalSlider top (x and width those of the text, height sbw); 0 when none */
} ta_geom;

typedef struct ta_fit {
    ta_data* d;
    Object* obj;
} ta_fit;

static struct MUI_CustomClass* g_textarea_class;

/* s..s+len NUL-terminated in d->sbuf, which grows to fit; the next call reuses it. Out of memory the copy is cut to the old size. */
static const char* ta_cstr(ta_data* d, const char* s, int len) {
    if (len + 1 > d->scap) {
        char* nb = (char*)AllocVec((ULONG)len + 65, MEMF_ANY);
        if (nb != NULL) {
            FreeVec(d->sbuf);
            d->sbuf = nb;
            d->scap = len + 65;
        } else if (d->sbuf == NULL) {
            return "";
        } else {
            len = d->scap - 1;
        }
    }
    memcpy(d->sbuf, s, (size_t)len);
    d->sbuf[len] = '\0';
    return d->sbuf;
}

/* MtlMeasure / mui_aa_width_fn: ink width of the first len bytes in the gadget's font. Bytes of the text that are bold add one
 * pixel each: bold is the glyph smeared one pixel right, as graphics.library FSF_BOLD widens a bitmap font. */
static int ta_width(void* ctx, const char* s, int len) {
    ta_fit* f = (ta_fit*)ctx;
    ta_data* d = f->d;
    int w = aa_text_width(&d->aa, f->obj, ta_cstr(d, s, len));
    if (s >= d->doc.text && s < d->doc.text + d->doc.len) {
        w += te_count_attr(&d->doc, (int)(s - d->doc.text), len, TE_BOLD);
    }
    return w;
}

static int ta_focus(Object* obj) {
    ULONG act = 0;
    if (!aa_live(obj)) {
        return 0;
    }
    GetAttr(MUIA_Window_ActiveObject, _win(obj), &act);
    return (Object*)act == obj;
}

static void ta_redraw(Object* obj) {
    if (aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
}

static void ta_geom_of(Object* obj, ta_data* d, ta_geom* g) {
    int inner;
    g->x = _mleft(obj) + d->m.pad_x;
    g->y = _mtop(obj) + d->m.pad_y + d->m.outline;
    g->w = _mwidth(obj) - 2 * d->m.pad_x - d->sbw; /* the bar strip is always reserved, so the wrap width never flips (as UP-List keeps its bar) */
    g->bx = g->x + g->w + d->m.pad_x / 2;
    g->lh = aa_text_height(&d->aa, obj);
    inner = _mheight(obj) - 2 * (d->m.pad_y + d->m.outline);
    g->hy = 0;
    if (d->hslider && d->sbw > 0 && d->wrapmode == MUIV_TextEditor_WrapMode_NoWrap) {
        inner -= d->sbw;
        g->hy = g->y + inner;
    }
    g->bh = inner;
    if (g->w < 1) {
        g->w = 1;
    }
    if (g->lh < 1) {
        g->lh = 1;
    }
    g->vis = inner / g->lh < 1 ? 1 : inner / g->lh;
}

/* Wrap again when the text or the width changed; the line array grows to the line count (on a failed grow the tail is not shown).
 * NoWrap wraps only at newlines; a WrapBorder narrows the soft wrap to that many columns. */
static void ta_layout(Object* obj, ta_data* d, const ta_geom* g) {
    ta_fit f;
    int n, w = g->w;
    f.d = d;
    f.obj = obj;
    if (d->wrapmode == MUIV_TextEditor_WrapMode_NoWrap) {
        w = 0; /* one row per line; the view scrolls sideways (d->left) */
    } else if (d->wrapborder > 0 && d->wrapborder * ta_width(&f, "n", 1) < w) {
        w = d->wrapborder * ta_width(&f, "n", 1);
    }
    if (!d->dirty && d->wrap_w == w) {
        return;
    }
    n = mtl_wrap_ex(d->doc.text, d->doc.len, w, d->wrapwords, ta_width, &f, d->lines, d->line_cap);
    if (n > d->line_cap) {
        MtlLine* nl = (MtlLine*)AllocVec((ULONG)(n + 16) * sizeof(MtlLine), MEMF_ANY);
        if (nl != NULL) {
            FreeVec(d->lines);
            d->lines = nl;
            d->line_cap = n + 16;
            mtl_wrap_ex(d->doc.text, d->doc.len, w, d->wrapwords, ta_width, &f, d->lines, d->line_cap);
        } else {
            n = d->line_cap;
        }
    }
    d->nlines = n;
    d->wrap_w = w;
    d->dirty = 0;
}

static int ta_x(ta_data* d, ta_fit* f, const ta_geom* g, int i, int col);

/* Geometry, wrap, and the scroll position: the caret scrolled into view after a move (in NoWrap sideways too), top clamped. */
static void ta_ensure(Object* obj, ta_data* d, ta_geom* g) {
    int maxtop;
    ta_geom_of(obj, d, g);
    ta_layout(obj, d, g);
    if (d->wrapmode != MUIV_TextEditor_WrapMode_NoWrap) {
        d->left = 0;
    } else if (d->reveal) {
        ta_fit f;
        int line = mtl_line_of(d->lines, d->nlines, d->doc.caret), cx;
        f.d = d;
        f.obj = obj;
        cx = ta_x(d, &f, g, line, mtl_column_of(d->lines, d->nlines, d->doc.caret));
        if (cx < d->left) {
            d->left = cx;
        } else if (cx > d->left + g->w - 2) {
            d->left = cx - g->w + 2;
        }
    }
    if (d->reveal) {
        d->top = mtl_scroll_top(mtl_line_of(d->lines, d->nlines, d->doc.caret), g->vis, d->top, d->nlines);
        d->reveal = 0;
    }
    maxtop = d->nlines > g->vis ? d->nlines - g->vis : 0;
    d->top = d->top < 0 ? 0 : d->top > maxtop ? maxtop : d->top;
}

/* NoWrap: pixel width of the widest line in view, the sideways scroll range of the wheel and the HorizontalSlider */
static int ta_wide(Object* obj, ta_data* d, const ta_geom* g) {
    ta_fit f;
    int k, wide = 0;
    f.d = d;
    f.obj = obj;
    for (k = d->top; k < d->nlines && k < d->top + g->vis; k++) {
        int lw = ta_width(&f, d->doc.text + d->lines[k].start, d->lines[k].len);
        wide = lw > wide ? lw : wide;
    }
    return wide;
}

static int ta_flow(const ta_data* d, int i) {
    return (int)((te_line_attr(&d->doc, d->lines[i].start) & TE_FLOW_MASK) >> TE_FLOW_SHIFT);
}

/* x of column col of wrapped line i, from the text origin, with the line's flow: centre and right shift the line, justified
 * spreads the spare pixels over the spaces of a line that is not the last of its paragraph. */
static int ta_x(ta_data* d, ta_fit* f, const ta_geom* g, int i, int col) {
    const char* s = d->doc.text + d->lines[i].start;
    int n = d->lines[i].len, x = ta_width(f, s, col), flow = ta_flow(d, i), extra, gaps = 0, k, j = 0, end = d->lines[i].start + n;
    if (flow == TE_FLOW_LEFT || d->wrapmode == MUIV_TextEditor_WrapMode_NoWrap) {
        return x;
    }
    if (flow == TE_FLOW_JUSTIFIED) {
        if (end >= d->doc.len || d->doc.text[end] == '\n') {
            return x;
        }
        while (n > 0 && s[n - 1] == ' ') {
            n--;
        }
    }
    extra = d->wrap_w - ta_width(f, s, n);
    if (extra <= 0) {
        return x;
    }
    if (flow != TE_FLOW_JUSTIFIED) {
        return x + (flow == TE_FLOW_CENTER ? extra / 2 : extra);
    }
    for (k = 0; k < n; k++) {
        gaps += s[k] == ' ';
    }
    for (k = 0; k < col && k < n; k++) {
        if (s[k] == ' ') {
            x += mtl_justify_gap(extra, gaps, j++);
        }
    }
    (void)g;
    return x;
}

/* The values in ta_note_tags order. The scroll values need a live object; otherwise the last ones stay. */
static void ta_values(Object* obj, ta_data* d, ULONG* v) {
    te_doc* t = &d->doc;
    int x = 0, y = 0, lo, hi;
    te_attr la = te_line_attr(t, t->caret);
    te_index_to_xy(t, t->caret, &x, &y);
    v[0] = (ULONG)x;
    v[1] = (ULONG)y;
    v[2] = (ULONG)t->caret;
    v[3] = t->upos > 0;
    v[4] = t->upos < t->nsteps;
    v[5] = (ULONG)te_selection(t, &lo, &hi);
    v[6] = (t->style & TE_BOLD) != 0;
    v[7] = (t->style & TE_ITALIC) != 0;
    v[8] = (t->style & TE_UNDERLINE) != 0;
    v[9] = (t->style & TE_RGB) ? t->rgb[t->style & TE_PEN_MASK] : (ULONG)(t->style & TE_PEN_MASK);
    v[10] = (ULONG)((la & TE_FLOW_MASK) >> TE_FLOW_SHIFT);
    v[11] = (ULONG)((la & TE_SEP_MASK) >> TE_SEP_SHIFT);
    if (aa_live(obj)) {
        ta_geom g;
        ta_ensure(obj, d, &g);
        v[12] = (ULONG)d->nlines;
        v[13] = (ULONG)g.vis;
        v[14] = (ULONG)d->top;
    } else {
        v[12] = d->note[12];
        v[13] = d->note[13];
        v[14] = d->note[14];
    }
    v[15] = (ULONG)d->changed;
}

/* Announce every value that moved since the last call (set, so MUIM_Notify fires); an external slider follows the scroll. */
static void ta_notify(Object* obj, ta_data* d) {
    ULONG v[TA_NOTES];
    int k;
    if (d->notifying) {
        return;
    }
    ta_values(obj, d, v);
    d->notifying = 1;
    for (k = 0; k < TA_NOTES; k++) {
        if (v[k] != d->note[k]) {
            d->note[k] = v[k];
            set(obj, ta_note_tags[k], v[k]);
        }
    }
    if (d->slider != NULL) {
        SetAttrs(d->slider, MUIA_NoNotify, TRUE, MUIA_Prop_Entries, v[12], MUIA_Prop_Visible, v[13], MUIA_Prop_First, v[14], TAG_DONE);
    }
    d->notifying = 0;
}

/* typed text takes the style of the text before the caret, as TextEditor's cursor does */
static void ta_pick_style(ta_data* d) {
    if (d->doc.len > 0) {
        d->doc.style = d->doc.attr[d->doc.caret > 0 ? d->doc.caret - 1 : 0] & TE_STYLE_MASK;
    }
}

/* noinline here and on ta_offset_at: -O2 copies them into every call site, which the slim limit cannot afford */
static void __attribute__((noinline)) ta_moved(Object* obj, ta_data* d, int off, int keep_pref, int extend) {
    d->doc.caret = off < 0 ? 0 : off > d->doc.len ? d->doc.len : off;
    if (!extend && !d->doc.marking) {
        d->doc.anchor = d->doc.caret;
    }
    if (!keep_pref) {
        d->pref_x = -1;
    }
    ta_pick_style(d);
    d->reveal = 1;
    ta_redraw(obj);
}

/* After an edit of the document: wrap again, show the caret, and announce the text (set notifies; the pointer is the buffer). */
static void ta_edited(Object* obj, ta_data* d) {
    d->error = 0; /* the edit repaints, so the outline goes back to focus */
    d->doc.anchor = d->doc.caret;
    d->dirty = d->reveal = 1;
    d->pref_x = -1;
    ta_redraw(obj);
    set(obj, UPA_TextArea_Text, (ULONG)(uintptr_t)d->doc.text);
    set(obj, MUIA_TextEditor_ContentsChanged, TRUE);
    if (!d->changed) {
        d->changed = 1;
    }
}

static void ta_error(Object* obj, ULONG code) {
    DoMethod(obj, MUIM_TextEditor_HandleError, code);
}

/* A caller's ImportHook / ExportHook for te_import_hook / te_export_hook; the import pool lives for one import. */
typedef struct ta_hookcall {
    struct Hook* hook;
    APTR pool;
} ta_hookcall;

static void* ta_hook_fn(void* ctx, void* msg) {
    ta_hookcall* hc = (ta_hookcall*)ctx;
    if (hc->pool != NULL) {
        ((te_import_msg*)msg)->PoolHandle = hc->pool;
    }
    return (void*)CallHookPkt(hc->hook, NULL, msg);
}

/* Export lo..hi through the builtin or the caller's ExportHook: the hook's last result (the caller owns it) or an AllocVec'd text. */
static ULONG ta_export(ta_data* d, int lo, int hi) {
    if (TA_IS_HOOK(d->exporthook)) {
        ta_hookcall hc;
        hc.hook = (struct Hook*)d->exporthook;
        hc.pool = NULL;
        return (ULONG)(uintptr_t)te_export_hook(&d->doc, lo, hi, ta_hook_fn, &hc, d->exportwrap);
    }
    return (ULONG)(uintptr_t)te_export(&d->doc, lo, hi, (int)d->exporthook, d->exportwrap);
}

/* Replace all text from a caller string through the import hook. Returns 1 when it changed. */
static int ta_import(ta_data* d, const char* s, int at_end) {
    char* text = NULL;
    te_attr* attr = NULL;
    int n;
    if (s == d->doc.text) {
        return 0;
    }
    if (s != NULL && TA_IS_HOOK(d->importhook)) { /* the caller's hook fills line nodes from a pool the class owns for the call */
        ta_hookcall hc;
        hc.hook = (struct Hook*)d->importhook;
        hc.pool = CreatePool(MEMF_ANY, 4096, 4096);
        n = hc.pool == NULL ? 0 : te_import_hook(s, ta_hook_fn, &hc, d->importwrap, d->doc.tabsize, d->doc.convert_tabs, &d->doc, &text,
                                                      &attr);
        if (hc.pool != NULL) {
            DeletePool(hc.pool);
        }
    } else {
        n = s == NULL ? 0 : te_import(s, (int)strlen(s), (int)d->importhook, d->importwrap, d->doc.tabsize, d->doc.convert_tabs, &d->doc, &text, &attr);
    }
    te_set_text(&d->doc, text != NULL ? text : "", n, attr);
    te_mem_free(text);
    te_mem_free(attr);
    d->doc.caret = d->doc.anchor = at_end ? d->doc.len : 0;
    d->pref_x = -1;
    d->top = 0;
    d->dirty = d->reveal = 1;
    ta_pick_style(d);
    return 1;
}

/* Run a LookupCmd/SuggestCmd for word through dos.library; the return code, or -1 when it could not run.
 * TextEditor.mcc form: cmd is a template whose first %s becomes the word (the command writes T:Matches itself).
 * Plain form: "<cmd> <word>", with stdout sent to out when out is given. */
static LONG ta_run(const char* cmd, const char* word, const char* out) {
    struct DosLibrary* DOSBase;
    const char* pct = strstr(cmd, "%s");
    char line[512];
    size_t n = pct != NULL ? (size_t)(pct - cmd) : strlen(cmd);
    LONG rc = -1;
    if (n + strlen(word) + strlen(pct != NULL ? pct + 2 : "") + (out != NULL ? strlen(out) : 0) + 4 >= sizeof line) {
        return -1;
    }
    memcpy(line, cmd, n);
    line[n] = '\0';
    if (pct == NULL) {
        strcat(line, " ");
    }
    strcat(line, word);
    if (pct != NULL) {
        strcat(line, pct + 2);
    } else if (out != NULL) {
        strcat(line, " >");
        strcat(line, out);
    }
    if ((DOSBase = (struct DosLibrary*)OpenLibrary((STRPTR) "dos.library", 36)) == NULL) {
        return -1;
    }
    rc = SystemTags((STRPTR)line, TAG_DONE);
    CloseLibrary((struct Library*)DOSBase);
    return rc;
}

/* LookupCmd verdict as TextEditor.mcc reads it: unknown when the command fails or sets ENV:Found to 0. */
static int ta_known(const char* cmd, const char* word) {
    struct DosLibrary* DOSBase;
    char buf[4];
    int known;
    if (ta_run(cmd, word, NULL) != 0) {
        return 0;
    }
    if ((DOSBase = (struct DosLibrary*)OpenLibrary((STRPTR) "dos.library", 36)) == NULL) {
        return 1;
    }
    known = !(GetVar((STRPTR) "Found", (STRPTR)buf, sizeof buf, GVF_GLOBAL_ONLY) != -1 && buf[0] == '0');
    CloseLibrary((struct Library*)DOSBase);
    return known;
}

/* The word that ends just before off (the one just typed) into out; 0 when there is none. */
static int ta_word_before(ta_data* d, int off, int* lo, int* hi, char* out, int cap) {
    if (off <= 0) {
        return 0;
    }
    mtl_word_range(d->doc.text, d->doc.len, off - 1, lo, hi);
    if (*hi <= *lo || *hi - *lo >= cap) {
        return 0;
    }
    memcpy(out, d->doc.text + *lo, (size_t)(*hi - *lo));
    out[*hi - *lo] = '\0';
    return 1;
}

/* SuggestWord: the word before the caret is replaced by the next line SuggestCmd wrote (pressing again cycles them). */
static int ta_suggest(Object* obj, ta_data* d) {
    struct DosLibrary* DOSBase;
    char line[64];
    int lo, hi, k = 0, got = 0;
    BPTR fh;
    if (d->suggest_cmd == NULL || d->readonly) {
        return 0;
    }
    if (!(d->suggest_hi == d->doc.caret && d->suggest_n > 0)) {
        if (!ta_word_before(d, d->doc.caret, &lo, &hi, d->suggest_word, (int)sizeof d->suggest_word)) {
            return 0;
        }
        d->suggest_lo = lo;
        d->suggest_n = 0;
        if (ta_run(d->suggest_cmd, d->suggest_word, "T:Matches") != 0) {
            DisplayBeep(NULL);
            return 1;
        }
    }
    if ((DOSBase = (struct DosLibrary*)OpenLibrary((STRPTR) "dos.library", 36)) == NULL) {
        return 1;
    }
    if ((fh = Open((STRPTR) "T:Matches", MODE_OLDFILE)) != 0) {
        while (FGets(fh, (STRPTR)line, sizeof line) != NULL) {
            int n = (int)strlen(line);
            while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) {
                line[--n] = '\0';
            }
            if (n > 0 && k++ == d->suggest_n) {
                got = 1;
                break;
            }
        }
        Close(fh);
    }
    CloseLibrary((struct Library*)DOSBase);
    if (!got) {
        if (d->suggest_n == 0) {
            DisplayBeep(NULL);
            return 1;
        }
        d->suggest_n = 0; /* past the last suggestion: back to the first */
        return ta_suggest(obj, d);
    }
    d->doc.anchor = d->suggest_lo;
    d->doc.caret = d->suggest_hi > d->suggest_lo ? d->suggest_hi : d->doc.caret;
    te_type(&d->doc, line, (int)strlen(line));
    d->suggest_hi = d->doc.caret;
    d->suggest_n++;
    ta_edited(obj, d);
    return 1;
}

/* After a typed character: hard wrap, keyword match and spell check on the word it ended. */
static void ta_typed(Object* obj, ta_data* d, unsigned char c) {
    char w[64];
    int lo, hi;
    if (d->wrapmode == MUIV_TextEditor_WrapMode_HardWrap && d->wrapborder > 0) {
        te_hard_wrap(&d->doc, d->doc.caret, d->wrapborder);
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0xC0) {
        return;
    }
    if (d->keywords != NULL && te_keyword_at(d->keywords, d->doc.text, d->doc.caret - 1, d->matched, (int)sizeof d->matched) >= 0) {
        set(obj, MUIA_TextEditor_MatchedKeyword, (ULONG)(uintptr_t)d->matched);
    }
    if (d->typespell && d->lookup_cmd != NULL && ta_word_before(d, d->doc.caret - 1, &lo, &hi, w, (int)sizeof w) && !ta_known(d->lookup_cmd, w)) {
        DisplayBeep(NULL);
    }
}

static int ta_macro_add(Object* obj, ta_data* d, int act, unsigned char c) {
    if (!d->doc.macro_rec) {
        return 1;
    }
    if (d->doc.macro_n >= TE_MACRO_MAX) {
        d->doc.macro_rec = 0;
        ta_error(obj, Error_MacroBufferIsFull);
        return 0;
    }
    d->doc.macro[d->doc.macro_n].action = (short)act;
    d->doc.macro[d->doc.macro_n++].c = c;
    return 1;
}

static void ta_type_char(Object* obj, ta_data* d, unsigned char c) {
    ta_macro_add(obj, d, -1, c);
    if (te_type(&d->doc, (const char*)&c, 1) > 0) {
        ta_typed(obj, d, c);
        ta_edited(obj, d);
    }
}

static void ta_delete(Object* obj, ta_data* d, int lo, int hi) {
    if (hi > lo && !d->readonly) {
        te_delete_range(&d->doc, lo, hi);
        ta_edited(obj, d);
    }
}

/* Copy lo..hi as TextEditor.mcc does: FTXT with the STYL / COLS chunks of its styles and colours. */
static void ta_clip_put(ta_data* d, int lo, int hi) {
    int n = te_clip_encode(&d->doc, lo, hi, NULL);
    unsigned char* b = (unsigned char*)AllocVec((ULONG)n, MEMF_ANY);
    if (b != NULL && lo != hi) {
        te_clip_encode(&d->doc, lo, hi, b);
        aaedit_clip_write(b, n);
    }
    FreeVec(b);
}

static void ta_paste(Object* obj, ta_data* d) {
    char* t = NULL;
    te_attr* a;
    int n, m;
    unsigned char* b;
    if (d->readonly) {
        return;
    }
    b = aaedit_clip_read(&n);
    m = b == NULL ? -1 : te_clip_decode(b, n, d->pastecolors ? &d->doc : NULL, &t, &a); /* STYL / COLS chunks carry the styles */
    if (m > 0 && t != NULL) {
        te_paste_attr(&d->doc, t, a, m, d->pastestyles, d->pastecolors);
        ta_edited(obj, d);
    } else if (m >= 0) {
        te_mem_free(t);
        te_mem_free(a);
    } else if ((t = aaedit_clip_text(b, n, &m)) != NULL) {
        te_paste(&d->doc, t, m, d->pastestyles, d->pastecolors); /* escape codes in plain clip text carry its styles and colours */
        ta_edited(obj, d);
        FreeVec(t);
    } else {
        ta_error(obj, Error_ClipboardIsEmpty);
    }
    FreeVec(b);
}

/* One TextEditor key action (MUIV_TextEditor_KeyAction_*); extend: Shift held, moves extend the selection. Returns 1 when done. */
static int ta_action(Object* obj, ta_data* d, int act, int extend) {
    te_doc* t = &d->doc;
    ta_geom g;
    ta_fit f;
    int off = -1, keep = 0, lo, hi, k, sel = te_selection(t, &lo, &hi), c = t->caret;
    if (!ta_macro_add(obj, d, act, 0)) {
        return 1;
    }
    f.d = d;
    f.obj = obj;
    if (aa_live(obj)) {
        ta_ensure(obj, d, &g);
    } else {
        g.vis = 1;
    }
    switch (act) {
    case TE_KA_UP:
    case TE_KA_DOWN:
    case TE_KA_PAGEUP:
    case TE_KA_PAGEDOWN:
        if (act == TE_KA_UP && d->keyupfocus != NULL && mtl_line_of(d->lines, d->nlines, c) == 0 && aa_live(obj)) {
            set(_win(obj), MUIA_Window_ActiveObject, (ULONG)d->keyupfocus);
            return 1;
        }
        off = c;
        for (k = act < TE_KA_PAGEUP ? 1 : (g.vis > 1 ? g.vis - 1 : 1); k > 0; k--) {
            off = mtl_move_vertical(t->text, t->len, d->lines, d->nlines, off, act == TE_KA_UP || act == TE_KA_PAGEUP ? -1 : 1, &d->pref_x, ta_width, &f);
        }
        keep = 1;
        break;
    case TE_KA_LEFT: /* without Shift a selection collapses to its start */
        off = !extend && sel ? lo : c > 0 ? c - 1 : 0;
        break;
    case TE_KA_RIGHT: /* ... or to its end */
        off = !extend && sel ? hi : c < t->len ? c + 1 : c;
        break;
    case TE_KA_STARTOFLINE:
        off = mtl_line_home(d->lines, d->nlines, c);
        break;
    case TE_KA_ENDOFLINE:
        off = mtl_line_end(t->text, t->len, d->lines, d->nlines, c);
        break;
    case TE_KA_TOP:
        off = 0;
        break;
    case TE_KA_BOTTOM:
        off = t->len;
        break;
    case TE_KA_PREVWORD:
        off = te_word_prev(t, c);
        break;
    case TE_KA_NEXTWORD:
        off = te_word_next(t, c);
        break;
    case TE_KA_PREVLINE: /* the start of this real line, or of the one above when already there */
        off = te_line_home(t, c);
        off = off == c && c > 0 ? te_line_home(t, c - 1) : off;
        break;
    case TE_KA_NEXTLINE:
        off = te_line_end(t, c);
        off = off < t->len ? off + 1 : off;
        break;
    case TE_KA_PREVSENTENCE:
        off = te_sentence_prev(t, c);
        break;
    case TE_KA_NEXTSENTENCE:
        off = te_sentence_next(t, c);
        break;
    case TE_KA_SUGGESTWORD:
        return ta_suggest(obj, d) || 1;
    case TE_KA_BACKSPACE:
        ta_delete(obj, d, sel ? lo : c > 0 ? c - 1 : c, sel ? hi : c);
        return 1;
    case TE_KA_DELETE:
        ta_delete(obj, d, sel ? lo : c, sel ? hi : c < t->len ? c + 1 : c);
        return 1;
    case TE_KA_RETURN:
        if (!d->readonly && te_type(t, "\n", 1) > 0) {
            ta_edited(obj, d);
        }
        return 1;
    case TE_KA_TAB: {
        char sp[16];
        int x = 0, y = 0, n = 1;
        if (d->readonly) {
            return 1;
        }
        sp[0] = '\t';
        if (t->convert_tabs) {
            te_index_to_xy(t, sel ? lo : c, &x, &y);
            n = te_tab_spaces(x, t->tabsize);
            n = n < 1 ? 1 : n > 16 ? 16 : n;
            memset(sp, ' ', (size_t)n);
        }
        if (te_type(t, sp, n) > 0) {
            ta_edited(obj, d);
        }
        return 1;
    }
    case TE_KA_CUT:
    case TE_KA_COPY:
        if (!sel) {
            ta_error(obj, Error_NoAreaMarked);
        } else {
            ta_clip_put(d, lo, hi);
            if (act == TE_KA_CUT) {
                ta_delete(obj, d, lo, hi);
            }
        }
        return 1;
    case TE_KA_PASTE:
        ta_paste(obj, d);
        return 1;
    case TE_KA_UNDO:
    case TE_KA_REDO:
        if (d->readonly) {
            return 1;
        }
        if (act == TE_KA_UNDO ? te_undo(t) : te_redo(t)) {
            k = t->caret;
            ta_edited(obj, d);
            t->caret = t->anchor = k;
        } else {
            ta_error(obj, act == TE_KA_UNDO ? Error_NothingToUndo : Error_NothingToRedo);
        }
        return 1;
    case TE_KA_DELBOL:
        ta_delete(obj, d, te_line_home(t, c), c);
        return 1;
    case TE_KA_DELEOL:
        ta_delete(obj, d, c, te_line_end(t, c));
        return 1;
    case TE_KA_DELBOW:
        ta_delete(obj, d, te_word_prev(t, c), c);
        return 1;
    case TE_KA_DELEOW:
        ta_delete(obj, d, c, te_word_end(t, c) > c ? te_word_end(t, c) : te_word_next(t, c));
        return 1;
    case TE_KA_DELLINE:
        k = te_line_end(t, c);
        ta_delete(obj, d, te_line_home(t, c), k < t->len ? k + 1 : k);
        return 1;
    case TE_KA_NEXTGADGET:
        if (aa_live(obj)) {
            set(_win(obj), MUIA_Window_ActiveObject, (ULONG)MUIV_Window_ActiveObject_Next);
        }
        return 1;
    case TE_KA_GOTOBOOKMARK1:
    case TE_KA_GOTOBOOKMARK2:
    case TE_KA_GOTOBOOKMARK3:
        k = t->bookmark[act - TE_KA_GOTOBOOKMARK1];
        if (k < 0) {
            ta_error(obj, Error_NoBookmarkInstalled);
            return 1;
        }
        if (k > t->len) {
            ta_error(obj, Error_BookmarkHasBeenLost);
        }
        off = k;
        break;
    case TE_KA_SETBOOKMARK1:
    case TE_KA_SETBOOKMARK2:
    case TE_KA_SETBOOKMARK3:
        t->bookmark[act - TE_KA_SETBOOKMARK1] = c;
        return 1;
    case TE_KA_SELECTALL:
        t->anchor = 0;
        ta_moved(obj, d, t->len, 0, 1);
        if (d->autoclip && t->len > 0) {
            ta_clip_put(d, 0, t->len);
        }
        return 1;
    case TE_KA_SELECTNONE:
        ta_moved(obj, d, c, 0, 0);
        return 1;
    default:
        return 0;
    }
    ta_moved(obj, d, off, keep, extend);
    return 1;
}

static ULONG ta_setup(struct IClass* cl, Object* obj, Msg msg) {
    ta_data* d = INST_DATA(cl, obj);
    mui_aa_check_op_t ops[MUI_AA_FIELD_OPS];
    int k, n;
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    if (d->own_font) {
        d->aa.backend = AA_PLAIN; /* aa_text and its measures then use _font(obj), the MUIA_Font (a fixed font for NFO art) */
    }
    mui_aa_field_metrics(d->aa.font_px, d->aa.aspect_q8, &d->m);
    if (d->slider == NULL) {
        struct up_bar b = {UP_BAR_SETUP};
        d->sbw = (WORD)aa_bar(&d->aa, NULL, &b);
    }
    for (k = 0; k <= MUI_AA_FIELD_ERROR; k++) {
        n = mui_aa_field_plan(d->aa.tok, &d->m, k, ops);
        while (n-- > 0) {
            aa_hold(&d->aa, ops[n].rgb);
        }
    }
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT_TEXT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED]);
    DoMethod(_win(obj), MUIM_Notify, MUIA_Window_ActiveObject, MUIV_EveryTime, (ULONG)obj, 1, UPM_TextArea_Redraw);
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY; /* never IDCMP_VANILLAKEY: see aaedit_map_key */
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    d->dirty = d->reveal = 1;
    return TRUE;
}

static ULONG ta_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    ta_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_KillNotifyObj, MUIA_Window_ActiveObject, (ULONG)obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    d->tip.in = 0;
    aatip_drop(obj);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG ta_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    ta_data* d = INST_DATA(cl, obj);
    int lh = aa_text_height(&d->aa, obj), px = d->aa.font_px;
    int ph = 2 * (d->m.pad_y + d->m.outline), pw = 2 * d->m.pad_x + d->sbw;
    ph += d->hslider && d->wrapmode == MUIV_TextEditor_WrapMode_NoWrap ? d->sbw : 0; /* the HorizontalSlider strip */
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += pw + 8 * px;
    msg->MinMaxInfo->DefWidth += pw + (d->cols > 0 ? d->cols * px * 2 / 3 : 24 * px);
    msg->MinMaxInfo->MaxWidth = d->freehoriz ? MUI_MAXMAX : msg->MinMaxInfo->DefWidth;
    msg->MinMaxInfo->MinHeight += ph + 2 * lh;
    msg->MinMaxInfo->DefHeight += ph + (d->rows > 0 ? d->rows : 4) * lh;
    msg->MinMaxInfo->MaxHeight = d->freevert ? MUI_MAXMAX : msg->MinMaxInfo->DefHeight;
    return 0;
}

/* RGB of a pen: 0 the text token, RGB-mode pens from the document table, others through MUIA_TextEditor_ColorMap or the screen. */
static uint32_t ta_pen_rgb(Object* obj, ta_data* d, te_attr a, uint32_t normal) {
    ULONG p = a & TE_PEN_MASK, c[3];
    if (p == 0) {
        return normal;
    }
    if (a & TE_RGB) {
        return (uint32_t)d->doc.rgb[p] & 0xFFFFFF;
    }
    GetRGB32(_screen(obj)->ViewPort.ColorMap, d->colormap != NULL ? d->colormap[p] : p, 1, c);
    return ((c[0] >> 8) & 0xFF0000) | ((c[1] >> 16) & 0xFF00) | (c[2] >> 24);
}

/* bytes k..e of line i (one style) at x: bold glyph by glyph at the measured x, each drawn twice one pixel apart (the smear
 * ta_width counts), else the run as one string. */
static void ta_draw_run(Object* obj, ta_data* d, ta_fit* f, int i, int k, int e, int x, int ly, te_attr a, uint32_t fg, uint32_t bg) {
    const char* s = d->doc.text + d->lines[i].start;
    int j;
    if (!(a & TE_BOLD)) {
        aa_text(&d->aa, obj, _rp(obj), x, ly, ta_cstr(d, s + k, e - k), fg, bg);
        return;
    }
    for (j = k; j < e; j++) {
        char c[2];
        int xj = x + ta_width(f, s + k, j - k);
        c[0] = s[j];
        c[1] = '\0';
        aa_text(&d->aa, obj, _rp(obj), xj, ly, c, fg, bg);
        aa_text(&d->aa, obj, _rp(obj), xj + 1, ly, c, fg, bg);
    }
}

/* Bytes k0..k1 of wrapped line i at row ly, in runs of one style (split at spaces when justified). fg0 0: each run in its pen,
 * else all in fg0 (the selection). Italic is the run sheared: drawn in two-row bands, each clipped and shifted right by a quarter
 * of its height over the bottom row. The caller clips to the text area, so NoWrap lines run past the edge without a cut glyph. */
static void ta_draw_text(Object* obj, ta_data* d, ta_fit* f, const ta_geom* g, int i, int k0, int k1, int ly, uint32_t fg0, uint32_t normal, uint32_t bg) {
    const char* s = d->doc.text + d->lines[i].start;
    int k = k0, right = g->x + g->w;
    while (k < k1) {
        te_attr a = d->doc.attr[d->lines[i].start + k] & TE_STYLE_MASK;
        int e = k + 1, x, xe;
        uint32_t fg;
        while (e < k1 && (d->doc.attr[d->lines[i].start + e] & TE_STYLE_MASK) == a && !(s[e - 1] == ' ' && ta_flow(d, i) == TE_FLOW_JUSTIFIED)) {
            e++;
        }
        x = g->x + ta_x(d, f, g, i, k) - d->left;
        if (x >= right) {
            break;
        }
        xe = g->x + ta_x(d, f, g, i, e) - d->left;
        if (xe + g->lh / 4 < g->x) { /* scrolled off to the left */
            k = e;
            continue;
        }
        fg = fg0 ? fg0 : ta_pen_rgb(obj, d, a, normal);
        if (a & TE_ITALIC) {
            int row;
            for (row = 0; row < g->lh; row += 2) {
                int sh = (g->lh - 1 - row) / 4;
                APTR clip = MUI_AddClipping(muiRenderInfo(obj), (WORD)x, (WORD)(ly + row), (WORD)(xe - x + sh + 1), (WORD)2);
                ta_draw_run(obj, d, f, i, k, e, x + sh, ly, a, fg, bg);
                MUI_RemoveClipping(muiRenderInfo(obj), clip);
            }
        } else {
            ta_draw_run(obj, d, f, i, k, e, x, ly, a, fg, bg);
        }
        if (a & TE_UNDERLINE) {
            aa_rect(&d->aa, _rp(obj), x, ly + g->lh - 2, xe - 1, ly + g->lh - 2, fg);
        }
        k = e;
    }
}

/* One wrapped line: highlight, separators, then the text. */
static void ta_draw_line(Object* obj, ta_data* d, ta_fit* f, const ta_geom* g, int i, int ly) {
    struct RastPort* rp = _rp(obj);
    int n = d->lines[i].len, right = g->x + g->w;
    te_attr la = te_line_attr(&d->doc, d->lines[i].start), sep = (la & TE_SEP_MASK) >> TE_SEP_SHIFT;
    uint32_t face = d->aa.tok[MUI_AA_FIELD_FACE], bg = face, normal = d->aa.tok[SEL_GUI_TOKEN_TEXT];
    if (la & TE_HIGHLIGHT) {
        bg = d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED];
        normal = face;
        aa_rect(&d->aa, rp, g->x, ly, right - 1, ly + g->lh - 1, bg);
    }
    if (d->multiquote) { /* quoted lines ("> ...") in the muted colour */
        int h = te_line_home(&d->doc, d->lines[i].start);
        if (d->doc.text[h] == '>') {
            normal = d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED];
        }
    }
    if (sep) {
        int th = (sep & LNSF_Thick) ? 2 : 1, y = sep & LNSF_Top ? ly : sep & LNSF_Bottom ? ly + g->lh - th : ly + g->lh / 2;
        aa_rect(&d->aa, rp, g->x, y, right - 1, y + th - 1, d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED]);
        if (!(sep & LNSF_StrikeThru) && n == 0) {
            return;
        }
    }
    ta_draw_text(obj, d, f, g, i, 0, n, ly, 0, normal, bg);
}

static ULONG ta_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    ta_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    mui_aa_check_op_t ops[MUI_AA_FIELD_OPS];
    ta_geom g;
    ta_fit f;
    int focus, n, i;
    int l, t, w, h, has_sel, sel_lo, sel_hi;
    APTR clip;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    if (d->quiet) {
        d->quiet_draw = 1;
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj);
    t = _mtop(obj);
    w = _mwidth(obj);
    h = _mheight(obj);
    focus = d->error ? MUI_AA_FIELD_ERROR : ta_focus(obj);
    n = mui_aa_field_plan(d->aa.tok, &d->m, focus, ops);
    aaedit_frame(&d->aa, rp, l, t, w, h, ops, n);

    ta_ensure(obj, d, &g);
    f.d = d;
    f.obj = obj;
    if (d->slider == NULL) {
        struct up_bar b = {UP_BAR_PAINT, d->dragging == 2 ? MUI_AA_PRESSED : MUI_AA_NORMAL, g.bx, g.y, d->sbw, g.bh, 0, 0, d->top, g.vis, d->nlines};
        aa_bar(&d->aa, rp, &b);
    }
    if (g.hy) { /* a box wider than tall: aa_bar runs the thumb along x */
        struct up_bar b = {UP_BAR_PAINT, d->dragging == 3 ? MUI_AA_PRESSED : MUI_AA_NORMAL, g.x, g.hy, g.w, d->sbw, 0, 0, d->left, g.w, ta_wide(obj, d, &g) + 2};
        aa_bar(&d->aa, rp, &b);
    }
    if (d->inactive != NULL) { /* InactiveContents stands in for an empty editor only, as BetterString's does; filled text always shows */
        uint32_t rgb;
        if (mui_aa_field_placeholder(d->aa.tok, d->doc.text, focus, &rgb)) {
            char fit[160];
            mui_aa_text_fit(d->inactive, g.w, ta_width, &f, fit, (int)sizeof fit);
            aa_text(&d->aa, obj, rp, g.x, g.y, fit, rgb, d->aa.tok[MUI_AA_FIELD_FACE]);
            return 0;
        }
    }
    if (d->placeholder != NULL) {
        uint32_t rgb;
        if (mui_aa_field_placeholder(d->aa.tok, d->doc.text, focus, &rgb)) {
            char fit[160];
            mui_aa_text_fit(d->placeholder, g.w, ta_width, &f, fit, (int)sizeof fit);
            aa_text(&d->aa, obj, rp, g.x, g.y, fit, rgb, d->aa.tok[MUI_AA_FIELD_FACE]);
        }
    }
    has_sel = te_selection(&d->doc, &sel_lo, &sel_hi);
    clip = MUI_AddClipping(muiRenderInfo(obj), (WORD)g.x, (WORD)g.y, (WORD)g.w, (WORD)(g.vis * g.lh));
    for (i = d->top; i < d->nlines && i < d->top + g.vis; i++) {
        int len = d->lines[i].len;
        int ly = g.y + (i - d->top) * g.lh;
        ta_draw_line(obj, d, &f, &g, i, ly);
        if (has_sel) {
            /* selected bytes of this line; a selected newline also covers one blank cell */
            int ls = d->lines[i].start, a = sel_lo > ls ? sel_lo - ls : 0, b = sel_hi < ls + len ? sel_hi - ls : len;
            int past = i + 1 < d->nlines && d->lines[i + 1].start > ls + d->lines[i].len && sel_lo <= ls + d->lines[i].len && sel_hi > ls + d->lines[i].len;
            if (b > a || past) {
                int x0 = g.x + ta_x(d, &f, &g, i, a) - d->left;
                int x1 = g.x + ta_x(d, &f, &g, i, b) - d->left;
                if (past) {
                    x1 += d->aa.font_px / 2 > 2 ? d->aa.font_px / 2 : 2;
                }
                if (x1 > g.x + g.w) {
                    x1 = g.x + g.w;
                }
                if (x1 > x0) {
                    aa_rect(&d->aa, rp, x0, ly, x1 - 1, ly + g.lh - 1, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
                    if (b > a) {
                        ta_draw_text(obj, d, &f, &g, i, a, b, ly, d->aa.tok[SEL_GUI_TOKEN_ACCENT_TEXT], 0, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
                    }
                }
            }
        }
    }
    if (focus) {
        int line = mtl_line_of(d->lines, d->nlines, d->doc.caret);
        int cw = d->aa.font_px >= 16 ? 2 : 1;
        int cx = g.x + ta_x(d, &f, &g, line, mtl_column_of(d->lines, d->nlines, d->doc.caret)) - d->left;
        int cy = g.y + (line - d->top) * g.lh;
        if (d->doc.overwrite && d->doc.caret < d->doc.len && d->doc.text[d->doc.caret] != '\n') {
            cw = ta_width(&f, d->doc.text + d->doc.caret, 1); /* overwrite mode: a block over the character */
        }
        if (cx > g.x + g.w - cw) {
            cx = g.x + g.w - cw;
        }
        d->crect.MinX = (WORD)cx;
        d->crect.MinY = (WORD)cy;
        d->crect.MaxX = (WORD)(cx + cw - 1);
        d->crect.MaxY = (WORD)(cy + g.lh - 1);
        if (line >= d->top && line < d->top + g.vis) {
            aa_rect(&d->aa, rp, cx, cy, cx + cw - 1, cy + g.lh - 1, d->aa.tok[SEL_GUI_TOKEN_TEXT]);
        }
    }
    MUI_RemoveClipping(muiRenderInfo(obj), clip);
    return 0;
}

typedef struct ta_hit {
    ta_fit f; /* first: ta_width reads it */
    const ta_geom* g;
    int line;
} ta_hit;

/* MtlMeasure for the hit test: the drawn x of column len of the line, with its flow shift and justified spaces */
static int ta_hit_x(void* ctx, const char* s, int len) {
    ta_hit* h = (ta_hit*)ctx;
    (void)s;
    return ta_x(h->f.d, &h->f, h->g, h->line, len);
}

/* The text offset under a point. Above the view a drag gives one line up per move (the draw scrolls it into view), a press the top
 * line. Columns are matched at the x they are drawn at, so flow, justified spaces and the NoWrap side scroll all count. */
static int __attribute__((noinline)) ta_offset_at(Object* obj, ta_data* d, const ta_geom* g, int mx, int my, int drag) {
    ta_hit h;
    int line = my < g->y ? d->top - drag : d->top + (my - g->y) / g->lh;
    h.f.d = d;
    h.f.obj = obj;
    h.g = g;
    line = line < 0 ? 0 : line >= d->nlines ? d->nlines - 1 : line;
    h.line = line;
    return mtl_offset_at(d->doc.text, d->doc.len, d->lines, d->nlines, line, mx - g->x + d->left, ta_hit_x, &h);
}

/* the action a key maps to: the te_core table, then Shift taken off for moves (extend), the numeric pad without NumLock, Ctrl as Amiga
 * for the clipboard keys, and the editing characters a custom table may leave out */
static int ta_key_action(ta_data* d, unsigned code, ULONG qual, int vanilla, int* extend) {
    int act = te_find_key(d->extra, d->keys, code, qual, d->readonly);
    *extend = 0;
    if (act < 0 && (qual & TA_SHIFT)) {
        act = te_find_key(d->extra, d->keys, code, qual & ~TA_SHIFT, d->readonly);
        if (act >= TE_KA_SUGGESTWORD && act != TE_KA_GOTOBOOKMARK1 && act != TE_KA_GOTOBOOKMARK2 && act != TE_KA_GOTOBOOKMARK3) {
            act = -1;
        }
        *extend = act >= 0;
    }
    if (act < 0 && !d->numlock && vanilla >= 0 && (qual & IEQUALIFIER_NUMERICPAD)) {
        act = te_numpad_action(vanilla);
        *extend = act >= 0 && (qual & TA_SHIFT);
    }
    if (act < 0 && vanilla >= 0) {
        int k = mtl_clip_key(vanilla, qual & (TA_CMD | IEQUALIFIER_CONTROL));
        act = k == 'a' ? TE_KA_SELECTALL : k == 'c' ? TE_KA_COPY : k == 'x' ? TE_KA_CUT : k == 'v' ? TE_KA_PASTE : -1;
        if (act < 0 && !(qual & TA_CMD)) {
            act = vanilla == 0x08 ? TE_KA_BACKSPACE : vanilla == 0x7F ? TE_KA_DELETE : vanilla == 0x0D ? TE_KA_RETURN : vanilla == 0x09 && !(qual & TA_SHIFT) ? TE_KA_TAB : -1;
        }
        if (d->readonly && act != TE_KA_COPY && act != TE_KA_SELECTALL && act >= TE_KA_SUGGESTWORD) {
            act = -1;
        }
    }
    return act;
}

static ULONG ta_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    ta_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    ta_geom g;
    int in, off, code, lo, hi, act, extend, vanilla, arrived = d->arrived;
    if (im == NULL) {
        return 0;
    }
    d->arrived = 0;
    in = aa_inside(d->shown, obj, im);
    aatip_event(obj, &d->tip, im, in);
    if (im->Class == IDCMP_MOUSEBUTTONS) {
        if (im->Code == SELECTDOWN && in) {
            if (aa_live(obj) && (!d->readonly || d->activeonclick)) {
                set(_win(obj), MUIA_Window_ActiveObject, (ULONG)obj);
            }
            ta_ensure(obj, d, &g);
            if (d->slider == NULL && im->MouseX >= g.bx) { /* the scroll bar: page on the track, drag the thumb */
                struct up_bar b = {UP_BAR_PRESS, 0, 0, 0, 0, g.bh, im->MouseY - g.y, 0, d->top, g.vis, d->nlines};
                d->top = (int)aa_bar(&d->aa, NULL, &b);
                d->sb_grab = b.grab;
                d->dragging = d->sb_grab >= 0 ? 2 : 0;
                ta_redraw(obj);
                ta_notify(obj, d);
                return MUI_EventHandlerRC_Eat;
            }
            if (g.hy && im->MouseY >= g.hy) { /* the HorizontalSlider: the track length is the text width */
                struct up_bar b = {UP_BAR_PRESS, 0, 0, 0, 0, g.w, im->MouseX - g.x, 0, d->left, g.w, ta_wide(obj, d, &g) + 2};
                d->left = (int)aa_bar(&d->aa, NULL, &b);
                d->sb_grab = b.grab;
                d->dragging = d->sb_grab >= 0 ? 3 : 0;
                ta_redraw(obj);
                return MUI_EventHandlerRC_Eat;
            }
            off = ta_offset_at(obj, d, &g, im->MouseX, im->MouseY, 0);
            d->clicks = d->clicks && off - d->click_off <= 1 && d->click_off - off <= 1 && DoubleClick(d->click_s, d->click_us, im->Seconds, im->Micros) ? d->clicks % 3 + 1 : 1;
            d->click_off = off;
            d->click_s = im->Seconds;
            d->click_us = im->Micros;
            if (d->clicks == 2 && d->dblhook != NULL) { /* the hook gets the real line and the column; TRUE means it handled the click */
                struct ClickMessage cm;
                int home = te_line_home(&d->doc, off), end = te_line_end(&d->doc, off);
                char* line = (char*)AllocVec((ULONG)(end - home + 1), MEMF_ANY);
                ULONG done = 0;
                if (line != NULL) {
                    memcpy(line, d->doc.text + home, (size_t)(end - home));
                    line[end - home] = '\0';
                    cm.LineContents = (STRPTR)line;
                    cm.ClickPosition = (ULONG)(off - home);
                    cm.Qualifier = im->Qualifier;
                    done = CallHookPkt(d->dblhook, obj, &cm);
                    FreeVec(line);
                }
                if (done) {
                    d->clicks = 0;
                    return MUI_EventHandlerRC_Eat;
                }
            }
            if (d->clicks == 1) {
                ta_moved(obj, d, off, 0, im->Qualifier & TA_SHIFT);
            } else {
                if (d->clicks == 2) {
                    mtl_word_range(d->doc.text, d->doc.len, off, &lo, &hi);
                } else { /* the wrapped line under the pointer, as Home and End see it */
                    lo = mtl_line_home(d->lines, d->nlines, off);
                    hi = mtl_line_end(d->doc.text, d->doc.len, d->lines, d->nlines, off);
                }
                d->doc.anchor = lo;
                ta_moved(obj, d, hi, 0, 1);
            }
            d->reveal = 0; /* a click inside the view must not scroll it */
            d->dragging = d->clicks == 1; /* pointer jitter in a double click must not drag the word selection away */
            ta_notify(obj, d);
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == (SELECTDOWN | IECODE_UP_PREFIX) && d->dragging) {
            if (d->dragging >= 2) {
                ta_redraw(obj); /* the thumb leaves its pressed colour */
            } else if (d->autoclip && te_selection(&d->doc, &lo, &hi)) {
                ta_clip_put(d, lo, hi);
            }
            d->dragging = 0;
        }
        return 0;
    }
    if (im->Class == IDCMP_MOUSEMOVE) {
        if (d->dragging == 2) {
            ta_ensure(obj, d, &g);
            struct up_bar b = {UP_BAR_DRAG, 0, 0, 0, 0, g.bh, im->MouseY - g.y, (WORD)d->sb_grab, 0, g.vis, d->nlines};
            d->top = (int)aa_bar(&d->aa, NULL, &b);
            ta_redraw(obj);
            ta_notify(obj, d);
        } else if (d->dragging == 3) {
            ta_ensure(obj, d, &g);
            struct up_bar b = {UP_BAR_DRAG, 0, 0, 0, 0, g.w, im->MouseX - g.x, (WORD)d->sb_grab, 0, g.w, ta_wide(obj, d, &g) + 2};
            d->left = (int)aa_bar(&d->aa, NULL, &b);
            ta_redraw(obj);
        } else if (d->dragging) {
            ta_ensure(obj, d, &g);
            ta_moved(obj, d, ta_offset_at(obj, d, &g, im->MouseX, im->MouseY, 1), 0, 1);
            ta_notify(obj, d);
        }
        return 0;
    }
    if (arrived && aaedit_is_tab(im)) {
        return 0; /* the Tab that brought the focus here is not text */
    }
    code = im->Code;
    if (im->Class == IDCMP_RAWKEY) {
        if (code & IECODE_UP_PREFIX) {
            return 0;
        }
        if (code == TA_WHEEL_UP || code == TA_WHEEL_DOWN || code == TA_WHEEL_LEFT || code == TA_WHEEL_RIGHT) {
            int top = d->top, left = d->left;
            if (!in) {
                return 0;
            }
            if (d->wrapmode == MUIV_TextEditor_WrapMode_NoWrap && (code == TA_WHEEL_LEFT || code == TA_WHEEL_RIGHT || (im->Qualifier & TA_SHIFT))) {
                ta_fit f;
                int wide;
                f.d = d;
                f.obj = obj;
                ta_ensure(obj, d, &g);
                wide = ta_wide(obj, d, &g); /* no further than the widest line in view */
                d->left += (code == TA_WHEEL_LEFT || code == TA_WHEEL_UP ? -TA_WHEEL_STEP : TA_WHEEL_STEP) * ta_width(&f, "n", 1);
                d->left = d->left > wide - g.w + 2 ? wide - g.w + 2 : d->left;
                d->left = d->left < 0 ? 0 : d->left;
            } else if (code == TA_WHEEL_UP || code == TA_WHEEL_DOWN) {
                d->top += code == TA_WHEEL_UP ? -TA_WHEEL_STEP : TA_WHEEL_STEP;
                ta_ensure(obj, d, &g); /* clamps it */
            }
            if (d->top == top && d->left == left) {
                return 0; /* as aalist */
            }
            ta_redraw(obj);
            ta_notify(obj, d);
            return MUI_EventHandlerRC_Eat;
        }
        if (!ta_focus(obj)) {
            return 0;
        }
        vanilla = aaedit_map_key(im);
        act = ta_key_action(d, (unsigned)code, im->Qualifier, -1, &extend);
        if (act < 0 && vanilla >= 0) {
            act = ta_key_action(d, (unsigned)vanilla + 500, im->Qualifier, vanilla, &extend);
        }
    } else if (im->Class == IDCMP_VANILLAKEY && ta_focus(obj)) {
        vanilla = code;
        act = ta_key_action(d, (unsigned)code + 500, im->Qualifier, vanilla, &extend);
    } else {
        return 0;
    }
    if (act >= 0) {
        ta_action(obj, d, act, extend);
    } else if (vanilla < 0 || (im->Qualifier & TA_CMD)) {
        return 0; /* other Amiga-key shortcuts, Shift+Tab and the rest stay with the window */
    } else if ((vanilla >= 0x20 && vanilla <= 0x7E) || vanilla >= 0xA0) {
        if (!d->readonly) {
            ta_type_char(obj, d, (unsigned char)vanilla);
        }
    } else {
        return 0; /* Esc and other control codes */
    }
    ta_notify(obj, d);
    return MUI_EventHandlerRC_Eat;
}

static char* ta_strdup(char* old, const char* s) {
    char* n = NULL;
    FreeVec(old);
    if (s != NULL && (n = (char*)AllocVec((ULONG)strlen(s) + 1, MEMF_ANY)) != NULL) {
        strcpy(n, s);
    }
    return n;
}

/* Pen value to the typing style: in RGB mode the value is 0xRRGGBB, kept in the document's rgb table. */
static te_attr ta_pen_style(ta_data* d, ULONG v) {
    int k;
    if (!d->rgbmode) {
        return v & TE_PEN_MASK;
    }
    for (k = 1; k < d->doc.nrgb; k++) {
        if (d->doc.rgb[k] == v) {
            return (te_attr)k | TE_RGB;
        }
    }
    if (d->doc.nrgb < 1) {
        d->doc.nrgb = 1; /* index 0 means normal text */
    }
    if (d->doc.nrgb >= 256) {
        return 0;
    }
    d->doc.rgb[d->doc.nrgb] = v;
    return (te_attr)d->doc.nrgb++ | TE_RGB;
}

/* A style attribute set: on the selection when there is one, and always on the typing style. */
static void ta_style(Object* obj, ta_data* d, unsigned op, te_attr bit, ULONG v) {
    int lo, hi;
    if (te_selection(&d->doc, &lo, &hi)) {
        te_set_block(&d->doc, lo, hi, op, op == TE_BLOCK_COLOR ? ta_pen_style(d, v) : v);
        d->meta_changed = 1;
        ta_redraw(obj);
    }
    if (op == TE_BLOCK_COLOR) {
        d->doc.style = (d->doc.style & ~(TE_PEN_MASK | TE_RGB)) | ta_pen_style(d, v);
    } else {
        d->doc.style = v ? d->doc.style | bit : d->doc.style & ~bit;
    }
}

/* The attributes OM_NEW and OM_SET share (OM_NEW passes init 1). Returns 1 when the view needs a redraw. */
static int ta_apply(Object* obj, ta_data* d, struct TagItem* list, int init) {
    struct TagItem* state = list;
    struct TagItem* tag;
    int redraw = 0, lo, hi, x, y;
    while ((tag = NextTagItem(&state)) != NULL) {
        ULONG v = tag->ti_Data;
        switch (tag->ti_Tag) {
        case UPA_TextArea_Text:
            redraw |= ta_import(d, (const char*)v, 1);
            tag->ti_Data = (ULONG)(uintptr_t)d->doc.text; /* the notify delivers the buffer, never the caller's temporary string */
            break;
        case MUIA_TextEditor_Contents:
            redraw |= ta_import(d, (const char*)v, 0);
            break;
        case UPA_TextArea_Placeholder:
            d->placeholder = (const char*)v;
            redraw = 1;
            break;
        case UPA_TextArea_Error:
            redraw |= d->error != (v != 0);
            d->error = v != 0;
            break;
        case UPA_TextArea_MaxLen:
            d->doc.maxlen = (int)v;
            break;
        case UPA_TextArea_LookupCmd:
            d->lookup_cmd = ta_strdup(d->lookup_cmd, (const char*)v);
            break;
        case UPA_TextArea_SuggestCmd:
            d->suggest_cmd = ta_strdup(d->suggest_cmd, (const char*)v);
            break;
        case MUIA_TextEditor_ReadOnly:
            d->readonly = v != 0;
            redraw = 1;
            break;
        case MUIA_TextEditor_HasChanged:
            d->changed = v != 0;
            break;
        case MUIA_TextEditor_ContentsChanged:
            d->contents_changed = v != 0;
            break;
        case MUIA_TextEditor_MetaDataChanged:
            d->meta_changed = v != 0;
            break;
        case MUIA_TextEditor_Quiet:
            d->quiet = v != 0;
            if (!d->quiet && d->quiet_draw) {
                d->quiet_draw = 0;
                redraw = 1;
            }
            break;
        case MUIA_TextEditor_CursorX:
        case MUIA_TextEditor_CursorY:
            if (d->notifying) {
                break;
            }
            te_index_to_xy(&d->doc, d->doc.caret, &x, &y);
            te_xy_to_index(&d->doc, tag->ti_Tag == MUIA_TextEditor_CursorX ? (int)v : x, tag->ti_Tag == MUIA_TextEditor_CursorY ? (int)v : y, &lo);
            ta_moved(obj, d, lo, 0, 0);
            break;
        case MUIA_TextEditor_CursorIndex:
            if (!d->notifying) {
                ta_moved(obj, d, (int)v, 0, 0);
            }
            break;
        case MUIA_TextEditor_Prop_First:
            if (!d->notifying && d->top != (int)v) {
                d->top = (int)v;
                redraw = 1;
            }
            break;
        case MUIA_TextEditor_StyleBold:
            if (!d->notifying) {
                ta_style(obj, d, TE_BLOCK_BOLD, TE_BOLD, v);
            }
            break;
        case MUIA_TextEditor_StyleItalic:
            if (!d->notifying) {
                ta_style(obj, d, TE_BLOCK_ITALIC, TE_ITALIC, v);
            }
            break;
        case MUIA_TextEditor_StyleUnderline:
            if (!d->notifying) {
                ta_style(obj, d, TE_BLOCK_UNDERLINE, TE_UNDERLINE, v);
            }
            break;
        case MUIA_TextEditor_Pen:
            if (!d->notifying) {
                ta_style(obj, d, TE_BLOCK_COLOR, 0, v);
            }
            break;
        case MUIA_TextEditor_Flow:
            if (!d->notifying) {
                if (!te_selection(&d->doc, &lo, &hi)) {
                    lo = hi = d->doc.caret;
                }
                te_set_block(&d->doc, lo, hi, TE_BLOCK_FLOW, v);
                d->meta_changed = d->dirty = redraw = 1;
            }
            break;
        case MUIA_TextEditor_GlobalFlow:
            d->globalflow = (int)v;
            te_set_block(&d->doc, 0, d->doc.len, TE_BLOCK_FLOW, v);
            d->dirty = redraw = 1;
            break;
        case MUIA_TextEditor_Separator:
            if (!d->notifying) {
                te_set_line_attr(&d->doc, d->doc.caret, TE_SEP_MASK, (te_attr)(v & 0x1F) << TE_SEP_SHIFT);
                d->meta_changed = redraw = 1;
            }
            break;
        case MUIA_TextEditor_InsertMode:
            d->doc.overwrite = v == 0;
            redraw = 1;
            break;
        case MUIA_TextEditor_UndoLevels:
            te_set_levels(&d->doc, (int)v);
            break;
        case MUIA_TextEditor_TabSize:
            d->doc.tabsize = v == MUIV_TextEditor_TabSize_Default ? 4 : (int)v;
            break;
        case MUIA_TextEditor_ConvertTabs:
            d->doc.convert_tabs = v != 0;
            break;
        case MUIA_TextEditor_WrapBorder:
            d->wrapborder = (int)v;
            d->dirty = redraw = 1;
            break;
        case MUIA_TextEditor_WrapMode:
            d->wrapmode = (int)v;
            d->dirty = redraw = 1;
            break;
        case MUIA_TextEditor_WrapWords:
            d->wrapwords = v != 0; /* FALSE: soft wrap at the byte that overflows */
            d->dirty = redraw = 1;
            break;
        case MUIA_TextEditor_ImportHook:
            d->importhook = v;
            break;
        case MUIA_TextEditor_ImportWrap:
            d->importwrap = (int)v;
            break;
        case MUIA_TextEditor_ExportHook:
            d->exporthook = v;
            break;
        case MUIA_TextEditor_ExportWrap:
            d->exportwrap = (int)v;
            break;
        case MUIA_TextEditor_NumLock:
            d->numlock = v != 0;
            break;
        case MUIA_TextEditor_TypeAndSpell:
            d->typespell = v != 0;
            break;
        case MUIA_TextEditor_AutoClip:
            d->autoclip = v != 0;
            break;
        case MUIA_TextEditor_PasteStyles:
            d->pastestyles = v != 0;
            break;
        case MUIA_TextEditor_PasteColors:
            d->pastecolors = v != 0;
            break;
        case MUIA_TextEditor_MultiColorQuoting:
            d->multiquote = v != 0;
            redraw = 1;
            break;
        case MUIA_TextEditor_RGBMode:
            d->rgbmode = v != 0;
            break;
        case MUIA_TextEditor_ActiveObjectOnClick:
            d->activeonclick = v != 0;
            break;
        case MUIA_TextEditor_InVirtualGroup:
            d->invgroup = v != 0;
            break;
        case MUIA_TextEditor_HorizontalSlider:
            d->hslider = v != 0;
            break;
        case MUIA_TextEditor_FreeHoriz:
            d->freehoriz = v != 0;
            break;
        case MUIA_TextEditor_FreeVert:
            d->freevert = v != 0;
            break;
        case MUIA_TextEditor_Rows:
            d->rows = (int)v;
            break;
        case MUIA_TextEditor_Columns:
            d->cols = (int)v;
            break;
        case MUIA_TextEditor_ColorMap:
            d->colormap = (ULONG*)v;
            redraw = 1;
            break;
        case MUIA_TextEditor_KeyBindings:
            d->keys = (const te_key*)v;
            break;
        case MUIA_TextEditor_Keywords:
            d->keywords = (const char*)v;
            break;
        case MUIA_TextEditor_DoubleClickHook:
            d->dblhook = (struct Hook*)v;
            break;
        case MUIA_TextEditor_KeyUpFocus:
            d->keyupfocus = (Object*)v;
            break;
        case MUIA_TextEditor_InactiveContents:
            d->inactive = (const char*)v;
            redraw = 1;
            break;
        case MUIA_TextEditor_Slider:
            if (init && v != 0) {
                d->slider = (Object*)v;
                DoMethod(d->slider, MUIM_Notify, MUIA_Prop_First, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, MUIA_TextEditor_Prop_First, MUIV_TriggerValue);
            }
            break;
        }
    }
    return redraw;
}

static ULONG ta_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    ta_data* d;
    struct opSet nm;
    struct TagItem def[5];
    struct TagItem* tags = msg->ops_AttrList;
    int fixed = GetTagData(MUIA_TextEditor_FixedFont, FALSE, tags) != 0;
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_CycleChain, def[1].ti_Data = (ULONG)TRUE;
    def[2].ti_Tag = MUIA_FillArea, def[2].ti_Data = (ULONG)FALSE; /* the draw paints every pixel; a MUI fill first would flash */
    def[3].ti_Tag = fixed ? MUIA_Font : TAG_IGNORE, def[3].ti_Data = (ULONG)MUIV_Font_Fixed;
    def[4].ti_Tag = TAG_MORE, def[4].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)aatip_super_set(cl, obj, &nm, offsetof(ta_data, tip));
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj); /* BOOPSI instance data starts cleared; the tooltip slot above is already filled, so no memset */
    d->own_font = fixed || FindTagItem(MUIA_Font, tags) != NULL;
    d->line_cap = 32;
    d->pref_x = -1;
    d->wrapmode = MUIV_TextEditor_WrapMode_SoftWrap;
    d->wrapwords = d->freehoriz = d->freevert = 1;
    d->lines = (MtlLine*)AllocVec((ULONG)d->line_cap * sizeof(MtlLine), MEMF_ANY);
    if (!te_init(&d->doc, 0) || d->lines == NULL) {
        CoerceMethod(cl, obj, OM_DISPOSE);
        return 0;
    }
    ta_apply(obj, d, tags, 1);
    return (ULONG)obj;
}

static ULONG ta_dispose(struct IClass* cl, Object* obj, Msg msg) {
    ta_data* d = INST_DATA(cl, obj);
    if (d->slider != NULL) {
        DoMethod(d->slider, MUIM_KillNotifyObj, MUIA_Prop_First, (ULONG)obj);
    }
    te_free(&d->doc);
    FreeVec(d->lines);
    FreeVec(d->sbuf);
    FreeVec(d->lookup_cmd);
    FreeVec(d->suggest_cmd);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG ta_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    ta_data* d = INST_DATA(cl, obj);
    if (ta_apply(obj, d, msg->ops_AttrList, 0)) {
        ta_redraw(obj);
    }
    if (!d->notifying) {
        ta_notify(obj, d);
    }
    return aatip_super_set(cl, obj, msg, offsetof(ta_data, tip));
}

static ULONG ta_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    ta_data* d = INST_DATA(cl, obj);
    ULONG id = msg->opg_AttrID, v[TA_NOTES];
    int k;
    for (k = 0; k < TA_NOTES; k++) {
        if (ta_note_tags[k] == id) {
            ta_values(obj, d, v);
            *msg->opg_Storage = v[k];
            return TRUE;
        }
    }
    switch (id) {
    case UPA_TextArea_Text:
    case MUIA_TextEditor_Contents: /* TextEditor gives a copy here; this is the live buffer, valid until the next edit */
        *msg->opg_Storage = (ULONG)(uintptr_t)d->doc.text;
        return TRUE;
    case UPA_TextArea_Error: *msg->opg_Storage = (ULONG)d->error; return TRUE;
    case UPA_TextArea_MaxLen: *msg->opg_Storage = (ULONG)d->doc.maxlen; return TRUE;
    case UPA_TextArea_Placeholder: *msg->opg_Storage = (ULONG)(uintptr_t)d->placeholder; return TRUE;
    case UPA_TextArea_LookupCmd: *msg->opg_Storage = (ULONG)(uintptr_t)d->lookup_cmd; return TRUE;
    case UPA_TextArea_SuggestCmd: *msg->opg_Storage = (ULONG)(uintptr_t)d->suggest_cmd; return TRUE;
    case MUIA_TextEditor_ReadOnly: *msg->opg_Storage = (ULONG)d->readonly; return TRUE;
    case MUIA_TextEditor_ContentsChanged: *msg->opg_Storage = (ULONG)d->contents_changed; return TRUE;
    case MUIA_TextEditor_MetaDataChanged: *msg->opg_Storage = (ULONG)d->meta_changed; return TRUE;
    case MUIA_TextEditor_Quiet: *msg->opg_Storage = (ULONG)d->quiet; return TRUE;
    case MUIA_TextEditor_InsertMode: *msg->opg_Storage = (ULONG)!d->doc.overwrite; return TRUE;
    case MUIA_TextEditor_UndoLevels: *msg->opg_Storage = (ULONG)d->doc.levels; return TRUE;
    case MUIA_TextEditor_TabSize: *msg->opg_Storage = (ULONG)d->doc.tabsize; return TRUE;
    case MUIA_TextEditor_ConvertTabs: *msg->opg_Storage = (ULONG)d->doc.convert_tabs; return TRUE;
    case MUIA_TextEditor_WrapBorder: *msg->opg_Storage = (ULONG)d->wrapborder; return TRUE;
    case MUIA_TextEditor_WrapMode: *msg->opg_Storage = (ULONG)d->wrapmode; return TRUE;
    case MUIA_TextEditor_WrapWords: *msg->opg_Storage = (ULONG)d->wrapwords; return TRUE;
    case MUIA_TextEditor_ImportHook: *msg->opg_Storage = (ULONG)d->importhook; return TRUE;
    case MUIA_TextEditor_ImportWrap: *msg->opg_Storage = (ULONG)d->importwrap; return TRUE;
    case MUIA_TextEditor_ExportHook: *msg->opg_Storage = (ULONG)d->exporthook; return TRUE;
    case MUIA_TextEditor_ExportWrap: *msg->opg_Storage = (ULONG)d->exportwrap; return TRUE;
    case MUIA_TextEditor_GlobalFlow: *msg->opg_Storage = (ULONG)d->globalflow; return TRUE;
    case MUIA_TextEditor_NumLock: *msg->opg_Storage = (ULONG)d->numlock; return TRUE;
    case MUIA_TextEditor_TypeAndSpell: *msg->opg_Storage = (ULONG)d->typespell; return TRUE;
    case MUIA_TextEditor_AutoClip: *msg->opg_Storage = (ULONG)d->autoclip; return TRUE;
    case MUIA_TextEditor_PasteStyles: *msg->opg_Storage = (ULONG)d->pastestyles; return TRUE;
    case MUIA_TextEditor_PasteColors: *msg->opg_Storage = (ULONG)d->pastecolors; return TRUE;
    case MUIA_TextEditor_MultiColorQuoting: *msg->opg_Storage = (ULONG)d->multiquote; return TRUE;
    case MUIA_TextEditor_RGBMode: *msg->opg_Storage = (ULONG)d->rgbmode; return TRUE;
    case MUIA_TextEditor_ActiveObjectOnClick: *msg->opg_Storage = (ULONG)d->activeonclick; return TRUE;
    case MUIA_TextEditor_InVirtualGroup: *msg->opg_Storage = (ULONG)d->invgroup; return TRUE;
    case MUIA_TextEditor_HorizontalSlider: *msg->opg_Storage = (ULONG)d->hslider; return TRUE;
    case MUIA_TextEditor_FreeHoriz: *msg->opg_Storage = (ULONG)d->freehoriz; return TRUE;
    case MUIA_TextEditor_FreeVert: *msg->opg_Storage = (ULONG)d->freevert; return TRUE;
    case MUIA_TextEditor_Rows: *msg->opg_Storage = (ULONG)d->rows; return TRUE;
    case MUIA_TextEditor_Columns: *msg->opg_Storage = (ULONG)d->cols; return TRUE;
    case MUIA_TextEditor_FixedFont: *msg->opg_Storage = (ULONG)d->own_font; return TRUE;
    case MUIA_TextEditor_ColorMap: *msg->opg_Storage = (ULONG)(uintptr_t)d->colormap; return TRUE;
    case MUIA_TextEditor_KeyBindings: *msg->opg_Storage = (ULONG)(uintptr_t)d->keys; return TRUE;
    case MUIA_TextEditor_Keywords: *msg->opg_Storage = (ULONG)(uintptr_t)d->keywords; return TRUE;
    case MUIA_TextEditor_MatchedKeyword: *msg->opg_Storage = (ULONG)(uintptr_t)d->matched; return TRUE;
    case MUIA_TextEditor_DoubleClickHook: *msg->opg_Storage = (ULONG)(uintptr_t)d->dblhook; return TRUE;
    case MUIA_TextEditor_KeyUpFocus: *msg->opg_Storage = (ULONG)(uintptr_t)d->keyupfocus; return TRUE;
    case MUIA_TextEditor_InactiveContents: *msg->opg_Storage = (ULONG)(uintptr_t)d->inactive; return TRUE;
    case MUIA_TextEditor_Slider: *msg->opg_Storage = (ULONG)(uintptr_t)d->slider; return TRUE;
    case MUIA_TextEditor_CursorPosition: *msg->opg_Storage = (ULONG)(uintptr_t)&d->crect; return TRUE;
    case MUIA_TextEditor_Prop_DeltaFactor: *msg->opg_Storage = (ULONG)(aa_live(obj) ? aa_text_height(&d->aa, obj) : 1); return TRUE;
    }
    if (aatip_get(msg, &d->tip)) {
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

/* x/y with the SetBlock Min and Max values to an index */
static int ta_xy(ta_data* d, LONG x, LONG y) {
    int i = 0, n = te_line_count(&d->doc);
    y = y == MUIV_TextEditor_SetBlock_Min ? 0 : y == MUIV_TextEditor_SetBlock_Max ? n - 1 : y;
    te_xy_to_index(&d->doc, x < 0 ? 0 : (int)x, (int)y, &i);
    return x == MUIV_TextEditor_SetBlock_Max ? te_line_end(&d->doc, i) : i;
}

/* the TextEditor methods; ret is set and 1 returned when msg was one of them */
static int ta_method(Object* obj, ta_data* d, Msg msg, ULONG* ret) {
    te_doc* t = &d->doc;
    int lo, hi, k;
    *ret = TRUE;
    switch (msg->MethodID) {
    case MUIM_TextEditor_HandleError:
        DisplayBeep(NULL);
        break;
    case MUIM_TextEditor_AddKeyBindings:
        d->extra = (const te_key*)((ULONG*)msg)[1];
        break;
    case MUIM_TextEditor_ARexxCmd: {
        struct MUIP_TextEditor_ARexxCmd* m = (struct MUIP_TextEditor_ARexxCmd*)msg;
        char* res = NULL;
        int clip = 0, steps = t->nsteps, upos = t->upos, len = t->len;
        if (m->command == NULL || !te_rexx(t, (const char*)m->command, d->readonly, &res, &clip)) {
            *ret = FALSE;
            break;
        }
        if (clip) {
            ta_action(obj, d, clip == 'x' ? TE_KA_CUT : clip == 'c' ? TE_KA_COPY : TE_KA_PASTE, 0);
        } else if (t->nsteps != steps || t->upos != upos || t->len != len) {
            k = t->caret;
            ta_edited(obj, d);
            t->caret = k;
        } else {
            ta_moved(obj, d, t->caret, 0, 1);
        }
        *ret = res != NULL ? (ULONG)(uintptr_t)res : TRUE; /* GETLINE / GETCURSOR: the caller frees the string with FreeVec */
        break;
    }
    case MUIM_TextEditor_ClearText:
        te_set_text(t, "", 0, NULL);
        t->caret = 0;
        ta_edited(obj, d);
        break;
    case MUIM_TextEditor_ExportText: /* a copy the caller frees with FreeVec, as TextEditor's */
        *ret = ta_export(d, 0, t->len);
        break;
    case MUIM_TextEditor_ExportBlock: {
        struct MUIP_TextEditor_ExportBlock* m = (struct MUIP_TextEditor_ExportBlock*)msg;
        if (m->flags & MUIF_TextEditor_ExportBlock_TakeBlock) {
            if (!te_selection(t, &lo, &hi)) {
                *ret = 0;
                break;
            }
        } else {
            lo = ta_xy(d, m->startx, m->starty);
            hi = ta_xy(d, m->stopx, m->stopy);
        }
        if (m->flags & MUIF_TextEditor_ExportBlock_FullLines) {
            lo = te_line_home(t, lo);
            hi = te_line_end(t, hi);
            hi = hi < t->len ? hi + 1 : hi;
        }
        *ret = ta_export(d, lo, hi);
        break;
    }
    case MUIM_TextEditor_InsertText: {
        struct MUIP_TextEditor_InsertText* m = (struct MUIP_TextEditor_InsertText*)msg;
        if (m->pos != (LONG)MUIV_TextEditor_InsertText_Cursor) {
            t->caret = t->anchor = m->pos == (LONG)MUIV_TextEditor_InsertText_Top ? 0 : t->len;
        }
        if (m->text != NULL && te_type(t, (const char*)m->text, (int)strlen((const char*)m->text)) > 0) {
            ta_edited(obj, d);
        }
        break;
    }
    case MUIM_TextEditor_MacroBegin:
        t->macro_rec = 1;
        t->macro_n = 0;
        break;
    case MUIM_TextEditor_MacroEnd:
        t->macro_rec = 0;
        break;
    case MUIM_TextEditor_MacroExecute:
        if (t->macro_n == 0) {
            ta_error(obj, Error_NoMacroDefined);
            *ret = FALSE;
            break;
        }
        t->macro_rec = 0;
        for (k = 0; k < t->macro_n; k++) {
            if (t->macro[k].action < 0) {
                ta_type_char(obj, d, t->macro[k].c);
            } else {
                ta_action(obj, d, t->macro[k].action, 0);
            }
        }
        break;
    case MUIM_TextEditor_Replace: {
        struct MUIP_TextEditor_Replace* m = (struct MUIP_TextEditor_Replace*)msg;
        if (!te_selection(t, &lo, &hi) || d->readonly) {
            *ret = FALSE;
            break;
        }
        te_type(t, m->NewString != NULL ? (const char*)m->NewString : "", m->NewString != NULL ? (int)strlen((const char*)m->NewString) : 0);
        ta_edited(obj, d);
        break;
    }
    case MUIM_TextEditor_Search: {
        struct MUIP_TextEditor_Search* m = (struct MUIP_TextEditor_Search*)msg;
        if (m->SearchString == NULL || !te_search(t, (const char*)m->SearchString, m->Flags, &lo, &hi)) {
            *ret = FALSE;
            break;
        }
        t->anchor = lo;
        ta_moved(obj, d, hi, 0, 1);
        break;
    }
    case MUIM_TextEditor_MarkText: {
        struct MUIP_TextEditor_MarkText* m = (struct MUIP_TextEditor_MarkText*)msg;
        /* MarkText_All and MarkText_None are both -1 in the header; as TextEditor, -1 in start_crsr_x marks all, and an empty range
         * (start == stop) removes the mark */
        if (m->start_crsr_x == MUIV_TextEditor_MarkText_All) {
            t->anchor = 0;
            ta_moved(obj, d, t->len, 0, 1);
        } else {
            t->anchor = ta_xy(d, m->start_crsr_x, m->start_crsr_y);
            ta_moved(obj, d, ta_xy(d, m->stop_crsr_x, m->stop_crsr_y), 0, 1);
        }
        break;
    }
    case MUIM_TextEditor_QueryKeyAction:
        *ret = (ULONG)(uintptr_t)te_query_key(d->extra, d->keys, (int)((struct MUIP_TextEditor_QueryKeyAction*)msg)->keyAction);
        break;
    case MUIM_TextEditor_SetBlock: {
        struct MUIP_TextEditor_SetBlock* m = (struct MUIP_TextEditor_SetBlock*)msg;
        unsigned op = (unsigned)m->operation;
        lo = ta_xy(d, m->startx, m->starty);
        hi = ta_xy(d, m->stopx, m->stopy);
        for (k = 1; k <= TE_BLOCK_FLOW; k <<= 1) {
            if (op & (unsigned)k) {
                te_set_block(t, lo, hi, (unsigned)k, k == TE_BLOCK_COLOR ? ta_pen_style(d, m->value) : m->value);
            }
        }
        d->meta_changed = d->dirty = 1;
        ta_redraw(obj);
        break;
    }
    case MUIM_TextEditor_BlockInfo: {
        struct MUIP_TextEditor_BlockInfo* m = (struct MUIP_TextEditor_BlockInfo*)msg;
        int x0, y0, x1, y1;
        if (!te_selection(t, &lo, &hi)) {
            *ret = FALSE;
            break;
        }
        te_index_to_xy(t, lo, &x0, &y0);
        te_index_to_xy(t, hi, &x1, &y1);
        *m->startx = x0;
        *m->starty = y0;
        *m->stopx = x1;
        *m->stopy = y1;
        break;
    }
    case MUIM_TextEditor_CursorXYToIndex: {
        struct MUIP_TextEditor_CursorXYToIndex* m = (struct MUIP_TextEditor_CursorXYToIndex*)msg;
        int i = 0;
        *ret = (ULONG)te_xy_to_index(t, (int)m->x, (int)m->y, &i);
        *m->index = i;
        break;
    }
    case MUIM_TextEditor_IndexToCursorXY: {
        struct MUIP_TextEditor_IndexToCursorXY* m = (struct MUIP_TextEditor_IndexToCursorXY*)msg;
        int x = 0, y = 0;
        *ret = (ULONG)te_index_to_xy(t, (int)m->index, &x, &y);
        *m->x = x;
        *m->y = y;
        break;
    }
    case MUIM_TextEditor_Redraw:
        d->dirty = 1;
        ta_redraw(obj);
        break;
    case MUIM_TextEditor_TestPos: {
        struct MUIP_TextEditor_TestPos* m = (struct MUIP_TextEditor_TestPos*)msg;
        ta_geom g;
        int i, x = 0, y = 0;
        if (!aa_live(obj) || m->mx < _mleft(obj) || m->my < _mtop(obj) || m->mx > _mright(obj) || m->my > _mbottom(obj)) {
            *ret = FALSE;
            break;
        }
        ta_ensure(obj, d, &g);
        i = ta_offset_at(obj, d, &g, (int)m->mx, (int)m->my, 0);
        te_index_to_xy(t, i, &x, &y);
        *m->index = i;
        *m->cursorx = x;
        *m->cursory = y;
        break;
    }
    default:
        return 0;
    }
    ta_notify(obj, d);
    return 1;
}

static ULONG __attribute__((used)) ta_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aatextarea_dispatch(void);
const struct aa_class_desc aatextarea_class_desc = {MUIC_Area, sizeof(ta_data), aatextarea_dispatch, &g_textarea_class};
__asm__(".text\n.even\n.globl _aatextarea_dispatch\n_aatextarea_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _ta_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) ta_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    ULONG ret;
    switch (msg->MethodID) {
    case MUIM_GoActive: /* MUI's own white line around the active object: the text area draws its own ring */
    case MUIM_GoInactive:
    case AA_MUIM_ActiveBorder:
        return TRUE;
    case OM_NEW:
        return ta_new(cl, obj, (struct opSet*)msg);
    case OM_DISPOSE:
        return ta_dispose(cl, obj, msg);
    case OM_SET:
        return ta_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return ta_get(cl, obj, (struct opGet*)msg);
    case UPM_Shared_Fire: {
        ta_data* d = INST_DATA(cl, obj);
        return aatip_fire(obj, &d->aa, &d->tip);
    }
    case MUIM_Show:
        ((ta_data*)INST_DATA(cl, obj))->shown = 1;
        break;
    case MUIM_Hide:
        ((ta_data*)INST_DATA(cl, obj))->shown = 0;
        aatip_drop(obj);
        break;
    case MUIM_HandleEvent:
        return ta_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    case MUIM_Setup:
        return ta_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return ta_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return ta_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return ta_draw(cl, obj, (struct MUIP_Draw*)msg);
    case UPM_TextArea_Redraw:
        ((ta_data*)INST_DATA(cl, obj))->arrived = ta_focus(obj);
        aa_redraw(obj, MADF_DRAWOBJECT);
        return 0;
    }
    if (ta_method(obj, (ta_data*)INST_DATA(cl, obj), msg, &ret)) {
        return ret;
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewTextArea(const struct TagItem* tags) {
    if (g_textarea_class == NULL) {
        g_textarea_class = AA_CLASS_CREATE(&aatextarea_class_desc);
    }
    if (g_textarea_class == NULL) {
        return NULL;
    }
    return NewObjectA(g_textarea_class->mcc_Class, NULL, (struct TagItem*)tags);
}

void mui_aatextarea_class_free(void) {
    if (g_textarea_class != NULL) {
        MUI_DeleteCustomClass(g_textarea_class);
        g_textarea_class = NULL;
    }
}
