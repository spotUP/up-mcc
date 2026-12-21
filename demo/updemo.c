/* UP-Demo (I685k, design 2026-11-06-mui-mcc-package.md section 10 "Final gate", item 1; section 9 Demo).
 * A plain MUI 3.8 program built against the release headers only (include/mcc/up.h, up_lib.h, the SFD-generated headers): no Selecta
 * include path, no link against sel_mcc_static (ctest mcc-demo-headers-only). It opens each of the 11 shipped classes BY NAME,
 * MUI_NewObject("UP-<Name>.mcc"), which MUI loads from MUI:Libs/mui/, puts one instance of each into one window, and prints
 *   [OK] <class> from MUI:Libs/mui (origin 0x<hex>)       the class was created
 *   [ERROR] <class> ...                                   it was not (not installed, or no origin)
 * Exit code 0 when all 11 open, 20 otherwise. The origin is the sentinel UPA_Shared_Origin: the base of the .mcc library the object's
 * class came from. A NULL origin counts as an error, because it means the class code is not coming from a library.
 * Backend: the demo uses whatever the classes pick. Without ttengine they fall back to PLAIN text; the success criterion is the same
 * (gate item 3), so there is no switch here.
 * Gate item 2 (live theme reload from UP-MCC.mcp, row I685n): the token store and the retheme list live in up-mcc.library, so a
 * Save in the prefs recolours this window. Run: UP-Demo [QUIT | AUTO | HOLD]. No argument: the window stays open until its x button,
 * Esc or Ctrl-C. QUIT closes it at once, AUTO after about 3 s (scripted runs), HOLD is the default plus a [RECT] listing of the widget boxes.
 * I1349: the window opens on Workbench at 70x80 percent (at least its content minimum) and the content is one of four tiers by screen size and pixel shape (demo_tier.h), so it opens under MUI 3.8
 * (which refuses a window whose minimum size exceeds the screen); only the narrow one needs a Scrollgroup; the program asks for 48 KB of stack (MUI 5 warns below 32000). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <dos/dos.h>
#include <graphics/text.h>
#include <exec/types.h>
#include <intuition/intuition.h>
#include <libraries/mui.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>

#include "demo_tier.h"
#include "demo_wrap.h"

#include <mcc/up.h>

struct Library* MUIMasterBase;

#ifndef MUIA_Window_Borderless
#define MUIA_Window_Borderless 0x80429d2bUL
#endif
#define DEMO_STACK_BYTES 49152UL /* I1343: MUI 5 warns below 32000; libnix does not honour a __stack cookie in this build */
/* I1352: every failure shows a requester that names the cause and the fix, then the demo exits with rc 20 (the [ERROR] line
 * stays for the rig). muimaster is open when a MUI_Request would work, but the demo fails exactly when MUI is the problem,
 * so the intuition EasyRequest serves every case. The base is renamed: libnix would open it at start and abort without it. */
#define IntuitionBase demo_IntuitionBase
struct IntuitionBase* IntuitionBase;

/* The base is opened once by demo_main and stays open for the whole run: demo_screen_tier and the requester both call Intuition. */
static void demo_requester(const char* text) {
    struct EasyStruct es;
    if (IntuitionBase == NULL) {
        return;
    }
    es.es_StructSize = sizeof es;
    es.es_Flags = 0;
    es.es_Title = (UBYTE*)"UP-Demo";
    es.es_TextFormat = (UBYTE*)"%s";
    es.es_GadgetFormat = (UBYTE*)"Ok";
    {   /* UPDEMO-DIALOGS: wrap to what the screen font fits, so the requester stays narrower than the screen and centres its button */
        static char wrapped[1024];
        struct Screen* scr = LockPubScreen(NULL);
        int cols = 60;
        if (scr != NULL) {
            int xs = scr->RastPort.Font != NULL && scr->RastPort.Font->tf_XSize > 0 ? scr->RastPort.Font->tf_XSize : 8;
            int fit = (scr->Width - 64) / xs; /* 64: requester borders and text margins */
            UnlockPubScreen(NULL, scr);
            cols = fit < cols ? fit : cols;
        }
        demo_wrap(text, wrapped, sizeof wrapped, cols);
        EasyRequest(NULL, &es, NULL, (APTR)wrapped);
    }
}

#define CLASS_COUNT 49 /* the rows of MCC_CLASS_LIBS in CMakeLists.txt */

static const struct MUI_PenSpec g_pen_spec = {"r3e3e3e3e,63636363,dddddddd"};
static const char* const g_names[CLASS_COUNT] = {"Button", "Text", "Panel", "Tabs", "Balance", "Slider",
                                                 "Progress", "Cycle", "Field", "Scroller", "List", "Checkmark", "Radio", "Popstring", "Poplist",
                                                 "Numericbutton", "Scale", "Colorfield", "Palette", "Image", "Menu", "Virtgroup", "Scrollgroup",
                                                 "Knob", "Levelmeter",
                                                 "Popobject", "Popasl", "Popscreen",
                                                 "Pendisplay", "Poppen", "Penadjust",
                                                 "Imagedisplay", "Framedisplay", "Popimage", "Popframe", "Imageadjust", "Frameadjust",
                                                 "Dirlist", "Volumelist", "Scrmodelist", "Menustrip",
                                                 "Textarea", "Rectangle", "Floattext",
                                                 "Bitmap", "Bodychunk", "Dtpic", "Pixmap", "Rawimage"};
static const char* const g_cycle_entries[] = {"First", "Second", "Third", NULL};
static const char* const g_tab_captions[] = {"Songs", "Albums", "Artists", "Playlists", NULL};
static const char* const g_reg_titles[] = {"General", "Colours", "About", NULL}; /* CASE 16 */
static const char* const g_radio_entries[] = {"Low", "Medium", "High", NULL};
static const char* const g_menu_items[] = {"Open", "Save", "-", "Quit", NULL};
/* Menustrip sample: right mouse button over the window opens the bar; Amiga+O, S, W, X, C and V work without it */
static const UP_MenuItem g_strip_items[] = {{"Open", "O", 0, 0}, {"Save", "S", 0, 0}, {"-", NULL, 0, 0}, {"Word Wrap", "W", UPV_MenuItem_Checkit | UPV_MenuItem_Toggle, 0},
                                            {"Print", "P", UPV_MenuItem_Disabled, 0}, {NULL, NULL, 0, 0}};
/* The second title: with two, a hold-drag over the bar switches between them */
static const UP_MenuItem g_strip_edit[] = {{"Cut", "X", 0, 0}, {"Copy", "C", 0, 0}, {"Paste", "V", 0, 0}, {NULL, NULL, 0, 0}};
/* CASE 11 (row 557): a 16x8 two-plane ByteRun1 body (rows: colour 1, 2, 3 as replicate runs, then colour 0 as a literal run), colour 0 transparent */
static const UBYTE g_probe_body[] = {0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF,
                                     0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00};
static const ULONG g_probe_colors[] = {0x00000000, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x20202020, 0x20202020, 0x20202020, 0xFFFFFFFF,
                                       0x20202020, 0x20202020, 0xFFFFFFFF, 0xFFFFFFFF};
/* CASE 14 (MUI gap B1): a 16x8 RGB24 RLE pixmap (two rows a run of one grey byte) and an 8x8 raw ARGB diamond, transparent outside */
static const UBYTE g_probe_pixmap[] = {0xDE, 0x40, 0xDE, 0x80, 0xDE, 0xC0, 0xDE, 0xFF};
static const struct {
    ULONG ri_Width, ri_Height, ri_Format, ri_Size, ri_Data[64];
} g_probe_raw = {8, 8, 0, 256,
                 {
                                        0x00000000UL, 0x00000000UL, 0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL, 0x00000000UL, 0x00000000UL,
                                        0x00000000UL, 0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL, 0x00000000UL,
                                        0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL,
                                        0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL,
                                        0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL,
                                        0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL,
                                        0x00000000UL, 0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL, 0x00000000UL,
                                        0x00000000UL, 0x00000000UL, 0x00000000UL, 0xFF3E63DDUL, 0xFF3E63DDUL, 0x00000000UL, 0x00000000UL, 0x00000000UL}};
static const UP_MenuItem g_probe_items[] = {{"Probe", "K", 0, 0}, {NULL, NULL, 0, 0}}; /* Amiga+K */
/* CASE 13 (row 516): the ObjStrHook copies the picked row of the popup list into the string */
static ULONG probe_row(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    (void)hook;
    (void)obj;
    return (ULONG)(uintptr_t)g_cycle_entries[cell->row % 3];
}
static ULONG probe_objstr(struct Hook* hook, Object* list, Object* str) {
    ULONG row = 0;
    (void)hook;
    GetAttr(UPA_List_Picked, list, &row);
    set(str, MUIA_String_Contents, (ULONG)g_cycle_entries[row % 3]);
    return 0;
}
static struct Hook g_probe_row_hook, g_probe_objstr_hook;
/* CASE 19 second NList: name, length, row; entry NULL is the title row */
static struct Hook g_ncols_hook;
static ULONG demo_ncols(struct Hook* hook, char** array, const char* entry) {
    static char len[8], row[8];
    (void)hook;
    if (entry == NULL) {
        array[0] = (char*)"Name", array[1] = (char*)"Length", array[2] = (char*)"Row";
        return 0;
    }
    sprintf(len, "%ld", (long)strlen(entry));
    sprintf(row, "%ld", (long)array[-1]);
    array[0] = (char*)entry, array[1] = len, array[2] = row;
    return 0;
}
/* CASE 49 and 51: printed or opened once the window is open */
static Object *g_case_ft, *g_case_about, *g_case_tree, *g_case_aboutpage;
static Object* g_case_menus[3]; /* CASE 52: Popmenu, Menudisplay, the Menubar's menu */
static Object *g_case_ti, *g_case_tis, *g_case_arg, *g_case_ct; /* CASE 61 */
static struct Hook g_ti_note;
static Object* g_case_g6[7]; /* CASE 62: Rootgrp, Winborder, Slave, Audiomixer, Audiocontrols, Applist, Cclist */
static const char* const g_case_g6_tag[7] = {"ROOTGRP", "WINBORDER", "SLAVE", "AUDIOMIXER", "AUDIOCONTROLS", "APPLIST", "CCLIST"};
static struct Hook g_g6_note;
static ULONG demo_g6_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: index into g_case_g6; arg[1]: the new value */
    (void)hook, (void)obj;
    printf("[%s] notify 0x%lx\n", g_case_g6_tag[arg[0]], (unsigned long)arg[1]);
    return 0;
}
static ULONG demo_ti_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 Textinput, 1 Textinputscroll, 2 Argstring; arg[1]: contents */
    static const char* const tag[] = {"TEXTINPUT", "TEXTINPUTSCROLL", "ARGSTRING"};
    ULONG lines = 0;
    (void)hook;
    if (arg[0] < 2) {
        GetAttr(MUIA_Textinput_Lines, obj, &lines);
    }
    printf("[%s] contents \"%s\" lines %ld\n", tag[arg[0] % 3], arg[1] != 0 ? (const char*)(uintptr_t)arg[1] : "(null)", (long)lines);
    return 0;
}
/* CASE 50 NListtree: name and kind columns, TreeNode NULL is the title row; notes print the active node, double click and selection */
static struct Hook g_tree_disp, g_tree_note;
static ULONG demo_tree_cell(struct Hook* hook, Object* obj, struct MUIP_NListtree_DisplayMessage* m) {
    (void)hook, (void)obj;
    if (m->TreeNode == NULL) {
        m->Array[0] = (STRPTR) "Name", m->Array[1] = (STRPTR) "Kind";
    } else {
        m->Array[0] = m->TreeNode->tn_Name, m->Array[1] = (STRPTR)((m->TreeNode->tn_Flags & TNF_LIST) ? "Folder" : "File");
    }
    return 0;
}
static ULONG demo_tree_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 active, 1 double click; arg[1]: the node */
    struct MUIS_Listtree_TreeNode* tn = (struct MUIS_Listtree_TreeNode*)arg[1];
    int n = 0;
    (void)hook;
    if (arg[0] == 1 && (LONG)arg[1] >= -16 && (LONG)arg[1] <= 16) GetAttr(MUIA_NListtree_Active, obj, (ULONG*)&tn); /* a MUIV value, not a node */
    printf(arg[0] == 0 ? "[ACTIVE] %s\n" : "[DCLICK] %s\n", tn != NULL ? (const char*)tn->tn_Name : "(none)");
    if (arg[0] == 0) {
        struct MUIS_Listtree_TreeNode* p = (struct MUIS_Listtree_TreeNode*)(intptr_t)MUIV_NListtree_PrevSelected_Start;
        for (;;) {
            DoMethod(obj, MUIM_NListtree_PrevSelected, (ULONG)&p);
            if (p == (struct MUIS_Listtree_TreeNode*)(intptr_t)MUIV_NListtree_PrevSelected_End || p == NULL || ++n >= 64) break;
        }
        printf("[PREV] %d\n", n);
    }
    return 0;
}
/* CASE 52: each drop-in prints a line on its key notify, so a rig run checks them without reading the screen */
static struct Hook g_gapb3_note;
static int g_clock_ticks;
static ULONG demo_gapb3_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 Calendar, 1 Clock, 2 Colorring, 3 Imagebrowser */
    (void)hook, (void)obj;
    if (arg[0] == 0) {
        printf("[CALENDAR] monthday %ld\n", (long)arg[1]);
    } else if (arg[0] == 1) {
        if (g_clock_ticks++ < 3) printf("[CLOCK] second %ld\n", (long)arg[1]); /* three ticks prove the timer; then quiet */
    } else if (arg[0] == 2) {
        printf("[COLORRING] red %08lx\n", (unsigned long)arg[1]);
    } else {
        printf("[IMAGEBROWSER] spec %s\n", arg[1] != 0 ? (const char*)arg[1] : "(none)");
    }
    return 0;
}
/* CASE 54: the gap B5 drop-ins print a line on their key notify */
static struct Hook g_gapb5_note;
static ULONG demo_gapb5_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 Backgroundadjust, 1 Frimagedisplay, 2 Popfrimage frame, 3 Popfrimage image */
    static const char* const names[] = {"[BACKGROUNDADJUST] spec", "[FRIMAGEDISPLAY] frame", "[POPFRIMAGE] frame", "[POPFRIMAGE] image"};
    (void)hook, (void)obj;
    printf("%s %s\n", names[arg[0] & 3], arg[1] != 0 ? (const char*)arg[1] : "(none)");
    return 0;
}
/* CASE 55: each Pubscreen family class prints a line on its key notify */
static struct Hook g_gapb4_note;
static ULONG demo_gapb4_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 Pubscreen, 1 Pubscreenadjust, 2 Pubscreenlist, 3 Pubscreenpanel, 4 Screenmodepanel */
    static const char* const tag[5] = {"PUBSCREEN", "PUBSCREENADJUST", "PUBSCREENLIST", "PUBSCREENPANEL", "SCREENMODEPANEL"};
    (void)hook, (void)obj;
    if (arg[0] == 1 || arg[0] == 3) {
        printf("[%s] %s\n", tag[arg[0]], arg[1] != 0 ? (const char*)arg[1] : "(none)");
    } else {
        printf("[%s] %08lx\n", tag[arg[0] < 5 ? arg[0] : 0], (unsigned long)arg[1]);
    }
    return 0;
}
/* CASE 19 and 50: TitleClick, SelectChange, selected nodes and TestPos print as text, so a rig run checks them without a mouse */
static Object *g_case_nl2, *g_case_nltree;
static APTR g_nlt_trackmo;
static struct Hook g_nl_note;
static struct Hook g_menu_note;
static ULONG demo_menu_note(struct Hook* hook, Object* obj, ULONG* arg) { /* CASE 52, arg[0]: 0 Popmenu, 1 Menudisplay, 2 Menubar */
    static const char* const tag[3] = {"POPMENU", "MENUDISPLAY", "MENUBAR"};
    (void)hook, (void)obj;
    printf("[%s] chosen %ld\n", tag[arg[0] < 3 ? arg[0] : 0], (long)arg[1]);
    return 0;
}
static ULONG demo_nl_note(struct Hook* hook, Object* obj, ULONG* arg) { /* arg[0]: 0 title click, 1 NList SelectChange, 2 NListtree SelectChange */
    (void)hook;
    if (arg[0] == 0) {
        printf("[TITLECLICK] column %ld\n", (long)arg[1]);
    } else if (arg[0] == 1) {
        ULONG act = 0;
        GetAttr(MUIA_NList_Active, obj, &act);
        printf("[SELCHG] NList active %ld\n", (long)act);
    } else {
        struct MUIS_Listtree_TreeNode* p = (struct MUIS_Listtree_TreeNode*)(intptr_t)MUIV_NListtree_NextSelected_Start;
        int n = 0;
        printf("[SELCHG] NListtree selected:");
        for (;;) {
            DoMethod(obj, MUIM_NListtree_NextSelected, (ULONG)&p);
            if (p == (struct MUIS_Listtree_TreeNode*)(intptr_t)MUIV_NListtree_NextSelected_End || p == NULL || ++n > 64) break;
            printf(" %s", (const char*)p->tn_Name);
        }
        printf("\n");
    }
    fflush(stdout);
    return 0;
}
/* kind 0 NList, 1 Listtree, 2 NListtree: sweep y down the middle of the object (window coordinates), one line per change of row or flags */
static void demo_testpos(Object* o, int kind) {
    static const char* tags[] = {"NList", "Listtree", "NListtree"};
    ULONG l = 0, t = 0, w = 0, h = 0, f, lastf = 99;
    LONG y, e, last = -99;
    GetAttr(MUIA_LeftEdge, o, &l), GetAttr(MUIA_TopEdge, o, &t), GetAttr(MUIA_Width, o, &w), GetAttr(MUIA_Height, o, &h);
    for (y = (LONG)t; y < (LONG)(t + h); y++) {
        struct MUIS_Listtree_TreeNode* tn = NULL;
        if (kind == 0) {
            struct MUI_NList_TestPos_Result r;
            memset(&r, 0, sizeof(r));
            DoMethod(o, MUIM_NList_TestPos, (ULONG)(l + w / 2), (ULONG)y, (ULONG)&r);
            e = r.entry, f = r.flags;
        } else if (kind == 1) {
            struct MUIS_Listtree_TestPos_Result r;
            memset(&r, 0, sizeof(r));
            DoMethod(o, MUIM_Listtree_TestPos, (ULONG)(l + w / 2), (ULONG)y, (ULONG)&r);
            e = r.tpr_ListEntry, f = r.tpr_Flags, tn = (struct MUIS_Listtree_TreeNode*)r.tpr_TreeNode;
        } else {
            struct MUI_NListtree_TestPos_Result r;
            memset(&r, 0, sizeof(r));
            DoMethod(o, MUIM_NListtree_TestPos, (ULONG)(l + w / 2), (ULONG)y, (ULONG)&r);
            e = r.tpr_ListEntry, f = r.tpr_Type, tn = r.tpr_TreeNode;
        }
        if (e != last || f != lastf) printf("[TESTPOS] %s y %ld entry %ld flags %lu %s\n", tags[kind], (long)(y - (LONG)t), (long)e, (unsigned long)f, tn != NULL ? (const char*)tn->tn_Name : "-");
        last = e, lastf = f;
    }
    fflush(stdout);
}
static const LONG g_graph_values[] = {3, 7, 2, 9, 5, 6, 1, 8}; /* CASE 17 */
static char g_qr_long[2954];                                      /* CASE 20: 2953 bytes, the most a version 40 symbol holds at level L */
static const char* g_nlist_rows[] = {"Alpha", "Bravo", "Charlie", "Delta", NULL}; /* CASE 19 */
/* Left and Right exclude each other (bit n = button ID n); the bar has a drag bar and labels to the right */
static struct MUIS_TheBar_Button g_thebar_buttons[] = {{0, 1, "Left", "Align left", MUIV_TheBar_ButtonFlag_Toggle | MUIV_TheBar_ButtonFlag_Selected, 1UL << 2, NULL, NULL},
                                                       {1, 2, "Right", "Align right", MUIV_TheBar_ButtonFlag_Toggle, 1UL << 1, NULL, NULL},
                                                       {MUIV_TheBar_BarSpacer, 0, NULL, NULL, 0, 0, NULL, NULL},
                                                       {2, 3, "Grid", "Show the grid", MUIV_TheBar_ButtonFlag_Toggle, 0, NULL, NULL},
                                                       {MUIV_TheBar_End, 0, NULL, NULL, 0, 0, NULL, NULL}};
