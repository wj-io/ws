/* Privileged same-process management. No network/parser logic lives here. */
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>

/* Internal regression counter, not a business or embedding API. Kept atomic
 * because independent runtimes may be hosted on different owner threads. */
static _Atomic size_t admin_live_jobs;
#ifndef WS_RUNTIME_TESTING
size_t ws_runtime_admin_jobs_live_for_testing(void) {
    return atomic_load_explicit(&admin_live_jobs, memory_order_relaxed);
}
#endif

static uint64_t admin_monotonic_ns(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time)) return 0;
    return (uint64_t)time.tv_sec * UINT64_C(1000000000) + (uint64_t)time.tv_nsec;
}

static bool admin_allowed(const Module *module) {
    /* This role is assigned only by the executable-relative built-in catalog,
     * never by a module name, source package or module.load option. */
    if (module->def->system_role == SYSTEM_TELNET_DEBUG ||
        module->def->system_role == SYSTEM_HTTP_DEBUG) return true;
    for (size_t i = 0; i < module->rt->admin_module_count; ++i)
        if (!strcmp(module->name, module->rt->admin_modules[i])) return true;
    return false;
}

static Module *admin_caller(lua_State *L) {
    Module *module = api_module(L);
    if (!admin_allowed(module)) luaL_error(L, "ADMIN_FORBIDDEN");
    return module;
}

static void admin_job_retain(AdminJob *job) { ++job->refs; }

static void admin_job_release(AdminJob *job) {
    if (!job || --job->refs) return;
    AdminJob **slot = &job->runtime->admin_jobs;
    while (*slot && *slot != job) slot = &(*slot)->next;
    if (*slot) *slot = job->next;
    ws_compiler_admin_clear(&job->compiled);
    ws_payload_clear(&job->debug_args);
    ws_payload_clear(&job->debug_result);
    free(job->data);
    (void)atomic_fetch_sub_explicit(&admin_live_jobs, 1, memory_order_relaxed);
    free(job);
}

/* A permanently failing allocator can prevent Lua from even entering a C
 * __gc method. Only after lua_close has finished can these userdata references
 * be retired safely: no surviving closure in that VM can use the old pointer.
 * Calls retain their own reference and may outlive either userdata owner. */
static void admin_vm_closed(Module *module) {
    AdminJob *job = module->rt->admin_jobs;
    while (job) {
        AdminJob *next = job->next;
        unsigned releases = 0;
        if (job->pending_live && job->pending_owner == module) {
            job->pending_live = false; job->pending_owner = NULL; ++releases;
        }
        if (job->print_live && job->print_owner == module) {
            job->print_live = false; job->print_owner = NULL; ++releases;
        }
        while (releases--) admin_job_release(job);
        job = next;
    }
}

static void admin_pending_release(AdminJob *job) {
    if (!job || !job->pending_live) return;
    job->pending_live = false; job->pending_owner = NULL;
    admin_job_release(job);
}

static void admin_call_release(Call *call) {
    if (!call->admin) return;
    AdminJob *job = call->admin;
    job->finished = true;
    ws_compiler_admin_clear(&job->compiled);
    free(job->data);
    job->data = NULL;
    admin_job_release(job);
    call->admin = NULL;
}

static void admin_error(AdminJob *job, const char *error) {
    if (!job->error[0]) copy_error(job->error, sizeof job->error, error);
}

static void *admin_allocate(void *context, void *pointer, size_t old, size_t size) {
    Module *module = context;
    size_t previous = pointer ? old : 0;
    size_t growth = size > previous ? size - previous : 0;
    for (AdminBudgetFrame *frame = module->admin_budget; frame; frame = frame->previous) {
        /* Reentry of the same job must not charge the same bytes twice. */
        bool seen = false;
        for (AdminBudgetFrame *inner = module->admin_budget; inner != frame; inner = inner->previous)
            if (inner->job == frame->job) { seen = true; break; }
        if (!seen && growth > frame->job->memory_limit - frame->job->growth) {
            frame->job->memory_failed = true;
            return NULL;
        }
    }
    /* Lua5.5 luaL_Buffer/external strings remember this function/context and
     * may call it much later, including during VM close after the request and
     * its Call have been freed. Module/backer storage remains valid then; no
     * request pointer is retained by a late external-string deallocation. */
    void *result = module->admin_allocator(module->admin_allocator_context, pointer, old, size);
    if (result && growth) {
        for (AdminBudgetFrame *frame = module->admin_budget; frame; frame = frame->previous) {
            bool seen = false;
            for (AdminBudgetFrame *inner = module->admin_budget; inner != frame; inner = inner->previous)
                if (inner->job == frame->job) { seen = true; break; }
            if (!seen) frame->job->growth += growth;
        }
    }
    return result;
}

static void admin_budget_enter(AdminBudgetFrame *frame, AdminJob *job) {
    Module *module = job->target;
    frame->module = module; frame->job = job;
    frame->allocator = lua_getallocf(module->L, &frame->allocator_context);
    frame->previous = module->admin_budget;
    frame->previous_running = module->rt->admin_running;
    if (!frame->previous) {
        assert(frame->allocator != admin_allocate);
        module->admin_allocator = frame->allocator;
        module->admin_allocator_context = frame->allocator_context;
    } else {
        assert(frame->allocator == admin_allocate && frame->allocator_context == module);
    }
    module->admin_budget = frame;
    module->rt->admin_running = job;
    lua_setallocf(module->L, admin_allocate, module);
}

static void admin_budget_leave(AdminBudgetFrame *frame) {
    Module *module = frame->module;
    assert(module->admin_budget == frame);
    lua_setallocf(module->L, frame->allocator, frame->allocator_context);
    module->admin_budget = frame->previous;
    module->rt->admin_running = frame->previous_running;
    void *restored;
    lua_Alloc allocator = lua_getallocf(module->L, &restored);
    assert(allocator == frame->allocator && restored == frame->allocator_context);
    assert(frame->previous || allocator != admin_allocate);
    (void)allocator; (void)restored;
}

static void admin_prepare_vm_close(Module *module) {
    assert(module->admin_budget == NULL);
    assert(lua_getallocf(module->L, NULL) != admin_allocate);
    (void)module;
}

static bool admin_same_vm(AdminJob *job, lua_State *L) {
    void *context;
    return job && lua_getallocf(L, &context) == admin_allocate && context == job->target;
}

static int admin_hook_count(Runtime *rt, lua_State *co) {
    Task *task = *(Task **)lua_getextraspace(co);
    return ((task && task->kind == K_ADMIN) || admin_same_vm(rt->admin_running, co)) ? 1000 : 0;
}

