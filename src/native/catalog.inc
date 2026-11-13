/* Framework extension catalogs. Search roots are deployment configuration,
 * names never grant arbitrary filesystem or dynamic-loader access. */
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include <sys/stat.h>

static bool native_regular(const char *path) {
    struct stat status;
    return !stat(path, &status) && S_ISREG(status.st_mode);
}
static bool native_below(const char *root, const char *path) {
    size_t n = strlen(root);
    return n && !strncmp(root, path, n) && (root[n - 1] == '/' || path[n] == '/');
}
static void native_default_roots(lua_State *L, Runtime *rt) {
    char executable[PATH_MAX], resolved[PATH_MAX];
#ifdef __APPLE__
    uint32_t capacity = sizeof executable;
    if (_NSGetExecutablePath(executable, &capacity))
        luaL_error(L, "INVALID_CONFIG: executable path too long");
#else
    ssize_t size =
        readlink("/proc/self/exe", executable, sizeof executable - 1);
    if (size < 0 || (size_t)size >= sizeof executable - 1)
        luaL_error(L, "INVALID_CONFIG: executable path");
    executable[size] = 0;
#endif
    if (!realpath(executable, resolved))
        luaL_error(L, "INVALID_CONFIG: executable path");
    char *slash = strrchr(resolved, '/');
    if (!slash)
        luaL_error(L, "INVALID_CONFIG: executable directory");
    *slash = 0;
    if (snprintf(rt->module_c_root, sizeof rt->module_c_root, "%s/../modules/c",
                 resolved) >= (int)sizeof rt->module_c_root ||
        snprintf(rt->module_ws_root, sizeof rt->module_ws_root,
                 "%s/../modules/ws",
                 resolved) >= (int)sizeof rt->module_ws_root)
        luaL_error(L, "INVALID_CONFIG: module_paths too long");
    /* A deployment search override must never replace privileged shipped
     * code. Keep its executable-relative origin before applying overrides. */
    snprintf(rt->system_ws_root, sizeof rt->system_ws_root, "%s", rt->module_ws_root);
}
static void configure_module_paths(lua_State *L, Runtime *rt, int config) {
    native_default_roots(L, rt);
    lua_getfield(L, config, "module_paths");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        const char *keys[] = {"c", "ws"};
        char *outputs[] = {rt->module_c_root, rt->module_ws_root};
        for (int i = 0; i < 2; i++) {
            lua_getfield(L, -1, keys[i]);
            if (!lua_isnil(L, -1)) {
                size_t size;
                luaL_checktype(L, -1, LUA_TSTRING);
                const char *value = lua_tolstring(L, -1, &size);
                if (!size || memchr(value, 0, size))
                    luaL_error(L, "INVALID_CONFIG: module_paths.%s", keys[i]);
                int n = snprintf(outputs[i], PATH_MAX, "%s%s%s",
                                 value[0] == '/' ? "" : rt->config_directory,
                                 value[0] == '/' ? "" : "/", value);
                if (n < 0 || n >= PATH_MAX)
                    luaL_error(L, "INVALID_CONFIG: module_paths.%s too long",
                               keys[i]);
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
}
static void native_resolve_config_library(lua_State *L, Runtime *rt,
                                          Definition *d) {
    char path[PATH_MAX], resolved[PATH_MAX];
    const char *value = d->native_library;
    int n = snprintf(path, sizeof path, "%s%s%s",
                     value[0] == '/' ? "" : rt->config_directory,
                     value[0] == '/' ? "" : "/", value);
    if (!*value || n < 0 || n >= (int)sizeof path ||
        !realpath(path, resolved) || !native_regular(resolved))
        luaL_error(
            L, "INVALID_CONFIG: native_library must name a regular library");
    char *copy = strdup(resolved);
    if (!copy)
        luaL_error(L, "OUT_OF_MEMORY");
    free(d->native_library);
    d->native_library = copy;
}

typedef struct SystemBuiltin {
    const char *alias, *name, *directory;
    enum SystemRole role;
    bool multiple, native;
} SystemBuiltin;

static const SystemBuiltin system_builtins[] = {
    {"telnet_debug", "ws.telnet_debug", "telnet_debug", SYSTEM_TELNET_DEBUG, false, false},
    {"http_server", "ws.http_server", "http_server", SYSTEM_HTTP_SERVER, true, false},
    {"http_debug", "ws.http_debug", "http_debug", SYSTEM_HTTP_DEBUG, false, false},
    {"mysql", "ws.mysql", "mysql", SYSTEM_MYSQL, true, true},
    {"redis", "ws.redis", "redis", SYSTEM_REDIS, true, true}
};

static const SystemBuiltin *system_builtin(const char *name) {
    if (!name) return NULL;
    for (size_t i = 0; i < sizeof system_builtins / sizeof *system_builtins; ++i) {
        const SystemBuiltin *builtin = &system_builtins[i];
        if (!strcmp(name, builtin->name) || !strcmp(name, builtin->alias)) return builtin;
    }
    return NULL;
}

static void system_validate_startup(lua_State *L, Runtime *rt) {
    if (rt->options.startup_module_count > 128 ||
        (rt->options.startup_module_count && !rt->options.startup_modules))
        luaL_error(L, "INVALID_STARTUP_MODULES: expected at most 128 names");
    for (size_t i = 0; i < rt->options.startup_module_count; ++i) {
        const char *name = rt->options.startup_modules[i];
        if (!name || !system_builtin(name))
            luaL_error(L, "SYSTEM_MODULE_UNKNOWN: %s", name ? name : "(null)");
    }
}

/* No Lua allocation occurs while arguments are borrowed here. The definition
 * is linked only after every allocation succeeds, so its role cannot survive
 * a rejected or incomplete trusted-origin resolution. */
static Definition *system_definition(Runtime *rt, const SystemBuiltin *builtin,
                                     const WsPayload *arguments, bool restart, const char *shutdown_export, uint64_t shutdown_timeout,
                                     char *error, size_t error_cap) {
    Definition *existing = find_definition(rt, builtin->name);
    if (existing) {
        if (existing->system_role == builtin->role) return existing;
        copy_error(error, error_cap, "MODULE_NAME_CONFLICT");
        return NULL;
    }
    char root[PATH_MAX], folder[PATH_MAX], resolved[PATH_MAX], entry[PATH_MAX];
    int length;
    /* WS builtins are captured from the trusted deployment source; native
     * builtins come from the executable-relative C module catalog. */
    const char *catalog_root =
        builtin->native ? rt->module_c_root : rt->system_ws_root;
    if (!realpath(catalog_root, root) ||
        (length = snprintf(folder, sizeof folder, "%s/%s", root,
                           builtin->directory)) < 0 ||
        length >= (int)sizeof folder || !realpath(folder, resolved) ||
        !native_below(root, resolved)) {
        snprintf(error, error_cap, "SYSTEM_MODULE_NOT_BUILT: %s", builtin->name);
        return NULL;
    }
    struct stat status;
    if (builtin->native) {
#ifdef __APPLE__
        const char *suffix = "module.dylib";
#else
        const char *suffix = "module.so";
#endif
        if ((length = snprintf(entry, sizeof entry, "%s/%s", resolved, suffix)) <
                0 ||
            length >= (int)sizeof entry || !native_below(root, entry) ||
            !native_regular(entry)) {
            snprintf(error, error_cap, "SYSTEM_MODULE_NOT_BUILT: %s",
                     builtin->name);
            return NULL;
        }
    } else {
        if ((length = snprintf(folder, sizeof folder, "%s/current", resolved)) <
                0 ||
            length >= (int)sizeof folder || !realpath(folder, entry) ||
            !native_below(resolved, entry) ||
            stat(entry, &status) || !S_ISDIR(status.st_mode)) {
            snprintf(error, error_cap, "SYSTEM_MODULE_NOT_BUILT: %s",
                     builtin->name);
            return NULL;
        }
    }
    Definition *d = calloc(1, sizeof *d);
    if (d) {
        d->name = strdup(builtin->name);
        d->startup = strdup("init");
        d->dispatch = strdup("dispatch");
        d->shutdown = strdup(shutdown_export);
        if (builtin->native) {
            d->native_library = strdup(entry);
            /* Native actors only need a loader for builtins/diagnostics; root
             * it at the trusted library directory instead of the business
             * source root or the config directory. */
            d->source_root = strdup(resolved);
        } else {
            d->source_root = strdup(entry);
            d->source_locator = strdup(builtin->directory);
            d->source_boundary = strdup(rt->system_ws_root);
            d->entry = strdup("main.ws");
        }
    }
    bool valid = d && d->name && d->startup && d->dispatch && d->shutdown;
    if (valid && builtin->native)
        valid = d->native_library && (rt->source_root[0] || d->source_root);
    else if (valid)
        valid = d->source_root && d->source_locator && d->source_boundary &&
                d->entry;
    if (!valid || !payload_copy(&d->startup_args, arguments)) {
        if (d) {
            free(d->name); free(d->startup); free(d->dispatch); free(d->shutdown);
            free(d->native_library);
            free(d->source_root); free(d->entry); free(d->source_locator); free(d->source_boundary);
            ws_payload_clear(&d->startup_args);
            free(d);
        }
        copy_error(error, error_cap, "OUT_OF_MEMORY");
        return NULL;
    }
    d->extension = true;
    d->system_role = builtin->role;
    d->shutdown_timeout=shutdown_timeout;
    d->multiple = builtin->multiple;
    d->auto_restart = restart;
    d->mq_capacity = 128;
    d->mq_bytes = 1024 * 1024;
    d->max_active = 64;
    d->max_sessions = 128;
    d->max_payload = 65536;
    if (builtin->role == SYSTEM_HTTP_SERVER || builtin->role == SYSTEM_HTTP_DEBUG) {
        d->mq_bytes = 16 * 1024 * 1024;
        d->max_active = 128;
        d->max_payload = 2 * 1024 * 1024;
    } else if (builtin->role == SYSTEM_MYSQL || builtin->role == SYSTEM_REDIS) {
        /* Query/command results travel through the module MQ; the default
         * 64 KiB payload would reject normal result sets. */
        d->mq_bytes = 16 * 1024 * 1024;
        d->max_active = 128;
        d->max_payload = 8 * 1024 * 1024;
    }
    d->next_number = 1;
    d->restart_delay = 20;
    d->restart_max_delay = 1000;
    d->restart_limit = 5;
    d->next = rt->definitions;
    rt->definitions = d;
    return d;
}

static void system_prepare_startup(lua_State *L, Runtime *rt, int config) {
    for (size_t i = 0; i < rt->options.startup_module_count; ++i) {
        const SystemBuiltin *builtin = system_builtin(rt->options.startup_modules[i]);
        Definition *d = find_definition(rt, builtin->name);
        if (!d) {
            lua_newtable(L);
            WsPayload arguments = {0};
            char error[512];
            int encoded = ws_payload_encode(L, -1, 1, 65536, &arguments, error, sizeof error);
            lua_pop(L, 1);
            if (!encoded) luaL_error(L, "%s", error);
            d = system_definition(rt, builtin, &arguments, false, "shutdown", 5000, error, sizeof error);
            ws_payload_clear(&arguments);
            if (!d) luaL_error(L, "%s", error);
        }
        if (d->system_role != builtin->role) luaL_error(L, "MODULE_NAME_CONFLICT");
        d->startup_required = true;
    }
    /* Config start entries may name a system builtin directly. Materialize the
     * trusted definition here, before the generic start loop resolves names;
     * otherwise start would only accept explicitly declared definitions. */
    lua_getfield(L, config, "start");
    if (lua_istable(L, -1)) {
        lua_Integer count = (lua_Integer)lua_rawlen(L, -1);
        for (lua_Integer i = 1; i <= count; ++i) {
            lua_rawgeti(L, -1, i);
            if (lua_istable(L, -1)) {
                lua_getfield(L, -1, "name");
                const char *name = lua_type(L, -1) == LUA_TSTRING
                                       ? lua_tostring(L, -1)
                                       : NULL;
                const SystemBuiltin *builtin = system_builtin(name);
                if (builtin && !find_definition(rt, builtin->name)) {
                    lua_newtable(L);
                    WsPayload arguments = {0};
                    char error[512];
                    int encoded = ws_payload_encode(L, -1, 1, 65536,
                                                    &arguments, error,
                                                    sizeof error);
                    lua_pop(L, 1);
                    if (!encoded) luaL_error(L, "%s", error);
                    Definition *d = system_definition(
                        rt, builtin, &arguments, false, "shutdown", 5000,
                        error, sizeof error);
                    ws_payload_clear(&arguments);
                    if (!d) luaL_error(L, "%s", error);
                }
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
}

static void system_start_modules(lua_State *L, Runtime *rt) {
    for (size_t i = 0; i < rt->options.startup_module_count; ++i) {
        const SystemBuiltin *builtin = system_builtin(rt->options.startup_modules[i]);
        bool duplicate = false;
        for (size_t j = 0; j < i; ++j)
            if (system_builtin(rt->options.startup_modules[j]) == builtin) duplicate = true;
        if (duplicate) continue;
        Definition *d = find_definition(rt, builtin->name);
        char error[512];
        /* create_instance reuses the canonical singleton, including aliases
         * and repeated --mod flags, without scheduling another init. */
        if (!create_instance(rt, d, 0, &d->startup_args, error, sizeof error))
            luaL_error(L, "%s", error);
    }
}

static Task *native_startup_task(Runtime *rt, Module *module) {
    if (!module || module->state == M_READY || module->fatal)
        return NULL;
    for (Task *task = rt->tasks; task; task = task->next)
        if (task->module == module && task->kind == K_STARTUP &&
            task->state != T_DONE)
            return task;
    return NULL;
}
static bool native_load_cycle(Runtime *rt, Task *caller, Module *target) {
    size_t count = 0;
    for (Task *task = rt->tasks; task; task = task->next)
        ++count;
    Task *needed = native_startup_task(rt, target);
    for (size_t depth = 0; needed && depth <= count; ++depth) {
        if (needed == caller)
            return true;
        Task *next = NULL;
        if (needed->state == T_LOAD)
            next = native_startup_task(rt, needed->load_target);
        else if (needed->state == T_RPC && needed->waiting) {
            for (Task *server = rt->tasks; server; server = server->next)
                if (server->reply == needed->waiting &&
                    server->state != T_DONE) {
                    next = server;
                    break;
                }
        }
        needed = next;
    }
    return needed != NULL;
}
static int native_load_continue(lua_State *L, int status,
                                lua_KContext context) {
    (void)status;
    (void)context;
    Task *task = *(Task **)lua_getextraspace(L);
    Module *target = task->load_target;
    task->load_target = NULL;
    lua_settop(L, 0);
    if (task->load_error[0]) {
        if(target&&target->def->source_ws&&target->incarnation==task->load_incarnation&&
           !strcmp(task->load_error,"MODULE_START_FAILED")&&target->failure[0])
            return luaL_error(L,"MODULE_START_FAILED: %s",target->failure);
        return luaL_error(L, "%s", task->load_error);
    }
    if (!target || target->incarnation != task->load_incarnation ||
        target->state != M_READY || target->fatal)
        return luaL_error(L, "MODULE_START_FAILED");
    lua_pushstring(L, target->name);
    return 1;
}
static void native_load_option_unknown(lua_State *L, int options) {
    static const char *allowed[] = {"instance_mode", "id",         "args",
                                    "auto_restart",  "timeout_ms", "shutdown_export", "shutdown_timeout_ms", NULL};
    lua_pushnil(L);
    while (lua_next(L, options)) {
        if (lua_type(L, -2) != LUA_TSTRING)
            luaL_error(L, "INVALID_LOAD_OPTIONS");
        size_t length;
        const char *key = lua_tolstring(L, -2, &length);
        bool known = false;
        if (memchr(key, 0, length))
            luaL_error(L, "INVALID_LOAD_OPTIONS: NUL key");
        for (const char **p = allowed; *p; p++)
            known |= !strcmp(*p, key);
        if (!known)
            luaL_error(L, "INVALID_LOAD_OPTIONS: %s", key);
        lua_pop(L, 1);
    }
}
static int api_load_impl(lua_State *L) {
    Module *caller = api_module(L);
    test_wait_guard(L, caller);
    Task *task = api_task(L, caller);
    if (!lua_isyieldable(L))
        return luaL_error(L, "NOT_YIELDABLE: module.load");
    if (caller->state == M_QUIESCING || caller->fatal)
        return luaL_error(L, "MODULE_STOPPING");
    const char *requested = checked_name(L, 1);
    const SystemBuiltin *builtin = system_builtin(requested);
    const char *name = builtin ? builtin->name : requested;
    bool is_c = !strncmp(name, "c.", 2), is_ws = !strncmp(name, "ws.", 3);
    /* System native modules keep their canonical ws.* identity even though
     * their implementation is a C library. */
    bool is_native = is_c || (builtin && builtin->native);
    const char *base = name + (is_c ? 2 : is_ws ? 3 : 0);
    if ((!is_c && !is_ws) || !*base || *base == '.' ||
        !valid_definition_name(base))
        return luaL_error(L,
                          "INVALID_EXTENSION_NAME: expected c.NAME or ws.NAME");
    if (lua_isnoneornil(L, 2)) {
        lua_settop(L, 1);
        lua_newtable(L);
    }
    luaL_checktype(L, 2, LUA_TTABLE);
    if (lua_getmetatable(L, 2))
        return luaL_error(L, "INVALID_LOAD_OPTIONS: plain table required");
    native_load_option_unknown(L, 2);
    bool mode_given = false, multiple = false, restart_given = false,
         restart = false;
    lua_getfield(L, 2, "instance_mode");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TSTRING);
        size_t length;
        const char *mode = lua_tolstring(L, -1, &length);
        if (memchr(mode, 0, length))
            return luaL_error(L, "INVALID_LOAD_OPTIONS: instance_mode");
        mode_given = true;
        if (!strcmp(mode, "multiple"))
            multiple = true;
        else if (strcmp(mode, "singleton"))
            return luaL_error(L, "INVALID_LOAD_OPTIONS: instance_mode");
    }
    lua_pop(L, 1);
    lua_getfield(L, 2, "auto_restart");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TBOOLEAN);
        restart_given = true;
        restart = lua_toboolean(L, -1);
    }
    lua_pop(L, 1);
    lua_getfield(L, 2, "id");
    lua_Integer id = lua_isnil(L, -1) ? 0 : luaL_checkinteger(L, -1);
    if (!lua_isnil(L, -1) && id <= 0)
        return luaL_error(L, "INVALID_INSTANCE_NUMBER");
    lua_pop(L, 1);
    lua_getfield(L, 2, "timeout_ms");
    lua_Integer timeout = lua_isnil(L, -1)
                              ? (lua_Integer)caller->rt->default_timeout
                              : luaL_checkinteger(L, -1);
    if (timeout <= 0 || timeout > 3600000)
        return luaL_error(L, "INVALID_LOAD_OPTIONS: timeout_ms");
    lua_pop(L, 1);
    char shutdown_export[128]="shutdown";
    bool shutdown_name_given=false,shutdown_timeout_given=false;
    uint64_t shutdown_timeout=5000;
    lua_getfield(L,2,"shutdown_export");
    if (!lua_isnil(L,-1)) {
        size_t n;luaL_checktype(L,-1,LUA_TSTRING);const char *value=lua_tolstring(L,-1,&n);
        if (!n||n>=sizeof shutdown_export||memchr(value,0,n)) return luaL_error(L,"INVALID_LOAD_OPTIONS: shutdown_export");
        memcpy(shutdown_export,value,n+1);shutdown_name_given=true;
    }
    lua_pop(L,1);
    lua_getfield(L,2,"shutdown_timeout_ms");
    if (!lua_isnil(L,-1)) {
        lua_Integer n=luaL_checkinteger(L,-1);
        if (n<1||n>60000) return luaL_error(L,"INVALID_LOAD_OPTIONS: shutdown_timeout_ms");
        shutdown_timeout=(uint64_t)n;shutdown_timeout_given=true;
    }
    lua_pop(L,1);
    Definition *d = find_definition(caller->rt, name);
    if (builtin) {
        if (mode_given && multiple != builtin->multiple)
            return luaL_error(L, "SYSTEM_MODULE_MODE_CONFLICT");
        multiple = builtin->multiple;
    }
    if (d) {
        if (builtin && d->system_role != builtin->role)
            return luaL_error(L, "MODULE_NAME_CONFLICT");
        if (!!d->native_library != is_native)
            return luaL_error(L, "MODULE_NAME_CONFLICT");
        if (mode_given && multiple != d->multiple)
            return luaL_error(L, "MODULE_MODE_CONFLICT");
        multiple = d->multiple;
        if (restart_given && restart != d->auto_restart)
            return luaL_error(L, "MODULE_MODE_CONFLICT");
        if ((shutdown_name_given && strcmp(shutdown_export,d->shutdown?d->shutdown:"shutdown")) ||
            (shutdown_timeout_given && shutdown_timeout!=(d->shutdown_timeout?d->shutdown_timeout:5000)))
            return luaL_error(L,"MODULE_MODE_CONFLICT: shutdown options");
    }
    if (id && !multiple)
        return luaL_error(L, "SINGLETON_INSTANCE_NUMBER");
    if (restart && multiple)
        return luaL_error(
            L, "INVALID_LOAD_OPTIONS: auto_restart requires singleton");
    lua_getfield(L, 2, "args");
    WsPayload arguments = {0};
    char error[512] = {0};
    if (lua_isnil(L, -1) && d) {
        if (!payload_copy(&arguments, &d->startup_args))
            return luaL_error(L, "OUT_OF_MEMORY");
    } else {
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            lua_newtable(L);
        }
        luaL_checktype(L, -1, LUA_TTABLE);
        if (lua_getmetatable(L, -1))
            return luaL_error(
                L, "INVALID_LOAD_OPTIONS: args must be a plain table");
        if (!ws_payload_encode_ex(L, -1, 1, true, d ? d->max_payload : 65536,
                                  &arguments, error, sizeof error))
            return luaL_error(L, "%s", error);
    }
    lua_pop(L, 1);
    if (caller->state == M_QUIESCING || caller->fatal || caller->closing) {
        ws_payload_clear(&arguments);
        return luaL_error(L, "MODULE_STOPPING");
    }
    if (!d && builtin) {
        d = system_definition(caller->rt, builtin, &arguments, restart, shutdown_export, shutdown_timeout, error, sizeof error);
        if (!d) {
            ws_payload_clear(&arguments);
            return luaL_error(L, "%s", error);
        }
    }
    if (!d) {
        char root[PATH_MAX], folder[PATH_MAX], resolved[PATH_MAX],
            entry[PATH_MAX];
        const char *configured =
            is_c ? caller->rt->module_c_root : caller->rt->module_ws_root;
        if (!realpath(configured, root) ||
            snprintf(folder, sizeof folder, "%s/%s", root, base) >=
                (int)sizeof folder ||
            !realpath(folder, resolved) || !native_below(root, resolved)) {
            ws_payload_clear(&arguments);
            return luaL_error(L, "EXTENSION_NOT_FOUND: %s", name);
        }
        if (is_c) {
#ifdef __APPLE__
            const char *suffix = "module.dylib";
#else
            const char *suffix = "module.so";
#endif
            if (snprintf(folder, sizeof folder, "%s/%s", resolved, suffix) >=
                    (int)sizeof folder ||
                !realpath(folder, entry) || !native_below(root, entry) ||
                !native_regular(entry)) {
                ws_payload_clear(&arguments);
                return luaL_error(L, "EXTENSION_NOT_FOUND: %s", name);
            }
        } else {
            struct stat source_status;
            bool raw=snprintf(folder,sizeof folder,"%s/main.ws",resolved)<(int)sizeof folder && !lstat(folder,&source_status) && S_ISREG(source_status.st_mode);
            if(raw)snprintf(entry,sizeof entry,"%s",resolved);
            else if (snprintf(folder, sizeof folder, "%s/current", resolved) >=
                    (int)sizeof folder ||
                !realpath(folder, entry) || !native_below(root, entry)) {
                ws_payload_clear(&arguments);
                return luaL_error(L, "EXTENSION_NOT_BUILT: %s", name);
            }
        }
        d = calloc(1, sizeof *d);
        if (!d) {
            ws_payload_clear(&arguments);
            return luaL_error(L, "OUT_OF_MEMORY");
        }
        d->name = strdup(name);
        d->startup = strdup("init");
        d->dispatch = strdup("dispatch");
        d->shutdown = strdup(shutdown_export);
        d->shutdown_timeout=shutdown_timeout;
        if (is_c) {
            d->native_library = strdup(entry);
            /* Native actors only need a loader for builtins/diagnostics; root
             * it at the trusted library directory, never the caller's cwd. */
            d->source_root = strdup(resolved);
        } else {
            d->source_root = strdup(entry);
            d->source_locator = strdup(base);
            d->source_boundary = strdup(configured);
            d->entry = strdup("main.ws");
        }
        if (!d->name || !d->startup || !d->dispatch || !d->shutdown ||
            (is_c ? (!d->native_library || (!caller->rt->source_root[0] && !d->source_root)) :
                    (!d->source_root || !d->source_locator || !d->source_boundary || !d->entry)) ||
            !payload_copy(&d->startup_args, &arguments)) {
            free(d->name);
            free(d->startup);
            free(d->dispatch);
            free(d->shutdown);
            free(d->native_library);
            free(d->entry);
            free(d->source_root);
            free(d->source_locator);
            free(d->source_boundary);
            free(d);
            ws_payload_clear(&arguments);
            return luaL_error(L, "OUT_OF_MEMORY");
        }
        d->multiple = multiple;
        d->auto_restart = restart;
        d->extension = true;
        d->mq_capacity = 128;
        d->mq_bytes = 1024 * 1024;
        d->max_active = 64;
        d->max_sessions = 128;
        d->max_payload = 65536;
        d->next_number = 1;
        d->restart_delay = 20;
        d->restart_max_delay = 1000;
        d->restart_limit = 5;
        d->next = caller->rt->definitions;
        caller->rt->definitions = d;
    }
    Module *target = NULL;
    if (!multiple || id) {
        char exact[128];
        if (multiple)
            snprintf(exact, sizeof exact, "%s#%" PRIu64, name, (uint64_t)id);
        else
            snprintf(exact, sizeof exact, "%s", name);
        target = find_module(caller->rt, exact);
        if(target && (target->def!=d || (multiple && target->number!=(uint64_t)id))){
            ws_payload_clear(&arguments);
            return luaL_error(L,"INSTANCE_NAME_CONFLICT");
        }
        if (target &&
            (target->state == M_CLOSED || target->state == M_FAILED)) {
            ws_payload_clear(&arguments);
            return luaL_error(L, "INSTANCE_RESERVED: use module.restart");
        }
    }
    if (!target)
        target = create_instance(caller->rt, d, (uint64_t)id, &arguments, error,
                                 sizeof error);
    ws_payload_clear(&arguments);
    if (!target)
        return luaL_error(L, "%s", error[0] ? error : "MODULE_START_FAILED");
    if (target->state != M_READY && native_load_cycle(caller->rt, task, target))
        return luaL_error(L, "MODULE_DEPENDENCY_CYCLE");
    if (target->fatal || target->state == M_QUIESCING)
        return luaL_error(L, "MODULE_STOPPING");
    task->load_target = target;
    task->load_incarnation = target->incarnation;
    task->load_error[0] = 0;
    task->deadline =
        deadline_after(runtime_clock_ms(caller->rt), (uint64_t)timeout);
    if (target->state == M_READY)
        return native_load_continue(L, LUA_OK, 0);
    task->state = T_LOAD;
    lua_settop(L, 0);
    return lua_yieldk(L, 0, 0, native_load_continue);
}

