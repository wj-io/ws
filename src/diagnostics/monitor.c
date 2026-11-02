#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif
#include "monitor.h"
#include "profiler.h"
#include "report.h"
#include "message/codec.h"
#include "log/file_config.h"
#include "lauxlib.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

enum { REQUEST_LIMIT = 8192, RESPONSE_LIMIT = 4 * 1024 * 1024, LUA_MEMORY_LIMIT = 4 * 1024 * 1024,
       CLIENT_LIMIT = 8 };
enum ClientState { READING, GUARDING, COLLECTING, WRITING };

struct WsMonitor {
    struct WsMonitor *owner, *collector, *clients[CLIENT_LIMIT];
    int listener, client;
    lua_State *L;
    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    dev_t device;
    ino_t inode;
    enum ClientState state;
    unsigned char request[REQUEST_LIMIT], header[4];
    size_t header_read, request_read, request_length, response_sent;
    unsigned char *response;
    size_t response_size;
    char mode[16], filter[768];
    uint64_t duration_ms, slow_ms, started_ns, deadline_ns, request_deadline_ns;
    uint64_t max_rss, max_profile, resource_at, cpu_at, rss;
    double max_cpu, cpu_percent;
    bool cpu_known, rss_known;
    bool control_request;
    size_t lua_bytes;
};

static void *monitor_allocate(void *context, void *pointer, size_t old_size, size_t new_size) {
    WsMonitor *m = context;
    if (!pointer) old_size = 0; /* Lua uses osize as a type tag for new objects. */
    if (!new_size) { free(pointer); m->lua_bytes -= old_size; return NULL; }
    if (new_size > old_size && new_size - old_size > LUA_MEMORY_LIMIT - m->lua_bytes) return NULL;
    void *next = realloc(pointer, new_size);
    if (next) m->lua_bytes = m->lua_bytes - old_size + new_size;
    return next;
}

static uint64_t monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static uint64_t process_cpu_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts)) return 0;
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static bool resident_bytes(uint64_t *result) {
#ifdef __APPLE__
    mach_task_basic_info_data_t info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) != KERN_SUCCESS)
        return false;
    *result = info.resident_size;
    return true;
#elif defined(__linux__)
    FILE *input = fopen("/proc/self/statm", "r");
    if (!input) return false;
    unsigned long long size, pages;
    bool ok = fscanf(input, "%llu %llu", &size, &pages) == 2;
    fclose(input);
    long page_size = sysconf(_SC_PAGESIZE);
    if (!ok || page_size <= 0 || pages > UINT64_MAX / (uint64_t)page_size) return false;
    *result = pages * (uint64_t)page_size;
    return true;
#else
    (void)result;
    return false;
#endif
}

static void socket_options(int fd) {
    (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    int enabled = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof enabled);
#endif
}

static ssize_t send_bytes(int fd, const void *bytes, size_t size) {
#ifdef MSG_NOSIGNAL
    return send(fd, bytes, size, MSG_NOSIGNAL);
#else
    return send(fd, bytes, size, 0);
#endif
}

static void error_text(char *error, size_t cap, const char *operation) {
    if (cap) snprintf(error, cap, "%s: %s", operation, strerror(errno));
}

WsMonitor *ws_monitor_create(const char *path, char *error, size_t capacity) {
    if (!path || !path[0] || strlen(path) >= sizeof(((struct sockaddr_un *)0)->sun_path)) {
        if (capacity) snprintf(error, capacity, "INVALID_ADMIN_SOCKET: path is empty or too long");
        return NULL;
    }
    struct stat existing;
    if (!lstat(path, &existing) || errno != ENOENT) {
        if (capacity) snprintf(error, capacity, "ADMIN_SOCKET_EXISTS: refusing to replace %s", path);
        return NULL;
    }
    WsMonitor *m = calloc(1, sizeof *m);
    if (!m) { if (capacity) snprintf(error, capacity, "OUT_OF_MEMORY"); return NULL; }
    m->listener = m->client = -1;
    m->L = lua_newstate(monitor_allocate, m, 0);
    if (!m->L) { free(m); if (capacity) snprintf(error, capacity, "OUT_OF_MEMORY"); return NULL; }
    m->listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (m->listener < 0) goto failed;
    socket_options(m->listener);
    if (fcntl(m->listener, F_SETFL, O_NONBLOCK)) goto failed;
    struct sockaddr_un address = {.sun_family=AF_UNIX};
    snprintf(address.sun_path, sizeof address.sun_path, "%s", path);
    if (bind(m->listener, (struct sockaddr *)&address, sizeof address)) goto failed;
    snprintf(m->path, sizeof m->path, "%s", path);
    if (lstat(path, &existing)) goto failed;
    m->device = existing.st_dev;
    m->inode = existing.st_ino;
    if (chmod(path, 0600) || listen(m->listener, CLIENT_LIMIT)) goto failed;
    m->resource_at = monotonic_ns();
    m->cpu_at = process_cpu_ns();
    m->rss_known = resident_bytes(&m->rss);
    return m;
failed:
    error_text(error, capacity, "ADMIN_SOCKET");
    ws_monitor_destroy(m);
    return NULL;
}

static void disconnect_client(WsMonitor *m) {
    if (m->client >= 0) close(m->client);
    m->client = -1;
    free(m->response);
    m->response = NULL;
    m->response_size = m->response_sent = 0;
    m->header_read = m->request_read = m->request_length = 0;
    m->state = READING;
    m->control_request = false;
    if (m->L) lua_settop(m->L, 0);
}

void ws_monitor_destroy(WsMonitor *m) {
    if (!m) return;
    for (unsigned i = 0; i < CLIENT_LIMIT; ++i) ws_monitor_destroy(m->clients[i]);
    disconnect_client(m);
    if (m->listener >= 0) close(m->listener);
    struct stat existing;
    if (m->path[0] && !lstat(m->path, &existing) && S_ISSOCK(existing.st_mode) &&
        existing.st_dev == m->device && existing.st_ino == m->inode) (void)unlink(m->path);
    if (m->L) lua_close(m->L);
    free(m);
}

