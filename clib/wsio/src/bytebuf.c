#include "wsio/bytebuf.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { CLASS_COUNT = 9, MIN_CLASS = 256, MAX_CLASS = 65536 };
typedef struct Block Block;
typedef struct Segment {
    Block *block;
    size_t offset, length;
} Segment;
struct Block {
    Block *next;
    WsBufPool *pool;
    size_t references, capacity, allocation;
    unsigned char data[];
};
struct WsBufPool {
    pthread_mutex_t mutex;
    size_t references;
    WsBufLimits limits;
    WsBufAllocator allocator;
    void *context;
    Block *cache[CLASS_COUNT];
    WsBufStats stats;
};
struct WsBufOwner {
    WsBufPool *pool;
    size_t references, charged, views, pins;
    bool closed;
};
struct WsByteBuf {
    WsBufOwner *owner;
    size_t references, allocation, charge, count, slots;
    size_t reader, writer, capacity, maximum, reserved;
    bool readonly, reserving;
    Segment segments[];
};
struct WsBufPin {
    WsBufOwner *owner;
    size_t references, allocation, charge, count, size;
    Segment segments[];
};
static int errorf(char *error, size_t capacity, const char *message) {
    if (capacity)
        snprintf(error, capacity, "%s", message);
    return 0;
}
static void lock(WsBufPool *pool) {
    int result = pthread_mutex_lock(&pool->mutex);
    assert(!result);
    (void)result;
}
static void unlock(WsBufPool *pool) {
    int result = pthread_mutex_unlock(&pool->mutex);
    assert(!result);
    (void)result;
}
static void *system_allocate(void *context, void *pointer, size_t old, size_t size) {
    (void)context;
    (void)old;
    if (!size) {
        free(pointer);
        return NULL;
    }
    return realloc(pointer, size);
}
void ws_buf_limits_default(WsBufLimits *limits) {
    *limits = (WsBufLimits){256u * 1024u * 1024u,
                            64u * 1024u * 1024u,
                            16u * 1024u * 1024u,
                            16u * 1024u * 1024u,
                            64,
                            8192};
}
int ws_buf_limits_validate(const WsBufLimits *l, char *error, size_t capacity) {
    if (!l || l->process_bytes < 1024u * 1024u ||
        (uint64_t)l->process_bytes > UINT64_C(16) * 1024 * 1024 * 1024 || l->owner_bytes < 65536 ||
        l->owner_bytes > 1024u * 1024u * 1024u || l->owner_bytes > l->process_bytes ||
        l->cache_bytes > l->process_bytes || !l->max_buffer_bytes ||
        l->max_buffer_bytes > 64u * 1024u * 1024u || !l->max_segments ||
        l->max_segments > WS_BUF_HARD_SEGMENTS || !l->max_views || l->max_views > 65536)
        return errorf(error, capacity,
                      "BUF_LIMITS: invalid pool/owner/cache/buffer/segment/view limits");
    return 1;
}
static void trim_locked(WsBufPool *p);
static void *allocate_locked(WsBufPool *p, size_t size) {
    if (size > p->limits.process_bytes - p->stats.resident_bytes && p->stats.cached_bytes)
        trim_locked(p);
    if (size > p->limits.process_bytes - p->stats.resident_bytes)
        return NULL;
    void *value = p->allocator(p->context, NULL, 0, size);
    if (value) {
        p->stats.resident_bytes += size;
        p->stats.allocations++;
        memset(value, 0, size);
    }
    return value;
}
static void free_locked(WsBufPool *p, void *value, size_t size) {
    p->allocator(p->context, value, size, 0);
    assert(p->stats.resident_bytes >= size);
    p->stats.resident_bytes -= size;
}
WsBufPool *ws_buf_pool_create(const WsBufLimits *limits, WsBufAllocator allocator, void *context,
                              char *error, size_t capacity) {
    WsBufLimits defaults;
    if (!limits) {
        ws_buf_limits_default(&defaults);
        limits = &defaults;
    }
    if (!ws_buf_limits_validate(limits, error, capacity))
        return NULL;
    if (!allocator)
        allocator = system_allocate;
    WsBufPool *p = allocator(context, NULL, 0, sizeof *p);
    if (!p) {
        errorf(error, capacity, "BUF_OUT_OF_MEMORY");
        return NULL;
    }
    memset(p, 0, sizeof *p);
    p->allocator = allocator;
    p->context = context;
    p->references = 1;
    p->limits = *limits;
    p->stats.resident_bytes = sizeof *p;
    if (pthread_mutex_init(&p->mutex, NULL)) {
        allocator(context, p, sizeof *p, 0);
        errorf(error, capacity, "BUF_MUTEX");
        return NULL;
    }
    return p;
}
void ws_buf_pool_retain(WsBufPool *p) {
    if (!p)
        return;
    lock(p);
    assert(p->references < SIZE_MAX);
    p->references++;
    unlock(p);
}
static void trim_locked(WsBufPool *p) {
    for (size_t i = 0; i < CLASS_COUNT; i++)
        while (p->cache[i]) {
            Block *b = p->cache[i];
            p->cache[i] = b->next;
            p->stats.cached_bytes -= b->allocation;
            free_locked(p, b, b->allocation);
        }
}
void ws_buf_pool_trim(WsBufPool *p) {
    if (!p)
        return;
    lock(p);
    trim_locked(p);
    unlock(p);
}
void ws_buf_pool_release(WsBufPool *p) {
    if (!p)
        return;
    lock(p);
    assert(p->references);
    if (--p->references) {
        unlock(p);
        return;
    }
    assert(!p->stats.owners && !p->stats.views && !p->stats.pins && !p->stats.blocks);
    trim_locked(p);
    unlock(p);
    pthread_mutex_destroy(&p->mutex);
    p->allocator(p->context, p, sizeof *p, 0);
}
void ws_buf_pool_stats(WsBufPool *p, WsBufOwner *o, WsBufStats *stats) {
    if (!stats)
        return;
    memset(stats, 0, sizeof *stats);
    if (!p)
        return;
    lock(p);
    *stats = p->stats;
    stats->owner_bytes = o ? o->charged : 0;
    stats->owner_views = o ? o->views : 0;
    stats->owner_pins = o ? o->pins : 0;
    unlock(p);
}
WsBufOwner *ws_buf_owner_create(WsBufPool *p, char *error, size_t capacity) {
    if (!p) {
        errorf(error, capacity, "BUF_OWNER_REQUIRED");
        return NULL;
    }
    lock(p);
    WsBufOwner *o = allocate_locked(p, sizeof *o);
    if (o) {
        o->pool = p;
        o->references = 1;
        o->charged = sizeof *o;
        p->references++;
        p->stats.owners++;
    }
    unlock(p);
    if (!o)
        errorf(error, capacity, "BUF_PROCESS_BUDGET: owner allocation");
    return o;
}
void ws_buf_owner_retain(WsBufOwner *o) {
    if (!o)
        return;
    lock(o->pool);
    assert(o->references < SIZE_MAX);
    o->references++;
    unlock(o->pool);
}
void ws_buf_owner_close(WsBufOwner *o) {
    if (!o)
        return;
    lock(o->pool);
    o->closed = true;
    unlock(o->pool);
}
static bool owner_drop_locked(WsBufOwner *o) {
    assert(o->references);
    if (--o->references)
        return false;
    assert(o->charged == sizeof *o && !o->views && !o->pins);
    WsBufPool *p = o->pool;
    p->stats.owners--;
    free_locked(p, o, sizeof *o);
    return true;
}
void ws_buf_owner_release(WsBufOwner *o) {
    if (!o)
        return;
    WsBufPool *p = o->pool;
    lock(p);
    bool drop = owner_drop_locked(o);
    unlock(p);
    if (drop)
        ws_buf_pool_release(p);
}
void ws_buf_owner_limits(WsBufOwner *o, WsBufLimits *limits) {
    if (!limits)
        return;
    if (!o) {
        memset(limits, 0, sizeof *limits);
        return;
    }
    *limits = o->pool->limits;
}
static int owner_charge(WsBufOwner *o, size_t size, char *error, size_t capacity) {
    if (o->closed)
        return errorf(error, capacity, "BUF_OWNER_CLOSED");
    if (size > o->pool->limits.owner_bytes - o->charged)
        return errorf(error, capacity, "BUF_OWNER_BUDGET");
    o->charged += size;
    return 1;
}
static size_t class_capacity(size_t size) {
    if (size > MAX_CLASS)
        return size;
    size_t result = MIN_CLASS;
    while (result < size)
        result *= 2;
    return result;
}
static size_t class_index(size_t size) {
    size_t index = 0;
    for (size_t c = MIN_CLASS; c < size; c *= 2)
        index++;
    return index;
}
static Block *block_create(WsBufPool *p, size_t size, char *error, size_t capacity) {
    if (!size)
        return NULL;
    size = class_capacity(size);
    size_t index = class_index(size);
    Block *b = NULL;
    if (size <= MAX_CLASS && p->cache[index]) {
        b = p->cache[index];
        p->cache[index] = b->next;
        p->stats.cached_bytes -= b->allocation;
        p->stats.reuses++;
        b->next = NULL;
    } else {
        size_t allocation = sizeof *b + size;
        b = allocate_locked(p, allocation);
        if (!b) {
            errorf(error, capacity, "BUF_PROCESS_BUDGET: storage allocation");
            return NULL;
        }
        b->allocation = allocation;
        b->capacity = size;
        b->pool = p;
    }
    b->references = 0;
    p->stats.blocks++;
    return b;
}
static void block_dispose(Block *b) {
    WsBufPool *p = b->pool;
    assert(!b->references);
    p->stats.blocks--;
    if (b->capacity <= MAX_CLASS &&
        b->allocation <= p->limits.cache_bytes - p->stats.cached_bytes) {
        size_t i = class_index(b->capacity);
        b->next = p->cache[i];
        p->cache[i] = b;
        p->stats.cached_bytes += b->allocation;
    } else
        free_locked(p, b, b->allocation);
}
static void block_drop(Block *b) {
    assert(b->references);
    if (!--b->references)
        block_dispose(b);
}
static int usable(WsByteBuf *b, char *error, size_t capacity) {
    if (!b)
        return errorf(error, capacity, "BUF_CLOSED");
    if (b->owner->closed)
        return errorf(error, capacity, "BUF_OWNER_CLOSED");
    if (b->reserving)
        return errorf(error, capacity, "BUF_RESERVED");
    return 1;
}
static int range(WsByteBuf *b, size_t index, size_t size, char *error, size_t capacity) {
    if (!usable(b, error, capacity))
        return 0;
    if (index > b->writer || size > b->writer - index)
        return errorf(error, capacity, "BUF_BOUNDS");
    return 1;
}
static size_t segments_charge(const Segment *s, size_t count) {
    size_t charge = 0;
    for (size_t i = 0; i < count; i++)
        charge += s[i].block->capacity;
    return charge;
}
static WsByteBuf *view_create(WsBufOwner *o, const Segment *s, size_t count, size_t logical,
                              size_t maximum, bool readonly, char *error, size_t capacity) {
    WsBufPool *p = o->pool;
    if (count > p->limits.max_segments || o->views + o->pins >= p->limits.max_views) {
        errorf(error, capacity, "BUF_VIEW_LIMIT");
        return NULL;
    }
    size_t slots = readonly ? count : 1, allocation = sizeof(WsByteBuf) + slots * sizeof(Segment),
           charge = allocation + segments_charge(s, count);
    if (!owner_charge(o, charge, error, capacity))
        return NULL;
    WsByteBuf *b = allocate_locked(p, allocation);
    if (!b) {
        o->charged -= charge;
        errorf(error, capacity, "BUF_PROCESS_BUDGET: view allocation");
        return NULL;
    }
    b->owner = o;
    b->references = 1;
    b->allocation = allocation;
    b->charge = charge;
    b->count = count;
    b->slots = slots;
    b->capacity = logical;
    b->maximum = maximum;
    b->readonly = readonly;
    for (size_t i = 0; i < count; i++) {
        b->segments[i] = s[i];
        assert(s[i].block->references < SIZE_MAX);
        s[i].block->references++;
    }
    o->views++;
    o->references++;
    p->stats.views++;
    return b;
}
int ws_buf_new(WsBufOwner *o, size_t initial, size_t maximum, WsByteBuf **out, char *error,
               size_t capacity) {
    *out = NULL;
    if (!o)
        return errorf(error, capacity, "BUF_OWNER_REQUIRED");
    WsBufPool *p = o->pool;
    lock(p);
    if (initial > maximum || maximum > p->limits.max_buffer_bytes) {
        unlock(p);
        return errorf(error, capacity, "BUF_CAPACITY");
    }
    Block *block = initial ? block_create(p, initial, error, capacity) : NULL;
    if (initial && !block) {
        unlock(p);
        return 0;
    }
    Segment segment = {block, 0, initial};
    WsByteBuf *b =
        view_create(o, &segment, initial ? 1 : 0, initial, maximum, false, error, capacity);
    if (!b && block)
        block_dispose(block);
    unlock(p);
    *out = b;
    return b != NULL;
}
void ws_buf_retain(WsByteBuf *b) {
    if (!b)
        return;
    lock(b->owner->pool);
    assert(b->references < SIZE_MAX);
    b->references++;
    unlock(b->owner->pool);
}
void ws_buf_release(WsByteBuf *b) {
    if (!b)
        return;
    WsBufOwner *o = b->owner;
    WsBufPool *p = o->pool;
    lock(p);
    assert(b->references);
    if (--b->references) {
        unlock(p);
        return;
    }
    for (size_t i = 0; i < b->count; i++)
        block_drop(b->segments[i].block);
    o->charged -= b->charge;
    o->views--;
    p->stats.views--;
    free_locked(p, b, b->allocation);
    bool drop = owner_drop_locked(o);
    unlock(p);
    if (drop)
        ws_buf_pool_release(p);
}
size_t ws_buf_capacity(const WsByteBuf *b) {
    return b->capacity;
}
size_t ws_buf_max_capacity(const WsByteBuf *b) {
    return b->maximum;
}
size_t ws_buf_reader_index(const WsByteBuf *b) {
    return b->reader;
}
size_t ws_buf_writer_index(const WsByteBuf *b) {
    return b->writer;
}
size_t ws_buf_readable_bytes(const WsByteBuf *b) {
    return b->writer - b->reader;
}
int ws_buf_reader_set(WsByteBuf *b, size_t index, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = usable(b, error, capacity);
    if (ok && index > b->writer)
        ok = errorf(error, capacity, "BUF_BOUNDS");
    if (ok)
        b->reader = index;
    unlock(p);
    return ok;
}
int ws_buf_clear(WsByteBuf *b, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = usable(b, error, capacity);
    if (ok && b->readonly)
        ok = errorf(error, capacity, "BUF_READ_ONLY");
    if (ok)
        b->reader = b->writer = 0;
    unlock(p);
    return ok;
}
static int writable(WsByteBuf *b, size_t needed, char *error, size_t capacity) {
    if (!usable(b, error, capacity))
        return 0;
    if (b->readonly)
        return errorf(error, capacity, "BUF_READ_ONLY");
    if (needed > b->maximum)
        return errorf(error, capacity, "BUF_CAPACITY");
    if (!needed)
        return 1;
    WsBufPool *p = b->owner->pool;
    Block *old = b->count ? b->segments[0].block : NULL;
    size_t logical = b->capacity ? b->capacity : 1;
    while (logical < needed) {
        if (logical > b->maximum / 2) {
            logical = b->maximum;
            break;
        }
        logical *= 2;
    }
    if (old && old->references == 1 && old->capacity >= needed) {
        b->capacity = logical;
        b->segments[0].length = logical;
        return 1;
    }
    size_t actual = class_capacity(logical);
    if (!owner_charge(b->owner, actual, error, capacity))
        return 0;
    Block *next = block_create(p, logical, error, capacity);
    if (!next) {
        b->owner->charged -= actual;
        return 0;
    }
    if (b->writer) {
        memcpy(next->data, old->data, b->writer);
        if (old->references > 1)
            p->stats.cow_copied_bytes += b->writer;
        else
            p->stats.copied_bytes += b->writer;
    }
    next->references = 1;
    size_t previous = old ? old->capacity : 0;
    b->owner->charged -= previous;
    b->charge = b->charge + actual - previous;
    b->segments[0] = (Segment){next, 0, logical};
    b->count = 1;
    b->capacity = logical;
    if (old)
        block_drop(old);
    return 1;
}
int ws_buf_write(WsByteBuf *b, const void *bytes, size_t size, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = usable(b, error, capacity);
    if (ok && b->readonly)
        ok = errorf(error, capacity, "BUF_READ_ONLY");
    if (ok && size > b->maximum - b->writer)
        ok = errorf(error, capacity, "BUF_CAPACITY");
    if (ok)
        ok = writable(b, b->writer + size, error, capacity);
    if (ok && size) {
        memcpy(b->segments[0].block->data + b->writer, bytes, size);
        b->writer += size;
        p->stats.copied_bytes += size;
    }
    unlock(p);
    return ok;
}
int ws_buf_set(WsByteBuf *b, size_t index, const void *bytes, size_t size, char *error,
               size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = range(b, index, size, error, capacity) && writable(b, b->writer, error, capacity);
    if (ok && size) {
        memcpy(b->segments[0].block->data + index, bytes, size);
        p->stats.copied_bytes += size;
    }
    unlock(p);
    return ok;
}
static void copy_range(WsByteBuf *b, size_t index, void *bytes, size_t size) {
    unsigned char *out = bytes;
    for (size_t i = 0; i < b->count && size; i++) {
        Segment *s = &b->segments[i];
        if (index >= s->length) {
            index -= s->length;
            continue;
        }
        size_t n = s->length - index;
        if (n > size)
            n = size;
        memcpy(out, s->block->data + s->offset + index, n);
        out += n;
        size -= n;
        index = 0;
    }
    assert(!size);
}
int ws_buf_get(WsByteBuf *b, size_t index, void *bytes, size_t size, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = range(b, index, size, error, capacity);
    if (ok)
        copy_range(b, index, bytes, size);
    unlock(p);
    return ok;
}
static size_t clip(WsByteBuf *b, size_t index, size_t size, Segment out[WS_BUF_HARD_SEGMENTS]) {
    size_t count = 0;
    for (size_t i = 0; i < b->count && size; i++) {
        Segment s = b->segments[i];
        if (index >= s.length) {
            index -= s.length;
            continue;
        }
        s.offset += index;
        s.length -= index;
        if (s.length > size)
            s.length = size;
        out[count++] = s;
        size -= s.length;
        index = 0;
    }
    assert(!size);
    return count;
}
int ws_buf_slice(WsByteBuf *b, size_t index, size_t size, WsByteBuf **out, char *error,
                 size_t capacity) {
    *out = NULL;
    WsBufPool *p = b->owner->pool;
    lock(p);
    if (!range(b, index, size, error, capacity)) {
        unlock(p);
        return 0;
    }
    Segment segments[WS_BUF_HARD_SEGMENTS];
    size_t n = clip(b, index, size, segments);
    WsByteBuf *view = view_create(b->owner, segments, n, size, size, true, error, capacity);
    if (view) {
        view->writer = size;
        p->stats.zero_copy_views++;
    }
    unlock(p);
    *out = view;
    return view != NULL;
}
int ws_buf_compose(WsBufOwner *o, WsByteBuf *const *buffers, size_t count, WsByteBuf **out,
                   char *error, size_t capacity) {
    *out = NULL;
    if (!o)
        return errorf(error, capacity, "BUF_OWNER_REQUIRED");
    WsBufPool *p = o->pool;
    lock(p);
    Segment segments[WS_BUF_HARD_SEGMENTS];
    size_t n = 0, total = 0;
    if (count > p->limits.max_segments) {
        unlock(p);
        return errorf(error, capacity, "BUF_COMPONENT_LIMIT");
    }
    for (size_t i = 0; i < count; i++) {
        WsByteBuf *b = buffers[i];
        if (!b || b->owner->pool != p || !usable(b, error, capacity)) {
            unlock(p);
            return errorf(error, capacity, "BUF_COMPOSE_SOURCE");
        }
        size_t length = b->writer - b->reader;
        if (length > p->limits.max_buffer_bytes - total || b->count > p->limits.max_segments - n) {
            unlock(p);
            return errorf(error, capacity, "BUF_COMPONENT_LIMIT");
        }
        n += clip(b, b->reader, length, segments + n);
        total += length;
    }
    WsByteBuf *b = view_create(o, segments, n, total, total, true, error, capacity);
    if (b) {
        b->writer = total;
        p->stats.zero_copy_views++;
    }
    unlock(p);
    *out = b;
    return b != NULL;
}
int ws_buf_copy(WsByteBuf *b, size_t index, size_t size, WsByteBuf **out, char *error,
                size_t capacity) {
    *out = NULL;
    WsBufPool *p = b->owner->pool;
    lock(p);
    if (!range(b, index, size, error, capacity)) {
        unlock(p);
        return 0;
    }
    Block *block = size ? block_create(p, size, error, capacity) : NULL;
    if (size && !block) {
        unlock(p);
        return 0;
    }
    Segment segment = {block, 0, size};
    WsByteBuf *copy = view_create(b->owner, &segment, size ? 1 : 0, size,
                                  p->limits.max_buffer_bytes, false, error, capacity);
    if (!copy && block)
        block_dispose(block);
    if (copy) {
        if (size)
            copy_range(b, index, block->data, size);
        copy->writer = size;
        p->stats.copied_bytes += size;
    }
    unlock(p);
    *out = copy;
    return copy != NULL;
}
int ws_buf_reserve(WsByteBuf *b, size_t size, void **bytes, char *error, size_t capacity) {
    *bytes = NULL;
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = usable(b, error, capacity);
    if (ok && b->readonly)
        ok = errorf(error, capacity, "BUF_READ_ONLY");
    if (ok && size > b->maximum - b->writer)
        ok = errorf(error, capacity, "BUF_CAPACITY");
    if (ok)
        ok = writable(b, b->writer + size, error, capacity);
    if (ok) {
        b->reserving = true;
        b->reserved = size;
        *bytes = size ? b->segments[0].block->data + b->writer : NULL;
    }
    unlock(p);
    return ok;
}
int ws_buf_commit(WsByteBuf *b, size_t size, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = 1;
    if (!b->reserving || size > b->reserved)
        ok = errorf(error, capacity, "BUF_RESERVATION");
    else {
        b->reserving = false;
        b->reserved = 0;
        if (b->owner->closed)
            ok = errorf(error, capacity, "BUF_OWNER_CLOSED");
        else
            b->writer += size;
    }
    unlock(p);
    return ok;
}
int ws_buf_freeze(WsByteBuf *b, char *error, size_t capacity) {
    WsBufPool *p = b->owner->pool;
    lock(p);
    int ok = usable(b, error, capacity);
    if (ok && b->references != 1)
        ok = errorf(error, capacity, "BUF_SHARED_VIEW");
    if (ok && !b->readonly) {
        b->readonly = true;
        b->capacity = b->maximum = b->writer;
        if (b->count) {
            b->segments[0].length = b->writer;
            if (!b->writer) {
                Block *block = b->segments[0].block;
                b->owner->charged -= block->capacity;
                b->charge -= block->capacity;
                b->count = 0;
                block_drop(block);
            }
        }
    }
    unlock(p);
    return ok;
}
int ws_buf_read_pin(WsByteBuf *b, size_t index, size_t size, WsBufPin **out, char *error,
                    size_t capacity) {
    *out = NULL;
    WsBufPool *p = b->owner->pool;
    lock(p);
    if (!range(b, index, size, error, capacity)) {
        unlock(p);
        return 0;
    }
    if (b->owner->views + b->owner->pins >= p->limits.max_views) {
        unlock(p);
        return errorf(error, capacity, "BUF_VIEW_LIMIT");
    }
    Segment segments[WS_BUF_HARD_SEGMENTS];
    size_t count = clip(b, index, size, segments),
           allocation = sizeof(WsBufPin) + count * sizeof(Segment),
           charge = allocation + segments_charge(segments, count);
    if (!owner_charge(b->owner, charge, error, capacity)) {
        unlock(p);
        return 0;
    }
    WsBufPin *pin = allocate_locked(p, allocation);
    if (!pin) {
        b->owner->charged -= charge;
        unlock(p);
        return errorf(error, capacity, "BUF_PROCESS_BUDGET: pin allocation");
    }
    pin->owner = b->owner;
    pin->references = 1;
    pin->allocation = allocation;
    pin->charge = charge;
    pin->count = count;
    pin->size = size;
    for (size_t i = 0; i < count; i++) {
        pin->segments[i] = segments[i];
        segments[i].block->references++;
    }
    b->owner->references++;
    b->owner->pins++;
    p->stats.pins++;
    p->stats.zero_copy_views++;
    unlock(p);
    *out = pin;
    return 1;
}
void ws_buf_pin_retain(WsBufPin *pin) {
    if (!pin)
        return;
    lock(pin->owner->pool);
    assert(pin->references < SIZE_MAX);
    pin->references++;
    unlock(pin->owner->pool);
}
void ws_buf_pin_release(WsBufPin *pin) {
    if (!pin)
        return;
    WsBufOwner *o = pin->owner;
    WsBufPool *p = o->pool;
    lock(p);
    assert(pin->references);
    if (--pin->references) {
        unlock(p);
        return;
    }
    for (size_t i = 0; i < pin->count; i++)
        block_drop(pin->segments[i].block);
    o->charged -= pin->charge;
    o->pins--;
    p->stats.pins--;
    free_locked(p, pin, pin->allocation);
    bool drop = owner_drop_locked(o);
    unlock(p);
    if (drop)
        ws_buf_pool_release(p);
}
size_t ws_buf_pin_size(const WsBufPin *pin) {
    return pin->size;
}
size_t ws_buf_pin_retained_bytes(const WsBufPin *pin) {
    return pin->charge;
}
size_t ws_buf_pin_iov(const WsBufPin *pin, size_t offset, struct iovec *vectors, size_t capacity,
                      size_t *bytes) {
    size_t count = 0;
    *bytes = 0;
    if (offset > pin->size)
        return 0;
    for (size_t i = 0; i < pin->count && count < capacity; i++) {
        Segment s = pin->segments[i];
        if (offset >= s.length) {
            offset -= s.length;
            continue;
        }
        s.offset += offset;
        s.length -= offset;
        vectors[count++] = (struct iovec){s.block->data + s.offset, s.length};
        *bytes += s.length;
        offset = 0;
    }
    return count;
}
int ws_buf_from_pin(WsBufOwner *o, const WsBufPin *pin, WsByteBuf **out, char *error,
                    size_t capacity) {
    *out = NULL;
    if (!o || o->pool != pin->owner->pool)
        return errorf(error, capacity, "BUF_POOL_MISMATCH");
    WsBufPool *p = o->pool;
    lock(p);
    WsByteBuf *b =
        view_create(o, pin->segments, pin->count, pin->size, pin->size, true, error, capacity);
    if (b) {
        b->writer = pin->size;
        p->stats.zero_copy_views++;
    }
    unlock(p);
    *out = b;
    return b != NULL;
}

WsBufOwner *ws_buf_owner(const WsByteBuf *buffer) {
    return buffer ? buffer->owner : NULL;
}
WsBufPool *ws_buf_owner_pool(const WsBufOwner *owner) {
    return owner ? owner->pool : NULL;
}
int ws_buf_pin_copy(const WsBufPin *pin, size_t offset, void *destination, size_t size,
                    char *error, size_t capacity) {
    if (!pin || offset > pin->size || size > pin->size - offset || (!destination && size))
        return errorf(error, capacity, "BUF_BOUNDS");
    size_t remaining = size;
    unsigned char *out = destination;
    for (size_t i = 0; i < pin->count && remaining; ++i) {
        const Segment *segment = &pin->segments[i];
        if (offset >= segment->length) { offset -= segment->length; continue; }
        size_t count = segment->length - offset;
        if (count > remaining) count = remaining;
        memcpy(out, segment->block->data + segment->offset + offset, count);
        out += count; remaining -= count; offset = 0;
    }
    assert(!remaining);
    WsBufPool *pool = pin->owner->pool;
    lock(pool);
    pool->stats.copied_bytes += size;
    unlock(pool);
    return 1;
}
