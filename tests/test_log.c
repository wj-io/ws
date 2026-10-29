#include "log/log.h"
#include "lauxlib.h"
#include "lualib.h"

#include <assert.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct Scope {
    const char *name;
    bool allowed;
    unsigned collected;
} Scope;

static int guard(void *context) { return ((Scope *)context)->allowed; }

static int context_of(lua_State *L, void *context, WsLogContext *out) {
    (void)L;
    Scope *scope = context;
    ++scope->collected;
    *out = (WsLogContext){.moduleid = scope->name, .incarnation = 7,
                          .task_id = 9, .file = "test/main.lua", .line = 23};
    return 1;
}

static void run(lua_State *L, const char *source) {
    if (luaL_dostring(L, source) != LUA_OK) {
        fprintf(stderr, "logger test failed: %s\n", lua_tostring(L, -1));
        abort();
    }
    lua_settop(L, 0);
}

static lua_State *new_state(WsLogger *logger, Scope *scope) {
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    ws_log_push_api(L, logger, guard, context_of, scope);
    lua_setglobal(L, "log");
    return L;
}

static void output_file(lua_State *L, const char *path) {
    lua_getglobal(L, "log");
    lua_getfield(L, -1, "set_output");
    lua_pushnil(L);
    lua_newtable(L);
    lua_pushliteral(L, "file"); lua_setfield(L, -2, "type");
    lua_pushstring(L, path); lua_setfield(L, -2, "filename");
    lua_pushliteral(L, "none"); lua_setfield(L, -2, "interval");
    lua_pushinteger(L, 0); lua_setfield(L, -2, "max_bytes");
    assert(lua_pcall(L, 2, 1, 0) == LUA_OK);
    assert(lua_toboolean(L, -1));
    lua_settop(L, 0);
}

static void test_filter_order(const char *path) {
    WsLogger *logger = ws_log_create();
    assert(logger);
    Scope scope = {"test#17", true, 0};
    lua_State *L = new_state(logger, &scope);
    output_file(L, path);
    run(L,
        "assert(log.set_format('{sys.moduleid}|{sys.file}:{sys.line}|{fields}'))\n"
        "assert(log.debug(nil, 'unpaired') == false)\n"
        "assert(log.set_name_level('strict', 'error'))\n"
        "assert(log.info('strict', 'unpaired') == false)\n"
        "assert(log.is_enabled('strict', 'info') == false)\n");
    assert(scope.collected == 0);
    run(L, "assert(log.error('strict', 'value', {n=42}))");
    assert(scope.collected == 1);
    scope.allowed = false;
    run(L,
        "local ok,err=pcall(log.info,nil,'x',1)\n"
        "assert(not ok and tostring(err):find('PREPARE_EFFECT_FORBIDDEN',1,true))\n");
    assert(scope.collected == 1);
    lua_close(L);
    ws_log_destroy(logger);
    FILE *file = fopen(path, "r");
    assert(file);
    char line[1024];
    assert(fgets(line, sizeof line, file));
    assert(strstr(line, "test#17|test/main.lua:23|"));
    assert(!fgets(line, sizeof line, file));
    assert(!fclose(file));
}

typedef struct Worker {
    WsLogger *logger;
    Scope scope;
} Worker;

static void *write_worker(void *context) {
    Worker *worker = context;
    lua_State *L = new_state(worker->logger, &worker->scope);
    run(L,
        "for i=1,200 do\n"
        " if i%37==0 then\n"
        "  assert(log.set_format('{sys.moduleid}|{sys.thread}|{fields}'))\n"
        "  assert(log.set_name_level('concurrent','debug'))\n"
        " end\n"
        " assert(log.info('concurrent','i',i,'data',string.rep('x',96)))\n"
        "end\n");
    lua_close(L);
    return NULL;
}

