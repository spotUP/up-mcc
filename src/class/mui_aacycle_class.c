/* Selecta_AACycle (I667g, design section 3.3). Same dispatcher pattern as mui_aaslider_class.c. Sizes, colours, the chevron rows and
 * the Up/Down step come from map/mui_aa.c (mui_aa_cycle_*); drawing goes through aa_round_fill / aa_text with held pens; no colour
 * literal, no ObtainBestPen. The popup is a borderless window with a stock List (the AAList of section 3.6 replaces it later). */
#include "mui_aacycle_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "mui_aa_draw.h"
#include "mui_aalist_class.h"

extern struct Library* MUIMasterBase;

typedef struct aacycle_data {
    const char* const* entries;
    int n, active, hover, down;
    mui_aa_cycle_t m;
    aa_ctx aa;
    int shown; /* MUIM_Show seen, MUIM_Hide not yet (AA_SHOWN_CASES); outside aa_ctx, whose ABI 2 layout is frozen */
    Object *popup, *list;
    struct Hook row_hook; /* UPA_List_RowHook of the popup list: the entry text (h_Data is this data) */
    struct MUI_EventHandlerNode ehn;
    mui_aa_pop_t pop; /* the shared popup toggle, as UP-Popstring: a click on the cycle while its popup is open closes it */
    int deact, act;   /* deact: the close came from lost activation; act: mui_aa_pop_click at SELECTDOWN, run at SELECTUP */
} aacycle_data;

static struct MUI_CustomClass* g_cycle_class;
static uint32_t g_cycle_made;

static int aacycle_state(Object* obj, const aacycle_data* d) {
    ULONG dis = 0;
    GetAttr(MUIA_Disabled, obj, &dis);
    return dis ? MUI_AA_DISABLED : d->down ? MUI_AA_PRESSED : d->hover ? MUI_AA_HOVER : MUI_AA_NORMAL;
}

static void aacycle_drop_popup(Object* obj, aacycle_data* d) {
    Object* app = NULL;
    if (d->popup == NULL) {
        return;
    }
    if (aa_live(obj)) {
        GetAttr(MUIA_ApplicationObject, _win(obj), (ULONG*)&app);
    }
    set(d->popup, MUIA_Window_Open, FALSE);
    aa_pop_unpush(obj, d->popup); /* a queued close must not reach the disposed popup */
    if (app != NULL) {
        DoMethod(app, OM_REMMEMBER, (ULONG)d->popup);
    }
    MUI_DisposeObject(d->popup);
    d->popup = d->list = NULL;
    memset(&d->pop, 0, sizeof d->pop);
    d->deact = 0;
}

static ULONG aacycle_setup(struct IClass* cl, Object* obj, Msg msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    int st, th;
    uint32_t face, text, chev;
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    mui_aa_cycle_metrics(d->aa.font_px, d->aa.aspect_q8, &d->m);
    for (st = MUI_AA_NORMAL; st <= MUI_AA_DISABLED; st++) {
        mui_aa_cycle_rgb(d->aa.tok, st, &face, &text, &chev, NULL, NULL);
        aa_hold(&d->aa, face);
        aa_hold(&d->aa, text);
        aa_hold(&d->aa, chev);
    }
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_FOCUS_RING]);
    th = aa_text_height(&d->aa, obj) + 12;
    if (th > d->m.height) {
        d->m.height = th;
    }
    d->hover = d->down = 0;
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aacycle_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    DoMethod(_app(obj), MUIM_Application_UnpushMethod, (ULONG)obj, 0, UPM_Cycle_Open); /* a pushed open must not run on a cleaned-up cycle */
    aacycle_drop_popup(obj, d);
    d->hover = d->down = 0;
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aacycle_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    int k, tw, widest = 0, minw;
    DoSuperMethodA(cl, obj, (Msg)msg);
    for (k = 0; k < d->n; k++) {
        tw = aa_text_width(&d->aa, obj, d->entries[k]);
        widest = tw > widest ? tw : widest;
    }
    minw = mui_aa_cycle_min_w(&d->m, widest);
    msg->MinMaxInfo->MinWidth += minw;
    msg->MinMaxInfo->DefWidth += minw;
    msg->MinMaxInfo->MaxWidth = MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += d->m.height;
    msg->MinMaxInfo->DefHeight += d->m.height;
    msg->MinMaxInfo->MaxHeight += d->m.height;
    return 0;
}

