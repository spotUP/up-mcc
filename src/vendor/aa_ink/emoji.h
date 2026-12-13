/* up-mcc shim for UP-Term render/emoji.h: only what aa_ink_rule.h uses (see UPSTREAM). */
#ifndef UPMCC_AA_INK_EMOJI_H
#define UPMCC_AA_INK_EMOJI_H
typedef unsigned long vt_u32;
vt_u32 ce_mix(vt_u32 fg, vt_u32 bg, int a);
#endif
