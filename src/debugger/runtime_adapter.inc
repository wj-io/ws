/* Included by runtime.c after diagnostics/runtime_adapter.inc. Owner-thread
 * only. Business stacks are reserved in the protected observation path. Every
 * inspector below only pushes existing values and uses raw operations. It
 * never allocates business objects, invokes a metamethod, or runs Lua code.
 * lua_checkstack at each paused read may reserve native stack slots; in the
 * pinned Lua 5.5.1 it does not throw or run emergency GC/finalizers. */
#define RD_THREADS 1024
#define RD_FRAMES 512
#define RD_REFS 4096
#define RD_SOURCES 512
#define RD_BREAKPOINTS 512
#define RD_PAGE 200

typedef struct DebugThread { lua_State *co; Module *module; uint64_t task; int id; } DebugThread;
typedef struct DebugFrame { lua_State *co; Module *module; int id, level; } DebugFrame;
typedef struct DebugKey {
    int type;
    lua_Integer integer;
    lua_Number number;
    const void *pointer;
    char string[512];
    size_t length;
    bool integral, usable;
} DebugKey;
typedef struct DebugReference {
    lua_State *co;
    Module *module;
    int id, kind, level, slot, parent;
    DebugKey key;
} DebugReference;
typedef struct DebugSource { Module *module; WsLoader *loader; int id; bool original; char path[PATH_MAX]; } DebugSource;
typedef struct DebugBreakpoint { char path[PATH_MAX]; int line; } DebugBreakpoint;
typedef struct RuntimeDebug {
    DebugThread threads[RD_THREADS];
    DebugFrame frames[RD_FRAMES];
    DebugReference refs[RD_REFS];
    DebugSource sources[RD_SOURCES];
    DebugBreakpoint breakpoints[RD_BREAKPOINTS];
    unsigned frame_count, ref_count, breakpoint_count;
    int next_thread, next_frame, next_ref, next_source;
    int step_depth, step_line;
    lua_State *step_co;
    char step_path[PATH_MAX];
    bool in_poll, had_connection;
} RuntimeDebug;
typedef struct DebugValue {
    /* Even 200 rows of all-binary strings remain under a 1MiB JSON body
     * after worst-case six-byte JSON escaping. */
    char name[192], value[384], type[32];
    int reference;
} DebugValue;

static RuntimeDebug *runtime_debug_data(Runtime *rt) {
    return rt->debugger ? ws_debugger_extension(rt->debugger, sizeof(RuntimeDebug)) : NULL;
}
static void rd_string(lua_State *L, const char *key, const char *text) {
    lua_pushstring(L, text); lua_setfield(L, -2, key);
}
static void rd_integer(lua_State *L, const char *key, lua_Integer value) {
    lua_pushinteger(L, value); lua_setfield(L, -2, key);
}
static void rd_boolean(lua_State *L, const char *key, bool value) {
    lua_pushboolean(L, value); lua_setfield(L, -2, key);
}
static void rd_array(lua_State *L) { lua_newtable(L); rd_boolean(L, "__array", true); }
static lua_Integer rd_argument(lua_State *L, int args, const char *name, lua_Integer fallback) {
    lua_getfield(L, args, name);
    lua_Integer value = lua_isnil(L, -1) ? fallback : luaL_checkinteger(L, -1);
    if (value < INT_MIN || value > INT_MAX) luaL_error(L, "DAP_INTEGER_RANGE");
    lua_pop(L, 1); return value;
}
static int rd_next_id(int *counter) {
    if (*counter >= INT_MAX - 1) return 0;
    return ++*counter;
}

static DebugThread *rd_thread(RuntimeDebug *d, lua_State *co) {
    for (unsigned i = 0; i < RD_THREADS; ++i) if (d->threads[i].co == co) return &d->threads[i];
    return NULL;
}
static DebugThread *rd_thread_id(RuntimeDebug *d, int id) {
    for (unsigned i = 0; i < RD_THREADS; ++i) if (d->threads[i].co && d->threads[i].id == id) return &d->threads[i];
    return NULL;
}
/* A weak registry entry is the liveness authority for ordinary Lua coroutines.
 * Native pointer metadata never keeps a coroutine alive and is never
 * dereferenced until its key is found in this live table. */
static bool rd_live(DebugThread *thread) {
    Module *m = thread->module;
    if (!m || !m->L || !thread->co) return false;
    lua_State *L = m->L; int top = lua_gettop(L); bool found = false;
    if (!lua_checkstack(L, 8)) return false;
    lua_rawgetp(L, LUA_REGISTRYINDEX, &observed_coroutines_key);
    if (lua_istable(L, -1)) {
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            if (lua_tothread(L, -2) == thread->co) { found = true; break; }
            lua_pop(L, 1);
        }
    }
    lua_settop(L, top);
    return found;
}
static void rd_prune(RuntimeDebug *d) {
    for (unsigned i = 0; i < RD_THREADS; ++i)
        if (d->threads[i].co && !rd_live(&d->threads[i])) memset(&d->threads[i], 0, sizeof d->threads[i]);
}

