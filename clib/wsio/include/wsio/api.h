#ifndef WSIO_API_H
#define WSIO_API_H

#include "wsio/bytebuf.h"
#include "wsio/net.h"
#include "wsio/reactor.h"
#include "wsio/wcp.h"

#define WS_IO_ABI_V1 1u
#define WS_IO_VERSION "1.1.0"
#define WS_IO_CAPABILITY "wsio.core"
#if defined(_WIN32)
#define WS_IO_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#define WS_IO_EXPORT __attribute__((visibility("default")))
#else
#define WS_IO_EXPORT
#endif

/* All returned storage and function pointers belong to the loaded provider.
 * Retain that library for every pool/owner/view/pin/socket/op and every host
 * callback using the table. No function loads Lua or resumes a host task.
 * Before using fields, verify ABI, required table size and the layout metadata.
 * Appending function fields is negotiated by struct_size. Existing public
 * structs have fixed ABI1 layouts: a layout change requires a new ABI major.
 * Clients must never free opaque objects themselves or through another table.
 */
typedef struct WsIoApiV1 {
    uint32_t abi_major;
    size_t struct_size;
    const char *version;
    uint32_t pointer_bits;
    size_t buf_limits_size, buf_stats_size;
    size_t net_limits_size, net_address_size, net_error_size, net_stats_size;
    size_t reactor_event_size;
#define WSIO_FUNCTION(result, name, arguments, call) result (*name) arguments;
#define WSIO_VOID(name, arguments, call) void (*name) arguments;
#include "wsio/api.def"
#undef WSIO_VOID
#undef WSIO_FUNCTION
} WsIoApiV1;

/* Borrowed process-lifetime table for this library instance, never NULL.
 * No allocation, filesystem access, threads, Lua, initialization or side effects.
 * Shared libraries export this query and ws_extension_entry_v1 only. Direct
 * ws_buf/ws_net/ws_reactor function symbols are for static/core linking.
 */
WS_IO_EXPORT const WsIoApiV1 *ws_io_get_api_v1(void);

#endif
