/* Included after the runtime enums; native request storage is shared by its
 * Call and any retained script print closure. No Lua references cross VMs. */
typedef struct AdminJob {
    unsigned refs;
    Runtime *runtime;
    struct AdminJob *next;
    Module *pending_owner, *print_owner;
    bool pending_live, print_live;
    Module *target;
    uint64_t incarnation, request_id, deadline, instructions, instruction_limit;
    size_t memory_limit, growth;
    bool finished, truncated, memory_failed;
    bool echo_print, echo_stopped;
    char error[1024];
    char *data;
    size_t capacity, used, output_length, values_count;
    size_t value_offsets[32], value_lengths[32];
    WsAdminCompiled compiled;
    bool debug_tool;
    char debug_name[65], debug_command[65];
    WsPayload debug_args, debug_result;
} AdminJob;

/* Scope-local restoration state cannot be overwritten by a nested request.
 * Lua5.5 external strings may retain allocator callbacks until VM close, so
 * the installed callback context is the stable Module, never this frame/job. */
typedef struct AdminBudgetFrame {
    Module *module;
    AdminJob *job, *previous_running;
    struct AdminBudgetFrame *previous;
    lua_Alloc allocator;
    void *allocator_context;
} AdminBudgetFrame;

typedef struct AdminPrint { AdminJob *job; } AdminPrint;

static void admin_job_release(AdminJob *job);
static void admin_call_release(Call *call);
static int admin_task_entry(lua_State *L);
static void admin_finish(Task *task, int status, int count);
static void admin_task_abandon(Task *task);
static void admin_cancel_poll(Task *task);
static int admin_hook(Runtime *rt, lua_State *L, lua_Debug *event);
static int admin_hook_count(Runtime *rt, lua_State *co);
static void admin_budget_enter(AdminBudgetFrame *frame, AdminJob *job);
static void admin_budget_leave(AdminBudgetFrame *frame);
static int push_admin_api(lua_State *L, Module *module);
static bool admin_thread_cpu(uint64_t *result);
static void admin_vm_closed(Module *module);
static void admin_prepare_vm_close(Module *module);
