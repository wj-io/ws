#ifndef WSIO_WCP_H
#define WSIO_WCP_H
#include "wsio/bytebuf.h"
#include "wsio/net.h"

/* Single worker, no Lua/callbacks. All handles are engine-local generation
 * tokens, never fd/pointers. net and buffer owners must outlive the engine.
 * Input time uses the same monotonic milliseconds as WsNet. */
typedef struct WsWcp WsWcp;
typedef uint64_t WsWcpHandle;
enum { WS_WCP_RELIABLE, WS_WCP_CONTROL, WS_WCP_LATEST, WS_WCP_LOSSY };
enum { WS_WCP_CONNECTING, WS_WCP_READY, WS_WCP_RECONNECTING, WS_WCP_CLOSED };
typedef struct WsWcpConfig {
    unsigned mtu, max_sessions, max_links, max_message_bytes;
    unsigned send_queue_bytes, receive_bytes, queue_packets;
    unsigned handshake_ms, idle_ms, keepalive_ms;
    bool pacing;
    /* Unlisted links use reliable policy/priority0. At most max_links live. */
    unsigned char policy[256];
    int priority[256];
} WsWcpConfig;
typedef struct WsWcpStats {
    unsigned state;
    size_t sessions, links, send_bytes, receive_bytes, pending_accept, ready_messages;
    uint64_t sent_packets, retransmits, received_packets, dropped_packets;
    unsigned rto_ms, srtt_ms, cwnd_bytes;
} WsWcpStats;
/* Async failures are bounded/coalesced by owner+code, never contain payload,
 * token or untrusted text. The host drains and logs count at its boundary. */
typedef struct WsWcpFailure {
    uint64_t owner, handle, count;
    const char *code;
} WsWcpFailure;

void ws_wcp_config_default(WsWcpConfig *config);
int ws_wcp_layout(size_t config_size, size_t stats_size, size_t failure_size);
int ws_wcp_config_validate(const WsWcpConfig *config);
WsWcp *ws_wcp_create(WsNet *net);
void ws_wcp_destroy(WsWcp *engine);
/* 1 success/0 failure; error is a borrowed constant code. Bind doesn't wait;
 * connect returns a CONNECTING session, to be observed with status. */
int ws_wcp_open(WsWcp *engine, uint64_t owner, WsBufOwner *buffers, const WsNetAddress *address,
                const WsWcpConfig *config, bool listener, uint64_t now_ms, WsWcpHandle *out,
                const char **error);
int ws_wcp_accept(WsWcp *engine, uint64_t owner, WsWcpHandle listener, WsWcpHandle *out, const char **error);
int ws_wcp_send(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf *buffer, unsigned link_id,
                uint64_t now_ms, const char **error);
/* Returned buffer ownership transfers exactly once to caller. No message is
 * consumed by status. EMPTY denotes normal nonblocking absence. */
int ws_wcp_receive(WsWcp *engine, uint64_t owner, WsWcpHandle session, WsByteBuf **out, unsigned *link_id,
                   const char **error);
int ws_wcp_status(WsWcp *engine, uint64_t owner, WsWcpHandle handle, WsWcpStats *out, const char **error);
int ws_wcp_address(WsWcp *engine, uint64_t owner, WsWcpHandle handle, bool peer, WsNetAddress *out,
                   const char **error);
int ws_wcp_reconnect(WsWcp *engine, uint64_t owner, WsWcpHandle session, uint64_t now_ms, const char **error);
void ws_wcp_close(WsWcp *engine, uint64_t owner, WsWcpHandle handle);
void ws_wcp_close_owner(WsWcp *engine, uint64_t owner);
/* step never polls/resumes Lua; budgeted work. complete claims only ops that
 * belong to this engine (pointer identity, never dereferences context). Host
 * must call complete before interpreting ordinary net op contexts. */
void ws_wcp_step(WsWcp *engine, uint64_t now_ms);
bool ws_wcp_complete(WsWcp *engine, WsNetOp *operation, uint64_t now_ms);
uint64_t ws_wcp_next_deadline(const WsWcp *engine);
bool ws_wcp_take_failure(WsWcp *engine, WsWcpFailure *out);
#endif
