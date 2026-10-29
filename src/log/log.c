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

typedef struct Output {
    OutputKind kind;
    FILE *file;
    bool stdout_stream;
    char filename[PATH_MAX];
    size_t bytes, max_bytes;
    Period period;
    int64_t bucket;
    unsigned max_files;
} Output;

typedef struct NameConfig {
    char name[LOG_NAME_MAX + 1];
    int level;
    bool has_output;
    Output output;
    struct NameConfig *next;
} NameConfig;

struct WsLogger {
    pthread_mutex_t mutex;
    int level;
    char format[LOG_FORMAT_MAX + 1];
    RenderLimits limits;
    Output output;
    NameConfig *names;
    size_t name_count;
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

static NameConfig *find_name(WsLogger *logger, const char *name) {
    for (NameConfig *entry = logger->names; entry; entry = entry->next)
        if (!strcmp(entry->name, name)) return entry;
    return NULL;
}

/* Caller holds mutex; failure reports after unlocking, never longjmp in lock. */
static NameConfig *ensure_name(WsLogger *logger, const char *name) {
    NameConfig *entry = find_name(logger, name);
    if (entry) return entry;
    if (logger->name_count == LOG_CONFIG_MAX) return NULL;
    entry = calloc(1, sizeof *entry);
    if (!entry) return NULL;
    memcpy(entry->name, name, strlen(name) + 1);
    entry->level = -1;
    entry->next = logger->names;
    logger->names = entry;
    ++logger->name_count;
    return entry;
}

static void forget_empty_name(WsLogger *logger, const char *name) {
    NameConfig **link = &logger->names;
    while (*link) {
        NameConfig *entry = *link;
        if (!strcmp(entry->name, name)) {
            if (entry->level < 0 && !entry->has_output) {
                *link = entry->next;
                free(entry);
                --logger->name_count;
            }
            return;
        }
        link = &entry->next;
    }
}

static bool enabled(WsLogger *logger, const char *name, int level) {
    NameConfig *entry = find_name(logger, name);
    return level >= logger->level && (!entry || entry->level < 0 || level >= entry->level);
}

static Output *selected_output(WsLogger *logger, const char *name) {
    NameConfig *entry = find_name(logger, name);
    return entry && entry->has_output ? &entry->output : &logger->output;
}

static int64_t period_bucket(time_t timestamp, Period period) {
    struct tm local;
    if (!localtime_r(&timestamp, &local)) return 0;
    int64_t day = ((int64_t)local.tm_year * 12 + local.tm_mon) * 32 + local.tm_mday;
    return period == PERIOD_HOUR ? day * 24 + local.tm_hour : day;
}

static bool open_file(Output *output, char *error, size_t capacity) {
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
    output->file = fdopen(fd, "ab");
    if (!output->file) { io_error(error, capacity, "create log stream"); close(fd); return false; }
    /* Each record is flushed synchronously. An unbuffered owned stream also
     * prevents a partial write from being silently replayed by a later flush. */
    if (setvbuf(output->file, NULL, _IONBF, 0)) {
        snprintf(error, capacity, "LOG_IO: cannot configure log stream buffering");
        fclose(output->file); output->file = NULL;
        return false;
    }
    output->bytes = (size_t)st.st_size;
    output->bucket = period_bucket(output->bytes ? st.st_mtime : time(NULL), output->period);
    return true;
}

static void close_output(Output *output) {
    if (output->kind == OUT_FILE && output->file) fclose(output->file);
    output->file = NULL;
}

static bool archive_path(const Output *output, unsigned index, char *path, size_t capacity) {
    int length = snprintf(path, capacity, "%s.%u", output->filename, index);
    return length >= 0 && (size_t)length < capacity;
}

/* Numeric archive suffixes are reserved for this output. Remove obsolete
 * archives too when max_files is lowered or a previous process used more. */
static bool prune_archives(const Output *output, char *error, size_t capacity) {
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
        if (!digits || !number || number <= output->max_files) continue;
        char path[PATH_MAX];
        int length = snprintf(path, sizeof path, "%s%s%s", directory,
                              !strcmp(directory, "/") ? "" : "/", name);
        if (length < 0 || (size_t)length >= sizeof path || unlink(path) != 0) {
            io_error(error, capacity, "remove expired log archive"); ok = false; break;
        }
        errno = 0;
    }
    if (ok && errno) { io_error(error, capacity, "read log archive directory"); ok = false; }
    if (closedir(dir) && ok) { io_error(error, capacity, "close log archive directory"); ok = false; }
    return ok;
}

