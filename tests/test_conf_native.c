#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include "conf/conf.h"
#include "shared/shared.h"
#include "lauxlib.h"
#include "lualib.h"

#include <assert.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct Scope { bool allowed; } Scope;
typedef struct Allocator { bool enabled; unsigned remaining; } Allocator;

static int guard(void *context) { return ((Scope *)context)->allowed; }
static int nothing(lua_State *L) { (void)L; return 0; }
static int module_self(lua_State *L) { lua_pushliteral(L, "config"); return 1; }

static void *failing_allocator(void *context, void *pointer, size_t old_size, size_t size) {
    (void)old_size;
    Allocator *allocator = context;
    if (!size) { free(pointer); return NULL; }
    if (allocator->enabled) {
        if (!allocator->remaining) return NULL;
        --allocator->remaining;
    }
    return realloc(pointer, size);
}

static void run(lua_State *L, const char *source) {
    if (luaL_dostring(L, source) != LUA_OK) {
        const char *error = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string error";
        fprintf(stderr, "native conf test failed: %s\nsource: %s\n", error, source);
        abort();
    }
    lua_settop(L, 0);
}

static unsigned fd_count(void) {
    unsigned count = 0;
    for (int fd = 0; fd < 512; ++fd)
        if (fcntl(fd, F_GETFD) >= 0) ++count;
    return count;
}

static lua_State *new_state(WsSharedRegistry *registry, const char *directory,
                            Scope *scope, Allocator *allocator) {
    lua_State *L = allocator ? lua_newstate(failing_allocator, allocator, 1234) : luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    ws_shared_push_api(L, registry, "config", 1);
    int shared = lua_gettop(L);
    lua_pushvalue(L, shared); lua_setglobal(L, "shared");
    lua_newtable(L);
    int module = lua_gettop(L);
    lua_pushcfunction(L, nothing); lua_setfield(L, module, "sleep");
    lua_pushcfunction(L, nothing); lua_setfield(L, module, "spawn_child");
    lua_pushcfunction(L, module_self); lua_setfield(L, module, "self");
    lua_newtable(L);
    int log = lua_gettop(L);
    lua_pushcfunction(L, nothing); lua_setfield(L, log, "warn");
    ws_conf_push_api(L, directory, guard, scope, shared, module, log);
    lua_setglobal(L, "conf");
    lua_settop(L, 0);
    return L;
}

static void path_join(char *path, size_t capacity, const char *directory, const char *name) {
    int length = snprintf(path, capacity, "%s/%s", directory, name);
    assert(length > 0 && (size_t)length < capacity);
}

static void write_config(const char *directory, unsigned port) {
    char path[512];
    path_join(path, sizeof path, directory, "app.conf");
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fprintf(file, "[CONF]\nPort=%u\nMessage=", port) > 0);
    for (unsigned i = 0; i < 512; ++i) assert(fputc('a', file) == 'a');
    assert(fputc('\n', file) == '\n');
    assert(!fclose(file));
}

/* Privileged C tests can inspect the embedded factory's upvalues; business
 * VMs do not expose debug or these private native helpers. */
static void expose_private_helpers(lua_State *L) {
    lua_getglobal(L, "conf");
    lua_getfield(L, -1, "parse");
    int function = lua_gettop(L);
    bool found = false;
    for (int i = 1;; ++i) {
        const char *name = lua_getupvalue(L, function, i);
        if (!name) break;
        if (!strcmp(name, "native")) { found = true; break; }
        lua_pop(L, 1);
    }
    assert(found && lua_istable(L, -1));
    lua_getfield(L, -1, "apply"); lua_setglobal(L, "private_apply");
    lua_getfield(L, -1, "yaml"); lua_setglobal(L, "private_yaml");
    lua_settop(L, 0);
}

