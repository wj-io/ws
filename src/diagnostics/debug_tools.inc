/* Debug tools retain callbacks in their owner's registry. Only codec snapshots
 * cross VM boundaries; invocation reuses the budgeted native admin task path. */
#include "ws_debug_tools_lua.h"
static char debug_registry_key;
static _Atomic size_t debug_live_storage;
#ifndef WS_RUNTIME_TESTING
/* Internal OOM regression ledger; never exposed to business code. */
size_t ws_runtime_debug_storage_live_for_testing(void){
    return atomic_load_explicit(&debug_live_storage,memory_order_relaxed);
}
#endif

static void debug_registry(lua_State *L) {
    lua_rawgetp(L,LUA_REGISTRYINDEX,&debug_registry_key);
    if (!lua_isnil(L,-1)) return;
    lua_pop(L,1);
    lua_newtable(L);
    if (luaL_loadbuffer(L,(const char *)ws_debug_tools_lua,sizeof ws_debug_tools_lua - 1,"=ws.debug helpers")!=LUA_OK)
        lua_error(L);
    lua_call(L,0,1);lua_setfield(L,-2,"helpers");
    lua_newtable(L);lua_setfield(L,-2,"tools");
    lua_pushvalue(L,-1);lua_rawsetp(L,LUA_REGISTRYINDEX,&debug_registry_key);
}

typedef struct DebugFailureRecord {
    Module *module;
    const char *operation;
    uint64_t request_id,task_id;
} DebugFailureRecord;
static int debug_log_protected(lua_State *L) {
    luaL_checkstack(L,32,"debug failure log");
    DebugFailureRecord *record=lua_touserdata(L,1);
    Module *m=record->module;
    const char *operation=record->operation;
    ws_log_push_api(L,m->rt->logger,NULL,NULL,NULL);
    lua_getfield(L,-1,"error");lua_remove(L,-2);
    lua_pushliteral(L,"ws.debug");
    lua_pushliteral(L,"event");lua_pushliteral(L,"operation_failed");
    lua_pushliteral(L,"operation");lua_pushstring(L,operation);
    lua_pushliteral(L,"module");lua_pushstring(L,m->name);
    lua_pushliteral(L,"incarnation");lua_pushinteger(L,(lua_Integer)m->incarnation);
    lua_pushliteral(L,"code");lua_pushliteral(L,"DEBUG_OPERATION_FAILED");
    lua_pushliteral(L,"failures");lua_pushinteger(L,(lua_Integer)m->debug_failures);
    lua_pushliteral(L,"request_id");lua_pushinteger(L,(lua_Integer)record->request_id);
    lua_pushliteral(L,"task_id");lua_pushinteger(L,(lua_Integer)record->task_id);
    lua_call(L,17,2);
    if(lua_isnil(L,-2))return lua_error(L);
    return 0;
}
static void debug_failure(Module *m,const char *operation,uint64_t request_id,uint64_t task_id) {
    if(m->debug_failures<INT64_MAX)++m->debug_failures;
    uint64_t now=runtime_clock_ms(m->rt);
    if(m->debug_log_at && now-m->debug_log_at<1000)return;
    m->debug_log_at=now ? now : 1;
    lua_State *L=runtime_new_state(m->rt);bool ok=false;
    DebugFailureRecord record={m,operation,request_id,task_id};
    if(L){lua_pushcfunction(L,debug_log_protected);lua_pushlightuserdata(L,&record);
        ok=lua_pcall(L,1,0,0)==LUA_OK;lua_close(L);}
    if(!ok){static const char msg[]="[ws.debug] operation_failed: diagnostic unavailable\n";ws_fault_write(msg,sizeof msg-1);}
}

