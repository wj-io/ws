#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include "conf.h"
#include "yaml.h"
#include "lauxlib.h"
#include "lualib.h"
#include "message/codec.h"
#include "ws_conf_lua.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#define CONF_MAX_FILE_BYTES (4u * 1024u * 1024u)

typedef struct ConfBinding {
    WsConfGuard guard;
    void *context;
    char directory[PATH_MAX];
    WsConfRegistry *registry;
} ConfBinding;

static int conf_push_factory(lua_State *L, const char *config_directory,
                    WsConfGuard guard, void *context, WsConfRegistry *registry,
                    int shared_index, int module_index, int log_index, int results);

static ConfBinding *binding(lua_State *L) {
    ConfBinding *value = lua_touserdata(L, lua_upvalueindex(1));
    if (!value) luaL_error(L, "CONF_ARGUMENT: missing configuration binding");
    if (value->guard && !value->guard(value->context))
        luaL_error(L, "PREPARE_EFFECT_FORBIDDEN");
    return value;
}

static int api_check(lua_State *L) {
    (void)binding(L);
    return 0;
}

static void io_error(char *error, size_t capacity, const char *operation) {
    int saved = errno;
    snprintf(error, capacity, "CONF_IO: %s: %s", operation, strerror(saved));
}

static bool same_stat(const struct stat *first, const struct stat *second) {
    if (first->st_dev != second->st_dev || first->st_ino != second->st_ino ||
        first->st_size != second->st_size || first->st_mode != second->st_mode)
        return false;
#if defined(__APPLE__)
    return first->st_mtimespec.tv_sec == second->st_mtimespec.tv_sec &&
           first->st_mtimespec.tv_nsec == second->st_mtimespec.tv_nsec &&
           first->st_ctimespec.tv_sec == second->st_ctimespec.tv_sec &&
           first->st_ctimespec.tv_nsec == second->st_ctimespec.tv_nsec;
#else
    return first->st_mtim.tv_sec == second->st_mtim.tv_sec &&
           first->st_mtim.tv_nsec == second->st_mtim.tv_nsec &&
           first->st_ctim.tv_sec == second->st_ctim.tv_sec &&
           first->st_ctim.tv_nsec == second->st_ctim.tv_nsec;
#endif
}

/* No Lua operation or native heap allocation occurs while an fd is open. */
static bool capture_file(const char *path, size_t maximum, size_t space, char *bytes,
                         size_t *length, struct stat *snapshot,
                         char *error, size_t capacity) {
    int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) { io_error(error, capacity, "open configuration file"); return false; }
    bool ok = false;
    struct stat before, after, named;
    size_t used = 0;
    if (fstat(fd, &before) != 0) {
        io_error(error, capacity, "stat configuration file");
        goto done;
    }
    if (!S_ISREG(before.st_mode)) {
        snprintf(error, capacity, "CONF_IO: configuration source must be a regular file");
        goto done;
    }
    if (before.st_size < 0 || (uintmax_t)before.st_size > maximum) {
        snprintf(error, capacity, "CONF_LIMIT: configuration file exceeds max_bytes");
        goto done;
    }
    if ((uintmax_t)before.st_size >= space) {
        snprintf(error, capacity, "CONF_SOURCE_CHANGED: configuration file grew before capture");
        goto done;
    }
    for (;;) {
        ssize_t count = read(fd, bytes + used, space - used);
        if (count < 0) {
            if (errno == EINTR) continue;
            io_error(error, capacity, "read configuration file");
            goto done;
        }
        if (!count) break;
        used += (size_t)count;
        if (used == space) {
            if (fstat(fd, &after) == 0 && after.st_size >= 0 && (uintmax_t)after.st_size > maximum)
                snprintf(error, capacity, "CONF_LIMIT: configuration file exceeds max_bytes");
            else snprintf(error, capacity, "CONF_SOURCE_CHANGED: configuration file grew while reading");
            goto done;
        }
    }
    if (fstat(fd, &after) != 0) {
        io_error(error, capacity, "stat configuration file after read");
        goto done;
    }
    if (stat(path, &named) != 0 || !same_stat(&before, &after) ||
        !same_stat(&after, &named) || (uintmax_t)after.st_size != used) {
        snprintf(error, capacity, "CONF_SOURCE_CHANGED: configuration file changed while reading");
        goto done;
    }
    *snapshot = after;
    *length = used;
    ok = true;
done:
    if (close(fd) != 0 && ok) {
        io_error(error, capacity, "close configuration file");
        ok = false;
    }
    return ok;
}

