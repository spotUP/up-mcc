/* UP-Aboutbox: Aboutbox.mcc equivalent (public ids of the MUI 5 SDK Aboutbox_mcc.h). A MUIC_Window subclass whose root group is made
 * of UP classes opened by name (UP-Image, UP-Text, UP-Button), so this library carries no foreign dispatcher (slim gate R3). The
 * application's Title, Version, Copyright, Author and Description are read from MUIA_ApplicationObject each time the window opens,
 * as MUI 4 does; MUIA_Aboutbox_Credits (one UP-Text per line) and MUIA_Aboutbox_Build come from the tags. The logo is
 * MUIA_Aboutbox_LogoFile through UP-Image (shortcut: MUIA_Aboutbox_LogoData is not drawn; decode it if an app ships only data). */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <libraries/iffparse.h> /* MAKE_ID */
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#define ABOUT_INFO 4       /* title + version, copyright, author, description */
#define ABOUT_MAXCREDIT 32 /* credit lines shown */

typedef struct aaaboutbox_data {
    Object* info[ABOUT_INFO];
} aaaboutbox_data;

static struct MUI_CustomClass* g_aboutbox_class;
static struct MUI_CustomClass* g_aboutpage_class;

static Object* aaaboutbox_text(const char* s, ULONG tone) {
    return MUI_NewObject((char*)MUIC_UP_Text, UPA_Text_Contents, (ULONG)(uintptr_t)(s != NULL ? s : ""), UPA_Text_Tone, tone,
                         UPA_Text_Align, UPV_Text_Align_Centre, TAG_DONE);
}

/* Adds one centred UP-Text per line of s (copied line by line into buf, as UP-Text copies its contents). */
static void aaaboutbox_lines(Object* group, const char* s, ULONG tone) {
    char buf[256];
    int n = 0;
    while (s != NULL && *s != '\0' && n < ABOUT_MAXCREDIT) {
        const char* e = strchr(s, '\n');
        size_t len = e != NULL ? (size_t)(e - s) : strlen(s);
        Object* t;
        if (len >= sizeof buf) {
            len = sizeof buf - 1;
        }
        memcpy(buf, s, len);
        buf[len] = '\0';
        t = aaaboutbox_text(buf, tone);
        if (t != NULL) {
            DoMethod(group, OM_ADDMEMBER, (ULONG)t);
        }
        n++;
        s = e != NULL ? e + 1 : s + len;
    }
}

/* Adds the about content to root (UP-Aboutbox's root, or UP-Aboutpage itself): logo, the info lines (kept in info for
 * aaaboutbox_fill), credits and build, from the MUIA_Aboutbox_* tags. */
static void aaaboutbox_build(Object* root, struct TagItem* tags, Object** info) {
    const char* file = (const char*)GetTagData(MUIA_Aboutbox_LogoFile, 0, tags);
    int i;
    if (file != NULL && file[0] != '\0') {
        Object* logo = MUI_NewObject((char*)MUIC_UP_Image, UPA_Image_File, (ULONG)(uintptr_t)file, TAG_DONE);
        if (logo != NULL) {
            DoMethod(root, OM_ADDMEMBER, (ULONG)logo);
        }
    }
    for (i = 0; i < ABOUT_INFO; i++) {
        info[i] = aaaboutbox_text("", i == 0 ? UPV_Text_Tone_Title : UPV_Text_Tone_Normal);
        if (info[i] != NULL) {
            DoMethod(root, OM_ADDMEMBER, (ULONG)info[i]);
        }
    }
    aaaboutbox_lines(root, (const char*)GetTagData(MUIA_Aboutbox_Credits, 0, tags), UPV_Text_Tone_Normal);
    aaaboutbox_lines(root, (const char*)GetTagData(MUIA_Aboutbox_Build, 0, tags), UPV_Text_Tone_Muted);
}

static ULONG aaaboutbox_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem* tags = msg->ops_AttrList;
    Object* info[ABOUT_INFO];
    Object* root;
    Object* close;
    struct opSet nm;
    struct TagItem def[4];
    aaaboutbox_data* d;
    root = MUI_NewObject((char*)MUIC_Group, TAG_DONE);
    close = MUI_NewObject((char*)MUIC_UP_Button, UPA_Button_Caption, (ULONG)(uintptr_t) "Close", TAG_DONE);
    if (root == NULL || close == NULL) {
        MUI_DisposeObject(root);
        MUI_DisposeObject(close);
        return 0;
    }
    aaaboutbox_build(root, tags, info);
    DoMethod(root, OM_ADDMEMBER, (ULONG)close);
    def[0].ti_Tag = MUIA_Window_RootObject, def[0].ti_Data = (ULONG)(uintptr_t)root;
    def[1].ti_Tag = MUIA_Window_Title, def[1].ti_Data = (ULONG)(uintptr_t) "About";
    def[2].ti_Tag = MUIA_Window_ID, def[2].ti_Data = MAKE_ID('A', 'B', 'O', 'X');
    def[3].ti_Tag = TAG_MORE, def[3].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        MUI_DisposeObject(root);
        return 0;
    }
    d = INST_DATA(cl, obj);
    memcpy(d->info, info, sizeof d->info);
    DoMethod(close, MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)obj, 3, MUIM_Set, MUIA_Window_Open, FALSE);
    DoMethod(obj, MUIM_Notify, MUIA_Window_CloseRequest, TRUE, MUIV_Notify_Self, 3, MUIM_Set, MUIA_Window_Open, FALSE);
    return (ULONG)obj;
}

