/* UP-MCC.mcp prefs class (I685j, design 2026-11-06-mui-mcc-package.md section 5). Subclass of Mccprefs.mui: the shared page for
 * the package, not one per class, because the settings are the theme tokens. The page shows the "Follow MUI palette" checkmark, the
 * theme file, four colours, the corner radius, the antialiased text checkbox and a reset button. Configuration to gadgets reads the theme in force (built-in, then ENV:UP-MCC/theme); OM_DISPOSE
 * writes ENV:UP-MCC/theme and ENVARC:UP-MCC/theme through txt_theme_write (the one writer, beside the one parser) and calls UP_ThemeReload. The gadget/token mapping is src/map/up_prefs_map.c, host-tested (ctest mcc-prefs-*).
 * MUI calls GadgetsToConfig when the page is left as well as for Test, Use and Save, and tells the page nothing about Cancel. So
 * GadgetsToConfig writes no file: it puts a unique receipt in configdata and keeps the edit pending. MUI 5 and OpenMUI write
 * their own prefs files before they dispose the page, so at OM_DISPOSE the place of the receipt gives the answer: in ENVARC: the user
 * saved, in ENV: only the user chose Use, in neither the user cancelled (up_prefs_commit_targets). Only an edited page changes the
 * files (up_prefs_save_action). A pending edit is previewed (prefs_preview) in up-mcc.library's shared store, in memory only, so Test
 * recolours every open UP- object; UP_ThemeReload brings the saved theme back when the page closes or the edit is dropped.
 * shortcut: the store has no antialias setter, so the antialiased text checkbox shows only after Use or Save; add one to preview it.
 * Only "Follow MUI palette" deletes them (no user theme, the classes follow MUI pens); it
 * starts checked when no theme file exists and disables the theme gadgets. With it off any colours are written, the built-in ones
 * (Dark) included, so Dark chosen here looks like Dark installed by the Installer.
 * OpenMUI's global.prefs is never written here: the OpenMUI look is chosen in the OpenMUI preferences (System page, Theme). */
#if defined(__amigaos__) || defined(AMIGA)

#include "mui_aa_class.h"

#include <mcc/up.h>

#include <selecta/uimodel/theme.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <dos/dosasl.h>
#include <libraries/asl.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

#include "map/mui_theme.h"
#include "map/up_prefs_map.h"
#ifdef UP_CLASS_LIBRARY
/* I685n: Save recolours through up-mcc.library (opened by lib/classheader.c), not through a copy of the store in this library. */
#include <proto/up_mcc.h>
extern struct Library* UPMCCBase;
#endif

#define UP_CLS_PREFS 0x0A
#define UPM_Prefs_Load UP_TAG(UP_CLS_PREFS, 0x01)  /* the theme file string changed: read it into the colour gadgets */
#define UPM_Prefs_Reset UP_TAG(UP_CLS_PREFS, 0x02) /* "Reset to defaults" */
#define UPM_Prefs_Follow UP_TAG(UP_CLS_PREFS, 0x03) /* "Follow MUI palette" toggled: (en|dis)able the theme gadgets */

#define UPCFG_Prefs_Receipt UP_TAG(UP_CLS_PREFS, 0x40) /* configdata item: prefs_data.receipt, see the top of this file */

#define PREFS_ENV_DIR "ENV:UP-MCC"
#define PREFS_ENV_FILE "ENV:UP-MCC/theme"
#define PREFS_ENVARC_DIR "ENVARC:UP-MCC"
#define PREFS_ENVARC_FILE "ENVARC:UP-MCC/theme"
typedef struct prefs_data {
    Object *follow, *pop, *file, *accent, *surface, *text, *background, *radius, *antialias, *reset;
    txt_theme th; /* the full token set the page edits; the five gadgets overlay it */
    uint32_t saved[SEL_GUI_TOKEN_COUNT]; /* the tokens in the theme file (or built-in) at ConfigToGadgets */
    uint8_t saved_antialias;             /* font.antialias at the same moments */
    uint8_t saved_follow;                /* "Follow MUI palette" at the same moments: 1 = no theme file */
    uint8_t unsaved;                     /* the theme in use comes from an earlier Use and is not in ENVARC: yet */
    uint8_t previewed;                   /* the library's store holds the pending edit, not the saved theme */
    uint8_t pending;                     /* up_prefs_save: what OM_DISPOSE does with the theme files (th is the theme) */
    ULONG receipt[4];                    /* identifies the pending edit in the host's prefs files */
} prefs_data;

