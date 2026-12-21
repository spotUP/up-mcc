/* UP-Thebar: a horizontal Group of buttons built from MUIA_TheBar_Buttons, answering the TheBar.mcc ids an application uses to drive
 * its toolbar: GetObject, DoOnButton, Notify, SetAttr, NoNotifySetAttr, GetAttr, AddButton, Remove, Clear and Sort.
 * Images per state (normal, selected, disabled), first source found wins as in TheBar: Images/SelImages/DisImages (brushes), then
 * Pics/SelPics/DisPics (files through UP-Dtpic, PicsDrawer in front), then Strip/SelStrip/DisStrip (one picture file through datatypes,
 * cut in cells), then StripBrush/SelStripBrush/DisStripBrush (one brush cut in cells). Cells follow StripCols/StripRows/StripHSpace/
 * StripVSpace (map/mui_aa.c mui_aa_strip_cell); a brush becomes an owned ARGB UP-Rawimage (mui_aa_brush_argb).
 * A button with an image is an UP-Panel with the button input mode: image and UP-Text label are in a group inside it, so a click
 * anywhere on it presses it. Selected and disabled images sit in a page group switched by notifies. A button without any image is an UP-Button.
 * MUIA_TheBar_ViewMode, LabelPos and DragBar are settable: the labels move, show or hide and the grip bar comes or goes live.
 * A button's exclude mask deselects the buttons whose ID bit it holds when the button turns selected, also through SetAttr (TheBar
 * applies it there too); IDs from 32 up have no bit, as 1 << ID is 0 in TheBar_mcc.h's 32-bit masks. A bar or button spacer is a small
 * fixed-width rectangle; an image spacer is skipped. RemoveSpacers drops the spacer kinds it names when buttons are added; AddSpacer
 * adds one. TextOnly and Appearance set the view mode (Appearance also LabelPos); Frame, Columns and Rows go to the Group at creation,
 * HorizSpacing and VertSpacing to its spacing. Rebuild re-lays out every button, KillNotify kills a notify on one button. */

#include "mui_aathebar_class.h"
#include "mui_aa_class.h"
#include "map/mui_aa.h"
#include "map/mui_theme.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <datatypes/pictureclass.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#define DataTypesBase up_mcc_thebar_DataTypesBase /* own base symbol, opened per strip load (as UP-Image) */
#include <proto/datatypes.h>

extern struct Library* MUIMasterBase;
struct Library* DataTypesBase;

#ifndef mskHasAlpha
#define mskHasAlpha 4
#endif

#define AATB_SPACER ((ULONG)-2)
#define AATB_Pick UP_TAG(UP_CLS_THEBAR, 0x01) /* private: button ID turned selected, apply its exclude mask */
#define AATB_Page UP_TAG(UP_CLS_THEBAR, 0x02) /* private: button object turned selected or disabled, show the picture of its state */

typedef struct aatb_ent {
    Object* o;   /* the group member */
    Object* btn; /* what GetObject returns and the attribute methods act on (o, or the UP-Button) */
    Object* grp; /* the group inside o that holds image and label; NULL without an image */
    Object* img; /* the image, or the page group of the state images; NULL without an image */
    Object* lab; /* the label text; NULL without text or image */
    ULONG id;    /* AATB_SPACER for a spacer */
    ULONG spc;   /* a spacer's kind, MUIV_TheBar_BarSpacer or MUIV_TheBar_ButtonSpacer, for a later RemoveSpacers */
    ULONG excl;
    ULONG dis; /* the button's own disabled state, put back when the bar is enabled */
    ULONG psel, pdis; /* pages of img with the selected and the disabled picture; 0 without one */
    STRPTR path[3];                 /* owned picture paths, the Dtpic keeps the pointer */
    struct MUI_RawimageData* raw[3]; /* owned pixels, the Rawimage keeps the pointer */
} aatb_ent;

#define AATB_GAP 1 /* between picture and label */

typedef struct aatb_data {
    struct Hook hook; /* aatb_pair, the layout of every button's grp; h_Data is this struct */
    aatb_ent* e;
    LONG n, cap;
    ULONG view, labelpos;
    struct MUIS_TheBar_Brush** imgs[3];
    STRPTR* pics[3];
    struct MUIS_TheBar_Brush own[3]; /* Strip files loaded as ARGB brushes, data owned */
    struct MUIS_TheBar_Brush* strip[3];
    STRPTR drawer;
    LONG cols, rows, hs, vs;
    Object* drag;
    ULONG rmsp;                       /* MUIA_TheBar_RemoveSpacers */
    struct MUIS_TheBar_Appearance app; /* what a MUIA_TheBar_Appearance get points to */
    ULONG k[48];                       /* tb_kept values, in table order */
} aatb_data;

/* TheBar attributes UP-Thebar stores and returns as given, {id, default}: looks (Raised, Sunny, Scaled, DisMode, Precision, inner and
 * frame spacings), key and mouse handling, free placement and the version check. They do not change how the bar draws or behaves. The
 * acted ones are here too so a get returns them. */
