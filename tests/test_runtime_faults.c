#include "runtime.h"
#include "diagnostics/fault.h"
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Deliberately internal: no Lua/business API or public runtime header entry. */
extern size_t ws_runtime_admin_jobs_live_for_testing(void);
extern size_t ws_runtime_debug_storage_live_for_testing(void);
extern size_t ws_cache_live_for_testing(void);

typedef struct Allocation { size_t calls, fail_at, bytes; } Allocation;
static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    Allocation *state = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); state->bytes -= old; return NULL; }
    if (size > old && ++state->calls >= state->fail_at && state->fail_at) return NULL;
    void *next = realloc(pointer, size);
    if (next) state->bytes = state->bytes - old + size;
    return next;
}

int main(int argc, char **argv) {
    char error[256];
    if (!ws_fault_install(error, sizeof error)) { fprintf(stderr, "%s\n", error); return 2; }
    if (argc == 2 && !strcmp(argv[1], "signal")) { raise(SIGSEGV); return 3; }
    if (argc != 2 && argc != 3) return 2;
    Allocation baseline = {0};
    WsRuntimeOptions options = {.allocator=allocate, .allocator_context=&baseline,
                                .admin_socket=argc == 3 ? argv[2] : NULL};
    /* Zero is the unlimited production budget; positive budgets are exercised
     * by the allocation-failure runs below. */
    int result = ws_runtime_run_options(argv[1], 0, &options);
    if (result || baseline.bytes || ws_cache_live_for_testing() || ws_runtime_debug_storage_live_for_testing() || ws_runtime_admin_jobs_live_for_testing()) {
        fprintf(stderr, "baseline=%d leaked=%zu native_admin_jobs=%zu native_debug_storage=%zu\n", result, baseline.bytes,
                ws_runtime_admin_jobs_live_for_testing(),ws_runtime_debug_storage_live_for_testing()); return 1;
    }
    /* Exhaust each growth allocation in turn, permanently denying growth
     * thereafter so Lua's emergency-GC retry cannot hide a missing boundary. */
    size_t failures = baseline.calls + 16;
    for (size_t limit = 1; limit <= failures; ++limit) {
        Allocation state = {.fail_at=limit};
        options.allocator_context = &state;
        (void)ws_runtime_run_options(argv[1], 10000, &options);
        if (state.bytes || ws_cache_live_for_testing() || ws_runtime_debug_storage_live_for_testing() || ws_runtime_admin_jobs_live_for_testing()) {
            fprintf(stderr, "allocation #%zu leaked=%zu native_admin_jobs=%zu native_debug_storage=%zu\n", limit, state.bytes,
                    ws_runtime_admin_jobs_live_for_testing(),ws_runtime_debug_storage_live_for_testing()); return 1;
        }
    }
    printf("runtime OOM boundaries: %zu allocation failures, no live Lua memory or native admin jobs\n", failures);
    return 0;
}