static struct MUI_CustomClass* g_class;

extern ULONG up_prefs_dispatch(void);
const struct aa_class_desc up_prefs_class_desc = {MUIC_Mccprefs, sizeof(prefs_data), up_prefs_dispatch, &g_class};
static ULONG __attribute__((used)) up_prefs_dispatch_c(struct IClass* cl, Object* obj, Msg msg);
__asm__(".text\n.even\n.globl _up_prefs_dispatch\n_up_prefs_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _up_prefs_dispatch_c\n\tlea 12(sp),sp\n\trts\n");

/* Explicit MUI_NewObject calls: the proto header makes MUI_NewObject a function-like macro, so the StringObject ... End shortcuts
 * of mui.h (which close the argument list with a macro) do not expand correctly here. */
static Object* hex_string(void) {
    return MUI_NewObject((char*)MUIC_String, MUIA_Frame, (ULONG)MUIV_Frame_String, MUIA_String_MaxLen, 10UL, MUIA_String_Accept,
                         (ULONG) "0123456789abcdefABCDEFxX#", TAG_DONE);
}

static Object* label(const char* text) {
    return (Object*)MUI_MakeObject(MUIO_Label, (ULONG)text, (ULONG)MUIO_Label_DoubleFrame);
}

static long prefs_theme_read(const char* path, char* buf, size_t cap);

