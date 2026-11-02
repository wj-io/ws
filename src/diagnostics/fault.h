#ifndef WS_DIAGNOSTICS_FAULT_H
#define WS_DIAGNOSTICS_FAULT_H

#include <stddef.h>
#include "lua.h"

/* CLI process setup, before application threads. Existing non-default signal
 * handlers (including sanitizer handlers) are preserved. No recovery from
 * native memory corruption is attempted. */
int ws_fault_install(char *error, size_t capacity);

/* Bounded emergency diagnostics. Does not call Lua, allocate or use stdio.
 * A closed stderr pipe is handled without terminating the process by SIGPIPE. */
void ws_fault_write(const char *message, size_t length);

/* Installable Lua panic callback. Records the panic and aborts; ordinary
 * allocation/errors must be caught by the protected operation boundaries. */
int ws_fault_lua_panic(lua_State *L);

/* Read existing error/debug values into a C buffer without allocating Lua
 * values, calling business code, or invoking __tostring. */
void ws_fault_lua_error(lua_State *L, char *output, size_t capacity);

#endif
