#ifndef WCP_WIRE_H
#define WCP_WIRE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Internal wire contract from wtools/net/wcp. These are sign/magnitude
 * varints with six first-byte value bits, not protobuf varints. */
enum {
    W_DATA = 1,
    W_ACK = 2,
    W_ASK = 3,
    W_CONNECT = 101,
    W_CONNECTED = 102,
    W_RECONNECT = 103,
    W_RECONNECTED = 104,
    W_CONNECT_ACK = 105,
    W_CLOSE = 110,
    W_CLEAR_SEND = 1,
    W_CLEAR_RECV = 2,
    W_NO_RESEND = 4,
    W_HEADER_MAX = 47
};
typedef struct WPacket {
    int32_t id;
    uint64_t sn, next, mask;
    unsigned link, cmd, flags, window, fragments;
    size_t offset, length;
} WPacket;
static size_t w_int(unsigned char *out, int32_t value) {
    uint32_t v = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    unsigned char h = value < 0 ? 0x40 : 0;
    size_t n = 0;
    out[n++] = (unsigned char)((v & 63) | h | (v >= 64 ? 128 : 0));
    v >>= 6;
    while (v) {
        out[n++] = (unsigned char)((v & 127) | (v >= 128 ? 128 : 0));
        v >>= 7;
    }
    return n;
}
static size_t w_long(unsigned char *out, uint64_t v) {
    size_t n = w_int(out, (int32_t)(uint32_t)(v >> 32));
    return n + w_int(out + n, (int32_t)(uint32_t)v);
}
static bool r_int(const unsigned char *b, size_t n, size_t *o, int32_t *out) {
    if (*o >= n)
        return false;
    unsigned c = b[(*o)++], neg = c & 64, shift = 6;
    uint64_t v = c & 63;
    while (c & 128) {
        if (*o >= n || shift > 27)
            return false;
        c = b[(*o)++];
        v |= (uint64_t)(c & 127) << shift;
        shift += 7;
    }
    if (v > (neg ? UINT64_C(2147483648) : INT32_MAX))
        return false;
    *out = neg ? (int32_t)(0u - (uint32_t)v) : (int32_t)v;
    return true;
}
static bool r_long(const unsigned char *b, size_t n, size_t *o, uint64_t *v) {
    int32_t hi, lo;
    if (!r_int(b, n, o, &hi) || !r_int(b, n, o, &lo))
        return false;
    *v = ((uint64_t)(uint32_t)hi << 32) | (uint32_t)lo;
    return true;
}
static size_t w_header(unsigned char *out, const WPacket *p) {
    size_t n = w_int(out, p->id);
    n += w_long(out + n, p->sn);
    out[n++] = (unsigned char)p->link;
    out[n++] = (unsigned char)p->cmd;
    out[n++] = (unsigned char)p->flags;
    n += w_int(out + n, (int32_t)p->window);
    n += w_int(out + n, (int32_t)p->fragments);
    n += w_long(out + n, p->next);
    n += w_long(out + n, p->mask);
    n += w_int(out + n, (int32_t)p->length);
    return n;
}
static bool r_packet(const unsigned char *b, size_t n, WPacket *p) {
    size_t o = 0;
    int32_t window, fragments, length;
    if (!r_int(b, n, &o, &p->id) || p->id < 0 || !r_long(b, n, &o, &p->sn) || n - o < 3)
        return false;
    p->link = b[o++];
    p->cmd = b[o++];
    p->flags = b[o++];
    if (p->flags & ~7u)
        return false;
    if (!r_int(b, n, &o, &window) || window < 0 || window > 65535 || !r_int(b, n, &o, &fragments) ||
        fragments < 0 || fragments > 65535 || !r_long(b, n, &o, &p->next) || !r_long(b, n, &o, &p->mask) ||
        !r_int(b, n, &o, &length) || length < 0 || length > 32767)
        return false;
    p->window = (unsigned)window;
    p->fragments = (unsigned)fragments;
    p->offset = o;
    p->length = (size_t)length;
    return n - o == p->length;
}
#endif