static int admin_hook(Runtime *rt, lua_State *L, lua_Debug *event) {
    AdminJob *job = rt->admin_running;
    if (!admin_same_vm(job, L)) return 0;
    if (job->memory_failed) admin_error(job, "ADMIN_MEMORY_LIMIT");
    if (runtime_clock_ms(rt) >= job->deadline) admin_error(job, "ADMIN_TIMEOUT");
    if (event->event == LUA_HOOKCOUNT) {
        unsigned count = (unsigned)lua_gethookcount(L);
        if (count > job->instruction_limit - job->instructions) job->instructions = job->instruction_limit;
        else job->instructions += count;
        if (job->instructions >= job->instruction_limit) admin_error(job, "ADMIN_INSTRUCTION_LIMIT");
    }
    if (job->error[0]) {
        /* Yield escapes even a Lua pcall loop; the scheduler then retires the
         * administrative task. A nested ordinary coroutine yields to its
         * parent, whose next count hook observes the same sticky abort. */
        if (event->event == LUA_HOOKCOUNT && lua_isyieldable(L)) {
            (void)lua_yield(L, 0);
            return 1;
        }
        luaL_error(L, "%s", job->error);
    }
    return 0;
}

/* A writer shared by print output and returned-value renderings. It never
 * calls tostring/metamethods, never allocates, and caps recursive table work. */
static void admin_write(AdminJob *job, const char *bytes, size_t size) {
    size_t available = job->capacity - job->used;
    if (size > available) { size = available; job->truncated = true; }
    if (size) memcpy(job->data + job->used, bytes, size);
    job->used += size;
}

static void admin_literal(AdminJob *job, const char *text) { admin_write(job, text, strlen(text)); }

/* Best-effort console tee, without a second render or a host stdio buffer.
 * O_NONBLOCK belongs to the open-file description (including dup'd fds): the
 * flag is changed only for this no-Lua/no-yield scope, then restored. This
 * cannot isolate concurrent external host writes to that same description.
 * A full/closed console disables the remainder of this job's echo; capture
 * and execution continue and are never retried because console I/O failed. */
static void admin_echo_print(AdminJob *job, const char *bytes, size_t size) {
    if (!job->echo_print || job->echo_stopped || !size) return;
    int fd = STDOUT_FILENO;
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) { job->echo_stopped = true; return; }
    bool changed = !(flags & O_NONBLOCK);
    if (changed && fcntl(fd, F_SETFL, flags | O_NONBLOCK)) {
        job->echo_stopped = true;
        return;
    }
    sigset_t blocked, previous, pending;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGPIPE);
    int code = pthread_sigmask(SIG_BLOCK, &blocked, &previous);
    if (code) {
        if (changed) (void)fcntl(fd, F_SETFL, flags);
        job->echo_stopped = true;
        return;
    }
    bool inspected = sigpending(&pending) == 0;
    bool consume_new = inspected && !sigismember(&previous, SIGPIPE) &&
                       !sigismember(&pending, SIGPIPE);
    bool broken_pipe = false;
    size_t offset = 0;
    /* Bound even EINTR storms and unexpectedly short device writes. */
    for (unsigned attempt = 0; inspected && offset < size && attempt < 256; ++attempt) {
        size_t count = size - offset;
        if (count > 16384) count = 16384;
        ssize_t written = write(fd, bytes + offset, count);
        if (written > 0) offset += (size_t)written;
        else if (written < 0 && errno == EINTR) continue;
        else { broken_pipe = written < 0 && errno == EPIPE; break; }
    }
    if (broken_pipe && consume_new && !sigpending(&pending) &&
        sigismember(&pending, SIGPIPE)) {
        /* Consume only the signal generated by our write, preserving a
         * previously pending/caller-blocked SIGPIPE and host disposition. */
        int signal_number;
        (void)sigwait(&blocked, &signal_number);
    }
    if (pthread_sigmask(SIG_SETMASK, &previous, NULL)) job->echo_stopped = true;
    if (changed && fcntl(fd, F_SETFL, flags)) job->echo_stopped = true;
    if (offset != size) job->echo_stopped = true;
}

static void admin_render(lua_State *L, int index, AdminJob *job, unsigned depth,
                          unsigned *items, const void **ancestors, bool quoted) {
    index = lua_absindex(L, index);
    if (job->used == job->capacity) { job->truncated = true; return; }
    int type = lua_type(L, index);
    char number[80];
    if (type == LUA_TSTRING) {
        size_t size;
        const char *bytes = lua_tolstring(L, index, &size);
        if (size > 4096) { size = 4096; job->truncated = true; }
        if (quoted) admin_literal(job, "\"");
        for (size_t i = 0; i < size && job->used < job->capacity; ++i) {
            unsigned char byte = (unsigned char)bytes[i];
            if (quoted && (byte < 32 || byte == 127 || byte == '\\' || byte == '"')) {
                int count = snprintf(number, sizeof number, "\\x%02x", byte);
                admin_write(job, number, (size_t)count);
            } else admin_write(job, bytes + i, 1);
        }
        if (quoted) admin_literal(job, "\"");
    } else if (type == LUA_TNUMBER) {
        int count = lua_isinteger(L, index) ?
            snprintf(number, sizeof number, "%" PRId64, (int64_t)lua_tointeger(L, index)) :
            snprintf(number, sizeof number, "%.17g", (double)lua_tonumber(L, index));
        if (count > 0) admin_write(job, number, (size_t)count);
    } else if (type == LUA_TBOOLEAN) admin_literal(job, lua_toboolean(L, index) ? "true" : "false");
    else if (type == LUA_TNIL) admin_literal(job, "nil");
    else if (type == LUA_TTABLE) {
        const void *identity = lua_topointer(L, index);
        for (unsigned i = 0; i < depth; ++i) if (ancestors[i] == identity) { admin_literal(job, "<cycle>"); return; }
        if (depth == 3 || *items >= 64) { job->truncated = true; admin_literal(job, "{...}"); return; }
        ancestors[depth] = identity;
        admin_literal(job, "{");
        unsigned count = 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            if (*items >= 64 || count == 64 || job->used == job->capacity) {
                job->truncated = true;
                lua_pop(L, 2);
                admin_literal(job, "...");
                break;
            }
            if (count++) admin_literal(job, ", ");
            ++*items;
            admin_render(L, -2, job, depth + 1, items, ancestors, true);
            admin_literal(job, "=");
            admin_render(L, -1, job, depth + 1, items, ancestors, true);
            lua_pop(L, 1);
        }
        admin_literal(job, "}");
    } else {
        admin_literal(job, "<"); admin_literal(job, lua_typename(L, type)); admin_literal(job, ">");
    }
}

