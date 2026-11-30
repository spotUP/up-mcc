/* Host test of the BetterString edit actions (map/up_bsedit.c) behind UP-Field MUIM_BetterString_DoAction and the Amiga keys. */
#include <stdio.h>
#include <string.h>
#include "map/up_bsedit.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static char buf[64];
static int len, caret;
static void load(const char* s, int c) { strcpy(buf, s); len = (int)strlen(s); caret = c; }

int main(void) {
    load("abC d", 0);
    CHECK(up_bs_toggle_case(buf, len, &caret) && strcmp(buf, "AbC d") == 0 && caret == 1);
    load("abC d", 3);
    CHECK(!up_bs_toggle_case(buf, len, &caret) && caret == 4); /* space: no change, moves on */
    load("hello World", 1);
    CHECK(up_bs_toggle_case_word(buf, len, &caret) && strcmp(buf, "hELLO World") == 0 && caret == 6);

    load("x=9 y", 0);
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, 1) && strcmp(buf, "x=10 y") == 0);
    load("a -1", 4);
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, 1) && strcmp(buf, "a 0") == 0);
    load("0", 0);
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, -1) && strcmp(buf, "-1") == 0);
    load("$0F", 0);
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, 1) && strcmp(buf, "$10") == 0);
    load("0xff", 0);
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, 1) && strcmp(buf, "0x100") == 0);
    load("abc", 0);
    CHECK(!up_bs_incdec(buf, sizeof buf, &len, &caret, 1));
    load("1 and 200", 7); /* nearest to the caret wins */
    CHECK(up_bs_incdec(buf, sizeof buf, &len, &caret, 1) && strcmp(buf, "1 and 201") == 0);

    load("v=$FF", 3);
    CHECK(up_bs_hex_to_dec(buf, sizeof buf, &len, &caret) && strcmp(buf, "v=255") == 0);
    load("0x10", 1);
    CHECK(up_bs_hex_to_dec(buf, sizeof buf, &len, &caret) && strcmp(buf, "16") == 0);
    load("ff", 1);
    CHECK(up_bs_hex_to_dec(buf, sizeof buf, &len, &caret) && strcmp(buf, "255") == 0);
    load("255 x", 0);
    CHECK(up_bs_dec_to_hex(buf, sizeof buf, &len, &caret) && strcmp(buf, "$FF x") == 0);
    load("-5", 0);
    CHECK(!up_bs_dec_to_hex(buf, sizeof buf, &len, &caret));

    CHECK(up_bs_filename_start("copy Work:foo", 13) == 5);
    CHECK(up_bs_filename_start("copy Wo", 7) == UP_BS_VOLUME);
    CHECK(up_bs_filename_start("\"DH0:a b", 6) == 1);
    CHECK(up_bs_part_start("Work:dir/fi", 0, 11) == 9);
    CHECK(up_bs_part_start("Work:", 0, 5) == 5);
    CHECK(up_bs_prefix("Devs", "dE", 2) && !up_bs_prefix("Devs", "dx", 2) && !up_bs_prefix("D", "De", 2));
    CHECK(up_bs_word_start("cd Wo", 5) == 3 && up_bs_word_start("Wo", 2) == 0 && up_bs_word_start("a ", 2) == 2);

    load("abcdef", 0);
    len = 6;
    CHECK(up_bs_replace(buf, 8, &len, 1, 2, "XYZ", 3) == 2 && strcmp(buf, "aXYcdef") == 0); /* cut to the 7 byte cap */
    printf(fails ? "up_bsedit_test: %d failures\n" : "up_bsedit_test: ok\n", fails);
    return fails != 0;
}
