#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE 1
#include "loader/loader.h"
#include "lauxlib.h"
#include "lualib.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int checks;

#define CHECK(condition) do { \
    ++checks; \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

static void path_for(char out[4096], const char *root, const char *relative) {
    int result = snprintf(out, 4096, "%s/%s", root, relative);
    CHECK(result >= 0 && result < 4096);
}

static void directory(const char *root, const char *relative) {
    char path[4096];
    path_for(path, root, relative);
    CHECK(mkdir(path, 0700) == 0);
}

static void write_file(const char *root, const char *relative, const char *text) {
    char path[4096];
    path_for(path, root, relative);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    size_t length = strlen(text);
    CHECK(fwrite(text, 1, length, file) == length);
    CHECK(fclose(file) == 0);
}

static void remove_tree(const char *path) {
    struct stat status;
    CHECK(lstat(path, &status) == 0);
    if (!S_ISDIR(status.st_mode)) {
        CHECK(unlink(path) == 0);
        return;
    }
    DIR *dir = opendir(path);
    CHECK(dir != NULL);
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        char child[4096];
        path_for(child, path, entry->d_name);
        remove_tree(child);
    }
    CHECK(closedir(dir) == 0);
    CHECK(rmdir(path) == 0);
}

static lua_State *new_state(WsLoader *loader) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    const char *hidden[] = {"debug", "package", "load", "loadfile", "dofile"};
    for (size_t i = 0; i < sizeof(hidden) / sizeof(hidden[0]); ++i) {
        lua_pushnil(L);
        lua_setglobal(L, hidden[i]);
    }
    ws_loader_install(L, loader);
    return L;
}

static void entry(lua_State *L, WsLoader *loader, const char *path) {
    int status = ws_loader_load_entry(L, loader, path);
    if (status != LUA_OK)
        fprintf(stderr, "entry %s: %s\n", path, lua_tostring(L, -1));
    CHECK(status == LUA_OK);
    CHECK(lua_istable(L, -1));
}

static void function(lua_State *L, const char *name) {
    lua_getfield(L, 1, name);
    CHECK(lua_isfunction(L, -1));
}

static void call_error(lua_State *L, const char *name, const char *expected) {
    function(L, name);
    int status = lua_pcall(L, 0, 1, 0);
    CHECK(status != LUA_OK);
    const char *message = lua_tostring(L, -1);
    if (!message || !strstr(message, expected))
        fprintf(stderr, "%s: expected %s, got %s\n", name, expected,
                message ? message : "<non-string>");
    CHECK(message && strstr(message, expected));
    lua_pop(L, 1);
}

static int native_library(lua_State *L, const char *name, void *context) {
    if (strcmp(name, "ws.fixture")) return 0;
    ++*(int *)context;
    lua_newtable(L);
    lua_pushliteral(L, "native-value");
    lua_setfield(L, -2, "value");
    return 1;
}

static void make_fixture(const char *root) {
    directory(root, "a");
    directory(root, "a/logic");
    directory(root, "a/public");
    directory(root, "b");
    directory(root, "common");
    directory(root, "common/owned");
    directory(root, "unknown");
    write_file(root, "a/package.wd", "-- directory owner\nreturn { module = 'a', }\n");
    write_file(root, "b/package.wd", "return {module=\"b\"}\n");
    write_file(root, "common/package.wd", "return { public = true }\n");
    write_file(root, "a/public/package.wd", "return {public=true}\n");
    write_file(root, "common/owned/package.wd", "return {module='b'}\n");
    write_file(root, "a/logic/calculate.lua", "return { value = 17 }\n");
    write_file(root, "a/secret.lua", "return { value = 'private-a' }\n");
    write_file(root, "a/later.lua", "return { value = 'captured-v1' }\n");
    write_file(root, "b/query.lua", "return { value = 'private-b' }\n");
    write_file(root, "common/owned/data.lua", "return {value='nested-b'}\n");
    write_file(root, "unknown/free.lua", "return {}\n");
    write_file(root, "a/same.lua", "return {}\n");
    write_file(root, "same.lua", "return {}\n");
    write_file(root, "a/cycle1.lua", "return require 'cycle2'\n");
    write_file(root, "a/cycle2.lua", "return require 'cycle1'\n");
    write_file(root, "common/utils.lua",
        "return { value=42,\n"
        " steal=function() return require 'a.secret' end,\n"
        " borrow=function() return _G.borrowed_require('a.secret') end,\n"
        " async=function()\n"
        "   local c=coroutine.create(function() return require 'a.secret' end)\n"
        "   local ok,result=coroutine.resume(c); if not ok then error(result) end\n"
        "   return result\n"
        " end }\n");
    write_file(root, "a/public/read.lua",
        "return {read=function() return require 'a.secret' end}\n");
    write_file(root, "a/main.lua",
        "local calc=require 'logic.calculate'\n"
        "local utils=require 'common.utils'\n"
        "local secret=require 'secret' -- cache private value before attack\n"
        "return {\n"
        " values=function() return calc.value,utils.value end,\n"
        " own=function() return require 'secret' end,\n"
        " foreign=function() return require 'b.query' end,\n"
        " steal=function() return utils.steal() end,\n"
        " borrow=function() _G.borrowed_require=require; return utils.borrow() end,\n"
        " async=function() return utils.async() end,\n"
        " public_child=function() return require('public.read').read() end,\n"
        " symlink=function() return require 'alias' end,\n"
        " later=function() return require('later').value end,\n"
        " unknown=function() return require 'unknown.free' end,\n"
        " metadata=function() return require 'a.package' end,\n"
        " ambiguous=function() return require 'same' end,\n"
        " cycle=function() return require 'cycle1' end,\n"
        " added=function() return require 'added' end,\n"
        " binary=function() return require 'binary' end,\n"
        " native=function() return require('ws.fixture').value end,\n"
        "}\n");
    write_file(root, "b/main.lua",
        "return {nested=function() return require('common.owned.data').value end}\n");
    char alias[4096];
    path_for(alias, root, "a/alias.lua");
    CHECK(symlink("../b/query.lua", alias) == 0);
    /* A binary-looking file may be captured, but text-only compilation refuses it. */
    write_file(root, "a/binary.lua", "\x1bLua garbage");
}

