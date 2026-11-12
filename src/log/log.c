#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "log.h"
#include "lauxlib.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdbool.h>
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

#define LOG_NAME_MAX 127
#define LOG_FORMAT_MAX 8192
#define LOG_RECORD_MAX 65535 /* plus the physical newline: hard 64 KiB total */
#define LOG_DEPTH_MAX 16
#define LOG_CONFIG_MAX 1024

static const char default_format[] =
    "{sys.time} [{sys.level}] [{sys.name}] module={sys.moduleid} "
    "thread={sys.thread} co={sys.coroutine} {sys.file}:{sys.line} {fields}";
static const char *const levels[] = {"debug", "info", "warn", "error"};
static const char coroutine_ids_key;

typedef enum { OUT_CONSOLE, OUT_FILE } OutputKind;
typedef enum { PERIOD_NONE, PERIOD_HOUR, PERIOD_DAY } Period;

typedef struct RenderLimits {
    size_t max_depth;
    size_t max_table_items;
    size_t max_string_bytes;
    size_t max_nodes;
    size_t max_record_bytes;
} RenderLimits;

static const RenderLimits default_limits = {3, 64, 1024, 256, 16384};

typedef struct OutputFile {
    FILE *file;
    size_t bytes;
    int64_t bucket;
    unsigned refs;
} OutputFile;

typedef struct Output {
    OutputKind kind;
    bool stdout_stream;
    char filename[PATH_MAX];
    size_t max_bytes;
    Period period;
    unsigned max_files;
    unsigned max_age_days;
    uint64_t next_cleanup_ms;
    OutputFile *stream;
} Output;

static uint64_t monotonic_ms(void);

enum { C_ENABLED=1, C_LEVEL=2, C_FORMAT=4, C_OUTPUT=8,
       C_CONSOLE_ENABLED=16, C_CONSOLE_STREAM=32 };
enum { N_ENABLED=1, N_LEVEL=2, N_OUTPUT=4, N_RATE=8 };

typedef struct RateConfig {
    bool enabled;
    unsigned rate, burst, summary_interval_ms, max_sites;
} RateConfig;

typedef struct NameConfig {
    char name[LOG_NAME_MAX + 1];
    unsigned mask, clear;
    bool enabled, rate_limit;
    int level;
    bool has_output;
    Output output;
    struct NameConfig *next;
} NameConfig;

typedef struct LogConfig {
    unsigned refs, mask, clear, limit_mask, limit_clear, rate_mask;
    bool enabled;
    int level;
    char format[LOG_FORMAT_MAX + 1];
    RenderLimits limits;
    RateConfig rate;
    Output output;
    bool console_enabled, console_stdout;
    NameConfig *names;
    size_t name_count;
} LogConfig;

#define LOG_SITE_SLOTS 8192
#define LOG_MUTE_MAX 256
#define LOG_MUTE_MODULE_MAX 511

typedef struct RateSite {
    struct RateSite *next, *all_next;
    char name[LOG_NAME_MAX + 1];
    char *file;
    int line, level;
    double tokens;
    uint64_t updated, pending, first, deadline;
    uint64_t primary_summary_sent, console_summary_sent;
    bool overflow, retired;
} RateSite;

typedef struct MuteRule {
    struct MuteRule *next;
    uint64_t id, deadline;
    unsigned mask;
    char name[LOG_NAME_MAX + 1], module[LOG_MUTE_MODULE_MAX + 1], file[PATH_MAX];
    int line, level;
} MuteRule;

struct WsLogger {
    pthread_mutex_t mutex;
    LogConfig *active, *baseline, *overrides;
    uint64_t version, next_mute;
    RateSite *sites[LOG_SITE_SLOTS], *all_sites;
    RateSite overflow[4];
    size_t site_count, mute_count;
    MuteRule *mutes;
    uint64_t emitted, filtered, suppressed, summaries, io_errors, overflow_count;
};

typedef struct Binding {
    WsLogger *logger;
    WsLogGuard guard;
    WsLogContextFn context_fn;
    void *context;
} Binding;

typedef struct Buffer {
    char data[LOG_RECORD_MAX + 1];
    size_t length;
    size_t limit;
    bool truncated;
} Buffer;

typedef struct Renderer {
    lua_State *L;
    Buffer *buffer;
    const void *ancestors[LOG_DEPTH_MAX];
    size_t nodes;
    const RenderLimits *limits;
    bool exhausted;
} Renderer;

typedef struct PipeSignalScope {
    sigset_t previous;
    sigset_t blocked;
    bool consume_new;
} PipeSignalScope;

static void io_error(char *error, size_t capacity, const char *operation) {
    int saved = errno;
    snprintf(error, capacity, "LOG_IO: %s: %s", operation, strerror(saved));
}

/* A console can be redirected to a pipe. Suppress only the signal generated
 * by this call: changing SIGPIPE's process-wide disposition would also change
 * the embedding host's behavior. Prior pending/caller-blocked signals belong
 * to the caller and must remain pending. No Lua operation runs in this scope.
 */