static ULONG aacycle_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    ULONG active = 0;
    int l, t, w, h, state, r, cx, cy, th, rx, rw;
    uint32_t face, text, chev;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj);
    t = _mtop(obj);
    w = _mwidth(obj);
    h = _mheight(obj);
    state = aacycle_state(obj, d);
    mui_aa_cycle_rgb(d->aa.tok, state, &face, &text, &chev, NULL, NULL);
    if (d->aa.tc) {
        /* I685x: the super filled the corner wedges with the snapped parent pen; on truecolour repaint them in the exact parent RGB. */
        aa_round_corners(&d->aa, rp, l, t, w, h, d->m.radius, d->aa.bg_rgb);
    }
    /* Same outline as UP-Field (TRACK line, face inset by one): on a raised card the face alone equals the card and the box vanishes. */
    aa_round_fill(&d->aa, rp, l, t, w, h, d->m.radius, d->aa.tok[SEL_GUI_TOKEN_TRACK]);
    aa_round_fill(&d->aa, rp, l + 1, t + 1, w - 2, h - 2, d->m.radius > 1 ? d->m.radius - 1 : 0, face);
    if (d->n > 0) {
        th = aa_text_height(&d->aa, obj);
        aa_text(&d->aa, obj, rp, l + d->m.pad_x, t + (h - th) / 2, d->entries[d->active], text, face);
    }
    cx = l + w - d->m.pad_x - d->m.chev_w;
    cy = t + (h - d->m.chev_h) / 2;
    for (r = 0; r < d->m.chev_h; r++) {
        mui_aa_cycle_chevron_row(&d->m, r, &rx, &rw);
        aa_round_fill(&d->aa, rp, cx + rx, cy + r, rw, 1, 0, chev);
    }
    if (aa_live(obj)) {
        GetAttr(MUIA_Window_ActiveObject, _win(obj), &active);
        if ((Object*)active == obj) {
            aa_round_frame(&d->aa, rp, l + 1, t + 1, w - 2, h - 2, d->m.radius, d->aa.tok[SEL_GUI_TOKEN_FOCUS_RING]);
        }
    }
    return 0;
}

/* Row hook of the popup AAList (UPA_List_RowHook, msg UP_ListCell): the entry text. The package builds its own popup list through
 * UP_NewList; it does not call a Selecta wrapper (I685i: a class library has no wrapper to link). */
static const char* aacycle_row(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    aacycle_data* d = (aacycle_data*)hook->h_Data;
    (void)obj;
    return cell->row >= 0 && cell->row < d->n ? d->entries[cell->row] : "";
}

#ifdef UP_MCC_LIBRARY
/* UP_NewList's list+scroller group, built from the sibling classes by name (UP-List.mcc, UP-Scroller.mcc): this library links neither. */
static Object* aacycle_new_list(struct TagItem* tl, Object** list_out) {
    struct TagItem sc[] = {{MUIA_Frame, (ULONG)MUIV_Frame_None}, {TAG_DONE, 0}};
    Object* scroller = AA_SIBLING(UP_NewScroller, "UP-Scroller.mcc", sc);
    Object *list, *group;
    if (scroller == NULL) {
        return NULL;
    }
    tl[6].ti_Tag = UPA_List_Scroller, tl[6].ti_Data = (ULONG)(uintptr_t)scroller;
    tl[7].ti_Tag = TAG_DONE, tl[7].ti_Data = 0;
    list = AA_SIBLING(UP_NewList, "UP-List.mcc", tl);
    if (list == NULL) {
        MUI_DisposeObject(scroller);
        return NULL;
    }
    group = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Spacing, 0, MUIA_Group_HorizSpacing, 0, Child, (ULONG)list, Child, (ULONG)scroller, TAG_DONE);
    if (group == NULL) {
        MUI_DisposeObject(list);
        MUI_DisposeObject(scroller);
        return NULL;
    }
    DoMethod(scroller, MUIM_Notify, UPA_Scroller_First, MUIV_EveryTime, list, 3, MUIM_Set, UPA_List_First, MUIV_TriggerValue);
    *list_out = list;
    return group;
}
#endif