static int api_read_file(lua_State *L) {
    ConfBinding *value = binding(L);
    if (lua_type(L, 1) != LUA_TSTRING)
        return luaL_error(L, "CONF_ARGUMENT: path must be a string");
    size_t path_length;
    const char *argument = lua_tolstring(L, 1, &path_length);
    if (!path_length || path_length >= PATH_MAX || memchr(argument, 0, path_length))
        return luaL_error(L, "CONF_ARGUMENT: path must be nonempty, short, and contain no NUL");
    if (!lua_isinteger(L, 2) || lua_tointeger(L, 2) < 1 ||
        (uintmax_t)lua_tointeger(L, 2) > CONF_MAX_FILE_BYTES)
        return luaL_error(L, "CONF_ARGUMENT: max_bytes must be an integer in 1..4194304");
    size_t maximum = (size_t)lua_tointeger(L, 2);
    char path[PATH_MAX];
    int written = argument[0] == '/' ? snprintf(path, sizeof path, "%s", argument) :
        snprintf(path, sizeof path, "%s/%s", value->directory, argument);
    if (written < 0 || (size_t)written >= sizeof path)
        return luaL_error(L, "CONF_ARGUMENT: configuration path is too long");

    /* Size the allocation from a preliminary stat, not max_bytes: a watcher
     * polling a tiny file should not allocate megabytes on every iteration.
     * The real captures independently reject growth beyond this allocation. */
    struct stat hint;
    char error[256] = {0};
    if (stat(path, &hint) != 0) {
        io_error(error, sizeof error, "stat configuration source");
        lua_pushnil(L); lua_pushstring(L, error); return 2;
    }
    if (!S_ISREG(hint.st_mode)) {
        lua_pushnil(L); lua_pushliteral(L, "CONF_IO: configuration source must be a regular file"); return 2;
    }
    if (hint.st_size < 0 || (uintmax_t)hint.st_size > maximum) {
        lua_pushnil(L); lua_pushliteral(L, "CONF_LIMIT: configuration file exceeds max_bytes"); return 2;
    }
    /* Lua owns the scratch bytes before either open, so OOM cannot leak fds
     * or malloc buffers. Creating the result string happens after both closes. */
    size_t stride = (size_t)hint.st_size + 1;
    char *scratch = lua_newuserdatauv(L, stride * 2, 0);
    size_t first_length = 0, second_length = 0;
    struct stat first, second;
    bool ok = capture_file(path, maximum, stride, scratch, &first_length, &first, error, sizeof error) &&
              capture_file(path, maximum, stride, scratch + stride, &second_length, &second, error, sizeof error);
    if (ok && (!same_stat(&first, &second) || first_length != second_length ||
               memcmp(scratch, scratch + stride, first_length))) {
        snprintf(error, sizeof error, "CONF_SOURCE_CHANGED: configuration file changed between captures");
        ok = false;
    }
    if (!ok) {
        lua_pushnil(L);
        lua_pushstring(L, error);
        return 2;
    }
    lua_pushlstring(L, scratch, first_length);
    return 1;
}

static int api_environment(lua_State *L) {
    (void)binding(L);
    extern char **environ;
    lua_newtable(L);
    int table = lua_gettop(L);
    for (char **entry = environ; entry && *entry; ++entry) {
        const char *equal = strchr(*entry, '=');
        if (!equal || equal == *entry) continue;
        lua_pushlstring(L, *entry, (size_t)(equal - *entry));
        lua_pushstring(L, equal + 1);
        lua_rawset(L, table);
    }
    lua_getfield(L, table, "USER_HOME_DIR");
    bool missing_home = lua_isnil(L, -1);
    lua_pop(L, 1);
    if (missing_home) {
        const char *home = getenv("HOME");
        if (home) {
            lua_pushstring(L, home);
            lua_setfield(L, table, "USER_HOME_DIR");
        }
    }
    return 1;
}

static int api_validate(lua_State *L) {
    (void)binding(L);
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_pushvalue(L, 1);
    lua_pushvalue(L, 2);
    int result = lua_pcall(L, 1, 2, 0);
    if (result == LUA_OK) {
        lua_pushboolean(L, 1);
        lua_insert(L, -3);
        return 3;
    }
    if (lua_type(L, -1) != LUA_TSTRING) {
        lua_pop(L, 1);
        lua_pushliteral(L, "non-string configuration validator error");
    }
    lua_pushboolean(L, 0);
    lua_insert(L, -2);
    return 2;
}

typedef struct ApplyContext {
    size_t count;
    size_t reserved;
} ApplyContext;

/* Push patch, target, key, and optionally value. The private factory builds
 * these records in advance; all fallible validation precedes object changes. */
