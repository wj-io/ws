#include "profiler.h"
#include "lauxlib.h"

#include <fnmatch.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum {
    MAX_COROUTINES = 256,
    MAX_COROUTINE_HISTORY = 512,
    MAX_DEPTH = 128,
    MAX_SYMBOLS = 4096,
    MAX_SAMPLES = 1024,
    MAX_INVOCATIONS = 4096,
    MAX_TRACES = 4096,
    COUNT_INTERVAL = 10000,
    MAX_NESTING = 128,
    EXPORT_SYMBOLS = 512,
    EXPORT_SAMPLES = 128,
    EXPORT_INVOCATIONS = 256,
    EXPORT_TRACES = 256
};

enum Mode { MODE_RUNTIME, MODE_SAMPLES, MODE_CALLS, MODE_COMBINED };
enum Completion { COMPLETE, TAIL_REPLACED, INCOMPLETE };

typedef struct Symbol {
    char name[192], file[384];
    int line, last_line;
    bool selected, native;
    uint64_t source_key;
    uint64_t calls, entered_calls, completed, partial, tails, samples;
    uint64_t elapsed, running, self, cpu, self_cpu, minimum, maximum;
    uint64_t observed_elapsed, observed_running, observed_self, observed_cpu, observed_self_cpu;
    uint64_t maximum_observed, maximum_incomplete;
} Symbol;

typedef struct Activation {
    uint64_t id, parent, start, running, self, cpu, self_cpu;
    unsigned symbol;
    bool partial;
} Activation;

typedef struct Coroutine {
    lua_State *L, *vm;
    WsProfileSource resolver;
    void *context;
    char module[128];
    uint64_t id, incarnation, task, segment_start, trace_start, cpu_start;
    unsigned depth;
    bool live, running;
    Activation stack[MAX_DEPTH];
} Coroutine;

typedef struct CoroutineMetadata {
    uint64_t id, task, incarnation;
    char module[128];
} CoroutineMetadata;

typedef struct Sample {
    uint64_t at, coroutine;
    unsigned depth, frames[MAX_DEPTH];
} Sample;

typedef struct Invocation {
    uint64_t id, parent, start, duration, running, self, cpu, coroutine;
    unsigned symbol;
    enum Completion completion;
} Invocation;

typedef struct Trace {
    uint64_t at, duration, coroutine, task, call;
    char name[48], module[128];
    bool slice;
} Trace;

struct WsProfiler {
    enum Mode mode;
    char filter[768], target[128];
    uint64_t target_incarnation, reservoir_random, selected_cpu, selected_running;
    uint64_t epoch, next_activation, next_coroutine, metadata_evicted, dropped, truncated, unknown_coroutines;
    uint64_t observed_samples, incomplete, tail_replaced, untracked_switches;
    bool partial, stopped, cpu_available;
    unsigned symbol_count, coroutine_count, sample_count, invocation_count, trace_count;
    unsigned nesting;
    Coroutine *active[MAX_NESTING];
    Symbol symbols[MAX_SYMBOLS];
    Coroutine coroutines[MAX_COROUTINES];
    CoroutineMetadata coroutine_history[MAX_COROUTINE_HISTORY];
    Sample samples[MAX_SAMPLES];
    Invocation invocations[MAX_INVOCATIONS];
    Trace traces[MAX_TRACES];
};

static _Thread_local WsProfiler *current_profiler;

static bool tracks_calls(const WsProfiler *p) { return p->mode == MODE_CALLS || p->mode == MODE_COMBINED; }
static bool tracks_samples(const WsProfiler *p) { return p->mode == MODE_SAMPLES || p->mode == MODE_COMBINED; }

static uint64_t now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static uint64_t cpu_ns(bool *available) {
#ifdef CLOCK_THREAD_CPUTIME_ID
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) {
        *available = true;
        return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
    }
#endif
    *available = false;
    return 0;
}

static uint64_t difference(uint64_t end, uint64_t start) {
    return end >= start ? end - start : 0;
}

static void text_copy(char *to, size_t cap, const char *from) {
    if (!from) from = "";
    size_t length = strlen(from);
    if (length >= cap) length = cap - 1;
    memcpy(to, from, length);
    to[length] = 0;
}

static void lost(WsProfiler *p) {
    ++p->dropped;
    p->partial = true;
}

