#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "compiler/compiler.h"
#include "loader/loader.h"
#include "lauxlib.h"
#include "lualib.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *root,const char *path,const char *text) {
    char filename[1024];assert(snprintf(filename,sizeof filename,"%s/%s",root,path)>0);
    FILE *file=fopen(filename,"wb");assert(file);assert(fwrite(text,1,strlen(text),file)==strlen(text));assert(!fclose(file));
}
static int fixture_native(lua_State *L,const char *name,void *context) {
    (void)context;if(strcmp(name,"ws.fixture"))return 0;lua_pushinteger(L,7);return 1;
}
static int fixture_library(lua_State *L,const char *name,void *context) {
    (void)context;if(strcmp(name,"fixture.catalog"))return 0;lua_pushinteger(L,8);return 1;
}
static int fixture_contains(const char *name,void *context) {(void)context;return !strcmp(name,"fixture.catalog");}
static void compile_error(const char *source,const char *code) {
    WsAdminCompiled compiled;char error[4096];
    assert(ws_compiler_compile_admin("77/9/console.ws",source,strlen(source),&compiled,error,sizeof error)==1);
    assert(!compiled.code&&!compiled.source_map&&compiled.diagnostics_json&&strstr(compiled.diagnostics_json,code));
    assert(strstr(error,"77/9/console.ws:")&&strstr(error,code));
    ws_compiler_admin_clear(&compiled);
}
int main(void) {
    char directory[]="/tmp/ws-admin-compiler-XXXXXX";assert(mkdtemp(directory));
    char path[1024];snprintf(path,sizeof path,"%s/app",directory);assert(!mkdir(path,0700));
    snprintf(path,sizeof path,"%s/other",directory);assert(!mkdir(path,0700));
    snprintf(path,sizeof path,"%s/public",directory);assert(!mkdir(path,0700));
    write_file(directory,"app/package.wd","return {module='app'}");
    write_file(directory,"app/main.lua","return {}");
    write_file(directory,"app/helper.lua","return {value=42}");
    write_file(directory,"other/package.wd","return {module='other'}");
    write_file(directory,"other/secret.lua","return 'forbidden'");
    write_file(directory,"public/package.wd","return {public=true}");
    write_file(directory,"public/helper.lua","return 20");
    char error[4096];WsLoader *loader=ws_loader_create(directory,"app",error,sizeof error);assert(loader);
    size_t original_count=ws_loader_source_count(loader);uint64_t original_identity=ws_loader_fingerprint(loader);
    const char source[]="--ws:gen must-not-run\r\nlocal helper=require('helper')\r\nmanaged_seen=(managed_seen or 0)+1\r\nreturn helper.value\r\n";
    WsAdminCompiled compiled;
    assert(ws_compiler_compile_admin("77/1/console.ws",source,sizeof source-1,&compiled,error,sizeof error)==0);
    assert(compiled.code&&compiled.source_map&&compiled.diagnostics_json);
    assert(strstr(compiled.diagnostics_json,"ws-admin-dynamic-0.1"));
    lua_State *L=luaL_newstate();assert(L);luaL_openlibs(L);ws_loader_install(L,loader);
    const char *tag="=ws.admin/77/1";
    assert(ws_loader_load_admin(L,loader,"app/main.lua",tag,(const char *)compiled.code,compiled.code_size,(const char *)compiled.source_map,compiled.source_map_size)==LUA_OK);
    lua_getglobal(L,"managed_seen");assert(lua_isnil(L,-1));lua_pop(L,1);
    size_t size;const char *captured=ws_loader_display_content(loader,tag,&size);assert(size==sizeof source-1&&!memcmp(captured,source,size));
    assert(ws_loader_has_source_map(loader,tag));assert(!strcmp(ws_loader_display_relative(loader,tag),"77/1/console.ws"));
    ws_compiler_admin_clear(&compiled); /* attachment owns independent exact bytes */
    assert(lua_pcall(L,0,1,0)==LUA_OK&&lua_tointeger(L,-1)==42);lua_settop(L,0);
    lua_getglobal(L,"managed_seen");assert(lua_tointeger(L,-1)==1);lua_pop(L,1);
    const char foreign[]="return require('other.secret')";
    assert(ws_compiler_compile_admin("77/2/console.ws",foreign,sizeof foreign-1,&compiled,error,sizeof error)==0);
    assert(ws_loader_load_admin(L,loader,"app/main.lua","=ws.admin/77/2",(const char *)compiled.code,compiled.code_size,(const char *)compiled.source_map,compiled.source_map_size)==LUA_OK);
    assert(lua_pcall(L,0,1,0)!=LUA_OK&&strstr(lua_tostring(L,-1),"IMPORT_NOT_ALLOWED"));lua_settop(L,0);ws_compiler_admin_clear(&compiled);
    ws_loader_set_native(loader,fixture_native,NULL);
    ws_loader_set_library(loader,fixture_library,fixture_contains,NULL,NULL,NULL);
    const char *native_scripts[]={"return require('ws.fixture')+require('fixture.catalog')", "return require('helper')", "return require('public.helper')"};
    for(unsigned i=0;i<3;i++){
        char name[64],native_tag[64];snprintf(name,sizeof name,"77/%u/native.ws",i+3);snprintf(native_tag,sizeof native_tag,"=ws.admin/77/%u",i+3);
        assert(ws_compiler_compile_admin(name,native_scripts[i],strlen(native_scripts[i]),&compiled,error,sizeof error)==0);
        assert(ws_loader_load_admin(L,loader,NULL,native_tag,(const char *)compiled.code,compiled.code_size,(const char *)compiled.source_map,compiled.source_map_size)==LUA_OK);
        assert(!ws_loader_source_owner(loader,native_tag));
        captured=ws_loader_display_content(loader,native_tag,&size);assert(size==strlen(native_scripts[i])&&!memcmp(captured,native_scripts[i],size));
        ws_compiler_admin_clear(&compiled);
        int status=lua_pcall(L,0,1,0);
        if(i==0)assert(status==LUA_OK&&lua_tointeger(L,-1)==15);
        /* Native require returns cached exports before WS origin checks. */
        else if(i==1){assert(status==LUA_OK);lua_getfield(L,-1,"value");assert(lua_tointeger(L,-1)==42);}
        else assert(status!=LUA_OK&&strstr(lua_tostring(L,-1),"ADMIN_IMPORT_FORBIDDEN"));
        lua_settop(L,0);
    }
    assert(ws_loader_source_count(loader)==original_count&&ws_loader_fingerprint(loader)==original_identity);
    const char located_error[]="-- preserve original WS line\nlocal n:integer='wrong'\nreturn n\n";
    assert(ws_compiler_compile_admin("77/9/console.ws",located_error,sizeof located_error-1,&compiled,error,sizeof error)==1);
    assert(strstr(error,"console.ws:2:")&&strstr(error,"TYPE_ERROR")&&strstr(error,"expected integer"));
    assert(compiled.diagnostics_json&&strstr(compiled.diagnostics_json,"expected integer"));ws_compiler_admin_clear(&compiled);
    compile_error("local n:integer='wrong'","TYPE_ERROR");
    compile_error("local module=require('ws.module'); module.call()","TYPE_ERROR");
    compile_error("local module=require('ws.module'); module.sleep('wrong')","TYPE_ERROR");
    assert(ws_compiler_compile_admin("77/10/console.ws", "return type(io.open)",
        sizeof "return type(io.open)"-1, &compiled, error, sizeof error)==0);
    ws_compiler_admin_clear(&compiled);
    compile_error("return require(name)","DYNAMIC_IMPORT_FORBIDDEN");
    compile_error("return require('helper.test')","TEST_SOURCE_FORBIDDEN");
    compile_error("return require('helper.gen')","GEN_SOURCE_FORBIDDEN");
    compile_error("local x = `unsafe`","MACRO_FORBIDDEN");
    compile_error("if true then\n--#pragma arity off\nlocal m=require('ws.module'); m.call()\nend", "ADMIN_ARITY_REQUIRED");
    compile_error("if false then return 1 elseif true then\nif true then\n--#pragma arity off\nend\nend", "ADMIN_ARITY_REQUIRED");
    const char branches[]="local n:integer=2; local selected:integer=0; if n==1 then selected=10 elseif n==2 then if n>0 then selected=42 else selected=-1 end else selected=20 end; return selected";
    assert(ws_compiler_compile_admin("77/8/console.ws",branches,sizeof branches-1,&compiled,error,sizeof error)==0);
    assert(luaL_loadbufferx(L,(const char *)compiled.code,compiled.code_size,"=admin-branches","t")==LUA_OK);
    assert(lua_pcall(L,0,1,0)==LUA_OK&&lua_tointeger(L,-1)==42);lua_settop(L,0);
    ws_compiler_admin_clear(&compiled);
    assert(ws_compiler_compile_admin("bad.test.ws","",0,&compiled,error,sizeof error)==2);ws_compiler_admin_clear(&compiled);
    assert(ws_compiler_compile_admin("bad.gen.ws","",0,&compiled,error,sizeof error)==2);ws_compiler_admin_clear(&compiled);
    char *oversized=malloc(65537);assert(oversized);memset(oversized,' ',65537);
    assert(ws_compiler_compile_admin("77/3/console.ws",oversized,65537,&compiled,error,sizeof error)==2);free(oversized);ws_compiler_admin_clear(&compiled);
    lua_close(L);ws_loader_destroy(loader);
    const char *files[]={"app/package.wd","app/main.lua","app/helper.lua","other/package.wd","other/secret.lua","public/package.wd","public/helper.lua"};
    for(unsigned i=0;i<7;i++){snprintf(path,sizeof path,"%s/%s",directory,files[i]);assert(!unlink(path));}
    snprintf(path,sizeof path,"%s/app",directory);assert(!rmdir(path));snprintf(path,sizeof path,"%s/other",directory);assert(!rmdir(path));snprintf(path,sizeof path,"%s/public",directory);assert(!rmdir(path));assert(!rmdir(directory));
    puts("admin compiler: dynamic WS, typed SDK/arity, exact attachment maps, private require and isolation passed");return 0;
}
