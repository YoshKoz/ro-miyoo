/* clock_gettime and inet_pton are POSIX; build.sh compiles with -std=c99 (no GNU extensions). */
#define _POSIX_C_SOURCE 200809L

#include "net.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET ro_sock;
#define RO_BAD_SOCKET INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int ro_sock;
#define RO_BAD_SOCKET (-1)
#endif

/* Wire format, all fields little-endian:
 *   header   u32 magic "RON1", u16 version, u8 message, u8 slot, u32 session
 *   HELLO    u32 nonce, RoPlayer of the joining device
 *   WELCOME  u32 nonce (echo of HELLO), u32 ack (HELLO nonce), char map[24], u32 map hash,
 *            RoPlayer of the host
 *   INPUT    u32 newest tick, u8 count, u8 pad, u16 mask[RO_NET_WINDOW] (oldest first),
 *            u32 sender checksum at the newest tick
 * The character is sent as its raw bytes: the version number, the map hash and the checksum all
 * assume both devices run the same build, which is the only supported setup.
 */
enum { RO_MSG_HELLO = 1, RO_MSG_WELCOME = 2, RO_MSG_INPUT = 3, RO_MSG_BYE = 4 };
#define RO_NET_MAGIC 0x314E4F52u   /* "RON1" */
#define RO_NET_HDR 12
#define RO_NET_HISTORY 128
#define RO_NET_MAX_PACKET 2048

typedef struct {
    ro_sock fd;
    struct sockaddr_in addr;      /* the partner's address once known */
    int have_addr;
    int role;                     /* 0 host, 1 partner */
    int slot;
    int state;
    int welcomed;                 /* host: WELCOME sent, waiting for the first INPUT */
    uint32_t session;
    uint32_t nonce;
    uint32_t peer_nonce;
    RoPlayer me, peer;
    char map[RO_NAME_LEN];
    uint32_t map_hash;
    char err[RO_NET_ERR];
    uint64_t t_start, last_tx, last_rx;
    int connect_ms, lost_ms;
    int tx_valid;
    uint32_t tx_tick;
    /* per-tick rings: my inputs, the partner's inputs and both checksums */
    uint16_t my_mask[RO_NET_HISTORY];
    uint32_t my_tick[RO_NET_HISTORY];
    uint8_t my_have[RO_NET_HISTORY];
    uint32_t my_sum[RO_NET_HISTORY];
    uint8_t my_sum_have[RO_NET_HISTORY];
    uint16_t peer_mask[RO_NET_HISTORY];
    uint32_t peer_tick[RO_NET_HISTORY];
    uint8_t peer_have[RO_NET_HISTORY];
    uint32_t peer_sum[RO_NET_HISTORY];
    uint32_t peer_sum_tick[RO_NET_HISTORY];
    uint8_t peer_sum_have[RO_NET_HISTORY];
    int loss_drop, loss_dup;
    uint32_t loss_rng;
    unsigned stalls;
} RoNetBody;

/* The public handle is opaque; the body lives inside the allocation. */
struct RoNet { RoNetBody b; };

static RoNetBody *body(RoNet *n) { return &n->b; }
static const RoNetBody *cbody(const RoNet *n) { return &n->b; }

/* ---------------- little-endian field helpers ---------------- */

static void put16(uint8_t *b, uint16_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, uint32_t v) {
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
}
static uint16_t get16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
static uint32_t get32(const uint8_t *b) {
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

void ro_net_input_pack(const RoInput *in, uint16_t *mask) {
    uint16_t m = 0;
    if (in->up) m |= RO_NET_IN_UP;
    if (in->down) m |= RO_NET_IN_DOWN;
    if (in->left) m |= RO_NET_IN_LEFT;
    if (in->right) m |= RO_NET_IN_RIGHT;
    if (in->attack) m |= RO_NET_IN_ATTACK;
    if (in->interact) m |= RO_NET_IN_INTERACT;
    if (in->skill) m |= RO_NET_IN_SKILL;
    if (in->run) m |= RO_NET_IN_RUN;
    if (in->pause) m |= RO_NET_IN_PAUSE;
    *mask = m;
}

void ro_net_input_unpack(uint16_t mask, RoInput *in) {
    memset(in, 0, sizeof *in);
    in->up = (mask & RO_NET_IN_UP) != 0;
    in->down = (mask & RO_NET_IN_DOWN) != 0;
    in->left = (mask & RO_NET_IN_LEFT) != 0;
    in->right = (mask & RO_NET_IN_RIGHT) != 0;
    in->attack = (mask & RO_NET_IN_ATTACK) != 0;
    in->interact = (mask & RO_NET_IN_INTERACT) != 0;
    in->skill = (mask & RO_NET_IN_SKILL) != 0;
    in->run = (mask & RO_NET_IN_RUN) != 0;
    in->pause = (mask & RO_NET_IN_PAUSE) != 0;
}

/* ---------------- time, sockets and files ---------------- */

static uint64_t now_ms(void) {
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000);
#endif
}

