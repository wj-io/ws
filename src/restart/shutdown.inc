/* Cooperative shutdown is an owner-thread managed task in the old VM.
 * It never starts from the middle of an API caller's lua_resume. */
static void shutdown_problem(Module *m, const char *error) {
    if (m->shutdown_error[0]) return;
    copy_error(m->shutdown_error,sizeof m->shutdown_error,error);
    lifecycle_error(m,"shutdown",m->shutdown_error,m->incarnation,0);
}

static void shutdown_request(Module *m, const char *reason) {
    if (!m->L) { m->shutdown_pending=false;m->shutdown_complete=true;m->state=m->fatal?M_FAILED:M_CLOSED;return; }
    if (m->shutdown_pending) {
        if (!m->shutdown_started && !strcmp(reason,"stop")) snprintf(m->shutdown_reason,sizeof m->shutdown_reason,"stop");
        return;
    }
    if (m->shutdown_complete || m->closing || m->fatal || m->loading || m->rt->shutting_down) return;
    m->state=M_QUIESCING;
    snprintf(m->shutdown_reason,sizeof m->shutdown_reason,"%s",reason);
    m->shutdown_error[0]=0;
    if (m->shutdown_ref==LUA_NOREF) {
        /* Existing stop without a hook keeps its historical drain behavior.
         * A restart without a hook retains immediate cancellation semantics. */
        if (!strcmp(reason,"stop")) {
            ws_wcp_close_owner(m->rt->wcp,m->incarnation);
            if (m->rt->net) ws_net_close_owner(m->rt->net,m->incarnation);
            ws_shared_revoke(m->rt->shared,m->name,m->incarnation);
        } else m->shutdown_complete=true;
        return;
    }
    m->shutdown_pending=true;
    m->shutdown_started=false;
    m->shutdown_complete=false;
    m->shutdown_deadline=deadline_after(runtime_clock_ms(m->rt),m->def->shutdown_timeout?m->def->shutdown_timeout:5000);
}

static int shutdown_start_protected(lua_State *L) {
    Module *m=lua_touserdata(L,1);
    lua_pushstring(L,m->shutdown_reason);
    WsPayload args={0};char error[256];
    if (!ws_payload_encode(L,-1,1,m->def->max_payload,&args,error,sizeof error)) return luaL_error(L,"%s",error);
    /* One lifecycle task is reserved even if normal max_active is full. */
    Task *task=new_task(m,K_SHUTDOWN,&args,NULL,m->shutdown_ref,false,LUA_NOREF,0);
    if (!task) { ws_payload_clear(&args);return luaL_error(L,"OUT_OF_MEMORY: shutdown task"); }
    return 0;
}

static bool shutdown_poll(Module *m, uint64_t *next_deadline) {
    if (!m->shutdown_pending || m->shutdown_complete) return false;
    if (runtime_clock_ms(m->rt)>=m->shutdown_deadline) {
        shutdown_problem(m,"SHUTDOWN_TIMEOUT");m->shutdown_complete=true;return true;
    }
    if (m->shutdown_deadline<*next_deadline) *next_deadline=m->shutdown_deadline;
    if (m->shutdown_started) return false;
    m->shutdown_started=true;
    lua_pushcfunction(m->L,shutdown_start_protected);lua_pushlightuserdata(m->L,m);
    if (lua_pcall(m->L,1,0,0)!=LUA_OK) {
        char error[2048];ws_fault_lua_error(m->L,error,sizeof error);lua_pop(m->L,1);
        shutdown_problem(m,error);m->shutdown_complete=true;
    }
    return true;
}

static void shutdown_finish_task(Task *task, int status) {
    Module *m=task->module;
    if (runtime_clock_ms(m->rt)>=m->shutdown_deadline) shutdown_problem(m,"SHUTDOWN_TIMEOUT");
    if (status!=LUA_OK && !m->shutdown_error[0]) {
        char error[2048];ws_fault_lua_error(task->co,error,sizeof error);shutdown_problem(m,error);
    }
    m->shutdown_complete=true;
    task->state=T_DONE;
}

static Module *shutdown_context(Runtime *rt, lua_State *co) {
    if (!co) return NULL;
    Task *task=*(Task **)lua_getextraspace(co);
    if (task && task->kind==K_SHUTDOWN && task->module->shutdown_pending) return task->module;
    Module *scope=rt->shutdown_running;
    if (!scope || !scope->shutdown_pending) return NULL;
    /* Registry identity is shared by ordinary coroutines in one VM. Unlike
     * rawget/pop, this comparison never consumes scarce hook stack slots. */
    return lua_topointer(co,LUA_REGISTRYINDEX)==lua_topointer(scope->L,LUA_REGISTRYINDEX) ? scope : NULL;
}

static int shutdown_hook_count(Runtime *rt, lua_State *co) {
    return shutdown_context(rt,co) ? 1000 : 0;
}

static int shutdown_hook(Runtime *rt, lua_State *co, lua_Debug *event) {
    Module *m=shutdown_context(rt,co);
    if (!m) return 0;
    if (runtime_clock_ms(rt)>=m->shutdown_deadline) shutdown_problem(m,"SHUTDOWN_TIMEOUT");
    if (!m->shutdown_error[0]) return 0;
    if (event->event==LUA_HOOKCOUNT && lua_isyieldable(co)) { (void)lua_yield(co,0);return 1; }
    luaL_error(co,"%s",m->shutdown_error);
    return 1;
}
