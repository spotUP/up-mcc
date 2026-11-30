/* UP-Qrcode encoder (pure, host tested in tests/up_qr_test.c): byte mode, versions 1..40, error correction levels L, M, Q, H,
 * Reed-Solomon blocks interleaved, version information from version 7, the mask with the lowest ISO 18004 penalty. */
#ifndef UP_QR_H
#define UP_QR_H

#define UP_QR_ECC_L 0
#define UP_QR_ECC_M 1
#define UP_QR_ECC_Q 2
#define UP_QR_ECC_H 3

#define UP_QR_MAX_SIDE 177   /* version 40: 17 + 4 * 40 modules */
#define UP_QR_MAX_BYTES 2953 /* version 40-L byte capacity */
#define UP_QR_WORK 9842      /* codeword workspace: 3706 data + 2430 check + 3706 interleaved */
#define UP_QR_BUF (UP_QR_MAX_SIDE * UP_QR_MAX_SIDE + UP_QR_WORK) /* bytes the caller hands up_qr_encode */

/* Encodes len bytes of text at level ecc (UP_QR_ECC_*) into buf (UP_QR_BUF bytes; the first side * side are the modules, row
 * major, 1 = dark; the rest is workspace). mask -1 picks the lowest penalty, 0..7 forces one. Returns the side, or 0 when too long. */
int up_qr_encode_ex(const char* text, int len, int ecc, int mask, unsigned char* buf);
int up_qr_encode(const char* text, int len, int ecc, unsigned char* buf);
/* the byte capacity of version v at level ecc (the longest text that fits) */
int up_qr_capacity(int v, int ecc);
/* Test hooks: the 15 bit format word of level ecc with mask m; the n Reed-Solomon check bytes of data (n <= 30). */
unsigned up_qr_format_bits(int ecc, int mask);
void up_qr_rs(const unsigned char* data, int len, int n, unsigned char* ecc);
unsigned char up_qr_gf_mul(unsigned char x, unsigned char y);
/* block layout of version v at level ecc: block count, check codewords per block, all codewords */
void up_qr_blocks(int v, int ecc, int* blocks, int* ecc_len, int* raw);

#endif
