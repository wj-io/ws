#include "buffer/bytebuf.h"
#include "lauxlib.h"
#include "lualib.h"
#include "message/codec.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static lua_State *state(WsBufOwner *owner) {
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    ws_bytebuf_bind(L, owner);
    luaL_requiref(L, "ws.bytebuf", ws_bytebuf_open, 0);
    lua_setglobal(L, "buf");
    return L;
}
static int decode(lua_State *L) {
    return ws_payload_decode(L, lua_touserdata(L, 1));
}
static int protected_decode(lua_State *L, WsPayload *payload) {
    lua_pushcfunction(L, decode);
    lua_pushlightuserdata(L, payload);
    return lua_pcall(L, 1, LUA_MULTRET, 0);
}
static void script(lua_State *L, const char *text) {
    int status = luaL_dostring(L, text);
    if (status != LUA_OK) {
        fprintf(stderr, "%s\n", lua_tostring(L, -1));
        abort();
    }
}
#include "wsio_test.h"
int main(void) {
    initialize_test_wsio();
    char error[256];
    WsBufPool *pool = ws_buf_pool_create(NULL, NULL, NULL, error, sizeof error);
    assert(pool);
    WsBufOwner *sender = ws_buf_owner_create(pool, error, sizeof error),
               *receiver = ws_buf_owner_create(pool, error, sizeof error);
    assert(sender && receiver);
    lua_State *a = state(sender), *b = state(receiver);
    script(a, "source=buf.from('abcdef'); return {source=source,tail=source:slice(2,3),n=42}");
    WsPayload plain = {0}, payload = {0}, clone = {0};
    WsBufStats before, after;
    ws_buf_pool_stats(pool, sender, &before);
    assert(!ws_payload_encode(a, -1, 1, 4096, &plain, error, sizeof error));
    assert(!plain.data && !plain.buffers);
    assert(!ws_payload_encode_ex(a, -1, 1, true, 12, &plain, error, sizeof error));
    assert(!plain.data && !plain.buffers);
    assert(ws_payload_encode_ex(a, -1, 1, true, 4096, &payload, error, sizeof error));
    assert(payload.buffer_count == 2 && payload.retained_bytes == 9);
    assert(ws_payload_charge(&payload) ==
           payload.size + payload.retained_bytes + 2 * sizeof(WsBufPin *));
    ws_buf_pool_stats(pool, sender, &after);
    assert(after.copied_bytes == before.copied_bytes && after.pins == 2);
    assert(ws_payload_clone(&clone, &payload));
    assert(clone.buffers != payload.buffers && clone.buffers[0] == payload.buffers[0]);
    script(a, "source:set_int(0,88,1,'be',false)");
    ws_buf_owner_close(sender);
    lua_close(a);
    ws_buf_owner_release(sender);
    /* Wire bytes alone cannot smuggle a pointer through testing/report IPC. */
    WsPayload wire = {.data = payload.data, .size = payload.size, .count = payload.count};
    assert(protected_decode(b, &wire) != LUA_OK);
    lua_settop(b, 0);
    lua_State *unbound = luaL_newstate();
    assert(protected_decode(unbound, &payload) != LUA_OK);
    lua_close(unbound);
    assert(protected_decode(b, &payload) == LUA_OK);
    lua_setglobal(b, "message");
    ws_payload_clear(&payload);
    ws_payload_clear(&clone);
    script(
        b,
        "assert(message.n==42 and message.source:to_string()=='abcdef' and "
        "message.tail:to_string()=='cde')\n"
        "assert(not pcall(function()message.source:set_int(0,1,1)end))\n"
        "local copy=message.source:copy();copy:set_int(0,90,1);assert(copy:to_string()=='Zbcdef')\n"
        "assert(message.source:to_string()=='abcdef')\n");
    ws_buf_pool_stats(pool, receiver, &after);
    assert(!after.pins && after.blocks >= 1);
    ws_buf_owner_close(receiver);
    lua_close(b);
    ws_buf_owner_release(receiver);
    ws_buf_pool_trim(pool);
    ws_buf_pool_stats(pool, NULL, &after);
    assert(!after.blocks && !after.views && !after.pins && !after.owners && !after.cached_bytes);
    ws_buf_pool_release(pool);
    puts("codec buffers: legacy rejection, byte charging, immutable cross-VM sharing, clone and "
         "sender shutdown passed");
    return 0;
}
