/* Managed VM bridge. Protocol progress lives in the native provider even
 * when no Lua task is currently receiving. No native callback resumes Lua. */
#define WCP_LISTENER_MT "ws.wcp.listener"
#define WCP_SESSION_MT "ws.wcp.session"
typedef struct WcpObject {
    Module *module;
    WsWcpHandle handle;
    bool listener;
} WcpObject;
typedef struct WcpLogRecord {
    Module *module;
    const char *operation, *code;
    uint64_t handle, count, task;
} WcpLogRecord;
static int wcp_log_context(lua_State *L, void *context, WsLogContext *out) {
    (void)L;
    WcpLogRecord *r = context;
    *out = (WsLogContext){r->module->name, r->module->incarnation, r->task, "<wcp>", 0};
    return 1;
}
static int wcp_log_protected(lua_State *L) {
    WcpLogRecord *r = lua_touserdata(L, 1);
    ws_log_push_api(L, r->module->rt->logger, NULL, wcp_log_context, r);
    lua_getfield(L, -1, "error");
    lua_remove(L, -2);
    lua_pushliteral(L, "ws.wcp");
    lua_pushliteral(L, "operation");
    lua_pushstring(L, r->operation);
    lua_pushliteral(L, "phase");
    lua_pushliteral(L, "transport");
    lua_pushliteral(L, "code");
    lua_pushstring(L, r->code);
    lua_pushliteral(L, "handle");
    lua_pushinteger(L, (lua_Integer)r->handle);
    lua_pushliteral(L, "count");
    lua_pushinteger(L, (lua_Integer)r->count);
    lua_call(L, 11, 2);
    if (lua_isnil(L, -2))
        return lua_error(L);
    return 0;
}
static void wcp_log_failure(Module *m, const char *operation, const char *code, uint64_t handle,
                            uint64_t count, uint64_t task) {
    if (strcmp(operation, "async")) {
        Runtime *rt = m->rt;
        uint64_t now = runtime_clock_ms(rt);
        if (now >= rt->wcp_sync_next) {
            uint64_t suppressed = rt->wcp_sync_suppressed;
            rt->wcp_sync_suppressed = 0;
            rt->wcp_sync_next = deadline_after(now, 1000);
            rt->wcp_sync_emitted = 0;
            if (suppressed)
                wcp_log_failure(m, "async", "WCP_FAILURES_SUPPRESSED", 0, suppressed, 0);
        }
        if (rt->wcp_sync_emitted >= 32) {
            if (rt->wcp_sync_suppressed < UINT64_MAX)
                rt->wcp_sync_suppressed++;
            return;
        }
        rt->wcp_sync_emitted++;
    }
    WcpLogRecord r = {m, operation, code, handle, count, task};
    lua_State *L = runtime_new_state(m->rt);
    bool ok = false;
    if (L) {
        lua_pushcfunction(L, wcp_log_protected);
        lua_pushlightuserdata(L, &r);
        ok = lua_pcall(L, 1, 0, 0) == LUA_OK;
        lua_close(L);
    }
    if (!ok) {
        char b[256];
        int n = snprintf(b, sizeof b, "[ws.wcp log_delivery_failed code=%.64s incarnation=%" PRIu64 "]\n",
                         code, m->incarnation);
        ws_fault_write(b, n > 0 && (size_t)n < sizeof b ? (size_t)n : 0);
    }
}
static int wcp_return_error(lua_State *L, const char *code) {
    lua_pushnil(L);
    lua_pushstring(L, code);
    return 2;
}
static int wcp_failure(lua_State *L, Module *m, const char *op, const char *code, uint64_t h) {
    if (strcmp(code, "TIMEOUT") && strcmp(code, "WCP_CLOSED") && strcmp(code, "WCP_PEER_CLOSED") &&
        strcmp(code, "MODULE_STOPPING")) {
        Task *t = *(Task **)lua_getextraspace(L);
        wcp_log_failure(m, op, code, h, 1, t ? t->id : 0);
    }
    lua_pushnil(L);
    lua_pushstring(L, code);
    return 2;
}
static WsWcp *wcp_require(lua_State *L, Module *m) {
    if (!m->rt->wcp) {
        m->rt->wcp = ws_wcp_create(net_require(L, m));
        if (!m->rt->wcp) {
            wcp_log_failure(m, "create", "WCP_MEMORY", 0, 1, 0);
            luaL_error(L, "WCP_MEMORY");
        }
    }
    return m->rt->wcp;
}
static WcpObject *wcp_object(lua_State *L, Module *m, int listener) {
    WcpObject *o = luaL_testudata(L, 1, WCP_LISTENER_MT);
    if (!o)
        o = luaL_checkudata(L, 1, WCP_SESSION_MT);
    luaL_argcheck(L, o->module == m, 1, "WCP_OWNER");
    luaL_argcheck(L, listener < 0 || o->listener == (bool)listener, 1, "WCP_OBJECT_TYPE");
    return o;
}
static WcpObject *wcp_push(lua_State *L, Module *m, bool listener) {
    WcpObject *o = lua_newuserdatauv(L, sizeof *o, 0);
    *o = (WcpObject){m, 0, listener};
    luaL_setmetatable(L, listener ? WCP_LISTENER_MT : WCP_SESSION_MT);
    return o;
}
static void wcp_known_keys(lua_State *L, int table, const char *const *names) {
    lua_pushnil(L);
    while (lua_next(L, table)) {
        const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : NULL;
        bool found = false;
        if (key)
            for (unsigned i = 0; names[i]; i++)
                if (!strcmp(key, names[i]))
                    found = true;
        if (!found)
            luaL_error(L, "WCP_ARGUMENT: unknown option");
        lua_pop(L, 1);
    }
}
static WsWcpConfig wcp_options(lua_State *L, int index) {
    WsWcpConfig c;
    ws_wcp_config_default(&c);
    if (lua_isnoneornil(L, index))
        return c;
    luaL_checktype(L, index, LUA_TTABLE);
    index = lua_absindex(L, index);
    static const char *const names[] = {"mtu",
                                        "max_sessions",
                                        "max_links",
                                        "max_message_bytes",
                                        "send_queue_bytes",
                                        "receive_bytes",
                                        "queue_packets",
                                        "handshake_ms",
                                        "idle_ms",
                                        "keepalive_ms",
                                        "pacing",
                                        "links",
                                        NULL};
    wcp_known_keys(L, index, names);
#define WCP_OPTION(k)                                                                                        \
    do {                                                                                                     \
        lua_getfield(L, index, #k);                                                                          \
        if (!lua_isnil(L, -1)) {                                                                             \
            lua_Integer v = luaL_checkinteger(L, -1);                                                        \
            if (v < 0 || v > 16777216)                                                                       \
                luaL_error(L, "WCP_ARGUMENT: option range");                                                 \
            c.k = (unsigned)v;                                                                               \
        }                                                                                                    \
        lua_pop(L, 1);                                                                                       \
    } while (0)
    WCP_OPTION(mtu);
    WCP_OPTION(max_sessions);
    WCP_OPTION(max_links);
    WCP_OPTION(max_message_bytes);
    WCP_OPTION(send_queue_bytes);
    WCP_OPTION(receive_bytes);
    WCP_OPTION(queue_packets);
    WCP_OPTION(handshake_ms);
    WCP_OPTION(idle_ms);
    WCP_OPTION(keepalive_ms);
#undef WCP_OPTION
    lua_getfield(L, index, "pacing");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TBOOLEAN);
        c.pacing = lua_toboolean(L, -1);
    }
    lua_pop(L, 1);
    lua_getfield(L, index, "links");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        int links = lua_absindex(L, -1);
        unsigned count = 0;
        bool seen[256] = {0};
        lua_pushnil(L);
        while (lua_next(L, links)) {
            if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || lua_tointeger(L, -2) > 16 ||
                ++count > 16)
                luaL_error(L, "WCP_ARGUMENT: links must be an array of at most16 entries");
            luaL_checktype(L, -1, LUA_TTABLE);
            int item = lua_absindex(L, -1);
            static const char *const fields[] = {"id", "policy", "priority", NULL};
            wcp_known_keys(L, item, fields);
            lua_getfield(L, item, "id");
            lua_Integer id = luaL_checkinteger(L, -1);
            lua_pop(L, 1);
            if (id < 0 || id > 255 || seen[id])
                luaL_error(L, "WCP_ARGUMENT: duplicate or invalid link id");
            seen[id] = true;
            lua_getfield(L, item, "policy");
            const char *p = luaL_optstring(L, -1, "reliable");
            if (!strcmp(p, "reliable"))
                c.policy[id] = WS_WCP_RELIABLE;
            else if (!strcmp(p, "control"))
                c.policy[id] = WS_WCP_CONTROL;
            else if (!strcmp(p, "latest"))
                c.policy[id] = WS_WCP_LATEST;
            else if (!strcmp(p, "lossy"))
                c.policy[id] = WS_WCP_LOSSY;
            else
                luaL_error(L, "WCP_ARGUMENT: unknown policy");
            lua_pop(L, 1);
            lua_getfield(L, item, "priority");
            lua_Integer priority = luaL_optinteger(L, -1, 0);
            lua_pop(L, 1);
            if (priority < -100 || priority > 100)
                luaL_error(L, "WCP_ARGUMENT: priority must be -100..100");
            c.priority[id] = (int)priority;
            lua_pop(L, 1);
        }
        if (count != lua_rawlen(L, links))
            luaL_error(L, "WCP_ARGUMENT: links must be dense");
    }
    lua_pop(L, 1);
    if (!ws_wcp_config_validate(&c))
        luaL_error(L, "WCP_ARGUMENT: invalid option range");
    return c;
}
static void wcp_task_clear(Task *t) {
    if (t->wcp_result) {
        ws_buf_release(t->wcp_result);
        t->wcp_result = NULL;
    }
    if (t->wcp_wait == 2 && t->wcp_handle)
        ws_wcp_close(t->rt->wcp, t->module->incarnation, t->wcp_handle);
    t->wcp_wait = 0;
    t->wcp_handle = 0;
}
static int wcp_result(lua_State *L) {
    Task *t = *(Task **)lua_getextraspace(L);
    Module *m = t->module;
    const char *error = NULL;
    if (t->deadline <= runtime_clock_ms(t->rt)) {
        if (t->wcp_wait == 2 || t->wcp_wait == 4) {
            wcp_log_failure(m, t->wcp_wait == 2 ? "connect" : "reconnect", "WCP_WAIT_TIMEOUT", t->wcp_handle,
                            1, t->id);
            ws_wcp_close(t->rt->wcp, m->incarnation, t->wcp_handle);
        }
        return wcp_failure(L, m, "wait", "TIMEOUT", t->wcp_handle);
    }
    if (t->wcp_wait == 1) {
        WcpObject *o = wcp_push(L, m, false);
        if (!ws_wcp_accept(t->rt->wcp, m->incarnation, t->wcp_handle, &o->handle, &error)) {
            lua_pop(L, 1);
            return wcp_return_error(L, error);
        }
        return 1;
    }
    if (t->wcp_wait == 3) {
        unsigned id = 0;
        if (!ws_wcp_receive(t->rt->wcp, m->incarnation, t->wcp_handle, &t->wcp_result, &id, &error))
            return wcp_return_error(L, error);
        ws_bytebuf_push(L, t->wcp_result);
        lua_pushnil(L);
        lua_pushinteger(L, id);
        return 3;
    }
    WsWcpStats stats;
    if (!ws_wcp_status(t->rt->wcp, m->incarnation, t->wcp_handle, &stats, &error))
        return wcp_return_error(L, error);
    if (t->wcp_wait == 2) { /* Original userdata remains anchored on yielded stack. */
        lua_settop(L, 1);
        t->wcp_handle = 0;
        return 1;
    }
    lua_pushboolean(L, 1);
    return 1;
}
static int wcp_continue(lua_State *L, int status, lua_KContext context) {
    (void)status;
    (void)context;
    Task *t = *(Task **)lua_getextraspace(L);
    int top = lua_gettop(L);
    lua_pushcfunction(L, wcp_result);
    /* connect's userdata is the sole argument and survives all result/OOM paths. */
    if (t->wcp_wait == 2) {
        lua_pushvalue(L, 1);
        status = lua_pcall(L, 1, LUA_MULTRET, 0);
    } else
        status = lua_pcall(L, 0, LUA_MULTRET, 0);
    wcp_task_clear(t);
    if (status != LUA_OK)
        return lua_error(L);
    return lua_gettop(L) - top;
}
static int wcp_wait(lua_State *L, Module *m, WsWcpHandle h, unsigned mode, unsigned timeout) {
    Task *t = api_task(L, m);
    for (Task *x = m->rt->tasks; x; x = x->next)
        if (x != t && x->module == m && x->wcp_handle == h && x->wcp_wait &&
            ((mode == 1 || mode == 3) ? (x->wcp_wait == 1 || x->wcp_wait == 3) : x->wcp_wait == mode))
            return wcp_failure(L, m, "wait", "WCP_BUSY", h);
    t->wcp_handle = h;
    t->wcp_wait = mode;
    t->deadline = deadline_after(runtime_clock_ms(m->rt), timeout ? timeout : 30000);
    t->state = T_WCP;
    return lua_yieldk(L, 0, 0, wcp_continue);
}
static int wcp_open_impl(lua_State *L, bool listener) {
    Module *m = net_module(L, !listener);
    WsNetAddress a = net_address(L, 1, 2);
    WsWcpConfig cfg = wcp_options(L, 3);
    unsigned timeout = listener ? 0 : net_timeout(L, 4);
    WsWcp *w = wcp_require(L, m);
    WcpObject *o = wcp_push(L, m, listener);
    const char *error = NULL;
    if (!ws_wcp_open(w, m->incarnation, m->buffers, &a, &cfg, listener, runtime_clock_ms(m->rt), &o->handle,
                     &error))
        return wcp_failure(L, m, "open", error, 0);
    if (listener)
        return 1;
    /* Stack index1 must be the result object across the continuation. */
    lua_replace(L, 1);
    lua_settop(L, 1);
    return wcp_wait(L, m, o->handle, 2, timeout ? timeout : cfg.handshake_ms + 100);
}
static int wcp_listen(lua_State *L) { return wcp_open_impl(L, true); }
static int wcp_connect(lua_State *L) { return wcp_open_impl(L, false); }
static int wcp_accept(lua_State *L) {
    Module *m = net_module(L, true);
    WcpObject *o = wcp_object(L, m, 1);
    unsigned timeout = net_timeout(L, 2);
    return wcp_wait(L, m, o->handle, 1, timeout);
}
static int wcp_recv(lua_State *L) {
    Module *m = net_module(L, true);
    WcpObject *o = wcp_object(L, m, 0);
    unsigned timeout = net_timeout(L, 2);
    return wcp_wait(L, m, o->handle, 3, timeout);
}
static int wcp_send(lua_State *L) {
    Module *m = net_module(L, false);
    WcpObject *o = wcp_object(L, m, 0);
    WsByteBuf *b = ws_bytebuf_test(L, 2);
    luaL_argcheck(L, b, 2, "open ByteBuf required");
    lua_Integer id = luaL_optinteger(L, 3, 0);
    luaL_argcheck(L, id >= 0 && id <= 255, 3, "link_id must be 0..255");
    const char *e = NULL;
    if (!ws_wcp_send(m->rt->wcp, m->incarnation, o->handle, b, (unsigned)id, runtime_clock_ms(m->rt), &e))
        return wcp_failure(L, m, "send", e, o->handle);
    lua_pushboolean(L, 1);
    return 1;
}
static int wcp_reconnect(lua_State *L) {
    Module *m = net_module(L, true);
    WcpObject *o = wcp_object(L, m, 0);
    unsigned timeout = net_timeout(L, 2);
    const char *e = NULL;
    if (!ws_wcp_reconnect(m->rt->wcp, m->incarnation, o->handle, runtime_clock_ms(m->rt), &e))
        return wcp_failure(L, m, "reconnect", e, o->handle);
    return wcp_wait(L, m, o->handle, 4, timeout);
}
static int wcp_finalize(lua_State *L) {
    WcpObject *o = luaL_testudata(L, 1, WCP_LISTENER_MT);
    if (!o)
        o = luaL_testudata(L, 1, WCP_SESSION_MT);
    if (o && o->handle) {
        ws_wcp_close(o->module->rt->wcp, o->module->incarnation, o->handle);
        o->handle = 0;
    }
    return 0;
}
static int wcp_close(lua_State *L) {
    Module *m = lua_touserdata(L, lua_upvalueindex(1));
    (void)wcp_object(L, m, -1);
    wcp_finalize(L);
    lua_pushboolean(L, 1);
    return 1;
}
static int wcp_address_impl(lua_State *L, bool peer) {
    Module *m = net_module(L, false);
    WcpObject *o = wcp_object(L, m, -1);
    WsNetAddress a;
    const char *e = NULL;
    if (!ws_wcp_address(m->rt->wcp, m->incarnation, o->handle, peer, &a, &e))
        return wcp_failure(L, m, "address", e, o->handle);
    net_push_address(L, &a);
    return 1;
}
static int wcp_local(lua_State *L) { return wcp_address_impl(L, false); }
static int wcp_peer(lua_State *L) { return wcp_address_impl(L, true); }
static int wcp_stats(lua_State *L) {
    Module *m = net_module(L, false);
    WcpObject *o = wcp_object(L, m, -1);
    WsWcpStats s;
    const char *e = NULL;
    if (!ws_wcp_status(m->rt->wcp, m->incarnation, o->handle, &s, &e))
        return wcp_failure(L, m, "stats", e, o->handle);
    lua_createtable(L, 0, 13);
#define WCP_STAT(k)                                                                                          \
    lua_pushinteger(L, (lua_Integer)s.k);                                                                    \
    lua_setfield(L, -2, #k)
    WCP_STAT(pending_accept);
    WCP_STAT(ready_messages);
    WCP_STAT(sessions);
    WCP_STAT(links);
    WCP_STAT(send_bytes);
    WCP_STAT(receive_bytes);
    WCP_STAT(sent_packets);
    WCP_STAT(retransmits);
    WCP_STAT(received_packets);
    WCP_STAT(dropped_packets);
    WCP_STAT(rto_ms);
    WCP_STAT(srtt_ms);
    WCP_STAT(cwnd_bytes);
#undef WCP_STAT
    static const char *const states[] = {"CONNECTING", "READY", "RECONNECTING", "CLOSED"};
    lua_pushstring(L, states[s.state]);
    lua_setfield(L, -2, "state");
    return 1;
}
static int wcp_guarded_done(lua_State *L, int status, lua_KContext context) {
    (void)context;
    if (status != LUA_OK && status != LUA_YIELD) {
        Module *m = lua_touserdata(L, lua_upvalueindex(1));
        Task *t = *(Task **)lua_getextraspace(L);
        wcp_log_failure(m, "call", "WCP_ARGUMENT_OR_EXECUTION", 0, 1, t ? t->id : 0);
        return lua_error(L);
    }
    return lua_gettop(L);
}
static int wcp_guarded(lua_State *L) {
    lua_CFunction fn = lua_tocfunction(L, lua_upvalueindex(2));
    int count = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushcclosure(L, fn, 1);
    lua_insert(L, 1);
    int status = lua_pcallk(L, count, LUA_MULTRET, 0, 0, wcp_guarded_done);
    return wcp_guarded_done(L, status, 0);
}
static int push_wcp_api(lua_State *L, Module *m) {
    static const luaL_Reg wcp_methods[] = {{"listen", wcp_listen}, {"connect", wcp_connect}, {NULL, NULL}};
    static const luaL_Reg wcp_listener_methods[] = {{"accept", wcp_accept},
                                                    {"local_address", wcp_local},
                                                    {"stats", wcp_stats},
                                                    {"close", wcp_close},
                                                    {NULL, NULL}};
    static const luaL_Reg wcp_session_methods[] = {{"send", wcp_send},           {"recv", wcp_recv},
                                                   {"reconnect", wcp_reconnect}, {"local_address", wcp_local},
                                                   {"peer_address", wcp_peer},   {"stats", wcp_stats},
                                                   {"close", wcp_close},         {NULL, NULL}};
    const luaL_Reg *tables[] = {wcp_listener_methods, wcp_session_methods, wcp_methods};
    for (unsigned i = 0; i < 3; i++) {
        if (i < 2) {
            luaL_newmetatable(L, i == 0 ? WCP_LISTENER_MT : WCP_SESSION_MT);
            lua_pushcfunction(L, wcp_finalize);
            lua_setfield(L, -2, "__gc");
            lua_pushcfunction(L, wcp_finalize);
            lua_setfield(L, -2, "__close");
            lua_pushliteral(L, "ws.wcp");
            lua_setfield(L, -2, "__metatable");
        }
        lua_newtable(L);
        for (const luaL_Reg *r = tables[i]; r->name; r++) {
            lua_pushlightuserdata(L, m);
            lua_pushcfunction(L, r->func);
            lua_pushcclosure(L, wcp_guarded, 2);
            lua_setfield(L, -2, r->name);
        }
        if (i < 2) {
            lua_setfield(L, -2, "__index");
            lua_pop(L, 1);
        }
    }
    return 1;
}
static void runtime_wcp_log(Runtime *rt) {
    WsWcpFailure f;
    while (rt->wcp && ws_wcp_take_failure(rt->wcp, &f))
        for (Module *m = rt->modules; m; m = m->next)
            if (m->incarnation == f.owner) {
                wcp_log_failure(m, "async", f.code, f.handle, f.count, 0);
                break;
            }
    if (rt->wcp_sync_suppressed && rt->modules) {
        wcp_log_failure(rt->modules, "async", "WCP_FAILURES_SUPPRESSED", 0, rt->wcp_sync_suppressed, 0);
        rt->wcp_sync_suppressed = 0;
    }
}
static bool runtime_wcp_poll(Runtime *rt, uint64_t *next) {
    bool progressed = false;
    if (!rt->wcp)
        return false;
    ws_wcp_step(rt->wcp, runtime_clock_ms(rt));
    for (Task *t = rt->tasks; t; t = t->next)
        if (t->state == T_WCP) {
            const char *e = NULL;
            WsWcpStats s;
            bool ready = false;
            int ok = ws_wcp_status(rt->wcp, t->module->incarnation, t->wcp_handle, &s, &e);
            if (!ok || t->deadline <= rt->now)
                ready = true;
            else if (t->wcp_wait == 1)
                ready = s.pending_accept > 0;
            else if (t->wcp_wait == 3)
                ready = s.ready_messages > 0;
            else
                ready = s.state == WS_WCP_READY;
            if (ready) {
                t->state = T_READY;
                progressed = true;
            } else if (t->deadline < *next)
                *next = t->deadline;
        }
    uint64_t d = ws_wcp_next_deadline(rt->wcp);
    if (d < *next)
        *next = d;
    /* At most one summary per Runtime per second; failures remain coalesced in
     * the provider between drains, respecting user logger filters/limits. */
    if (rt->now >= rt->wcp_log_at) {
        runtime_wcp_log(rt);
        rt->wcp_log_at = deadline_after(rt->now, 1000);
    }
    return progressed;
}
