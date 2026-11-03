#define _POSIX_C_SOURCE 200809L
#include "native/ws_native.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef WS_NATIVE_LIBRARY_FIXTURE
#ifdef WS_NATIVE_NO_ENTRY
WS_NATIVE_EXPORT int ws_native_fixture_without_entry(void) { return 1; }
#else
static int handler(const WsNativeHostV1 *host, WsNativeCall *call) {
    (void)host;
    (void)call;
    return 0;
}
static int forbidden_create(const WsNativeHostV1 *h, const WsNativeInstanceV1 *i, void **p, char *e,
                            size_t n) {
    (void)h;
    (void)i;
    (void)p;
    (void)e;
    (void)n;
    abort();
}
static int forbidden_init(const WsNativeHostV1 *h, WsNativeCall *c) {
    (void)h;
    (void)c;
    abort();
}
static void forbidden_destroy(const WsNativeHostV1 *h, void *p) {
    (void)h;
    (void)p;
    abort();
}
static WsNativeFieldV1 fields[5], check_parameters[2], check_returns[2], any_field[1], array_parameters[2],
    buffer_field[1];
static WsNativeRecordV1 records[1];
static WsNativeMethodV1 methods[4];
static WsNativeModuleV1 descriptor;
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void) {
    fields[0] = (WsNativeFieldV1){"value", "integer", "数值"};
    fields[1] = (WsNativeFieldV1){"next", "Node?", "optional recursion"};
    fields[2] = (WsNativeFieldV1){"tags", " string [] ? ", "optional dense array"};
    fields[3] = (WsNativeFieldV1){"meta", "{ string : number }?", "optional map"};
    fields[4] = (WsNativeFieldV1){"chunk", "ByteBuf?", "optional buffer"};
    records[0] = (WsNativeRecordV1){"Node", "test record", fields, 5};
    check_parameters[0] = (WsNativeFieldV1){"node", "Node", "required node"};
    check_parameters[1] = (WsNativeFieldV1){"note", "string?", "optional note"};
    check_returns[0] = (WsNativeFieldV1){"result", "Node", "result"};
    check_returns[1] = (WsNativeFieldV1){"extra", "boolean?", "optional result"};
    any_field[0] = (WsNativeFieldV1){"value", "any", "codec-safe value"};
    array_parameters[0] = (WsNativeFieldV1){"items", "integer[]", "dense array"};
    array_parameters[1] = (WsNativeFieldV1){"labels", "{string:string}", "string map"};
    buffer_field[0] = (WsNativeFieldV1){"data", "ByteBuf", "buffer"};
    methods[0] = (WsNativeMethodV1){"check", "check node", check_parameters, 2, check_returns, 2, handler};
    methods[1] = (WsNativeMethodV1){"any_value", "check plain values", any_field, 1, any_field, 1, handler};
    methods[2] = (WsNativeMethodV1){"arrays", "check containers", array_parameters, 2, NULL, 0, handler};
    methods[3] = (WsNativeMethodV1){"buffer", "check buffer", buffer_field, 1, buffer_field, 1, handler};
    descriptor = (WsNativeModuleV1){.abi_version = WS_NATIVE_ABI_V1,
                                    .struct_size = sizeof descriptor,
                                    .name = "c.counter",
                                    .version = "1.0.0",
                                    .description = "fixture",
                                    .records = records,
                                    .record_count = 1,
                                    .methods = methods,
                                    .method_count = 4,
                                    .create = forbidden_create,
                                    .init = forbidden_init,
                                    .destroy = forbidden_destroy};
    const char *mode = getenv("WS_NATIVE_TEST_CASE");
    if (!mode)
        mode = "valid";
    if (!strcmp(mode, "null"))
        return NULL;
    if (!strcmp(mode, "abi"))
        descriptor.abi_version = 99;
    if (!strcmp(mode, "short"))
        descriptor.struct_size = offsetof(WsNativeModuleV1, methods);
    if (!strcmp(mode, "null_name"))
        descriptor.name = NULL;
    if (!strcmp(mode, "bad_name"))
        descriptor.name = "bad/#id";
    if (!strcmp(mode, "bad_version"))
        descriptor.version = "1.0\nend";
    if (!strcmp(mode, "unknown"))
        fields[0].type = "MissingRecord";
    if (!strcmp(mode, "injection"))
        fields[0].type = "integer; os.execute('x')";
    if (!strcmp(mode, "duplicate_field"))
        fields[1].name = "value";
    if (!strcmp(mode, "duplicate_method"))
        methods[1].name = "check";
    if (!strcmp(mode, "reserved_method"))
        methods[0].name = "__ws_native_contract";
    if (!strcmp(mode, "reserved_field"))
        fields[0].name = "end";
    if (!strcmp(mode, "reserved_record"))
        records[0].name = "Client";
    if (!strcmp(mode, "primitive_record"))
        records[0].name = "integer";
    if (!strcmp(mode, "null_handler"))
        methods[0].handler = NULL;
    if (!strcmp(mode, "null_fields"))
        records[0].fields = NULL;
    if (!strcmp(mode, "count"))
        descriptor.method_count = 257;
    static char long_type[1026], long_description[4098], nested_type[1024];
    if (!strcmp(mode, "long_type")) {
        memset(long_type, 'x', 1025);
        long_type[1025] = 0;
        fields[0].type = long_type;
    }
    if (!strcmp(mode, "long_description")) {
        memset(long_description, 'x', 4097);
        long_description[4097] = 0;
        descriptor.description = long_description;
    }
    if (!strcmp(mode, "depth")) {
        size_t at = 0;
        for (unsigned i = 0; i < 25; i++) {
            memcpy(nested_type + at, "{string:", 8);
            at += 8;
        }
        memcpy(nested_type + at, "integer", 7);
        at += 7;
        for (unsigned i = 0; i < 25; i++)
            nested_type[at++] = '}';
        for (unsigned i = 0; i < 25; i++) {
            memcpy(nested_type + at, "[]", 2);
            at += 2;
        }
        nested_type[at] = 0;
        fields[0].type = nested_type;
    }
    if (!strcmp(mode, "reordered")) {
        WsNativeFieldV1 f = fields[0];
        fields[0] = fields[4];
        fields[4] = f;
        WsNativeMethodV1 m = methods[0];
        methods[0] = methods[3];
        methods[3] = m;
        descriptor.description = "documentation changes do not alter the contract";
    }
    if (!strcmp(mode, "changed"))
        fields[0].type = "number";
    if (!strcmp(mode, "version"))
        descriptor.version = "2.0.0";
    return &descriptor;
}
#endif
#else
#include "buffer/bytebuf.h"
#include "lauxlib.h"
#include "lualib.h"
#include "native/library.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void mode(const char *name) { assert(!setenv("WS_NATIVE_TEST_CASE", name, 1)); }
static WsNativeLibrary *open_library(const char *path, const char *name) {
    mode(name);
    char error[512];
    WsNativeLibrary *library = ws_native_library_open(path, error, sizeof error);
    if (!library)
        fprintf(stderr, "open %s failed: %s\n", name, error);
    assert(library);
    return library;
}
static void rejected(const char *path, const char *name, const char *expected) {
    mode(name);
    char error[512];
    WsNativeLibrary *library = ws_native_library_open(path, error, sizeof error);
    if (library || !strstr(error, expected))
        fprintf(stderr, "bad fixture %s: %s\n", name, error);
    assert(!library);
    assert(strstr(error, expected));
}
static void validate(WsNativeLibrary *library, lua_State *L, const char *name, const char *source,
                     int returns, int expected, const char *prefix) {
    lua_settop(L, 0);
    assert(luaL_loadstring(L, source) == LUA_OK);
    assert(lua_pcall(L, 0, LUA_MULTRET, 0) == LUA_OK);
    int top = lua_gettop(L);
    char error[256];
    const WsNativeMethodV1 *method = ws_native_method_find(library, name);
    assert(method);
    int actual = ws_native_validate_values(library, method, L, 1, top, returns, error, sizeof error);
    if (actual != expected)
        fprintf(stderr, "validation %s unexpectedly %s: %s\n", name, actual ? "accepted" : "rejected", error);
    assert(actual == expected);
    assert(lua_gettop(L) == top);
    if (prefix)
        assert(strstr(error, prefix));
}
#include "wsio_test.h"
int main(int argc, char **argv) {
    initialize_test_wsio();
    assert(argc == 3);
    const char *path = argv[1];
    char error[512];
    WsNativeLibrary *library = open_library(path, "valid");
    const WsNativeModuleV1 *descriptor = ws_native_library_descriptor(library);
    assert(!strcmp(descriptor->name, "c.counter"));
    assert(descriptor->method_count == 4);
    assert(!strcmp(descriptor->records[0].fields[2].type, "string[]?"));
    assert(!strncmp(ws_native_contract_id(library), "fnv1a64:", 8));
    assert(strlen(ws_native_contract_id(library)) == 24);
    char original[25];
    memcpy(original, ws_native_contract_id(library), sizeof original);
    WsNativeLibrary *same = open_library(path, "reordered");
    assert(!strcmp(original, ws_native_contract_id(same)));
    ws_native_library_release(same);
    same = open_library(path, "changed");
    assert(strcmp(original, ws_native_contract_id(same)));
    ws_native_library_release(same);
    same = open_library(path, "version");
    assert(strcmp(original, ws_native_contract_id(same)));
    ws_native_library_release(same);
    /* Reusing the same loaded image mutates fixture metadata: the first host
     * snapshot must keep its original version, fields and method signatures. */
    assert(!strcmp(descriptor->version, "1.0.0"));
    assert(!strcmp(descriptor->records[0].fields[0].type, "integer"));
    rejected(path, "null", "NATIVE_ABI");
    rejected(path, "abi", "NATIVE_ABI");
    rejected(path, "short", "NATIVE_ABI");
    rejected(path, "null_name", "NATIVE_METADATA");
    rejected(path, "bad_name", "NATIVE_METADATA");
    rejected(path, "bad_version", "NATIVE_METADATA");
    rejected(path, "unknown", "NATIVE_SCHEMA");
    rejected(path, "injection", "NATIVE_SCHEMA");
    rejected(path, "duplicate_field", "NATIVE_METADATA");
    rejected(path, "duplicate_method", "NATIVE_METADATA");
    rejected(path, "reserved_method", "NATIVE_METADATA");
    rejected(path, "reserved_field", "NATIVE_METADATA");
    rejected(path, "reserved_record", "NATIVE_METADATA");
    rejected(path, "primitive_record", "NATIVE_METADATA");
    rejected(path, "null_handler", "NATIVE_METADATA");
    rejected(path, "null_fields", "NATIVE_LIMIT");
    rejected(path, "count", "NATIVE_LIMIT");
    rejected(path, "long_type", "NATIVE_SCHEMA");
    rejected(path, "long_description", "NATIVE_METADATA");
    rejected(path, "depth", "NATIVE_LIMIT");
    mode("valid");
    assert(!ws_native_library_open(argv[2], error, sizeof error));
    assert(strstr(error, "NATIVE_ENTRY"));
    assert(!ws_native_library_open("/missing/ws/native/library", error, sizeof error));
    assert(strstr(error, "NATIVE_LOAD"));
    lua_State *L = luaL_newstate();
    assert(L);
    luaL_openlibs(L);
    validate(library, L, "check", "return {value=42}", 0, 1, NULL);
    validate(library, L, "check", "return {value=42,next={value=7},tags={'a','b'},meta={x=1.5}},nil", 0, 1,
             NULL);
    validate(library, L, "check", "return {value=42},'note',true", 0, 0, "NATIVE_ARITY");
    validate(library, L, "check", "return", 0, 0, "NATIVE_ARITY");
    validate(library, L, "check", "return {value=1.5}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "return {value='42'}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "return {}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "return {value=42,extra=true}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "return setmetatable({value=42},{})", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "local t={value=42};t.next=t;return t", 0, 0, "NATIVE_TYPE");
    validate(library, L, "check", "return {value=42},true", 1, 1, NULL);
    validate(library, L, "check", "return {value=42}", 1, 1, NULL);
    validate(library, L, "check", "return {value=42},'bad'", 1, 0, "NATIVE_TYPE");
    validate(library, L, "arrays", "return {1,2,3},{key='value'}", 0, 1, NULL);
    validate(library, L, "arrays", "return {[1]=1,[3]=3},{}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "arrays", "return {1,2},{[1]='value'}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "arrays", "return", 1, 1, NULL);
    validate(library, L, "arrays", "return nil", 1, 0, "NATIVE_ARITY");
    validate(library, L, "any_value", "return nil", 0, 1, NULL);
    validate(library, L, "any_value", "return", 0, 0, "NATIVE_ARITY");
    validate(library, L, "any_value", "return {x={1,2,'x'},[3]=false}", 0, 1, NULL);
    validate(library, L, "any_value", "return math.huge", 0, 0, "NATIVE_TYPE");
    validate(library, L, "any_value", "return function()end", 0, 0, "NATIVE_TYPE");
    validate(library, L, "any_value", "return {[true]='bad'}", 0, 0, "NATIVE_TYPE");
    validate(library, L, "any_value", "local t={};local c=t;for i=1,49 do c.x={};c=c.x end;return t", 0, 0,
             "NATIVE_LIMIT");
    validate(library, L, "any_value", "local t={};for i=1,50001 do t[i]=i end;return t", 0, 0,
             "NATIVE_LIMIT");
    WsBufLimits limits;
    ws_buf_limits_default(&limits);
    WsBufPool *pool = ws_buf_pool_create(&limits, NULL, NULL, error, sizeof error);
    assert(pool);
    WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
    assert(owner);
    ws_bytebuf_bind(L, owner);
    WsByteBuf *buffer = NULL;
    assert(ws_buf_new(owner, 16, 16, &buffer, error, sizeof error));
    assert(ws_buf_write(buffer, "native", 6, error, sizeof error));
    lua_settop(L, 0);
    ws_bytebuf_push(L, buffer);
    const WsNativeMethodV1 *method = ws_native_method_find(library, "buffer");
    assert(ws_native_validate_values(library, method, L, 1, 1, 0, error, sizeof error));
    assert(ws_native_validate_values(library, ws_native_method_find(library, "any_value"), L, 1, 1, 0, error,
                                     sizeof error));
    lua_newuserdatauv(L, 1, 0);
    assert(!ws_native_validate_values(library, method, L, 2, 1, 0, error, sizeof error));
    ws_buf_release(buffer);
    lua_settop(L, 0);
    assert(ws_native_push_schema(L, library) == 1);
    assert(lua_gettop(L) == 1);
    lua_getfield(L, -1, "contract_id");
    assert(!strcmp(lua_tostring(L, -1), original));
    lua_pop(L, 1);
    lua_getfield(L, -1, "methods");
    assert(lua_rawlen(L, -1) == 4);
    lua_pop(L, 1);
    lua_close(L);
    ws_buf_owner_close(owner);
    ws_buf_owner_release(owner);
    ws_buf_pool_trim(pool);
    ws_buf_pool_release(pool);
    ws_native_library_release(library);
    puts("native library: real loader, immutable metadata, contracts and value boundaries passed");
    return 0;
}
#endif
