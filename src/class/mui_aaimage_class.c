/* UP-Image. Dispatcher pattern of mui_aacolorfield_class.c. The picture comes from picture.datatype (loaded at Setup, remapped to the window
 * screen, kept until Cleanup) or from a caller bitmap. It is blitted exact; the scaled copy for UPA_Image_Fit is made once per size.
 * Without datatypes.library, picture.datatype or a readable file the box shows only its outline.
 * MUIC_Bitmap / MUIC_Bodychunk: a body is unpacked into an own planar bitmap (mui_aa_body_unpack); a caller bitmap or a body with
 * SourceColors or a MappingTable is copied pixel by pixel through the pen table into a remapped bitmap; a transparent colour or a body
 * mask plane becomes a chip-RAM mask for BltMaskBitMapRastPort. All of it is built at Setup and freed at Cleanup.
 * MUIC_Pixmap / MUIC_Rawimage (MUI gap B1): CLUT8, RGB24 or ARGB32 pixel data (raw or RLE) is decoded by mui_aa_pixmap_decode and filled
 * as exact RGB into a friend bitmap of the screen; ARGB alpha becomes the mask. UP-Bitmap, UP-Bodychunk, UP-Dtpic, UP-Pixmap and UP-Rawimage
 * are this class under the MUI names (one dispatcher, own class descs). */
#include "mui_aaimage_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <datatypes/pictureclass.h>
#include <dos/dosextens.h>
#include <graphics/gfx.h>
#include <graphics/gfxmacros.h>
#include <graphics/scale.h>
#include <graphics/view.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <proto/exec.h>
#include "mui_gfxbase.h"
#define DataTypesBase up_mcc_image_DataTypesBase /* own base symbol: the library is opened per use, not by libnix */
#include <proto/datatypes.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "map/mui_aa.h"
#include "mui_aa_draw.h"

extern struct Library* MUIMasterBase;
struct Library* DataTypesBase;
static int g_dt_users; /* instances holding the shared base open */

typedef struct aaimage_data {
    char file[256];
    struct BitMap* user_bm;           /* UPA_Image_Bitmap, not owned */
    Object* dt;                       /* picture.datatype object, owned, only between Setup and Cleanup */
    struct BitMap* dt_bm;             /* the datatype's remapped bitmap, owned by dt */
    struct BitMap* scaled;            /* cache for Fit, owned */
    int sw, sh, scaled_w, scaled_h;   /* source size, cached size */
    int fit, has_lib;
    const ULONG* colors;              /* UPA_Image_SourceColors, not owned */
    const UBYTE* map;                 /* UPA_Image_MappingTable, not owned */
    const UBYTE* body;                /* UPA_Image_Body, not owned */
    struct BitMap* body_bm;           /* the unpacked body, owned */
    struct BitMap* remap_bm;          /* the remapped copy, owned */
    UBYTE* mask;                      /* mask of the drawn bitmap, owned, chip RAM */
    struct ColorMap* cm;              /* where the pens in got came from */
    int bw, bh, prec, transp, use_friend, comp, depth, masking, mbpr;
    const UBYTE* pdata;               /* MUIA_Pixmap_Data / MUIA_Rawimage_Data pixels, not owned */
    const ULONG* pclut;               /* MUIA_Pixmap_CLUT, not owned */
    ULONG psize;                      /* bytes in pdata (MUIA_Pixmap_CompressedSize; w*h*bpp when raw) */
    int pformat, pcomp;               /* MUIV_Pixmap_Format_*, MUIV_Pixmap_Compression_* */
    ULONG got[8];                     /* bit i = pens[i] was obtained and is released at Cleanup */
    UBYTE pens[256];
    aa_ctx aa;
    int nbtype;     /* MUIA_NBitmap_Type: how MUIA_NBitmap_Normal is read */
    ULONG nbnormal; /* MUIA_NBitmap_Normal: file name or pixel data, resolved after the tag loop (Type may come later) */
} aaimage_data;

static struct MUI_CustomClass *g_image_class, *g_bitmap_class, *g_bodychunk_class, *g_dtpic_class, *g_pixmap_class, *g_rawimage_class, *g_nbitmap_class;

/* A planar bitmap whose rows hold all planes: BytesPerRow is the plane row times the depth. No mask fits such a source everywhere:
 * graphics V39/V40 step the mask by BytesPerRow, V45 by the plane row (the AGA rig too). So a masked picture never lives in one. */
static int aaimage_interleaved(struct BitMap* bm) {
    return (GetBitMapAttr(bm, BMA_FLAGS) & (BMF_STANDARD | BMF_INTERLEAVED)) == (BMF_STANDARD | BMF_INTERLEAVED);
}

