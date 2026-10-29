#ifndef WS_CONF_H
#define WS_CONF_H

#include "lua.h"

/* Return zero while business configuration effects are forbidden. A guard
 * must not call Lua, allocate, yield, throw, or retain Lua-owned pointers. */
typedef int (*WsConfGuard)(void *context);

/* Push the trusted ws.conf API, preserving the existing stack values.
 * config_directory must be an absolute directory; it is copied into a
 * Lua-owned binding. context remains borrowed until the entire VM closes.
 * shared_index, module_index and log_index identify already-pushed API tables
 * (absolute or ordinary relative stack indices, not pseudo-indices).
 * The returned table has the VM-local identity of those supplied bindings.
 * This allocates and executes trusted Lua; protect it with a Lua error frame.
 * A NULL guard permits access. No file is read by this binding operation.
 */
int ws_conf_push_api(lua_State *L, const char *config_directory,
                    WsConfGuard guard, void *context,
                    int shared_index, int module_index, int log_index);

#endif
