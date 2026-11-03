#include "lauxlib.h"
#include "lua.h"
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Allocation {
    size_t bytes, remaining, forced;
    int armed, transient, raw_returned, raw_delta, raw_null, raw_error;
    int long_message;
} Allocation;

static char long_text[4097];

static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    Allocation *a = context;
    if (!pointer)
        old = 0;
    if (!size) {
        free(pointer);
        a->bytes -= old;
        return NULL;
    }
    if (a->armed && size > old && a->remaining) {
        ++a->forced;
        if (a->remaining != SIZE_MAX)
            --a->remaining;
        return NULL;
    }
    void *next = realloc(pointer, size);
    if (next)
        a->bytes = a->bytes - old + size;
    return next;
}

static Allocation *state(lua_State *L) {
    void *context;
    (void)lua_getallocf(L, &context);
    return context;
}

static void arm(Allocation *a) {
    a->armed = 1;
    /* The initial allocation and its emergency-GC retry both fail. Later
     * allocations recover in transient mode, exposing accidental ERRRUN. */
    a->remaining = a->transient ? 2 : SIZE_MAX;
}

static const char *formatted(lua_State *L, const char *format, ...) {
    va_list args;
    va_start(args, format);
    const char *message = lua_pushvfstring(L, format, args);
    va_end(args);
    return message;
}

static int raw_formatter(lua_State *L) {
    Allocation *a = state(L);
    int before = lua_gettop(L);
    arm(a);
    const char *message = a->long_message ? formatted(L, "%s/%d", long_text, 1234567)
                                          : formatted(L, "raw formatter %d", 1234567);
    a->raw_returned = 1;
    a->raw_null = message == NULL;
    a->raw_delta = lua_gettop(L) - before;
    a->raw_error = a->raw_delta == 1 && lua_type(L, -1) == LUA_TSTRING &&
                   !strcmp(lua_tostring(L, -1), "not enough memory");
    return a->raw_delta;
}

static int auxiliary_error(lua_State *L) {
    Allocation *a = state(L);
    arm(a);
    if (a->long_message)
        return luaL_error(L, "%s/%d", long_text, 7654321);
    return luaL_error(L, "unique auxiliary formatter %d", 7654321);
}

static void complete(lua_State *L, Allocation *a) {
    assert(a->forced >= 2);
    if (a->transient) {
        assert(a->forced == 2);
        assert(a->remaining == 0);
    }
    lua_close(L);
    assert(a->bytes == 0);
}

static void check_report_only(int transient, int long_message) {
    Allocation a = {.transient = transient, .long_message = long_message};
    lua_State *L = lua_newstate(allocate, &a, 0);
    assert(L);
    lua_pushcfunction(L, raw_formatter);
    int status = lua_pcall(L, 0, LUA_MULTRET, 0);
    /* lua_pushvfstring is a reporting API in Lua5.5. It must return normally
     * with NULL and exactly one preallocated memory-error stack value. */
    assert(status == LUA_OK);
    assert(a.raw_returned && a.raw_null && a.raw_delta == 1 && a.raw_error);
    assert(lua_gettop(L) == 1);
    complete(L, &a);
}

static void check_auxiliary_error(int transient, int long_message, int warm_where) {
    Allocation a = {.transient = transient, .long_message = long_message};
    lua_State *L = lua_newstate(allocate, &a, 0);
    assert(L);
    if (warm_where) {
        /* Keep a nonempty source prefix alive. The second formatting stage
         * fails; a recovered concat must never turn ERRMEM into ERRRUN. */
        lua_pushliteral(L, "oom.lua:1: ");
        (void)luaL_ref(L, LUA_REGISTRYINDEX);
        lua_pushcfunction(L, auxiliary_error);
        lua_setglobal(L, "trigger");
        assert(luaL_loadbufferx(L, "trigger()", sizeof "trigger()" - 1, "@oom.lua", "t") == LUA_OK);
    } else {
        /* A fresh state has no retained empty where-prefix. This exercises
         * failure in luaL_where before luaL_error starts its va_list. */
        lua_pushcfunction(L, auxiliary_error);
    }
    int status = lua_pcall(L, 0, 0, 0);
    assert(status == LUA_ERRMEM);
    assert(lua_gettop(L) == 1);
    assert(lua_type(L, -1) == LUA_TSTRING);
    assert(!strcmp(lua_tostring(L, -1), "not enough memory"));
    complete(L, &a);
}

int main(void) {
    memset(long_text, 'x', sizeof long_text - 1);
    for (int transient = 0; transient < 2; ++transient) {
        for (int long_message = 0; long_message < 2; ++long_message) {
            check_report_only(transient, long_message);
            check_auxiliary_error(transient, long_message, 1);
        }
        check_auxiliary_error(transient, 0, 0);
    }
    puts("Lua OOM formatting: report-only stack contract and ERRMEM survive permanent/transient failures");
    return 0;
}
