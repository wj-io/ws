#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "compiler.h"
#include "diagnostics/fault.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "ws_compiler_bundle.h"
#include "ws_build.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
enum { MAX_FILES=1024, MAX_FILE_BYTES=4*1024*1024, MAX_SOURCE_BYTES=32*1024*1024 };
typedef struct Blob { char *path; unsigned char *bytes; size_t size; struct Blob *next; } Blob;
typedef struct Invocation {
    const char *project_arg, *output_arg;
    char root[PATH_MAX], output[PATH_MAX], error[4096], build_id[65];
    const char **entry_args;
    size_t entry_count, file_count, source_bytes, lua_bytes, memory_limit;
    uint64_t deadline;
    unsigned timeout_ms;
    bool build, json, test, gen, script, version;
    WsCache *cache;
    WsCacheLease *lease;
    Blob *sources, *outputs;
    char *manifest;
    size_t manifest_size;
    char *report_json, *report_text;
    size_t report_json_size, report_text_size;
} Invocation;

#include "common/sha256.inc"

static uint64_t milliseconds(void) { struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000; }
static bool fail(Invocation *v,const char *code,const char *detail) { snprintf(v->error,sizeof v->error,"%s: %.3900s",code,detail);return false; }
static bool path_join(char out[PATH_MAX],const char *a,const char *b) { return snprintf(out,PATH_MAX,"%s%s%s",a,*a?"/":"",b)<PATH_MAX; }
static bool within(const char *root,const char *path) { size_t n=strlen(root);return !strncmp(root,path,n)&&(!path[n]||path[n]=='/'||!strcmp(root,"/")); }
static size_t utf8_width(const unsigned char *p,size_t remaining);
static bool utf8_path(const char *path) {
    const unsigned char *p=(const unsigned char *)path;size_t remaining=strlen(path);
    while(remaining){size_t n=utf8_width(p,remaining);if(!n)return false;p+=n;remaining-=n;}
    return true;
}
static bool safe_relative(const char *p) {
    if(!*p||*p=='/') return false;
    for(const char *s=p;*s;s++) if((unsigned char)*s<32||(unsigned char)*s==127||*s=='\\') return false;
    for(const char *s=p;*s;) { const char *end=strchr(s,'/');size_t n=end?(size_t)(end-s):strlen(s);
        if(!n||(n==1&&s[0]=='.')||(n==2&&s[0]=='.'&&s[1]=='.')) return false;s+=n;if(*s)s++; }
    return true;
}
static void blobs_free(Blob *b) { while(b){Blob *next=b->next;free(b->path);free(b->bytes);free(b);b=next;} }
static Blob *blob_new(const char *path,const void *bytes,size_t size) {
    Blob *b=calloc(1,sizeof *b);if(!b)return NULL;b->path=strdup(path);b->bytes=malloc(size+1);
    if(!b->path||!b->bytes){blobs_free(b);return NULL;}memcpy(b->bytes,bytes,size);b->bytes[size]=0;b->size=size;return b;
}
static bool same_stat(const struct stat *a,const struct stat *b) {
    if(a->st_dev!=b->st_dev||a->st_ino!=b->st_ino||a->st_size!=b->st_size||a->st_mode!=b->st_mode)return false;
#ifdef __APPLE__
    return a->st_mtimespec.tv_sec==b->st_mtimespec.tv_sec&&a->st_mtimespec.tv_nsec==b->st_mtimespec.tv_nsec&&a->st_ctimespec.tv_sec==b->st_ctimespec.tv_sec&&a->st_ctimespec.tv_nsec==b->st_ctimespec.tv_nsec;
#else
    return a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec&&a->st_ctim.tv_sec==b->st_ctim.tv_sec&&a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
#endif
}
static bool read_blob(Invocation *v,const char *absolute,const char *relative,Blob **result) {
    struct stat before,after,named;int flags=O_RDONLY|O_NONBLOCK;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
#ifdef O_CLOEXEC
    flags|=O_CLOEXEC;
#endif
    int fd=open(absolute,flags);if(fd<0)return fail(v,"COMPILER_SOURCE_IO",strerror(errno));
    unsigned char *data=NULL;bool ok=false;size_t used=0;
    if(fstat(fd,&before)||!S_ISREG(before.st_mode)||before.st_size<0||before.st_size>((strlen(absolute)>6&&!strcmp(absolute+strlen(absolute)-6,".wsmap"))?8*1024*1024:MAX_FILE_BYTES)) {fail(v,"COMPILER_SOURCE_LIMIT",relative);goto done;}
    size_t capacity=(size_t)before.st_size+1;data=malloc(capacity+1);
    if(!data){fail(v,"COMPILER_OUT_OF_MEMORY",relative);goto done;}
    while(used<capacity) {ssize_t n=read(fd,data+used,capacity-used);if(n>0)used+=(size_t)n;else if(!n)break;else if(errno!=EINTR){fail(v,"COMPILER_SOURCE_IO",strerror(errno));goto done;}}
    if(used!=(size_t)before.st_size||fstat(fd,&after)||lstat(absolute,&named)||!same_stat(&before,&after)||!same_stat(&after,&named)) {fail(v,"COMPILER_SOURCE_CHANGED",relative);goto done;}
    *result=blob_new(relative,data,used);if(!*result){fail(v,"COMPILER_OUT_OF_MEMORY",relative);goto done;}ok=true;
done:
    free(data);close(fd);return ok;
}
static bool source_name(const char *name) {size_t n=strlen(name);return !strcmp(name,"package.lua")||!strcmp(name,"package.wd")||(n>3&&(!strcmp(name+n-3,".ws")||!strcmp(name+n-3,".wd")));}
static bool capture_directory(Invocation *v,const char *relative,unsigned depth,Blob **list,size_t *count,size_t *bytes) {
    if(depth>64)return fail(v,"COMPILER_SOURCE_LIMIT","directory depth exceeds 64");
    char absolute[PATH_MAX];if(!path_join(absolute,v->root,relative))return fail(v,"COMPILER_PATH_LIMIT",relative);
    DIR *directory=opendir(absolute);if(!directory)return fail(v,"COMPILER_SOURCE_IO",strerror(errno));
    bool ok=true;struct dirent *item;
    for(;;) {
        errno=0;item=readdir(directory);if(!item){if(errno)ok=fail(v,"COMPILER_SOURCE_IO",strerror(errno));break;}
        if(!strcmp(item->d_name,".")||!strcmp(item->d_name,".."))continue;
        char next[PATH_MAX],full[PATH_MAX];struct stat st;
        if(!path_join(next,relative,item->d_name)||!path_join(full,v->root,next)){ok=fail(v,"COMPILER_PATH_LIMIT",item->d_name);break;}
        if(lstat(full,&st)){ok=fail(v,"COMPILER_SOURCE_CHANGED",next);break;}
        if(S_ISDIR(st.st_mode)) {
            if(item->d_name[0]=='.'||!strcmp(item->d_name,"build")||!strcmp(item->d_name,"vendor")||!strcmp(item->d_name,"node_modules")||(v->output[0]&&within(v->output,full)))continue;
            if(!utf8_path(next)){ok=fail(v,"COMPILER_PATH_ENCODING","captured source paths must be valid UTF-8");break;}
            if(!capture_directory(v,next,depth+1,list,count,bytes)){ok=false;break;}
        } else if(source_name(item->d_name)) {
            if(!utf8_path(next)){ok=fail(v,"COMPILER_PATH_ENCODING","captured source paths must be valid UTF-8");break;}
            if(!safe_relative(next)){ok=fail(v,"COMPILER_SOURCE_PATH",next);break;}
            if(S_ISLNK(st.st_mode)){ok=fail(v,"COMPILER_SOURCE_SYMLINK",next);break;}
            if(*count>=MAX_FILES){ok=fail(v,"COMPILER_SOURCE_LIMIT","more than 1024 source files");break;}
            Blob *b=NULL;if(!read_blob(v,full,next,&b)){ok=false;break;}
            if(b->size>MAX_SOURCE_BYTES-*bytes){blobs_free(b);ok=fail(v,"COMPILER_SOURCE_LIMIT","source exceeds 32 MiB");break;}
            /* Ordered insertion makes captures independent of readdir order. */
            Blob **at=list;while(*at&&strcmp((*at)->path,b->path)<0)at=&(*at)->next;b->next=*at;*at=b;++*count;*bytes+=b->size;
        }
    }
    closedir(directory);return ok;
}
static bool capture(Invocation *v) {
    if(!capture_directory(v,"",0,&v->sources,&v->file_count,&v->source_bytes))return false;
    Blob *second=NULL;size_t count=0,bytes=0;
    bool ok=capture_directory(v,"",0,&second,&count,&bytes);
    if(ok) {Blob *a=v->sources,*b=second;while(a&&b&&!strcmp(a->path,b->path)&&a->size==b->size&&!memcmp(a->bytes,b->bytes,a->size)){a=a->next;b=b->next;}
        if(a||b)ok=fail(v,"COMPILER_SOURCE_CHANGED","project changed between snapshot scans");}
    blobs_free(second);return ok;
}
static void *allocate(void *context,void *pointer,size_t old,size_t size) {
    Invocation *v=context;if(!pointer)old=0;if(!size){free(pointer);v->lua_bytes-=old;return NULL;}
    if(size>old&&size-old>v->memory_limit-v->lua_bytes)return NULL;
    void *result=realloc(pointer,size);if(result)v->lua_bytes=v->lua_bytes-old+size;return result;
}
static void timeout_hook(lua_State *L,lua_Debug *event) {(void)event;Invocation *v=*(Invocation **)lua_getextraspace(L);if(milliseconds()>=v->deadline)luaL_error(L,"COMPILER_TIMEOUT: compilation exceeded its wall-time budget");}
static int hash_api(lua_State *L) {size_t size;const char *s=luaL_checklstring(L,1,&size);char hash[65];sha256((const unsigned char *)s,size,hash);lua_pushstring(L,hash);return 1;}
typedef struct DirectiveScan {
    const char *source;size_t size;WsGenDirectiveCallback callback;void *context;
    char *error;size_t error_size;bool stopped;
} DirectiveScan;
static int scan_directives_operation(lua_State *L) {
    DirectiveScan *scan=lua_touserdata(L,1);luaL_openlibs(L);
    if(luaL_loadbufferx(L,(const char *)ws_compiler_directives,sizeof ws_compiler_directives-1,"@builtin/ws/compiler/directives.lua","t")!=LUA_OK)return lua_error(L);
    lua_call(L,0,1);lua_getfield(L,-1,"scan");lua_pushlstring(L,scan->source,scan->size);lua_pushboolean(L,1);lua_call(L,2,2);
    int directives=lua_gettop(L);size_t count=lua_rawlen(L,directives);
    for(size_t i=1;i<=count;i++){
        lua_rawgeti(L,directives,(lua_Integer)i);lua_getfield(L,-1,"line");unsigned line=(unsigned)luaL_checkinteger(L,-1);lua_pop(L,1);
        lua_getfield(L,-1,"command");size_t size;const char *command=luaL_checklstring(L,-1,&size);
        if(scan->callback(scan->context,line,command,size)){
            scan->stopped=true;if(scan->error_size&&!scan->error[0])snprintf(scan->error,scan->error_size,"GEN_DIRECTIVE_CALLBACK_FAILED");return 0;
        }
        lua_pop(L,2);
    }
    return 0;
}
int ws_compiler_scan_gen_directives(const char *source,size_t size,WsGenDirectiveCallback callback,void *context,char *error,size_t error_size) {
    if(error_size&&error)error[0]=0;
    if(!source||!callback||(error_size&&!error)||size>MAX_FILE_BYTES){if(error&&error_size)snprintf(error,error_size,"GEN_DIRECTIVE_INPUT: source must be <=4MiB and callback is required");return 1;}
    Invocation limits={.memory_limit=64u*1024u*1024u,.timeout_ms=2000};
    lua_State *L=lua_newstate(allocate,&limits,0);
    if(!L){if(error_size)snprintf(error,error_size,"COMPILER_OUT_OF_MEMORY");return 1;}
    lua_atpanic(L,ws_fault_lua_panic);*(Invocation **)lua_getextraspace(L)=&limits;
    limits.deadline=milliseconds()+limits.timeout_ms;lua_sethook(L,timeout_hook,LUA_MASKCOUNT,10000);
    DirectiveScan scan={source,size,callback,context,error,error_size,false};
    lua_pushcfunction(L,scan_directives_operation);lua_pushlightuserdata(L,&scan);int status=lua_pcall(L,1,0,0);
    lua_sethook(L,NULL,0,0);if(status!=LUA_OK&&error_size)ws_fault_lua_error(L,error,error_size);
    lua_close(L);return status!=LUA_OK||scan.stopped?1:0;
}
static void copy_lua_string(lua_State *L,int index,char **out,size_t *size) {
    const char *text=luaL_checklstring(L,index,size);*out=malloc(*size+1);if(!*out)luaL_error(L,"COMPILER_OUT_OF_MEMORY");memcpy(*out,text,*size+1);
}
static bool executable_name(const char *p) {size_t n=strlen(p);return n>3&&!strcmp(p+n-3,".ws")&&!(n>5&&!strcmp(p+n-5,".d.ws"));}
static bool canonical_test_name(const char *p) {size_t n=strlen(p);return (n>=8&&(!strcmp(p+n-8,".test.ws")||!strcmp(p+n-8,".test.wd")))||(n>=9&&!strcmp(p+n-9,".test.lua"));}
static bool test_name(const char *p) {size_t n=strlen(p);return canonical_test_name(p)||(n>=8&&(!strcmp(p+n-8,"_test.ws")||!strcmp(p+n-8,"_test.wd")))||(n>=9&&!strcmp(p+n-9,"_test.lua"));}
static bool gen_name(const char *p) {size_t n=strlen(p);return (n>=7&&(!strcmp(p+n-7,".gen.ws")||!strcmp(p+n-7,".gen.wd")))||(n>=8&&!strcmp(p+n-8,".gen.lua"));}
static void set_string(lua_State *L,int table,const char *key,const char *value) {table=lua_absindex(L,table);lua_pushstring(L,value);lua_setfield(L,table,key);}
static int operation(lua_State *L) {
    Invocation *v=lua_touserdata(L,1);luaL_openlibs(L);
    if(luaL_loadbufferx(L,(const char *)ws_compiler_bundle,sizeof ws_compiler_bundle-1,"@builtin/ws/compiler.lua","t")!=LUA_OK)return lua_error(L);
    lua_call(L,0,1);int frontend=lua_gettop(L);
    lua_newtable(L);int input=lua_gettop(L);
    set_string(L,input,"root",v->root);set_string(L,input,"mode",v->test?"test":"production");
    lua_newtable(L);for(Blob *b=v->sources;b;b=b->next){lua_pushlstring(L,(const char *)b->bytes,b->size);lua_setfield(L,-2,b->path);}lua_setfield(L,input,"files");
    lua_newtable(L);lua_Integer n=0;
    if(v->entry_count) {
        for(size_t i=0;i<v->entry_count;i++) {
            char relative[PATH_MAX];const char *p=v->entry_args[i];
            if(!utf8_path(p))return luaL_error(L,"COMPILER_PATH_ENCODING: entry paths must be valid UTF-8");
            char absolute_entry[PATH_MAX];
            if(*p=='/') {
                char parent[PATH_MAX],canonical_parent[PATH_MAX];
                if(strlen(p)>=sizeof parent)return luaL_error(L,"COMPILER_ENTRY_PATH: path too long");
                snprintf(parent,sizeof parent,"%s",p);char *slash=strrchr(parent,'/');const char *name=strrchr(p,'/')+1;
                if(slash==parent)slash[1]=0;else *slash=0;
                if(!realpath(parent,canonical_parent)||!path_join(absolute_entry,canonical_parent,name))return luaL_error(L,"COMPILER_ENTRY_PATH: %s",p);
                if(!utf8_path(absolute_entry))return luaL_error(L,"COMPILER_PATH_ENCODING: entry paths must be valid UTF-8");
                struct stat st;if(lstat(absolute_entry,&st)||S_ISLNK(st.st_mode))return luaL_error(L,"COMPILER_ENTRY_PATH: entry must be a captured regular file");
                p=absolute_entry;size_t root_size=strlen(v->root);if(!within(v->root,p)||!p[root_size])return luaL_error(L,"COMPILER_ENTRY_OUTSIDE_PROJECT: %s",p);p+=root_size+1;
            }
            while(!strncmp(p,"./",2))p+=2;
            if(!safe_relative(p)||strlen(p)>=sizeof relative)return luaL_error(L,"COMPILER_ENTRY_PATH: %s",p);
            snprintf(relative,sizeof relative,"%s",p);lua_pushstring(L,relative);lua_rawseti(L,-2,++n);
        }
    } else for(Blob *b=v->sources;b;b=b->next)if(executable_name(b->path)&&
        (v->gen?gen_name(b->path):(!gen_name(b->path)&&(!test_name(b->path)||(v->test&&canonical_test_name(b->path)))))){
        lua_pushstring(L,b->path);lua_rawseti(L,-2,++n);
    }
    lua_setfield(L,input,"entries");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_sdk");lua_call(L,1,1);lua_setfield(L,input,"sdk");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_libraries");lua_call(L,1,1);lua_setfield(L,input,"libraries");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_framework");lua_call(L,1,1);lua_setfield(L,input,"framework");
    lua_newtable(L);set_string(L,-1,"target","5.5");if(v->gen)set_string(L,-1,"profile","gen");else if(v->script)set_string(L,-1,"profile","run");lua_pushboolean(L,!v->build);lua_setfield(L,-2,"allow_declaration_entries");lua_setfield(L,input,"options");
    lua_getfield(L,frontend,"compile");lua_pushvalue(L,input);lua_call(L,1,1);int result=lua_gettop(L);
    lua_getfield(L,result,"ok");bool ok=lua_toboolean(L,-1);lua_pop(L,1);
    lua_getfield(L,frontend,"driver");int driver=lua_gettop(L);lua_getfield(L,driver,"finalize");
    lua_pushvalue(L,frontend);lua_pushvalue(L,input);lua_pushvalue(L,result);lua_pushcfunction(L,hash_api);lua_call(L,4,3);
    if(!lua_isnil(L,-1)) {
        size_t size;const char *manifest=lua_tolstring(L,-1,&size);v->manifest=malloc(size+1);if(!v->manifest)return luaL_error(L,"COMPILER_OUT_OF_MEMORY");memcpy(v->manifest,manifest,size+1);v->manifest_size=size;
    }
    lua_pop(L,2); /* report remains, JSON can be rebuilt after publication. */
    if(ok) {
        lua_getfield(L,result,"outputs");int outputs=lua_gettop(L);lua_pushnil(L);
        while(lua_next(L,outputs)) {
            size_t size;const char *path=luaL_checkstring(L,-2),*bytes=luaL_checklstring(L,-1,&size);
            if(!utf8_path(path))return luaL_error(L,"COMPILER_PATH_ENCODING: generated paths must be valid UTF-8");
            bool map=strlen(path)>6&&!strcmp(path+strlen(path)-6,".wsmap");
            if(!safe_relative(path)||strlen(path)>=PATH_MAX||size>(map?8u*1024u*1024u:MAX_FILE_BYTES))return luaL_error(L,"COMPILER_OUTPUT_LIMIT: invalid generated file");
            if(map){if(size<71||memcmp(bytes,"WSMP1\n",6))return luaL_error(L,"COMPILER_SOURCE_MAP");}
            else {
                if(luaL_loadbufferx(L,bytes,size,path,"t")!=LUA_OK)return luaL_error(L,"COMPILER_GENERATED_LUA: %s",lua_tostring(L,-1));
                lua_pop(L,1);
            }
            Blob *b=blob_new(path,bytes,size);if(!b)return luaL_error(L,"COMPILER_OUT_OF_MEMORY");b->next=v->outputs;v->outputs=b;
            lua_pop(L,1);
        }
        lua_pop(L,1);
    }
    lua_getfield(L,-1,"build_id");const char *id=lua_tostring(L,-1);if(id)snprintf(v->build_id,sizeof v->build_id,"%s",id);lua_pop(L,1);
    int report=lua_gettop(L);
    lua_getfield(L,driver,"report_json");lua_pushvalue(L,report);
    if(ok&&v->build){char current[PATH_MAX];if(!path_join(current,v->output,"current"))return luaL_error(L,"COMPILER_PATH_LIMIT");lua_pushstring(L,current);}else lua_pushnil(L);
    lua_call(L,2,1);copy_lua_string(L,-1,&v->report_json,&v->report_json_size);lua_pop(L,1);
    lua_getfield(L,driver,"report_text");lua_pushvalue(L,report);lua_call(L,1,1);copy_lua_string(L,-1,&v->report_text,&v->report_text_size);lua_pop(L,1);
    lua_pushboolean(L,ok);return 1;
}

