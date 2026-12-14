/* UP-Pubscreen, UP-Pubscreenadjust, UP-Pubscreenpanel and UP-Screenmodepanel: the MUI 5 Pubscreen.mui family and
 * Screenmodepanel.mui. The SDK names these classes with no public ids (only MUIA_Pubscreenlist_Selection), so they carry the UP ids
 * UPA_Pubscreen_Name, _Title, _ModeID (shared by Pubscreen and Pubscreenadjust) and _Open. Every child is a UP class opened by name
 * (UP-Field, UP-Button, UP-Text, UP-Pubscreenlist, UP-Scrmodelist), so these libraries link no foreign dispatcher (slim gate R3).
 * shortcut: Pubscreen describes a screen but never opens or closes one, and Screenmodepanel has no MUIM_Panel_Run / OK-Cancel;
 * add them when an app needs a screen manager or a modal requester. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <graphics/displayinfo.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

/* Private method of the four classes: a child changed, read it back into the public ids (which notify). */
#define UPM_Pubscreen_Sync UP_TAG(UP_CLS_PUBSCREEN, 0x11)
/* Private method of Pubscreenpanel: a button was pressed (argument: PUBP_*). */
#define UPM_Pubscreen_Action UP_TAG(UP_CLS_PUBSCREEN, 0x12)
enum { PUBP_REFRESH, PUBP_FRONT, PUBP_DEFAULT, PUBP_COUNT };

typedef struct aapub_data {
    char name[MAXPUBSCREENNAME + 1];
    char title[80];
    char info[64]; /* Screenmodepanel: the text under the list */
    ULONG mode;
    Object *name_obj, *title_obj, *list; /* children; NULL in the Pubscreen data object */
} aapub_data;

static struct MUI_CustomClass *g_pubscreen_class, *g_pubscreenadjust_class, *g_pubscreenpanel_class, *g_screenmodepanel_class;

static void aapub_copy(char* dst, size_t size, const char* src) {
    strncpy(dst, src != NULL ? src : "", size - 1);
    dst[size - 1] = '\0';
}

/* Copies the UPA_Pubscreen_* tags into d; returns TRUE when Name, Title or ModeID differ from what d held. */
static int aapub_tags(aapub_data* d, struct TagItem* tags) {
    struct TagItem* tag;
    struct TagItem* state = tags;
    int changed = 0;
    while ((tag = NextTagItem(&state)) != NULL) {
        const char* s = (const char*)tag->ti_Data;
        switch (tag->ti_Tag) {
        case UPA_Pubscreen_Name:
            changed |= strcmp(d->name, s != NULL ? s : "") != 0;
            aapub_copy(d->name, sizeof d->name, s);
            break;
        case UPA_Pubscreen_Title:
            changed |= strcmp(d->title, s != NULL ? s : "") != 0;
            aapub_copy(d->title, sizeof d->title, s);
            break;
        case UPA_Pubscreen_ModeID:
            changed |= d->mode != tag->ti_Data;
            d->mode = tag->ti_Data;
            break;
        }
    }
    return changed;
}

static ULONG aapub_get(aapub_data* d, struct opGet* msg) {
    ULONG* s = msg->opg_Storage;
    switch (msg->opg_AttrID) {
    case UPA_Pubscreen_Name: *s = (ULONG)(uintptr_t)d->name; return TRUE;
    case UPA_Pubscreen_Title: *s = (ULONG)(uintptr_t)d->title; return TRUE;
    case UPA_Pubscreen_ModeID: *s = d->mode; return TRUE;
    case UPA_Pubscreen_Open: {
        struct Screen* scr = d->name[0] != '\0' ? LockPubScreen((CONST_STRPTR)d->name) : NULL;
        *s = scr != NULL;
        if (scr != NULL) {
            UnlockPubScreen(NULL, scr);
        }
        return TRUE;
    }
    }
    return FALSE;
}

static void aapub_init(aapub_data* d, struct TagItem* tags) {
    d->mode = (ULONG)INVALID_ID;
    aapub_tags(d, tags);
}

