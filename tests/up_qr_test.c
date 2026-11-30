/* Host test of the UP-Qrcode encoder (map/up_qr.c): format word, Reed-Solomon check bytes (syndromes zero), version choice,
 * finder, timing and dark module. A phone scan of the drawn code stays the end check. */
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

int main(void) {
    unsigned char m[UP_QR_MAX_SIDE * UP_QR_MAX_SIDE];
    unsigned char cw[64];
    char big[200];
    int side;
    CHECK(up_qr_format_bits(0) == 0x77C4u); /* level L, mask 0: 111011111000100 */
    CHECK(up_qr_gf_mul(0x80, 2) == 0x1D);
    for (int i = 0; i < 19; i++) {
        cw[i] = (unsigned char)(i * 37 + 5);
    }
    up_qr_rs(cw, 19, 7, cw + 19);
    for (int k = 0; k < 7; k++) {
        CHECK(syndrome(cw, 26, k) == 0);
    }
    CHECK(up_qr_encode("HELLO", 5, m) == 21);
    CHECK(up_qr_encode("https://uprough.net/", 20, m) == 25); /* 22 bytes needed > 19 of v1 */
    memset(big, 'a', sizeof big);
    CHECK(up_qr_encode(big, UP_QR_MAX_BYTES, m) == 37);
    CHECK(up_qr_encode(big, UP_QR_MAX_BYTES + 1, m) == 0);
    side = up_qr_encode("UP", 2, m);
    CHECK(m[0] == 1 && m[3 * side + 3] == 1 && m[1 * side + 1] == 0 && m[7] == 0);  /* finder ring, centre, separator */
    CHECK(m[6 * side + 8] == 1 && m[6 * side + 9] == 0 && m[(side - 8) * side + 8] == 1); /* timing, dark module */
    if (fails == 0) {
        printf("up_qr_test: OK\n");
    }
    return fails != 0;
}
