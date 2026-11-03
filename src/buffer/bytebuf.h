#ifndef WS_BYTEBUF_H
#define WS_BYTEBUF_H

#include "wsio/bytebuf.h"
#include "lua.h"

/* Lua wrappers retain borrowed native objects; caller always keeps its own
 * reference, including when Lua allocation raises. The destination registry
 * owner must match buffer->owner / the explicit owner, else BUF_OWNER_MISMATCH.
 * bind retains owner until
 * its registry context is finalized. Unbound states cannot create buffers. */
void ws_bytebuf_bind(lua_State *L, WsBufOwner *owner);
WsBufOwner *ws_bytebuf_owner(lua_State *L);
int ws_bytebuf_open(lua_State *L);
WsByteBuf *ws_bytebuf_test(lua_State *L, int index);
void ws_bytebuf_push(lua_State *L, WsByteBuf *buffer);
void ws_bytebuf_push_pin(lua_State *L, WsBufOwner *owner, const WsBufPin *pin);

#endif