static void test_concurrent_lines(const char *path) {
    enum { COUNT = 4 };
    WsLogger *logger = ws_log_create();
    assert(logger);
    Scope setup = {"setup", true, 0};
    lua_State *L = new_state(logger, &setup);
    output_file(L, path);
    run(L, "assert(log.set_format('{sys.moduleid}|{sys.thread}|{fields}'))");
    Worker workers[COUNT];
    pthread_t threads[COUNT];
    const char *names[] = {"worker#1", "worker#2", "worker#3", "worker#4"};
    for (int i = 0; i < COUNT; ++i) {
        workers[i] = (Worker){logger, {names[i], true, 0}};
        assert(!pthread_create(&threads[i], NULL, write_worker, &workers[i]));
    }
    for (int i = 0; i < COUNT; ++i) {
        assert(!pthread_join(threads[i], NULL));
        assert(workers[i].scope.collected == 200);
    }
    run(L, "assert(log.flush())");
    lua_close(L);
    ws_log_destroy(logger);
    FILE *file = fopen(path, "r");
    assert(file);
    char line[1024];
    unsigned seen[COUNT] = {0}, count = 0;
    while (fgets(line, sizeof line, file)) {
        assert(line[strlen(line) - 1] == '\n');
        bool matched = false;
        for (int i = 0; i < COUNT; ++i) {
            if (strncmp(line, names[i], strlen(names[i])) == 0) {
                ++seen[i]; matched = true; break;
            }
        }
        assert(matched && strstr(line, "data="));
        ++count;
    }
    assert(count == COUNT * 200);
    for (int i = 0; i < COUNT; ++i) assert(seen[i] == 200);
    assert(!fclose(file));
}

typedef struct Allocator { bool enabled; unsigned remaining; } Allocator;

static void *failing_allocator(void *context, void *pointer, size_t old, size_t size) {
    (void)old;
    Allocator *allocator = context;
    if (!size) { free(pointer); return NULL; }
    if (allocator->enabled) {
        if (!allocator->remaining) return NULL;
        --allocator->remaining;
    }
    return realloc(pointer, size);
}

static int push_api(lua_State *L) {
    WsLogger *logger = lua_touserdata(L, 1);
    Scope *scope = lua_touserdata(L, 2);
    return ws_log_push_api(L, logger, guard, context_of, scope);
}

static void test_allocation_failures(const char *path) {
    WsLogger *logger = ws_log_create();
    assert(logger);
    for (unsigned allowance = 0; allowance < 48; ++allowance) {
        Scope scope = {"oom", true, 0};
        Allocator allocator = {false, 0};
        lua_State *L = lua_newstate(failing_allocator, &allocator, 1234);
        assert(L);
        luaL_openlibs(L);
        lua_pushcfunction(L, push_api);
        lua_pushlightuserdata(L, logger);
        lua_pushlightuserdata(L, &scope);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int result = lua_pcall(L, 2, 1, 0);
        allocator.enabled = false;
        if (result == LUA_OK) lua_setglobal(L, "log");
        else {
            assert(result == LUA_ERRMEM);
            lua_settop(L, 0);
            ws_log_push_api(L, logger, guard, context_of, &scope);
            lua_setglobal(L, "log");
        }
        output_file(L, path);
        run(L, "log.set_format('{sys.coroutine}|{global.business.region}|{fields}'); _G.business={region='cn'}");
        assert(luaL_loadstring(L, "return coroutine.wrap(function() return log.info(nil,'value',{nested={1,2,3}}) end)()") == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        result = lua_pcall(L, 0, 1, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM);
        lua_settop(L, 0);
        /* An allocation failure must never leave the shared output mutex held. */
        run(L, "assert(log.info(nil,'recovered',true)); assert(log.flush())");
        lua_close(L);
    }
    ws_log_destroy(logger);
}

int main(void) {
    char directory[] = "/tmp/ws-log-c-XXXXXX";
    assert(mkdtemp(directory));
    char filter[256], concurrent[256], oom[256];
    snprintf(filter, sizeof filter, "%s/filter.log", directory);
    snprintf(concurrent, sizeof concurrent, "%s/concurrent.log", directory);
    snprintf(oom, sizeof oom, "%s/oom.log", directory);
    test_filter_order(filter);
    test_concurrent_lines(concurrent);
    test_allocation_failures(oom);
    assert(!unlink(filter)); assert(!unlink(concurrent)); assert(!unlink(oom));
    assert(!rmdir(directory));
    puts("log: deferred context, 800 concurrent complete lines, 48 Lua OOM boundaries passed");
    return 0;
}