static const ULONG tb_kept[][2] = {
    {MUIA_TheBar_MinVer, 0},
    {MUIA_TheBar_Borderless, FALSE},
    {MUIA_TheBar_Raised, FALSE},
    {MUIA_TheBar_Sunny, FALSE},
    {MUIA_TheBar_Scaled, FALSE},
    {MUIA_TheBar_SpacerIndex, 0},
    {MUIA_TheBar_EnableKeys, TRUE},
    {MUIA_TheBar_TextOnly, FALSE},
    {MUIA_TheBar_BarPos, MUIV_TheBar_BarPos_Left},
    {MUIA_TheBar_Frame, FALSE},
    {MUIA_TheBar_Limbo, FALSE},
    {MUIA_TheBar_Active, (ULONG)-1},
    {MUIA_TheBar_Columns, 0},
    {MUIA_TheBar_Rows, 0},
    {MUIA_TheBar_FreeHoriz, TRUE},
    {MUIA_TheBar_FreeVert, TRUE},
    {MUIA_TheBar_Free, TRUE},
    {MUIA_TheBar_BarSpacer, FALSE},
    {MUIA_TheBar_RemoveSpacers, 0},
    {MUIA_TheBar_HorizSpacing, 2},
    {MUIA_TheBar_VertSpacing, 2},
    {MUIA_TheBar_BarSpacerSpacing, 0},
    {MUIA_TheBar_HorizInnerSpacing, 0},
    {MUIA_TheBar_TopInnerSpacing, 0},
    {MUIA_TheBar_BottomInnerSpacing, 0},
    {MUIA_TheBar_LeftBarFrameSpacing, 0},
    {MUIA_TheBar_RightBarFrameSpacing, 0},
    {MUIA_TheBar_TopBarFrameSpacing, 0},
    {MUIA_TheBar_BottomBarFrameSpacing, 0},
    {MUIA_TheBar_HorizTextGfxSpacing, 0},
    {MUIA_TheBar_VertTextGfxSpacing, 0},
    {MUIA_TheBar_Precision, MUIV_TheBar_Precision_GUI},
    {MUIA_TheBar_Scale, 100},
    {MUIA_TheBar_DisMode, MUIV_TheBar_DisMode_Shape},
    {MUIA_TheBar_SpecialSelect, FALSE},
    {MUIA_TheBar_TextOverUseShine, FALSE},
    {MUIA_TheBar_IgnoreSelImages, FALSE},
    {MUIA_TheBar_IgnoreDisImages, FALSE},
    {MUIA_TheBar_DontMove, FALSE},
    {MUIA_TheBar_MouseOver, 0},
    {MUIA_TheBar_NtRaiseActive, FALSE},
    {MUIA_TheBar_SpacersSize, MUIV_TheBar_SpacersSize_Half},
    {MUIA_TheBar_IgnoreAppearance, FALSE},
    {MUIA_TheBar_HoveredButton, (ULONG)-1},
};
typedef char tb_kept_fits[sizeof tb_kept / sizeof tb_kept[0] <= sizeof(((aatb_data*)0)->k) / sizeof(ULONG) ? 1 : -1];

static LONG tb_slot(Tag id) {
    LONG i;
    for (i = 0; i < (LONG)(sizeof tb_kept / sizeof tb_kept[0]); i++) {
        if (tb_kept[i][0] == id) return i;
    }
    return -1;
}

static struct MUI_CustomClass* g_thebar_class;

static STRPTR aatb_path(const aatb_data* d, STRPTR name) {
    STRPTR p;
    size_t a = d->drawer != NULL ? strlen((const char*)d->drawer) : 0, b = strlen((const char*)name);
    if ((p = AllocVec((ULONG)(a + b + 2), MEMF_ANY)) == NULL) return NULL;
    if (a > 0) memcpy(p, d->drawer, a);
    if (a > 0 && p[a - 1] != ':' && p[a - 1] != '/') p[a++] = '/'; /* AddPart rules without needing DOSBase here */
    memcpy(p + a, name, b + 1);
    return p;
}

/* A Strip file as an ARGB brush with alpha (pictureclass V43 pixel array). Without an alpha channel the picture is opaque except the
 * transparent palette colour. shortcut: keyed by RGB, so another palette entry of the same RGB goes transparent too; fine for icons. */
static int aatb_load(struct MUIS_TheBar_Brush* b, STRPTR file) {
    struct BitMapHeader* bmh = NULL;
    ULONG* cregs = NULL;
    ULONG nc = 0, w, h, i;
    UBYTE* px;
    Object* dt;
    int ok = 0;
    if (file == NULL || (DataTypesBase = OpenLibrary((CONST_STRPTR) "datatypes.library", 39)) == NULL) return 0;
    dt = NewDTObject((APTR)file, DTA_GroupID, GID_PICTURE, PDTA_DestMode, PMODE_V43, PDTA_Remap, FALSE, TAG_DONE);
    if (dt != NULL) {
        DoMethod(dt, DTM_PROCLAYOUT, 0, 1);
        GetDTAttrs(dt, PDTA_BitMapHeader, (ULONG)&bmh, PDTA_CRegs, (ULONG)&cregs, PDTA_NumColors, (ULONG)&nc, TAG_DONE);
        if (bmh != NULL && bmh->bmh_Width > 0 && bmh->bmh_Height > 0) {
            w = bmh->bmh_Width, h = bmh->bmh_Height;
            if ((px = AllocVec(w * h * 4, MEMF_ANY)) != NULL &&
                DoMethod(dt, PDTM_READPIXELARRAY, (ULONG)px, PBPAFMT_ARGB, w * 4, 0, 0, w, h)) {
                ULONG t = bmh->bmh_Transparent;
                int key = bmh->bmh_Masking == mskHasTransparentColor && cregs != NULL && t < nc;
                for (i = 0; bmh->bmh_Masking != mskHasAlpha && i < w * h; i++) {
                    UBYTE* q = px + i * 4;
                    q[0] = 0xFF;
                    if (key && q[1] == (UBYTE)(cregs[t * 3] >> 24) && q[2] == (UBYTE)(cregs[t * 3 + 1] >> 24) && q[3] == (UBYTE)(cregs[t * 3 + 2] >> 24)) {
                        q[0] = 0;
                    }
                }
                memset(b, 0, sizeof *b);
                b->data = px, b->dataWidth = (UWORD)w, b->dataHeight = (UWORD)h, b->dataTotalWidth = (UWORD)(w * 4);
                b->width = (UWORD)w, b->height = (UWORD)h, b->flags = BRFLG_ARGB | BRFLG_AlphaMask;
                ok = 1, px = NULL;
            }
            if (px != NULL) FreeVec(px);
        }
        DisposeDTObject(dt);
    }
    CloseLibrary(DataTypesBase);
    DataTypesBase = NULL;
    return ok;
}