static void aacycle_open_popup(Object* obj, aacycle_data* d) {
    Object *app = NULL, *list = NULL, *group;
    struct TagItem tl[8];
    struct Window* win = _window(obj);
    ULONG is_open = 0;
    if (win == NULL || d->n <= 0) {
        return;
    }
    if (d->popup != NULL) {
        /* A pick, cancel or lost focus closes the popup window by notification but leaves it allocated: reopen from a fresh one. */
        GetAttr(MUIA_Window_Open, d->popup, &is_open);
        if (is_open) {
            return;
        }
        aacycle_drop_popup(obj, d);
    }
    GetAttr(MUIA_ApplicationObject, _win(obj), (ULONG*)&app);
    if (app == NULL) {
        return;
    }
    d->row_hook.h_Entry = (__typeof__(d->row_hook.h_Entry))(void (*)(void))HookEntry;
    d->row_hook.h_SubEntry = (__typeof__(d->row_hook.h_SubEntry))(void (*)(void))aacycle_row;
    d->row_hook.h_Data = d;
    tl[0].ti_Tag = UPA_List_Count, tl[0].ti_Data = (ULONG)d->n;
    tl[1].ti_Tag = UPA_List_Active, tl[1].ti_Data = (ULONG)d->active;
    tl[2].ti_Tag = UPA_List_RowHook, tl[2].ti_Data = (ULONG)(uintptr_t)&d->row_hook;
    tl[3].ti_Tag = UPA_List_MaxRows, tl[3].ti_Data = (ULONG)(d->n < 12 ? d->n : 12); /* I1349: the list is exactly the item count, no empty row at the bottom */
    tl[4].ti_Tag = UPA_List_KeysUnfocused, tl[4].ti_Data = (ULONG)TRUE; /* I1349: keys work with no active object, so MUI draws no white active frame */
    tl[5].ti_Tag = UPA_List_Raised, tl[5].ti_Data = (ULONG)TRUE; /* I1349: rows rest on the Raised popup body */
    tl[6].ti_Tag = TAG_DONE, tl[6].ti_Data = 0;
#ifdef UP_MCC_LIBRARY
    group = aacycle_new_list(tl, &list);
#else
    group = UP_NewList(tl, &list);
#endif
    /* I667i: the AAList look (padding, row spacing, flat scroller) instead of the stock List */
    if (group == NULL) {
        return;
    }
    {
        /* I1349: root = a themed card (Raised token, rounded, no MUI frame) around the list, not MUI's stock window frame and bevel */
        Object* card = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Popup, UPA_Panel_Popup, (ULONG)TRUE, MUIA_Group_Child, (ULONG)group, TAG_DONE);
        if (card != NULL) {
            group = card;
        }
    }
    /* The popup opens on the cycle's own screen; without MUIA_Window_Screen MUI opens it on the default public screen and brings
     * that screen to the front, hiding Selecta's screen (Johan rig 2 2026-10-29). */
    d->popup = MUI_NewObject((char*)MUIC_Window, MUIA_Window_Screen, (ULONG)_screen(obj), MUIA_Window_Borderless, TRUE, MUIA_Window_DragBar, FALSE, MUIA_Window_CloseGadget, FALSE,
                             MUIA_Window_SizeGadget, FALSE, MUIA_Window_DepthGadget, FALSE, MUIA_Window_NoMenus, TRUE, MUIA_Window_LeftEdge, (ULONG)(win->LeftEdge + _left(obj)),
                             MUIA_Window_TopEdge, (ULONG)(win->TopEdge + _bottom(obj) + 2), MUIA_Window_Width, (ULONG)_width(obj),
                             MUIA_Window_RootObject, (ULONG)group, MUIA_UserData, (ULONG)_win(obj), TAG_DONE); /* owner: aa_pop_holds_active */
    if (d->popup == NULL) {
        MUI_DisposeObject(group);
        return;
    }
    d->list = list;
    DoMethod(app, OM_ADDMEMBER, (ULONG)d->popup);
    /* A pick sets UPA_Cycle_Active on the cycle and closes the popup; the active row set above fired before these notifications exist. */
    DoMethod(list, MUIM_Notify, UPA_List_Picked, MUIV_EveryTime, obj, 3, MUIM_Set, UPA_Cycle_Active, MUIV_TriggerValue);
    DoMethod(list, MUIM_Notify, UPA_List_Picked, MUIV_EveryTime, obj, 1, UPM_Cycle_PushClose);
    DoMethod(list, MUIM_Notify, UPA_List_Cancelled, TRUE, obj, 1, UPM_Cycle_PushClose);
    /* Every close is queued (aa_pop_push_close), as UP-Menu does: lost activation runs inside the popup's own Activate notify while
     * OpenMUI still holds the IntuiMessage unreplied, and a pick / Esc runs inside the list's own event dispatch. */
    DoMethod(d->popup, MUIM_Notify, MUIA_Window_Activate, FALSE, obj, 1, UPM_Cycle_Deactivated);
    DoMethod(d->popup, MUIM_Notify, MUIA_Window_Open, FALSE, obj, 1, UPM_Cycle_Closed);
    set(d->popup, MUIA_Window_Activate, TRUE);
    mui_aa_pop_opened(&d->pop);
    set(d->popup, MUIA_Window_Open, TRUE);
    d->deact = 0; /* an Activate FALSE from the open itself is not a lost activation (UP-Menu does the same) */
    aa_pop_fit(obj, d->popup);
}

