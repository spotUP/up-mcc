/* Selecta_AAField (I667h, design section 3.4). Same dispatcher pattern as mui_aatextarea_class.c: a MUIC_Area subclass that owns its
 * single line of text (field own edit, 2026-11-25). No MUIC_String inside: the wrapped String let Intuition paint the gadget in the
 * prefs font and pens on events the edit hook missed (rig 3: a triple click turned the release date to topaz under a bar). Colours,
 * outline and radius come from map/mui_aa.c (mui_aa_field_*); the frame paint and the clipboard are shared with the textarea
 * (mui_aaedit.c); caret, selection, word and scroll maths are mui_text_lines.c (host tested). The class answers the MUIA_String_*
 * attributes callers use (Contents with notify, MaxLen, Acknowledge on Return, Accept, Reject, Secret, BufferPos, Integer, Format, AdvanceOnCR, AttachedList,
 * EditHook), so UPA_Field_String is
 * the field itself. */
#include "mui_aafield_class.h"
#include "mui_aa_class.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <devices/inputevent.h>
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <intuition/intuition.h>
#include <intuition/sghooks.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>
#include <mcc/up.h>

#include "map/mui_aa.h"
#include "map/up_bsedit.h"
#include "mui_aa_draw.h"
#include "mui_aaedit.h"
#include "mui_aatip.h"
#include "mui_text_lines.h"

extern struct Library* MUIMasterBase;

#define AAFIELD_DEF_MAXLEN 80 /* MUI's String default; MaxLen counts the NUL */
#define AAFIELD_FIT_BUF 256   /* shortcut: unfocused text and placeholder are measured cut at 255 bytes, upgrade if a field shows more */
#define SHIFT_QUALS (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)
#define CMD_QUALS (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)

typedef struct aafield_data {
    char* buf;   /* cap bytes, NUL terminated: MUIA_String_Contents */
    char* stars; /* MUIA_String_Secret: cap bytes of '*' standing in for buf in every measure and draw; NULL when not secret */
    int cap, len, caret, anchor, scroll;
    int dragging;        /* left button held after a click inside: mouse moves extend the selection */
    int clicks;          /* 1, 2, 3: caret, word, all (the count of quick clicks on one spot) */
    int click_off;       /* text offset of the last click */
    ULONG click_s, click_us;
    const char* accept; /* MUIA_String_Accept: the bytes typing and pasting may insert; NULL = any; must outlive the field */
    const char* reject; /* MUIA_String_Reject: bytes typing and pasting may never insert, checked before accept; must outlive the field */
    Object* attached;   /* MUIA_String_AttachedList: Up and Down move this list's MUIA_List_Active */
    int format;         /* MUIA_String_Format: MUIV_String_Format_Left/Center/Right for the inactive text */
    int advance_cr;     /* MUIA_String_AdvanceOnCR: Return also activates the next cycle chain object */
    mui_aa_field_t m;
    int max_w;
    const char* placeholder;
    aa_ctx aa;
    int shown;     /* MUIM_Show seen, MUIM_Hide not yet (AA_SHOWN_CASES); outside aa_ctx, whose ABI 2 layout is frozen */
    int esc_close; /* I1360: Esc in the active field requests the window close */
    int error;     /* UPA_Field_Error: ERROR outline until the next edit */
    LONG key;      /* UPA_Field_Key: last Up, Down, Esc or Tab raw code */
    int columns;   /* MUIA_BetterString_Columns: default width in characters, 0 = MUI default */
    int no_input;  /* MUIA_BetterString_NoInput: typing, pasting and cutting refused */
    int hotkey;    /* made as UP-HotkeyString (aahotkeystring_class_desc) */
    int snoop;     /* MUIA_HotkeyString_Snoop (default TRUE): a key press writes its commodities description instead of typing */
    int ix;        /* MUIA_HotkeyString_IX: stored only (shortcut: the description is always the ParseIX text form; upgrade if an app reads it) */
    int stay_active;      /* MUIA_BetterString_StayActive: Return never advances, a click outside gives the activation back */
    int arrived;          /* became the active object; cleared by the next input event (aaedit_is_tab) */
    int keep_active;      /* a click outside landed while stay_active: the next ActiveObject change is undone */
    Object* key_up;       /* MUIA_BetterString_KeyUpFocus: Up activates this object */
    Object* key_down;     /* MUIA_BetterString_KeyDownFocus: Down activates this object */
    const char* inactive; /* MUIA_BetterString_InactiveContents: shown muted while empty and inactive; not copied */
    int no_shortcuts;     /* MUIA_BetterString_NoShortcuts: the Amiga-key clipboard and select-all keys stay with the window */
    int select_active;    /* MUIA_BetterString_SelectOnActive: becoming the active object selects all */
    int was_focus;        /* focus at the last ActiveObject change, for SelectOnActive */
    int no_notify;        /* MUIA_BetterString_NoNotify: Contents changes are not announced */
    int notify_pending;   /* an edit happened under NoNotify: announced when NoNotify goes back to FALSE */
    char* alt;            /* cap bytes: the text before the last edit run (undo_state 1) or after the undo (undo_state 2) */
    int alt_len, alt_caret, undo_state, in_run;
    char* orig;           /* cap bytes: the text when the field became active, for DoAction_Revert (swapped back by a second call) */
    int orig_len;
    struct Hook* edit_hook; /* MUIA_String_EditHook: Intuition string edit hook, called with SGH_KEY after each edit and on Return */
    char* prev;             /* cap bytes: the text before the current edit (the hook's PrevBuffer; restored when it drops SGA_USE) */
    int prev_len, prev_caret;
    UWORD ev_code, ev_qual; /* the key event being handled, for the hook's IEvent and Code */
    int comp_lo, comp_end, comp_index, comp_on; /* file completion: replaced range start, caret after it, match index */
    char comp_part[108];  /* the name part the user typed before the first completion */
    struct MUI_EventHandlerNode ehn;
    aatip_slot tip;
} aafield_data;

typedef struct aafield_fit {
    aafield_data* d;
    Object* obj;
} aafield_fit;

static struct MUI_CustomClass* g_class;
static struct MUI_CustomClass* g_hotkey_class; /* UP-HotkeyString: this class under another name, Snoop on */
static struct MUI_CustomClass* g_argstring_class; /* UP-Argstring: this class under another name, nothing else changes */
static uint32_t g_made;

/* The bytes measured and drawn: the contents, or as many '*' for a secret field. Writable, so a measure can cut it in place. */
static char* aafield_shown(aafield_data* d) {
    if (d->stars == NULL) {
        return d->buf;
    }
    memset(d->stars, '*', (size_t)d->len);
    d->stars[d->len] = '\0';
    return d->stars;
}

/* MtlMeasure over aafield_shown: ink width of the first len bytes, cut in place for the call (no length limit). */
static int aafield_measure(void* ctx, const char* s, int len) {
    aafield_fit* f = (aafield_fit*)ctx;
    char* w = (char*)s;
    char keep = w[len];
    int px;
    w[len] = '\0';
    px = aa_text_width(&f->d->aa, f->obj, w);
    w[len] = keep;
    return px;
}

/* mui_aa_width_fn of mui_aa_text_fit, whose strings may be read-only: measured from a copy. */
static int aafield_width(void* ctx, const char* s, int len) {
    aafield_fit* f = (aafield_fit*)ctx;
    char b[AAFIELD_FIT_BUF];
    if (len >= AAFIELD_FIT_BUF) {
        len = AAFIELD_FIT_BUF - 1;
    }
    memcpy(b, s, (size_t)len);
    b[len] = '\0';
    return aa_text_width(&f->d->aa, f->obj, b);
}

static int aafield_focus(Object* obj) {
    ULONG active = 0;
    if (!aa_live(obj)) {
        return 0;
    }
    GetAttr(MUIA_Window_ActiveObject, _win(obj), &active);
    return (Object*)active == obj;
}

static int aafield_disabled(Object* obj) {
    ULONG dis = 0;
    GetAttr(MUIA_Disabled, obj, &dis);
    return dis != 0;
}