static bool mkdirs(Invocation *v,const char *path) {
    char copy[PATH_MAX];if(strlen(path)>=sizeof copy)return fail(v,"COMPILER_PATH_LIMIT",path);snprintf(copy,sizeof copy,"%s",path);
    for(char *p=copy+1;;p++) if(*p=='/'||!*p) {char c=*p;*p=0;struct stat st;
        if(mkdir(copy,0755)&&errno!=EEXIST)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
        if(lstat(copy,&st)||!S_ISDIR(st.st_mode))return fail(v,"COMPILER_OUTPUT_PATH","output directories cannot be symlinks");
        *p=c;if(!c)break;}
    return true;
}
static bool write_bytes(Invocation *v,const char *path,const void *bytes,size_t size) {
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0644);if(fd<0)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
    bool ok=true;const unsigned char *p=bytes;size_t left=size;
    while(left){ssize_t n=write(fd,p,left);if(n>0){p+=n;left-=(size_t)n;}else if(n<0&&errno==EINTR)continue;else {ok=fail(v,"COMPILER_OUTPUT_IO",strerror(errno));break;}}
    if(ok&&fsync(fd))ok=fail(v,"COMPILER_OUTPUT_IO",strerror(errno));if(close(fd)&&ok)ok=fail(v,"COMPILER_OUTPUT_IO",strerror(errno));return ok;
}
static bool matches_file(Invocation *v,const char *absolute,const void *expected,size_t size) {
    Blob *b=NULL;if(!read_blob(v,absolute,"artifact",&b))return false;
    bool ok=b->size==size&&!memcmp(b->bytes,expected,size);blobs_free(b);
    return ok?true:fail(v,"COMPILER_OUTPUT_CHANGED",absolute);
}
/* Return the width of a valid Unicode scalar, or zero for an invalid byte
 * sequence. Both manifest parsing and native failure JSON use this boundary. */
