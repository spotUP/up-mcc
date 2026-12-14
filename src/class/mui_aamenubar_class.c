/* UP-Menubar: Menubar.mui equivalent (the public header gives only the class name). A horizontal MUIC_Group inside a window that
 * holds UP-Menu titles left-aligned by a filler, the in-window form of UP-Menustrip's screen bar (same row + filler layout). Menus
 * come as MUIA_Family_Child at creation and through MUIM_Family_AddTail / AddHead / Insert / Remove later; each menu opens its own
 * popup and notifies UPA_Menu_Chosen. shortcut: AddHead and Insert append like AddTail; order them if an app relies on it. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

typedef struct aamenubar_data {
    Object* row; /* the menus, HorizWeight 0 so the filler takes the rest */
} aamenubar_data;

static struct MUI_CustomClass* g_menubar_class;

static ULONG aamenubar_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem* tags = msg->ops_AttrList;
    struct TagItem* tstate = tags;
    struct TagItem* ti;
    Object* row = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_HorizWeight, 0UL, TAG_DONE);
    Object* fill = MUI_NewObject((char*)MUIC_Rectangle, TAG_DONE);
    struct TagItem def[5];
    struct opSet nm;
    aamenubar_data* d;
    if (row == NULL || fill == NULL) {
        MUI_DisposeObject(row);
        MUI_DisposeObject(fill);
        return 0;
    }
    def[0].ti_Tag = MUIA_Group_Horiz, def[0].ti_Data = TRUE;
    def[1].ti_Tag = MUIA_Group_Spacing, def[1].ti_Data = 0;
    def[2].ti_Tag = MUIA_Group_Child, def[2].ti_Data = (ULONG)(uintptr_t)row;
    def[3].ti_Tag = MUIA_Group_Child, def[3].ti_Data = (ULONG)(uintptr_t)fill;
    def[4].ti_Tag = TAG_MORE, def[4].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0; /* the group disposed its children */
    }
    d = INST_DATA(cl, obj);
    d->row = row;
    while ((ti = NextTagItem(&tstate)) != NULL) {
        if (ti->ti_Tag == MUIA_Family_Child && ti->ti_Data != 0) {
            DoMethod(row, OM_ADDMEMBER, ti->ti_Data);
        }
    }
    return (ULONG)obj;
}

/* MUIM_Family_AddHead / AddTail / Insert / Remove: m[1] the menu. */
static ULONG aamenubar_family(aamenubar_data* d, const ULONG* m) {
    if (m[1] == 0) {
        return 0;
    }
    DoMethod(d->row, MUIM_Group_InitChange);
    DoMethod(d->row, m[0] == MUIM_Family_Remove ? OM_REMMEMBER : OM_ADDMEMBER, m[1]);
    DoMethod(d->row, MUIM_Group_ExitChange);
    return TRUE;
}

static ULONG __attribute__((used)) aamenubar_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aamenubar_dispatch(void);
const struct aa_class_desc aamenubar_class_desc = {MUIC_Group, sizeof(aamenubar_data), aamenubar_dispatch, &g_menubar_class};
__asm__(".text\n.even\n.globl _aamenubar_dispatch\n_aamenubar_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aamenubar_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aamenubar_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aamenubar_new(cl, obj, (struct opSet*)msg);
    case MUIM_Family_AddHead:
    case MUIM_Family_AddTail:
    case MUIM_Family_Insert:
    case MUIM_Family_Remove:
        return aamenubar_family(INST_DATA(cl, obj), (const ULONG*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewMenubar(const struct TagItem* tags) {
    if (g_menubar_class == NULL) {
        g_menubar_class = AA_CLASS_CREATE(&aamenubar_class_desc);
    }
    return g_menubar_class != NULL ? NewObjectA(g_menubar_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