static int net_platform_up(void) {
#ifdef _WIN32
    static int up = 0;
    if (!up) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return -1;
        up = 1;
    }
#endif
    return 0;
}

static void net_shutdown_socket(RoNetBody *n) {
    if (n->fd != RO_BAD_SOCKET) {
#ifdef _WIN32
        closesocket(n->fd);
#else
        close(n->fd);
#endif
        n->fd = RO_BAD_SOCKET;
    }
}

static int net_open(RoNetBody *n, int port) {
    if (net_platform_up() != 0) return -1;
    n->fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (n->fd == RO_BAD_SOCKET) return -1;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons((uint16_t)port);
    int one = 1;
    setsockopt(n->fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
    if (bind(n->fd, (struct sockaddr *)&a, sizeof a) != 0) {
        net_shutdown_socket(n);
        return -1;
    }
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket(n->fd, FIONBIO, &nb);
#else
    int fl = fcntl(n->fd, F_GETFL, 0);
    fcntl(n->fd, F_SETFL, fl | O_NONBLOCK);
#endif
    return 0;
}

static int same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void net_send(RoNetBody *n, const uint8_t *buf, int len) {
    if (n->fd == RO_BAD_SOCKET || !n->have_addr) return;
    n->loss_rng = n->loss_rng * 1664525u + 1013904223u;
    if (n->loss_drop > 0 && (int)((n->loss_rng >> 8) % (uint32_t)n->loss_drop) == 0) return;
    sendto(n->fd, (const char *)buf, len, 0, (const struct sockaddr *)&n->addr, sizeof n->addr);
    if (n->loss_dup > 0 && (int)((n->loss_rng >> 16) % (uint32_t)n->loss_dup) == 0)
        sendto(n->fd, (const char *)buf, len, 0, (const struct sockaddr *)&n->addr, sizeof n->addr);
}

/* FNV-1a over the converted map, so two different asset sets cannot start a session together. */
static int hash_file(const char *path, uint32_t *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint32_t h = 2166136261u;
    uint8_t chunk[4096];
    size_t got;
    while ((got = fread(chunk, 1, sizeof chunk, f)) > 0)
        for (size_t i = 0; i < got; i++) { h ^= chunk[i]; h *= 16777619u; }
    fclose(f);
    *out = h;
    return 0;
}

static void fail(RoNetBody *n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(n->err, sizeof n->err, fmt, ap);
    va_end(ap);
    n->state = RO_NET_FAILED;
    net_shutdown_socket(n);
}

/* ---------------- ring helpers ---------------- */

static uint32_t ring_mask(const RoNetBody *n, uint32_t tick) {
    uint32_t i = tick % RO_NET_HISTORY;
    return n->my_have[i] && n->my_tick[i] == tick ? n->my_mask[i] : 0;
}

static void ring_put_mine(RoNetBody *n, uint32_t tick, uint16_t mask, uint32_t sum) {
    uint32_t i = tick % RO_NET_HISTORY;
    n->my_tick[i] = tick;
    n->my_mask[i] = mask;
    n->my_have[i] = 1;
    n->my_sum[i] = sum;
    n->my_sum_have[i] = 1;
    /* the partner's checksum for this tick may have arrived before the tick was simulated */
    if (n->peer_sum_have[i] && n->peer_sum_tick[i] == tick && n->peer_sum[i] != sum)
        fail(n, "desync at tick %u: partner %08x, local %08x", tick, n->peer_sum[i], sum);
}

static int peer_mask_for(const RoNetBody *n, uint32_t tick, uint16_t *mask) {
    uint32_t i = tick % RO_NET_HISTORY;
    if (!n->peer_have[i] || n->peer_tick[i] != tick) return 0;
    *mask = n->peer_mask[i];
    return 1;
}

static void peer_put(RoNetBody *n, uint32_t tick, uint16_t mask) {
    uint32_t i = tick % RO_NET_HISTORY;
    n->peer_tick[i] = tick;
    n->peer_mask[i] = mask;
    n->peer_have[i] = 1;
}

static void peer_put_sum(RoNetBody *n, uint32_t tick, uint32_t sum) {
    uint32_t i = tick % RO_NET_HISTORY;
    n->peer_sum[i] = sum;
    n->peer_sum_tick[i] = tick;
    n->peer_sum_have[i] = 1;
    /* compare as soon as both sides' numbers for that tick are known */
    if (n->my_sum_have[i] && n->my_tick[i] == tick && n->my_sum[i] != sum)
        fail(n, "desync at tick %u: partner %08x, local %08x", tick, sum, n->my_sum[i]);
}

/* ---------------- packets ---------------- */

static int put_header(uint8_t *b, int msg, int slot, uint32_t session) {
    put32(b, RO_NET_MAGIC);
    put16(b + 4, RO_NET_VERSION);
    b[6] = (uint8_t)msg;
    b[7] = (uint8_t)slot;
    put32(b + 8, session);
    return RO_NET_HDR;
}

static void send_hello(RoNet *n) {
    RoNetBody *b = body(n);
    uint8_t pkt[RO_NET_MAX_PACKET];
    int off = put_header(pkt, RO_MSG_HELLO, b->slot, 0);
    put32(pkt + off, b->nonce);
    memcpy(pkt + off + 4, &b->me, sizeof b->me);
    net_send(b, pkt, off + 4 + (int)sizeof b->me);
}

static void send_welcome(RoNet *n) {
    RoNetBody *b = body(n);
    uint8_t pkt[RO_NET_MAX_PACKET];
    int off = put_header(pkt, RO_MSG_WELCOME, 0, b->session);
    put32(pkt + off, b->nonce);
    put32(pkt + off + 4, b->peer_nonce);
    memcpy(pkt + off + 8, b->map, RO_NAME_LEN);
    put32(pkt + off + 8 + RO_NAME_LEN, b->map_hash);
    memcpy(pkt + off + 12 + RO_NAME_LEN, &b->me, sizeof b->me);
    net_send(b, pkt, off + 12 + RO_NAME_LEN + (int)sizeof b->me);
}

static void send_input(RoNet *n, uint32_t tick, uint32_t checksum) {
    RoNetBody *b = body(n);
    uint8_t pkt[RO_NET_MAX_PACKET];
    int count = tick + 1 < RO_NET_WINDOW ? (int)tick + 1 : RO_NET_WINDOW;
    int off = put_header(pkt, RO_MSG_INPUT, b->slot, b->session);
    put32(pkt + off, tick);
    pkt[off + 4] = (uint8_t)count;
    pkt[off + 5] = 0;
    uint8_t *masks = pkt + off + 6;
    memset(masks, 0, RO_NET_WINDOW * 2);
    for (int i = 0; i < count; i++) {
        uint32_t t = tick - (uint32_t)(count - 1 - i);
        put16(masks + i * 2, (uint16_t)ring_mask(b, t));
    }
    put32(pkt + off + 6 + RO_NET_WINDOW * 2, checksum);
    net_send(b, pkt, off + 6 + RO_NET_WINDOW * 2 + 4);
}

/* ---------------- receive ---------------- */

static void handle_packet(RoNet *n, const uint8_t *p, int len, const struct sockaddr_in *from) {
    RoNetBody *b = body(n);
    if (len < RO_NET_HDR) return;
    if (get32(p) != RO_NET_MAGIC || get16(p + 4) != RO_NET_VERSION) return;
    int msg = p[6];
    uint32_t session = get32(p + 8);

    if (msg == RO_MSG_HELLO) {
        if (b->role != 0 || b->state != RO_NET_CONNECTING) return;
        if (len != RO_NET_HDR + 4 + (int)sizeof(RoPlayer)) return;
        if (!b->have_addr) { b->addr = *from; b->have_addr = 1; }
        if (!same_addr(&b->addr, from)) return;          /* first partner wins */
        b->peer_nonce = get32(p + RO_NET_HDR);
        memcpy(&b->peer, p + RO_NET_HDR + 4, sizeof b->peer);
        if (!b->welcomed) {
            b->session = (uint32_t)(now_ms() * 2654435761u) | 1u;
            b->last_rx = now_ms();
            send_welcome(n);
            b->welcomed = 1;
            b->last_tx = now_ms();
        } else {
            send_welcome(n);                             /* HELLO retransmit: repeat the answer */
        }
        return;
    }
    if (msg == RO_MSG_WELCOME) {
        if (b->role != 1 || b->state != RO_NET_CONNECTING) return;
        if (len != RO_NET_HDR + 12 + RO_NAME_LEN + (int)sizeof(RoPlayer)) return;
        if (!same_addr(&b->addr, from)) return;
        if (get32(p + RO_NET_HDR + 4) != b->nonce) return;   /* not an answer to our HELLO */
        b->peer_nonce = get32(p + RO_NET_HDR);              /* the host's nonce */
        char map[RO_NAME_LEN];
        memcpy(map, p + RO_NET_HDR + 8, RO_NAME_LEN);
        map[RO_NAME_LEN - 1] = 0;
        uint32_t hash = get32(p + RO_NET_HDR + 8 + RO_NAME_LEN);
        if (hash != b->map_hash) {
            fail(b, "map files differ: host has %08x, this device %08x", hash, b->map_hash);
            return;
        }
        memcpy(&b->peer, p + RO_NET_HDR + 12 + RO_NAME_LEN, sizeof b->peer);
        memcpy(b->map, map, RO_NAME_LEN);
        b->session = session;
        b->state = RO_NET_READY;
        b->last_rx = now_ms();
        return;
    }
    if (msg == RO_MSG_INPUT) {
        if (session != b->session || len != RO_NET_HDR + 6 + RO_NET_WINDOW * 2 + 4) return;
        if (!same_addr(&b->addr, from)) return;
        if (b->role == 0 && b->state == RO_NET_CONNECTING && b->welcomed) b->state = RO_NET_READY;
        if (b->state != RO_NET_READY) return;
        b->last_rx = now_ms();
        uint32_t newest = get32(p + RO_NET_HDR);
        int count = p[RO_NET_HDR + 4];
        if (count < 1 || count > RO_NET_WINDOW) return;
        for (int i = 0; i < count; i++) {
            uint32_t t = newest - (uint32_t)(count - 1 - i);
            peer_put(b, t, get16(p + RO_NET_HDR + 6 + i * 2));
        }
        peer_put_sum(b, newest, get32(p + RO_NET_HDR + 6 + RO_NET_WINDOW * 2));
        return;
    }
    if (msg == RO_MSG_BYE && session == b->session) {
        snprintf(b->err, sizeof b->err, "partner left the session");
        b->state = RO_NET_CLOSED;
        net_shutdown_socket(b);
    }
}

static void net_drain(RoNet *n) {
    RoNetBody *b = body(n);
    uint8_t buf[RO_NET_MAX_PACKET];
    for (;;) {
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        if (b->fd == RO_BAD_SOCKET) return;
        int r = (int)recvfrom(b->fd, (char *)buf, sizeof buf, 0, (struct sockaddr *)&from, &fl);
        if (r <= 0) return;
        handle_packet(n, buf, r, &from);
    }
}

/* ---------------- public API ---------------- */

RoNet *ro_net_new(void) {
    RoNet *n = (RoNet *)calloc(1, sizeof *n);
    if (n) {
        n->b.fd = RO_BAD_SOCKET;
        n->b.state = RO_NET_FAILED;
        n->b.connect_ms = RO_NET_CONNECT_MS;
        n->b.lost_ms = RO_NET_LOST_MS;
    }
    return n;
}

void ro_net_free(RoNet *n) {
    if (!n) return;
    ro_net_close(n);
    free(n);
}

int ro_net_host(RoNet *n, int port, const RoPlayer *me, const char *map, const char *map_file) {
    RoNetBody *b = body(n);
    b->role = 0;
    b->slot = 0;
    b->me = *me;
    snprintf(b->map, sizeof b->map, "%s", map);
    if (hash_file(map_file, &b->map_hash) != 0) {
        fail(b, "host: cannot read %s", map_file);
        return -1;
    }
    if (net_open(b, port) != 0) {
        fail(b, "host: cannot bind UDP port %d", port);
        return -1;
    }
    b->state = RO_NET_CONNECTING;
    b->t_start = b->last_tx = b->last_rx = now_ms();
    b->nonce = (uint32_t)(b->t_start * 2654435761u) | 1u;
    return 0;
}

int ro_net_join(RoNet *n, const char *host, int port, const RoPlayer *me, const char *map_file) {
    RoNetBody *b = body(n);
    b->role = 1;
    b->slot = 1;
    b->me = *me;
    if (hash_file(map_file, &b->map_hash) != 0) {
        fail(b, "join: cannot read %s", map_file);
        return -1;
    }
    if (net_open(b, 0) != 0) {
        fail(b, "join: cannot open a UDP socket");
        return -1;
    }
    memset(&b->addr, 0, sizeof b->addr);
    b->addr.sin_family = AF_INET;
    b->addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &b->addr.sin_addr) != 1) {
        fail(b, "join: %s is not an IPv4 address", host);
        return -1;
    }
    b->have_addr = 1;
    b->state = RO_NET_CONNECTING;
    b->t_start = b->last_tx = b->last_rx = now_ms();
    b->nonce = (uint32_t)(b->t_start * 40503u) | 1u;
    send_hello(n);
    return 0;
}