static size_t utf8_width(const unsigned char *p,size_t remaining) {
    if(!remaining)return 0;
    if(p[0]<128)return 1;
    size_t n=p[0]>=0xc2&&p[0]<=0xdf?2:p[0]>=0xe0&&p[0]<=0xef?3:p[0]>=0xf0&&p[0]<=0xf4?4:0;
    if(!n||remaining<n)return 0;
    for(size_t i=1;i<n;i++)if(p[i]<0x80||p[i]>0xbf)return 0;
    if((p[0]==0xe0&&p[1]<0xa0)||(p[0]==0xed&&p[1]>=0xa0)||
       (p[0]==0xf0&&p[1]<0x90)||(p[0]==0xf4&&p[1]>=0x90))return 0;
    return n;
}
typedef struct ManifestReader { const unsigned char *cursor,*end; } ManifestReader;
static void manifest_space(ManifestReader *r) {
    while(r->cursor<r->end&&(*r->cursor==' '||*r->cursor=='\t'||*r->cursor=='\r'||*r->cursor=='\n'))++r->cursor;
}
static bool manifest_char(ManifestReader *r,unsigned char c) {
    manifest_space(r);if(r->cursor==r->end||*r->cursor!=c)return false;++r->cursor;return true;
}
static int hex_digit(unsigned char c) {
    return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
}
static bool manifest_hex4(ManifestReader *r,uint32_t *out) {
    if((size_t)(r->end-r->cursor)<4)return false;*out=0;
    for(unsigned i=0;i<4;i++){int digit=hex_digit(*r->cursor++);if(digit<0)return false;*out=(*out<<4)|(unsigned)digit;}
    return true;
}
static bool manifest_append(char *out,size_t capacity,size_t *used,const unsigned char *p,size_t n) {
    if(out){if(n>=capacity||*used>=capacity-n)return false;memcpy(out+*used,p,n);}
    *used+=n;return true;
}
static bool manifest_string(ManifestReader *r,char *out,size_t capacity,size_t *length) {
    if(!manifest_char(r,'"'))return false;size_t used=0;
    while(r->cursor<r->end) {
        unsigned char c=*r->cursor++;
        if(c=='"'){if(out)out[used]=0;if(length)*length=used;return true;}
        if(c<32)return false;
        if(c=='\\') {
            if(r->cursor==r->end)return false;c=*r->cursor++;
            if(c=='u') {
                uint32_t scalar;if(!manifest_hex4(r,&scalar))return false;
                if(scalar>=0xd800&&scalar<=0xdbff) {
                    if((size_t)(r->end-r->cursor)<6||r->cursor[0]!='\\'||r->cursor[1]!='u')return false;
                    r->cursor+=2;uint32_t low;if(!manifest_hex4(r,&low)||low<0xdc00||low>0xdfff)return false;
                    scalar=0x10000+((scalar-0xd800)<<10)+(low-0xdc00);
                } else if(scalar>=0xdc00&&scalar<=0xdfff)return false;
                unsigned char encoded[4];size_t n;
                if(scalar<0x80){encoded[0]=(unsigned char)scalar;n=1;}
                else if(scalar<0x800){encoded[0]=(unsigned char)(0xc0|(scalar>>6));encoded[1]=(unsigned char)(0x80|(scalar&63));n=2;}
                else if(scalar<0x10000){encoded[0]=(unsigned char)(0xe0|(scalar>>12));encoded[1]=(unsigned char)(0x80|((scalar>>6)&63));encoded[2]=(unsigned char)(0x80|(scalar&63));n=3;}
                else {encoded[0]=(unsigned char)(0xf0|(scalar>>18));encoded[1]=(unsigned char)(0x80|((scalar>>12)&63));encoded[2]=(unsigned char)(0x80|((scalar>>6)&63));encoded[3]=(unsigned char)(0x80|(scalar&63));n=4;}
                if(!manifest_append(out,capacity,&used,encoded,n))return false;
            } else {
                switch(c){case '"':case '\\':case '/':break;case 'b':c='\b';break;case 'f':c='\f';break;case 'n':c='\n';break;case 'r':c='\r';break;case 't':c='\t';break;default:return false;}
                if(!manifest_append(out,capacity,&used,&c,1))return false;
            }
        } else {
            const unsigned char *start=r->cursor-1;size_t n=utf8_width(start,(size_t)(r->end-start));if(!n)return false;
            if(!manifest_append(out,capacity,&used,start,n))return false;r->cursor=start+n;
        }
    }
    return false;
}
static bool manifest_number(ManifestReader *r) {
    manifest_space(r);const unsigned char *p=r->cursor;
    if(p<r->end&&*p=='-')++p;if(p==r->end)return false;
    if(*p=='0')++p;
    else {if(*p<'1'||*p>'9')return false;do{++p;}while(p<r->end&&*p>='0'&&*p<='9');}
    if(p<r->end&&*p=='.'){++p;const unsigned char *start=p;while(p<r->end&&*p>='0'&&*p<='9')++p;if(start==p)return false;}
    if(p<r->end&&(*p=='e'||*p=='E')){++p;if(p<r->end&&(*p=='+'||*p=='-'))++p;const unsigned char *start=p;while(p<r->end&&*p>='0'&&*p<='9')++p;if(start==p)return false;}
    r->cursor=p;return true;
}
static bool manifest_value(ManifestReader *r,unsigned depth) {
    if(depth>64)return false;manifest_space(r);if(r->cursor==r->end)return false;
    if(*r->cursor=='"')return manifest_string(r,NULL,0,NULL);
    if(*r->cursor=='{'||*r->cursor=='[') {
        bool object=*r->cursor=='{';unsigned char close=object?'}':']';++r->cursor;
        if(manifest_char(r,close))return true;
        do {
            if(object&&(!manifest_string(r,NULL,0,NULL)||!manifest_char(r,':')))return false;
            if(!manifest_value(r,depth+1))return false;
            if(manifest_char(r,close))return true;
        } while(manifest_char(r,','));
        return false;
    }
    for(unsigned i=0;i<3;i++){const char *literal=i==0?"true":i==1?"false":"null";size_t n=strlen(literal);
        if((size_t)(r->end-r->cursor)>=n&&!memcmp(r->cursor,literal,n)){r->cursor+=n;return true;}}
    return manifest_number(r);
}
static bool lowercase_digest(const char *text,size_t size) {
    if(size!=64)return false;
    for(size_t i=0;i<size;i++)if(!((text[i]>='0'&&text[i]<='9')||(text[i]>='a'&&text[i]<='f')))return false;
    return true;
}
/* Older ws generations have no separate native marker. Validate their actual
 * JSON manifest and its ownership fields, so these artifacts stay compatible
 * while a hash-shaped directory alone cannot masquerade as a generation. */
