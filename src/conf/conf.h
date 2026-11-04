#ifndef WS_CONF_H
#define WS_CONF_H

#include "lua.h"

/* Return zero while business configuration effects are forbidden. A guard
 * must not call Lua, allocate, yield, throw, or retain Lua-owned pointers. */
typedef int (*WsConfGuard)(void *context);
typedef struct WsConfRegistry WsConfRegistry;

/* Process-local snapshots are owned by this registry, independently of the
 * publishing VM. Close every bound Lua VM before destroying the registry.
 * Calls are synchronous and restricted to the Runtime owner thread. */
WsConfRegistry *ws_conf_registry_create(void);
void ws_conf_registry_destroy(WsConfRegistry *registry);
/* Close fallback: save lua_topointer(L, LUA_REGISTRYINDEX) before lua_close,
 * then release abandoned native transfer/preparation guards after closing.
 * Published snapshots remain available to all other VMs. */
void ws_conf_registry_release_vm(WsConfRegistry *registry, const void *vm_identity);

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

/* Runtime binding with process-wide section retention. The borrowed registry
 * outlives the entire VM. The compatibility factory above has no registry. */
int ws_conf_push_registered_api(lua_State *L, const char *config_directory,
                    WsConfGuard guard, void *context, WsConfRegistry *registry,
                    int shared_index, int module_index, int log_index);

/* Preload one data file through the same public open/close transaction before
 * creating module VMs. Raises a Lua error on failure; caller protects it.
 * Paths follow config_directory, in the given order. No watcher is started. */
int ws_conf_registry_preload(lua_State *L, WsConfRegistry *registry,
                             const char *config_directory, const char *path);

#endif
