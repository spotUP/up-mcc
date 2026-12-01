/* UP-Hyperlink: Hyperlink.mcc equivalent (public ids of the MUI 5 SDK Hyperlink_mcc.h). A subclass of UP-Text by class name (the
 * superclass comes from UP-Text.mcc at runtime, so this library carries no UP-Text dispatcher, slim gate R3): the text in the Link
 * tone (Accent), MUIA_Text_Contents / MUIA_Text_SetMax mapped onto UPA_Text_Contents / UPA_Text_Fixed, the URI as the text when no
 * text is given and as the tooltip. A click (RelVerify release) sends MUIM_Hyperlink_Follow, which opens the URI through
 * openurl.library; MUIM_Hyperlink_Copy puts it on the clipboard (mui_aaedit.c), Encode/Decode are mui_url.c. */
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

#include "mui_aaedit.h"
#include "mui_url.h"

typedef struct aahyperlink_data {
    char* uri;    /* MUIA_Hyperlink_URI, AllocVec'd copy */
    int has_text; /* MUIA_Text_Contents was given: the URI no longer stands in for the text */
} aahyperlink_data;

static struct MUI_CustomClass* g_hyperlink_class;

/* openurl.library URL_OpenA(url, tags) at LVO -30 (a0, a1); no proto header in the SDK. */
static ULONG aahyperlink_url_open(struct Library* base, const char* url) {
    register ULONG d0 __asm("d0");
    register struct Library* a6 __asm("a6") = base;
    register const char* a0 __asm("a0") = url;
    register void* a1 __asm("a1") = NULL;
    __asm volatile("jsr -30(%%a6)" : "=r"(d0), "+r"(a0), "+r"(a1) : "r"(a6) : "d1", "fp0", "fp1", "cc", "memory");
    return d0;
}

static void aahyperlink_store_uri(aahyperlink_data* d, const char* uri) {
    size_t n = uri != NULL ? strlen(uri) + 1 : 1;
    char* copy = AllocVec(n, MEMF_ANY);
    if (copy == NULL) {
        return; /* keep the old URI */
    }
    memcpy(copy, uri != NULL ? uri : "", n);
    FreeVec(d->uri);
    d->uri = copy;
}

static ULONG aahyperlink_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aahyperlink_data* d;
    struct opSet nm;
    struct TagItem def[6];
    const char* uri = (const char*)GetTagData(MUIA_Hyperlink_URI, (ULONG)(uintptr_t)"", msg->ops_AttrList);
    struct TagItem* text = FindTagItem(MUIA_Text_Contents, msg->ops_AttrList);
    def[0].ti_Tag = UPA_Text_Contents, def[0].ti_Data = text != NULL && text->ti_Data != 0 ? text->ti_Data : (ULONG)(uintptr_t)uri;
    def[1].ti_Tag = UPA_Text_Tone, def[1].ti_Data = UPV_Text_Tone_Link;
    def[2].ti_Tag = UPA_Text_Fixed, def[2].ti_Data = GetTagData(MUIA_Text_SetMax, FALSE, msg->ops_AttrList);
    def[3].ti_Tag = MUIA_InputMode, def[3].ti_Data = MUIV_InputMode_RelVerify;
    def[4].ti_Tag = MUIA_ShortHelp, def[4].ti_Data = (ULONG)(uintptr_t)uri; /* MUI copies nothing: repointed below at our copy */
    def[5].ti_Tag = TAG_MORE, def[5].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->has_text = text != NULL && text->ti_Data != 0;
    aahyperlink_store_uri(d, uri);
    SetSuperAttrs(cl, obj, MUIA_ShortHelp, (ULONG)(uintptr_t)(d->uri != NULL ? d->uri : ""), TAG_DONE);
    DoMethod(obj, MUIM_Notify, MUIA_Pressed, FALSE, MUIV_Notify_Self, 1, MUIM_Hyperlink_Follow);
    return (ULONG)obj;
}

