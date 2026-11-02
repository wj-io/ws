#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "loader/loader.h"
#include "lauxlib.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char code[]="return {\n value=7,\n}\n";
static const char original[]="local type Count = integer\nreturn {\n value=7,\n}\n";
static const char digest[]="06427958c4a1845d43216c1059243f7c6f0ec9476b217d8397c132c7b03af408";

static void write_file(const char *root,const char *name,const void *data,size_t size) {
    char path[1024];assert(snprintf(path,sizeof path,"%s/%s",root,name)>0);
    FILE *file=fopen(path,"wb");assert(file);assert(fwrite(data,1,size,file)==size);assert(!fclose(file));
}
static void u32(unsigned char **p,unsigned n) {
    for(unsigned k=0;k<4;k++)*(*p)++=(unsigned char)(n>>(8*k));
}
static size_t make_map(unsigned char out[8192],const char *root) {
    int n=snprintf((char *)out,8192,"WSMP1\n%s\n%zu 7 %zu 4 2\n",digest,strlen(root),strlen(original));assert(n>0);
    unsigned char *p=out+n;memcpy(p,root,strlen(root));p+=strlen(root);
    memcpy(p,"main.ws",7);p+=7;memcpy(p,original,strlen(original));p+=strlen(original);
    u32(&p,2);u32(&p,3);u32(&p,4);u32(&p,0);
    u32(&p,5);u32(&p,1);u32(&p,3);*p++=0;memcpy(p,"value",5);p+=5;
    u32(&p,5);u32(&p,1);u32(&p,3);*p++=1;memcpy(p,"__tmp",5);p+=5;
    return (size_t)(p-out);
}
static void rejected(const char *root) {
    char error[1024];WsLoader *loader=ws_loader_create(root,"app",error,sizeof error);
    assert(!loader);assert(strstr(error,"SOURCE_MAP")||strstr(error,"SOURCE_LIMIT"));
}
int main(void) {
    char directory[]="/tmp/ws-source-map-XXXXXX";assert(mkdtemp(directory));
    const char package[]="return { module = 'app' }";
    write_file(directory,"package.wd",package,strlen(package));
    write_file(directory,"main.lua",code,strlen(code));
    write_file(directory,"main.ws",original,strlen(original));
    unsigned char bytes[8192];size_t size=make_map(bytes,directory);
    write_file(directory,"main.lua.wsmap",bytes,size);
    char error[1024];WsLoader *loader=ws_loader_create(directory,"app",error,sizeof error);
    if(!loader)fprintf(stderr,"%s\n",error);assert(loader);
    assert(!strcmp(ws_loader_executable_path(loader,"main.ws"),"main.lua"));
    assert(!strcmp(ws_loader_display_relative(loader,"main.lua"),"main.ws"));
    assert(strstr(ws_loader_display_path(loader,"main.lua"),"/main.ws"));
    size_t length=0;const char *text=ws_loader_display_content(loader,"main.ws",&length);
    assert(length==strlen(original)&&!memcmp(text,original,length));
    assert(ws_loader_has_source_map(loader,"main.ws"));
    assert(ws_loader_display_line(loader,"main.lua",1)==2);
    assert(ws_loader_display_line(loader,"main.lua",4)==0);
    assert(ws_loader_display_line(loader,"main.lua",99)==0);
    assert(!ws_loader_source_line_exists(loader,"main.ws",1));
    assert(ws_loader_source_line_exists(loader,"main.ws",3));
    assert(ws_loader_compiler_binding(loader,"main.ws",2,"__tmp"));
    assert(!ws_loader_compiler_binding(loader,"main.ws",2,"value"));
    assert(!strcmp(ws_loader_source_owner(loader,"main.ws"),"app"));
    assert(ws_loader_display_path(loader,"../main.ws")==NULL);
    lua_State *L=luaL_newstate();assert(L);ws_loader_install(L,loader);
    assert(ws_loader_load_entry(L,loader,"main.ws")==LUA_OK);lua_getfield(L,-1,"value");assert(lua_tointeger(L,-1)==7);lua_settop(L,0);
    write_file(directory,"main.ws","changed on disk",15);
    text=ws_loader_display_content(loader,"main.ws",&length);assert(length==strlen(original)&&!memcmp(text,original,length));
    write_file(directory,"main.lua","return {value=99}",17);rejected(directory);
    assert(ws_loader_load_entry(L,loader,"main.ws")==LUA_OK);lua_getfield(L,-1,"value");assert(lua_tointeger(L,-1)==7);lua_close(L);ws_loader_destroy(loader);
    write_file(directory,"main.lua",code,strlen(code));
    write_file(directory,"main.lua.wsmap",bytes,size-1);rejected(directory);
    size_t header=(size_t)(strchr((char *)bytes+71,'\n')-(char *)bytes)+1;
    unsigned char saved=bytes[header];bytes[header]=255;write_file(directory,"main.lua.wsmap",bytes,size);rejected(directory);bytes[header]=saved;
    memcpy(bytes+header+strlen(directory),"nope.ws",7);write_file(directory,"main.lua.wsmap",bytes,size);rejected(directory);
    char path[1024];snprintf(path,sizeof path,"%s/main.lua.wsmap",directory);assert(!unlink(path));assert(!mkfifo(path,0600));rejected(directory);assert(!unlink(path));
    loader=ws_loader_create(directory,"app",error,sizeof error);assert(loader);assert(!ws_loader_executable_path(loader,"main.ws"));ws_loader_destroy(loader);
    const char *names[]={"package.wd","main.lua","main.ws"};for(size_t i=0;i<3;i++){snprintf(path,sizeof path,"%s/%s",directory,names[i]);assert(!unlink(path));}assert(!rmdir(directory));
    puts("source maps: provenance, immutable capture, WS entry, hash, malformed data and FIFO boundaries passed");return 0;
}
