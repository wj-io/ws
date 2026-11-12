/* Signal delivery only sets a flag. Everything below runs between scheduler
 * iterations, with no business VM executing and no borrowed business tables. */
typedef struct SignalDebugOperation {
    Runtime *rt;
    const SystemBuiltin *builtin;
    const char *phase;
    size_t bytes;
    uint64_t deadline, instructions;
    WsPayload arguments;
    bool lifecycle_logged;
} SignalDebugOperation;

typedef struct SignalDebugError {
    Runtime *rt;
    const char *phase, *code, *target;
    uint64_t incarnation;
} SignalDebugError;

static int signal_debug_log(lua_State *L) {
    SignalDebugError *error = lua_touserdata(L, 1);
    luaL_checkstack(L, 24, "signal debug log");
    ws_log_push_api(L, error->rt->logger, NULL, NULL, NULL);
    lua_getfield(L, -1, "error");
    lua_pushliteral(L, "ws.debug_signal");
    lua_pushliteral(L, "event"); lua_pushliteral(L, "operation_failed");
    lua_pushliteral(L, "operation"); lua_pushliteral(L, "debug.load");
    lua_pushliteral(L, "phase"); lua_pushstring(L, error->phase);
    lua_pushliteral(L, "code"); lua_pushstring(L, error->code);
    lua_pushliteral(L, "target"); lua_pushstring(L, error->target ? error->target : "<unselected>");
    lua_pushliteral(L, "request_id"); lua_pushinteger(L, (lua_Integer)(error->rt->signal_debug_requests > INT64_MAX ? INT64_MAX : error->rt->signal_debug_requests));
    lua_pushliteral(L, "failures"); lua_pushinteger(L, (lua_Integer)(error->rt->signal_debug_failures > INT64_MAX ? INT64_MAX : error->rt->signal_debug_failures));
    lua_pushliteral(L, "incarnation"); lua_pushinteger(L, (lua_Integer)error->incarnation);
    lua_call(L, 17, 2);
    if (lua_isnil(L, -2)) return luaL_error(L, "SIGNAL_LOG_FAILED");
    return 0;
}

static void signal_debug_error(Runtime *rt, const char *phase, const char *code,
                                const char *target, uint64_t incarnation) {
    if (rt->signal_debug_failures != UINT64_MAX) ++rt->signal_debug_failures;
    uint64_t now = clock_ms();
    if (rt->signal_debug_log_at && now < rt->signal_debug_log_at) return;
    rt->signal_debug_log_at = deadline_after(now, 1000);
    SignalDebugError error = {rt, phase, code, target, incarnation};
    lua_State *L = runtime_new_state(rt);
    bool ok = false;
    if (L) {
        lua_pushcfunction(L, signal_debug_log); lua_pushlightuserdata(L, &error);
        ok = lua_pcall(L, 1, 0, 0) == LUA_OK;
        lua_close(L);
    }
    if (!ok) {
        static const char fallback[] = "[ws.debug_signal] operation_failed: diagnostic unavailable\n";
        ws_fault_write(fallback, sizeof fallback - 1);
    }
}

static void *signal_debug_allocate(void *context, void *pointer, size_t old, size_t size) {
    SignalDebugOperation *operation = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); operation->bytes -= old; return NULL; }
    if (size > old && size - old > 32u * 1024u * 1024u - operation->bytes) return NULL;
    void *result = realloc(pointer, size);
    if (result) operation->bytes = operation->bytes - old + size;
    return result;
}

static void signal_debug_budget(lua_State *L, lua_Debug *event) {
    (void)event;
    SignalDebugOperation *operation = *(SignalDebugOperation **)lua_getextraspace(L);
    if (operation->instructions < 2000 || clock_ms() >= operation->deadline)
        luaL_error(L, "DEBUG_CONFIG_LIMIT");
    operation->instructions -= 2000;
}

