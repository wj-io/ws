/* MySQL native module: per-instance pool, worker thread and MariaDB Connector/C. */
#include "native/ws_native.h"

#include <mysql.h>

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#define MYSQL_TEXT_MAX 512
#define MYSQL_ERROR_MAX 512

typedef struct Config {
    char host[256], user[256], password[256], database[256], charset[64], section[64];
    int port;
    int connect_timeout_ms, io_timeout_ms;
    int pool_min, pool_max, pool_acquire_timeout_ms, pool_idle_timeout_ms;
    int pool_max_lifetime_ms, pool_validate_interval_ms;
    int pool_max_connect_attempts, pool_connect_backoff_ms, pool_connect_backoff_max_ms;
    bool pool_reset_on_release;
    bool ssl_enforce, ssl_verify;
} Config;

typedef struct Conn {
    MYSQL *mysql;
    uint64_t created_ms, last_used_ms;
} Conn;

typedef struct Stats {
    int created, closed, idle, in_use, failures, reconnects;
    int pool_min, pool_max;
    char last_error[MYSQL_ERROR_MAX];
} Stats;

typedef struct Cell {
    char *data;
    size_t length;
    bool is_null;
} Cell;

typedef struct Row {
    Cell *cells;
} Row;

typedef struct QueryResult {
    char **columns;
    size_t column_count;
    Row *rows;
    size_t row_count;
    uint64_t affected_rows, insert_id;
    unsigned warning_count;
    char info[MYSQL_TEXT_MAX];
    bool has_rows;
    bool truncated;
} QueryResult;

enum ValueKind { VALUE_NULL, VALUE_INTEGER, VALUE_NUMBER, VALUE_STRING, VALUE_BLOB };

typedef struct ColumnValue {
    char *column;
    enum ValueKind kind;
    int64_t integer;
    double number;
    char *data;
    size_t length;
} ColumnValue;

typedef struct ColumnDef {
    char *name, *type;
    bool not_null, primary, auto_increment, unique, has_default;
    ColumnValue default_value;
} ColumnDef;

enum JobKind { JOB_QUERY, JOB_INSERT, JOB_UPDATE, JOB_SELECT, JOB_CREATE_TABLE,
               JOB_PING, JOB_STATS, JOB_CLOSE };

typedef struct Job {
    enum JobKind kind;
    char *sql;
    char *table;
    ColumnValue *values;
    size_t value_count;
    ColumnValue *where;
    size_t where_count;
    char **columns;
    size_t column_count;
    ColumnDef *definitions;
    size_t definition_count;
    bool if_not_exists;
    size_t max_rows, max_bytes;
    struct Job *next;
    pthread_mutex_t lock;
    pthread_cond_t cv;
    int refs;
    bool done;
    bool cancelled;
    bool ok;
    char error[MYSQL_ERROR_MAX];
    QueryResult *result;
    Stats stats;
} Job;

typedef struct Worker {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t cv;
    Job *head, *tail;
    bool stop;
    bool started;
} Worker;

typedef struct Instance {
    Config config;
    Worker worker;
    Conn *conns;
    size_t conn_count, conn_capacity;
    Stats stats;
    int config_ref;
    bool initialized;
} Instance;

typedef struct InitContext {
    Instance *instance;
    int config_ref;
    char section[64];
    bool cancelled;
} InitContext;

static uint64_t now_ms(void) {
    struct timespec value;
    clock_gettime(CLOCK_MONOTONIC, &value);
    return (uint64_t)value.tv_sec * 1000u + (uint64_t)value.tv_nsec / 1000000u;
}

static void copy_string(char *target, size_t capacity, const char *source, size_t length) {
    if (!capacity) return;
    if (!source) {
        target[0] = 0;
        return;
    }
    if (length >= capacity) length = capacity - 1;
    memcpy(target, source, length);
    target[length] = 0;
}

static void set_error(char *target, size_t capacity, const char *message) {
    copy_string(target, capacity, message ? message : "MYSQL_ERROR", message ? strlen(message) : 11);
}

static bool string_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                          const char *name, char *target, size_t capacity) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_STRING) {
        host->set_top(call, table);
        return false;
    }
    size_t length = 0;
    const char *value = host->get_string(call, -1, &length);
    copy_string(target, capacity, value, length);
    host->set_top(call, table);
    return true;
}

static bool integer_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                           const char *name, int64_t minimum, int64_t maximum, int *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_INTEGER) {
        host->set_top(call, table);
        return false;
    }
    int64_t value = host->get_integer(call, -1);
    host->set_top(call, table);
    if (value < minimum || value > maximum) return false;
    *target = (int)value;
    return true;
}

static bool boolean_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                           const char *name, bool *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_BOOLEAN) {
        host->set_top(call, table);
        return false;
    }
    *target = host->get_boolean(call, -1) != 0;
    host->set_top(call, table);
    return true;
}


static bool override_string(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                            const char *name, char *target, size_t capacity) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) == WS_NATIVE_NIL) { host->set_top(call, table); return true; }
    if (host->kind(call, -1) != WS_NATIVE_STRING) { host->set_top(call, table); return false; }
    size_t length = 0;
    const char *value = host->get_string(call, -1, &length);
    copy_string(target, capacity, value, length);
    host->set_top(call, table);
    return true;
}

static bool override_integer(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                             const char *name, int64_t minimum, int64_t maximum, int *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) == WS_NATIVE_NIL) { host->set_top(call, table); return true; }
    if (host->kind(call, -1) != WS_NATIVE_INTEGER) { host->set_top(call, table); return false; }
    int64_t value = host->get_integer(call, -1);
    host->set_top(call, table);
    if (value < minimum || value > maximum) return false;
    *target = (int)value;
    return true;
}

static bool override_boolean(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                             const char *name, bool *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) == WS_NATIVE_NIL) { host->set_top(call, table); return true; }
    if (host->kind(call, -1) != WS_NATIVE_BOOLEAN) { host->set_top(call, table); return false; }
    *target = host->get_boolean(call, -1) != 0;
    host->set_top(call, table);
    return true;
}


static void defaults(const WsNativeHostV1 *host, WsNativeCall *call, int table) {
    host->push_string(call, "127.0.0.1", 9);
    host->set_field(call, table, "host");
    host->push_integer(call, 3306);
    host->set_field(call, table, "port");
    host->push_string(call, "root", 4);
    host->set_field(call, table, "user");
    host->push_string(call, "", 0);
    host->set_field(call, table, "password");
    host->push_string(call, "", 0);
    host->set_field(call, table, "database");
    host->push_string(call, "utf8mb4", 7);
    host->set_field(call, table, "charset");
    host->push_string(call, "mysql", 5);
    host->set_field(call, table, "section");
    host->push_integer(call, 5000); host->set_field(call, table, "connect_timeout_ms");
    host->push_integer(call, 30000); host->set_field(call, table, "io_timeout_ms");
    host->push_integer(call, 0); host->set_field(call, table, "pool_min");
    host->push_integer(call, 8); host->set_field(call, table, "pool_max");
    host->push_integer(call, 5000); host->set_field(call, table, "pool_acquire_timeout_ms");
    host->push_integer(call, 60000); host->set_field(call, table, "pool_idle_timeout_ms");
    host->push_integer(call, 300000); host->set_field(call, table, "pool_max_lifetime_ms");
    host->push_integer(call, 30000); host->set_field(call, table, "pool_validate_interval_ms");
    host->push_integer(call, 3); host->set_field(call, table, "pool_max_connect_attempts");
    host->push_integer(call, 50); host->set_field(call, table, "pool_connect_backoff_ms");
    host->push_integer(call, 2000); host->set_field(call, table, "pool_connect_backoff_max_ms");
    host->push_boolean(call, 1); host->set_field(call, table, "pool_reset_on_release");
    host->push_boolean(call, 0); host->set_field(call, table, "ssl_enforce");
    host->push_boolean(call, 0); host->set_field(call, table, "ssl_verify");
}

static void free_value(ColumnValue *value) {
    if (!value) return;
    free(value->column);
    free(value->data);
    value->column = NULL;
    value->data = NULL;
    value->length = 0;
}

static void free_values(ColumnValue *values, size_t count) {
    for (size_t index = 0; index < count; ++index) free_value(&values[index]);
    free(values);
}

static void free_definitions(ColumnDef *definitions, size_t count) {
    for (size_t index = 0; index < count; ++index) {
        free(definitions[index].name);
        free(definitions[index].type);
        free_value(&definitions[index].default_value);
    }
    free(definitions);
}

static void job_release(Job *job) {
    bool free_now = false;
    pthread_mutex_lock(&job->lock);
    if (--job->refs == 0) free_now = true;
    pthread_mutex_unlock(&job->lock);
    if (!free_now) return;
    if (job->result) {
        for (size_t column = 0; column < job->result->column_count; ++column)
            free(job->result->columns[column]);
        free(job->result->columns);
        for (size_t row = 0; row < job->result->row_count; ++row) {
            for (size_t column = 0; column < job->result->column_count; ++column)
                free(job->result->rows[row].cells[column].data);
            free(job->result->rows[row].cells);
        }
        free(job->result->rows);
        free(job->result);
    }
    free(job->sql);
    free(job->table);
    free_values(job->values, job->value_count);
    free_values(job->where, job->where_count);
    for (size_t index = 0; index < job->column_count; ++index) free(job->columns[index]);
    free(job->columns);
    free_definitions(job->definitions, job->definition_count);
    pthread_mutex_destroy(&job->lock);
    pthread_cond_destroy(&job->cv);
    free(job);
}

