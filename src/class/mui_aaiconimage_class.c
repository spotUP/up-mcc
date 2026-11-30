/* UP-Iconimage (MUIC_Area): a Workbench icon as an image, the MUI gap B5 Iconimage. UPA_Iconimage_File names the icon (the path
 * without ".info", as GetDiskObject takes it); UPA_Iconimage_DiskObject shows a DiskObject the application owns. The selected
 * image shows while MUIA_Selected is set. icon.library v44+ draws through DrawIconStateA (colour and NewIcons), older ones
 * DrawImage the gadget render. Own library base as mui_aaimage_class.c does for datatypes.library.
 * shortcut: the size is do_Gadget Width/Height, not GetIconRectangleA; upgrade if a v44 icon draws outside that box. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <workbench/icon.h>
#include <workbench/workbench.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#define IconBase up_mcc_iconimage_IconBase /* own base symbol: the library is opened per use, not by libnix */
#include <proto/icon.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

struct Library* IconBase;
static int g_icon_users; /* instances holding the shared base open */

typedef struct aaiconimage_data {
    struct DiskObject* dob;
    ULONG owned; /* dob came from GetDiskObject: FreeDiskObject it */
} aaiconimage_data;

static struct MUI_CustomClass* g_iconimage_class;

static void aaiconimage_drop(aaiconimage_data* d) {
    if (d->dob != NULL && d->owned) {
        FreeDiskObject(d->dob);
    }
    d->dob = NULL, d->owned = 0;
}

/* Applies File / DiskObject; returns whether the icon changed. */
static int aaiconimage_apply(aaiconimage_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    int changed = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == UPA_Iconimage_File) {
            aaiconimage_drop(d);
            if (ti->ti_Data != 0 && IconBase != NULL) {
                d->dob = GetDiskObject((STRPTR)ti->ti_Data), d->owned = d->dob != NULL;
            }
            changed = 1;
        } else if (ti->ti_Tag == UPA_Iconimage_DiskObject) {
            aaiconimage_drop(d);
            d->dob = (struct DiskObject*)ti->ti_Data;
            changed = 1;
        }
    }
    return changed;
}

static ULONG aaiconimage_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aaiconimage_data* d = INST_DATA(cl, obj);
    int w = d->dob != NULL ? d->dob->do_Gadget.Width : 0, h = d->dob != NULL ? d->dob->do_Gadget.Height : 0;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += w;
    msg->MinMaxInfo->DefWidth += w;
    msg->MinMaxInfo->MaxWidth += w;
    msg->MinMaxInfo->MinHeight += h;
    msg->MinMaxInfo->DefHeight += h;
    msg->MinMaxInfo->MaxHeight += h;
    return 0;
}

static ULONG aaiconimage_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aaiconimage_data* d = INST_DATA(cl, obj);
    ULONG sel = 0;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE)) || d->dob == NULL) {
        return 0;
    }
    GetAttr(MUIA_Selected, obj, &sel);
    if (IconBase != NULL && IconBase->lib_Version >= 44) {
        struct TagItem t[3] = {{ICONDRAWA_Frameless, TRUE}, {ICONDRAWA_Borderless, TRUE}, {TAG_DONE, 0}};
        DrawIconStateA(_rp(obj), d->dob, NULL, _mleft(obj), _mtop(obj), sel ? IDS_SELECTED : IDS_NORMAL, t);
    } else {
        struct Image* im = (struct Image*)(sel && d->dob->do_Gadget.SelectRender != NULL ? d->dob->do_Gadget.SelectRender
                                                                                         : d->dob->do_Gadget.GadgetRender);
        if (im != NULL) {
            DrawImage(_rp(obj), im, _mleft(obj), _mtop(obj));
        }
    }
    return 0;
}

static ULONG aaiconimage_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaiconimage_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    if (g_icon_users++ == 0) {
        IconBase = OpenLibrary("icon.library", 36);
    }
    aaiconimage_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaiconimage_dispose(struct IClass* cl, Object* obj, Msg msg) {
    aaiconimage_drop(INST_DATA(cl, obj));
    if (--g_icon_users == 0 && IconBase != NULL) {
        CloseLibrary(IconBase);
        IconBase = NULL;
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaiconimage_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    if (aaiconimage_apply(INST_DATA(cl, obj), msg->ops_AttrList) && (_flags(obj) & MADF_SETUP)) {
        Object* parent = NULL; /* new size: relayout, as mui_aalamp_class.c does */
        GetAttr(MUIA_Parent, obj, (ULONG*)&parent);
        if (parent != NULL && DoMethod(parent, MUIM_Group_InitChange)) {
            DoMethod(parent, MUIM_Group_ExitChange);
        }
    }
    if (FindTagItem(MUIA_Selected, msg->ops_AttrList) != NULL && (_flags(obj) & MADF_SETUP)) {
        ULONG r = DoSuperMethodA(cl, obj, (Msg)msg);
        MUI_Redraw(obj, MADF_DRAWOBJECT);
        return r;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaiconimage_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaiconimage_dispatch(void);
const struct aa_class_desc aaiconimage_class_desc = {MUIC_Area, sizeof(aaiconimage_data), aaiconimage_dispatch, &g_iconimage_class};
__asm__(".text\n.even\n.globl _aaiconimage_dispatch\n_aaiconimage_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaiconimage_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaiconimage_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaiconimage_new(cl, obj, (struct opSet*)msg);
    case OM_DISPOSE:
        return aaiconimage_dispose(cl, obj, msg);
    case OM_SET:
        return aaiconimage_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == UPA_Iconimage_DiskObject) {
            *((struct opGet*)msg)->opg_Storage = (ULONG)((aaiconimage_data*)INST_DATA(cl, obj))->dob;
            return TRUE;
        }
        break;
    case MUIM_AskMinMax:
        return aaiconimage_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aaiconimage_draw(cl, obj, (struct MUIP_Draw*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewIconimage(const struct TagItem* tags) {
    if (g_iconimage_class == NULL) {
        g_iconimage_class = AA_CLASS_CREATE(&aaiconimage_class_desc);
    }
    return g_iconimage_class != NULL ? NewObjectA(g_iconimage_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