static ULONG prefs_new(struct IClass* cl, Object* obj, struct opSet* msg) {
    Object *follow, *file, *pop, *accent, *surface, *text, *background, *radius, *antialias, *reset, *hint, *page, *row;
    struct TagItem tags[4];
    prefs_data* d;
    mui_theme_set_reader(prefs_theme_read);
    file = MUI_NewObject((char*)MUIC_String, MUIA_Frame, (ULONG)MUIV_Frame_String, MUIA_String_MaxLen, 255UL, TAG_DONE);
    pop = MUI_NewObject((char*)MUIC_Popasl, MUIA_Popasl_Type, (ULONG)ASL_FileRequest, MUIA_Popstring_String, (ULONG)file,
                        MUIA_Popstring_Button, (ULONG)MUI_MakeObject(MUIO_PopButton, (ULONG)MUII_PopFile), TAG_DONE);
    accent = hex_string();
    surface = hex_string();
    text = hex_string();
    background = hex_string();
    radius = MUI_NewObject((char*)MUIC_Slider, MUIA_Numeric_Min, 0UL, MUIA_Numeric_Max, 32UL, MUIA_Numeric_Value, 6UL, TAG_DONE);
    follow = (Object*)MUI_MakeObject(MUIO_Checkmark, (ULONG) "Follow MUI palette");
    antialias = (Object*)MUI_MakeObject(MUIO_Checkmark, (ULONG) "Antialiased text");
    reset = (Object*)MUI_MakeObject(MUIO_Button, (ULONG) "Reset to defaults");
    /* Weight 0: the page keeps its minimum width at the left edge. MUI 5 lays a page out wider than its window on a low resolution
     * screen and scrolls it, so a page that fills the width puts its control column outside the window. */
    page = MUI_NewObject((char*)MUIC_Group, MUIA_HorizWeight, 0UL, MUIA_Group_Columns, 2UL, MUIA_Group_Child, (ULONG)label("Follow MUI palette"),
                         MUIA_Group_Child, (ULONG)follow, MUIA_Group_Child, (ULONG)label("Theme file"), MUIA_Group_Child,
                         (ULONG)pop, MUIA_Group_Child, (ULONG)label("Accent colour"), MUIA_Group_Child, (ULONG)accent, MUIA_Group_Child,
                         (ULONG)label("Surface colour"), MUIA_Group_Child, (ULONG)surface, MUIA_Group_Child, (ULONG)label("Text colour"),
                         MUIA_Group_Child, (ULONG)text, MUIA_Group_Child, (ULONG)label("Background colour"), MUIA_Group_Child,
                         (ULONG)background, MUIA_Group_Child, (ULONG)label("Corner radius"), MUIA_Group_Child, (ULONG)radius,
                         MUIA_Group_Child, (ULONG)label("Antialiased text"), MUIA_Group_Child, (ULONG)antialias,
                         MUIA_Group_Child, (ULONG)MUI_NewObject((char*)MUIC_Rectangle, TAG_DONE), MUIA_Group_Child, (ULONG)reset, TAG_DONE);
    if (page == NULL) {
        return 0;
    }
    row = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Child, (ULONG)page, MUIA_Group_Child,
                        (ULONG)MUI_NewObject((char*)MUIC_Rectangle, TAG_DONE), TAG_DONE);
    if (row == NULL) {
        return 0; /* MUI disposed page */
    }
    /* Two lines, so the text is never wider than the gadgets. */
    hint = MUI_NewObject((char*)MUIC_Text, MUIA_Text_Contents, (ULONG) "Untick Follow MUI palette\nto set your own colours.", TAG_DONE);
    if (hint == NULL) {
        MUI_DisposeObject(row);
        return 0;
    }
    tags[0].ti_Tag = MUIA_Group_Child;
    tags[0].ti_Data = (ULONG)hint;
    tags[1].ti_Tag = MUIA_Group_Child;
    tags[1].ti_Data = (ULONG)row;
    tags[2].ti_Tag = TAG_MORE;
    tags[2].ti_Data = (ULONG)msg->ops_AttrList;
    tags[3].ti_Tag = TAG_DONE;
    msg->ops_AttrList = tags;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)msg);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->follow = follow;
    d->pop = pop;
    d->reset = reset;
    d->file = file;
    d->accent = accent;
    d->surface = surface;
    d->text = text;
    d->background = background;
    d->radius = radius;
    d->antialias = antialias;
    txt_theme_default(&d->th);
    DoMethod(file, MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, obj, 1, UPM_Prefs_Load);
    DoMethod(reset, MUIM_Notify, MUIA_Pressed, FALSE, obj, 1, UPM_Prefs_Reset);
    DoMethod(follow, MUIM_Notify, MUIA_Selected, MUIV_EveryTime, obj, 1, UPM_Prefs_Follow);
    return (ULONG)obj;
}

static void tokens_to_page(prefs_data* d) {
    up_prefs_gadgets g;
    up_prefs_tokens_to_gadgets(d->th.token, &g);
    set(d->accent, MUIA_String_Contents, (ULONG)g.accent);
    set(d->surface, MUIA_String_Contents, (ULONG)g.surface);
    set(d->text, MUIA_String_Contents, (ULONG)g.text);
    set(d->background, MUIA_String_Contents, (ULONG)g.background);
    set(d->radius, MUIA_Numeric_Value, (ULONG)g.radius);
    set(d->antialias, MUIA_Selected, (ULONG)d->th.font_antialias);
}

static void copy_string(Object* o, char* dst, size_t cap) {
    ULONG v = 0;
    get(o, MUIA_String_Contents, &v);
    dst[0] = '\0';
    if (v != 0) {
        strncpy(dst, (const char*)v, cap - 1);
        dst[cap - 1] = '\0';
    }
}

