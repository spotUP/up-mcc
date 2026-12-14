/* UP-Imagebrowser: Imagebrowser.mui equivalent. The MUI 5 SDK gives only the class name, so it answers public ids of the classes
 * it is built from: a UP-Dirlist of image files (MUIA_Dirlist_Directory, default "MUI:Images"; MUIA_Dirlist_AcceptPattern passes
 * through) beside a UP-Imagedisplay preview. Selecting a file shows it and sets MUIA_Imagedisplay_Spec to "5:<path>", which
 * notifies; get it for the chosen image. Group-with-children pattern of mui_aanlistview_class.c. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#define UPM_Imagebrowser_Pick UP_TAG(UP_CLS_DIRLIST, 0xF0) /* method: the list's active entry changed. Internal */
#define AAIB_SPEC_MAX 260

typedef struct aaib_data {
    Object* list;
    Object* view;
    char spec[AAIB_SPEC_MAX]; /* "5:<path>", empty before the first pick */
} aaib_data;

static struct MUI_CustomClass* g_imagebrowser_class;

static ULONG aaib_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaib_data* d;
    struct TagItem* tags = msg->ops_AttrList;
    struct TagItem lt[3], t[5];
    struct opSet nm;
    Object *list, *view;
    lt[0].ti_Tag = MUIA_Dirlist_Directory, lt[0].ti_Data = GetTagData(MUIA_Dirlist_Directory, (ULONG)(uintptr_t) "MUI:Images", tags);
    lt[1].ti_Tag = MUIA_Dirlist_AcceptPattern, lt[1].ti_Data = GetTagData(MUIA_Dirlist_AcceptPattern, 0, tags);
    lt[2].ti_Tag = TAG_DONE, lt[2].ti_Data = 0;
    if (lt[1].ti_Data == 0) lt[1].ti_Tag = TAG_IGNORE;
    list = MUI_NewObjectA((char*)MUIC_UP_Dirlist, lt);
    view = MUI_NewObject((char*)MUIC_UP_Imagedisplay, MUIA_Frame, (ULONG)MUIV_Frame_ImageButton, TAG_DONE);
    if (list == NULL || view == NULL) {
        if (list != NULL) MUI_DisposeObject(list);
        if (view != NULL) MUI_DisposeObject(view);
        return 0;
    }
    t[0].ti_Tag = MUIA_Group_Horiz, t[0].ti_Data = TRUE;
    t[1].ti_Tag = MUIA_Group_Child, t[1].ti_Data = (ULONG)(uintptr_t)list;
    t[2].ti_Tag = MUIA_Group_Child, t[2].ti_Data = (ULONG)(uintptr_t)view;
    t[3].ti_Tag = TAG_MORE, t[3].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = t;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm); /* MUI Group disposes the children when the new fails */
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->list = list, d->view = view;
    DoMethod(list, MUIM_Notify, MUIA_List_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imagebrowser_Pick);
    return (ULONG)obj;
}

/* shortcut: a picked drawer is previewed as a file and shows nothing; upgrade to enter drawers on double-click if apps need it. */
static ULONG aaib_pick(struct IClass* cl, Object* obj) {
    aaib_data* d = INST_DATA(cl, obj);
    ULONG path = 0;
    size_t n;
    GetAttr(MUIA_Dirlist_Path, d->list, &path);
    if (path == 0) {
        return 0;
    }
    n = strlen((const char*)path);
    if (n + 3 > sizeof d->spec) {
        return 0;
    }
    d->spec[0] = '5', d->spec[1] = ':';
    memcpy(d->spec + 2, (const char*)path, n + 1);
    set(d->view, MUIA_Imagedisplay_Spec, (ULONG)(uintptr_t)d->spec);
    SetSuperAttrs(cl, obj, MUIA_Imagedisplay_Spec, (ULONG)(uintptr_t)d->spec, TAG_DONE); /* notify */
    return 0;
}

static ULONG __attribute__((used)) aaib_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaimagebrowser_dispatch(void);
const struct aa_class_desc aaimagebrowser_class_desc = {MUIC_Group, sizeof(aaib_data), aaimagebrowser_dispatch, &g_imagebrowser_class};
__asm__(".text\n.even\n.globl _aaimagebrowser_dispatch\n_aaimagebrowser_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaib_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaib_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aaib_data* d;
    switch (msg->MethodID) {
    case OM_NEW:
        return aaib_new(cl, obj, (struct opSet*)msg);
    case OM_SET: {
        struct TagItem* ti = FindTagItem(MUIA_Dirlist_Directory, ((struct opSet*)msg)->ops_AttrList);
        d = INST_DATA(cl, obj);
        if (ti != NULL) {
            set(d->list, MUIA_Dirlist_Directory, ti->ti_Data);
        }
        return DoSuperMethodA(cl, obj, msg);
    }
    case OM_GET: {
        struct opGet* g = (struct opGet*)msg;
        d = INST_DATA(cl, obj);
        if (g->opg_AttrID == MUIA_Imagedisplay_Spec) {
            *g->opg_Storage = d->spec[0] != 0 ? (ULONG)(uintptr_t)d->spec : 0;
            return TRUE;
        }
        if (g->opg_AttrID == MUIA_Dirlist_Directory || g->opg_AttrID == MUIA_Dirlist_Path) {
            return DoMethodA(d->list, msg);
        }
        break;
    }
    case UPM_Imagebrowser_Pick:
        return aaib_pick(cl, obj);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewImagebrowser(const struct TagItem* tags) {
    if (g_imagebrowser_class == NULL) {
        g_imagebrowser_class = AA_CLASS_CREATE(&aaimagebrowser_class_desc);
    }
    return g_imagebrowser_class != NULL ? NewObjectA(g_imagebrowser_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
