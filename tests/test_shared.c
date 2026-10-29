#include "shared/shared.h"
#include "lauxlib.h"
#include "lualib.h"

#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void run(lua_State *L, const char *source) {
    int result = luaL_dostring(L, source);
    if (result != LUA_OK) {
        fprintf(stderr, "shared test failed: %s\nsource: %s\n", lua_tostring(L, -1), source);
        abort();
    }
    lua_settop(L, 0);
}

static lua_State *new_state(WsSharedRegistry *registry, const char *name, uint64_t incarnation) {
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    ws_shared_push_api(L, registry, name, incarnation);
    lua_setglobal(L, "shared");
    run(L,
        "function rejects(code, fn)\n"
        " local ok, message = pcall(fn)\n"
        " assert(not ok, 'expected rejection: '..code)\n"
        " assert(tostring(message):find(code, 1, true), tostring(message))\n"
        "end\n");
    return L;
}

static void define(WsSharedRegistry *registry, const char *name, size_t bytes) {
    char error[128] = {0};
    if (!ws_shared_define(registry, name, "config", bytes, error, sizeof(error))) {
        fprintf(stderr, "define failed: %s\n", error);
        abort();
    }
}

static void test_basics(WsSharedRegistry *registry) {
    lua_State *publisher = new_state(registry, "config", 1);
    lua_State *reader = new_state(registry, "room#1", 1);
    run(reader,
        "h = shared.open('global_config')\n"
        "rejects('SHARED_NOT_READY', function() h:get('limit') end)\n"
        "rejects('SHARED_NOT_READY', function() h:snapshot() end)\n"
        "rejects('NOT_DATA_PUBLISHER', function() shared.writer('global_config') end)\n"
        "rejects('NO_SHARED_DATA', function() shared.open('missing') end)\n");
    run(publisher,
        "w = shared.writer('global_config')\n"
        "assert(w:version() == 0)\n"
        "input = {limit=10, flag=false, nested={value=100, message='hello\\0world'}, array={7,8,9}, ['a\\0b']='nul-key', [9]='integer-key'}\n"
        "assert(w:publish(input, 0) == 1)\n"
        "input.nested.value = -999\n"
        "assert(w:version() == 1)\n");
    run(reader,
        "local value, version = h:get('limit'); assert(value == 10 and version == 1)\n"
        "local absent, av = h:get('missing'); assert(absent == nil and av == 1)\n"
        "assert(h:get('flag') == false)\n"
        "assert(h:get('a\\0b') == 'nul-key')\n"
        "assert(h:get(9) == 'integer-key')\n"
        "assert(h:get('nested','value') == 100)\n"
        "assert(h:get('nested','message') == 'hello\\0world')\n"
        "s = h:snapshot(); assert(s:version() == 1)\n"
        "old = h:get('nested')\n"
        "assert(type(old) == 'userdata')\n"
        "assert(#s:root().array == 3)\n"
        "assert(s:root().array[2] == 8)\n"
        "local values = {}; for key,v in pairs(s:root().array) do values[key]=v end\n"
        "assert(values[1] == 7 and values[3] == 9)\n"
        "rejects('SHARED_NOT_ARRAY', function() return #old end)\n"
        "rejects('SHARED_READ_ONLY', function() old.value=1 end)\n"
        "assert(not pcall(rawset, old, 'value', 1))\n"
        "assert(not pcall(table.insert, s:root().array, 4))\n"
        "assert(not pcall(setmetatable, old, {}))\n");

    WsSharedStats before, after;
    assert(ws_shared_stats(registry, "global_config", &before));
    lua_State *second_reader = new_state(registry, "room#2", 1);
    run(second_reader, "local handle = shared.open('global_config'); assert(handle:get('nested','value') == 100)");
    run(second_reader, "collectgarbage('collect')");
    assert(ws_shared_stats(registry, "global_config", &after));
    assert(before.current_bytes == after.current_bytes && before.current_nodes == after.current_nodes);
    assert(before.live_versions == after.live_versions); /* readers did not copy the tree */
    lua_close(second_reader);

    run(publisher, "assert(w:publish({limit=20,nested={value=200},array={}}, 1) == 2)");
    run(reader,
        "local value, version = h:get('limit'); assert(value == 20 and version == 2)\n"
        "assert(s:get('limit') == 10 and old.value == 100)\n"
        "assert(s:root().nested.value == 100)\n"
        "assert(#h:get('array') == 0)\n"
        "s:close(); s:close()\n"
        "rejects('CLOSED_VIEW', function() s:get('limit') end)\n"
        "assert(old.value == 100)\n");
    run(publisher,
        "rejects('DATA_VERSION_CONFLICT', function() w:publish({limit=-1},1) end)\n"
        "assert(w:version() == 2)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish(1,2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({fn=function()end},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() local t={};t.self=t;w:publish(t,2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish(setmetatable({},{}),2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({[true]=1},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({x=0/0},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({x=math.huge},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({x=io.stdout},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() w:publish({x=coroutine.create(function()end)},2) end)\n"
        "rejects('INVALID_SHARED_VALUE', function() local root={}; local t=root; for i=1,100 do t.next={};t=t.next end;w:publish(root,2) end)\n"
        "assert(w:version() == 2)\n");

    run(reader,
        "old=nil; s=nil; collectgarbage('collect')\n"
        "do local temporary=h:snapshot(); child=temporary:root().nested end\n"
        "collectgarbage('collect'); assert(child.value == 200)\n"
        "do local scoped <close> = h:snapshot(); escaped=scoped:root().nested end\n"
        "rejects('CLOSED_VIEW', function() return escaped.value end)\n"
        "local temporary=h:snapshot(); iterator = pairs(temporary:root()); temporary:close()\n"
        "rejects('CLOSED_VIEW', function() iterator() end)\n");
    run(publisher, "assert(w:publish({nested={value=300}},2) == 3)");
    run(reader,
        "assert(child.value == 200 and h:get('nested','value') == 300)\n"
        "child=nil; escaped=nil; iterator=nil; collectgarbage('collect')\n");
    run(publisher, "collectgarbage('collect')");
    assert(ws_shared_stats(registry, "global_config", &after));
    assert(after.live_versions == 1 && after.leases == 0);
    assert(after.allocated_bytes == after.current_bytes);

    ws_shared_revoke(registry, "config", 1);
    ws_shared_attach(registry, "config", 1); /* no resurrection by a late attach */
    run(publisher,
        "rejects('STALE_WRITER', function() w:version() end)\n"
        "rejects('STALE_WRITER', function() w:publish({},3) end)\n"
        "rejects('STALE_WRITER', function() shared.writer('global_config') end)\n");
    run(reader, "assert(h:get('nested','value') == 300)");
    ws_shared_attach(registry, "config", 2);
    ws_shared_attach(registry, "config", 1); /* cannot roll writer generation back */
    run(publisher, "rejects('STALE_WRITER', function() w:publish({},3) end)");
    lua_State *replacement = new_state(registry, "config", 2);
    run(replacement,
        "local writer=shared.writer('global_config'); assert(writer:version()==3)\n"
        "assert(writer:publish({nested={value=400}},3)==4)\n");
    run(reader, "assert(h:get('nested','value') == 400)");
    lua_close(replacement);
    lua_close(reader);
    lua_close(publisher);
    assert(ws_shared_stats(registry, "global_config", &after));
    assert(after.leases == 0 && after.live_versions == 1);
    puts("shared: isolated VMs, versions, readonly views, leases and restart passed");
}

