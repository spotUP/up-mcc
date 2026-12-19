/* I685j: the pure half of the UP-MCC.mcp prefs page (prefs/up_prefs.c). Maps the theme tokens to the values of the page's gadgets
 * and back, so the mapping is host-testable and the MUI class holds only gadget plumbing. Pure C99. */
#ifndef UP_PREFS_MAP_H
#define UP_PREFS_MAP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The page's values: four colour string gadgets ("RRGGBB", upper case) and the corner radius slider. */
typedef struct up_prefs_gadgets {
    char accent[12];
    char surface[12];
    char text[12];
    char background[12];
    int radius;
} up_prefs_gadgets;

/* tokens: SEL_GUI_TOKEN_COUNT entries (UPTOK order). */
void up_prefs_tokens_to_gadgets(const uint32_t* tokens, up_prefs_gadgets* g);
/* Writes the gadget values over *tokens (other tokens stay). A colour is 6 hex digits, optionally with a 0x or # prefix, any case;
 * radius is clamped to the token range. Returns 0, or -1 with *tokens untouched when a colour string is not valid. */
int up_prefs_gadgets_to_tokens(const up_prefs_gadgets* g, uint32_t* tokens);

/* What an accepted page does with the theme files. follow: the "Follow MUI palette" checkmark now;
 * saved_follow: its state when the page was loaded or last saved (checked = no theme file); edited: colours, radius or antialias
 * differ from the loaded/saved values. Only the checkmark deletes the files; with it off any colours are written, the built-in
 * ones included; an untouched page changes nothing (MUI calls GadgetsToConfig for every opened page), unless unsaved: the theme in
 * use comes from an earlier Use, so a Save now makes it permanent. */
typedef enum up_prefs_save { UP_PREFS_SAVE_NONE, UP_PREFS_SAVE_DELETE, UP_PREFS_SAVE_WRITE } up_prefs_save;
up_prefs_save up_prefs_save_action(int follow, int saved_follow, int edited, int unsaved);

/* Which theme files an edit reaches, from where the host program wrote the page's receipt: a bit set, 0 after Cancel. */
#define UP_PREFS_TO_ENV 1
#define UP_PREFS_TO_ENVARC 2
int up_prefs_commit_targets(int receipt_in_env, int receipt_in_envarc);
/* 1 when buf holds the bytes of key at any offset. */
int up_prefs_has_bytes(const void* buf, size_t len, const void* key, size_t key_len);

#ifdef __cplusplus
}
#endif
#endif
