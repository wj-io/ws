#include "conf/yaml.h"
#include "lauxlib.h"
#include <yaml.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define YAML_GUARD "ws.conf.yaml.parser"
#define CONF_YAML_MAX_BYTES (4u * 1024u * 1024u)
#define CONF_YAML_MAX_EVENTS 100000u
#define CONF_YAML_MAX_DEPTH 32u

typedef struct YamlGuard {
    yaml_parser_t parser;
    yaml_event_t event;
    bool initialized;
    bool active_event;
    size_t events;
    size_t nodes;
    size_t bytes;
} YamlGuard;

static int parser_close(lua_State *L) {
    YamlGuard *guard = lua_touserdata(L, 1);
    if (!guard) return 0;
    if (guard->active_event) {
        guard->active_event = false;
        yaml_event_delete(&guard->event);
    }
    if (guard->initialized) {
        guard->initialized = false;
        yaml_parser_delete(&guard->parser);
    }
    return 0;
}

static void parser_metatable(lua_State *L) {
    if (luaL_newmetatable(L, YAML_GUARD)) {
        lua_pushcfunction(L, parser_close); lua_setfield(L, -2, "__close");
        lua_pushcfunction(L, parser_close); lua_setfield(L, -2, "__gc");
        lua_pushliteral(L, "protected YAML parser"); lua_setfield(L, -2, "__metatable");
    }
}

static void error_at(lua_State *L, const YamlGuard *guard, const char *description) {
    luaL_error(L, "CONF_YAML: line %d, column %d: %s",
               (int)guard->event.start_mark.line + 1,
               (int)guard->event.start_mark.column + 1, description);
}

static void next_event(lua_State *L, YamlGuard *guard) {
    if (guard->active_event) {
        guard->active_event = false;
        yaml_event_delete(&guard->event);
    }
    if (++guard->events > CONF_YAML_MAX_EVENTS)
        luaL_error(L, "CONF_LIMIT: YAML exceeds 100000 parser events");
    memset(&guard->event, 0, sizeof guard->event);
    guard->active_event = true;
    if (!yaml_parser_parse(&guard->parser, &guard->event)) {
        const char *problem = guard->parser.problem ? guard->parser.problem : "parser allocation failed";
        luaL_error(L, "CONF_YAML: line %d, column %d: %s",
                   (int)guard->parser.problem_mark.line + 1,
                   (int)guard->parser.problem_mark.column + 1, problem);
    }
}

static void bytes_field(lua_State *L, YamlGuard *guard, int table, const char *field,
                         const yaml_char_t *bytes, size_t length) {
    if (!bytes) return;
    if (length > CONF_YAML_MAX_BYTES - guard->bytes)
        luaL_error(L, "CONF_LIMIT: YAML scalar and metadata bytes exceed 4 MiB");
    guard->bytes += length;
    lua_pushlstring(L, (const char *)bytes, length);
    lua_setfield(L, table, field);
}

static void string_field(lua_State *L, YamlGuard *guard, int table, const char *field,
                          const yaml_char_t *string) {
    if (string) bytes_field(L, guard, table, field, string, strlen((const char *)string));
}

static int new_node(lua_State *L, YamlGuard *guard, const char *kind) {
    if (++guard->nodes > CONF_YAML_MAX_EVENTS)
        luaL_error(L, "CONF_LIMIT: YAML exceeds 100000 syntax nodes");
    lua_createtable(L, 0, 7);
    int table = lua_gettop(L);
    lua_pushstring(L, kind); lua_setfield(L, table, "kind");
    lua_pushinteger(L, (lua_Integer)guard->event.start_mark.line + 1); lua_setfield(L, table, "line");
    lua_pushinteger(L, (lua_Integer)guard->event.start_mark.column + 1); lua_setfield(L, table, "column");
    return table;
}

/* Consumes the current value event and leaves the next event in guard.
 * Only the AST node is pushed; parser-owned strings are copied before advance.
 */
