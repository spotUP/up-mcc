/* aa_bg_next: when a theme change moves the face of an open object, and which buffer MUI is given. */
#include "class/mui_aa_bg.h"

#include <assert.h>

int main(void) {
    static const uint32_t tok[1] = {0};
    aa_bg b = {{{0}}, 0};
    char old[40];

    assert(!aa_bg_foreign(&b, 1)); /* never themed: takes any background */
    assert(!aa_bg_next(&b, NULL, 0) && b.cur == 0); /* never themed: nothing to give back */
    assert(aa_bg_next(&b, tok, 0x1E1E24) && b.cur == 1);
    assert(!aa_bg_next(&b, tok, 0x1E1E24) && b.cur == 1);
    strcpy(old, b.spec[0]);
    assert(aa_bg_next(&b, tok, 0x8C8C8C) && b.cur == 2); /* the string MUI still holds stays as it was */
    assert(strcmp(b.spec[0], old) == 0 && strcmp(b.spec[1], old) != 0);
    assert(aa_bg_foreign(&b, (uintptr_t)b.spec[0]) && !aa_bg_foreign(&b, (uintptr_t)b.spec[1])); /* themed: only its own face */
    assert(aa_bg_next(&b, NULL, 0) && b.cur == 0); /* theme off: once */
    assert(!aa_bg_next(&b, NULL, 0));
    assert(aa_bg_next(&b, tok, 0x8C8C8C) && b.cur != 0); /* and on again with the same colour */
    return 0;
}
