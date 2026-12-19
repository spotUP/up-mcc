/* The MUIA_Background spec a UP- class holds for one object (see mui_aa_class.h); no Amiga headers, for tests/up_bg_test.c. */
#ifndef MUI_AA_BG_H
#define MUI_AA_BG_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct aa_bg {
    char spec[2][40];
    unsigned char cur; /* 0: never set; 1 or 2: spec[cur - 1] is the one MUI holds */
} aa_bg;

void mui_theme_bg_spec(uint32_t rgb, char* out, size_t cap);

/* Moves b to the face of the theme tok (rgb is only read with a theme); no theme: back to none. 1 when that changed the face. */
static inline int aa_bg_next(aa_bg* b, const uint32_t* tok, uint32_t rgb) {
    char spec[40];
    if (tok == NULL) {
        int had = b->cur != 0;
        b->cur = 0;
        return had;
    }
    mui_theme_bg_spec(rgb, spec, sizeof spec);
    if (b->cur != 0 && strcmp(spec, b->spec[b->cur - 1]) == 0) {
        return 0;
    }
    b->cur = b->cur == 1 ? 2 : 1;
    strcpy(b->spec[b->cur - 1], spec);
    return 1;
}

/* 1 when an OM_SET gives a themed object a MUIA_Background that is not its own face. MUI groups forward OM_SET to their children, so a
 * panel that takes its new face would paint over the faces of the panels inside it, and over those that did not change. */
static inline int aa_bg_foreign(const aa_bg* b, uintptr_t background) {
    return b->cur != 0 && background != (uintptr_t)b->spec[b->cur - 1];
}

#endif
