/* Private process-wide section cache. Every retained Lua object belongs to
 * its own bounded control state; business states exchange plain wire data. */
#define CONF_REGISTRY_SOURCES 128u
#define CONF_REGISTRY_SECTIONS 1024u
#define CONF_GENERATION_BYTES (64u * 1024u * 1024u)
#define CONF_REGISTRY_BYTES (256u * 1024u * 1024u)
#define CONF_WIRE_BYTES (16u * 1024u * 1024u)
#define CONF_TICKET_MT "ws.conf.registry.ticket"
#define CONF_WIRE_MT "ws.conf.registry.wire"

typedef struct ConfSection {
    struct ConfSection *next;
    size_t length;
    char name[];
} ConfSection;
typedef struct ConfGeneration {
    struct ConfGeneration *next;
    struct ConfSource *reserved_source;
    WsConfRegistry *registry;
    lua_State *L;
    size_t bytes, native_bytes;
    size_t pins;
    bool retired;
    const void *pending_owner;
    uint64_t deadline, instructions;
    int controls, snapshot;
    ConfSection *sections;
} ConfGeneration;
typedef struct ConfSource {
    struct ConfSource *next;
    char path[PATH_MAX];
    uint64_t version, priority;
    ConfGeneration *current;
} ConfSource;
struct WsConfRegistry {
    ConfSource *sources;
    size_t count, allocated;
    uint64_t version;
    bool busy;
    ConfGeneration *generations;
    struct ConfWire *wires;
};
typedef struct ConfTicket {
    WsConfRegistry *registry;
    ConfSource *source;
    ConfGeneration *candidate;
    uint64_t expected, checked_version, source_version, global_version;
    bool owns_source, checked, committed;
} ConfTicket;
typedef struct ConfWire {
    WsPayload input, output;
    WsConfRegistry *registry;
    struct ConfWire *next;
    struct ConfWire **handle;
    size_t charged;
    ConfGeneration *pinned;
    const void *owner;
} ConfWire;
typedef struct ConfControl {
    ConfGeneration *generation;
    ConfWire *wire;
    const char *text, *format, *filename, *section;
    size_t text_length, section_length;
} ConfControl;

