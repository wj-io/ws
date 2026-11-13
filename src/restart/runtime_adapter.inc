/* Private owner/worker restart boundary. The worker receives copied strings
 * only: no Runtime, Module, business Lua state, allocator or callback crosses
 * this boundary. Its fresh immutable loader is published with release/acquire. */
struct RestartSource {
    char name[128], project[PATH_MAX], output[PATH_MAX];
    RestartSource *next;
};

struct RestartJob {
    pthread_t thread;
    _Atomic bool done, cancelled;
    char definition[128], entry[PATH_MAX];
    char source[PATH_MAX], boundary[PATH_MAX];
    char system_catalog[PATH_MAX];
    char project[PATH_MAX], output[PATH_MAX];
    char error[2048];
    bool native, compile, joined, source_ws;
    char **other_outputs, **protected_sources;
    size_t other_count, protected_count;
    WsLoader *candidate;
    WsCacheLease *cache_lease;
    char cache_directory[PATH_MAX];
};

static void restart_job_free(RestartJob *job) {
    if (!job) return;
    ws_cache_release(job->cache_lease);
    ws_loader_destroy(job->candidate);
    for (size_t i=0;i<job->other_count;++i) free(job->other_outputs[i]);
    for (size_t i=0;i<job->protected_count;++i) free(job->protected_sources[i]);
    free(job->other_outputs);free(job->protected_sources);free(job);
}

static bool restart_join_path(char *out, const char *base, const char *part) {
    int n = snprintf(out, PATH_MAX, "%s%s%s", base, *base ? "/" : "", part);
    return n >= 0 && n < PATH_MAX;
}

static bool restart_absolute(char *out, const char *base, const char *path) {
    int n = snprintf(out, PATH_MAX, "%s%s%s", path[0] == '/' ? "" : base,
                     path[0] == '/' ? "" : "/", path);
    return n >= 0 && n < PATH_MAX;
}

static bool restart_ordinary_ws(const char *entry) {
    size_t n = entry ? strlen(entry) : 0;
    if (n < 4 || entry[0] == '/' || strchr(entry, '\\') || strcmp(entry+n-3, ".ws")) return false;
    const char *invalid[] = {".test.ws", "_test.ws", ".gen.ws", ".d.ws"};
    for (unsigned i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        size_t k = strlen(invalid[i]);
        if (n >= k && !strcmp(entry+n-k, invalid[i])) return false;
    }
    for (const char *p = entry; *p;) {
        const char *slash = strchr(p, '/'); size_t k = slash ? (size_t)(slash-p) : strlen(p);
        if (!k || (k == 1 && *p == '.') || (k == 2 && !memcmp(p, "..", 2))) return false;
        p += k; if (*p) ++p;
    }
    return true;
}

static RestartSource *restart_registration(Runtime *rt, const char *name) {
    for (RestartSource *p = rt->restart_sources; p; p = p->next)
        if (!strcmp(p->name, name)) return p;
    return NULL;
}

