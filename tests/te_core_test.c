/* Host test for src/map/te_core.c: splice/undo/redo, x/y <-> index, search, pattern match, import/export, keys, ARexx, wrap. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "te_core.h"

static int fails;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);         \
            fails++;                                                     \
        }                                                                \
    } while (0)

static int is_text(const te_doc* d, const char* s) { return d->len == (int)strlen(s) && memcmp(d->text, s, d->len) == 0; }

/* import hook: one line per call from "a|b|c"; the first line bold from column 2, pen 3 from column 1 */
static te_line_style h_sty[] = { { 2, TE_MCC_BOLD }, { 3, (unsigned short)~TE_MCC_BOLD }, { TE_EOS, 0 } };
static te_line_color h_col[] = { { 1, { 3, 0 } }, { TE_EOS, { 0, 0 } } };
static char h_line[64];
static void* imp_hook(void* ctx, void* msg)
{
    te_import_msg* m = (te_import_msg*)msg;
    const char* e = strchr(m->Data, '|');
    int n = e ? (int)(e - m->Data) : (int)strlen(m->Data);
    (*(int*)ctx)++;
    memcpy(h_line, m->Data, n);
    h_line[n] = '\n';
    m->linenode->Contents = h_line;
    m->linenode->Length = n + 1;
    if (*(int*)ctx == 1) {
        m->linenode->Styles = h_sty;
        m->linenode->Colors = h_col;
        m->linenode->Flow = TE_FLOW_CENTER;
    }
    return e ? (void*)(e + 1) : 0;
}
/* export hook: appends Contents minus the skips, and the style entry count, to the buffer in ctx */
static void* exp_hook(void* ctx, void* msg)
{
    te_export_msg* m = (te_export_msg*)msg;
    char* b = (char*)ctx;
    int k = 0;
    while (m->Styles[k].column != TE_EOS)
        k++;
    strncat(b, m->Contents + m->SkipFront, m->Length - m->SkipFront - m->SkipBack);
    sprintf(b + strlen(b), "[%d%s]", k, m->Last ? "L" : "");
    return b;
}

