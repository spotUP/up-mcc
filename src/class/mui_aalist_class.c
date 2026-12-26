/* Selecta_AAList (I667i, design section 3.6). Same dispatcher pattern as mui_aacycle_class.c. Row maths, keys and colours come from
 * map/mui_aa.c (mui_aa_list_*); drawn with aa_round_fill / aa_text and held pens; no colour literal, no ObtainBestPen. The group built by
 * mui_aalist_new pairs the list with an AAScroller; the two are kept in step with MUIM_Notify one way and set with MUIA_NoNotify the other. */
#include "mui_aalist_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <devices/inputevent.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "map/mui_icons.h"
#include "mui_aa_draw.h"
#include "mui_aa_trace.h"
#include "mui_aascroller_class.h"
#include "map/mui_aalistsel.h"
#include "map/up_entries.h"

#define AAL_TEXT_CAP 160
#define AAL_WHEEL_UP 0x7A
#define AAL_WHEEL_DOWN 0x7B
#define AAL_WHEEL_STEP 3
#define AAL_DRAG_DIST 3 /* MUI 3.8's default drag autostart distance, in pixels */
#ifndef MUIM_DoDrag
#define MUIM_DoDrag 0x804216bb /* private in MUI 3.8, public from MUI 4 (V20); OpenMUI has it */
#endif
#ifndef MUIM_CreateDragImage /* V18, undocumented in the MUI 3.8 headers; layouts as Zune area.h */
#define MUIM_CreateDragImage 0x8042eb6f
#define MUIM_DeleteDragImage 0x80423037
struct MUI_DragImage {
    struct BitMap* bm;
    WORD width, height; /* exact size of bm */
    WORD touchx, touchy; /* pointer position relative to bm */
    ULONG flags;
};
struct MUIP_CreateDragImage {
    ULONG MethodID;
    LONG touchx, touchy;
    ULONG flags;
};
struct MUIP_DeleteDragImage {
    ULONG MethodID;
    struct MUI_DragImage* di;
};
#endif

typedef struct aalist_data {
    long count, active, first, hover, vis, picked;
    long dirty[2]; /* rows a hover change repaints alone (-1: none); MADF_DRAWUPDATE paints only these, never the list erase */
    struct Hook *row, *cell; /* UPA_List_RowHook, UPA_List_CellHook (owned by the caller) */
    UP_ListColumns cols;
    long playing;
    int title, double_pick, no_select, keys_unfocused, raised, plain_cols; /* plain_cols: UPA_List_PlainColumns; raised: I1349 rows rest on the Raised token (popup body) */
    ULONG last_s, last_m;
    long last_row;
    int max_rows; /* UPA_List_MaxRows as given, 0 = absent (mui_aa_list_rows applies the default) */
    Object* scroller;
    int bar_on;   /* MUIA_ShowMe last asked of the scroller */
    up_list_t m;
    int title_h; /* height of the title row in this object's font, set in setup */
    mui_aa_list_act_t act;                 /* I1542: row action icon box, private (up_list_t is public and stays unchanged) */
    int act_icon[UP_LIST_ROW_ACTS], nacts; /* I1542: UPA_List_RowActs resolved to icon indices (-1 = no baked body) */
    long row_act;                          /* UPA_List_RowAct: the last icon clicked */
    aa_ctx aa;
    int shown; /* MUIM_Show seen, MUIM_Hide not yet (AA_SHOWN_CASES); outside aa_ctx, whose ABI 2 layout is frozen */
    struct MUI_EventHandlerNode ehn;
    int cw[UP_LIST_COLS]; /* column widths of the last draw, for UPA_List_ClickColumn */
    long multi, click_col, def_col, drag_type, dclick; /* UPA_List_MultiSelect, ClickColumn, DefClickColumn, DragType, DoubleClick */
    uint32_t* sel; /* multi-select bitset (mui_aalistsel.h), sel_rows rows; NULL when MultiSelect is None or out of memory */
    long sel_rows;
    ULONG dis; /* UPA_List_Disabled: bit i = row i */
    int drag_armed, drag_x, drag_y; /* DragType Immediate: a row press waiting for AAL_DRAG_DIST of travel */
    /* MUI List entry model (MUIM_List_*, MUIA_List_*): on when neither UPA_List_RowHook nor CellHook is given; cell then is &ehook */
    int mui, con_str, own_pool, quiet;
    void** ent; /* FreeVec-owned, ecap slots, n entries */
    LONG ecap, inspos;
    long n; /* long, not LONG: up_ent_put/up_ent_take take long* */
    struct Hook ehook;
    struct Hook *con, *des, *disp, *cmp; /* caller's MUIA_List_*Hook */
    APTR pool;
    STRPTR fmt;
    ULONG title_v; /* MUIA_List_Title: TRUE, or the title string of a list without DisplayHook */
    int drag_sort;    /* MUIA_List_DragSortable: a row dragged onto this list moves to the drop row */
    LONG drop_y;      /* UPA_List_DropY: window y of the last own-row drop on a row-hook list */
    long drop_mark;   /* MUIA_List_DropMark: the row a sortable drag would land on, -1 when no drag is over the list */
    long title_click; /* UPA_List_TitleClick: column of the last title row click, -1 none */
    struct MUI_DragImage* drag_img; /* our one-row drag image while a drag runs; any other image belongs to the superclass */
} aalist_data;

static int aalist_drags(const aalist_data* d) {
    return d->drag_type != UPV_List_DragType_None || d->drag_sort;
}

static int aalist_dis(const aalist_data* d, long row) {
    return mui_aa_list_row_state(d->dis, row, 0, -1) == MUI_AA_DISABLED;
}

static int aalist_is_sel(const aalist_data* d, long row) {
    return row == d->active || (row < d->sel_rows && up_sel_op(d->sel, row, UPV_List_Select_Ask));
}

/* Resize the bitset to count rows, keeping the bits of the rows that stay; on no memory the old one stays (sel_rows bounds it). */
static void aalist_sel_size(aalist_data* d, long count) {
    uint32_t* s;
    if (d->multi == UPV_List_MultiSelect_None || (s = AllocVec((ULONG)UP_SEL_WORDS(count) * 4 + 4, MEMF_CLEAR)) == NULL) {
        return;
    }
    if (d->sel != NULL) {
        up_sel_copy(s, count, d->sel, d->sel_rows);
        FreeVec(d->sel);
    }
    d->sel = s;
    d->sel_rows = count;
}

/* Row colours of this list: the shared mapping, with the resting face on the Raised token when the list sits in a Raised popup (I1349). */
static void aalist_row_rgb(const aalist_data* d, int st, int playing, uint32_t* face, uint32_t* text) {
    mui_aa_list_row_rgb(d->aa.tok, st, playing, face, text);
    if (face != NULL && d->raised && (st == MUI_AA_NORMAL || st == MUI_AA_DISABLED)) {
        *face = d->aa.tok[SEL_GUI_TOKEN_SURFACE_HOVER]; /* rows rest on the Popup body, one step above Raised */
    } else if (face != NULL && d->raised && st == MUI_AA_HOVER) {
        *face = d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED];
    }
}

static struct MUI_CustomClass* g_list_class;
static uint32_t g_list_made;

typedef struct aalist_fit {
    aalist_data* d;
    Object* self;
} aalist_fit;

/* Width callback of mui_aa_text_fit: the ink width of the first len bytes in the object's font. */
static int aalist_width(void* ctx, const char* s, int len) {
    aalist_fit* f = (aalist_fit*)ctx;
    char buf[AAL_TEXT_CAP];
    if (len >= AAL_TEXT_CAP) {
        len = AAL_TEXT_CAP - 1;
    }
    memcpy(buf, s, (size_t)len);
    buf[len] = '\0';
    return aa_text_width(&f->d->aa, f->self, buf);
}

/* I1542: take a NULL-terminated name array (UPA_List_RowActs); NULL clears the strip. */
static void aalist_set_acts(aalist_data* d, const char* const* names) {
    d->nacts = 0;
    while (names != NULL && names[d->nacts] != NULL && d->nacts < UP_LIST_ROW_ACTS) {
        d->act_icon[d->nacts] = mui_icon_index(names[d->nacts]);
        d->nacts++;
    }
}

