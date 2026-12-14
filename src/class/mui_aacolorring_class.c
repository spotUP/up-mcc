/* UP-Colorring: Colorring.mui equivalent. The MUI 5 SDK gives only the class name, so it answers the public Coloradjust ids
 * (MUIA_Coloradjust_Red, _Green, _Blue as 32-bit guns, MUIA_Coloradjust_RGB as a pointer to three of them), as
 * mui_aapenadjust_class.c does. A hue ring around a swatch of the current colour; a click on the ring sets the hue and keeps
 * saturation and value. The ring is drawn in 4 px chunks so a palette screen needs few pens. Mouse pattern of mui_aadial_class.c. */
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

#include "mui_aa_draw.h"

#define AARING_CHUNK 4

typedef struct aaring_data {
    ULONG rgb[3]; /* 32-bit guns; MUIA_Coloradjust_RGB answers this array */
    int shown;
    struct MUI_EventHandlerNode ehn;
    aa_ctx aa;
} aaring_data;

static struct MUI_CustomClass* g_colorring_class;

static uint32_t aaring_rgb24(const ULONG* g) {
    return ((g[0] >> 24) << 16) | ((g[1] >> 24) << 8) | (g[2] >> 24);
}

/* Integer hue 0..359 of the vector (dx, dy), 0 = right, counter-clockwise; octant-linear, within a few degrees. */
static int aaring_hue(long dx, long dy) {
    long ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int a;
    dy = -dy; /* screen y grows down */
    if (ax == 0 && ay == 0) return 0;
    a = ax >= ay ? (int)(45 * ay / ax) : 90 - (int)(45 * ax / ay);
    if (dx < 0 && dy >= 0) a = 180 - a;
    else if (dx < 0 && dy < 0) a = 180 + a;
    else if (dx >= 0 && dy < 0) a = 360 - a;
    return a % 360;
}

/* HSV (h 0..359, s and v 0..255) to 0xRRGGBB. */
static uint32_t aaring_hsv(int h, int s, int v) {
    int i = h / 60, f = (h % 60) * 255 / 60;
    int p = v * (255 - s) / 255, q = v * (255 - s * f / 255) / 255, t = v * (255 - s * (255 - f) / 255) / 255;
    int r, g, b;
    switch (i) {
    case 0: r = v, g = t, b = p; break;
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    default: r = v, g = p, b = q; break;
    }
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void aaring_sv(uint32_t rgb, int* s, int* v) {
    int r = (int)(rgb >> 16) & 255, g = (int)(rgb >> 8) & 255, b = (int)rgb & 255;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    *v = mx;
    *s = mx == 0 ? 0 : (mx - mn) * 255 / mx;
}

static int aaring_apply(aaring_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    int changed = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        if (ti->ti_Tag == MUIA_Coloradjust_Red) {
            d->rgb[0] = ti->ti_Data, changed = 1;
        } else if (ti->ti_Tag == MUIA_Coloradjust_Green) {
            d->rgb[1] = ti->ti_Data, changed = 1;
        } else if (ti->ti_Tag == MUIA_Coloradjust_Blue) {
            d->rgb[2] = ti->ti_Data, changed = 1;
        } else if (ti->ti_Tag == MUIA_Coloradjust_RGB && ti->ti_Data != 0 && (ULONG*)ti->ti_Data != d->rgb) {
            memcpy(d->rgb, (const ULONG*)ti->ti_Data, sizeof d->rgb), changed = 1;
        }
    }
    return changed;
}

static ULONG aaring_setup(struct IClass* cl, Object* obj, Msg msg) {
    aaring_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_DIVIDER]);
    d->ehn.ehn_Priority = 0;
    d->ehn.ehn_Flags = 0;
    d->ehn.ehn_Object = obj;
    d->ehn.ehn_Class = cl;
    d->ehn.ehn_Events = IDCMP_MOUSEBUTTONS;
    DoMethod(_win(obj), MUIM_Window_AddEventHandler, (ULONG)&d->ehn);
    return TRUE;
}

static ULONG aaring_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aaring_data* d = INST_DATA(cl, obj);
    DoMethod(_win(obj), MUIM_Window_RemEventHandler, (ULONG)&d->ehn);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaring_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aaring_data* d = INST_DATA(cl, obj);
    int u = d->aa.font_px > 8 ? d->aa.font_px : 8;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += 5 * u;
    msg->MinMaxInfo->DefWidth += 8 * u;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += 5 * u;
    msg->MinMaxInfo->DefHeight += 8 * u;
    msg->MinMaxInfo->MaxHeight += MUI_MAXMAX;
    return 0;
}

/* Ring geometry: centre and the squared inner and outer radii. */
static void aaring_geom(Object* obj, long* cx, long* cy, long* ro, long* ri) {
    long w = _mwidth(obj), h = _mheight(obj), r = (w < h ? w : h) / 2;
    *cx = _mleft(obj) + w / 2, *cy = _mtop(obj) + h / 2;
    *ro = r, *ri = r * 2 / 3;
}

