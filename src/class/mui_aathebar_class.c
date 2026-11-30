/* UP-Thebar: a horizontal Group of UP-Button children built from MUIA_TheBar_Buttons, answering the TheBar.mcc ids an application
 * uses to drive its toolbar: GetObject, DoOnButton, Notify, SetAttr, NoNotifySetAttr, GetAttr, AddButton, Remove, Clear and Sort.
 * Images come from MUIA_TheBar_Pics (one file per image index, PicsDrawer in front) through an UP-Dtpic sibling, shown in the Gfx and
 * TextGfx view modes with the label placed by MUIA_TheBar_LabelPos. MUIA_TheBar_DragBar puts a grip bar first. A button's exclude
 * mask deselects the buttons whose ID bit it holds when the button turns selected. A bar or button spacer is a small fixed-width
 * rectangle; an image spacer is skipped. */

#include "mui_aathebar_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

#define AATB_SPACER ((ULONG)-2)
#define AATB_Pick UP_TAG(UP_CLS_THEBAR, 0x01) /* private: button ID turned selected, apply its exclude mask */

typedef struct aatb_ent {
    Object* o;   /* the group member: the button, or the image+label group around it */
    Object* btn; /* what GetObject returns and the attribute methods act on */
    ULONG id;    /* AATB_SPACER for a spacer */
    ULONG excl;
    STRPTR path; /* owned picture path, the Dtpic keeps the pointer */
} aatb_ent;

typedef struct aatb_data {
    aatb_ent* e;
    LONG n, cap;
    ULONG view, labelpos;
    STRPTR* pics;
    STRPTR drawer;
    Object* drag;
} aatb_data;

static struct MUI_CustomClass* g_thebar_class;

static STRPTR aatb_path(const aatb_data* d, ULONG img) {
    STRPTR name = d->pics[img], p;
    size_t a = d->drawer != NULL ? strlen((const char*)d->drawer) : 0, b = strlen((const char*)name);
    if ((p = AllocVec((ULONG)(a + b + 2), MEMF_ANY)) == NULL) return NULL;
    if (a > 0) memcpy(p, d->drawer, a);
    if (a > 0 && p[a - 1] != ':' && p[a - 1] != '/') p[a++] = '/'; /* AddPart rules without needing DOSBase here */
    memcpy(p + a, name, b + 1);
    return p;
}

static Object* aatb_button(const aatb_data* d, const struct MUIS_TheBar_Button* b, aatb_ent* e) {
    int gfx = d->view != MUIV_TheBar_ViewMode_Text && d->pics != NULL && b->img < 0x10000;
    ULONG i;
    struct TagItem bt[] = {
        {UPA_Button_Caption, (ULONG)(uintptr_t)(b->text != NULL && d->view != MUIV_TheBar_ViewMode_Gfx ? b->text : "")},
        {UPA_Button_Role, (b->flags & MUIV_TheBar_ButtonFlag_Toggle) ? UPV_Button_Role_Toggle : UPV_Button_Role_Normal},
        {MUIA_ShortHelp, (ULONG)(uintptr_t)b->help},
        {MUIA_Disabled, (b->flags & MUIV_TheBar_ButtonFlag_Disabled) ? TRUE : FALSE},
        {MUIA_Selected, (b->flags & MUIV_TheBar_ButtonFlag_Selected) ? TRUE : FALSE},
        {MUIA_ShowMe, (b->flags & (MUIV_TheBar_ButtonFlag_Hide | MUIV_TheBar_ButtonFlag_Sleep)) ? FALSE : TRUE},
        {TAG_DONE, 0}};
    struct TagItem it[] = {{MUIA_Dtpic_Name, 0}, {TAG_DONE, 0}};
    Object* img;
    if (b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer) {
        return e->btn = MUI_NewObject((char*)MUIC_Rectangle, MUIA_InnerLeft, 4, MUIA_InnerRight, 4, MUIA_Weight, 0, TAG_DONE);
    }
    if ((e->btn = AA_SIBLING(UP_NewButton, "UP-Button.mcc", bt)) == NULL) return NULL;
    if (gfx) { /* Pics is NULL-ended: reject an index past its end */
        for (i = 0; i < b->img && d->pics[i] != NULL; i++) {
        }
        gfx = d->pics[i] != NULL && (e->path = aatb_path(d, b->img)) != NULL;
    }
    if (!gfx) return e->btn;
    it[0].ti_Data = (ULONG)(uintptr_t)e->path;
    if ((img = AA_SIBLING(UP_NewDtpic, "UP-Image.mcc", it)) == NULL) return e->btn;
    /* shortcut: the image sits beside the button, not inside it, so a click on the image does not press it */
    if (d->labelpos == MUIV_TheBar_LabelPos_Top || d->labelpos == MUIV_TheBar_LabelPos_Left) {
        Object* t = img;
        img = e->btn, e->btn = t;
    }
    e->o = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, d->labelpos >= MUIV_TheBar_LabelPos_Right, MUIA_Group_Spacing, 1,
                         MUIA_Group_Child, (ULONG)e->btn, MUIA_Group_Child, (ULONG)img, TAG_DONE);
    if (d->labelpos == MUIV_TheBar_LabelPos_Top || d->labelpos == MUIV_TheBar_LabelPos_Left) e->btn = img;
    return e->o;
}