/* Returns 0, or -1 when a colour string is not valid (the tokens stay). */
static int page_to_tokens(prefs_data* d, uint32_t* tok) {
    up_prefs_gadgets g;
    ULONG r = 0;
    copy_string(d->accent, g.accent, sizeof g.accent);
    copy_string(d->surface, g.surface, sizeof g.surface);
    copy_string(d->text, g.text, sizeof g.text);
    copy_string(d->background, g.background, sizeof g.background);
    get(d->radius, MUIA_Numeric_Value, &r);
    g.radius = (int)r;
    return up_prefs_gadgets_to_tokens(&g, tok);
}

/* The theme gadgets do not apply while "Follow MUI palette" is checked. */
static ULONG prefs_follow(prefs_data* d) {
    Object* dep[] = {d->pop, d->accent, d->surface, d->text, d->background, d->radius, d->antialias, d->reset};
    ULONG on = 0;
    size_t i;
    get(d->follow, MUIA_Selected, &on);
    for (i = 0; i < sizeof dep / sizeof dep[0]; i++) {
        set(dep[i], MUIA_Disabled, on != 0);
    }
    return 0;
}

static void write_theme_file(const char* dir, const char* path, const char* text, size_t len) {
    BPTR lock = Lock((CONST_STRPTR)dir, ACCESS_READ);
    BPTR fh;
    if (lock != 0) {
        UnLock(lock);
    } else {
        lock = CreateDir((CONST_STRPTR)dir);
        if (lock != 0) {
            UnLock(lock);
        }
    }
    fh = Open((CONST_STRPTR)path, MODE_NEWFILE);
    if (fh != 0) {
        (void)Write(fh, (APTR)text, (LONG)len);
        Close(fh);
    }
}

/* Deletes ENV:UP-MCC/theme by its name relative to the directory. ENV: is a link to ENVARC: on AmigaOS 3.2, and a file deleted by
 * its full path comes back from ENVARC: at the next Open. */
static void delete_env_theme(void) {
    BPTR dir = Lock((CONST_STRPTR)PREFS_ENV_DIR, ACCESS_READ), old;
    if (dir == 0) {
        return;
    }
    old = CurrentDir(dir);
    (void)DeleteFile((CONST_STRPTR)FilePart((CONST_STRPTR)PREFS_ENV_FILE));
    CurrentDir(old);
    UnLock(dir);
}

/* Reads the whole file into buf. Returns its length, or -1 when it is missing, unreadable or does not fit. */
static LONG read_small_file(const char* path, char* buf, LONG cap) {
    BPTR fh = Open((CONST_STRPTR)path, MODE_OLDFILE);
    LONG n;
    if (fh == 0) {
        return -1;
    }
    n = Read(fh, (APTR)buf, cap);
    Close(fh);
    return (n < 0 || n >= cap) ? -1 : n;
}
/* The theme reader for mui_theme_load/resolve in this library: its default stdio reader (fopen) mallocs through libnix's __memsema,
 * which a class library never sets up (no constructors run), and ObtainSemaphore on it hung the prefs page in MUI 5 and OpenMUI. */
static long prefs_theme_read(const char* path, char* buf, size_t cap) {
    return read_small_file(path, buf, (LONG)cap);
}

/* 1 when one of the prefs files that match pattern holds the receipt. */
static int receipt_in_files(const char* pattern, const ULONG* receipt) {
    struct AnchorPath* ap = AllocVec(sizeof *ap + 256, MEMF_PUBLIC | MEMF_CLEAR);
    int found = 0;
    LONG err;
    if (ap == NULL) {
        return 0;
    }
    ap->ap_Strlen = 256;
    for (err = MatchFirst((CONST_STRPTR)pattern, ap); err == 0 && !found; err = MatchNext(ap)) {
        LONG cap = ap->ap_Info.fib_Size + 1, n;
        char* buf = ap->ap_Info.fib_DirEntryType < 0 ? AllocVec((ULONG)cap, MEMF_PUBLIC) : NULL;
        if (buf != NULL) {
            n = read_small_file((const char*)ap->ap_Buf, buf, cap);
            found = n > 0 && up_prefs_has_bytes(buf, (size_t)n, receipt, 4 * sizeof *receipt);
            FreeVec(buf);
        }
    }
    MatchEnd(ap);
    FreeVec(ap);
    return found;
}