static int decode_request(lua_State *L) {
    WsMonitor *m = lua_touserdata(L, 1);
    WsPayload payload = {.data=m->request, .size=m->request_length, .count=1};
    ws_payload_decode(L, &payload);
    luaL_checktype(L, -1, LUA_TTABLE);
    lua_getfield(L, -1, "action");
    if (!lua_isnil(L, -1)) {
        const char *action = luaL_checkstring(L, -1);
        if (strcmp(action, "log")) return luaL_error(L, "INVALID_ADMIN_ACTION");
        lua_pop(L, 1);
        m->control_request = true;
        return 1;
    }
    lua_pop(L, 1);
    lua_getfield(L, -1, "mode");
    const char *mode = luaL_checkstring(L, -1);
    if (strcmp(mode, "runtime") && strcmp(mode, "lua-samples") && strcmp(mode, "calls"))
        return luaL_error(L, "INVALID_PROFILE_MODE");
    snprintf(m->mode, sizeof m->mode, "%s", mode);
    lua_pop(L, 1);
    lua_getfield(L, -1, "filter");
    const char *filter = lua_isnil(L, -1) ? "" : luaL_checkstring(L, -1);
    if (strlen(filter) >= sizeof m->filter) return luaL_error(L, "PROFILE_FILTER_TOO_LONG");
    snprintf(m->filter, sizeof m->filter, "%s", filter);
    lua_pop(L, 1);
    lua_getfield(L, -1, "duration_ms");
    lua_Integer duration = luaL_optinteger(L, -1, 1000);
    if (duration < 10 || duration > 60000) return luaL_error(L, "INVALID_PROFILE_DURATION: expected 10..60000ms");
    m->duration_ms = (uint64_t)duration;
    lua_pop(L, 1);
    lua_getfield(L, -1, "max_cpu_percent");
    m->max_cpu = luaL_optnumber(L, -1, 0);
    if (!isfinite(m->max_cpu) || m->max_cpu < 0 || m->max_cpu > 100000)
        return luaL_error(L, "INVALID_CPU_LIMIT");
    lua_pop(L, 1);
    lua_getfield(L, -1, "max_rss_mb");
    lua_Integer rss = luaL_optinteger(L, -1, 0);
    if (rss < 0 || rss > 1048576) return luaL_error(L, "INVALID_RSS_LIMIT");
    m->max_rss = (uint64_t)rss * 1024 * 1024;
    lua_pop(L, 1);
    lua_getfield(L, -1, "max_profile_mb");
    lua_Integer profile = luaL_optinteger(L, -1, 16);
    if (profile < 1 || profile > 16) return luaL_error(L, "INVALID_PROFILE_MEMORY_LIMIT: expected 1..16MiB");
    m->max_profile = (uint64_t)profile * 1024 * 1024;
    lua_pop(L, 1);
    lua_getfield(L, -1, "slow_ms");
    lua_Integer slow = luaL_optinteger(L, -1, 0);
    if (slow < 0 || slow > 60000) return luaL_error(L, "INVALID_SLOW_THRESHOLD");
    if (slow && strcmp(m->mode, "calls")) return luaL_error(L, "SLOW_THRESHOLD_REQUIRES_CALLS");
    m->slow_ms = (uint64_t)slow;
    return 0;
}

static bool encode_response(WsMonitor *m) {
    WsPayload payload = {0}; char error[256];
    if (!ws_payload_encode(m->L, -1, 1, RESPONSE_LIMIT, &payload, error, sizeof error)) return false;
    unsigned char *bytes = malloc(payload.size + 4);
    if (!bytes) { ws_payload_clear(&payload); return false; }
    uint32_t length = htonl((uint32_t)payload.size);
    memcpy(bytes, &length, 4); memcpy(bytes + 4, payload.data, payload.size);
    m->response = bytes;
    m->response_size = payload.size + 4;
    m->response_sent = 0;
    m->state = WRITING;
    m->request_deadline_ns = monotonic_ns() + UINT64_C(10000000000);
    ws_payload_clear(&payload);
    return true;
}

typedef struct FailureContext { const char *reason, *error; } FailureContext;

static int make_failure(lua_State *L) {
    FailureContext *operation = lua_touserdata(L, 1);
    lua_newtable(L);
    lua_pushstring(L, "REJECTED"); lua_setfield(L, -2, "status");
    lua_pushstring(L, operation->reason); lua_setfield(L, -2, "stop_reason");
    lua_pushstring(L, operation->error); lua_setfield(L, -2, "error");
    return 1;
}

static void failure_response(WsMonitor *m, const char *reason, const char *error) {
    lua_settop(m->L, 0);
    FailureContext operation = {reason, error};
    lua_pushcfunction(m->L, make_failure); lua_pushlightuserdata(m->L, &operation);
    if (lua_pcall(m->L, 1, 1, 0) != LUA_OK) { disconnect_client(m); return; }
    if (!encode_response(m)) disconnect_client(m);
}

typedef struct FinishContext { void *context; WsMonitorFinish finish; const char *reason; } FinishContext;

typedef struct ControlContext { void *context; WsMonitorControl control; } ControlContext;

