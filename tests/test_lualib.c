#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _XOPEN_SOURCE 700
#include "lualib/library.h"
#include "lauxlib.h"
#include "lualib.h"
#include "lgc.h"
#include "lstate.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int opens, failures, false_opens;

static int open_counter(lua_State *L) {
    assert(!strcmp(luaL_checkstring(L, 1), "fixture.counter"));
    assert(!strcmp(luaL_checkstring(L, 2), ":linked:"));
    lua_newtable(L);
    lua_pushinteger(L, ++opens);
    lua_setfield(L, -2, "opened");
    return 1;
}
static int open_retry(lua_State *L) {
    if (!failures++) return luaL_error(L, "FIRST_OPEN_FAILED");
    lua_newtable(L);
    return 1;
}
static int open_false(lua_State *L) {
    ++false_opens;
    lua_pushboolean(L, 0);
    return 1;
}
static int open_empty(lua_State *L) { (void)L; return 0; }
static int open_borrow(lua_State *L) {
    lua_getglobal(L, "require");
    lua_pushliteral(L, "secret");
    lua_call(L, 1, 1);
    return 1;
}

#define ALL (WS_LUALIB_SERVER | WS_LUALIB_TEST | WS_LUALIB_RUN | WS_LUALIB_GEN)
#define SOURCE(label, path_, text_) \
    static const unsigned char label##_text[] = text_; \
    static const WsLoaderLibrarySource label = { \
        "@lualib/" path_ ".lua", "lualib/" path_ ".lua", \
        "lualib/" path_ ".lua", label##_text, sizeof label##_text - 1, \
        NULL, 0, NULL, 0 }
SOURCE(dependent, "dependent", "local dep=require('fixture.counter'); return {dep=dep}");
SOURCE(cycle_a, "cycle_a", "return require('fixture.cycle_b')");
SOURCE(cycle_b, "cycle_b", "return require('fixture.cycle_a')");
SOURCE(yielding, "yielding", "coroutine.yield('bad'); return {}");
SOURCE(private, "private", "return {steal=function() return require('secret') end}");
SOURCE(builtin, "builtin", "return {value=require('ws.fixture').value}");
SOURCE(big, "big", "return {data=string.rep('new-data',1000), nested={one=1,two=2}}");
static const unsigned char mapped_lua[] = "return {\n value=7,\n}\n";
static const unsigned char mapped_ws[] = "local type Count=integer\nreturn {\n value=7,\n}\n";
static const uint32_t mapped_lines[] = {2, 3, 4, 0};
static const WsLoaderLibrarySource mapped = {
    "@lualib/mapped.lua", "lualib/mapped.ws", "lualib/mapped.lua",
    mapped_lua, sizeof mapped_lua - 1, mapped_ws, sizeof mapped_ws - 1,
    mapped_lines, sizeof mapped_lines / sizeof mapped_lines[0]
};

const WsLuaLibrary ws_lualib_registry[] = {
    {"fixture.counter", ALL, open_counter, NULL},
    {"fixture.server", WS_LUALIB_SERVER, open_empty, NULL},
    {"fixture.retry", ALL, open_retry, NULL},
    {"fixture.false", ALL, open_false, NULL},
    {"fixture.nil", ALL, open_empty, NULL},
    {"fixture.borrow", ALL, open_borrow, NULL},
    {"fixture.dependent", ALL, NULL, &dependent},
    {"fixture.cycle_a", ALL, NULL, &cycle_a},
    {"fixture.cycle_b", ALL, NULL, &cycle_b},
    {"fixture.yielding", ALL, NULL, &yielding},
    {"fixture.private", ALL, NULL, &private},
    {"fixture.builtin", ALL, NULL, &builtin},
    {"fixture.mapped", ALL, NULL, &mapped},
    {"fixture.big", ALL, NULL, &big},
};
const size_t ws_lualib_registry_count = sizeof ws_lualib_registry / sizeof ws_lualib_registry[0];