/* Build a new directory and wire snapshot before replacing the live entries. */
static int debug_publish(lua_State *L,bool remove) {
    Module *m=api_module(L);
    luaL_checkstack(L,32,"debug register");
    const char *name=NULL;int descriptor=0,handlers=0;
    if(remove)name=luaL_checkstring(L,1);
    debug_registry(L);int registry=lua_gettop(L);
    if(!remove){
        lua_getfield(L,registry,"helpers");lua_getfield(L,-1,"validate");lua_pushvalue(L,1);
        lua_call(L,1,2);descriptor=lua_gettop(L)-1;handlers=lua_gettop(L);
        luaL_checktype(L,descriptor,LUA_TTABLE);luaL_checktype(L,handlers,LUA_TTABLE);
        lua_getfield(L,descriptor,"name");
        name=lua_type(L,-1)==LUA_TSTRING?lua_tostring(L,-1):NULL;
        if(!name || !*name || strlen(name)>64 || strlen(name)!=lua_rawlen(L,-1))return luaL_error(L,"DEBUG_NAME");
        lua_pop(L,1);
    }
    lua_getfield(L,registry,"tools");int old=lua_gettop(L);
    lua_getfield(L,old,name);bool exists=!lua_isnil(L,-1);lua_pop(L,1);
    if(remove && !exists){lua_pushboolean(L,0);return 1;}
    if(!remove && exists)return luaL_error(L,"DEBUG_TOOL_EXISTS");
    lua_newtable(L);int candidate=lua_gettop(L);
    size_t count=0;
    lua_pushnil(L);
    while(lua_next(L,old)){
        const char *key=lua_type(L,-2)==LUA_TSTRING?lua_tostring(L,-2):NULL;
        if(!key)return luaL_error(L,"DEBUG_REGISTRY_INVALID");
        if(strcmp(key,name)){
            lua_pushvalue(L,-2);lua_pushvalue(L,-2);lua_rawset(L,candidate);++count;
        }
        lua_pop(L,1);
    }
    if(!remove){
        if(count>=16)return luaL_error(L,"DEBUG_TOOL_LIMIT");
        lua_newtable(L);lua_pushvalue(L,descriptor);lua_setfield(L,-2,"descriptor");
        lua_pushvalue(L,handlers);lua_setfield(L,-2,"handlers");lua_setfield(L,candidate,name);
    }
    lua_newtable(L);int catalog=lua_gettop(L);int index=0;
    lua_pushnil(L);
    while(lua_next(L,candidate)){
        lua_getfield(L,-1,"descriptor");lua_rawseti(L,catalog,++index);lua_pop(L,1);
    }
    WsPayload encoded={0};char error[256];
    if(!ws_payload_encode(L,catalog,1,131072,&encoded,error,sizeof error)){
        ws_payload_clear(&encoded);return luaL_error(L,"DEBUG_CATALOG_LIMIT");
    }
    /* Raw assignment to an existing registry field cannot invoke business code. */
    lua_pushliteral(L,"tools");lua_pushvalue(L,candidate);lua_rawset(L,registry);
    atomic_fetch_sub_explicit(&debug_live_storage,m->debug_catalog.size,memory_order_relaxed);
    ws_payload_clear(&m->debug_catalog);m->debug_catalog=encoded;
    atomic_fetch_add_explicit(&debug_live_storage,encoded.size,memory_order_relaxed);
    lua_pushboolean(L,1);return 1;
}
static int debug_register(lua_State *L){return debug_publish(L,false);}
static int debug_unregister(lua_State *L){return debug_publish(L,true);}

