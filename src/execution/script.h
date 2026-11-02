#ifndef WS_EXECUTION_SCRIPT_H
#define WS_EXECUTION_SCRIPT_H

/* Arguments exclude "ws run". Strictly compile one WS script and dependencies,
 * then execute an immutable generation in a separate process and Lua VM.
 * stdin/stdout/stderr and the invocation working directory are inherited.
 * Returns 0 success, 1 source/script error, 2 invocation/resource/timeout error,
 * or 128 + signal for cancellation. Does not interpret service configurations.
 */
int ws_script_main(int argc, char **argv);

#endif