static void push_patch(lua_State *L, int plan, size_t index) {
    lua_rawgeti(L, plan, (lua_Integer)index);
    lua_rawgeti(L, -1, 1);
    lua_rawgeti(L, -2, 2);
}

static int apply_work(lua_State *L) {
    ApplyContext *context = lua_touserdata(L, lua_upvalueindex(1));
    int plan = lua_upvalueindex(2);
    for (size_t i = 1; i <= context->count; ++i) {
        lua_rawgeti(L, plan, (lua_Integer)i);
        if (!lua_istable(L, -1)) return luaL_error(L, "CONF_BINDING: invalid update record");
        int patch = lua_gettop(L);
        lua_rawgeti(L, patch, 1);
        if (!lua_istable(L, -1)) return luaL_error(L, "CONF_BINDING: target must be a table");
        if (lua_getmetatable(L, -1)) return luaL_error(L, "CONF_BINDING: target must be a plain table");
        int target = lua_gettop(L);
        lua_rawgeti(L, patch, 2);
        if (lua_type(L, -1) != LUA_TSTRING &&
            !(lua_isinteger(L, -1) && lua_tointeger(L, -1) > 0))
            return luaL_error(L, "CONF_BINDING: invalid update key");
        lua_rawget(L, target);
        lua_rawseti(L, patch, 4); /* Snapshot even false; nil means absent. */
        lua_pop(L, 2);
    }
    /* Reserve every new key before the publish callback. Allocation failures
     * here only leave false placeholders, which rollback removes without
     * allocating. Existing keys are never removed until the final pass. */
    for (size_t i = 1; i <= context->count; ++i) {
        push_patch(L, plan, i);
        lua_rawgeti(L, -3, 4);
        bool missing = lua_isnil(L, -1);
        lua_pop(L, 1);
        lua_rawgeti(L, -3, 3);
        bool adding = missing && !lua_isnil(L, -1);
        lua_pop(L, 1);
        context->reserved = i;
        if (adding) {
            lua_pushvalue(L, -1);
            lua_pushboolean(L, 0);
            lua_rawset(L, -4);
        }
        lua_pop(L, 3);
    }
    if (lua_isnil(L, lua_upvalueindex(3))) lua_pushboolean(L, 1);
    else {
        lua_pushvalue(L, lua_upvalueindex(3));
        /* This private callback may publish a prepared shared tree and commit
         * preallocated File fields. It cannot yield or call business code. */
        lua_call(L, 0, 1);
    }
    for (int deleting = 0; deleting < 2; ++deleting) {
        for (size_t i = 1; i <= context->count; ++i) {
            push_patch(L, plan, i);
            lua_rawgeti(L, -3, 3);
            if (lua_isnil(L, -1) == deleting) {
                /* Slots for nonnil values already exist. Removals are last,
                 * so no allocation can fail after the publish callback. */
                lua_pushvalue(L, -2);
                lua_pushvalue(L, -2);
                lua_rawset(L, -5);
            }
            lua_pop(L, 4);
        }
    }
    return 1;
}

static void rollback_apply(lua_State *L, int plan, size_t reserved) {
    for (size_t i = reserved; i > 0; --i) {
        push_patch(L, plan, i);
        lua_rawgeti(L, -3, 4);
        lua_pushvalue(L, -2);
        lua_pushvalue(L, -2);
        lua_rawset(L, -5);
        lua_pop(L, 4);
    }
}

#include "hook_guard.inc"

static int api_apply(lua_State *L) {
    (void)binding(L);
    luaL_checktype(L, 1, LUA_TTABLE);
    if (!lua_isnoneornil(L, 2) && !lua_isfunction(L, 2))
        return luaL_error(L, "CONF_BINDING: invalid private commit callback");
    size_t count = lua_rawlen(L, 1);
    if (count > 100000) return luaL_error(L, "CONF_LIMIT: too many configuration updates");
    /* Reserve the complete bounded trusted callback/check/commit chain,
     * including each native frame's LUA_MINSTACK, before any publication.
     * The pre-CAS check and shared pcall also exercise the same two nested
     * CallInfo frames used by the post-CAS commit helper. Adding callbacks,
     * deeper calls or allocating work after CAS requires a fresh review. */
    luaL_checkstack(L, 128, "configuration transaction");
    if (lua_isnone(L, 2)) lua_pushnil(L);
    ApplyContext context = {count, 0};
    lua_pushlightuserdata(L, &context);
    lua_pushvalue(L, 1);
    lua_pushvalue(L, 2);
    lua_pushcclosure(L, apply_work, 3);
    bool running = lua_gc(L, LUA_GCISRUNNING) != 0;
    lua_gc(L, LUA_GCSTOP);
    /* A diagnostic/budget hook must not interrupt the trusted commit after
     * shared CAS while File fields, section generation and bound objects are
     * still being synchronized. Parsing/validation occurred before this call.
     * The exact remaining count is restored, so short repeated transactions
     * cannot reset or bypass the caller's instruction/timeout hook. */
    ConfHookGuard hooks=conf_hook_pause(L);
    int result = lua_pcall(L, 0, 1, 0);
    if (result != LUA_OK) rollback_apply(L, 1, context.reserved);
    if (running) lua_gc(L, LUA_GCRESTART);
    conf_hook_restore(L,&hooks);
    if (result != LUA_OK) return lua_error(L);
    return 1;
}

