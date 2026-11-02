#ifndef WS_CODEC_H
#define WS_CODEC_H

#include "lua.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct WsBufPin WsBufPin;

typedef struct WsPayload {
    unsigned char *data;
    size_t size;
    size_t capacity;
    uint32_t count;
    WsBufPin **buffers;
    size_t buffer_count, buffer_capacity;
    size_t retained_bytes; /* Sum of readable bytes, not pointer-marker bytes. */
} WsPayload;

/* Encoding does not construct Lua business objects or execute metamethods.
 * lua_checkstack can allocate while reserving stack space. The caller owns
 * out even on failure. */
int ws_payload_encode(lua_State *L, int first, int count, size_t limit, WsPayload *out, char *error,
                      size_t error_cap);
/* Explicit process-local extension; buffer snapshots never enter data bytes.
 * Legacy encoding above always rejects userdata, including byte buffers. */
int ws_payload_encode_ex(lua_State *L, int first, int count, bool allow_buffers, size_t limit,
                         WsPayload *out, char *error, size_t error_cap);
/* May raise a Lua allocation error; payload remains owned by its caller. */
int ws_payload_decode(lua_State *L, const WsPayload *payload);
void ws_payload_clear(WsPayload *payload);
/* Deep-copy wire bytes and retain immutable native sidecars. No Lua calls. */
int ws_payload_clone(WsPayload *out, const WsPayload *input);
/* Wire metadata + native pointer descriptors + all readable byte lengths.
 * Overflow is saturated to SIZE_MAX. Use this for limits and queue charging. */
size_t ws_payload_charge(const WsPayload *payload);

#endif
