#ifndef WS_LOADER_H
#define WS_LOADER_H

#include <stddef.h>
#include "lua.h"

/* A loader owns one immutable source capture and belongs to one Lua VM.
 * Keep it alive until that VM (including its coroutines) has been closed.
 * The first implementation captures the whole configured source root.
 */
typedef struct WsLoader WsLoader;
typedef int (*WsNativeRequire)(lua_State *L, const char *name, void *context);

WsLoader *ws_loader_create(const char *root, const char *definition,
                           char *error, size_t error_capacity);
void ws_loader_destroy(WsLoader *loader);
void ws_loader_set_native(WsLoader *loader, WsNativeRequire resolver,
                          void *context);
void ws_loader_install(lua_State *L, WsLoader *loader);

/* Success pushes exactly one entry export. Failure pushes an error string.
 * Returns LUA_OK or a Lua error status. relative_path is source-root relative.
 * Entries must belong to loader's definition, and may not be public scripts.
 */
int ws_loader_load_entry(lua_State *L, WsLoader *loader,
                          const char *relative_path);

const char *ws_loader_error(const WsLoader *loader);
const char *ws_loader_root(const WsLoader *loader);
/* Map an exact captured chunk tag to its source-root-relative filename.
 * The borrowed string lives until loader destruction; NULL means unknown.
 * Read-only, does not allocate or call Lua. */
const char *ws_loader_source_path(const WsLoader *loader, const char *source_tag);
size_t ws_loader_source_count(const WsLoader *loader);
size_t ws_loader_source_bytes(const WsLoader *loader);

#endif