/* Only stable error categories are logged: diagnostics may contain caller
 * option keys, source text or secrets. The original Lua error is preserved. */
static const char *load_error_code(lua_State *L, int status) {
    if (status == LUA_ERRMEM) return "OUT_OF_MEMORY";
    if (lua_type(L,-1) != LUA_TSTRING) return "MODULE_LOAD_FAILED";
    const char *error = lua_tostring(L,-1);
    static const char *codes[] = {
        "INVALID_EXTENSION_NAME", "INVALID_LOAD_OPTIONS", "INVALID_MODULE_NAME",
        "INVALID_INSTANCE_NUMBER", "SYSTEM_MODULE_MODE_CONFLICT", "MODULE_NAME_CONFLICT",
        "MODULE_MODE_CONFLICT", "SINGLETON_INSTANCE_NUMBER", "SYSTEM_MODULE_NOT_BUILT",
        "EXTENSION_NOT_FOUND", "EXTENSION_NOT_BUILT", "INSTANCE_RESERVED", "INSTANCE_NAME_CONFLICT",
        "MODULE_DEPENDENCY_CYCLE", "MODULE_START_FAILED", "MODULE_STOPPING",
        "PREPARE_EFFECT_FORBIDDEN", "NOT_YIELDABLE", "NO_MANAGED_TASK",
        "TEST_MICRO_ASYNC", "TEST_PREDICATE_YIELD", "OUT_OF_MEMORY", "TIMEOUT", NULL
    };
    for (const char **code=codes; *code; ++code)
        if (strstr(error,*code)) return *code;
    return "MODULE_LOAD_FAILED";
}

