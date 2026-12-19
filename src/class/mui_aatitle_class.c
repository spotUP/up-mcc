/* UP-Title (gap B3): a themed subclass of the MUI5 Title class (Title.mui, OpenMUI). Title is a horizontal Group whose children are
 * the tab captions; the program pairs it with a page group through MUIA_Group_ActivePage. UP-Title keeps all of Title's behaviour
 * (Clickable, Closable, Newable, Sortable, Position) and only repaints the row as UP-Tabs draws its tabs (owner, rig 5): flat, every chip
 * in the SURFACE paper, the active one marked by the 2 px ACCENT underline (mui_aa_tabs_line / mui_aa_tabs_rgb). Title's own
 * MUIM_Draw (the 3D register bevels) is skipped on every screen; the captions take SURFACE as their erase colour because UP-Title answers the
 * UPA_Panel_Self / UPA_Panel_Role query of ctx_bg as a SURFACE panel would.
 * Title.mui is not part of MUI 3.8: there the class cannot be created and UP_NewTitle returns NULL. */
#include "mui_aatitle_class.h"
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

#include "mui_aa.h"
#include "map/mui_theme.h"
#include "mui_aa_draw.h"

extern struct Library* MUIMasterBase;

typedef struct aatitle_data {
    aa_ctx aa;
    aa_bg bg;
} aatitle_data;

static struct MUI_CustomClass* g_class;
static ULONG aatitle_setup(struct IClass* cl, Object* obj, Msg msg) {
    aatitle_data* d = INST_DATA(cl, obj);
    /* OpenMUI's Group paints the gaps between the captions with the object's background whatever MUIA_FillArea says, so the
     * background is the SURFACE paper of this app's theme (ledger 1786: set here, where the object knows its app; no theme: MUI's).
     * UPM_Theme_Face renews it while the row is open. */
    const uint32_t* tok = mui_theme_obj_tokens(obj);
    aa_theme_bg(obj, &d->bg, tok, tok != NULL ? tok[SEL_GUI_TOKEN_SURFACE] : 0);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    uint32_t line;
    mui_aa_tabs_rgb(d->aa.tok, &line, NULL, NULL);
    aa_hold(&d->aa, line);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE]);
    return TRUE;
}

static ULONG aatitle_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aatitle_data* d = INST_DATA(cl, obj);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