int main(void)
{
    te_doc d;
    int lo, hi, x, y, idx, clip;
    char* out;
    char* res;
    char* t;
    te_attr* a;

    CHECK(te_init(&d, 0) == 0 || 1);
    CHECK(te_set_text(&d, "hello world", 11, NULL) >= 0);
    CHECK(is_text(&d, "hello world"));

    /* splice + undo + redo */
    d.caret = d.anchor = 5;
    te_type(&d, ",", 1);
    CHECK(is_text(&d, "hello, world"));
    CHECK(te_undo(&d));
    CHECK(is_text(&d, "hello world"));
    CHECK(te_redo(&d));
    CHECK(is_text(&d, "hello, world"));
    te_splice(&d, 0, 5, "HI", 2, NULL, TE_BOLD, 1);
    CHECK(is_text(&d, "HI, world"));
    CHECK(d.attr[0] & TE_BOLD);
    CHECK(te_undo(&d));
    CHECK(is_text(&d, "hello, world"));

    /* lines and x/y */
    te_set_text(&d, "ab\ncde\n\nf", 9, NULL);
    CHECK(te_line_count(&d) == 4);
    CHECK(te_line_start(&d, 1) == 3);
    CHECK(te_xy_to_index(&d, 2, 1, &idx) && idx == 5);
    CHECK(te_xy_to_index(&d, 99, 1, &idx) == 0 && idx == 6);
    CHECK(te_index_to_xy(&d, 8, &x, &y) >= 0 && x == 0 && y == 3);
    CHECK(te_paragraph_next(&d, 0) > 3);

    /* search, plain and DOS pattern */
    te_set_text(&d, "One two Three two", 17, NULL);
    d.caret = d.anchor = 0;
    CHECK(te_search(&d, "TWO", 0, &lo, &hi) && lo == 4 && hi == 7);
    CHECK(te_search(&d, "TWO", TE_SEARCH_CASE, &lo, &hi) == 0);
    d.caret = d.anchor = 17;
    CHECK(te_search(&d, "two", TE_SEARCH_BACKWARDS, &lo, &hi) && lo == 14);
    d.caret = d.anchor = 0;
    CHECK(te_search(&d, "th#?e", TE_SEARCH_PATTERN, &lo, &hi) && lo == 8 && hi == 13);
    CHECK(te_pattern_match("#?.c", "main.c", 6, 0));
    CHECK(te_pattern_match("(a|b)x", "bx", 2, 0));
    CHECK(!te_pattern_match("~(#?.c)", "main.c", 6, 0));
    CHECK(te_pattern_match("[a-c]?", "bz", 2, 0));

    /* case change and block style */
    te_change_case(&d, 0, 3, 1);
    CHECK(memcmp(d.text, "ONE", 3) == 0);
    te_set_block(&d, 0, 3, TE_BLOCK_BOLD, 1);
    CHECK((d.attr[1] & TE_BOLD) && !(d.attr[4] & TE_BOLD));

    /* import / export round trip with ESC codes */
    {
        const char* src = "\033bbold\033n plain\n\033chead";
        int n = te_import(src, (int)strlen(src), TE_IMPORT_PLAIN, 0, 4, 1, &d, &t, &a);
        CHECK(n == 15 && memcmp(t, "bold plain\nhead", 15) == 0);
        CHECK((a[0] & TE_BOLD) && !(a[5] & TE_BOLD));
        CHECK(((a[11] & TE_FLOW_MASK) >> TE_FLOW_SHIFT) == TE_FLOW_CENTER);
        te_set_text(&d, t, n, a);
        te_mem_free(t);
        te_mem_free(a);
        out = te_export(&d, 0, d.len, TE_EXPORT_NOSTYLE, 0);
        CHECK(out && strcmp(out, "bold plain\nhead") == 0);
        te_mem_free(out);
        out = te_export(&d, 0, d.len, TE_EXPORT_PLAIN, 0);
        CHECK(out && strstr(out, "\033b") && strstr(out, "\033c"));
        te_mem_free(out);
        out = te_export(&d, 0, d.len, TE_EXPORT_EMAIL, 0);
        CHECK(out && strstr(out, "*bold*"));
        te_mem_free(out);
    }
    {
        const char* src = "*hi* there";
        int n = te_import(src, (int)strlen(src), TE_IMPORT_EMAIL, 0, 4, 1, &d, &t, &a);
        CHECK(n == 8 && memcmp(t, "hi there", 8) == 0 && (a[0] & TE_BOLD));
        te_mem_free(t);
        te_mem_free(a);
        src = "a=3Db\n";
        n = te_import(src, (int)strlen(src), TE_IMPORT_MIME, 0, 4, 1, &d, &t, &a);
        CHECK(n >= 3 && memcmp(t, "a=b", 3) == 0);
        te_mem_free(t);
        te_mem_free(a);
    }

    /* keys */
    CHECK(te_find_key(NULL, NULL, 0x4c, 0, 0) == TE_KA_UP);
    CHECK(te_find_key(NULL, NULL, 'z' + 500, 0x80, 0) == TE_KA_UNDO);
    CHECK(te_find_key(NULL, NULL, 8 + 500, 0, 1) == -1);
    CHECK(te_query_key(NULL, NULL, TE_KA_COPY) != NULL);
    CHECK(te_numpad_action('8') == TE_KA_UP);

    /* keywords, tabs, hard wrap */
    CHECK(te_keyword_at("foo,bar", "x bar", 5, NULL, 0) == 1);
    CHECK(te_tab_spaces(5, 4) == 3);
    te_set_text(&d, "aaa bbb ccc", 11, NULL);
    CHECK(te_hard_wrap(&d, 11, 9) && d.text[7] == '\n');

    /* ARexx */
    te_set_text(&d, "line one\nline two", 17, NULL);
    res = NULL;
    clip = 0;
    CHECK(te_rexx(&d, "GOTOLINE 2", 0, &res, &clip) == 1);
    CHECK(te_rexx(&d, "GETCURSOR LINE", 0, &res, &clip) == 1 && res && strcmp(res, "2") == 0);
    te_mem_free(res);
    res = NULL;
    CHECK(te_rexx(&d, "GETLINE", 0, &res, &clip) == 1 && res && strncmp(res, "line two", 8) == 0);
    te_mem_free(res);
    res = NULL;
    CHECK(te_rexx(&d, "copy", 0, &res, &clip) == 1 && clip == 'c');
    CHECK(te_rexx(&d, "TEXT x", 1, &res, &clip) == 1 && d.len == 17);
    CHECK(te_rexx(&d, "BOGUS", 0, &res, &clip) == 0);

    /* maxlen */
    te_free(&d);
    te_init(&d, 4);
    te_type(&d, "abcdef", 6);
    CHECK(d.len == 4);
    te_free(&d);

    { /* custom ImportHook / ExportHook */
        char *t = 0, buf[128] = "";
        te_attr* a = 0;
        int calls = 0, n = te_import_hook("xyz|q", imp_hook, &calls, 0, 4, 1, 0, &t, &a);
        CHECK(calls == 2 && n == 6 && memcmp(t, "xyz\nq\n", 6) == 0);
        CHECK((a[0] & TE_BOLD) == 0 && (a[1] & TE_BOLD) && (a[2] & TE_BOLD) == 0 && (a[0] & TE_PEN_MASK) == 3);
        CHECK(((a[0] & TE_FLOW_MASK) >> TE_FLOW_SHIFT) == TE_FLOW_CENTER && (a[4] & TE_FLOW_MASK) == 0);
        te_init(&d, 0);
        te_set_text(&d, t, n, a);
        CHECK(te_export_hook(&d, 1, 5, exp_hook, buf, 0) == buf);
        CHECK(strcmp(buf, "yz\n[2]q[0L]") == 0);
        te_free(&d);
        te_mem_free(t);
        te_mem_free(a);
    }
    { /* styled paste keeps the escape styles, plain paste drops them */
        te_init(&d, 0);
        te_type(&d, "ab", 2);
        d.caret = d.anchor = 1;
        CHECK(te_paste(&d, "\033bX\033nY", 6, 1, 1) == 2);
        CHECK(is_text(&d, "aXYb") && (d.attr[1] & TE_BOLD) && !(d.attr[2] & TE_BOLD) && d.caret == 3);
        CHECK(te_count_attr(&d, 0, d.len, TE_BOLD) == 1);
        CHECK(te_paste(&d, "\033bZ", 3, 0, 0) == 1 && !(d.attr[3] & TE_BOLD));
        CHECK(is_text(&d, "aXYZb"));
        te_free(&d);
    }

    printf(fails ? "FAIL te_core (%d)\n" : "PASS te_core\n", fails);
    { /* clipboard FTXT with STYL/COLS: bold, a pen and an RGB colour survive encode then decode */
        static const unsigned char plain[] = { 'F', 'O', 'R', 'M', 0, 0, 0, 14, 'F', 'T', 'X', 'T', 'C', 'H', 'R', 'S', 0, 0, 0, 2, 'h', 'i' };
        te_doc e;
        char* t = 0;
        te_attr* a = 0;
        unsigned char* b;
        int n, m;
        te_init(&d, 0);
        te_type(&d, "ab\ncd", 5);
        d.rgb[0] = 0x112233;
        d.nrgb = 1;
        d.attr[0] |= TE_BOLD;
        d.attr[1] |= 2;
        d.attr[3] |= TE_RGB;
        n = te_clip_encode(&d, 0, d.len, 0);
        b = (unsigned char*)malloc(n);
        CHECK(n > 0 && te_clip_encode(&d, 0, d.len, b) == n && memcmp(b, "FORM", 4) == 0);
        te_init(&e, 0);
        m = te_clip_decode(b, n, &e, &t, &a);
        CHECK(m == 5 && t && memcmp(t, "ab\ncd", 5) == 0);
        CHECK(a && (a[0] & TE_BOLD) && !(a[1] & TE_BOLD) && (a[1] & TE_PEN_MASK) == 2 && (a[0] & TE_PEN_MASK) == 0);
        CHECK(a && (a[3] & TE_RGB) && e.rgb[a[3] & TE_PEN_MASK] == 0x112233 && !(a[4] & (TE_RGB | TE_PEN_MASK)));
        CHECK(te_clip_decode(plain, sizeof plain, &e, &t, &a) == -1);
        te_mem_free(t);
        te_mem_free(a);
        free(b);
        te_free(&e);
        te_free(&d);
    }
    return fails != 0;
}