/* Rectangle x,y,w,h of brush b as an UP-Rawimage over owned ARGB pixels (*raw). */
static Object* aatb_raw(const struct MUIS_TheBar_Brush* b, int x, int y, int w, int h, struct MUI_RawimageData** raw) {
    struct TagItem rt[] = {{MUIA_Rawimage_Data, 0}, {TAG_DONE, 0}};
    struct MUI_RawimageData* r;
    Object* o;
    if (w <= 0 || h <= 0 || (r = AllocVec((ULONG)(offsetof(struct MUI_RawimageData, ri_Data) + (size_t)w * h * 4), MEMF_ANY)) == NULL) {
        return NULL;
    }
    r->ri_Width = (ULONG)w, r->ri_Height = (ULONG)h, r->ri_Format = 0, r->ri_Size = (ULONG)w * h * 4; /* 0 = plain ARGB */
    rt[0].ti_Data = (ULONG)(uintptr_t)r;
    if (!mui_aa_brush_argb(b, x, y, w, h, (uint32_t*)r->ri_Data) || (o = AA_SIBLING(UP_NewRawimage, "UP-Image.mcc", rt)) == NULL) {
        FreeVec(r);
        return NULL;
    }
    *raw = r;
    return o;
}

/* NULL-ended array a: is index i inside it? */
static int aatb_has(void* const* a, ULONG i) {
    ULONG k;
    for (k = 0; k < i && a[k] != NULL; k++) {
    }
    return a[i] != NULL && k == i;
}

/* The image of index i in state s (0 normal, 1 selected, 2 disabled) from the first source that has one. */
static Object* aatb_state(const aatb_data* d, aatb_ent* e, ULONG i, int s) {
    const struct MUIS_TheBar_Brush* b;
    int x, y, w, h;
    if (d->imgs[s] != NULL) {
        if (!aatb_has((void* const*)d->imgs[s], i)) return NULL;
        b = d->imgs[s][i];
        w = b->width ? b->width : b->dataWidth, h = b->height ? b->height : b->dataHeight;
        return aatb_raw(b, b->left, b->top, w, h, &e->raw[s]);
    }
    if (d->pics[s] != NULL) {
        struct TagItem it[] = {{MUIA_Dtpic_Name, 0}, {TAG_DONE, 0}};
        Object* o;
        if (!aatb_has((void* const*)d->pics[s], i) || (e->path[s] = aatb_path(d, d->pics[s][i])) == NULL) return NULL;
        it[0].ti_Data = (ULONG)(uintptr_t)e->path[s];
        if ((o = AA_SIBLING(UP_NewDtpic, "UP-Image.mcc", it)) == NULL) FreeVec(e->path[s]), e->path[s] = NULL;
        return o;
    }
    b = d->own[s].data != NULL ? &d->own[s] : d->strip[s];
    if (b == NULL || !mui_aa_strip_cell(b->dataWidth, b->dataHeight, d->cols, d->rows, d->hs, d->vs, (int)i, &x, &y, &w, &h)) return NULL;
    return aatb_raw(b, x, y, w, h, &e->raw[s]);
}

static void aatb_free(aatb_ent* e) {
    int s;
    for (s = 0; s < 3; s++) {
        if (e->path[s] != NULL) FreeVec(e->path[s]);
        if (e->raw[s] != NULL) FreeVec(e->raw[s]);
    }
}

