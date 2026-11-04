/* Dedicated test executor. Included only by testing/runtime.c. */
static uint64_t test_budget(TestContext *test, const char *name, uint64_t fallback) {
    lua_State *L = test->control;
    int top = lua_gettop(L);
    lua_rawgeti(L, LUA_REGISTRYINDEX, test->spec_ref);
    lua_getfield(L, -1, "defaults");
    uint64_t value = fallback;
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, name);
        if (lua_isinteger(L, -1) && lua_tointeger(L, -1) > 0)
            value = (uint64_t)lua_tointeger(L, -1);
    }
    lua_settop(L, top);
    return value;
}

static const char *test_spec_string(TestContext *test, const char *name, const char *fallback) {
    lua_State *L = test->control;
    lua_rawgeti(L, LUA_REGISTRYINDEX, test->spec_ref);
    lua_getfield(L, -1, name);
    const char *value = lua_isstring(L, -1) ? lua_tostring(L, -1) : fallback;
    lua_pop(L, 2);
    return value;
}

static void test_phase(TestContext *test, const char *phase, uint64_t budget) {
    if (test->hooks && test->hooks->phase)
        test->hooks->phase(test->hooks->context, phase, budget);
}

static void test_iteration(Runtime *rt) {
    uint64_t next;
    bool progressed = run_iteration(rt, &next);
    if (!progressed) {
        uint64_t now = clock_ms();
        uint64_t delay = next > now ? next - now : 0;
        if (delay > 5) delay = 5;
        if (next == UINT64_MAX) delay = 1;
        if (rt->net) (void)runtime_net_poll(rt, (int)delay);
        else {
            struct timespec wait = {.tv_nsec = (long)(delay * 1000000)};
            (void)nanosleep(&wait, NULL);
        }
    }
}

static Module *test_fixture(lua_State *L, Runtime *rt, int item) {
    item = lua_absindex(L, item);
    lua_getfield(L, item, "name");
    const char *name = luaL_checkstring(L, -1);
    Definition *definition = find_definition(rt, name);
    lua_pop(L, 1);
    if (!definition) luaL_error(L, "TEST_UNKNOWN_FIXTURE");
    lua_getfield(L, item, "id");
    uint64_t id = lua_isnil(L, -1) ? 0 : (uint64_t)luaL_checkinteger(L, -1);
    if ((!lua_isnil(L, -1) && (lua_tointeger(L, -1) <= 0 || !definition->multiple)))
        luaL_error(L, "TEST_INVALID_INSTANCE");
    lua_pop(L, 1);
    char exact[128];
    if (definition->multiple) snprintf(exact, sizeof exact, "%s#%" PRIu64, definition->name, id ? id : definition->next_number);
    else snprintf(exact, sizeof exact, "%s", definition->name);
    if (!strcmp(exact, rt->test->host_name)) luaL_error(L, "TEST_HOST_CONFLICT");
    char error[256];
    Module *module = create_instance(rt, definition, id, &definition->startup_args, error, sizeof error);
    if (!module) luaL_error(L, "%s", error);
    return module;
}

static int test_collect_entry(lua_State *L) {
    Module *host = lua_touserdata(L, 1);
    push_test_api(L, host);
    lua_getfield(L, -1, "_collect");
    lua_rawgeti(L, LUA_REGISTRYINDEX, host->exports_ref);
    lua_call(L, 1, 1);
    return 1;
}