/* List-relative x where the row action strip ends (right pad), or -1 when there is no strip or it does not fit beside the first column's pad. */
static int aalist_act_right(Object* obj, const aalist_data* d) {
    int right = _mwidth(obj) - d->m.pad_x;
    if (d->nacts < 1 || mui_aa_list_act_x(&d->act, right, d->nacts, 0) - d->act.gap < 2 * d->m.pad_x) {
        return -1;
    }
    return right;
}

static int aalist_title_h(const aalist_data* d) {
    return d->title ? d->title_h : 0;
}

static int aalist_visible(Object* obj, const aalist_data* d) {
    return mui_aa_list_visible(&d->m, _mheight(obj) - aalist_title_h(d));
}

static const char* aalist_text(const aalist_data* d, long row, int col) {
    UP_ListCell cell;
    const char* s = NULL;
    cell.row = row;
    cell.col = col;
    if (d->cell != NULL) {
        s = (const char*)(uintptr_t)CallHookA(d->cell, NULL, &cell);
    } else if (col == 0 && d->row != NULL) {
        s = (const char*)(uintptr_t)CallHookA(d->row, NULL, &cell);
    }
    return s != NULL ? s : "";
}

/* Before the window opens: the scroller shows only when the rows pass the default height, else its 4-thumb default height stretches a short
 * list and draws empty rows. aalist_sync_scroller corrects it from the real face height once laid out. */
static void aalist_bar_init(aalist_data* d) {
    long min_rows, def_rows;
    mui_aa_list_rows(d->count, d->max_rows, d->raised, &min_rows, &def_rows);
    d->bar_on = d->count > def_rows;
    if (d->scroller != NULL) {
        SetAttrs(d->scroller, MUIA_ShowMe, (ULONG)d->bar_on, TAG_DONE);
    }
}

/* Keep the number of visible rows and tell the scroller, if there is one, the window of rows (no notification back: the scroller only
 * reports user drags). Without the count a list made by name, which has no scroller, went back to its active row on every draw. */
static void aalist_sync_scroller(Object* obj, aalist_data* d) {
    if (!aa_live(obj)) {
        return;
    }
    d->vis = aalist_visible(obj, d);
    if (d->scroller != NULL) {
        SetAttrs(d->scroller, MUIA_NoNotify, TRUE, UPA_Scroller_Visible, (ULONG)d->vis, UPA_Scroller_Entries, (ULONG)d->count, UPA_Scroller_First, (ULONG)d->first, TAG_DONE);
        if ((d->count > d->vis) != d->bar_on) {
            /* the scroller shows while rows pass the face, as UP-Scrollgroup's bar (D6); ShowMe relayouts the group, so it runs after this
             * layout or draw, not inside it */
            d->bar_on = d->count > d->vis;
            DoMethod(_app(obj), MUIM_Application_PushMethod, (ULONG)(uintptr_t)d->scroller, 3, MUIM_Set, MUIA_ShowMe, (ULONG)d->bar_on);
        }
    }
}

static ULONG aalist_setup(struct IClass* cl, Object* obj, Msg msg) {
    aalist_data* d = INST_DATA(cl, obj);
    int st;
    uint32_t face, text;
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    up_list_metrics(d->aa.font_px, d->aa.aspect_q8, &d->m);
    d->title_h = mui_aa_list_title_h(&d->m, (int)_font(obj)->tf_YSize, (int)_font(obj)->tf_Baseline);
    mui_aa_list_act_metrics(d->aa.font_px, d->aa.aspect_q8, aa_text_height(&d->aa, obj), &d->act);
    for (st = MUI_AA_NORMAL; st <= MUI_AA_SELECTED; st++) {
        if (st == MUI_AA_PRESSED) {
            continue;
        }
        aalist_row_rgb(d, st, 0, &face, &text);
        aa_hold(&d->aa, face);
        aa_hold(&d->aa, text);
    }
    mui_aa_list_row_rgb(d->aa.tok, MUI_AA_NORMAL, 1, NULL, &text);
    aa_hold(&d->aa, text);
    mui_aa_list_header_rgb(d->aa.tok, &text, &face);
    aa_hold(&d->aa, text);
    aa_hold(&d->aa, face);
    d->hover = -1;
    d->dirty[0] = d->dirty[1] = -1;
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS | IDCMP_RAWKEY;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aalist_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aalist_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aalist_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aalist_data* d = INST_DATA(cl, obj);
    long min_rows, def_rows;
    int h, def = 2 * d->m.pad_x + 120;
    mui_aa_list_rows(d->count, d->max_rows, d->raised, &min_rows, &def_rows);
    h = 2 * d->m.pad_y + aalist_title_h(d) + (int)def_rows * d->m.row_h;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (d->raised) { /* a popup body (menu, cycle, popstring) opens as wide as its widest cell per column, so no item text is cut */
        int c, n = d->cols.n < 1 ? 1 : d->cols.n, w[UP_LIST_COLS], cw;
        long r;
        for (c = 0; c < n; c++) {
            w[c] = d->cols.n >= 1 && d->cols.sample[c] != NULL ? aa_text_width(&d->aa, obj, d->cols.sample[c]) : 0;
            /* shortcut: rows past 256 are not measured, a longer popup list may cut a later wider row; measure all if one appears */
            for (r = 0; (d->cols.n < 1 || d->cols.weight[c] > 0) && r < d->count && r < 256; r++) {
                cw = aa_text_width(&d->aa, obj, aalist_text(d, r, c));
                w[c] = cw > w[c] ? cw : w[c];
            }
        }
        cw = mui_aa_list_content_w(&d->m, n, w);
        def = cw > def ? cw : def;
    }
    msg->MinMaxInfo->MinWidth += 2 * d->m.pad_x + 40;
    msg->MinMaxInfo->DefWidth += def;
    msg->MinMaxInfo->MaxWidth = MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += 2 * d->m.pad_y + aalist_title_h(d) + (int)min_rows * d->m.row_h;
    msg->MinMaxInfo->DefHeight += h;
    msg->MinMaxInfo->MaxHeight = MUI_MAXMAX;
    return 0;
}

/* One row at y: the highlight or the plain face, the column dividers, the cell texts. erase: a single-row repaint first clears the row to the
 * list face (the full draw has erased the whole list already), so no old highlight or text stays under the new one. */
static void aalist_draw_row(Object* obj, aalist_data* d, struct RastPort* rp, long row, int l, int w, int y, int n, const int* cw, int th, int erase) {
    int c, st = mui_aa_list_row_state(d->dis, row, aalist_is_sel(d, row), d->hover);
    uint32_t face, text, muted, divider, base;
    aalist_row_rgb(d, MUI_AA_NORMAL, 0, &base, &text);
    mui_aa_list_header_rgb(d->aa.tok, &muted, &divider);
    aalist_row_rgb(d, st, row == d->playing, &face, &text);
    if (erase) {
        aa_round_fill(&d->aa, rp, l + 2, y, w - 4, d->m.row_h, 0, base);
        for (c = 1; c < n; c++) {
            aa_round_fill(&d->aa, rp, l + mui_aa_list_col_x(&d->m, c, cw) - d->m.gap - 1, y, 1, d->m.row_h, 0, divider);
        }
    }
    if (st == MUI_AA_HOVER || st == MUI_AA_SELECTED) {
        aa_round_fill(&d->aa, rp, l + 2, y, w - 4, d->m.row_h, d->m.radius, face);
        for (c = 1; c < n; c++) { /* the column dividers stay visible over the row highlight */
            aa_round_fill(&d->aa, rp, l + mui_aa_list_col_x(&d->m, c, cw) - d->m.gap - 1, y, 1, d->m.row_h, 0, divider);
        }
    }
    for (c = 0; c < n; c++) {
        aalist_fit fit;
        char buf[AAL_TEXT_CAP];
        uint32_t col = mui_aa_list_col_muted(c, st == MUI_AA_DISABLED, d->plain_cols) ? muted : text;
        fit.d = d;
        fit.self = obj;
        mui_aa_text_fit(aalist_text(d, row, c), cw[c], aalist_width, &fit, buf, (int)sizeof buf);
        aa_text(&d->aa, obj, rp, l + mui_aa_list_col_x(&d->m, c, cw), y + (d->m.row_h - th) / 2, buf, col, face);
    }
    if (row == d->hover && aalist_act_right(obj, d) >= 0) { /* I1542: the action strip on the hover row only, as Mac row_acts_draw */
        int right = aalist_act_right(obj, d), x0 = mui_aa_list_act_x(&d->act, right, d->nacts, 0) - d->act.gap, a;
        aa_round_fill(&d->aa, rp, l + x0, y, right - x0, d->m.row_h, 0, face); /* covers the cell text under the strip */
        for (a = 0; a < d->nacts; a++) {
            aa_icon(&d->aa, rp, d->act_icon[a], NULL, l + mui_aa_list_act_x(&d->act, right, d->nacts, a), y + (d->m.row_h - d->act.h) / 2, d->act.px,
                    d->act.h, face, muted);
        }
    }
}