/* CASE 19 image bar: one ARGB strip brush per state (normal, selected, disabled), three 12x12 cells 1 pixel apart */
#define DEMO_CELL 12
#define DEMO_STRIP_W (3 * DEMO_CELL + 2)
static ULONG g_strip_px[3][DEMO_CELL * DEMO_STRIP_W];
static struct MUIS_TheBar_Brush g_strip[3];
static struct MUIS_TheBar_Button g_thebar_img[] = {{0, 11, "Cut", "Strip cell 0", 0, 0, NULL, NULL},
                                                   {1, 12, "Copy", "Strip cell 1, toggles to the selected strip", MUIV_TheBar_ButtonFlag_Toggle, 0, NULL, NULL},
                                                   {2, 13, "Paste", "Strip cell 2 from the disabled strip", MUIV_TheBar_ButtonFlag_Disabled, 0, NULL, NULL},
                                                   {MUIV_TheBar_End, 0, NULL, NULL, 0, 0, NULL, NULL}};
static ULONG g_palette[] = {0xE5484D, 0xF5A524, 0x46A758, 0x3E63DD, 0x8E4EC6, 0x889096};
static const char* const g_artists[] = {"Virgill", "Jogeir Liljedahl", "Purple Motion", "Zabutom", "Dubmood", "Chipzel"};
static const char* const g_times[] = {"3:42", "4:05", "2:58", "5:21", "3:09", "4:47"};
static UP_ListColumns g_columns = {3, {3, 2, 0}, {NULL, NULL, "0:00"}};

/* I685w run 3: three columns (title, artist, time) and a title row; the hook gets row -1 for the column titles. */
static struct Hook g_row_hook;
static int g_list_rows = 5;
static ULONG demo_cell(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    static char text[40];
    static const char* const heads[] = {"Title", "Artist", "Time"};
    (void)hook;
    (void)obj;
    if (cell->row < 0) {
        return (ULONG)(uintptr_t)heads[cell->col % 3];
    }
    if (cell->col == 0) {
        snprintf(text, sizeof text, "Track %ld", (long)cell->row + 1);
        return (ULONG)(uintptr_t)text;
    }
    return (ULONG)(uintptr_t)(cell->col == 1 ? g_artists[cell->row % 6] : g_times[cell->row % 6]);
}

/* A caption line in a tone. */
static Object* label(const char* text, ULONG tone) {
    return MUI_NewObject((char*)"UP-Text.mcc", UPA_Text_Contents, (ULONG)text, UPA_Text_Tone, tone, TAG_DONE);
}

/* A vertical or horizontal group of up to 6 children (NULLs skipped). Stock groups with MUIA_FillArea FALSE, so the panel face shows. */
/* Fills the three strip brushes: a framed square per cell, lighter when selected, grey when disabled, the gaps transparent. */
static void demo_strips(void) {
    static const ULONG rgb[3] = {0xE5484D, 0x46A758, 0x3E63DD};
    int s, c, x, y;
    for (s = 0; s < 3; s++) {
        for (c = 0; c < 3; c++) {
            for (y = 0; y < DEMO_CELL; y++) {
                for (x = 0; x < DEMO_CELL; x++) {
                    ULONG v = s == 2 ? 0x889096 : rgb[c];
                    if (x == 0 || y == 0 || x == DEMO_CELL - 1 || y == DEMO_CELL - 1) v = 0x202020;
                    else if (s == 1) v |= 0x404040;
                    g_strip_px[s][y * DEMO_STRIP_W + c * (DEMO_CELL + 1) + x] = 0xFF000000UL | v;
                }
            }
        }
        g_strip[s].data = g_strip_px[s], g_strip[s].dataWidth = DEMO_STRIP_W, g_strip[s].dataHeight = DEMO_CELL;
        g_strip[s].dataTotalWidth = DEMO_STRIP_W * 4, g_strip[s].flags = BRFLG_ARGB | BRFLG_AlphaMask;
    }
}

static Object* box(ULONG horiz, Object* a, Object* b, Object* c, Object* d, Object* e, Object* f) {
    struct TagItem t[10];
    Object* kids[6];
    int i, n = 0;
    kids[0] = a, kids[1] = b, kids[2] = c, kids[3] = d, kids[4] = e, kids[5] = f;
    t[n].ti_Tag = MUIA_Group_Horiz, t[n++].ti_Data = horiz;
    t[n].ti_Tag = MUIA_FillArea, t[n++].ti_Data = (ULONG)FALSE;
    for (i = 0; i < 6; i++) {
        if (kids[i] != NULL) {
            t[n].ti_Tag = MUIA_Group_Child, t[n++].ti_Data = (ULONG)kids[i];
        }
    }
    t[n].ti_Tag = TAG_DONE, t[n].ti_Data = 0;
    return MUI_NewObjectA((char*)MUIC_Group, t);
}

/* An empty stretchable filler: the box it ends takes the slack instead of the group spreading it as gaps. */
static Object* spacer(void) {
    return MUI_NewObject((char*)MUIC_Rectangle, TAG_DONE);
}

/* The release packer's close button (UpRough ui_amiga.c quit_btn): flat icon-only "x". */
static Object* close_button(void) {
    return MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Role, (ULONG)UPV_Button_Role_Ghost, UPA_Button_Icon, (ULONG) "x",
                         UPA_Button_IconOnly, (ULONG)TRUE, UPA_Button_Flat, (ULONG)TRUE, TAG_DONE);
}

/* The heading with the close button at its right end, so the button sits in the window's top right corner and adds no row or column. */
static Object* title_row(Object** quit_btn) {
    *quit_btn = close_button();
    return box(TRUE, label("UP-Demo", UPV_Text_Tone_Heading), *quit_btn, NULL, NULL, NULL, NULL);
}

/* A raised card: a heading line, then the widgets. */
static Object* card(const char* title, Object* a, Object* b, Object* c, Object* d) {
    return MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Raised, MUIA_Group_Child, (ULONG)label(title, UPV_Text_Tone_Title),
                         MUIA_Group_Child, (ULONG)box(FALSE, a, b, c, d, NULL, NULL), TAG_DONE);
}

static const char* const g_page_lines[4][2] = {{"Virgill - Past Tense", "Purple Motion - Second Reality"},
                                               {"Chipzel - Spectra", "Dubmood - Cheeky Little Buggers"},
                                               {"Zabutom", "Jogeir Liljedahl"},
                                               {"Morning mix", "Late night tracker tunes"}};

/* One page per tab: a page group whose active page follows UPA_Tabs_Active (I685w run 5). */
static Object* tab_pages(Object* tabs) {
    Object* pg[4];
    Object* grp;
    int i;
    for (i = 0; i < 4; i++) {
        /* each page scrolls in an UP-Scrollgroup, so a page taller than the space left on a 256 line screen stays reachable under the tabs */
        pg[i] = MUI_NewObject((char*)MUIC_UP_Scrollgroup, MUIA_Group_Child,
                              (ULONG)box(FALSE, label(g_page_lines[i][0], UPV_Text_Tone_Normal), label(g_page_lines[i][1], UPV_Text_Tone_Muted), NULL, NULL, NULL, NULL), TAG_DONE);
    }
    grp = MUI_NewObject((char*)MUIC_Group, MUIA_Group_PageMode, (ULONG)TRUE, MUIA_Group_Child, (ULONG)pg[0], MUIA_Group_Child, (ULONG)pg[1], MUIA_Group_Child, (ULONG)pg[2],
                        MUIA_Group_Child, (ULONG)pg[3], TAG_DONE);
    if (grp != NULL) {
        DoMethod(tabs, MUIM_Notify, UPA_Tabs_Active, MUIV_EveryTime, (ULONG)grp, 3UL, MUIM_Set, MUIA_Group_ActivePage, (ULONG)MUIV_TriggerValue);
    }
    return grp;
}

