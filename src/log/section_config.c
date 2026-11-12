#include "section_config.h"
#include "diagnostics/fault.h"
#include "lauxlib.h"
#include "lualib.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { CONTROL_LIMIT = 32 * 1024 * 1024 };
struct WsLogConfig {
    WsLogger *logger;
    WsConfRegistry *registry;
    char *directory;
    char error[1024];
    lua_Integer version;
    uint64_t reloads, failures;
    uint64_t error_at;
    int configured;
};
typedef struct LoadContext {
    WsLogConfig *config;
    size_t bytes;
    lua_Integer version;
    int configured;
} LoadContext;

static int record_attempt(WsLogConfig *config) {
    if (config->failures != UINT64_MAX) ++config->failures;
    struct timespec stamp;
    uint64_t now = clock_gettime(CLOCK_MONOTONIC, &stamp) == 0 ?
        (uint64_t)stamp.tv_sec * 1000u + (uint64_t)stamp.tv_nsec / 1000000u : 0;
    if (config->error_at && (!now || now < config->error_at)) return 0;
    config->error_at = now + 1000u;
    return 1;
}

static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    LoadContext *load = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); load->bytes -= old; return NULL; }
    if (size > old && size - old > CONTROL_LIMIT - load->bytes) return NULL;
    void *result = realloc(pointer, size);
    if (result) load->bytes = load->bytes - old + size;
    return result;
}

static int load_candidate(lua_State *L) {
    LoadContext *load = lua_touserdata(L, 1);
    WsLogConfig *config = load->config;
    luaL_openlibs(L);
    lua_newtable(L); int shared = lua_gettop(L);
    lua_newtable(L); int module = lua_gettop(L);
    ws_log_push_api(L, config->logger, NULL, NULL, NULL); int log = lua_gettop(L);
    ws_conf_push_registered_api(L, config->directory, NULL, NULL, config->registry,
                                shared, module, log);
    int conf = lua_gettop(L);
    lua_newtable(L); int candidate = lua_gettop(L);
    lua_getfield(L, conf, "load_section");
    lua_pushliteral(L, "log");
    lua_pushvalue(L, candidate);
    lua_call(L, 2, 3);
    if (!lua_toboolean(L, -3)) {
        const char *message = lua_tostring(L, -2);
        if (!message || strncmp(message, "CONF_SECTION_NOT_FOUND", 22)) {
            lua_pushvalue(L, -2); return lua_error(L);
        }
    } else {
        load->configured = 1;
        load->version = luaL_checkinteger(L, -1);
    }
    return ws_log_apply_config(L, config->logger, candidate, 1);
}

static int record_failure(lua_State *L) {
    WsLogConfig *config = lua_touserdata(L, 1);
    ws_log_push_api(L, config->logger, NULL, NULL, NULL);
    lua_getfield(L, -1, "error");
    lua_pushliteral(L, "ws.log");
    lua_pushliteral(L, "event"); lua_pushliteral(L, "configuration_failed");
    lua_pushliteral(L, "operation"); lua_pushliteral(L, "load_section");
    lua_pushliteral(L, "section"); lua_pushliteral(L, "log");
    lua_pushliteral(L, "summary"); lua_pushliteral(L, "log configuration was not applied");
    lua_pushliteral(L, "failures");
    lua_pushinteger(L, (lua_Integer)(config->failures > INT64_MAX ? INT64_MAX : config->failures));
    lua_call(L, 11, 2);
    if (lua_isnil(L, -2) && !lua_isnil(L, -1)) return luaL_error(L, "LOG_DIAGNOSTIC_FAILED");
    return 0;
}

int ws_log_config_reload(WsLogConfig *config, char *error, size_t capacity) {
    if (!config) {
        if (capacity) snprintf(error, capacity, "LOG_CONFIG_NOT_CONFIGURED");
        return 0;
    }
    LoadContext load = {.config=config};
    lua_State *L = lua_newstate(allocate, &load, 0);
    int ok = 0;
    if (!L) snprintf(config->error, sizeof config->error, "LOG_CONFIG_OUT_OF_MEMORY");
    else {
        const void *identity = lua_topointer(L, LUA_REGISTRYINDEX);
        lua_atpanic(L, ws_fault_lua_panic);
        lua_pushcfunction(L, load_candidate); lua_pushlightuserdata(L, &load);
        int status = lua_pcall(L, 1, 1, 0);
        if (status == LUA_OK) ok = 1;
        else {
            ws_fault_lua_error(L, config->error, sizeof config->error);
            if (record_attempt(config)) {
                lua_settop(L, 0);
                lua_pushcfunction(L, record_failure); lua_pushlightuserdata(L, config);
                if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
                    static const char fallback[] = "[ws.log] configuration_failed: diagnostic unavailable\n";
                    ws_fault_write(fallback, sizeof fallback - 1);
                }
            }
        }
        lua_close(L);
        ws_conf_registry_release_vm(config->registry, identity);
    }
    if (ok) {
        config->configured = load.configured;
        config->version = load.version;
        config->error[0] = 0;
        config->error_at = 0;
        if (config->reloads != UINT64_MAX) ++config->reloads;
    } else {
        if (!L && record_attempt(config)) {
            static const char fallback[] = "[ws.log] configuration_failed: control allocation failed\n";
            ws_fault_write(fallback, sizeof fallback - 1);
        }
        if (capacity) snprintf(error, capacity, "%s", config->error);
    }
    return ok;
}

WsLogConfig *ws_log_config_create(WsLogger *logger, WsConfRegistry *registry,
                                  const char *directory, char *error, size_t capacity) {
    WsLogConfig *config = calloc(1, sizeof *config);
    if (!config) { if (capacity) snprintf(error, capacity, "OUT_OF_MEMORY"); return NULL; }
    config->logger = logger; config->registry = registry;
    config->directory = strdup(directory);
    if (!config->directory || !ws_log_config_reload(config, error, capacity)) {
        if (!config->directory && capacity) snprintf(error, capacity, "OUT_OF_MEMORY");
        ws_log_config_destroy(config); return NULL;
    }
    return config;
}

void ws_log_config_destroy(WsLogConfig *config) {
    if (config) { free(config->directory); free(config); }
}

int ws_log_config_push_state(lua_State *L, const WsLogConfig *config) {
    lua_newtable(L);
    lua_pushliteral(L, "log"); lua_setfield(L, -2, "section");
    lua_pushboolean(L, config && config->configured); lua_setfield(L, -2, "configured");
    if (config) {
        lua_pushinteger(L, config->version); lua_setfield(L, -2, "global_snapshot_version");
        lua_pushinteger(L, (lua_Integer)(config->reloads > INT64_MAX ? INT64_MAX : config->reloads)); lua_setfield(L, -2, "reloads");
        lua_pushinteger(L, (lua_Integer)(config->failures > INT64_MAX ? INT64_MAX : config->failures)); lua_setfield(L, -2, "failures");
        if (*config->error) { lua_pushstring(L, config->error); lua_setfield(L, -2, "last_error"); }
    }
    return 1;
}