/* ---- UP-Pubscreen: a Notify data object describing one public screen ---- */

static ULONG __attribute__((used)) aapubscreen_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        obj = (Object*)DoSuperMethodA(cl, obj, msg);
        if (obj != NULL) {
            aapub_init(INST_DATA(cl, obj), ((struct opSet*)msg)->ops_AttrList);
        }
        return (ULONG)obj;
    case OM_SET:
        aapub_tags(INST_DATA(cl, obj), ((struct opSet*)msg)->ops_AttrList);
        break;
    case OM_GET:
        if (aapub_get(INST_DATA(cl, obj), (struct opGet*)msg)) {
            return TRUE;
        }
        break;
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* Builds the group from def (children first) plus the caller's tags; disposes the children when the group fails. */
static Object* aapub_super_new(struct IClass* cl, Object* obj, struct opSet* msg, struct TagItem* def, int n) {
    struct opSet nm = *msg;
    int i;
    def[n].ti_Tag = TAG_MORE, def[n].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        for (i = 0; i < n; i++) {
            MUI_DisposeObject((Object*)def[i].ti_Data);
        }
    }
    return obj;
}

static Object* aapub_label(const char* s) {
    return MUI_NewObject((char*)MUIC_UP_Text, UPA_Text_Contents, (ULONG)(uintptr_t)s, TAG_DONE);
}

/* ---- UP-Pubscreenadjust: name, title and screen mode of a public screen ---- */

