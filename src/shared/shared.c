#include "shared.h"

#include "lauxlib.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Shared trees contain no Lua-owned pointer. Each version owns an arena; an
 * aborted recursive conversion is therefore just as easy to free as a full one.
 * The mutex protects current-root acquisition AND retaining that root. */
#define SHARED_MAX_DEPTH 64
#define SHARED_MAX_NODES 1000000
#define MT_HANDLE "ws.shared.handle"
#define MT_WRITER "ws.shared.writer"
#define MT_SNAPSHOT "ws.shared.snapshot"
#define MT_VIEW "ws.shared.view"
#define MT_ITERATOR "ws.shared.iterator"
#define MT_GUARD "ws.shared.guard"
#define MT_BUILDER "ws.shared.builder"

typedef struct Dataset Dataset;
typedef struct Version Version;
typedef struct Lease Lease;
typedef struct Node Node;

typedef enum { N_BOOL, N_INTEGER, N_NUMBER, N_STRING, N_TABLE } NodeKind;
typedef struct Bytes { size_t length; char *data; } Bytes;
typedef struct Key {
    bool integer;
    lua_Integer number;
    Bytes string;
} Key;
typedef struct Entry { Key key; Node *value; } Entry;
struct Node {
    NodeKind kind;
    union {
        bool boolean;
        lua_Integer integer;
        lua_Number number;
        Bytes string;
        struct { size_t count; Entry *entries; bool dense; } table;
    } as;
};

typedef struct Allocation {
    struct Allocation *next;
    /* max_align_t gives every following arena object its natural alignment. */
    max_align_t alignment;
} Allocation;

struct Version {
    Dataset *dataset;
    Allocation *allocations;
    Node *root;
    size_t references; /* registry mutex */
    size_t bytes;
    size_t nodes;
    uint64_t number;
    bool published;
};

struct Dataset {
    struct WsSharedRegistry *registry;
    struct Dataset *next;
    char *name;
    char *publisher;
    uint64_t epoch;
    uint64_t writer_epoch;
    uint64_t incarnation;
    bool publisher_active;
    size_t limit;
    size_t allocated;
    size_t versions;
    size_t leases;
    Version *current;
};

struct WsSharedRegistry {
    pthread_mutex_t mutex;
    Dataset *datasets;
    uint64_t next_epoch;
};

/* A lease belongs to one Lua VM. Child wrappers may outlive their parent;
 * close invalidates them all, while __gc only drops a wrapper reference. */
struct Lease {
    Dataset *dataset;
    Version *version;
    size_t references;
    bool closed;
};

typedef struct ApiContext {
    WsSharedRegistry *registry;
    uint64_t incarnation;
    char instance[];
} ApiContext;
typedef struct Handle { Dataset *dataset; uint64_t epoch; } Handle;
typedef struct Writer {
    Dataset *dataset;
    uint64_t epoch, writer_epoch, incarnation;
} Writer;
typedef struct Snapshot { Lease *lease; } Snapshot;
typedef struct View { Lease *lease; const Node *node; } View;
typedef struct Iterator { Lease *lease; const Node *node; size_t next; } Iterator;
typedef struct Guard { Version *version; } Guard;
typedef struct Builder { Version *version; } Builder;
typedef struct ExecutionGuard { WsSharedGuardFn function; void *context; } ExecutionGuard;
static const char execution_guard_key = 0;

static void check_execution(lua_State *L) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, &execution_guard_key);
    ExecutionGuard *guard = lua_touserdata(L, -1);
    int allowed = !guard || !guard->function || guard->function(guard->context);
    lua_pop(L, 1);
    if (!allowed) luaL_error(L, "PREPARE_EFFECT_FORBIDDEN: shared data access");
}

void ws_shared_set_guard(lua_State *L, WsSharedGuardFn guard, void *context) {
    ExecutionGuard *execution_guard = lua_newuserdatauv(L, sizeof(*execution_guard), 0);
    execution_guard->function = guard;
    execution_guard->context = context;
    lua_rawsetp(L, LUA_REGISTRYINDEX, &execution_guard_key);
}

static void lock_registry(WsSharedRegistry *registry) {
    int result = pthread_mutex_lock(&registry->mutex);
    assert(result == 0);
    (void)result;
}
static void unlock_registry(WsSharedRegistry *registry) {
    int result = pthread_mutex_unlock(&registry->mutex);
    assert(result == 0);
    (void)result;
}

static char *copy_string(const char *s) {
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    if (copy) memcpy(copy, s, n);
    return copy;
}

static Dataset *find_dataset(WsSharedRegistry *registry, const char *name) {
    for (Dataset *dataset = registry->datasets; dataset; dataset = dataset->next)
        if (strcmp(dataset->name, name) == 0) return dataset;
    return NULL;
}

