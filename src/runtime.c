#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "runtime.h"
#include "compiler/compiler.h"
#include "loader/loader.h"
#include "lualib/library.h"
#include "message/codec.h"
#include "buffer/bytebuf.h"
#include "net/net.h"
#include "extension/io_dispatch.h"
#include "native/library.h"
#include "shared/shared.h"
#include "log/log.h"
#include "log/section_config.h"
#include "debugger/debugger.h"
#include "diagnostics/fault.h"
#include "diagnostics/debug_signal.h"
#include "conf/conf.h"
#include "diagnostics/profiler.h"
#include "diagnostics/monitor.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "ws_build.h"
#include <errno.h>
#include <assert.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

typedef struct Runtime Runtime;
typedef struct Definition Definition;
typedef struct Module Module;
typedef struct Task Task;
typedef struct Call Call;
typedef struct Message Message;
typedef struct NativeInvocation NativeInvocation;
typedef struct RestartJob RestartJob;
typedef struct RestartSource RestartSource;
typedef struct DebugSnapshot DebugSnapshot;
typedef struct CachePruneJob CachePruneJob;
#ifdef WS_RUNTIME_TESTING
typedef struct TestContext TestContext;
#endif

enum ModuleState { M_CREATED, M_LOADING, M_STARTING, M_READY, M_QUIESCING, M_CLOSED, M_FAILED };
enum TaskState { T_READY, T_RUNNING, T_RPC, T_SLEEP, T_NET, T_WCP, T_LOAD, T_CACHE, T_DONE };
enum TaskKind { K_STARTUP, K_EVENT, K_REQUEST, K_CHILD, K_ADMIN, K_SHUTDOWN
#ifdef WS_RUNTIME_TESTING
    , K_TEST
#endif
};
enum Strategy { ROUND_ROBIN, LEAST_TRAFFIC, LEAST_LOAD };
enum SystemRole { SYSTEM_NONE, SYSTEM_TELNET_DEBUG, SYSTEM_HTTP_SERVER, SYSTEM_HTTP_DEBUG,
                  SYSTEM_MYSQL, SYSTEM_REDIS };
#include "admin/runtime_types.inc"

struct Message {
    WsPayload payload;
    Call *call;
    Message *next;
#ifdef WS_RUNTIME_TESTING
    bool case_owned;
#endif
};

typedef struct Queue {
    Message *head, *tail;
    size_t count, bytes;
} Queue;

struct Definition {
    char *name, *entry, *startup, *dispatch, *shutdown;
    char *native_library, *source_root;
    /* Original deployment selector, separate from a VM's physical capture.
     * With source_boundary, source_locator is a catalog package component. */
    char *source_locator, *source_boundary;
    WsNativeLibrary *native;
    bool extension;
    bool source_ws;
    enum SystemRole system_role;
    bool startup_required;
    bool multiple, auto_restart, pull;
    enum Strategy strategy;
    size_t mq_capacity, mq_bytes, max_active, max_sessions, max_payload;
    uint64_t next_number, last_serial, restart_delay, restart_max_delay;
    uint64_t shutdown_timeout;
    unsigned restart_limit;
    WsPayload startup_args;
    Queue group;
    size_t group_inflight, group_inflight_bytes;
    Definition *next;
};

struct Module {
    Runtime *rt;
    Definition *def;
    char *name;
    uint64_t number, incarnation, serial, previous_incarnation;
    enum ModuleState state;
    bool loading, closing, desired, fatal, restart_pending, paused, has_startup, prefer_group;
    bool restart_preparing, restart_starting, ever_ready;
    bool signal_debug_start;
    bool custom_name;
    bool source_pending, prepared_incarnation, source_required;
    WsCacheLease *cache_lease;
    uint64_t start_log_at,start_failures;
    bool shutdown_pending, shutdown_started, shutdown_complete;
    char failure[2048];
    char restart_error[2048];
    char shutdown_error[2048], shutdown_reason[16];
    uint64_t shutdown_deadline;
    uint64_t restart_at;
    unsigned restart_attempts;
    lua_State *L;
    WsLoader *loader;
    WsBufOwner *buffers;
    void *native_state;
    bool native_created;
    WsNativeInstanceV1 native_identity;
    NativeInvocation *native_invocations;
    int exports_ref, consumer_ref, shutdown_ref;
    WsPayload debug_catalog;
    DebugSnapshot *debug_snapshots;
    uint64_t debug_log_at, debug_failures;
    size_t active, sessions, credit, consumer_active;
    char warning[1024];
    size_t warning_length;
    unsigned warning_stage;
    double traffic;
    uint64_t traffic_at;
    Queue mq;
    WsPayload startup_args;
    Module *next;
    uint64_t task_cpu_ns;
    bool cpu_seen, cpu_available;
    lua_Alloc admin_allocator;
    void *admin_allocator_context;
    AdminBudgetFrame *admin_budget;
#ifdef WS_RUNTIME_TESTING
    bool test_host;
    int test_api_ref;
#endif
};

struct Call {
    uint64_t id;
    Module *source, *destination;
    uint64_t source_incarnation, destination_incarnation;
    Task *waiter;
    unsigned refs;
    bool settled;
    WsPayload response;
    char error[256];
    AdminJob *admin;
    Call *next;
};

struct Task {
    Runtime *rt;
    Module *module;
    uint64_t id;
    enum TaskKind kind;
    enum TaskState state;
    lua_State *co;
    int co_ref, fn_ref, source_fn_ref, bundle_ref, source_bundle_ref, local_arg_count;
    bool consumer, co_closed;
    Definition *group_owner;
    size_t group_bytes;
    uint64_t deadline;
    WsPayload args;
    Call *reply, *waiting, *completed;
    WsNetOp *net_op;
    WsWcpHandle wcp_handle;
    unsigned wcp_wait;
    WsByteBuf *wcp_result;
    CachePruneJob *cache_prune;
    Module *load_target;
    uint64_t load_incarnation;
    char load_error[128];
    Task *next;
#ifdef WS_RUNTIME_TESTING
    bool case_owned;
#endif
};

/* Allocated only by an explicit bounded Web profile request. No idle hook. */
typedef struct WebProfile {
    Module *target;
    uint64_t id, incarnation, started, deadline, expires;
    unsigned duration;
    bool pending, starting, function_metrics;
    lua_State *control;
    size_t lua_bytes;
    WsPayload result;
    char reason[40], error[40];
} WebProfile;

struct Runtime {
    char source_root[PATH_MAX];
    char source_locator[PATH_MAX];
    WsLoader *debug_sources;
    char config_directory[PATH_MAX];
    char module_c_root[PATH_MAX], module_ws_root[PATH_MAX];
    char system_ws_root[PATH_MAX];
    Definition *definitions;
    Module *modules, *modules_tail;
    Task *tasks, *tasks_tail;
    Call *calls;
    WsSharedRegistry *shared;
    WsConfRegistry *configuration;
    WsBufPool *buffers;
    WsBufLimits buffer_limits;
    WsNet *net;
    WsWcp *wcp;
    uint64_t wcp_log_at, wcp_sync_next, wcp_sync_suppressed;
    unsigned wcp_sync_emitted;
    WsNetLimits net_limits;
    WsLogger *logger;
    WsLogConfig *log_config;
    WsCache *cache;
    WsCachePruneOptions cache_prune_options;
    CachePruneJob *cache_jobs;
    uint64_t cache_log_at,cache_failures;
    RestartJob *source_job;
    Module *source_target;
    uint64_t source_incarnation;
    WsRuntimeOptions options;
    const char *configuration_path;
    WsDebugger *debugger;
    uint64_t paused_ms;
    uint64_t next_incarnation, next_serial, next_task, next_call;
    uint64_t now, default_timeout, accepted, rpc_started;
    size_t instance_count, max_instances;
    bool shutting_down, system_startup_failed;
    unsigned errors;
    WsProfiler *profiler;
    WsMonitor *monitor;
    WebProfile *web_profile;
    uint64_t next_web_profile, profile_request_log_at, profile_request_failures;
    WsDebugSignal *debug_signal;
    char run_directory[PATH_MAX];
    uint64_t signal_debug_requests, signal_debug_failures, signal_debug_log_at;
    lua_State *diagnostic_stack[128];
    unsigned diagnostic_depth;
    char **admin_modules;
    size_t admin_module_count;
    char admin_script_root[PATH_MAX];
    uint64_t admin_next_request, stats_generation, stats_started_at_ns;
    bool stats_enabled, stats_cpu_available;
    AdminJob *admin_running;
    AdminJob *admin_jobs;
    Module *shutdown_running;
    RestartSource *restart_sources;
    RestartJob *restart_job;
    Module *restart_target;
    uint64_t restart_incarnation;
    bool restart_automatic;
#ifdef WS_RUNTIME_TESTING
    TestContext *test;
    Task *executing;
#endif
};

#ifdef WS_RUNTIME_TESTING
#include "testing/runtime_types.inc"
#else
#define test_error(rt, where, error) ((void)0)
#define test_async_guard(L, m) ((void)0)
#define test_wait_guard(L, m) ((void)0)
#endif

static const char *state_name(enum ModuleState state) {
    static const char *names[] = {"CREATED", "LOADING", "STARTING", "READY", "QUIESCING", "CLOSED", "FAILED"};
    return names[state];
}

static uint64_t clock_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static uint64_t runtime_clock_ms(Runtime *rt) {
    uint64_t now = clock_ms();
    return now > rt->paused_ms ? now - rt->paused_ms : 0;
}

static void runtime_debug_paused(Runtime *rt, uint64_t duration) {
    rt->paused_ms = duration > UINT64_MAX - rt->paused_ms ? UINT64_MAX : rt->paused_ms + duration;
}

static lua_State *runtime_new_state(Runtime *rt) {
    lua_State *L = rt->options.allocator
        ? lua_newstate(rt->options.allocator, rt->options.allocator_context, 0) : luaL_newstate();
    if (L) lua_atpanic(L, ws_fault_lua_panic);
    return L;
}

static uint64_t deadline_after(uint64_t now, uint64_t delay) {
    return delay > UINT64_MAX - now ? UINT64_MAX : now + delay;
}

static void runtime_observe_coroutine(Module *m, lua_State *caller, lua_State *co, uint64_t task_id);
static void runtime_observe_vm_close(Module *m);
static void runtime_monitor_poll(Runtime *rt);
static void web_profile_poll(Runtime *rt);
static void web_profile_clear(Runtime *rt);
static void signal_debug_poll(Runtime *rt);
static void runtime_debug_poll(Runtime *rt);
static void runtime_debug_hook(Runtime *rt, lua_State *co, lua_Debug *event);
static void runtime_debug_observe_coroutine(Module *m, lua_State *co, uint64_t task_id);
static void runtime_debug_vm_close(Module *m);
static void runtime_debug_task_failed(Task *task, int status);
static void runtime_debug_wait(Runtime *rt);
static int restart_request(Module *m, bool automatic, char *error, size_t capacity);
static void restart_cancel(Module *m);
static bool restart_poll(Runtime *rt, uint64_t *next_deadline);
static void restart_shutdown(Runtime *rt);
static WsLoader *restart_capture_current(Module *m, char *error, size_t capacity);
static bool source_initial_needed(Module *m);
static bool source_poll(Runtime *rt,uint64_t *next_deadline);
static void source_shutdown(Runtime *rt);
static bool cache_jobs_poll(Runtime *rt,uint64_t *next_deadline);
static void cache_jobs_shutdown(Runtime *rt);
static void cache_task_abandon(Task *task);
static int admin_cache_prune_api(lua_State *L);
static int admin_cache_prune_impl(lua_State *L);
static int admin_cache_status_api(lua_State *L);
static void profile_request_error(Module *m, uint64_t failures);
static void lifecycle_error(Module *m, const char *phase, const char *error, uint64_t old_incarnation, uint64_t new_incarnation);
static void load_request_error(Module *m, const char *target, const char *code, uint64_t task_id);
static void shutdown_request(Module *m, const char *reason);
static bool shutdown_poll(Module *m, uint64_t *next_deadline);
static void shutdown_finish_task(Task *task, int status);
static int shutdown_hook_count(Runtime *rt, lua_State *co);
static int shutdown_hook(Runtime *rt, lua_State *co, lua_Debug *event);

static void report(Runtime *rt, const char *where, const char *error) {
    char diagnostic[4096];
    int length = snprintf(diagnostic, sizeof diagnostic, "[ws.error phase=%s] %s\n", where, error);
    ws_fault_write(diagnostic, length < 0 ? 0 : (size_t)length < sizeof diagnostic ? (size_t)length : sizeof diagnostic - 1);
    if (rt->errors != UINT_MAX) ++rt->errors;
    test_error(rt, where, error);
}

static void copy_error(char *out, size_t cap, const char *text) {
    snprintf(out, cap, "%s", text ? text : "unknown error");
}

static const char *lua_error_text(lua_State *L) {
    return lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string Lua error";
}

#ifndef WS_RUNTIME_TESTING
static void runtime_warning(void *context, const char *message, int continued) {
    Module *m = context;
    if (!m->warning_length) m->warning_stage = continued && !strcmp(message, "error in ") ? 1 : 0;
    else if (m->warning_stage == 1) m->warning_stage = continued && !strcmp(message, "__gc") ? 2 : 0;
    else if (m->warning_stage == 2) m->warning_stage = continued && !strcmp(message, " (") ? 3 : 0;
    else if (m->warning_stage == 3) m->warning_stage = continued ? 4 : 0;
    else if (m->warning_stage == 4) m->warning_stage = !continued && !strcmp(message, ")") ? 5 : 0;
    size_t size = strlen(message), room = sizeof m->warning - m->warning_length - 1;
    if (size > room) size = room;
    memcpy(m->warning + m->warning_length, message, size);
    m->warning_length += size; m->warning[m->warning_length] = 0;
    if (!continued) {
        if (m->warning_stage == 5) {
            char context[256];
            snprintf(context, sizeof context, "finalizer module=%s incarnation=%" PRIu64, m->name, m->incarnation);
            report(m->rt, context, m->warning);
        }
        m->warning_length = 0; m->warning_stage = 0;
    }
}
#endif

