#define _POSIX_C_SOURCE 200809L
#include "wsio/reactor.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <sys/event.h>
#include <time.h>
#else
#include <sys/epoll.h>
#endif

struct WsReactor {
    int fd;
};
WsReactor *ws_reactor_create(char *error, size_t capacity) {
    WsReactor *r = calloc(1, sizeof *r);
    if (!r) {
        if (capacity)
            snprintf(error, capacity, "NET_MEMORY");
        return NULL;
    }
#if defined(__APPLE__)
    r->fd = kqueue();
    if (r->fd >= 0 && fcntl(r->fd, F_SETFD, FD_CLOEXEC)) {
        int saved = errno;
        close(r->fd);
        r->fd = -1;
        errno = saved;
    }
#else
    r->fd = epoll_create1(EPOLL_CLOEXEC);
#endif
    if (r->fd < 0) {
        if (capacity)
            snprintf(error, capacity, "NET_REACTOR: %s", strerror(errno));
        free(r);
        return NULL;
    }
    return r;
}
void ws_reactor_destroy(WsReactor *r) {
    if (r) {
        close(r->fd);
        free(r);
    }
}
int ws_reactor_update(WsReactor *r, int fd, uint64_t token, unsigned previous, unsigned interests) {
    if (previous == interests)
        return 0;
#if defined(__APPLE__)
    const unsigned bits[2] = {WS_REACTOR_READ, WS_REACTOR_WRITE};
    const int16_t filters[2] = {EVFILT_READ, EVFILT_WRITE};
    for (unsigned i = 0; i < 2; i++)
        if ((previous & bits[i]) != (interests & bits[i])) {
            struct kevent change;
            EV_SET(&change, (uintptr_t)fd, filters[i], interests & bits[i] ? EV_ADD | EV_ENABLE : EV_DELETE,
                   0, 0, (void *)(uintptr_t)token);
            if (kevent(r->fd, &change, 1, NULL, 0, NULL) < 0 && !(errno == ENOENT && !(interests & bits[i])))
                return -1;
        }
    return 0;
#else
    struct epoll_event event = {0};
    event.data.u64 = token;
    if (interests & WS_REACTOR_READ)
        event.events |= EPOLLIN | EPOLLRDHUP;
    if (interests & WS_REACTOR_WRITE)
        event.events |= EPOLLOUT;
    int operation = !interests ? EPOLL_CTL_DEL : !previous ? EPOLL_CTL_ADD : EPOLL_CTL_MOD;
    if (epoll_ctl(r->fd, operation, fd, &event) < 0) {
        if (operation == EPOLL_CTL_DEL && errno == ENOENT)
            return 0;
        return -1;
    }
    return 0;
#endif
}
void ws_reactor_remove(WsReactor *r, int fd, unsigned previous) {
    if (previous)
        (void)ws_reactor_update(r, fd, 0, previous, 0);
}
int ws_reactor_wait(WsReactor *r, int wait_ms, WsReactorEvent *out, size_t capacity) {
    if (!r || !out || !capacity || wait_ms < -1) {
        errno = EINVAL;
        return -1;
    }
    if (capacity > 128)
        capacity = 128;
#if defined(__APPLE__)
    struct kevent events[128];
    struct timespec timeout = {.tv_sec = wait_ms / 1000, .tv_nsec = (wait_ms % 1000) * 1000000L};
    int count = kevent(r->fd, NULL, 0, events, (int)capacity, wait_ms < 0 ? NULL : &timeout);
    if (count < 0)
        return errno == EINTR ? 0 : -1;
    for (int i = 0; i < count; i++) {
        out[i].token = (uint64_t)(uintptr_t)events[i].udata;
        out[i].events = events[i].filter == EVFILT_READ ? WS_REACTOR_READ : WS_REACTOR_WRITE;
        if (events[i].flags & EV_ERROR)
            out[i].events |= WS_REACTOR_ERROR;
        if (events[i].flags & EV_EOF)
            out[i].events |= WS_REACTOR_HUP;
    }
#else
    struct epoll_event events[128];
    int count = epoll_wait(r->fd, events, (int)capacity, wait_ms);
    if (count < 0)
        return errno == EINTR ? 0 : -1;
    for (int i = 0; i < count; i++) {
        unsigned flags = events[i].events;
        out[i].token = events[i].data.u64;
        out[i].events = 0;
        if (flags & EPOLLIN)
            out[i].events |= WS_REACTOR_READ;
        if (flags & EPOLLOUT)
            out[i].events |= WS_REACTOR_WRITE;
        if (flags & EPOLLERR)
            out[i].events |= WS_REACTOR_ERROR;
        if (flags & (EPOLLHUP | EPOLLRDHUP))
            out[i].events |= WS_REACTOR_HUP;
    }
#endif
    return count;
}