static void test_runtime_capture(void) {
    char root[] = "/tmp/ws-loader-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    make_fixture(root);
    char error[1024];
    WsLoader *loader = ws_loader_create(root, "a", error, sizeof(error));
    if (!loader) fprintf(stderr, "%s\n", error);
    CHECK(loader != NULL);
    int native_calls = 0;
    ws_loader_set_native(loader, native_library, &native_calls);
    CHECK(ws_loader_source_count(loader) >= 20);
    CHECK(ws_loader_source_bytes(loader) > 100);
    lua_State *L = new_state(loader);
    entry(L, loader, "a/main.lua");
    function(L, "values");
    CHECK(lua_pcall(L, 0, 2, 0) == LUA_OK);
    CHECK(lua_tointeger(L, -2) == 17);
    CHECK(lua_tointeger(L, -1) == 42);
    lua_pop(L, 2);
    function(L, "own");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    lua_getfield(L, -1, "value");
    CHECK(strcmp(lua_tostring(L, -1), "private-a") == 0);
    lua_pop(L, 2);
    call_error(L, "foreign", "IMPORT_NOT_ALLOWED");
    call_error(L, "steal", "IMPORT_NOT_ALLOWED");
    call_error(L, "borrow", "IMPORT_NOT_ALLOWED");
    call_error(L, "async", "IMPORT_NOT_ALLOWED");
    call_error(L, "public_child", "IMPORT_NOT_ALLOWED");
    call_error(L, "symlink", "IMPORT_NOT_ALLOWED");
    call_error(L, "unknown", "UNCLASSIFIED_SOURCE");
    call_error(L, "metadata", "PACKAGE_METADATA_NOT_SCRIPT");
    call_error(L, "ambiguous", "AMBIGUOUS_SOURCE_PATH");
    call_error(L, "cycle", "CIRCULAR_REQUIRE");
    call_error(L, "cycle", "CIRCULAR_REQUIRE");
    call_error(L, "binary", "binary");
    function(L, "native");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    CHECK(strcmp(lua_tostring(L, -1), "native-value") == 0);
    CHECK(native_calls == 1);
    lua_pop(L, 1);

    /* Unknown host-loaded code cannot claim the VM's module identity. */
    CHECK(luaL_dostring(L, "return pcall(require, 'a.secret')") == LUA_OK);
    CHECK(!lua_toboolean(L, -2));
    CHECK(strstr(lua_tostring(L, -1), "unknown caller") != NULL);
    lua_pop(L, 2);

    write_file(root, "a/later.lua", "return {value='disk-v2'}\n");
    write_file(root, "a/added.lua", "return {value='new-disk-file'}\n");
    write_file(root, "a/package.wd", "return {public=true}\n");
    function(L, "later");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    CHECK(strcmp(lua_tostring(L, -1), "captured-v1") == 0);
    lua_pop(L, 1);
    call_error(L, "added", "SOURCE_MISSING");

    /* A restarted VM recompiles the original bytes using the same C snapshot. */
    lua_close(L);
    L = new_state(loader);
    entry(L, loader, "a/main.lua");
    function(L, "later");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    CHECK(strcmp(lua_tostring(L, -1), "captured-v1") == 0);
    lua_pop(L, 1);
    lua_close(L);
    ws_loader_destroy(loader);

    loader = ws_loader_create(root, "b", error, sizeof(error));
    CHECK(loader != NULL);
    L = new_state(loader);
    entry(L, loader, "b/main.lua");
    function(L, "nested");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    CHECK(strcmp(lua_tostring(L, -1), "nested-b") == 0);
    lua_pop(L, 1);
    CHECK(ws_loader_load_entry(L, loader, "a/main.lua") != LUA_OK);
    CHECK(strstr(lua_tostring(L, -1), "IMPORT_NOT_ALLOWED") != NULL);
    lua_pop(L, 1);
    CHECK(ws_loader_load_entry(L, loader, "../a/main.lua") != LUA_OK);
    lua_pop(L, 1);
    lua_close(L);
    ws_loader_destroy(loader);
    remove_tree(root);
}