/* Fills the info lines from the application, read when the window opens (the window has no application at OM_NEW). */
static void aaaboutbox_fill(aaaboutbox_data* d, Object* obj) {
    static const ULONG ids[ABOUT_INFO] = {MUIA_Application_Title, MUIA_Application_Copyright, MUIA_Application_Author,
                                          MUIA_Application_Description};
    char line[256];
    Object* app = NULL;
    int i;
    get(obj, MUIA_ApplicationObject, &app);
    if (app == NULL) {
        return;
    }
    for (i = 0; i < ABOUT_INFO; i++) {
        const char* s = NULL;
        get(app, ids[i], &s);
        line[0] = '\0';
        if (s != NULL && strcmp(s, "?") != 0) { /* "?" is MUI's stand-in for an unset Copyright, Author or Description */
            strncpy(line, s, sizeof line - 1);
            line[sizeof line - 1] = '\0';
        }
        if (i == 0) { /* MUIA_Application_Version is "$VER: name x.y (date)": show it under the title when given */
            const char* v = NULL;
            get(app, MUIA_Application_Version, &v);
            if (v != NULL && strncmp(v, "$VER: ", 6) == 0) {
                v += 6;
            }
            if (v != NULL && v[0] != '\0') {
                strncpy(line, v, sizeof line - 1);
                line[sizeof line - 1] = '\0';
            }
        }
        if (d->info[i] != NULL) {
            SetAttrs(d->info[i], UPA_Text_Contents, (ULONG)(uintptr_t)line, MUIA_ShowMe, (ULONG)(line[0] != '\0'), TAG_DONE); /* no empty rows */
        }
    }
}

static ULONG __attribute__((used)) aaaboutbox_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaaboutbox_dispatch(void);
const struct aa_class_desc aaaboutbox_class_desc = {MUIC_Window, sizeof(aaaboutbox_data), aaaboutbox_dispatch, &g_aboutbox_class};
__asm__(".section .text._aaaboutbox_dispatch,\"ax\"\n.even\n.globl _aaaboutbox_dispatch\n_aaaboutbox_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaaboutbox_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static ULONG __attribute__((used)) aaaboutbox_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaaboutbox_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        if (GetTagData(MUIA_Window_Open, FALSE, ((struct opSet*)msg)->ops_AttrList)) {
            aaaboutbox_fill(INST_DATA(cl, obj), obj);
        }
        break;
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewAboutbox(const struct TagItem* tags) {
    if (g_aboutbox_class == NULL) {
        g_aboutbox_class = AA_CLASS_CREATE(&aaaboutbox_class_desc);
    }
    return g_aboutbox_class != NULL ? NewObjectA(g_aboutbox_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

/* UP-Aboutpage: the same content as a vertical MUIC_Group, for a page inside an app's own window (no Close button). The info
 * lines are filled at MUIM_Setup, when the group belongs to an application. Takes the MUIA_Aboutbox_* tags. */
static ULONG aaaboutpage_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj != NULL) {
        aaaboutbox_data* d = INST_DATA(cl, obj);
        aaaboutbox_build(obj, msg->ops_AttrList, d->info);
    }
    return (ULONG)obj;
}

static ULONG __attribute__((used)) aaaboutpage_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaaboutpage_dispatch(void);
const struct aa_class_desc aaaboutpage_class_desc = {MUIC_Group, sizeof(aaaboutbox_data), aaaboutpage_dispatch, &g_aboutpage_class};
__asm__(".section .text._aaaboutpage_dispatch,\"ax\"\n.even\n.globl _aaaboutpage_dispatch\n_aaaboutpage_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaaboutpage_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static ULONG __attribute__((used)) aaaboutpage_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaaboutpage_new(cl, obj, (struct opSet*)msg);
    case MUIM_Setup: /* before the children set up, so the filled lines size the layout */
        aaaboutbox_fill(INST_DATA(cl, obj), obj);
        break;
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewAboutpage(const struct TagItem* tags) {
    if (g_aboutpage_class == NULL) {
        g_aboutpage_class = AA_CLASS_CREATE(&aaaboutpage_class_desc);
    }
    return g_aboutpage_class != NULL ? NewObjectA(g_aboutpage_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
