/* WS's public C ABI is adapted here; no Lua ABI leaks into plugin headers. */
struct WsNativeCall {
    lua_State *L;
    Module *module;
};
typedef struct NativeFunction {
    Module *module;
    WsNativeHandler handler;
} NativeFunction;
struct NativeInvocation {
    Module *module;
    WsNativeContinuation continuation;
    WsNativeCancel cancel;
    uintptr_t context;
    bool settled;
    unsigned references;
    Task *task;
    NativeInvocation *previous, *next;
};
typedef struct NativeGuard {
    NativeInvocation *invocation;
} NativeGuard;
static const WsNativeHostV1 native_host;
#define NATIVE_INVOCATION_MT "ws.native.invocation"

static lua_State *native_stack(WsNativeCall *call) { return call->L; }
static void *native_instance(WsNativeCall *call) {
    return call->module->native_state;
}
static const WsNativeInstanceV1 *native_identity(WsNativeCall *call) {
    return &call->module->native_identity;
}
static int native_top(WsNativeCall *call) {
    return lua_gettop(native_stack(call));
}
static void native_set_top(WsNativeCall *call, int top) {
    lua_State *L = native_stack(call);
    if (top < 0 || top > lua_gettop(L))
        luaL_error(L, "NATIVE_STACK: set_top can only truncate");
    lua_settop(L, top);
}
static enum WsNativeValueKind native_kind(WsNativeCall *call, int index) {
    lua_State *L = native_stack(call);
    switch (lua_type(L, index)) {
    case LUA_TNONE:
    case LUA_TNIL:
        return WS_NATIVE_NIL;
    case LUA_TBOOLEAN:
        return WS_NATIVE_BOOLEAN;
    case LUA_TNUMBER:
        return lua_isinteger(L, index) ? WS_NATIVE_INTEGER : WS_NATIVE_NUMBER;
    case LUA_TSTRING:
        return WS_NATIVE_STRING;
    case LUA_TTABLE:
        return WS_NATIVE_TABLE;
    case LUA_TUSERDATA:
        return ws_bytebuf_test(L, index) ? WS_NATIVE_BYTEBUF : WS_NATIVE_OBJECT;
    default:
        return WS_NATIVE_OBJECT;
    }
}
static int64_t native_get_integer(WsNativeCall *call, int index) {
    lua_State *L = native_stack(call);
    if (!lua_isinteger(L, index))
        luaL_error(L, "NATIVE_TYPE: integer required");
    return (int64_t)lua_tointeger(L, index);
}
static double native_get_number(WsNativeCall *call, int index) {
    lua_State *L = native_stack(call);
    if (lua_type(L, index) != LUA_TNUMBER || !isfinite(lua_tonumber(L, index)))
        luaL_error(L, "NATIVE_TYPE: finite number required");
    return (double)lua_tonumber(L, index);
}
static int native_get_boolean(WsNativeCall *call, int index) {
    lua_State *L = native_stack(call);
    luaL_checktype(L, index, LUA_TBOOLEAN);
    return lua_toboolean(L, index);
}
static const char *native_get_string(WsNativeCall *call, int index,
                                     size_t *length) {
    lua_State *L = native_stack(call);
    luaL_checktype(L, index, LUA_TSTRING);
    return lua_tolstring(L, index, length);
}
static void native_room(lua_State *L) {
    if (!lua_checkstack(L, 4))
        luaL_error(L, "OUT_OF_MEMORY: native stack");
}
static void native_push_nil(WsNativeCall *c) {
    native_room(c->L);
    lua_pushnil(c->L);
}
static void native_push_integer(WsNativeCall *c, int64_t n) {
    native_room(c->L);
    lua_pushinteger(c->L, (lua_Integer)n);
}
static void native_push_number(WsNativeCall *c, double n) {
    if (!isfinite(n))
        luaL_error(c->L, "NATIVE_TYPE: finite number required");
    native_room(c->L);
    lua_pushnumber(c->L, (lua_Number)n);
}
static void native_push_boolean(WsNativeCall *c, int n) {
    native_room(c->L);
    lua_pushboolean(c->L, n);
}
static void native_push_string(WsNativeCall *c, const char *s, size_t n) {
    if (!s && n)
        luaL_error(c->L, "NATIVE_ARGUMENT: null byte sequence");
    native_room(c->L);
    lua_pushlstring(c->L, s ? s : "", n);
}
static void native_push_value(WsNativeCall *c, int index) {
    int absolute = lua_absindex(c->L, index);
    if (absolute < 1 || absolute > lua_gettop(c->L))
        luaL_error(c->L, "NATIVE_STACK: invalid index");
    native_room(c->L);
    lua_pushvalue(c->L, absolute);
}
static void native_new_table(WsNativeCall *c) {
    native_room(c->L);
    lua_newtable(c->L);
}
static void native_get_field(WsNativeCall *c, int index, const char *key) {
    lua_State *L = c->L;
    int absolute = lua_absindex(L, index);
    luaL_checktype(L, absolute, LUA_TTABLE);
    if (!key || strlen(key) > 255)
        luaL_error(L, "NATIVE_ARGUMENT: field key");
    native_room(L);
    lua_pushstring(L, key);
    lua_rawget(L, absolute);
}
static void native_set_field(WsNativeCall *c, int index, const char *key) {
    lua_State *L = c->L;
    int absolute = lua_absindex(L, index);
    luaL_checktype(L, absolute, LUA_TTABLE);
    if (!key || strlen(key) > 255 || absolute >= lua_gettop(L))
        luaL_error(L, "NATIVE_ARGUMENT: field/value");
    native_room(L);
    lua_pushstring(L, key);
    lua_insert(L, -2);
    lua_rawset(L, absolute);
}
static void native_get_index(WsNativeCall *c, int index, int64_t key) {
    lua_State *L = c->L;
    int absolute = lua_absindex(L, index);
    luaL_checktype(L, absolute, LUA_TTABLE);
    native_room(L);
    lua_rawgeti(L, absolute, (lua_Integer)key);
}
static void native_set_index(WsNativeCall *c, int index, int64_t key) {
    lua_State *L = c->L;
    int absolute = lua_absindex(L, index);
    luaL_checktype(L, absolute, LUA_TTABLE);
    if (absolute >= lua_gettop(L))
        luaL_error(L, "NATIVE_STACK: missing value");
    lua_rawseti(L, absolute, (lua_Integer)key);
}
static size_t native_length(WsNativeCall *c, int index) {
    lua_State *L = c->L;
    int type = lua_type(L, index);
    if (type != LUA_TTABLE && type != LUA_TSTRING)
        luaL_error(L, "NATIVE_TYPE: table/string required");
    return lua_rawlen(L, index);
}
static int native_ref(WsNativeCall *c, int index) {
    native_push_value(c, index);
    return luaL_ref(c->L, LUA_REGISTRYINDEX);
}
static void native_push_ref(WsNativeCall *c, int reference) {
    native_room(c->L);
    lua_rawgeti(c->L, LUA_REGISTRYINDEX, reference);
}
static void native_unref(WsNativeCall *c, int reference) {
    luaL_unref(c->L, LUA_REGISTRYINDEX, reference);
}
static int native_error(WsNativeCall *c, const char *message) {
    return luaL_error(c->L, "%s", message ? message : "NATIVE_ERROR");
}

