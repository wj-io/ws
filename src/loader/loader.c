#define _XOPEN_SOURCE 700
#include "loader.h"
#include "lauxlib.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

enum {
    WS_MAX_FILES = 16384,
    WS_MAX_DEPTH = 64,
    WS_MAX_FILE_BYTES = 4 * 1024 * 1024,
    WS_MAX_SOURCE_BYTES = 64 * 1024 * 1024
};

typedef struct {
    char *path, *display_path;
    const char *text;
    size_t length, line_count, binding_count;
    const unsigned char *lines;
    struct SourceBinding *bindings;
} WsSourceMap;
typedef struct SourceBinding {
    const unsigned char *name;
    size_t length;
    unsigned start, end, kind;
} SourceBinding;

typedef struct {
    char *relative;
    char *canonical;
    char *scope_directory;
    char *bytes;
    size_t length;
    char *owner;
    bool public_scope;
    bool declaration;
    bool metadata;
    bool admin_builtin_only;
    char *source_tag;
    WsSourceMap *map;
} Source;

typedef struct {
    Source *files;
    size_t count;
    size_t capacity;
    size_t bytes;
    char error[1024];
} Capture;

typedef struct AdminAttachment {
    Source files[2];
    size_t charge;
    struct AdminAttachment *next;
} AdminAttachment;

struct WsLoader {
    char *root;
    char *definition;
    Capture capture;
    AdminAttachment *admin;
    size_t admin_count,admin_bytes;
    WsNativeRequire native;
    WsNativeRequire library;
    WsLibraryContains library_contains;
    WsLibraryCaller library_caller;
    WsLibrarySourceLookup library_source;
    void *library_context;
    bool tool;
    bool script;
    bool tool_started;
    void *native_context;
#ifdef WS_LOADER_TESTING
    unsigned char override_key;
#endif
    char error[1024];
};

static void errorf(char *error, size_t size, const char *format, ...) {
    va_list args;
    va_start(args, format);
    if (size) vsnprintf(error, size, format, args);
    va_end(args);
}

static char *copy_string(const char *value) {
    size_t size = strlen(value) + 1;
    char *result = malloc(size);
    if (result) memcpy(result, value, size);
    return result;
}

static bool contained(const char *root, const char *path) {
    size_t length = strlen(root);
    if (length == 1 && root[0] == '/') return path[0] == '/';
    return strncmp(root, path, length) == 0 &&
           (path[length] == '/' || path[length] == '\0');
}

static bool join_path(char result[PATH_MAX], const char *left,
                       const char *right) {
    int count = snprintf(result, PATH_MAX, "%s%s%s", left,
                         right[0] ? "/" : "", right);
    return count >= 0 && count < PATH_MAX;
}

static bool lua_filename(const char *name) {
    size_t length = strlen(name);
    return length >= 4 && strcmp(name + length - 4, ".lua") == 0;
}

static bool map_filename(const char *name) {
    size_t length = strlen(name);
    return length > 6 && !strcmp(name + length - 6, ".wsmap");
}

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static bool test_source_path(const char *path) {
    const char *name = base_name(path);
    size_t length = strlen(name);
    return (length>=9&&(!strcmp(name+length-9,".test.lua")||!strcmp(name+length-9,"_test.lua")))||
           (length>=8&&(!strcmp(name+length-8,".test.ws")||!strcmp(name+length-8,"_test.ws")));
}
static bool canonical_test_path(const char *path) {
    size_t n=strlen(path);return (n>=9&&!strcmp(path+n-9,".test.lua"))||(n>=8&&!strcmp(path+n-8,".test.ws"));
}
static bool gen_source_path(const char *path) {
    size_t n=strlen(path);return (n>=8&&!strcmp(path+n-8,".gen.lua"))||(n>=7&&!strcmp(path+n-7,".gen.ws"));
}
static bool source_test(const Source *s) {return test_source_path(s->relative)||test_source_path(s->canonical)||(s->map&&test_source_path(s->map->path));}
static bool source_canonical_test(const Source *s) {return canonical_test_path(s->relative)||canonical_test_path(s->canonical)||(s->map&&canonical_test_path(s->map->path));}
static bool source_gen(const Source *s) {return gen_source_path(s->relative)||gen_source_path(s->canonical)||(s->map&&gen_source_path(s->map->path));}
static bool valid_relative_path(const char *path);

static void source_free(Source *source) {
    if (source->map) {
        free(source->map->path);free(source->map->display_path);
        free(source->map->bindings);free(source->map);
    }
    free(source->relative);
    free(source->canonical);
    free(source->scope_directory);
    free(source->bytes);
    free(source->owner);
    free(source->source_tag);
    memset(source, 0, sizeof(*source));
}

static void capture_free(Capture *capture) {
    for (size_t i = 0; i < capture->count; ++i)
        source_free(&capture->files[i]);
    free(capture->files);
    memset(capture, 0, sizeof(*capture));
}

static bool same_stat(const struct stat *left, const struct stat *right) {
    if (left->st_dev != right->st_dev || left->st_ino != right->st_ino ||
        left->st_size != right->st_size || left->st_mode != right->st_mode)
        return false;
#if defined(__APPLE__) && __DARWIN_C_LEVEL >= __DARWIN_C_FULL
    return left->st_mtimespec.tv_sec == right->st_mtimespec.tv_sec &&
           left->st_mtimespec.tv_nsec == right->st_mtimespec.tv_nsec &&
           left->st_ctimespec.tv_sec == right->st_ctimespec.tv_sec &&
           left->st_ctimespec.tv_nsec == right->st_ctimespec.tv_nsec;
#elif defined(__APPLE__)
    return left->st_mtime == right->st_mtime &&
           left->st_mtimensec == right->st_mtimensec &&
           left->st_ctime == right->st_ctime &&
           left->st_ctimensec == right->st_ctimensec;
#else
    return left->st_mtim.tv_sec == right->st_mtim.tv_sec &&
           left->st_mtim.tv_nsec == right->st_mtim.tv_nsec &&
           left->st_ctim.tv_sec == right->st_ctim.tv_sec &&
           left->st_ctim.tv_nsec == right->st_ctim.tv_nsec;
#endif
}

static bool read_source(Capture *capture, const char *path,
                          const char *canonical, char **bytes, size_t *length) {
    int flags = O_RDONLY | O_NONBLOCK;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(path, flags);
    if (fd < 0) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_MISSING: %s: %s", path, strerror(errno));
        return false;
    }
    struct stat before, after, path_stat;
    if (fstat(fd, &before) || !S_ISREG(before.st_mode) || before.st_size < 0 ||
        before.st_size > (map_filename(path) ? 8 * 1024 * 1024 : WS_MAX_FILE_BYTES)) {
        close(fd);
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_LIMIT: source is not a bounded regular file: %s", path);
        return false;
    }
    size_t size = (size_t)before.st_size;
    if (size > WS_MAX_SOURCE_BYTES - capture->bytes) {
        close(fd);
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_LIMIT: source root exceeds byte budget");
        return false;
    }
    char *result = malloc(size + 1);
    if (!result) {
        close(fd);
        errorf(capture->error, sizeof(capture->error), "OUT_OF_MEMORY");
        return false;
    }
    size_t offset = 0;
    while (offset < size) {
        ssize_t amount = read(fd, result + offset, size - offset);
        if (amount < 0 && errno == EINTR) continue;
        if (amount <= 0) break;
        offset += (size_t)amount;
    }
    char extra;
    ssize_t end;
    do { end = read(fd, &extra, 1); } while (end < 0 && errno == EINTR);
    char actual[PATH_MAX];
    bool stable = offset == size && end == 0 && fstat(fd, &after) == 0 &&
        same_stat(&before, &after) && realpath(path, actual) &&
        strcmp(actual, canonical) == 0 && stat(actual, &path_stat) == 0 &&
        same_stat(&after, &path_stat);
    close(fd);
    if (!stable) {
        free(result);
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_CHANGED: file changed while capturing: %s", path);
        return false;
    }
    result[size] = '\0';
    *bytes = result;
    *length = size;
    capture->bytes += size;
    return true;
}

