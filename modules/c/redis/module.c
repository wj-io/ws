/* Redis native module: per-instance pool, worker thread and libvalkey. */
#include "native/ws_native.h"

#include <valkey/valkey.h>
#include <valkey/cluster.h>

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

typedef struct Job {
    enum JobKind kind;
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
        if (reply) freeReplyObject(reply);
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

static bool execute_command(Instance *instance, Job *job) {
    if (!strcmp(instance->config.mode, "cluster") && !instance->cluster) {
        set_error(job->error, sizeof job->error, "REDIS_CLUSTER");
        return false;
    }
    if (instance->cluster) {
        valkeyReply *reply = valkeyClusterCommandArgv(instance->cluster, job->argc,
            (const char **)job->argv, job->argvlen);
        if (!reply) {
            set_error(job->error, sizeof job->error, instance->cluster->errstr[0] ? instance->cluster->errstr : "cluster command failed");
            return false;
        }
        job->reply = reply;
        return true;
    }
    Conn *conn = NULL;
    if (!pool_acquire(instance, &conn)) {
        set_error(job->error, sizeof job->error, instance->stats.last_error);
        return false;
    }
    valkeyReply *reply = valkeyCommandArgv(conn->context, job->argc, (const char **)job->argv, job->argvlen);
    if (!reply) {
        set_error(job->error, sizeof job->error, conn->context->errstr);
        pool_release(instance, conn, false);
        return false;
    }
    bool error = reply->type == VALKEY_REPLY_ERROR;
    if (error) set_error(job->error, sizeof job->error, reply->str);
    pool_release(instance, conn, true);
    if (error) { freeReplyObject(reply); return false; }
    job->reply = reply;
    return true;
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
        push_reply(host, call, job->reply);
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

static int submit_command(const WsNativeHostV1 *host, WsNativeCall *call, enum JobKind kind) {
    Instance *instance = host->instance(call);
    int argc = 0;
    char **argv = NULL;
    size_t *argvlen = NULL;
    if (kind == JOB_COMMAND) {
        int top = host->top(call);
        if (top < 1 || host->kind(call, 1) != WS_NATIVE_STRING)
            return host->error(call, "redis command name is required");
        size_t name_length = 0;
        const char *name = host->get_string(call, 1, &name_length);
        size_t extra = 0;
        if (top >= 2 && host->kind(call, 2) == WS_NATIVE_TABLE) extra = host->length(call, 2);
        argc = (int)(1 + extra);
        argv = calloc((size_t)argc, sizeof *argv);
        argvlen = calloc((size_t)argc, sizeof *argvlen);
        if (!argv || !argvlen) { free(argv); free(argvlen); return host->error(call, "out of memory"); }
        argv[0] = malloc(name_length + 1);
        if (!argv[0]) { free(argv); free(argvlen); return host->error(call, "out of memory"); }
        memcpy(argv[0], name, name_length); argv[0][name_length] = 0; argvlen[0] = name_length;
        for (size_t index = 0; index < extra; ++index) {
            host->get_index(call, 2, (int64_t)(index + 1));
            int position = (int)index + 1;
            if (host->kind(call, -1) == WS_NATIVE_STRING) {
                size_t length = 0;
                const char *value = host->get_string(call, -1, &length);
                argv[position] = malloc(length + 1);
                if (!argv[position]) { for (int j = 0; j <= position; ++j) free(argv[j]); free(argv); free(argvlen); return host->error(call, "out of memory"); }
                memcpy(argv[position], value, length); argv[position][length] = 0; argvlen[position] = length;
            } else if (host->kind(call, -1) == WS_NATIVE_INTEGER) {
                char text[32]; int length = snprintf(text, sizeof text, "%lld", (long long)host->get_integer(call, -1));
                argv[position] = strdup(text);
                if (!argv[position]) { for (int j = 0; j <= position; ++j) free(argv[j]); free(argv); free(argvlen); return host->error(call, "out of memory"); }
                argvlen[position] = (size_t)length;
            } else if (host->kind(call, -1) == WS_NATIVE_BOOLEAN) {
                const char *text = host->get_boolean(call, -1) ? "1" : "0";
                argv[position] = strdup(text);
                if (!argv[position]) { for (int j = 0; j <= position; ++j) free(argv[j]); free(argv); free(argvlen); return host->error(call, "out of memory"); }
                argvlen[position] = 1;
            } else {
                for (int j = 0; j <= position; ++j) free(argv[j]);
                free(argv); free(argvlen);
                return host->error(call, "redis arguments must be strings, integers or booleans");
            }
            host->set_top(call, top);
        }
    }
    Job *job = job_new(kind, argc, argv, argvlen);
    if (!job) {
        for (int index = 0; index < argc; ++index) free(argv[index]);
        free(argv); free(argvlen);
        return host->error(call, "out of memory");
    }
    enqueue(instance, job);
    host->set_top(call, 0);
    host->push_integer(call, 1);
    return host->invoke(call, "ws.module", "sleep", 1, poll_job, job_cancel, (uintptr_t)job);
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
static const WsNativeMethodV1 methods[] = {
    {"config", "Read the current non-secret connection and pool settings.", NULL, 0, any_return, 1, get_config},
    {"configure", "Replace connection settings and restart the worker.", config_parameter, 1, config_returns, 2, configure},
    {"command", "Run one Redis command.", command_parameters, 2, command_returns, 2, command},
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
