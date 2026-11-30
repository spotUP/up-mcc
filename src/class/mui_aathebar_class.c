/* UP-Thebar: a horizontal Group of UP-Button children built from MUIA_TheBar_Buttons, answering the TheBar.mcc ids an application
 * uses to drive its toolbar: GetObject, DoOnButton, Notify, SetAttr, NoNotifySetAttr, GetAttr, AddButton, Remove and Clear.
 * The button text shows in every view mode: there are no image strips here. A bar or button spacer is a small fixed-width rectangle;
 * an image spacer is skipped. */

#include "mui_aathebar_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

#define AATB_MAX 64 /* shortcut: fixed child cap, a bigger bar's extra entries are dropped; grow to a heap array if one needs more */
#define AATB_SPACER ((ULONG)-2)

typedef struct aatb_data {
    Object* child[AATB_MAX];
    ULONG id[AATB_MAX]; /* AATB_SPACER for a spacer */
    int n;
    ULONG view;
} aatb_data;

static struct MUI_CustomClass* g_thebar_class;

static Object* aatb_button(const struct MUIS_TheBar_Button* b) {
    struct TagItem bt[] = {
        {UPA_Button_Caption, (ULONG)(uintptr_t)(b->text != NULL ? b->text : "")},
        {UPA_Button_Role, (b->flags & MUIV_TheBar_ButtonFlag_Toggle) ? UPV_Button_Role_Toggle : UPV_Button_Role_Normal},
        {MUIA_ShortHelp, (ULONG)(uintptr_t)b->help},
        {MUIA_Disabled, (b->flags & MUIV_TheBar_ButtonFlag_Disabled) ? TRUE : FALSE},
        {MUIA_Selected, (b->flags & MUIV_TheBar_ButtonFlag_Selected) ? TRUE : FALSE},
        {MUIA_ShowMe, (b->flags & (MUIV_TheBar_ButtonFlag_Hide | MUIV_TheBar_ButtonFlag_Sleep)) ? FALSE : TRUE},
        {TAG_DONE, 0}};
    if (b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer) {
        return MUI_NewObject((char*)MUIC_Rectangle, MUIA_InnerLeft, 4, MUIA_InnerRight, 4, MUIA_Weight, 0, TAG_DONE);
    }
    return AA_SIBLING(UP_NewButton, "UP-Button.mcc", bt);
}

/* Adds one entry; live tells whether the group needs InitChange/ExitChange around it. */
static int aatb_add(Object* obj, aatb_data* d, struct MUIS_TheBar_Button* b, int live) {
    Object* o;
    if (d->n >= AATB_MAX || b->img == MUIV_TheBar_ImageSpacer) {
        return 0;
    }
    o = aatb_button(b);
    if (o == NULL) {
        return 0;
    }
    if (live) DoMethod(obj, MUIM_Group_InitChange);
    DoMethod(obj, OM_ADDMEMBER, (ULONG)o);
    if (live) DoMethod(obj, MUIM_Group_ExitChange);
    d->child[d->n] = o;
    d->id[d->n++] = b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer ? AATB_SPACER : b->ID;
    b->obj = o;
    return 1;
}

static void aatb_drop(Object* obj, aatb_data* d, int i) {
    DoMethod(obj, MUIM_Group_InitChange);
    DoMethod(obj, OM_REMMEMBER, (ULONG)d->child[i]);
    DoMethod(obj, MUIM_Group_ExitChange);
    MUI_DisposeObject(d->child[i]);
    memmove(&d->child[i], &d->child[i + 1], (size_t)(d->n - i - 1) * sizeof(Object*));
    memmove(&d->id[i], &d->id[i + 1], (size_t)(d->n - i - 1) * sizeof(ULONG));
    d->n--;
}

static Object* aatb_find(const aatb_data* d, ULONG id) {
    int i;
    for (i = 0; i < d->n; i++) {
        if (d->id[i] == id && id != AATB_SPACER) return d->child[i];
    }
    return NULL;
}

static Tag aatb_attr(Tag a) { /* MUIV_TheBar_Attr_* to the Area attribute it stands for */
    switch (a) {
    case MUIV_TheBar_Attr_Hide:
    case MUIV_TheBar_Attr_Sleep: return MUIA_ShowMe;
    case MUIV_TheBar_Attr_Disabled: return MUIA_Disabled;
    case MUIV_TheBar_Attr_Selected: return MUIA_Selected;
    }
    return 0;
}

static ULONG aatb_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem gt[] = {{MUIA_Group_Horiz, TRUE}, {MUIA_Group_Spacing, 2}, {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    struct opSet sup = *msg;
    struct MUIS_TheBar_Button* b;
    aatb_data* d;
    sup.ops_AttrList = gt;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&sup);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->view = GetTagData(MUIA_TheBar_ViewMode, MUIV_TheBar_ViewMode_TextGfx, msg->ops_AttrList);
    b = (struct MUIS_TheBar_Button*)(uintptr_t)GetTagData(MUIA_TheBar_Buttons, 0, msg->ops_AttrList);
    for (; b != NULL && b->img != MUIV_TheBar_End; b++) aatb_add(obj, d, b, 0);
    return (ULONG)obj;
}