static bool rotate_file(Output *output, time_t now, char *error, size_t capacity) {
    if (fflush(output->file)) { io_error(error, capacity, "flush before rotation"); return false; }
    if (!prune_archives(output, error, capacity)) return false;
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
    FILE *old = output->file;
    output->file = NULL;
    if (fclose(old) != 0) { io_error(error, capacity, "close rotated log file"); return false; }
    if (!open_file(output, error, capacity)) return false;
    output->bucket = period_bucket(now, output->period);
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
        if (!output->file && !open_file(output, error, capacity)) return false;
        time_t now = time(NULL);
        bool time_roll = output->period != PERIOD_NONE && output->bytes &&
                         output->bucket != period_bucket(now, output->period);
        bool size_roll = output->max_bytes && output->bytes &&
                         (output->bytes >= output->max_bytes || length > output->max_bytes - output->bytes);
        if ((time_roll || size_roll) && !rotate_file(output, now, error, capacity)) return false;
    }
    FILE *file = output->file;
    errno = 0;
    size_t written = fwrite(record, 1, length, file);
    int write_errno = errno;
    output->bytes += written;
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

static int log_write(lua_State *L) {
    Binding *api = binding(L);
    int level = (int)lua_tointeger(L, lua_upvalueindex(2));
    const char *name = check_name(L, 1);
    char format[LOG_FORMAT_MAX + 1];
    RenderLimits limits;
    pthread_mutex_lock(&api->logger->mutex);
    bool emit = enabled(api->logger, name, level);
    if (emit) {
        memcpy(format, api->logger->format, sizeof format);
        limits = api->logger->limits;
    }
    pthread_mutex_unlock(&api->logger->mutex);
    if (!emit) { lua_pushboolean(L, 0); return 1; }
    int count = lua_gettop(L);
    if (count > 0 && (count - 1) % 2) return luaL_error(L, "LOG_ARGUMENT: expected field name/value pairs");
    for (int i = 2; i <= count; i += 2) {
        size_t length = 0;
        const char *key = lua_type(L, i) == LUA_TSTRING ? lua_tolstring(L, i, &length) : NULL;
        if (!key || !length) return luaL_error(L, "LOG_ARGUMENT: field names must be nonempty strings");
    }
    WsLogContext context = {.moduleid = "<unknown>", .file = "<unknown>"};
    if (api->context_fn && !api->context_fn(L, api->context, &context))
        return luaL_error(L, "LOG_ARGUMENT: caller context unavailable");
    if (!context.moduleid) context.moduleid = "<unknown>";
    if (!context.file) context.file = "<unknown>";
    char coroutine[64];
    coroutine_identity(L, &context, coroutine, sizeof coroutine);
    Buffer fields = {.limit = limits.max_record_bytes - 1};
    Renderer renderer = {.L = L, .buffer = &fields, .limits = &limits};
    bool render_fields = format_has_fields(format);
    for (int i = 2; render_fields && i <= count && !fields.truncated; i += 2) {
        if (renderer.nodes >= limits.max_nodes) {
            if (i != 2 && !renderer.exhausted) append_text(&fields, " ");
            node_limit(&renderer);
            break;
        }
        if (i != 2) append_text(&fields, " ");
        size_t length;
        const char *key = lua_tolstring(L, i, &length);
        append_limited_string(&fields, key, length, false, limits.max_string_bytes);
        append_text(&fields, "=");
        render_value(&renderer, i + 1, 0);
        if (renderer.exhausted) break;
    }
    Buffer record = {.limit = limits.max_record_bytes - 1};
    render_format(&renderer, &record, format, name, level, &context, coroutine, &fields);
    record.data[record.length++] = '\n';
    char error[512];
    pthread_mutex_lock(&api->logger->mutex);
    bool ok = write_output(selected_output(api->logger, name), record.data, record.length, error, sizeof error);
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) { lua_pushnil(L); lua_pushstring(L, error); return 2; }
    lua_pushboolean(L, 1);
    return 1;
}