static void test_invalid_declarations(void) {
    const char *invalid[] = {
        "return {module='a',public=true}",
        "return {}",
        "return {public=false}",
        "return {module='a',module='a'}",
        "return {module='a',extra=true}",
        "_G.executed=true; return {module='a'}",
        "return {module=(function() return 'a' end)()}",
        "return {module='a'}; error('executed')",
        "return {module='a#17'}",
        "return {module=''}",
        "return {module='a'} --[[ unterminated long comment",
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        char root[] = "/tmp/ws-loader-invalid-XXXXXX";
        CHECK(mkdtemp(root) != NULL);
        write_file(root, "package.wd", invalid[i]);
        write_file(root, "main.lua", "return {}\n");
        char error[1024];
        WsLoader *loader = ws_loader_create(root, "a", error, sizeof(error));
        CHECK(loader == NULL);
        CHECK(strstr(error, "INVALID_PACKAGE_DECLARATION") != NULL);
        remove_tree(root);
    }
}

static void test_unclassified_and_outside(void) {
    char root[] = "/tmp/ws-loader-unclassified-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    write_file(root, "main.lua", "return {}\n");
    char error[1024];
    WsLoader *loader = ws_loader_create(root, "a", error, sizeof(error));
    CHECK(loader != NULL);
    lua_State *L = new_state(loader);
    CHECK(ws_loader_load_entry(L, loader, "main.lua") != LUA_OK);
    CHECK(strstr(lua_tostring(L, -1), "IMPORT_NOT_ALLOWED") != NULL);
    lua_close(L);
    ws_loader_destroy(loader);
    char alias[4096];
    path_for(alias, root, "escape.lua");
    CHECK(symlink("/etc/passwd", alias) == 0);
    loader = ws_loader_create(root, "a", error, sizeof(error));
    CHECK(loader == NULL);
    CHECK(strstr(error, "SOURCE_OUTSIDE_ROOT") != NULL);
    remove_tree(root);
}

static int forbidden_test_native(lua_State *L, const char *name, void *context) {
    if (strcmp(name, "ws.test")) return 0;
    ++*(int *)context;
    lua_newtable(L);
    return 1;
}