struct DebugSnapshot {
    WsPayload payload;
    Module *owner;
    DebugSnapshot *next;
};
static void debug_snapshot_release(DebugSnapshot *snapshot){
    if(!snapshot)return;
    DebugSnapshot **slot=&snapshot->owner->debug_snapshots;
    while(*slot && *slot!=snapshot)slot=&(*slot)->next;
    if(*slot)*slot=snapshot->next;
    ws_payload_clear(&snapshot->payload);
    atomic_fetch_sub_explicit(&debug_live_storage,sizeof *snapshot,memory_order_relaxed);free(snapshot);
}
static int debug_snapshot_gc(lua_State *L){
    DebugSnapshot **holder=lua_touserdata(L,1);
    debug_snapshot_release(*holder);*holder=NULL;return 0;
}
static void debug_vm_closed(Module *m){
    /* Permanent OOM may skip Lua finalizers; the stable Module owns all pins. */
    while(m->debug_snapshots)debug_snapshot_release(m->debug_snapshots);
    atomic_fetch_sub_explicit(&debug_live_storage,m->debug_catalog.size,memory_order_relaxed);
    ws_payload_clear(&m->debug_catalog);
}
static int debug_list(lua_State *L){
    Module *caller=admin_caller(L);
    const char *target=lua_isnoneornil(L,1)?NULL:checked_name(L,1);
    lua_newtable(L);int rows=lua_gettop(L);int index=0;size_t bytes=0;
    for(Module *m=caller->rt->modules;m;m=m->next){
        if(target && strcmp(target,m->name))continue;
        DebugSnapshot **holder=lua_newuserdatauv(L,sizeof *holder,0);
        *holder=NULL;
        if(luaL_newmetatable(L,"ws.debug.snapshot")){
            lua_pushcfunction(L,debug_snapshot_gc);lua_setfield(L,-2,"__gc");
        }
        lua_setmetatable(L,-2);
        if(m->state!=M_READY || !m->debug_catalog.size){lua_pop(L,1);continue;}
        bytes+=m->debug_catalog.size;
        if(bytes>1048576)return luaL_error(L,"DEBUG_DIRECTORY_LIMIT: select an instance");
        uint64_t incarnation=m->incarnation;
        DebugSnapshot *snapshot=calloc(1,sizeof *snapshot);
        if(!snapshot)return luaL_error(L,"OUT_OF_MEMORY");
        atomic_fetch_add_explicit(&debug_live_storage,sizeof *snapshot,memory_order_relaxed);
        snapshot->owner=caller;snapshot->next=caller->debug_snapshots;
        caller->debug_snapshots=snapshot;*holder=snapshot;
        if(!ws_payload_clone(&snapshot->payload,&m->debug_catalog))return luaL_error(L,"OUT_OF_MEMORY");
        lua_newtable(L);
        lua_pushstring(L,m->name);lua_setfield(L,-2,"instance");
        lua_pushinteger(L,(lua_Integer)incarnation);lua_setfield(L,-2,"incarnation");
        ws_payload_decode(L,&snapshot->payload);lua_setfield(L,-2,"tools");
        lua_rawseti(L,rows,++index);
        debug_snapshot_release(snapshot);*holder=NULL;lua_pop(L,1);
    }
    return 1;
}
static int debug_call(lua_State *L){return admin_exec(L,false,true);}
static int debug_result(lua_State *L,int status,lua_KContext context){
    (void)context;
    if(status==LUA_OK || status==LUA_YIELD)return 1;
    Module *m=lua_touserdata(L,lua_upvalueindex(1));
    Task *task=*(Task **)lua_getextraspace(L);
    debug_failure(m,"request",0,task && task->module==m ? task->id : 0);return lua_error(L);
}
static int debug_protected(lua_State *L){
    int count=lua_gettop(L);
    lua_pushvalue(L,lua_upvalueindex(2));lua_insert(L,1);
    int status=lua_pcallk(L,count,1,0,0,debug_result);
    return debug_result(L,status,0);
}

static int debug_task_entry(lua_State *L){
    Task *task=*(Task **)lua_getextraspace(L);AdminJob *job=task->reply->admin;
    debug_registry(L);int registry=lua_gettop(L);
    lua_getfield(L,registry,"helpers");lua_getfield(L,-1,"invoke");
    int function=lua_gettop(L);
    lua_getfield(L,registry,"tools");lua_getfield(L,-1,job->debug_name);lua_remove(L,-2);
    if(lua_isnil(L,-1))return luaL_error(L,"DEBUG_TOOL_NOT_FOUND");
    lua_pushstring(L,job->debug_command);
    ws_payload_decode(L,&job->debug_args);
    ws_payload_clear(&job->debug_args);
    /* Keep only the function and its four arguments; callback may yield. */
    for(int i=0;i<5;++i)lua_copy(L,function+i,1+i);
    lua_settop(L,5);
    lua_callk(L,4,1,0,task_entry_continue);
    return 1;
}

static int push_debug_api(lua_State *L,Module *m){
    static const luaL_Reg debug_methods[]={
        {"register",debug_register},{"unregister",debug_unregister},
        {"list",debug_list},{"call",debug_call},{NULL,NULL}
    };
    lua_newtable(L);
    for(const luaL_Reg *method=debug_methods;method->name;++method){
        lua_pushlightuserdata(L,m);
        lua_pushlightuserdata(L,m);lua_pushcclosure(L,method->func,1);
        lua_pushcclosure(L,debug_protected,2);lua_setfield(L,-2,method->name);
    }
    return 1;
}
