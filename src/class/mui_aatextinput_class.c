/* UP-Textinput / UP-Textinputscroll: Textinput.mcc / Textinputscroll.mcc equivalents (public ids of the MUI 4/5 Textinput API,
 * defined in up.h). A Group holding one edit object made by name, so this library links no edit code of its own: a UP-Field for a
 * single line, a UP-Textarea (which carries its own UP-Scroller) when MUIA_Textinput_Multiline is TRUE, the default for
 * Textinputscroll. Textinput ids are translated to the child's String / BetterString / TextEditor ids; the child's edits come back
 * through a private echo method and notify as MUIA_Textinput_Contents (and Acknowledge on Return). Ids not handled below are
 * accepted and change nothing (shortcut: file load/save, bookmarks, styles, URL handling, scroller bar choice; upgrade here when a
 * caller needs one). */
#include <mcc/up.h>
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

#define TI_ECHO MCC_TI_ID(250) /* private: (attr, value) sent by the child's notify */

typedef struct aatextinput_data {
    Object* child;
    BOOL multi, changed, quiet; /* quiet: the edit comes from OM_SET, so Changed stays as it was */
    STRPTR ack;
} aatextinput_data;

static struct MUI_CustomClass* g_textinput_class;
static struct MUI_CustomClass* g_textinputscroll_class;

/* Textinput tag to child tag (single line); 0 when the id is not one the UP-Field answers. */
static ULONG ti_field_tag(ULONG tag) {
    switch (tag) {
    case MUIA_Textinput_Contents: return MUIA_String_Contents;
    case MUIA_Textinput_Secret: return MUIA_String_Secret;
    case MUIA_Textinput_AcceptChars: return MUIA_String_Accept;
    case MUIA_Textinput_RejectChars: return MUIA_String_Reject;
    case MUIA_Textinput_AttachedList: return MUIA_String_AttachedList;
    case MUIA_Textinput_AdvanceOnCR: return MUIA_String_AdvanceOnCR;
    case MUIA_Textinput_Integer: return MUIA_String_Integer;
    case MUIA_Textinput_Format: return MUIA_String_Format;
    case MUIA_Textinput_CursorPos: return MUIA_String_BufferPos;
    case MUIA_CycleChain: return MUIA_CycleChain;
    }
    return 0;
}

/* Same for the multiline child. Editable is inverted into ReadOnly by the caller. */
static ULONG ti_area_tag(ULONG tag) {
    switch (tag) {
    case MUIA_Textinput_Contents: return MUIA_TextEditor_Contents;
    case MUIA_Textinput_CursorPos: return MUIA_TextEditor_CursorIndex;
    case MUIA_Textinput_Editable:
    case MUIA_Textinput_NoInput: return MUIA_TextEditor_ReadOnly;
    case MUIA_CycleChain: return MUIA_CycleChain;
    }
    return 0;
}

static ULONG ti_child_value(ULONG tag, ULONG data) {
    if (tag == MUIA_Textinput_Editable) {
        return !data;
    }
    return data;
}

static ULONG ti_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aatextinput_data* d;
    struct TagItem* tags = msg->ops_AttrList;
    BOOL scroll = g_textinputscroll_class != NULL && cl == g_textinputscroll_class->mcc_Class;
    BOOL multi = GetTagData(MUIA_Textinput_Multiline, scroll, tags) != 0;
    struct TagItem ct[16], t[3], *state = tags, *ti;
    struct opSet nm;
    Object* child;
    int n = 0;
    while ((ti = NextTagItem(&state)) != NULL && n < 14) {
        ULONG ctag = multi ? ti_area_tag(ti->ti_Tag) : ti_field_tag(ti->ti_Tag);
        if (ctag != 0) {
            ct[n].ti_Tag = ctag, ct[n++].ti_Data = ti_child_value(ti->ti_Tag, ti->ti_Data);
        } else if (!multi && ti->ti_Tag == MUIA_Textinput_MaxLen) {
            ct[n].ti_Tag = MUIA_String_MaxLen, ct[n++].ti_Data = ti->ti_Data + 1; /* String MaxLen counts the NUL */
        }
    }
    ct[n].ti_Tag = TAG_DONE;
    child = MUI_NewObjectA(multi ? (char*)MUIC_UP_Textarea : (char*)MUIC_UP_Field, ct);
    if (child == NULL) {
        return 0;
    }
    t[0].ti_Tag = MUIA_Group_Child, t[0].ti_Data = (ULONG)(uintptr_t)child;
    t[1].ti_Tag = MUIA_Group_Spacing, t[1].ti_Data = 0;
    t[2].ti_Tag = TAG_MORE, t[2].ti_Data = (ULONG)(uintptr_t)tags;
    nm = *msg;
    nm.ops_AttrList = t;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm); /* MUI Group disposes the child when the new fails */
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    d->child = child;
    d->multi = multi;
    if (multi) {
        DoMethod(child, MUIM_Notify, UPA_TextArea_Text, MUIV_EveryTime, obj, 3, TI_ECHO, MUIA_Textinput_Contents, MUIV_TriggerValue);
    } else {
        DoMethod(child, MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, obj, 3, TI_ECHO, MUIA_Textinput_Contents, MUIV_TriggerValue);
        DoMethod(child, MUIM_Notify, MUIA_String_Acknowledge, MUIV_EveryTime, obj, 3, TI_ECHO, MUIA_Textinput_Acknowledge,
                 MUIV_TriggerValue);
    }
    return (ULONG)obj;
}

