#ifndef MUI_AA_CLASS_H
#define MUI_AA_CLASS_H

/* The static/shared switch of the class package (I685i, design 2026-11-06-mui-mcc-package.md section 3.2). Every Selecta_AA* class
 * file describes its class once, in an aa_class_desc: superclass name, instance size, dispatcher, and the file's class pointer.
 * The two places where the static build and the .mcc build differ are AA_CLASS_CREATE (below) and lib/classheader.c, which reads
 * the description and creates the class once in the library init. Dispatcher, draw, layout and input code are the same in both. */
#include <stdint.h>

#include <exec/types.h>
#include <libraries/mui.h>

struct aa_class_desc {
    const char* super;                 /* MUIC_Area, MUIC_Group, ... */
    ULONG size;                        /* sizeof the instance data */
    ULONG (*dispatcher)(void);         /* the asm entry stub of the class (a0 class, a2 object, a1 message) */
    struct MUI_CustomClass** slot;     /* the class file's own class pointer */
};

#ifdef UP_MCC_LIBRARY
/* .mcc build: the library init created the class with the library base as first argument and stored it in *slot. */
#define AA_CLASS_CREATE(desc) (*(desc)->slot)
/* A sibling class object: by name through MUI (the class lives in its own .mcc, so this library never links its dispatcher). */
#define AA_SIBLING(ctor, name, tags) MUI_NewObject((char*)(name), TAG_MORE, (ULONG)(uintptr_t)(tags), TAG_DONE)
#else
#define AA_SIBLING(ctor, name, tags) ctor(tags)
/* Static build: the class is created on first use with a NULL base. */
#define AA_CLASS_CREATE(desc) MUI_CreateCustomClass(NULL, (char*)(desc)->super, NULL, (desc)->size, (APTR)(uintptr_t)(desc)->dispatcher)
#endif

extern const struct aa_class_desc aabtn_class_desc, aatext_class_desc, aapanel_class_desc, aatabs_class_desc, aabal_class_desc,
    aaslider_class_desc, aaprogress_class_desc, aacycle_class_desc, aafield_class_desc, aascroller_class_desc, aalist_class_desc, aacheckmark_class_desc, aaradio_class_desc,
    aapopstring_class_desc, aapoplist_class_desc, aanumeric_class_desc, aascale_class_desc, aacolorfield_class_desc, aapalette_class_desc, aaimage_class_desc, aamenu_class_desc,
    aavirtgroup_class_desc, aascrollgroup_class_desc, aatextarea_class_desc,
    aarect_class_desc, aafloattext_class_desc;
extern const struct aa_class_desc aaknob_class_desc, aalevelmeter_class_desc,
    aapopobject_class_desc, aapopasl_class_desc, aapopscreen_class_desc;
extern const struct aa_class_desc aapendisplay_class_desc, aapoppen_class_desc, aapenadjust_class_desc; /* MUI gap D */
extern const struct aa_class_desc aascrollbutton_class_desc, aacoloradjust_class_desc, aalamp_class_desc, aacrawling_class_desc; /* MUI gaps B2 + B4 */
/* MUI gap E */
extern const struct aa_class_desc aaimagedisplay_class_desc, aaframedisplay_class_desc, aapopimage_class_desc, aapopframe_class_desc,
    aaimageadjust_class_desc, aaframeadjust_class_desc,
    aadirlist_class_desc, aavolumelist_class_desc, aascrmodelist_class_desc;
extern const struct aa_class_desc aamenustrip_class_desc; /* UP-Menustrip */
extern const struct aa_class_desc aabitmap_class_desc, aabodychunk_class_desc, aadtpic_class_desc, aapixmap_class_desc, aarawimage_class_desc; /* MUI gap B1 */
extern const struct aa_class_desc aanbitmap_class_desc; /* audit gap 5: UP-Image under the NBitmap.mcc name */
extern const struct aa_class_desc aaregister_class_desc, aatitle_class_desc; /* B3 */
extern const struct aa_class_desc aawindow_class_desc, aaapplication_class_desc; /* B6 */
extern const struct aa_class_desc aaflexgroup_class_desc, aaiconimage_class_desc, aaqrcode_class_desc, aagraph_class_desc, aalisttree_class_desc, aanlist_class_desc,
    aathebar_class_desc; /* B5 */
extern const struct aa_class_desc aabusy_class_desc; /* gap 5: small drop-in MCCs */
extern const struct aa_class_desc aahyperlink_class_desc; /* super: MUIC_UP_Text by name */
/* NList family drop-ins: NFloattext and NBalance are UP-Floattext and UP-Balance under other names, NListview a Group around a UP-NList */
extern const struct aa_class_desc aanfloattext_class_desc, aanbal_class_desc, aanlistview_class_desc;
extern const struct aa_class_desc aanltree_class_desc; /* UP-Listtree run with NListtree ids */
extern const struct aa_class_desc aapopmenu_class_desc;     /* UP-Menu as Popmenu.mui */
extern const struct aa_class_desc aamenudisplay_class_desc; /* UP-Menu as Menudisplay.mui */
extern const struct aa_class_desc aamenubar_class_desc;     /* UP-Menubar */
extern const struct aa_class_desc aarootgrp_class_desc, aawinborder_class_desc, aaslave_class_desc; /* UP-Rootgrp, UP-Winborder, UP-Slave */
extern const struct aa_class_desc aaaudiomixer_class_desc, aaaudiocontrols_class_desc;           /* UP-Audiomixer, UP-Audiocontrols */
extern const struct aa_class_desc aaapplist_class_desc, aacclist_class_desc;                     /* UP-Applist, UP-Cclist */
extern const struct aa_class_desc aaaboutpage_class_desc;   /* UP-Aboutbox content as a group */
extern const struct aa_class_desc aaaboutbox_class_desc; /* super: MUIC_Window; children UP classes by name */
extern const struct aa_class_desc aahotkeystring_class_desc; /* UP-Field, Snoop on */
extern const struct aa_class_desc aacalendar_class_desc, aaclock_class_desc, aacolorring_class_desc, aaimagebrowser_class_desc;
extern const struct aa_class_desc aaargstring_class_desc;    /* UP-Field under another name */
extern const struct aa_class_desc aatextinput_class_desc, aatextinputscroll_class_desc, aacalltips_class_desc;
extern const struct aa_class_desc aabackgroundadjust_class_desc, aafrimagedisplay_class_desc, aapopfrimage_class_desc, aaimagespace_class_desc,
    aascreenspace_class_desc;