static void runtime_debug_observe_coroutine(Module *m, lua_State *co, uint64_t task_id) {
    if (!ws_debugger_connected(m->rt->debugger)) return;
    RuntimeDebug *d = runtime_debug_data(m->rt);
    if (!d) return;
    /* This call is only made within bootstrap/create-thread's existing pcall.
     * Subsequent debug reads use at most 16 additional business stack slots. */
    if (!lua_checkstack(co, 32)) return;
    DebugThread *thread = rd_thread(d, co);
    if (!thread) {
        for (unsigned i = 0; i < RD_THREADS; ++i) if (!d->threads[i].co) { thread = &d->threads[i]; break; }
    }
    if (!thread) { rd_prune(d); for (unsigned i = 0; i < RD_THREADS; ++i) if (!d->threads[i].co) { thread = &d->threads[i]; break; } }
    if (!thread) return; /* extra coroutines run normally, bounded debugger */
    /* A reused pointer gets a fresh thread identity in observe; the existing
     * root/managed thread is only observed once per lifetime. */
    thread->co = co; thread->module = m; thread->task = task_id;
    thread->id = rd_next_id(&d->next_thread);
    d->had_connection = true;
}

static void runtime_debug_vm_close(Module *m) {
    RuntimeDebug *d = runtime_debug_data(m->rt); if (!d) return;
    for (unsigned i = 0; i < RD_THREADS; ++i) if (d->threads[i].module == m) memset(&d->threads[i], 0, sizeof d->threads[i]);
    for (unsigned i = 0; i < RD_SOURCES; ++i) if (d->sources[i].module == m) memset(&d->sources[i], 0, sizeof d->sources[i]);
    d->frame_count = d->ref_count = 0;
    if (d->step_co && !rd_thread(d, d->step_co)) d->step_co = NULL;
}

static const char *rd_relative(Module *m, const char *tag) {
    return tag ? ws_loader_source_path(m->loader, tag) : NULL;
}
static DebugSource *rd_source(RuntimeDebug *d, Module *m, const char *relative, bool original) {
    if (!relative) return NULL;
    for (unsigned i = 0; i < RD_SOURCES; ++i)
        if (d->sources[i].loader == m->loader && d->sources[i].original == original && !strcmp(d->sources[i].path, relative)) return &d->sources[i];
    for (unsigned i = 0; i < RD_SOURCES; ++i) if (!d->sources[i].loader) {
        DebugSource *source = &d->sources[i];
        source->module = m; source->loader = m->loader; source->original = original; source->id = rd_next_id(&d->next_source);
        snprintf(source->path, sizeof source->path, "%s", relative); return source;
    }
    return NULL;
}
static void rd_push_source(lua_State *L, RuntimeDebug *d, Module *m, const char *relative, bool original) {
    DebugSource *source = rd_source(d, m, relative, original);
    const WsLoaderLibrarySource *library = ws_lualib_source_lookup(relative, NULL);
    bool embedded = library && relative && !strcmp(relative, library->chunk_tag);
    bool admin_source = relative && !strncmp(relative, "=ws.admin/", 10);
    lua_newtable(L);
    const char *display = original ? ws_loader_display_path(m->loader, relative) : NULL;
    const char *name = embedded ? (original ? library->path : library->executable_path) :
                                 display ? display : relative ? relative : "native";
    rd_string(L, "name", name);
    if (relative && !embedded && !admin_source) {
        if (display) rd_string(L, "path", display);
        else {
            /* source_path can preserve an exact captured tag when a legal
             * relative path resembles an embedded-library tag. Resolve its
             * real project executable instead of joining the tag to root. */
            const char *execution = ws_loader_executable_path(m->loader, relative);
            if (execution) {
                char path[PATH_MAX];
                int n = snprintf(path, sizeof path, "%s/%s", ws_loader_root(m->loader), execution);
                if (n > 0 && (size_t)n < sizeof path) rd_string(L, "path", path);
            }
        }
    }
    if (source) rd_integer(L, "sourceReference", source->id);
    /* Embedded sources have a virtual name and sourceReference only. A fake
     * project path could select an unrelated current file in the editor. */
    rd_string(L, "origin", admin_source ? "ws immutable management source / ws-source-map-v1" : embedded ?
        (original && library->lines ? "ws immutable embedded original source / ws-source-map-v1" : "ws immutable embedded library source") :
        (original && ws_loader_has_source_map(m->loader, relative) ? "ws immutable original source / ws-source-map-v1" : "ws immutable VM source capture"));
}