static bool pipe_signal_begin(PipeSignalScope *scope, char *error, size_t capacity) {
    sigemptyset(&scope->blocked);
    sigaddset(&scope->blocked, SIGPIPE);
    int code = pthread_sigmask(SIG_BLOCK, &scope->blocked, &scope->previous);
    if (code) { errno = code; io_error(error, capacity, "block console SIGPIPE"); return false; }
    sigset_t pending;
    if (sigpending(&pending)) {
        int saved = errno;
        (void)pthread_sigmask(SIG_SETMASK, &scope->previous, NULL);
        errno = saved;
        io_error(error, capacity, "inspect console SIGPIPE");
        return false;
    }
    scope->consume_new = !sigismember(&scope->previous, SIGPIPE) && !sigismember(&pending, SIGPIPE);
    return true;
}

static bool pipe_signal_end(PipeSignalScope *scope, bool broken_pipe,
                             char *error, size_t capacity) {
    int failure = 0;
    if (broken_pipe && scope->consume_new) {
        sigset_t pending;
        if (sigpending(&pending)) failure = errno;
        else if (sigismember(&pending, SIGPIPE)) {
            /* EPIPE raises SIGPIPE for the writing thread, so once observed
             * pending it cannot be stolen by another thread. SIG_IGN may
             * discard it entirely; never call sigwait without this check. */
            int signal_number;
            int code;
            do { code = sigwait(&scope->blocked, &signal_number); } while (code == EINTR);
            if (code) failure = code;
        }
    }
    int code = pthread_sigmask(SIG_SETMASK, &scope->previous, NULL);
    if (!failure && code) failure = code;
    if (failure) {
        errno = failure;
        io_error(error, capacity, "restore console SIGPIPE scope");
        return false;
    }
    return true;
}

static size_t utf8_prefix(const char *text, size_t length) {
    if (!length) return 0;
    size_t start = length;
    while (start && ((unsigned char)text[start - 1] & 0xc0) == 0x80) --start;
    if (start == length) {
        if ((unsigned char)text[length - 1] >= 0xc0) return length - 1;
        return length;
    }
    if (!start) return 0;
    unsigned char lead = (unsigned char)text[start - 1];
    size_t expected = lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
    return length - (start - 1) == expected ? length : start - 1;
}

static void append_bytes(Buffer *buffer, const char *text, size_t length) {
    if (buffer->truncated) return;
    if (length > buffer->limit - buffer->length) {
        static const char marker[] = "<truncated>";
        size_t limit = buffer->limit - (sizeof marker - 1);
        if (buffer->length > limit) buffer->length = utf8_prefix(buffer->data, limit);
        else {
            size_t available = limit - buffer->length;
            if (available > length) available = length;
            memcpy(buffer->data + buffer->length, text, available);
            buffer->length += available;
            buffer->length = utf8_prefix(buffer->data, buffer->length);
        }
        memcpy(buffer->data + buffer->length, marker, sizeof marker - 1);
        buffer->length += sizeof marker - 1;
        buffer->truncated = true;
        return;
    }
    memcpy(buffer->data + buffer->length, text, length);
    buffer->length += length;
}

static void append_text(Buffer *buffer, const char *text) {
    append_bytes(buffer, text, strlen(text));
}

static size_t utf8_width(const char *text, size_t length) {
    unsigned char ch = (unsigned char)text[0];
    size_t width = ch >= 0xf0 && ch <= 0xf4 ? 4 :
                   ch >= 0xe0 && ch <= 0xef ? 3 :
                   ch >= 0xc2 && ch <= 0xdf ? 2 : 1;
    if (width == 1 || width > length) return 1;
    for (size_t i = 1; i < width; ++i)
        if (((unsigned char)text[i] & 0xc0) != 0x80) return 1;
    unsigned char second = (unsigned char)text[1];
    if ((ch == 0xe0 && second < 0xa0) || (ch == 0xed && second >= 0xa0) ||
        (ch == 0xf0 && second < 0x90) || (ch == 0xf4 && second >= 0x90)) return 1;
    return width;
}

static void append_escaped(Buffer *buffer, const char *text, size_t length, bool quote) {
    static const char hex[] = "0123456789abcdef";
    if (quote) append_text(buffer, "\"");
    for (size_t i = 0; i < length && !buffer->truncated; ++i) {
        unsigned char ch = (unsigned char)text[i];
        size_t utf8_length = utf8_width(text + i, length - i);
        if (utf8_length > 1) {
            append_bytes(buffer, text + i, utf8_length);
            i += utf8_length - 1;
        } else if (ch < 32 || ch == 127 || ch >= 128) {
            char escape[4] = {'\\', 'x', hex[ch >> 4], hex[ch & 15]};
            append_bytes(buffer, escape, sizeof escape);
        } else if (ch == '\\' || (quote && ch == '"')) {
            char escape[2] = {'\\', (char)ch};
            append_bytes(buffer, escape, sizeof escape);
        } else append_bytes(buffer, text + i, 1);
    }
    if (quote) append_text(buffer, "\"");
}

static void append_limited_string(Buffer *buffer, const char *text, size_t length,
                                   bool quote, size_t maximum) {
    bool limited = length > maximum;
    size_t prefix = limited ? maximum : length;
    if (limited && ((unsigned char)text[prefix] & 0xc0) == 0x80) {
        size_t start = prefix;
        while (start && prefix - start < 3 && ((unsigned char)text[start] & 0xc0) == 0x80) --start;
        size_t width = utf8_width(text + start, length - start);
        if (width > 1 && start + width > prefix) prefix = start;
    }
    append_escaped(buffer, text, prefix, quote);
    if (limited) append_text(buffer, "<string-limit>");
}

