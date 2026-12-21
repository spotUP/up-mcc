/* Selecta_AAButton (I665 spike, rebuilt on mui_aa_draw in I667a, rolled out to every button in I667b). MUI 3.8:
 * MUI_CreateCustomClass on Area, same dispatcher pattern as mui_canvas_class.c. Draw: the super class fills the parent
 * background (so the corners show the panel), then one flat rounded fill in the role and state colour (mui_aa_button_rgb),
 * the baked Lucide icon drawn as pen runs in a four step ramp from face to caption colour, then the caption through aa_text
 * (TC, palette ramp or plain backend, see mui_aa_draw.c). No bevel pens, no shine, no shadow. Press tracking stays with MUI
 * (RelVerify and MUIA_Selected, notification on MUIA_Pressed), hover is a mouse move handler. */
#include "mui_aabtn_class.h"
#include "mui_aa_class.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "map/mui_icons.h"
#include "mui_aa.h"
#include "mui_aa_draw.h"
#include "mui_aa_tick.h"
#include "mui_aatip.h"
#include "map/mui_log.h"

extern struct Library* MUIMasterBase;

typedef struct aabtn_data {
    char caption[48], widest[48];
    const UP_IconData* data; /* UPA_Button_IconData, caller owned */
    int icon[2], alt, icon_only, role, hover, backend, minw, minh, align, on, fit, fixed_w, fixed_h, flat;
    up_metrics_t m;
    aa_ctx aa;
    int shown; /* MUIM_Show seen, MUIM_Hide not yet (AA_SHOWN_CASES); outside aa_ctx, whose ABI 2 layout is frozen */
    struct MUI_EventHandlerNode ehn;
    aatip_slot tip; /* I731: flat tooltip text, side and hover edge */
} aabtn_data;

static struct MUI_CustomClass* g_class;
static uint32_t g_made;

static int aabtn_state(Object* obj, const aabtn_data* d) {
    ULONG sel = 0, dis = 0;
    GetAttr(MUIA_Selected, obj, &sel);
    GetAttr(MUIA_Disabled, obj, &dis);
    if (d->role == MUI_AA_ROLE_TOGGLE) { /* AACheck: Selected is the checked value, not a press */
        return dis ? MUI_AA_DISABLED : sel ? MUI_AA_SELECTED : d->hover ? MUI_AA_HOVER : MUI_AA_NORMAL;
    }
    return dis ? MUI_AA_DISABLED : sel ? MUI_AA_PRESSED : d->on ? MUI_AA_SELECTED : d->hover ? MUI_AA_HOVER : MUI_AA_NORMAL;
}

/* Icon slots: a body index of the baked set, AABTN_NO_ICON, or AABTN_DATA_ICON (the caller's UP_IconData). */
enum { AABTN_NO_ICON = -1, AABTN_DATA_ICON = -2 };

static int aabtn_cur_icon(const aabtn_data* d) {
    return d->icon[d->alt] != AABTN_NO_ICON ? d->icon[d->alt] : d->icon[0];
}

/* A normal button on a raised card has the card's own colour as its face and vanishes until hover: lift it one step (hover token, hover shows the pressed token).
 * On pen screens too: bg_rgb is the parent role colour there as well, and the button on a card had no face on a 640x256 Workbench. */
static void aabtn_face(const aabtn_data* d, int st, uint32_t* face, uint32_t* text) {
    /* a captioned toggle (row 93) looks like a normal button until checked, then takes the ACCENT face of the toggle role */
    int role = d->role == MUI_AA_ROLE_TOGGLE && st != MUI_AA_SELECTED && !mui_aabtn_is_check(d->role, d->caption) ? MUI_AA_ROLE_NORMAL : d->role;
    mui_aa_button_rgb(d->aa.tok, role, st, face, text);
    if (role == MUI_AA_ROLE_NORMAL && *face == d->aa.bg_rgb) {
        *face = d->aa.tok[st == MUI_AA_NORMAL ? SEL_GUI_TOKEN_SURFACE_HOVER : SEL_GUI_TOKEN_SURFACE_PRESSED];
    }
    if (d->flat && d->aa.tc && st == MUI_AA_NORMAL) {
        *face = d->aa.bg_rgb; /* flat: the parent shows through until hover or press */
    }
}

