/* One generic UP-<Name>.mcc class library (I685i, design 2026-11-06-mui-mcc-package.md section 3.3). Same libnix skeleton as
 * lib/libheader.c (lib/up_libinit.c first on the link line, stabs.h function table, -nostartfiles); compiled once per class with
 *   -DUP_CLASS_NAME="Button"  -DUP_CLASS_DESC=aabtn_class_desc
 * UP_CLASS_DESC names the aa_class_desc the class file exports (src/class/mui_aa_class.h): superclass, instance size, dispatcher
 * and the class pointer of the file. The class file is compiled into the same library with -DUP_MCC_LIBRARY, so its constructor
 * code uses the class created here. MUI_CreateCustomClass fills the mcc_* base fields of the MUI_CustomClass itself.
 * Vectors: Open (-6), Close (-12), Expunge (-18), Reserved (-24) from lib/up_libinit.c, then MCC_Query (-30). Expunge: up_libinit.c
 * refuses while the open count is above 0, then calls __UserLibCleanup, which deletes the class and closes the libraries. */
#include <stdint.h>

#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/execbase.h>
#include <intuition/classes.h>
#include <libraries/mui.h>
#include <proto/exec.h>
#include <clib/muimaster_protos.h>
#include <proto/muimaster.h>

#include "libinit.h"
#include "mui_aa_class.h"
#include "map/up_origin.h"
#include "map/up_store.h"

/* I685n: the theme store and the object registry belong to up-mcc.library (design section 8.4). The sfdc headers give the calls
 * through UPMCCBase; the library is opened at library open and the class code reaches it through the ops table below. */
#include <proto/up_mcc.h>

#ifdef UP_PREFS_LIBRARY
/* I685j: the same skeleton builds UP-MCC.mcp. UP_CLASS_NAME is "MCC"; MCC_Query(1) returns the prefs class. */
#define LIB_NAME "UP-" UP_CLASS_NAME ".mcp"
extern const struct aa_class_desc up_prefs_class_desc; /* prefs/up_prefs.c */
#else
#define LIB_NAME "UP-" UP_CLASS_NAME ".mcc"
#endif
#define UP_STR2(x) #x
#define UP_STR(x) UP_STR2(x)
#define LIB_VERSTR UP_STR(UP_RT_VERSION) ".1.0 (14.12.2026)" /* number from CMake: MCC_LIB_VERSION, MCC_PREFS_VERSION for the .mcp */
#define LIB_VER UP_RT_VERSION
#define LIB_REV 0
#define LIB_ID "$VER: " LIB_NAME " " LIB_VERSTR " UP- MUI class " UP_CLASS_NAME

const UWORD LibVersion = LIB_VER;
const UWORD LibRevision = LIB_REV;
const char LibName[] = LIB_NAME;
const char LibIdString[] = LIB_ID;

struct ExecBase* SysBase;
struct Library* UtilityBase;
struct Library* sel_mui_GfxBase; /* the package rename of the graphics base (src/mui_gfxbase.h, I719) */
struct Library* IntuitionBase;
struct Library* DOSBase;
struct Library* MUIMasterBase;
struct Library* UPMCCBase; /* up-mcc.library, version UP_LIB_VERSION (3 since U6: UP_SetLogHook, UP_DrawBar; 4: UP_ThemeActive; 5: UP_ThemeObjTokens) */

/* libnix's stdio start-up (pulled in by the theme store's fopen / snprintf) names exit(); a library never exits a process. */
void exit(int code) {
    (void)code;
    Wait(0L);
    for (;;) {
    }
}

static struct MUI_CustomClass* g_lib_class;
static struct Library* g_lib_base;
static struct SignalSemaphore g_class_sem;
extern ULONG up_origin_dispatch(void);

/* A superclass held in another .mcc (Hyperlink on UP-Text.mcc) makes MUI open that library inside our
 * init. Init runs on ramlib's small stack, and the nested load (OpenLibrary, the other class's init,
 * up-mcc.library) overflows it: rig reset loop, no Guru. Such classes are made on the first
 * MCC_Query(0) instead, which MUI calls from the opening app's task. Built-in superclasses stay in init. */
static int super_is_external(void) {
    const char* s = UP_CLASS_DESC.super;
    ULONG n = 0;
    while (s[n] != '\0') n++;
    return n > 4 && s[n - 4] == '.' && s[n - 3] == 'm' && s[n - 2] == 'c' && s[n - 1] == 'c';
}

static struct MUI_CustomClass* make_class(void) {
    ObtainSemaphore(&g_class_sem);
    if (g_lib_class == NULL) {
        g_lib_class = MUI_CreateCustomClass(g_lib_base, (char*)UP_CLASS_DESC.super, NULL, UP_CLASS_DESC.size, (APTR)(uintptr_t)up_origin_dispatch);
        *UP_CLASS_DESC.slot = g_lib_class;
    }
    ReleaseSemaphore(&g_class_sem);
    return g_lib_class;
}