static int admin_print_gc(lua_State *L) {
    AdminPrint *capture = lua_touserdata(L, 1);
    AdminJob *job = capture->job;
    capture->job = NULL;
    if (job && job->print_live) {
        job->print_live = false; job->print_owner = NULL;
        admin_job_release(job);
    }
    return 0;
}

static int admin_print(lua_State *L) {
    AdminPrint *capture = lua_touserdata(L, lua_upvalueindex(1));
    AdminJob *job = capture->job;
    if (!job || job->finished || !job->data) return 0;
    size_t first = job->used;
    luaL_checkstack(L, 16, "admin print");
    const void *ancestors[4];
    unsigned items = 0;
    int count = lua_gettop(L);
    if (count > 64) { count = 64; job->truncated = true; }
    for (int i = 1; i <= count; ++i) {
        if (i > 1) admin_literal(job, "\t");
        admin_render(L, i, job, 0, &items, ancestors, false);
    }
    admin_literal(job, "\n");
    job->output_length = job->used;
    /* Returned values share the capture buffer but never pass this tee. */
    admin_echo_print(job, job->data + first, job->used - first);
    return 0;
}

static int admin_task_entry(lua_State *L) {
    Task *task = *(Task **)lua_getextraspace(L);
    AdminJob *job = task->reply->admin;
    if (job->error[0]) return luaL_error(L, "%s", job->error);
    if (job->debug_tool) return debug_task_entry(L);
    char tag[128];
    snprintf(tag, sizeof tag, "=ws.admin/%" PRIu64 "/%" PRIu64, job->incarnation, job->request_id);
    int loaded = ws_loader_load_admin(L, task->module->loader, task->module->def->entry,
                            tag, (const char *)job->compiled.code, job->compiled.code_size,
                            (const char *)job->compiled.source_map, job->compiled.source_map_size);
    ws_compiler_admin_clear(&job->compiled);
    if (loaded != LUA_OK) return lua_error(L);
    int function = lua_gettop(L);
    lua_newtable(L);
    int environment = lua_gettop(L);
    lua_newtable(L);
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_setfield(L, -2, "__index");
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_setfield(L, -2, "__newindex");
    lua_pushliteral(L, "ws.admin environment"); lua_setfield(L, -2, "__metatable");
    lua_setmetatable(L, environment);
    AdminPrint *capture = lua_newuserdatauv(L, sizeof *capture, 0);
    capture->job = NULL;
    if (luaL_newmetatable(L, "ws.admin.print")) {
        lua_pushcfunction(L, admin_print_gc); lua_setfield(L, -2, "__gc");
    }
    lua_setmetatable(L, -2);
    admin_job_retain(job);
    job->print_owner = task->module;
    job->print_live = true;
    capture->job = job;
    lua_pushcclosure(L, admin_print, 1);
    /* Bypass __newindex: capture belongs only to this request's environment,
     * never the target VM's real global print function. */
    lua_pushliteral(L, "print"); lua_insert(L, -2); lua_rawset(L, environment);
    lua_pushvalue(L, environment);
    (void)lua_setupvalue(L, function, 1);
    lua_settop(L, function);
    lua_callk(L, 0, LUA_MULTRET, 0, task_entry_continue);
    return lua_gettop(L);
}

static void admin_finish(Task *task, int status, int count) {
    AdminJob *job = task->reply->admin;
    if (job->memory_failed) admin_error(job, "ADMIN_MEMORY_LIMIT");
    if (runtime_clock_ms(task->rt) >= job->deadline) admin_error(job, "ADMIN_TIMEOUT");
    if (status != LUA_OK && !job->error[0]) ws_fault_lua_error(task->co, job->error, sizeof job->error);
    if (job->debug_tool && !job->error[0]) {
        char error[256];
        if (count != 1 || !ws_payload_encode(task->co, lua_gettop(task->co), 1,
                   job->capacity, &job->debug_result, error, sizeof error))
            admin_error(job, "DEBUG_RESULT_INVALID");
    }
    if (job->debug_tool && job->error[0]) debug_failure(job->target,"invoke",job->request_id,task->id);
    if (!job->debug_tool && !job->error[0] && job->data) {
        if (!lua_checkstack(task->co, 16)) admin_error(job, "ADMIN_RESULT_MEMORY");
        else {
            const void *ancestors[4]; unsigned items = 0;
            int first = lua_gettop(task->co) - count + 1;
            if (count > 32) { count = 32; job->truncated = true; }
            for (int i = 0; i < count; ++i) {
                size_t index = job->values_count++;
                job->value_offsets[index] = job->used;
                admin_render(task->co, first + i, job, 0, &items, ancestors, true);
                job->value_lengths[index] = job->used - job->value_offsets[index];
            }
        }
    }
    job->finished = true;
    call_settle(task->reply, NULL);
    task->state = T_DONE;
}

static void admin_task_abandon(Task *task) {
    if (task->kind != K_ADMIN || !task->reply || !task->reply->admin) return;
    AdminJob *job = task->reply->admin;
    if (!job->finished) {
        admin_error(job, "ADMIN_CANCELLED");
        if (job->debug_tool) debug_failure(job->target,"cancel",job->request_id,task->id);
    }
    job->finished = true;
}

static void admin_cancel_poll(Task *task) {
    if (task->kind != K_ADMIN || task->state == T_DONE || !task->reply) return;
    AdminJob *job = task->reply->admin;
    if (task->module->incarnation != job->incarnation) admin_error(job, "MODULE_RESTARTED");
    else if (task->module->state != M_READY || task->module->fatal) admin_error(job, "MODULE_STOPPING");
    else if (task->reply->settled) admin_error(job, task->reply->error[0] ? task->reply->error : "ADMIN_CANCELLED");
    else if (runtime_clock_ms(task->rt) >= job->deadline) admin_error(job, "ADMIN_TIMEOUT");
    if (job->error[0]) {
        if (job->debug_tool) debug_failure(job->target,"invoke",job->request_id,task->id);
        job->finished = true;
        call_settle(task->reply, NULL);
        task->state = T_DONE;
    }
}

static int admin_push_result(lua_State *L, AdminJob *job) {
    lua_createtable(L, 0, 6);
    lua_pushboolean(L, !job->error[0]); lua_setfield(L, -2, "ok");
    lua_pushlstring(L, job->data ? job->data : "", job->data ? job->output_length : 0); lua_setfield(L, -2, "output");
    lua_createtable(L, (int)job->values_count, 0);
    for (size_t i = 0; i < job->values_count; ++i) {
        lua_pushlstring(L, job->data + job->value_offsets[i], job->value_lengths[i]);
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "values");
    if (job->error[0]) { lua_pushstring(L, job->error); lua_setfield(L, -2, "error"); }
    if (job->debug_tool && !job->error[0]) {
        ws_payload_decode(L, &job->debug_result); lua_setfield(L, -2, "data");
    }
    lua_pushboolean(L, job->truncated); lua_setfield(L, -2, "truncated");
    lua_pushinteger(L, (lua_Integer)job->incarnation); lua_setfield(L, -2, "incarnation");
    return 1;
}

