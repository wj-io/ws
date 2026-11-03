#include "library.h"
#include "lauxlib.h"
#ifdef WS_LUALIB_TEST_FIXTURE
extern const WsLuaLibrary ws_lualib_registry[];
extern const size_t ws_lualib_registry_count;
#else
#include "ws_lualib_registry.h"
#endif

#include <stdint.h>
#include <string.h>

static unsigned char cache_key;
static unsigned char active_key;
static unsigned char loading_key;

const WsLuaLibrary *ws_lualib_find(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < ws_lualib_registry_count; ++i) {
        if (!strcmp(name, ws_lualib_registry[i].name))
            return &ws_lualib_registry[i];
    }
    return NULL;
}

int ws_lualib_contains(const char *name, void *context) {
    (void)context;
    return ws_lualib_find(name) != NULL;
}

const WsLoaderLibrarySource *ws_lualib_source_lookup(const char *path,
                                                     void *context) {
    (void)context;
    if (!path) return NULL;
    for (size_t i = 0; i < ws_lualib_registry_count; ++i) {
        const WsLoaderLibrarySource *source = ws_lualib_registry[i].source;
        if (source && (!strcmp(path, source->chunk_tag) ||
                       !strcmp(path, source->path) ||
                       !strcmp(path, source->executable_path)))
            return source;
    }
    return NULL;
}

static int valid_profile(unsigned profile) {
    const unsigned all = WS_LUALIB_SERVER | WS_LUALIB_TEST | WS_LUALIB_RUN |
                         WS_LUALIB_GEN | WS_LUALIB_CONFIG;
    return profile && !(profile & (profile - 1)) && !(profile & ~all);
}

/* The active slot is allocated before any factory can run. Subsequent writes
 * and cleanup only replace existing keys and therefore cannot allocate. */
static int push_cache(lua_State *L) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &cache_key);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        /* lua_newtable can run finalizers. A finalizer may have required a
         * library and installed its own cache while this table was allocated.
         * Reuse that published cache instead of losing its exports/state. */
        lua_rawgetp(L, LUA_REGISTRYINDEX, &cache_key);
        if (lua_istable(L, -1)) {
            lua_remove(L, -2);
            return lua_gettop(L);
        }
        lua_pop(L, 1);
        lua_pushboolean(L, 0);
        lua_rawsetp(L, -2, &active_key);
        lua_pushvalue(L, -1);
        lua_rawsetp(L, LUA_REGISTRYINDEX, &cache_key);
    }
    return lua_gettop(L);
}

static int factory(lua_State *L) {
    const WsLuaLibrary *library = lua_touserdata(L, 1);
    lua_settop(L, 0);
    if (library->open) {
        lua_pushcfunction(L, library->open);
    } else if (library->source) {
        const WsLoaderLibrarySource *source = library->source;
        if (luaL_loadbufferx(L, (const char *)source->source,
                             source->source_size, source->chunk_tag, "t") != LUA_OK)
            return lua_error(L);
    } else {
        return luaL_error(L, "LUALIB_REGISTRY_INVALID: %s", library->name);
    }
    lua_pushstring(L, library->name);
    lua_pushstring(L, library->source ? library->source->executable_path : ":linked:");
    /* No continuation: an attempt to yield from initialization is an error,
     * caught by the enclosing protected factory call and removed from cache. */
    lua_call(L, 2, 1);
    return 1;
}

int ws_lualib_require(lua_State *L, const char *name, unsigned profile) {
    const WsLuaLibrary *library = ws_lualib_find(name);
    if (!library) return 0;
    if (!valid_profile(profile) || !(library->profiles & profile))
        return luaL_error(L, "LUALIB_PROFILE_FORBIDDEN: %s", name);

    luaL_checkstack(L, 8, "embedded library require");
    int cache = push_cache(L);
    lua_rawgetp(L, cache, library);
    if (!lua_isnil(L, -1)) {
        if (lua_islightuserdata(L, -1) &&
            lua_touserdata(L, -1) == &loading_key)
            return luaL_error(L, "CIRCULAR_REQUIRE: %s", name);
        lua_remove(L, cache);
        return 1;
    }
    lua_pop(L, 1);

    lua_rawgetp(L, cache, &active_key);
    const WsLuaLibrary *previous = lua_touserdata(L, -1);
    lua_pop(L, 1);
    /* Reserve this key before publishing a loading marker. A table-growth OOM
     * cannot strand a marker that would poison a later pcall(require) retry. */
    lua_pushboolean(L, 0);
    lua_rawsetp(L, cache, library);
    lua_pushlightuserdata(L, &loading_key);
    lua_rawsetp(L, cache, library);
    lua_pushlightuserdata(L, (void *)library);
    lua_rawsetp(L, cache, &active_key);
    lua_pushcfunction(L, factory);
    lua_pushlightuserdata(L, (void *)library);
    int status = lua_pcall(L, 1, 1, 0);
    if (previous) lua_pushlightuserdata(L, (void *)previous);
    else lua_pushboolean(L, 0);
    lua_rawsetp(L, cache, &active_key);
    if (status != LUA_OK) {
        lua_pushnil(L);
        lua_rawsetp(L, cache, library);
        lua_remove(L, cache);
        return lua_error(L);
    }
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_rawsetp(L, cache, library);
    lua_remove(L, cache);
    return 1;
}

int ws_lualib_is_caller(lua_State *L) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &cache_key);
    int active = 0;
    if (lua_istable(L, -1)) {
        lua_rawgetp(L, -1, &active_key);
        active = lua_islightuserdata(L, -1);
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    if (active) return 1;
    lua_Debug frame;
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "S", &frame)) return 0;
        if (!strcmp(frame.what, "C")) continue;
        /* As in the source loader, never borrow a more distant Lua caller's
         * identity after encountering a different/unknown nearest Lua frame. */
        return ws_lualib_source_lookup(frame.source, NULL) != NULL;
    }
    return 0;
}

int ws_lualib_loader_require(lua_State *L, const char *name, void *context) {
    int found = ws_lualib_require(L, name, (unsigned)(uintptr_t)context);
    if (!found && ws_lualib_is_caller(L))
        return luaL_error(L, "LUALIB_IMPORT_FORBIDDEN: %s", name);
    return found;
}