static const char *request_name;
static unsigned request_profile = WS_LUALIB_SERVER;
static int request(lua_State *L) {
    int before = lua_gettop(L);
    int found = ws_lualib_require(L, request_name, request_profile);
    assert(lua_gettop(L) == before + found);
    return found;
}
static int require_ok(lua_State *L, const char *name, unsigned profile) {
    int before = lua_gettop(L);
    request_name = name;
    request_profile = profile;
    lua_pushcfunction(L, request);
    int status = lua_pcall(L, 0, LUA_MULTRET, 0);
    if (status != LUA_OK) fprintf(stderr, "%s: %s\n", name, lua_tostring(L, -1));
    assert(status == LUA_OK);
    return lua_gettop(L) - before;
}
static void require_error(lua_State *L, const char *name, unsigned profile, const char *error) {
    request_name = name;
    request_profile = profile;
    lua_pushcfunction(L, request);
    assert(lua_pcall(L, 0, 1, 0) != LUA_OK);
    const char *message = lua_tostring(L, -1);
    if (!message || !strstr(message, error)) fprintf(stderr, "%s: expected %s, got %s\n", name, error, message ? message : "<non-string>");
    assert(message && strstr(message, error));
    lua_pop(L, 1);
}
static int builtin_require(lua_State *L, const char *name, void *context) {
    (void)context;
    if (strcmp(name, "ws.fixture")) return 0;
    lua_newtable(L);
    lua_pushinteger(L, 42);
    lua_setfield(L, -2, "value");
    return 1;
}
static lua_State *new_state(WsLoader *loader) {
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    if (loader) {
        ws_loader_set_native(loader, builtin_require, NULL);
        ws_loader_set_library(loader, ws_lualib_loader_require,
                              ws_lualib_contains,
                              ws_lualib_source_lookup,
                              ws_lualib_is_caller,
                              (void *)(uintptr_t)WS_LUALIB_SERVER);
        ws_loader_install(L, loader);
    }
    return L;
}
static void write_file(const char *root, const char *name, const char *text) {
    char path[1024];
    assert(snprintf(path, sizeof path, "%s/%s", root, name) > 0);
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fwrite(text, 1, strlen(text), file) == strlen(text));
    assert(!fclose(file));
}

typedef struct { size_t remaining, bytes; int failing; } Memory;
static void *allocate(void *context, void *old, size_t old_size, size_t size) {
    Memory *memory = context;
    if (!old) old_size = 0;
    if (!size) {
        free(old);
        memory->bytes -= old_size;
        return NULL;
    }
    if (memory->failing && size > old_size) {
        if (!memory->remaining) return NULL;
        --memory->remaining;
    }
    void *result = realloc(old, size);
    if (result) memory->bytes = memory->bytes - old_size + size;
    return result;
}
static void oom_retries(void) {
    for (size_t limit = 0; limit < 80; ++limit) {
        Memory memory = {0};
        lua_State *L = lua_newstate(allocate, &memory, 0);
        assert(L);
        luaL_openlibs(L);
        request_name = "fixture.big";
        request_profile = WS_LUALIB_SERVER;
        lua_pushcfunction(L, request);
        memory.remaining = limit;
        memory.failing = 1;
        int status = lua_pcall(L, 0, 1, 0);
        memory.failing = 0;
        assert(status == LUA_OK || status == LUA_ERRMEM);
        lua_settop(L, 0);
        assert(require_ok(L, "fixture.big", WS_LUALIB_SERVER) == 1);
        assert(lua_istable(L, -1));
        lua_close(L);
        assert(memory.bytes == 0);
    }
}

static unsigned char finalized_export;
static int finalizer_require(lua_State *L) {
    assert(ws_lualib_require(L, "fixture.counter", WS_LUALIB_SERVER) == 1);
    lua_rawsetp(L, LUA_REGISTRYINDEX, &finalized_export);
    return 0;
}
static void cache_creation_reentry(void) {
    lua_State *L = new_state(NULL);
    lua_gc(L, LUA_GCINC);
    lua_newuserdatauv(L, 1, 0);
    lua_newtable(L);
    lua_pushcfunction(L, finalizer_require);
    lua_setfield(L, -2, "__gc");
    lua_setmetatable(L, -2);
    /* Keep the userdata alive through the current GC cycle, then leave it
     * pending at the exact finalization stage. The next lua_newtable's checkGC
     * will reenter require before the outer cache has been published. */
    luaC_runtilstate(L, GCSpause, 1);
    lua_pop(L, 1);
    luaC_runtilstate(L, GCScallfin, 1);
    assert(G(L)->tobefnz);
    luaE_setdebt(G(L), 0);
    int before = opens;
    assert(require_ok(L, "fixture.counter", WS_LUALIB_SERVER) == 1);
    lua_rawgetp(L, LUA_REGISTRYINDEX, &finalized_export);
    assert(lua_rawequal(L, -1, -2));
    assert(opens == before + 1);
    lua_close(L);
}

