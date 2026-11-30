/* UP-Register (gap B3): MUIC_Register equivalent. A vertical Group subclass: a UP-Tabs strip built from MUIA_Register_Titles over a
 * UP-Panel that holds a plain page group. The program's children are the pages. A click on a tab sets MUIA_Group_ActivePage on the
 * register (UP-Tabs notifies UPA_Tabs_Active); setting MUIA_Group_ActivePage switches the page and lights the tab. The register's own
 * MUIA_Group_ActivePage notifies with the resolved page number (MUIV_Group_ActivePage_Next and the like are resolved first).
 * Not supported: MUIA_Register_Columns (tabs in several rows). No hardcoded colour: the strip and the panel draw from the theme. */
#include "mui_aaregister_class.h"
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

#include "map/mui_theme.h"
#include "mui_aatabs_class.h"

extern struct Library* MUIMasterBase;

typedef struct aaregister_data {
    Object *strip, *page;
    char** titles;
    ULONG frame;
} aaregister_data;

static struct MUI_CustomClass* g_class;

/* Tags the register handles itself; the rest go to the Group super. */
static int aaregister_own_tag(Tag t) {
    return t == MUIA_Group_Child || t == MUIA_Group_PageMode || t == MUIA_Group_ActivePage || t == MUIA_Group_Horiz || t == MUIA_Register_Titles ||
           t == MUIA_Register_Frame;
}

static ULONG aaregister_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem *tag, *state = msg->ops_AttrList, *copy, *t;
    struct opSet ns = *msg;
    Object *page, *strip, *panel;
    aaregister_data* d;
    char** titles = (char**)GetTagData(MUIA_Register_Titles, 0, msg->ops_AttrList);
    ULONG frame = GetTagData(MUIA_Register_Frame, FALSE, msg->ops_AttrList), cur = 0;
    int count = 0;
    if (titles == NULL || titles[0] == NULL) {
        return 0;
    }
    while (NextTagItem(&state) != NULL) {
        count++;
    }
    copy = (struct TagItem*)AllocVec((ULONG)(count + 6) * sizeof(struct TagItem), MEMF_ANY);
    page = MUI_NewObject((char*)MUIC_Group, MUIA_Group_PageMode, (ULONG)TRUE, MUIA_FillArea, (ULONG)FALSE, TAG_DONE);
    if (copy == NULL || page == NULL) {
        if (page != NULL) {
            MUI_DisposeObject(page);
        }
        if (copy != NULL) {
            FreeVec(copy);
        }
        return 0;
    }
    state = msg->ops_AttrList;
    while ((tag = NextTagItem(&state)) != NULL) {
        if (tag->ti_Tag == MUIA_Group_Child && tag->ti_Data != 0) {
            DoMethod(page, OM_ADDMEMBER, tag->ti_Data);
        }
    }
    SetAttrs(page, MUIA_Group_ActivePage, GetTagData(MUIA_Group_ActivePage, 0, msg->ops_AttrList), TAG_DONE);
    GetAttr(MUIA_Group_ActivePage, page, &cur);
    {
        struct TagItem st[] = {{UPA_Tabs_Captions, (ULONG)(uintptr_t)titles}, {UPA_Tabs_Active, cur}, {TAG_DONE, 0}};
        struct TagItem pt[] = {{UPA_Panel_Tokens, (ULONG)(uintptr_t)mui_theme_tokens()},
                               {UPA_Panel_Role, frame ? UPV_Panel_Role_Panel : UPV_Panel_Role_Surface}, {TAG_DONE, 0}};
        strip = AA_SIBLING(UP_NewTabs, "UP-Tabs.mcc", st);
        panel = AA_SIBLING(UP_NewPanel, "UP-Panel.mcc", pt);
    }
    if (strip == NULL || panel == NULL) {
        if (strip != NULL) {
            MUI_DisposeObject(strip);
        }
        if (panel != NULL) {
            MUI_DisposeObject(panel);
        }
        MUI_DisposeObject(page); /* the pages with it, as a failed Group disposes its children */
        FreeVec(copy);
        return 0;
    }
    DoMethod(panel, OM_ADDMEMBER, (ULONG)(uintptr_t)page); /* UP-Panel forwards to its inner group */
    t = copy;
    t->ti_Tag = MUIA_Group_Horiz, (t++)->ti_Data = (ULONG)FALSE;
    t->ti_Tag = MUIA_Group_Spacing, (t++)->ti_Data = 0;
    t->ti_Tag = MUIA_Group_Child, (t++)->ti_Data = (ULONG)(uintptr_t)strip;
    t->ti_Tag = MUIA_Group_Child, (t++)->ti_Data = (ULONG)(uintptr_t)panel;
    state = msg->ops_AttrList;
    while ((tag = NextTagItem(&state)) != NULL) {
        if (!aaregister_own_tag(tag->ti_Tag)) {
            *t++ = *tag;
        }
    }
    t->ti_Tag = TAG_DONE;
    ns.ops_AttrList = copy;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&ns); /* on failure the Group super disposes strip and panel, the pages with them */
    FreeVec(copy);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->strip = strip, d->page = page, d->titles = titles, d->frame = frame ? TRUE : FALSE;
    DoMethod(strip, MUIM_Notify, UPA_Tabs_Active, MUIV_EveryTime, (ULONG)(uintptr_t)obj, 3, MUIM_Set, MUIA_Group_ActivePage, MUIV_TriggerValue);
    return (ULONG)obj;
}

