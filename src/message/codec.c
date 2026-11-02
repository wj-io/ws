#include "codec.h"
#include "buffer/bytebuf.h"
#include "lauxlib.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { W_NIL, W_FALSE, W_TRUE, W_INTEGER, W_FLOAT, W_STRING, W_TABLE, W_END, W_BUFFER };
enum { MAX_DEPTH = 48, MAX_NODES = 100000 };
typedef struct Encoder {
    WsPayload *p;
    size_t limit;
    const void *ancestors[MAX_DEPTH];
    size_t nodes;
    bool allow_buffers;
    char *error;
    size_t error_cap;
} Encoder;
static int fail(Encoder *e, const char *text) {
    snprintf(e->error, e->error_cap, "BAD_PAYLOAD: %s", text);
    return 0;
}
static int append(Encoder *e, const void *data, size_t n) {
    WsPayload *p = e->p;
    size_t charged = ws_payload_charge(p);
    if (charged > e->limit || n > e->limit - charged)
        return fail(e, "size limit exceeded");
    if (p->capacity - p->size < n) {
        size_t cap = p->capacity ? p->capacity : 128;
        while (cap < p->size + n) {
            if (cap > e->limit / 2) {
                cap = e->limit;
                break;
            }
            cap *= 2;
        }
        void *next = realloc(p->data, cap);
        if (!next)
            return fail(e, "out of memory");
        p->data = next;
        p->capacity = cap;
    }
    memcpy(p->data + p->size, data, n);
    p->size += n;
    return 1;
}
static int tag(Encoder *e, unsigned char t) {
    return append(e, &t, 1);
}
static int encode_value(lua_State *L, int index, int depth, Encoder *e) {
    if (++e->nodes > MAX_NODES)
        return fail(e, "too many values");
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TNIL:
        return tag(e, W_NIL);
    case LUA_TBOOLEAN:
        return tag(e, lua_toboolean(L, index) ? W_TRUE : W_FALSE);
    case LUA_TNUMBER:
        if (lua_isinteger(L, index)) {
            lua_Integer n = lua_tointeger(L, index);
            return tag(e, W_INTEGER) && append(e, &n, sizeof n);
        } else {
            lua_Number n = lua_tonumber(L, index);
            if (!isfinite(n))
                return fail(e, "non-finite number");
            return tag(e, W_FLOAT) && append(e, &n, sizeof n);
        }
    case LUA_TSTRING: {
        size_t n;
        const char *s = lua_tolstring(L, index, &n);
        if (n > UINT32_MAX)
            return fail(e, "string too large");
        uint32_t len = (uint32_t)n;
        return tag(e, W_STRING) && append(e, &len, sizeof len) && append(e, s, n);
    }
    case LUA_TTABLE: {
        if (depth >= MAX_DEPTH)
            return fail(e, "table nesting limit exceeded");
        if (lua_getmetatable(L, index)) {
            lua_pop(L, 1);
            return fail(e, "metatables cannot cross VM boundaries");
        }
        const void *id = lua_topointer(L, index);
        for (int i = 0; i < depth; ++i)
            if (e->ancestors[i] == id)
                return fail(e, "cyclic table");
        e->ancestors[depth] = id;
        if (!tag(e, W_TABLE))
            return 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            if (lua_type(L, -2) != LUA_TSTRING && !lua_isinteger(L, -2)) {
                lua_pop(L, 2);
                return fail(e, "table keys must be strings or integers");
            }
            if (!encode_value(L, -2, depth + 1, e) || !encode_value(L, -1, depth + 1, e)) {
                lua_pop(L, 2);
                return 0;
            }
            lua_pop(L, 1);
        }
        return tag(e, W_END);
    }
    case LUA_TUSERDATA: {
        WsByteBuf *buffer = e->allow_buffers ? ws_bytebuf_test(L, index) : NULL;
        if (!buffer)
            return fail(
                e, "only plain data values may cross VM boundaries without native buffer support");
        size_t length = ws_buf_readable_bytes(buffer), charged = ws_payload_charge(e->p);
        size_t overhead = 1 + sizeof(uint32_t) + sizeof(WsBufPin *);
        if (charged > e->limit || overhead > e->limit - charged ||
            length > e->limit - charged - overhead || e->p->buffer_count >= UINT32_MAX)
            return fail(e, "size limit exceeded");
        if (e->p->buffer_count == e->p->buffer_capacity) {
            size_t count = e->p->buffer_capacity ? e->p->buffer_capacity * 2 : 4;
            if (count > SIZE_MAX / sizeof(WsBufPin *))
                return fail(e, "buffer descriptor overflow");
            void *next = realloc(e->p->buffers, count * sizeof(WsBufPin *));
            if (!next)
                return fail(e, "out of memory");
            e->p->buffers = next;
            e->p->buffer_capacity = count;
        }
        WsBufPin *pin = NULL;
        char reason[128];
        if (!ws_buf_read_pin(buffer, ws_buf_reader_index(buffer), length, &pin, reason,
                             sizeof reason))
            return fail(e, reason);
        uint32_t position = (uint32_t)e->p->buffer_count;
        e->p->buffers[e->p->buffer_count++] = pin;
        e->p->retained_bytes += length;
        return tag(e, W_BUFFER) && append(e, &position, sizeof position);
    }
    default:
        return fail(e, "only plain data values may cross VM boundaries");
    }
}
int ws_payload_encode(lua_State *L, int first, int count, size_t limit, WsPayload *out, char *error,
                      size_t error_cap) {
    return ws_payload_encode_ex(L, first, count, false, limit, out, error, error_cap);
}
int ws_payload_encode_ex(lua_State *L, int first, int count, bool allow_buffers, size_t limit,
                         WsPayload *out, char *error, size_t error_cap) {
    memset(out, 0, sizeof *out);
    if (count < 0 || count > 65535 || !limit) {
        snprintf(error, error_cap, "BAD_PAYLOAD: invalid argument count or limit");
        return 0;
    }
    if (!lua_checkstack(L, MAX_DEPTH * 3 + 8)) {
        snprintf(error, error_cap, "BAD_PAYLOAD: Lua stack limit");
        return 0;
    }
    first = lua_absindex(L, first);
    Encoder e = {.p = out,
                 .limit = limit,
                 .error = error,
                 .error_cap = error_cap,
                 .allow_buffers = allow_buffers};
    out->count = (uint32_t)count;
    for (int i = 0; i < count; ++i) {
        if (!encode_value(L, first + i, 0, &e)) {
            ws_payload_clear(out);
            return 0;
        }
    }
    return 1;
}
typedef struct Decoder {
    const unsigned char *p, *end;
    const WsPayload *payload;
} Decoder;
static void take(lua_State *L, Decoder *d, void *dest, size_t n) {
    if ((size_t)(d->end - d->p) < n)
        luaL_error(L, "BAD_PAYLOAD: truncated data");
    memcpy(dest, d->p, n);
    d->p += n;
}
static void decode_value(lua_State *L, Decoder *d, int depth) {
    unsigned char t;
    take(L, d, &t, 1);
    switch (t) {
    case W_NIL:
        lua_pushnil(L);
        break;
    case W_FALSE:
        lua_pushboolean(L, 0);
        break;
    case W_TRUE:
        lua_pushboolean(L, 1);
        break;
    case W_INTEGER: {
        lua_Integer n;
        take(L, d, &n, sizeof n);
        lua_pushinteger(L, n);
        break;
    }
    case W_FLOAT: {
        lua_Number n;
        take(L, d, &n, sizeof n);
        lua_pushnumber(L, n);
        break;
    }
    case W_STRING: {
        uint32_t len;
        take(L, d, &len, sizeof len);
        if ((size_t)(d->end - d->p) < len)
            luaL_error(L, "BAD_PAYLOAD: truncated string");
        lua_pushlstring(L, (const char *)d->p, len);
        d->p += len;
        break;
    }
    case W_TABLE:
        if (depth >= MAX_DEPTH)
            luaL_error(L, "BAD_PAYLOAD: invalid table depth");
        lua_newtable(L);
        for (;;) {
            if (d->p == d->end)
                luaL_error(L, "BAD_PAYLOAD: unterminated table");
            if (*d->p == W_END) {
                ++d->p;
                break;
            }
            decode_value(L, d, depth + 1);
            decode_value(L, d, depth + 1);
            lua_rawset(L, -3);
        }
        break;
    case W_BUFFER: {
        uint32_t index;
        take(L, d, &index, sizeof index);
        if (index >= d->payload->buffer_count || !d->payload->buffers ||
            !d->payload->buffers[index])
            luaL_error(L, "BAD_PAYLOAD: native buffer sidecar is missing");
        WsBufOwner *owner = ws_bytebuf_owner(L);
        if (!owner)
            luaL_error(L, "BAD_PAYLOAD: receiver buffer owner is missing");
        ws_bytebuf_push_pin(L, owner, d->payload->buffers[index]);
        break;
    }
    default:
        luaL_error(L, "BAD_PAYLOAD: invalid type tag");
    }
}
int ws_payload_decode(lua_State *L, const WsPayload *payload) {
    if (!lua_checkstack(L, (int)payload->count + MAX_DEPTH * 3 + 8))
        return luaL_error(L, "BAD_PAYLOAD: response Lua stack limit");
    /* Even a zero-length argument list uses a valid (empty) range. */
    const unsigned char *p = payload->data ? payload->data : (const unsigned char *)"";
    Decoder d = {.p = p, .end = p + payload->size, .payload = payload};
    for (uint32_t i = 0; i < payload->count; ++i)
        decode_value(L, &d, 0);
    if (d.p != d.end)
        return luaL_error(L, "BAD_PAYLOAD: trailing data");
    return (int)payload->count;
}
void ws_payload_clear(WsPayload *p) {
    if (!p)
        return;
    for (size_t i = 0; i < p->buffer_count; i++)
        ws_buf_pin_release(p->buffers[i]);
    free(p->buffers);
    free(p->data);
    memset(p, 0, sizeof *p);
}
size_t ws_payload_charge(const WsPayload *p) {
    if (!p)
        return 0;
    if (p->retained_bytes > SIZE_MAX - p->size)
        return SIZE_MAX;
    size_t charge = p->size + p->retained_bytes;
    if (p->buffer_count > (SIZE_MAX - charge) / sizeof(WsBufPin *))
        return SIZE_MAX;
    return charge + p->buffer_count * sizeof(WsBufPin *);
}
int ws_payload_clone(WsPayload *out, const WsPayload *input) {
    if (!out || !input)
        return 0;
    if (out == input)
        return 1;
    memset(out, 0, sizeof *out);
    if (input->buffer_count > SIZE_MAX / sizeof(WsBufPin *))
        return 0;
    if (input->size) {
        out->data = malloc(input->size);
        if (!out->data)
            return 0;
        memcpy(out->data, input->data, input->size);
        out->size = out->capacity = input->size;
    }
    if (input->buffer_count) {
        out->buffers = calloc(input->buffer_count, sizeof *out->buffers);
        if (!out->buffers) {
            ws_payload_clear(out);
            return 0;
        }
        out->buffer_capacity = input->buffer_count;
        for (size_t i = 0; i < input->buffer_count; i++) {
            out->buffers[out->buffer_count++] = input->buffers[i];
            ws_buf_pin_retain(input->buffers[i]);
        }
    }
    out->count = input->count;
    out->retained_bytes = input->retained_bytes;
    return 1;
}