/* The drop mark of a sortable drag: an accent line on the edge of drop_mark the moved row lands next to (MUIM_List_Move). */
static void aalist_draw_mark(aalist_data* d, struct RastPort* rp, int l, int w, int y, long vis) {
    long r = d->drop_mark;
    if (r < d->first || r >= d->first + vis || r >= d->count) {
        return;
    }
    y += (int)(r - d->first) * d->m.row_h + (r > d->active ? d->m.row_h - 2 : 0);
    aa_round_fill(&d->aa, rp, l, y, w, 2, 0, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
}

static ULONG aalist_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aalist_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    long k, vis, row;
    int l, t, w, h, th, c, n, th_h, y0;
    int *cw = d->cw, fixed[UP_LIST_COLS];
    uint32_t face, text, muted, divider;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj);
    t = _mtop(obj);
    w = _mwidth(obj);
    h = _mheight(obj);
    vis = aalist_visible(obj, d);
    if (vis != d->vis) {
        d->first = mui_aa_list_scroll_to(d->first, vis, d->count, d->active);
        aalist_sync_scroller(obj, d);
    }
    th = aa_text_height(&d->aa, obj);
    n = d->cols.n < 1 ? 1 : d->cols.n;
    th_h = aalist_title_h(d);
    y0 = t + d->m.pad_y;
    for (c = 0; c < n; c++) {
        fixed[c] = d->cols.weight[c] > 0 || d->cols.sample[c] == NULL ? 0 : aa_text_width(&d->aa, obj, d->cols.sample[c]);
    }
    if (d->cols.n < 1) {
        cw[0] = w - 2 * d->m.pad_x;
    } else {
        mui_aa_list_col_widths(&d->m, w, n, d->cols.weight, fixed, cw);
    }
    if (!(msg->flags & MADF_DRAWOBJECT) && (d->dirty[0] >= 0 || d->dirty[1] >= 0)) {
        /* A hover change repaints its two rows only: erasing and redrawing the whole list on every mouse move flickers. */
        for (k = 0; k < 2; k++) {
            row = d->dirty[k];
            if (row >= d->first && row < d->first + vis && row < d->count) {
                aalist_draw_row(obj, d, rp, row, l, w, y0 + th_h + (int)(row - d->first) * d->m.row_h, n, cw, th, 1);
            }
        }
        d->dirty[0] = d->dirty[1] = -1;
        aalist_draw_mark(d, rp, l, w, y0 + th_h, vis);
        return 0;
    }
    d->dirty[0] = d->dirty[1] = -1;
    aalist_row_rgb(d, MUI_AA_NORMAL, 0, &face, &text);
    mui_aa_list_header_rgb(d->aa.tok, &muted, &divider);
    aa_round_fill(&d->aa, rp, l, t, w, h, 0, face);
    if (d->title) {
        for (c = 0; c < n; c++) {
            aalist_fit fit;
            char buf[AAL_TEXT_CAP];
            fit.d = d;
            fit.self = obj;
            mui_aa_text_fit(aalist_text(d, -1, c), cw[c], aalist_width, &fit, buf, (int)sizeof buf);
            aa_text(&d->aa, obj, rp, l + mui_aa_list_col_x(&d->m, c, cw), y0 + (d->m.row_h - th) / 2, buf, muted, face);
        }
        aa_round_fill(&d->aa, rp, l, y0 + th_h - 1, w, 1, 0, divider);
    }
    for (c = 1; c < n; c++) {
        aa_round_fill(&d->aa, rp, l + mui_aa_list_col_x(&d->m, c, cw) - d->m.gap - 1, y0, 1, h - 2 * d->m.pad_y, 0, divider);
    }
    for (k = 0; k < vis && d->first + k < d->count; k++) {
        aalist_draw_row(obj, d, rp, d->first + k, l, w, y0 + th_h + (int)k * d->m.row_h, n, cw, th, 0);
    }
    aalist_draw_mark(d, rp, l, w, y0 + th_h, vis);
    return 0;
}

static void aalist_set_active(Object* obj, aalist_data* d, long a) {
    a = mui_aa_list_clamp_active(a, d->count);
    if (a != d->active) {
        long vis = aalist_visible(obj, d);
        set(obj, UPA_List_Active, (ULONG)a);
        set(obj, UPA_List_First, (ULONG)mui_aa_list_scroll_to(d->first, vis, d->count, a));
    }
}

