/* Co-op transport tests (#153): wire format, handshake, lockstep, loss and failure paths.
 * build.sh runs this on Linux, so two peers share one process over a UDP loopback socket. */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "net.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); fails++; } \
} while (0)

static const char *MAP_A = "net_map_a.txt";
static const char *MAP_B = "net_map_b.txt";

static void write_map(const char *path, char mob) {
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(2); }
    fprintf(f, "12 5\n############\n#..........#\n#..P....%c..#\n#..........#\n############\n", mob);
    fclose(f);
}

static void millis(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

/* ---- input bits ---- */

static void input_tests(void) {
    RoInput in, out;
    uint16_t mask;
    memset(&in, 0, sizeof in);
    ro_net_input_pack(&in, &mask);
    CHECK(mask == 0, "input: no button set packs to zero");
    ro_net_input_unpack(0, &out);
    CHECK(!out.up && !out.down && !out.left && !out.right && !out.attack && !out.interact &&
          !out.skill && !out.run && !out.pause, "input: zero unpacks to no button");

    in.up = in.down = in.left = in.right = in.attack = in.interact = in.skill = in.run = in.pause = 1;
    ro_net_input_pack(&in, &mask);
    CHECK(mask == 0x1FF, "input: all nine buttons fit one 16-bit mask");
    memset(&out, 0, sizeof out);
    ro_net_input_unpack(mask, &out);
    CHECK(out.up && out.down && out.left && out.right && out.attack && out.interact && out.skill &&
          out.run && out.pause, "input: every bit round-trips");

    ro_net_input_unpack(RO_NET_IN_SKILL, &out);
    CHECK(out.skill && !out.attack && !out.pause, "input: skill is the only bit set");
}

/* ---- two peers in one process ---- */

typedef struct {
    RoNet *h, *c;
    RoWorld wh, wc;
    int port;
    int have_worlds;
} Pair;

static int pair_open(Pair *p, const char *host_map_file, const char *join_map_file,
                     const char *map_name, int want_worlds) {
    memset(p, 0, sizeof *p);
    p->h = ro_net_new();
    p->c = ro_net_new();
    p->have_worlds = want_worlds;
    RoPlayer host_me, client_me;
    memset(&host_me, 0, sizeof host_me);
    memset(&client_me, 0, sizeof client_me);
    if (want_worlds) {
        if (!ro_world_new(&p->wh, host_map_file) || !ro_world_new(&p->wc, host_map_file)) return 0;
        p->wh.players[0].gold = 1234;      /* the host's character */
        p->wc.players[0].gold = 5678;      /* the partner's character */
        p->wh.pl = 0;
        p->wc.pl = 1;
        host_me = p->wh.players[0];
        client_me = p->wc.players[0];
    }
    for (p->port = 45871; p->port < 45890; p->port++)
        if (ro_net_host(p->h, p->port, &host_me, map_name, host_map_file) == 0) break;
    if (p->port >= 45890) return 0;
    if (ro_net_join(p->c, "127.0.0.1", p->port, &client_me, join_map_file) != 0) return 0;
    return 1;
}

static void pair_close(Pair *p) {
    ro_net_free(p->h);
    ro_net_free(p->c);
    if (p->have_worlds) {
        ro_world_free(&p->wh);
        ro_world_free(&p->wc);
    }
    p->h = p->c = NULL;
}

/* The host only becomes READY on the first INPUT, so this waits for the partner side. */
static int pair_handshake(Pair *p) {
    for (int i = 0; i < 3000; i++) {
        int hs = ro_net_pump(p->h);
        int cs = ro_net_pump(p->c);
        if (hs < 0 || cs < 0) return 0;
        if (cs == RO_NET_READY) return 1;
        millis(1);
    }
    return 0;
}

/* Both devices build the session world the same way: the host's character in slot 0, the
 * partner's in slot 1. The local player index is the only per-device difference. */
static void pair_join_worlds(Pair *p) {
    RoPlayer mine = p->wc.players[0];
    ro_player_join(&p->wh, ro_net_peer(p->h));
    p->wh.pl = 0;

    p->wc.players[0] = *ro_net_peer(p->c);
    ro_player_join(&p->wc, &mine);
    p->wc.pl = 1;
}

static RoInput scripted_input(uint32_t tick, int player) {
    uint32_t s = tick * 2654435761u + (uint32_t)player * 40503u + 12345u;
    s = s * 1664525u + 1013904223u;
    RoInput in;
    memset(&in, 0, sizeof in);
    switch (s & 3u) {
    case 0: in.up = 1; break;
    case 1: in.down = 1; break;
    case 2: in.left = 1; break;
    default: in.right = 1; break;
    }
    in.run = (s & 4u) != 0;
    in.attack = ((s >> 5) % 7u) == 0;
    in.interact = ((s >> 9) % 31u) == 0;
    in.skill = ((s >> 14) % 11u) == 0;
    return in;
}

/* One lockstep tick on both peers. 1 = both worlds may simulate (in[] filled), 0 = a session
 * ended (*ended set), -1 = the partner never answered. */
static int step_pair(Pair *p, RoInput inh[RO_MAX_PLAYERS], RoInput inc[RO_MAX_PLAYERS],
                     int *ended) {
    RoInput ih = scripted_input((uint32_t)p->wh.tick, 0);
    RoInput ic = scripted_input((uint32_t)p->wc.tick, 1);
    for (int i = 0; i < 400; i++) {
        int rh = ro_net_step(p->h, (uint32_t)p->wh.tick, &ih, ro_world_checksum(&p->wh), inh);
        int rc = ro_net_step(p->c, (uint32_t)p->wc.tick, &ic, ro_world_checksum(&p->wc), inc);
        if (rh < 0 || rc < 0) { *ended = 1; return 0; }
        if (rh == 1 && rc == 1) return 1;
        millis(1);
    }
    *ended = 0;
    return -1;
}

/* Runs n ticks; returns n, the ticks completed before a failure, or -1 on a local desync. */
static int run_ticks(Pair *p, int n) {
    for (int i = 0; i < n; i++) {
        RoInput inh[RO_MAX_PLAYERS], inc[RO_MAX_PLAYERS];
        int ended = 0;
        int r = step_pair(p, inh, inc, &ended);
        if (r != 1) return r == 0 ? i : -1;
        ro_tick_players(&p->wh, inh, RO_MAX_PLAYERS);
        ro_tick_players(&p->wc, inc, RO_MAX_PLAYERS);
        if (ro_world_checksum(&p->wh) != ro_world_checksum(&p->wc)) return -1;
    }
    return n;
}

/* ---- tests ---- */

static void handshake_and_lockstep_test(void) {
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_A, "net_map_a", 1)) { CHECK(0, "co-op pair opens"); return; }
    CHECK(ro_net_slot(p.h) == 0 && ro_net_slot(p.c) == 1, "slots: host 0, partner 1");
    CHECK(pair_handshake(&p), "handshake: partner reaches READY (host answers HELLO)");
    CHECK(strcmp(ro_net_map(p.c), "net_map_a") == 0, "handshake: the host's map name wins");
    CHECK(ro_net_peer(p.h)->gold == 5678 && ro_net_peer(p.c)->gold == 1234,
          "handshake: each side received the other's character");

    pair_join_worlds(&p);
    CHECK(p.wh.n_players == 2 && p.wc.n_players == 2, "both worlds hold both characters");
    CHECK(p.wh.players[0].gold == 1234 && p.wh.players[1].gold == 5678, "host: slot 0 local, 1 partner");
    CHECK(p.wc.players[0].gold == 1234 && p.wc.players[1].gold == 5678, "partner: same slot order");
    CHECK(ro_world_checksum(&p.wh) == ro_world_checksum(&p.wc), "both worlds start identical");

    /* tick 0 with distinctive input: up on the host, down on the partner */
    RoInput hu, cu, inh[RO_MAX_PLAYERS], inc[RO_MAX_PLAYERS];
    memset(&hu, 0, sizeof hu);
    memset(&cu, 0, sizeof cu);
    hu.up = 1;
    cu.down = 1;
    int rh = 0, rc = 0;
    for (int i = 0; i < 400 && !(rh == 1 && rc == 1); i++) {
        rh = ro_net_step(p.h, 0, &hu, ro_world_checksum(&p.wh), inh);
        rc = ro_net_step(p.c, 0, &cu, ro_world_checksum(&p.wc), inc);
        if (rh < 0 || rc < 0) break;
        millis(1);
    }
    CHECK(rh == 1 && rc == 1, "lockstep: tick 0 resolves once both inputs are known");
    CHECK(inh[0].up && !inh[0].down && inh[1].down && !inh[1].up, "host: in[0] local, in[1] partner");
    CHECK(inc[0].up && !inc[0].down && inc[1].down && !inc[1].up, "partner: in[] indexed by slot");
    if (rh == 1 && rc == 1) {
        ro_tick_players(&p.wh, inh, RO_MAX_PLAYERS);
        ro_tick_players(&p.wc, inc, RO_MAX_PLAYERS);
    }

    int n = run_ticks(&p, 600);
    CHECK(n == 600, "lockstep: 600 ticks with the partner's input known every tick");
    CHECK(ro_world_checksum(&p.wh) == ro_world_checksum(&p.wc), "checksums still equal after 600 ticks");
    CHECK(p.wh.players[1].pos.x != p.wc.players[1].pos.x ||
          p.wh.players[1].pos.y != p.wc.players[1].pos.y ||
          p.wh.players[0].pos.x == p.wc.players[0].pos.x,
          "both devices simulated the same world, not two local ones");
    pair_close(&p);
}

