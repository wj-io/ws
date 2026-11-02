#include "debugger.h"
#include "lauxlib.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define DBG_PACKET (1024u * 1024u)
#define DBG_HEADER 8192u
#define DBG_OUTPUT (2u * DBG_PACKET + DBG_HEADER)
#define DBG_MEMORY (16u * 1024u * 1024u)

struct WsDebugger {
    int fd, sequence, step, step_thread;
    bool waiting, configured, stopped, pause, initialized, attached, detaching;
    lua_State *L;
    size_t memory, input_length, output_length, output_sent;
    unsigned char *input, *output;
    uint64_t incomplete_at, blocked_at;
    void *extension;
};

static int dbg_hello(lua_State *L);
static int dbg_process_bytes(lua_State *L);

static uint64_t dbg_clock(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static void *dbg_alloc(void *context, void *pointer, size_t old, size_t size) {
    WsDebugger *d = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); d->memory -= old; return NULL; }
    if (size > DBG_MEMORY || d->memory - old > DBG_MEMORY - size) return NULL;
    void *result = realloc(pointer, size);
    if (result) d->memory = d->memory - old + size;
    return result;
}

static void dbg_detach(WsDebugger *d) {
    if (d->fd >= 0) close(d->fd);
    d->fd = -1; d->stopped = d->pause = d->waiting = false;
    d->step = 0;
}

typedef struct JsonReader {
    lua_State *L;
    const unsigned char *p, *end;
    unsigned nodes;
} JsonReader;

