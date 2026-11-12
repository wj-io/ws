#ifndef WS_LOG_SECTION_CONFIG_H
#define WS_LOG_SECTION_CONFIG_H
#include "log.h"
#include "conf/conf.h"
#include <stddef.h>
typedef struct WsLogConfig WsLogConfig;
/* Load the already accepted global [log] section before module initialization.
 * Missing section uses builtin defaults. No configuration-file I/O, MQ or yield;
 * applying output configuration may open log destination files.
 * Registry/logger must outlive this controller; directory is copied.
 * Returns NULL with a bounded error on failure; owner thread only. */
WsLogConfig *ws_log_config_create(WsLogger *logger, WsConfRegistry *registry,
                                  const char *directory, char *error, size_t capacity);
void ws_log_config_destroy(WsLogConfig *config);
/* Re-read the accepted cache, never configuration files. Output files may be
 * preopened. Atomic baseline replacement preserves
 * runtime overrides; missing section resets the baseline to builtin defaults.
 * Returns 1 on success, 0 with error on failure, retaining the old baseline.
 * Does not throw/yield. Failure is logged once at this boundary. */
int ws_log_config_reload(WsLogConfig *config, char *error, size_t capacity);
/* Push an independent status table. May allocate/throw; protect this call. */
int ws_log_config_push_state(lua_State *L, const WsLogConfig *config);
#endif