static bool append_source(Capture *capture, const char *root,
                            const char *relative, const char *directory) {
    if (capture->count == WS_MAX_FILES) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_LIMIT: too many Lua source files");
        return false;
    }
    char path[PATH_MAX], actual[PATH_MAX];
    if (!join_path(path, root, relative) || !realpath(path, actual)) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_MISSING: %s", relative);
        return false;
    }
    if (!contained(root, actual)) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_OUTSIDE_ROOT: %s", relative);
        return false;
    }
    if (capture->count == capture->capacity) {
        size_t capacity = capture->capacity ? capture->capacity * 2 : 32;
        Source *files = realloc(capture->files, capacity * sizeof(*files));
        if (!files) {
            errorf(capture->error, sizeof(capture->error), "OUT_OF_MEMORY");
            return false;
        }
        capture->files = files;
        capture->capacity = capacity;
    }
    Source *source = &capture->files[capture->count];
    memset(source, 0, sizeof(*source));
    source->relative = copy_string(relative);
    source->canonical = copy_string(actual);
    source->declaration = strcmp(base_name(relative), "package.wd") == 0;
    source->metadata = map_filename(relative);
    source->scope_directory = source->declaration ? copy_string(directory) : NULL;
    if (!source->relative || !source->canonical ||
        (source->declaration && !source->scope_directory) ||
        !read_source(capture, path, actual, &source->bytes, &source->length)) {
        if (!capture->error[0])
            errorf(capture->error, sizeof(capture->error), "OUT_OF_MEMORY");
        source_free(source);
        return false;
    }
    ++capture->count;
    return true;
}

static bool scan_directory(Capture *capture, const char *root,
                             const char *relative, const char **ancestors,
                             size_t depth) {
    if (depth >= WS_MAX_DEPTH) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_LIMIT: maximum source directory depth");
        return false;
    }
    char path[PATH_MAX], actual[PATH_MAX];
    if (!join_path(path, root, relative) || !realpath(path, actual)) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_MISSING: directory %s", relative);
        return false;
    }
    if (!contained(root, actual)) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_OUTSIDE_ROOT: directory %s", relative);
        return false;
    }
    for (size_t i = 0; i < depth; ++i) {
        if (strcmp(ancestors[i], actual) == 0) {
            errorf(capture->error, sizeof(capture->error),
                   "SOURCE_PATH_CYCLE: %s", relative);
            return false;
        }
    }
    ancestors[depth] = actual;
    DIR *directory = opendir(path);
    if (!directory) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_MISSING: directory %s: %s", relative, strerror(errno));
        return false;
    }
    bool success = true;
    struct dirent *entry;
    errno = 0;
    while ((entry = readdir(directory))) {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0) continue;
        char next_relative[PATH_MAX], next_path[PATH_MAX];
        int written = snprintf(next_relative, sizeof(next_relative), "%s%s%s",
                               relative, relative[0] ? "/" : "", entry->d_name);
        if (written < 0 || written >= PATH_MAX ||
            !join_path(next_path, root, next_relative)) {
            errorf(capture->error, sizeof(capture->error), "SOURCE_PATH_TOO_LONG");
            success = false;
            break;
        }
        struct stat status;
        if (stat(next_path, &status)) {
            errorf(capture->error, sizeof(capture->error),
                   "SOURCE_CHANGED: cannot stat %s", next_relative);
            success = false;
            break;
        }
        if (S_ISDIR(status.st_mode)) {
            if (!scan_directory(capture, root, next_relative, ancestors, depth + 1)) {
                success = false;
                break;
            }
        } else if (lua_filename(entry->d_name) || map_filename(entry->d_name) || !strcmp(entry->d_name,"package.wd")) {
            if (!append_source(capture, root, next_relative, actual)) {
                success = false;
                break;
            }
        }
        errno = 0;
    }
    if (!entry && errno) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_CHANGED: cannot enumerate %s", relative);
        success = false;
    }
    closedir(directory);
    return success;
}

typedef struct {
    const unsigned char *cursor;
    const unsigned char *end;
    bool invalid;
} Parser;

static void skip_space(Parser *parser) {
    for (;;) {
        while (parser->cursor < parser->end &&
               (*parser->cursor == ' ' || *parser->cursor == '\t' ||
                *parser->cursor == '\r' || *parser->cursor == '\n'))
            ++parser->cursor;
        if (parser->end - parser->cursor >= 2 &&
            parser->cursor[0] == '-' && parser->cursor[1] == '-') {
            parser->cursor += 2;
            /* Only line comments; long comments are deliberately not parsed. */
            if (parser->cursor < parser->end && *parser->cursor == '[') {
                parser->invalid = true;
                parser->cursor = parser->end;
                return;
            }
            while (parser->cursor < parser->end && *parser->cursor != '\n')
                ++parser->cursor;
        } else break;
    }
}

static bool consume(Parser *parser, unsigned char character) {
    skip_space(parser);
    if (parser->cursor == parser->end || *parser->cursor != character)
        return false;
    ++parser->cursor;
    return true;
}

static bool word(Parser *parser, const char *expected) {
    skip_space(parser);
    size_t length = strlen(expected);
    if ((size_t)(parser->end - parser->cursor) < length ||
        memcmp(parser->cursor, expected, length)) return false;
    const unsigned char *after = parser->cursor + length;
    if (after < parser->end &&
        ((*after >= 'a' && *after <= 'z') || (*after >= 'A' && *after <= 'Z') ||
         (*after >= '0' && *after <= '9') || *after == '_')) return false;
    parser->cursor = after;
    return true;
}

static bool identifier(Parser *parser, char *out, size_t capacity) {
    skip_space(parser);
    const unsigned char *start = parser->cursor;
    if (start == parser->end ||
        !((*start >= 'a' && *start <= 'z') ||
          (*start >= 'A' && *start <= 'Z') || *start == '_')) return false;
    ++parser->cursor;
    while (parser->cursor < parser->end &&
           ((*parser->cursor >= 'a' && *parser->cursor <= 'z') ||
            (*parser->cursor >= 'A' && *parser->cursor <= 'Z') ||
            (*parser->cursor >= '0' && *parser->cursor <= '9') ||
            *parser->cursor == '_')) ++parser->cursor;
    size_t length = (size_t)(parser->cursor - start);
    if (length >= capacity) return false;
    memcpy(out, start, length);
    out[length] = '\0';
    return true;
}

static bool quoted_name(Parser *parser, char *out, size_t capacity) {
    skip_space(parser);
    if (parser->cursor == parser->end ||
        (*parser->cursor != '\'' && *parser->cursor != '"')) return false;
    unsigned char quote = *parser->cursor++;
    size_t length = 0;
    while (parser->cursor < parser->end && *parser->cursor != quote) {
        unsigned char character = *parser->cursor++;
        /* Module names use ordinary printable UTF-8 bytes, with no Lua escapes.
         * This intentionally rejects computed/escaped names and reserved '#'. */
        if (character <= ' ' || character == '\\' || character == '#' ||
            character == '/' || character == '\0' || length + 1 >= capacity)
            return false;
        out[length++] = (char)character;
    }
    if (length == 0 || parser->cursor == parser->end) return false;
    ++parser->cursor;
    out[length] = '\0';
    return true;
}