static void configure_restart_sources(lua_State *L, Runtime *rt, int config) {
    lua_getfield(L, config, "restart_sources");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); return; }
    luaL_checktype(L, -1, LUA_TTABLE);
    size_t count = 0;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        const char *name = checked_name(L, -2);
        Definition *definition = find_definition(rt, name);
        if (++count > 128 || !valid_definition_name(name) || system_builtin(name) ||
            !strncmp(name, "c.", 2) || (definition &&
                (definition->native_library || !restart_ordinary_ws(definition->entry))))
            luaL_error(L, "INVALID_RESTART_SOURCE: ordinary WS business definitions only (maximum128)");
        luaL_checktype(L, -1, LUA_TTABLE);
        int item = lua_absindex(L, -1);
        lua_pushnil(L);
        while (lua_next(L, item)) {
            const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tostring(L, -2) : NULL;
            if (!key || (strcmp(key, "project_root") && strcmp(key, "build_root")))
                luaL_error(L, "INVALID_RESTART_SOURCE: unknown field");
            lua_pop(L, 1);
        }
        char *project = field_string(L, item, "project_root", NULL);
        char *output = field_string(L, item, "build_root", NULL);
        RestartSource *source = calloc(1, sizeof *source);
        if (!source || !project || !*project || (output && !*output)) {
            free(source); free(project); free(output);
            luaL_error(L, "INVALID_RESTART_SOURCE: project_root and optional build_root must be nonempty paths");
        }
        bool ok = restart_absolute(source->project, rt->config_directory, project);
        if (output) ok = ok && restart_absolute(source->output, rt->config_directory, output);
        else {
            int n = snprintf(source->output, sizeof source->output, "%s/.ws-restart/%s", source->project, name);
            ok = ok && n >= 0 && n < (int)sizeof source->output;
        }
        free(project); free(output);
        if (!ok) { free(source); luaL_error(L, "INVALID_RESTART_SOURCE: path too long"); }
        snprintf(source->name, sizeof source->name, "%s", name);
        source->next = rt->restart_sources; rt->restart_sources = source;
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

static void restart_inputs(Module *m, RestartJob *job, bool compile) {
    Definition *d = m->def;
    snprintf(job->definition, sizeof job->definition, "%s", d->name);
    snprintf(job->entry, sizeof job->entry, "%s", d->entry ? d->entry : "");
    job->native = d->native_library != NULL;
    job->source_ws=d->source_ws;
    if(m->rt->cache)snprintf(job->cache_directory,sizeof job->cache_directory,"%s",ws_cache_directory(m->rt->cache));
    snprintf(job->system_catalog,sizeof job->system_catalog,"%s",m->rt->system_ws_root);
    if (d->source_boundary) {
        snprintf(job->boundary, sizeof job->boundary, "%s", d->source_boundary);
        snprintf(job->source, sizeof job->source, "%s", d->source_locator);
    } else snprintf(job->source, sizeof job->source, "%s", d->source_locator ? d->source_locator :
                    d->source_root ? d->source_root : m->rt->source_locator[0] ? m->rt->source_locator : m->rt->source_root);
    RestartSource *source = compile ? restart_registration(m->rt, d->name) : NULL;
    if (source) {
        job->compile = true;
        snprintf(job->project, sizeof job->project, "%s", source->project);
        snprintf(job->output, sizeof job->output, "%s", source->output);
    }
}

static bool restart_resolve(RestartJob *job, char root[PATH_MAX]) {
    if (!job->boundary[0]) {
        if (realpath(job->source, root)) return true;
    } else {
        char boundary[PATH_MAX], path[PATH_MAX], package[PATH_MAX];
        if (realpath(job->boundary, boundary) && restart_join_path(path, boundary, job->source) &&
            realpath(path, package) && native_below(boundary, package) &&
            restart_join_path(path, package, "main.ws")) {
            struct stat st;
            if(job->source_ws||(!lstat(path,&st)&&S_ISREG(st.st_mode))){snprintf(root,PATH_MAX,"%s",package);return true;}
            if(restart_join_path(path,package,"current")&&realpath(path,root)&&native_below(package,root))return true;
        }
    }
    snprintf(job->error, sizeof job->error, "RESTART_SOURCE: cannot resolve an allowed current source for %.120s", job->definition);
    return false;
}

/* Match the compiler's future-output canonicalization without creating any
 * directory. Resolve the existing prefix, then normalize absent suffixes. */