static Coroutine *find_coroutine(WsProfiler *p, lua_State *L) {
    for (unsigned i = 0; i < p->coroutine_count; ++i)
        if (p->coroutines[i].live && p->coroutines[i].L == L) return &p->coroutines[i];
    return NULL;
}

static bool profile_selected(WsProfiler *p, Coroutine *co) {
    return !p->target[0] || (!strcmp(p->target, co->module) && p->target_incarnation == co->incarnation);
}

static void trace_slice(WsProfiler *p, Coroutine *co, uint64_t now) {
    if (p->target[0] || !profile_selected(p, co)) return;
    if (!co->running) return;
    if (p->trace_count == MAX_TRACES) { lost(p); return; }
    Trace *event = &p->traces[p->trace_count++];
    event->at = difference(co->trace_start, p->epoch);
    event->duration = difference(now, co->trace_start);
    event->coroutine = co->id;
    event->task = co->task;
    event->slice = true;
    text_copy(event->name, sizeof event->name, "coroutine.run");
    text_copy(event->module, sizeof event->module, co->module);
}

/* Called only at known hook/scheduler/coroutine boundaries. CPU is measured
 * on the current worker, never inferred from a sampling gap. */
static void accumulate(WsProfiler *p, Coroutine *co, uint64_t now) {
    if (!co->running) return;
    bool available;
    uint64_t cpu = cpu_ns(&available);
    uint64_t elapsed = difference(now, co->segment_start);
    uint64_t consumed = available ? difference(cpu, co->cpu_start) : 0;
    p->cpu_available &= available;
    for (unsigned i = 0; i < co->depth; ++i) {
        co->stack[i].running += elapsed;
        co->stack[i].cpu += consumed;
    }
    if (profile_selected(p, co)) { p->selected_cpu += consumed; p->selected_running += elapsed; }
    if (co->depth) {
        co->stack[co->depth - 1].self += elapsed;
        co->stack[co->depth - 1].self_cpu += consumed;
    }
    co->segment_start = now;
    co->cpu_start = cpu;
}

static void finish_activation(WsProfiler *p, Coroutine *co,
                               uint64_t now, enum Completion completion) {
    if (!co->depth) return;
    Activation *frame = &co->stack[--co->depth];
    Symbol *symbol = &p->symbols[frame->symbol];
    uint64_t elapsed = difference(now, frame->start);
    symbol->observed_elapsed += elapsed;
    symbol->observed_running += frame->running;
    symbol->observed_self += frame->self;
    symbol->observed_cpu += frame->cpu;
    symbol->observed_self_cpu += frame->self_cpu;
    if (elapsed > symbol->maximum_observed) symbol->maximum_observed = elapsed;
    if (frame->partial) completion = INCOMPLETE;
    if (completion == COMPLETE) {
        ++symbol->completed;
        symbol->elapsed += elapsed;
        symbol->running += frame->running;
        symbol->self += frame->self;
        symbol->cpu += frame->cpu;
        symbol->self_cpu += frame->self_cpu;
        if (elapsed < symbol->minimum) symbol->minimum = elapsed;
        if (elapsed > symbol->maximum) symbol->maximum = elapsed;
    } else if (completion == TAIL_REPLACED) {
        ++symbol->tails;
        ++p->tail_replaced;
    } else {
        ++symbol->partial;
        ++p->incomplete;
        p->partial = true;
    }
    if (completion != COMPLETE && elapsed > symbol->maximum_incomplete)
        symbol->maximum_incomplete = elapsed;
    if (!symbol->selected || p->target[0]) return;
    if (p->invocation_count == MAX_INVOCATIONS) { lost(p); return; }
    Invocation *record = &p->invocations[p->invocation_count++];
    record->id = frame->id;
    record->parent = frame->parent;
    record->start = difference(frame->start, p->epoch);
    record->duration = elapsed;
    record->running = frame->running;
    record->self = frame->self;
    record->cpu = frame->cpu;
    record->coroutine = co->id;
    record->symbol = frame->symbol;
    record->completion = completion;
}

