/* UP-TextArea text core (pure, host tested in tests/te_core_test.c): the TextEditor.mcc behaviour that needs no window. A document
 * is the text plus one attribute word per byte, with delta undo and redo, search (plain and AmigaDOS pattern), the import hooks
 * (Plain, EMail, MIME, MIMEQuoted) and export hooks (Plain, EMail, NoStyle), cursor x/y <-> index, word / sentence / paragraph
 * navigation, block styling, bookmarks, keyword matching, the default keybinding table and the ARexx command set. Behaviour follows
 * the LGPL TextEditor.mcc sources (github.com/amiga-mui/texteditor) and MCC_TextEditor.doc; the code is our own. */
#ifndef TE_CORE_H
#define TE_CORE_H

/* attribute word per byte: bits 0-7 pen (0 = normal text), bold, italic, underline; RGB says the pen indexes the document's rgb[]
 * table (ESC P[RRGGBB] and RGBMode). The line bits (highlight, flow, separator) count on the first byte of a line only. */
#define TE_PEN_MASK 0xFFUL
#define TE_BOLD 0x100UL
#define TE_ITALIC 0x200UL
#define TE_UNDERLINE 0x400UL
#define TE_HIGHLIGHT 0x800UL
#define TE_FLOW_SHIFT 12
#define TE_FLOW_MASK (3UL << TE_FLOW_SHIFT)
#define TE_SEP_SHIFT 16 /* LNSF_* bits: Top 1, Middle 2, Bottom 4, StrikeThru 8, Thick 16 */
#define TE_SEP_MASK (0x1FUL << TE_SEP_SHIFT)
#define TE_RGB 0x200000UL
#define TE_STYLE_MASK (TE_PEN_MASK | TE_BOLD | TE_ITALIC | TE_UNDERLINE | TE_RGB)
#define TE_LINE_MASK (TE_HIGHLIGHT | TE_FLOW_MASK | TE_SEP_MASK)

/* MUIV_TextEditor_* values the core takes as they are */
#define TE_FLOW_LEFT 0
#define TE_FLOW_CENTER 1
#define TE_FLOW_RIGHT 2
#define TE_FLOW_JUSTIFIED 3
#define TE_IMPORT_PLAIN 0
#define TE_IMPORT_EMAIL 2
#define TE_IMPORT_MIME 3
#define TE_IMPORT_MIMEQUOTED 4
#define TE_EXPORT_PLAIN 0
#define TE_EXPORT_EMAIL 1
#define TE_EXPORT_NOSTYLE 2
#define TE_SEARCH_FROMTOP 1
#define TE_SEARCH_NEXT 2
#define TE_SEARCH_CASE 4
#define TE_SEARCH_PATTERN 8
#define TE_SEARCH_BACKWARDS 16
#define TE_SEARCH_MAX 120
#define TE_BLOCK_COLOR 1
#define TE_BLOCK_BOLD 2
#define TE_BLOCK_ITALIC 4
#define TE_BLOCK_UNDERLINE 8
#define TE_BLOCK_FLOW 16

typedef unsigned long te_attr;

typedef struct te_step { /* one splice: at pos, del bytes (saved) became ins bytes (saved) */
    int pos, ndel, nins, caret;
    char* del;
    char* ins;
    te_attr* dattr;
    te_attr* iattr;
} te_step;

typedef struct te_macro_ev {
    short action; /* a TE_KA_* action, or -1 for the typed character c */
    unsigned char c;
} te_macro_ev;
#define TE_MACRO_MAX 256

typedef struct te_doc {
    char* text;    /* cap bytes, NUL terminated */
    te_attr* attr; /* cap entries; attr[len] carries the line bits of an empty last line */
    int len, cap, maxlen; /* maxlen 0: no limit, the buffer grows */
    int caret, anchor;    /* selection anchor..caret, empty when equal */
    te_step* steps;
    int nsteps, upos, levels; /* upos: steps below it are undoable, from it redoable; levels 0 disables undo */
    te_attr style;            /* pen and style for typed text */
    unsigned long rgb[256];
    int nrgb;
    int bookmark[3]; /* -1: not set */
    int tabsize, convert_tabs, overwrite;
    int marking; /* ARexx MARK ON: moves extend the selection */
    int macro_rec, macro_n;
    te_macro_ev macro[TE_MACRO_MAX];
} te_doc;

