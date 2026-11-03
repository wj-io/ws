#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700
#include "wsio/net.h"
#include "wsio/bytebuf.h"
#include "wsio/reactor.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

enum { S_LISTEN = 1, S_CONNECTING, S_STREAM, S_UDP, MAX_READ = 1048576, MAX_DATAGRAM = 65507 };
typedef struct Socket {
    int fd, kind;
    uint64_t owner, token;
    unsigned interests;
    bool eof, write_closed, connected;
    WsNetOp *read, *write;
} Socket;
struct WsNetOp {
    WsNet *net;
    uint64_t owner, handle, deadline;
    void *context;
    enum WsNetOpKind kind;
    bool done, queued, truncated, has_address;
    char error[64];
    int system_error;
    size_t bytes, total, max_bytes;
    WsBufPin *pin;
    WsByteBuf *buffer;
    WsNetAddress address;
    WsNetHandle result_socket;
    WsNetOp *next, *completion_next;
};
struct WsNet {
    WsNetLimits limits;
    WsReactor *reactor;
    Socket *sockets;
    uint64_t next_token;
    size_t socket_count, pending, write_bytes;
    WsNetOp *operations, *completed, *completed_tail;
};
static int failed(WsNetError *error, const char *code, int number) {
    if (error) {
        error->code = code;
        error->system_error = number;
    }
    return -1;
}
static void clear_error(WsNetError *error) {
    if (error) {
        error->code = NULL;
        error->system_error = 0;
    }
}
void ws_net_limits_default(WsNetLimits *l) {
    *l = (WsNetLimits){4096,  1024, 4096,   64u * 1024u * 1024u, 16u * 1024u * 1024u, 4u * 1024u * 1024u,
                       30000, 128,  1048576};
}
int ws_net_limits_validate(const WsNetLimits *l, char *error, size_t capacity) {
    bool ok = l && l->max_sockets && l->max_sockets <= 1048576 && l->max_sockets_per_owner &&
              l->max_sockets_per_owner <= l->max_sockets && l->max_pending && l->max_pending <= 1048576 &&
              l->max_write_bytes && l->max_write_bytes <= SIZE_MAX / 2 && l->max_write_bytes_per_owner &&
              l->max_write_bytes_per_owner <= l->max_write_bytes && l->max_write_bytes_per_socket &&
              l->max_write_bytes_per_socket <= l->max_write_bytes_per_owner && l->default_timeout_ms &&
              l->default_timeout_ms <= 3600000 && l->max_ops_per_poll && l->max_ops_per_poll <= 4096 &&
              l->max_bytes_per_poll >= MAX_DATAGRAM && l->max_bytes_per_poll <= 64u * 1024u * 1024u;
    if (!ok && capacity)
        snprintf(error, capacity, "NET_ARGUMENT: invalid network limits");
    return ok ? 1 : 0;
}
WsNet *ws_net_create(const WsNetLimits *limits, char *error, size_t capacity) {
    WsNetLimits defaults;
    if (!limits) {
        ws_net_limits_default(&defaults);
        limits = &defaults;
    }
    if (!ws_net_limits_validate(limits, error, capacity))
        return NULL;
    WsNet *n = calloc(1, sizeof *n);
    if (!n)
        goto memory;
    n->limits = *limits;
    n->sockets = calloc(limits->max_sockets, sizeof *n->sockets);
    if (!n->sockets) {
        free(n);
        goto memory;
    }
    n->reactor = ws_reactor_create(error, capacity);
    if (!n->reactor) {
        free(n->sockets);
        free(n);
        return NULL;
    }
    return n;
memory:
    if (capacity)
        snprintf(error, capacity, "NET_MEMORY");
    return NULL;
}
static Socket *find_socket(WsNet *n, WsNetHandle handle) {
    if (n && handle)
        for (size_t i = 0; i < n->limits.max_sockets; i++)
            if (n->sockets[i].kind && n->sockets[i].token == handle)
                return &n->sockets[i];
    return NULL;
}
static Socket *owned_socket(WsNet *n, uint64_t owner, WsNetHandle handle, WsNetError *error) {
    Socket *s = find_socket(n, handle);
    if (!s) {
        failed(error, "NET_CLOSED", 0);
        return NULL;
    }
    if (!owner || s->owner != owner) {
        failed(error, "NET_OWNER", 0);
        return NULL;
    }
    return s;
}
static bool write_kind(enum WsNetOpKind kind) {
    return kind == WS_NET_CONNECT || kind == WS_NET_WRITE || kind == WS_NET_SENDTO;
}
static size_t queued_bytes(const WsNetOp *op) {
    return !op->done && (op->kind == WS_NET_WRITE || op->kind == WS_NET_SENDTO) ? op->total - op->bytes : 0;
}
void ws_net_stats(const WsNet *n, uint64_t owner, WsNetStats *out) {
    *out = (WsNetStats){0};
    if (!n)
        return;
    if (!owner) {
        out->sockets = n->socket_count;
        out->pending = n->pending;
        out->write_bytes = n->write_bytes;
        return;
    }
    for (size_t i = 0; i < n->limits.max_sockets; i++)
        if (n->sockets[i].kind && n->sockets[i].owner == owner)
            ++out->sockets;
    for (WsNetOp *op = n->operations; op; op = op->next)
        if (op->owner == owner) {
            ++out->pending;
            out->write_bytes += queued_bytes(op);
        }
}
static int arm(WsNet *n, Socket *s) {
    unsigned interests = (s->read ? WS_REACTOR_READ : 0) | (s->write ? WS_REACTOR_WRITE : 0);
    if (ws_reactor_update(n->reactor, s->fd, s->token, s->interests, interests))
        return -1;
    s->interests = interests;
    return 0;
}
static void close_socket(WsNet *, Socket *, const char *);
static void finish(WsNetOp *op, const char *code, int number) {
    if (op->done)
        return;
    WsNet *n = op->net;
    n->write_bytes -= queued_bytes(op);
    op->done = true;
    if (code)
        snprintf(op->error, sizeof op->error, "%s", code);
    op->system_error = number;
    Socket *s = find_socket(n, op->handle);
    if (s) {
        if (s->read == op)
            s->read = NULL;
        if (s->write == op)
            s->write = NULL;
        if (arm(n, s)) {
            if (!*op->error)
                snprintf(op->error, sizeof op->error, "NET_REACTOR");
            op->system_error = errno;
            if (op->result_socket == s->token)
                op->result_socket = 0;
            close_socket(n, s, "NET_REACTOR");
        }
    }
    op->queued = true;
    if (n->completed_tail)
        n->completed_tail->completion_next = op;
    else
        n->completed = op;
    n->completed_tail = op;
}
static void close_socket(WsNet *n, Socket *s, const char *reason) {
    WsNetOp *read = s->read, *write = s->write;
    ws_reactor_remove(n->reactor, s->fd, s->interests);
    close(s->fd);
    memset(s, 0, sizeof *s);
    --n->socket_count;
    if (read)
        finish(read, reason, 0);
    if (write && write != read)
        finish(write, reason, 0);
}
static int configure_fd(int fd, bool stream) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) || fcntl(fd, F_SETFD, FD_CLOEXEC))
        return -1;
    int one = 1;