static void aafield_redraw(Object* obj) {
    if (aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
}

/* Copy s into the buffer (cut to MaxLen - 1). Returns 1 when the text changed; s == the buffer (an edit announcing itself) is no change. */
static int aafield_set_text(aafield_data* d, const char* s) {
    int n;
    if (s == d->buf) {
        return 0;
    }
    if (s == NULL) {
        s = "";
    }
    n = (int)strlen(s);
    if (n > d->cap - 1) {
        n = d->cap - 1;
    }
    memmove(d->buf, s, (size_t)n);
    d->buf[n] = '\0';
    d->len = d->caret = d->anchor = n;
    return 1;
}

static void aafield_moved(Object* obj, aafield_data* d, int off, int extend) {
    d->in_run = 0;
    d->caret = off;
    if (!extend) {
        d->anchor = off;
    }
    aafield_redraw(obj);
}

/* MUIA_String_EditHook, as Intuition calls a string gadget's edit hook: SGH_KEY with an SGWork whose WorkBuffer already holds the
 * edit (here the field buffer itself, MaxChars bytes) and PrevBuffer the text before it. The hook may change WorkBuffer, NumChars,
 * BufferPos and Actions. Gadget and GadgetInfo are NULL (the field has no Intuition gadget); StringInfo describes the text before.
 * Returns the Actions the hook leaves (actions unchanged when there is no hook or it returns 0, unknown command).
 * shortcut: the hook hears edits and Return, not cursor moves or clicks (SGH_CLICK); SGA_REUSE is ignored. Upgrade if a caller needs them. */
static LONG aafield_atol(const char* s);

static ULONG aafield_hook(Object* obj, aafield_data* d, UWORD op, ULONG actions) {
    struct SGWork w;
    struct StringInfo si;
    struct InputEvent ie;
    ULONG cmd = SGH_KEY;
    int n;
    if (d->edit_hook == NULL) {
        return actions;
    }
    memset(&w, 0, sizeof(w));
    memset(&si, 0, sizeof(si));
    memset(&ie, 0, sizeof(ie));
    ie.ie_Class = IECLASS_RAWKEY;
    ie.ie_Code = d->ev_code;
    ie.ie_Qualifier = d->ev_qual;
    si.Buffer = si.UndoBuffer = (STRPTR)d->prev;
    si.BufferPos = si.UndoPos = (WORD)d->prev_caret;
    si.MaxChars = (WORD)d->cap;
    si.NumChars = (WORD)d->prev_len;
    si.LongInt = aafield_atol(d->prev);
    w.StringInfo = &si;
    w.WorkBuffer = (STRPTR)d->buf;
    w.PrevBuffer = (STRPTR)d->prev;
    w.IEvent = &ie;
    w.Code = op == EO_INSERTCHAR && d->caret > 0 ? (UWORD)(UBYTE)d->buf[d->caret - 1] : op == EO_ENTER ? 0x0D : 0;
    w.BufferPos = (WORD)d->caret;
    w.NumChars = (WORD)d->len;
    w.Actions = actions;
    w.LongInt = aafield_atol(d->buf);
    w.EditOp = op;
    if (CallHookPkt(d->edit_hook, &w, &cmd) == 0) {
        return actions;
    }
    n = w.NumChars < 0 ? 0 : w.NumChars > d->cap - 1 ? d->cap - 1 : w.NumChars;
    d->buf[n] = '\0';
    d->len = n;
    d->caret = w.BufferPos < 0 ? 0 : w.BufferPos > n ? n : w.BufferPos;
    if (!(w.Actions & SGA_USE)) { /* refused: the text before stays */
        memcpy(d->buf, d->prev, (size_t)d->prev_len + 1);
        d->len = d->prev_len, d->caret = d->prev_caret;
    }
    if ((w.Actions & SGA_BEEP) && aa_live(obj)) {
        DisplayBeep(_screen(obj));
    }
    return w.Actions;
}

/* Return: Integer and Acknowledge notify; AdvanceOnCR moves on. Also the hook's SGA_END. */
static void aafield_ack(struct IClass* cl, Object* obj, aafield_data* d);

static void aafield_announce(Object* obj, aafield_data* d) {
    d->error = 0;
    d->anchor = d->caret;
    aafield_redraw(obj);
    d->comp_on = 0;
    if (d->no_notify) {
        d->notify_pending = 1;
        return;
    }
    set(obj, MUIA_String_Contents, (ULONG)(uintptr_t)d->buf);
}

/* After an edit: the edit hook, then clear the error, repaint, announce the text (set notifies; the pointer is the buffer, so no copy). */
static void aafield_edited(Object* obj, aafield_data* d) {
    UWORD op = d->len == d->prev_len + 1 ? EO_INSERTCHAR
               : d->len == d->prev_len - 1 ? (d->caret < d->prev_caret ? EO_DELBACKWARD : EO_DELFORWARD)
               : d->len == 0 ? EO_CLEAR : EO_BIGCHANGE;
    ULONG act = aafield_hook(obj, d, op, SGA_USE);
    if (!(act & SGA_USE)) {
        d->anchor = d->caret;
        aafield_redraw(obj);
        return;
    }
    aafield_announce(obj, d);
    if (act & SGA_END) {
        aafield_ack(g_class->mcc_Class, obj, d);
    } else if ((act & (SGA_NEXTACTIVE | SGA_PREVACTIVE)) && _win(obj) != NULL) {
        set(_win(obj), MUIA_Window_ActiveObject, (ULONG)(act & SGA_NEXTACTIVE ? MUIV_Window_ActiveObject_Next : MUIV_Window_ActiveObject_Prev));
    }
}

/* Undo snapshot before an edit. Typing, Backspace and Delete in a row (run = 1) are one undo step, as BetterString. */
static void aafield_keep(aafield_data* d) {
    memcpy(d->prev, d->buf, (size_t)d->len + 1);
    d->prev_len = d->len, d->prev_caret = d->caret;
}

static void aafield_snap(aafield_data* d, int run) {
    aafield_keep(d); /* every edit snaps first, so prev is the text before it */
    if (!(run && d->in_run && d->undo_state == 1)) {
        memcpy(d->alt, d->buf, (size_t)d->len + 1);
        d->alt_len = d->len, d->alt_caret = d->caret, d->undo_state = 1;
    }
    d->in_run = run;
}

/* swaps the text with the cap bytes of other (len *olen); the caret goes to *ocaret, which takes the old caret */
static void aafield_swap(aafield_data* d, char* other, int* olen, int* ocaret) {
    int i, n = d->len > *olen ? d->len : *olen, t;
    for (i = 0; i <= n; i++) {
        char c = d->buf[i];
        d->buf[i] = other[i], other[i] = c;
    }
    t = d->len, d->len = *olen, *olen = t;
    t = d->caret, d->caret = *ocaret > d->len ? d->len : *ocaret, *ocaret = t;
}

/* MUIA_String_Integer as MUI reads it: a leading decimal number (sign allowed), 0 when the text is not one. */
static LONG aafield_atol(const char* s) {
    LONG v = 0;
    int neg = 0;
    while (*s == ' ') {
        s++;
    }
    if (*s == '-' || *s == '+') {
        neg = *s++ == '-';
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
    }
    return neg ? -v : v;
}

/* "%ld" into out (12 bytes) without pulling in a printf. */
static void aafield_ltoa(LONG v, char* out) {
    char tmp[12];
    int n = 0;
    ULONG u = v < 0 ? (ULONG)0 - (ULONG)v : (ULONG)v;
    do {
        tmp[n++] = (char)('0' + u % 10);
        u /= 10;
    } while (u != 0);
    if (v < 0) {
        *out++ = '-';
    }
    while (n > 0) {
        *out++ = tmp[--n];
    }
    *out = 0;
}

static int aafield_selection(const aafield_data* d, int* lo, int* hi) {
    return mtl_sel_range(d->anchor, d->caret, d->len, lo, hi);
}

/* Keep the bytes a single line may hold and MUIA_String_Accept allows; s is changed in place. Returns the new length. */
static int aafield_filter(const aafield_data* d, char* s, int n) {
    int i, k = 0;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if ((c >= 0x20 && c <= 0x7E) || c >= 0xA0) {
            if ((d->reject == NULL || strchr(d->reject, (int)c) == NULL) && (d->accept == NULL || strchr(d->accept, (int)c) != NULL)) {
                s[k++] = (char)c;
            }
        }
    }
    return k;
}

/* Replace the selection (or insert at the caret) by s. Returns 1 when the text changed. */
static int aafield_put(aafield_data* d, const char* s, int slen) {
    int lo, hi, put;
    if (!aafield_selection(d, &lo, &hi)) {
        lo = hi = d->caret;
    }
    put = mtl_replace(d->buf, d->cap, &d->len, lo, hi, s, slen);
    d->caret = lo + put;
    return hi > lo || put > 0;
}