static ULONG aalist_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aalist_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    int in, key = -1;
    long vis;
    ULONG act = 0;
    if (im == NULL) {
        return DoSuperMethodA(cl, obj, (Msg)msg);
    }
    in = aa_inside(d->shown, obj, im);
    vis = aalist_visible(obj, d);
    if (im->Class == IDCMP_MOUSEMOVE) {
        long hv;
        if (d->drag_armed && !(im->Qualifier & IEQUALIFIER_LEFTBUTTON)) {
            d->drag_armed = 0;
        }
        if (d->drag_armed && (im->MouseX - d->drag_x >= AAL_DRAG_DIST || d->drag_x - im->MouseX >= AAL_DRAG_DIST ||
                              im->MouseY - d->drag_y >= AAL_DRAG_DIST || d->drag_y - im->MouseY >= AAL_DRAG_DIST)) {
            d->drag_armed = 0; /* as MUI's List: the pressed row is UPA_List_Active, the drop target reads it from the source */
            d->hover = -1; /* MUIM_DoDrag takes the pointer: a kept hover index would light a second row once MUIM_List_Move shifts the rows */
            DoMethod(obj, MUIM_DoDrag, (ULONG)(d->drag_x - _left(obj)), (ULONG)(d->drag_y - _top(obj)), 0);
            return MUI_EventHandlerRC_Eat;
        }
        hv = in && !d->no_select ? mui_aa_list_row_at(&d->m, im->MouseY - _mtop(obj) - aalist_title_h(d), d->first, d->count) : -1;
        hv = aalist_dis(d, hv) ? -1 : hv;
        if (hv != d->hover) {
            d->dirty[0] = d->hover;
            d->dirty[1] = hv;
            d->hover = hv;
            aa_redraw(obj, MADF_DRAWUPDATE);
        }
        return 0;
    }
    if (im->Class == IDCMP_MOUSEBUTTONS) {
        if (im->Code == MENUDOWN || im->Code == MENUUP) {
            UPMS("list %s win=%lx popup-list=%ld", (ULONG)(im->Code == MENUDOWN ? "MENUDOWN" : "MENUUP"), (ULONG)im->IDCMPWindow, (ULONG)d->keys_unfocused);
        }
        if (im->Code == SELECTUP) {
            d->drag_armed = 0;
        }
        if (im->Code == MENUDOWN && d->keys_unfocused) { /* the right button cancels a popup list like Esc (a menu popup closes its bar) */
            set(obj, UPA_List_Cancelled, (ULONG)TRUE);
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == SELECTDOWN && in && d->title && im->MouseY - _mtop(obj) < d->m.pad_y + aalist_title_h(d)) {
            d->title_click = mui_aa_list_col_at(&d->m, im->MouseX - _mleft(obj), d->cols.n < 1 ? 1 : d->cols.n, d->cw);
            set(obj, UPA_List_TitleClick, (ULONG)d->title_click);
            return MUI_EventHandlerRC_Eat;
        }
        if (im->Code == SELECTDOWN && in && !d->no_select) {
            long r = mui_aa_list_row_at(&d->m, im->MouseY - _mtop(obj) - aalist_title_h(d), d->first, d->count);
            int right, ak;
            if (aalist_dis(d, r)) {
                return MUI_EventHandlerRC_Eat; /* a disabled row takes no click */
            }
            right = r >= 0 && r == d->hover ? aalist_act_right(obj, d) : -1;
            ak = right >= 0 ? mui_aa_list_act_at(&d->act, right, d->nacts, im->MouseX - _mleft(obj)) : -1;
            if (ak >= 0) { /* I1542: an action icon selects its row and reports the icon; never a Play by double click */
                aalist_set_active(obj, d, r);
                if (aa_live(obj)) {
                    set(_win(obj), MUIA_Window_ActiveObject, (ULONG)obj);
                }
                d->row_act = ak;
                set(obj, UPA_List_RowAct, (ULONG)ak);
                d->last_row = -1;
                return MUI_EventHandlerRC_Eat;
            }
            if (r >= 0) {
                int dbl = r == d->last_row && DoubleClick(d->last_s, d->last_m, im->Seconds, im->Micros);
                d->click_col = mui_aa_list_col_at(&d->m, im->MouseX - _mleft(obj), d->cols.n < 1 ? 1 : d->cols.n, d->cw);
                if (r < d->sel_rows) {
                    if (d->multi == UPV_List_MultiSelect_Always || (im->Qualifier & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT))) {
                        up_sel_op(d->sel, r, UPV_List_Select_Toggle);
                    } else { /* a plain click selects that row alone */
                        up_sel_copy(d->sel, d->sel_rows, d->sel, 0);
                        up_sel_op(d->sel, r, UPV_List_Select_On);
                    }
                    aa_redraw(obj, MADF_DRAWOBJECT);
                }
                aalist_set_active(obj, d, r);
                if (aa_live(obj)) { /* I1165: a click makes the list the active object, the keys then act on it alone */
                    set(_win(obj), MUIA_Window_ActiveObject, (ULONG)obj);
                }
                if (dbl || !d->double_pick) {
                    d->picked = r;
                    set(obj, UPA_List_Picked, (ULONG)r);
                }
                if (dbl) {
                    d->dclick = TRUE;
                    set(obj, UPA_List_DoubleClick, (ULONG)TRUE);
                }
                d->last_row = dbl ? -1 : r;
                d->last_s = im->Seconds;
                d->last_m = im->Micros;
                d->drag_armed = aalist_drags(d);
                d->drag_x = im->MouseX;
                d->drag_y = im->MouseY;
                return MUI_EventHandlerRC_Eat;
            }
        }
        return 0;
    }
    if (im->Class != IDCMP_RAWKEY || (im->Code & IECODE_UP_PREFIX)) {
        return 0;
    }
    if (aa_live(obj)) {
        GetAttr(MUIA_Window_ActiveObject, _win(obj), &act);
    }
    if (im->Code == AAL_WHEEL_UP || im->Code == AAL_WHEEL_DOWN) {
        if (in) {
            long nf = d->first + (im->Code == AAL_WHEEL_UP ? -AAL_WHEEL_STEP : AAL_WHEEL_STEP);
            nf = mui_aa_list_clamp_first(nf, vis, d->count);
            if (nf == d->first) {
                return 0; /* at the end of its way: the scroll group around it may have the wheel */
            }
            set(obj, UPA_List_First, (ULONG)nf);
            return MUI_EventHandlerRC_Eat;
        }
        return 0;
    }
    if (d->no_select || ((Object*)act != obj && !(d->keys_unfocused && act == 0))) { /* I1165: Up/Down act on the active object only, not on the one under the pointer */
        return 0;
    }
    switch (im->Code) {
    case 0x4C: key = MUI_AA_LIST_KEY_UP; break;
    case 0x4D: key = MUI_AA_LIST_KEY_DOWN; break;
    case 0x48: key = MUI_AA_LIST_KEY_PAGEUP; break;
    case 0x49: key = MUI_AA_LIST_KEY_PAGEDOWN; break;
    case 0x70: key = MUI_AA_LIST_KEY_HOME; break;
    case 0x71: key = MUI_AA_LIST_KEY_END; break;
    case 0x45: /* I1349: Esc cancels a popup list */
        if (d->keys_unfocused) {
            set(obj, UPA_List_Cancelled, (ULONG)TRUE);
            return MUI_EventHandlerRC_Eat;
        }
        return 0;
    case 0x44:
    case 0x43:
        /* shortcut: Up/Down still land on a disabled row (no highlight, Return ignored); skip them if a menu needs it */
        if (d->active >= 0 && !aalist_dis(d, d->active)) {
            d->picked = d->active;
            d->click_col = d->def_col;
            d->dclick = TRUE;
            set(obj, UPA_List_Picked, (ULONG)d->active);
            set(obj, UPA_List_DoubleClick, (ULONG)TRUE);
            return MUI_EventHandlerRC_Eat;
        }
        return 0;
    default:
        return 0;
    }
    aalist_set_active(obj, d, mui_aa_list_move(d->active, d->count, vis, key));
    return MUI_EventHandlerRC_Eat;
}

/* MUIA_Listview_DragType sets MUIA_Draggable on the list (Zune list.c) */
static void aalist_draggable(struct IClass* cl, Object* obj, const aalist_data* d) {
    struct TagItem t[] = {{MUIA_Draggable, (ULONG)aalist_drags(d)}, {TAG_DONE, 0}};
    struct opSet m = {OM_SET, t, NULL};
    DoSuperMethodA(cl, obj, (Msg)&m);
}

/* ---- MUI List entry model (MUIA_List_*, MUIM_List_*): the entry array lives in map/up_entries.c; behaviour follows Zune list.c ---- */


/* MUIV_List_Active_* to a row (-1 none); a row >= 0 is clamped by the UPA_List_Active path. */
static long aalist_mui_active(const aalist_data* d, long v) {
    static const signed char key[] = {MUI_AA_LIST_KEY_HOME, MUI_AA_LIST_KEY_END, MUI_AA_LIST_KEY_UP, MUI_AA_LIST_KEY_DOWN, MUI_AA_LIST_KEY_PAGEUP,
                                      MUI_AA_LIST_KEY_PAGEDOWN};
    if (v >= -1 || v < MUIV_List_Active_PageDown) {
        return v < -1 ? -1 : v;
    }
    return mui_aa_list_move(d->active, d->count, d->vis, key[-v - 2]);
}

/* MUIA_List_Format: the column count only (one per comma, weight 100 each); per-column format options are not drawn. */
static void aalist_format(aalist_data* d, STRPTR f) {
    int i;
    d->fmt = f;
    d->cols.n = 1;
    for (; f != NULL && *f; f++) {
        d->cols.n += *f == ',' && d->cols.n < UP_LIST_COLS;
    }
    for (i = 0; i < UP_LIST_COLS; i++) {
        d->cols.weight[i] = 100;
        d->cols.sample[i] = NULL;
    }
}

/* The MUI ids that OM_NEW and OM_SET share; TRUE when the drawing changed. */
static int aalist_mui_set(aalist_data* d, struct TagItem* tags) {
    struct TagItem* t;
    int changed = 0;
    while ((t = NextTagItem(&tags)) != NULL) {
        struct Hook* h = (struct Hook*)(uintptr_t)t->ti_Data;
        switch (t->ti_Tag) {
        case MUIA_List_Format: aalist_format(d, (STRPTR)(uintptr_t)t->ti_Data); changed = 1; break;
        case MUIA_List_Title: d->title_v = t->ti_Data; d->title = t->ti_Data != 0; changed = 1; break;
        case MUIA_List_Quiet: d->quiet = t->ti_Data != 0; changed |= !d->quiet; break;
        case MUIA_List_DisplayHook: d->disp = h; changed = 1; break;
        case MUIA_List_CompareHook: d->cmp = h; break;
        case MUIA_List_ConstructHook:
            d->con_str = (LONG)t->ti_Data == MUIV_List_ConstructHook_String;
            d->con = d->con_str ? NULL : h;
            break;
        case MUIA_List_DestructHook: d->des = (LONG)t->ti_Data == MUIV_List_DestructHook_String ? NULL : h; break;
        case MUIA_List_DragSortable: d->drag_sort = t->ti_Data != 0; break;
        }
    }
    return changed;
}

static unsigned long aalist_call_hook(void* hook, void* object, void* message) {
    return (unsigned long)CallHookPkt((struct Hook*)hook, object, message);
}

/* The cell hook of a MUI-model list: DisplayHook output (array[-1] holds the row, entry NULL asks the title), else the entry string. */
static const char* aalist_ent_cell(struct Hook* hook, Object* obj, UP_ListCell* c) {
    aalist_data* d = hook->h_Data;
    APTR e;
    (void)obj;
    if (c->row >= d->n) {
        return NULL;
    }
    e = c->row >= 0 ? d->ent[c->row] : NULL;
    if (d->disp != NULL) {
        return up_ent_disp_col(aalist_call_hook, d->disp, c->row, e, c->col);
    }
    if (c->col != 0) {
        return NULL;
    }
    return e != NULL ? (const char*)e : d->title_v > TRUE ? (const char*)(uintptr_t)d->title_v : NULL;
}