static struct BitMap* aaimage_src(aaimage_data* d) {
    return d->remap_bm != NULL ? d->remap_bm : d->user_bm != NULL ? d->user_bm : d->body_bm != NULL ? d->body_bm : d->dt_bm;
}

static void aaimage_free_scaled(aaimage_data* d) {
    if (d->scaled != NULL) {
        WaitBlit();
        FreeBitMap(d->scaled);
        d->scaled = NULL;
    }
    d->scaled_w = d->scaled_h = 0;
}

static void aaimage_unload(aaimage_data* d) {
    aaimage_free_scaled(d);
    if (d->dt != NULL) {
        DisposeDTObject(d->dt);
        d->dt = NULL;
    }
    d->dt_bm = NULL;
    WaitBlit();
    FreeBitMap(d->remap_bm), FreeBitMap(d->body_bm); /* NULL is a no-op */
    FreeVec(d->mask);
    d->remap_bm = d->body_bm = NULL, d->mask = NULL;
    for (int i = 0; i < 256; i++) {
        if (d->got[i >> 5] & (1UL << (i & 31))) {
            ReleasePen(d->cm, (ULONG)d->pens[i]);
        }
    }
    memset(d->got, 0, sizeof d->got);
    if (d->has_lib) {
        d->has_lib = 0;
        if (--g_dt_users == 0) {
            CloseLibrary(DataTypesBase);
            DataTypesBase = NULL;
        }
    }
}

static void aaimage_size(aaimage_data* d) {
    struct BitMap* bm = aaimage_src(d);
    d->sw = d->sh = 0;
    if (bm != NULL) {
        d->sw = (int)GetBitMapAttr(bm, BMA_WIDTH);
        d->sh = (int)GetBitMapAttr(bm, BMA_HEIGHT);
        d->sw = d->bw > 0 && d->bw < d->sw ? d->bw : d->sw;
        d->sh = d->bh > 0 && d->bh < d->sh ? d->bh : d->sh;
    }
}

/* Pixmap / Rawimage data as exact RGB into a friend bitmap of the screen, ARGB alpha as the mask. A failed step leaves the box empty. */
static void aaimage_pixmap(aaimage_data* d, struct BitMap* fr, int fd) {
    int w = d->bw, h = d->bh, x, y, i;
    uint32_t* px;
    struct RastPort drp;
    ULONG raw = (ULONG)w * (ULONG)h * (d->pformat == MUIV_Pixmap_Format_CLUT8 ? 1 : d->pformat == MUIV_Pixmap_Format_RGB24 ? 3 : 4);
    if (w < 1 || h < 1 || w > 32767 || h > 32767 || (px = AllocVec((ULONG)w * (ULONG)h * 4, MEMF_ANY)) == NULL) {
        return;
    }
    if (!mui_aa_pixmap_decode(d->pdata, d->pcomp == MUIV_Pixmap_Compression_None && d->psize == 0 ? raw : d->psize, d->pcomp, d->pformat, w, h,
                              (const unsigned long*)d->pclut, px) ||
        /* 64 px wide at least: a displayable planar row is padded to 64 bits, so its BytesPerRow then equals the word-aligned mask row
         * BltMaskBitMapRastPort reads; an 8 px Rawimage had 8 vs 2 bytes and drew only mask rows 0 and 1 (rig 5, 2026-11-30).
         * aaimage_size clips the drawn width back to d->bw. */
        (d->remap_bm = AllocBitMap((ULONG)((w + 63) & ~63), (ULONG)h, (ULONG)fd, BMF_CLEAR | BMF_MINPLANES, fr)) == NULL) {
        FreeVec(px);
        return;
    }
    InitRastPort(&drp);
    drp.BitMap = d->remap_bm;
    for (y = 0; y < h; y++) {
        const uint32_t* row = px + (ULONG)y * (ULONG)w;
        for (x = 0; x < w; x = i) { /* one fill per run of equal colour */
            for (i = x + 1; i < w && (row[i] & 0xFFFFFFu) == (row[x] & 0xFFFFFFu); i++) {
            }
            aa_rect(&d->aa, &drp, x, y, i - 1, y, row[x] & 0xFFFFFFu);
        }
    }
    if (d->pformat == MUIV_Pixmap_Format_ARGB32) {
        /* shortcut: threshold mask (alpha >= 0x80 drawn), no alpha blending; upgrade when an application needs soft edges */
        d->mbpr = (GetBitMapAttr(d->remap_bm, BMA_FLAGS) & BMF_STANDARD) ? d->remap_bm->BytesPerRow : ((((w + 63) & ~63) + 15) >> 4) << 1;
        d->mask = AllocVec((ULONG)(d->mbpr * h), MEMF_CHIP | MEMF_CLEAR);
        for (y = 0; d->mask != NULL && y < h; y++) {
            for (x = 0; x < w; x++) {
                if (px[(ULONG)y * (ULONG)w + (ULONG)x] >= 0x80000000u) {
                    d->mask[y * d->mbpr + (x >> 3)] |= (UBYTE)(0x80 >> (x & 7));
                }
            }
        }
    }
    FreeVec(px);
}

