#ifndef WS_NATIVE_SDK_H
#define WS_NATIVE_SDK_H

/* Public plugin SDK. No Lua headers or host-global symbols are required.
 * All callbacks and call handles belong to the current module's worker.
 * Only static descriptor data may be shared between module instances. */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WS_NATIVE_ABI_V1 1u
#if defined(_WIN32)
#define WS_NATIVE_EXPORT __declspec(dllexport)
#else
#define WS_NATIVE_EXPORT __attribute__((visibility("default")))
#endif

typedef struct WsNativeCall WsNativeCall;
typedef struct WsNativeHostV1 WsNativeHostV1;
typedef int (*WsNativeHandler)(const WsNativeHostV1 *host, WsNativeCall *call);
/* status is WS_NATIVE_OK or WS_NATIVE_ERROR; stack contains results or error.
 * Return the number of values to return, just like a method handler. */
typedef int (*WsNativeContinuation)(const WsNativeHostV1 *host,
                                    WsNativeCall *call, int status,
                                    uintptr_t context);
/* Called once if an invocation is abandoned before its continuation runs.
 * No call handle exists here: release native resources only, without yielding.
 */
typedef void (*WsNativeCancel)(void *instance, uintptr_t context);

enum WsNativeStatus { WS_NATIVE_OK = 0, WS_NATIVE_ERROR = 1 };
enum WsNativeValueKind {
    WS_NATIVE_NIL,
    WS_NATIVE_BOOLEAN,
    WS_NATIVE_INTEGER,
    WS_NATIVE_NUMBER,
    WS_NATIVE_STRING,
    WS_NATIVE_TABLE,
    WS_NATIVE_BYTEBUF,
    WS_NATIVE_OBJECT
};

typedef struct WsNativeInstanceV1 {
    size_t struct_size;
    const char *name;
    const char *definition;
    uint64_t number;
    uint64_t incarnation;
} WsNativeInstanceV1;

/* Stack indices are one-based, or negative relative to its top. Strings are
 * borrowed byte sequences: keep their source values rooted until the copy is
 * complete, and copy before yielding/retaining them beyond the callback.
 * Access/type errors raise a recoverable task error. Never keep WsNativeCall.
 * Host functions may allocate/raise: own C memory through instance state or an
 * invocation's cancel callback before calling them. No external thread calls.
 */
struct WsNativeHostV1 {
    uint32_t abi_version;
    size_t struct_size;
    void *(*instance)(WsNativeCall *call);
    const WsNativeInstanceV1 *(*identity)(WsNativeCall *call);
    int (*top)(WsNativeCall *call);
    void (*set_top)(WsNativeCall *call, int top);
    enum WsNativeValueKind (*kind)(WsNativeCall *call, int index);
    int64_t (*get_integer)(WsNativeCall *call, int index);
    double (*get_number)(WsNativeCall *call, int index);
    int (*get_boolean)(WsNativeCall *call, int index);
    const char *(*get_string)(WsNativeCall *call, int index, size_t *length);
    void (*push_nil)(WsNativeCall *call);
    void (*push_integer)(WsNativeCall *call, int64_t value);
    void (*push_number)(WsNativeCall *call, double value);
    void (*push_boolean)(WsNativeCall *call, int value);
    void (*push_string)(WsNativeCall *call, const char *bytes, size_t length);
    void (*push_value)(WsNativeCall *call, int index);
    void (*new_table)(WsNativeCall *call);
    void (*get_field)(WsNativeCall *call, int index, const char *key);
    void (*set_field)(WsNativeCall *call, int index, const char *key);
    void (*get_index)(WsNativeCall *call, int index, int64_t key);
    void (*set_index)(WsNativeCall *call, int index, int64_t key);
    size_t (*length)(WsNativeCall *call, int index);
    /* References are VM-local and automatically disappear at VM close. */
    int (*ref)(WsNativeCall *call, int index);
    void (*push_ref)(WsNativeCall *call, int reference);
    void (*unref)(WsNativeCall *call, int reference);
    void (*push_function)(WsNativeCall *call, WsNativeHandler function);
    int (*error)(WsNativeCall *call, const char *message);
    /* Pass the top nargs values. The continuation receives ONLY return values
     * (or one error value); the original argument stack is discarded. Always
     * return invoke(...) directly from your handler/continuation. k may be NULL
     * for forwarding results; then context must be0 and cancel must be NULL.
     * Cancellation transfers context ownership to cancel, success to k.
     * Only controlled ws.* APIs and methods of VM-owned values are callable. */
    int (*invoke)(WsNativeCall *call, const char *api, const char *method,
                  int nargs, WsNativeContinuation k, WsNativeCancel cancel,
                  uintptr_t context);
    int (*invoke_method)(WsNativeCall *call, int object_index,
                         const char *method, int nargs, WsNativeContinuation k,
                         WsNativeCancel cancel, uintptr_t context);
};

/* Type grammar: boolean, integer, number, string, ByteBuf, any, nil, a declared
 * record name, T[], {string:T}; append '?' for nullable. Named record cycles
 * are allowed, value validation is bounded. Names are WS identifiers. */
typedef struct WsNativeFieldV1 {
    const char *name;
    const char *type;
    const char *description;
} WsNativeFieldV1;
typedef struct WsNativeRecordV1 {
    const char *name;
    const char *description;
    const WsNativeFieldV1 *fields;
    size_t field_count;
} WsNativeRecordV1;
typedef struct WsNativeMethodV1 {
    const char *name;
    const char *description;
    const WsNativeFieldV1 *parameters;
    size_t parameter_count;
    const WsNativeFieldV1 *returns;
    size_t return_count;
    WsNativeHandler handler;
} WsNativeMethodV1;
typedef struct WsNativeModuleV1 {
    uint32_t abi_version;
    size_t struct_size;
    const char *name;
    const char *version;
    const char *description;
    const WsNativeRecordV1 *records;
    size_t record_count;
    const WsNativeMethodV1 *methods;
    size_t method_count;
    /* create is synchronous, performs no WS calls, and reports1/0. Publish any
     * partial allocation to *instance before failure so destroy can reclaim it.
     * destroy is called once even after partial create failure (if non-NULL),
     * after VM tasks/finalizers are closed. It must not yield or call stack
     * APIs. init receives the startup argument table as its first stack value.
     */
    int (*create)(const WsNativeHostV1 *host,
                  const WsNativeInstanceV1 *identity, void **instance,
                  char *error, size_t error_capacity);
    WsNativeHandler init;
    void (*destroy)(const WsNativeHostV1 *host, void *instance);
} WsNativeModuleV1;

typedef const WsNativeModuleV1 *(*WsNativeEntryV1)(void);
/* Every plugin exports exactly this entry symbol, using C linkage in C++. */
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void);

#ifdef __cplusplus
}
#endif

#endif