static int native_callback(lua_State *L) {
    NativeFunction *function = lua_touserdata(L, lua_upvalueindex(1));
    Module *module = function->module;
    if (module->loading || module->closing || module->fatal ||
        module->state == M_QUIESCING || module->rt->shutting_down)
        return luaL_error(L, "MODULE_STOPPING");
    WsNativeCall call = {L, function->module};
    int count = function->handler(&native_host, &call);
    if (count < 0 || count > lua_gettop(L))
        return luaL_error(L, "NATIVE_STACK: invalid result count");
    return count;
}
static void native_push_function(WsNativeCall *c, WsNativeHandler handler) {
    if (!handler)
        luaL_error(c->L, "NATIVE_ARGUMENT: null function");
    native_room(c->L);
    NativeFunction *fn = lua_newuserdatauv(c->L, sizeof *fn, 0);
    fn->module = c->module;
    fn->handler = handler;
    lua_pushcclosure(c->L, native_callback, 1);
}
static void native_invocation_cancel(NativeInvocation *invocation) {
    if (!invocation->settled) {
        invocation->settled = true;
        if (invocation->cancel)
            invocation->cancel(invocation->module->native_state,
                               invocation->context);
    }
}
static void native_invocation_release(NativeInvocation *invocation) {
    if (!--invocation->references) {
        if (invocation->previous)
            invocation->previous->next = invocation->next;
        else
            invocation->module->native_invocations = invocation->next;
        if (invocation->next)
            invocation->next->previous = invocation->previous;
        free(invocation);
    }
}
static void native_task_cleanup(Task *task) {
    for (NativeInvocation *invocation = task->module->native_invocations;
         invocation; invocation = invocation->next)
        if (invocation->task == task) {
            native_invocation_cancel(invocation);
            invocation->task = NULL;
        }
}
/* A permanent OOM may prevent Lua from even entering __gc. After lua_close,
 * no userdata or continuation survives; reclaim these residual C references
 * before destroying the module's native state. No Lua allocation is needed. */