static int call_control(lua_State *L) {
    ControlContext *operation = lua_touserdata(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    if (!operation->control) return luaL_error(L, "ADMIN_CONTROL_UNAVAILABLE");
    if (operation->control(operation->context, L, 2) != 1)
        return luaL_error(L, "ADMIN_CONTROL_FAILED");
    luaL_checktype(L, -1, LUA_TTABLE);
    return 1;
}

static int control_failure(lua_State *L) {
    const char *error = lua_touserdata(L, 1);
    lua_createtable(L, 0, 2);
    lua_pushboolean(L, 0); lua_setfield(L, -2, "ok");
    lua_pushstring(L, error); lua_setfield(L, -2, "error");
    return 1;
}

static void control_error(WsMonitor *m, const char *error) {
    lua_settop(m->L, 0);
    lua_pushcfunction(m->L, control_failure); lua_pushlightuserdata(m->L, (void *)error);
    if (lua_pcall(m->L, 1, 1, 0) != LUA_OK || !encode_response(m)) disconnect_client(m);
}

static void run_control(WsMonitor *m, void *context, WsMonitorControl control) {
    ControlContext operation = {context, control};
    lua_pushcfunction(m->L, call_control); lua_pushlightuserdata(m->L, &operation); lua_pushvalue(m->L, 1);
    if (lua_pcall(m->L, 2, 1, 0) != LUA_OK) {
        char error[256]; snprintf(error, sizeof error, "%.240s", lua_tostring(m->L, -1) ? lua_tostring(m->L, -1) : "ADMIN_CONTROL_FAILED");
        control_error(m, error);
    } else if (!encode_response(m)) control_error(m, "ADMIN_RESPONSE_TOO_LARGE");
}

static int call_finish(lua_State *L) {
    FinishContext *operation = lua_touserdata(L, 1);
    if (!operation->finish(operation->context, L, operation->reason))
        return luaL_error(L, "PROFILE_FINALIZE_FAILED");
    luaL_checktype(L, -1, LUA_TTABLE);
    return 1;
}

typedef struct DecorateContext { WsMonitor *monitor; const char *reason; } DecorateContext;

typedef struct SlowFunction {
    uint64_t complete_ns, incomplete_ns;
    lua_Integer line;
    char name[192], file[384];
} SlowFunction;

static uint64_t integer_field(lua_State *L, int index, const char *field) {
    lua_getfield(L, index, field);
    lua_Integer number = lua_tointeger(L, -1);
    lua_pop(L, 1);
    return number > 0 ? (uint64_t)number : 0;
}

static uint64_t slow_value(const SlowFunction *function) {
    return function->complete_ns > function->incomplete_ns ? function->complete_ns : function->incomplete_ns;
}

static void append_slow_functions(lua_State *L, WsMonitor *m) {
    if (!m->slow_ms) return;
    int profile = lua_absindex(L, -1);
    SlowFunction top[20]; unsigned count = 0;
    lua_getfield(L, profile, "frames");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return; }
    size_t frames = lua_rawlen(L, -1);
    if (frames > 512) frames = 512;
    for (size_t i = 1; i <= frames; ++i) {
        lua_rawgeti(L, -1, (lua_Integer)i);
        if (!lua_istable(L, -1)) { lua_pop(L, 1); continue; }
        SlowFunction function = {0};
        function.complete_ns = integer_field(L, -1, "max_ns");
        function.incomplete_ns = integer_field(L, -1, "max_incomplete_ns");
        if (slow_value(&function) < m->slow_ms * UINT64_C(1000000)) { lua_pop(L, 1); continue; }
        function.line = (lua_Integer)integer_field(L, -1, "line");
        lua_getfield(L, -1, "name");
        snprintf(function.name, sizeof function.name, "%.190s", lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown");
        lua_pop(L, 1);
        lua_getfield(L, -1, "file");
        snprintf(function.file, sizeof function.file, "%.382s", lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown");
        lua_pop(L, 2);
        unsigned position = 0;
        while (position < count && slow_value(&top[position]) >= slow_value(&function)) ++position;
        if (position == 20) continue;
        if (count < 20) ++count;
        for (unsigned move = count - 1; move > position; --move) top[move] = top[move - 1];
        top[position] = function;
    }
    lua_pop(L, 1);
    lua_createtable(L, (int)count, 0);
    for (unsigned i = 0; i < count; ++i) {
        lua_createtable(L, 0, 6);
        lua_pushstring(L, top[i].name); lua_setfield(L, -2, "name");
        lua_pushstring(L, top[i].file); lua_setfield(L, -2, "file");
        lua_pushinteger(L, top[i].line); lua_setfield(L, -2, "line");
        lua_pushinteger(L, (lua_Integer)top[i].complete_ns); lua_setfield(L, -2, "max_complete_ns");
        lua_pushinteger(L, (lua_Integer)top[i].incomplete_ns); lua_setfield(L, -2, "max_incomplete_ns");
        lua_pushstring(L, "incomplete is an observed window, not a completed call"); lua_setfield(L, -2, "note");
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, profile, "slow_functions");
    lua_pushinteger(L, (lua_Integer)m->slow_ms); lua_setfield(L, profile, "slow_threshold_ms");
}

static int decorate_response(lua_State *L) {
    DecorateContext *operation = lua_touserdata(L, 1);
    WsMonitor *m = operation->monitor;
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_pushstring(L, "OK"); lua_setfield(L, 2, "status");
    lua_pushstring(L, operation->reason); lua_setfield(L, 2, "stop_reason");
    lua_getfield(L, 2, "profile");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "mode");
        bool has_mode = lua_isstring(L, -1); lua_pop(L, 1);
        if (!has_mode) { lua_pushstring(L, m->mode); lua_setfield(L, -2, "mode"); }
        lua_getfield(L, -1, "duration_ns");
        bool has_duration = lua_isinteger(L, -1); lua_pop(L, 1);
        if (!has_duration) {
            lua_pushinteger(L, (lua_Integer)(monotonic_ns() - m->started_ns)); lua_setfield(L, -2, "duration_ns");
        }
        lua_pushstring(L, operation->reason); lua_setfield(L, -2, "stop_reason");
        if (strcmp(operation->reason, "DURATION")) {
            lua_pushstring(L, "PARTIAL"); lua_setfield(L, -2, "status");
        }
        lua_pushnumber(L, m->cpu_percent); lua_setfield(L, -2, "observed_process_cpu_percent");
        lua_pushinteger(L, (lua_Integer)m->rss); lua_setfield(L, -2, "observed_rss_bytes");
        lua_pushnumber(L, m->max_cpu); lua_setfield(L, -2, "max_cpu_percent");
        lua_pushinteger(L, (lua_Integer)m->max_rss); lua_setfield(L, -2, "max_rss_bytes");
        lua_pushinteger(L, (lua_Integer)m->max_profile); lua_setfield(L, -2, "max_profile_bytes");
        append_slow_functions(L, m);
    }
    lua_settop(L, 2);
    return 1;
}

