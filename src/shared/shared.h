#ifndef WS_SHARED_H
#define WS_SHARED_H

#include <stddef.h>
#include <stdint.h>
#include "lua.h"

typedef struct WsSharedRegistry WsSharedRegistry;
typedef int (*WsSharedGuardFn)(void *context);

typedef struct WsSharedStats {
    uint64_t dataset_epoch;
    uint64_t current_version;
    uint64_t writer_epoch;
    uint64_t publisher_incarnation;
    size_t current_bytes;
    size_t allocated_bytes; /* current + candidates + pinned versions + leases */
    size_t live_versions;   /* published versions which have not been freed */
    size_t leases;
    size_t current_nodes;
    int publisher_active;
} WsSharedStats;

WsSharedRegistry *ws_shared_create(void);
/* All Lua states using this registry must have been closed first. */
void ws_shared_destroy(WsSharedRegistry *registry);
int ws_shared_define(WsSharedRegistry *registry, const char *data_name,
                     const char *publisher_name, size_t max_bytes,
                     char *error, size_t error_capacity);
/* Incarnations are nonzero and monotonically increase for a given name.
 * Repeating an active attachment is harmless; a revoked incarnation cannot
 * reactivate itself, and late older attachments are ignored. */
void ws_shared_attach(WsSharedRegistry *registry, const char *instance_name,
                      uint64_t incarnation);
void ws_shared_revoke(WsSharedRegistry *registry, const char *instance_name,
                      uint64_t incarnation);
/* Push runtime.shared for the actual VM identity; never take identity from Lua. */
int ws_shared_push_api(lua_State *L, WsSharedRegistry *registry,
                       const char *instance_name, uint64_t incarnation);
/* Per independent Lua state, shared by its coroutines. NULL allows access.
 * A guard must not call Lua or allocate. Return 0 while loading/preparing. */
void ws_shared_set_guard(lua_State *L, WsSharedGuardFn guard, void *context);
int ws_shared_stats(WsSharedRegistry *registry, const char *data_name,
                    WsSharedStats *out);

#endif
