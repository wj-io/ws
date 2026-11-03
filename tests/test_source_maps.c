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
#include <inttypes.h>
#include "common/sha256.inc"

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
static size_t make_map_path(unsigned char out[8192],const char *root,const char *name) {
    int n=snprintf((char *)out,8192,"WSMP1\n%s\n%zu %zu %zu 4 2\n",digest,strlen(root),strlen(name),strlen(original));assert(n>0);
    unsigned char *p=out+n;memcpy(p,root,strlen(root));p+=strlen(root);
    memcpy(p,name,strlen(name));p+=strlen(name);memcpy(p,original,strlen(original));p+=strlen(original);
    u32(&p,2);u32(&p,3);u32(&p,4);u32(&p,0);
    u32(&p,5);u32(&p,1);u32(&p,3);*p++=0;memcpy(p,"value",5);p+=5;
    u32(&p,5);u32(&p,1);u32(&p,3);*p++=1;memcpy(p,"__tmp",5);p+=5;
    return (size_t)(p-out);
}
static size_t make_map(unsigned char out[8192],const char *root) {
    return make_map_path(out,root,"main.ws");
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
    size_t captured_count=ws_loader_source_count(loader),captured_bytes=ws_loader_source_bytes(loader);
    uint64_t captured_fingerprint=ws_loader_fingerprint(loader);
    unsigned char admin_map[8192];size_t admin_size=make_map(admin_map,"/@ws-admin");
    const char *admin_tag="=ws.admin/1/1";
    assert(ws_loader_load_admin(L,loader,"main.ws",admin_tag,code,strlen(code),(const char *)admin_map,admin_size)==LUA_OK);
    assert(lua_isfunction(L,-1));
    assert(!strcmp(ws_loader_source_path(loader,admin_tag),admin_tag));
    assert(!strcmp(ws_loader_display_path(loader,admin_tag),"/@ws-admin/main.ws"));
    assert(strcmp(ws_loader_display_path(loader,"main.ws"),ws_loader_display_path(loader,admin_tag)));
    text=ws_loader_display_content(loader,admin_tag,&length);assert(length==strlen(original)&&!memcmp(text,original,length));
    assert(ws_loader_display_line(loader,admin_tag,1)==2&&ws_loader_display_line(loader,admin_tag,4)==0);
    assert(ws_loader_compiler_binding(loader,admin_tag,2,"__tmp"));
    assert(lua_pcall(L,0,1,0)==LUA_OK);lua_getfield(L,-1,"value");assert(lua_tointeger(L,-1)==7);lua_settop(L,0);
    assert(ws_loader_load_admin(L,loader,"main.ws",admin_tag,code,strlen(code),(const char *)admin_map,admin_size)!=LUA_OK);lua_settop(L,0);
    admin_size=make_map_path(admin_map,"/@ws-admin","bad.ws");
    const char bad_code[]="invalid ! syntax\n\n\n";char bad_hash[65];sha256((const unsigned char *)bad_code,strlen(bad_code),bad_hash);memcpy(admin_map+6,bad_hash,64);
    assert(ws_loader_load_admin(L,loader,"main.ws","=ws.admin/1/999",bad_code,strlen(bad_code),(const char *)admin_map,admin_size)==LUA_ERRSYNTAX);lua_settop(L,0);
    for(unsigned i=2;i<=64;i++){
        char name[64],tag[64];snprintf(name,sizeof name,"request/%u.ws",i);snprintf(tag,sizeof tag,"=ws.admin/1/%u",i);
        admin_size=make_map_path(admin_map,"/@ws-admin",name);
        assert(ws_loader_load_admin(L,loader,"main.ws",tag,code,strlen(code),(const char *)admin_map,admin_size)==LUA_OK);lua_pop(L,1);
    }
    admin_size=make_map_path(admin_map,"/@ws-admin","overflow.ws");
    assert(ws_loader_load_admin(L,loader,"main.ws","=ws.admin/1/65",code,strlen(code),(const char *)admin_map,admin_size)!=LUA_OK);
    assert(strstr(lua_tostring(L,-1),"ADMIN_SOURCE_BUDGET"));lua_settop(L,0);
    assert(ws_loader_source_count(loader)==captured_count&&ws_loader_source_bytes(loader)==captured_bytes&&ws_loader_fingerprint(loader)==captured_fingerprint);
    lua_close(L);L=NULL;
    ws_loader_clear_admin(loader);ws_loader_clear_admin(NULL);
    assert(!ws_loader_source_path(loader,admin_tag)&&!ws_loader_display_path(loader,admin_tag));
    assert(!ws_loader_display_content(loader,admin_tag,&length)&&length==0);
    assert(ws_loader_display_line(loader,admin_tag,1)==0&&!ws_loader_compiler_binding(loader,admin_tag,2,"__tmp"));
    assert(ws_loader_source_count(loader)==captured_count&&ws_loader_source_bytes(loader)==captured_bytes&&ws_loader_fingerprint(loader)==captured_fingerprint);
    L=luaL_newstate();assert(L);ws_loader_install(L,loader);
    for(unsigned i=1;i<=64;i++){
        char name[64],tag[64];snprintf(name,sizeof name,"request/%u.ws",i);snprintf(tag,sizeof tag,"=ws.admin/2/%u",i);
        admin_size=make_map_path(admin_map,"/@ws-admin",name);
        assert(ws_loader_load_admin(L,loader,"main.ws",tag,code,strlen(code),(const char *)admin_map,admin_size)==LUA_OK);lua_pop(L,1);
    }
    admin_size=make_map_path(admin_map,"/@ws-admin","overflow.ws");
    assert(ws_loader_load_admin(L,loader,"main.ws","=ws.admin/2/65",code,strlen(code),(const char *)admin_map,admin_size)!=LUA_OK);
    assert(strstr(lua_tostring(L,-1),"ADMIN_SOURCE_BUDGET"));lua_settop(L,0);
    assert(!ws_loader_source_path(loader,admin_tag));
    lua_close(L);L=NULL;ws_loader_clear_admin(loader);
    assert(!ws_loader_source_path(loader,"=ws.admin/2/1"));
    assert(ws_loader_source_count(loader)==captured_count&&ws_loader_source_bytes(loader)==captured_bytes&&ws_loader_fingerprint(loader)==captured_fingerprint);
    L=luaL_newstate();assert(L);ws_loader_install(L,loader);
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
