#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "file_config.h"
#include "conf/conf.h"
#include "diagnostics/fault.h"
#include "lauxlib.h"
#include "lualib.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
enum { CONTROL_LIMIT = 32 * 1024 * 1024 };
struct WsLogFile {
    WsLogger *logger;
    char path[PATH_MAX], error[1024];
    unsigned interval;
    uint64_t next_check, reloads, failures;
    struct stat accepted;
    int has_stamp;
};
typedef struct LoadContext { WsLogFile *file; size_t bytes; } LoadContext;

static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    LoadContext *load = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); load->bytes -= old; return NULL; }
    if (size > old && size - old > CONTROL_LIMIT - load->bytes) return NULL;
    void *result = realloc(pointer, size);
    if (result) load->bytes = load->bytes - old + size;
    return result;
}

int ws_log_file_read(lua_State *L, const char *path) {
    if (!path || *path != '/') return luaL_error(L, "INVALID_LOG_CONFIG: absolute path required");
    int base = lua_gettop(L);
    luaL_openlibs(L);
    lua_newtable(L); lua_newtable(L); lua_newtable(L);
    ws_conf_push_api(L, "/", NULL, NULL, base + 1, base + 2, base + 3);
    lua_getfield(L, -1, "load");
    lua_pushstring(L, path);
    lua_newtable(L);
    lua_call(L, 2, 3);
    if (!lua_toboolean(L, -3)) {
        lua_pushvalue(L, -2); return lua_error(L);
    }
    int object = lua_gettop(L);
    lua_getfield(L, object, "values"); lua_pushvalue(L, object); lua_call(L, 1, 1);
    int values = lua_gettop(L);
    luaL_checktype(L, values, LUA_TTABLE);
    lua_getfield(L, object, "close"); lua_pushvalue(L, object); lua_call(L, 1, 0);
    lua_pushvalue(L, values); lua_replace(L, base + 1); lua_settop(L, base + 1);
    return 1;
}
static int load_candidate(lua_State *L) {
    WsLogFile *file = ((LoadContext *)lua_touserdata(L, 1))->file;
    ws_log_file_read(L, file->path);
    /* Commit is the final potentially failing operation: File is closed and
     * the accepted baseline is independent of this disposable control VM. */
    return ws_log_apply_config(L, file->logger, -1, 1);
}

static int same_stat(const struct stat *a, const struct stat *b) {
    if (a->st_dev != b->st_dev || a->st_ino != b->st_ino || a->st_size != b->st_size) return 0;
#ifdef __APPLE__
    return a->st_mtimespec.tv_sec == b->st_mtimespec.tv_sec && a->st_mtimespec.tv_nsec == b->st_mtimespec.tv_nsec &&
           a->st_ctimespec.tv_sec == b->st_ctimespec.tv_sec && a->st_ctimespec.tv_nsec == b->st_ctimespec.tv_nsec;
#else
    return a->st_mtim.tv_sec == b->st_mtim.tv_sec && a->st_mtim.tv_nsec == b->st_mtim.tv_nsec &&
           a->st_ctim.tv_sec == b->st_ctim.tv_sec && a->st_ctim.tv_nsec == b->st_ctim.tv_nsec;
#endif
}

int ws_log_file_reload(WsLogFile *file, char *error, size_t capacity) {
    if (!file) { if (capacity) snprintf(error, capacity, "LOG_CONFIG_NOT_CONFIGURED"); return 0; }
    struct stat before, after;
    int captured = stat(file->path, &before) == 0;
    LoadContext load = {.file=file};
    lua_State *L = lua_newstate(allocate, &load, 0);
    int ok = 0;
    if (!L) snprintf(file->error, sizeof file->error, "LOG_CONFIG_OUT_OF_MEMORY");
    else {
        lua_atpanic(L, ws_fault_lua_panic);
        lua_pushcfunction(L, load_candidate); lua_pushlightuserdata(L, &load);
        int status = lua_pcall(L, 1, 1, 0);
        if (status == LUA_OK) ok = 1;
        else ws_fault_lua_error(L, file->error, sizeof file->error);
        lua_close(L);
    }
    if (ok) {
        file->has_stamp = captured && stat(file->path, &after) == 0 && same_stat(&before, &after);
        if (file->has_stamp) file->accepted = after;
        file->error[0] = 0;
        if (file->reloads != UINT64_MAX) ++file->reloads;
    } else {
        if (file->failures != UINT64_MAX) ++file->failures;
        if (capacity) snprintf(error, capacity, "%s", file->error);
    }
    return ok;
}

WsLogFile *ws_log_file_create(WsLogger *logger, const char *path, unsigned interval,
                              char *error, size_t capacity) {
    if (!path || path[0] != '/' || strlen(path) >= PATH_MAX || (interval && (interval < 50 || interval > 60000))) {
        if (capacity) snprintf(error, capacity, "INVALID_LOG_CONFIG: absolute path / watch interval required");
        return NULL;
    }
    WsLogFile *file = calloc(1, sizeof *file);
    if (!file) { if (capacity) snprintf(error, capacity, "OUT_OF_MEMORY"); return NULL; }
    file->logger = logger; file->interval = interval;
    snprintf(file->path, sizeof file->path, "%s", path);
    if (!ws_log_file_reload(file, error, capacity)) { free(file); return NULL; }
    return file;
}
void ws_log_file_destroy(WsLogFile *file) { free(file); }
int ws_log_file_tick(WsLogFile *file, uint64_t now, char *error, size_t capacity) {
    if (!file || !file->interval || now < file->next_check) return 0;
    file->next_check = now + file->interval;
    struct stat current;
    if (file->has_stamp && stat(file->path, &current) == 0 && same_stat(&current, &file->accepted)) return 0;
    return ws_log_file_reload(file, error, capacity) ? 1 : -1;
}
int ws_log_file_push_state(lua_State *L, const WsLogFile *file) {
    lua_newtable(L);
    lua_pushboolean(L, file != NULL); lua_setfield(L, -2, "configured");
    if (file) {
        lua_pushstring(L, file->path); lua_setfield(L, -2, "path");
        lua_pushinteger(L, file->interval); lua_setfield(L, -2, "watch_ms");
        lua_pushinteger(L, (lua_Integer)(file->reloads > INT64_MAX ? INT64_MAX : file->reloads)); lua_setfield(L, -2, "reloads");
        lua_pushinteger(L, (lua_Integer)(file->failures > INT64_MAX ? INT64_MAX : file->failures)); lua_setfield(L, -2, "failures");
        if (*file->error) { lua_pushstring(L, file->error); lua_setfield(L, -2, "last_error"); }
    }
    return 1;
}