static int execution_allowed(void *context) { return *(int *)context; }

static void test_guard_and_budget(WsSharedRegistry *registry) {
    lua_State *L = new_state(registry, "config", 2);
    run(L,
        "writer=shared.writer('small')\n"
        "writer:publish({x=1},0)\n"
        "h=shared.open('small'); s=h:snapshot(); v=s:root(); it=pairs(v)\n"
        "rejects('SHARED_BUDGET_EXCEEDED', function() writer:publish({x=string.rep('z',100000)},1) end)\n"
        "assert(writer:version()==1 and h:get('x')==1)\n");
    int allowed = 0;
    ws_shared_set_guard(L, execution_allowed, &allowed);
    run(L,
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() shared.open('small') end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() shared.writer('small') end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() shared.info('small') end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() h:get('x') end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() h:snapshot() end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() s:get('x') end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() s:version() end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() return v.x end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() it() end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() writer:version() end)\n"
        "rejects('PREPARE_EFFECT_FORBIDDEN', function() writer:publish({},1) end)\n"
        "s:close()\n");
    allowed = 1;
    run(L, "assert(h:get('x')==1); s=nil;v=nil;it=nil;collectgarbage('collect')");
    lua_close(L);
    WsSharedStats stats;
    assert(ws_shared_stats(registry, "small", &stats));
    assert(stats.leases == 0 && stats.allocated_bytes == stats.current_bytes);
    puts("shared: prepare guard and aggregate native-memory budget passed");
}

static void test_pinned_budget(WsSharedRegistry *registry) {
    lua_State *L = new_state(registry, "config", 2);
    run(L,
        "local writer=shared.writer('pinned_budget')\n"
        "local h=shared.open('pinned_budget')\n"
        "local input={blob=string.rep('x',1200)}\n"
        "local version=writer:publish(input,0)\n"
        "local pins={}; local failed=false\n"
        "for i=1,20 do\n"
        " pins[#pins+1]=h:snapshot()\n"
        " local ok,result=pcall(writer.publish,writer,input,version)\n"
        " if not ok then\n"
        "  assert(tostring(result):find('SHARED_BUDGET_EXCEEDED',1,true));failed=true;break\n"
        " end\n"
        " version=result\n"
        "end\n"
        "assert(failed and writer:version()==version)\n"
        "assert(pins[1]:get('blob') == input.blob)\n"
        "for _,pin in ipairs(pins) do pin:close() end\n"
        "assert(writer:publish(input,version)==version+1)\n"
        "pins=nil;collectgarbage('collect')\n");
    lua_close(L);
    WsSharedStats stats;
    assert(ws_shared_stats(registry, "pinned_budget", &stats));
    assert(stats.leases == 0 && stats.live_versions == 1);
    assert(stats.allocated_bytes == stats.current_bytes);
    puts("shared: retained historical versions consume capacity until actually released");
}

