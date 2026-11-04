#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include "testing.h"
#include "../loader/loader.h"
#include "../message/codec.h"
#include "../diagnostics/report.h"
#include "../compiler/compiler.h"
#include "lauxlib.h"
#include "lualib.h"
#include "ws_build.h"

#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/utsname.h>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <mach-o/dyld.h>
#endif
#include <time.h>
#include <unistd.h>
#include <dirent.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

enum { CONTROL_LIMIT = 16 * 1024 * 1024, LOG_LIMIT = 1024 * 1024,
       FILE_LIMIT = 4 * 1024 * 1024, MAX_FILES = 1024, MAX_CASES = 10000, MAX_SELECTORS = 128 };
enum { FRAME_PHASE = 1, FRAME_RESULT = 2, FRAME_MAGIC = 0x57535431 };

typedef struct FrameHeader { uint32_t magic, type, size; } FrameHeader;
typedef struct PhaseMessage { uint64_t budget_ms; char phase[24]; } PhaseMessage;
typedef struct Buffer { unsigned char *data; size_t size, capacity; } Buffer;
typedef struct Options {
    const char *config, *filter, *report_dir, *profile, *profile_filter;
    const char *project, *modules[MAX_SELECTORS], *paths[MAX_SELECTORS];
    size_t module_count, path_count;
    uint64_t timeout_ms;
    bool list, benchmark, require_complete, config_explicit, filter_explicit;
} Options;
typedef struct Planning { const Options *options; int control_fd; } Planning;
typedef struct Child {
    int exit_code, signal_number, result_ref;
    bool timeout, protocol_error, log_truncated;
    uint64_t duration_ms;
    Buffer log;
    char phase[24], error[512];
} Child;
typedef struct Invocation {
    lua_State *L;
    int spec_ref;
    const char *phase, *case_name;
    int control_fd;
} Invocation;

static uint64_t monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * 1000 + (uint64_t)ts.tv_nsec / 1000000;
}

static bool reserve(Buffer *b, size_t need) {
    if (need <= b->capacity) return true;
    size_t cap = b->capacity ? b->capacity : 4096;
    while (cap < need) {
        if (cap > SIZE_MAX / 2) return false;
        cap *= 2;
    }
    void *p = realloc(b->data, cap);
    if (!p) return false;
    b->data = p; b->capacity = cap;
    return true;
}

static bool append(Buffer *b, const void *data, size_t count, size_t limit) {
    if (count > limit - b->size || !reserve(b, b->size + count + 1)) return false;
    memcpy(b->data + b->size, data, count);
    b->size += count; b->data[b->size] = 0;
    return true;
}

static bool write_all(int fd, const void *data, size_t n) {
    const unsigned char *p = data;
    while (n) {
        ssize_t done = write(fd, p, n);
        if (done < 0 && errno == EINTR) continue;
        if (done <= 0) return false;
        p += (size_t)done; n -= (size_t)done;
    }
    return true;
}

static bool send_frame(int fd, uint32_t type, const void *bytes, size_t n) {
    if (n > CONTROL_LIMIT) return false;
    FrameHeader h = {FRAME_MAGIC, type, (uint32_t)n};
    return write_all(fd, &h, sizeof h) && write_all(fd, bytes, n);
}

static void child_phase(void *context, const char *phase, uint64_t budget_ms) {
    Invocation *invocation = context;
    PhaseMessage msg = {.budget_ms = budget_ms};
    snprintf(msg.phase, sizeof msg.phase, "%s", phase);
    if (!send_frame(invocation->control_fd, FRAME_PHASE, &msg, sizeof msg)) _exit(2);
}

static void set_string(lua_State *L, int table, const char *key, const char *value) {
    table = lua_absindex(L, table);
    lua_pushstring(L, value); lua_setfield(L, table, key);
}

static void set_integer(lua_State *L, int table, const char *key, uint64_t value) {
    table = lua_absindex(L, table);
    lua_pushinteger(L, (lua_Integer)value); lua_setfield(L, table, key);
}

static const char *string_field(lua_State *L, int table, const char *key, const char *fallback) {
    lua_getfield(L, table, key);
    size_t length = 0;
    const char *value = lua_isnil(L, -1) ? fallback : luaL_checklstring(L, -1, &length);
    if (value && !lua_isnil(L, -1) && strlen(value) != length) luaL_error(L, "INVALID_TEST_CONFIG: %s contains NUL", key);
    lua_pop(L, 1);
    return value;
}

static uint64_t number_field(lua_State *L, int table, const char *key, uint64_t fallback) {
    lua_getfield(L, table, key);
    uint64_t result = fallback;
    if (!lua_isnil(L, -1)) {
        lua_Integer n = luaL_checkinteger(L, -1);
        if (n < 0 || (!n && strcmp(key, "warmup_ms")) || n > 3600000)
            luaL_error(L, "INVALID_TEST_CONFIG: %s is outside its supported range", key);
        result = (uint64_t)n;
    }
    lua_pop(L, 1);
    return result;
}

static bool relative_path(const char *path) {
    if (!path || !*path || *path == '/' || strchr(path, '\\')) return false;
    const char *part = path;
    for (const char *s = path;; ++s) {
        if (*s == '/' || !*s) {
            size_t n = (size_t)(s - part);
            if (!n || (n == 1 && part[0] == '.') || (n == 2 && part[0] == '.' && part[1] == '.')) return false;
            if (!*s) return true;
            part = s + 1;
        }
    }
}

static void path_join(lua_State *L, char out[PATH_MAX], const char *a, const char *b) {
    int n = snprintf(out, PATH_MAX, "%s/%s", a, b);
    if (n < 0 || n >= PATH_MAX) luaL_error(L, "TEST_PATH_TOO_LONG");
}

static void resolve_path(lua_State *L, char out[PATH_MAX], const char *directory, const char *path) {
    char joined[PATH_MAX];
    if (path[0] == '/') snprintf(joined, sizeof joined, "%s", path);
    else path_join(L, joined, directory, path);
    if (!realpath(joined, out)) luaL_error(L, "TEST_PATH: %s: %s", path, strerror(errno));
}

static void directory_of(char path[PATH_MAX]) {
    char *slash = strrchr(path, '/');
    if (slash == path) slash[1] = 0;
    else if (slash) *slash = 0;
}

static int clone_data(lua_State *L, int index) {
    WsPayload payload = {0}; char error[256];
    if (!ws_payload_encode(L, index, 1, CONTROL_LIMIT, &payload, error, sizeof error)) return luaL_error(L, "%s", error);
    ws_payload_decode(L, &payload);
    ws_payload_clear(&payload);
    return lua_gettop(L);
}

typedef struct HashKey { const char *string; size_t length; lua_Integer integer; bool is_string; } HashKey;

static void hash_bytes(uint64_t *hash, const void *bytes, size_t length) {
    const unsigned char *s = bytes;
    for (size_t i = 0; i < length; ++i) { *hash ^= s[i]; *hash *= UINT64_C(1099511628211); }
}

static int hash_key_order(const void *a, const void *b) {
    const HashKey *left = a, *right = b;
    if (left->is_string != right->is_string) return left->is_string ? 1 : -1;
    if (!left->is_string) return left->integer < right->integer ? -1 : left->integer > right->integer;
    size_t n = left->length < right->length ? left->length : right->length;
    int order = memcmp(left->string, right->string, n);
    return order ? order : left->length < right->length ? -1 : left->length > right->length;
}

static void hash_value(lua_State *L, int index, uint64_t *hash, unsigned depth, bool config_root) {
    index = lua_absindex(L, index);
    if (depth > 48) luaL_error(L, "TEST_HASH_DEPTH");
    unsigned char type = (unsigned char)lua_type(L, index); hash_bytes(hash, &type, 1);
    if (lua_type(L, index) == LUA_TTABLE) {
        size_t count = 0;
        lua_pushnil(L); while (lua_next(L, index)) { ++count; lua_pop(L, 1); }
        if (count > 100000) luaL_error(L, "TEST_HASH_NODES");
        HashKey *keys = calloc(count ? count : 1, sizeof *keys);
        if (!keys) luaL_error(L, "OUT_OF_MEMORY");
        size_t used = 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            HashKey key = {.is_string = lua_type(L, -2) == LUA_TSTRING};
            if (key.is_string) key.string = lua_tolstring(L, -2, &key.length);
            else key.integer = lua_tointeger(L, -2);
            if (!(config_root && key.is_string && !strcmp(key.string, "source_root"))) keys[used++] = key;
            lua_pop(L, 1);
        }
        qsort(keys, used, sizeof *keys, hash_key_order);
        uint64_t length = used; hash_bytes(hash, &length, sizeof length);
        for (size_t i = 0; i < used; ++i) {
            if (keys[i].is_string) lua_pushlstring(L, keys[i].string, keys[i].length);
            else lua_pushinteger(L, keys[i].integer);
            hash_value(L, -1, hash, depth + 1, false);
            lua_rawget(L, index); hash_value(L, -1, hash, depth + 1, false); lua_pop(L, 1);
        }
        free(keys);
    } else if (lua_type(L, index) == LUA_TSTRING) {
        size_t n; const char *s = lua_tolstring(L, index, &n); uint64_t length = n;
        hash_bytes(hash, &length, sizeof length); hash_bytes(hash, s, n);
    } else if (lua_type(L, index) == LUA_TNUMBER) {
        bool integer = lua_isinteger(L, index); hash_bytes(hash, &integer, sizeof integer);
        if (integer) { lua_Integer n = lua_tointeger(L, index); hash_bytes(hash, &n, sizeof n); }
        else { lua_Number n = lua_tonumber(L, index); hash_bytes(hash, &n, sizeof n); }
    } else if (lua_type(L, index) == LUA_TBOOLEAN) { bool value = lua_toboolean(L, index); hash_bytes(hash, &value, sizeof value); }
}