static void finish_collection(WsMonitor *m, void *context, WsMonitorFinish finish,
                               const char *reason, bool deliver) {
    m->state = READING; /* collection is no longer active before callback */
    if (m->owner && m->owner->collector == m) m->owner->collector = NULL;
    lua_settop(m->L, 0);
    FinishContext operation = {context, finish, reason};
    lua_pushcfunction(m->L, call_finish);
    lua_pushlightuserdata(m->L, &operation);
    int status = lua_pcall(m->L, 1, 1, 0);
    if (!deliver) { disconnect_client(m); return; }
    if (status != LUA_OK) {
        char error[256];
        snprintf(error, sizeof error, "%.240s", lua_tostring(m->L, -1) ? lua_tostring(m->L, -1) : "PROFILE_FINALIZE_FAILED");
        failure_response(m, "PROFILE_FINALIZE_FAILED", error);
        return;
    }
    DecorateContext decoration = {m, reason};
    lua_pushcfunction(m->L, decorate_response); lua_pushlightuserdata(m->L, &decoration);
    lua_pushvalue(m->L, 1);
    if (lua_pcall(m->L, 2, 1, 0) != LUA_OK) {
        failure_response(m, "PROFILE_MEMORY_LIMIT", "bounded monitor result memory exhausted"); return;
    }
    if (!encode_response(m)) failure_response(m, "PROFILE_SERIALIZATION_FAILED", "profile exceeds bounded output protocol");
}

static void resource_window(WsMonitor *m, uint64_t now) {
    if (now - m->resource_at < UINT64_C(500000000)) return;
    uint64_t cpu = process_cpu_ns();
    m->cpu_percent = cpu >= m->cpu_at ? (double)(cpu - m->cpu_at) * 100.0 / (double)(now - m->resource_at) : 0;
    m->cpu_known = cpu != 0;
    m->rss_known = resident_bytes(&m->rss);
    m->resource_at = now;
    m->cpu_at = cpu;
}

static const char *resource_limit(WsMonitor *m) {
    if (m->max_profile < ws_profiler_memory_required()) return "PROFILE_MEMORY_LIMIT";
    if (m->max_rss && !m->rss_known) return "RSS_UNAVAILABLE";
    if (m->max_rss && m->rss > m->max_rss) return "RSS_LIMIT";
    if (m->max_cpu && m->cpu_known && m->cpu_percent > m->max_cpu) return "CPU_LIMIT";
    return NULL;
}

static void poll_client(WsMonitor *m, void *context, WsMonitorStart start, WsMonitorFinish finish,
                         WsMonitorControl control) {
    uint64_t now = monotonic_ns();
    resource_window(m, now);
    if (m->state == COLLECTING) {
        unsigned char byte;
        ssize_t peek = recv(m->client, &byte, 1, MSG_PEEK);
        if (peek == 0 || (peek < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
            finish_collection(m, context, finish, "CLIENT_DISCONNECTED", false); return;
        }
        const char *limit = resource_limit(m);
        if (limit || now >= m->deadline_ns) {
            finish_collection(m, context, finish, limit ? limit : "DURATION", true);
        } else return;
    }
    if (m->state == READING) {
        for (unsigned work = 0; work < 4 && m->header_read < 4; ++work) {
            ssize_t received = recv(m->client, m->header + m->header_read, 4 - m->header_read, 0);
            if (received > 0) m->header_read += (size_t)received;
            else if (!received || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
                disconnect_client(m); return;
            } else break;
        }
        if (m->header_read == 4 && !m->request_length) {
            uint32_t size; memcpy(&size, m->header, 4); m->request_length = ntohl(size);
            if (!m->request_length || m->request_length > REQUEST_LIMIT) { disconnect_client(m); return; }
        }
        if (m->request_length && m->request_read < m->request_length) {
            ssize_t received = recv(m->client, m->request + m->request_read,
                                    m->request_length - m->request_read, 0);
            if (received > 0) m->request_read += (size_t)received;
            else if (!received || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
                disconnect_client(m); return;
            }
        }
        if (m->request_length && m->request_read == m->request_length) {
            lua_settop(m->L, 0); lua_pushcfunction(m->L, decode_request); lua_pushlightuserdata(m->L, m);
            if (lua_pcall(m->L, 1, 1, 0) != LUA_OK) {
                char error[256]; snprintf(error, sizeof error, "%.240s", lua_tostring(m->L, -1));
                failure_response(m, "INVALID_REQUEST", error);
            } else if (m->control_request) {
                run_control(m, context, control);
            } else {
                m->rss_known = resident_bytes(&m->rss);
                m->state = GUARDING;
            }
        } else if (now >= m->request_deadline_ns) { disconnect_client(m); return; }
    }
    if (m->state == GUARDING) {
        if (m->owner->collector && m->owner->collector != m) {
            failure_response(m, "ADMIN_BUSY", "another profile collection is active");
        } else {
        const char *limit = resource_limit(m);
        if (limit) failure_response(m, limit, "collection refused by configured process/resource guard");
        else if (m->max_cpu && !m->cpu_known) {
            if (now >= m->request_deadline_ns) failure_response(m, "CPU_UNAVAILABLE", "process CPU clock unavailable");
            else return;
        }
        else {
            char error[256] = "PROFILE_START_FAILED";
            if (!start(context, m->mode, m->filter, error, sizeof error))
                failure_response(m, "PROFILE_START_FAILED", error);
            else {
                m->state = COLLECTING;
                m->owner->collector = m;
                m->started_ns = now;
                m->deadline_ns = now + m->duration_ms * UINT64_C(1000000);
                return;
            }
        }
        }
    }
    if (m->state == WRITING) {
        size_t remaining = m->response_size - m->response_sent;
        if (remaining > 65536) remaining = 65536;
        ssize_t sent = send_bytes(m->client, m->response + m->response_sent, remaining);
        if (sent > 0) m->response_sent += (size_t)sent;
        else if (!sent || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
            disconnect_client(m); return;
        }
        if (m->response_sent == m->response_size || now >= m->request_deadline_ns) disconnect_client(m);
    }
}

void ws_monitor_poll_control(WsMonitor *m, void *context, WsMonitorStart start, WsMonitorFinish finish,
                             WsMonitorControl control) {
    if (!m) return;
    uint64_t now = monotonic_ns();
    /* Accept and process bounded work per safety point. A fragmented short
     * request cannot monopolize the collector or the other command slots. */
    for (unsigned accepted = 0; accepted < CLIENT_LIMIT; ++accepted) {
        unsigned slot = 0;
        while (slot < CLIENT_LIMIT && m->clients[slot] && m->clients[slot]->client >= 0) ++slot;
        if (slot == CLIENT_LIMIT) break;
        int fd = accept(m->listener, NULL, NULL);
        if (fd < 0) break;
        socket_options(fd);
        if (fcntl(fd, F_SETFL, O_NONBLOCK)) { close(fd); continue; }
        if (!m->clients[slot]) {
            WsMonitor *child = calloc(1, sizeof *child);
            if (!child) { close(fd); continue; }
            child->owner = m;
            child->listener = child->client = -1;
            child->L = lua_newstate(monitor_allocate, child, 0);
            if (!child->L) { close(fd); free(child); continue; }
            child->resource_at = now;
            child->cpu_at = process_cpu_ns();
            m->clients[slot] = child;
        }
        WsMonitor *child = m->clients[slot];
        child->client = fd;
        child->state = READING;
        child->request_deadline_ns = now + UINT64_C(5000000000);
    }
    for (unsigned i = 0; i < CLIENT_LIMIT; ++i) {
        if (m->clients[i] && m->clients[i]->client >= 0)
            poll_client(m->clients[i], context, start, finish, control);
    }
}

void ws_monitor_poll(WsMonitor *m, void *context, WsMonitorStart start, WsMonitorFinish finish) {
    ws_monitor_poll_control(m, context, start, finish, NULL);
}

static bool integer_option(const char *text, uint64_t *value, uint64_t minimum, uint64_t maximum) {
    char *end; errno = 0;
    unsigned long long result = strtoull(text, &end, 10);
    if (errno || !text[0] || text[0] == '-' || *end || result < minimum || result > maximum) return false;
    *value = result; return true;
}

static bool wait_socket(int fd, short events, uint64_t deadline) {
    for (;;) {
        uint64_t now = monotonic_ns();
        if (now >= deadline) return false;
        int wait = (int)((deadline - now) / UINT64_C(1000000));
        if (wait > 1000) wait = 1000;
        if (wait < 1) wait = 1;
        struct pollfd descriptor = {.fd=fd, .events=events};
        int ready = poll(&descriptor, 1, wait);
        if (ready > 0) return !(descriptor.revents & (POLLERR | POLLNVAL)) &&
                              (descriptor.revents & (events | POLLHUP));
        if (ready < 0 && errno != EINTR) return false;
    }
}

static bool transfer(int fd, void *buffer, size_t size, bool sending, uint64_t deadline) {
    unsigned char *bytes = buffer;
    while (size) {
        ssize_t count = sending ? send_bytes(fd, bytes, size) : recv(fd, bytes, size, 0);
        if (count > 0) { bytes += count; size -= (size_t)count; }
        else if (!count) return false;
        else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) return false;
        else if (!wait_socket(fd, sending ? POLLOUT : POLLIN, deadline)) return false;
    }
    return true;
}