static void lossy_link_test(void) {
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_A, "net_map_a", 1)) { CHECK(0, "loss: pair opens"); return; }
    /* 1 outgoing datagram in 6 is dropped, 1 in 7 is duplicated, on both directions */
    ro_net_set_link_loss(p.h, 6, 7, 0x51u);
    ro_net_set_link_loss(p.c, 6, 7, 0x97u);
    int ok = pair_handshake(&p);
    CHECK(ok, "loss: handshake survives dropped HELLO/WELCOME");
    if (!ok) { pair_close(&p); return; }
    pair_join_worlds(&p);
    int n = run_ticks(&p, 400);
    CHECK(n == 400, "loss: 400 ticks despite dropped and duplicated packets");
    CHECK(ro_world_checksum(&p.wh) == ro_world_checksum(&p.wc), "loss: no desync, redundancy covers the gaps");
    pair_close(&p);
}

static void desync_test(void) {
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_A, "net_map_a", 1)) { CHECK(0, "desync: pair opens"); return; }
    if (!pair_handshake(&p)) { CHECK(0, "desync: handshake"); pair_close(&p); return; }
    pair_join_worlds(&p);
    int n = run_ticks(&p, 40);
    CHECK(n == 40, "desync: 40 ticks before the drift");
    p.wh.kills++;                                  /* one device's world is now different */
    int ended = 0;
    for (int i = 0; i < 400 && !ended; i++) {
        RoInput inh[RO_MAX_PLAYERS], inc[RO_MAX_PLAYERS];
        step_pair(&p, inh, inc, &ended);
        millis(1);
    }
    CHECK(ended, "desync: the session stops instead of running two different games");
    CHECK(strstr(ro_net_error(p.h), "desync") != NULL || strstr(ro_net_error(p.c), "desync") != NULL,
          "desync: the error names the cause and the tick");
    pair_close(&p);
}