int te_init(te_doc* d, int maxlen);
void te_free(te_doc* d);
/* Replace del bytes at pos by n bytes of s (attrs a, or fill for each byte when a is NULL); record=1 keeps an undo step. Returns
 * the bytes put (cut by maxlen), or -1 when memory ran out. The caret is not moved. */
int te_splice(te_doc* d, int pos, int del, const char* s, int n, const te_attr* a, te_attr fill, int record);
int te_set_text(te_doc* d, const char* s, int n, const te_attr* a); /* replaces all, clears undo */
int te_undo(te_doc* d);
int te_redo(te_doc* d);
void te_undo_clear(te_doc* d);
void te_set_levels(te_doc* d, int levels);
/* Typed text at the caret: replaces the selection; overwrite mode replaces the byte under the caret (not a newline). */
int te_type(te_doc* d, const char* s, int n);
int te_selection(const te_doc* d, int* lo, int* hi);
int te_delete_range(te_doc* d, int lo, int hi); /* records, moves the caret to lo */

/* real (unwrapped) lines */
int te_line_start(const te_doc* d, int y);       /* -1 past the end */
int te_line_end(const te_doc* d, int off);       /* offset of the '\n' or len */
int te_line_home(const te_doc* d, int off);
int te_line_count(const te_doc* d);
int te_xy_to_index(const te_doc* d, int x, int y, int* index); /* clamps; returns 0 when x or y was out of range */
int te_index_to_xy(const te_doc* d, int index, int* x, int* y);
te_attr te_line_attr(const te_doc* d, int off); /* the line bits of the line holding off */
void te_set_line_attr(te_doc* d, int off, te_attr mask, te_attr val);

/* navigation */
int te_word_prev(const te_doc* d, int off);
int te_word_next(const te_doc* d, int off);
int te_word_start(const te_doc* d, int off);
int te_word_end(const te_doc* d, int off);
int te_sentence_prev(const te_doc* d, int off);
int te_sentence_next(const te_doc* d, int off);
int te_paragraph_prev(const te_doc* d, int off);
int te_paragraph_next(const te_doc* d, int off);

/* search: the match is lo..hi; returns 1 when found. The search starts at the caret (Next: after it), FromTop at the start (or the
 * end when Backwards). */
int te_search(const te_doc* d, const char* pat, unsigned flags, int* lo, int* hi);
int te_pattern_match(const char* pat, const char* s, int n, int nocase); /* AmigaDOS: ? # #? * [a-z] [~..] (a|b) ~ ' */
int te_change_case(te_doc* d, int lo, int hi, int upper);
int te_set_block(te_doc* d, int lo, int hi, unsigned op, unsigned long value);

/* import: text with escapes or e-mail markup into text plus attrs (allocated with TE_ALLOC, free with te_mem_free) */
int te_import(const char* src, int n, int hook, int wrap, int tabsize, int convert_tabs, te_doc* rgbsink, char** text, te_attr** attr);
/* export lo..hi (FullLines widens to whole lines) with a hook; wrap 0 = none. TE_ALLOC'ed: FreeVec on the Amiga. */
char* te_export(const te_doc* d, int lo, int hi, int hook, int wrap);
void* te_mem_alloc(unsigned long n);
void te_mem_free(void* p);

/* keyword list "a,b,c": the index of the keyword that ends at off (the word just before it), or -1 */
int te_keyword_at(const char* keywords, const char* text, int off, char* out, int outsz);
/* HardWrap: break the line holding off at the last space before column border; returns 1 when it broke */
int te_hard_wrap(te_doc* d, int off, int border);
/* the spaces a Tab puts at column col */
int te_tab_spaces(int col, int tabsize);