static void json_space(JsonReader *j) {
    while (j->p < j->end && (*j->p == ' ' || *j->p == '\r' || *j->p == '\n' || *j->p == '\t')) ++j->p;
}
static int json_hex(unsigned char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static unsigned json_u16(JsonReader *j) {
    unsigned n = 0;
    for (int i = 0; i < 4; ++i) {
        if (j->p == j->end || json_hex(*j->p) < 0) luaL_error(j->L, "INVALID_JSON_ESCAPE");
        n = n * 16 + (unsigned)json_hex(*j->p++);
    }
    return n;
}
static void json_string(JsonReader *j) {
    luaL_Buffer b;
    luaL_buffinit(j->L, &b);
    ++j->p;
    while (j->p < j->end) {
        unsigned char c = *j->p++;
        if (c == '"') { luaL_pushresult(&b); return; }
        if (c < 32) luaL_error(j->L, "INVALID_JSON_STRING");
        if (c != '\\') { luaL_addchar(&b, (char)c); continue; }
        if (j->p == j->end) break;
        c = *j->p++;
        switch (c) {
            case '"': case '\\': case '/': luaL_addchar(&b, (char)c); break;
            case 'b': luaL_addchar(&b, '\b'); break;
            case 'f': luaL_addchar(&b, '\f'); break;
            case 'n': luaL_addchar(&b, '\n'); break;
            case 'r': luaL_addchar(&b, '\r'); break;
            case 't': luaL_addchar(&b, '\t'); break;
            case 'u': {
                unsigned cp = json_u16(j);
                if (cp >= 0xd800 && cp <= 0xdbff) {
                    if (j->end - j->p < 2 || j->p[0] != '\\' || j->p[1] != 'u')
                        luaL_error(j->L, "INVALID_JSON_SURROGATE");
                    j->p += 2;
                    unsigned low = json_u16(j);
                    if (low < 0xdc00 || low > 0xdfff) luaL_error(j->L, "INVALID_JSON_SURROGATE");
                    cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
                } else if (cp >= 0xdc00 && cp <= 0xdfff) luaL_error(j->L, "INVALID_JSON_SURROGATE");
                if (cp < 0x80) luaL_addchar(&b, (char)cp);
                else if (cp < 0x800) {
                    luaL_addchar(&b, (char)(0xc0 | (cp >> 6)));
                    luaL_addchar(&b, (char)(0x80 | (cp & 63)));
                } else if (cp < 0x10000) {
                    luaL_addchar(&b, (char)(0xe0 | (cp >> 12)));
                    luaL_addchar(&b, (char)(0x80 | ((cp >> 6) & 63)));
                    luaL_addchar(&b, (char)(0x80 | (cp & 63)));
                } else {
                    luaL_addchar(&b, (char)(0xf0 | (cp >> 18)));
                    luaL_addchar(&b, (char)(0x80 | ((cp >> 12) & 63)));
                    luaL_addchar(&b, (char)(0x80 | ((cp >> 6) & 63)));
                    luaL_addchar(&b, (char)(0x80 | (cp & 63)));
                }
                break;
            }
            default: luaL_error(j->L, "INVALID_JSON_ESCAPE");
        }
    }
    luaL_error(j->L, "UNTERMINATED_JSON_STRING");
}
static void json_value(JsonReader *j, unsigned depth) {
    lua_State *L = j->L;
    if (++j->nodes > 100000 || depth > 32) luaL_error(L, "JSON_LIMIT");
    luaL_checkstack(L, 6, "JSON_STACK_LIMIT");
    json_space(j);
    if (j->p == j->end) luaL_error(L, "INCOMPLETE_JSON");
    if (*j->p == '"') { json_string(j); return; }
    if (*j->p == '{' || *j->p == '[') {
        bool object = *j->p++ == '{';
        unsigned char end = object ? '}' : ']';
        lua_newtable(L); int table = lua_gettop(L);
        lua_Integer n = 0;
        json_space(j);
        if (j->p < j->end && *j->p == end) { ++j->p; return; }
        for (;;) {
            json_space(j);
            if (object) {
                if (j->p == j->end || *j->p != '"') luaL_error(L, "JSON_KEY_REQUIRED");
                json_string(j); json_space(j);
                if (j->p == j->end || *j->p++ != ':') luaL_error(L, "JSON_COLON_REQUIRED");
                lua_pushvalue(L, -1); lua_rawget(L, table);
                bool duplicate = !lua_isnil(L, -1); lua_pop(L, 1);
                if (duplicate) luaL_error(L, "DUPLICATE_JSON_KEY");
            }
            json_value(j, depth + 1);
            if (object) lua_rawset(L, table); else lua_rawseti(L, table, ++n);
            json_space(j);
            if (j->p == j->end) luaL_error(L, "INCOMPLETE_JSON");
            if (*j->p == end) { ++j->p; return; }
            if (*j->p++ != ',') luaL_error(L, "JSON_COMMA_REQUIRED");
        }
    }
    if (j->end - j->p >= 4 && !memcmp(j->p, "true", 4)) { j->p += 4; lua_pushboolean(L, 1); return; }
    if (j->end - j->p >= 5 && !memcmp(j->p, "false", 5)) { j->p += 5; lua_pushboolean(L, 0); return; }
    if (j->end - j->p >= 4 && !memcmp(j->p, "null", 4)) { j->p += 4; lua_pushlightuserdata(L, NULL); return; }
    const unsigned char *start = j->p;
    if (*j->p == '-') ++j->p;
    if (j->p == j->end) luaL_error(L, "INVALID_JSON_NUMBER");
    if (*j->p == '0') ++j->p;
    else {
        if (*j->p < '1' || *j->p > '9') luaL_error(L, "INVALID_JSON_NUMBER");
        while (j->p < j->end && *j->p >= '0' && *j->p <= '9') ++j->p;
    }
    if (j->p < j->end && *j->p == '.') {
        ++j->p; const unsigned char *fraction = j->p;
        while (j->p < j->end && *j->p >= '0' && *j->p <= '9') ++j->p;
        if (fraction == j->p) luaL_error(L, "INVALID_JSON_NUMBER");
    }
    if (j->p < j->end && (*j->p == 'e' || *j->p == 'E')) {
        ++j->p;
        if (j->p < j->end && (*j->p == '+' || *j->p == '-')) ++j->p;
        const unsigned char *exponent = j->p;
        while (j->p < j->end && *j->p >= '0' && *j->p <= '9') ++j->p;
        if (exponent == j->p) luaL_error(L, "INVALID_JSON_NUMBER");
    }
    size_t n = (size_t)(j->p - start);
    if (!n || n >= 128) luaL_error(L, "INVALID_JSON_NUMBER");
    char number[128]; memcpy(number, start, n); number[n] = 0;
    if (!lua_stringtonumber(L, number) || !isfinite(lua_tonumber(L, -1))) luaL_error(L, "INVALID_JSON_NUMBER");
}

typedef struct JsonWriter { WsDebugger *d; size_t start; unsigned nodes; } JsonWriter;
static void json_write(lua_State *L, JsonWriter *w, const char *data, size_t n) {
    if (n > DBG_OUTPUT - w->d->output_length || w->d->output_length - w->start + n > DBG_PACKET)
        luaL_error(L, "DAP_OUTPUT_LIMIT");
    memcpy(w->d->output + w->d->output_length, data, n); w->d->output_length += n;
}
static void json_quote(lua_State *L, JsonWriter *w, const char *s, size_t n) {
    json_write(L, w, "\"", 1);
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            char e[] = {'\\', (char)c}; json_write(L, w, e, 2);
        } else if (c < 32 || c >= 128) {
            /* Lua strings may contain arbitrary bytes. Valid UTF-8 bytes are
             * preserved; non-UTF8 is represented as U+00XX, never invalid JSON. */
            if (c >= 128) {
                unsigned count = c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
                bool valid = count && i + count <= n;
                for (unsigned k = 1; valid && k < count; ++k) valid = ((unsigned char)s[i+k] & 0xc0) == 0x80;
                if (valid && count == 3) valid = !(c == 0xe0 && (unsigned char)s[i+1] < 0xa0) && !(c == 0xed && (unsigned char)s[i+1] >= 0xa0);
                if (valid && count == 4) valid = !(c == 0xf0 && (unsigned char)s[i+1] < 0x90) && !(c == 0xf4 && (unsigned char)s[i+1] >= 0x90);
                if (valid) { json_write(L, w, s+i, count); i += count-1; continue; }
            }
            char e[7]; snprintf(e, sizeof e, "\\u%04x", c); json_write(L, w, e, 6);
        } else json_write(L, w, s+i, 1);
    }
    json_write(L, w, "\"", 1);
}
static void json_encode(lua_State *L, JsonWriter *w, int index, unsigned depth) {
    index = lua_absindex(L, index);
    if (++w->nodes > 100000 || depth > 32) luaL_error(L, "JSON_LIMIT");
    luaL_checkstack(L, 6, "JSON_STACK_LIMIT");
    int type = lua_type(L, index);
    if (type == LUA_TSTRING) {
        size_t n; const char *s = lua_tolstring(L, index, &n); json_quote(L, w, s, n);
    } else if (type == LUA_TBOOLEAN) json_write(L, w, lua_toboolean(L, index) ? "true" : "false", lua_toboolean(L, index) ? 4 : 5);
    else if (type == LUA_TNUMBER) {
        char n[64];
        if (lua_isinteger(L, index)) snprintf(n, sizeof n, "%lld", (long long)lua_tointeger(L, index));
        else if (isfinite(lua_tonumber(L, index))) snprintf(n, sizeof n, "%.17g", (double)lua_tonumber(L, index));
        else snprintf(n, sizeof n, "null");
        json_write(L, w, n, strlen(n));
    } else if (type == LUA_TTABLE) {
        size_t length = lua_rawlen(L, index);
        /* An explicit __array flag is control-state only; it never inspects
         * business metadata and makes empty DAP arrays unambiguous. */
        lua_getfield(L, index, "__array"); bool array = lua_toboolean(L, -1); lua_pop(L, 1);
        array = array || length > 0;
        json_write(L, w, array ? "[" : "{", 1);
        bool first = true;
        if (array) {
            for (size_t i = 1; i <= length; ++i) {
                if (!first) json_write(L, w, ",", 1); first = false;
                lua_rawgeti(L, index, (lua_Integer)i); json_encode(L, w, -1, depth+1); lua_pop(L, 1);
            }
        } else {
            lua_pushnil(L);
            while (lua_next(L, index)) {
                if (lua_type(L, -2) != LUA_TSTRING) luaL_error(L, "JSON_OBJECT_KEY");
                if (!first) json_write(L, w, ",", 1); first = false;
                size_t n; const char *s = lua_tolstring(L, -2, &n); json_quote(L, w, s, n);
                json_write(L, w, ":", 1); json_encode(L, w, -1, depth+1); lua_pop(L, 1);
            }
        }
        json_write(L, w, array ? "]" : "}", 1);
    } else if (type == LUA_TNIL || type == LUA_TLIGHTUSERDATA) json_write(L, w, "null", 4);
    else luaL_error(L, "JSON_VALUE_TYPE");
}

