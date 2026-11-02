#ifndef WS_DEBUGGER_H
#define WS_DEBUGGER_H

#include <stdbool.h>
#include <stddef.h>
#include "lua.h"

typedef struct WsDebugger WsDebugger;
/* Runs inside the debugger's bounded, protected control Lua state. Push one
 * plain JSON body and return 1, or raise a control-state Lua error. Never call
 * business Lua functions or metamethods. args is an absolute table index. */
typedef int (*WsDebuggerRequest)(void *context, lua_State *L,
                                 const char *command, int args);

WsDebugger *ws_debugger_connect(const char *path, const char *configuration,
                                bool wait, char *error, size_t capacity);
void ws_debugger_destroy(WsDebugger *debugger);
void ws_debugger_poll(WsDebugger *debugger, void *context, WsDebuggerRequest request);
bool ws_debugger_connected(const WsDebugger *debugger);
bool ws_debugger_waiting(const WsDebugger *debugger);
bool ws_debugger_stopped(const WsDebugger *debugger);
bool ws_debugger_pause_requested(const WsDebugger *debugger);
/* step: 0 continue, 1 next, 2 stepIn, 3 stepOut. Consumed at each stop. */
int ws_debugger_step(const WsDebugger *debugger);
int ws_debugger_step_thread(const WsDebugger *debugger);
void ws_debugger_stop(WsDebugger *debugger, int thread_id, const char *reason);
void ws_debugger_exited(WsDebugger *debugger, int code);
int ws_debugger_hook_mask(const WsDebugger *debugger);
int ws_debugger_hook_count(const WsDebugger *debugger);
/* One bounded owner-thread extension, freed by destroy. No Lua references. */
void *ws_debugger_extension(WsDebugger *debugger, size_t size);

#endif
