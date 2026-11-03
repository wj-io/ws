#define _POSIX_C_SOURCE 200809L
#include "buffer/bytebuf.h"
#include "net/net.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t clock_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
static void await(WsNet *n, WsNetOp *op) {
    uint64_t stop = clock_ms() + 3000;
    WsNetError e;
    while (!ws_net_op_done(op)) {
        assert(clock_ms() < stop);
        assert(ws_net_poll(n, clock_ms(), 5, &e) >= 0);
    }
}
static void success(WsNetOp *op) {
    assert(op);
    if (ws_net_op_error(op))
        fprintf(stderr, "unexpected operation kind=%d error %s errno %d bytes=%zu\n", (int)ws_net_op_kind(op),
                ws_net_op_error(op), ws_net_op_system_error(op), ws_net_op_bytes(op));
    assert(!ws_net_op_error(op));
}
static WsByteBuf *buffer(WsBufOwner *owner, const void *bytes, size_t size) {
    char error[256];
    WsByteBuf *b = NULL;
    assert(ws_buf_new(owner, size, size ? size : 16, &b, error, sizeof error));
    assert(ws_buf_write(b, bytes, size, error, sizeof error));
    return b;
}
static void text(WsByteBuf *b, const char *expected, size_t size) {
    char error[256], bytes[128];
    assert(size < sizeof bytes);
    assert(ws_buf_readable_bytes(b) == size);
    assert(ws_buf_get(b, ws_buf_reader_index(b), bytes, size, error, sizeof error));
    assert(!memcmp(bytes, expected, size));
}
static void pair(WsNet *n, unsigned family, uint64_t server_owner, uint64_t client_owner,
                 WsNetHandle *listener, WsNetHandle *server, WsNetHandle *client) {
    WsNetAddress address;
    WsNetError e;
    assert(!ws_net_address_parse(family == 6 ? "::1" : "127.0.0.1", 0, &address, &e));
    int listening = ws_net_tcp_listen(n, server_owner, &address, 128, listener, &e);
    if (listening)
        fprintf(stderr, "listen failed: %s errno=%d (%s)\n", e.code, e.system_error,
                strerror(e.system_error));
    assert(!listening);
    assert(!ws_net_local_address(n, server_owner, *listener, &address, &e));
    assert(address.port);
    WsNetOp *accept = ws_net_submit_accept(n, server_owner, *listener, clock_ms(), 1000, (void *)101, &e);
    assert(accept);
    WsNetOp *connect = ws_net_submit_connect(n, client_owner, &address, clock_ms(), 1000, (void *)202, &e);
    assert(connect);
    await(n, accept);
    await(n, connect);
    success(accept);
    success(connect);
    assert(ws_net_op_context(accept) == (void *)101);
    assert(ws_net_op_owner(connect) == client_owner);
    *server = ws_net_op_take_socket(accept);
    *client = ws_net_op_take_socket(connect);
    assert(*server && *client);
    ws_net_op_release(accept);
    ws_net_op_release(connect);
}
static void tcp_roundtrip(WsNet *n, WsBufOwner *owner, unsigned family) {
    WsNetHandle listener, server, client;
    WsNetError e;
    pair(n, family, 1, 2, &listener, &server, &client);
    for (unsigned i = 0; i < 4; ++i)
        assert(ws_net_poll(n, clock_ms(), 0, &e) == 0);
    WsNetOp *read = ws_net_submit_read(n, 1, server, owner, 0, clock_ms(), 1000, NULL, &e);
    assert(read && !ws_net_op_done(read));
    assert(!ws_net_submit_read(n, 1, server, owner, 0, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_BUSY"));
    assert(!ws_net_submit_read(n, 2, server, owner, 0, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_OWNER"));
    WsByteBuf *sent = buffer(owner, "original", 8);
    WsNetOp *write = ws_net_submit_write(n, 2, client, sent, clock_ms(), 1000, NULL, &e);
    assert(write);
    char error[256];
    assert(ws_buf_set(sent, 0, "mutated!", 8, error, sizeof error));
    assert(ws_buf_reader_index(sent) == 0);
    ws_buf_release(sent);
    sent = NULL;
    await(n, read);
    await(n, write);
    success(read);
    success(write);
    assert(ws_net_op_bytes(write) == 8);
    text(ws_net_op_buffer(read), "original", 8);
    assert(!ws_buf_set(ws_net_op_buffer(read), 0, "x", 1, error, sizeof error));
    assert(!strcmp(error, "BUF_READ_ONLY"));
    WsByteBuf *result = ws_net_op_take_buffer(read);
    assert(result);
    ws_net_op_release(read);
    text(result, "original", 8);
    ws_buf_release(result);
    ws_net_op_release(write);
    ws_buf_release(sent);
    assert(!ws_net_shutdown_write(n, 2, client, &e));
    read = ws_net_submit_read(n, 1, server, owner, 16, clock_ms(), 1000, NULL, &e);
    assert(read);
    await(n, read);
    assert(!strcmp(ws_net_op_error(read), "EOF"));
    ws_net_op_release(read);
    /* EOF in one direction must still allow a reverse-direction response. */
    read = ws_net_submit_read(n, 2, client, owner, 16, clock_ms(), 1000, NULL, &e);
    assert(read);
    sent = buffer(owner, "reply", 5);
    write = ws_net_submit_write(n, 1, server, sent, clock_ms(), 1000, NULL, &e);
    assert(write);
    await(n, read);
    await(n, write);
    success(read);
    success(write);
    text(ws_net_op_buffer(read), "reply", 5);
    ws_net_op_release(read);
    ws_net_op_release(write);
    ws_buf_release(sent);
    assert(!ws_net_close(n, 1, listener, &e));
    assert(!ws_net_close(n, 1, server, &e));
    assert(!ws_net_close(n, 2, client, &e));
    assert(!ws_net_close(n, 2, client, &e));
    assert(!ws_net_take_completion(n));
}
static void udp_roundtrip(WsNet *n, WsBufOwner *owner) {
    WsNetAddress address;
    WsNetError e;
    WsNetHandle a, b;
    assert(!ws_net_address_parse("127.0.0.1", 0, &address, &e));
    assert(!ws_net_udp_bind(n, 3, &address, &a, &e));
    assert(!ws_net_udp_bind(n, 4, &address, &b, &e));
    assert(!ws_net_local_address(n, 3, a, &address, &e));
    assert(!ws_net_udp_connect(n, 4, b, &address, &e));
    WsNetAddress peer;
    assert(!ws_net_peer_address(n, 4, b, &peer, &e));
    assert(peer.port == address.port);
    WsByteBuf *message = buffer(owner, "hello", 5);
    WsNetOp *recv = ws_net_submit_recvfrom(n, 3, a, owner, 3, clock_ms(), 1000, NULL, &e);
    assert(recv);
    WsNetOp *send = ws_net_submit_sendto(n, 4, b, message, NULL, clock_ms(), 1000, NULL, &e);
    assert(send);
    await(n, recv);
    await(n, send);
    success(send);
    success(recv);
    assert(ws_net_op_truncated(recv));
    text(ws_net_op_buffer(recv), "hel", 3);
    assert(ws_net_op_address(recv)->port);
    ws_net_op_release(recv);
    ws_net_op_release(send);
    ws_buf_release(message);
    message = buffer(owner, "", 0);
    recv = ws_net_submit_recvfrom(n, 3, a, owner, 0, clock_ms(), 1000, NULL, &e);
    send = ws_net_submit_sendto(n, 4, b, message, NULL, clock_ms(), 1000, NULL, &e);
    assert(recv && send);
    await(n, recv);
    await(n, send);
    success(send);
    success(recv);
    assert(ws_net_op_bytes(recv) == 0);
    assert(!ws_net_op_truncated(recv));
    ws_net_op_release(recv);
    ws_net_op_release(send);
    ws_buf_release(message);
    assert(!ws_net_close(n, 3, a, &e));
    assert(!ws_net_close(n, 4, b, &e));
}
static void cancellation_and_limits(WsNet *n, WsBufOwner *owner) {
    WsNetHandle listener, server, client;
    WsNetError e;
    pair(n, 4, 10, 20, &listener, &server, &client);
    uint64_t now = clock_ms();
    WsNetOp *read = ws_net_submit_read(n, 10, server, owner, 16, now, 1, NULL, &e);
    assert(read);
    assert(ws_net_poll(n, now + 2, 0, &e) >= 0);
    assert(!strcmp(ws_net_op_error(read), "TIMEOUT"));
    ws_net_op_release(read);
    uint64_t waited_now = clock_ms();
    read = ws_net_submit_read(n, 10, server, owner, 16, waited_now, 5, NULL, &e);
    assert(read);
    assert(ws_net_poll(n, waited_now, 50, &e) >= 0);
    assert(ws_net_op_done(read));
    assert(!strcmp(ws_net_op_error(read), "TIMEOUT"));
    ws_net_op_release(read);
    read = ws_net_submit_read(n, 10, server, owner, 16, now, 1000, NULL, &e);
    assert(read);
    ws_net_op_release(read);
    assert(!ws_net_take_completion(n));
    read = ws_net_submit_read(n, 10, server, owner, 16, now, 1000, NULL, &e);
    assert(read);
    ws_net_op_cancel(read);
    assert(!strcmp(ws_net_op_error(read), "CANCELLED"));
    ws_net_op_release(read);
    size_t size = 4u * 1024u * 1024u;
    char *bytes = malloc(size);
    assert(bytes);
    memset(bytes, 'x', size);
    WsByteBuf *large = buffer(owner, bytes, size);
    free(bytes);
    WsNetOp *write = ws_net_submit_write(n, 20, client, large, now, 1000, NULL, &e);
    assert(write);
    assert(!ws_net_op_done(write));
    assert(ws_net_op_bytes(write) > 0);
    assert(!ws_net_submit_write(n, 20, client, large, now, 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_BUSY") || !strcmp(e.code, "NET_LIMIT"));
    assert(ws_net_poll(n, now + 1001, 0, &e) >= 0);
    assert(!strcmp(ws_net_op_error(write), "TIMEOUT"));
    assert(ws_net_op_bytes(write) > 0);
    WsNetAddress unused;
    assert(ws_net_local_address(n, 20, client, &unused, &e) < 0);
    assert(!strcmp(e.code, "NET_CLOSED"));
    ws_net_op_release(write);
    ws_buf_release(large);
    ws_net_close_owner(n, 10);
    ws_net_close_owner(n, 20);
    assert(!ws_net_has_live(n));
    /* Successful but unadopted accepted sockets must also close on release. */
    WsNetAddress address;
    assert(!ws_net_address_parse("127.0.0.1", 0, &address, &e));
    assert(!ws_net_tcp_listen(n, 30, &address, 128, &listener, &e));
    assert(!ws_net_local_address(n, 30, listener, &address, &e));
    WsNetOp *accept = ws_net_submit_accept(n, 30, listener, now, 1000, NULL, &e);
    WsNetOp *connect = ws_net_submit_connect(n, 40, &address, now, 1000, NULL, &e);
    assert(accept && connect);
    await(n, accept);
    await(n, connect);
    success(accept);
    success(connect);
    assert(ws_net_op_socket(accept));
    ws_net_close_owner_reason(n, 30, "MODULE_STOPPING");
    assert(!ws_net_op_socket(accept));
    assert(!strcmp(ws_net_op_error(accept), "MODULE_STOPPING"));
    ws_net_op_release(accept);
    ws_net_op_release(connect);
    ws_net_close_owner(n, 30);
    ws_net_close_owner(n, 40);
    WsNetStats stats;
    ws_net_stats(n, 0, &stats);
    assert(!stats.sockets && !stats.pending && !stats.write_bytes);
}
static void quotas_and_stale_handles(WsBufOwner *owner) {
    char error[256];
    WsNetLimits limits;
    ws_net_limits_default(&limits);
    limits.max_sockets = 2;
    limits.max_sockets_per_owner = 1;
    limits.max_pending = 1;
    WsNet *n = ws_net_create(&limits, error, sizeof error);
    assert(n);
    WsNetAddress address;
    WsNetError e;
    WsNetHandle first, second, replacement;
    assert(!ws_net_address_parse("127.0.0.1", 0, &address, &e));
    assert(!ws_net_udp_bind(n, 1, &address, &first, &e));
    assert(ws_net_udp_bind(n, 1, &address, &second, &e) < 0);
    assert(!strcmp(e.code, "NET_LIMIT"));
    assert(!ws_net_udp_bind(n, 2, &address, &second, &e));
    assert(ws_net_udp_bind(n, 3, &address, &replacement, &e) < 0);
    assert(!strcmp(e.code, "NET_LIMIT"));
    WsNetOp *read = ws_net_submit_recvfrom(n, 1, first, owner, 16, clock_ms(), 1000, NULL, &e);
    assert(read);
    assert(!ws_net_submit_recvfrom(n, 1, first, owner, 16, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_BUSY"));
    assert(!ws_net_submit_recvfrom(n, 2, second, owner, 16, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_LIMIT"));
    assert(!ws_net_close(n, 1, first, NULL));
    assert(!strcmp(ws_net_op_error(read), "CLOSED"));
    ws_net_op_release(read);
    assert(!ws_net_udp_bind(n, 3, &address, &replacement, &e));
    assert(replacement != first);
    assert(!ws_net_submit_recvfrom(n, 1, first, owner, 16, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_CLOSED"));
    assert(!ws_net_submit_recvfrom(n, 1, replacement, owner, 16, clock_ms(), 1000, NULL, &e));
    assert(!strcmp(e.code, "NET_OWNER"));
    assert(ws_net_poll(n, clock_ms(), 0, &e) == 0);
    ws_net_destroy(n);
}
#include "wsio_test.h"
int main(void) {
    initialize_test_wsio();
    char error[256];
    WsBufLimits buffer_limits;
    ws_buf_limits_default(&buffer_limits);
    WsBufPool *pool = ws_buf_pool_create(&buffer_limits, NULL, NULL, error, sizeof error);
    assert(pool);
    WsBufOwner *owner = ws_buf_owner_create(pool, error, sizeof error);
    assert(owner);
    WsNet *n = ws_net_create(NULL, error, sizeof error);
    assert(n);
    tcp_roundtrip(n, owner, 4);
    tcp_roundtrip(n, owner, 6);
    udp_roundtrip(n, owner);
    cancellation_and_limits(n, owner);
    quotas_and_stale_handles(owner);
    WsNetAddress address;
    WsNetError e;
    assert(ws_net_address_parse("localhost", 12, &address, &e) < 0);
    assert(!strcmp(e.code, "NET_ADDRESS"));
    assert(!ws_net_address_parse("fe80::1%12", 12, &address, &e));
    char numeric[128];
    assert(!ws_net_address_format(&address, numeric, sizeof numeric));
    assert(!strcmp(numeric, "fe80::1%12"));
    WsNetStats stats;
    ws_net_stats(n, 0, &stats);
    assert(!stats.sockets && !stats.pending && !stats.write_bytes);
    ws_net_destroy(n);
    ws_buf_owner_close(owner);
    ws_buf_owner_release(owner);
    ws_buf_pool_trim(pool);
    WsBufStats buffers;
    ws_buf_pool_stats(pool, NULL, &buffers);
    assert(!buffers.views && !buffers.pins && !buffers.owners);
    ws_buf_pool_release(pool);
    puts("net native: TCP IPv4/6, UDP boundaries, pins, owner isolation and cancellation passed");
    return 0;
}