static ULONG aaring_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aaring_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    long cx, cy, ro, ri, y, x, sw;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    aaring_geom(obj, &cx, &cy, &ro, &ri);
    if (msg->flags & MADF_DRAWOBJECT) {
        aa_erase(&d->aa, obj, _mleft(obj), _mtop(obj), _mwidth(obj), _mheight(obj));
        for (y = -ro; y < ro; y++) {
            for (x = -ro; x < ro; x += AARING_CHUNK) {
                long mx = x + AARING_CHUNK / 2, d2 = mx * mx + y * y;
                if (d2 < ro * ro && d2 >= ri * ri) {
                    aa_rect(&d->aa, rp, (int)(cx + x), (int)(cy + y), (int)(cx + x + AARING_CHUNK - 1), (int)(cy + y),
                            aaring_hsv(aaring_hue(mx, y), 255, 255));
                }
            }
        }
    }
    sw = ri * 7 / 10; /* the swatch fits inside the inner circle */
    if (sw > 1) {
        aa_rect(&d->aa, rp, (int)(cx - sw), (int)(cy - sw), (int)(cx + sw - 1), (int)(cy + sw - 1), d->aa.tok[SEL_GUI_TOKEN_DIVIDER]);
        aa_rect(&d->aa, rp, (int)(cx - sw + 1), (int)(cy - sw + 1), (int)(cx + sw - 2), (int)(cy + sw - 2), aaring_rgb24(d->rgb));
    }
    return 0;
}

static ULONG aaring_handle(struct IClass* cl, Object* obj, struct MUIP_HandleEvent* msg) {
    aaring_data* d = INST_DATA(cl, obj);
    struct IntuiMessage* im = msg->imsg;
    long cx, cy, ro, ri, dx, dy, d2;
    int s, v;
    uint32_t c;
    ULONG g[3];
    if (im == NULL || im->Class != IDCMP_MOUSEBUTTONS || im->Code != SELECTDOWN || !aa_inside(d->shown, obj, im)) {
        return 0;
    }
    aaring_geom(obj, &cx, &cy, &ro, &ri);
    dx = im->MouseX - cx, dy = im->MouseY - cy, d2 = dx * dx + dy * dy;
    if (d2 >= ro * ro || d2 < ri * ri) {
        return 0;
    }
    aaring_sv(aaring_rgb24(d->rgb), &s, &v);
    if (v == 0) v = 255; /* black has no hue: a click picks the pure hue */
    if (s == 0) s = 255;
    c = aaring_hsv(aaring_hue(dx, dy), s, v);
    g[0] = ((c >> 16) & 255) * 0x01010101UL, g[1] = ((c >> 8) & 255) * 0x01010101UL, g[2] = (c & 255) * 0x01010101UL;
    /* through OM_SET, so the superclass notifies every gun and the array */
    SetAttrs(obj, MUIA_Coloradjust_Red, g[0], MUIA_Coloradjust_Green, g[1], MUIA_Coloradjust_Blue, g[2], MUIA_Coloradjust_RGB,
             (ULONG)(uintptr_t)d->rgb, TAG_DONE);
    return MUI_EventHandlerRC_Eat;
}

static ULONG aaring_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaring_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->rgb[0] = 0xFFFFFFFFUL; /* red until the app says otherwise */
    aaring_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaring_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aaring_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Coloradjust_Red: *msg->opg_Storage = d->rgb[0]; return TRUE;
    case MUIA_Coloradjust_Green: *msg->opg_Storage = d->rgb[1]; return TRUE;
    case MUIA_Coloradjust_Blue: *msg->opg_Storage = d->rgb[2]; return TRUE;
    case MUIA_Coloradjust_RGB: *msg->opg_Storage = (ULONG)(uintptr_t)d->rgb; return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaring_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aacolorring_dispatch(void);
const struct aa_class_desc aacolorring_class_desc = {MUIC_Area, sizeof(aaring_data), aacolorring_dispatch, &g_colorring_class};
__asm__(".text\n.even\n.globl _aacolorring_dispatch\n_aacolorring_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaring_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaring_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    AA_SHOWN_CASES(aaring_data)
    case OM_NEW:
        return aaring_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        if (aaring_apply(INST_DATA(cl, obj), ((struct opSet*)msg)->ops_AttrList) && aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWUPDATE);
        }
        return DoSuperMethodA(cl, obj, msg);
    case OM_GET:
        return aaring_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aaring_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aaring_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aaring_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aaring_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_HandleEvent:
        return aaring_handle(cl, obj, (struct MUIP_HandleEvent*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewColorring(const struct TagItem* tags) {
    if (g_colorring_class == NULL) {
        g_colorring_class = AA_CLASS_CREATE(&aacolorring_class_desc);
    }
    return g_colorring_class != NULL ? NewObjectA(g_colorring_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
