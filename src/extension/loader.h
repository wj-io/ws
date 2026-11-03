#ifndef WS_EXTENSION_LOADER_H
#define WS_EXTENSION_LOADER_H
#include "ws_extension.h"
/* Accepted providers are process-lifetime objects: no release/unload API.
 * This manager currently supports pure C capability tables, not VM factory or
 * third-party Lua/scheduler registration. Loading runs trusted native loader
 * constructors and the metadata entry; compilation never calls this manager. */
typedef struct WsExtensionProvider WsExtensionProvider;
typedef struct WsExtensionRequirements {
    const char *id;      /* optional exact expected provider identity */
    const char *version; /* optional exact version, not a version range */
    const char *lua_abi; /* required exact match if descriptor uses Lua */
    /* Optional API-specific validation, after common metadata checks and before
     * canonical registration. Must only inspect/query, return1 accepted/0
     * rejected, never initialize APIs or recursively load providers. */
    int (*validate)(const WsExtensionProvider *,void *,char *,size_t);
    void *validation_context;
} WsExtensionRequirements;
/* Explicit existing regular library path. RTLD_NOW|RTLD_LOCAL, no shell, no
 * transitive path discovery; declared dependencies must already be accepted.
 * Thread-safe. Returns borrowed canonical provider or NULL with error text.
 * A second implementation path for an accepted provider id is rejected. */
const WsExtensionProvider *ws_extension_load(const char *path,
                    const WsExtensionRequirements *requirements,
                    char *error,size_t capacity);
/* Nonallocating, immutable borrowed metadata/query. Returned API remains valid
 * until process exit. A missing/wrong-major/undersized API returns NULL. */
const char *ws_extension_provider_id(const WsExtensionProvider *provider);
const char *ws_extension_provider_version(const WsExtensionProvider *provider);
const char *ws_extension_provider_path(const WsExtensionProvider *provider);
const void *ws_extension_query(const WsExtensionProvider *provider,
                    const char *capability,uint32_t abi_major,size_t min_api_size,
                    char *error,size_t capacity);
#endif