static int api_yaml(lua_State *L) {
    (void)binding(L);
    return ws_conf_parse_yaml(L);
}

#include "registry.inc"

static int conf_push_factory(lua_State *L, const char *config_directory,
                    WsConfGuard guard, void *context, WsConfRegistry *registry,
                    int shared_index, int module_index, int log_index, int results) {
    shared_index = lua_absindex(L, shared_index);
    module_index = lua_absindex(L, module_index);
    log_index = lua_absindex(L, log_index);
    luaL_checktype(L, shared_index, LUA_TTABLE);
    luaL_checktype(L, module_index, LUA_TTABLE);
    luaL_checktype(L, log_index, LUA_TTABLE);
    if (!config_directory || config_directory[0] != '/' || strlen(config_directory) >= PATH_MAX)
        return luaL_error(L, "CONF_ARGUMENT: configuration directory must be a short absolute path");
    if (luaL_loadbufferx(L, (const char *)ws_conf_lua, sizeof ws_conf_lua - 1,
                         "@builtin/ws/conf.lua", "t") != LUA_OK)
        return lua_error(L);
    lua_newtable(L);
    int native = lua_gettop(L);
    ConfBinding *value = lua_newuserdatauv(L, sizeof *value, 0);
    value->guard = guard;
    value->context = context;
    value->registry = registry;
    memcpy(value->directory, config_directory, strlen(config_directory) + 1);
    int context_index = lua_gettop(L);
    static const luaL_Reg helpers[] = {
        {"check", api_check}, {"read_file", api_read_file},
        {"environment", api_environment}, {"validate", api_validate},
        {"apply", api_apply}, {"yaml", api_yaml},
        {"prepare_sections", registry_prepare}, {"check_sections", registry_check},
        {"commit_sections", registry_commit}, {"section", registry_section}, {NULL, NULL}
    };
    for (const luaL_Reg *helper = helpers; helper->name; ++helper) {
        lua_pushvalue(L, context_index);
        lua_pushcclosure(L, helper->func, 1);
        lua_setfield(L, native, helper->name);
    }
    lua_pushboolean(L, registry != NULL);
    lua_setfield(L, native, "registered");
    lua_pop(L, 1);
    lua_pushvalue(L, shared_index);
    lua_pushvalue(L, module_index);
    lua_pushvalue(L, log_index);
    lua_call(L, 4, results);
    luaL_checktype(L, -1, LUA_TTABLE);
    return results;
}

int ws_conf_push_api(lua_State *L, const char *directory, WsConfGuard guard, void *context,
                    int shared, int module, int log) {
    return conf_push_factory(L,directory,guard,context,NULL,shared,module,log,1);
}

int ws_conf_push_registered_api(lua_State *L, const char *directory, WsConfGuard guard,
                    void *context, WsConfRegistry *registry, int shared, int module, int log) {
    return conf_push_factory(L,directory,guard,context,registry,shared,module,log,1);
}

int ws_conf_registry_preload(lua_State *L, WsConfRegistry *registry,
                             const char *directory, const char *path) {
    int base=lua_gettop(L);
    lua_newtable(L); lua_newtable(L); lua_newtable(L);
    ws_conf_push_registered_api(L,directory,NULL,NULL,registry,base+1,base+2,base+3);
    lua_getfield(L,-1,"open"); lua_pushstring(L,path); lua_call(L,1,2);
    if (lua_isnil(L,-2)) { lua_pushvalue(L,-1); return lua_error(L); }
    lua_pop(L,1);
    lua_getfield(L,-1,"close"); lua_pushvalue(L,-2); lua_call(L,1,2);
    if (lua_isnil(L,-2)) { lua_pushvalue(L,-1); return lua_error(L); }
    lua_settop(L,base);
    return 0;
}