static void node_limit(Renderer *renderer) {
    if (!renderer->exhausted) append_text(renderer->buffer, "<node-limit>");
    renderer->exhausted = true;
}

static void append_u64(Buffer *buffer, uint64_t value) {
    char text[32];
    snprintf(text, sizeof text, "%" PRIu64, value);
    append_text(buffer, text);
}

static void render_value(Renderer *renderer, int index, unsigned depth) {
    lua_State *L = renderer->L;
    Buffer *buffer = renderer->buffer;
    if (buffer->truncated) return;
    if (renderer->nodes >= renderer->limits->max_nodes) { node_limit(renderer); return; }
    ++renderer->nodes;
    index = lua_absindex(L, index);
    char text[96];
    switch (lua_type(L, index)) {
    case LUA_TNONE: case LUA_TNIL: append_text(buffer, "nil"); break;
    case LUA_TBOOLEAN: append_text(buffer, lua_toboolean(L, index) ? "true" : "false"); break;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index))
            snprintf(text, sizeof text, "%" LUA_INTEGER_FRMLEN "d", lua_tointeger(L, index));
        else {
            lua_Number n = lua_tonumber(L, index);
            if (isnan(n)) snprintf(text, sizeof text, "nan");
            else if (isinf(n)) snprintf(text, sizeof text, "%sinf", n < 0 ? "-" : "");
            else snprintf(text, sizeof text, "%.17g", (double)n);
        }
        append_text(buffer, text);
        break;
    case LUA_TSTRING: {
        size_t length;
        const char *string = lua_tolstring(L, index, &length);
        append_limited_string(buffer, string, length, true, renderer->limits->max_string_bytes);
        break;
    }
    case LUA_TTABLE: {
        const void *identity = lua_topointer(L, index);
        for (unsigned i = 0; i < depth; ++i) {
            if (renderer->ancestors[i] == identity) {
                append_text(buffer, "<cycle>");
                return;
            }
        }
        if (depth >= renderer->limits->max_depth) { append_text(buffer, "<depth-limit>"); return; }
        if (!lua_checkstack(L, 4)) { append_text(buffer, "<stack-limit>"); return; }
        renderer->ancestors[depth] = identity;
        append_text(buffer, "{");
        bool first = true;
        size_t items = 0;
        lua_pushnil(L);
        for (;;) {
            if (renderer->nodes >= renderer->limits->max_nodes) {
                if (!first) append_text(buffer, ",");
                node_limit(renderer);
                lua_pop(L, 1);
                break;
            }
            if (!lua_next(L, index)) break;
            if (items == renderer->limits->max_table_items) {
                if (!first) append_text(buffer, ",");
                append_text(buffer, "<item-limit>");
                lua_pop(L, 2);
                break;
            }
            ++items;
            if (!first) append_text(buffer, ",");
            first = false;
            append_text(buffer, "[");
            render_value(renderer, -2, depth + 1);
            append_text(buffer, "]=");
            render_value(renderer, -1, depth + 1);
            lua_pop(L, 1);
            if (buffer->truncated || renderer->exhausted) {
                lua_pop(L, 1);
                break;
            }
        }
        append_text(buffer, "}");
        break;
    }
    default:
        snprintf(text, sizeof text, "<%s>", lua_typename(L, lua_type(L, index)));
        append_text(buffer, text);
        break;
    }
}

static Binding *binding(lua_State *L) {
    Binding *api = lua_touserdata(L, lua_upvalueindex(1));
    if (!api || !api->logger) luaL_error(L, "LOG_ARGUMENT: logger unavailable");
    if (api->guard && !api->guard(api->context)) luaL_error(L, "PREPARE_EFFECT_FORBIDDEN");
    return api;
}

static const char *check_name(lua_State *L, int index) {
    if (lua_isnoneornil(L, index)) return "default";
    if (lua_type(L, index) != LUA_TSTRING) luaL_error(L, "LOG_ARGUMENT: name must be a string or nil");
    size_t length;
    const char *name = lua_tolstring(L, index, &length);
    if (length > LOG_NAME_MAX || memchr(name, 0, length))
        luaL_error(L, "LOG_ARGUMENT: name must contain at most 127 bytes and no NUL");
    return length ? name : "default";
}

static int check_level(lua_State *L, int index) {
    if (lua_type(L, index) != LUA_TSTRING) luaL_error(L, "LOG_ARGUMENT: invalid log level");
    size_t length;
    const char *level = lua_tolstring(L, index, &length);
    for (int i = 0; i < 4; ++i)
        if (strlen(levels[i]) == length && !memcmp(level, levels[i], length)) return i;
    return luaL_error(L, "LOG_ARGUMENT: level must be debug, info, warn, or error");
}

static NameConfig *find_name(LogConfig *config, const char *name) {
    for (NameConfig *entry = config->names; entry; entry = entry->next)
        if (!strcmp(entry->name, name)) return entry;
    return NULL;
}

static NameConfig *ensure_name(LogConfig *config, const char *name) {
    NameConfig *entry = find_name(config, name);
    if (entry) return entry;
    if (config->name_count == LOG_CONFIG_MAX) return NULL;
    entry = calloc(1, sizeof *entry);
    if (!entry) return NULL;
    memcpy(entry->name, name, strlen(name) + 1);
    entry->level = -1;
    entry->enabled = true;
    entry->rate_limit = true;
    entry->next = config->names;
    config->names = entry;
    ++config->name_count;
    return entry;
}