int ro_net_pump(RoNet *n) {
    RoNetBody *b = body(n);
    if (b->state != RO_NET_CONNECTING) return b->state;
    net_drain(n);
    if (b->state != RO_NET_CONNECTING) return b->state;
    uint64_t now = now_ms();
    if (now - b->t_start > (uint64_t)b->connect_ms) {
        fail(b, b->role == 0 ? "no partner joined the session" : "the host did not answer");
        return b->state;
    }
    if (now - b->last_tx >= RO_NET_RETRY_MS) {
        if (b->role == 0) {
            if (b->welcomed) send_welcome(n);
        } else {
            send_hello(n);
        }
        b->last_tx = now;
    }
    return b->state;
}

int ro_net_step(RoNet *n, uint32_t tick, const RoInput *local, uint32_t checksum,
                RoInput in[RO_MAX_PLAYERS]) {
    RoNetBody *b = body(n);
    if (b->state < 0) return -1;
    if (b->state == RO_NET_CONNECTING) {
        net_drain(n);                  /* the partner's first INPUT promotes the host to READY */
        if (b->state < 0) return -1;
        if (b->state != RO_NET_READY) return 0;
    }
    uint16_t mask;
    ro_net_input_pack(local, &mask);
    ring_put_mine(b, tick, mask, checksum);
    uint64_t now = now_ms();
    if (!b->tx_valid || b->tx_tick != tick || now - b->last_tx >= RO_NET_RETRY_MS) {
        send_input(n, tick, checksum);
        b->tx_valid = 1;
        b->tx_tick = tick;
        b->last_tx = now;
    }
    net_drain(n);
    if (b->state != RO_NET_READY) return -1;
    if (now_ms() - b->last_rx > (uint64_t)b->lost_ms) {
        fail(b, "partner silent for %d ms", b->lost_ms);
        return -1;
    }
    uint16_t peer_mask;
    if (!peer_mask_for(b, tick, &peer_mask)) {
        b->stalls++;
        return 0;
    }
    memset(in, 0, sizeof in[0] * RO_MAX_PLAYERS);
    in[b->slot] = *local;
    ro_net_input_unpack(peer_mask, &in[b->slot == 0 ? 1 : 0]);
    return 1;
}