/* One instance of class `index` with the tags that class needs to be valid on its own; every class is created by file name. */
static Object* make(int index) {
    char path[32];
    snprintf(path, sizeof path, "UP-%s.mcc", g_names[index]);
    switch (index) {
    case 0:
        return MUI_NewObject(path, UPA_Button_Caption, (ULONG) "Play", UPA_Button_Icon, (ULONG) "play", UPA_Button_Role, (ULONG)UPV_Button_Role_Accent, TAG_DONE);
    case 1:
        return MUI_NewObject(path, UPA_Text_Contents, (ULONG) "Welcome back. Every control below is a UP class loaded by name.", UPA_Text_Tone, (ULONG)UPV_Text_Tone_Muted, TAG_DONE);
    case 2:
        return MUI_NewObject(path, UPA_Panel_Role, (ULONG)UPV_Panel_Role_Surface, MUIA_Group_Child, (ULONG)label("Panel: a Surface role card", UPV_Text_Tone_Normal),
                             MUIA_Group_Child, (ULONG)label("It paints its face in the theme token.", UPV_Text_Tone_Muted), TAG_DONE);
    case 3:
        return MUI_NewObject(path, UPA_Tabs_Captions, (ULONG)g_tab_captions, TAG_DONE);
    case 4:
        return MUI_NewObject(path, TAG_DONE);
    case 5:
        return MUI_NewObject(path, MUIA_Numeric_Min, 0UL, MUIA_Numeric_Max, 100UL, MUIA_Numeric_Value, 40UL, TAG_DONE);
    case 6:
        return MUI_NewObject(path, UPA_Progress_Value, 62UL, UPA_Progress_Max, 100UL, TAG_DONE);
    case 7:
        return MUI_NewObject(path, UPA_Cycle_Entries, (ULONG)g_cycle_entries, TAG_DONE);
    case 8:
        return MUI_NewObject(path, UPA_Field_Placeholder, (ULONG) "Search songs, albums, artists", TAG_DONE);
    case 9:
        return MUI_NewObject(path, UPA_Scroller_Entries, 100UL, UPA_Scroller_Visible, 10UL, TAG_DONE);
    case 11:
        return MUI_NewObject(path, UPA_Checkmark_Label, (ULONG) "Shuffle on", TAG_DONE);
    case 12:
        return MUI_NewObject(path, UPA_Radio_Entries, (ULONG)g_radio_entries, UPA_Radio_Active, 1UL, TAG_DONE);
    case 13:
        return MUI_NewObject(path, TAG_DONE);
    case 14:
        return MUI_NewObject(path, UPA_Poplist_Entries, (ULONG)g_cycle_entries, UPA_Poplist_Active, 0UL, TAG_DONE);
    case 15:
        return MUI_NewObject(path, UPA_Numeric_Min, 0UL, UPA_Numeric_Max, 10UL, UPA_Numeric_Value, 4UL, TAG_DONE);
    case 16:
        return MUI_NewObject(path, UPA_Scale_Min, 0UL, UPA_Scale_Max, 100UL, UPA_Scale_Ticks, 11UL, TAG_DONE);
    case 17:
        return MUI_NewObject(path, UPA_Colorfield_RGB, 0x3E63DDUL, TAG_DONE);
    case 18:
        return MUI_NewObject(path, UPA_Palette_Entries, (ULONG)g_palette, UPA_Palette_Count, 6UL, UPA_Palette_Columns, 6UL, TAG_DONE);
    case 19:
        return MUI_NewObject(path, TAG_DONE);
    case 20:
        return MUI_NewObject(path, UPA_Menu_Title, (ULONG) "File", UPA_Menu_Items, (ULONG)g_menu_items, TAG_DONE);
    case 21:
        return MUI_NewObject(path, MUIA_Group_Child, (ULONG)label("Virtgroup: contents at their own size", UPV_Text_Tone_Normal), TAG_DONE);
    case 22:
        return MUI_NewObject(path, MUIA_Group_Child, (ULONG)label("Scrollgroup: scroller shows when taller", UPV_Text_Tone_Normal), TAG_DONE);
    case 23:
        return MUI_NewObject(path, MUIA_Numeric_Min, 0UL, MUIA_Numeric_Max, 100UL, MUIA_Numeric_Value, 65UL, TAG_DONE);
    case 24:
        return MUI_NewObject(path, MUIA_Numeric_Min, 0UL, MUIA_Numeric_Max, 100UL, MUIA_Numeric_Value, 30UL, MUIA_Levelmeter_Label, (ULONG) "Level", TAG_DONE);
    case 25: /* Popobject: a text card as the popup object (MUI 3.8 MUIA_Popobject_Object) */
        return MUI_NewObject(path, MUIA_Popobject_Object,
                             (ULONG)MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Popup, UPA_Panel_Popup, (ULONG)TRUE,
                                                  MUIA_Group_Child, (ULONG)label("Popobject: any object as popup", UPV_Text_Tone_Normal), TAG_DONE),
                             TAG_DONE);
    case 26:
        return MUI_NewObject(path, MUIA_Popasl_Type, 0UL /* ASL_FileRequest */, TAG_DONE);
    case 27:
        return MUI_NewObject(path, TAG_DONE);
    case 28:
    case 29:
    case 30:
        return MUI_NewObject(path, MUIA_Pendisplay_Spec, (ULONG)&g_pen_spec, TAG_DONE);
    case 31: /* MUI gap E */
    case 33:
    case 35:
        return MUI_NewObject(path, MUIA_Imagedisplay_Spec, (ULONG) "2:r3E3E3E3E,63636363,DDDDDDDD", TAG_DONE);
    case 32:
    case 34:
    case 36:
        return MUI_NewObject(path, MUIA_Framedisplay_Spec, (ULONG) "910202", TAG_DONE);
    case 37:
        return MUI_NewObject(path, MUIA_Dirlist_Directory, (ULONG) "SYS:", MUIA_Dirlist_RejectIcons, (ULONG)TRUE, TAG_DONE);
    case 38:
    case 39:
        return MUI_NewObject(path, TAG_DONE);
    case 40: /* Menustrip: invisible; two UP-Menu children with the Menuitem model, so a drag can switch titles */
        return MUI_NewObject(path, MUIA_Family_Child,
                             (ULONG)MUI_NewObject((char*)"UP-Menu.mcc", UPA_Menu_Title, (ULONG) "Project", UPA_Menu_Entries, (ULONG)g_strip_items, TAG_DONE),
                             MUIA_Family_Child,
                             (ULONG)MUI_NewObject((char*)"UP-Menu.mcc", UPA_Menu_Title, (ULONG) "Edit", UPA_Menu_Entries, (ULONG)g_strip_edit, TAG_DONE), TAG_DONE);
    case 41: /* Textarea: plain, no own tags needed */
        return MUI_NewObject(path, TAG_DONE);
    case 42:
        return MUI_NewObject(path, MUIA_Rectangle_HBar, (ULONG)TRUE, TAG_DONE);
    case 43:
        return MUI_NewObject(path, MUIA_Floattext_Text, (ULONG) "Floattext: read-only text that wraps at the word.", TAG_DONE);
    case 44: /* Bitmap and Bodychunk: the CASE 11 body under the MUI ids */
    case 45:
        return MUI_NewObject(path, MUIA_Bodychunk_Body, (ULONG)g_probe_body, MUIA_Bodychunk_Compression, 1UL, MUIA_Bodychunk_Depth, 2UL, MUIA_Bitmap_Width, 16UL,
                             MUIA_Bitmap_Height, 8UL, MUIA_Bitmap_SourceColors, (ULONG)g_probe_colors, MUIA_Bitmap_Transparent, index == 44 ? 0UL : (ULONG)-1,
                             MUIA_Bodychunk_Masking, index == 44 ? 2UL : 0UL, TAG_DONE);
    case 46: /* Dtpic: no file, the outline box */
        return MUI_NewObject(path, TAG_DONE);
    case 47:
        return MUI_NewObject(path, MUIA_Pixmap_Data, (ULONG)g_probe_pixmap, MUIA_Pixmap_Format, (ULONG)MUIV_Pixmap_Format_RGB24, MUIA_Pixmap_Width, 16UL,
                             MUIA_Pixmap_Height, 8UL, MUIA_Pixmap_Compression, (ULONG)MUIV_Pixmap_Compression_RLE, MUIA_Pixmap_CompressedSize,
                             (ULONG)sizeof g_probe_pixmap, TAG_DONE);
    case 48:
        return MUI_NewObject(path, MUIA_Rawimage_Data, (ULONG)&g_probe_raw, TAG_DONE);
    default:
        g_row_hook.h_Entry = (__typeof__(g_row_hook.h_Entry))(void (*)(void))HookEntry;
        g_row_hook.h_SubEntry = (__typeof__(g_row_hook.h_SubEntry))(void (*)(void))demo_cell;
        return MUI_NewObject(path, UPA_List_Count, 20UL, UPA_List_CellHook, (ULONG)(uintptr_t)&g_row_hook, UPA_List_Columns, (ULONG)(uintptr_t)&g_columns,
                             UPA_List_Title, (ULONG)TRUE, UPA_List_MultiSelect, (ULONG)UPV_List_MultiSelect_Shifted, UPA_List_MaxRows, (ULONG)(ULONG)g_list_rows, TAG_DONE);
    }
}

/* I1349: an unused sample object leaves the tree before the window exists; its slot is NULL afterwards. */
static void demo_drop(Object** obj, int i) {
    if (obj[i] != NULL) {
        MUI_DisposeObject(obj[i]);
        obj[i] = NULL;
    }
}

/* The layout for the Workbench screen; *width is its width (0 without a screen). */
static int demo_screen_tier(int* width) {
    struct Screen* scr = LockPubScreen(NULL);
    struct DrawInfo* dri;
    int tier = DEMO_LOW;
    *width = 0;
    if (scr != NULL) {
        dri = GetScreenDrawInfo(scr);
        *width = scr->Width;
        tier = demo_tier(scr->Width, scr->Height, dri != NULL ? (int)dri->dri_Resolution.X : 0, dri != NULL ? (int)dri->dri_Resolution.Y : 0);
        if (dri != NULL) {
            FreeScreenDrawInfo(scr, dri);
        }
        UnlockPubScreen(NULL, scr);
    }
    return tier;
}