static bool switched_on(LogConfig *config, const char *name) {
    NameConfig *entry = find_name(config, name);
    return config->enabled && (!entry || !(entry->mask & N_ENABLED) || entry->enabled);
}

static bool enabled(LogConfig *config, const char *name, int level) {
    NameConfig *entry = find_name(config, name);
    return switched_on(config, name) && level >= config->level &&
           (!entry || !(entry->mask & N_LEVEL) || entry->level < 0 || level >= entry->level);
}

static Output *selected_output(LogConfig *config, const char *name) {
    NameConfig *entry = find_name(config, name);
    return entry && entry->has_output ? &entry->output : &config->output;
}

static int64_t period_bucket(time_t timestamp, Period period) {
    struct tm local;
    if (!localtime_r(&timestamp, &local)) return 0;
    int64_t day = ((int64_t)local.tm_year * 12 + local.tm_mon) * 32 + local.tm_mday;
    return period == PERIOD_HOUR ? day * 24 + local.tm_hour : day;
}

static bool create_parent_directories(const char *filename, char *error, size_t capacity) {
    char directory[PATH_MAX];
    memcpy(directory, filename, strlen(filename) + 1);
    char *last = strrchr(directory, '/');
    if (!last) { snprintf(error, capacity, "LOG_IO: nonabsolute log destination"); return false; }
    if (last == directory) return true;
    *last = 0;
    for (char *end = directory + 1; ; ++end) {
        if (*end && *end != '/') continue;
        char separator = *end;
        *end = 0;
        if (mkdir(directory, 0777) != 0 && errno != EEXIST) {
            io_error(error, capacity, "create log directory"); return false;
        }
        struct stat st;
        if (stat(directory, &st) != 0) { io_error(error, capacity, "check log directory"); return false; }
        if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; io_error(error, capacity, "check log directory"); return false; }
        *end = separator;
        if (!separator) break;
    }
    return true;
}

static bool open_file(Output *output, char *error, size_t capacity) {
    if (!create_parent_directories(output->filename, error, capacity)) return false;
    int flags = O_WRONLY | O_APPEND | O_CREAT | O_NONBLOCK;
#ifdef O_CLOEXEC
    flags |= O_CLOEXEC;
#endif
    int fd = open(output->filename, flags, 0666);
    if (fd < 0) { io_error(error, capacity, "open log file"); return false; }
    struct stat st;
    if (fstat(fd, &st) != 0) {
        io_error(error, capacity, "stat log file");
        close(fd);
        return false;
    }
    if (!S_ISREG(st.st_mode) || st.st_size < 0 || (uintmax_t)st.st_size > SIZE_MAX) {
        snprintf(error, capacity, "LOG_IO: log destination must be a regular file with representable size");
        close(fd);
        return false;
    }
    if (!output->stream) {
        output->stream = calloc(1, sizeof *output->stream);
        if (!output->stream) { close(fd); snprintf(error, capacity, "OUT_OF_MEMORY: log stream"); return false; }
        output->stream->refs = 1;
    }
    output->stream->file = fdopen(fd, "ab");
    if (!output->stream->file) { io_error(error, capacity, "create log stream"); close(fd); return false; }
    /* Each record is flushed synchronously. An unbuffered owned stream also
     * prevents a partial write from being silently replayed by a later flush. */
    if (setvbuf(output->stream->file, NULL, _IONBF, 0)) {
        snprintf(error, capacity, "LOG_IO: cannot configure log stream buffering");
        fclose(output->stream->file); output->stream->file = NULL;
        return false;
    }
    output->stream->bytes = (size_t)st.st_size;
    output->stream->bucket = period_bucket(output->stream->bytes ? st.st_mtime : time(NULL), output->period);
    return true;
}

static void close_output(Output *output) {
    if (output->stream && !--output->stream->refs) {
        if (output->stream->file) fclose(output->stream->file);
        free(output->stream);
    }
    output->stream = NULL;
}

static bool archive_path(const Output *output, unsigned index, char *path, size_t capacity) {
    int length = snprintf(path, capacity, "%s.%u", output->filename, index);
    return length >= 0 && (size_t)length < capacity;
}

/* Numeric archive suffixes are reserved for this output. Remove obsolete
 * archives too when max_files is lowered or a previous process used more. */
