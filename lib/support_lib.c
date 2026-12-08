/* up-mcc.library functions (I685h, design 2026-11-06-mui-mcc-package.md section 8.4). Plain C over the theme store and the icon
 * table; compiled into sel_mcc_static (host tests, Selecta plugin) and into the Amiga library: one copy. Library bases are the
 * business of lib/support_libheader.c; nothing here opens a library. */
#include <mcc/up.h>

#include <selecta/uimodel/theme.h>

#include <stdint.h>
#include <string.h>

#include "map/mui_fontprobe.h"
#include "map/mui_icons.h"
#include "map/mui_log.h"
#include "map/mui_theme.h"
#include "map/up_store.h"
#if defined(__amigaos__) || defined(AMIGA)
#include "mui_aa_draw.h"

#include <clib/alib_protos.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <libraries/mui.h>
#endif

/* STRPTR is unsigned char on Amiga: the store takes const char*. The library's own theme file (D5: ENV:UP-MCC/). Selecta keeps
 * ENV:Selecta/theme through its own mui_theme_load call in plugins/ui/mui; the per-application file
 * ENV:UP-MCC/<application base>.theme from the design is not read yet. */
#define UP_THEME_ENV "ENV:UP-MCC/theme"

#if defined(__amigaos__) || defined(AMIGA)
/* I685n: a recolour reaches the objects of every process. MUI objects may only be touched from the task that runs their application
 * (MUI_Redraw from another task races the window's own drawing), so nothing is redrawn here: each registered object's application
 * gets MUIM_Application_PushMethod, which MUI documents as callable from any task, with MUIM_CallHook on the hook the object's class
 * library registered. The hook then runs on the application's own task and recolours the object there (mui_aa_draw.c). */
static void push_one(void* user, void* key, void* obj, void* app, void* hook) {
    (void)user;
    (void)obj;
    DoMethod((Object*)app, MUIM_Application_PushMethod, (ULONG)(uintptr_t)app, 3UL, MUIM_CallHook, (ULONG)(uintptr_t)hook,
             (ULONG)(uintptr_t)key);
}
#endif

static void retheme(void) {
    mui_fontprobe_reset(); /* a font installed since the last probe must be found again */
#if defined(__amigaos__) || defined(AMIGA)
    (void)aa_retheme_all(); /* contexts of this process (the static build: Selecta's own objects) */
    up_registry_each(push_one, NULL);
#endif
}

#if defined(__amigaos__) || defined(AMIGA)
/* I685t: dos.library reader for the theme file (no stdio in the library). Runs with the calling process's pr_WindowPtr = -1 so a
 * missing assign never opens a requester; restored after. The caller is a process (lazy_load checks). */
static long dos_read(const char* path, char* buf, size_t cap) {
    struct Process* me = (struct Process*)FindTask(NULL);
    APTR saved = me->pr_WindowPtr;
    BPTR fh;
    long n = -1;
    me->pr_WindowPtr = (APTR)-1L;
    fh = Open((CONST_STRPTR)path, MODE_OLDFILE);
    if (fh != 0) {
        n = Read(fh, buf, (LONG)cap);
        Close(fh);
        if (n < 0) {
            n = -1;
        }
    }
    me->pr_WindowPtr = saved;
    return n;
}
static int is_process(void) {
    struct Task* t = FindTask(NULL);
    return t != NULL && t->tc_Node.ln_Type == NT_PROCESS;
}
#else
static int is_process(void) {
    return 1;
}
#endif

static const char* g_lazy_env = UP_THEME_ENV;

/* Library open (lib/support_libheader.c __UserLibInit; the host test calls it with a path). No file I/O: LibInit runs inside
 * OpenLibrary, where dos/stdio file access hung rig 2 (attempt 1). The registry lock is set up and the lazy theme load is armed;
 * lazy_load reads the file on the first token read from a client process. The static build (Selecta) never calls this and keeps its
 * own mui_theme_load. env_path NULL: UP_THEME_ENV. */
void up_lib_init(const char* env_path) {
    up_registry_init();
    g_lazy_env = env_path != NULL ? env_path : UP_THEME_ENV;
#if defined(__amigaos__) || defined(AMIGA)
    mui_theme_set_reader(dos_read);
#endif
    up_store_lazy_arm();
}

/* Once, on the first token read from a DOS process: ENV theme into the store. A non-process caller leaves it pending (next call). A
 * missing or bad file leaves the built-in tokens (mui_theme_resolve). No retheme: nothing is drawn with other tokens yet. */
static int g_theme_user; /* see up_theme_user */
static int g_following;  /* a load started by up_theme_follow_mui: not a user theme */

static void lazy_load(void) {
    txt_theme th;
    if (!up_store_lazy_pending() || !is_process() || !up_store_lazy_take()) {
        return;
    }
    g_theme_user = (mui_theme_resolve(&th, g_lazy_env, NULL) & 1) && !mui_theme_tokens_default(th.token);
    mui_theme_tokens_set(th.token);
}

int up_theme_user(void) {
    lazy_load();
    return g_theme_user;
}