static bool owned_manifest(const Blob *manifest,const char *root,const char *build_id) {
    ManifestReader r={manifest->bytes,manifest->bytes+manifest->size};unsigned fields=0;
    if(!manifest_char(&r,'{')||manifest_char(&r,'}'))return false;
    do {
        char key[64],value[PATH_MAX];size_t key_size,value_size;
        if(!manifest_string(&r,key,sizeof key,&key_size)||!manifest_char(&r,':'))return false;
        unsigned bit=key_size==14&&!memcmp(key,"schema_version",14)?1:
            key_size==8&&!memcmp(key,"language",8)?2:key_size==8&&!memcmp(key,"build_id",8)?4:
            key_size==17&&!memcmp(key,"compiler_build_id",17)?8:key_size==11&&!memcmp(key,"source_root",11)?16:0;
        if(bit&&fields&bit)return false;fields|=bit;
        if(bit==1){manifest_space(&r);const unsigned char *start=r.cursor;if(!manifest_number(&r)||r.cursor-start!=1||*start!='1')return false;}
        else if(bit) {
            if(!manifest_string(&r,value,sizeof value,&value_size))return false;
            if((bit==2&&(value_size!=2||memcmp(value,"ws",2)))||
               (bit==4&&(value_size!=64||memcmp(value,build_id,64)))||
               (bit==8&&!lowercase_digest(value,value_size))||
               (bit==16&&(value_size!=strlen(root)||memcmp(value,root,value_size))))return false;
        } else if(!manifest_value(&r,1))return false;
        if(manifest_char(&r,'}')){manifest_space(&r);return fields==31&&r.cursor==r.end;}
    } while(manifest_char(&r,','));
    return false;
}
static bool verify_current_manifest(Invocation *v,const char *generation,const char *build_id) {
    char path[PATH_MAX];if(!path_join(path,generation,".ws-build.json"))return fail(v,"COMPILER_PATH_LIMIT",generation);
    Blob *manifest=NULL;if(!read_blob(v,path,"current generation manifest",&manifest))return fail(v,"COMPILER_OUTPUT_CHANGED","current generation has no readable regular ws manifest");
    bool owned=owned_manifest(manifest,v->root,build_id);blobs_free(manifest);
    return owned?true:fail(v,"COMPILER_OUTPUT_CHANGED","current generation manifest is invalid or has different ownership");
}
static bool verify_generation(Invocation *v,const char *generation,const char *relative,unsigned depth) {
    if(depth>64)return fail(v,"COMPILER_OUTPUT_CHANGED","generation directory depth");
    char full[PATH_MAX];if(!path_join(full,generation,relative))return fail(v,"COMPILER_PATH_LIMIT",relative);
    DIR *d=opendir(full);if(!d)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));bool ok=true;struct dirent *item;
    for(;;) {
        errno=0;item=readdir(d);if(!item){if(errno)ok=fail(v,"COMPILER_OUTPUT_IO",strerror(errno));break;}
        if(!strcmp(item->d_name,".")||!strcmp(item->d_name,".."))continue;
        char rel[PATH_MAX],path[PATH_MAX];struct stat st;
        if(!path_join(rel,relative,item->d_name)||!path_join(path,generation,rel)||lstat(path,&st)){ok=fail(v,"COMPILER_OUTPUT_CHANGED","generation inventory");break;}
        if(S_ISDIR(st.st_mode)){if(!verify_generation(v,generation,rel,depth+1)){ok=false;break;}continue;}
        if(!S_ISREG(st.st_mode)){ok=fail(v,"COMPILER_OUTPUT_CHANGED",rel);break;}
        const void *bytes=NULL;size_t size=0;
        if(!strcmp(rel,".ws-build.json")){bytes=v->manifest;size=v->manifest_size;}
        else for(Blob *b=v->outputs;b;b=b->next)if(!strcmp(b->path,rel)){bytes=b->bytes;size=b->size;break;}
        if(!bytes||!matches_file(v,path,bytes,size)){ok=false;if(!v->error[0])fail(v,"COMPILER_OUTPUT_CHANGED",rel);break;}
    }
    closedir(d);return ok;
}
static bool publish(Invocation *v) {
    char marker[PATH_MAX],generations[PATH_MAX],generation[PATH_MAX],current[PATH_MAX],expected[PATH_MAX+64];struct stat st;
    if(!path_join(marker,v->output,".ws-build-root")||!path_join(generations,v->output,".ws-generations")||
       !path_join(generation,generations,v->build_id)||!path_join(current,v->output,"current"))return fail(v,"COMPILER_PATH_LIMIT",v->output);
    size_t marker_size=(size_t)snprintf(expected,sizeof expected,"WS-BUILD-ROOT 1\n%s\n",v->root);
    if(!lstat(v->output,&st)) {
        if(!S_ISDIR(st.st_mode))return fail(v,"COMPILER_OUTPUT_NOT_OWNED","output must be a real directory");
        if(!lstat(marker,&st)){if(!matches_file(v,marker,expected,marker_size))return false;}
        else {
            DIR *d=opendir(v->output);if(!d)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));bool empty=true;struct dirent *e;
            int read_error=0;for(;;){errno=0;e=readdir(d);if(!e){read_error=errno;break;}if(strcmp(e->d_name,".")&&strcmp(e->d_name,"..")){empty=false;break;}}closedir(d);
            if(read_error)return fail(v,"COMPILER_OUTPUT_IO",strerror(read_error));
            if(!empty)return fail(v,"COMPILER_OUTPUT_NOT_OWNED","refusing an existing nonempty output without a matching ws marker");
            if(!write_bytes(v,marker,expected,marker_size))return false;
        }
    } else if(errno!=ENOENT||!mkdirs(v,v->output)||!write_bytes(v,marker,expected,marker_size))return false;
    if(!mkdirs(v,generations))return false;
    if(!lstat(current,&st)) {
        if(!S_ISLNK(st.st_mode))return fail(v,"COMPILER_OUTPUT_CHANGED","current must be the compiler's generation link");
        char existing[PATH_MAX];ssize_t size=readlink(current,existing,sizeof existing-1);
        if(size<0)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));existing[size]=0;
        if(size!=80||strncmp(existing,".ws-generations/",16))return fail(v,"COMPILER_OUTPUT_CHANGED","current link was replaced");
        for(size_t i=16;i<80;i++)if(!((existing[i]>='0'&&existing[i]<='9')||(existing[i]>='a'&&existing[i]<='f')))return fail(v,"COMPILER_OUTPUT_CHANGED","invalid generation link");
        char previous[PATH_MAX];if(!path_join(previous,v->output,existing)||lstat(previous,&st)||!S_ISDIR(st.st_mode))return fail(v,"COMPILER_OUTPUT_CHANGED","current generation is not an owned directory");
        if(!verify_current_manifest(v,previous,existing+16))return false;
    } else if(errno!=ENOENT)return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
    if(!lstat(generation,&st)) {
        if(!S_ISDIR(st.st_mode))return fail(v,"COMPILER_OUTPUT_CHANGED","generation must be a real directory");
        if(!verify_generation(v,generation,"",0))return false;
        char path[PATH_MAX];if(!path_join(path,generation,".ws-build.json")||!matches_file(v,path,v->manifest,v->manifest_size))return false;
        for(Blob *b=v->outputs;b;b=b->next)if(!path_join(path,generation,b->path)||!matches_file(v,path,b->bytes,b->size))return false;
    } else {
        char stage[PATH_MAX];if(snprintf(stage,sizeof stage,"%s/.pending-XXXXXX",generations)>=(int)sizeof stage||!mkdtemp(stage))return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
        for(Blob *b=v->outputs;b;b=b->next) {
            char path[PATH_MAX],parent[PATH_MAX];if(!path_join(path,stage,b->path))return fail(v,"COMPILER_PATH_LIMIT",b->path);
            snprintf(parent,sizeof parent,"%s",path);char *slash=strrchr(parent,'/');if(slash)*slash=0;
            if(!mkdirs(v,parent)||!write_bytes(v,path,b->bytes,b->size))return false;
        }
        char manifest[PATH_MAX];if(!path_join(manifest,stage,".ws-build.json")||!write_bytes(v,manifest,v->manifest,v->manifest_size))return false;
        if(rename(stage,generation))return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
    }
    char temporary[PATH_MAX],link_target[96];if(snprintf(temporary,sizeof temporary,"%s/.current-%ld",v->output,(long)getpid())>=(int)sizeof temporary)return fail(v,"COMPILER_PATH_LIMIT",v->output);
    snprintf(link_target,sizeof link_target,".ws-generations/%s",v->build_id);
    if(symlink(link_target,temporary))return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));
    if(rename(temporary,current)){int saved=errno;(void)unlink(temporary);errno=saved;return fail(v,"COMPILER_OUTPUT_IO",strerror(errno));}
    return true;
}