static bool parse_declaration(Source *source) {
    Parser parser = {(const unsigned char *)source->bytes,
                     (const unsigned char *)source->bytes + source->length, false};
    char field[64], name[256];
    bool have_module = false, have_public = false;
    if (!word(&parser, "return") || !consume(&parser, '{')) return false;
    for (;;) {
        skip_space(&parser);
        if (consume(&parser, '}')) break;
        if (!identifier(&parser, field, sizeof(field)) || !consume(&parser, '='))
            return false;
        if (strcmp(field, "module") == 0) {
            if (have_module || !quoted_name(&parser, name, sizeof(name)))
                return false;
            have_module = true;
        } else if (strcmp(field, "public") == 0) {
            if (have_public || !word(&parser, "true")) return false;
            have_public = true;
        } else return false;
        skip_space(&parser);
        if (consume(&parser, '}')) break;
        if (!consume(&parser, ',') && !consume(&parser, ';')) return false;
    }
    skip_space(&parser);
    if (parser.cursor < parser.end && *parser.cursor == ';') ++parser.cursor;
    skip_space(&parser);
    if (parser.invalid || parser.cursor != parser.end || have_module == have_public)
        return false;
    source->public_scope = have_public;
    if (have_module) {
        source->owner = copy_string(name);
        if (!source->owner) return false;
    }
    return true;
}

static int compare_sources(const void *left, const void *right) {
    return strcmp(((const Source *)left)->relative,
                  ((const Source *)right)->relative);
}

static Source *effective_declaration(Capture *capture, const char *root,
                                       const char *canonical) {
    char directory[PATH_MAX];
    size_t length = strlen(canonical);
    if (length >= sizeof(directory)) return NULL;
    memcpy(directory, canonical, length + 1);
    char *slash = strrchr(directory, '/');
    if (!slash) return NULL;
    if (slash == directory) slash[1] = '\0'; else *slash = '\0';
    for (;;) {
        for (size_t i = 0; i < capture->count; ++i) {
            Source *source = &capture->files[i];
            if (source->declaration &&
                strcmp(source->scope_directory, directory) == 0) return source;
        }
        if (strcmp(directory, root) == 0) return NULL;
        slash = strrchr(directory, '/');
        if (!slash) return NULL;
        if (slash == directory) slash[1] = '\0'; else *slash = '\0';
        if (!contained(root, directory)) return NULL;
    }
}

#include "source_map.inc"

static bool capture_root(Capture *capture, const char *root) {
    const char *ancestors[WS_MAX_DEPTH];
    if (!scan_directory(capture, root, "", ancestors, 0)) return false;
    qsort(capture->files, capture->count, sizeof(*capture->files), compare_sources);
    for (size_t i = 0; i < capture->count; ++i) {
        Source *source = &capture->files[i];
        if(!strcmp(base_name(source->relative),"package.lua")) {
            errorf(capture->error,sizeof capture->error,"PACKAGE_METADATA_RENAMED: rename package.lua to package.wd");return false;
        }
        if (source->declaration && !parse_declaration(source)) {
            errorf(capture->error, sizeof(capture->error),
                   "INVALID_PACKAGE_DECLARATION: %s (expected return { module = \"name\" } or return { public = true })",
                   source->relative);
            return false;
        }
    }
    for (size_t i = 0; i < capture->count; ++i) {
        Source *source = &capture->files[i];
        if (source->declaration || source->metadata) continue;
        Source *declaration = effective_declaration(capture, root, source->canonical);
        if (declaration) {
            source->public_scope = declaration->public_scope;
            if (declaration->owner) {
                source->owner = copy_string(declaration->owner);
                if (!source->owner) {
                    errorf(capture->error, sizeof(capture->error), "OUT_OF_MEMORY");
                    return false;
                }
            }
        }
    }
    return source_maps(capture);
}

static bool captures_equal(const Capture *left, const Capture *right) {
    if (left->count != right->count) return false;
    for (size_t i = 0; i < left->count; ++i) {
        const Source *a = &left->files[i], *b = &right->files[i];
        if (strcmp(a->relative, b->relative) || strcmp(a->canonical, b->canonical) ||
            a->length != b->length || memcmp(a->bytes, b->bytes, a->length) ||
            a->declaration != b->declaration ||
            (a->scope_directory && (!b->scope_directory ||
             strcmp(a->scope_directory, b->scope_directory))) ||
            a->public_scope != b->public_scope ||
            (a->owner != NULL) != (b->owner != NULL) ||
            (a->owner && strcmp(a->owner, b->owner))) return false;
    }
    return true;
}

WsLoader *ws_loader_create(const char *root, const char *definition,
                           char *error, size_t error_capacity) {
    if (error_capacity) error[0] = '\0';
    if (!root || !definition || !definition[0] || strchr(definition, '#')) {
        errorf(error, error_capacity, "INVALID_MODULE_NAME");
        return NULL;
    }
    char actual[PATH_MAX];
    if (!realpath(root, actual)) {
        errorf(error, error_capacity, "SOURCE_MISSING: source root %s", root);
        return NULL;
    }
    WsLoader *loader = calloc(1, sizeof(*loader));
    if (!loader) {
        errorf(error, error_capacity, "OUT_OF_MEMORY");
        return NULL;
    }
    loader->root = copy_string(actual);
    loader->definition = copy_string(definition);
    if (!loader->root || !loader->definition) {
        errorf(error, error_capacity, "OUT_OF_MEMORY");
        ws_loader_destroy(loader);
        return NULL;
    }
    if (!capture_root(&loader->capture, loader->root)) {
        errorf(error, error_capacity, "%s", loader->capture.error);
        ws_loader_destroy(loader);
        return NULL;
    }
    Capture check = {0};
    if (!capture_root(&check, loader->root) ||
        !captures_equal(&loader->capture, &check)) {
        errorf(error, error_capacity, "SOURCE_CHANGED: source root changed while capturing%s%s",
               check.error[0] ? ": " : "", check.error);
        capture_free(&check);
        ws_loader_destroy(loader);
        return NULL;
    }
    capture_free(&check);
    for (size_t i = 0; i < loader->capture.count; ++i) {
        Source *source = &loader->capture.files[i];
        size_t size = strlen(source->canonical) + 48;
        source->source_tag = malloc(size);
        if (!source->source_tag) {
            errorf(error, error_capacity, "OUT_OF_MEMORY");
            ws_loader_destroy(loader);
            return NULL;
        }
        snprintf(source->source_tag, size, "@ws:%" PRIxPTR ":%s",
                 (uintptr_t)loader, source->canonical);
    }
    return loader;
}

void ws_loader_clear_admin(WsLoader *loader) {
    if (!loader) return;
    while (loader->admin) {
        AdminAttachment *next = loader->admin->next;
        source_free(&loader->admin->files[0]);
        source_free(&loader->admin->files[1]);
        free(loader->admin);
        loader->admin = next;
    }
    loader->admin_count = loader->admin_bytes = 0;
}

void ws_loader_destroy(WsLoader *loader) {
    if (!loader) return;
    ws_loader_clear_admin(loader);
    capture_free(&loader->capture);
    free(loader->root);
    free(loader->definition);
    free(loader);
}

WsLoader *ws_loader_create_tool(const char *root,char *error,size_t error_capacity) {
    WsLoader *loader=ws_loader_create(root,"__ws_gen",error,error_capacity);
    if(loader)loader->tool=true;
    return loader;
}

WsLoader *ws_loader_create_script(const char *root,char *error,size_t error_capacity) {
    WsLoader *loader=ws_loader_create_tool(root,error,error_capacity);
    if(loader)loader->script=true;
    return loader;
}

