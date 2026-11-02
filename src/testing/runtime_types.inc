/* Test executor state, compiled only in the testing variant. */
struct TestContext {
    lua_State *control;
    int config_ref, spec_ref;
    const WsTestHooks *hooks;
    const char *file, *owner, *fingerprint, *directory;
    char host_name[128];
    bool collect, benchmark, active, done, boot_failed, cleanup_started, micro, setup, assertion_failed;
    unsigned nonyield, error_count, dropped_errors;
    uint64_t body_deadline, cleanup_deadline;
    char errors[32][1024];
    WsPayload result;
    const char *shared_names[256];
    size_t shared_leases[256], shared_count;
    WsNetStats net_baseline;
    WsBufStats buffer_baseline;
};

static uint64_t test_budget(TestContext *test, const char *name, uint64_t fallback);

static void test_error(Runtime *rt, const char *where, const char *error) {
    TestContext *test = rt->test;
    if (!test) return;
    if (test->error_count < 32) {
        snprintf(test->errors[test->error_count++], 1024, "%.127s: %.880s", where, error);
    } else ++test->dropped_errors;
}

static uint64_t clock_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static void test_warning(void *context, const char *message, int continued) {
    Module *m = context;
    /* Lua 5.5 luaE_warnerror emits a fixed five-part __gc diagnostic.
     * Ordinary business warnings, including a single string containing
     * "error in ", are not finalizer failures. */
    if (!m->warning_length)
        m->warning_stage = continued && !strcmp(message, "error in ") ? 1 : 0;
    else if (m->warning_stage == 1)
        m->warning_stage = continued && !strcmp(message, "__gc") ? 2 : 0;
    else if (m->warning_stage == 2)
        m->warning_stage = continued && !strcmp(message, " (") ? 3 : 0;
    else if (m->warning_stage == 3)
        m->warning_stage = continued ? 4 : 0;
    else if (m->warning_stage == 4)
        m->warning_stage = !continued && !strcmp(message, ")") ? 5 : 0;
    size_t available = sizeof m->warning - 1 - m->warning_length;
    size_t n = strlen(message);
    if (n > available) n = available;
    memcpy(m->warning + m->warning_length, message, n);
    m->warning_length += n;
    m->warning[m->warning_length] = 0;
    if (!continued) {
        if (m->warning_stage == 5) test_error(m->rt, "finalizer", m->warning);
        m->warning_length = 0;
        m->warning_stage = 0;
    }
}

