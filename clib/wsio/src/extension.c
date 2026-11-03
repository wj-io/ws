#include "api_internal.h"
#include "extension/ws_extension.h"

static const WsExtensionCapabilityV1 capabilities[] = {{
    .struct_size = sizeof(WsExtensionCapabilityV1),
    .id = WS_IO_CAPABILITY,
    .abi_major = WS_IO_ABI_V1,
    .abi_minor = 0,
    .api_size = sizeof(WsIoApiV1),
    .api = &ws_io_api_v1_table,
}};

static const WsExtensionV1 descriptor = {
    .abi_major = WS_EXTENSION_ABI_V1,
    .struct_size = sizeof(WsExtensionV1),
    .id = "wsio",
    .version = WS_IO_VERSION,
    .host_abi = WS_EXTENSION_HOST_ABI_V1,
    .lua_abi = NULL,
    .capabilities = capabilities,
    .capability_count = sizeof capabilities / sizeof capabilities[0],
    .dependencies = NULL,
    .dependency_count = 0,
};

WS_EXTENSION_EXPORT const WsExtensionV1 *ws_extension_entry_v1(void) {
    return &descriptor;
}
