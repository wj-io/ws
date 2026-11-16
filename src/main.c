#include "runtime.h"
#include "testing/testing.h"
#include "diagnostics/monitor.h"
#include "diagnostics/report.h"
#include "diagnostics/fault.h"
#include "compiler/compiler.h"
#include "generation/generation.h"
#include "execution/script.h"
#include "native/export.h"
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

int main(int argc, char **argv) {
    char fault_error[256];
    if (!ws_fault_install(fault_error, sizeof fault_error)) {
        fprintf(stderr, "%s\n", fault_error); return 2;
    }
    if (argc >= 2 && (!strcmp(argv[1], "test") || !strcmp(argv[1], "bench")))
        return ws_testing_main(argc - 2, argv + 2, !strcmp(argv[1], "bench"));
    if (argc >= 2 && (!strcmp(argv[1], "check") || !strcmp(argv[1], "build")))
        return ws_compiler_main(argc - 2, argv + 2, !strcmp(argv[1], "build"));
    if (argc >= 2 && !strcmp(argv[1], "gen"))
        return ws_generation_main(argc - 2, argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "run"))
        return ws_script_main(argc - 2, argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "native"))
        return ws_native_main(argc - 2, argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "monitor"))
        return ws_monitor_main(argc - 2, argv + 2);
    if (argc >= 2 && !strcmp(argv[1], "report"))
        return ws_report_main(argc - 2, argv + 2);
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        ws_runtime_print_version();
        ws_compiler_print_version();
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("Usage: ws [--max-steps N] [--admin-socket PATH] [CONFIG.ws|CONFIG.lua]\n"
             "          [--mod NAME ...]\n"
             "          [--conf FILE ...]\n"
             "          [--debug-connect PATH] [--debug-wait]\n"
             "          [--debug-signal USR1|USR2] [--no-signal-debug]\n"
             "       ws --version\n"
             "       ws check|build [--project DIR] [--json] [FILE.ws ...]\n"
             "       ws test|bench [--project DIR] [--module NAME] [--path PATH]\n"
             "                     [--config ws.tests.ws] [--report-dir DIR]\n"
             "       ws gen [--project DIR] [--module NAME] [--path PATH] [-- ARGS...]\n"
             "       ws run [--project DIR] [--timeout-ms N] [--memory-mb N] FILE.ws [-- ARGS...]\n"
             "       ws native export LIBRARY --out DIR\n"
             "       ws monitor --socket PATH [--profile MODE] [--report-dir DIR]\n"
             "       ws report RUN [--baseline BASE] [--report-dir DIR]\n"
             "Runs one worker with an independent Lua 5.5.1 VM per module instance.\n"
             "--mod telnet_debug starts the Telnet console; --mod http_debug starts the Web console.\n"
             "SIGUSR1 enables debug on demand by default; reads initial-cwd debug.conf.\n"
             "--no-signal-debug disables signal activation; --debug-signal selects USR1 or USR2.\n"
             "A configuration is optional when --mod is specified.\n"
             "Scheduler rounds are unlimited unless --max-steps N (positive) is specified.");
        return 0;
    }
    unsigned long long max_steps = 0;
    const char *path = NULL;
    WsRuntimeOptions options = {0};
    const char *startup_modules[128];
    options.startup_modules = startup_modules;
    const char *configuration_files[128];
    options.configuration_files = configuration_files;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--mod")) {
            if (i + 1 >= argc || !argv[i + 1][0] || argv[i + 1][0] == '-') {
                fputs("--mod requires a system module name\n", stderr); return 2;
            }
            if (options.startup_module_count == sizeof startup_modules / sizeof startup_modules[0]) {
                fputs("at most 128 --mod options are allowed\n", stderr); return 2;
            }
            startup_modules[options.startup_module_count++] = argv[++i];
        } else if (!strcmp(argv[i], "--conf")) {
            if (i+1>=argc || !argv[i+1][0] || argv[i+1][0]=='-') {
                fputs("--conf requires a configuration data file\n",stderr); return 2;
            }
            if (options.configuration_file_count==sizeof configuration_files/sizeof configuration_files[0]) {
                fputs("at most 128 --conf options are allowed\n",stderr); return 2;
            }
            configuration_files[options.configuration_file_count++]=argv[++i];
        } else if (!strcmp(argv[i], "--cache-dir")) {
            if(i+1>=argc||!argv[i+1][0]||argv[i+1][0]=='-'){fputs("--cache-dir requires DIR\n",stderr);return 2;}
            options.cache_directory=argv[++i];
        } else if (!strcmp(argv[i], "--admin-socket") && i + 1 < argc) {
            options.admin_socket = argv[++i];
        } else if (!strcmp(argv[i], "--debug-connect") && i + 1 < argc) {
            options.debug_connect = argv[++i];
        } else if (!strcmp(argv[i], "--debug-wait")) {
            options.debug_wait = 1;
        } else if (!strcmp(argv[i], "--no-signal-debug")) {
            options.disable_signal_debug = 1;
        } else if (!strcmp(argv[i], "--debug-signal")) {
            if (++i >= argc) { fputs("--debug-signal requires USR1 or USR2\n", stderr); return 2; }
            if (!strcmp(argv[i], "USR1") || !strcmp(argv[i], "SIGUSR1")) options.debug_signal = SIGUSR1;
            else if (!strcmp(argv[i], "USR2") || !strcmp(argv[i], "SIGUSR2")) options.debug_signal = SIGUSR2;
            else { fputs("--debug-signal requires USR1 or USR2\n", stderr); return 2; }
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
            fputs("Usage: ws [--mod NAME ...] [--max-steps N] [CONFIG.ws|CONFIG.lua]\n", stderr);
            return 2;
        } else path = argv[i];
    }
    if (!path && !options.startup_module_count) {
        fputs("Usage: ws [--mod NAME ...] [--max-steps N] [CONFIG.ws|CONFIG.lua]\n", stderr);
        return 2;
    }
    if (options.debug_wait && !options.debug_connect) {
        fputs("--debug-wait requires --debug-connect\n", stderr); return 2;
    }
    return ws_runtime_run_options(path, max_steps, &options);
}