static Job *job_new(enum JobKind kind, const char *sql) {
    Job *job = calloc(1, sizeof *job);
    if (!job) return NULL;
    job->kind = kind;
    job->max_rows = 1000;
    job->max_bytes = 4u * 1024u * 1024u;
    job->refs = 2; /* worker + caller */
    pthread_mutex_init(&job->lock, NULL);
    pthread_cond_init(&job->cv, NULL);
    if (sql) {
        job->sql = strdup(sql);
        if (!job->sql) {
            job->refs = 1;
            job_release(job);
            return NULL;
        }
    }
    return job;
}

static void job_finish(Job *job) {
    pthread_mutex_lock(&job->lock);
    job->done = true;
    pthread_cond_broadcast(&job->cv);
    pthread_mutex_unlock(&job->lock);
    job_release(job); /* worker reference */
}

static void job_cancel(void *instance, uintptr_t context) {
    (void)instance;
    Job *job = (Job *)context;
    if (!job) return;
    pthread_mutex_lock(&job->lock);
    job->cancelled = true;
    pthread_cond_broadcast(&job->cv);
    pthread_mutex_unlock(&job->lock);
    job_release(job); /* caller reference */
}

static void pool_close_conn(Instance *instance, Conn *conn) {
    if (conn->mysql) mysql_close(conn->mysql);
    conn->mysql = NULL;
    instance->stats.closed++;
}

static bool pool_connect(Instance *instance, Conn **out) {
    Config *config = &instance->config;
    int delay = config->pool_connect_backoff_ms;
    uint64_t deadline = now_ms() + (uint64_t)config->pool_acquire_timeout_ms;
    for (int attempt = 0; attempt < config->pool_max_connect_attempts; ++attempt) {
        MYSQL *mysql = mysql_init(NULL);
        if (!mysql) {
            set_error(instance->stats.last_error, sizeof instance->stats.last_error, "mysql_init failed");
            return false;
        }
        unsigned timeout = (unsigned)((config->connect_timeout_ms + 999) / 1000);
        if (!timeout) timeout = 1;
        mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
        unsigned read_timeout = (unsigned)((config->io_timeout_ms + 999) / 1000);
        if (!read_timeout) read_timeout = 1;
        mysql_options(mysql, MYSQL_OPT_READ_TIMEOUT, &read_timeout);
        mysql_options(mysql, MYSQL_OPT_WRITE_TIMEOUT, &read_timeout);
        my_bool ssl_enforce = config->ssl_enforce ? 1 : 0;
        my_bool ssl_verify = config->ssl_verify ? 1 : 0;
        mysql_options(mysql, MYSQL_OPT_SSL_ENFORCE, &ssl_enforce);
        mysql_options(mysql, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &ssl_verify);
        if (mysql_real_connect(mysql, config->host, config->user, config->password,
                               config->database[0] ? config->database : NULL,
                               (unsigned)config->port, NULL, 0)) {
            if (config->charset[0]) mysql_set_character_set(mysql, config->charset);
            Conn *conn = calloc(1, sizeof *conn);
            if (!conn) {
                mysql_close(mysql);
                set_error(instance->stats.last_error, sizeof instance->stats.last_error, "out of memory");
                return false;
            }
            conn->mysql = mysql;
            conn->created_ms = now_ms();
            conn->last_used_ms = conn->created_ms;
            *out = conn;
            instance->stats.created++;
            return true;
        }
        set_error(instance->stats.last_error, sizeof instance->stats.last_error, mysql_error(mysql));
        mysql_close(mysql);
        instance->stats.failures++;
        instance->stats.reconnects++;
        if (attempt + 1 >= config->pool_max_connect_attempts) break;
        uint64_t now = now_ms();
        if (now >= deadline) break;
        uint64_t wait = (uint64_t)delay;
        if (now + wait > deadline) wait = deadline - now;
        usleep((useconds_t)wait * 1000u);
        delay = delay * 2;
        if (delay > config->pool_connect_backoff_max_ms) delay = config->pool_connect_backoff_max_ms;
    }
    return false;
}

static bool pool_acquire(Instance *instance, Conn **out) {
    uint64_t now = now_ms();
    for (size_t index = 0; index < instance->conn_count; ) {
        Conn *conn = &instance->conns[index];
        bool keep = true;
        if (instance->config.pool_max_lifetime_ms > 0 &&
            now - conn->created_ms >= (uint64_t)instance->config.pool_max_lifetime_ms) keep = false;
        if (keep && instance->config.pool_idle_timeout_ms > 0 &&
            now - conn->last_used_ms >= (uint64_t)instance->config.pool_idle_timeout_ms) keep = false;
        if (keep && instance->config.pool_validate_interval_ms >= 0 &&
            now - conn->last_used_ms >= (uint64_t)instance->config.pool_validate_interval_ms) {
            if (mysql_ping(conn->mysql) != 0) keep = false;
        }
        if (keep) {
            Conn selected = *conn;
            instance->conns[index] = instance->conns[--instance->conn_count];
            *out = NULL;
            Conn *result = calloc(1, sizeof *result);
            if (!result) {
                mysql_close(selected.mysql);
                return false;
            }
            *result = selected;
            *out = result;
            instance->stats.in_use = 1;
            return true;
        }
        pool_close_conn(instance, conn);
        instance->conns[index] = instance->conns[--instance->conn_count];
    }
    for (;;) {
        Conn *created = NULL;
        if (pool_connect(instance, &created)) {
            *out = created;
            instance->stats.in_use = 1;
            return true;
        }
        return false;
    }
}

static bool pool_append_idle(Instance *instance, Conn *conn) {
    if (instance->conn_count >= instance->conn_capacity) {
        size_t capacity = instance->conn_capacity ? instance->conn_capacity * 2 : 8;
        Conn *grown = realloc(instance->conns, capacity * sizeof *grown);
        if (!grown) {
            pool_close_conn(instance, conn);
            free(conn);
            return false;
        }
        instance->conns = grown;
        instance->conn_capacity = capacity;
    }
    instance->conns[instance->conn_count++] = *conn;
    free(conn);
    return true;
}

/* Keep pool_min idle connections warm. This runs on the worker thread (before
 * the first job and after a successful release), never on the runtime thread. */
static void pool_ensure_min(Instance *instance) {
    if (instance->config.pool_min <= 0) return;
    size_t target = (size_t)instance->config.pool_min;
    while (instance->conn_count < target) {
        Conn *conn = NULL;
        if (!pool_connect(instance, &conn)) return;
        if (!pool_append_idle(instance, conn)) return;
    }
}

static void pool_release(Instance *instance, Conn *conn, bool reusable) {
    instance->stats.in_use = 0;
    if (!reusable) {
        pool_close_conn(instance, conn);
        free(conn);
        return;
    }
    if (instance->config.pool_reset_on_release && mysql_reset_connection(conn->mysql) != 0) {
        set_error(instance->stats.last_error, sizeof instance->stats.last_error, mysql_error(conn->mysql));
        instance->stats.failures++;
        pool_close_conn(instance, conn);
        free(conn);
        /* A server/proxy without COM_RESET_CONNECTION must not drain the warm
         * pool down to one connection after repeated queries. */
        pool_ensure_min(instance);
        return;
    }
    if (instance->config.database[0])
        mysql_select_db(conn->mysql, instance->config.database);
    if (instance->config.charset[0])
        mysql_set_character_set(conn->mysql, instance->config.charset);
    conn->last_used_ms = now_ms();
    if (!pool_append_idle(instance, conn)) return;
    pool_ensure_min(instance);
}

static void pool_close_all(Instance *instance) {
    for (size_t index = 0; index < instance->conn_count; ++index)
        pool_close_conn(instance, &instance->conns[index]);
    instance->conn_count = 0;
}


typedef struct SqlBuf {
    char *data;
    size_t size, capacity;
} SqlBuf;

static bool sql_reserve(SqlBuf *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->size - 1) return false;
    size_t needed = buffer->size + extra + 1;
    if (needed <= buffer->capacity) return true;
    size_t capacity = buffer->capacity ? buffer->capacity : 128;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    char *grown = realloc(buffer->data, capacity);
    if (!grown) return false;
    buffer->data = grown;
    buffer->capacity = capacity;
    return true;
}

static bool sql_append(SqlBuf *buffer, const char *data, size_t length) {
    if (!sql_reserve(buffer, length)) return false;
    if (length) memcpy(buffer->data + buffer->size, data, length);
    buffer->size += length;
    buffer->data[buffer->size] = 0;
    return true;
}

static bool sql_puts(SqlBuf *buffer, const char *text) {
    return sql_append(buffer, text, strlen(text));
}

static bool sql_putc(SqlBuf *buffer, char value) {
    return sql_append(buffer, &value, 1);
}

static char *sql_take(SqlBuf *buffer) {
    if (!sql_reserve(buffer, 0)) {
        free(buffer->data);
        return NULL;
    }
    char *data = buffer->data;
    buffer->data = NULL;
    buffer->size = buffer->capacity = 0;
    return data;
}

static bool identifier_valid(const char *name, size_t length) {
    if (!name || !length || length > 64 || memchr(name, 0, length)) return false;
    for (size_t index = 0; index < length; ++index) {
        unsigned char value = (unsigned char)name[index];
        if (value < 0x20 || value == 0x7f) return false;
    }
    return true;
}