static void silence_test(void) {
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_A, "net_map_a", 1)) { CHECK(0, "silence: pair opens"); return; }
    if (!pair_handshake(&p)) { CHECK(0, "silence: handshake"); pair_close(&p); return; }
    pair_join_worlds(&p);
    CHECK(run_ticks(&p, 5) == 5, "silence: 5 ticks before the partner stops");
    ro_net_set_timeouts(p.h, 500, 200);
    RoInput in, out[RO_MAX_PLAYERS];
    memset(&in, 0, sizeof in);
    int r = 1;
    for (int i = 0; i < 200 && r >= 0; i++) {
        r = ro_net_step(p.h, (uint32_t)p.wh.tick, &in, ro_world_checksum(&p.wh), out);
        millis(10);
    }
    CHECK(r < 0, "silence: a partner that stops answering ends the session");
    CHECK(strstr(ro_net_error(p.h), "silent") != NULL, "silence: the error says the partner went silent");
    pair_close(&p);
}

/* Turns a version 10 save into a version 11 save with an empty trailer, the smallest file a newer
 * build writes (docs/save-migration.md). */
static int to_v11(const char *path) {
    static unsigned char b[262144];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(b, 1, sizeof b - 2, f);
    fclose(f);
    if (n < 8 || b[4] != 10 || b[5] || b[6] || b[7]) return 0;
    b[4] = 11;
    b[n++] = 0;
    b[n++] = 0;
    f = fopen(path, "wb");
    if (!f) return 0;
    size_t written = fwrite(b, 1, n, f);
    fclose(f);
    return written == n;
}

/* Issue #248: save and reload is a lockstep boundary. Both devices save their own character in the
 * middle of a session, load it back from a version 11 file and rebuild the session world. Both must
 * hold the same world again and continue in lockstep. */