static void native_drain_invocations(Module *module) {
    NativeInvocation *invocation = module->native_invocations;
    module->native_invocations = NULL;
    while (invocation) {
        NativeInvocation *next = invocation->next;
        native_invocation_cancel(invocation);
        free(invocation);
        invocation = next;
    }
}
static int native_invocation_gc(lua_State *L) {
    NativeGuard *guard = lua_touserdata(L, 1);
    NativeInvocation *invocation = guard->invocation;
    guard->invocation = NULL;
    if (invocation) {
        native_invocation_cancel(invocation);
        native_invocation_release(invocation);
    }
    return 0;
}
static int native_create_guard(lua_State *L) {
    NativeInvocation *invocation = lua_touserdata(L, 1);
    if (luaL_newmetatable(L, NATIVE_INVOCATION_MT)) {
        lua_pushcfunction(L, native_invocation_gc);
        lua_setfield(L, -2, "__gc");
    }
    lua_pop(L, 1);
    NativeGuard *guard = lua_newuserdatauv(L, sizeof *guard, 0);
    guard->invocation = NULL;
    luaL_setmetatable(L, NATIVE_INVOCATION_MT);
    ++invocation->references;
    guard->invocation = invocation;
    return 1;
}
static int native_invoke_continue(lua_State *L, int status,
                                  lua_KContext context) {
    NativeInvocation *guard = (NativeInvocation *)(uintptr_t)context;
    WsNativeContinuation k = guard->continuation;
    Module *module = guard->module;
    uintptr_t cookie = guard->context;
    guard->settled = true;
    lua_remove(L,
               1); /* private cancellation guard, never a plugin stack value */
    if (!k) {
        if (status != LUA_OK && status != LUA_YIELD)
            return lua_error(L);
        return lua_gettop(L);
    }
    WsNativeCall call = {L, module};
    int count = k(&native_host, &call,
                  (status == LUA_OK || status == LUA_YIELD) ? WS_NATIVE_OK
                                                            : WS_NATIVE_ERROR,
                  cookie);
    if (count < 0 || count > lua_gettop(L))
        return luaL_error(L, "NATIVE_STACK: invalid continuation result count");
    return count;
}
static int native_invoke_reject(WsNativeCall *call, WsNativeCancel cancel,
                                uintptr_t context, const char *error) {
    if (cancel)
        cancel(call->module->native_state, context);
    return luaL_error(call->L, "%s", error);
}
static int native_invoke_common(WsNativeCall *c, const char *api, int object,
                                const char *method, int nargs,
                                WsNativeContinuation k, WsNativeCancel cancel,
                                uintptr_t context) {
    lua_State *L = c->L;
    Module *m = c->module;
    Task *task = *(Task **)lua_getextraspace(L);
    if (!task || task->module != m || task->co != L || task->state != T_RUNNING)
        return native_invoke_reject(c, cancel, context,
                                    "NO_MANAGED_TASK: native invoke");
    if (!lua_isyieldable(L))
        return native_invoke_reject(c, cancel, context,
                                    "NOT_YIELDABLE: native invoke");
    if (m->loading || m->closing || m->fatal || m->state == M_QUIESCING ||
        m->rt->shutting_down)
        return native_invoke_reject(c, cancel, context, "MODULE_STOPPING");
    if (!method || !*method || strlen(method) > 127 || nargs < 0 ||
        nargs > 65535 || nargs > lua_gettop(L) || (!k && (cancel || context)))
        return native_invoke_reject(c, cancel, context,
                                    "NATIVE_ARGUMENT: invoke");
    char api_copy[128], method_copy[128];
    memcpy(method_copy, method, strlen(method) + 1);
    method = method_copy;
    if (!object) {
        if (!api || strlen(api) > 127)
            return native_invoke_reject(c, cancel, context,
                                        "NATIVE_ARGUMENT: API name");
        if (!strcmp(api, "ws.test"))
            return native_invoke_reject(c, cancel, context,
                                        "NATIVE_API_FORBIDDEN: ws.test");
        memcpy(api_copy, api, strlen(api) + 1);
        api = api_copy;
    }
    int top = lua_gettop(L), absolute = object ? lua_absindex(L, object) : 0;
    if (object && (absolute < 1 || absolute > top))
        return native_invoke_reject(c, cancel, context,
                                    "NATIVE_STACK: invalid receiver");
    /* Checkstack reports failure without raising. The separate protected guard
     * constructor ensures even its first Lua allocation cannot lose a C cookie.
     */
    if (!lua_checkstack(L, nargs + 12)) {
        if (cancel)
            cancel(m->native_state, context);
        return luaL_error(L, "OUT_OF_MEMORY: native invoke stack");
    }
    NativeInvocation *guard = calloc(1, sizeof *guard);
    if (!guard) {
        if (cancel)
            cancel(m->native_state, context);
        return luaL_error(L, "OUT_OF_MEMORY: native invocation");
    }
    *guard = (NativeInvocation){.module = m,
                                .continuation = k,
                                .cancel = cancel,
                                .context = context,
                                .references = 1,
                                .task = task};
    guard->next = m->native_invocations;
    if (guard->next)
        guard->next->previous = guard;
    m->native_invocations = guard;
    lua_pushcfunction(L, native_create_guard);
    lua_pushlightuserdata(L, guard);
    int guarded = lua_pcall(L, 1, 1, 0);
    if (guarded != LUA_OK) {
        native_invocation_cancel(guard);
        native_invocation_release(guard);
        return lua_error(L);
    }
    native_invocation_release(guard); /* the rooted userdata now owns it */
    /* Copy originals before resolving an API, which can allocate/run GC. */
    if (object)
        lua_pushvalue(L, absolute);
    for (int i = top - nargs + 1; i <= top; i++)
        lua_pushvalue(L, i);
    lua_rotate(L, 1, -top);
    lua_settop(L, nargs + 1 + (object ? 1 : 0));
    if (object) {
        lua_getfield(L, 2, method);
        if (!lua_isfunction(L, -1))
            return luaL_error(L, "NATIVE_METHOD_NOT_FOUND: %s", method);
        lua_insert(L, 2);
    } else {
        if (!api || strncmp(api, "ws.", 3) || !native_require(L, api, m))
            return luaL_error(L, "NATIVE_API_NOT_FOUND");
        lua_getfield(L, -1, method);
        lua_remove(L, -2);
        if (!lua_isfunction(L, -1))
            return luaL_error(L, "NATIVE_METHOD_NOT_FOUND: %s", method);
        lua_insert(L, 2);
    }
    if (m->closing || m->fatal || m->state == M_QUIESCING ||
        m->rt->shutting_down)
        return luaL_error(L, "MODULE_STOPPING");
    int result =
        lua_pcallk(L, nargs + (object ? 1 : 0), LUA_MULTRET, 0,
                   (lua_KContext)(uintptr_t)guard, native_invoke_continue);
    return native_invoke_continue(L, result, (lua_KContext)(uintptr_t)guard);
}
static int native_invoke(WsNativeCall *c, const char *api, const char *method,
                         int nargs, WsNativeContinuation k,
                         WsNativeCancel cancel, uintptr_t context) {
    return native_invoke_common(c, api, 0, method, nargs, k, cancel, context);
}
static int native_invoke_method(WsNativeCall *c, int object, const char *method,
                                int nargs, WsNativeContinuation k,
                                WsNativeCancel cancel, uintptr_t context) {
    return native_invoke_common(c, NULL, object, method, nargs, k, cancel,
                                context);
}
static const WsNativeHostV1 native_host = {
    .abi_version = WS_NATIVE_ABI_V1,
    .struct_size = sizeof(WsNativeHostV1),
    .instance = native_instance,
    .identity = native_identity,
    .top = native_top,
    .set_top = native_set_top,
    .kind = native_kind,
    .get_integer = native_get_integer,
    .get_number = native_get_number,
    .get_boolean = native_get_boolean,
    .get_string = native_get_string,
    .push_nil = native_push_nil,
    .push_integer = native_push_integer,
    .push_number = native_push_number,
    .push_boolean = native_push_boolean,
    .push_string = native_push_string,
    .push_value = native_push_value,
    .new_table = native_new_table,
    .get_field = native_get_field,
    .set_field = native_set_field,
    .get_index = native_get_index,
    .set_index = native_set_index,
    .length = native_length,
    .ref = native_ref,
    .push_ref = native_push_ref,
    .unref = native_unref,
    .push_function = native_push_function,
    .error = native_error,
    .invoke = native_invoke,
    .invoke_method = native_invoke_method};