static ULONG ti_get_child(Object* child, ULONG tag) {
    ULONG v = 0;
    GetAttr(tag, child, &v);
    return v;
}

/* InsertText / AppendText: len < 0 means up to the NUL, else len bytes copied to a terminated buffer. */
static ULONG ti_insert(aatextinput_data* d, STRPTR text, LONG len, BOOL append) {
    STRPTR buf = NULL;
    ULONG rc;
    if (text == NULL) {
        return 0;
    }
    if (len >= 0) {
        buf = (STRPTR)AllocVec((ULONG)len + 1, MEMF_ANY);
        if (buf == NULL) {
            return 0;
        }
        memcpy(buf, text, (size_t)len);
        buf[len] = 0;
        text = buf;
    }
    if (d->multi) {
        rc = DoMethod(d->child, MUIM_TextEditor_InsertText, text,
                      append ? MUIV_TextEditor_InsertText_Bottom : MUIV_TextEditor_InsertText_Cursor);
    } else {
        rc = DoMethod(d->child, MUIM_BetterString_Insert, text,
                      append ? MUIV_BetterString_Insert_EndOfString : MUIV_BetterString_Insert_BufferPos);
    }
    if (buf != NULL) {
        FreeVec(buf);
    }
    return rc;
}

/* Do* edit methods: BetterString DoAction for a single line, a TextEditor ARexx command for multiline; 0 when not mapped. */
static ULONG ti_action(aatextinput_data* d, ULONG id) {
    ULONG act = 0;
    const char* cmd = NULL;
    switch (id) {
    case MUIM_Textinput_DoCut: act = MUIV_BetterString_DoAction_Cut, cmd = "CUT"; break;
    case MUIM_Textinput_DoCopy: act = MUIV_BetterString_DoAction_Copy, cmd = "COPY"; break;
    case MUIM_Textinput_DoPaste: act = MUIV_BetterString_DoAction_Paste, cmd = "PASTE"; break;
    case MUIM_Textinput_DoMarkAll: act = MUIV_BetterString_DoAction_SelectAll, cmd = "SELECTALL"; break;
    case MUIM_Textinput_DoUndo: act = MUIV_BetterString_DoAction_Undo, cmd = "UNDO"; break;
    case MUIM_Textinput_DoRedo: act = MUIV_BetterString_DoAction_Redo, cmd = "REDO"; break;
    case MUIM_Textinput_DoRevert: act = MUIV_BetterString_DoAction_Revert; break;
    case MUIM_Textinput_DoToggleCase: act = MUIV_BetterString_DoAction_ToggleCase; break;
    case MUIM_Textinput_DoIncrementDec: act = MUIV_BetterString_DoAction_IncreaseNum; break;
    case MUIM_Textinput_DoDecrementDec: act = MUIV_BetterString_DoAction_DecreaseNum; break;
    default: return 0;
    }
    if (d->multi) {
        return cmd != NULL ? DoMethod(d->child, MUIM_TextEditor_ARexxCmd, (ULONG)(uintptr_t)cmd) : 0;
    }
    return DoMethod(d->child, MUIM_BetterString_DoAction, act);
}

static ULONG __attribute__((used)) aatextinput_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aatextinput_dispatch(void);
const struct aa_class_desc aatextinput_class_desc = {MUIC_Group, sizeof(aatextinput_data), aatextinput_dispatch, &g_textinput_class};
const struct aa_class_desc aatextinputscroll_class_desc = {MUIC_Group, sizeof(aatextinput_data), aatextinput_dispatch,
                                                           &g_textinputscroll_class};
