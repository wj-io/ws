/* Owner-thread diagnostic extension. No testing APIs or case state. */
static _Thread_local Runtime *observed_runtime;
static const char observed_coroutines_key;

static void runtime_diagnostic_enter(Runtime *rt, lua_State *co) {
    if (!rt->monitor && !rt->profiler && !rt->debugger && !rt->admin_running && !shutdown_hook_count(rt,co)) return;
    observed_runtime = rt;
    if (rt->diagnostic_depth < 128) rt->diagnostic_stack[rt->diagnostic_depth++] = co;
    if (rt->profiler) ws_profiler_resume(rt->profiler, co);
}

static void runtime_diagnostic_leave(Runtime *rt, lua_State *co, int status) {
    if (rt->profiler) ws_profiler_suspend(rt->profiler, co, status);
    if (rt->diagnostic_depth && rt->diagnostic_stack[rt->diagnostic_depth - 1] == co)
        --rt->diagnostic_depth;
}

static const char *runtime_profile_source(void *context, const char *tag, int *line, int *last_line) {
    WsLoader *loader = ((Module *)context)->loader;
    *line = ws_loader_display_line(loader, tag, *line);
    *last_line = ws_loader_display_line(loader, tag, *last_line);
    return ws_loader_display_relative(loader, tag);
}

static void runtime_diagnostic_hook(lua_State *L, lua_Debug *event) {
    Runtime *rt = observed_runtime;
    if (!rt) return;
    if (shutdown_hook(rt,L,event)) return;
    if (admin_hook(rt, L, event)) return;
    if (!rt->monitor && !rt->profiler && !rt->debugger && !rt->admin_running && !shutdown_hook_count(rt,L)) {
        lua_sethook(L, NULL, 0, 0);
        return;
    }
    if (rt->profiler) ws_profiler_hook(rt->profiler, L, event);
    /* The collector's hook has returned before polling can retire it. */
    if (rt->monitor || (rt->web_profile && event->event == LUA_HOOKCOUNT)) runtime_monitor_poll(rt);
    if (rt->debugger) runtime_debug_hook(rt, L, event);
}

static void runtime_set_diagnostic_hook(Runtime *rt, lua_State *co) {
    int mask = rt->profiler ? ws_profiler_hook_mask(rt->profiler) : 0;
    int count = rt->profiler ? ws_profiler_hook_count(rt->profiler) : 0;
    int admin_count = admin_hook_count(rt, co);
    int shutdown_count=shutdown_hook_count(rt,co);
    if (shutdown_count) { mask|=LUA_MASKCOUNT;if(!count||count>shutdown_count)count=shutdown_count; }
    if (admin_count) {
        mask |= LUA_MASKCOUNT;
        if (!count || count > admin_count) count = admin_count;
    }
    if (rt->debugger) {
        mask |= ws_debugger_hook_mask(rt->debugger);
        int debug_count = ws_debugger_hook_count(rt->debugger);
        if (debug_count && (!count || count > debug_count)) count = debug_count;
    }
    if (rt->monitor) {
        mask |= LUA_MASKCOUNT;
        if (!count || count > 100000) count = 100000;
    }
    lua_sethook(co, mask ? runtime_diagnostic_hook : NULL, mask, count);
}

static void runtime_observe_coroutine(Module *m, lua_State *caller, lua_State *co, uint64_t task_id) {
    Runtime *rt = m->rt;
    if (!rt->monitor && !rt->profiler && !rt->debugger && !admin_hook_count(rt, co) && !shutdown_hook_count(rt,co)) return;
    lua_rawgetp(caller, LUA_REGISTRYINDEX, &observed_coroutines_key);
    if (!lua_istable(caller, -1)) {
        lua_pop(caller, 1);
        lua_newtable(caller);
        lua_newtable(caller);
        lua_pushliteral(caller, "k"); lua_setfield(caller, -2, "__mode");
        lua_setmetatable(caller, -2);
        lua_pushvalue(caller, -1);
        lua_rawsetp(caller, LUA_REGISTRYINDEX, &observed_coroutines_key);
    }
    /* New coroutines have no errorJmp yet. Allocate registry values only
     * on the active caller's protected frame. pushthread/xmove do not allocate. */
    lua_pushthread(co);
    if (co != caller) lua_xmove(co, caller, 1);
    lua_pushinteger(caller, (lua_Integer)task_id);
    lua_rawset(caller, -3);
    lua_pop(caller, 1);
    if (rt->profiler)
        ws_profiler_register_coroutine(rt->profiler, co, m->L, m->name,
                                      m->incarnation, task_id, runtime_profile_source, m);
    if (rt->debugger) runtime_debug_observe_coroutine(m, co, task_id);
    runtime_set_diagnostic_hook(rt, co);
}

static void runtime_observe_vm_close(Module *m) {
    if (m->rt->profiler) ws_profiler_unregister_vm(m->rt->profiler, m->L);
    if (m->rt->debugger) runtime_debug_vm_close(m);
}