int ws_loader_project_package(const char *project,const char *relative,char *owner,size_t owner_capacity,
                             char *package_directory,size_t directory_capacity,char *error,size_t error_capacity) {
    if(owner_capacity)owner[0]=0;if(directory_capacity)package_directory[0]=0;if(error_capacity)error[0]=0;
    char root[PATH_MAX],joined[PATH_MAX],actual[PATH_MAX],directory[PATH_MAX];
    if(!project||!relative||!valid_relative_path(relative)||!realpath(project,root)||!join_path(joined,root,relative)||
       !realpath(joined,actual)||!contained(root,actual)){errorf(error,error_capacity,"INVALID_SOURCE_PATH");return 1;}
    snprintf(directory,sizeof directory,"%s",actual);char *slash=strrchr(directory,'/');if(slash==directory)slash[1]=0;else *slash=0;
    for(;;){
        char metadata[PATH_MAX],legacy[PATH_MAX];struct stat st;
        if(!join_path(metadata,directory,"package.wd")||!join_path(legacy,directory,"package.lua")){errorf(error,error_capacity,"SOURCE_PATH_TOO_LONG");return 1;}
        if(!lstat(legacy,&st)){errorf(error,error_capacity,"PACKAGE_METADATA_RENAMED: rename package.lua to package.wd");return 1;}
        if(!lstat(metadata,&st)){
            if(!S_ISREG(st.st_mode)){errorf(error,error_capacity,"INVALID_PACKAGE_DECLARATION: metadata must be a regular file");return 1;}
            Capture capture={0};Source declaration={0};
            if(!read_source(&capture,metadata,metadata,&declaration.bytes,&declaration.length)||!parse_declaration(&declaration)){
                errorf(error,error_capacity,"INVALID_PACKAGE_DECLARATION: %s",capture.error);source_free(&declaration);return 1;
            }
            const char *name=declaration.owner?declaration.owner:"",*scope=directory+strlen(root);if(*scope=='/')scope++;
            if(strlen(name)>=owner_capacity||strlen(scope)>=directory_capacity){source_free(&declaration);errorf(error,error_capacity,"OUTPUT_BUFFER_TOO_SMALL");return 1;}
            memcpy(owner,name,strlen(name)+1);memcpy(package_directory,scope,strlen(scope)+1);source_free(&declaration);return 0;
        }
        if(!strcmp(directory,root))break;
        slash=strrchr(directory,'/');if(slash==directory)slash[1]=0;else if(slash)*slash=0;else break;
    }
    errorf(error,error_capacity,"UNCLASSIFIED_SOURCE: missing package.wd");return 1;
}

void ws_loader_set_native(WsLoader *loader, WsNativeRequire resolver,
                          void *context) {
    loader->native = resolver;
    loader->native_context = context;
}

void ws_loader_set_library(WsLoader *loader, WsNativeRequire resolver,
                           WsLibraryContains contains,
                           WsLibrarySourceLookup source_lookup,
                           WsLibraryCaller is_caller, void *context) {
    if (!loader) return;
    loader->library = resolver;
    loader->library_contains = contains;
    loader->library_caller = is_caller;
    loader->library_source = source_lookup;
    loader->library_context = context;
}

static const WsLoaderLibrarySource *library_source(const WsLoader *loader,
                                                    const char *path) {
    return loader && path && loader->library_source ?
        loader->library_source(path, loader->library_context) : NULL;
}

static Source *admin_source(const WsLoader *loader,const char *tag) {
    if(!loader||!tag)return NULL;
    for(AdminAttachment *a=loader->admin;a;a=a->next)
        if(!strcmp(a->files[0].source_tag,tag))return &a->files[0];
    return NULL;
}

const char *ws_loader_error(const WsLoader *loader) {
    return loader->error;
}

const char *ws_loader_root(const WsLoader *loader) {
    return loader->root;
}

const char *ws_loader_source_path(const WsLoader *loader, const char *source_tag) {
    if (!loader || !source_tag) return NULL;
    const Source *admin=admin_source(loader,source_tag);if(admin)return admin->source_tag;
    for (size_t i = 0; i < loader->capture.count; ++i) {
        const Source *source = &loader->capture.files[i];
        if (!source->declaration && !source->metadata && !strcmp(source->source_tag, source_tag)) {
            const WsLoaderLibrarySource *library = library_source(loader, source->relative);
            /* A legal project relative path can look like a library chunk
             * tag. Preserve its own exact tag rather than losing identity. */
            if (library && !strcmp(source->relative, library->chunk_tag))
                return source->source_tag;
            return source->relative;
        }
    }
    const WsLoaderLibrarySource *source = library_source(loader, source_tag);
    return source ? source->chunk_tag : NULL;
}

const char *ws_loader_source_content(const WsLoader *loader, const char *path_or_tag,
                                      size_t *length) {
    if (length) *length = 0;
    if (!loader || !path_or_tag) return NULL;
    const Source *admin=admin_source(loader,path_or_tag);if(admin){if(length)*length=admin->length;return admin->bytes;}
    const WsLoaderLibrarySource *library = library_source(loader, path_or_tag);
    if (library && !strcmp(path_or_tag, library->chunk_tag)) {
        if (length) *length = library->source_size;
        return (const char *)library->source;
    }
    for (size_t i = 0; i < loader->capture.count; ++i) {
        const Source *source = &loader->capture.files[i];
        if (!source->declaration && !source->metadata && (!strcmp(source->source_tag, path_or_tag) ||
                                     !strcmp(source->relative, path_or_tag))) {
            if (length) *length = source->length;
            return source->bytes;
        }
    }
    const WsLoaderLibrarySource *source = library_source(loader, path_or_tag);
    if (source && length) *length = source->source_size;
    return source ? (const char *)source->source : NULL;
}

size_t ws_loader_source_count(const WsLoader *loader) {
    return loader->capture.count;
}

size_t ws_loader_source_bytes(const WsLoader *loader) {
    return loader->capture.bytes;
}

static Source *find_relative(WsLoader *loader, const char *relative) {
    size_t low = 0, high = loader->capture.count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        Source *source = &loader->capture.files[middle];
        int comparison = strcmp(relative, source->relative);
        if (!comparison) return source;
        if (comparison < 0) high = middle; else low = middle + 1;
    }
    return NULL;
}