typedef struct ReaderThread { WsSharedRegistry *registry; int index; } ReaderThread;
static void *read_thread(void *argument) {
    ReaderThread *thread = argument;
    char name[32];
    snprintf(name, sizeof(name), "reader#%d", thread->index);
    lua_State *L = new_state(thread->registry, name, 1);
    run(L,
        "local h=shared.open('concurrent')\n"
        "for i=1,5000 do\n"
        " local s <close> = h:snapshot()\n"
        " local x=s:get('x'); local negative=s:get('negative')\n"
        " assert(x + negative == 0)\n"
        " local latest,version=h:get('x'); assert(latest>=0 and version>=1)\n"
        "end\n");
    lua_close(L);
    return NULL;
}

static void test_concurrency(WsSharedRegistry *registry) {
    lua_State *publisher = new_state(registry, "config", 2);
    run(publisher, "w=shared.writer('concurrent'); assert(w:publish({x=0,negative=0},0)==1)");
    enum { READER_COUNT = 3 };
    pthread_t readers[READER_COUNT];
    ReaderThread arguments[READER_COUNT];
    for (int i=0; i<READER_COUNT; ++i) {
        arguments[i] = (ReaderThread){registry,i+1};
        assert(pthread_create(&readers[i], NULL, read_thread, &arguments[i]) == 0);
    }
    run(publisher,
        "for x=1,2000 do\n"
        " local version=w:version(); assert(w:publish({x=x,negative=-x},version)==version+1)\n"
        "end\n");
    for (int i=0; i<READER_COUNT; ++i) assert(pthread_join(readers[i], NULL) == 0);
    lua_close(publisher);
    WsSharedStats stats;
    assert(ws_shared_stats(registry, "concurrent", &stats));
    assert(stats.current_version == 2001 && stats.live_versions == 1 && stats.leases == 0);
    assert(stats.allocated_bytes == stats.current_bytes);
    puts("shared: concurrent publish/acquire and cross-field snapshot consistency passed");
}

typedef struct FailingAllocator { bool enabled; size_t remaining; } FailingAllocator;
static void *failing_allocator(void *context, void *pointer, size_t old_size, size_t new_size) {
    (void)old_size;
    FailingAllocator *allocator = context;
    if (!new_size) { free(pointer); return NULL; }
    if (allocator->enabled) {
        if (!allocator->remaining) return NULL;
        --allocator->remaining;
    }
    return realloc(pointer, new_size);
}

static void test_lua_allocation_failures(WsSharedRegistry *registry) {
    for (size_t allowance = 0; allowance < 32; ++allowance) {
        FailingAllocator allocator = {false,0};
        lua_State *L = lua_newstate(failing_allocator, &allocator, 1234);
        assert(L);
        luaL_openlibs(L);
        ws_shared_push_api(L, registry, "config", 2);
        lua_setglobal(L, "shared");
        run(L,
            "w=shared.writer('global_config'); h=shared.open('global_config')\n"
            "input={nested={value=500,message=string.rep('a',1000)}}\n");
        const char *operation =
            "local v=w:publish(input,w:version()); "
            "local s <close> = h:snapshot(); "
            "local child=s:root().nested; "
            "local str=child.message; assert(#str==1000); "
            "local newest=h:get('nested'); return newest.value";
        assert(luaL_loadstring(L, operation) == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int result = lua_pcall(L, 0, 1, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM);
        lua_settop(L, 0);
        lua_close(L);
        WsSharedStats stats;
        assert(ws_shared_stats(registry, "global_config", &stats));
        assert(stats.leases == 0 && stats.live_versions == 1);
        assert(stats.allocated_bytes == stats.current_bytes);
    }
    puts("shared: injected Lua allocation failures release native candidates and pins");
}

int main(void) {
    WsSharedRegistry *registry = ws_shared_create();
    assert(registry);
    define(registry, "global_config", 32*1024*1024);
    define(registry, "small", 4096);
    define(registry, "concurrent", 32*1024*1024);
    define(registry, "pinned_budget", 4096);
    ws_shared_attach(registry, "config", 1);
    test_basics(registry);
    test_guard_and_budget(registry);
    test_pinned_budget(registry);
    test_concurrency(registry);
    test_lua_allocation_failures(registry);
    ws_shared_destroy(registry);
    puts("shared: all tests passed");
    return 0;
}