static bool sql_append_identifier(SqlBuf *buffer, const char *name, size_t length) {
    if (!identifier_valid(name, length) || !sql_putc(buffer, '`')) return false;
    for (size_t index = 0; index < length; ++index) {
        if (name[index] == '`' && !sql_putc(buffer, '`')) return false;
        if (!sql_putc(buffer, name[index])) return false;
    }
    return sql_putc(buffer, '`');
}

/* Accept an optional schema qualifier: schema.table. Each component is quoted
 * independently, so dots inside a literal identifier should use the raw SQL
 * method instead. */
static bool sql_append_table(SqlBuf *buffer, const char *name, size_t length) {
    const char *dot = memchr(name, '.', length);
    if (!dot) return sql_append_identifier(buffer, name, length);
    size_t left = (size_t)(dot - name), right = length - left - 1;
    if (memchr(dot + 1, '.', right)) return false;
    return sql_append_identifier(buffer, name, left) && sql_putc(buffer, '.') &&
           sql_append_identifier(buffer, dot + 1, right);
}

static bool sql_append_number(SqlBuf *buffer, double value) {
    if (!isfinite(value)) return false;
    char text[64];
    int length = snprintf(text, sizeof text, "%.17g", value);
    if (length <= 0 || length >= (int)sizeof text) return false;
    for (int index = 0; index < length; ++index)
        if (text[index] == ',') text[index] = '.';
    return sql_append(buffer, text, (size_t)length);
}

static bool sql_append_value(SqlBuf *buffer, MYSQL *mysql, const ColumnValue *value) {
    switch (value->kind) {
    case VALUE_NULL:
        return sql_puts(buffer, "NULL");
    case VALUE_INTEGER: {
        char text[32];
        int length = snprintf(text, sizeof text, "%lld", (long long)value->integer);
        return length > 0 && length < (int)sizeof text &&
               sql_append(buffer, text, (size_t)length);
    }
    case VALUE_NUMBER:
        return sql_append_number(buffer, value->number);
    case VALUE_STRING: {
        if (!mysql) return false;
        size_t capacity = value->length ? value->length * 2 + 1 : 1;
        char *escaped = malloc(capacity);
        if (!escaped) return false;
        unsigned long length = mysql_real_escape_string(
            mysql, escaped, value->data ? value->data : "", (unsigned long)value->length);
        bool ok = length != (unsigned long)-1 && sql_putc(buffer, '\'') &&
                  sql_append(buffer, escaped, (size_t)length) && sql_putc(buffer, '\'');
        free(escaped);
        return ok;
    }
    case VALUE_BLOB: {
        static const char hex[] = "0123456789ABCDEF";
        if (!sql_puts(buffer, "X'")) return false;
        for (size_t index = 0; index < value->length; ++index) {
            unsigned char byte = (unsigned char)value->data[index];
            if (!sql_putc(buffer, hex[byte >> 4]) || !sql_putc(buffer, hex[byte & 15]))
                return false;
        }
        return sql_putc(buffer, '\'');
    }
    }
    return false;
}

typedef struct TypeSpec {
    const char *name;
    int arguments; /* 0 none, 1 length/precision, 2 precision/scale */
    bool numeric;
} TypeSpec;

static const TypeSpec type_specs[] = {
    {"tinyint", 2, true}, {"smallint", 2, true}, {"mediumint", 2, true},
    {"int", 2, true}, {"integer", 2, true}, {"bigint", 2, true},
    {"decimal", 2, true}, {"numeric", 2, true}, {"float", 2, true},
    {"double", 2, true}, {"real", 2, true}, {"bit", 1, true},
    {"bool", 0, true}, {"boolean", 0, true},
    {"char", 1, false}, {"varchar", 1, false}, {"binary", 1, false},
    {"varbinary", 1, false},
    {"tinytext", 0, false}, {"text", 0, false}, {"mediumtext", 0, false},
    {"longtext", 0, false}, {"tinyblob", 0, false}, {"blob", 0, false},
    {"mediumblob", 0, false}, {"longblob", 0, false},
    {"date", 0, false}, {"datetime", 1, false}, {"timestamp", 1, false},
    {"time", 1, false}, {"year", 0, false}, {"json", 0, false},
    {"geometry", 0, false}, {"point", 0, false}, {"linestring", 0, false},
    {"polygon", 0, false}, {"multipoint", 0, false},
    {"multilinestring", 0, false}, {"multipolygon", 0, false},
    {"geometrycollection", 0, false}
};

static bool type_name_equal(const char *text, size_t length, const char *name) {
    size_t expected = strlen(name);
    return length == expected && strncasecmp(text, name, expected) == 0;
}

static bool type_parse_uint(char **cursor, unsigned long *value) {
    char *p = *cursor;
    if (*p < '0' || *p > '9') return false;
    unsigned long result = 0;
    while (*p >= '0' && *p <= '9') {
        unsigned digit = (unsigned)(*p - '0');
        if (result > (65535u - digit) / 10u) return false;
        result = result * 10u + digit;
        ++p;
    }
    *cursor = p;
    *value = result;
    return true;
}

static void type_skip_space(char **cursor) {
    while (**cursor == ' ' || **cursor == '\t') ++(*cursor);
}

static bool valid_column_type(const char *input, size_t length) {
    if (!input || !length || length >= 128) return false;
    char text[128];
    memcpy(text, input, length);
    text[length] = 0;
    char *p = text;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    char *end = p + strlen(p);
    while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' ||
                       end[-1] == '\n')) --end;
    *end = 0;
    if (!*p) return false;
    char *base = p;
    while (*p && *p != '(' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
    size_t base_length = (size_t)(p - base);
    const TypeSpec *spec = NULL;
    for (size_t index = 0; index < sizeof type_specs / sizeof type_specs[0]; ++index)
        if (type_name_equal(base, base_length, type_specs[index].name)) {
            spec = &type_specs[index];
            break;
        }
    if (!spec) return false;
    type_skip_space(&p);
    if (*p == '(') {
        if (!spec->arguments) return false;
        ++p;
        type_skip_space(&p);
        unsigned long first = 0, second = 0;
        if (!type_parse_uint(&p, &first) || first == 0) return false;
        type_skip_space(&p);
        if (*p == ',') {
            if (spec->arguments != 2) return false;
            ++p;
            type_skip_space(&p);
            if (!type_parse_uint(&p, &second) || second > 65535) return false;
            type_skip_space(&p);
        }
        if (*p != ')') return false;
        ++p;
    }
    type_skip_space(&p);
    bool unsigned_seen = false, zerofill_seen = false;
    while (*p) {
        char *word = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
        size_t word_length = (size_t)(p - word);
        if (!unsigned_seen && spec->numeric && type_name_equal(word, word_length, "unsigned"))
            unsigned_seen = true;
        else if (!zerofill_seen && spec->numeric && type_name_equal(word, word_length, "zerofill"))
            zerofill_seen = true;
        else
            return false;
        type_skip_space(&p);
    }
    return true;
}

static bool sql_append_where(SqlBuf *buffer, MYSQL *mysql, const Job *job) {
    if (!job->where_count) return true;
    if (!sql_puts(buffer, " WHERE ")) return false;
    for (size_t index = 0; index < job->where_count; ++index) {
        const ColumnValue *value = &job->where[index];
        if (index && !sql_puts(buffer, " AND ")) return false;
        if (!sql_append_identifier(buffer, value->column, strlen(value->column)))
            return false;
        if (value->kind == VALUE_NULL) {
            if (!sql_puts(buffer, " IS NULL")) return false;
        } else if (!sql_puts(buffer, " = ") ||
                   !sql_append_value(buffer, mysql, value)) {
            return false;
        }
    }
    return true;
}

static bool sql_append_assignment(SqlBuf *buffer, MYSQL *mysql, const ColumnValue *value) {
    return sql_append_identifier(buffer, value->column, strlen(value->column)) &&
           sql_puts(buffer, " = ") && sql_append_value(buffer, mysql, value);
}