static void json_string(const char *s) {
    putchar('"');const unsigned char *p=(const unsigned char *)s;size_t remaining=strlen(s);
    while(remaining) {
        if(*p=='"'||*p=='\\'){printf("\\%c",*p);++p;--remaining;}
        else if(*p<32){printf("\\u%04x",*p);++p;--remaining;}
        else {size_t n=utf8_width(p,remaining);if(n){fwrite(p,1,n,stdout);p+=n;remaining-=n;}else {fputs("\\ufffd",stdout);++p;--remaining;}}
    }
    putchar('"');
}
static void print_failure(Invocation *v) {
    if(!v->json){fprintf(stderr,"%s\n",v->error);return;}
    fputs("{\"schema_version\":1,\"success\":false,\"compiler_core\":\"" WS_LANGUAGE_COMPILER_CORE "\",\"core_version\":\"" WS_LANGUAGE_COMPILER_CORE_VERSION "\",\"core_origin\":" WS_LANGUAGE_COMPILER_CORE_ORIGIN_JSON ",\"column_encoding\":\"utf8\",\"diagnostics\":[{\"file\":",stdout);json_string(v->root[0]?v->root:v->project_arg);
    fputs(",\"line\":1,\"column\":1,\"severity\":\"error\",\"code\":\"COMPILER_FAILURE\",\"message\":",stdout);json_string(v->error);puts("}]}");
}
static void print_report(Invocation *v,bool accepted) {
    if(v->json){fwrite(v->report_json,1,v->report_json_size,stdout);putchar('\n');}
    else {fwrite(v->report_text,1,v->report_text_size,stderr);if(accepted)printf("ws %s succeeded%s%s\n",v->build?"build":"check",v->build?": ":"",v->build?v->output:"");}
}
static int config_compile_operation(lua_State *L) {
    Invocation *v=lua_touserdata(L,1);
    luaL_openlibs(L);
    if(luaL_loadbufferx(L,(const char *)ws_compiler_bundle,sizeof ws_compiler_bundle-1,"@builtin/ws/compiler.lua","t")!=LUA_OK)return lua_error(L);
    lua_call(L,0,1);int frontend=lua_gettop(L);
    lua_newtable(L);int input=lua_gettop(L);
    set_string(L,input,"root",v->root);set_string(L,input,"mode","production");
    lua_newtable(L);lua_pushlstring(L,(const char *)v->sources->bytes,v->sources->size);lua_setfield(L,-2,v->sources->path);lua_setfield(L,input,"files");
    lua_newtable(L);lua_pushstring(L,v->sources->path);lua_rawseti(L,-2,1);lua_setfield(L,input,"entries");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_sdk");lua_call(L,1,1);lua_setfield(L,input,"sdk");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_libraries");lua_call(L,1,1);lua_setfield(L,input,"libraries");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_framework");lua_call(L,1,1);lua_setfield(L,input,"framework");
    lua_newtable(L);set_string(L,-1,"profile","config");set_string(L,-1,"target","5.5");lua_setfield(L,input,"options");
    lua_getfield(L,frontend,"compile");lua_pushvalue(L,input);lua_call(L,1,1);int result=lua_gettop(L);
    lua_getfield(L,result,"ok");bool ok=lua_toboolean(L,-1);lua_pop(L,1);
    if(!ok){
        lua_getfield(L,result,"diagnostics");lua_rawgeti(L,-1,1);
        int diagnostic=lua_gettop(L);
        lua_getfield(L,diagnostic,"line");lua_Integer line=lua_tointeger(L,-1);lua_pop(L,1);
        lua_getfield(L,diagnostic,"column");lua_Integer column=lua_tointeger(L,-1);lua_pop(L,1);
        lua_getfield(L,-1,"message");const char *message=lua_tostring(L,-1);
        snprintf(v->error,sizeof v->error,"WS_CONFIG_COMPILE: %.1200s/%.380s:%lld:%lld: %.2400s",v->root,v->sources->path,
                 (long long)(line>0?line:1),(long long)(column>0?column:1),message?message:"configuration compilation failed");
        return luaL_error(L,"%s",v->error);
    }
    char generated[PATH_MAX];size_t length=strlen(v->sources->path);
    if(length<3||length+2>=sizeof generated)return luaL_error(L,"COMPILER_PATH_LIMIT");
    memcpy(generated,v->sources->path,length-3);memcpy(generated+length-3,".lua",5);
    lua_getfield(L,result,"outputs");lua_getfield(L,-1,generated);
    size_t size;const char *code=luaL_checklstring(L,-1,&size);
    if(size>MAX_FILE_BYTES)return luaL_error(L,"COMPILER_OUTPUT_LIMIT");
    v->outputs=blob_new(generated,code,size);
    if(!v->outputs)return luaL_error(L,"COMPILER_OUT_OF_MEMORY");
    return 0;
}

