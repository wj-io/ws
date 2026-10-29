#ifndef WS_DIAGNOSTICS_REPORT_H
#define WS_DIAGNOSTICS_REPORT_H

#include "lua.h"

/* Write an explicitly requested, offline report. summary is a plain table
 * with a results array. Each result may contain a profiler snapshot under
 * profile. Returns 1 on success, 0 on I/O or serialization failure. */
int ws_report_write(lua_State *L, int summary, const char *directory);
/* Offline report CLI, arguments exclude the leading "ws report". */
int ws_report_main(int argc, char **argv);

#endif