static int native_return_continue(lua_State *L, int status,
                                  lua_KContext context) {
    (void)status;
    Module *m = lua_touserdata(L, lua_upvalueindex(1));
    const WsNativeMethodV1 *method =
        (const WsNativeMethodV1 *)(uintptr_t)context;
    char error[512];
    if (!ws_native_validate_values(m->def->native, method, L, 1, lua_gettop(L),
                                   1, error, sizeof error))
        return luaL_error(L, "NATIVE_RESULT: %s", error);
    return lua_gettop(L);
}
static int native_dispatch(lua_State *L) {
    Module *m = lua_touserdata(L, lua_upvalueindex(1));
    size_t length;
    luaL_checktype(L, 1, LUA_TSTRING);
    const char *operation = lua_tolstring(L, 1, &length);
    if (!length || length > 127 || memchr(operation, 0, length))
        return luaL_error(L, "NATIVE_METHOD_NOT_FOUND");
    if (!strcmp(operation, "__ws_native_contract")) {
        if (lua_gettop(L) != 1)
            return luaL_error(L,
                              "NATIVE_ARGUMENT: contract takes no parameters");
        lua_pushstring(L, ws_native_contract_id(m->def->native));
        return 1;
    }
    const WsNativeMethodV1 *method =
        ws_native_method_find(m->def->native, operation);
    if (!method)
        return luaL_error(L, "NATIVE_METHOD_NOT_FOUND: %s", operation);
    char error[512];
    int count = lua_gettop(L) - 1;
    if (!ws_native_validate_values(m->def->native, method, L, 2, count, 0,
                                   error, sizeof error))
        return luaL_error(L, "NATIVE_ARGUMENT: %s", error);
    lua_getfield(L, lua_upvalueindex(2), operation);
    lua_replace(L, 1);
    lua_callk(L, count, LUA_MULTRET, (lua_KContext)(uintptr_t)method,
              native_return_continue);
    return native_return_continue(L, LUA_OK, (lua_KContext)(uintptr_t)method);
}
static void native_bootstrap(lua_State *L, Module *m) {
    Definition *d = m->def;
    char error[512] = {0};
    if (!d->native) {
        d->native =
            ws_native_library_open(d->native_library, error, sizeof error);
        if (!d->native)
            luaL_error(L, "%s", error);
    }
    const WsNativeModuleV1 *descriptor =
        ws_native_library_descriptor(d->native);
    if (d->extension && strcmp(descriptor->name, d->name))
        luaL_error(L, "NATIVE_NAME_MISMATCH");
    m->native_created = true;
    if (descriptor->create &&
        !descriptor->create(&native_host, &m->native_identity, &m->native_state,
                            error, sizeof error)) {
        error[sizeof error - 1] = 0;
        luaL_error(L, "NATIVE_CREATE_FAILED: %s",
                   error[0] ? error : "create rejected");
    }
    WsNativeCall call = {L, m};
    lua_createtable(L, 0, (int)descriptor->method_count);
    int methods = lua_gettop(L);
    for (size_t i = 0; i < descriptor->method_count; i++) {
        native_push_function(&call, descriptor->methods[i].handler);
        lua_setfield(L, methods, descriptor->methods[i].name);
    }
    lua_createtable(L, 0, 2);
    if (descriptor->init) {
        native_push_function(&call, descriptor->init);
        lua_setfield(L, -2, d->startup);
    }
    lua_pushlightuserdata(L, m);
    lua_pushvalue(L, methods);
    lua_pushcclosure(L, native_dispatch, 2);
    lua_setfield(L, -2, d->dispatch);
    lua_remove(L, methods);
}
static void native_destroy_instance(Module *m) {
    native_drain_invocations(m);
    if (!m->native_created)
        return;
    m->native_created = false;
    const WsNativeModuleV1 *descriptor =
        ws_native_library_descriptor(m->def->native);
    void *state = m->native_state;
    m->native_state = NULL;
    if (descriptor->destroy)
        descriptor->destroy(&native_host, state);
}