/* Layout hook of a button's grp: the shown ones of picture and label, stacked or side by side by LabelPos, at one height for all. */
static ULONG aatb_pair(struct Hook* hook, Object* obj, struct MUI_LayoutMsg* lm) {
    const aatb_data* d = hook->h_Data;
    int side = d->labelpos >= MUIV_TheBar_LabelPos_Right, n = 0, all = 0, i;
    int minw[2], defw[2], maxw[2], minh[2], defh[2], maxh[2], h[2], x[2], y[2], w[2];
    APTR state = lm->lm_Children->mlh_Head;
    Object *child, *o[2];
    (void)obj;
    while (all < 2 && (child = NextObject(&state)) != NULL) {
        ULONG shown = TRUE;
        minh[all] = _minheight(child), defh[all] = _defheight(child), maxh[all] = _maxheight(child);
        all++; /* MUI hands a layout hook the hidden children too, measured: they count for the height only */
        GetAttr(MUIA_ShowMe, child, &shown);
        if (!shown) continue;
        o[n] = child;
        minw[n] = _minwidth(child), defw[n] = _defwidth(child), maxw[n] = _maxwidth(child);
        h[n] = defh[all - 1];
        n++;
    }
    if (lm->lm_Type == MUILM_MINMAX) {
        int mn = 0, df = 0, mx = n > 0 ? maxw[0] : 0, mh = mui_aa_pair_h(all, AATB_GAP, maxh);
        if (n > 0) mn = minw[0], df = defw[0];
        if (n == 2 && side) {
            mn += AATB_GAP + minw[1], df += AATB_GAP + defw[1], mx += AATB_GAP + maxw[1];
        } else if (n == 2) {
            mn = minw[1] > mn ? minw[1] : mn, df = defw[1] > df ? defw[1] : df, mx = maxw[1] < mx ? maxw[1] : mx;
        }
        if (mx < mn) mx = mn;
        lm->lm_MinMax.MinWidth = (WORD)mn;
        lm->lm_MinMax.DefWidth = (WORD)df;
        lm->lm_MinMax.MaxWidth = (WORD)(mx > MUI_MAXMAX ? MUI_MAXMAX : mx);
        lm->lm_MinMax.MinHeight = (WORD)mui_aa_pair_h(all, AATB_GAP, minh);
        lm->lm_MinMax.DefHeight = (WORD)mui_aa_pair_h(all, AATB_GAP, defh);
        lm->lm_MinMax.MaxHeight = (WORD)(mh > MUI_MAXMAX ? MUI_MAXMAX : mh);
        return 0;
    }
    if (lm->lm_Type != MUILM_LAYOUT) return (ULONG)MUILM_UNKNOWN;
    mui_aa_pair_place(n, side, AATB_GAP, lm->lm_Layout.Width, lm->lm_Layout.Height, minw, maxw, h, x, y, w);
    for (i = 0; i < n; i++) {
        if (!MUI_Layout(o[i], x[i], y[i], w[i], h[i], 0)) return FALSE;
    }
    return TRUE;
}

/* Shows image and label by the view mode and puts the label at LabelPos; live wraps the change. */
static void aatb_layout(const aatb_data* d, aatb_ent* e, int live) {
    int si, sl, first = d->labelpos == MUIV_TheBar_LabelPos_Top || d->labelpos == MUIV_TheBar_LabelPos_Left;
    if (e->img == NULL) return; /* an UP-Button keeps its caption */
    si = d->view != MUIV_TheBar_ViewMode_Text || e->lab == NULL;
    sl = e->lab != NULL && d->view != MUIV_TheBar_ViewMode_Gfx;
    if (live) DoMethod(e->grp, MUIM_Group_InitChange);
    SetAttrs(e->img, MUIA_ShowMe, si, TAG_DONE);
    if (e->lab != NULL) {
        SetAttrs(e->lab, MUIA_ShowMe, sl, TAG_DONE);
        DoMethod(e->grp, MUIM_Group_Sort, (ULONG)(first ? e->lab : e->img), (ULONG)(first ? e->img : e->lab), 0);
    }
    if (live) DoMethod(e->grp, MUIM_Group_ExitChange);
}

/* Shows the picture of the button's state. Disabled goes before selected, and the normal picture stands in for a missing one. */
static void aatb_page(const aatb_ent* e) {
    ULONG sel = FALSE, dis = FALSE;
    if (e->psel == 0 && e->pdis == 0) return;
    GetAttr(MUIA_Selected, e->btn, &sel);
    GetAttr(MUIA_Disabled, e->btn, &dis);
    SetAttrs(e->img, MUIA_Group_ActivePage, dis && e->pdis != 0 ? e->pdis : sel ? e->psel : 0, TAG_DONE);
}