static int decode_cli_response(lua_State *L) {
    WsPayload *payload = lua_touserdata(L, 1);
    return ws_payload_decode(L, payload);
}

static void set_integer(lua_State *L, const char *key, uint64_t value) {
    lua_pushinteger(L, (lua_Integer)value); lua_setfield(L, -2, key);
}

int ws_monitor_main(int argc, char **argv) {
    const char *path = NULL, *mode = "lua-samples", *filter = "", *directory = NULL;
    uint64_t duration = 1000, slow_ms = 0, rss_mb = 0, profile_mb = 16;
    double max_cpu = 0;
    bool require_complete = false, explicit_profile = false;
    for (int i = 0; i < argc; ++i) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
            puts("Usage: ws monitor --socket PATH [--profile runtime|lua-samples|calls]\n"
                 "                  [--duration-ms 10..60000] [--profile-filter GLOB]\n"
                 "                  [--max-cpu-percent N] [--max-rss-mb N] [--max-profile-mb 1..16]\n"
                 "                  [--slow-ms 1..60000]\n"
                 "                  [--require-complete-profile] [--report-dir DIR]\n"
                 "Reports are disabled by default. CPU limit uses total process CPU, one core = 100%.");
            return 0;
        }
        if (!strcmp(arg, "--require-complete-profile")) { require_complete = true; continue; }
        if (i + 1 >= argc) { fprintf(stderr, "missing monitor option value: %s\n", arg); return 2; }
        const char *value = argv[++i];
        if (!strcmp(arg, "--socket")) path = value;
        else if (!strcmp(arg, "--profile")) { mode = value; explicit_profile = true; }
        else if (!strcmp(arg, "--profile-filter")) filter = value;
        else if (!strcmp(arg, "--report-dir")) directory = value;
        else if (!strcmp(arg, "--duration-ms")) { if (!integer_option(value, &duration, 10, 60000)) goto invalid; }
        else if (!strcmp(arg, "--slow-ms")) { if (!integer_option(value, &slow_ms, 1, 60000)) goto invalid; }
        else if (!strcmp(arg, "--max-rss-mb")) { if (!integer_option(value, &rss_mb, 0, 1048576)) goto invalid; }
        else if (!strcmp(arg, "--max-profile-mb")) { if (!integer_option(value, &profile_mb, 1, 16)) goto invalid; }
        else if (!strcmp(arg, "--max-cpu-percent")) {
            char *end; errno = 0; max_cpu = strtod(value, &end);
            if (errno || !value[0] || *end || !isfinite(max_cpu) || max_cpu < 0 || max_cpu > 100000) goto invalid;
        } else goto invalid;
        continue;