/* Pubscreenlist shares mui_aadirlist_class.c; the other four are groups of UP classes opened by name */
extern const struct aa_class_desc aapubscreenlist_class_desc, aapubscreen_class_desc, aapubscreenadjust_class_desc, aapubscreenpanel_class_desc,
    aascreenmodepanel_class_desc;

/* A class that queues MUIM_Application_PushMethod unpushes it at MUIM_DisconnectParent, the last point where the
 * application is known live (UP-Menustrip, UP-Scrollgroup); these IDs are missing from the MUI 3.8 SDK. */
#ifndef MUIM_Application_UnpushMethod
#define MUIM_Application_UnpushMethod 0x804211dd /* V20; the MUI 3.8 SDK (V19) lacks it, 3.8 ignores it */
#endif
#ifndef MUIM_ConnectParent
#define MUIM_ConnectParent 0x90421d00    /* Zune/OpenMUI Notify (MUIB_ZUNE|0x1d00); the MUI 3.8 SDK lacks it, 3.8 never sends it */
#endif
#ifndef MUIM_DisconnectParent
#define MUIM_DisconnectParent 0x90421d01 /* Zune/OpenMUI Notify (MUIB_ZUNE|0x1d01) */
#endif

#include <string.h>
#include <exec/memory.h>
#include <proto/exec.h>

/* Grow a FreeVec-owned array to hold need items (doubling); FALSE when out of memory. Shared by UP-Listtree/NList and UP-Thebar. */
static inline int aa_grow(void** arr, LONG* cap, LONG need, ULONG size) {
    void* p;
    LONG c;
    if (need <= *cap) {
        return 1;
    }
    c = *cap > 0 ? *cap * 2 : 16;
    while (c < need) c *= 2;
    p = AllocVec((ULONG)c * size, MEMF_ANY);
    if (p == NULL) {
        return 0;
    }
    if (*arr != NULL) {
        memcpy(p, *arr, (size_t)*cap * size);
        FreeVec(*arr);
    }
    *arr = p;
    *cap = c;
    return 1;
}

/* Ledger 1786: a theme background per object. MUI keeps the MUIA_Background pointer, so the spec lives in the instance (a static in a
 * shared .mcc would be one string for every app). Two buffers: a new colour goes into the one MUI does not hold, so MUI sees a new
 * pointer and the old string stays valid until the swap. The same colour keeps its buffer (one UP-Application buffer serves all its windows). */
#include <string.h>
#include <clib/alib_protos.h> /* DoMethod: no IntuitionBase here, classheader.c declares its own */

#include "mui_aa_bg.h"

/* Gives obj the face b is at. shortcut: without a theme that is MUI's window background, which an object with no MUIA_Background of its
 * own inherits in a plain window; a panel inside an app's own register or group background gets the window's instead. */
static inline void aa_bg_set(Object* obj, const aa_bg* b) {
    struct TagItem t[] = {{MUIA_Background, b->cur != 0 ? (ULONG)(uintptr_t)b->spec[b->cur - 1] : (ULONG)MUII_WindowBack}, {TAG_DONE, 0}};
    DoMethod(obj, OM_SET, (ULONG)(uintptr_t)t, 0UL);
}

/* Before the object is set up. An object that never had a theme face keeps the background it has. A recolour while it is open comes
 * as UPM_Theme_Face and sets the face only when aa_bg_next says it changed. */
static inline void aa_theme_bg(Object* obj, aa_bg* b, const uint32_t* tok, uint32_t rgb) {
    if (aa_bg_next(b, tok, rgb) || b->cur != 0) {
        aa_bg_set(obj, b);
    }
}

#ifndef MUIA_Group_Forward
#define MUIA_Group_Forward 0x80421422 /* V11, set only: FALSE keeps this OM_SET from the children */
#endif
#ifndef MUIM_GoActive /* undocumented in the MUI 3.8 headers: the object becomes, or stops being, the window's active object */
#define MUIM_GoActive 0x8042491a
#define MUIM_GoInactive 0x80422c0c
#endif
#define AA_MUIM_ActiveBorder 0x8042370a /* no public name; MUI 5 sends it to the active object after a parent's full redraw, Area draws its border then */
#ifndef MUIA_KnowsDisabled
#define MUIA_KnowsDisabled 0x8042deef /* V20: the object shows its own disabled look, MUI lays no pattern over it */
#endif

/* OM_SET to the superclass without MUIC_Group's forward to the children: for an attribute that a nested object of the same class
 * would take as its own. Notification is as usual. shortcut: the other tags of the same list stay away from the children too; split
 * the list when a caller needs both in one call. */
static inline ULONG aa_super_set_noforward(struct IClass* cl, Object* obj, struct opSet* msg) {
    struct TagItem t[] = {{MUIA_Group_Forward, FALSE}, {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    struct opSet nm = *msg;
    nm.ops_AttrList = t;
    return DoSuperMethodA(cl, obj, (Msg)&nm);
}

#endif