static Object* aatb_button(const aatb_data* d, const struct MUIS_TheBar_Button* b, aatb_ent* e) {
    ULONG fl = b->flags, mode = MUIV_InputMode_RelVerify;
    Object* st[3] = {NULL, NULL, NULL};
    int s;
    if (b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer) {
        return e->btn = MUI_NewObject((char*)MUIC_Rectangle, MUIA_InnerLeft, 4, MUIA_InnerRight, 4, MUIA_Weight, 0, TAG_DONE);
    }
    for (s = 0; b->img < 0x10000 && s < 3; s++) st[s] = aatb_state(d, e, b->img, s);
    if (st[0] == NULL) { /* no image: an UP-Button with the text */
        struct TagItem bt[] = {{UPA_Button_Caption, (ULONG)(uintptr_t)(b->text != NULL ? b->text : "")},
                               {UPA_Button_Role, (fl & MUIV_TheBar_ButtonFlag_Toggle) ? UPV_Button_Role_Toggle : UPV_Button_Role_Normal},
                               {MUIA_ShortHelp, (ULONG)(uintptr_t)b->help},
                               {MUIA_Disabled, (fl & MUIV_TheBar_ButtonFlag_Disabled) ? TRUE : FALSE},
                               {MUIA_Selected, (fl & MUIV_TheBar_ButtonFlag_Selected) ? TRUE : FALSE},
                               {MUIA_ShowMe, (fl & (MUIV_TheBar_ButtonFlag_Hide | MUIV_TheBar_ButtonFlag_Sleep)) ? FALSE : TRUE},
                               {TAG_DONE, 0}};
        for (s = 1; s < 3; s++) {
            if (st[s] != NULL) MUI_DisposeObject(st[s]);
        }
        aatb_free(e), memset(e->path, 0, sizeof e->path), memset(e->raw, 0, sizeof e->raw);
        return e->btn = AA_SIBLING(UP_NewButton, "UP-Button.mcc", bt);
    }
    e->img = st[0];
    if (st[1] != NULL || st[2] != NULL) { /* page 0 normal, then selected, then disabled */
        e->img = MUI_NewObject((char*)MUIC_Group, MUIA_Group_PageMode, TRUE, MUIA_KnowsDisabled, TRUE, MUIA_Group_Child, (ULONG)st[0],
                               st[1] != NULL ? MUIA_Group_Child : TAG_IGNORE, (ULONG)st[1], st[2] != NULL ? MUIA_Group_Child : TAG_IGNORE,
                               (ULONG)st[2], TAG_DONE);
        if (e->img == NULL) {
            for (s = 0; s < 3; s++) {
                if (st[s] != NULL) MUI_DisposeObject(st[s]);
            }
            return NULL;
        }
    }
    if (b->text != NULL) {
        struct TagItem tt[] = {{UPA_Text_Contents, (ULONG)(uintptr_t)b->text}, {UPA_Text_Align, UPV_Text_Align_Centre}, {TAG_DONE, 0}};
        e->lab = AA_SIBLING(UP_NewText, "UP-Text.mcc", tt);
    }
    if (fl & MUIV_TheBar_ButtonFlag_Toggle) mode = MUIV_InputMode_Toggle;
    if (fl & MUIV_TheBar_ButtonFlag_Immediate) mode = MUIV_InputMode_Immediate;
    if (fl & MUIV_TheBar_ButtonFlag_NoClick) mode = MUIV_InputMode_None;
    e->grp = MUI_NewObject((char*)MUIC_Group, MUIA_Group_LayoutHook, (ULONG)&d->hook, MUIA_KnowsDisabled, TRUE, MUIA_Group_Child, (ULONG)e->img,
                           e->lab != NULL ? MUIA_Group_Child : TAG_IGNORE, (ULONG)e->lab, TAG_DONE);
    if (e->grp == NULL) {
        MUI_DisposeObject(e->img);
        if (e->lab != NULL) MUI_DisposeObject(e->lab);
        return NULL;
    }
    {
        struct TagItem pt[] = {{UPA_Panel_Tokens, (ULONG)(uintptr_t)mui_theme_tokens()},
                               {UPA_Panel_Role, UPV_Panel_Role_Raised},
                               {UPA_Panel_Button, TRUE},
                               {MUIA_InputMode, mode},
                               {MUIA_ShortHelp, (ULONG)(uintptr_t)b->help},
                               {MUIA_CycleChain, 1},
                               {MUIA_Group_Spacing, 0}, /* keeps the group's own spacing too */
                               {TAG_DONE, 0}};
        e->o = AA_SIBLING(UP_NewPanel, "UP-Panel.mcc", pt);
    }
    if (e->o == NULL) {
        MUI_DisposeObject(e->grp);
        return NULL;
    }
    DoMethod(e->o, OM_ADDMEMBER, (ULONG)e->grp); /* not as a creation tag: a failed panel may or may not have taken the child */
    e->btn = e->o;
    e->psel = st[1] != NULL ? 1 : 0;
    e->pdis = st[2] != NULL ? e->psel + 1 : 0;
    aatb_layout(d, e, 0);
    SetAttrs(e->o, MUIA_Disabled, (fl & MUIV_TheBar_ButtonFlag_Disabled) ? TRUE : FALSE, MUIA_Selected,
             (fl & MUIV_TheBar_ButtonFlag_Selected) ? TRUE : FALSE, MUIA_ShowMe,
             (fl & (MUIV_TheBar_ButtonFlag_Hide | MUIV_TheBar_ButtonFlag_Sleep)) ? FALSE : TRUE, TAG_DONE);
    return e->o;
}

/* Adds one entry; live tells whether the group needs InitChange/ExitChange around it. */
static int aatb_add(Object* obj, aatb_data* d, struct MUIS_TheBar_Button* b, int live) {
    aatb_ent e;
    Object* o;
    memset(&e, 0, sizeof e);
    if (b->img == MUIV_TheBar_ImageSpacer || (b->img == MUIV_TheBar_BarSpacer && (d->rmsp & MUIV_TheBar_RemoveSpacers_Bar)) ||
        (b->img == MUIV_TheBar_ButtonSpacer && (d->rmsp & MUIV_TheBar_RemoveSpacers_Button)) || !aa_grow((void**)&d->e, &d->cap, d->n + 1, sizeof(aatb_ent))) {
        return 0;
    }
    if ((o = aatb_button(d, b, &e)) == NULL) {
        aatb_free(&e);
        return 0;
    }
    e.o = o;
    e.id = b->img == MUIV_TheBar_BarSpacer || b->img == MUIV_TheBar_ButtonSpacer ? AATB_SPACER : b->ID;
    e.spc = e.id == AATB_SPACER ? b->img : 0;
    e.excl = b->exclude;
    e.dis = (b->flags & MUIV_TheBar_ButtonFlag_Disabled) != 0;
    if (live) DoMethod(obj, MUIM_Group_InitChange);
    DoMethod(obj, OM_ADDMEMBER, (ULONG)o);
    if (live) DoMethod(obj, MUIM_Group_ExitChange);
    aatb_page(&e); /* here, as a disabled bar disables a new member without notify */
    if (e.psel != 0 || e.pdis != 0) {
        DoMethod(e.btn, MUIM_Notify, MUIA_Selected, MUIV_EveryTime, (ULONG)obj, 2, AATB_Page, (ULONG)e.btn);
        DoMethod(e.btn, MUIM_Notify, MUIA_Disabled, MUIV_EveryTime, (ULONG)obj, 2, AATB_Page, (ULONG)e.btn);
    }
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
    aatb_free(&d->e[i]);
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
        if (k != i && d->e[k].id < 32 && (m & (1UL << d->e[k].id))) {
            SetAttrs(d->e[k].btn, MUIA_NoNotify, TRUE, MUIA_Selected, FALSE, TAG_DONE);
            aatb_page(&d->e[k]); /* NoNotify skips AATB_Page */
        }
    }
}

