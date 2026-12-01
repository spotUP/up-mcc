/* up_entries: the MUI List entry model behind UP-List's MUIM_List_* (insert, remove, sort, active tracking). */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "map/up_entries.h"

static int fails;
#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            printf("[ERROR] %s:%d %s\n", __FILE__, __LINE__, #c);        \
            fails++;                                                     \
        }                                                                \
    } while (0)

static long cmp_str(void* ctx, void* a, void* b) {
    (void)ctx;
    return strcmp((const char*)a, (const char*)b);
}

static int is(void** ent, long n, const char* want) { /* entries joined by spaces */
    char buf[64] = "";
    long i;
    for (i = 0; i < n; i++) {
        strcat(buf, i ? " " : "");
        strcat(buf, (const char*)ent[i]);
    }
    return strcmp(buf, want) == 0;
}

/* A CompareHook as MUI calls it: object = entry2, message = entry1, returns entry1 vs entry2. */
static unsigned long fake_cmp_hook(void* hook, void* object, void* message) {
    (void)hook;
    return (unsigned long)(long)strcmp((const char*)message, (const char*)object);
}
static long cmp_hook(void* ctx, void* a, void* b) { return up_ent_hook_cmp(fake_cmp_hook, ctx, a, b); }

/* A DisplayHook that fills every column MUI allows: column k = names[k % 4], array[-1] must hold the row. */
static long disp_row;
static unsigned long fake_disp_hook(void* hook, void* object, void* message) {
    static const char* names[] = {"w", "x", "y", "z"};
    char** arr = object;
    int k;
    (void)hook;
    (void)message;
    disp_row = (long)(intptr_t)arr[-1];
    for (k = 0; k < UP_ENT_DISP_COLS; k++) {
        arr[k] = (char*)names[k % 4];
    }
    return 0;
}

int main(void) {
    void* ent[16];
    long n = 0, act = -1;
    up_ent_put(ent, &n, &act, up_ent_inspos(ent, n, act, -3, "b", NULL, NULL), "b");
    up_ent_put(ent, &n, &act, up_ent_inspos(ent, n, act, 0, "d", NULL, NULL), "d");
    up_ent_put(ent, &n, &act, up_ent_inspos(ent, n, act, 99, "a", NULL, NULL), "a");
    CHECK(is(ent, n, "d b a") && act == -1);
    act = 1; /* b */
    up_ent_put(ent, &n, &act, up_ent_inspos(ent, n, act, -1, "c", NULL, NULL), "c"); /* Insert_Active: before the active entry */
    CHECK(is(ent, n, "d c b a") && act == 2 && strcmp((const char*)ent[act], "b") == 0);
    up_ent_sort(ent, n, &act, cmp_str, NULL);
    CHECK(is(ent, n, "a b c d") && act == 1);
    up_ent_put(ent, &n, &act, up_ent_inspos(ent, n, act, -2, "bb", cmp_str, NULL), "bb"); /* Sorted */
    CHECK(is(ent, n, "a b bb c d") && act == 1);
    CHECK(strcmp((const char*)up_ent_take(ent, &n, &act, 0), "a") == 0 && is(ent, n, "b bb c d") && act == 0);
    up_ent_move(ent, n, &act, 0, up_ent_pos(-2, n, act, 0)); /* Move active to Bottom */
    CHECK(is(ent, n, "bb c d b") && act == 3);
    CHECK(up_ent_pos(-3, n, act, 3) == -1 && up_ent_pos(-4, n, act, 3) == 2 && up_ent_pos(-1, n, act, 0) == 3);
    CHECK(up_ent_take(ent, &n, &act, 3) != NULL && act == 2); /* removing the last, active row moves active up */
    CHECK(up_ent_take(ent, &n, &act, 9) == NULL && n == 3);
    while (n > 0) {
        up_ent_take(ent, &n, &act, 0);
    }
    CHECK(act == -1);
    { /* a CompareHook through up_ent_hook_cmp sorts ascending (UP-NList used to call it reversed) */
        void* h[4];
        long hn = 0, ha = -1;
        const char* in[] = {"c", "a", "d", "b"};
        int k;
        CHECK(up_ent_hook_cmp(fake_cmp_hook, NULL, "b", "a") > 0);
        for (k = 0; k < 4; k++) {
            up_ent_put(h, &hn, &ha, up_ent_inspos(h, hn, ha, -2, (void*)in[k], cmp_hook, NULL), (void*)in[k]);
        }
        CHECK(is(h, hn, "a b c d"));
        up_ent_move(h, hn, &ha, 0, 3);
        up_ent_sort(h, hn, &ha, cmp_hook, NULL);
        CHECK(is(h, hn, "a b c d"));
    }
    /* a hook filling all 64 columns stays inside the array; columns past it read as NULL */
    CHECK(strcmp(up_ent_disp_col(fake_disp_hook, NULL, 7, "e", 63), "z") == 0 && disp_row == 7);
    CHECK(up_ent_disp_col(fake_disp_hook, NULL, -1, NULL, 70) == NULL && disp_row == -1);
    CHECK(up_ent_disp_col(fake_disp_hook, NULL, 0, "e", -1) == NULL);
    { /* id maps (UP-NList, UP-NListtree): foreign id to own id, own id to itself only with self, unknown id 0; stride skips the size */
        static const unsigned long m[][3] = {{0xfec81101UL, 0x8002001eUL, 4}, {0xfec81103UL, 0x80020011UL, 6}};
        CHECK(up_ent_idmap(m[0], 2, 3, 0xfec81103UL, 0) == 0x80020011UL);
        CHECK(up_ent_idmap(m[0], 2, 3, 0x8002001eUL, 0) == 0);
        CHECK(up_ent_idmap(m[0], 2, 3, 0x8002001eUL, 1) == 0x8002001eUL);
        CHECK(up_ent_idmap(m[0], 2, 3, 4, 1) == 0 && up_ent_idmap(m[0], 2, 3, 0xfec81102UL, 1) == 0);
    }
    printf(fails ? "[ERROR] mui_list_entries\n" : "[OK] mui_list_entries\n");
    return fails != 0;
}
