/* MUI gap E: UP-Imageadjust and UP-Frameadjust (MUIC_Imageadjust, MUIC_Frameadjust); MUI 5 gap: UP-Backgroundadjust (at the end).
 * One .mcc holds one class.
 * Groups of sibling classes, as UP-Penadjust:
 * Imageadjust: a UP-Cycle of the spec kinds MUIA_Imageadjust_Type allows, a UP-Imagedisplay preview and a page group with one page per
 * kind digit, as MUI's Imageadjust: a grid of the 18 pattern and of the 24 vector MUIC_Image buttons, a UP-Penadjust for colours, a UP-Field
 * for the class name, a UP-Popasl for the brush and for the picture file, and a UP-List of the 42 MUII_ presets.
 * Frameadjust: a UP-Framedisplay preview, a UP-Checkmark for recessed and UP-Text / UP-Slider rows for the type and the four spacings.
 * A child change runs UPM_*adjust_Changed, which builds the spec (map/up_specs.h) and sets it on the object, so it notifies. A set of the
 * spec goes back to the children with nnset (MUIA_NoNotify), so no notify loop. */
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include <mcc/up.h>
#include "map/up_specs.h"
#include "mui_aa_list.h"

extern struct Library* MUIMasterBase;

#define FA_ROWS 5 /* type, left, right, top, bottom */
#define IA_KINDS 7

#define IA_PATTERNS 18 /* MUII_BACKGROUND .. MUII_MARKBACKGROUND */
#define IA_VECTORS 24
#define IA_PRESETS 42 /* MUII_WindowBack .. MUII_ReadListBack */

typedef struct aaimageadjust_data {
    char spec[UP_IMSPEC_LEN];
    const char* digits; /* the kind digits the cycle shows, by MUIA_Imageadjust_Type */
    Object *cycle, *preview, *pages;
    Object* page[IA_KINDS]; /* by kind digit: pattern grid, vector grid, UP-Penadjust, UP-Field, UP-Popasl brush, UP-Popasl picture, preset list group */
    Object* img[IA_PATTERNS + IA_VECTORS];
    Object *str[2], *list; /* the string objects of the two Popasl, the preset UP-List */
    int pick[2];           /* the selected pattern and vector */
    struct MUI_PenSpec pen;
} aaimageadjust_data;

typedef struct aaframeadjust_data {
    char spec[UP_FRSPEC_LEN];
    Object *preview, *recessed, *slider[FA_ROWS];
} aaframeadjust_data;

static struct MUI_CustomClass *g_imageadjust_class, *g_frameadjust_class;
static const char* const g_kind_names[IA_KINDS] = {"Pattern", "Vector", "Colour", "Class", "Brush", "Picture", "Preset"};
static const char* const g_type_digits[4] = {"0123456", "13456", "025", "2"}; /* MUIV_Imageadjust_Type_All, _Image, _Background, _Pen */
static const char* const g_vector_specs[IA_VECTORS] = {"1:0",  "1:1",  "1:2",  "1:3",  "1:4",  "1:5",  "1:6",  "1:7",
                                                        "1:8",  "1:9",  "1:10", "1:11", "1:12", "1:13", "1:14", "1:15",
                                                        "1:16", "1:17", "1:18", "1:19", "1:20", "1:21", "1:22", "1:23"};
static const char* const g_preset_names[IA_PRESETS] = {
    "Window Background", "Requester Background", "Button Background", "List Background", "Text Background", "Scroller Background",
    "Popup Background", "Selected Background", "List Cursor", "List Selection", "List Selected Cursor", "Arrow Up", "Arrow Down",
    "Arrow Left", "Arrow Right", "Check Mark", "Radio Button", "Cycle", "Popup", "Popup File", "Popup Drawer", "Scroller Knob", "Drawer",
    "Hard Disk", "Disk", "Chip", "Volume", "Register Background", "Network", "Assign", "Tape Play", "Tape Play Back", "Tape Pause",
    "Tape Stop", "Tape Record", "Group Background", "Slider Background", "Slider Knob", "Tape Up", "Tape Down", "Page Background",
    "Read List Background"};