static int payload_copy(WsPayload *out, const WsPayload *input) {
    return ws_payload_clone(out, input);
}

static void queue_push(Queue *q, Message *msg) {
    msg->next = NULL;
    if (q->tail) q->tail->next = msg;
    else q->head = msg;
    q->tail = msg;
    ++q->count;
    q->bytes += ws_payload_charge(&msg->payload);
}

static Message *queue_pop(Queue *q) {
    Message *msg = q->head;
    if (!msg) return NULL;
    q->head = msg->next;
    if (!q->head) q->tail = NULL;
    --q->count;
    q->bytes -= ws_payload_charge(&msg->payload);
    msg->next = NULL;
    return msg;
}

static Definition *find_definition(Runtime *rt, const char *name) {
    for (Definition *d = rt->definitions; d; d = d->next)
        if (!strcmp(d->name, name)) return d;
    return NULL;
}

static Module *find_module(Runtime *rt, const char *name) {
    for (Module *m = rt->modules; m; m = m->next)
        if (!strcmp(m->name, name)) return m;
    return NULL;
}

static bool valid_definition_name(const char *s) {
    if (!*s || strlen(s) > 80) return false;
    for (; *s; ++s)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') ||
              (*s >= '0' && *s <= '9') || *s == '_' || *s == '-' || *s == '.')) return false;
    return true;
}

static int number_from_name(const char *s, char *base, size_t cap, uint64_t *number) {
    const char *hash = strchr(s, '#');
    if (!hash || hash == s || (size_t)(hash - s) >= cap || hash[1] < '1' || hash[1] > '9') return 0;
    uint64_t n = 0;
    for (const char *p = hash + 1; *p; ++p) {
        if (*p < '0' || *p > '9' || n > (uint64_t)INT64_MAX / 10) return 0;
        n = n * 10 + (uint64_t)(*p - '0');
        if (n > INT64_MAX) return 0;
    }
    memcpy(base, s, (size_t)(hash - s));
    base[hash - s] = 0;
    *number = n;
    return 1;
}

static void call_release(Runtime *rt, Call *call) {
    if (!call || --call->refs) return;
    Call **slot = &rt->calls;
    while (*slot && *slot != call) slot = &(*slot)->next;
    if (*slot) *slot = call->next;
    ws_payload_clear(&call->response);
    admin_call_release(call);
    free(call);
}

static void message_destroy(Runtime *rt, Message *msg) {
    ws_payload_clear(&msg->payload);
    call_release(rt, msg->call);
    free(msg);
}

/* A queued unassigned RPC can be removed without inventing a consumer reply. */
static void remove_call_from_queue(Runtime *rt, Queue *q, Call *call) {
    Message **slot = &q->head;
    Message *previous = NULL;
    while (*slot) {
        Message *msg = *slot;
        if (msg->call == call) {
            *slot = msg->next;
            if (q->tail == msg) q->tail = previous;
            --q->count;
            q->bytes -= ws_payload_charge(&msg->payload);
            message_destroy(rt, msg);
        } else { previous = msg; slot = &msg->next; }
    }
}

static void call_settle(Call *call, const char *error) {
    if (!call || call->settled) return;
    call->settled = true;
    if (call->source->rt->profiler)
        ws_profiler_event(call->source->rt->profiler, error ? "rpc.error" : "rpc.settle",
                          call->source->name, call->waiter ? call->waiter->id : 0, call->id);
    if (error) copy_error(call->error, sizeof call->error, error);
    Task *waiter = call->waiter;
    call->waiter = NULL;
    if (waiter && waiter->module->incarnation == call->source_incarnation &&
        waiter->state == T_RPC && waiter->waiting == call) {
        waiter->waiting = NULL;
        waiter->completed = call;
        waiter->state = T_READY;
        if (waiter->module->sessions) --waiter->module->sessions;
    }
}

static Module *api_module(lua_State *L) {
    Module *m = lua_touserdata(L, lua_upvalueindex(1));
    if (!m || m->loading) luaL_error(L, "PREPARE_EFFECT_FORBIDDEN");
    if (m->closing || m->state == M_CLOSED || m->state == M_FAILED || m->rt->shutting_down)
        luaL_error(L, "MODULE_STOPPING");
    return m;
}

static Task *api_task(lua_State *L, Module *m) {
    Task *task = *(Task **)lua_getextraspace(L);
    if (!task || task->module != m || task->co != L || task->state != T_RUNNING)
        luaL_error(L, "NO_MANAGED_TASK: use a framework task for waiting operations");
    return task;
}

#ifdef WS_RUNTIME_TESTING
static void test_async_guard(lua_State *L, Module *m) {
    if (m->rt->test && m->rt->test->micro)
        luaL_error(L, "TEST_MICRO_ASYNC: use a rpc benchmark for asynchronous operations");
}

static void test_wait_guard(lua_State *L, Module *m) {
    test_async_guard(L, m);
    if (m->rt->test && m->rt->test->nonyield)
        luaL_error(L, "TEST_PREDICATE_YIELD: predicate must not wait");
}

#endif

static const char *checked_name(lua_State *L, int index) {
    luaL_checktype(L, index, LUA_TSTRING);
    size_t length;
    const char *name = lua_tolstring(L, index, &length);
    luaL_argcheck(L, length > 0 && length < 128 && !memchr(name, 0, length), index,
                  "INVALID_MODULE_NAME: expected a short nonempty name without NUL");
    return name;
}

static int shared_guard(void *context) {
    Module *m = context;
    return !m->loading && !m->closing && !m->rt->shutting_down &&
           (m->state == M_STARTING || m->state == M_READY || m->state == M_QUIESCING);
}

static int log_guard(void *context) {
    /* Closing callbacks can still report diagnostics while their VM lives. */
    return !((Module *)context)->loading;
}

static int log_context(lua_State *L, void *context, WsLogContext *out) {
    Module *m = context;
    out->moduleid = m->name;
    out->incarnation = m->incarnation;
    Task *task = *(Task **)lua_getextraspace(L);
    out->task_id = task && task->module == m && task->co == L ? task->id : 0;
    out->file = "<unknown>";
    out->line = 0;
    lua_Debug frame;
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "Sl", &frame)) break;
        if (!strcmp(frame.what, "C")) continue;
        const char *path = ws_loader_source_path(m->loader, frame.source);
        int mapped = path ? ws_loader_display_line(m->loader, path, frame.currentline) : 0;
        if (path) out->file = mapped > 0 ? ws_loader_display_relative(m->loader, path) : path;
        else if (!strcmp(frame.source, "@builtin/ws/conf.lua"))
            out->file = "builtin/ws/conf.lua";
        out->line = mapped > 0 ? mapped : frame.currentline > 0 ? frame.currentline : 0;
        break;
    }
    return 1;
}

static bool queue_accepts(const Queue *q, const Definition *d, size_t bytes) {
    return q->count < d->mq_capacity && bytes <= d->max_payload &&
           bytes <= d->mq_bytes && q->bytes <= d->mq_bytes - bytes;
}

static void update_traffic(Module *m) {
    uint64_t now = m->rt->now;
    if (m->traffic_at) m->traffic *= exp(-(double)(now - m->traffic_at) / 5000.0);
    m->traffic_at = now;
}

static Module *route_push(Runtime *rt, Definition *d, size_t bytes) {
    Module *best = NULL, *wrap = NULL;
    double best_score = INFINITY;
    for (Module *m = rt->modules; m; m = m->next) {
        if (m->def != d || m->state != M_READY || !queue_accepts(&m->mq, d, bytes)) continue;
        if (d->strategy == ROUND_ROBIN) {
            if (!wrap || m->serial < wrap->serial) wrap = m;
            if (m->serial > d->last_serial && (!best || m->serial < best->serial)) best = m;
        } else {
            double score;
            if (d->strategy == LEAST_TRAFFIC) {
                update_traffic(m);
                score = m->traffic + (double)bytes;
            } else {
                double handlers = (double)(m->active + m->mq.count + 1) / (double)d->max_active;
                double queued = (double)(m->mq.bytes + bytes) / (double)d->mq_bytes;
                double waits = (double)m->sessions / (double)d->max_sessions;
                score = fmax(handlers, fmax(queued, waits));
            }
            if (!best || score < best_score || (score == best_score && m->serial < best->serial)) {
                best = m;
                best_score = score;
            }
        }
    }
    return best ? best : wrap;
}

static const char *enqueue(Runtime *rt, const char *target, Message *msg) {
    Definition *d = find_definition(rt, target);
    Module *m = find_module(rt,target);
    if (d && (d->multiple || d->pull) && !(m && m->custom_name)) {
        if (d->pull) {
            if (!queue_accepts(&d->group, d, ws_payload_charge(&msg->payload)) ||
                d->group.count + d->group_inflight >= d->mq_capacity ||
                d->group_inflight_bytes > d->mq_bytes - ws_payload_charge(&msg->payload) ||
                d->group.bytes > d->mq_bytes - ws_payload_charge(&msg->payload) - d->group_inflight_bytes)
                return "BACKPRESSURE";
            queue_push(&d->group, msg);
            if (rt->profiler) ws_profiler_event(rt->profiler, "mq.group.enqueue", d->name, 0, msg->call ? msg->call->id : 0);
            ++rt->accepted;
            return NULL;
        }
        m = route_push(rt, d, ws_payload_charge(&msg->payload));
        if (!m) return "NO_AVAILABLE_INSTANCE";
    } else {
        m = find_module(rt, target);
        if (!m) {
            char base[96]; uint64_t number;
            if (strchr(target, '#') && !number_from_name(target, base, sizeof base, &number))
                return "INVALID_INSTANCE_NUMBER";
            return "NO_INSTANCE";
        }
        if (m->def->multiple && !m->custom_name && !strchr(target, '#')) return "INSTANCE_TARGET_REQUIRED";
        if (m->state != M_READY) return "MODULE_NOT_READY";
        if (!queue_accepts(&m->mq, m->def, ws_payload_charge(&msg->payload))) return "BACKPRESSURE";
        d = m->def;
    }
    if (msg->call) {
        msg->call->destination = m;
        msg->call->destination_incarnation = m->incarnation;
    }
    queue_push(&m->mq, msg);
    if (rt->profiler) ws_profiler_event(rt->profiler, "mq.instance.enqueue", m->name, 0, msg->call ? msg->call->id : 0);
    d->last_serial = m->serial;
    update_traffic(m);
    m->traffic += (double)ws_payload_charge(&msg->payload);
    ++rt->accepted;
    return NULL;
}

static int task_entry_continue(lua_State *L, int status, lua_KContext context) {
    (void)status; (void)context;
    return lua_gettop(L);
}

static int task_entry(lua_State *L) {
    Task *task = *(Task **)lua_getextraspace(L);
    if (task->kind == K_ADMIN) return admin_task_entry(L);
    Module *m = task->module;
    int count;
    if (task->bundle_ref != LUA_NOREF) {
        if (!lua_checkstack(L, task->local_arg_count + 4)) return luaL_error(L, "OUT_OF_MEMORY: child argument stack");
        lua_rawgeti(L, LUA_REGISTRYINDEX, task->bundle_ref);
        lua_rawgeti(L, -1, 1);
        for (int i = 0; i < task->local_arg_count; ++i) lua_rawgeti(L, 1, i + 2);
        lua_remove(L, 1);
        count = task->local_arg_count;
    } else {
        if (task->fn_ref != LUA_NOREF) lua_rawgeti(L, LUA_REGISTRYINDEX, task->fn_ref);
        else {
            lua_rawgeti(L, LUA_REGISTRYINDEX, m->exports_ref);
            lua_getfield(L, -1, task->kind == K_STARTUP ? m->def->startup : m->def->dispatch);
            lua_remove(L, -2);
        }
        if (!lua_isfunction(L, -1)) return luaL_error(L, "INVALID_ENTRY: handler is not a function");
        count = ws_payload_decode(L, &task->args);
        ws_payload_clear(&task->args);
    }
    lua_callk(L, count, LUA_MULTRET, 0, task_entry_continue);
    return lua_gettop(L);
}

static int initialize_thread(lua_State *L) {
    Task *task = lua_touserdata(L, 1);
    if (task->source_fn_ref != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, task->source_fn_ref);
        task->fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    if (task->source_bundle_ref != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, task->source_bundle_ref);
        task->bundle_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    task->co = lua_newthread(L);
    *(Task **)lua_getextraspace(task->co) = task;
    task->co_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    runtime_observe_coroutine(task->module, L, task->co, task->id);
    lua_pushcfunction(task->co, task_entry);
    return 0;
}

static Task *new_task(Module *m, enum TaskKind kind, WsPayload *args, Call *reply,
                      int function_ref, bool consumer, int bundle_ref, int local_arg_count) {
    Runtime *rt = m->rt;
    if (rt->next_task == UINT64_MAX) return NULL;
    Task *task = calloc(1, sizeof *task);
    if (!task) return NULL;
    task->rt = rt;
    task->module = m;
    task->id = ++rt->next_task;
    task->kind = kind;
#ifdef WS_RUNTIME_TESTING
    task->case_owned = rt->executing && rt->executing->case_owned;
    if (kind == K_TEST) task->case_owned = true;
#endif
    task->state = T_READY;
    task->co_ref = LUA_NOREF;
    task->fn_ref = LUA_NOREF;
    task->source_fn_ref = function_ref;
    task->bundle_ref = LUA_NOREF;
    task->source_bundle_ref = bundle_ref;
    task->local_arg_count = local_arg_count;
    task->consumer = consumer;
    /* All ownership transfers only after the protected thread construction. */
    lua_pushcfunction(m->L, initialize_thread);
    lua_pushlightuserdata(m->L, task);
    int status = lua_pcall(m->L, 1, 0, 0);
    if (status != LUA_OK) {
        lua_pop(m->L, 1);
        if (task->co_ref != LUA_NOREF) luaL_unref(m->L, LUA_REGISTRYINDEX, task->co_ref);
        if (task->fn_ref != LUA_NOREF) luaL_unref(m->L, LUA_REGISTRYINDEX, task->fn_ref);
        if (task->bundle_ref != LUA_NOREF) luaL_unref(m->L, LUA_REGISTRYINDEX, task->bundle_ref);
        free(task);
        return NULL;
    }
    if (args) {
        task->args = *args;
        memset(args, 0, sizeof *args);
    }
    task->reply = reply;
    if (rt->tasks_tail) rt->tasks_tail->next = task;
    else rt->tasks = task;
    rt->tasks_tail = task;
    ++m->active;
    if (consumer) ++m->consumer_active;
    if (rt->profiler) ws_profiler_event(rt->profiler, "task.create", m->name, task->id, reply ? reply->id : 0);
    return task;
}