static bool reserve_bytes(Dataset *dataset, size_t bytes) {
    bool ok;
    lock_registry(dataset->registry);
    ok = bytes <= dataset->limit && dataset->allocated <= dataset->limit - bytes;
    if (ok) dataset->allocated += bytes;
    unlock_registry(dataset->registry);
    return ok;
}

static void return_bytes(Dataset *dataset, size_t bytes) {
    lock_registry(dataset->registry);
    assert(dataset->allocated >= bytes);
    dataset->allocated -= bytes;
    unlock_registry(dataset->registry);
}

static void version_release(Version *version) {
    if (!version) return;
    Dataset *dataset = version->dataset;
    lock_registry(dataset->registry);
    assert(version->references > 0);
    bool destroy = --version->references == 0;
    unlock_registry(dataset->registry);
    if (!destroy) return;
    size_t bytes = version->bytes;
    bool published = version->published;
    Allocation *allocation = version->allocations;
    while (allocation) {
        Allocation *next = allocation->next;
        free(allocation);
        allocation = next;
    }
    free(version);
    /* Do not give back budget before the bytes have actually been freed. */
    lock_registry(dataset->registry);
    assert(dataset->allocated >= bytes);
    dataset->allocated -= bytes;
    if (published) {
        assert(dataset->versions > 0);
        --dataset->versions;
    }
    unlock_registry(dataset->registry);
}

static Version *version_create(Dataset *dataset, char *error, size_t capacity) {
    if (!reserve_bytes(dataset, sizeof(Version))) {
        snprintf(error, capacity, "SHARED_BUDGET_EXCEEDED: candidate header");
        return NULL;
    }
    Version *version = calloc(1, sizeof(*version));
    if (!version) {
        return_bytes(dataset, sizeof(Version));
        snprintf(error, capacity, "SHARED_OUT_OF_MEMORY");
        return NULL;
    }
    version->dataset = dataset;
    version->references = 1;
    version->bytes = sizeof(*version);
    return version;
}

static void *version_allocate(Version *version, size_t bytes,
                              char *error, size_t capacity) {
    if (bytes > SIZE_MAX - sizeof(Allocation)) {
        snprintf(error, capacity, "SHARED_BUDGET_EXCEEDED: size overflow");
        return NULL;
    }
    size_t total = sizeof(Allocation) + bytes;
    if (!reserve_bytes(version->dataset, total)) {
        snprintf(error, capacity, "SHARED_BUDGET_EXCEEDED: candidate tree");
        return NULL;
    }
    Allocation *allocation = calloc(1, total);
    if (!allocation) {
        return_bytes(version->dataset, total);
        snprintf(error, capacity, "SHARED_OUT_OF_MEMORY");
        return NULL;
    }
    allocation->next = version->allocations;
    version->allocations = allocation;
    version->bytes += total;
    return allocation + 1;
}

static bool copy_bytes(Version *version, Bytes *out, const char *data,
                       size_t length, char *error, size_t capacity) {
    out->length = length;
    if (!length) { out->data = NULL; return true; }
    out->data = version_allocate(version, length, error, capacity);
    if (!out->data) return false;
    memcpy(out->data, data, length);
    return true;
}

static int compare_keys(const Key *a, const Key *b) {
    if (a->integer != b->integer) return a->integer ? -1 : 1;
    if (a->integer) return (a->number > b->number) - (a->number < b->number);
    size_t length = a->string.length < b->string.length ? a->string.length : b->string.length;
    int result = length ? memcmp(a->string.data, b->string.data, length) : 0;
    if (result) return result;
    return (a->string.length > b->string.length) - (a->string.length < b->string.length);
}
static int compare_entries(const void *a, const void *b) {
    return compare_keys(&((const Entry *)a)->key, &((const Entry *)b)->key);
}

