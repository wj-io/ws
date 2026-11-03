#ifndef WS_EXTENSION_IO_DISPATCH_H
#define WS_EXTENSION_IO_DISPATCH_H
#include <stddef.h>
#include "wsio/api.h"
/* Initialize the canonical process-wide provider before any forwarded core
 * operation. Returns1 success/0 failure. Normal startup resolves the library
 * relative to the actual executable: ../lib/libwsio.so (Linux), .dylib (macOS).
 * No cwd/env lookup and no static fallback. Repeated runtimes share only this
 * immutable API/provider; pools/reactors remain per Runtime. */
int ws_io_initialize(char *error,size_t capacity);
/* Explicit trusted library path, intended for C embedding/testing. Same
 * canonical-provider constraints apply. Accepted providers never unload. */
int ws_io_initialize_at(const char *path,char *error,size_t capacity);
/* Borrowed table after successful initialization. Calling before init is an
 * embedding/programming error, terminates rather than silently loading code. */
const WsIoApiV1 *ws_io_api(void);
#endif