static ULONG aabtn_setup(struct IClass* cl, Object* obj, Msg msg) {
    aabtn_data* d = INST_DATA(cl, obj);
    uint32_t face, text;
    int st;
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    up_metrics_aspect(d->aa.font_px, d->aa.aspect_q8, &d->m);
    up_metrics_fit_icon(&d->m, aa_text_height(&d->aa, obj));
    for (st = MUI_AA_NORMAL; st <= MUI_AA_SELECTED; st++) {
        aabtn_face(d, st, &face, &text);
        aa_hold(&d->aa, face);
    }
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_FOCUS_RING]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT_DISABLED]); /* the disabled checked toggle */
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE]);
    aa_hold(&d->aa, d->aa.bg_rgb);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT]); /* the tab underline */
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY | IDCMP_INACTIVEWINDOW;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aabtn_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aabtn_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    d->hover = 0;
    d->tip.in = 0;
    aatip_drop(obj);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

/* Size from the widest caption. Runs at every layout (AskMinMax), so a fit button (no widest in its spec, e.g. a breadcrumb) grows with
 * the caption mui_aabtn_set_caption gave it inside the caller's InitChange/ExitChange. */
static void aabtn_measure(Object* obj, aabtn_data* d) {
    int tw = 0;
    if (!d->icon_only) {
        tw = aa_text_width(&d->aa, obj, d->widest);
    }
    d->minw = 2 * d->m.pad_x + (aabtn_cur_icon(d) != AABTN_NO_ICON ? d->m.icon_px : 0) + (tw > 0 ? (aabtn_cur_icon(d) != AABTN_NO_ICON ? d->m.icon_gap : 0) + tw : 0);
    d->minh = d->m.height;
    if (aabtn_cur_icon(d) != AABTN_NO_ICON && d->m.icon_h + 2 * d->m.pad_y > d->minh) {
        d->minh = d->m.icon_h + 2 * d->m.pad_y;
    }
    if (!d->icon_only && aa_text_height(&d->aa, obj) + 2 * d->m.pad_y > d->minh) {
        d->minh = aa_text_height(&d->aa, obj) + 2 * d->m.pad_y;
    }
    if (mui_aabtn_is_check(d->role, d->caption)) { /* AACheck: a fixed square box; a captioned toggle sizes as a button */
        d->minw = d->m.check_px, d->minh = d->m.check_h;
    }
}

static ULONG aabtn_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aabtn_data* d = INST_DATA(cl, obj);
    mui_btn_box_t bx;
    DoSuperMethodA(cl, obj, (Msg)msg);
    aabtn_measure(obj, d);
    {
        /* A flat icon-only button with no fixed width is a square of its height, so the draw (w == h) makes it a circle on every
         * metrics tier; a literal pixel square was taller than the PAL tab strip it sits beside. */
        int fw = d->fixed_w;
        if (fw == 0 && d->flat && d->icon_only) {
            fw = (d->fixed_h != 0 ? d->fixed_h : d->minh) * d->m.aspect_q8 / 256; /* the height decides: a wider square grew the row past
                                                                               * the strip; as columns, so it is square on tall pixels */
        }
        mui_aabtn_minmax((uint32_t)d->minw, (uint32_t)d->minh, (uint32_t)fw, (uint32_t)d->fixed_h, (uint32_t)mui_aabtn_is_check(d->role, d->caption), &bx); /* I973b */
    }
    msg->MinMaxInfo->MinWidth += bx.min_w;
    msg->MinMaxInfo->DefWidth += bx.def_w;
    msg->MinMaxInfo->MaxWidth = bx.w_fixed ? msg->MinMaxInfo->MinWidth : MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += bx.min_h;
    msg->MinMaxInfo->DefHeight += bx.def_h;
    msg->MinMaxInfo->MaxHeight += bx.min_h;
    return 0;
}

/* The baked icon (or the caller's UP_IconData alpha mask) through the shared aa_icon (mui_aa_icon.c). */
static void aabtn_icon(aabtn_data* d, struct RastPort* rp, int icon, int x, int y, int px, int ph, uint32_t face, uint32_t ink) {
    aa_icon(&d->aa, rp, icon, icon == AABTN_DATA_ICON ? d->data : NULL, x, y, px, ph, face, ink);
}