/* Puts the members in d->e order behind the grip bar; the caller wraps it in InitChange/ExitChange. */
static ULONG aatb_order(Object* obj, aatb_data* d) {
    ULONG* sm = AllocVec((ULONG)(d->n + 3) * sizeof(ULONG), MEMF_ANY);
    LONG i, j = 0;
    if (sm == NULL) return FALSE;
    sm[j++] = MUIM_Group_Sort;
    if (d->drag != NULL) sm[j++] = (ULONG)d->drag;
    for (i = 0; i < d->n; i++) sm[j++] = (ULONG)d->e[i].o;
    sm[j] = 0;
    DoMethodA(obj, (Msg)sm);
    FreeVec(sm);
    return TRUE;
}

/* MUIM_TheBar_Sort: obj[] lists button IDs ending in -1; listed ones go first in that order, the rest keep their order after them. */
static ULONG aatb_sort(Object* obj, aatb_data* d, const LONG* ids) {
    aatb_ent* t;
    LONG i, k = 0, j;
    ULONG r;
    if (d->n == 0) return TRUE;
    if ((t = AllocVec((ULONG)d->n * sizeof(aatb_ent), MEMF_ANY)) == NULL) return FALSE;
    for (; *ids != -1; ids++) {
        if ((j = aatb_index(d, (ULONG)*ids)) >= 0 && d->e[j].o != NULL) t[k++] = d->e[j], d->e[j].o = NULL;
    }
    for (i = 0; i < d->n; i++) {
        if (d->e[i].o != NULL) t[k++] = d->e[i];
    }
    memcpy(d->e, t, (size_t)d->n * sizeof(aatb_ent));
    FreeVec(t);
    DoMethod(obj, MUIM_Group_InitChange);
    r = aatb_order(obj, d);
    DoMethod(obj, MUIM_Group_ExitChange);
    return r;
}

static Object* aatb_grip(void) {
    struct TagItem gt[] = {{MUIA_Rectangle_VBar, TRUE}, {MUIA_FixWidth, 6}, {MUIA_Weight, 0}, {TAG_DONE, 0}};
    return AA_SIBLING(UP_NewRectangle, "UP-Rectangle.mcc", gt);
}