static const Source *project_display_source(const WsLoader *loader,const char *path) {
    if(!loader||!path)return NULL;
    for(size_t i=0;i<loader->capture.count;i++){
        const Source *s=&loader->capture.files[i];if(s->declaration||s->metadata)continue;
        if(!strcmp(path,s->relative)||!strcmp(path,s->canonical)||!strcmp(path,s->source_tag)||
           (s->map&&(!strcmp(path,s->map->path)||!strcmp(path,s->map->display_path))))return s;
    }return NULL;
}
static const Source *display_source(const WsLoader *loader, const char *path) {
    const Source *admin=admin_source(loader,path);if(admin)return admin;
    const WsLoaderLibrarySource *library = library_source(loader, path);
    if (library && !strcmp(path, library->chunk_tag)) return NULL;
    return project_display_source(loader, path);
}
const char *ws_loader_executable_path(const WsLoader *loader, const char *path) {
    const Source *source = display_source(loader, path);
    if (source) return source->relative;
    const WsLoaderLibrarySource *library = library_source(loader, path);
    return library ? library->executable_path : NULL;
}
const char *ws_loader_display_path(const WsLoader *loader, const char *path) {
    const Source *source = display_source(loader, path);
    if (source) return source->map ? source->map->display_path : source->canonical;
    const WsLoaderLibrarySource *library = library_source(loader, path);
    return library ? library->path : NULL;
}
const char *ws_loader_display_relative(const WsLoader *loader, const char *path) {
    const Source *source = display_source(loader, path);
    if (source) return source->map ? source->map->path : source->relative;
    const WsLoaderLibrarySource *library = library_source(loader, path);
    return library ? library->path : NULL;
}
const char *ws_loader_display_content(const WsLoader *loader, const char *path,
                                      size_t *length) {
    if (length) *length = 0;
    const Source *source = display_source(loader, path);
    if (source) {
        if (length) *length = source->map ? source->map->length : source->length;
        return source->map ? source->map->text : source->bytes;
    }
    const WsLoaderLibrarySource *library = library_source(loader, path);
    if (!library) return NULL;
    if (length) *length = library->original ? library->original_size : library->source_size;
    return (const char *)(library->original ? library->original : library->source);
}
int ws_loader_display_line(const WsLoader *loader, const char *path, int line) {
    if (line <= 0) return 0;
    const Source *source = display_source(loader, path);
    if (source) {
        if (!source->map) return line;
        return (size_t)line <= source->map->line_count ?
            (int)map_u32(source->map->lines + 4 * ((size_t)line - 1)) : 0;
    }
    const WsLoaderLibrarySource *library = library_source(loader, path);
    if (!library) return 0;
    if (!library->lines) return line;
    return (size_t)line <= library->line_count ? (int)library->lines[line - 1] : 0;
}
int ws_loader_has_source_map(const WsLoader *loader, const char *path) {
    const Source *source = display_source(loader, path);
    if (source) return source->map != NULL;
    const WsLoaderLibrarySource *library = library_source(loader, path);
    return library && library->lines;
}
int ws_loader_source_line_exists(const WsLoader *loader, const char *path, int line) {
    if (line <= 0) return 0;
    const Source *source = display_source(loader, path);
    if (source) {
        if (source->map) {
            for (size_t i = 0; i < source->map->line_count; ++i)
                if (map_u32(source->map->lines + 4 * i) == (unsigned)line) return 1;
        } else {
            size_t lines = 1;
            for (size_t i = 0; i < source->length; ++i)
                if (source->bytes[i] == '\n') ++lines;
            return (size_t)line <= lines;
        }
        return 0;
    }
    const WsLoaderLibrarySource *library = library_source(loader, path);
    if (!library) return 0;
    if (library->lines) {
        for (size_t i = 0; i < library->line_count; ++i)
            if (library->lines[i] == (unsigned)line) return 1;
        return 0;
    }
    size_t lines = 1;
    for (size_t i = 0; i < library->source_size; ++i)
        if (library->source[i] == '\n') ++lines;
    return (size_t)line <= lines;
}
int ws_loader_compiler_binding(const WsLoader *loader,const char *path,int line,const char *name) {
    const Source *s=display_source(loader,path);if(!s||!s->map||!name||line<=0)return 0;
    size_t length=strlen(name);bool compiler=false;
    for(size_t i=0;i<s->map->binding_count;i++){
        const SourceBinding *b=&s->map->bindings[i];
        if(line>=(int)b->start&&line<=(int)b->end&&b->length==length&&!memcmp(b->name,name,length)){
            if(!b->kind)return 0;compiler=true;
        }
    }return compiler;
}

const char *ws_loader_source_owner(const WsLoader *loader, const char *relative_path) {
    if (!loader || !relative_path) return NULL;
    const Source *source = display_source(loader, relative_path);
    return source && !source->public_scope ? source->owner : NULL;
}

static void fingerprint_bytes(uint64_t *hash, const void *bytes, size_t length) {
    const unsigned char *input = bytes;
    for (size_t i = 0; i < length; ++i) {
        *hash ^= input[i];
        *hash *= UINT64_C(1099511628211);
    }
    /* Field separator; string and data lengths are included by callers. */
    *hash ^= 255;
    *hash *= UINT64_C(1099511628211);
}

uint64_t ws_loader_fingerprint(const WsLoader *loader) {
    uint64_t hash = UINT64_C(14695981039346656037);
    if (!loader) return hash;
    for (size_t i = 0; i < loader->capture.count; ++i) {
        const Source *source = &loader->capture.files[i];
        fingerprint_bytes(&hash, source->relative, strlen(source->relative));
        fingerprint_bytes(&hash, source->canonical, strlen(source->canonical));
        unsigned char flags = (unsigned char)((source->declaration ? 1 : 0) |
                                             (source->public_scope ? 2 : 0));
        fingerprint_bytes(&hash, &flags, 1);
        fingerprint_bytes(&hash, source->owner ? source->owner : "",
                          source->owner ? strlen(source->owner) : 0);
        char length[32];
        int written = snprintf(length, sizeof length, "%zu", source->length);
        fingerprint_bytes(&hash, length, (size_t)written);
        fingerprint_bytes(&hash, source->bytes, source->length);
    }
    return hash;
}

static Source *caller_source(lua_State *L, WsLoader *loader) {
    lua_Debug frame;
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "S", &frame)) return NULL;
        if (!strcmp(frame.what, "C")) continue;
        Source *admin=admin_source(loader,frame.source);if(admin)return admin;
        /* Unknown Lua code does not inherit a more distant caller's identity. */
        for (size_t i = 0; i < loader->capture.count; ++i) {
            Source *source = &loader->capture.files[i];
            if (!source->declaration && strcmp(frame.source, source->source_tag) == 0)
                return source;
        }
        return NULL;
    }
    return NULL;
}

static bool caller_is_library(lua_State *L, WsLoader *loader) {
    if (!loader->library_source) return false;
    lua_Debug frame;
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "S", &frame)) return false;
        if (!strcmp(frame.what, "C")) continue;
        return library_source(loader, frame.source) != NULL;
    }
    return false;
}

static bool allowed(WsLoader *loader, const Source *caller, const Source *target) {
    if (target->public_scope) return true;
    return target->owner && caller && caller->owner &&
        !caller->public_scope && strcmp(caller->owner, target->owner) == 0 &&
        strcmp(loader->definition, target->owner) == 0;
}

static bool valid_relative_path(const char *path) {
    if (!path[0] || path[0] == '/' || strchr(path, '\\')) return false;
    const char *component = path;
    for (const char *cursor = path;; ++cursor) {
        if (*cursor == '/' || !*cursor) {
            size_t length = (size_t)(cursor - component);
            if (length == 0 || (length == 1 && component[0] == '.') ||
                (length == 2 && component[0] == '.' && component[1] == '.'))
                return false;
            if (!*cursor) return true;
            component = cursor + 1;
        }
    }
}

static bool module_path(const char *name, char out[PATH_MAX]) {
    size_t length = strlen(name);
    if (!length || length >= PATH_MAX - 10) return false;
    for (size_t i = 0; i < length; ++i) {
        unsigned char character = (unsigned char)name[i];
        bool role_dot=(length>=5&&!strcmp(name+length-5,".test")&&i==length-5)||
                      (length>=4&&!strcmp(name+length-4,".gen")&&i==length-4);
        if (character == '.'&&!role_dot) out[i] = '/';
        else {
            if (character <= ' ' || character == '/' || character == '\\' ||
                character == ':' || character == '\0') return false;
            out[i] = (char)character;
        }
    }
    out[length] = '\0';
    return valid_relative_path(out);
}

static Source *scope_root(WsLoader *loader, Source *caller) {
    return effective_declaration(&loader->capture, loader->root, caller->canonical);
}

static Source *candidate(WsLoader *loader, const char *prefix,
                          const char *name_path, bool *ambiguous) {
    char relative[PATH_MAX];
    int size = snprintf(relative, sizeof(relative), "%s%s%s.lua", prefix,
                        prefix[0] ? "/" : "", name_path);
    Source *file = size >= 0 && size < PATH_MAX ? find_relative(loader, relative) : NULL;
    size_t path_length=strlen(name_path);
    if((path_length>=5&&!strcmp(name_path+path_length-5,".test"))||(path_length>=4&&!strcmp(name_path+path_length-4,".gen")))return file;
    size = snprintf(relative, sizeof(relative), "%s%s%s/init.lua", prefix,
                    prefix[0] ? "/" : "", name_path);
    Source *init = size >= 0 && size < PATH_MAX ? find_relative(loader, relative) : NULL;
    if (file && init && strcmp(file->canonical, init->canonical)) {
        *ambiguous = true;
        return NULL;
    }
    return file ? file : init;
}