LONG UP_ThemeReload(void) {
    txt_theme th;
    int r;
    up_store_lazy_cancel();
    r = mui_theme_resolve(&th, UP_THEME_ENV, NULL);
    /* an ENV file holding the built-in tokens (an untouched prefs page saved by older up-mcc) is no user theme */
    g_theme_user = ((r & 1) && !mui_theme_tokens_default(th.token)) || ((r & 2) && !g_following);
    mui_theme_tokens_set(th.token);
    retheme();
    return 0;
}

LONG UP_ThemeLoad(STRPTR path) {
    up_store_lazy_cancel();
    if (mui_theme_request(UP_THEME_ENV, (const char*)path) != 0) {
        return -1;
    }
    return UP_ThemeReload();
}

LONG UP_ThemeSetTokens(const ULONG* rgb, ULONG count) {
    uint32_t tokens[SEL_GUI_TOKEN_COUNT];
    if (rgb == NULL || count == 0) {
        return -1;
    }
    lazy_load();
    up_store_lazy_cancel();
    memcpy(tokens, mui_theme_tokens(), sizeof tokens);
    for (ULONG i = 0; i < count && i < SEL_GUI_TOKEN_COUNT; i++) {
        tokens[i] = (uint32_t)rgb[i];
    }
    g_theme_user = 1;
    mui_theme_tokens_set(tokens);
    retheme();
    return 0;
}

/* OpenMUI MUICFG_Theme (0x516) follow, run from aa_setup: a config reload reopens every window, so this runs at config load (each
 * object's MUIM_Setup), never per draw. "Up Rough Dark"/"Up Rough Light" (and their Lowres variants) load the matching UP-MCC token theme (installed in
 * ENV:UP-MCC/ by Install-UP-MCC). Leaving an Up Rough name drops the followed file: the store goes back to ENV:UP-MCC/theme, or to
 * the built-in tokens, which the draw context then replaces with the MUI pens. Returns 1 for an Up Rough name. Equal name: one
 * strcmp. shortcut: g_mui_theme is not locked; two apps setting up at the same moment may load the same theme twice, harmless. */
static char g_mui_theme[32];

int up_theme_follow_mui(const char* name) {
    const char* file = NULL;
    if (name == NULL) {
        name = "";
    }
    /* the Lowres variants differ only in MUI frames and fonts; the up-mcc look is the same theme */
    if (strcmp(name, "Up Rough Dark") == 0 || strcmp(name, "Up Rough Dark Lowres") == 0) {
        file = "ENV:UP-MCC/Dark.theme";
    } else if (strcmp(name, "Up Rough Light") == 0 || strcmp(name, "Up Rough Light Lowres") == 0) {
        file = "ENV:UP-MCC/Light.theme";
    }
    if (strcmp(file != NULL ? name : "", g_mui_theme) == 0) {
        return file != NULL;
    }
    strcpy(g_mui_theme, file != NULL ? name : "");
    g_following = 1;
    if (file != NULL) {
        (void)UP_ThemeLoad((STRPTR)file);
    } else {
        mui_theme_request_clear();
        (void)UP_ThemeReload();
    }
    g_following = 0;
    return file != NULL;
}

/* 1 when the store tokens are in force: a user theme (up_theme_user) or a followed Up Rough OpenMUI theme. 0: the classes follow MUI.
 * shortcut: the followed name is the last one any app set up with, not the caller's app; per-app needs an object, see ctx_tokens. */
ULONG UP_ThemeActive(void) {
    return up_theme_user() || g_mui_theme[0] != 0;
}

const ULONG* UP_ThemeTokens(void) {
    lazy_load();
    return (const ULONG*)(const void*)mui_theme_tokens();
}

LONG UP_IconFind(STRPTR name) {
    return mui_icon_index((const char*)name);
}

LONG UP_SetFontFile(STRPTR path) {
    LONG r = mui_font_file_add((const char*)path);
    if (r == 0) {
        retheme(); /* new font list: reset the probe and redraw every attached object */
    }
    return r;
}

/* I685n: the registry of the one store (src/map/up_store.c). key: the object's draw context; hook: a struct Hook* whose entry runs
 * on the application's task. */
LONG UP_ThemeAttach(void* key, void* obj, void* app, void* hook) {
    return up_registry_attach(key, obj, app, hook) == 0 ? 0 : -1;
}

LONG UP_ThemeDetach(void* key) {
    return up_registry_detach(key) == 0 ? 0 : -1;
}

ULONG UP_ThemeObjects(void) {
    return (ULONG)up_registry_count();
}

/* I1491a: log, font list and icon body for the class libraries (lib/classlib_shims.c is their side). */
void UP_Log(STRPTR fmt, void* args) {
    aa_vlog((const char*)fmt, args);
}

void UP_SetLogHook(APTR hook) {
    aa_log_hook_set(hook);
}

void* UP_FontFiles(void) {
    return (void*)(uintptr_t)mui_font_files();
}

void* UP_IconBody(LONG icon, LONG w, LONG h, LONG* bwh) {
    int bp, bh;
    const uint8_t* body = mui_icon_pick((int)icon, (int)w, (int)h, &bp, &bh);
    if (bwh != NULL) {
        bwh[0] = bp;
        bwh[1] = bh;
    }
    return (void*)(uintptr_t)body;
}