static void set_hash(lua_State *L, int table, const char *name, int value, bool config_root) {
    uint64_t hash = UINT64_C(14695981039346656037);
    hash_value(L, value, &hash, 0, config_root);
    char text[32]; snprintf(text, sizeof text, "%016" PRIx64, hash);
    set_string(L, table, name, text);
}

static void load_table(lua_State *L, const char *path, bool manifest) {
    const char *base=strrchr(path,'/');base=base?base+1:path;
    /* Only an explicit legacy test manifest may retain this reserved spelling.
     * Production and ordinary runtime configuration guards remain unchanged. */
    int status=manifest&&!strcmp(base,"ws.test.lua") ? luaL_loadfilex(L,path,"t") : ws_compiler_loadfile(L,path);
    if (status != LUA_OK) lua_error(L);
    lua_call(L, 0, 1);
    luaL_checktype(L, -1, LUA_TTABLE);
    if (lua_getmetatable(L, -1)) luaL_error(L, "INVALID_TEST_CONFIG: plain table required");
}

static size_t dense_array(lua_State *L, int index, const char *name, size_t limit) {
    index = lua_absindex(L, index); luaL_checktype(L, index, LUA_TTABLE);
    size_t length = lua_rawlen(L, index), count = 0;
    if (length > limit) luaL_error(L, "INVALID_TEST_CONFIG: %s exceeds its item limit", name);
    lua_pushnil(L);
    while (lua_next(L, index)) {
        if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 || (uint64_t)lua_tointeger(L, -2) > length)
            luaL_error(L, "INVALID_TEST_CONFIG: %s must be a dense array", name);
        ++count; lua_pop(L, 1);
    }
    if (count != length) luaL_error(L, "INVALID_TEST_CONFIG: %s has holes", name);
    return length;
}

