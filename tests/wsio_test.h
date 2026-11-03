#ifndef WS_TEST_WSIO_H
#define WS_TEST_WSIO_H
#include "extension/io_dispatch.h"
#include <stdio.h>
#include <stdlib.h>
static inline void initialize_test_wsio(void) {
    char error[1024];
    if (!ws_io_initialize(error, sizeof error)) {
        fprintf(stderr, "%s\n", error);
        exit(EXIT_FAILURE);
    }
}
#endif
