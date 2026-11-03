#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include "script.h"
#include "compiler/compiler.h"
#include "loader/loader.h"
#include "lualib/library.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include <errno.h>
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

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

enum { CHILD_MEMORY_EXIT = 125 };
typedef struct Script {
    char root[PATH_MAX], source[PATH_MAX], entry[PATH_MAX], output[PATH_MAX];
    const char *project, *file;
    char **args;
    int arg_count;
    unsigned timeout, memory;
    bool help;
} Script;
typedef struct Environment {
    const Script *script;
    WsLoader *loader;
    size_t bytes, limit;
} Environment;

static volatile sig_atomic_t interrupted;
static void interrupt(int number) { interrupted = number; }
static uint64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
static bool suffix(const char *text, const char *end) {
    size_t size = strlen(text), length = strlen(end);
    return size >= length && !strcmp(text + size - length, end);
}
static bool join(char out[PATH_MAX], const char *directory, const char *path) {
    int length = snprintf(out, PATH_MAX, "%s%s%s", directory, *path ? "/" : "", path);
    return length >= 0 && length < PATH_MAX;
}
static bool inside(const char *root, const char *path) {
    size_t length = strlen(root);
    return !strncmp(root, path, length) && (!path[length] || path[length] == '/' || !strcmp(root, "/"));
}
static bool error(const char *message) { fprintf(stderr, "%s\n", message); return false; }
static bool integer(const char *text, unsigned *value, unsigned minimum, unsigned maximum) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(text, &end, 10);
    if (errno || !*text || *text < '0' || *text > '9' || *end || n < minimum || n > maximum) return false;
    *value = (unsigned)n;
    return true;
}
static void usage(void) {
    puts("Usage: ws run [--project DIR] [--timeout-ms 100..3600000]\n"
         "              [--memory-mb 16..1024] FILE.ws [-- ARGS...]\n"
         "Compile and run one standalone WS script; does not start a service.\n"
         "Default project is the script directory; explicit project anchors relative FILE.\n"
         "Default total timeout 30000 ms, script Lua heap 128 MiB.\n"
         "Working directory and standard streams are inherited; arg[0] is the canonical WS path.");
}
static bool options(Script *s, int argc, char **argv) {
    s->timeout = 30000;
    s->memory = 128;
    int index = 0;
    while (index < argc) {
        const char *argument = argv[index++];
        if (!strcmp(argument, "--help") || !strcmp(argument, "-h")) { s->help = true; return true; }
        if (!strcmp(argument, "--")) {
            if (index == argc) return error("RUN_ARGUMENT: script is required after --");
            s->file = argv[index++];
            break;
        }
        if (*argument != '-') { s->file = argument; break; }
        if (strcmp(argument, "--project") && strcmp(argument, "--timeout-ms") && strcmp(argument, "--memory-mb"))
            return error("RUN_ARGUMENT: unknown option");
        if (index == argc) return error("RUN_ARGUMENT: option requires a value");
        const char *value = argv[index++];
        if (!strcmp(argument, "--project")) s->project = value;
        else if (!strcmp(argument, "--timeout-ms")) {
            if (!integer(value, &s->timeout, 100, 3600000)) return error("RUN_ARGUMENT: invalid timeout");
        } else if (!integer(value, &s->memory, 16, 1024)) return error("RUN_ARGUMENT: invalid script Lua memory limit");
    }
    if (!s->file || !*s->file) return error("RUN_ARGUMENT: one WS script is required");
    if (index < argc && !strcmp(argv[index], "--")) ++index;
    s->args = argv + index;
    s->arg_count = argc - index;
    if (!suffix(s->file, ".ws") || suffix(s->file, ".d.ws") || suffix(s->file, ".test.ws") || suffix(s->file, "_test.ws"))
        return error("RUN_SOURCE: expected an ordinary *.ws or *.gen.ws script, not a test or declaration");
    char requested[PATH_MAX];
    struct stat st;
    if (s->project) {
        if (!realpath(s->project, s->root) || stat(s->root, &st) || !S_ISDIR(st.st_mode))
            return error("RUN_PROJECT: project must be an existing directory");
        if (*s->file == '/') {
            if (snprintf(requested, sizeof requested, "%s", s->file) >= (int)sizeof requested) return error("RUN_PATH: script path too long");
        } else if (!join(requested, s->root, s->file)) return error("RUN_PATH: script path too long");
    } else if (snprintf(requested, sizeof requested, "%s", s->file) >= (int)sizeof requested) return error("RUN_PATH: script path too long");
    if (lstat(requested, &st) || !S_ISREG(st.st_mode) || !realpath(requested, s->source))
        return error("RUN_SOURCE: script must be an existing regular file, not a symlink");
    if (!suffix(s->source, ".ws") || suffix(s->source, ".d.ws") || suffix(s->source, ".test.ws") || suffix(s->source, "_test.ws"))
        return error("RUN_SOURCE: resolved script is a test or declaration");
    if (!s->project) {
        snprintf(s->root, sizeof s->root, "%s", s->source);
        char *slash = strrchr(s->root, '/');
        if (!slash) return error("RUN_PATH: canonical script path has no directory");
        if (slash == s->root) slash[1] = 0;
        else *slash = 0;
    }
    if (!inside(s->root, s->source)) return error("RUN_PATH: script must be inside project");
    const char *relative = s->source + strlen(s->root);
    if (*relative == '/') ++relative;
    if (!*relative) return error("RUN_SOURCE: expected a script file");
    snprintf(s->entry, sizeof s->entry, "%s", relative);
    return join(s->output, s->root, ".ws-run") || error("RUN_PATH: output path too long");
}
static void *allocate(void *context, void *pointer, size_t old, size_t size) {
    Environment *environment = context;
    if (!pointer) old = 0;
    if (!size) { free(pointer); environment->bytes -= old; return NULL; }
    if (size > old && (environment->bytes > environment->limit || size - old > environment->limit - environment->bytes)) return NULL;
    void *next = realloc(pointer, size);
    if (next) environment->bytes = environment->bytes - old + size;
    return next;
}
static void remove_field(lua_State *L, const char *table, const char *field) {
    lua_getglobal(L, table);
    if (lua_istable(L, -1)) { lua_pushnil(L); lua_setfield(L, -2, field); }
    lua_pop(L, 1);
}
static int execute(lua_State *L) {
    Environment *environment = lua_touserdata(L, 1);
    const Script *s = environment->script;
    luaL_openlibs(L);
    remove_field(L, "io", "popen");
    const char *os_fields[] = {"execute", "exit", "setlocale", "tmpname", NULL};
    for (size_t i = 0; os_fields[i]; ++i) remove_field(L, "os", os_fields[i]);
    remove_field(L, "string", "dump");
    const char *globals[] = {"package", "debug", "load", "loadfile", "dofile", "_G", NULL};
    for (size_t i = 0; globals[i]; ++i) { lua_pushnil(L); lua_setglobal(L, globals[i]); }
    lua_createtable(L, s->arg_count, 1);
    lua_pushstring(L, s->source);
    lua_rawseti(L, -2, 0);
    for (int i = 0; i < s->arg_count; ++i) { lua_pushstring(L, s->args[i]); lua_rawseti(L, -2, i + 1); }
    lua_setglobal(L, "arg");
    ws_loader_set_library(environment->loader, ws_lualib_loader_require,
                          ws_lualib_contains,
                          ws_lualib_source_lookup,
                          ws_lualib_is_caller,
                          (void *)(uintptr_t)WS_LUALIB_RUN);
    ws_loader_install(L, environment->loader);
    if (ws_loader_load_entry(L, environment->loader, s->entry) != LUA_OK) return lua_error(L);
    return 0;
}
/* The compiler owns this compact report schema. Pin execution by its validated
 * hexadecimal identity rather than resolving a concurrently replaceable current. */