static void dbg_string(lua_State *L, int object, const char *key, const char *value) {
    lua_pushstring(L, value); lua_setfield(L, object < 0 ? object - 1 : object, key);
}
static void dbg_int(lua_State *L, int object, const char *key, lua_Integer value) {
    lua_pushinteger(L, value); lua_setfield(L, object < 0 ? object - 1 : object, key);
}
static void dbg_bool(lua_State *L, int object, const char *key, bool value) {
    lua_pushboolean(L, value); lua_setfield(L, object < 0 ? object - 1 : object, key);
}
static int dbg_encode_message(lua_State *L) {
    WsDebugger *d = lua_touserdata(L, 1);
    size_t start = d->output_length;
    if (DBG_OUTPUT - start < 48) return luaL_error(L, "DAP_OUTPUT_LIMIT");
    d->output_length += 32;
    JsonWriter w = {d, d->output_length, 0};
    json_encode(L, &w, 2, 0);
    size_t length = d->output_length - start - 32;
    char header[64]; int n = snprintf(header, sizeof header, "Content-Length: %zu\r\n\r\n", length);
    memmove(d->output + start + (size_t)n, d->output + start + 32, length);
    memcpy(d->output + start, header, (size_t)n);
    d->output_length = start + (size_t)n + length;
    return 0;
}
static bool dbg_queue(WsDebugger *d, int index) {
    lua_State *L = d->L;
    index = lua_absindex(L, index);
    size_t before = d->output_length;
    lua_pushcfunction(L, dbg_encode_message); lua_pushlightuserdata(L, d); lua_pushvalue(L, index);
    if (lua_pcall(L, 2, 0, 0) != LUA_OK) { lua_pop(L, 1); d->output_length = before; dbg_detach(d); return false; }
    if (!d->blocked_at) d->blocked_at = dbg_clock();
    return true;
}
static void dbg_envelope(lua_State *L, WsDebugger *d, const char *type) {
    if (d->sequence >= INT32_MAX) luaL_error(L, "DAP_SEQUENCE_LIMIT");
    lua_newtable(L); dbg_int(L, -1, "seq", ++d->sequence); dbg_string(L, -1, "type", type);
}

