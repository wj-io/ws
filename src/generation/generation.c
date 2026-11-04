#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include "generation.h"
#include "compiler/compiler.h"
#include "loader/loader.h"
#include "lualib/library.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
enum { MAX_JOBS = 128, MAX_FILTERS = 128, MAX_LOG = 65536, MAX_LOG_TOTAL = 524288, MAX_ARGS = 128, MAX_COMMAND = 65536,
       CHILD_MEMORY_EXIT = 125 };
typedef struct { char *data; size_t size; uint64_t bytes; bool truncated; } Log;
typedef struct {
    char entry[PATH_MAX], directory[PATH_MAX], package[PATH_MAX], module[512];
    const char *status;
    bool public_scope;
    bool directive, metadata;
    unsigned line;
    char *argv[MAX_ARGS + 1];
    size_t argc;
    size_t argument_bytes;
    int exit_code, signal_number;
    uint64_t elapsed;
    Log out, err;
} Job;
typedef struct {
    char root[PATH_MAX], generation[PATH_MAX], executable[PATH_MAX], error[4096];
    const char *project;
    const char *modules[MAX_FILTERS], *paths[MAX_FILTERS];
    char path_storage[MAX_FILTERS][PATH_MAX];
    size_t module_count, path_count, count, retained, arguments_bytes, scanned, source_bytes, directory_entries;
    char **args; int arg_count;
    bool json, list, check;
    unsigned timeout, memory;
    Job jobs[MAX_JOBS];
    char *compile_json; size_t compile_size;
} Run;
typedef struct { size_t bytes, limit; const Run *run; const Job *job; WsLoader *loader; } Tool;
static volatile sig_atomic_t interrupted;

static void interrupt(int number) { interrupted = number; }
static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }
static bool suffix(const char *s, const char *end) { size_t a = strlen(s), b = strlen(end); return a >= b && !strcmp(s + a - b, end); }
static bool join(char out[PATH_MAX], const char *a, const char *b) { int n = snprintf(out, PATH_MAX, "%s%s%s", a, *b ? "/" : "", b); return n >= 0 && n < PATH_MAX; }
static bool inside(const char *root, const char *file) { size_t n = strlen(root); return !strncmp(root, file, n) && (!file[n] || file[n] == '/' || !strcmp(root, "/")); }
static bool failed(Run *r, const char *message) { snprintf(r->error, sizeof r->error, "%s", message); return false; }
static bool integer(const char *s, unsigned *out, unsigned min, unsigned max) {
    char *end; errno = 0; unsigned long n = strtoul(s, &end, 10);
    if (errno || !*s || *s < '0' || *s > '9' || *end || n < min || n > max) return false;
    *out = (unsigned)n; return true;
}
static bool executable_path(Run *r) {
    char path[PATH_MAX];
#ifdef __APPLE__
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size)) return failed(r, "GEN_EXECUTABLE: current ws path is too long");
#else
    ssize_t size = readlink("/proc/self/exe", path, sizeof path - 1);
    if (size < 0 || size >= (ssize_t)sizeof path - 1) return failed(r, "GEN_EXECUTABLE: cannot locate current ws binary");
    path[size] = 0;
