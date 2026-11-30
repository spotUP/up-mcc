/* UP-Lamp: MUI5 Lamp.mcc equivalent (OpenMUI workbench/classes/zune/lamp). Dispatcher pattern of mui_aacolorfield_class.c. A small
 * square lamp in one colour inside a 1 pixel outline: a MUIV_Lamp_Color_* preset, a ULONG[3] of 32 bit guns, Red/Green/Blue or a
 * pen spec text (src/map/up_penspec.h). Size by MUIA_Lamp_Type, 5..9 px scaled by the font. */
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

#include "map/up_penspec.h"
#include "mui_aa_draw.h"

typedef struct aalamp_data {
    ULONG type, ctype, color; /* MUIA_Lamp_Type, MUIA_Lamp_ColorType, the preset (ColorType_Color) */
    ULONG gun[3];             /* 32 bit guns of the lamp colour; MUIA_Lamp_Color answers a pointer here outside ColorType_Color */
    char spec[UP_PENSPEC_LEN];
    uint32_t rgb;             /* 0xRRGGBB drawn */
    aa_ctx aa;
} aalamp_data;

static struct MUI_CustomClass* g_lamp_class;

static void aalamp_guns_from_rgb(aalamp_data* d) {
    d->gun[0] = up_penspec_gun32(d->rgb >> 16), d->gun[1] = up_penspec_gun32(d->rgb >> 8), d->gun[2] = up_penspec_gun32(d->rgb);
}

/* Applies the Lamp tags of a list; returns whether the colour changed. A pen spec of kind CMAP/MUI keeps the last colour
 * (shortcut: no pen lookup, as UP-Pendisplay would need the screen; upgrade if an app sets lamps by pen number). */
static int aalamp_apply(aalamp_data* d, const struct TagItem* tags) {
    struct TagItem* ti;
    struct TagItem* state = (struct TagItem*)tags;
    uint32_t was = d->rgb;
    while ((ti = NextTagItem(&state)) != NULL) {
        switch (ti->ti_Tag) {
        case MUIA_Lamp_Type:
            d->type = ti->ti_Data;
            break;
        case MUIA_Lamp_Color:
            if (ti->ti_Data < UP_LAMP_PRESETS) {
                d->ctype = MUIV_Lamp_ColorType_Color, d->color = ti->ti_Data, d->rgb = up_lamp_preset_rgb(ti->ti_Data);
                aalamp_guns_from_rgb(d);
            } else {
                const ULONG* g = (const ULONG*)ti->ti_Data;
                d->ctype = MUIV_Lamp_ColorType_UserDefined, d->gun[0] = g[0], d->gun[1] = g[1], d->gun[2] = g[2];
                d->rgb = up_penspec_rgb24(g[0], g[1], g[2]);
            }
            break;
        case MUIA_Lamp_Red:
        case MUIA_Lamp_Green:
        case MUIA_Lamp_Blue:
            d->ctype = MUIV_Lamp_ColorType_UserDefined;
            d->gun[ti->ti_Tag == MUIA_Lamp_Red ? 0 : ti->ti_Tag == MUIA_Lamp_Green ? 1 : 2] = ti->ti_Data;
            d->rgb = up_penspec_rgb24(d->gun[0], d->gun[1], d->gun[2]);
            break;
        case MUIA_Lamp_PenSpec: {
            up_penspec_t p;
            if (ti->ti_Data != 0) {
                strncpy(d->spec, (const char*)ti->ti_Data, sizeof d->spec - 1);
                d->ctype = MUIV_Lamp_ColorType_PenSpec;
                if (up_penspec_parse(d->spec, &p) == UP_PEN_RGB) {
                    d->gun[0] = p.r, d->gun[1] = p.g, d->gun[2] = p.b, d->rgb = up_penspec_rgb24(p.r, p.g, p.b);
                }
            }
            break;
        }
        }
    }
    return d->rgb != was;
}

static ULONG aalamp_setup(struct IClass* cl, Object* obj, Msg msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->rgb);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    return TRUE;
}

static ULONG aalamp_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

