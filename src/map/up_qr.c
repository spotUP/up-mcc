/* UP-Qrcode encoder, after the structure of Project Nayuki's QR Code generator (MIT): see src/map/up_qr.h. */
#include "map/up_qr.h"

#include <string.h>

/* ISO 18004 table 9, per level L, M, Q, H and version 1..40: check codewords per block and block count */
static const unsigned char g_ecc_per_block[4][41] = {
    {0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28, 28, 28, 30, 30, 26, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28},
    {0, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30, 28, 30, 30, 30, 30, 28, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
    {0, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28, 30, 24, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30},
};
static const unsigned char g_blocks[4][41] = {
    {0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25},
    {0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49},
    {0, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68},
    {0, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81},
};
static const unsigned char g_fmt_ecc[4] = {1, 0, 3, 2}; /* format bits of L, M, Q, H */

#define FN 2 /* module flag while building: function pattern, not data, never masked */

unsigned char up_qr_gf_mul(unsigned char x, unsigned char y) {
    unsigned z = 0;
    for (int i = 7; i >= 0; i--) {
        z = (z << 1) ^ ((z >> 7) * 0x11Du);
        z ^= ((y >> i) & 1u) * x;
    }
    return (unsigned char)z;
}

void up_qr_rs(const unsigned char* data, int len, int n, unsigned char* ecc) {
    unsigned char div[30];
    unsigned char root = 1;
    memset(div, 0, sizeof div);
    div[n - 1] = 1;
    for (int i = 0; i < n; i++) { /* generator (x - a^0)...(x - a^(n-1)), leading term dropped */
        for (int j = 0; j < n; j++) {
            div[j] = up_qr_gf_mul(div[j], root);
            if (j + 1 < n) {
                div[j] ^= div[j + 1];
            }
        }
        root = up_qr_gf_mul(root, 0x02);
    }
    memset(ecc, 0, (size_t)n);
    for (int k = 0; k < len; k++) {
        unsigned char f = data[k] ^ ecc[0];
        memmove(ecc, ecc + 1, (size_t)(n - 1));
        ecc[n - 1] = 0;
        for (int i = 0; i < n; i++) {
            ecc[i] ^= up_qr_gf_mul(div[i], f);
        }
    }
}

unsigned up_qr_format_bits(int ecc, int mask) {
    unsigned data = ((unsigned)g_fmt_ecc[ecc & 3] << 3) | (unsigned)mask;
    unsigned rem = data;
    for (int i = 0; i < 10; i++) {
        rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
    }
    return ((data << 10) | rem) ^ 0x5412u;
}

/* data modules of version v (everything but function patterns, format and version info), in codewords */
static int qr_raw_codewords(int v) {
    int r = (16 * v + 128) * v + 64;
    if (v >= 2) {
        int na = v / 7 + 2;
        r -= (25 * na - 10) * na - 55;
        if (v >= 7) {
            r -= 36;
        }
    }
    return r / 8;
}

static int qr_data_codewords(int v, int ecc) {
    return qr_raw_codewords(v) - g_ecc_per_block[ecc][v] * g_blocks[ecc][v];
}

void up_qr_blocks(int v, int ecc, int* blocks, int* ecc_len, int* raw) {
    *blocks = g_blocks[ecc & 3][v], *ecc_len = g_ecc_per_block[ecc & 3][v], *raw = qr_raw_codewords(v);
}

int up_qr_capacity(int v, int ecc) {
    int bits = qr_data_codewords(v, ecc) * 8 - 4 - (v <= 9 ? 8 : 16); /* mode and character count */
    return bits < 0 ? 0 : bits / 8;
}

/* centres of the alignment patterns on one axis; returns the count */
static int qr_align_pos(int v, unsigned char* pos) {
    int n, step;
    if (v == 1) {
        return 0;
    }
    n = v / 7 + 2;
    step = v == 32 ? 26 : (v * 4 + n * 2 + 1) / (n * 2 - 2) * 2;
    pos[0] = 6;
    for (int i = n - 1, p = v * 4 + 10; i >= 1; i--, p -= step) {
        pos[i] = (unsigned char)p;
    }
    return n;
}

static void qr_fn(unsigned char* m, int side, int x, int y, int dark) {
    if (x >= 0 && y >= 0 && x < side && y < side) {
        m[y * side + x] = (unsigned char)(FN | (dark != 0));
    }
}

static int qr_absmax(int a, int b) {
    a = a < 0 ? -a : a, b = b < 0 ? -b : b;
    return a > b ? a : b;
}

static void qr_format(unsigned char* m, int side, int ecc, int mask) {
    unsigned fmt = up_qr_format_bits(ecc, mask);
    int i;
    for (i = 0; i <= 5; i++) {
        qr_fn(m, side, 8, i, (fmt >> i) & 1);
    }
    qr_fn(m, side, 8, 7, (fmt >> 6) & 1);
    qr_fn(m, side, 8, 8, (fmt >> 7) & 1);
    qr_fn(m, side, 7, 8, (fmt >> 8) & 1);
    for (i = 9; i < 15; i++) {
        qr_fn(m, side, 14 - i, 8, (fmt >> i) & 1);
    }
    for (i = 0; i < 8; i++) {
        qr_fn(m, side, side - 1 - i, 8, (fmt >> i) & 1);
    }
    for (i = 8; i < 15; i++) {
        qr_fn(m, side, 8, side - 15 + i, (fmt >> i) & 1);
    }
    qr_fn(m, side, 8, side - 8, 1); /* dark module */
}

static int qr_mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static void qr_mask(unsigned char* m, int side, int mask) {
    for (int y = 0; y < side; y++) {
        for (int x = 0; x < side; x++) {
            if (!(m[y * side + x] & FN) && qr_mask_bit(mask, x, y)) {
                m[y * side + x] ^= 1;
            }
        }
    }
}

/* ISO 18004 7.8.3 penalty: runs of five or more, 2x2 blocks, finder-like 1011101 with four light on one side, dark balance */
static long qr_penalty(const unsigned char* m, int side) {
    long p = 0;
    int dark = 0, total = side * side, k;
    for (int pass = 0; pass < 2; pass++) { /* rows, then columns */
        for (int a = 0; a < side; a++) {
            int run = 0, prev = -1;
            unsigned win = 0; /* last 11 modules of the line */
            for (int b = 0; b < side; b++) {
                int c = (pass == 0 ? m[a * side + b] : m[b * side + a]) & 1;
                if (c == prev) {
                    run++;
                } else {
                    if (run >= 5) {
                        p += 3 + run - 5;
                    }
                    run = 1, prev = c;
                }
                win = ((win << 1) | (unsigned)c) & 0x7FFu;
                if (b >= 10 && (win == 0x5D0u || win == 0x05Du)) { /* 10111010000, 00001011101 */
                    p += 40;
                }
            }
            if (run >= 5) {
                p += 3 + run - 5;
            }
        }
    }
    for (int y = 0; y + 1 < side; y++) {
        for (int x = 0; x + 1 < side; x++) {
            int c = m[y * side + x] & 1;
            if (c == (m[y * side + x + 1] & 1) && c == (m[(y + 1) * side + x] & 1) && c == (m[(y + 1) * side + x + 1] & 1)) {
                p += 3;
            }
        }
    }
    for (int i = 0; i < total; i++) {
        dark += m[i] & 1;
    }
    k = ((dark * 20 - total * 10 < 0 ? total * 10 - dark * 20 : dark * 20 - total * 10) + total - 1) / total - 1;
    return p + 10L * k;
}

int up_qr_encode_ex(const char* text, int len, int ecc, int mask, unsigned char* buf) {
    unsigned char* m = buf;
    unsigned char *dat = buf + UP_QR_MAX_SIDE * UP_QR_MAX_SIDE, *chk = dat + 3706, *cw = chk + 2430;
    unsigned char ap[7];
    int v, side, nd, raw, nb, el, nshort, slen, bit = 0, i, na;
    ecc &= 3;
    for (v = 1; v <= 40 && len > up_qr_capacity(v, ecc); v++) {
    }
    if (len < 0 || v > 40) {
        return 0;
    }
    side = 17 + 4 * v, nd = qr_data_codewords(v, ecc), raw = qr_raw_codewords(v);
    nb = g_blocks[ecc][v], el = g_ecc_per_block[ecc][v];
    memset(dat, 0, (size_t)nd);
#define PUT(val, nbits) for (int b_ = (nbits) - 1; b_ >= 0; b_--, bit++) dat[bit >> 3] |= (unsigned char)((((val) >> b_) & 1u) << (7 - (bit & 7)))
    PUT(4u, 4);
    PUT((unsigned)len, v <= 9 ? 8 : 16);
    for (i = 0; i < len; i++) {
        PUT((unsigned char)text[i], 8);
    }
#undef PUT
    bit += 4;                                    /* terminator (capped by the capacity below) */
    bit = bit > nd * 8 ? nd * 8 : (bit + 7) & ~7; /* to a whole byte */
    for (i = bit >> 3; i < nd; i++) {
        dat[i] = (i - (bit >> 3)) & 1 ? 0x11 : 0xEC;
    }

    /* blocks: the first nshort hold slen - el data codewords, the rest one more; interleave data columns, then check columns */
    nshort = nb - raw % nb, slen = raw / nb;
    for (i = 0, bit = 0; i < nb; i++) {
        int dl = slen - el + (i < nshort ? 0 : 1);
        up_qr_rs(dat + bit, dl, el, chk + i * el);
        bit += dl;
    }
    for (i = 0, bit = 0; i <= slen - el; i++) {
        for (int j = 0; j < nb; j++) {
            int dl = slen - el + (j < nshort ? 0 : 1), start = j * (slen - el) + (j > nshort ? j - nshort : 0);
            if (i < dl) {
                cw[bit++] = dat[start + i];
            }
        }
    }
    for (i = 0; i < el; i++) {
        for (int j = 0; j < nb; j++) {
            cw[bit++] = chk[j * el + i];
        }
    }

    memset(m, 0, (size_t)(side * side));
    for (i = 0; i < side; i++) { /* timing */
        qr_fn(m, side, 6, i, i % 2 == 0);
        qr_fn(m, side, i, 6, i % 2 == 0);
    }
    for (int dy = -4; dy <= 4; dy++) { /* finders with separators */
        for (int dx = -4; dx <= 4; dx++) {
            int d = qr_absmax(dx, dy), dark = d != 2 && d != 4;
            qr_fn(m, side, 3 + dx, 3 + dy, dark);
            qr_fn(m, side, side - 4 + dx, 3 + dy, dark);
            qr_fn(m, side, 3 + dx, side - 4 + dy, dark);
        }
    }
    na = qr_align_pos(v, ap);
    for (i = 0; i < na; i++) {
        for (int j = 0; j < na; j++) {
            if ((i == 0 && j == 0) || (i == 0 && j == na - 1) || (i == na - 1 && j == 0)) {
                continue; /* the finder corners */
            }
            for (int dy = -2; dy <= 2; dy++) {
                for (int dx = -2; dx <= 2; dx++) {
                    qr_fn(m, side, ap[i] + dx, ap[j] + dy, qr_absmax(dx, dy) != 1);
                }
            }
        }
    }
    if (v >= 7) { /* version information, two copies */
        unsigned rem = (unsigned)v, bits;
        for (i = 0; i < 12; i++) {
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25u);
        }
        bits = ((unsigned)v << 12) | rem;
        for (i = 0; i < 18; i++) {
            int a = side - 11 + i % 3, b = i / 3, dk = (bits >> i) & 1;
            qr_fn(m, side, a, b, dk);
            qr_fn(m, side, b, a, dk);
        }
    }
    qr_format(m, side, ecc, 0); /* reserves the format modules; the real word goes in with the mask */

    bit = 0;
    for (int right = side - 1; right >= 1; right -= 2) { /* zigzag, two columns at a time, skipping the timing column */
        if (right == 6) {
            right = 5;
        }
        for (int vert = 0; vert < side; vert++) {
            for (int j = 0; j < 2; j++) {
                int x = right - j, up = ((right + 1) & 2) == 0, y = up ? side - 1 - vert : vert;
                if (!(m[y * side + x] & FN) && bit < raw * 8) {
                    m[y * side + x] = (cw[bit >> 3] >> (7 - (bit & 7))) & 1;
                    bit++;
                }
            }
        }
    }
    if (mask < 0 || mask > 7) {
        long best = -1;
        for (i = 0; i < 8; i++) {
            long p;
            qr_mask(m, side, i);
            qr_format(m, side, ecc, i);
            p = qr_penalty(m, side);
            if (best < 0 || p < best) {
                best = p, mask = i;
            }
            qr_mask(m, side, i); /* XOR again: undone */
        }
    }
    qr_mask(m, side, mask);
    qr_format(m, side, ecc, mask);
    for (i = 0; i < side * side; i++) {
        m[i] &= 1;
    }
    return side;
}

int up_qr_encode(const char* text, int len, int ecc, unsigned char* buf) {
    return up_qr_encode_ex(text, len, ecc, -1, buf);
}