/* I1341: width callback of mui_aa_text_fit for a caption cut (as aalist_width): ink width of the first len bytes in the button's font. */
typedef struct aabtn_fit {
    aabtn_data* d;
    Object* self;
} aabtn_fit;

static int aabtn_width(void* ctx, const char* s, int len) {
    aabtn_fit* f = (aabtn_fit*)ctx;
    char buf[sizeof f->d->caption];
    if (len >= (int)sizeof buf) {
        len = (int)sizeof buf - 1;
    }
    memcpy(buf, s, (size_t)len);
    buf[len] = '\0';
    return aa_text_width(&f->d->aa, f->self, buf);
}

static ULONG aabtn_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aabtn_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    ULONG active = 0;
    int l, t, w, h, tw = 0, th = 0, state, icon = aabtn_cur_icon(d), cw, x, rad;
    uint32_t face, text;
    char cap[sizeof d->caption];
    strcpy(cap, d->caption);
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj);
    t = _mtop(obj);
    w = _mwidth(obj);
    h = _mheight(obj);
    state = aabtn_state(obj, d);
    rad = (d->flat && w == h * d->m.aspect_q8 / 256) ? w / 2 : d->m.radius; /* a flat physically square button is a circle */
    aabtn_face(d, state, &face, &text);
    if (mui_aabtn_is_check(d->role, d->caption)) {
        /* AACheck: the paint plan (mui_aa_check_plan) draws corners, outline and face; the checked box is ACCENT with the caller's icon, or the tick when it names none. */
        int bx = l + (w - d->m.check_px) / 2, by = t + (h - d->m.check_h) / 2, cp = d->m.check_px, ch = d->m.check_h, asp = d->m.aspect_q8;
        mui_aa_check_op_t ops[MUI_AASEL_OPS];
        ULONG sel = 0;
        int n, k;
        GetAttr(MUIA_Selected, obj, &sel);
        if (state == MUI_AA_DISABLED && sel) { /* disabled keeps the checked value: the box and tick UP-Checkmark shows */
            n = mui_aa_checkmark_plan(d->aa.tok, &d->m, 1, state, ops, &text);
            face = ops[n - 1].rgb;
        } else {
            n = mui_aa_check_plan(d->aa.tok, &d->m, state, ops);
        }
        ops[0].rgb = d->aa.bg_rgb; /* the corners show the real parent (a raised card), not the SURFACE the plan assumes */
        for (k = 0; k < n; k++) {
            int iv = ops[k].inset > 0 ? up_rows(ops[k].inset, asp) : 0; /* I949e: the inset is a physical length, fewer rows on tall pixels */
            aa_round_fill(&d->aa, rp, bx + ops[k].inset, by + iv, cp - 2 * ops[k].inset, ch - 2 * iv, ops[k].radius, ops[k].rgb);
        }
        if (sel && icon == AABTN_NO_ICON) {
            aa_tick(&d->aa, rp, &d->m, bx, by, text);
        } else if (sel) {
            aabtn_icon(d, rp, icon, bx + 2, by + up_rows(2, asp), cp - 4, ch - 2 * up_rows(2, asp), face, text);
        }
        if (aa_live(obj)) {
            GetAttr(MUIA_Window_ActiveObject, _win(obj), &active);
            if ((Object*)active == obj) {
                aa_round_frame(&d->aa, rp, bx, by, cp, ch, ops[n - 1].inset > 0 ? ops[n - 1].radius + ops[n - 1].inset : ops[n - 1].radius, d->aa.tok[SEL_GUI_TOKEN_FOCUS_RING]);
            }
        }
        d->backend = d->aa.backend + 1;
        return 0;
    }
    if (d->aa.tc) {
        /* I685x: the super filled the corner wedges with the snapped parent pen; on truecolour repaint them in the exact parent RGB. */
        aa_round_corners(&d->aa, rp, l, t, w, h, rad, d->aa.bg_rgb);
    }
    if (d->role == MUI_AA_ROLE_TAB) {
        /* Flat tab: a square erase in the strip ground; the active tab's ACCENT underline is drawn here, by the chip that repaints, so a
         * repaint after a click can never erase a line the strip drew (the old blue flash). */
        aa_rect(&d->aa, rp, l, t, l + w - 1, t + h - 1, face);
        if (state == MUI_AA_SELECTED || state == MUI_AA_PRESSED) {
            int lx, ly, lw, lh;
            uint32_t line;
            mui_aa_tabs_line(d->aa.font_px, l, t, w, h, &lx, &ly, &lw, &lh);
            lh = up_rows(lh, d->m.aspect_q8);
            ly = t + h - lh;
            mui_aa_tabs_rgb(d->aa.tok, &line, NULL, NULL);
            aa_rect(&d->aa, rp, lx, ly, lx + lw - 1, ly + lh - 1, line);
        }
    } else {
        aa_round_fill(&d->aa, rp, l, t, w, h, rad, face);
        aa_low_outline(&d->aa, rp, l, t, w, h, rad);
    }
    if (!d->icon_only) {
        int room = mui_aa_btn_text_room(w, d->m.pad_x, d->m.icon_px, d->m.icon_gap, icon != AABTN_NO_ICON);
        tw = aa_text_width(&d->aa, obj, d->caption);
        th = aa_text_height(&d->aa, obj);
        if (tw > room) { /* I1341: a caption wider than its button (a bounded tile with a song title) is cut with "...", never drawn past the face */
            aabtn_fit fit;
            fit.d = d;
            fit.self = obj;
            mui_aa_text_fit(d->caption, room, aabtn_width, &fit, cap, (int)sizeof cap);
            tw = aa_text_width(&d->aa, obj, cap);
        }
    }
    cw = (icon != AABTN_NO_ICON ? d->m.icon_px : 0) + (icon != AABTN_NO_ICON && tw > 0 ? d->m.icon_gap : 0) + tw;
    x = l + mui_aa_btn_content_x(d->align, w, cw, d->m.pad_x);
    if (icon != AABTN_NO_ICON) {
        int iy = t + (h - d->m.icon_h) / 2, ib[4];
        /* icon-only: the glyph's ink box is centred in the face on both axes (the left-aligned cell put the "x" off centre in its circle) */
        if (d->icon_only && aa_icon_ink(icon, icon == AABTN_DATA_ICON ? d->data : NULL, d->m.icon_px, d->m.icon_h, ib)) {
            x = l + (w - (ib[2] - ib[0] + 1)) / 2 - ib[0];
            iy = t + (h - (ib[3] - ib[1] + 1)) / 2 - ib[1];
        }
        aabtn_icon(d, rp, icon, x, iy, d->m.icon_px, d->m.icon_h, face, text);
        x += d->m.icon_px + d->m.icon_gap;
    }
    if (tw > 0) {
        int centre = icon == AABTN_NO_ICON && d->align == UPV_Button_Align_Centre; /* beside an icon the caption keeps to the icon */
        aa_text(&d->aa, obj, rp, x, t + (h - th) / 2, cap, centre ? text | AA_TEXT_CENTRE : text, face);
    }
    /* I1308d: no role draws an edge. The I685w run 5 TEXT_MUTED 1 px frame on ghost buttons was the grey outline Johan saw around the
     * sidebar doors, the +/> buttons and the crumb on rig 2; the desktop ghost button has none. Only the focus ring frames a button. */
    if (aa_live(obj)) {
        GetAttr(MUIA_Window_ActiveObject, _win(obj), &active);
        if ((Object*)active == obj) {
            aa_round_frame(&d->aa, rp, l, t, w, h, rad, d->aa.tok[SEL_GUI_TOKEN_FOCUS_RING]);
        }
    }
    d->backend = d->aa.backend + 1;
    return 0;
}