static unsigned symbol_for(WsProfiler *p, Coroutine *co, lua_Debug *info) {
    int line = info->linedefined, last_line = info->lastlinedefined;
    const char *path = co->resolver ? co->resolver(co->context, info->source, &line, &last_line) : NULL;
    if (!path) {
        path = info->source ? info->source : "[unknown]";
        if (path[0] == '@') ++path;
    }
    bool native = info->what && strcmp(info->what, "C") == 0;
    uint64_t key = UINT64_C(14695981039346656037);
    for (const unsigned char *byte = (const unsigned char *)path; *byte; ++byte)
        key = (key ^ *byte) * UINT64_C(1099511628211);
    /* A restarted VM may keep the same relative file and line while running
     * different bytes. Never merge its function metrics with the old VM. */
    for (unsigned i = 0; i < 8; ++i)
        key = (key ^ (unsigned char)(co->incarnation >> (i * 8))) * UINT64_C(1099511628211);
    if (native) {
        const char *name = info->name ? info->name : "[C]";
        key = (key ^ 0xffu) * UINT64_C(1099511628211);
        for (const unsigned char *byte = (const unsigned char *)name; *byte; ++byte)
            key = (key ^ *byte) * UINT64_C(1099511628211);
    }
    for (unsigned i = 0; i < p->symbol_count; ++i) {
        Symbol *symbol = &p->symbols[i];
        if (symbol->line == line && symbol->last_line == last_line &&
            symbol->native == native && symbol->source_key == key)
            return i;
    }
    if (p->symbol_count == MAX_SYMBOLS) { lost(p); return 0; }
    unsigned index = p->symbol_count++;
    Symbol *symbol = &p->symbols[index];
    text_copy(symbol->file, sizeof symbol->file, path);
    symbol->line = line;
    symbol->last_line = last_line;
    symbol->native = native;
    symbol->source_key = key;
    if (strlen(path) >= sizeof symbol->file) p->partial = true;
    symbol->minimum = UINT64_MAX;
    if (native) text_copy(symbol->name, sizeof symbol->name, info->name ? info->name : "[C]");
    else if (info->name && info->name[0]) text_copy(symbol->name, sizeof symbol->name, info->name);
    else {
        const char *base = strrchr(symbol->file, '/');
        if (!base) base = symbol->file; else ++base;
        (void)snprintf(symbol->name, sizeof symbol->name, "%.150s:%d", base, line);
    }
    char selector[768];
    (void)snprintf(selector, sizeof selector, "%s:%d", symbol->file, symbol->line);
    symbol->selected = !p->filter[0] || fnmatch(p->filter, selector, 0) == 0;
    return index;
}

/* Snapshot only public debug metadata, never a Lua function/local/upvalue.
 * No dynamic C allocation occurs in hooks. Frames are root first. */
static unsigned visible_stack(WsProfiler *p, Coroutine *co, unsigned out[MAX_DEPTH]) {
    unsigned count = 0;
    lua_Debug info;
    while (count < MAX_DEPTH && lua_getstack(co->L, (int)count, &info)) {
        if (lua_getinfo(co->L, "Sn", &info)) out[count++] = symbol_for(p, co, &info);
        else break;
    }
    if (count == MAX_DEPTH && lua_getstack(co->L, MAX_DEPTH, &info)) {
        ++p->truncated;
        p->partial = true;
    }
    for (unsigned i = 0; i < count / 2; ++i) {
        unsigned swap = out[i]; out[i] = out[count - 1 - i]; out[count - 1 - i] = swap;
    }
    return count;
}

static void open_activation(WsProfiler *p, Coroutine *co, unsigned symbol,
                             uint64_t now, bool partial) {
    if (co->depth == MAX_DEPTH) { lost(p); return; }
    Activation *frame = &co->stack[co->depth];
    memset(frame, 0, sizeof *frame);
    frame->id = ++p->next_activation;
    frame->parent = co->depth ? co->stack[co->depth - 1].id : 0;
    frame->symbol = symbol;
    frame->start = now;
    frame->partial = partial;
    ++co->depth;
    ++p->symbols[symbol].calls;
    if (!partial) ++p->symbols[symbol].entered_calls;
}

static void sync_stack(WsProfiler *p, Coroutine *co, const unsigned *actual,
                        unsigned depth, uint64_t now, bool newly_called) {
    unsigned common = 0;
    while (common < co->depth && common < depth &&
           co->stack[common].symbol == actual[common]) ++common;
    while (co->depth > common) finish_activation(p, co, now, INCOMPLETE);
    for (unsigned i = common; i < depth; ++i)
        open_activation(p, co, actual[i], now, !(newly_called && i + 1 == depth));
}

