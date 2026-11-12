/* Redis native module: per-instance pool, worker thread and libvalkey. */
#include "native/ws_native.h"

#include <valkey/valkey.h>
#include <valkey/cluster.h>

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define REDIS_TEXT_MAX 512
#define REDIS_ERROR_MAX 512

typedef struct Config {
    char host[256], username[256], password[256], section[64], mode[32], initial_nodes[2048];
    int port, database, protocol;
    int connect_timeout_ms, io_timeout_ms;
    int pool_max, pool_acquire_timeout_ms, pool_idle_timeout_ms;
    int pool_max_lifetime_ms, pool_validate_interval_ms;
    int pool_max_connect_attempts, pool_connect_backoff_ms, pool_connect_backoff_max_ms;
    bool pool_reset_on_release;
} Config;

typedef struct Conn {
    valkeyContext *context;
    uint64_t created_ms, last_used_ms;
} Conn;

typedef struct Stats {
    int created, closed, idle, in_use, failures, reconnects;
    char last_error[REDIS_ERROR_MAX];
} Stats;

enum JobKind { JOB_COMMAND, JOB_PING, JOB_STATS, JOB_CLOSE };
enum ReplyShape { REPLY_RAW, REPLY_BOOL, REPLY_NUMBER, REPLY_HASH_PAIRS,
                  REPLY_HGET_TTL, REPLY_HASH_PAIRS_TTL };
enum TtlMode { TTL_NONE, TTL_GET, TTL_HGET, TTL_HGETALL, TTL_HSET };
enum TtlUnit { TTL_SECONDS, TTL_MILLISECONDS, TTL_UNIX_SECONDS, TTL_UNIX_MILLISECONDS };

typedef struct TtlField {
    char *field;
    size_t length;
    int64_t value;
    enum TtlUnit unit;
} TtlField;

typedef struct Job {
    enum JobKind kind;
    enum ReplyShape shape;
    enum TtlMode ttl_mode;
    TtlField *ttl_fields;
    size_t ttl_count;
    valkeyReply *ttl_reply;
    char **argv;
    size_t *argvlen;
    int argc;
    struct Job *next;
    pthread_mutex_t lock;
    pthread_cond_t cv;
    int refs;
    bool done, cancelled, ok;
    char error[REDIS_ERROR_MAX];
    valkeyReply *reply;
    Stats stats;
} Job;

typedef struct Worker {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t cv;
    Job *head, *tail;
    bool stop, started;
} Worker;

typedef struct Instance {
    Config config;
    Worker worker;
    Conn *conns;
    size_t conn_count, capacity;
    valkeyClusterContext *cluster;
    Stats stats;
    bool initialized;
} Instance;

typedef struct InitContext {
    Instance *instance;
    int config_ref;
    char section[64];
} InitContext;

static uint64_t now_ms(void) {
    struct timespec value;
    clock_gettime(CLOCK_MONOTONIC, &value);
    return (uint64_t)value.tv_sec * 1000u + (uint64_t)value.tv_nsec / 1000000u;
}

static void copy_string(char *target, size_t capacity, const char *source, size_t length) {
    if (!capacity) return;
    if (!source) { target[0] = 0; return; }
    if (length >= capacity) length = capacity - 1;
    memcpy(target, source, length);
    target[length] = 0;
}

static void set_error(char *target, size_t capacity, const char *message) {
    copy_string(target, capacity, message ? message : "REDIS_ERROR", message ? strlen(message) : 11);
}

static bool string_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                          const char *name, char *target, size_t capacity) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_STRING) { host->set_top(call, table); return false; }
    size_t length = 0;
    const char *value = host->get_string(call, -1, &length);
    copy_string(target, capacity, value, length);
    host->set_top(call, table);
    return true;
}

static bool integer_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                           const char *name, int64_t minimum, int64_t maximum, int *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_INTEGER) { host->set_top(call, table); return false; }
    int64_t value = host->get_integer(call, -1);
    host->set_top(call, table);
    if (value < minimum || value > maximum) return false;
    *target = (int)value;
    return true;
}

static bool boolean_option(const WsNativeHostV1 *host, WsNativeCall *call, int table,
                           const char *name, bool *target) {
    host->get_field(call, table, name);
    if (host->kind(call, -1) != WS_NATIVE_BOOLEAN) { host->set_top(call, table); return false; }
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
    host->push_string(call, "127.0.0.1", 9); host->set_field(call, table, "host");
    host->push_integer(call, 6379); host->set_field(call, table, "port");
    host->push_string(call, "", 0); host->set_field(call, table, "username");
    host->push_string(call, "", 0); host->set_field(call, table, "password");
    host->push_string(call, "redis", 5); host->set_field(call, table, "section");
    host->push_string(call, "standalone", 10); host->set_field(call, table, "mode");
    host->push_string(call, "", 0); host->set_field(call, table, "initial_nodes");
    host->push_integer(call, 0); host->set_field(call, table, "database");
    host->push_integer(call, 3); host->set_field(call, table, "protocol");
    host->push_integer(call, 5000); host->set_field(call, table, "connect_timeout_ms");
    host->push_integer(call, 30000); host->set_field(call, table, "io_timeout_ms");
    host->push_integer(call, 8); host->set_field(call, table, "pool_max");
    host->push_integer(call, 5000); host->set_field(call, table, "pool_acquire_timeout_ms");
    host->push_integer(call, 60000); host->set_field(call, table, "pool_idle_timeout_ms");
    host->push_integer(call, 300000); host->set_field(call, table, "pool_max_lifetime_ms");
    host->push_integer(call, 30000); host->set_field(call, table, "pool_validate_interval_ms");
    host->push_integer(call, 3); host->set_field(call, table, "pool_max_connect_attempts");
    host->push_integer(call, 50); host->set_field(call, table, "pool_connect_backoff_ms");
    host->push_integer(call, 2000); host->set_field(call, table, "pool_connect_backoff_max_ms");
    host->push_boolean(call, 1); host->set_field(call, table, "pool_reset_on_release");
}

static void free_reply(valkeyReply *reply) { if (reply) freeReplyObject(reply); }

static void job_release(Job *job) {
    bool free_now = false;
    pthread_mutex_lock(&job->lock);
    if (--job->refs == 0) free_now = true;
    pthread_mutex_unlock(&job->lock);
    if (!free_now) return;
    for (int index = 0; index < job->argc; ++index) free(job->argv[index]);
    free(job->argv);
    free(job->argvlen);
    free_reply(job->reply);
    free_reply(job->ttl_reply);
    for (size_t index = 0; index < job->ttl_count; ++index) free(job->ttl_fields[index].field);
    free(job->ttl_fields);
    pthread_mutex_destroy(&job->lock);
    pthread_cond_destroy(&job->cv);
    free(job);
}

static Job *job_new(enum JobKind kind, int argc, char **argv, size_t *argvlen) {
    Job *job = calloc(1, sizeof *job);
    if (!job) return NULL;
    job->kind = kind;
    job->argc = argc;
    job->argv = argv;
    job->argvlen = argvlen;
    job->refs = 2;
    pthread_mutex_init(&job->lock, NULL);
    pthread_cond_init(&job->cv, NULL);
    return job;
}

static void job_finish(Job *job) {
    pthread_mutex_lock(&job->lock);
    job->done = true;
    pthread_cond_broadcast(&job->cv);
    pthread_mutex_unlock(&job->lock);
    job_release(job);
}

static void job_cancel(void *instance, uintptr_t context) {
    (void)instance;
    Job *job = (Job *)context;
    if (!job) return;
    pthread_mutex_lock(&job->lock);
    job->cancelled = true;
    pthread_cond_broadcast(&job->cv);
    pthread_mutex_unlock(&job->lock);
    job_release(job);
}

static void free_conn(Instance *instance, Conn *conn) {
    if (conn->context) valkeyFree(conn->context);
    conn->context = NULL;
    instance->stats.closed++;
}

static valkeyReply *single_command(valkeyContext *context, int argc, const char **argv, const size_t *argvlen) {
    return valkeyCommandArgv(context, argc, argv, argvlen);
}

static bool standalone_setup(Instance *instance, valkeyContext *context) {
    Config *config = &instance->config;
    if (config->password[0]) {
        const char *argv[3];
        size_t lengths[3];
        int argc = 0;
        argv[argc] = "AUTH"; lengths[argc++] = 4;
        if (config->username[0]) { argv[argc] = config->username; lengths[argc++] = strlen(config->username); }
        argv[argc] = config->password; lengths[argc++] = strlen(config->password);
        valkeyReply *reply = single_command(context, argc, argv, lengths);
        if (!reply) { set_error(instance->stats.last_error, sizeof instance->stats.last_error, context->errstr); return false; }
        bool ok = reply->type != VALKEY_REPLY_ERROR;
        if (!ok) set_error(instance->stats.last_error, sizeof instance->stats.last_error, reply->str);
        freeReplyObject(reply);
        if (!ok) return false;
    }
    if (config->protocol == 3) {
        const char *argv[] = {"HELLO", "3"};
        size_t lengths[] = {5, 1};
        valkeyReply *reply = single_command(context, 2, argv, lengths);
        if (!reply) {
            set_error(instance->stats.last_error, sizeof instance->stats.last_error,
                      context->errstr[0] ? context->errstr : "HELLO 3 failed");
            return false;
        }
        bool ok = reply->type != VALKEY_REPLY_ERROR;
        if (!ok) set_error(instance->stats.last_error, sizeof instance->stats.last_error,
                           reply->str ? reply->str : "HELLO 3 rejected");
        freeReplyObject(reply);
        if (!ok) return false;
    }
    if (config->database > 0) {
        char database[32];
        snprintf(database, sizeof database, "%d", config->database);
        const char *argv[] = {"SELECT", database};
        size_t lengths[] = {6, strlen(database)};
        valkeyReply *reply = single_command(context, 2, argv, lengths);
        if (!reply) { set_error(instance->stats.last_error, sizeof instance->stats.last_error, context->errstr); return false; }
        bool ok = reply->type != VALKEY_REPLY_ERROR;
        if (!ok) set_error(instance->stats.last_error, sizeof instance->stats.last_error, reply->str);
        freeReplyObject(reply);
        if (!ok) return false;
    }
    return true;
}