static bool prune_archives(const Output *output, time_t now, char *error, size_t capacity) {
    char directory[PATH_MAX];
    memcpy(directory, output->filename, strlen(output->filename) + 1);
    char *slash = strrchr(directory, '/');
    if (!slash) { snprintf(error, capacity, "LOG_IO: internal nonabsolute filename"); return false; }
    const char *basename = strrchr(output->filename, '/') + 1;
    if (slash == directory) slash[1] = 0; else *slash = 0;
    DIR *dir = opendir(directory);
    if (!dir) { io_error(error, capacity, "scan log archives"); return false; }
    size_t base_length = strlen(basename);
    bool ok = true;
    struct dirent *entry;
    errno = 0;
    while ((entry = readdir(dir))) {
        const char *name = entry->d_name;
        if (strncmp(name, basename, base_length) || name[base_length] != '.') continue;
        const char *suffix = name + base_length + 1;
        if (!*suffix) continue;
        bool digits = true;
        uint64_t number = 0;
        for (const char *p = suffix; *p; ++p) {
            if (*p < '0' || *p > '9') { digits = false; break; }
            if (number <= UINT_MAX) number = number * 10 + (unsigned)(*p - '0');
        }
        if (!digits || !number) continue;
        char path[PATH_MAX];
        int length = snprintf(path, sizeof path, "%s%s%s", directory,
                              !strcmp(directory, "/") ? "" : "/", name);
        if (length < 0 || (size_t)length >= sizeof path) {
            snprintf(error, capacity, "LOG_IO: archive filename too long"); ok = false; break;
        }
        bool expired = false;
        if (output->max_age_days) {
            struct stat st;
            if (lstat(path, &st) != 0) {
                if (errno == ENOENT) { errno = 0; continue; }
                io_error(error, capacity, "stat log archive"); ok = false; break;
            }
            expired = S_ISREG(st.st_mode) &&
                difftime(now, st.st_mtime) >= (double)output->max_age_days * 86400.0;
        }
        if (number <= output->max_files && !expired) { errno = 0; continue; }
        if (unlink(path) != 0) {
            io_error(error, capacity, "remove expired log archive"); ok = false; break;
        }
        errno = 0;
    }
    if (ok && errno) { io_error(error, capacity, "read log archive directory"); ok = false; }
    if (closedir(dir) && ok) { io_error(error, capacity, "close log archive directory"); ok = false; }
    return ok;
}

static bool rotate_file(Output *output, time_t now, char *error, size_t capacity) {
    if (fflush(output->stream->file)) { io_error(error, capacity, "flush before rotation"); return false; }
    if (!prune_archives(output, now, error, capacity)) return false;
    char from[PATH_MAX], to[PATH_MAX];
    for (unsigned i = output->max_files; i > 1; --i) {
        if (!archive_path(output, i - 1, from, sizeof from) || !archive_path(output, i, to, sizeof to)) {
            snprintf(error, capacity, "LOG_IO: archive filename too long"); return false;
        }
        if (rename(from, to) != 0 && errno != ENOENT) {
            io_error(error, capacity, "rename log archive"); return false;
        }
    }
    bool changed;
    if (output->max_files) {
        if (!archive_path(output, 1, to, sizeof to)) {
            snprintf(error, capacity, "LOG_IO: archive filename too long"); return false;
        }
        changed = rename(output->filename, to) == 0;
    } else changed = unlink(output->filename) == 0;
    if (!changed) { io_error(error, capacity, "rotate active log file"); return false; }
    FILE *old = output->stream->file;
    output->stream->file = NULL;
    if (fclose(old) != 0) { io_error(error, capacity, "close rotated log file"); return false; }
    if (!open_file(output, error, capacity)) return false;
    output->stream->bucket = period_bucket(now, output->period);
    if (output->max_age_days && !prune_archives(output, now, error, capacity)) return false;
    return true;
}

static bool write_output(Output *output, const char *record, size_t length,
                         char *error, size_t capacity) {
    if (output->kind == OUT_CONSOLE) {
        /* Do not put logger bytes in the host's buffered stdout/stderr FILE.
         * A failed fflush may retain bytes and retry them at process exit,
         * after our scoped SIGPIPE protection has ended. Direct writes leave
         * no logger-owned stdio buffer to replay and do not reconfigure or
         * discard unrelated host output. */
        FILE *stream = output->stdout_stream ? stdout : stderr;
        int fd = fileno(stream);
        if (fd < 0) { io_error(error, capacity, "access console descriptor"); return false; }
        PipeSignalScope signal_scope;
        if (!pipe_signal_begin(&signal_scope, error, capacity)) return false;
        size_t offset = 0;
        int saved = 0;
        while (offset < length) {
            ssize_t written = write(fd, record + offset, length - offset);
            if (written > 0) offset += (size_t)written;
            else if (written < 0 && errno == EINTR) continue;
            else { saved = written < 0 ? errno : EIO; break; }
        }
        if (!pipe_signal_end(&signal_scope, saved == EPIPE, error, capacity)) return false;
        if (saved) {
            errno = saved;
            io_error(error, capacity, "write console log record");
            return false;
        }
        return true;
    }
    if (output->kind == OUT_FILE) {
        if ((!output->stream || !output->stream->file) && !open_file(output, error, capacity)) return false;
        time_t now = time(NULL);
        uint64_t clock = monotonic_ms();
        if (output->max_age_days && clock >= output->next_cleanup_ms) {
            /* No housekeeping thread/timer: cleanup only accompanies actual
             * file writes and never extends Runtime lifetime. */
            output->next_cleanup_ms = clock + 60000u;
            if (!prune_archives(output, now, error, capacity)) return false;
        }
        bool time_roll = output->period != PERIOD_NONE && output->stream->bytes &&
                         output->stream->bucket != period_bucket(now, output->period);
        bool size_roll = output->max_bytes && output->stream->bytes &&
                         (output->stream->bytes >= output->max_bytes || length > output->max_bytes - output->stream->bytes);
        if ((time_roll || size_roll) && !rotate_file(output, now, error, capacity)) return false;
    }
    FILE *file = output->stream->file;
    errno = 0;
    size_t written = fwrite(record, 1, length, file);
    int write_errno = errno;
    output->stream->bytes += written;
    int flushed = fflush(file);
    int flush_errno = errno;
    if (written != length || flushed) {
        if (written != length) errno = write_errno ? write_errno : EIO;
        else errno = flush_errno ? flush_errno : EIO;
        io_error(error, capacity, "write log record");
        clearerr(file);
        return false;
    }
    return true;
}