static void aafield_key(Object* obj, aafield_data* d, LONG code) {
    d->key = code;
    SetAttrs(obj, UPA_Field_Key, (ULONG)code, TAG_DONE); /* notify only */
}

/* Ctrl or Amiga + C/X/V/A, as the textarea. Returns 1 when the key was a clipboard or select-all command (handled). */
static int aafield_clipboard_key(Object* obj, aafield_data* d, int code, int qual) {
    int lo, hi, edited = 0;
    int key = mtl_clip_key(code, qual & CMD_QUALS);
    if (key == 'a') {
        d->anchor = 0;
        aafield_moved(obj, d, d->len, 1);
        return 1;
    }
    if (key == 'c' || key == 'x') {
        if (aafield_selection(d, &lo, &hi) && d->stars == NULL) { /* a secret never goes to the clipboard */
            aaedit_clip_put(d->buf + lo, hi - lo);
            if (key == 'x') {
                aafield_snap(d, 0);
                edited = aafield_put(d, "", 0);
            }
        }
    } else if (key == 'v') {
        char* t = (char*)AllocVec((ULONG)d->cap, MEMF_ANY);
        if (t != NULL) {
            int n = aafield_filter(d, t, aaedit_clip_get(t, d->cap));
            if (n > 0) {
                aafield_snap(d, 0);
                edited = aafield_put(d, t, n);
            }
            FreeVec(t);
        }
    } else {
        return 0;
    }
    if (edited) {
        aafield_edited(obj, d);
    }
    return 1;
}

/* Text offset under the pointer x (window coordinates), from the AA widths and the current scroll. */
static int aafield_offset_at(Object* obj, aafield_data* d, int mx) {
    aafield_fit f;
    MtlLine line;
    f.d = d;
    f.obj = obj;
    line.start = 0;
    line.len = d->len;
    return mtl_offset_at(aafield_shown(d), d->len, &line, 1, 0, mx - (_mleft(obj) + d->m.pad_x) + d->scroll, aafield_measure, &f);
}

static ULONG aafield_setup(struct IClass* cl, Object* obj, Msg msg) {
    aafield_data* d = INST_DATA(cl, obj);
    mui_aa_check_op_t ops[MUI_AA_FIELD_OPS];
    int k, n;
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    mui_aa_field_metrics(d->aa.font_px, d->aa.aspect_q8, &d->m);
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
    DoMethod(_win(obj), MUIM_Notify, MUIA_Window_ActiveObject, MUIV_EveryTime, (ULONG)obj, 1, UPM_Field_Redraw);
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY; /* never IDCMP_VANILLAKEY: see aaedit_map_key */
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aafield_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aafield_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_KillNotifyObj, MUIA_Window_ActiveObject, (ULONG)obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    d->tip.in = 0;
    d->dragging = 0;
    aatip_drop(obj);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aafield_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aafield_data* d = INST_DATA(cl, obj);
    struct MUI_MinMax* mm;
    int h = mui_aa_field_height(&d->m, aa_text_height(&d->aa, obj)), pw = 2 * d->m.pad_x, px = d->aa.font_px;
    DoSuperMethodA(cl, obj, (Msg)msg);
    mm = msg->MinMaxInfo;
    mm->MinHeight = mm->DefHeight = mm->MaxHeight = h;
    mm->MinWidth += pw + 4 * px;
    mm->DefWidth += pw + 16 * px;
    mm->MaxWidth = MUI_MAXMAX;
    if (d->columns > 0) {
        mm->DefWidth = mm->DefWidth - 16 * px + d->columns * px;
    }
    if (d->placeholder != NULL) { /* the placeholder is the field's label: a row may not squeeze it into "..." */
        int ph = mui_aa_field_min_width(&d->m, aa_text_width(&d->aa, obj, d->placeholder));
        if (mm->MinWidth < ph) {
            mm->MinWidth = ph;
        }
        if (mm->DefWidth < mm->MinWidth) {
            mm->DefWidth = mm->MinWidth;
        }
    }
    if (d->max_w > 0 && mm->MaxWidth > d->max_w) {
        mm->MaxWidth = d->max_w;
        if (mm->DefWidth > d->max_w) {
            mm->DefWidth = d->max_w;
        }
    }
    return 0;
}

static ULONG aafield_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aafield_data* d = INST_DATA(cl, obj);
    mui_aa_check_op_t ops[MUI_AA_FIELD_OPS];
    struct RastPort* rp;
    aafield_fit f;
    const uint32_t* tok;
    uint32_t face, rgb;
    char* t;
    int l, top, w, h, x0, tw, th, ty, focus, n;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    tok = d->aa.tok;
    face = tok[MUI_AA_FIELD_FACE];
    l = _mleft(obj);
    top = _mtop(obj);
    h = _mheight(obj);
    focus = aafield_focus(obj);
    n = mui_aa_field_plan(tok, &d->m, d->error ? MUI_AA_FIELD_ERROR : focus, ops);
    aaedit_frame(&d->aa, rp, l, top, _mwidth(obj), h, ops, n);
    x0 = l + d->m.pad_x;
    w = _mwidth(obj) - 2 * d->m.pad_x;
    if (w < 1) {
        return 0;
    }
    th = aa_text_height(&d->aa, obj);
    ty = top + mui_aa_field_text_top(&d->m, h, th);
    f.d = d;
    f.obj = obj;
    t = aafield_shown(d);
    if (!focus) {
        /* D3 and I733: the contents in TEXT, or the placeholder in TEXT_MUTED while empty; cut with "..." inside the box (I1479) */
        const char* show = NULL;
        if (mui_aa_field_text(tok, d->buf, 0, &rgb)) {
            show = t;
        } else if (d->inactive != NULL && mui_aa_field_placeholder(tok, d->buf, 0, &rgb)) {
            show = d->inactive; /* BetterString draws it italic; muted like the placeholder here */
        } else if (d->placeholder != NULL && mui_aa_field_placeholder(tok, d->buf, 0, &rgb)) {
            show = d->placeholder;
        }
        d->scroll = 0;
        if (show != NULL) {
            char fit[AAFIELD_FIT_BUF];
            int ax = x0;
            mui_aa_text_fit(show, w - 4, aafield_width, &f, fit, (int)sizeof fit);
            if (d->format != MUIV_String_Format_Left) {
                /* shortcut: Format aligns only the inactive text; the active field edits left aligned, as before */
                int fw = aafield_width(&f, fit, (int)strlen(fit)), room = w - 4 - fw;
                ax += room <= 0 ? 0 : d->format == MUIV_String_Format_Right ? room : room / 2;
            }
            aa_text(&d->aa, obj, rp, ax, ty, fit, aafield_disabled(obj) ? tok[SEL_GUI_TOKEN_TEXT_MUTED] : rgb, face);
        }
        return 0;
    }
    {
        int cw = d->aa.font_px >= 16 ? 2 : 1, cx, c0, c1, lo, hi;
        tw = aafield_measure(&f, t, d->len);
        cx = aafield_measure(&f, t, d->caret);
        d->scroll = mtl_scroll_x(cx, cw, w, d->scroll, tw);
        mtl_visible_cols(t, d->len, d->scroll, w, aafield_measure, &f, &c0, &c1);
        if (c1 > c0) {
            char keep = t[c1];
            t[c1] = '\0';
            aa_text(&d->aa, obj, rp, x0 + aafield_measure(&f, t, c0) - d->scroll, ty, t + c0, tok[SEL_GUI_TOKEN_TEXT], face);
            t[c1] = keep;
        }
        if (aafield_selection(d, &lo, &hi)) {
            int sx0 = x0 + aafield_measure(&f, t, lo) - d->scroll, sx1 = x0 + aafield_measure(&f, t, hi) - d->scroll;
            int a = lo > c0 ? lo : c0, b = hi < c1 ? hi : c1;
            sx0 = sx0 < x0 ? x0 : sx0;
            sx1 = sx1 > x0 + w ? x0 + w : sx1;
            if (sx1 > sx0) {
                aa_rect(&d->aa, rp, sx0, ty, sx1 - 1, ty + th - 1, tok[SEL_GUI_TOKEN_ACCENT]);
                if (b > a) {
                    char keep = t[b];
                    t[b] = '\0';
                    aa_text(&d->aa, obj, rp, x0 + aafield_measure(&f, t, a) - d->scroll, ty, t + a, tok[SEL_GUI_TOKEN_ACCENT_TEXT], tok[SEL_GUI_TOKEN_ACCENT]);
                    t[b] = keep;
                }
            }
        }
        cx = x0 + cx - d->scroll;
        if (cx > x0 + w - cw) {
            cx = x0 + w - cw;
        }
        aa_rect(&d->aa, rp, cx, ty, cx + cw - 1, ty + th - 1, tok[SEL_GUI_TOKEN_TEXT]);
    }
    return 0;
}