static bool connect_standalone(Instance *instance, Conn **out) {
    Config *config = &instance->config;
    struct timeval connect_timeout = {config->connect_timeout_ms / 1000, (config->connect_timeout_ms % 1000) * 1000};
    struct timeval command_timeout = {config->io_timeout_ms / 1000, (config->io_timeout_ms % 1000) * 1000};
    valkeyOptions options = {0};
    VALKEY_OPTIONS_SET_TCP(&options, config->host, config->port);
    options.connect_timeout = &connect_timeout;
    options.command_timeout = &command_timeout;
    valkeyContext *context = valkeyConnectWithOptions(&options);
    if (!context) { set_error(instance->stats.last_error, sizeof instance->stats.last_error, "connect failed"); return false; }
    if (context->err) {
        set_error(instance->stats.last_error, sizeof instance->stats.last_error, context->errstr);
        valkeyFree(context);
        return false;
    }
    if (!standalone_setup(instance, context)) { valkeyFree(context); return false; }
    Conn *conn = calloc(1, sizeof *conn);
    if (!conn) { valkeyFree(context); return false; }
    conn->context = context;
    conn->created_ms = conn->last_used_ms = now_ms();
    *out = conn;
    instance->stats.created++;
    return true;
}

static bool cluster_connect(Instance *instance, valkeyClusterContext **out) {
    Config *config = &instance->config;
    struct timeval connect_timeout = {config->connect_timeout_ms / 1000, (config->connect_timeout_ms % 1000) * 1000};
    struct timeval command_timeout = {config->io_timeout_ms / 1000, (config->io_timeout_ms % 1000) * 1000};
    valkeyClusterOptions options = {0};
    options.initial_nodes = config->initial_nodes[0] ? config->initial_nodes : config->host;
    options.connect_timeout = &connect_timeout;
    options.command_timeout = &command_timeout;
    options.username = config->username[0] ? config->username : NULL;
    options.password = config->password[0] ? config->password : NULL;
    options.select_db = config->database;
    options.max_retry = config->pool_max_connect_attempts;
    valkeyClusterContext *cluster = valkeyClusterConnectWithOptions(&options);
    if (!cluster) { set_error(instance->stats.last_error, sizeof instance->stats.last_error, "cluster connect failed"); return false; }
    if (cluster->err) {
        set_error(instance->stats.last_error, sizeof instance->stats.last_error, cluster->errstr[0] ? cluster->errstr : "cluster error");
        valkeyClusterFree(cluster);
        return false;
    }
    *out = cluster;
    instance->stats.created++;
    return true;
}

static bool pool_connect(Instance *instance, Conn **out) {
    Config *config = &instance->config;
    int delay = config->pool_connect_backoff_ms;
    uint64_t deadline = now_ms() + (uint64_t)config->pool_acquire_timeout_ms;
    for (int attempt = 0; attempt < config->pool_max_connect_attempts; ++attempt) {
        if (connect_standalone(instance, out)) return true;
        instance->stats.failures++;
        instance->stats.reconnects++;
        if (attempt + 1 >= config->pool_max_connect_attempts) break;
        uint64_t now = now_ms();
        if (now >= deadline) break;
        uint64_t wait = (uint64_t)delay;
        if (now + wait > deadline) wait = deadline - now;
        usleep((useconds_t)wait * 1000u);
        delay *= 2;
        if (delay > config->pool_connect_backoff_max_ms) delay = config->pool_connect_backoff_max_ms;
    }
    return false;
}

static bool pool_acquire(Instance *instance, Conn **out) {
    if (instance->cluster) {
        *out = NULL;
        return true; /* cluster context is shared; caller uses instance->cluster */
    }
    uint64_t now = now_ms();
    for (size_t index = 0; index < instance->conn_count; ) {
        Conn *conn = &instance->conns[index];
        bool keep = true;
        if (instance->config.pool_max_lifetime_ms > 0 &&
            now - conn->created_ms >= (uint64_t)instance->config.pool_max_lifetime_ms) keep = false;
        if (keep && instance->config.pool_idle_timeout_ms > 0 &&
            now - conn->last_used_ms >= (uint64_t)instance->config.pool_idle_timeout_ms) keep = false;
        if (keep && now - conn->last_used_ms >= (uint64_t)instance->config.pool_validate_interval_ms) {
            valkeyReply *reply = single_command(conn->context, 1, (const char *[]){"PING"}, (const size_t[]){4});
            if (!reply || reply->type == VALKEY_REPLY_ERROR) {
                keep = false;
                if (reply) freeReplyObject(reply);
            } else freeReplyObject(reply);
        }
        if (keep) {
            Conn *result = calloc(1, sizeof *result);
            if (!result) return false;
            *result = *conn;
            instance->conns[index] = instance->conns[--instance->conn_count];
            *out = result;
            instance->stats.in_use = 1;
            return true;
        }
        free_conn(instance, conn);
        instance->conns[index] = instance->conns[--instance->conn_count];
    }
    if (!pool_connect(instance, out)) return false;
    instance->stats.in_use = 1;
    return true;
}

static bool reset_standalone(Instance *instance, valkeyContext *context) {
    const char *argv[] = {"RESET"};
    size_t lengths[] = {5};
    valkeyReply *reply = single_command(context, 1, argv, lengths);
    if (!reply) return false;
    bool known = reply->type != VALKEY_REPLY_ERROR;
    if (!known) {
        bool unknown = reply->str && strstr(reply->str, "unknown command");
        freeReplyObject(reply);
        if (!unknown) return false;
        return true;
    }
    freeReplyObject(reply);
    Config *config = &instance->config;
    if (config->password[0]) {
        const char *auth[3]; size_t authlen[3]; int argc = 0;
        auth[argc] = "AUTH"; authlen[argc++] = 4;
        if (config->username[0]) { auth[argc] = config->username; authlen[argc++] = strlen(config->username); }
        auth[argc] = config->password; authlen[argc++] = strlen(config->password);
        reply = single_command(context, argc, auth, authlen);
        if (!reply || reply->type == VALKEY_REPLY_ERROR) { if (reply) freeReplyObject(reply); return false; }
        freeReplyObject(reply);
    }
    if (config->protocol == 3) {
        reply = single_command(context, 2, (const char *[]){"HELLO", "3"}, (const size_t[]){5, 1});
        if (reply) freeReplyObject(reply);
    }
    if (config->database > 0) {
        char database[32]; snprintf(database, sizeof database, "%d", config->database);
        reply = single_command(context, 2, (const char *[]){"SELECT", database}, (const size_t[]){6, strlen(database)});
        if (!reply || reply->type == VALKEY_REPLY_ERROR) { if (reply) freeReplyObject(reply); return false; }
        freeReplyObject(reply);
    }
    return true;
}

static void pool_release(Instance *instance, Conn *conn, bool reusable) {
    instance->stats.in_use = 0;
    if (instance->cluster) { free(conn); return; }
    if (!reusable) { free_conn(instance, conn); free(conn); return; }
    if (instance->config.pool_reset_on_release && !reset_standalone(instance, conn->context)) {
        free_conn(instance, conn); free(conn); return;
    }
    conn->last_used_ms = now_ms();
    if (instance->conn_count >= instance->capacity) {
        size_t capacity = instance->capacity ? instance->capacity * 2 : 8;
        Conn *grown = realloc(instance->conns, capacity * sizeof *grown);
        if (!grown) { free_conn(instance, conn); free(conn); return; }
        instance->conns = grown; instance->capacity = capacity;
    }
    instance->conns[instance->conn_count++] = *conn;
    free(conn);
}

static void pool_close_all(Instance *instance) {
    for (size_t index = 0; index < instance->conn_count; ++index) free_conn(instance, &instance->conns[index]);
    instance->conn_count = 0;
    if (instance->cluster) { valkeyClusterFree(instance->cluster); instance->cluster = NULL; }
}

static valkeyReply *execute_argv(Instance *instance, int argc, char **argv,
                                size_t *argvlen, char *error,
                                size_t error_capacity) {
    if (error_capacity) error[0] = 0;
    if (!strcmp(instance->config.mode, "cluster") && !instance->cluster) {
        set_error(error, error_capacity, "REDIS_CLUSTER");
        return NULL;
    }
    if (instance->cluster) {
        valkeyReply *reply = valkeyClusterCommandArgv(instance->cluster, argc,
            (const char **)argv, argvlen);
        if (!reply) {
            set_error(error, error_capacity,
                      instance->cluster->errstr[0] ? instance->cluster->errstr
                                                   : "cluster command failed");
            return NULL;
        }
        if (reply->type == VALKEY_REPLY_ERROR) {
            set_error(error, error_capacity, reply->str ? reply->str : "cluster command failed");
            freeReplyObject(reply);
            return NULL;
        }
        return reply;
    }
    Conn *conn = NULL;
    if (!pool_acquire(instance, &conn)) {
        set_error(error, error_capacity, instance->stats.last_error);
        return NULL;
    }
    valkeyReply *reply = valkeyCommandArgv(conn->context, argc, (const char **)argv, argvlen);
    if (!reply) {
        set_error(error, error_capacity, conn->context->errstr);
        pool_release(instance, conn, false);
        return NULL;
    }
    bool failed = reply->type == VALKEY_REPLY_ERROR;
    if (failed) set_error(error, error_capacity, reply->str);
    pool_release(instance, conn, true);
    if (failed) {
        freeReplyObject(reply);
        return NULL;
    }
    return reply;
}

static bool execute_get_ttl(Instance *instance, Job *job) {
    if (job->argc < 2) {
        set_error(job->error, sizeof job->error, "REDIS_TTL");
        return false;
    }
    char *argv[] = {"TTL", job->argv[1]};
    size_t lengths[] = {3, job->argvlen[1]};
    job->ttl_reply = execute_argv(instance, 2, argv, lengths, job->error,
                                  sizeof job->error);
    return job->ttl_reply != NULL;
}

