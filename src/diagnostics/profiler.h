#ifndef WS_DIAGNOSTICS_PROFILER_H
#define WS_DIAGNOSTICS_PROFILER_H

#include <stdint.h>
#include <stddef.h>
#include "lua.h"

/* Internal, owner-thread-only diagnostic collector. Lua states and context
 * are borrowed, never retained through a Lua strong reference. */
typedef struct WsProfiler WsProfiler;
typedef const char *(*WsProfileSource)(void *context, const char *source_tag,
                                       int *line, int *last_line);

/* mode is runtime, lua-samples, calls, or lua-samples-calls (Web combined
 * collection). NULL/unknown modes return NULL. */
WsProfiler *ws_profiler_create(const char *mode, const char *filter);
/* Fixed upfront allocation, including all event buffers. No growth occurs
 * while collecting. Useful for a monitor's pre-allocation resource guard. */
size_t ws_profiler_memory_required(void);
void ws_profiler_destroy(WsProfiler *profiler);
/* Select one immutable instance before registration. Other coroutines remain
 * tracked for balanced nesting, but contribute no samples or runtime events. */
void ws_profiler_select_instance(WsProfiler *profiler, const char *module, uint64_t incarnation);

/* Register before resuming a new coroutine. main_vm identifies its VM even
 * when that coroutine later disappears through ordinary Lua GC. The optional
 * resolver maps definition lines (unknown stays zero), returns a borrowed
 * display source path, and must not call Lua,
 * allocate, throw or retain the input. */
void ws_profiler_register_coroutine(WsProfiler *profiler, lua_State *coroutine,
                                  lua_State *main_vm, const char *module,
                                  uint64_t incarnation, uint64_t task_id,
                                  WsProfileSource resolver, void *context);
/* Nesting is supported: a child resume pauses the parent's coroutine CPU/run
 * accounting. A suspend with LUA_YIELD preserves observed activations. */
void ws_profiler_resume(WsProfiler *profiler, lua_State *coroutine);
void ws_profiler_suspend(WsProfiler *profiler, lua_State *coroutine, int status);
/* Internal hook multiplexer entry. The caller must invoke this on the owning
 * Lua thread, with the same event configuration returned below. A NULL
 * collector is a no-op. Install your composite hook after registration. */
void ws_profiler_hook(WsProfiler *profiler, lua_State *coroutine, lua_Debug *event);
int ws_profiler_hook_mask(const WsProfiler *profiler);
int ws_profiler_hook_count(const WsProfiler *profiler);

/* These only retire C bookkeeping, so they may be called after lua_close.
 * Do not unregister a coroutine which is currently executing. */
void ws_profiler_unregister_coroutine(WsProfiler *profiler, lua_State *coroutine);
void ws_profiler_unregister_vm(WsProfiler *profiler, lua_State *main_vm);

/* Bounded instant runtime event; name/module are copied. */
void ws_profiler_event(WsProfiler *profiler, const char *name,
                       const char *module, uint64_t task_id, uint64_t call_id);
/* Finalize observed run segments/unfinished calls and add one plain Lua table
 * (including speedscope and Chrome trace exports). The collector is single
 * session; do not resume it after serialization. Incomplete boundary calls
 * remain separately labelled and never enter completed-call percentiles.
 * May allocate/throw in output; call through a protected Lua boundary. */
void ws_profiler_push_result(WsProfiler *profiler, lua_State *output);

#endif
