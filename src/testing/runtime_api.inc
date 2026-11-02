/* Test-only native bridge; private to the dedicated executor. */
static TestContext *test_binding(lua_State *L, Module **module) {
    Module *m = lua_touserdata(L, lua_upvalueindex(1));
    if (!m || !m->rt->test || !m->test_host)
        luaL_error(L, "TEST_CONTEXT_REQUIRED");
    if (module) *module = m;
    return m->rt->test;
}

static int test_native_phase(lua_State *L) {
    TestContext *test = test_binding(L, NULL);
    const char *phase = luaL_checkstring(L, 1);
    if (!strcmp(phase, "setup")) test->setup = true;
    else if (!strcmp(phase, "body")) test->setup = false;
    else if (!strcmp(phase, "cleanup")) {
        test->setup = false;
        test->micro = false;
        if (!test->cleanup_started) {
            test->cleanup_started = true;
            uint64_t budget = test_budget(test, "cleanup_timeout_ms", 1000);
            test->cleanup_deadline = deadline_after(clock_ms(), budget);
            if (test->hooks && test->hooks->phase)
                test->hooks->phase(test->hooks->context, "cleanup", budget);
        }
    } else return luaL_error(L, "TEST_INVALID_PHASE");
    return 0;
}

static int test_native_mark(lua_State *L) {
    Module *m;
    TestContext *test = test_binding(L, &m);
    test->assertion_failed = true;
    const char *message = luaL_checkstring(L, 1);
    lua_Debug frame;
    char location[256] = "assertion";
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "Sl", &frame)) break;
        const char *path = frame.source ? ws_loader_source_path(m->loader, frame.source) : NULL;
        if (path) {
            int mapped=ws_loader_display_line(m->loader,path,frame.currentline);
            const char *display=mapped>0?ws_loader_display_relative(m->loader,path):path;
            snprintf(location,sizeof location,"%.220s:%d",display,mapped>0?mapped:frame.currentline);
            break;
        }
    }
    test_error(m->rt, location, message);
    return 0;
}

static int test_native_now(lua_State *L) {
    (void)test_binding(L, NULL);
    lua_pushinteger(L, (lua_Integer)clock_ns());
    return 1;
}

static int test_native_remaining(lua_State *L) {
    TestContext *test = test_binding(L, NULL);
    uint64_t end = test->cleanup_started ? test->cleanup_deadline : test->body_deadline;
    uint64_t now = clock_ms();
    lua_pushinteger(L, (lua_Integer)(end > now ? end - now : 0));
    return 1;
}

static int test_native_mock(lua_State *L) {
    Module *m;
    TestContext *test = test_binding(L, &m);
    lua_rawgeti(test->control, LUA_REGISTRYINDEX, test->spec_ref);
    lua_getfield(test->control, -1, "mode");
    bool unit = lua_isstring(test->control, -1) && !strcmp(lua_tostring(test->control, -1), "unit");
    lua_pop(test->control, 2);
    return ws_loader_mock_import(L, m->loader, luaL_checkstring(L, 1), 2,
                                 unit && test->setup && !strcmp(test->owner, m->def->name));
}

static int test_native_micro_begin(lua_State *L) {
    TestContext *test = test_binding(L, NULL);
    if (test->micro) return luaL_error(L, "TEST_MICRO_NESTED");
    test->micro = true;
    return 0;
}

static int test_native_micro_end(lua_State *L) {
    test_binding(L, NULL)->micro = false;
    return 0;
}

static int test_native_no_yield(lua_State *L) {
    TestContext *test = test_binding(L, NULL);
    luaL_checktype(L, 1, LUA_TFUNCTION);
    ++test->nonyield;
    int status = lua_pcall(L, lua_gettop(L) - 1, LUA_MULTRET, 0);
    --test->nonyield;
    if (status != LUA_OK) return lua_error(L);
    return lua_gettop(L);
}

static bool test_relative_path(const char *path) {
    if (!path[0] || path[0] == '/' || strchr(path, '\\')) return false;
    for (const char *p = path; *p;) {
        const char *end = strchr(p, '/');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (!n || (n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.')) return false;
        if (!end) return true;
        p = end + 1;
        if (!*p) return false;
    }
    return true;
}

static int test_native_write(lua_State *L) {
    TestContext *test = test_binding(L, NULL);
    size_t path_length, length;
    const char *path = luaL_checklstring(L, 1, &path_length);
    const char *bytes = luaL_checklstring(L, 2, &length);
    if (memchr(path, 0, path_length) || !test_relative_path(path) || path_length >= PATH_MAX || length > 4 * 1024 * 1024)
        return luaL_error(L, "TEST_FILE_PATH_OR_SIZE");
    char relative[PATH_MAX];
    memcpy(relative, path, path_length + 1);
    int directory = open(test->directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (directory < 0) return luaL_error(L, "TEST_FILE_IO: %s", strerror(errno));
    char *name = relative;
    for (char *slash; (slash = strchr(name, '/')) != NULL;) {
        *slash = 0;
        int next = openat(directory, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (next < 0 && errno == ENOENT) {
            if (mkdirat(directory, name, 0700) == 0 || errno == EEXIST)
                next = openat(directory, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        }
        close(directory);
        if (next < 0) return luaL_error(L, "TEST_FILE_IO: %s", strerror(errno));
        directory = next;
        name = slash + 1;
    }
    char temporary[96];
    snprintf(temporary, sizeof temporary, ".ws-test-%ld-%" PRIu64, (long)getpid(), clock_ns());
    int fd = openat(directory, temporary, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    int saved = fd < 0 ? errno : 0;
    for (size_t done = 0; fd >= 0 && done < length;) {
        ssize_t n = write(fd, bytes + done, length - done);
        if (n > 0) done += (size_t)n;
        else if (n < 0 && errno == EINTR) continue;
        else { saved = errno ? errno : EIO; break; }
    }
    if (fd >= 0 && close(fd) && !saved) saved = errno;
    struct stat st;
    if (!saved && fstatat(directory, name, &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(st.st_mode)) saved = ELOOP;
    if (!saved && renameat(directory, temporary, directory, name)) saved = errno;
    if (saved) unlinkat(directory, temporary, 0);
    close(directory);
    if (saved) return luaL_error(L, "TEST_FILE_IO: %s", strerror(saved));
    return 0;
}

static int push_test_api(lua_State *L, Module *m) {
    if (!m->rt->test) return luaL_error(L, "TEST_MODE_REQUIRED");
    if (!m->test_host) return luaL_error(L, "TEST_CONTEXT_REQUIRED");
    if (m->test_api_ref != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, m->test_api_ref);
        return 1;
    }
    if (luaL_loadbufferx(L, (const char *)ws_test_lua, sizeof ws_test_lua - 1,
                         "@builtin/ws/test.lua", "t") != LUA_OK) return lua_error(L);
    static const luaL_Reg bridge[] = {
        {"phase", test_native_phase}, {"mark_failure", test_native_mark},
        {"now_ns", test_native_now}, {"remaining_ms", test_native_remaining},
        {"mock_import", test_native_mock}, {"write_file", test_native_write},
        {"begin_micro", test_native_micro_begin}, {"end_micro", test_native_micro_end},
        {"call_no_yield", test_native_no_yield}, {NULL, NULL}
    };
    lua_newtable(L);
    lua_pushlightuserdata(L, m);
    luaL_setfuncs(L, bridge, 1);
    push_module_api(L, m);
    lua_call(L, 2, 1);
    lua_pushvalue(L, -1);
    m->test_api_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 1;
}