int ws_compiler_loadfile(lua_State *target,const char *path) {
    size_t length=path?strlen(path):0;
    if(length>=3&&!strcmp(path+length-3,".wd")){
        lua_pushliteral(target,"DECLARATION_NOT_EXECUTABLE: .wd files contain declarations only");return LUA_ERRSYNTAX;
    }
    if(length<3||strcmp(path+length-3,".ws"))return luaL_loadfilex(target,path,"t");
    Invocation v={.timeout_ms=10000,.memory_limit=128u*1024u*1024u};
    lua_State *compiler=NULL;char canonical[PATH_MAX],chunkname[PATH_MAX+2];int result=LUA_ERRSYNTAX;
    if(!utf8_path(path)){fail(&v,"COMPILER_PATH_ENCODING","configuration path");goto done;}
    if(test_name(path)){fail(&v,"TEST_SOURCE_FORBIDDEN",path);goto done;}
    if(gen_name(path)){fail(&v,"GEN_SOURCE_FORBIDDEN",path);goto done;}
    if(!realpath(path,canonical)){fail(&v,"COMPILER_SOURCE_IO",strerror(errno));goto done;}
    const char *name=strrchr(canonical,'/');name=name?name+1:canonical;
    if(test_name(name)){fail(&v,"TEST_SOURCE_FORBIDDEN",path);goto done;}
    if(gen_name(name)){fail(&v,"GEN_SOURCE_FORBIDDEN",path);goto done;}
    size_t name_size=strlen(name);
    if(name_size>5&&!strcmp(name+name_size-5,".d.ws")){fail(&v,"DECLARATION_EXTENSION_RENAMED","rename .d.ws to .wd");goto done;}
    if(!utf8_path(canonical)){fail(&v,"COMPILER_PATH_ENCODING","configuration path");goto done;}
    snprintf(v.root,sizeof v.root,"%s",canonical);char *slash=strrchr(v.root,'/');if(slash==v.root)slash[1]=0;else if(slash)*slash=0;
    if(!read_blob(&v,canonical,name,&v.sources))goto done;
    compiler=lua_newstate(allocate,&v,0);
    if(!compiler){fail(&v,"COMPILER_OUT_OF_MEMORY","configuration compiler VM");goto done;}
    lua_atpanic(compiler,ws_fault_lua_panic);*(Invocation **)lua_getextraspace(compiler)=&v;
    v.deadline=milliseconds()+v.timeout_ms;lua_sethook(compiler,timeout_hook,LUA_MASKCOUNT,10000);
    lua_pushcfunction(compiler,config_compile_operation);lua_pushlightuserdata(compiler,&v);
    int status=lua_pcall(compiler,1,0,0);lua_sethook(compiler,NULL,0,0);
    if(status!=LUA_OK){if(status==LUA_ERRMEM)result=LUA_ERRMEM;ws_fault_lua_error(compiler,v.error,sizeof v.error);goto done;}
    lua_close(compiler);compiler=NULL;
    snprintf(chunkname,sizeof chunkname,"@%s",canonical);
    result=luaL_loadbufferx(target,(const char *)v.outputs->bytes,v.outputs->size,chunkname,"t");
done:
    if(compiler)lua_close(compiler);blobs_free(v.sources);blobs_free(v.outputs);
    if(v.error[0])lua_pushstring(target,v.error);
    return result;
}

void ws_compiler_print_version(void) {
    printf("Language=ws\nLanguageVersion=%s\nLanguageCompilerBuildID=%s\nLanguageCompilerCore=%s\nLanguageCompilerCoreVersion=%s\nLanguageTargetLua=5.5\nLanguageDefaultInitialization=%s\n",
           WS_LANGUAGE_VERSION,WS_LANGUAGE_COMPILER_BUILD_ID,WS_LANGUAGE_COMPILER_CORE,WS_LANGUAGE_COMPILER_CORE_VERSION,
           WS_LANGUAGE_DEFAULT_INITIALIZATION);
}
static bool integer_option(const char *s,unsigned *out,unsigned low,unsigned high) {char *end;errno=0;unsigned long n=strtoul(s,&end,10);if(errno||!*s||*s=='-'||*end||n<low||n>high)return false;*out=(unsigned)n;return true;}
static bool canonical_output(Invocation *v) {
    char prefix[PATH_MAX],suffix[PATH_MAX]="",resolved[PATH_MAX];
    struct stat st;
    if(!lstat(v->output,&st)&&S_ISLNK(st.st_mode))return fail(v,"COMPILER_OUTPUT_PATH","output root cannot be a symlink");
    snprintf(prefix,sizeof prefix,"%s",v->output);
    while(!realpath(prefix,resolved)) {
        if(errno!=ENOENT)return fail(v,"COMPILER_OUTPUT_PATH",strerror(errno));
        char *slash=strrchr(prefix,'/');if(!slash||!slash[1])return fail(v,"COMPILER_OUTPUT_PATH",prefix);
        char next[PATH_MAX];if(snprintf(next,sizeof next,"%s%s%s",slash+1,*suffix?"/":"",suffix)>=(int)sizeof next)return fail(v,"COMPILER_PATH_LIMIT",v->output);
        snprintf(suffix,sizeof suffix,"%s",next);if(slash==prefix)slash[1]=0;else *slash=0;
    }
    char normalized[PATH_MAX];snprintf(normalized,sizeof normalized,"%s",resolved);
    char *save=NULL;for(char *part=strtok_r(suffix,"/",&save);part;part=strtok_r(NULL,"/",&save)) {
        if(!strcmp(part,"."))continue;
        if(!strcmp(part,"..")){char *slash=strrchr(normalized,'/');if(slash==normalized)slash[1]=0;else if(slash)*slash=0;continue;}
        char next[PATH_MAX];if(!path_join(next,normalized,part))return fail(v,"COMPILER_PATH_LIMIT",v->output);snprintf(normalized,sizeof normalized,"%s",next);
    }
    snprintf(v->output,sizeof v->output,"%s",normalized);return true;
}
static int run_invocation(Invocation *v,bool silent,char **report_json,size_t *report_size) {
    int outcome=2;lua_State *L=NULL;
    if(!utf8_path(v->project_arg)){fail(v,"COMPILER_PATH_ENCODING","project path must be valid UTF-8");goto failed;}
    if(!realpath(v->project_arg,v->root)){fail(v,"COMPILER_PROJECT_IO",strerror(errno));goto failed;}
    if(!utf8_path(v->root)){fail(v,"COMPILER_PATH_ENCODING","canonical project path must be valid UTF-8");goto failed;}
    struct stat root_stat;if(stat(v->root,&root_stat)||!S_ISDIR(root_stat.st_mode)){fail(v,"COMPILER_PROJECT_IO","project must be a directory");goto failed;}
    if(v->build) {
        if(v->output_arg&&!utf8_path(v->output_arg)){fail(v,"COMPILER_PATH_ENCODING","output path must be valid UTF-8");goto failed;}
        if(v->output_arg) {if(*v->output_arg=='/'){if(strlen(v->output_arg)>=sizeof v->output){fail(v,"COMPILER_PATH_LIMIT","output path");goto failed;}snprintf(v->output,sizeof v->output,"%s",v->output_arg);}else {char cwd[PATH_MAX];if(!getcwd(cwd,sizeof cwd)||!path_join(v->output,cwd,v->output_arg)){fail(v,"COMPILER_PATH_LIMIT","output path");goto failed;}}}
        else if(!path_join(v->output,v->root,v->gen?".ws-gen":v->script?".ws-run":".ws-build")){fail(v,"COMPILER_PATH_LIMIT","output path");goto failed;}
        if(!canonical_output(v))goto failed;
        if(!utf8_path(v->output)){fail(v,"COMPILER_PATH_ENCODING","canonical output path must be valid UTF-8");goto failed;}
        if(!strcmp(v->output,v->root)||within(v->output,v->root)){fail(v,"COMPILER_OUTPUT_PATH","output cannot contain the input project");goto failed;}
    }
    if(!capture(v))goto failed;
    if(v->cache){
        Digest identity={.h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}};
        const char *parts[]={"ws-runtime-source-v1",WS_LANGUAGE_COMPILER_BUILD_ID,WS_VM_BUILD_ID,WS_VM_ABI,WS_HOST_ABI,v->root,v->entry_args[0],"server"};
        for(unsigned i=0;i<sizeof parts/sizeof parts[0];i++)digest_update(&identity,(const unsigned char *)parts[i],strlen(parts[i])+1);
        for(Blob *b=v->sources;b;b=b->next){char hash[65];sha256(b->bytes,b->size,hash);digest_update(&identity,(const unsigned char *)b->path,strlen(b->path)+1);digest_update(&identity,(const unsigned char *)hash,65);}
        /* Canonical digest state is serialized explicitly, excluding padding. */
        char state[256],key[65];size_t used=0;
        for(unsigned i=0;i<8;i++)used+=(size_t)snprintf(state+used,sizeof state-used,"%08" PRIx32,identity.h[i]);
        used+=(size_t)snprintf(state+used,sizeof state-used,"/%" PRIu64 "/%zu/",identity.count,identity.used);
        for(size_t i=0;i<identity.used;i++)used+=(size_t)snprintf(state+used,sizeof state-used,"%02x",identity.block[i]);
        sha256((const unsigned char *)state,used,key);
        const char *cache_root=ws_cache_directory(v->cache);
        if(within(v->root,cache_root)||within(cache_root,v->root)){fail(v,"CACHE_SOURCE_CONFLICT","cache and source roots must be disjoint");goto failed;}
        bool hit=false;v->lease=ws_cache_acquire(v->cache,key,&hit,v->error,sizeof v->error);
        if(!v->lease)goto failed;
        snprintf(v->output,sizeof v->output,"%s",ws_cache_output(v->lease));
        if(hit){outcome=0;goto done;}
    }
    L=lua_newstate(allocate,v,0);if(!L){fail(v,"COMPILER_OUT_OF_MEMORY","cannot create compiler VM");goto failed;}
    lua_atpanic(L,ws_fault_lua_panic);*(Invocation **)lua_getextraspace(L)=v;v->deadline=milliseconds()+v->timeout_ms;lua_sethook(L,timeout_hook,LUA_MASKCOUNT,10000);
    lua_pushcfunction(L,operation);lua_pushlightuserdata(L,v);int status=lua_pcall(L,1,1,0);
    lua_sethook(L,NULL,0,0);
    if(status!=LUA_OK){if(status==LUA_ERRMEM)fail(v,"COMPILER_MEMORY_LIMIT","compiler memory quota exhausted");else ws_fault_lua_error(L,v->error,sizeof v->error);goto failed;}
    bool accepted=lua_toboolean(L,-1);lua_pop(L,1);outcome=accepted?0:1;
    lua_close(L);L=NULL; /* All allocating work and finalizers precede publication. */
    if(accepted&v->build&&!publish(v))goto failed;
    if(accepted&&v->cache&&!ws_cache_publish(v->lease,v->build_id,v->error,sizeof v->error))goto failed;
    if(!silent)print_report(v,accepted);
    goto done;
