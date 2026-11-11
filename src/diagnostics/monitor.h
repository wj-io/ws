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
/* Refuses any existing path; binds a mode-0600 Unix socket before listening.
 * Only the creating owner thread may poll/destroy or use callback Lua APIs. */
WsMonitor *ws_monitor_create(const char *path, char *error, size_t capacity);
/* Nonblocking; called at scheduler and optional instruction safety points.
 * At most eight bounded clients and one collection. A disconnected collector
 * ends its collection. Only profile collection requests are accepted. */
void ws_monitor_poll(WsMonitor *monitor, void *context,
                     WsMonitorStart start, WsMonitorFinish finish);
void ws_monitor_destroy(WsMonitor *monitor);
/* CLI args exclude the leading "ws monitor". Reports are opt-in. */
int ws_monitor_main(int argc, char **argv);

#endif