int main(void) {
    assert(!ws_lualib_find("unknown"));
    assert(ws_lualib_find("fixture.counter"));
    assert(opens == 0);
    lua_State *L = new_state(NULL);
    assert(require_ok(L, "unknown", WS_LUALIB_SERVER) == 0);
    assert(require_ok(L, "fixture.counter", WS_LUALIB_SERVER) == 1);
    assert(opens == 1);
    assert(require_ok(L, "fixture.counter", WS_LUALIB_SERVER) == 1);
    assert(lua_rawequal(L, -1, -2));
    assert(opens == 1);
    lua_settop(L, 0);
    assert(require_ok(L, "fixture.server", WS_LUALIB_SERVER) == 1);
    require_error(L, "fixture.server", WS_LUALIB_CONFIG, "LUALIB_PROFILE_FORBIDDEN");
    require_error(L, "fixture.server", WS_LUALIB_TEST, "LUALIB_PROFILE_FORBIDDEN");
    require_error(L, "fixture.server", 3, "LUALIB_PROFILE_FORBIDDEN");
    lua_settop(L, 0);
    assert(require_ok(L, "fixture.nil", WS_LUALIB_SERVER) == 1);
    assert(lua_isboolean(L, -1) && lua_toboolean(L, -1));
    assert(require_ok(L, "fixture.false", WS_LUALIB_SERVER) == 1);
    assert(lua_isboolean(L, -1) && !lua_toboolean(L, -1));
    assert(require_ok(L, "fixture.false", WS_LUALIB_SERVER) == 1);
    assert(false_opens == 1);
    require_error(L, "fixture.retry", WS_LUALIB_SERVER, "FIRST_OPEN_FAILED");
    assert(require_ok(L, "fixture.retry", WS_LUALIB_SERVER) == 1);
    assert(failures == 2);
    lua_close(L);

    L = new_state(NULL);
    assert(require_ok(L, "fixture.counter", WS_LUALIB_SERVER) == 1);
    assert(opens == 2);
    lua_close(L);

    char root[] = "/tmp/ws-lualib-XXXXXX";
    assert(mkdtemp(root));
    write_file(root, "package.wd", "return {module='app'}");
    write_file(root, "secret.lua", "return {private=true}");
    char directory[1024];
    assert(snprintf(directory, sizeof directory, "%s/fixture", root) > 0);
    assert(!mkdir(directory, 0700));
    write_file(root, "fixture/counter.lua", "return {shadow=true}");
    char collision[1024], tag_collision[1024];
    assert(snprintf(collision, sizeof collision, "%s/lualib", root) > 0);
    assert(!mkdir(collision, 0700));
    write_file(root, "lualib/mapped.lua", "return {project=true}\n");
    assert(snprintf(tag_collision, sizeof tag_collision, "%s/@lualib", root) > 0);
    assert(!mkdir(tag_collision, 0700));
    write_file(root, "@lualib/mapped.lua", "return {tag_project=true}\n");
    write_file(root, "main.lua", "local lib=require('fixture.private'); local secret=require('secret'); return {lib=lib,secret=secret,conflict=function() return require('fixture.counter') end}");
    char error[1024];
    WsLoader *loader = ws_loader_create(root, "app", error, sizeof error);
    assert(loader);
    L = new_state(loader);
    assert(ws_loader_load_entry(L, loader, "main.lua") == LUA_OK);
    int before_opens = opens;
    lua_getfield(L, -1, "conflict");
    assert(lua_pcall(L, 0, 1, 0) != LUA_OK);
    assert(strstr(lua_tostring(L, -1), "LUALIB_NAME_CONFLICT"));
    assert(opens == before_opens);
    lua_pop(L, 1);
    lua_getfield(L, -1, "lib");
    lua_getfield(L, -1, "steal");
    /* Native require owns package.loaded: a previously loaded export is
     * returned without entering the WS library-caller boundary again. */
    assert(lua_pcall(L, 0, 1, 0) == LUA_OK);
    lua_getfield(L, -1, "private");
    assert(lua_toboolean(L, -1));
    lua_pop(L, 2);
    assert(luaL_dostring(L, "package.loaded.secret = nil") == LUA_OK);
    lua_getfield(L, -1, "steal");
    assert(lua_pcall(L, 0, 1, 0) != LUA_OK);
    assert(strstr(lua_tostring(L, -1), "LUALIB_IMPORT_FORBIDDEN"));
    lua_settop(L, 0);
    require_error(L, "fixture.borrow", WS_LUALIB_SERVER, "LUALIB_IMPORT_FORBIDDEN");
    require_error(L, "fixture.cycle_a", WS_LUALIB_SERVER, "CIRCULAR_REQUIRE");
    require_error(L, "fixture.cycle_a", WS_LUALIB_SERVER, "CIRCULAR_REQUIRE");
    require_error(L, "fixture.yielding", WS_LUALIB_SERVER, "yield");
    require_error(L, "fixture.yielding", WS_LUALIB_SERVER, "yield");
    assert(require_ok(L, "fixture.dependent", WS_LUALIB_SERVER) == 1);
    assert(require_ok(L, "fixture.builtin", WS_LUALIB_SERVER) == 1);
    lua_getfield(L, -1, "value");
    assert(lua_tointeger(L, -1) == 42);
    size_t size;
    assert(!strcmp(ws_loader_source_path(loader, mapped.chunk_tag), mapped.chunk_tag));
    assert(!strcmp(ws_loader_display_relative(loader, mapped.chunk_tag), mapped.path));
    const char *source = ws_loader_display_content(loader, mapped.chunk_tag, &size);
    assert(size == mapped.original_size && !memcmp(source, mapped.original, size));
    assert(ws_loader_display_line(loader, mapped.chunk_tag, 1) == 2);
    assert(ws_loader_display_line(loader, mapped.chunk_tag, 4) == 0);
    assert(ws_loader_display_line(loader, mapped.chunk_tag, 999) == 0);
    assert(ws_loader_has_source_map(loader, mapped.path));
    assert(!ws_loader_source_line_exists(loader, mapped.path, 1));
    assert(ws_loader_source_line_exists(loader, mapped.path, 3));
    /* Library-to-project conversion must retain the exact tag: the project
     * deliberately has the same relative executable filename. */
    const char *exact = ws_loader_source_path(loader, mapped.chunk_tag);
    assert(ws_loader_display_line(loader, exact, 1) == 2);
    source = ws_loader_source_content(loader, exact, &size);
    assert(size == mapped.source_size && !memcmp(source, mapped.source, size));
    assert(ws_loader_load_entry(L, loader, "lualib/mapped.lua") == LUA_OK);
    lua_getfield(L, -1, "project");
    assert(lua_toboolean(L, -1));
    char project_tag[1200];
    assert(snprintf(project_tag, sizeof project_tag, "@ws:%" PRIxPTR ":%s/@lualib/mapped.lua",
                    (uintptr_t)loader, ws_loader_root(loader)) > 0);
    exact = ws_loader_source_path(loader, project_tag);
    assert(exact && !strcmp(exact, project_tag));
    assert(ws_loader_display_line(loader, exact, 1) == 1);
    assert(ws_loader_load_entry(L, loader, "@lualib/mapped.lua") == LUA_OK);
    lua_getfield(L, -1, "tag_project");
    assert(lua_toboolean(L, -1));
    lua_close(L);
    ws_loader_destroy(loader);
    const char *names[] = {"package.wd", "main.lua", "secret.lua", "fixture/counter.lua",
                          "lualib/mapped.lua", "@lualib/mapped.lua"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        char path[1024];
        assert(snprintf(path, sizeof path, "%s/%s", root, names[i]) > 0);
        assert(!unlink(path));
    }
    assert(!rmdir(directory));
    assert(!rmdir(collision));
    assert(!rmdir(tag_collision));
    assert(!rmdir(root));
    oom_retries();
    cache_creation_reentry();
    puts("lualib: VM cache, profiles, cycles, retry, isolation, provenance and OOM passed");
    return 0;
}