typedef struct RequestContext { WsDebugger *d; void *context; WsDebuggerRequest request; const char *command; int arguments; } RequestContext;
static int dbg_dispatch(lua_State *L) {
    RequestContext *r = lua_touserdata(L, 1);
    WsDebugger *d = r->d;
    const char *command = r->command;
    if (!strcmp(command, "initialize")) {
        if (d->initialized) return luaL_error(L, "ALREADY_INITIALIZED");
        const char *positions[] = {"linesStartAt1", "columnsStartAt1"};
        for (unsigned i = 0; i < 2; ++i) {
            lua_getfield(L, 2, positions[i]);
            if (!lua_isnil(L, -1) && (!lua_isboolean(L, -1) || !lua_toboolean(L, -1)))
                return luaL_error(L, "DAP_ONE_BASED_POSITIONS_REQUIRED");
            lua_pop(L, 1);
        }
        lua_getfield(L, 2, "pathFormat");
        if (!lua_isnil(L, -1) && (lua_type(L, -1) != LUA_TSTRING || strcmp(lua_tostring(L, -1), "path")))
            return luaL_error(L, "DAP_NATIVE_PATHS_REQUIRED");
        lua_pop(L, 1);
        d->initialized = true;
        lua_newtable(L);
        dbg_bool(L, -1, "supportsConfigurationDoneRequest", true);
        dbg_bool(L, -1, "supportsTerminateRequest", false);
        dbg_bool(L, -1, "supportsSetVariable", false);
        dbg_bool(L, -1, "supportsEvaluateForHovers", false);
        dbg_bool(L, -1, "supportsDelayedStackTraceLoading", true);
        return 1;
    }
    if (!d->initialized) return luaL_error(L, "INITIALIZE_REQUIRED");
    if (!strcmp(command, "attach") || !strcmp(command, "launch")) { d->attached = true; lua_newtable(L); return 1; }
    if (!strcmp(command, "configurationDone")) {
        if (!d->attached) return luaL_error(L, "ATTACH_REQUIRED");
        d->configured = true; d->waiting = false; lua_newtable(L); return 1;
    }
    if (!strcmp(command, "disconnect")) {
        d->stopped = d->pause = d->waiting = false; d->step = 0;
        d->detaching = true;
        lua_newtable(L); return 1;
    }
    if (!strcmp(command, "setExceptionBreakpoints")) {
        lua_newtable(L); lua_newtable(L); dbg_bool(L, -1, "__array", true); lua_setfield(L, -2, "breakpoints"); return 1;
    }
    if (!strcmp(command, "pause")) { d->pause = true; lua_newtable(L); return 1; }
    if (!strcmp(command, "continue") || !strcmp(command, "next") || !strcmp(command, "stepIn") || !strcmp(command, "stepOut")) {
        if (!d->stopped) return luaL_error(L, "notStopped");
        lua_getfield(L, 2, "threadId"); lua_Integer thread = luaL_checkinteger(L, -1); lua_pop(L, 1);
        if (thread <= 0 || thread > INT32_MAX) return luaL_error(L, "INVALID_THREAD");
        int id = (int)thread;
        int before = lua_gettop(L);
        r->request(r->context, L, command, 2);
        lua_settop(L, before);
        d->step_thread = id;
        d->step = !strcmp(command, "next") ? 1 : !strcmp(command, "stepIn") ? 2 : !strcmp(command, "stepOut") ? 3 : 0;
        d->stopped = d->pause = false;
        lua_newtable(L); if (!strcmp(command, "continue")) dbg_bool(L, -1, "allThreadsContinued", true);
        return 1;
    }
    return r->request(r->context, L, command, 2);
}