failed:
    outcome=2;if(!silent)print_failure(v);
done:
    if(v->cache&&outcome==1&&v->report_text&&v->report_text[0])snprintf(v->error,sizeof v->error,"%.4000s",v->report_text);
    if(L)lua_close(L);blobs_free(v->sources);blobs_free(v->outputs);free(v->manifest);free(v->report_text);
    if(outcome==1&&v->report_json&&!v->error[0])snprintf(v->error,sizeof v->error,"COMPILER_DIAGNOSTICS: source checks failed");
    if(report_json&&outcome<=1){*report_json=v->report_json;if(report_size)*report_size=v->report_json_size;v->report_json=NULL;}
    free(v->report_json);return outcome;
}

int ws_compiler_prepare_source(const char *project,const char *entry,WsCache *cache,
                               WsCacheLease **lease,char *root,size_t root_capacity,char *error,size_t error_capacity){
    if(lease)*lease=NULL;
    if(!project||!entry||!cache||!lease||!root||!root_capacity){if(error_capacity)snprintf(error,error_capacity,"COMPILER_ARGUMENT");return 2;}
    Invocation v={.project_arg=project,.build=true,.cache=cache,.timeout_ms=10000,.memory_limit=128u*1024u*1024u};
    const char *entries[]={entry};v.entry_args=entries;v.entry_count=1;
    int result=run_invocation(&v,true,NULL,NULL);
    if(!result && strlen(ws_cache_generation(v.lease))<root_capacity){
        snprintf(root,root_capacity,"%s",ws_cache_generation(v.lease));*lease=v.lease;
    }else{
        if(!result)result=2;
        if(error_capacity)snprintf(error,error_capacity,"%s",v.error[0]?v.error:"SOURCE_COMPILE_FAILED: run ws check for diagnostics");
        ws_cache_release(v.lease);
    }
    return result;
}

int ws_compiler_main(int argc,char **argv,int build) {
    Invocation v={.project_arg=".",.build=build!=0,.timeout_ms=10000,.memory_limit=128u*1024u*1024u};
    v.entry_args=calloc((size_t)argc+1,sizeof *v.entry_args);if(!v.entry_args)return 2;
    int outcome=2;bool positional=false;
    for(int i=0;i<argc&&strcmp(argv[i],"--");i++)if(!strcmp(argv[i],"--json"))v.json=true;
    for(int i=0;i<argc;i++) {
        const char *arg=argv[i];
        if(!positional&&!strcmp(arg,"--")){positional=true;continue;}
        if(!positional&&(!strcmp(arg,"--help")||!strcmp(arg,"-h"))) {
            puts("Usage: ws check [--project DIR] [--test|--gen|--script] [--json] [FILE ...]\n"
                 "       ws build [--project DIR] [--out DIR] [--test|--gen|--script] [--json] [FILE.ws ...]\n"
                 "       ws check --version\n"
                 "       --timeout-ms 100..60000 (default 10000), --max-memory-mb 16..1024 (default 128)\n"
                 "Relative entries are project-relative; --out is cwd-relative. Output uses DIR/current.\n"
                 "ws check accepts .ws implementation and .wd declaration entries; ws build emits .ws implementations only.\n"
                 "Uninitialized primitive variables use zero defaults; other nil semantics follow Teal.\n"
                 "Full managed hot reload is not implemented.");outcome=0;goto done;
        }
        if(!positional&&!strcmp(arg,"--json")){v.json=true;continue;}
        if(!positional&&!strcmp(arg,"--test")){v.test=true;continue;}
        if(!positional&&!strcmp(arg,"--gen")){v.gen=true;continue;}
        if(!positional&&!strcmp(arg,"--script")){v.script=true;continue;}
        if(!positional&&!strcmp(arg,"--version")){v.version=true;continue;}
        if(!positional&&(!strcmp(arg,"--project")||!strcmp(arg,"--out")||!strcmp(arg,"--timeout-ms")||!strcmp(arg,"--max-memory-mb"))) {
            if(i+1>=argc){fail(&v,"COMPILER_ARGUMENT","missing option value");goto failed;}
            const char *value=argv[++i];unsigned number;
            if(!strcmp(arg,"--project"))v.project_arg=value;
            else if(!strcmp(arg,"--out")){if(!v.build){fail(&v,"COMPILER_ARGUMENT","--out requires ws build");goto failed;}v.output_arg=value;}
            else if(!strcmp(arg,"--timeout-ms")){if(!integer_option(value,&v.timeout_ms,100,60000)){fail(&v,"COMPILER_ARGUMENT","invalid timeout");goto failed;}}
            else {if(!integer_option(value,&number,16,1024)){fail(&v,"COMPILER_ARGUMENT","invalid memory limit");goto failed;}v.memory_limit=(size_t)number*1024*1024;}
        } else if(!positional&&*arg=='-'){fail(&v,"COMPILER_ARGUMENT",arg);goto failed;}
        else v.entry_args[v.entry_count++]=arg;
    }
    if(v.version){if(v.json)puts("{\"language\":\"ws\",\"language_version\":\"" WS_LANGUAGE_VERSION "\",\"compiler_build_id\":\"" WS_LANGUAGE_COMPILER_BUILD_ID "\",\"compiler_core\":\"" WS_LANGUAGE_COMPILER_CORE "\",\"core_version\":\"" WS_LANGUAGE_COMPILER_CORE_VERSION "\",\"core_origin\":" WS_LANGUAGE_COMPILER_CORE_ORIGIN_JSON ",\"teal_base\":\"" WS_TEAL_BASE "\",\"teal_commit\":\"" WS_TEAL_COMMIT "\",\"target_lua\":\"5.5\",\"default_initialization\":\"" WS_LANGUAGE_DEFAULT_INITIALIZATION "\"}");else ws_compiler_print_version();outcome=0;goto done;}
    if((int)v.test+(int)v.gen+(int)v.script>1){fail(&v,"COMPILER_ARGUMENT","--test, --gen and --script are mutually exclusive");goto failed;}
    outcome=run_invocation(&v,false,NULL,NULL);goto done;
failed:
    outcome=2;print_failure(&v);
done:
    free(v.entry_args);return outcome;
}

int ws_compiler_build_project_report(const char *project,const char *out,const char *const *entries,size_t count,const char *profile,
                                    char **report_json,size_t *report_size,char *error,size_t error_size) {
    if(report_json)*report_json=NULL;if(report_size)*report_size=0;if(error_size)error[0]=0;
    if(!project||!out||!profile||count>MAX_FILES||(count&&!entries)||
       (strcmp(profile,"server")&&strcmp(profile,"test")&&strcmp(profile,"gen")&&strcmp(profile,"run"))){
        if(error_size)snprintf(error,error_size,"COMPILER_ARGUMENT: invalid project build arguments");return 2;
    }
    Invocation v={.project_arg=project,.output_arg=out,.build=true,.test=!strcmp(profile,"test"),.gen=!strcmp(profile,"gen"),.script=!strcmp(profile,"run"),
        .timeout_ms=10000,.memory_limit=128u*1024u*1024u,.entry_count=count};
    v.entry_args=calloc(count?count:1,sizeof *v.entry_args);
    if(!v.entry_args){if(error_size)snprintf(error,error_size,"COMPILER_OUT_OF_MEMORY");return 2;}
    for(size_t i=0;i<count;i++){if(!entries[i]){free(v.entry_args);if(error_size)snprintf(error,error_size,"COMPILER_ARGUMENT: nil entry");return 2;}v.entry_args[i]=entries[i];}
    int result=run_invocation(&v,true,report_json,report_size);
    if(result&&error_size)snprintf(error,error_size,"%s",v.error[0]?v.error:"COMPILER_FAILURE");
    free(v.entry_args);return result;
}

