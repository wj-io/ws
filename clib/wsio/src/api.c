#include "wsio/api.h"
#include "api_internal.h"
#include <limits.h>

const WsIoApiV1 ws_io_api_v1_table = {
    .abi_major = WS_IO_ABI_V1,
    .struct_size = sizeof(WsIoApiV1),
    .version = WS_IO_VERSION,
    .pointer_bits = sizeof(void *) * CHAR_BIT,
    .buf_limits_size = sizeof(WsBufLimits),
    .buf_stats_size = sizeof(WsBufStats),
    .net_limits_size = sizeof(WsNetLimits),
    .net_address_size = sizeof(WsNetAddress),
    .net_error_size = sizeof(WsNetError),
    .net_stats_size = sizeof(WsNetStats),
    .reactor_event_size = sizeof(WsReactorEvent),
#define WSIO_FUNCTION(result, name, arguments, call) .name = name,
#define WSIO_VOID(name, arguments, call) .name = name,
#include "wsio/api.def"
#undef WSIO_VOID
#undef WSIO_FUNCTION
};

WS_IO_EXPORT const WsIoApiV1 *ws_io_get_api_v1(void) { return &ws_io_api_v1_table; }
