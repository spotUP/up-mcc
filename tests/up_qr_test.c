/* Host test of the UP-Qrcode encoder (map/up_qr.c): format word, Reed-Solomon check bytes (syndromes zero), version choice,
 * finder, timing and dark module, all 40 versions at all 4 levels, codeword round trip through a reader. A phone scan of the drawn code stays the end check. */
#include <stdio.h>
#include <string.h>
#include "map/up_qr.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

/* codeword polynomial (data then check bytes) evaluated at a^k: zero for every k < n when the check bytes are right */
static unsigned char syndrome(const unsigned char* cw, int len, int k) {
    unsigned char a = 1, s = 0;
    for (int i = 0; i < k; i++) {
        a = up_qr_gf_mul(a, 2);
    }
    for (int i = 0; i < len; i++) {
        s = up_qr_gf_mul(s, a) ^ cw[i];
    }
    return s;
}

/* reads the 15 bit format word back from the copy around the top left finder */
static unsigned read_format(const unsigned char* m, int side) {
    unsigned f = 0;
    int i;
    for (i = 0; i <= 5; i++) f |= (unsigned)m[i * side + 8] << i;
    f |= (unsigned)m[7 * side + 8] << 6;
    f |= (unsigned)m[8 * side + 8] << 7;
    f |= (unsigned)m[8 * side + 7] << 8;
    for (i = 9; i < 15; i++) f |= (unsigned)m[8 * side + 14 - i] << i;
    return f;
}

static unsigned char buf[UP_QR_BUF];
static char big[UP_QR_MAX_BYTES + 2];

/* Reads the codewords back like a scanner: a function map built here from ISO 18004 (finders with separators and format
 * areas, timing, alignment, version areas), unmask, zigzag, de-interleave; every block's syndromes must then be zero and the
 * first data byte must carry the byte mode header. */
static unsigned char fnmap[UP_QR_MAX_SIDE * UP_QR_MAX_SIDE];
static unsigned char cwb[4000], blk[200];
static void fn_rect(int side, int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            if (x >= 0 && y >= 0 && x < side && y < side) fnmap[y * side + x] = 1;
}
static int check_blocks(const unsigned char* m, int side, int mask, int nb, int el, int raw) {
    int bit = 0, ok = 1, nshort = nb - raw % nb, slen = raw / nb, v = (side - 17) / 4;
    memset(fnmap, 0, sizeof fnmap);
    fn_rect(side, 0, 0, 9, 9);            /* finder, separator, format */
    fn_rect(side, side - 8, 0, 8, 9);
    fn_rect(side, 0, side - 8, 9, 8);
    fn_rect(side, 6, 0, 1, side);         /* timing */
    fn_rect(side, 0, 6, side, 1);
    if (v >= 2) {                         /* alignment centres from table E.1 rule */
        int n = v / 7 + 2, step = v == 32 ? 26 : (v * 4 + n * 2 + 1) / (n * 2 - 2) * 2, pos[7];
        pos[0] = 6;
        for (int i = n - 1, p = side - 7; i >= 1; i--, p -= step) pos[i] = p;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (!((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)))
                    fn_rect(side, pos[i] - 2, pos[j] - 2, 5, 5);
    }
    if (v >= 7) {
        fn_rect(side, side - 11, 0, 3, 6);
        fn_rect(side, 0, side - 11, 6, 3);
    }
    memset(cwb, 0, sizeof cwb);
    for (int right = side - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < side; vert++) {
            for (int j = 0; j < 2; j++) {
                int x = right - j, up = ((right + 1) & 2) == 0, y = up ? side - 1 - vert : vert, d;
                int mb;
                if (fnmap[y * side + x] || bit >= raw * 8) continue;
                switch (mask) {
                case 0: mb = (x + y) % 2 == 0; break;
                case 1: mb = y % 2 == 0; break;
                case 2: mb = x % 3 == 0; break;
                case 3: mb = (x + y) % 3 == 0; break;
                case 4: mb = (x / 3 + y / 2) % 2 == 0; break;
                case 5: mb = x * y % 2 + x * y % 3 == 0; break;
                case 6: mb = (x * y % 2 + x * y % 3) % 2 == 0; break;
                default: mb = ((x + y) % 2 + x * y % 3) % 2 == 0; break;
                }
                d = m[y * side + x] ^ mb;
                cwb[bit >> 3] |= (unsigned char)(d << (7 - (bit & 7)));
                bit++;
            }
        }
    }
    ok &= bit == raw * 8;
    for (int b = 0; b < nb; b++) { /* gather block b: data column i from position i*nb + b (short blocks skip the last column) */
        int dl = slen - el + (b < nshort ? 0 : 1), n = 0, pos;
        for (int i = 0; i < dl; i++) {
            pos = i < slen - el ? i * nb + b : (slen - el) * nb + (b - nshort);
            blk[n++] = cwb[pos];
        }
        for (int i = 0; i < el; i++) blk[n++] = cwb[(raw - el * nb) + i * nb + b];
        for (int k = 0; k < el; k++) ok &= syndrome(blk, n, k) == 0;
        if (b == 0) ok &= (blk[0] >> 4) == 4;
    }
    return ok;
}