int ws_compiler_build_project(const char *project,const char *out,const char *const *entries,size_t count,const char *profile,
                             char *error,size_t error_size) {
    char *report=NULL;size_t size=0;
    int result=ws_compiler_build_project_report(project,out,entries,count,profile,&report,&size,error,error_size);
    free(report);return result;
}


void ws_compiler_admin_clear(WsAdminCompiled *result) {
    if (!result) return;
    free(result->code);free(result->source_map);free(result->diagnostics_json);
    memset(result,0,sizeof *result);
}

static void admin_first_diagnostic(lua_State *L,int result,Invocation *v) {
    int top=lua_gettop(L);
    lua_getfield(L,result,"diagnostics");
    if(lua_istable(L,-1))for(size_t i=1;i<=lua_rawlen(L,-1);i++){
        lua_rawgeti(L,-1,(lua_Integer)i);
        lua_getfield(L,-1,"severity");const char *severity=lua_tostring(L,-1);
        bool is_error=severity&&!strcmp(severity,"error");lua_pop(L,1);
        if(is_error){
            lua_getfield(L,-1,"file");const char *file=lua_tostring(L,-1);lua_pop(L,1);
            lua_getfield(L,-1,"line");lua_Integer line=lua_tointeger(L,-1);lua_pop(L,1);
            lua_getfield(L,-1,"column");lua_Integer column=lua_tointeger(L,-1);lua_pop(L,1);
            lua_getfield(L,-1,"code");const char *code=lua_tostring(L,-1);lua_pop(L,1);
            lua_getfield(L,-1,"message");const char *message=lua_tostring(L,-1);lua_pop(L,1);
            const char *prefix=file&&file[0]!='@'&&file[0]!='/'?"/@ws-admin/":"";
            snprintf(v->error,sizeof v->error,"ADMIN_COMPILE_DIAGNOSTICS: %s%.512s:%lld:%lld: %.96s: %.3000s",
                     prefix,file?file:"<admin>",(long long)(line>0?line:1),(long long)(column>0?column:1),
                     code?code:"WS_ERROR",message?message:"source checks failed");
            break;
        }
        lua_pop(L,1);
    }
    lua_settop(L,top);
}

static int admin_compile_operation(lua_State *L) {
    Invocation *v=lua_touserdata(L,1);
    luaL_openlibs(L);
    if(luaL_loadbufferx(L,(const char *)ws_compiler_bundle,sizeof ws_compiler_bundle-1,"@builtin/ws/compiler.lua","t")!=LUA_OK)return lua_error(L);
    lua_call(L,0,1);int frontend=lua_gettop(L);
    lua_newtable(L);int request=lua_gettop(L);
    set_string(L,request,"name",v->sources->path);
    lua_pushlstring(L,(const char *)v->sources->bytes,v->sources->size);lua_setfield(L,request,"source");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_sdk");lua_call(L,1,1);lua_setfield(L,request,"sdk");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_libraries");lua_call(L,1,1);lua_setfield(L,request,"libraries");
    lua_getglobal(L,"require");lua_pushliteral(L,"ws.compiler_framework");lua_call(L,1,1);lua_setfield(L,request,"framework");
    lua_getfield(L,frontend,"compile_admin");lua_pushvalue(L,request);lua_call(L,1,1);int result=lua_gettop(L);
    lua_getfield(L,result,"ok");bool accepted=lua_toboolean(L,-1);lua_pop(L,1);
    if(!accepted)admin_first_diagnostic(L,result,v);
    lua_newtable(L);int input=lua_gettop(L);
    set_string(L,input,"root","/@ws-admin");set_string(L,input,"mode","production");
    lua_newtable(L);lua_pushlstring(L,(const char *)v->sources->bytes,v->sources->size);lua_setfield(L,-2,v->sources->path);lua_setfield(L,input,"files");
    lua_newtable(L);lua_pushstring(L,v->sources->path);lua_rawseti(L,-2,1);lua_setfield(L,input,"entries");
    lua_getfield(L,frontend,"driver");lua_getfield(L,-1,"finalize");
    lua_pushvalue(L,frontend);lua_pushvalue(L,input);lua_pushvalue(L,result);lua_pushcfunction(L,hash_api);lua_call(L,4,3);
    size_t report_size;const char *report=luaL_checklstring(L,-2,&report_size);
    v->report_json=malloc(report_size+1);if(!v->report_json)return luaL_error(L,"COMPILER_OUT_OF_MEMORY");
    memcpy(v->report_json,report,report_size);v->report_json[report_size]=0;v->report_json_size=report_size;
    if(accepted){
        char code_name[520],map_name[530];size_t size=strlen(v->sources->path);
        memcpy(code_name,v->sources->path,size-3);memcpy(code_name+size-3,".lua",5);
        snprintf(map_name,sizeof map_name,"%s.wsmap",code_name);
        lua_getfield(L,result,"outputs");
        const char *names[]={code_name,map_name};const size_t limits[]={256u*1024u,1024u*1024u};
        for(unsigned i=0;i<2;i++){
            lua_getfield(L,-1,names[i]);size_t bytes;const char *data=luaL_checklstring(L,-1,&bytes);
            if(bytes>limits[i])return luaL_error(L,"ADMIN_OUTPUT_LIMIT");
            Blob *blob=blob_new(names[i],data,bytes);if(!blob)return luaL_error(L,"COMPILER_OUT_OF_MEMORY");
            blob->next=v->outputs;v->outputs=blob;lua_pop(L,1);
        }
    }
    lua_pushboolean(L,accepted);return 1;
}

int ws_compiler_compile_admin(const char *name,const char *source,size_t size,
                              WsAdminCompiled *out,char *error,size_t error_size) {
    if(error_size)error[0]=0;
    if(out)memset(out,0,sizeof *out);
    size_t name_size=name?strlen(name):0;
    if(!out||!name||name_size>512||name_size<4||!safe_relative(name)||!utf8_path(name)||
       strcmp(name+name_size-3,".ws")||test_name(name)||gen_name(name)||
       (name_size>=5&&!strcmp(name+name_size-5,".d.ws"))||(!source&&size)||size>65536){
        if(error_size)snprintf(error,error_size,"ADMIN_SOURCE_INVALID: one ordinary .ws identity and source <=64KiB required");return 2;
    }
    Invocation v={.timeout_ms=1000,.memory_limit=128u*1024u*1024u};
    v.sources=blob_new(name,source?source:"",size);lua_State *L=NULL;int outcome=2;
    if(!v.sources){fail(&v,"COMPILER_OUT_OF_MEMORY","admin source capture");goto done;}
    L=lua_newstate(allocate,&v,0);if(!L){fail(&v,"COMPILER_OUT_OF_MEMORY","admin compiler VM");goto done;}
    lua_atpanic(L,ws_fault_lua_panic);*(Invocation **)lua_getextraspace(L)=&v;
    v.deadline=milliseconds()+v.timeout_ms;lua_sethook(L,timeout_hook,LUA_MASKCOUNT,10000);
    lua_pushcfunction(L,admin_compile_operation);lua_pushlightuserdata(L,&v);
    int status=lua_pcall(L,1,1,0);lua_sethook(L,NULL,0,0);
    if(status!=LUA_OK){ws_fault_lua_error(L,v.error,sizeof v.error);goto done;}
    outcome=lua_toboolean(L,-1)?0:1;
    lua_close(L);L=NULL;
    out->diagnostics_json=v.report_json;out->diagnostics_size=v.report_json_size;v.report_json=NULL;
    if(outcome==0){
        Blob *map=v.outputs,*code=map?map->next:NULL;
        if(!map||!code){fail(&v,"ADMIN_OUTPUT_MISSING","compiler returned no code/map");outcome=2;goto done;}
        out->code=code->bytes;out->code_size=code->size;code->bytes=NULL;
        out->source_map=map->bytes;out->source_map_size=map->size;map->bytes=NULL;
    }
done:
    if(L)lua_close(L);
    if(outcome&&error_size)snprintf(error,error_size,"%s",v.error[0]?v.error:"ADMIN_COMPILE_DIAGNOSTICS");
    blobs_free(v.sources);blobs_free(v.outputs);free(v.report_json);
    if(outcome==2)ws_compiler_admin_clear(out);
    return outcome;
}
