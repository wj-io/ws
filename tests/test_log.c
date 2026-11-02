#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#endif
#include "log/log.h"
#include "lauxlib.h"
#include "lualib.h"

#include <assert.h>
#include <stdbool.h>
#include <pthread.h>
#include <signal.h>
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
    const char *safety_patch;
} Worker;

static void *write_worker(void *context) {
    Worker *worker = context;
    lua_State *L = new_state(worker->logger, &worker->scope);
    run(L, worker->safety_patch);
    run(L,
        "for i=1,200 do\n"
        " if i%37==0 then\n"
        "  assert(log.set_format('{sys.moduleid}|{sys.thread}|{fields}'))\n"
        "  assert(log.set_name_level('concurrent','debug'))\n"
        "  assert(log.set_limits(safety_patch))\n"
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
    run(L,
        "assert(log.set_format('{sys.moduleid}|{sys.thread}|{fields}'))\n"
        "assert(log.set_limits({max_record_bytes=2048,max_nodes=300,max_string_bytes=2000,max_table_items=50}))\n");
    Worker workers[COUNT];
    pthread_t threads[COUNT];
    const char *names[] = {"worker#1", "worker#2", "worker#3", "worker#4"};
    const char *patches[] = {
        "safety_patch={max_depth=5}", "safety_patch={max_nodes=512}",
        "safety_patch={max_string_bytes=1024}", "safety_patch={max_table_items=24}",
    };
    for (int i = 0; i < COUNT; ++i) {
        workers[i] = (Worker){logger, {names[i], true, 0}, patches[i]};
        assert(!pthread_create(&threads[i], NULL, write_worker, &workers[i]));
    }
    for (int i = 0; i < COUNT; ++i) {
        assert(!pthread_join(threads[i], NULL));
        assert(workers[i].scope.collected == 200);
    }
    run(L,
        "local limits=log.get_limits()\n"
        "assert(limits.max_depth==5 and limits.max_nodes==512)\n"
        "assert(limits.max_string_bytes==1024 and limits.max_table_items==24)\n"
        "assert(limits.max_record_bytes==2048)\n"
        "assert(log.flush())\n");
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
        assert(luaL_loadstring(L,
            "log.set_limits({max_depth=4,max_record_bytes=2048})\n"
            "local limits=log.get_limits(); assert(limits.max_depth==4)\n"
            "return coroutine.wrap(function() return log.info(nil,'value',{nested={1,2,3}}) end)()") == LUA_OK);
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

static void test_broken_console(void) {
    struct sigaction inherited, desired = {0};
    desired.sa_handler = SIG_DFL;
    sigemptyset(&desired.sa_mask);
    assert(!sigaction(SIGPIPE, &desired, &inherited));
    sigset_t inherited_mask, test_mask;
    assert(!pthread_sigmask(SIG_SETMASK, NULL, &inherited_mask));
    test_mask = inherited_mask;
    sigdelset(&test_mask, SIGPIPE);
    assert(!pthread_sigmask(SIG_SETMASK, &test_mask, NULL));
    WsLogger *logger = ws_log_create();
    assert(logger);
    Scope scope = {"pipe", true, 0};
    lua_State *L = new_state(logger, &scope);
    run(L, "assert(log.set_output(nil,{type='console',stream='stdout'}))");
    assert(!fflush(stdout));
    int saved = dup(STDOUT_FILENO), descriptors[2];
    assert(saved >= 0 && !pipe(descriptors));
    assert(!close(descriptors[0]));
    assert(dup2(descriptors[1], STDOUT_FILENO) == STDOUT_FILENO);
    assert(!close(descriptors[1]));
    struct sigaction action_before, action_after;
    assert(!sigaction(SIGPIPE, NULL, &action_before));
    sigset_t mask_before, mask_after, blocked, previous, pending;
    assert(!pthread_sigmask(SIG_SETMASK, NULL, &mask_before));
    run(L,
        "local ok,err=log.info(nil,'broken',true)\n"
        "assert(ok==nil and err:find('LOG_IO',1,true),tostring(err))\n");
    assert(!pthread_sigmask(SIG_SETMASK, NULL, &mask_after));
    assert(sigismember(&mask_before, SIGPIPE) == sigismember(&mask_after, SIGPIPE));
    assert(!sigaction(SIGPIPE, NULL, &action_after));
    assert(action_before.sa_handler == action_after.sa_handler);
    assert(action_before.sa_flags == action_after.sa_flags);

    /* A policy change cannot drop a pending summary when the destination is
     * temporarily broken. Its bounded retired site is released after retry. */
    run(L,
        "assert(log.configure{rate_limit={enabled=true,rate=1,burst=1}})\n"
        "local ok,err=log.info(nil,'broken',true); assert(ok==nil and err:find('LOG_IO',1,true))\n"
        "assert(log.info(nil,'unpaired')==false)\n"
        "assert(log.configure{rate_limit={burst=2}})\n"
        "assert(log.status().sites==1 and log.status().summaries==0)\n");

    /* A signal deliberately blocked by the host remains the host's signal. */
    sigemptyset(&blocked); sigaddset(&blocked, SIGPIPE);
    assert(!pthread_sigmask(SIG_BLOCK, &blocked, &previous));
    assert(!raise(SIGPIPE));
    run(L, "local ok,err=log.info(nil,'blocked',true); assert(ok==nil and err:find('LOG_IO',1,true))");
    assert(!sigpending(&pending) && sigismember(&pending, SIGPIPE));
    int signal_number;
    assert(!sigwait(&blocked, &signal_number) && signal_number == SIGPIPE);
    assert(!pthread_sigmask(SIG_SETMASK, &previous, NULL));

    assert(dup2(saved, STDOUT_FILENO) == STDOUT_FILENO);
    assert(!close(saved));
    clearerr(stdout);
    run(L, "assert(log.flush()); assert(log.status().summaries==1 and log.status().sites==1)");
    lua_close(L);
    ws_log_destroy(logger);
    assert(!sigaction(SIGPIPE, &inherited, NULL));
    assert(!pthread_sigmask(SIG_SETMASK, &inherited_mask, NULL));
}

static int apply_baseline(lua_State *L) {
    WsLogger *logger = lua_touserdata(L, lua_upvalueindex(1));
    return ws_log_apply_config(L, logger, 1, 1);
}

static void test_controls(const char *path) {
    WsLogger *logger = ws_log_create();
    assert(logger);
    Scope scope = {"test#17", true, 0};
    lua_State *L = new_state(logger, &scope);
    lua_pushlightuserdata(L, logger);
    lua_pushcclosure(L, apply_baseline, 1);
    lua_setglobal(L, "baseline");
    output_file(L, path);
    run(L,
        "assert(log.set_format('{fields}'))\n"
        "assert(baseline{level='debug',limits={max_depth=7},names={strict={level='warn'}}})\n"
        "assert(log.get_config().level=='debug' and log.get_limits().max_depth==7)\n"
        "assert(log.set_level('error'))\n"
        "assert(baseline{level='info',limits={max_depth=5}})\n"
        "assert(log.get_config().level=='error' and log.get_limits().max_depth==5)\n"
        "assert(log.get_config().runtime_overrides.level=='error')\n"
        "local before=log.get_config()\n"
        "assert(not pcall(log.configure,{enabled=false,level='debug',limits={max_depth=17}}))\n"
        "assert(log.get_config().config_version==before.config_version and log.get_config().enabled)\n"
        "assert(not pcall(log.configure,{enabled=false,names={bad={output={type='file',filename='/no/ws/such/directory/fail.log'}}}}))\n"
        "assert(log.get_config().config_version==before.config_version)\n"
        "assert(log.set_enabled(false)); assert(log.error(nil,'unpaired')==false)\n"
        "assert(log.set_enabled(true)); assert(log.set_name_enabled('off',false))\n"
        "assert(log.error('off','unpaired')==false)\n"
        "assert(log.set_name_enabled('off',nil)); assert(log.is_enabled('off','error'))\n"
        "local id=log.mute({module='test#17',file='test/main.lua',line=23,level='error'},60000)\n"
        "assert(log.error(nil,'unpaired')==false)\n"
        "assert(log.list_mutes()[1].id==id and log.list_mutes()[1].rule.module=='test#17')\n"
        "assert(log.reset()); assert(log.get_config().level=='info' and log.get_limits().max_depth==5)\n"
        "assert(#log.list_mutes()==1)\n"
        "assert(log.unmute(id)); assert(not log.unmute(id))\n"
        "assert(log.mute({module='other'},10000)); assert(log.info(nil,'not_muted',true))\n"
        "assert(log.mute({},10000)); assert(log.info(nil,'unpaired')==false)\n");
    uint64_t deadline = ws_log_next_deadline(logger);
    assert(deadline);
    ws_log_tick(logger, deadline + 10000, 0);
    run(L,
        "assert(#log.list_mutes()==0)\n"
        "assert(log.get_config().rate_limit.enabled==false)\n"
        "assert(not pcall(log.set_format,nil))\n"
        "assert(log.set_level('debug'))\n");
    /* Reset restored the file baseline, so install a runtime route again. */
    output_file(L, path);
    run(L,
        "assert(log.configure{rate_limit={enabled=true,rate=1,burst=2,summary_interval_ms=100,max_sites=1},names={audit={rate_limit=false}}})\n"
        "assert(log.info(nil,'first',1)); assert(log.info(nil,'second',2))\n"
        "assert(log.info(nil,'unpaired')==false)\n"
        "assert(log.info('new','first',1)); assert(log.info('another','second',2))\n"
        "assert(log.info('unknown','unpaired')==false)\n"
        "for i=1,10 do assert(log.info('audit','exempt',i)) end\n"
        "local status=log.status()\n"
        "assert(status.sites==1 and status.suppressed==2 and status.overflow_count==1)\n"
        "assert(log.flush()); assert(log.status().summaries==2)\n"
        "local id=log.mute({},1000); assert(log.unmute(id))\n");
    lua_newtable(L);
    lua_pushliteral(L, "status"); lua_setfield(L, -2, "op");
    assert(ws_log_control(L, logger, -1) == 1);
    lua_getfield(L, -1, "ok"); assert(lua_toboolean(L, -1)); lua_settop(L, 0);
    lua_close(L);
    ws_log_destroy(logger);
    FILE *file = fopen(path, "r"); assert(file);
    unsigned summaries = 0;
    char line[4096];
    while (fgets(line, sizeof line, file)) if (strstr(line, "ws.log suppressed=1")) ++summaries;
    assert(summaries == 2);
    assert(!fclose(file));
}

static void test_control_oom(const char *path) {
    for (unsigned allowance = 0; allowance < 96; ++allowance) {
        WsLogger *logger = ws_log_create(); assert(logger);
        Scope scope = {"oom-config", true, 0};
        Allocator allocator = {false, 0};
        lua_State *L = lua_newstate(failing_allocator, &allocator, 5678); assert(L);
        luaL_openlibs(L);
        ws_log_push_api(L, logger, guard, context_of, &scope); lua_setglobal(L, "log");
        output_file(L, path);
        assert(luaL_loadstring(L,
            "log.configure{level='debug',limits={max_depth=8},names={strict={enabled=false}},rate_limit={enabled=true,rate=2,burst=3}}\n"
            "local config=log.get_config(); local state=log.status()\n"
            "local id=log.mute({name='a'},1000); log.list_mutes(); log.unmute(id)\n"
            "return config,state") == LUA_OK);
        allocator.enabled = true; allocator.remaining = allowance;
        int result = lua_pcall(L, 0, 2, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM);
        lua_settop(L, 0);
        run(L,
            "local c=log.get_config()\n"
            "assert((c.level=='debug' and c.limits.max_depth==8 and c.names.strict.enabled==false) or\n"
            " (c.level=='info' and c.limits.max_depth==3 and c.names.strict==nil))\n"
            "assert(log.set_enabled(true)); assert(log.set_level('info')); assert(log.flush())\n");
        lua_close(L); ws_log_destroy(logger);
    }
}

typedef struct GenerationWorker {
    WsLogger *logger;
    const char *first, *second;
    bool configure;
} GenerationWorker;

static void *generation_worker(void *opaque) {
    GenerationWorker *worker = opaque;
    Scope scope = {"generation", true, 0};
    lua_State *L = new_state(worker->logger, &scope);
    lua_pushstring(L, worker->first); lua_setglobal(L, "first_path");
    lua_pushstring(L, worker->second); lua_setglobal(L, "second_path");
    if (worker->configure) run(L,
        "local a={format='A|{fields}',output={type='file',filename=first_path,interval='none',max_bytes=0}}\n"
        "local b={format='B|{fields}',output={type='file',filename=second_path,interval='none',max_bytes=0}}\n"
        "for i=1,2000 do assert(log.configure(i%2==0 and a or b)) end\n");
    else run(L,
        "for i=1,3000 do assert(log.info(nil,'sequence',i,'value',{nested={1,2,3,4,5}})) end\n");
    lua_close(L);
    return NULL;
}

static void test_configuration_generations(const char *first, const char *second) {
    WsLogger *logger = ws_log_create(); assert(logger);
    Scope scope = {"generation", true, 0};
    lua_State *L = new_state(logger, &scope);
    output_file(L, first);
    run(L, "assert(log.set_format('A|{fields}'))");
    GenerationWorker workers[] = {{logger, first, second, true}, {logger, first, second, false}, {logger, first, second, false}};
    pthread_t threads[3];
    for (size_t i = 0; i < 3; ++i) assert(!pthread_create(&threads[i], NULL, generation_worker, &workers[i]));
    for (size_t i = 0; i < 3; ++i) assert(!pthread_join(threads[i], NULL));
    lua_close(L); ws_log_destroy(logger);
    const char *paths[] = {first, second};
    unsigned count = 0;
    for (size_t i = 0; i < 2; ++i) {
        FILE *file = fopen(paths[i], "r"); assert(file);
        char line[4096];
        while (fgets(line, sizeof line, file)) {
            assert(line[0] == (i ? 'B' : 'A') && line[1] == '|');
            assert(line[strlen(line) - 1] == '\n');
            ++count;
        }
        assert(!fclose(file));
    }
    assert(count == 6000);
}

int main(void) {
    char directory[] = "/tmp/ws-log-c-XXXXXX";
    assert(mkdtemp(directory));
    char filter[256], concurrent[256], oom[256], controls[256], gen_a[256], gen_b[256];
    snprintf(filter, sizeof filter, "%s/filter.log", directory);
    snprintf(concurrent, sizeof concurrent, "%s/concurrent.log", directory);
    snprintf(oom, sizeof oom, "%s/oom.log", directory);
    snprintf(controls, sizeof controls, "%s/controls.log", directory);
    snprintf(gen_a, sizeof gen_a, "%s/generation-a.log", directory);
    snprintf(gen_b, sizeof gen_b, "%s/generation-b.log", directory);
    test_configuration_generations(gen_a, gen_b);
    test_controls(controls);
    test_control_oom(oom);
    test_filter_order(filter);
    test_concurrent_lines(concurrent);
    test_allocation_failures(oom);
    test_broken_console();
    assert(!unlink(filter)); assert(!unlink(concurrent)); assert(!unlink(oom)); assert(!unlink(controls));
    assert(!unlink(gen_a)); assert(!unlink(gen_b));
    assert(!rmdir(directory));
    puts("log: deferred context, 6800 concurrent generation-consistent lines, 144 Lua OOM boundaries, controls/baseline/mutes/rate summaries and SIGPIPE recovery passed");
    return 0;
}