static bool generation_path(const Script *s, const char *report, char path[PATH_MAX]) {
    const char *key = report ? strstr(report, "\"build_id\":\"") : NULL;
    if (!key) return error("RUN_OUTPUT: compiler report has no generation identity");
    const char *id = key + strlen("\"build_id\":\"");
    if (strlen(id) < 65) return error("RUN_OUTPUT: incomplete generation identity");
    for (size_t i = 0; i < 64; ++i) if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f')))
        return error("RUN_OUTPUT: invalid generation identity");
    if (id[64] != '"') return error("RUN_OUTPUT: invalid generation identity length");
    char relative[96], generation[PATH_MAX];
    snprintf(relative, sizeof relative, ".ws-generations/%.64s", id);
    if (!join(generation, s->output, relative) || !realpath(generation, path)) return error("RUN_OUTPUT: generation is unavailable");
    struct stat st;
    if (!inside(s->output, path) || lstat(generation, &st) || !S_ISDIR(st.st_mode)) return error("RUN_OUTPUT: invalid generation directory");
    return true;
}
static int foreground(pid_t group) {
    sigset_t blocked, previous;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGTTOU);
    if (sigprocmask(SIG_BLOCK, &blocked, &previous)) return -1;
    int status;
    do status = tcsetpgrp(STDIN_FILENO, group); while (status < 0 && errno == EINTR);
    int saved = errno;
    if (sigprocmask(SIG_SETMASK, &previous, NULL)) return -1;
    errno = saved;
    return status;
}
static int child(const Script *s, int start_gate) {
    (void)setpgid(0, 0);
    const int signals[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGPIPE};
    for (size_t i = 0; i < sizeof signals / sizeof signals[0]; ++i) signal(signals[i], SIG_DFL);
    if (start_gate >= 0) {
        char token;
        ssize_t count;
        do count = read(start_gate, &token, 1); while (count < 0 && errno == EINTR);
        close(start_gate);
        if (count < 0) { fputs("RUN_TTY: cannot wait for terminal handoff\n", stderr); return 2; }
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    char error_text[4096] = "", *report = NULL;
    size_t report_size = 0;
    const char *entry = s->entry;
    int result = ws_compiler_build_project_report(s->root, s->output, &entry, 1, "run", &report, &report_size, error_text, sizeof error_text);
    if (result) {
        fprintf(stderr, "RUN_COMPILE_FAILED: %s\n", *error_text ? error_text : "source checks failed");
        if (report) { fwrite(report, 1, report_size, stderr); fputc('\n', stderr); }
        free(report);
        return result == 1 ? 1 : 2;
    }
    char generation[PATH_MAX];
    bool pinned = generation_path(s, report, generation);
    free(report);
    if (!pinned) return 2;
    Environment environment = {.script = s, .limit = (size_t)s->memory * 1024 * 1024};
    environment.loader = ws_loader_create_script(generation, error_text, sizeof error_text);
    if (!environment.loader) { fprintf(stderr, "RUN_LOADER: %s\n", error_text); return 2; }
    lua_State *L = lua_newstate(allocate, &environment, 0);
    if (!L) { ws_loader_destroy(environment.loader); fputs("RUN_MEMORY_LIMIT\n", stderr); return CHILD_MEMORY_EXIT; }
    lua_pushcfunction(L, execute);
    lua_pushlightuserdata(L, &environment);
    int status = lua_pcall(L, 1, 0, 0);
    if (status != LUA_OK) {
        const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string script error";
        fprintf(stderr, "%s\n", message);
    }
    lua_close(L);
    ws_loader_destroy(environment.loader);
    return status == LUA_OK ? 0 : status == LUA_ERRMEM ? CHILD_MEMORY_EXIT : 1;
}
int ws_script_main(int argc, char **argv) {
    Script s = {0};
    if (!options(&s, argc, argv)) return 2;
    if (s.help) { usage(); return 0; }
    const int signals[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT};
    struct sigaction action = {0}, previous[sizeof signals / sizeof signals[0]];
    action.sa_handler = interrupt;
    sigemptyset(&action.sa_mask);
    interrupted = 0;
    size_t installed = 0;
    for (; installed < sizeof signals / sizeof signals[0]; ++installed) {
        if (sigaction(signals[installed], &action, &previous[installed])) {
            while (installed) { --installed; sigaction(signals[installed], &previous[installed], NULL); }
            error("RUN_SIGNAL: cannot install signal forwarding");
            return 2;
        }
    }
    fflush(NULL);
    pid_t original_foreground = isatty(STDIN_FILENO) ? tcgetpgrp(STDIN_FILENO) : -1;
    bool terminal = original_foreground >= 0 && original_foreground == getpgrp();
    int gate[2] = {-1, -1};
    if (terminal && pipe(gate)) {
        for (size_t i = 0; i < installed; ++i) sigaction(signals[i], &previous[i], NULL);
        error("RUN_TTY: cannot prepare terminal handoff");
        return 2;
    }
    uint64_t start = now_ms();
    pid_t pid = fork();
    if (!pid) {
        if (gate[1] >= 0) close(gate[1]);
        int result = child(&s, gate[0]);
        fflush(NULL);
        _exit(result);
    }
    if (gate[0] >= 0) close(gate[0]);
    int result = 2, status = 0;
    bool stopped = false, timeout = false, reaped = false, handed_off = false, terminal_failure = false;
    uint64_t stop_at = 0;
    if (pid < 0) error("RUN_FORK: cannot start script");
    else {
        (void)setpgid(pid, pid);
        if (terminal) {
            if (foreground(pid)) {
                terminal_failure = true;
                error("RUN_TTY: cannot transfer terminal foreground");
                (void)kill(-pid, SIGKILL);
            }
            handed_off = tcgetpgrp(STDIN_FILENO) == pid;
            if (!terminal_failure) (void)kill(-pid, SIGCONT);
        }
        /* EOF opens the gate only after the process group owns its terminal.
         * This also avoids an early read stopping the child with SIGTTIN. */
        if (gate[1] >= 0) { close(gate[1]); gate[1] = -1; }
        for (;;) {
            pid_t waited = waitpid(pid, &status, WNOHANG);
            if (waited == pid) { reaped = true; break; }
            if (waited < 0 && errno != EINTR) { error("RUN_WAIT: script status unavailable"); break; }
            uint64_t now = now_ms();
            if (!stopped && (interrupted || now - start >= s.timeout)) {
                stopped = true;
                timeout = !interrupted;
                stop_at = now;
                (void)kill(-pid, interrupted ? interrupted : SIGTERM);
            }
            if (stopped && now - stop_at >= 1000) (void)kill(-pid, SIGKILL);
            (void)poll(NULL, 0, 10);
        }
        if (!reaped) {
            (void)kill(-pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        } else if (terminal_failure) result = 2;
        else if (stopped) {
            if (timeout) fprintf(stderr, "RUN_TIMEOUT: exceeded %u ms\n", s.timeout);
            result = timeout ? 2 : 128 + interrupted;
        } else if (WIFSIGNALED(status)) {
            int number = WTERMSIG(status);
            fprintf(stderr, "RUN_SIGNAL: script terminated by signal %d\n", number);
            result = number == SIGINT || number == SIGTERM || number == SIGHUP || number == SIGQUIT ? 128 + number : 2;
        } else if (WIFEXITED(status)) {
            result = WEXITSTATUS(status);
            if (result == CHILD_MEMORY_EXIT) { fputs("RUN_MEMORY_LIMIT\n", stderr); result = 2; }
        }
    }
    if (gate[1] >= 0) close(gate[1]);
    if (handed_off && tcgetpgrp(STDIN_FILENO) == pid && foreground(original_foreground)) {
        error("RUN_TTY: cannot restore terminal foreground");
        result = 2;
    }
    for (size_t i = 0; i < installed; ++i) sigaction(signals[i], &previous[i], NULL);
    return result;
}
