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
#else
#include <sys/stat.h>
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

/* Live reload (4.0.1): the identity of the ENV theme file, size plus date, all zero when the file is missing. One Lock/Examine (host:
 * stat), no read. The caller is a process. */
typedef struct env_stamp {
    uint32_t v[4];
} env_stamp;
static void stamp_of(const char* path, env_stamp* st) {
    memset(st, 0, sizeof *st);
#if defined(__amigaos__) || defined(AMIGA)
    {
        struct Process* me = (struct Process*)FindTask(NULL);
        APTR saved = me->pr_WindowPtr;
        struct FileInfoBlock* fib;
        BPTR lock;
        me->pr_WindowPtr = (APTR)-1L;
        lock = Lock((CONST_STRPTR)path, SHARED_LOCK);
        if (lock != 0) {
            fib = (struct FileInfoBlock*)AllocDosObject(DOS_FIB, NULL);
            if (fib != NULL) {
                if (Examine(lock, fib)) {
                    st->v[0] = (uint32_t)fib->fib_Size + 1; /* +1: an empty file differs from a missing one */
                    st->v[1] = (uint32_t)fib->fib_Date.ds_Days;
                    st->v[2] = (uint32_t)fib->fib_Date.ds_Minute;
                    st->v[3] = (uint32_t)fib->fib_Date.ds_Tick;
                }
                FreeDosObject(DOS_FIB, fib);
            }
            UnLock(lock);
        }
        me->pr_WindowPtr = saved;
    }
#else
    {
        struct stat sb;
        if (stat(path, &sb) == 0) {
            st->v[0] = (uint32_t)sb.st_size + 1;
            st->v[1] = (uint32_t)sb.st_mtime;
        }
    }
#endif
}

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
static env_stamp g_stamp; /* the ENV file as it was at the last read (lazy load or reload) */

static void lazy_load(void) {
    txt_theme th;
    if (!up_store_lazy_pending() || !is_process() || !up_store_lazy_take()) {
        return;
    }
    stamp_of(g_lazy_env, &g_stamp);
    /* any theme file read counts as the user's theme, even one equal to the built-in tokens (Dark.theme; owner 2026-12-14) */
    g_theme_user = mui_theme_resolve(&th, g_lazy_env, NULL) & 1;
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
    if (is_process()) {
        stamp_of(g_lazy_env, &g_stamp);
    }
    r = mui_theme_resolve(&th, g_lazy_env, NULL);
    /* a file read is the user's theme (see lazy_load); follow-MUI mode only when there is none (prefs Stock deletes it) */
    g_theme_user = r != 0;
    up_theme_follow_flush(); /* the followed themes sit on top of the ENV file: rebuild them at the next setup */
    mui_theme_tokens_set(th.token);
    retheme();
    return 0;
}

/* Live reload (4.0.1): a theme file written or deleted behind the library's back (Installer, a Shell copy, another prefs tool)
 * applies at the next window open of any UP application: aa_setup -> up_theme_follow_mui -> here. Changed size or date: the
 * existing UP_ThemeReload, whose registry push recolours every open object of every application. The prefs editor needs none of
 * this: its Save/Use calls UP_ThemeReload itself. Never per draw: MUIM_Setup only, and on Amiga at most one Lock/Examine per
 * second (DateStamp, no I/O) because one window open sets up every object in it. Returns 1 when it reloaded. */
int up_theme_env_check(void) {
    env_stamp now;
    if (up_store_lazy_pending() || !is_process()) {
        return 0; /* the lazy load reads the file anyway */
    }
#if defined(__amigaos__) || defined(AMIGA)
    {
        static uint32_t last; /* shortcut: not locked; two apps racing here both Examine, harmless */
        struct DateStamp ds;
        uint32_t t;
        DateStamp(&ds);
        t = ((uint32_t)ds.ds_Days * 1440u + (uint32_t)ds.ds_Minute) * 3000u + (uint32_t)ds.ds_Tick;
        if (last != 0 && t - last < TICKS_PER_SECOND) {
            return 0;
        }
        last = t != 0 ? t : 1;
    }
#endif
    stamp_of(g_lazy_env, &now);
    if (memcmp(&now, &g_stamp, sizeof now) == 0) {
        return 0;
    }
    (void)UP_ThemeReload();
    return 1;
}