/* A press inside: 1 click places the caret (Shift extends), a quick 2nd on the same spot selects the word, a 3rd selects all. */
static void aafield_click(Object* obj, aafield_data* d, struct IntuiMessage* im) {
    int off = aafield_offset_at(obj, d, im->MouseX), lo, hi;
    int near = off - d->click_off <= 1 && d->click_off - off <= 1;
    if (d->clicks > 0 && near && DoubleClick(d->click_s, d->click_us, im->Seconds, im->Micros)) {
        d->clicks = d->clicks % 3 + 1;
    } else {
        d->clicks = 1;
    }
    d->click_off = off;
    d->click_s = im->Seconds;
    d->click_us = im->Micros;
    if (d->clicks == 2) {
        mtl_word_range(d->buf, d->len, off, &lo, &hi);
        d->anchor = lo;
        aafield_moved(obj, d, hi, 1);
    } else if (d->clicks == 3) {
        d->anchor = 0;
        aafield_moved(obj, d, d->len, 1);
    } else {
        aafield_moved(obj, d, off, (im->Qualifier & SHIFT_QUALS) != 0);
    }
}

/* Matches of the n bytes of part in the drawer dir (dir == NULL: volumes and assigns). Fills name and is_dir for match want
 * (-1: none); returns the match count. Directory read as mui_aadirlist_class.c. */
static int aafield_comp_scan(const char* dir, const char* part, int n, int want, char* name, int* is_dir) {
    int count = 0;
    if (dir == NULL) {
        struct DosList* dl = LockDosList(LDF_VOLUMES | LDF_ASSIGNS | LDF_READ);
        while ((dl = NextDosEntry(dl, LDF_VOLUMES | LDF_ASSIGNS)) != NULL) {
            const UBYTE* b = (const UBYTE*)BADDR(dl->dol_Name);
            char vol[32];
            int k = b != NULL ? (b[0] > 30 ? 30 : b[0]) : 0;
            memcpy(vol, b + 1, (size_t)k);
            vol[k] = '\0';
            if (k > 0 && up_bs_prefix(vol, part, n) && count++ == want) {
                memcpy(name, vol, (size_t)k + 1);
                *is_dir = 1;
            }
        }
        UnLockDosList(LDF_VOLUMES | LDF_ASSIGNS | LDF_READ);
    } else {
        struct FileInfoBlock* f = (struct FileInfoBlock*)AllocDosObject(DOS_FIB, NULL);
        BPTR lock = f != NULL ? Lock((CONST_STRPTR)dir, ACCESS_READ) : 0;
        if (lock != 0 && Examine(lock, f) && f->fib_DirEntryType > 0) {
            while (ExNext(lock, f)) {
                if (up_bs_prefix((const char*)f->fib_FileName, part, n) && count++ == want) {
                    memcpy(name, f->fib_FileName, sizeof f->fib_FileName);
                    *is_dir = f->fib_DirEntryType > 0;
                }
            }
        }
        if (lock != 0) {
            UnLock(lock);
        }
        if (f != NULL) {
            FreeDosObject(DOS_FIB, f);
        }
    }
    return count;
}

/* Amiga+Tab / Amiga+Shift+Tab: the next or previous name that starts with the path part at the caret; repeated presses step
 * through the matches (wrapping), a drawer gets '/', a volume or assign ':'. MUIM_BetterString_FileNameStart finds the path. */
static int aafield_complete(Object* obj, aafield_data* d, int step) {
    char dir[256], name[112];
    int start, n, count, is_dir = 0;
    if (!d->comp_on || d->caret != d->comp_end) { /* a new completion: remember what was typed */
        int lo = 0, hi = 0;
        if (aafield_selection(d, &lo, &hi)) {
            d->caret = lo; /* BetterString completes at the start of a selection */
        }
        start = (int)DoMethod(obj, MUIM_BetterString_FileNameStart, (ULONG)(uintptr_t)d->buf, (ULONG)d->caret);
        d->comp_lo = start == UP_BS_VOLUME ? up_bs_word_start(d->buf, d->caret) : up_bs_part_start(d->buf, start, d->caret);
        n = d->caret - d->comp_lo;
        if (n >= (int)sizeof d->comp_part) {
            return 0;
        }
        memcpy(d->comp_part, d->buf + d->comp_lo, (size_t)n);
        d->comp_part[n] = '\0';
        d->comp_index = step > 0 ? -1 : 0;
    }
    start = (int)DoMethod(obj, MUIM_BetterString_FileNameStart, (ULONG)(uintptr_t)d->buf, (ULONG)d->comp_lo);
    n = start == UP_BS_VOLUME ? 0 : d->comp_lo - start;
    if (n >= (int)sizeof dir) {
        return 0;
    }
    memcpy(dir, d->buf + (start < 0 ? 0 : start), (size_t)n);
    dir[n] = '\0';
    count = aafield_comp_scan(start == UP_BS_VOLUME ? NULL : dir, d->comp_part, (int)strlen(d->comp_part), -1, name, &is_dir);
    if (count == 0) {
        d->comp_on = 0;
        return 0;
    }
    d->comp_index = ((d->comp_index + step) % count + count) % count;
    aafield_comp_scan(start == UP_BS_VOLUME ? NULL : dir, d->comp_part, (int)strlen(d->comp_part), d->comp_index, name, &is_dir);
    n = (int)strlen(name);
    if (is_dir) {
        name[n++] = start == UP_BS_VOLUME ? ':' : '/', name[n] = '\0';
    }
    aafield_snap(d, 0);
    d->caret = d->comp_lo + up_bs_replace(d->buf, d->cap, &d->len, d->comp_lo, d->caret, name, n);
    aafield_edited(obj, d); /* clears comp_on: set again so the next press steps on */
    d->comp_on = 1, d->comp_end = d->caret;
    return 1;
}

/* MUIM_BetterString_DoAction: TRUE when the action did something */
static int aafield_action(Object* obj, aafield_data* d, ULONG act) {
    int lo, hi, sel = aafield_selection(d, &lo, &hi), ok = 0;
    if (d->no_input && act != MUIV_BetterString_DoAction_Copy && act != MUIV_BetterString_DoAction_SelectAll &&
        act != MUIV_BetterString_DoAction_SelectNone) {
        return 0; /* NoInput: nothing may change the text */
    }
    switch (act) {
    case MUIV_BetterString_DoAction_Cut:
    case MUIV_BetterString_DoAction_Copy:
        if (!sel || d->stars != NULL) {
            return 0;
        }
        aafield_clipboard_key(obj, d, act == MUIV_BetterString_DoAction_Cut ? 'x' : 'c', CMD_QUALS);
        if (act == MUIV_BetterString_DoAction_Copy) {
            aafield_moved(obj, d, d->caret, 0); /* copy deselects */
        }
        return 1;
    case MUIV_BetterString_DoAction_Paste: {
        int len = d->len;
        aafield_clipboard_key(obj, d, 'v', CMD_QUALS);
        return d->len != len || sel;
    }
    case MUIV_BetterString_DoAction_Delete:
        if (!sel) {
            return 0;
        }
        aafield_snap(d, 0);
        aafield_put(d, "", 0);
        aafield_edited(obj, d);
        return 1;
    case MUIV_BetterString_DoAction_SelectAll:
        d->anchor = 0;
        aafield_moved(obj, d, d->len, 1);
        return 1;
    case MUIV_BetterString_DoAction_SelectNone:
        aafield_moved(obj, d, d->caret, 0);
        return sel;
    case MUIV_BetterString_DoAction_Undo:
    case MUIV_BetterString_DoAction_Redo:
        if (d->undo_state != (act == MUIV_BetterString_DoAction_Undo ? 1 : 2)) {
            return 0;
        }
        aafield_keep(d);
        aafield_swap(d, d->alt, &d->alt_len, &d->alt_caret);
        d->undo_state = 3 - d->undo_state, d->in_run = 0;
        aafield_edited(obj, d);
        return 1;
    case MUIV_BetterString_DoAction_Revert: {
        int c = d->orig_len;
        if (d->orig_len == d->len && memcmp(d->orig, d->buf, (size_t)d->len) == 0) {
            return 0;
        }
        aafield_snap(d, 0);
        aafield_swap(d, d->orig, &d->orig_len, &c); /* orig now holds the edited text: a second Revert brings it back */
        d->caret = d->len;
        aafield_edited(obj, d);
        return 1;
    }
    case MUIV_BetterString_DoAction_NextFileComp:
    case MUIV_BetterString_DoAction_PrevFileComp:
        return aafield_complete(obj, d, act == MUIV_BetterString_DoAction_NextFileComp ? 1 : -1);
    default:
        break;
    }
    aafield_snap(d, 0);
    switch (act) {
    case MUIV_BetterString_DoAction_ToggleCase:
        ok = up_bs_toggle_case(d->buf, d->len, &d->caret);
        break;
    case MUIV_BetterString_DoAction_ToggleCaseWord:
        ok = up_bs_toggle_case_word(d->buf, d->len, &d->caret);
        break;
    case MUIV_BetterString_DoAction_IncreaseNum:
    case MUIV_BetterString_DoAction_DecreaseNum:
        ok = up_bs_incdec(d->buf, d->cap, &d->len, &d->caret, act == MUIV_BetterString_DoAction_IncreaseNum ? 1 : -1);
        break;
    case MUIV_BetterString_DoAction_HexToDec:
        ok = up_bs_hex_to_dec(d->buf, d->cap, &d->len, &d->caret);
        break;
    case MUIV_BetterString_DoAction_DecToHex:
        ok = up_bs_dec_to_hex(d->buf, d->cap, &d->len, &d->caret);
        break;
    default:
        d->undo_state = d->undo_state == 1 ? 0 : d->undo_state; /* unknown action: drop the snapshot just taken */
        return 0;
    }
    if (ok) {
        aafield_edited(obj, d);
    } else {
        aafield_moved(obj, d, d->caret, 0); /* the caret may still move (toggle case on a space) */
    }
    return ok;
}