static int api_set_format(lua_State *L) {
    Binding *api = binding(L);
    if (lua_type(L, 1) != LUA_TSTRING) return luaL_error(L, "LOG_FORMAT: format must be a string");
    size_t length;
    const char *format = lua_tolstring(L, 1, &length);
    if (length > LOG_FORMAT_MAX || memchr(format, 0, length) || !valid_format(format, length))
        return luaL_error(L, "LOG_FORMAT: invalid format/token or format exceeds 8192 bytes");
    pthread_mutex_lock(&api->logger->mutex);
    memcpy(api->logger->format, format, length);
    api->logger->format[length] = 0;
    pthread_mutex_unlock(&api->logger->mutex);
    lua_pushboolean(L, 1);
    return 1;
}

static int api_set_level(lua_State *L) {
    Binding *api = binding(L);
    int level = check_level(L, 1);
    pthread_mutex_lock(&api->logger->mutex);
    api->logger->level = level;
    pthread_mutex_unlock(&api->logger->mutex);
    lua_pushboolean(L, 1);
    return 1;
}

static int api_set_name_level(lua_State *L) {
    Binding *api = binding(L);
    const char *name = check_name(L, 1);
    int level = lua_isnoneornil(L, 2) ? -1 : check_level(L, 2);
    pthread_mutex_lock(&api->logger->mutex);
    NameConfig *entry = level < 0 ? find_name(api->logger, name) : ensure_name(api->logger, name);
    if (entry) entry->level = level;
    bool ok = level < 0 || entry;
    if (level < 0) forget_empty_name(api->logger, name);
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) return luaL_error(L, "OUT_OF_MEMORY: logger name configuration limit/allocation");
    lua_pushboolean(L, 1);
    return 1;
}

static int api_is_enabled(lua_State *L) {
    Binding *api = binding(L);
    const char *name = check_name(L, 1);
    int level = check_level(L, 2);
    pthread_mutex_lock(&api->logger->mutex);
    bool result = enabled(api->logger, name, level);
    pthread_mutex_unlock(&api->logger->mutex);
    lua_pushboolean(L, result);
    return 1;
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

static int api_set_limits(lua_State *L) {
    Binding *api = binding(L);
    bool reset = lua_isnoneornil(L, 1);
    bool supplied[sizeof limit_specs / sizeof limit_specs[0]] = {false};
    size_t values[sizeof limit_specs / sizeof limit_specs[0]] = {0};
    if (!reset) {
        if (lua_type(L, 1) != LUA_TTABLE) return luaL_error(L, "LOG_ARGUMENT: limits must be a table or nil");
        lua_pushnil(L);
        while (lua_next(L, 1)) {
            size_t length = 0;
            const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &length) : NULL;
            size_t index = 0;
            for (; index < sizeof limit_specs / sizeof limit_specs[0]; ++index)
                if (key && strlen(limit_specs[index].name) == length &&
                    !memcmp(key, limit_specs[index].name, length)) break;
            if (index == sizeof limit_specs / sizeof limit_specs[0])
                return luaL_error(L, "LOG_ARGUMENT: unknown rendering limit");
            const LimitSpec *spec = &limit_specs[index];
            if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0 ||
                (uintmax_t)lua_tointeger(L, -1) < spec->minimum ||
                (uintmax_t)lua_tointeger(L, -1) > spec->maximum)
                return luaL_error(L, "LOG_ARGUMENT: rendering limit %s is outside its integer range", spec->name);
            supplied[index] = true;
            values[index] = (size_t)lua_tointeger(L, -1);
            lua_pop(L, 1);
        }
    }
    /* Validate all options before touching the process configuration. Apply
     * only supplied fields under the mutex, preserving concurrent updates to
     * unrelated limits rather than committing a stale whole-struct snapshot. */
    pthread_mutex_lock(&api->logger->mutex);
    if (reset) api->logger->limits = default_limits;
    else for (size_t i = 0; i < sizeof limit_specs / sizeof limit_specs[0]; ++i)
        if (supplied[i]) {
            size_t *field = (size_t *)((unsigned char *)&api->logger->limits + limit_specs[i].offset);
            *field = values[i];
        }
    pthread_mutex_unlock(&api->logger->mutex);
    lua_pushboolean(L, 1);
    return 1;
}

