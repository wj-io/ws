#include "diagnostics/profiler.h"
#include "message/codec.h"
#include "lauxlib.h"
#include "lualib.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static unsigned checks;

#define CHECK(value) do { assert(value); ++checks; } while (0)

static lua_Integer field(lua_State *L, int index, const char *name) {
    index = lua_absindex(L, index);
    lua_getfield(L, index, name);
    lua_Integer result = lua_tointeger(L, -1);
    lua_pop(L, 1);
    return result;
}

static const char *source(void *context, const char *raw, int *line, int *last_line) {
    (void)line; (void)last_line;
    (void)context;
    return raw && raw[0] == '@' ? raw + 1 : raw;
}

static int run(WsProfiler *p, lua_State *co) {
    int results;
    ws_profiler_resume(p, co);
    int status = lua_resume(co, NULL, 0, &results);
    ws_profiler_suspend(p, co, status);
    return status;
}

static lua_State *coroutine(lua_State *L, const char *text) {
    lua_State *co = lua_newthread(L);
    CHECK(luaL_loadbufferx(co, text, strlen(text), "@order/pricing.lua", "t") == LUA_OK);
    return co;
}

static int result(WsProfiler *p, lua_State *L) {
    ws_profiler_push_result(p, L);
    CHECK(lua_istable(L, -1));
    WsPayload payload = {0}; char error[256];
    CHECK(ws_payload_encode(L, -1, 1, 4 * 1024 * 1024, &payload, error, sizeof error));
    ws_payload_clear(&payload);
    return lua_gettop(L);
}

