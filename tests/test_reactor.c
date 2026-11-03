#define _POSIX_C_SOURCE 200809L
#include "net/reactor.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

#include "wsio_test.h"
int main(void) {
    initialize_test_wsio();
    char error[256];
    WsReactor *r = ws_reactor_create(error, sizeof error);
    assert(r);
    int pair[2];
    assert(!socketpair(AF_UNIX, SOCK_STREAM, 0, pair));
    for (unsigned i = 0; i < 2; i++) {
        int flags = fcntl(pair[i], F_GETFL, 0);
        assert(flags >= 0);
        assert(!fcntl(pair[i], F_SETFL, flags | O_NONBLOCK));
    }
    assert(!ws_reactor_update(r, pair[0], 101, 0, WS_REACTOR_READ));
    WsReactorEvent events[8];
    assert(ws_reactor_wait(r, 0, events, 8) == 0);
    assert(write(pair[1], "xy", 2) == 2);
    assert(ws_reactor_wait(r, 50, events, 8) > 0);
    assert(events[0].token == 101);
    assert(events[0].events & WS_REACTOR_READ);
    char byte;
    assert(read(pair[0], &byte, 1) == 1);
    /* Both backends must report residual readable data again without rearm. */
    assert(ws_reactor_wait(r, 0, events, 8) > 0);
    assert(events[0].token == 101);
    assert(read(pair[0], &byte, 1) == 1);
    assert(ws_reactor_wait(r, 0, events, 8) == 0);
    ws_reactor_remove(r, pair[0], WS_REACTOR_READ);
    assert(!ws_reactor_update(r, pair[0], 202, 0, WS_REACTOR_READ));
    assert(write(pair[1], "z", 1) == 1);
    assert(ws_reactor_wait(r, 50, events, 8) > 0);
    assert(events[0].token == 202);
    close(pair[1]);
    assert(ws_reactor_wait(r, 50, events, 8) > 0);
    assert(events[0].events & (WS_REACTOR_READ | WS_REACTOR_HUP));
    ws_reactor_remove(r, pair[0], WS_REACTOR_READ);
    close(pair[0]);
    ws_reactor_destroy(r);
    puts("reactor: level readiness, token replacement, EOF passed");
    return 0;
}
