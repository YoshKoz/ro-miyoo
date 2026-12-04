# Two-player co-op: the transport

Status: the UDP transport, the lockstep input exchange and the desync check are built and tested on
one machine over a loopback socket (`build.sh test`). The in-game menu, the command-line flags and
the partner renderer are built. A session between two Miyoo units over WiFi is **NOT RUN**.

## What exists

| Piece | Where | State |
|---|---|---|
| Pair state, input bits, checksums (phases 1-2) | `engine/core.h`, `engine/core.c` | built, 10,000-tick determinism test |
| UDP session, handshake, input packets, desync detection | `engine/net.h`, `engine/net.c` | built, 31 checks in `engine/test_net.c` |
| Host/join UI, renderer for the partner | `engine/ui.c`, `engine/main.c`, `engine/render.c` | built (#250) |
| Two devices over WiFi | — | NOT RUN (needs hardware) |

## How a session runs

Both devices simulate the whole game. Nothing about the world is sent while playing: only the two
players' inputs and one checksum per tick.

```
tick T: each device                  peer receives
  sends INPUT(T, masks T-15..T, sum)  -> fills the partner's masks, compares sum
  waits until both masks for T exist
  simulates T with in[host], in[partner]
```

A tick is simulated only when both inputs for it are known, so the two worlds advance in lockstep.
A packet repeats the previous 16 ticks (400 ms at one 25 ms tick per packet), so a single lost or
reordered datagram costs nothing. Packets are retransmitted every 100 ms until the peer catches up.

Every `INPUT` carries `ro_world_checksum()` of the sender's world for its newest tick. A different
number on the other side means the two simulations have diverged; the session stops with
`desync at tick N: partner XXXXXXXX, local XXXXXXXX` instead of showing two different games.

## Handshake

1. The host binds UDP 7777, or the port given on the command line, and waits.
2. The partner sends `HELLO` with a random nonce and its own `RoPlayer` (868 bytes, one datagram).
3. The host answers `WELCOME` with the session id, the partner's nonce, its map name, an FNV-1a
   hash of that map's `.rmap` and its own `RoPlayer`. A retransmitted `HELLO` gets the same
   `WELCOME` again, so a lost answer is not fatal.
4. The partner compares the map hash and refuses with `map files differ` when the asset sets do not
   match, then becomes `READY`. The host becomes `READY` on the first `INPUT`.

Both sides then build the session world the same way: a fresh world from the host's map, the host's
character in slot 0, the partner's in slot 1. `w->pl` is the only per-device difference (0 on the
host, 1 on the partner) and is excluded from the checksum. A session therefore starts at the map's
spawn point: character stats and inventory carry over, the world state (killed monsters, positions)
does not.

## What ends a session

| Event | Result |
|---|---|
| no partner after `RO_NET_CONNECT_MS` (10 s) | `FAILED`, "no partner joined" / "the host did not answer" |
| partner silent for `RO_NET_LOST_MS` (2 s) | `FAILED`, "partner silent for 2000 ms" |
| checksum mismatch | `FAILED`, "desync at tick …" |
| partner closes the game | `CLOSED`, "partner left the session" |

There is no resync after a desync in this version: the two worlds are thrown away and a new session
is the way back.

## Requirements and limits

- **Same build on both devices.** The character is sent as raw bytes and the simulation must produce
  identical floating-point results. A different engine build, or an x86 host paired with the ARM
  device, is not a supported pair.
- **Same map files.** The `.rmap` is hashed at join time; `.rinfo` spawns are not hashed (they are
  converted together, so this only matters if one device's set is half-replaced).
- One partner. Two-player only, no NAT traversal, no LAN discovery: the host's IPv4 address is typed
  in.
- The world is rebuilt at join, so a session cannot resume an in-progress map.

## Starting a session

In the game, press START, tab to **Co-op**, and choose **Host game** or **Join game**. The host listens
on UDP 7777. On the joining device, select the **Address** row: left and right pick an octet, up and down
change it, then choose **Join game**. **Leave session** returns to solo play. The solo save is not
written while a session is active.

The same path is available from the command line: `--host [port]` waits for a partner, and
`--join ip[:port]` joins one. Both flags use the character in the starting save slot. The session
world starts at the map spawn; the character's stats and inventory carry over. The partner is drawn
next to the local player with a `P2` label above it, and is animated from the input received each tick.

A desync or a silent partner still ends the session with the reason shown in the message line. There
is no resync in this version; start a new session instead.

## Transport tests

The transport is exercised by `engine/test_net.c`, which starts two peers in one process on
`127.0.0.1` and runs:

- the input bit codec, loss and duplication of one datagram in six and one in seven,
- 600 ticks with equal checksums on both worlds and the partner's input in the right slot,
- a mutated world, which must stop the session with a desync error,
- a partner that stops answering, which must time out,
- a device with a different map file, which must be refused,
- garbage, a wrong protocol version and a truncated header, which must be ignored.

`build.sh test` builds and runs it (`build/ro_net`). The two test seams, `ro_net_set_link_loss()` and
`ro_net_set_timeouts()`, exist so those failure paths do not need real packet loss or a 10-second
wait.