static void test_production_test_sources_forbidden(void) {
    char root[] = "/tmp/ws-loader-test-guard-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    directory(root, "a");
    directory(root, "ws");
    write_file(root, "a/package.wd", "return {module='a'}\n");
    write_file(root, "ws/package.wd", "return {public=true}\n");
    write_file(root, "a/unsafe.test.lua", "_G.forbidden_test_executed=true; error('TEST_FILE_EXECUTED')\n");
    write_file(root, "a/plain.lua", "_G.plain_runs=(_G.plain_runs or 0)+1; return {safe=true}\n");
    write_file(root, "a/indirect.lua", "return require 'unsafe.test'\n");
    write_file(root, "ws/test.lua", "_G.forbidden_test_executed=true; return {}\n");
    write_file(root, "a/main.lua",
        "local plain=require 'plain'\n"
        "return {direct=function() return require 'unsafe.test' end,\n"
        " indirect=function() return require 'indirect' end,\n"
        " target_alias=function() return require 'safe_alias' end,\n"
        " cached_alias=function() return require 'plain.test' end,\n"
        " test_library=function() return require 'ws.test' end,\n"
        " normal=function() return plain.safe end}\n");
    char alias[4096];
    path_for(alias, root, "a/safe_alias.lua");
    CHECK(symlink("unsafe.test.lua", alias) == 0);
    path_for(alias, root, "a/plain.test.lua");
    CHECK(symlink("plain.lua", alias) == 0);
    char error[1024];
    WsLoader *loader = ws_loader_create(root, "a", error, sizeof(error));
    CHECK(loader != NULL);
    lua_State *L = new_state(loader);
    /* Test files may coexist with production code, without preventing startup. */
    entry(L, loader, "a/main.lua");
    function(L, "normal");
    CHECK(lua_pcall(L, 0, 1, 0) == LUA_OK);
    CHECK(lua_toboolean(L, -1));
    lua_pop(L, 1);
    const char *blocked_entries[] = {"a/unsafe.test.lua", "a/safe_alias.lua", "a/plain.test.lua"};
    for (size_t i = 0; i < sizeof(blocked_entries) / sizeof(blocked_entries[0]); ++i) {
        CHECK(ws_loader_load_entry(L, loader, blocked_entries[i]) != LUA_OK);
        CHECK(strstr(lua_tostring(L, -1), "TEST_SOURCE_FORBIDDEN") != NULL);
        lua_pop(L, 1);
    }
    call_error(L, "direct", "TEST_SOURCE_FORBIDDEN");
    call_error(L, "indirect", "TEST_SOURCE_FORBIDDEN");
    call_error(L, "target_alias", "TEST_SOURCE_FORBIDDEN");
    call_error(L, "cached_alias", "TEST_SOURCE_FORBIDDEN");
    /* Local ws/test.lua and a custom native resolver must both stay unreachable. */
    call_error(L, "test_library", "TEST_MODE_REQUIRED");
    int native_calls = 0;
    ws_loader_set_native(loader, forbidden_test_native, &native_calls);
    call_error(L, "test_library", "TEST_MODE_REQUIRED");
    CHECK(native_calls == 0);
    lua_getglobal(L, "forbidden_test_executed");
    CHECK(lua_isnil(L, -1));
    lua_pop(L, 1);
    lua_getglobal(L, "plain_runs");
    CHECK(lua_tointeger(L, -1) == 1);
    lua_pop(L, 1);
    lua_close(L);
    ws_loader_destroy(loader);
    remove_tree(root);
}

static int custom_native_export(lua_State *L, const char *name, void *context) {
    if (strcmp(name, "host.fixture")) return 0;
    ++*(int *)context;
    lua_pushinteger(L, 7);
    return 1;
}

static void test_native_searcher_integration(void) {
    char root[] = "/tmp/ws-loader-native-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    write_file(root, "package.wd", "return {module='app'}");
    write_file(root, "helper.lua", "return {value=42}");
    write_file(root, "main.lua", "local result,data=require('helper'); return {result=result,data=data}");
    char error[4096];
    WsLoader *loader = ws_loader_create(root, "app", error, sizeof error);
    CHECK(loader != NULL);
    int native_calls = 0;
    ws_loader_set_native(loader, custom_native_export, &native_calls);
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    lua_getglobal(L, "require");
    lua_CFunction original = lua_tocfunction(L, -1);
    lua_pop(L, 1);
    ws_loader_install(L, loader);
    CHECK(lua_gettop(L) == 0);
    CHECK(luaL_dostring(L, "initial_searchers = #package.searchers") == LUA_OK);
    ws_loader_install(L, loader);
    CHECK(lua_gettop(L) == 0);
    lua_getglobal(L, "require");
    CHECK(lua_tocfunction(L, -1) == original);
    lua_pop(L, 1);
    CHECK(ws_loader_load_entry(L, loader, "main.lua") == LUA_OK);
    lua_setglobal(L, "entry");
    CHECK(luaL_dostring(L,
        "assert(#package.searchers == initial_searchers); "
        "assert(require('io') == io); "
        "assert(require('host.fixture') == 7 and require('host.fixture') == 7); "
        "package.preload.native_fixture = function() return {value=7} end; "
        "assert(require('native_fixture').value == 7); "
        "assert(entry.result.value == 42 and entry.data == ':ws:'); "
        "assert(require('helper') == entry.result and package.loaded.helper == entry.result)") == LUA_OK);
    CHECK(native_calls == 1);
    lua_close(L);
    ws_loader_destroy(loader);
    remove_tree(root);
}

int main(void) {
    test_native_searcher_integration();
    test_runtime_capture();
    test_invalid_declarations();
    test_unclassified_and_outside();
    test_production_test_sources_forbidden();
    printf("loader: %d checks passed\n", checks);
    return 0;
}