static ULONG aatb_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aatb_data* d;
    Object* o;
    switch (msg->MethodID) {
    case OM_NEW:
        return aatb_new(cl, obj, (struct opSet*)msg);
    case OM_SET: {
        struct TagItem* t = ((struct opSet*)msg)->ops_AttrList;
        d = INST_DATA(cl, obj);
        if ((t = FindTagItem(MUIA_TheBar_ViewMode, t)) != NULL) d->view = t->ti_Data;
        break;
    }
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == MUIA_TheBar_ViewMode) {
            *((struct opGet*)msg)->opg_Storage = ((aatb_data*)INST_DATA(cl, obj))->view;
            return TRUE;
        }
        break;
    case MUIM_TheBar_GetObject:
        return (ULONG)(uintptr_t)aatb_find(INST_DATA(cl, obj), ((struct MUIP_TheBar_GetObject*)msg)->ID);
    case MUIM_TheBar_DoOnButton: { /* the method and its args start at the method field */
        struct MUIP_TheBar_DoOnButton* m = (struct MUIP_TheBar_DoOnButton*)msg;
        o = aatb_find(INST_DATA(cl, obj), m->ID);
        return o != NULL ? DoMethodA(o, (Msg)&m->method) : 0;
    }
    case MUIM_TheBar_Notify: { /* MUIM_Notify attr, value, dest, followParams, args... on the button */
        struct MUIP_TheBar_Notify* m = (struct MUIP_TheBar_Notify*)msg;
        ULONG nm[16], i, k = m->followParams < 10 ? m->followParams : 10;
        o = aatb_find(INST_DATA(cl, obj), m->ID);
        if (o == NULL) return 0;
        nm[0] = MUIM_Notify, nm[1] = m->attr, nm[2] = m->value, nm[3] = (ULONG)(uintptr_t)m->dest, nm[4] = k;
        for (i = 0; i < k; i++) nm[5 + i] = (&m->followParams)[1 + i];
        return DoMethodA(o, (Msg)nm);
    }
    case MUIM_TheBar_SetAttr:
    case MUIM_TheBar_NoNotifySetAttr: {
        struct MUIP_TheBar_SetAttr* m = (struct MUIP_TheBar_SetAttr*)msg;
        Tag a = aatb_attr(m->attr);
        ULONG v = a == MUIA_ShowMe ? !m->value : m->value;
        o = aatb_find(INST_DATA(cl, obj), m->ID);
        if (o == NULL || a == 0) return FALSE;
        SetAttrs(o, MUIA_NoNotify, msg->MethodID == MUIM_TheBar_NoNotifySetAttr, a, v, TAG_DONE);
        return TRUE;
    }
    case MUIM_TheBar_GetAttr: {
        struct MUIP_TheBar_GetAttr* m = (struct MUIP_TheBar_GetAttr*)msg;
        Tag a = aatb_attr(m->attr);
        ULONG v = 0;
        o = aatb_find(INST_DATA(cl, obj), m->ID);
        if (o == NULL || a == 0 || m->storage == NULL) return FALSE;
        GetAttr(a, o, &v);
        *m->storage = a == MUIA_ShowMe ? !v : v;
        return TRUE;
    }
    case MUIM_TheBar_AddButton:
        return (ULONG)aatb_add(obj, INST_DATA(cl, obj), ((struct MUIP_TheBar_AddButton*)msg)->button, 1);
    case MUIM_TheBar_Remove: {
        int i;
        d = INST_DATA(cl, obj);
        for (i = 0; i < d->n; i++) {
            if (d->id[i] == ((struct MUIP_TheBar_Remove*)msg)->ID && d->id[i] != AATB_SPACER) {
                aatb_drop(obj, d, i);
                return TRUE;
            }
        }
        return FALSE;
    }
    case MUIM_TheBar_Clear:
        d = INST_DATA(cl, obj);
        while (d->n > 0) aatb_drop(obj, d, d->n - 1);
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG __attribute__((used)) aathebar_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aatb_dispatch_c(cl, obj, msg);
}

extern ULONG aathebar_dispatch(void);
const struct aa_class_desc aathebar_class_desc = {MUIC_Group, sizeof(aatb_data), aathebar_dispatch, &g_thebar_class};
__asm__(".section .text._aathebar_dispatch,\"ax\"\n.even\n.globl _aathebar_dispatch\n_aathebar_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aathebar_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

Object* UP_NewThebar(const struct TagItem* tags) {
    if (g_thebar_class == NULL) {
        g_thebar_class = AA_CLASS_CREATE(&aathebar_class_desc);
    }
    if (g_thebar_class == NULL) {
        return NULL;
    }
    return NewObjectA(g_thebar_class->mcc_Class, NULL, (struct TagItem*)tags);
}

void mui_aathebar_class_free(void) {
    if (g_thebar_class != NULL) {
        MUI_DeleteCustomClass(g_thebar_class);
        g_thebar_class = NULL;
    }
}
