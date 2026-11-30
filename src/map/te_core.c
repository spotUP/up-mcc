/* UP-TextArea text core: see te_core.h. Pure C, no MUI, host tested in tests/te_core_test.c. */
#include "te_core.h"

#include <string.h>

#if defined(__amigaos__) || defined(AMIGA)
#include <exec/memory.h>
#include <proto/exec.h>
void* te_mem_alloc(unsigned long n) { return AllocVec(n ? n : 1, MEMF_ANY | MEMF_CLEAR); }
void te_mem_free(void* p)
{
    if (p)
        FreeVec(p);
}
#else
#include <stdlib.h>
void* te_mem_alloc(unsigned long n) { return calloc(1, n ? n : 1); }
void te_mem_free(void* p) { free(p); }
#endif
#define TE_ALLOC(n) te_mem_alloc((unsigned long)(n))
#define TE_FREE(p) te_mem_free(p)

/* IEQUALIFIER_* bits, local so the core builds on the host */
#define Q_LSHIFT 0x0001UL
#define Q_RSHIFT 0x0002UL
#define Q_CAPS 0x0004UL
#define Q_CTRL 0x0008UL
#define Q_LALT 0x0010UL
#define Q_RALT 0x0020UL
#define Q_LCMD 0x0040UL
#define Q_RCMD 0x0080UL
#define Q_NUMPAD 0x0100UL
#define Q_REPEAT 0x0200UL
#define Q_RELMOUSE 0x8000UL