int main(void) {
    unsigned char* m = buf;
    unsigned char cw[64];
    int side, e, v;
    CHECK(up_qr_format_bits(UP_QR_ECC_L, 0) == 0x77C4u); /* level L, mask 0: 111011111000100 */
    CHECK(up_qr_format_bits(UP_QR_ECC_M, 0) == 0x5412u); /* level M, mask 0: data 0, mask pattern only */
    CHECK(up_qr_format_bits(UP_QR_ECC_H, 7) == 0x083Bu);
    CHECK(up_qr_gf_mul(0x80, 2) == 0x1D);
    for (int i = 0; i < 19; i++) {
        cw[i] = (unsigned char)(i * 37 + 5);
    }
    up_qr_rs(cw, 19, 30, cw + 19);
    for (int k = 0; k < 30; k++) {
        CHECK(syndrome(cw, 49, k) == 0);
    }
    /* capacities of ISO 18004 table 7 (byte mode) */
    CHECK(up_qr_capacity(1, UP_QR_ECC_L) == 17 && up_qr_capacity(1, UP_QR_ECC_H) == 7);
    CHECK(up_qr_capacity(5, UP_QR_ECC_L) == 106 && up_qr_capacity(10, UP_QR_ECC_M) == 213);
    CHECK(up_qr_capacity(40, UP_QR_ECC_L) == 2953 && up_qr_capacity(40, UP_QR_ECC_M) == 2331);
    CHECK(up_qr_capacity(40, UP_QR_ECC_Q) == 1663 && up_qr_capacity(40, UP_QR_ECC_H) == 1273);
    CHECK(up_qr_encode("HELLO", 5, UP_QR_ECC_L, m) == 21);
    CHECK(up_qr_encode("https://uprough.net/", 20, UP_QR_ECC_L, m) == 25);
    memset(big, 'a', sizeof big);
    CHECK(up_qr_encode(big, 106, UP_QR_ECC_L, m) == 37);
    CHECK(up_qr_encode(big, UP_QR_MAX_BYTES, UP_QR_ECC_L, m) == 177);
    CHECK(up_qr_encode(big, UP_QR_MAX_BYTES + 1, UP_QR_ECC_L, m) == 0);
    CHECK(up_qr_encode(big, 1273, UP_QR_ECC_H, m) == 177 && up_qr_encode(big, 1274, UP_QR_ECC_H, m) == 0);
    for (e = 0; e < 4; e++) { /* every version and level: size, finders, timing, dark module, format word, only 0/1 */
        for (v = 1; v <= 40; v++) {
            int cap = up_qr_capacity(v, e), mask, ok = 1;
            side = up_qr_encode(big, cap, e, m);
            CHECK(side == 17 + 4 * v);
            if (side != 17 + 4 * v) continue;
            CHECK(m[0] == 1 && m[3 * side + 3] == 1 && m[side + 1] == 0 && m[7] == 0 && m[side - 1] == 1 && m[(side - 1) * side] == 1);
            for (int i = 8; i < side - 8; i++) ok &= m[6 * side + i] == (i % 2 == 0) && m[i * side + 6] == (i % 2 == 0);
            CHECK(ok);
            CHECK(m[(side - 8) * side + 8] == 1);
            for (mask = 0; mask < 8 && read_format(m, side) != up_qr_format_bits(e, mask); mask++) {
            }
            CHECK(mask < 8);
            for (int i = 0; i < side * side; i++) ok &= m[i] <= 1;
            CHECK(ok);
            if (v >= 7) { /* version word, bottom left copy: bit i at (i/3, side-11+i%3) */
                unsigned got = 0;
                for (int i = 0; i < 18; i++) got |= (unsigned)m[(side - 11 + i % 3) * side + i / 3] << i;
                CHECK((got >> 12) == (unsigned)v);
                if (v == 7) CHECK(got == 0x07C94u);
            }
        }
    }
    { /* codeword round trip on versions with short and long blocks at every level */
        static const int vs[] = {1, 5, 7, 10, 21, 32, 40};
        for (e = 0; e < 4; e++) {
            for (int k = 0; k < 7; k++) {
                int vv = vs[k], len = up_qr_capacity(vv, e) - 3, mk = (vv + e) % 8, raw, nb, el;
                for (int i = 0; i < len; i++) big[i] = (char)('A' + (i * 7 + e) % 26);
                side = up_qr_encode_ex(big, len, e, mk, m);
                up_qr_blocks(vv, e, &nb, &el, &raw);
                CHECK(check_blocks(m, side, mk, nb, el, raw));
            }
        }
    }
    side = up_qr_encode_ex("UP", 2, UP_QR_ECC_M, 3, m);
    CHECK(read_format(m, side) == up_qr_format_bits(UP_QR_ECC_M, 3));
    if (fails == 0) {
        printf("up_qr_test: OK\n");
    }
    return fails != 0;
}
