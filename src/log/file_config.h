#ifndef WS_LOG_FILE_CONFIG_H
#define WS_LOG_FILE_CONFIG_H
#include "log.h"
#include <stddef.h>
typedef struct WsLogFile WsLogFile;
/* Read YAML/INI data into the caller's control Lua state, preserving previous
 * stack values and pushing one plain configuration table. Absolute path only.
 * Opens trusted standard libraries; never call on a business VM. Protect this
 * allocating operation. Does not apply a logger configuration. */
int ws_log_file_read(lua_State *L, const char *path);
/* Absolute data-file path; interval 0 disables watching, otherwise 50..60000ms.
 * Initial parse/validation is synchronous. Failure creates no controller. */
WsLogFile *ws_log_file_create(WsLogger *logger, const char *path, unsigned interval_ms,
                              char *error, size_t capacity);
void ws_log_file_destroy(WsLogFile *file);
/* Owner-thread functions. A failed candidate preserves the current baseline.
 * tick returns -1 on reload failure, 0 unchanged, 1 committed. Timers alone
 * must not extend runtime lifetime. */
int ws_log_file_reload(WsLogFile *file, char *error, size_t capacity);
int ws_log_file_tick(WsLogFile *file, uint64_t now_ms, char *error, size_t capacity);
/* Push one pure-data status table; protect against Lua allocation failure. */
int ws_log_file_push_state(lua_State *L, const WsLogFile *file);
#endif