static void runtime_profile_all(Runtime *rt, bool registering) {
    /* Scheduler-owned tasks are enumerable without permanently tracking them.
     * This also reaches tasks created before the first explicit collection. */
    for (Task *task = rt->tasks; task; task = task->next) {
        if (!task->co || task->co_closed || task->state == T_DONE) continue;
        Module *m = task->module;
        if (registering && rt->profiler)
            ws_profiler_register_coroutine(rt->profiler, task->co, m->L, m->name,
                m->incarnation, task->id, runtime_profile_source, m);
        runtime_set_diagnostic_hook(rt, task->co);
    }
    for (Module *m = rt->modules; m; m = m->next) {
        if (!m->L) continue;
        lua_rawgetp(m->L, LUA_REGISTRYINDEX, &observed_coroutines_key);
        if (lua_istable(m->L, -1)) {
            lua_pushnil(m->L);
            while (lua_next(m->L, -2)) {
                lua_State *co = lua_tothread(m->L, -2);
                if (co) {
                    if (registering && rt->profiler)
                        ws_profiler_register_coroutine(rt->profiler, co, m->L, m->name,
                            m->incarnation, (uint64_t)lua_tointeger(m->L, -1), runtime_profile_source, m);
                    runtime_set_diagnostic_hook(rt, co);
                }
                lua_pop(m->L, 1);
            }
        }
        lua_pop(m->L, 1);
    }
}

static int runtime_profile_start(void *context, const char *mode, const char *filter,
                                 char *error, size_t error_capacity) {
    Runtime *rt = context;
    if (rt->shutting_down) { snprintf(error, error_capacity, "PROFILE_STOPPING"); return 0; }
    if (ws_debugger_connected(rt->debugger)) { snprintf(error, error_capacity, "DAP_ACTIVE"); return 0; }
    if (rt->profiler || (rt->web_profile && !rt->web_profile->reason[0] && !rt->web_profile->starting)) {
        snprintf(error, error_capacity, "PROFILE_BUSY"); return 0;
    }
    rt->profiler = ws_profiler_create(mode, filter);
    if (!rt->profiler) { snprintf(error, error_capacity, "PROFILE_OUT_OF_MEMORY"); return 0; }
    if (rt->web_profile && rt->web_profile->starting)
        ws_profiler_select_instance(rt->profiler, rt->web_profile->target->name, rt->web_profile->incarnation);
    runtime_profile_all(rt, true);
    /* Reconstruct the actual nested coroutine chain, including a normal
     * coroutine currently executing below a managed task or bootstrap. */
    for (unsigned i = 0; i < rt->diagnostic_depth; ++i)
        ws_profiler_resume(rt->profiler, rt->diagnostic_stack[i]);
    return 1;
}

static int runtime_profile_serialize(lua_State *L) {
    ws_profiler_push_result(lua_touserdata(L, 1), L);
    return 1;
}

static int runtime_profile_finish(void *context, lua_State *L, const char *stop_reason) {
    Runtime *rt = context;
    WsProfiler *profiler = rt->profiler;
    rt->profiler = NULL;
    runtime_profile_all(rt, false);
    if (!strcmp(stop_reason, "RSS_LIMIT") || !strcmp(stop_reason, "PROFILE_MEMORY_LIMIT")) {
        /* Memory pressure takes priority over a large diagnostic snapshot.
         * Release native collector storage before allocating even the small
         * outcome table. The controller reports the deliberately lost data. */
        ws_profiler_destroy(profiler);
        lua_newtable(L);
        lua_pushliteral(L, "PARTIAL"); lua_setfield(L, -2, "status");
        lua_pushboolean(L, 1); lua_setfield(L, -2, "snapshot_omitted_for_memory");
        lua_pushstring(L, stop_reason); lua_setfield(L, -2, "stop_reason");
        lua_newtable(L); lua_insert(L, -2); lua_setfield(L, -2, "profile");
        return 1;
    }
    lua_pushcfunction(L, runtime_profile_serialize);
    lua_pushlightuserdata(L, profiler);
    int status = lua_pcall(L, 1, 1, 0);
    ws_profiler_destroy(profiler);
    if (status != LUA_OK) return lua_error(L);
    lua_pushstring(L, stop_reason); lua_setfield(L, -2, "stop_reason");
    lua_newtable(L);
    lua_insert(L, -2);
    lua_setfield(L, -2, "profile");
    return 1;
}

#include "web_profile.inc"

static void runtime_monitor_poll(Runtime *rt) {
    observed_runtime = rt;
    ws_log_tick(rt->logger, 0, 0);
    if (rt->web_profile) web_profile_poll(rt);
    if (rt->monitor) ws_monitor_poll(rt->monitor, rt, runtime_profile_start, runtime_profile_finish);
}

static int coroutine_observed_create(lua_State *L) {
    Module *m = lua_touserdata(L, lua_upvalueindex(2));
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, 1);
    lua_State *co = lua_tothread(L, -1);
    if (co) {
        if (m->rt->profiler) ws_profiler_unregister_coroutine(m->rt->profiler, co);
        runtime_observe_coroutine(m, L, co, 0);
    }
    return 1;
}
