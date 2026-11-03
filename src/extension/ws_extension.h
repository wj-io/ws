#ifndef WS_FRAMEWORK_EXTENSION_SDK_H
#define WS_FRAMEWORK_EXTENSION_SDK_H
/* Public, Lua-independent framework capability descriptor ABI. No host private
 * structures or host-global symbols form part of this contract. */
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define WS_EXTENSION_ABI_V1 1u
#define WS_EXTENSION_HOST_ABI_V1 1u
#if defined(_WIN32)
#define WS_EXTENSION_EXPORT __declspec(dllexport)
#else
#define WS_EXTENSION_EXPORT __attribute__((visibility("default")))
#endif

/* Array records advance by struct_size (aligned, <=4096), so future trailing
 * metadata can be ignored without confusing the next record. */
typedef struct WsExtensionCapabilityV1 {
    size_t struct_size;
    const char *id;
    uint32_t abi_major;
    uint32_t abi_minor;
    size_t api_size;
    const void *api;
} WsExtensionCapabilityV1;
typedef struct WsExtensionDependencyV1 {
    size_t struct_size;
    const char *provider_id;
    const char *capability_id;
    uint32_t abi_major;
    size_t min_api_size;
} WsExtensionDependencyV1;
typedef struct WsExtensionV1 {
    uint32_t abi_major;
    size_t struct_size;
    const char *id;
    const char *version;
    uint32_t host_abi;
    const char *lua_abi; /* NULL/empty means no direct Lua ABI dependency. */
    const WsExtensionCapabilityV1 *capabilities;
    size_t capability_count;
    const WsExtensionDependencyV1 *dependencies;
    size_t dependency_count;
} WsExtensionV1;
/* Entry returns immutable process-lifetime metadata only. It must not call
 * host APIs, initialize VMs, start workers or perform registration side effects.
 * C/C++ loader constructors are outside that promise and remain trusted code.
 * Capability ownership/threading semantics belong to each versioned API. */
typedef const WsExtensionV1 *(*WsExtensionEntryV1)(void);
WS_EXTENSION_EXPORT const WsExtensionV1 *ws_extension_entry_v1(void);
#ifdef __cplusplus
}
#endif
#endif
