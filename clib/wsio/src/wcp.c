#define _POSIX_C_SOURCE 200809L
#include "wsio/wcp.h"
#include "wcp/wire.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Source algorithm: ../wtools/net/wcp at 8607470. Ported to a bounded,
 * owner-thread state machine; no Go runtime or Lua dependency. */
enum {
    MAX_ENDPOINTS = 128,
    MAX_SESSIONS = 1024,
    MAX_META = 32 * 1024 * 1024,
    WINDOW = 64,
    MAX_OUT = 64,
    STEP_PACKETS = 128,
    STEP_BYTES = 1048576
};
typedef struct WMessage {
    WsByteBuf *data;
    size_t refs;
} WMessage;
typedef struct WFrame {
    WMessage *message;
    size_t offset, length, wire;
    uint64_t sn, first, last;
    unsigned sends, preacks, fragments;
    struct WFrame *next;
} WFrame;
typedef struct WReceive {
    WPacket packet;
    WsByteBuf *data;
    uint64_t at;
    struct WReceive *next;
} WReceive;
typedef struct WDelivery {
    WsByteBuf *data;
    unsigned link;
    struct WDelivery *next;
} WDelivery;
typedef struct WLink {
    unsigned id, policy;
    int priority;
    uint64_t send_sn, recv_sn, remote_next, remote_mask, ack_at, ask_at;
    unsigned remote_window, queued, inflight, rcount;
    bool need_ack;
    WFrame *queue, *queue_tail, *sent;
    WReceive *received;
    WsByteBuf *assembly;
    unsigned remaining, total_fragments;
} WLink;
typedef struct WSession WSession;
typedef struct WEndpoint WEndpoint;
typedef struct WOutput {
    WsByteBuf *data;
    WsNetAddress peer;
    int32_t session_id;
    struct WOutput *next;
} WOutput;
struct WSession {
    WsWcpHandle handle;
    WEndpoint *endpoint;
    WSession *next;
    WsNetAddress peer;
    int32_t id;
    uint64_t token;
    unsigned state;
    bool accepted, client;
    const char *error;
    WLink *links[256];
    unsigned link_count, cursor;
    WDelivery *deliveries, *delivery_tail;
    size_t send_bytes, receive_bytes, delivery_count;
    uint64_t last_recv, last_probe, last_alive, reconnect_at;
    unsigned cwnd, ssthresh, rto, srtt, rttvar, inflight;
    double credit;
    uint64_t pacing_at;
    WsWcpStats stats;
};
struct WEndpoint {
    WsWcpHandle handle;
    uint64_t owner;
    WsBufOwner *buffers;
    WsWcpConfig cfg;
    WsNetHandle socket;
    bool listener, failed;
    const char *error, *pending_error;
    WsNetOp *read, *write;
    WOutput *out, *out_tail;
    unsigned out_count;
    WSession *sessions;
    size_t session_count;
    WSession *cursor;
    WEndpoint *next;
};
struct WsWcp {
    WsNet *net;
    WEndpoint *endpoints;
    uint64_t serial, now, next_deadline;
    size_t endpoints_count, sessions_count, metadata;
    WsWcpFailure failures[32];
    unsigned failure_cursor;
    unsigned work_packets;
    size_t work_bytes;
};
typedef union WAllocation {
    max_align_t alignment;
    size_t size;
} WAllocation;
static void *wa(WsWcp *w, size_t n) {
    if (n > MAX_META - w->metadata)
        return NULL;
    WAllocation *p = calloc(1, sizeof *p + n);
    if (!p)
        return NULL;
    p->size = n;
    w->metadata += n;
    return p + 1;
}
static void wf(WsWcp *w, void *v) {
    if (v) {
        WAllocation *p = (WAllocation *)v - 1;
        w->metadata -= p->size;
        free(p);
    }
}
static int fail(const char **e, const char *code) {
    if (e)
        *e = code;
    return 0;
}
static uint64_t after(uint64_t t, uint64_t n) { return UINT64_MAX - t < n ? UINT64_MAX : t + n; }
static unsigned min_u(unsigned a, unsigned b) { return a < b ? a : b; }
static unsigned max_u(unsigned a, unsigned b) { return a > b ? a : b; }
static bool address_equal(const WsNetAddress *a, const WsNetAddress *b) {
    return a->family == b->family && a->port == b->port && a->scope_id == b->scope_id &&
           !memcmp(a->bytes, b->bytes, a->family == 4 ? 4 : 16);
}
static void diagnostic(WsWcp *w, WEndpoint *ep, uint64_t handle, const char *code) {
    for (unsigned i = 0; i < 32; i++)
        if (w->failures[i].code && w->failures[i].owner == ep->owner && !strcmp(w->failures[i].code, code)) {
            if (w->failures[i].count < UINT64_MAX)
                w->failures[i].count++;
            return;
        }
    for (unsigned i = 0; i < 32; i++)
        if (!w->failures[i].code) {
            w->failures[i] = (WsWcpFailure){ep->owner, handle, 1, code};
            return;
        }
    /* Preserve an explicit bounded overflow summary instead of silently growing. */
    WsWcpFailure *f = &w->failures[31];
    f->code = "WCP_DIAGNOSTIC_OVERFLOW";
    f->handle = 0;
    if (f->count < UINT64_MAX)
        f->count++;
}
bool ws_wcp_take_failure(WsWcp *w, WsWcpFailure *out) {
    if (!w || !out)
        return false;
    for (unsigned i = 0; i < 32; i++) {
        unsigned j = (w->failure_cursor + i) % 32;
        if (w->failures[j].code) {
            *out = w->failures[j];
            memset(&w->failures[j], 0, sizeof *out);
            w->failure_cursor = (j + 1) % 32;
            return true;
        }
    }
    return false;
}
void ws_wcp_config_default(WsWcpConfig *c) {
    memset(c, 0, sizeof *c);
    c->mtu = 1200;
    c->max_sessions = 128;
    c->max_links = 16;
    c->max_message_bytes = 1048576;
    c->send_queue_bytes = 4194304;
    c->receive_bytes = 2097152;
    c->queue_packets = 2048;
    c->handshake_ms = 2000;
    c->idle_ms = 30000;
    c->keepalive_ms = 1000;
    c->pacing = true;
}
int ws_wcp_layout(size_t c, size_t s, size_t f) {
    return c == sizeof(WsWcpConfig) && s == sizeof(WsWcpStats) && f == sizeof(WsWcpFailure);
}
int ws_wcp_config_validate(const WsWcpConfig *c) {
    if (!c || c->mtu < 256 || c->mtu > 32767 || !c->max_sessions || c->max_sessions > 128 || !c->max_links ||
        c->max_links > 16 || !c->max_message_bytes || c->max_message_bytes > 16777216 ||
        c->send_queue_bytes < c->max_message_bytes || c->send_queue_bytes > 16777216 ||
        c->receive_bytes < c->max_message_bytes || c->receive_bytes > 16777216 || !c->queue_packets ||
        c->queue_packets > 4096 || c->handshake_ms < 50 || c->handshake_ms > 60000 || c->idle_ms < 1000 ||
        c->idle_ms > 3600000 || c->keepalive_ms < 50 || c->keepalive_ms >= c->idle_ms)
        return 0;
    for (unsigned i = 0; i < 256; i++)
        if (c->policy[i] > WS_WCP_LOSSY || c->priority[i] < -100 || c->priority[i] > 100)
            return 0;
    return 1;
}
WsWcp *ws_wcp_create(WsNet *net) {
    if (!net)
        return NULL;
    WsWcp *w = calloc(1, sizeof *w);
    if (w) {
        w->net = net;
        w->next_deadline = UINT64_MAX;
    }
    return w;
}
static WEndpoint *endpoint(WsWcp *w, uint64_t owner, WsWcpHandle h) {
    for (WEndpoint *ep = w ? w->endpoints : NULL; ep; ep = ep->next)
        if (ep->owner == owner && ep->handle == h)
            return ep;
    return NULL;
}
static WSession *session(WsWcp *w, uint64_t owner, WsWcpHandle h) {
    for (WEndpoint *ep = w ? w->endpoints : NULL; ep; ep = ep->next)
        if (ep->owner == owner)
            for (WSession *s = ep->sessions; s; s = s->next)
                if (s->handle == h)
                    return s;
    return NULL;
}
static void release_frame(WsWcp *w, WFrame *f) {
    if (!--f->message->refs) {
        ws_buf_release(f->message->data);
        wf(w, f->message);
    }
    wf(w, f);
}
static void clear_link(WsWcp *w, WSession *s, WLink *l) {
    while (l->queue) {
        WFrame *f = l->queue;
        l->queue = f->next;
        s->send_bytes -= f->length;
        release_frame(w, f);
    }
    while (l->sent) {
        WFrame *f = l->sent;
        l->sent = f->next;
        s->send_bytes -= f->length;
        if (f->sends)
            s->inflight -= min_u(s->inflight, (unsigned)f->wire);
        release_frame(w, f);
    }
    while (l->received) {
        WReceive *r = l->received;
        l->received = r->next;
        s->receive_bytes -= r->packet.length;
        ws_buf_release(r->data);
        wf(w, r);
    }
    if (l->assembly) {
        s->receive_bytes -= ws_buf_readable_bytes(l->assembly);
        ws_buf_release(l->assembly);
        l->assembly = NULL;
    }
    l->queue_tail = NULL;
    l->queued = l->inflight = l->rcount = l->remaining = 0;
}
static void stop_endpoint(WsWcp *w, WEndpoint *ep);
static void discard_outputs(WsWcp *w, WEndpoint *ep, int32_t id) {
    WOutput **slot = &ep->out;
    ep->out_tail = NULL;
    while (*slot) {
        WOutput *o = *slot;
        if (o->session_id == id) {
            if (o == ep->out && ep->write) {
                ws_net_op_release(ep->write);
                ep->write = NULL;
            }
            *slot = o->next;
            ep->out_count--;
            ws_buf_release(o->data);
            wf(w, o);
        } else {
            ep->out_tail = o;
            slot = &o->next;
        }
    }
}
static void close_session(WsWcp *w, WSession *s, const char *code, bool log) {
    if (s->state == WS_WCP_CLOSED)
        return;
    s->state = WS_WCP_CLOSED;
    s->error = code;
    discard_outputs(w, s->endpoint, s->id);
    for (unsigned i = 0; i < 256; i++)
        if (s->links[i]) {
            clear_link(w, s, s->links[i]);
            wf(w, s->links[i]);
            s->links[i] = NULL;
        }
    s->link_count = 0;
    while (s->deliveries) {
        WDelivery *d = s->deliveries;
        s->deliveries = d->next;
        ws_buf_release(d->data);
        wf(w, d);
    }
    s->delivery_tail = NULL;
    s->receive_bytes = s->delivery_count = 0;
    if (log)
        diagnostic(w, s->endpoint, s->handle, code);
    if (s->client) {
        s->endpoint->failed = true;
        s->endpoint->error = code;
        stop_endpoint(w, s->endpoint);
    }
}
static void endpoint_failure(WsWcp *w, WEndpoint *ep, const char *code) {
    if (ep->failed)
        return;
    ep->failed = true;
    ep->error = code;
    diagnostic(w, ep, ep->handle, code);
    for (WSession *s = ep->sessions; s; s = s->next)
        close_session(w, s, code, false);
    stop_endpoint(w, ep);
}
static void stop_endpoint(WsWcp *w, WEndpoint *ep) {
    ws_net_op_release(ep->read);
    ws_net_op_release(ep->write);
    ep->read = ep->write = NULL;
    if (ep->socket) {
        ws_net_close(w->net, ep->owner, ep->socket, NULL);
        ep->socket = 0;
    }
    while (ep->out) {
        WOutput *o = ep->out;
        ep->out = o->next;
        ws_buf_release(o->data);
        wf(w, o);
    }
    ep->out_tail = NULL;
    ep->out_count = 0;
}
static WLink *get_link(WsWcp *w, WSession *s, unsigned id) {
    if (id > 255)
        return NULL;
    if (s->links[id])
        return s->links[id];
    if (s->link_count >= s->endpoint->cfg.max_links)
        return NULL;
    WLink *l = wa(w, sizeof *l);
    if (!l)
        return NULL;
    l->id = id;
    l->policy = s->endpoint->cfg.policy[id];
    l->priority = s->endpoint->cfg.priority[id];
    l->remote_window = WINDOW;
    s->links[id] = l;
    s->link_count++;
    return l;
}
static WSession *new_session(WsWcp *w, WEndpoint *ep, const WsNetAddress *peer, bool client) {
    if (w->sessions_count >= MAX_SESSIONS || ep->session_count >= ep->cfg.max_sessions)
        return NULL;
    WSession *s = wa(w, sizeof *s);
    if (!s)
        return NULL;
    s->handle = ++w->serial;
    s->endpoint = ep;
    s->peer = *peer;
    s->client = client;
    s->accepted = client;
    s->state = WS_WCP_CONNECTING;
    s->rto = 200;
    s->cwnd = max_u(14600, ep->cfg.mtu);
    s->ssthresh = 262144;
    s->credit = 4 * (ep->cfg.mtu - W_HEADER_MAX);
    s->last_recv = s->last_alive = s->pacing_at = w->now;
    s->next = ep->sessions;
    ep->sessions = s;
    ep->session_count++;
    w->sessions_count++;
    if (!get_link(w, s, 0)) {
        ep->sessions = s->next;
        ep->session_count--;
        w->sessions_count--;
        wf(w, s);
        return NULL;
    }
    return s;
}
static bool random_value(uint64_t *v) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0)
        return false;
    unsigned char *p = (unsigned char *)v;
    size_t left = sizeof *v;
    while (left) {
        ssize_t n = read(fd, p, left);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            close(fd);
            return false;
        }
        left -= (size_t)n;
        p += n;
    }
    close(fd);
    return true;
}
static uint64_t ack_mask(const WLink *l) {
    uint64_t mask = 0;
    for (WReceive *r = l->received; r; r = r->next)
        if (r->packet.sn >= l->recv_sn) {
            uint64_t d = r->packet.sn - l->recv_sn + 1;
            if (d < 63)
                mask |= UINT64_C(1) << d;
        }
    return mask;
}
static bool output(WsWcp *w, WEndpoint *ep, const WsNetAddress *peer, const WPacket *p, WsByteBuf *payload,
                   size_t offset) {
    if (ep->failed || ep->out_count >= MAX_OUT || w->work_packets >= STEP_PACKETS ||
        w->work_bytes >= STEP_BYTES)
        return false;
    unsigned char header[64];
    size_t n = w_header(header, p);
    char error[96];
    if (n + p->length > ep->cfg.mtu)
        return false;
    WOutput *o = wa(w, sizeof *o);
    if (!o)
        return false;
    WsByteBuf *h = NULL, *slice = NULL, *combined = NULL;
    if (!ws_buf_new(ep->buffers, n, n, &h, error, sizeof error) ||
        !ws_buf_write(h, header, n, error, sizeof error))
        goto failed;
    if (p->length && payload && ws_buf_readable_bytes(payload) > 4 * p->length) {
        unsigned char copy[32767];
        if (!ws_buf_get(payload, offset, copy, p->length, error, sizeof error) ||
            !ws_buf_new(ep->buffers, n + p->length, n + p->length, &combined, error, sizeof error) ||
            !ws_buf_write(combined, header, n, error, sizeof error) ||
            !ws_buf_write(combined, copy, p->length, error, sizeof error))
            goto failed;
    } else if (p->length) {
        if (!payload || !ws_buf_slice(payload, offset, p->length, &slice, error, sizeof error))
            goto failed;
        WsByteBuf *parts[] = {h, slice};
        if (!ws_buf_compose(ep->buffers, parts, 2, &combined, error, sizeof error)) {
            unsigned char copy[32767];
            if (!ws_buf_get(payload, offset, copy, p->length, error, sizeof error) ||
                !ws_buf_new(ep->buffers, n + p->length, n + p->length, &combined, error, sizeof error) ||
                !ws_buf_write(combined, header, n, error, sizeof error) ||
                !ws_buf_write(combined, copy, p->length, error, sizeof error))
                goto failed;
        }
    } else {
        combined = h;
        ws_buf_retain(combined);
    }
    o->data = combined;
    o->peer = *peer;
    o->session_id = p->id;
    if (ep->out_tail)
        ep->out_tail->next = o;
    else
        ep->out = o;
    ep->out_tail = o;
    ep->out_count++;
    ws_buf_release(h);
    ws_buf_release(slice);
    w->work_packets++;
    w->work_bytes += n + p->length;
    return true;
failed:
    ws_buf_release(h);
    ws_buf_release(slice);
    ws_buf_release(combined);
    wf(w, o);
    ep->pending_error = "WCP_MEMORY";
    return false;
}
static bool control(WsWcp *w, WSession *s, unsigned cmd, const unsigned char *data, size_t length) {
    WsByteBuf *b = NULL;
    char e[64];
    WPacket p = {.id = s->id, .cmd = cmd, .length = length};
    if (length && (!ws_buf_new(s->endpoint->buffers, length, length, &b, e, sizeof e) ||
                   !ws_buf_write(b, data, length, e, sizeof e))) {
        ws_buf_release(b);
        close_session(w, s, "WCP_MEMORY", true);
        return false;
    }
    bool ok = output(w, s->endpoint, &s->peer, &p, b, 0);
    ws_buf_release(b);
    return ok;
}
static void session_destroy(WsWcp *w, WEndpoint *ep, WSession *s) {
    close_session(w, s, "WCP_CLOSED", false);
    WSession **slot = &ep->sessions;
    while (*slot && *slot != s)
        slot = &(*slot)->next;
    if (*slot)
        *slot = s->next;
    if (ep->cursor == s)
        ep->cursor = NULL;
    ep->session_count--;
    w->sessions_count--;
    wf(w, s);
}
static void endpoint_destroy(WsWcp *w, WEndpoint *ep) {
    while (ep->sessions)
        session_destroy(w, ep, ep->sessions);
    ws_net_op_release(ep->read);
    ws_net_op_release(ep->write);
    if (ep->socket)
        ws_net_close(w->net, ep->owner, ep->socket, NULL);
    while (ep->out) {
        WOutput *o = ep->out;
        ep->out = o->next;
        ws_buf_release(o->data);
        wf(w, o);
    }
    WEndpoint **slot = &w->endpoints;
    while (*slot && *slot != ep)
        slot = &(*slot)->next;
    if (*slot)
        *slot = ep->next;
    ws_buf_owner_release(ep->buffers);
    w->endpoints_count--;
    wf(w, ep);
}
void ws_wcp_destroy(WsWcp *w) {
    if (w) {
        while (w->endpoints)
            endpoint_destroy(w, w->endpoints);
        free(w);
    }
}
int ws_wcp_open(WsWcp *w, uint64_t owner, WsBufOwner *buffers, const WsNetAddress *a, const WsWcpConfig *cfg,
                bool listener, uint64_t now, WsWcpHandle *out, const char **e) {
    if (out)
        *out = 0;
    if (!w || !owner || !buffers || !a || !out || !ws_wcp_config_validate(cfg) || (!listener && !a->port))
        return fail(e, "WCP_ARGUMENT");
    if (w->endpoints_count >= MAX_ENDPOINTS)
        return fail(e, "WCP_LIMIT");
    WEndpoint *ep = wa(w, sizeof *ep);
    if (!ep)
        return fail(e, "WCP_MEMORY");
    ep->handle = ++w->serial;
    ep->owner = owner;
    ep->buffers = buffers;
    ep->cfg = *cfg;
    ep->listener = listener;
    WsNetAddress local = *a;
    WsNetError ne = {0};
    if (!listener) {
        local.port = 0;
        memset(local.bytes, 0, sizeof local.bytes);
    }
    if (ws_net_udp_bind(w->net, owner, &local, &ep->socket, &ne) < 0) {
        wf(w, ep);
        return fail(e, ne.code ? ne.code : "WCP_IO");
    }
    ws_buf_owner_retain(buffers);
    ep->next = w->endpoints;
    w->endpoints = ep;
    w->endpoints_count++;
    w->now = now;
    if (listener)
        *out = ep->handle;
    else {
        WSession *s = new_session(w, ep, a, true);
        if (!s) {
            endpoint_destroy(w, ep);
            return fail(e, "WCP_LIMIT");
        }
        *out = s->handle;
        s->last_probe = 0;
    }
    if (e)
        *e = NULL;
    return 1;
}
int ws_wcp_accept(WsWcp *w, uint64_t owner, WsWcpHandle h, WsWcpHandle *out, const char **e) {
    *out = 0;
    WEndpoint *ep = endpoint(w, owner, h);
    if (!ep || !ep->listener)
        return fail(e, "WCP_CLOSED");
    if (ep->failed)
        return fail(e, ep->error);
    for (WSession *s = ep->sessions; s; s = s->next)
        if (!s->accepted && s->state == WS_WCP_READY) {
            s->accepted = true;
            *out = s->handle;
            return 1;
        }
    return fail(e, "WCP_EMPTY");
}
int ws_wcp_status(WsWcp *w, uint64_t owner, WsWcpHandle h, WsWcpStats *out, const char **e) {
    memset(out, 0, sizeof *out);
    WSession *s = session(w, owner, h);
    if (s) {
        *out = s->stats;
        out->state = s->state;
        out->links = s->link_count;
        out->send_bytes = s->send_bytes;
        out->receive_bytes = s->receive_bytes;
        out->ready_messages = s->delivery_count;
        out->rto_ms = s->rto;
        out->srtt_ms = s->srtt;
        out->cwnd_bytes = s->cwnd;
        if (s->state == WS_WCP_CLOSED)
            return fail(e, s->error);
        return 1;
    }
    WEndpoint *ep = endpoint(w, owner, h);
    if (!ep)
        return fail(e, "WCP_CLOSED");
    out->sessions = ep->session_count;
    for (WSession *x = ep->sessions; x; x = x->next)
        if (!x->accepted && x->state == WS_WCP_READY)
            out->pending_accept++;
    out->state = ep->failed ? WS_WCP_CLOSED : WS_WCP_READY;
    if (ep->failed)
        return fail(e, ep->error);
    return 1;
}
int ws_wcp_address(WsWcp *w, uint64_t owner, WsWcpHandle h, bool peer, WsNetAddress *out, const char **e) {
    WEndpoint *ep = endpoint(w, owner, h);
    WSession *s = session(w, owner, h);
    if (s)
        ep = s->endpoint;
    if (!ep || ep->failed)
        return fail(e, "WCP_CLOSED");
    if (peer) {
        if (!s)
            return fail(e, "WCP_ARGUMENT");
        *out = s->peer;
        return 1;
    }
    WsNetError ne = {0};
    if (ws_net_local_address(w->net, owner, ep->socket, out, &ne) < 0)
        return fail(e, ne.code);
    return 1;
}
int ws_wcp_send(WsWcp *w, uint64_t owner, WsWcpHandle h, WsByteBuf *b, unsigned id, uint64_t now,
                const char **e) {
    WSession *s = session(w, owner, h);
    if (!s || s->state == WS_WCP_CLOSED)
        return fail(e, s ? s->error : "WCP_CLOSED");
    if (s->state != WS_WCP_READY)
        return fail(e, "WCP_NOT_READY");
    if (!b || id > 255 || ws_buf_owner(b) != s->endpoint->buffers)
        return fail(e, "WCP_ARGUMENT");
    size_t length = ws_buf_readable_bytes(b);
    WsWcpConfig *cfg = &s->endpoint->cfg;
    size_t mss = cfg->mtu - W_HEADER_MAX, count = length ? (length + mss - 1) / mss : 1;
    if (length > cfg->max_message_bytes || count > 65535 || ((cfg->policy[id] >= WS_WCP_LATEST) && count > 1))
        return fail(e, "WCP_MESSAGE_TOO_LARGE");
    WLink *l = get_link(w, s, id);
    if (!l)
        return fail(e, "WCP_LINK_LIMIT");
    size_t replace_bytes = 0;
    unsigned replace_count = 0;
    if (l->policy == WS_WCP_LATEST)
        for (WFrame *f = l->queue; f; f = f->next) {
            replace_bytes += f->length;
            replace_count++;
        }
    if (length > cfg->send_queue_bytes - (s->send_bytes - replace_bytes) ||
        count > cfg->queue_packets - (l->queued - replace_count))
        return fail(e, "WCP_QUEUE_FULL");
    WMessage *msg = wa(w, sizeof *msg);
    WFrame *head = NULL, *tail = NULL;
    WsBufPin *pin = NULL;
    char error[64];
    if (!msg)
        goto memory;
    if (!ws_buf_read_pin(b, ws_buf_reader_index(b), length, &pin, error, sizeof error) ||
        !ws_buf_from_pin(s->endpoint->buffers, pin, &msg->data, error, sizeof error))
        goto memory;
    ws_buf_pin_release(pin);
    pin = NULL;
    for (size_t i = 0; i < count; i++) {
        WFrame *f = wa(w, sizeof *f);
        if (!f)
            goto memory;
        f->message = msg;
        msg->refs++;
        f->offset = i * mss;
        f->length = length - f->offset;
        if (f->length > mss)
            f->length = mss;
        f->fragments = count > 1 ? (unsigned)count : 0;
        if (tail)
            tail->next = f;
        else
            head = f;
        tail = f;
    }
    if (l->policy == WS_WCP_LATEST) {
        while (l->queue) {
            WFrame *f = l->queue;
            l->queue = f->next;
            s->send_bytes -= f->length;
            release_frame(w, f);
            s->stats.dropped_packets++;
        }
        l->queue_tail = NULL;
        l->queued = 0;
    }
    if (l->queue_tail)
        l->queue_tail->next = head;
    else
        l->queue = head;
    l->queue_tail = tail;
    l->queued += (unsigned)count;
    s->send_bytes += length;
    w->now = now;
    return 1;
memory:
    ws_buf_pin_release(pin);
    /* msg is shared only by candidate frames; cleanup is transactional. */
    while (head) {
        WFrame *f = head;
        head = f->next;
        wf(w, f);
    }
    if (msg) {
        ws_buf_release(msg->data);
        wf(w, msg);
    }
    return fail(e, "WCP_MEMORY");
}
int ws_wcp_receive(WsWcp *w, uint64_t owner, WsWcpHandle h, WsByteBuf **out, unsigned *link, const char **e) {
    *out = NULL;
    WSession *s = session(w, owner, h);
    if (!s || s->state == WS_WCP_CLOSED)
        return fail(e, s ? s->error : "WCP_CLOSED");
    WDelivery *d = s->deliveries;
    if (!d)
        return fail(e, "WCP_EMPTY");
    s->deliveries = d->next;
    if (!s->deliveries)
        s->delivery_tail = NULL;
    *out = d->data;
    *link = d->link;
    s->receive_bytes -= ws_buf_readable_bytes(d->data);
    s->delivery_count--;
    wf(w, d);
    for (unsigned i = 0; i < 256; i++)
        if (s->links[i]) {
            s->links[i]->need_ack = true;
            s->links[i]->ack_at = w->now;
        }
    return 1;
}
int ws_wcp_reconnect(WsWcp *w, uint64_t owner, WsWcpHandle h, uint64_t now, const char **e) {
    WSession *s = session(w, owner, h);
    if (!s || s->state == WS_WCP_CLOSED)
        return fail(e, s ? s->error : "WCP_CLOSED");
    if (!s->client)
        return fail(e, "WCP_ARGUMENT");
    if (s->state != WS_WCP_READY)
        return fail(e, "WCP_BUSY");
    s->state = WS_WCP_RECONNECTING;
    s->reconnect_at = now;
    s->last_probe = 0;
    return 1;
}
void ws_wcp_close(WsWcp *w, uint64_t owner, WsWcpHandle h) {
    if (!w)
        return;
    WEndpoint *ep = endpoint(w, owner, h);
    if (ep) {
        endpoint_destroy(w, ep);
        return;
    }
    WSession *s = session(w, owner, h);
    if (s) {
        ep = s->endpoint;
        session_destroy(w, ep, s);
        if (!ep->listener)
            endpoint_destroy(w, ep);
    }
}
void ws_wcp_close_owner(WsWcp *w, uint64_t owner) {
    if (!w)
        return;
    WEndpoint *ep = w->endpoints;
    while (ep) {
        WEndpoint *next = ep->next;
        if (ep->owner == owner)
            endpoint_destroy(w, ep);
        ep = next;
    }
}
static void observe_ack(WSession *s, WLink *l, const WPacket *p, uint64_t now, WsWcp *w) {
    l->remote_window = p->window;
    if (p->next < l->remote_next)
        return;
    l->remote_next = p->next;
    l->remote_mask = p->mask;
    WFrame **slot = &l->sent;
    uint64_t highest = 0;
    bool any = false;
    while (*slot) {
        WFrame *f = *slot;
        uint64_t d = f->sn >= p->next ? f->sn - p->next + 1 : 64;
        bool acked = f->sn < p->next || (d < 63 && (p->mask & (UINT64_C(1) << d)));
        if (!acked) {
            slot = &f->next;
            continue;
        }
        highest = f->sn;
        any = true;
        *slot = f->next;
        l->inflight--;
        s->send_bytes -= f->length;
        s->inflight -= min_u(s->inflight, (unsigned)f->wire);
        if (f->sends == 1 && now > f->first) {
            unsigned sample = (unsigned)(now - f->first);
            if (!s->srtt) {
                s->srtt = sample;
                s->rttvar = sample / 2;
            } else {
                unsigned diff = s->srtt > sample ? s->srtt - sample : sample - s->srtt;
                s->rttvar = (3 * s->rttvar + diff) / 4;
                s->srtt = (7 * s->srtt + sample) / 8;
            }
            s->rto = min_u(8000, max_u(50, s->srtt + max_u(10, 4 * s->rttvar)));
        }
        unsigned mss = s->endpoint->cfg.mtu - W_HEADER_MAX;
        s->cwnd = min_u(262144, s->cwnd + (s->cwnd < s->ssthresh
                                               ? (unsigned)f->wire
                                               : max_u(1, (unsigned)((uint64_t)mss * f->wire / s->cwnd))));
        release_frame(w, f);
    }
    if (any)
        for (WFrame *f = l->sent; f; f = f->next)
            if (f->sn < highest && f->preacks < UINT_MAX)
                f->preacks++;
}
static bool append_part(WsWcp *w, WSession *s, WLink *l, WsByteBuf *b) {
    if (!l->assembly) {
        l->assembly = b;
        ws_buf_retain(b);
        return true;
    }
    WsByteBuf *parts[] = {l->assembly, b}, *combined = NULL;
    char error[64];
    if (!ws_buf_compose(s->endpoint->buffers, parts, 2, &combined, error, sizeof error)) {
        size_t a = ws_buf_readable_bytes(l->assembly), n = ws_buf_readable_bytes(b);
        if (!ws_buf_copy(l->assembly, ws_buf_reader_index(l->assembly), a, &combined, error, sizeof error))
            return false;
        unsigned char chunk[4096];
        size_t off = 0;
        while (off < n) {
            size_t len = n - off;
            if (len > sizeof chunk)
                len = sizeof chunk;
            if (!ws_buf_get(b, ws_buf_reader_index(b) + off, chunk, len, error, sizeof error) ||
                !ws_buf_write(combined, chunk, len, error, sizeof error)) {
                ws_buf_release(combined);
                return false;
            }
            off += len;
        }
    }
    ws_buf_release(l->assembly);
    l->assembly = combined;
    (void)w;
    return true;
}
static bool deliver_ordered(WsWcp *w, WSession *s, WLink *l, WReceive *r) {
    unsigned frg = r->packet.fragments;
    if (l->assembly) {
        if (frg != l->total_fragments)
            return false;
    } else {
        l->total_fragments = frg;
        l->remaining = frg > 1 ? frg : 1;
    }
    size_t old = l->assembly ? ws_buf_readable_bytes(l->assembly) : 0;
    if (r->packet.length > s->endpoint->cfg.max_message_bytes - old)
        return false;
    if (!append_part(w, s, l, r->data))
        return false;
    if (--l->remaining)
        return true;
    WDelivery *d = wa(w, sizeof *d);
    if (!d)
        return false;
    char error[64];
    if (!ws_buf_slice(l->assembly, ws_buf_reader_index(l->assembly), ws_buf_readable_bytes(l->assembly),
                      &d->data, error, sizeof error)) {
        wf(w, d);
        return false;
    }
    ws_buf_release(l->assembly);
    l->assembly = NULL;
    d->link = l->id;
    if (s->delivery_tail)
        s->delivery_tail->next = d;
    else
        s->deliveries = d;
    s->delivery_tail = d;
    s->delivery_count++;
    return true;
}
static void receive_data(WsWcp *w, WSession *s, WLink *l, const WPacket *p, WsByteBuf *data) {
    l->need_ack = true;
    if (!l->ack_at)
        l->ack_at = after(w->now, 20);
    if (p->sn < l->recv_sn) {
        s->stats.dropped_packets++;
        return;
    }
    if (p->sn - l->recv_sn >= WINDOW) {
        s->stats.dropped_packets++;
        return;
    }
    WReceive **slot = &l->received;
    while (*slot && (*slot)->packet.sn < p->sn)
        slot = &(*slot)->next;
    if (*slot && (*slot)->packet.sn == p->sn) {
        s->stats.dropped_packets++;
        return;
    }
    WsWcpConfig *cfg = &s->endpoint->cfg;
    if (p->length > cfg->receive_bytes - s->receive_bytes || l->rcount >= WINDOW ||
        s->delivery_count >= cfg->queue_packets) {
        s->stats.dropped_packets++;
        return;
    }
    if ((l->policy >= WS_WCP_LATEST) && (p->fragments > 1)) {
        close_session(w, s, "WCP_FRAGMENT_POLICY", true);
        return;
    }
    WReceive *r = wa(w, sizeof *r);
    char error[64];
    if (!r) {
        close_session(w, s, "WCP_MEMORY", true);
        return;
    }
    if (!ws_buf_slice(data, p->offset, p->length, &r->data, error, sizeof error)) {
        wf(w, r);
        close_session(w, s, "WCP_MEMORY", true);
        return;
    }
    r->packet = *p;
    r->at = w->now;
    r->next = *slot;
    *slot = r;
    l->rcount++;
    s->receive_bytes += p->length;
    while (l->received && l->received->packet.sn == l->recv_sn) {
        r = l->received;
        /* Reserve delivery/assembly before advancing the acknowledged sequence. */
        if (!deliver_ordered(w, s, l, r)) {
            close_session(w, s, "WCP_REASSEMBLY", true);
            return;
        }
        l->received = r->next;
        l->rcount--;
        l->recv_sn++;
        ws_buf_release(r->data);
        wf(w, r);
    }
}
static void fill_packet(WSession *s, WLink *l, WPacket *p) {
    p->id = s->id;
    p->link = l->id;
    p->next = l->recv_sn;
    p->mask = ack_mask(l);
    p->window = WINDOW - l->rcount;
    if (s->receive_bytes >= s->endpoint->cfg.receive_bytes ||
        s->delivery_count >= s->endpoint->cfg.queue_packets)
        p->window = 0;
    if (l->policy >= WS_WCP_LATEST)
        p->flags |= W_NO_RESEND;
}
static bool send_frame(WsWcp *w, WSession *s, WLink *l, WFrame *f, bool retransmit) {
    WPacket p = {.sn = f->sn, .cmd = W_DATA, .fragments = f->fragments, .length = f->length};
    fill_packet(s, l, &p);
    unsigned char header[64];
    size_t wire = w_header(header, &p) + f->length;
    if (s->endpoint->cfg.pacing && s->credit < (double)wire)
        return false;
    if (!output(w, s->endpoint, &s->peer, &p, f->message->data, f->offset))
        return false;
    if (!f->sends) {
        f->first = w->now;
        s->inflight += (unsigned)wire;
        f->wire = wire;
    } else
        s->stats.retransmits++;
    f->sends++;
    f->last = w->now;
    f->preacks = 0;
    s->stats.sent_packets++;
    if (s->endpoint->cfg.pacing)
        s->credit = fmax(0, s->credit - (double)wire);
    l->need_ack = false;
    l->ack_at = 0;
    (void)retransmit;
    return true;
}
static void flush_link(WsWcp *w, WSession *s, WLink *l) {
    bool lossy = l->policy >= WS_WCP_LATEST;
    if (lossy && l->received && l->received->packet.sn > l->recv_sn &&
        w->now - l->received->at > max_u(200, s->rto) * 3 / 2) {
        l->recv_sn = l->received->packet.sn;
        while (l->received && l->received->packet.sn == l->recv_sn) {
            WReceive *r = l->received;
            if (!deliver_ordered(w, s, l, r)) {
                close_session(w, s, "WCP_REASSEMBLY", true);
                return;
            }
            l->received = r->next;
            l->rcount--;
            l->recv_sn++;
            ws_buf_release(r->data);
            wf(w, r);
        }
        l->need_ack = true;
        l->ack_at = w->now;
    }
    unsigned resends = 0;
    bool rto_marked = false;
    for (WFrame *f = l->sent; f; f = f->next) {
        bool timeout = f->sends && w->now - f->last >= s->rto;
        bool fast = f->preacks >= 3 && w->now - f->last >= max_u(25, s->srtt / 2);
        if (!timeout && !fast)
            continue;
        if (resends >= 3)
            break;
        if (!send_frame(w, s, l, f, true))
            break;
        resends++;
        if (timeout && !rto_marked) {
            s->ssthresh = max_u(s->cwnd / 2, 2 * (s->endpoint->cfg.mtu - W_HEADER_MAX));
            s->cwnd = s->endpoint->cfg.mtu;
            s->rto = min_u(8000, s->rto * 2);
            rto_marked = true;
        } else if (fast) {
            s->ssthresh = max_u(s->cwnd / 2, 2 * (s->endpoint->cfg.mtu - W_HEADER_MAX));
            s->cwnd = s->ssthresh;
        }
    }
    /* One link cannot monopolize a shared socket or pacing bucket in one step. */
    unsigned sent = 0;
    while (l->queue && l->inflight < WINDOW && l->inflight < l->remote_window && sent < 4) {
        WFrame *f = l->queue;
        size_t bound = f->length + W_HEADER_MAX;
        if (s->inflight + bound > s->cwnd || s->inflight + bound > 262144)
            break;
        if (l->send_sn == UINT64_MAX) {
            close_session(w, s, "WCP_SEQUENCE_EXHAUSTED", true);
            return;
        }
        f->sn = l->send_sn;
        if (!send_frame(w, s, l, f, false))
            break;
        l->send_sn++;
        l->queue = f->next;
        if (!l->queue)
            l->queue_tail = NULL;
        l->queued--;
        sent++;
        if (lossy) {
            s->send_bytes -= f->length;
            s->inflight -= min_u(s->inflight, (unsigned)f->wire);
            release_frame(w, f);
        } else {
            f->next = NULL;
            WFrame **tail = &l->sent;
            while (*tail)
                tail = &(*tail)->next;
            *tail = f;
            l->inflight++;
        }
    }
    if (s->state == WS_WCP_CLOSED)
        return;
    if ((l->queue || l->sent) && w->now - l->ask_at >= 1000) {
        WPacket p = {.cmd = W_ASK};
        fill_packet(s, l, &p);
        if (output(w, s->endpoint, &s->peer, &p, NULL, 0))
            l->ask_at = w->now;
    }
    if (l->need_ack && l->ack_at <= w->now) {
        WPacket p = {.cmd = W_ACK};
        fill_packet(s, l, &p);
        if (output(w, s->endpoint, &s->peer, &p, NULL, 0)) {
            l->need_ack = false;
            l->ack_at = 0;
        }
    }
}
static void handshake_probe(WsWcp *w, WSession *s) {
    if (s->last_probe && w->now - s->last_probe < 100)
        return;
    if (s->state == WS_WCP_CONNECTING) {
        if (control(w, s, W_CONNECT, NULL, 0))
            s->last_probe = w->now;
        return;
    }
    unsigned char bytes[512];
    size_t n = w_long(bytes, s->token);
    n += w_int(bytes + n, (int32_t)s->link_count);
    for (unsigned i = 0; i < 256; i++)
        if (s->links[i]) {
            WLink *l = s->links[i];
            bytes[n++] = (unsigned char)i;
            n += w_long(bytes + n, l->recv_sn);
            n += w_long(bytes + n, l->remote_next);
        }
    if (n + W_HEADER_MAX > s->endpoint->cfg.mtu) {
        close_session(w, s, "WCP_RECONNECT_TOO_LARGE", true);
        return;
    }
    if (control(w, s, W_RECONNECT, bytes, n))
        s->last_probe = w->now;
}
static void process_packet(WsWcp *w, WEndpoint *ep, WsByteBuf *data, const WsNetAddress *peer) {
    unsigned char header[64];
    size_t length = ws_buf_readable_bytes(data), n = length < sizeof header ? length : sizeof header;
    char error[64];
    WPacket p = {0};
    /* r_packet reads only the bounded <=47-byte header; length also checks the
     * declared payload against the full datagram without copying its bytes. */
    if (length > 32767 || !ws_buf_get(data, 0, header, n, error, sizeof error) ||
        !r_packet(header, length, &p)) {
        diagnostic(w, ep, ep->handle, "WCP_MALFORMED");
        return;
    }
    WSession *s = NULL;
    for (WSession *x = ep->sessions; x; x = x->next)
        if (x->state != WS_WCP_CLOSED && ((!ep->listener && address_equal(&x->peer, peer)) ||
                                          (x->id == p.id && address_equal(&x->peer, peer)))) {
            s = x;
            break;
        }
    if (ep->listener && p.cmd == W_CONNECT) {
        if (p.id || p.length || p.flags || p.link) {
            diagnostic(w, ep, ep->handle, "WCP_MALFORMED");
            return;
        }
        /* Retransmitted CONNECT is idempotent while the address has a live
         * session. Explicit close or idle expiry permits a new handshake. */
        s = NULL;
        for (WSession *x = ep->sessions; x; x = x->next)
            if (x->state != WS_WCP_CLOSED && address_equal(&x->peer, peer)) {
                s = x;
                break;
            }
        if (!s) {
            s = new_session(w, ep, peer, false);
            if (!s) {
                diagnostic(w, ep, ep->handle, "WCP_LIMIT");
                return;
            }
            uint64_t random = 0;
            if (!random_value(&random)) {
                close_session(w, s, "WCP_RANDOM", true);
                return;
            }
            s->token = (random & INT64_MAX) | 1;
            for (unsigned tries = 0; tries < 32; tries++) {
                if (!random_value(&random)) {
                    close_session(w, s, "WCP_RANDOM", true);
                    return;
                }
                s->id = (int32_t)(random & INT32_MAX);
                bool used = !s->id;
                for (WSession *x = ep->sessions; x; x = x->next)
                    if (x != s && x->id == s->id)
                        used = true;
                if (!used)
                    break;
                s->id = 0;
            }
            if (!s->id) {
                close_session(w, s, "WCP_LIMIT", true);
                return;
            }
            /* Go client has no CONNECT_ACK; response admission establishes the
             * server side, with bounded session and pending-accept budgets. */
            s->state = WS_WCP_READY;
        }
        unsigned char b[32];
        size_t size = w_int(b, s->id);
        size += w_long(b + size, s->token);
        (void)control(w, s, W_CONNECTED, b, size);
        return;
    }
    if (ep->listener && p.cmd == W_RECONNECT) {
        unsigned char b[512];
        size_t off = 0;
        uint64_t token = 0;
        int32_t count = 0;
        bool ok = false;
        s = NULL;
        for (WSession *x = ep->sessions; x; x = x->next)
            if (x->id == p.id && x->state == WS_WCP_READY) {
                s = x;
                break;
            }
        if (s && p.length <= sizeof b && ws_buf_get(data, p.offset, b, p.length, error, sizeof error) &&
            r_long(b, p.length, &off, &token) && r_int(b, p.length, &off, &count) && token == s->token &&
            count > 0 && count <= (int32_t)s->link_count) {
            bool seen[256] = {0};
            ok = true;
            for (int32_t i = 0; i < count; i++) {
                if (off >= p.length) {
                    ok = false;
                    break;
                }
                unsigned id = b[off++];
                uint64_t local, remote;
                WLink *l = s->links[id];
                if (seen[id] || !l || !r_long(b, p.length, &off, &local) ||
                    !r_long(b, p.length, &off, &remote) || l->remote_next != local || l->recv_sn != remote) {
                    ok = false;
                    break;
                }
                seen[id] = true;
            }
            ok = ok && off == p.length;
        }
        if (ok) {
            s->peer = *peer;
            s->last_recv = w->now;
            unsigned char status = 1;
            (void)control(w, s, W_RECONNECTED, &status, 1);
        } else {
            WPacket reply = {.id = p.id, .cmd = W_CLOSE};
            (void)output(w, ep, peer, &reply, NULL, 0);
            diagnostic(w, ep, ep->handle, "WCP_RECONNECT_REJECTED");
        }
        return;
    }
    if (!s) { /* Unknown sessions never allocate protocol state. */
        return;
    }
    if (!ep->listener && p.cmd == W_CONNECTED) {
        if (s->state != WS_WCP_CONNECTING)
            return;
        unsigned char b[32];
        size_t off = 0;
        int32_t id;
        uint64_t token;
        if (p.length > sizeof b || !ws_buf_get(data, p.offset, b, p.length, error, sizeof error) ||
            !r_int(b, p.length, &off, &id) || !r_long(b, p.length, &off, &token) || off != p.length ||
            id <= 0 || id != p.id || !token || token > INT64_MAX) {
            close_session(w, s, "WCP_HANDSHAKE", true);
            return;
        }
        s->id = id;
        s->token = token;
        s->state = WS_WCP_READY;
        s->last_recv = w->now;
        return;
    }
    if (s->id != p.id)
        return;
    if (p.cmd == W_CLOSE) {
        close_session(w, s, "WCP_PEER_CLOSED", s->state == WS_WCP_CONNECTING || s->state == WS_WCP_RECONNECTING);
        return;
    }
    if (!ep->listener && p.cmd == W_RECONNECTED && s->state == WS_WCP_RECONNECTING) {
        unsigned char b[8];
        int32_t status;
        size_t off = 0;
        if (p.length > sizeof b || !ws_buf_get(data, p.offset, b, p.length, error, sizeof error) ||
            !r_int(b, p.length, &off, &status) || off != p.length || status != 1) {
            close_session(w, s, "WCP_RECONNECT_REJECTED", true);
            return;
        }
        s->state = WS_WCP_READY;
        s->last_recv = w->now;
        return;
    }
    if (s->state != WS_WCP_READY && s->state != WS_WCP_RECONNECTING)
        return;
    if (p.cmd != W_DATA && p.cmd != W_ACK && p.cmd != W_ASK && p.cmd != W_CONNECT_ACK) {
        diagnostic(w, ep, s->handle, "WCP_COMMAND");
        return;
    }
    WLink *l = get_link(w, s, p.link);
    if (!l) {
        diagnostic(w, ep, s->handle, "WCP_LINK_LIMIT");
        return;
    }
    if (p.next > l->send_sn) {
        diagnostic(w, ep, s->handle, "WCP_ACK_RANGE");
        return;
    }
    if ((p.flags & W_NO_RESEND) && l->policy < WS_WCP_LATEST) {
        close_session(w, s, "WCP_POLICY_MISMATCH", true);
        return;
    }
    if (p.flags & (W_CLEAR_SEND | W_CLEAR_RECV)) {
        close_session(w, s, "WCP_RESET_UNSUPPORTED", true);
        return;
    }
    s->last_recv = w->now;
    s->stats.received_packets++;
    observe_ack(s, l, &p, w->now, w);
    if (p.cmd == W_DATA)
        receive_data(w, s, l, &p, data);
    else if (p.cmd == W_ASK) {
        l->need_ack = true;
        l->ack_at = w->now;
    }
}
bool ws_wcp_complete(WsWcp *w, WsNetOp *op, uint64_t now) {
    if (!w || !op)
        return false;
    w->now = now;
    for (WEndpoint *ep = w->endpoints; ep; ep = ep->next) {
        if (ep->read == op) {
            ep->read = NULL;
            const char *e = ws_net_op_error(op);
            if (!e) {
                if (ws_net_op_truncated(op))
                    diagnostic(w, ep, ep->handle, "WCP_TRUNCATED");
                else {
                    const WsNetAddress *a = ws_net_op_address(op);
                    if (a)
                        process_packet(w, ep, ws_net_op_buffer(op), a);
                }
            } else if (strcmp(e, "TIMEOUT"))
                endpoint_failure(w, ep, "WCP_RECEIVE_IO");
            ws_net_op_release(op);
            return true;
        }
        if (ep->write == op) {
            ep->write = NULL;
            const char *e = ws_net_op_error(op);
            if (e)
                endpoint_failure(w, ep, "WCP_SEND_IO");
            else if (ep->out) {
                WOutput *o = ep->out;
                ep->out = o->next;
                if (!ep->out)
                    ep->out_tail = NULL;
                ep->out_count--;
                ws_buf_release(o->data);
                wf(w, o);
            }
            ws_net_op_release(op);
            return true;
        }
    }
    return false;
}
static void step_session(WsWcp *w, WSession *s) {
    if (s->state == WS_WCP_CLOSED)
        return;
    if (w->now - s->last_recv >= s->endpoint->cfg.idle_ms) {
        close_session(w, s, "WCP_TIMEOUT", true);
        return;
    }
    if (s->client && (s->state == WS_WCP_CONNECTING || s->state == WS_WCP_RECONNECTING)) {
        uint64_t started = s->state == WS_WCP_CONNECTING ? s->last_recv : s->reconnect_at;
        if (w->now - started >= s->endpoint->cfg.handshake_ms) {
            close_session(w, s,
                          s->state == WS_WCP_CONNECTING ? "WCP_HANDSHAKE_TIMEOUT" : "WCP_RECONNECT_TIMEOUT",
                          true);
            return;
        }
        handshake_probe(w, s);
    }
    if (s->state != WS_WCP_READY)
        return;
    unsigned mss = s->endpoint->cfg.mtu - W_HEADER_MAX;
    double rate = (double)s->cwnd / max_u(10, s->srtt ? s->srtt : 100);
    if (w->now > s->pacing_at) {
        s->credit = fmin(4.0 * mss, s->credit + (double)(w->now - s->pacing_at) * rate);
        s->pacing_at = w->now;
    }
    /* Priority selects order, rotation shares a priority class. Four packets
     * per link plus global budgets keep control traffic from starving data. */
    WLink *ordered[16];
    unsigned count = 0;
    for (unsigned i = 0; i < 256; i++) {
        WLink *l = s->links[(s->cursor + i) % 256];
        if (!l)
            continue;
        unsigned pos = count;
        while (pos && ordered[pos - 1]->priority < l->priority) {
            ordered[pos] = ordered[pos - 1];
            pos--;
        }
        ordered[pos] = l;
        count++;
    }
    for (unsigned i = 0; i < count; i++) {
        flush_link(w, s, ordered[i]);
        if (s->state == WS_WCP_CLOSED)
            return;
    }
    s->cursor = (s->cursor + 1) % 256;
    if (w->now - s->last_alive >= s->endpoint->cfg.keepalive_ms) {
        WLink *l = s->links[0];
        WPacket p = {.cmd = W_ASK};
        fill_packet(s, l, &p);
        if (output(w, s->endpoint, &s->peer, &p, NULL, 0))
            s->last_alive = w->now;
    }
}
void ws_wcp_step(WsWcp *w, uint64_t now) {
    if (!w)
        return;
    w->now = now;
    w->work_packets = 0;
    w->work_bytes = 0;
    w->next_deadline = UINT64_MAX;
    for (WEndpoint *ep = w->endpoints; ep; ep = ep->next) {
        if (ep->failed)
            continue;
        /* A bounded 10ms protocol tick is included in the shared reactor wait;
         * ACK/keepalive have independent deadlines inside that tick. */
        if (after(now, 10) < w->next_deadline)
            w->next_deadline = after(now, 10);
        WSession *start = ep->cursor ? ep->cursor : ep->sessions, *s = start;
        if (start)
            ep->cursor = start->next ? start->next : ep->sessions;
        if (s)
            do {
                WSession *next = s->next ? s->next : ep->sessions;
                step_session(w, s);
                if (w->work_packets >= STEP_PACKETS || w->work_bytes >= STEP_BYTES) {
                    ep->cursor = next;
                    break;
                }
                s = next;
            } while (s && s != start);
        /* Closed unaccepted sessions are not user-visible and cannot pin a
         * listener's capacity forever. */
        s = ep->sessions;
        while (s) {
            WSession *next = s->next;
            if (!s->accepted && s->state == WS_WCP_CLOSED)
                session_destroy(w, ep, s);
            s = next;
        }
        if (ep->failed)
            continue;
        if (ep->pending_error) {
            endpoint_failure(w, ep, ep->pending_error);
            continue;
        }
        WsNetError ne = {0};
        if (!ep->read) {
            ep->read = ws_net_submit_recvfrom(w->net, ep->owner, ep->socket, ep->buffers, 32767, now, 1000,
                                              NULL, &ne);
            if (!ep->read) {
                endpoint_failure(w, ep, "WCP_RECEIVE_IO");
                continue;
            }
        }
        if (ep->out && !ep->write) {
            ep->write = ws_net_submit_sendto(w->net, ep->owner, ep->socket, ep->out->data, &ep->out->peer,
                                             now, 1000, NULL, &ne);
            if (!ep->write)
                endpoint_failure(w, ep, "WCP_SEND_IO");
        }
    }
}
uint64_t ws_wcp_next_deadline(const WsWcp *w) { return w ? w->next_deadline : UINT64_MAX; }
