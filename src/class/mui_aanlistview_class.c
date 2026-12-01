/* UP-NListview: NListview.mcc equivalent (public ids of NListview_mcc.h, github.com/amiga-mui/nlist). A Group holding one UP-NList,
 * which already carries its own UP-Scroller: the list given in MUIA_NListview_NList, or one made by name (UP-NList.mcc, opened at
 * runtime, so this library links no NList dispatcher) from the NListview's own tags, as NListview makes its default NList.
 * NList methods, OM_GET/OM_SET of NList attributes and MUIM_Notify on NList attributes sent to the view go to the list, as in
 * NListview.c. Vert_ScrollBar / Horiz_ScrollBar are kept and read back but change nothing (shortcut: the list always shows its one
 * vertical scroller and no horizontal one; upgrade in UP-NList if a caller needs them hidden). */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

#define NLV_TAGBASE 0x9d510000UL /* NList_mcc.h TAGBASE_NList: every NList attribute and method id is TAGBASE + 0x00..0xff */

typedef struct aanlistview_data {
    Object* list;
    LONG vsb, hsb; /* MUIA_NListview_Vert_ScrollBar / Horiz_ScrollBar as set */
} aanlistview_data;

static struct MUI_CustomClass* g_nlistview_class;

/* An NList id the view hands to its list: NList range, not one of the view's own 0x20..0x24. */
static int nlv_for_list(ULONG id) {
    return (id & 0xffffff00UL) == NLV_TAGBASE && !(id >= MUIA_NListview_NList && id <= MUIA_NListview_HSB_Height);
}

static ULONG nlv_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aanlistview_data* d;
    struct TagItem* tags = msg->ops_AttrList;
    Object* list = (Object*)(uintptr_t)GetTagData(MUIA_NListview_NList, 0, tags);
    struct TagItem t[3];
    struct opSet nm;
    if (list == NULL) {
        list = MUI_NewObjectA((char*)MUIC_UP_NList, tags);
    }
    if (list == NULL) {
        return 0;
    }
    t[0].ti_Tag = MUIA_Group_Child, t[0].ti_Data = (ULONG)(uintptr_t)list;
    t[1].ti_Tag = MUIA_Group_Spacing, t[1].ti_Data = 0;
    t[2].ti_Tag = TAG_MORE, t[2].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = t;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm); /* MUI Group disposes the child when the new fails */
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->list = list;
    d->vsb = (LONG)GetTagData(MUIA_NListview_Vert_ScrollBar, MUIV_NListview_VSB_Default, tags);
    d->hsb = (LONG)GetTagData(MUIA_NListview_Horiz_ScrollBar, MUIV_NListview_HSB_Default, tags);
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aanlistview_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aanlistview_dispatch(void);
const struct aa_class_desc aanlistview_class_desc = {MUIC_Group, sizeof(aanlistview_data), aanlistview_dispatch, &g_nlistview_class};
__asm__(".text\n.even\n.globl _aanlistview_dispatch\n_aanlistview_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aanlistview_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aanlistview_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aanlistview_data* d;
    if (msg->MethodID == OM_NEW) {
        return nlv_new(cl, obj, (struct opSet*)msg);
    }
    d = INST_DATA(cl, obj);
    switch (msg->MethodID) {
    case OM_GET: {
        struct opGet* m = (struct opGet*)msg;
        switch (m->opg_AttrID) {
        case MUIA_NListview_NList: *m->opg_Storage = (ULONG)(uintptr_t)d->list; return TRUE;
        case MUIA_NListview_Vert_ScrollBar: *m->opg_Storage = (ULONG)d->vsb; return TRUE;
        case MUIA_NListview_Horiz_ScrollBar: *m->opg_Storage = (ULONG)d->hsb; return TRUE;
        case MUIA_NListview_VSB_Width:
        case MUIA_NListview_HSB_Height: *m->opg_Storage = 0; return TRUE;
        }
        if (nlv_for_list(m->opg_AttrID)) {
            return DoMethodA(d->list, msg);
        }
        break;
    }
    case OM_SET: {
        struct TagItem* tags = ((struct opSet*)msg)->ops_AttrList;
        struct TagItem *state = tags, *ti;
        while ((ti = NextTagItem(&state)) != NULL) {
            if (ti->ti_Tag == MUIA_NListview_Vert_ScrollBar) d->vsb = (LONG)ti->ti_Data;
            else if (ti->ti_Tag == MUIA_NListview_Horiz_ScrollBar) d->hsb = (LONG)ti->ti_Data;
            else if (nlv_for_list(ti->ti_Tag)) SetAttrs(d->list, ti->ti_Tag, ti->ti_Data, TAG_DONE);
        }
        break;
    }
    case MUIM_Notify:
        if (nlv_for_list(((struct MUIP_Notify*)msg)->TrigAttr)) {
            return DoMethodA(d->list, msg);
        }
        break;
    default:
        if (nlv_for_list(msg->MethodID)) {
            return DoMethodA(d->list, msg);
        }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewNListview(const struct TagItem* tags) {
    if (g_nlistview_class == NULL) {
        g_nlistview_class = AA_CLASS_CREATE(&aanlistview_class_desc);
    }
    return g_nlistview_class != NULL ? NewObjectA(g_nlistview_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

void mui_aanlistview_class_free(void) {
    if (g_nlistview_class != NULL) {
        MUI_DeleteCustomClass(g_nlistview_class);
        g_nlistview_class = NULL;
    }
}