static ULONG aacycle_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    ULONG dis = 0, act = 0;
    int in;
    if (im == NULL) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    GetAttr(MUIA_Disabled, obj, &dis);
    in = aa_inside(d->shown, obj, im);
    if (im->Class == IDCMP_MOUSEMOVE) {
        if (in != d->hover) {
            d->hover = in;
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
        return 0;
    }
    if (im->Class == IDCMP_MOUSEBUTTONS) {
        if (im->Code == SELECTDOWN && in && !dis) {
            /* decided at the press: the press itself deactivates an open popup, whose close then must not reopen it at the release */
            d->act = mui_aa_pop_click(&d->pop, aa_pop_now());
            d->down = 1;
            aa_redraw(obj, MADF_DRAWOBJECT);
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == SELECTUP && d->down) {
            d->down = 0;
            aa_redraw(obj, MADF_DRAWOBJECT);
            if (in && !dis && d->act == MUI_AA_POP_CLOSE && d->popup != NULL) {
                set(d->popup, MUIA_Window_Open, FALSE); /* the Open notify runs UPM_Cycle_Closed */
            } else if (in && !dis && d->act != MUI_AA_POP_NONE && d->act != MUI_AA_POP_CLOSE) {
                /* pushed: the reopen disposes the closed popup and opens a new window, never from inside the parent window's event
                 * dispatch (the second open wedged the guest, rig 5 case 1) */
                DoMethod(_app(obj), MUIM_Application_UnpushMethod, (ULONG)obj, 0, UPM_Cycle_Open);
                DoMethod(_app(obj), MUIM_Application_PushMethod, (ULONG)obj, 1, UPM_Cycle_Open);
            }
            return MUI_EventHandlerRC_Eat;
        }
        return 0;
    }
    if (im->Class == IDCMP_RAWKEY && !dis && aa_live(obj)) {
        GetAttr(MUIA_Window_ActiveObject, _win(obj), &act);
        if ((Object*)act == obj && (im->Code == 0x4C || im->Code == 0x4D)) { /* cursor up, cursor down */
            set(obj, UPA_Cycle_Active, (ULONG)mui_aa_cycle_step(d->active, d->n, im->Code == 0x4C ? -1 : 1));
            return MUI_EventHandlerRC_Eat;
        }
    }
    return 0;
}

/* MUI-FLAT: UP-Cycle also answers the stock Cycle.mui IDs (MUIA_Cycle_Entries / MUIA_Cycle_Active, MUIV_Cycle_Active_Next/Prev),
 * so Patina flat can hand a stock app this class by name alone. The UP tag wins when both are given. */
#define AACYCLE_SET_MAX 32
static struct TagItem* aacycle_tag(Tag up, Tag stock, struct TagItem* tags) {
    struct TagItem* t = FindTagItem(up, tags);
    return t != NULL ? t : FindTagItem(stock, tags);
}

static ULONG aacycle_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aacycle_data* d;
    struct TagItem *te = aacycle_tag(UPA_Cycle_Entries, MUIA_Cycle_Entries, msg->ops_AttrList), *ta = aacycle_tag(UPA_Cycle_Active, MUIA_Cycle_Active, msg->ops_AttrList);
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->entries = te != NULL ? (const char* const*)te->ti_Data : NULL;
    while (d->entries != NULL && d->entries[d->n] != NULL) {
        d->n++;
    }
    d->active = ta != NULL && mui_aa_cycle_valid((int)ta->ti_Data, d->n) ? (int)ta->ti_Data : 0;
    return (ULONG)obj;
}

