/* BetterString.mcc edit actions for UP-Field (pure, host tested in tests/up_bsedit_test.c): toggle case, nearest number up and
 * down, hexadecimal and decimal conversion, the start of the file name under the caret, completion prefix match. The text is one
 * line of len bytes in a buffer of cap bytes (NUL kept); caret is a byte offset. Every edit returns 1 when the text changed. */
#ifndef UP_BSEDIT_H
#define UP_BSEDIT_H

#define UP_BS_VOLUME (-1) /* MUIR_BetterString_FileNameStart_Volume */

/* Amiga+g: toggles the letter at the caret and moves past it */
int up_bs_toggle_case(char* s, int len, int* caret);
/* Amiga+G: toggles from the caret to the start of the next word; the caret ends there */
int up_bs_toggle_case_word(char* s, int len, int* caret);
/* Amiga+i / Amiga+d: adds delta to the number nearest the caret ("$1F" and "0x1f" stay hexadecimal, "-3" keeps its sign) */
int up_bs_incdec(char* s, int cap, int* len, int* caret, long delta);
/* Amiga+#: the hexadecimal number at the caret ("$1F", "0x1F", or a run of hex digits) becomes decimal */
int up_bs_hex_to_dec(char* s, int cap, int* len, int* caret);
/* Amiga+$: the decimal number nearest the caret becomes "$" and upper case hexadecimal (the Amiga notation) */
int up_bs_dec_to_hex(char* s, int cap, int* len, int* caret);
/* MUIM_BetterString_FileNameStart default: the start of the path under the caret (after the last space or quote before it), or
 * UP_BS_VOLUME when that word has no ':' yet (complete a volume or assign name) */
int up_bs_filename_start(const char* s, int pos);
/* the start of the word under the caret: after the last space, quote or '=' before pos */
int up_bs_word_start(const char* s, int pos);
/* the byte offset where the last path part of s[start..pos) begins (after the last ':' or '/') */
int up_bs_part_start(const char* s, int start, int pos);
/* 1 when name starts with the n bytes of part, ASCII case ignored (AmigaDOS names) */
int up_bs_prefix(const char* name, const char* part, int n);
/* replaces s[lo..hi) by n bytes of t, cut to fit cap - 1; returns the bytes put */
int up_bs_replace(char* s, int cap, int* len, int lo, int hi, const char* t, int n);

#endif