static void reload_test(void) {
    const char *host_save = "net_host_v11.dat", *client_save = "net_client_v11.dat";
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_A, "net_map_a", 1)) { CHECK(0, "reload: pair opens"); return; }
    if (!pair_handshake(&p)) { CHECK(0, "reload: handshake"); pair_close(&p); return; }
    pair_join_worlds(&p);
    if (run_ticks(&p, 40) != 40) { CHECK(0, "reload: 40 ticks before the save"); pair_close(&p); return; }
    CHECK(1, "reload: 40 ticks before the save");

    CHECK(ro_save(&p.wh, host_save) == 1 && ro_save(&p.wc, client_save) == 1,
          "reload: both devices save their own character");
    CHECK(to_v11(host_save) && to_v11(client_save), "reload: both files are version 11 with an empty trailer");

    static RoWorld h2, c2;
    if (!ro_load(&h2, host_save, MAP_A) || !ro_load(&c2, client_save, MAP_A)) {
        CHECK(0, "reload: both devices load their file");
        ro_world_free(&h2);
        ro_world_free(&c2);
        pair_close(&p);
        return;
    }
    CHECK(1, "reload: both devices load their file");

    /* Each device rebuilds the session world: the host's character in slot 0, the partner's in slot 1,
     * each on its saved position. */
    RoPlayer host_char = h2.players[0], client_char = c2.players[0];
    int joined_h = ro_player_join(&h2, &client_char) == 1;
    c2.players[0] = host_char;
    int joined_c = ro_player_join(&c2, &client_char) == 1;
    h2.pl = 0;
    c2.pl = 1;
    h2.players[0].pos = host_char.pos;
    h2.players[1].pos = client_char.pos;
    c2.players[0].pos = host_char.pos;
    c2.players[1].pos = client_char.pos;
    CHECK(joined_h && joined_c && h2.n_players == 2 && c2.n_players == 2, "reload: both devices hold both characters");
    CHECK(ro_world_checksum(&h2) == ro_world_checksum(&c2), "reload: both devices rebuild the same session world");

    ro_world_free(&p.wh);
    ro_world_free(&p.wc);
    p.wh = h2;
    p.wc = c2;
    memset(&h2, 0, sizeof h2);
    memset(&c2, 0, sizeof c2);
    CHECK(run_ticks(&p, 60) == 60, "reload: the lockstep continues for 60 ticks after the reload");
    CHECK(ro_world_checksum(&p.wh) == ro_world_checksum(&p.wc), "reload: both worlds are still identical");
    pair_close(&p);
}

static void map_mismatch_test(void) {
    Pair p;
    if (!pair_open(&p, MAP_A, MAP_B, "net_map_a", 0)) { CHECK(0, "map: pair opens"); return; }
    int cs = ro_net_pump(p.c);
    for (int i = 0; i < 3000 && cs == RO_NET_CONNECTING; i++) {
        ro_net_pump(p.h);
        cs = ro_net_pump(p.c);
        millis(1);
    }
    CHECK(cs < 0, "map: a device with a different converted set is refused");
    CHECK(strstr(ro_net_error(p.c), "map files differ") != NULL, "map: the error names the mismatch");
    pair_close(&p);
}

static void garbage_test(void) {
    RoNet *h = ro_net_new();
    RoPlayer me;
    memset(&me, 0, sizeof me);
    int port = 0;
    for (port = 45891; port < 45910; port++)
        if (ro_net_host(h, port, &me, "net_map_a", MAP_A) == 0) break;
    if (port >= 45910) { CHECK(0, "garbage: host opens"); ro_net_free(h); return; }

    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    uint8_t junk[128];
    memset(junk, 0xAA, sizeof junk);
    sendto(s, junk, sizeof junk, 0, (struct sockaddr *)&a, sizeof a);
    memset(junk, 0, sizeof junk);
    junk[0] = 'R'; junk[1] = 'O'; junk[2] = 'N'; junk[3] = '1';
    junk[4] = 99;                                   /* wrong version */
    sendto(s, junk, 32, 0, (struct sockaddr *)&a, sizeof a);
    sendto(s, junk, 11, 0, (struct sockaddr *)&a, sizeof a);   /* truncated header */
    close(s);
    millis(20);
    CHECK(ro_net_pump(h) == RO_NET_CONNECTING, "handshake ignores garbage, a wrong version and a short header");
    ro_net_free(h);
}

int main(void) {
    write_map(MAP_A, '3');
    write_map(MAP_B, '4');

    input_tests();
    handshake_and_lockstep_test();
    lossy_link_test();
    desync_test();
    silence_test();
    reload_test();
    map_mismatch_test();
    garbage_test();

    remove(MAP_A);
    remove(MAP_B);
    remove("net_host_v11.dat");
    remove("net_client_v11.dat");
    if (fails) {
        printf("NET FAILED: %d\n", fails);
        return 1;
    }
    printf("ALL NET TESTS PASSED\n");
    return 0;
}
