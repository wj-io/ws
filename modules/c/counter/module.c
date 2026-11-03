#include "native/ws_native.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct Wait Wait;
typedef struct Counter { int64_t value; Wait *waiting; } Counter;
struct Wait { Wait *next; Counter *counter; int64_t value; };

static void release_wait(Wait *wait) {
    Wait **slot = &wait->counter->waiting;
    while (*slot && *slot != wait) slot = &(*slot)->next;
    if (*slot) *slot = wait->next;
    free(wait);
}
static void cancel_wait(void *instance, uintptr_t context) {
    (void)instance;
    release_wait((Wait *)context);
}
static int resumed(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    Wait *wait = (Wait *)context;
    int64_t value = wait->value;
    release_wait(wait); /* Release C ownership before a host allocation can raise. */
    if (status != WS_NATIVE_OK) return host->error(call, "counter wait failed");
    host->set_top(call, 0);
    host->push_integer(call, value);
    return 1;
}
static int initialized(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    (void)context;
    if (status != WS_NATIVE_OK) return host->error(call, "counter initialization failed");
    return 0;
}
static int initialize(const WsNativeHostV1 *host, WsNativeCall *call) {
    Counter *counter = host->instance(call);
    host->get_field(call, 1, "initial");
    if (host->kind(call, -1) != WS_NATIVE_NIL) counter->value = host->get_integer(call, -1);
    host->get_field(call, 1, "delay_ms");
    if (host->kind(call, -1) == WS_NATIVE_NIL) return 0;
    int64_t delay = host->get_integer(call, -1);
    if (delay < 0) return host->error(call, "delay_ms must be nonnegative");
    host->set_top(call, 0);
    host->push_integer(call, delay);
    return host->invoke(call, "ws.module", "sleep", 1, initialized, NULL, 0);
}
static int add(const WsNativeHostV1 *host, WsNativeCall *call) {
    Counter *counter = host->instance(call);
    int64_t amount = host->get_integer(call, 1);
    if ((amount > 0 && counter->value > INT64_MAX - amount) ||
        (amount < 0 && counter->value < INT64_MIN - amount))
        return host->error(call, "counter integer overflow");
    counter->value += amount;
    host->push_integer(call, counter->value);
    return 1;
}
static int get(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_integer(call, ((Counter *)host->instance(call))->value);
    return 1;
}
static int echo(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_value(call, 1);
    return 1;
}
static int wait_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    int64_t delay = host->get_integer(call, 1);
    if (delay < 0) return host->error(call, "delay must be nonnegative");
    Counter *counter = host->instance(call);
    Wait *wait = malloc(sizeof *wait);
    if (!wait) return host->error(call, "counter out of memory");
    *wait = (Wait){.next=counter->waiting, .counter=counter, .value=counter->value};
    counter->waiting = wait; /* Own it even if preparation raises before invoke. */
    host->set_top(call, 0);
    host->push_integer(call, delay);
    return host->invoke(call, "ws.module", "sleep", 1, resumed, cancel_wait, (uintptr_t)wait);
}
static int forward(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_value(call, 1);
    host->push_string(call, "lua", 3);
    host->push_string(call, "add", 3);
    host->push_value(call, 2);
    return host->invoke(call, "ws.module", "call", 4, NULL, NULL, 0);
}
static int fail(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_string(call, "native counter failure", 22);
    return host->invoke(call, "ws.module", "fail", 1, NULL, NULL, 0);
}
static int create(const WsNativeHostV1 *host, const WsNativeInstanceV1 *identity,
                  void **instance, char *error, size_t capacity) {
    (void)identity;
    *instance = NULL;
    if (!host || host->abi_version != WS_NATIVE_ABI_V1 || host->struct_size < sizeof *host) {
        if (capacity) snprintf(error, capacity, "unsupported WS host ABI");
        return 0;
    }
    *instance = calloc(1, sizeof(Counter));
    if (!*instance && capacity) snprintf(error, capacity, "counter allocation failed");
    return *instance != NULL;
}
static void destroy(const WsNativeHostV1 *host, void *instance) {
    (void)host;
    Counter *counter = instance;
    if (!counter) return;
    while (counter->waiting) release_wait(counter->waiting);
    free(counter);
}
static const WsNativeFieldV1 amount[] = {{"amount", "integer", "Signed increment."}};
static const WsNativeFieldV1 value[] = {{"value", "integer", "Current counter value."}};
static const WsNativeFieldV1 bytes[] = {{"value", "ByteBuf", "Immutable cross-module byte snapshot."}};
static const WsNativeFieldV1 delay[] = {{"delay_ms", "integer", "Nonnegative logical milliseconds."}};
static const WsNativeFieldV1 destination[] = {{"target", "string", "Exact module name."}, {"amount", "integer", "Signed increment."}};
static const WsNativeMethodV1 methods[] = {
    {"add", "Add to this instance.", amount, 1, value, 1, add},
    {"get", "Read this instance.", NULL, 0, value, 1, get},
    {"echo", "Return a ByteBuf without copying payload bytes.", bytes, 1, bytes, 1, echo},
    {"wait", "Wait asynchronously, then return the value captured at submission.", delay, 1, value, 1, wait_value},
    {"forward", "Call another module through the managed MQ.", destination, 2, value, 1, forward},
    {"fail", "Fail this instance to exercise supervision.", NULL, 0, NULL, 0, fail},
};
static const WsNativeModuleV1 descriptor = {
    .abi_version=WS_NATIVE_ABI_V1, .struct_size=sizeof(WsNativeModuleV1),
    .name="c.counter", .version="1.0.0", .description="Isolated counter with asynchronous host calls.",
    .methods=methods, .method_count=sizeof methods / sizeof methods[0],
    .create=create, .init=initialize, .destroy=destroy,
};
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void) { return &descriptor; }
