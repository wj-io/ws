#include "buffer/bytebuf.h"
#include "lauxlib.h"
#include "lualib.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Fault {
    size_t live;
    long fail_after;
} Fault;
static void *fault_alloc(void *context, void *pointer, size_t old, size_t size) {
    Fault *f = context;
    if (!size) {
        assert(f->live >= old);
        f->live -= old;
        free(pointer);
        return NULL;
    }
    if (f->fail_after == 0)
        return NULL;
    if (f->fail_after > 0)
        f->fail_after--;
    void *next = realloc(pointer, size);
    if (next)
        f->live = f->live - old + size;
    return next;
}
static void run(lua_State *L, const char *source) {
    if (luaL_dostring(L, source) != LUA_OK) {
        fprintf(stderr, "%s\n", lua_tostring(L, -1));
        abort();
    }
}
static lua_State *state(WsBufOwner *owner) {
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    ws_bytebuf_bind(L, owner);
    luaL_requiref(L, "ws.bytebuf", ws_bytebuf_open, 0);
    lua_setglobal(L, "buf");
    return L;
}
static int push_borrowed(lua_State *L) {
    ws_bytebuf_push(L, lua_touserdata(L, 1));
    return 1;
}
static int push_pin_borrowed(lua_State *L) {
    ws_bytebuf_push_pin(L, lua_touserdata(L, 1), lua_touserdata(L, 2));
    return 1;
}
static void native_lifetimes(void) {
    Fault fault = {0, -1};
    char error[128];
    WsBufPool *pool = ws_buf_pool_create(NULL, fault_alloc, &fault, error, sizeof error);
    assert(pool);
    WsBufOwner *a = ws_buf_owner_create(pool, error, sizeof error),
               *b = ws_buf_owner_create(pool, error, sizeof error);
    assert(a && b);
    WsByteBuf *source = NULL, *slice = NULL, *composite = NULL, *received = NULL;
    WsBufPin *original = NULL, *derived = NULL;
    assert(ws_buf_new(a, 16, 1024, &source, error, sizeof error));
    assert(ws_buf_write(source, "abcdef", 6, error, sizeof error));
    assert(ws_buf_read_pin(source, 0, 6, &original, error, sizeof error));
    struct iovec original_iov[4];
    size_t bytes = 0;
    assert(ws_buf_pin_iov(original, 0, original_iov, 4, &bytes) == 1 && bytes == 6);
    WsBufStats before, after;
    ws_buf_pool_stats(pool, a, &before);
    assert(ws_buf_slice(source, 2, 3, &slice, error, sizeof error));
    WsByteBuf *parts[] = {slice, source};
    assert(ws_buf_compose(a, parts, 2, &composite, error, sizeof error));
    assert(ws_buf_read_pin(composite, 0, 9, &derived, error, sizeof error));
    struct iovec iov[4];
    assert(ws_buf_pin_iov(derived, 0, iov, 4, &bytes) == 2 && bytes == 9);
    assert(iov[0].iov_base == (unsigned char *)original_iov[0].iov_base + 2 &&
           iov[1].iov_base == original_iov[0].iov_base);
    ws_buf_pool_stats(pool, a, &after);
    assert(before.copied_bytes == after.copied_bytes &&
           after.zero_copy_views > before.zero_copy_views);
    assert(ws_buf_set(source, 0, "X", 1, error, sizeof error));
    assert(!memcmp(original_iov[0].iov_base, "abcdef", 6));
    ws_buf_pool_stats(pool, a, &after);
    assert(after.cow_copied_bytes == 6);
    char large[512];
    memset(large, 'z', sizeof large);
    fault.fail_after = 0;
    assert(!ws_buf_write(source, large, sizeof large, error, sizeof error));
    assert(ws_buf_writer_index(source) == 6);
    fault.fail_after = -1;
    assert(ws_buf_from_pin(b, derived, &received, error, sizeof error));
    assert(!ws_buf_write(received, "x", 1, error, sizeof error));
    lua_State *foreign = state(b);
    lua_pushcfunction(foreign, push_borrowed);
    lua_pushlightuserdata(foreign, source);
    assert(lua_pcall(foreign, 1, 1, 0) != LUA_OK);
    lua_settop(foreign, 0);
    lua_pushcfunction(foreign, push_pin_borrowed);
    lua_pushlightuserdata(foreign, a);
    lua_pushlightuserdata(foreign, derived);
    assert(lua_pcall(foreign, 2, 1, 0) != LUA_OK);
    lua_close(foreign);
    ws_buf_release(composite);
    ws_buf_release(slice);
    ws_buf_release(source);
    ws_buf_owner_close(a);
    ws_buf_owner_release(a);
    ws_buf_pin_release(original);
    ws_buf_pin_release(derived);
    char text[10] = {0};
    assert(ws_buf_get(received, 0, text, 9, error, sizeof error));
    assert(!strcmp(text, "cdeabcdef"));
    ws_buf_pool_release(pool); /* Imported receiver still keeps pool alive. */
    ws_buf_release(received);
    ws_buf_owner_close(b);
    ws_buf_owner_release(b);
    assert(fault.live == 0);
}
static void lua_contract(void) {
    char error[128];
    WsBufPool *pool = ws_buf_pool_create(NULL, NULL, NULL, error, sizeof error);
    assert(pool);
    WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
    assert(owner);
    lua_State *L = state(owner);
    run(L,
        "local "
        "b=buf.alloc(1,1024):write_int(0x1234,2):write_int(-2,2,'le'):write_float(1.25,4,'le')\n"
        "assert(b:writer_index()==8 and b:get_int(0,2)==0x1234)\n"
        "local s=b:slice(0,4); local c=buf.compose({s,b:slice(4,4)})\n"
        "b:set_int(0,99,2); assert(s:read_int(2)==0x1234 and s:read_int(2,'le')==-2)\n"
        "assert(c:read_int(2)==0x1234 and c:read_int(2,'le')==-2 and c:read_float(4,'le')==1.25)\n"
        "assert(not pcall(function() c:write('x') end));assert(not pcall(function() c:clear() "
        "end))\n"
        "assert(not pcall(function() b:writer_index(99) end));assert(not pcall(function() "
        "b:slice(0,9) end))\n"
        "local copy=s:copy(0,4);b:close();b:close();assert(copy:to_string()==s:to_string(0,4))\n"
        "local e=s:slice(0,0);assert(e:capacity()==0 and e:to_string()=='')\n"
        "local r=buf.from('abcdef');local child=r:read_slice(2);assert(child:to_string()=='ab' and "
        "r:reader_index()==2)\n"
        "local old=r:reader_index();assert(not "
        "pcall(function()r:read_slice(999)end));assert(r:reader_index()==old)\n"
        "local "
        "n=buf.alloc():write_int(math.maxinteger,8,'le',false);assert(n:read_int(8,'le',false)=="
        "math.maxinteger)\n"
        "local u=buf.from(string.rep(string.char(255),8));assert(not "
        "pcall(function()u:read_int(8,'be',false)end));assert(u:reader_index()==0)\n"
        "assert(not pcall(function()buf.alloc():write_int(256,1,'be',false)end))\n"
        "assert(not pcall(function()buf.alloc():write_int(-129,1)end));assert(not "
        "pcall(function()buf.alloc():write_float(1/0)end))\n"
        "assert(not pcall(function()buf.compose({[1]=copy,[3]=copy})end))\n"
        "do local temporary <close> = buf.from('scope') end\n"
        "collectgarbage('collect')\n");
    ws_buf_owner_close(owner);
    lua_close(L);
    WsBufStats stats;
    ws_buf_pool_stats(pool, owner, &stats);
    assert(!stats.views && !stats.pins);
    ws_buf_owner_release(owner);
    ws_buf_pool_trim(pool);
    ws_buf_pool_release(pool);
}
static void budgets_reservations_and_faults(void) {
    for (long failure = 0; failure < 8; failure++) {
        Fault fault = {0, -1};
        char error[128];
        WsBufLimits limits;
        ws_buf_limits_default(&limits);
        limits.cache_bytes = 0;
        limits.max_views = 3;
        WsBufPool *pool = ws_buf_pool_create(&limits, fault_alloc, &fault, error, sizeof error);
        assert(pool);
        WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
        assert(owner);
        fault.fail_after = failure;
        WsByteBuf *b = NULL;
        int made = ws_buf_new(owner, 16, 1024, &b, error, sizeof error);
        if (made) {
            void *bytes = NULL;
            int reserved = ws_buf_reserve(b, 6, &bytes, error, sizeof error);
            if (reserved) {
                memcpy(bytes, "abcdef", 6);
                assert(!ws_buf_commit(b, 7, error, sizeof error));
                assert(ws_buf_commit(b, 6, error, sizeof error));
            }
            WsBufPin *p = NULL, *q = NULL, *r = NULL;
            if (ws_buf_read_pin(b, 0, 0, &p, error, sizeof error)) {
                if (ws_buf_read_pin(b, 0, 0, &q, error, sizeof error)) {
                    assert(!ws_buf_read_pin(b, 0, 0, &r, error, sizeof error));
                }
                ws_buf_pin_release(q);
                ws_buf_pin_release(p);
            }
            ws_buf_release(b);
        }
        fault.fail_after = -1;
        ws_buf_owner_close(owner);
        ws_buf_owner_release(owner);
        ws_buf_pool_release(pool);
        assert(!fault.live);
    }
    char error[128];
    WsBufPool *pool = ws_buf_pool_create(NULL, NULL, NULL, error, sizeof error);
    WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
    WsByteBuf *b = NULL;
    assert(ws_buf_new(owner, 64, 64, &b, error, sizeof error));
    void *bytes;
    assert(ws_buf_reserve(b, 4, &bytes, error, sizeof error));
    memcpy(bytes, "data", 4);
    WsBufPin *pin = NULL;
    assert(!ws_buf_read_pin(b, 0, 0, &pin, error, sizeof error));
    assert(ws_buf_commit(b, 4, error, sizeof error));
    assert(ws_buf_freeze(b, error, sizeof error));
    assert(!ws_buf_set(b, 0, "x", 1, error, sizeof error));
    ws_buf_release(b);
    ws_buf_owner_release(owner);
    ws_buf_pool_release(pool);
    WsBufStats stats;
    ws_buf_pool_stats(NULL, NULL, &stats);
    assert(!stats.resident_bytes);
    ws_buf_owner_close(NULL);
    ws_buf_owner_release(NULL);
    ws_buf_pool_release(NULL);
}
typedef struct LuaFault {
    long remaining;
    int armed;
} LuaFault;
static void *lua_fault(void *context, void *pointer, size_t old, size_t size) {
    LuaFault *fault = context;
    if (!size) {
        free(pointer);
        return NULL;
    }
    if (!pointer)
        old = 0;
    if (fault->armed && size > old) {
        if (!fault->remaining)
            return NULL;
        fault->remaining--;
    }
    return realloc(pointer, size);
}
static void lua_oom_guards(void) {
    const char *operations[] = {"return source:slice()", "return source:to_string()",
                                "return buf.compose({source,source})",
                                "local v=source:read_slice(1);return v:to_string()"};
    for (size_t op = 0; op < sizeof operations / sizeof operations[0]; op++)
        for (long point = 0; point < 16; point++) {
            char error[128];
            Fault native = {0, -1};
            WsBufLimits limits;
            ws_buf_limits_default(&limits);
            limits.cache_bytes = 0;
            WsBufPool *pool =
                ws_buf_pool_create(&limits, fault_alloc, &native, error, sizeof error);
            assert(pool);
            WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
            assert(owner);
            LuaFault fault = {0, 0};
            lua_State *L = lua_newstate(lua_fault, &fault, 0);
            assert(L);
            luaL_openlibs(L);
            ws_bytebuf_bind(L, owner);
            luaL_requiref(L, "ws.bytebuf", ws_bytebuf_open, 0);
            lua_setglobal(L, "buf");
            run(L, "source=buf.from(string.rep('x',65536))");
            assert(luaL_loadstring(L, operations[op]) == LUA_OK);
            fault.remaining = point;
            fault.armed = 1;
            int status = lua_pcall(L, 0, LUA_MULTRET, 0);
            fault.armed = 0;
            assert(status == LUA_OK || status == LUA_ERRMEM);
            lua_settop(L, 0);
            lua_gc(L, LUA_GCCOLLECT);
            lua_gc(L, LUA_GCCOLLECT);
            WsBufStats stats;
            ws_buf_pool_stats(pool, owner, &stats);
            assert(stats.views == 1 && !stats.pins && stats.owner_views == 1 && !stats.owner_pins);
            ws_buf_owner_close(owner);
            lua_close(L);
            ws_buf_owner_release(owner);
            ws_buf_pool_release(pool);
            assert(!native.live);
        }
}
#include "wsio_test.h"
int main(void) {
    initialize_test_wsio();
    native_lifetimes();
    lua_contract();
    budgets_reservations_and_faults();
    lua_oom_guards();
    puts("bytebuf: native sharing, COW, Lua contract, budgets and native/Lua OOM cleanup passed");
    return 0;
}