static bool execute_hget_ttl(Instance *instance, Job *job) {
    if (job->argc < 3) {
        set_error(job->error, sizeof job->error, "REDIS_TTL");
        return false;
    }
    char *argv[] = {"HTTL", job->argv[1], "FIELDS", "1", job->argv[2]};
    size_t lengths[] = {4, job->argvlen[1], 6, 1, job->argvlen[2]};
    job->ttl_reply = execute_argv(instance, 5, argv, lengths, job->error,
                                  sizeof job->error);
    return job->ttl_reply != NULL;
}

static bool execute_hgetall_ttl(Instance *instance, Job *job) {
    valkeyReply *reply = job->reply;
    if (reply->type != VALKEY_REPLY_MAP && reply->type != VALKEY_REPLY_ATTR &&
        reply->type != VALKEY_REPLY_ARRAY) {
        set_error(job->error, sizeof job->error, "REDIS_TTL");
        return false;
    }
    size_t count = reply->elements / 2;
    if (!count) return true;
    if (job->argc < 2) {
        set_error(job->error, sizeof job->error, "REDIS_TTL");
        return false;
    }
    char count_text[32];
    snprintf(count_text, sizeof count_text, "%zu", count);
    int argc = (int)(5 + count);
    char **argv = calloc((size_t)argc, sizeof *argv);
    size_t *lengths = calloc((size_t)argc, sizeof *lengths);
    if (!argv || !lengths) {
        free(argv); free(lengths);
        set_error(job->error, sizeof job->error, "out of memory");
        return false;
    }
    argv[0] = "HTTL"; lengths[0] = 4;
    argv[1] = job->argv[1]; lengths[1] = job->argvlen[1];
    argv[2] = "FIELDS"; lengths[2] = 6;
    argv[3] = count_text; lengths[3] = strlen(count_text);
    for (size_t index = 0; index < count; ++index) {
        valkeyReply *field = reply->element[index * 2];
        if ((field->type != VALKEY_REPLY_STRING && field->type != VALKEY_REPLY_STATUS &&
             field->type != VALKEY_REPLY_BIGNUM && field->type != VALKEY_REPLY_VERB) ||
            !field->str) {
            free(argv); free(lengths);
            set_error(job->error, sizeof job->error, "REDIS_TTL");
            return false;
        }
        argv[4 + index] = field->str;
        lengths[4 + index] = field->len;
    }
    job->ttl_reply = execute_argv(instance, argc, argv, lengths, job->error,
                                  sizeof job->error);
    free(argv); free(lengths);
    return job->ttl_reply != NULL;
}

static bool execute_hset_ttl(Instance *instance, Job *job) {
    if (!job->ttl_count) return true;
    if (job->argc < 2) {
        set_error(job->error, sizeof job->error, "REDIS_TTL");
        return false;
    }
    bool *used = calloc(job->ttl_count, sizeof *used);
    if (!used) {
        set_error(job->error, sizeof job->error, "out of memory");
        return false;
    }
    for (size_t index = 0; index < job->ttl_count; ++index) {
        if (used[index]) continue;
        const TtlField *first = &job->ttl_fields[index];
        size_t group = 0;
        for (size_t other = index; other < job->ttl_count; ++other)
            if (!used[other] && job->ttl_fields[other].unit == first->unit &&
                job->ttl_fields[other].value == first->value)
                ++group;
        const char *command = "HEXPIRE";
        if (first->unit == TTL_MILLISECONDS) command = "HPEXPIRE";
        else if (first->unit == TTL_UNIX_SECONDS) command = "HEXPIREAT";
        else if (first->unit == TTL_UNIX_MILLISECONDS) command = "HPEXPIREAT";
        char value_text[32], count_text[32];
        snprintf(value_text, sizeof value_text, "%lld", (long long)first->value);
        snprintf(count_text, sizeof count_text, "%zu", group);
        int argc = (int)(5 + group);
        char **argv = calloc((size_t)argc, sizeof *argv);
        size_t *lengths = calloc((size_t)argc, sizeof *lengths);
        if (!argv || !lengths) {
            free(argv); free(lengths); free(used);
            set_error(job->error, sizeof job->error, "out of memory");
            return false;
        }
        argv[0] = (char *)command; lengths[0] = strlen(command);
        argv[1] = job->argv[1]; lengths[1] = job->argvlen[1];
        argv[2] = value_text; lengths[2] = strlen(value_text);
        argv[3] = "FIELDS"; lengths[3] = 6;
        argv[4] = count_text; lengths[4] = strlen(count_text);
        size_t position = 0;
        for (size_t other = index; other < job->ttl_count; ++other) {
            if (used[other] || job->ttl_fields[other].unit != first->unit ||
                job->ttl_fields[other].value != first->value)
                continue;
            used[other] = true;
            argv[5 + position] = job->ttl_fields[other].field;
            lengths[5 + position] = job->ttl_fields[other].length;
            ++position;
        }
        valkeyReply *reply = execute_argv(instance, argc, argv, lengths,
                                          job->error, sizeof job->error);
        free(argv); free(lengths);
        if (!reply) { free(used); return false; }
        freeReplyObject(reply);
    }
    free(used);
    return true;
}

static bool execute_ttl(Instance *instance, Job *job) {
    if (job->ttl_mode == TTL_GET) return execute_get_ttl(instance, job);
    if (job->ttl_mode == TTL_HGET) return execute_hget_ttl(instance, job);
    if (job->ttl_mode == TTL_HGETALL) return execute_hgetall_ttl(instance, job);
    if (job->ttl_mode == TTL_HSET) return execute_hset_ttl(instance, job);
    return false;
}

static bool execute_command(Instance *instance, Job *job) {
    valkeyReply *reply = execute_argv(instance, job->argc, job->argv, job->argvlen,
                                      job->error, sizeof job->error);
    if (!reply) return false;
    job->reply = reply;
    if (job->ttl_mode == TTL_NONE) return true;
    return execute_ttl(instance, job);
}

static void execute_job(Instance *instance, Job *job) {
    if (job->kind == JOB_COMMAND) { job->ok = execute_command(instance, job); return; }
    if (job->kind == JOB_STATS) { job->stats = instance->stats; job->stats.idle = (int)instance->conn_count; job->ok = true; return; }
    if (job->kind == JOB_CLOSE) { pool_close_all(instance); job->ok = true; return; }
    const char *argv[] = {"PING"}; size_t lengths[] = {4};
    if (!strcmp(instance->config.mode, "cluster") && !instance->cluster) {
        set_error(job->error, sizeof job->error, "REDIS_CLUSTER");
        return;
    }
    if (instance->cluster) {
        valkeyReply *reply = valkeyClusterCommandArgv(instance->cluster, 1, argv, lengths);
        job->ok = reply && reply->type != VALKEY_REPLY_ERROR;
        if (reply) freeReplyObject(reply);
        if (!job->ok) set_error(job->error, sizeof job->error, instance->cluster->errstr[0] ? instance->cluster->errstr : "PING");
        return;
    }
    Conn *conn = NULL;
    if (!pool_acquire(instance, &conn)) { set_error(job->error, sizeof job->error, instance->stats.last_error); return; }
    valkeyReply *reply = valkeyCommandArgv(conn->context, 1, argv, lengths);
    job->ok = reply && reply->type != VALKEY_REPLY_ERROR;
    if (reply) freeReplyObject(reply);
    pool_release(instance, conn, job->ok);
    if (!job->ok) set_error(job->error, sizeof job->error, "PING failed");
}

static void *worker_main(void *argument) {
    Instance *instance = argument;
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
    return NULL;
}

