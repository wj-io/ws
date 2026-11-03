#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _XOPEN_SOURCE 700
#include "loader.h"
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

typedef struct Capability {
    char id[129];
    uint32_t major,minor;
    size_t size;
    const void *api;
} Capability;
struct WsExtensionProvider {
    char id[129],version[129],path[PATH_MAX];
    Capability *capabilities;
    size_t count;
    void *library;
    struct WsExtensionProvider *next;
};
static pthread_mutex_t registry_mutex=PTHREAD_MUTEX_INITIALIZER;
static WsExtensionProvider *providers;
static void failure(char *error,size_t capacity,const char *code,const char *detail) {
    if(capacity)snprintf(error,capacity,"%s: %s",code,detail?detail:"");
}
static bool token(const char *value,bool version) {
    if(!value||!*value)return false;
    size_t n=0;
    for(;value[n];n++){
        unsigned char c=(unsigned char)value[n];
        if(n>=128||!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='.'||c=='-'||
                       (version&&((c>='A'&&c<='Z')||c=='+'))))return false;
    }
    return true;
}
static WsExtensionProvider *find_provider(const char *id) {
    for(WsExtensionProvider *p=providers;p;p=p->next)if(!strcmp(p->id,id))return p;
    return NULL;
}
const char *ws_extension_provider_id(const WsExtensionProvider *p){return p?p->id:NULL;}
const char *ws_extension_provider_version(const WsExtensionProvider *p){return p?p->version:NULL;}
const char *ws_extension_provider_path(const WsExtensionProvider *p){return p?p->path:NULL;}
const void *ws_extension_query(const WsExtensionProvider *p,const char *id,uint32_t major,size_t minimum,char *error,size_t capacity) {
    if(capacity)error[0]=0;
    if(p&&id)for(size_t i=0;i<p->count;i++)if(!strcmp(p->capabilities[i].id,id)){
        const Capability *c=&p->capabilities[i];
        if(c->major!=major){failure(error,capacity,"EXTENSION_CAPABILITY_ABI",id);return NULL;}
        if(c->size<minimum){failure(error,capacity,"EXTENSION_CAPABILITY_SIZE",id);return NULL;}
        return c->api;
    }
    failure(error,capacity,"EXTENSION_CAPABILITY_MISSING",id);return NULL;
}
const WsExtensionProvider *ws_extension_load(const char *path,const WsExtensionRequirements *expected,char *error,size_t capacity) {
    if(capacity)error[0]=0;
    char canonical[PATH_MAX];struct stat st;
    if(!path||!realpath(path,canonical)||stat(canonical,&st)||!S_ISREG(st.st_mode)){
        failure(error,capacity,"EXTENSION_LIBRARY_PATH",path);return NULL;
    }
    void *library=dlopen(canonical,RTLD_NOW|RTLD_LOCAL);
    if(!library){failure(error,capacity,"EXTENSION_DLOPEN",dlerror());return NULL;}
    void *symbol=dlsym(library,"ws_extension_entry_v1");
    WsExtensionEntryV1 entry=NULL;
    _Static_assert(sizeof entry==sizeof symbol,"POSIX function pointer representation required");
    memcpy(&entry,&symbol,sizeof entry);
    WsExtensionProvider *candidate=NULL,*accepted=NULL;
    if(!entry){failure(error,capacity,"EXTENSION_ENTRY_MISSING",canonical);goto done;}
    const WsExtensionV1 *d=entry();
    if(!d||d->abi_major!=WS_EXTENSION_ABI_V1||d->struct_size<sizeof *d){failure(error,capacity,"EXTENSION_DESCRIPTOR_ABI",canonical);goto done;}
    if(d->host_abi!=WS_EXTENSION_HOST_ABI_V1){failure(error,capacity,"EXTENSION_HOST_ABI",canonical);goto done;}
    if(!token(d->id,false)||!token(d->version,true)||!d->capabilities||!d->capability_count||d->capability_count>64||d->dependency_count>64||
       (d->dependency_count&&!d->dependencies)){failure(error,capacity,"EXTENSION_METADATA",canonical);goto done;}
    if(expected&&((expected->id&&strcmp(expected->id,d->id))||(expected->version&&strcmp(expected->version,d->version)))){
        failure(error,capacity,"EXTENSION_PROVIDER_MISMATCH",canonical);goto done;
    }
    if(d->lua_abi&&*d->lua_abi&&(!expected||!expected->lua_abi||strcmp(expected->lua_abi,d->lua_abi))){failure(error,capacity,"EXTENSION_LUA_ABI",canonical);goto done;}
    candidate=calloc(1,sizeof *candidate);
    if(!candidate){failure(error,capacity,"EXTENSION_MEMORY",canonical);goto done;}
    candidate->capabilities=calloc(d->capability_count,sizeof *candidate->capabilities);
    if(!candidate->capabilities){failure(error,capacity,"EXTENSION_MEMORY",canonical);goto done;}
    snprintf(candidate->id,sizeof candidate->id,"%s",d->id);snprintf(candidate->version,sizeof candidate->version,"%s",d->version);
    snprintf(candidate->path,sizeof candidate->path,"%s",canonical);candidate->count=d->capability_count;candidate->library=library;
    const unsigned char *capability_cursor=(const unsigned char *)d->capabilities;
    for(size_t i=0;i<d->capability_count;i++){
        const WsExtensionCapabilityV1 *c=(const WsExtensionCapabilityV1 *)capability_cursor;
        if(c->struct_size<sizeof *c||c->struct_size>4096||c->struct_size%_Alignof(WsExtensionCapabilityV1)||!token(c->id,false)||!c->abi_major||!c->api||!c->api_size){failure(error,capacity,"EXTENSION_CAPABILITY_METADATA",canonical);goto done;}
        for(size_t j=0;j<i;j++)if(!strcmp(candidate->capabilities[j].id,c->id)){failure(error,capacity,"EXTENSION_CAPABILITY_DUPLICATE",c->id);goto done;}
        Capability *out=&candidate->capabilities[i];snprintf(out->id,sizeof out->id,"%s",c->id);out->major=c->abi_major;out->minor=c->abi_minor;out->size=c->api_size;out->api=c->api;
        capability_cursor+=c->struct_size;
    }
    if(expected&&expected->validate&&!expected->validate(candidate,expected->validation_context,error,capacity)){
        if(capacity&&!error[0])failure(error,capacity,"EXTENSION_API_REJECTED",d->id);
        goto done;
    }
    pthread_mutex_lock(&registry_mutex);
    WsExtensionProvider *existing=find_provider(d->id);
    if(existing){
        if(strcmp(existing->path,canonical)||strcmp(existing->version,d->version))failure(error,capacity,"EXTENSION_PROVIDER_CONFLICT",d->id);
        else accepted=existing;
    }else{
        bool valid=true;
        const unsigned char *dependency_cursor=(const unsigned char *)d->dependencies;
        for(size_t i=0;i<d->dependency_count;i++){
            const WsExtensionDependencyV1 *dep=(const WsExtensionDependencyV1 *)dependency_cursor;
            if(dep->struct_size<sizeof *dep||dep->struct_size>4096||dep->struct_size%_Alignof(WsExtensionDependencyV1)||!token(dep->provider_id,false)||!token(dep->capability_id,false)||!dep->abi_major||!dep->min_api_size){
                failure(error,capacity,"EXTENSION_DEPENDENCY_METADATA",d->id);valid=false;break;
            }
            const WsExtensionProvider *provider=find_provider(dep->provider_id);
            if(!provider){failure(error,capacity,"EXTENSION_DEPENDENCY_MISSING",dep->provider_id);valid=false;break;}
            if(!ws_extension_query(provider,dep->capability_id,dep->abi_major,dep->min_api_size,error,capacity)){valid=false;break;}
            dependency_cursor+=dep->struct_size;
        }
        if(valid){candidate->next=providers;providers=candidate;accepted=candidate;candidate=NULL;library=NULL;}
    }
    pthread_mutex_unlock(&registry_mutex);
done:
    if(candidate){free(candidate->capabilities);free(candidate);}
    /* Only rejected/duplicate references are closed. An accepted reference is
     * deliberately pinned: callbacks and foreign objects can outlive Runtime. */
    if(library)dlclose(library);
    return accepted;
}
