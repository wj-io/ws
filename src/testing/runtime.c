/* A separate executor instantiation of the same scheduler/VM core.
 * Production runtime.o is compiled without WS_RUNTIME_TESTING, so it has no
 * test state, profiler branches, or test observer calls in its hot paths.
 * The single ws binary dispatches test/bench to this executor explicitly.
 */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#define WS_RUNTIME_TESTING 1
#include "loader_names.inc"
#include "testing.h"
#include "diagnostics/profiler.h"
#include "ws_test_lua.h"
#include <fcntl.h>
#include <sys/stat.h>
#include "../runtime.c"

#include "runtime_execute.inc"