/* keybindings: struct MUIP_TextEditor_Keybinding layout. code > 500: vanilla key code + 500, else a raw key. */
typedef struct te_key {
    unsigned short code;
    unsigned long qual;
    unsigned short act;
} te_key;
enum {
    TE_KA_UP, TE_KA_DOWN, TE_KA_LEFT, TE_KA_RIGHT, TE_KA_PAGEUP, TE_KA_PAGEDOWN, TE_KA_STARTOFLINE, TE_KA_ENDOFLINE, TE_KA_TOP,
    TE_KA_BOTTOM, TE_KA_PREVWORD, TE_KA_NEXTWORD, TE_KA_PREVLINE, TE_KA_NEXTLINE, TE_KA_PREVSENTENCE, TE_KA_NEXTSENTENCE,
    TE_KA_SUGGESTWORD, TE_KA_BACKSPACE, TE_KA_DELETE, TE_KA_RETURN, TE_KA_TAB, TE_KA_CUT, TE_KA_COPY, TE_KA_PASTE, TE_KA_UNDO,
    TE_KA_REDO, TE_KA_DELBOL, TE_KA_DELEOL, TE_KA_DELBOW, TE_KA_DELEOW, TE_KA_NEXTGADGET, TE_KA_GOTOBOOKMARK1, TE_KA_GOTOBOOKMARK2,
    TE_KA_GOTOBOOKMARK3, TE_KA_SETBOOKMARK1, TE_KA_SETBOOKMARK2, TE_KA_SETBOOKMARK3, TE_KA_DELLINE, TE_KA_SELECTALL,
    TE_KA_SELECTNONE, TE_KA_COUNT
};
extern const te_key te_default_keys[];
/* the action of a key (rawkey code, or vanilla char + 500), or -1. extra (may be NULL) is searched before table; table NULL: the
 * defaults. readonly keeps only the scroll actions and Copy. */
int te_find_key(const te_key* extra, const te_key* table, unsigned code, unsigned long qual, int readonly);
const te_key* te_query_key(const te_key* extra, const te_key* table, int act);
/* NumLock off: the numeric pad digits act as cursor keys (8 2 4 6 up down left right, 7 1 top bottom, 9 3 page up / down,
 * 0 and . start / end of line); -1 for other keys */
int te_numpad_action(int vanilla);

/* ARexx (MUIM_TextEditor_ARexxCmd). Returns 0 when the command is not one of ours, 1 when done; *result gets a TE_ALLOC'ed
 * string for GETLINE / GETCURSOR. Clipboard commands come back in *clip as 'x' 'c' 'v' for the class to run. */
int te_rexx(te_doc* d, const char* cmd, int readonly, char** result, int* clip);

/* Custom ImportHook / ExportHook (a struct Hook pointer as MUIA_TextEditor_ImportHook / ExportHook). The message layouts are those
 * of TextEditor.mcc private.h (struct ImportMessage, LineNode, LineStyle, LineColor, TEColor, ExportMessage): int is LONG, unsigned
 * int ULONG, short BOOL, so on the Amiga the sizes and offsets match (asserted below). A LineStyle column is 1-based and the list
 * ends at column TE_EOS; a style turns on (TE_MCC_BOLD ...) or off (~bit). A LineColor gives the colour from column on: a pen, or
 * an 0xRRGGBB value when isRGB. */