static int signal_debug_validate(lua_State *L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushnil(L);
    while (lua_next(L, 1)) {
        if (lua_type(L, -2) != LUA_TSTRING || lua_rawlen(L, -2) != 6 || strcmp(lua_tostring(L, -2), "module"))
            return luaL_error(L, "DEBUG_CONFIG_SELECTOR");
        lua_pop(L, 1);
    }
    lua_getfield(L, 1, "module");
    const char *name = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : NULL;
    const SystemBuiltin *builtin = name && strlen(name) == lua_rawlen(L, -1) ? system_builtin(name) : NULL;
    if (!builtin || (builtin->role != SYSTEM_TELNET_DEBUG && builtin->role != SYSTEM_HTTP_DEBUG))
        return luaL_error(L, "DEBUG_CONFIG_MODULE");
    lua_pushboolean(L, 1);
    return 1;
}

static int signal_debug_activate(lua_State *L) {
    SignalDebugOperation *operation = lua_touserdata(L, 1);
    Runtime *rt = operation->rt;
    char path[PATH_MAX];
    if (snprintf(path, sizeof path, "%s/debug.conf", rt->run_directory) >= (int)sizeof path)
        return luaL_error(L, "DEBUG_CONFIG_PATH");
    struct stat info;
    int exists = stat(path, &info) == 0;
    if (!exists) {
        int failure = errno;
        if (failure != ENOENT || lstat(path, &info) == 0 || errno != ENOENT)
            return luaL_error(L, "DEBUG_CONFIG_IO");
    }
    operation->builtin = exists ? NULL : system_builtin("telnet_debug");
    if (exists) {
        if (!S_ISREG(info.st_mode)) return luaL_error(L, "DEBUG_CONFIG_TYPE");
        if (info.st_size < 0 || info.st_size > 65536) return luaL_error(L, "DEBUG_CONFIG_LIMIT");
        luaL_openlibs(L);
        lua_newtable(L); int shared = lua_gettop(L);
        lua_newtable(L); int module = lua_gettop(L);
        ws_log_push_api(L, rt->logger, NULL, NULL, NULL); int log = lua_gettop(L);
        ws_conf_push_registered_api(L, rt->run_directory, NULL, NULL, rt->configuration, shared, module, log);
        lua_getfield(L, -1, "open"); lua_pushstring(L, path);
        lua_newtable(L);
        lua_pushinteger(L, 65536); lua_setfield(L, -2, "max_bytes");
        lua_pushliteral(L, "debug"); lua_setfield(L, -2, "section");
        lua_newtable(L); lua_pushliteral(L, "telnet_debug"); lua_setfield(L, -2, "module"); lua_setfield(L, -2, "defaults");
        lua_pushcfunction(L, signal_debug_validate); lua_setfield(L, -2, "validate");
        lua_call(L, 2, 2);
        if (lua_isnil(L, -2)) { lua_pushvalue(L, -1); return lua_error(L); }
        lua_pop(L, 1);
        int file = lua_gettop(L);
        lua_getfield(L, file, "values"); lua_pushvalue(L, file); lua_call(L, 1, 1);
        lua_getfield(L, -1, "module");
        operation->builtin = system_builtin(lua_tostring(L, -1));
        lua_pop(L, 2);
        lua_getfield(L, file, "close"); lua_pushvalue(L, file); lua_call(L, 1, 2);
        if (lua_isnil(L, -2)) { lua_pushvalue(L, -1); return lua_error(L); }
    }
    /* Stop the config budget before entering the trusted module commit. */
    lua_sethook(L, NULL, 0, 0);
    operation->phase = "load";
    const SystemBuiltin *builtin = operation->builtin;
    Definition *definition = find_definition(rt, builtin->name);
    Module *existing = find_module(rt, builtin->name);
    if (definition && definition->system_role != builtin->role) return luaL_error(L, "MODULE_NAME_CONFLICT");
    if (existing && existing->def->system_role != builtin->role) return luaL_error(L,"MODULE_NAME_CONFLICT");
    if (existing) {
        if (existing->restart_pending || existing->state == M_READY || existing->state == M_STARTING || existing->state == M_LOADING)
            return 0;
        if (existing->closing || existing->state == M_QUIESCING) return luaL_error(L, "MODULE_BUSY");
        char error[2048];
        if (!restart_request(existing, false, error, sizeof error)) return luaL_error(L, "%s", error);
        existing->signal_debug_start = true;
        return 0;
    }
    char error[2048];
    lua_newtable(L);
    if (!ws_payload_encode(L, -1, 1, 65536, &operation->arguments, error, sizeof error))
        return luaL_error(L, "%s", error);
    if (!definition) definition = system_definition(rt, builtin, &operation->arguments, false, "shutdown", 5000, error, sizeof error);
    if (!definition) return luaL_error(L, "%s", error);
    Module *created = create_instance(rt, definition, 0, &operation->arguments, error, sizeof error);
    if (!created) {
        Module *failed = find_module(rt, builtin->name);
        operation->lifecycle_logged = failed && failed->def == definition && failed->state == M_FAILED;
        return luaL_error(L, "%s", error);
    }
    created->signal_debug_start = created->state != M_READY;
    return 0;
}

