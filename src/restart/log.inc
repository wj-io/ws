/* Owner-thread lifecycle diagnostics use an isolated protected state. They
 * must remain available after a business VM has failed or has been destroyed,
 * and must not change Runtime.errors for recoverable restart failures. */
typedef struct LifecycleLogRecord {
    Module *module;
    const char *phase, *error;
    uint64_t old_incarnation, new_incarnation;
    const char *target;
    const char *operation;
    uint64_t task_id,failures;
} LifecycleLogRecord;

static int lifecycle_log_context(lua_State *L, void *context, WsLogContext *out) {
    (void)L;
    LifecycleLogRecord *record = context;
    out->moduleid = record->module->name;
    out->incarnation = record->new_incarnation ? record->new_incarnation : record->old_incarnation;
    out->task_id = record->task_id;
    out->file = "<lifecycle>";
    out->line = 0;
    return 1;
}

static int lifecycle_log_protected(lua_State *L) {
    LifecycleLogRecord *record = lua_touserdata(L, 1);
    Module *m = record->module;
    luaL_checkstack(L,32,"module failure log");
    ws_log_push_api(L, m->rt->logger, NULL, lifecycle_log_context, record);
    lua_getfield(L, -1, "error");
    lua_remove(L, -2);
    lua_pushliteral(L, "ws.module");
    lua_pushliteral(L, "module"); lua_pushstring(L, m->name);
    lua_pushliteral(L, "definition"); lua_pushstring(L, m->def->name);
    lua_pushliteral(L, "instance_number"); lua_pushinteger(L, (lua_Integer)m->number);
    lua_pushliteral(L, "phase"); lua_pushstring(L, record->phase);
    lua_pushliteral(L, "old_incarnation"); lua_pushinteger(L, (lua_Integer)record->old_incarnation);
    lua_pushliteral(L, "new_incarnation"); lua_pushinteger(L, (lua_Integer)record->new_incarnation);
    lua_pushliteral(L, "error"); lua_pushstring(L, record->error);
    int arguments = 15;
    if (record->target) {
        lua_pushliteral(L,"operation"); lua_pushstring(L,record->operation?record->operation:"module.load");
        lua_pushliteral(L,"target"); lua_pushstring(L,record->target);
        lua_pushliteral(L,"code"); lua_pushstring(L,record->error);
        arguments += 6;
    }
    if(record->failures){lua_pushliteral(L,"failures");lua_pushinteger(L,(lua_Integer)record->failures);arguments+=2;}
    lua_call(L, arguments, 2);
    /* false is an intentional configured filter. nil,error is a sink failure. */
    if (lua_isnil(L, -2)) return lua_error(L);
    return 0;
}

static void lifecycle_write(LifecycleLogRecord *record) {
    Module *m = record->module;
    /* runtime_new_state keeps its allocator context until Runtime destruction,
     * including external-string frees during this state's complete lua_close. */
    lua_State *L = runtime_new_state(m->rt);
    bool written = false;
    if (L) {
        lua_pushcfunction(L, lifecycle_log_protected);
        lua_pushlightuserdata(L, record);
        written = lua_pcall(L, 1, 0, 0) == LUA_OK;
        lua_close(L);
    }
    if (!written) {
        char message[4096];
        int length = snprintf(message, sizeof message,
            "[ws.error phase=%s module=%s target=%s instance_number=%" PRIu64
            " old_incarnation=%" PRIu64 " new_incarnation=%" PRIu64 " log_delivery_failed=true] ",
            record->phase, m->name, record->target ? record->target : "<none>", m->number,
            record->old_incarnation, record->new_incarnation);
        size_t used = length > 0 && (size_t)length < sizeof message - 2 ? (size_t)length : 0;
        for (const unsigned char *p = (const unsigned char *)record->error; *p && used + 5 < sizeof message; ++p) {
            if (*p == '\n' || *p == '\r' || *p == '\t' || *p == '\\') {
                message[used++] = '\\';
                message[used++] = *p == '\n' ? 'n' : *p == '\r' ? 'r' : *p == '\t' ? 't' : '\\';
            } else if (*p < 32 || *p == 127) {
                static const char hex[] = "0123456789abcdef";
                message[used++] = '\\'; message[used++] = 'x';
                message[used++] = hex[*p >> 4]; message[used++] = hex[*p & 15];
            } else message[used++] = (char)*p;
        }
        message[used++] = '\n';
        ws_fault_write(message, used);
    }
}

static void lifecycle_error(Module *m, const char *phase, const char *error,
                            uint64_t old_incarnation, uint64_t new_incarnation) {
    LifecycleLogRecord record = {.module=m, .phase=phase ? phase : "unknown",
        .error=error ? error : "unknown error", .old_incarnation=old_incarnation,
        .new_incarnation=new_incarnation};
    lifecycle_write(&record);
}

static void load_request_error(Module *m, const char *target, const char *code, uint64_t task_id) {
    LifecycleLogRecord record = {.module=m, .phase="load", .error=code,
        .old_incarnation=m->incarnation, .new_incarnation=m->incarnation,
        .target=target, .task_id=task_id};
    lifecycle_write(&record);
}

static void start_request_error(Module *m,const char *target,const char *code,uint64_t task_id){
    if(m->start_failures<INT64_MAX)++m->start_failures;
    uint64_t now=runtime_clock_ms(m->rt);
    if(m->start_log_at && now<m->start_log_at)return;
    m->start_log_at=deadline_after(now,1000);
    LifecycleLogRecord record={.module=m,.phase="start",.error=code,.failures=m->start_failures,
        .old_incarnation=m->incarnation,.new_incarnation=m->incarnation,
        .target=target,.operation="module.start",.task_id=task_id};
    lifecycle_write(&record);
}

static void profile_request_error(Module *m, uint64_t failures) {
    LifecycleLogRecord record = {.module=m,.phase="profile.request",.error="PROFILE_REQUEST_FAILED",
        .target=m->name,.operation="admin.profile",.failures=failures,
        .old_incarnation=m->incarnation,.new_incarnation=m->incarnation};
    lifecycle_write(&record);
}
