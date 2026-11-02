#ifndef WS_NET_NET_H
#define WS_NET_NET_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct WsNet WsNet;
typedef struct WsNetOp WsNetOp;
typedef struct WsByteBuf WsByteBuf;
typedef struct WsBufOwner WsBufOwner;
typedef uint64_t WsNetHandle;
typedef struct WsNetAddress {
    unsigned family;
    uint16_t port;
    uint32_t scope_id;
    unsigned char bytes[16];
} WsNetAddress;
typedef struct WsNetError {
    const char *code;
    int system_error;
} WsNetError;
typedef struct WsNetLimits {
    size_t max_sockets, max_sockets_per_owner, max_pending;
    size_t max_write_bytes, max_write_bytes_per_owner, max_write_bytes_per_socket;
    unsigned default_timeout_ms, max_ops_per_poll;
    size_t max_bytes_per_poll;
} WsNetLimits;
typedef struct WsNetStats {
    size_t sockets, pending, write_bytes;
} WsNetStats;
enum WsNetOpKind { WS_NET_ACCEPT, WS_NET_CONNECT, WS_NET_READ, WS_NET_WRITE, WS_NET_RECVFROM, WS_NET_SENDTO };

void ws_net_limits_default(WsNetLimits *);
/* Validation returns1 valid/0 invalid. Other int operations return0 success/-1
 * failure and optionally fill error (NULL is accepted). Handles require n alive. */
int ws_net_limits_validate(const WsNetLimits *, char *error, size_t capacity);
/* NULL limits uses defaults. All explicit fields must be positive and bounded.
 * One worker owns all calls. No Lua callbacks; no raw fd is exported. */
WsNet *ws_net_create(const WsNetLimits *, char *error, size_t capacity);
void ws_net_destroy(WsNet *);
int ws_net_address_parse(const char *numeric, unsigned port, WsNetAddress *, WsNetError *);
int ws_net_address_format(const WsNetAddress *, char *host, size_t capacity);
int ws_net_tcp_listen(WsNet *, uint64_t owner, const WsNetAddress *, unsigned backlog, WsNetHandle *,
                      WsNetError *);
int ws_net_udp_bind(WsNet *, uint64_t owner, const WsNetAddress *, WsNetHandle *, WsNetError *);
int ws_net_udp_connect(WsNet *, uint64_t owner, WsNetHandle, const WsNetAddress *, WsNetError *);
int ws_net_local_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);
int ws_net_peer_address(WsNet *, uint64_t owner, WsNetHandle, WsNetAddress *, WsNetError *);
/* Immediate rejection returns NULL and fills error. Every accepted operation,
 * including immediate completion/failure, is returned once by take_completion.
 * now_ms is the runtime logical monotonic clock. timeout_ms=0 uses default.
 * context is opaque, borrowed until release. Pin/buffer resources are C-owned.
 */
WsNetOp *ws_net_submit_accept(WsNet *, uint64_t owner, WsNetHandle, uint64_t now_ms, unsigned timeout_ms,
                              void *context, WsNetError *);
WsNetOp *ws_net_submit_connect(WsNet *, uint64_t owner, const WsNetAddress *, uint64_t now_ms,
                               unsigned timeout_ms, void *context, WsNetError *);
WsNetOp *ws_net_submit_read(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes,
                            uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);
WsNetOp *ws_net_submit_write(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *, uint64_t now_ms,
                             unsigned timeout_ms, void *context, WsNetError *);
WsNetOp *ws_net_submit_recvfrom(WsNet *, uint64_t owner, WsNetHandle, WsBufOwner *, size_t max_bytes,
                                uint64_t now_ms, unsigned timeout_ms, void *context, WsNetError *);
/* destination=NULL requires a connected UDP socket. One operation = one packet. */
WsNetOp *ws_net_submit_sendto(WsNet *, uint64_t owner, WsNetHandle, WsByteBuf *,
                              const WsNetAddress *destination, uint64_t now_ms, unsigned timeout_ms,
                              void *context, WsNetError *);
/* poll handles at most the configured operations/bytes and never resumes Lua.
 * wait_ms>=0; caller includes non-network deadlines in this upper bound. */
int ws_net_poll(WsNet *, uint64_t now_ms, int wait_ms, WsNetError *);
WsNetOp *ws_net_take_completion(WsNet *);
void *ws_net_op_context(const WsNetOp *);
uint64_t ws_net_op_owner(const WsNetOp *);
enum WsNetOpKind ws_net_op_kind(const WsNetOp *);
bool ws_net_op_done(const WsNetOp *);
const char *ws_net_op_error(const WsNetOp *);
int ws_net_op_system_error(const WsNetOp *);
size_t ws_net_op_bytes(const WsNetOp *);
bool ws_net_op_truncated(const WsNetOp *);
const WsNetAddress *ws_net_op_address(const WsNetOp *);
WsNetHandle ws_net_op_socket(const WsNetOp *);
/* Successful read/recvfrom buffers are frozen read-only views. */
WsByteBuf *ws_net_op_buffer(const WsNetOp *);
/* Transfer successful results exactly once. Unclaimed results are released by
 * op_release. Caller must guard native results before allocating Lua userdata. */
WsNetHandle ws_net_op_take_socket(WsNetOp *);
WsByteBuf *ws_net_op_take_buffer(WsNetOp *);
void ws_net_op_cancel(WsNetOp *);
/* Unlinks active/completion records and frees pins/results; no future context
 * notification. Partial TCP write cancellation also aborts its socket. */
void ws_net_op_release(WsNetOp *);
int ws_net_shutdown_write(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);
int ws_net_close(WsNet *, uint64_t owner, WsNetHandle, WsNetError *);
void ws_net_close_owner(WsNet *, uint64_t owner);
void ws_net_close_owner_reason(WsNet *, uint64_t owner, const char *reason);
/* owner=0 reports global values. Pending includes completed, unreleased ops. */
void ws_net_stats(const WsNet *, uint64_t owner, WsNetStats *);
uint64_t ws_net_next_deadline(const WsNet *);
bool ws_net_has_live(const WsNet *);
#endif