static char *build_structured_sql(MYSQL *mysql, Job *job) {
    SqlBuf buffer = {0};
    bool ok = true;
    switch (job->kind) {
    case JOB_INSERT:
        ok = sql_puts(&buffer, "INSERT INTO ") &&
             sql_append_table(&buffer, job->table, strlen(job->table)) &&
             sql_puts(&buffer, " (");
        for (size_t index = 0; ok && index < job->value_count; ++index) {
            if (index && !sql_puts(&buffer, ", ")) ok = false;
            if (ok) ok = sql_append_identifier(&buffer, job->values[index].column,
                                               strlen(job->values[index].column));
        }
        if (ok) ok = sql_puts(&buffer, ") VALUES (");
        for (size_t index = 0; ok && index < job->value_count; ++index) {
            if (index && !sql_puts(&buffer, ", ")) ok = false;
            if (ok) ok = sql_append_value(&buffer, mysql, &job->values[index]);
        }
        if (ok) ok = sql_putc(&buffer, ')');
        break;
    case JOB_UPDATE:
        ok = sql_puts(&buffer, "UPDATE ") &&
             sql_append_table(&buffer, job->table, strlen(job->table)) &&
             sql_puts(&buffer, " SET ");
        for (size_t index = 0; ok && index < job->value_count; ++index) {
            if (index && !sql_puts(&buffer, ", ")) ok = false;
            if (ok) ok = sql_append_assignment(&buffer, mysql, &job->values[index]);
        }
        if (ok) ok = sql_append_where(&buffer, mysql, job);
        break;
    case JOB_SELECT:
        ok = sql_puts(&buffer, "SELECT ");
        if (!job->column_count) ok = ok && sql_putc(&buffer, '*');
        for (size_t index = 0; ok && index < job->column_count; ++index) {
            if (index && !sql_puts(&buffer, ", ")) ok = false;
            if (ok) ok = sql_append_identifier(&buffer, job->columns[index],
                                               strlen(job->columns[index]));
        }
        if (ok) ok = sql_puts(&buffer, " FROM ") &&
                      sql_append_table(&buffer, job->table, strlen(job->table));
        if (ok) ok = sql_append_where(&buffer, mysql, job);
        break;
    case JOB_CREATE_TABLE:
        ok = sql_puts(&buffer, "CREATE TABLE ");
        if (ok && job->if_not_exists) ok = sql_puts(&buffer, "IF NOT EXISTS ");
        if (ok) ok = sql_append_table(&buffer, job->table, strlen(job->table)) &&
                      sql_puts(&buffer, " (");
        for (size_t index = 0; ok && index < job->definition_count; ++index) {
            const ColumnDef *definition = &job->definitions[index];
            if (index && !sql_puts(&buffer, ", ")) ok = false;
            if (ok) ok = sql_append_identifier(&buffer, definition->name,
                                               strlen(definition->name)) &&
                          sql_putc(&buffer, ' ') && sql_puts(&buffer, definition->type);
            if (ok && definition->not_null) ok = sql_puts(&buffer, " NOT NULL");
            if (ok && definition->has_default) {
                ok = sql_puts(&buffer, " DEFAULT ") &&
                     sql_append_value(&buffer, mysql, &definition->default_value);
            }
            if (ok && definition->auto_increment) ok = sql_puts(&buffer, " AUTO_INCREMENT");
            if (ok && definition->unique) ok = sql_puts(&buffer, " UNIQUE");
        }
        bool primary_started = false;
        for (size_t index = 0; ok && index < job->definition_count; ++index) {
            const ColumnDef *definition = &job->definitions[index];
            if (!definition->primary) continue;
            if (!primary_started) {
                if (!sql_puts(&buffer, ", PRIMARY KEY (")) { ok = false; break; }
                primary_started = true;
            } else if (!sql_puts(&buffer, ", ")) { ok = false; break; }
            if (ok) ok = sql_append_identifier(&buffer, definition->name,
                                               strlen(definition->name));
        }
        if (ok && primary_started) ok = sql_putc(&buffer, ')');
        if (ok) ok = sql_putc(&buffer, ')');
        break;
    default:
        ok = false;
        break;
    }
    if (!ok) {
        free(buffer.data);
        return NULL;
    }
    return sql_take(&buffer);
}

static void free_result(QueryResult *result) {
    if (!result) return;
    for (size_t column = 0; column < result->column_count; ++column) free(result->columns[column]);
    free(result->columns);
    for (size_t row = 0; row < result->row_count; ++row) {
        for (size_t column = 0; column < result->column_count; ++column)
            free(result->rows[row].cells[column].data);
        free(result->rows[row].cells);
    }
    free(result->rows);
    free(result);
}

static QueryResult *collect_result(MYSQL *mysql, MYSQL_RES *res, size_t max_rows, size_t max_bytes) {
    QueryResult *result = calloc(1, sizeof *result);
    if (!result) return NULL;
    result->has_rows = true;
    result->column_count = mysql_num_fields(res);
    MYSQL_FIELD *fields = mysql_fetch_fields(res);
    result->columns = calloc(result->column_count, sizeof *result->columns);
    if (!result->columns) { free(result); return NULL; }
    for (size_t column = 0; column < result->column_count; ++column) {
        result->columns[column] = strdup(fields[column].name ? fields[column].name : "");
        if (!result->columns[column]) { free_result(result); return NULL; }
    }
    size_t capacity = 0;
    size_t stored_bytes = 0;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != NULL) {
        unsigned long *lengths = mysql_fetch_lengths(res);
        size_t row_bytes = 0;
        for (size_t column = 0; column < result->column_count; ++column) {
            if (row[column]) row_bytes += lengths ? (size_t)lengths[column] : strlen(row[column]);
        }
        bool store = result->row_count < max_rows && stored_bytes + row_bytes <= max_bytes;
        if (!store) { result->truncated = true; continue; }
        if (result->row_count >= capacity) {
            size_t next = capacity ? capacity * 2 : 16;
            Row *grown = realloc(result->rows, next * sizeof *grown);
            if (!grown) { free_result(result); return NULL; }
            result->rows = grown;
            capacity = next;
        }
        Row *target = &result->rows[result->row_count++];
        target->cells = calloc(result->column_count, sizeof *target->cells);
        if (!target->cells) { free_result(result); return NULL; }
        for (size_t column = 0; column < result->column_count; ++column) {
            if (!row[column]) {
                target->cells[column].is_null = true;
                continue;
            }
            size_t length = lengths ? (size_t)lengths[column] : strlen(row[column]);
            target->cells[column].data = malloc(length + 1);
            if (!target->cells[column].data) { free_result(result); return NULL; }
            memcpy(target->cells[column].data, row[column], length);
            target->cells[column].data[length] = 0;
            target->cells[column].length = length;
        }
        stored_bytes += row_bytes;
    }
    result->affected_rows = (uint64_t)mysql_affected_rows(mysql);
    return result;
}

static bool run_statement(Job *job, Conn *conn, const char *sql) {
    if (mysql_real_query(conn->mysql, sql, (unsigned long)strlen(sql)) != 0) {
        set_error(job->error, sizeof job->error, mysql_error(conn->mysql));
        return false;
    }
    MYSQL_RES *res = mysql_store_result(conn->mysql);
    if (res) {
        QueryResult *result = collect_result(conn->mysql, res, job->max_rows, job->max_bytes);
        mysql_free_result(res);
        while (mysql_next_result(conn->mysql) == 0) {
            MYSQL_RES *extra = mysql_store_result(conn->mysql);
            if (extra) mysql_free_result(extra);
        }
        if (!result) {
            set_error(job->error, sizeof job->error, "result allocation failed");
            return false;
        }
        job->result = result;
        return true;
    }
    if (mysql_field_count(conn->mysql) != 0 || mysql_errno(conn->mysql) != 0) {
        set_error(job->error, sizeof job->error, mysql_error(conn->mysql));
        return false;
    }
    QueryResult *result = calloc(1, sizeof *result);
    if (!result) {
        set_error(job->error, sizeof job->error, "out of memory");
        return false;
    }
    result->affected_rows = (uint64_t)mysql_affected_rows(conn->mysql);
    result->insert_id = (uint64_t)mysql_insert_id(conn->mysql);
    result->warning_count = mysql_warning_count(conn->mysql);
    const char *info = mysql_info(conn->mysql);
    if (info) copy_string(result->info, sizeof result->info, info, strlen(info));
    while (mysql_next_result(conn->mysql) == 0) {
        MYSQL_RES *extra = mysql_store_result(conn->mysql);
        if (extra) mysql_free_result(extra);
    }
    job->result = result;
    return true;
}

static bool execute_query(Instance *instance, Job *job) {
    Conn *conn = NULL;
    if (!pool_acquire(instance, &conn)) {
        set_error(job->error, sizeof job->error,
                  instance->stats.last_error[0] ? instance->stats.last_error
                                                : "acquire failed");
        return false;
    }
    bool ok = run_statement(job, conn, job->sql);
    pool_release(instance, conn, ok);
    return ok;
}

static bool execute_structured(Instance *instance, Job *job) {
    Conn *conn = NULL;
    if (!pool_acquire(instance, &conn)) {
        set_error(job->error, sizeof job->error,
                  instance->stats.last_error[0] ? instance->stats.last_error
                                                : "acquire failed");
        return false;
    }
    job->sql = build_structured_sql(conn->mysql, job);
    if (!job->sql) {
        set_error(job->error, sizeof job->error, "MYSQL_SQL");
        pool_release(instance, conn, false);
        return false;
    }
    bool ok = run_statement(job, conn, job->sql);
    pool_release(instance, conn, ok);
    return ok;
}

static void execute_job(Instance *instance, Job *job) {
    switch (job->kind) {
    case JOB_QUERY:
        job->ok = execute_query(instance, job);
        break;
    case JOB_INSERT:
    case JOB_UPDATE:
    case JOB_SELECT:
    case JOB_CREATE_TABLE:
        job->ok = execute_structured(instance, job);
        break;
    case JOB_PING: {
        Conn *conn = NULL;
        if (!pool_acquire(instance, &conn)) {
            set_error(job->error, sizeof job->error, instance->stats.last_error[0] ? instance->stats.last_error : "acquire failed");
            job->ok = false;
            break;
        }
        int status = mysql_ping(conn->mysql);
        if (status != 0) set_error(job->error, sizeof job->error, mysql_error(conn->mysql));
        pool_release(instance, conn, status == 0);
        job->ok = status == 0;
        break;
    }
    case JOB_STATS:
        job->stats = instance->stats;
        job->stats.idle = (int)instance->conn_count;
        job->stats.pool_min = instance->config.pool_min;
        job->stats.pool_max = instance->config.pool_max;
        job->ok = true;
        break;
    case JOB_CLOSE:
        pool_close_all(instance);
        job->ok = true;
        break;
    }
}

