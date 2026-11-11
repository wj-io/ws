#ifndef WS_LOG_H
#define WS_LOG_H

#include <stdint.h>
#include "lua.h"

typedef struct WsLogger WsLogger;

/* Strings are borrowed only for the duration of one logging call. task_id is
 * zero outside a framework task; the binding then assigns a VM-local identity.
 */
typedef struct WsLogContext {
    const char *moduleid;
    uint64_t incarnation;
    uint64_t task_id;
    const char *file;
    int line;
} WsLogContext;

/* Neither callback may allocate, yield, throw, or retain Lua-owned pointers. */
typedef int (*WsLogGuard)(void *context);
typedef int (*WsLogContextFn)(lua_State *L, void *context, WsLogContext *out);

WsLogger *ws_log_create(void);
/* Close all Lua states using this logger before destroying it. */
void ws_log_destroy(WsLogger *logger);
/* Push a ws.log API table. Configuration and outputs belong to logger,
 * not to the calling VM. The caller must protect this Lua-allocating function.
 * A NULL guard/context callback permits access/uses unknown caller metadata.
 */
int ws_log_push_api(lua_State *L, WsLogger *logger, WsLogGuard guard,
                    WsLogContextFn context_fn, void *context);

/* Control/config helpers may allocate or raise a Lua error; callers must use
 * a protected Lua boundary. Tables are read with raw access. apply_config(1)
 * replaces the configuration baseline (missing values use defaults); (0) patches the
 * runtime overlay. File outputs are preopened before one atomic commit. */
int ws_log_apply_config(lua_State *L, WsLogger *logger, int table_index, int baseline);
/* Push one independent effective configuration/state table. Configuration
 * includes config_version and a runtime_overrides patch table. */
int ws_log_push_config(lua_State *L, WsLogger *logger);
int ws_log_push_state(lua_State *L, WsLogger *logger);
/* Execute a pure-data {op=...} admin command, pushing {ok=true,result=...}.
 * Validation uses exactly the business Lua API; no preparation guard applies. */
int ws_log_control(lua_State *L, WsLogger *logger, int command_index);
/* No Lua access, allocation errors, or throws. now_ms uses CLOCK_MONOTONIC
 * milliseconds (zero obtains current time). force flushes pending summaries;
 * disabled destinations remain silent. A zero deadline means no timer work.
 * These timers must never keep an otherwise finished runtime alive. */
void ws_log_tick(WsLogger *logger, uint64_t now_ms, int force);
uint64_t ws_log_next_deadline(WsLogger *logger);

#endif