static bool console_mirror_needed(const LogConfig *config, const Output *primary) {
    return config->console_enabled &&
        (primary->kind != OUT_CONSOLE || primary->stdout_stream != config->console_stdout);
}

/* Render once, attempt each distinct destination once. A failed sink cannot
 * prevent delivery to the other sink, and successful bytes are never replayed. */
static bool write_record(LogConfig *config, const char *name, const char *record,
                         size_t length, char *error, size_t capacity) {
    Output *primary = selected_output(config, name);
    bool first = write_output(primary, record, length, error, capacity);
    if (!console_mirror_needed(config, primary)) return first;
    Output console = {.kind=OUT_CONSOLE, .stdout_stream=config->console_stdout};
    char other[512];
    bool second = write_output(&console, record, length, other, sizeof other);
    if (!second) {
        if (first) snprintf(error, capacity, "%.350s; primary output already written", other);
        else {
            size_t used = strlen(error);
            if (used < capacity) snprintf(error + used, capacity - used, "; console output also failed");
        }
    }
    return first && second;
}

static bool valid_token(const char *token, size_t length) {
    static const char *const tokens[] = {"fields", "sys.time", "sys.level", "sys.name",
        "sys.moduleid", "sys.thread", "sys.coroutine", "sys.file", "sys.line", "sys.pid", "sys.incarnation"};
    for (size_t i = 0; i < sizeof tokens / sizeof tokens[0]; ++i)
        if (strlen(tokens[i]) == length && !memcmp(token, tokens[i], length)) return true;
    if (length <= 7 || memcmp(token, "global.", 7)) return false;
    bool component = false;
    for (size_t i = 7; i < length; ++i) {
        unsigned char ch = (unsigned char)token[i];
        if (ch == '.') {
            if (!component) return false;
            component = false;
        } else {
            if (ch < 33 || ch == '{' || ch == '}' || ch == 127) return false;
            component = true;
        }
    }
    return component;
}

static bool valid_format(const char *format, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if ((format[i] == '{' || format[i] == '}') && i + 1 < length && format[i + 1] == format[i]) {
            ++i; continue;
        }
        if (format[i] == '}') return false;
        if (format[i] != '{') continue;
        size_t start = ++i;
        while (i < length && format[i] != '}') ++i;
        if (i == length || !valid_token(format + start, i - start)) return false;
    }
    return true;
}

static bool format_has_fields(const char *format) {
    for (size_t i = 0; format[i]; ++i) {
        if ((format[i] == '{' || format[i] == '}') && format[i + 1] == format[i]) {
            ++i;
            continue;
        }
        if (format[i] != '{') continue;
        size_t start = ++i;
        while (format[i] != '}') ++i;
        if (i - start == sizeof "fields" - 1 && !memcmp(format + start, "fields", sizeof "fields" - 1))
            return true;
    }
    return false;
}

static void append_global(Renderer *renderer, const char *path, size_t length) {
    if (renderer->nodes >= renderer->limits->max_nodes) {
        append_text(renderer->buffer, "<node-limit>");
        renderer->exhausted = true;
        return;
    }
    lua_State *L = renderer->L;
    lua_pushglobaltable(L);
    size_t start = 0;
    for (size_t i = 0; i <= length; ++i) {
        if (i != length && path[i] != '.') continue;
        if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_pushnil(L); break; }
        lua_pushlstring(L, path + start, i - start);
        lua_rawget(L, -2);
        lua_remove(L, -2);
        start = i + 1;
    }
    render_value(renderer, -1, 0);
    lua_pop(L, 1);
}

static uint64_t thread_identity(void) {
#if defined(__APPLE__)
    uint64_t thread = 0;
    if (pthread_threadid_np(NULL, &thread) == 0) return thread;
#endif
#if defined(__linux__) && defined(SYS_gettid)
    long native_id = syscall(SYS_gettid);
    if (native_id > 0) return (uint64_t)native_id;
#endif
    /* pthread_t need not be an integer. Copy its representation rather than
     * casting a pointer or relying on implementation-defined printf formats. */
    pthread_t self = pthread_self();
    const unsigned char *bytes = (const unsigned char *)&self;
    uint64_t result = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < sizeof self; ++i) result = (result ^ bytes[i]) * UINT64_C(1099511628211);
    return result;
}

static void coroutine_identity(lua_State *L, const WsLogContext *context, char *text, size_t capacity) {
    if (context->task_id) {
        snprintf(text, capacity, "task:%" PRIu64, context->task_id);
        return;
    }
    bool main = lua_pushthread(L);
    lua_pop(L, 1);
    if (main) { snprintf(text, capacity, "main"); return; }
    lua_rawgetp(L, LUA_REGISTRYINDEX, &coroutine_ids_key);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_newtable(L);
        lua_pushliteral(L, "k"); lua_setfield(L, -2, "__mode");
        lua_setmetatable(L, -2);
        lua_pushinteger(L, 0); lua_rawseti(L, -2, 0);
        lua_pushvalue(L, -1); lua_rawsetp(L, LUA_REGISTRYINDEX, &coroutine_ids_key);
    }
    lua_pushthread(L); lua_rawget(L, -2);
    lua_Integer id = lua_tointeger(L, -1);
    lua_pop(L, 1);
    if (!id) {
        lua_rawgeti(L, -1, 0);
        id = lua_tointeger(L, -1);
        lua_pop(L, 1);
        if (id == LUA_MAXINTEGER) id = 0;
        ++id;
        lua_pushinteger(L, id); lua_rawseti(L, -2, 0);
        lua_pushthread(L); lua_pushinteger(L, id); lua_rawset(L, -3);
    }
    lua_pop(L, 1);
    snprintf(text, capacity, "lua:%" LUA_INTEGER_FRMLEN "d", id);
}

