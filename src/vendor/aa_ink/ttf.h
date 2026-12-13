/* up-mcc shim for UP-Term render/ttf.h: only what aa_ink.c uses (see UPSTREAM). */
#ifndef UPMCC_AA_INK_TTF_H
#define UPMCC_AA_INK_TTF_H
void ttf_threshold_at(const unsigned char *cov, int w, int h, unsigned char *mask, int bpr, int level);
#endif
