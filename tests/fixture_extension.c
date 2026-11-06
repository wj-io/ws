#include "extension/ws_extension.h"
#if defined(WS_FIXTURE_WSIO_BAD_LAYOUT) || defined(WS_FIXTURE_WSIO_MISSING_FUNCTION)
#define WS_FIXTURE_WSIO 1
#include "wsio/api.h"
#include <limits.h>
static const WsIoApiV1 api={
 .abi_major=WS_IO_ABI_V1,.struct_size=sizeof(WsIoApiV1),.version=WS_IO_VERSION,
#ifdef WS_FIXTURE_WSIO_BAD_LAYOUT
 .pointer_bits=0,
#else
 .pointer_bits=sizeof(void*)*CHAR_BIT,
#endif
 .buf_limits_size=sizeof(WsBufLimits),.buf_stats_size=sizeof(WsBufStats),
 .net_limits_size=sizeof(WsNetLimits),.net_address_size=sizeof(WsNetAddress),
 .net_error_size=sizeof(WsNetError),.net_stats_size=sizeof(WsNetStats),.reactor_event_size=sizeof(WsReactorEvent),
};
#else
typedef struct FixtureApi { int (*add)(int,int); } FixtureApi;
static int add(int a,int b){return a+b;}
static const FixtureApi api={add};
#endif
static const WsExtensionCapabilityV1 capabilities[]={
#ifdef WS_FIXTURE_WSIO
    {sizeof(WsExtensionCapabilityV1),WS_IO_CAPABILITY,1,0,sizeof api,&api}
#else
    {sizeof(WsExtensionCapabilityV1),"fixture.math",1,0,sizeof api,&api}
#endif
};
#ifdef WS_FIXTURE_MISSING_DEPENDENCY
static const WsExtensionDependencyV1 dependencies[]={
    {sizeof(WsExtensionDependencyV1),"missing.provider","missing.api",1,1}
};
#endif
static const WsExtensionV1 descriptor={
#ifdef WS_FIXTURE_BAD_ABI
    .abi_major=999,
#else
    .abi_major=WS_EXTENSION_ABI_V1,
#endif
    .struct_size=sizeof(WsExtensionV1),
#ifdef WS_FIXTURE_WSIO
    .id="wsio",
#else
    .id="fixture",
#endif
#ifdef WS_FIXTURE_WSIO
    .version=WS_IO_VERSION,
#else
    .version="1.0.0",
#endif
#ifdef WS_FIXTURE_BAD_HOST
    .host_abi=999,
#else
    .host_abi=WS_EXTENSION_HOST_ABI_V1,
#endif
#ifdef WS_FIXTURE_LUA_ABI
    .lua_abi="unexpected-lua-abi",
#endif
    .capabilities=capabilities,.capability_count=1,
#ifdef WS_FIXTURE_MISSING_DEPENDENCY
    .dependencies=dependencies,.dependency_count=1,
#endif
};
#ifndef WS_FIXTURE_NO_ENTRY
WS_EXTENSION_EXPORT const WsExtensionV1 *ws_extension_entry_v1(void){return &descriptor;}
#else
WS_EXTENSION_EXPORT const void *fixture_nonentry(void){return &descriptor;}
#endif