static bool restart_canonical_output(const char *path, char out[PATH_MAX], bool target) {
    char prefix[PATH_MAX], suffix[PATH_MAX]="", resolved[PATH_MAX];
    struct stat status;
    if (target && !lstat(path,&status) && S_ISLNK(status.st_mode)) return false;
    snprintf(prefix,sizeof prefix,"%s",path);
    while (!realpath(prefix,resolved)) {
        if (errno!=ENOENT) return false;
        char *slash=strrchr(prefix,'/');
        if (!slash || !slash[1]) return false;
        char next[PATH_MAX];int n=snprintf(next,sizeof next,"%s%s%s",slash+1,*suffix?"/":"",suffix);
        if (n<0 || n>=(int)sizeof next) return false;
        snprintf(suffix,sizeof suffix,"%s",next);
        if (slash==prefix) slash[1]=0;else *slash=0;
    }
    snprintf(out,PATH_MAX,"%s",resolved);
    char *save=NULL;
    for (char *part=strtok_r(suffix,"/",&save);part;part=strtok_r(NULL,"/",&save)) {
        if (!strcmp(part,".")) continue;
        if (!strcmp(part,"..")) { char *slash=strrchr(out,'/');if(slash==out)slash[1]=0;else if(slash)*slash=0;continue; }
        char next[PATH_MAX];if(!restart_join_path(next,out,part))return false;
        snprintf(out,PATH_MAX,"%s",next);
    }
    return true;
}

static bool restart_cache_allowed(RestartJob *job) {
    char output[PATH_MAX];
    if (!restart_canonical_output(job->output,output,true)) {
        copy_error(job->error,sizeof job->error,"RESTART_CACHE_PATH: build_root cannot be resolved or is a symlink");return false;
    }
    /* Protect trusted shipped packages even before their Definitions exist.
     * A failed app preflight must not first publish into a privileged package. */
    if (job->system_catalog[0]) {
        char system[PATH_MAX];
        if (!restart_canonical_output(job->system_catalog,system,false)) {
            copy_error(job->error,sizeof job->error,"RESTART_CACHE_PATH: trusted system catalog cannot be resolved");return false;
        }
        if (!strcmp(output,system) || native_below(system,output) || native_below(output,system)) {
            copy_error(job->error,sizeof job->error,"RESTART_CACHE_CONFLICT: build_root overlaps the trusted system catalog");return false;
        }
    }
    for (size_t i=0;i<job->protected_count;++i) {
        const char *source=job->protected_sources[i];
        if (!strcmp(output,source) || native_below(output,source) ||
            (strstr(source,"/.ws-generations/") && native_below(source,output))) {
            copy_error(job->error,sizeof job->error,"RESTART_CACHE_CONFLICT: build_root overlaps an initial deployment capture");return false;
        }
    }
    for (size_t i=0;i<job->other_count;++i) {
        char other[PATH_MAX];
        /* An unavailable unrelated cache is diagnosed only when used. */
        if (restart_canonical_output(job->other_outputs[i],other,false) && !strcmp(output,other)) {
            copy_error(job->error,sizeof job->error,"RESTART_CACHE_CONFLICT: definitions cannot share the same build_root");return false;
        }
    }
    /* Pin the checked physical/future path; do not follow the input alias a
     * second time when handing this cache to the compiler. */
    snprintf(job->output,sizeof job->output,"%s",output);
    return true;
}

/* The report is generated by our isolated compiler. Scan JSON structure,
 * skipping escaped strings, so filenames cannot impersonate a root key. */