static ULONG aapubadj_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem def[7];
    Object *name, *title, *list;
    aapub_data* d;
    aapub_data init;
    memset(&init, 0, sizeof init);
    aapub_init(&init, msg->ops_AttrList);
    name = MUI_NewObject((char*)MUIC_UP_Field, MUIA_String_Contents, (ULONG)(uintptr_t)init.name, MUIA_String_MaxLen, MAXPUBSCREENNAME + 1,
                         TAG_DONE);
    title = MUI_NewObject((char*)MUIC_UP_Field, MUIA_String_Contents, (ULONG)(uintptr_t)init.title, TAG_DONE);
    list = MUI_NewObject((char*)MUIC_UP_Scrmodelist, UPA_Scrmodelist_ModeID, init.mode, TAG_DONE);
    def[0].ti_Tag = MUIA_Group_Child, def[0].ti_Data = (ULONG)(uintptr_t)aapub_label("Public Name");
    def[1].ti_Tag = MUIA_Group_Child, def[1].ti_Data = (ULONG)(uintptr_t)name;
    def[2].ti_Tag = MUIA_Group_Child, def[2].ti_Data = (ULONG)(uintptr_t)aapub_label("Screen Title");
    def[3].ti_Tag = MUIA_Group_Child, def[3].ti_Data = (ULONG)(uintptr_t)title;
    def[4].ti_Tag = MUIA_Group_Child, def[4].ti_Data = (ULONG)(uintptr_t)aapub_label("Screen Mode");
    def[5].ti_Tag = MUIA_Group_Child, def[5].ti_Data = (ULONG)(uintptr_t)list;
    if (name == NULL || title == NULL || list == NULL || def[0].ti_Data == 0 || def[2].ti_Data == 0 || def[4].ti_Data == 0) {
        int i;
        for (i = 0; i < 6; i++) {
            MUI_DisposeObject((Object*)def[i].ti_Data);
        }
        return 0;
    }
    obj = aapub_super_new(cl, obj, msg, def, 6);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    *d = init;
    d->name_obj = name, d->title_obj = title, d->list = list;
    DoMethod(name, MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, (ULONG)obj, 1, UPM_Pubscreen_Sync);
    DoMethod(title, MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, (ULONG)obj, 1, UPM_Pubscreen_Sync);
    DoMethod(list, MUIM_Notify, MUIA_List_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Pubscreen_Sync);
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aapubscreenadjust_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aapub_data* d;
    switch (msg->MethodID) {
    case OM_NEW:
        return aapubadj_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        d = INST_DATA(cl, obj);
        if (aapub_tags(d, ((struct opSet*)msg)->ops_AttrList)) { /* only on a change, so the children's notifies end here */
            nnset(d->name_obj, MUIA_String_Contents, (ULONG)(uintptr_t)d->name);
            nnset(d->title_obj, MUIA_String_Contents, (ULONG)(uintptr_t)d->title);
            nnset(d->list, UPA_Scrmodelist_ModeID, d->mode);
        }
        break;
    case OM_GET:
        if (aapub_get(INST_DATA(cl, obj), (struct opGet*)msg)) {
            return TRUE;
        }
        break;
    case UPM_Pubscreen_Sync: {
        const char *n = NULL, *t = NULL;
        ULONG m = (ULONG)INVALID_ID;
        d = INST_DATA(cl, obj);
        get(d->name_obj, MUIA_String_Contents, &n);
        get(d->title_obj, MUIA_String_Contents, &t);
        get(d->list, UPA_Scrmodelist_ModeID, &m);
        SetAttrs(obj, UPA_Pubscreen_Name, (ULONG)(uintptr_t)n, UPA_Pubscreen_Title, (ULONG)(uintptr_t)t, UPA_Pubscreen_ModeID, m, TAG_DONE);
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* ---- UP-Pubscreenpanel: the public screen list with Refresh, To Front and Default buttons ---- */

static ULONG aapubpanel_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    static const char* const caps[PUBP_COUNT] = {"Refresh", "To Front", "Default"};
    struct TagItem def[3];
    Object* btn[PUBP_COUNT];
    Object *list, *row;
    aapub_data* d;
    int i;
    list = MUI_NewObject((char*)MUIC_UP_Pubscreenlist, TAG_DONE);
    row = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, TAG_DONE);
    if (list == NULL || row == NULL) {
        MUI_DisposeObject(list);
        MUI_DisposeObject(row);
        return 0;
    }
    for (i = 0; i < PUBP_COUNT; i++) {
        btn[i] = MUI_NewObject((char*)MUIC_UP_Button, UPA_Button_Caption, (ULONG)(uintptr_t)caps[i], TAG_DONE);
        if (btn[i] != NULL) {
            DoMethod(row, OM_ADDMEMBER, (ULONG)btn[i]);
        }
    }
    def[0].ti_Tag = MUIA_Group_Child, def[0].ti_Data = (ULONG)(uintptr_t)list;
    def[1].ti_Tag = MUIA_Group_Child, def[1].ti_Data = (ULONG)(uintptr_t)row;
    obj = aapub_super_new(cl, obj, msg, def, 2);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->list = list;
    for (i = 0; i < PUBP_COUNT; i++) {
        if (btn[i] != NULL) {
            DoMethod(btn[i], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)obj, 2, UPM_Pubscreen_Action, i);
        }
    }
    DoMethod(list, MUIM_Notify, MUIA_List_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Pubscreen_Sync);
    return (ULONG)obj;
}

static void aapubpanel_action(aapub_data* d, ULONG which) {
    STRPTR sel = NULL;
    struct Screen* scr;
    get(d->list, MUIA_Pubscreenlist_Selection, &sel);
    if (which == PUBP_REFRESH) {
        DoMethod(d->list, MUIM_Dirlist_ReRead);
    } else if (sel != NULL && which == PUBP_DEFAULT) {
        SetDefaultPubScreen((CONST_STRPTR)sel);
    } else if (sel != NULL && (scr = LockPubScreen((CONST_STRPTR)sel)) != NULL) {
        ScreenToFront(scr);
        UnlockPubScreen(NULL, scr);
    }
}

