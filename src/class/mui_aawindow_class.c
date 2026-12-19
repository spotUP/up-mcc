/* UP-Window (MUIC_Window) and UP-Application (MUIC_Application): thin subclasses that only add theme defaults (MUI gap B6).
 * UP-Window gives its root object the theme window background (MUI_TH_WINDOW: SEL_GUI_TOKEN_BACKGROUND) at OM_NEW and when
 * MUIA_Window_RootObject is set. UP-Application does the same for every window it gets (MUIA_Application_Window at OM_NEW,
 * OM_ADDMEMBER later). UPA_Window_Themed / UPA_Application_Themed FALSE turn it off. Every other attribute is MUI's own.
 * A recolour while a window is open comes as UPM_Theme_Face from the UP- objects in it (mui_aa_draw.c ctx_retheme), so a window
 * with no UP- object in it keeps its face until it opens again.
 * shortcut: no check for a background the application gave the root itself;
 * upgrade when an app mixes its own root backgrounds with UP-Window. */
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

#include "map/mui_theme.h"

typedef struct aawindow_data {
    ULONG themed;
    aa_bg bg; /* ledger 1786: the root's MUIA_Background string, per window (UP-Application: per app, for the windows it themes) */
} aawindow_data;

static struct MUI_CustomClass* g_window_class;
static struct MUI_CustomClass* g_application_class;
/* the theme window background on a window's root object. Ledger 1786: the tokens come from the window's own app
 * (mui_theme_obj_tokens): before the window is in an application only the user theme is known, so an UP-Window themes its root
 * again when it opens, when its app's OpenMUI theme is readable. */
static uint32_t aawindow_face(const uint32_t* tok) {
    return tok != NULL ? tok[SEL_GUI_TOKEN_BACKGROUND] : 0; /* MUI_TH_WINDOW's face */
}

static void aawindow_theme_root(Object* root, const uint32_t* tok, aa_bg* bg) {
    if (root != NULL) {
        aa_theme_bg(root, bg, tok, aawindow_face(tok));
    }
}

/* UPM_Theme_Face: bg has moved on, the open window's root follows. A root UP-Panel or UP-Title renews its own face. */
static void aawindow_renew(Object* win, const aa_bg* bg) {
    Object* root = NULL;
    ULONG self = 0;
    GetAttr(MUIA_Window_RootObject, win, (ULONG*)&root);
    if (root != NULL && !(GetAttr(UPA_Panel_Self, root, &self) && (Object*)(uintptr_t)self == root)) {
        aa_bg_set(root, bg);
    }
}

static void aawindow_theme_window(Object* win, aa_bg* bg) {
    Object* root = NULL;
    if (win != NULL) {
        GetAttr(MUIA_Window_RootObject, win, (ULONG*)&root);
        aawindow_theme_root(root, mui_theme_obj_tokens(win), bg);
    }
}

static ULONG aawindow_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aawindow_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->themed = GetTagData(UPA_Window_Themed, TRUE, msg->ops_AttrList);
    if (d->themed) {
        aawindow_theme_window(obj, &d->bg);
    }
    return (ULONG)obj;
}

static ULONG aawindow_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aawindow_data* d = INST_DATA(cl, obj);
    struct TagItem* ti;
    ULONG rc;
    if ((ti = FindTagItem(UPA_Window_Themed, msg->ops_AttrList)) != NULL) {
        d->themed = ti->ti_Data;
    }
    if (d->themed && GetTagData(MUIA_Window_Open, FALSE, msg->ops_AttrList)) {
        aawindow_theme_window(obj, &d->bg); /* in its app now: that app's theme, before the root's setup */
    }
    rc = DoSuperMethodA(cl, obj, (Msg)msg);
    if (d->themed && (ti = FindTagItem(MUIA_Window_RootObject, msg->ops_AttrList)) != NULL) {
        aawindow_theme_root((Object*)ti->ti_Data, mui_theme_obj_tokens(obj), &d->bg);
    }
    return rc;
}

static ULONG aawindow_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    if (msg->opg_AttrID == UPA_Window_Themed) {
        *msg->opg_Storage = ((aawindow_data*)INST_DATA(cl, obj))->themed;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aawindow_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aawindow_dispatch(void);
const struct aa_class_desc aawindow_class_desc = {MUIC_Window, sizeof(aawindow_data), aawindow_dispatch, &g_window_class};
__asm__(".text\n.even\n.globl _aawindow_dispatch\n_aawindow_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aawindow_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aawindow_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aawindow_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aawindow_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aawindow_get(cl, obj, (struct opGet*)msg);
    case UPM_Theme_Face: {
        aawindow_data* d = INST_DATA(cl, obj);
        const uint32_t* tok = mui_theme_obj_tokens(obj);
        if (d->themed && aa_bg_next(&d->bg, tok, aawindow_face(tok))) {
            aawindow_renew(obj, &d->bg);
        }
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaapplication_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aawindow_data* d;
    struct TagItem* ti;
    struct TagItem* state;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->themed = GetTagData(UPA_Application_Themed, TRUE, msg->ops_AttrList);
    state = msg->ops_AttrList;
    while (d->themed && (ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == MUIA_Application_Window) {
            aawindow_theme_window((Object*)ti->ti_Data, &d->bg); /* the windows are in this app now: its theme */
        }
    }
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aaapplication_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaapplication_dispatch(void);
const struct aa_class_desc aaapplication_class_desc = {MUIC_Application, sizeof(aawindow_data), aaapplication_dispatch, &g_application_class};
__asm__(".text\n.even\n.globl _aaapplication_dispatch\n_aaapplication_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaapplication_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaapplication_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aawindow_data* d;
    struct TagItem* ti;
    ULONG rc;
    switch (msg->MethodID) {
    case OM_NEW:
        return aaapplication_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        d = INST_DATA(cl, obj);
        if ((ti = FindTagItem(UPA_Application_Themed, ((struct opSet*)msg)->ops_AttrList)) != NULL) {
            d->themed = ti->ti_Data;
        }
        break;
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == UPA_Application_Themed) {
            *((struct opGet*)msg)->opg_Storage = ((aawindow_data*)INST_DATA(cl, obj))->themed;
            return TRUE;
        }
        break;
    case OM_ADDMEMBER:
        rc = DoSuperMethodA(cl, obj, msg);
        if (((aawindow_data*)INST_DATA(cl, obj))->themed) {
            aawindow_theme_window(((struct opMember*)msg)->opam_Object, &((aawindow_data*)INST_DATA(cl, obj))->bg);
        }
        return rc;
    case UPM_Theme_Face: {
        const uint32_t* tok = mui_theme_obj_tokens(obj);
        d = INST_DATA(cl, obj);
        if (d->themed && aa_bg_next(&d->bg, tok, aawindow_face(tok))) { /* one face for all its windows: renew them together */
            struct List* list = NULL;
            Object *state, *win;
            GetAttr(MUIA_Application_WindowList, obj, (ULONG*)&list);
            state = list != NULL ? (Object*)list->lh_Head : NULL;
            while (state != NULL && (win = NextObject(&state)) != NULL) {
                aawindow_renew(win, &d->bg);
            }
        }
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewWindow(const struct TagItem* tags) {
    if (g_window_class == NULL) {
        g_window_class = AA_CLASS_CREATE(&aawindow_class_desc);
    }
    return g_window_class != NULL ? NewObjectA(g_window_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewApplication(const struct TagItem* tags) {
    if (g_application_class == NULL) {
        g_application_class = AA_CLASS_CREATE(&aaapplication_class_desc);
    }
    return g_application_class != NULL ? NewObjectA(g_application_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