static Node *build_node(lua_State *L, int index, Version *version,
                        const void **ancestors, unsigned depth,
                        char *error, size_t capacity) {
    index = lua_absindex(L, index);
    int initial_top = lua_gettop(L);
    if (++version->nodes > SHARED_MAX_NODES) {
        snprintf(error, capacity, "INVALID_SHARED_VALUE: node limit exceeded");
        return NULL;
    }
    Node *node = version_allocate(version, sizeof(*node), error, capacity);
    if (!node) return NULL;
    switch (lua_type(L, index)) {
    case LUA_TBOOLEAN:
        node->kind = N_BOOL;
        node->as.boolean = lua_toboolean(L, index) != 0;
        return node;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index)) {
            node->kind = N_INTEGER;
            node->as.integer = lua_tointeger(L, index);
        } else {
            node->kind = N_NUMBER;
            node->as.number = lua_tonumber(L, index);
            if (!isfinite(node->as.number)) {
                snprintf(error, capacity, "INVALID_SHARED_VALUE: non-finite number");
                return NULL;
            }
        }
        return node;
    case LUA_TSTRING: {
        node->kind = N_STRING;
        size_t length;
        const char *string = lua_tolstring(L, index, &length);
        return copy_bytes(version, &node->as.string, string, length, error, capacity) ? node : NULL;
    }
    case LUA_TTABLE: break;
    default:
        snprintf(error, capacity, "INVALID_SHARED_VALUE: unsupported Lua type %s", lua_typename(L, lua_type(L, index)));
        return NULL;
    }

    if (depth >= SHARED_MAX_DEPTH) {
        snprintf(error, capacity, "INVALID_SHARED_VALUE: depth limit exceeded");
        return NULL;
    }
    if (!lua_checkstack(L, 4)) {
        snprintf(error, capacity, "SHARED_OUT_OF_MEMORY: Lua stack");
        return NULL;
    }
    if (lua_getmetatable(L, index)) {
        lua_settop(L, initial_top);
        snprintf(error, capacity, "INVALID_SHARED_VALUE: metatable");
        return NULL;
    }
    const void *identity = lua_topointer(L, index);
    for (unsigned i = 0; i < depth; ++i) {
        if (ancestors[i] == identity) {
            snprintf(error, capacity, "INVALID_SHARED_VALUE: cyclic table");
            return NULL;
        }
    }
    ancestors[depth] = identity;
    node->kind = N_TABLE;
    size_t count = 0;
    lua_pushnil(L);
    while (lua_next(L, index)) {
        ++count;
        lua_pop(L, 1);
        if (count > SHARED_MAX_NODES) {
            lua_settop(L, initial_top);
            snprintf(error, capacity, "INVALID_SHARED_VALUE: entry limit exceeded");
            return NULL;
        }
    }
    node->as.table.count = count;
    if (count > SIZE_MAX / sizeof(Entry)) {
        snprintf(error, capacity, "SHARED_BUDGET_EXCEEDED: entry size overflow");
        return NULL;
    }
    if (count) {
        node->as.table.entries = version_allocate(version, count * sizeof(Entry), error, capacity);
        if (!node->as.table.entries) return NULL;
    }
    size_t position = 0;
    lua_pushnil(L);
    while (lua_next(L, index)) {
        Entry *entry = &node->as.table.entries[position++];
        if (lua_isinteger(L, -2)) {
            entry->key.integer = true;
            entry->key.number = lua_tointeger(L, -2);
        } else if (lua_type(L, -2) == LUA_TSTRING) {
            size_t length;
            const char *string = lua_tolstring(L, -2, &length);
            if (!copy_bytes(version, &entry->key.string, string, length, error, capacity)) {
                lua_settop(L, initial_top);
                return NULL;
            }
        } else {
            lua_settop(L, initial_top);
            snprintf(error, capacity, "INVALID_SHARED_VALUE: key must be string or integer");
            return NULL;
        }
        entry->value = build_node(L, -1, version, ancestors, depth + 1, error, capacity);
        if (!entry->value) {
            lua_settop(L, initial_top);
            return NULL;
        }
        lua_pop(L, 1);
    }
    if (count > 1) qsort(node->as.table.entries, count, sizeof(Entry), compare_entries);
    node->as.table.dense = true;
    for (size_t i = 0; i < count; ++i) {
        Key *key = &node->as.table.entries[i].key;
        if (!key->integer || key->number <= 0 || (lua_Unsigned)key->number != (lua_Unsigned)i + 1) {
            node->as.table.dense = false;
            break;
        }
    }
    return node;
}

static void set_metatable(lua_State *L, const char *name) {
    luaL_getmetatable(L, name);
    lua_setmetatable(L, -2);
}

static void lease_close(Lease *lease) {
    if (!lease || lease->closed) return;
    lease->closed = true;
    Version *version = lease->version;
    lease->version = NULL;
    version_release(version);
}
static void lease_retain(Lease *lease) {
    assert(lease && lease->references > 0);
    ++lease->references;
}
static void lease_release(Lease *lease) {
    if (!lease) return;
    assert(lease->references > 0);
    if (--lease->references) return;
    Dataset *dataset = lease->dataset;
    lease_close(lease);
    free(lease);
    lock_registry(dataset->registry);
    assert(dataset->leases > 0 && dataset->allocated >= sizeof(Lease));
    --dataset->leases;
    dataset->allocated -= sizeof(Lease);
    unlock_registry(dataset->registry);
}

