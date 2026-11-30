/* UP-Scrollbutton: MUIC_Scrollbutton equivalent, one arrow button. Dispatcher and event pattern of mui_aascroller_class.c. A press
 * and every few ticks while held count UPA_Scrollbutton_Pressed up, so a notify on it scrolls a list or a group. Amiga only. */
#include <mcc/up.h>
#include "mui_aa_class.h"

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

#include "mui_aa_draw.h"

#define SB_REPEAT_DELAY 6 /* IntuiTicks (10 Hz) before the held button repeats, then one step per tick */

typedef struct aascrollbutton_data {
    aa_ctx aa;
    struct MUI_EventHandlerNode ehn;
    ULONG dir, pressed;
    int hover, held, tick;
    int shown; /* AA_SHOWN_CASES */
} aascrollbutton_data;

static struct MUI_CustomClass* g_scrollbutton_class;

static ULONG aascrollbutton_setup(struct IClass* cl, Object* obj, Msg msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    d->hover = d->held = 0;
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_INTUITICKS;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aascrollbutton_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    d->hover = d->held = 0;
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aascrollbutton_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    int s = d->aa.font_px + 4;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += s;
    msg->MinMaxInfo->DefWidth += s;
    msg->MinMaxInfo->MaxWidth += s;
    msg->MinMaxInfo->MinHeight += s;
    msg->MinMaxInfo->DefHeight += s;
    msg->MinMaxInfo->MaxHeight += s;
    return 0;
}

static ULONG aascrollbutton_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h, n, cx, cy, i;
    uint32_t ink;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_erase(&d->aa, obj, l, t, w, h);
    aa_round_fill(&d->aa, rp, l, t, w, h, 3,
                  d->aa.tok[d->held && d->hover ? SEL_GUI_TOKEN_SURFACE_PRESSED : d->hover ? SEL_GUI_TOKEN_SURFACE_HOVER : SEL_GUI_TOKEN_SURFACE_RAISED]);
    ink = d->aa.tok[d->hover ? SEL_GUI_TOKEN_TEXT : SEL_GUI_TOKEN_TEXT_MUTED];
    n = (w < h ? w : h) / 4; /* arrow depth in rows; the base is 2n-1 wide */
    cx = l + w / 2, cy = t + h / 2;
    for (i = 0; i < n; i++) { /* row i of the triangle, tip first */
        int a = i, b = cy - n / 2 + i, c = cx - n / 2 + i;
        switch (d->dir) {
        case UPV_Scrollbutton_Up:
            aa_rect(&d->aa, rp, cx - a, b, cx + a, b, ink);
            break;
        case UPV_Scrollbutton_Down:
            aa_rect(&d->aa, rp, cx - (n - 1 - a), b, cx + (n - 1 - a), b, ink);
            break;
        case UPV_Scrollbutton_Left:
            aa_rect(&d->aa, rp, c, cy - a, c, cy + a, ink);
            break;
        default:
            aa_rect(&d->aa, rp, c, cy - (n - 1 - a), c, cy + (n - 1 - a), ink);
            break;
        }
    }
    return 0;
}

static void aascrollbutton_step(Object* obj, aascrollbutton_data* d) {
    set(obj, UPA_Scrollbutton_Pressed, d->pressed + 1);
}

static ULONG aascrollbutton_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    int in;
    if (im == NULL) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    in = aa_inside(d->shown, obj, im);
    switch (im->Class) {
    case IDCMP_INTUITICKS:
        if (d->held && d->hover && --d->tick <= 0) {
            d->tick = 1;
            aascrollbutton_step(obj, d);
        }
        return 0;
    case IDCMP_MOUSEMOVE:
        if (in != d->hover) {
            d->hover = in;
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
        return 0;
    case IDCMP_MOUSEBUTTONS:
        if (im->Code == SELECTDOWN && in) {
            d->held = d->hover = 1, d->tick = SB_REPEAT_DELAY;
            aa_redraw(obj, MADF_DRAWOBJECT);
            aascrollbutton_step(obj, d);
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == SELECTUP && d->held) {
            d->held = 0;
            aa_redraw(obj, MADF_DRAWOBJECT);
            return MUI_EventHandlerRC_Eat;
        }
        return 0;
    }
    return 0;
}

static ULONG aascrollbutton_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aascrollbutton_data* d;
    struct opSet nm;
    struct TagItem def[2];
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = TAG_MORE, def[1].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->dir = GetTagData(UPA_Scrollbutton_Direction, UPV_Scrollbutton_Up, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aascrollbutton_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    struct TagItem* ti = FindTagItem(UPA_Scrollbutton_Pressed, msg->ops_AttrList);
    if (ti != NULL) {
        d->pressed = ti->ti_Data;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aascrollbutton_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aascrollbutton_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case UPA_Scrollbutton_Direction:
        *msg->opg_Storage = d->dir;
        return TRUE;
    case UPA_Scrollbutton_Pressed:
        *msg->opg_Storage = d->pressed;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aascrollbutton_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aascrollbutton_dispatch(void);
const struct aa_class_desc aascrollbutton_class_desc = {MUIC_Area, sizeof(aascrollbutton_data), aascrollbutton_dispatch, &g_scrollbutton_class};
__asm__(".text\n.even\n.globl _aascrollbutton_dispatch\n_aascrollbutton_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aascrollbutton_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aascrollbutton_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aascrollbutton_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aascrollbutton_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aascrollbutton_get(cl, obj, (struct opGet*)msg);
    AA_SHOWN_CASES(aascrollbutton_data)
    case MUIM_Setup:
        return aascrollbutton_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aascrollbutton_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aascrollbutton_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aascrollbutton_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aascrollbutton_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewScrollbutton(const struct TagItem* tags) {
    if (g_scrollbutton_class == NULL) {
        g_scrollbutton_class = AA_CLASS_CREATE(&aascrollbutton_class_desc);
    }
    return g_scrollbutton_class != NULL ? NewObjectA(g_scrollbutton_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