void ws_profiler_hook(WsProfiler *p, lua_State *L, lua_Debug *event) {
    if (!p || p->stopped || p->mode == MODE_RUNTIME) return;
    uint64_t now = now_ns();
    /* Web sessions allow up to 1000s; CLI collectors retain their 60s cap. */
    uint64_t maximum = p->target[0] ? UINT64_C(1000000000000) : UINT64_C(60000000000);
    if (difference(now, p->epoch) > maximum) {
        p->stopped = true; p->partial = true; return;
    }
    Coroutine *co = find_coroutine(p, L);
    if (!co || !p->nesting || p->active[p->nesting - 1] != co) {
        ++p->unknown_coroutines;
        p->partial = true;
        return;
    }
    if (!profile_selected(p, co)) return;
    accumulate(p, co, now);
    unsigned stack[MAX_DEPTH];
    unsigned depth = visible_stack(p, co, stack);
    if (tracks_calls(p)) {
        if (event->event == LUA_HOOKTAILCALL) {
            if (co->depth) finish_activation(p, co, now, TAIL_REPLACED);
            sync_stack(p, co, stack, depth, now, true);
        } else {
            sync_stack(p, co, stack, depth, now, event->event == LUA_HOOKCALL);
            if (event->event == LUA_HOOKRET && co->depth)
                finish_activation(p, co, now, COMPLETE);
        }
    }
    if (!tracks_samples(p) || event->event != LUA_HOOKCOUNT) return;
    ++p->observed_samples;
    bool selected = false;
    for (unsigned i = 0; i < depth; ++i) selected |= p->symbols[stack[i]].selected;
    if (!selected) return;
    Sample *sample;
    if (p->target[0]) {
        /* Web sessions retain a bounded reservoir across the whole window,
         * rather than only the first few milliseconds of a busy VM. */
        if (p->sample_count < EXPORT_SAMPLES) sample = &p->samples[p->sample_count++];
        else {
            uint64_t random = p->reservoir_random;
            random ^= random << 13; random ^= random >> 7; random ^= random << 17;
            p->reservoir_random = random;
            uint64_t index = random % p->observed_samples;
            if (index >= EXPORT_SAMPLES) return;
            sample = &p->samples[index];
            for (unsigned i = 0; i < sample->depth; ++i)
                --p->symbols[sample->frames[i]].samples;
        }
    } else {
        if (p->sample_count == MAX_SAMPLES) { lost(p); return; }
        sample = &p->samples[p->sample_count++];
    }
    sample->at = difference(now, p->epoch);
    sample->coroutine = co->id;
    sample->depth = depth;
    memcpy(sample->frames, stack, depth * sizeof *stack);
    for (unsigned i = 0; i < depth; ++i) ++p->symbols[stack[i]].samples;
}

static void profile_hook(lua_State *L, lua_Debug *event) {
    ws_profiler_hook(current_profiler, L, event);
}

int ws_profiler_hook_mask(const WsProfiler *p) {
    return !p || p->mode == MODE_RUNTIME ? 0 :
           tracks_calls(p) ? LUA_MASKCALL | LUA_MASKRET | LUA_MASKCOUNT : LUA_MASKCOUNT;
}

int ws_profiler_hook_count(const WsProfiler *p) {
    return ws_profiler_hook_mask(p) ? COUNT_INTERVAL : 0;
}

WsProfiler *ws_profiler_create(const char *mode, const char *filter) {
    if (!mode || (strcmp(mode, "runtime") && strcmp(mode, "lua-samples") && strcmp(mode, "calls") && strcmp(mode, "lua-samples-calls")))
        return NULL;
    WsProfiler *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->mode = !strcmp(mode, "runtime") ? MODE_RUNTIME : !strcmp(mode, "calls") ? MODE_CALLS : !strcmp(mode, "lua-samples-calls") ? MODE_COMBINED : MODE_SAMPLES;
    if (filter && strlen(filter) >= sizeof p->filter) { free(p); return NULL; }
    text_copy(p->filter, sizeof p->filter, filter);
    p->epoch = now_ns();
    (void)cpu_ns(&p->cpu_available);
    /* Symbol zero is a truthful bounded-overflow bucket. */
    p->symbol_count = 1;
    text_copy(p->symbols[0].name, sizeof p->symbols[0].name, "[unknown / symbol limit]");
    text_copy(p->symbols[0].file, sizeof p->symbols[0].file, "[unknown]");
    p->symbols[0].minimum = UINT64_MAX;
    p->symbols[0].selected = !p->filter[0];
    return p;
}