static void close_task_thread(Task *task) {
    Module *previous_shutdown=task->rt->shutdown_running;
    if (task->kind==K_SHUTDOWN) task->rt->shutdown_running=task->module;
    int previous = lua_status(task->co);
    int original_type = previous > LUA_YIELD && lua_gettop(task->co) ? lua_type(task->co, -1) : LUA_TNONE;
    size_t original_length = 0;
    const char *original = previous > LUA_YIELD && original_type == LUA_TSTRING
        ? lua_tolstring(task->co, -1, &original_length) : NULL;
    const void *identity = original_type != LUA_TNONE ? lua_topointer(task->co, -1) : NULL;
    lua_Number number = original_type == LUA_TNUMBER ? lua_tonumber(task->co, -1) : 0;
    int integer = original_type == LUA_TNUMBER && lua_isinteger(task->co, -1);
    lua_Integer integer_value = integer ? lua_tointeger(task->co, -1) : 0;
    int boolean = original_type == LUA_TBOOLEAN ? lua_toboolean(task->co, -1) : 0;
    int status = lua_closethread(task->co, task->module->L);
    size_t new_length = 0;
    int new_type = status != LUA_OK && lua_gettop(task->co) ? lua_type(task->co, -1) : LUA_TNONE;
    const char *current = original && new_type == LUA_TSTRING
        ? lua_tolstring(task->co, -1, &new_length) : NULL;
    bool same_error = previous > LUA_YIELD && status == previous && original_type == new_type;
    if (same_error) {
        if (original_type == LUA_TSTRING) same_error = original == current && original_length == new_length;
        else if (original_type == LUA_TNUMBER) {
            lua_Number current_number = lua_tonumber(task->co, -1);
            same_error = integer == lua_isinteger(task->co, -1) &&
                (integer ? integer_value == lua_tointeger(task->co, -1) : !memcmp(&number, &current_number, sizeof number));
        }
        else if (original_type == LUA_TBOOLEAN) same_error = boolean == lua_toboolean(task->co, -1);
        else same_error = identity == lua_topointer(task->co, -1);
    }
    if (status != LUA_OK && !same_error) {
        if (task->kind == K_ADMIN && task->reply && task->reply->admin) {
            AdminJob *job = task->reply->admin;
            if (!job->error[0]) ws_fault_lua_error(task->co, job->error, sizeof job->error);
            task->rt->shutdown_running=previous_shutdown;
            return;
        }
        char error[2048];
        ws_fault_lua_error(task->co, error, sizeof error);
        char context[256];
        snprintf(context, sizeof context, "coroutine.close module=%s incarnation=%" PRIu64 " task=%" PRIu64,
                 task->module->name, task->module->incarnation, task->id);
        if (task->kind == K_SHUTDOWN) {
            if (!task->module->shutdown_error[0]) copy_error(task->module->shutdown_error,sizeof task->module->shutdown_error,error);
            lifecycle_error(task->module,"shutdown.cleanup",error,task->module->incarnation,0);
        } else {
            if (task->module->shutdown_pending && !task->module->shutdown_error[0])
                copy_error(task->module->shutdown_error,sizeof task->module->shutdown_error,error);
            lifecycle_error(task->module,"cleanup",error,task->module->incarnation,0);report(task->rt, context, error);
        }
    }
    task->rt->shutdown_running=previous_shutdown;
}

static void wcp_task_clear(Task *task);
static void native_task_cleanup(Task *task);
static void task_free(Task *task, bool close_thread) {
    wcp_task_clear(task);
    admin_task_abandon(task);
    cache_task_abandon(task);
    native_task_cleanup(task);
    Module *m = task->module;
    ws_net_op_release(task->net_op); task->net_op = NULL;
    if (task->waiting) {
        Call *call = task->waiting;
        call->waiter = NULL;
        call->settled = true;
        for (Definition *d = task->rt->definitions; d; d = d->next)
            remove_call_from_queue(task->rt, &d->group, call);
        for (Module *target = task->rt->modules; target; target = target->next)
            remove_call_from_queue(task->rt, &target->mq, call);
        task->waiting = NULL;
        if (m->sessions) --m->sessions;
        call_release(task->rt, call);
    }
    if (close_thread && !task->co_closed && task->co && m->L) {
        AdminJob *job = task->kind == K_ADMIN && task->reply ? task->reply->admin : NULL;
        AdminBudgetFrame budget;
        if (job) admin_budget_enter(&budget, job);
        close_task_thread(task);
        if (job) admin_budget_leave(&budget);
    }
    if (task->rt->profiler && task->co) ws_profiler_unregister_coroutine(task->rt->profiler, task->co);
    if (task->co) *(Task **)lua_getextraspace(task->co) = NULL;
    if (task->co_ref != LUA_NOREF && m->L) luaL_unref(m->L, LUA_REGISTRYINDEX, task->co_ref);
    if (task->fn_ref != LUA_NOREF && m->L)
        luaL_unref(m->L, LUA_REGISTRYINDEX, task->fn_ref);
    if (task->bundle_ref != LUA_NOREF && m->L)
        luaL_unref(m->L, LUA_REGISTRYINDEX, task->bundle_ref);
    ws_payload_clear(&task->args);
    call_release(task->rt, task->reply);
    call_release(task->rt, task->completed);
    if (m->active) --m->active;
    if (task->consumer && m->consumer_active) --m->consumer_active;
    if (task->group_owner) {
        --task->group_owner->group_inflight;
        task->group_owner->group_inflight_bytes -= task->group_bytes;
    }
    free(task);
}

static int decode_call_response(lua_State *L) {
    Call *call = lua_touserdata(L, 1);
    return ws_payload_decode(L, &call->response);
}

static int api_call_continue(lua_State *L, int status, lua_KContext context) {
    (void)status; (void)context;
    Task *task = *(Task **)lua_getextraspace(L);
    Call *call = task->completed;
    if (!call) return luaL_error(L, "INVALID_SESSION");
    if (call->error[0]) {
        char error[sizeof call->error];
        copy_error(error, sizeof error, call->error);
        task->completed = NULL;
        call_release(task->rt, call);
        return luaL_error(L, "%s", error);
    }
    /* Decode under its own boundary: business pcall may catch an allocation
       error and keep this task alive. The Call must be released in that case. */
    lua_pushcfunction(L, decode_call_response);
    lua_pushlightuserdata(L, call);
    int decoded = lua_pcall(L, 1, LUA_MULTRET, 0);
    task->completed = NULL;
    call_release(task->rt, call);
    if (decoded != LUA_OK) return lua_error(L);
    return lua_gettop(L);
}

static int call_impl(lua_State *L, bool explicit_timeout) {
    Module *m = api_module(L);
    test_wait_guard(L, m);
    Task *task = api_task(L, m);
    if (!lua_isyieldable(L)) return luaL_error(L, "NOT_YIELDABLE: module.call");
    int offset = explicit_timeout ? 1 : 0;
    uint64_t timeout = m->rt->default_timeout;
    if (explicit_timeout) {
        lua_Integer n = luaL_checkinteger(L, 1);
        luaL_argcheck(L, n > 0, 1, "timeout must be positive milliseconds");
        timeout = (uint64_t)n;
    }
    const char *target = checked_name(L, 1 + offset);
    const char *protocol = checked_name(L, 2 + offset);
    if (strcmp(protocol, "lua")) return luaL_error(L, "UNSUPPORTED_PROTOCOL");
    if (m->sessions >= m->def->max_sessions) return luaL_error(L, "BACKPRESSURE: sessions");
    if (m->rt->next_call == UINT64_MAX) return luaL_error(L, "SESSION_EXHAUSTED");
    Message *msg = calloc(1, sizeof *msg);
    Call *call = calloc(1, sizeof *call);
    if (!msg || !call) { free(msg); free(call); return luaL_error(L, "OUT_OF_MEMORY"); }
#ifdef WS_RUNTIME_TESTING
    msg->case_owned = task->case_owned;
#endif
    char error[256];
    if (!ws_payload_encode_ex(L, 3 + offset, lua_gettop(L) - 2 - offset, true,
                           m->def->max_payload, &msg->payload, error, sizeof error)) {
        free(msg); free(call);
        return luaL_error(L, "%s", error);
    }
    call->id = ++m->rt->next_call;
    call->source = m;
    call->source_incarnation = m->incarnation;
    call->waiter = task;
    call->refs = 2; /* waiting task + accepted message/server task */
    call->next = m->rt->calls;
    m->rt->calls = call;
    msg->call = call;
    const char *rejected = enqueue(m->rt, target, msg);
    if (rejected) {
        message_destroy(m->rt, msg);
        call_release(m->rt, call);
        return luaL_error(L, "%s", rejected);
    }
    ++m->sessions;
    ++m->rt->rpc_started;
    if (m->rt->profiler) ws_profiler_event(m->rt->profiler, "rpc.begin", m->name, task->id, call->id);
    task->waiting = call;
    task->deadline = deadline_after(runtime_clock_ms(task->rt), timeout);
    task->state = T_RPC;
    lua_settop(L, 0);
    return lua_yieldk(L, 0, 0, api_call_continue);
}

static int api_call(lua_State *L) { return call_impl(L, false); }
static int api_call_timeout(lua_State *L) { return call_impl(L, true); }

static int api_send(lua_State *L) {
    Module *m = api_module(L);
    test_async_guard(L, m);
    const char *target = checked_name(L, 1);
    const char *protocol = checked_name(L, 2);
    if (strcmp(protocol, "lua")) return luaL_error(L, "UNSUPPORTED_PROTOCOL");
    Message *msg = calloc(1, sizeof *msg);
    if (!msg) return luaL_error(L, "OUT_OF_MEMORY");
#ifdef WS_RUNTIME_TESTING
    msg->case_owned = m->rt->executing && m->rt->executing->case_owned;
#endif
    char error[256];
    if (!ws_payload_encode_ex(L, 3, lua_gettop(L) - 2, true, m->def->max_payload,
                           &msg->payload, error, sizeof error)) {
        free(msg);
        return luaL_error(L, "%s", error);
    }
    const char *rejected = enqueue(m->rt, target, msg);
    if (rejected) {
        message_destroy(m->rt, msg);
        lua_pushnil(L);
        lua_pushstring(L, rejected);
        return 2;
    }
    lua_pushboolean(L, 1);
    return 1;
}

static int api_sleep_continue(lua_State *L, int status, lua_KContext context) {
    (void)L; (void)status; (void)context;
    return 0;
}

static int api_sleep(lua_State *L) {
    Module *m = api_module(L);
    test_wait_guard(L, m);
    Task *task = api_task(L, m);
    if (!lua_isyieldable(L)) return luaL_error(L, "NOT_YIELDABLE: module.sleep");
    lua_Integer n = luaL_checkinteger(L, 1);
    luaL_argcheck(L, n >= 0, 1, "sleep must be nonnegative milliseconds");
    task->state = T_SLEEP;
    if (m->rt->profiler) ws_profiler_event(m->rt->profiler, "task.sleep", m->name, task->id, 0);
    task->deadline = deadline_after(runtime_clock_ms(task->rt), (uint64_t)n);
    lua_settop(L, 0);
    return lua_yieldk(L, 0, 0, api_sleep_continue);
}

static int api_self(lua_State *L) {
    Module *m = api_module(L);
    lua_pushstring(L, m->name);
    return 1;
}

static int api_now_ms(lua_State *L) {
    Module *m = api_module(L);
    lua_pushinteger(L, (lua_Integer)runtime_clock_ms(m->rt));
    return 1;
}

static int api_caller(lua_State *L) {
    Module *m = api_module(L);
    Task *task = api_task(L, m);
    /* Only an actual RPC carries an authenticated source. A child task or
     * admin script must not inherit the identity of the task that created it. */
    if (task->kind != K_REQUEST || !task->reply || !task->reply->source) {
        lua_pushnil(L);
        return 1;
    }
    lua_createtable(L, 0, 2);
    lua_pushstring(L, task->reply->source->name); lua_setfield(L, -2, "name");
    lua_pushinteger(L, (lua_Integer)task->reply->source_incarnation);
    lua_setfield(L, -2, "incarnation");
    return 1;
}

static int api_status(lua_State *L) {
    Module *m = api_module(L);
    const char *name = lua_isnoneornil(L, 1) ? m->name : checked_name(L, 1);
    Module *target = find_module(m->rt, name);
    if (!target) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 8);
    lua_pushstring(L, target->name); lua_setfield(L, -2, "name");
    lua_pushstring(L, state_name(target->state)); lua_setfield(L, -2, "state");
    lua_pushinteger(L, (lua_Integer)target->incarnation); lua_setfield(L, -2, "incarnation");
    lua_pushinteger(L, (lua_Integer)target->active); lua_setfield(L, -2, "active");
    lua_pushinteger(L, (lua_Integer)target->mq.count); lua_setfield(L, -2, "queued");
    lua_pushinteger(L, (lua_Integer)target->sessions); lua_setfield(L, -2, "sessions");
    lua_pushboolean(L, target->restart_pending); lua_setfield(L, -2, "restart_pending");
    if (target->restart_error[0]) { lua_pushstring(L, target->restart_error); lua_setfield(L, -2, "restart_error"); }
    lua_pushboolean(L,target->shutdown_pending);lua_setfield(L,-2,"shutdown_pending");
    if (target->shutdown_error[0]) { lua_pushstring(L,target->shutdown_error);lua_setfield(L,-2,"shutdown_error"); }
    return 1;
}