static struct Hook g_preset_hook;
static const char* const g_frame_rows[FA_ROWS] = {"Type", "Left", "Right", "Top", "Bottom"};

static ULONG aj_get(Object* o, ULONG tag) {
    ULONG v = 0;
    GetAttr(tag, o, &v);
    return v;
}

static void aj_dispose(Object** o, int n) {
    while (n-- > 0) {
        if (o[n] != NULL) {
            MUI_DisposeObject(o[n]);
        }
    }
}

/* kids[0..n-1] as MUIA_Group_Child tags in t; 0, and every kid disposed, when one kid is missing. */
static int aj_children(Object** kids, int n, struct TagItem* t) {
    int i;
    for (i = 0; i < n; i++) {
        if (kids[i] == NULL) {
            aj_dispose(kids, n);
            return 0;
        }
        t[i].ti_Tag = MUIA_Group_Child, t[i].ti_Data = (ULONG)kids[i];
    }
    return n;
}

/* ---- UP-Imageadjust ---- */

/* The value of kind's page: a pattern or vector pick, the Penadjust spec, a text, a path or a preset row. */
static void ia_build(aaimageadjust_data* d, int kind) {
    const char* v = NULL;
    switch (kind) {
    case 0:
    case 1:
        up_imspec_format_number(kind, d->pick[kind] + (kind == 0 ? MUII_BACKGROUND : 0), d->spec);
        return;
    case 6: {
        LONG row = (LONG)aj_get(d->list, UPA_List_Active);
        up_imspec_format_number(kind, row < 0 ? 0 : (int)row, d->spec);
        return;
    }
    case 2: {
        const struct MUI_PenSpec* p = (const struct MUI_PenSpec*)aj_get(d->page[2], MUIA_Pendisplay_Spec);
        v = p != NULL ? p->buf : NULL;
        break;
    }
    case 3:
        v = (const char*)aj_get(d->page[3], MUIA_String_Contents);
        break;
    default:
        v = (const char*)aj_get(d->str[kind - 4], MUIA_String_Contents);
        break;
    }
    up_imspec_format(kind, v != NULL ? v : "", d->spec);
}

/* Select image n of a pattern (page 0) or vector (page 1) grid, every other one off; n out of range selects none. */
static void ia_select(aaimageadjust_data* d, int page, int n) {
    Object** img = d->img + (page == 0 ? 0 : IA_PATTERNS);
    int i, count = page == 0 ? IA_PATTERNS : IA_VECTORS;
    for (i = 0; i < count; i++) {
        nnset(img[i], MUIA_Selected, (ULONG)(i == n));
    }
    if (n >= 0 && n < count) {
        d->pick[page] = n;
    }
}

static void ia_show(aaimageadjust_data* d) {
    const char *tail, *k;
    uint32_t rgb;
    int has, n, kind = up_imspec_parse(d->spec, &tail, &rgb, &has);
    k = kind >= 0 ? strchr(d->digits, '0' + kind) : NULL;
    nnset(d->cycle, UPA_Cycle_Active, (ULONG)(k != NULL ? k - d->digits : 0));
    kind = k != NULL ? kind : d->digits[0] - '0';
    nnset(d->pages, MUIA_Group_ActivePage, (ULONG)kind);
    n = up_imspec_number(tail);
    switch (kind) {
    case 0:
    case 1:
        ia_select(d, kind, n - (kind == 0 ? MUII_BACKGROUND : 0));
        break;
    case 2:
        strncpy(d->pen.buf, k != NULL ? tail : "", sizeof d->pen.buf - 1);
        nnset(d->page[2], MUIA_Pendisplay_Spec, (ULONG)&d->pen);
        break;
    case 3:
        nnset(d->page[3], MUIA_String_Contents, (ULONG)(uintptr_t)tail);
        break;
    case 4:
    case 5:
        nnset(d->str[kind - 4], MUIA_String_Contents, (ULONG)(uintptr_t)tail);
        break;
    case 6:
        nnset(d->list, UPA_List_Active, (ULONG)(n >= 0 && n < IA_PRESETS ? n : 0));
        break;
    }
    nnset(d->preview, MUIA_Imagedisplay_Spec, (ULONG)d->spec);
}

