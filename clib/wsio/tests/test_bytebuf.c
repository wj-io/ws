#include "wsio/bytebuf.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Fault {
    size_t live;
    long fail_after;
} Fault;
static void *fault_alloc(void *context, void *pointer, size_t old, size_t size) {
    Fault *f = context;
    if (!size) {
        assert(f->live >= old);
        f->live -= old;
        free(pointer);
        return NULL;
    }
    if (f->fail_after == 0)
        return NULL;
    if (f->fail_after > 0)
        f->fail_after--;
    void *next = realloc(pointer, size);
    if (next)
        f->live = f->live - old + size;
    return next;
}
static void native_lifetimes(void) {
    Fault fault = {0, -1};
    char error[128];
    WsBufPool *pool = ws_buf_pool_create(NULL, fault_alloc, &fault, error, sizeof error);
    assert(pool);
    WsBufOwner *a = ws_buf_owner_create(pool, error, sizeof error),
               *b = ws_buf_owner_create(pool, error, sizeof error);
    assert(a && b);
    WsByteBuf *source = NULL, *slice = NULL, *composite = NULL, *received = NULL;
    WsBufPin *original = NULL, *derived = NULL;
    assert(ws_buf_new(a, 16, 1024, &source, error, sizeof error));
    assert(ws_buf_write(source, "abcdef", 6, error, sizeof error));
    assert(ws_buf_read_pin(source, 0, 6, &original, error, sizeof error));
    struct iovec original_iov[4];
    size_t bytes = 0;
    assert(ws_buf_pin_iov(original, 0, original_iov, 4, &bytes) == 1 && bytes == 6);
    WsBufStats before, after;
    ws_buf_pool_stats(pool, a, &before);
    assert(ws_buf_slice(source, 2, 3, &slice, error, sizeof error));
    WsByteBuf *parts[] = {slice, source};
    assert(ws_buf_compose(a, parts, 2, &composite, error, sizeof error));
    assert(ws_buf_read_pin(composite, 0, 9, &derived, error, sizeof error));
    struct iovec iov[4];
    assert(ws_buf_pin_iov(derived, 0, iov, 4, &bytes) == 2 && bytes == 9);
    assert(iov[0].iov_base == (unsigned char *)original_iov[0].iov_base + 2 &&
           iov[1].iov_base == original_iov[0].iov_base);
    ws_buf_pool_stats(pool, a, &after);
    assert(before.copied_bytes == after.copied_bytes &&
           after.zero_copy_views > before.zero_copy_views);
    assert(ws_buf_set(source, 0, "X", 1, error, sizeof error));
    assert(!memcmp(original_iov[0].iov_base, "abcdef", 6));
    ws_buf_pool_stats(pool, a, &after);
    assert(after.cow_copied_bytes == 6);
    char large[512];
    memset(large, 'z', sizeof large);
    fault.fail_after = 0;
    assert(!ws_buf_write(source, large, sizeof large, error, sizeof error));
    assert(ws_buf_writer_index(source) == 6);
    fault.fail_after = -1;
    assert(ws_buf_from_pin(b, derived, &received, error, sizeof error));
    assert(!ws_buf_write(received, "x", 1, error, sizeof error));
    ws_buf_release(composite);
    ws_buf_release(slice);
    ws_buf_release(source);
    ws_buf_owner_close(a);
    ws_buf_owner_release(a);
    ws_buf_pin_release(original);
    ws_buf_pin_release(derived);
    char text[10] = {0};
    assert(ws_buf_get(received, 0, text, 9, error, sizeof error));
    assert(!strcmp(text, "cdeabcdef"));
    ws_buf_pool_release(pool); /* Imported receiver still keeps pool alive. */
    ws_buf_release(received);
    ws_buf_owner_close(b);
    ws_buf_owner_release(b);
    assert(fault.live == 0);
}
static void budgets_reservations_and_faults(void) {
    for (long failure = 0; failure < 8; failure++) {
        Fault fault = {0, -1};
        char error[128];
        WsBufLimits limits;
        ws_buf_limits_default(&limits);
        limits.cache_bytes = 0;
        limits.max_views = 3;
        WsBufPool *pool = ws_buf_pool_create(&limits, fault_alloc, &fault, error, sizeof error);
        assert(pool);
        WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
        assert(owner);
        fault.fail_after = failure;
        WsByteBuf *b = NULL;
        int made = ws_buf_new(owner, 16, 1024, &b, error, sizeof error);
        if (made) {
            void *bytes = NULL;
            int reserved = ws_buf_reserve(b, 6, &bytes, error, sizeof error);
            if (reserved) {
                memcpy(bytes, "abcdef", 6);
                assert(!ws_buf_commit(b, 7, error, sizeof error));
                assert(ws_buf_commit(b, 6, error, sizeof error));
            }
            WsBufPin *p = NULL, *q = NULL, *r = NULL;
            if (ws_buf_read_pin(b, 0, 0, &p, error, sizeof error)) {
                if (ws_buf_read_pin(b, 0, 0, &q, error, sizeof error)) {
                    assert(!ws_buf_read_pin(b, 0, 0, &r, error, sizeof error));
                }
                ws_buf_pin_release(q);
                ws_buf_pin_release(p);
            }
            ws_buf_release(b);
        }
        fault.fail_after = -1;
        ws_buf_owner_close(owner);
        ws_buf_owner_release(owner);
        ws_buf_pool_release(pool);
        assert(!fault.live);
    }
    char error[128];
    WsBufPool *pool = ws_buf_pool_create(NULL, NULL, NULL, error, sizeof error);
    WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
    WsByteBuf *b = NULL;
    assert(ws_buf_new(owner, 64, 64, &b, error, sizeof error));
    void *bytes;
    assert(ws_buf_reserve(b, 4, &bytes, error, sizeof error));
    memcpy(bytes, "data", 4);
    WsBufPin *pin = NULL;
    assert(!ws_buf_read_pin(b, 0, 0, &pin, error, sizeof error));
    assert(ws_buf_commit(b, 4, error, sizeof error));
    assert(ws_buf_freeze(b, error, sizeof error));
    assert(!ws_buf_set(b, 0, "x", 1, error, sizeof error));
    ws_buf_release(b);
    ws_buf_owner_release(owner);
    ws_buf_pool_release(pool);
    WsBufStats stats;
    ws_buf_pool_stats(NULL, NULL, &stats);
    assert(!stats.resident_bytes);
    ws_buf_owner_close(NULL);
    ws_buf_owner_release(NULL);
    ws_buf_pool_release(NULL);
}
int main(void) {
    native_lifetimes();
    budgets_reservations_and_faults();
    puts("wsio bytebuf: native sharing, sender close, COW, budgets and allocator cleanup passed");
    return 0;
}