/* the Amiga-key edit shortcuts of BetterString (Cut, Copy, Paste and Select all go through aafield_clipboard_key) */
static ULONG aafield_shortcut(int code, int shift) {
    switch (code) {
    case 'z': return MUIV_BetterString_DoAction_Undo;
    case 'Z': return MUIV_BetterString_DoAction_Redo;
    case 'q': case 'Q': return MUIV_BetterString_DoAction_Revert;
    case 'g': return MUIV_BetterString_DoAction_ToggleCase;
    case 'G': return MUIV_BetterString_DoAction_ToggleCaseWord;
    case 'i': case 'I': return MUIV_BetterString_DoAction_IncreaseNum;
    case 'd': case 'D': return MUIV_BetterString_DoAction_DecreaseNum;
    case '#': return MUIV_BetterString_DoAction_HexToDec;
    case '$': return MUIV_BetterString_DoAction_DecToHex;
    case 0x09: return shift ? MUIV_BetterString_DoAction_PrevFileComp : MUIV_BetterString_DoAction_NextFileComp;
    default: return 0;
    }
}

/* Return on a number: MUI notifies MUIA_String_Integer with its value (notify only; the text stays as typed). */
static void aafield_int_notify(struct IClass* cl, Object* obj, const aafield_data* d) {
    const char* t = d->buf + (d->buf[0] == '-' || d->buf[0] == '+');
    if (*t >= '0' && *t <= '9') {
        SetSuperAttrs(cl, obj, MUIA_String_Integer, (ULONG)aafield_atol(d->buf), TAG_DONE);
    }
}

static void aafield_ack(struct IClass* cl, Object* obj, aafield_data* d) {
    aafield_int_notify(cl, obj, d);
    set(obj, MUIA_String_Acknowledge, (ULONG)(uintptr_t)d->buf); /* Return: notify, the field stays active */
    if (d->advance_cr && !d->stay_active && _win(obj) != NULL) {
        set(_win(obj), MUIA_Window_ActiveObject, (ULONG)MUIV_Window_ActiveObject_Next);
    }
}

/* Append word and a space to out (n bytes used, cap total, kept NUL terminated); returns the new length. */
static int aafield_cat(char* out, int n, int cap, const char* word) {
    while (*word != '\0' && n < cap - 2) {
        out[n++] = *word++;
    }
    out[n++] = ' ';
    out[n] = '\0';
    return n;
}

/* UP-HotkeyString: the commodities description (ParseIX words) of the key in im, e.g. "lshift control f1"; 0 for a qualifier key
 * alone or a key with no name. Keys come as RAWKEY, or as VANILLAKEY when another object of the window asks for that class. */
static int aafield_hotkey_text(const struct IntuiMessage* im, char* out, int cap) {
    static const char* const quals[] = {"lshift", "rshift", "capslock", "control", "lalt", "ralt", "lcommand", "rcommand"};
    static const char* const raws[] = {"space", "backspace", "tab", "enter", "return", "esc", "del"}; /* raw 0x40..0x46 */
    static const char* const arrows[] = {"up", "down", "right", "left"};                              /* raw 0x4C..0x4F */
    char key[8];
    const char* name = key;
    int code = im->Code, i, n = 0;
    key[0] = '\0';
    if (im->Class == IDCMP_VANILLAKEY) {
        name = code == 0x09 ? "tab" : code == 0x0D ? "return" : code == 0x1B ? "esc" : code == 0x08 ? "backspace" : code == 0x7F ? "del"
               : code == 0x20 ? "space" : key;
        if (name == key && code > 0x20) {
            key[0] = (char)(code >= 'A' && code <= 'Z' ? code + 32 : code), key[1] = '\0';
        }
    } else if ((code & IECODE_UP_PREFIX) || (code >= 0x60 && code <= 0x67)) {
        return 0; /* key up, or a qualifier key on its own: wait for the key it qualifies */
    } else if (code >= 0x40 && code <= 0x46) {
        name = raws[code - 0x40];
    } else if (code >= 0x4C && code <= 0x4F) {
        name = arrows[code - 0x4C];
    } else if (code >= 0x50 && code <= 0x59) {
        key[0] = 'f', key[1] = (char)(code == 0x59 ? '1' : '1' + code - 0x50), key[2] = code == 0x59 ? '0' : '\0', key[3] = '\0';
    } else if (code == 0x5F) {
        name = "help";
    } else {
        struct IntuiMessage plain = *im; /* unshifted, so Shift+A reads "lshift a" */
        int c;
        plain.Qualifier = 0;
        c = aaedit_map_key(&plain);
        if (c > 0x20) {
            key[0] = (char)c, key[1] = '\0';
        }
    }
    if (name[0] == '\0') {
        return 0;
    }
    out[0] = '\0';
    for (i = 0; i < 8; i++) {
        if (im->Qualifier & (1u << i)) { /* IEQUALIFIER_LSHIFT .. IEQUALIFIER_RCOMMAND are bits 0..7, in this order */
            n = aafield_cat(out, n, cap, quals[i]);
        }
    }
    if (im->Qualifier & IEQUALIFIER_NUMERICPAD) {
        n = aafield_cat(out, n, cap, "numericpad");
    }
    n = aafield_cat(out, n, cap, name);
    if (n > 0) {
        out[n - 1] = '\0'; /* drop the trailing space */
    }
    return 1;
}

