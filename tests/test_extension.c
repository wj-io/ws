#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _XOPEN_SOURCE 700
#include "extension/loader.h"
#include "extension/io_dispatch.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
typedef struct FixtureApi { int (*add)(int,int); } FixtureApi;
static void rejected(const char *path,const char *message) {
    char error[1024];const WsExtensionRequirements expected={.id="fixture",.version="1.0.0"};
    assert(!ws_extension_load(path,&expected,error,sizeof error));assert(strstr(error,message));
}
static void *initialize(void *path) {
    char error[1024];assert(ws_io_initialize_at(path,error,sizeof error));return NULL;
}
int main(int argc,char **argv) {
    assert(argc==10);char error[1024];
    const WsExtensionRequirements expected={.id="fixture",.version="1.0.0"};
    rejected("/nonexistent/ws-extension.so","EXTENSION_LIBRARY_PATH");
    rejected(argv[3],"EXTENSION_DESCRIPTOR_ABI");rejected(argv[4],"EXTENSION_HOST_ABI");
    rejected(argv[5],"EXTENSION_DEPENDENCY_MISSING");rejected(argv[6],"EXTENSION_ENTRY_MISSING");
    rejected(argv[7],"EXTENSION_LUA_ABI");
    const WsExtensionProvider *provider=ws_extension_load(argv[2],&expected,error,sizeof error);assert(provider);
    assert(!strcmp(ws_extension_provider_id(provider),"fixture")&&!strcmp(ws_extension_provider_version(provider),"1.0.0"));
    assert(ws_extension_load(argv[2],&expected,error,sizeof error)==provider);
    const FixtureApi *api=ws_extension_query(provider,"fixture.math",1,sizeof(FixtureApi),error,sizeof error);assert(api&&api->add(19,23)==42);
    assert(!ws_extension_query(provider,"fixture.math",2,sizeof(FixtureApi),error,sizeof error)&&strstr(error,"CAPABILITY_ABI"));
    assert(!ws_extension_query(provider,"fixture.math",1,sizeof(FixtureApi)+1,error,sizeof error)&&strstr(error,"CAPABILITY_SIZE"));
    assert(!ws_extension_query(provider,"absent",1,1,error,sizeof error)&&strstr(error,"CAPABILITY_MISSING"));
    WsExtensionRequirements wrong={.id="other",.version="1.0.0"};assert(!ws_extension_load(argv[2],&wrong,error,sizeof error)&&strstr(error,"PROVIDER_MISMATCH"));
    wrong.id="fixture";wrong.version="2.0.0";assert(!ws_extension_load(argv[2],&wrong,error,sizeof error)&&strstr(error,"PROVIDER_MISMATCH"));
    /* An API rejected after descriptor validation must not claim wsio's
     * canonical identity or require a static/fallback implementation. */
    assert(!ws_io_initialize_at(argv[8],error,sizeof error)&&strstr(error,"EXTENSION_WSIO_LAYOUT"));
    assert(!ws_io_initialize_at(argv[9],error,sizeof error)&&strstr(error,"EXTENSION_WSIO_FUNCTION"));
    ws_buf_pool_release(NULL);ws_buf_owner_close(NULL);ws_buf_release(NULL);ws_buf_pin_release(NULL);
    ws_net_destroy(NULL);ws_net_op_release(NULL);ws_reactor_destroy(NULL);
    pthread_t threads[4];for(unsigned i=0;i<4;i++)assert(!pthread_create(&threads[i],NULL,initialize,argv[1]));
    for(unsigned i=0;i<4;i++)assert(!pthread_join(threads[i],NULL));
    const WsIoApiV1 *io=ws_io_api();assert(io&&io->abi_major==1);
    WsBufLimits limits;ws_buf_limits_default(&limits);
    WsBufPool *pool=ws_buf_pool_create(&limits,NULL,NULL,error,sizeof error);assert(pool);
    WsBufOwner *owner=ws_buf_owner_create(pool,error,sizeof error);assert(owner);
    WsByteBuf *buffer=NULL;assert(ws_buf_new(owner,256,4096,&buffer,error,sizeof error));
    assert(ws_buf_write(buffer,"zero-copy",9,error,sizeof error));WsBufPin *pin=NULL;
    assert(ws_buf_read_pin(buffer,0,9,&pin,error,sizeof error));ws_buf_release(buffer);
    char bytes[10]={0};assert(ws_buf_pin_copy(pin,0,bytes,9,error,sizeof error)&&!strcmp(bytes,"zero-copy"));
    ws_buf_owner_close(owner);ws_buf_owner_release(owner);ws_buf_pin_release(pin);ws_buf_pool_release(pool);
    puts("framework extension: ABI failures, generic query, concurrent canonical provider and forwarded buffer operations passed");return 0;
}