size_t ws_profiler_memory_required(void) { return sizeof(WsProfiler); }

void ws_profiler_select_instance(WsProfiler *p, const char *module, uint64_t incarnation) {
    text_copy(p->target, sizeof p->target, module);
    p->target_incarnation = incarnation;
    p->reservoir_random = p->epoch ? p->epoch : 1;
}

void ws_profiler_destroy(WsProfiler *p) {
    if (!p) return;
    if (current_profiler == p) current_profiler = NULL;
    free(p);
}

void ws_profiler_register_coroutine(WsProfiler *p, lua_State *L, lua_State *vm,
                                  const char *module, uint64_t incarnation, uint64_t task_id,
                                  WsProfileSource resolver, void *context) {
    if (!p || !L) return;
    Coroutine *co = find_coroutine(p, L);
    if (!co) {
        for (unsigned i = 0; i < p->coroutine_count; ++i)
            if (!p->coroutines[i].live) { co = &p->coroutines[i]; break; }
        if (!co) {
            if (p->coroutine_count == MAX_COROUTINES) { lost(p); return; }
            co = &p->coroutines[p->coroutine_count++];
        }
        memset(co, 0, sizeof *co);
        co->id = ++p->next_coroutine;
        co->L = L;
        co->vm = vm;
        co->live = true;
        CoroutineMetadata *metadata = &p->coroutine_history[(co->id - 1) % MAX_COROUTINE_HISTORY];
        metadata->id = co->id;
        metadata->task = task_id;
        metadata->incarnation = incarnation;
        text_copy(metadata->module, sizeof metadata->module, module);
        if (co->id > MAX_COROUTINE_HISTORY) { ++p->metadata_evicted; p->partial = true; }
    }
    text_copy(co->module, sizeof co->module, module);
    co->incarnation = incarnation;
    co->task = task_id;
    co->resolver = resolver;
    co->context = context;
    int mask = ws_profiler_hook_mask(p);
    lua_sethook(L, mask ? profile_hook : NULL, mask, COUNT_INTERVAL);
}

void ws_profiler_resume(WsProfiler *p, lua_State *L) {
    if (!p) return;
    Coroutine *co = find_coroutine(p, L);
    if (!co) { ++p->unknown_coroutines; p->partial = true; return; }
    if (p->nesting == MAX_NESTING) { ++p->untracked_switches; p->partial = true; return; }
    uint64_t now = now_ns();
    if (p->nesting) {
        Coroutine *parent = p->active[p->nesting - 1];
        trace_slice(p, parent, now);
        accumulate(p, parent, now);
        parent->running = false;
    }
    p->active[p->nesting++] = co;
    current_profiler = p;
    co->running = true;
    co->segment_start = now;
    co->trace_start = now;
    bool available;
    co->cpu_start = cpu_ns(&available);
    p->cpu_available &= available;
}

void ws_profiler_suspend(WsProfiler *p, lua_State *L, int status) {
    if (!p) return;
    Coroutine *co = find_coroutine(p, L);
    if (!co || !p->nesting || p->active[p->nesting - 1] != co) {
        ++p->untracked_switches; p->partial = true; return;
    }
    uint64_t now = now_ns();
    trace_slice(p, co, now);
    accumulate(p, co, now);
    co->running = false;
    if (status != LUA_YIELD)
        while (co->depth) finish_activation(p, co, now, INCOMPLETE);
    --p->nesting;
    if (p->nesting) {
        Coroutine *parent = p->active[p->nesting - 1];
        parent->running = true;
        parent->segment_start = now;
        parent->trace_start = now;
        bool available;
        parent->cpu_start = cpu_ns(&available);
        p->cpu_available &= available;
    } else current_profiler = NULL;
}

void ws_profiler_unregister_coroutine(WsProfiler *p, lua_State *L) {
    if (!p) return;
    Coroutine *co = find_coroutine(p, L);
    if (!co) return;
    if (co->running) { p->partial = true; return; }
    uint64_t now = now_ns();
    while (co->depth) finish_activation(p, co, now, INCOMPLETE);
    co->live = false;
    co->L = NULL;
    co->context = NULL;
}