static int receipt_in_env(const ULONG* receipt) {
    return receipt_in_files("ENV:mui/#?.prefs", receipt) || receipt_in_files("ENV:OpenMUI/#?.prefs", receipt);
}

static int receipt_in_envarc(const ULONG* receipt) {
    return receipt_in_files("ENVARC:mui/#?.prefs", receipt) || receipt_in_files("ENVARC:OpenMUI/#?.prefs", receipt);
}

/* Shows act (the pending edit, d->th) in every open UP- object without writing a file; UP_PREFS_SAVE_NONE: the saved theme again. */
static void prefs_preview(prefs_data* d, up_prefs_save act) {
    if (act == UP_PREFS_SAVE_WRITE) {
        d->previewed = UP_ThemeSetTokens((const ULONG*)(const void*)d->th.token, SEL_GUI_TOKEN_COUNT) == 0;
    } else if (act == UP_PREFS_SAVE_DELETE) {
        d->previewed = UP_ThemeSetTokens(NULL, 0) == 0;
    } else if (d->previewed) {
        (void)UP_ThemeReload();
        d->previewed = 0;
    }
}

static ULONG prefs_config_to_gadgets(struct IClass* cl, Object* obj, struct MUIP_Settingsgroup_ConfigToGadgets* msg) {
    prefs_data* d = INST_DATA(cl, obj);
    const ULONG* r = (const ULONG*)DoMethod(msg->configdata, MUIM_Dataspace_Find, UPCFG_Prefs_Receipt);
    if (d->pending != UP_PREFS_SAVE_NONE && r != NULL && memcmp(r, d->receipt, sizeof d->receipt) == 0) {
        return 0; /* the page is shown again with its own edit still pending */
    }
    d->pending = UP_PREFS_SAVE_NONE;
    prefs_preview(d, UP_PREFS_SAVE_NONE);
    d->unsaved = r != NULL && !receipt_in_envarc(r) && receipt_in_env(r);
    /* bit 0: ENV:UP-MCC/theme was read; no file is the follow-MUI state */
    d->saved_follow = (mui_theme_resolve(&d->th, PREFS_ENV_FILE, NULL) & 1) == 0;
    memcpy(d->saved, d->th.token, sizeof d->saved);
    d->saved_antialias = d->th.font_antialias;
    tokens_to_page(d);
    set(d->follow, MUIA_Selected, (ULONG)d->saved_follow);
    return prefs_follow(d);
}

static ULONG prefs_gadgets_to_config(struct IClass* cl, Object* obj, struct MUIP_Settingsgroup_GadgetsToConfig* msg) {
    prefs_data* d = INST_DATA(cl, obj);
    txt_theme out = d->th;
    struct DateStamp now;
    ULONG aa = 0, follow = 0;
    up_prefs_save act;
    get(d->follow, MUIA_Selected, &follow);
    if (!follow && page_to_tokens(d, out.token) != 0) {
        return 0; /* a malformed colour keeps the files as they were */
    }
    get(d->antialias, MUIA_Selected, &aa);
    out.font_antialias = aa != 0;
    act = up_prefs_save_action(follow != 0, d->saved_follow,
                               memcmp(out.token, d->saved, sizeof d->saved) != 0 || out.font_antialias != d->saved_antialias, d->unsaved);
    if (act == UP_PREFS_SAVE_NONE) {
        /* page not edited since it was loaded (OpenMUI Prefs saves every page), or edited back: the files stay as they are */
        if (d->pending != UP_PREFS_SAVE_NONE) {
            DoMethod(msg->configdata, MUIM_Dataspace_Remove, UPCFG_Prefs_Receipt);
        }
    } else {
        DateStamp(&now);
        d->receipt[0] = UPCFG_Prefs_Receipt;
        d->receipt[1] = (ULONG)now.ds_Days;
        d->receipt[2] = ((ULONG)now.ds_Minute << 16) | (ULONG)now.ds_Tick;
        d->receipt[3] = (ULONG)obj;
        DoMethod(msg->configdata, MUIM_Dataspace_Add, d->receipt, sizeof d->receipt, UPCFG_Prefs_Receipt);
        d->th = out;
    }
    d->pending = (uint8_t)act;
    prefs_preview(d, act);
    return 0;
}

