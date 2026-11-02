#define MT_BYTEBUF "ws.bytebuf"
#define MT_BUF_OWNER "ws.bytebuf.owner"
#define MT_BUF_PIN "ws.bytebuf.pin_guard"
typedef struct LuaBuffer {
    WsByteBuf *buffer;
} LuaBuffer;
typedef struct LuaOwner {
    WsBufOwner *owner;
} LuaOwner;
typedef struct LuaPin {
    WsBufPin *pin;
} LuaPin;
static const char owner_registry_key;
static void set_mt(lua_State *L, const char *name) {
    luaL_getmetatable(L, name);
    lua_setmetatable(L, -2);
}
static int buffer_close(lua_State *L) {
    LuaBuffer *u = luaL_checkudata(L, 1, MT_BYTEBUF);
    WsByteBuf *b = u->buffer;
    u->buffer = NULL;
    ws_buf_release(b);
    return 0;
}
static int owner_gc(lua_State *L) {
    LuaOwner *u = lua_touserdata(L, 1);
    WsBufOwner *o = u->owner;
    u->owner = NULL;
    ws_buf_owner_release(o);
    return 0;
}
static int pin_gc(lua_State *L) {
    LuaPin *u = lua_touserdata(L, 1);
    WsBufPin *pin = u->pin;
    u->pin = NULL;
    ws_buf_pin_release(pin);
    return 0;
}
static WsByteBuf *check_buffer(lua_State *L, int index) {
    LuaBuffer *u = luaL_checkudata(L, index, MT_BYTEBUF);
    if (!u->buffer)
        luaL_error(L, "BUF_CLOSED");
    return u->buffer;
}
WsByteBuf *ws_bytebuf_test(lua_State *L, int index) {
    LuaBuffer *u = luaL_testudata(L, index, MT_BYTEBUF);
    return u ? u->buffer : NULL;
}
WsBufOwner *ws_bytebuf_owner(lua_State *L) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &owner_registry_key);
    LuaOwner *u = lua_touserdata(L, -1);
    WsBufOwner *o = u ? u->owner : NULL;
    lua_pop(L, 1);
    return o;
}
static WsBufOwner *check_owner(lua_State *L) {
    WsBufOwner *o = ws_bytebuf_owner(L);
    if (!o)
        luaL_error(L, "BUF_OWNER_REQUIRED");
    return o;
}
static LuaBuffer *new_handle(lua_State *L) {
    LuaBuffer *u = lua_newuserdatauv(L, sizeof *u, 0);
    u->buffer = NULL;
    set_mt(L, MT_BYTEBUF);
    return u;
}
static LuaPin *new_pin_guard(lua_State *L) {
    LuaPin *u = lua_newuserdatauv(L, sizeof *u, 0);
    u->pin = NULL;
    set_mt(L, MT_BUF_PIN);
    return u;
}
void ws_bytebuf_push(lua_State *L, WsByteBuf *buffer) {
    LuaBuffer *u = new_handle(L);
    if (!buffer || ws_bytebuf_owner(L) != buffer->owner)
        luaL_error(L, "BUF_OWNER_MISMATCH");
    ws_buf_retain(buffer);
    u->buffer = buffer;
}
void ws_bytebuf_push_pin(lua_State *L, WsBufOwner *owner, const WsBufPin *pin) {
    LuaBuffer *u = new_handle(L);
    if (!owner || ws_bytebuf_owner(L) != owner)
        luaL_error(L, "BUF_OWNER_MISMATCH");
    char error[128];
    if (!ws_buf_from_pin(owner, pin, &u->buffer, error, sizeof error))
        luaL_error(L, "%s", error);
}
static size_t size_arg(lua_State *L, int index, size_t fallback) {
    if (lua_isnoneornil(L, index))
        return fallback;
    if (!lua_isinteger(L, index))
        luaL_error(L, "BUF_ARGUMENT: integer byte offset/length required");
    lua_Integer n = lua_tointeger(L, index);
    if (n < 0 || (uint64_t)n > SIZE_MAX)
        luaL_error(L, "BUF_ARGUMENT: negative or oversized byte offset/length");
    return (size_t)n;
}
static int success_self(lua_State *L) {
    lua_settop(L, 1);
    return 1;
}
static int buffer_alloc(lua_State *L) {
    WsBufOwner *o = check_owner(L);
    size_t initial = size_arg(L, 1, 256),
           maximum = size_arg(L, 2, o->pool->limits.max_buffer_bytes);
    LuaBuffer *u = new_handle(L);
    char error[128];
    if (!ws_buf_new(o, initial, maximum, &u->buffer, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_from(lua_State *L) {
    if (lua_type(L, 1) != LUA_TSTRING)
        return luaL_error(L, "BUF_ARGUMENT: string required");
    size_t size;
    const char *bytes = lua_tolstring(L, 1, &size);
    WsBufOwner *o = check_owner(L);
    LuaBuffer *u = new_handle(L);
    char error[128];
    if (!ws_buf_new(o, size, o->pool->limits.max_buffer_bytes, &u->buffer, error, sizeof error) ||
        !ws_buf_write(u->buffer, bytes, size, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_compose(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    WsBufOwner *o = check_owner(L);
    size_t count = lua_rawlen(L, 1);
    if (count > o->pool->limits.max_segments)
        return luaL_error(L, "BUF_COMPONENT_LIMIT");
    if (lua_getmetatable(L, 1))
        return luaL_error(L, "BUF_ARGUMENT: plain array required");
    LuaBuffer *u = new_handle(L);
    WsByteBuf *buffers[WS_BUF_HARD_SEGMENTS];
    lua_pushnil(L);
    size_t keys = 0;
    while (lua_next(L, 1)) {
        if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 ||
            (uint64_t)lua_tointeger(L, -2) > count)
            return luaL_error(L, "BUF_ARGUMENT: dense array required");
        keys++;
        lua_pop(L, 1);
    }
    if (keys != count)
        return luaL_error(L, "BUF_ARGUMENT: dense array required");
    for (size_t i = 0; i < count; i++) {
        lua_rawgeti(L, 1, (lua_Integer)i + 1);
        buffers[i] = check_buffer(L, -1);
        lua_pop(L, 1);
    }
    char error[128];
    if (!ws_buf_compose(o, buffers, count, &u->buffer, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_write(lua_State *L) {
    if (lua_type(L, 2) != LUA_TSTRING)
        return luaL_error(L, "BUF_ARGUMENT: string required");
    size_t size;
    const char *bytes = lua_tolstring(L, 2, &size);
    WsByteBuf *b = check_buffer(L, 1);
    char error[128];
    if (!ws_buf_write(b, bytes, size, error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static int reader_index(lua_State *L) {
    size_t index = size_arg(L, 2, 0);
    WsByteBuf *b = check_buffer(L, 1);
    if (lua_isnoneornil(L, 2)) {
        lua_pushinteger(L, (lua_Integer)ws_buf_reader_index(b));
        return 1;
    }
    char error[128];
    if (!ws_buf_reader_set(b, index, error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static int writer_index(lua_State *L) {
    WsByteBuf *b = check_buffer(L, 1);
    if (!lua_isnoneornil(L, 2))
        return luaL_error(L, "BUF_ARGUMENT: writer_index is read-only");
    lua_pushinteger(L, (lua_Integer)ws_buf_writer_index(b));
    return 1;
}
static int readable_bytes(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)ws_buf_readable_bytes(check_buffer(L, 1)));
    return 1;
}
static int buffer_capacity(lua_State *L) {
    lua_pushinteger(L, (lua_Integer)ws_buf_capacity(check_buffer(L, 1)));
    return 1;
}
static int buffer_clear(lua_State *L) {
    char error[128];
    if (!ws_buf_clear(check_buffer(L, 1), error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static void optional_range(lua_State *L, WsByteBuf *b, size_t *index, size_t *length) {
    *index = size_arg(L, 2, b->reader);
    if (*index > b->writer)
        luaL_error(L, "BUF_BOUNDS");
    *length = size_arg(L, 3, b->writer - *index);
}
static int buffer_slice(lua_State *L) {
    WsByteBuf *b = check_buffer(L, 1);
    size_t index, length;
    optional_range(L, b, &index, &length);
    LuaBuffer *u = new_handle(L);
    b = check_buffer(L, 1);
    char error[128];
    if (!ws_buf_slice(b, index, length, &u->buffer, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_read_slice(lua_State *L) {
    size_t size = size_arg(L, 2, SIZE_MAX);
    LuaBuffer *u = new_handle(L);
    WsByteBuf *b = check_buffer(L, 1);
    size_t index = b->reader;
    char error[128];
    if (!ws_buf_slice(b, index, size, &u->buffer, error, sizeof error))
        return luaL_error(L, "%s", error);
    if (!ws_buf_reader_set(b, index + size, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_copy(lua_State *L) {
    WsByteBuf *b = check_buffer(L, 1);
    size_t index, length;
    optional_range(L, b, &index, &length);
    LuaBuffer *u = new_handle(L);
    b = check_buffer(L, 1);
    char error[128];
    if (!ws_buf_copy(b, index, length, &u->buffer, error, sizeof error))
        return luaL_error(L, "%s", error);
    return 1;
}
static int buffer_to_string(lua_State *L) {
    WsByteBuf *b = check_buffer(L, 1);
    size_t index, length;
    optional_range(L, b, &index, &length);
    LuaPin *guard = new_pin_guard(L);
    int guard_index = lua_gettop(L);
    b = check_buffer(L, 1);
    char error[128];
    if (!ws_buf_read_pin(b, index, length, &guard->pin, error, sizeof error))
        return luaL_error(L, "%s", error);
    luaL_Buffer output;
    char *bytes = luaL_buffinitsize(L, &output, length);
    struct iovec vectors[WS_BUF_HARD_SEGMENTS];
    size_t total = 0, count = ws_buf_pin_iov(guard->pin, 0, vectors, WS_BUF_HARD_SEGMENTS, &total);
    assert(total == length);
    size_t offset = 0;
    for (size_t i = 0; i < count; i++) {
        memcpy(bytes + offset, vectors[i].iov_base, vectors[i].iov_len);
        offset += vectors[i].iov_len;
    }
    luaL_pushresultsize(&output, length);
    WsBufPool *p = guard->pin->owner->pool;
    lock(p);
    p->stats.copied_bytes += length;
    unlock(p);
    ws_buf_pin_release(guard->pin);
    guard->pin = NULL;
    lua_remove(L, guard_index);
    return 1;
}
static bool endian_arg(lua_State *L, int index) {
    if (lua_isnoneornil(L, index))
        return false;
    if (lua_type(L, index) != LUA_TSTRING)
        luaL_error(L, "BUF_ARGUMENT: endian must be be or le");
    size_t size;
    const char *value = lua_tolstring(L, index, &size);
    if (size != 2 || value[1] != 'e' || (value[0] != 'b' && value[0] != 'l'))
        luaL_error(L, "BUF_ARGUMENT: endian must be be or le");
    return value[0] == 'l';
}
static void integer_options(lua_State *L, int width_index, int endian_index, int signed_index,
                            size_t *width, bool *little, bool *is_signed) {
    *width = size_arg(L, width_index, 4);
    if (*width != 1 && *width != 2 && *width != 4 && *width != 8)
        luaL_error(L, "BUF_ARGUMENT: width must be 1,2,4,8");
    *little = endian_arg(L, endian_index);
    if (!lua_isnoneornil(L, signed_index) && !lua_isboolean(L, signed_index))
        luaL_error(L, "BUF_ARGUMENT: signed must be boolean");
    *is_signed = lua_isnoneornil(L, signed_index) || lua_toboolean(L, signed_index);
}
static void encode_integer(lua_State *L, int value_index, size_t width, bool little, bool is_signed,
                           unsigned char bytes[8]) {
    if (!lua_isinteger(L, value_index))
        luaL_error(L, "BUF_ARGUMENT: integer value required");
    lua_Integer value = lua_tointeger(L, value_index);
    unsigned bits = (unsigned)width * 8;
    if (is_signed && width < 8) {
        lua_Integer high = ((lua_Integer)1 << (bits - 1)) - 1, low = -high - 1;
        if (value < low || value > high)
            luaL_error(L, "BUF_INTEGER_RANGE");
    }
    if (!is_signed && (value < 0 || (width < 8 && (uint64_t)value > ((UINT64_C(1) << bits) - 1))))
        luaL_error(L, "BUF_INTEGER_RANGE");
    uint64_t raw = (uint64_t)value;
    for (size_t i = 0; i < width; i++) {
        bytes[little ? i : width - 1 - i] = (unsigned char)raw;
        raw >>= 8;
    }
}
static lua_Integer decode_integer(lua_State *L, const unsigned char *bytes, size_t width,
                                  bool little, bool is_signed) {
    uint64_t value = 0;
    for (size_t i = 0; i < width; i++)
        value = (value << 8) | bytes[little ? width - 1 - i : i];
    unsigned bits = (unsigned)width * 8;
    if (is_signed && (value & (UINT64_C(1) << (bits - 1)))) {
        uint64_t magnitude = width == 8 ? ~value : (~value & ((UINT64_C(1) << bits) - 1));
        return -1 - (lua_Integer)magnitude;
    }
    if (value > (uint64_t)LUA_MAXINTEGER)
        luaL_error(L, "BUF_INTEGER_RANGE");
    return (lua_Integer)value;
}
static int write_integer(lua_State *L) {
    size_t width;
    bool little, is_signed;
    integer_options(L, 3, 4, 5, &width, &little, &is_signed);
    unsigned char bytes[8];
    encode_integer(L, 2, width, little, is_signed, bytes);
    char error[128];
    if (!ws_buf_write(check_buffer(L, 1), bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static int set_integer(lua_State *L) {
    size_t index = size_arg(L, 2, SIZE_MAX), width;
    bool little, is_signed;
    integer_options(L, 4, 5, 6, &width, &little, &is_signed);
    unsigned char bytes[8];
    encode_integer(L, 3, width, little, is_signed, bytes);
    char error[128];
    if (!ws_buf_set(check_buffer(L, 1), index, bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static int get_integer(lua_State *L) {
    size_t index = size_arg(L, 2, SIZE_MAX), width;
    bool little, is_signed;
    integer_options(L, 3, 4, 5, &width, &little, &is_signed);
    unsigned char bytes[8];
    char error[128];
    if (!ws_buf_get(check_buffer(L, 1), index, bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    lua_pushinteger(L, decode_integer(L, bytes, width, little, is_signed));
    return 1;
}
static int read_integer(lua_State *L) {
    size_t width;
    bool little, is_signed;
    integer_options(L, 2, 3, 4, &width, &little, &is_signed);
    WsByteBuf *b = check_buffer(L, 1);
    size_t index = b->reader;
    unsigned char bytes[8];
    char error[128];
    if (!ws_buf_get(b, index, bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    lua_Integer value = decode_integer(L, bytes, width, little, is_signed);
    if (!ws_buf_reader_set(b, index + width, error, sizeof error))
        return luaL_error(L, "%s", error);
    lua_pushinteger(L, value);
    return 1;
}
static void float_options(lua_State *L, int width_index, int endian_index, size_t *width,
                          bool *little) {
    *width = size_arg(L, width_index, 8);
    if (*width != 4 && *width != 8)
        luaL_error(L, "BUF_ARGUMENT: float width must be 4 or 8");
    *little = endian_arg(L, endian_index);
}
static int write_float(lua_State *L) {
    size_t width;
    bool little;
    float_options(L, 3, 4, &width, &little);
    if (lua_type(L, 2) != LUA_TNUMBER)
        return luaL_error(L, "BUF_ARGUMENT: numeric value required");
    lua_Number value = lua_tonumber(L, 2);
    if (!isfinite(value))
        return luaL_error(L, "BUF_FLOAT_RANGE");
    uint64_t raw = 0;
    if (width == 4) {
        float v = (float)value;
        uint32_t bits;
        if (!isfinite(v))
            return luaL_error(L, "BUF_FLOAT_RANGE");
        memcpy(&bits, &v, 4);
        raw = bits;
    } else {
        double v = (double)value;
        memcpy(&raw, &v, 8);
    }
    unsigned char bytes[8];
    for (size_t i = 0; i < width; i++) {
        bytes[little ? i : width - 1 - i] = (unsigned char)raw;
        raw >>= 8;
    }
    char error[128];
    if (!ws_buf_write(check_buffer(L, 1), bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    return success_self(L);
}
static int read_float(lua_State *L) {
    size_t width;
    bool little;
    float_options(L, 2, 3, &width, &little);
    WsByteBuf *b = check_buffer(L, 1);
    size_t index = b->reader;
    unsigned char bytes[8];
    char error[128];
    if (!ws_buf_get(b, index, bytes, width, error, sizeof error))
        return luaL_error(L, "%s", error);
    uint64_t raw = 0;
    for (size_t i = 0; i < width; i++)
        raw = (raw << 8) | bytes[little ? width - 1 - i : i];
    lua_Number value;
    if (width == 4) {
        uint32_t bits = (uint32_t)raw;
        float v;
        memcpy(&v, &bits, 4);
        value = v;
    } else {
        double v;
        memcpy(&v, &raw, 8);
        value = (lua_Number)v;
    }
    if (!isfinite(value))
        return luaL_error(L, "BUF_FLOAT_RANGE");
    if (!ws_buf_reader_set(b, index + width, error, sizeof error))
        return luaL_error(L, "%s", error);
    lua_pushnumber(L, value);
    return 1;
}
static int buffer_stats(lua_State *L) {
    WsBufOwner *o = check_owner(L);
    WsBufStats s;
    ws_buf_pool_stats(o->pool, o, &s);
    lua_createtable(L, 0, 14);
#define STAT(field)                                                                                \
    lua_pushinteger(L, (lua_Integer)s.field);                                                      \
    lua_setfield(L, -2, #field)
    STAT(resident_bytes);
    STAT(cached_bytes);
    STAT(owners);
    STAT(views);
    STAT(pins);
    STAT(blocks);
    STAT(owner_bytes);
    STAT(owner_views);
    STAT(owner_pins);
    STAT(allocations);
    STAT(reuses);
    STAT(copied_bytes);
    STAT(cow_copied_bytes);
    STAT(zero_copy_views);
#undef STAT
    return 1;
}
static int buffer_trim(lua_State *L) {
    ws_buf_pool_trim(check_owner(L)->pool);
    return 0;
}
static const luaL_Reg bytebuf_methods[] = {
    {"write", buffer_write},           {"write_int", write_integer},
    {"read_int", read_integer},        {"get_int", get_integer},
    {"set_int", set_integer},          {"write_float", write_float},
    {"read_float", read_float},        {"reader_index", reader_index},
    {"writer_index", writer_index},    {"readable_bytes", readable_bytes},
    {"capacity", buffer_capacity},     {"slice", buffer_slice},
    {"read_slice", buffer_read_slice}, {"copy", buffer_copy},
    {"to_string", buffer_to_string},   {"clear", buffer_clear},
    {"close", buffer_close},           {NULL, NULL}};
static const luaL_Reg bytebuf_functions[] = {{"alloc", buffer_alloc},     {"from", buffer_from},
                                             {"compose", buffer_compose}, {"stats", buffer_stats},
                                             {"trim", buffer_trim},       {NULL, NULL}};
static void metatables(lua_State *L) {
    if (luaL_newmetatable(L, MT_BYTEBUF)) {
        lua_pushcfunction(L, buffer_close);
        lua_setfield(L, -2, "__gc");
        lua_pushcfunction(L, buffer_close);
        lua_setfield(L, -2, "__close");
        lua_pushliteral(L, "ws.bytebuf");
        lua_setfield(L, -2, "__metatable");
        lua_newtable(L);
        luaL_setfuncs(L, bytebuf_methods, 0);
        lua_setfield(L, -2, "__index");
    }
    lua_pop(L, 1);
    if (luaL_newmetatable(L, MT_BUF_OWNER)) {
        lua_pushcfunction(L, owner_gc);
        lua_setfield(L, -2, "__gc");
    }
    lua_pop(L, 1);
    if (luaL_newmetatable(L, MT_BUF_PIN)) {
        lua_pushcfunction(L, pin_gc);
        lua_setfield(L, -2, "__gc");
    }
    lua_pop(L, 1);
}
void ws_bytebuf_bind(lua_State *L, WsBufOwner *owner) {
    metatables(L);
    LuaOwner *u = lua_newuserdatauv(L, sizeof *u, 0);
    u->owner = NULL;
    set_mt(L, MT_BUF_OWNER);
    ws_buf_owner_retain(owner);
    u->owner = owner;
    lua_rawsetp(L, LUA_REGISTRYINDEX, &owner_registry_key);
}
int ws_bytebuf_open(lua_State *L) {
    (void)check_owner(L);
    metatables(L);
    luaL_newlib(L, bytebuf_functions);
    return 1;
}
