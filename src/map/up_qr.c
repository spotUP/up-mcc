/* UP-Qrcode encoder, after the structure of Project Nayuki's QR Code generator (MIT): see src/map/up_qr.h. */
#include "map/up_qr.h"

#include <string.h>

/* version 1..5, level L: data codewords and check codewords of the single block */
static const unsigned char g_data_cw[6] = {0, 19, 34, 55, 80, 108};
static const unsigned char g_ecc_cw[6] = {0, 7, 10, 15, 20, 26};

unsigned char up_qr_gf_mul(unsigned char x, unsigned char y) {
    unsigned z = 0;
    for (int i = 7; i >= 0; i--) {
        z = (z << 1) ^ ((z >> 7) * 0x11Du);
        z ^= ((y >> i) & 1u) * x;
    }
    return (unsigned char)z;
}

void up_qr_rs(const unsigned char* data, int len, int n, unsigned char* ecc) {
    unsigned char div[32];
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

unsigned up_qr_format_bits(int mask) {
    unsigned data = (1u << 3) | (unsigned)mask; /* level L = 01 */
    unsigned rem = data;
    for (int i = 0; i < 10; i++) {
        rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
    }
    return ((data << 10) | rem) ^ 0x5412u;
}

typedef struct qr_grid {
    int side;
    unsigned char* m;
    unsigned char fn[UP_QR_MAX_SIDE * UP_QR_MAX_SIDE]; /* function module: not data, not masked */
} qr_grid;

static void qr_fn(qr_grid* g, int x, int y, int dark) {
    if (x >= 0 && y >= 0 && x < g->side && y < g->side) {
        g->m[y * g->side + x] = (unsigned char)(dark != 0);
        g->fn[y * g->side + x] = 1;
    }
}

static int qr_absmax(int a, int b) {
    a = a < 0 ? -a : a, b = b < 0 ? -b : b;
    return a > b ? a : b;
}

int up_qr_encode(const char* text, int len, unsigned char out[UP_QR_MAX_SIDE * UP_QR_MAX_SIDE]) {
    unsigned char cw[134]; /* v5: 108 data + 26 check */
    qr_grid g;
    int v, side, nd, bit = 0, i;
    unsigned fmt;
    for (v = 1; v <= 5 && len + 2 > g_data_cw[v]; v++) { /* 4 bit mode + 8 bit count = 2 bytes of overhead, rounded */
    }
    if (len < 0 || v > 5) {
        return 0;
    }
    side = 17 + 4 * v, nd = g_data_cw[v];
    memset(cw, 0, sizeof cw);
#define PUT(val, nb) for (int b_ = (nb) - 1; b_ >= 0; b_--, bit++) cw[bit >> 3] |= (unsigned char)((((val) >> b_) & 1u) << (7 - (bit & 7)))
    PUT(4u, 4);
    PUT((unsigned)len, 8);
    for (i = 0; i < len; i++) {
        PUT((unsigned char)text[i], 8);
    }
#undef PUT
    bit += 4;                                    /* terminator (capped by the capacity below) */
    bit = bit > nd * 8 ? nd * 8 : (bit + 7) & ~7; /* to a whole byte */
    for (i = bit >> 3; i < nd; i++) {
        cw[i] = (i - (bit >> 3)) & 1 ? 0x11 : 0xEC;
    }
    up_qr_rs(cw, nd, g_ecc_cw[v], cw + nd);

    g.side = side, g.m = out;
    memset(out, 0, (size_t)(side * side));
    memset(g.fn, 0, sizeof g.fn);
    for (i = 0; i < side; i++) { /* timing */
        qr_fn(&g, 6, i, i % 2 == 0);
        qr_fn(&g, i, 6, i % 2 == 0);
    }
    for (int dy = -4; dy <= 4; dy++) { /* finders with separators */
        for (int dx = -4; dx <= 4; dx++) {
            int d = qr_absmax(dx, dy), dark = d != 2 && d != 4;
            qr_fn(&g, 3 + dx, 3 + dy, dark);
            qr_fn(&g, side - 4 + dx, 3 + dy, dark);
            qr_fn(&g, 3 + dx, side - 4 + dy, dark);
        }
    }
    if (v >= 2) { /* the one alignment pattern of versions 2..6 */
        for (int dy = -2; dy <= 2; dy++) {
            for (int dx = -2; dx <= 2; dx++) {
                qr_fn(&g, side - 7 + dx, side - 7 + dy, qr_absmax(dx, dy) != 1);
            }
        }
    }
    fmt = up_qr_format_bits(0);
    for (i = 0; i <= 5; i++) {
        qr_fn(&g, 8, i, (fmt >> i) & 1);
    }
    qr_fn(&g, 8, 7, (fmt >> 6) & 1);
    qr_fn(&g, 8, 8, (fmt >> 7) & 1);
    qr_fn(&g, 7, 8, (fmt >> 8) & 1);
    for (i = 9; i < 15; i++) {
        qr_fn(&g, 14 - i, 8, (fmt >> i) & 1);
    }
    for (i = 0; i < 8; i++) {
        qr_fn(&g, side - 1 - i, 8, (fmt >> i) & 1);
    }
    for (i = 8; i < 15; i++) {
        qr_fn(&g, 8, side - 15 + i, (fmt >> i) & 1);
    }
    qr_fn(&g, 8, side - 8, 1); /* dark module */

    bit = 0;
    for (int right = side - 1; right >= 1; right -= 2) { /* zigzag, two columns at a time, skipping the timing column */
        if (right == 6) {
            right = 5;
        }
        for (int vert = 0; vert < side; vert++) {
            for (int j = 0; j < 2; j++) {
                int x = right - j, up = ((right + 1) & 2) == 0, y = up ? side - 1 - vert : vert;
                if (!g.fn[y * side + x] && bit < (nd + g_ecc_cw[v]) * 8) {
                    out[y * side + x] = (cw[bit >> 3] >> (7 - (bit & 7))) & 1;
                    bit++;
                }
            }
        }
    }
    for (int y = 0; y < side; y++) { /* mask 0 */
        for (int x = 0; x < side; x++) {
            if (!g.fn[y * side + x] && (x + y) % 2 == 0) {
                out[y * side + x] ^= 1;
            }
        }
    }
    return side;
}