#define TE_EOS 0x7FFFFFFF
#define TE_MCC_UNDERLINE 1
#define TE_MCC_BOLD 2
#define TE_MCC_ITALIC 4
typedef struct te_line_style {
    int column;
    unsigned short style;
} te_line_style;
typedef struct te_color {
    unsigned int color;
    short isRGB;
} te_color;
typedef struct te_line_color {
    int column;
    te_color color;
} te_line_color;
typedef struct te_line_node {
    char* Contents;
    int Length; /* with the '\n' */
    int allocatedContents;
    te_line_style* Styles;
    te_line_color* Colors;
    short Highlight;
    unsigned short Flow, Separator;
    short clearFlow;
} te_line_node;
typedef struct te_import_msg {
    const char* Data;
    te_line_node* linenode;
    void* PoolHandle;
    int ImportWrap;
    unsigned int ConvertTabs;
    int TabSize;
} te_import_msg;
typedef struct te_export_msg {
    void* UserData;
    const char* Contents;
    unsigned int Length, SkipFront, SkipBack;
    te_line_style* Styles;
    te_line_color* Colors;
    short Highlight;
    unsigned short Flow, Separator;
    int ExportWrap;
    short Last;
    void* data;
    short failure;
} te_export_msg;
#if defined(__mc68000__) || defined(mc68000)
#include <stddef.h>
#define TE_ASSERT(name, c) typedef char te_assert_##name[(c) ? 1 : -1]
TE_ASSERT(style, sizeof(te_line_style) == 6);
TE_ASSERT(color, sizeof(te_line_color) == 10 && offsetof(te_line_color, color.isRGB) == 8);
TE_ASSERT(node, sizeof(te_line_node) == 28 && offsetof(te_line_node, Styles) == 12 && offsetof(te_line_node, Highlight) == 20
              && offsetof(te_line_node, Separator) == 24 && offsetof(te_line_node, clearFlow) == 26);
TE_ASSERT(import, sizeof(te_import_msg) == 24 && offsetof(te_import_msg, ConvertTabs) == 16 && offsetof(te_import_msg, TabSize) == 20);
TE_ASSERT(export, sizeof(te_export_msg) == 46 && offsetof(te_export_msg, Highlight) == 28 && offsetof(te_export_msg, ExportWrap) == 34
              && offsetof(te_export_msg, Last) == 38 && offsetof(te_export_msg, data) == 40 && offsetof(te_export_msg, failure) == 44);
#endif
/* the class calls the hook (CallHookPkt) with msg; the import fn also fills msg->PoolHandle */
typedef void* (*te_hook_fn)(void* ctx, void* msg);
/* Import through a hook: it is called with Data at the text, then at what it returned, until it returns NULL; each call fills one
 * line node. Returns the length; text and attr as te_import; RGB colours become pens of rgbsink (none when NULL). */
int te_import_hook(const char* src, te_hook_fn fn, void* ctx, int wrap, int tabsize, int convert_tabs, te_doc* rgbsink, char** text,
                   te_attr** attr);
/* Export lo..hi through a hook, one call per real line; returns what the last call returned (MUIM_TextEditor_ExportText). */
void* te_export_hook(const te_doc* d, int lo, int hi, te_hook_fn fn, void* ctx, int wrap);
/* Paste n bytes of clip text at the caret (replacing the selection) with its escape codes read as the Plain import does; styles and
 * colours kept when asked (MUIA_TextEditor_PasteStyles / PasteColors), else the plain text. Returns the bytes put, -1 on no memory. */
int te_paste(te_doc* d, const char* s, int n, int styles, int colors);
/* Paste m bytes of text with their attributes (te_paste after its import); takes neither buffer. */
int te_paste_attr(te_doc* d, const char* t, te_attr* a, int m, int styles, int colors);
/* Clipboard IFF FTXT as TextEditor.mcc writes it: lo..hi as one FORM FTXT with per line FLOW, SBAR, HIGH, COLS and STYL chunks before
 * its CHRS. Returns the size; out NULL only counts. */
int te_clip_encode(const te_doc* d, int lo, int hi, unsigned char* out);
/* Read such a FORM FTXT. Returns -1 when b is no FTXT or carries none of the style chunks (then read it as plain FTXT), else the
 * length with TE_ALLOC'ed *text / *attr (NULL on no memory); RGB colours become pens of rgbsink. */
int te_clip_decode(const unsigned char* b, int n, te_doc* rgbsink, char** text, te_attr** attr);
/* bytes of off..off+n carrying bit (the bold smear width of a run: one pixel per bold byte, as graphics FSF_BOLD) */
int te_count_attr(const te_doc* d, int off, int n, te_attr bit);

#endif