static bool worker_start(Instance *instance) {
    if (instance->worker.started) return true;
    pthread_mutex_init(&instance->worker.lock, NULL);
    pthread_cond_init(&instance->worker.cv, NULL);
    instance->worker.stop = false;
    if (pthread_create(&instance->worker.thread, NULL, worker_main, instance) != 0) return false;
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

static void push_reply(const WsNativeHostV1 *host, WsNativeCall *call, valkeyReply *reply) {
    switch (reply->type) {
    case VALKEY_REPLY_STRING:
    case VALKEY_REPLY_STATUS:
    case VALKEY_REPLY_BIGNUM:
    case VALKEY_REPLY_VERB:
        host->push_string(call, reply->str ? reply->str : "", reply->str ? reply->len : 0);
        return;
    case VALKEY_REPLY_INTEGER:
        host->push_integer(call, (int64_t)reply->integer);
        return;
    case VALKEY_REPLY_NIL:
        host->push_nil(call);
        return;
    case VALKEY_REPLY_DOUBLE:
        host->push_number(call, reply->dval);
        return;
    case VALKEY_REPLY_BOOL:
        host->push_boolean(call, reply->integer != 0);
        return;
    case VALKEY_REPLY_ARRAY:
    case VALKEY_REPLY_SET: {
        host->new_table(call);
        int table = host->top(call);
        for (size_t index = 0; index < reply->elements; ++index) {
            push_reply(host, call, reply->element[index]);
            host->set_index(call, table, (int64_t)(index + 1));
        }
        return;
    }
    case VALKEY_REPLY_MAP:
    case VALKEY_REPLY_ATTR: {
        host->new_table(call);
        int table = host->top(call);
        for (size_t index = 0; index + 1 < reply->elements; index += 2) {
            valkeyReply *key = reply->element[index];
            valkeyReply *value = reply->element[index + 1];
            if (key->type == VALKEY_REPLY_STRING || key->type == VALKEY_REPLY_STATUS ||
                key->type == VALKEY_REPLY_BIGNUM || key->type == VALKEY_REPLY_VERB) {
                push_reply(host, call, value);
                host->set_field(call, table, key->str ? key->str : "");
            }
        }
        return;
    }
    case VALKEY_REPLY_PUSH: {
        host->new_table(call);
        int table = host->top(call);
        host->new_table(call);
        int array = host->top(call);
        for (size_t index = 0; index < reply->elements; ++index) {
            push_reply(host, call, reply->element[index]);
            host->set_index(call, array, (int64_t)(index + 1));
        }
        host->set_field(call, table, "push");
        return;
    }
    case VALKEY_REPLY_ERROR:
        host->new_table(call);
        host->push_string(call, reply->str ? reply->str : "REDIS_ERROR", reply->str ? reply->len : 11);
        host->set_field(call, host->top(call), "err");
        return;
    default:
        host->push_nil(call);
    }
}


static int64_t ttl_at(valkeyReply *reply, size_t index) {
    if (!reply) return -2;
    if (reply->type == VALKEY_REPLY_INTEGER) return index == 0 ? (int64_t)reply->integer : -2;
    if ((reply->type != VALKEY_REPLY_ARRAY && reply->type != VALKEY_REPLY_SET) ||
        index >= reply->elements)
        return -2;
    valkeyReply *value = reply->element[index];
    return value && value->type == VALKEY_REPLY_INTEGER ? (int64_t)value->integer : -2;
}

static void push_hash_pairs(const WsNativeHostV1 *host, WsNativeCall *call,
                            valkeyReply *reply, valkeyReply *ttl_reply,
                            bool with_ttl) {
    if (reply->type != VALKEY_REPLY_MAP && reply->type != VALKEY_REPLY_ATTR &&
        reply->type != VALKEY_REPLY_ARRAY) {
        push_reply(host, call, reply);
        return;
    }
    host->new_table(call);
    int result = host->top(call);
    size_t index = 0, count = 0;
    while (index + 1 < reply->elements) {
        valkeyReply *field = reply->element[index];
        valkeyReply *value = reply->element[index + 1];
        host->new_table(call);
        int pair = host->top(call);
        push_reply(host, call, field);
        host->set_field(call, pair, "field");
        push_reply(host, call, value);
        host->set_field(call, pair, "value");
        if (with_ttl) {
            host->push_integer(call, ttl_at(ttl_reply, count));
            host->set_field(call, pair, "ttl");
        }
        host->set_index(call, result, (int64_t)++count);
        index += 2;
    }
}

static void push_hget_ttl(const WsNativeHostV1 *host, WsNativeCall *call,
                          valkeyReply *reply, valkeyReply *ttl_reply) {
    host->new_table(call);
    int result = host->top(call);
    bool has_value = reply->type != VALKEY_REPLY_NIL;
    host->push_boolean(call, has_value ? 1 : 0);
    host->set_field(call, result, "has_value");
    if (has_value) {
        push_reply(host, call, reply);
        host->set_field(call, result, "value");
    }
    host->push_integer(call, ttl_at(ttl_reply, 0));
    host->set_field(call, result, "ttl");
}

static void push_shaped_reply(const WsNativeHostV1 *host, WsNativeCall *call,
                              valkeyReply *reply, valkeyReply *ttl_reply,
                              enum ReplyShape shape) {
    if (shape == REPLY_BOOL && reply->type == VALKEY_REPLY_INTEGER) {
        host->push_boolean(call, reply->integer != 0);
        return;
    }
    if (shape == REPLY_NUMBER) {
        if (reply->type == VALKEY_REPLY_INTEGER) {
            host->push_number(call, (double)reply->integer);
            return;
        }
        if (reply->type == VALKEY_REPLY_DOUBLE) {
            host->push_number(call, reply->dval);
            return;
        }
        if (reply->type == VALKEY_REPLY_STRING || reply->type == VALKEY_REPLY_STATUS ||
            reply->type == VALKEY_REPLY_BIGNUM || reply->type == VALKEY_REPLY_VERB) {
            char *end = NULL;
            double value = reply->str ? strtod(reply->str, &end) : 0;
            if (reply->str && end && *end == 0 && isfinite(value)) {
                host->push_number(call, value);
                return;
            }
        }
    }
    if (shape == REPLY_HASH_PAIRS) {
        push_hash_pairs(host, call, reply, NULL, false);
        return;
    }
    if (shape == REPLY_HASH_PAIRS_TTL) {
        push_hash_pairs(host, call, reply, ttl_reply, true);
        return;
    }
    if (shape == REPLY_HGET_TTL) {
        push_hget_ttl(host, call, reply, ttl_reply);
        return;
    }
    push_reply(host, call, reply);
}

static int poll_job(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    Job *job = (Job *)context;
    if (!job) return host->error(call, "REDIS_JOB");
    if (status != WS_NATIVE_OK) { job_release(job); return host->error(call, "REDIS_WAIT"); }
    pthread_mutex_lock(&job->lock);
    bool done = job->done, cancelled = job->cancelled, ok = job->ok;
    pthread_mutex_unlock(&job->lock);
    if (cancelled) { job_release(job); return host->error(call, "REDIS_CANCELLED"); }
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
    if (job->kind == JOB_COMMAND && job->reply) {
        push_shaped_reply(host, call, job->reply, job->ttl_reply, job->shape);
        job_release(job);
        return 1;
    }
    if (job->kind == JOB_PING || job->kind == JOB_CLOSE) {
        host->push_boolean(call, 1);
        job_release(job);
        return 1;
    }
    host->new_table(call);
    int table = host->top(call);
    host->push_integer(call, job->stats.created); host->set_field(call, table, "created");
    host->push_integer(call, job->stats.closed); host->set_field(call, table, "closed");
    host->push_integer(call, job->stats.idle); host->set_field(call, table, "idle");
    host->push_integer(call, job->stats.in_use); host->set_field(call, table, "in_use");
    host->push_integer(call, job->stats.failures); host->set_field(call, table, "failures");
    host->push_integer(call, job->stats.reconnects); host->set_field(call, table, "reconnects");
    if (job->stats.last_error[0]) host->push_string(call, job->stats.last_error, strlen(job->stats.last_error));
    else host->push_nil(call);
    host->set_field(call, table, "last_error");
    job_release(job);
    return 1;
}

typedef struct RedisArgv {
    char **items;
    size_t *lengths;
    int count, capacity;
} RedisArgv;

static void argv_clear(RedisArgv *args) {
    if (!args) return;
    for (int index = 0; index < args->count; ++index) free(args->items[index]);
    free(args->items);
    free(args->lengths);
    args->items = NULL;
    args->lengths = NULL;
    args->count = args->capacity = 0;
}

static bool argv_reserve(RedisArgv *args, int extra) {
    int needed = args->count + extra;
    if (needed <= args->capacity) return true;
    int capacity = args->capacity ? args->capacity : 8;
    while (capacity < needed) {
        if (capacity > 65535 / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    char **items = realloc(args->items, (size_t)capacity * sizeof *items);
    if (!items) return false;
    args->items = items;
    size_t *lengths = realloc(args->lengths, (size_t)capacity * sizeof *lengths);
    if (!lengths) return false;
    args->lengths = lengths;
    args->capacity = capacity;
    return true;
}

static bool argv_add_bytes(RedisArgv *args, const char *value, size_t length) {
    if (!argv_reserve(args, 1)) return false;
    char *copy = malloc(length ? length + 1 : 1);
    if (!copy) return false;
    if (length) memcpy(copy, value, length);
    copy[length] = 0;
    args->items[args->count] = copy;
    args->lengths[args->count] = length;
    ++args->count;
    return true;
}

static bool argv_add_cstr(RedisArgv *args, const char *value) {
    return argv_add_bytes(args, value, strlen(value));
}

static bool argv_add_integer(RedisArgv *args, int64_t value) {
    char text[32];
    int length = snprintf(text, sizeof text, "%lld", (long long)value);
    return length > 0 && length < (int)sizeof text &&
           argv_add_bytes(args, text, (size_t)length);
}

static bool argv_add_number(RedisArgv *args, double value) {
    if (!isfinite(value)) return false;
    char text[64];
    int length = snprintf(text, sizeof text, "%.17g", value);
    if (length <= 0 || length >= (int)sizeof text) return false;
    for (int index = 0; index < length; ++index)
        if (text[index] == ',') text[index] = '.';
    return argv_add_bytes(args, text, (size_t)length);
}

static bool argv_add_value_at(const WsNativeHostV1 *host, WsNativeCall *call,
                              int index, RedisArgv *args) {
    int top = host->top(call);
    switch (host->kind(call, index)) {
    case WS_NATIVE_STRING: {
        size_t length = 0;
        const char *value = host->get_string(call, index, &length);
        return argv_add_bytes(args, value ? value : "", length);
    }
    case WS_NATIVE_INTEGER:
        return argv_add_integer(args, host->get_integer(call, index));
    case WS_NATIVE_NUMBER:
        return argv_add_number(args, host->get_number(call, index));
    case WS_NATIVE_BOOLEAN:
        return argv_add_cstr(args, host->get_boolean(call, index) ? "1" : "0");
    case WS_NATIVE_TABLE: {
        host->get_field(call, index, "type");
        char type[16] = {0};
        if (host->kind(call, -1) != WS_NATIVE_STRING) {
            host->set_top(call, top);
            return false;
        }
        size_t type_length = 0;
        const char *type_value = host->get_string(call, -1, &type_length);
        if (!type_value || !type_length || type_length >= sizeof type) {
            host->set_top(call, top);
            return false;
        }
        memcpy(type, type_value, type_length);
        type[type_length] = 0;
        host->set_top(call, top);
        host->get_field(call, index, "value");
        int value_index = host->top(call);
        bool ok = false;
        if ((!strcasecmp(type, "string") || !strcasecmp(type, "binary") ||
             !strcasecmp(type, "blob")) && host->kind(call, value_index) == WS_NATIVE_STRING) {
            size_t length = 0;
            const char *value = host->get_string(call, value_index, &length);
            ok = argv_add_bytes(args, value ? value : "", length);
        } else if ((!strcasecmp(type, "integer") || !strcasecmp(type, "int")) &&
                   host->kind(call, value_index) == WS_NATIVE_INTEGER) {
            ok = argv_add_integer(args, host->get_integer(call, value_index));
        } else if (!strcasecmp(type, "number") &&
                   (host->kind(call, value_index) == WS_NATIVE_NUMBER ||
                    host->kind(call, value_index) == WS_NATIVE_INTEGER)) {
            ok = argv_add_number(args, host->get_number(call, value_index));
        } else if ((!strcasecmp(type, "boolean") || !strcasecmp(type, "bool")) &&
                   host->kind(call, value_index) == WS_NATIVE_BOOLEAN) {
            ok = argv_add_cstr(args, host->get_boolean(call, value_index) ? "1" : "0");
        }
        host->set_top(call, top);
        return ok;
    }
    default:
        return false;
    }
}

static bool argv_add_value_array(const WsNativeHostV1 *host, WsNativeCall *call,
                                 int index, RedisArgv *args) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (count > 256) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        bool ok = argv_add_value_at(host, call, host->top(call), args);
        host->set_top(call, base);
        if (!ok) return false;
    }
    return true;
}

static bool read_optional_boolean(const WsNativeHostV1 *host, WsNativeCall *call,
                                  int table, const char *key, bool *present) {
    int top = host->top(call);
    host->get_field(call, table, key);
    bool found = host->kind(call, -1) == WS_NATIVE_BOOLEAN;
    if (found) *present = host->get_boolean(call, -1) != 0;
    host->set_top(call, top);
    return found;
}

static bool read_optional_integer(const WsNativeHostV1 *host, WsNativeCall *call,
                                  int table, const char *key, int64_t *value) {
    int top = host->top(call);
    host->get_field(call, table, key);
    bool found = host->kind(call, -1) == WS_NATIVE_INTEGER;
    if (found) *value = host->get_integer(call, -1);
    host->set_top(call, top);
    return found;
}

static bool copy_value_bytes(const WsNativeHostV1 *host, WsNativeCall *call,
                             int index, char **out, size_t *out_length) {
    int top = host->top(call);
    enum WsNativeValueKind kind = host->kind(call, index);
    if (kind == WS_NATIVE_STRING) {
        size_t length = 0;
        const char *value = host->get_string(call, index, &length);
        char *copy = malloc(length ? length + 1 : 1);
        if (!copy) return false;
        if (length) memcpy(copy, value, length);
        copy[length] = 0;
        *out = copy;
        *out_length = length;
        return true;
    }
    if (kind != WS_NATIVE_TABLE) return false;
    host->get_field(call, index, "type");
    if (host->kind(call, -1) != WS_NATIVE_STRING) { host->set_top(call, top); return false; }
    size_t type_length = 0;
    const char *type = host->get_string(call, -1, &type_length);
    bool string_type = (type_length == 6 && !strncasecmp(type, "string", 6)) ||
                       (type_length == 6 && !strncasecmp(type, "binary", 6)) ||
                       (type_length == 4 && !strncasecmp(type, "blob", 4));
    host->set_top(call, top);
    if (!string_type) return false;
    host->get_field(call, index, "value");
    if (host->kind(call, -1) != WS_NATIVE_STRING) { host->set_top(call, top); return false; }
    size_t length = 0;
    const char *value = host->get_string(call, -1, &length);
    char *copy = malloc(length ? length + 1 : 1);
    if (!copy) { host->set_top(call, top); return false; }
    if (length) memcpy(copy, value, length);
    copy[length] = 0;
    host->set_top(call, top);
    *out = copy;
    *out_length = length;
    return true;
}

/* Returns -1 for an invalid combination, 0 when absent, 1 when found. */
static int read_ttl_option(const WsNativeHostV1 *host, WsNativeCall *call,
                           int table, TtlField *out) {
    static const struct { const char *name; enum TtlUnit unit; } options[] = {
        {"ttl", TTL_SECONDS}, {"pttl", TTL_MILLISECONDS},
        {"expire_at", TTL_UNIX_SECONDS}, {"pexpire_at", TTL_UNIX_MILLISECONDS}
    };
    int top = host->top(call), found = 0;
    bool invalid = false;
    for (size_t index = 0; index < sizeof options / sizeof options[0]; ++index) {
        host->get_field(call, table, options[index].name);
        enum WsNativeValueKind kind = host->kind(call, -1);
        if (kind == WS_NATIVE_INTEGER) {
            if (found) invalid = true;
            else {
                out->value = host->get_integer(call, -1);
                out->unit = options[index].unit;
                found = 1;
            }
        } else if (kind != WS_NATIVE_NIL) {
            invalid = true;
        }
        host->set_top(call, top);
    }
    return invalid ? -1 : found;
}

static bool argv_add_field_pairs(const WsNativeHostV1 *host, WsNativeCall *call,
                                 int index, RedisArgv *args, TtlField *ttls,
                                 size_t capacity, size_t *ttl_count,
                                 bool has_default, const TtlField *default_ttl) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (!count || count > capacity) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        int record = host->top(call);
        if (host->kind(call, record) != WS_NATIVE_TABLE) {
            host->set_top(call, base);
            return false;
        }
        char *field = NULL;
        size_t field_length = 0;
        host->get_field(call, record, "field");
        bool ok = copy_value_bytes(host, call, host->top(call), &field, &field_length);
        host->set_top(call, record);
        if (ok) ok = argv_add_bytes(args, field, field_length);
        if (ok) {
            host->get_field(call, record, "value");
            ok = argv_add_value_at(host, call, host->top(call), args);
            host->set_top(call, record);
        }
        TtlField ttl = {0};
        int ttl_state = ok ? read_ttl_option(host, call, record, &ttl) : 0;
        if (!ok || ttl_state < 0) {
            free(field);
            host->set_top(call, base);
            return false;
        }
        if (ttl_state || has_default) {
            TtlField *target = &ttls[(*ttl_count)++];
            target->field = field;
            target->length = field_length;
            target->value = ttl_state ? ttl.value : default_ttl->value;
            target->unit = ttl_state ? ttl.unit : default_ttl->unit;
        } else {
            free(field);
        }
        host->set_top(call, base);
    }
    return true;
}