void ws_profiler_unregister_vm(WsProfiler *p, lua_State *vm) {
    if (!p) return;
    for (unsigned i = 0; i < p->coroutine_count; ++i)
        if (p->coroutines[i].live && p->coroutines[i].vm == vm)
            ws_profiler_unregister_coroutine(p, p->coroutines[i].L);
}

void ws_profiler_event(WsProfiler *p, const char *name, const char *module,
                       uint64_t task_id, uint64_t call_id) {
    if (!p || p->target[0]) return;
    if (p->trace_count == MAX_TRACES) { lost(p); return; }
    Trace *event = &p->traces[p->trace_count++];
    event->at = difference(now_ns(), p->epoch);
    event->task = task_id;
    event->call = call_id;
    text_copy(event->name, sizeof event->name, name);
    text_copy(event->module, sizeof event->module, module);
}

static void string_field(lua_State *L, const char *name, const char *value) {
    lua_pushstring(L, value); lua_setfield(L, -2, name);
}

static void number_field(lua_State *L, const char *name, uint64_t value) {
    /* Observations are capped at 60s; values are well inside signed Lua ints. */
    lua_pushinteger(L, (lua_Integer)value); lua_setfield(L, -2, name);
}

static void push_frames(WsProfiler *p, lua_State *L) {
    unsigned count = p->symbol_count < EXPORT_SYMBOLS ? p->symbol_count : EXPORT_SYMBOLS;
    lua_createtable(L, (int)count, 0);
    for (unsigned i = 0; i < count; ++i) {
        Symbol *symbol = &p->symbols[i];
        lua_createtable(L, 0, 16);
        string_field(L, "name", symbol->name);
        string_field(L, "file", symbol->file);
        number_field(L, "line", symbol->line > 0 ? (uint64_t)symbol->line : 0);
        number_field(L, "last_line", symbol->last_line > 0 ? (uint64_t)symbol->last_line : 0);
        number_field(L, "samples", symbol->samples);
        number_field(L, "calls", symbol->calls);
        number_field(L, "entered_calls", symbol->entered_calls);
        number_field(L, "completed", symbol->completed);
        number_field(L, "incomplete", symbol->partial);
        number_field(L, "tail_replaced", symbol->tails);
        number_field(L, "elapsed_ns", symbol->elapsed);
        number_field(L, "running_ns", symbol->running);
        number_field(L, "self_ns", symbol->self);
        number_field(L, "cpu_ns", symbol->cpu);
        number_field(L, "self_cpu_ns", symbol->self_cpu);
        number_field(L, "min_ns", symbol->minimum == UINT64_MAX ? 0 : symbol->minimum);
        number_field(L, "max_ns", symbol->maximum);
        number_field(L, "observed_elapsed_ns", symbol->observed_elapsed);
        number_field(L, "observed_running_ns", symbol->observed_running);
        number_field(L, "observed_self_ns", symbol->observed_self);
        number_field(L, "observed_cpu_ns", symbol->observed_cpu);
        number_field(L, "observed_self_cpu_ns", symbol->observed_self_cpu);
        number_field(L, "max_observed_ns", symbol->maximum_observed);
        number_field(L, "max_incomplete_ns", symbol->maximum_incomplete);
        lua_pushboolean(L, symbol->selected); lua_setfield(L, -2, "selected");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
}

static void push_samples(WsProfiler *p, lua_State *L) {
    unsigned count = p->sample_count < EXPORT_SAMPLES ? p->sample_count : EXPORT_SAMPLES;
    lua_createtable(L, (int)count, 0);
    for (unsigned i = 0; i < count; ++i) {
        Sample *sample = &p->samples[i];
        lua_createtable(L, (int)sample->depth, 0);
        for (unsigned j = 0; j < sample->depth; ++j) {
            lua_pushinteger(L, sample->frames[j] < EXPORT_SYMBOLS ? sample->frames[j] : 0);
            lua_rawseti(L, -2, (lua_Integer)j + 1);
        }
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
}

static void push_invocations(WsProfiler *p, lua_State *L) {
    static const char *status[] = {"complete", "tail_replaced", "incomplete"};
    unsigned count = p->invocation_count < EXPORT_INVOCATIONS ? p->invocation_count : EXPORT_INVOCATIONS;
    lua_createtable(L, (int)count, 0);
    for (unsigned i = 0; i < count; ++i) {
        Invocation *record = &p->invocations[i];
        lua_createtable(L, 0, 12);
        number_field(L, "id", record->id);
        number_field(L, "parent", record->parent);
        number_field(L, "frame", record->symbol < EXPORT_SYMBOLS ? record->symbol : 0);
        number_field(L, "coroutine", record->coroutine);
        number_field(L, "start_ns", record->start);
        number_field(L, "duration_ns", record->duration);
        number_field(L, "running_ns", record->running);
        number_field(L, "self_ns", record->self);
        number_field(L, "cpu_ns", record->cpu);
        string_field(L, "status", status[record->completion]);
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
}

static void push_trace(WsProfiler *p, lua_State *L) {
    unsigned count = p->trace_count < EXPORT_TRACES ? p->trace_count : EXPORT_TRACES;
    lua_createtable(L, (int)count, 0);
    for (unsigned i = 0; i < count; ++i) {
        Trace *event = &p->traces[i];
        lua_createtable(L, 0, 10);
        string_field(L, "name", event->name);
        string_field(L, "cat", event->slice ? "ws.coroutine" : "ws.runtime");
        string_field(L, "ph", event->slice ? "X" : "i");
        if (!event->slice) string_field(L, "s", "p");
        number_field(L, "pid", (uint64_t)getpid());
        number_field(L, "tid", event->coroutine);
        lua_pushnumber(L, (lua_Number)event->at / 1000.0); lua_setfield(L, -2, "ts");
        if (event->slice) {
            lua_pushnumber(L, (lua_Number)event->duration / 1000.0); lua_setfield(L, -2, "dur");
        }
        lua_createtable(L, 0, 5);
        string_field(L, "module", event->module);
        number_field(L, "task_id", event->task);
        number_field(L, "call_id", event->call);
        lua_pushboolean(L, 1); lua_setfield(L, -2, "synthetic_coroutine_track");
        lua_setfield(L, -2, "args");
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
}

void ws_profiler_push_result(WsProfiler *p, lua_State *L) {
    if (!p) { lua_pushnil(L); return; }
    /* Session completion can occur inside an instruction hook, while the
     * observed task is still running. Preserve that bounded window instead
     * of losing the currently slow function and its last run segment. */
    uint64_t now = now_ns();
    while (p->nesting) {
        Coroutine *co = p->active[--p->nesting];
        if (co->running) { trace_slice(p, co, now); accumulate(p, co, now); co->running = false; }
    }
    if (current_profiler == p) current_profiler = NULL;
    for (unsigned i = 0; i < p->coroutine_count; ++i)
        while (p->coroutines[i].depth) finish_activation(p, &p->coroutines[i], now, INCOMPLETE);
    lua_createtable(L, 0, 22);
    string_field(L, "mode", p->mode == MODE_RUNTIME ? "runtime" : p->mode == MODE_CALLS ? "calls" : p->mode == MODE_COMBINED ? "lua-samples-calls" : "lua-samples");
    bool export_partial = p->symbol_count > EXPORT_SYMBOLS || p->sample_count > EXPORT_SAMPLES ||
        p->invocation_count > EXPORT_INVOCATIONS || p->trace_count > EXPORT_TRACES;
    string_field(L, "status", p->partial || export_partial ? "PARTIAL" : "COMPLETE");
    string_field(L, "unit", tracks_samples(p) ? "lua_instruction_samples" : "nanoseconds");
    string_field(L, "sampling_strategy", p->target[0] ? "bounded-reservoir" : "bounded-prefix");
    string_field(L, "filter", p->filter);
    string_field(L, "function_identity", "source-range-grouped; session-local; no closure retention");
    string_field(L, "cpu_attribution", "worker-thread observations include collector overhead; runtime/native/unattributed costs remain separate");
    number_field(L, "duration_ns", difference(now, p->epoch));
    lua_pushboolean(L, tracks_calls(p)); lua_setfield(L, -2, "function_metrics_available");
    number_field(L, "selected_cpu_ns", p->selected_cpu);
    number_field(L, "selected_running_ns", p->selected_running);
    number_field(L, "dropped", p->dropped);
    number_field(L, "truncated_stacks", p->truncated);
    number_field(L, "unknown_coroutines", p->unknown_coroutines);
    number_field(L, "untracked_switches", p->untracked_switches);
    number_field(L, "observed_samples", p->observed_samples);
    number_field(L, "incomplete", p->incomplete);
    number_field(L, "tail_replaced", p->tail_replaced);
    number_field(L, "memory_bytes", sizeof *p);
    number_field(L, "count_interval", COUNT_INTERVAL);
    number_field(L, "sample_limit", MAX_SAMPLES);
    number_field(L, "invocation_limit", MAX_INVOCATIONS);
    number_field(L, "trace_limit", MAX_TRACES);
    number_field(L, "symbol_limit", MAX_SYMBOLS);
    number_field(L, "coroutine_limit", MAX_COROUTINES);
    number_field(L, "coroutine_history_limit", MAX_COROUTINE_HISTORY);
    number_field(L, "coroutines_observed", p->next_coroutine);
    number_field(L, "coroutine_metadata_evicted", p->metadata_evicted);
    number_field(L, "export_symbol_limit", EXPORT_SYMBOLS);
    number_field(L, "export_sample_limit", EXPORT_SAMPLES);
    number_field(L, "export_invocation_limit", EXPORT_INVOCATIONS);
    number_field(L, "export_trace_limit", EXPORT_TRACES);
    lua_pushboolean(L, export_partial); lua_setfield(L, -2, "export_truncated");
    lua_pushboolean(L, p->cpu_available); lua_setfield(L, -2, "thread_cpu_available");
    push_frames(p, L); lua_setfield(L, -2, "frames");
    push_invocations(p, L); lua_setfield(L, -2, "invocations");
    push_trace(p, L); lua_setfield(L, -2, "traceEvents");
    unsigned history_count = p->next_coroutine < MAX_COROUTINE_HISTORY ? (unsigned)p->next_coroutine : MAX_COROUTINE_HISTORY;
    lua_createtable(L, (int)history_count, 0);
    for (unsigned i = 0; i < history_count; ++i) {
        uint64_t id = p->next_coroutine - history_count + i + 1;
        CoroutineMetadata *co = &p->coroutine_history[(id - 1) % MAX_COROUTINE_HISTORY];
        lua_createtable(L, 0, 5);
        number_field(L, "id", co->id);
        string_field(L, "module", co->module);
        number_field(L, "task_id", co->task);
        number_field(L, "incarnation", co->incarnation);
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "coroutines");
    if (tracks_samples(p)) {
    lua_createtable(L, 0, 4);
    string_field(L, "$schema", "https://www.speedscope.app/file-format-schema.json");
    string_field(L, "exporter", "ws-profiler@1");
    lua_createtable(L, 0, 1); push_frames(p, L); lua_setfield(L, -2, "frames");
    lua_setfield(L, -2, "shared");
    lua_createtable(L, 1, 0); lua_createtable(L, 0, 7);
    string_field(L, "type", "sampled");
    string_field(L, "name", "Lua instruction samples (not CPU time)");
    string_field(L, "unit", "none");
    number_field(L, "startValue", 0);
    unsigned sample_count = p->sample_count < EXPORT_SAMPLES ? p->sample_count : EXPORT_SAMPLES;
    number_field(L, "endValue", sample_count);
    push_samples(p, L); lua_setfield(L, -2, "samples");
    lua_createtable(L, (int)sample_count, 0);
    for (unsigned i = 0; i < sample_count; ++i) {
        lua_pushinteger(L, 1); lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "weights");
    lua_rawseti(L, -2, 1); lua_setfield(L, -2, "profiles");
    lua_setfield(L, -2, "speedscope");
    }
    unsigned metadata_count = p->sample_count < EXPORT_SAMPLES ? p->sample_count : EXPORT_SAMPLES;
    lua_createtable(L, (int)metadata_count, 0);
    for (unsigned i = 0; i < metadata_count; ++i) {
        lua_createtable(L, 0, 2);
        number_field(L, "at_ns", p->samples[i].at);
        number_field(L, "coroutine", p->samples[i].coroutine);
        lua_rawseti(L, -2, (lua_Integer)i + 1);
    }
    lua_setfield(L, -2, "sample_metadata");
}
