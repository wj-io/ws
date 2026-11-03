#include "runtime.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Allocation {
    size_t bytes;
} Allocation;

static void *allocate(void *context, void *pointer, size_t old_size, size_t new_size) {
    Allocation *allocation = context;
    if (!pointer) old_size = 0;
    if (!new_size) {
        free(pointer);
        allocation->bytes -= old_size;
        return NULL;
    }
    void *result = realloc(pointer, new_size);
    if (result) allocation->bytes = allocation->bytes - old_size + new_size;
    return result;
}

static void rejected(const char *label, const char *const *names, size_t count) {
    Allocation allocation = {0};
    WsRuntimeOptions options = {
        .allocator = allocate,
        .allocator_context = &allocation,
        .startup_modules = names,
        .startup_module_count = count,
    };
    int result = ws_runtime_run_options(NULL, 100, &options);
    if (!result || allocation.bytes) {
        fprintf(stderr, "%s: expected failure without live allocations, got status=%d bytes=%zu\n",
                label, result, allocation.bytes);
        abort();
    }
}

int main(void) {
    const char *known[] = {"telnet_debug"};
    const char *null_entry[] = {NULL};
    const char *unknown_after_known[] = {"telnet_debug", "not_a_builtin"};
    /* The array deliberately has one entry: the count guard must reject 129
     * before trying to scan 129 borrowed pointers or starting any module. */
    rejected("over limit", known, 129);
    rejected("NULL array", NULL, 1);
    rejected("NULL entry", null_entry, 1);
    rejected("unknown after known", unknown_after_known, 2);
    rejected("neither config nor modules", NULL, 0);
    assert(!strcmp(known[0], "telnet_debug"));
    assert(null_entry[0] == NULL);
    assert(!strcmp(unknown_after_known[1], "not_a_builtin"));
    puts("system startup options: rejected malformed borrowed arrays without leaks");
    return 0;
}