static void *worker_main(void *argument) {
    Instance *instance = argument;
    mysql_thread_init();
    pool_ensure_min(instance);
    pthread_mutex_lock(&instance->worker.lock);
    while (!instance->worker.stop) {
        while (!instance->worker.head && !instance->worker.stop)
            pthread_cond_wait(&instance->worker.cv, &instance->worker.lock);
        if (instance->worker.stop) break;
        Job *job = instance->worker.head;
        instance->worker.head = job->next;
        if (!instance->worker.head) instance->worker.tail = NULL;
        pthread_mutex_unlock(&instance->worker.lock);
        if (!job->cancelled) execute_job(instance, job);
        job_finish(job);
        pthread_mutex_lock(&instance->worker.lock);
    }
    pthread_mutex_unlock(&instance->worker.lock);
    mysql_thread_end();
    return NULL;
}

static bool worker_start(Instance *instance) {
    if (instance->worker.started) return true;
    pthread_mutex_init(&instance->worker.lock, NULL);
    pthread_cond_init(&instance->worker.cv, NULL);
    instance->worker.stop = false;
    if (pthread_create(&instance->worker.thread, NULL, worker_main, instance) != 0)
        return false;
    instance->worker.started = true;
    return true;
}

static void worker_stop(Instance *instance) {
    if (!instance->worker.started) return;
    pthread_mutex_lock(&instance->worker.lock);
    instance->worker.stop = true;
    pthread_cond_broadcast(&instance->worker.cv);
    while (instance->worker.head) {
        Job *job = instance->worker.head;
        instance->worker.head = job->next;
        set_error(job->error, sizeof job->error, "module stopping");
        job_finish(job);
    }
    pthread_mutex_unlock(&instance->worker.lock);
    pthread_join(instance->worker.thread, NULL);
    pthread_cond_destroy(&instance->worker.cv);
    pthread_mutex_destroy(&instance->worker.lock);
    instance->worker.started = false;
}

static void enqueue(Instance *instance, Job *job) {
    pthread_mutex_lock(&instance->worker.lock);
    job->next = NULL;
    if (instance->worker.tail) instance->worker.tail->next = job;
    else instance->worker.head = job;
    instance->worker.tail = job;
    pthread_cond_signal(&instance->worker.cv);
    pthread_mutex_unlock(&instance->worker.lock);
}

static void push_result(const WsNativeHostV1 *host, WsNativeCall *call, QueryResult *result) {
    host->new_table(call);
    int table = host->top(call);
    if (result->has_rows) {
        host->new_table(call);
        int rows = host->top(call);
        for (size_t row = 0; row < result->row_count; ++row) {
            host->new_table(call);
            int map = host->top(call);
            for (size_t column = 0; column < result->column_count; ++column) {
                Cell *cell = &result->rows[row].cells[column];
                if (cell->is_null) host->push_nil(call);
                else host->push_string(call, cell->data, cell->length);
                host->set_field(call, map, result->columns[column]);
            }
            host->set_index(call, rows, (int64_t)(row + 1));
        }
        host->set_field(call, table, "rows");
        host->new_table(call);
        int columns = host->top(call);
        for (size_t column = 0; column < result->column_count; ++column) {
            host->push_string(call, result->columns[column], strlen(result->columns[column]));
            host->set_index(call, columns, (int64_t)(column + 1));
        }
        host->set_field(call, table, "columns");
        host->push_integer(call, (int64_t)result->row_count);
        host->set_field(call, table, "affected_rows");
        host->push_integer(call, 0); host->set_field(call, table, "insert_id");
        host->push_integer(call, 0); host->set_field(call, table, "warning_count");
        host->push_boolean(call, result->truncated ? 1 : 0);
        host->set_field(call, table, "truncated");
    } else {
        host->push_integer(call, (int64_t)result->affected_rows);
        host->set_field(call, table, "affected_rows");
        host->push_integer(call, (int64_t)result->insert_id);
        host->set_field(call, table, "insert_id");
        host->push_integer(call, (int64_t)result->warning_count);
        host->set_field(call, table, "warning_count");
        if (result->info[0]) host->push_string(call, result->info, strlen(result->info));
        else host->push_nil(call);
        host->set_field(call, table, "info");
    }
}

static int poll_job(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    Job *job = (Job *)context;
    if (!job) return host->error(call, "MYSQL_JOB");
    if (status != WS_NATIVE_OK) {
        job_release(job);
        return host->error(call, "MYSQL_WAIT");
    }
    pthread_mutex_lock(&job->lock);
    bool done = job->done;
    bool cancelled = job->cancelled;
    bool ok = job->ok;
    pthread_mutex_unlock(&job->lock);
    if (cancelled) {
        job_release(job);
        return host->error(call, "MYSQL_CANCELLED");
    }
    if (!done) {
        host->push_integer(call, 1);
        return host->invoke(call, "ws.module", "sleep", 1, poll_job, job_cancel, context);
    }
    if (!ok) {
        host->push_nil(call);
        host->push_string(call, job->error, strlen(job->error));
        job_release(job);
        return 2;
    }
    if ((job->kind == JOB_QUERY || job->kind == JOB_INSERT ||
         job->kind == JOB_UPDATE || job->kind == JOB_SELECT ||
         job->kind == JOB_CREATE_TABLE) && job->result) {
        push_result(host, call, job->result);
        job_release(job);
        return 1;
    }
    if (job->kind == JOB_PING || job->kind == JOB_CLOSE) {
        host->push_boolean(call, 1);
        job_release(job);
        return 1;
    }
    /* JOB_STATS */
    host->new_table(call);
    int table = host->top(call);
    host->push_integer(call, job->stats.created); host->set_field(call, table, "created");
    host->push_integer(call, job->stats.closed); host->set_field(call, table, "closed");
    host->push_integer(call, job->stats.idle); host->set_field(call, table, "idle");
    host->push_integer(call, job->stats.in_use); host->set_field(call, table, "in_use");
    host->push_integer(call, job->stats.failures); host->set_field(call, table, "failures");
    host->push_integer(call, job->stats.reconnects); host->set_field(call, table, "reconnects");
    host->push_integer(call, job->stats.pool_min); host->set_field(call, table, "pool_min");
    host->push_integer(call, job->stats.pool_max); host->set_field(call, table, "pool_max");
    if (job->stats.last_error[0]) host->push_string(call, job->stats.last_error, strlen(job->stats.last_error));
    else host->push_nil(call);
    host->set_field(call, table, "last_error");
    job_release(job);
    return 1;
}


static bool table_name_valid(const char *name, size_t length) {
    if (!name || !length || length > 129 || memchr(name, 0, length)) return false;
    const char *dot = memchr(name, '.', length);
    if (!dot) return identifier_valid(name, length);
    size_t left = (size_t)(dot - name), right = length - left - 1;
    return left && right && !memchr(dot + 1, '.', right) &&
           identifier_valid(name, left) && identifier_valid(dot + 1, right);
}

static bool copy_bytes_at(const WsNativeHostV1 *host, WsNativeCall *call, int index,
                          char **out, size_t *out_length) {
    if (host->kind(call, index) != WS_NATIVE_STRING) return false;
    size_t length = 0;
    const char *value = host->get_string(call, index, &length);
    char *copy = malloc(length ? length + 1 : 1);
    if (!copy) return false;
    if (length) memcpy(copy, value, length);
    copy[length] = 0;
    *out = copy;
    if (out_length) *out_length = length;
    return true;
}

static bool copy_identifier_at(const WsNativeHostV1 *host, WsNativeCall *call,
                               int index, char **out) {
    if (host->kind(call, index) != WS_NATIVE_STRING) return false;
    size_t length = 0;
    const char *value = host->get_string(call, index, &length);
    if (!identifier_valid(value, length)) return false;
    return copy_bytes_at(host, call, index, out, NULL);
}

static bool copy_table_at(const WsNativeHostV1 *host, WsNativeCall *call,
                          int index, char **out) {
    if (host->kind(call, index) != WS_NATIVE_STRING) return false;
    size_t length = 0;
    const char *value = host->get_string(call, index, &length);
    if (!table_name_valid(value, length)) return false;
    return copy_bytes_at(host, call, index, out, NULL);
}

static bool apply_value_type(const WsNativeHostV1 *host, WsNativeCall *call,
                             int index, const char *type, bool has_type,
                             ColumnValue *out) {
    enum WsNativeValueKind actual = host->kind(call, index);
    if (has_type) {
        if (!strcasecmp(type, "null")) {
            out->kind = VALUE_NULL;
            return true;
        }
        if (!strcasecmp(type, "blob") || !strcasecmp(type, "binary")) {
            if (actual != WS_NATIVE_STRING) return false;
            if (!copy_bytes_at(host, call, index, &out->data, &out->length)) return false;
            out->kind = VALUE_BLOB;
            return true;
        }
        if (!strcasecmp(type, "string") || !strcasecmp(type, "text")) {
            if (actual != WS_NATIVE_STRING) return false;
            if (!copy_bytes_at(host, call, index, &out->data, &out->length)) return false;
            out->kind = VALUE_STRING;
            return true;
        }
        if (!strcasecmp(type, "integer") || !strcasecmp(type, "int")) {
            if (actual != WS_NATIVE_INTEGER) return false;
            out->integer = host->get_integer(call, index);
            out->kind = VALUE_INTEGER;
            return true;
        }
        if (!strcasecmp(type, "number")) {
            if (actual != WS_NATIVE_NUMBER && actual != WS_NATIVE_INTEGER) return false;
            out->number = host->get_number(call, index);
            out->kind = VALUE_NUMBER;
            return true;
        }
        if (!strcasecmp(type, "boolean") || !strcasecmp(type, "bool")) {
            if (actual != WS_NATIVE_BOOLEAN) return false;
            out->integer = host->get_boolean(call, index) ? 1 : 0;
            out->kind = VALUE_INTEGER;
            return true;
        }
        return false;
    }
    switch (actual) {
    case WS_NATIVE_STRING:
        if (!copy_bytes_at(host, call, index, &out->data, &out->length)) return false;
        out->kind = VALUE_STRING;
        return true;
    case WS_NATIVE_INTEGER:
        out->integer = host->get_integer(call, index);
        out->kind = VALUE_INTEGER;
        return true;
    case WS_NATIVE_NUMBER:
        out->number = host->get_number(call, index);
        out->kind = VALUE_NUMBER;
        return true;
    case WS_NATIVE_BOOLEAN:
        out->integer = host->get_boolean(call, index) ? 1 : 0;
        out->kind = VALUE_INTEGER;
        return true;
    default:
        return false;
    }
}