invalid:
        fprintf(stderr, "invalid monitor option: %s %s\n", arg, value); return 2;
    }
    if (slow_ms && !explicit_profile) mode = "calls";
    if (!path || !path[0] || strlen(path) >= sizeof(((struct sockaddr_un *)0)->sun_path) ||
        strlen(filter) >= 768 || (strcmp(mode, "runtime") && strcmp(mode, "lua-samples") && strcmp(mode, "calls"))) {
        fputs("invalid monitor socket/profile/filter; use ws monitor --help\n", stderr); return 2;
    }
    if (slow_ms && strcmp(mode, "calls")) { fputs("--slow-ms requires --profile calls\n", stderr); return 2; }
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { perror("monitor socket"); return 2; }
    socket_options(fd);
    (void)fcntl(fd, F_SETFL, O_NONBLOCK);
    struct sockaddr_un address = {.sun_family=AF_UNIX};
    snprintf(address.sun_path, sizeof address.sun_path, "%s", path);
    uint64_t deadline = monotonic_ns() + (duration + 15000) * UINT64_C(1000000);
    if (connect(fd, (struct sockaddr *)&address, sizeof address) && errno != EINPROGRESS) {
        perror("monitor connect"); close(fd); return 2;
    }
    if (!wait_socket(fd, POLLOUT, deadline)) { fputs("monitor connect timeout\n", stderr); close(fd); return 2; }
    int failure = 0; socklen_t failure_size = sizeof failure;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &failure, &failure_size) || failure) {
        if (failure) errno = failure;
        perror("monitor connect"); close(fd); return 2;
    }
    lua_State *L = luaL_newstate();
    if (!L) { close(fd); fputs("OUT_OF_MEMORY\n", stderr); return 2; }
    lua_newtable(L);
    lua_pushstring(L, mode); lua_setfield(L, -2, "mode");
    lua_pushstring(L, filter); lua_setfield(L, -2, "filter");
    set_integer(L, "duration_ms", duration);
    set_integer(L, "slow_ms", slow_ms);
    set_integer(L, "max_rss_mb", rss_mb);
    set_integer(L, "max_profile_mb", profile_mb);
    lua_pushnumber(L, max_cpu); lua_setfield(L, -2, "max_cpu_percent");
    WsPayload payload = {0}; char error[256];
    if (!ws_payload_encode(L, -1, 1, REQUEST_LIMIT, &payload, error, sizeof error)) {
        fprintf(stderr, "%s\n", error); lua_close(L); close(fd); return 2;
    }
    uint32_t length = htonl((uint32_t)payload.size);
    bool ok = transfer(fd, &length, 4, true, deadline) && transfer(fd, payload.data, payload.size, true, deadline);
    ws_payload_clear(&payload);
    if (ok) ok = transfer(fd, &length, 4, false, deadline);
    size_t response_size = ntohl(length);
    if (ok && response_size && response_size <= RESPONSE_LIMIT) {
        payload.data = malloc(response_size);
        payload.size = payload.capacity = response_size;
        payload.count = 1;
        ok = payload.data && transfer(fd, payload.data, response_size, false, deadline);
    } else ok = false;
    close(fd);
    if (!ok) { ws_payload_clear(&payload); lua_close(L); fputs("monitor protocol/transport timeout or failure\n", stderr); return 2; }
    lua_settop(L, 0); lua_pushcfunction(L, decode_cli_response); lua_pushlightuserdata(L, &payload);
    int status = lua_pcall(L, 1, 1, 0);
    ws_payload_clear(&payload);
    if (status != LUA_OK || !lua_istable(L, -1)) {
        fputs("monitor invalid response\n", stderr); lua_close(L); return 2;
    }
    lua_getfield(L, -1, "status");
    const char *response_status = lua_tostring(L, -1);
    bool rejected = !response_status || strcmp(response_status, "OK");
    lua_pop(L, 1);
    lua_getfield(L, -1, "stop_reason");
    const char *reason = lua_tostring(L, -1);
    char saved_reason[96]; snprintf(saved_reason, sizeof saved_reason, "%s", reason ? reason : "UNKNOWN");
    lua_pop(L, 1);
    if (rejected) {
        lua_getfield(L, -1, "error");
        fprintf(stderr, "monitor %s: %s\n", saved_reason, lua_tostring(L, -1) ? lua_tostring(L, -1) : "request rejected");
        lua_close(L);
        return !strcmp(saved_reason, "CPU_LIMIT") || !strcmp(saved_reason, "RSS_LIMIT") ||
               !strcmp(saved_reason, "PROFILE_MEMORY_LIMIT") ? 3 : 2;
    }
    lua_getfield(L, -1, "profile");
    if (!lua_istable(L, -1)) { fputs("monitor response missing profile\n", stderr); lua_close(L); return 2; }
    lua_getfield(L, -1, "status");
    const char *integrity = lua_tostring(L, -1);
    bool partial = !integrity || strcmp(integrity, "COMPLETE");
    printf("online profile: %s, mode=%s, stop=%s\n", partial ? "PARTIAL" : "COMPLETE", mode, saved_reason);
    lua_pop(L, 1);
    int profile = lua_gettop(L);
    uint64_t actual_duration_ns = integer_field(L, profile, "duration_ns");
    lua_getfield(L, profile, "slow_functions");
    if (lua_istable(L, -1)) {
        size_t count = lua_rawlen(L, -1);
        printf("slow functions >= %llu ms: %zu (complete and incomplete observed windows separated)\n", (unsigned long long)slow_ms, count);
        for (size_t i = 1; i <= count; ++i) {
            lua_rawgeti(L, -1, (lua_Integer)i);
            uint64_t complete = integer_field(L, -1, "max_complete_ns");
            uint64_t incomplete = integer_field(L, -1, "max_incomplete_ns");
            lua_getfield(L, -1, "name"); const char *name = lua_tostring(L, -1);
            printf("  %s: complete max %.3f ms, incomplete observed max %.3f ms\n", name ? name : "unknown", (double)complete / 1000000.0, (double)incomplete / 1000000.0);
            lua_pop(L, 2);
        }
    }
    lua_pop(L, 1);
    int code = require_complete && partial ? 3 : 0;
    if (directory) {
        lua_newtable(L); int summary = lua_gettop(L);
        set_integer(L, "schema_version", 1);
        lua_newtable(L); lua_newtable(L);
        lua_pushstring(L, "online-profile"); lua_setfield(L, -2, "id");
        lua_pushstring(L, "PASS"); lua_setfield(L, -2, "status");
        set_integer(L, "duration_ms", actual_duration_ns / UINT64_C(1000000));
        lua_pushvalue(L, profile); lua_setfield(L, -2, "profile");
        lua_rawseti(L, -2, 1); lua_setfield(L, summary, "results");
        if (!ws_report_write(L, summary, directory)) { fputs("monitor report write failed\n", stderr); code = 2; }
        else printf("report: %s/index.html\n", directory);
    }
    lua_close(L);
    return code;
}

typedef struct LogCliOptions {
    const char *socket, *command, *name, *module, *file, *level, *config_file;
    uint64_t duration_ms, id, line;
    bool has_name;
} LogCliOptions;

