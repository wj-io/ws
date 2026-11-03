#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif
#include "export.h"
#include "diagnostics/fault.h"
#include "lauxlib.h"
#include "library.h"
#include "lualib.h"
#include "ws_native_generate_lua.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif
#include <time.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
enum { OUTPUT_FILES = 4, OUTPUT_LIMIT = 4 * 1024 * 1024, MEMORY_LIMIT = 128 * 1024 * 1024 };
static const char *const filenames[OUTPUT_FILES] = {"package.wd", "interface.wd", "client.ws",
                                                    "schema.json"};
typedef struct Artifact {
    char *bytes;
    size_t size;
} Artifact;
typedef struct Export {
    WsNativeLibrary *library;
    Artifact files[OUTPUT_FILES];
    size_t allocated;
    uint64_t deadline;
    char error[2048];
} Export;
static int fail(Export *export, const char *message) {
    snprintf(export->error, sizeof export->error, "%s", message);
    return 0;
}
static int io_fail(Export *export, const char *operation) {
    snprintf(export->error, sizeof export->error, "NATIVE_EXPORT_IO: %s: %s", operation,
             strerror(errno));
    return 0;
}
static uint64_t milliseconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    Export *export = context;
    if (!pointer)
        old = 0;
    if (!size) {
        free(pointer);
        export->allocated -= old;
        return NULL;
    }
    if (size > old && size - old > MEMORY_LIMIT - export->allocated)
        return NULL;
    void *next = realloc(pointer, size);
    if (next)
        export->allocated = export->allocated - old + size;
    return next;
}
static void timeout(lua_State *L, lua_Debug *event) {
    (void)event;
    Export *export = *(Export **)lua_getextraspace(L);
    if (milliseconds() >= export->deadline)
        luaL_error(L, "NATIVE_EXPORT_TIMEOUT");
}
static int render(lua_State *L) {
    Export *export = lua_touserdata(L, 1);
    luaL_openlibs(L);
    if (luaL_loadbufferx(L, (const char *)ws_native_generate_lua, sizeof ws_native_generate_lua - 1,
                         "@builtin/ws/native/generate.lua", "t") != LUA_OK)
        return lua_error(L);
    lua_call(L, 0, 1);
    ws_native_push_schema(L, export->library);
    lua_call(L, 1, 1);
    luaL_checktype(L, -1, LUA_TTABLE);
    for (size_t i = 0; i < OUTPUT_FILES; i++) {
        lua_getfield(L, -1, filenames[i]);
        size_t size;
        const char *bytes = luaL_checklstring(L, -1, &size);
        if (size > OUTPUT_LIMIT)
            return luaL_error(L, "NATIVE_EXPORT_LIMIT: artifact exceeds 4MiB");
        export->files[i].bytes = malloc(size + 1);
        if (!export->files[i].bytes)
            return luaL_error(L, "NATIVE_EXPORT_MEMORY");
        memcpy(export->files[i].bytes, bytes, size);
        export->files[i].bytes[size] = 0;
        export->files[i].size = size;
        lua_pop(L, 1);
    }
    return 0;
}
static int mkdir_parents(Export *export, const char *path, unsigned depth) {
    if (depth > 64)
        return fail(export, "NATIVE_EXPORT_PATH: directory depth exceeds 64");
    struct stat st;
    if (!stat(path, &st))
        return S_ISDIR(st.st_mode) ? 1
                                   : fail(export, "NATIVE_EXPORT_PATH: parent is not a directory");
    if (errno != ENOENT)
        return io_fail(export, "parent stat");
    char parent[PATH_MAX];
    if (strlen(path) >= sizeof parent)
        return fail(export, "NATIVE_EXPORT_PATH: too long");
    snprintf(parent, sizeof parent, "%s", path);
    char *slash = strrchr(parent, '/');
    if (!slash)
        return fail(export, "NATIVE_EXPORT_PATH");
    if (slash == parent)
        slash[1] = 0;
    else
        *slash = 0;
    if (!mkdir_parents(export, parent, depth + 1))
        return 0;
    if (mkdir(path, 0755) && errno != EEXIST)
        return io_fail(export, "parent mkdir");
    if (stat(path, &st) || !S_ISDIR(st.st_mode))
        return fail(export, "NATIVE_EXPORT_PATH: parent changed");
    return 1;
}
static int output_path(Export *export, const char *argument, char parent[PATH_MAX],
                       char name[PATH_MAX]) {
    char absolute[PATH_MAX];
    if (*argument == '/') {
        if (strlen(argument) >= sizeof absolute)
            return fail(export, "NATIVE_EXPORT_PATH: too long");
        snprintf(absolute, sizeof absolute, "%s", argument);
    } else {
        char cwd[PATH_MAX];
        if (!getcwd(cwd, sizeof cwd))
            return io_fail(export, "getcwd");
        if (snprintf(absolute, sizeof absolute, "%s/%s", cwd, argument) >= (int)sizeof absolute)
            return fail(export, "NATIVE_EXPORT_PATH: too long");
    }
    size_t size = strlen(absolute);
    while (size > 1 && absolute[size - 1] == '/')
        absolute[--size] = 0;
    char *slash = strrchr(absolute, '/');
    if (!slash || !slash[1] || !strcmp(slash + 1, ".") || !strcmp(slash + 1, ".."))
        return fail(export, "NATIVE_EXPORT_PATH: output must name a directory");
    snprintf(name, PATH_MAX, "%s", slash + 1);
    if (slash == absolute)
        slash[1] = 0;
    else
        *slash = 0;
    if (!mkdir_parents(export, absolute, 0))
        return 0;
    if (!realpath(absolute, parent))
        return io_fail(export, "parent realpath");
    return 1;
}
static int compare_file(Export *export, int directory, size_t index) {
    struct stat before, after;
    const Artifact *artifact = &export->files[index];
    if (fstatat(directory, filenames[index], &before, AT_SYMLINK_NOFOLLOW) ||
        !S_ISREG(before.st_mode) || before.st_size < 0 ||
        (uint64_t)before.st_size != artifact->size)
        return fail(
            export,
            "NATIVE_EXPORT_OUTPUT_CONFLICT: existing export differs or contains nonregular files");
    int fd = openat(directory, filenames[index], O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return io_fail(export, "existing artifact open");
    bool equal = true;
    char buffer[16384];
    size_t offset = 0;
    while (offset < artifact->size) {
        size_t wanted = artifact->size - offset;
        if (wanted > sizeof buffer)
            wanted = sizeof buffer;
        ssize_t n = read(fd, buffer, wanted);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0 || memcmp(buffer, artifact->bytes + offset, (size_t)n)) {
            equal = false;
            break;
        }
        offset += (size_t)n;
    }
    char byte;
    if (equal && read(fd, &byte, 1) != 0)
        equal = false;
    if (fstat(fd, &after) || before.st_dev != after.st_dev || before.st_ino != after.st_ino ||
        before.st_size != after.st_size)
        equal = false;
    close(fd);
    return equal ? 1 : fail(export, "NATIVE_EXPORT_OUTPUT_CONFLICT: existing export differs");
}
/* 0 absent/empty;1 exact immutable export;-1 conflict. Nothing is overwritten. */
static int existing(Export *export, int parent, const char *name, bool *empty) {
    struct stat st;
    if (fstatat(parent, name, &st, AT_SYMLINK_NOFOLLOW)) {
        if (errno == ENOENT) {
            *empty = false;
            return 0;
        }
        io_fail(export, "output stat");
        return -1;
    }
    if (!S_ISDIR(st.st_mode)) {
        fail(export,
             "NATIVE_EXPORT_OUTPUT_CONFLICT: output must be a real directory, not a symlink");
        return -1;
    }
    int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        io_fail(export, "output open");
        return -1;
    }
    int duplicate = dup(fd);
    DIR *directory = duplicate < 0 ? NULL : fdopendir(duplicate);
    if (!directory) {
        if (duplicate >= 0)
            close(duplicate);
        close(fd);
        io_fail(export, "output scan");
        return -1;
    }
    size_t count = 0;
    bool known = true;
    struct dirent *entry;
    for (;;) {
        errno = 0;
        entry = readdir(directory);
        if (!entry) {
            if (errno)
                known = false;
            break;
        }
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        bool match = false;
        for (size_t i = 0; i < OUTPUT_FILES; i++)
            if (!strcmp(entry->d_name, filenames[i]))
                match = true;
        if (!match)
            known = false;
        count++;
    }
    closedir(directory);
    int result = -1;
    if (!count && known) {
        *empty = true;
        result = 0;
    } else if (known && count == OUTPUT_FILES) {
        result = 1;
        for (size_t i = 0; i < OUTPUT_FILES; i++)
            if (!compare_file(export, fd, i)) {
                result = -1;
                break;
            }
    } else
        fail(export, "NATIVE_EXPORT_OUTPUT_CONFLICT: immutable export directory contains unrelated "
                     "or incomplete files");
    close(fd);
    return result;
}
static int rename_exclusive(int parent, const char *from, const char *to) {
#if defined(__APPLE__)
    return renameatx_np(parent, from, parent, to, RENAME_EXCL);
#elif defined(__linux__) && defined(SYS_renameat2)
    return (int)syscall(SYS_renameat2, parent, from, parent, to, 1u); /* RENAME_NOREPLACE */
#else
    (void)parent;
    (void)from;
    (void)to;
    errno = ENOTSUP;
    return -1;
#endif
}
static int publish(Export *export, const char *argument) {
    char parent_path[PATH_MAX], name[PATH_MAX];
    if (!output_path(export, argument, parent_path, name))
        return 0;
    int parent = open(parent_path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (parent < 0)
        return io_fail(export, "parent open");
    bool empty = false;
    int current = existing(export, parent, name, &empty);
    if (current != 0) {
        close(parent);
        return current > 0;
    }
    char stage_path[PATH_MAX];
    if (snprintf(stage_path, sizeof stage_path, "%s/.ws-native-export-XXXXXX", parent_path) >=
        (int)sizeof stage_path) {
        close(parent);
        return fail(export, "NATIVE_EXPORT_PATH: staging path too long");
    }
    if (!mkdtemp(stage_path)) {
        close(parent);
        return io_fail(export, "staging mkdir");
    }
    const char *stage = strrchr(stage_path, '/') + 1;
    int directory = openat(parent, stage, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    bool ok = directory >= 0;
    if (!ok)
        io_fail(export, "staging open");
    for (size_t i = 0; ok && i < OUTPUT_FILES; i++) {
        int fd = openat(directory, filenames[i],
                        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        if (fd < 0) {
            ok = io_fail(export, "artifact create") != 0;
            break;
        }
        size_t offset = 0;
        while (offset < export->files[i].size) {
            ssize_t n = write(fd, export->files[i].bytes + offset, export->files[i].size - offset);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0) {
                ok = io_fail(export, "artifact write") != 0;
                break;
            }
            offset += (size_t)n;
        }
        if (ok && fsync(fd))
            ok = io_fail(export, "artifact sync") != 0;
        if (close(fd) && ok)
            ok = io_fail(export, "artifact close") != 0;
    }
    if (ok && fchmod(directory, 0755))
        ok = io_fail(export, "staging chmod") != 0;
    if (ok && fsync(directory))
        ok = io_fail(export, "staging sync") != 0;
    if (ok && empty && unlinkat(parent, name, AT_REMOVEDIR))
        ok = io_fail(export, "empty output changed") != 0;
    if (ok && rename_exclusive(parent, stage, name))
        ok = io_fail(export, "atomic output publish") != 0;
    if (!ok) {
        if (directory >= 0)
            for (size_t i = 0; i < OUTPUT_FILES; i++)
                (void)unlinkat(directory, filenames[i], 0);
        (void)unlinkat(parent, stage, AT_REMOVEDIR);
        if (empty)
            (void)mkdirat(parent, name, 0755);
    }
    if (directory >= 0)
        close(directory);
    close(parent);
    return ok;
}
static void usage(void) {
    puts("Usage: ws native export LIBRARY --out DIR\nExplicitly loads trusted native metadata and "
         "exports an immutable WS contract directory.\nThe library's constructors/descriptor entry "
         "run; module create/init/handlers do not.");
}
int ws_native_main(int argc, char **argv) {
    if (argc == 1 && (!strcmp(argv[0], "--help") || !strcmp(argv[0], "-h"))) {
        usage();
        return 0;
    }
    if (!argc || strcmp(argv[0], "export")) {
        usage();
        return 2;
    }
    const char *library = NULL, *output = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            usage();
            return 0;
        }
        if (!strcmp(argv[i], "--out")) {
            if (output || ++i >= argc) {
                usage();
                return 2;
            }
            output = argv[i];
        } else if (argv[i][0] == '-' || library) {
            usage();
            return 2;
        } else
            library = argv[i];
    }
    if (!library || !output || !*output) {
        usage();
        return 2;
    }
    Export export = {0};
    export.library = ws_native_library_open(library, export.error, sizeof export.error);
    int result = 1;
    lua_State *L = NULL;
    if (!export.library)
        goto done;
    L = lua_newstate(allocate, &export, 0);
    if (!L) {
        fail(&export, "NATIVE_EXPORT_MEMORY");
        goto done;
    }
    lua_atpanic(L, ws_fault_lua_panic);
    *(Export **)lua_getextraspace(L) = &export;
    export.deadline = milliseconds() + 10000;
    lua_sethook(L, timeout, LUA_MASKCOUNT, 10000);
    lua_pushcfunction(L, render);
    lua_pushlightuserdata(L, &export);
    int status = lua_pcall(L, 1, 0, 0);
    lua_sethook(L, NULL, 0, 0);
    if (status != LUA_OK) {
        ws_fault_lua_error(L, export.error, sizeof export.error);
        goto done;
    }
    lua_close(L);
    L = NULL;
    if (!publish(&export, output))
        goto done;
    printf("Native contract exported: %s\n", output);
    result = 0;
done:
    if (L)
        lua_close(L);
    if (export.library)
        ws_native_library_release(export.library);
    for (size_t i = 0; i < OUTPUT_FILES; i++)
        free(export.files[i].bytes);
    if (result)
        fprintf(stderr, "%s\n", export.error[0] ? export.error : "NATIVE_EXPORT_FAILED");
    return result;
}