static const char *restart_json_string_end(const char *p) {
    if (!p || *p != '"') return NULL;
    for (++p; *p; ++p) {
        if (*p == '\\') { if (!p[1]) return NULL; ++p; }
        else if (*p == '"') return p+1;
    }
    return NULL;
}
static const char *restart_json_member(const char *json, const char *name) {
    unsigned depth = 0;
    for (const char *p = json; p && *p; ++p) {
        if (*p == '{' || *p == '[') ++depth;
        else if (*p == '}' || *p == ']') { if (!depth || !--depth) return NULL; }
        else if (*p == '"') {
            const char *end = restart_json_string_end(p);
            if (!end) return NULL;
            const char *value = end;
            while (*value == ' ' || *value == '\n' || *value == '\r' || *value == '\t') ++value;
            if (depth == 1 && (size_t)(end-p) == strlen(name)+2 && !memcmp(p+1,name,strlen(name)) && *value == ':') {
                do { ++value; } while (*value == ' ' || *value == '\n' || *value == '\r' || *value == '\t');
                return value;
            }
            p = end-1;
        }
    }
    return NULL;
}
static void restart_json_text(const char *value, char *out, size_t cap) {
    size_t used = 0;
    if (value && *value == '"') {
        for (const char *p=value+1; *p && *p!='"' && used+1<cap; ++p) {
            char c = *p;
            if (c == '\\' && p[1]) {
                c = *++p;
                if (c == 'n') c='\n'; else if (c == 'r') c='\r'; else if (c == 't') c='\t';
            }
            out[used++]=c;
        }
    }
    out[used]=0;
}
static void restart_compile_error(RestartJob *job, const char *report, const char *fallback) {
    const char *list = report ? restart_json_member(report, "diagnostics") : NULL;
    const char *first = list && *list == '[' ? list+1 : NULL;
    while (first && (*first==' ' || *first=='\n' || *first=='\t' || *first=='\r')) ++first;
    /* Reports sort diagnostics by source position: a warning can precede
     * the actual failure, so select the first error rather than array[1]. */
    for (const char *item=first; item && *item=='{';) {
        const char *severity=restart_json_member(item,"severity");
        if (severity && !strncmp(severity,"\"error\"",7)) { first=item;break; }
        unsigned depth=0;const char *end=item;
        for (;*end;++end) {
            if (*end=='"') { const char *next=restart_json_string_end(end);if(!next)break;end=next-1; }
            else if (*end=='{'||*end=='[') ++depth;
            else if (*end=='}'||*end==']') { if(depth&&!--depth){++end;break;} }
        }
        while (*end==' '||*end=='\n'||*end=='\r'||*end=='\t'||*end==',') ++end;
        if (end<=item) break;
        item=end;
    }
    char file[512], message[1280], code[128];
    restart_json_text(first ? restart_json_member(first,"file") : NULL,file,sizeof file);
    restart_json_text(first ? restart_json_member(first,"message") : NULL,message,sizeof message);
    restart_json_text(first ? restart_json_member(first,"code") : NULL,code,sizeof code);
    const char *line = first ? restart_json_member(first,"line") : NULL;
    const char *column = first ? restart_json_member(first,"column") : NULL;
    if (message[0]) snprintf(job->error,sizeof job->error,"%s:%ld:%ld: %s: %s",file,
        line ? strtol(line,NULL,10) : 1,column ? strtol(column,NULL,10) : 1,code,message);
    else copy_error(job->error,sizeof job->error,fallback);
}

static bool restart_build(RestartJob *job, char root[PATH_MAX]) {
    if (job->native || !restart_ordinary_ws(job->entry)) {
        copy_error(job->error,sizeof job->error,"RESTART_SOURCE_ENTRY_REQUIRED: registered entry must be an ordinary relative .ws");
        return false;
    }
    char project[PATH_MAX];
    if (!realpath(job->project, project)) { copy_error(job->error,sizeof job->error,"RESTART_SOURCE: project_root is unavailable"); return false; }
    if (!restart_cache_allowed(job)) return false;
    const char *entries[] = {job->entry};
    char *report = NULL; size_t report_size = 0;
    char error[2048];
    int result = ws_compiler_build_project_report(project,job->output,entries,1,"server",&report,&report_size,error,sizeof error);
    (void)report_size;
    if (result) { restart_compile_error(job,report,error); free(report); return false; }
    const char *value = restart_json_member(report,"build_id");
    char id[65] = {0};
    bool valid = value && *value == '"';
    for (unsigned i=0; valid && i<64; ++i) {
        char c=value[i+1]; valid=(c>='0'&&c<='9')||(c>='a'&&c<='f'); id[i]=c;
    }
    valid = valid && value[65] == '"';
    char output[PATH_MAX], path[PATH_MAX];
    if (valid && realpath(job->output,output)) {
        int n=snprintf(path,sizeof path,"%s/.ws-generations/%s",output,id);
        valid=n>=0&&n<(int)sizeof path&&realpath(path,root)&&native_below(output,root);
    } else valid=false;
    free(report);
    if (!valid) copy_error(job->error,sizeof job->error,"RESTART_BUILD_ID: compiler did not publish the exact reported generation");
    return valid;
}