static int api_list(lua_State *L) {
    Module *m = api_module(L);
    const char *name = checked_name(L, 1);
    lua_newtable(L);
    int i = 0;
    for (Module *target = m->rt->modules; target; target = target->next)
        if (!strcmp(target->def->name, name)) {
            lua_pushstring(L, target->name);
            lua_rawseti(L, -2, ++i);
        }
    return 1;
}

static int api_stop(lua_State *L) {
    Module *m = api_module(L);
    test_async_guard(L, m);
    Module *target = find_module(m->rt, checked_name(L, 1));
    if (!target) return luaL_error(L, "NO_INSTANCE");
    target->desired = false;
    if(target->source_pending){target->source_pending=false;target->prepared_incarnation=false;}
    restart_cancel(target);
    shutdown_request(target,"stop");
    lua_pushboolean(L, 1);
    return 1;
}

static int api_fail(lua_State *L) {
    Module *m = api_module(L);
    test_async_guard(L, m);
    const char *reason = luaL_optstring(L, 1, "module.fail");
    m->fatal = true;
    copy_error(m->failure, sizeof m->failure, reason);
    ws_shared_revoke(m->rt->shared, m->name, m->incarnation);
    return luaL_error(L, "MODULE_FAILED: %s", reason);
}

static int api_consume(lua_State *L) {
    Module *m = api_module(L);
    test_async_guard(L, m);
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "protocol");
    const char *protocol = luaL_optstring(L, -1, "lua");
    if (strcmp(protocol, "lua")) return luaL_error(L, "UNSUPPORTED_PROTOCOL");
    lua_pop(L, 1);
    lua_getfield(L, 1, "max_inflight");
    lua_Integer credit = luaL_optinteger(L, -1, 1);
    lua_pop(L, 1);
    if (credit <= 0 || (size_t)credit > m->def->max_active) return luaL_error(L, "INVALID_CONSUMER_CREDIT");
    lua_getfield(L, 1, "handler");
    luaL_checktype(L, -1, LUA_TFUNCTION);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (m->consumer_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, m->consumer_ref);
    m->consumer_ref = ref;
    m->credit = (size_t)credit;
    m->paused = false;
    return 0;
}

static int api_pause_consumer(lua_State *L) {
    Module *m = api_module(L); test_async_guard(L, m); m->paused = true; return 0;
}
static int api_resume_consumer(lua_State *L) {
    Module *m = api_module(L); test_async_guard(L, m); m->paused = false; return 0;
}

static int api_stats(lua_State *L) {
    Runtime *rt = api_module(L)->rt;
    size_t live_calls = 0;
    for (Call *call = rt->calls; call; call = call->next) ++live_calls;
    lua_createtable(L, 0, 4);
    lua_pushinteger(L, (lua_Integer)rt->accepted); lua_setfield(L, -2, "messages_accepted");
    lua_pushinteger(L, (lua_Integer)rt->rpc_started); lua_setfield(L, -2, "rpcs_started");
    lua_pushinteger(L, (lua_Integer)rt->instance_count); lua_setfield(L, -2, "instances");
    lua_pushinteger(L, (lua_Integer)live_calls); lua_setfield(L, -2, "live_calls");
    return 1;
}

static int module_boot(Module *m);
static Module *create_instance(Runtime *rt, Definition *d, uint64_t requested, const WsPayload *args,
                               char *error, size_t error_cap);

static Module *create_instance_named(Runtime *rt, Definition *d, uint64_t requested,
                                     const char *custom_name,const WsPayload *args,char *error,size_t error_cap);
static void start_request_error(Module *m,const char *target,const char *code,uint64_t task_id);
static int api_start_impl(lua_State *L) {
    Module *caller = api_module(L);
    test_async_guard(L, caller);
    if (caller->shutdown_pending || caller->state==M_QUIESCING) return luaL_error(L,"MODULE_STOPPING");
    Definition *d = find_definition(caller->rt, checked_name(L, 1));
    if (!d) return luaL_error(L, "NO_MODULE");
    const char *name=lua_isnoneornil(L,2)?NULL:checked_name(L,2);
    if(name){
        char base[96];uint64_t number;
        if(!(strchr(name,'#')?(number_from_name(name,base,sizeof base,&number) && valid_definition_name(base)):valid_definition_name(name)))
            return luaL_error(L,"INVALID_INSTANCE_NAME");
        if(!d->multiple && strcmp(name,d->name))return luaL_error(L,"SINGLETON_NAME_FIXED");
    }
    char error[256];
    Module *m = create_instance_named(caller->rt, d, 0, d->multiple?name:NULL, &d->startup_args, error, sizeof error);
    if (!m) return luaL_error(L, "%s", error);
    lua_pushstring(L, m->name);
    return 1;
}

static int start_logged_result(lua_State *L,int status,lua_KContext context){
    (void)context;
    if(status==LUA_OK || status==LUA_YIELD)return 1;
    Module *caller=lua_touserdata(L,lua_upvalueindex(1));
    const char *code=status==LUA_ERRMEM?"OUT_OF_MEMORY":"MODULE_START_FAILED";
    const char *message=lua_type(L,-1)==LUA_TSTRING?lua_tostring(L,-1):"";
    static const char *codes[]={"NO_MODULE","INVALID_MODULE_NAME","INVALID_INSTANCE_NAME",
        "SINGLETON_NAME_FIXED","INSTANCE_NAME_CONFLICT","INSTANCE_ID_CONFLICT","INSTANCE_RESERVED",
        "INSTANCE_BUDGET_EXCEEDED","INSTANCE_ID_EXHAUSTED","MODULE_STOPPING","PREPARE_EFFECT_FORBIDDEN",
        "OUT_OF_MEMORY",NULL};
    for(const char **item=codes;*item;++item)if(strstr(message,*item)){code=*item;break;}
    const char *target="<invalid>";
    if(lua_type(L,1)==LUA_TSTRING && lua_rawlen(L,1)==strlen(lua_tostring(L,1)) && valid_definition_name(lua_tostring(L,1)))
        target=lua_tostring(L,1);
    Task *task=*(Task **)lua_getextraspace(L);
    start_request_error(caller,target,code,task && task->module==caller?task->id:0);
    return lua_error(L);
}
static int api_start(lua_State *L){
    lua_settop(L,2);lua_pushvalue(L,lua_upvalueindex(2));
    lua_pushvalue(L,1);lua_pushvalue(L,2);
    int status=lua_pcallk(L,2,1,0,0,start_logged_result);
    return start_logged_result(L,status,0);
}

static int api_spawn(lua_State *L) {
    Module *caller = api_module(L);
    test_async_guard(L, caller);
    if (caller->shutdown_pending || caller->state==M_QUIESCING) return luaL_error(L,"MODULE_STOPPING");
    Definition *d = find_definition(caller->rt, checked_name(L, 1));
    if (!d) return luaL_error(L, "NO_MODULE");
    if (!d->multiple) return luaL_error(L, "SINGLETON_REQUIRES_START");
    uint64_t requested = 0;
    WsPayload args = {0};
    char error[256];
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_getfield(L, 2, "id");
        if (!lua_isnil(L, -1)) {
            lua_Integer n = luaL_checkinteger(L, -1);
            if (n <= 0) return luaL_error(L, "INVALID_INSTANCE_NUMBER");
            requested = (uint64_t)n;
        }
        lua_pop(L, 1);
        lua_getfield(L, 2, "args");
        if (!lua_isnil(L, -1)) {
            if (!ws_payload_encode_ex(L, -1, 1, true, d->max_payload, &args, error, sizeof error))
                return luaL_error(L, "%s", error);
        } else if (!payload_copy(&args, &d->startup_args)) return luaL_error(L, "OUT_OF_MEMORY");
        lua_pop(L, 1);
    } else if (!payload_copy(&args, &d->startup_args)) return luaL_error(L, "OUT_OF_MEMORY");
    Module *m = create_instance(caller->rt, d, requested, &args, error, sizeof error);
    ws_payload_clear(&args);
    if (!m) return luaL_error(L, "%s", error);
    lua_pushstring(L, m->name);
    return 1;
}

static int api_spawn_child(lua_State *L) {
    Module *m = api_module(L);
    test_async_guard(L, m);
    if (m->shutdown_pending || m->state==M_QUIESCING) return luaL_error(L,"MODULE_STOPPING");
    luaL_checktype(L, 1, LUA_TFUNCTION);
    if (m->active >= m->def->max_active) return luaL_error(L, "BACKPRESSURE: tasks");
    int count = lua_gettop(L) - 1;
    if (count > 65535) return luaL_error(L, "TOO_MANY_ARGUMENTS");
    /* Same-VM child arguments keep ordinary Lua object identity, including
       userdata and functions. Only cross-VM messages use the data codec. */
    lua_createtable(L, count + 1, 0);
    for (int i = 1; i <= count + 1; ++i) {
        lua_pushvalue(L, i);
        lua_rawseti(L, -2, i);
    }
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    Task *task = new_task(m, K_CHILD, NULL, NULL, LUA_NOREF, false, ref, count);
    luaL_unref(L, LUA_REGISTRYINDEX, ref);
    if (!task) {
        return luaL_error(L, "OUT_OF_MEMORY");
    }
    lua_pushinteger(L, (lua_Integer)task->id);
    return 1;
}

static int api_restart(lua_State *L) {
    Module *caller = api_module(L);
    test_async_guard(L, caller);
    if (caller->shutdown_pending) {
        lifecycle_error(caller,"restart.request","MODULE_STOPPING",caller->incarnation,0);
        return luaL_error(L,"MODULE_STOPPING");
    }
    const char *name = checked_name(L, 1);
    Module *m = find_module(caller->rt, name);
    if (!m) {
        char error[256];
        snprintf(error,sizeof error,"NO_INSTANCE: %s",name);
        lifecycle_error(caller,"restart.request",error,caller->incarnation,0);
        return luaL_error(L, "NO_INSTANCE");
    }
    char error[2048];
    if (!restart_request(m, false, error, sizeof error)) {
        lifecycle_error(m,"restart.request",error,m->incarnation,0);
        return luaL_error(L, "%s", error);
    }
    lua_pushstring(L, m->name);
    return 1;
}

static int api_start(lua_State *L);
static int api_load(lua_State *L);
static int api_load_impl(lua_State *L);
static int push_module_api(lua_State *L, Module *m) {
    static const luaL_Reg methods[] = {
        {"self", api_self}, {"now_ms", api_now_ms}, {"caller", api_caller},
        {"load", api_load}, {"call", api_call}, {"call_timeout", api_call_timeout},
        {"send", api_send}, {"sleep", api_sleep}, {"start", api_start}, {"spawn", api_spawn},
        {"spawn_child", api_spawn_child}, {"status", api_status}, {"list", api_list},
        {"stop", api_stop}, {"restart", api_restart}, {"fail", api_fail},
        {"consume", api_consume}, {"pause_consumer", api_pause_consumer},
        {"resume_consumer", api_resume_consumer}, {"stats", api_stats}, {NULL, NULL}
    };
    lua_newtable(L);
    lua_pushlightuserdata(L, m);
    luaL_setfuncs(L, methods, 1);
    /* Construct the protected implementation once. Calling module.load then
     * needs no new closure allocation before its recoverable error boundary. */
    lua_pushlightuserdata(L, m);
    lua_pushlightuserdata(L, m);
    lua_pushcclosure(L, api_load_impl, 1);
    lua_pushcclosure(L, api_load, 2);
    lua_setfield(L, -2, "load");
    lua_pushlightuserdata(L,m);
    lua_pushlightuserdata(L,m);lua_pushcclosure(L,api_start_impl,1);
    lua_pushcclosure(L,api_start,2);lua_setfield(L,-2,"start");
    return 1;
}

#ifdef WS_RUNTIME_TESTING
#include "testing/runtime_api.inc"
#endif

#include "net/runtime_adapter.inc"
#include "wcp/runtime_adapter.inc"

static int push_debug_api(lua_State *L, Module *m);
static int debug_task_entry(lua_State *L);
static void debug_failure(Module *m, const char *operation, uint64_t request_id, uint64_t task_id);
static int native_require(lua_State *L, const char *name, void *context);
#include "native/runtime_adapter.inc"
#include "native/catalog.inc"

static int native_require(lua_State *L, const char *name, void *context) {
    Module *m = context;
    if (!strcmp(name, "ws.debug")) return push_debug_api(L, m);
    if (!strcmp(name, "ws.admin")) return push_admin_api(L, m);
#ifdef WS_RUNTIME_TESTING
    if (!strcmp(name, "ws.test")) return push_test_api(L, m);
#else
    if (!strcmp(name, "ws.test")) return luaL_error(L, "TEST_MODE_REQUIRED");
#endif
    if (!strcmp(name, "ws.module")) return push_module_api(L, m);
    if (!strcmp(name, "ws.bytebuf")) return ws_bytebuf_open(L);
    if (!strcmp(name, "ws.wcp")) return push_wcp_api(L, m);
    if (!strcmp(name, "ws.net")) return push_net_api(L, m);
    if (!strcmp(name, "ws.shared")) return ws_shared_push_api(L, m->rt->shared, m->name, m->incarnation);
    if (!strcmp(name, "ws.log"))
        return ws_log_push_api(L, m->rt->logger, log_guard, log_context, m);
    if (!strcmp(name, "ws.conf")) {
        int first = lua_gettop(L) + 1;
        push_module_api(L, m);
        ws_shared_push_api(L, m->rt->shared, m->name, m->incarnation);
        ws_log_push_api(L, m->rt->logger, log_guard, log_context, m);
        ws_conf_push_registered_api(L, m->rt->config_directory, shared_guard, m, m->rt->configuration,
                        first + 1, first, first + 2);
        lua_replace(L, first);
        lua_settop(L, first);
        return 1;
    }
    return 0;
}