static bool library_name_conflict(WsLoader *loader, Source *caller,
                                    const char *name) {
    char name_path[PATH_MAX];
    if (!module_path(name, name_path)) return false;
    const Source *scope = scope_root(loader, caller);
    const char *prefix = scope ? scope->scope_directory + strlen(loader->root) : "";
    if (*prefix == '/') ++prefix;
    const char *prefixes[] = {prefix, ""};
    const char *suffixes[] = {".lua", "/init.lua", ".wd", "/init.wd"};
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; ++i) {
        for (size_t j = 0; j < sizeof suffixes / sizeof suffixes[0]; ++j) {
            char path[PATH_MAX];
            int size = snprintf(path, sizeof path, "%s%s%s%s", prefixes[i],
                                *prefixes[i] ? "/" : "", name_path, suffixes[j]);
            if (size > 0 && size < PATH_MAX && find_relative(loader, path))
                return true;
        }
    }
    return false;
}

static Source *resolve(lua_State *L, WsLoader *loader,
                        Source *caller, const char *name) {
    char name_path[PATH_MAX];
    if (!module_path(name, name_path)) {
        luaL_error(L, "INVALID_IMPORT_NAME: %s", name);
        return NULL;
    }
    bool ambiguous = false;
    Source *local = NULL;
    Source *scope = scope_root(loader, caller);
    if (scope) {
        const char *prefix = scope->scope_directory + strlen(loader->root);
        if (*prefix == '/') ++prefix;
        local = candidate(loader, prefix, name_path, &ambiguous);
    }
    Source *global = candidate(loader, "", name_path, &ambiguous);
    size_t name_length=strlen(name);
    if((name_length>=5&&!strcmp(name+name_length-5,".test"))||(name_length>=4&&!strcmp(name+name_length-4,".gen"))){
        char alternate[PATH_MAX];snprintf(alternate,sizeof alternate,"%s",name);for(char *p=alternate;*p;p++)if(*p=='.')*p='/';
        Source *old_global=candidate(loader,"",alternate,&ambiguous),*old_local=NULL;
        if(scope){const char *prefix=scope->scope_directory+strlen(loader->root);if(*prefix=='/')prefix++;old_local=candidate(loader,prefix,alternate,&ambiguous);}
        if(old_global||old_local)ambiguous=true;
    }
    if (ambiguous || (local && global && strcmp(local->canonical, global->canonical))) {
        luaL_error(L, "AMBIGUOUS_SOURCE_PATH: %s", name);
        return NULL;
    }
    Source *target = local ? local : global;
    if (!target) {
        luaL_error(L, "SOURCE_MISSING: %s (not present in captured source snapshot)", name);
        return NULL;
    }
    if (target->declaration) {
        luaL_error(L, "PACKAGE_METADATA_NOT_SCRIPT: %s", name);
        return NULL;
    }
    if(source_gen(target)){luaL_error(L,"GEN_SOURCE_FORBIDDEN: generator files are explicit entries, not imports");return NULL;}
    if(source_test(target)&&(!caller||!source_canonical_test(caller))){luaL_error(L,"TEST_SOURCE_FORBIDDEN: only .test sources may import tests");return NULL;}
    if (!target->owner && !target->public_scope) {
        luaL_error(L, "UNCLASSIFIED_SOURCE: %s", target->relative);
        return NULL;
    }
    if (!allowed(loader, caller, target)) {
        luaL_error(L, "IMPORT_NOT_ALLOWED: %s (%s) -> %s (%s); VM=%s",
                   caller->relative, caller->public_scope ? "public" :
                       (caller->owner ? caller->owner : "unclassified"),
                   target->relative, target->owner ? target->owner : "public",
                   loader->definition);
        return NULL;
    }
    return target;
}

static int load_source(lua_State *L, WsLoader *loader, Source *source) {
    if(source_gen(source)&&!loader->tool){lua_pushliteral(L,"GEN_SOURCE_FORBIDDEN");return LUA_ERRRUN;}
    if(loader->tool&&source_test(source)){lua_pushliteral(L,"TEST_SOURCE_FORBIDDEN");return LUA_ERRRUN;}
#ifndef WS_LOADER_TESTING
    /* Check both spellings before the cache: neither a normal symlink to a
     * test file nor a test-named alias to an already-cached source is allowed. */
    if (source_test(source)) {
        lua_pushfstring(L, "TEST_SOURCE_FORBIDDEN: %s", source->relative);
        return LUA_ERRRUN;
    }
#endif
    /* Permission has already been checked. Cache is private to this VM. */
    lua_rawgetp(L, LUA_REGISTRYINDEX, loader);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_pushliteral(L, "LOADER_NOT_INSTALLED");
        return LUA_ERRRUN;
    }
    int cache = lua_gettop(L);
    lua_getfield(L, cache, source->canonical);
    if (!lua_isnil(L, -1)) {
        if (lua_islightuserdata(L, -1) && lua_touserdata(L, -1) == loader) {
            lua_pop(L, 2);
            lua_pushfstring(L, "CIRCULAR_REQUIRE: %s", source->relative);
            return LUA_ERRRUN;
        }
        lua_remove(L, cache);
        return LUA_OK;
    }
    lua_pop(L, 1);
#ifdef WS_LOADER_TESTING
    lua_rawgetp(L, LUA_REGISTRYINDEX, &loader->override_key);
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, source->canonical);
        if (!lua_isnil(L, -1)) {
            lua_remove(L, -2);
            lua_pushvalue(L, -1);
            lua_setfield(L, cache, source->canonical);
            lua_remove(L, cache);
            return LUA_OK;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
#endif
    lua_pushlightuserdata(L, loader);
    lua_setfield(L, cache, source->canonical);
    int status = luaL_loadbufferx(L, source->bytes, source->length,
                                  source->source_tag, "t");
    if (status == LUA_OK) status = lua_pcall(L, 0, 1, 0);
    if (status != LUA_OK) {
        lua_pushnil(L);
        lua_setfield(L, cache, source->canonical);
        lua_remove(L, cache);
        return status;
    }
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, cache, source->canonical);
    lua_remove(L, cache);
    return LUA_OK;
}

#ifdef WS_LOADER_TESTING
int ws_loader_mock_import(lua_State *L, WsLoader *loader, const char *name,
                          int replacement_index, int setup_allowed) {
    int top = lua_gettop(L);
    replacement_index = lua_absindex(L, replacement_index);
    if (!loader || !name || !strncmp(name, "ws.", 3) ||
        (loader->library_contains && loader->library_contains(name, loader->library_context)))
        return luaL_error(L, "TEST_IMPORT_FORBIDDEN: native imports cannot be replaced");
    if (lua_isnoneornil(L, replacement_index))
        return luaL_error(L, "TEST_IMPORT_ARGUMENT: replacement cannot be nil");
    /* The trusted test method is a factory frame, not the requesting business
     * owner. Skip that exact builtin only; every other unknown Lua frame still
     * terminates origin resolution instead of borrowing a distant privilege. */
    Source *caller = NULL;
    lua_Debug frame;
    for (int level = 0; lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "St", &frame)) break;
        if (!strcmp(frame.what, "C")) continue;
        if (!strcmp(frame.source, "@builtin/ws/test.lua")) {
            /* A tail caller's origin has been erased. Never borrow a more
             * distant owner after a public helper tail-calls the Lua bridge. */
            if (frame.istailcall)
                return luaL_error(L, "IMPORT_NOT_ALLOWED: mock caller erased by tail call");
            continue;
        }
        for (size_t i = 0; i < loader->capture.count; ++i) {
            Source *source = &loader->capture.files[i];
            if (!source->declaration && !strcmp(source->source_tag, frame.source)) {
                caller = source;
                break;
            }
        }
        break;
    }
    if (!caller) return luaL_error(L, "IMPORT_NOT_ALLOWED: unknown mock caller origin");
    Source *target = resolve(L, loader, caller, name);
    if (!setup_allowed) return luaL_error(L, "TEST_IMPORT_SETUP_REQUIRED");
    lua_rawgetp(L, LUA_REGISTRYINDEX, loader);
    if (!lua_istable(L, -1)) return luaL_error(L, "LOADER_NOT_INSTALLED");
    lua_getfield(L, -1, target->canonical);
    if (!lua_isnil(L, -1))
        return luaL_error(L, "TEST_IMPORT_ALREADY_LOADED: %s", target->relative);
    lua_settop(L, top);
    lua_rawgetp(L, LUA_REGISTRYINDEX, &loader->override_key);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawsetp(L, LUA_REGISTRYINDEX, &loader->override_key);
    }
    lua_getfield(L, -1, target->canonical);
    if (!lua_isnil(L, -1)) return luaL_error(L, "TEST_IMPORT_CONFLICT: %s", target->relative);
    lua_pop(L, 1);
    lua_pushvalue(L, replacement_index);
    lua_setfield(L, -2, target->canonical);
    lua_settop(L, top);
    return 0;
}
#endif