static ULONG aafield_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aafield_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    int in, code, shift, has_sel, lo, hi, arrived = d->arrived;
    if (im == NULL) {
        return 0;
    }
    d->arrived = 0;
    in = aa_inside(d->shown, obj, im);
    aatip_event(obj, &d->tip, im, in);
    /* StayActive: keep_active lives from our outside SELECTDOWN to the very next input message, so only the activation change
     * that click causes is undone (a later key, Tab cycling, or a program set of the active object stays).
     * shortcut: when MUI runs another object's click handler before ours for the same click, that change is not undone;
     * upgrade with a window-level input hook if that order shows up */
    if (im->Class != IDCMP_INTUITICKS) {
        d->keep_active = 0;
    }
    if (im->Class == IDCMP_MOUSEBUTTONS) {
        if (im->Code == SELECTDOWN && in && !aafield_disabled(obj)) {
            if (!aafield_focus(obj) && aa_live(obj)) {
                set(_win(obj), MUIA_Window_ActiveObject, (ULONG)obj);
            }
            aafield_click(obj, d, im);
            d->dragging = 1;
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == SELECTDOWN && !in && d->stay_active && aafield_focus(obj)) {
            d->keep_active = 1; /* the window's own click handling may now move the activation: UPM_Field_Redraw undoes it */
        }
        if (im->Code == (SELECTDOWN | IECODE_UP_PREFIX)) {
            d->dragging = 0;
        }
        return 0;
    }
    if (im->Class == IDCMP_MOUSEMOVE) {
        if (d->dragging && aafield_focus(obj)) {
            aafield_moved(obj, d, aafield_offset_at(obj, d, im->MouseX), 1); /* past an edge the draw scrolls the caret into view */
        }
        return 0;
    }
    if (!aafield_focus(obj) || aafield_disabled(obj)) {
        return 0;
    }
    code = im->Code;
    d->ev_code = im->Code, d->ev_qual = im->Qualifier;
    if (d->hotkey && d->snoop && (im->Class == IDCMP_RAWKEY || im->Class == IDCMP_VANILLAKEY)) {
        char text[96];
        if (arrived && aaedit_is_tab(im)) {
            return 0; /* the Tab that brought the focus here is not the hotkey */
        }
        if (aafield_hotkey_text(im, text, (int)sizeof text) && aafield_set_text(d, text)) {
            aafield_edited(obj, d);
        }
        return MUI_EventHandlerRC_Eat; /* every key is snooped, Tab and Return included, as HotkeyString does */
    }
    if (im->Class == IDCMP_RAWKEY) {
        if (code & IECODE_UP_PREFIX) {
            return 0;
        }
        shift = im->Qualifier & SHIFT_QUALS;
        has_sel = aafield_selection(d, &lo, &hi);
        switch (code) {
        case 0x4C: /* Up, Down and Shift+Tab: announced, then left to the window */
        case 0x4D:
        case 0x42:
            if (code == 0x42 && (im->Qualifier & CMD_QUALS) && !d->no_shortcuts && !d->no_input) { /* Amiga+Shift+Tab as a raw key */
                aafield_action(obj, d, shift ? MUIV_BetterString_DoAction_PrevFileComp : MUIV_BetterString_DoAction_NextFileComp);
                return MUI_EventHandlerRC_Eat;
            }
            if (d->attached != NULL && code != 0x42) {
                /* MUI: an attached list follows Up and Down (Shift: page, Alt: top or bottom) and the field keeps the keys */
                LONG to = code == 0x4C ? MUIV_List_Active_Up : MUIV_List_Active_Down;
                if (im->Qualifier & (IEQUALIFIER_LALT | IEQUALIFIER_RALT)) {
                    to = code == 0x4C ? MUIV_List_Active_Top : MUIV_List_Active_Bottom;
                } else if (shift) {
                    to = code == 0x4C ? MUIV_List_Active_PageUp : MUIV_List_Active_PageDown;
                }
                set(d->attached, MUIA_List_Active, (ULONG)to);
                return MUI_EventHandlerRC_Eat;
            }
            if (code != 0x42 && (code == 0x4C ? d->key_up : d->key_down) != NULL) { /* KeyUpFocus, KeyDownFocus */
                set(_win(obj), MUIA_Window_ActiveObject, (ULONG)(code == 0x4C ? d->key_up : d->key_down));
                return MUI_EventHandlerRC_Eat;
            }
            aafield_key(obj, d, code);
            return 0;
        case 0x45: /* Esc as a raw key (no vanilla code was asked for) */
            code = 0x1B;
            break;
        case 0x4E: /* right: without Shift a selection collapses to its end */
            aafield_moved(obj, d, !shift && has_sel ? hi : d->caret < d->len ? d->caret + 1 : d->caret, shift);
            return MUI_EventHandlerRC_Eat;
        case 0x4F: /* left: ... or to its start */
            aafield_moved(obj, d, !shift && has_sel ? lo : d->caret > 0 ? d->caret - 1 : 0, shift);
            return MUI_EventHandlerRC_Eat;
        case 0x70: /* Home, as aalist */
            aafield_moved(obj, d, 0, shift);
            return MUI_EventHandlerRC_Eat;
        case 0x71: /* End */
            aafield_moved(obj, d, d->len, shift);
            return MUI_EventHandlerRC_Eat;
        default: /* a character key (aaedit_map_key): map it and go the vanilla way */
            if ((code = aaedit_map_key(im)) < 0) {
                return 0;
            }
            break;
        }
    } else if (im->Class != IDCMP_VANILLAKEY) {
        return 0;
    }
    if (code != 0x1B) {
        char c = (char)code;
        if (d->no_input && code != 0x0D && code != 0x09) { /* shortcut: copy is refused too; upgrade if read-only copy is needed */
            return (im->Qualifier & CMD_QUALS) ? 0 : MUI_EventHandlerRC_Eat;
        }
        if (!d->no_shortcuts && aafield_clipboard_key(obj, d, code, im->Qualifier)) {
            return MUI_EventHandlerRC_Eat;
        }
        if (!d->no_shortcuts && (im->Qualifier & CMD_QUALS) && aafield_shortcut(code, im->Qualifier & SHIFT_QUALS) != 0) {
            aafield_action(obj, d, aafield_shortcut(code, im->Qualifier & SHIFT_QUALS));
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Qualifier & CMD_QUALS) {
            return 0; /* other Amiga-key shortcuts stay with the window */
        }
        has_sel = aafield_selection(d, &lo, &hi);
        if (code == 0x08 || code == 0x7F) { /* Backspace, Delete: a selection goes whole, else one byte */
            if (has_sel || (code == 0x08 ? d->caret > 0 : d->caret < d->len)) {
                aafield_snap(d, !has_sel);
            }
            if (has_sel) {
                aafield_put(d, "", 0);
                aafield_edited(obj, d);
            } else if (code == 0x08 && d->caret > 0) {
                d->caret = mtl_backspace(d->buf, &d->len, d->caret);
                aafield_edited(obj, d);
            } else if (code == 0x7F && mtl_delete(d->buf, &d->len, d->caret)) {
                aafield_edited(obj, d);
            }
        } else if (code == 0x0D) {
            ULONG act;
            aafield_keep(d);
            act = aafield_hook(obj, d, EO_ENTER, SGA_USE | SGA_END); /* a hook may refuse the Return by dropping SGA_END */
            if (d->len != d->prev_len || memcmp(d->buf, d->prev, (size_t)d->len) != 0) {
                aafield_announce(obj, d); /* the hook changed the text on Return */
            }
            if (act & SGA_END) {
                aafield_ack(cl, obj, d);
            }
        } else if (code == 0x09) {
            /* Only when another object of the window asks for VANILLAKEY: Intuition then delivers Tab only as vanilla 0x09 and MUI's
             * forward cycle never sees it, so announce it as the raw Tab (UPA_Field_Key 0x42) and cycle here. */
            aafield_key(obj, d, 0x42);
            set(_win(obj), MUIA_Window_ActiveObject, (ULONG)MUIV_Window_ActiveObject_Next);
        } else if (aafield_filter(d, &c, 1) == 1) {
            aafield_snap(d, !has_sel);
            if (aafield_put(d, &c, 1)) {
                aafield_edited(obj, d);
            }
        } else if (!((code >= 0x20 && code <= 0x7E) || code >= 0xA0)) {
            return 0; /* other control codes stay with the window; a printable byte Accept refuses is eaten */
        }
        return MUI_EventHandlerRC_Eat;
    }
    /* Esc (vanilla 0x1B or raw 0x45): announced; with UPA_Field_EscClose it closes the window. Eaten either way, as the String did;
     * MUI's own Window Close key (Esc by default) acts before this handler. */
    aafield_key(obj, d, 0x45);
    if (d->esc_close) {
        set(_win(obj), MUIA_Window_CloseRequest, TRUE); /* the dialog's mui_close_on_request notify closes it */
    }
    return MUI_EventHandlerRC_Eat;
}