static int admin_result_protected(lua_State *L) { return admin_push_result(L, lua_touserdata(L, 1)); }

static int admin_continue(lua_State *L, int status, lua_KContext context) {
    (void)status; (void)context;
    Task *task = *(Task **)lua_getextraspace(L);
    Call *call = task->completed;
    if (!call || !call->admin) return luaL_error(L, "INVALID_ADMIN_SESSION");
    AdminJob *job = call->admin;
    if (call->error[0]) { admin_error(job, call->error); job->finished = true; }
    lua_settop(L, 0);
    lua_pushcfunction(L, admin_result_protected); lua_pushlightuserdata(L, job);
    int result = lua_pcall(L, 1, 1, 0);
    task->completed = NULL;
    call_release(task->rt, call);
    if (result != LUA_OK) return lua_error(L);
    return 1;
}

static int admin_pending_gc(lua_State *L) {
    AdminPrint *pending = lua_touserdata(L, 1);
    AdminJob *job = pending->job;
    pending->job = NULL;
    admin_pending_release(job);
    return 0;
}

static size_t admin_option(lua_State *L, int options, const char *key, size_t fallback, size_t low, size_t high) {
    lua_pushstring(L, key); lua_rawget(L, options);
    lua_Integer value = lua_isnil(L, -1) ? (lua_Integer)fallback : luaL_checkinteger(L, -1);
    lua_pop(L, 1);
    if (value < 0 || (uint64_t)value < low || (uint64_t)value > high) luaL_error(L, "ADMIN_OPTIONS: %s out of range", key);
    return (size_t)value;
}

static bool admin_relative_path(const char *path) {
    if (!*path || *path == '/' || strchr(path, '\\')) return false;
    for (const char *part = path;;) {
        const char *slash = strchr(part, '/');
        size_t length = slash ? (size_t)(slash - part) : strlen(part);
        if (!length || (length == 1 && *part == '.') ||
            (length == 2 && !memcmp(part, "..", 2))) return false;
        if (!slash) return true;
        part = slash + 1;
    }
}

static bool admin_forbidden_file(const char *path) {
    size_t n = strlen(path);
    return (n >= 8 && (!strcmp(path + n - 8, ".test.ws") || !strcmp(path + n - 8, "_test.ws"))) ||
           (n >= 7 && !strcmp(path + n - 7, ".gen.ws"));
}

