#ifndef WS_DEBUG_SIGNAL_H
#define WS_DEBUG_SIGNAL_H
#include <stddef.h>
typedef struct WsDebugSignal WsDebugSignal;
/* Process-wide optional SIGUSR1/SIGUSR2 reservation. Zero selects SIGUSR1.
 * Owner thread only; rejects concurrent owners and existing non-default
 * dispositions. Saves/restores the selected signal mask and disposition.
 * Handler only sets a coalescing lock-free atomic flag, without allocation/I/O.
 * Returns NULL with a bounded safe error on failure. */
WsDebugSignal *ws_debug_signal_create(int number, char *error, size_t capacity);
/* Consume a pending notification, coalescing repeats. Owner thread only.
 * NULL returns zero; does not read configuration or execute Lua. */
int ws_debug_signal_take(WsDebugSignal *signal);
/* Restore registration on the owner thread; NULL is harmless. Does not
 * overwrite a disposition explicitly replaced by the embedding host. */
void ws_debug_signal_destroy(WsDebugSignal *signal);
#endif