static APTR aalist_construct(aalist_data* d, APTR e) {
    if (d->con_str) {
        size_t len = e != NULL ? strlen((const char*)e) + 1 : 0;
        APTR c = len > 0 ? AllocVec((ULONG)len, MEMF_ANY) : NULL;
        if (c != NULL) {
            memcpy(c, e, len);
        }
        return c;
    }
    if (d->con == NULL) {
        return e;
    }
    if (d->pool == NULL) { /* no MUIA_List_Pool: the list makes its own, as MUI does, for the hooks to allocate from */
        d->pool = CreatePool(MEMF_ANY, 2008, 1024);
        d->own_pool = d->pool != NULL;
    }
    return (APTR)CallHookPkt(d->con, d->pool, e);
}

static void aalist_destruct(aalist_data* d, APTR e) {
    if (d->con_str) {
        FreeVec(e);
    } else if (d->des != NULL) {
        CallHookPkt(d->des, d->pool, e);
    }
}

/* CompareHook gets entry1 in A1 (the message) and entry2 in A2 (the object); without one, string entries sort by Stricmp. */
static long aalist_ent_cmp(void* ctx, void* a, void* b) {
    aalist_data* d = ctx;
    if (d->cmp != NULL) {
        return up_ent_hook_cmp(aalist_call_hook, d->cmp, a, b);
    }
    return d->disp == NULL ? (long)Stricmp((CONST_STRPTR)a, (CONST_STRPTR)b) : 0;
}

/* Publish the new entry count and active row through OM_SET, so the UPA_List_* path clamps, redraws and MUI notifies. */
static void aalist_ent_changed(Object* obj, aalist_data* d, long act) {
    SetAttrs(obj, UPA_List_Count, (ULONG)d->n, UPA_List_Active, (ULONG)act, MUIA_List_Entries, (ULONG)d->n, TAG_DONE);
}

static LONG aalist_insert(Object* obj, aalist_data* d, APTR* ents, LONG count, LONG pos) {
    long act = d->active, at = -1, i;
    if (ents == NULL) {
        return -1;
    }
    if (count < 0) {
        for (count = 0; ents[count] != NULL; count++) {
        }
    }
    if (!aa_grow((void**)&d->ent, &d->ecap, d->n + count, sizeof(void*))) {
        return -1;
    }
    for (i = 0; i < count; i++) {
        APTR e = aalist_construct(d, ents[i]);
        if (e == NULL) {
            continue;
        }
        /* one block in source order at pos; Sorted places each entry on its own */
        at = pos == MUIV_List_Insert_Sorted || at < 0 ? up_ent_inspos(d->ent, d->n, act, pos, e, aalist_ent_cmp, d) : at + 1;
        up_ent_put(d->ent, &d->n, &act, at, e);
    }
    d->inspos = at;
    aalist_ent_changed(obj, d, act);
    return at;
}

/* shortcut: multi-select bits stay on row numbers, not entries, across Insert/Remove/Move; carry them in up_entries when a MUI app needs it. */
static void aalist_remove(Object* obj, aalist_data* d, LONG pos) {
    long act = d->active, r;
    int any = 0;
    if (pos == MUIV_List_Remove_Selected) {
        for (r = (d->sel_rows < d->n ? d->sel_rows : d->n) - 1; r >= 0; r--) {
            if (up_sel_op(d->sel, r, UPV_List_Select_Ask)) {
                up_sel_op(d->sel, r, UPV_List_Select_Off);
                aalist_destruct(d, up_ent_take(d->ent, &d->n, &act, r));
                any = 1;
            }
        }
        pos = MUIV_List_Remove_Active; /* no row selected: the active row goes, as in MUI */
    }
    if (!any) {
        r = pos == MUIV_List_Remove_Active ? act : pos == MUIV_List_Remove_Last ? (long)d->n - 1 : pos;
        if (r < 0 || r >= d->n) {
            return;
        }
        aalist_destruct(d, up_ent_take(d->ent, &d->n, &act, r));
    }
    aalist_ent_changed(obj, d, act);
}

static void aalist_clear(Object* obj, aalist_data* d) {
    while (d->n > 0) {
        aalist_destruct(d, d->ent[--d->n]);
    }
    aalist_ent_changed(obj, d, -1);
}

/* MUIM_List_Exchange (swap) and MUIM_List_Move; MUIV_List_Move_Next/Previous only as the second position. */
static void aalist_exchange(Object* obj, aalist_data* d, LONG p1, LONG p2, int move) {
    long act = d->active, a = p1 < MUIV_List_Move_Bottom ? -1 : up_ent_pos(p1, d->n, act, -1), b = a < 0 ? -1 : up_ent_pos(p2, d->n, act, a);
    if (a < 0 || b < 0 || a == b) {
        return;
    }
    if (move) {
        up_ent_move(d->ent, d->n, &act, a, b);
    } else {
        APTR e = d->ent[a];
        d->ent[a] = d->ent[b];
        d->ent[b] = e;
        act = act == a ? b : act == b ? a : act;
    }
    aalist_ent_changed(obj, d, act);
}

static void aalist_jump(Object* obj, aalist_data* d, LONG pos) {
    long f;
    if (pos == MUIV_List_Jump_Down || pos == MUIV_List_Jump_Up) {
        f = d->first + (pos == MUIV_List_Jump_Down ? 1 : -1);
    } else {
        f = mui_aa_list_scroll_to(d->first, d->vis, d->count,
                                  pos == MUIV_List_Jump_Active ? d->active : pos == MUIV_List_Jump_Bottom ? d->count - 1 : pos);
    }
    set(obj, UPA_List_First, (ULONG)(f < 0 ? 0 : f));
}