static const uint32_t* store_tokens(void) {
    return (const uint32_t*)(const void*)UP_ThemeTokens();
}
static int store_set(const uint32_t* rgb, uint32_t count) {
    return (int)UP_ThemeSetTokens((const ULONG*)(const void*)rgb, count);
}
static int store_attach(void* key, void* obj, void* app, void* hook) {
    return (int)UP_ThemeAttach(key, obj, app, hook);
}
static int store_detach(void* key) {
    return (int)UP_ThemeDetach(key);
}
static int store_active(void) {
    return UP_ThemeActive() != 0;
}
static const uint32_t* store_obj_tokens(void* obj) {
    return (const uint32_t*)UP_ThemeObjTokens(obj);
}
static const up_store_ops g_store_ops = {store_tokens, store_set, store_attach, store_detach, store_active, store_obj_tokens};

/* I685k: the class is created with this wrapper instead of its own dispatcher. A GET of UPA_Shared_Origin is answered here with the
 * library base (src/map/up_origin.c) for every class at once; everything else runs the class's own dispatcher unchanged. The asm
 * stub has the register ABI of the class stubs (a0 class, a2 object, a1 message); up_origin_route returns 0 when it answered and
 * the class dispatcher's address otherwise, which the stub tail-jumps to with the registers restored. One class per library. */
static ULONG (*g_real_dispatch)(void);

static ULONG __attribute__((used)) up_origin_route(struct IClass* cl, Object* obj, Msg msg) {
    (void)cl;
    (void)obj;
    if (msg->MethodID == OM_GET && up_origin_get(((struct opGet*)msg)->opg_AttrID, ((struct opGet*)msg)->opg_Storage)) {
        return 0;
    }
    return (ULONG)(uintptr_t)g_real_dispatch;
}

extern ULONG up_origin_dispatch(void);
__asm__(".text\n.even\n.globl _up_origin_dispatch\n_up_origin_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _up_origin_route\n"
        "\tmove.l (sp)+,a0\n\tmove.l (sp)+,a2\n\tmove.l (sp)+,a1\n"
        "\ttst.l d0\n\tbeq.s 1f\n"
        "\tmove.l d0,-(sp)\n\trts\n"
        "1:\tmoveq #1,d0\n\trts\n");

static void close_libs(void) {
    up_origin_set(NULL);
    if (g_lib_class != NULL) {
        MUI_DeleteCustomClass(g_lib_class);
        g_lib_class = NULL;
        *UP_CLASS_DESC.slot = NULL;
    }
    if (MUIMasterBase != NULL) {
        CloseLibrary(MUIMasterBase);
        MUIMasterBase = NULL;
    }
    if (IntuitionBase != NULL) {
        CloseLibrary(IntuitionBase);
        IntuitionBase = NULL;
    }
    if (sel_mui_GfxBase != NULL) {
        CloseLibrary(sel_mui_GfxBase);
        sel_mui_GfxBase = NULL;
    }
    if (UtilityBase != NULL) {
        CloseLibrary(UtilityBase);
        UtilityBase = NULL;
    }
    if (DOSBase != NULL) {
        CloseLibrary(DOSBase);
        DOSBase = NULL;
    }
    if (UPMCCBase != NULL) { /* last: deleting the class disposes objects, which detach from the library's registry */
        CloseLibrary(UPMCCBase);
        UPMCCBase = NULL;
    }
}

/* Returns 0 on success (up_libinit.c fails the library load on non-zero). */
LONG __stdargs __UserLibInit(struct Library* lib, REG(a4, APTR a4)) {
    (void)a4;
    SysBase = *(struct ExecBase**)4;
    DOSBase = OpenLibrary((CONST_STRPTR) "dos.library", 36);
    UtilityBase = OpenLibrary((CONST_STRPTR) "utility.library", 36);
    sel_mui_GfxBase = OpenLibrary((CONST_STRPTR) "graphics.library", 36);
    IntuitionBase = OpenLibrary((CONST_STRPTR) "intuition.library", 36);
    MUIMasterBase = OpenLibrary((CONST_STRPTR) "muimaster.library", 19);
    UPMCCBase = OpenLibrary((CONST_STRPTR) "up-mcc.library", UP_LIB_VERSION); /* same build as the library: older lacks vectors */
    if (UPMCCBase == NULL || MUIMasterBase == NULL || DOSBase == NULL || UtilityBase == NULL || sel_mui_GfxBase == NULL || IntuitionBase == NULL) {
        close_libs();
        return 1;
    }
    up_store_bind(&g_store_ops);
    g_real_dispatch = UP_CLASS_DESC.dispatcher;
    up_origin_set(lib);
    g_lib_base = lib;
    InitSemaphore(&g_class_sem);
    if (super_is_external()) return 0; /* made in MCC_Query(0), off ramlib's stack */
    if (make_class() == NULL) {
        close_libs();
        return 1;
    }
    return 0;
}

VOID __stdargs __UserLibCleanup(REG(a4, APTR a4)) {
    (void)a4;
    close_libs();
}

/* First user vector (LVO -30). which: 0 class, 1 prefs class, 2 prefs image (both live in a .mcp, NULL here). */
ULONG MCC_Query(LONG which) {
#ifdef UP_PREFS_LIBRARY
    return which == 1 ? (ULONG)(uintptr_t)g_lib_class : 0;
#else
    return which == 0 ? (ULONG)(uintptr_t)make_class() : 0;
#endif
}

ADDTABL_1(MCC_Query, d0)
ADDTABL_END()
