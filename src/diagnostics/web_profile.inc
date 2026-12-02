/* Explicit Web collection, owner thread only. Idle runtimes allocate nothing
 * and install no hook. Completion is independent of any HTTP connection. */
enum { WEB_PROFILE_LUA_LIMIT = 4 * 1024 * 1024, WEB_PROFILE_RESULT_LIMIT = 1024 * 1024 };

static void *web_profile_allocate(void *context, void *pointer, size_t old, size_t size) {
    WebProfile *session = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); session->lua_bytes -= old; return NULL; }
    if (size > old && size - old > WEB_PROFILE_LUA_LIMIT - session->lua_bytes) return NULL;
    void *next = realloc(pointer, size);
    if (next) session->lua_bytes = session->lua_bytes - old + size;
    return next;
}

static void web_profile_clear(Runtime *rt) {
    WebProfile *session = rt->web_profile;
    if (!session) return;
    if (!session->reason[0] && rt->profiler) {
        WsProfiler *collector = rt->profiler;
        rt->profiler = NULL;
        runtime_profile_all(rt, false);
        ws_profiler_destroy(collector);
    }
    if (session->control) lua_close(session->control);
    ws_payload_clear(&session->result);
    free(session);
    rt->web_profile = NULL;
}

static int web_profile_finish_protected(lua_State *L) {
    Runtime *rt = lua_touserdata(L, 1);
    WebProfile *session = rt->web_profile;
    runtime_profile_finish(rt, L, session->reason);
    char error[128];
    if (!ws_payload_encode(L, -1, 1, WEB_PROFILE_RESULT_LIMIT, &session->result, error, sizeof error))
        return luaL_error(L, "PROFILE_RESULT_LIMIT");
    return 0;
}

static void web_profile_finish(Runtime *rt, const char *reason) {
    WebProfile *session = rt->web_profile;
    snprintf(session->reason, sizeof session->reason, "%s", reason);
    session->expires = deadline_after(runtime_clock_ms(rt), 60000);
    if (rt->profiler && !session->pending) {
        lua_pushcfunction(session->control, web_profile_finish_protected);
        lua_pushlightuserdata(session->control, rt);
        if (lua_pcall(session->control, 1, 0, 0) != LUA_OK) {
            /* finish detaches hooks and destroys the collector even on OOM. */
            snprintf(session->error, sizeof session->error, "PROFILE_RESULT_LIMIT");
            ws_payload_clear(&session->result);
            lifecycle_error(session->target,"profile.finish",session->error,session->incarnation,0);
        }
    }
    if (session->control) { lua_close(session->control); session->control = NULL; }
    session->pending = false;
}

static int web_profile_start_protected(lua_State *L) {
    Runtime *rt = lua_touserdata(L, 1);
    char error[64];
    if (!runtime_profile_start(rt, rt->web_profile->function_metrics ? "lua-samples-calls" : "lua-samples", "", error, sizeof error))
        return luaL_error(L, "%s", error);
    return 0;
}

static void web_profile_poll(Runtime *rt) {
    WebProfile *session = rt->web_profile;
    if (!session) return;
    if (session->reason[0]) {
        /* Reuse the scheduler clock: retained results must not add clock reads
         * or hooks to the non-collecting path. */
        if (rt->now >= session->expires) web_profile_clear(rt);
        return;
    }
    uint64_t now = clock_ms();
    Module *target = session->target;
    if (target->incarnation != session->incarnation || target->state != M_READY || target->closing) {
        web_profile_finish(rt, "TARGET_CHANGED");
        return;
    }
    if (session->pending) {
        /* Start at the scheduler boundary, outside all executing VM stacks. */
        if (rt->diagnostic_depth) return;
        session->starting = true;
        lua_pushcfunction(session->control, web_profile_start_protected);
        lua_pushlightuserdata(session->control, rt);
        int status = lua_pcall(session->control, 1, 0, 0);
        session->starting = false;
        session->pending = false;
        if (status != LUA_OK) {
            snprintf(session->error, sizeof session->error, "PROFILE_START_FAILED");
            lifecycle_error(target,"profile.start",session->error,session->incarnation,0);
            web_profile_finish(rt, "START_FAILED");
            return;
        }
        session->started = now;
        session->deadline = deadline_after(now, session->duration);
    }
    if (now >= session->deadline) web_profile_finish(rt, "DURATION");
}
