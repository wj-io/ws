#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _XOPEN_SOURCE 700
#include "io_dispatch.h"
#include "loader.h"
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
static _Atomic(const WsIoApiV1 *) io_current;
static pthread_mutex_t io_mutex=PTHREAD_MUTEX_INITIALIZER;
static int io_failure(char *error,size_t capacity,const char *code,const char *detail) {
    if(capacity)snprintf(error,capacity,"%s: %s",code,detail?detail:"");
    return 0;
}
static int validate_wsio(const WsExtensionProvider *provider,void *context,char *error,size_t capacity) {
    (void)context;
    const WsIoApiV1 *api=ws_extension_query(provider,WS_IO_CAPABILITY,WS_IO_ABI_V1,sizeof(WsIoApiV1),error,capacity);
    if(!api)return 0;
    if(api->abi_major!=WS_IO_ABI_V1||api->struct_size<sizeof *api||!api->version||strcmp(api->version,WS_IO_VERSION))
        return io_failure(error,capacity,"EXTENSION_WSIO_ABI","version or table size mismatch");
    if(api->pointer_bits!=sizeof(void *)*CHAR_BIT||api->buf_limits_size!=sizeof(WsBufLimits)||api->buf_stats_size!=sizeof(WsBufStats)||
       api->net_limits_size!=sizeof(WsNetLimits)||api->net_address_size!=sizeof(WsNetAddress)||api->net_error_size!=sizeof(WsNetError)||
       api->net_stats_size!=sizeof(WsNetStats)||api->reactor_event_size!=sizeof(WsReactorEvent))
        return io_failure(error,capacity,"EXTENSION_WSIO_LAYOUT","public C layout mismatch");
#define WSIO_FUNCTION(result,name,arguments,call) if(!api->name)return io_failure(error,capacity,"EXTENSION_WSIO_FUNCTION",#name);
#define WSIO_VOID(name,arguments,call) WSIO_FUNCTION(void,name,arguments,call)
#include "wsio/api.def"
#undef WSIO_VOID
#undef WSIO_FUNCTION
    if(!api->ws_wcp_layout(sizeof(WsWcpConfig),sizeof(WsWcpStats),sizeof(WsWcpFailure)))
        return io_failure(error,capacity,"EXTENSION_WSIO_LAYOUT","WCP layout mismatch");
    return 1;
}
int ws_io_initialize_at(const char *path,char *error,size_t capacity) {
    if(capacity)error[0]=0;
    WsExtensionRequirements expected={.id="wsio",.version=WS_IO_VERSION,.validate=validate_wsio};
    pthread_mutex_lock(&io_mutex);
    const WsExtensionProvider *provider=ws_extension_load(path,&expected,error,capacity);
    const WsIoApiV1 *api=provider?ws_extension_query(provider,WS_IO_CAPABILITY,WS_IO_ABI_V1,sizeof(WsIoApiV1),error,capacity):NULL;
    if(api)atomic_store_explicit(&io_current,api,memory_order_release);
    pthread_mutex_unlock(&io_mutex);
    return api!=NULL;
}

int ws_io_initialize(char *error,size_t capacity) {
    if(capacity)error[0]=0;
    if(atomic_load_explicit(&io_current,memory_order_acquire))return 1;
    char executable[PATH_MAX],canonical[PATH_MAX],library[PATH_MAX];
#if defined(__APPLE__)
    uint32_t size=sizeof executable;
    if(_NSGetExecutablePath(executable,&size))return io_failure(error,capacity,"EXTENSION_EXECUTABLE_PATH","path exceeds PATH_MAX");
#elif defined(__linux__)
    ssize_t size=readlink("/proc/self/exe",executable,sizeof executable-1);
    if(size<0||(size_t)size>=sizeof executable-1)return io_failure(error,capacity,"EXTENSION_EXECUTABLE_PATH","cannot resolve /proc/self/exe");
    executable[size]=0;
#else
    return io_failure(error,capacity,"EXTENSION_PLATFORM","default provider location supports macOS and Linux");
#endif
    if(!realpath(executable,canonical))return io_failure(error,capacity,"EXTENSION_EXECUTABLE_PATH","cannot canonicalize executable");
    char *slash=strrchr(canonical,'/');
    if(!slash)return io_failure(error,capacity,"EXTENSION_EXECUTABLE_PATH","no executable directory");
    *slash=0;
#if defined(__APPLE__)
    const char *filename="libwsio.dylib";
#else
    const char *filename="libwsio.so";
#endif
    int length=snprintf(library,sizeof library,"%s/../lib/%s",canonical,filename);
    if(length<0||(size_t)length>=sizeof library)return io_failure(error,capacity,"EXTENSION_LIBRARY_PATH","path exceeds PATH_MAX");
    return ws_io_initialize_at(library,error,capacity);
}
const WsIoApiV1 *ws_io_api(void) {
    const WsIoApiV1 *api=atomic_load_explicit(&io_current,memory_order_acquire);
    if(!api){fputs("EXTENSION_NOT_INITIALIZED: call ws_io_initialize before WS I/O core operations\n",stderr);abort();}
    return api;
}
/* Cleanup before a failed initialization must preserve the existing native
 * NULL-safe lifecycle contract. No non-NULL object can predate its provider. */
static int null_lifecycle(const char *name) {
    static const char *const names[]={"ws_buf_pool_retain","ws_buf_pool_release","ws_buf_pool_trim",
        "ws_buf_owner_retain","ws_buf_owner_close","ws_buf_owner_release","ws_buf_retain","ws_buf_release",
        "ws_buf_pin_retain","ws_buf_pin_release","ws_net_destroy","ws_net_op_cancel","ws_net_op_release","ws_reactor_destroy","ws_wcp_destroy","ws_wcp_close_owner"};
    for(size_t i=0;i<sizeof names/sizeof names[0];i++)if(!strcmp(name,names[i]))return 1;
    return 0;
}
#define WSIO_FUNCTION(result,name,arguments,call) result name arguments {return ws_io_api()->name call;}
#define WSIO_VOID(name,arguments,call) void name arguments {if(!a0&&null_lifecycle(#name))return;ws_io_api()->name call;}
#include "wsio/api.def"
#undef WSIO_VOID
#undef WSIO_FUNCTION
