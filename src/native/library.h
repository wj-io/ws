#ifndef WS_NATIVE_LIBRARY_H
#define WS_NATIVE_LIBRARY_H
#include "lua.h"
#include "ws_native.h"

typedef struct WsNativeLibrary WsNativeLibrary;

/* Trusted runtime/export operation: dlopen may execute native constructors.
 * Never call this from check/build. Open returns one owned library reference;
 * release only after all plugin instances, VMs, tasks and callbacks have ended.
 * The validated descriptor is an immutable host-owned snapshot. */
WsNativeLibrary *ws_native_library_open(const char *path, char *error, size_t capacity);
void ws_native_library_release(WsNativeLibrary *library);
const char *ws_native_library_path(const WsNativeLibrary *library);
const WsNativeModuleV1 *ws_native_library_descriptor(const WsNativeLibrary *library);
const WsNativeMethodV1 *ws_native_method_find(const WsNativeLibrary *library, const char *name);

/* Strict actual-value validation, no metamethods or plugin callbacks. Returns
 * 1 accepted/0 rejected. Preserves stack on normal return; Lua stack growth
 * may raise allocation error, so invoke inside a protected host frame.
 * first/count identifies actual parameters or results, returns!=0 selects the
 * method's return schema. Extra values are rejected; trailing T? may be absent.
 * Plain-table traversal is limited to depth48/nodes100000, cycles are rejected.
 */
int ws_native_validate_values(const WsNativeLibrary *library, const WsNativeMethodV1 *method, lua_State *L,
                              int first, int count, int returns, char *error, size_t capacity);

/* Deterministic, non-cryptographic fnv1a64 fingerprint of name/version and
 * canonical method/record schema (descriptions excluded). Borrowed string. */
const char *ws_native_contract_id(const WsNativeLibrary *library);
/* Push exactly one metadata table, return1. May raise Lua allocation error.
 * Includes name/version/description/contract_id/records/methods; field arrays
 * have name/type/description. No plugin create/init/handler is executed. */
int ws_native_push_schema(lua_State *L, const WsNativeLibrary *library);
#endif
