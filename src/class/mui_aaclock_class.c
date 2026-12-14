/* UP-Clock: Clock.mcc equivalent (public ids of the MUI 5 SDK Clock_mcc.h). A digital HH:MM:SS face that ticks once a second while
 * shown. The clock shows system time plus an offset: setting MUIA_Clock_Hour, _Minute or _Second moves the offset so that field
 * reads the new value. Timer pattern of mui_aabusy_class.c; the tick notifies Hour, Minute and Second through the superclass. */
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

#define AACLOCK_DAY 86400L
#define UPM_Clock_Tick UP_TAG(UP_CLS_CLOCK_PRIVATE, 0xF0) /* private timer method */
#define UP_CLS_CLOCK_PRIVATE 0x7F                         /* private index: no public id lives here */

typedef struct aaclock_data {
    LONG offset;      /* seconds added to the system time of day */
    LONG last;        /* last shown second of day, -1 before the first tick */
    BOOL wrapped;     /* MUIA_Clock_Wrapped: the last tick passed midnight */
    int shown;
    Object* app;
    struct MUI_InputHandlerNode ihn;
    aa_ctx aa;
} aaclock_data;

static struct MUI_CustomClass* g_clock_class;

static LONG aaclock_sysday(void) {
    ULONG secs = 0, micros = 0;
    CurrentTime(&secs, &micros);
    return (LONG)(secs % (ULONG)AACLOCK_DAY);
}

static LONG aaclock_wrap(LONG s) {
    s %= AACLOCK_DAY;
    return s < 0 ? s + AACLOCK_DAY : s;
}

static LONG aaclock_now(const aaclock_data* d) {
    return aaclock_wrap(aaclock_sysday() + d->offset);
}

static void aaclock_two(char* p, LONG v) { /* two digits, no stdio in a class library */
    p[0] = (char)('0' + v / 10), p[1] = (char)('0' + v % 10);
}

static void aaclock_disarm(aaclock_data* d) {
    if (d->app != NULL) {
        DoMethod(d->app, MUIM_Application_RemInputHandler, (ULONG)&d->ihn);
        d->app = NULL;
    }
}

static void aaclock_arm(Object* obj, aaclock_data* d) {
    aaclock_disarm(d);
    if (!d->shown) {
        return;
    }
    d->ihn.ihn_Object = obj;
    d->ihn.ihn_Flags = MUIIHNF_TIMER;
    d->ihn.ihn_Millis = 1000;
    d->ihn.ihn_Method = UPM_Clock_Tick;
    d->app = _app(obj);
    DoMethod(d->app, MUIM_Application_AddInputHandler, (ULONG)&d->ihn);
}

/* Set one field of the shown time; the other two stay. */
static void aaclock_setfield(aaclock_data* d, LONG unit, LONG range, LONG v) {
    LONG now = aaclock_now(d);
    LONG cur = (now / unit) % range;
    d->offset = aaclock_wrap(d->offset + (v - cur) * unit);
}

static int aaclock_apply(aaclock_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    int changed = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == MUIA_Clock_Hour) {
            aaclock_setfield(d, 3600, 24, (LONG)ti->ti_Data), changed = 1;
        } else if (ti->ti_Tag == MUIA_Clock_Minute) {
            aaclock_setfield(d, 60, 60, (LONG)ti->ti_Data), changed = 1;
        } else if (ti->ti_Tag == MUIA_Clock_Second) {
            aaclock_setfield(d, 1, 60, (LONG)ti->ti_Data), changed = 1;
        }
    }
    return changed;
}

static ULONG aaclock_setup(struct IClass* cl, Object* obj, Msg msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    return TRUE;
}

static ULONG aaclock_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    aaclock_disarm(d);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaclock_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    int w = aa_text_width(&d->aa, obj, "00:00:00") + 8;
    int h = aa_text_height(&d->aa, obj) + 4;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += w;
    msg->MinMaxInfo->DefWidth += w;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += h;
    msg->MinMaxInfo->DefHeight += h;
    msg->MinMaxInfo->MaxHeight += h;
    return 0;
}

