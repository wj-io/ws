#ifndef WS_NET_REACTOR_H
#define WS_NET_REACTOR_H
#include <stddef.h>
#include <stdint.h>

typedef struct WsReactor WsReactor;
enum { WS_REACTOR_READ = 1, WS_REACTOR_WRITE = 2, WS_REACTOR_ERROR = 4, WS_REACTOR_HUP = 8 };
typedef struct WsReactorEvent {
    uint64_t token;
    unsigned events;
} WsReactorEvent;

/* Worker-thread confined. Tokens are copied into events, never dereferenced.
 * Every descriptor must already be nonblocking. No Lua calls or callbacks. */
WsReactor *ws_reactor_create(char *error, size_t capacity);
void ws_reactor_destroy(WsReactor *reactor);
int ws_reactor_update(WsReactor *, int fd, uint64_t token, unsigned previous, unsigned interests);
void ws_reactor_remove(WsReactor *, int fd, unsigned previous);
/* Milliseconds; 0 is nonblocking, -1 waits indefinitely. Returns count or -1. */
int ws_reactor_wait(WsReactor *, int wait_ms, WsReactorEvent *, size_t capacity);
#endif
