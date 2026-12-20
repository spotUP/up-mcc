/* Shared parts of the UP-Field and UP-TextArea own editors (Amiga only): the clipboard (clipboard.device unit 0, FTXT through
 * mui_ftxt.c) and the flat field frame paint. The pure caret, selection and buffer maths is in mui_text_lines.c (host tested). */
#ifndef MUI_AAEDIT_H
#define MUI_AAEDIT_H

#include "map/mui_aa.h"
#include "mui_aa_draw.h"

/* Write n bytes of s to the clipboard as FTXT CHRS. Failure (no device, no memory) is silent. */
void aaedit_clip_put(const char* s, int n);
/* Read the clip text into out (cap bytes, NUL terminated). Returns its length, 0 when empty, not text, or on failure. */
int aaedit_clip_get(char* out, int cap);
char* aaedit_clip_get_all(int* len); /* whole clip, AllocVec'd, FreeVec it; NULL when empty */
void aaedit_clip_write(const unsigned char* b, int n); /* raw IFF onto the clipboard */
unsigned char* aaedit_clip_read(int* len);            /* raw IFF, AllocVec'd, NULL when empty */
char* aaedit_clip_text(const unsigned char* b, int n, int* len); /* plain FTXT text of raw IFF b, as aaedit_clip_get_all */
/* Paint the field box (l, t, w, h) from a mui_aa_field_plan: parent colour in the corners, each ring once, the face once, then the
 * low-colour outline. Every pixel of the box is painted, nothing outside it. */
void aaedit_frame(aa_ctx* aa, struct RastPort* rp, int l, int t, int w, int h, const mui_aa_check_op_t* ops, int n);

/* The one character a key-down IDCMP_RAWKEY maps to through the default keymap (keymap.library, opened per call), or -1 for a key
 * up, a key that maps to none or several characters, or no keymap.library. The Amiga keys are left out of the mapping; the caller
 * still sees them in im->Qualifier. Why the editors need it: they ask for IDCMP_RAWKEY only. With IDCMP_VANILLAKEY in the window
 * mask too, Intuition sends each key that maps to exactly one character as VANILLAKEY and no longer as RAWKEY, to the whole window:
 * one field, focused or not, took Esc (raw 0x45) and Tab from every other object on real MUI. OpenMUI strips VANILLAKEY from the
 * mask (its window.c ChangeEvents). */
struct IntuiMessage;
int aaedit_map_key(const struct IntuiMessage* im);

/* 1 for a press of Tab, with or without Shift. OpenMUI's window moves the activation on Tab and then offers the same key to the object
 * that is active by then, so a class that takes Tab as input must leave out the one it was activated with. */
int aaedit_is_tab(const struct IntuiMessage* im);

#endif