static bool read_value_at(const WsNativeHostV1 *host, WsNativeCall *call,
                          int index, ColumnValue *out) {
    int top = host->top(call);
    if (host->kind(call, index) != WS_NATIVE_TABLE) {
        if (!apply_value_type(host, call, index, NULL, false, out)) return false;
        return true;
    }
    char type[16] = {0};
    bool has_type = false;
    host->get_field(call, index, "type");
    if (host->kind(call, -1) == WS_NATIVE_STRING) {
        size_t length = 0;
        const char *value = host->get_string(call, -1, &length);
        if (!length || length >= sizeof type) {
            host->set_top(call, top);
            return false;
        }
        memcpy(type, value, length);
        type[length] = 0;
        has_type = true;
    } else if (host->kind(call, -1) != WS_NATIVE_NIL) {
        host->set_top(call, top);
        return false;
    }
    host->set_top(call, top);
    host->get_field(call, index, "value");
    bool ok = apply_value_type(host, call, host->top(call), type, has_type, out);
    host->set_top(call, top);
    if (!ok) free_value(out);
    return ok;
}

static bool read_column_value_record(const WsNativeHostV1 *host, WsNativeCall *call,
                                     int record, ColumnValue *out) {
    int top = host->top(call);
    host->get_field(call, record, "column");
    if (!copy_identifier_at(host, call, host->top(call), &out->column)) {
        host->set_top(call, top);
        return false;
    }
    host->set_top(call, top);
    host->get_field(call, record, "type");
    char type[16] = {0};
    bool has_type = false;
    if (host->kind(call, -1) == WS_NATIVE_STRING) {
        size_t length = 0;
        const char *value = host->get_string(call, -1, &length);
        if (!length || length >= sizeof type) {
            host->set_top(call, top);
            free_value(out);
            return false;
        }
        memcpy(type, value, length);
        type[length] = 0;
        has_type = true;
    } else if (host->kind(call, -1) != WS_NATIVE_NIL) {
        host->set_top(call, top);
        free_value(out);
        return false;
    }
    host->set_top(call, top);
    host->get_field(call, record, "value");
    bool ok = apply_value_type(host, call, host->top(call), type, has_type, out);
    host->set_top(call, top);
    if (!ok) free_value(out);
    return ok;
}

static bool read_value_records(const WsNativeHostV1 *host, WsNativeCall *call,
                               int index, ColumnValue **out, size_t *out_count) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (!count || count > 256) return false;
    ColumnValue *values = calloc(count, sizeof *values);
    if (!values) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        int record = host->top(call);
        if (host->kind(call, record) != WS_NATIVE_TABLE ||
            !read_column_value_record(host, call, record, &values[item])) {
            host->set_top(call, base);
            free_values(values, count);
            return false;
        }
        host->set_top(call, base);
    }
    for (size_t left = 0; left < count; ++left)
        for (size_t right = left + 1; right < count; ++right)
            if (!strcmp(values[left].column, values[right].column)) {
                free_values(values, count);
                return false;
            }
    *out = values;
    *out_count = count;
    return true;
}

static bool read_optional_columns(const WsNativeHostV1 *host, WsNativeCall *call,
                                  int index, char ***out, size_t *out_count) {
    if (host->kind(call, index) == WS_NATIVE_NIL) {
        *out = NULL;
        *out_count = 0;
        return true;
    }
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (count > 256) return false;
    char **columns = calloc(count ? count : 1, sizeof *columns);
    if (!columns) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        if (!copy_identifier_at(host, call, host->top(call), &columns[item])) {
            host->set_top(call, base);
            for (size_t free_index = 0; free_index < count; ++free_index) free(columns[free_index]);
            free(columns);
            return false;
        }
        host->set_top(call, base);
    }
    *out = columns;
    *out_count = count;
    return true;
}

static void read_query_bounds(const WsNativeHostV1 *host, WsNativeCall *call,
                              int index, Job *job) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return;
    int base = host->top(call);
    host->get_field(call, index, "max_rows");
    if (host->kind(call, -1) == WS_NATIVE_INTEGER) {
        int64_t value = host->get_integer(call, -1);
        if (value >= 1 && value <= 10000) job->max_rows = (size_t)value;
    }
    host->set_top(call, base);
    host->get_field(call, index, "max_bytes");
    if (host->kind(call, -1) == WS_NATIVE_INTEGER) {
        int64_t value = host->get_integer(call, -1);
        if (value >= 1024 && value <= 16 * 1024 * 1024) job->max_bytes = (size_t)value;
    }
    host->set_top(call, base);
}

static bool read_bool_field(const WsNativeHostV1 *host, WsNativeCall *call,
                            int table, const char *key, bool *value) {
    int top = host->top(call);
    host->get_field(call, table, key);
    bool found = host->kind(call, -1) == WS_NATIVE_BOOLEAN;
    if (found) *value = host->get_boolean(call, -1) != 0;
    host->set_top(call, top);
    return found;
}

static bool read_definitions(const WsNativeHostV1 *host, WsNativeCall *call,
                             int index, ColumnDef **out, size_t *out_count) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (!count || count > 256) return false;
    ColumnDef *definitions = calloc(count, sizeof *definitions);
    if (!definitions) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        int record = host->top(call);
        if (host->kind(call, record) != WS_NATIVE_TABLE) {
            host->set_top(call, base);
            free_definitions(definitions, count);
            return false;
        }
        ColumnDef *definition = &definitions[item];
        host->get_field(call, record, "name");
        if (!copy_identifier_at(host, call, host->top(call), &definition->name)) {
            host->set_top(call, base);
            free_definitions(definitions, count);
            return false;
        }
        host->set_top(call, record);
        host->get_field(call, record, "type");
        size_t type_length = 0;
        if (!copy_bytes_at(host, call, host->top(call), &definition->type, &type_length) ||
            !valid_column_type(definition->type, type_length)) {
            host->set_top(call, base);
            free_definitions(definitions, count);
            return false;
        }
        host->set_top(call, record);
        bool null_allowed = true;
        read_bool_field(host, call, record, "null", &null_allowed);
        bool not_null = false;
        if (read_bool_field(host, call, record, "not_null", &not_null) && not_null)
            null_allowed = false;
        definition->not_null = !null_allowed;
        read_bool_field(host, call, record, "primary", &definition->primary);
        read_bool_field(host, call, record, "auto_increment", &definition->auto_increment);
        read_bool_field(host, call, record, "unique", &definition->unique);
        host->get_field(call, record, "default");
        if (host->kind(call, -1) != WS_NATIVE_NIL) {
            int value_index = host->top(call);
            if (!read_value_at(host, call, value_index, &definition->default_value)) {
                host->set_top(call, base);
                free_definitions(definitions, count);
                return false;
            }
            definition->has_default = true;
        }
        host->set_top(call, base);
    }
    for (size_t left = 0; left < count; ++left)
        for (size_t right = left + 1; right < count; ++right)
            if (!strcmp(definitions[left].name, definitions[right].name)) {
                free_definitions(definitions, count);
                return false;
            }
    *out = definitions;
    *out_count = count;
    return true;
}

static int start_job(const WsNativeHostV1 *host, WsNativeCall *call, Job *job) {
    Instance *instance = host->instance(call);
    enqueue(instance, job);
    host->set_top(call, 0);
    host->push_integer(call, 1);
    return host->invoke(call, "ws.module", "sleep", 1, poll_job, job_cancel,
                        (uintptr_t)job);
}

static void job_discard(Job *job) {
    if (!job) return;
    job->refs = 1;
    job_release(job);
}

static int sql_argument_error(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_nil(call);
    host->push_string(call, "MYSQL_ARGUMENT", 14);
    return 2;
}

static int submit(const WsNativeHostV1 *host, WsNativeCall *call, enum JobKind kind) {
    char *sql = NULL;
    if (kind == JOB_QUERY) {
        if (host->top(call) < 1 || host->kind(call, 1) != WS_NATIVE_STRING)
            return sql_argument_error(host, call);
        size_t length = 0;
        const char *value = host->get_string(call, 1, &length);
        if (!value || !length) return sql_argument_error(host, call);
        sql = malloc(length + 1);
        if (!sql) return host->error(call, "out of memory");
        memcpy(sql, value, length);
        sql[length] = 0;
    }
    Job *job = job_new(kind, sql);
    free(sql);
    if (!job) return host->error(call, "out of memory");
    if (kind == JOB_QUERY && host->top(call) >= 2 &&
        host->kind(call, 2) == WS_NATIVE_TABLE)
        read_query_bounds(host, call, 2, job);
    return start_job(host, call, job);
}