/* Applies the pending edit to the theme files, as far as the host's own prefs files show that the user kept it. */
static void prefs_commit(prefs_data* d) {
    char text[4096];
    int n = 0, targets;
    if (d->pending == UP_PREFS_SAVE_NONE) {
        return;
    }
    targets = up_prefs_commit_targets(receipt_in_env(d->receipt), receipt_in_envarc(d->receipt));
    if (targets == 0) {
        return;
    }
    if (d->pending == UP_PREFS_SAVE_WRITE) {
        n = txt_theme_write(&d->th, text, sizeof text);
        if (n < 0) {
            return;
        }
    }
    if (d->pending == UP_PREFS_SAVE_DELETE) {
        if (targets & UP_PREFS_TO_ENVARC) {
            (void)DeleteFile((CONST_STRPTR)PREFS_ENVARC_FILE);
        }
        delete_env_theme();
    } else {
        write_theme_file(PREFS_ENV_DIR, PREFS_ENV_FILE, text, (size_t)n);
        if (targets & UP_PREFS_TO_ENVARC) {
            write_theme_file(PREFS_ENVARC_DIR, PREFS_ENVARC_FILE, text, (size_t)n);
        }
    }
    d->previewed = 1; /* the store must read the files again, also when the preview call failed */
}

static ULONG prefs_load(struct IClass* cl, Object* obj) {
    prefs_data* d = INST_DATA(cl, obj);
    char path[256];
    txt_theme t;
    copy_string(d->file, path, sizeof path);
    if (path[0] == '\0') {
        return 0;
    }
    txt_theme_default(&t);
    if (mui_theme_load(&t, NULL, path) == 1) {
        d->th = t;
        tokens_to_page(d);
    }
    return 0;
}

/* Built-in colours into the gadgets; "Follow MUI palette" is left as it is (the button is disabled while it is checked). */
static ULONG prefs_reset(struct IClass* cl, Object* obj) {
    prefs_data* d = INST_DATA(cl, obj);
    txt_theme_default(&d->th);
    tokens_to_page(d);
    return 0;
}

static ULONG __attribute__((used)) up_prefs_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    switch (msg->MethodID) {
    case OM_NEW:
        return prefs_new(cl, obj, (struct opSet*)msg);
    case MUIM_Settingsgroup_ConfigToGadgets:
        return prefs_config_to_gadgets(cl, obj, (struct MUIP_Settingsgroup_ConfigToGadgets*)msg);
    case MUIM_Settingsgroup_GadgetsToConfig:
        return prefs_gadgets_to_config(cl, obj, (struct MUIP_Settingsgroup_GadgetsToConfig*)msg);
    case UPM_Prefs_Load:
        return prefs_load(cl, obj);
    case UPM_Prefs_Reset:
        return prefs_reset(cl, obj);
    case UPM_Prefs_Follow:
        return prefs_follow(INST_DATA(cl, obj));
    case OM_DISPOSE:
        prefs_commit(INST_DATA(cl, obj));
        prefs_preview(INST_DATA(cl, obj), UP_PREFS_SAVE_NONE); /* reads the files just written, or undoes the preview (Cancel) */
        break;
    default:
        break;
    }
    return DoSuperMethodA(cl, obj, msg);
}

#else
typedef int up_prefs_host_unit; /* the page class is Amiga only; the pure mapping is src/map/up_prefs_map.c */
#endif