static bool argv_add_scored_members(const WsNativeHostV1 *host, WsNativeCall *call,
                                    int index, RedisArgv *args) {
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    size_t count = host->length(call, index);
    if (!count || count > 256) return false;
    int base = host->top(call);
    for (size_t item = 0; item < count; ++item) {
        host->get_index(call, index, (int64_t)item + 1);
        int record = host->top(call);
        if (host->kind(call, record) != WS_NATIVE_TABLE) {
            host->set_top(call, base);
            return false;
        }
        host->get_field(call, record, "score");
        bool ok = false;
        if (host->kind(call, -1) == WS_NATIVE_INTEGER)
            ok = argv_add_integer(args, host->get_integer(call, -1));
        else if (host->kind(call, -1) == WS_NATIVE_NUMBER)
            ok = argv_add_number(args, host->get_number(call, -1));
        host->set_top(call, record);
        if (!ok) { host->set_top(call, base); return false; }
        host->get_field(call, record, "member");
        ok = argv_add_value_at(host, call, host->top(call), args);
        host->set_top(call, base);
        if (!ok) return false;
    }
    return true;
}

static int redis_argument_error(const WsNativeHostV1 *host, WsNativeCall *call) {
    host->push_nil(call);
    host->push_string(call, "REDIS_ARGUMENT", 14);
    return 2;
}

static int submit_job(const WsNativeHostV1 *host, WsNativeCall *call, Job *job) {
    Instance *instance = host->instance(call);
    enqueue(instance, job);
    host->set_top(call, 0);
    host->push_integer(call, 1);
    return host->invoke(call, "ws.module", "sleep", 1, poll_job, job_cancel,
                        (uintptr_t)job);
}

static void free_ttl_fields(TtlField *fields, size_t count) {
    for (size_t index = 0; index < count; ++index) free(fields[index].field);
    free(fields);
}

static int submit_argv_ex(const WsNativeHostV1 *host, WsNativeCall *call,
                          RedisArgv *args, enum ReplyShape shape,
                          enum TtlMode ttl_mode, TtlField *ttl_fields,
                          size_t ttl_count) {
    Job *job = job_new(JOB_COMMAND, args->count, args->items, args->lengths);
    if (!job) {
        argv_clear(args);
        free_ttl_fields(ttl_fields, ttl_count);
        return host->error(call, "out of memory");
    }
    job->shape = shape;
    job->ttl_mode = ttl_mode;
    job->ttl_fields = ttl_fields;
    job->ttl_count = ttl_count;
    args->items = NULL;
    args->lengths = NULL;
    args->count = args->capacity = 0;
    return submit_job(host, call, job);
}

static int submit_argv(const WsNativeHostV1 *host, WsNativeCall *call,
                       RedisArgv *args, enum ReplyShape shape) {
    return submit_argv_ex(host, call, args, shape, TTL_NONE, NULL, 0);
}

static int submit_command(const WsNativeHostV1 *host, WsNativeCall *call, enum JobKind kind) {
    if (kind != JOB_COMMAND) {
        Job *job = job_new(kind, 0, NULL, NULL);
        if (!job) return host->error(call, "out of memory");
        return submit_job(host, call, job);
    }
    int top = host->top(call);
    if (top < 1 || host->kind(call, 1) != WS_NATIVE_STRING)
        return redis_argument_error(host, call);
    size_t name_length = 0;
    const char *name = host->get_string(call, 1, &name_length);
    if (!name || !name_length || memchr(name, 0, name_length))
        return redis_argument_error(host, call);
    RedisArgv args = {0};
    if (!argv_add_bytes(&args, name, name_length)) {
        argv_clear(&args);
        return host->error(call, "out of memory");
    }
    if (top >= 2 && host->kind(call, 2) == WS_NATIVE_TABLE) {
        if (!argv_add_value_array(host, call, 2, &args)) {
            argv_clear(&args);
            return redis_argument_error(host, call);
        }
    } else if (top >= 2 && host->kind(call, 2) != WS_NATIVE_NIL) {
        argv_clear(&args);
        return redis_argument_error(host, call);
    }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int redis_simple(const WsNativeHostV1 *host, WsNativeCall *call,
                        const char *command, int arity, enum ReplyShape shape) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, command);
    for (int index = 1; ok && index <= arity; ++index)
        ok = argv_add_value_at(host, call, index, &args);
    if (!ok) {
        argv_clear(&args);
        return redis_argument_error(host, call);
    }
    return submit_argv(host, call, &args, shape);
}

static int del_key(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "DEL", 1, REPLY_RAW); }
static int exists_key(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "EXISTS", 1, REPLY_RAW); }
static int ttl_key(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "TTL", 1, REPLY_RAW); }
static bool parse_read_options(const WsNativeHostV1 *host, WsNativeCall *call,
                               int index, bool *with_ttl);

