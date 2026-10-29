#ifndef WS_TESTING_H
#define WS_TESTING_H

#include <stdint.h>
#include "lua.h"

/* Internal test supervisor/runtime protocol; not a business Lua API. */
typedef struct WsTestHooks {
    void *context;
    void (*phase)(void *context, const char *phase, uint64_t budget_ms);
} WsTestHooks;

/* Called in a supervised child. spec is a frozen, data-only plan entry.
 * phase is collect, case or bench. Pushes one data-only result table.
 * The caller must still enforce a process-wide monotonic deadline. */
int ws_runtime_test_execute(lua_State *control, int spec, const char *phase,
                            const char *case_name, const WsTestHooks *hooks);

/* argc/argv contain the command's arguments after test/bench. */
int ws_testing_main(int argc, char **argv, int benchmark);

#endif
