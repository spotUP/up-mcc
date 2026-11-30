/* UP-Qrcode encoder (pure, host tested in tests/up_qr_test.c): byte mode, error correction level L, mask 0, versions 1..5.
 * shortcut: versions 1..5 only (one Reed-Solomon block, no version info): at most UP_QR_MAX_BYTES bytes of text;
 * upgrade to v6+ (block interleave, version info) when an app needs longer payloads. */
#ifndef UP_QR_H
#define UP_QR_H

#define UP_QR_MAX_SIDE 37  /* version 5: 17 + 4 * 5 modules */
#define UP_QR_MAX_BYTES 106 /* version 5-L byte capacity */

/* Encodes len bytes of text into out (side * side modules, row major, 1 = dark). Returns the side, or 0 when too long. */
int up_qr_encode(const char* text, int len, unsigned char out[UP_QR_MAX_SIDE * UP_QR_MAX_SIDE]);
/* Test hooks: the 15 bit format word of level L with mask m; the n Reed-Solomon check bytes of data (n <= 32). */
unsigned up_qr_format_bits(int mask);
void up_qr_rs(const unsigned char* data, int len, int n, unsigned char* ecc);
unsigned char up_qr_gf_mul(unsigned char x, unsigned char y);

#endif