/* the lamp side: the MUI5 size in px at an 8 px font, scaled to the font so it reads beside text on every tier */
static int aalamp_side(const aalamp_data* d) {
    return up_lamp_size_px(d->type) * (d->aa.font_px > 8 ? d->aa.font_px : 8) / 8;
}

static ULONG aalamp_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    int s = aalamp_side(d);
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += s;
    msg->MinMaxInfo->DefWidth += s;
    msg->MinMaxInfo->MaxWidth += s;
    msg->MinMaxInfo->MinHeight += s;
    msg->MinMaxInfo->DefHeight += s;
    msg->MinMaxInfo->MaxHeight += s;
    return 0;
}

static ULONG aalamp_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_erase(&d->aa, obj, l, t, w, h);
    aa_rect(&d->aa, rp, l, t, l + w - 1, t + h - 1, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    if (w > 2 && h > 2) {
        aa_rect(&d->aa, rp, l + 1, t + 1, l + w - 2, t + h - 2, d->rgb);
    }
    return 0;
}

static ULONG aalamp_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aalamp_data* d;
    struct opSet nm;
    struct TagItem def[2];
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = TAG_MORE, def[1].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->type = MUIV_Lamp_Type_Medium;
    d->ctype = MUIV_Lamp_ColorType_Color; /* MUIV_Lamp_Color_Off: black */
    aalamp_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aalamp_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    ULONG type = d->type;
    if (aalamp_apply(d, msg->ops_AttrList) && aa_live(obj)) {
        aa_hold(&d->aa, d->rgb); /* a new colour on a palette screen needs its pen before the redraw */
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
    if (type != d->type && aa_live(obj)) {
        Object *parent = NULL; /* new size: relayout, as mui_aabtn_class.c does */
        GetAttr(MUIA_Parent, obj, (ULONG*)&parent);
        if (parent != NULL && DoMethod(parent, MUIM_Group_InitChange)) {
            DoMethod(parent, MUIM_Group_ExitChange);
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aalamp_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aalamp_data* d = INST_DATA(cl, obj);
    switch (msg->opg_AttrID) {
    case MUIA_Lamp_Type:
        *msg->opg_Storage = d->type;
        return TRUE;
    case MUIA_Lamp_ColorType:
        *msg->opg_Storage = d->ctype;
        return TRUE;
    case MUIA_Lamp_Color:
        *msg->opg_Storage = d->ctype == MUIV_Lamp_ColorType_Color ? d->color : (ULONG)d->gun;
        return TRUE;
    case MUIA_Lamp_Red:
    case MUIA_Lamp_Green:
    case MUIA_Lamp_Blue:
        *msg->opg_Storage = d->gun[msg->opg_AttrID == MUIA_Lamp_Red ? 0 : msg->opg_AttrID == MUIA_Lamp_Green ? 1 : 2];
        return TRUE;
    case MUIA_Lamp_PenSpec:
        *msg->opg_Storage = (ULONG)d->spec;
        return TRUE;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aalamp_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aalamp_dispatch(void);
const struct aa_class_desc aalamp_class_desc = {MUIC_Area, sizeof(aalamp_data), aalamp_dispatch, &g_lamp_class};
__asm__(".text\n.even\n.globl _aalamp_dispatch\n_aalamp_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aalamp_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aalamp_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aalamp_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aalamp_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        return aalamp_get(cl, obj, (struct opGet*)msg);
    case MUIM_Setup:
        return aalamp_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aalamp_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aalamp_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aalamp_draw(cl, obj, (struct MUIP_Draw*)msg);
    case MUIM_Lamp_SetRGB: { /* MUI5: (red, green, blue) as 32 bit guns */
        struct TagItem t[4] = {{MUIA_Lamp_Red, ((ULONG*)msg)[1]}, {MUIA_Lamp_Green, ((ULONG*)msg)[2]}, {MUIA_Lamp_Blue, ((ULONG*)msg)[3]}, {TAG_DONE, 0}};
        return SetAttrsA(obj, t);
    }
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewLamp(const struct TagItem* tags) {
    if (g_lamp_class == NULL) {
        g_lamp_class = AA_CLASS_CREATE(&aalamp_class_desc);
    }
    return g_lamp_class != NULL ? NewObjectA(g_lamp_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