#include "diagnostics/runtime_adapter.inc"
#include "admin/runtime_adapter.inc"
#include "diagnostics/debug_tools.inc"
#include "debugger/runtime_adapter.inc"

static int coroutine_control_continue(lua_State *L, int status, lua_KContext context) {
    Module *m = lua_touserdata(L, lua_upvalueindex(3));
    lua_State *target = (lua_State *)(uintptr_t)context;
    if (target && (m->rt->monitor || m->rt->profiler || m->rt->debugger || shutdown_hook_count(m->rt,L))) {
        int state = lua_status(target);
        runtime_diagnostic_leave(m->rt, target, state);
        if (state != LUA_YIELD && m->rt->profiler) ws_profiler_unregister_coroutine(m->rt->profiler, target);
    }
    if (status != LUA_OK && status != LUA_YIELD) return lua_error(L);
    return lua_gettop(L);
}

static int coroutine_control(lua_State *L) {
    bool closing = lua_toboolean(L, lua_upvalueindex(2));
    lua_State *target = closing && lua_isnoneornil(L, 1) ? L : lua_tothread(L, 1);
    if (target && *(Task **)lua_getextraspace(target))
        return luaL_error(L, "MANAGED_COROUTINE: framework tasks are owned by the scheduler");
    Module *m = lua_touserdata(L, lua_upvalueindex(3));
    lua_State *observed = NULL;
    if (target && (m->rt->monitor || m->rt->profiler || m->rt->debugger || shutdown_hook_count(m->rt,L))) {
        runtime_observe_coroutine(m, L, target, 0);
        bool running = target == L;
        for (unsigned i = 0; i < m->rt->diagnostic_depth; ++i)
            running |= m->rt->diagnostic_stack[i] == target;
        if (!running) { runtime_diagnostic_enter(m->rt, target); observed = target; }
    }
    int nargs = lua_gettop(L);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_insert(L, 1);
    if (!observed) {
        lua_callk(L, nargs, LUA_MULTRET, 0, coroutine_control_continue);
        return lua_gettop(L);
    }
    int status = lua_pcallk(L, nargs, LUA_MULTRET, 0, (lua_KContext)(uintptr_t)observed,
                           coroutine_control_continue);
    return coroutine_control_continue(L, status, (lua_KContext)(uintptr_t)observed);
}

