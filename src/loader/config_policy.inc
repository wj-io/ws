/* The startup configuration keeps Lua's standard libraries, but its ordinary
 * file-loading entry points follow the production test-code policy too. This
 * is a filename/import policy, not a sandbox for trusted configuration code. */

static bool configuration_test_source_name(const char *path) {
    if (!path) return false;
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    size_t length = strlen(name);
    return (length >= 9 && !memcmp(name + length - 9, "_test.lua", 9)) ||
           (length >= 9 && !memcmp(name + length - 9, ".test.lua", 9)) ||
           (length >= 8 && !memcmp(name + length - 8, ".test.ws", 8)) ||
           (length >= 8 && !memcmp(name + length - 8, "_test.ws", 8));
}

static bool configuration_gen_source_path(const char *path) {
    if(!path)return false;size_t n=strlen(path);char actual[PATH_MAX];
    if((n>=7&&!strcmp(path+n-7,".gen.ws"))||(n>=8&&!strcmp(path+n-8,".gen.lua")))return true;
    if(!realpath(path,actual))return false;n=strlen(actual);
    return (n>=7&&!strcmp(actual+n-7,".gen.ws"))||(n>=8&&!strcmp(actual+n-8,".gen.lua"));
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
    if(configuration_gen_source_path(path))luaL_error(L,"GEN_SOURCE_FORBIDDEN: %s",path);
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
    luaL_checktype(L, 1, LUA_TSTRING);
    size_t size;
    const char *name = luaL_checklstring(L, 1, &size);
    if (size != strlen(name)) return luaL_error(L, "INVALID_IMPORT_NAME: embedded NUL");
    /* Reject before the standard require can return a cached/preloaded value. */
    if (!strcmp(name, "ws.test")) return luaL_error(L, "TEST_MODE_REQUIRED");
    size_t length=strlen(name);
    if(length>=5&&!strcmp(name+length-5,".test"))return luaL_error(L,"TEST_SOURCE_FORBIDDEN");
    if(length>=4&&!strcmp(name+length-4,".gen"))return luaL_error(L,"GEN_SOURCE_FORBIDDEN");
    if (ws_lualib_loader_require(L, name, (void *)(uintptr_t)WS_LUALIB_CONFIG))
        return 1;
    return configuration_delegate(L);
}

static int configuration_loadfile(lua_State *L) {
    int nargs = lua_gettop(L);
    const char *path = luaL_optstring(L, 1, NULL);
    if (configuration_test_source_path(path)) {
        /* loadfile reports loading failures as nil,error; dofile throws. */
        lua_pushnil(L);
        lua_pushfstring(L, "TEST_SOURCE_FORBIDDEN: %s", path);
        return 2;
    }
    if(configuration_gen_source_path(path)){lua_pushnil(L);lua_pushliteral(L,"GEN_SOURCE_FORBIDDEN");return 2;}
    size_t length = path ? strlen(path) : 0;
    if (length >= 3 && (!strcmp(path + length - 3, ".ws") || !strcmp(path + length - 3, ".wd"))) {
        const char *mode = luaL_optstring(L, 2, "bt");
        if (!strchr(mode, 't')) { lua_pushnil(L); lua_pushliteral(L, "WS configuration requires text mode"); return 2; }
        int status = ws_compiler_loadfile(L, path);
        if (status != LUA_OK) { lua_pushnil(L); lua_insert(L, -2); return 2; }
        if (nargs >= 3) { lua_pushvalue(L, 3); (void)lua_setupvalue(L, -2, 1); }
        return 1;
    }
    return configuration_delegate(L);
}

static int configuration_dofile(lua_State *L) {
    const char *path = luaL_optstring(L, 1, NULL);
    configuration_check_source_path(L, path);
    size_t length = path ? strlen(path) : 0;
    if (length >= 3 && (!strcmp(path + length - 3, ".ws") || !strcmp(path + length - 3, ".wd"))) {
        lua_settop(L, 1);
        if (ws_compiler_loadfile(L, path) != LUA_OK) return lua_error(L);
        lua_remove(L, 1);lua_callk(L, 0, LUA_MULTRET, 0, configuration_delegate_continue);
        return lua_gettop(L);
    }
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
    size_t length = strlen(filename);
    bool ws = length >= 3 && (!strcmp(filename + length - 3, ".ws") || !strcmp(filename + length - 3, ".wd"));
    if ((ws ? ws_compiler_loadfile(L, filename) : luaL_loadfilex(L, filename, "bt")) != LUA_OK)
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