/* The raw picture: unpack the body, remap through the pen table, build the mask. A failed allocation leaves that step out. */
static void aaimage_raw(Object* obj, aaimage_data* d) {
    struct BitMap *src = d->user_bm, *fr = _screen(obj)->RastPort.BitMap, *draw;
    struct RastPort srp, drp;
    int w, h, x, y, i, dep, rgb, fd = (int)GetBitMapAttr(fr, BMA_DEPTH);
    if (aaimage_interleaved(fr)) {
        fr = NULL; /* AllocBitMap copies the interleaving of a friend of the same depth */
    }
    if (src == NULL && d->body == NULL && d->pdata != NULL) {
        aaimage_pixmap(d, fr, fd);
        return;
    }
    if (src == NULL && d->body != NULL && d->bw > 0 && d->bh > 0 && d->depth >= 1 && d->depth <= 8) {
        d->body_bm = src = AllocBitMap((ULONG)d->bw, (ULONG)d->bh, (ULONG)d->depth, BMF_CLEAR, NULL);
    }
    if (src == NULL) {
        return;
    }
    w = (int)GetBitMapAttr(src, BMA_WIDTH), h = (int)GetBitMapAttr(src, BMA_HEIGHT);
    w = d->bw > 0 && d->bw < w ? d->bw : w, h = d->bh > 0 && d->bh < h ? d->bh : h;
    dep = (int)GetBitMapAttr(src, BMA_DEPTH);
    dep = dep > 8 ? 8 : dep;
    /* I685w: on a truecolour screen SourceColors reach the bitmap as exact RGB; screen pens there do not hold the colours asked for */
    rgb = d->aa.tc && d->colors != NULL && d->map == NULL;
    if (d->colors != NULL || d->map != NULL) {
        d->remap_bm = d->use_friend || rgb ? AllocBitMap((ULONG)w, (ULONG)h, (ULONG)fd, BMF_CLEAR | BMF_MINPLANES, fr)
                                    : AllocBitMap((ULONG)w, (ULONG)h, (ULONG)(fd > 8 ? 8 : fd), BMF_CLEAR, NULL);
    }
    draw = d->remap_bm != NULL ? d->remap_bm : src;
    if (d->transp >= 0 || (d->body_bm != NULL && d->masking == 1)) {
        if (d->colors == NULL && d->map == NULL && aaimage_interleaved(src) &&
            (d->remap_bm = AllocBitMap((ULONG)w, (ULONG)h, (ULONG)dep, 0, NULL)) != NULL) { /* a caller bitmap: draw a plain copy */
            BltBitMap(src, 0, 0, d->remap_bm, 0, 0, w, h, 0xC0, 0xFF, NULL);
            draw = d->remap_bm;
        }
        /* shortcut: a non-standard (RTG) bitmap gets a word-aligned mask, the layout P96 and CGX read; per-plane modulo otherwise */
        d->mbpr = (GetBitMapAttr(draw, BMA_FLAGS) & BMF_STANDARD) ? draw->BytesPerRow : ((w + 15) >> 4) << 1;
        d->mask = AllocVec((ULONG)(d->mbpr * h), MEMF_CHIP | MEMF_CLEAR);
    }
    if (d->body_bm != NULL &&
        !mui_aa_body_unpack(d->body, d->comp, d->bw, d->bh, d->depth, d->masking == 1, d->body_bm->Planes, d->body_bm->BytesPerRow,
                            d->transp < 0 ? d->mask : NULL, d->mbpr)) {
        aaimage_unload(d); /* bad compression: an empty box */
        return;
    }
    InitRastPort(&srp);
    srp.BitMap = src;
    if (d->remap_bm != NULL && rgb) {
        InitRastPort(&drp);
        drp.BitMap = d->remap_bm;
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x = i) { /* one fill per run of equal index */
                int c = (int)(ReadPixel(&srp, x, y) & 0xFF);
                for (i = x + 1; i < w && (int)(ReadPixel(&srp, i, y) & 0xFF) == c; i++) {
                }
                aa_rect(&d->aa, &drp, x, y, i - 1, y, mui_aa_rgb32_entry((const unsigned long*)d->colors, c));
            }
        }
    } else if (d->remap_bm != NULL && (d->colors != NULL || d->map != NULL)) {
        d->cm = _screen(obj)->ViewPort.ColorMap;
        for (i = 0; i < (1 << dep); i++) {
            LONG p = d->map != NULL ? d->map[i] : ObtainBestPen(d->cm, d->colors[3 * i], d->colors[3 * i + 1], d->colors[3 * i + 2], OBP_Precision, (ULONG)d->prec, TAG_DONE);
            d->pens[i] = (UBYTE)(p < 0 ? 1 : p);
            if (d->map == NULL && p >= 0) {
                d->got[i >> 5] |= 1UL << (i & 31);
            }
        }
        InitRastPort(&drp);
        drp.BitMap = d->remap_bm;
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                SetAPen(&drp, d->pens[ReadPixel(&srp, x, y) & 0xFF]);
                WritePixel(&drp, x, y);
            }
        }
    }
    if (d->mask != NULL && d->transp >= 0) {
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                if ((int)ReadPixel(&srp, x, y) != d->transp) {
                    d->mask[y * d->mbpr + (x >> 3)] |= (UBYTE)(0x80 >> (x & 7));
                }
            }
        }
    }
}