static DebugReference *rd_reference(RuntimeDebug *d, int id) {
    for (unsigned i = 0; i < d->ref_count; ++i) if (d->refs[i].id == id) return &d->refs[i];
    return NULL;
}
static DebugReference *rd_add_ref(RuntimeDebug *d, lua_State *co, Module *m, int kind, int level, int slot, int parent, const DebugKey *key) {
    if (d->ref_count >= RD_REFS || d->next_ref >= INT_MAX - 1) return NULL;
    DebugReference *r = &d->refs[d->ref_count++]; memset(r, 0, sizeof *r);
    r->co = co; r->module = m; r->kind = kind; r->level = level; r->slot = slot; r->parent = parent;
    r->id = rd_next_id(&d->next_ref); if (key) r->key = *key;
    return r;
}
static void rd_key(lua_State *co, int index, DebugKey *key) {
    memset(key, 0, sizeof *key); key->type = lua_type(co, index); key->usable = true;
    switch (key->type) {
        case LUA_TSTRING: {
            const char *s = lua_tolstring(co, index, &key->length);
            if (key->length > sizeof key->string) key->usable = false;
            else memcpy(key->string, s, key->length);
            break;
        }
        case LUA_TNUMBER:
            key->integral = lua_isinteger(co, index);
            key->integer = lua_tointeger(co, index); key->number = lua_tonumber(co, index); break;
        case LUA_TBOOLEAN: key->integer = lua_toboolean(co, index); break;
        default: key->pointer = lua_topointer(co, index); break;
    }
}
static bool rd_key_equal(lua_State *co, int index, const DebugKey *key) {
    if (lua_type(co, index) != key->type) return false;
    switch (key->type) {
        case LUA_TSTRING: {
            size_t n; const char *s = lua_tolstring(co, index, &n);
            return n == key->length && !memcmp(s, key->string, n);
        }
        case LUA_TNUMBER:
            return key->integral ? lua_isinteger(co, index) && lua_tointeger(co, index) == key->integer : lua_tonumber(co, index) == key->number;
        case LUA_TBOOLEAN: return lua_toboolean(co, index) == key->integer;
        default: return lua_topointer(co, index) == key->pointer;
    }
}
/* Push one existing value onto its business coroutine, or leave unchanged. */
static bool rd_resolve(RuntimeDebug *d, DebugReference *r, unsigned depth) {
    if (depth > 12) return false;
    lua_State *co = r->co; int top = lua_gettop(co); lua_Debug ar;
    if (!lua_checkstack(co, 16)) return false;
    if (r->kind == 3) { lua_pushglobaltable(co); return true; }
    if (r->kind == 4 || r->kind == 5) {
        if (!lua_getstack(co, r->level, &ar)) return false;
        if (r->kind == 4) {
            if (!lua_getlocal(co, &ar, r->slot)) return false;
        } else {
            if (!lua_getinfo(co, "f", &ar)) return false;
            if (!lua_getupvalue(co, -1, r->slot)) { lua_settop(co, top); return false; }
            lua_remove(co, -2);
        }
        return true;
    }
    if (r->kind == 6 && r->parent >= 0 && (unsigned)r->parent < d->ref_count && r->key.usable) {
        if (!rd_resolve(d, &d->refs[r->parent], depth+1)) return false;
        if (!lua_istable(co, -1)) { lua_settop(co, top); return false; }
        lua_pushnil(co);
        unsigned visited = 0;
        while (lua_next(co, -2)) {
            if (rd_key_equal(co, -2, &r->key)) {
                lua_replace(co, top+1); lua_settop(co, top+1); return true;
            }
            lua_pop(co, 1);
            if (++visited >= 10000) break;
        }
        lua_settop(co, top);
    }
    return false;
}