static int dbg_process(lua_State *L) {
    RequestContext *r = lua_touserdata(L, 1); WsDebugger *d = r->d;
    size_t n; const char *input = lua_tolstring(L, 2, &n);
    JsonReader j = {L, (const unsigned char *)input, (const unsigned char *)input+n, 0};
    json_value(&j, 0); json_space(&j);
    if (j.p != j.end || !lua_istable(L, 3)) return luaL_error(L, "INVALID_DAP_REQUEST");
    lua_getfield(L, 3, "seq"); lua_Integer sequence = luaL_checkinteger(L, -1); lua_pop(L, 1);
    if (sequence <= 0 || sequence > INT32_MAX) return luaL_error(L, "INVALID_DAP_SEQUENCE");
    lua_getfield(L, 3, "type"); const char *type = lua_tostring(L, -1);
    if (!type || strcmp(type, "request")) return luaL_error(L, "DAP_REQUEST_REQUIRED"); lua_pop(L, 1);
    lua_getfield(L, 3, "command"); const char *command = luaL_checkstring(L, -1);
    if (strlen(command) > 128 || strlen(command) != lua_rawlen(L, -1)) return luaL_error(L, "INVALID_DAP_COMMAND");
    r->command = command;
    lua_getfield(L, 3, "arguments"); if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
    int arguments = lua_gettop(L);
    dbg_envelope(L, d, "response"); int response = lua_gettop(L);
    dbg_int(L, response, "request_seq", sequence); dbg_string(L, response, "command", command);
    lua_pushcfunction(L, dbg_dispatch); lua_pushlightuserdata(L, r); lua_pushvalue(L, arguments);
    int status = lua_pcall(L, 2, 1, 0);
    dbg_bool(L, response, "success", status == LUA_OK);
    if (status == LUA_OK) lua_setfield(L, response, "body");
    else { dbg_string(L, response, "message", lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "DEBUGGER_INSPECTION_FAILED"); lua_pop(L, 1); }
    if (!dbg_queue(d, response)) return 0;
    if (status == LUA_OK && (!strcmp(command, "attach") || !strcmp(command, "launch"))) {
        dbg_envelope(L, d, "event"); dbg_string(L, -1, "event", "initialized"); dbg_queue(d, -1); lua_pop(L, 1);
    }
    if (status == LUA_OK && !strcmp(command, "disconnect")) {
        /* Flush queued response before close; poll marks fd closed once sent. */
        d->attached = false;
    }
    return 0;
}