static int test_execute_inner(lua_State *L) {
    Runtime *rt = lua_touserdata(L, 1);
    TestContext *test = rt->test;
    const char *case_name = luaL_checkstring(L, 2);
    uint64_t boot_budget = test_budget(test, "boot_timeout_ms", 5000);
    if (!test->collect) test_phase(test, "boot", boot_budget);
    uint64_t boot_end = deadline_after(clock_ms(), boot_budget);
    lua_pushcfunction(L, configure);
    lua_pushlightuserdata(L, rt);
    lua_pushstring(L, test_spec_string(test, "_config_path", "runtime.lua"));
    lua_call(L, 2, 0);
    Definition *owner = find_definition(rt, test->owner);
    const char *mode = test_spec_string(test, "mode", "unit");
    bool integration = !strcmp(mode, "integration");
    if (!owner && integration) {
        owner = calloc(1, sizeof *owner);
        if (!owner) return luaL_error(L, "OUT_OF_MEMORY");
        owner->name = strdup(test->owner); owner->entry = strdup(test->file);
        owner->startup = strdup("init"); owner->dispatch = strdup("dispatch");
        owner->mq_capacity = 128; owner->mq_bytes = 1024 * 1024;
        owner->max_active = 64; owner->max_sessions = 128; owner->max_payload = 64 * 1024;
        owner->next_number = 1;
        owner->next = rt->definitions; rt->definitions = owner;
        if (!owner->name || !owner->entry || !owner->startup || !owner->dispatch)
            return luaL_error(L, "OUT_OF_MEMORY");
    }
    if (!owner) return luaL_error(L, "TEST_UNKNOWN_OWNER");
    if (owner->multiple) snprintf(test->host_name, sizeof test->host_name, "%s#1", owner->name);
    else snprintf(test->host_name, sizeof test->host_name, "%s", owner->name);
    char error[256];
    Module *host = create_instance(rt, owner, owner->multiple ? 1 : 0, &owner->startup_args, error, sizeof error);
    if (!host) return luaL_error(L, "%s", error);
    if (test->collect) {
        lua_pushcfunction(L, test_collect_entry);
        lua_pushlightuserdata(L, host);
        /* The collection executes in the owner VM, not the control state. */
        lua_pop(L, 2);
        lua_pushcfunction(host->L, test_collect_entry);
        lua_pushlightuserdata(host->L, host);
        if (lua_pcall(host->L, 1, 1, 0) != LUA_OK)
            return luaL_error(L, "%s", lua_error_text(host->L));
        if (!ws_payload_encode(host->L, -1, 1, 4 * 1024 * 1024, &test->result, error, sizeof error))
            return luaL_error(L, "%s", error);
        lua_pop(host->L, 1);
        return 0;
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, test->config_ref);
    lua_getfield(L, -1, "start");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        int starts = lua_gettop(L);
        for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(L, starts); ++i) {
            lua_rawgeti(L, starts, i);
            Module *fixture = test_fixture(L, rt, -1);
            lua_pop(L, 1);
            while (fixture->state != M_READY && !test->boot_failed && !rt->errors && clock_ms() < boot_end)
                test_iteration(rt);
            if (test->boot_failed || rt->errors || fixture->state != M_READY)
                return luaL_error(L, "TEST_FIXTURE_FAILED: %s", fixture->name);
        }
    }
    lua_pop(L, 2);
    lua_rawgeti(L, LUA_REGISTRYINDEX, test->config_ref);
    lua_getfield(L, -1, "shared");
    if (lua_istable(L, -1)) {
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            const char *name = lua_tostring(L, -2);
            WsSharedStats stats;
            if (name && ws_shared_stats(rt->shared, name, &stats)) {
                if (test->shared_count >= 256) return luaL_error(L, "TEST_SHARED_BASELINE_LIMIT");
                size_t index = test->shared_count++;
                test->shared_names[index] = name; test->shared_leases[index] = stats.leases;
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 2);
    for (Module *m = rt->modules; m; m = m->next)
        if (m->L) (void)lua_gc(m->L, LUA_GCCOLLECT, 0);
    if (rt->net) ws_net_stats(rt->net, 0, &test->net_baseline);
    ws_buf_pool_stats(rt->buffers, NULL, &test->buffer_baseline);
    test->active = true;
    test->setup = true;
    lua_rawgeti(L, LUA_REGISTRYINDEX, test->spec_ref);
    lua_getfield(L, -1, "_timeout_ms");
    uint64_t body_budget = lua_isinteger(L, -1) && lua_tointeger(L, -1) > 0
        ? (uint64_t)lua_tointeger(L, -1) : test_budget(test, "timeout_ms", 5000);
    lua_pop(L, 2);
    test->body_deadline = deadline_after(clock_ms(), body_budget);
    test_phase(test, "body", body_budget);
    push_test_api(host->L, host);
    lua_getfield(host->L, -1, "_run");
    lua_remove(host->L, -2);
    lua_createtable(host->L, 4, 0);
    lua_insert(host->L, -2);
    lua_rawseti(host->L, -2, 1);
    lua_rawgeti(host->L, LUA_REGISTRYINDEX, host->exports_ref); lua_rawseti(host->L, -2, 2);
    lua_pushstring(host->L, case_name); lua_rawseti(host->L, -2, 3);
    lua_pushstring(host->L, test->benchmark ? "bench" : "case"); lua_rawseti(host->L, -2, 4);
    int bundle = luaL_ref(host->L, LUA_REGISTRYINDEX);
    Task *task = new_task(host, K_TEST, NULL, NULL, LUA_NOREF, false, bundle, 3);
    luaL_unref(host->L, LUA_REGISTRYINDEX, bundle);
    if (!task) return luaL_error(L, "OUT_OF_MEMORY");
    while (!test->done) {
        test_iteration(rt);
        /* A yielded wait can terminate cleanly on deadline. A CPU loop is
         * still terminated by the independent parent watchdog. */
        uint64_t end = test->cleanup_started ? test->cleanup_deadline : test->body_deadline;
        if (clock_ms() > end) return luaL_error(L, "TEST_TIMEOUT");
    }
    if (!test->cleanup_started) {
        test->cleanup_started = true;
        uint64_t cleanup = test_budget(test, "cleanup_timeout_ms", 1000);
        test->cleanup_deadline = deadline_after(clock_ms(), cleanup);
        test_phase(test, "cleanup", cleanup);
    }
    uint64_t drain = deadline_after(clock_ms(), 200);
    while (clock_ms() < drain && clock_ms() < test->cleanup_deadline) {
        bool pending_case = false;
        for (Task *pending = rt->tasks; pending; pending = pending->next) pending_case |= pending->case_owned;
        if (!pending_case) break;
        test_iteration(rt);
    }
    unsigned leaks = 0;
    for (Task *pending = rt->tasks; pending; pending = pending->next) {
        if (!pending->case_owned) continue;
        char detail[256];
        snprintf(detail, sizeof detail, "Task=%" PRIu64 " module=%s state=%d", pending->id, pending->module->name, pending->state);
        test_error(rt, "LEAK", detail); ++leaks;
    }
    for (Module *m = rt->modules; m; m = m->next)
        for (Message *message = m->mq.head; message; message = message->next)
            if (message->case_owned) { test_error(rt, "LEAK", "pending module MQ message"); ++leaks; }
    for (Definition *d = rt->definitions; d; d = d->next)
        for (Message *message = d->group.head; message; message = message->next)
            if (message->case_owned) { test_error(rt, "LEAK", "pending group MQ message"); ++leaks; }
    for (Module *m = rt->modules; m; m = m->next)
        if (m->L) (void)lua_gc(m->L, LUA_GCCOLLECT, 0);
    for (size_t i = 0; i < test->shared_count; ++i) {
        WsSharedStats stats;
        if (ws_shared_stats(rt->shared, test->shared_names[i], &stats) && stats.leases > test->shared_leases[i]) {
            test_error(rt, "LEAK", "unreleased shared snapshot/view lease"); ++leaks;
        }
    }
    WsNetStats net = {0}; WsBufStats buffers = {0};
    if (rt->net) ws_net_stats(rt->net, 0, &net);
    ws_buf_pool_stats(rt->buffers, NULL, &buffers);
    if (net.sockets > test->net_baseline.sockets || net.pending > test->net_baseline.pending ||
        net.write_bytes > test->net_baseline.write_bytes) {
        test_error(rt, "LEAK", "unreleased network socket/operation/write snapshot"); ++leaks;
    }
    if (buffers.views > test->buffer_baseline.views || buffers.pins > test->buffer_baseline.pins) {
        test_error(rt, "LEAK", "unreleased ByteBuf view or pin"); ++leaks;
    }
    if (leaks) test->boot_failed = true; /* Final result distinguishes LEAK. */
    return 0;
}