static void add_fixture_files(lua_State *L, int spec, const char *directory) {
    spec = lua_absindex(L, spec);
    lua_newtable(L); int output = lua_gettop(L);
    lua_getfield(L, spec, "files");
    if (!lua_isnil(L, -1)) {
        luaL_checktype(L, -1, LUA_TTABLE);
        size_t count = dense_array(L, -1, "fixture files", MAX_FILES);
        for (size_t i = 1; i <= count; ++i) {
            lua_rawgeti(L, -1, (lua_Integer)i); luaL_checktype(L, -1, LUA_TTABLE);
            const char *from = string_field(L, -1, "from", NULL);
            const char *to = string_field(L, -1, "to", NULL);
            if (!from || !relative_path(to)) luaL_error(L, "INVALID_TEST_CONFIG: fixture from/to required; to must be relative");
            char source[PATH_MAX]; resolve_path(L, source, directory, from);
            FILE *file = fopen(source, "rb");
            if (!file) luaL_error(L, "TEST_FILE: %s", strerror(errno));
            Buffer bytes = {0}; unsigned char chunk[8192]; size_t n; bool ok = true;
            while ((n = fread(chunk, 1, sizeof chunk, file))) {
                if (!append(&bytes, chunk, n, FILE_LIMIT)) { ok = false; break; }
            }
            ok = ok && !ferror(file);
            fclose(file);
            if (!ok) { free(bytes.data); luaL_error(L, "TEST_FILE: fixture exceeds 4MiB or read failed"); }
            lua_newtable(L);
            set_string(L, -1, "to", to);
            lua_pushlstring(L, bytes.data ? (const char *)bytes.data : "", bytes.size);
            lua_setfield(L, -2, "bytes"); free(bytes.data);
            lua_rawseti(L, output, (lua_Integer)i);
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    lua_setfield(L, spec, "_files");
}

typedef struct TestSource { char path[PATH_MAX], owner[256]; } TestSource;
typedef struct Discovery {
    char root[PATH_MAX], output[PATH_MAX], error[1024];
    TestSource files[MAX_FILES];
    char entries[MAX_FILES][PATH_MAX], scopes[MAX_SELECTORS][PATH_MAX];
    bool module_seen[MAX_SELECTORS];
    size_t count, entry_count, scope_count;
} Discovery;
static bool discovery_error(Discovery *d, const char *code, const char *path) {
    snprintf(d->error,sizeof d->error,"%s: %.900s",code,path); return false;
}
static bool discovery_join(Discovery *d, char out[PATH_MAX], const char *base, const char *path) {
    return snprintf(out,PATH_MAX,"%s%s%s",base,*base?"/":"",path)<PATH_MAX || discovery_error(d,"TEST_PATH_TOO_LONG",path);
}
static bool path_prefix(const char *prefix, const char *path) {
    size_t n=strlen(prefix);return !n || (!strncmp(prefix,path,n) && (!path[n] || path[n]=='/'));
}
static bool discovery_selected(const Discovery *d, const Options *o, const char *path, const char *owner) {
    bool module=!o->module_count, scope=!d->scope_count;
    for(size_t i=0;i<o->module_count;i++)if(!strcmp(o->modules[i],owner))module=true;
    for(size_t i=0;i<d->scope_count;i++)if(path_prefix(d->scopes[i],path))scope=true;
    return module&&scope;
}
static bool discover_directory(Discovery *d, const Options *o, const char *relative, unsigned depth) {
    if(depth>64)return discovery_error(d,"TEST_DISCOVERY_LIMIT","directory depth exceeds 64");
    char absolute[PATH_MAX];if(!discovery_join(d,absolute,d->root,relative))return false;
    char metadata[PATH_MAX],metadata_relative[PATH_MAX];struct stat metadata_stat;
    if(!discovery_join(d,metadata,absolute,"package.wd")||!discovery_join(d,metadata_relative,relative,"package.wd"))return false;
    if(!lstat(metadata,&metadata_stat)){
        char owner[256],package_directory[PATH_MAX],error[1024];
        if(ws_loader_project_package(d->root,metadata_relative,owner,sizeof owner,package_directory,sizeof package_directory,error,sizeof error)){
            snprintf(d->error,sizeof d->error,"%s",error);return false;
        }
        for(size_t i=0;i<o->module_count;i++)if(!strcmp(owner,o->modules[i]))d->module_seen[i]=true;
    }else if(errno!=ENOENT)return discovery_error(d,"TEST_DISCOVERY_IO",metadata);
    DIR *dir=opendir(absolute);if(!dir)return discovery_error(d,"TEST_DISCOVERY_IO",absolute);
    bool ok=true;struct dirent *item;
    for(;;){errno=0;item=readdir(dir);if(!item){if(errno)ok=discovery_error(d,"TEST_DISCOVERY_IO",absolute);break;}
        if(item->d_name[0]=='.')continue;
        char next[PATH_MAX],full[PATH_MAX];struct stat st;
        if(!discovery_join(d,next,relative,item->d_name)||!discovery_join(d,full,d->root,next)){ok=false;break;}
        if(lstat(full,&st)){ok=discovery_error(d,"TEST_DISCOVERY_IO",next);break;}
        if(S_ISDIR(st.st_mode)){
            if(item->d_name[0]=='.'||!strcmp(item->d_name,"build")||!strcmp(item->d_name,"vendor")||!strcmp(item->d_name,"node_modules"))continue;
            if(!discover_directory(d,o,next,depth+1)){ok=false;break;}
        } else {
            size_t n=strlen(next);if(n<8||strcmp(next+n-8,".test.ws"))continue;
            if(!S_ISREG(st.st_mode)){ok=discovery_error(d,"TEST_DISCOVERY_SOURCE","test source must be a regular file");break;}
            char owner[256],package_directory[PATH_MAX],error[1024];
            if(ws_loader_project_package(d->root,next,owner,sizeof owner,package_directory,sizeof package_directory,error,sizeof error)){
                snprintf(d->error,sizeof d->error,"%s",error);ok=false;break;
            }
            if(!discovery_selected(d,o,next,owner))continue;
            if(!owner[0]){ok=discovery_error(d,"INVALID_TEST_OWNER",next);break;}
            if(d->count==MAX_FILES){ok=discovery_error(d,"TEST_DISCOVERY_LIMIT","more than 1024 test files");break;}
            snprintf(d->files[d->count].path,PATH_MAX,"%s",next);
            snprintf(d->files[d->count].owner,256,"%s",owner);++d->count;
        }
    }
    closedir(dir);return ok;
}
static int source_order(const void *left, const void *right) {return strcmp(((const TestSource *)left)->path,((const TestSource *)right)->path);}
static void add_build_entry(lua_State *L, Discovery *d, const char *path) {
    if(!relative_path(path))luaL_error(L,"INVALID_TEST_CONFIG: compilation entry must be project-relative");
    for(size_t i=0;i<d->entry_count;i++)if(!strcmp(path,d->entries[i]))return;
    if(d->entry_count==MAX_FILES||strlen(path)>=PATH_MAX)luaL_error(L,"TEST_DISCOVERY_LIMIT: compilation entries");
    snprintf(d->entries[d->entry_count++],PATH_MAX,"%s",path);
}

/* Replace only the front-end planning input; collection/execution/reporting
 * continue through the same immutable specs and watchdog processes below. */
static void prepare_discovery(lua_State *L, const Planning *planning, int config, int runtime_config,
                              bool synthetic, char project[PATH_MAX], char source_root[PATH_MAX]) {
    config=lua_absindex(L,config);runtime_config=lua_absindex(L,runtime_config);
    const Options *o=planning->options;
    Discovery *d=lua_newuserdatauv(L,sizeof *d,0);memset(d,0,sizeof *d);
    if(!realpath(o->project?o->project:".",d->root))luaL_error(L,"TEST_PROJECT: %s",strerror(errno));
    struct stat root;if(stat(d->root,&root)||!S_ISDIR(root.st_mode))luaL_error(L,"TEST_PROJECT: expected directory");
    snprintf(project,PATH_MAX,"%s",d->root);
    for(size_t i=0;i<o->path_count;i++){
        const char *input=o->paths[i];char requested[PATH_MAX],canonical[PATH_MAX];
        if(strlen(input)>=PATH_MAX)luaL_error(L,"TEST_PATH_TOO_LONG");snprintf(requested,sizeof requested,"%s",input);
        size_t size=strlen(requested);if(size>=4&&!strcmp(requested+size-4,"/...")){requested[size-4]=0;if(!requested[0])snprintf(requested,sizeof requested,".");}
        char combined[PATH_MAX];if(requested[0]=='/')snprintf(combined,sizeof combined,"%s",requested);else path_join(L,combined,d->root,requested);
        if(!realpath(combined,canonical)||!path_prefix(d->root,canonical))luaL_error(L,"TEST_PATH: selector must exist inside project");
        const char *relative=canonical+strlen(d->root);if(*relative=='/')++relative;
        snprintf(d->scopes[d->scope_count++],PATH_MAX,"%s",relative);
    }
    PhaseMessage phase={.budget_ms=30000};snprintf(phase.phase,sizeof phase.phase,"build");
    if(!send_frame(planning->control_fd,FRAME_PHASE,&phase,sizeof phase))luaL_error(L,"TEST_CONTROL_IO");
    if(!discover_directory(d,o,"",0))luaL_error(L,"%s",d->error);
    for(size_t i=0;i<o->module_count;i++)if(!d->module_seen[i])luaL_error(L,"TEST_UNKNOWN_MODULE: %s",o->modules[i]);
    qsort(d->files,d->count,sizeof d->files[0],source_order);
    lua_getfield(L,runtime_config,"modules");if(lua_isnil(L,-1)){lua_pop(L,1);lua_newtable(L);lua_pushvalue(L,-1);lua_setfield(L,runtime_config,"modules");}
    luaL_checktype(L,-1,LUA_TTABLE);int modules=lua_gettop(L);
    lua_getfield(L,config,"files");int overrides=lua_gettop(L);size_t override_count=0;
    if(!lua_isnil(L,overrides))override_count=dense_array(L,overrides,"files",MAX_FILES);
    lua_newtable(L);int discovered=lua_gettop(L);
    for(size_t i=0;i<d->count;i++){
        TestSource *file=&d->files[i];int spec=0;
        for(size_t j=1;j<=override_count;j++){
            lua_rawgeti(L,overrides,(lua_Integer)j);luaL_checktype(L,-1,LUA_TTABLE);
            const char *configured=string_field(L,-1,"file",NULL);
            if(configured&&!strcmp(configured,file->path)){if(spec)luaL_error(L,"INVALID_TEST_CONFIG: duplicate discovered file override");spec=clone_data(L,-1);lua_remove(L,spec-1);spec=lua_gettop(L);}
            else lua_pop(L,1);
        }
        if(!spec){lua_newtable(L);spec=lua_gettop(L);}
        set_string(L,spec,"file",file->path);
        set_string(L,spec,"_discovered_owner",file->owner);
        lua_getfield(L,spec,"mode");bool no_mode=lua_isnil(L,-1);lua_pop(L,1);
        if(no_mode)set_string(L,spec,"mode",!strcmp(file->owner,"__ws_test_driver")?"integration":"unit");
        if(synthetic&&strcmp(file->owner,"__ws_test_driver")){
            lua_getfield(L,modules,file->owner);
            if(lua_isnil(L,-1)){lua_pop(L,1);lua_newtable(L);set_string(L,-1,"entry_script",file->path);lua_setfield(L,modules,file->owner);}else lua_pop(L,1);
        }
        add_build_entry(L,d,file->path);
        lua_pushvalue(L,spec);lua_rawseti(L,discovered,(lua_Integer)i+1);lua_pop(L,1);
    }
    lua_pushvalue(L,discovered);lua_setfield(L,config,"files");
    if(d->count){
        /* Fixtures can call/spawn a configured module without requiring its
         * source. Compile those entries too, but never execute their main. */
        if(!synthetic){lua_pushnil(L);while(lua_next(L,modules)){
            luaL_checktype(L,-1,LUA_TTABLE);const char *entry=string_field(L,-1,"entry_script",NULL);
            if(entry)add_build_entry(L,d,entry);lua_pop(L,1);
        }}
        for(size_t i=0;i<d->count;i++){
            lua_rawgeti(L,discovered,(lua_Integer)i+1);lua_getfield(L,-1,"replace");
            if(lua_istable(L,-1)){lua_pushnil(L);while(lua_next(L,-2)){
                luaL_checktype(L,-1,LUA_TTABLE);const char *entry=string_field(L,-1,"entry_script",NULL);
                if(entry)add_build_entry(L,d,entry);lua_pop(L,1);
            }}lua_pop(L,2);
        }
        if(!discovery_join(d,d->output,d->root,".ws-test"))luaL_error(L,"%s",d->error);
        const char *entries[MAX_FILES];for(size_t i=0;i<d->entry_count;i++)entries[i]=d->entries[i];
        char error[4096]="";int status=ws_compiler_build_project(d->root,d->output,entries,d->entry_count,"test",error,sizeof error);
        if(status)luaL_error(L,"TEST_BUILD_FAILED: %s",error);
        char current[PATH_MAX];path_join(L,current,d->output,"current");
        if(!realpath(current,source_root))luaL_error(L,"TEST_BUILD_OUTPUT: %s",strerror(errno));
    }else snprintf(source_root,PATH_MAX,"%s",d->root);
    lua_pop(L,4); /* discovered, overrides, modules, Discovery userdata */
}

static int prepare_plan(lua_State *L) {
    const Planning *planning=lua_touserdata(L,1);
    const Options *options=planning->options;
    char manifest[PATH_MAX], directory[PATH_MAX], runtime_path[PATH_MAX], source_root[PATH_MAX];
    char project[PATH_MAX];if(!realpath(options->project?options->project:".",project))return luaL_error(L,"TEST_PROJECT: %s",strerror(errno));
    char default_manifest[PATH_MAX];path_join(L,default_manifest,project,"ws.tests.ws");
    if(!options->config&&access(default_manifest,F_OK)!=0)path_join(L,default_manifest,project,"ws.test.lua");
    const char *manifest_path=options->config?options->config:default_manifest;
    bool has_config=options->config_explicit||access(manifest_path,F_OK)==0;
    if(has_config){
        if(!realpath(manifest_path,manifest))return luaL_error(L,"TEST_CONFIG: %s",strerror(errno));
        snprintf(directory,sizeof directory,"%s",manifest);directory_of(directory);
        load_table(L,manifest,true);
    }else{
        snprintf(manifest,sizeof manifest,"%s",project);snprintf(directory,sizeof directory,"%s",project);
        lua_newtable(L);
    }
    int config = lua_gettop(L);
    lua_getfield(L, config, "seed");
    lua_Integer seed = lua_isnil(L, -1) ? 1 : luaL_checkinteger(L, -1);
    if (seed < 0 || seed > INT32_MAX) return luaL_error(L, "INVALID_TEST_CONFIG: seed must be 0..2147483647");
    lua_pop(L, 1);
    const char *runtime = string_field(L, config, "runtime", NULL);
    if (!runtime && has_config) {
        char ws_runtime_path[PATH_MAX];int n=snprintf(ws_runtime_path,sizeof ws_runtime_path,"%s/runtime.ws",directory);
        if(n>0&&(size_t)n<sizeof ws_runtime_path&&access(ws_runtime_path,F_OK)==0)runtime="runtime.ws";
        else {path_join(L,ws_runtime_path,directory,"runtime.lua");if(access(ws_runtime_path,F_OK)==0)runtime="runtime.lua";}
    }
    bool synthetic=runtime==NULL;
    if(runtime){resolve_path(L,runtime_path,directory,runtime);load_table(L,runtime_path,false);}
    else {snprintf(runtime_path,sizeof runtime_path,"%s",project);lua_newtable(L);}
    int runtime_config = lua_gettop(L);
    char runtime_directory[PATH_MAX]; snprintf(runtime_directory, sizeof runtime_directory, "%s", runtime_path); directory_of(runtime_directory);
    lua_getfield(L,config,"files");bool explicit_files=!lua_isnil(L,-1);lua_pop(L,1);
    bool discovery=options->project||options->module_count||options->path_count||!explicit_files;
    if(discovery)prepare_discovery(L,planning,config,runtime_config,synthetic,project,source_root);
    else{
        if(synthetic)return luaL_error(L,"INVALID_TEST_CONFIG: explicit files require runtime configuration");
        lua_getfield(L, config, "source_root");
        if (!lua_isnil(L, -1)) resolve_path(L, source_root, directory, luaL_checkstring(L, -1));
        else resolve_path(L, source_root, runtime_directory, string_field(L, runtime_config, "source_root", "."));
        lua_pop(L, 1);
    }
    set_string(L, runtime_config, "source_root", source_root);
    lua_getfield(L, runtime_config, "modules"); luaL_checktype(L, -1, LUA_TTABLE); int modules = lua_gettop(L);
    lua_getfield(L,config,"files");size_t planned_count=dense_array(L,-1,"files",MAX_FILES);lua_pop(L,1);
    if(!planned_count){
        /* There is no executable generation to capture. In particular, never
         * treat the source project (and its hidden build cache) as Lua output. */
        lua_newtable(L);int empty=lua_gettop(L);
        set_string(L,empty,"manifest",manifest);set_integer(L,empty,"random_seed",(uint64_t)seed);
        lua_newtable(L);lua_setfield(L,empty,"specs");return 1;
    }
    char loader_error[1024];
    WsLoader *loader = ws_loader_create(source_root, "__ws_test_plan", loader_error, sizeof loader_error);
    if (!loader) return luaL_error(L, "%s", loader_error);
    /* Store the owner immediately: no Lua-owned callback retains the loader. */
    lua_newtable(L); int plan = lua_gettop(L);
    set_string(L, plan, "manifest", manifest);
    set_integer(L, plan, "random_seed", (uint64_t)seed);
    lua_newtable(L); int output = lua_gettop(L);
    lua_getfield(L, config, "files"); luaL_checktype(L, -1, LUA_TTABLE); int files = lua_gettop(L);
    size_t count = dense_array(L, files, "files", MAX_FILES);
    if (count > MAX_FILES) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_CONFIG: too many test files"); }
    for (size_t i = 1; i <= count; ++i) {
        lua_rawgeti(L, files, (lua_Integer)i); luaL_checktype(L, -1, LUA_TTABLE);
        int original = lua_gettop(L);
        clone_data(L, original); int spec = lua_gettop(L);
        const char *file = string_field(L, spec, "file", NULL);
        const char *mode = string_field(L, spec, "mode", "unit");
        if (!relative_path(file) || (strcmp(mode, "unit") && strcmp(mode, "integration"))) {
            ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_CONFIG: file/mode");
        }
        for (size_t j = 1; j < i; ++j) {
            lua_rawgeti(L, output, (lua_Integer)j);
            bool duplicate = !strcmp(string_field(L, -1, "file", ""), file);
            lua_pop(L, 1);
            if (duplicate) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_CONFIG: duplicate test file"); }
        }
        const char *captured_owner = ws_loader_source_owner(loader, file);
        if (!captured_owner) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_OWNER: %s", file); }
        const char *identity=ws_loader_display_relative(loader,file);
        size_t identity_length=identity?strlen(identity):0;
        if(identity_length>=3&&!strcmp(identity+identity_length-3,".ws")&&
           (identity_length<8||strcmp(identity+identity_length-8,".test.ws"))){
            ws_loader_destroy(loader);
            return luaL_error(L,"INVALID_TEST_SOURCE_NAME: WS suite entries must use *.test.ws");
        }
        const char *discovered_owner=string_field(L,spec,"_discovered_owner",NULL);
        if(discovered_owner&&strcmp(discovered_owner,captured_owner)){ws_loader_destroy(loader);return luaL_error(L,"SOURCE_CHANGED: package owner changed during test compilation");}
        char owner[96]; snprintf(owner, sizeof owner, "%s", captured_owner);
        if (!strcmp(mode, "integration") && strcmp(owner, "__ws_test_driver")) {
            ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_OWNER: integration requires __ws_test_driver");
        }
        lua_getfield(L, modules, owner);
        bool defined = lua_istable(L, -1);
        lua_pop(L, 1);
        if (!strcmp(mode, "unit") && !defined) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_OWNER: undefined module %s", owner); }
        if (!strcmp(mode, "integration") && defined) { ws_loader_destroy(loader); return luaL_error(L, "TEST_DRIVER_CONFLICT"); }
        set_string(L, spec, "mode", mode);
        set_string(L, spec, "_owner", owner);
        char fingerprint[32]; snprintf(fingerprint, sizeof fingerprint, "%016" PRIx64, ws_loader_fingerprint(loader));
        set_string(L, spec, "_fingerprint", fingerprint);
        set_string(L, spec, "_directory", directory);
        set_string(L, spec, "_config_path", runtime_path);
        set_integer(L, spec, "_seed", (uint64_t)seed);
        clone_data(L, runtime_config); int per_runtime = lua_gettop(L);
        lua_getfield(L, spec, "start");
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
        (void)dense_array(L, -1, "start", MAX_FILES); lua_setfield(L, per_runtime, "start");
        lua_getfield(L, per_runtime, "modules"); int per_modules = lua_gettop(L);
        lua_getfield(L, spec, "replace");
        if (!lua_isnil(L, -1)) {
            luaL_checktype(L, -1, LUA_TTABLE); int replacements = lua_gettop(L);
            lua_pushnil(L);
            while (lua_next(L, replacements)) {
                const char *name = luaL_checkstring(L, -2);
                if (!strcmp(mode, "unit") && !strcmp(name, owner)) { ws_loader_destroy(loader); return luaL_error(L, "TEST_HOST_CONFLICT: replacement of unit owner"); }
                luaL_checktype(L, -1, LUA_TTABLE);
                lua_getfield(L, per_modules, name);
                if (!lua_istable(L, -1)) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_CONFIG: unknown replacement %s", name); }
                int definition = lua_gettop(L);
                const char *entry = string_field(L, -2, "entry_script", NULL);
                if (!relative_path(entry)) { ws_loader_destroy(loader); return luaL_error(L, "INVALID_TEST_CONFIG: replacement entry_script"); }
                const char *replacement_owner = ws_loader_source_owner(loader, entry);
                if (!replacement_owner || strcmp(replacement_owner, name)) { ws_loader_destroy(loader); return luaL_error(L, "IMPORT_NOT_ALLOWED: replacement owner"); }
                set_string(L, definition, "entry_script", entry);
                lua_pop(L, 2);
            }
        }
        lua_pop(L, 2); /* replace, per_modules */
        set_hash(L, spec, "_config_fingerprint", per_runtime, true);
        lua_setfield(L, spec, "_runtime");
        lua_getfield(L, config, "defaults");
        if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
        luaL_checktype(L, -1, LUA_TTABLE);
        clone_data(L, -1); lua_remove(L, -2);
        int defaults = lua_gettop(L);
        const char *names[] = {"collect_timeout_ms", "boot_timeout_ms", "timeout_ms", "cleanup_timeout_ms"};
        const uint64_t values[] = {5000, 5000, 5000, 1000};
        for (size_t j = 0; j < 4; ++j) set_integer(L, defaults, names[j], number_field(L, defaults, names[j], values[j]));
        lua_setfield(L, spec, "defaults");
        add_fixture_files(L, spec, directory);
        lua_getfield(L, spec, "_files"); set_hash(L, spec, "_dataset_fingerprint", -1, false); lua_pop(L, 1);
        lua_pushvalue(L, spec); lua_rawseti(L, output, (lua_Integer)i);
        lua_pop(L, 2);
    }
    ws_loader_destroy(loader);
    lua_pushvalue(L, output); lua_setfield(L, plan, "specs");
    lua_pushvalue(L, plan);
    return 1;
}

static int decode_payload(lua_State *L) {
    const WsPayload *payload = lua_touserdata(L, 1);
    return ws_payload_decode(L, payload);
}

static int invoke_runtime(lua_State *L) {
    Invocation *invocation = lua_touserdata(L, 1);
    lua_rawgeti(L, LUA_REGISTRYINDEX, invocation->spec_ref);
    WsTestHooks hooks = {.phase = child_phase, .context = invocation};
    return ws_runtime_test_execute(L, lua_gettop(L), invocation->phase, invocation->case_name, &hooks);
}

static void send_result(lua_State *L, int fd, bool infrastructure) {
    WsPayload payload = {0}; char error[256];
    if (!ws_payload_encode(L, -1, 1, CONTROL_LIMIT, &payload, error, sizeof error)) {
        fprintf(stderr, "%s\n", error); _exit(2);
    }
    bool ok = send_frame(fd, FRAME_RESULT, payload.data, payload.size);
    ws_payload_clear(&payload);
    fflush(NULL);
    _exit(ok ? (infrastructure ? 2 : 0) : 2);
}

static void error_result(lua_State *L, const char *status, const char *error) {
    lua_newtable(L); set_string(L, -1, "status", status); set_string(L, -1, "error", error);
}

static bool make_directories(const char *path) {
    if (strlen(path) >= PATH_MAX) return false;
    char copy[PATH_MAX]; snprintf(copy, sizeof copy, "%s", path);
    for (char *p = copy + 1; *p; ++p) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(copy, 0700) && errno != EEXIST) return false;
            struct stat st;
            if (lstat(copy, &st) || !S_ISDIR(st.st_mode)) return false;
            *p = '/';
        }
    }
    if (mkdir(copy, 0700) && errno != EEXIST) return false;
    struct stat st;
    return !lstat(copy, &st) && S_ISDIR(st.st_mode);
}