static int load_logged_result(lua_State *L, int status, lua_KContext context) {
    (void)context;
    if (status == LUA_OK || status == LUA_YIELD) return 1;
    Module *caller = lua_touserdata(L,lua_upvalueindex(1));
    if (caller) {
        const char *target = "<invalid>";
        if (lua_type(L,1) == LUA_TSTRING) {
            size_t length;
            const char *requested = lua_tolstring(L,1,&length);
            if (length && length <= 80 && !memchr(requested,0,length) && valid_definition_name(requested)) {
                const SystemBuiltin *builtin = system_builtin(requested);
                target = builtin ? builtin->name : requested;
            }
        }
        Task *task = *(Task **)lua_getextraspace(L);
        load_request_error(caller,target,load_error_code(L,status),
                           task && task->module == caller ? task->id : 0);
    }
    return lua_error(L);
}

static int api_load(lua_State *L) {
    /* Keep the two original arguments rooted across the yieldable protected
     * call. Its single result/error is the only value returned to business. */
    lua_settop(L,2);
    lua_pushvalue(L,lua_upvalueindex(2));
    lua_pushvalue(L,1); lua_pushvalue(L,2);
    int status = lua_pcallk(L,2,1,0,0,load_logged_result);
    return load_logged_result(L,status,0);
}