static uint64_t conf_clock_ms(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC,&time)!=0) return 0;
    return (uint64_t)time.tv_sec*1000u+(uint64_t)time.tv_nsec/1000000u;
}
static void *conf_control_allocate(void *context, void *pointer, size_t old, size_t size) {
    ConfGeneration *generation=context;
    WsConfRegistry *registry=generation->registry;
    if (!pointer) old=0;
    if (!size) {
        free(pointer);
        generation->bytes-=old;
        registry->allocated-=old;
        return NULL;
    }
    if (size>old && (size-old>CONF_GENERATION_BYTES-generation->bytes-generation->native_bytes ||
                    size-old>CONF_REGISTRY_BYTES-registry->allocated)) return NULL;
    void *result=realloc(pointer,size);
    if (result) {
        generation->bytes=generation->bytes-old+size;
        registry->allocated=registry->allocated-old+size;
    }
    return result;
}
static void conf_control_hook(lua_State *L, lua_Debug *debug) {
    (void)debug;
    ConfGeneration *generation=*(ConfGeneration **)lua_getextraspace(L);
    if (!generation || generation->instructions<2000 || conf_clock_ms()>=generation->deadline)
        luaL_error(L,"CONF_LIMIT: section control execution budget exceeded");
    generation->instructions-=2000;
}
static int conf_control_call(ConfGeneration *generation, lua_CFunction function,
                             ConfControl *operation, char *error, size_t capacity) {
    lua_State *L=generation->L;
    lua_settop(L,0);
    generation->deadline=conf_clock_ms()+1000u;
    generation->instructions=20000000u;
    lua_sethook(L,conf_control_hook,LUA_MASKCOUNT,2000);
    lua_pushcfunction(L,function); lua_pushlightuserdata(L,operation);
    int status=lua_pcall(L,1,0,0);
    lua_sethook(L,NULL,0,0);
    if (status!=LUA_OK) {
        const char *message=lua_type(L,-1)==LUA_TSTRING ? lua_tostring(L,-1) :
                            "CONF_CONTROL: non-string control error";
        snprintf(error,capacity,"%s",message);
    }
    lua_settop(L,0);
    /* Only private parser guards have finalizers in this state. Drop each
     * operation's plain defaults/result temporaries rather than retaining a
     * high-water mark in every source's independent cache VM. */
    lua_gc(L,LUA_GCCOLLECT);
    return status==LUA_OK;
}
static void conf_generation_destroy(ConfGeneration *generation) {
    if (!generation) return;
    if (generation->L) lua_close(generation->L);
    ConfSection *section=generation->sections;
    while (section) { ConfSection *next=section->next; free(section); section=next; }
    generation->registry->allocated-=generation->native_bytes;
    ConfGeneration **slot=&generation->registry->generations;
    while (*slot && *slot!=generation) slot=&(*slot)->next;
    if (*slot) *slot=generation->next;
    free(generation->reserved_source);
    free(generation);
}
static void conf_registry_sweep(WsConfRegistry *registry) {
    ConfGeneration *generation=registry->generations;
    while (generation) {
        ConfGeneration *next=generation->next;
        if (generation->retired && !generation->pins) conf_generation_destroy(generation);
        generation=next;
    }
}
WsConfRegistry *ws_conf_registry_create(void) { return calloc(1,sizeof(WsConfRegistry)); }
void ws_conf_registry_destroy(WsConfRegistry *registry) {
    if (!registry) return;
    ConfSource *source=registry->sources;
    while (source) {
        ConfSource *next=source->next;
        conf_generation_destroy(source->current); free(source); source=next;
    }
    while (registry->generations) conf_generation_destroy(registry->generations);
    while (registry->wires) {
        ConfWire *wire=registry->wires; registry->wires=wire->next;
        registry->allocated-=wire->charged;
        ws_payload_clear(&wire->input); ws_payload_clear(&wire->output); free(wire);
    }
    free(registry);
}
static void conf_wire_dispose(ConfWire *wire, bool handle_alive) {
    if (!wire) return;
    ConfWire **slot=&wire->registry->wires;
    while (*slot && *slot!=wire) slot=&(*slot)->next;
    if (*slot) *slot=wire->next;
    ws_payload_clear(&wire->input); ws_payload_clear(&wire->output);
    wire->registry->allocated-=wire->charged;
    if (wire->pinned) --wire->pinned->pins;
    if (handle_alive) *wire->handle=NULL;
    free(wire);
}
static void conf_wire_destroy(ConfWire *wire) { conf_wire_dispose(wire,true); }
void ws_conf_registry_release_vm(WsConfRegistry *registry, const void *identity) {
    if (!registry || !identity) return;
    ConfWire *wire=registry->wires;
    while (wire) {
        ConfWire *next=wire->next;
        if (wire->owner==identity) conf_wire_dispose(wire,false);
        wire=next;
    }
    ConfGeneration *generation=registry->generations;
    while (generation) {
        ConfGeneration *next=generation->next;
        if (generation->pending_owner==identity) conf_generation_destroy(generation);
        generation=next;
    }
    conf_registry_sweep(registry);
}
static int conf_wire_close(lua_State *L) {
    ConfWire **handle=lua_touserdata(L,1);
    if (handle) conf_wire_destroy(*handle);
    return 0;
}
static ConfWire *conf_wire(lua_State *L, WsConfRegistry *registry) {
    ConfWire **handle=lua_newuserdatauv(L,sizeof(*handle),0);
    *handle=NULL;
    if (luaL_newmetatable(L,CONF_WIRE_MT)) {
        lua_pushcfunction(L,conf_wire_close); lua_setfield(L,-2,"__gc");
        lua_pushcfunction(L,conf_wire_close); lua_setfield(L,-2,"__close");
    }
    lua_setmetatable(L,-2);
    ConfWire *wire=calloc(1,sizeof(*wire));
    if (!wire) luaL_error(L,"CONF_MEMORY: cannot allocate section transfer guard");
    wire->registry=registry; wire->handle=handle;
    wire->owner=lua_topointer(L,LUA_REGISTRYINDEX);
    wire->next=registry->wires; registry->wires=wire;
    *handle=wire;
    return wire;
}
static bool conf_wire_account(ConfWire *wire) {
    size_t bytes=wire->input.capacity+wire->output.capacity;
    if (bytes<=wire->charged) return true;
    size_t extra=bytes-wire->charged;
    if (extra>CONF_REGISTRY_BYTES-wire->registry->allocated) return false;
    wire->registry->allocated+=extra; wire->charged=bytes;
    return true;
}
static int conf_ticket_close(lua_State *L) {
    ConfTicket *ticket=lua_touserdata(L,1);
    if (ticket) {
        conf_generation_destroy(ticket->candidate); ticket->candidate=NULL;
        if (ticket->owns_source) { ticket->source=NULL; ticket->owns_source=false; }
    }
    return 0;
}
static ConfTicket *conf_ticket(lua_State *L) {
    ConfTicket *ticket=lua_newuserdatauv(L,sizeof(*ticket),0);
    memset(ticket,0,sizeof(*ticket));
    if (luaL_newmetatable(L,CONF_TICKET_MT)) {
        lua_pushcfunction(L,conf_ticket_close); lua_setfield(L,-2,"__gc");
        lua_pushcfunction(L,conf_ticket_close); lua_setfield(L,-2,"__close");
    }
    lua_setmetatable(L,-2);
    return ticket;
}
static ConfSource *conf_find_source(WsConfRegistry *registry, const char *path) {
    for (ConfSource *source=registry->sources;source;source=source->next)
        if (!strcmp(source->path,path)) return source;
    return NULL;
}
static bool conf_source_path(const ConfBinding *binding, const char *input,
                             char *result, char *error, size_t capacity) {
    char joined[PATH_MAX], parent[PATH_MAX], actual[PATH_MAX];
    int length=snprintf(joined,sizeof joined,"%s%s%s",input[0]=='/'?"":binding->directory,
                        input[0]=='/'?"":"/",input);
    if (length<0 || (size_t)length>=sizeof joined) {
        snprintf(error,capacity,"CONF_ARGUMENT: configuration path is too long"); return false;
    }
    char *slash=strrchr(joined,'/');
    if (!slash || !slash[1] || !strcmp(slash+1,".") || !strcmp(slash+1,"..")) {
        snprintf(error,capacity,"CONF_ARGUMENT: configuration path must name a file"); return false;
    }
    size_t parent_length=(size_t)(slash-joined);
    if (!parent_length) parent_length=1;
    memcpy(parent,joined,parent_length); parent[parent_length]=0;
    if (!realpath(parent,actual)) { io_error(error,capacity,"resolve configuration parent"); return false; }
    length=snprintf(result,PATH_MAX,"%s%s%s",actual,!strcmp(actual,"/")?"":"/",slash+1);
    if (length<0 || length>=PATH_MAX) {
        snprintf(error,capacity,"CONF_ARGUMENT: configuration path is too long"); return false;
    }
    return true;
}
static int conf_control_initialize(lua_State *L) {
    ConfControl *operation=lua_touserdata(L,1);
    ConfGeneration *generation=operation->generation;
    luaL_requiref(L,LUA_GNAME,luaopen_base,1); lua_pop(L,1);
    luaL_requiref(L,LUA_TABLIBNAME,luaopen_table,1); lua_pop(L,1);
    luaL_requiref(L,LUA_STRLIBNAME,luaopen_string,1); lua_pop(L,1);
    luaL_requiref(L,LUA_MATHLIBNAME,luaopen_math,1); lua_pop(L,1);
    int base=lua_gettop(L);
    lua_newtable(L); lua_newtable(L); lua_newtable(L);
    conf_push_factory(L,"/",NULL,NULL,NULL,base+1,base+2,base+3,2);
    luaL_checktype(L,-1,LUA_TTABLE);
    generation->controls=luaL_ref(L,LUA_REGISTRYINDEX);
    return 0;
}
static int conf_control_capture(lua_State *L) {
    ConfControl *operation=lua_touserdata(L,1);
    ConfGeneration *generation=operation->generation;
    lua_rawgeti(L,LUA_REGISTRYINDEX,generation->controls);
    lua_getfield(L,-1,"capture");
    lua_pushlstring(L,operation->text,operation->text_length);
    lua_pushstring(L,operation->format); lua_pushstring(L,operation->filename);
    ws_payload_decode(L,&operation->wire->input);
    lua_call(L,5,1);
    luaL_checktype(L,-1,LUA_TTABLE);
    int snapshot=lua_gettop(L);
    lua_pushliteral(L,"sections"); lua_rawget(L,snapshot); luaL_checktype(L,-1,LUA_TTABLE);
    size_t count=0;
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        if (++count>CONF_REGISTRY_SECTIONS || lua_type(L,-2)!=LUA_TSTRING)
            return luaL_error(L,"CONF_LIMIT: expected at most 1024 named sections");
        size_t length;
        const char *name=lua_tolstring(L,-2,&length);
        if (!length || memchr(name,0,length)) return luaL_error(L,"CONF_SECTION: invalid section name");
        size_t bytes=sizeof(ConfSection)+length+1;
        if (bytes>CONF_GENERATION_BYTES-generation->bytes-generation->native_bytes ||
            bytes>CONF_REGISTRY_BYTES-generation->registry->allocated)
            return luaL_error(L,"CONF_LIMIT: section cache memory budget exceeded");
        ConfSection *section=malloc(bytes);
        if (!section) return luaL_error(L,"CONF_MEMORY: cannot retain section index");
        section->length=length; memcpy(section->name,name,length); section->name[length]=0;
        section->next=generation->sections; generation->sections=section;
        generation->native_bytes+=bytes; generation->registry->allocated+=bytes;
        lua_pop(L,1);
    }
    lua_pushvalue(L,snapshot); generation->snapshot=luaL_ref(L,LUA_REGISTRYINDEX);
    return 0;
}
static int conf_control_materialize(lua_State *L) {
    ConfControl *operation=lua_touserdata(L,1);
    ConfGeneration *generation=operation->generation;
    lua_rawgeti(L,LUA_REGISTRYINDEX,generation->controls);
    lua_getfield(L,-1,"materialize");
    lua_rawgeti(L,LUA_REGISTRYINDEX,generation->snapshot);
    lua_pushlstring(L,operation->section,operation->section_length);
    ws_payload_decode(L,&operation->wire->input);
    lua_call(L,3,2);
    if (lua_isnil(L,-2)) { lua_pushvalue(L,-1); return lua_error(L); }
    luaL_checktype(L,-2,LUA_TTABLE);
    char error[256];
    if (!ws_payload_encode(L,lua_gettop(L)-1,1,CONF_WIRE_BYTES,&operation->wire->output,error,sizeof error))
        return luaL_error(L,"CONF_LIMIT: %s",error);
    if (!conf_wire_account(operation->wire))
        return luaL_error(L,"CONF_LIMIT: section transfer memory budget exceeded");
    return 0;
}
static int registry_prepare(lua_State *L) {
    ConfBinding *value=binding(L);
    if (!value->registry) { lua_pushnil(L); return 1; }
    if (value->registry->busy) return luaL_error(L,"CONF_BUSY: section registry is active");
    conf_registry_sweep(value->registry);
    size_t path_length,text_length;
    const char *path=luaL_checklstring(L,1,&path_length), *text=luaL_checklstring(L,2,&text_length);
    const char *format=luaL_checkstring(L,3);
    if (!path_length || path_length>=PATH_MAX || memchr(path,0,path_length) ||
        text_length>CONF_MAX_FILE_BYTES || (strcmp(format,"ini") && strcmp(format,"yaml")))
        return luaL_error(L,"CONF_ARGUMENT: invalid section capture source");
    luaL_checktype(L,4,LUA_TTABLE); luaL_checktype(L,5,LUA_TTABLE);
    lua_settop(L,6); /* Reserve an absent expected version before pushing guards. */
    char normalized[PATH_MAX],error[2048];
    if (!conf_source_path(value,path,normalized,error,sizeof error)) return luaL_error(L,"%s",error);
    ConfTicket *ticket=conf_ticket(L);
    int ticket_index=lua_gettop(L);
    ticket->registry=value->registry;
    ticket->candidate=calloc(1,sizeof(*ticket->candidate));
    if (!ticket->candidate) return luaL_error(L,"CONF_MEMORY: cannot prepare cache");
    ConfGeneration *generation=ticket->candidate;
    generation->registry=value->registry;
    generation->pending_owner=lua_topointer(L,LUA_REGISTRYINDEX);
    generation->next=value->registry->generations;
    value->registry->generations=generation;
    ticket->source=conf_find_source(value->registry,normalized);
    ticket->expected=ticket->source?ticket->source->version:0;
    if (!lua_isnoneornil(L,6)) {
        lua_Integer expected=luaL_checkinteger(L,6);
        if (expected<1 || (uint64_t)expected!=ticket->expected)
            return luaL_error(L,"CONF_SOURCE_STALE: another handle replaced this source");
    }
    if (!ticket->source) {
        if (value->registry->count>=CONF_REGISTRY_SOURCES)
            return luaL_error(L,"CONF_LIMIT: section cache has 128 sources");
        ticket->source=calloc(1,sizeof(*ticket->source));
        if (!ticket->source) return luaL_error(L,"CONF_MEMORY: cannot retain source");
        ticket->owns_source=true;
        generation->reserved_source=ticket->source;
        memcpy(ticket->source->path,normalized,strlen(normalized)+1);
    }
    if (value->registry->version>=(uint64_t)LUA_MAXINTEGER || ticket->expected>=(uint64_t)LUA_MAXINTEGER)
        return luaL_error(L,"CONF_VERSION_EXHAUSTED");
    ConfWire *wire=conf_wire(L,value->registry);
    if (!ws_payload_encode(L,4,2,CONF_WIRE_BYTES,&wire->input,error,sizeof error)) {
        conf_wire_destroy(wire); return luaL_error(L,"CONF_LIMIT: %s",error);
    }
    if (!conf_wire_account(wire)) {
        conf_wire_destroy(wire); return luaL_error(L,"CONF_LIMIT: section transfer memory budget exceeded");
    }
    generation->L=lua_newstate(conf_control_allocate,generation,0);
    if (!generation->L) { conf_wire_destroy(wire); return luaL_error(L,"CONF_MEMORY: section cache memory budget exceeded"); }
    *(ConfGeneration **)lua_getextraspace(generation->L)=generation;
    ConfControl operation={.generation=generation,.wire=wire,.text=text,.text_length=text_length,
                           .format=format,.filename=normalized};
    value->registry->busy=true;
    int ok=conf_control_call(generation,conf_control_initialize,&operation,error,sizeof error) &&
           conf_control_call(generation,conf_control_capture,&operation,error,sizeof error);
    value->registry->busy=false;
    conf_wire_destroy(wire);
    if (!ok) {
        conf_generation_destroy(ticket->candidate); ticket->candidate=NULL;
        return luaL_error(L,"%s",error);
    }
    lua_pushvalue(L,ticket_index);
    return 1;
}
static int registry_check(lua_State *L) {
    ConfBinding *value=binding(L);
    if (!value->registry && lua_isnoneornil(L,1)) { lua_pushboolean(L,1); return 1; }
    ConfTicket *ticket=luaL_checkudata(L,1,CONF_TICKET_MT);
    if (ticket->registry!=value->registry || !ticket->source || (!ticket->candidate && !ticket->committed))
        return luaL_error(L,"CONF_ARGUMENT: invalid section transaction");
    ConfSource *current=conf_find_source(value->registry,ticket->source->path);
    if ((current?current->version:0)!=(ticket->committed?ticket->source_version:ticket->expected))
        return luaL_error(L,"CONF_SOURCE_STALE: another handle replaced this source");
    if (ticket->committed) { lua_pushboolean(L,1); return 1; }
    if ((!current && value->registry->count>=CONF_REGISTRY_SOURCES) ||
        value->registry->version>=(uint64_t)LUA_MAXINTEGER)
        return luaL_error(L,"CONF_LIMIT: section cache source/version budget exhausted");
    ticket->checked=true; ticket->checked_version=value->registry->version;
    lua_pushboolean(L,1); return 1;
}
static int registry_commit(lua_State *L) {
    ConfBinding *value=binding(L);
    if (!value->registry && lua_isnoneornil(L,1)) { lua_pushnil(L); lua_pushnil(L); return 2; }
    ConfTicket *ticket=luaL_checkudata(L,1,CONF_TICKET_MT);
    if (ticket->registry!=value->registry || !ticket->source)
        return luaL_error(L,"CONF_ARGUMENT: invalid section transaction");
    if (!ticket->committed) {
        if (!ticket->checked || ticket->checked_version!=value->registry->version || !ticket->candidate)
            return luaL_error(L,"CONF_ARGUMENT: section transaction requires check immediately before commit");
        ConfGeneration *previous=ticket->source->current;
        if (ticket->owns_source) {
            ticket->source->next=value->registry->sources;
            value->registry->sources=ticket->source; ++value->registry->count;
            ticket->owns_source=false;
        }
        ticket->source->current=ticket->candidate; ticket->candidate=NULL;
        ticket->source->current->reserved_source=NULL;
        ticket->source->current->pending_owner=NULL;
        ticket->source_version=++ticket->source->version;
        ticket->global_version=++value->registry->version;
        ticket->source->priority=ticket->global_version;
        ticket->committed=true;
        /* A committed swap cannot allocate, run a finalizer, or fail after a
         * shared-data CAS. Retire the old control state for a later safe call. */
        if (previous) previous->retired=true;
    }
    lua_pushinteger(L,(lua_Integer)ticket->source_version);
    lua_pushinteger(L,(lua_Integer)ticket->global_version);
    return 2;
}
static int registry_section(lua_State *L) {
    ConfBinding *value=binding(L);
    size_t length;
    const char *name=luaL_checklstring(L,1,&length);
    luaL_checktype(L,2,LUA_TTABLE);
    if (!length || length>CONF_MAX_FILE_BYTES || memchr(name,0,length))
        return luaL_error(L,"CONF_ARGUMENT: invalid section name");
    if (value->registry && value->registry->busy)
        return luaL_error(L,"CONF_BUSY: section registry is active");
    if (value->registry) conf_registry_sweep(value->registry);
    ConfWire *wire=value->registry?conf_wire(L,value->registry):NULL;
    ConfSource *selected=NULL;
    if (value->registry) for (ConfSource *source=value->registry->sources;source;source=source->next) {
        if (selected && selected->priority>=source->priority) continue;
        for (ConfSection *section=source->current->sections;section;section=section->next)
            if (section->length==length && !memcmp(section->name,name,length)) { selected=source; break; }
    }
    if (!selected) { conf_wire_destroy(wire); lua_pushnil(L); lua_pushliteral(L,"CONF_SECTION_NOT_FOUND: no retained section"); return 2; }
    uint64_t selected_version=value->registry->version;
    wire->pinned=selected->current; ++wire->pinned->pins;
    char error[2048];
    if (!ws_payload_encode(L,2,1,CONF_WIRE_BYTES,&wire->input,error,sizeof error)) {
        conf_wire_destroy(wire); return luaL_error(L,"CONF_LIMIT: %s",error);
    }
    if (!conf_wire_account(wire)) {
        conf_wire_destroy(wire); return luaL_error(L,"CONF_LIMIT: section transfer memory budget exceeded");
    }
    ConfControl operation={.generation=wire->pinned,.wire=wire,.section=name,.section_length=length};
    value->registry->busy=true;
    int ok=conf_control_call(wire->pinned,conf_control_materialize,&operation,error,sizeof error);
    value->registry->busy=false;
    ws_payload_clear(&wire->input);
    if (!ok) { conf_wire_destroy(wire); lua_pushnil(L); lua_pushstring(L,error); return 2; }
    ws_payload_decode(L,&wire->output);
    conf_wire_destroy(wire);
    lua_pushinteger(L,(lua_Integer)selected_version);
    return 2;
}
