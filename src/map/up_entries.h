/* MUI List entry model on a plain pointer array (UP-List's MUIM_List_* methods). Pure: no allocation, no Amiga calls, host-tested
 * (tests/mui_list_entries_test.c). The caller owns the array and grows it before a put; the active index is kept on its entry. */
#ifndef UP_ENTRIES_H
#define UP_ENTRIES_H

/* > 0 when a sorts after b (MUI CompareHook sign). */
typedef long (*up_ent_cmp_fn)(void* ctx, void* a, void* b);

/* Index for an insert at MUI pos: >= 0 (past the end = bottom), -1 Active, -2 Sorted (after equal entries), -3 Bottom. */
long up_ent_inspos(void* const* ent, long n, long active, long pos, void* e, up_ent_cmp_fn cmp, void* ctx);
/* Put e at index at (0..n); the active index follows its entry. */
void up_ent_put(void** ent, long* n, long* active, long at, void* e);
/* Take the entry at index at out and return it (NULL when out of range); active past it moves up, a removed active stays clamped. */
void* up_ent_take(void** ent, long* n, long* active, long at);
/* Move the entry at from to index to (both 0..n-1); the active index follows its entry. */
void up_ent_move(void** ent, long n, long* active, long from, long to);
/* Stable insertion sort; the active index follows its entry. */
void up_ent_sort(void** ent, long n, long* active, up_ent_cmp_fn cmp, void* ctx);
/* Resolve a MUIV_List_Move/Exchange position: >= 0 as is, -1 Active, 0 Top, -2 Bottom, -3 Next of base, -4 Previous of base.
 * Returns -1 when the result is outside 0..n-1. */
long up_ent_pos(long p, long n, long active, long base);

/* A hook caller in the CallHookPkt(hook, object, message) shape; the class passes a wrapper around CallHookPkt. */
typedef unsigned long (*up_hook_fn)(void* hook, void* object, void* message);
/* Call a MUI CompareHook for "a after b": the hook gets entry1 in A1 (the message) and entry2 in A2 (the object). */
long up_ent_hook_cmp(up_hook_fn call, void* hook, void* a, void* b);
/* Columns a DisplayHook may fill: MUI and NList allow 64 (NList DISPLAY_ARRAY_MAX), whatever the list draws. */
#define UP_ENT_DISP_COLS 64
/* Call a DisplayHook for row (array[-1] = row, e NULL = title row) into a full-size array and return column col,
 * NULL when the hook left it empty or col is outside 0..UP_ENT_DISP_COLS-1. */
const char* up_ent_disp_col(up_hook_fn call, void* hook, long row, void* e, long col);

/* Id map of n rows of stride words: {foreign id, own id, ...}. Returns the own id of a foreign id; with self, an own id given
 * maps to itself. 0 when the id is not in the table. UP-NList and UP-NListtree translate their ids through it. */
unsigned long up_ent_idmap(const unsigned long* t, long n, long stride, unsigned long id, int self);

#endif