/* the BetterString options OM_NEW and OM_SET share; returns whether tag was one of them */
static int aafield_bs_option(aafield_data* d, const struct TagItem* tag) {
    switch (tag->ti_Tag) {
    case MUIA_BetterString_NoInput:
        d->no_input = tag->ti_Data != 0;
        break;
    case MUIA_HotkeyString_Snoop:
        d->snoop = tag->ti_Data != 0;
        break;
    case MUIA_HotkeyString_IX:
        d->ix = tag->ti_Data != 0;
        break;
    case MUIA_BetterString_Columns: /* the width counts at the next layout */
        d->columns = (int)tag->ti_Data;
        break;
    case MUIA_BetterString_StayActive:
        d->stay_active = tag->ti_Data != 0;
        break;
    case MUIA_BetterString_KeyUpFocus:
        d->key_up = (Object*)tag->ti_Data;
        break;
    case MUIA_BetterString_KeyDownFocus:
        d->key_down = (Object*)tag->ti_Data;
        break;
    case MUIA_BetterString_InactiveContents:
        d->inactive = (const char*)tag->ti_Data;
        break;
    case MUIA_BetterString_NoShortcuts:
        d->no_shortcuts = tag->ti_Data != 0;
        break;
    case MUIA_BetterString_SelectOnActive:
        d->select_active = tag->ti_Data != 0;
        break;
    case MUIA_BetterString_NoNotify:
        d->no_notify = tag->ti_Data != 0;
        break;
    default:
        return 0;
    }
    return 1;
}

static ULONG aafield_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aafield_data* d = INST_DATA(cl, obj);
    struct TagItem *tag, *list = msg->ops_AttrList;
    int fire = 0;
    ULONG r;
    while ((tag = NextTagItem(&list)) != NULL) {
        if (tag->ti_Tag == MUIA_String_Contents) {
            if (aafield_set_text(d, (const char*)tag->ti_Data)) {
                d->scroll = 0;
                d->undo_state = d->comp_on = 0;
                aafield_redraw(obj);
            }
            tag->ti_Data = (ULONG)(uintptr_t)d->buf; /* the notify delivers the buffer, never the caller's temporary string */
            if (d->no_notify) {
                tag->ti_Tag = TAG_IGNORE; /* NoNotify: the program's own sets stay silent too */
                d->notify_pending = 1;
            }
        } else if (tag->ti_Tag == MUIA_String_Accept) {
            d->accept = (const char*)tag->ti_Data;
        } else if (tag->ti_Tag == MUIA_String_Reject) {
            d->reject = (const char*)tag->ti_Data;
        } else if (tag->ti_Tag == MUIA_String_AttachedList) {
            d->attached = (Object*)tag->ti_Data;
        } else if (tag->ti_Tag == MUIA_String_AdvanceOnCR) {
            d->advance_cr = tag->ti_Data != 0;
        } else if (tag->ti_Tag == MUIA_String_EditHook) {
            d->edit_hook = (struct Hook*)tag->ti_Data;
        } else if (tag->ti_Tag == MUIA_String_Integer) {
            char num[12];
            aafield_ltoa((LONG)tag->ti_Data, num);
            if (aafield_set_text(d, num)) {
                d->scroll = 0;
                aafield_redraw(obj);
                set(obj, MUIA_String_Contents, (ULONG)(uintptr_t)d->buf); /* Contents listeners hear an Integer set too */
            } else {
                tag->ti_Tag = TAG_IGNORE; /* unchanged: no Integer notify, as MUI */
            }
        } else if (tag->ti_Tag == MUIA_String_BufferPos) {
            int p = (int)tag->ti_Data;
            d->caret = d->anchor = p < 0 ? 0 : p > d->len ? d->len : p;
            aafield_redraw(obj);
        } else if (aafield_bs_option(d, tag)) {
            if (tag->ti_Tag == MUIA_BetterString_InactiveContents) {
                aafield_redraw(obj);
            }
            fire |= tag->ti_Tag == MUIA_BetterString_NoNotify && !d->no_notify && d->notify_pending;
        } else if (tag->ti_Tag == MUIA_BetterString_SelectSize) {
            int a = d->caret + (int)(LONG)tag->ti_Data;
            d->anchor = a < 0 ? 0 : a > d->len ? d->len : a;
            aafield_redraw(obj);
        } else if (tag->ti_Tag == UPA_Field_EscClose) {
            d->esc_close = tag->ti_Data != 0;
        } else if (tag->ti_Tag == UPA_Field_Error && d->error != (tag->ti_Data != 0)) {
            d->error = tag->ti_Data != 0;
            aafield_redraw(obj);
        } else if (tag->ti_Tag == MUIA_Disabled) {
            aafield_redraw(obj);
        }
    }
    r = aatip_super_set(cl, obj, msg, offsetof(aafield_data, tip));
    if (fire) { /* NoNotify back to FALSE: the change made meanwhile is announced now */
        d->notify_pending = 0;
        set(obj, MUIA_String_Contents, (ULONG)(uintptr_t)d->buf);
    }
    return r;
}

static ULONG aafield_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aafield_data* d = INST_DATA(cl, obj);
    ULONG v;
    switch (msg->opg_AttrID) {
    case MUIA_String_Contents:
    case MUIA_String_Acknowledge:
        v = (ULONG)(uintptr_t)d->buf;
        break;
    case MUIA_String_MaxLen:
        v = (ULONG)d->cap;
        break;
    case MUIA_String_BufferPos:
        v = (ULONG)d->caret;
        break;
    case MUIA_String_Accept:
        v = (ULONG)(uintptr_t)d->accept;
        break;
    case MUIA_String_Secret:
        v = d->stars != NULL;
        break;
    case MUIA_String_Reject:
        v = (ULONG)(uintptr_t)d->reject;
        break;
    case MUIA_String_AttachedList:
        v = (ULONG)(uintptr_t)d->attached;
        break;
    case MUIA_String_Format:
        v = (ULONG)d->format;
        break;
    case MUIA_String_AdvanceOnCR:
        v = (ULONG)d->advance_cr;
        break;
    case MUIA_String_EditHook:
        v = (ULONG)(uintptr_t)d->edit_hook;
        break;
    case MUIA_String_Integer:
        v = (ULONG)aafield_atol(d->buf);
        break;
    case UPA_Field_Key:
        v = (ULONG)d->key;
        break;
    case UPA_Field_String:
        v = (ULONG)(uintptr_t)obj; /* the field is its own string object now */
        break;
    case UPA_Field_Error:
        v = (ULONG)d->error;
        break;
    case MUIA_BetterString_NoInput:
        v = (ULONG)d->no_input;
        break;
    case MUIA_BetterString_SelectSize:
        v = (ULONG)(LONG)(d->anchor - d->caret);
        break;
    case MUIA_BetterString_Columns:
        v = (ULONG)d->columns;
        break;
    case MUIA_BetterString_StayActive:
        v = (ULONG)d->stay_active;
        break;
    case MUIA_BetterString_KeyUpFocus:
        v = (ULONG)(uintptr_t)d->key_up;
        break;
    case MUIA_BetterString_KeyDownFocus:
        v = (ULONG)(uintptr_t)d->key_down;
        break;
    case MUIA_BetterString_InactiveContents:
        v = (ULONG)(uintptr_t)d->inactive;
        break;
    case MUIA_BetterString_NoShortcuts:
        v = (ULONG)d->no_shortcuts;
        break;
    case MUIA_BetterString_SelectOnActive:
        v = (ULONG)d->select_active;
        break;
    case MUIA_BetterString_NoNotify:
        v = (ULONG)d->no_notify;
        break;
    default:
        if (aatip_get(msg, &d->tip)) {
            return TRUE;
        }
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    *msg->opg_Storage = v;
    return TRUE;
}