typedef struct RestartPreflightMemory { size_t used; } RestartPreflightMemory;
static void *restart_preflight_allocate(void *context, void *pointer, size_t old, size_t size) {
    RestartPreflightMemory *memory=context;
    if (!pointer) old=0;
    if (!size) { free(pointer);memory->used-=old;return NULL; }
    const size_t limit=128u*1024u*1024u;
    if (size>old && size-old>limit-memory->used) return NULL;
    void *result=realloc(pointer,size);
    if (result) memory->used=memory->used-old+size;
    return result;
}

static bool restart_preflight(RestartJob *job) {
    if (job->native) return true;
    const char *owner=ws_loader_source_owner(job->candidate,job->entry);
    const char *execution=ws_loader_executable_path(job->candidate,job->entry);
    size_t size=0;
    const char *code=execution ? ws_loader_source_content(job->candidate,execution,&size) : NULL;
    if (!owner || strcmp(owner,job->definition) || !execution || !code) {
        copy_error(job->error,sizeof job->error,"RESTART_ENTRY: registered entry missing or belongs to another module"); return false;
    }
    const char *forbidden[]={".test.lua","_test.lua",".gen.lua",".test.ws","_test.ws",".gen.ws"};
    const char *spellings[]={execution,ws_loader_display_path(job->candidate,execution)};
    for (unsigned k=0;k<sizeof spellings/sizeof spellings[0];++k) if(spellings[k]) {
        size_t length=strlen(spellings[k]);
        for (unsigned i=0;i<sizeof forbidden/sizeof forbidden[0];++i) {
            size_t n=strlen(forbidden[i]);
            if (length>=n&&!strcmp(spellings[k]+length-n,forbidden[i])) {
                copy_error(job->error,sizeof job->error,"RESTART_ENTRY: test/generator entry forbidden");return false;
            }
        }
    }
    /* The allocator context outlives this complete state, including delayed
     * Lua5.5 external-string frees during lua_close; nothing escapes it. */
    RestartPreflightMemory memory={0};
    lua_State *L=lua_newstate(restart_preflight_allocate,&memory,0);
    if (!L) { copy_error(job->error,sizeof job->error,"OUT_OF_MEMORY: restart syntax preflight");return false; }
    int status=luaL_loadbufferx(L,code,size,execution,"t");
    if (status!=LUA_OK) copy_error(job->error,sizeof job->error,lua_tostring(L,-1));
    lua_close(L);
    return status==LUA_OK;
}

static void *restart_worker(void *context) {
    RestartJob *job=context; char root[PATH_MAX];
    if (!atomic_load_explicit(&job->cancelled,memory_order_relaxed) &&
        (job->compile ? restart_build(job,root) : restart_resolve(job,root)) &&
        !atomic_load_explicit(&job->cancelled,memory_order_relaxed)) {
        char entry[PATH_MAX];struct stat st;
        if(job->source_ws && (!restart_join_path(entry,root,job->entry)||lstat(entry,&st)||!S_ISREG(st.st_mode))){copy_error(job->error,sizeof job->error,"SOURCE_ENTRY_MISSING");goto finished;}
        if(!job->native && job->cache_directory[0] && restart_ordinary_ws(job->entry) &&
           restart_join_path(entry,root,job->entry) && !lstat(entry,&st) && S_ISREG(st.st_mode)){
            WsCache *cache=ws_cache_open(job->cache_directory,job->error,sizeof job->error);
            char compiled[PATH_MAX];
            int result=cache?ws_compiler_prepare_source(root,job->entry,cache,&job->cache_lease,compiled,sizeof compiled,job->error,sizeof job->error):2;
            ws_cache_close(cache);
            if(result)goto finished;
            snprintf(root,sizeof root,"%s",compiled);
        }
        job->candidate=ws_loader_create(root,job->definition,job->error,sizeof job->error);
        if (job->candidate && !restart_preflight(job)) { ws_loader_destroy(job->candidate);job->candidate=NULL; }
    }
finished:
    atomic_store_explicit(&job->done,true,memory_order_release);
    return NULL;
}