static int hget_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    bool with_ttl = false;
    RedisArgv args = {0};
    bool ok = parse_read_options(host, call, 3, &with_ttl) &&
              argv_add_cstr(&args, "HGET") &&
              argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_at(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv_ex(host, call, &args,
                          with_ttl ? REPLY_HGET_TTL : REPLY_RAW,
                          with_ttl ? TTL_HGET : TTL_NONE, NULL, 0);
}

static int hgetall_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    bool with_ttl = false;
    RedisArgv args = {0};
    bool ok = parse_read_options(host, call, 2, &with_ttl) &&
              argv_add_cstr(&args, "HGETALL") &&
              argv_add_value_at(host, call, 1, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv_ex(host, call, &args,
                          with_ttl ? REPLY_HASH_PAIRS_TTL : REPLY_HASH_PAIRS,
                          with_ttl ? TTL_HGETALL : TTL_NONE, NULL, 0);
}
static int smembers_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "SMEMBERS", 1, REPLY_RAW); }
static int sismember_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "SISMEMBER", 2, REPLY_BOOL); }
static int scard_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "SCARD", 1, REPLY_RAW); }
static int llen_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "LLEN", 1, REPLY_RAW); }
static int zscore_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "ZSCORE", 2, REPLY_NUMBER); }
static int zcard_value(const WsNativeHostV1 *host, WsNativeCall *call) { return redis_simple(host, call, "ZCARD", 1, REPLY_RAW); }

static int set_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, "SET") && argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_at(host, call, 2, &args);
    if (ok && host->kind(call, 3) == WS_NATIVE_TABLE) {
        bool nx = false, xx = false, keepttl = false;
        int64_t ex = 0, px = 0;
        read_optional_boolean(host, call, 3, "nx", &nx);
        read_optional_boolean(host, call, 3, "xx", &xx);
        read_optional_boolean(host, call, 3, "keepttl", &keepttl);
        bool has_ex = read_optional_integer(host, call, 3, "ex", &ex);
        bool has_px = read_optional_integer(host, call, 3, "px", &px);
        if (nx && xx) ok = false;
        if (has_ex && has_px) ok = false;
        if (keepttl && (has_ex || has_px)) ok = false;
        if (ex < 0 || px < 0) ok = false;
        if (ok && nx) ok = argv_add_cstr(&args, "NX");
        if (ok && xx) ok = argv_add_cstr(&args, "XX");
        if (ok && has_ex) ok = argv_add_cstr(&args, "EX") && argv_add_integer(&args, ex);
        if (ok && has_px) ok = argv_add_cstr(&args, "PX") && argv_add_integer(&args, px);
        if (ok && keepttl) ok = argv_add_cstr(&args, "KEEPTTL");
    } else if (host->kind(call, 3) != WS_NATIVE_NIL) {
        ok = false;
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int expire_key(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    int64_t seconds = 0;
    bool ok = argv_add_cstr(&args, "EXPIRE") && argv_add_value_at(host, call, 1, &args);
    if (ok) {
        if (host->kind(call, 2) == WS_NATIVE_INTEGER) seconds = host->get_integer(call, 2);
        else ok = false;
    }
    if (ok) ok = argv_add_integer(&args, seconds);
    if (ok && host->kind(call, 3) == WS_NATIVE_TABLE) {
        bool nx = false, xx = false, gt = false, lt = false;
        read_optional_boolean(host, call, 3, "nx", &nx);
        read_optional_boolean(host, call, 3, "xx", &xx);
        read_optional_boolean(host, call, 3, "gt", &gt);
        read_optional_boolean(host, call, 3, "lt", &lt);
        int modes = (nx ? 1 : 0) + (xx ? 1 : 0) + (gt ? 1 : 0) + (lt ? 1 : 0);
        if (modes > 1) ok = false;
        if (ok && nx) ok = argv_add_cstr(&args, "NX");
        if (ok && xx) ok = argv_add_cstr(&args, "XX");
        if (ok && gt) ok = argv_add_cstr(&args, "GT");
        if (ok && lt) ok = argv_add_cstr(&args, "LT");
    } else if (host->kind(call, 3) != WS_NATIVE_NIL) {
        ok = false;
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_BOOL);
}

static int incr_key(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = argv_add_value_at(host, call, 1, &args);
    if (host->kind(call, 2) == WS_NATIVE_NIL) {
        RedisArgv prefixed = {0};
        if (ok) ok = argv_add_cstr(&prefixed, "INCR") &&
                     argv_add_bytes(&prefixed, args.items[0], args.lengths[0]);
        argv_clear(&args);
        args = prefixed;
    } else {
        RedisArgv prefixed = {0};
        if (ok) ok = argv_add_cstr(&prefixed, "INCRBY") &&
                     argv_add_bytes(&prefixed, args.items[0], args.lengths[0]) &&
                     argv_add_value_at(host, call, 2, &prefixed);
        argv_clear(&args);
        args = prefixed;
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static bool parse_read_options(const WsNativeHostV1 *host, WsNativeCall *call,
                               int index, bool *with_ttl) {
    if (host->kind(call, index) == WS_NATIVE_NIL) return true;
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    bool found = false;
    read_optional_boolean(host, call, index, "with_ttl", &found);
    *with_ttl = found;
    return true;
}

static int get_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    bool with_ttl = false;
    RedisArgv args = {0};
    bool ok = parse_read_options(host, call, 2, &with_ttl) &&
              argv_add_cstr(&args, "GET") && argv_add_value_at(host, call, 1, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv_ex(host, call, &args,
                          with_ttl ? REPLY_HGET_TTL : REPLY_RAW,
                          with_ttl ? TTL_GET : TTL_NONE, NULL, 0);
}

static int hset_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    TtlField default_ttl = {0};
    bool has_default = false, ok = true;
    if (host->top(call) >= 3) {
        enum WsNativeValueKind kind = host->kind(call, 3);
        if (kind == WS_NATIVE_TABLE) {
            int ttl_state = read_ttl_option(host, call, 3, &default_ttl);
            if (ttl_state < 0) ok = false;
            else has_default = ttl_state == 1;
        } else if (kind != WS_NATIVE_NIL) {
            ok = false;
        }
    }
    size_t count = host->top(call) >= 2 && host->kind(call, 2) == WS_NATIVE_TABLE
                       ? host->length(call, 2)
                       : 0;
    TtlField *ttls = ok && count <= 256 ? calloc(count ? count : 1, sizeof *ttls) : NULL;
    if (ok && (!count || count > 256 || !ttls)) ok = false;
    RedisArgv args = {0};
    size_t ttl_count = 0;
    if (ok) ok = argv_add_cstr(&args, "HSET") &&
                 argv_add_value_at(host, call, 1, &args) &&
                 argv_add_field_pairs(host, call, 2, &args, ttls, count,
                                      &ttl_count, has_default, &default_ttl);
    if (!ok) {
        argv_clear(&args);
        free_ttl_fields(ttls, count ? count : 0);
        return redis_argument_error(host, call);
    }
    if (ttl_count)
        return submit_argv_ex(host, call, &args, REPLY_RAW, TTL_HSET, ttls, ttl_count);
    free_ttl_fields(ttls, count);
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int hdel_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = host->top(call) >= 2 && host->length(call, 2) > 0 &&
              argv_add_cstr(&args, "HDEL") && argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_array(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static bool append_ttl_options(const WsNativeHostV1 *host, WsNativeCall *call,
                               int index, RedisArgv *args) {
    if (host->kind(call, index) == WS_NATIVE_NIL) return true;
    if (host->kind(call, index) != WS_NATIVE_TABLE) return false;
    bool nx = false, xx = false, gt = false, lt = false;
    read_optional_boolean(host, call, index, "nx", &nx);
    read_optional_boolean(host, call, index, "xx", &xx);
    read_optional_boolean(host, call, index, "gt", &gt);
    read_optional_boolean(host, call, index, "lt", &lt);
    if ((nx ? 1 : 0) + (xx ? 1 : 0) + (gt ? 1 : 0) + (lt ? 1 : 0) > 1)
        return false;
    if (nx) return argv_add_cstr(args, "NX");
    if (xx) return argv_add_cstr(args, "XX");
    if (gt) return argv_add_cstr(args, "GT");
    if (lt) return argv_add_cstr(args, "LT");
    return true;
}

static int hfield_expire(const WsNativeHostV1 *host, WsNativeCall *call,
                         const char *command) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, command) &&
              argv_add_value_at(host, call, 1, &args) &&
              host->kind(call, 2) == WS_NATIVE_INTEGER;
    if (ok) ok = argv_add_integer(&args, host->get_integer(call, 2));
    if (ok) ok = append_ttl_options(host, call, 4, &args);
    if (ok) {
        size_t count = host->top(call) >= 3 && host->kind(call, 3) == WS_NATIVE_TABLE
                           ? host->length(call, 3)
                           : 0;
        ok = count > 0 && count <= 256 && argv_add_cstr(&args, "FIELDS") &&
             argv_add_integer(&args, (int64_t)count) &&
             argv_add_value_array(host, call, 3, &args);
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int hexpire_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_expire(host, call, "HEXPIRE"); }
static int hpexpire_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_expire(host, call, "HPEXPIRE"); }
static int hexpireat_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_expire(host, call, "HEXPIREAT"); }
static int hpexpireat_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_expire(host, call, "HPEXPIREAT"); }

static int hfield_query(const WsNativeHostV1 *host, WsNativeCall *call,
                        const char *command) {
    RedisArgv args = {0};
    size_t count = host->top(call) >= 2 && host->kind(call, 2) == WS_NATIVE_TABLE
                       ? host->length(call, 2)
                       : 0;
    bool ok = count > 0 && count <= 256 && argv_add_cstr(&args, command) &&
              argv_add_value_at(host, call, 1, &args) &&
              argv_add_cstr(&args, "FIELDS") &&
              argv_add_integer(&args, (int64_t)count) &&
              argv_add_value_array(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int httl_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_query(host, call, "HTTL"); }
static int hpttl_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_query(host, call, "HPTTL"); }
static int hpersist_fields(const WsNativeHostV1 *host, WsNativeCall *call) { return hfield_query(host, call, "HPERSIST"); }

