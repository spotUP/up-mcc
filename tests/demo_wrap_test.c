/* Host test of the UP-Demo requester text wrap (UPDEMO-DIALOGS): no line of an EasyRequest text passes the screen's columns,
 * so the requester stays narrower than a 640 px screen and its Ok button stays centred and on screen. */
#include <stdio.h>
#include <string.h>
#include "../demo/demo_wrap.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static int longest(const char* s) {
    int best = 0, n = 0;
    for (; *s; s++) {
        n = *s == '\n' ? 0 : n + 1;
        best = n > best ? n : best;
    }
    return best;
}

int main(void) {
    char out[1024];
    const char* missing = "These classes did not open: UP-Button UP-Text UP-Panel UP-Tabs UP-Balance UP-Slider UP-Progress UP-Cycle UP-Field\n"
                          "Install the UP-MCC classes (UP-<name>.mcc) in MUI:Libs/mui and up-mcc.library in LIBS:, then start again.";
    demo_wrap(missing, out, sizeof out, 60);
    CHECK(longest(out) <= 60); /* was 118 columns unwrapped: wider than 640 px in topaz 8 */
    CHECK(strstr(out, "UP-Button") != NULL && strstr(out, "start again.") != NULL); /* no word lost */
    CHECK(strstr(out, "\n ") == NULL); /* no line starts with a space */

    demo_wrap("short\ntext", out, sizeof out, 60);
    CHECK(strcmp(out, "short\ntext") == 0); /* fitting text unchanged */

    demo_wrap("abcdefghijklmnop", out, sizeof out, 8);
    CHECK(strcmp(out, "abcdefgh\nijklmnop") == 0); /* an overlong word is cut */

    demo_wrap("one two three", out, 6, 60);
    CHECK(strcmp(out, "one t") == 0); /* bounded by the buffer */
    printf(fails ? "demo-wrap: FAIL\n" : "demo-wrap: OK\n");
    return fails != 0;
}
