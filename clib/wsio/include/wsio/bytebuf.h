#ifndef WSIO_BYTEBUF_H
#define WSIO_BYTEBUF_H

/* Direct functions are available for static/core C linking. Shared-library
 * users obtain the versioned table from wsio/api.h; internal symbols are hidden. */
#include <stddef.h>
#include <stdint.h>
#include <sys/uio.h>

typedef struct WsBufPool WsBufPool;
typedef struct WsBufOwner WsBufOwner;
typedef struct WsByteBuf WsByteBuf;
typedef struct WsBufPin WsBufPin;
enum { WS_BUF_HARD_SEGMENTS = 256 };
typedef struct WsBufLimits {
    size_t process_bytes, owner_bytes, cache_bytes, max_buffer_bytes;
    size_t max_segments, max_views;
} WsBufLimits;
/* Allocator context must outlive the pool and every owner/view/pin. No Lua,
 * reentry or throwing from this callback. new_size0 frees; old_size is exact. */
typedef void *(*WsBufAllocator)(void *, void *, size_t, size_t);
typedef struct WsBufStats {
    size_t resident_bytes, cached_bytes, owners, views, pins, blocks;
    size_t owner_bytes, owner_views, owner_pins;
    uint64_t allocations, reuses, copied_bytes, cow_copied_bytes, zero_copy_views;
} WsBufStats;

void ws_buf_limits_default(WsBufLimits *limits);
int ws_buf_limits_validate(const WsBufLimits *limits, char *error, size_t capacity);
WsBufPool *ws_buf_pool_create(const WsBufLimits *limits, WsBufAllocator allocator, void *context,
                              char *error, size_t capacity);
void ws_buf_pool_retain(WsBufPool *pool);
void ws_buf_pool_release(WsBufPool *pool);
void ws_buf_pool_trim(WsBufPool *pool);
void ws_buf_pool_stats(WsBufPool *pool, WsBufOwner *owner, WsBufStats *stats);
WsBufOwner *ws_buf_owner_create(WsBufPool *pool, char *error, size_t capacity);
void ws_buf_owner_retain(WsBufOwner *owner);
void ws_buf_owner_close(WsBufOwner *owner);
void ws_buf_owner_release(WsBufOwner *owner);
void ws_buf_owner_limits(WsBufOwner *owner, WsBufLimits *limits);

/* Native operations return1 success/0 failure, never call Lua. Views are
 * owner-thread objects; immutable pins can be retained/released across threads.
 * All offsets are zero-based; reads/slices never expose uncommitted capacity. */
int ws_buf_new(WsBufOwner *owner, size_t initial, size_t maximum, WsByteBuf **out, char *error,
               size_t capacity);
void ws_buf_retain(WsByteBuf *buffer);
void ws_buf_release(WsByteBuf *buffer);
size_t ws_buf_capacity(const WsByteBuf *buffer);
size_t ws_buf_max_capacity(const WsByteBuf *buffer);
size_t ws_buf_reader_index(const WsByteBuf *buffer);
size_t ws_buf_writer_index(const WsByteBuf *buffer);
size_t ws_buf_readable_bytes(const WsByteBuf *buffer);
int ws_buf_reader_set(WsByteBuf *buffer, size_t index, char *error, size_t capacity);
int ws_buf_clear(WsByteBuf *buffer, char *error, size_t capacity);
int ws_buf_write(WsByteBuf *buffer, const void *bytes, size_t size, char *error, size_t capacity);
int ws_buf_set(WsByteBuf *buffer, size_t index, const void *bytes, size_t size, char *error,
               size_t capacity);
int ws_buf_get(WsByteBuf *buffer, size_t index, void *bytes, size_t size, char *error,
               size_t capacity);
int ws_buf_slice(WsByteBuf *buffer, size_t index, size_t size, WsByteBuf **out, char *error,
                 size_t capacity);
int ws_buf_compose(WsBufOwner *owner, WsByteBuf *const *buffers, size_t count, WsByteBuf **out,
                   char *error, size_t capacity);
int ws_buf_copy(WsByteBuf *buffer, size_t index, size_t size, WsByteBuf **out, char *error,
                size_t capacity);
/* Exclusive receive reservation; caller must commit0 even on recv failure.
 * No other buffer operation is allowed between reserve/commit. No Lua pointer
 * enters native storage. commit never allocates and commits <=reserved bytes. */
int ws_buf_reserve(WsByteBuf *buffer, size_t size, void **bytes, char *error, size_t capacity);
int ws_buf_commit(WsByteBuf *buffer, size_t size, char *error, size_t capacity);
/* Native-only receive result transition, no allocation. Requires an exclusive
 * view reference; freezes initialized bytes and drops unused writable space. */
int ws_buf_freeze(WsByteBuf *buffer, char *error, size_t capacity);
int ws_buf_read_pin(WsByteBuf *buffer, size_t index, size_t size, WsBufPin **out, char *error,
                    size_t capacity);
void ws_buf_pin_retain(WsBufPin *pin);
void ws_buf_pin_release(WsBufPin *pin);
size_t ws_buf_pin_size(const WsBufPin *pin);
size_t ws_buf_pin_retained_bytes(const WsBufPin *pin);
/* Borrowed pointers remain valid while pin is retained. Returns number of
 * iovecs; offset is a send progress cursor, no original index is consumed. */
size_t ws_buf_pin_iov(const WsBufPin *pin, size_t offset, struct iovec *vectors, size_t capacity,
                      size_t *bytes);
int ws_buf_from_pin(WsBufOwner *owner, const WsBufPin *pin, WsByteBuf **out, char *error,
                    size_t capacity);

/* Borrowed ownership identities, valid while the caller retains the source
 * object. They do not retain, allocate, or call Lua. */
WsBufOwner *ws_buf_owner(const WsByteBuf *buffer);
WsBufPool *ws_buf_owner_pool(const WsBufOwner *owner);
/* Copy immutable pinned bytes into caller-owned, writable, nonoverlapping
 * storage, preserving sender indexes.
 * size0 permits NULL destination. Returns1/0 and updates copied_bytes only on
 * success; no allocation, Lua, or ownership transfer. */
int ws_buf_pin_copy(const WsBufPin *pin, size_t offset, void *destination, size_t size,
                    char *error, size_t capacity);

#endif