static ULONG aacycle_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    struct TagItem* ta = aacycle_tag(UPA_Cycle_Active, MUIA_Cycle_Active, msg->ops_AttrList);
    struct TagItem t[AACYCLE_SET_MAX], *state = msg->ops_AttrList, *ti;
    struct opSet copy = *msg;
    int v, k = 0;
    if (ta == NULL) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    v = mui_aa_cycle_resolve((int)ta->ti_Data, d->active, d->n);
    if (!mui_aa_cycle_valid(v, d->n)) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    if (v != d->active) {
        d->active = v;
        if (aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
    }
    /* MUI-FLAT: the superclass sees both twins with the resolved value, so notifies on UPA_Cycle_Active and on stock
     * MUIA_Cycle_Active both fire (a stock app redirected here by Patina flat listens on the stock ID).
     * shortcut: a set of more than AACYCLE_SET_MAX - 3 other tags in one call drops the rest; raise the cap if an app does that. */
    t[k].ti_Tag = UPA_Cycle_Active, t[k++].ti_Data = (ULONG)v;
    t[k].ti_Tag = MUIA_Cycle_Active, t[k++].ti_Data = (ULONG)v;
    while ((ti = NextTagItem(&state)) != NULL && k < AACYCLE_SET_MAX - 1) {
        if (ti->ti_Tag != UPA_Cycle_Active && ti->ti_Tag != MUIA_Cycle_Active) {
            t[k++] = *ti;
        }
    }
    t[k].ti_Tag = TAG_DONE, t[k].ti_Data = 0;
    copy.ops_AttrList = t;
    return DoSuperMethodA(cl, obj, (Msg)&copy);
}

static ULONG aacycle_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aacycle_data* d = INST_DATA(cl, obj);
    if (msg->opg_AttrID == UPA_Cycle_Active || msg->opg_AttrID == MUIA_Cycle_Active) {
        *msg->opg_Storage = (ULONG)d->active;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aacycle_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aacycle_dispatch(void);
const struct aa_class_desc aacycle_class_desc = {MUIC_Area, sizeof(aacycle_data), aacycle_dispatch, &g_cycle_class};
__asm__(".text\n.even\n.globl _aacycle_dispatch\n_aacycle_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aacycle_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aacycle_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aacycle_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aacycle_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aacycle_get(cl, obj, (struct opGet*)msg);
    AA_SHOWN_CASES(aacycle_data)
    case MUIM_Setup:
        return aacycle_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aacycle_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aacycle_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aacycle_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aacycle_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    case UPM_Cycle_Deactivated: {
        aacycle_data* d = INST_DATA(cl, obj);
        if (d->pop.open && !aa_pop_holds_active(obj, d->popup)) { /* queued (aa_pop_push_close); a nested popup is inside */
            d->deact = 1;
            aa_pop_push_close(obj, d->popup);
        }
        return 0;
    }
    case UPM_Cycle_PushClose: {
        aacycle_data* d = INST_DATA(cl, obj);
        if (d->pop.open) {
            aa_pop_push_close(obj, d->popup);
        }
        return 0;
    }
    case UPM_Cycle_Open: {
        aacycle_data* d = INST_DATA(cl, obj);
        if (aa_live(obj) && !d->pop.open) {
            aacycle_open_popup(obj, d);
        }
        return 0;
    }
    case UPM_Cycle_Closed: {
        aacycle_data* d = INST_DATA(cl, obj);
        aa_pop_child_closed(obj, d->deact);
        mui_aa_pop_closed(&d->pop, d->deact, aa_pop_now());
        d->deact = 0;
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewCycle(const struct TagItem* tags) {
    Object* o;
    struct TagItem def[3];
    if (g_cycle_class == NULL) {
        g_cycle_class = AA_CLASS_CREATE(&aacycle_class_desc);
    }
    if (g_cycle_class == NULL) {
        return NULL;
    }
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_CycleChain, def[1].ti_Data = (ULONG)TRUE;
    def[2].ti_Tag = TAG_MORE, def[2].ti_Data = (ULONG)(uintptr_t)tags;
    o = NewObjectA(g_cycle_class->mcc_Class, NULL, def);
    if (o != NULL) {
        g_cycle_made++;
    }
    return o;
}

uint32_t mui_aacycle_made(void) {
    return g_cycle_made;
}

void mui_aacycle_class_free(void) {
    if (g_cycle_class != NULL) {
        MUI_DeleteCustomClass(g_cycle_class);
        g_cycle_class = NULL;
    }
}