/* Adds one entry; live tells whether the group needs InitChange/ExitChange around it. */
static int aatb_add(Object* obj, aatb_data* d, struct MUIS_TheBar_Button* b, int live) {
    aatb_ent e = {0};
    Object* o;
    if (b->img == MUIV_TheBar_ImageSpacer || !aa_grow((void**)&d->e, &d->cap, d->n + 1, sizeof(aatb_ent))) {
        return 0;
    }
    if ((o = aatb_button(d, b, &e)) == NULL) {
        if (e.path != NULL) FreeVec(e.path);
        return 0;
    }
    e.o = o;
    e.id = b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer ? AATB_SPACER : b->ID;
    e.excl = b->exclude;
    if (live) DoMethod(obj, MUIM_Group_InitChange);
    DoMethod(obj, OM_ADDMEMBER, (ULONG)o);
    if (live) DoMethod(obj, MUIM_Group_ExitChange);
    if (e.excl != 0 && e.id != AATB_SPACER) {
        DoMethod(e.btn, MUIM_Notify, MUIA_Selected, TRUE, (ULONG)obj, 2, AATB_Pick, e.id);
    }
    d->e[d->n++] = e;
    b->obj = e.btn;
    return 1;
}

static void aatb_drop(Object* obj, aatb_data* d, LONG i) {
    DoMethod(obj, MUIM_Group_InitChange);
    DoMethod(obj, OM_REMMEMBER, (ULONG)d->e[i].o);
    DoMethod(obj, MUIM_Group_ExitChange);
    MUI_DisposeObject(d->e[i].o);
    if (d->e[i].path != NULL) FreeVec(d->e[i].path);
    memmove(&d->e[i], &d->e[i + 1], (size_t)(d->n - i - 1) * sizeof(aatb_ent));
    d->n--;
}

static LONG aatb_index(const aatb_data* d, ULONG id) {
    LONG i;
    for (i = 0; i < d->n; i++) {
        if (d->e[i].id == id && id != AATB_SPACER) return i;
    }
    return -1;
}

static Object* aatb_find(const aatb_data* d, ULONG id) {
    LONG i = aatb_index(d, id);
    return i >= 0 ? d->e[i].btn : NULL;
}

/* Exclude: bit n of the mask names the button whose ID is n (TheBar.mcc semantics, ID < 32 only). */
static void aatb_pick(aatb_data* d, ULONG id) {
    LONG i = aatb_index(d, id), k;
    ULONG m = i >= 0 ? d->e[i].excl : 0;
    for (k = 0; m != 0 && k < d->n; k++) {
        if (k != i && d->e[k].id < 32 && (m & (1UL << d->e[k].id))) SetAttrs(d->e[k].btn, MUIA_NoNotify, TRUE, MUIA_Selected, FALSE, TAG_DONE);
    }
}