static ULONG aabtn_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aabtn_data* d = INST_DATA(cl, obj);
    if (msg->imsg != NULL && msg->imsg->Class == IDCMP_MOUSEMOVE) {
        int in = aa_inside(d->shown, obj, msg->imsg);
        aatip_event(obj, &d->tip, msg->imsg, in);
        if (in != d->hover) {
            d->hover = in;
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
    }
    if (msg->imsg != NULL && msg->imsg->Class != IDCMP_MOUSEMOVE) {
        aatip_event(obj, &d->tip, msg->imsg, 0);
    }
    return 0;
}

/* OM_NEW: the one place UPA_Button_* are parsed, so UP_NewButton and a by-name MUI_NewObject("UP-Button.mcc") build the same object.
 * Defaults: no frame, on the cycle chain, input mode by role (toggle or release); MUIA_ShortHelp, MUIA_Selected, MUIA_Weight,
 * MUIA_ControlChar pass through to the Area. */
static ULONG aabtn_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aabtn_data* d;
    struct opSet nm;
    struct TagItem def[5];
    struct TagItem* tags = msg->ops_AttrList;
    int role = (int)GetTagData(UPA_Button_Role, UPV_Button_Role_Normal, tags);
    const char* caption = (const char*)GetTagData(UPA_Button_Caption, (ULONG)(uintptr_t) "", tags);
    const char* widest = (const char*)GetTagData(UPA_Button_Widest, 0, tags);
    const UP_IconData* data = (const UP_IconData*)(uintptr_t)GetTagData(UPA_Button_IconData, 0, tags);
    int icon = mui_icon_index((const char*)(uintptr_t)GetTagData(UPA_Button_Icon, 0, tags));
    if (icon < 0) {
        icon = data != NULL ? AABTN_DATA_ICON : AABTN_NO_ICON;
    }
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_InputMode, def[1].ti_Data = role == MUI_AA_ROLE_TOGGLE ? MUIV_InputMode_Toggle : MUIV_InputMode_RelVerify;
    def[2].ti_Tag = MUIA_CycleChain, def[2].ti_Data = (ULONG)TRUE;
    /* The face shows the press itself; MUI's own selected state filled the whole box, rounded corners included, in its select pen. */
    def[3].ti_Tag = MUIA_ShowSelState, def[3].ti_Data = (ULONG)FALSE;
    def[4].ti_Tag = TAG_MORE, def[4].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)aatip_super_set(cl, obj, &nm, offsetof(aabtn_data, tip));
    if (obj == NULL) {
        return 0;
    }
    SetAttrs(obj, MUIA_KnowsDisabled, TRUE, TAG_DONE); /* aabtn_draw shows the disabled state */
    d = INST_DATA(cl, obj);
    strncpy(d->caption, caption, sizeof d->caption - 1);
    strncpy(d->widest, widest != NULL ? widest : caption, sizeof d->widest - 1);
    d->fit = widest == NULL;
    d->icon[0] = icon;
    d->data = data;
    d->icon[1] = mui_icon_index((const char*)(uintptr_t)GetTagData(UPA_Button_AltIcon, 0, tags));
    if (d->icon[1] < 0) {
        d->icon[1] = AABTN_NO_ICON;
    }
    d->icon_only = GetTagData(UPA_Button_IconOnly, FALSE, tags) && icon != AABTN_NO_ICON;
    d->role = role;
    d->align = (int)GetTagData(UPA_Button_Align, UPV_Button_Align_Left, tags);
    d->fixed_w = (int)GetTagData(UPA_Button_FixedWidth, 0, tags);
    d->fixed_h = (int)GetTagData(UPA_Button_FixedHeight, 0, tags);
    d->flat = GetTagData(UPA_Button_Flat, FALSE, tags) ? 1 : 0;
    return (ULONG)obj;
}

