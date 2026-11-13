#ifndef WS_CACHE_H
#define WS_CACHE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Process-independent private cache. Handles are immutable after open and may
 * be shared with workers until all operations finish. Leases outlive handles. */
typedef struct WsCache WsCache;
typedef struct WsCacheLease WsCacheLease;
typedef struct WsCachePruneOptions {
    uint64_t max_bytes, max_age_seconds;
    unsigned max_scan, max_delete, budget_ms;
    bool clear;
} WsCachePruneOptions;
typedef struct WsCachePruneResult {
    uint64_t scanned, deleted, freed_bytes, skipped_in_use, failed, total_bytes;
    bool more;
} WsCachePruneResult;
/* NULL/empty directory selects WS_CACHE_DIR, then the OS user cache directory.
 * Private owned directories only; errors never silently select a new location. */
WsCache *ws_cache_open(const char *directory, char *error, size_t capacity);
void ws_cache_close(WsCache *cache);
const char *ws_cache_directory(const WsCache *cache);
/* Acquire a shared verified generation or an exclusive incomplete entry.
 * Waits for another preparer for at most10s. No Lua/business code is executed. */
WsCacheLease *ws_cache_acquire(WsCache *cache, const char *key, bool *hit,
                             char *error, size_t capacity);
const char *ws_cache_output(const WsCacheLease *lease);
const char *ws_cache_generation(const WsCacheLease *lease);
/* Publish and downgrade to a shared pin. On error, release and do not execute. */
bool ws_cache_publish(WsCacheLease *lease, const char *build_id, char *error, size_t capacity);
void ws_cache_release(WsCacheLease *lease);
/* Non-waiting locks; bounded scan/delete/time, no symlink traversal. Partial
 * progress is retained on failure. Caller logs actual failure at its boundary. */
bool ws_cache_prune(WsCache *cache, const WsCachePruneOptions *options,
                    WsCachePruneResult *result, char *error, size_t capacity);
#endif