static void render_format(Renderer *renderer, Buffer *buffer, const char *format,
                          const char *name, int level, const WsLogContext *context,
                          const char *coroutine, const Buffer *fields) {
    renderer->buffer = buffer;
    for (size_t i = 0; format[i] && !buffer->truncated; ++i) {
        if ((format[i] == '{' || format[i] == '}') && format[i + 1] == format[i]) {
            append_bytes(buffer, format + i, 1); ++i; continue;
        }
        if (format[i] != '{') {
            size_t start = i;
            while (format[i + 1] && format[i + 1] != '{' && format[i + 1] != '}') ++i;
            append_escaped(buffer, format + start, i - start + 1, false);
            continue;
        }
        size_t start = ++i;
        while (format[i] != '}') ++i;
        size_t length = i - start;
        const char *token = format + start;
#define TOKEN(value) (length == sizeof(value) - 1 && !memcmp(token, value, sizeof(value) - 1))
        if (TOKEN("fields")) append_bytes(buffer, fields->data, fields->length);
        else if (TOKEN("sys.level")) append_text(buffer, levels[level]);
        else if (TOKEN("sys.name")) append_escaped(buffer, name, strlen(name), false);
        else if (TOKEN("sys.moduleid")) append_escaped(buffer, context->moduleid, strlen(context->moduleid), false);
        else if (TOKEN("sys.file")) append_escaped(buffer, context->file, strlen(context->file), false);
        else if (TOKEN("sys.line")) append_u64(buffer, context->line > 0 ? (uint64_t)context->line : 0);
        else if (TOKEN("sys.incarnation")) append_u64(buffer, context->incarnation);
        else if (TOKEN("sys.pid")) append_u64(buffer, (uint64_t)getpid());
        else if (TOKEN("sys.thread")) append_u64(buffer, thread_identity());
        else if (TOKEN("sys.coroutine")) append_text(buffer, coroutine);
        else if (TOKEN("sys.time")) {
            struct timespec now;
            struct tm local;
            char time_text[80], zone[16];
            if (clock_gettime(CLOCK_REALTIME, &now) == 0 && localtime_r(&now.tv_sec, &local)) {
                strftime(time_text, sizeof time_text, "%Y-%m-%dT%H:%M:%S", &local);
                strftime(zone, sizeof zone, "%z", &local);
                append_text(buffer, time_text);
                snprintf(time_text, sizeof time_text, ".%03ld%s", now.tv_nsec / 1000000, zone);
                append_text(buffer, time_text);
            } else append_text(buffer, "<time-unavailable>");
        } else if (length > 7 && !memcmp(token, "global.", 7))
            append_global(renderer, token + 7, length - 7);
#undef TOKEN
    }
}

static void raw_field(lua_State *L, int table, const char *name) {
    lua_pushstring(L, name);
    lua_rawget(L, table);
}

typedef struct LimitSpec {
    const char *name;
    size_t minimum, maximum, offset;
} LimitSpec;

static const LimitSpec limit_specs[] = {
    {"max_depth", 0, LOG_DEPTH_MAX, offsetof(RenderLimits, max_depth)},
    {"max_table_items", 1, 1024, offsetof(RenderLimits, max_table_items)},
    {"max_string_bytes", 16, 65536, offsetof(RenderLimits, max_string_bytes)},
    {"max_nodes", 1, 4096, offsetof(RenderLimits, max_nodes)},
    {"max_record_bytes", 128, LOG_RECORD_MAX + 1, offsetof(RenderLimits, max_record_bytes)}
};

/* Resolve existing ancestors without creating anything during validation.
 * Missing suffix components are appended only after the real directory prefix
 * is known; directory creation happens later while preparing outputs. */
static bool canonical_directory(const char *directory, char resolved[PATH_MAX],
                                char *error, size_t capacity) {
    char ancestor[PATH_MAX];
    memcpy(ancestor, directory, strlen(directory) + 1);
    size_t prefix = strlen(directory);
    while (!realpath(ancestor, resolved)) {
        if (errno != ENOENT) { io_error(error, capacity, "resolve log parent"); return false; }
        struct stat link;
        if (!lstat(ancestor, &link) && S_ISLNK(link.st_mode)) {
            snprintf(error, capacity, "LOG_IO: dangling log-directory symlink"); return false;
        }
        char *slash = strrchr(ancestor, '/');
        if (!strcmp(ancestor, ".") || !strcmp(ancestor, "/")) {
            io_error(error, capacity, "resolve log parent"); return false;
        }
        if (!slash) { strcpy(ancestor, "."); prefix = 0; }
        else if (slash == ancestor) { ancestor[1] = 0; prefix = 1; }
        else { *slash = 0; prefix = (size_t)(slash - ancestor); }
    }
    struct stat st;
    if (stat(resolved, &st) != 0) { io_error(error, capacity, "stat log parent"); return false; }
    if (!S_ISDIR(st.st_mode)) { errno = ENOTDIR; io_error(error, capacity, "resolve log parent"); return false; }
    const char *suffix = directory + prefix;
    while (*suffix) {
        while (*suffix == '/') ++suffix;
        size_t length = strcspn(suffix, "/");
        if (!length) break;
        if ((length == 1 && *suffix == '.') || (length == 2 && !memcmp(suffix, "..", 2))) {
            snprintf(error, capacity, "LOG_ARGUMENT: missing log directory cannot contain . or .. components"); return false;
        }
        size_t used = strlen(resolved);
        bool separator = used > 1;
        if (used + separator + length >= PATH_MAX) {
            snprintf(error, capacity, "LOG_ARGUMENT: log directory too long"); return false;
        }
        if (separator) resolved[used++] = '/';
        memcpy(resolved + used, suffix, length); resolved[used + length] = 0;
        suffix += length;
    }
    return true;
}

