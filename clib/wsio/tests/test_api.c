#include "wsio/api.h"
#include "extension/ws_extension.h"
#include <assert.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    assert(argc == 2);
    void *library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) fprintf(stderr, "%s\n", dlerror());
    assert(library);
    void *symbol = dlsym(library, "ws_io_get_api_v1");
    const WsIoApiV1 *(*query)(void) = NULL;
    _Static_assert(sizeof query == sizeof symbol, "POSIX function-pointer representation required");
    memcpy(&query, &symbol, sizeof query);
    assert(query);
    const WsIoApiV1 *api = query();
    assert(api && api->abi_major == WS_IO_ABI_V1 && api->struct_size == sizeof *api);
    assert(!strcmp(api->version, WS_IO_VERSION) && api->pointer_bits == sizeof(void *) * CHAR_BIT);
    assert(api->buf_limits_size == sizeof(WsBufLimits) && api->buf_stats_size == sizeof(WsBufStats));
    assert(api->net_limits_size == sizeof(WsNetLimits) && api->net_address_size == sizeof(WsNetAddress));
    assert(api->net_error_size == sizeof(WsNetError) && api->net_stats_size == sizeof(WsNetStats));
    assert(api->reactor_event_size == sizeof(WsReactorEvent));
    assert(api->ws_wcp_layout(sizeof(WsWcpConfig),sizeof(WsWcpStats),sizeof(WsWcpFailure)));
    assert(!api->ws_wcp_layout(sizeof(WsWcpConfig)-1,sizeof(WsWcpStats),sizeof(WsWcpFailure)));
#define WSIO_FUNCTION(result, name, arguments, call) assert(api->name);
#define WSIO_VOID(name, arguments, call) assert(api->name);
#include "wsio/api.def"
#undef WSIO_VOID
#undef WSIO_FUNCTION
    symbol = dlsym(library, "ws_extension_entry_v1");
    WsExtensionEntryV1 entry = NULL;
    _Static_assert(sizeof entry == sizeof symbol, "POSIX function-pointer representation required");
    memcpy(&entry, &symbol, sizeof entry);
    assert(entry);
    const WsExtensionV1 *descriptor = entry();
    assert(descriptor && descriptor->abi_major == WS_EXTENSION_ABI_V1);
    assert(descriptor->struct_size == sizeof *descriptor && !strcmp(descriptor->id, "wsio"));
    assert(!strcmp(descriptor->version, WS_IO_VERSION) && !descriptor->lua_abi);
    assert(descriptor->capability_count == 1 && descriptor->dependency_count == 0);
    const WsExtensionCapabilityV1 *capability = descriptor->capabilities;
    assert(!strcmp(capability->id, WS_IO_CAPABILITY) && capability->abi_major == WS_IO_ABI_V1);
    assert(capability->api == api && capability->api_size == sizeof *api);
    /* Hidden core symbols cannot be interposed by host forwarding functions. */
    assert(!dlsym(library, "ws_buf_new") && !dlsym(library, "ws_net_poll"));

    char error[128];
    WsBufPool *pool = api->ws_buf_pool_create(NULL, NULL, NULL, error, sizeof error);
    assert(pool);
    WsBufOwner *sender = api->ws_buf_owner_create(pool, error, sizeof error);
    WsBufOwner *receiver = api->ws_buf_owner_create(pool, error, sizeof error);
    assert(sender && receiver && api->ws_buf_owner_pool(sender) == pool);
    WsByteBuf *source = NULL, *received = NULL;
    assert(api->ws_buf_new(sender, 16, 1024, &source, error, sizeof error));
    assert(api->ws_buf_owner(source) == sender);
    assert(api->ws_buf_write(source, "shared", 6, error, sizeof error));
    WsBufPin *pin = NULL;
    assert(api->ws_buf_read_pin(source, 0, 6, &pin, error, sizeof error));
    api->ws_buf_release(source);
    api->ws_buf_owner_close(sender);
    api->ws_buf_owner_release(sender);
    assert(api->ws_buf_from_pin(receiver, pin, &received, error, sizeof error));
    char bytes[8] = {0};
    assert(api->ws_buf_pin_copy(pin, 1, bytes, 4, error, sizeof error));
    assert(!memcmp(bytes, "hare", 4));
    assert(api->ws_buf_pin_copy(pin, 6, NULL, 0, error, sizeof error));
    assert(!api->ws_buf_pin_copy(pin, 5, bytes, 2, error, sizeof error));
    api->ws_buf_pin_release(pin);
    api->ws_buf_release(received);
    api->ws_buf_owner_close(receiver);
    api->ws_buf_owner_release(receiver);
    api->ws_buf_pool_release(pool);
    /* Library stays loaded until every object allocated through it is gone. */
    assert(!dlclose(library));
    puts("wsio API: descriptor, complete versioned table, hidden core and shared-owner lifetime passed");
    return 0;
}