static void rd_format(lua_State *co, int index, char *out, size_t size) {
    int type = lua_type(co, index);
    if (type == LUA_TSTRING) {
        size_t n; const unsigned char *s = (const unsigned char *)lua_tolstring(co, index, &n);
        size_t at = 0; if (size > 1) out[at++] = '"';
        for (size_t i = 0; i < n && at+6 < size; ++i) {
            unsigned char c = s[i];
            if (c == '\n' || c == '\r' || c == '\t' || c == '"' || c == '\\') {
                out[at++] = '\\'; out[at++] = c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't' : (char)c;
            } else if (c < 32 || c == 127) { snprintf(out+at, size-at, "\\x%02x", c); at += 4; }
            else out[at++] = (char)c;
        }
        if (n > size/2 && at+4 < size) { memcpy(out+at, "...", 3); at += 3; }
        if (at+1 < size) out[at++] = '"'; out[at] = 0;
    } else if (type == LUA_TNUMBER) {
        if (lua_isinteger(co, index)) snprintf(out, size, "%lld", (long long)lua_tointeger(co, index));
        else snprintf(out, size, "%.17g", (double)lua_tonumber(co, index));
    } else if (type == LUA_TBOOLEAN) snprintf(out, size, "%s", lua_toboolean(co, index) ? "true" : "false");
    else if (type == LUA_TNIL) snprintf(out, size, "nil");
    else snprintf(out, size, "%s: %p", lua_typename(co, type), lua_topointer(co, index));
}
static void rd_value(lua_State *co, int index, DebugValue *out) {
    snprintf(out->type, sizeof out->type, "%s", lua_typename(co, lua_type(co, index)));
    rd_format(co, index, out->value, sizeof out->value);
}
static bool rd_expandable(lua_State *co, int index) { return lua_istable(co, index); }

static int rd_threads(Runtime *rt, lua_State *L, RuntimeDebug *d) {
    (void)rt; rd_prune(d); lua_newtable(L); rd_array(L); unsigned n = 0;
    for (unsigned i = 0; i < RD_THREADS; ++i) {
        DebugThread *thread = &d->threads[i]; if (!thread->co || thread->id <= 0) continue;
        lua_newtable(L); rd_integer(L, "id", thread->id);
        char name[192]; snprintf(name, sizeof name, "%s / task %llu / co %d", thread->module->name, (unsigned long long)thread->task, thread->id);
        rd_string(L, "name", name); lua_rawseti(L, -2, ++n);
    }
    lua_setfield(L, -2, "threads"); return 1;
}
static int rd_stack(Runtime *rt, lua_State *L, RuntimeDebug *d, int args) {
    (void)rt;
    DebugThread *thread = rd_thread_id(d, (int)rd_argument(L, args, "threadId", 0));
    if (!thread || !rd_live(thread)) return luaL_error(L, "INVALID_THREAD");
    int start = (int)rd_argument(L, args, "startFrame", 0);
    int levels = (int)rd_argument(L, args, "levels", 100);
    if (start < 0 || start > 10000 || levels < 0 || levels > RD_FRAMES) return luaL_error(L, "STACK_LIMIT");
    if (!levels) levels = 100;
    lua_newtable(L); rd_array(L); unsigned n = 0;
    lua_State *co = thread->co; int total = 0; lua_Debug ar;
    for (int level = 0; level < 10000 && lua_getstack(co, level, &ar); ++level) {
        total = level+1;
        if (level < start || n >= (unsigned)levels) continue;
        if (!lua_getinfo(co, "nSlt", &ar)) continue;
        DebugFrame *frame = NULL;
        for (unsigned f = 0; f < d->frame_count; ++f)
            if (d->frames[f].co == co && d->frames[f].level == level) { frame = &d->frames[f]; break; }
        if (!frame && d->frame_count < RD_FRAMES) {
            frame = &d->frames[d->frame_count++];
            *frame = (DebugFrame){co, thread->module, rd_next_id(&d->next_frame), level};
        }
        if (!frame) break;
        lua_newtable(L); rd_integer(L, "id", frame->id);
        rd_string(L, "name", ar.name ? ar.name : ar.what && !strcmp(ar.what, "main") ? "<module>" : "<anonymous>");
        const char *relative = rd_relative(thread->module, ar.source);
        int mapped = relative ? ws_loader_display_line(thread->module->loader, relative, ar.currentline) : 0;
        bool original = relative && (mapped > 0 || !ws_loader_has_source_map(thread->module->loader, relative));
        if (relative) { rd_push_source(L, d, thread->module, relative, original); lua_setfield(L, -2, "source"); }
        rd_integer(L, "line", original && mapped > 0 ? mapped : ar.currentline > 0 ? ar.currentline : 1); rd_integer(L, "column", 1);
        if (!relative || !original) rd_string(L, "presentationHint", "subtle");
        lua_rawseti(L, -2, ++n);
    }
    lua_setfield(L, -2, "stackFrames"); rd_integer(L, "totalFrames", total); return 1;
}
static int rd_scopes(lua_State *L, RuntimeDebug *d, int args) {
    int id = (int)rd_argument(L, args, "frameId", 0); DebugFrame *frame = NULL;
    for (unsigned i = 0; i < d->frame_count; ++i) if (d->frames[i].id == id) { frame = &d->frames[i]; break; }
    if (!frame) return luaL_error(L, "STALE_FRAME");
    lua_newtable(L); rd_array(L);
    const char *names[] = {"Locals", "Upvalues", "Globals"};
    for (int kind = 1; kind <= 3; ++kind) {
        DebugReference *ref = rd_add_ref(d, frame->co, frame->module, kind, frame->level, 0, -1, NULL);
        if (!ref) return luaL_error(L, "VARIABLE_REFERENCE_LIMIT");
        lua_newtable(L); rd_string(L, "name", names[kind-1]); rd_integer(L, "variablesReference", ref->id);
        rd_boolean(L, "expensive", kind == 3); lua_rawseti(L, -2, kind);
    }
    lua_setfield(L, -2, "scopes"); return 1;
}