static int bootstrap(lua_State *L) {
    Module *m = lua_touserdata(L, 1);
    runtime_observe_coroutine(m, L, L, 0);
    runtime_diagnostic_enter(m->rt, L);
    luaL_openlibs(L);
    ws_bytebuf_bind(L, m->buffers);
#ifdef WS_RUNTIME_TESTING
    lua_State *control = m->rt->test->control;
    lua_rawgeti(control, LUA_REGISTRYINDEX, m->rt->test->spec_ref);
    lua_getfield(control, -1, "_seed");
    lua_Integer seed = lua_isinteger(control, -1) ? lua_tointeger(control, -1) : 1;
    lua_pop(control, 2);
    lua_getglobal(L, "math"); lua_getfield(L, -1, "randomseed");
    lua_pushinteger(L, seed); lua_call(L, 1, 0); lua_pop(L, 1);
#endif
    /* Business Lua owns its standard libraries and native loading policy.
     * ws_loader_install appends the framework searcher without replacing require. */
    lua_getglobal(L, "coroutine");
    lua_getfield(L, -1, "resume");
    lua_pushboolean(L, 0);
    lua_pushlightuserdata(L, m);
    lua_pushcclosure(L, coroutine_control, 3);
    lua_setfield(L, -2, "resume");
    lua_getfield(L, -1, "close");
    lua_pushboolean(L, 1);
    lua_pushlightuserdata(L, m);
    lua_pushcclosure(L, coroutine_control, 3);
    lua_setfield(L, -2, "close");
    {
        lua_getfield(L, -1, "create");
        lua_pushlightuserdata(L, m);
        lua_pushcclosure(L, coroutine_observed_create, 2);
        lua_setfield(L, -2, "create");
        static const char wrap[] =
            "local create,resume,close=...; return function(fn) "
            "local co=create(fn); return function(...) local r=table.pack(resume(co,...)); "
            "if not r[1] then local ok,e=close(co); error(ok and r[2] or e,0) end; "
            "return table.unpack(r,2,r.n) end end";
        if (luaL_loadbufferx(L, wrap, sizeof wrap - 1, "@builtin/ws/coroutine.lua", "t") != LUA_OK)
            return lua_error(L);
        lua_getfield(L, -2, "create");
        lua_getfield(L, -3, "resume");
        lua_getfield(L, -4, "close");
        lua_call(L, 3, 1);
        lua_setfield(L, -2, "wrap");
    }
    lua_pop(L, 1);
    ws_shared_set_guard(L, shared_guard, m);
    ws_loader_set_native(m->loader, native_require, m);
#ifdef WS_RUNTIME_TESTING
    const unsigned library_profile = WS_LUALIB_TEST;
#else
    const unsigned library_profile = WS_LUALIB_SERVER;
#endif
    ws_loader_set_library(m->loader, ws_lualib_loader_require,
                          ws_lualib_contains,
                          ws_lualib_source_lookup,
                          ws_lualib_is_caller,
                          (void *)(uintptr_t)library_profile);
    ws_loader_install(L, m->loader);
    const char *entry = m->def->entry;
#ifdef WS_RUNTIME_TESTING
    if (m->test_host) entry = m->rt->test->file;
#endif
    int status;
    if (m->def->native_library
#ifdef WS_RUNTIME_TESTING
        && !m->test_host
#endif
    ) { native_bootstrap(L, m); status = LUA_OK; }
    else status = ws_loader_load_entry(L, m->loader, entry);
    if (status != LUA_OK) return lua_error(L);
    if (!lua_istable(L, -1)) return luaL_error(L, "INVALID_ENTRY: entry must return an export table");
    if (lua_getmetatable(L, -1)) return luaL_error(L, "INVALID_ENTRY: exports must be a plain table");
#ifdef WS_RUNTIME_TESTING
    if (m->test_host) {
        m->has_startup = false;
        m->exports_ref = luaL_ref(L, LUA_REGISTRYINDEX);
        return 0;
    }
#endif
    lua_getfield(L, -1, m->def->startup);
    m->has_startup = !lua_isnil(L, -1);
    if (m->has_startup && !lua_isfunction(L, -1))
        return luaL_error(L, "INVALID_ENTRY: startup must be a function");
    lua_pop(L, 1);
    lua_getfield(L,-1,m->def->shutdown ? m->def->shutdown : "shutdown");
    if (!lua_isnil(L,-1) && !lua_isfunction(L,-1)) return luaL_error(L,"INVALID_ENTRY: shutdown must be a function");
    m->shutdown_ref=lua_isnil(L,-1) ? (lua_pop(L,1),LUA_NOREF) : luaL_ref(L,LUA_REGISTRYINDEX);
    m->exports_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

static int module_boot(Module *m) {
    Runtime *rt = m->rt;
    m->previous_incarnation = m->prepared_incarnation ? 0 : m->incarnation;
    m->state = M_LOADING;
    m->loading = true;
    m->closing = false;
    m->fatal = false;
    m->paused = false;
    m->failure[0] = 0;
    m->native_state = NULL;
    m->native_created = false;
    m->consumer_ref = m->exports_ref = m->shutdown_ref = LUA_NOREF;
    m->shutdown_pending=m->shutdown_started=m->shutdown_complete=false;
    m->shutdown_deadline=0;
    if (!m->prepared_incarnation && rt->next_incarnation == INT64_MAX) {
        copy_error(m->failure, sizeof m->failure, "INCARNATION_EXHAUSTED");
        goto failed;
    }
    if(!m->prepared_incarnation)m->incarnation = ++rt->next_incarnation;
    m->prepared_incarnation=false;
    m->task_cpu_ns = 0; m->cpu_seen = rt->stats_enabled;
    m->cpu_available = rt->stats_cpu_available;
    m->native_identity = (WsNativeInstanceV1){sizeof(WsNativeInstanceV1), m->name,
        m->def->name, m->number, m->incarnation};
    ws_shared_attach(rt->shared, m->name, m->incarnation);
    m->buffers = ws_buf_owner_create(rt->buffers, m->failure, sizeof m->failure);
    if (!m->buffers) goto failed;
    m->L = runtime_new_state(rt);
    if (!m->L) { copy_error(m->failure, sizeof m->failure, "OUT_OF_MEMORY"); goto failed; }
    m->admin_allocator = NULL; m->admin_allocator_context = NULL; m->admin_budget = NULL;
    *(Task **)lua_getextraspace(m->L) = NULL;
#ifdef WS_RUNTIME_TESTING
    m->test_api_ref = LUA_NOREF;
    lua_setwarnf(m->L, test_warning, m);
#else
    lua_setwarnf(m->L, runtime_warning, m);
#endif
    lua_pushcfunction(m->L, bootstrap);
    lua_pushlightuserdata(m->L, m);
    int boot_status = lua_pcall(m->L, 1, 0, 0);
    runtime_diagnostic_leave(rt, m->L, boot_status);
    if (boot_status != LUA_OK) {
        copy_error(m->failure, sizeof m->failure, lua_error_text(m->L));
        goto failed;
    }
    m->loading = false;
    m->state = M_STARTING;
    if (m->has_startup) {
        WsPayload args;
        if (!payload_copy(&args, &m->startup_args)) { copy_error(m->failure, sizeof m->failure, "OUT_OF_MEMORY"); goto failed; }
        if (!new_task(m, K_STARTUP, &args, NULL, LUA_NOREF, false, LUA_NOREF, 0)) {
            ws_payload_clear(&args);
            copy_error(m->failure, sizeof m->failure, "OUT_OF_MEMORY");
            goto failed;
        }
    } else { m->state = M_READY; m->ever_ready = true; m->restart_pending = false; m->restart_starting = false; }
    return 1;
failed:
    m->loading = false;
    m->closing = true;
    ws_shared_revoke(rt->shared, m->name, m->incarnation);
    ws_wcp_close_owner(rt->wcp, m->incarnation);
    if (rt->net) ws_net_close_owner(rt->net, m->incarnation);
    ws_buf_owner_close(m->buffers);
    if (m->L) {
        admin_prepare_vm_close(m);
        const void *configuration_vm=lua_topointer(m->L,LUA_REGISTRYINDEX);
        lua_close(m->L);
        ws_conf_registry_release_vm(rt->configuration,configuration_vm);
        admin_vm_closed(m);
        debug_vm_closed(m);
        runtime_observe_vm_close(m);
        ws_loader_clear_admin(m->loader);
        m->L = NULL;
    }
    native_destroy_instance(m);
    ws_buf_owner_release(m->buffers); m->buffers = NULL;
    ws_cache_release(m->cache_lease);m->cache_lease=NULL;
    m->closing = false;
    m->state = M_FAILED;
    return 0;
}

static bool instance_number_reserved(Runtime *rt,Definition *d,uint64_t number){
    for(Module *m=rt->modules;m;m=m->next)
        if(m->def==d && m->number==number)return true;
    return false;
}
static Module *create_instance(Runtime *rt, Definition *d, uint64_t requested, const WsPayload *args,
                               char *error, size_t error_cap) {
    return create_instance_named(rt,d,requested,NULL,args,error,error_cap);
}
static Module *create_instance_named(Runtime *rt, Definition *d, uint64_t requested,
                                     const char *custom_name,const WsPayload *args,char *error,size_t error_cap) {
    char name[128];
    uint64_t number = requested;
    if (!d->multiple) {
        Module *existing = find_module(rt, d->name);
        if (existing) {
            if(existing->def!=d){copy_error(error,error_cap,"INSTANCE_NAME_CONFLICT");return NULL;}
            if (existing->state != M_CLOSED && existing->state != M_FAILED) return existing;
            copy_error(error, error_cap, "INSTANCE_RESERVED: use module.restart");
            return NULL;
        }
        snprintf(name, sizeof name, "%s", d->name);
    } else {
        if(custom_name && find_module(rt,custom_name)){
            copy_error(error,error_cap,"INSTANCE_NAME_CONFLICT");return NULL;
        }
        if (!number) {
            if (!d->next_number || d->next_number > INT64_MAX) {
                copy_error(error, error_cap, "INSTANCE_ID_EXHAUSTED"); return NULL;
            }
            do {
                number = d->next_number++;
                snprintf(name, sizeof name, "%s#%" PRIu64, d->name, number);
            } while ((find_module(rt, name) || instance_number_reserved(rt,d,number)) && d->next_number <= INT64_MAX);
        } else snprintf(name, sizeof name, "%s#%" PRIu64, d->name, number);
        if (find_module(rt, name) || instance_number_reserved(rt,d,number)) { copy_error(error, error_cap, "INSTANCE_ID_CONFLICT"); return NULL; }
        if(custom_name)snprintf(name,sizeof name,"%s",custom_name);
    }
    if (rt->instance_count >= rt->max_instances) { copy_error(error, error_cap, "INSTANCE_BUDGET_EXCEEDED"); return NULL; }
    Module *m = calloc(1, sizeof *m);
    if (!m) { copy_error(error, error_cap, "OUT_OF_MEMORY"); return NULL; }
    m->rt = rt;
    m->def = d;
    m->name = strdup(name);
#ifdef WS_RUNTIME_TESTING
    m->test_host = !strcmp(name, rt->test->host_name);
    m->test_api_ref = LUA_NOREF;
#endif
    m->number = number;
    m->custom_name=custom_name!=NULL;
    m->serial = ++rt->next_serial;
    m->desired = true;
    m->exports_ref = m->consumer_ref = m->shutdown_ref = LUA_NOREF;
    if (!m->name || !payload_copy(&m->startup_args, args)) {
        free(m->name); free(m); copy_error(error, error_cap, "OUT_OF_MEMORY"); return NULL;
    }
    if(source_initial_needed(m)){
        if(rt->next_incarnation==INT64_MAX){ws_payload_clear(&m->startup_args);free(m->name);free(m);copy_error(error,error_cap,"INCARNATION_EXHAUSTED");return NULL;}
        m->incarnation=++rt->next_incarnation;m->prepared_incarnation=true;m->source_pending=true;m->state=M_LOADING;
        if(rt->modules_tail)rt->modules_tail->next=m;else rt->modules=m;
        rt->modules_tail=m;++rt->instance_count;
        return m;
    }
    m->loader = restart_capture_current(m, error, error_cap);
    if (!m->loader) { ws_payload_clear(&m->startup_args); free(m->name); free(m); return NULL; }
#ifdef WS_RUNTIME_TESTING
    char fingerprint[32];
    snprintf(fingerprint, sizeof fingerprint, "%016" PRIx64, ws_loader_fingerprint(m->loader));
    if (!d->extension && strcmp(fingerprint, rt->test->fingerprint)) {
        ws_loader_destroy(m->loader); ws_payload_clear(&m->startup_args);
        free(m->name); free(m); copy_error(error, error_cap, "SOURCE_CHANGED"); return NULL;
    }
#endif
    /* Reserve the exact name before VM startup, including all failure paths. */
    if (rt->modules_tail) rt->modules_tail->next = m;
    else rt->modules = m;
    rt->modules_tail = m;
    ++rt->instance_count;
    if (!module_boot(m)) { lifecycle_error(m,"boot",m->failure,m->previous_incarnation,m->incarnation);copy_error(error, error_cap, m->failure); return NULL; }
    return m;
}

static void finish_task(Task *task, int status, int nresults) {
    Module *m = task->module;
    if (m->rt->profiler) ws_profiler_event(m->rt->profiler, "task.finish", m->name, task->id, task->reply ? task->reply->id : 0);
    if (task->kind == K_ADMIN) { admin_finish(task, status, nresults); return; }
    if (task->kind == K_SHUTDOWN) { shutdown_finish_task(task,status);return; }
    runtime_debug_task_failed(task, status);
    char diagnostic[3072];
    if (status != LUA_OK) {
        int prefix = snprintf(diagnostic, sizeof diagnostic, "module=%s incarnation=%" PRIu64 " task=%" PRIu64 ": ",
                              m->name, m->incarnation, task->id);
        size_t offset = prefix > 0 && prefix < (int)sizeof diagnostic ? (size_t)prefix : 0;
        ws_fault_lua_error(task->co, diagnostic + offset, sizeof diagnostic - offset);
    }
    const char *failure = status == LUA_OK ? NULL : diagnostic;
#ifdef WS_RUNTIME_TESTING
    if (task->kind == K_TEST) {
        TestContext *test = m->rt->test;
        if (failure) test_error(m->rt, "test", failure);
        else if (nresults != 1 || !lua_istable(task->co, -1))
            test_error(m->rt, "test", "INVALID_TEST_RESULT");
        else {
            char error[256];
            if (!ws_payload_encode(task->co, lua_gettop(task->co), 1, 4 * 1024 * 1024,
                                   &test->result, error, sizeof error)) test_error(m->rt, "result", error);
        }
        test->done = true;
        task->state = T_DONE;
        return;
    }
    if (task->kind == K_STARTUP && failure) {
        if (!m->rt->test->active) m->rt->test->boot_failed = true;
        test_error(m->rt, m->name, failure);
    }
#endif
    if (task->reply && !task->reply->settled) {
        if (failure) {
            char error[256];
            snprintf(error, sizeof error, "HANDLER_ERROR: %.220s", failure);
            call_settle(task->reply, error);
        } else {
            char error[256];
            if (!ws_payload_encode_ex(task->co, lua_gettop(task->co) - nresults + 1, nresults, true,
                                   task->reply->source->def->max_payload,
                                   &task->reply->response, error, sizeof error))
                call_settle(task->reply, error);
            else call_settle(task->reply, NULL);
        }
    } else if (failure && !m->fatal && task->kind != K_STARTUP) report(task->rt, m->name, failure);
    if (task->kind == K_STARTUP) {
        if (failure) {
            m->fatal = true;
            copy_error(m->failure, sizeof m->failure, failure);
            lifecycle_error(m,m->restart_starting?"restart.init":"init",m->failure,m->previous_incarnation,m->incarnation);
        } else if (m->state == M_STARTING) {
            m->state = M_READY;
            m->signal_debug_start = false;
            m->ever_ready = true;
            if (m->restart_starting) { m->restart_pending = false; m->restart_starting = false; m->restart_error[0] = 0; }
        }
    }
    task->state = T_DONE;
}

static bool dispatch_one(Module *m, Queue *q, bool group) {
    Definition *d = m->def;
    if (!q->head || m->active >= d->max_active || m->shutdown_pending) return false;
    bool consumer = group || d->pull;
    if (consumer && (m->paused || m->consumer_ref == LUA_NOREF || m->consumer_active >= m->credit))
        return false;
    if (group && m->state != M_READY)
        return false;
    if (!group && m->state != M_READY && m->state != M_QUIESCING) return false;
    Message *msg = queue_pop(q);
    if (m->rt->profiler) ws_profiler_event(m->rt->profiler, "mq.dequeue", m->name, 0, msg->call ? msg->call->id : 0);
    if (msg->call && msg->call->settled) { message_destroy(m->rt, msg); return true; }
    if (group && msg->call) {
        msg->call->destination = m;
        msg->call->destination_incarnation = m->incarnation;
    }
    int handler = consumer ? m->consumer_ref : LUA_NOREF;
    size_t bytes = ws_payload_charge(&msg->payload);
    Task *task = new_task(m, msg->call ? K_REQUEST : K_EVENT, &msg->payload, msg->call, handler, consumer, LUA_NOREF, 0);
    if (!task) {
        if (msg->call) call_settle(msg->call, "OUT_OF_MEMORY");
        else report(m->rt, m->name, "OUT_OF_MEMORY: cannot create accepted event task");
        message_destroy(m->rt, msg);
    } else {
#ifdef WS_RUNTIME_TESTING
        task->case_owned = msg->case_owned;
#endif
        if (group) {
            task->group_owner = d;
            task->group_bytes = bytes;
            ++d->group_inflight;
            d->group_inflight_bytes += bytes;
        }
        msg->call = NULL; /* the task owns the message's reply reference */
        free(msg);
    }
    return true;
}

static void close_module(Module *m, const char *reason) {
    Runtime *rt = m->rt;
    runtime_wcp_log(rt);
    m->closing = true;
    if (m->shutdown_pending && !m->shutdown_complete && !m->shutdown_error[0]) {
        copy_error(m->shutdown_error,sizeof m->shutdown_error,"SHUTDOWN_INTERRUPTED: module failed during shutdown");
        lifecycle_error(m,"shutdown",m->shutdown_error,m->incarnation,0);
    }
    ws_wcp_close_owner(rt->wcp, m->incarnation);
    if (rt->net) ws_net_close_owner(rt->net, m->incarnation);
    ws_buf_owner_close(m->buffers);
    ws_shared_revoke(rt->shared, m->name, m->incarnation);
    /* First detach waits owned by this VM, then fail calls bound to this VM. */
    for (Task *t = rt->tasks; t; t = t->next) if (t->module == m && t->waiting) {
        Call *call = t->waiting;
        call->waiter = NULL;
        call->settled = true;
        for (Definition *d = rt->definitions; d; d = d->next) remove_call_from_queue(rt, &d->group, call);
        for (Module *other = rt->modules; other; other = other->next) remove_call_from_queue(rt, &other->mq, call);
        t->waiting = NULL;
        call_release(rt, call);
    }
    for (Call *call = rt->calls; call; call = call->next)
        if (!call->settled && call->destination == m && call->destination_incarnation == m->incarnation)
            call_settle(call, reason);
    while (m->mq.head) message_destroy(rt, queue_pop(&m->mq));
    Task **slot = &rt->tasks;
    rt->tasks_tail = NULL;
    while (*slot) {
        Task *t = *slot;
        if (t->module == m) {
            *slot = t->next;
            if (t->reply) call_settle(t->reply, reason);
            task_free(t, true);
        } else { rt->tasks_tail = t; slot = &t->next; }
    }
    if (m->L) {
        admin_prepare_vm_close(m);
        const void *configuration_vm=lua_topointer(m->L,LUA_REGISTRYINDEX);
        lua_close(m->L);
        ws_conf_registry_release_vm(rt->configuration,configuration_vm);
        admin_vm_closed(m);
        debug_vm_closed(m);
        runtime_observe_vm_close(m);
        ws_loader_clear_admin(m->loader);
        m->L = NULL;
    }
    native_destroy_instance(m);
    ws_buf_owner_release(m->buffers); m->buffers = NULL;
    ws_cache_release(m->cache_lease);m->cache_lease=NULL;
    m->consumer_ref = m->exports_ref = m->shutdown_ref = LUA_NOREF;
    m->active = m->consumer_active = m->sessions = 0;
    m->closing = false;
    m->shutdown_pending=false;m->shutdown_started=false;m->shutdown_complete=true;
    m->state = m->fatal ? M_FAILED : M_CLOSED;
}

static void schedule_restart(Module *m) {
    if (!m->desired || !m->def->auto_restart || m->rt->shutting_down) return;
    if (m->restart_attempts >= m->def->restart_limit) {
        lifecycle_error(m,"restart.supervision","RESTART_LIMIT",m->incarnation,0);
        report(m->rt, m->name, "RESTART_LIMIT");
        m->desired = false;
        return;
    }
    uint64_t delay = m->def->restart_delay;
    for (unsigned i = 0; i < m->restart_attempts && delay < m->def->restart_max_delay; ++i)
        delay = delay > m->def->restart_max_delay / 2 ? m->def->restart_max_delay : delay * 2;
    ++m->restart_attempts;
    m->restart_at = deadline_after(runtime_clock_ms(m->rt), delay);
    m->restart_pending = true;
}

static bool run_iteration(Runtime *rt, uint64_t *next_deadline) {
    signal_debug_poll(rt);
    runtime_monitor_poll(rt);
    runtime_debug_poll(rt);
    bool progressed = false;
    rt->now = runtime_clock_ms(rt);
    progressed |= runtime_net_poll(rt, 0);
    *next_deadline = UINT64_MAX;
    progressed |= runtime_wcp_poll(rt, next_deadline);
    progressed |= source_poll(rt,next_deadline);
    progressed |= cache_jobs_poll(rt,next_deadline);
    for (Task *t = rt->tasks; t; t = t->next) {
        admin_cancel_poll(t);
        if (t->kind == K_ADMIN && t->state != T_DONE && t->reply->admin->deadline < *next_deadline)
            *next_deadline = t->reply->admin->deadline;
        if (t->state == T_LOAD) {
            Module *target = t->load_target;
            const char *error = NULL;
            if (!target || target->incarnation != t->load_incarnation) error = "MODULE_RESTARTED";
            else if (target->fatal || target->state == M_FAILED) error = "MODULE_START_FAILED";
            else if (target->state == M_CLOSED || target->state == M_QUIESCING) error = "MODULE_STOPPING";
            else if (target->state != M_READY && t->deadline <= rt->now) error = "TIMEOUT";
            if (error || (target && target->state == M_READY)) {
                if (error) copy_error(t->load_error, sizeof t->load_error, error);
                t->state = T_READY; progressed = true;
            } else if (t->deadline < *next_deadline) *next_deadline = t->deadline;
        }
        if ((t->state == T_SLEEP || t->state == T_RPC) && t->deadline <= rt->now) {
            if (t->state == T_RPC) {
                Call *call = t->waiting;
                call_settle(call, "TIMEOUT");
                for (Definition *d = rt->definitions; d; d = d->next) remove_call_from_queue(rt, &d->group, call);
                for (Module *m = rt->modules; m; m = m->next) remove_call_from_queue(rt, &m->mq, call);
            } else t->state = T_READY;
            progressed = true;
        } else if ((t->state == T_SLEEP || t->state == T_RPC) && t->deadline < *next_deadline)
            *next_deadline = t->deadline;
        if (t->state == T_READY && !t->module->fatal) {
            t->state = T_RUNNING;
            int nresults = 0;
#ifdef WS_RUNTIME_TESTING
            rt->executing = t;
#endif
            AdminJob *admin_job = t->kind == K_ADMIN ? t->reply->admin : NULL;
            Module *previous_shutdown=rt->shutdown_running;
            if (t->kind==K_SHUTDOWN) rt->shutdown_running=t->module;
            AdminBudgetFrame budget;
            if (admin_job) admin_budget_enter(&budget, admin_job);
            runtime_diagnostic_enter(rt, t->co);
            uint64_t cpu_start = 0, stats_generation = rt->stats_generation;
            bool measure_cpu = rt->stats_enabled;
            bool cpu_known = measure_cpu && admin_thread_cpu(&cpu_start);
            int status = lua_resume(t->co, NULL, 0, &nresults);
            if (measure_cpu && rt->stats_enabled && stats_generation == rt->stats_generation) {
                uint64_t cpu_end;
                bool end_known = admin_thread_cpu(&cpu_end);
                t->module->cpu_seen = true;
                if (cpu_known && end_known && cpu_end >= cpu_start) {
                    uint64_t delta = cpu_end - cpu_start;
                    t->module->task_cpu_ns = delta > UINT64_MAX - t->module->task_cpu_ns ? UINT64_MAX : t->module->task_cpu_ns + delta;
                } else t->module->cpu_available = false;
            }
            runtime_diagnostic_leave(rt, t->co, status);
            if (admin_job) admin_budget_leave(&budget);
            rt->shutdown_running=previous_shutdown;
#ifdef WS_RUNTIME_TESTING
            rt->executing = NULL;
#endif
            if (status == LUA_YIELD) {
                if (t->kind==K_SHUTDOWN && t->module->shutdown_error[0]) shutdown_finish_task(t,LUA_YIELD);
                else if (admin_job && admin_job->error[0]) {
                    admin_finish(t, LUA_YIELD, 0);
                } else if (t->state == T_RUNNING) {
                    lua_settop(t->co, 0);
                    const char *error = "UNMANAGED_YIELD: use module.sleep/call";
                    if (t->reply) call_settle(t->reply, error);
                    else report(rt, t->module->name, error);
                    if (t->kind == K_STARTUP) {
                        t->module->fatal = true;
                        copy_error(t->module->failure, sizeof t->module->failure, error);
                    }
                    t->state = T_DONE;
                }
            } else finish_task(t, status, nresults);
            progressed = true;
        }
    }
    /* __close may enqueue/spawn. Run it while the intrusive list and its tail
       are intact, then unlink DONE tasks without executing user code. */
    for (Task *t = rt->tasks; t; t = t->next) {
        if (t->state == T_DONE && !t->co_closed) {
            AdminJob *admin_job = t->kind == K_ADMIN && t->reply ? t->reply->admin : NULL;
            AdminBudgetFrame budget;
            if (admin_job) admin_budget_enter(&budget, admin_job);
            close_task_thread(t);
            if (admin_job) admin_budget_leave(&budget);
            t->co_closed = true;
        }
    }
    Task **slot = &rt->tasks;
    rt->tasks_tail = NULL;
    while (*slot) {
        Task *t = *slot;
        if (t->state == T_DONE) { *slot = t->next; task_free(t, false); }
        else { rt->tasks_tail = t; slot = &t->next; }
    }
    for (Module *m = rt->modules; m; m = m->next) {
        if (m->fatal && m->L) {
            bool candidate_owned=rt->restart_target==m && rt->restart_job && m->desired;
            if (m->def->startup_required && !m->ever_ready && m->state == M_STARTING)
                rt->system_startup_failed = true;
            if (m->restart_starting) {
                copy_error(m->restart_error, sizeof m->restart_error, m->failure);
                m->restart_starting = false;
                m->restart_pending = false;
            }
            close_module(m, "MODULE_RESTARTED");
            if (candidate_owned || m->restart_preparing) { /* A prepared candidate already owns the next boot. */ }
            else if (m->def->auto_restart && m->desired) schedule_restart(m);
            else if (!m->signal_debug_start) report(rt, m->name, m->failure);
            m->signal_debug_start = false;
            progressed = true;
        }
        if (m->restart_pending && !m->restart_preparing && !m->restart_starting) {
            if (m->shutdown_pending) { /* Candidate commit waits for the lifecycle callback. */ }
            else
            if (m->restart_at <= rt->now) {
                if (m->desired) {
                    char error[2048];
                    if (!restart_request(m, true, error, sizeof error)) {
                        if (!strcmp(error, "RESTART_BUSY")) m->restart_at = deadline_after(rt->now, 10);
                        else { copy_error(m->restart_error, sizeof m->restart_error, error); m->restart_pending = false; schedule_restart(m); }
                    }
                } else {
                    m->restart_pending = false;
                }
                progressed = true;
            } else if (m->restart_at < *next_deadline) *next_deadline = m->restart_at;
        }
        if (m->L && !m->fatal) {
            progressed |= shutdown_poll(m,next_deadline);
            if (m->def->pull && m->prefer_group) {
                progressed |= dispatch_one(m, &m->def->group, true);
                progressed |= dispatch_one(m, &m->mq, false);
            } else {
                progressed |= dispatch_one(m, &m->mq, false);
                if (m->def->pull) progressed |= dispatch_one(m, &m->def->group, true);
            }
            m->prefer_group = !m->prefer_group;
            if (m->shutdown_complete || (m->state == M_QUIESCING && !m->shutdown_pending && !m->active && !m->mq.count)) {
                close_module(m, "MODULE_STOPPED");
                progressed = true;
            }
        }
    }
    progressed |= restart_poll(rt, next_deadline);
    if (rt->net) {
        uint64_t deadline = ws_net_next_deadline(rt->net);
        if (deadline < *next_deadline) *next_deadline = deadline;
        if (ws_net_has_live(rt->net) && *next_deadline == UINT64_MAX)
            *next_deadline = deadline_after(rt->now, 10);
    }
    return progressed;
}

static char *field_string(lua_State *L, int table, const char *field, const char *fallback) {
    lua_getfield(L, table, field);
    const char *s;
    if (lua_isnil(L, -1)) s = fallback;
    else {
        luaL_checktype(L, -1, LUA_TSTRING);
        size_t length;
        s = lua_tolstring(L, -1, &length);
        if (memchr(s, 0, length)) luaL_error(L, "INVALID_CONFIG: %s contains NUL", field);
    }
    char *copy = s ? strdup(s) : NULL;
    lua_pop(L, 1);
    if (s && !copy) luaL_error(L, "OUT_OF_MEMORY");
    return copy;
}

static uint64_t field_positive(lua_State *L, int table, const char *field, uint64_t fallback) {
    lua_getfield(L, table, field);
    lua_Integer n = lua_isnil(L, -1) ? (lua_Integer)fallback : luaL_checkinteger(L, -1);
    lua_pop(L, 1);
    if (n <= 0) luaL_error(L, "INVALID_CONFIG: %s must be positive", field);
    return (uint64_t)n;
}

static bool field_boolean(lua_State *L, int table, const char *field, bool fallback) {
    lua_getfield(L, table, field);
    if (!lua_isnil(L, -1) && !lua_isboolean(L, -1)) luaL_error(L, "INVALID_CONFIG: %s must be boolean", field);
    bool value = lua_isnil(L, -1) ? fallback : lua_toboolean(L, -1);
    lua_pop(L, 1);
    return value;
}

#include "restart/runtime_adapter.inc"
#include "restart/shutdown.inc"
#include "restart/log.inc"
#include "cache/runtime_adapter.inc"
#include "diagnostics/signal_debug.inc"

static void configure_conf_files(lua_State *L, Runtime *rt, int config) {
    lua_getfield(L,config,"conf_files");
    if (!lua_isnil(L,-1)) {
        luaL_checktype(L,-1,LUA_TTABLE);
        if (lua_getmetatable(L,-1)) luaL_error(L,"INVALID_CONFIG: conf_files must be a plain array");
        int files=lua_gettop(L);
        size_t length=lua_rawlen(L,files), count=0;
        if (length>128) luaL_error(L,"INVALID_CONFIG: at most 128 conf_files are allowed");
        lua_pushnil(L);
        while (lua_next(L,files)) {
            if (!lua_isinteger(L,-2) || lua_tointeger(L,-2)<1 || (uint64_t)lua_tointeger(L,-2)>length)
                luaL_error(L,"INVALID_CONFIG: conf_files must be a dense array");
            ++count; lua_pop(L,1);
        }
        if (count!=length) luaL_error(L,"INVALID_CONFIG: conf_files must be a dense array");
        for (size_t index=1;index<=length;++index) {
            lua_rawgeti(L,files,(lua_Integer)index);
            if (lua_type(L,-1)!=LUA_TSTRING) luaL_error(L,"INVALID_CONFIG: conf_files entries must be paths");
            size_t bytes; const char *path=lua_tolstring(L,-1,&bytes);
            if (!bytes || bytes>=PATH_MAX || memchr(path,0,bytes))
                luaL_error(L,"INVALID_CONFIG: invalid conf_files path");
            ws_conf_registry_preload(L,rt->configuration,rt->config_directory,path);
            lua_pop(L,1);
        }
    }
    lua_pop(L,1);
    if (rt->options.configuration_file_count>128 ||
        (rt->options.configuration_file_count && !rt->options.configuration_files))
        luaL_error(L,"INVALID_CONFIG: invalid startup configuration file list");
    for (size_t index=0;index<rt->options.configuration_file_count;++index) {
        const char *path=rt->options.configuration_files[index];
        if (!path || !*path || strlen(path)>=PATH_MAX)
            luaL_error(L,"INVALID_CONFIG: invalid --conf path");
        ws_conf_registry_preload(L,rt->configuration,rt->config_directory,path);
    }
}

#ifndef WS_RUNTIME_TESTING
#include "loader/config_policy.inc"
#endif

static int configure(lua_State *L) {
    Runtime *rt = lua_touserdata(L, 1);
    const char *path = lua_isnil(L, 2) ? NULL : luaL_checkstring(L, 2);
    system_validate_startup(L, rt);
    if (!path && !rt->options.startup_module_count)
        return luaL_error(L, "CONFIG_REQUIRED: configuration or startup system modules required");
    char extension_error[1024];
    if (!ws_io_initialize(extension_error, sizeof extension_error))
        return luaL_error(L, "%s", extension_error);
#ifdef WS_RUNTIME_TESTING
    lua_rawgeti(L, LUA_REGISTRYINDEX, rt->test->config_ref);
#else
    if (path) {
        configuration_check_source_path(L, path);
        configuration_policy_install(L);
        if (ws_compiler_loadfile(L, path) != LUA_OK) return lua_error(L);
        lua_call(L, 0, 1);
    } else {
        /* A system-only launch has no business source snapshot. Construct the
         * same trusted configuration shape directly, without a temp file. */
        lua_createtable(L, 0, 2);
        lua_newtable(L); lua_setfield(L, -2, "modules");
        lua_newtable(L); lua_setfield(L, -2, "start");
    }
#endif
    luaL_checktype(L, -1, LUA_TTABLE);
    int config = lua_gettop(L);
    configure_network(L, rt, config);
    if (path) {
        char *root_spec = field_string(L, config, "source_root", ".");
        char config_path[PATH_MAX], root_path[PATH_MAX];
        if (!realpath(path, config_path)) { free(root_spec); return luaL_error(L, "INVALID_CONFIG: %s", strerror(errno)); }
        char *slash = strrchr(config_path, '/');
        if (slash == config_path) slash[1] = 0;
        else if (slash) *slash = 0;
        snprintf(rt->config_directory, sizeof rt->config_directory, "%s", config_path);
#ifdef WS_RUNTIME_TESTING
        snprintf(rt->config_directory, sizeof rt->config_directory, "%s", rt->test->directory);
#endif
        if (root_spec[0] == '/') snprintf(root_path, sizeof root_path, "%s", root_spec);
        else if (snprintf(root_path, sizeof root_path, "%s/%s", config_path, root_spec) >= (int)sizeof root_path) {
            free(root_spec); return luaL_error(L, "INVALID_CONFIG: source_root path too long");
        }
        free(root_spec);
        snprintf(rt->source_locator, sizeof rt->source_locator, "%s", root_path);
        char resolved_root[PATH_MAX];
        if (!realpath(root_path, resolved_root)) return luaL_error(L, "INVALID_CONFIG: source_root: %s", strerror(errno));
        snprintf(rt->source_root,sizeof rt->source_root,"%s",resolved_root);
    } else {
        if (!getcwd(rt->config_directory, sizeof rt->config_directory))
            return luaL_error(L, "INVALID_CONFIG: working directory: %s", strerror(errno));
        rt->source_root[0] = 0;
    }
    lua_getfield(L, config, "logging");
    if (!lua_isnil(L, -1)) return luaL_error(L, "INVALID_CONFIG: logging was removed; preload [log] with conf_files or --conf");
    lua_pop(L, 1);
    configure_conf_files(L, rt, config);
    char log_error[1024];
    rt->log_config = ws_log_config_create(rt->logger, rt->configuration,
                                          rt->config_directory, log_error, sizeof log_error);
    if (!rt->log_config) return luaL_error(L, "%s", log_error);
    configure_cache(L,rt,config);
    configure_module_paths(L, rt, config);
    configure_admin(L, rt, config);
    if (rt->debugger && path) {
        char source_error[1024];
        rt->debug_sources = ws_loader_create(rt->source_root, "__ws_debug_sources", source_error, sizeof source_error);
        if (!rt->debug_sources) return luaL_error(L, "%s", source_error);
    }
    rt->default_timeout = field_positive(L, config, "call_timeout_ms", 5000);
    rt->max_instances = (size_t)field_positive(L, config, "max_instances", 256);
    lua_getfield(L, config, "modules");
    luaL_checktype(L, -1, LUA_TTABLE);
    int modules = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, modules)) {
        const char *name = checked_name(L, -2);
        if (!valid_definition_name(name)) return luaL_error(L, "INVALID_MODULE_NAME: %s", name);
        if (system_builtin(name)) return luaL_error(L, "SYSTEM_MODULE_NAME_RESERVED: %s", name);
        luaL_checktype(L, -1, LUA_TTABLE);
        int item = lua_gettop(L);
        Definition *d = calloc(1, sizeof *d);
        if (!d) return luaL_error(L, "OUT_OF_MEMORY");
        d->next = rt->definitions;
        rt->definitions = d;
        d->name = strdup(name);
        char *mode = field_string(L, item, "instance_mode", "singleton");
        if (strcmp(mode, "singleton") && strcmp(mode, "multiple")) {
            free(mode); return luaL_error(L, "INVALID_CONFIG: instance_mode");
        }
        d->multiple = !strcmp(mode, "multiple");
        free(mode);
        d->entry = field_string(L, item, "entry_script", NULL);
        d->native_library = field_string(L, item, "native_library", NULL);
        d->startup = field_string(L, item, "startup_export", "init");
        d->dispatch = field_string(L, item, "dispatch_export", "dispatch");
        d->shutdown = field_string(L,item,"shutdown_export","shutdown");
        d->shutdown_timeout=field_positive(L,item,"shutdown_timeout_ms",5000);
        if (!d->shutdown || !*d->shutdown || strlen(d->shutdown)>127 || d->shutdown_timeout>60000)
            return luaL_error(L,"INVALID_CONFIG: shutdown_export/shutdown_timeout_ms");
        if (!d->name || (!!d->entry == !!d->native_library))
            return luaL_error(L, "INVALID_CONFIG: exactly one of entry_script/native_library required");
        if (d->native_library) native_resolve_config_library(L, rt, d);
        d->mq_capacity = (size_t)field_positive(L, item, "mq_capacity", 128);
        d->mq_bytes = (size_t)field_positive(L, item, "mq_bytes", 1024 * 1024);
        d->max_active = (size_t)field_positive(L, item, "max_active", 64);
        d->max_sessions = (size_t)field_positive(L, item, "max_sessions", 128);
        d->max_payload = (size_t)field_positive(L, item, "max_payload_bytes", 64 * 1024);
        d->auto_restart = field_boolean(L, item, "auto_restart", false);
        if (d->auto_restart && d->multiple) return luaL_error(L, "INVALID_CONFIG: auto_restart currently requires singleton");
        d->restart_delay = 20;
        d->restart_max_delay = 1000;
        d->restart_limit = 5;
        lua_getfield(L, item, "restart");
        if (!lua_isnil(L, -1)) {
            luaL_checktype(L, -1, LUA_TTABLE);
            d->restart_delay = field_positive(L, lua_gettop(L), "min_delay_ms", 20);
            d->restart_max_delay = field_positive(L, lua_gettop(L), "max_delay_ms", 1000);
            uint64_t attempts = field_positive(L, lua_gettop(L), "max_attempts", 5);
            if (attempts > 100000 || d->restart_delay > d->restart_max_delay)
                return luaL_error(L, "INVALID_CONFIG: restart limits");
            d->restart_limit = (unsigned)attempts;
        }
        lua_pop(L, 1);
        d->next_number = 1;
        lua_getfield(L, item, "routing");
        if (!lua_isnil(L, -1)) {
            luaL_checktype(L, -1, LUA_TTABLE);
            int routing = lua_gettop(L);
            char *mode_value = field_string(L, routing, "mode", "push");
            if (strcmp(mode_value, "push") && strcmp(mode_value, "pull")) {
                free(mode_value); return luaL_error(L, "INVALID_CONFIG: routing mode");
            }
            d->pull = !strcmp(mode_value, "pull");
            free(mode_value);
            char *strategy = field_string(L, routing, "strategy", "round_robin");
            if (!strcmp(strategy, "least_traffic")) d->strategy = LEAST_TRAFFIC;
            else if (!strcmp(strategy, "least_load")) d->strategy = LEAST_LOAD;
            else if (strcmp(strategy, "round_robin")) { free(strategy); return luaL_error(L, "INVALID_CONFIG: routing strategy"); }
            free(strategy);
        }
        lua_pop(L, 1);
        lua_getfield(L, item, "startup_args");
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
        char error[256];
        if (!ws_payload_encode(L, -1, 1, d->max_payload, &d->startup_args, error, sizeof error))
            return luaL_error(L, "%s", error);
        lua_pop(L, 2);
    }
    lua_pop(L, 1);
    system_prepare_startup(L, rt, config);
    configure_restart_sources(L, rt, config);
    lua_getfield(L, config, "shared");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        int shared = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, shared)) {
            const char *name = checked_name(L, -2);
            luaL_checktype(L, -1, LUA_TTABLE);
            int item = lua_gettop(L);
            size_t bytes = (size_t)field_positive(L, item, "max_bytes", 16 * 1024 * 1024);
            char *publisher = field_string(L, item, "publisher", NULL);
            if (!publisher) return luaL_error(L, "INVALID_CONFIG: shared publisher required");
            if (!find_definition(rt, publisher)) {
                char base[96]; uint64_t number;
                if (!number_from_name(publisher, base, sizeof base, &number) || !find_definition(rt, base) ||
                    !find_definition(rt, base)->multiple) {
                    free(publisher); return luaL_error(L, "INVALID_CONFIG: unknown data publisher");
                }
            } else if (find_definition(rt, publisher)->multiple) {
                free(publisher); return luaL_error(L, "INSTANCE_TARGET_REQUIRED: data publisher");
            }
            char error[256];
            int ok = ws_shared_define(rt->shared, name, publisher, bytes, error, sizeof error);
            free(publisher);
            if (!ok) return luaL_error(L, "%s", error);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
#ifdef WS_RUNTIME_TESTING
    return 0; /* The executor installs fixtures before creating any VM. */
#endif
    runtime_debug_wait(rt);
    system_start_modules(L, rt);
    lua_getfield(L, config, "start");
    luaL_checktype(L, -1, LUA_TTABLE);
    int starts = lua_gettop(L);
    for (lua_Integer i = 1; i <= (lua_Integer)lua_rawlen(L, starts); ++i) {
        lua_rawgeti(L, starts, i);
        luaL_checktype(L, -1, LUA_TTABLE);
        int item = lua_gettop(L);
        char *name = field_string(L, item, "name", NULL);
        const SystemBuiltin *startup_builtin =
            name ? system_builtin(name) : NULL;
        Definition *d = name ? find_definition(
                                  rt, startup_builtin ? startup_builtin->name
                                                      : name)
                            : NULL;
        free(name);
        if (!d) return luaL_error(L, "INVALID_CONFIG: unknown startup module");
        uint64_t id = 0;
        lua_getfield(L, item, "id");
        if (!lua_isnil(L, -1)) {
            lua_Integer value = luaL_checkinteger(L, -1);
            if (value <= 0 || !d->multiple) return luaL_error(L, "INVALID_INSTANCE_NUMBER");
            id = (uint64_t)value;
        }
        lua_pop(L, 1);
        char error[256];
        Module *m = create_instance(rt, d, id, &d->startup_args, error, sizeof error);
        if (!m) return luaL_error(L, "%s", error);
        if(m->source_pending)m->source_required=true;
        lua_pop(L, 1);
    }
    return 0;
}

