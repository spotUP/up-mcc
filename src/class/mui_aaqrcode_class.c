/* UP-Qrcode (MUIC_Area): a QR code of UPA_Qrcode_Text, the MUI gap B5 Qrcode. Encoder in src/map/up_qr.c (byte mode, levels L/M/Q/H
 * by UPA_Qrcode_ECC, versions 1..40, so at most UP_QR_MAX_BYTES bytes at level L; text past the level's capacity draws nothing). Dark modules on white inside the 4 module quiet
 * zone the standard asks for, whole pixels per module, centred. Draw pattern of mui_aalamp_class.c. */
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

#include "map/up_qr.h"
#include "mui_aa_draw.h"

#define QR_DARK 0x000000u
#define QR_LIGHT 0xFFFFFFu /* scanners want dark on light whatever the theme */

typedef struct aaqrcode_data {
    char* text;       /* AllocVec copy, NULL: no text */
    int side;         /* 0: no code */
    int ecc;          /* UPA_Qrcode_ECC, UP_QR_ECC_L..H */
    unsigned char* m; /* UP_QR_BUF bytes: modules then encoder work area, allocated with the first text */
    aa_ctx aa;
} aaqrcode_data;

static struct MUI_CustomClass* g_qrcode_class;

/* returns whether the side changed (a relayout) */
static int aaqrcode_apply(aaqrcode_data* d, const struct TagItem* tags) {
    struct TagItem* ti = FindTagItem(UPA_Qrcode_Text, (struct TagItem*)tags);
    struct TagItem* te = FindTagItem(UPA_Qrcode_ECC, (struct TagItem*)tags);
    int was = d->side;
    if (te != NULL) {
        d->ecc = (int)te->ti_Data & 3;
    }
    if (ti != NULL) {
        const char* s = (const char*)ti->ti_Data;
        int n = s != NULL ? (int)strlen(s) : 0;
        if (d->text != NULL) {
            FreeVec(d->text);
        }
        d->text = n > 0 && n <= UP_QR_MAX_BYTES ? (char*)AllocVec((ULONG)n + 1, MEMF_ANY) : NULL;
        if (d->text != NULL) {
            memcpy(d->text, s, (size_t)n + 1);
        }
    }
    if ((ti != NULL || te != NULL) && d->m == NULL && d->text != NULL) {
        d->m = (unsigned char*)AllocVec(UP_QR_BUF, MEMF_ANY); /* 41 KB: only once there is text to encode */
    }
    if (ti != NULL || te != NULL) {
        d->side = d->text != NULL && d->m != NULL ? up_qr_encode(d->text, (int)strlen(d->text), d->ecc, d->m) : 0;
    }
    return d->side != was;
}

static ULONG aaqrcode_setup(struct IClass* cl, Object* obj, Msg msg) {
    aaqrcode_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, QR_DARK);
    aa_hold(&d->aa, QR_LIGHT);
    return TRUE;
}

static ULONG aaqrcode_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aa_cleanup(&((aaqrcode_data*)INST_DATA(cl, obj))->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaqrcode_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aaqrcode_data* d = INST_DATA(cl, obj);
    int q = (d->side > 0 ? d->side : 21) + 8; /* modules with the quiet zone */
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->MinWidth += q * 2;
    msg->MinMaxInfo->DefWidth += q * 3;
    msg->MinMaxInfo->MaxWidth += MUI_MAXMAX;
    msg->MinMaxInfo->MinHeight += q * 2;
    msg->MinMaxInfo->DefHeight += q * 3;
    msg->MinMaxInfo->MaxHeight += MUI_MAXMAX;
    return 0;
}

static ULONG aaqrcode_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aaqrcode_data* d = INST_DATA(cl, obj);
    struct RastPort* rp;
    int l, t, w, h, q, px, ox, oy;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_erase(&d->aa, obj, l, t, w, h);
    if (d->side == 0) {
        return 0;
    }
    q = d->side + 8;
    px = (w < h ? w : h) / q;
    if (px < 1) {
        return 0;
    }
    ox = l + (w - px * q) / 2, oy = t + (h - px * q) / 2;
    aa_rect(&d->aa, rp, ox, oy, ox + px * q - 1, oy + px * q - 1, QR_LIGHT);
    for (int y = 0; y < d->side; y++) {
        for (int x = 0; x < d->side; x++) {
            if (d->m[y * d->side + x]) {
                int x0 = ox + (x + 4) * px, y0 = oy + (y + 4) * px;
                aa_rect(&d->aa, rp, x0, y0, x0 + px - 1, y0 + px - 1, QR_DARK);
            }
        }
    }
    return 0;
}

static ULONG aaqrcode_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaqrcode_data* d;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    aaqrcode_apply(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaqrcode_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaqrcode_data* d = INST_DATA(cl, obj);
    int moved = aaqrcode_apply(d, msg->ops_AttrList);
    if ((FindTagItem(UPA_Qrcode_Text, msg->ops_AttrList) != NULL || FindTagItem(UPA_Qrcode_ECC, msg->ops_AttrList) != NULL) && aa_live(obj)) {
        if (moved) {
            Object* parent = NULL; /* new version, new size: relayout, as mui_aalamp_class.c does */
            GetAttr(MUIA_Parent, obj, (ULONG*)&parent);
            if (parent != NULL && DoMethod(parent, MUIM_Group_InitChange)) {
                DoMethod(parent, MUIM_Group_ExitChange);
            }
        }
        aa_redraw(obj, MADF_DRAWOBJECT);
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG __attribute__((used)) aaqrcode_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaqrcode_dispatch(void);
const struct aa_class_desc aaqrcode_class_desc = {MUIC_Area, sizeof(aaqrcode_data), aaqrcode_dispatch, &g_qrcode_class};
__asm__(".text\n.even\n.globl _aaqrcode_dispatch\n_aaqrcode_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaqrcode_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaqrcode_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaqrcode_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aaqrcode_set(cl, obj, (struct opSet*)msg);
    case OM_DISPOSE: {
        aaqrcode_data* d = INST_DATA(cl, obj);
        if (d->text != NULL) {
            FreeVec(d->text);
        }
        if (d->m != NULL) {
            FreeVec(d->m);
        }
        break;
    }
    case OM_GET:
        if (((struct opGet*)msg)->opg_AttrID == UPA_Qrcode_Text) {
            const char* t = ((aaqrcode_data*)INST_DATA(cl, obj))->text;
            *((struct opGet*)msg)->opg_Storage = (ULONG)(t != NULL ? t : "");
            return TRUE;
        }
        if (((struct opGet*)msg)->opg_AttrID == UPA_Qrcode_ECC) {
            *((struct opGet*)msg)->opg_Storage = (ULONG)((aaqrcode_data*)INST_DATA(cl, obj))->ecc;
            return TRUE;
        }
        break;
    case MUIM_Setup:
        return aaqrcode_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aaqrcode_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aaqrcode_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aaqrcode_draw(cl, obj, (struct MUIP_Draw*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

Object* UP_NewQrcode(const struct TagItem* tags) {
    if (g_qrcode_class == NULL) {
        g_qrcode_class = AA_CLASS_CREATE(&aaqrcode_class_desc);
    }
    return g_qrcode_class != NULL ? NewObjectA(g_qrcode_class->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}