static int api_get_limits(lua_State *L) {
    Binding *api = binding(L);
    pthread_mutex_lock(&api->logger->mutex);
    RenderLimits limits = api->logger->limits;
    pthread_mutex_unlock(&api->logger->mutex);
    lua_createtable(L, 0, (int)(sizeof limit_specs / sizeof limit_specs[0]));
    for (size_t i = 0; i < sizeof limit_specs / sizeof limit_specs[0]; ++i) {
        const size_t *field = (const size_t *)((const unsigned char *)&limits + limit_specs[i].offset);
        lua_pushinteger(L, (lua_Integer)*field);
        lua_setfield(L, -2, limit_specs[i].name);
    }
    return 1;
}

static const char *option_string(lua_State *L, const char *key, const char *fallback) {
    raw_field(L, 2, key);
    if (lua_isnil(L, -1)) { lua_pop(L, 1); return fallback; }
    if (lua_type(L, -1) != LUA_TSTRING) luaL_error(L, "LOG_ARGUMENT: %s must be a string", key);
    size_t length;
    const char *value = lua_tolstring(L, -1, &length);
    if (!length || memchr(value, 0, length)) luaL_error(L, "LOG_ARGUMENT: invalid %s", key);
    lua_pop(L, 1);
    return value;
}

static size_t option_size(lua_State *L, const char *key, size_t fallback, size_t maximum) {
    raw_field(L, 2, key);
    if (lua_isnil(L, -1)) { lua_pop(L, 1); return fallback; }
    if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 0 ||
        (uintmax_t)lua_tointeger(L, -1) > maximum)
        luaL_error(L, "LOG_ARGUMENT: invalid nonnegative integer %s", key);
    size_t value = (size_t)lua_tointeger(L, -1);
    lua_pop(L, 1);
    return value;
}