/* Load the file through picture.datatype the way OpenMUI dtpic.c setup_datatype does: no DOS requester, V43 dest mode with a friend
 * bitmap of the screen (the datatype remaps itself, no PDTA_Remap), DTM_FRAMEBOX to prove a picture with depth, then DTM_PROCLAYOUT.
 * The bitmap stays owned by the datatype object. Every failure leaves the box empty and logs nothing. */
static void aaimage_load(Object* obj, aaimage_data* d) {
    struct TagItem tl[6];
    struct BitMap* bm = NULL;
    aaimage_unload(d);
    if (d->file[0] != '\0' && DataTypesBase == NULL) {
        DataTypesBase = OpenLibrary((CONST_STRPTR) "datatypes.library", 39);
    }
    if (d->file[0] != '\0' && DataTypesBase != NULL) {
        struct Process* me = (struct Process*)FindTask(NULL);
        APTR oldwin = me->pr_WindowPtr;
        struct FrameInfo fri;
        d->has_lib = 1;
        g_dt_users++;
        tl[0].ti_Tag = DTA_GroupID, tl[0].ti_Data = GID_PICTURE;
        tl[1].ti_Tag = OBP_Precision, tl[1].ti_Data = PRECISION_IMAGE;
        tl[2].ti_Tag = PDTA_Screen, tl[2].ti_Data = (ULONG)(uintptr_t)_screen(obj);
        tl[3].ti_Tag = PDTA_DestMode, tl[3].ti_Data = PMODE_V43;
        tl[4].ti_Tag = PDTA_UseFriendBitMap, tl[4].ti_Data = TRUE;
        tl[5].ti_Tag = TAG_DONE, tl[5].ti_Data = 0;
        me->pr_WindowPtr = (APTR)-1;
        d->dt = NewDTObjectA((APTR)d->file, tl);
        me->pr_WindowPtr = oldwin;
        if (d->dt != NULL) {
            memset(&fri, 0, sizeof fri);
            DoMethod(d->dt, DTM_FRAMEBOX, NULL, (ULONG)(uintptr_t)&fri, (ULONG)(uintptr_t)&fri, (ULONG)sizeof fri, 0);
            if (fri.fri_Dimensions.Depth > 0 && DoMethod(d->dt, DTM_PROCLAYOUT, NULL, 1)) {
                GetDTAttrs(d->dt, PDTA_DestBitMap, (ULONG)(uintptr_t)&bm, TAG_DONE);
                if (bm == NULL) {
                    GetDTAttrs(d->dt, PDTA_BitMap, (ULONG)(uintptr_t)&bm, TAG_DONE);
                }
                d->dt_bm = bm;
            }
        }
        if (d->dt_bm == NULL) {
            aaimage_unload(d); /* picture.datatype missing, the file unreadable or not a picture */
        }
    }
    aaimage_raw(obj, d);
    aaimage_size(d);
}

