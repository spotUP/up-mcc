/* vendored from Selecta tests/ui/mcc_lib_init_test.c at 679ff5fc; Selecta will consume this repo, not the reverse */
/* I685t: up-mcc.library applies the ENV:UP-MCC/theme tokens lazily: library open (up_lib_init) only arms, the first token read from a
 * client (UP_ThemeTokens) loads the file once, with no UP_ThemeReload call. Host: the same lib/support_lib.c through sel_mcc_static;
 * the ENV file is a path argument. Without the lazy load the first read sees the dark defaults and this fails. */
#include "map/mui_theme.h"
#include "map/up_store.h"

#include <mcc/up.h>

#include <selecta/uimodel/theme.h>

#include <stdio.h>
#include <string.h>
#include <utime.h>

#define CHECK(c, ...)                                  \
    do {                                               \
        if (!(c)) {                                    \
            fprintf(stderr, "FAIL line %d: ", __LINE__); \
            fprintf(stderr, __VA_ARGS__);              \
            fprintf(stderr, "\n");                     \
            return 1;                                  \
        }                                              \
    } while (0)

int main(int argc, char** argv) {
    txt_theme def, light;
    uint32_t before[SEL_GUI_TOKEN_COUNT];
    CHECK(argc == 2, "usage: mcc_lib_init_test <Light.theme>");
    txt_theme_default(&def);
    txt_theme_default(&light);
    CHECK(mui_theme_load(&light, NULL, argv[1]) == 1, "cannot load %s", argv[1]);
    CHECK(memcmp(def.token, light.token, sizeof def.token) != 0, "Light equals the defaults: test proves nothing");

    /* armed but not yet read: library open did no file I/O, the store still holds the defaults (read through the store, not
     * UP_ThemeTokens, which is the lazy trigger) */
    up_lib_init(argv[1]);
    CHECK(memcmp(mui_theme_tokens(), def.token, sizeof def.token) == 0, "up_lib_init touched the store (file I/O at open)");
    CHECK(up_store_lazy_pending() == 1, "up_lib_init did not arm the lazy load");

    /* the first token read from a client: ENV tokens in force, no UP_ThemeReload / UP_ThemeLoad before it */
    memcpy(before, UP_ThemeTokens(), sizeof before);
    CHECK(memcmp(before, light.token, sizeof light.token) == 0, "first token read does not see the ENV theme tokens");
    CHECK(mui_theme_requests() == 0, "lazy load counted as a theme request");
    CHECK(up_store_lazy_pending() == 0, "once flag not set after the first read");

    /* once: a later change of the store is not undone by another read */
    mui_theme_tokens_set(def.token);
    CHECK(memcmp(UP_ThemeTokens(), def.token, sizeof def.token) == 0, "second read reloaded the file");

    /* an explicit reload makes the pending lazy load moot (missing ENV file: the defaults) */
    up_lib_init("/nonexistent/i685t/theme");
    CHECK(UP_ThemeReload() == 0, "reload failed");
    CHECK(up_store_lazy_pending() == 0, "UP_ThemeReload did not set the once flag");
    CHECK(memcmp(UP_ThemeTokens(), def.token, sizeof def.token) == 0, "missing ENV file did not give the defaults");
    /* any installed theme file is the user's theme, even Dark.theme, which equals the built-in tokens (owner 2026-12-14): the
     * classes draw its colours, not the MUI pens (mui_aa_draw.c) */
    up_lib_init(argv[1]);
    CHECK(up_theme_user() == 1, "Light theme file not a user theme");
    {
        char dark[1024];
        const char* slash = strrchr(argv[1], '/');
        snprintf(dark, sizeof dark, "%.*sDark.theme", slash != NULL ? (int)(slash - argv[1] + 1) : 0, argv[1]);
        up_lib_init(dark);
        CHECK(up_theme_user() == 1 && UP_ThemeActive() == 1, "Dark.theme (equal to the defaults) not a user theme");
        CHECK(UP_ThemeTokens()[SEL_GUI_TOKEN_SURFACE] == 0x1E1E24, "Dark surface not in force");
        CHECK(UP_ThemeTokens()[SEL_GUI_TOKEN_FIELD] == 0x16161B, "Dark field not in force");
        CHECK(UP_ThemeReload() == 0 && up_theme_user() == 1, "UP_ThemeReload dropped Dark.theme as user theme");
    }
    /* live reload (4.0.1): the ENV file changed after the first read is picked up at the next setup (up_theme_env_check, run by
     * up_theme_follow_mui); removing it goes back to follow mode (no user theme, built-in tokens) */
    {
        char lt[4096], dt[4096];
        const char* path = "mcc_lib_init_live.theme";
        int nl = txt_theme_write(&light, lt, sizeof lt), nd = txt_theme_write(&def, dt, sizeof dt);
        FILE* f;
        /* host stamp is size + mtime in seconds and the texts have equal size: each write gets its own mtime (utime) */
        struct utimbuf ut;
        CHECK(nl > 0 && nd > 0, "cannot write the theme texts");
        CHECK((f = fopen(path, "w")) != NULL, "cannot write %s", path);
        fwrite(lt, 1, (size_t)nl, f);
        fclose(f);
        ut.actime = ut.modtime = 1000;
        utime(path, &ut);
        up_lib_init(path);
        CHECK(memcmp(UP_ThemeTokens(), light.token, sizeof light.token) == 0, "live: first read does not see Light");
        CHECK(up_theme_env_check() == 0, "live: unchanged file reloaded");
        CHECK((f = fopen(path, "w")) != NULL, "cannot rewrite %s", path);
        fwrite(dt, 1, (size_t)nd, f);
        fclose(f);
        ut.actime = ut.modtime = 2000;
        utime(path, &ut);
        CHECK(up_theme_env_check() == 1, "live: changed file not noticed");
        /* the prefs page's Test: tokens in memory survive a window open, and a reload brings the file's theme back */
        {
            uint32_t file_tok[SEL_GUI_TOKEN_COUNT];
            const ULONG preview[1] = {0x123456u};
            memcpy(file_tok, UP_ThemeTokens(), sizeof file_tok);
            CHECK(UP_ThemeSetTokens(preview, 1) == 0 && up_theme_env_check() == 0 && UP_ThemeTokens()[0] == 0x123456u,
                  "preview: lost at the next window open");
            CHECK(UP_ThemeSetTokens(NULL, 0) == 0 && up_theme_env_check() == 0 && up_theme_user() == 0, "preview: follow MUI lost");
            CHECK(UP_ThemeReload() == 0 && up_theme_user() == 1 && memcmp(file_tok, UP_ThemeTokens(), sizeof file_tok) == 0,
                  "preview: reload did not restore the file's theme");
        }
        CHECK(memcmp(UP_ThemeTokens(), def.token, sizeof def.token) == 0, "live: changed file not in the store");
        CHECK(up_theme_user() == 1, "live: a file equal to the defaults is no user theme");
        CHECK(up_theme_env_check() == 0, "live: reload did not record the new stamp");
        CHECK((f = fopen(path, "w")) != NULL, "cannot rewrite %s", path);
        fwrite(lt, 1, (size_t)nl, f);
        fclose(f);
        ut.actime = ut.modtime = 3000;
        utime(path, &ut);
        CHECK(up_theme_follow_mui(NULL) == 0, "live: follow_mui with no MUI theme");
        CHECK(memcmp(UP_ThemeTokens(), light.token, sizeof light.token) == 0, "live: setup path (follow_mui) did not reload");
        CHECK(UP_ThemeActive() == 1, "live: rewritten Light not active");
        remove(path);
        CHECK(up_theme_env_check() == 1, "live: removed file not noticed");
        CHECK(up_theme_user() == 0 && UP_ThemeActive() == 0, "live: removed file did not return to follow mode");
        CHECK(memcmp(UP_ThemeTokens(), def.token, sizeof def.token) == 0, "live: removed file left the old tokens");
        CHECK(up_theme_env_check() == 0, "live: missing file reloaded twice");
    }
    printf("mcc-lib-init OK\n");
    return 0;
}