static bool canonical_filename(const char *filename, char *result, size_t capacity,
                                char *error, size_t error_capacity) {
    if (strlen(filename) >= PATH_MAX - 8) {
        snprintf(error, error_capacity, "LOG_ARGUMENT: filename too long"); return false;
    }
    for (const unsigned char *p = (const unsigned char *)filename; *p; ++p) {
        if (*p < 32 || *p == 127) {
            snprintf(error, error_capacity, "LOG_ARGUMENT: filename cannot contain control characters"); return false;
        }
    }
    char resolved[PATH_MAX];
    if (realpath(filename, resolved)) {
        if (strlen(resolved) >= capacity - 8) {
            snprintf(error, error_capacity, "LOG_ARGUMENT: filename too long"); return false;
        }
        memcpy(result, resolved, strlen(resolved) + 1);
        return true;
    }
    if (errno != ENOENT) { io_error(error, error_capacity, "resolve log file"); return false; }
    struct stat original;
    if (!lstat(filename, &original) && S_ISLNK(original.st_mode)) {
        snprintf(error, error_capacity, "LOG_IO: dangling log-file symlink"); return false;
    }
    char copy[PATH_MAX];
    memcpy(copy, filename, strlen(filename) + 1);
    char *slash = strrchr(copy, '/');
    const char *base = filename;
    const char *directory = ".";
    if (slash) {
        base = filename + (slash - copy) + 1;
        if (slash == copy) directory = "/";
        else { *slash = 0; directory = copy; }
    }
    if (!*base || !strcmp(base, ".") || !strcmp(base, "..")) {
        snprintf(error, error_capacity, "LOG_ARGUMENT: filename needs a file basename"); return false;
    }
    if (!canonical_directory(directory, resolved, error, error_capacity)) return false;
    int length = snprintf(result, capacity, "%s%s%s", resolved, !strcmp(resolved, "/") ? "" : "/", base);
    if (length < 0 || (size_t)length >= capacity - 8) {
        snprintf(error, error_capacity, "LOG_ARGUMENT: filename too long"); return false;
    }
    return true;
}

static bool archive_overlap(const char *first, const char *second) {
    size_t length = strlen(first);
    if (strncmp(first, second, length)) return false;
    if (!second[length]) return true;
    if (second[length] != '.' || !second[length + 1]) return false;
    for (const char *p = second + length + 1; *p; ++p)
        if (*p < '0' || *p > '9') return false;
    return true;
}

static bool conflicts(LogConfig *config, const char *name, const Output *candidate) {
    (void)name;
    if (candidate->kind != OUT_FILE) return false;
    if (candidate != &config->output && config->output.kind == OUT_FILE &&
        (archive_overlap(config->output.filename, candidate->filename) ||
         archive_overlap(candidate->filename, config->output.filename))) return true;
    for (NameConfig *entry = config->names; entry; entry = entry->next) {
        if (!entry->has_output || &entry->output == candidate || entry->output.kind != OUT_FILE) continue;
        if (archive_overlap(entry->output.filename, candidate->filename) ||
            archive_overlap(candidate->filename, entry->output.filename)) return true;
    }
    return false;
}

static bool same_file(const Output *first, const Output *second) {
    if (first->kind != OUT_FILE || second->kind != OUT_FILE || !first->stream || !second->stream || !first->stream->file || !second->stream->file) return false;
    struct stat a, b;
    return !fstat(fileno(first->stream->file), &a) && !fstat(fileno(second->stream->file), &b) &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

static bool inode_conflicts(LogConfig *config, const char *name, const Output *candidate) {
    (void)name;
    if (candidate != &config->output && same_file(&config->output, candidate)) return true;
    for (NameConfig *entry = config->names; entry; entry = entry->next)
        if (entry->has_output && &entry->output != candidate && same_file(&entry->output, candidate)) return true;
    return false;
}

static bool flush_output(Output *output, char *error, size_t capacity) {
    /* Console log records use direct writes and have no pending logger
     * buffer. In particular do not flush unrelated host printf/Lua print. */
    if (output->kind == OUT_CONSOLE) return true;
    FILE *file = output->stream ? output->stream->file : NULL;
    if (!file) return true;
    errno = 0;
    int flushed = fflush(file);
    int saved = errno;
    if (flushed) {
        errno = saved ? saved : EIO;
        io_error(error, capacity, "flush log output"); clearerr(file); return false;
    }
    return true;
}

#include "log_controls.inc"