static int demo_body(int argc, char** argv) {
    Object* obj[CLASS_COUNT];
    Object *app = NULL, *win, *root, *content = NULL, *quit_btn = NULL;
    ULONG sigs = 0, is_open = 0;
    int quit_now = argc > 1 && argv[1] != NULL && strcmp(argv[1], "QUIT") == 0;
    int hold = argc > 1 && argv[1] != NULL && strcmp(argv[1], "HOLD") == 0;
    int auto_close = argc > 1 && argv[1] != NULL && strcmp(argv[1], "AUTO") == 0;
    int i, ok = 0, ticks = 0;
    int scr_w;
    int tier = demo_screen_tier(&scr_w);
    int mode = argc > 2 && argv[1] != NULL && strcmp(argv[1], "CASE") == 0 ? atoi(argv[2]) : 0; /* RIGCHECK: 1 menustrip, 2 imagedisplay, 3 textarea, 4 Popasl/Popscreen/Popobject, 5 Framedisplay/Popimage/Popframe/Imageadjust/Frameadjust, 6 Pendisplay/Poppen/Penadjust, 7 Dirlist, 8 Volumelist, 9 Scrmodelist, 10 Floattext, 11 Image ByteRun1 body + Amiga+K menu (557), 12 bare Cycle (716), 13 Popobject ObjStrHook (516), 14 Bitmap/Bodychunk/Dtpic/Pixmap/Rawimage (MUI gap B1), 15 Scrollbutton/Coloradjust/Lamp/Crawling (MUI gaps B2 + B4), 16 Register + Title (gap B3), 17 Flexgroup/Qrcode/Graph/Iconimage + Field BetterString options (gap B5), 18 UP-Window + UP-Application (gap B6), 19 Listtree/NList/Thebar (gap B5 rest), 20 Qrcode ECC L/M/Q/H + version 40, 21 Field NoNotify/StayActive/SelectOnActive/InactiveContents + DoAction keys, 22 Flexgroup height-for-width, 23 TextEditor (stub), 24 Field String attrs, 25 List drag reorder, 49 NListview/NBalance/NFloattext, 50 NListtree columns + notifies, 51 Aboutbox, 52 Calendar/Clock/Colorring/Imagebrowser, 53 Popmenu/Menudisplay/Menubar/Aboutpage, 61 Textinput/Textinputscroll/Argstring/Calltips/HotkeyString, 54 Backgroundadjust/Frimagedisplay/Popfrimage/Imagespace/Screenspace, 55 Pubscreen/Pubscreenadjust/Pubscreenlist/Pubscreenpanel/Screenmodepanel, 62 Rootgrp/Winborder/Slave/Audiomixer/Audiocontrols/Applist/Cclist, 63 wheel over Floattext and Textarea in a scroll group */

    memset(obj, 0, sizeof obj);
    MUIMasterBase = OpenLibrary((CONST_STRPTR) "muimaster.library", 19);
    if (MUIMasterBase == NULL) {
        printf("[ERROR] muimaster.library 19\n");
        demo_requester("muimaster.library 19 (MUI 3.8) is not installed.\nInstall MUI 3.8, then start UP-Demo again.");
        return 20;
    }
    g_list_rows = tier == DEMO_FULL ? 5 : 3;
    for (i = 0; i < CLASS_COUNT; i++) {
        ULONG origin = 0;
        obj[i] = make(i);
        if (obj[i] == NULL) {
            printf("[ERROR] %s (MUI_NewObject UP-%s.mcc returned NULL)\n", g_names[i], g_names[i]);
            continue;
        }
        GetAttr(UPA_Shared_Origin, obj[i], &origin);
        if (origin == 0) {
            printf("[ERROR] %s (no origin: the class code is not from a library)\n", g_names[i]);
            continue;
        }
        printf("[OK] %s from MUI:Libs/mui (origin 0x%08lx)\n", g_names[i], (unsigned long)origin);
        ok++;
    }
    if (ok != CLASS_COUNT) {
        char msg[300];
        size_t n;
        snprintf(msg, sizeof msg, "These classes did not open:");
        for (i = 0; i < CLASS_COUNT; i++) {
            n = strlen(msg);
            if (obj[i] == NULL && n < sizeof msg - 16) {
                snprintf(msg + n, sizeof msg - n, " UP-%s", g_names[i]);
            }
        }
        n = strlen(msg);
        snprintf(msg + n, sizeof msg - n, "\nInstall the UP-MCC classes (UP-<name>.mcc) in MUI:Libs/mui and up-mcc.library in LIBS:, then start again.");
        demo_requester(msg);
    }
    if (ok == CLASS_COUNT) {
        {   /* I1349: the window covers the screen and the content is chosen to fit it, scrolling only in the narrow tier: four tiers (demo_tier.h) */
            Object* ctl;
            Object* pbk;
            ctl = mode != 0 ? NULL : card("Controls", /* CASE mode builds its own tree; an unattached card would never be disposed */
                       box(TRUE, obj[0], MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Caption, (ULONG) "Shuffle", UPA_Button_Icon, (ULONG) "shuffle", TAG_DONE),
                           MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Caption, (ULONG) "Queue", UPA_Button_Role, (ULONG)UPV_Button_Role_Ghost, TAG_DONE),
                           MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Role, (ULONG)UPV_Button_Role_Toggle, TAG_DONE), label("Repeat", UPV_Text_Tone_Normal), NULL),
                       box(FALSE, label("Search", UPV_Text_Tone_Muted), obj[8], obj[7], NULL, NULL, NULL), NULL, NULL);
            if (mode != 0) {
                pbk = NULL;
            } else if (tier == DEMO_LOW) { /* short labels beside the sliders (above them the card stood 30 px taller than Controls); no
                                      * scroller: its 80 row minimum made the card row 126 rows (Controls needs 97) and left both cards half empty */
                pbk = card("Playback",
                           MUI_NewObject((char*)MUIC_Group, MUIA_Group_Columns, 2UL, MUIA_FillArea, (ULONG)FALSE, MUIA_Group_Child,
                                         (ULONG)label("Volume", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)obj[5], MUIA_Group_Child,
                                         (ULONG)label("Elapsed", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)obj[6], TAG_DONE),
                           NULL, NULL, NULL);
            } else {
                pbk = card("Playback", label("Volume 40", UPV_Text_Tone_Muted), obj[5], label("Elapsed 2:05 of 3:22", UPV_Text_Tone_Muted),
                           box(FALSE, obj[6], label("Scroll position", UPV_Text_Tone_Muted),
                               /* narrow: the card has the whole width, and the scroller's own 10 would be the maximum of it */
                               tier == DEMO_NARROW ? box(TRUE, obj[9], spacer(), NULL, NULL, NULL, NULL) : obj[9], NULL, NULL, NULL));
            }
            if (mode != 0) {
                Object* a = NULL;
                Object* b = NULL;
                Object* c = NULL;
                Object* d = NULL;
                Object* e = NULL;
                Object* f = NULL;
                if (mode == 2) {
                    /* Specs that draw something visible in IDS_NORMAL: "6:3" (ListBack), "0:128" (MUII_BACKGROUND) and "1:4" (an
                     * unselected checkmark, no glyph) all paint the plain background pen in MUI and Zune, which read as a fault. */
                    a = MUI_NewObject((char*)"UP-Imagedisplay.mcc", MUIA_Imagedisplay_Spec, (ULONG) "6:23", TAG_DONE); /* MUII_HardDisk */
                    b = MUI_NewObject((char*)"UP-Imagedisplay.mcc", MUIA_Imagedisplay_Spec, (ULONG) "0:132", TAG_DONE); /* MUII_SHADOWBACK dither */
                    c = MUI_NewObject((char*)"UP-Imagedisplay.mcc", MUIA_Imagedisplay_Spec, (ULONG) "1:0", TAG_DONE); /* arrow up vector */
                    d = MUI_NewObject((char*)"UP-Imagedisplay.mcc", MUIA_Imagedisplay_Spec, (ULONG) "5:RAM:pic.iff", TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Imagedisplay.mcc", MUIA_Imagedisplay_Spec, (ULONG) "2:r3E3E3E3E,63636363,DDDDDDDD", TAG_DONE);
                    f = obj[33];
                } else if (mode == 3) {
                    a = MUI_NewObject((char*)"UP-Textarea.mcc", UPA_TextArea_Text, (ULONG) "alpha beta gamma\nsecond line of words\nthird line here", TAG_DONE);
                    if (a == NULL) a = obj[41];
                } else if (mode == 4) {
                    a = obj[26];
                    b = obj[27];
                    c = obj[25];
                } else if (mode == 5) {
                    a = obj[32];
                    b = obj[33];
                    c = obj[34];
                    d = obj[35];
                    e = obj[36];
                } else if (mode == 6) {
                    a = obj[28];
                    b = obj[29];
                    c = obj[30];
                } else if (mode == 7) {
                    a = obj[37];
                } else if (mode == 8) {
                    a = obj[38];
                } else if (mode == 9) {
                    a = obj[39];
                } else if (mode == 10) {
                    a = obj[43];
                } else if (mode == 11) {
                    a = MUI_NewObject((char*)"UP-Image.mcc", UPA_Image_Body, (ULONG)g_probe_body, UPA_Image_Compression, 1UL, UPA_Image_Depth, 2UL, UPA_Image_Width, 16UL,
                                      UPA_Image_Height, 8UL, UPA_Image_SourceColors, (ULONG)g_probe_colors, UPA_Image_Transparent, 0UL, UPA_Image_Masking, 2UL, TAG_DONE);
                    b = label("Amiga+K: Probe (right mouse button opens the bar)", UPV_Text_Tone_Normal);
                    c = MUI_NewObject((char*)"UP-Menustrip.mcc", MUIA_Family_Child,
                                      (ULONG)MUI_NewObject((char*)"UP-Menu.mcc", UPA_Menu_Title, (ULONG) "Probe", UPA_Menu_Entries, (ULONG)g_probe_items, TAG_DONE), TAG_DONE);
                } else if (mode == 12) {
                    a = MUI_NewObject((char*)"UP-Cycle.mcc", TAG_DONE); /* no entries */
                } else if (mode == 15) { /* MUI gaps B2 + B4 */
                    a = MUI_NewObject((char*)"UP-Scrollbutton.mcc", UPA_Scrollbutton_Direction, (ULONG)UPV_Scrollbutton_Down, TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Coloradjust.mcc", MUIA_Coloradjust_Red, 0x40404040UL, MUIA_Coloradjust_Green, 0x80808080UL,
                                      MUIA_Coloradjust_Blue, 0xC0C0C0C0UL, TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Lamp.mcc", MUIA_Lamp_Type, (ULONG)MUIV_Lamp_Type_Huge, MUIA_Lamp_Color, (ULONG)MUIV_Lamp_Color_Ok, TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Crawling.mcc", MUIA_FixHeightTxt, (ULONG) "X", MUIA_Group_Child, (ULONG)label("Crawling line one", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("Crawling line two", UPV_Text_Tone_Muted),
                                      MUIA_Group_Child, (ULONG)label("Crawling line three", UPV_Text_Tone_Normal), TAG_DONE);
                } else if (mode == 13) {
                    Object* pl;
                    g_probe_row_hook.h_Entry = (__typeof__(g_probe_row_hook.h_Entry))(void (*)(void))HookEntry;
                    g_probe_row_hook.h_SubEntry = (__typeof__(g_probe_row_hook.h_SubEntry))(void (*)(void))probe_row;
                    g_probe_objstr_hook.h_Entry = (__typeof__(g_probe_objstr_hook.h_Entry))(void (*)(void))HookEntry;
                    g_probe_objstr_hook.h_SubEntry = (__typeof__(g_probe_objstr_hook.h_SubEntry))(void (*)(void))probe_objstr;
                    pl = MUI_NewObject((char*)"UP-List.mcc", UPA_List_Count, 3UL, UPA_List_MaxRows, 3UL, UPA_List_RowHook, (ULONG)&g_probe_row_hook, TAG_DONE);
                    a = MUI_NewObject((char*)"UP-Popobject.mcc", MUIA_Popobject_Object, (ULONG)pl, MUIA_Popobject_ObjStrHook, (ULONG)&g_probe_objstr_hook, TAG_DONE);
                    if (a != NULL && pl != NULL) {
                        DoMethod(pl, MUIM_Notify, UPA_List_Picked, MUIV_EveryTime, (ULONG)a, 2UL, MUIM_Popstring_Close, (ULONG)TRUE);
                    }
                } else if (mode == 14) { /* Bitmap (transparent colour 0), Bodychunk (opaque), Pixmap (four grey bands), Rawimage (blue diamond), Dtpic (empty outline) */
                    a = obj[44], b = obj[45], c = obj[47], d = obj[48], e = obj[46];
                } else if (mode == 16) { /* gap B3: tabs switch the pages (Title heads its own page group); Title needs Title.mui (OpenMUI), so MUI 3.8 shows a note instead */
                    a = MUI_NewObject((char*)"UP-Register.mcc", MUIA_Register_Titles, (ULONG)g_reg_titles, MUIA_Register_Frame, (ULONG)TRUE, MUIA_Group_ActivePage, 1UL,
                                      MUIA_Group_Child, (ULONG)label("General page", UPV_Text_Tone_Normal), MUIA_Group_Child, (ULONG)label("Colours page", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("About page", UPV_Text_Tone_Normal), TAG_DONE);
                    /* Title only switches pages as the first child of a group: that group turns into the page group and takes the pages after it */
                    b = MUI_NewObject((char*)"UP-Title.mcc", MUIA_Title_Clickable, (ULONG)TRUE, MUIA_Group_Child, (ULONG)label("One", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("Two", UPV_Text_Tone_Normal), TAG_DONE);
                    if (b == NULL) {
                        b = label("UP-Title: Title.mui missing", UPV_Text_Tone_Muted);
                    } else {
                        b = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Surface, MUIA_Group_Child, (ULONG)b, /* pages on the SURFACE paper like the tabs */
                                          MUIA_Group_Child, (ULONG)label("Page one", UPV_Text_Tone_Normal),
                                          MUIA_Group_Child, (ULONG)label("Page two", UPV_Text_Tone_Normal), TAG_DONE);
                    }
                } else if (mode == 17) { /* gap B5: labels flow onto new rows, QR of a URL, eight bars, the Palette prefs icon (a stock OS 3 icon, the same on every system), a 12-column read-only field */
                    a = MUI_NewObject((char*)"UP-Flexgroup.mcc", UPA_Flexgroup_Spacing, 6UL, MUIA_Group_Child, (ULONG)label("Flexgroup", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("wraps", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)label("its children", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("onto rows", UPV_Text_Tone_Muted), TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG) "https://aminet.net/", TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Graph.mcc", UPA_Graph_Values, (ULONG)g_graph_values, UPA_Graph_Count, 8UL, TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Iconimage.mcc", UPA_Iconimage_File, (ULONG) "SYS:Prefs/Palette", TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Field.mcc", MUIA_BetterString_Columns, 12UL, MUIA_BetterString_NoInput, (ULONG)TRUE, TAG_DONE);
                    if (e != NULL) DoMethod(e, MUIM_BetterString_Insert, (ULONG) "read only", (ULONG)MUIV_BetterString_Insert_EndOfString);
                } else if (mode == 19) { /* gap B5: sorted tree (folders first, Title row, renamed leaf), sorted NList insert, bar with drag bar, live TheBar methods, drag-drop tree */
                    a = MUI_NewObject((char*)"UP-Listtree.mcc", MUIA_Listtree_Title, (ULONG) "Files", MUIA_Listtree_SortHook,
                                      (ULONG)MUIV_Listtree_SortHook_LeavesBottom, MUIA_Listtree_DragDropSort, (ULONG)TRUE, TAG_DONE); /* drag a node onto another to move it */
                    if (a != NULL) {
                        APTR folder = (APTR)DoMethod(a, MUIM_Listtree_Insert, (ULONG) "Demos", 0UL, (ULONG)MUIV_Listtree_Insert_ListNode_Root,
                                                     (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, (ULONG)(TNF_LIST | TNF_OPEN));
                        DoMethod(a, MUIM_Listtree_Insert, (ULONG) "Intro", 0UL, (ULONG)folder, (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, 0UL);
                        DoMethod(a, MUIM_Listtree_Insert, (ULONG) "Trackmo", 0UL, (ULONG)folder, (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, 0UL);
                        DoMethod(a, MUIM_Listtree_Insert, (ULONG) "Readme", 0UL, (ULONG)MUIV_Listtree_Insert_ListNode_Root,
                                 (ULONG)MUIV_Listtree_Insert_PrevNode_Sorted, 0UL);
                        DoMethod(a, MUIM_Listtree_Insert, (ULONG) "About", 0UL, (ULONG)MUIV_Listtree_Insert_ListNode_Root,
                                 (ULONG)MUIV_Listtree_Insert_PrevNode_Sorted, 0UL); /* sorted: lands above Readme, below Demos */
                        DoMethod(a, MUIM_Listtree_Rename,
                                 DoMethod(a, MUIM_Listtree_FindName, (ULONG)MUIV_Listtree_FindName_ListNode_Root, (ULONG) "Trackmo", 0UL),
                                 (ULONG) "Trackmo (renamed)", 0UL);
                        DoMethod(a, MUIM_Listtree_Sort, (ULONG)MUIV_Listtree_GetEntry_ListNode_Root, 0UL);
                        g_case_tree = a;
                    } else {
                        a = label("UP-Listtree: Listtree.mcc missing", UPV_Text_Tone_Muted);
                    }
                    b = MUI_NewObject((char*)"UP-NList.mcc", MUIA_NList_SourceArray, (ULONG)g_nlist_rows, TAG_DONE);
                    if (b == NULL) b = label("UP-NList: NList.mcc missing", UPV_Text_Tone_Muted);
                    else {
                        Object* b2;
                        ULONG act = 0;
                        DoMethod(b, MUIM_NList_InsertSingle, (ULONG) "Bravissimo", (ULONG)MUIV_NList_Insert_Sorted); /* lands before Bravo: "Bravi" < "Bravo" */
                        SetAttrs(b, MUIA_NList_Active, 2UL, TAG_DONE);
                        GetAttr(MUIA_NList_Active, b, &act);
                        printf("[NLIST] b active %ld\n", (long)act);
                        g_ncols_hook.h_Entry = (__typeof__(g_ncols_hook.h_Entry))(void (*)(void))HookEntry;
                        g_ncols_hook.h_SubEntry = (__typeof__(g_ncols_hook.h_SubEntry))(void (*)(void))demo_ncols;
                        b2 = MUI_NewObject((char*)"UP-NList.mcc", MUIA_NList_SourceArray, (ULONG)g_nlist_rows, MUIA_NList_Format, (ULONG) ",,",
                                           MUIA_NList_Title, (ULONG)TRUE, MUIA_NList_DisplayHook, (ULONG)&g_ncols_hook, MUIA_NList_Active, 1UL, TAG_DONE);
                        if (b2 != NULL) {
                            act = 0;
                            GetAttr(MUIA_NList_Active, b2, &act);
                            printf("[NLIST] b2 3 columns, active %ld\n", (long)act); /* construction value; once open the demo moves it to 3 (Delta) */
                            g_nl_note.h_Entry = (__typeof__(g_nl_note.h_Entry))(void (*)(void))HookEntry;
                            g_nl_note.h_SubEntry = (__typeof__(g_nl_note.h_SubEntry))(void (*)(void))demo_nl_note;
                            DoMethod(b2, MUIM_Notify, MUIA_NList_TitleClick, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_nl_note, 0UL, MUIV_TriggerValue);
                            DoMethod(b2, MUIM_Notify, MUIA_NList_SelectChange, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_nl_note, 1UL, MUIV_TriggerValue);
                            g_case_nl2 = b2;
                            b = box(FALSE, b, b2, NULL, NULL, NULL, NULL);
                        }
                    }
                    c = MUI_NewObject((char*)"UP-Thebar.mcc", MUIA_TheBar_Buttons, (ULONG)g_thebar_buttons, MUIA_TheBar_DragBar, (ULONG)TRUE,
                                      MUIA_TheBar_LabelPos, (ULONG)MUIV_TheBar_LabelPos_Right, TAG_DONE);
                    if (c == NULL) c = label("UP-Thebar: Thebar.mcc missing", UPV_Text_Tone_Muted);
                    demo_strips();
                    d = MUI_NewObject((char*)"UP-Thebar.mcc", MUIA_TheBar_Buttons, (ULONG)g_thebar_img, MUIA_TheBar_StripBrush, (ULONG)&g_strip[0],
                                      MUIA_TheBar_SelStripBrush, (ULONG)&g_strip[1], MUIA_TheBar_DisStripBrush, (ULONG)&g_strip[2], MUIA_TheBar_StripCols, 3UL,
                                      MUIA_TheBar_StripHSpace, 1UL, TAG_DONE);
                    if (d == NULL) d = label("UP-Thebar image bar: Thebar.mcc missing", UPV_Text_Tone_Muted);
                    { /* live settings on both bars: images only, labels left, drag bar */
                        static const char* const cap[3] = {"Images Only", "Labels Left", "Drag Bar"};
                        Object* t[3];
                        for (i = 0; i < 3; i++) {
                            t[i] = MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Caption, (ULONG)cap[i], UPA_Button_Role, (ULONG)UPV_Button_Role_Toggle,
                                                 MUIA_Selected, (ULONG)(i == 2), TAG_DONE);
                        }
                        for (i = 0; i < 2 && t[0] != NULL && t[1] != NULL; i++) { /* i 0: the text bar c, i 1: the image bar d */
                            Object* bar = i == 0 ? c : d;
                            DoMethod(t[0], MUIM_Notify, MUIA_Selected, TRUE, (ULONG)bar, 3, MUIM_Set, MUIA_TheBar_ViewMode, MUIV_TheBar_ViewMode_Gfx);
                            DoMethod(t[0], MUIM_Notify, MUIA_Selected, FALSE, (ULONG)bar, 3, MUIM_Set, MUIA_TheBar_ViewMode, MUIV_TheBar_ViewMode_TextGfx);
                            DoMethod(t[1], MUIM_Notify, MUIA_Selected, TRUE, (ULONG)bar, 3, MUIM_Set, MUIA_TheBar_LabelPos, MUIV_TheBar_LabelPos_Left);
                            DoMethod(t[1], MUIM_Notify, MUIA_Selected, FALSE, (ULONG)bar, 3, MUIM_Set, MUIA_TheBar_LabelPos,
                                     i == 0 ? MUIV_TheBar_LabelPos_Right : MUIV_TheBar_LabelPos_Bottom);
                        }
                        if (t[2] != NULL) DoMethod(t[2], MUIM_Notify, MUIA_Selected, MUIV_EveryTime, (ULONG)c, 3, MUIM_Set, MUIA_TheBar_DragBar, MUIV_TriggerValue);
                        e = box(TRUE, t[0], t[1], t[2], NULL, NULL, NULL);
                    }
                    if (c != NULL && d != NULL) { /* live methods on the text bar c; Grid (ID 3) disables the image bar until Kill Notify */
                        static const char* const cap[6] = {"Add Spacer", "Rebuild", "Kill Notify", "Text Only", "Remove Spacers", "Enable Paste"};
                        Object* m[6];
                        for (i = 0; i < 6; i++) {
                            m[i] = MUI_NewObject((char*)"UP-Button.mcc", UPA_Button_Caption, (ULONG)cap[i], UPA_Button_Role,
                                                 (ULONG)(i < 3 || i == 5 ? UPV_Button_Role_Normal : UPV_Button_Role_Toggle), TAG_DONE);
                        }
                        DoMethod(c, MUIM_TheBar_Notify, 3UL, MUIA_Selected, MUIV_EveryTime, (ULONG)d, 3, MUIM_Set, MUIA_Disabled, MUIV_TriggerValue);
                        if (m[0] != NULL) DoMethod(m[0], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)c, 3, MUIM_TheBar_AddSpacer, 9UL, MUIV_TheBar_BarSpacer);
                        if (m[1] != NULL) DoMethod(m[1], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)c, 1, MUIM_TheBar_Rebuild);
                        if (m[2] != NULL) DoMethod(m[2], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)c, 4, MUIM_TheBar_KillNotify, 3UL, MUIA_Selected, 0UL);
                        for (i = 0; i < 2 && m[3] != NULL; i++) { /* both bars; TextOnly FALSE is a no-op in TheBar, so going back sets the text+image view */
                            DoMethod(m[3], MUIM_Notify, MUIA_Selected, TRUE, (ULONG)(i == 0 ? c : d), 3, MUIM_Set, MUIA_TheBar_TextOnly, TRUE);
                            DoMethod(m[3], MUIM_Notify, MUIA_Selected, FALSE, (ULONG)(i == 0 ? c : d), 3, MUIM_Set, MUIA_TheBar_ViewMode, MUIV_TheBar_ViewMode_TextGfx);
                        }
                        if (m[4] != NULL) { /* on: Add Spacer adds nothing */
                            DoMethod(m[4], MUIM_Notify, MUIA_Selected, TRUE, (ULONG)c, 3, MUIM_Set, MUIA_TheBar_RemoveSpacers, MUIV_TheBar_RemoveSpacers_All);
                            DoMethod(m[4], MUIM_Notify, MUIA_Selected, FALSE, (ULONG)c, 3, MUIM_Set, MUIA_TheBar_RemoveSpacers, 0UL);
                        }
                        /* Enable Paste (ID 13) while Grid disables bar d: Paste stays grey, turns on when Grid goes off */
                        if (m[5] != NULL) DoMethod(m[5], MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)d, 4, MUIM_TheBar_SetAttr, 13UL, MUIV_TheBar_Attr_Disabled, FALSE);
                        f = box(FALSE, box(TRUE, m[0], m[1], m[2], NULL, NULL, NULL), box(TRUE, m[3], m[4], m[5], NULL, NULL, NULL), NULL, NULL, NULL, NULL); /* two rows: six in one passed 800 wide */
                    }
                    /* Two rows: the tree and the lists above, the bars and their buttons below. In one row with the bars the minimum widths
                     * summed past the window's 70% screen width, so the window opened at its minimum and the tree got its 60 pixel minimum
                     * (labels cut). On its own row the tree shares the bar row's width with the lists only. */
                    a = box(FALSE, box(TRUE, a, b, NULL, NULL, NULL, NULL), box(TRUE, c, d, e, f, NULL, NULL), NULL, NULL, NULL, NULL);
                    b = c = d = e = f = NULL;
                } else if (mode == 20) { /* the same URL at each error correction level (denser from L to H), then a version 40 symbol */
                    for (i = 0; i < (int)sizeof g_qr_long - 1; i++) {
                        g_qr_long[i] = (char)('A' + i % 26);
                    }
                    a = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG) "https://aminet.net/", UPA_Qrcode_ECC, 0UL, TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG) "https://aminet.net/", UPA_Qrcode_ECC, 1UL, TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG) "https://aminet.net/", UPA_Qrcode_ECC, 2UL, TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG) "https://aminet.net/", UPA_Qrcode_ECC, 3UL, TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Qrcode.mcc", UPA_Qrcode_Text, (ULONG)g_qr_long, TAG_DONE);
                    if (scr_w < 754) { /* the minimum width of all five in one row: the small ones go two by two */
                        a = box(FALSE, box(TRUE, a, b, NULL, NULL, NULL, NULL), box(TRUE, c, d, NULL, NULL, NULL, NULL), NULL, NULL, NULL, NULL);
                        b = c = d = NULL;
                    }
                    if (tier == DEMO_LOW) { /* higher than 256 lines either way, and a MUI 3.8 program's window must fit the screen */
                        a = MUI_NewObject((char*)MUIC_UP_Scrollgroup, MUIA_Group_Child, (ULONG)box(TRUE, a, b, c, d, e, NULL), TAG_DONE);
                        b = c = d = e = NULL;
                    }
                } else if (mode == 21) { /* BetterString options: try Amiga+z/Z/q/g/G/i/d/#/$ and Amiga+Tab (file name completion) in the fields */
                    a = MUI_NewObject((char*)"UP-Field.mcc", MUIA_BetterString_InactiveContents, (ULONG) "muted while empty", TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Field.mcc", MUIA_BetterString_StayActive, (ULONG)TRUE, MUIA_String_Contents, (ULONG) "stays active", TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Field.mcc", MUIA_BetterString_SelectOnActive, (ULONG)TRUE, MUIA_String_Contents, (ULONG) "selected on activation", TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Field.mcc", MUIA_BetterString_NoNotify, (ULONG)TRUE, MUIA_String_Contents, (ULONG) "no notify", TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Contents, (ULONG) "$1F 42 0x10 Mixed Case", TAG_DONE);
                    f = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Contents, (ULONG) "SYS:", TAG_DONE);
                    if (e != NULL) DoMethod(e, MUIM_BetterString_DoAction, (ULONG)MUIV_BetterString_DoAction_SelectAll);
                } else if (mode == 22) { /* height-for-width: resize the window narrower and the rows grow, wider and they shrink */
                    a = MUI_NewObject((char*)"UP-Flexgroup.mcc", UPA_Flexgroup_Spacing, 6UL, MUIA_Group_Child, (ULONG)label("Resize", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("the window", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)label("and these", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("labels", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)label("flow onto", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("as many rows", UPV_Text_Tone_Muted), MUIA_Group_Child, (ULONG)label("as the width", UPV_Text_Tone_Normal),
                                      MUIA_Group_Child, (ULONG)label("needs", UPV_Text_Tone_Muted), TAG_DONE);
                    b = label("the group below the flow moves with its height", UPV_Text_Tone_Muted);
                } else if (mode == 23) { /* TextEditor parity: UP-Textarea.mcc driven only by MUIA_TextEditor_* tags */
                    a = MUI_NewObject((char*)"UP-Textarea.mcc",
                                      MUIA_TextEditor_Contents, (ULONG) "\33cUP-TextEditor\n\33bBold\33n, \33iitalic\33n, \33uunderline\33n and \33p[2]pen 2\33n.\n\33[s:2]\n"
                                                                       "> A quoted line in the muted colour.\n\33jJustified text spreads its spaces over the width of the view while the line is not the last of its paragraph, as TextEditor does.\n"
                                                                       "Tab inserts a tab, Right Amiga + Tab moves on. Right Amiga + Z undoes, Right Amiga + Shift + Z redoes.",
                                      MUIA_TextEditor_WrapMode, (ULONG)MUIV_TextEditor_WrapMode_SoftWrap, MUIA_TextEditor_TabSize, 4UL, MUIA_TextEditor_UndoLevels, 100UL,
                                      MUIA_TextEditor_MultiColorQuoting, (ULONG)TRUE, MUIA_TextEditor_Keywords, (ULONG) "UP,TextEditor,Amiga", MUIA_TextEditor_AutoClip, (ULONG)TRUE,
                                      MUIA_TextEditor_Rows, 8UL, MUIA_TextEditor_Columns, 60UL, MUIA_TextEditor_InactiveContents, (ULONG) "Click to edit", TAG_DONE);
                    a = box(FALSE, a, label("Shift + arrows select; double click selects a word, triple click a line", UPV_Text_Tone_Muted), NULL, NULL, NULL,
                            NULL); /* stacked: a label beside the editor caps its row at the label height, so 8 rows became 2 */
                } else if (mode == 24) { /* String attrs: Secret, Integer + Accept digits right-aligned, MaxLen 8, Reject space, Format Center + AdvanceOnCR */
                    a = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Secret, (ULONG)TRUE, MUIA_String_Contents, (ULONG) "password", TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Integer, 1200UL, MUIA_String_Accept, (ULONG) "0123456789-", MUIA_String_Format,
                                      (ULONG)MUIV_String_Format_Right, TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_MaxLen, 9UL, MUIA_String_Contents, (ULONG) "max8char", TAG_DONE); /* MaxLen counts the NUL */
                    d = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Reject, (ULONG) " ", MUIA_String_Contents, (ULONG) "no_spaces_here", TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Field.mcc", MUIA_String_Format, (ULONG)MUIV_String_Format_Center, MUIA_String_AdvanceOnCR, (ULONG)TRUE,
                                      MUIA_String_Contents, (ULONG) "centred, Return moves on", TAG_DONE);
                    a = box(FALSE, a, b, c, d, e, label("Secret, digits only, 8 characters, no spaces, centred", UPV_Text_Tone_Muted)); /* stacked: full-width fields */
                    b = c = d = e = NULL;
                } else if (mode == 25) { /* List drag reorder: drag a row onto another row of the same list to move it there */
                    a = MUI_NewObject((char*)"UP-List.mcc", MUIA_List_SourceArray, (ULONG)g_nlist_rows, MUIA_List_DragSortable, (ULONG)TRUE, UPA_List_MaxRows, 4UL, TAG_DONE);
                    a = box(FALSE, label("Drag a row up or down to reorder", UPV_Text_Tone_Muted), a, NULL, NULL, NULL, NULL); /* stacked: a row beside a label caps the list at one row */
                } else if (mode == 49) { /* NList family: NListview around an NList, NBalance, NFloattext (GetEntry 0 printed once laid out) */
                    Object* nl = MUI_NewObject((char*)"UP-NList.mcc", MUIA_NList_SourceArray, (ULONG)g_nlist_rows, TAG_DONE);
                    a = nl != NULL ? MUI_NewObject((char*)"UP-NListview.mcc", MUIA_NListview_NList, (ULONG)nl, TAG_DONE) : NULL;
                    if (a != NULL) {
                        ULONG act = 0, n = 0;
                        DoMethod(a, MUIM_NList_InsertSingle, (ULONG) "Echo", (ULONG)MUIV_NList_Insert_Bottom);
                        SetAttrs(a, MUIA_NList_Active, 1UL, TAG_DONE);
                        GetAttr(MUIA_NList_Active, a, &act);
                        GetAttr(MUIA_NList_Entries, a, &n);
                        printf("[NLISTVIEW] entries %ld active %ld\n", (long)n, (long)act);
                    } else {
                        if (nl != NULL) MUI_DisposeObject(nl);
                        a = label("UP-NListview: NListview.mcc missing", UPV_Text_Tone_Muted);
                    }
                    b = MUI_NewObject((char*)"UP-NBalance.mcc", TAG_DONE);
                    c = g_case_ft = MUI_NewObject((char*)"UP-NFloattext.mcc", MUIA_NFloattext_Text,
                                                  (ULONG) "First line of the floattext.\nSecond line wraps when the window is narrow enough to need it.\nThird line.", TAG_DONE);
                    printf("[NLIST49] nbalance %s nfloattext %s\n", b != NULL ? "ok" : "missing", c != NULL ? "ok" : "missing");
                } else if (mode == 50) { /* NListtree: two columns (name, kind) with a title row; Demos closed then opened, a leaf active */
                    g_tree_disp.h_Entry = (__typeof__(g_tree_disp.h_Entry))(void (*)(void))HookEntry;
                    g_tree_disp.h_SubEntry = (__typeof__(g_tree_disp.h_SubEntry))(void (*)(void))demo_tree_cell;
                    g_tree_note.h_Entry = (__typeof__(g_tree_note.h_Entry))(void (*)(void))HookEntry;
                    g_tree_note.h_SubEntry = (__typeof__(g_tree_note.h_SubEntry))(void (*)(void))demo_tree_note;
                    a = MUI_NewObject((char*)"UP-NListtree.mcc", MUIA_NListtree_Format, (ULONG) ",", MUIA_NListtree_DisplayHook, (ULONG)&g_tree_disp,
                                      MUIA_NListtree_Title, (ULONG)TRUE, TAG_DONE);
                    if (a != NULL) {
                        APTR folder = (APTR)DoMethod(a, MUIM_NListtree_Insert, (ULONG) "Demos", 0UL, (ULONG)MUIV_Listtree_Insert_ListNode_Root,
                                                     (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, (ULONG)(TNF_LIST | TNF_OPEN));
                        APTR leaf = (APTR)DoMethod(a, MUIM_NListtree_Insert, (ULONG) "Intro", 0UL, (ULONG)folder, (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, 0UL);
                        g_nlt_trackmo = (APTR)DoMethod(a, MUIM_NListtree_Insert, (ULONG) "Trackmo", 0UL, (ULONG)folder, (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, 0UL);
                        DoMethod(a, MUIM_NListtree_Insert, (ULONG) "Readme", 0UL, (ULONG)MUIV_Listtree_Insert_ListNode_Root, (ULONG)MUIV_Listtree_Insert_PrevNode_Tail, 0UL);
                        g_nl_note.h_Entry = (__typeof__(g_nl_note.h_Entry))(void (*)(void))HookEntry;
                        g_nl_note.h_SubEntry = (__typeof__(g_nl_note.h_SubEntry))(void (*)(void))demo_nl_note;
                        DoMethod(a, MUIM_Notify, MUIA_NListtree_SelectChange, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_nl_note, 2UL, MUIV_TriggerValue);
                        g_case_nltree = a;
                        DoMethod(a, MUIM_Notify, MUIA_NListtree_Active, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_tree_note, 0UL, MUIV_TriggerValue);
                        DoMethod(a, MUIM_Notify, MUIA_NListtree_DoubleClick, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_tree_note, 1UL, MUIV_TriggerValue);
                        DoMethod(a, MUIM_NListtree_Close, 0UL, (ULONG)folder, 0UL);
                        printf("[NLTREE] close Demos open %d\n", folder != NULL && (((struct MUIS_Listtree_TreeNode*)folder)->tn_Flags & TNF_OPEN) ? 1 : 0);
                        DoMethod(a, MUIM_NListtree_Open, 0UL, (ULONG)folder, 0UL);
                        printf("[NLTREE] open Demos open %d\n", folder != NULL && (((struct MUIS_Listtree_TreeNode*)folder)->tn_Flags & TNF_OPEN) ? 1 : 0);
                        SetAttrs(a, MUIA_NListtree_Active, (ULONG)leaf, TAG_DONE);
                    } else {
                        a = label("UP-NListtree: NListtree.mcc missing", UPV_Text_Tone_Muted);
                    }
                } else if (mode == 52) { /* Calendar, Clock, Colorring, Imagebrowser drop-ins; set and notify lines print */
                    ULONG v = 0;
                    g_gapb3_note.h_Entry = (__typeof__(g_gapb3_note.h_Entry))(void (*)(void))HookEntry;
                    g_gapb3_note.h_SubEntry = (__typeof__(g_gapb3_note.h_SubEntry))(void (*)(void))demo_gapb3_note;
                    a = MUI_NewObject((char*)"UP-Calendar.mcc", MUIA_Calendar_Year, 2026UL, MUIA_Calendar_Month, 12UL, MUIA_Calendar_MonthDay, 14UL, TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Clock.mcc", TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Colorring.mcc", TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Imagebrowser.mcc", TAG_DONE);
                    if (a != NULL) {
                        DoMethod(a, MUIM_Notify, MUIA_Calendar_MonthDay, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb3_note, 0UL, MUIV_TriggerValue);
                        SetAttrs(a, MUIA_Calendar_MonthDay, 15UL, TAG_DONE);
                        GetAttr(MUIA_Calendar_MonthDay0, a, &v);
                        printf("[CALENDAR] monthday0 %ld (expect 14)\n", (long)v);
                    }
                    if (b != NULL) {
                        DoMethod(b, MUIM_Notify, MUIA_Clock_Second, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb3_note, 1UL, MUIV_TriggerValue);
                        SetAttrs(b, MUIA_Clock_Hour, 23UL, MUIA_Clock_Minute, 59UL, TAG_DONE);
                        GetAttr(MUIA_Clock_Hour, b, &v);
                        printf("[CLOCK] hour %ld (expect 23)\n", (long)v);
                    }
                    if (c != NULL) {
                        DoMethod(c, MUIM_Notify, MUIA_Coloradjust_Red, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb3_note, 2UL, MUIV_TriggerValue);
                        SetAttrs(c, MUIA_Coloradjust_Red, 0x80808080UL, TAG_DONE);
                    }
                    if (d != NULL) {
                        DoMethod(d, MUIM_Notify, MUIA_Imagedisplay_Spec, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb3_note, 3UL, MUIV_TriggerValue);
                    }
                    printf("[GAPB3] calendar %s clock %s colorring %s imagebrowser %s\n", a != NULL ? "ok" : "missing", b != NULL ? "ok" : "missing",
                           c != NULL ? "ok" : "missing", d != NULL ? "ok" : "missing");
                } else if (mode == 54) { /* Backgroundadjust, Frimagedisplay, Popfrimage, Imagespace, Screenspace drop-ins; set and notify lines print */
                    ULONG v = 0;
                    g_gapb5_note.h_Entry = (__typeof__(g_gapb5_note.h_Entry))(void (*)(void))HookEntry;
                    g_gapb5_note.h_SubEntry = (__typeof__(g_gapb5_note.h_SubEntry))(void (*)(void))demo_gapb5_note;
                    a = MUI_NewObject((char*)"UP-Backgroundadjust.mcc", TAG_DONE);
                    b = MUI_NewObject((char*)"UP-Frimagedisplay.mcc", MUIA_Framedisplay_Spec, (ULONG) "000000", MUIA_Imagedisplay_Spec, (ULONG) "0:128", TAG_DONE);
                    c = MUI_NewObject((char*)"UP-Popfrimage.mcc", TAG_DONE);
                    d = MUI_NewObject((char*)"UP-Imagespace.mcc", TAG_DONE);
                    e = MUI_NewObject((char*)"UP-Screenspace.mcc", TAG_DONE);
                    if (a != NULL) {
                        DoMethod(a, MUIM_Notify, MUIA_Imagedisplay_Spec, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb5_note, 0UL, MUIV_TriggerValue);
                        SetAttrs(a, MUIA_Imagedisplay_Spec, (ULONG) "0:128", TAG_DONE);
                        GetAttr(MUIA_Imagedisplay_Spec, a, &v);
                        printf("[BACKGROUNDADJUST] get %s (expect 0:128)\n", v != 0 ? (const char*)v : "(none)");
                    }
                    if (b != NULL) {
                        DoMethod(b, MUIM_Notify, MUIA_Framedisplay_Spec, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb5_note, 1UL, MUIV_TriggerValue);
                        SetAttrs(b, MUIA_Framedisplay_Spec, (ULONG) "300000", TAG_DONE);
                        v = 0;
                        GetAttr(MUIA_Imagedisplay_Spec, b, &v);
                        printf("[FRIMAGEDISPLAY] image %s (expect 0:128)\n", v != 0 ? (const char*)v : "(none)");
                    }
                    if (c != NULL) {
                        DoMethod(c, MUIM_Notify, MUIA_Framedisplay_Spec, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb5_note, 2UL, MUIV_TriggerValue);
                        DoMethod(c, MUIM_Notify, MUIA_Imagedisplay_Spec, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb5_note, 3UL, MUIV_TriggerValue);
                        SetAttrs(c, MUIA_Imagedisplay_Spec, (ULONG) "2:00000000,00000000,00000000", TAG_DONE);
                    }
                    if (d != NULL) printf("[IMAGESPACE] ok\n");
                    if (e != NULL) printf("[SCREENSPACE] ok\n");
                    printf("[GAPB5] backgroundadjust %s frimagedisplay %s popfrimage %s imagespace %s screenspace %s\n", a != NULL ? "ok" : "missing",
                           b != NULL ? "ok" : "missing", c != NULL ? "ok" : "missing", d != NULL ? "ok" : "missing", e != NULL ? "ok" : "missing");
                } else if (mode == 55) { /* Pubscreen family and Screenmodepanel; set and notify lines print */
                    Object* ps;
                    STRPTR s = NULL;
                    ULONG v = 0;
                    g_gapb4_note.h_Entry = (__typeof__(g_gapb4_note.h_Entry))(void (*)(void))HookEntry;
                    g_gapb4_note.h_SubEntry = (__typeof__(g_gapb4_note.h_SubEntry))(void (*)(void))demo_gapb4_note;
                    ps = MUI_NewObject((char*)MUIC_UP_Pubscreen, UPA_Pubscreen_Name, (ULONG) "Workbench", TAG_DONE);
                    a = MUI_NewObject((char*)MUIC_UP_Pubscreenadjust, UPA_Pubscreen_Name, (ULONG) "DEMO", TAG_DONE);
                    b = MUI_NewObject((char*)MUIC_UP_Pubscreenlist, TAG_DONE);
                    c = MUI_NewObject((char*)MUIC_UP_Pubscreenpanel, TAG_DONE);
                    d = MUI_NewObject((char*)MUIC_UP_Screenmodepanel, TAG_DONE);
                    if (ps != NULL) {
                        DoMethod(ps, MUIM_Notify, UPA_Pubscreen_ModeID, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb4_note, 0UL, MUIV_TriggerValue);
                        SetAttrs(ps, UPA_Pubscreen_ModeID, 0x8000UL, TAG_DONE);
                        GetAttr(UPA_Pubscreen_Open, ps, &v);
                        printf("[PUBSCREEN] Workbench open %ld (expect 1)\n", (long)v);
                        MUI_DisposeObject(ps);
                    }
                    if (a != NULL) {
                        DoMethod(a, MUIM_Notify, UPA_Pubscreen_Title, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb4_note, 1UL, MUIV_TriggerValue);
                        SetAttrs(a, UPA_Pubscreen_Title, (ULONG) "Demo Screen", TAG_DONE);
                        GetAttr(UPA_Pubscreen_Name, a, (ULONG*)&s);
                        printf("[PUBSCREENADJUST] name %s (expect DEMO)\n", s != NULL ? (const char*)s : "(none)");
                    }
                    if (b != NULL) {
                        DoMethod(b, MUIM_Notify, MUIA_List_Active, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb4_note, 2UL, MUIV_TriggerValue);
                        SetAttrs(b, MUIA_List_Active, 0UL, TAG_DONE);
                        s = NULL;
                        GetAttr(MUIA_Pubscreenlist_Selection, b, (ULONG*)&s);
                        GetAttr(MUIA_List_Entries, b, &v);
                        printf("[PUBSCREENLIST] entries %ld selection %s\n", (long)v, s != NULL ? (const char*)s : "(none)");
                    }
                    if (c != NULL) {
                        DoMethod(c, MUIM_Notify, MUIA_Pubscreenlist_Selection, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb4_note, 3UL, MUIV_TriggerValue);
                    }
                    if (d != NULL) {
                        DoMethod(d, MUIM_Notify, UPA_Scrmodelist_ModeID, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_gapb4_note, 4UL, MUIV_TriggerValue);
                    }
                    printf("[GAPB4] pubscreen %s adjust %s list %s panel %s screenmodepanel %s\n", ps != NULL ? "ok" : "missing", a != NULL ? "ok" : "missing",
                           b != NULL ? "ok" : "missing", c != NULL ? "ok" : "missing", d != NULL ? "ok" : "missing");
                } else if (mode == 51) { /* Aboutbox: a second window, opened once the application runs */
                    g_case_about = MUI_NewObject((char*)"UP-Aboutbox.mcc", MUIA_Aboutbox_Credits, (ULONG) "line1\nline2", MUIA_Aboutbox_Build, (ULONG) "7accc7f", TAG_DONE);
                    a = label(g_case_about != NULL ? "UP-Aboutbox: the about window opens beside this one" : "UP-Aboutbox: Aboutbox.mcc missing", UPV_Text_Tone_Normal);
                } else if (mode == 53) { /* GAPB2: Popmenu, Menudisplay, a Menubar holding a UP-Menu, Aboutpage; each menu's Chosen notify prints */
                    static const char* const cls[3] = {"UP-Popmenu.mcc", "UP-Menudisplay.mcc", "UP-Menu.mcc"};
                    static const char* const titles[3] = {"Popmenu", "Menudisplay", "Menubar menu"};
                    g_menu_note.h_Entry = (__typeof__(g_menu_note.h_Entry))(void (*)(void))HookEntry;
                    g_menu_note.h_SubEntry = (__typeof__(g_menu_note.h_SubEntry))(void (*)(void))demo_menu_note;
                    for (i = 0; i < 3; i++) {
                        g_case_menus[i] = MUI_NewObject((char*)cls[i], UPA_Menu_Title, (ULONG)titles[i], UPA_Menu_Items, (ULONG)g_menu_items, TAG_DONE);
                        if (g_case_menus[i] != NULL) {
                            DoMethod(g_case_menus[i], MUIM_Notify, UPA_Menu_Chosen, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_menu_note, (ULONG)i,
                                     MUIV_TriggerValue);
                        }
                    }
                    a = g_case_menus[0] != NULL ? g_case_menus[0] : label("UP-Popmenu: Popmenu.mcc missing", UPV_Text_Tone_Muted);
                    b = g_case_menus[1] != NULL ? g_case_menus[1] : label("UP-Menudisplay: Menudisplay.mcc missing", UPV_Text_Tone_Muted);
                    c = g_case_menus[2] != NULL ? MUI_NewObject((char*)"UP-Menubar.mcc", MUIA_Family_Child, (ULONG)g_case_menus[2], TAG_DONE) : NULL;
                    if (c == NULL) {
                        MUI_DisposeObject(g_case_menus[2]);
                        g_case_menus[2] = NULL;
                        c = label("UP-Menubar: Menubar.mcc missing", UPV_Text_Tone_Muted);
                    }
                    d = g_case_aboutpage = MUI_NewObject((char*)"UP-Aboutpage.mcc", MUIA_Aboutbox_Credits, (ULONG) "page line1\npage line2", TAG_DONE);
                    printf("[CASE53] popmenu %s menudisplay %s menubar %s aboutpage %s\n", g_case_menus[0] != NULL ? "ok" : "missing",
                           g_case_menus[1] != NULL ? "ok" : "missing", g_case_menus[2] != NULL ? "ok" : "missing", d != NULL ? "ok" : "missing");
                } else if (mode == 61) { /* Textinput, Textinputscroll, Argstring, HotkeyString, Calltips: contents notify, the tip opens over the first */
                    g_ti_note.h_Entry = (__typeof__(g_ti_note.h_Entry))(void (*)(void))HookEntry;
                    g_ti_note.h_SubEntry = (__typeof__(g_ti_note.h_SubEntry))(void (*)(void))demo_ti_note;
                    g_case_ti = MUI_NewObject((char*)"UP-Textinput.mcc", MUIA_Textinput_Contents, (ULONG) "one", MUIA_Textinput_MaxLen, 40UL, TAG_DONE);
                    g_case_tis = MUI_NewObject((char*)"UP-Textinputscroll.mcc", MUIA_Textinput_Contents, (ULONG) "line1\nline2", TAG_DONE);
                    g_case_arg = MUI_NewObject((char*)"UP-Argstring.mcc", MUIA_String_Contents, (ULONG) "ram:", TAG_DONE);
                    g_case_ct = MUI_NewObject((char*)"UP-Calltips.mcc", MUIA_Calltips_Source, (ULONG)g_case_ti, MUIA_Calltips_MarginTop, 4L,
                                              MUIA_Window_RootObject, (ULONG)label("calltip", UPV_Text_Tone_Normal), TAG_DONE);
                    a = g_case_ti != NULL ? g_case_ti : label("UP-Textinput: Textinput.mcc missing", UPV_Text_Tone_Muted);
                    b = g_case_tis != NULL ? g_case_tis : label("UP-Textinputscroll: Textinputscroll.mcc missing", UPV_Text_Tone_Muted);
                    c = g_case_arg != NULL ? g_case_arg : label("UP-Argstring: Argstring.mcc missing", UPV_Text_Tone_Muted);
                    d = MUI_NewObject((char*)"UP-HotkeyString.mcc", MUIA_String_Contents, (ULONG) "control f1", TAG_DONE);
                    if (g_case_ti != NULL) {
                        DoMethod(g_case_ti, MUIM_Notify, MUIA_Textinput_Contents, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_ti_note, 0UL, MUIV_TriggerValue);
                    }
                    if (g_case_tis != NULL) {
                        DoMethod(g_case_tis, MUIM_Notify, MUIA_Textinput_Contents, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_ti_note, 1UL, MUIV_TriggerValue);
                    }
                    if (g_case_arg != NULL) {
                        DoMethod(g_case_arg, MUIM_Notify, MUIA_String_Contents, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_ti_note, 2UL, MUIV_TriggerValue);
                    }
                } else if (mode == 62) { /* GAPB6: Rootgrp, Winborder, Slave, Audiomixer, Audiocontrols, Applist, Cclist */
                    static const char* const g6_class[7] = {MUIC_UP_Rootgrp, MUIC_UP_Winborder, MUIC_UP_Slave, MUIC_UP_Audiomixer, MUIC_UP_Audiocontrols, MUIC_UP_Applist, MUIC_UP_Cclist};
                    g_g6_note.h_Entry = (__typeof__(g_g6_note.h_Entry))(void (*)(void))HookEntry;
                    g_g6_note.h_SubEntry = (__typeof__(g_g6_note.h_SubEntry))(void (*)(void))demo_g6_note;
                    for (i = 0; i < 7; i++) {
                        g_case_g6[i] = i < 3 ? MUI_NewObject((char*)g6_class[i], MUIA_Group_Child, (ULONG)label(g_case_g6_tag[i], UPV_Text_Tone_Normal), TAG_DONE)
                                     : MUI_NewObject((char*)g6_class[i], TAG_DONE);
                        printf("[%s] created %s\n", g_case_g6_tag[i], g_case_g6[i] != NULL ? "ok" : "missing");
                    }
                    if (g_case_g6[3] != NULL) {
                        DoMethod(g_case_g6[3], MUIM_Notify, UPA_Audiomixer_Volume, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_g6_note, 3UL, MUIV_TriggerValue);
                    }
                    if (g_case_g6[4] != NULL) {
                        DoMethod(g_case_g6[4], MUIM_Notify, UPA_Audiocontrols_Command, MUIV_EveryTime, MUIV_Notify_Self, 4, MUIM_CallHook, (ULONG)&g_g6_note, 4UL, MUIV_TriggerValue);
                    }
                    a = box(TRUE, g_case_g6[0], g_case_g6[1], g_case_g6[2], NULL, NULL, NULL);
                    b = g_case_g6[3], c = g_case_g6[4], d = g_case_g6[5], e = g_case_g6[6];
                } else if (mode == 63) { /* mouse wheel: a text and an editor with more lines than they show, in a scroll group higher than the window */
                    static char lines[40 * 12];
                    int k;
                    for (k = 0; k < 40; k++) {
                        snprintf(lines + strlen(lines), sizeof lines - strlen(lines), k < 39 ? "Line %d\n" : "Line %d", k + 1);
                    }
                    a = MUI_NewObject((char*)MUIC_Group, MUIA_FixHeight, 80UL, MUIA_Group_Child,
                                      (ULONG)MUI_NewObject((char*)"UP-Floattext.mcc", MUIA_Floattext_Text, (ULONG)lines, TAG_DONE), TAG_DONE);
                    b = MUI_NewObject((char*)MUIC_Group, MUIA_FixHeight, 80UL, MUIA_Group_Child,
                                      (ULONG)MUI_NewObject((char*)"UP-Textarea.mcc", UPA_TextArea_Text, (ULONG)lines, TAG_DONE), TAG_DONE);
                    d = MUI_NewObject((char*)MUIC_UP_Scrollgroup, MUIA_Group_Child,
                                      (ULONG)box(FALSE, label("Inner top", UPV_Text_Tone_Normal), MUI_NewObject((char*)MUIC_Rectangle, MUIA_FixHeight, 200UL, TAG_DONE), label("Inner end", UPV_Text_Tone_Normal), NULL, NULL, NULL), TAG_DONE);
                    d = MUI_NewObject((char*)MUIC_Group, MUIA_FixHeight, 80UL, MUIA_Group_Child, (ULONG)d, TAG_DONE);
                    c = box(FALSE, d, MUI_NewObject((char*)MUIC_Rectangle, MUIA_FixHeight, 600UL, TAG_DONE), NULL, NULL, NULL, NULL);
                    a = MUI_NewObject((char*)MUIC_UP_Scrollgroup, MUIA_Group_Child,
                                      (ULONG)box(FALSE, label("Floattext", UPV_Text_Tone_Muted), a, label("Textarea", UPV_Text_Tone_Muted), b, c, label("End", UPV_Text_Tone_Muted)), TAG_DONE);
                    b = c = d = NULL;
                } else if (mode == 18) { /* gap B6: this window and the application are UP-Window.mcc and UP-Application.mcc */
                    a = label("UP-Window + UP-Application: themed window background", UPV_Text_Tone_Normal);
                } else {
                    a = label("Right mouse button: menu bar", UPV_Text_Tone_Normal);
                    b = obj[40];
                }
                if (argc > 3 && atoi(argv[3]) > 0 && atoi(argv[3]) < CLASS_COUNT) { /* CASE <n> <index>: that one class alone (bisect) */
                    a = obj[atoi(argv[3])];
                    b = c = d = e = f = NULL;
                }
                /* the title row goes inside the Panel like the tiers: the Popup root below has no pad, so outside it the heading sat at x=0 */
                root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Panel, MUIA_Group_Child, (ULONG)title_row(&quit_btn),
                                     MUIA_Group_Child, (ULONG)label("UP-Demo case", UPV_Text_Tone_Heading),
                                     MUIA_Group_Child, (ULONG)box(TRUE, a, b, c, d, e, f), TAG_DONE);
                for (i = 0; i < CLASS_COUNT; i++) { /* the app disposes only its tree: the samples left out go now, or their classes stay open */
                    if (obj[i] != a && obj[i] != b && obj[i] != c && obj[i] != d && obj[i] != e && obj[i] != f) {
                        demo_drop(obj, i);
                    }
                }
            } else if (tier == DEMO_FULL) {
                Object* more = card("More controls", box(TRUE, obj[11], obj[12], NULL, NULL, NULL, NULL), box(TRUE, obj[13], obj[14], obj[20], NULL, NULL, NULL),
                                    box(TRUE, obj[15], obj[16], obj[17], obj[18], obj[19], NULL), box(FALSE, box(TRUE, obj[21], obj[22], obj[23], obj[24], NULL, NULL), box(TRUE, obj[25], obj[26], obj[27], NULL, NULL, NULL), NULL, NULL, NULL, NULL));
                Object* left = card("Library", box(FALSE, obj[3], tab_pages(obj[3]), NULL, NULL, NULL, NULL), label("128 songs in your library", UPV_Text_Tone_Muted), obj[2], obj[10]);
                root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Panel, MUIA_Group_Child, (ULONG)title_row(&quit_btn),
                                     MUIA_Group_Child, (ULONG)obj[1], MUIA_Group_Child, (ULONG)ctl,
                                     MUIA_Group_Child, (ULONG)box(TRUE, left, obj[4], pbk, NULL, NULL, NULL),
                                     MUIA_Group_Child, (ULONG)more, TAG_DONE);
            } else if (tier == DEMO_HIGH || tier == DEMO_NARROW) { /* no welcome line, no Surface panel; controls and playback side by side over a three-row library.
                      * Narrow: the three cards on top of each other in a scroll group. Side by side they need 738 with a font 10 wide (real MUI 5) */
                Object* lib = card("Library", obj[3], obj[10], NULL, NULL);
                for (i = 11; i < CLASS_COUNT; i++) {
                    demo_drop(obj, i);
                }
                demo_drop(obj, 1);
                demo_drop(obj, 2);
                if (tier == DEMO_NARROW) {
                    demo_drop(obj, 4); /* no two cards side by side to balance */
                    root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Panel, MUIA_Group_Child, (ULONG)title_row(&quit_btn),
                                         MUIA_Group_Child,
                                         (ULONG)MUI_NewObject((char*)MUIC_UP_Scrollgroup, MUIA_Group_Child,
                                                              (ULONG)box(FALSE, ctl, lib, pbk, NULL, NULL, NULL), TAG_DONE),
                                         TAG_DONE);
                } else {
                    root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Panel, MUIA_Group_Child, (ULONG)title_row(&quit_btn),
                                         MUIA_Group_Child, (ULONG)box(TRUE, ctl, obj[4], pbk, NULL, NULL, NULL), MUIA_Group_Child, (ULONG)lib, TAG_DONE);
                }
            } else { /* 256 lines: title row, controls and playback side by side, the tabs with a page each; no list, Surface panel or
                      * welcome line. The borderless window has no title bar, so the title row fits where the bar used to be. */
                for (i = 11; i < CLASS_COUNT; i++) {
                    demo_drop(obj, i);
                }
                demo_drop(obj, 1);
                demo_drop(obj, 2);
                demo_drop(obj, 9);
                demo_drop(obj, 10);
                /* The card row keeps its minimum height (VertWeight 0), which is the Controls content; Playback is shorter and sits at the
                 * top at its own height (the spacer under it is outside the card), so neither card has empty space inside. The tabs card
                 * ends in a spacer and takes the rest of the screen. */
                root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Panel, MUIA_Group_Child, (ULONG)title_row(&quit_btn),
                                     MUIA_Group_Child,
                                     (ULONG)MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, (ULONG)TRUE, MUIA_FillArea, (ULONG)FALSE, MUIA_VertWeight, 0UL,
                                                          MUIA_Group_Child, (ULONG)ctl, MUIA_Group_Child, (ULONG)obj[4],
                                                          MUIA_Group_Child, (ULONG)box(FALSE, pbk, spacer(), NULL, NULL, NULL, NULL), TAG_DONE),
                                     MUIA_Group_Child,
                                     (ULONG)MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Raised, MUIA_Group_Child,
                                                          (ULONG)box(FALSE, obj[3], tab_pages(obj[3]), spacer(), NULL, NULL, NULL), TAG_DONE),
                                     TAG_DONE);
            }
        }
        if (root != NULL) {
            content = root; /* every root above starts with the title row: the borderless window has no close gadget */
            /* borderless like the other UP apps (UpRough ui_amiga.c shell window): an UP-Panel Popup root, no Intuition gadgets; it resizes from its grip */
            root = MUI_NewObject((char*)"UP-Panel.mcc", UPA_Panel_Role, (ULONG)UPV_Panel_Role_Surface, UPA_Panel_Popup, (ULONG)TRUE, UPA_Panel_SizeGrip, (ULONG)TRUE,
                                 MUIA_Group_Child, (ULONG)content, TAG_DONE);
        }
        /* no MUIA_Window_Title: MUI 5 gives a titled borderless window a title bar, leaves it out of the window height and then draws no content */
        win = root == NULL ? NULL
                           : MUI_NewObject((char*)(mode == 18 ? "UP-Window.mcc" : MUIC_Window), MUIA_Window_ID, 0x55504431, MUIA_Window_Borderless, (ULONG)TRUE,
                                           MUIA_Window_DragBar, (ULONG)FALSE, MUIA_Window_CloseGadget, (ULONG)FALSE, MUIA_Window_SizeGadget, (ULONG)FALSE,
                                           MUIA_Window_DepthGadget, (ULONG)FALSE, MUIA_Window_Width, (ULONG)(mode == 0 && tier == DEMO_NARROW ? MUIV_Window_Width_Screen(80) : MUIV_Window_Width_Screen(70)),
                                           /* not the whole screen: a borderless window that covered Workbench looked like a screen of its own */
                                           MUIA_Window_Height, (ULONG)MUIV_Window_Height_Screen(80), MUIA_Window_LeftEdge, (ULONG)MUIV_Window_LeftEdge_Centered,
                                           MUIA_Window_TopEdge, (ULONG)MUIV_Window_TopEdge_Centered,
                                           MUIA_Window_RootObject, (ULONG)root, TAG_DONE);
        if (win != NULL) {
            app = MUI_NewObject((char*)(mode == 18 ? "UP-Application.mcc" : MUIC_Application), MUIA_Application_Title, (ULONG) "UP-Demo", MUIA_Application_Version, (ULONG) "$VER: UP-Demo 1.0 (14.12.2026)", /* CASE 51 About reads these */
                                MUIA_Application_Copyright, (ULONG) "(c) 2026 Johan Samuelsson", MUIA_Application_Author, (ULONG) "Up Rough",
                                MUIA_Application_Description, (ULONG) "UP-MCC class demo", MUIA_Application_Base,
                                (ULONG) "UPDEMO", MUIA_Application_Window, (ULONG)win, TAG_DONE);
        }
        if (app == NULL) {
            printf("[ERROR] window or application could not be created\n");
            demo_requester("The window could not be created.\nFree some memory and check that the MUI classes in MUI:Libs/mui are installed, then start again.");
            ok = 0;
            if (win != NULL) {
                MUI_DisposeObject(win);
            } else if (root != NULL) {
                MUI_DisposeObject(root);
            }
        } else {
            DoMethod(win, MUIM_Notify, MUIA_Window_CloseRequest, TRUE, (ULONG)app, 2UL, MUIM_Application_ReturnID,
                     (ULONG)MUIV_Application_ReturnID_Quit);
            /* no close gadget on a borderless window: the close button quits, Esc too (the UP-Panel grip root sends the close request;
             * Ctrl-C still does from a shell) */
            if (quit_btn != NULL) {
                DoMethod(quit_btn, MUIM_Notify, MUIA_Pressed, FALSE, (ULONG)app, 2UL, MUIM_Application_ReturnID, (ULONG)MUIV_Application_ReturnID_Quit);
            }
            SetAttrs(win, MUIA_Window_Open, TRUE, TAG_DONE);
            GetAttr(MUIA_Window_Open, win, &is_open);
            if (g_case_tree != NULL && is_open) { /* CASE 19: the laid-out tree width (60 = its minimum, labels cut) */
                ULONG tw = 0, ww = 0;
                GetAttr(MUIA_Width, g_case_tree, &tw);
                GetAttr(MUIA_Window_Width, win, &ww);
                printf("[LTREE] width %lu window %lu\n", (unsigned long)tw, (unsigned long)ww);
                fflush(stdout); /* the rig check reads it from a redirected file while the demo runs */
            }
            if (is_open) { /* CASE 19 and 50: TestPos needs laid-out rows; SelectChange fires from code, TitleClick needs a click on the title */
                if (g_case_tree != NULL) demo_testpos(g_case_tree, 1);
                if (g_case_nl2 != NULL) {
                    demo_testpos(g_case_nl2, 0);
                    SetAttrs(g_case_nl2, MUIA_NList_Active, 3UL, TAG_DONE); /* expect [SELCHG] NList active 3 */
                }
                if (g_case_nltree != NULL) {
                    demo_testpos(g_case_nltree, 2);
                    DoMethod(g_case_nltree, MUIM_NListtree_Select, (ULONG)MUIV_NListtree_Select_Active, (ULONG)MUIV_NListtree_Select_On, 0UL, 0UL);
                    DoMethod(g_case_nltree, MUIM_NListtree_Select, (ULONG)g_nlt_trackmo, (ULONG)MUIV_NListtree_Select_On, 0UL, 0UL); /* expect Intro Trackmo */
                }
            }
            if (g_case_ft != NULL && is_open) { /* CASE 49: wrapped lines exist once laid out */
                APTR line = NULL;
                DoMethod(g_case_ft, MUIM_NFloattext_GetEntry, 0UL, (ULONG)&line);
                printf("[NFLOAT] entry 0 \"%s\"\n", line != NULL ? (const char*)line : "(null)");
            }
            if (g_case_about != NULL) { /* CASE 51 */
                ULONG ab = 0;
                DoMethod(app, OM_ADDMEMBER, (ULONG)g_case_about);
                SetAttrs(g_case_about, MUIA_Window_Open, TRUE, TAG_DONE);
                GetAttr(MUIA_Window_Open, g_case_about, &ab);
                printf("[ABOUT] open %ld\n", (long)ab);
            }
            if (mode == 53 && is_open) { /* CASE 53: a pick per menu, as the popup list sets it */
                for (i = 0; i < 3; i++) {
                    if (g_case_menus[i] != NULL) {
                        SetAttrs(g_case_menus[i], UPA_Menu_Chosen, (ULONG)(i == 2 ? 3 : i), TAG_DONE); /* item 2 is a separator, which chooses nothing */
                    }
                }
                printf("[ABOUTPAGE] shown %d\n", g_case_aboutpage != NULL && _win(g_case_aboutpage) != NULL ? 1 : 0);
            }
            if (mode == 62 && is_open) { /* CASE 62: each set echoes through the notify hook; the lists print their counts */
                ULONG n = 0;
                APTR first = NULL;
                for (i = 0; i < 3; i++) {
                    printf("[%s] shown %d\n", g_case_g6_tag[i], g_case_g6[i] != NULL && _win(g_case_g6[i]) != NULL ? 1 : 0);
                }
                if (g_case_g6[3] != NULL) {
                    SetAttrs(g_case_g6[3], UPA_Audiomixer_Volume, (1UL << 16) | 40UL, TAG_DONE);
                }
                if (g_case_g6[4] != NULL) {
                    SetAttrs(g_case_g6[4], UPA_Audiocontrols_Command, (ULONG)UPV_Audiocontrols_Stop, TAG_DONE);
                }
                for (i = 5; i < 7; i++) {
                    if (g_case_g6[i] != NULL) {
                        n = 0, first = NULL;
                        GetAttr(MUIA_List_Entries, g_case_g6[i], &n);
                        DoMethod(g_case_g6[i], MUIM_List_GetEntry, 0L, (ULONG)&first);
                        printf("[%s] entries %ld first %s\n", g_case_g6_tag[i], (long)n, first != NULL ? (const char*)first : "-");
                    }
                }
                fflush(stdout);
            }
            if (g_case_ti != NULL || g_case_tis != NULL || g_case_arg != NULL) { /* CASE 61: each set echoes through the notify hook */
                if (g_case_ti != NULL) {
                    ULONG ml = 0, ch = 0;
                    SetAttrs(g_case_ti, MUIA_Textinput_Contents, (ULONG) "two", TAG_DONE);
                    DoMethod(g_case_ti, MUIM_Textinput_AppendText, (ULONG) "!xyz", 1L);
                    GetAttr(MUIA_Textinput_MaxLen, g_case_ti, &ml);
                    GetAttr(MUIA_Textinput_Changed, g_case_ti, &ch);
                    printf("[TEXTINPUT] maxlen %ld changed %ld\n", (long)ml, (long)ch);
                }
                if (g_case_tis != NULL) {
                    DoMethod(g_case_tis, MUIM_Textinput_AppendText, (ULONG) "\nline3", -1L);
                }
                if (g_case_arg != NULL) {
                    SetAttrs(g_case_arg, MUIA_String_Contents, (ULONG) "sys:c", TAG_DONE);
                }
            }
            if (g_case_ct != NULL) { /* CASE 61 */
                ULONG op = 0;
                struct Window* w = NULL;
                DoMethod(app, OM_ADDMEMBER, (ULONG)g_case_ct);
                SetAttrs(g_case_ct, MUIA_Window_Open, TRUE, TAG_DONE);
                DoMethod(g_case_ct, MUIM_Calltips_SetRectangle, 10L, 20L, 110L, 40L);
                GetAttr(MUIA_Window_Open, g_case_ct, &op);
                GetAttr(MUIA_Window_Window, g_case_ct, (ULONG*)&w);
                printf("[CALLTIPS] open %ld at %ld,%ld\n", (long)op, w != NULL ? (long)w->LeftEdge : -1L, w != NULL ? (long)w->TopEdge : -1L);
                DoMethod(g_case_ct, MUIM_Calltips_ParentHide);
                GetAttr(MUIA_Window_Open, g_case_ct, &op);
                printf("[CALLTIPS] after ParentHide open %ld\n", (long)op);
                DoMethod(g_case_ct, MUIM_Calltips_ParentShow);
                GetAttr(MUIA_Window_Open, g_case_ct, &op);
                printf("[CALLTIPS] after ParentShow open %ld\n", (long)op);
            }
            if (g_case_ti != NULL || g_case_ct != NULL) {
                fflush(stdout); /* CASE 61: the rig check reads the redirected file while the demo runs */
            }
            if (!is_open) {
                /* MUI leaves the root's AskMinMax result in place: a content minimum above the screen is the usual cause */
                printf("[ERROR] window did not open (content minimum %ld x %ld)\n", (long)_minwidth(root), (long)_minheight(root));
                demo_requester("The window did not open.\nUse a screen of at least 640x256 pixels (Screenmode preferences), free some memory, "
                               "and check that ttengine.library is in LIBS: and the MUI classes are in MUI:Libs/mui, then start again.");
                ok = 0;
            }
            if (is_open && (hold || auto_close)) { /* I685w: the rig census reads the widget boxes from here, in screen pixels */
                ULONG wptr = 0;
                GetAttr(MUIA_Window_Window, win, &wptr);
                Delay(50);
                if (wptr != 0) {
                    struct Window* w = (struct Window*)wptr;
                    for (i = 0; i < CLASS_COUNT; i++) {
                        ULONG l = 0, t = 0, ww = 0, hh = 0;
                        if (obj[i] == NULL) {
                            continue;
                        }
                        GetAttr(MUIA_LeftEdge, obj[i], &l);
                        GetAttr(MUIA_TopEdge, obj[i], &t);
                        GetAttr(MUIA_Width, obj[i], &ww);
                        GetAttr(MUIA_Height, obj[i], &hh);
                        printf("[RECT] %s %ld %ld %ld %ld\n", g_names[i], (long)(w->LeftEdge + l), (long)(w->TopEdge + t), (long)ww, (long)hh);
                    }
                    {
                        ULONG ch = 0, cw = 0;
                        GetAttr(MUIA_Width, content, &cw);
                        GetAttr(MUIA_Height, content, &ch);
                        printf("[SIZE] content %ld x %ld on a window of %ld x %ld\n", (long)cw, (long)ch, (long)w->Width, (long)w->Height);
                    }
                    {
                        struct Task* me = FindTask(NULL);
                        printf("[STACK] %lu bytes\n", (unsigned long)((char*)me->tc_SPUpper - (char*)me->tc_SPLower));
                    }
                    printf("[RECT] Window %ld %ld %ld %ld\n", (long)w->LeftEdge, (long)w->TopEdge, (long)w->Width, (long)w->Height);
                    fflush(stdout);
                }
            }
            while (!quit_now && (!auto_close || ticks < 30) && is_open) { /* until the close gadget; AUTO: about 3 s */
                ULONG id = DoMethod(app, MUIM_Application_NewInput, (ULONG)&sigs);
                if (id == (ULONG)MUIV_Application_ReturnID_Quit || (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) != 0) { /* close gadget or Ctrl-C from a script; the break is consumed so the exit flush does not abort */
                    break;
                }
                if (auto_close) {
                    Delay(5);
                    ticks++;
                } else if (sigs != 0) { /* MUI's documented loop: NewInput takes the signals Wait received, not its own mask again */
                    sigs = Wait(sigs | SIGBREAKF_CTRL_C);
                    if ((sigs & SIGBREAKF_CTRL_C) != 0) {
                        break;
                    }
                }
            }
            MUI_DisposeObject(app); /* the application owns window, group and the class objects */
        }
    } else {
        for (i = 0; i < CLASS_COUNT; i++) {
            if (obj[i] != NULL) {
                MUI_DisposeObject(obj[i]);
            }
        }
    }
    CloseLibrary(MUIMasterBase);
    return ok == CLASS_COUNT ? 0 : 20;
}