static void dbg_flush(WsDebugger *d) {
    if (d->fd < 0) return;
    while (d->output_sent < d->output_length) {
#ifdef MSG_NOSIGNAL
        ssize_t n = send(d->fd, d->output + d->output_sent, d->output_length - d->output_sent, MSG_NOSIGNAL);
#else
        ssize_t n = send(d->fd, d->output + d->output_sent, d->output_length - d->output_sent, 0);
#endif
        if (n > 0) { d->output_sent += (size_t)n; continue; }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        dbg_detach(d); return;
    }
    if (d->output_sent == d->output_length) {
        d->output_sent = d->output_length = 0; d->blocked_at = 0;
        if (d->detaching) dbg_detach(d);
    } else if (dbg_clock() - d->blocked_at > 5000) dbg_detach(d);
}

WsDebugger *ws_debugger_connect(const char *path, const char *configuration, bool wait, char *error, size_t capacity) {
    struct sockaddr_un address = {0}; address.sun_family = AF_UNIX;
    if (!path || strlen(path) >= sizeof address.sun_path) { snprintf(error, capacity, "DEBUG_SOCKET_PATH_TOO_LONG"); return NULL; }
    struct stat info;
    if (lstat(path, &info) || !S_ISSOCK(info.st_mode) || info.st_uid != getuid() || (info.st_mode & 0077)) {
        snprintf(error, capacity, "DEBUG_SOCKET_MUST_BE_OWNER_ONLY"); return NULL;
    }
    WsDebugger *d = calloc(1, sizeof *d);
    if (!d) { snprintf(error, capacity, "DEBUG_OUT_OF_MEMORY"); return NULL; }
    d->fd = -1;
    d->input = malloc(DBG_PACKET + DBG_HEADER);
    d->output = malloc(DBG_OUTPUT);
    d->L = lua_newstate(dbg_alloc, d, 0);
    if (!d->input || !d->output || !d->L) { snprintf(error, capacity, "DEBUG_OUT_OF_MEMORY"); ws_debugger_destroy(d); return NULL; }
    d->fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (d->fd < 0) goto connection_error;
#ifdef SO_NOSIGPIPE
    { int one = 1; (void)setsockopt(d->fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one); }
#endif
    if (fcntl(d->fd, F_SETFL, O_NONBLOCK) || fcntl(d->fd, F_SETFD, FD_CLOEXEC)) goto connection_error;
    memcpy(address.sun_path, path, strlen(path)+1);
    if (connect(d->fd, (struct sockaddr *)&address, sizeof address)) {
        if (errno != EINPROGRESS) goto connection_error;
        struct pollfd descriptor = {d->fd, POLLOUT, 0};
        if (poll(&descriptor, 1, 3000) <= 0) goto connection_error;
        int status = 0; socklen_t length = sizeof status;
        if (getsockopt(d->fd, SOL_SOCKET, SO_ERROR, &status, &length) || status) goto connection_error;
    }
    /* Construct hello through the same protected JSON writer. */
    d->waiting = wait;
    lua_State *L = d->L;
    /* These pushes need no allocation apart from interned strings. Bootstrap
     * the complete hello inside a protected operation below. */
    lua_pushcfunction(L, dbg_hello); lua_pushlightuserdata(L, d);
    lua_pushlightuserdata(L, (void *)(configuration ? configuration : ""));
    if (lua_pcall(L, 2, 0, 0) != LUA_OK) { snprintf(error, capacity, "DEBUG_HELLO_FAILED"); ws_debugger_destroy(d); return NULL; }
    dbg_flush(d);
    if (d->fd < 0) { snprintf(error, capacity, "DEBUG_HELLO_FAILED"); ws_debugger_destroy(d); return NULL; }
    return d;
connection_error:
    snprintf(error, capacity, "DEBUG_CONNECT_FAILED: %s", strerror(errno));
    ws_debugger_destroy(d); return NULL;
}