static int submit_insert(const WsNativeHostV1 *host, WsNativeCall *call) {
    Job *job = job_new(JOB_INSERT, NULL);
    if (!job) return host->error(call, "out of memory");
    if (host->top(call) < 2 || !copy_table_at(host, call, 1, &job->table) ||
        !read_value_records(host, call, 2, &job->values, &job->value_count)) {
        job_discard(job);
        return sql_argument_error(host, call);
    }
    return start_job(host, call, job);
}

static int submit_update(const WsNativeHostV1 *host, WsNativeCall *call) {
    Job *job = job_new(JOB_UPDATE, NULL);
    if (!job) return host->error(call, "out of memory");
    if (host->top(call) < 3 || !copy_table_at(host, call, 1, &job->table) ||
        !read_value_records(host, call, 2, &job->values, &job->value_count) ||
        !read_value_records(host, call, 3, &job->where, &job->where_count) ||
        !job->where_count) {
        job_discard(job);
        return sql_argument_error(host, call);
    }
    return start_job(host, call, job);
}

static int submit_select(const WsNativeHostV1 *host, WsNativeCall *call) {
    Job *job = job_new(JOB_SELECT, NULL);
    if (!job) return host->error(call, "out of memory");
    bool ok = host->top(call) >= 1 && copy_table_at(host, call, 1, &job->table) &&
              read_optional_columns(host, call, 2, &job->columns, &job->column_count);
    if (ok) {
        enum WsNativeValueKind kind = host->kind(call, 3);
        if (kind == WS_NATIVE_TABLE && host->length(call, 3) == 0) {
            /* An explicit empty condition array means no WHERE clause. */
        } else if (kind == WS_NATIVE_TABLE)
            ok = read_value_records(host, call, 3, &job->where, &job->where_count);
        else if (kind != WS_NATIVE_NIL)
            ok = false;
    }
    if (ok && host->top(call) >= 4) read_query_bounds(host, call, 4, job);
    if (!ok) {
        job_discard(job);
        return sql_argument_error(host, call);
    }
    return start_job(host, call, job);
}

static int submit_create_table(const WsNativeHostV1 *host, WsNativeCall *call) {
    Job *job = job_new(JOB_CREATE_TABLE, NULL);
    if (!job) return host->error(call, "out of memory");
    bool ok = host->top(call) >= 2 && copy_table_at(host, call, 1, &job->table) &&
              read_definitions(host, call, 2, &job->definitions, &job->definition_count);
    if (ok) {
        enum WsNativeValueKind kind = host->top(call) >= 3 ? host->kind(call, 3)
                                                           : WS_NATIVE_NIL;
        if (kind == WS_NATIVE_TABLE) {
            bool value = false;
            if (read_bool_field(host, call, 3, "if_not_exists", &value))
                job->if_not_exists = value;
        } else if (kind != WS_NATIVE_NIL) {
            ok = false;
        }
    }
    if (!ok) {
        job_discard(job);
        return sql_argument_error(host, call);
    }
    return start_job(host, call, job);
}

static int query(const WsNativeHostV1 *host, WsNativeCall *call) { return submit(host, call, JOB_QUERY); }
static int execute(const WsNativeHostV1 *host, WsNativeCall *call) { return submit(host, call, JOB_QUERY); }
static int insert_rows(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_insert(host, call); }
static int update_rows(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_update(host, call); }
static int select_rows(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_select(host, call); }
static int create_table(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_create_table(host, call); }
static int ping(const WsNativeHostV1 *host, WsNativeCall *call) { return submit(host, call, JOB_PING); }
static int stats(const WsNativeHostV1 *host, WsNativeCall *call) { return submit(host, call, JOB_STATS); }
static int close_pool(const WsNativeHostV1 *host, WsNativeCall *call) { return submit(host, call, JOB_CLOSE); }

static void read_config_values(const WsNativeHostV1 *host, WsNativeCall *call, Instance *instance, int table) {
    Config *config = &instance->config;
    string_option(host, call, table, "host", config->host, sizeof config->host);
    string_option(host, call, table, "user", config->user, sizeof config->user);
    string_option(host, call, table, "password", config->password, sizeof config->password);
    string_option(host, call, table, "database", config->database, sizeof config->database);
    string_option(host, call, table, "charset", config->charset, sizeof config->charset);
    int port = 3306;
    integer_option(host, call, table, "port", 1, 65535, &port);
    config->port = port;
    integer_option(host, call, table, "connect_timeout_ms", 1, 3600000, &config->connect_timeout_ms);
    integer_option(host, call, table, "io_timeout_ms", 1, 3600000, &config->io_timeout_ms);
    integer_option(host, call, table, "pool_min", 0, 1024, &config->pool_min);
    integer_option(host, call, table, "pool_max", 1, 1024, &config->pool_max);
    integer_option(host, call, table, "pool_acquire_timeout_ms", 0, 3600000, &config->pool_acquire_timeout_ms);
    integer_option(host, call, table, "pool_idle_timeout_ms", 0, 86400000, &config->pool_idle_timeout_ms);
    integer_option(host, call, table, "pool_max_lifetime_ms", 0, 86400000, &config->pool_max_lifetime_ms);
    integer_option(host, call, table, "pool_validate_interval_ms", 0, 3600000, &config->pool_validate_interval_ms);
    integer_option(host, call, table, "pool_max_connect_attempts", 1, 10, &config->pool_max_connect_attempts);
    integer_option(host, call, table, "pool_connect_backoff_ms", 0, 60000, &config->pool_connect_backoff_ms);
    integer_option(host, call, table, "pool_connect_backoff_max_ms", 0, 60000, &config->pool_connect_backoff_max_ms);
    boolean_option(host, call, table, "pool_reset_on_release", &config->pool_reset_on_release);
    boolean_option(host, call, table, "ssl_enforce", &config->ssl_enforce);
    boolean_option(host, call, table, "ssl_verify", &config->ssl_verify);
}

static int config_ready(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    InitContext *init = (InitContext *)context;
    Instance *instance = init->instance;
    if (status != WS_NATIVE_OK) {
        free(init);
        return host->error(call, "MYSQL_CONF");
    }
    int top = host->top(call);
    bool ok = false;
    if (top >= 1 && host->kind(call, 1) == WS_NATIVE_BOOLEAN) ok = host->get_boolean(call, 1) != 0;
    if (!ok) {
        const char *problem = "";
        size_t length = 0;
        if (top >= 2 && host->kind(call, 2) == WS_NATIVE_STRING) problem = host->get_string(call, 2, &length);
        if (!(length >= 22 && !memcmp(problem, "CONF_SECTION_NOT_FOUND", 22))) {
            host->unref(call, init->config_ref);
            free(init);
            return host->error(call, "MYSQL_CONF");
        }
    }
    host->push_ref(call, init->config_ref);
    int table = host->top(call);
    read_config_values(host, call, instance, table);
    /* section is the init selector, not a field the INI can rewrite. */
    copy_string(instance->config.section, sizeof instance->config.section,
                init->section, strlen(init->section));
    bool pool_valid = instance->config.pool_min <= instance->config.pool_max;
    host->unref(call, init->config_ref);
    host->set_top(call, 0);
    free(init);
    if (!pool_valid) return host->error(call, "MYSQL_CONFIG");
    if (!worker_start(instance)) return host->error(call, "MYSQL_WORKER");
    instance->initialized = true;
    return 0;
}

static void config_cancel(void *native, uintptr_t context) {
    (void)native;
    free((InitContext *)context);
}

static int initialize(const WsNativeHostV1 *host, WsNativeCall *call) {
    Instance *instance = host->instance(call);
    char section[64] = "mysql";
    int top = host->top(call);
    if (top >= 1 && host->kind(call, 1) == WS_NATIVE_TABLE) {
        host->get_field(call, 1, "section");
        if (host->kind(call, -1) == WS_NATIVE_STRING) {
            size_t length = 0;
            const char *value = host->get_string(call, -1, &length);
            if (!length || length >= sizeof section || memchr(value, 0, length)) {
                host->set_top(call, 1);
                return host->error(call, "MYSQL_CONFIG");
            }
            copy_string(section, sizeof section, value, length);
        }
        host->set_top(call, 1);
    }
    host->set_top(call, 0);
    host->push_string(call, section, strlen(section));
    host->new_table(call);
    int table = host->top(call);
    defaults(host, call, table);
    InitContext *context = calloc(1, sizeof *context);
    if (!context) return host->error(call, "out of memory");
    context->instance = instance;
    copy_string(context->section, sizeof context->section, section, strlen(section));
    context->config_ref = host->ref(call, table);
    return host->invoke(call, "ws.conf", "load_section", 2, config_ready, config_cancel, (uintptr_t)context);
}

static int create(const WsNativeHostV1 *host, const WsNativeInstanceV1 *identity,
                  void **instance, char *error, size_t capacity) {
    (void)identity;
    *instance = NULL;
    if (!host || host->abi_version != WS_NATIVE_ABI_V1 || host->struct_size < sizeof *host) {
        if (capacity) snprintf(error, capacity, "unsupported WS host ABI");
        return 0;
    }
    Instance *value = calloc(1, sizeof *value);
    if (!value) {
        if (capacity) snprintf(error, capacity, "mysql allocation failed");
        return 0;
    }
    value->config.port = 3306;
    value->config.connect_timeout_ms = 5000;
    value->config.io_timeout_ms = 30000;
    value->config.pool_max = 8;
    value->config.pool_acquire_timeout_ms = 5000;
    value->config.pool_idle_timeout_ms = 60000;
    value->config.pool_max_lifetime_ms = 300000;
    value->config.pool_validate_interval_ms = 30000;
    value->config.pool_max_connect_attempts = 3;
    value->config.pool_connect_backoff_ms = 50;
    value->config.pool_connect_backoff_max_ms = 2000;
    value->config.pool_reset_on_release = true;
    value->config.ssl_enforce = false;
    value->config.ssl_verify = false;
    copy_string(value->config.host, sizeof value->config.host, "127.0.0.1", 9);
    copy_string(value->config.user, sizeof value->config.user, "root", 4);
    copy_string(value->config.charset, sizeof value->config.charset, "utf8mb4", 7);
    copy_string(value->config.section, sizeof value->config.section, "mysql", 5);
    *instance = value;
    return 1;
}