static void check_options(lua_State *L, OutputKind kind) {
    lua_pushnil(L);
    while (lua_next(L, 2)) {
        size_t length = 0;
        const char *key = lua_type(L, -2) == LUA_TSTRING ? lua_tolstring(L, -2, &length) : NULL;
        if (key && memchr(key, 0, length)) key = NULL;
        bool valid = key && (!strcmp(key, "type") ||
                     (kind == OUT_CONSOLE && !strcmp(key, "stream")) ||
                     (kind == OUT_FILE && (!strcmp(key, "filename") || !strcmp(key, "max_bytes") ||
                      !strcmp(key, "interval") || !strcmp(key, "max_files"))));
        if (!valid) luaL_error(L, "LOG_ARGUMENT: unknown output option");
        lua_pop(L, 1);
    }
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
    if (!realpath(directory, resolved)) { io_error(error, error_capacity, "resolve log parent"); return false; }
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

static bool conflicts(WsLogger *logger, const char *name, const Output *candidate) {
    if (candidate->kind != OUT_FILE) return false;
    Output *own = selected_output(logger, name);
    if (own != &logger->output && logger->output.kind == OUT_FILE &&
        (archive_overlap(logger->output.filename, candidate->filename) ||
         archive_overlap(candidate->filename, logger->output.filename))) return true;
    /* Updating a fallback must still check all explicit routes. An ordinary
     * new name does not own the fallback and cannot open its active path. */
    if (strcmp(name, "default") && logger->output.kind == OUT_FILE &&
        (archive_overlap(logger->output.filename, candidate->filename) ||
         archive_overlap(candidate->filename, logger->output.filename))) return true;
    for (NameConfig *entry = logger->names; entry; entry = entry->next) {
        if (!entry->has_output || !strcmp(entry->name, name) || entry->output.kind != OUT_FILE) continue;
        if (archive_overlap(entry->output.filename, candidate->filename) ||
            archive_overlap(candidate->filename, entry->output.filename)) return true;
    }
    return false;
}

static bool same_file(const Output *first, const Output *second) {
    if (first->kind != OUT_FILE || second->kind != OUT_FILE || !first->file || !second->file) return false;
    struct stat a, b;
    return !fstat(fileno(first->file), &a) && !fstat(fileno(second->file), &b) &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

static bool inode_conflicts(WsLogger *logger, const char *name, const Output *candidate) {
    if (strcmp(name, "default") && same_file(&logger->output, candidate)) return true;
    for (NameConfig *entry = logger->names; entry; entry = entry->next)
        if (entry->has_output && strcmp(entry->name, name) && same_file(&entry->output, candidate)) return true;
    return false;
}

static int api_set_output(lua_State *L) {
    Binding *api = binding(L);
    const char *name = check_name(L, 1);
    if (lua_isnoneornil(L, 2)) {
        pthread_mutex_lock(&api->logger->mutex);
        if (!strcmp(name, "default")) {
            close_output(&api->logger->output);
            api->logger->output = (Output){.kind = OUT_CONSOLE};
        } else {
            NameConfig *entry = find_name(api->logger, name);
            if (entry && entry->has_output) {
                close_output(&entry->output);
                entry->has_output = false;
                forget_empty_name(api->logger, name);
            }
        }
        pthread_mutex_unlock(&api->logger->mutex);
        lua_pushboolean(L, 1);
        return 1;
    }
    if (lua_type(L, 2) != LUA_TTABLE) return luaL_error(L, "LOG_ARGUMENT: output options must be a table");
    Output candidate = {0};
    const char *type = option_string(L, "type", NULL);
    if (!type || (strcmp(type, "console") && strcmp(type, "file")))
        return luaL_error(L, "LOG_ARGUMENT: output type must be console or file");
    candidate.kind = !strcmp(type, "file") ? OUT_FILE : OUT_CONSOLE;
    check_options(L, candidate.kind);
    char error[512] = {0};
    if (candidate.kind == OUT_CONSOLE) {
        const char *stream = option_string(L, "stream", "stderr");
        if (strcmp(stream, "stderr") && strcmp(stream, "stdout"))
            return luaL_error(L, "LOG_ARGUMENT: console stream must be stderr or stdout");
        candidate.stdout_stream = !strcmp(stream, "stdout");
    } else {
        const char *filename = option_string(L, "filename", NULL);
        if (!filename) return luaL_error(L, "LOG_ARGUMENT: file output needs filename");
        /* Copy/resolve before any further allocating Lua operation: a GC
         * finalizer may mutate the options table that currently roots it. */
        if (!canonical_filename(filename, candidate.filename, sizeof candidate.filename, error, sizeof error))
            return luaL_error(L, "%s", error);
        candidate.max_bytes = option_size(L, "max_bytes", 10 * 1024 * 1024, SIZE_MAX);
        candidate.max_files = (unsigned)option_size(L, "max_files", 7, 1000);
        const char *interval = option_string(L, "interval", "day");
        if (!strcmp(interval, "none")) candidate.period = PERIOD_NONE;
        else if (!strcmp(interval, "hour")) candidate.period = PERIOD_HOUR;
        else if (!strcmp(interval, "day")) candidate.period = PERIOD_DAY;
        else return luaL_error(L, "LOG_ARGUMENT: interval must be none, hour, or day");
    }
    pthread_mutex_lock(&api->logger->mutex);
    bool ok = !conflicts(api->logger, name, &candidate);
    if (!ok) snprintf(error, sizeof error, "LOG_ARGUMENT: output filename/archive family overlaps another log route");
    if (ok && candidate.kind == OUT_FILE) ok = open_file(&candidate, error, sizeof error);
    if (ok && inode_conflicts(api->logger, name, &candidate)) {
        ok = false;
        snprintf(error, sizeof error, "LOG_ARGUMENT: output file aliases another log route");
    }
    NameConfig *entry = NULL;
    if (ok && strcmp(name, "default")) {
        entry = ensure_name(api->logger, name);
        if (!entry) { ok = false; snprintf(error, sizeof error, "OUT_OF_MEMORY: logger name configuration limit/allocation"); }
    }
    if (ok && candidate.kind == OUT_FILE) ok = prune_archives(&candidate, error, sizeof error);
    if (ok) {
        if (entry) {
            if (entry->has_output) close_output(&entry->output);
            entry->output = candidate;
            entry->has_output = true;
        } else {
            close_output(&api->logger->output);
            api->logger->output = candidate;
        }
    } else {
        close_output(&candidate);
        forget_empty_name(api->logger, name);
    }
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) return luaL_error(L, "%s", error);
    lua_pushboolean(L, 1);
    return 1;
}

static bool flush_output(Output *output, char *error, size_t capacity) {
    /* Console log records use direct writes and have no pending logger
     * buffer. In particular do not flush unrelated host printf/Lua print. */
    if (output->kind == OUT_CONSOLE) return true;
    FILE *file = output->file;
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

static int api_flush(lua_State *L) {
    Binding *api = binding(L);
    bool all = lua_gettop(L) == 0;
    const char *name = all ? "default" : check_name(L, 1);
    char error[512];
    pthread_mutex_lock(&api->logger->mutex);
    bool ok;
    if (all) {
        ok = flush_output(&api->logger->output, error, sizeof error);
        for (NameConfig *entry = api->logger->names; entry; entry = entry->next)
            if (entry->has_output && !flush_output(&entry->output, error, sizeof error)) ok = false;
    } else ok = flush_output(selected_output(api->logger, name), error, sizeof error);
    pthread_mutex_unlock(&api->logger->mutex);
    if (!ok) { lua_pushnil(L); lua_pushstring(L, error); return 2; }
    lua_pushboolean(L, 1);
    return 1;
}

WsLogger *ws_log_create(void) {
    WsLogger *logger = calloc(1, sizeof *logger);
    if (!logger) return NULL;
    if (pthread_mutex_init(&logger->mutex, NULL)) { free(logger); return NULL; }
    logger->level = 1;
    logger->limits = default_limits;
    memcpy(logger->format, default_format, sizeof default_format);
    logger->output.kind = OUT_CONSOLE;
    return logger;
}

void ws_log_destroy(WsLogger *logger) {
    if (!logger) return;
    close_output(&logger->output);
    while (logger->names) {
        NameConfig *entry = logger->names;
        logger->names = entry->next;
        if (entry->has_output) close_output(&entry->output);
        free(entry);
    }
    pthread_mutex_destroy(&logger->mutex);
    free(logger);
}

int ws_log_push_api(lua_State *L, WsLogger *logger, WsLogGuard guard,
                    WsLogContextFn context_fn, void *context) {
    static const luaL_Reg methods[] = {
        {"set_format", api_set_format}, {"set_level", api_set_level},
        {"set_name_level", api_set_name_level}, {"is_enabled", api_is_enabled},
        {"set_output", api_set_output}, {"flush", api_flush},
        {"set_limits", api_set_limits}, {"get_limits", api_get_limits},
        {"debug", log_write}, {"info", log_write}, {"warn", log_write}, {"error", log_write},
        {NULL, NULL}
    };
    lua_newtable(L);
    int table_index = lua_gettop(L);
    Binding *api = lua_newuserdatauv(L, sizeof *api, 0);
    *api = (Binding){logger, guard, context_fn, context};
    int api_index = lua_gettop(L);
    for (const luaL_Reg *method = methods; method->name; ++method) {
        lua_pushvalue(L, api_index);
        lua_pushcclosure(L, method->func, 1);
        lua_setfield(L, table_index, method->name);
    }
    for (int level = 0; level < 4; ++level) {
        lua_pushvalue(L, api_index);
        lua_pushinteger(L, level);
        lua_pushcclosure(L, log_write, 2);
        lua_setfield(L, table_index, levels[level]);
    }
    lua_pop(L, 1);
    return 1;
}
