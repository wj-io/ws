#ifndef WS_RUNTIME_H
#define WS_RUNTIME_H

#include <stddef.h>

/* The callback follows Lua's allocator contract. NULL uses Lua's default
 * allocator. It also backs the native ByteBuf pool. Its context must outlive
 * the run call and every VM/pool resource created during that call. */
typedef void *(*WsRuntimeAllocator)(void *context, void *pointer,
                                   size_t old_size, size_t new_size);

typedef struct WsRuntimeOptions {
    const char *admin_socket;
    const char *debug_connect;
    /* Internal code cache override; NULL selects WS_CACHE_DIR / user cache. */
    const char *cache_directory;
    int debug_wait;
    /* Server-only signal activation, enabled unless explicitly disabled.
     * debug_signal is zero/SIGUSR1 or SIGUSR2. debug.conf is read from the
     * initial cwd only after a signal, at an owner-thread scheduler boundary. */
    int disable_signal_debug;
    int debug_signal;
    WsRuntimeAllocator allocator;
    void *allocator_context;
    /* Built-in system modules requested at startup. Names and array are
     * borrowed until run_options returns; at most 128 entries. A NULL config
     * path is allowed when at least one system module is requested. */
    const char *const *startup_modules;
    size_t startup_module_count;
    /* Explicit process configuration files, preloaded after CONFIG conf_files
     * and before any module VM. Borrowed for run_options; at most 128 files. */
    const char *const *configuration_files;
    size_t configuration_file_count;
} WsRuntimeOptions;

/* Blocking run entry points: max_steps == 0 leaves scheduler rounds unlimited;
 * positive values bound the entire Runtime, including idle waiting rounds.
 * The budget does not preempt a running Lua/C call. Runs still end when work
 * and waiting resources are exhausted. */
int ws_runtime_run_options(const char *configuration_path,
                           unsigned long long max_steps,
                           const WsRuntimeOptions *options);

int ws_runtime_run(const char *configuration_path, unsigned long long max_steps);
/* Optional local diagnostic control; NULL is the ordinary production path. */
int ws_runtime_run_monitored(const char *configuration_path,
                             unsigned long long max_steps, const char *socket_path);
void ws_runtime_print_version(void);

#endif