/* OM_NEW: UP_NewField and a by-name MUI_NewObject("UP-Field.mcc") both land here. */
static ULONG aafield_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aafield_data* d;
    struct opSet nm;
    struct TagItem def[4];
    struct TagItem* tags = msg->ops_AttrList;
    LONG maxlen = (LONG)GetTagData(MUIA_String_MaxLen, AAFIELD_DEF_MAXLEN, tags);
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_CycleChain, def[1].ti_Data = (ULONG)TRUE;
    def[2].ti_Tag = MUIA_FillArea, def[2].ti_Data = (ULONG)FALSE; /* the draw paints every pixel; a MUI fill first would flash */
    def[3].ti_Tag = TAG_MORE, def[3].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)aatip_super_set(cl, obj, &nm, offsetof(aafield_data, tip));
    if (obj == NULL) {
        return 0;
    }
    SetAttrs(obj, MUIA_KnowsDisabled, TRUE, TAG_DONE); /* the draw mutes the text */
    d = INST_DATA(cl, obj); /* BOOPSI instance data starts cleared; the tooltip slot above is already filled, so no memset */
    d->cap = maxlen < 2 ? 2 : (int)maxlen;
    d->buf = (char*)AllocVec((ULONG)d->cap, MEMF_CLEAR);
    d->alt = (char*)AllocVec((ULONG)d->cap, MEMF_CLEAR);
    d->orig = (char*)AllocVec((ULONG)d->cap, MEMF_CLEAR);
    d->prev = (char*)AllocVec((ULONG)d->cap, MEMF_CLEAR);
    if (GetTagData(MUIA_String_Secret, FALSE, tags)) {
        d->stars = (char*)AllocVec((ULONG)d->cap, MEMF_CLEAR);
    }
    if (d->buf == NULL || d->alt == NULL || d->orig == NULL || d->prev == NULL || (GetTagData(MUIA_String_Secret, FALSE, tags) && d->stars == NULL)) {
        CoerceMethod(cl, obj, OM_DISPOSE);
        return 0;
    }
    d->max_w = (int)GetTagData(UPA_Field_MaxWidth, 0, tags);
    d->placeholder = (const char*)GetTagData(UPA_Field_Placeholder, 0, tags);
    d->accept = (const char*)GetTagData(MUIA_String_Accept, 0, tags);
    d->reject = (const char*)GetTagData(MUIA_String_Reject, 0, tags);
    d->attached = (Object*)GetTagData(MUIA_String_AttachedList, 0, tags);
    d->format = (int)GetTagData(MUIA_String_Format, MUIV_String_Format_Left, tags);
    d->advance_cr = GetTagData(MUIA_String_AdvanceOnCR, FALSE, tags) != 0;
    d->edit_hook = (struct Hook*)GetTagData(MUIA_String_EditHook, 0, tags);
    d->esc_close = GetTagData(UPA_Field_EscClose, FALSE, tags) != 0;
    d->hotkey = g_hotkey_class != NULL && cl == g_hotkey_class->mcc_Class;
    d->snoop = d->hotkey; /* HotkeyString snoops by default; MUIA_HotkeyString_Snoop below may turn it off */
    {
        struct TagItem *tag, *list = tags;
        while ((tag = NextTagItem(&list)) != NULL) {
            aafield_bs_option(d, tag);
        }
    }
    aafield_set_text(d, (const char*)GetTagData(MUIA_String_Contents, 0, tags));
    if (FindTagItem(MUIA_String_Integer, tags) != NULL && GetTagData(MUIA_String_Contents, 0, tags) == 0) {
        char num[12];
        aafield_ltoa((LONG)GetTagData(MUIA_String_Integer, 0, tags), num);
        aafield_set_text(d, num);
    }
    return (ULONG)obj;
}

static ULONG aafield_dispose(struct IClass* cl, Object* obj, Msg msg) {
    aafield_data* d = INST_DATA(cl, obj);
    FreeVec(d->buf);
    FreeVec(d->stars);
    FreeVec(d->alt);
    FreeVec(d->orig);
    FreeVec(d->prev);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG __attribute__((used)) aafield_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aafield_dispatch(void);
const struct aa_class_desc aafield_class_desc = {MUIC_Area, sizeof(aafield_data), aafield_dispatch, &g_class};
/* UP-HotkeyString (HotkeyString.mcc): the same class under another name; OM_NEW tells them apart by the class pointer */
const struct aa_class_desc aahotkeystring_class_desc = {MUIC_Area, sizeof(aafield_data), aafield_dispatch, &g_hotkey_class};
const struct aa_class_desc aaargstring_class_desc = {MUIC_Area, sizeof(aafield_data), aafield_dispatch, &g_argstring_class};
__asm__(".text\n.even\n.globl _aafield_dispatch\n_aafield_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aafield_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aafield_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case MUIM_GoActive: /* MUI's own white line around the active object: the field draws its own ring */
    case MUIM_GoInactive:
    case AA_MUIM_ActiveBorder:
        return TRUE;
    case OM_NEW:
        return aafield_new(cl, obj, (struct opSet*)msg);
    case OM_DISPOSE:
        return aafield_dispose(cl, obj, msg);
    case OM_SET:
        return aafield_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aafield_get(cl, obj, (struct opGet*)msg);
    case UPM_Shared_Fire: {
        aafield_data* d = INST_DATA(cl, obj);
        return aatip_fire(obj, &d->aa, &d->tip);
    }
    case MUIM_Show:
        ((aafield_data*)INST_DATA(cl, obj))->shown = 1;
        break;
    case MUIM_Hide:
        ((aafield_data*)INST_DATA(cl, obj))->shown = 0;
        ((aafield_data*)INST_DATA(cl, obj))->dragging = 0;
        aatip_drop(obj);
        break;
    case MUIM_HandleEvent:
        return aafield_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    case MUIM_Setup:
        return aafield_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aafield_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aafield_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aafield_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_BetterString_Insert: { /* (STRPTR text, LONG pos): inserted as given, no Accept filter, as BetterString */
        aafield_data* d = INST_DATA(cl, obj);
        const char* t = ((const char**)msg)[1];
        ULONG pos = ((ULONG*)msg)[2];
        if (t == NULL) {
            return 0;
        }
        if (pos != MUIV_BetterString_Insert_BufferPos) {
            d->caret = pos == MUIV_BetterString_Insert_EndOfString ? d->len : (int)pos > d->len ? d->len : (int)pos;
        }
        d->anchor = d->caret;
        aafield_snap(d, 0);
        if (aafield_put(d, t, (int)strlen(t))) {
            aafield_edited(obj, d);
        }
        return 0;
    }
    case MUIM_BetterString_DoAction:
        return (ULONG)aafield_action(obj, INST_DATA(cl, obj), ((ULONG*)msg)[1]);
    case MUIM_BetterString_FileNameStart: { /* (STRPTR buffer, LONG pos); subclasses override it for "file://" and the like */
        const char* b = ((const char**)msg)[1];
        LONG pos = ((LONG*)msg)[2];
        return b != NULL ? (ULONG)(LONG)up_bs_filename_start(b, pos < 0 ? 0 : (int)pos) : (ULONG)(LONG)UP_BS_VOLUME;
    }
    case MUIM_BetterString_ClearSelected: {
        aafield_data* d = INST_DATA(cl, obj);
        int lo, hi;
        if (aafield_selection(d, &lo, &hi) && (aafield_snap(d, 0), aafield_put(d, "", 0))) {
            aafield_edited(obj, d);
        }
        return 0;
    }
    case UPM_Field_Edited:
        ((aafield_data*)INST_DATA(cl, obj))->error = 0;
        /* fall through: the outline repaints */
    case UPM_Field_Redraw: {
        aafield_data* d = INST_DATA(cl, obj);
        int focus = aafield_focus(obj);
        d->arrived = focus;
        if (!focus && d->keep_active && aa_live(obj)) { /* StayActive: a click outside took the activation, give it back */
            d->keep_active = 0;
            set(_win(obj), MUIA_Window_ActiveObject, (ULONG)obj);
            return 0;
        }
        d->keep_active = 0;
        if (focus && !d->was_focus) {
            memcpy(d->orig, d->buf, (size_t)d->len + 1); /* DoAction_Revert goes back to the text the field was activated with */
            d->orig_len = d->len, d->in_run = 0;
            if (d->select_active) {
                d->anchor = 0, d->caret = d->len;
            }
        }
        d->was_focus = focus;
        aafield_redraw(obj);
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* Tags: UPA_Field_* and the MUIA_String_* above; UPA_Field_Tokens is required (the class draws from the screen's theme). */
Object* UP_NewField(const struct TagItem* tags) {
    Object* o;
    if (GetTagData(UPA_Field_Tokens, 0, (struct TagItem*)tags) == 0) {
        return NULL;
    }
    if (g_class == NULL) {
        g_class = AA_CLASS_CREATE(&aafield_class_desc);
    }
    if (g_class == NULL) {
        return NULL;
    }
    o = NewObjectA(g_class->mcc_Class, NULL, (struct TagItem*)tags);
    if (o != NULL) {
        g_made++;
    }
    return o;
}

Object* UP_NewHotkeyString(const struct TagItem* tags) {
    if (g_hotkey_class == NULL) {
        g_hotkey_class = AA_CLASS_CREATE(&aahotkeystring_class_desc);
    }
    return g_hotkey_class != NULL ? NewObjectA(g_hotkey_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewArgstring(const struct TagItem* tags) {
    if (g_argstring_class == NULL) {
        g_argstring_class = AA_CLASS_CREATE(&aaargstring_class_desc);
    }
    return g_argstring_class != NULL ? NewObjectA(g_argstring_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

uint32_t mui_aafield_made(void) {
    return g_made;
}

void mui_aafield_class_free(void) {
    if (g_class != NULL) {
        MUI_DeleteCustomClass(g_class);
        g_class = NULL;
    }
}