static int controlled_require(lua_State *L) {
    WsLoader *loader = lua_touserdata(L, lua_upvalueindex(1));
    luaL_checktype(L, 1, LUA_TSTRING);
    size_t length;
    const char *name = luaL_checklstring(L, 1, &length);
    if (strlen(name) != length) return luaL_error(L, "INVALID_IMPORT_NAME: embedded NUL");
    Source *caller = caller_source(L, loader);
    if(loader->tool&&!strncmp(name,"ws.",3))return luaL_error(L,loader->script?"RUN_NATIVE_API_FORBIDDEN":"GEN_NATIVE_API_FORBIDDEN");
    if(!strcmp(name,"package")||(length>=8&&!strcmp(name+length-8,".package")))return luaL_error(L,"PACKAGE_METADATA_NOT_SCRIPT");
#ifndef WS_LOADER_TESTING
    /* Reserved even for embedders with their own native resolver, and never
     * fall back to a same-named business Lua file in production. */
    if (!strcmp(name, "ws.test")) return luaL_error(L, "TEST_MODE_REQUIRED");
#endif
    if(!strcmp(name,"ws.test")&&(!caller||!source_canonical_test(caller)))return luaL_error(L,"TEST_MODE_REQUIRED: ws.test is only available to .test source files");
    if (loader->native) {
        int before = lua_gettop(L);
        int found = loader->native(L, name, loader->native_context);
        if (found) {
            if (lua_gettop(L) != before + 1)
                return luaL_error(L, "NATIVE_LOADER_CONTRACT: expected one result");
            return 1;
        }
        lua_settop(L, before);
    }
    if (loader->library) {
        bool library_caller = loader->library_caller ? loader->library_caller(L) != 0 :
                                                       caller_is_library(L, loader);
        if (!library_caller && caller && !caller->admin_builtin_only && loader->library_contains &&
            loader->library_contains(name, loader->library_context) &&
            library_name_conflict(loader, caller, name))
            return luaL_error(L, "LUALIB_NAME_CONFLICT: %s", name);
        int before = lua_gettop(L);
        int found = loader->library(L, name, loader->library_context);
        if (found) {
            if (lua_gettop(L) != before + 1)
                return luaL_error(L, "LUALIB_LOADER_CONTRACT: expected one result");
            return 1;
        }
        lua_settop(L, before);
        if (library_caller)
            return luaL_error(L, "LUALIB_IMPORT_FORBIDDEN: %s", name);
    }
    if (caller_is_library(L, loader))
        return luaL_error(L, "LUALIB_IMPORT_FORBIDDEN: %s", name);
    if (caller && caller->admin_builtin_only)
        return luaL_error(L, "ADMIN_IMPORT_FORBIDDEN: native-module scripts may import only builtins and linked libraries");
    if (!caller) return luaL_error(L, "IMPORT_NOT_ALLOWED: unknown caller origin");
    Source *target = resolve(L, loader, caller, name);
    int status = load_source(L, loader, target);
    if (status != LUA_OK) return lua_error(L);
    return 1;
}

/* Lua's native searchers run first. Only their misses reach the captured WS
 * loader; native files/preload/loaded entries remain entirely Lua-owned. */
static int resolved_export(lua_State *L) {
    lua_pushvalue(L, lua_upvalueindex(1));
    return 1;
}

static int framework_searcher(lua_State *L) {
    WsLoader *loader = lua_touserdata(L, lua_upvalueindex(1));
    size_t length;
    const char *name = luaL_checklstring(L, 1, &length);
    bool found = strlen(name) == length && !strcmp(name, "ws.test");
    if (!found && strlen(name) == length) {
        found = loader->library_contains &&
            loader->library_contains(name, loader->library_context);
        Source *caller = caller_source(L, loader);
        if (!found && caller) found = library_name_conflict(loader, caller, name);
        if (!found) {
            char path[PATH_MAX];
            bool ambiguous = false;
            if (module_path(name, path))
                found = candidate(loader, "", path, &ambiguous) != NULL || ambiguous;
        }
    }
    if (!found) {
        /* Internal embedders may register non-ws names without a contains
         * callback. Probe once, keeping the returned export for the loader
         * rather than executing a successful factory a second time. */
        if (strlen(name) == length) {
            WsNativeRequire resolvers[] = {loader->native,
                loader->library_contains ? NULL : loader->library};
            void *contexts[] = {loader->native_context, loader->library_context};
            for (size_t i = 0; i < 2; ++i) {
                if (!resolvers[i]) continue;
                int top = lua_gettop(L);
                if (resolvers[i](L, name, contexts[i])) {
                    if (lua_gettop(L) != top + 1)
                        return luaL_error(L, "NATIVE_LOADER_CONTRACT: expected one result");
                    lua_pushcclosure(L, resolved_export, 1);
                    lua_pushliteral(L, ":ws:");
                    return 2;
                }
                lua_settop(L, top);
            }
        }
        /* Do not claim unknown names: callers may append their own searchers
         * after ours and must still receive Lua's normal searcher traversal. */
        lua_pushliteral(L, "\n\tno matching module in WS capture/catalog");
        return 1;
    }
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushcclosure(L, controlled_require, 1);
    lua_pushliteral(L, ":ws:");
    return 2;
}