/* Rooted openat traversal never follows a symlink or reads a FIFO/device. */
static char *admin_read_file(Runtime *rt, const char *name, size_t *size, char *error, size_t capacity) {
    const char *relative = name;
    size_t root_length = strlen(rt->admin_script_root), length = strlen(name);
    if (*relative == '/') {
        if (strncmp(relative, rt->admin_script_root, root_length) ||
            (root_length > 1 && relative[root_length] != '/')) goto invalid;
        relative += root_length; if (*relative == '/') ++relative;
    }
    if (!*relative || length >= PATH_MAX || !admin_relative_path(relative)) goto invalid;
    length = strlen(relative);
    if (length < 3 || strcmp(relative + length - 3, ".ws") ||
        admin_forbidden_file(relative) ||
        (length >= 5 && !strcmp(relative + length - 5, ".d.ws"))) goto invalid;
    char path[PATH_MAX]; snprintf(path, sizeof path, "%s", relative);
    int directory = open(rt->admin_script_root, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (directory < 0) goto io_error;
    char *part = path;
    for (;;) {
        char *slash = strchr(part, '/');
        if (!slash) break;
        *slash = 0;
        int next = openat(directory, part, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        int saved = errno; close(directory); errno = saved;
        if (next < 0) goto io_error;
        directory = next; part = slash + 1;
    }
    int file = openat(directory, part, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    int saved = errno; close(directory); errno = saved;
    if (file < 0) goto io_error;
    struct stat st;
    if (fstat(file, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > 65536) {
        close(file); goto invalid;
    }
    size_t bytes = (size_t)st.st_size;
    char *source = malloc(bytes + 1);
    if (!source) { close(file); snprintf(error, capacity, "OUT_OF_MEMORY"); return NULL; }
    size_t offset = 0;
    while (offset < bytes) {
        ssize_t count = read(file, source + offset, bytes - offset);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { free(source); close(file); goto invalid; }
        offset += (size_t)count;
    }
    char extra;
    ssize_t count;
    do count = read(file, &extra, 1); while (count < 0 && errno == EINTR);
    close(file);
    if (count != 0) { free(source); goto invalid; }
    source[bytes] = 0; *size = bytes;
    return source;
invalid:
    snprintf(error, capacity, "ADMIN_SCRIPT_FILE: expected an ordinary .ws file under admin_script_root (<=64KiB)");
    return NULL;
io_error:
    snprintf(error, capacity, "ADMIN_SCRIPT_FILE: %s", strerror(errno));
    return NULL;
}

static int admin_exec(lua_State *L, bool file, bool debug) {
    char tool_name[65]="", command_name[65]="";
    if (debug) {
        const char *n=luaL_checkstring(L,2), *c=luaL_checkstring(L,3);
        if (!*n || strlen(n)>64 || strlen(n)!=lua_rawlen(L,2) ||
            !*c || strlen(c)>64 || strlen(c)!=lua_rawlen(L,3)) return luaL_error(L,"DEBUG_NAME");
        snprintf(tool_name,sizeof tool_name,"%s",n);snprintf(command_name,sizeof command_name,"%s",c);
        luaL_checktype(L,4,LUA_TTABLE);
        if (lua_isnoneornil(L,5)) lua_newtable(L); else lua_pushvalue(L,5);
        lua_replace(L,3);
    }
    Module *caller = admin_caller(L);
    test_wait_guard(L, caller);
    Task *waiter = api_task(L, caller);
    if (!lua_isyieldable(L)) return luaL_error(L, "NOT_YIELDABLE: admin.exec");
    const char *target_name = checked_name(L, 1);
    Module *target = find_module(caller->rt, target_name);
    if (!target) return luaL_error(L, "NO_INSTANCE");
    if (target->state != M_READY || target->fatal) return luaL_error(L, "MODULE_NOT_READY");
    /* Preserve this identity before any options/userdata allocation can run
     * a finalizer and reenter management to replace the target VM. */
    uint64_t target_incarnation = target->incarnation;
    if (target->active >= target->def->max_active || caller->sessions >= caller->def->max_sessions)
        return luaL_error(L, "BACKPRESSURE: admin task");
    luaL_checktype(L, 2, LUA_TSTRING);
    size_t source_size=0; const char *source = debug ? "" : lua_tolstring(L, 2, &source_size);
    if (source_size > (file ? PATH_MAX - 1 : 65536) || (file && memchr(source, 0, source_size)))
        return luaL_error(L, "ADMIN_SOURCE_LIMIT");
    if (lua_isnoneornil(L, 3)) { lua_settop(L, 2); lua_newtable(L); }
    luaL_checktype(L, 3, LUA_TTABLE);
    if (lua_getmetatable(L, 3)) return luaL_error(L, "ADMIN_OPTIONS: plain table required");
    lua_pushnil(L);
    while (lua_next(L, 3)) {
        size_t key_size = 0;
        const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &key_size) : NULL;
        if (!key || strlen(key) != key_size || (strcmp(key, "timeout_ms") && strcmp(key, "instruction_limit") &&
            strcmp(key, "max_output_bytes") && strcmp(key, "memory_limit_bytes") &&
            strcmp(key, "echo_print") && strcmp(key, "expected_incarnation") &&
            !(debug && !strcmp(key,"confirmed"))))
            return luaL_error(L, "ADMIN_OPTIONS: unknown option");
        lua_pop(L, 1);
    }
    size_t timeout = admin_option(L, 3, "timeout_ms", 1000, 1, 60000);
    size_t instructions = admin_option(L, 3, "instruction_limit", 1000000, 1000, 100000000);
    size_t output = admin_option(L, 3, "max_output_bytes", 65536, 1024, 1048576);
    size_t memory = admin_option(L, 3, "memory_limit_bytes", 8388608, 65536, 67108864);
    lua_getfield(L, 3, "echo_print");
    if (!lua_isnil(L, -1)) luaL_checktype(L, -1, LUA_TBOOLEAN);
    bool echo_print = lua_toboolean(L, -1);
    lua_pop(L, 1);
    lua_getfield(L, 3, "expected_incarnation");
    if (debug && lua_isnil(L,-1)) return luaL_error(L,"DEBUG_EXPECTED_INCARNATION_REQUIRED");
    if (!lua_isnil(L, -1)) {
        lua_Integer expected = luaL_checkinteger(L, -1);
        if (expected < 1) return luaL_error(L, "ADMIN_OPTIONS: expected_incarnation");
        if ((uint64_t)expected != target_incarnation)
            return luaL_error(L, "ADMIN_INSTANCE_CHANGED");
    }
    lua_pop(L, 1);
    AdminPrint *pending = lua_newuserdatauv(L, sizeof *pending, 0);
    pending->job = NULL;
    if (luaL_newmetatable(L, "ws.admin.pending")) { lua_pushcfunction(L, admin_pending_gc); lua_setfield(L, -2, "__gc"); }
    lua_setmetatable(L, -2);
    AdminJob *job = calloc(1, sizeof *job);
    if (!job) return luaL_error(L, "OUT_OF_MEMORY");
    job->refs = 1; job->runtime = caller->rt;
    job->pending_owner = caller; job->pending_live = true;
    job->next = caller->rt->admin_jobs; caller->rt->admin_jobs = job;
    (void)atomic_fetch_add_explicit(&admin_live_jobs, 1, memory_order_relaxed);
    pending->job = job;
    job->target = target; job->incarnation = target_incarnation;
    job->echo_print = echo_print;
    job->debug_tool=debug;
    if (debug) {
        snprintf(job->debug_name,sizeof job->debug_name,"%s",tool_name);
        snprintf(job->debug_command,sizeof job->debug_command,"%s",command_name);
        char issue[256];
        lua_getfield(L,3,"confirmed");
        if (!lua_isnil(L,-1)) luaL_checktype(L,-1,LUA_TBOOLEAN);
        lua_pushboolean(L,lua_toboolean(L,-1));lua_remove(L,-2);
        /* Arguments and confirmation become a bounded immutable request snapshot. */
        lua_pushvalue(L,4);lua_insert(L,-2);
        if (!ws_payload_encode(L,lua_gettop(L)-1,2,65536,&job->debug_args,issue,sizeof issue))
            return luaL_error(L,"DEBUG_ARGUMENT_LIMIT");
        lua_pop(L,2);
    }
    job->memory_limit = memory; job->instruction_limit = instructions; job->capacity = output;
    job->data = malloc(output);
    if (!job->data) return luaL_error(L, "OUT_OF_MEMORY");
    if (caller->rt->admin_next_request == INT64_MAX) return luaL_error(L, "ADMIN_REQUEST_EXHAUSTED");
    job->request_id = ++caller->rt->admin_next_request;
    char name[128]; snprintf(name, sizeof name, "%" PRIu64 "/%" PRIu64 "/console.ws", job->incarnation, job->request_id);
    char error[1024]; char *file_source = NULL;
    if (file) {
        file_source = admin_read_file(caller->rt, source, &source_size, error, sizeof error);
        if (!file_source) admin_error(job, error);
        else source = file_source;
    }
    if (!debug && !job->error[0] && ws_compiler_compile_admin(name, source, source_size, &job->compiled, error, sizeof error)) admin_error(job, error);
    free(file_source);
    if (!job->error[0] && (target->incarnation != job->incarnation || target->state != M_READY || target->fatal)) admin_error(job, "MODULE_STOPPING");
    if (job->error[0]) {
        if (job->debug_tool) debug_failure(job->target,"prepare",job->request_id,0);
        job->finished = true;
        admin_push_result(L, job);
        pending->job = NULL; admin_pending_release(job);
        return 1;
    }
    Call *call = calloc(1, sizeof *call);
    if (!call) return luaL_error(L, "OUT_OF_MEMORY");
    if (caller->rt->next_call == UINT64_MAX) { free(call); return luaL_error(L, "SESSION_EXHAUSTED"); }
    call->id = ++caller->rt->next_call;
    call->source = caller; call->source_incarnation = caller->incarnation;
    call->destination = target; call->destination_incarnation = target->incarnation;
    call->refs = 1; call->admin = job; admin_job_retain(job);
    call->next = caller->rt->calls; caller->rt->calls = call;
    job->deadline = deadline_after(runtime_clock_ms(caller->rt), timeout);
    AdminBudgetFrame budget;
    admin_budget_enter(&budget, job);
    Task *task = new_task(target, K_ADMIN, NULL, call, LUA_NOREF, false, LUA_NOREF, 0);
    admin_budget_leave(&budget);
    if (!task) {
        if (job->debug_tool) debug_failure(job->target,"prepare",job->request_id,0);
        admin_error(job, job->memory_failed ? "ADMIN_MEMORY_LIMIT" : "OUT_OF_MEMORY");
        job->finished = true;
        call_release(caller->rt, call);
        admin_push_result(L, job);
        pending->job = NULL; admin_pending_release(job);
        return 1;
    }
    ++call->refs;
    call->waiter = waiter;
    waiter->waiting = call; waiter->state = T_RPC; waiter->deadline = job->deadline;
    ++caller->sessions;
    pending->job = NULL; admin_pending_release(job);
    lua_settop(L, 0);
    return lua_yieldk(L, 0, 0, admin_continue);
}

static int admin_exec_api(lua_State *L) { return admin_exec(L, false, false); }
static int admin_exec_file_api(lua_State *L) { return admin_exec(L, true, false); }

typedef struct AdminSnapshot {
    char name[128], definition[96], failure[2048], restart_error[2048], shutdown_error[2048];
    uint64_t incarnation, number, task_cpu_ns, sampled_at_ns, generation;
    enum ModuleState state;
    size_t active, queued, mq_bytes, sessions, heap;
    WsBufStats buffers;
    WsNetStats net;
    bool desired, restart_pending, shutdown_pending, metrics, cpu_available;
} AdminSnapshot;

static void admin_snapshot(Module *module, AdminSnapshot *out, uint64_t now) {
    memset(out, 0, sizeof *out);
    snprintf(out->name, sizeof out->name, "%s", module->name);
    snprintf(out->definition, sizeof out->definition, "%s", module->def->name);
    snprintf(out->failure, sizeof out->failure, "%s", module->failure);
    snprintf(out->restart_error, sizeof out->restart_error, "%s", module->restart_error);
    snprintf(out->shutdown_error,sizeof out->shutdown_error,"%s",module->shutdown_error);
    out->shutdown_pending=module->shutdown_pending;
    out->state = module->state; out->incarnation = module->incarnation; out->number = module->number;
    out->active = module->active; out->queued = module->mq.count; out->mq_bytes = module->mq.bytes;
    out->sessions = module->sessions; out->desired = module->desired; out->restart_pending = module->restart_pending;
    out->generation = module->rt->stats_generation; out->metrics = module->rt->stats_enabled;
    if (!out->metrics) return;
    out->sampled_at_ns = now; out->task_cpu_ns = module->task_cpu_ns;
    out->cpu_available = module->cpu_seen && module->cpu_available;
    if (module->L) out->heap = (size_t)lua_gc(module->L, LUA_GCCOUNT) * 1024 + (size_t)lua_gc(module->L, LUA_GCCOUNTB);
    ws_buf_pool_stats(module->rt->buffers, module->buffers, &out->buffers);
    ws_net_stats(module->rt->net, module->incarnation, &out->net);
}

static void admin_push_snapshot(lua_State *L, const AdminSnapshot *s) {
    lua_createtable(L, 0, 24);
#define ADMIN_TEXT(key, value) do { lua_pushstring(L, value); lua_setfield(L, -2, key); } while (0)
#define ADMIN_NUMBER(key, value) do { lua_pushinteger(L, (lua_Integer)(value)); lua_setfield(L, -2, key); } while (0)
#define ADMIN_BOOL(key, value) do { lua_pushboolean(L, value); lua_setfield(L, -2, key); } while (0)
    ADMIN_TEXT("name", s->name); ADMIN_TEXT("definition", s->definition); ADMIN_TEXT("state", state_name(s->state));
    ADMIN_NUMBER("number", s->number); ADMIN_NUMBER("incarnation", s->incarnation); ADMIN_NUMBER("active", s->active);
    ADMIN_NUMBER("queued", s->queued); ADMIN_NUMBER("mq_charged_bytes", s->mq_bytes); ADMIN_NUMBER("sessions", s->sessions);
    ADMIN_BOOL("desired", s->desired); ADMIN_BOOL("restart_pending", s->restart_pending);
    ADMIN_BOOL("stats_enabled", s->metrics); ADMIN_NUMBER("stats_generation", s->generation);
    if (s->failure[0]) ADMIN_TEXT("failure", s->failure);
    if (s->restart_error[0]) ADMIN_TEXT("restart_error", s->restart_error);
    ADMIN_BOOL("shutdown_pending",s->shutdown_pending);
    if (s->shutdown_error[0]) ADMIN_TEXT("shutdown_error",s->shutdown_error);
    if (s->metrics) {
        ADMIN_NUMBER("lua_heap_bytes", s->heap); ADMIN_NUMBER("buffer_charged_bytes", s->buffers.owner_bytes);
        ADMIN_NUMBER("buffer_views", s->buffers.owner_views); ADMIN_NUMBER("buffer_pins", s->buffers.owner_pins);
        ADMIN_NUMBER("net_sockets", s->net.sockets); ADMIN_NUMBER("net_pending", s->net.pending);
        ADMIN_NUMBER("net_write_bytes", s->net.write_bytes); ADMIN_NUMBER("task_cpu_ns", s->task_cpu_ns);
        ADMIN_BOOL("cpu_available", s->cpu_available); ADMIN_NUMBER("sampled_at_ns", s->sampled_at_ns);
    }
#undef ADMIN_TEXT
#undef ADMIN_NUMBER
#undef ADMIN_BOOL
}

static int admin_modules_api(lua_State *L) {
    Runtime *rt = admin_caller(L)->rt;
    size_t count;
    AdminSnapshot *snapshots;
    for (;;) {
        count = rt->instance_count;
        if (count > SIZE_MAX / sizeof(AdminSnapshot)) return luaL_error(L, "OUT_OF_MEMORY");
        snapshots = lua_newuserdatauv(L, (count ? count : 1) * sizeof *snapshots, 0);
        /* Allocation can run a finalizer which synchronously starts another
         * module. Grow before capture instead of silently omitting it. */
        if (rt->instance_count <= count) break;
        lua_pop(L, 1);
    }
    uint64_t now = rt->stats_enabled ? admin_monotonic_ns() : 0;
    size_t used = 0;
    for (Module *module = rt->modules; module && used < count; module = module->next)
        admin_snapshot(module, &snapshots[used++], now);
    lua_createtable(L, (int)used, 0);
    for (size_t i = 0; i < used; ++i) { admin_push_snapshot(L, &snapshots[i]); lua_rawseti(L, -2, (lua_Integer)i + 1); }
    return 1;
}

static int admin_status_api(lua_State *L) {
    Runtime *rt = admin_caller(L)->rt;
    Module *target = find_module(rt, checked_name(L, 1));
    if (!target) { lua_pushnil(L); return 1; }
    AdminSnapshot *snapshot = lua_newuserdatauv(L, sizeof *snapshot, 0);
    admin_snapshot(target, snapshot, rt->stats_enabled ? admin_monotonic_ns() : 0);
    admin_push_snapshot(L, snapshot);
    return 1;
}

static int admin_set_stats_api(lua_State *L) {
    Module *caller = admin_caller(L);
    test_async_guard(L, caller);
    Runtime *rt = caller->rt;
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    bool enabled = lua_toboolean(L, 1);
    if (enabled && !rt->stats_enabled) {
        if (rt->stats_generation == INT64_MAX) return luaL_error(L, "ADMIN_STATS_GENERATION_EXHAUSTED");
        ++rt->stats_generation; rt->stats_started_at_ns = admin_monotonic_ns();
        uint64_t ignored;
        rt->stats_cpu_available = admin_thread_cpu(&ignored);
        for (Module *module = rt->modules; module; module = module->next) {
            module->task_cpu_ns = 0;
            module->cpu_available = rt->stats_cpu_available;
            module->cpu_seen = true;
        }
    }
    rt->stats_enabled = enabled;
    lua_pushboolean(L, enabled);
    return 1;
}

static int admin_stats_status_api(lua_State *L) {
    Runtime *rt = admin_caller(L)->rt;
    lua_createtable(L, 0, 3);
    lua_pushboolean(L, rt->stats_enabled); lua_setfield(L, -2, "enabled");
    lua_pushinteger(L, (lua_Integer)rt->stats_generation); lua_setfield(L, -2, "generation");
    lua_pushinteger(L, (lua_Integer)rt->stats_started_at_ns); lua_setfield(L, -2, "started_at_ns");
    return 1;
}

/* The API never yields or borrows another VM's Lua objects. Only immutable
 * wire bytes survive completion; failed serialization cannot leave hooks on. */
static int admin_profile_impl(lua_State *L) {
    Module *caller = admin_caller(L);
    test_async_guard(L, caller);
    Runtime *rt = caller->rt;
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "op");
    const char *op = luaL_checkstring(L, -1);
    if (rt->web_profile && rt->web_profile->reason[0] && runtime_clock_ms(rt) >= rt->web_profile->expires)
        web_profile_clear(rt);
    if (!strcmp(op, "start")) {
        lua_getfield(L, 1, "duration_ms");
        lua_Integer duration = luaL_checkinteger(L, -1);
        if (duration < 100 || duration > 1000000) return luaL_error(L, "PROFILE_DURATION: expected 100..1000000ms");
        lua_getfield(L, 1, "instance");
        size_t length;
        const char *name = luaL_checklstring(L, -1, &length);
        if (!length || length > 127 || strlen(name) != length) return luaL_error(L, "PROFILE_TARGET");
        Module *target = find_module(rt, name);
        lua_getfield(L, 1, "expected_incarnation");
        lua_Integer incarnation = luaL_checkinteger(L, -1);
        if (incarnation < 1 || incarnation > INT64_C(9007199254740991)) return luaL_error(L, "PROFILE_INCARNATION");
        if (!target) return luaL_error(L, "NO_INSTANCE");
        if (target->incarnation != (uint64_t)incarnation) return luaL_error(L, "ADMIN_INSTANCE_CHANGED");
        if (!target->L || target->state != M_READY || target->closing) return luaL_error(L, "MODULE_NOT_READY");
        if (rt->profiler || (rt->web_profile && !rt->web_profile->reason[0])) return luaL_error(L, "PROFILE_BUSY");
        if (ws_debugger_connected(rt->debugger)) return luaL_error(L, "DAP_ACTIVE");
        if (rt->next_web_profile >= UINT64_C(9007199254740991)) return luaL_error(L, "PROFILE_ID_EXHAUSTED");
        lua_getfield(L, 1, "function_metrics");
        if (!lua_isnil(L, -1) && !lua_isboolean(L, -1)) return luaL_error(L, "PROFILE_METRICS_OPTION");
        bool function_metrics = lua_isnil(L, -1) || lua_toboolean(L, -1);
        WebProfile *session = calloc(1, sizeof *session);
        if (!session) return luaL_error(L, "PROFILE_OUT_OF_MEMORY");
        session->control = lua_newstate(web_profile_allocate, session, 0);
        if (!session->control) { free(session); return luaL_error(L, "PROFILE_OUT_OF_MEMORY"); }
        lua_atpanic(session->control, ws_fault_lua_panic);
        session->target = target; session->incarnation = (uint64_t)incarnation;
        session->id = ++rt->next_web_profile; session->duration = (unsigned)duration;
        session->pending = true; session->function_metrics = function_metrics;
        web_profile_clear(rt);
        rt->web_profile = session;
    } else if (strcmp(op, "status") && strcmp(op, "stop") && strcmp(op, "result"))
        return luaL_error(L, "PROFILE_OPERATION");
    WebProfile *session = rt->web_profile;
    if (strcmp(op, "start")) {
        lua_getfield(L, 1, "id");
        if (!lua_isnil(L, -1)) {
            lua_Integer id = luaL_checkinteger(L, -1);
            if (!session || id < 1 || session->id != (uint64_t)id) return luaL_error(L, "PROFILE_NOT_FOUND");
        } else if (strcmp(op, "status")) return luaL_error(L, "PROFILE_ID_REQUIRED");
    }
    if (session && !strcmp(op, "stop") && !session->reason[0]) web_profile_finish(rt, "STOPPED");
    lua_newtable(L);
    lua_pushstring(L, !session ? "idle" : !session->reason[0] ? "collecting" : session->error[0] ? "failed" : "complete");
    lua_setfield(L, -2, "state");
    if (!session) return 1;
    lua_pushinteger(L, (lua_Integer)session->id); lua_setfield(L, -2, "id");
    lua_pushstring(L, session->target->name); lua_setfield(L, -2, "instance");
    lua_pushinteger(L, (lua_Integer)session->incarnation); lua_setfield(L, -2, "incarnation");
    lua_pushinteger(L, session->duration); lua_setfield(L, -2, "duration_ms");
    lua_pushboolean(L, session->function_metrics); lua_setfield(L, -2, "function_metrics");
    uint64_t now = clock_ms();
    uint64_t remaining = !session->reason[0] ? session->pending ? session->duration :
        session->deadline > now ? session->deadline - now : 0 : 0;
    lua_pushinteger(L, (lua_Integer)remaining); lua_setfield(L, -2, "remaining_ms");
    lua_pushstring(L, session->reason); lua_setfield(L, -2, "stop_reason");
    lua_pushstring(L, session->error); lua_setfield(L, -2, "error");
    if (!strcmp(op, "result") && session->result.count) {
        ws_payload_decode(L, &session->result);
        lua_getfield(L, -1, "profile"); lua_remove(L, -2);
        lua_setfield(L, -2, "profile");
    }
    return 1;
}

static int admin_profile_api(lua_State *L) {
    Module *caller = admin_caller(L);
    int arguments = lua_gettop(L);
    lua_pushlightuserdata(L, caller); lua_pushcclosure(L, admin_profile_impl, 1);
    lua_insert(L, 1);
    if (lua_pcall(L, arguments, 1, 0) == LUA_OK) return 1;
    /* HTTP owns request rejection diagnostics. Direct management callers use
     * a bounded native boundary; never record request text or raw errors. */
    Runtime *rt = caller->rt;
    if (caller->def->system_role != SYSTEM_HTTP_DEBUG) {
        uint64_t now = runtime_clock_ms(rt);
        if (rt->profile_request_failures < INT64_MAX) ++rt->profile_request_failures;
        if (!rt->profile_request_log_at || now >= rt->profile_request_log_at) {
            rt->profile_request_log_at = deadline_after(now, 1000);
            profile_request_error(caller,rt->profile_request_failures);
        }
    }
    return lua_error(L);
}

static int admin_runtime_info_api(lua_State *L) {
    (void)admin_caller(L);
    lua_createtable(L, 0, 7);
    lua_pushliteral(L, WS_RUNTIME_VERSION); lua_setfield(L, -2, "ws_version");
    lua_pushliteral(L, WS_LUA_BASE); lua_setfield(L, -2, "lua_base");
    lua_pushinteger(L, (lua_Integer)getpid()); lua_setfield(L, -2, "process_id");
    lua_pushboolean(L, false); lua_setfield(L, -2, "hot_update_supported");
    lua_pushliteral(L, "unavailable"); lua_setfield(L, -2, "hot_update_mode");
    lua_pushliteral(L, "ws-source-map-v1"); lua_setfield(L, -2, "source_map_kind");
    lua_pushboolean(L, true); lua_setfield(L, -2, "profiling_web_supported");
    lua_pushboolean(L, true); lua_setfield(L, -2, "profiling_metrics_supported");
    return 1;
}

static bool admin_thread_cpu(uint64_t *result) {
#ifdef CLOCK_THREAD_CPUTIME_ID
    struct timespec time;
    if (!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time)) {
        *result = (uint64_t)time.tv_sec * UINT64_C(1000000000) + (uint64_t)time.tv_nsec;
        return true;
    }
#endif
    *result = 0;
    return false;
}

static int admin_log_control(void *context, lua_State *L, int request) {
    Runtime *rt = context;
    lua_getfield(L, request, "op");
    const char *op = luaL_checkstring(L, -1);
    if (!strcmp(op, "reload") || !strcmp(op, "config_status")) {
        if (!strcmp(op, "reload")) {
            char error[1024];
            if (!ws_log_config_reload(rt->log_config, error, sizeof error)) return luaL_error(L, "%s", error);
        }
        lua_newtable(L);
        lua_pushboolean(L, 1); lua_setfield(L, -2, "ok");
        ws_log_config_push_state(L, rt->log_config); lua_setfield(L, -2, "result");
        return 1;
    }
    lua_pop(L, 1);
    return ws_log_control(L, rt->logger, request);
}

static int admin_log_api(lua_State *L) {
    Module *caller = admin_caller(L);
    test_async_guard(L, caller);
    luaL_checktype(L, 1, LUA_TTABLE);
    return admin_log_control(caller->rt, L, 1);
}

static const luaL_Reg admin_methods[] = {
    {"modules", admin_modules_api}, {"status", admin_status_api}, {"log", admin_log_api},
    {"exec", admin_exec_api}, {"exec_file", admin_exec_file_api},
    {"set_stats", admin_set_stats_api}, {"stats_status", admin_stats_status_api},
    {"cache_prune",admin_cache_prune_api},{"cache_status",admin_cache_status_api},
    {"profile", admin_profile_api}, {"runtime_info", admin_runtime_info_api}, {NULL, NULL}
};

static int push_admin_api(lua_State *L, Module *module) {
    if (!admin_allowed(module)) return luaL_error(L, "ADMIN_FORBIDDEN");
    lua_newtable(L); lua_pushlightuserdata(L, module); luaL_setfuncs(L, admin_methods, 1);
    lua_pushlightuserdata(L,module);lua_pushlightuserdata(L,module);lua_pushcclosure(L,admin_cache_prune_impl,1);
    lua_pushcclosure(L,admin_cache_prune_api,2);lua_setfield(L,-2,"cache_prune");
    return 1;
}

static void configure_admin(lua_State *L, Runtime *rt, int config) {
    snprintf(rt->admin_script_root, sizeof rt->admin_script_root, "%s", rt->config_directory);
    lua_getfield(L, config, "admin_script_root");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TSTRING);
        size_t root_size;
        const char *root = lua_tolstring(L, -1, &root_size);
        if (!root_size || root_size >= PATH_MAX || memchr(root, 0, root_size))
            luaL_error(L, "INVALID_CONFIG: admin_script_root");
        char joined[PATH_MAX];
        int length = snprintf(joined, sizeof joined, "%s%s%s", root[0] == '/' ? "" : rt->config_directory,
                              root[0] == '/' ? "" : "/", root);
        struct stat st;
        if (length < 0 || length >= PATH_MAX || !realpath(joined, rt->admin_script_root) ||
            stat(rt->admin_script_root, &st) || !S_ISDIR(st.st_mode)) luaL_error(L, "INVALID_CONFIG: admin_script_root");
    }
    lua_pop(L, 1);
    lua_getfield(L, config, "admin_modules");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); return; }
    luaL_checktype(L, -1, LUA_TTABLE);
    size_t count = lua_rawlen(L, -1);
    if (count > 128) luaL_error(L, "INVALID_CONFIG: at most128 admin_modules");
    rt->admin_modules = calloc(count ? count : 1, sizeof *rt->admin_modules);
    if (!rt->admin_modules) luaL_error(L, "OUT_OF_MEMORY");
    int list = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, list)) {
        if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || (uint64_t)lua_tointeger(L, -2) > count)
            luaL_error(L, "INVALID_CONFIG: admin_modules must be an array");
        lua_pop(L, 1);
    }
    for (size_t i = 0; i < count; ++i) {
        lua_rawgeti(L, list, (lua_Integer)i + 1);
        const char *name = checked_name(L, -1);
        char base[96]; uint64_t number;
        if (strchr(name, '#') ? !number_from_name(name, base, sizeof base, &number) : !valid_definition_name(name))
            luaL_error(L, "INVALID_CONFIG: exact admin module required");
        for (size_t j = 0; j < rt->admin_module_count; ++j)
            if (!strcmp(name, rt->admin_modules[j])) luaL_error(L, "INVALID_CONFIG: duplicate admin module");
        char *copy = strdup(name);
        if (!copy) luaL_error(L, "OUT_OF_MEMORY");
        rt->admin_modules[rt->admin_module_count++] = copy;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}