void ro_net_close(RoNet *n) {
    RoNetBody *b = body(n);
    if (b->state == RO_NET_READY && b->fd != RO_BAD_SOCKET) {
        uint8_t pkt[RO_NET_HDR];
        put_header(pkt, RO_MSG_BYE, (uint8_t)b->slot, b->session);
        net_send(b, pkt, RO_NET_HDR);
    }
    net_shutdown_socket(b);
    if (b->state != RO_NET_FAILED) b->state = RO_NET_CLOSED;
}

int ro_net_slot(const RoNet *n) { return cbody(n)->slot; }
const RoPlayer *ro_net_peer(const RoNet *n) { return &cbody(n)->peer; }
const char *ro_net_map(const RoNet *n) { return cbody(n)->map; }
uint32_t ro_net_session(const RoNet *n) { return cbody(n)->session; }
const char *ro_net_error(const RoNet *n) { return cbody(n)->err; }

void ro_net_set_link_loss(RoNet *n, int drop, int dup, uint32_t seed) {
    RoNetBody *b = body(n);
    b->loss_drop = drop;
    b->loss_dup = dup;
    b->loss_rng = seed ? seed : 1u;
}

void ro_net_set_timeouts(RoNet *n, int connect_ms, int lost_ms) {
    RoNetBody *b = body(n);
    if (connect_ms > 0) b->connect_ms = connect_ms;
    if (lost_ms > 0) b->lost_ms = lost_ms;
}