static int lc(int c)
{
    c &= 0xFF;
    if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7))
        return c + 32;
    return c;
}
static int uc(int c)
{
    c &= 0xFF;
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
        return c - 32;
    return c;
}
static int isw(int c)
{
    c &= 0xFF;
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0xC0;
}
static int issp(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* ---- buffer and undo ---- */

static int grow(te_doc* d, int need)
{
    char* t;
    te_attr* a;
    int cap = d->cap ? d->cap : 256;
    if (need + 1 <= d->cap)
        return 1;
    while (cap < need + 1)
        cap *= 2;
    t = (char*)TE_ALLOC(cap);
    a = (te_attr*)TE_ALLOC((unsigned long)cap * sizeof(te_attr));
    if (!t || !a) {
        TE_FREE(t);
        TE_FREE(a);
        return 0;
    }
    if (d->text) {
        memcpy(t, d->text, (size_t)d->len + 1);
        memcpy(a, d->attr, ((size_t)d->len + 1) * sizeof(te_attr));
        TE_FREE(d->text);
        TE_FREE(d->attr);
    }
    d->text = t;
    d->attr = a;
    d->cap = cap;
    return 1;
}

static void step_free(te_step* s)
{
    TE_FREE(s->del);
    TE_FREE(s->ins);
    TE_FREE(s->dattr);
    TE_FREE(s->iattr);
    memset(s, 0, sizeof(*s));
}

int te_init(te_doc* d, int maxlen)
{
    memset(d, 0, sizeof(*d));
    d->maxlen = maxlen;
    d->bookmark[0] = d->bookmark[1] = d->bookmark[2] = -1;
    d->tabsize = 4;
    d->convert_tabs = 1;
    te_set_levels(d, 500);
    return grow(d, 255);
}

void te_undo_clear(te_doc* d)
{
    int i;
    for (i = 0; i < d->nsteps; i++)
        step_free(&d->steps[i]);
    d->nsteps = d->upos = 0;
}

void te_set_levels(te_doc* d, int levels)
{
    te_undo_clear(d);
    TE_FREE(d->steps);
    d->steps = 0;
    d->levels = levels < 0 ? 0 : levels;
    if (d->levels)
        d->steps = (te_step*)TE_ALLOC((unsigned long)d->levels * sizeof(te_step));
    if (!d->steps)
        d->levels = 0;
}

void te_free(te_doc* d)
{
    te_undo_clear(d);
    TE_FREE(d->steps);
    TE_FREE(d->text);
    TE_FREE(d->attr);
    memset(d, 0, sizeof(*d));
}

static char* dup_bytes(const char* s, int n)
{
    char* p = (char*)TE_ALLOC(n + 1);
    if (p && n)
        memcpy(p, s, (size_t)n);
    return p;
}
static te_attr* dup_attr(const te_attr* a, int n)
{
    te_attr* p = (te_attr*)TE_ALLOC((unsigned long)(n + 1) * sizeof(te_attr));
    if (p && n)
        memcpy(p, a, (size_t)n * sizeof(te_attr));
    return p;
}

int te_line_home(const te_doc* d, int off)
{
    if (off > d->len)
        off = d->len;
    while (off > 0 && d->text[off - 1] != '\n')
        off--;
    return off;
}

int te_splice(te_doc* d, int pos, int del, const char* s, int n, const te_attr* a, te_attr fill, int record)
{
    int i, tail, at_home;
    te_attr lb = 0;
    if (pos < 0)
        pos = 0;
    if (pos > d->len)
        pos = d->len;
    if (del < 0)
        del = 0;
    if (del > d->len - pos)
        del = d->len - pos;
    if (n < 0)
        n = 0;
    if (d->maxlen > 0 && d->len - del + n > d->maxlen)
        n = d->maxlen - (d->len - del) < 0 ? 0 : d->maxlen - (d->len - del);
    if (!grow(d, d->len - del + n))
        return -1;
    at_home = te_line_home(d, pos) == pos;
    if (at_home)
        lb = d->attr[pos] & TE_LINE_MASK;
    if (record && d->levels > 0 && (del || n)) {
        te_step st;
        st.pos = pos;
        st.ndel = del;
        st.nins = n;
        st.caret = d->caret;
        st.del = dup_bytes(d->text + pos, del);
        st.dattr = dup_attr(d->attr + pos, del);
        st.ins = dup_bytes(s ? s : "", s ? n : 0);
        st.iattr = (te_attr*)TE_ALLOC((unsigned long)(n + 1) * sizeof(te_attr));
        if (!st.del || !st.dattr || !st.ins || !st.iattr) {
            step_free(&st);
            return -1;
        }
        if (!s)
            memset(st.ins, ' ', (size_t)n);
        for (i = 0; i < n; i++)
            st.iattr[i] = a ? a[i] : fill;
        if (at_home && !a && n)
            st.iattr[0] = (st.iattr[0] & ~TE_LINE_MASK) | lb;
        while (d->nsteps > d->upos)
            step_free(&d->steps[--d->nsteps]);
        if (d->nsteps == d->levels) {
            step_free(&d->steps[0]);
            memmove(d->steps, d->steps + 1, (size_t)(d->nsteps - 1) * sizeof(te_step));
            d->nsteps--;
        }
        d->steps[d->nsteps++] = st;
        d->upos = d->nsteps;
    }
    tail = d->len - pos - del + 1;
    memmove(d->text + pos + n, d->text + pos + del, (size_t)tail);
    memmove(d->attr + pos + n, d->attr + pos + del, (size_t)tail * sizeof(te_attr));
    for (i = 0; i < n; i++) {
        d->text[pos + i] = s ? s[i] : ' ';
        d->attr[pos + i] = a ? a[i] : fill;
    }
    d->len += n - del;
    if (!a && at_home)
        d->attr[pos] = (d->attr[pos] & ~TE_LINE_MASK) | lb;
    if (n && d->text[pos + n - 1] != '\n')
        d->attr[pos + n] &= ~TE_LINE_MASK;
    return n;
}

int te_set_text(te_doc* d, const char* s, int n, const te_attr* a)
{
    int r = te_splice(d, 0, d->len, s, n, a, d->style & TE_STYLE_MASK, 0);
    if (r >= 0 && !a)
        d->attr[0] &= ~TE_LINE_MASK;
    te_undo_clear(d);
    d->caret = d->anchor = 0;
    return r;
}

int te_undo(te_doc* d)
{
    te_step* s;
    if (d->upos <= 0)
        return 0;
    s = &d->steps[--d->upos];
    te_splice(d, s->pos, s->nins, s->del, s->ndel, s->dattr, 0, 0);
    d->caret = d->anchor = s->caret <= d->len ? s->caret : d->len;
    return 1;
}

int te_redo(te_doc* d)
{
    te_step* s;
    if (d->upos >= d->nsteps)
        return 0;
    s = &d->steps[d->upos++];
    te_splice(d, s->pos, s->ndel, s->ins, s->nins, s->iattr, 0, 0);
    d->caret = d->anchor = s->pos + s->nins;
    return 1;
}

int te_selection(const te_doc* d, int* lo, int* hi)
{
    int a = d->anchor < d->caret ? d->anchor : d->caret, b = d->anchor < d->caret ? d->caret : d->anchor;
    if (lo)
        *lo = a;
    if (hi)
        *hi = b;
    return b > a;
}

int te_delete_range(te_doc* d, int lo, int hi)
{
    int r;
    if (lo > hi) {
        int t = lo;
        lo = hi;
        hi = t;
    }
    r = te_splice(d, lo, hi - lo, 0, 0, 0, 0, 1);
    d->caret = d->anchor = lo < d->len ? lo : d->len;
    return r;
}

int te_type(te_doc* d, const char* s, int n)
{
    int lo, hi, del = 0, put;
    if (te_selection(d, &lo, &hi))
        te_delete_range(d, lo, hi);
    else if (d->overwrite)
        while (del < n && d->caret + del < d->len && d->text[d->caret + del] != '\n')
            del++;
    put = te_splice(d, d->caret, del, s, n, 0, d->style & TE_STYLE_MASK, 1);
    if (put > 0)
        d->caret += put;
    d->anchor = d->caret;
    return put;
}

/* ---- lines ---- */

int te_line_end(const te_doc* d, int off)
{
    if (off < 0)
        off = 0;
    while (off < d->len && d->text[off] != '\n')
        off++;
    return off;
}

int te_line_start(const te_doc* d, int y)
{
    int off = 0;
    if (y < 0)
        return -1;
    while (y > 0) {
        off = te_line_end(d, off);
        if (off >= d->len)
            return -1;
        off++;
        y--;
    }
    return off;
}

int te_line_count(const te_doc* d)
{
    int i, n = 1;
    for (i = 0; i < d->len; i++)
        if (d->text[i] == '\n')
            n++;
    return n;
}

int te_xy_to_index(const te_doc* d, int x, int y, int* index)
{
    int ok = 1, s, e;
    if (y < 0) {
        y = 0;
        ok = 0;
    }
    s = te_line_start(d, y);
    if (s < 0) {
        ok = 0;
        s = te_line_home(d, d->len);
    }
    e = te_line_end(d, s);
    if (x < 0) {
        x = 0;
        ok = 0;
    }
    if (x > e - s) {
        x = e - s;
        ok = 0;
    }
    if (index)
        *index = s + x;
    return ok;
}

int te_index_to_xy(const te_doc* d, int index, int* x, int* y)
{
    int i, ok = 1, n = 0;
    if (index < 0 || index > d->len) {
        index = index < 0 ? 0 : d->len;
        ok = 0;
    }
    for (i = 0; i < index; i++)
        if (d->text[i] == '\n')
            n++;
    if (x)
        *x = index - te_line_home(d, index);
    if (y)
        *y = n;
    return ok;
}

te_attr te_line_attr(const te_doc* d, int off) { return d->attr[te_line_home(d, off)] & TE_LINE_MASK; }

void te_set_line_attr(te_doc* d, int off, te_attr mask, te_attr val)
{
    int h = te_line_home(d, off);
    d->attr[h] = (d->attr[h] & ~mask) | (val & mask);
}

/* ---- navigation ---- */

int te_word_start(const te_doc* d, int off)
{
    while (off > 0 && isw(d->text[off - 1]))
        off--;
    return off;
}
int te_word_end(const te_doc* d, int off)
{
    while (off < d->len && isw(d->text[off]))
        off++;
    return off;
}
int te_word_prev(const te_doc* d, int off)
{
    while (off > 0 && !isw(d->text[off - 1]))
        off--;
    return te_word_start(d, off);
}
int te_word_next(const te_doc* d, int off)
{
    off = te_word_end(d, off);
    while (off < d->len && !isw(d->text[off]))
        off++;
    return off;
}

static int is_end(int c) { return c == '.' || c == '!' || c == '?'; }

int te_sentence_next(const te_doc* d, int off)
{
    const char* t = d->text;
    while (off < d->len) {
        if (is_end(t[off]) && (off + 1 >= d->len || issp(t[off + 1]))) {
            off++;
            while (off < d->len && issp(t[off]))
                off++;
            return off;
        }
        off++;
    }
    return d->len;
}

int te_sentence_prev(const te_doc* d, int off)
{
    const char* t = d->text;
    int p = off;
    while (p > 0 && issp(t[p - 1]))
        p--;
    if (p > 0 && is_end(t[p - 1]))
        p--;
    while (p > 0 && !(is_end(t[p - 1]) && issp(t[p])))
        p--;
    while (p < off && issp(t[p]))
        p++;
    return p;
}

static int para_start(const te_doc* d, int off)
{
    off = te_line_home(d, off);
    while (off > 0) {
        int p = te_line_home(d, off - 1);
        if (p == off - 1)
            break; /* the line above is empty */
        off = p;
    }
    return off;
}

int te_paragraph_prev(const te_doc* d, int off)
{
    int s = para_start(d, off);
    if (s < off && d->text[s] != '\n')
        return s;
    if (s == 0)
        return 0;
    s = te_line_home(d, s - 1);
    while (s > 0 && d->text[s] == '\n')
        s = te_line_home(d, s - 1);
    return para_start(d, s);
}

int te_paragraph_next(const te_doc* d, int off)
{
    int blank = 0;
    off = te_line_end(d, off);
    while (off < d->len) {
        off++;
        if (off >= d->len)
            return d->len;
        if (d->text[off] == '\n') {
            blank = 1;
            continue;
        }
        if (blank)
            return off;
        off = te_line_end(d, off);
    }
    return d->len;
}

/* ---- AmigaDOS patterns ---- */

static int item_len(const char* p, const char* pe)
{
    const char* q;
    int depth;
    if (p >= pe)
        return 0;
    switch (*p) {
    case '\'':
        return p + 1 < pe ? 2 : 1;
    case '[':
        q = p + 1;
        while (q < pe && *q != ']') {
            if (*q == '\'' && q + 1 < pe)
                q++;
            q++;
        }
        return (int)((q < pe ? q + 1 : pe) - p);
    case '(':
        depth = 0;
        for (q = p; q < pe; q++) {
            if (*q == '\'' && q + 1 < pe) {
                q++;
                continue;
            }
            if (*q == '(')
                depth++;
            else if (*q == ')' && --depth == 0)
                return (int)(q + 1 - p);
        }
        return (int)(pe - p);
    case '#':
    case '~':
        return 1 + item_len(p + 1, pe);
    default:
        return 1;
    }
}

static int one_char(const char* p, const char* pe, int ch, int nc)
{
    if (nc)
        ch = lc(ch);
    if (*p == '?')
        return 1;
    if (*p == '\'' && p + 1 < pe)
        return (nc ? lc(p[1]) : (p[1] & 0xFF)) == ch;
    if (*p == '[') {
        const char* q = p + 1;
        const char* qe = pe - 1; /* the ']' */
        int neg = 0, hit = 0;
        if (q < qe && *q == '~') {
            neg = 1;
            q++;
        }
        while (q < qe) {
            int a, b;
            if (*q == '\'' && q + 1 < qe)
                q++;
            a = nc ? lc(*q) : (*q & 0xFF);
            if (q + 2 < qe && q[1] == '-') {
                b = nc ? lc(q[2]) : (q[2] & 0xFF);
                if (ch >= a && ch <= b)
                    hit = 1;
                q += 3;
            } else {
                if (ch == a)
                    hit = 1;
                q++;
            }
        }
        return hit != neg;
    }
    return (nc ? lc(*p) : (*p & 0xFF)) == ch;
}

static int pm(const char* p, const char* pe, const char* s, int sn, int nc)
{
    const char* np;
    int k, il;
    if (p >= pe)
        return sn == 0;
    il = item_len(p, pe);
    np = p + il;
    switch (*p) {
    case '*':
        for (k = 0; k <= sn; k++)
            if (pm(np, pe, s + k, sn - k, nc))
                return 1;
        return 0;
    case '%':
        return pm(np, pe, s, sn, nc);
    case '#':
        if (pm(np, pe, s, sn, nc))
            return 1;
        for (k = 1; k <= sn; k++)
            if (pm(p + 1, np, s, k, nc) && pm(p, pe, s + k, sn - k, nc))
                return 1;
        return 0;
    case '~':
        for (k = 0; k <= sn; k++)
            if (!pm(p + 1, np, s, k, nc) && pm(np, pe, s + k, sn - k, nc))
                return 1;
        return 0;
    case '(': {
        const char* a = p + 1;
        const char* end = (np > p + 1 && np[-1] == ')') ? np - 1 : np;
        while (a <= end) {
            const char* ae = a;
            int depth = 0;
            while (ae < end && !(depth == 0 && *ae == '|')) {
                if (*ae == '\'' && ae + 1 < end)
                    ae++;
                else if (*ae == '(')
                    depth++;
                else if (*ae == ')')
                    depth--;
                ae++;
            }
            for (k = 0; k <= sn; k++)
                if (pm(a, ae, s, k, nc) && pm(np, pe, s + k, sn - k, nc))
                    return 1;
            a = ae + 1;
        }
        return 0;
    }
    default:
        if (sn == 0 || !one_char(p, np, s[0], nc))
            return 0;
        return pm(np, pe, s + 1, sn - 1, nc);
    }
}

int te_pattern_match(const char* pat, const char* s, int n, int nocase) { return pm(pat, pat + strlen(pat), s, n, nocase); }

/* ---- search, case, block ---- */

static int match_at(const te_doc* d, const char* pat, int n, int p, int nc, int dospat, int* end)
{
    int i;
    if (dospat) {
        int e = te_line_end(d, p);
        for (; e > p; e--)
            if (pm(pat, pat + n, d->text + p, e - p, nc)) {
                *end = e;
                return 1;
            }
        return 0;
    }
    if (p + n > d->len)
        return 0;
    for (i = 0; i < n; i++) {
        int a = d->text[p + i] & 0xFF, b = pat[i] & 0xFF;
        if (nc ? lc(a) != lc(b) : a != b)
            return 0;
    }
    *end = p + n;
    return 1;
}

int te_search(const te_doc* d, const char* pat, unsigned flags, int* lo, int* hi)
{
    int n = pat ? (int)strlen(pat) : 0, nc = !(flags & TE_SEARCH_CASE), dp = (flags & TE_SEARCH_PATTERN) != 0, p, e, sl, sh;
    if (n == 0 || n > TE_SEARCH_MAX)
        return 0;
    te_selection(d, &sl, &sh);
    if (flags & TE_SEARCH_BACKWARDS) {
        p = (flags & TE_SEARCH_FROMTOP) ? d->len : ((flags & TE_SEARCH_NEXT) ? sl : sh) - 1;
        if (p > d->len - 1)
            p = d->len - 1;
        for (; p >= 0; p--)
            if (match_at(d, pat, n, p, nc, dp, &e) && ((flags & TE_SEARCH_FROMTOP) || e <= sh)) {
                *lo = p;
                *hi = e;
                return 1;
            }
        return 0;
    }
    p = (flags & TE_SEARCH_FROMTOP) ? 0 : ((flags & TE_SEARCH_NEXT) ? sh : sl);
    for (; p < d->len; p++)
        if (match_at(d, pat, n, p, nc, dp, &e)) {
            *lo = p;
            *hi = e;
            return 1;
        }
    return 0;
}

/* rewrite lo..hi with the same length through the undo list */
static int rewrite(te_doc* d, int lo, int hi, int upper_case, unsigned op, unsigned long value)
{
    int i, n, r;
    char* t;
    te_attr* a;
    if (lo > hi) {
        i = lo;
        lo = hi;
        hi = i;
    }
    if (lo < 0)
        lo = 0;
    if (hi > d->len)
        hi = d->len;
    n = hi - lo;
    if (n <= 0)
        return 0;
    t = dup_bytes(d->text + lo, n);
    a = dup_attr(d->attr + lo, n);
    if (!t || !a) {
        TE_FREE(t);
        TE_FREE(a);
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (upper_case == 1)
            t[i] = (char)uc(t[i]);
        else if (upper_case == 0)
            t[i] = (char)lc(t[i]);
        if (op & TE_BLOCK_COLOR)
            a[i] = (a[i] & ~(TE_PEN_MASK | TE_RGB)) | (value & TE_PEN_MASK) | (value & TE_RGB);
        if (op & TE_BLOCK_BOLD)
            a[i] = value ? a[i] | TE_BOLD : a[i] & ~TE_BOLD;
        if (op & TE_BLOCK_ITALIC)
            a[i] = value ? a[i] | TE_ITALIC : a[i] & ~TE_ITALIC;
        if (op & TE_BLOCK_UNDERLINE)
            a[i] = value ? a[i] | TE_UNDERLINE : a[i] & ~TE_UNDERLINE;
    }
    r = te_splice(d, lo, n, t, n, a, 0, 1);
    TE_FREE(t);
    TE_FREE(a);
    return r >= 0;
}

int te_change_case(te_doc* d, int lo, int hi, int upper) { return rewrite(d, lo, hi, upper ? 1 : 0, 0, 0); }

int te_set_block(te_doc* d, int lo, int hi, unsigned op, unsigned long value)
{
    int r = 1;
    if (op & (TE_BLOCK_COLOR | TE_BLOCK_BOLD | TE_BLOCK_ITALIC | TE_BLOCK_UNDERLINE))
        r = rewrite(d, lo, hi, -1, op, value);
    if (op & TE_BLOCK_FLOW) {
        int h = te_line_home(d, lo < hi ? lo : hi), top = lo < hi ? hi : lo;
        for (;;) {
            te_set_line_attr(d, h, TE_FLOW_MASK, ((te_attr)value << TE_FLOW_SHIFT) & TE_FLOW_MASK);
            h = te_line_end(d, h) + 1;
            if (h > top || h > d->len)
                break;
        }
    }
    return r;
}

/* ---- import ---- */

typedef struct out_buf {
    char* t;
    te_attr* a;
    int n, col, tabsize, convert;
} out_buf;

static void emit(out_buf* o, int c, te_attr a, te_attr* line)
{
    if (c == '\t' && o->convert) {
        int k = te_tab_spaces(o->col, o->tabsize);
        while (k-- > 0)
            emit(o, ' ', a, line);
        return;
    }
    if (o->col == 0 && line) {
        a = (a & ~TE_LINE_MASK) | (*line & TE_LINE_MASK);
        *line = 0;
    } else
        a &= ~TE_LINE_MASK;
    o->t[o->n] = (char)c;
    o->a[o->n++] = a;
    o->col = c == '\n' ? 0 : o->col + 1;
}

static int hexv(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c = lc(c);
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static int rgb_pen(te_doc* sink, unsigned long rgb)
{
    int i;
    if (!sink)
        return 0;
    for (i = 0; i < sink->nrgb; i++)
        if (sink->rgb[i] == rgb)
            return i;
    if (sink->nrgb >= 256)
        return 0;
    sink->rgb[sink->nrgb] = rgb;
    return sink->nrgb++;
}

/* e-mail markers *bold* /italic/ _underline_ #colour#: the closing index for an opener at i, or -1 */
static int email_close(const char* s, int i, int e)
{
    int j, m = s[i];
    if (i > 0 && isw(s[i - 1]))
        return -1;
    if (i + 1 >= e || issp(s[i + 1]) || s[i + 1] == m)
        return -1;
    for (j = i + 2; j < e; j++)
        if (s[j] == m && !issp(s[j - 1]) && (j + 1 >= e || !isw(s[j + 1])))
            return j;
    return -1;
}

/* ImportWrap: break long lines at the last space before the border */
static void import_wrap(char* t, int n, int wrap)
{
    int i, s = 0, sp = -1;
    if (wrap <= 0)
        return;
    for (i = 0; i < n; i++) {
        if (t[i] == '\n') {
            s = i + 1;
            sp = -1;
            continue;
        }
        if (t[i] == ' ')
            sp = i;
        if (i - s >= wrap && sp > s) {
            t[sp] = '\n';
            s = sp + 1;
            sp = -1;
        }
    }
}

int te_import(const char* src, int n, int hook, int wrap, int tabsize, int convert_tabs, te_doc* rgbsink, char** text, te_attr** attr)
{
    out_buf o;
    char* dec = 0;
    int i, cap, mime = hook == TE_IMPORT_MIME || hook == TE_IMPORT_MIMEQUOTED, email = hook != TE_IMPORT_PLAIN;
    te_attr cur = 0, line = 0;
    if (n < 0)
        n = src ? (int)strlen(src) : 0;
    if (tabsize < 1)
        tabsize = 1;
    if (mime) { /* quoted printable: =XX and soft line breaks */
        int k = 0;
        dec = (char*)TE_ALLOC(n + 1);
        if (!dec)
            return 0;
        for (i = 0; i < n; i++) {
            if (src[i] == '=' && i + 1 < n && src[i + 1] == '\n') {
                i++;
                continue;
            }
            if (src[i] == '=' && i + 2 < n && src[i + 1] == '\r' && src[i + 2] == '\n') {
                i += 2;
                continue;
            }
            if (src[i] == '=' && i + 2 < n && hexv(src[i + 1]) >= 0 && hexv(src[i + 2]) >= 0) {
                dec[k++] = (char)(hexv(src[i + 1]) * 16 + hexv(src[i + 2]));
                i += 2;
                continue;
            }
            dec[k++] = src[i];
        }
        src = dec;
        n = k;
    }
    cap = n * (convert_tabs ? tabsize : 1) + 2 * (n + 1) + 16;
    o.t = (char*)TE_ALLOC(cap + 1);
    o.a = (te_attr*)TE_ALLOC((unsigned long)(cap + 1) * sizeof(te_attr));
    o.n = o.col = 0;
    o.tabsize = tabsize;
    o.convert = convert_tabs;
    if (!o.t || !o.a) {
        TE_FREE(o.t);
        TE_FREE(o.a);
        TE_FREE(dec);
        return 0;
    }
    i = 0;
    while (i < n) {
        int e = i;
        while (e < n && src[e] != '\n')
            e++;
        if (hook == TE_IMPORT_MIMEQUOTED) {
            emit(&o, '>', cur, &line);
            if (!(e > i && src[i] == '>'))
                emit(&o, ' ', cur, &line);
        }
        if (email && e - i == 4 && !memcmp(src + i, "<sb>", 4))
            line = (te_attr)2 << TE_SEP_SHIFT, i = e;
        else if (email && e - i == 5 && !memcmp(src + i, "<tsb>", 5))
            line = (te_attr)(2 | 16) << TE_SEP_SHIFT, i = e;
        for (; i < e; i++) {
            int c = src[i] & 0xFF;
            if (c == '\r' && i + 1 == e)
                continue;
            if (!email && c == 0x1b && i + 1 < e) {
                int k = src[++i];
                switch (k) {
                case 'u': cur |= TE_UNDERLINE; break;
                case 'b': cur |= TE_BOLD; break;
                case 'i': cur |= TE_ITALIC; break;
                case 'n': cur = 0; break;
                case 'h': line |= TE_HIGHLIGHT; break;
                case 'l': line = (line & ~TE_FLOW_MASK) | ((te_attr)TE_FLOW_LEFT << TE_FLOW_SHIFT); break;
                case 'c': line = (line & ~TE_FLOW_MASK) | ((te_attr)TE_FLOW_CENTER << TE_FLOW_SHIFT); break;
                case 'r': line = (line & ~TE_FLOW_MASK) | ((te_attr)TE_FLOW_RIGHT << TE_FLOW_SHIFT); break;
                case 'j': line = (line & ~TE_FLOW_MASK) | ((te_attr)TE_FLOW_JUSTIFIED << TE_FLOW_SHIFT); break;
                case 'p':
                case 'P': {
                    int q = i + 1;
                    unsigned long v = 0;
                    if (q < e && src[q] == '[') {
                        q++;
                        while (q < e && src[q] != ']') {
                            int h = hexv(src[q]);
                            v = k == 'P' ? v * 16 + (unsigned long)(h < 0 ? 0 : h) : v * 10 + (unsigned long)(src[q] - '0');
                            q++;
                        }
                        i = q < e ? q : e - 1;
                    }
                    cur &= ~(TE_PEN_MASK | TE_RGB);
                    if (k == 'P')
                        cur |= TE_RGB | (te_attr)rgb_pen(rgbsink, v);
                    else
                        cur |= v & TE_PEN_MASK;
                    break;
                }
                case '[': { /* [s:x] separator */
                    int q = i + 1, v = 0;
                    if (q + 1 < e && src[q] == 's' && src[q + 1] == ':') {
                        q += 2;
                        while (q < e && src[q] >= '0' && src[q] <= '9')
                            v = v * 10 + (src[q++] - '0');
                        line = (line & ~TE_SEP_MASK) | (((te_attr)v << TE_SEP_SHIFT) & TE_SEP_MASK);
                    }
                    while (q < e && src[q] != ']')
                        q++;
                    i = q < e ? q : e - 1;
                    break;
                }
                default: break;
                }
                continue;
            }
            if (email && (c == '*' || c == '/' || c == '_' || c == '#')) {
                int j = email_close(src, i, e);
                if (j > 0) {
                    te_attr st = c == '*' ? TE_BOLD : c == '/' ? TE_ITALIC : c == '_' ? TE_UNDERLINE : 7;
                    int k;
                    for (k = i + 1; k < j; k++)
                        emit(&o, src[k], c == '#' ? ((cur & ~TE_PEN_MASK) | st) : (cur | st), &line);
                    i = j;
                    continue;
                }
            }
            emit(&o, c, cur, &line);
        }
        if (e < n) {
            if (o.col == 0 && line) { /* empty line keeps its line bits on the '\n' */
                o.t[o.n] = '\n';
                o.a[o.n++] = line;
                line = 0;
            } else
                emit(&o, '\n', cur, &line);
            o.col = 0;
        }
        i = e + 1;
    }
    o.t[o.n] = 0;
    o.a[o.n] = o.col == 0 ? line : 0;
    import_wrap(o.t, o.n, wrap);
    TE_FREE(dec);
    *text = o.t;
    *attr = o.a;
    return o.n;
}

/* ---- export ---- */

typedef struct ex_buf {
    char* t;
    int n, col, sp, spcol, wrap;
} ex_buf;

static void xput(ex_buf* x, const char* s)
{
    while (*s)
        x->t[x->n++] = *s++;
}
static void xchar(ex_buf* x, int c)
{
    x->t[x->n++] = (char)c;
    if (c == '\n') {
        x->col = 0;
        x->sp = -1;
        return;
    }
    x->col++;
    if (c == ' ') {
        x->sp = x->n - 1;
        x->spcol = x->col;
    }
    if (x->wrap > 0 && x->col > x->wrap && x->sp >= 0) {
        x->t[x->sp] = '\n';
        x->col -= x->spcol;
        x->sp = -1;
    }
}

static void style_on(ex_buf* x, const te_doc* d, te_attr a, int email)
{
    char b[16];
    if (email) {
        if (a & TE_BOLD)
            xput(x, "*");
        if (a & TE_ITALIC)
            xput(x, "/");
        if (a & TE_UNDERLINE)
            xput(x, "_");
        if (a & TE_PEN_MASK)
            xput(x, "#");
        return;
    }
    if (a & TE_BOLD)
        xput(x, "\033b");
    if (a & TE_ITALIC)
        xput(x, "\033i");
    if (a & TE_UNDERLINE)
        xput(x, "\033u");
    if (a & TE_RGB) {
        static const char hx[] = "0123456789ABCDEF";
        unsigned long v = d->rgb[a & TE_PEN_MASK];
        int k;
        xput(x, "\033P[");
        for (k = 5; k >= 0; k--)
            b[5 - k] = hx[(v >> (k * 4)) & 15];
        b[6] = ']';
        b[7] = 0;
        xput(x, b);
    } else if (a & TE_PEN_MASK) {
        int v = (int)(a & TE_PEN_MASK), k = 0;
        char r[4];
        xput(x, "\033p[");
        do
            r[k++] = (char)('0' + v % 10);
        while ((v /= 10) > 0);
        while (k > 0)
            x->t[x->n++] = r[--k];
        xput(x, "]");
    }
}

static void style_off(ex_buf* x, te_attr a, int email)
{
    if (!email) {
        if (a & TE_STYLE_MASK)
            xput(x, "\033n");
        return;
    }
    if (a & TE_PEN_MASK)
        xput(x, "#");
    if (a & TE_UNDERLINE)
        xput(x, "_");
    if (a & TE_ITALIC)
        xput(x, "/");
    if (a & TE_BOLD)
        xput(x, "*");
}

char* te_export(const te_doc* d, int lo, int hi, int hook, int wrap)
{
    ex_buf x;
    te_attr prev = 0;
    int i, email = hook == TE_EXPORT_EMAIL, plain = hook == TE_EXPORT_PLAIN;
    if (lo > hi) {
        i = lo;
        lo = hi;
        hi = i;
    }
    if (lo < 0)
        lo = 0;
    if (hi > d->len)
        hi = d->len;
    x.t = (char*)TE_ALLOC((unsigned long)(hi - lo + 1) * 32 + 64);
    if (!x.t)
        return 0;
    x.n = x.col = x.spcol = 0;
    x.sp = -1;
    x.wrap = wrap;
    for (i = lo; i <= hi; i++) {
        te_attr a = i < d->len ? d->attr[i] & TE_STYLE_MASK : 0;
        int c = i < d->len ? d->text[i] & 0xFF : 0;
        if (i == hi || c == '\n') {
            if (!email || plain) {
                if (prev && plain)
                    style_off(&x, prev, 0);
            } else
                style_off(&x, prev, 1);
            prev = 0;
            if (i == hi)
                break;
            xchar(&x, '\n');
            continue;
        }
        if (i == te_line_home(d, i) && (plain || email)) {
            te_attr lb = d->attr[i] & TE_LINE_MASK;
            unsigned sep = (unsigned)((lb & TE_SEP_MASK) >> TE_SEP_SHIFT);
            int fl = (int)((lb & TE_FLOW_MASK) >> TE_FLOW_SHIFT);
            if (email && sep) {
                xput(&x, sep & 16 ? "<tsb>" : "<sb>");
            } else if (plain) {
                if (fl == TE_FLOW_CENTER)
                    xput(&x, "\033c");
                else if (fl == TE_FLOW_RIGHT)
                    xput(&x, "\033r");
                else if (fl == TE_FLOW_JUSTIFIED)
                    xput(&x, "\033j");
                if (lb & TE_HIGHLIGHT)
                    xput(&x, "\033h");
                if (sep) {
                    char b[12];
                    b[0] = '\033';
                    b[1] = '[';
                    b[2] = 's';
                    b[3] = ':';
                    if (sep >= 10) {
                        b[4] = (char)('0' + sep / 10);
                        b[5] = (char)('0' + sep % 10);
                        b[6] = ']';
                        b[7] = 0;
                    } else {
                        b[4] = (char)('0' + sep);
                        b[5] = ']';
                        b[6] = 0;
                    }
                    xput(&x, b);
                }
            }
        }
        if (a != prev && hook != TE_EXPORT_NOSTYLE) {
            if (email) {
                style_off(&x, prev & ~a, 1);
                style_on(&x, d, a & ~prev, 1);
            } else {
                if (prev & ~a)
                    xput(&x, "\033n"), style_on(&x, d, a, 0);
                else
                    style_on(&x, d, a & ~prev & ~(TE_PEN_MASK | TE_RGB), 0),
                        (a & (TE_PEN_MASK | TE_RGB)) != (prev & (TE_PEN_MASK | TE_RGB)) ? style_on(&x, d, a & (TE_PEN_MASK | TE_RGB), 0) : (void)0;
            }
            prev = a;
        }
        xchar(&x, c);
    }
    x.t[x.n] = 0;
    return x.t;
}

/* ---- custom import / export hooks ---- */

/* room for need more bytes in o (cap entries allocated) */
static int ob_room(out_buf* o, int* cap, int need)
{
    char* t;
    te_attr* a;
    int nc = *cap;
    if (o->n + need <= *cap)
        return 1;
    while (o->n + need > nc)
        nc = nc * 2 + 64;
    t = (char*)TE_ALLOC(nc + 1);
    a = (te_attr*)TE_ALLOC((unsigned long)(nc + 1) * sizeof(te_attr));
    if (!t || !a) {
        TE_FREE(t);
        TE_FREE(a);
        return 0;
    }
    if (o->n) {
        memcpy(t, o->t, o->n);
        memcpy(a, o->a, (unsigned long)o->n * sizeof(te_attr));
    }
    TE_FREE(o->t);
    TE_FREE(o->a);
    o->t = t;
    o->a = a;
    *cap = nc;
    return 1;
}

/* a LineStyle entry applied to attribute cur: on (bit) or off (~bit) */
static te_attr mcc_style(te_attr cur, unsigned short st)
{
    te_attr b = 0;
    unsigned short bits = st > 0x7FFF ? (unsigned short)~st : st;
    if (bits & TE_MCC_BOLD)
        b |= TE_BOLD;
    if (bits & TE_MCC_ITALIC)
        b |= TE_ITALIC;
    if (bits & TE_MCC_UNDERLINE)
        b |= TE_UNDERLINE;
    return st > 0x7FFF ? cur & ~b : cur | b;
}

/* a LineColor applied to attribute cur: its pen, or its RGB as a pen of rgbsink */
static te_attr mcc_color(te_attr cur, unsigned int color, int isrgb, te_doc* rgbsink)
{
    cur &= ~(TE_PEN_MASK | TE_RGB);
    if (isrgb)
        return rgbsink ? cur | TE_RGB | (te_attr)rgb_pen(rgbsink, color) : cur;
    return cur | (color & TE_PEN_MASK);
}

int te_import_hook(const char* src, te_hook_fn fn, void* ctx, int wrap, int tabsize, int convert_tabs, te_doc* rgbsink, char** text,
                   te_attr** attr)
{
    out_buf o;
    te_import_msg m;
    te_line_node node;
    const char* p = src;
    int cap = 0, ok = 1;
    o.t = 0;
    o.a = 0;
    o.n = o.col = 0;
    o.tabsize = tabsize < 1 ? 1 : tabsize;
    o.convert = convert_tabs;
    *text = 0;
    *attr = 0;
    while (ok && p && fn) {
        te_attr cur = 0, line;
        int i, si = 0, ci = 0;
        memset(&node, 0, sizeof node);
        memset(&m, 0, sizeof m);
        m.Data = p;
        m.linenode = &node;
        m.ImportWrap = wrap > 0 ? wrap : 0;
        m.TabSize = o.tabsize;
        m.ConvertTabs = (unsigned int)convert_tabs;
        p = (const char*)fn(ctx, &m);
        if (!node.Contents)
            break;
        line = (node.Highlight ? TE_HIGHLIGHT : 0) | ((te_attr)(node.Flow & 3) << TE_FLOW_SHIFT) | (((te_attr)node.Separator << TE_SEP_SHIFT) & TE_SEP_MASK);
        if (o.n && o.t[o.n - 1] != '\n') { /* the previous node had no newline: lines are separate */
            if (!(ok = ob_room(&o, &cap, 1)))
                break;
            emit(&o, '\n', cur, 0);
        }
        for (i = 0; ok && i < node.Length; i++) {
            while (node.Styles && node.Styles[si].column != TE_EOS && node.Styles[si].column <= i + 1)
                cur = mcc_style(cur, node.Styles[si++].style);
            for (; node.Colors && node.Colors[ci].column != TE_EOS && node.Colors[ci].column <= i + 1; ci++)
                cur = mcc_color(cur, node.Colors[ci].color.color, node.Colors[ci].color.isRGB, rgbsink);
            if (!(ok = ob_room(&o, &cap, o.convert ? o.tabsize : 1)))
                break;
            emit(&o, node.Contents[i] & 0xFF, cur, &line);
        }
    }
    if (!ok || !o.t) {
        TE_FREE(o.t);
        TE_FREE(o.a);
        if (!ok)
            return 0;
        o.t = (char*)TE_ALLOC(1);
        o.a = (te_attr*)TE_ALLOC(sizeof(te_attr));
        if (!o.t || !o.a) {
            TE_FREE(o.t);
            TE_FREE(o.a);
            return 0;
        }
    }
    import_wrap(o.t, o.n, wrap);
    o.t[o.n] = 0;
    *text = o.t;
    *attr = o.a;
    return o.n;
}

/* style changes from a to b as LineStyle entries at 1-based column col */
static int style_diff(te_line_style* st, int k, int col, te_attr a, te_attr b)
{
    static const te_attr bit[3] = { TE_BOLD, TE_ITALIC, TE_UNDERLINE };
    static const unsigned short mcc[3] = { TE_MCC_BOLD, TE_MCC_ITALIC, TE_MCC_UNDERLINE };
    int j;
    for (j = 0; j < 3; j++)
        if ((a ^ b) & bit[j]) {
            st[k].column = col;
            st[k++].style = (b & bit[j]) ? mcc[j] : (unsigned short)~mcc[j];
        }
    return k;
}

/* the LineColor of attribute a at column col: its pen, or the RGB value of an RGB pen */
static void mcc_set_color(const te_doc* d, te_line_color* c, int col, te_attr a)
{
    c->column = col;
    c->color.isRGB = (a & TE_RGB) != 0;
    c->color.color = (a & TE_RGB) ? (unsigned int)d->rgb[a & TE_PEN_MASK] : (unsigned int)(a & TE_PEN_MASK);
}

void* te_export_hook(const te_doc* d, int lo, int hi, te_hook_fn fn, void* ctx, int wrap)
{
    te_export_msg m;
    int ls;
    if (lo > hi) {
        ls = lo;
        lo = hi;
        hi = ls;
    }
    if (lo < 0)
        lo = 0;
    if (hi > d->len)
        hi = d->len;
    memset(&m, 0, sizeof m);
    m.ExportWrap = wrap > 0 ? wrap : 0;
    for (ls = te_line_home(d, lo); fn && !m.failure;) {
        int le = te_line_end(d, ls), n = le - ls + (le < d->len), i, ks = 0, kc = 0;
        te_attr prev = 0, la = d->attr[ls] & TE_LINE_MASK;
        te_line_style* st = (te_line_style*)TE_ALLOC((unsigned long)(n * 3 + 1) * sizeof(te_line_style));
        te_line_color* co = (te_line_color*)TE_ALLOC((unsigned long)(n + 1) * sizeof(te_line_color));
        if (!st || !co) {
            TE_FREE(st);
            TE_FREE(co);
            m.failure = 1;
            break;
        }
        for (i = 0; i < n; i++) {
            te_attr a = d->attr[ls + i] & TE_STYLE_MASK;
            ks = style_diff(st, ks, i + 1, prev, a);
            if (i == 0 ? (a & (TE_PEN_MASK | TE_RGB)) != 0 : (a & (TE_PEN_MASK | TE_RGB)) != (prev & (TE_PEN_MASK | TE_RGB)))
                mcc_set_color(d, &co[kc++], i + 1, a);
            prev = a;
        }
        st[ks].column = co[kc].column = TE_EOS;
        st[ks].style = 0;
        co[kc].color.color = 0;
        co[kc].color.isRGB = 0;
        m.Contents = d->text + ls;
        m.Length = (unsigned int)n;
        m.SkipFront = (unsigned int)(lo > ls ? lo - ls : 0);
        m.SkipBack = (unsigned int)(hi < ls + n ? ls + n - hi : 0);
        m.Styles = st;
        m.Colors = co;
        m.Highlight = (la & TE_HIGHLIGHT) != 0;
        m.Flow = (unsigned short)((la & TE_FLOW_MASK) >> TE_FLOW_SHIFT);
        m.Separator = (unsigned short)((la & TE_SEP_MASK) >> TE_SEP_SHIFT);
        m.Last = le >= hi || le >= d->len;
        m.data = fn(ctx, &m);
        TE_FREE(st);
        TE_FREE(co);
        if (m.Last)
            break;
        ls = le + 1;
    }
    return m.data;
}

int te_paste(te_doc* d, const char* s, int n, int styles, int colors)
{
    char* t;
    te_attr* a;
    int m = te_import(s, n, TE_IMPORT_PLAIN, 0, d->tabsize, d->convert_tabs, colors ? d : 0, &t, &a);
    if (!t)
        return -1;
    return te_paste_attr(d, t, a, m, styles, colors);
}

int te_paste_attr(te_doc* d, const char* t, te_attr* a, int m, int styles, int colors)
{
    te_attr keep = (styles ? (TE_BOLD | TE_ITALIC | TE_UNDERLINE) : 0) | (colors ? (TE_PEN_MASK | TE_RGB) : 0);
    int i, lo, hi, put;
    for (i = 0; i < m; i++)
        a[i] = (a[i] & keep) | (d->style & TE_STYLE_MASK & ~keep);
    if (te_selection(d, &lo, &hi))
        te_delete_range(d, lo, hi);
    put = te_splice(d, d->caret, 0, t, m, a, 0, 1);
    if (put > 0)
        d->caret += put;
    d->anchor = d->caret;
    TE_FREE((char*)t);
    TE_FREE(a);
    return put;
}

int te_count_attr(const te_doc* d, int off, int n, te_attr bit)
{
    int k = 0;
    for (; n > 0 && off < d->len; off++, n--)
        if (off >= 0 && (d->attr[off] & bit))
            k++;
    return k;
}

/* ---- typing helpers ---- */

int te_keyword_at(const char* keywords, const char* text, int off, char* out, int outsz)
{
    int s = off, idx = 0, wl;
    const char* k = keywords;
    while (s > 0 && isw(text[s - 1]))
        s--;
    wl = off - s;
    if (!keywords || wl <= 0)
        return -1;
    while (*k) {
        const char* ke;
        int i, kl;
        while (*k == ' ' || *k == ',')
            k++;
        if (!*k)
            break;
        ke = k;
        while (*ke && *ke != ',')
            ke++;
        kl = (int)(ke - k);
        while (kl > 0 && k[kl - 1] == ' ')
            kl--;
        if (kl == wl) {
            for (i = 0; i < wl && lc(k[i]) == lc(text[s + i]); i++)
                ;
            if (i == wl) {
                if (out && outsz > 0) {
                    int c = wl < outsz - 1 ? wl : outsz - 1;
                    memcpy(out, k, (size_t)c);
                    out[c] = 0;
                }
                return idx;
            }
        }
        idx++;
        k = ke;
    }
    return -1;
}

int te_hard_wrap(te_doc* d, int off, int border)
{
    int h = te_line_home(d, off), e = te_line_end(d, h), sp, lim;
    te_attr lb;
    if (border <= 0 || e - h <= border)
        return 0;
    lim = h + border;
    for (sp = lim; sp > h && d->text[sp] != ' '; sp--)
        ;
    if (sp <= h)
        return 0;
    lb = te_line_attr(d, h);
    te_splice(d, sp, 1, "\n", 1, 0, d->attr[sp] & TE_STYLE_MASK, 1);
    te_set_line_attr(d, sp + 1, TE_LINE_MASK, lb & (TE_FLOW_MASK | TE_HIGHLIGHT));
    return 1;
}

int te_tab_spaces(int col, int tabsize)
{
    if (tabsize < 1)
        tabsize = 1;
    return tabsize - col % tabsize;
}

/* ---- keys ---- */

#define V(c) ((c) + 500)
#define KEND { 0xFFFF, 0, 0 }
const te_key te_default_keys[] = {
    { 0x4c, 0, TE_KA_UP }, { 0x4c, Q_LALT | Q_CTRL, TE_KA_PREVLINE }, { 0x4c, Q_LALT, TE_KA_PAGEUP }, { 0x4c, Q_CTRL, TE_KA_TOP },
    { 0x4d, 0, TE_KA_DOWN }, { 0x4d, Q_LALT | Q_CTRL, TE_KA_NEXTLINE }, { 0x4d, Q_LALT, TE_KA_PAGEDOWN },
    { 0x4d, Q_CTRL, TE_KA_BOTTOM }, { 0x4e, 0, TE_KA_RIGHT }, { 0x4e, Q_LALT, TE_KA_NEXTWORD }, { 0x4e, Q_CTRL, TE_KA_ENDOFLINE },
    { 0x4e, Q_LALT | Q_CTRL, TE_KA_NEXTSENTENCE }, { 0x4f, 0, TE_KA_LEFT }, { 0x4f, Q_LALT, TE_KA_PREVWORD },
    { 0x4f, Q_CTRL, TE_KA_STARTOFLINE }, { 0x4f, Q_LALT | Q_CTRL, TE_KA_PREVSENTENCE }, { 0x48, 0, TE_KA_PAGEUP },
    { 0x49, 0, TE_KA_PAGEDOWN }, { 0x70, 0, TE_KA_TOP }, { 0x71, 0, TE_KA_BOTTOM }, { 0x5f, Q_RCMD, TE_KA_SUGGESTWORD },
    { V(8), 0, TE_KA_BACKSPACE }, { V(0x7f), 0, TE_KA_DELETE }, { V(13), 0, TE_KA_RETURN }, { V(13), Q_NUMPAD, TE_KA_RETURN },
    { V(9), 0, TE_KA_TAB }, { V(9), Q_RCMD, TE_KA_NEXTGADGET }, { V('x'), Q_RCMD, TE_KA_CUT }, { V('c'), Q_RCMD, TE_KA_COPY },
    { V('v'), Q_RCMD, TE_KA_PASTE }, { V('z'), Q_RCMD, TE_KA_UNDO }, { V('z'), Q_RCMD | Q_LSHIFT, TE_KA_REDO },
    { V('Z'), Q_RCMD | Q_LSHIFT, TE_KA_REDO }, { V(8), Q_CTRL, TE_KA_DELBOL }, { V(8), Q_LSHIFT, TE_KA_DELBOL },
    { V(0x7f), Q_CTRL, TE_KA_DELEOL }, { V(0x7f), Q_LSHIFT, TE_KA_DELEOL }, { V(8), Q_LALT, TE_KA_DELBOW },
    { V(0x7f), Q_LALT, TE_KA_DELEOW }, { V('x'), Q_CTRL, TE_KA_DELLINE }, { V(24), Q_CTRL, TE_KA_DELLINE },
    { V('1'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK1 }, { V('2'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK2 },
    { V('3'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK3 }, { V('!'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK1 },
    { V('@'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK2 }, { V('#'), Q_RCMD | Q_LSHIFT, TE_KA_SETBOOKMARK3 },
    { V('1'), Q_RCMD, TE_KA_GOTOBOOKMARK1 }, { V('2'), Q_RCMD, TE_KA_GOTOBOOKMARK2 }, { V('3'), Q_RCMD, TE_KA_GOTOBOOKMARK3 },
    { V('a'), Q_RCMD, TE_KA_SELECTALL }, { V('a'), Q_RCMD | Q_LSHIFT, TE_KA_SELECTNONE },
    { V('A'), Q_RCMD | Q_LSHIFT, TE_KA_SELECTNONE }, KEND
};

static unsigned qgroups(unsigned long q)
{
    return ((q & (Q_LSHIFT | Q_RSHIFT)) ? 1u : 0u) | ((q & (Q_LALT | Q_RALT)) ? 2u : 0u) | ((q & Q_CTRL) ? 4u : 0u) |
        ((q & (Q_LCMD | Q_RCMD)) ? 8u : 0u) | ((q & Q_NUMPAD) ? 16u : 0u);
}

static int ro_ok(int act)
{
    return act == TE_KA_TOP || act == TE_KA_PAGEUP || act == TE_KA_UP || act == TE_KA_BOTTOM || act == TE_KA_PAGEDOWN ||
        act == TE_KA_DOWN || act == TE_KA_COPY;
}

static int find_in(const te_key* t, unsigned code, unsigned qg)
{
    for (; t && t->code != 0xFFFF; t++)
        if (t->code == code) {
            unsigned kg = qgroups(t->qual), g = qg;
            if (!(kg & 16))
                g &= ~16u;
            if (kg == g)
                return t->act;
        }
    return -1;
}

int te_find_key(const te_key* extra, const te_key* table, unsigned code, unsigned long qual, int readonly)
{
    unsigned qg = qgroups(qual & ~(Q_RELMOUSE | Q_REPEAT | Q_CAPS));
    int act = find_in(extra, code, qg);
    if (act < 0)
        act = find_in(table ? table : te_default_keys, code, qg);
    if (act >= 0 && readonly && !ro_ok(act))
        return -1;
    return act;
}

const te_key* te_query_key(const te_key* extra, const te_key* table, int act)
{
    const te_key* t;
    for (t = extra; t && t->code != 0xFFFF; t++)
        if (t->act == act)
            return t;
    for (t = table ? table : te_default_keys; t->code != 0xFFFF; t++)
        if (t->act == act)
            return t;
    return 0;
}

int te_numpad_action(int vanilla)
{
    switch (vanilla) {
    case '8': return TE_KA_UP;
    case '2': return TE_KA_DOWN;
    case '4': return TE_KA_LEFT;
    case '6': return TE_KA_RIGHT;
    case '7': return TE_KA_TOP;
    case '1': return TE_KA_BOTTOM;
    case '9': return TE_KA_PAGEUP;
    case '3': return TE_KA_PAGEDOWN;
    case '0': return TE_KA_STARTOFLINE;
    case '.': return TE_KA_ENDOFLINE;
    default: return -1;
    }
}

/* ---- ARexx ---- */

static int kw(const char** s, const char* w)
{
    const char* p = *s;
    while (*p == ' ')
        p++;
    while (*w && lc(*p) == lc(*w))
        p++, w++;
    if (*w || (*p && *p != ' '))
        return 0;
    while (*p == ' ')
        p++;
    *s = p;
    return 1;
}

static int num(const char* s)
{
    int v = 0, neg = 0;
    while (*s == ' ')
        s++;
    if (*s == '-' || *s == '+')
        neg = *s++ == '-';
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

static void moveto(te_doc* d, int p)
{
    d->caret = p < 0 ? 0 : p > d->len ? d->len : p;
    if (!d->marking)
        d->anchor = d->caret;
}

static char* itoa_alloc(int v)
{
    char b[16], *r;
    int k = 0, neg = v < 0, i = 0;
    unsigned u = (unsigned)(neg ? -v : v);
    do
        b[k++] = (char)('0' + u % 10);
    while ((u /= 10) > 0);
    r = (char*)TE_ALLOC(k + 2);
    if (!r)
        return 0;
    if (neg)
        r[i++] = '-';
    while (k > 0)
        r[i++] = b[--k];
    r[i] = 0;
    return r;
}

int te_rexx(te_doc* d, const char* cmd, int readonly, char** result, int* clip)
{
    const char* s = cmd;
    int x, y, p, lo, hi;
    if (result)
        *result = 0;
    if (clip)
        *clip = 0;
    if (!cmd)
        return 0;
    te_index_to_xy(d, d->caret, &x, &y);
    if (kw(&s, "CUT") || kw(&s, "COPY") || kw(&s, "PASTE")) {
        int c = lc(cmd[0] == ' ' ? s[-1] : *cmd);
        while (*cmd == ' ')
            cmd++;
        c = lc(cmd[0]) == 'c' && lc(cmd[1]) == 'u' ? 'x' : lc(cmd[0]) == 'c' ? 'c' : 'v';
        if (!(readonly && c != 'c') && clip)
            *clip = c;
        return 1;
    }
    if (kw(&s, "CLEAR")) {
        if (!readonly)
            te_delete_range(d, 0, d->len);
        return 1;
    }
    if (kw(&s, "ERASE") || kw(&s, "DELETE")) {
        if (readonly)
            return 1;
        if (te_selection(d, &lo, &hi))
            te_delete_range(d, lo, hi);
        else if (lc(cmd[0]) == 'd' && d->caret < d->len)
            te_delete_range(d, d->caret, d->caret + 1);
        return 1;
    }
    if (kw(&s, "BACKSPACE")) {
        if (readonly)
            return 1;
        if (te_selection(d, &lo, &hi))
            te_delete_range(d, lo, hi);
        else if (d->caret > 0)
            te_delete_range(d, d->caret - 1, d->caret);
        return 1;
    }
    if (kw(&s, "KILLLINE")) {
        if (!readonly) {
            lo = te_line_home(d, d->caret);
            hi = te_line_end(d, d->caret);
            te_delete_range(d, lo, hi < d->len ? hi + 1 : hi);
        }
        return 1;
    }
    if (kw(&s, "TOUPPER") || kw(&s, "TOLOWER")) {
        int up = lc(s[-1]) == 'r' && lc(cmd[2]) == 'u';
        while (*cmd == ' ')
            cmd++;
        up = lc(cmd[2]) == 'u';
        if (readonly)
            return 1;
        if (!te_selection(d, &lo, &hi)) {
            lo = d->caret;
            hi = lo < d->len ? lo + 1 : lo;
        }
        te_change_case(d, lo, hi, up);
        return 1;
    }
    if (kw(&s, "UNDO")) {
        if (!readonly)
            te_undo(d);
        return 1;
    }
    if (kw(&s, "REDO")) {
        if (!readonly)
            te_redo(d);
        return 1;
    }
    if (kw(&s, "SELECTALL")) {
        d->anchor = 0;
        d->caret = d->len;
        return 1;
    }
    if (kw(&s, "SELECTNONE")) {
        d->anchor = d->caret;
        return 1;
    }
    if (kw(&s, "MARK")) {
        d->marking = !kw(&s, "OFF");
        if (!d->marking)
            d->anchor = d->caret;
        return 1;
    }
    if (kw(&s, "TEXT")) {
        if (!readonly)
            te_type(d, s, (int)strlen(s));
        return 1;
    }
    if (kw(&s, "GOTOLINE")) {
        te_xy_to_index(d, x, num(s) - 1, &p);
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "GOTOCOLUMN")) {
        te_xy_to_index(d, num(s) - 1, y, &p);
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "LINE")) {
        te_xy_to_index(d, x, y + num(s), &p);
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "COLUMN")) {
        te_xy_to_index(d, x + num(s), y, &p);
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "CURSOR")) {
        if (kw(&s, "UP"))
            te_xy_to_index(d, x, y - 1, &p);
        else if (kw(&s, "DOWN"))
            te_xy_to_index(d, x, y + 1, &p);
        else if (kw(&s, "LEFT"))
            p = d->caret - 1;
        else if (kw(&s, "RIGHT"))
            p = d->caret + 1;
        else
            return 0;
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "NEXT") || kw(&s, "PREVIOUS")) {
        int next = lc(*cmd == ' ' ? 'n' : cmd[0]) == 'n';
        if (kw(&s, "WORD"))
            p = next ? te_word_next(d, d->caret) : te_word_prev(d, d->caret);
        else if (kw(&s, "SENTENCE"))
            p = next ? te_sentence_next(d, d->caret) : te_sentence_prev(d, d->caret);
        else if (kw(&s, "PARAGRAPH"))
            p = next ? te_paragraph_next(d, d->caret) : te_paragraph_prev(d, d->caret);
        else
            return 0;
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "POSITION")) {
        if (kw(&s, "SOF"))
            p = 0;
        else if (kw(&s, "EOF"))
            p = d->len;
        else if (kw(&s, "SOL"))
            p = te_line_home(d, d->caret);
        else if (kw(&s, "EOL"))
            p = te_line_end(d, d->caret);
        else if (kw(&s, "SOW"))
            p = te_word_start(d, d->caret);
        else if (kw(&s, "EOW"))
            p = te_word_end(d, d->caret);
        else
            return 0;
        moveto(d, p);
        return 1;
    }
    if (kw(&s, "SETBOOKMARK") || kw(&s, "GOTOBOOKMARK")) {
        int set = lc(cmd[0] == ' ' ? 's' : cmd[0]) == 's', b = num(s) - 1;
        if (b < 0 || b > 2)
            return 1;
        if (set)
            d->bookmark[b] = d->caret;
        else if (d->bookmark[b] >= 0)
            moveto(d, d->bookmark[b]);
        return 1;
    }
    if (kw(&s, "GETLINE")) {
        lo = te_line_home(d, d->caret);
        hi = te_line_end(d, d->caret);
        if (result)
            *result = dup_bytes(d->text + lo, hi - lo);
        return 1;
    }
    if (kw(&s, "GETCURSOR")) {
        if (result)
            *result = itoa_alloc(kw(&s, "COLUMN") ? x + 1 : y + 1);
        return 1;
    }
    if (kw(&s, "INSERTMODE")) {
        d->overwrite = kw(&s, "OFF");
        return 1;
    }
    return 0;
}

/* Clipboard FTXT writer: counts when o is NULL; numbers big-endian as IFF wants */
typedef struct clip_w {
    unsigned char* o;
    int n;
} clip_w;

static void cw_be(clip_w* w, unsigned long v, int k)
{
    while (k-- > 0) {
        if (w->o)
            w->o[w->n] = (unsigned char)(v >> (8 * k));
        w->n++;
    }
}

static int cw_open(clip_w* w, const char* id)
{
    int i;
    for (i = 0; i < 4; i++)
        cw_be(w, (unsigned char)id[i], 1);
    cw_be(w, 0, 4);
    return w->n;
}

/* patch the size of the chunk whose body starts at at, pad it to even */
static void cw_close(clip_w* w, int at)
{
    int k = w->n - at, i;
    if (w->o)
        for (i = 0; i < 4; i++)
            w->o[at - 4 + i] = (unsigned char)((unsigned long)k >> (24 - 8 * i));
    if (k & 1)
        cw_be(w, 0, 1);
}

static void cw_word(clip_w* w, const char* id, unsigned long v1, int two, unsigned long v2)
{
    int at = cw_open(w, id);
    cw_be(w, v1, 2);
    if (two)
        cw_be(w, v2, 2);
    cw_close(w, at);
}

int te_clip_encode(const te_doc* d, int lo, int hi, unsigned char* out)
{
    clip_w w;
    int form, ls, le;
    w.o = out;
    w.n = 0;
    if (lo > hi) {
        ls = lo;
        lo = hi;
        hi = ls;
    }
    lo = lo < 0 ? 0 : lo;
    hi = hi > d->len ? d->len : hi;
    form = cw_open(&w, "FORM");
    cw_be(&w, 0x46545854UL, 4); /* FTXT */
    for (ls = te_line_home(d, lo); ls < hi; ls = le + 1) {
        int a, b, i, at = 0, k;
        te_attr la = d->attr[ls] & TE_LINE_MASK, prev = 0;
        unsigned long flow = (la & TE_FLOW_MASK) >> TE_FLOW_SHIFT, sep = (la & TE_SEP_MASK) >> TE_SEP_SHIFT;
        le = te_line_end(d, ls);
        a = lo > ls ? lo : ls;
        b = le + (le < d->len);
        b = b > hi ? hi : b;
        if (flow)
            cw_word(&w, "FLOW", flow, 1, 0);
        if (sep)
            cw_word(&w, "SBAR", sep, 0, 0);
        if (la & TE_HIGHLIGHT)
            cw_word(&w, "HIGH", 1, 0, 0);
        for (i = a; i < b; i++) { /* COLS: the colour from each change on; the default (pen 0) needs no entry at column 1 */
            te_attr c = d->attr[i] & (TE_PEN_MASK | TE_RGB);
            if (c != prev) {
                te_line_color lc;
                at = at ? at : cw_open(&w, "COLS");
                mcc_set_color(d, &lc, i - a + 1, c);
                cw_be(&w, (unsigned long)lc.column, 4);
                cw_be(&w, lc.color.color, 4);
                cw_be(&w, (unsigned long)lc.color.isRGB, 2);
            }
            prev = c;
        }
        if (at)
            cw_close(&w, at);
        at = 0;
        prev = 0;
        for (i = a; i <= b; i++) { /* STYL: each style turned on or off; all off past the end */
            te_line_style st[3];
            te_attr s = i < b ? d->attr[i] & (TE_BOLD | TE_ITALIC | TE_UNDERLINE) : 0;
            int n = style_diff(st, 0, i - a + 1, prev, s);
            for (k = 0; k < n; k++) {
                at = at ? at : cw_open(&w, "STYL");
                cw_be(&w, (unsigned long)st[k].column, 4);
                cw_be(&w, st[k].style, 2);
            }
            prev = s;
        }
        if (at)
            cw_close(&w, at);
        at = cw_open(&w, "CHRS");
        for (i = a; i < b; i++)
            cw_be(&w, (unsigned char)d->text[i], 1);
        cw_close(&w, at);
    }
    cw_close(&w, form);
    return w.n;
}

static unsigned long clip_be(const unsigned char* p, int k)
{
    unsigned long v = 0;
    while (k-- > 0)
        v = v << 8 | *p++;
    return v;
}

int te_clip_decode(const unsigned char* b, int n, te_doc* rgbsink, char** text, te_attr** attr)
{
    int p, k, pass, cap = 0, len = 0, styled = 0, ncols = 0, nstyl = 0;
    const unsigned char *cols = 0, *styl = 0;
    char* t = 0;
    te_attr* a = 0;
    *text = 0;
    *attr = 0;
    if (n < 12 || memcmp(b, "FORM", 4) != 0 || memcmp(b + 8, "FTXT", 4) != 0)
        return -1;
    if (clip_be(b + 4, 4) < (unsigned long)n - 8)
        n = (int)clip_be(b + 4, 4) + 8;
    for (pass = 0; pass < 2; pass++) { /* sizes and style chunks first, then the text */
        for (p = 12; p + 8 <= n; p += 8 + ((k + 1) & ~1)) {
            const unsigned char* c = b + p + 8;
            unsigned long sz = clip_be(b + p + 4, 4);
            k = sz > (unsigned long)(n - p - 8) ? n - p - 8 : (int)sz;
            if (memcmp(b + p, "CHRS", 4) == 0) {
                int i, si = 0, ci = 0;
                te_attr cur = 0;
                if (pass == 0) {
                    cap += k;
                    continue;
                }
                for (i = 0; i < k; i++) { /* the line's styles and colours from their 1-based columns on */
                    for (; si < nstyl && (int)clip_be(styl + 6 * si, 4) <= i + 1; si++)
                        cur = mcc_style(cur, (unsigned short)clip_be(styl + 6 * si + 4, 2));
                    for (; ci < ncols && (int)clip_be(cols + 10 * ci, 4) <= i + 1; ci++)
                        cur = mcc_color(cur, (unsigned int)clip_be(cols + 10 * ci + 4, 4), (int)clip_be(cols + 10 * ci + 8, 2), rgbsink);
                    if (c[i] != '\r') {
                        t[len] = (char)c[i];
                        a[len++] = cur;
                    }
                }
                ncols = nstyl = 0;
            } else if (memcmp(b + p, "COLS", 4) == 0) {
                styled = 1;
                cols = c;
                ncols = k / 10;
            } else if (memcmp(b + p, "STYL", 4) == 0) {
                styled = 1;
                styl = c;
                nstyl = k / 6;
            }
        }
        if (!styled)
            return -1;
        if (pass == 0) {
            t = (char*)TE_ALLOC((unsigned long)cap + 1);
            a = (te_attr*)TE_ALLOC((unsigned long)(cap + 1) * sizeof(te_attr));
            if (!t || !a) {
                TE_FREE(t);
                TE_FREE(a);
                return 0;
            }
            ncols = nstyl = 0;
        }
    }
    t[len] = 0;
    *text = t;
    *attr = a;
    return len;
}