static void test_samples(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    WsProfiler *p = ws_profiler_create("lua-samples", "order/*:*");
    CHECK(p != NULL);
    lua_State *co = coroutine(L, "local function price(n) local x=0; for i=1,n do x=x+i end return x end return price(100000)");
    ws_profiler_register_coroutine(p, co, L, "order#2", 9, 42, source, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    CHECK(field(L, report, "observed_samples") > 0);
    CHECK(field(L, report, "unknown_coroutines") == 0);
    CHECK(field(L, report, "memory_bytes") < 16 * 1024 * 1024);
    lua_getfield(L, report, "speedscope");
    lua_getfield(L, -1, "profiles");
    lua_rawgeti(L, -1, 1);
    lua_getfield(L, -1, "unit");
    CHECK(strcmp(lua_tostring(L, -1), "none") == 0);
    lua_pop(L, 1);
    lua_getfield(L, -1, "samples");
    size_t samples = lua_rawlen(L, -1);
    CHECK(samples > 0);
    lua_pop(L, 1);
    lua_getfield(L, -1, "weights");
    CHECK(lua_rawlen(L, -1) == samples);
    lua_settop(L, report);
    ws_profiler_unregister_coroutine(p, co);
    lua_close(L);
    ws_profiler_unregister_vm(p, L); /* C bookkeeping must not touch closed L. */
    ws_profiler_destroy(p);
}

static void test_waiting_and_calls(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    WsProfiler *p = ws_profiler_create("calls", NULL);
    CHECK(p != NULL);
    lua_State *co = coroutine(L, "local function wait() coroutine.yield(); return 7 end local x=wait(); return x");
    ws_profiler_register_coroutine(p, co, L, "order", 1, 7, source, NULL);
    CHECK(run(p, co) == LUA_YIELD);
    struct timespec delay = {.tv_sec=0, .tv_nsec=20000000};
    (void)nanosleep(&delay, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    lua_getfield(L, report, "invocations");
    size_t count = lua_rawlen(L, -1);
    CHECK(count > 0);
    int saw_wait = 0;
    for (size_t i = 1; i <= count; ++i) {
        lua_rawgeti(L, -1, (lua_Integer)i);
        lua_Integer duration = field(L, -1, "duration_ns");
        lua_Integer running = field(L, -1, "running_ns");
        if (duration > 10000000 && running < duration - 10000000) saw_wait = 1;
        CHECK(running <= duration);
        lua_pop(L, 1);
    }
    CHECK(saw_wait);
    lua_pop(L, 1);
    lua_getfield(L, report, "traceEvents");
    CHECK(lua_rawlen(L, -1) == 2);
    lua_settop(L, report);
    ws_profiler_unregister_vm(p, L);
    lua_close(L);
    ws_profiler_destroy(p);
}

static void test_tail_and_error(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    WsProfiler *p = ws_profiler_create("calls", NULL);
    lua_State *co = coroutine(L, "local function tail(n) if n==0 then return 0 end return tail(n-1) end local n=tail(8); pcall(function() error('expected') end); return n");
    ws_profiler_register_coroutine(p, co, L, "order", 1, 7, source, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    CHECK(field(L, report, "tail_replaced") >= 8);
    CHECK(field(L, report, "incomplete") > 0);
    ws_profiler_unregister_vm(p, L);
    lua_close(L);
    ws_profiler_destroy(p);
}

static void test_bounded_collection(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    luaL_openlibs(L);
    WsProfiler *p = ws_profiler_create("calls", NULL);
    lua_State *co = coroutine(L, "local function price(n) return n+1 end local x=0 for i=1,10000 do x=price(x) end return x");
    ws_profiler_register_coroutine(p, co, L, "order", 1, 7, source, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    CHECK(field(L, report, "dropped") > 0);
    lua_getfield(L, report, "status");
    CHECK(strcmp(lua_tostring(L, -1), "PARTIAL") == 0);
    lua_pop(L, 1);
    lua_getfield(L, report, "invocations");
    CHECK(lua_rawlen(L, -1) == (size_t)field(L, report, "export_invocation_limit"));
    ws_profiler_unregister_vm(p, L);
    lua_close(L);
    ws_profiler_destroy(p);
}

static void test_retired_slots_are_reused(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    WsProfiler *p = ws_profiler_create("calls", NULL);
    CHECK(p != NULL);
    for (unsigned i = 0; i < 600; ++i) {
        lua_State *co = coroutine(L, "return 42");
        ws_profiler_register_coroutine(p, co, L, "worker", 1, i + 1, source, NULL);
        CHECK(run(p, co) == LUA_OK);
        ws_profiler_unregister_coroutine(p, co);
        lua_pop(L, 1);
        (void)lua_gc(L, LUA_GCCOLLECT);
    }
    int report = result(p, L);
    CHECK(field(L, report, "coroutines_observed") == 600);
    CHECK(field(L, report, "unknown_coroutines") == 0);
    CHECK(field(L, report, "coroutine_metadata_evicted") == 88);
    lua_getfield(L, report, "coroutines");
    CHECK(lua_rawlen(L, -1) == 512);
    lua_rawgeti(L, -1, 1); CHECK(field(L, -1, "id") == 89); lua_pop(L, 1);
    lua_rawgeti(L, -1, 512); CHECK(field(L, -1, "id") == 600);
    ws_profiler_unregister_vm(p, L);
    lua_close(L);
    ws_profiler_destroy(p);
}

static void test_symbol_and_control_output_bounds(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    WsProfiler *p = ws_profiler_create("calls", NULL);
    CHECK(p != NULL);
    char *code = malloc(128000);
    CHECK(code != NULL);
    size_t used = (size_t)snprintf(code, 128000, "local f={}\n");
    for (unsigned i = 1; i <= 700; ++i)
        used += (size_t)snprintf(code + used, 128000 - used, "f[%u]=function() return %u end\nf[%u]()\n", i, i, i);
    lua_State *co = coroutine(L, code);
    free(code);
    ws_profiler_register_coroutine(p, co, L, "worker", 1, 1, source, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    lua_getfield(L, report, "frames");
    CHECK(lua_rawlen(L, -1) == 512);
    ws_profiler_unregister_vm(p, L);
    lua_close(L);
    ws_profiler_destroy(p);
}

static const char *mapped_source(void *context, const char *raw, int *line, int *last_line) {
    (void)context; (void)raw;
    *line = *line > 0 ? *line + 100 : 0;
    *last_line = *last_line > 0 ? *last_line + 100 : 0;
    return "original/project.ws";
}

static void test_exact_instance_reservoir_and_mapped_lines(void) {
    lua_State *L = luaL_newstate();
    CHECK(L != NULL);
    WsProfiler *p = ws_profiler_create("lua-samples", NULL);
    CHECK(p != NULL);
    ws_profiler_select_instance(p, "worker#3", 7);
    lua_State *other = coroutine(L, "local function excluded() local n=0 for i=1,100000 do n=n+i end return n end return excluded()");
    ws_profiler_register_coroutine(p, other, L, "worker#3", 6, 1, mapped_source, NULL);
    CHECK(run(p, other) == LUA_OK);
    lua_State *selected = coroutine(L, "local function included() local n=0 for i=1,2000000 do n=n+i end return n end return included()");
    ws_profiler_register_coroutine(p, selected, L, "worker#3", 7, 2, mapped_source, NULL);
    CHECK(run(p, selected) == LUA_OK);
    int report = result(p, L);
    CHECK(field(L, report, "observed_samples") > 128);
    lua_getfield(L, report, "frames");
    CHECK(lua_rawlen(L, -1) > 1);
    lua_rawgeti(L, -1, 2);
    lua_getfield(L, -1, "file");
    CHECK(strcmp(lua_tostring(L, -1), "original/project.ws") == 0); lua_pop(L, 1);
    CHECK(field(L, -1, "line") == 101);
    CHECK(field(L, -1, "samples") == 128);
    lua_settop(L, report);
    lua_getfield(L, report, "sample_metadata");
    CHECK(lua_rawlen(L, -1) == 128);
    lua_Integer latest = 0;
    for (int i = 1; i <= 128; ++i) {
        lua_rawgeti(L, -1, i);
        CHECK(field(L, -1, "coroutine") == 2);
        lua_Integer at = field(L, -1, "at_ns");
        if (at > latest) latest = at;
        lua_pop(L, 1);
    }
    CHECK(latest > field(L, report, "duration_ns") / 2);
    ws_profiler_unregister_vm(p, L); lua_close(L); ws_profiler_destroy(p);
}

static void test_combined_cpu_counts_and_yield_wait(void) {
    lua_State *L = luaL_newstate(); CHECK(L != NULL); luaL_openlibs(L);
    WsProfiler *p = ws_profiler_create("lua-samples-calls", NULL); CHECK(p != NULL);
    ws_profiler_select_instance(p, "worker#3", 7);
    lua_State *co = coroutine(L,
        "local function leaf() local n=0 for i=1,100000 do n=n+i end return n end\n"
        "local function parent() for i=1,4 do leaf() end coroutine.yield();for i=1,3 do leaf() end end\n"
        "parent()");
    ws_profiler_register_coroutine(p, co, L, "worker#3", 7, 1, source, NULL);
    CHECK(run(p, co) == LUA_YIELD);
    struct timespec delay = {0, 20000000}; (void)nanosleep(&delay, NULL);
    CHECK(run(p, co) == LUA_OK);
    int report = result(p, L);
    lua_getfield(L, report, "function_metrics_available"); CHECK(lua_toboolean(L, -1)); lua_pop(L, 1);
    lua_getfield(L, report, "thread_cpu_available"); bool cpu = lua_toboolean(L, -1); lua_pop(L, 1);
    CHECK(field(L, report, "observed_samples") > 0);
    lua_getfield(L, report, "frames");
    int frames = lua_gettop(L), saw_leaf = 0, saw_parent = 0;
    lua_Integer self_cpu = 0;
    for (size_t i = 1; i <= lua_rawlen(L, frames); ++i) {
        lua_rawgeti(L, frames, (lua_Integer)i);
        int frame = lua_gettop(L);
        self_cpu += field(L, frame, "observed_self_cpu_ns");
        CHECK(field(L, frame, "observed_self_cpu_ns") <= field(L, frame, "observed_cpu_ns"));
        lua_getfield(L, frame, "name"); const char *name = lua_tostring(L, -1);
        if (!strcmp(name, "leaf")) {
            saw_leaf = 1;
            CHECK(field(L, frame, "entered_calls") == 7);
            CHECK(field(L, frame, "completed") == 7);
            CHECK(field(L, frame, "incomplete") == 0);
            if (cpu) CHECK(field(L, frame, "self_cpu_ns") > 0);
        }
        if (!strcmp(name, "parent")) {
            saw_parent = 1;
            CHECK(field(L, frame, "entered_calls") == 1);
            CHECK(field(L, frame, "completed") == 1);
            CHECK(field(L, frame, "elapsed_ns") - field(L, frame, "running_ns") >= 15000000);
        }
        lua_pop(L, 2);
    }
    CHECK(saw_leaf && saw_parent);
    CHECK(self_cpu <= field(L, report, "selected_cpu_ns"));
    CHECK(field(L, report, "selected_running_ns") < field(L, report, "duration_ns"));
    lua_getfield(L, report, "invocations"); CHECK(lua_rawlen(L, -1) == 0);
    ws_profiler_unregister_vm(p, L); lua_close(L); ws_profiler_destroy(p);
}

#include "wsio_test.h"
int main(void) {
    initialize_test_wsio();
    CHECK(ws_profiler_create("invalid", NULL) == NULL);
    test_samples();
    test_combined_cpu_counts_and_yield_wait();
    test_exact_instance_reservoir_and_mapped_lines();
    test_waiting_and_calls();
    test_tail_and_error();
    test_bounded_collection();
    test_retired_slots_are_reused();
    test_symbol_and_control_output_bounds();
    printf("profiler: %u checks passed\n", checks);
    return 0;
}
