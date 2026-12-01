/* See up_entries.h. Behaviour follows Zune list.c (MUIM_List_Insert/Remove/Move/Exchange/Sort). */
#include "map/up_entries.h"

#include <stdint.h>
#include <string.h>

long up_ent_inspos(void* const* ent, long n, long active, long pos, void* e, up_ent_cmp_fn cmp, void* ctx) {
    long i = 0;
    if (pos == -2) { /* Sorted: after every entry that does not sort after e */
        while (i < n && cmp != NULL && cmp(ctx, ent[i], e) <= 0) {
            i++;
        }
        return cmp != NULL ? i : n;
    }
    if (pos == -1) {
        return active >= 0 && active < n ? active : n;
    }
    return pos < 0 || pos > n ? n : pos;
}

void up_ent_put(void** ent, long* n, long* active, long at, void* e) {
    memmove(&ent[at + 1], &ent[at], (size_t)(*n - at) * sizeof *ent);
    ent[at] = e;
    (*n)++;
    if (*active >= at) {
        (*active)++;
    }
}

void* up_ent_take(void** ent, long* n, long* active, long at) {
    void* e;
    if (at < 0 || at >= *n) {
        return NULL;
    }
    e = ent[at];
    memmove(&ent[at], &ent[at + 1], (size_t)(*n - at - 1) * sizeof *ent);
    (*n)--;
    if (*active > at || *active >= *n) { /* MUI keeps the row index; the last row removed moves it up, an empty list gives -1 */
        (*active)--;
    }
    return e;
}

void up_ent_move(void** ent, long n, long* active, long from, long to) {
    void* e;
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) {
        return;
    }
    e = ent[from];
    if (from < to) {
        memmove(&ent[from], &ent[from + 1], (size_t)(to - from) * sizeof *ent);
    } else {
        memmove(&ent[to + 1], &ent[to], (size_t)(from - to) * sizeof *ent);
    }
    ent[to] = e;
    if (*active == from) {
        *active = to;
    } else if (from < *active && *active <= to) {
        (*active)--;
    } else if (to <= *active && *active < from) {
        (*active)++;
    }
}

void up_ent_sort(void** ent, long n, long* active, up_ent_cmp_fn cmp, void* ctx) {
    long i, j;
    void* key = *active >= 0 && *active < n ? ent[*active] : NULL;
    for (i = 1; i < n; i++) {
        void* e = ent[i];
        for (j = i; j > 0 && cmp(ctx, ent[j - 1], e) > 0; j--) {
            ent[j] = ent[j - 1];
        }
        ent[j] = e;
    }
    for (i = 0; key != NULL && i < n; i++) {
        if (ent[i] == key) {
            *active = i;
            break;
        }
    }
}

long up_ent_pos(long p, long n, long active, long base) {
    switch (p) {
    case -1: p = active; break;
    case -2: p = n - 1; break;
    case -3: p = base + 1; break;
    case -4: p = base - 1; break;
    }
    return p >= 0 && p < n ? p : -1;
}

long up_ent_hook_cmp(up_hook_fn call, void* hook, void* a, void* b) {
    return (long)call(hook, b, a);
}

const char* up_ent_disp_col(up_hook_fn call, void* hook, long row, void* e, long col) {
    char* slot[UP_ENT_DISP_COLS + 1];
    memset(slot, 0, sizeof slot);
    slot[0] = (char*)(intptr_t)row;
    call(hook, slot + 1, e);
    return col >= 0 && col < UP_ENT_DISP_COLS ? slot[1 + col] : NULL;
}

unsigned long up_ent_idmap(const unsigned long* t, long n, long stride, unsigned long id, int self) {
    long i;
    for (i = 0; i < n; i++, t += stride) {
        if (t[0] == id || (self && t[1] == id)) return t[1];
    }
    return 0;
}
