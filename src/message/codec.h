#ifndef WS_CODEC_H
#define WS_CODEC_H

#include <stddef.h>
#include <stdint.h>
#include "lua.h"

typedef struct WsPayload {
    unsigned char *data;
    size_t size;
    size_t capacity;
    uint32_t count;
} WsPayload;

/* Encoding does not construct Lua business objects or execute metamethods.
 * lua_checkstack can allocate while reserving stack space. The caller owns
 * out even on failure. */
int ws_payload_encode(lua_State *L, int first, int count, size_t limit,
                      WsPayload *out, char *error, size_t error_cap);
/* May raise a Lua allocation error; payload remains owned by its caller. */
int ws_payload_decode(lua_State *L, const WsPayload *payload);
void ws_payload_clear(WsPayload *payload);

#endif