static int prepare_case_files(lua_State *L) {
    int spec = 1;
    const char *directory = string_field(L, spec, "_case_directory", NULL);
    if (!directory || chdir(directory)) return luaL_error(L, "TEST_DIRECTORY: %s", strerror(errno));
    lua_getfield(L, spec, "_files");
    if (lua_istable(L, -1)) for (size_t i = 1; i <= lua_rawlen(L, -1); ++i) {
        lua_rawgeti(L, -1, (lua_Integer)i);
        const char *to = string_field(L, -1, "to", NULL);
        if (!relative_path(to)) return luaL_error(L, "TEST_FILE_PATH");
        lua_getfield(L, -1, "bytes"); size_t n; const char *bytes = luaL_checklstring(L, -1, &n);
        char target[PATH_MAX]; path_join(L, target, directory, to);
        char parent[PATH_MAX]; snprintf(parent, sizeof parent, "%s", target); directory_of(parent);
        if (!make_directories(parent)) return luaL_error(L, "TEST_FILE_DIRECTORY: %s", strerror(errno));
        int fd = open(target, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
        if (fd < 0) return luaL_error(L, "TEST_FILE_CREATE: %s", strerror(errno));
        bool ok = write_all(fd, bytes, n); int saved = errno;
        if (close(fd)) ok = false;
        if (!ok) return luaL_error(L, "TEST_FILE_WRITE: %s", strerror(saved));
        lua_pop(L, 2);
    }
    return 0;
}

static void remove_tree(const char *path) {
    DIR *directory = opendir(path);
    if (!directory) { (void)unlink(path); return; }
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        char child[PATH_MAX];
        int n = snprintf(child, sizeof child, "%s/%s", path, entry->d_name);
        if (n < 0 || n >= (int)sizeof child) continue;
        struct stat st;
        if (!lstat(child, &st) && S_ISDIR(st.st_mode)) remove_tree(child);
        else (void)unlink(child);
    }
    closedir(directory); (void)rmdir(path);
}

