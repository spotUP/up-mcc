/* UP-Calendar: Calendar.mcc equivalent (public ids of the Zune/AROS calendar.h; the MUI 5 SDK ships no Calendar header). A month
 * grid: a row of day labels, then up to six weeks of day numbers; a click on a day sets MUIA_Calendar_MonthDay, which notifies.
 * MUIA_Calendar_Date takes and answers a struct ClockData (utility/date.h); only mday, month and year are used. Draw pattern of
 * mui_aabusy_class.c, mouse pattern of mui_aadial_class.c. */
#include <mcc/up.h>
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
#include <utility/date.h>

#include "mui_aa_draw.h"

typedef struct aacal_data {
    struct ClockData cd; /* mday 1.., month 1..12, year */
    STRPTR* labels;      /* MUIA_Calendar_DayLabels, 7 strings from Sunday; NULL = built-in */
    int shown;
    struct MUI_EventHandlerNode ehn;
    aa_ctx aa;
} aacal_data;

static struct MUI_CustomClass* g_calendar_class;
static const char* const aacal_default_labels[7] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};

static int aacal_leap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int aacal_days(int m, int y) {
    static const UBYTE n[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && aacal_leap(y) ? 29 : n[(m - 1) % 12];
}

/* Weekday of the first of the month, 0 = Sunday (Sakamoto). */
static int aacal_first_wday(int m, int y) {
    static const UBYTE t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + 1) % 7;
}

static void aacal_clamp(aacal_data* d) {
    int n;
    if (d->cd.month < 1) d->cd.month = 1;
    if (d->cd.month > 12) d->cd.month = 12;
    if (d->cd.year < 1) d->cd.year = 1978;
    n = aacal_days(d->cd.month, d->cd.year);
    if (d->cd.mday < 1) d->cd.mday = 1;
    if (d->cd.mday > n) d->cd.mday = (UWORD)n;
}

static int aacal_apply(aacal_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    int changed = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        switch (ti->ti_Tag) {
        case MUIA_Calendar_Date:
            if (ti->ti_Data != 0) {
                const struct ClockData* c = (const struct ClockData*)ti->ti_Data;
                d->cd.mday = c->mday, d->cd.month = c->month, d->cd.year = c->year, changed = 1;
            }
            break;
        case MUIA_Calendar_MonthDay: d->cd.mday = (UWORD)ti->ti_Data, changed = 1; break;
        case MUIA_Calendar_MonthDay0: d->cd.mday = (UWORD)(ti->ti_Data + 1), changed = 1; break;
        case MUIA_Calendar_Month: d->cd.month = (UWORD)ti->ti_Data, changed = 1; break;
        case MUIA_Calendar_Month0: d->cd.month = (UWORD)(ti->ti_Data + 1), changed = 1; break;
        case MUIA_Calendar_Year: d->cd.year = (UWORD)ti->ti_Data, changed = 1; break;
        case MUIA_Calendar_DayLabels: d->labels = (STRPTR*)ti->ti_Data; break;
        }
    }
    aacal_clamp(d);
    return changed;
}

static const char* aacal_label(const aacal_data* d, int i) {
    return d->labels != NULL && d->labels[i] != NULL ? (const char*)d->labels[i] : aacal_default_labels[i];
}

static ULONG aacal_setup(struct IClass* cl, Object* obj, Msg msg) {
    aacal_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_ACCENT_TEXT]);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEBUTTONS;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aacal_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aacal_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

/* Cell size: the widest of "00" and the labels, plus padding. */
static void aacal_cell(aacal_data* d, Object* obj, int* cw, int* ch) {
    int i, w = aa_text_width(&d->aa, obj, "00");
    for (i = 0; i < 7; i++) {
        int lw = aa_text_width(&d->aa, obj, aacal_label(d, i));
        if (lw > w) w = lw;
    }
    *cw = w + 6;
    *ch = aa_text_height(&d->aa, obj) + 4;
}

static ULONG aacal_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aacal_data* d = INST_DATA(cl, obj);
    int cw, ch;
    DoSuperMethodA(cl, obj, (Msg)msg);
    aacal_cell(d, obj, &cw, &ch);
    msg->MinMaxInfo->MinWidth += 7 * cw;
    msg->MinMaxInfo->DefWidth += 7 * cw;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += 7 * ch;
    msg->MinMaxInfo->DefHeight += 7 * ch;
    msg->MinMaxInfo->MaxHeight += MUI_MAXMAX;
    return 0;
}