static void runtime_destroy(Runtime *rt) {
    rt->shutting_down = true;
    source_shutdown(rt);
    web_profile_clear(rt);
    cache_jobs_shutdown(rt);
    restart_shutdown(rt);
    for (Module *m = rt->modules; m; m = m->next) {
        m->desired = false;
        m->restart_pending = false;
        if (m->L) close_module(m, "RUNTIME_CLOSED");
    }
    for (Definition *d = rt->definitions; d; d = d->next)
        while (d->group.head) message_destroy(rt, queue_pop(&d->group));
    while (rt->calls) { /* only possible after a rejected initialization */
        Call *call = rt->calls;
        rt->calls = call->next;
        ws_payload_clear(&call->response);
        admin_call_release(call);
        free(call);
    }
    runtime_wcp_log(rt);
    while (rt->modules) {
        Module *m = rt->modules;
        rt->modules = m->next;
        ws_loader_destroy(m->loader);
        ws_cache_release(m->cache_lease);m->cache_lease=NULL;
        ws_payload_clear(&m->startup_args);
        free(m->name);
        free(m);
    }
    while (rt->definitions) {
        Definition *d = rt->definitions;
        rt->definitions = d->next;
        free(d->name); free(d->entry); free(d->startup); free(d->dispatch); free(d->shutdown);
        free(d->native_library); free(d->source_root); free(d->source_locator); free(d->source_boundary);
        ws_native_library_release(d->native);
        ws_payload_clear(&d->startup_args);
        free(d);
    }
    /* Control states can retain logger guards until Lua finalization. Close
     * them while the shared logger is still alive, just like business VMs. */
    if (rt->monitor) { ws_monitor_destroy(rt->monitor); rt->monitor = NULL; }
    ws_log_config_destroy(rt->log_config); rt->log_config=NULL;
    ws_conf_registry_destroy(rt->configuration); rt->configuration=NULL;
    ws_shared_destroy(rt->shared);
    ws_log_tick(rt->logger, 0, 1);
    ws_log_destroy(rt->logger);
    ws_wcp_destroy(rt->wcp);
    if (rt->net) ws_net_destroy(rt->net);
    rt->net = NULL;
    if (rt->buffers) ws_buf_pool_release(rt->buffers);
    rt->buffers = NULL;
    for (size_t i = 0; i < rt->admin_module_count; ++i) free(rt->admin_modules[i]);
    free(rt->admin_modules); rt->admin_modules = NULL; rt->admin_module_count = 0;
    ws_debug_signal_destroy(rt->debug_signal); rt->debug_signal = NULL;
    ws_cache_close(rt->cache);rt->cache=NULL;
}