/* I625a6: first-call guards of the --log trace (one line per method, the first button that reaches it). */
static unsigned long g_n_setup, g_n_ask, g_n_show, g_n_draw;
static void aabtn_relayout(Object* obj);
static ULONG __attribute__((used)) aabtn_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aabtn_dispatch(void);
const struct aa_class_desc aabtn_class_desc = {MUIC_Area, sizeof(aabtn_data), aabtn_dispatch, &g_class};
__asm__(".text\n.even\n.globl _aabtn_dispatch\n_aabtn_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aabtn_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aabtn_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aabtn_new(cl, obj, (struct opSet*)msg);
    case OM_SET: {
        struct TagItem* on = FindTagItem(UPA_Button_On, ((struct opSet*)msg)->ops_AttrList);
        if (on != NULL) {
            mui_aabtn_set_on(obj, (int)on->ti_Data);
        }
        on = FindTagItem(UPA_Button_Alt, ((struct opSet*)msg)->ops_AttrList);
        if (on != NULL) {
            mui_aabtn_set_alt(obj, (int)on->ti_Data);
        }
        on = FindTagItem(UPA_Button_Caption, ((struct opSet*)msg)->ops_AttrList);
        if (on != NULL && on->ti_Data != 0) {
            mui_aabtn_set_caption(obj, (const char*)(uintptr_t)on->ti_Data);
        }
        return aatip_super_set(cl, obj, (struct opSet*)msg, offsetof(aabtn_data, tip));
    }
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == UPA_Button_Caption) {
            *((struct opGet*)msg)->opg_Storage = (ULONG)(uintptr_t)((aabtn_data*)INST_DATA(cl, obj))->caption;
            return TRUE;
        }
        if (aatip_get((struct opGet*)msg, &((aabtn_data*)INST_DATA(cl, obj))->tip)) {
            return TRUE;
        }
        break;
    case UPM_Shared_Fire: {
        aabtn_data* d = INST_DATA(cl, obj);
        return aatip_fire(obj, &d->aa, &d->tip);
    }
    case MUIM_Hide:
        ((aabtn_data*)INST_DATA(cl, obj))->shown = 0;
        aatip_drop(obj);
        break;
    case MUIM_Show:
        ((aabtn_data*)INST_DATA(cl, obj))->shown = 1;
        if (g_n_show++ == 0) {
            aa_trace("mcc: first MUIM_Show reached a button (window is open, layout done)");
        }
        break;
    case MUIM_Setup:
        if (g_n_setup++ == 0) {
            aa_trace("mcc: first MUIM_Setup reached a button");
        }
        return aabtn_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aabtn_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        if (g_n_ask++ == 0) {
            aa_trace("mcc: first MUIM_AskMinMax reached a button");
        }
        return aabtn_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        if (g_n_draw++ == 0) {
            aa_trace("mcc: first MUIM_Draw reached a button");
        }
        return aabtn_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aabtn_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewButton(const struct TagItem* tags) {
    Object* o;
    if (g_class == NULL) {
        g_class = AA_CLASS_CREATE(&aabtn_class_desc);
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

uint32_t mui_aabtn_made(void) {
    return g_made;
}

/* U2: a changed caption or icon can change the minimum size; ask the parent group to lay out again (no parent or no window yet: nothing to do). */
static void aabtn_relayout(Object* obj) {
    Object* parent = NULL;
    if (!aa_live(obj)) {
        return;
    }
    GetAttr(MUIA_Parent, obj, (ULONG*)&parent);
    if (parent != NULL && DoMethod(parent, MUIM_Group_InitChange)) {
        DoMethod(parent, MUIM_Group_ExitChange);
    }
}

void mui_aabtn_set_caption(Object* obj, const char* caption) {
    aabtn_data* d = INST_DATA(g_class->mcc_Class, obj);
    if (strcmp(d->caption, caption) == 0) {
        return;
    }
    strncpy(d->caption, caption, sizeof d->caption - 1);
    if (d->fit) {
        strncpy(d->widest, caption, sizeof d->widest - 1);
        d->widest[sizeof d->widest - 1] = '\0';
    }
    SetAttrs(obj, MUIA_ShortHelp, (ULONG)d->caption, TAG_DONE); /* icon-only buttons: the state text is the tooltip */
    aabtn_relayout(obj);
    aa_redraw(obj, MADF_DRAWOBJECT);
}

void mui_aabtn_set_on(Object* obj, int on) {
    aabtn_data* d = INST_DATA(g_class->mcc_Class, obj);
    if (d->on == (on != 0)) {
        return;
    }
    d->on = on != 0;
    if (aa_live(obj)) { /* AATabs sets the lit state while it builds, before any window exists (I684a) */
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
}

void mui_aabtn_set_alt(Object* obj, int alt) {
    aabtn_data* d = INST_DATA(g_class->mcc_Class, obj);
    if (d->alt == (alt != 0)) {
        return;
    }
    d->alt = alt != 0;
    aabtn_relayout(obj); /* the two icons may differ in size; a redraw alone would clip */
    aa_redraw(obj, MADF_DRAWOBJECT);
}

int mui_aabtn_backend(Object* obj) {
    return ((aabtn_data*)INST_DATA(g_class->mcc_Class, obj))->backend;
}

void mui_aabtn_class_free(void) {
    if (g_class != NULL) {
        MUI_DeleteCustomClass(g_class);
        g_class = NULL;
    }
    aa_free();
}
