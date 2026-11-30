/* BetterString.mcc edit actions (see up_bsedit.h). No printf or ctype: the class library links no C runtime. */
#include "up_bsedit.h"

#include <string.h>

static int is_alpha(unsigned char c) {
    return ((c | 0x20) >= 'a' && (c | 0x20) <= 'z') || (c >= 0xC0 && c != 0xD7 && c != 0xF7 && c != 0xDF); /* Latin-1 letters */
}
static int is_word(unsigned char c) {
    return is_alpha(c) || (c >= '0' && c <= '9') || c == '_';
}
static int hexval(unsigned char c) {
    return c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1;
}
static char flip(char c) {
    unsigned char u = (unsigned char)c;
    return is_alpha(u) ? (char)(u ^ 0x20) : c; /* ASCII and Latin-1 pairs differ in bit 5 */
}

int up_bs_replace(char* s, int cap, int* len, int lo, int hi, const char* t, int n) {
    int room = cap - 1 - (*len - (hi - lo));
    n = n > room ? room : n;
    n = n < 0 ? 0 : n;
    memmove(s + lo + n, s + hi, (size_t)(*len - hi));
    memcpy(s + lo, t, (size_t)n);
    *len += n - (hi - lo);
    s[*len] = '\0';
    return n;
}

int up_bs_toggle_case(char* s, int len, int* caret) {
    int c = *caret, changed;
    if (c >= len) {
        return 0;
    }
    changed = flip(s[c]) != s[c];
    s[c] = flip(s[c]);
    *caret = c + 1;
    return changed;
}

int up_bs_toggle_case_word(char* s, int len, int* caret) {
    int c = *caret, changed = 0;
    while (c < len && is_word((unsigned char)s[c])) { /* the rest of this word */
        changed |= flip(s[c]) != s[c];
        s[c] = flip(s[c]), c++;
    }
    while (c < len && !is_word((unsigned char)s[c])) { /* up to the next word */
        c++;
    }
    *caret = c;
    return changed;
}

/* a number token starting at i: "$hex", "0xhex" or decimal digits with an optional leading '-'. Returns its end or i. */
static int token_at(const char* s, int len, int i, int* hex, int* digits) {
    int j;
    if (s[i] == '$' && i + 1 < len && hexval((unsigned char)s[i + 1]) >= 0) {
        *hex = 1, *digits = i + 1;
    } else if (s[i] == '0' && i + 2 < len && (s[i + 1] | 0x20) == 'x' && hexval((unsigned char)s[i + 2]) >= 0) {
        *hex = 1, *digits = i + 2;
    } else if (s[i] >= '0' && s[i] <= '9') {
        *hex = 0, *digits = i;
    } else if (s[i] == '-' && i + 1 < len && s[i + 1] >= '0' && s[i + 1] <= '9' && (i == 0 || !is_word((unsigned char)s[i - 1]))) {
        *hex = 0, *digits = i + 1;
    } else {
        return i;
    }
    for (j = *digits; j < len && (*hex ? hexval((unsigned char)s[j]) >= 0 : s[j] >= '0' && s[j] <= '9'); j++) {
    }
    return j;
}

/* the number token nearest the caret (want: -1 any, 0 decimal, 1 hex); 0 when none */
static int nearest(const char* s, int len, int caret, int want, int* lo, int* hi, int* hex, int* digits) {
    int i = 0, best = -1;
    while (i < len) {
        int h, dg, e = token_at(s, len, i, &h, &dg);
        if (e == i) {
            i++;
            continue;
        }
        if (want < 0 || want == h) {
            int dist = caret < i ? i - caret : caret > e ? caret - e : 0;
            if (best < 0 || dist < best) {
                best = dist, *lo = i, *hi = e, *hex = h, *digits = dg;
            }
        }
        i = e;
    }
    return best >= 0;
}

static unsigned long parse(const char* s, int from, int to, int base) {
    unsigned long v = 0;
    for (; from < to; from++) {
        v = v * (unsigned long)base + (unsigned long)hexval((unsigned char)s[from]);
    }
    return v;
}

/* v in base 10 or 16 (upper case) into out; returns the length */
static int format(unsigned long v, int base, char* out) {
    char tmp[24];
    int n = 0, k = 0;
    do {
        tmp[n++] = "0123456789ABCDEF"[v % (unsigned long)base];
        v /= (unsigned long)base;
    } while (v != 0);
    while (n > 0) {
        out[k++] = tmp[--n];
    }
    return k;
}