/* MUIM_TheBar_Sort: obj[] lists button IDs ending in -1; listed ones go first in that order, the rest keep their order after them. */
static ULONG aatb_sort(Object* obj, aatb_data* d, const LONG* ids) {
    aatb_ent* t;
    ULONG* sm;
    LONG i, k = 0, j;
    if (d->n == 0) return TRUE;
    t = AllocVec((ULONG)d->n * sizeof(aatb_ent), MEMF_ANY);
    sm = AllocVec((ULONG)(d->n + 3) * sizeof(ULONG), MEMF_ANY);
    if (t == NULL || sm == NULL) {
        if (t != NULL) FreeVec(t);
        if (sm != NULL) FreeVec(sm);
        return FALSE;
    }
    for (; *ids != -1; ids++) {
        if ((j = aatb_index(d, (ULONG)*ids)) >= 0 && d->e[j].o != NULL) t[k++] = d->e[j], d->e[j].o = NULL;
    }
    for (i = 0; i < d->n; i++) {
        if (d->e[i].o != NULL) t[k++] = d->e[i];
    }
    memcpy(d->e, t, (size_t)d->n * sizeof(aatb_ent));
    FreeVec(t);
    j = 0;
    sm[j++] = MUIM_Group_Sort;
    if (d->drag != NULL) sm[j++] = (ULONG)d->drag;
    for (i = 0; i < d->n; i++) sm[j++] = (ULONG)d->e[i].o;
    sm[j] = 0;
    DoMethod(obj, MUIM_Group_InitChange);
    DoMethodA(obj, (Msg)sm);
    DoMethod(obj, MUIM_Group_ExitChange);
    FreeVec(sm);
    return TRUE;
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
    d->labelpos = GetTagData(MUIA_TheBar_LabelPos, MUIV_TheBar_LabelPos_Bottom, msg->ops_AttrList);
    d->pics = (STRPTR*)(uintptr_t)GetTagData(MUIA_TheBar_Pics, 0, msg->ops_AttrList);
    d->drawer = (STRPTR)(uintptr_t)GetTagData(MUIA_TheBar_PicsDrawer, 0, msg->ops_AttrList);
    if (GetTagData(MUIA_TheBar_DragBar, FALSE, msg->ops_AttrList)) {
        d->drag = MUI_NewObject((char*)MUIC_Rectangle, MUIA_Rectangle_VBar, TRUE, MUIA_FixWidth, 6, MUIA_Weight, 0, TAG_DONE);
        if (d->drag != NULL) DoMethod(obj, OM_ADDMEMBER, (ULONG)d->drag);
    }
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
    case OM_GET: {
        struct opGet* g = (struct opGet*)msg;
        d = INST_DATA(cl, obj);
        if (g->opg_AttrID == MUIA_TheBar_ViewMode) return *g->opg_Storage = d->view, TRUE;
        if (g->opg_AttrID == MUIA_TheBar_LabelPos) return *g->opg_Storage = d->labelpos, TRUE;
        if (g->opg_AttrID == MUIA_TheBar_DragBar) return *g->opg_Storage = d->drag != NULL, TRUE;
        break;
    }
    case OM_DISPOSE: { /* the group disposes the children; only the side buffers are ours */
        LONG i;
        d = INST_DATA(cl, obj);
        for (i = 0; i < d->n; i++) {
            if (d->e[i].path != NULL) FreeVec(d->e[i].path);
        }
        if (d->e != NULL) FreeVec(d->e);
        break;
    }
    case AATB_Pick:
        aatb_pick(INST_DATA(cl, obj), ((ULONG*)msg)[1]);
        return 0;
    case MUIM_TheBar_Sort:
        return aatb_sort(obj, INST_DATA(cl, obj), ((struct MUIP_TheBar_Sort*)msg)->obj);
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
        LONG i;
        d = INST_DATA(cl, obj);
        if ((i = aatb_index(d, ((struct MUIP_TheBar_Remove*)msg)->ID)) < 0) return FALSE;
        aatb_drop(obj, d, i);
        return TRUE;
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
