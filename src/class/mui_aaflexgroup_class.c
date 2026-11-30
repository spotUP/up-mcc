/* UP-Flexgroup (MUIC_Group): a flow layout, the MUI gap B5 Flexgroup. Children sit left to right at their default width
 * (clamped to the group) and wrap to a new row when the next one does not fit. UPA_Flexgroup_Spacing is the gap between
 * children and rows (default 4 px). Layout hook pattern of mui_aavirtgroup_class.c.
 * shortcut: MUI asks the minimum height before it knows the width (no height for width), so the minimum and default are one
 * row of everything; a group narrower than its row grows downwards inside the height MUI gives it, clipped. Upgrade with a
 * relayout on width change when an app needs the group to ask for its wrapped height. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

typedef struct aaflexgroup_data {
    ULONG spacing;
} aaflexgroup_data;

static struct MUI_CustomClass* g_flexgroup_class;
static struct Hook g_flex_hook;

static ULONG aaflexgroup_layout(struct Hook* hook, Object* obj, struct MUI_LayoutMsg* lm) {
    aaflexgroup_data* d = INST_DATA((struct IClass*)hook->h_Data, obj);
    int sp = (int)d->spacing;
    APTR state = lm->lm_Children->mlh_Head;
    Object* child;
    switch (lm->lm_Type) {
    case MUILM_MINMAX: {
        int minw = 0, defw = 0, h = 0, n = 0;
        while ((child = NextObject(&state)) != NULL) {
            minw = _minwidth(child) > minw ? _minwidth(child) : minw;
            defw += _defwidth(child) + (n++ > 0 ? sp : 0);
            h = _defheight(child) > h ? _defheight(child) : h;
        }
        lm->lm_MinMax.MinWidth = minw;
        lm->lm_MinMax.MinHeight = h;
        lm->lm_MinMax.DefWidth = defw;
        lm->lm_MinMax.DefHeight = h;
        lm->lm_MinMax.MaxWidth = MUI_MAXMAX;
        lm->lm_MinMax.MaxHeight = MUI_MAXMAX;
        return 0;
    }
    case MUILM_LAYOUT: {
        int W = (int)lm->lm_Layout.Width, x = 0, y = 0, rowh = 0;
        while ((child = NextObject(&state)) != NULL) {
            int w = _defwidth(child) < W ? _defwidth(child) : W, h = _defheight(child);
            w = w < _minwidth(child) ? _minwidth(child) : w;
            if (x > 0 && x + w > W) {
                x = 0, y += rowh + sp, rowh = 0;
            }
            if (!MUI_Layout(child, x, y, w, h, 0)) {
                return FALSE;
            }
            x += w + sp;
            rowh = h > rowh ? h : rowh;
        }
        return TRUE;
    }
    }
    return (ULONG)MUILM_UNKNOWN;
}

static ULONG aaflexgroup_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    APTR clip; /* rows below the given height stay inside the group */
    ULONG r;
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    clip = MUI_AddClipping(muiRenderInfo(obj), _mleft(obj), _mtop(obj), _mwidth(obj), _mheight(obj));
    r = DoSuperMethodA(cl, obj, (Msg)msg);
    MUI_RemoveClipping(muiRenderInfo(obj), clip);
    return r;
}

static ULONG aaflexgroup_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaflexgroup_data* d;
    struct opSet nm;
    struct TagItem def[2];
    if (g_flex_hook.h_Entry == NULL) {
        g_flex_hook.h_Entry = (__typeof__(g_flex_hook.h_Entry))(void (*)(void))HookEntry;
        g_flex_hook.h_SubEntry = (__typeof__(g_flex_hook.h_SubEntry))(void (*)(void))aaflexgroup_layout;
        g_flex_hook.h_Data = cl;
    }
    def[0].ti_Tag = MUIA_Group_LayoutHook, def[0].ti_Data = (ULONG)(uintptr_t)&g_flex_hook;
    def[1].ti_Tag = TAG_MORE, def[1].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->spacing = GetTagData(UPA_Flexgroup_Spacing, 4, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaflexgroup_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaflexgroup_data* d = INST_DATA(cl, obj);
    struct TagItem* ti = FindTagItem(UPA_Flexgroup_Spacing, msg->ops_AttrList);
    if (ti != NULL && ti->ti_Data != d->spacing) {
        d->spacing = ti->ti_Data;
        if (DoMethod(obj, MUIM_Group_InitChange)) { /* the group itself relays its children out */
            DoMethod(obj, MUIM_Group_ExitChange);
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaflexgroup_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaflexgroup_dispatch(void);
const struct aa_class_desc aaflexgroup_class_desc = {MUIC_Group, sizeof(aaflexgroup_data), aaflexgroup_dispatch, &g_flexgroup_class};
__asm__(".text\n.even\n.globl _aaflexgroup_dispatch\n_aaflexgroup_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaflexgroup_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaflexgroup_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaflexgroup_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aaflexgroup_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == UPA_Flexgroup_Spacing) {
            *((struct opGet*)msg)->opg_Storage = ((aaflexgroup_data*)INST_DATA(cl, obj))->spacing;
            return TRUE;
        }
        break;
    case MUIM_Draw:
        return aaflexgroup_draw(cl, obj, (struct MUIP_Draw*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewFlexgroup(const struct TagItem* tags) {
    if (g_flexgroup_class == NULL) {
        g_flexgroup_class = AA_CLASS_CREATE(&aaflexgroup_class_desc);
    }
    return g_flexgroup_class != NULL ? NewObjectA(g_flexgroup_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