static Lease *acquire_lease(Dataset *dataset, uint64_t epoch, const char **error) {
    if (!reserve_bytes(dataset, sizeof(Lease))) {
        *error = "SHARED_BUDGET_EXCEEDED: read lease";
        return NULL;
    }
    Lease *lease = calloc(1, sizeof(*lease));
    if (!lease) {
        return_bytes(dataset, sizeof(Lease));
        *error = "SHARED_OUT_OF_MEMORY: read lease";
        return NULL;
    }
    lease->dataset = dataset;
    lease->references = 1;
    lock_registry(dataset->registry);
    if (dataset->epoch != epoch || !dataset->current) {
        *error = dataset->epoch != epoch ? "STALE_DATASET" : "SHARED_NOT_READY";
        unlock_registry(dataset->registry);
        free(lease);
        return_bytes(dataset, sizeof(Lease));
        return NULL;
    }
    lease->version = dataset->current;
    ++lease->version->references;
    ++dataset->leases;
    unlock_registry(dataset->registry);
    return lease;
}

static Lease *check_lease(lua_State *L, Lease *lease) {
    if (!lease || lease->closed || !lease->version) luaL_error(L, "CLOSED_VIEW");
    return lease;
}

/* An operation guard is allocated and given __gc BEFORE taking a native pin.
 * It protects even against user finalizers closing a snapshot while a Lua
 * allocation is returning a string or making another view. */
static Guard *guard_lease(lua_State *L, Lease *lease) {
    Guard *guard = lua_newuserdatauv(L, sizeof(*guard), 0);
    guard->version = NULL;
    set_metatable(L, MT_GUARD);
    check_lease(L, lease);
    lock_registry(lease->dataset->registry);
    guard->version = lease->version;
    ++guard->version->references;
    unlock_registry(lease->dataset->registry);
    return guard;
}
static void guard_release(Guard *guard) {
    Version *version = guard->version;
    guard->version = NULL;
    version_release(version);
}
static int guard_gc(lua_State *L) { guard_release(lua_touserdata(L, 1)); return 0; }
static int builder_gc(lua_State *L) {
    Builder *builder = lua_touserdata(L, 1);
    Version *version = builder->version;
    builder->version = NULL;
    version_release(version);
    return 0;
}
static int snapshot_gc(lua_State *L) {
    Snapshot *snapshot = lua_touserdata(L, 1);
    Lease *lease = snapshot->lease;
    snapshot->lease = NULL;
    lease_release(lease);
    return 0;
}
static int view_gc(lua_State *L) {
    View *view = lua_touserdata(L, 1);
    Lease *lease = view->lease;
    view->lease = NULL;
    lease_release(lease);
    return 0;
}
static int iterator_gc(lua_State *L) {
    Iterator *iterator = lua_touserdata(L, 1);
    Lease *lease = iterator->lease;
    iterator->lease = NULL;
    lease_release(lease);
    return 0;
}

static bool key_from_lua(lua_State *L, int index, Key *key) {
    memset(key, 0, sizeof(*key));
    if (lua_isinteger(L, index)) {
        key->integer = true;
        key->number = lua_tointeger(L, index);
        return true;
    }
    if (lua_type(L, index) == LUA_TSTRING) {
        key->string.data = (char *)lua_tolstring(L, index, &key->string.length);
        return true;
    }
    return false;
}

static const Node *find_node(const Node *node, const Key *key) {
    if (!node || node->kind != N_TABLE) return NULL;
    size_t low = 0, high = node->as.table.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        const Entry *entry = &node->as.table.entries[mid];
        int result = compare_keys(key, &entry->key);
        if (!result) return entry->value;
        if (result < 0) high = mid; else low = mid + 1;
    }
    return NULL;
}

static const Node *resolve_path(lua_State *L, const Node *root, int first, int last) {
    const Node *node = root;
    for (int index = first; index <= last; ++index) {
        Key key;
        if (!key_from_lua(L, index, &key)) luaL_error(L, "INVALID_SHARED_KEY: expected string or integer");
        node = find_node(node, &key);
    }
    return node;
}

static void push_node(lua_State *L, const Node *node, Lease *lease) {
    if (!node) { lua_pushnil(L); return; }
    switch (node->kind) {
    case N_BOOL: lua_pushboolean(L, node->as.boolean); break;
    case N_INTEGER: lua_pushinteger(L, node->as.integer); break;
    case N_NUMBER: lua_pushnumber(L, node->as.number); break;
    case N_STRING: lua_pushlstring(L, node->as.string.data ? node->as.string.data : "", node->as.string.length); break;
    case N_TABLE: {
        View *view = lua_newuserdatauv(L, sizeof(*view), 0);
        view->lease = NULL;
        view->node = NULL;
        set_metatable(L, MT_VIEW);
        check_lease(L, lease);
        lease_retain(lease);
        view->lease = lease;
        view->node = node;
        break;
    }
    }
}

