/* The startup configuration keeps Lua's standard libraries, but its ordinary
 * file-loading entry points follow the production test-code policy too. This
 * is a filename/import policy, not a sandbox for trusted configuration code. */

static bool configuration_test_source_name(const char *path) {
    if (!path) return false;
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    static const char suffix[] = "_test.lua";
    size_t length = strlen(name), suffix_length = sizeof suffix - 1;
    return length >= suffix_length &&
           !memcmp(name + length - suffix_length, suffix, suffix_length);
}

static bool configuration_test_source_path(const char *path) {
    if (!path) return false;
    if (configuration_test_source_name(path)) return true;
    char canonical[PATH_MAX];
    return realpath(path, canonical) && configuration_test_source_name(canonical);
}

static void configuration_check_source_path(lua_State *L, const char *path) {
    if (configuration_test_source_path(path))
        luaL_error(L, "TEST_SOURCE_FORBIDDEN: %s", path);
}

static int configuration_delegate_continue(lua_State *L, int status,
                                           lua_KContext context) {
    (void)status;
    (void)context;
    return lua_gettop(L);
}

/* No policy values remain on the stack when delegating. Keep the original
 * function's result count (and dofile's ability to yield) intact. */
static int configuration_delegate(lua_State *L) {
    int nargs = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_callk(L, nargs, LUA_MULTRET, 0, configuration_delegate_continue);
    return lua_gettop(L);
}

static int configuration_require(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    /* Reject before the standard require can return a cached/preloaded value. */
    if (!strcmp(name, "ws.test")) return luaL_error(L, "TEST_MODE_REQUIRED");
    return configuration_delegate(L);
}

static int configuration_loadfile(lua_State *L) {
    const char *path = luaL_optstring(L, 1, NULL);
    if (configuration_test_source_path(path)) {
        /* loadfile reports loading failures as nil,error; dofile throws. */
        lua_pushnil(L);
        lua_pushfstring(L, "TEST_SOURCE_FORBIDDEN: %s", path);
        return 2;
    }
    return configuration_delegate(L);
}

static int configuration_dofile(lua_State *L) {
    configuration_check_source_path(L, luaL_optstring(L, 1, NULL));
    return configuration_delegate(L);
}

static int configuration_lua_searcher(lua_State *L) {
    const char *name = luaL_checkstring(L, 1);
    lua_settop(L, 1);
    /* Capture the original searchpath function and package table at install
     * time. Global loadfile is not involved in Lua's standard file searcher. */
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushvalue(L, 1);
    lua_getfield(L, lua_upvalueindex(2), "path");
    if (!lua_isstring(L, -1))
        return luaL_error(L, "'package.path' must be a string");
    lua_call(L, 2, 2);
    if (lua_isnil(L, -2)) return 1; /* searchpath's not-found message */
    lua_pop(L, 1); /* successful searchpath returns only the filename */
    const char *filename = lua_tostring(L, -1);
    configuration_check_source_path(L, filename);
    /* Load the selected file directly instead of searching package.path twice.
     * Match the standard Lua searcher's mode and loader-data return value. */
    if (luaL_loadfilex(L, filename, "bt") != LUA_OK)
        return luaL_error(L, "error loading module '%s' from file '%s':\n\t%s",
                          name, filename, lua_tostring(L, -1));
    lua_pushvalue(L, -2);
    return 2;
}

static void configuration_policy_install(lua_State *L) {
    int top = lua_gettop(L);
    static const struct {
        const char *name;
        lua_CFunction wrapper;
    } functions[] = {
        {"require", configuration_require},
        {"loadfile", configuration_loadfile},
        {"dofile", configuration_dofile},
    };
    for (size_t i = 0; i < sizeof functions / sizeof functions[0]; ++i) {
        lua_getglobal(L, functions[i].name);
        lua_pushcclosure(L, functions[i].wrapper, 1);
        lua_setglobal(L, functions[i].name);
    }
    lua_getglobal(L, "package");
    int package = lua_gettop(L);
    lua_getfield(L, package, "searchers");
    int searchers = lua_gettop(L);
    lua_getfield(L, package, "searchpath");
    lua_pushvalue(L, package);
    lua_pushcclosure(L, configuration_lua_searcher, 2);
    lua_rawseti(L, searchers, 2);
    lua_settop(L, top);
}