static int put_number(char* s, int cap, int* len, int* caret, int lo, int hi, const char* t, int n) {
    int same = hi - lo == n && memcmp(s + lo, t, (size_t)n) == 0;
    *caret = lo + up_bs_replace(s, cap, len, lo, hi, t, n);
    return !same;
}

int up_bs_incdec(char* s, int cap, int* len, int* caret, long delta) {
    int lo, hi, hex, dg, n = 0;
    char out[32];
    if (!nearest(s, *len, *caret, -1, &lo, &hi, &hex, &dg)) {
        return 0;
    }
    if (hex) {
        unsigned long v = parse(s, dg, hi, 16) + (unsigned long)delta;
        int keep = dg - lo, k; /* the prefix as typed, and the digit count as a minimum width */
        memcpy(out, s + lo, (size_t)keep);
        n = keep + format(v, 16, out + keep);
        for (k = keep; k < n && hi - dg > n - keep; ) { /* keep leading zeros: "$0F" + 1 = "$10", "$09" + 1 = "$0A" */
            memmove(out + keep + 1, out + keep, (size_t)(n - keep));
            out[keep] = '0', n++;
        }
        if ((s[dg] | 0x20) == s[dg] && hexval((unsigned char)s[dg]) >= 10) { /* typed in lower case: stay lower */
            for (k = keep; k < n; k++) out[k] = (char)(out[k] | 0x20);
        }
    } else {
        long v = (long)parse(s, dg, hi, 10);
        v = (dg > lo ? -v : v) + delta;
        if (v < 0) {
            out[n++] = '-';
        }
        n += format(v < 0 ? (unsigned long)0 - (unsigned long)v : (unsigned long)v, 10, out + n);
    }
    return put_number(s, cap, len, caret, lo, hi, out, n);
}

int up_bs_hex_to_dec(char* s, int cap, int* len, int* caret) {
    int lo, hi, hex, dg, n;
    char out[24];
    int c = *caret, found = nearest(s, *len, c, 1, &lo, &hi, &hex, &dg);
    if (!found || c < lo || c > hi) { /* no "$" or "0x" number under the caret: a bare run of hex digits there ("ff") counts */
        int a, b;
        for (a = c; a > 0 && hexval((unsigned char)s[a - 1]) >= 0; a--) {
        }
        for (b = c; b < *len && hexval((unsigned char)s[b]) >= 0; b++) {
        }
        if (b > a) {
            lo = dg = a, hi = b;
        } else if (!found) {
            return 0;
        }
    }
    n = format(parse(s, dg, hi, 16), 10, out);
    return put_number(s, cap, len, caret, lo, hi, out, n);
}

int up_bs_dec_to_hex(char* s, int cap, int* len, int* caret) {
    int lo, hi, hex, dg, n;
    char out[24];
    if (!nearest(s, *len, *caret, 0, &lo, &hi, &hex, &dg) || dg > lo) { /* a negative number has no "$" form */
        return 0;
    }
    out[0] = '$';
    n = 1 + format(parse(s, dg, hi, 10), 16, out + 1);
    return put_number(s, cap, len, caret, lo, hi, out, n);
}

int up_bs_word_start(const char* s, int pos) {
    while (pos > 0 && s[pos - 1] != ' ' && s[pos - 1] != '"' && s[pos - 1] != '=') {
        pos--;
    }
    return pos;
}

int up_bs_filename_start(const char* s, int pos) {
    int a = up_bs_word_start(s, pos), i;
    for (i = a; i < pos; i++) {
        if (s[i] == ':') {
            return a;
        }
    }
    return UP_BS_VOLUME;
}

int up_bs_part_start(const char* s, int start, int pos) {
    int i;
    for (i = pos; i > start && s[i - 1] != ':' && s[i - 1] != '/'; i--) {
    }
    return i;
}

int up_bs_prefix(const char* name, const char* part, int n) {
    int i;
    for (i = 0; i < n; i++) {
        unsigned char a = (unsigned char)name[i], b = (unsigned char)part[i];
        if (a == 0 || (a != b && !(is_alpha(a) && (a | 0x20) == (b | 0x20)))) {
            return 0;
        }
    }
    return 1;
}