static int readonly_error(lua_State *L) { return luaL_error(L, "SHARED_READ_ONLY"); }

static int handle_get(lua_State *L) {
    check_execution(L);
    Handle *handle = luaL_checkudata(L, 1, MT_HANDLE);
    int last = lua_gettop(L);
    Snapshot *temporary = lua_newuserdatauv(L, sizeof(*temporary), 0);
    temporary->lease = NULL;
    set_metatable(L, MT_SNAPSHOT);
    const char *error = NULL;
    temporary->lease = acquire_lease(handle->dataset, handle->epoch, &error);
    if (!temporary->lease) return luaL_error(L, "%s", error);
    Lease *lease = temporary->lease;
    uint64_t number = lease->version->number;
    const Node *node = resolve_path(L, lease->version->root, 2, last);
    push_node(L, node, lease);
    lua_pushinteger(L, (lua_Integer)number);
    temporary->lease = NULL;
    lease_release(lease);
    return 2;
}

static int handle_snapshot(lua_State *L) {
    check_execution(L);
    Handle *handle = luaL_checkudata(L, 1, MT_HANDLE);
    Snapshot *snapshot = lua_newuserdatauv(L, sizeof(*snapshot), 0);
    snapshot->lease = NULL;
    set_metatable(L, MT_SNAPSHOT);
    const char *error = NULL;
    snapshot->lease = acquire_lease(handle->dataset, handle->epoch, &error);
    if (!snapshot->lease) return luaL_error(L, "%s", error);
    return 1;
}

static int snapshot_get(lua_State *L) {
    check_execution(L);
    Snapshot *snapshot = luaL_checkudata(L, 1, MT_SNAPSHOT);
    int last = lua_gettop(L);
    Guard *guard = guard_lease(L, snapshot->lease);
    const Node *node = resolve_path(L, guard->version->root, 2, last);
    push_node(L, node, snapshot->lease);
    guard_release(guard);
    return 1;
}
static int snapshot_root(lua_State *L) {
    check_execution(L);
    Snapshot *snapshot = luaL_checkudata(L, 1, MT_SNAPSHOT);
    Guard *guard = guard_lease(L, snapshot->lease);
    push_node(L, guard->version->root, snapshot->lease);
    guard_release(guard);
    return 1;
}
static int snapshot_version(lua_State *L) {
    check_execution(L);
    Snapshot *snapshot = luaL_checkudata(L, 1, MT_SNAPSHOT);
    Lease *lease = check_lease(L, snapshot->lease);
    lua_pushinteger(L, (lua_Integer)lease->version->number);
    return 1;
}
static int snapshot_close(lua_State *L) {
    Snapshot *snapshot = luaL_checkudata(L, 1, MT_SNAPSHOT);
    lease_close(snapshot->lease);
    return 0;
}
static int view_index(lua_State *L) {
    check_execution(L);
    View *view = luaL_checkudata(L, 1, MT_VIEW);
    Guard *guard = guard_lease(L, view->lease);
    Key key;
    if (!key_from_lua(L, 2, &key)) return luaL_error(L, "INVALID_SHARED_KEY");
    const Node *node = find_node(view->node, &key);
    push_node(L, node, view->lease);
    guard_release(guard);
    return 1;
}
static int view_length(lua_State *L) {
    check_execution(L);
    View *view = luaL_checkudata(L, 1, MT_VIEW);
    check_lease(L, view->lease);
    if (!view->node->as.table.dense) return luaL_error(L, "SHARED_NOT_ARRAY");
    lua_pushinteger(L, (lua_Integer)view->node->as.table.count);
    return 1;
}

static int iterator_next(lua_State *L) {
    check_execution(L);
    Iterator *iterator = lua_touserdata(L, lua_upvalueindex(1));
    Guard *guard = guard_lease(L, iterator->lease);
    if (iterator->next == iterator->node->as.table.count) {
        guard_release(guard);
        return 0;
    }
    const Entry *entry = &iterator->node->as.table.entries[iterator->next++];
    if (entry->key.integer) lua_pushinteger(L, entry->key.number);
    else lua_pushlstring(L, entry->key.string.data ? entry->key.string.data : "", entry->key.string.length);
    push_node(L, entry->value, iterator->lease);
    guard_release(guard);
    return 2;
}
static int view_pairs(lua_State *L) {
    check_execution(L);
    View *view = luaL_checkudata(L, 1, MT_VIEW);
    Iterator *iterator = lua_newuserdatauv(L, sizeof(*iterator), 0);
    memset(iterator, 0, sizeof(*iterator));
    set_metatable(L, MT_ITERATOR);
    check_lease(L, view->lease);
    lease_retain(view->lease);
    iterator->lease = view->lease;
    iterator->node = view->node;
    lua_pushcclosure(L, iterator_next, 1);
    lua_pushnil(L);
    lua_pushnil(L);
    return 3;
}