static bool rd_shadowed_local(lua_State *co,lua_Debug *frame,int slot,const char *name) {
    for(int next=slot+1;next<=10000;next++){
        const char *later=lua_getlocal(co,frame,next);if(!later)return false;
        bool same=!strcmp(later,name);lua_pop(co,1);if(same)return true;
    }return false;
}

static int rd_variables(lua_State *L, RuntimeDebug *d, int args) {
    int id = (int)rd_argument(L, args, "variablesReference", 0);
    DebugReference *r = rd_reference(d, id);
    if (!r) return luaL_error(L, "STALE_VARIABLE_REFERENCE");
    lua_Integer start_arg = rd_argument(L, args, "start", 0), count_arg = rd_argument(L, args, "count", RD_PAGE);
    if (start_arg < 0 || start_arg > 10000 || count_arg < 0 || count_arg > RD_PAGE) return luaL_error(L, "VARIABLE_PAGE_LIMIT");
    unsigned start = (unsigned)start_arg, limit = count_arg ? (unsigned)count_arg : RD_PAGE;
    DebugValue values[RD_PAGE]; memset(values, 0, sizeof values); unsigned count = 0, seen = 0;
    lua_State *co = r->co; int top = lua_gettop(co); lua_Debug ar;
    if (!lua_checkstack(co, 16)) return luaL_error(L, "DEBUG_STACK_RESERVE_FAILED");
    if (r->kind == 1 || r->kind == 2) {
        bool valid = lua_getstack(co, r->level, &ar) != 0;
        if (valid && r->kind == 2) valid = lua_getinfo(co, "f", &ar) != 0;
        bool ws_source = false;const char *tag=NULL;int generated_line=0;
        if(valid){lua_Debug location;if(lua_getstack(co,r->level,&location)&&lua_getinfo(co,"Sl",&location)){
            tag=location.source;generated_line=location.currentline;
            ws_source=ws_loader_has_source_map(r->module->loader,tag)!=0;
        }}
        if (valid) for (int slot = 1; slot <= 10000 && count < limit; ++slot) {
            const char *name = r->kind == 1 ? lua_getlocal(co, &ar, slot) : lua_getupvalue(co, -1, slot);
            if (!name) break;
            if(ws_source&&(name[0]=='('||ws_loader_compiler_binding(r->module->loader,tag,generated_line,name)||
               (r->kind==1&&rd_shadowed_local(co,&ar,slot,name)))){lua_pop(co,1);continue;}
            if (seen++ >= start) {
                DebugValue *value = &values[count++]; snprintf(value->name, sizeof value->name, "%s", name);
                rd_value(co, -1, value);
                if (rd_expandable(co, -1)) {
                    DebugReference *child = rd_add_ref(d, co, r->module, r->kind == 1 ? 4 : 5, r->level, slot, -1, NULL);
                    value->reference = child ? child->id : 0;
                }
            }
            lua_pop(co, 1);
        }
    } else if (rd_resolve(d, r, 0) && lua_istable(co, -1)) {
        lua_pushnil(co);
        while (count < limit && seen < 10000 && lua_next(co, -2)) {
            if (seen++ >= start) {
                DebugValue *value = &values[count++];
                if (lua_type(co, -2) == LUA_TSTRING) {
                    size_t n; const char *name = lua_tolstring(co, -2, &n);
                    snprintf(value->name, sizeof value->name, "%.*s", (int)(n < sizeof value->name-1 ? n : sizeof value->name-1), name);
                } else rd_format(co, -2, value->name, sizeof value->name);
                rd_value(co, -1, value);
                if (rd_expandable(co, -1)) {
                    DebugKey key; rd_key(co, -2, &key);
                    if (key.usable) {
                        DebugReference *child = rd_add_ref(d, co, r->module, 6, r->level, 0, (int)(r-d->refs), &key);
                        value->reference = child ? child->id : 0;
                    }
                }
            }
            lua_pop(co, 1);
        }
    }
    lua_settop(co, top);
    /* Control-state allocations start only after the business stack is fully
     * restored. A control OOM cannot strand values on a business coroutine. */
    lua_newtable(L); rd_array(L);
    for (unsigned i = 0; i < count; ++i) {
        lua_newtable(L); rd_string(L, "name", values[i].name); rd_string(L, "value", values[i].value);
        rd_string(L, "type", values[i].type); rd_integer(L, "variablesReference", values[i].reference);
        lua_newtable(L); rd_array(L); lua_pushliteral(L, "readOnly"); lua_rawseti(L, -2, 1);
        lua_setfield(L, -2, "attributes"); lua_setfield(L, -2, "presentationHint");
        lua_rawseti(L, -2, i+1);
    }
    lua_setfield(L, -2, "variables"); return 1;
}