static int push_values(const WsNativeHostV1 *host, WsNativeCall *call, const char *command) {
    RedisArgv args = {0};
    bool ok = host->top(call) >= 2 && host->length(call, 2) > 0 &&
              argv_add_cstr(&args, command) && argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_array(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}
static int lpush_values(const WsNativeHostV1 *host, WsNativeCall *call) { return push_values(host, call, "LPUSH"); }
static int rpush_values(const WsNativeHostV1 *host, WsNativeCall *call) { return push_values(host, call, "RPUSH"); }

static int pop_value(const WsNativeHostV1 *host, WsNativeCall *call, const char *command) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, command) && argv_add_value_at(host, call, 1, &args);
    if (ok && host->kind(call, 2) != WS_NATIVE_NIL) {
        if (host->kind(call, 2) != WS_NATIVE_INTEGER) ok = false;
        else ok = argv_add_integer(&args, host->get_integer(call, 2));
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}
static int lpop_value(const WsNativeHostV1 *host, WsNativeCall *call) { return pop_value(host, call, "LPOP"); }
static int rpop_value(const WsNativeHostV1 *host, WsNativeCall *call) { return pop_value(host, call, "RPOP"); }

static int lrange_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, "LRANGE") && argv_add_value_at(host, call, 1, &args);
    for (int index = 2; ok && index <= 3; ++index) {
        if (host->kind(call, index) != WS_NATIVE_INTEGER) ok = false;
        else ok = argv_add_integer(&args, host->get_integer(call, index));
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int set_values(const WsNativeHostV1 *host, WsNativeCall *call, const char *command) {
    RedisArgv args = {0};
    bool ok = host->top(call) >= 2 && host->length(call, 2) > 0 &&
              argv_add_cstr(&args, command) && argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_array(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}
static int sadd_values(const WsNativeHostV1 *host, WsNativeCall *call) { return set_values(host, call, "SADD"); }
static int srem_values(const WsNativeHostV1 *host, WsNativeCall *call) { return set_values(host, call, "SREM"); }

static int zadd_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, "ZADD") && argv_add_value_at(host, call, 1, &args) &&
              argv_add_scored_members(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int zrem_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = host->top(call) >= 2 && host->length(call, 2) > 0 &&
              argv_add_cstr(&args, "ZREM") && argv_add_value_at(host, call, 1, &args) &&
              argv_add_value_array(host, call, 2, &args);
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int zrange_value(const WsNativeHostV1 *host, WsNativeCall *call) {
    RedisArgv args = {0};
    bool ok = argv_add_cstr(&args, "ZRANGE") && argv_add_value_at(host, call, 1, &args);
    for (int index = 2; ok && index <= 3; ++index) {
        if (host->kind(call, index) != WS_NATIVE_INTEGER) ok = false;
        else ok = argv_add_integer(&args, host->get_integer(call, index));
    }
    if (!ok) { argv_clear(&args); return redis_argument_error(host, call); }
    return submit_argv(host, call, &args, REPLY_RAW);
}

static int command(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_command(host, call, JOB_COMMAND); }
static int ping(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_command(host, call, JOB_PING); }
static int stats(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_command(host, call, JOB_STATS); }
static int close_pool(const WsNativeHostV1 *host, WsNativeCall *call) { return submit_command(host, call, JOB_CLOSE); }

static void read_config_values(const WsNativeHostV1 *host, WsNativeCall *call, Instance *instance, int table) {
    Config *config = &instance->config;
    string_option(host, call, table, "host", config->host, sizeof config->host);
    string_option(host, call, table, "username", config->username, sizeof config->username);
    string_option(host, call, table, "password", config->password, sizeof config->password);
    string_option(host, call, table, "mode", config->mode, sizeof config->mode);
    string_option(host, call, table, "initial_nodes", config->initial_nodes, sizeof config->initial_nodes);
    int port = 6379; integer_option(host, call, table, "port", 1, 65535, &port); config->port = port;
    int database = 0; integer_option(host, call, table, "database", 0, 15, &database); config->database = database;
    int protocol = 3; integer_option(host, call, table, "protocol", 2, 3, &protocol); config->protocol = protocol;
    integer_option(host, call, table, "connect_timeout_ms", 1, 3600000, &config->connect_timeout_ms);
    integer_option(host, call, table, "io_timeout_ms", 1, 3600000, &config->io_timeout_ms);
    integer_option(host, call, table, "pool_max", 1, 1024, &config->pool_max);
    integer_option(host, call, table, "pool_acquire_timeout_ms", 0, 3600000, &config->pool_acquire_timeout_ms);
    integer_option(host, call, table, "pool_idle_timeout_ms", 0, 86400000, &config->pool_idle_timeout_ms);
    integer_option(host, call, table, "pool_max_lifetime_ms", 0, 86400000, &config->pool_max_lifetime_ms);
    integer_option(host, call, table, "pool_validate_interval_ms", 0, 3600000, &config->pool_validate_interval_ms);
    integer_option(host, call, table, "pool_max_connect_attempts", 1, 10, &config->pool_max_connect_attempts);
    integer_option(host, call, table, "pool_connect_backoff_ms", 0, 60000, &config->pool_connect_backoff_ms);
    integer_option(host, call, table, "pool_connect_backoff_max_ms", 0, 60000, &config->pool_connect_backoff_max_ms);
    boolean_option(host, call, table, "pool_reset_on_release", &config->pool_reset_on_release);
    /* libvalkey's cluster client does not expose RESP3 negotiation. Keep the
     * effective protocol honest instead of reporting an unused requested value. */
    if (!strcmp(config->mode, "cluster")) config->protocol = 2;
}

static int config_ready(const WsNativeHostV1 *host, WsNativeCall *call, int status, uintptr_t context) {
    InitContext *init = (InitContext *)context;
    Instance *instance = init->instance;
    if (status != WS_NATIVE_OK) { free(init); return host->error(call, "REDIS_CONF"); }
    int top = host->top(call);
    bool ok = false;
    if (top >= 1 && host->kind(call, 1) == WS_NATIVE_BOOLEAN) ok = host->get_boolean(call, 1) != 0;
    if (!ok) {
        const char *problem = ""; size_t length = 0;
        if (top >= 2 && host->kind(call, 2) == WS_NATIVE_STRING) problem = host->get_string(call, 2, &length);
        if (!(length >= 22 && !memcmp(problem, "CONF_SECTION_NOT_FOUND", 22))) {
            host->unref(call, init->config_ref); free(init);
            return host->error(call, "REDIS_CONF");
        }
    }
    host->push_ref(call, init->config_ref);
    read_config_values(host, call, instance, host->top(call));
    /* section is the init selector, not a field the INI can rewrite. */
    copy_string(instance->config.section, sizeof instance->config.section,
                init->section, strlen(init->section));
    host->unref(call, init->config_ref);
    host->set_top(call, 0);
    free(init);
    if (!strcmp(instance->config.mode, "cluster")) {
        if (!instance->config.initial_nodes[0])
            snprintf(instance->config.initial_nodes, sizeof instance->config.initial_nodes,
                     "%s:%d", instance->config.host, instance->config.port);
        if (!cluster_connect(instance, &instance->cluster)) return host->error(call, "REDIS_CONNECT");
    }
    if (!worker_start(instance)) return host->error(call, "REDIS_WORKER");
    instance->initialized = true;
    return 0;
}

static void config_cancel(void *native, uintptr_t context) { (void)native; free((InitContext *)context); }

static int initialize(const WsNativeHostV1 *host, WsNativeCall *call) {
    Instance *instance = host->instance(call);
    char section[64] = "redis";
    int top = host->top(call);
    if (top >= 1 && host->kind(call, 1) == WS_NATIVE_TABLE) {
        host->get_field(call, 1, "section");
        if (host->kind(call, -1) == WS_NATIVE_STRING) {
            size_t length = 0; const char *value = host->get_string(call, -1, &length);
            if (!length || length >= sizeof section || memchr(value, 0, length)) {
                host->set_top(call, 1);
                return host->error(call, "REDIS_CONFIG");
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
    if (!value) { if (capacity) snprintf(error, capacity, "redis allocation failed"); return 0; }
    value->config.port = 6379;
    value->config.protocol = 3;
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
    copy_string(value->config.host, sizeof value->config.host, "127.0.0.1", 9);
    copy_string(value->config.mode, sizeof value->config.mode, "standalone", 10);
    copy_string(value->config.section, sizeof value->config.section, "redis", 5);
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
    host->push_string(call, config->username, strlen(config->username)); host->set_field(call, table, "username");
    host->push_boolean(call, config->password[0] ? 1 : 0); host->set_field(call, table, "has_password");
    host->push_string(call, config->section, strlen(config->section)); host->set_field(call, table, "section");
    host->push_string(call, config->mode, strlen(config->mode)); host->set_field(call, table, "mode");
    host->push_string(call, config->initial_nodes, strlen(config->initial_nodes)); host->set_field(call, table, "initial_nodes");
    host->push_integer(call, config->database); host->set_field(call, table, "database");
    host->push_integer(call, config->protocol); host->set_field(call, table, "protocol");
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
        { host->push_nil(call); host->push_string(call, "REDIS_CONFIG", 12); return 2; }
    Config next = instance->config;
    bool ok = override_string(host, call, 1, "section", next.section, sizeof next.section) &&
              override_string(host, call, 1, "host", next.host, sizeof next.host) &&
              override_string(host, call, 1, "username", next.username, sizeof next.username) &&
              override_string(host, call, 1, "password", next.password, sizeof next.password) &&
              override_string(host, call, 1, "mode", next.mode, sizeof next.mode) &&
              override_string(host, call, 1, "initial_nodes", next.initial_nodes, sizeof next.initial_nodes) &&
              override_integer(host, call, 1, "port", 1, 65535, &next.port) &&
              override_integer(host, call, 1, "database", 0, 15, &next.database) &&
              override_integer(host, call, 1, "protocol", 2, 3, &next.protocol) &&
              override_integer(host, call, 1, "connect_timeout_ms", 1, 3600000, &next.connect_timeout_ms) &&
              override_integer(host, call, 1, "io_timeout_ms", 1, 3600000, &next.io_timeout_ms) &&
              override_integer(host, call, 1, "pool_max", 1, 1024, &next.pool_max) &&
              override_integer(host, call, 1, "pool_acquire_timeout_ms", 0, 3600000, &next.pool_acquire_timeout_ms) &&
              override_integer(host, call, 1, "pool_idle_timeout_ms", 0, 86400000, &next.pool_idle_timeout_ms) &&
              override_integer(host, call, 1, "pool_max_lifetime_ms", 0, 86400000, &next.pool_max_lifetime_ms) &&
              override_integer(host, call, 1, "pool_validate_interval_ms", 0, 3600000, &next.pool_validate_interval_ms) &&
              override_integer(host, call, 1, "pool_max_connect_attempts", 1, 10, &next.pool_max_connect_attempts) &&
              override_integer(host, call, 1, "pool_connect_backoff_ms", 0, 60000, &next.pool_connect_backoff_ms) &&
              override_integer(host, call, 1, "pool_connect_backoff_max_ms", 0, 60000, &next.pool_connect_backoff_max_ms) &&
              override_boolean(host, call, 1, "pool_reset_on_release", &next.pool_reset_on_release);
    if (!ok || !next.host[0] || (strcmp(next.mode, "standalone") && strcmp(next.mode, "cluster"))) {
        host->push_nil(call);
        host->push_string(call, "REDIS_CONFIG", 12);
        return 2;
    }
    if (!strcmp(next.mode, "cluster")) next.protocol = 2;
    /* The section is read only during init; configure must not pretend it
     * switched the source of the already loaded values. */
    if (strcmp(next.section, instance->config.section)) {
        host->push_nil(call);
        host->push_string(call, "REDIS_SECTION", 13);
        return 2;
    }
    if (!strcmp(next.mode, "cluster") && !next.initial_nodes[0])
        snprintf(next.initial_nodes, sizeof next.initial_nodes, "%s:%d", next.host, next.port);
    worker_stop(instance);
    pool_close_all(instance);
    instance->config = next;
    memset(&instance->stats, 0, sizeof instance->stats);
    bool cluster_ok = true;
    if (!strcmp(instance->config.mode, "cluster"))
        cluster_ok = cluster_connect(instance, &instance->cluster);
    if (!worker_start(instance)) {
        host->push_nil(call);
        host->push_string(call, "REDIS_WORKER", 12);
        return 2;
    }
    if (!cluster_ok) {
        host->push_nil(call);
        host->push_string(call, "REDIS_CONNECT", 13);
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
static const WsNativeFieldV1 command_parameters[] = {
    {"name", "string", "Command name."},
    {"args", "any?", "Optional array of command arguments."},
};
static const WsNativeFieldV1 command_returns[] = {
    {"value", "any?", "Reply value or nil."},
    {"error", "string?", "Error message or nil."},
};
static const WsNativeFieldV1 bool_return[] = {{"ok", "boolean", "Operation succeeded."}};
static const WsNativeFieldV1 any_return[] = {{"value", "any", "Operation result."}};
static const WsNativeFieldV1 key_parameter[] = {
    {"key", "any", "Key or binary key."},
};
static const WsNativeFieldV1 key_options_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"value", "any", "String, binary string, integer, number or boolean."},
    {"options", "any?", "Optional SET options."},
};
static const WsNativeFieldV1 key_read_options_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"options", "any?", "Optional {with_ttl=true}."},
};
static const WsNativeFieldV1 key_field_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"field", "any", "Hash field or binary field."},
};
static const WsNativeFieldV1 key_field_options_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"field", "any", "Hash field or binary field."},
    {"options", "any?", "Optional {with_ttl=true}."},
};
static const WsNativeFieldV1 key_fields_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"fields", "any", "Array of field names or {field=,value=} records."},
};
static const WsNativeFieldV1 key_fields_options_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"fields", "any", "Array of field names or {field=,value=,ttl?} records."},
    {"options", "any?", "Optional default TTL for fields without their own TTL."},
};
static const WsNativeFieldV1 key_members_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"members", "any", "Array of members/values; strings may contain NUL bytes."},
};
static const WsNativeFieldV1 key_start_stop_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"start", "integer", "Start index."},
    {"stop", "integer", "Stop index; -1 means end."},
};
static const WsNativeFieldV1 expire_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"seconds", "integer", "Expire seconds."},
    {"options", "any?", "Optional NX/XX/GT/LT options."},
};
static const WsNativeFieldV1 incr_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"delta", "integer?", "Increment; omit for INCR."},
};
static const WsNativeFieldV1 pop_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"count", "integer?", "Optional element count."},
};
static const WsNativeFieldV1 zadd_parameter[] = {
    {"key", "any", "Key or binary key."},
    {"members", "any", "Array of {score=, member=} records."},
};
static const WsNativeFieldV1 hfield_expire_parameter[] = {
    {"key", "any", "Hash key or binary key."},
    {"value", "integer", "Seconds or milliseconds/timestamp, depending on the method."},
    {"fields", "any", "Non-empty array of hash fields."},
    {"options", "any?", "Optional NX/XX/GT/LT options."},
};
static const WsNativeFieldV1 hfield_query_parameter[] = {
    {"key", "any", "Hash key or binary key."},
    {"fields", "any", "Non-empty array of hash fields."},
};
static const WsNativeMethodV1 methods[] = {
    {"config", "Read the current non-secret connection and pool settings.", NULL, 0, any_return, 1, get_config},
    {"configure", "Replace connection settings and restart the worker.", config_parameter, 1, config_returns, 2, configure},
    {"command", "Run one raw Redis command asynchronously.", command_parameters, 2, command_returns, 2, command},
    {"get", "Get a string/binary value, optionally with key TTL.", key_read_options_parameter, 2, command_returns, 2, get_value},
    {"set", "Set a string/binary value with optional NX/XX/EX/PX/KEEPTTL.", key_options_parameter, 3, command_returns, 2, set_value},
    {"del", "Delete one key.", key_parameter, 1, command_returns, 2, del_key},
    {"exists", "Check whether one key exists.", key_parameter, 1, command_returns, 2, exists_key},
    {"expire", "Set key expiration and return a boolean.", expire_parameter, 3, command_returns, 2, expire_key},
    {"ttl", "Read key TTL.", key_parameter, 1, command_returns, 2, ttl_key},
    {"incr", "Increment a key, optionally by delta.", incr_parameter, 2, command_returns, 2, incr_key},
    {"hget", "Get one hash field, optionally with field TTL.", key_field_options_parameter, 3, command_returns, 2, hget_value},
    {"hset", "Set hash fields with optional field TTLs.", key_fields_options_parameter, 3, command_returns, 2, hset_value},
    {"hgetall", "Get all hash fields, optionally with field TTLs.", key_read_options_parameter, 2, command_returns, 2, hgetall_value},
    {"hdel", "Delete hash fields.", key_fields_parameter, 2, command_returns, 2, hdel_value},
    {"hexpire", "Set hash field TTL in seconds.", hfield_expire_parameter, 4, command_returns, 2, hexpire_fields},
    {"hpexpire", "Set hash field TTL in milliseconds.", hfield_expire_parameter, 4, command_returns, 2, hpexpire_fields},
    {"hexpireat", "Set hash field expiry as Unix seconds.", hfield_expire_parameter, 4, command_returns, 2, hexpireat_fields},
    {"hpexpireat", "Set hash field expiry as Unix milliseconds.", hfield_expire_parameter, 4, command_returns, 2, hpexpireat_fields},
    {"httl", "Read hash field TTL in seconds.", hfield_query_parameter, 2, command_returns, 2, httl_fields},
    {"hpttl", "Read hash field TTL in milliseconds.", hfield_query_parameter, 2, command_returns, 2, hpttl_fields},
    {"hpersist", "Remove hash field TTL.", hfield_query_parameter, 2, command_returns, 2, hpersist_fields},
    {"lpush", "Prepend list values.", key_members_parameter, 2, command_returns, 2, lpush_values},
    {"rpush", "Append list values.", key_members_parameter, 2, command_returns, 2, rpush_values},
    {"lpop", "Pop list values from the head.", pop_parameter, 2, command_returns, 2, lpop_value},
    {"rpop", "Pop list values from the tail.", pop_parameter, 2, command_returns, 2, rpop_value},
    {"lrange", "Read a list range.", key_start_stop_parameter, 3, command_returns, 2, lrange_value},
    {"llen", "Read list length.", key_parameter, 1, command_returns, 2, llen_value},
    {"sadd", "Add set members.", key_members_parameter, 2, command_returns, 2, sadd_values},
    {"srem", "Remove set members.", key_members_parameter, 2, command_returns, 2, srem_values},
    {"smembers", "Read all set members.", key_parameter, 1, command_returns, 2, smembers_value},
    {"sismember", "Check set membership and return a boolean.", key_field_parameter, 2, command_returns, 2, sismember_value},
    {"scard", "Read set cardinality.", key_parameter, 1, command_returns, 2, scard_value},
    {"zadd", "Add sorted-set members from {score=,member=} records.", zadd_parameter, 2, command_returns, 2, zadd_value},
    {"zrem", "Remove sorted-set members.", key_members_parameter, 2, command_returns, 2, zrem_value},
    {"zscore", "Read a sorted-set member score.", key_field_parameter, 2, command_returns, 2, zscore_value},
    {"zrange", "Read a sorted-set range.", key_start_stop_parameter, 3, command_returns, 2, zrange_value},
    {"zcard", "Read sorted-set cardinality.", key_parameter, 1, command_returns, 2, zcard_value},
    {"ping", "Check one pooled connection.", NULL, 0, bool_return, 1, ping},
    {"stats", "Read pool counters.", NULL, 0, any_return, 1, stats},
    {"close", "Close idle connections.", NULL, 0, bool_return, 1, close_pool},
};
static const WsNativeModuleV1 descriptor = {
    .abi_version=WS_NATIVE_ABI_V1, .struct_size=sizeof(WsNativeModuleV1),
    .name="ws.redis", .version="1.0.0", .description="Redis pool and libvalkey worker.",
    .methods=methods, .method_count=sizeof methods / sizeof methods[0],
    .create=create, .init=initialize, .destroy=destroy,
};
WS_NATIVE_EXPORT const WsNativeModuleV1 *ws_native_module_v1(void) { return &descriptor; }
