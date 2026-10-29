#ifndef WS_RUNTIME_H
#define WS_RUNTIME_H

int ws_runtime_run(const char *configuration_path, unsigned long long max_steps);
/* Optional local diagnostic control; NULL is the ordinary production path. */
int ws_runtime_run_monitored(const char *configuration_path,
                             unsigned long long max_steps, const char *socket_path);
void ws_runtime_print_version(void);

#endif
