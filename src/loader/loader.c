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
    char *relative;
    char *canonical;
    char *scope_directory;
    char *bytes;
    size_t length;
    char *owner;
    bool public_scope;
    bool declaration;
    char *source_tag;
} Source;

typedef struct {
    Source *files;
    size_t count;
    size_t capacity;
    size_t bytes;
    char error[1024];
} Capture;

struct WsLoader {
    char *root;
    char *definition;
    Capture capture;
    WsNativeRequire native;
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

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

#ifndef WS_LOADER_TESTING
static bool test_source_path(const char *path) {
    const char *name = base_name(path);
    size_t length = strlen(name);
    static const char suffix[] = "_test.lua";
    return length >= sizeof suffix - 1 &&
           !memcmp(name + length - (sizeof suffix - 1), suffix, sizeof suffix - 1);
}
#endif

static void source_free(Source *source) {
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
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        errorf(capture->error, sizeof(capture->error),
               "SOURCE_MISSING: %s: %s", path, strerror(errno));
        return false;
    }
    struct stat before, after, path_stat;
    if (fstat(fd, &before) || !S_ISREG(before.st_mode) || before.st_size < 0 ||
        before.st_size > WS_MAX_FILE_BYTES) {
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
    source->declaration = strcmp(base_name(relative), "package.lua") == 0;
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
        } else if (lua_filename(entry->d_name)) {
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

static bool capture_root(Capture *capture, const char *root) {
    const char *ancestors[WS_MAX_DEPTH];
    if (!scan_directory(capture, root, "", ancestors, 0)) return false;
    qsort(capture->files, capture->count, sizeof(*capture->files), compare_sources);
    for (size_t i = 0; i < capture->count; ++i) {
        Source *source = &capture->files[i];
        if (source->declaration && !parse_declaration(source)) {
            errorf(capture->error, sizeof(capture->error),
                   "INVALID_PACKAGE_DECLARATION: %s (expected return { module = \"name\" } or return { public = true })",
                   source->relative);
            return false;
        }
    }
    for (size_t i = 0; i < capture->count; ++i) {
        Source *source = &capture->files[i];
        if (source->declaration) continue;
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
    return true;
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

void ws_loader_destroy(WsLoader *loader) {
    if (!loader) return;
    capture_free(&loader->capture);
    free(loader->root);
    free(loader->definition);
    free(loader);
}

void ws_loader_set_native(WsLoader *loader, WsNativeRequire resolver,
                          void *context) {
    loader->native = resolver;
    loader->native_context = context;
}

const char *ws_loader_error(const WsLoader *loader) {
    return loader->error;
}

const char *ws_loader_root(const WsLoader *loader) {
    return loader->root;
}

const char *ws_loader_source_path(const WsLoader *loader, const char *source_tag) {
    if (!loader || !source_tag) return NULL;
    for (size_t i = 0; i < loader->capture.count; ++i) {
        const Source *source = &loader->capture.files[i];
        if (!source->declaration && !strcmp(source->source_tag, source_tag))
            return source->relative;
    }
    return NULL;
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

const char *ws_loader_source_owner(const WsLoader *loader, const char *relative_path) {
    if (!loader || !relative_path) return NULL;
    Source *source = find_relative((WsLoader *)loader, relative_path);
    return source && !source->declaration && !source->public_scope ? source->owner : NULL;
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
        if (character == '.') out[i] = '/';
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
    size = snprintf(relative, sizeof(relative), "%s%s%s/init.lua", prefix,
                    prefix[0] ? "/" : "", name_path);
    Source *init = size >= 0 && size < PATH_MAX ? find_relative(loader, relative) : NULL;
    if (file && init && strcmp(file->canonical, init->canonical)) {
        *ambiguous = true;
        return NULL;
    }
    return file ? file : init;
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
#ifndef WS_LOADER_TESTING
    /* Check both spellings before the cache: neither a normal symlink to a
     * test file nor a test-named alias to an already-cached source is allowed. */
    if (test_source_path(source->relative) || test_source_path(source->canonical)) {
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
    if (!loader || !name || !strncmp(name, "ws.", 3))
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
#ifndef WS_LOADER_TESTING
    /* Reserved even for embedders with their own native resolver, and never
     * fall back to a same-named business Lua file in production. */
    if (!strcmp(name, "ws.test")) return luaL_error(L, "TEST_MODE_REQUIRED");
#endif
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
    Source *caller = caller_source(L, loader);
    if (!caller) return luaL_error(L, "IMPORT_NOT_ALLOWED: unknown caller origin");
    Source *target = resolve(L, loader, caller, name);
    int status = load_source(L, loader, target);
    if (status != LUA_OK) return lua_error(L);
    return 1;
}

void ws_loader_install(lua_State *L, WsLoader *loader) {
    lua_rawgetp(L, LUA_REGISTRYINDEX, loader);
    bool installed = lua_istable(L, -1);
    lua_pop(L, 1);
    if (!installed) {
        lua_newtable(L);
        lua_rawsetp(L, LUA_REGISTRYINDEX, loader);
    }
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
    Source *source = find_relative(loader, relative_path);
    if (!source) {
        errorf(loader->error, sizeof(loader->error),
               "SOURCE_MISSING: entry %s", relative_path);
        lua_pushstring(L, loader->error);
        return LUA_ERRRUN;
    }
    if (source->declaration || source->public_scope || !source->owner ||
        strcmp(source->owner, loader->definition)) {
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
