#ifndef WS_LUALIB_LIBRARY_H
#define WS_LUALIB_LIBRARY_H

#include <stddef.h>
#include "lua.h"
#include "loader/loader.h"

/* Build-time allowlist profiles. Exactly one profile is selected per resolver.
 * Configuration use is opt-in; the default catalog mask is the other four. */
enum WsLuaLibraryProfile {
    WS_LUALIB_SERVER = 1u,
    WS_LUALIB_TEST = 2u,
    WS_LUALIB_RUN = 4u,
    WS_LUALIB_GEN = 8u,
    WS_LUALIB_CONFIG = 16u
};

/* Generated immutable catalog entry. open and source are mutually exclusive.
 * C open follows luaopen_x: receives the name and virtual loader-data string,
 * returns its export; nil/no export becomes true. Initialization cannot yield.
 * Native code is trusted and linked against the current WS/Lua ABI. */
typedef struct WsLuaLibrary {
    const char *name;
    unsigned profiles;
    lua_CFunction open;
    const WsLoaderLibrarySource *source;
} WsLuaLibrary;

/* Borrowed immutable descriptor, or NULL. No allocation/Lua execution. */
const WsLuaLibrary *ws_lualib_find(const char *name);
/* VM-local lazy require. 1 pushes exactly one cached export; 0 means unknown
 * with unchanged stack. Raises for denied profile, cycle, initialization error
 * or OOM. profile is exactly one WsLuaLibraryProfile bit. Never sets globals. */
int ws_lualib_require(lua_State *L, const char *name, unsigned profile);
/* Loader adapters. context is (void *)(uintptr_t)profile, not an owned object.
 * Unknown imports during C/Lua factory execution are denied rather than using
 * the application caller's project permissions. */
int ws_lualib_loader_require(lua_State *L, const char *name, void *context);
/* Nonallocating catalog-name probe. Does not check a profile or initialize. */
int ws_lualib_contains(const char *name, void *context);
const WsLoaderLibrarySource *ws_lualib_source_lookup(const char *path_or_tag,
                                                     void *context);
/* True inside a library factory or when the nearest Lua caller is embedded
 * library code. Read-only/nonallocating; used by trusted configuration require
 * to prevent a library falling back to filesystem searchers. */
int ws_lualib_is_caller(lua_State *L);

#endif