#ifndef WS_RUNTIME_TESTING
static int configure_protected(lua_State *L) {
    Runtime *rt = lua_touserdata(L, 1);
    luaL_openlibs(L);
    lua_pushcfunction(L, configure);
    lua_pushlightuserdata(L, rt);
    lua_pushstring(L, rt->configuration_path);
    lua_call(L, 2, 0);
    return 0;
}

int ws_runtime_run_options(const char *configuration_path, unsigned long long max_steps,
                           const WsRuntimeOptions *options) {
    Runtime rt = {0};
    if (options) rt.options = *options;
    rt.configuration_path = configuration_path;
    rt.now = clock_ms();
    rt.shared = ws_shared_create();
    rt.configuration = ws_conf_registry_create();
    rt.logger = ws_log_create();
    lua_State *control = runtime_new_state(&rt);
    int outcome = 0;
    observed_runtime = &rt;
    if (!rt.shared || !rt.configuration || !rt.logger || !control) {
        ws_fault_write("OUT_OF_MEMORY\n", sizeof "OUT_OF_MEMORY\n" - 1);
        outcome = 1; goto cleanup;
    }
    if (!rt.options.disable_signal_debug) {
        char signal_error[128];
        if (!getcwd(rt.run_directory, sizeof rt.run_directory)) {
            signal_debug_error(&rt, "install", "DEBUG_SIGNAL_CWD", NULL, 0);
            outcome = 2; goto cleanup;
        }
        rt.debug_signal = ws_debug_signal_create(rt.options.debug_signal, signal_error, sizeof signal_error);
        if (!rt.debug_signal) {
            signal_debug_error(&rt, "install", signal_error, NULL, 0);
            outcome = 2; goto cleanup;
        }
    }
    if (rt.options.admin_socket) {
        char error[256];
        rt.monitor = ws_monitor_create(rt.options.admin_socket, error, sizeof error);
        if (!rt.monitor) { report(&rt, "admin", error); outcome = 2; goto cleanup; }
    }
    if (rt.options.debug_connect) {
        char error[256];
        rt.debugger = ws_debugger_connect(rt.options.debug_connect, configuration_path,
                                          rt.options.debug_wait != 0, error, sizeof error);
        if (!rt.debugger) { report(&rt, "debugger", error); outcome = 2; goto cleanup; }
    }
    /* No allocating Lua operation precedes this first protected frame. */
    lua_pushcfunction(control, configure_protected);
    lua_pushlightuserdata(control, &rt);
    int status = lua_pcall(control, 1, 0, 0);
    if (status != LUA_OK) {
        char error[3072]; ws_fault_lua_error(control, error, sizeof error);
        report(&rt, "configuration", error);
    }
    lua_close(control); control = NULL;
    if (status == LUA_OK) {
        unsigned long long steps = 0;
        /* Unlimited runs do not accumulate a counter that could wrap. */
        for (; !max_steps || steps < max_steps; steps += (max_steps != 0)) {
            uint64_t next_deadline;
            bool progressed = run_iteration(&rt, &next_deadline);
            if (rt.system_startup_failed) break;
            if (!progressed) {
                if (next_deadline == UINT64_MAX) {
                    bool pending = rt.tasks != NULL;
                    for (Definition *d = rt.definitions; d; d = d->next) pending |= d->group.count != 0;
                    for (Module *m = rt.modules; m; m = m->next) pending |= m->mq.count != 0;
                    if (pending) report(&rt, "scheduler", "NO_PROGRESS: pending work has no runnable consumer");
                    break;
                }
                uint64_t now = runtime_clock_ms(&rt);
                uint64_t wait = next_deadline > now ? next_deadline - now : 0;
                if (wait > 10) wait = 10;
                if (rt.net) (void)runtime_net_poll(&rt, (int)wait);
                else {
                    struct timespec ts = {.tv_sec=0, .tv_nsec=(long)(wait * 1000000)};
                    (void)nanosleep(&ts, NULL);
                }
            }
        }
        if (max_steps && steps == max_steps) report(&rt, "scheduler", "STEP_BUDGET_EXCEEDED");
    }
cleanup:
    if (control) lua_close(control);
    runtime_destroy(&rt);
    ws_loader_destroy(rt.debug_sources);
    if (rt.debugger) { ws_debugger_exited(rt.debugger, outcome ? outcome : (rt.errors || rt.system_startup_failed) ? 1 : 0); ws_debugger_destroy(rt.debugger); }
    if (rt.profiler) ws_profiler_destroy(rt.profiler);
    if (rt.monitor) ws_monitor_destroy(rt.monitor);
    observed_runtime = NULL;
    return outcome ? outcome : (rt.errors || rt.system_startup_failed) ? 1 : 0;
}

int ws_runtime_run_monitored(const char *configuration_path, unsigned long long max_steps,
                             const char *socket_path) {
    WsRuntimeOptions options = {.admin_socket=socket_path};
    return ws_runtime_run_options(configuration_path, max_steps, &options);
}

int ws_runtime_run(const char *configuration_path, unsigned long long max_steps) {
    return ws_runtime_run_options(configuration_path, max_steps, NULL);
}

void ws_runtime_print_version(void) {
    printf("ws %s\nLuaBase=%s\nPatchSetID=%s\nLocalPatchSetID=%s\nPatchSummary=%s\nVMBuildID=%s\nVM_ABI=%s\n"
           "HostABI=%s\nCompilerABI=%s\nManagedVM=false\nHotReload=experimental-model-only\n",
           WS_RUNTIME_VERSION, WS_LUA_BASE, WS_PATCH_SET_ID, WS_LOCAL_PATCH_SET_ID, WS_PATCH_SUMMARY, WS_VM_BUILD_ID,
           WS_VM_ABI, WS_HOST_ABI, WS_COMPILER_ABI);
}

#endif