static ULONG __attribute__((used)) aapubscreenpanel_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aapub_data* d;
    switch (msg->MethodID) {
    case OM_NEW:
        return aapubpanel_new(cl, obj, (struct opSet*)msg);
    case OM_GET:
        d = INST_DATA(cl, obj);
        if (((struct opGet*)msg)->opg_AttrID == MUIA_Pubscreenlist_Selection || ((struct opGet*)msg)->opg_AttrID == MUIA_List_Active) {
            return DoMethodA(d->list, msg);
        }
        break;
    case UPM_Pubscreen_Action:
        aapubpanel_action(INST_DATA(cl, obj), ((ULONG*)msg)[1]);
        return 0;
    case UPM_Pubscreen_Sync: {
        STRPTR sel = NULL;
        get(((aapub_data*)INST_DATA(cl, obj))->list, MUIA_Pubscreenlist_Selection, &sel);
        SetAttrs(obj, MUIA_Pubscreenlist_Selection, (ULONG)(uintptr_t)sel, TAG_DONE); /* G id set on self only to notify */
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* ---- UP-Screenmodepanel: the screen mode list with the chosen mode's size and depth under it ---- */

/* Appends text, a decimal or 8 hex digits to p; no snprintf, the slim gate keeps vfprintf out of the .mcc files */
static char* aasmp_put(char* p, const char* s) {
    while (*s != 0) {
        *p++ = *s++;
    }
    return p;
}

static char* aasmp_dec(char* p, ULONG v) {
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    while (n > 0) {
        *p++ = t[--n];
    }
    return p;
}

static void aasmp_info(aapub_data* d, ULONG id) {
    struct DimensionInfo dims;
    if (id != (ULONG)INVALID_ID && GetDisplayInfoData(NULL, (UBYTE*)&dims, sizeof dims, DTAG_DIMS, id) > 0) {
        char* p = d->info; /* worst case 5 + 3 + 5 + 2 + 8 + 13 + 8 + 1 = 45 bytes, info holds 64 */
        int i;
        p = aasmp_dec(p, (ULONG)(dims.Nominal.MaxX - dims.Nominal.MinX + 1));
        p = aasmp_put(p, " x ");
        p = aasmp_dec(p, (ULONG)(dims.Nominal.MaxY - dims.Nominal.MinY + 1));
        p = aasmp_put(p, ", ");
        p = aasmp_dec(p, 1UL << (dims.MaxDepth > 24 ? 24 : dims.MaxDepth));
        p = aasmp_put(p, " colours, ID $");
        for (i = 28; i >= 0; i -= 4) {
            *p++ = "0123456789ABCDEF"[(id >> i) & 15];
        }
        *p = 0;
    } else {
        aapub_copy(d->info, sizeof d->info, "No mode chosen");
    }
}

static ULONG aasmp_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem def[3];
    Object *list, *text;
    aapub_data* d;
    ULONG id = GetTagData(UPA_Scrmodelist_ModeID, (ULONG)INVALID_ID, msg->ops_AttrList);
    list = MUI_NewObject((char*)MUIC_UP_Scrmodelist, UPA_Scrmodelist_ModeID, id, TAG_DONE);
    text = MUI_NewObject((char*)MUIC_UP_Text, UPA_Text_Contents, (ULONG)(uintptr_t) "", UPA_Text_Widest,
                         (ULONG)(uintptr_t) "0000 x 0000, 16777216 colours, ID $00000000", TAG_DONE);
    if (list == NULL || text == NULL) {
        MUI_DisposeObject(list);
        MUI_DisposeObject(text);
        return 0;
    }
    def[0].ti_Tag = MUIA_Group_Child, def[0].ti_Data = (ULONG)(uintptr_t)list;
    def[1].ti_Tag = MUIA_Group_Child, def[1].ti_Data = (ULONG)(uintptr_t)text;
    obj = aapub_super_new(cl, obj, msg, def, 2);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->list = list, d->title_obj = text;
    get(list, UPA_Scrmodelist_ModeID, &d->mode);
    aasmp_info(d, d->mode);
    set(text, UPA_Text_Contents, (ULONG)(uintptr_t)d->info);
    DoMethod(list, MUIM_Notify, MUIA_List_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Pubscreen_Sync);
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aascreenmodepanel_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aapub_data* d;
    switch (msg->MethodID) {
    case OM_NEW:
        return aasmp_new(cl, obj, (struct opSet*)msg);
    case OM_SET: {
        struct TagItem* t = FindTagItem(UPA_Scrmodelist_ModeID, ((struct opSet*)msg)->ops_AttrList);
        d = INST_DATA(cl, obj);
        if (t != NULL && t->ti_Data != d->mode) { /* the list's MUIA_List_Active notify brings the new id back through Sync */
            set(d->list, UPA_Scrmodelist_ModeID, t->ti_Data);
        }
        break;
    }
    case OM_GET:
        d = INST_DATA(cl, obj);
        if (((struct opGet*)msg)->opg_AttrID == UPA_Scrmodelist_ModeID) {
            *((struct opGet*)msg)->opg_Storage = d->mode;
            return TRUE;
        }
        break;
    case UPM_Pubscreen_Sync: {
        ULONG id = (ULONG)INVALID_ID;
        d = INST_DATA(cl, obj);
        get(d->list, UPA_Scrmodelist_ModeID, &id);
        if (id != d->mode) {
            d->mode = id;
            aasmp_info(d, id);
            set(d->title_obj, UPA_Text_Contents, (ULONG)(uintptr_t)d->info);
            SetAttrs(obj, UPA_Scrmodelist_ModeID, id, TAG_DONE);
        }
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

extern ULONG aapubscreen_dispatch(void);
extern ULONG aapubscreenadjust_dispatch(void);
extern ULONG aapubscreenpanel_dispatch(void);
extern ULONG aascreenmodepanel_dispatch(void);
const struct aa_class_desc aapubscreen_class_desc = {MUIC_Notify, sizeof(aapub_data), aapubscreen_dispatch, &g_pubscreen_class};
const struct aa_class_desc aapubscreenadjust_class_desc = {MUIC_Group, sizeof(aapub_data), aapubscreenadjust_dispatch, &g_pubscreenadjust_class};
const struct aa_class_desc aapubscreenpanel_class_desc = {MUIC_Group, sizeof(aapub_data), aapubscreenpanel_dispatch, &g_pubscreenpanel_class};
const struct aa_class_desc aascreenmodepanel_class_desc = {MUIC_Group, sizeof(aapub_data), aascreenmodepanel_dispatch, &g_screenmodepanel_class};
__asm__(".section .text._aapubscreen_dispatch,\"ax\"\n.even\n.globl _aapubscreen_dispatch\n_aapubscreen_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aapubscreen_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aapubscreenadjust_dispatch,\"ax\"\n.even\n.globl _aapubscreenadjust_dispatch\n_aapubscreenadjust_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aapubscreenadjust_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aapubscreenpanel_dispatch,\"ax\"\n.even\n.globl _aapubscreenpanel_dispatch\n_aapubscreenpanel_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aapubscreenpanel_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aascreenmodepanel_dispatch,\"ax\"\n.even\n.globl _aascreenmodepanel_dispatch\n_aascreenmodepanel_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aascreenmodepanel_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static Object* aapub_make(struct MUI_CustomClass** slot, const struct aa_class_desc* desc, const struct TagItem* tags) {
    if (*slot == NULL) {
        *slot = AA_CLASS_CREATE(desc);
    }
    return *slot != NULL ? NewObjectA((*slot)->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewPubscreen(const struct TagItem* tags) {
    return aapub_make(&g_pubscreen_class, &aapubscreen_class_desc, tags);
}

Object* UP_NewPubscreenadjust(const struct TagItem* tags) {
    return aapub_make(&g_pubscreenadjust_class, &aapubscreenadjust_class_desc, tags);
}

Object* UP_NewPubscreenpanel(const struct TagItem* tags) {
    return aapub_make(&g_pubscreenpanel_class, &aapubscreenpanel_class_desc, tags);
}

Object* UP_NewScreenmodepanel(const struct TagItem* tags) {
    return aapub_make(&g_screenmodepanel_class, &aascreenmodepanel_class_desc, tags);
}