static WsLoader *restart_capture_current(Module *m, char *error, size_t capacity) {
    RestartJob *job=calloc(1,sizeof *job);
    if (!job) { copy_error(error,capacity,"OUT_OF_MEMORY");return NULL; }
    restart_inputs(m,job,false);
    char root[PATH_MAX];
    WsLoader *loader=restart_resolve(job,root) ? ws_loader_create(root,job->definition,error,capacity) : NULL;
    if (!loader && job->error[0]) copy_error(error,capacity,job->error);
    restart_job_free(job); return loader;
}

static int restart_request(Module *m, bool automatic, char *error, size_t capacity) {
    Runtime *rt=m->rt;
    if (m->loading || m->closing || rt->shutting_down || m->state==M_LOADING) { copy_error(error,capacity,"MODULE_BUSY");return 0; }
    if (m->restart_preparing || m->restart_starting || (!automatic && m->restart_pending)) { copy_error(error,capacity,"RESTART_PENDING");return 0; }
    if (m->shutdown_pending) { copy_error(error,capacity,"MODULE_BUSY: shutdown in progress");return 0; }
    if (rt->restart_job) { copy_error(error,capacity,"RESTART_BUSY");return 0; }
    RestartJob *job=calloc(1,sizeof *job);
    if (!job) { copy_error(error,capacity,"OUT_OF_MEMORY");return 0; }
    atomic_init(&job->done,false);atomic_init(&job->cancelled,false);
    restart_inputs(m,job,true);
    if (job->compile) {
        size_t outputs=0,sources=rt->source_root[0]?1:0;
        for (RestartSource *s=rt->restart_sources;s;s=s->next) if(strcmp(s->name,m->def->name)) ++outputs;
        for (Definition *d=rt->definitions;d;d=d->next) if(d->source_root) ++sources;
        job->other_outputs=calloc(outputs?outputs:1,sizeof *job->other_outputs);
        job->protected_sources=calloc(sources?sources:1,sizeof *job->protected_sources);
        if (!job->other_outputs || !job->protected_sources) goto memory_failed;
        for (RestartSource *s=rt->restart_sources;s;s=s->next) if(strcmp(s->name,m->def->name)) {
            char *value=strdup(s->output);if(!value)goto memory_failed;
            job->other_outputs[job->other_count++]=value;
        }
        if (rt->source_root[0]) {
            char *value=strdup(rt->source_root);if(!value)goto memory_failed;
            job->protected_sources[job->protected_count++]=value;
        }
        for (Definition *d=rt->definitions;d;d=d->next) if(d->source_root) {
            char *value=strdup(d->source_root);if(!value)goto memory_failed;
            job->protected_sources[job->protected_count++]=value;
        }
    }
    int code=pthread_create(&job->thread,NULL,restart_worker,job);
    if (code) { snprintf(error,capacity,"RESTART_THREAD: %s",strerror(code));restart_job_free(job);return 0; }
    rt->restart_job=job;rt->restart_target=m;rt->restart_incarnation=m->incarnation;rt->restart_automatic=automatic;
    m->desired=true;m->restart_pending=true;m->restart_preparing=true;m->restart_error[0]=0;
    if (!automatic) m->restart_attempts=0;
    return 1;
memory_failed:
    copy_error(error,capacity,"OUT_OF_MEMORY");restart_job_free(job);return 0;
}