/* Row hook of the preset list (UPA_List_RowHook, msg UP_ListCell). */
static const char* ia_row(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    (void)hook, (void)obj;
    return cell->row >= 0 && cell->row < IA_PRESETS ? g_preset_names[cell->row] : "";
}

/* A Columns group of n MUIC_Image buttons, the pattern specs MUII_BACKGROUND.. or the vector specs "1:0"..; NULL, all disposed, on failure. */
static Object* ia_grid(Object** img, int n, int vector) {
    struct TagItem t[IA_VECTORS + 2];
    int i;
    for (i = 0; i < n; i++) {
        img[i] = MUI_NewObject((char*)MUIC_Image, MUIA_Frame, MUIV_Frame_ImageButton, MUIA_InputMode, MUIV_InputMode_Immediate, MUIA_Image_Spec,
                               vector ? (ULONG)(uintptr_t)g_vector_specs[i] : (ULONG)(MUII_BACKGROUND + i), MUIA_Image_FreeHoriz, TRUE,
                               MUIA_Image_FreeVert, TRUE, MUIA_FixWidth, 16, MUIA_FixHeight, 16, MUIA_CycleChain, 1, TAG_DONE);
    }
    t[0].ti_Tag = MUIA_Group_Columns, t[0].ti_Data = 6;
    if (!aj_children(img, n, t + 1)) {
        return NULL;
    }
    t[n + 1].ti_Tag = TAG_DONE, t[n + 1].ti_Data = 0;
    return MUI_NewObjectA((char*)MUIC_Group, t);
}