void ws_loader_install(lua_State *L, WsLoader *loader) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, loader);
    bool installed = lua_istable(L, -1);
    lua_pop(L, 1);
    if (!installed) {
        lua_newtable(L);
        lua_rawsetp(L, LUA_REGISTRYINDEX, loader);
    }
    lua_getglobal(L, "package");
    if (!loader->tool && lua_istable(L, -1)) {
        lua_getfield(L, -1, "searchers");
        if (lua_istable(L, -1)) {
            if (!installed) {
                lua_pushlightuserdata(L, loader);
                lua_pushcclosure(L, framework_searcher, 1);
                lua_rawseti(L, -2, (lua_Integer)lua_rawlen(L, -2) + 1);
            }
            lua_pop(L, 2);
            return;
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    lua_pushlightuserdata(L, loader);
    lua_pushcclosure(L, controlled_require, 1);
    lua_setglobal(L, "require");
}

int ws_loader_load_entry(lua_State *L, WsLoader *loader,
                          const char *relative_path) {
    if (!relative_path || !valid_relative_path(relative_path)) {
        errorf(loader->error, sizeof(loader->error), "INVALID_ENTRY_PATH");
        lua_pushstring(L, loader->error);
        return LUA_ERRRUN;
    }
    /* Entry permission is based only on the captured project. A relative
     * project filename resembling an embedded chunk tag remains legal and
     * cannot redirect entry loading into the library catalog. */
    const Source *entry_source = project_display_source(loader, relative_path);
    const char *execution = entry_source ? entry_source->relative : NULL;
    Source *source = execution ? find_relative(loader, execution) : NULL;
    if (!source) {
        errorf(loader->error, sizeof(loader->error),
               "SOURCE_MISSING: entry %s", relative_path);
        lua_pushstring(L, loader->error);
        return LUA_ERRRUN;
    }
    if(loader->tool){
        if(source->declaration){lua_pushliteral(L,"PACKAGE_METADATA_NOT_SCRIPT");return LUA_ERRRUN;}
        if((!loader->script&&!source_gen(source))||loader->tool_started){lua_pushstring(L,loader->script?"SCRIPT_ENTRY_ALREADY_LOADED":"GEN_ENTRY_REQUIRED");return LUA_ERRRUN;}
        if(source->owner){char *owner=copy_string(source->owner);if(!owner){lua_pushliteral(L,"OUT_OF_MEMORY");return LUA_ERRMEM;}free(loader->definition);loader->definition=owner;}
        loader->tool_started=true;
    }
    if (!loader->tool&&(source->declaration || source->public_scope || !source->owner ||
        strcmp(source->owner, loader->definition))) {
        errorf(loader->error, sizeof(loader->error),
               "IMPORT_NOT_ALLOWED: entry %s does not belong to module %s",
               relative_path, loader->definition);
        lua_pushstring(L, loader->error);
        return LUA_ERRRUN;
    }
    int status = load_source(L, loader, source);
    if (status != LUA_OK) {
        const char *message = lua_tostring(L, -1);
        errorf(loader->error, sizeof(loader->error), "%s",
               message ? message : "ENTRY_ERROR");
    } else loader->error[0] = '\0';
    return status;
}


int ws_loader_load_admin(lua_State *L,WsLoader *loader,const char *anchor_entry,
                          const char *tag,const char *code,size_t code_size,
                          const char *source_map,size_t source_map_size) {
    if(!loader||loader->tool||!tag||strncmp(tag,"=ws.admin/",10)||
       strlen(tag)>128||!code||!source_map||code_size>256u*1024u||source_map_size>1024u*1024u){
        lua_pushliteral(L,"ADMIN_SOURCE_INVALID");return LUA_ERRRUN;
    }
    unsigned components=0;bool digit=false;
    for(const char *p=tag+10;*p;p++){
        if(*p>='0'&&*p<='9')digit=true;
        else if(*p=='/'&&digit){components++;digit=false;}
        else {lua_pushliteral(L,"ADMIN_SOURCE_INVALID: invalid unique tag");return LUA_ERRRUN;}
    }
    if(!digit||components!=1||admin_source(loader,tag)){lua_pushliteral(L,"ADMIN_SOURCE_CONFLICT");return LUA_ERRRUN;}
    const Source *anchor=anchor_entry?project_display_source(loader,anchor_entry):NULL;
    if(anchor_entry&&(!anchor||anchor->declaration||anchor->metadata||anchor->public_scope||!anchor->owner||
       strcmp(anchor->owner,loader->definition)||source_test(anchor)||source_gen(anchor))){
        lua_pushliteral(L,"ADMIN_ANCHOR_FORBIDDEN");return LUA_ERRRUN;
    }
    Source *scope=anchor?effective_declaration(&loader->capture,loader->root,anchor->canonical):NULL;
    const char *scope_directory=scope&&scope->scope_directory?scope->scope_directory:"";
    const char *canonical=anchor?anchor->canonical:tag;
    size_t charge=sizeof(AdminAttachment)+sizeof(WsSourceMap)+code_size+source_map_size+4u*PATH_MAX+strlen(tag)+(anchor?strlen(anchor->owner):0)+strlen(canonical)+strlen(scope_directory)+16;
    if(loader->admin_count>=64||charge>4u*1024u*1024u-loader->admin_bytes){lua_pushliteral(L,"ADMIN_SOURCE_BUDGET");return LUA_ERRRUN;}
    const unsigned char *p=(const unsigned char *)source_map,*end=p+source_map_size;
    if((size_t)(end-p)<71||memcmp(p,"WSMP1\n",6)){lua_pushliteral(L,"INVALID_SOURCE_MAP");return LUA_ERRRUN;}
    p+=71;size_t root,path,text,lines,bindings;
    if(!map_number(&p,end,&root,' ')||!map_number(&p,end,&path,' ')||!map_number(&p,end,&text,' ')||
       !map_number(&p,end,&lines,' ')||!map_number(&p,end,&bindings,'\n')||root>(size_t)(end-p)||path>(size_t)(end-p)-root||!path||path>=PATH_MAX){
        lua_pushliteral(L,"INVALID_SOURCE_MAP");return LUA_ERRRUN;
    }
    if(bindings>65536||root!=10||memcmp(p,"/@ws-admin",10)){lua_pushliteral(L,"INVALID_SOURCE_MAP");return LUA_ERRRUN;}
    charge+=bindings*sizeof(SourceBinding);
    if(charge>4u*1024u*1024u-loader->admin_bytes){lua_pushliteral(L,"ADMIN_SOURCE_BUDGET");return LUA_ERRRUN;}
    char relative[PATH_MAX];memcpy(relative,p+root,path);relative[path]=0;
    if(memchr(p+root,0,path)||!map_relative(relative)||path<4||strcmp(relative+path-3,".ws")||test_source_path(relative)||gen_source_path(relative)){
        lua_pushliteral(L,"ADMIN_SOURCE_INVALID");return LUA_ERRRUN;
    }
    for(AdminAttachment *a=loader->admin;a;a=a->next)if(a->files[0].map&&!strcmp(a->files[0].map->path,relative)){
        lua_pushliteral(L,"ADMIN_SOURCE_CONFLICT");return LUA_ERRRUN;
    }
    char execution[PATH_MAX],metadata[PATH_MAX];
    if(path+8>=sizeof metadata){lua_pushliteral(L,"ADMIN_SOURCE_INVALID");return LUA_ERRRUN;}
    memcpy(execution,relative,path-3);memcpy(execution+path-3,".lua",5);
    snprintf(metadata,sizeof metadata,"%s.wsmap",execution);
    AdminAttachment *a=calloc(1,sizeof *a);
    if(!a){lua_pushliteral(L,"OUT_OF_MEMORY");return LUA_ERRMEM;}
    Source *source=&a->files[0],*map=&a->files[1];
    source->relative=copy_string(execution);source->canonical=copy_string(canonical);
    source->scope_directory=copy_string(scope_directory);source->owner=anchor?copy_string(anchor->owner):NULL;
    source->admin_builtin_only=anchor==NULL;
    source->source_tag=copy_string(tag);source->bytes=malloc(code_size+1);source->length=code_size;
    map->relative=copy_string(metadata);map->bytes=malloc(source_map_size+1);map->length=source_map_size;map->metadata=true;
    if(!source->relative||!source->canonical||!source->scope_directory||(anchor&&!source->owner)||!source->source_tag||!source->bytes||!map->relative||!map->bytes){
        source_free(source);source_free(map);free(a);lua_pushliteral(L,"OUT_OF_MEMORY");return LUA_ERRMEM;
    }
    memcpy(source->bytes,code,code_size);source->bytes[code_size]=0;
    memcpy(map->bytes,source_map,source_map_size);map->bytes[source_map_size]=0;
    Capture captured={.files=a->files,.count=2};
    if(!parse_source_map(&captured,map)){
        char error[1024];snprintf(error,sizeof error,"%s",captured.error);
        source_free(source);source_free(map);free(a);lua_pushstring(L,error);return LUA_ERRRUN;
    }
    if(source->map->length>65536){source_free(source);source_free(map);free(a);lua_pushliteral(L,"ADMIN_SOURCE_INVALID");return LUA_ERRRUN;}
    a->charge=charge;a->next=loader->admin;loader->admin=a;loader->admin_count++;loader->admin_bytes+=charge;
    int status=luaL_loadbufferx(L,source->bytes,source->length,source->source_tag,"t");
    if(status!=LUA_OK){loader->admin=a->next;loader->admin_count--;loader->admin_bytes-=charge;source_free(source);source_free(map);free(a);}
    return status;
}
