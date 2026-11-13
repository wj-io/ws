/* Owner/worker bridge. Workers own copied paths, native results and private
 * compiler/cache handles. No business Lua heap is accessed off-thread. */
struct CachePruneJob {
    pthread_t thread;
    _Atomic bool done;
    bool joined,delivered;
    char directory[PATH_MAX],error[256];
    WsCachePruneOptions options;
    WsCachePruneResult result;
    Module *caller;
    uint64_t incarnation,task_id;
    Task *waiter;
    CachePruneJob *next;
};
typedef struct CacheErrorRecord {Runtime *rt;const char *phase;const char *module;uint64_t incarnation,task_id,failed,failures;} CacheErrorRecord;
static int cache_error_protected(lua_State *L){
    CacheErrorRecord *record=lua_touserdata(L,1);luaL_checkstack(L,32,"cache failure log");
    ws_log_push_api(L,record->rt->logger,NULL,NULL,NULL);lua_getfield(L,-1,"error");lua_remove(L,-2);
    lua_pushliteral(L,"ws.cache");
    lua_pushliteral(L,"operation");lua_pushstring(L,!strcmp(record->phase,"open")||!strcmp(record->phase,"configure")?"cache.configure":"cache.prune");
    lua_pushliteral(L,"phase");lua_pushstring(L,record->phase);
    lua_pushliteral(L,"code");lua_pushstring(L,!strcmp(record->phase,"open")||!strcmp(record->phase,"configure")?"CACHE_CONFIGURE_FAILED":"CACHE_PRUNE_FAILED");
    lua_pushliteral(L,"module");lua_pushstring(L,record->module);
    lua_pushliteral(L,"incarnation");lua_pushinteger(L,(lua_Integer)record->incarnation);
    lua_pushliteral(L,"task_id");lua_pushinteger(L,(lua_Integer)record->task_id);
    lua_pushliteral(L,"failed");lua_pushinteger(L,(lua_Integer)record->failed);
    lua_pushliteral(L,"failures");lua_pushinteger(L,(lua_Integer)record->failures);
    lua_call(L,17,2);if(lua_isnil(L,-2))return lua_error(L);return 0;
}
static void cache_error(Runtime *rt,const char *phase,Module *caller,uint64_t incarnation,uint64_t task_id,uint64_t failed){
    if(rt->cache_failures<INT64_MAX)++rt->cache_failures;
    uint64_t now=runtime_clock_ms(rt);if(rt->cache_log_at&&now<rt->cache_log_at)return;
    rt->cache_log_at=deadline_after(now,1000);
    CacheErrorRecord record={rt,phase,caller?caller->name:"<startup>",incarnation,task_id,failed,rt->cache_failures};
    lua_State *L=runtime_new_state(rt);bool ok=false;
    if(L){lua_pushcfunction(L,cache_error_protected);lua_pushlightuserdata(L,&record);ok=lua_pcall(L,1,0,0)==LUA_OK;lua_close(L);}
    if(!ok){static const char text[]="[ws.cache] operation failed; diagnostic unavailable\n";ws_fault_write(text,sizeof text-1);}
}
static void configure_cache_impl(lua_State *L,Runtime *rt,int config){
    rt->cache_prune_options=(WsCachePruneOptions){.max_bytes=1073741824,.max_age_seconds=30u*86400u,.max_scan=128,.max_delete=16,.budget_ms=25};
    lua_getfield(L,config,"cache");if(lua_isnil(L,-1)){lua_pop(L,1);lua_newtable(L);}luaL_checktype(L,-1,LUA_TTABLE);
    int table=lua_gettop(L);lua_pushnil(L);
    while(lua_next(L,table)){
        const char *key=lua_type(L,-2)==LUA_TSTRING?lua_tostring(L,-2):NULL;
        if(!key||lua_rawlen(L,-2)!=strlen(key)||(!strcmp(key,"directory")?false:strcmp(key,"prune_on_start")&&strcmp(key,"max_bytes")&&strcmp(key,"max_age_days")&&strcmp(key,"max_scan")&&strcmp(key,"max_delete")&&strcmp(key,"budget_ms")))
            luaL_error(L,"INVALID_CONFIG: unknown cache field");
        lua_pop(L,1);
    }
    const char *fields[]={"max_bytes","max_age_days","max_scan","max_delete","budget_ms"};
    uint64_t defaults[]={1073741824,30,128,16,25},limits[]={UINT64_C(1099511627776),36500,65536,65536,60000};
    uint64_t values[5];
    for(unsigned i=0;i<5;i++){
        lua_getfield(L,table,fields[i]);lua_Integer n=lua_isnil(L,-1)?(lua_Integer)defaults[i]:luaL_checkinteger(L,-1);lua_pop(L,1);
        if(n<0||(uint64_t)n>limits[i]||((i==2||i==4)&&!n))luaL_error(L,"INVALID_CONFIG: cache range");values[i]=(uint64_t)n;
    }
    rt->cache_prune_options=(WsCachePruneOptions){values[0],values[1]*86400,(unsigned)values[2],(unsigned)values[3],(unsigned)values[4],false};
    bool prune=field_boolean(L,table,"prune_on_start",true);
    lua_getfield(L,table,"directory");const char *directory=NULL;char resolved[PATH_MAX];
    if(!lua_isnil(L,-1)){
        luaL_checktype(L,-1,LUA_TSTRING);size_t length;directory=lua_tolstring(L,-1,&length);
        if(!length||length>=PATH_MAX||memchr(directory,0,length))luaL_error(L,"CACHE_PATH_LIMIT");
    }
    if(rt->options.cache_directory)directory=rt->options.cache_directory;
    else if(directory&&directory[0]!='/'){
        if(snprintf(resolved,sizeof resolved,"%s/%s",rt->config_directory,directory)>=(int)sizeof resolved)luaL_error(L,"CACHE_PATH_LIMIT");directory=resolved;
    }
    char error[256];rt->cache=ws_cache_open(directory,error,sizeof error);
    if(!rt->cache){cache_error(rt,"open",NULL,0,0,1);luaL_error(L,"%s",error);}
    lua_pop(L,2);
    if(prune){WsCachePruneResult result;
        if(!ws_cache_prune(rt->cache,&rt->cache_prune_options,&result,error,sizeof error))cache_error(rt,"startup",NULL,0,0,result.failed);
    }
}
static int configure_cache_protected(lua_State *L){Runtime *rt=lua_touserdata(L,1);configure_cache_impl(L,rt,2);return 0;}
static void configure_cache(lua_State *L,Runtime *rt,int config){
    config=lua_absindex(L,config);lua_pushcfunction(L,configure_cache_protected);lua_pushlightuserdata(L,rt);lua_pushvalue(L,config);
    if(lua_pcall(L,2,0,0)!=LUA_OK){cache_error(rt,"configure",NULL,0,0,1);lua_error(L);}
}
static void source_diagnostic(Module *m){
    if(!m->source_required||!m->failure[0])return;
    static const char prefix[]="[ws.compiler] ";ws_fault_write(prefix,sizeof prefix-1);
    ws_fault_write(m->failure,strnlen(m->failure,sizeof m->failure));ws_fault_write("\n",1);
}
static bool source_initial_needed(Module *m){
#ifdef WS_RUNTIME_TESTING
    (void)m;return false;
#else
    if(!m->rt->cache||m->def->native_library||m->def->system_role!=SYSTEM_NONE||!restart_ordinary_ws(m->def->entry))return false;
    if(m->def->source_ws)return true;
    const char *root=m->def->source_root?m->def->source_root:m->rt->source_root;
    char manifest[PATH_MAX];struct stat st;
    /* An explicit immutable generation remains a compatibility input. Every
     * ordinary WS source project, including a missing/bad entry, is prepared
     * from source rather than falling through to stale neighbouring Lua. */
    bool compiled=restart_join_path(manifest,root,".ws-build.json")&&!lstat(manifest,&st)&&S_ISREG(st.st_mode);
    if(!compiled)m->def->source_ws=true;
    return !compiled;
#endif
}
static bool source_poll(Runtime *rt,uint64_t *next_deadline){
    bool progressed=false;
    if(rt->source_job){
        RestartJob *job=rt->source_job;Module *m=rt->source_target;
        if(!m->source_pending||!m->desired||m->incarnation!=rt->source_incarnation)atomic_store_explicit(&job->cancelled,true,memory_order_relaxed);
        if(!atomic_load_explicit(&job->done,memory_order_acquire)){
            uint64_t due=deadline_after(runtime_clock_ms(rt),10);if(due<*next_deadline)*next_deadline=due;return false;
        }
        (void)pthread_join(job->thread,NULL);job->joined=true;
        bool cancelled=atomic_load_explicit(&job->cancelled,memory_order_relaxed)||!m->source_pending||!m->desired||m->incarnation!=rt->source_incarnation;
        if(!cancelled){
            m->source_pending=false;
            if(job->candidate){
                m->loader=job->candidate;job->candidate=NULL;
                m->cache_lease=job->cache_lease;job->cache_lease=NULL;
                if(!module_boot(m)){
                    lifecycle_error(m,"source.boot","SOURCE_BOOT_FAILED",m->previous_incarnation,m->incarnation);
                    source_diagnostic(m);if(m->source_required)++rt->errors;
                }
            }else{
                m->prepared_incarnation=false;m->state=M_FAILED;m->fatal=false;
                copy_error(m->failure,sizeof m->failure,job->error[0]?job->error:"SOURCE_PREPARE_FAILED");
                lifecycle_error(m,"source.prepare","SOURCE_PREPARE_FAILED",m->incarnation,m->incarnation);
                source_diagnostic(m);if(m->source_required)++rt->errors;
            }
        }
        restart_job_free(job);rt->source_job=NULL;rt->source_target=NULL;progressed=true;
    }
    for(Module *m=rt->modules;m;m=m->next){
        if(!m->source_pending)continue;
        if(!m->desired){m->source_pending=false;m->prepared_incarnation=false;m->state=M_CLOSED;continue;}
        RestartJob *job=calloc(1,sizeof *job);
        if(job){
            atomic_init(&job->done,false);atomic_init(&job->cancelled,false);restart_inputs(m,job,false);
            if(!pthread_create(&job->thread,NULL,restart_worker,job)){
                rt->source_job=job;rt->source_target=m;rt->source_incarnation=m->incarnation;
                uint64_t due=deadline_after(runtime_clock_ms(rt),10);if(due<*next_deadline)*next_deadline=due;return true;
            }restart_job_free(job);
        }
        m->source_pending=false;m->prepared_incarnation=false;m->state=M_FAILED;
        copy_error(m->failure,sizeof m->failure,"SOURCE_PREPARE_RESOURCE");lifecycle_error(m,"source.prepare","SOURCE_PREPARE_RESOURCE",m->incarnation,m->incarnation);
        if(m->source_required)++rt->errors;
        progressed=true;
    }
    return progressed;
}
static void source_shutdown(Runtime *rt){
    if(rt->source_job){atomic_store_explicit(&rt->source_job->cancelled,true,memory_order_relaxed);(void)pthread_join(rt->source_job->thread,NULL);restart_job_free(rt->source_job);rt->source_job=NULL;}
}
static void *cache_prune_worker(void *context){
    CachePruneJob *job=context;WsCache *cache=ws_cache_open(job->directory,job->error,sizeof job->error);
    if(cache){(void)ws_cache_prune(cache,&job->options,&job->result,job->error,sizeof job->error);ws_cache_close(cache);}
    atomic_store_explicit(&job->done,true,memory_order_release);return NULL;
}
static void cache_job_free(Runtime *rt,CachePruneJob *job){
    CachePruneJob **slot=&rt->cache_jobs;while(*slot&&*slot!=job)slot=&(*slot)->next;
    if(*slot)*slot=job->next;free(job);
}
static int cache_push_result(lua_State *L){
    CachePruneJob *job=lua_touserdata(L,1);WsCachePruneResult *r=&job->result;
    lua_createtable(L,0,10);
#define CACHE_NUMBER(field) lua_pushinteger(L,(lua_Integer)(r->field>INT64_MAX?INT64_MAX:r->field));lua_setfield(L,-2,#field)
    CACHE_NUMBER(scanned);CACHE_NUMBER(deleted);CACHE_NUMBER(freed_bytes);CACHE_NUMBER(skipped_in_use);CACHE_NUMBER(failed);CACHE_NUMBER(total_bytes);
#undef CACHE_NUMBER
    lua_pushboolean(L,r->more);lua_setfield(L,-2,"more");lua_pushboolean(L,!job->error[0]);lua_setfield(L,-2,"ok");
    if(job->error[0]){lua_pushstring(L,job->error);lua_setfield(L,-2,"error");}
    return 1;
}
static int cache_prune_continue(lua_State *L,int status,lua_KContext context){
    (void)status;(void)context;Task *task=*(Task **)lua_getextraspace(L);CachePruneJob *job=task->cache_prune;
    if(!job)return luaL_error(L,"CACHE_REQUEST_CANCELLED");
    lua_settop(L,0);lua_pushcfunction(L,cache_push_result);lua_pushlightuserdata(L,job);int result=lua_pcall(L,1,1,0);
    task->cache_prune=NULL;cache_job_free(task->rt,job);
    if(result!=LUA_OK)return lua_error(L);return 1;
}
static int admin_cache_prune_impl(lua_State *L){
    Module *caller=admin_caller(L);Task *task=api_task(L,caller);
    test_wait_guard(L,caller);if(!lua_isyieldable(L))return luaL_error(L,"NOT_YIELDABLE: cache_prune");
    if(!caller->rt->cache)return luaL_error(L,"CACHE_UNAVAILABLE");
    if(caller->rt->cache_jobs)return luaL_error(L,"CACHE_PRUNE_BUSY");
    WsCachePruneOptions options=caller->rt->cache_prune_options;
    if(!lua_isnoneornil(L,1)){
        luaL_checktype(L,1,LUA_TTABLE);if(lua_getmetatable(L,1))return luaL_error(L,"CACHE_PRUNE_OPTIONS: plain table required");lua_pushnil(L);
        while(lua_next(L,1)){
            const char *key=lua_type(L,-2)==LUA_TSTRING?lua_tostring(L,-2):NULL;
            if(!key||lua_rawlen(L,-2)!=strlen(key)||(strcmp(key,"max_bytes")&&strcmp(key,"max_age_days")&&strcmp(key,"max_scan")&&strcmp(key,"max_delete")&&strcmp(key,"budget_ms")&&strcmp(key,"clear")))return luaL_error(L,"CACHE_PRUNE_OPTIONS");lua_pop(L,1);
        }
        options.max_bytes=admin_option(L,1,"max_bytes",options.max_bytes,0,UINT64_C(1099511627776));
        options.max_age_seconds=admin_option(L,1,"max_age_days",options.max_age_seconds/86400,0,36500)*86400;
        options.max_scan=(unsigned)admin_option(L,1,"max_scan",options.max_scan,1,65536);
        options.max_delete=(unsigned)admin_option(L,1,"max_delete",options.max_delete,0,65536);
        options.budget_ms=(unsigned)admin_option(L,1,"budget_ms",options.budget_ms,1,60000);
        lua_getfield(L,1,"clear");if(!lua_isnil(L,-1))luaL_checktype(L,-1,LUA_TBOOLEAN);options.clear=lua_toboolean(L,-1);lua_pop(L,1);
    }
    CachePruneJob *job=calloc(1,sizeof *job);if(!job)return luaL_error(L,"OUT_OF_MEMORY");
    snprintf(job->directory,sizeof job->directory,"%s",ws_cache_directory(caller->rt->cache));
    job->options=options;job->caller=caller;job->incarnation=caller->incarnation;job->task_id=task->id;job->waiter=task;atomic_init(&job->done,false);
    if(pthread_create(&job->thread,NULL,cache_prune_worker,job)){free(job);cache_error(caller->rt,"accept",caller,caller->incarnation,task->id,1);return luaL_error(L,"CACHE_PRUNE_THREAD");}
    job->next=caller->rt->cache_jobs;caller->rt->cache_jobs=job;task->cache_prune=job;task->state=T_CACHE;lua_settop(L,0);
    return lua_yieldk(L,0,0,cache_prune_continue);
}
static int cache_request_result(lua_State *L,int status,lua_KContext context){
    (void)context;if(status==LUA_OK||status==LUA_YIELD)return 1;
    Module *caller=lua_touserdata(L,lua_upvalueindex(1));Task *task=*(Task **)lua_getextraspace(L);
    cache_error(caller->rt,"request",caller,caller->incarnation,task&&task->module==caller?task->id:0,1);
    return lua_error(L);
}
static int admin_cache_prune_api(lua_State *L){
    int count=lua_gettop(L);lua_pushvalue(L,lua_upvalueindex(2));lua_insert(L,1);
    int status=lua_pcallk(L,count,1,0,0,cache_request_result);return cache_request_result(L,status,0);
}
static int admin_cache_status_api(lua_State *L){
    Module *caller=admin_caller(L);lua_newtable(L);
    lua_pushstring(L,ws_cache_directory(caller->rt->cache));lua_setfield(L,-2,"directory");
    lua_pushliteral(L,"ws-runtime-source-v1");lua_setfield(L,-2,"schema");
    lua_pushboolean(L,caller->rt->cache_jobs!=NULL);lua_setfield(L,-2,"prune_pending");return 1;
}
static void cache_task_abandon(Task *task){if(task->cache_prune){task->cache_prune->waiter=NULL;task->cache_prune=NULL;}}
static bool cache_jobs_poll(Runtime *rt,uint64_t *next_deadline){
    bool progressed=false;CachePruneJob *job=rt->cache_jobs;
    while(job){CachePruneJob *next=job->next;
        if(!atomic_load_explicit(&job->done,memory_order_acquire)){
            if(job->waiter){uint64_t due=deadline_after(runtime_clock_ms(rt),10);if(due<*next_deadline)*next_deadline=due;}
        }else{
            if(!job->joined){(void)pthread_join(job->thread,NULL);job->joined=true;}
            if(!job->delivered){
                if(job->error[0])cache_error(rt,"prune",job->caller,job->incarnation,job->task_id,job->result.failed);
                if(job->waiter)job->waiter->state=T_READY;
                job->delivered=true;progressed=true;
            }
            if(!job->waiter)cache_job_free(rt,job);
        }
        job=next;
    }return progressed;
}
static void cache_jobs_shutdown(Runtime *rt){
    for(CachePruneJob *job=rt->cache_jobs;job;job=job->next){
        if(job->waiter){job->waiter->cache_prune=NULL;job->waiter=NULL;}
    }
    while(rt->cache_jobs){CachePruneJob *job=rt->cache_jobs;if(!job->joined)(void)pthread_join(job->thread,NULL);
        if(!job->delivered&&job->error[0])cache_error(rt,"prune",job->caller,job->incarnation,job->task_id,job->result.failed);
        cache_job_free(rt,job);}
}