static ULONG ia_dispatch(struct IClass* cl, Object* obj, Msg msg) {
    aaimageadjust_data* d;
    struct TagItem* ti;
    switch (msg->MethodID) {
    case OM_NEW: {
        static const char* entries[4][IA_KINDS + 1];
        struct opSet nm = *(struct opSet*)msg;
        struct TagItem tc[2], none[] = {{TAG_DONE, 0}}, def[5], pt[IA_KINDS + 2], lt[3];
        Object *kids[3], *page[IA_KINDS], *img[IA_PATTERNS + IA_VECTORS], *list = NULL;
        ULONG type = GetTagData(MUIA_Imageadjust_Type, MUIV_Imageadjust_Type_All, nm.ops_AttrList);
        const char* digits = g_type_digits[type < 4 ? type : 0];
        int i;
        for (i = 0; digits[i] != '\0'; i++) {
            entries[type < 4 ? type : 0][i] = g_kind_names[digits[i] - '0'];
        }
        tc[0].ti_Tag = UPA_Cycle_Entries, tc[0].ti_Data = (ULONG)(uintptr_t)entries[type < 4 ? type : 0];
        tc[1].ti_Tag = TAG_DONE, tc[1].ti_Data = 0;
        /* One hook for every Imageadjust: the names are constant, so h_Data is unused. */
        g_preset_hook.h_Entry = (__typeof__(g_preset_hook.h_Entry))(void (*)(void))HookEntry;
        g_preset_hook.h_SubEntry = (__typeof__(g_preset_hook.h_SubEntry))(void (*)(void))ia_row;
        page[0] = ia_grid(img, IA_PATTERNS, 0);
        page[1] = ia_grid(img + IA_PATTERNS, IA_VECTORS, 1);
        page[2] = AA_SIBLING(UP_NewPenadjust, MUIC_UP_Penadjust, none);
        page[3] = AA_SIBLING(UP_NewField, "UP-Field.mcc", none);
        page[4] = AA_SIBLING(UP_NewPopasl, "UP-Popasl.mcc", none);
        page[5] = AA_SIBLING(UP_NewPopasl, "UP-Popasl.mcc", none);
        lt[0].ti_Tag = UPA_List_Count, lt[0].ti_Data = IA_PRESETS;
        lt[1].ti_Tag = UPA_List_RowHook, lt[1].ti_Data = (ULONG)(uintptr_t)&g_preset_hook;
        lt[2].ti_Tag = TAG_DONE, lt[2].ti_Data = 0;
        page[6] = aa_new_list(lt, &list);
        pt[0].ti_Tag = MUIA_Group_PageMode, pt[0].ti_Data = TRUE;
        kids[0] = AA_SIBLING(UP_NewCycle, "UP-Cycle.mcc", tc);
        kids[1] = AA_SIBLING(UP_NewImagedisplay, "UP-Imagedisplay.mcc", none);
        kids[2] = aj_children(page, IA_KINDS, pt + 1) ? (pt[IA_KINDS + 1].ti_Tag = TAG_DONE, pt[IA_KINDS + 1].ti_Data = 0,
                                                         MUI_NewObjectA((char*)MUIC_Group, pt))
                                                      : NULL;
        def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
        if (!aj_children(kids, 3, def + 1)) {
            return 0;
        }
        def[4].ti_Tag = TAG_MORE, def[4].ti_Data = (ULONG)(uintptr_t)nm.ops_AttrList;
        nm.ops_AttrList = def;
        obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm); /* MUIC_Group disposes its children on failure */
        if (obj == NULL) {
            return 0;
        }
        d = INST_DATA(cl, obj);
        d->digits = digits, d->cycle = kids[0], d->preview = kids[1], d->pages = kids[2], d->list = list;
        memcpy(d->page, page, sizeof d->page);
        memcpy(d->img, img, sizeof d->img);
        d->str[0] = (Object*)aj_get(page[4], UPA_Popstring_String);
        d->str[1] = (Object*)aj_get(page[5], UPA_Popstring_String);
        d->pick[0] = d->pick[1] = 0;
        ti = FindTagItem(MUIA_Imagedisplay_Spec, ((struct opSet*)msg)->ops_AttrList);
        up_imspec_format(digits[0] - '0', "", d->spec);
        if (ti != NULL && ti->ti_Data > 0xFFFFu) {
            strncpy(d->spec, (const char*)ti->ti_Data, sizeof d->spec - 1);
        }
        ia_show(d);
        for (i = 0; i < IA_PATTERNS + IA_VECTORS; i++) {
            DoMethod(img[i], MUIM_Notify, MUIA_Selected, TRUE, (ULONG)obj, 3, UPM_Imageadjust_Pick, (ULONG)(i < IA_PATTERNS ? 0 : 1),
                     (ULONG)(i < IA_PATTERNS ? i : i - IA_PATTERNS));
        }
        DoMethod(kids[0], MUIM_Notify, UPA_Cycle_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imageadjust_Changed);
        DoMethod(page[2], MUIM_Notify, MUIA_Pendisplay_Spec, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imageadjust_Changed);
        DoMethod(page[3], MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imageadjust_Changed);
        for (i = 0; i < 2; i++) {
            if (d->str[i] != NULL) {
                DoMethod(d->str[i], MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imageadjust_Changed);
            }
        }
        DoMethod(list, MUIM_Notify, UPA_List_Active, MUIV_EveryTime, (ULONG)obj, 1, UPM_Imageadjust_Changed);
        return (ULONG)obj;
    }
    case OM_SET:
        d = INST_DATA(cl, obj);
        if ((ti = FindTagItem(MUIA_Imagedisplay_Spec, ((struct opSet*)msg)->ops_AttrList)) != NULL && ti->ti_Data > 0xFFFFu &&
            ti->ti_Data != (ULONG)d->spec) {
            strncpy(d->spec, (const char*)ti->ti_Data, sizeof d->spec - 1);
            ia_show(d);
        }
        break;
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == MUIA_Imagedisplay_Spec) {
            *((struct opGet*)msg)->opg_Storage = (ULONG)((aaimageadjust_data*)INST_DATA(cl, obj))->spec;
            return TRUE;
        }
        break;
    case UPM_Imageadjust_Pick: /* msg: page (0 pattern, 1 vector), image index */
        d = INST_DATA(cl, obj);
        ia_select(d, (int)((ULONG*)msg)[1], (int)((ULONG*)msg)[2]);
        /* fall through: the pick becomes the spec */
    case UPM_Imageadjust_Changed: {
        int kind;
        d = INST_DATA(cl, obj);
        kind = d->digits[aj_get(d->cycle, UPA_Cycle_Active) % strlen(d->digits)] - '0';
        ia_build(d, kind);
        nnset(d->pages, MUIA_Group_ActivePage, (ULONG)kind);
        nnset(d->preview, MUIA_Imagedisplay_Spec, (ULONG)d->spec);
        SetAttrs(obj, MUIA_Imagedisplay_Spec, (ULONG)d->spec, TAG_DONE);
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

/* ---- UP-Frameadjust ---- */

static void fa_show(aaframeadjust_data* d) {
    int v[6], i;
    up_frspec_parse(d->spec, v);
    nnset(d->recessed, MUIA_Selected, (ULONG)v[1]);
    for (i = 0; i < FA_ROWS; i++) {
        nnset(d->slider[i], MUIA_Numeric_Value, (ULONG)v[i == 0 ? 0 : i + 1]);
    }
    nnset(d->preview, MUIA_Framedisplay_Spec, (ULONG)d->spec);
}

static ULONG fa_dispatch(struct IClass* cl, Object* obj, Msg msg) {
    aaframeadjust_data* d;
    struct TagItem* ti;
    int i;
    switch (msg->MethodID) {
    case OM_NEW: {
        struct opSet nm = *(struct opSet*)msg;
        struct TagItem tt[2], ts[4], tk[2], none[] = {{TAG_DONE, 0}}, def[5], grid[2 * FA_ROWS + 2];
        Object *rows[2 * FA_ROWS], *kids[3];
        for (i = 0; i < FA_ROWS; i++) {
            tt[0].ti_Tag = UPA_Text_Contents, tt[0].ti_Data = (ULONG)(uintptr_t)g_frame_rows[i];
            tt[1].ti_Tag = TAG_DONE, tt[1].ti_Data = 0;
            ts[0].ti_Tag = MUIA_Numeric_Min, ts[0].ti_Data = 0;
            ts[1].ti_Tag = MUIA_Numeric_Max, ts[1].ti_Data = 15;
            ts[2].ti_Tag = MUIA_Numeric_Value, ts[2].ti_Data = 0;
            ts[3].ti_Tag = TAG_DONE, ts[3].ti_Data = 0;
            rows[2 * i] = AA_SIBLING(UP_NewText, "UP-Text.mcc", tt);
            rows[2 * i + 1] = AA_SIBLING(UP_NewSlider, "UP-Slider.mcc", ts);
        }
        tk[0].ti_Tag = MUIA_Selected, tk[0].ti_Data = FALSE;
        tk[1].ti_Tag = TAG_DONE, tk[1].ti_Data = 0;
        kids[0] = AA_SIBLING(UP_NewFramedisplay, "UP-Framedisplay.mcc", none);
        kids[1] = AA_SIBLING(UP_NewCheckmark, "UP-Checkmark.mcc", tk);
        kids[2] = NULL;
        if (aj_children(rows, 2 * FA_ROWS, grid)) {
            grid[2 * FA_ROWS].ti_Tag = MUIA_Group_Columns, grid[2 * FA_ROWS].ti_Data = 2;
            grid[2 * FA_ROWS + 1].ti_Tag = TAG_DONE, grid[2 * FA_ROWS + 1].ti_Data = 0;
            kids[2] = MUI_NewObjectA((char*)MUIC_Group, grid);
        }
        def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
        if (!aj_children(kids, 3, def + 1)) {
            return 0;
        }
        def[4].ti_Tag = TAG_MORE, def[4].ti_Data = (ULONG)(uintptr_t)nm.ops_AttrList;
        nm.ops_AttrList = def;
        obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm); /* MUIC_Group disposes its children on failure */
        if (obj == NULL) {
            return 0;
        }
        d = INST_DATA(cl, obj);
        d->preview = kids[0], d->recessed = kids[1];
        for (i = 0; i < FA_ROWS; i++) {
            d->slider[i] = rows[2 * i + 1];
            DoMethod(d->slider[i], MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime, (ULONG)obj, 1, UPM_Frameadjust_Changed);
        }
        DoMethod(d->recessed, MUIM_Notify, MUIA_Selected, MUIV_EveryTime, (ULONG)obj, 1, UPM_Frameadjust_Changed);
        strncpy(d->spec, (const char*)GetTagData(MUIA_Framedisplay_Spec, (ULONG)(uintptr_t) "000000", ((struct opSet*)msg)->ops_AttrList), sizeof d->spec - 1);
        fa_show(d);
        return (ULONG)obj;
    }
    case OM_SET:
        d = INST_DATA(cl, obj);
        if ((ti = FindTagItem(MUIA_Framedisplay_Spec, ((struct opSet*)msg)->ops_AttrList)) != NULL && ti->ti_Data != 0 && ti->ti_Data != (ULONG)d->spec) {
            strncpy(d->spec, (const char*)ti->ti_Data, sizeof d->spec - 1);
            fa_show(d);
        }
        break;
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == MUIA_Framedisplay_Spec) {
            *((struct opGet*)msg)->opg_Storage = (ULONG)((aaframeadjust_data*)INST_DATA(cl, obj))->spec;
            return TRUE;
        }
        break;
    case UPM_Frameadjust_Changed: {
        int v[6];
        d = INST_DATA(cl, obj);
        v[1] = aj_get(d->recessed, MUIA_Selected) != 0;
        for (i = 0; i < FA_ROWS; i++) {
            v[i == 0 ? 0 : i + 1] = (int)aj_get(d->slider[i], MUIA_Numeric_Value);
        }
        up_frspec_format(v, d->spec);
        nnset(d->preview, MUIA_Framedisplay_Spec, (ULONG)d->spec);
        SetAttrs(obj, MUIA_Framedisplay_Spec, (ULONG)d->spec, TAG_DONE);
        return 0;
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG __attribute__((used)) aaimageadjust_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return ia_dispatch(cl, obj, msg);
}
static ULONG __attribute__((used)) aaframeadjust_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return fa_dispatch(cl, obj, msg);
}