static void push_node(lua_State *L, YamlGuard *guard, unsigned depth) {
    if (!lua_checkstack(L, 12))
        luaL_error(L, "CONF_LIMIT: cannot reserve YAML conversion stack");
    yaml_event_type_t kind = guard->event.type;
    if (kind == YAML_SCALAR_EVENT) {
        int node = new_node(L, guard, "scalar");
        bytes_field(L, guard, node, "value", guard->event.data.scalar.value,
                    guard->event.data.scalar.length);
        lua_pushboolean(L, guard->event.data.scalar.style != YAML_PLAIN_SCALAR_STYLE);
        lua_setfield(L, node, "quoted");
        string_field(L, guard, node, "tag", guard->event.data.scalar.tag);
        string_field(L, guard, node, "anchor", guard->event.data.scalar.anchor);
        next_event(L, guard);
        return;
    }
    if (kind == YAML_ALIAS_EVENT) {
        int node = new_node(L, guard, "alias");
        string_field(L, guard, node, "name", guard->event.data.alias.anchor);
        next_event(L, guard);
        return;
    }
    if (kind != YAML_MAPPING_START_EVENT && kind != YAML_SEQUENCE_START_EVENT)
        error_at(L, guard, "expected a YAML value");
    if (depth >= CONF_YAML_MAX_DEPTH)
        luaL_error(L, "CONF_LIMIT: YAML containers exceed depth 32");
    bool mapping = kind == YAML_MAPPING_START_EVENT;
    int node = new_node(L, guard, mapping ? "map" : "seq");
    if (mapping) {
        string_field(L, guard, node, "anchor", guard->event.data.mapping_start.anchor);
        string_field(L, guard, node, "tag", guard->event.data.mapping_start.tag);
    } else {
        string_field(L, guard, node, "anchor", guard->event.data.sequence_start.anchor);
        string_field(L, guard, node, "tag", guard->event.data.sequence_start.tag);
    }
    lua_newtable(L);
    int items = lua_gettop(L);
    next_event(L, guard);
    yaml_event_type_t end = mapping ? YAML_MAPPING_END_EVENT : YAML_SEQUENCE_END_EVENT;
    lua_Integer index = 0;
    while (guard->event.type != end) {
        if (++index > (lua_Integer)CONF_YAML_MAX_EVENTS)
            luaL_error(L, "CONF_LIMIT: YAML collection has too many entries");
        if (mapping) {
            lua_createtable(L, 2, 0);
            int pair = lua_gettop(L);
            push_node(L, guard, depth + 1); lua_rawseti(L, pair, 1);
            push_node(L, guard, depth + 1); lua_rawseti(L, pair, 2);
        } else push_node(L, guard, depth + 1);
        lua_rawseti(L, items, index);
    }
    next_event(L, guard);
    lua_setfield(L, node, "items");
}

int ws_conf_parse_yaml(lua_State *L) {
    if (lua_type(L, 1) != LUA_TSTRING)
        return luaL_error(L, "CONF_ARGUMENT: YAML text must be a string");
    size_t length;
    const char *text = lua_tolstring(L, 1, &length);
    if (length > CONF_YAML_MAX_BYTES)
        return luaL_error(L, "CONF_LIMIT: YAML input exceeds 4 MiB");
    if (!lua_checkstack(L, 12))
        return luaL_error(L, "CONF_LIMIT: cannot reserve YAML parser stack");
    /* All native allocations are owned by a closeable userdata before the
     * parser is initialized or fed input. A Lua OOM cannot strand an event. */
    parser_metatable(L);
    int metatable = lua_gettop(L);
    YamlGuard *guard = lua_newuserdatauv(L, sizeof *guard, 0);
    memset(guard, 0, sizeof *guard);
    int guard_index = lua_gettop(L);
    lua_pushvalue(L, metatable);
    lua_setmetatable(L, guard_index);
    lua_remove(L, metatable);
    --guard_index;
    lua_toclose(L, guard_index);
    if (!yaml_parser_initialize(&guard->parser))
        return luaL_error(L, "CONF_YAML: parser allocation failed");
    guard->initialized = true;
    yaml_parser_set_input_string(&guard->parser, (const unsigned char *)text, length);
    next_event(L, guard);
    if (guard->event.type != YAML_STREAM_START_EVENT)
        error_at(L, guard, "missing YAML stream start");
    next_event(L, guard);
    if (guard->event.type == YAML_STREAM_END_EVENT) {
        int node = new_node(L, guard, "map");
        lua_newtable(L); lua_setfield(L, node, "items");
    } else {
        if (guard->event.type != YAML_DOCUMENT_START_EVENT)
            error_at(L, guard, "expected a YAML document");
        next_event(L, guard);
        push_node(L, guard, 0);
        if (guard->event.type != YAML_DOCUMENT_END_EVENT)
            error_at(L, guard, "expected YAML document end");
        next_event(L, guard);
        if (guard->event.type != YAML_STREAM_END_EVENT)
            error_at(L, guard, "configuration must contain exactly one YAML document");
    }
    lua_closeslot(L, guard_index);
    lua_remove(L, guard_index);
    return 1;
}