/* Underline geometry follows Title.mui's chip layout: 4 px around each child, along the row bottom. */
static ULONG aatitle_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aatitle_data* d = INST_DATA(cl, obj);
    /* OpenMUI's MUI_Redraw sends MUIM_Draw with flags 0 and keeps the real draw flags in mad_Flags until Area's
     * draw copies them into msg->flags, so read both; MUI 3.8 passes them in msg->flags. */
    ULONG flags = (msg->flags | _flags(obj)) & (MADF_DRAWOBJECT | MADF_DRAWUPDATE);
    if (flags != 0) {
        struct List* list = NULL;
        Object *state, *child, *parent = NULL;
        ULONG active = 0;
        int i = 0;
        /* The page group parent holds the active page; Title's own group is not in page mode, so its ActivePage stays 0. */
        GetAttr(MUIA_Parent, obj, (ULONG*)&parent);
        if (parent != NULL) {
            GetAttr(MUIA_Group_ActivePage, parent, &active);
        }
        GetAttr(MUIA_Group_ChildList, obj, (ULONG*)&list);
        /* Title's super (Group) draws the captions; Title__MUIM_Draw itself only adds the bevels and the x / + / < > glyphs.
         * shortcut: Closable, Newable and overflow glyphs are not drawn; draw them here when a program needs them. */
        DoSuperMethodA(cl->cl_Super, obj, (Msg)msg);
        state = list != NULL ? (Object*)list->lh_Head : NULL;
        while (state != NULL && (child = NextObject(&state)) != NULL) {
            ULONG shown = TRUE;
            GetAttr(MUIA_ShowMe, child, &shown); /* MADF_CANDRAW is not in the MUI 3.8 SDK */
            if (shown) {
                int x0 = _left(child) - 4, x1 = _right(child) + 4;
                if (x0 < _mleft(obj)) {
                    x0 = _mleft(obj);
                }
                if (x1 > _mright(obj)) {
                    x1 = _mright(obj);
                }
                if (x0 <= x1 && (ULONG)i == active) {
                    int lx, ly, lw, lh;
                    uint32_t line;
                    mui_aa_tabs_line(d->aa.font_px, x0, _mtop(obj), x1 - x0 + 1, _mheight(obj), &lx, &ly, &lw, &lh);
                    lh = up_rows(lh, d->aa.aspect_q8);
                    ly = _mbottom(obj) - lh + 1;
                    mui_aa_tabs_rgb(d->aa.tok, &line, NULL, NULL);
                    aa_rect(&d->aa, _rp(obj), lx, ly, lx + lw - 1, ly + lh - 1, line);
                }
            }
            i++;
        }
        return 0;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aatitle_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aatitle_dispatch(void);
const struct aa_class_desc aatitle_class_desc = {MUIC_Title, sizeof(aatitle_data), aatitle_dispatch, &g_class};
__asm__(".text\n.even\n.globl _aatitle_dispatch\n_aatitle_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aatitle_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aatitle_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case MUIM_Setup:
        return aatitle_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aatitle_cleanup(cl, obj, msg);
    case UPM_Theme_Face: {
        aatitle_data* d = INST_DATA(cl, obj);
        const uint32_t* tok = mui_theme_obj_tokens(obj);
        if (aa_bg_next(&d->bg, tok, tok != NULL ? tok[SEL_GUI_TOKEN_SURFACE] : 0)) {
            aa_bg_set(obj, &d->bg);
        }
        return 0;
    }
    case OM_SET: {
        aatitle_data* d = INST_DATA(cl, obj);
        struct TagItem* bg = FindTagItem(MUIA_Background, ((struct opSet*)msg)->ops_AttrList);
        if (bg != NULL && aa_bg_foreign(&d->bg, bg->ti_Data)) { /* forwarded by the group around it: keep the own face, here and below */
            ULONG rc;
            bg->ti_Tag = TAG_IGNORE;
            rc = DoSuperMethodA(cl, obj, msg);
            bg->ti_Tag = MUIA_Background;
            return rc;
        }
        break;
    }
    case OM_GET: { /* the captions (UP-Text) erase in the role colour of the panel above them: this row is a SURFACE panel to them */
        struct opGet* og = (struct opGet*)msg;
        if (og->opg_AttrID == UPA_Panel_Role) {
            *og->opg_Storage = (ULONG)MUI_AA_PANEL_SURFACE;
            return TRUE;
        }
        if (og->opg_AttrID == UPA_Panel_Self) {
            *og->opg_Storage = (ULONG)(uintptr_t)obj;
            return TRUE;
        }
        break;
    }
    case MUIM_Draw:
        return aatitle_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_DrawBackground: {
        aatitle_data* d = INST_DATA(cl, obj);
        struct MUIP_DrawBackground* m = (struct MUIP_DrawBackground*)msg;
        if (d->aa.tc && m->width > 0 && m->height > 0) {
            aa_rect(&d->aa, _rp(obj), m->left, m->top, m->left + m->width - 1, m->top + m->height - 1, d->aa.tok[SEL_GUI_TOKEN_SURFACE]);
            return TRUE;
        }
        break;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* Tags: every Title.mui and Group tag; MUIA_Group_Child per tab caption. NULL when Title.mui is missing (MUI 3.8). */
Object* UP_NewTitle(const struct TagItem* tags) {
    if (g_class == NULL) {
        g_class = AA_CLASS_CREATE(&aatitle_class_desc);
    }
    if (g_class == NULL) {
        return NULL;
    }
    return NewObjectA(g_class->mcc_Class, NULL, (struct TagItem*)tags);
}

void mui_aatitle_class_free(void) {
    if (g_class != NULL) {
        MUI_DeleteCustomClass(g_class);
        g_class = NULL;
    }
}