static ULONG aaclock_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    char buf[12];
    LONG s;
    int l, t, w, h, tw, th;
    uint32_t bg = d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED];
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_rect(&d->aa, rp, l, t, l + w - 1, t + h - 1, bg);
    s = aaclock_now(d);
    aaclock_two(buf, s / 3600), buf[2] = ':', aaclock_two(buf + 3, (s / 60) % 60), buf[5] = ':', aaclock_two(buf + 6, s % 60), buf[8] = 0;
    tw = aa_text_width(&d->aa, obj, buf);
    th = aa_text_height(&d->aa, obj);
    aa_text(&d->aa, obj, rp, l + (w - tw) / 2, t + (h - th) / 2, buf, d->aa.tok[SEL_GUI_TOKEN_TEXT], bg);
    return 0;
}

static ULONG aaclock_tick(struct IClass* cl, Object* obj, aaclock_data* d) {
    LONG s = aaclock_now(d);
    if (s == d->last) {
        return 0;
    }
    d->wrapped = d->last > s; /* the second of day went down: midnight passed */
    d->last = s;
    /* the superclass (Notify) fires the notifications; our OM_SET is skipped so the offset stays */
    SetSuperAttrs(cl, obj, MUIA_Clock_Second, (ULONG)(s % 60), MUIA_Clock_Minute, (ULONG)((s / 60) % 60), MUIA_Clock_Hour,
                  (ULONG)(s / 3600), d->wrapped ? MUIA_Clock_Wrapped : TAG_IGNORE, (ULONG)TRUE, TAG_DONE);
    if (d->shown && aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWUPDATE);
    }
    return 0;
}

static ULONG aaclock_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaclock_data* d;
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
    d->last = -1;
    aaclock_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaclock_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    LONG s = aaclock_now(d);
    switch (msg->opg_AttrID) {
    case MUIA_Clock_Hour:
        *msg->opg_Storage = (ULONG)(s / 3600);
        return TRUE;
    case MUIA_Clock_Minute:
        *msg->opg_Storage = (ULONG)((s / 60) % 60);
        return TRUE;
    case MUIA_Clock_Second:
        *msg->opg_Storage = (ULONG)(s % 60);
        return TRUE;
    case MUIA_Clock_Wrapped:
        *msg->opg_Storage = (ULONG)d->wrapped;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaclock_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaclock_dispatch(void);
const struct aa_class_desc aaclock_class_desc = {MUIC_Area, sizeof(aaclock_data), aaclock_dispatch, &g_clock_class};
__asm__(".text\n.even\n.globl _aaclock_dispatch\n_aaclock_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaclock_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaclock_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aaclock_data* d = INST_DATA(cl, obj);
    ULONG r;
    switch (msg->MethodID) {
    case OM_NEW:
        return aaclock_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        if (aaclock_apply(d, ((struct opSet*)msg)->ops_AttrList) && d->shown && aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWUPDATE);
        }
        return DoSuperMethodA(cl, obj, msg);
    case OM_GET:
        return aaclock_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aaclock_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aaclock_cleanup(cl, obj, msg);
    case MUIM_Show:
        r = DoSuperMethodA(cl, obj, msg);
        d->shown = 1;
        aaclock_arm(obj, d);
        return r;
    case MUIM_Hide:
        d->shown = 0;
        aaclock_disarm(d);
        return DoSuperMethodA(cl, obj, msg);
    case MUIM_AskMinMax:
        return aaclock_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aaclock_draw(cl, obj, (struct MUIP_Draw*)msg);
    case UPM_Clock_Tick:
        return aaclock_tick(cl, obj, d);
    case MUIM_Clock_OffsetFromTime: {
        /* Assumption (the SDK header gives no semantics): the seconds the given time lies after the shown time, in -43200..43199. */
        struct MUIP_Clock_OffsetFromTime* m = (struct MUIP_Clock_OffsetFromTime*)msg;
        LONG diff = aaclock_wrap(m->hour * 3600 + m->min * 60 + m->sec - aaclock_now(d));
        return (ULONG)(diff >= AACLOCK_DAY / 2 ? diff - AACLOCK_DAY : diff);
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewClock(const struct TagItem* tags) {
    if (g_clock_class == NULL) {
        g_clock_class = AA_CLASS_CREATE(&aaclock_class_desc);
    }
    return g_clock_class != NULL ? NewObjectA(g_clock_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
