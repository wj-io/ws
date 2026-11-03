/* VM-local library example: standard Lua C bindings, statically linked in ws. */
#include <limits.h>
#include "lua.h"
#include "lauxlib.h"

static int add(lua_State *L) {
    lua_Integer left = luaL_checkinteger(L, 1);
    lua_Integer right = luaL_checkinteger(L, 2);
    /* Use the same modulo integer arithmetic as the Lua execution kernel. */
    lua_pushinteger(L, (lua_Integer)((lua_Unsigned)left + (lua_Unsigned)right));
    return 1;
}

static int next_value(lua_State *L) {
    lua_Integer value = lua_tointeger(L, lua_upvalueindex(1));
    if (value == LUA_MAXINTEGER) return luaL_error(L, "example counter exhausted");
    lua_pushinteger(L, value + 1);
    lua_copy(L, -1, lua_upvalueindex(1));
    return 1;
}

int luaopen_example_native(lua_State *L) {
    luaL_checkversion(L);
    lua_createtable(L, 0, 2);
    lua_pushcfunction(L, add);
    lua_setfield(L, -2, "add");
    lua_pushinteger(L, 0);
    lua_pushcclosure(L, next_value, 1);
    lua_setfield(L, -2, "next_value");
    return 1;
}