static void destroy(const WsNativeHostV1 *host, void *instance) {
    (void)host;
    Instance *value = instance;
    if (!value) return;
    worker_stop(value);
    pool_close_all(value);
    free(value->conns);
    free(value);
}
static int get_config(const WsNativeHostV1 *host, WsNativeCall *call) {
    Instance *instance = host->instance(call);
    Config *config = &instance->config;
    host->new_table(call);
    int table = host->top(call);
    host->push_string(call, config->host, strlen(config->host)); host->set_field(call, table, "host");
    host->push_integer(call, config->port); host->set_field(call, table, "port");
    host->push_string(call, config->user, strlen(config->user)); host->set_field(call, table, "user");
    host->push_string(call, config->database, strlen(config->database)); host->set_field(call, table, "database");
    host->push_string(call, config->charset, strlen(config->charset)); host->set_field(call, table, "charset");
    host->push_string(call, config->section, strlen(config->section)); host->set_field(call, table, "section");
    host->push_boolean(call, config->password[0] ? 1 : 0); host->set_field(call, table, "has_password");
    host->push_integer(call, config->pool_min); host->set_field(call, table, "pool_min");
    host->push_integer(call, config->pool_max); host->set_field(call, table, "pool_max");
    host->push_integer(call, config->pool_idle_timeout_ms); host->set_field(call, table, "pool_idle_timeout_ms");
    host->push_integer(call, config->pool_max_lifetime_ms); host->set_field(call, table, "pool_max_lifetime_ms");
    host->push_integer(call, config->pool_validate_interval_ms); host->set_field(call, table, "pool_validate_interval_ms");
    host->push_boolean(call, config->pool_reset_on_release ? 1 : 0); host->set_field(call, table, "pool_reset_on_release");
    return 1;
}

static int configure(const WsNativeHostV1 *host, WsNativeCall *call) {
    Instance *instance = host->instance(call);
    if (host->top(call) < 1 || host->kind(call, 1) != WS_NATIVE_TABLE)
        { host->push_nil(call); host->push_string(call, "MYSQL_CONFIG", 12); return 2; }
    Config next = instance->config;
    bool ok = override_string(host, call, 1, "section", next.section, sizeof next.section) &&
              override_string(host, call, 1, "host", next.host, sizeof next.host) &&
              override_string(host, call, 1, "user", next.user, sizeof next.user) &&
              override_string(host, call, 1, "password", next.password, sizeof next.password) &&
              override_string(host, call, 1, "database", next.database, sizeof next.database) &&
              override_string(host, call, 1, "charset", next.charset, sizeof next.charset) &&
              override_integer(host, call, 1, "port", 1, 65535, &next.port) &&
              override_integer(host, call, 1, "connect_timeout_ms", 1, 3600000, &next.connect_timeout_ms) &&
              override_integer(host, call, 1, "io_timeout_ms", 1, 3600000, &next.io_timeout_ms) &&
              override_integer(host, call, 1, "pool_min", 0, 1024, &next.pool_min) &&
              override_integer(host, call, 1, "pool_max", 1, 1024, &next.pool_max) &&
              override_integer(host, call, 1, "pool_acquire_timeout_ms", 0, 3600000, &next.pool_acquire_timeout_ms) &&
              override_integer(host, call, 1, "pool_idle_timeout_ms", 0, 86400000, &next.pool_idle_timeout_ms) &&
              override_integer(host, call, 1, "pool_max_lifetime_ms", 0, 86400000, &next.pool_max_lifetime_ms) &&
              override_integer(host, call, 1, "pool_validate_interval_ms", 0, 3600000, &next.pool_validate_interval_ms) &&
              override_integer(host, call, 1, "pool_max_connect_attempts", 1, 10, &next.pool_max_connect_attempts) &&
              override_integer(host, call, 1, "pool_connect_backoff_ms", 0, 60000, &next.pool_connect_backoff_ms) &&
              override_integer(host, call, 1, "pool_connect_backoff_max_ms", 0, 60000, &next.pool_connect_backoff_max_ms) &&
              override_boolean(host, call, 1, "pool_reset_on_release", &next.pool_reset_on_release) &&
              override_boolean(host, call, 1, "ssl_enforce", &next.ssl_enforce) &&
              override_boolean(host, call, 1, "ssl_verify", &next.ssl_verify);
    if (!ok || !next.host[0] || !next.user[0] || next.pool_max < 1 ||
        next.pool_min > next.pool_max) {
        host->push_nil(call);
        host->push_string(call, "MYSQL_CONFIG", 12);
        return 2;
    }
    /* The section is read only during init; configure must not pretend it
     * switched the source of the already loaded values. */
    if (strcmp(next.section, instance->config.section)) {
        host->push_nil(call);
        host->push_string(call, "MYSQL_SECTION", 13);
        return 2;
    }
    worker_stop(instance);
    pool_close_all(instance);
    instance->config = next;
    memset(&instance->stats, 0, sizeof instance->stats);
    if (!worker_start(instance)) {
        host->push_nil(call);
        host->push_string(call, "MYSQL_WORKER", 12);
        return 2;
    }
    host->push_boolean(call, 1);
    return 1;
}


static const WsNativeFieldV1 config_parameter[] = {
    {"config", "any", "Connection and pool overrides."},
};
static const WsNativeFieldV1 config_returns[] = {
    {"ok", "boolean?", "True on success."},
    {"error", "string?", "Error or nil."},
};
static const WsNativeFieldV1 sql_parameter[] = {
    {"sql", "string", "Single SQL statement."},
    {"options", "any?", "Optional max_rows/max_bytes bounds."},
};
static const WsNativeFieldV1 query_returns[] = {
    {"result", "any?", "Rows/OK fields or nil."},
    {"error", "string?", "Error message or nil."},
};
static const WsNativeFieldV1 insert_parameter[] = {
    {"table", "string", "Target table; checked and quoted as an identifier."},
    {"values", "any", "Sequence of {column=, value=, type?} records; strings are literal values."},
};
static const WsNativeFieldV1 update_parameter[] = {
    {"table", "string", "Target table; checked and quoted as an identifier."},
    {"values", "any", "Sequence of {column=, value=, type?} records to assign."},
    {"conditions", "any", "Non-empty sequence of equality conditions; ANDed."},
};
static const WsNativeFieldV1 select_parameter[] = {
    {"table", "string", "Target table; checked and quoted as an identifier."},
    {"columns", "any?", "Optional array of column names; nil/empty means *."},
    {"conditions", "any?", "Optional sequence of equality conditions; ANDed."},
    {"options", "any?", "Optional max_rows/max_bytes bounds."},
};
static const WsNativeFieldV1 create_table_parameter[] = {
    {"table", "string", "New table name; checked and quoted as an identifier."},
    {"columns", "any", "Array of {name=, type=, null?, primary?, auto_increment?, unique?, default?}."},
    {"options", "any?", "Optional {if_not_exists=true}."},
};
static const WsNativeFieldV1 no_parameters[] = {0};
static const WsNativeFieldV1 bool_return[] = {{"ok", "boolean", "Operation succeeded."}};
static const WsNativeFieldV1 any_return[] = {{"value", "any", "Operation result."}};
static const WsNativeMethodV1 methods[] = {
    {"config", "Read the current non-secret connection and pool settings.", NULL, 0, any_return, 1, get_config},
    {"configure", "Replace connection settings and restart the worker.", config_parameter, 1, config_returns, 2, configure},
    {"query", "Run one raw SQL statement with bounded result size.", sql_parameter, 2, query_returns, 2, query},
    {"execute", "Run one raw SQL statement with bounded result size.", sql_parameter, 2, query_returns, 2, execute},
    {"insert", "Insert one row using field/value parameters.", insert_parameter, 2, query_returns, 2, insert_rows},
    {"update", "Update rows using field/value parameters and equality conditions.", update_parameter, 3, query_returns, 2, update_rows},
    {"select", "Select rows using quoted identifiers and parameterized equality conditions.", select_parameter, 4, query_returns, 2, select_rows},
    {"create_table", "Create a table from a validated column definition array.", create_table_parameter, 3, query_returns, 2, create_table},
    {"ping", "Check one pooled connection.", no_parameters, 0, bool_return, 1, ping},
    {"stats", "Read pool counters.", no_parameters, 0, any_return, 1, stats},
    {"close", "Close idle connections.", no_parameters, 0, bool_return, 1, close_pool},
};
static const WsNativeModuleV1 descriptor = {
    .abi_version=WS_NATIVE_ABI_V1, .struct_size=sizeof(WsNativeModuleV1),
    .name="ws.mysql", .version="1.0.0", .description="MySQL pool and MariaDB Connector/C worker.",
    .methods=methods, .method_count=sizeof methods / sizeof methods[0],
    .create=create, .init=initialize, .destroy=destroy,
};
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void) { return &descriptor; }