/* libnix read()/write() call __chkabort, which turns a pending Ctrl-C into exit(20) inside printf and skips the
 * dispose below (the classes leak). This empty one keeps Ctrl-C pending until the main loop ends the demo cleanly. */
void __chkabort(void) {
}

static int demo_main(int argc, char** argv) {
    int rc;
    IntuitionBase = (struct IntuitionBase*)OpenLibrary((CONST_STRPTR) "intuition.library", 36);
    if (IntuitionBase == NULL) {
        return 20;
    }
    rc = demo_body(argc, argv);
    CloseLibrary((struct Library*)IntuitionBase);
    IntuitionBase = NULL;
    return rc;
}

/* Run demo_main on a stack of DEMO_STACK_BYTES when the process stack is smaller (I1343). Same technique as
 * apps/common/amiga_start.c (StackSwap, both swaps in one asm block so no compiler code runs on the wrong stack);
 * repeated here because the demo is headers-only and must not link Selecta code. */
static struct StackSwapStruct g_sss;
static int g_argc, g_rc;
static char** g_argv;

static void run_body(void) {
    g_rc = demo_main(g_argc, g_argv);
}

static void __attribute__((noinline)) run_swapped(void) {
    __asm__ volatile("move.l %0,%%a0\n\t"
                     "move.l %1,%%a6\n\t"
                     "jsr -732(%%a6)\n\t"
                     "move.l %2,%%a1\n\t"
                     "jsr (%%a1)\n\t"
                     "move.l %0,%%a0\n\t"
                     "move.l %1,%%a6\n\t"
                     "jsr -732(%%a6)\n\t"
                     :
                     : "i"(&g_sss), "m"(SysBase), "i"(run_body)
                     : "d0", "d1", "a0", "a1", "a6", "cc", "memory");
}

int main(int argc, char** argv) {
    struct Task* me = FindTask(NULL);
    unsigned long have = (unsigned long)me->tc_SPUpper - (unsigned long)me->tc_SPLower;
    UBYTE* mem;

    if (have >= DEMO_STACK_BYTES) {
        return demo_main(argc, argv);
    }
    mem = (UBYTE*)AllocMem(DEMO_STACK_BYTES, MEMF_PUBLIC | MEMF_CLEAR);
    if (mem == NULL) {
        return demo_main(argc, argv);
    }
    g_argc = argc;
    g_argv = argv;
    g_sss.stk_Lower = mem;
    g_sss.stk_Upper = (ULONG)(mem + DEMO_STACK_BYTES);
    g_sss.stk_Pointer = (APTR)(mem + DEMO_STACK_BYTES);
    run_swapped();
    FreeMem(mem, DEMO_STACK_BYTES);
    return g_rc;
}