static bool nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

static int phase_order(const char *phase) {
    if (!strcmp(phase, "boot") || !strcmp(phase,"build")) return 1;
    if (!strcmp(phase, "body") || !strcmp(phase, "execute")) return 2;
    if (!strcmp(phase, "cleanup")) return 3;
    return 0;
}

static bool consume_control(lua_State *L, Buffer *buffer, Child *result,
                            uint64_t *deadline, uint64_t overall, int *phase) {
    while (buffer->size >= sizeof(FrameHeader)) {
        FrameHeader header; memcpy(&header, buffer->data, sizeof header);
        if (header.magic != FRAME_MAGIC || header.size > CONTROL_LIMIT) return false;
        size_t length = sizeof header + header.size;
        if (buffer->size < length) break;
        const unsigned char *data = buffer->data + sizeof header;
        if (header.type == FRAME_PHASE) {
            if (header.size != sizeof(PhaseMessage)) return false;
            PhaseMessage message; memcpy(&message, data, sizeof message);
            if (!memchr(message.phase, 0, sizeof message.phase) || !message.budget_ms || message.budget_ms > 3600000) return false;
            int next = phase_order(message.phase);
            if (!next || next < *phase) return false;
            if (next > *phase) {
                *phase = next;
                uint64_t proposed = monotonic_ms() + message.budget_ms;
                *deadline = proposed < overall ? proposed : overall;
                snprintf(result->phase, sizeof result->phase, "%s", message.phase);
            }
        } else if (header.type == FRAME_RESULT) {
            if (result->result_ref != LUA_NOREF) return false;
            WsPayload payload = {.data = (unsigned char *)data, .size = header.size, .capacity = header.size, .count = 1};
            lua_pushcfunction(L, decode_payload); lua_pushlightuserdata(L, &payload);
            if (lua_pcall(L, 1, 1, 0) != LUA_OK) { lua_pop(L, 1); return false; }
            if (!lua_istable(L, -1)) { lua_pop(L, 1); return false; }
            result->result_ref = luaL_ref(L, LUA_REGISTRYINDEX);
        } else return false;
        memmove(buffer->data, buffer->data + length, buffer->size - length);
        buffer->size -= length;
    }
    return true;
}

static Child run_child(lua_State *L, int spec_ref, const char *phase, const char *case_name,
                       const Options *planning_options, uint64_t initial_ms, uint64_t overall_ms) {
    Child result = {.exit_code = -1, .result_ref = LUA_NOREF};
    snprintf(result.phase, sizeof result.phase, "%s", phase);
    int control[2], output[2];
    if (pipe(control)) { snprintf(result.error, sizeof result.error, "pipe: %s", strerror(errno)); return result; }
    if (pipe(output)) { close(control[0]); close(control[1]); snprintf(result.error, sizeof result.error, "pipe: %s", strerror(errno)); return result; }
    fflush(NULL);
    uint64_t started = monotonic_ms();
    pid_t pid = fork();
    if (pid < 0) {
        close(control[0]); close(control[1]); close(output[0]); close(output[1]);
        snprintf(result.error, sizeof result.error, "fork: %s", strerror(errno)); return result;
    }
    if (!pid) {
        (void)setpgid(0, 0);
        close(control[0]); close(output[0]);
        if (dup2(output[1], STDOUT_FILENO) < 0 || dup2(output[1], STDERR_FILENO) < 0) _exit(2);
        close(output[1]);
        (void)fcntl(control[1], F_SETFD, FD_CLOEXEC);
        if (planning_options) {
            lua_State *planning = luaL_newstate();
            if (!planning) _exit(2);
            luaL_openlibs(planning);
            Planning request={.options=planning_options,.control_fd=control[1]};
            lua_pushcfunction(planning, prepare_plan); lua_pushlightuserdata(planning,&request);
            if (lua_pcall(planning, 1, 1, 0) != LUA_OK) {
                const char *error = lua_tostring(planning, -1);
                error_result(planning, "ERROR", error ? error : "planning error");
                send_result(planning, control[1], true);
            }
            send_result(planning, control[1], false);
        }
        lua_rawgeti(L, LUA_REGISTRYINDEX, spec_ref);
        lua_pushcfunction(L, prepare_case_files); lua_pushvalue(L, -2);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
            const char *error = lua_tostring(L, -1);
            error_result(L, "ERROR", error ? error : "fixture file error"); send_result(L, control[1], true);
        }
        lua_pop(L, 1);
        Invocation invocation = {.L = L, .spec_ref = spec_ref, .phase = phase, .case_name = case_name, .control_fd = control[1]};
        lua_pushcfunction(L, invoke_runtime); lua_pushlightuserdata(L, &invocation);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
            const char *error = lua_tostring(L, -1);
            error_result(L, "ERROR", error ? error : "test runtime error");
        }
        send_result(L, control[1], false);
    }
    (void)setpgid(pid, pid);
    close(control[1]); close(output[1]);
    (void)nonblocking(control[0]); (void)nonblocking(output[0]);
    Buffer messages = {0}; bool control_open = true, output_open = true, exited = false, killed = false;
    int status = 0, current_phase = 0;
    uint64_t deadline = started + initial_ms, overall = started + overall_ms, exited_at = 0;
    while (!exited || control_open || output_open) {
        uint64_t now = monotonic_ms();
        if (!exited && (now >= deadline || now >= overall || result.protocol_error)) {
            result.timeout = !result.protocol_error;
            (void)kill(-pid, SIGKILL); (void)kill(pid, SIGKILL); killed = true;
        }
        struct pollfd fds[2] = {{.fd = control_open ? control[0] : -1, .events = POLLIN}, {.fd = output_open ? output[0] : -1, .events = POLLIN}};
        (void)poll(fds, 2, 20);
        for (int i = 0; i < 2; ++i) {
            if (fds[i].fd < 0) continue;
            unsigned char chunk[8192];
            for (unsigned reads = 0; reads < 32; ++reads) {
                ssize_t n = read(fds[i].fd, chunk, sizeof chunk);
                if (n < 0 && errno == EINTR) continue;
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
                if (n <= 0) {
                    if (!i) control_open = false; else output_open = false;
                    break;
                }
                if (!i) {
                    if (!append(&messages, chunk, (size_t)n, CONTROL_LIMIT + sizeof(FrameHeader)) ||
                        !consume_control(L, &messages, &result, &deadline, overall, &current_phase)) result.protocol_error = true;
                } else {
                    size_t keep = (size_t)n;
                    if (keep > LOG_LIMIT - result.log.size) { keep = LOG_LIMIT - result.log.size; result.log_truncated = true; }
                    if (keep && !append(&result.log, chunk, keep, LOG_LIMIT)) result.protocol_error = true;
                }
                if (result.protocol_error) break;
            }
        }
        if (!exited) {
            pid_t waited = waitpid(pid, &status, WNOHANG);
            if (waited == pid) { exited = true; exited_at = monotonic_ms(); (void)kill(-pid, SIGKILL); }
            else if (waited < 0 && errno != EINTR) { exited = true; result.protocol_error = true; exited_at = monotonic_ms(); }
        }
        if (exited && monotonic_ms() - exited_at > 200) break;
        if (killed && !exited) {
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
            exited = true; exited_at = monotonic_ms();
        }
    }
    close(control[0]); close(output[0]);
    if (messages.size) result.protocol_error = true;
    free(messages.data);
    result.duration_ms = monotonic_ms() - started;
    if (WIFEXITED(status)) result.exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) result.signal_number = WTERMSIG(status);
    return result;
}