static bool rd_normalize(Runtime *rt, const char *input, char *out, size_t capacity) {
    if (!input || !*input) return false;
    for (Module *m = rt->modules; m; m = m->next) if (m->L && m->loader) {
        const char *live = ws_loader_display_path(m->loader, input);
        if (live && strlen(live) < capacity) { snprintf(out, capacity, "%s", live); return true; }
    }
    const char *captured = ws_loader_display_path(rt->debug_sources, input);
    if (captured && strlen(captured) < capacity) { snprintf(out, capacity, "%s", captured); return true; }
    const char *relative = input;
    size_t root = strlen(rt->source_root);
    if (*relative == '/') {
        if (strncmp(relative, rt->source_root, root) || relative[root] != '/') return false;
        relative += root+1;
    }
    if (strlen(relative) >= capacity || strchr(relative, '\\')) return false;
    /* Source paths are root-relative canonical captures. Accept ./ but reject
     * traversal and empty segments; no reads from the current filesystem. */
    while (!strncmp(relative, "./", 2)) relative += 2;
    if (!*relative) return false;
    for (const char *p = relative; *p;) {
        const char *slash = strchr(p, '/'); size_t n = slash ? (size_t)(slash-p) : strlen(p);
        if (!n || (n == 1 && p[0] == '.') || (n == 2 && !memcmp(p, "..", 2))) return false;
        p += n; if (*p) ++p;
    }
    int n=snprintf(out, capacity, "%s/%s", rt->source_root, relative); return n>0&&(size_t)n<capacity;
}
static bool rd_live_line_exists(Runtime *rt, const char *path, int line) {
    bool known = false;
    for (Module *m = rt->modules; m; m = m->next) if (m->L && m->loader) {
        if (ws_loader_display_path(m->loader, path)) {
            known = true;
            const char *owner=ws_loader_source_owner(m->loader,path);
            if ((!owner || !strcmp(owner,m->def->name)) && ws_loader_source_line_exists(m->loader, path, line)) return true;
        }
    }
    return !known && (!rt->debug_sources || ws_loader_source_line_exists(rt->debug_sources, path, line));
}
static int rd_breakpoints(Runtime *rt, lua_State *L, RuntimeDebug *d, int args) {
    lua_getfield(L, args, "source"); luaL_checktype(L, -1, LUA_TTABLE);
    lua_getfield(L, -1, "path"); const char *path = luaL_checkstring(L, -1);
    char relative[PATH_MAX];
    if (strlen(path) != lua_rawlen(L, -1) || !rd_normalize(rt, path, relative, sizeof relative)) return luaL_error(L, "SOURCE_OUTSIDE_ROOT");
    lua_pop(L, 2);
    lua_getfield(L, args, "breakpoints");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); }
    luaL_checktype(L, -1, LUA_TTABLE); int list = lua_gettop(L);
    size_t length = lua_rawlen(L, list);
    if (length > RD_BREAKPOINTS) return luaL_error(L, "BREAKPOINT_LIMIT");
    unsigned kept = 0;
    for (unsigned i = 0; i < d->breakpoint_count; ++i)
        if (strcmp(d->breakpoints[i].path, relative)) ++kept;
    if (kept + length > RD_BREAKPOINTS) return luaL_error(L, "BREAKPOINT_LIMIT");
    /* Validate every entry before replacing this source's breakpoint set. */
    for (size_t i = 1; i <= length; ++i) {
        lua_rawgeti(L, list, (lua_Integer)i); luaL_checktype(L, -1, LUA_TTABLE);
        lua_Integer line = rd_argument(L, lua_gettop(L), "line", 0);
        if (line <= 0 || line > INT_MAX) return luaL_error(L, "INVALID_BREAKPOINT_LINE");
        lua_pop(L, 1);
    }
    /* All potentially failing validation/allocation precedes native commit. */
    unsigned old_count = d->breakpoint_count;
    lua_newtable(L); rd_array(L);
    unsigned candidate_count = 0;
    int candidates[RD_BREAKPOINTS];
    for (size_t i = 1; i <= length; ++i) {
        lua_rawgeti(L, list, (lua_Integer)i); int item = lua_gettop(L);
        int line = (int)rd_argument(L, item, "line", 0); bool supported = true;
        const char *unsupported[] = {"condition", "hitCondition", "logMessage"};
        for (unsigned k = 0; k < 3; ++k) {
            lua_getfield(L, item, unsupported[k]);
            if (!lua_isnil(L, -1) && (!lua_isstring(L, -1) || lua_rawlen(L, -1))) supported = false;
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        bool mapped = rd_live_line_exists(rt, relative, line);
        if (supported && mapped) candidates[candidate_count++] = line;
        lua_newtable(L); rd_boolean(L, "verified", supported && mapped); rd_integer(L, "line", line);
        if (!supported) rd_string(L, "message", "Conditions, hit counts and logpoints are not supported");
        else if (!mapped) rd_string(L, "message", "No captured executable source mapping for this line");
        lua_rawseti(L, -2, (lua_Integer)i);
    }
    lua_setfield(L, -2, "breakpoints");
    kept = 0;
    for (unsigned i = 0; i < old_count; ++i)
        if (strcmp(d->breakpoints[i].path, relative)) d->breakpoints[kept++] = d->breakpoints[i];
    for (unsigned i = 0; i < candidate_count; ++i) {
        DebugBreakpoint *bp = &d->breakpoints[kept++];
        snprintf(bp->path, sizeof bp->path, "%s", relative); bp->line = candidates[i];
    }
    d->breakpoint_count = kept;
    return 1;
}
static bool rd_source_utf8(const unsigned char *p,size_t size) {
    for(size_t i=0;i<size;){unsigned char c=p[i];if(c<128){i++;continue;}
        size_t n=c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;
        if(!n||n>size-i)return false;for(size_t k=1;k<n;k++)if(p[i+k]<128||p[i+k]>191)return false;
        unsigned char b=p[i+1];if((c==0xe0&&b<0xa0)||(c==0xed&&b>=0xa0)||(c==0xf0&&b<0x90)||(c==0xf4&&b>=0x90))return false;
        i+=n;
    }return true;
}
static int rd_source_request(lua_State *L, RuntimeDebug *d, int args) {
    int id = (int)rd_argument(L, args, "sourceReference", 0);
    DebugSource *source = NULL;
    for (unsigned i = 0; i < RD_SOURCES; ++i) if (d->sources[i].loader && d->sources[i].id == id) { source = &d->sources[i]; break; }
    if (!source || source->module->loader != source->loader) return luaL_error(L, "STALE_SOURCE_REFERENCE");
    size_t length; const char *content = source->original ? ws_loader_display_content(source->loader, source->path, &length) : ws_loader_source_content(source->loader, source->path, &length);
    if (!content) return luaL_error(L, "SOURCE_NOT_CAPTURED");
    if (length > 512u*1024u) return luaL_error(L, "SOURCE_CONTENT_LIMIT");
    if (!rd_source_utf8((const unsigned char *)content,length)) return luaL_error(L,"SOURCE_CONTENT_ENCODING: debugger source text must be UTF-8");
    lua_newtable(L); lua_pushlstring(L, content, length); lua_setfield(L, -2, "content");
    rd_string(L, "mimeType", source->original && ws_loader_has_source_map(source->loader, source->path) ? "text/x-ws" : "text/x-lua"); return 1;
}
static int runtime_debug_request(void *context, lua_State *L, const char *command, int args) {
    Runtime *rt = context; RuntimeDebug *d = runtime_debug_data(rt);
    if (!d) return luaL_error(L, "DEBUG_OUT_OF_MEMORY");
    if (!strcmp(command, "setBreakpoints")) return rd_breakpoints(rt, L, d, args);
    if (!strcmp(command, "source")) return rd_source_request(L, d, args);
    if (!strcmp(command, "threads")) return rd_threads(rt, L, d);
    if (!ws_debugger_stopped(rt->debugger)) return luaL_error(L, "notStopped");
    if (!strcmp(command, "continue") || !strcmp(command, "next") || !strcmp(command, "stepIn") || !strcmp(command, "stepOut")) {
        DebugThread *thread = rd_thread_id(d, (int)rd_argument(L, args, "threadId", 0));
        if (!thread || !rd_live(thread)) return luaL_error(L, "INVALID_THREAD");
        d->step_co = thread->co;
        lua_Debug frame; d->step_depth = 0;
        while (d->step_depth < 10000 && lua_getstack(thread->co, d->step_depth, &frame)) ++d->step_depth;
        d->step_line=0;d->step_path[0]=0;
        if(lua_getstack(thread->co,0,&frame)&&lua_getinfo(thread->co,"Sl",&frame)){
            const char *path=ws_loader_display_path(thread->module->loader,frame.source);
            if(path)snprintf(d->step_path,sizeof d->step_path,"%s",path);
            d->step_line=ws_loader_display_line(thread->module->loader,frame.source,frame.currentline);
        }
        lua_newtable(L); return 1;
    }
    if (!strcmp(command, "stackTrace")) return rd_stack(rt, L, d, args);
    if (!strcmp(command, "scopes")) return rd_scopes(L, d, args);
    if (!strcmp(command, "variables")) return rd_variables(L, d, args);
    return luaL_error(L, "UNSUPPORTED_REQUEST");
}