static void restart_cancel(Module *m) {
    if (m->restart_pending) {
        copy_error(m->restart_error,sizeof m->restart_error,"RESTART_CANCELLED");
        lifecycle_error(m,"restart.cancel",m->restart_error,m->incarnation,0);
    }
    if (m->rt->restart_target==m && m->rt->restart_job)
        atomic_store_explicit(&m->rt->restart_job->cancelled,true,memory_order_relaxed);
    m->restart_pending=false;m->restart_preparing=false;m->restart_starting=false;
}

static bool restart_poll(Runtime *rt, uint64_t *next_deadline) {
    RestartJob *job=rt->restart_job;
    if (!job) return false;
    if (!atomic_load_explicit(&job->done,memory_order_acquire)) {
        uint64_t due=deadline_after(runtime_clock_ms(rt),10);
        if (due<*next_deadline) *next_deadline=due;
        return false;
    }
    if (!job->joined) { (void)pthread_join(job->thread,NULL);job->joined=true; }
    Module *m=rt->restart_target; bool automatic=rt->restart_automatic;
    bool cancelled=atomic_load_explicit(&job->cancelled,memory_order_relaxed)||!m->desired||m->incarnation!=rt->restart_incarnation;
    if (!cancelled) {
#ifdef WS_RUNTIME_TESTING
        if (job->candidate && !m->def->extension) {
            char fingerprint[32];
            snprintf(fingerprint,sizeof fingerprint,"%016" PRIx64,ws_loader_fingerprint(job->candidate));
            if (strcmp(fingerprint,rt->test->fingerprint)) {
                ws_loader_destroy(job->candidate);job->candidate=NULL;
                copy_error(job->error,sizeof job->error,"SOURCE_CHANGED");
            }
        }
#endif
        if (!job->candidate) {
            m->restart_preparing=false;
            copy_error(m->restart_error,sizeof m->restart_error,job->error[0]?job->error:"RESTART_PREPARE_FAILED");
            m->restart_pending=false;
            lifecycle_error(m,"restart.prepare",job->source_ws?"SOURCE_PREPARE_FAILED":m->restart_error,m->incarnation,0);
            /* A manual candidate can outlive a crash of the old serving VM.
             * Do not lose its existing automatic supervision on prepare error. */
            if (automatic || (m->state==M_FAILED && m->def->auto_restart && m->desired)) schedule_restart(m);
        } else {
            if (m->L && !m->shutdown_complete) {
                bool requested=m->shutdown_pending;
                if (!requested) shutdown_request(m,"restart");
                if (!m->shutdown_complete) {
                    if (m->shutdown_deadline<*next_deadline) *next_deadline=m->shutdown_deadline;
                    return !requested;
                }
            }
            WsLoader *old=m->loader;
            if (m->L) close_module(m,"MODULE_RESTARTED");
            m->loader=job->candidate;job->candidate=NULL;
            ws_cache_release(m->cache_lease);m->cache_lease=job->cache_lease;job->cache_lease=NULL;
            ws_loader_destroy(old);
            m->restart_preparing=false;
            m->restart_starting=true;
            if (!module_boot(m)) {
                copy_error(m->restart_error,sizeof m->restart_error,m->failure);
                m->restart_pending=false;m->restart_starting=false;
                lifecycle_error(m,"restart.boot",m->restart_error,rt->restart_incarnation,m->incarnation);
                if (m->def->auto_restart&&m->desired) schedule_restart(m);
            }
        }
    }
    rt->restart_job=NULL;rt->restart_target=NULL;
    restart_job_free(job);
    return true;
}

static void restart_shutdown(Runtime *rt) {
    if (rt->restart_job) {
        atomic_store_explicit(&rt->restart_job->cancelled,true,memory_order_relaxed);
        if (!rt->restart_job->joined) (void)pthread_join(rt->restart_job->thread,NULL);
        restart_job_free(rt->restart_job);
        rt->restart_job=NULL;rt->restart_target=NULL;
    }
    while (rt->restart_sources) { RestartSource *next=rt->restart_sources->next;free(rt->restart_sources);rt->restart_sources=next; }
}