static int test_decode_result(lua_State *L) {
    return ws_payload_decode(L, lua_touserdata(L, 1));
}

int ws_runtime_test_execute(lua_State *L, int spec, const char *phase,
                            const char *case_name, const WsTestHooks *hooks) {
    spec = lua_absindex(L, spec);
    Runtime rt = {0};
    TestContext test = {.control = L, .hooks = hooks, .collect = !strcmp(phase, "collect"),
                        .benchmark = !strcmp(phase, "bench")};
    rt.test = &test;
    rt.now = clock_ms();
    rt.shared = ws_shared_create(); rt.configuration=ws_conf_registry_create(); rt.logger = ws_log_create();
    lua_pushvalue(L, spec); test.spec_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_getfield(L, spec, "_runtime"); test.config_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    test.file = test_spec_string(&test, "file", "");
    test.owner = test_spec_string(&test, "_owner", "");
    test.fingerprint = test_spec_string(&test, "_fingerprint", "");
    test.directory = test_spec_string(&test, "_case_directory", ".");
    const char *profile = test_spec_string(&test, "_profile", "");
    if (!test.collect && profile[0]) rt.profiler = ws_profiler_create(profile, test_spec_string(&test, "_profile_filter", ""));
    int status = LUA_ERRMEM;
    if (rt.shared && rt.configuration && rt.logger && (test.collect || !profile[0] || rt.profiler)) {
        lua_pushcfunction(L, test_execute_inner);
        lua_pushlightuserdata(L, &rt);
        lua_pushstring(L, case_name ? case_name : "");
        status = lua_pcall(L, 2, 0, 0);
        if (status != LUA_OK) { test_error(&rt, "execute", lua_error_text(L)); lua_pop(L, 1); }
    } else test_error(&rt, "execute", "OUT_OF_MEMORY");
    runtime_destroy(&rt);
    if (test.result.size) {
        lua_pushcfunction(L, test_decode_result); lua_pushlightuserdata(L, &test.result);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK) { lua_pop(L, 1); lua_newtable(L); test_error(&rt, "result", "INVALID_RESULT"); }
    } else lua_newtable(L);
    ws_payload_clear(&test.result);
    int result = lua_gettop(L);
    if (status != LUA_OK || test.error_count) {
        const char *outcome = test.assertion_failed ? "FAIL" : "ERROR";
        if (test.boot_failed && test.done) outcome = "LEAK";
        for (unsigned i = 0; i < test.error_count; ++i)
            if (strstr(test.errors[i], "TEST_TIMEOUT")) outcome = "TIMEOUT";
        lua_pushstring(L, outcome); lua_setfield(L, result, "status");
        lua_getfield(L, result, "errors");
        if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
        lua_Integer n = (lua_Integer)lua_rawlen(L, -1);
        for (unsigned i = 0; i < test.error_count; ++i) { lua_pushstring(L, test.errors[i]); lua_rawseti(L, -2, ++n); }
        lua_setfield(L, result, "errors");
    } else {
        lua_getfield(L, result, "status");
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushliteral(L, "PASS"); }
        lua_setfield(L, result, "status");
    }
    if (rt.profiler) {
        lua_pushcfunction(L, runtime_profile_serialize); lua_pushlightuserdata(L, rt.profiler);
        if (lua_pcall(L, 1, 1, 0) == LUA_OK) lua_setfield(L, result, "profile");
        else { lua_pop(L, 1); lua_pushliteral(L, "PROFILE_RESULT_ERROR"); lua_setfield(L, result, "profile_error"); }
        ws_profiler_destroy(rt.profiler);
    }
    lua_pushinteger(L, (lua_Integer)test.dropped_errors); lua_setfield(L, result, "dropped_errors");
    luaL_unref(L, LUA_REGISTRYINDEX, test.config_ref);
    luaL_unref(L, LUA_REGISTRYINDEX, test.spec_ref);
    observed_runtime = NULL;
    return 1;
}