static const char *writer_check_locked(const Writer *writer) {
    Dataset *dataset = writer->dataset;
    if (dataset->epoch != writer->epoch) return "STALE_DATASET";
    if (!dataset->publisher_active || dataset->incarnation != writer->incarnation || dataset->writer_epoch != writer->writer_epoch)
        return "STALE_WRITER";
    return NULL;
}
static int writer_version(lua_State *L) {
    check_execution(L);
    Writer *writer = luaL_checkudata(L, 1, MT_WRITER);
    lock_registry(writer->dataset->registry);
    const char *error = writer_check_locked(writer);
    uint64_t version = writer->dataset->current ? writer->dataset->current->number : 0;
    unlock_registry(writer->dataset->registry);
    if (error) return luaL_error(L, "%s", error);
    lua_pushinteger(L, (lua_Integer)version);
    return 1;
}
static int writer_publish(lua_State *L) {
    check_execution(L);
    Writer *writer = luaL_checkudata(L, 1, MT_WRITER);
    if (lua_type(L, 2) != LUA_TTABLE) return luaL_error(L, "INVALID_SHARED_VALUE: root must be table");
    lua_Integer expected_argument = luaL_checkinteger(L, 3);
    if (expected_argument < 0) return luaL_error(L, "DATA_VERSION_CONFLICT");
    uint64_t expected = (uint64_t)expected_argument;
    Dataset *dataset = writer->dataset;
    lock_registry(dataset->registry);
    const char *error = writer_check_locked(writer);
    uint64_t current = dataset->current ? dataset->current->number : 0;
    if (!error && current != expected) error = "DATA_VERSION_CONFLICT";
    if (!error && current == (uint64_t)LUA_MAXINTEGER) error = "DATA_VERSION_EXHAUSTED";
    unlock_registry(dataset->registry);
    if (error) return luaL_error(L, "%s", error);

    Builder *builder = lua_newuserdatauv(L, sizeof(*builder), 0);
    builder->version = NULL;
    set_metatable(L, MT_BUILDER);
    char message[192] = {0};
    builder->version = version_create(dataset, message, sizeof(message));
    if (!builder->version) return luaL_error(L, "%s", message);
    const void *ancestors[SHARED_MAX_DEPTH];
    Version *version = builder->version;
    version->root = build_node(L, 2, version, ancestors, 0, message, sizeof(message));
    if (!version->root) {
        builder->version = NULL;
        version_release(version);
        return luaL_error(L, "%s", message);
    }

    lock_registry(dataset->registry);
    error = writer_check_locked(writer);
    current = dataset->current ? dataset->current->number : 0;
    if (!error && current != expected) error = "DATA_VERSION_CONFLICT";
    if (!error && current == (uint64_t)LUA_MAXINTEGER) error = "DATA_VERSION_EXHAUSTED";
    Version *previous = NULL;
    uint64_t published_number = 0;
    if (!error) {
        previous = dataset->current;
        version->number = current + 1;
        published_number = version->number;
        version->published = true;
        ++dataset->versions;
        dataset->current = version;
        builder->version = NULL; /* transfer the builder reference to current */
    }
    unlock_registry(dataset->registry);
    if (error) {
        builder->version = NULL;
        version_release(version);
        return luaL_error(L, "%s", error);
    }
    version_release(previous);
    /* A replacement publisher on another worker can already have retired this
     * version. Do not dereference the transferred current reference here. */
    lua_pushinteger(L, (lua_Integer)published_number);
    return 1;
}