static ULONG aaimage_setup(struct IClass* cl, Object* obj, Msg msg) {
    aaimage_data* d = INST_DATA(cl, obj);
    if (!DoSuperMethodA(cl, obj, msg)) {
        return FALSE;
    }
    aa_setup(obj, &d->aa, NULL, 0);
    aa_hold(&d->aa, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
    aaimage_load(obj, d);
    return TRUE;
}

static ULONG aaimage_cleanup(struct IClass* cl, Object* obj, Msg msg) {
    aaimage_data* d = INST_DATA(cl, obj);
    aaimage_unload(d);
    aa_cleanup(&d->aa);
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG aaimage_askminmax(struct IClass* cl, Object* obj, struct MUIP_AskMinMax* msg) {
    aaimage_data* d = INST_DATA(cl, obj);
    int w = d->sw > 0 ? d->sw : 2 * d->aa.font_px, h = d->sh > 0 ? d->sh : 2 * d->aa.font_px;
    DoSuperMethodA(cl, obj, (Msg)msg);
    msg->MinMaxInfo->DefWidth += w;
    msg->MinMaxInfo->DefHeight += h;
    if (d->fit) {
        msg->MinMaxInfo->MinWidth += 8, msg->MinMaxInfo->MinHeight += 8;
        msg->MinMaxInfo->MaxWidth = msg->MinMaxInfo->MaxHeight = MUI_MAXMAX;
    } else {
        msg->MinMaxInfo->MinWidth += w, msg->MinMaxInfo->MinHeight += h;
        msg->MinMaxInfo->MaxWidth += w, msg->MinMaxInfo->MaxHeight += h;
    }
    return 0;
}

/* The disabled look: every other pixel of the picture in the colour behind it. */
static void aaimage_dim(aaimage_data* d, struct RastPort* rp, int x, int y, int w, int h) {
    static const UWORD half[2] = {0x5555, 0xAAAA};
    LONG pen = aa_nearest_pen(&d->aa, d->aa.bg_rgb);
    if (pen < 0 || w <= 0 || h <= 0) {
        return;
    }
    SetAPen(rp, (ULONG)pen);
    SetDrMd(rp, JAM1);
    SetAfPt(rp, half, 1);
    RectFill(rp, x, y, x + w - 1, y + h - 1);
    SetAfPt(rp, NULL, 0);
}

static ULONG aaimage_draw(struct IClass* cl, Object* obj, struct MUIP_Draw* msg) {
    aaimage_data* d = INST_DATA(cl, obj);
    struct BitMap* src;
    struct RastPort* rp;
    int l, t, w, h, dw, dh, ox, oy, cx, cy, cw, ch;
    ULONG dis = FALSE;
    DoSuperMethodA(cl, obj, (Msg)msg);
    if (!(msg->flags & (MADF_DRAWOBJECT | MADF_DRAWUPDATE))) {
        return 0;
    }
    rp = _rp(obj);
    l = _mleft(obj), t = _mtop(obj), w = _mwidth(obj), h = _mheight(obj);
    aa_erase(&d->aa, obj, l, t, w, h);
    src = aaimage_src(d);
    if (src == NULL || d->sw <= 0 || d->sh <= 0) {
        aa_round_frame(&d->aa, rp, l, t, w, h, 0, d->aa.tok[SEL_GUI_TOKEN_SURFACE_PRESSED]);
        return 0;
    }
    mui_aa_image_fit(d->sw, d->sh, w, h, d->fit, &dw, &dh, &ox, &oy);
    if (dw != d->sw || dh != d->sh) {
        if (d->scaled == NULL || d->scaled_w != dw || d->scaled_h != dh) {
            struct BitScaleArgs bsa;
            aaimage_free_scaled(d);
            d->scaled = AllocBitMap((ULONG)dw, (ULONG)dh, GetBitMapAttr(rp->BitMap, BMA_DEPTH), BMF_MINPLANES, rp->BitMap);
            if (d->scaled == NULL) {
                return 0; /* out of memory: leave the panel background */
            }
            memset(&bsa, 0, sizeof bsa);
            bsa.bsa_SrcWidth = (UWORD)d->sw, bsa.bsa_SrcHeight = (UWORD)d->sh;
            bsa.bsa_XSrcFactor = (UWORD)d->sw, bsa.bsa_YSrcFactor = (UWORD)d->sh;
            bsa.bsa_DestWidth = (UWORD)dw, bsa.bsa_DestHeight = (UWORD)dh;
            bsa.bsa_XDestFactor = (UWORD)dw, bsa.bsa_YDestFactor = (UWORD)dh;
            bsa.bsa_SrcBitMap = src, bsa.bsa_DestBitMap = d->scaled;
            BitMapScale(&bsa);
            d->scaled_w = dw, d->scaled_h = dh;
        }
        src = d->scaled;
    }
    /* clip the centred picture to the box: a negative offset cuts the source instead */
    cx = ox < 0 ? -ox : 0, cy = oy < 0 ? -oy : 0;
    cw = (dw - cx < w ? dw - cx : w), ch = (dh - cy < h ? dh - cy : h);
    if (d->mask != NULL && src != d->scaled) { /* shortcut: a scaled picture is drawn without its mask */
        BltMaskBitMapRastPort(src, cx, cy, rp, l + (ox > 0 ? ox : 0), t + (oy > 0 ? oy : 0), cw, ch, 0xE0, d->mask);
    } else {
        BltBitMapRastPort(src, cx, cy, rp, l + (ox > 0 ? ox : 0), t + (oy > 0 ? oy : 0), cw, ch, 0xC0);
    }
    GetAttr(MUIA_Disabled, obj, &dis);
    if (dis) {
        aaimage_dim(d, rp, l + (ox > 0 ? ox : 0), t + (oy > 0 ? oy : 0), cw, ch);
    }
    return 0;
}

/* A MUI_RawimageData header as Pixmap fields: ri_Format 0 raw ARGB, 1 raw RGB, else MAKE_ID('R','L','E' / 'B','Z','2' / 'Z',0,0, f) with
 * f 0 ARGB, 1 RGB and ri_Size the packed bytes. Any other id (LZMA) gets a compression the decoder refuses: an empty box. */
static void aaimage_rawimage(aaimage_data* d, const struct MUI_RawimageData* ri) {
    ULONG f = ri != NULL ? ri->ri_Format : 0, id = f & 0xFFFFFF00UL;
    d->pdata = ri != NULL ? (const UBYTE*)ri->ri_Data : NULL;
    if (ri == NULL) {
        return;
    }
    d->bw = (int)ri->ri_Width, d->bh = (int)ri->ri_Height;
    d->pformat = (f & 0xFF) == 1 ? MUIV_Pixmap_Format_RGB24 : MUIV_Pixmap_Format_ARGB32;
    d->pcomp = id == 0 ? MUIV_Pixmap_Compression_None : id == 0x524C4500UL ? MUIV_Pixmap_Compression_RLE : id == 0x425A3200UL ? MUIV_Pixmap_Compression_BZip2
               : id == 0x5A000000UL ? MUIV_Pixmap_Compression_Z : 4;
    d->psize = id == 0 ? ri->ri_Width * ri->ri_Height * ((f & 0xFF) == 1 ? 3 : 4) : ri->ri_Size;
}

/* Every picture attribute of a tag list into d; TRUE when one was there. */
static int aaimage_tags(aaimage_data* d, struct TagItem* tags) {
    struct TagItem *state = tags, *ti;
    int seen = 0, nb = 0;
    while ((ti = NextTagItem(&state)) != NULL) {
        ULONG v = ti->ti_Data;
        switch (ti->ti_Tag) {
        case UPA_Image_File:
        case MUIA_Dtpic_Name:
            memset(d->file, 0, sizeof d->file);
            if (v != 0) {
                strncpy(d->file, (const char*)v, sizeof d->file - 1);
            }
            break;
        case UPA_Image_Bitmap:
        case MUIA_Bitmap_Bitmap: d->user_bm = (struct BitMap*)v; break;
        case UPA_Image_Fit: d->fit = v != 0; break;
        case UPA_Image_Width:
        case MUIA_Bitmap_Width:
        case MUIA_Pixmap_Width: d->bw = (int)v; break;
        case UPA_Image_Height:
        case MUIA_Bitmap_Height:
        case MUIA_Pixmap_Height: d->bh = (int)v; break;
        case UPA_Image_SourceColors:
        case MUIA_Bitmap_SourceColors: d->colors = (const ULONG*)v; break;
        case UPA_Image_MappingTable:
        case MUIA_Bitmap_MappingTable: d->map = (const UBYTE*)v; break;
        case UPA_Image_Precision:
        case MUIA_Bitmap_Precision: d->prec = (int)v; break;
        case UPA_Image_Transparent:
        case MUIA_Bitmap_Transparent: d->transp = (int)v; break;
        case UPA_Image_UseFriend:
        case MUIA_Bitmap_UseFriend: d->use_friend = v != 0; break;
        case UPA_Image_Body:
        case MUIA_Bodychunk_Body: d->body = (const UBYTE*)v; break;
        case UPA_Image_Compression:
        case MUIA_Bodychunk_Compression: d->comp = (int)v; break;
        case UPA_Image_Depth:
        case MUIA_Bodychunk_Depth: d->depth = (int)v; break;
        case UPA_Image_Masking:
        case MUIA_Bodychunk_Masking: d->masking = (int)v; break;
        case MUIA_Pixmap_Data: d->pdata = (const UBYTE*)v; break;
        case MUIA_Pixmap_Format: d->pformat = (int)v; break;
        case MUIA_Pixmap_CLUT: d->pclut = (const ULONG*)v; break;
        case MUIA_Pixmap_Compression: d->pcomp = (int)v; break;
        case MUIA_Pixmap_CompressedSize: d->psize = v; break;
        case MUIA_Pixmap_Alpha: break; /* shortcut: global alpha ignored, the picture is drawn opaque; upgrade with alpha blending */
        case MUIA_Rawimage_Data: aaimage_rawimage(d, (const struct MUI_RawimageData*)v); break;
        case MUIA_NBitmap_Type: d->nbtype = (int)v; nb = 1; break;
        case MUIA_NBitmap_Normal: d->nbnormal = v; nb = 1; break;
        case MUIA_NBitmap_Width: d->bw = (int)v; break;
        case MUIA_NBitmap_Height: d->bh = (int)v; break;
        case MUIA_NBitmap_CLUT: d->pclut = (const ULONG*)v; break;
        /* shortcut: Label/Button frame, Ghosted/Selected pictures, MaxWidth/MaxHeight scaling and Alpha are ignored; the Normal
         * picture is drawn in every state. Upgrade by drawing Selected while MUIA_Selected and Ghosted while MUIA_Disabled. */
        case MUIA_NBitmap_Label:
        case MUIA_NBitmap_Button:
        case MUIA_NBitmap_Ghosted:
        case MUIA_NBitmap_Selected:
        case MUIA_NBitmap_MaxWidth:
        case MUIA_NBitmap_MaxHeight:
        case MUIA_NBitmap_Alpha: break;
        default: continue;
        }
        seen = 1;
    }
    if (nb && d->nbnormal != 0) { /* NBitmap: Type File names a picture file, CLUT8/RGB24/ARGB32 are Pixmap data (format = type - 2) */
        if (d->nbtype == MUIV_NBitmap_Type_File) {
            memset(d->file, 0, sizeof d->file);
            strncpy(d->file, (const char*)d->nbnormal, sizeof d->file - 1);
        } else if (d->nbtype >= MUIV_NBitmap_Type_CLUT8 && d->nbtype <= MUIV_NBitmap_Type_ARGB32) {
            d->pdata = (const UBYTE*)d->nbnormal;
            d->pformat = d->nbtype - MUIV_NBitmap_Type_CLUT8;
        } /* shortcut: Type DTObject (a caller-made datatype object) draws nothing; upgrade by taking its bitmap via PDTM_* */
    }
    return seen;
}

static ULONG aaimage_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaimage_data* d;
    struct opSet nm;
    struct TagItem def[3];
    def[0].ti_Tag = MUIA_Frame, def[0].ti_Data = (ULONG)MUIV_Frame_None;
    def[1].ti_Tag = MUIA_KnowsDisabled, def[1].ti_Data = TRUE; /* aaimage_draw dims the picture */
    def[2].ti_Tag = TAG_MORE, def[2].ti_Data = (ULONG)(uintptr_t)msg->ops_AttrList;
    nm = *msg;
    nm.ops_AttrList = def;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&nm);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->prec = PRECISION_GUI, d->transp = -1;
    aaimage_tags(d, msg->ops_AttrList);
    return (ULONG)obj;
}