static ULONG aacal_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aacal_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h, cw, ch, th, i, first, n;
    uint32_t bg = d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED];
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_rect(&d->aa, rp, l, t, l + w - 1, t + h - 1, bg);
    cw = w / 7, ch = h / 7, th = aa_text_height(&d->aa, obj);
    if (cw < 2 || ch < 2) {
        return 0;
    }
    for (i = 0; i < 7; i++) {
        const char* s = aacal_label(d, i);
        aa_text(&d->aa, obj, rp, l + i * cw + (cw - aa_text_width(&d->aa, obj, s)) / 2, t + (ch - th) / 2, s,
                d->aa.tok[SEL_GUI_TOKEN_TEXT_MUTED], bg);
    }
    first = aacal_first_wday(d->cd.month, d->cd.year);
    n = aacal_days(d->cd.month, d->cd.year);
    for (i = 1; i <= n; i++) {
        int cell = first + i - 1, x = l + (cell % 7) * cw, y = t + (1 + cell / 7) * ch;
        char buf[3];
        uint32_t fg = d->aa.tok[SEL_GUI_TOKEN_TEXT], cb = bg;
        buf[0] = (char)(i >= 10 ? '0' + i / 10 : ' '), buf[1] = (char)('0' + i % 10), buf[2] = 0;
        if (i == d->cd.mday) {
            cb = d->aa.tok[SEL_GUI_TOKEN_ACCENT], fg = d->aa.tok[SEL_GUI_TOKEN_ACCENT_TEXT];
            aa_rect(&d->aa, rp, x + 1, y, x + cw - 2, y + ch - 1, cb);
        }
        aa_text(&d->aa, obj, rp, x + (cw - aa_text_width(&d->aa, obj, buf)) / 2, y + (ch - th) / 2, buf, fg, cb);
    }
    return 0;
}

static ULONG aacal_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aacal_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    int cw, ch, col, row, day;
    if (im == NULL || im->Class != IDCMP_MOUSEBUTTONS || im->Code != SELECTDOWN || !aa_inside(d->shown, obj, im)) {
        return 0;
    }
    cw = _mwidth(obj) / 7, ch = _mheight(obj) / 7;
    if (cw < 1 || ch < 1) {
        return 0;
    }
    col = (im->MouseX - _mleft(obj)) / cw, row = (im->MouseY - _mtop(obj)) / ch;
    day = (row - 1) * 7 + col - aacal_first_wday(d->cd.month, d->cd.year) + 1;
    if (row >= 1 && col < 7 && day >= 1 && day <= aacal_days(d->cd.month, d->cd.year)) {
        set(obj, MUIA_Calendar_MonthDay, (ULONG)day); /* through OM_SET, so the superclass notifies */
    }
    return MUI_EventHandlerRC_Eat;
}

static ULONG aacal_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aacal_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    {
        ULONG secs = 0, micros = 0;
        CurrentTime(&secs, &micros);
        Amiga2Date(secs, &d->cd); /* today by default */
    }
    aacal_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aacal_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aacal_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Calendar_Date: *msg->opg_Storage = (ULONG)(uintptr_t)&d->cd; return TRUE;
    case MUIA_Calendar_MonthDay: *msg->opg_Storage = d->cd.mday; return TRUE;
    case MUIA_Calendar_MonthDay0: *msg->opg_Storage = (ULONG)(d->cd.mday - 1); return TRUE;
    case MUIA_Calendar_Month: *msg->opg_Storage = d->cd.month; return TRUE;
    case MUIA_Calendar_Month0: *msg->opg_Storage = (ULONG)(d->cd.month - 1); return TRUE;
    case MUIA_Calendar_Year: *msg->opg_Storage = d->cd.year; return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aacal_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aacalendar_dispatch(void);
const struct aa_class_desc aacalendar_class_desc = {MUIC_Area, sizeof(aacal_data), aacalendar_dispatch, &g_calendar_class};
__asm__(".text\n.even\n.globl _aacalendar_dispatch\n_aacalendar_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aacal_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aacal_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    AA_SHOWN_CASES(aacal_data)
    case OM_NEW:
        return aacal_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        if (aacal_apply(INST_DATA(cl, obj), ((struct opSet*)msg)->ops_AttrList) && aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
        return DoSuperMethodA(cl, obj, msg);
    case OM_GET:
        return aacal_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aacal_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aacal_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aacal_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aacal_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aacal_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewCalendar(const struct TagItem* tags) {
    if (g_calendar_class == NULL) {
        g_calendar_class = AA_CLASS_CREATE(&aacalendar_class_desc);
    }
    return g_calendar_class != NULL ? NewObjectA(g_calendar_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