static ULONG aahyperlink_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aahyperlink_data* d = INST_DATA(cl, obj);
    struct TagItem* ti;
    struct TagItem* state = msg->ops_AttrList;
    while ((ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == MUIA_Hyperlink_URI) {
            aahyperlink_store_uri(d, (const char*)ti->ti_Data);
            SetSuperAttrs(cl, obj, MUIA_ShortHelp, (ULONG)(uintptr_t)(d->uri != NULL ? d->uri : ""), TAG_DONE);
            if (!d->has_text && d->uri != NULL) {
                SetSuperAttrs(cl, obj, UPA_Text_Contents, (ULONG)(uintptr_t)d->uri, TAG_DONE);
            }
        } else if (ti->ti_Tag == MUIA_Text_Contents && ti->ti_Data != 0) {
            d->has_text = 1;
            SetSuperAttrs(cl, obj, UPA_Text_Contents, ti->ti_Data, TAG_DONE);
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aahyperlink_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aahyperlink_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Hyperlink_URI:
    case MUIA_Hyperlink_HoverTip:
        *msg->opg_Storage = (ULONG)(uintptr_t)(d->uri != NULL ? d->uri : "");
        return TRUE;
    case MUIA_Text_Contents:
        return DoSuperMethod(cl, obj, OM_GET, UPA_Text_Contents, (ULONG)(uintptr_t)msg->opg_Storage);
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aahyperlink_follow(aahyperlink_data* d) {
    struct Library* base;
    ULONG ok = FALSE;
    if (d->uri == NULL || d->uri[0] == '\0') {
        return FALSE;
    }
    base = OpenLibrary((CONST_STRPTR) "openurl.library", 0);
    if (base != NULL) {
        ok = aahyperlink_url_open(base, d->uri);
        CloseLibrary(base);
    }
    return ok;
}

static ULONG __attribute__((used)) aahyperlink_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

/* Super by name: the .mcc build's class header and AA_CLASS_CREATE both hand this string to MUI_CreateCustomClass, which opens
 * UP-Text.mcc (shortcut: the static build needs UP-Text.mcc installed too, as it does not reuse its own UP-Text class; pass the
 * static class pointer if a static-only app ever needs UP-Hyperlink). */
extern ULONG aahyperlink_dispatch(void);
const struct aa_class_desc aahyperlink_class_desc = {MUIC_UP_Text, sizeof(aahyperlink_data), aahyperlink_dispatch, &g_hyperlink_class};
__asm__(".text\n.even\n.globl _aahyperlink_dispatch\n_aahyperlink_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aahyperlink_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aahyperlink_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aahyperlink_data* d = INST_DATA(cl, obj);
    switch (msg->MethodID) {
    case OM_NEW:
        return aahyperlink_new(cl, obj, (struct opSet*)msg);
    case OM_DISPOSE:
        FreeVec(d->uri);
        d->uri = NULL;
        break;
    case OM_SET:
        return aahyperlink_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aahyperlink_get(cl, obj, (struct opGet*)msg);
    case MUIM_Hyperlink_Follow:
        return aahyperlink_follow(d);
    case MUIM_Hyperlink_Copy: /* shortcut: always clipboard unit 0 (mui_aaedit.c); honour msg->unit if an app asks for another */
        if (d->uri != NULL) {
            aaedit_clip_put(d->uri, (int)strlen(d->uri));
        }
        return 0;
    case MUIM_Hyperlink_Encode: {
        struct MUIP_Hyperlink_Encode* m = (struct MUIP_Hyperlink_Encode*)msg;
        return url_encode((const char*)m->input, (char*)m->output);
    }
    case MUIM_Hyperlink_Decode: {
        struct MUIP_Hyperlink_Decode* m = (struct MUIP_Hyperlink_Decode*)msg;
        return url_decode((const char*)m->input, (char*)m->output);
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewHyperlink(const struct TagItem* tags) {
    if (g_hyperlink_class == NULL) {
        g_hyperlink_class = AA_CLASS_CREATE(&aahyperlink_class_desc);
    }
    return g_hyperlink_class != NULL ? NewObjectA(g_hyperlink_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