LONG UP_ThemeLoad(STRPTR path) {
    up_store_lazy_cancel();
    if (mui_theme_request(g_lazy_env, (const char*)path) != 0) {
        return -1;
    }
    return UP_ThemeReload();
}

LONG UP_ThemeSetTokens(const ULONG* rgb, ULONG count) {
    uint32_t tokens[SEL_GUI_TOKEN_COUNT];
    if ((rgb == NULL) != (count == 0)) {
        return -1;
    }
    lazy_load(); /* also records the ENV file's stamp, so up_theme_env_check keeps these tokens until the file changes */
    up_store_lazy_cancel();
    if (rgb == NULL) {
        txt_theme th;
        txt_theme_default(&th);
        g_theme_user = 0;
        mui_theme_tokens_set(th.token);
        retheme();
        return 0;
    }
    memcpy(tokens, mui_theme_tokens(), sizeof tokens);
    for (ULONG i = 0; i < count && i < SEL_GUI_TOKEN_COUNT; i++) {
        tokens[i] = (uint32_t)rgb[i];
    }
    g_theme_user = 1;
    mui_theme_tokens_set(tokens);
    retheme();
    return 0;
}

/* OpenMUI MUICFG_Theme (0x516) follow, run from aa_setup (each object's MUIM_Setup; a config reload reopens every window), never per
 * draw. "Up Rough Dark"/"Up Rough Light" (and their Lowres variants) name the matching UP-MCC token theme (installed in ENV:UP-MCC/
 * by Install-UP-MCC). Ledger 1786: the theme is per application (each app may have its own ENVARC:MUI/<app>.prefs), so the follow
 * never writes the shared store; it returns the followed tokens and the caller's draw context copies them (mui_aa_draw.c
 * up_theme_obj_tokens). The store keeps the user theme only, so one app's MUI theme cannot recolour another app. Followed tokens:
 * built-in, then ENV:UP-MCC/theme, then Dark/Light.theme, the order the old store load used. Built once per theme, rebuilt after an
 * ENV reload (up_theme_follow_flush). Returns NULL for any other name or a missing theme file: store or MUI pens.
 * shortcut: the cache is not locked; two apps building it at once write the same bytes. A Dark/Light.theme rewritten without an ENV
 * theme change shows at the next ENV reload or library open. */
static txt_theme g_follow[2];
static int g_follow_state[2]; /* 0: not built, 1: built, -1: file missing or bad */

void up_theme_follow_flush(void) {
    g_follow_state[0] = g_follow_state[1] = 0;
}

const uint32_t* up_theme_follow_mui(const char* name) {
    static const char* const file[2] = {"ENV:UP-MCC/Dark.theme", "ENV:UP-MCC/Light.theme"};
    txt_theme th;
    int i;
    if (name == NULL) {
        name = "";
    }
    (void)up_theme_env_check();
    lazy_load();
    /* the Lowres variants differ only in MUI frames and fonts; the up-mcc look is the same theme */
    if (strcmp(name, "Up Rough Dark") == 0 || strcmp(name, "Up Rough Dark Lowres") == 0) {
        i = 0;
    } else if (strcmp(name, "Up Rough Light") == 0 || strcmp(name, "Up Rough Light Lowres") == 0) {
        i = 1;
    } else {
        return NULL;
    }
    if (g_follow_state[i] == 0) {
        txt_theme_default(&th);
        (void)mui_theme_load(&th, g_lazy_env, NULL);
        if (mui_theme_load(&th, NULL, file[i]) == 1) {
            g_follow[i] = th;
            g_follow_state[i] = 1;
        } else {
            g_follow_state[i] = -1;
        }
    }
    return g_follow_state[i] == 1 ? g_follow[i].token : NULL;
}

/* 1 when the store tokens are in force: a user theme (up_theme_user). 0: the classes follow MUI, unless the object's own application
 * follows an Up Rough OpenMUI theme; that answer needs the object: UP_ThemeObjTokens (version 5). */
ULONG UP_ThemeActive(void) {
    return up_theme_user();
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
