/* I685n (design 2026-11-06-mui-mcc-package.md section 8.4): the one theme store of all processes. The owner is up-mcc.library
 * (and, in the static build, the Selecta plugin): src/map/up_store.c holds the token array and the registry of rethemable objects.
 * The .mcc/.mcp class libraries do not link that file. They link src/map/up_store_client.c, which reaches the same store through
 * the functions of up-mcc.library (the ops table below; the Amiga binding is in lib/classheader.c). */
#ifndef MCC_UP_STORE_H
#define MCC_UP_STORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- owner side (up_store.c) --- */
/* The registry: one node per object that wants a recolour after a theme change. key identifies the node (the object's draw context),
 * obj and app are the MUI object and its application, hook is a struct Hook* the owner pushes to the application's own task. */
int up_registry_attach(void* key, void* obj, void* app, void* hook);
int up_registry_detach(void* key); /* 0, or -1 when key is not attached */
uint32_t up_registry_count(void);
typedef void (*up_registry_visit)(void* user, void* key, void* obj, void* app, void* hook);
/* Calls fn for every node, oldest first, with the registry locked; fn must not attach or detach. The order is part of the contract:
 * children attach before their parents, so a parent is recoloured last and what it paints over its children (the size grip of a root
 * UP-Panel) stays on top. */
void up_registry_each(up_registry_visit fn, void* user);
void up_registry_init(void); /* library open: sets up the lock */
/* Library open (lib/support_lib.c): up_registry_init plus arming the lazy theme load. NO file I/O here (LibInit runs inside
 * OpenLibrary): the ENV theme file is read once, on the first UP_ThemeTokens call from a DOS process. env_path NULL: ENV:UP-MCC/theme. */
void up_lib_init(const char* env_path);
/* OpenMUI theme name (MUICFG_Theme 0x516 of one application, NULL: none) -> that Up Rough theme's tokens, or NULL. Never writes the
 * store (ledger 1786: per application); lib/support_lib.c. up_theme_follow_flush drops the built themes (ENV reload). */
const uint32_t* up_theme_follow_mui(const char* name);
void up_theme_follow_flush(void);
/* The tokens one object draws with: its application's followed Up Rough theme, else the store when it holds a user theme, else
 * NULL (follow the MUI pens). Library draw code (mui_aa_draw.c, UP_DRAW_LIBRARY); class libraries: mui_theme_obj_tokens. */
const uint32_t* up_theme_obj_tokens(void* obj);
/* Live reload: the ENV theme file changed (or appeared, or went) since the last read: UP_ThemeReload, 1. Called from
 * up_theme_follow_mui (MUIM_Setup), never per draw; lib/support_lib.c. */
int up_theme_env_check(void);
/* 1 when the store holds a user theme (ENV:UP-MCC/theme, an app's UP_ThemeLoad or UP_ThemeSetTokens), 0 for built-in tokens or a
 * followed OpenMUI Up Rough theme. With 0 and no Up Rough MUI theme, the draw context takes its colours from the MUI pens. */
int up_theme_user(void);
/* The once flag, under the store lock (up_store.c). arm: pending; take: 1 for exactly one caller while pending, then 0; cancel: an
 * explicit load/reload/set-tokens makes the lazy load moot. pending: 1 while armed and not yet taken. */
void up_store_lazy_arm(void);
int up_store_lazy_pending(void);
int up_store_lazy_take(void);
void up_store_lazy_cancel(void);
void up_registry_free(void); /* library expunge: drops leftover nodes */

/* --- client side (up_store_client.c) --- */
typedef struct up_store_ops {
    const uint32_t* (*tokens)(void);
    int (*set_tokens)(const uint32_t* rgb, uint32_t count);
    int (*attach)(void* key, void* obj, void* app, void* hook);
    int (*detach)(void* key);
    int (*active)(void); /* NULL: always active */
    const uint32_t* (*obj_tokens)(void* obj); /* UP_ThemeObjTokens; NULL: tokens when active, else none */
} up_store_ops;

typedef struct up_store_client {
    const up_store_ops* ops;
    uint32_t calls; /* sentinel: calls that went through the library */
} up_store_client;

void up_store_client_init(up_store_client* c, const up_store_ops* ops);
const uint32_t* up_store_client_tokens(up_store_client* c);
int up_store_client_set(up_store_client* c, const uint32_t* rgb, uint32_t count);
int up_store_client_attach(up_store_client* c, void* key, void* obj, void* app, void* hook);
int up_store_client_detach(up_store_client* c, void* key);
uint32_t up_store_client_calls(const up_store_client* c);

/* The client of the whole library (the class code's mui_theme_tokens and aa_setup go through this one). Bound once at library open. */
void up_store_bind(const up_store_ops* ops);
int up_store_attach(void* key, void* obj, void* app, void* hook);
int up_store_detach(void* key);

#ifdef __cplusplus
}
#endif
#endif