static int dbg_hello(lua_State *L) {
    WsDebugger *d = lua_touserdata(L, 1);
    lua_newtable(L); dbg_int(L, -1, "pid", getpid()); dbg_int(L, -1, "protocol", 1);
    lua_pushstring(L, lua_touserdata(L, 2)); lua_setfield(L, -2, "configuration");
    JsonWriter writer = {d, 0, 0};
    json_write(L, &writer, "WSDBG1 ", 7); json_encode(L, &writer, -1, 0); json_write(L, &writer, "\n", 1);
    if (d->output_length > DBG_HEADER) return luaL_error(L, "DEBUG_HELLO_LIMIT");
    d->blocked_at = dbg_clock(); return 0;
}

void ws_debugger_destroy(WsDebugger *d) {
    if (!d) return;
    dbg_detach(d); if (d->L) lua_close(d->L);
    free(d->input); free(d->output); free(d->extension); free(d);
}

void ws_debugger_poll(WsDebugger *d, void *context, WsDebuggerRequest request) {
    if (!d || d->fd < 0) return;
    dbg_flush(d); if (d->fd < 0) return;
    for (unsigned batch = 0; batch < 32 && d->fd >= 0; ++batch) {
        if (d->input_length < DBG_PACKET + DBG_HEADER) {
            ssize_t n = recv(d->fd, d->input + d->input_length, DBG_PACKET + DBG_HEADER - d->input_length, 0);
            if (n > 0) { if (!d->input_length) d->incomplete_at = dbg_clock(); d->input_length += (size_t)n; }
            else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) { dbg_detach(d); break; }
        }
        size_t header = 0;
        for (size_t i = 3; i < d->input_length && i < DBG_HEADER; ++i)
            if (!memcmp(d->input+i-3, "\r\n\r\n", 4)) { header = i+1; break; }
        if (!header) {
            if (d->input_length >= DBG_HEADER) dbg_detach(d);
            break;
        }
        size_t length = 0; bool found = false, valid = true;
        for (size_t at = 0; at < header-2;) {
            size_t end = at;
            while (end+1 < header && !(d->input[end] == '\r' && d->input[end+1] == '\n')) ++end;
            if (end == at) break;
            if (end-at >= 16 && !memcmp(d->input+at, "Content-Length:", 15)) {
                if (found) valid = false;
                found = true; size_t p = at+15;
                while (p < end && d->input[p] == ' ') ++p;
                if (p == end) valid = false;
                for (; p < end; ++p) {
                    if (d->input[p] < '0' || d->input[p] > '9' || length > DBG_PACKET/10) { valid = false; break; }
                    length = length*10 + d->input[p]-'0';
                }
            }
            at = end+2;
        }
        if (!valid || !found || !length || length > DBG_PACKET) { dbg_detach(d); break; }
        if (d->input_length < header+length) break;
        lua_State *L = d->L; lua_settop(L, 0);
        RequestContext operation = {d, context, request, NULL, 0};
        lua_pushcfunction(L, dbg_process); lua_pushlightuserdata(L, &operation);
        /* input string allocation is protected by a wrapper (below). */
        lua_pushlightuserdata(L, d->input+header); lua_pushinteger(L, (lua_Integer)length);
        lua_pushcfunction(L, dbg_process_bytes); lua_insert(L, 1);
        if (lua_pcall(L, 4, 0, 0) != LUA_OK) { lua_settop(L, 0); dbg_detach(d); break; }
        memmove(d->input, d->input+header+length, d->input_length-header-length);
        d->input_length -= header+length; d->incomplete_at = d->input_length ? dbg_clock() : 0;
        dbg_flush(d);
    }
    if (d->input_length && dbg_clock()-d->incomplete_at > 5000) dbg_detach(d);
}