static void rd_pause(Runtime *rt, RuntimeDebug *d, DebugThread *thread, const char *reason);
static void runtime_debug_poll(Runtime *rt) {
    RuntimeDebug *d = runtime_debug_data(rt);
    if (!d || d->in_poll) return;
    d->in_poll = true;
    ws_debugger_poll(rt->debugger, rt, runtime_debug_request);
    d->in_poll = false;
    if (d->had_connection && !ws_debugger_connected(rt->debugger)) {
        d->had_connection = false;
        runtime_profile_all(rt, false); /* retire line hooks on detach */
    }
    /* Scheduler polls also service pause while every task is in sleep/RPC.
     * No business coroutine is executing here; pausing starts before timers
     * advance, so the requested wait durations remain intact. */
    if (!rt->diagnostic_depth && ws_debugger_pause_requested(rt->debugger)) {
        for (Task *task = rt->tasks; task; task = task->next) {
            if (!task->co || task->state == T_DONE) continue;
            DebugThread *thread = rd_thread(d, task->co);
            if (thread && rd_live(thread)) { rd_pause(rt, d, thread, "pause"); break; }
        }
    }
}

static int rd_depth(lua_State *co) {
    lua_Debug ar; int n = 0;
    while (n < 10000 && lua_getstack(co, n, &ar)) ++n;
    return n;
}
static void rd_pause(Runtime *rt, RuntimeDebug *d, DebugThread *thread, const char *reason) {
    d->frame_count = d->ref_count = 0;
    uint64_t began = clock_ms();
    ws_debugger_stop(rt->debugger, thread->id, reason);
    while (ws_debugger_stopped(rt->debugger)) {
        runtime_debug_poll(rt);
        runtime_monitor_poll(rt);
        if (ws_debugger_stopped(rt->debugger)) {
            struct timespec delay = {0, 10000000}; (void)nanosleep(&delay, NULL);
        }
    }
    /* The root adjusts the same logical clock used by sleep/RPC/restart. */
    runtime_debug_paused(rt, clock_ms()-began);
    d->frame_count = d->ref_count = 0;
}
static void runtime_debug_hook(Runtime *rt, lua_State *co, lua_Debug *event) {
    if (!ws_debugger_connected(rt->debugger)) return;
    RuntimeDebug *d = runtime_debug_data(rt); if (!d || d->in_poll) return;
    runtime_debug_poll(rt);
    DebugThread *thread = rd_thread(d, co); if (!thread || !thread->id) return;
    const char *reason = ws_debugger_pause_requested(rt->debugger) ? "pause" : NULL;
    if (event->event == LUA_HOOKLINE) {
        lua_getinfo(co, "Sl", event);
        const char *path = ws_loader_display_path(thread->module->loader, event->source);
        int line = ws_loader_display_line(thread->module->loader, event->source, event->currentline);
        if (path && line > 0) {
            for (unsigned i = 0; i < d->breakpoint_count; ++i)
                if (d->breakpoints[i].line == line && !strcmp(d->breakpoints[i].path, path)) { reason = "breakpoint"; break; }
            int step = ws_debugger_step(rt->debugger);
            if (!reason && step && ws_debugger_step_thread(rt->debugger) == thread->id && d->step_co == co) {
                int depth = rd_depth(co);
                bool moved=line!=d->step_line||strcmp(path,d->step_path)||depth!=d->step_depth;
                if (moved && (step == 2 || (step == 1 && depth <= d->step_depth) || (step == 3 && depth < d->step_depth))) reason = "step";
            }
        }
    }
    if (reason) rd_pause(rt, d, thread, reason);
}
static void runtime_debug_task_failed(Task *task, int status) {
    /* Error stacks remain inspectable until normal runtime error handling. No
     * exception breakpoints are advertised; fatal diagnostics belong to the
     * runtime boundary and do not attempt unsafe native-signal recovery. */
    (void)task; (void)status;
}
static void runtime_debug_wait(Runtime *rt) {
    uint64_t began = clock_ms();
    while (ws_debugger_waiting(rt->debugger)) {
        runtime_debug_poll(rt);
        runtime_monitor_poll(rt);
        if (ws_debugger_waiting(rt->debugger)) { struct timespec delay = {0, 10000000}; (void)nanosleep(&delay, NULL); }
    }
    runtime_debug_paused(rt, clock_ms()-began);
}
