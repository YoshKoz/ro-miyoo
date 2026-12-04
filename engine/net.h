/* Two-player co-op over UDP (#153).
 *
 * Both devices run the whole simulation; nothing about the world is sent while playing. Every
 * 25 ms tick each device sends its own input for that tick together with the previous
 * RO_NET_WINDOW-1 ticks, so a single lost datagram costs nothing. A tick is simulated only once
 * both inputs are known, which keeps the two worlds on the same tick forever.
 *
 * Every packet also carries the sender's ro_world_checksum() at its newest tick. Two devices with
 * the same build, the same character state and the same converted map produce the same checksum;
 * a mismatch ends the session with "desync" instead of quietly showing two different games.
 *
 * The handshake carries both characters (868 bytes each) and a hash of the map file, so a device
 * with a different converted set is refused up front rather than desyncing a few seconds in.
 *
 * Not covered here: resync after a desync, more than two players, NAT traversal. See docs/co-op.md.
 */
#ifndef RO_NET_H
#define RO_NET_H

#include <stddef.h>
#include <stdint.h>

#include "core.h"

#define RO_NET_VERSION 2   /* RoPlayer includes the Impositio Manus buff. */
#define RO_NET_PORT 7777
/* Input ticks per packet: 16 ticks is 400 ms of tolerance at one 25 ms tick per packet. */
#define RO_NET_WINDOW 16
#define RO_NET_RETRY_MS 100       /* handshake and input retransmit interval */
#define RO_NET_CONNECT_MS 10000   /* give up on a partner that never answers */
#define RO_NET_LOST_MS 2000       /* silence that ends a live session */
#define RO_NET_ERR 120

typedef enum {
    RO_NET_CONNECTING = 0,
    RO_NET_READY = 1,
    RO_NET_FAILED = -1,
    RO_NET_CLOSED = -2
} RoNetState;

/* Input bits, in the order ro_net_input_pack() writes them. */
enum {
    RO_NET_IN_UP = 1u << 0, RO_NET_IN_DOWN = 1u << 1, RO_NET_IN_LEFT = 1u << 2,
    RO_NET_IN_RIGHT = 1u << 3, RO_NET_IN_ATTACK = 1u << 4, RO_NET_IN_INTERACT = 1u << 5,
    RO_NET_IN_SKILL = 1u << 6, RO_NET_IN_RUN = 1u << 7, RO_NET_IN_PAUSE = 1u << 8
};

typedef struct RoNet RoNet;

RoNet *ro_net_new(void);
void   ro_net_free(RoNet *n);

/* Host: bind `port` and wait for one partner. `map` is the map both players start on and
 * `map_file` its converted .rmap, hashed so that a mismatched asset set is refused. */
int ro_net_host(RoNet *n, int port, const RoPlayer *me, const char *map, const char *map_file);
/* Join a host given as an IPv4 literal; the host's map wins. */
int ro_net_join(RoNet *n, const char *host, int port, const RoPlayer *me, const char *map_file);

/* Drives the handshake and reads whatever the partner sent. Returns the current RoNetState. */
int ro_net_pump(RoNet *n);

int             ro_net_slot(const RoNet *n);        /* 0 host, 1 partner */
const RoPlayer *ro_net_peer(const RoNet *n);
const char     *ro_net_map(const RoNet *n);         /* the map the session starts on */
uint32_t        ro_net_session(const RoNet *n);
const char     *ro_net_error(const RoNet *n);       /* why a session failed, "" otherwise */

/* Lockstep for `tick` (the world's current tick). `checksum` is ro_world_checksum() of the local
 * world before that tick is simulated. Fills `in` indexed by slot and returns 1 when both inputs
 * are known; 0 while the partner's input has not arrived (render, retry next frame); -1 when the
 * session ended, with ro_net_error() set. */
int ro_net_step(RoNet *n, uint32_t tick, const RoInput *local, uint32_t checksum,
                RoInput in[RO_MAX_PLAYERS]);

void ro_net_close(RoNet *n);

/* Packet helpers, exposed because the tests pin the wire format to them. */
void ro_net_input_pack(const RoInput *in, uint16_t *mask);
void ro_net_input_unpack(uint16_t mask, RoInput *in);

/* Test seams: drop/duplicate outgoing packets at `drop` in `den` (0 = off) and shorten the
 * timeouts so a loss or silence test does not wait seconds. */
void ro_net_set_link_loss(RoNet *n, int drop, int dup, uint32_t seed);
void ro_net_set_timeouts(RoNet *n, int connect_ms, int lost_ms);

#endif