/* The page group resolves the MUIV_ values; the strip follows only when its tab differs, which ends the strip -> register notify loop. */
static ULONG aaregister_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaregister_data* d = INST_DATA(cl, obj);
    struct TagItem* ap = FindTagItem(MUIA_Group_ActivePage, msg->ops_AttrList);
    if (ap != NULL && d->page != NULL) {
        ULONG cur = 0, tab = 0;
        SetAttrs(d->page, MUIA_Group_ActivePage, ap->ti_Data, TAG_DONE);
        GetAttr(MUIA_Group_ActivePage, d->page, &cur);
        GetAttr(UPA_Tabs_Active, d->strip, &tab);
        if (tab != cur) {
            SetAttrs(d->strip, UPA_Tabs_Active, cur, TAG_DONE);
        }
        ap->ti_Data = cur; /* the super's notify reports the page shown, not MUIV_Group_ActivePage_Next */
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aaregister_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aaregister_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Group_ActivePage:
        return d->page != NULL ? DoMethodA(d->page, (Msg)msg) : 0;
    case MUIA_Register_Titles:
        *msg->opg_Storage = (ULONG)(uintptr_t)d->titles;
        return TRUE;
    case MUIA_Register_Frame:
        *msg->opg_Storage = d->frame;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaregister_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaregister_dispatch(void);
const struct aa_class_desc aaregister_class_desc = {MUIC_Group, sizeof(aaregister_data), aaregister_dispatch, &g_class};
__asm__(".text\n.even\n.globl _aaregister_dispatch\n_aaregister_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaregister_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaregister_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaregister_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aaregister_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aaregister_get(cl, obj, (struct opGet*)msg);
    case OM_ADDMEMBER: /* a page added later; sorting and moving the pages stay with the page group too */
    case OM_REMMEMBER:
    case MUIM_Group_Sort:
    case MUIM_Group_MoveMember: {
        aaregister_data* d = INST_DATA(cl, obj);
        if (d->page != NULL) {
            return DoMethodA(d->page, msg);
        }
        break;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* Tags: MUIA_Register_Titles (required), MUIA_Register_Frame, MUIA_Group_ActivePage, MUIA_Group_Child (the pages). */
Object* UP_NewRegister(const struct TagItem* tags) {
    if (g_class == NULL) {
        g_class = AA_CLASS_CREATE(&aaregister_class_desc);
    }
    if (g_class == NULL) {
        return NULL;
    }
    return NewObjectA(g_class->mcc_Class, NULL, (struct TagItem*)tags);
}

void mui_aaregister_class_free(void) {
    if (g_class != NULL) {
        MUI_DeleteCustomClass(g_class);
        g_class = NULL;
    }
}