static ApiContext *api_context(lua_State *L) {
    return lua_touserdata(L, lua_upvalueindex(1));
}
static Dataset *api_dataset(lua_State *L, ApiContext *context) {
    size_t length;
    const char *name = luaL_checklstring(L, 1, &length);
    if (!length || strlen(name) != length) luaL_error(L, "NO_SHARED_DATA");
    lock_registry(context->registry);
    Dataset *dataset = find_dataset(context->registry, name);
    unlock_registry(context->registry);
    if (!dataset) luaL_error(L, "NO_SHARED_DATA: %s", name);
    return dataset;
}
static int api_open(lua_State *L) {
    check_execution(L);
    ApiContext *context = api_context(L);
    Dataset *dataset = api_dataset(L, context);
    Handle *handle = lua_newuserdatauv(L, sizeof(*handle), 0);
    handle->dataset = dataset;
    handle->epoch = dataset->epoch;
    set_metatable(L, MT_HANDLE);
    return 1;
}
static int api_writer(lua_State *L) {
    check_execution(L);
    ApiContext *context = api_context(L);
    Dataset *dataset = api_dataset(L, context);
    if (strcmp(dataset->publisher, context->instance) != 0) return luaL_error(L, "NOT_DATA_PUBLISHER");
    Writer *writer = lua_newuserdatauv(L, sizeof(*writer), 0);
    memset(writer, 0, sizeof(*writer));
    set_metatable(L, MT_WRITER);
    lock_registry(context->registry);
    bool active = dataset->publisher_active && dataset->incarnation == context->incarnation;
    writer->dataset = dataset;
    writer->epoch = dataset->epoch;
    writer->writer_epoch = dataset->writer_epoch;
    writer->incarnation = context->incarnation;
    unlock_registry(context->registry);
    if (!active) return luaL_error(L, "STALE_WRITER");
    return 1;
}

static void integer_field(lua_State *L, const char *name, size_t value) {
    lua_pushinteger(L, (lua_Integer)value);
    lua_setfield(L, -2, name);
}
static int api_info(lua_State *L) {
    check_execution(L);
    ApiContext *context = api_context(L);
    Dataset *dataset = api_dataset(L, context);
    WsSharedStats stats;
    ws_shared_stats(context->registry, dataset->name, &stats);
    lua_createtable(L, 0, 10);
    integer_field(L, "dataset_epoch", (size_t)stats.dataset_epoch);
    integer_field(L, "current_version", (size_t)stats.current_version);
    integer_field(L, "current_bytes", stats.current_bytes);
    integer_field(L, "allocated_bytes", stats.allocated_bytes);
    integer_field(L, "live_versions", stats.live_versions);
    integer_field(L, "leases", stats.leases);
    integer_field(L, "current_nodes", stats.current_nodes);
    integer_field(L, "writer_epoch", (size_t)stats.writer_epoch);
    lua_pushboolean(L, stats.publisher_active);
    lua_setfield(L, -2, "publisher_active");
    return 1;
}

static void create_metatable(lua_State *L, const char *name, const luaL_Reg *methods,
                              lua_CFunction gc) {
    if (luaL_newmetatable(L, name)) {
        lua_pushstring(L, name);
        lua_setfield(L, -2, "__metatable");
        lua_pushcfunction(L, readonly_error);
        lua_setfield(L, -2, "__newindex");
        if (gc) { lua_pushcfunction(L, gc); lua_setfield(L, -2, "__gc"); }
        if (methods) {
            lua_newtable(L);
            luaL_setfuncs(L, methods, 0);
            lua_setfield(L, -2, "__index");
        }
    }
    lua_pop(L, 1);
}

WsSharedRegistry *ws_shared_create(void) {
    WsSharedRegistry *registry = calloc(1, sizeof(*registry));
    if (!registry) return NULL;
    if (pthread_mutex_init(&registry->mutex, NULL) != 0) { free(registry); return NULL; }
    registry->next_epoch = 1;
    return registry;
}

int ws_shared_define(WsSharedRegistry *registry, const char *data_name,
                     const char *publisher_name, size_t max_bytes,
                     char *error, size_t error_capacity) {
    if (!registry || !data_name || !*data_name || !publisher_name || !*publisher_name || !max_bytes) {
        if (error && error_capacity) snprintf(error, error_capacity, "INVALID_SHARED_DEFINITION");
        return 0;
    }
    Dataset *dataset = calloc(1, sizeof(*dataset));
    if (dataset) {
        dataset->name = copy_string(data_name);
        dataset->publisher = copy_string(publisher_name);
    }
    if (!dataset || !dataset->name || !dataset->publisher) {
        if (dataset) { free(dataset->name); free(dataset->publisher); free(dataset); }
        if (error && error_capacity) snprintf(error, error_capacity, "SHARED_OUT_OF_MEMORY");
        return 0;
    }
    dataset->registry = registry;
    dataset->limit = max_bytes;
    lock_registry(registry);
    if (find_dataset(registry, data_name)) {
        unlock_registry(registry);
        free(dataset->name); free(dataset->publisher); free(dataset);
        if (error && error_capacity) snprintf(error, error_capacity, "SHARED_DATA_CONFLICT");
        return 0;
    }
    dataset->epoch = registry->next_epoch++;
    dataset->next = registry->datasets;
    registry->datasets = dataset;
    unlock_registry(registry);
    return 1;
}