/* After a ViewMode/LabelPos/DragBar set: every button re-laid out, the grip bar added first or removed. */
static void aatb_relayout(Object* obj, aatb_data* d, int drag) {
    LONG i;
    for (i = 0; i < d->n; i++) aatb_layout(d, &d->e[i], 1);
    if (drag == (d->drag != NULL)) return;
    DoMethod(obj, MUIM_Group_InitChange);
    if (drag && (d->drag = aatb_grip()) != NULL) {
        DoMethod(obj, OM_ADDMEMBER, (ULONG)d->drag);
        aatb_order(obj, d);
    } else if (!drag) {
        DoMethod(obj, OM_REMMEMBER, (ULONG)d->drag);
        MUI_DisposeObject(d->drag);
        d->drag = NULL;
    }
    DoMethod(obj, MUIM_Group_ExitChange);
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

/* TheBar tags beyond images, view and drag bar: kept values, then the acted ones; returns whether the buttons need a relayout. */
static int aatb_tags(Object* obj, aatb_data* d, struct TagItem* tags) {
    struct TagItem* t;
    LONG i;
    int re = 0;
    while ((t = NextTagItem(&tags)) != NULL) {
        if ((i = tb_slot(t->ti_Tag)) >= 0) d->k[i] = t->ti_Data;
        switch (t->ti_Tag) {
        case MUIA_TheBar_TextOnly:
            if (t->ti_Data) re |= d->view != MUIV_TheBar_ViewMode_Text, d->view = MUIV_TheBar_ViewMode_Text;
            break;
        case MUIA_TheBar_Appearance: {
            const struct MUIS_TheBar_Appearance* a = (const struct MUIS_TheBar_Appearance*)t->ti_Data;
            if (a == NULL) break;
            re |= d->view != a->viewMode || d->labelpos != a->labelPos;
            d->view = a->viewMode, d->labelpos = a->labelPos, d->app.flags = a->flags;
            break;
        }
        case MUIA_TheBar_RemoveSpacers: /* also drops the spacers already in the bar (owner 2026-12-02) */
            d->rmsp = t->ti_Data;
            for (i = d->n - 1; i >= 0; i--) {
                if (d->e[i].id == AATB_SPACER && (((d->rmsp & MUIV_TheBar_RemoveSpacers_Bar) && d->e[i].spc == MUIV_TheBar_BarSpacer) ||
                                                  ((d->rmsp & MUIV_TheBar_RemoveSpacers_Button) && d->e[i].spc == MUIV_TheBar_ButtonSpacer))) {
                    aatb_drop(obj, d, i);
                }
            }
            break;
        case MUIA_TheBar_HorizSpacing: SetAttrs(obj, MUIA_Group_HorizSpacing, t->ti_Data, TAG_DONE); break;
        case MUIA_TheBar_VertSpacing: SetAttrs(obj, MUIA_Group_VertSpacing, t->ti_Data, TAG_DONE); break;
        }
    }
    return re;
}

static ULONG aatb_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    static const Tag ti[3] = {MUIA_TheBar_Images, MUIA_TheBar_SelImages, MUIA_TheBar_DisImages};
    static const Tag tp[3] = {MUIA_TheBar_Pics, MUIA_TheBar_SelPics, MUIA_TheBar_DisPics};
    static const Tag tf[3] = {MUIA_TheBar_Strip, MUIA_TheBar_SelStrip, MUIA_TheBar_DisStrip};
    static const Tag tb[3] = {MUIA_TheBar_StripBrush, MUIA_TheBar_SelStripBrush, MUIA_TheBar_DisStripBrush};
    struct TagItem* tags = msg->ops_AttrList;
    ULONG cols = GetTagData(MUIA_TheBar_Columns, 0, tags), rows = GetTagData(MUIA_TheBar_Rows, 0, tags);
    struct TagItem gt[] = {{MUIA_Group_Horiz, TRUE},
                           {MUIA_Group_Spacing, 2},
                           {MUIA_KnowsDisabled, TRUE}, /* the buttons show it */
                           {GetTagData(MUIA_TheBar_Frame, FALSE, tags) ? MUIA_Frame : TAG_IGNORE, MUIV_Frame_Group},
                           {cols != 0 ? MUIA_Group_Columns : TAG_IGNORE, cols},
                           {cols == 0 && rows != 0 ? MUIA_Group_Rows : TAG_IGNORE, rows},
                           {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    LONG i;
    struct opSet sup = *msg;
    struct MUIS_TheBar_Button *b, *b0;
    aatb_data* d;
    int s;
    sup.ops_AttrList = gt;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&sup);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->hook.h_Entry = (__typeof__(d->hook.h_Entry))(void (*)(void))HookEntry;
    d->hook.h_SubEntry = (__typeof__(d->hook.h_SubEntry))(void (*)(void))aatb_pair;
    d->hook.h_Data = d;
    d->view = GetTagData(MUIA_TheBar_ViewMode, MUIV_TheBar_ViewMode_TextGfx, tags);
    d->labelpos = GetTagData(MUIA_TheBar_LabelPos, MUIV_TheBar_LabelPos_Bottom, tags);
    d->drawer = (STRPTR)(uintptr_t)GetTagData(MUIA_TheBar_PicsDrawer, 0, tags);
    for (i = 0; i < (LONG)(sizeof tb_kept / sizeof tb_kept[0]); i++) d->k[i] = tb_kept[i][1];
    aatb_tags(obj, d, tags); /* before the buttons: RemoveSpacers, TextOnly and Appearance shape them */
    b0 = (struct MUIS_TheBar_Button*)(uintptr_t)GetTagData(MUIA_TheBar_Buttons, 0, tags);
    for (b = b0; b != NULL && b->img != MUIV_TheBar_End; b++) d->cols += b->img != MUIV_TheBar_BarSpacer; /* TheBar: one cell per button */
    d->cols = (LONG)GetTagData(MUIA_TheBar_StripCols, (ULONG)d->cols, tags);
    d->rows = (LONG)GetTagData(MUIA_TheBar_StripRows, 1, tags);
    d->hs = (LONG)GetTagData(MUIA_TheBar_StripHSpace, 1, tags);
    d->vs = (LONG)GetTagData(MUIA_TheBar_StripVSpace, 1, tags);
    for (s = 0; s < 3; s++) {
        d->imgs[s] = (struct MUIS_TheBar_Brush**)(uintptr_t)GetTagData(ti[s], 0, tags);
        d->pics[s] = (STRPTR*)(uintptr_t)GetTagData(tp[s], 0, tags);
        d->strip[s] = (struct MUIS_TheBar_Brush*)(uintptr_t)GetTagData(tb[s], 0, tags);
        aatb_load(&d->own[s], (STRPTR)(uintptr_t)GetTagData(tf[s], 0, tags));
    }
    if (GetTagData(MUIA_TheBar_DragBar, FALSE, tags) && (d->drag = aatb_grip()) != NULL) DoMethod(obj, OM_ADDMEMBER, (ULONG)d->drag);
    for (b = b0; b != NULL && b->img != MUIV_TheBar_End; b++) aatb_add(obj, d, b, 0);
    return (ULONG)obj;
}

static ULONG aatb_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    aatb_data* d;
    Object* o;
    switch (msg->MethodID) {
    case OM_NEW:
        return aatb_new(cl, obj, (struct opSet*)msg);
    case OM_SET: {
        struct TagItem *tags = ((struct opSet*)msg)->ops_AttrList, *t;
        int re = 0, drag;
        d = INST_DATA(cl, obj);
        drag = d->drag != NULL;
        while ((t = NextTagItem(&tags)) != NULL) {
            switch (t->ti_Tag) {
            case MUIA_TheBar_ViewMode: re |= d->view != t->ti_Data, d->view = t->ti_Data; break;
            case MUIA_TheBar_LabelPos: re |= d->labelpos != t->ti_Data, d->labelpos = t->ti_Data; break;
            case MUIA_TheBar_DragBar: re |= drag != (t->ti_Data != 0), drag = t->ti_Data != 0; break;
            }
        }
        re |= aatb_tags(obj, d, ((struct opSet*)msg)->ops_AttrList);
        if (re) aatb_relayout(obj, d, drag);
        if ((t = FindTagItem(MUIA_Disabled, ((struct opSet*)msg)->ops_AttrList)) != NULL && !t->ti_Data) {
            /* the Group hands MUIA_Disabled FALSE to every child: re-disable the buttons that are disabled on their own.
             * FALSE first: OpenMUI counts each TRUE in the picture and label, so a second TRUE would outlive the next FALSE */
            ULONG r = DoSuperMethodA(cl, obj, msg);
            LONG i;
            for (i = 0; i < d->n; i++) {
                SetAttrs(d->e[i].btn, MUIA_Disabled, FALSE, TAG_DONE);
                if (d->e[i].dis) SetAttrs(d->e[i].btn, MUIA_Disabled, TRUE, TAG_DONE);
            }
            return r;
        }
        break;
    }
    case OM_GET: {
        struct opGet* g = (struct opGet*)msg;
        d = INST_DATA(cl, obj);
        if (g->opg_AttrID == MUIA_TheBar_ViewMode) return *g->opg_Storage = d->view, TRUE;
        if (g->opg_AttrID == MUIA_TheBar_LabelPos) return *g->opg_Storage = d->labelpos, TRUE;
        if (g->opg_AttrID == MUIA_TheBar_DragBar) return *g->opg_Storage = d->drag != NULL, TRUE;
        if (g->opg_AttrID == MUIA_TheBar_Appearance) {
            d->app.viewMode = d->view, d->app.labelPos = d->labelpos;
            return *g->opg_Storage = (ULONG)(uintptr_t)&d->app, TRUE;
        }
        if (tb_slot(g->opg_AttrID) >= 0) return *g->opg_Storage = d->k[tb_slot(g->opg_AttrID)], TRUE;
        break;
    }
    case OM_DISPOSE: { /* the group disposes the children; only the side buffers are ours (a disposed image does not draw) */
        LONG i;
        int s;
        d = INST_DATA(cl, obj);
        for (i = 0; i < d->n; i++) aatb_free(&d->e[i]);
        for (s = 0; s < 3; s++) {
            if (d->own[s].data != NULL) FreeVec(d->own[s].data);
        }
        if (d->e != NULL) FreeVec(d->e);
        break;
    }
    case AATB_Pick:
        aatb_pick(INST_DATA(cl, obj), ((ULONG*)msg)[1]);
        return 0;
    case AATB_Page: {
        LONG i;
        d = INST_DATA(cl, obj);
        for (i = 0; i < d->n; i++) {
            if (d->e[i].btn == (Object*)(uintptr_t)((ULONG*)msg)[1]) aatb_page(&d->e[i]);
        }
        return 0;
    }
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
    case MUIM_TheBar_NoNotifySetAttr: { /* TheBar applies the exclude mask on a Selected set, with or without notify */
        struct MUIP_TheBar_SetAttr* m = (struct MUIP_TheBar_SetAttr*)msg;
        Tag a = aatb_attr(m->attr);
        ULONG v = a == MUIA_ShowMe ? !m->value : m->value;
        d = INST_DATA(cl, obj);
        o = aatb_find(d, m->ID);
        if (o == NULL || a == 0) return FALSE;
        if (a == MUIA_Disabled) {
            ULONG bar = FALSE, now = FALSE;
            d->e[aatb_index(d, m->ID)].dis = v != 0;
            /* a disabled bar keeps every button grey; the saved state applies when the bar is enabled */
            GetAttr(MUIA_Disabled, obj, &bar);
            if (bar) return TRUE;
            GetAttr(MUIA_Disabled, o, &now);
            if ((now != 0) == (v != 0)) return TRUE; /* a repeated TRUE would count twice, see OM_SET */
        }
        SetAttrs(o, MUIA_NoNotify, msg->MethodID == MUIM_TheBar_NoNotifySetAttr, a, v, TAG_DONE);
        aatb_page(&d->e[aatb_index(d, m->ID)]); /* NoNotify skips AATB_Page */
        if (a == MUIA_Selected && v) aatb_pick(d, m->ID);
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
    case MUIM_TheBar_AddSpacer: {
        struct MUIP_TheBar_AddSpacer* m = (struct MUIP_TheBar_AddSpacer*)msg;
        struct MUIS_TheBar_Button b;
        memset(&b, 0, sizeof b);
        b.img = m->type, b.ID = m->ID;
        return (ULONG)aatb_add(obj, INST_DATA(cl, obj), &b, 1);
    }
    case MUIM_TheBar_Rebuild:
        d = INST_DATA(cl, obj);
        aatb_relayout(obj, d, d->drag != NULL);
        return TRUE;
    case MUIM_TheBar_KillNotify: {
        struct MUIP_TheBar_KillNotify* m = (struct MUIP_TheBar_KillNotify*)msg;
        if ((o = aatb_find(INST_DATA(cl, obj), m->ID)) == NULL) return FALSE;
        return m->dest != NULL ? DoMethod(o, MUIM_KillNotifyObj, m->attr, (ULONG)(uintptr_t)m->dest) : DoMethod(o, MUIM_KillNotify, m->attr);
    }
    case MUIM_TheBar_DeActivate:   /* no keyboard-active button to drop: UP-Thebar buttons take focus through the cycle chain */
    case MUIM_TheBar_GetDragImage: /* no bar drag: NULL tells the caller there is no image */
        return 0;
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
