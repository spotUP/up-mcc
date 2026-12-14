/* UP-Audiomixer and UP-Audiocontrols: the MUI 5 class names Audiomixer.mui and Audiocontrols.mui, which no public header gives
 * attributes for. Both are MUIC_Group subclasses built from existing UP classes (no drawing of their own):
 * - UP-Audiomixer: one UP-Slider (MUIA_Numeric 0..100) per channel. UPA_Audiomixer_Volume packs (channel << 16) | volume; setting
 *   it moves that channel's slider, and a slider the user moves sets it, so a notify on it hears every channel.
 * - UP-Audiocontrols: a row of UP-Buttons (Play, Pause, Stop); a press sets UPA_Audiocontrols_Command to the UPV_ value.
 * shortcut: no level meters, position slider or audio I/O; add them when an app needs more than the controls. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#define AAAUDIO_MAX 8

typedef struct aaaudio_data {
    Object* part[AAAUDIO_MAX]; /* Audiomixer: the sliders; Audiocontrols: the buttons */
    LONG n;
    ULONG value; /* the last UPA_Audiomixer_Volume or UPA_Audiocontrols_Command */
} aaaudio_data;

#define UPM_Audio_Moved UP_TAG(UP_CLS_AUDIO, 0xF0) /* private: m[1] the part index, m[2] its new value */

static struct MUI_CustomClass *g_audiomixer_class, *g_audiocontrols_class;

static ULONG aaaudio_new(struct IClass* cl, Object* obj, struct opSet* msg, int mixer) {
    static const char* const caption[3] = {"Play", "Pause", "Stop"};
    static const char* const icon[3] = {"play", NULL, NULL};
    struct TagItem gt[] = {{MUIA_Group_Horiz, mixer ? FALSE : TRUE}, {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    struct opSet sup = *msg;
    aaaudio_data* d;
    LONG i, n = mixer ? (LONG)GetTagData(UPA_Audiomixer_Channels, 2, msg->ops_AttrList) : 3;
    if (n < 1) n = 1;
    if (n > AAAUDIO_MAX) n = AAAUDIO_MAX;
    sup.ops_AttrList = gt;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&sup);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->n = n, d->value = 0;
    for (i = 0; i < n; i++) {
        struct TagItem st[] = {{MUIA_Numeric_Min, 0}, {MUIA_Numeric_Max, 100}, {MUIA_Numeric_Value, 100}, {TAG_DONE, 0}};
        struct TagItem bt[] = {{UPA_Button_Caption, (ULONG)(uintptr_t)caption[i]}, {UPA_Button_Icon, (ULONG)(uintptr_t)icon[i]}, {TAG_DONE, 0}};
        Object* p = mixer ? AA_SIBLING(UP_NewSlider, MUIC_UP_Slider, st) : AA_SIBLING(UP_NewButton, MUIC_UP_Button, bt);
        if (p == NULL) {
            CoerceMethod(cl, obj, OM_DISPOSE);
            return 0;
        }
        d->part[i] = p;
        DoMethod(obj, OM_ADDMEMBER, (ULONG)p);
        if (mixer) {
            DoMethod(p, MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime, (ULONG)obj, 3, UPM_Audio_Moved, (ULONG)i, MUIV_TriggerValue);
        } else {
            DoMethod(p, MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)obj, 3, UPM_Audio_Moved, (ULONG)i, (ULONG)(i + 1));
        }
    }
    return (ULONG)obj;
}

static ULONG aaaudio_set(struct IClass* cl, Object* obj, struct opSet* msg, int mixer) {
    aaaudio_data* d = INST_DATA(cl, obj);
    struct TagItem* t = FindTagItem(mixer ? UPA_Audiomixer_Volume : UPA_Audiocontrols_Command, msg->ops_AttrList);
    if (t != NULL) {
        LONG ch = (LONG)(t->ti_Data >> 16);
        d->value = t->ti_Data;
        if (mixer && ch < d->n) { /* the slider's own notify would come back here: NoNotify */
            SetAttrs(d->part[ch], MUIA_NoNotify, TRUE, MUIA_Numeric_Value, t->ti_Data & 0xFFFF, TAG_DONE);
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg); /* the Notify super fires notifies on the ids in the list */
}

static ULONG aaaudio_dispatch_c(struct IClass* cl, Object* obj, Msg msg, int mixer) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaaudio_new(cl, obj, (struct opSet*)msg, mixer);
    case OM_SET:
        return aaaudio_set(cl, obj, (struct opSet*)msg, mixer);
    case OM_GET: {
        struct opGet* g = (struct opGet*)msg;
        if (g->opg_AttrID == (mixer ? UPA_Audiomixer_Volume : UPA_Audiocontrols_Command)) {
            *g->opg_Storage = ((aaaudio_data*)INST_DATA(cl, obj))->value;
            return TRUE;
        }
        break;
    }
    case UPM_Audio_Moved: {
        const ULONG* m = (const ULONG*)msg;
        ULONG v = mixer ? (m[1] << 16) | (m[2] & 0xFFFF) : m[2];
        return SetAttrs(obj, mixer ? UPA_Audiomixer_Volume : UPA_Audiocontrols_Command, v, TAG_DONE);
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG __attribute__((used)) aaaudiomixer_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aaaudio_dispatch_c(cl, obj, msg, 1);
}
static ULONG __attribute__((used)) aaaudiocontrols_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aaaudio_dispatch_c(cl, obj, msg, 0);
}

extern ULONG aaaudiomixer_dispatch(void);
extern ULONG aaaudiocontrols_dispatch(void);
const struct aa_class_desc aaaudiomixer_class_desc = {MUIC_Group, sizeof(aaaudio_data), aaaudiomixer_dispatch, &g_audiomixer_class};
const struct aa_class_desc aaaudiocontrols_class_desc = {MUIC_Group, sizeof(aaaudio_data), aaaudiocontrols_dispatch, &g_audiocontrols_class};
__asm__(".section .text._aaaudiomixer_dispatch,\"ax\"\n.even\n.globl _aaaudiomixer_dispatch\n_aaaudiomixer_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaaudiomixer_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aaaudiocontrols_dispatch,\"ax\"\n.even\n.globl _aaaudiocontrols_dispatch\n_aaaudiocontrols_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaaudiocontrols_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static Object* aaaudio_make(struct MUI_CustomClass** slot, const struct aa_class_desc* desc, const struct TagItem* tags) {
    if (*slot == NULL) {
        *slot = AA_CLASS_CREATE(desc);
    }
    return *slot != NULL ? NewObjectA((*slot)->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewAudiomixer(const struct TagItem* tags) {
    return aaaudio_make(&g_audiomixer_class, &aaaudiomixer_class_desc, tags);
}

Object* UP_NewAudiocontrols(const struct TagItem* tags) {
    return aaaudio_make(&g_audiocontrols_class, &aaaudiocontrols_class_desc, tags);
}