static const char *signal_debug_code(lua_State *L, int status) {
    if (status == LUA_ERRMEM) return "OUT_OF_MEMORY";
    const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
    static const char *const codes[] = {"DEBUG_CONFIG_SELECTOR", "DEBUG_CONFIG_MODULE", "DEBUG_CONFIG_PATH",
        "DEBUG_CONFIG_IO", "DEBUG_CONFIG_TYPE", "DEBUG_CONFIG_LIMIT", "CONF_LIMIT", "CONF_PARSE", "CONF_VALIDATE",
        "CONF_SOURCE_CHANGED", "CONF_IO", "SYSTEM_MODULE_NOT_BUILT", "MODULE_NAME_CONFLICT", "MODULE_BUSY",
        "RESTART_BUSY", "RESTART_PENDING", "OUT_OF_MEMORY", NULL};
    for (const char *const *code = codes; *code; ++code) if (strstr(message, *code)) return *code;
    return "DEBUG_MODULE_LOAD_FAILED";
}

static void signal_debug_poll(Runtime *rt) {
    if (rt->shutting_down || !rt->debug_signal) return;
    for (Module *module = rt->modules; module; module = module->next)
        if (module->state == M_READY ||
            ((module->state == M_CLOSED || (module->state == M_FAILED && !module->L)) && !module->restart_pending))
            module->signal_debug_start = false;
    if (!ws_debug_signal_take(rt->debug_signal)) return;
    if (rt->signal_debug_requests != UINT64_MAX) ++rt->signal_debug_requests;
    SignalDebugOperation operation = {.rt=rt, .phase="config", .instructions=20000000,
                                      .deadline=deadline_after(clock_ms(), 1000)};
    lua_State *L = lua_newstate(signal_debug_allocate, &operation, 0);
    if (!L) { signal_debug_error(rt, "config", "OUT_OF_MEMORY", NULL, 0); return; }
    const void *identity = lua_topointer(L, LUA_REGISTRYINDEX);
    *(SignalDebugOperation **)lua_getextraspace(L) = &operation;
    lua_atpanic(L, ws_fault_lua_panic);
    lua_sethook(L, signal_debug_budget, LUA_MASKCOUNT, 2000);
    lua_pushcfunction(L, signal_debug_activate); lua_pushlightuserdata(L, &operation);
    int status = lua_pcall(L, 1, 0, 0);
    lua_sethook(L, NULL, 0, 0);
    if (status != LUA_OK) {
        if (operation.lifecycle_logged) {
            if (rt->signal_debug_failures != UINT64_MAX) ++rt->signal_debug_failures;
        } else signal_debug_error(rt, operation.phase, signal_debug_code(L, status), operation.builtin ? operation.builtin->name : NULL, 0);
    }
    lua_close(L);
    ws_conf_registry_release_vm(rt->configuration, identity);
    ws_payload_clear(&operation.arguments);
}
