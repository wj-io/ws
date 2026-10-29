#include "runtime.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--version")) {
        ws_runtime_print_version();
        return 0;
    }
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("Usage: ws [--max-steps N] CONFIG.lua\n"
             "       ws --version\n"
             "Runs one worker with an independent Lua 5.5.1 VM per module instance.");
        return 0;
    }
    unsigned long long max_steps = 1000000;
    const char *path = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--max-steps") && i + 1 < argc) {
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
    return ws_runtime_run(path, max_steps);
}