static int build_log_request(lua_State *L) {
    const LogCliOptions *options = lua_touserdata(L, 1);
    lua_createtable(L, 0, 8);
    lua_pushliteral(L, "log"); lua_setfield(L, -2, "action");
    const char *op = options->command;
    if (!strcmp(op, "config")) op = "get_config";
    else if (!strcmp(op, "file-status")) op = "file_status";
    else if (!strcmp(op, "mutes")) op = "list_mutes";
    else if (!strcmp(op, "level")) op = options->has_name ? "set_name_level" : "set_level";
    else if (!strcmp(op, "enable") || !strcmp(op, "disable")) op = options->has_name ? "set_name_enabled" : "set_enabled";
    lua_pushstring(L, op); lua_setfield(L, -2, "op");
    if (options->has_name) { lua_pushstring(L, options->name); lua_setfield(L, -2, "name"); }
    if (!strcmp(options->command, "enable") || !strcmp(options->command, "disable")) {
        lua_pushboolean(L, !strcmp(options->command, "enable")); lua_setfield(L, -2, "enabled");
    }
    if (!strcmp(options->command, "level")) {
        if (strcmp(options->level, "inherit")) lua_pushstring(L, options->level); else lua_pushnil(L);
        lua_setfield(L, -2, "level");
    }
    if (!strcmp(options->command, "unmute")) set_integer(L, "id", options->id);
    if (!strcmp(options->command, "mute")) {
        set_integer(L, "duration_ms", options->duration_ms);
        lua_createtable(L, 0, 5);
        if (options->has_name) { lua_pushstring(L, options->name); lua_setfield(L, -2, "name"); }
        if (options->module) { lua_pushstring(L, options->module); lua_setfield(L, -2, "module"); }
        if (options->file) { lua_pushstring(L, options->file); lua_setfield(L, -2, "file"); }
        if (options->level) { lua_pushstring(L, options->level); lua_setfield(L, -2, "level"); }
        if (options->line) set_integer(L, "line", options->line);
        lua_setfield(L, -2, "rule");
    }
    if (!strcmp(options->command, "configure")) {
        char absolute[PATH_MAX];
        if (!realpath(options->config_file, absolute)) return luaL_error(L, "LOG_CONFIG_FILE: %s", strerror(errno));
        ws_log_file_read(L, absolute);
        lua_setfield(L, -2, "config");
    }
    return 1;
}

static bool exchange_log_request(lua_State *L, const char *path, char *error, size_t capacity) {
    WsPayload payload = {0};
    if (!ws_payload_encode(L, -1, 1, REQUEST_LIMIT, &payload, error, capacity)) return false;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { error_text(error, capacity, "LOG_SOCKET"); ws_payload_clear(&payload); return false; }
    socket_options(fd);
    if (fcntl(fd, F_SETFL, O_NONBLOCK)) { error_text(error, capacity, "LOG_SOCKET"); close(fd); ws_payload_clear(&payload); return false; }
    struct sockaddr_un address = {.sun_family=AF_UNIX};
    snprintf(address.sun_path, sizeof address.sun_path, "%s", path);
    uint64_t deadline = monotonic_ns() + UINT64_C(10000000000);
    bool ok = !connect(fd, (struct sockaddr *)&address, sizeof address) || errno == EINPROGRESS;
    if (ok) ok = wait_socket(fd, POLLOUT, deadline);
    int failure = 0; socklen_t failure_size = sizeof failure;
    if (ok) ok = !getsockopt(fd, SOL_SOCKET, SO_ERROR, &failure, &failure_size) && !failure;
    if (!ok) {
        if (failure) errno = failure;
        error_text(error, capacity, "LOG_CONNECT"); close(fd); ws_payload_clear(&payload); return false;
    }
    uint32_t length = htonl((uint32_t)payload.size);
    ok = transfer(fd, &length, 4, true, deadline) && transfer(fd, payload.data, payload.size, true, deadline);
    ws_payload_clear(&payload);
    if (ok) ok = transfer(fd, &length, 4, false, deadline);
    size_t response_size = ntohl(length);
    if (ok && response_size && response_size <= RESPONSE_LIMIT) {
        payload.data = malloc(response_size);
        payload.size = payload.capacity = response_size;
        payload.count = 1;
        ok = payload.data && transfer(fd, payload.data, response_size, false, deadline);
    } else ok = false;
    close(fd);
    if (!ok) { ws_payload_clear(&payload); snprintf(error, capacity, "LOG_PROTOCOL: transport timeout or bounded response failure"); return false; }
    lua_settop(L, 0); lua_pushcfunction(L, decode_cli_response); lua_pushlightuserdata(L, &payload);
    int status = lua_pcall(L, 1, 1, 0);
    ws_payload_clear(&payload);
    if (status != LUA_OK || !lua_istable(L, -1)) {
        snprintf(error, capacity, "LOG_PROTOCOL: invalid response"); return false;
    }
    return true;
}

static void log_json_string(lua_State *L, int index) {
    size_t length; const unsigned char *s = (const unsigned char *)lua_tolstring(L, index, &length);
    fputc('"', stdout);
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = s[i];
        if (ch == '"' || ch == '\\') { fputc('\\', stdout); fputc(ch, stdout); }
        else if (ch < 32 || ch == 127) printf("\\u%04x", ch);
        else if (ch >= 128) {
            size_t n = ch >= 0xc2 && ch <= 0xdf ? 2 : ch >= 0xe0 && ch <= 0xef ? 3 : ch >= 0xf0 && ch <= 0xf4 ? 4 : 0;
            bool valid = n && n <= length - i;
            if (valid) for (size_t j = 1; j < n; ++j) if ((s[i + j] & 0xc0) != 0x80) valid = false;
            if (valid && ((ch == 0xe0 && s[i + 1] < 0xa0) || (ch == 0xed && s[i + 1] >= 0xa0) ||
                          (ch == 0xf0 && s[i + 1] < 0x90) || (ch == 0xf4 && s[i + 1] >= 0x90))) valid = false;
            if (valid) { fwrite(s + i, 1, n, stdout); i += n - 1; }
            else printf("\\u%04x", ch);
        } else fputc(ch, stdout);
    }
    fputc('"', stdout);
}