#endif
    if (!realpath(path, r->executable)) return failed(r, "GEN_EXECUTABLE: current ws binary is unavailable");
    return true;
}
static const char *variable(const Run *r, const Job *job, const char *name, char buffer[PATH_MAX]) {
    if (!strcmp(name, "WSROOT") || !strcmp(name, "WS_GEN_PROJECT")) return r->root;
    if (!strcmp(name, "WSMODULE") || !strcmp(name, "WS_GEN_MODULE")) return job->public_scope ? "" : job->module;
    if (!strcmp(name, "WS_GEN_ENTRY")) return job->entry;
    if (!strcmp(name, "WSFILE")) { const char *base = strrchr(job->entry, '/'); return base ? base + 1 : job->entry; }
    if (!strcmp(name, "WSLINE")) { snprintf(buffer, PATH_MAX, "%u", job->line); return buffer; }
    if (!strcmp(name, "WSPACKAGE")) return join(buffer, r->root, job->package) ? buffer : NULL;
    if (!strcmp(name, "DOLLAR")) return "$";
    const char *value = getenv(name); return value ? value : "";
}
static bool word_byte(Run *r, char *out, size_t *size, unsigned value) {
    if (!value) return failed(r, "GEN_DIRECTIVE: NUL is not permitted in command arguments");
    if (*size == MAX_COMMAND) return failed(r, "GEN_COMMAND_LIMIT: expanded command exceeds 64 KiB");
    out[(*size)++] = (char)value; return true;
}
static int hex_digit(unsigned char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static bool escaped(Run *r, const char *text, size_t length, size_t *at, char *out, size_t *size) {
    if (*at == length) return failed(r, "GEN_DIRECTIVE: unfinished quoted escape");
    unsigned char c = (unsigned char)text[(*at)++]; const char *letters = "abfnrtv\\\"", *values = "\a\b\f\n\r\t\v\\\"";
    const char *match = strchr(letters, c);
    if (match) return word_byte(r, out, size, (unsigned char)values[match - letters]);
    unsigned digits = c == 'x' ? 2 : c == 'u' ? 4 : c == 'U' ? 8 : 0;
    uint32_t value = 0;
    if (digits) {
        if (length - *at < digits) return failed(r, "GEN_DIRECTIVE: incomplete hexadecimal escape");
        for (unsigned i = 0; i < digits; ++i) { int d = hex_digit((unsigned char)text[(*at)++]); if (d < 0) return failed(r, "GEN_DIRECTIVE: invalid hexadecimal escape"); value = value * 16 + (unsigned)d; }
        if (c == 'x') return word_byte(r, out, size, value);
        if (value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) return failed(r, "GEN_DIRECTIVE: invalid Unicode scalar escape");
        if (value < 128) return word_byte(r, out, size, value);
        if (value < 0x800) return word_byte(r,out,size,0xc0|(value>>6)) && word_byte(r,out,size,0x80|(value&63));
        if (value < 0x10000) return word_byte(r,out,size,0xe0|(value>>12)) && word_byte(r,out,size,0x80|((value>>6)&63)) && word_byte(r,out,size,0x80|(value&63));
        return word_byte(r,out,size,0xf0|(value>>18)) && word_byte(r,out,size,0x80|((value>>12)&63)) && word_byte(r,out,size,0x80|((value>>6)&63)) && word_byte(r,out,size,0x80|(value&63));
    }
    if (c >= '0' && c <= '7' && length - *at >= 2) {
        value = c - '0';
        for (unsigned i = 0; i < 2; ++i) { c = (unsigned char)text[(*at)++]; if (c < '0' || c > '7') return failed(r, "GEN_DIRECTIVE: octal escapes require three digits"); value = value * 8 + c - '0'; }
        if (value <= 255) return word_byte(r, out, size, value);
    }
    return failed(r, "GEN_DIRECTIVE: unsupported quoted escape");
}
static bool expand_word(Run *r, const Job *job, const char *word, size_t length, char expanded[MAX_COMMAND + 1], size_t *size) {
    *size = 0;
    for (size_t i = 0; i < length;) {
        if (word[i] != '$') { if (!word_byte(r, expanded, size, (unsigned char)word[i++])) return false; continue; }
        size_t start = ++i, end = i; bool braces = i < length && word[i] == '{';
        if (braces) start = end = ++i;
        while (end < length && ((word[end] >= 'a' && word[end] <= 'z') || (word[end] >= 'A' && word[end] <= 'Z') || (word[end] >= '0' && word[end] <= '9') || word[end] == '_')) ++end;
        if (braces && (end == start || end == length || word[end] != '}')) return failed(r, "GEN_DIRECTIVE: invalid ${NAME} expansion");
        if (end == start) { if (!word_byte(r, expanded, size, '$')) return false; continue; }
        char *name = strndup(word + start, end - start); if (!name) return failed(r, "GEN_MEMORY: variable allocation failed");
        char buffer[PATH_MAX]; const char *value = variable(r, job, name, buffer); free(name);
        if (!value) return failed(r, "GEN_PATH: expanded package path too long");
        for (size_t n = 0; value[n]; ++n) if (!word_byte(r, expanded, size, (unsigned char)value[n])) return false;
        i = end + (braces ? 1 : 0);
    }
    expanded[*size] = 0; return true;
}
static void free_arguments(Job *job) { for (size_t i = 0; i < job->argc; ++i) free(job->argv[i]); job->argc = 0; }
static bool append_argument(Run *r, Job *job, const char *value) {
    size_t size = strlen(value) + 1;
    if (job->argc == MAX_ARGS || job->argument_bytes + size > MAX_COMMAND || r->arguments_bytes + size > MAX_LOG_TOTAL)
        return failed(r, "GEN_COMMAND_LIMIT: argv exceeds 128 arguments, 64 KiB per job or 512 KiB total");
    job->argv[job->argc] = strdup(value); if (!job->argv[job->argc]) return failed(r, "GEN_MEMORY: command allocation failed");
    ++job->argc; job->argument_bytes += size; r->arguments_bytes += size; return true;
}
static bool command(Run *r, Job *job, const char *text, size_t length) {
    if (length > MAX_COMMAND) return failed(r, "GEN_COMMAND_LIMIT: directive exceeds 64 KiB");
    for (size_t at = 0; at < length;) {
        while (at < length && (text[at] == ' ' || text[at] == '\t')) ++at;
        if (at == length) break;
        if (job->argc == MAX_ARGS) return failed(r, "GEN_COMMAND_LIMIT: at most 128 command arguments");
        char word[MAX_COMMAND + 1], expanded[MAX_COMMAND + 1]; size_t size = 0, expanded_size;
        bool quoted = text[at] == '"'; if (quoted) ++at;
        while (at < length && (quoted ? text[at] != '"' : text[at] != ' ' && text[at] != '\t')) {
            unsigned char c = (unsigned char)text[at++];
            if (quoted && c == '\\') { if (!escaped(r, text, length, &at, word, &size)) return false; }
            else { if (!quoted && c == '"') return failed(r, "GEN_DIRECTIVE: quoted arguments must begin at a token boundary"); if (!word_byte(r, word, &size, c)) return false; }
        }
        if (quoted && (at == length || text[at++] != '"')) return failed(r, "GEN_DIRECTIVE: unterminated double-quoted argument");
        if (quoted && at < length && text[at] != ' ' && text[at] != '\t') return failed(r, "GEN_DIRECTIVE: whitespace required after quoted argument");
        if (!expand_word(r, job, word, size, expanded, &expanded_size)) return false;
        if (!job->argc && !expanded_size) return failed(r, "GEN_DIRECTIVE: executable name is empty");
        const char *value = expanded;
        if (!job->argc && !strcmp(expanded, "ws")) { if (!*r->executable && !executable_path(r)) return false; value = r->executable; expanded_size = strlen(value); }
        if (!append_argument(r, job, value)) return false;
    }
    if (!job->argc) return failed(r, "GEN_DIRECTIVE: command must not be empty");
    for (int i = 0; i < r->arg_count; ++i) if (!append_argument(r, job, r->args[i])) return false;
    return true;
}
static void usage(void) {
    puts("Usage: ws gen [--project DIR] [--module NAME] [--path DIR_OR_FILE]\n"
         "              [--list | --check] [--json] [--timeout-ms 100..3600000]\n"
         "              [--memory-mb 16..1024] [-- ARGS...]\n"
         "Runs real --ws:gen directives and legacy *.gen.ws tools explicitly.\n"
         "Default project '.', timeout 30000 ms per tool, Lua heap 128 MiB.\n"
         "Entries are sorted by module and project-relative path; stop on first failure.");
}
static bool options(Run *r, int argc, char **argv) {
    r->project = "."; r->timeout = 30000; r->memory = 128;
    for (int i = 0; i < argc; ++i) {
        const char *a = argv[i];
        if (!strcmp(a, "--")) { r->args = argv + i + 1; r->arg_count = argc - i - 1; break; }
        if (!strcmp(a, "--json")) { r->json = true; continue; }
        if (!strcmp(a, "--list")) { r->list = true; continue; }
        if (!strcmp(a, "--check")) { r->check = true; continue; }
        if (i + 1 >= argc) return failed(r, "GEN_ARGUMENT: option requires a value");
        const char *v = argv[++i];
        if (!strcmp(a, "--project")) r->project = v;
        else if (!strcmp(a, "--module")) {
            if (!*v || r->module_count == MAX_FILTERS) return failed(r, "GEN_ARGUMENT: invalid or excessive module selectors");
            r->modules[r->module_count++] = v;
        } else if (!strcmp(a, "--path")) {
            if (!*v || r->path_count == MAX_FILTERS) return failed(r, "GEN_ARGUMENT: invalid or excessive path selectors");
            r->paths[r->path_count++] = v;
        } else if (!strcmp(a, "--timeout-ms")) {
            if (!integer(v, &r->timeout, 100, 3600000)) return failed(r, "GEN_ARGUMENT: invalid timeout");
        } else if (!strcmp(a, "--memory-mb")) {
            if (!integer(v, &r->memory, 16, 1024)) return failed(r, "GEN_ARGUMENT: invalid Lua memory limit");
        } else return failed(r, "GEN_ARGUMENT: unknown option (generator arguments follow --)");
    }
    if (r->list && r->check) return failed(r, "GEN_ARGUMENT: --list and --check are mutually exclusive");
    if (!realpath(r->project, r->root)) return failed(r, "GEN_PROJECT: project must be an existing directory");
    struct stat st; if (stat(r->root, &st) || !S_ISDIR(st.st_mode)) return failed(r, "GEN_PROJECT: project must be a directory");
    for (size_t i = 0; i < r->path_count; ++i) {
        char path[PATH_MAX], actual[PATH_MAX];
        if (r->paths[i][0] == '/') { if (snprintf(path, sizeof path, "%s", r->paths[i]) >= (int)sizeof path) return failed(r, "GEN_PATH: path too long"); }
        else if (!join(path, r->root, r->paths[i])) return failed(r, "GEN_PATH: path too long");
        if (!realpath(path, actual) || !inside(r->root, actual)) return failed(r, "GEN_PATH: selector must exist inside the project");
        if (lstat(path, &st) || S_ISLNK(st.st_mode) || (!S_ISDIR(st.st_mode) && (!S_ISREG(st.st_mode) || !suffix(path, ".ws"))))
            return failed(r, "GEN_PATH: selector must be a real directory or *.ws file");
        const char *relative = actual + strlen(r->root); if (*relative == '/') ++relative;
        snprintf(r->path_storage[i], PATH_MAX, "%s", relative); r->paths[i] = r->path_storage[i];
    }
    return true;
}
static bool selected_path(const Run *r, const char *path) {
    if (!r->path_count) return true;
    for (size_t i = 0; i < r->path_count; ++i) { size_t n = strlen(r->paths[i]); if (!n || (!strncmp(path, r->paths[i], n) && (!path[n] || path[n] == '/'))) return true; }
    return false;
}
static bool package_for(Run *r, Job *job, bool allow_missing) {
    if (ws_loader_project_package(r->root, job->entry, job->module, sizeof job->module,
            job->package, sizeof job->package, r->error, sizeof r->error)) {
        if (!allow_missing || strncmp(r->error, "UNCLASSIFIED_SOURCE:", 20)) return false;
        r->error[0] = 0; job->module[0] = 0; job->public_scope = false;
        snprintf(job->package, sizeof job->package, "%s", job->directory); return true;
    }
    job->metadata = true; job->public_scope = !*job->module;
    if (job->public_scope) snprintf(job->module, sizeof job->module, "@public");
    return true;
}
static bool selected_module(const Run *r, const Job *job) {
    if (!r->module_count) return true;
    for (size_t i = 0; i < r->module_count; ++i) if (!strcmp(r->modules[i], job->module)) return true;
    return false;
}
typedef struct { Run *run; Job base; bool initialized; size_t seen; } DirectiveContext;
static int found_directive(void *context, unsigned line, const char *text, size_t length) {
    DirectiveContext *c = context; Run *r = c->run; ++c->seen;
    if (!c->initialized) { if (!package_for(r, &c->base, true)) return 1; c->initialized = true; }
    if (!selected_module(r, &c->base)) return 0;
    if (r->count == MAX_JOBS) { failed(r, "GEN_SOURCE_LIMIT: at most 128 selected generation jobs"); return 1; }
    Job job = c->base; job.directive = true; job.line = line;
    if (!command(r, &job, text, length)) { free_arguments(&job); return 1; }
    r->jobs[r->count++] = job; return 0;
}
static bool source_unchanged(const struct stat *a, const struct stat *b) {
    if (a->st_dev != b->st_dev || a->st_ino != b->st_ino || a->st_size != b->st_size || a->st_mode != b->st_mode) return false;
#ifdef __APPLE__
    return a->st_mtimespec.tv_sec == b->st_mtimespec.tv_sec && a->st_mtimespec.tv_nsec == b->st_mtimespec.tv_nsec && a->st_ctimespec.tv_sec == b->st_ctimespec.tv_sec && a->st_ctimespec.tv_nsec == b->st_ctimespec.tv_nsec;
#else
    return a->st_mtim.tv_sec == b->st_mtim.tv_sec && a->st_mtim.tv_nsec == b->st_mtim.tv_nsec && a->st_ctim.tv_sec == b->st_ctim.tv_sec && a->st_ctim.tv_nsec == b->st_ctim.tv_nsec;
#endif
}
static bool discover_file(Run *r, const char *relative, const char *full) {
    int fd = open(full, O_RDONLY | O_NOFOLLOW | O_NONBLOCK); struct stat before, after, current;
    if (fd < 0) return failed(r, "GEN_SOURCE_IO: source cannot be opened");
    if (fstat(fd, &before) || !S_ISREG(before.st_mode) || before.st_size < 0 || before.st_size > 4 * 1024 * 1024) {
        close(fd); return failed(r, "GEN_SOURCE_LIMIT: WS source must be a regular file of at most 4 MiB");
    }
    size_t size = (size_t)before.st_size, got = 0; char *source = malloc(size + 1);
    if (++r->scanned > 1024 || size > 32 * 1024 * 1024 - r->source_bytes) { close(fd); free(source); return failed(r, "GEN_SOURCE_LIMIT: at most 1024 WS files and 32 MiB scanned content"); }
    r->source_bytes += size;
    if (!source) { close(fd); return failed(r, "GEN_MEMORY: source allocation failed"); }
    while (got < size) { ssize_t n = read(fd, source + got, size - got); if (n > 0) got += (size_t)n; else if (n < 0 && errno == EINTR) continue; else break; }
    bool stable = got == size && !fstat(fd, &after) && !lstat(full, &current) && source_unchanged(&before, &after) && source_unchanged(&after, &current);
    close(fd); source[size] = 0;
    if (!stable) { free(source); return failed(r, "GEN_SOURCE_CHANGED: source changed while being captured"); }
    DirectiveContext context = {.run = r, .base = {.status = "NOT_RUN", .exit_code = -1}};
    snprintf(context.base.entry, sizeof context.base.entry, "%s", relative);
    snprintf(context.base.directory, sizeof context.base.directory, "%s", relative);
    char *slash = strrchr(context.base.directory, '/'); if (slash) *slash = 0; else context.base.directory[0] = 0;
    int result = ws_compiler_scan_gen_directives(source, size, found_directive, &context, r->error, sizeof r->error); free(source);
    if (result) return false;
    if (!context.seen && suffix(relative, ".gen.ws")) {
        if (!package_for(r, &context.base, false)) return false;
        if (selected_module(r, &context.base)) {
            if (r->count == MAX_JOBS) return failed(r, "GEN_SOURCE_LIMIT: at most 128 selected generation jobs");
            r->jobs[r->count++] = context.base;
        }
    }
    return true;
}
static bool discover(Run *r, const char *relative, unsigned depth) {
    if (depth > 64) return failed(r, "GEN_SOURCE_LIMIT: directory depth exceeds 64");
    char directory[PATH_MAX]; if (!join(directory, r->root, relative)) return failed(r, "GEN_PATH: path too long");
    DIR *d = opendir(directory); if (!d) return failed(r, "GEN_SOURCE_IO: cannot scan directory");
    bool ok = true;
    for (;;) {
        errno = 0; struct dirent *e = readdir(d);
        if (!e) { if (errno) ok = failed(r, "GEN_SOURCE_IO: directory changed or unreadable"); break; }
        if (++r->directory_entries > 65536) { ok = failed(r, "GEN_SOURCE_LIMIT: at most 65536 directory entries"); break; }
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "build") || !strcmp(e->d_name, "vendor") || !strcmp(e->d_name, "node_modules")) continue;
        char path[PATH_MAX], full[PATH_MAX];
        int n = snprintf(path, sizeof path, "%s%s%s", relative, *relative ? "/" : "", e->d_name);
        struct stat st;
        if (n < 0 || n >= (int)sizeof path || !join(full, r->root, path) || lstat(full, &st)) { ok = failed(r, "GEN_SOURCE_IO: cannot inspect source path"); break; }
        if (S_ISDIR(st.st_mode)) { if (!discover(r, path, depth + 1)) { ok = false; break; } }
        else if (suffix(path, ".ws") && selected_path(r, path)) {
            if (!S_ISREG(st.st_mode)) { ok = failed(r, "GEN_SOURCE_SYMLINK: generator must be a regular file"); break; }
            if (!discover_file(r, path, full)) { ok = false; break; }
        }
    }
    closedir(d); return ok;
}
static int order(const void *a, const void *b) { const Job *x = a, *y = b; int n = strcmp(x->module, y->module); if (!n) n = strcmp(x->entry, y->entry); return n ? n : x->line < y->line ? -1 : x->line > y->line; }
static void suppress_explicit_run_targets(Run *r) {
    bool suppress[MAX_JOBS] = {false};
    for (size_t i = 0; i < r->count; ++i) {
        const Job *directive = &r->jobs[i];
        if (!directive->directive || directive->argc < 3 || strcmp(directive->argv[1], "run")) continue;
        if (!*r->executable && !executable_path(r)) return;
        char actual[PATH_MAX]; if (!realpath(directive->argv[0], actual) || strcmp(actual, r->executable)) continue;
        size_t at = 2;
        while (at < directive->argc && directive->argv[at][0] == '-') {
            const char *option = directive->argv[at++];
            if (!strcmp(option, "--")) break;
            if (strcmp(option, "--project") && strcmp(option, "--timeout-ms") && strcmp(option, "--memory-mb")) { at = directive->argc; break; }
            if (at < directive->argc) ++at;
        }
        if (at == directive->argc) continue;
        char cwd[PATH_MAX], path[PATH_MAX], target[PATH_MAX];
        if (!join(cwd, r->root, directive->directory)) continue;
        if (directive->argv[at][0] == '/') { if (snprintf(path, sizeof path, "%s", directive->argv[at]) >= (int)sizeof path) continue; }
        else if (!join(path, cwd, directive->argv[at])) continue;
        if (!realpath(path, target) || !inside(r->root, target)) continue;
        for (size_t n = 0; n < r->count; ++n) if (!r->jobs[n].directive) {
            char legacy[PATH_MAX]; if (join(legacy, r->root, r->jobs[n].entry) && !strcmp(legacy, target)) suppress[n] = true;
        }
    }
    size_t count = 0;
    for (size_t i = 0; i < r->count; ++i) if (!suppress[i]) { if (count != i) r->jobs[count] = r->jobs[i]; ++count; }
    r->count = count;
}
static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    Tool *t = context; if (!pointer) old = 0;
    if (!size) { free(pointer); t->bytes -= old; return NULL; }
    if (size > old && size - old > t->limit - t->bytes) return NULL;
    void *next = realloc(pointer, size); if (next) t->bytes = t->bytes - old + size; return next;
}
static void remove_field(lua_State *L, const char *table, const char *field) {
    lua_getglobal(L, table); if (lua_istable(L, -1)) { lua_pushnil(L); lua_setfield(L, -2, field); } lua_pop(L, 1);
}
static int execute(lua_State *L) {
    Tool *t = lua_touserdata(L, 1); const Run *r = t->run; const Job *job = t->job;
    luaL_openlibs(L);
    remove_field(L, "io", "popen");
    const char *os_fields[] = {"execute", "exit", "setlocale", "tmpname", NULL};
    for (size_t i = 0; os_fields[i]; ++i) remove_field(L, "os", os_fields[i]);
    remove_field(L, "string", "dump");
    const char *globals[] = {"package", "debug", "load", "loadfile", "dofile", "_G", NULL};
    for (size_t i = 0; globals[i]; ++i) { lua_pushnil(L); lua_setglobal(L, globals[i]); }
    lua_createtable(L, r->arg_count, 1);
    lua_pushstring(L, job->entry); lua_rawseti(L, -2, 0);
    for (int i = 0; i < r->arg_count; ++i) { lua_pushstring(L, r->args[i]); lua_rawseti(L, -2, i + 1); }
    lua_setglobal(L, "arg");
    ws_loader_set_library(t->loader, ws_lualib_loader_require,
                          ws_lualib_contains,
                          ws_lualib_source_lookup,
                          ws_lualib_is_caller,
                          (void *)(uintptr_t)WS_LUALIB_GEN);
    ws_loader_install(L, t->loader);
    if (ws_loader_load_entry(L, t->loader, job->entry) != LUA_OK) return lua_error(L);
    return 0;
}
static void child(const Run *r, const Job *job, int out, int err) {
    (void)setpgid(0, 0); signal(SIGINT, SIG_DFL); signal(SIGTERM, SIG_DFL); signal(SIGPIPE, SIG_DFL);
    int input = open("/dev/null", O_RDONLY);
    if (input < 0 || dup2(input, STDIN_FILENO) < 0 || dup2(out, STDOUT_FILENO) < 0 || dup2(err, STDERR_FILENO) < 0) _exit(2);
    if (input > 2) close(input); if (out > 2) close(out); if (err > 2) close(err);
    char cwd[PATH_MAX], error[4096];
    if (!join(cwd, r->root, job->directive ? job->directory : job->package) || chdir(cwd)) { fputs("GEN_CWD: cannot enter source/package directory\n", stderr); _exit(2); }
    const char *variables[] = {"WS_GEN_PROJECT", "WS_GEN_MODULE", "WS_GEN_ENTRY", "WSFILE", "WSLINE", "WSMODULE", "WSPACKAGE", "WSROOT", "DOLLAR", NULL};
    for (size_t i = 0; variables[i]; ++i) {
        char buffer[PATH_MAX]; const char *value = variable(r, job, variables[i], buffer);
        if (!value || setenv(variables[i], value, 1)) { fputs("GEN_ENV: cannot initialize environment\n", stderr); _exit(2); }
    }
    if (job->directive) { execvp(job->argv[0], job->argv); fprintf(stderr, "GEN_EXEC: %s: %s\n", job->argv[0], strerror(errno)); _exit(127); }
    Tool tool = {.limit = (size_t)r->memory * 1024 * 1024, .run = r, .job = job};
    tool.loader = ws_loader_create_tool(r->generation, error, sizeof error);
    if (!tool.loader) { fprintf(stderr, "GEN_LOADER: %s\n", error); _exit(2); }
    lua_State *L = lua_newstate(allocate, &tool, 0);
    if (!L) { ws_loader_destroy(tool.loader); fputs("GEN_MEMORY_LIMIT\n", stderr); _exit(CHILD_MEMORY_EXIT); }
    lua_pushcfunction(L, execute); lua_pushlightuserdata(L, &tool);
    int status = lua_pcall(L, 1, 0, 0);
    if (status != LUA_OK) {
        const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string generator error";
        fprintf(stderr, "%s\n", message);
    }
    lua_close(L); ws_loader_destroy(tool.loader); fflush(NULL);
    _exit(status == LUA_OK ? 0 : status == LUA_ERRMEM ? CHILD_MEMORY_EXIT : 1);
}
static void append(Run *r, Log *log, const char *data, size_t size) {
    log->bytes += size; size_t keep = size;
    if (keep > MAX_LOG - log->size) keep = MAX_LOG - log->size;
    if (keep > MAX_LOG_TOTAL - r->retained) keep = MAX_LOG_TOTAL - r->retained;
    if (keep < size) log->truncated = true;
    if (!keep) return;
    char *next = realloc(log->data, log->size + keep + 1);
    if (!next) { log->truncated = true; return; }
    log->data = next; memcpy(next + log->size, data, keep); log->size += keep; next[log->size] = 0; r->retained += keep;
}
static int run_job(Run *r, Job *job) {
    int out[2], err[2];
    if (pipe(out)) { failed(r, "GEN_PIPE: cannot capture output"); return 2; }
    if (pipe(err)) { close(out[0]); close(out[1]); failed(r, "GEN_PIPE: cannot capture errors"); return 2; }
    fflush(NULL); uint64_t start = now_ms(); pid_t pid = fork();
    if (!pid) { close(out[0]); close(err[0]); child(r, job, out[1], err[1]); }
    close(out[1]); close(err[1]);
    if (pid < 0) { close(out[0]); close(err[0]); failed(r, "GEN_FORK: cannot start generator"); return 2; }
    (void)setpgid(pid, pid); (void)fcntl(out[0], F_SETFL, O_NONBLOCK); (void)fcntl(err[0], F_SETFL, O_NONBLOCK);
    struct pollfd fds[2] = {{out[0], POLLIN, 0}, {err[0], POLLIN, 0}};
    int status = 0; bool exited = false, killed = false; uint64_t stop_at = 0, exit_at = 0;
    for (;;) {
        uint64_t now = now_ms();
        if (!exited && !killed && (interrupted || now - start >= r->timeout)) {
            job->status = interrupted ? "CANCELLED" : "TIMEOUT"; killed = true; stop_at = now; (void)kill(-pid, SIGTERM);
        }
        if (killed && !exited && now - stop_at >= 1000) (void)kill(-pid, SIGKILL);
        (void)poll(fds, 2, 20);
        for (unsigned i = 0; i < 2; ++i) if (fds[i].fd >= 0) {
            char buffer[8192]; ssize_t n = -1;
            /* A producer can keep a pipe readable forever. Bound each drain
             * turn so output cannot starve the wall-clock watchdog/waitpid. */
            for (unsigned chunk = 0; chunk < 32; ++chunk) {
                n = read(fds[i].fd, buffer, sizeof buffer);
                if (n <= 0) break;
                append(r, i ? &job->err : &job->out, buffer, (size_t)n);
            }
            if (!n || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) { close(fds[i].fd); fds[i].fd = -1; }
        }
        if (!exited) { pid_t result = waitpid(pid, &status, WNOHANG); if (result == pid) { exited = true; exit_at = now_ms(); } else if (result < 0 && errno != EINTR) { failed(r, "GEN_WAIT: child status unavailable"); break; } }
        if (exited && ((fds[0].fd < 0 && fds[1].fd < 0) || now_ms() - exit_at >= 250)) break;
    }
    for (unsigned i = 0; i < 2; ++i) if (fds[i].fd >= 0) { close(fds[i].fd); (i ? &job->err : &job->out)->truncated = true; }
    if (!exited) { (void)kill(-pid, SIGKILL); while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {} }
    /* Explicit external commands may start background children. The process
     * group belongs to this job; do not leave its remaining members running. */
    if (job->directive && kill(-pid, SIGTERM) == 0) {
        struct timespec grace = {0, 20000000}; nanosleep(&grace, NULL); (void)kill(-pid, SIGKILL);
    }
    job->elapsed = now_ms() - start;
    if (WIFEXITED(status)) job->exit_code = WEXITSTATUS(status);
    if (WIFSIGNALED(status)) job->signal_number = WTERMSIG(status);
    if (killed) return interrupted ? 128 + interrupted : 2;
    if (job->signal_number) { job->status = "SIGNAL"; return 2; }
    if (!job->directive && job->exit_code == CHILD_MEMORY_EXIT) { job->status = "MEMORY_LIMIT"; return 2; }
    if (job->exit_code) { job->status = "FAILED"; return !job->directive && job->exit_code == 2 ? 2 : 1; }
    job->status = "PASSED"; return *r->error ? 2 : 0;
}
static void string(const char *data, size_t size) {
    putchar('"');
    for (size_t i = 0; i < size; ++i) {
        unsigned char c = (unsigned char)data[i];
        if (c == '"' || c == '\\') { putchar('\\'); putchar(c); }
        else if (c < 32 || c == 127) printf("\\u%04x", c);
        else if (c < 128) putchar(c);
        else {
            size_t width = c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
            bool valid = width && i + width <= size;
            for (size_t j = 1; valid && j < width; ++j) if (((unsigned char)data[i + j] & 0xc0) != 0x80) valid = false;
            if (valid && ((c == 0xe0 && (unsigned char)data[i + 1] < 0xa0) || (c == 0xed && (unsigned char)data[i + 1] >= 0xa0) ||
                          (c == 0xf0 && (unsigned char)data[i + 1] < 0x90) || (c == 0xf4 && (unsigned char)data[i + 1] >= 0x90))) valid = false;
            if (valid) { fwrite(data + i, 1, width, stdout); i += width - 1; } else printf("\\u%04x", c);
        }
    }
    putchar('"');
}
static void text(const char *s) { string(s, strlen(s)); }
static bool verify_plan(Run *r) {
    for (size_t i = 0; i < r->count; ++i) {
        const Job *job = &r->jobs[i];
        if (job->directive) continue;
        char executable[PATH_MAX], module[512], directory[PATH_MAX];
        size_t length = strlen(job->entry);
        if (length < 3 || length + 2 > sizeof executable) return failed(r, "GEN_PATH: artifact path too long");
        memcpy(executable, job->entry, length - 3); memcpy(executable + length - 3, ".lua", 5);
        if (ws_loader_project_package(r->generation, executable, module, sizeof module,
                directory, sizeof directory, r->error, sizeof r->error)) return false;
        if ((!*module) != job->public_scope || strcmp(*module ? module : "@public", job->module) || strcmp(directory, job->package))
            return failed(r, "GEN_PLAN_CHANGED: package owner or directory changed between discovery and captured compilation");
    }
    return true;
}
static void report(const Run *r, int result) {
    if (!r->json) {
        if (r->compile_json && result && *r->error) fprintf(stderr, "%s\n", r->error);
        else if (*r->error) fprintf(stderr, "%s\n", r->error);
        for (size_t i = 0; i < r->count; ++i) {
            const Job *j = &r->jobs[i];
            fprintf(stderr, "%s %s [%s]\n", j->status, j->entry, j->module);
            if (j->out.size) fwrite(j->out.data, 1, j->out.size, stdout);
            if (j->err.size) fwrite(j->err.data, 1, j->err.size, stderr);
            if (j->out.truncated || j->err.truncated) fprintf(stderr, "[generator output truncated]\n");
        }
        return;
    }
    printf("{\"schema_version\":1,\"column_encoding\":\"utf8\",\"success\":%s,\"project\":", result ? "false" : "true"); text(*r->root ? r->root : r->project ? r->project : ".");
    printf(",\"mode\":\"%s\",\"diagnostics\":[", r->list ? "list" : r->check ? "check" : "run");
    if (*r->error) { fputs("{\"file\":", stdout); text(*r->root ? r->root : "."); fputs(",\"line\":1,\"column\":1,\"severity\":\"error\",\"code\":\"GEN_FAILURE\",\"message\":", stdout); text(r->error); putchar('}'); }
    fputs("],\"compile\":", stdout); if (r->compile_json) fwrite(r->compile_json, 1, r->compile_size, stdout); else fputs("null", stdout);
    fputs(",\"entries\":[", stdout);
    for (size_t i = 0; i < r->count; ++i) {
        const Job *j = &r->jobs[i]; if (i) putchar(','); fputs("{\"entry\":", stdout); text(j->entry);
        fputs(",\"module\":", stdout); text(j->module); fputs(",\"package_directory\":", stdout); text(j->package);
        printf(",\"public\":%s", j->public_scope ? "true" : "false");
        printf(",\"kind\":\"%s\",\"line\":%u,\"argv\":[", j->directive ? "directive" : "script", j->line);
        for (size_t a = 0; a < j->argc; ++a) { if (a) putchar(','); text(j->argv[a]); } putchar(']');
        fputs(",\"status\":", stdout); text(j->status); printf(",\"exit_code\":%d,\"signal\":%d,\"elapsed_ms\":%llu", j->exit_code, j->signal_number, (unsigned long long)j->elapsed);
        fputs(",\"stdout\":", stdout); string(j->out.data ? j->out.data : "", j->out.size);
        fputs(",\"stderr\":", stdout); string(j->err.data ? j->err.data : "", j->err.size);
        printf(",\"stdout_bytes\":%llu,\"stderr_bytes\":%llu,\"stdout_truncated\":%s,\"stderr_truncated\":%s}", (unsigned long long)j->out.bytes, (unsigned long long)j->err.bytes, j->out.truncated ? "true" : "false", j->err.truncated ? "true" : "false");
    }
    fputs("]}\n", stdout);
}
int ws_generation_main(int argc, char **argv) {
    Run *r = calloc(1, sizeof *r); if (!r) { fputs("GEN_MEMORY: allocation failed\n", stderr); return 2; }
    for (int i = 0; i < argc && strcmp(argv[i], "--"); ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(); free(r); return 0; }
        if (!strcmp(argv[i], "--json")) r->json = true;
    }
    int result = 2;
    if (!options(r, argc, argv) || !discover(r, "", 0)) goto done;
    suppress_explicit_run_targets(r); if (*r->error) goto done;
    qsort(r->jobs, r->count, sizeof r->jobs[0], order);
    if (!r->count && (r->module_count || r->path_count)) { failed(r, "GEN_SELECTION_EMPTY: no matching generators"); goto done; }
    if (r->list) { for (size_t i = 0; i < r->count; ++i) r->jobs[i].status = "SELECTED"; result = 0; goto done; }
    if (!r->count) { result = 0; goto done; }
    char output[PATH_MAX]; if (!join(output, r->root, ".ws-gen")) { failed(r, "GEN_PATH: project path too long"); goto done; }
    const char *entries[MAX_JOBS]; size_t entry_count = 0;
    for (size_t i = 0; i < r->count; ++i) if (!r->jobs[i].directive) entries[entry_count++] = r->jobs[i].entry;
    result = 0;
    if (entry_count) {
        result = ws_compiler_build_project_report(r->root, output, entries, entry_count, "gen", &r->compile_json, &r->compile_size, r->error, sizeof r->error);
        if (result) { if (!*r->error) failed(r, "GEN_COMPILE_FAILED: generator compilation failed"); goto done; }
        char current[PATH_MAX]; if (!join(current, output, "current") || !realpath(current, r->generation)) { result = 2; failed(r, "GEN_OUTPUT: generated snapshot unavailable"); goto done; }
        if (!verify_plan(r)) { result = 2; goto done; }
    }
    if (r->check) { for (size_t i = 0; i < r->count; ++i) r->jobs[i].status = "CHECKED"; goto done; }
    struct sigaction action = {0}, old_int, old_term; action.sa_handler = interrupt; sigemptyset(&action.sa_mask);
    interrupted = 0; sigaction(SIGINT, &action, &old_int); sigaction(SIGTERM, &action, &old_term);
    for (size_t i = 0; i < r->count; ++i) {
        if (interrupted) { result = 128 + interrupted; break; }
        result = run_job(r, &r->jobs[i]); if (result) break;
    }
    sigaction(SIGINT, &old_int, NULL); sigaction(SIGTERM, &old_term, NULL);
done:
    report(r, result); free(r->compile_json);
    for (size_t i = 0; i < r->count; ++i) { free_arguments(&r->jobs[i]); free(r->jobs[i].out.data); free(r->jobs[i].err.data); }
    free(r); return result;
}