static void destroy_child(lua_State *L, Child *child) {
    if (child->result_ref != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, child->result_ref);
    free(child->log.data);
}

static bool parse_positive(const char *text, uint64_t *number) {
    char *end; errno = 0;
    unsigned long long n = strtoull(text, &end, 10);
    if (errno || !*text || *text == '-' || *end || !n || n > 3600000) return false;
    *number = n; return true;
}

static void usage(bool benchmark) {
    fprintf(stdout, "Usage: ws %s [--project DIR] [--module NAME] [--path DIR_OR_FILE]\n"
                    "          [--config FILE] [--list] [--filter GLOB] [--timeout-ms N]\n"
                    "          [--report-dir DIR] [--profile runtime|lua-samples|calls]\n"
                    "          [--profile-filter GLOB] [--require-complete-profile]\n"
                    "Reports are disabled unless --report-dir is specified.\n", benchmark ? "bench" : "test");
}

static bool parse_options(int argc, char **argv, bool benchmark, Options *options) {
    *options = (Options){.filter = "*", .benchmark = benchmark};
    for (int i = 0; i < argc; ++i) {
        const char *a = argv[i];
        if (!strcmp(a, "--help") || !strcmp(a, "-h")) { usage(benchmark); return false; }
        if (!strcmp(a, "--list")) { options->list = true; continue; }
        if (!strcmp(a, "--require-complete-profile")) { options->require_complete = true; continue; }
        if (i + 1 >= argc) { fprintf(stderr, "missing value for %s\n", a); return false; }
        const char *value = argv[++i];
        if (!strcmp(a, "--config")) {options->config = value;options->config_explicit=true;}
        else if (!strcmp(a,"--project")) options->project=value;
        else if (!strcmp(a,"--module")) {
            if(!*value||strlen(value)>80||strspn(value,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=strlen(value)||options->module_count==MAX_SELECTORS){fputs("invalid --module selector\n",stderr);return false;}
            options->modules[options->module_count++]=value;
        }
        else if (!strcmp(a,"--path")) {
            if(!*value||options->path_count==MAX_SELECTORS){fputs("invalid --path selector\n",stderr);return false;}
            options->paths[options->path_count++]=value;
        }
        else if (!strcmp(a, "--filter")) {options->filter = value;options->filter_explicit=true;}
        else if (!strcmp(a, "--report-dir")) options->report_dir = value;
        else if (!strcmp(a, "--profile")) options->profile = value;
        else if (!strcmp(a, "--profile-filter")) options->profile_filter = value;
        else if (!strcmp(a, "--timeout-ms")) {
            if (!parse_positive(value, &options->timeout_ms)) { fputs("invalid --timeout-ms\n", stderr); return false; }
        } else { fprintf(stderr, "unknown option: %s\n", a); return false; }
    }
    if (options->profile && strcmp(options->profile, "runtime") && strcmp(options->profile, "lua-samples") && strcmp(options->profile, "calls")) {
        fputs("invalid --profile\n", stderr); return false;
    }
    if ((options->profile_filter || options->require_complete) && !options->profile) { fputs("profile options require --profile\n", stderr); return false; }
    return true;
}

static bool add_child_result(lua_State *L, int results, Child *child, const char *id, const Options *options) {
    results = lua_absindex(L, results);
    if (child->result_ref != LUA_NOREF) lua_rawgeti(L, LUA_REGISTRYINDEX, child->result_ref);
    else lua_newtable(L);
    int item = lua_gettop(L);
    lua_getfield(L, item, "error"); bool has_error = lua_isstring(L, -1); lua_pop(L, 1);
    if (!has_error) {
        lua_getfield(L, item, "errors");
        if (lua_istable(L, -1)) {
            lua_rawgeti(L, -1, 1);
            if (lua_istable(L, -1)) {
                lua_getfield(L, -1, "message");
                if (lua_isstring(L, -1)) { lua_pushvalue(L, -1); lua_setfield(L, item, "error"); }
                lua_pop(L, 1);
            } else if (lua_isstring(L, -1)) { lua_pushvalue(L, -1); lua_setfield(L, item, "error"); }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    const char *status = string_field(L, item, "status", "ERROR");
    if (child->timeout) { status = "TIMEOUT"; set_string(L, item, "error", "test subprocess exceeded its hard deadline"); }
    else if (child->protocol_error) { status = "ERROR"; set_string(L, item, "error", "TEST_PROTOCOL: malformed or incomplete result stream"); }
    else if (child->signal_number) { status = "CRASH"; char error[96]; snprintf(error, sizeof error, "test subprocess terminated by signal %d", child->signal_number); set_string(L, item, "error", error); }
    else if (child->result_ref == LUA_NOREF) { status = "ERROR"; set_string(L, item, "error", *child->error ? child->error : "test subprocess exited without a complete result"); }
    else if (child->exit_code != 0 && (!strcmp(status, "PASS") || !strcmp(status, "SKIP") || !strcmp(status, "MEASURED"))) { status = "ERROR"; set_string(L, item, "error", "test subprocess exited abnormally after reporting success"); }
    set_string(L, item, "status", status);
    set_string(L, item, "id", id);
    set_string(L, item, "phase", child->phase);
    set_integer(L, item, "duration_ms", child->duration_ms);
    lua_pushlstring(L, child->log.data ? (const char *)child->log.data : "", child->log.size); lua_setfield(L, item, "log");
    lua_pushboolean(L, child->log_truncated); lua_setfield(L, item, "log_truncated");
    lua_pushvalue(L, item); lua_rawseti(L, results, (lua_Integer)lua_rawlen(L, results) + 1);
    printf("%-9s %s (%" PRIu64 " ms)\n", status, id, child->duration_ms);
    if (child->log.size) fwrite(child->log.data, 1, child->log.size, stdout);
    if (child->log_truncated) fputs("\n[log truncated]\n", stdout);
    lua_getfield(L, item, "benchmark");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "ns_per_op");
        if (lua_isnumber(L, -1)) printf("  %.3f ns/op", (double)lua_tonumber(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, -1, "ops_per_second");
        if (lua_isnumber(L, -1)) printf("  %.3f ops/s\n", (double)lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    lua_getfield(L, item, "profile");
    if (lua_istable(L, -1)) {
        const char *integrity = string_field(L, -1, "status", "UNKNOWN");
        printf("  profile %s: %s\n", options->profile ? options->profile : "runtime", integrity);
        set_string(L, item, "profile_integrity", integrity);
    }
    lua_pop(L, 1);
    if (strcmp(status, "PASS") && strcmp(status, "SKIP") && strcmp(status, "MEASURED")) {
        const char *error = string_field(L, item, "error", "");
        if (*error) fprintf(stderr, "  %s\n", error);
        lua_getfield(L, item, "errors");
        if (lua_istable(L, -1)) for (size_t i = 2; i <= lua_rawlen(L, -1); ++i) {
            lua_rawgeti(L, -1, (lua_Integer)i);
            if (lua_istable(L, -1)) {
                const char *phase = string_field(L, -1, "phase", "unknown");
                const char *message = string_field(L, -1, "message", "");
                fprintf(stderr, "  [%s] %s\n", phase, message);
            } else if (lua_isstring(L, -1)) fprintf(stderr, "  %s\n", lua_tostring(L, -1));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    bool ok = true;
    if (options->report_dir) {
        size_t number = lua_rawlen(L, results);
        char destination[PATH_MAX], artifact[96];
        int n = snprintf(destination, sizeof destination, "%s/cases/case-%zu", options->report_dir, number);
        lua_newtable(L); int summary = lua_gettop(L);
        set_integer(L, summary, "schema_version", 1);
        lua_newtable(L); lua_pushvalue(L, item); lua_rawseti(L, -2, 1); lua_setfield(L, summary, "results");
        ok = n >= 0 && n < (int)sizeof destination && ws_report_write(L, summary, destination);
        lua_pop(L, 1);
        snprintf(artifact, sizeof artifact, "cases/case-%zu/index.html", number);
        set_string(L, item, "artifact", artifact);
    }
    /* Full artifacts were streamed above. Keep the run-level aggregation
       bounded even when thousands of cases emit large logs/profiles. */
    const char *heavy[] = {"profile", "errors", "leaks", NULL};
    for (const char **field = heavy; *field; ++field) { lua_pushnil(L); lua_setfield(L, item, *field); }
    size_t preview = options->report_dir ? (child->log.size < 8192 ? child->log.size : 8192) : 0;
    lua_pushlstring(L, child->log.data ? (const char *)child->log.data : "", preview);
    lua_setfield(L, item, "log");
    lua_pushboolean(L, child->log_truncated || child->log.size > 8192); lua_setfield(L, item, "log_truncated");
    lua_getfield(L, item, "benchmark");
    if (lua_istable(L, -1)) {
        const char *arrays[] = {"batch_samples", "latencies_ns", "warmup", NULL};
        for (const char **field = arrays; *field; ++field) { lua_pushnil(L); lua_setfield(L, -2, *field); }
    }
    lua_pop(L, 2);
    return ok;
}

static bool status_success(lua_State *L, int table) {
    const char *status = string_field(L, table, "status", "ERROR");
    return !strcmp(status, "PASS") || !strcmp(status, "SKIP") || !strcmp(status, "MEASURED");
}

static bool environment_file_fingerprint(const char *path,char result[32]) {
    snprintf(result,32,"unavailable");
    if(!path||!*path)return false;
    int fd=open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    struct stat before,after,named;
    bool valid=!fstat(fd,&before)&&S_ISREG(before.st_mode);
    uint64_t hash=UINT64_C(14695981039346656037);unsigned char bytes[8192];
    while(valid){
        ssize_t count=read(fd,bytes,sizeof bytes);
        if(count>0)hash_bytes(&hash,bytes,(size_t)count);
        else if(!count)break;
        else if(errno!=EINTR)valid=false;
    }
    valid=valid&&!fstat(fd,&after)&&!stat(path,&named)&&before.st_dev==after.st_dev&&before.st_ino==after.st_ino&&
        before.st_size==after.st_size&&before.st_dev==named.st_dev&&before.st_ino==named.st_ino&&before.st_size==named.st_size;
#if defined(__APPLE__)
    valid=valid&&before.st_mtimespec.tv_sec==after.st_mtimespec.tv_sec&&before.st_mtimespec.tv_nsec==after.st_mtimespec.tv_nsec&&
        before.st_ctimespec.tv_sec==after.st_ctimespec.tv_sec&&before.st_ctimespec.tv_nsec==after.st_ctimespec.tv_nsec&&
        before.st_mtimespec.tv_sec==named.st_mtimespec.tv_sec&&before.st_mtimespec.tv_nsec==named.st_mtimespec.tv_nsec;
#else
    valid=valid&&before.st_mtim.tv_sec==after.st_mtim.tv_sec&&before.st_mtim.tv_nsec==after.st_mtim.tv_nsec&&
        before.st_ctim.tv_sec==after.st_ctim.tv_sec&&before.st_ctim.tv_nsec==after.st_ctim.tv_nsec&&
        before.st_mtim.tv_sec==named.st_mtim.tv_sec&&before.st_mtim.tv_nsec==named.st_mtim.tv_nsec;
#endif
    close(fd);
    if(valid)snprintf(result,32,"%016" PRIx64,hash);
    return valid;
}

static void add_environment(lua_State *L, int summary, const Options *options) {
    summary = lua_absindex(L, summary);
    lua_newtable(L); int environment = lua_gettop(L);
    set_integer(L, environment, "schema_version", 1);
    set_string(L, environment, "ws_version", WS_RUNTIME_VERSION);
    set_string(L, environment, "lua_base", WS_LUA_BASE);
    set_string(L, environment, "vm_build_id", WS_VM_BUILD_ID);
    set_string(L, environment, "vm_abi", WS_VM_ABI);
    set_string(L, environment, "host_abi", WS_HOST_ABI);
    set_string(L, environment, "compiler_abi", WS_COMPILER_ABI);
    set_string(L, environment, "compiler", WS_COMPILER);
    set_string(L, environment, "cflags", WS_CFLAGS);
    set_string(L, environment, "cppflags", WS_CPPFLAGS);
    set_string(L, environment, "ldflags", WS_LDFLAGS);
    char executable[PATH_MAX] = "";
#if defined(__APPLE__)
    uint32_t executable_size = sizeof executable;
    if (_NSGetExecutablePath(executable, &executable_size)) executable[0] = 0;
#elif defined(__linux__)
    ssize_t executable_size = readlink("/proc/self/exe", executable, sizeof executable - 1);
    if (executable_size > 0 && (size_t)executable_size < sizeof executable - 1) executable[executable_size] = 0;
    else executable[0] = 0;
#endif
    char canonical[PATH_MAX]="",provider[PATH_MAX]="",fingerprint[32];
    if(executable[0]&&!realpath(executable,canonical))canonical[0]=0;
    (void)environment_file_fingerprint(canonical,fingerprint);
    set_string(L,environment,"ws_binary_fingerprint",fingerprint);
    if(canonical[0]){
        char *slash=strrchr(canonical,'/');
        if(slash){
            *slash=0;
#if defined(__APPLE__)
            const char *filename="libwsio.dylib";
#else
            const char *filename="libwsio.so";
#endif
            int length=snprintf(provider,sizeof provider,"%s/../lib/%s",canonical,filename);
            if(length<0||(size_t)length>=sizeof provider)provider[0]=0;
        }
    }
    /* Disk identity only: the parent runner must not initialize/dlopen a
     * provider merely to collect benchmark metadata. */
    (void)environment_file_fingerprint(provider,fingerprint);
    set_string(L,environment,"wsio_binary_fingerprint",fingerprint);
    struct utsname system;
    if (!uname(&system)) {
        set_string(L, environment, "os", system.sysname);
        set_string(L, environment, "os_release", system.release);
        set_string(L, environment, "arch", system.machine);
    }
    char cpu[256] = "unavailable";
#if defined(__APPLE__)
    size_t length = sizeof cpu;
    if (sysctlbyname("machdep.cpu.brand_string", cpu, &length, NULL, 0)) {
        length = sizeof cpu;
        if (sysctlbyname("hw.model", cpu, &length, NULL, 0)) snprintf(cpu, sizeof cpu, "unavailable");
    }
    cpu[sizeof cpu - 1] = 0;
#elif defined(__linux__)
    FILE *info = fopen("/proc/cpuinfo", "r");
    if (info) {
        char line[512];
        while (fgets(line, sizeof line, info)) if (!strncmp(line, "model name", 10) || !strncmp(line, "Hardware", 8)) {
            char *value = strchr(line, ':');
            if (value) { ++value; while (*value == ' ' || *value == '\t') ++value; value[strcspn(value, "\r\n")] = 0; snprintf(cpu, sizeof cpu, "%.255s", value); }
            break;
        }
        fclose(info);
    }
#endif
    set_string(L, environment, "cpu_model", cpu);
    set_integer(L, environment, "worker_count", 1);
    set_string(L, environment, "profile", options->profile ? options->profile : "off");
    set_string(L, environment, "gc_policy", "normal/application-controlled");
    set_string(L, environment, "log_policy", "application-controlled");
    set_string(L, environment, "load_generator", "shared-worker");
    lua_setfield(L, summary, "environment");
}

static void tag_case_result(lua_State *L, Child *child, int spec, int metadata) {
    if (child->result_ref == LUA_NOREF) return;
    spec = lua_absindex(L, spec); metadata = lua_absindex(L, metadata);
    lua_rawgeti(L, LUA_REGISTRYINDEX, child->result_ref); int result = lua_gettop(L);
    lua_newtable(L); int scenario = lua_gettop(L);
    const char *fields[][2] = {{"file", "file"}, {"mode", "mode"}, {"_config_fingerprint", "config_fingerprint"},
                               {"_dataset_fingerprint", "dataset_fingerprint"}, {"_seed", "random_seed"}};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        lua_getfield(L, spec, fields[i][0]); lua_setfield(L, scenario, fields[i][1]);
    }
    const char *bench_fields[] = {"kind", "warmup_ms", "measure_ms", "concurrency", NULL};
    for (const char **field = bench_fields; *field; ++field) {
        lua_getfield(L, metadata, *field); lua_setfield(L, scenario, *field);
    }
    lua_setfield(L, result, "scenario");
    lua_getfield(L, spec, "_fingerprint"); lua_setfield(L, result, "source_fingerprint");
    lua_pop(L, 1);
}

static int new_spec_instance(lua_State *L, int spec, const Options *options, char directory[PATH_MAX]) {
    clone_data(L, spec); int child_spec = lua_gettop(L);
    char temp[] = "/tmp/ws-test-XXXXXX";
    if (!mkdtemp(temp)) { lua_pop(L, 1); return LUA_NOREF; }
    if (!realpath(temp, directory)) { remove_tree(temp); lua_pop(L, 1); return LUA_NOREF; }
    set_string(L, child_spec, "_case_directory", directory);
    if (options->profile) set_string(L, child_spec, "_profile", options->profile);
    if (options->profile_filter) set_string(L, child_spec, "_profile_filter", options->profile_filter);
    lua_pushboolean(L, options->require_complete); lua_setfield(L, child_spec, "_require_complete_profile");
    if (options->report_dir) set_string(L, child_spec, "_report_directory", options->report_dir);
    if (options->timeout_ms) {
        lua_getfield(L, child_spec, "defaults"); set_integer(L, -1, "timeout_ms", options->timeout_ms); lua_pop(L, 1);
    }
    return luaL_ref(L, LUA_REGISTRYINDEX);
}

int ws_testing_main(int argc, char **argv, int benchmark) {
    Options options;
    if (!parse_options(argc, argv, benchmark != 0, &options)) {
        for (int i = 0; i < argc; ++i) if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) return 0;
        return 2;
    }
    lua_State *L = luaL_newstate();
    if (!L) { fputs("OUT_OF_MEMORY\n", stderr); return 2; }
    lua_newtable(L); int summary = lua_gettop(L);
    set_integer(L, summary, "schema_version", 1);
    set_string(L, summary, "command", options.benchmark ? "bench" : "test");
    add_environment(L, summary, &options);
    lua_newtable(L); int results = lua_gettop(L);
    uint64_t started = monotonic_ms();
    /* Trusted config still has its original five-second planning deadline.
     * Discovery announces the separate bounded build phase before compiling. */
    Child planning = run_child(L, LUA_NOREF, "planning", NULL, &options, 5000, 35000);
    if (planning.timeout || planning.protocol_error || planning.exit_code != 0 || planning.result_ref == LUA_NOREF) {
        (void)add_child_result(L, results, &planning, "<planning>", &options);
        lua_pushvalue(L, results); lua_setfield(L, summary, "results");
        if (options.report_dir) (void)ws_report_write(L, summary, options.report_dir);
        destroy_child(L, &planning); lua_close(L); return 2;
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, planning.result_ref); int plan = lua_gettop(L);
    lua_getfield(L, summary, "environment");
    lua_getfield(L, plan, "random_seed"); lua_setfield(L, -2, "random_seed"); lua_pop(L, 1);
    lua_getfield(L, plan, "specs"); int specs = lua_gettop(L);
    size_t selected = 0, passed = 0, failed = 0, skipped = 0;
    bool infrastructure = false, limit_reached = false, incomplete_profile = false;
    for (size_t i = 1; i <= lua_rawlen(L, specs) && !limit_reached; ++i) {
        lua_rawgeti(L, specs, (lua_Integer)i); int spec = lua_gettop(L);
        const char *file = string_field(L, spec, "file", "unknown");
        lua_getfield(L, spec, "defaults"); int defaults = lua_gettop(L);
        uint64_t collect_ms = number_field(L, defaults, "collect_timeout_ms", 5000);
        uint64_t boot_ms = number_field(L, defaults, "boot_timeout_ms", 5000);
        uint64_t execute_ms = options.timeout_ms ? options.timeout_ms : number_field(L, defaults, "timeout_ms", 5000);
        uint64_t cleanup_ms = number_field(L, defaults, "cleanup_timeout_ms", 1000);
        lua_pop(L, 1);
        char temporary[PATH_MAX]; int instance = new_spec_instance(L, spec, &options, temporary);
        if (instance == LUA_NOREF) { infrastructure = true; break; }
        Child collected = run_child(L, instance, "collect", NULL, NULL, collect_ms, collect_ms);
        luaL_unref(L, LUA_REGISTRYINDEX, instance); remove_tree(temporary);
        if (collected.timeout || collected.protocol_error || collected.exit_code != 0 || collected.result_ref == LUA_NOREF) {
            char id[PATH_MAX + 32]; snprintf(id, sizeof id, "%s::<collect>", file);
            if (!add_child_result(L, results, &collected, id, &options)) infrastructure = true;
            ++failed;
            destroy_child(L, &collected); lua_pop(L, 1); continue;
        }
        lua_rawgeti(L, LUA_REGISTRYINDEX, collected.result_ref); int catalog = lua_gettop(L);
        lua_getfield(L, catalog, "status");
        bool collect_error = lua_isstring(L, -1) && strcmp(lua_tostring(L, -1), "PASS"); lua_pop(L, 1);
        if (collect_error) {
            char id[PATH_MAX + 32]; snprintf(id, sizeof id, "%s::<collect>", file);
            if (!add_child_result(L, results, &collected, id, &options)) infrastructure = true;
            ++failed;
        } else {
            lua_getfield(L, catalog, options.benchmark ? "benchmarks" : "cases"); int cases = lua_gettop(L);
            size_t count = lua_istable(L, cases) ? lua_rawlen(L, cases) : 0;
            if (count > MAX_CASES) { infrastructure = true; count = 0; }
            for (size_t j = 1; j <= count; ++j) {
                lua_rawgeti(L, cases, (lua_Integer)j); int metadata = lua_gettop(L);
                const char *name = string_field(L, metadata, "name", NULL);
                if (!name) { infrastructure = true; lua_pop(L, 1); continue; }
                char id[PATH_MAX + 512];
                snprintf(id, sizeof id, "%s::%s%s", file, options.benchmark ? "bench::" : "", name);
                if (fnmatch(options.filter, id, 0)) { lua_pop(L, 1); continue; }
                ++selected;
                if (selected > MAX_CASES) { infrastructure = limit_reached = true; lua_pop(L, 1); break; }
                if (options.list) { puts(id); lua_pop(L, 1); continue; }
                uint64_t case_ms = number_field(L, metadata, "timeout_ms", execute_ms);
                if (options.timeout_ms) case_ms = options.timeout_ms;
                uint64_t repetitions = options.benchmark ? number_field(L, metadata, "repeats", 5) : 1;
                for (uint64_t repetition = 1; repetition <= repetitions; ++repetition) {
                    if (lua_rawlen(L, results) >= MAX_CASES) { infrastructure = limit_reached = true; fputs("TEST_LIMIT: at most 10000 executions per invocation\n", stderr); break; }
                    int child_spec = new_spec_instance(L, spec, &options, temporary);
                    if (child_spec == LUA_NOREF) { infrastructure = true; break; }
                    uint64_t body_ms = case_ms;
                    if (options.benchmark && !options.timeout_ms) {
                        uint64_t warmup = number_field(L, metadata, "warmup_ms", 1000);
                        uint64_t measure = number_field(L, metadata, "measure_ms", 3000);
                        body_ms = warmup + measure + 5000;
                    }
                    lua_rawgeti(L, LUA_REGISTRYINDEX, child_spec);
                    set_integer(L, -1, "_repetition", repetition);
                    set_integer(L, -1, "_timeout_ms", body_ms);
                    lua_pop(L, 1);
                    Child run = run_child(L, child_spec, options.benchmark ? "bench" : "case", name, NULL,
                                          boot_ms, boot_ms + body_ms + cleanup_ms + 1000);
                    tag_case_result(L, &run, spec, metadata);
                    char repetition_id[PATH_MAX + 576];
                    if (options.benchmark) snprintf(repetition_id, sizeof repetition_id, "%s [repeat=%" PRIu64 "]", id, repetition);
                    else snprintf(repetition_id, sizeof repetition_id, "%s", id);
                    if (!add_child_result(L, results, &run, repetition_id, &options)) infrastructure = true;
                    lua_rawgeti(L, results, (lua_Integer)lua_rawlen(L, results));
                    const char *status = string_field(L, -1, "status", "ERROR");
                    if (!strcmp(status, "SKIP")) ++skipped;
                    else if (status_success(L, -1)) ++passed;
                    else ++failed;
                    if (run.exit_code == 2 || *run.error) infrastructure = true;
                    lua_getfield(L, -1, "profile_error");
                    if (!lua_isnil(L, -1)) infrastructure = true;
                    lua_pop(L, 1);
                    if (options.require_complete) {
                        lua_getfield(L, -1, "profile_integrity");
                        if (!lua_isstring(L, -1) || strcmp(lua_tostring(L, -1), "COMPLETE")) incomplete_profile = true;
                        lua_pop(L, 1);
                    }
                    lua_pop(L, 1);
                    destroy_child(L, &run); luaL_unref(L, LUA_REGISTRYINDEX, child_spec); remove_tree(temporary);
                }
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1); destroy_child(L, &collected); lua_pop(L, 1);
    }
    set_integer(L, summary, "duration_ms", monotonic_ms() - started);
    set_integer(L, summary, "selected", selected); set_integer(L, summary, "passed", passed);
    set_integer(L, summary, "failed", failed); set_integer(L, summary, "skipped", skipped);
    lua_pushvalue(L, results); lua_setfield(L, summary, "results");
    int exit_code = infrastructure ? 2 : failed ? 1 : !selected&&options.filter_explicit ? 2 : incomplete_profile ? 3 : 0;
    if (!selected && !failed) {
        if(options.filter_explicit)fputs("NO_TESTS: filter selected no cases\n",stderr);
        else puts("[no tests]");
    }
    if (!options.list) printf("ws %s: %zu passed, %zu failed, %zu skipped\n", options.benchmark ? "bench" : "test", passed, failed, skipped);
    if (options.report_dir && !ws_report_write(L, summary, options.report_dir)) { fputs("REPORT_IO: could not write report\n", stderr); exit_code = 2; }
    else if (options.report_dir) printf("Report: %s/index.html\n", options.report_dir);
    destroy_child(L, &planning); lua_close(L);
    return exit_code;
}