__asm__(".text\n.even\n.globl _aatextinput_dispatch\n_aatextinput_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aatextinput_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aatextinput_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aatextinput_data* d;
    if (msg->MethodID == OM_NEW) {
        return ti_new(cl, obj, (struct opSet*)msg);
    }
    d = INST_DATA(cl, obj);
    switch (msg->MethodID) {
    case TI_ECHO: {
        ULONG* a = (ULONG*)msg + 1;
        if (a[0] == MUIA_Textinput_Acknowledge) {
            d->ack = (STRPTR)(uintptr_t)a[1];
            SetSuperAttrs(cl, obj, MUIA_Textinput_Acknowledge, a[1], TAG_DONE);
        } else if (!d->quiet) { /* quiet: OM_SET passes the caller's tags to super, which notifies once */
            d->changed = TRUE;
            SetSuperAttrs(cl, obj, MUIA_Textinput_Contents, a[1], MUIA_Textinput_Changed, d->changed, TAG_DONE);
        }
        return 0;
    }
    case OM_GET: {
        struct opGet* m = (struct opGet*)msg;
        ULONG* s = m->opg_Storage;
        switch (m->opg_AttrID) {
        case MUIA_Textinput_Contents:
            *s = ti_get_child(d->child, d->multi ? MUIA_TextEditor_Contents : MUIA_String_Contents);
            return TRUE;
        case MUIA_Textinput_Multiline: *s = d->multi; return TRUE;
        case MUIA_Textinput_Changed: *s = d->changed; return TRUE;
        case MUIA_Textinput_Acknowledge: *s = (ULONG)(uintptr_t)d->ack; return TRUE;
        case MUIA_Textinput_Lines: {
            const char* p = (const char*)(uintptr_t)ti_get_child(d->child, d->multi ? MUIA_TextEditor_Contents : MUIA_String_Contents);
            ULONG lines = 1;
            while (d->multi && p != NULL && *p) {
                lines += *p++ == '\n';
            }
            *s = lines;
            return TRUE;
        }
        case MUIA_Textinput_Editable:
            *s = d->multi ? !ti_get_child(d->child, MUIA_TextEditor_ReadOnly) : TRUE;
            return TRUE;
        case MUIA_Textinput_MaxLen: {
            ULONG v = d->multi ? 0 : ti_get_child(d->child, MUIA_String_MaxLen);
            *s = v > 0 ? v - 1 : 0;
            return TRUE;
        }
        }
        {
            ULONG ctag = d->multi ? ti_area_tag(m->opg_AttrID) : ti_field_tag(m->opg_AttrID);
            if (ctag != 0 && ctag != MUIA_CycleChain) {
                *s = ti_get_child(d->child, ctag);
                return TRUE;
            }
        }
        break;
    }
    case OM_SET: {
        struct TagItem *state = ((struct opSet*)msg)->ops_AttrList, *ti;
        while ((ti = NextTagItem(&state)) != NULL) {
            ULONG ctag = d->multi ? ti_area_tag(ti->ti_Tag) : ti_field_tag(ti->ti_Tag);
            if (ti->ti_Tag == MUIA_Textinput_Changed) {
                d->changed = ti->ti_Data != 0;
            } else if (ctag != 0 && ctag != MUIA_CycleChain) {
                d->quiet = TRUE;
                SetAttrs(d->child, ctag, ti_child_value(ti->ti_Tag, ti->ti_Data), TAG_DONE);
                d->quiet = FALSE;
            }
        }
        {
            struct TagItem* ct = (struct TagItem*)FindTagItem(MUIA_Textinput_Contents, ((struct opSet*)msg)->ops_AttrList);
            STRPTR held = ct != NULL
                              ? (STRPTR)(uintptr_t)ti_get_child(d->child, d->multi ? MUIA_TextEditor_Contents : MUIA_String_Contents)
                              : NULL;
            if (held != NULL && (ct->ti_Data == 0 || strcmp((const char*)(uintptr_t)ct->ti_Data, (const char*)held) != 0)) {
                /* MaxLen truncated the set: super notifies the stored string, from a copy so the caller's taglist stays as passed */
                struct opSet nm = *(struct opSet*)msg;
                struct TagItem* copy = CloneTagItems(nm.ops_AttrList);
                if (copy != NULL) {
                    ULONG rc;
                    ((struct TagItem*)FindTagItem(MUIA_Textinput_Contents, copy))->ti_Data = (ULONG)(uintptr_t)held;
                    nm.ops_AttrList = copy;
                    rc = DoSuperMethodA(cl, obj, (Msg)&nm);
                    FreeTagItems(copy);
                    return rc;
                }
            }
        }
        break;
    }
    case MUIM_Textinput_InsertText:
    case MUIM_Textinput_AppendText: {
        ULONG* a = (ULONG*)msg + 1;
        return ti_insert(d, (STRPTR)(uintptr_t)a[0], (LONG)a[1], msg->MethodID == MUIM_Textinput_AppendText);
    }
    default:
        if ((msg->MethodID & 0xffff0000UL) == (MCC_TI_TAGBASE & 0xffff0000UL) && msg->MethodID >= MCC_TI_TAGBASE &&
            msg->MethodID < MCC_TI_ID(100)) {
            return ti_action(d, msg->MethodID); /* other Textinput methods: accepted, 0 */
        }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewTextinput(const struct TagItem* tags) {
    if (g_textinput_class == NULL) {
        g_textinput_class = AA_CLASS_CREATE(&aatextinput_class_desc);
    }
    return g_textinput_class != NULL ? NewObjectA(g_textinput_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewTextinputscroll(const struct TagItem* tags) {
    if (g_textinputscroll_class == NULL) {
        g_textinputscroll_class = AA_CLASS_CREATE(&aatextinputscroll_class_desc);
    }
    return g_textinputscroll_class != NULL ? NewObjectA(g_textinputscroll_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

void mui_aatextinput_class_free(void) {
    if (g_textinput_class != NULL) {
        MUI_DeleteCustomClass(g_textinput_class);
        g_textinput_class = NULL;
    }
    if (g_textinputscroll_class != NULL) {
        MUI_DeleteCustomClass(g_textinputscroll_class);
        g_textinputscroll_class = NULL;
    }
}
