#ifndef MUI_AA_LIST_H
#define MUI_AA_LIST_H
/* aa_new_list: UP_NewList's list+scroller group for a class file. A .mcc build makes it from the sibling classes by name (UP-List.mcc,
 * UP-Scroller.mcc), as the library links neither; the static build calls UP_NewList. Returns the group; *list_out the list. */
#include "mui_aa_class.h"

#include <clib/alib_protos.h>
#include <proto/muimaster.h>

#include <mcc/up.h>

#ifdef UP_MCC_LIBRARY
static inline Object* aa_new_list(const struct TagItem* tags, Object** list_out) {
    struct TagItem sc[] = {{MUIA_Frame, (ULONG)MUIV_Frame_None}, {TAG_DONE, 0}};
    Object* scroller = AA_SIBLING(UP_NewScroller, "UP-Scroller.mcc", sc);
    struct TagItem lt[] = {{UPA_List_Scroller, (ULONG)(uintptr_t)scroller}, {TAG_MORE, (ULONG)(uintptr_t)tags}};
    Object *list, *group;
    if (scroller == NULL) {
        return NULL;
    }
    list = AA_SIBLING(UP_NewList, "UP-List.mcc", lt);
    if (list == NULL) {
        MUI_DisposeObject(scroller);
        return NULL;
    }
    group = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Spacing, 0, MUIA_Group_HorizSpacing, 0, Child, (ULONG)list, Child, (ULONG)scroller, TAG_DONE);
    if (group == NULL) {
        MUI_DisposeObject(list);
        MUI_DisposeObject(scroller);
        return NULL;
    }
    DoMethod(scroller, MUIM_Notify, UPA_Scroller_First, MUIV_EveryTime, list, 3, MUIM_Set, UPA_List_First, MUIV_TriggerValue);
    *list_out = list;
    return group;
}
#else
#define aa_new_list(tags, list_out) UP_NewList((tags), (list_out))
#endif

#endif