#ifdef SO_NOSIGPIPE
    if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one))
        return -1;
#endif
    if (stream && setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one))
        return -1;
    return 0;
}
static Socket *adopt(WsNet *n, uint64_t owner, int fd, int kind, WsNetError *error) {
    WsNetStats stats;
    ws_net_stats(n, owner, &stats);
    if (!owner) {
        failed(error, "NET_OWNER", 0);
        return NULL;
    }
    if (n->socket_count == n->limits.max_sockets || stats.sockets >= n->limits.max_sockets_per_owner) {
        failed(error, "NET_LIMIT", 0);
        return NULL;
    }
    if (n->next_token == UINT64_MAX) {
        failed(error, "NET_HANDLE_EXHAUSTED", 0);
        return NULL;
    }
    for (size_t i = 0; i < n->limits.max_sockets; i++)
        if (!n->sockets[i].kind) {
            Socket *s = &n->sockets[i];
            *s = (Socket){.fd = fd, .kind = kind, .owner = owner, .token = ++n->next_token};
            ++n->socket_count;
            return s;
        }
    failed(error, "NET_LIMIT", 0);
    return NULL;
}
int ws_net_address_parse(const char *numeric, unsigned port, WsNetAddress *out, WsNetError *error) {
    clear_error(error);
    if (!numeric || !out || port > 65535)
        return failed(error, "NET_ADDRESS", 0);
    *out = (WsNetAddress){.port = (uint16_t)port};
    if (inet_pton(AF_INET, numeric, out->bytes) == 1) {
        out->family = 4;
        return 0;
    }
    char host[INET6_ADDRSTRLEN + 1];
    const char *zone = strchr(numeric, '%');
    if (zone) {
        size_t length = (size_t)(zone - numeric);
        if (!length || length >= sizeof host)
            return failed(error, "NET_ADDRESS", 0);
        memcpy(host, numeric, length);
        host[length] = 0;
        char *end;
        errno = 0;
        unsigned long id = strtoul(zone + 1, &end, 10);
        if (errno || !zone[1] || zone[1] < '0' || zone[1] > '9' || *end || id > UINT32_MAX)
            return failed(error, "NET_ADDRESS", 0);
        out->scope_id = (uint32_t)id;
        numeric = host;
    }
    if (inet_pton(AF_INET6, numeric, out->bytes) == 1) {
        out->family = 6;
        return 0;
    }
    return failed(error, "NET_ADDRESS", 0);
}
int ws_net_address_format(const WsNetAddress *a, char *host, size_t capacity) {
    if (!a || !host || capacity > UINT_MAX) {
        errno = EINVAL;
        return -1;
    }
    char base[INET6_ADDRSTRLEN];
    if (!inet_ntop(a->family == 4   ? AF_INET
                   : a->family == 6 ? AF_INET6
                                    : AF_UNSPEC,
                   a->bytes, base, sizeof base))
        return -1;
    int count = a->family == 6 && a->scope_id ? snprintf(host, capacity, "%s%%%u", base, a->scope_id)
                                              : snprintf(host, capacity, "%s", base);
    return count >= 0 && (size_t)count < capacity ? 0 : -1;
}
static int sockaddr_of(const WsNetAddress *a, struct sockaddr_storage *storage, socklen_t *size) {
    memset(storage, 0, sizeof *storage);
    if (!a)
        return -1;
    if (a->family == 4) {
        struct sockaddr_in *p = (struct sockaddr_in *)storage;
        p->sin_family = AF_INET;
        p->sin_port = htons(a->port);
        memcpy(&p->sin_addr, a->bytes, 4);
        *size = sizeof *p;
        return 0;
    }
    if (a->family == 6) {
        struct sockaddr_in6 *p = (struct sockaddr_in6 *)storage;
        p->sin6_family = AF_INET6;
        p->sin6_port = htons(a->port);
        p->sin6_scope_id = a->scope_id;
        memcpy(&p->sin6_addr, a->bytes, 16);
        *size = sizeof *p;
        return 0;
    }
    return -1;
}
static void address_of(const struct sockaddr_storage *storage, WsNetAddress *out) {
    memset(out, 0, sizeof *out);
    if (storage->ss_family == AF_INET) {
        const struct sockaddr_in *p = (const struct sockaddr_in *)storage;
        out->family = 4;
        out->port = ntohs(p->sin_port);
        memcpy(out->bytes, &p->sin_addr, 4);
    } else if (storage->ss_family == AF_INET6) {
        const struct sockaddr_in6 *p = (const struct sockaddr_in6 *)storage;
        out->family = 6;
        out->port = ntohs(p->sin6_port);
        out->scope_id = p->sin6_scope_id;
        memcpy(out->bytes, &p->sin6_addr, 16);
    }
}
static Socket *open_socket(WsNet *n, uint64_t owner, const WsNetAddress *a, int kind, WsNetError *error) {
    if (!a || (a->family != 4 && a->family != 6)) {
        failed(error, "NET_ADDRESS", 0);
        return NULL;
    }
    int fd = socket(a->family == 4 ? AF_INET : AF_INET6, kind == S_UDP ? SOCK_DGRAM : SOCK_STREAM, 0);
    if (fd < 0) {
        failed(error, "NET_IO", errno);
        return NULL;
    }
    if (configure_fd(fd, kind != S_UDP)) {
        int saved = errno;
        close(fd);
        failed(error, "NET_IO", saved);
        return NULL;
    }
    if (a->family == 6) {
        int one = 1;
        if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof one)) {
            int saved = errno;
            close(fd);
            failed(error, "NET_IO", saved);
            return NULL;
        }
    }
    Socket *s = adopt(n, owner, fd, kind, error);
    if (!s)
        close(fd);
    return s;
}
static int bind_socket(WsNet *n, uint64_t owner, const WsNetAddress *a, unsigned backlog, int kind,
                       WsNetHandle *out, WsNetError *error) {
    clear_error(error);
    if (!n || !out || (!backlog && kind == S_LISTEN) || backlog > 65535)
        return failed(error, "NET_ARGUMENT", 0);
    Socket *s = open_socket(n, owner, a, kind, error);
    if (!s)
        return -1;
    struct sockaddr_storage storage;
    socklen_t size;
    int one = 1;
    bool ok = !sockaddr_of(a, &storage, &size);
    if (ok && kind == S_LISTEN)
        ok = !setsockopt(s->fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (ok)
        ok = !bind(s->fd, (struct sockaddr *)&storage, size);
    if (ok && kind == S_LISTEN)
        ok = !listen(s->fd, (int)backlog);
    if (!ok) {
        int saved = errno;
        close_socket(n, s, "CLOSED");
        return failed(error, "NET_IO", saved);
    }
    *out = s->token;
    return 0;
}
int ws_net_tcp_listen(WsNet *n, uint64_t owner, const WsNetAddress *a, unsigned backlog, WsNetHandle *out,
                      WsNetError *e) {
    return bind_socket(n, owner, a, backlog ? backlog : 128, S_LISTEN, out, e);
}
int ws_net_udp_bind(WsNet *n, uint64_t owner, const WsNetAddress *a, WsNetHandle *out, WsNetError *e) {
    return bind_socket(n, owner, a, 0, S_UDP, out, e);
}
int ws_net_udp_connect(WsNet *n, uint64_t owner, WsNetHandle h, const WsNetAddress *a, WsNetError *e) {
    clear_error(e);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return -1;
    if (s->kind != S_UDP || s->read || s->write)
        return failed(e, s->read || s->write ? "NET_BUSY" : "NET_STATE", 0);
    struct sockaddr_storage storage;
    socklen_t size;
    if (!a || !a->port || sockaddr_of(a, &storage, &size))
        return failed(e, "NET_ADDRESS", 0);
    if (connect(s->fd, (struct sockaddr *)&storage, size))
        return failed(e, "NET_IO", errno);
    s->connected = true;
    return 0;
}
static int socket_address(WsNet *n, uint64_t owner, WsNetHandle h, WsNetAddress *a, bool peer,
                          WsNetError *e) {
    clear_error(e);
    if (!a)
        return failed(e, "NET_ARGUMENT", 0);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return -1;
    struct sockaddr_storage storage;
    socklen_t size = sizeof storage;
    if ((peer ? getpeername(s->fd, (struct sockaddr *)&storage, &size)
              : getsockname(s->fd, (struct sockaddr *)&storage, &size)))
        return failed(e, "NET_IO", errno);
    address_of(&storage, a);
    return 0;
}
int ws_net_local_address(WsNet *n, uint64_t o, WsNetHandle h, WsNetAddress *a, WsNetError *e) {
    return socket_address(n, o, h, a, false, e);
}
int ws_net_peer_address(WsNet *n, uint64_t o, WsNetHandle h, WsNetAddress *a, WsNetError *e) {
    return socket_address(n, o, h, a, true, e);
}
static WsNetOp *new_op(WsNet *n, Socket *s, uint64_t owner, enum WsNetOpKind kind, uint64_t now,
                       unsigned timeout, void *context, WsNetError *e) {
    if (timeout > 3600000) {
        failed(e, "NET_ARGUMENT", 0);
        return NULL;
    }
    if (s && (write_kind(kind) ? s->write : s->read)) {
        failed(e, "NET_BUSY", 0);
        return NULL;
    }
    if (n->pending == n->limits.max_pending) {
        failed(e, "NET_LIMIT", 0);
        return NULL;
    }
    WsNetOp *op = calloc(1, sizeof *op);
    if (!op) {
        failed(e, "NET_MEMORY", 0);
        return NULL;
    }
    uint64_t delay = timeout ? timeout : n->limits.default_timeout_ms;
    *op = (WsNetOp){.net = n,
                    .owner = owner,
                    .handle = s ? s->token : 0,
                    .deadline = now > UINT64_MAX - delay ? UINT64_MAX : now + delay,
                    .context = context,
                    .kind = kind};
    op->next = n->operations;
    n->operations = op;
    ++n->pending;
    if (s) {
        if (write_kind(kind))
            s->write = op;
        else
            s->read = op;
    }
    return op;
}
static bool again(int number) { return number == EAGAIN || number == EWOULDBLOCK || number == EINTR; }
static int send_flags(void) {
#ifdef MSG_NOSIGNAL
    return MSG_NOSIGNAL;
#else
    return 0;
#endif
}
static void drive(WsNetOp *op, size_t *budget) {
    if (op->done)
        return;
    WsNet *n = op->net;
    Socket *s = find_socket(n, op->handle);
    if (!s) {
        finish(op, "CLOSED", 0);
        return;
    }
    if (op->kind == WS_NET_ACCEPT) {
        struct sockaddr_storage peer;
        socklen_t size = sizeof peer;
        int fd = accept(s->fd, (struct sockaddr *)&peer, &size);
        if (fd < 0) {
            if (!again(errno))
                finish(op, "NET_IO", errno);
            return;
        }
        if (configure_fd(fd, true)) {
            int saved = errno;
            close(fd);
            finish(op, "NET_IO", saved);
            return;
        }
        WsNetError error = {0};
        Socket *accepted = adopt(n, op->owner, fd, S_STREAM, &error);
        if (!accepted) {
            close(fd);
            finish(op, error.code, error.system_error);
            return;
        }
        op->result_socket = accepted->token;
        address_of(&peer, &op->address);
        op->has_address = true;
        finish(op, NULL, 0);
        return;
    }
    if (op->kind == WS_NET_CONNECT) {
        int number = 0;
        socklen_t size = sizeof number;
        if (getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &number, &size)) {
            number = errno;
        }
        if (number) {
            finish(op, "NET_IO", number);
            close_socket(n, s, "CLOSED");
            return;
        }
        s->kind = S_STREAM;
        s->connected = true;
        op->result_socket = s->token;
        finish(op, NULL, 0);
        return;
    }
    if (op->kind == WS_NET_READ || op->kind == WS_NET_RECVFROM) {
        if (!*budget)
            return;
        size_t maximum = op->max_bytes;
        if (maximum > *budget)
            maximum = *budget;
        /* A datagram cannot be split to satisfy a fairness budget. */
        if (op->kind == WS_NET_RECVFROM && maximum < op->max_bytes)
            return;
        char error[256];
        void *bytes = NULL;
        if (!ws_buf_reserve(op->buffer, maximum, &bytes, error, sizeof error)) {
            finish(op, "NET_MEMORY", 0);
            return;
        }
        struct iovec vector = {bytes, maximum};
        struct sockaddr_storage peer;
        struct msghdr message = {0};
        message.msg_iov = &vector;
        message.msg_iovlen = 1;
        if (op->kind == WS_NET_RECVFROM) {
            message.msg_name = &peer;
            message.msg_namelen = sizeof peer;
        }
        ssize_t count = recvmsg(s->fd, &message, 0);
        int number = errno;
        size_t copied = count > 0 ? (size_t)count : 0;
        if (copied > maximum)
            copied = maximum;
        (void)ws_buf_commit(op->buffer, copied, error, sizeof error);
        if (count < 0) {
            if (!again(number)) {
                finish(op, "NET_IO", number);
                if (op->kind == WS_NET_READ)
                    close_socket(n, s, "CLOSED");
            }
            return;
        }
        op->bytes = copied;
        *budget -= copied;
        if (!count && op->kind == WS_NET_READ) {
            s->eof = true;
            finish(op, "EOF", 0);
            return;
        }
        if (op->kind == WS_NET_RECVFROM) {
            address_of(&peer, &op->address);
            op->has_address = true;
            op->truncated = (message.msg_flags & MSG_TRUNC) != 0;
        }
        if (!ws_buf_freeze(op->buffer, error, sizeof error)) {
            finish(op, "NET_MEMORY", 0);
            if (op->kind == WS_NET_READ)
                close_socket(n, s, "CLOSED");
            return;
        }
        finish(op, NULL, 0);
        return;
    }
    if (!*budget && op->total != op->bytes)
        return;
    struct iovec vectors[WS_BUF_HARD_SEGMENTS];
    size_t total = 0;
    size_t count = ws_buf_pin_iov(op->pin, op->bytes, vectors, WS_BUF_HARD_SEGMENTS, &total);
    char empty = 0;
    if (!count) {
        vectors[0] = (struct iovec){&empty, 0};
        count = 1;
    }
    if (op->kind == WS_NET_WRITE) {
        size_t remaining = *budget;
        for (size_t i = 0; i < count; i++) {
            if (vectors[i].iov_len > remaining) {
                vectors[i].iov_len = remaining;
                count = i + 1;
                break;
            }
            remaining -= vectors[i].iov_len;
        }
    } else if (total > *budget)
        return;
    struct msghdr message = {0};
    message.msg_iov = vectors;
    message.msg_iovlen = (int)count;
    struct sockaddr_storage destination;
    socklen_t destination_size;
    if (op->kind == WS_NET_SENDTO && op->has_address) {
        (void)sockaddr_of(&op->address, &destination, &destination_size);
        message.msg_name = &destination;
        message.msg_namelen = destination_size;
    }
    ssize_t sent = sendmsg(s->fd, &message, send_flags());
    int number = errno;
    if (sent < 0) {
        if (!again(number)) {
            finish(op, "NET_IO", number);
            if (op->kind == WS_NET_WRITE)
                close_socket(n, s, "CLOSED");
        }
        return;
    }
    size_t advanced = (size_t)sent;
    if (!advanced && op->kind == WS_NET_WRITE && op->bytes < op->total) {
        finish(op, "NET_IO", EIO);
        close_socket(n, s, "CLOSED");
        return;
    }
    if (advanced > op->total - op->bytes) {
        finish(op, "NET_IO", EIO);
        close_socket(n, s, "CLOSED");
        return;
    }
    op->bytes += advanced;
    n->write_bytes -= advanced;
    *budget -= advanced;
    if (op->kind == WS_NET_SENDTO || op->bytes == op->total) {
        finish(op, op->bytes == op->total ? NULL : "NET_IO", op->bytes == op->total ? 0 : EIO);
        return;
    }
}
static WsNetOp *start(WsNetOp *op) {
    if (!op)
        return NULL;
    if (op->kind != WS_NET_CONNECT) {
        size_t budget = op->net->limits.max_bytes_per_poll;
        drive(op, &budget);
    }
    Socket *s = find_socket(op->net, op->handle);
    if (!op->done && s && arm(op->net, s)) {
        finish(op, "NET_REACTOR", errno);
        close_socket(op->net, s, "CLOSED");
    }
    return op;
}
WsNetOp *ws_net_submit_accept(WsNet *n, uint64_t owner, WsNetHandle h, uint64_t now, unsigned timeout,
                              void *context, WsNetError *e) {
    clear_error(e);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return NULL;
    if (s->kind != S_LISTEN) {
        failed(e, "NET_STATE", 0);
        return NULL;
    }
    return start(new_op(n, s, owner, WS_NET_ACCEPT, now, timeout, context, e));
}
WsNetOp *ws_net_submit_connect(WsNet *n, uint64_t owner, const WsNetAddress *a, uint64_t now,
                               unsigned timeout, void *context, WsNetError *e) {
    clear_error(e);
    if (!a || !a->port) {
        failed(e, "NET_ADDRESS", 0);
        return NULL;
    }
    Socket *s = open_socket(n, owner, a, S_CONNECTING, e);
    if (!s)
        return NULL;
    WsNetOp *op = new_op(n, s, owner, WS_NET_CONNECT, now, timeout, context, e);
    if (!op) {
        close_socket(n, s, "CLOSED");
        return NULL;
    }
    struct sockaddr_storage destination;
    socklen_t size;
    (void)sockaddr_of(a, &destination, &size);
    if (!connect(s->fd, (struct sockaddr *)&destination, size)) {
        s->kind = S_STREAM;
        s->connected = true;
        op->result_socket = s->token;
        finish(op, NULL, 0);
    } else if (errno != EINPROGRESS && errno != EALREADY && errno != EINTR) {
        int number = errno;
        finish(op, "NET_IO", number);
        close_socket(n, s, "CLOSED");
    }
    return start(op);
}
static WsNetOp *submit_read(WsNet *n, uint64_t owner, WsNetHandle h, WsBufOwner *buffer_owner, size_t maximum,
                            uint64_t now, unsigned timeout, void *context, enum WsNetOpKind kind,
                            WsNetError *e) {
    clear_error(e);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return NULL;
    if (s->kind != (kind == WS_NET_READ ? S_STREAM : S_UDP)) {
        failed(e, "NET_STATE", 0);
        return NULL;
    }
    if (!maximum)
        maximum = kind == WS_NET_READ ? 65536 : MAX_DATAGRAM;
    if (!buffer_owner || maximum > (size_t)(kind == WS_NET_READ ? MAX_READ : MAX_DATAGRAM)) {
        failed(e, "NET_ARGUMENT", 0);
        return NULL;
    }
    WsNetOp *op = new_op(n, s, owner, kind, now, timeout, context, e);
    if (!op)
        return NULL;
    op->max_bytes = maximum;
    char error[256];
    if (!ws_buf_new(buffer_owner, maximum, maximum, &op->buffer, error, sizeof error)) {
        ws_net_op_release(op);
        failed(e, "NET_MEMORY", 0);
        return NULL;
    }
    if (s->eof && kind == WS_NET_READ) {
        finish(op, "EOF", 0);
        return op;
    }
    return start(op);
}
WsNetOp *ws_net_submit_read(WsNet *n, uint64_t o, WsNetHandle h, WsBufOwner *b, size_t m, uint64_t now,
                            unsigned t, void *c, WsNetError *e) {
    return submit_read(n, o, h, b, m, now, t, c, WS_NET_READ, e);
}
WsNetOp *ws_net_submit_recvfrom(WsNet *n, uint64_t o, WsNetHandle h, WsBufOwner *b, size_t m, uint64_t now,
                                unsigned t, void *c, WsNetError *e) {
    return submit_read(n, o, h, b, m, now, t, c, WS_NET_RECVFROM, e);
}
static WsNetOp *submit_write(WsNet *n, uint64_t owner, WsNetHandle h, WsByteBuf *buffer,
                             const WsNetAddress *a, uint64_t now, unsigned timeout, void *context,
                             enum WsNetOpKind kind, WsNetError *e) {
    clear_error(e);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return NULL;
    if (!buffer) {
        failed(e, "NET_ARGUMENT", 0);
        return NULL;
    }
    if (s->kind != (kind == WS_NET_WRITE ? S_STREAM : S_UDP) || s->write_closed) {
        failed(e, "NET_STATE", 0);
        return NULL;
    }
    if (s->write) {
        failed(e, "NET_BUSY", 0);
        return NULL;
    }
    if (kind == WS_NET_SENDTO) {
        if (a) {
            struct sockaddr_storage storage;
            socklen_t size;
            if (!a->port || sockaddr_of(a, &storage, &size)) {
                failed(e, "NET_ADDRESS", 0);
                return NULL;
            }
        } else if (!s->connected) {
            failed(e, "NET_NOT_CONNECTED", 0);
            return NULL;
        }
    }
    size_t size = ws_buf_readable_bytes(buffer);
    if (kind == WS_NET_SENDTO && size > MAX_DATAGRAM) {
        failed(e, "NET_TOO_LARGE", 0);
        return NULL;
    }
    WsNetStats stats;
    ws_net_stats(n, owner, &stats);
    if (size > n->limits.max_write_bytes_per_socket || size > n->limits.max_write_bytes - n->write_bytes ||
        size > n->limits.max_write_bytes_per_owner - stats.write_bytes) {
        failed(e, "NET_LIMIT", 0);
        return NULL;
    }
    WsNetOp *op = new_op(n, s, owner, kind, now, timeout, context, e);
    if (!op)
        return NULL;
    char error[256];
    if (!ws_buf_read_pin(buffer, ws_buf_reader_index(buffer), size, &op->pin, error, sizeof error)) {
        ws_net_op_release(op);
        failed(e, "NET_MEMORY", 0);
        return NULL;
    }
    op->total = size;
    n->write_bytes += size;
    if (a) {
        op->address = *a;
        op->has_address = true;
    }
    return start(op);
}
WsNetOp *ws_net_submit_write(WsNet *n, uint64_t o, WsNetHandle h, WsByteBuf *b, uint64_t now, unsigned t,
                             void *c, WsNetError *e) {
    return submit_write(n, o, h, b, NULL, now, t, c, WS_NET_WRITE, e);
}
WsNetOp *ws_net_submit_sendto(WsNet *n, uint64_t o, WsNetHandle h, WsByteBuf *b, const WsNetAddress *a,
                              uint64_t now, unsigned t, void *c, WsNetError *e) {
    return submit_write(n, o, h, b, a, now, t, c, WS_NET_SENDTO, e);
}
static void timeout_op(WsNetOp *op, const char *reason) {
    bool abort = op->kind == WS_NET_CONNECT || (op->kind == WS_NET_WRITE && op->bytes > 0);
    Socket *s = find_socket(op->net, op->handle);
    finish(op, reason, 0);
    if (abort && s)
        close_socket(op->net, s, "CLOSED");
}
static uint64_t monotonic_ms(void) {
    struct timespec value;
    clock_gettime(CLOCK_MONOTONIC, &value);
    return (uint64_t)value.tv_sec * 1000 + (uint64_t)value.tv_nsec / 1000000;
}
int ws_net_poll(WsNet *n, uint64_t now, int wait, WsNetError *e) {
    clear_error(e);
    if (!n || wait < 0)
        return failed(e, "NET_ARGUMENT", 0);
    for (WsNetOp *op = n->operations; op; op = op->next)
        if (!op->done && op->deadline <= now)
            timeout_op(op, "TIMEOUT");
    uint64_t deadline = ws_net_next_deadline(n);
    if (deadline != UINT64_MAX && deadline > now && deadline - now < (uint64_t)wait)
        wait = (int)(deadline - now);
    if (n->completed)
        wait = 0;
    WsReactorEvent events[128];
    uint64_t before = monotonic_ms();
    int count = ws_reactor_wait(n->reactor, wait, events, 128);
    if (count < 0)
        return failed(e, "NET_REACTOR", errno);
    uint64_t after = monotonic_ms();
    uint64_t elapsed = after >= before ? after - before : 0;
    uint64_t resumed_now = now > UINT64_MAX - elapsed ? UINT64_MAX : now + elapsed;
    /* Keep the caller's logical clock (including debugger pauses), advancing
     * only by time spent in this wait. Expiration wins over simultaneous
     * readiness: an event obtained at the deadline must not perform late I/O. */
    for (WsNetOp *op = n->operations; op; op = op->next)
        if (!op->done && op->deadline <= resumed_now)
            timeout_op(op, "TIMEOUT");
    size_t bytes = n->limits.max_bytes_per_poll;
    unsigned operations = 0;
    for (int i = 0; i < count && operations < n->limits.max_ops_per_poll; i++) {
        Socket *s = find_socket(n, events[i].token);
        if (!s)
            continue;
        WsNetOp *read = s->read, *write = s->write;
        unsigned flags = events[i].events;
        if (read && (flags & (WS_REACTOR_READ | WS_REACTOR_ERROR | WS_REACTOR_HUP))) {
            drive(read, &bytes);
            ++operations;
        }
        s = find_socket(n, events[i].token);
        if (s && write == s->write && write && operations < n->limits.max_ops_per_poll &&
            (flags & (WS_REACTOR_WRITE | WS_REACTOR_ERROR | WS_REACTOR_HUP))) {
            drive(write, &bytes);
            ++operations;
        }
    }
    return (int)operations;
}
WsNetOp *ws_net_take_completion(WsNet *n) {
    WsNetOp *op = n->completed;
    if (op) {
        n->completed = op->completion_next;
        if (!n->completed)
            n->completed_tail = NULL;
        op->completion_next = NULL;
        op->queued = false;
    }
    return op;
}
void *ws_net_op_context(const WsNetOp *o) { return o ? o->context : NULL; }
uint64_t ws_net_op_owner(const WsNetOp *o) { return o ? o->owner : 0; }
enum WsNetOpKind ws_net_op_kind(const WsNetOp *o) { return o->kind; }
bool ws_net_op_done(const WsNetOp *o) { return o && o->done; }
const char *ws_net_op_error(const WsNetOp *o) { return o && *o->error ? o->error : NULL; }
int ws_net_op_system_error(const WsNetOp *o) { return o ? o->system_error : 0; }
size_t ws_net_op_bytes(const WsNetOp *o) { return o ? o->bytes : 0; }
bool ws_net_op_truncated(const WsNetOp *o) { return o && o->truncated; }
const WsNetAddress *ws_net_op_address(const WsNetOp *o) { return o && o->has_address ? &o->address : NULL; }
WsNetHandle ws_net_op_socket(const WsNetOp *o) { return o && o->done && !*o->error ? o->result_socket : 0; }
WsByteBuf *ws_net_op_buffer(const WsNetOp *o) { return o && o->done && !*o->error ? o->buffer : NULL; }
WsNetHandle ws_net_op_take_socket(WsNetOp *o) {
    if (!o || !o->done || *o->error)
        return 0;
    WsNetHandle result = o->result_socket;
    o->result_socket = 0;
    return result;
}
WsByteBuf *ws_net_op_take_buffer(WsNetOp *o) {
    if (!o || !o->done || *o->error)
        return NULL;
    WsByteBuf *result = o->buffer;
    o->buffer = NULL;
    return result;
}
void ws_net_op_cancel(WsNetOp *o) {
    if (o && !o->done)
        timeout_op(o, "CANCELLED");
}
void ws_net_op_release(WsNetOp *o) {
    if (!o)
        return;
    WsNet *n = o->net;
    if (!o->done)
        ws_net_op_cancel(o);
    WsNetOp **slot = &n->completed;
    WsNetOp *tail = NULL;
    while (*slot) {
        if (*slot == o) {
            *slot = o->completion_next;
            break;
        }
        tail = *slot;
        slot = &(*slot)->completion_next;
    }
    if (n->completed_tail == o)
        n->completed_tail = tail;
    slot = &n->operations;
    while (*slot && *slot != o)
        slot = &(*slot)->next;
    if (*slot)
        *slot = o->next;
    if (o->result_socket) {
        Socket *s = find_socket(n, o->result_socket);
        if (s)
            close_socket(n, s, "CLOSED");
    }
    ws_buf_release(o->buffer);
    ws_buf_pin_release(o->pin);
    --n->pending;
    free(o);
}
int ws_net_shutdown_write(WsNet *n, uint64_t owner, WsNetHandle h, WsNetError *e) {
    clear_error(e);
    Socket *s = owned_socket(n, owner, h, e);
    if (!s)
        return -1;
    if (s->kind != S_STREAM)
        return failed(e, "NET_STATE", 0);
    if (s->write)
        return failed(e, "NET_BUSY", 0);
    if (s->write_closed)
        return 0;
    if (shutdown(s->fd, SHUT_WR))
        return failed(e, "NET_IO", errno);
    s->write_closed = true;
    return 0;
}
int ws_net_close(WsNet *n, uint64_t owner, WsNetHandle h, WsNetError *e) {
    clear_error(e);
    Socket *s = find_socket(n, h);
    if (!s)
        return 0;
    if (s->owner != owner || !owner)
        return failed(e, "NET_OWNER", 0);
    close_socket(n, s, "CLOSED");
    return 0;
}
void ws_net_close_owner_reason(WsNet *n, uint64_t owner, const char *reason) {
    if (!n)
        return;
    for (size_t i = 0; i < n->limits.max_sockets; i++)
        if (n->sockets[i].kind && n->sockets[i].owner == owner)
            close_socket(n, &n->sockets[i], reason ? reason : "CLOSED");
    for (WsNetOp *o = n->operations; o; o = o->next)
        if (o->owner == owner) {
            if (!o->done)
                finish(o, reason ? reason : "CLOSED", 0);
            else
                snprintf(o->error, sizeof o->error, "%s", reason ? reason : "CLOSED");
            o->result_socket = 0;
        }
}
void ws_net_close_owner(WsNet *n, uint64_t owner) { ws_net_close_owner_reason(n, owner, "MODULE_STOPPING"); }
uint64_t ws_net_next_deadline(const WsNet *n) {
    uint64_t next = UINT64_MAX;
    if (n)
        for (WsNetOp *o = n->operations; o; o = o->next)
            if (!o->done && o->deadline < next)
                next = o->deadline;
    return next;
}
bool ws_net_has_live(const WsNet *n) { return n && (n->socket_count || n->pending); }
void ws_net_destroy(WsNet *n) {
    if (!n)
        return;
    while (n->operations)
        ws_net_op_release(n->operations);
    for (size_t i = 0; i < n->limits.max_sockets; i++)
        if (n->sockets[i].kind)
            close_socket(n, &n->sockets[i], "CLOSED");
    ws_reactor_destroy(n->reactor);
    free(n->sockets);
    free(n);
}
