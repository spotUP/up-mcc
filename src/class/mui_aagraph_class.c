/* UP-Graph (MUIC_Area): a bar chart of LONG values, the MUI gap B5 Graph. UPA_Graph_Values points at UPA_Graph_Count LONGs the
 * application owns (set Values again after changing them to redraw). UPA_Graph_Min / UPA_Graph_Max fix the scale; both 0 scale
 * to the values (minimum clamped to 0). Bars in the Accent token over a Divider baseline. Draw pattern of mui_aalamp_class.c.
 * shortcut: bars only, no line mode, axes or labels; upgrade when an app needs them. */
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

typedef struct aagraph_data {
    const LONG* values;
    ULONG count;
    LONG min, max;
    aa_ctx aa;
} aagraph_data;

static struct MUI_CustomClass* g_graph_class;

static int aagraph_apply(aagraph_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    int changed = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        switch (ti->ti_Tag) {
        case UPA_Graph_Values:
            d->values = (const LONG*)ti->ti_Data, changed = 1;
            break;
        case UPA_Graph_Count:
            d->count = ti->ti_Data, changed = 1;
            break;
        case UPA_Graph_Min:
            d->min = (LONG)ti->ti_Data, changed = 1;
            break;
        case UPA_Graph_Max:
            d->max = (LONG)ti->ti_Data, changed = 1;
            break;
        }
    }
    return changed;
}

static ULONG aagraph_setup(struct IClass* cl, Object* obj, Msg msg) {
    aagraph_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_DIVIDER]);
    return TRUE;
}

static ULONG aagraph_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aa_cleanup(&((aagraph_data*)INST_DATA(cl, obj))->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aagraph_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aagraph_data* d = INST_DATA(cl, obj);
    int px = d->aa.font_px > 8 ? d->aa.font_px : 8;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += (int)d->count * 2 + 2;
    msg->MinMaxInfo->DefWidth += px * 12;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += px;
    msg->MinMaxInfo->DefHeight += px * 5;
    msg->MinMaxInfo->MaxHeight += MUI_MAXMAX;
    return 0;
}

static ULONG aagraph_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aagraph_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h, base;
    LONG lo = d->min, hi = d->max;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_erase(&d->aa, obj, l, t, w, h);
    base = t + h - 1;
    aa_rect(&d->aa, rp, l, base, l + w - 1, base, d->aa.tok[SEL_GUI_TOKEN_DIVIDER]);
    if (d->values == NULL || d->count == 0 || h < 2) {
        return 0;
    }
    if (lo == 0 && hi == 0) {
        for (ULONG i = 0; i < d->count; i++) {
            hi = d->values[i] > hi ? d->values[i] : hi;
        }
    }
    if (hi <= lo) {
        return 0;
    }
    for (ULONG i = 0; i < d->count; i++) {
        int x0 = l + (int)(i * (ULONG)w / d->count), x1 = l + (int)((i + 1) * (ULONG)w / d->count) - 2;
        LONG v = d->values[i] < lo ? lo : d->values[i] > hi ? hi : d->values[i];
        int bh = (int)((int64_t)(v - lo) * (h - 1) / (hi - lo));
        if (bh > 0 && x1 >= x0) {
            aa_rect(&d->aa, rp, x0, base - bh, x1, base - 1, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
        }
    }
    return 0;
}

static ULONG aagraph_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aagraph_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    aagraph_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aagraph_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    if (aagraph_apply(INST_DATA(cl, obj), msg->ops_AttrList) && aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aagraph_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aagraph_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case UPA_Graph_Values:
        *msg->opg_Storage = (ULONG)d->values;
        return TRUE;
    case UPA_Graph_Count:
        *msg->opg_Storage = d->count;
        return TRUE;
    case UPA_Graph_Min:
        *msg->opg_Storage = (ULONG)d->min;
        return TRUE;
    case UPA_Graph_Max:
        *msg->opg_Storage = (ULONG)d->max;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aagraph_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aagraph_dispatch(void);
const struct aa_class_desc aagraph_class_desc = {MUIC_Area, sizeof(aagraph_data), aagraph_dispatch, &g_graph_class};
__asm__(".text\n.even\n.globl _aagraph_dispatch\n_aagraph_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aagraph_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aagraph_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aagraph_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aagraph_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aagraph_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aagraph_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aagraph_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aagraph_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aagraph_draw(cl, obj, (struct MUIP_Draw*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewGraph(const struct TagItem* tags) {
    if (g_graph_class == NULL) {
        g_graph_class = AA_CLASS_CREATE(&aagraph_class_desc);
    }
    return g_graph_class != NULL ? NewObjectA(g_graph_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
