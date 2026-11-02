#ifndef WS_DIAGNOSTICS_MONITOR_H
#define WS_DIAGNOSTICS_MONITOR_H

#include <stddef.h>
#include "lua.h"

typedef struct WsMonitor WsMonitor;
typedef int (*WsMonitorStart)(void *context, const char *mode,
                             const char *filter, char *error, size_t capacity);
/* Detach/stop before constructing the result. Even if Lua allocation fails,
 * the implementation must free collector buffers and restore control hooks.
 * Success pushes one plain {profile=...} table and returns 1. */
typedef int (*WsMonitorFinish)(void *context, lua_State *output,
                              const char *stop_reason);
/* Pure-data short command. Receives a table at request_index; push one plain
 * response table and return 1. Called inside a protected Lua boundary on the
 * owner thread. Must not yield or retain request/response Lua values. */
typedef int (*WsMonitorControl)(void *context, lua_State *output, int request_index);

/* Refuses any existing path; binds a mode-0600 Unix socket before listening.
 * Only the creating owner thread may poll/destroy or use callback Lua APIs. */
WsMonitor *ws_monitor_create(const char *path, char *error, size_t capacity);
/* Nonblocking; called at scheduler and optional instruction safety points.
 * At most eight bounded clients and one collection. A disconnected collector
 * ends its collection. This compatibility entry rejects short controls. */
void ws_monitor_poll(WsMonitor *monitor, void *context,
                     WsMonitorStart start, WsMonitorFinish finish);
/* Same socket and profiler wire format; {action="log",op=...} requests use
 * control. Short commands remain responsive while a collection is active. */
void ws_monitor_poll_control(WsMonitor *monitor, void *context,
                             WsMonitorStart start, WsMonitorFinish finish,
                             WsMonitorControl control);
void ws_monitor_destroy(WsMonitor *monitor);
/* CLI args exclude the leading "ws monitor". Reports are opt-in. */
int ws_monitor_main(int argc, char **argv);
/* CLI arguments exclude the leading "ws log". JSON response on stdout;
 * exit 0 on success, 2 on invalid input/transport failure/rejected command. */
int ws_log_main(int argc, char **argv);

#endif
