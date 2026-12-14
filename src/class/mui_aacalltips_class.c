/* UP-Calltips: Calltips.mcc equivalent (public ids of MUI 5, defined in up.h). A Window subclass with no border, title bar or
 * gadgets that does not take the focus. The caller gives it a MUIA_Window_RootObject as usual and adds it to the application.
 * MUIM_Calltips_SetRectangle (window coordinates of the MUIA_Calltips_Source object's window) places it at MinX + MarginLeft,
 * MinY + MarginTop of that window, which is MUIV_Calltips_Layout_Exact; the other layouts are stored only, as in MUI 5.
 * ParentHide closes the tip without forgetting that the caller wants it open; ParentShow opens it again. ParentSetup, ParentCleanup
 * and ParentWindowArranged re-place it. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

typedef struct aacalltips_data {
    LONG rect[4]; /* MinX, MinY, MaxX, MaxY */
    LONG layout, margin_left, margin_top;
    Object* source;
    BOOL wanted; /* MUIA_Window_Open as the caller set it */
} aacalltips_data;

static struct MUI_CustomClass* g_calltips_class;

static void ct_set_rect(aacalltips_data* d, const LONG* r) {
    if (r != NULL) {
        d->rect[0] = r[0], d->rect[1] = r[1], d->rect[2] = r[2], d->rect[3] = r[3];
    }
}

static void ct_option(aacalltips_data* d, const struct TagItem* ti) {
    switch (ti->ti_Tag) {
    case MUIA_Calltips_Rectangle: ct_set_rect(d, (const LONG*)(uintptr_t)ti->ti_Data); break;
    case MUIA_Calltips_Layout: d->layout = (LONG)ti->ti_Data; break;
    case MUIA_Calltips_Source: d->source = (Object*)(uintptr_t)ti->ti_Data; break;
    case MUIA_Calltips_MarginLeft: d->margin_left = (LONG)ti->ti_Data; break;
    case MUIA_Calltips_MarginTop: d->margin_top = (LONG)ti->ti_Data; break;
    }
}

/* Move the tip over the rectangle of the source window; nothing when the source window is not open. */
static void ct_place(struct IClass* cl, Object* obj, aacalltips_data* d) {
    struct Window* src = NULL;
    struct Window* own = NULL;
    LONG x, y;
    if (d->source == NULL) {
        return;
    }
    GetAttr(MUIA_Window, d->source, (ULONG*)&src);
    if (src == NULL) {
        return;
    }
    x = src->LeftEdge + d->rect[0] + d->margin_left;
    y = src->TopEdge + d->rect[1] + d->margin_top;
    GetAttr(MUIA_Window_Window, obj, (ULONG*)&own);
    if (own != NULL) {
        ChangeWindowBox(own, x, y, own->Width, own->Height); /* absolute: MoveWindow deltas add up when called again before Intuition moved it */
    } else {
        SetSuperAttrs(cl, obj, MUIA_Window_LeftEdge, x, MUIA_Window_TopEdge, y, TAG_DONE);
    }
}

static ULONG ct_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aacalltips_data* d;
    struct TagItem* tags = msg->ops_AttrList;
    struct TagItem t[] = {{MUIA_Window_Borderless, TRUE}, {MUIA_Window_DragBar, FALSE},  {MUIA_Window_DepthGadget, FALSE},
                          {MUIA_Window_CloseGadget, FALSE}, {MUIA_Window_SizeGadget, FALSE}, {MUIA_Window_Activate, FALSE},
                          {TAG_MORE, (ULONG)(uintptr_t)tags}};
    struct TagItem *state = tags, *ti;
    struct opSet nm = *msg;
    nm.ops_AttrList = t;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    while ((ti = NextTagItem(&state)) != NULL) {
        ct_option(d, ti);
    }
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aacalltips_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aacalltips_dispatch(void);
const struct aa_class_desc aacalltips_class_desc = {MUIC_Window, sizeof(aacalltips_data), aacalltips_dispatch, &g_calltips_class};
__asm__(".text\n.even\n.globl _aacalltips_dispatch\n_aacalltips_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aacalltips_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aacalltips_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aacalltips_data* d;
    if (msg->MethodID == OM_NEW) {
        return ct_new(cl, obj, (struct opSet*)msg);
    }
    d = INST_DATA(cl, obj);
    switch (msg->MethodID) {
    case OM_GET: {
        struct opGet* m = (struct opGet*)msg;
        switch (m->opg_AttrID) {
        case MUIA_Calltips_Rectangle: *m->opg_Storage = (ULONG)(uintptr_t)d->rect; return TRUE;
        case MUIA_Calltips_Layout: *m->opg_Storage = (ULONG)d->layout; return TRUE;
        case MUIA_Calltips_Source: *m->opg_Storage = (ULONG)(uintptr_t)d->source; return TRUE;
        case MUIA_Calltips_MarginLeft: *m->opg_Storage = (ULONG)d->margin_left; return TRUE;
        case MUIA_Calltips_MarginTop: *m->opg_Storage = (ULONG)d->margin_top; return TRUE;
        }
        break;
    }
    case OM_SET: {
        struct TagItem *state = ((struct opSet*)msg)->ops_AttrList, *ti;
        while ((ti = NextTagItem(&state)) != NULL) {
            ct_option(d, ti);
            if (ti->ti_Tag == MUIA_Window_Open) {
                d->wanted = ti->ti_Data != 0;
                if (d->wanted) {
                    ct_place(cl, obj, d);
                }
            }
        }
        break;
    }
    case MUIM_Calltips_SetRectangle: {
        struct MUIP_Calltips_SetRectangle* m = (struct MUIP_Calltips_SetRectangle*)msg;
        ct_set_rect(d, &m->MinX);
        ct_place(cl, obj, d);
        return TRUE;
    }
    case MUIM_Calltips_ParentShow:
        if (d->wanted) {
            ct_place(cl, obj, d);
            SetSuperAttrs(cl, obj, MUIA_Window_Open, TRUE, TAG_DONE);
        }
        return TRUE;
    case MUIM_Calltips_ParentHide: SetSuperAttrs(cl, obj, MUIA_Window_Open, FALSE, TAG_DONE); return TRUE;
    case MUIM_Calltips_ParentSetup:
    case MUIM_Calltips_ParentCleanup:
    case MUIM_Calltips_ParentWindowArranged: ct_place(cl, obj, d); return TRUE;
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewCalltips(const struct TagItem* tags) {
    if (g_calltips_class == NULL) {
        g_calltips_class = AA_CLASS_CREATE(&aacalltips_class_desc);
    }
    return g_calltips_class != NULL ? NewObjectA(g_calltips_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

void mui_aacalltips_class_free(void) {
    if (g_calltips_class != NULL) {
        MUI_DeleteCustomClass(g_calltips_class);
        g_calltips_class = NULL;
    }
}