static void test_object_transaction(WsSharedRegistry *registry, const char *directory) {
    Scope scope = {true};
    lua_State *L = new_state(registry, directory, &scope, NULL);
    expose_private_helpers(L);
    run(L,
        "local root={old=1,removed='keep'}; local section={old=2}\n"
        "local patches={{root,'new',7,false},{section,'added',8,false},\n"
        " {root,'old',13,false},{section,'old',14,false},{root,'removed',nil,false}}\n"
        "local ok,err=pcall(private_apply,patches,function() error('reject transaction') end)\n"
        "assert(not ok and tostring(err):find('reject transaction',1,true))\n"
        "assert(root.old==1 and section.old==2 and root.new==nil and section.added==nil and root.removed=='keep')\n"
        "assert(collectgarbage('isrunning'))\n"
        "collectgarbage('stop')\n"
        "assert(private_apply(patches,function() return 99 end)==99)\n"
        "assert(not collectgarbage('isrunning')); collectgarbage('restart')\n"
        "assert(root.old==13 and section.old==14 and root.new==7 and section.added==8 and root.removed==nil)\n");
    lua_close(L);
}

static void test_transaction_allocation_failures(WsSharedRegistry *registry, const char *directory) {
    for (unsigned allowance = 0; allowance < 40; ++allowance) {
        Scope scope = {true};
        Allocator allocator = {false, 0};
        lua_State *L = new_state(registry, directory, &scope, &allocator);
        expose_private_helpers(L);
        run(L,
            "root={old=1,removed='keep'}; section={old=2}; commits=0; patches={}\n"
            "for i=1,80 do\n"
            " patches[#patches+1]={i%2==0 and root or section,'added'..i,i,false}\n"
            "end\n"
            "patches[#patches+1]={root,'old',13,false}\n"
            "patches[#patches+1]={section,'old',14,false}\n"
            "patches[#patches+1]={root,'removed',nil,false}\n"
            "function commit() commits=commits+1; return 99 end\n");
        assert(luaL_loadstring(L, "return private_apply(patches,commit)") == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int result = lua_pcall(L, 0, 1, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM || result == LUA_ERRRUN);
        lua_settop(L, 0);
        if (result == LUA_OK) run(L,
            "assert(commits==1 and root.old==13 and section.old==14 and root.removed==nil)\n"
            "for i=1,80 do assert((i%2==0 and root or section)['added'..i]==i) end\n");
        else run(L,
            "assert(commits==0 and root.old==1 and section.old==2 and root.removed=='keep')\n"
            "for i=1,80 do assert((i%2==0 and root or section)['added'..i]==nil) end\n");
        run(L, "assert(collectgarbage('isrunning'))");
        lua_close(L);
    }
}

static void test_yaml_allocation_failures(WsSharedRegistry *registry, const char *directory) {
    for (unsigned allowance = 0; allowance < 180; ++allowance) {
        Scope scope = {true};
        Allocator allocator = {false, 0};
        lua_State *L = new_state(registry, directory, &scope, &allocator);
        expose_private_helpers(L);
        assert(luaL_loadstring(L,
            "return private_yaml('a: {b: [1, 2, 3]}\\nbase: &base {host: localhost}\\ncopy: *base\\nmessage: |\\n  hello\\n  world\\n')") == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int result = lua_pcall(L, 0, 1, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM);
        lua_settop(L, 0);
        run(L, "assert(private_yaml('value: 13').kind=='map')");
        lua_close(L);
    }
}

static void test_load_allocation_failures(WsSharedRegistry *registry, const char *directory) {
    char path[512];
    path_join(path, sizeof path, directory, "objects.ini");
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fputs("Port=43\nnested.value=13\nadded=7\n[DB]\nport=80\nname=hello\n", file) >= 0);
    assert(!fclose(file));
    Scope baseline_scope = {true};
    lua_State *baseline = new_state(registry, directory, &baseline_scope, NULL);
    run(baseline,
        "local obj={Port=42,nested={keep=5},keep=99}; local db={port=3,keep=true}\n"
        "local ok,err=conf.load('objects.ini',obj,'DB',db); assert(ok,tostring(err))\n");
    lua_close(baseline);
    unsigned successes = 0, failures = 0;
    for (unsigned allowance = 0; allowance < 1024; ++allowance) {
        Scope scope = {true};
        Allocator allocator = {false, 0};
        lua_State *L = new_state(registry, directory, &scope, &allocator);
        run(L, "obj={Port=42,nested={keep=5},keep=99}; nested=obj.nested; db={port=3,keep=true}");
        unsigned before = fd_count();
        assert(luaL_loadstring(L, "return conf.load('objects.ini',obj,'DB',db)") == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int result = lua_pcall(L, 0, LUA_MULTRET, 0);
        allocator.enabled = false;
        assert(result == LUA_OK || result == LUA_ERRMEM || result == LUA_ERRRUN);
        bool loaded = result == LUA_OK && lua_toboolean(L, 1);
        lua_settop(L, 0);
        if (loaded) {
            ++successes;
            run(L,
                "assert(obj.Port==43 and obj.nested==nested and nested.value==13 and nested.keep==5)\n"
                "assert(obj.keep==99 and obj.added==7 and db.port==80 and db.name=='hello' and db.keep)\n");
        } else {
            ++failures;
            run(L,
                "assert(obj.Port==42 and obj.nested==nested and nested.value==nil and nested.keep==5)\n"
                "assert(obj.keep==99 and obj.added==nil and db.port==3 and db.name==nil and db.keep)\n");
        }
        run(L, "assert(collectgarbage('isrunning'))");
        assert(fd_count() == before);
        lua_close(L);
    }
    assert(successes && failures);
    assert(!unlink(path));
}

static void test_guards_and_file_boundaries(WsSharedRegistry *registry, const char *directory) {
    Scope scope = {true};
    lua_State *L = new_state(registry, directory, &scope, NULL);
    unsigned before = fd_count();
    scope.allowed = false;
    run(L,
        "local ok,err=pcall(conf.open,'app.conf')\n"
        "assert(not ok and tostring(err):find('PREPARE_EFFECT_FORBIDDEN',1,true),tostring(err))\n");
    scope.allowed = true;
    run(L,
        "local value,err=conf.open('missing.conf')\n"
        "assert(value==nil and tostring(err):find('CONF_IO',1,true),tostring(err))\n"
        "value,err=conf.open('.')\n"
        "assert(value==nil and tostring(err):find('CONF_IO',1,true),tostring(err))\n"
        "value,err=conf.open('app.conf',{max_bytes=16})\n"
        "assert(value==nil and tostring(err):find('CONF_LIMIT',1,true),tostring(err))\n"
        "local co=coroutine.create(function()\n"
        " return conf.parse('[CONF]\\nValue=1\\n',{validate=function() coroutine.yield('FORBIDDEN') end})\n"
        "end)\n"
        "local ok, parsed, message=coroutine.resume(co)\n"
        "assert(ok and parsed==nil and tostring(message):find('CONF_VALIDATE',1,true),tostring(message))\n"
        "assert(coroutine.status(co)=='dead')\n");
    char fifo[512];
    path_join(fifo, sizeof fifo, directory, "fifo.conf");
    assert(!mkfifo(fifo, 0600));
    run(L,
        "local value,err=conf.open('fifo.conf')\n"
        "assert(value==nil and tostring(err):find('CONF_IO',1,true),tostring(err))\n");
    assert(!unlink(fifo));
    assert(fd_count() == before);
    lua_close(L);
}

static void test_reload_and_shared_atomicity(WsSharedRegistry *registry, const char *directory) {
    Scope scope = {true};
    lua_State *L = new_state(registry, directory, &scope, NULL);
    unsigned before = fd_count();
    run(L,
        "cfg=assert(conf.open('app.conf',{max_bytes=4096,types={Port='integer'}}))\n"
        "assert(cfg:get('Port')==42)\n"
        "assert(cfg:publish('config_values')==1)\n"
        "reader=shared.open('config_values'); old=reader:snapshot()\n"
        "assert(old:get('Port')==42)\n");
    write_config(directory, 43);
    run(L,
        "local changed,version=cfg:reload()\n"
        "assert(changed==true and version==2,tostring(version))\n"
        "assert(cfg:get('Port')==43 and reader:get('Port')==43)\n"
        "assert(old:get('Port')==42)\n"
        "old:close();old=nil\n"
        "changed,version=cfg:reload()\n"
        "assert(changed==false and version==2)\n");
    char path[512];
    path_join(path, sizeof path, directory, "app.conf");
    assert(!unlink(path));
    run(L,
        "local changed,err=cfg:reload()\n"
        "assert(changed==nil and tostring(err):find('CONF_IO',1,true))\n"
        "assert(cfg:get('Port')==43 and reader:get('Port')==43)\n");
    write_config(directory, 43);
    run(L,
        "local changed,version=cfg:reload()\n"
        "assert(changed==false and version==2)\n"
        "assert(cfg:close())\n"
        "assert(reader:get('Port')==43)\n");
    assert(fd_count() == before);
    lua_close(L);
}

static void test_allocation_failures(WsSharedRegistry *registry, const char *directory) {
    for (unsigned allowance = 0; allowance < 64; ++allowance) {
        Scope scope = {true};
        Allocator allocator = {false, 0};
        lua_State *L = new_state(registry, directory, &scope, &allocator);
        run(L,
            "cfg=assert(conf.open('app.conf',{max_bytes=4096,types={Port='integer'}}))\n"
            "assert(cfg:publish('config_values'))\n");
        unsigned before = fd_count();
        assert(luaL_loadstring(L,
            "local changed,version=cfg:reload(true)\n"
            "return changed,version,cfg:get('Message')") == LUA_OK);
        allocator.enabled = true;
        allocator.remaining = allowance;
        int status = lua_pcall(L, 0, LUA_MULTRET, 0);
        allocator.enabled = false;
        assert(status == LUA_OK || status == LUA_ERRMEM);
        lua_settop(L, 0);
        assert(fd_count() == before);
        /* Both native scratch allocation and result string creation can OOM.
         * The handle must still accept a later operation and release all fds. */
        run(L,
            "local changed,version=cfg:reload(true)\n"
            "assert(changed==true,tostring(version))\n"
            "assert(cfg:get('Port')==43 and #cfg:get('Message')==512)\n"
            "local copy=cfg:values();copy.Port=-1;assert(cfg:get('Port')==43)\n"
            "assert(cfg:close())\n");
        lua_gc(L, LUA_GCCOLLECT);
        assert(fd_count() == before);
        lua_close(L);
        WsSharedStats stats;
        assert(ws_shared_stats(registry, "config_values", &stats));
        assert(stats.leases == 0 && stats.live_versions == 1);
        assert(stats.allocated_bytes == stats.current_bytes);
    }
}

static lua_State *registered_state(WsSharedRegistry *shared, WsConfRegistry *registry,
                                   const char *directory, Scope *scope, Allocator *allocator) {
    lua_State *L=new_state(shared,directory,scope,allocator);
    lua_getglobal(L,"shared");
    int first=lua_gettop(L);
    lua_newtable(L); lua_newtable(L);
    ws_conf_push_registered_api(L,directory,guard,scope,registry,first,first+1,first+2);
    lua_setglobal(L,"conf"); lua_settop(L,0);
    return L;
}

static void section_file(const char *directory, const char *name, const char *text) {
    char path[512]; path_join(path,sizeof path,directory,name);
    FILE *file=fopen(path,"wb"); assert(file);
    assert(fwrite(text,1,strlen(text),file)==strlen(text)); assert(!fclose(file));
}

static void test_process_sections(WsSharedRegistry *shared, const char *directory) {
    WsConfRegistry *registry=ws_conf_registry_create(); assert(registry);
    Scope publisher_scope={true},reader_scope={true};
    lua_State *publisher=registered_state(shared,registry,directory,&publisher_scope,NULL);
    lua_State *reader=registered_state(shared,registry,directory,&reader_scope,NULL);
    section_file(directory,"sections-a.ini","[CONF]\nvalue=1\n[net]\nport=1001\nlabel=13\n");
    section_file(directory,"sections-b.ini","[NET]\nport=2002\n");
    run(publisher,"first=assert(conf.open('sections-a.ini'));assert(first:status().source_version==1)");
    run(reader,"local o={port=0,label='default'};local ok,e,v=conf.load_section('nEt',o)\n"
               "assert(ok,tostring(e));assert(o.port==1001 and o.label=='13' and v==1)\n"
               "local absent={keep=42};ok,e=conf.load_section('missing',absent)\n"
               "assert(not ok and e:find('CONF_SECTION_NOT_FOUND',1,true) and absent.keep==42)");
    run(reader,"second=assert(conf.open('sections-b.ini'));assert(second:status().global_version==2)\n"
               "local o={port=0,label='default'};assert(conf.load_section('NET',o));assert(o.port==2002 and o.label=='default')\n"
               "local changed=second:reload();assert(changed==false and second:status().global_version==2)");
    run(publisher,"duplicate=assert(conf.open('sections-b.ini'));assert(duplicate:status().source_version==2)");
    run(reader,"local changed,e=second:reload();assert(changed==nil and e:find('CONF_SOURCE_STALE',1,true))");
    section_file(directory,"sections-b.ini","[CONF]\nvalue=2\n");
    run(publisher,"assert(duplicate:reload());duplicate:close();first:close()");
    lua_close(publisher);
    run(reader,"local o={port=0,label='default'};assert(conf.load_section('NET',o));assert(o.port==1001 and o.label=='13')");
    section_file(directory,"sections.yaml","CONF: {}\nNET:\n  clear: null\n  enabled: true\n  values: []\n  label: '13'\n");
    run(reader,"local f=assert(conf.open('sections.yaml'));f:close()\n"
               "local o={clear='default',enabled=false,values={1,2},label='default'}\n"
               "assert(conf.load_section('net',o));assert(o.clear==nil and o.enabled and #o.values==0 and o.label=='13')");
    reader_scope.allowed=false;
    run(reader,"local ok,e=pcall(conf.load_section,'NET',{});assert(not ok and e:find('PREPARE_EFFECT_FORBIDDEN',1,true))");
    reader_scope.allowed=true;
    lua_close(reader); ws_conf_registry_destroy(registry);
    const char *names[]={"sections-a.ini","sections-b.ini","sections.yaml"};
    for (size_t i=0;i<sizeof names/sizeof names[0];++i) {
        char path[512]; path_join(path,sizeof path,directory,names[i]); assert(!unlink(path));
    }
}

static void test_process_section_allocation_failures(WsSharedRegistry *shared, const char *directory) {
    section_file(directory,"section-oom.ini","[CONF]\nvalue=13\n[NET]\nport=1001\n");
    for (unsigned allowance=0;allowance<128;++allowance) {
        WsConfRegistry *registry=ws_conf_registry_create(); assert(registry);
        Scope scope={true}; Allocator allocator={false,0};
        lua_State *publisher=registered_state(shared,registry,directory,&scope,NULL);
        lua_State *reader=registered_state(shared,registry,directory,&scope,&allocator);
        run(publisher,"assert(conf.open('section-oom.ini'))");
        run(reader,"target={port=80,keep='default'}");
        assert(luaL_loadstring(reader,"return conf.load_section('NET',target)")==LUA_OK);
        allocator.enabled=true; allocator.remaining=allowance;
        int status=lua_pcall(reader,0,LUA_MULTRET,0);
        allocator.enabled=false;
        assert(status==LUA_OK || status==LUA_ERRMEM);
        lua_settop(reader,0);
        run(reader,"assert(target.keep=='default' and (target.port==80 or target.port==1001))\n"
                   "assert(conf.load_section('NET',target));assert(target.port==1001)");
        lua_close(reader); lua_close(publisher); ws_conf_registry_destroy(registry);
    }
    char path[512]; path_join(path,sizeof path,directory,"section-oom.ini"); assert(!unlink(path));
}

static unsigned transaction_count_hooks;
static void transaction_count_hook(lua_State *L, lua_Debug *event) {
    (void)L;
    if (event->event==LUA_HOOKCOUNT) ++transaction_count_hooks;
}

static void test_transaction_hook_countdown(WsSharedRegistry *shared, const char *directory) {
    Scope scope={true};
    lua_State *L=new_state(shared,directory,&scope,NULL);
    expose_private_helpers(L);
    run(L,"local empty={};function short_transactions() for i=1,10000 do private_apply(empty) end end");
    transaction_count_hooks=0;
    lua_getglobal(L,"short_transactions");
    lua_sethook(L,transaction_count_hook,LUA_MASKCOUNT,1000);
    assert(lua_pcall(L,0,0,0)==LUA_OK);
    assert(lua_gethook(L)==transaction_count_hook && lua_gethookmask(L)==LUA_MASKCOUNT && lua_gethookcount(L)==1000);
    lua_sethook(L,NULL,0,0);
    /* Each iteration is far shorter than 1000 Lua instructions. Reinstalling
     * the base count after every apply would keep this hook from ever firing. */
    assert(transaction_count_hooks>=10);
    lua_close(L);
}

static void test_transaction_hook_atomicity(WsSharedRegistry *shared, const char *directory) {
    WsConfRegistry *registry=ws_conf_registry_create(); assert(registry);
    Scope scope={true};
    lua_State *L=registered_state(shared,registry,directory,&scope,NULL);
    section_file(directory,"section-hook.ini","[CONF]\nPort=1\n");
    run(L,"target={Port=0};local ok,e,f=conf.load('section-hook.ini',target);assert(ok,e);cfg=f\n"
          "assert(cfg:publish('config_values'));reader=shared.open('config_values')");
    section_file(directory,"section-hook.ini","[CONF]\nPort=2\n");
    run(L,"local fired=false\n"
          "debug.sethook(function() if reader:get('Port')==2 then fired=true;debug.sethook();error('CUT_AFTER_SHARED_CAS',0) end end,'',1)\n"
          "local invoked,changed,problem=pcall(cfg.reload,cfg,true);debug.sethook()\n"
          "assert(fired);assert(not invoked or changed==nil,tostring(problem))\n"
          "local cached={Port=0};assert(conf.load_section('CONF',cached))\n"
          "assert(target.Port==2 and cfg:get('Port')==2 and reader:get('Port')==2 and cached.Port==2)\n"
          "assert(cfg:status().source_version==2 and cfg:status().global_version==2)");
    lua_close(L); ws_conf_registry_destroy(registry);
    char path[512]; path_join(path,sizeof path,directory,"section-hook.ini"); assert(!unlink(path));
}

static void test_registered_reload_allocation_failures(WsSharedRegistry *shared, const char *directory) {
    unsigned successes=0,failures=0;
    for (unsigned allowance=0;allowance<2048;++allowance) {
        WsConfRegistry *registry=ws_conf_registry_create(); assert(registry);
        Scope scope={true}; Allocator allocator={false,0};
        lua_State *L=registered_state(shared,registry,directory,&scope,&allocator);
        section_file(directory,"registered-oom.ini","[CONF]\nPort=1\nMessage=old\n[NET]\nport=1001\n");
        run(L,"target={Port=0,Message='default',Nested={keep=true}}\n"
              "local ok,e,f=conf.load('registered-oom.ini',target);assert(ok,e);cfg=f\n"
              "assert(cfg:publish('config_values'));reader=shared.open('config_values')");
        section_file(directory,"registered-oom.ini","[CONF]\nPort=2\nMessage=new\n[NET]\nport=2002\n");
        /* Retain abandoned userdata until close so permanent OOM exercises
         * the native VM-close ledger, independently of ordinary __gc. */
        lua_gc(L,LUA_GCSTOP);
        assert(luaL_loadstring(L,"return cfg:reload(true)")==LUA_OK);
        allocator.enabled=true; allocator.remaining=allowance;
        int status=lua_pcall(L,0,LUA_MULTRET,0);
        allocator.enabled=false;
        assert(status==LUA_OK || status==LUA_ERRMEM || status==LUA_ERRRUN);
        if (status==LUA_OK && lua_gettop(L)>=1 && lua_toboolean(L,1)) ++successes;
        else ++failures;
        lua_settop(L,0);
        run(L,"local cache={Port=0};assert(conf.load_section('CONF',cache))\n"
              "local section={port=0};assert(conf.load_section('NET',section))\n"
              "local current=target.Port\n"
              "assert(current==1 or current==2)\n"
              "assert(cfg:get('Port')==current and reader:get('Port')==current and cache.Port==current)\n"
              "assert(section.port==current*1000+current and target.Nested.keep)\n"
              "assert(cfg:status().source_version==current and cfg:status().global_version==current)\n"
              "local changed,e=cfg:reload(true);assert(changed==true,tostring(e))\n"
              "assert(target.Port==2 and cfg:get('Port')==2 and reader:get('Port')==2)\n"
              "assert(not collectgarbage('isrunning'))");
        const void *identity=lua_topointer(L,LUA_REGISTRYINDEX);
        allocator.enabled=true; allocator.remaining=0;
        lua_close(L);
        ws_conf_registry_release_vm(registry,identity);
        allocator.enabled=false;
        lua_State *consumer=registered_state(shared,registry,directory,&scope,NULL);
        run(consumer,"local root={Port=0};local net={port=0}\n"
                     "assert(conf.load_section('CONF',root));assert(conf.load_section('NET',net))\n"
                     "assert(root.Port==2 and net.port==2002)");
        lua_close(consumer); ws_conf_registry_destroy(registry);
    }
    assert(successes>0 && failures>0);
    char path[512]; path_join(path,sizeof path,directory,"registered-oom.ini"); assert(!unlink(path));
}

int main(void) {
    char directory[] = "/tmp/ws-conf-native-XXXXXX";
    assert(mkdtemp(directory));
    write_config(directory, 42);
    WsSharedRegistry *registry = ws_shared_create();
    assert(registry);
    char error[128];
    assert(ws_shared_define(registry, "config_values", "config", 1024 * 1024, error, sizeof error));
    ws_shared_attach(registry, "config", 1);
    test_guards_and_file_boundaries(registry, directory);
    test_reload_and_shared_atomicity(registry, directory);
    test_allocation_failures(registry, directory);
    test_object_transaction(registry, directory);
    test_transaction_allocation_failures(registry, directory);
    test_yaml_allocation_failures(registry, directory);
    test_load_allocation_failures(registry, directory);
    test_process_sections(registry,directory);
    test_process_section_allocation_failures(registry,directory);
    test_transaction_hook_countdown(registry,directory);
    test_transaction_hook_atomicity(registry,directory);
    test_registered_reload_allocation_failures(registry,directory);
    ws_shared_destroy(registry);
    char path[512];
    path_join(path, sizeof path, directory, "app.conf");
    assert(!unlink(path));
    assert(!rmdir(directory));
    puts("conf: stable reload/shared/process sections/hooks/fd safety, 64 reload + 40 transaction + 180 YAML + 1024 load + 128 section + 2048 registered reload Lua OOM boundaries passed");
    return 0;
}