static ULONG aalist_mui_method(struct IClass* cl, Object* obj, Msg msg) {
    aalist_data* d = INST_DATA(cl, obj);
    switch (msg->MethodID) {
    case MUIM_List_Insert: {
        struct MUIP_List_Insert* m = (struct MUIP_List_Insert*)msg;
        aalist_insert(obj, d, m->entries, m->count, m->pos);
        return 0;
    }
    case MUIM_List_InsertSingle: {
        struct MUIP_List_InsertSingle* m = (struct MUIP_List_InsertSingle*)msg;
        return (ULONG)aalist_insert(obj, d, &m->entry, 1, m->pos);
    }
    case MUIM_List_Remove: aalist_remove(obj, d, ((struct MUIP_List_Remove*)msg)->pos); return 0;
    case MUIM_List_Clear: aalist_clear(obj, d); return 0;
    case MUIM_List_Sort: {
        long act = d->active;
        up_ent_sort(d->ent, d->n, &act, aalist_ent_cmp, d);
        aalist_ent_changed(obj, d, act);
        return 0;
    }
    case MUIM_List_GetEntry: {
        struct MUIP_List_GetEntry* m = (struct MUIP_List_GetEntry*)msg;
        long p = m->pos == MUIV_List_GetEntry_Active ? d->active : m->pos;
        *m->entry = p >= 0 && p < d->n ? d->ent[p] : NULL;
        return (ULONG)(uintptr_t)*m->entry;
    }
    case MUIM_List_Exchange: {
        struct MUIP_List_Exchange* m = (struct MUIP_List_Exchange*)msg;
        aalist_exchange(obj, d, m->pos1, m->pos2, 0);
        return 0;
    }
    case MUIM_List_Move: {
        struct MUIP_List_Move* m = (struct MUIP_List_Move*)msg;
        aalist_exchange(obj, d, m->from, m->to, 1);
        return 0;
    }
    case MUIM_List_Jump: aalist_jump(obj, d, ((struct MUIP_List_Jump*)msg)->pos); return 0;
    case MUIM_List_Redraw: /* shortcut: every redraw position repaints the whole list; per-row repaint when a big list flickers */
        if (aa_live(obj) && !d->quiet) {
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
        return 0;
    }
    return DoSuperMethodA(cl, obj, msg);
}

static void aalist_set_mark(Object* obj, aalist_data* d, long r);
static ULONG aalist_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aalist_data* d = INST_DATA(cl, obj);
    struct TagItem *tc = FindTagItem(UPA_List_Count, msg->ops_AttrList), *ta = FindTagItem(UPA_List_Active, msg->ops_AttrList),
                   *tf = FindTagItem(UPA_List_First, msg->ops_AttrList), *tcol = FindTagItem(UPA_List_Columns, msg->ops_AttrList),
                   *tp = FindTagItem(UPA_List_Playing, msg->ops_AttrList), *ti = FindTagItem(UPA_List_Input, msg->ops_AttrList),
                   *tdis = FindTagItem(UPA_List_Disabled, msg->ops_AttrList), *tacts = FindTagItem(UPA_List_RowActs, msg->ops_AttrList);
    int changed = 0;
    long was_active = d->active;
    struct TagItem* tma = FindTagItem(MUIA_List_Active, msg->ops_AttrList);
    if (tma != NULL) { /* MUIV_List_Active_* resolved in place, as Zune does, so notifications carry the row */
        tma->ti_Data = (ULONG)aalist_mui_active(d, (long)tma->ti_Data);
        ta = ta != NULL ? ta : tma;
    }
    tf = tf != NULL ? tf : FindTagItem(MUIA_List_First, msg->ops_AttrList);
    changed |= aalist_mui_set(d, msg->ops_AttrList);
    if (tacts != NULL) {
        aalist_set_acts(d, (const char* const*)(uintptr_t)tacts->ti_Data);
        changed = 1;
    }
    d->def_col = (long)GetTagData(UPA_List_DefClickColumn, (ULONG)d->def_col, msg->ops_AttrList);
    if (FindTagItem(MUIA_List_DropMark, msg->ops_AttrList) != NULL) { /* set by a tree (MUIM_Listtree_SetDropMark); -1 erases */
        long r = (long)GetTagData(MUIA_List_DropMark, (ULONG)-1, msg->ops_AttrList);
        aalist_set_mark(obj, d, r < -1 || r > d->n ? -1 : r);
    }
    if (FindTagItem(UPA_List_DragType, msg->ops_AttrList) != NULL) {
        d->drag_type = (long)GetTagData(UPA_List_DragType, 0, msg->ops_AttrList);
    }
    if (FindTagItem(UPA_List_DragType, msg->ops_AttrList) != NULL || FindTagItem(MUIA_List_DragSortable, msg->ops_AttrList) != NULL) {
        aalist_draggable(cl, obj, d);
    }
    if (tdis != NULL) {
        d->dis = tdis->ti_Data;
        changed = 1;
    }
    if (ti != NULL) {
        d->no_select = !ti->ti_Data;
        d->hover = -1;
        changed = 1;
    }
    if (tcol != NULL && tcol->ti_Data != 0) {
        d->cols = *(const UP_ListColumns*)tcol->ti_Data;
        changed = 1;
    }
    if (tp != NULL && (long)tp->ti_Data != d->playing) {
        d->playing = (long)tp->ti_Data;
        changed = 1;
    }
    if (tc != NULL) { /* the rows may have new text under the same count: always redraw */
        d->count = (long)tc->ti_Data;
        aalist_sel_size(d, d->count);
        d->active = d->active < 0 ? -1 : mui_aa_list_clamp_active(d->active, d->count); /* none stays none */
        d->first = mui_aa_list_clamp_first(d->first, d->vis, d->count);
        changed = 1;
    }
    if (ta != NULL && (long)ta->ti_Data != d->active) {
        d->active = (long)ta->ti_Data < 0 ? -1 : mui_aa_list_clamp_active((long)ta->ti_Data, d->count);
        if (d->active >= 0) {
            d->first = mui_aa_list_scroll_to(d->first, d->vis, d->count, d->active); /* a program-set active row scrolls into view */
        }
        changed = 1;
    }
    if (d->no_select) {
        d->active = -1;
    }
    if (tf != NULL && (long)tf->ti_Data != d->first) {
        d->first = mui_aa_list_clamp_first((long)tf->ti_Data, d->vis, d->count);
        changed = 1;
    }
    if (changed && aa_live(obj) && !d->quiet) {
        aalist_sync_scroller(obj, d);
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
    if (d->active != was_active && tma == NULL) { /* a click, key or UPA_List_Active: MUI notifications on MUIA_List_Active fire too */
        SetSuperAttrs(cl, obj, MUIA_List_Active, (ULONG)d->active, TAG_DONE);
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aalist_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aalist_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case UPA_List_Count: *msg->opg_Storage = (ULONG)d->count; return TRUE;
    case UPA_List_Active: *msg->opg_Storage = (ULONG)d->active; return TRUE;
    case UPA_List_First: *msg->opg_Storage = (ULONG)d->first; return TRUE;
    case UPA_List_Picked: *msg->opg_Storage = (ULONG)d->picked; return TRUE;
    case UPA_List_DropY: *msg->opg_Storage = (ULONG)d->drop_y; return TRUE;
    case UPA_List_Playing: *msg->opg_Storage = (ULONG)d->playing; return TRUE;
    case UPA_List_RowAct: *msg->opg_Storage = (ULONG)d->row_act; return TRUE;
    case UPA_List_MultiSelect: *msg->opg_Storage = (ULONG)d->multi; return TRUE;
    case UPA_List_DoubleClick: *msg->opg_Storage = (ULONG)d->dclick; return TRUE;
    case UPA_List_ClickColumn: *msg->opg_Storage = (ULONG)d->click_col; return TRUE;
    case UPA_List_DefClickColumn: *msg->opg_Storage = (ULONG)d->def_col; return TRUE;
    case UPA_List_DragType: *msg->opg_Storage = (ULONG)d->drag_type; return TRUE;
    case UPA_List_Input: *msg->opg_Storage = (ULONG)!d->no_select; return TRUE;
    case UPA_List_Disabled: *msg->opg_Storage = d->dis; return TRUE;
    case UPA_List_TitleClick: *msg->opg_Storage = (ULONG)d->title_click; return TRUE;
    case MUIA_List_DragSortable: *msg->opg_Storage = (ULONG)d->drag_sort; return TRUE;
    case MUIA_List_DropMark: *msg->opg_Storage = (ULONG)d->drop_mark; return TRUE;
    case MUIA_List_Entries: *msg->opg_Storage = (ULONG)(d->mui ? d->n : d->count); return TRUE;
    case MUIA_List_Active: *msg->opg_Storage = (ULONG)d->active; return TRUE;
    case MUIA_List_First: *msg->opg_Storage = (ULONG)d->first; return TRUE;
    case MUIA_List_Visible: *msg->opg_Storage = (ULONG)(aa_live(obj) ? aalist_visible(obj, d) : -1); return TRUE;
    case MUIA_List_Format: *msg->opg_Storage = (ULONG)(uintptr_t)d->fmt; return TRUE;
    case MUIA_List_Title: *msg->opg_Storage = d->title_v; return TRUE;
    case MUIA_List_InsertPosition: *msg->opg_Storage = (ULONG)d->inspos; return TRUE;
    case MUIA_List_Pool: *msg->opg_Storage = (ULONG)(uintptr_t)d->pool; return TRUE;
    case MUIA_List_Quiet: *msg->opg_Storage = (ULONG)d->quiet; return TRUE;
    case MUIA_List_DisplayHook: *msg->opg_Storage = (ULONG)(uintptr_t)d->disp; return TRUE;
    case MUIA_List_CompareHook: *msg->opg_Storage = (ULONG)(uintptr_t)d->cmp; return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

/* UPM_List_GetRow: see mui_aalist_class.h. The geometry is the one aalist_draw uses (pad_y, title row, row_h from first). */
static ULONG aalist_getrow(struct IClass* cl, Object* obj, UP_ListGetRow* g) {
    aalist_data* d = INST_DATA(cl, obj);
    int c, n = d->cols.n < 1 ? 1 : d->cols.n;
    long used = 0;
    if (g->row < 0 || g->row >= d->count || g->text == NULL || g->cap < 1) {
        return FALSE;
    }
    g->text[0] = '\0';
    for (c = 0; c < n; c++) {
        const char* s = aalist_text(d, g->row, c);
        long len = (long)strlen(s);
        if (len == 0) {
            continue;
        }
        if (used > 0 && used + 2 < g->cap) {
            g->text[used++] = ' ';
            g->text[used++] = ' ';
        }
        if (len > g->cap - 1 - used) {
            len = g->cap - 1 - used;
        }
        memcpy(g->text + used, s, (size_t)len);
        used += len;
        g->text[used] = '\0';
    }
    g->x = g->y = g->w = g->h = 0;
    g->selected = aalist_is_sel(d, g->row);
    if (aa_live(obj) && g->row >= d->first && g->row < d->first + aalist_visible(obj, d)) {
        g->x = _mleft(obj);
        g->y = _mtop(obj) + d->m.pad_y + aalist_title_h(d) + (int)(g->row - d->first) * d->m.row_h;
        g->w = _mwidth(obj);
        g->h = d->m.row_h;
    }
    return TRUE;
}

/* UPM_List_Select (MUIM_List_Select): one row, the active row or all rows of a multi-select list. */
static ULONG aalist_select(struct IClass* cl, Object* obj, UP_ListSelect* m) {
    aalist_data* d = INST_DATA(cl, obj);
    long lo = m->pos == UPV_List_Select_Active ? d->active : m->pos, hi = lo + 1, st = 0;
    if (m->pos == UPV_List_Select_All) {
        lo = 0;
        hi = d->count;
    }
    for (; lo >= 0 && lo < hi && hi <= d->sel_rows; lo++) {
        st += up_sel_op(d->sel, lo, (int)m->seltype);
    }
    if (m->state != NULL) {
        *m->state = st;
    }
    if (m->seltype != UPV_List_Select_Ask && aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
    return 0;
}

/* UPM_List_NextSelected (MUIM_List_NextSelected): with no row selected the active row counts, once. */
static ULONG aalist_next(struct IClass* cl, Object* obj, UP_ListNextSelected* m) {
    aalist_data* d = INST_DATA(cl, obj);
    long p = *m->pos, n = d->sel != NULL ? up_sel_next(d->sel, d->sel_rows < d->count ? d->sel_rows : d->count, p) : -1;
    *m->pos = n < 0 && p < 0 ? d->active : n;
    return 0;
}

static ULONG __attribute__((used)) aalist_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

/* MUIA_List_DragSortable (Zune list.c): the list takes its own rows only, the dragged row is the active one. */
static ULONG aalist_dragquery(struct IClass* cl, Object* obj, struct MUIP_DragQuery* m) {
    aalist_data* d = INST_DATA(cl, obj);
    if (m->obj == obj && d->drag_sort) { /* a row-hook list hands the drop to its owner through UPA_List_DropY */
        return MUIV_DragQuery_Accept;
    }
    return DoSuperMethodA(cl, obj, (Msg)m);
}

/* The pointer's window y during a drag. MUIM_DragReport/DragDrop x,y are not in the _mtop frame on MUI 3.8 (owner rig 7: rows landed
 * off the pointer), so read the pointer itself: Screen->MouseY is always current, Window->MouseY only for the active window. */
static LONG aalist_drag_y(Object* obj) {
    return (LONG)_screen(obj)->MouseY - _window(obj)->TopEdge;
}

/* The row a sortable drag at window y lands on: past the rows, the last one below them, the first above. */
static long aalist_drop_row(Object* obj, aalist_data* d, LONG y) {
    long r = mui_aa_list_row_at(&d->m, (int)(y - _mtop(obj)) - aalist_title_h(d), d->first, d->count);
    if (r < 0) {
        r = y > _mtop(obj) + aalist_title_h(d) ? d->n - 1 : 0;
    }
    return r;
}

/* Move the drop mark to r (-1 erases it): the two rows it touches repaint through the hover-row path of aalist_draw. */
static void aalist_set_mark(Object* obj, aalist_data* d, long r) {
    if (r == d->drop_mark) {
        return;
    }
    d->dirty[0] = d->drop_mark;
    d->dirty[1] = r;
    d->drop_mark = r;
    if (aa_live(obj)) {
        aa_redraw(obj, MADF_DRAWUPDATE);
    }
}

/* MUIM_DragReport (Zune list.c): draw only when MUI says update, else ask to be called again with it. */
static ULONG aalist_dragreport(struct IClass* cl, Object* obj, struct MUIP_DragReport* m) {
    aalist_data* d = INST_DATA(cl, obj);
    if (m->obj != obj || !d->drag_sort || !d->mui) {
        return DoSuperMethodA(cl, obj, (Msg)m);
    }
    if (!m->update) {
        return MUIV_DragReport_Refresh;
    }
    aalist_set_mark(obj, d, aalist_drop_row(obj, d, aalist_drag_y(obj)));
    return MUIV_DragReport_Continue;
}

/* MUIM_CreateDragImage: the dragged (active) row only, copied from the list as Zune's Area copies the whole object; Area's image would
 * show every row. A row out of view falls back to the superclass. */
static ULONG aalist_dragimage(struct IClass* cl, Object* obj, struct MUIP_CreateDragImage* m) {
    aalist_data* d = INST_DATA(cl, obj);
    struct MUI_DragImage* img;
    struct RastPort trp;
    int x = _mleft(obj), y;
    if (d->active < d->first || d->active >= d->first + aalist_visible(obj, d) || d->active >= d->count ||
        (img = AllocVec(sizeof *img, MEMF_CLEAR)) == NULL) {
        return DoSuperMethodA(cl, obj, (Msg)m);
    }
    y = _mtop(obj) + d->m.pad_y + aalist_title_h(d) + (int)(d->active - d->first) * d->m.row_h;
    img->width = (WORD)_mwidth(obj);
    img->height = (WORD)d->m.row_h;
    img->touchx = (WORD)(m->touchx - (x - _left(obj)));
    img->touchy = (WORD)(m->touchy - (y - _top(obj)));
    img->bm = AllocBitMap((ULONG)img->width, (ULONG)img->height, GetBitMapAttr(_screen(obj)->RastPort.BitMap, BMA_DEPTH), BMF_MINPLANES,
                          _screen(obj)->RastPort.BitMap);
    if (img->bm != NULL) { /* bm NULL: MUI cancels the drag and deletes the image */
        InitRastPort(&trp);
        trp.BitMap = img->bm;
        ClipBlit(_rp(obj), x, y, &trp, 0, 0, img->width, img->height, 0xc0);
    }
    d->drag_img = img;
    return (ULONG)img;
}

static ULONG aalist_deldragimage(struct IClass* cl, Object* obj, struct MUIP_DeleteDragImage* m) {
    aalist_data* d = INST_DATA(cl, obj);
    if (m->di == NULL || m->di != d->drag_img) {
        return DoSuperMethodA(cl, obj, (Msg)m);
    }
    if (m->di->bm != NULL) {
        FreeBitMap(m->di->bm);
    }
    FreeVec(m->di);
    d->drag_img = NULL;
    return 0;
}

/* MUIM_DragFinish: the drag left the list or ended, the mark goes. */
static ULONG aalist_dragfinish(struct IClass* cl, Object* obj, struct MUIP_DragFinish* m) {
    aalist_set_mark(obj, INST_DATA(cl, obj), -1);
    return DoSuperMethodA(cl, obj, (Msg)m);
}

static ULONG aalist_dragdrop(struct IClass* cl, Object* obj, struct MUIP_DragDrop* m) {
    aalist_data* d = INST_DATA(cl, obj);
    long r;
    if (m->obj != obj || !d->drag_sort) {
        return DoSuperMethodA(cl, obj, (Msg)m);
    }
    aalist_set_mark(obj, d, -1);
    if (!d->mui) { /* the rows belong to the owner (UP-Listtree): it moves them */
        d->drop_y = aalist_drag_y(obj);
        set(obj, UPA_List_DropY, (ULONG)d->drop_y);
        return 0;
    }
    r = aalist_drop_row(obj, d, aalist_drag_y(obj));
    if (d->active >= 0 && r >= 0 && r != d->active) {
        DoMethod(obj, MUIM_List_Move, (ULONG)d->active, (ULONG)r);
    }
    return 0;
}

/* OM_NEW: UPA_List_* parsed once for UP_NewList and a by-name MUI_NewObject("UP-List.mcc") (which has no scroller). */
static ULONG aalist_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aalist_data* d;
    struct TagItem* t = msg->ops_AttrList;
    const UP_ListColumns* cols;
    int no_select, max_rows;
    struct TagItem def[3];
    struct opSet ns = *msg;
    long count;
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_CycleChain, def[1].ti_Data = (ULONG)TRUE;
    def[2].ti_Tag = TAG_MORE, def[2].ti_Data = (ULONG)(uintptr_t)t;
    ns.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&ns);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    cols = (const UP_ListColumns*)GetTagData(UPA_List_Columns, 0, t);
    no_select = GetTagData(UPA_List_NoSelect, FALSE, t) || !GetTagData(UPA_List_Input, TRUE, t);
    max_rows = (int)GetTagData(UPA_List_MaxRows, 0, t);
    count = (long)GetTagData(UPA_List_Count, 0, t);
    d->count = count;
    d->active = no_select ? -1 : mui_aa_list_clamp_active((long)GetTagData(UPA_List_Active, 0, t), count);
    d->first = 0;
    d->hover = -1;
    d->dirty[0] = d->dirty[1] = -1;
    d->row = (struct Hook*)(uintptr_t)GetTagData(UPA_List_RowHook, 0, t);
    d->cell = (struct Hook*)(uintptr_t)GetTagData(UPA_List_CellHook, 0, t);
    d->max_rows = max_rows > 0 ? max_rows : 0;
    if (cols != NULL) {
        d->cols = *cols;
    }
    d->playing = -1;
    d->last_row = -1;
    d->picked = -1;
    d->title = (int)GetTagData(UPA_List_Title, FALSE, t);
    d->double_pick = (int)GetTagData(UPA_List_DoublePick, FALSE, t);
    d->no_select = no_select;
    d->keys_unfocused = (int)GetTagData(UPA_List_KeysUnfocused, FALSE, t);
    d->raised = (int)GetTagData(UPA_List_Raised, FALSE, t);
    d->plain_cols = (int)GetTagData(UPA_List_PlainColumns, FALSE, t);
    d->scroller = (Object*)(uintptr_t)GetTagData(UPA_List_Scroller, 0, t);
    aalist_bar_init(d);
    d->def_col = (long)GetTagData(UPA_List_DefClickColumn, 0, t);
    d->drag_type = (long)GetTagData(UPA_List_DragType, 0, t);
    d->title_click = -1;
    d->drop_mark = -1;
    d->multi = (long)GetTagData(UPA_List_MultiSelect, UPV_List_MultiSelect_None, t);
    aalist_sel_size(d, count);
    if (d->row == NULL && d->cell == NULL) { /* no UP row source: a MUI List with its own entries */
        APTR* src = (APTR*)(uintptr_t)GetTagData(MUIA_List_SourceArray, 0, t);
        d->mui = 1;
        d->ehook.h_Entry = (__typeof__(d->ehook.h_Entry))(void (*)(void))HookEntry;
        d->ehook.h_SubEntry = (__typeof__(d->ehook.h_SubEntry))(void (*)(void))aalist_ent_cell;
        d->ehook.h_Data = d;
        d->cell = &d->ehook;
        d->active = -1;
        d->inspos = -1;
        d->pool = (APTR)(uintptr_t)GetTagData(MUIA_List_Pool, 0, t);
        aalist_mui_set(d, t);
        if (src != NULL) {
            aalist_insert(obj, d, src, -1, MUIV_List_Insert_Bottom);
        }
        if (!no_select && FindTagItem(MUIA_List_Active, t) != NULL) {
            set(obj, UPA_List_Active, (ULONG)aalist_mui_active(d, (long)GetTagData(MUIA_List_Active, 0, t)));
        }
    }
    if (aalist_drags(d)) {
        aalist_draggable(cl, obj, d);
    }
    d->row_act = -1;
    aalist_set_acts(d, (const char* const*)(uintptr_t)GetTagData(UPA_List_RowActs, 0, t));
    return (ULONG)obj;
}

extern ULONG aalist_dispatch(void);
const struct aa_class_desc aalist_class_desc = {MUIC_Area, sizeof(aalist_data), aalist_dispatch, &g_list_class};
__asm__(".text\n.even\n.globl _aalist_dispatch\n_aalist_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aalist_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aalist_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case MUIM_GoActive: /* MUI's own white line around the active object: the active row shows it here */
    case MUIM_GoInactive:
    case AA_MUIM_ActiveBorder:
        return TRUE;
    case OM_NEW:
        return aalist_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aalist_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aalist_get(cl, obj, (struct opGet*)msg);
    case UPM_List_GetRow:
        return aalist_getrow(cl, obj, (UP_ListGetRow*)msg);
    case UPM_List_Select:
    case MUIM_List_Select: /* same message layout and select values */
        return aalist_select(cl, obj, (UP_ListSelect*)msg);
    case UPM_List_NextSelected:
    case MUIM_List_NextSelected:
        return aalist_next(cl, obj, (UP_ListNextSelected*)msg);
    case MUIM_List_Insert:
    case MUIM_List_InsertSingle:
    case MUIM_List_Remove:
    case MUIM_List_Clear:
    case MUIM_List_Sort:
    case MUIM_List_GetEntry:
    case MUIM_List_Exchange:
    case MUIM_List_Move:
    case MUIM_List_Jump:
    case MUIM_List_Redraw:
        if (((aalist_data*)INST_DATA(cl, obj))->mui) {
            return aalist_mui_method(cl, obj, msg);
        }
        break;
    case OM_DISPOSE: {
        aalist_data* d = INST_DATA(cl, obj);
        while (d->n > 0) {
            aalist_destruct(d, d->ent[--d->n]);
        }
        FreeVec(d->ent); /* FreeVec(NULL) is a no-op */
        if (d->own_pool) {
            DeletePool(d->pool);
        }
        FreeVec(d->sel);
        break;
    }
    AA_SHOWN_CASES(aalist_data)
    case MUIM_Setup:
        return aalist_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aalist_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aalist_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aalist_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aalist_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    case MUIM_DragQuery:
        return aalist_dragquery(cl, obj, (struct MUIP_DragQuery*)msg);
    case MUIM_DragDrop:
        return aalist_dragdrop(cl, obj, (struct MUIP_DragDrop*)msg);
    case MUIM_DragReport:
        return aalist_dragreport(cl, obj, (struct MUIP_DragReport*)msg);
    case MUIM_DragFinish:
        return aalist_dragfinish(cl, obj, (struct MUIP_DragFinish*)msg);
    case MUIM_CreateDragImage:
        return aalist_dragimage(cl, obj, (struct MUIP_CreateDragImage*)msg);
    case MUIM_DeleteDragImage:
        return aalist_deldragimage(cl, obj, (struct MUIP_DeleteDragImage*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* Tags: UPA_List_* (design 8.3); the hooks are owned by the caller and must outlive the list. Returns the list+scroller group. */
Object* UP_NewList(const struct TagItem* tags, Object** list_out) {
    Object *list, *scroller, *group;
    aalist_data* d;
    if (g_list_class == NULL) {
        g_list_class = AA_CLASS_CREATE(&aalist_class_desc);
    }
    if (g_list_class == NULL) {
        return NULL;
    }
    list = NewObjectA(g_list_class->mcc_Class, NULL, (struct TagItem*)tags);
    {
        struct TagItem sc[] = {{MUIA_Frame, (ULONG)MUIV_Frame_None}, {TAG_DONE, 0}};
        scroller = AA_SIBLING(UP_NewScroller, "UP-Scroller.mcc", sc);
    }
    group = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Spacing, 0, MUIA_Group_HorizSpacing, 0, Child, (ULONG)list, Child, (ULONG)scroller,
                          TAG_DONE);
    if (list == NULL || scroller == NULL || group == NULL) {
        if (group != NULL) {
            MUI_DisposeObject(group);
        } else {
            if (list != NULL) {
                MUI_DisposeObject(list);
            }
            if (scroller != NULL) {
                MUI_DisposeObject(scroller);
            }
        }
        return NULL;
    }
    d = INST_DATA(g_list_class->mcc_Class, list);
    d->scroller = scroller;
    aalist_bar_init(d);
    DoMethod(scroller, MUIM_Notify, UPA_Scroller_First, MUIV_EveryTime, list, 3, MUIM_Set, UPA_List_First, MUIV_TriggerValue);
    g_list_made++;
    if (list_out != NULL) {
        *list_out = list;
    }
    return group;
}

uint32_t mui_aalist_made(void) {
    return g_list_made;
}

void mui_aalist_class_free(void) {
    if (g_list_class != NULL) {
        MUI_DeleteCustomClass(g_list_class);
        g_list_class = NULL;
    }
    mui_aascroller_class_free();
}