void ws_shared_attach(WsSharedRegistry *registry, const char *instance_name, uint64_t incarnation) {
    lock_registry(registry);
    for (Dataset *dataset = registry->datasets; dataset; dataset = dataset->next) {
        if (strcmp(dataset->publisher, instance_name) == 0 && incarnation > dataset->incarnation) {
            dataset->publisher_active = true;
            dataset->incarnation = incarnation;
            ++dataset->writer_epoch;
        }
    }
    unlock_registry(registry);
}

void ws_shared_revoke(WsSharedRegistry *registry, const char *instance_name, uint64_t incarnation) {
    lock_registry(registry);
    for (Dataset *dataset = registry->datasets; dataset; dataset = dataset->next) {
        if (strcmp(dataset->publisher, instance_name) == 0 && dataset->incarnation == incarnation && dataset->publisher_active) {
            dataset->publisher_active = false;
            ++dataset->writer_epoch;
        }
    }
    unlock_registry(registry);
}

int ws_shared_stats(WsSharedRegistry *registry, const char *data_name, WsSharedStats *out) {
    if (!registry || !data_name || !out) return 0;
    lock_registry(registry);
    Dataset *dataset = find_dataset(registry, data_name);
    if (!dataset) { unlock_registry(registry); return 0; }
    memset(out, 0, sizeof(*out));
    out->dataset_epoch = dataset->epoch;
    out->current_version = dataset->current ? dataset->current->number : 0;
    out->writer_epoch = dataset->writer_epoch;
    out->publisher_incarnation = dataset->incarnation;
    out->publisher_active = dataset->publisher_active;
    out->current_bytes = dataset->current ? dataset->current->bytes : 0;
    out->allocated_bytes = dataset->allocated;
    out->live_versions = dataset->versions;
    out->leases = dataset->leases;
    out->current_nodes = dataset->current ? dataset->current->nodes : 0;
    unlock_registry(registry);
    return 1;
}

void ws_shared_destroy(WsSharedRegistry *registry) {
    if (!registry) return;
    Dataset *dataset = registry->datasets;
    while (dataset) {
        Dataset *next = dataset->next;
        assert(dataset->leases == 0); /* caller must close every Lua state */
        Version *current = dataset->current;
        dataset->current = NULL;
        version_release(current);
        assert(dataset->allocated == 0 && dataset->versions == 0);
        free(dataset->name);
        free(dataset->publisher);
        free(dataset);
        dataset = next;
    }
    pthread_mutex_destroy(&registry->mutex);
    free(registry);
}

int ws_shared_push_api(lua_State *L, WsSharedRegistry *registry,
                       const char *instance_name, uint64_t incarnation) {
    static const luaL_Reg handles[] = {
        {"get", handle_get}, {"snapshot", handle_snapshot}, {NULL, NULL}
    };
    static const luaL_Reg writers[] = {
        {"version", writer_version}, {"publish", writer_publish}, {NULL, NULL}
    };
    static const luaL_Reg snapshots[] = {
        {"get", snapshot_get}, {"root", snapshot_root}, {"version", snapshot_version},
        {"close", snapshot_close}, {NULL, NULL}
    };
    create_metatable(L, MT_HANDLE, handles, NULL);
    create_metatable(L, MT_WRITER, writers, NULL);
    create_metatable(L, MT_SNAPSHOT, snapshots, snapshot_gc);
    luaL_getmetatable(L, MT_SNAPSHOT);
    lua_pushcfunction(L, snapshot_close); lua_setfield(L, -2, "__close");
    lua_pop(L, 1);
    create_metatable(L, MT_VIEW, NULL, view_gc);
    luaL_getmetatable(L, MT_VIEW);
    lua_pushcfunction(L, view_index); lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, view_pairs); lua_setfield(L, -2, "__pairs");
    lua_pushcfunction(L, view_length); lua_setfield(L, -2, "__len");
    lua_pop(L, 1);
    create_metatable(L, MT_ITERATOR, NULL, iterator_gc);
    create_metatable(L, MT_GUARD, NULL, guard_gc);
    create_metatable(L, MT_BUILDER, NULL, builder_gc);

    size_t length = strlen(instance_name) + 1;
    ApiContext *context = lua_newuserdatauv(L, sizeof(*context) + length, 0);
    context->registry = registry;
    context->incarnation = incarnation;
    memcpy(context->instance, instance_name, length);
    int context_index = lua_gettop(L);
    lua_createtable(L, 0, 3);
    lua_pushvalue(L, context_index); lua_pushcclosure(L, api_open, 1); lua_setfield(L, -2, "open");
    lua_pushvalue(L, context_index); lua_pushcclosure(L, api_writer, 1); lua_setfield(L, -2, "writer");
    lua_pushvalue(L, context_index); lua_pushcclosure(L, api_info, 1); lua_setfield(L, -2, "info");
    lua_remove(L, context_index);
    return 1;
}