static bool log_json_value(lua_State *L, int index, unsigned depth) {
    if (depth > 32) return false;
    if (!lua_checkstack(L, 8)) return false;
    index = lua_absindex(L, index);
    switch (lua_type(L, index)) {
    case LUA_TNIL: fputs("null", stdout); break;
    case LUA_TBOOLEAN: fputs(lua_toboolean(L, index) ? "true" : "false", stdout); break;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index)) printf("%" LUA_INTEGER_FRMLEN "d", lua_tointeger(L, index));
        else { double n = (double)lua_tonumber(L, index); if (!isfinite(n)) return false; printf("%.17g", n); }
        break;
    case LUA_TSTRING: log_json_string(L, index); break;
    case LUA_TTABLE: {
        size_t length = lua_rawlen(L, index), count = 0;
        bool array = length > 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || (uint64_t)lua_tointeger(L, -2) > length) array = false;
            ++count; lua_pop(L, 1);
        }
        array = array && count == length;
        fputc(array ? '[' : '{', stdout);
        if (array) for (size_t i = 1; i <= length; ++i) {
            if (i > 1) fputc(',', stdout);
            lua_rawgeti(L, index, (lua_Integer)i);
            if (!log_json_value(L, -1, depth + 1)) { lua_pop(L, 1); return false; }
            lua_pop(L, 1);
        } else {
            bool comma = false;
            lua_pushnil(L);
            while (lua_next(L, index)) {
                if (lua_type(L, -2) != LUA_TSTRING) { lua_pop(L, 2); return false; }
                if (comma) fputc(',', stdout);
                log_json_string(L, -2); fputc(':', stdout);
                if (!log_json_value(L, -1, depth + 1)) { lua_pop(L, 2); return false; }
                comma = true; lua_pop(L, 1);
            }
        }
        fputc(array ? ']' : '}', stdout); break;
    }
    default: return false;
    }
    return !ferror(stdout);
}

static int print_log_response(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "ok"); bool ok = lua_isboolean(L, -1) && lua_toboolean(L, -1); lua_pop(L, 1);
    bool printed = log_json_value(L, 1, 0); fputc('\n', stdout);
    lua_pushboolean(L, ok && printed);
    return 1;
}

int ws_log_main(int argc, char **argv) {
    LogCliOptions options = {0};
    for (int i = 0; i < argc; ++i) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
            puts("Usage: ws log --socket PATH status|config|file-status|reset|reload|flush|mutes\n"
                 "       ws log --socket PATH enable|disable [--name NAME]\n"
                 "       ws log --socket PATH level debug|info|warn|error|inherit [--name NAME]\n"
                 "       ws log --socket PATH mute --duration-ms N [--name NAME] [--module INSTANCE]\n"
                 "              [--file RELATIVE_PATH] [--line N] [--level LEVEL]\n"
                 "       ws log --socket PATH unmute --id N\n"
                 "       ws log --socket PATH configure --file CONFIG.yaml|CONFIG.ini\n"
                 "Output is one JSON response. Empty --name selects the default log.\n"
                 "inherit is valid only for a named level. reset clears runtime overrides.");
            return 0;
        }
        if (arg[0] != '-') {
            if (options.command) goto invalid;
            options.command = arg;
            if (!strcmp(arg, "level")) {
                if (++i >= argc) goto invalid;
                options.level = argv[i];
            }
            continue;
        }
        if (++i >= argc) goto invalid;
        const char *value = argv[i];
        if (!strcmp(arg, "--socket")) options.socket = value;
        else if (!strcmp(arg, "--name")) { options.name = value; options.has_name = true; }
        else if (!strcmp(arg, "--module")) options.module = value;
        else if (!strcmp(arg, "--file")) options.file = value;
        else if (!strcmp(arg, "--level")) options.level = value;
        else if (!strcmp(arg, "--duration-ms")) { if (!integer_option(value, &options.duration_ms, 1, 86400000)) goto invalid; }
        else if (!strcmp(arg, "--line")) { if (!integer_option(value, &options.line, 1, INT_MAX)) goto invalid; }
        else if (!strcmp(arg, "--id")) { if (!integer_option(value, &options.id, 1, INT64_MAX)) goto invalid; }
        else goto invalid;
    }
    if (!options.socket || !options.command || !options.socket[0] || strlen(options.socket) >= sizeof(((struct sockaddr_un *)0)->sun_path)) goto invalid;
    bool mute = !strcmp(options.command, "mute"), level = !strcmp(options.command, "level");
    bool named = !strcmp(options.command, "enable") || !strcmp(options.command, "disable") || level;
    bool configure = !strcmp(options.command, "configure"), unmute = !strcmp(options.command, "unmute");
    if (!mute && !named && !configure && !unmute && strcmp(options.command, "status") && strcmp(options.command, "config") &&
        strcmp(options.command, "file-status") && strcmp(options.command, "reset") && strcmp(options.command, "reload") &&
        strcmp(options.command, "flush") && strcmp(options.command, "mutes")) goto invalid;
    if ((options.has_name && !mute && !named) || (options.module && !mute) || (options.line && !mute) ||
        (options.duration_ms && !mute) || (options.id && !unmute) || (options.file && !mute && !configure) ||
        (options.level && !mute && !level)) goto invalid;
    if ((mute && !options.duration_ms) || (unmute && !options.id) || (configure && !options.file)) goto invalid;
    if (level && !strcmp(options.level, "inherit") && !options.has_name) goto invalid;
    options.config_file = options.file;
    WsMonitor bounded = {0};
    lua_State *L = lua_newstate(monitor_allocate, &bounded, 0);
    if (!L) { fputs("OUT_OF_MEMORY\n", stderr); return 2; }
    lua_pushcfunction(L, build_log_request); lua_pushlightuserdata(L, &options);
    if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
        fprintf(stderr, "%s\n", lua_tostring(L, -1) ? lua_tostring(L, -1) : "LOG_REQUEST_FAILED"); lua_close(L); return 2;
    }
    char error[256];
    if (!exchange_log_request(L, options.socket, error, sizeof error)) {
        fprintf(stderr, "%s\n", error); lua_close(L); return 2;
    }
    lua_pushcfunction(L, print_log_response); lua_pushvalue(L, 1);
    int printed = lua_pcall(L, 1, 1, 0);
    bool ok = printed == LUA_OK && lua_toboolean(L, -1);
    if (printed != LUA_OK) fputs("LOG_RESPONSE: bounded JSON output failed\n", stderr);
    lua_close(L);
    return ok ? 0 : 2;
invalid:
    fputs("invalid ws log command/options; use ws log --help\n", stderr);
    return 2;
}