static ULONG aaimage_set(struct IClass* cl, Object* obj, struct opSet* msg) {
    aaimage_data* d = INST_DATA(cl, obj);
    int fit = d->fit; /* Fit is I only */
    if (aaimage_tags(d, msg->ops_AttrList)) {
        d->fit = fit;
        if (aa_live(obj)) {
            aaimage_load(obj, d);
            aa_redraw(obj, MADF_DRAWOBJECT); /* the box keeps its layout size; a different picture size needs a relayout by the caller */
        }
    }
    if (FindTagItem(MUIA_Disabled, msg->ops_AttrList) != NULL) {
        ULONG rc = DoSuperMethodA(cl, obj, (Msg)msg);
        if (aa_live(obj)) {
            aa_redraw(obj, MADF_DRAWOBJECT);
        }
        return rc;
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

/* OM_GET of the picture attributes under the UP and MUI ids; FALSE passes the id to the superclass. */
static int aaimage_get(aaimage_data* d, ULONG id, ULONG* st) {
    switch (id) {
    case UPA_Image_RemappedBitmap:
    case MUIA_Bitmap_RemappedBitmap: *st = (ULONG)(d->remap_bm != NULL ? d->remap_bm : d->body_bm != NULL ? d->body_bm : d->user_bm); break;
    case UPA_Image_File:
    case MUIA_Dtpic_Name: *st = (ULONG)(uintptr_t)d->file; break;
    case UPA_Image_Bitmap:
    case MUIA_Bitmap_Bitmap: *st = (ULONG)d->user_bm; break;
    case UPA_Image_Width:
    case MUIA_Bitmap_Width:
    case MUIA_Pixmap_Width: *st = (ULONG)(d->bw > 0 ? d->bw : d->sw); break;
    case UPA_Image_Height:
    case MUIA_Bitmap_Height:
    case MUIA_Pixmap_Height: *st = (ULONG)(d->bh > 0 ? d->bh : d->sh); break;
    case UPA_Image_SourceColors:
    case MUIA_Bitmap_SourceColors: *st = (ULONG)d->colors; break;
    case UPA_Image_MappingTable:
    case MUIA_Bitmap_MappingTable: *st = (ULONG)d->map; break;
    case UPA_Image_Precision:
    case MUIA_Bitmap_Precision: *st = (ULONG)d->prec; break;
    case UPA_Image_Transparent:
    case MUIA_Bitmap_Transparent: *st = (ULONG)d->transp; break;
    case UPA_Image_Body:
    case MUIA_Bodychunk_Body: *st = (ULONG)d->body; break;
    case UPA_Image_Compression:
    case MUIA_Bodychunk_Compression: *st = (ULONG)d->comp; break;
    case UPA_Image_Depth:
    case MUIA_Bodychunk_Depth: *st = (ULONG)d->depth; break;
    case UPA_Image_Masking:
    case MUIA_Bodychunk_Masking: *st = (ULONG)d->masking; break;
    case MUIA_Pixmap_Data: *st = (ULONG)d->pdata; break;
    case MUIA_Pixmap_Format: *st = (ULONG)d->pformat; break;
    case MUIA_Pixmap_CLUT: *st = (ULONG)d->pclut; break;
    case MUIA_Pixmap_Compression: *st = (ULONG)d->pcomp; break;
    case MUIA_Pixmap_CompressedSize: *st = d->psize; break;
    default: return 0;
    }
    return 1;
}

static ULONG __attribute__((used)) aaimage_dispatch_c(struct IClass* cl, Object* obj, Msg msg);

extern ULONG aaimage_dispatch(void);
/* One desc and constructor per MUI name; all share the dispatcher above. */
#define IMAGE_CLASS(name, gcls, Ctor) \
    const struct aa_class_desc name##_class_desc = {MUIC_Area, sizeof(aaimage_data), aaimage_dispatch, &gcls}; \
    Object* Ctor(const struct TagItem* tags) { \
        if (gcls == NULL) { \
            gcls = AA_CLASS_CREATE(&name##_class_desc); \
        } \
        return gcls != NULL ? NewObjectA(gcls->mcc_Class, NULL, (struct TagItem*)tags) : NULL; \
    }
__asm__(".text\n.even\n.globl _aaimage_dispatch\n_aaimage_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aaimage_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

static ULONG __attribute__((used)) aaimage_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return aaimage_new(cl, obj, (struct opSet*)msg);
    case OM_SET:
        return aaimage_set(cl, obj, (struct opSet*)msg);
    case OM_GET:
        if (aaimage_get(INST_DATA(cl, obj), ((struct opGet*)msg)->opg_AttrID, ((struct opGet*)msg)->opg_Storage)) {
            return TRUE;
        }
        break;
    case MUIM_Setup:
        return aaimage_setup(cl, obj, msg);
    case MUIM_Cleanup:
        return aaimage_cleanup(cl, obj, msg);
    case MUIM_AskMinMax:
        return aaimage_askminmax(cl, obj, (struct MUIP_AskMinMax*)msg);
    case MUIM_Draw:
        return aaimage_draw(cl, obj, (struct MUIP_Draw*)msg);
    }
    return DoSuperMethodA(cl, obj, msg);
}

IMAGE_CLASS(aaimage, g_image_class, UP_NewImage)
IMAGE_CLASS(aabitmap, g_bitmap_class, UP_NewBitmap)
IMAGE_CLASS(aabodychunk, g_bodychunk_class, UP_NewBodychunk)
IMAGE_CLASS(aadtpic, g_dtpic_class, UP_NewDtpic)
IMAGE_CLASS(aapixmap, g_pixmap_class, UP_NewPixmap)
IMAGE_CLASS(aarawimage, g_rawimage_class, UP_NewRawimage)
IMAGE_CLASS(aanbitmap, g_nbitmap_class, UP_NewNBitmap)

void mui_aaimage_class_free(void) {
    struct MUI_CustomClass** all[] = {&g_image_class, &g_bitmap_class, &g_bodychunk_class, &g_dtpic_class, &g_pixmap_class, &g_rawimage_class, &g_nbitmap_class};
    for (unsigned i = 0; i < sizeof all / sizeof all[0]; i++) {
        if (*all[i] != NULL) {
            MUI_DeleteCustomClass(*all[i]);
            *all[i] = NULL;
        }
    }
}
