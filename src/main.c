#include "runtime.h"
#include "testing/testing.h"
#include "diagnostics/monitor.h"
#include "diagnostics/report.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc >= 2 && (!strcmp(argv[1], "test") || !strcmp(argv[1], "bench")))
        return ws_testing_main(argc - 2, argv + 2, !strcmp(argv[1], "bench"));
    if (argc >= 2 && !strcmp(argv[1], "monitor"))
        return ws_monitor_main(argc - 2, argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "report"))
        return ws_report_main(argc - 2, argv + 2);
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        ws_runtime_print_version();
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("Usage: ws [--max-steps N] CONFIG.lua\n"
             "       ws --version\n"
             "       ws test|bench [--config ws.test.lua] [--report-dir DIR]\n"
             "       ws monitor --socket PATH [--profile MODE] [--report-dir DIR]\n"
             "       ws report RUN [--baseline BASE] [--report-dir DIR]\n"
             "Runs one worker with an independent Lua 5.5.1 VM per module instance.");
        return 0;
    }
    unsigned long long max_steps = 1000000;
    const char *path = NULL;
    const char *admin_socket = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--admin-socket") && i + 1 < argc) {
            admin_socket = argv[++i];
        } else if (!strcmp(argv[i], "--max-steps") && i + 1 < argc) {
            char *end;
            errno = 0;
            const char *text = argv[++i];
            max_steps = strtoull(text, &end, 10);
            if (errno || !*text || *text == '-' || *end || !max_steps) {
                fputs("invalid --max-steps value\n", stderr);
                return 2;
            }
        } else if (argv[i][0] == '-' || path) {
            fputs("Usage: ws [--max-steps N] CONFIG.lua\n", stderr);
            return 2;
        } else path = argv[i];
    }
    if (!path) {
        fputs("Usage: ws [--max-steps N] CONFIG.lua\n", stderr);
        return 2;
    }
    return admin_socket ? ws_runtime_run_monitored(path, max_steps, admin_socket) : ws_runtime_run(path, max_steps);
}
