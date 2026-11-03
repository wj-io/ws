#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include "library.h"
#include "buffer/bytebuf.h"
#include "lauxlib.h"
#include <dlfcn.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
enum {
    MAX_RECORDS = 256,
    MAX_METHODS = 256,
    MAX_FIELDS = 128,
    MAX_TOTAL_FIELDS = 8192,
    MAX_TYPE = 1024,
    MAX_DESCRIPTION = 4096,
    MAX_METADATA = 4194304,
    MAX_TYPE_NODES = 32768,
    MAX_DEPTH = 48,
    MAX_VALUE_NODES = 100000
};
enum TypeKind { T_BOOLEAN, T_INTEGER, T_NUMBER, T_STRING, T_BUFFER, T_ANY, T_NIL, T_RECORD, T_ARRAY, T_MAP };
typedef struct Type {
    enum TypeKind kind;
    bool nullable;
    size_t record;
    struct Type *element, *next;
} Type;
typedef struct RecordTypes {
    Type **fields;
} RecordTypes;
typedef struct MethodTypes {
    Type **parameters, **returns;
} MethodTypes;
struct WsNativeLibrary {
    void *handle;
    char *path;
    WsNativeModuleV1 descriptor;
    RecordTypes *record_types;
    MethodTypes *method_types;
    Type *types;
    size_t type_nodes, metadata_bytes, total_fields;
    char contract[25];
};
static int fail(char *error, size_t capacity, const char *format, ...) {
    if (error && capacity) {
        va_list args;
        va_start(args, format);
        vsnprintf(error, capacity, format, args);
        va_end(args);
    }
    return 0;
}
static bool letter(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static bool digit(unsigned char c) { return c >= '0' && c <= '9'; }
static bool identifier(const char *s) {
    if (!s || !letter((unsigned char)*s) || strlen(s) > 80 || !strncmp(s, "__ws_", 5))
        return false;
    for (const char *p = s + 1; *p; p++)
        if (!letter((unsigned char)*p) && !digit((unsigned char)*p))
            return false;
    static const char *reserved[] = {
        "and",  "break", "do",    "else",       "elseif",   "end",       "false", "for",    "function",
        "goto", "if",    "in",    "local",      "nil",      "not",       "or",    "repeat", "return",
        "then", "true",  "until", "while",      "record",   "interface", "enum",  "type",   "global",
        "as",   "is",    "where", "metamethod", "macroexp", NULL};
    for (size_t i = 0; reserved[i]; i++)
        if (!strcmp(s, reserved[i]))
            return false;
    return true;
}
static bool primitive(const char *s) {
    const char *names[] = {"boolean", "integer", "number", "string", "ByteBuf", "any", "nil", NULL};
    for (size_t i = 0; names[i]; i++)
        if (!strcmp(names[i], s))
            return true;
    return false;
}
static bool utf8(const unsigned char *p, size_t n) {
    for (size_t i = 0; i < n;) {
        unsigned char c = p[i];
        if (c < 128) {
            ++i;
            continue;
        }
        size_t width = c >= 0xc2 && c <= 0xdf   ? 2
                       : c >= 0xe0 && c <= 0xef ? 3
                       : c >= 0xf0 && c <= 0xf4 ? 4
                                                : 0;
        if (!width || width > n - i)
            return false;
        for (size_t j = 1; j < width; j++)
            if ((p[i + j] & 0xc0) != 0x80)
                return false;
        if ((c == 0xe0 && p[i + 1] < 0xa0) || (c == 0xed && p[i + 1] >= 0xa0) ||
            (c == 0xf0 && p[i + 1] < 0x90) || (c == 0xf4 && p[i + 1] >= 0x90))
            return false;
        i += width;
    }
    return true;
}
static char *copy_text(WsNativeLibrary *l, const char *source, size_t maximum, bool required, char *error,
                       size_t capacity) {
    if (!source) {
        if (required) {
            fail(error, capacity, "NATIVE_METADATA: required string is NULL");
            return NULL;
        }
        source = "";
    }
    size_t size = strnlen(source, maximum + 1);
    if (size > maximum || (required && !size) || !utf8((const unsigned char *)source, size)) {
        fail(error, capacity, "NATIVE_METADATA: invalid/oversized UTF-8 string");
        return NULL;
    }
    if (size + 1 > MAX_METADATA - l->metadata_bytes) {
        fail(error, capacity, "NATIVE_LIMIT: metadata exceeds 4MiB");
        return NULL;
    }
    char *copy = malloc(size + 1);
    if (!copy) {
        fail(error, capacity, "NATIVE_MEMORY");
        return NULL;
    }
    memcpy(copy, source, size + 1);
    l->metadata_bytes += size + 1;
    return copy;
}
static size_t record_index(const WsNativeLibrary *l, const char *name) {
    for (size_t i = 0; i < l->descriptor.record_count; i++)
        if (!strcmp(l->descriptor.records[i].name, name))
            return i;
    return SIZE_MAX;
}
typedef struct Parser {
    WsNativeLibrary *library;
    const char *at;
    char *error;
    size_t capacity;
} Parser;
static void space(Parser *p) {
    while (*p->at == ' ' || *p->at == '\t')
        ++p->at;
}
static Type *new_type(Parser *p, enum TypeKind kind) {
    if (p->library->type_nodes == MAX_TYPE_NODES) {
        fail(p->error, p->capacity, "NATIVE_LIMIT: schema nodes exceed 32768");
        return NULL;
    }
    Type *t = calloc(1, sizeof *t);
    if (!t) {
        fail(p->error, p->capacity, "NATIVE_MEMORY");
        return NULL;
    }
    t->kind = kind;
    t->next = p->library->types;
    p->library->types = t;
    ++p->library->type_nodes;
    return t;
}
static Type *parse_type(Parser *p, unsigned depth) {
    if (depth >= MAX_DEPTH) {
        fail(p->error, p->capacity, "NATIVE_LIMIT: type nesting exceeds 48");
        return NULL;
    }
    space(p);
    Type *t = NULL;
    if (*p->at == '{') {
        ++p->at;
        space(p);
        if (strncmp(p->at, "string", 6) || letter((unsigned char)p->at[6]) || digit((unsigned char)p->at[6]))
            goto syntax;
        p->at += 6;
        space(p);
        if (*p->at++ != ':')
            goto syntax;
        t = new_type(p, T_MAP);
        if (!t)
            return NULL;
        t->element = parse_type(p, depth + 1);
        if (!t->element)
            return NULL;
        space(p);
        if (*p->at != '}')
            goto syntax;
        ++p->at;
    } else {
        char name[81];
        size_t n = 0;
        if (!letter((unsigned char)*p->at))
            goto syntax;
        while (letter((unsigned char)*p->at) || digit((unsigned char)*p->at)) {
            if (n == 80)
                goto syntax;
            name[n++] = *p->at++;
        }
        name[n] = 0;
        const char *names[] = {"boolean", "integer", "number", "string", "ByteBuf", "any", "nil"};
        size_t kind;
        for (kind = 0; kind < 7; kind++)
            if (!strcmp(name, names[kind]))
                break;
        t = new_type(p, kind < 7 ? (enum TypeKind)kind : T_RECORD);
        if (!t)
            return NULL;
        if (kind == 7) {
            t->record = record_index(p->library, name);
            if (t->record == SIZE_MAX) {
                fail(p->error, p->capacity, "NATIVE_SCHEMA: unknown record %s", name);
                return NULL;
            }
        }
    }
    for (;;) {
        space(p);
        if (*p->at == '?') {
            if (t->nullable)
                goto syntax;
            t->nullable = true;
            ++p->at;
        } else if (*p->at == '[') {
            ++p->at;
            space(p);
            if (*p->at != ']')
                goto syntax;
            ++p->at;
            if (++depth >= MAX_DEPTH) {
                fail(p->error, p->capacity, "NATIVE_LIMIT: type nesting exceeds 48");
                return NULL;
            }
            Type *array = new_type(p, T_ARRAY);
            if (!array)
                return NULL;
            array->element = t;
            t = array;
        } else
            break;
    }
    return t;
syntax:
    fail(p->error, p->capacity, "NATIVE_SCHEMA: invalid type grammar");
    return NULL;
}
static int append_type(const WsNativeLibrary *l, const Type *t, char *out, size_t capacity, size_t *used) {
    const char *text = NULL;
    static const char *names[] = {"boolean", "integer", "number", "string", "ByteBuf", "any", "nil"};
    if (t->kind <= T_NIL)
        text = names[t->kind];
    else if (t->kind == T_RECORD)
        text = l->descriptor.records[t->record].name;
    if (text) {
        size_t n = strlen(text);
        if (n >= capacity - *used)
            return 0;
        memcpy(out + *used, text, n);
        *used += n;
    } else if (t->kind == T_ARRAY) {
        if (!append_type(l, t->element, out, capacity, used) || 2 >= capacity - *used)
            return 0;
        memcpy(out + *used, "[]", 2);
        *used += 2;
    } else {
        if (8 >= capacity - *used)
            return 0;
        memcpy(out + *used, "{string:", 8);
        *used += 8;
        if (!append_type(l, t->element, out, capacity, used) || 1 >= capacity - *used)
            return 0;
        out[(*used)++] = '}';
    }
    if (t->nullable) {
        if (1 >= capacity - *used)
            return 0;
        out[(*used)++] = '?';
    }
    out[*used] = 0;
    return 1;
}
static bool bounded_type(const Type *type, unsigned depth) {
    if (depth >= MAX_DEPTH)
        return false;
    return (type->kind != T_ARRAY && type->kind != T_MAP) || bounded_type(type->element, depth + 1);
}
static Type *compile_type(WsNativeLibrary *l, const char *source, char **canonical, char *error,
                          size_t capacity) {
    if (!source || !strnlen(source, MAX_TYPE + 1) || strnlen(source, MAX_TYPE + 1) > MAX_TYPE) {
        fail(error, capacity, "NATIVE_SCHEMA: invalid type string length");
        return NULL;
    }
    Parser parser = {l, source, error, capacity};
    Type *type = parse_type(&parser, 0);
    if (!type)
        return NULL;
    space(&parser);
    if (*parser.at) {
        fail(error, capacity, "NATIVE_SCHEMA: trailing type syntax");
        return NULL;
    }
    if (!bounded_type(type, 0)) {
        fail(error, capacity, "NATIVE_LIMIT: type nesting exceeds 48");
        return NULL;
    }
    char text[MAX_TYPE + 1];
    size_t used = 0;
    if (!append_type(l, type, text, sizeof text, &used)) {
        fail(error, capacity, "NATIVE_LIMIT: canonical type length");
        return NULL;
    }
    *canonical = copy_text(l, text, MAX_TYPE, true, error, capacity);
    return *canonical ? type : NULL;
}
static int clone_fields(WsNativeLibrary *l, const WsNativeFieldV1 *source, size_t count,
                        const WsNativeFieldV1 **out, Type ***types, char *error, size_t capacity) {
    if (count > MAX_FIELDS || count > MAX_TOTAL_FIELDS - l->total_fields || (!source && count))
        return fail(error, capacity, "NATIVE_LIMIT: invalid field count (128 per list/8192 total)");
    l->total_fields += count;
    if (!count) {
        *out = NULL;
        *types = NULL;
        return 1;
    }
    WsNativeFieldV1 *fields = calloc(count, sizeof *fields);
    *out = fields;
    *types = calloc(count, sizeof **types);
    if (!fields || !*types)
        return fail(error, capacity, "NATIVE_MEMORY");
    for (size_t i = 0; i < count; i++) {
        fields[i].name = copy_text(l, source[i].name, 80, true, error, capacity);
        if (!fields[i].name)
            return 0;
        if (!identifier(fields[i].name))
            return fail(error, capacity, "NATIVE_METADATA: invalid/reserved field name %s", fields[i].name);
        for (size_t j = 0; j < i; j++)
            if (!strcmp(fields[i].name, fields[j].name))
                return fail(error, capacity, "NATIVE_METADATA: duplicate field %s", fields[i].name);
        fields[i].description = copy_text(l, source[i].description, MAX_DESCRIPTION, false, error, capacity);
        if (!fields[i].description)
            return 0;
        char *canonical = NULL;
        (*types)[i] = compile_type(l, source[i].type, &canonical, error, capacity);
        fields[i].type = canonical;
        if (!(*types)[i])
            return 0;
    }
    return 1;
}
static void free_fields(const WsNativeFieldV1 *fields, size_t count) {
    if (!fields)
        return;
    for (size_t i = 0; i < count; i++) {
        free((char *)fields[i].name);
        free((char *)fields[i].type);
        free((char *)fields[i].description);
    }
    free((void *)fields);
}
void ws_native_library_release(WsNativeLibrary *l) {
    if (!l)
        return;
    for (size_t i = 0; i < l->descriptor.record_count; i++) {
        if (l->descriptor.records) {
            free((char *)l->descriptor.records[i].name);
            free((char *)l->descriptor.records[i].description);
            free_fields(l->descriptor.records[i].fields, l->descriptor.records[i].field_count);
        }
        if (l->record_types)
            free(l->record_types[i].fields);
    }
    for (size_t i = 0; i < l->descriptor.method_count; i++) {
        if (l->descriptor.methods) {
            const WsNativeMethodV1 *m = &l->descriptor.methods[i];
            free((char *)m->name);
            free((char *)m->description);
            free_fields(m->parameters, m->parameter_count);
            free_fields(m->returns, m->return_count);
        }
        if (l->method_types) {
            free(l->method_types[i].parameters);
            free(l->method_types[i].returns);
        }
    }
    free((void *)l->descriptor.records);
    free((void *)l->descriptor.methods);
    free(l->record_types);
    free(l->method_types);
    free((char *)l->descriptor.name);
    free((char *)l->descriptor.version);
    free((char *)l->descriptor.description);
    while (l->types) {
        Type *next = l->types->next;
        free(l->types);
        l->types = next;
    }
    if (l->handle)
        dlclose(l->handle);
    free(l->path);
    free(l);
}
static void hash_byte(uint64_t *hash, unsigned char byte) {
    *hash ^= byte;
    *hash *= UINT64_C(1099511628211);
}
static void hash_string(uint64_t *hash, const char *text) {
    size_t n = strlen(text);
    for (unsigned i = 0; i < 8; i++)
        hash_byte(hash, (unsigned char)((uint64_t)n >> (i * 8)));
    for (size_t i = 0; i < n; i++)
        hash_byte(hash, (unsigned char)text[i]);
}
static int record_order(const void *a, const void *b) {
    return strcmp((*(const WsNativeRecordV1 *const *)a)->name, (*(const WsNativeRecordV1 *const *)b)->name);
}
static int method_order(const void *a, const void *b) {
    return strcmp((*(const WsNativeMethodV1 *const *)a)->name, (*(const WsNativeMethodV1 *const *)b)->name);
}
static int field_order(const void *a, const void *b) {
    return strcmp((*(const WsNativeFieldV1 *const *)a)->name, (*(const WsNativeFieldV1 *const *)b)->name);
}
static void fingerprint(WsNativeLibrary *l) {
    uint64_t hash = UINT64_C(14695981039346656037);
    hash_string(&hash, "ws-native-contract-v1");
    hash_string(&hash, l->descriptor.name);
    hash_string(&hash, l->descriptor.version);
    const WsNativeRecordV1 *records[MAX_RECORDS];
    for (size_t i = 0; i < l->descriptor.record_count; i++)
        records[i] = &l->descriptor.records[i];
    qsort(records, l->descriptor.record_count, sizeof *records, record_order);
    for (size_t i = 0; i < l->descriptor.record_count; i++) {
        hash_string(&hash, "record");
        hash_string(&hash, records[i]->name);
        const WsNativeFieldV1 *fields[MAX_FIELDS];
        for (size_t j = 0; j < records[i]->field_count; j++)
            fields[j] = &records[i]->fields[j];
        qsort(fields, records[i]->field_count, sizeof *fields, field_order);
        for (size_t j = 0; j < records[i]->field_count; j++) {
            hash_string(&hash, "field");
            hash_string(&hash, fields[j]->name);
            hash_string(&hash, fields[j]->type);
        }
        hash_string(&hash, "end-record");
    }
    const WsNativeMethodV1 *methods[MAX_METHODS];
    for (size_t i = 0; i < l->descriptor.method_count; i++)
        methods[i] = &l->descriptor.methods[i];
    qsort(methods, l->descriptor.method_count, sizeof *methods, method_order);
    for (size_t i = 0; i < l->descriptor.method_count; i++) {
        const WsNativeMethodV1 *m = methods[i];
        hash_string(&hash, "method");
        hash_string(&hash, m->name);
        for (size_t j = 0; j < m->parameter_count; j++) {
            hash_string(&hash, "parameter");
            hash_string(&hash, m->parameters[j].name);
            hash_string(&hash, m->parameters[j].type);
        }
        hash_string(&hash, "returns");
        for (size_t j = 0; j < m->return_count; j++) {
            hash_string(&hash, "return");
            hash_string(&hash, m->returns[j].name);
            hash_string(&hash, m->returns[j].type);
        }
        hash_string(&hash, "end-method");
    }
    snprintf(l->contract, sizeof l->contract, "fnv1a64:%016llx", (unsigned long long)hash);
}
static int snapshot(WsNativeLibrary *l, const WsNativeModuleV1 *d, char *error, size_t capacity) {
    if (!d || d->abi_version != WS_NATIVE_ABI_V1 || d->struct_size < sizeof *d)
        return fail(error, capacity, "NATIVE_ABI: descriptor version/size mismatch");
    if (d->record_count > MAX_RECORDS || d->method_count > MAX_METHODS || (!d->records && d->record_count) ||
        (!d->methods && d->method_count))
        return fail(error, capacity, "NATIVE_LIMIT: record/method count exceeds 256 or NULL array");
    l->descriptor = (WsNativeModuleV1){.abi_version = d->abi_version,
                                       .struct_size = sizeof *d,
                                       .record_count = d->record_count,
                                       .method_count = d->method_count,
                                       .create = d->create,
                                       .init = d->init,
                                       .destroy = d->destroy};
    l->descriptor.name = copy_text(l, d->name, 80, true, error, capacity);
    l->descriptor.version = copy_text(l, d->version, 128, true, error, capacity);
    l->descriptor.description = copy_text(l, d->description, MAX_DESCRIPTION, false, error, capacity);
    if (!l->descriptor.name || !l->descriptor.version || !l->descriptor.description)
        return 0;
    for (const char *p = l->descriptor.name; *p; p++)
        if (!letter((unsigned char)*p) && !digit((unsigned char)*p) && *p != '.' && *p != '-')
            return fail(error, capacity, "NATIVE_METADATA: invalid module name");
    for (const char *p = l->descriptor.version; *p; p++)
        if (!letter((unsigned char)*p) && !digit((unsigned char)*p) && *p != '.' && *p != '-' && *p != '+')
            return fail(error, capacity, "NATIVE_METADATA: invalid version token");
    WsNativeRecordV1 *records = calloc(d->record_count ? d->record_count : 1, sizeof *records);
    l->descriptor.records = records;
    WsNativeMethodV1 *methods = calloc(d->method_count ? d->method_count : 1, sizeof *methods);
    l->descriptor.methods = methods;
    l->record_types = calloc(d->record_count ? d->record_count : 1, sizeof *l->record_types);
    l->method_types = calloc(d->method_count ? d->method_count : 1, sizeof *l->method_types);
    if (!records || !methods || !l->record_types || !l->method_types)
        return fail(error, capacity, "NATIVE_MEMORY");
    for (size_t i = 0; i < d->record_count; i++) {
        records[i].name = copy_text(l, d->records[i].name, 80, true, error, capacity);
        records[i].description =
            copy_text(l, d->records[i].description, MAX_DESCRIPTION, false, error, capacity);
        if (!records[i].name || !records[i].description)
            return 0;
        if (!identifier(records[i].name) || primitive(records[i].name) || !strcmp(records[i].name, "Client"))
            return fail(error, capacity, "NATIVE_METADATA: invalid/reserved record name");
        for (size_t j = 0; j < i; j++)
            if (!strcmp(records[i].name, records[j].name))
                return fail(error, capacity, "NATIVE_METADATA: duplicate record %s", records[i].name);
    }
    for (size_t i = 0; i < d->record_count; i++) {
        records[i].field_count = d->records[i].field_count;
        if (!clone_fields(l, d->records[i].fields, records[i].field_count, &records[i].fields,
                          &l->record_types[i].fields, error, capacity))
            return 0;
    }
    for (size_t i = 0; i < d->method_count; i++) {
        const WsNativeMethodV1 *source = &d->methods[i];
        WsNativeMethodV1 *m = &methods[i];
        m->name = copy_text(l, source->name, 80, true, error, capacity);
        m->description = copy_text(l, source->description, MAX_DESCRIPTION, false, error, capacity);
        if (!m->name || !m->description)
            return 0;
        if (!identifier(m->name) || !source->handler)
            return fail(error, capacity, "NATIVE_METADATA: invalid/reserved method or NULL handler");
        for (size_t j = 0; j < i; j++)
            if (!strcmp(m->name, methods[j].name))
                return fail(error, capacity, "NATIVE_METADATA: duplicate method %s", m->name);
        m->handler = source->handler;
        m->parameter_count = source->parameter_count;
        m->return_count = source->return_count;
        if (!clone_fields(l, source->parameters, m->parameter_count, &m->parameters,
                          &l->method_types[i].parameters, error, capacity) ||
            !clone_fields(l, source->returns, m->return_count, &m->returns, &l->method_types[i].returns,
                          error, capacity))
            return 0;
    }
    fingerprint(l);
    return 1;
}
WsNativeLibrary *ws_native_library_open(const char *path, char *error, size_t capacity) {
    if (error && capacity)
        error[0] = 0;
    if (!path || !*path) {
        fail(error, capacity, "NATIVE_LOAD: library path required");
        return NULL;
    }
    char canonical[PATH_MAX];
    if (!realpath(path, canonical)) {
        fail(error, capacity, "NATIVE_LOAD: cannot resolve library path");
        return NULL;
    }
    WsNativeLibrary *l = calloc(1, sizeof *l);
    if (!l) {
        fail(error, capacity, "NATIVE_MEMORY");
        return NULL;
    }
    l->path = strdup(canonical);
    if (!l->path) {
        fail(error, capacity, "NATIVE_MEMORY");
        goto bad;
    }
    l->handle = dlopen(canonical, RTLD_NOW | RTLD_LOCAL);
    if (!l->handle) {
        fail(error, capacity, "NATIVE_LOAD: %s", dlerror());
        goto bad;
    }
    dlerror();
    void *symbol = dlsym(l->handle, "ws_native_module_v1");
    const char *reason = dlerror();
    if (reason || !symbol) {
        fail(error, capacity, "NATIVE_ENTRY: ws_native_module_v1 is required");
        goto bad;
    }
    WsNativeEntryV1 entry = NULL;
    _Static_assert(sizeof entry == sizeof symbol, "POSIX function pointer size");
    memcpy(&entry, &symbol, sizeof entry);
    if (!snapshot(l, entry(), error, capacity))
        goto bad;
    return l;
bad:
    ws_native_library_release(l);
    return NULL;
}
const char *ws_native_library_path(const WsNativeLibrary *l) { return l ? l->path : NULL; }
const WsNativeModuleV1 *ws_native_library_descriptor(const WsNativeLibrary *l) {
    return l ? &l->descriptor : NULL;
}
const WsNativeMethodV1 *ws_native_method_find(const WsNativeLibrary *l, const char *name) {
    if (l && name)
        for (size_t i = 0; i < l->descriptor.method_count; i++)
            if (!strcmp(name, l->descriptor.methods[i].name))
                return &l->descriptor.methods[i];
    return NULL;
}
const char *ws_native_contract_id(const WsNativeLibrary *l) { return l ? l->contract : NULL; }

typedef struct Validation {
    const WsNativeLibrary *library;
    lua_State *L;
    const void *ancestors[MAX_DEPTH];
    size_t nodes;
    char *error;
    size_t capacity;
} Validation;
static int invalid_value(Validation *v, const char *reason) {
    return fail(v->error, v->capacity, "NATIVE_TYPE: %s", reason);
}
static int plain_table(Validation *v, int index, unsigned depth) {
    if (depth >= MAX_DEPTH)
        return fail(v->error, v->capacity, "NATIVE_LIMIT: value depth exceeds 48");
    if (lua_getmetatable(v->L, index)) {
        lua_pop(v->L, 1);
        return invalid_value(v, "table metatables are forbidden");
    }
    const void *identity = lua_topointer(v->L, index);
    for (unsigned i = 0; i < depth; i++)
        if (v->ancestors[i] == identity)
            return invalid_value(v, "cyclic table");
    v->ancestors[depth] = identity;
    return 1;
}
static int codec_value(Validation *v, int index, unsigned depth) {
    lua_State *L = v->L;
    index = lua_absindex(L, index);
    if (++v->nodes > MAX_VALUE_NODES)
        return fail(v->error, v->capacity, "NATIVE_LIMIT: value nodes exceed 100000");
    switch (lua_type(L, index)) {
    case LUA_TNIL:
    case LUA_TBOOLEAN:
        return 1;
    case LUA_TNUMBER:
        return isfinite(lua_tonumber(L, index)) ? 1 : invalid_value(v, "non-finite number");
    case LUA_TSTRING: {
        size_t n;
        lua_tolstring(L, index, &n);
        return n <= UINT32_MAX ? 1 : invalid_value(v, "string too large");
    }
    case LUA_TUSERDATA:
        return ws_bytebuf_test(L, index) ? 1 : invalid_value(v, "only open ByteBuf userdata is accepted");
    case LUA_TTABLE:
        if (!plain_table(v, index, depth))
            return 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            if (lua_type(L, -2) != LUA_TSTRING && !lua_isinteger(L, -2)) {
                lua_pop(L, 2);
                return invalid_value(v, "invalid table key/value");
            }
            if (!codec_value(v, -2, depth + 1) || !codec_value(v, -1, depth + 1)) {
                lua_pop(L, 2);
                return 0;
            }
            lua_pop(L, 1);
        }
        return 1;
    default:
        return invalid_value(v, "unsupported value kind");
    }
}
static bool accepts_nil(const Type *type) {
    return type->nullable || type->kind == T_ANY || type->kind == T_NIL;
}
static int typed_value(Validation *v, const Type *t, int index, unsigned depth) {
    lua_State *L = v->L;
    index = lua_absindex(L, index);
    if (++v->nodes > MAX_VALUE_NODES)
        return fail(v->error, v->capacity, "NATIVE_LIMIT: value nodes exceed 100000");
    if (lua_isnil(L, index))
        return accepts_nil(t) ? 1 : invalid_value(v, "unexpected nil");
    switch (t->kind) {
    case T_ANY:
        return 1;
    case T_NIL:
        return invalid_value(v, "expected nil");
    case T_BOOLEAN:
        return lua_type(L, index) == LUA_TBOOLEAN ? 1 : invalid_value(v, "expected boolean");
    case T_INTEGER:
        return lua_isinteger(L, index) ? 1 : invalid_value(v, "expected integer");
    case T_NUMBER:
        return lua_type(L, index) == LUA_TNUMBER ? 1 : invalid_value(v, "expected number");
    case T_STRING:
        return lua_type(L, index) == LUA_TSTRING ? 1 : invalid_value(v, "expected string");
    case T_BUFFER:
        return ws_bytebuf_test(L, index) ? 1 : invalid_value(v, "expected open ByteBuf");
    default:
        break;
    }
    if (lua_type(L, index) != LUA_TTABLE)
        return invalid_value(v, "expected plain table");
    if (depth >= MAX_DEPTH)
        return fail(v->error, v->capacity, "NATIVE_LIMIT: value depth exceeds 48");
    if (t->kind == T_ARRAY || t->kind == T_MAP) {
        size_t length = t->kind == T_ARRAY ? lua_rawlen(L, index) : 0, count = 0;
        lua_pushnil(L);
        while (lua_next(L, index)) {
            bool key = t->kind == T_MAP ? lua_type(L, -2) == LUA_TSTRING
                                        : lua_isinteger(L, -2) && lua_tointeger(L, -2) > 0 &&
                                              (uint64_t)lua_tointeger(L, -2) <= length;
            if (!key) {
                lua_pop(L, 2);
                return invalid_value(v, "invalid array/map element");
            }
            if (!typed_value(v, t->element, -1, depth + 1)) {
                lua_pop(L, 2);
                return 0;
            }
            ++count;
            lua_pop(L, 1);
        }
        return t->kind == T_MAP || count == length ? 1 : invalid_value(v, "array must be dense");
    }
    const WsNativeRecordV1 *record = &v->library->descriptor.records[t->record];
    bool present[MAX_FIELDS] = {0};
    lua_pushnil(L);
    while (lua_next(L, index)) {
        size_t field = record->field_count, n = 0;
        const char *name = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &n) : NULL;
        if (name)
            for (size_t i = 0; i < record->field_count; i++)
                if (strlen(record->fields[i].name) == n && !memcmp(name, record->fields[i].name, n)) {
                    field = i;
                    break;
                }
        if (field == record->field_count) {
            lua_pop(L, 2);
            return invalid_value(v, "unknown record field");
        }
        present[field] = true;
        if (!typed_value(v, v->library->record_types[t->record].fields[field], -1, depth + 1)) {
            lua_pop(L, 2);
            return 0;
        }
        lua_pop(L, 1);
    }
    for (size_t i = 0; i < record->field_count; i++)
        if (!present[i] && !accepts_nil(v->library->record_types[t->record].fields[i]))
            return invalid_value(v, "missing required record field");
    return 1;
}
int ws_native_validate_values(const WsNativeLibrary *l, const WsNativeMethodV1 *method, lua_State *L,
                              int first, int count, int returns, char *error, size_t capacity) {
    if (error && capacity)
        error[0] = 0;
    if (!l || !method || !L || count < 0)
        return fail(error, capacity, "NATIVE_TYPE: invalid validation input");
    size_t position = l->descriptor.method_count;
    for (size_t i = 0; i < l->descriptor.method_count; i++)
        if (method == &l->descriptor.methods[i]) {
            position = i;
            break;
        }
    if (position == l->descriptor.method_count)
        return fail(error, capacity, "NATIVE_TYPE: method does not belong to library");
    size_t expected = returns ? method->return_count : method->parameter_count;
    Type *const *types = returns ? l->method_types[position].returns : l->method_types[position].parameters;
    size_t required = expected;
    while (required && types[required - 1]->nullable)
        --required;
    if ((size_t)count < required || (size_t)count > expected)
        return fail(error, capacity, "NATIVE_ARITY: expected %zu..%zu values, received %d", required,
                    expected, count);
    int top = lua_gettop(L);
    first = lua_absindex(L, first);
    if (first < 1 || (count && ((size_t)first + (size_t)count - 1 > (size_t)top)))
        return fail(error, capacity, "NATIVE_ARITY: value range is outside stack");
    if (!lua_checkstack(L, MAX_DEPTH * 3 + 8))
        return fail(error, capacity, "NATIVE_MEMORY: validation stack");
    Validation v = {.library = l, .L = L, .error = error, .capacity = capacity};
    int valid = 1;
    for (int i = 0; i < count && valid; i++)
        valid = codec_value(&v, first + i, 0);
    v.nodes = 0;
    for (int i = 0; i < count && valid; i++)
        valid = typed_value(&v, types[i], first + i, 0);
    lua_settop(L, top);
    return valid;
}
static void set_string(lua_State *L, const char *name, const char *text) {
    lua_pushstring(L, text);
    lua_setfield(L, -2, name);
}
static void push_fields(lua_State *L, const WsNativeFieldV1 *fields, size_t count) {
    lua_createtable(L, (int)count, 0);
    for (size_t i = 0; i < count; i++) {
        lua_createtable(L, 0, 3);
        set_string(L, "name", fields[i].name);
        set_string(L, "type", fields[i].type);
        set_string(L, "description", fields[i].description);
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
}
int ws_native_push_schema(lua_State *L, const WsNativeLibrary *l) {
    lua_createtable(L, 0, 6);
    set_string(L, "name", l->descriptor.name);
    set_string(L, "version", l->descriptor.version);
    set_string(L, "description", l->descriptor.description);
    set_string(L, "contract_id", l->contract);
    lua_createtable(L, (int)l->descriptor.record_count, 0);
    for (size_t i = 0; i < l->descriptor.record_count; i++) {
        const WsNativeRecordV1 *r = &l->descriptor.records[i];
        lua_createtable(L, 0, 3);
        set_string(L, "name", r->name);
        set_string(L, "description", r->description);
        push_fields(L, r->fields, r->field_count);
        lua_setfield(L, -2, "fields");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "records");
    lua_createtable(L, (int)l->descriptor.method_count, 0);
    for (size_t i = 0; i < l->descriptor.method_count; i++) {
        const WsNativeMethodV1 *m = &l->descriptor.methods[i];
        lua_createtable(L, 0, 4);
        set_string(L, "name", m->name);
        set_string(L, "description", m->description);
        push_fields(L, m->parameters, m->parameter_count);
        lua_setfield(L, -2, "parameters");
        push_fields(L, m->returns, m->return_count);
        lua_setfield(L, -2, "returns");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "methods");
    return 1;
}
