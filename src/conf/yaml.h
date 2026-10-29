#ifndef WS_CONF_YAML_H
#define WS_CONF_YAML_H

#include "lua.h"

/* Private ws.conf bridge. Takes one YAML text string and pushes one
 * syntax AST; it does not resolve tags, expand aliases, execute code or mutate
 * business objects. Input/scalar bytes <=4 MiB, events <=100000, containers
 * <=32 levels. Raises CONF_ARGUMENT, CONF_LIMIT or CONF_YAML on failure.
 * Parser/event ownership is protected across Lua allocation failures. */
int ws_conf_parse_yaml(lua_State *L);

#endif