#define ADJ_CLASS(name, data, gcls, Ctor) \
    extern ULONG name##_dispatch(void); \
    const struct aa_class_desc name##_class_desc = {MUIC_Group, sizeof(data), name##_dispatch, &gcls}; \
    __asm__(".text\n.even\n.globl _" #name "_dispatch\n_" #name "_dispatch:\n" \
            "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n" \
            "\tjbsr _" #name "_dispatch_c\n\tlea 12(sp),sp\n\trts\n"); \
    Object* Ctor(const struct TagItem* tags) { \
        if (gcls == NULL) { \
            gcls = AA_CLASS_CREATE(&name##_class_desc); \
        } \
        return gcls != NULL ? NewObjectA(gcls->mcc_Class, NULL, (struct TagItem*)tags) : NULL; \
    }

ADJ_CLASS(aaimageadjust, aaimageadjust_data, g_imageadjust_class, UP_NewImageadjust)
ADJ_CLASS(aaframeadjust, aaframeadjust_data, g_frameadjust_class, UP_NewFrameadjust)

/* ---- UP-Backgroundadjust (MUI 5 Backgroundadjust.mui; the SDK names only the class) ----
 * An Imageadjust whose MUIA_Imageadjust_Type defaults to _Background (2: pattern, pen, picture); an explicit type still wins. */
static struct MUI_CustomClass* g_backgroundadjust_class;

static ULONG __attribute__((used)) aabackgroundadjust_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    if (msg->MethodID == OM_NEW && FindTagItem(MUIA_Imageadjust_Type, ((struct opSet*)msg)->ops_AttrList) == NULL) {
        struct opSet nm = *(struct opSet*)msg;
        struct TagItem def[2];
        def[0].ti_Tag = MUIA_Imageadjust_Type, def[0].ti_Data = 2;
        def[1].ti_Tag = TAG_MORE, def[1].ti_Data = (ULONG)(uintptr_t)nm.ops_AttrList;
        nm.ops_AttrList = def;
        return ia_dispatch(cl, obj, (Msg)&nm);
    }
    return ia_dispatch(cl, obj, msg);
}

ADJ_CLASS(aabackgroundadjust, aaimageadjust_data, g_backgroundadjust_class, UP_NewBackgroundadjust)