static int dbg_process_bytes(lua_State *L) {
    lua_pushvalue(L, 1); lua_pushvalue(L, 2);
    lua_pushlstring(L, lua_touserdata(L, 3), (size_t)lua_tointeger(L, 4));
    /* arguments from caller are [process, context, bytes, length]. */
    lua_call(L, 2, 0); return 0;
}

typedef struct EventContext { WsDebugger *d; int thread, code; const char *reason; } EventContext;
static int dbg_event(lua_State *L) {
    EventContext *e = lua_touserdata(L, 1); WsDebugger *d = e->d;
    dbg_envelope(L, d, "event");
    dbg_string(L, -1, "event", e->reason ? "stopped" : "exited");
    lua_newtable(L);
    if (e->reason) {
        dbg_string(L, -1, "reason", e->reason); dbg_int(L, -1, "threadId", e->thread); dbg_bool(L, -1, "allThreadsStopped", true);
    } else dbg_int(L, -1, "exitCode", e->code);
    lua_setfield(L, -2, "body"); dbg_queue(d, -1);
    if (!e->reason) { dbg_envelope(L, d, "event"); dbg_string(L, -1, "event", "terminated"); dbg_queue(d, -1); }
    return 0;
}
void ws_debugger_stop(WsDebugger *d, int thread, const char *reason) {
    if (!d || d->fd < 0 || !d->configured) return;
    d->stopped = true; d->pause = false; d->step = 0;
    EventContext event = {d, thread, 0, reason};
    lua_State *L = d->L; lua_settop(L, 0);
    lua_pushcfunction(L, dbg_event); lua_pushlightuserdata(L, &event);
    if (lua_pcall(L, 1, 0, 0) != LUA_OK) dbg_detach(d);
    dbg_flush(d);
}
void ws_debugger_exited(WsDebugger *d, int code) {
    if (!d || d->fd < 0) return;
    EventContext event = {d, 0, code, NULL}; lua_State *L = d->L; lua_settop(L, 0);
    lua_pushcfunction(L, dbg_event); lua_pushlightuserdata(L, &event);
    if (lua_pcall(L, 1, 0, 0) == LUA_OK) dbg_flush(d);
}
bool ws_debugger_connected(const WsDebugger *d) { return d && d->fd >= 0; }
bool ws_debugger_waiting(const WsDebugger *d) { return ws_debugger_connected(d) && d->waiting; }
bool ws_debugger_stopped(const WsDebugger *d) { return ws_debugger_connected(d) && d->stopped; }
bool ws_debugger_pause_requested(const WsDebugger *d) { return ws_debugger_connected(d) && d->configured && d->pause; }
int ws_debugger_step(const WsDebugger *d) { return ws_debugger_connected(d) ? d->step : 0; }
int ws_debugger_step_thread(const WsDebugger *d) { return d ? d->step_thread : 0; }
int ws_debugger_hook_mask(const WsDebugger *d) { return ws_debugger_connected(d) ? LUA_MASKLINE | LUA_MASKCOUNT : 0; }
int ws_debugger_hook_count(const WsDebugger *d) { return ws_debugger_connected(d) ? 10000 : 0; }
void *ws_debugger_extension(WsDebugger *d, size_t size) {
    if (!d || size > 8u*1024u*1024u) return NULL;
    if (!d->extension) d->extension = calloc(1, size);
    return d->extension;
}
