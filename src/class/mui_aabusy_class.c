/* UP-Busy: Busy.mcc equivalent (public ids of the MUI 5 SDK Busy_mcc.h). An indeterminate progress bar: an Accent block that slides
 * across a Surface Pressed track. MUIA_Busy_Speed is the milliseconds between two steps; MUIV_Busy_Speed_Off stops it and
 * MUIV_Busy_Speed_User steps only on MUIM_Busy_Move (the BusyBar macro). Draw pattern of mui_aalamp_class.c, timer of mui_aatext_class.c:
 * the timer node sends MUIM_Busy_Move itself. */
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

#define AABUSY_DEFAULT_MS 50 /* Busy.mcc's default step when the app gives no speed */

typedef struct aabusy_data {
    LONG speed;       /* MUIA_Busy_Speed */
    ULONG showhide;   /* MUIA_Busy_ShowHideIH, stored and answered */
    ULONG pos;        /* step counter; the block offset is pos * step px, wrapped */
    int shown;
    Object* app;      /* non-NULL while the timer node hangs off the application */
    struct MUI_InputHandlerNode ihn;
    aa_ctx aa;
} aabusy_data;

static struct MUI_CustomClass* g_busy_class;

static void aabusy_disarm(aabusy_data* d) {
    if (d->app != NULL) {
        DoMethod(d->app, MUIM_Application_RemInputHandler, (ULONG)&d->ihn);
        d->app = NULL;
    }
}

/* The timer runs only while shown, whatever MUIA_Busy_ShowHideIH says (shortcut: the original may keep it running while hidden
 * when ShowHideIH is FALSE, which only costs CPU; upgrade if an app relies on steps counted while hidden). */
static void aabusy_arm(Object* obj, aabusy_data* d) {
    aabusy_disarm(d);
    if (!d->shown || d->speed <= 0) {
        return;
    }
    d->ihn.ihn_Object = obj;
    d->ihn.ihn_Flags = MUIIHNF_TIMER;
    d->ihn.ihn_Millis = (UWORD)d->speed;
    d->ihn.ihn_Method = MUIM_Busy_Move;
    d->app = _app(obj);
    DoMethod(d->app, MUIM_Application_AddInputHandler, (ULONG)&d->ihn);
}

static void aabusy_apply(aabusy_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    while ((ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == MUIA_Busy_Speed) {
            d->speed = (LONG)ti->ti_Data;
        } else if (ti->ti_Tag == MUIA_Busy_ShowHideIH) {
            d->showhide = ti->ti_Data;
        }
    }
}

static ULONG aabusy_setup(struct IClass* cl, Object* obj, Msg msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    return TRUE;
}

static ULONG aabusy_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    aabusy_disarm(d);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aabusy_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    int h = d->aa.font_px > 8 ? d->aa.font_px : 8;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += 4 * h;
    msg->MinMaxInfo->DefWidth += 12 * h;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += h;
    msg->MinMaxInfo->DefHeight += h;
    msg->MinMaxInfo->MaxHeight += h;
    return 0;
}

static ULONG aabusy_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h, bw, span, x0, x1;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_rect(&d->aa, rp, l, t, l + w - 1, t + h - 1, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    if (w < 4 || h < 3) {
        return 0;
    }
    /* the block enters at the left edge and leaves at the right one, then starts again */
    bw = w / 4 > 2 ? w / 4 : 2;
    span = w + bw;
    x0 = l + (int)((d->pos * (ULONG)(h / 4 > 1 ? h / 4 : 1)) % (ULONG)span) - bw;
    x1 = x0 + bw - 1;
    if (x0 < l + 1) x0 = l + 1;
    if (x1 > l + w - 2) x1 = l + w - 2;
    if (x1 >= x0) {
        aa_rect(&d->aa, rp, x0, t + 1, x1, t + h - 2, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
    }
    return 0;
}

static ULONG aabusy_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aabusy_data* d;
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
    d->speed = AABUSY_DEFAULT_MS;
    aabusy_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aabusy_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    LONG speed = d->speed;
    aabusy_apply(d, msg->ops_AttrList);
    if (speed != d->speed) {
        aabusy_arm(obj, d);
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aabusy_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Busy_Speed:
        *msg->opg_Storage = (ULONG)d->speed;
        return TRUE;
    case MUIA_Busy_ShowHideIH:
        *msg->opg_Storage = d->showhide;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aabusy_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aabusy_dispatch(void);
const struct aa_class_desc aabusy_class_desc = {MUIC_Area, sizeof(aabusy_data), aabusy_dispatch, &g_busy_class};
__asm__(".text\n.even\n.globl _aabusy_dispatch\n_aabusy_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aabusy_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aabusy_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aabusy_data* d = INST_DATA(cl, obj);
    ULONG r;
    switch (msg->MethodID) {
    case OM_NEW:
        return aabusy_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aabusy_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aabusy_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aabusy_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aabusy_cleanup(cl, obj, msg);
    case MUIM_Show:
        r = DoSuperMethodA(cl, obj, msg);
        d->shown = 1;
        aabusy_arm(obj, d);
        return r;
    case MUIM_Hide:
        d->shown = 0;
        aabusy_disarm(d);
        return DoSuperMethodA(cl, obj, msg);
    case MUIM_AskMinMax:
        return aabusy_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aabusy_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_Busy_Move: /* one step; the timer sends it too */
        d->pos++;
        if (d->shown && aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWUPDATE);
        }
        return 0;
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewBusy(const struct TagItem* tags) {
    if (g_busy_class == NULL) {
        g_busy_class = AA_CLASS_CREATE(&aabusy_class_desc);
    }
    return g_busy_class != NULL ? NewObjectA(g_busy_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
